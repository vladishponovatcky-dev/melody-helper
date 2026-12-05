#include "PluginProcessor.h"
#include "PluginEditor.h"

// ================= Встроенный синт =================
void SimpleVoice::startNote (int note, float vel, juce::SynthesiserSound*, int)
{
    phase = 0;
    lp = 0;
    inc = juce::MidiMessage::getMidiNoteInHertz (note) / getSampleRate();
    level = 0.25f * juce::jlimit (0.2f, 1.0f, vel);
    adsr.setSampleRate (getSampleRate());
    adsr.setParameters ({ 0.005f, 0.25f, 0.55f, 0.15f });
    adsr.noteOn();
}

void SimpleVoice::stopNote (float, bool allowTail)
{
    if (allowTail) adsr.noteOff();
    else { adsr.reset(); clearCurrentNote(); }
}

void SimpleVoice::renderNextBlock (juce::AudioBuffer<float>& out, int start, int num)
{
    if (! isVoiceActive()) return;
    for (int i = 0; i < num; ++i)
    {
        const double saw = 2.0 * phase - 1.0;
        lp += 0.12 * (saw - lp);
        const float s = (float) (0.55 * std::sin (juce::MathConstants<double>::twoPi * phase) + 0.35 * lp)
                      * level * adsr.getNextSample();
        for (int ch = 0; ch < out.getNumChannels(); ++ch) out.addSample (ch, start + i, s);
        phase += inc;
        if (phase >= 1.0) phase -= 1.0;
        if (! adsr.isActive()) { clearCurrentNote(); break; }
    }
}

// ================= Процессор =================
MelodyHelperProcessor::MelodyHelperProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int i = 0; i < 20; ++i) synth.addVoice (new SimpleVoice());
    synth.addSound (new SimpleSound());
    pendingStart.fill (-1.0);
    captured.reserve (4096);
    previewNotes.reserve (4096);
}

bool MelodyHelperProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void MelodyHelperProcessor::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    uiMidi.reset (sampleRate);
}

void MelodyHelperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;

    double bpm = 120.0, ppq = 0.0;
    bool playing = false, havePpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { bpm = *b; hostBpm.store (*b); }
            if (auto p = pos->getPpqPosition()) { ppq = *p; havePpq = true; }
            if (auto ts = pos->getTimeSignature())
            {
                hostNum.store (juce::jmax (1, ts->numerator));
                hostDen.store (juce::jmax (1, ts->denominator));
            }
            playing = pos->getIsPlaying();
        }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    const double samplesPerBeat = sr * 60.0 / bpm;
    const bool hostClock = playing && havePpq;
    const double blockBeat = hostClock ? ppq : internalBeat;

    juce::MidiBuffer synthMidi;
    const bool preview = previewOn.load();

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const double beat = blockBeat + meta.samplePosition / samplesPerBeat;

        if (recording.load() && ! preview && source.load() == 0)
        {
            if (msg.isNoteOn())
            {
                pendingStart[(size_t) msg.getNoteNumber()] = beat;
                pendingVel[(size_t) msg.getNoteNumber()] = msg.getFloatVelocity();
            }
            else if (msg.isNoteOff())
            {
                const auto n = (size_t) msg.getNoteNumber();
                if (pendingStart[n] >= 0.0)
                {
                    double len = beat - pendingStart[n];
                    if (len <= 0.0) len = 0.25; // нота пересекла конец петли
                    const juce::SpinLock::ScopedLockType sl (captureLock);
                    if (captured.size() < 4000)
                    {
                        captured.push_back ({ (int) n, pendingStart[n], juce::jmax (0.05, len), pendingVel[n] });
                        capturedCount.store ((int) captured.size());
                    }
                    pendingStart[n] = -1.0;
                }
            }
        }

        if (passThrough.load() && ! preview)
            synthMidi.addEvent (msg, meta.samplePosition);
    }

    if (! hostClock) internalBeat += numSamples / samplesPerBeat;

    if (previewStopNotes.exchange (false))
        stopAllPreviewNotes (synthMidi, 0);

    if (previewReset.exchange (false))
    {
        stopAllPreviewNotes (synthMidi, 0);
        synthMidi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        previewBeat = 0.0;
        expectedNextBeat = -1.0;
    }

    if (preview)
        renderPreview (synthMidi, numSamples, bpm, hostClock, ppq);

    // ноты от окна (прослушивание аккорда)
    {
        juce::MidiBuffer ui;
        uiMidi.removeNextBlockOfMessages (ui, numSamples);
        synthMidi.addEvents (ui, 0, numSamples, 0);
    }

    buffer.clear();
    synth.renderNextBlock (buffer, synthMidi, 0, numSamples);
    midi.clear();
}

