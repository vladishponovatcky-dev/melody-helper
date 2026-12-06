#include "VoiceRecorder.h"
#include "VoiceToMidi.h"

double VoiceRecorder::Take::secToPpq (double sec) const
{
    if (cps.empty()) return sec * 2.0;
    const double idx = sec * sr;
    // последняя метка не позже idx
    size_t lo = 0, hi = cps.size();
    while (hi - lo > 1)
    {
        const size_t mid = (lo + hi) / 2;
        if (cps[mid].index <= idx) lo = mid; else hi = mid;
    }
    const auto& c = cps[lo];
    return c.ppq + (idx - c.index) / sr * c.bpm / 60.0;
}

void VoiceRecorder::allocate (double maxSeconds)
{
    if (! buf.empty()) return;
    buf.assign ((size_t) (maxSeconds * 16100.0), 0.0f);
    cps.assign (200000, {});
}

void VoiceRecorder::start()
{
    allocate();
    if (state.load() == Done) takeResult();
    stopReq = false;
    startReq = true;
}

void VoiceRecorder::stop()
{
    if (state.load() == Recording) stopReq = true;
    startReq = false;
}

void VoiceRecorder::resetTake()
{
    writePos = 0; numCps = 0; accN = 0; acc = 0.0f;
    freePpq = 0.0; lastPpq = -1.0;
}

void VoiceRecorder::process (const float* mono, int n, double srIn, bool hostPlaying, double ppq, double bpm)
{
    // уровень для индикатора
    float pk = 0.0f;
    for (int i = 0; i < n; ++i) pk = std::max (pk, std::abs (mono[i]));
    level = std::max (pk, level.load() * 0.9f);

    if (bpm <= 0.0) bpm = 120.0;
    if (startReq.exchange (false))
    {
        resetTake();
        decim = std::max (1, (int) std::lround (srIn / 16000.0));
        outSr = srIn / decim;
        synced = hostPlaying;
        state = Recording;
    }
    if (state.load() != Recording || buf.empty()) return;

    if (stopReq.exchange (false)) { state = Done; return; }
    if (synced.load())
    {
        // FL остановили или петля вернулась к началу — дубль закончен
        if (! hostPlaying || (lastPpq >= 0.0 && ppq < lastPpq - 0.05)) { state = Done; return; }
    }
    else if (hostPlaying)
    {
        // запись шла без FL, а FL запустили — начинаем заново, уже под такты проекта
        resetTake();
        synced = true;
    }

    const double blockPpq = synced.load() ? ppq : freePpq;
    const int nc = numCps.load();
    if (nc < (int) cps.size()) { cps[(size_t) nc] = { writePos.load(), blockPpq, bpm }; numCps = nc + 1; }
    lastPpq = blockPpq;
    freePpq += n / srIn * bpm / 60.0;

    int wp = writePos.load();
    for (int i = 0; i < n; ++i)
    {
        acc += mono[i];
        if (++accN >= decim)
        {
            if (wp >= (int) buf.size()) { state = Done; break; }
            buf[(size_t) wp++] = acc / (float) accN;
            acc = 0.0f; accN = 0;
        }
    }
    writePos = wp;
}

VoiceRecorder::Take VoiceRecorder::takeResult()
{
    Take t;
    if (state.load() != Done) return t;
    const int wp = writePos.load(), nc = numCps.load();
    t.x.assign (buf.begin(), buf.begin() + wp);
    t.cps.assign (cps.begin(), cps.begin() + nc);
    t.sr = outSr.load();
    t.synced = synced.load();
    state = Idle;
    return t;
}

float VoiceRecorder::livePitchHz() const
{
    if (state.load() != Recording) return 0.0f;
    const double s = outSr.load();
    const int win = (int) (s * 0.045), wp = writePos.load();
    if (wp < win) return 0.0f;
    return VoiceToMidi::pitchOf (buf.data() + wp - win, win, s);
}

// ================= Микрофон =================
MicInput::MicInput() { ring.assign ((size_t) fifo.getTotalSize(), 0.0f); }
MicInput::~MicInput() { close(); }

juce::String MicInput::open (const juce::XmlElement* saved)
{
    close();
    auto err = manager.initialise (2, 0, saved, true);
    if (err.isNotEmpty()) return err;
    if (manager.getCurrentAudioDevice() == nullptr) return juce::String::fromUTF8 ("Нет устройства ввода");
    manager.addAudioCallback (this);
    opened = true;
    return {};
}

void MicInput::close()
{
    if (opened.exchange (false)) manager.removeAudioCallback (this);
    manager.closeAudioDevice();
}

juce::String MicInput::deviceName() const
{
    if (auto* d = const_cast<juce::AudioDeviceManager&> (manager).getCurrentAudioDevice()) return d->getName();
    return {};
}

void MicInput::audioDeviceAboutToStart (juce::AudioIODevice* d)
{
    if (d != nullptr) sr = d->getCurrentSampleRate();
    fifo.reset();
}

void MicInput::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n,
                                                  const juce::AudioIODeviceCallbackContext&)
{
    for (int c = 0; c < numOut; ++c) if (out[c] != nullptr) juce::FloatVectorOperations::clear (out[c], n);
    int active = 0;
    for (int c = 0; c < numIn; ++c) if (in[c] != nullptr) ++active;
    if (active == 0) return;
    int s1, n1, s2, n2;
    fifo.prepareToWrite (n, s1, n1, s2, n2);
    auto mix = [&] (int dst, int count, int offset)
    {
        for (int i = 0; i < count; ++i)
        {
            float v = 0.0f;
            for (int c = 0; c < numIn; ++c) if (in[c] != nullptr) v += in[c][offset + i];
            ring[(size_t) (dst + i)] = v / (float) active;
        }
    };
    mix (s1, n1, 0);
    mix (s2, n2, n1);
    fifo.finishedWrite (n1 + n2);
}

int MicInput::pull (float* dst, int maxSamples)
{
    int s1, n1, s2, n2;
    fifo.prepareToRead (maxSamples, s1, n1, s2, n2);
    if (n1 > 0) std::copy (ring.begin() + s1, ring.begin() + s1 + n1, dst);
    if (n2 > 0) std::copy (ring.begin() + s2, ring.begin() + s2 + n2, dst + n1);
    fifo.finishedRead (n1 + n2);
    return n1 + n2;
}
