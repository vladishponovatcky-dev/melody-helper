#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

// ================= Библиотека звуков (всё синтезируется, без сэмплов) =================
struct Preset
{
    const char* name;
    const char* group;
    float sine, saw, square, tri, noise;
    int unison; float detune;                 // голоса пилы и расстройка (центы)
    float fmRatio, fmIndex, fmDecay;          // FM: отношение, глубина, затухание (сек)
    float partialRatio, partialLevel;         // дополнительный обертон (маримба, колокол, орган)
    float cutoff, reso, filterEnv, filterDecay; // фильтр LP (Гц), резонанс 0..1, огибающая фильтра (Гц), её затухание (сек)
    float a, d, s, r;                         // ADSR (сек, уровень)
    float pitchDrop, pitchDecay;              // спад высоты (полутона, сек) — 808/плаки
    float vibrato;                            // глубина вибрато (полутона)
    float gain;
};

namespace Sounds
{
    const std::vector<Preset>& presets();
    int numPresets();
    juce::StringArray drumKitNames();
}

class PresetSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

class PresetVoice : public juce::SynthesiserVoice
{
public:
    explicit PresetVoice (std::atomic<int>& presetIndex) : preset (presetIndex) {}
    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<PresetSound*> (s) != nullptr; }
    void startNote (int note, float vel, juce::SynthesiserSound*, int) override;
    void stopNote (float, bool allowTail) override;
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}
    using juce::SynthesiserVoice::renderNextBlock;
    void renderNextBlock (juce::AudioBuffer<float>&, int start, int num) override;

private:
    std::atomic<int>& preset;
    const Preset* p = nullptr;
    double freq = 440, sr = 44100;
    double phase = 0, modPhase = 0, partPhase = 0, vibPhase = 0;
    std::array<double, 5> uniPhase {};
    double low = 0, band = 0;  // фильтр
    double t = 0;              // время с начала ноты
    float velocity = 1;
    juce::ADSR adsr;
    juce::Random rng;
};

// Ударные: бочка, снейр, клэп, закрытый/открытый хэт
class DrumMachine
{
public:
    enum Piece { Kick = 0, Snare, Clap, HatClosed, HatOpen, NumPieces };
    void prepare (double sampleRate) { sr = sampleRate; }
    void trigger (int piece, float velocity, int kit);
    void render (juce::AudioBuffer<float>&, int start, int num, float gain);
    void stopAll() { for (auto& v : voices) v.active = false; }

private:
    struct Hit { bool active = false; int piece = 0; int kit = 0; double t = 0; float vel = 1; double ph = 0; double hp = 0, lp = 0, prevNoise = 0, lofi = 0; };
    std::array<Hit, 16> voices;
    double sr = 44100;
    juce::Random rng;
};