void MelodyHelperProcessor::stopAllPreviewNotes (juce::MidiBuffer& out, int sample)
{
    for (int p = 0; p < 128; ++p)
        if (previewSounding[(size_t) p])
        {
            out.addEvent (juce::MidiMessage::noteOff (1, p), sample);
            previewSounding[(size_t) p] = false;
        }
}

void MelodyHelperProcessor::renderPreview (juce::MidiBuffer& out, int numSamples, double bpm, bool hostPlaying, double hostPpq)
{
    const juce::SpinLock::ScopedTryLockType sl (previewLock);
    if (! sl.isLocked()) return;

    const double L = juce::jmax (1.0, previewLen);
    const double spb = getSampleRate() * 60.0 / bpm;
    const double dur = numSamples / spb;
    double b0 = hostPlaying ? std::fmod (hostPpq, L) : previewBeat;
    if (b0 < 0) b0 += L;

    // скачок позиции (перемотка, петля FL) — гасим звучащие ноты
    if (expectedNextBeat >= 0.0 && std::abs (b0 - expectedNextBeat) > 0.02 && std::abs (b0 - expectedNextBeat) < L - 0.02)
        stopAllPreviewNotes (out, 0);

    auto emit = [&] (double from, double to, double offsetBeats)
    {
        auto toSample = [&] (double b) { return juce::jlimit (0, numSamples - 1, (int) ((b - from + offsetBeats) * spb)); };
        for (auto& n : previewNotes) // сначала note-off
        {
            const double end = juce::jmin (n.start + n.length, L - 0.0005);
            if (end >= from && end < to && previewSounding[(size_t) n.pitch])
            {
                out.addEvent (juce::MidiMessage::noteOff (1, n.pitch), toSample (end));
                previewSounding[(size_t) n.pitch] = false;
            }
        }
        for (auto& n : previewNotes)
            if (n.start >= from && n.start < to)
            {
                out.addEvent (juce::MidiMessage::noteOn (1, n.pitch, juce::jlimit (0.05f, 1.0f, n.velocity)), toSample (n.start));
                previewSounding[(size_t) n.pitch] = true;
            }
    };

    if (b0 + dur <= L) emit (b0, b0 + dur, 0.0);
    else
    {
        emit (b0, L, 0.0);
        emit (0.0, b0 + dur - L, L - b0);
    }
    previewBeat = std::fmod (b0 + dur, L);
    expectedNextBeat = previewBeat;
}

// ================= API для окна =================
NoteList MelodyHelperProcessor::getCapturedNotes()
{
    const juce::SpinLock::ScopedLockType sl (captureLock);
    return captured;
}

void MelodyHelperProcessor::setCapturedNotes (const NoteList& notes)
{
    const juce::SpinLock::ScopedLockType sl (captureLock);
    captured.assign (notes.begin(), notes.begin() + (long) juce::jmin<size_t> (notes.size(), 4000));
    capturedCount.store ((int) captured.size());
}

void MelodyHelperProcessor::clearCaptured()
{
    const juce::SpinLock::ScopedLockType sl (captureLock);
    captured.clear();
    capturedCount.store (0);
}

