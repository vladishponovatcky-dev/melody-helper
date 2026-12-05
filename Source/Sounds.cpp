#include "Sounds.h"
#include <cmath>

namespace Sounds
{
const std::vector<Preset>& presets()
{
    //            name              group          sine  saw  sqr  tri  noise uni det  fmR  fmI  fmD  pR    pL    cut    res  fEnv   fDec a      d     s     r     pDrop pDec  vib   gain
    static const std::vector<Preset> list {
        { "Простой синт",     "Базовый",      .55f, .35f, 0,   0,   0,    1,  0,   0,   0,   0,   0,    0,    4000,  0,   0,     0,   .005f, .25f, .55f, .15f, 0,    0,    0,    1.0f },
        { "Пианино",          "Клавишные",    .8f,  .1f,  0,   0,   0,    1,  0,   1,   .8f, .3f, 2,    .35f, 2500,  0,   3000,  .4f, .002f, 1.5f, 0,    .35f, 0,    0,    0,    1.1f },
        { "Электропиано",     "Клавишные",    1,    0,    0,   0,   0,    1,  0,   1,   2.2f,.6f, 0,    0,    8000,  0,   0,     0,   .003f, 1.8f, .2f,  .3f,  0,    0,    0,    0.9f },
        { "Орган",            "Клавишные",    .6f,  0,    .1f, 0,   0,    1,  0,   0,   0,   0,   2,    .4f,  6000,  0,   0,     0,   .01f,  .1f,  1,    .08f, 0,    0,    0,    0.8f },
        { "Плак",             "Лиды",         0,    .8f,  0,   0,   0,    2,  8,   0,   0,   0,   0,    0,    400,   .15f,6000,  .15f,.001f, .35f, 0,    .2f,  0,    0,    0,    1.1f },
        { "Лид пила",         "Лиды",         0,    .8f,  0,   0,   0,    2,  12,  0,   0,   0,   0,    0,    3500,  .2f, 2000,  .3f, .005f, .3f,  .8f,  .15f, 0,    0,    .1f,  0.8f },
        { "Суперсо",          "Лиды",         0,    .7f,  0,   0,   0,    5,  25,  0,   0,   0,   0,    0,    6000,  0,   2000,  .5f, .01f,  .4f,  .85f, .3f,  0,    0,    0,    0.7f },
        { "Квадрат",          "Лиды",         0,    0,    .6f, 0,   0,    1,  0,   0,   0,   0,   0,    0,    3000,  .1f, 2000,  .3f, .005f, .2f,  .8f,  .15f, 0,    0,    .05f, 0.8f },
        { "Чип 8-бит",        "Лиды",         0,    0,    .7f, 0,   0,    1,  0,   0,   0,   0,   0,    0,    12000, 0,   0,     0,   .001f, .1f,  .7f,  .05f, 0,    0,    0,    0.6f },
        { "Пэд",              "Пэды",         0,    .6f,  0,   0,   0,    4,  18,  0,   0,   0,   0,    0,    1500,  0,   800,   1.5f,.6f,   1,    .8f,  1.2f, 0,    0,    0,    0.8f },
        { "Струнные",         "Пэды",         0,    .7f,  0,   0,   0,    3,  10,  0,   0,   0,   0,    0,    2500,  0,   0,     0,   .25f,  .5f,  .85f, .5f,  0,    0,    .12f, 0.8f },
        { "Маримба",          "Перкуссия",    1,    0,    0,   0,   0,    1,  0,   0,   0,   0,   4,    .4f,  8000,  0,   0,     0,   .001f, .5f,  0,    .2f,  0,    0,    0,    1.2f },
        { "Колокол",          "Перкуссия",    1,    0,    0,   0,   0,    1,  0,   3.5f,3,   1.2f,0,    0,    10000, 0,   0,     0,   .001f, 2.5f, 0,    1,    0,    0,    0,    0.9f },
        { "Стил-пэн",         "Перкуссия",    1,    0,    0,   0,   0,    1,  0,   2,   1.2f,.3f, 2.76f,.3f,  9000,  0,   0,     0,   .002f, .9f,  0,    .3f,  0,    0,    0,    1.0f },
        { "Флейта",           "Духовые",      .9f,  0,    0,   .2f, .06f, 1,  0,   0,   0,   0,   0,    0,    5000,  0,   0,     0,   .08f,  .2f,  .9f,  .2f,  0,    0,    .15f, 0.9f },
        { "Бас",              "Бас",          .5f,  .6f,  0,   0,   0,    1,  0,   0,   0,   0,   0,    0,    600,   .2f, 1200,  .2f, .003f, .3f,  .7f,  .1f,  0,    0,    0,    1.0f },
        { "808",              "Бас",          1,    0,    0,   0,   0,    1,  0,   0,   0,   0,   0,    0,    3000,  0,   0,     0,   .001f, 1.5f, .3f,  .4f,  12,   .06f, 0,    1.3f },
    };
    return list;
}

int numPresets() { return (int) presets().size(); }

juce::StringArray drumKitNames()
{
    return { juce::String::fromUTF8 ("909 / Хаус"), juce::String::fromUTF8 ("808 / Трэп"),
             juce::String::fromUTF8 ("Акустика"), "Lo-fi" };
}
}

