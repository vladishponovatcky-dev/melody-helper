#include "PluginProcessor.h"
#include "Analyzer.h"
#include "PluginEditor.h"

// ================= Процессор =================
MelodyHelperProcessor::MelodyHelperProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int i = 0; i < 12; ++i) melodySynth.addVoice (new PresetVoice (melodyPreset));
    for (int i = 0; i < 16; ++i) chordSynth.addVoice (new PresetVoice (chordPreset));
    melodySynth.addSound (new PresetSound());
    chordSynth.addSound (new PresetSound());
    addParameter (volume = new juce::AudioParameterFloat (juce::ParameterID { "volume", 1 }, juce::String::fromUTF8 ("Громкость"),
                                                          juce::NormalisableRange<float> (-40.0f, 6.0f, 0.1f), 0.0f,
                                                          juce::AudioParameterFloatAttributes().withLabel ("dB")));
    drumHits.reserve (64);
    pendingStart.fill (-1.0);
    captured.reserve (4096);
    previewNotes.reserve (4096);
    micTmp.assign (1 << 16, 0.0f);
    link.open();
    startTimerHz (10);
}

MelodyHelperProcessor::~MelodyHelperProcessor()
{
    alive->store (false);
    stopTimer();
    if (link.header != nullptr && link.header->owner.load() == vlink::MelodyHelper) link.header->armed.store (0);
    mic.close();
}

// ================= Голос → MIDI =================
void MelodyHelperProcessor::voiceStart()
{
    if (! voiceOn.load()) { voiceMessage = juce::String::fromUTF8 ("Голос выключен кнопкой питания в шапке ГОЛОС"); return; }
    const int src = source.load();
    if (src == 1)
    {
        if (! link.open()) { voiceMessage = juce::String::fromUTF8 ("Нет общего буфера Voice Mic"); return; }
        auto* h = link.header;
        if (h->armed.load() != 0 && h->owner.load() != vlink::MelodyHelper)
        {
            voiceMessage = juce::String::fromUTF8 ("Voice Mic сейчас записывает для Voice Synth — подожди");
            voiceState = VoiceBusy;
            return;
        }
        if (! micAlive) voiceMessage = juce::String::fromUTF8 ("Voice Mic не отвечает: поставь его на канал микшера с микрофоном");
    }
    else if (src == 2)
    {
        if (! mic.isOpen())
        {
            const auto err = openMic();
            if (err.isNotEmpty()) { voiceMessage = err; return; }
        }
        rec.allocate();
    }
    else return;
    voiceRequest = 1;
}

void MelodyHelperProcessor::voiceStop() { voiceRequest = 2; }

juce::String MelodyHelperProcessor::openMic()
{
    auto err = mic.open (micState.get());
    if (err.isEmpty()) micState = mic.saveState();
    return err.isEmpty() ? juce::String() : juce::String::fromUTF8 ("Микрофон: ") + err;
}

float MelodyHelperProcessor::getVoiceLevel() const
{
    if (source.load() == 1) return link.header != nullptr ? link.header->level.load() : 0.0f;
    return rec.getLevel();
}

float MelodyHelperProcessor::getVoicePitchHz() const
{
    if (voiceState.load() != VoiceRecording) return 0.0f;
    if (source.load() == 2) return rec.livePitchHz();
    auto* h = link.header;
    if (h == nullptr) return 0.0f;
    const double sr = h->sampleRate.load();
    const int win = (int) (sr * 0.045);
    const auto c = h->count.load();
    if (c < win || h->owner.load() != vlink::MelodyHelper) return 0.0f;
    std::vector<float> tmp (link.data + c - win, link.data + c);
    return VoiceToMidi::pitchOf (tmp.data(), win, sr);
}

