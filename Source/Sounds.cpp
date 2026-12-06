#include "Sounds.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "BinaryData.h"
#include <cmath>

namespace Sounds
{
const std::vector<Preset>& presets()
{
    //   name             group        sample     sine  saw  sqr  uni det  cut    res   fEnv  fDec  a      d     s     r     sub   gain
    static const std::vector<Preset> list {
        { "Рояль",         "Клавишные", "piano",   0,    0,   0,   1,  0,   0,     0,    0,    0,    .001f, .1f,  1,    .35f, 0,    1.0f },
        { "Электропиано",  "Клавишные", "epiano",  0,    0,   0,   1,  0,   0,     0,    0,    0,    .001f, .1f,  1,    .3f,  0,    1.0f },
        { "Вибрафон",      "Перкуссия", "vibes",   0,    0,   0,   1,  0,   0,     0,    0,    0,    .001f, .1f,  1,    .6f,  0,    1.0f },
        { "Маримба",       "Перкуссия", "marimba", 0,    0,   0,   1,  0,   0,     0,    0,    0,    .001f, .1f,  1,    .2f,  0,    1.0f },
        { "Арфа",          "Струнные",  "harp",    0,    0,   0,   1,  0,   0,     0,    0,    0,    .001f, .1f,  1,    .6f,  0,    1.0f },
        { "Мягкий пэд",    "Синты",     nullptr,   .2f,  .5f, 0,   6,  14,  1400,  .05f, 500,  1.5f, .5f,   1.2f, .85f, 1.4f, 0,    0.9f },
        { "Плак",          "Синты",     nullptr,   .15f, .6f, 0,   3,  9,   700,   .1f,  4500, .18f, .001f, .45f, 0,    .35f, 0,    1.0f },
        { "Тёплый лид",    "Синты",     nullptr,   .2f,  .6f, .1f, 2,  7,   2600,  .15f, 1500, .35f, .01f,  .3f,  .85f, .2f,  0,    0.8f },
        { "Бас",           "Бас",       nullptr,   .4f,  .5f, 0,   1,  0,   500,   .15f, 900,  .2f,  .003f, .3f,  .8f,  .12f, .5f,  1.0f },
    };
    return list;
}

int numPresets() { return (int) presets().size(); }
int defaultMelody() { return 0; }
int defaultChords() { return 1; }

juce::StringArray drumKitNames()
{
    return { juce::String::fromUTF8 ("Электро"), juce::String::fromUTF8 ("808 / Трэп"),
             juce::String::fromUTF8 ("Акустика"), "Lo-fi",
             juce::String::fromUTF8 ("Трэп (саб-808)"), "TR-808", "TR-909", juce::String::fromUTF8 ("Синт-кит"),
             juce::String::fromUTF8 ("Фонк (дисторшн)"), "EDM / Big Room", juce::String::fromUTF8 ("Tape (тёплый)") };
}
}

// ================= Сэмплы =================
SampleLibrary& SampleLibrary::get()
{
    static SampleLibrary lib;
    return lib;
}

SampleLibrary::SampleLibrary()
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const char* resName = BinaryData::namedResourceList[i];
        const juce::String file = BinaryData::getNamedResourceOriginalFilename (resName);
        if (! file.endsWithIgnoreCase (".flac")) continue;
        int size = 0;
        const char* data = BinaryData::getNamedResource (resName, size);
        std::unique_ptr<juce::AudioFormatReader> reader (
            fm.createReaderFor (std::make_unique<juce::MemoryInputStream> (data, (size_t) size, false)));
        if (reader == nullptr) continue;

        SampleZone z;
        z.sampleRate = reader->sampleRate;
        z.data.setSize (1, (int) reader->lengthInSamples);
        reader->read (&z.data, 0, (int) reader->lengthInSamples, 0, true, false);

        const auto base = file.upToLastOccurrenceOf (".", false, false); // piano_60_c-4 / drum_clap
        const auto parts = juce::StringArray::fromTokens (base, "_", "");
        if (parts[0] == "drum") { drums[base.fromFirstOccurrenceOf ("drum_", false, false)] = std::move (z); continue; }
        if (parts.size() < 3) continue;
        z.root = parts[1].getIntValue();
        z.cents = (float) parts[2].substring (1).getIntValue();
        instruments[parts[0]].push_back (std::move (z));
    }
    for (auto& kv : instruments)
        std::sort (kv.second.begin(), kv.second.end(), [] (const SampleZone& a, const SampleZone& b) { return a.root < b.root; });
}

const std::vector<SampleZone>* SampleLibrary::zones (const juce::String& key) const
{
    auto it = instruments.find (key);
    return it == instruments.end() ? nullptr : &it->second;
}

const SampleZone* SampleLibrary::drum (const juce::String& key) const
{
    auto it = drums.find (key);
    return it == drums.end() ? nullptr : &it->second;
}