// ================= Голос синтезатора =================
void PresetVoice::startNote (int note, float vel, juce::SynthesiserSound*, int)
{
    const auto& list = Sounds::presets();
    p = &list[(size_t) juce::jlimit (0, (int) list.size() - 1, preset.load())];
    sr = getSampleRate();
    freq = juce::MidiMessage::getMidiNoteInHertz (note);
    phase = modPhase = partPhase = vibPhase = 0;
    for (size_t i = 0; i < uniPhase.size(); ++i) uniPhase[i] = rng.nextDouble();
    low = band = 0;
    t = 0;
    velocity = juce::jlimit (0.15f, 1.0f, vel);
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
    const double twoPi = juce::MathConstants<double>::twoPi;
    const double dt = 1.0 / sr;
    const int uni = juce::jlimit (1, 5, p->unison);

    for (int i = 0; i < num; ++i)
    {
        double f = freq;
        if (p->pitchDrop > 0) f *= std::pow (2.0, p->pitchDrop * std::exp (-t / juce::jmax (0.001f, p->pitchDecay)) / 12.0);
        if (p->vibrato > 0 && t > 0.15) f *= std::pow (2.0, p->vibrato * std::sin (twoPi * vibPhase) / 12.0);
        const double inc = f * dt;

        double s = 0;
        // синус (+ FM)
        if (p->sine > 0)
        {
            double mod = 0;
            if (p->fmIndex > 0)
                mod = p->fmIndex * std::exp (-t / juce::jmax (0.01f, p->fmDecay)) * velocity * std::sin (twoPi * modPhase);
            s += p->sine * std::sin (twoPi * phase + mod);
        }
        if (p->tri > 0) s += p->tri * (1.0 - 4.0 * std::abs (phase - 0.5));
        if (p->square > 0) s += p->square * (phase < 0.5 ? 0.7 : -0.7);
        if (p->saw > 0)
        {
            double acc = 0;
            for (int u = 0; u < uni; ++u)
            {
                acc += 2.0 * uniPhase[(size_t) u] - 1.0;
                const double cents = uni == 1 ? 0.0 : p->detune * (2.0 * u / (uni - 1) - 1.0);
                uniPhase[(size_t) u] += inc * std::pow (2.0, cents / 1200.0);
                if (uniPhase[(size_t) u] >= 1.0) uniPhase[(size_t) u] -= 1.0;
            }
            s += p->saw * acc / std::sqrt ((double) uni);
        }
        if (p->partialLevel > 0)
            s += p->partialLevel * std::exp (-t / 0.4) * std::sin (twoPi * partPhase);
        if (p->noise > 0) s += p->noise * (rng.nextFloat() * 2.0f - 1.0f);

        // фильтр (state variable, LP)
        double cut = p->cutoff + p->filterEnv * velocity * std::exp (-t / juce::jmax (0.01f, p->filterDecay));
        cut = juce::jlimit (40.0, sr * 0.16, cut); // устойчивость SVF
        const double fc = 2.0 * std::sin (juce::MathConstants<double>::pi * cut / sr);
        const double q = 1.0 - 0.9 * p->reso;
        low += fc * band;
        const double high = s - low - q * band;
        band += fc * high;
        if (! std::isfinite (low)) { low = band = 0; }

        const float v = (float) (low * 0.32 * p->gain * velocity) * adsr.getNextSample();
        for (int ch = 0; ch < out.getNumChannels(); ++ch) out.addSample (ch, start + i, v);

        phase += inc;             if (phase >= 1.0) phase -= 1.0;
        modPhase += inc * p->fmRatio; if (modPhase >= 1.0) modPhase -= std::floor (modPhase);
        partPhase += inc * p->partialRatio; if (partPhase >= 1.0) partPhase -= std::floor (partPhase);
        vibPhase += 5.5 * dt;     if (vibPhase >= 1.0) vibPhase -= 1.0;
        t += dt;
        if (! adsr.isActive()) { clearCurrentNote(); break; }
    }
}