// аудиопоток: старт/стоп дубля по транспорту FL
void MelodyHelperProcessor::voiceAudio (int numSamples, bool playing, double ppq, double bpm)
{
    const int src = source.load();
    const int req = voiceRequest.exchange (0);
    auto* h = link.header;
    if (src == 1 && h != nullptr)
    {
        // Voice Synth сейчас пишет через тот же Voice Mic — не перебивать его дубль, ждём
        auto busyOther = [&] { return h->armed.load() == 1 && h->owner.load() == vlink::VoiceSynth; };
        auto arm = [&]
        {
            if (busyOther()) { voiceState = VoiceWaiting; return; }
            h->armed.store (0);
            h->count.store (0);
            h->owner.store (vlink::MelodyHelper);
            h->armed.store (1);
            voiceLastPpq = ppq;
            voiceState = VoiceRecording;
        };
        if (req == 1) { if (playing) arm(); else voiceState = VoiceWaiting; }
        if (req == 2)
        {
            if (voiceState.load() == VoiceRecording)
            {
                if (h->owner.load() == vlink::MelodyHelper) h->armed.store (0);
                voiceState = VoiceDone;
            }
            else if (voiceState.load() == VoiceWaiting) voiceState = VoiceIdle;
        }
        const int st = voiceState.load();
        if (st == VoiceWaiting && playing) arm();
        else if (st == VoiceRecording)
        {
            // FL остановлен, петля вернулась к началу или буфер полон — дубль готов
            if (! playing || ppq < voiceLastPpq - 0.05 || h->count.load() >= vlink::kCapacity || h->owner.load() != vlink::MelodyHelper)
            {
                if (h->owner.load() == vlink::MelodyHelper) h->armed.store (0);
                voiceState = VoiceDone;
            }
            voiceLastPpq = ppq;
        }
    }
    else if (src == 2)
    {
        if (req == 1) { rec.start(); voiceState = VoiceRecording; }
        if (req == 2) rec.stop();
        const double msr = mic.getSampleRate();
        const int want = juce::jlimit (0, (int) micTmp.size(), (int) std::ceil (numSamples * msr / juce::jmax (1.0, getSampleRate())) + 64);
        const int got = mic.isOpen() ? mic.pull (micTmp.data(), want) : 0;
        if (got > 0) rec.process (micTmp.data(), got, msr, playing, ppq, bpm);
        if (voiceState.load() == VoiceRecording && rec.getState() == VoiceRecorder::Done) voiceState = VoiceDone;
    }
}

void MelodyHelperProcessor::timerCallback()
{
    // Voice Mic подключён, если его счётчик растёт
    if (link.header != nullptr)
    {
        const auto hb = link.header->heartbeat.load();
        if (hb != lastHeartbeat) { lastHeartbeat = hb; heartbeatStill = 0; micAlive = true; }
        else if (++heartbeatStill > 10) micAlive = false;
    }
    if (voiceState.load() == VoiceBusy && link.header != nullptr && link.header->armed.load() == 0) voiceState = VoiceIdle;
    if (voiceState.load() != VoiceDone || transcribing) return;

    VoiceRecorder::Take take;
    if (source.load() == 2) take = rec.takeResult();
    else if (auto* h = link.header)
    {
        const double sr = h->sampleRate.load() > 0 ? h->sampleRate.load() : 44100.0;
        const auto count = (int) juce::jmin<juce::int64> (h->count.load(), vlink::kCapacity);
        const int d = juce::jmax (1, (int) std::lround (sr / 16000.0));
        take.sr = sr / d;
        take.x.resize ((size_t) (count / d));
        for (size_t i = 0; i < take.x.size(); ++i)
        {
            float acc = 0.0f;
            for (int k = 0; k < d; ++k) acc += link.data[i * (size_t) d + (size_t) k];
            take.x[i] = acc / (float) d;
        }
        const bool synced = h->playing.load() != 0 && h->startPpq.load() >= 0.0;
        const double bpmT = h->bpm.load() > 0 ? h->bpm.load() : (hostBpm.load() > 0 ? hostBpm.load() : 120.0);
        take.cps.push_back ({ 0, synced ? h->startPpq.load() : 0.0, bpmT });
        take.synced = synced;
    }
    voiceState = VoiceIdle;
    if (! take.valid())
    {
        voiceMessage = juce::String::fromUTF8 ("Голос не записался: проверь, что Voice Mic стоит на канале с микрофоном и есть сигнал");
        return;
    }
    lastTake = take;
    launchTranscription (std::move (take));
}

void MelodyHelperProcessor::launchTranscription (VoiceRecorder::Take take)
{
    static const double grids[] = { 1.0, 0.5, 0.25, 0.125, 0.0 };
    VoiceToMidi::Settings st;
    st.grid = grids[juce::jlimit (0, 4, voiceGrid.load())];
    st.strength = voiceStrength.load();
    st.snapToScale = voiceSnap.load();
    st.keyChoice = keyChoice.load();
    transcribing = true;
    voiceMessage = juce::String::fromUTF8 ("Распознаю голос…");
    auto flag = alive;
    juce::Thread::launch ([this, flag, take = std::move (take), st]
    {
        auto res = VoiceToMidi::transcribe (take.x.data(), (int) take.x.size(), take.sr,
                                            [&take] (double sec) { return take.secToPpq (sec); }, st);
        juce::MessageManager::callAsync ([this, flag, res]
        {
            if (! flag->load()) return;
            transcribing = false;
            if (res.notes.empty())
            {
                voiceMessage = juce::String::fromUTF8 ("В записи не нашлось нот — спой громче или ближе к микрофону");
                return;
            }
            setCapturedNotes (res.notes);
            voiceMessage = juce::String::fromUTF8 ("С голоса: ") + juce::String ((int) res.notes.size())
                           + juce::String::fromUTF8 (" нот, выровнено по сетке");
            ++voiceTakes;
        });
    });
}