void MelodyHelperProcessor::startPreview (const NoteList& notes, double lengthBeats, bool keepPosition)
{
    {
        const juce::SpinLock::ScopedLockType sl (previewLock);
        previewNotes.assign (notes.begin(), notes.begin() + (long) juce::jmin<size_t> (notes.size(), 4000));
        previewLen = lengthBeats;
    }
    if (keepPosition && previewOn.load()) previewStopNotes.store (true);
    else previewReset.store (true);
    previewOn.store (true);
}

void MelodyHelperProcessor::auditionNotes (const std::vector<int>& pitches, bool on)
{
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
    for (int p : pitches)
    {
        auto m = on ? juce::MidiMessage::noteOn (2, p, 0.6f) : juce::MidiMessage::noteOff (2, p);
        m.setTimeStamp (t);
        uiMidi.addMessageToQueue (m);
    }
}

ChordList MelodyHelperProcessor::getChords()
{
    const juce::SpinLock::ScopedLockType sl (chordLock);
    return chords;
}

void MelodyHelperProcessor::setChords (const ChordList& c)
{
    const juce::SpinLock::ScopedLockType sl (chordLock);
    chords = c;
}

void MelodyHelperProcessor::stopPreview()
{
    previewOn.store (false);
    previewReset.store (true);
}

// ================= Сохранение в проекте FL =================
void MelodyHelperProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement xml ("MelodyHelper");
    xml.setAttribute ("genre", genre.load());
    xml.setAttribute ("source", source.load());
    xml.setAttribute ("passThrough", passThrough.load());
    xml.setAttribute ("meter", meterIndex.load());
    xml.setAttribute ("bars", bars.load());
    xml.setAttribute ("key", keyChoice.load());
    xml.setAttribute ("octaves", octaves.load());
    xml.setAttribute ("chordsInPreview", chordsInPreview.load());
    xml.setAttribute ("adventurous", (double) adventurous.load());
    for (auto& c : getChords())
    {
        auto* e = xml.createNewChildElement ("chord");
        e->setAttribute ("d", c.degree);
        e->setAttribute ("t", c.type);
        e->setAttribute ("s", c.start);
        e->setAttribute ("l", c.length);
    }
    for (auto& n : getCapturedNotes())
    {
        auto* e = xml.createNewChildElement ("n");
        e->setAttribute ("p", n.pitch);
        e->setAttribute ("s", n.start);
        e->setAttribute ("l", n.length);
        e->setAttribute ("v", (double) n.velocity);
    }
    copyXmlToBinary (xml, dest);
}

void MelodyHelperProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        genre.store (xml->getIntAttribute ("genre", 0));
        source.store (xml->getIntAttribute ("source", 0));
        passThrough.store (xml->getBoolAttribute ("passThrough", true));
        meterIndex.store (xml->getIntAttribute ("meter", -1));
        bars.store (xml->getIntAttribute ("bars", 0));
        keyChoice.store (xml->getIntAttribute ("key", 0));
        octaves.store (xml->getIntAttribute ("octaves", 0));
        chordsInPreview.store (xml->getBoolAttribute ("chordsInPreview", true));
        adventurous.store ((float) xml->getDoubleAttribute ("adventurous", 0.3));
        ChordList cl;
        for (auto* e : xml->getChildWithTagNameIterator ("chord"))
            cl.push_back ({ e->getIntAttribute ("d"), e->getIntAttribute ("t"), e->getDoubleAttribute ("s"), e->getDoubleAttribute ("l") });
        setChords (cl);
        NoteList notes;
        for (auto* e : xml->getChildWithTagNameIterator ("n"))
            notes.push_back ({ e->getIntAttribute ("p"), e->getDoubleAttribute ("s"), e->getDoubleAttribute ("l"),
                               (float) e->getDoubleAttribute ("v", 0.8) });
        setCapturedNotes (notes);
    }
}

juce::AudioProcessorEditor* MelodyHelperProcessor::createEditor() { return new MelodyHelperEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MelodyHelperProcessor(); }
