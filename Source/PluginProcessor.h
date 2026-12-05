#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <array>
#include "MelodyTypes.h"
#include "Chords.h"

// Простой встроенный синт для прослушивания (мягкий саw+sine с огибающей)
struct SimpleSound : juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

struct SimpleVoice : juce::SynthesiserVoice
{
    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<SimpleSound*> (s) != nullptr; }
    void startNote (int note, float vel, juce::SynthesiserSound*, int) override;
    void stopNote (float, bool allowTail) override;
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}
    using juce::SynthesiserVoice::renderNextBlock;
    void renderNextBlock (juce::AudioBuffer<float>&, int start, int num) override;

    double phase = 0, inc = 0, lp = 0;
    float level = 0;
    juce::ADSR adsr;
};

class MelodyHelperProcessor : public juce::AudioProcessor
{
public:
    MelodyHelperProcessor();
    ~MelodyHelperProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Melody Helper"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- для окна ----
    NoteList getCapturedNotes();
    void setCapturedNotes (const NoteList&);   // например из перетащенного .mid
    void clearCaptured();
    int getCapturedCount() const { return capturedCount.load(); }

    void startPreview (const NoteList& notes, double lengthBeats, bool keepPosition = false);
    // прослушивание аккорда по нажатию (из окна)
    void auditionNotes (const std::vector<int>& pitches, bool on);
    ChordList getChords();
    void setChords (const ChordList&);
    void stopPreview();
    bool isPreviewing() const { return previewOn.load(); }

    double getHostBpm() const { return hostBpm.load(); }
    int getHostMeterNum() const { return hostNum.load(); }
    int getHostMeterDen() const { return hostDen.load(); }

    std::atomic<bool> recording { true };
    std::atomic<bool> passThrough { true };   // озвучивать ноты дорожки встроенным синтом
    std::atomic<int> genre { 0 };
    std::atomic<int> source { 0 };           // 0 MIDI, 1 аудио, 2 проект
    std::atomic<int> meterIndex { -1 };      // -1 = как в проекте, иначе индекс в списке размеров
    std::atomic<int> bars { 0 };             // 0 = как у записанной мелодии
    std::atomic<int> keyChoice { 0 };        // 0 = как в мелодии, 1..12 мажор C..B, 13..24 минор C..B
    std::atomic<int> octaves { 0 };          // 0 = без ограничения
    std::atomic<bool> chordsInPreview { true };
    std::atomic<float> adventurous { 0.3f };

private:
    juce::Synthesiser synth;

    juce::SpinLock captureLock;
    NoteList captured;
    std::array<double, 128> pendingStart {};
    std::array<float, 128> pendingVel {};
    std::atomic<int> capturedCount { 0 };
    double internalBeat = 0.0;

    juce::SpinLock previewLock;
    NoteList previewNotes;
    double previewLen = 4.0;
    std::atomic<bool> previewOn { false };
    std::atomic<bool> previewReset { false };
    double previewBeat = 0.0;
    double expectedNextBeat = -1.0;
    std::array<bool, 128> previewSounding {};

    std::atomic<double> hostBpm { 0.0 };
    std::atomic<int> hostNum { 4 }, hostDen { 4 };
    std::atomic<bool> previewStopNotes { false };
    juce::MidiMessageCollector uiMidi;
    juce::SpinLock chordLock;
    ChordList chords;

    void renderPreview (juce::MidiBuffer& out, int numSamples, double bpm, bool hostPlaying, double hostPpq);
    void stopAllPreviewNotes (juce::MidiBuffer& out, int sample);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyHelperProcessor)
};