void MelodyHelperProcessor::retranscribe()
{
    if (lastTake.valid() && ! transcribing) launchTranscription (lastTake);
}

bool MelodyHelperProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void MelodyHelperProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    instBuffer.setSize (2, juce::jmax (samplesPerBlock, 4096));
    melodySynth.setCurrentPlaybackSampleRate (sampleRate);
    chordSynth.setCurrentPlaybackSampleRate (sampleRate);
    drums.prepare (sampleRate);
    uiMidi.reset (sampleRate);
    gainSmooth.reset (sampleRate, 0.05);
    reverb.setSampleRate (sampleRate);
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.55f; rp.damping = 0.5f; rp.wetLevel = 0.16f; rp.dryLevel = 0.9f; rp.width = 1.0f;
    reverb.setParameters (rp);
    reverb.reset();
    chordReverb.setSampleRate (sampleRate);
    chordReverb.setParameters (rp);
    chordReverb.reset();
    SampleLibrary::get(); // загрузить сэмплы заранее
    extBuffer.setSize (2, juce::jmax (samplesPerBlock, 4096));
    chordInstBuffer.setSize (2, juce::jmax (samplesPerBlock, 4096));
    chordExtBuffer.setSize (2, juce::jmax (samplesPerBlock, 4096));
    for (auto* sv : { &melPartGain, &chordPartGain, &silenceGain }) sv->reset (sampleRate, 0.03);
    melPartGain.setCurrentAndTargetValue (melodyOn.load() ? 1.0f : 0.0f);
    chordPartGain.setCurrentAndTargetValue (chordsInPreview.load() ? 1.0f : 0.0f);
    silenceGain.setCurrentAndTargetValue (silenced.load() || ! outputOn.load() ? 0.0f : 1.0f);
    melSlot.prepare (sampleRate, juce::jmax (samplesPerBlock, 512));
    chordSlot.prepare (sampleRate, juce::jmax (samplesPerBlock, 512));
    gainSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (volume->get(), -40.0f));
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
    drumHits.clear();

    // прослушивание идёт вместе с транспортом FL: пауза — стоп, Play — продолжить
    if (wasPlaying && ! playing && previewOn.load())
    {
        previewOn.store (false);
        armed.store (true);
        stopAllPreviewNotes (synthMidi, 0);
        drums.stopAll();
    }
    else if (! wasPlaying && playing && armed.load())
    {
        armed.store (false);
        previewReset.store (true);
        previewChase.store (true);
        previewOn.store (true);
    }
    if (! wasPlaying && playing) silenced.store (false);   // после «Стоп» звук вернётся, когда снова запустят FL
    wasPlaying = playing;
    voiceAudio (numSamples, playing, ppq, bpm);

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
        synthMidi.addEvent (juce::MidiMessage::allNotesOff (2), 0);
        drums.stopAll();
        previewBeat = 0.0;
        expectedNextBeat = -1.0;
    }

    if (preview)
        renderPreview (synthMidi, numSamples, bpm, hostClock, ppq, barLenForDrums.load());

    // ноты от окна (прослушивание аккорда)
    {
        juce::MidiBuffer ui;
        uiMidi.removeNextBlockOfMessages (ui, numSamples);
        synthMidi.addEvents (ui, 0, numSamples, 0);
    }

    // разделяем: канал 2 — аккорды, остальное — мелодия; выключенные дорожки не звучат
    const bool melOn = melodyOn.load(), chOn = chordsInPreview.load();
    juce::MidiBuffer melMidi, chordMidi;
    if (! melOn && lastMelodyOn) melMidi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
    if (! chOn && lastChordsOn) chordMidi.addEvent (juce::MidiMessage::allNotesOff (2), 0);
    lastMelodyOn = melOn; lastChordsOn = chOn;
    for (const auto meta : synthMidi)
    {
        const auto m = meta.getMessage();
        const bool isChord = m.getChannel() == 2;
        if (m.isNoteOn() && ((isChord && ! chOn) || (! isChord && ! melOn))) continue;
        (isChord ? chordMidi : melMidi).addEvent (m, meta.samplePosition);
    }

    // «Стоп»: снять все ноты (и на своих синтах, и на чужих — многие не слушают «all notes off»)
    const bool panic = hardStopReq.exchange (false);
    if (panic)
    {
        for (auto* mb : { &melMidi, &chordMidi })
            for (int ch = 1; ch <= 2; ++ch)
            {
                for (int n = 0; n < 128; ++n) mb->addEvent (juce::MidiMessage::noteOff (ch, n), 0);
                mb->addEvent (juce::MidiMessage::controllerEvent (ch, 64, 0), 0);
                mb->addEvent (juce::MidiMessage::allSoundOff (ch), 0);
                mb->addEvent (juce::MidiMessage::allNotesOff (ch), 0);
            }
        drums.stopAll();
    }

    buffer.clear();
    for (auto* b : { &instBuffer, &chordInstBuffer, &extBuffer, &chordExtBuffer })
    {
        b->setSize (2, numSamples, false, false, true); // без перевыделения, если хватает
        b->clear();
    }
    const bool melExt = melExternal.load() && melSlot.isActive(), chExt = chordExternal.load() && chordSlot.isActive();
    melodySynth.renderNextBlock (instBuffer, melExt ? juce::MidiBuffer() : melMidi, 0, numSamples);
    chordSynth.renderNextBlock (chordInstBuffer, chExt ? juce::MidiBuffer() : chordMidi, 0, numSamples);
    if (panic) { melodySynth.allNotesOff (0, false); chordSynth.allNotesOff (0, false); }
    // свои синты: свой звук и свои эффекты, без нашего ревербератора
    if (melExt) melSlot.process (extBuffer, melMidi, numSamples, getPlayHead());
    if (chExt) chordSlot.process (chordExtBuffer, chordMidi, numSamples, getPlayHead());
    if (panic) { melSlot.reset(); chordSlot.reset(); }

    if (panic) { reverb.reset(); chordReverb.reset(); }
    reverb.processStereo (instBuffer.getWritePointer (0), instBuffer.getWritePointer (1), numSamples);
    chordReverb.processStereo (chordInstBuffer.getWritePointer (0), chordInstBuffer.getWritePointer (1), numSamples);
    // выключенная часть замолкает сразу (с короткой подтяжкой), даже если чужой синт держит звук или хвост эффектов
    melPartGain.setTargetValue (melOn ? 1.0f : 0.0f);
    chordPartGain.setTargetValue (chOn ? 1.0f : 0.0f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float gm = melPartGain.getNextValue(), gc = chordPartGain.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
        {
            instBuffer.setSample (ch, i, instBuffer.getSample (ch, i) * gm + chordInstBuffer.getSample (ch, i) * gc);
            extBuffer.setSample (ch, i, extBuffer.getSample (ch, i) * gm + chordExtBuffer.getSample (ch, i) * gc);
        }
    }
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.addFrom (ch, 0, instBuffer, juce::jmin (ch, 1), 0, numSamples, buffer.getNumChannels() == 1 ? 0.5f : 1.0f);
    if (buffer.getNumChannels() == 1) buffer.addFrom (0, 0, instBuffer, 1, 0, numSamples, 0.5f);
    if (melExt || chExt)
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.addFrom (ch, 0, extBuffer, juce::jmin (ch, 1), 0, numSamples, buffer.getNumChannels() == 1 ? 0.5f : 1.0f);

    // ударные — с точностью до сэмпла
    {
        std::sort (drumHits.begin(), drumHits.end());
        const int kit = drumKit.load();
        const float dg = drumLevel.load();
        int pos = 0;
        const int mask = drumMask.load();
        for (auto& h : drumHits)
        {
            const int bit = h.second == DrumMachine::Kick ? 1 : h.second == DrumMachine::Snare ? 2 : h.second == DrumMachine::Clap ? 4 : 8;
            if ((mask & bit) == 0) continue;
            if (h.first > pos) { drums.render (buffer, pos, h.first - pos, dg); pos = h.first; }
            drums.trigger (h.second, h.second == DrumMachine::HatClosed ? 0.6f : 1.0f, kit);
        }
        if (pos < numSamples) drums.render (buffer, pos, numSamples - pos, dg);
    }

    gainSmooth.setTargetValue (juce::Decibels::decibelsToGain (volume->get(), -40.0f));
    silenceGain.setTargetValue (silenced.load() || ! outputOn.load() ? 0.0f : 1.0f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float gn = gainSmooth.getNextValue() * silenceGain.getNextValue();
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.setSample (ch, i, std::tanh (buffer.getSample (ch, i) * gn)); // мягкий лимитер
    }
    midi.clear();
}

