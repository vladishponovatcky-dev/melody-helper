#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <atomic>
#include <vector>

// Запись голоса синхронно с FL: копит сигнал (с понижением частоты до ~16 кГц) и метки «сэмпл → доля проекта».
// process() вызывается из аудиопотока и ничего не выделяет; остальное — из потока сообщений.
class VoiceRecorder
{
public:
    enum State { Idle = 0, Recording = 1, Done = 2 };
    struct Checkpoint { int index; double ppq; double bpm; };
    struct Take
    {
        std::vector<float> x;
        double sr = 16000.0;
        std::vector<Checkpoint> cps;
        bool synced = false;
        bool valid() const { return x.size() > 1000 && ! cps.empty(); }
        double secToPpq (double sec) const;
    };

    void allocate (double maxSeconds = 300.0);
    void start();                 // начать (ждать не нужно: если FL не играет — запись по своему темпу)
    void stop();                  // закончить
    State getState() const { return (State) state.load(); }
    bool isSynced() const { return synced.load(); }
    float getLevel() const { return level.load(); }
    double recordedSeconds() const { return outSr.load() > 0 ? writePos.load() / outSr.load() : 0.0; }
    Take takeResult();            // после Done: забрать запись, состояние → Idle
    float livePitchHz() const;    // высота последних ~45 мс (для индикатора)

    void process (const float* mono, int n, double srIn, bool hostPlaying, double ppq, double bpm);

private:
    std::vector<float> buf;
    std::vector<Checkpoint> cps;
    std::atomic<int> state { Idle };
    std::atomic<bool> stopReq { false }, startReq { false }, synced { false };
    std::atomic<int> writePos { 0 };
    std::atomic<int> numCps { 0 };
    std::atomic<double> outSr { 16000.0 };
    std::atomic<float> level { 0.0f };
    int decim = 3, accN = 0; float acc = 0.0f;
    double freePpq = 0.0, lastPpq = -1.0;
    bool started = false;
    void resetTake();
};

// Микрофон / вход звуковой карты прямо в плагине (FL не подаёт звук в инструменты)
class MicInput : private juce::AudioIODeviceCallback
{
public:
    MicInput();
    ~MicInput() override;
    juce::AudioDeviceManager& getManager() { return manager; }
    juce::String open (const juce::XmlElement* saved);   // "" = ок, иначе текст ошибки
    void close();
    bool isOpen() const { return opened.load(); }
    double getSampleRate() const { return sr.load(); }
    juce::String deviceName() const;
    int pull (float* dst, int maxSamples);                // из аудиопотока плагина
    std::unique_ptr<juce::XmlElement> saveState() { return manager.createStateXml(); }

private:
    juce::AudioDeviceManager manager;
    juce::AbstractFifo fifo { 1 << 17 };
    std::vector<float> ring;
    std::atomic<double> sr { 48000.0 };
    std::atomic<bool> opened { false };
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* d) override;
    void audioDeviceStopped() override {}
};