// ================= Голос =================
namespace
{
inline double polyBlep (double t, double dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}

// TPT state-variable фильтр (устойчивый на любых частотах), выход LP
inline double svfLP (double x, double g, double k, double& ic1, double& ic2)
{
    const double a1 = 1.0 / (1.0 + g * (g + k));
    const double v3 = x - ic2;
    const double v1 = a1 * ic1 + g * a1 * v3;
    const double v2 = ic2 + g * v1;
    ic1 = 2.0 * v1 - ic1;
    ic2 = 2.0 * v2 - ic2;
    return v2;
}
}

void PresetVoice::startNote (int note, float vel, juce::SynthesiserSound*, int)
{
    const auto& list = Sounds::presets();
    p = &list[(size_t) juce::jlimit (0, (int) list.size() - 1, preset.load())];
    sr = getSampleRate();
    freq = juce::MidiMessage::getMidiNoteInHertz (note);
    velocity = juce::jlimit (0.1f, 1.0f, vel);
    t = 0;
    zone = nullptr;

    if (p->sampleKey != nullptr)
        if (auto* zs = SampleLibrary::get().zones (p->sampleKey))
        {
            int best = 1000;
            for (auto& z : *zs)
            {
                const int dist = std::abs (note - z.root) * 2 + (z.root > note ? 1 : 0);
                if (dist < best) { best = dist; zone = &z; }
            }
            if (zone != nullptr)
            {
                pos = 0;
                rate = std::pow (2.0, (note - zone->root - zone->cents / 100.0) / 12.0) * zone->sampleRate / sr;
            }
        }

    phase = subPhase = 0;
    for (size_t i = 0; i < uniPhase.size(); ++i) uniPhase[i] = rng.nextDouble();
    ic1 = ic2 = ic1b = ic2b = 0;
    adsr.setSampleRate (sr);
    adsr.setParameters ({ p->a, p->d, p->s, p->r });
    adsr.noteOn();
}

void PresetVoice::stopNote (float, bool allowTail)
{
    if (allowTail) adsr.noteOff();
    else { adsr.reset(); clearCurrentNote(); }
}

void PresetVoice::renderNextBlock (juce::AudioBuffer<float>& out, int start, int num)
{
    if (! isVoiceActive() || p == nullptr) return;
    const bool stereo = out.getNumChannels() > 1;

    if (zone != nullptr) // ---- сэмплер ----
    {
        const float* d = zone->data.getReadPointer (0);
        const int len = zone->data.getNumSamples();
        const float amp = 0.4f * p->gain * (0.25f + 0.75f * velocity * velocity);
        for (int i = 0; i < num; ++i)
        {
            const int i0 = (int) pos;
            if (i0 + 2 >= len) { adsr.reset(); clearCurrentNote(); break; }
            const double f = pos - i0; // кубическая интерполяция Эрмита
            const double xm1 = d[juce::jmax (0, i0 - 1)], x0 = d[i0], x1 = d[i0 + 1], x2 = d[i0 + 2];
            const double c1 = 0.5 * (x1 - xm1), c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2, c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
            const float s = (float) (((c3 * f + c2) * f + c1) * f + x0) * amp * adsr.getNextSample();
            out.addSample (0, start + i, s);
            if (stereo) out.addSample (1, start + i, s);
            pos += rate;
            if (! adsr.isActive()) { clearCurrentNote(); break; }
        }
        return;
    }

    // ---- синтезатор ----
    const double twoPi = juce::MathConstants<double>::twoPi;
    const double dt = 1.0 / sr;
    const int uni = juce::jlimit (1, 7, p->unison);
    const double k = 2.0 - 1.9 * p->reso;

    for (int i = 0; i < num; ++i)
    {
        const double inc = freq * dt;
        double l = 0, r = 0;
        if (p->sine > 0) { const double s = p->sine * std::sin (twoPi * phase); l += s; r += s; }
        if (p->square > 0)
        {
            double sq = phase < 0.5 ? 1.0 : -1.0;
            sq += polyBlep (phase, inc);
            sq -= polyBlep (std::fmod (phase + 0.5, 1.0), inc);
            l += p->square * 0.6 * sq; r += p->square * 0.6 * sq;
        }
        if (p->saw > 0)
            for (int u = 0; u < uni; ++u)
            {
                const double cents = uni == 1 ? 0.0 : p->detune * (2.0 * u / (uni - 1) - 1.0);
                const double uinc = inc * std::pow (2.0, cents / 1200.0);
                double& ph = uniPhase[(size_t) u];
                const double saw = (2.0 * ph - 1.0) - polyBlep (ph, uinc);
                const double pan = uni == 1 ? 0.5 : (double) u / (uni - 1);
                const double w = p->saw / std::sqrt ((double) uni) * 1.41;
                l += saw * w * std::sqrt (1.0 - pan);
                r += saw * w * std::sqrt (pan);
                ph += uinc;
                if (ph >= 1.0) ph -= 1.0;
            }
        if (p->subOctave > 0) { const double s = p->subOctave * std::sin (twoPi * subPhase); l += s; r += s; }

        double cut = p->cutoff + p->filterEnv * velocity * std::exp (-t / juce::jmax (0.01f, p->filterDecay));
        cut = juce::jlimit (30.0, sr * 0.45, cut);
        const double g = std::tan (juce::MathConstants<double>::pi * cut / sr);
        l = svfLP (l, g, k, ic1, ic2);
        r = svfLP (r, g, k, ic1b, ic2b);

        const float env = adsr.getNextSample() * 0.3f * p->gain * (0.3f + 0.7f * velocity);
        if (stereo)
        {
            out.addSample (0, start + i, (float) l * env);
            out.addSample (1, start + i, (float) r * env);
        }
        else out.addSample (0, start + i, (float) (0.5 * (l + r)) * env);

        phase += inc;          if (phase >= 1.0) phase -= 1.0;
        subPhase += inc * 0.5; if (subPhase >= 1.0) subPhase -= 1.0;
        t += dt;
        if (! adsr.isActive()) { clearCurrentNote(); break; }
    }
}