// ================= Ударные =================
void DrumMachine::trigger (int piece, float velocity, int kit)
{
    // закрытый хэт глушит открытый
    if (piece == HatClosed)
        for (auto& v : voices) if (v.active && v.piece == HatOpen) v.active = false;
    Hit* slot = &voices[0];
    for (auto& v : voices) if (! v.active) { slot = &v; break; }
    *slot = Hit();
    slot->active = true; slot->piece = piece; slot->kit = kit; slot->vel = velocity;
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
            double s = 0, len = 0.3;
            const double n = rng.nextFloat() * 2.0 - 1.0;
            switch (h.piece)
            {
                case Kick:
                {
                    const double f0 = h.kit == 1 ? 120 : h.kit == 2 ? 110 : 160, f1 = h.kit == 1 ? 45 : 50;
                    len = h.kit == 1 ? 0.9 : h.kit == 2 ? 0.35 : 0.45;
                    const double f = f1 + (f0 - f1) * std::exp (-h.t / 0.04);
                    h.ph += f * dt;
                    s = std::sin (twoPi * h.ph) * std::exp (-h.t / (len * 0.35));
                    if (h.t < 0.004) s += n * 0.4; // щелчок
                    break;
                }
                case Snare:
                {
                    len = h.kit == 2 ? 0.25 : 0.2;
                    h.ph += 185.0 * dt;
                    const double tone = std::sin (twoPi * h.ph) * std::exp (-h.t / 0.05);
                    h.hp = n - h.prevNoise; h.prevNoise = n; // простейший HP
                    s = 0.5 * tone + 0.7 * h.hp * std::exp (-h.t / (len * 0.4));
                    break;
                }
                case Clap:
                {
                    len = 0.3;
                    const double tt = h.t;
                    double env = std::exp (-tt / 0.08);
                    if (tt < 0.03) env = std::exp (-std::fmod (tt, 0.01) / 0.003);
                    h.lp += 0.35 * (n - h.lp);               // полосовой: LP...
                    const double bp = n - h.lp;              // ...минус низ
                    s = 0.9 * bp * env;
                    break;
                }
                case HatClosed:
                case HatOpen:
                {
                    len = h.piece == HatOpen ? 0.35 : 0.06;
                    h.hp = n - h.prevNoise; h.prevNoise = n;
                    s = 0.5 * h.hp * std::exp (-h.t / (len * 0.35));
                    break;
                }
                default: break;
            }
            if (h.kit == 3) { h.lofi += 0.25 * (s - h.lofi); s = h.lofi * 1.3; } // lo-fi: глуше
            const float v = (float) (s * h.vel * gain * 0.5);
            for (int ch = 0; ch < out.getNumChannels(); ++ch) out.addSample (ch, start + i, v);
            h.t += dt;
            if (h.t > len) { h.active = false; break; }
        }
    }
}
