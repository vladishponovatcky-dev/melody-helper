#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <array>
#include "MelodyTypes.h"
#include "Chords.h"

#include "Sounds.h"

// Всё, что видно в окне: живёт в процессоре, чтобы не терялось при закрытии окна и сохранялось в проекте
struct EditorSession
{
    NoteList melody;
    Analysis analysis;
    std::vector<Variant> variants;
    int selected = -1;
    juce::int64 seed = 1;
    ChordList chords;
    int playing = -2;       // -2 тишина, -1 оригинал, >=0 вариант
    bool scratchMode = false;
    int chordKeyRoot = -1; bool chordKeyMinor = false; double chordLen = 0;
    juce::String info, details, status;
    int listScroll = 0;
    bool darkTheme = false;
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
    std::atomic<int> melodyPreset { 0 };     // рояль
    std::atomic<int> chordPreset { 1 };      // электропиано
    std::atomic<bool> melodyOn { true };
    std::atomic<bool> drumsOn { false };
    std::atomic<int> drumKit { 0 };
    std::atomic<int> drumStyle { 0 };        // семейство жанра 0..5 (+ особые)
    std::atomic<float> drumLevel { 0.8f };
    juce::AudioParameterFloat* volume = nullptr; // громкость, дБ
    bool isPausedWithHost() const { return armed.load(); }
    void setBarLength (double b) { barLenForDrums.store (b); }
    std::atomic<float> adventurous { 0.3f };
    EditorSession session;   // только из потока сообщений
    std::atomic<int> sessionLoads { 0 };   // растёт, когда FL загрузил состояние (окно перерисует всё)

private:
    juce::Synthesiser melodySynth, chordSynth;
    DrumMachine drums;
    juce::SmoothedValue<float> gainSmooth;
    juce::Reverb reverb;
    juce::AudioBuffer<float> instBuffer;
    bool lastMelodyOn = true, lastChordsOn = true;
    bool wasPlaying = false;
    std::atomic<bool> armed { false };       // прослушивание на паузе вместе с FL
    std::atomic<double> barLenForDrums { 4.0 };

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
    std::array<std::array<bool, 128>, 3> previewSounding {};

    std::atomic<double> hostBpm { 0.0 };
    std::atomic<int> hostNum { 4 }, hostDen { 4 };
    std::atomic<bool> previewStopNotes { false };
    juce::MidiMessageCollector uiMidi;
    juce::SpinLock chordLock;
    ChordList chords;

    void writeSession (juce::XmlElement&) const;
    void readSession (const juce::XmlElement&);
    void renderPreview (juce::MidiBuffer& out, int numSamples, double bpm, bool hostPlaying, double hostPpq, double barLen);
    std::vector<std::pair<int, int>> drumHits; // (сэмпл, инструмент)
    void stopAllPreviewNotes (juce::MidiBuffer& out, int sample);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyHelperProcessor)
};