// ================= Ударные =================
void DrumMachine::trigger (int piece, float velocity, int kit)
{
    if (piece == HatClosed)
        for (auto& v : voices) if (v.active && v.piece == HatOpen) v.active = false;
    Hit* slot = &voices[0];
    for (auto& v : voices) if (! v.active) { slot = &v; break; }
    *slot = Hit();
    slot->active = true; slot->piece = piece; slot->kit = kit; slot->vel = velocity;

    const char* key = nullptr;
    double pitch = 1.0;
    static const char* kitKeys[] = { "trap", "x808", "x909", "synth", "phonk", "edm", "tape" };
    static const char* pieceKeys[] = { "kick", "snare", "clap", "hatc", "hato" };
    if (kit >= 4 && kit < 4 + 7 && piece >= 0 && piece < NumPieces)
    {
        const auto k = juce::String (kitKeys[kit - 4]) + "-" + pieceKeys[piece];
        if (auto* z = SampleLibrary::get().drum (k))
        {
            slot->z = z;
            slot->rate = z->sampleRate / sr;
            return;
        }
    }
    switch (piece)
    {
        case Snare:     key = "snare"; pitch = kit == 1 ? 1.15 : 1.0; break;
        case Clap:      key = kit == 2 ? "clap2" : "clap"; break;
        case HatClosed: key = "hatc"; pitch = kit == 1 ? 1.25 : 1.0; break;
        case HatOpen:   key = "hato"; break;
        default: break;
    }
    if (key != nullptr)
        if (auto* z = SampleLibrary::get().drum (key))
        {
            slot->z = z;
            slot->rate = pitch * z->sampleRate / sr;
        }
}

void DrumMachine::render (juce::AudioBuffer<float>& out, int start, int num, float gain)
{
    const double dt = 1.0 / sr;
    const double twoPi = juce::MathConstants<double>::twoPi;
    for (auto& h : voices)
    {
        if (! h.active) continue;
        for (int i = 0; i < num; ++i)
        {
            double s = 0;
            if (h.piece == Kick && h.z == nullptr)
            {
                // чистая бочка: синус со спадом высоты, мягкая сатурация
                const double f0 = h.kit == 1 ? 110 : h.kit == 2 ? 95 : 140, f1 = h.kit == 1 ? 42 : 48;
                const double len = h.kit == 1 ? 1.1 : h.kit == 2 ? 0.35 : 0.5;
                const double f = f1 + (f0 - f1) * std::exp (-h.t / 0.035);
                h.ph += f * dt;
                s = std::tanh (1.6 * std::sin (twoPi * h.ph) * std::exp (-h.t / (len * 0.4)));
                if (h.t > len) h.active = false;
            }
            else if (h.z != nullptr)
            {
                const int i0 = (int) h.pos;
                const int len = h.z->data.getNumSamples();
                const bool shortHat = h.piece == HatClosed && h.kit < 4;   // старые киты: открытый сэмпл укорачиваем
                if (i0 + 1 >= len || (shortHat && h.t > 0.12)) { h.active = false; break; }
                const float* d = h.z->data.getReadPointer (0);
                s = d[i0] + (d[i0 + 1] - d[i0]) * (h.pos - i0);
                if (shortHat) s *= std::exp (-h.t / 0.05);
                h.pos += h.rate;
            }
            else { h.active = false; break; }

            if (h.kit == 3) { h.lp += 0.2 * (s - h.lp); s = h.lp * 1.4; } // lo-fi: глуше
            const float v = (float) (s * h.vel * gain * 0.45);
            for (int ch = 0; ch < out.getNumChannels(); ++ch) out.addSample (ch, start + i, v);
            h.t += dt;
            if (! h.active) break;
        }
    }
}