void MelodyHelperProcessor::stopAllPreviewNotes (juce::MidiBuffer& out, int sample)
{
    for (int ch = 1; ch <= 2; ++ch)
        for (int p = 0; p < 128; ++p)
            if (previewSounding[(size_t) ch][(size_t) p])
            {
                out.addEvent (juce::MidiMessage::noteOff (ch, p), sample);
                previewSounding[(size_t) ch][(size_t) p] = false;
            }
}

void MelodyHelperProcessor::renderPreview (juce::MidiBuffer& out, int numSamples, double bpm, bool hostPlaying, double hostPpq, double barLen)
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

    // старт посреди фразы (FL уже играет): сразу берём ноты, которые сейчас должны звучать,
    // иначе первые доли — тишина и кажется, что кнопка не сработала
    if (previewChase.exchange (false) && b0 > 1e-4)
        for (auto& n : previewNotes)
        {
            const int ch = n.channel == 2 ? 2 : 1;
            if (n.start < b0 - 1e-6 && n.start + n.length > b0 + 0.06 && ! previewSounding[(size_t) ch][(size_t) n.pitch])
            {
                out.addEvent (juce::MidiMessage::noteOn (ch, n.pitch, juce::jlimit (0.05f, 1.0f, n.velocity)), 0);
                previewSounding[(size_t) ch][(size_t) n.pitch] = true;
            }
        }

    auto emit = [&] (double from, double to, double offsetBeats)
    {
        auto toSample = [&] (double b) { return juce::jlimit (0, numSamples - 1, (int) ((b - from + offsetBeats) * spb)); };
        for (auto& n : previewNotes) // сначала note-off
        {
            const int ch = n.channel == 2 ? 2 : 1;
            const double end = juce::jmin (n.start + n.length, L - 0.0005);
            if (end >= from && end < to && previewSounding[(size_t) ch][(size_t) n.pitch])
            {
                out.addEvent (juce::MidiMessage::noteOff (ch, n.pitch), toSample (end));
                previewSounding[(size_t) ch][(size_t) n.pitch] = false;
            }
        }
        for (auto& n : previewNotes)
            if (n.start >= from && n.start < to)
            {
                const int ch = n.channel == 2 ? 2 : 1;
                out.addEvent (juce::MidiMessage::noteOn (ch, n.pitch, juce::jlimit (0.05f, 1.0f, n.velocity)), toSample (n.start));
                previewSounding[(size_t) ch][(size_t) n.pitch] = true;
            }

        // ударные по шестнадцатым
        if (drumsOn.load())
        {
            // стили: 0 поп, 1 EDM, 2 полутемп, 3 хаус, 4 латин/дембоу, 5 рок, 6 трэп, 7 DnB
            static const char* pat[8][5] = {
                { "x.......x.x.....", "....x.......x...", "",                 "x.x.x.x.x.x.x.x.", "" },
                { "x...x...x...x...", "",                 "....x.......x...", "",                 "..x...x...x...x." },
                { "x.........x.....", "........x.......", "",                 "x.x.x.x.x.x.x.x.", "" },
                { "x...x...x...x...", "",                 "....x.......x...", ".x.x.x.x.x.x.x.x", "..x...x...x...x." },
                { "x...x...x...x...", "...x..x....x..x.", "",                 "x.x.x.x.x.x.x.x.", "" },
                { "x.....x.x.......", "....x.......x...", "",                 "x.x.x.x.x.x.x.x.", "" },
                { "x......x..x.....", "",                 "........x.......", "xxxxxxxxxxxxxxxx", "" },
                { "x.........x.....", "....x.......x...", "",                 "x.x.x.x.x.x.x.x.", "" },
            };
            const int st = juce::jlimit (0, 7, drumStyle.load());
            const double bl = juce::jmax (0.25, barLen);
            for (long k = (long) std::ceil (from * 4.0 - 1e-9); k * 0.25 < to - 1e-9; ++k)
            {
                const double b = k * 0.25;
                const int step = (int) std::lround (std::fmod (b, bl) * 4.0) % 16;
                for (int piece = 0; piece < 5; ++piece)
                {
                    const char* row = pat[st][piece];
                    if (row[0] != 0 && row[step] == 'x' && drumHits.size() < 60)
                        drumHits.push_back ({ toSample (b), piece });
                }
            }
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
    armed.store (false);
    if (keepPosition && previewOn.load()) previewStopNotes.store (true);
    else previewReset.store (true);
    previewChase.store (true);
    previewPaused.store (false);
    silenced.store (false);
    previewOn.store (true);
}

void MelodyHelperProcessor::auditionNotes (const std::vector<int>& pitches, bool on)
{
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (on) silenced.store (false);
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

void MelodyHelperProcessor::pausePreview()
{
    if (! previewOn.load()) return;
    previewOn.store (false);
    armed.store (false);
    previewStopNotes.store (true);
    previewPaused.store (true);
}

void MelodyHelperProcessor::resumePreview()
{
    silenced.store (false);
    previewPaused.store (false);
    armed.store (false);
    previewChase.store (true);
    previewOn.store (true);
}

void MelodyHelperProcessor::stopPreview()
{
    previewPaused.store (false);
    previewOn.store (false);
    armed.store (false);
    previewReset.store (true);
}

void MelodyHelperProcessor::stopAllSound()
{
    stopPreview();
    silenced.store (true);
    hardStopReq.store (true);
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
    xml.setAttribute ("chordStyle", chordStyle.load());
    xml.setAttribute ("chordWidth", (double) chordWidth.load());
    xml.setAttribute ("chordMelodic", (double) chordMelodic.load());
    xml.setAttribute ("chordRandom", (double) chordRandom.load());
    xml.setAttribute ("melWidth", (double) melWidth.load());
    xml.setAttribute ("melMelodic", (double) melMelodic.load());
    xml.setAttribute ("melRandom", (double) melRandom.load());
    xml.setAttribute ("melOctave", melOctave.load());
    xml.setAttribute ("outputOn", outputOn.load());
    xml.setAttribute ("voiceOn", voiceOn.load());
    xml.setAttribute ("chordOctave", chordOctave.load());
    xml.setAttribute ("adventurous", (double) adventurous.load());
    xml.setAttribute ("soundsVersion", 5);
    xml.setAttribute ("melodyOn", melodyOn.load());
    xml.setAttribute ("melodyPreset", melodyPreset.load());
    xml.setAttribute ("chordPreset", chordPreset.load());
    xml.setAttribute ("drumsOn", drumsOn.load());
    xml.setAttribute ("drumKit", drumKit.load());
    xml.setAttribute ("drumLevel", (double) drumLevel.load());
    xml.setAttribute ("volume", (double) volume->get());
    for (auto& c : getChords())
    {
        auto* e = xml.createNewChildElement ("chord");
        e->setAttribute ("d", c.degree);
        e->setAttribute ("t", c.type);
        e->setAttribute ("s", c.start);
        e->setAttribute ("l", c.length);
        e->setAttribute ("v", c.var);
    }
    for (auto& n : getCapturedNotes())
    {
        auto* e = xml.createNewChildElement ("n");
        e->setAttribute ("p", n.pitch);
        e->setAttribute ("s", n.start);
        e->setAttribute ("l", n.length);
        e->setAttribute ("v", (double) n.velocity);
    }
    xml.setAttribute ("drumMask", drumMask.load());
    xml.setAttribute ("melExternal", melExternal.load());
    xml.setAttribute ("chordExternal", chordExternal.load());
    if (auto e = melSlot.saveState ("melSynth")) xml.addChildElement (e.release());
    if (auto e = chordSlot.saveState ("chordSynth")) xml.addChildElement (e.release());
    xml.setAttribute ("voiceGrid", voiceGrid.load());
    xml.setAttribute ("voiceStrength", (double) voiceStrength.load());
    xml.setAttribute ("voiceSnap", voiceSnap.load());
    if (micState != nullptr) xml.addChildElement (new juce::XmlElement (*micState));
    writeSession (xml);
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
        auto knob = [&xml] (const char* id) { return (float) juce::jlimit (0.0, 1.0, xml->getDoubleAttribute (id, 0.0)); };
        // 0.15: chordSpread (октавы) + chordColour (интервалы) → в 0.16 одна ручка ШИРИНА
        chordWidth.store (xml->hasAttribute ("chordWidth") ? knob ("chordWidth")
                                                            : juce::jmax (knob ("chordSpread"), knob ("chordColour")));
        chordMelodic.store (knob ("chordMelodic"));
        chordRandom.store (knob ("chordRandom"));
        melWidth.store (knob ("melWidth"));
        melMelodic.store (knob ("melMelodic"));
        melRandom.store (knob ("melRandom"));
        melOctave.store (juce::jlimit (-3, 3, xml->getIntAttribute ("melOctave", 0)));
        outputOn.store (xml->getBoolAttribute ("outputOn", true));
        voiceOn.store (xml->getBoolAttribute ("voiceOn", true));
        chordOctave.store (juce::jlimit (-3, 3, xml->getIntAttribute ("chordOctave", 0)));
        chordStyle.store (juce::jlimit (0, Chords::styleNames().size() - 1, xml->getIntAttribute ("chordStyle", 0)));
        adventurous.store ((float) xml->getDoubleAttribute ("adventurous", 0.3));
        // звуки поменялись в 0.5 — старые номера не переносим
        const bool newSounds = xml->getIntAttribute ("soundsVersion", 0) >= 5;
        melodyPreset.store (newSounds ? juce::jlimit (0, Sounds::numPresets() - 1, xml->getIntAttribute ("melodyPreset", 0)) : Sounds::defaultMelody());
        chordPreset.store (newSounds ? juce::jlimit (0, Sounds::numPresets() - 1, xml->getIntAttribute ("chordPreset", 1)) : Sounds::defaultChords());
        melodyOn.store (xml->getBoolAttribute ("melodyOn", true));
        drumsOn.store (xml->getBoolAttribute ("drumsOn", false));
        drumKit.store (xml->getIntAttribute ("drumKit", 0));
        drumLevel.store ((float) xml->getDoubleAttribute ("drumLevel", 0.8));
        *volume = (float) xml->getDoubleAttribute ("volume", 0.0);
        ChordList cl;
        for (auto* e : xml->getChildWithTagNameIterator ("chord"))
            cl.push_back ({ e->getIntAttribute ("d"), e->getIntAttribute ("t"), e->getDoubleAttribute ("s"), e->getDoubleAttribute ("l"),
                            e->getIntAttribute ("v") });
        setChords (cl);
        NoteList notes;
        for (auto* e : xml->getChildWithTagNameIterator ("n"))
            notes.push_back ({ e->getIntAttribute ("p"), e->getDoubleAttribute ("s"), e->getDoubleAttribute ("l"),
                               (float) e->getDoubleAttribute ("v", 0.8) });
        setCapturedNotes (notes);
        drumMask.store (xml->getIntAttribute ("drumMask", 0xF) & 0xF);
        drumKit.store (juce::jlimit (0, Sounds::drumKitNames().size() - 1, drumKit.load()));
        melExternal.store (xml->getBoolAttribute ("melExternal", false));
        chordExternal.store (xml->getBoolAttribute ("chordExternal", false));
        if (auto* e = xml->getChildByName ("melSynth")) melSlot.restoreState (*e);
        if (auto* e = xml->getChildByName ("chordSynth")) chordSlot.restoreState (*e);
        voiceGrid.store (juce::jlimit (0, 4, xml->getIntAttribute ("voiceGrid", 2)));
        voiceStrength.store ((float) xml->getDoubleAttribute ("voiceStrength", 1.0));
        voiceSnap.store (xml->getBoolAttribute ("voiceSnap", true));
        if (auto* m = xml->getChildByName ("DEVICESETUP")) micState = std::make_unique<juce::XmlElement> (*m);
        readSession (*xml);
    }
}

// ---- состояние окна (варианты, выбор, мелодия) ----
namespace
{
void writeNotes (juce::XmlElement& parent, const char* tag, const NoteList& notes)
{
    auto* list = parent.createNewChildElement (tag);
    for (auto& n : notes)
    {
        auto* e = list->createNewChildElement ("n");
        e->setAttribute ("p", n.pitch);
        e->setAttribute ("s", n.start);
        e->setAttribute ("l", n.length);
        e->setAttribute ("v", (double) n.velocity);
        if (n.channel != 1) e->setAttribute ("c", n.channel);
    }
}

NoteList readNotes (const juce::XmlElement* list)
{
    NoteList out;
    if (list == nullptr) return out;
    for (auto* e : list->getChildWithTagNameIterator ("n"))
    {
        MNote n;
        n.pitch = e->getIntAttribute ("p", 60);
        n.start = e->getDoubleAttribute ("s");
        n.length = e->getDoubleAttribute ("l", 0.5);
        n.velocity = (float) e->getDoubleAttribute ("v", 0.8);
        n.channel = e->getIntAttribute ("c", 1);
        out.push_back (n);
    }
    return out;
}
}

void MelodyHelperProcessor::writeSession (juce::XmlElement& xml) const
{
    const auto& s = session;
    auto* e = xml.createNewChildElement ("session");
    e->setAttribute ("dark", s.darkTheme);
    if (! s.analysis.valid) return;
    const auto& a = s.analysis;
    e->setAttribute ("keyRoot", a.keyRoot);
    e->setAttribute ("minor", a.minor);
    e->setAttribute ("lengthBeats", a.lengthBeats);
    e->setAttribute ("bars", a.bars);
    e->setAttribute ("bpb", a.beatsPerBar);
    e->setAttribute ("octaveLimit", a.octaveLimit);
    e->setAttribute ("center", a.center);
    e->setAttribute ("manualKey", a.manualKey);
    e->setAttribute ("density", a.density);
    e->setAttribute ("avgLength", a.avgLength);
    e->setAttribute ("sync", a.syncopation);
    e->setAttribute ("lowest", a.lowest);
    e->setAttribute ("highest", a.highest);
    e->setAttribute ("summary", a.summary);
    e->setAttribute ("selected", s.selected);
    e->setAttribute ("seed", juce::String (s.seed));
    e->setAttribute ("scratch", s.scratchMode);
    e->setAttribute ("info", s.info);
    e->setAttribute ("moodView", s.moodView);
    writeNotes (*e, "melody", s.melody);
    for (auto& v : s.variants)
    {
        auto* ve = e->createNewChildElement ("variant");
        ve->setAttribute ("title", v.title);
        ve->setAttribute ("kind", v.kind);
        ve->setAttribute ("desc", v.description);
        ve->setAttribute ("tip", v.tip);
        ve->setAttribute ("source", v.source);
        ve->setAttribute ("why", v.why);
        ve->setAttribute ("score", v.score);
        ve->setAttribute ("len", v.lengthBeats);
        ve->setAttribute ("mood", v.mood);
        writeNotes (*ve, "notes", v.notes);
        for (auto& c : v.chords)
        {
            auto* ce = ve->createNewChildElement ("chord");
            ce->setAttribute ("d", c.degree); ce->setAttribute ("t", c.type);
            ce->setAttribute ("s", c.start); ce->setAttribute ("l", c.length); ce->setAttribute ("v", c.var);
        }
    }
}

void MelodyHelperProcessor::readSession (const juce::XmlElement& xml)
{
    EditorSession s;
    if (auto* e = xml.getChildByName ("session"))
    {
        s.darkTheme = e->getBoolAttribute ("dark", false);
        if (e->hasAttribute ("keyRoot"))
        {
            auto& a = s.analysis;
            a.beatsPerBar = e->getDoubleAttribute ("bpb", 4.0);
            Analyzer::setKey (a, e->getIntAttribute ("keyRoot"), e->getBoolAttribute ("minor"));
            a.lengthBeats = e->getDoubleAttribute ("lengthBeats", 4.0);
            a.bars = e->getIntAttribute ("bars", 1);
            a.octaveLimit = e->getIntAttribute ("octaveLimit");
            a.center = e->getIntAttribute ("center", 66);
            a.manualKey = e->getBoolAttribute ("manualKey");
            a.density = e->getDoubleAttribute ("density", 1.0);
            a.avgLength = e->getDoubleAttribute ("avgLength", 0.5);
            a.syncopation = e->getDoubleAttribute ("sync");
            a.lowest = e->getIntAttribute ("lowest", 60);
            a.highest = e->getIntAttribute ("highest", 72);
            a.summary = e->getStringAttribute ("summary");
            a.valid = true;
            s.selected = e->getIntAttribute ("selected", -1);
            s.seed = e->getStringAttribute ("seed", "1").getLargeIntValue();
            s.scratchMode = e->getBoolAttribute ("scratch");
            s.info = e->getStringAttribute ("info");
            s.moodView = e->getIntAttribute ("moodView", -1);
            s.melody = readNotes (e->getChildByName ("melody"));
            for (auto* ve : e->getChildWithTagNameIterator ("variant"))
            {
                Variant v;
                v.title = ve->getStringAttribute ("title");
                v.kind = ve->getStringAttribute ("kind");
                v.description = ve->getStringAttribute ("desc");
                v.tip = ve->getStringAttribute ("tip");
                v.source = ve->getStringAttribute ("source");
                v.why = ve->getStringAttribute ("why");
                v.score = ve->getDoubleAttribute ("score");
                v.lengthBeats = ve->getDoubleAttribute ("len", a.lengthBeats);
                v.notes = readNotes (ve->getChildByName ("notes"));
                v.mood = ve->getIntAttribute ("mood", -1);
                for (auto* ce : ve->getChildWithTagNameIterator ("chord"))
                    v.chords.push_back ({ ce->getIntAttribute ("d"), ce->getIntAttribute ("t"),
                                         ce->getDoubleAttribute ("s"), ce->getDoubleAttribute ("l", 4.0), ce->getIntAttribute ("v") });
                s.variants.push_back (std::move (v));
            }
            if (s.selected >= (int) s.variants.size()) s.selected = -1;
            s.chords = getChords();
        }
    }
    session = std::move (s);
    ++sessionLoads;
}

juce::AudioProcessorEditor* MelodyHelperProcessor::createEditor() { return new MelodyHelperEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MelodyHelperProcessor(); }
