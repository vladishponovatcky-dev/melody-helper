#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <map>
#include <memory>

// ================= Библиотека звуков =================
// Сэмплы: Versilian Community Sample Library (VCSL), лицензия CC0.
// Синты: чистые осцилляторы без алиасинга (polyBLEP) + фильтр + стерео-унисон.
struct Preset
{
    const char* name;
    const char* group;
    const char* sampleKey;          // nullptr = синтезатор
    float sine, saw, square;
    int unison; float detune;       // центы
    float cutoff, reso, filterEnv, filterDecay;
    float a, d, s, r;
    float subOctave;                // саб на октаву ниже (бас)
    float gain;
};

namespace Sounds
{
    const std::vector<Preset>& presets();
    int numPresets();
    int defaultMelody();
    int defaultChords();
    juce::StringArray drumKitNames();
}

struct SampleZone
{
    int root = 60;
    float cents = 0;
    juce::AudioBuffer<float> data; // моно
    double sampleRate = 44100;
};

// Сэмплы из BinaryData (общие для всех экземпляров плагина)
class SampleLibrary
{
public:
    static SampleLibrary& get();
    const std::vector<SampleZone>* zones (const juce::String& key) const;
    const SampleZone* drum (const juce::String& key) const;

private:
    SampleLibrary();
    std::map<juce::String, std::vector<SampleZone>> instruments;
    std::map<juce::String, SampleZone> drums;
};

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
    const SampleZone* zone = nullptr;
    double pos = 0, rate = 1;
    double freq = 440, sr = 44100;
    double phase = 0, subPhase = 0;
    std::array<double, 7> uniPhase {};
    double ic1 = 0, ic2 = 0, ic1b = 0, ic2b = 0;
    double t = 0;
    float velocity = 1;
    juce::ADSR adsr;
    juce::Random rng;
};

// Ударные: синтезированная бочка + сэмплы (снейр, клэп, хэты)
class DrumMachine
{
public:
    enum Piece { Kick = 0, Snare, Clap, HatClosed, HatOpen, NumPieces };
    void prepare (double sampleRate) { sr = sampleRate; }
    void trigger (int piece, float velocity, int kit);
    void render (juce::AudioBuffer<float>&, int start, int num, float gain);
    void stopAll() { for (auto& v : voices) v.active = false; }

private:
    struct Hit { bool active = false; int piece = 0; int kit = 0; double t = 0; float vel = 1; double ph = 0; double pos = 0, rate = 1; const SampleZone* z = nullptr; double lp = 0; };
    std::array<Hit, 16> voices;
    double sr = 44100;
};
