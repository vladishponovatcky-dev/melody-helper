#include "../Source/PluginProcessor.h"
#include "../Source/Analyzer.h"
#include "../Source/Generator.h"
#include "../Source/Chords.h"
#include "../Source/LineGen.h"
#include "../Source/VoiceToMidi.h"
#include "../Source/PluginEditor.h"
#include "../Source/Moods.h"
#include "../Source/MelodyShape.h"
#include <iostream>
#include <set>

struct Sung { int midi; double startBeat, lenBeat; float cents; double jitter; };
static const Sung sung[] = { {57,0,1,-30,0.04}, {60,1,0.5,25,-0.03}, {59,1.5,0.5,-20,0.05}, {57,2,1,15,0.02},
                             {52,3,1,-35,-0.04}, {53,4,0.5,40,0.03}, {52,4.5,0.5,-10,0.0}, {50,5,1,20,-0.05}, {52,6,2,-15,0.03} };
// синтетическое «пение» при 120 BPM: гармоники, вибрато, неточный строй и ритм, шум
static std::vector<float> sing (double sr)
{
    std::vector<float> x ((size_t) (sr * 4.5), 0.0f);
    juce::Random rnd (7);
    for (auto& n : sung)
    {
        const double t0 = n.startBeat * 0.5 + n.jitter, t1 = (n.startBeat + n.lenBeat) * 0.5 - 0.06 + n.jitter * 0.5;
        const double f = 440.0 * std::pow (2.0, (n.midi + n.cents / 100.0 - 69) / 12.0);
        double ph = 0;
        for (int i = (int) (t0 * sr); i < (int) (t1 * sr) && i < (int) x.size(); ++i)
        {
            const double tt = i / sr - t0;
            const double env = std::min (1.0, tt / 0.03) * std::min (1.0, (t1 - i / sr) / 0.03);
            ph += 2 * juce::MathConstants<double>::pi * f * (1.0 + 0.012 * std::sin (2 * 3.14159 * 5.5 * tt)) / sr;
            x[(size_t) i] += (float) (env * 0.3 * (std::sin (ph) + 0.5 * std::sin (2 * ph) + 0.25 * std::sin (3 * ph)));
        }
    }
    for (auto& v : x) v += (rnd.nextFloat() - 0.5f) * 0.01f;
    return x;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    // ---- голос → MIDI ----
    {
        const double sr = 16000, bpm = 120;
        auto x = sing (sr);
        VoiceToMidi::Settings vs;
        auto r = VoiceToMidi::transcribe (x.data(), (int) x.size(), sr, [bpm] (double sec) { return sec * bpm / 60.0; }, vs);
        std::cout << "Голос: нот " << r.notes.size() << ", тональность " << r.keyRoot << (r.minor ? "m" : "") << ":";
        for (auto& n : r.notes) std::cout << " " << n.pitch << "@" << n.start << "/" << n.length;
        std::cout << "\n";
        int good = 0;
        for (auto& sgn : sung)
            for (auto& n : r.notes)
                if (n.pitch == sgn.midi && std::abs (n.start - sgn.startBeat) < 1e-6) { ++good; break; }
        if (r.notes.size() != 9 || good < 8) { std::cout << "ГОЛОС: распознано верно " << good << " из 9\n"; return 1; }
        std::cout << "Голос: верно " << good << " из 9\n";
    }
    // ---- новые наборы ударных: каждая часть звучит ----
    {
        const auto kits = Sounds::drumKitNames();
        for (int k = 4; k < kits.size(); ++k)
            for (int piece = 0; piece < DrumMachine::NumPieces; ++piece)
            {
                DrumMachine dm; dm.prepare (48000);
                dm.trigger (piece, 1.0f, k);
                juce::AudioBuffer<float> b (2, 4800); b.clear();
                dm.render (b, 0, 4800, 1.0f);
                if (b.getMagnitude (0, 4800) < 0.05f) { std::cout << "УДАРНЫЕ: тихо " << kits[k] << " часть " << piece << "\n"; return 1; }
            }
        std::cout << "Ударные: наборов " << kits.size() << ", все части звучат\n";
    }

    // ---- свой синт (VST3) внутри: грузим собранный Melody Helper.vst3 как «чужой» синт ----
    if (auto* vst = std::getenv ("MH_TEST_VST3"))
    {
        juce::OwnedArray<juce::PluginDescription> found;
        for (auto* f : SynthLibrary::get().formats().getFormats())
            if (f->getName() == "VST3") f->findAllTypesForFile (found, vst);
        if (found.isEmpty()) { std::cout << "VST3 не найден\n"; return 1; }
        SynthSlot slot;
        slot.prepare (48000, 512);
        bool loaded = false; juce::String err;
        slot.load (*found[0], [&] (const juce::String& e) { loaded = e.isEmpty(); err = e; });
        for (int t = 0; t < 50 && ! loaded && err.isEmpty(); ++t) juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        juce::AudioBuffer<float> out (2, 512);
        float pk = 0;
        for (int blk = 0; blk < 40; ++blk)
        {
            juce::MidiBuffer mb;
            if (blk == 0) mb.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);
            out.clear();
            slot.process (out, mb, 512, nullptr);
            pk = std::max (pk, out.getMagnitude (0, 512));
        }
        auto st = slot.saveState ("melSynth");
        auto preset = slot.getPreset();
        const bool presetOk = preset.getSize() > 48 && juce::String::fromUTF8 ((const char*) preset.getData(), 4) == "VST3";
        std::cout << "Пресет .vstpreset: " << (int) preset.getSize() << " байт, ok " << presetOk << "\n";
        if (! presetOk) return 1;
        SynthSlot slot2; slot2.prepare (48000, 512);
        if (st) slot2.restoreState (*st);
        std::cout << "Свой синт: загружен " << loaded << " (" << slot.getName() << ") " << err << ", звук " << pk
                  << ", восстановлен из проекта " << slot2.isActive() << "\n";
        if (! loaded || pk < 0.01f || ! slot2.isActive()) return 1;
    }

    // ---- голос через общий плагин Voice Mic (имитация его работы через общий буфер) ----
    {
        struct Head : juce::AudioPlayHead
        {
            bool playing = false; double ppq = 8.0;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo pi; pi.setIsPlaying (playing); pi.setPpqPosition (ppq); pi.setBpm (120.0);
                return pi;
            }
        } head;
        vlink::Link mic; mic.open();
        MelodyHelperProcessor q;
        q.setRateAndBufferSizeDetails (48000, 512);
        q.prepareToPlay (48000, 512);
        q.setPlayHead (&head);
        q.source.store (1);
        q.voiceStart();
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer mb;
        q.processBlock (b, mb);
        const bool waiting = q.getVoiceState() == MelodyHelperProcessor::VoiceWaiting;
        auto voice = sing (48000);
        head.playing = true;
        size_t pos = 0;
        while (pos + 512 <= voice.size())
        {
            mb.clear(); q.processBlock (b, mb);                 // Melody Helper (инструмент)
            auto* h = mic.header;                              // Voice Mic (эффект на канале)
            h->heartbeat.fetch_add (1);
            if (h->armed.load() && h->owner.load() == vlink::MelodyHelper)
            {
                const auto c0 = h->count.load();
                if (c0 == 0) { h->sampleRate.store (48000.0); h->startPpq.store (head.ppq); h->bpm.store (120.0); h->playing.store (1); }
                for (int i = 0; i < 512; ++i) mic.data[c0 + i] = voice[pos + (size_t) i];
                h->count.store (c0 + 512);
            }
            pos += 512; head.ppq += 512 / 24000.0;
        }
        head.playing = false;
        mb.clear(); q.processBlock (b, mb);
        const bool done = q.getVoiceState() == MelodyHelperProcessor::VoiceDone;
        for (int t = 0; t < 40 && q.voiceTakes.load() == 0; ++t) juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        auto got = Analyzer::normalise (q.getCapturedNotes(), 4.0);
        int good = 0;
        for (auto& sgn : sung)
            for (auto& n : got)
                if (n.pitch == sgn.midi && std::abs (n.start - sgn.startBeat) < 1e-6) { ++good; break; }
        std::cout << "Voice Mic → Melody Helper: ждал Play " << waiting << ", дубль " << done << ", нот " << got.size()
                  << ", верно " << good << " из 9 (" << q.voiceMessage << ")\n";
        if (! waiting || ! done || good < 8) return 1;
        // Voice Synth пишет через тот же Voice Mic — Melody Helper не должен перебить его дубль
        {
            auto* h = mic.header;
            h->armed.store (0);
            MelodyHelperProcessor w;
            w.setRateAndBufferSizeDetails (48000, 512);
            w.prepareToPlay (48000, 512);
            head.playing = false;
            w.setPlayHead (&head);
            w.source.store (1);
            w.voiceStart();                       // ждёт Play в FL
            { juce::MidiBuffer mb2; w.processBlock (b, mb2); }
            h->owner.store (vlink::VoiceSynth); h->count.store (1234); h->armed.store (1);   // тем временем пишет Voice Synth
            head.playing = true;
            for (int blk = 0; blk < 5; ++blk) { juce::MidiBuffer mb2; w.processBlock (b, mb2); }
            const bool untouched = h->owner.load() == vlink::VoiceSynth && h->count.load() == 1234 && h->armed.load() == 1
                                   && w.getVoiceState() == MelodyHelperProcessor::VoiceWaiting;
            w.voiceStop();
            { juce::MidiBuffer mb2; w.processBlock (b, mb2); }
            const bool stillArmed = h->armed.load() == 1 && h->owner.load() == vlink::VoiceSynth;
            std::cout << "Запись Voice Synth не перебита: " << untouched << ", стоп не трогает чужое: " << stillArmed << "\n";
            h->armed.store (0);
            if (! untouched || ! stillArmed) return 1;
        }
    }
    // A-минор мелодия, 2 такта
    NoteList m { {69,0,1,0.8f},{72,1,0.5f,0.8f},{71,1.5,0.5,0.8f},{69,2,1,0.8f},{64,3,1,0.8f},
                 {65,4,0.5,0.8f},{64,4.5,0.5,0.8f},{62,5,1,0.8f},{64,6,2,0.8f} };
    auto norm = Analyzer::normalise (m, 4);
    auto a = Analyzer::analyse (norm, 4);
    std::cout << a.summary << "\n";
    int total = 0;
    for (int g = 0; g < 6; ++g)
    {
        auto vs = Generator::makeVariants (norm, a, g, 42 + g);
        std::cout << Generator::genreNames()[g] << ": " << vs.size() << " вариантов\n";
        for (auto& v : vs)
        {
            if (v.notes.empty()) { std::cout << "  ПУСТО: " << v.title << "\n"; return 1; }
            for (auto& n : v.notes)
                if (n.start < 0 || n.start >= v.lengthBeats || n.length <= 0) { std::cout << "  ПЛОХАЯ НОТА в " << v.title << "\n"; return 1; }
            if (g == 0) std::cout << "  " << (int) (v.score * 100) << "% [" << v.kind << "] " << v.title << " (" << v.notes.size() << ") " << v.why << "\n";
        }
        std::cout << "  " << Generator::recommendBpm (a, g, 140) << "\n";
        total += (int) vs.size();
    }

    // размеры и длина: все варианты ровно заданной длины
    for (double bar : { 3.0, 1.5, 3.5, 6.0 })
        for (int bars : { 1, 3, 5 })
        {
            auto m2 = norm; Analyzer::fitLength (m2, bars * bar, bar, false);
            auto a2 = Analyzer::analyse (m2, bar, bars);
            a2.octaveLimit = 1; a2.center = Analyzer::medianPitch (m2);
            for (int g = 0; g < 6; ++g)
                for (auto& v : Generator::makeVariants (m2, a2, g, 99 + g))
                {
                    if (std::abs (v.lengthBeats - bars * bar) > 1e-6) { std::cout << "ДЛИНА " << v.title << "\n"; return 1; }
                    for (auto& n : v.notes)
                        if (n.start + n.length > v.lengthBeats + 1e-6 || std::abs (n.pitch - a2.center) > 6)
                        { std::cout << "ВЫХОД ЗА ГРАНИЦЫ " << v.title << " " << n.pitch << "\n"; return 1; }
                }
        }
    // транспонирование A минор -> B мажор
    auto t = Analyzer::transposeToKey (norm, 9, true, 11, false);
    auto at = Analyzer::analyse (t, 4);
    std::cout << "Перенос: " << Analyzer::keyName (at) << " (ждём B мажор)\n";
    if (at.keyRoot != 11 || at.minor) return 1;

    // аккорды
    {
        NoteList m4 = norm;
        for (auto n : norm) { n.start += 8; m4.push_back (n); }
        auto a4 = Analyzer::analyse (m4, 4);
        for (double adv : { 0.0, 1.0 })
        {
            auto ch = Chords::generate (m4, a4, adv, 5);
            double tot = 0; std::cout << "Аккорды (смелость " << adv << "): ";
            for (auto& c : ch) { tot += c.length; std::cout << Chords::name (c, a4.keyRoot, a4.minor) << "(" << Chords::roman (c, a4.keyRoot, a4.minor) << ") "; }
            std::cout << "\n";
            if (ch.size() != 4 || std::abs (tot - 16) > 1e-6) return 1;
        }
        auto chl = Chords::generate (m4, a4, 0.3, 9);
        for (int g : { 0, 1, 2, 5 })
        {
            auto arps = LineGen::arpeggios (chl, a4, g, 11);
            auto mels = LineGen::melodies (chl, a4, g, 12);
            if (arps.size() < 5 || mels.size() < 5) { std::cout << "мало линий\n"; return 1; }
            for (auto* vs : { &arps, &mels })
                for (auto& v : *vs)
                    for (auto& n : v.notes)
                        if (n.start < 0 || n.start >= v.lengthBeats || n.length <= 0 || n.pitch < 30 || n.pitch > 110) { std::cout << "плохая нота в " << v.title << "\n"; return 1; }
            if (g == 0) { std::cout << "Линии: " << arps[0].title << " (" << arps[0].notes.size() << "), " << mels[0].title << " " << (int) (mels[0].score * 100) << "% " << mels[0].why << "\n"; }
        }
        Chord c7 { 4, 1, 0, 4 };
        std::cout << "V7 в A миноре: " << Chords::name (c7, 9, true) << "; V7 в C мажоре: " << Chords::name (c7, 0, false) << "\n";
        std::cout << "Жанров: " << Generator::genreNames().size() << "\n";
        if (Generator::genreNames().size() != 30) return 1;
        for (int g = 0; g < 30; ++g) if (Generator::makeVariants (norm, a, g, 3).size() < 15) { std::cout << "мало вариантов " << g << "\n"; return 1; }
    }

    // процессор: захват нот без хоста + прослушивание
    MelodyHelperProcessor p;
    p.setRateAndBufferSizeDetails (48000, 512);
    p.prepareToPlay (48000, 512);
    juce::AudioBuffer<float> buf (2, 512);
    float peakPass = 0;
    for (int blk = 0; blk < 200; ++blk)
    {
        juce::MidiBuffer midi;
        if (blk % 20 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60 + blk / 20, 0.9f), 10);
        if (blk % 20 == 10) midi.addEvent (juce::MidiMessage::noteOff (1, 60 + blk / 20), 10);
        p.processBlock (buf, midi);
        peakPass = std::max (peakPass, buf.getMagnitude (0, 512));
    }
    auto cap = p.getCapturedNotes();
    std::cout << "Захвачено: " << cap.size() << ", пик звука дорожки " << peakPass << "\n";
    auto vs = Generator::makeVariants (norm, a, 1, 7);
    p.startPreview (vs[0].notes, vs[0].lengthBeats);
    float peak = 0;
    for (int blk = 0; blk < 400; ++blk) { juce::MidiBuffer midi; p.processBlock (buf, midi); peak = std::max (peak, buf.getMagnitude (0, 512)); }
    p.stopPreview();
    float tail = 0;
    for (int blk = 0; blk < 100; ++blk) { juce::MidiBuffer midi; p.processBlock (buf, midi); if (blk > 60) tail = std::max (tail, buf.getMagnitude (0, 512)); }
    std::cout << "Пик прослушивания " << peak << ", хвост после стопа " << tail << "\n";

    // 0.16.1: выключенные аккорды молчат сразу; «Стоп» глушит весь плагин, Play возвращает звук
    {
        MelodyHelperProcessor q;
        q.setRateAndBufferSizeDetails (48000, 512);
        q.prepareToPlay (48000, 512);
        q.melodyOn.store (false);
        NoteList held { { 48, 0, 16, 0.8f, 2 }, { 52, 0, 16, 0.8f, 2 }, { 55, 0, 16, 0.8f, 2 } };   // долгий аккорд
        q.startPreview (held, 16);
        auto run = [&] (int blocks, int from) { float pk = 0; for (int b = 0; b < blocks; ++b) { juce::MidiBuffer m; q.processBlock (buf, m); if (b >= from) pk = std::max (pk, buf.getMagnitude (0, 512)); } return pk; };
        const float on = run (20, 5);
        q.chordsInPreview.store (false);
        const float off = run (10, 4);          // ~40 мс спустя
        q.chordsInPreview.store (true);
        q.melodyOn.store (true);
        q.startPreview (held, 16);
        const float again = run (20, 5);
        q.stopAllSound();
        const float stopped = run (10, 4);
        q.passThrough.store (true);
        float viaTrack = 0;
        for (int b = 0; b < 10; ++b) { juce::MidiBuffer m; if (b == 0) m.addEvent (juce::MidiMessage::noteOn (1, 64, 0.9f), 0); q.processBlock (buf, m); viaTrack = std::max (viaTrack, buf.getMagnitude (0, 512)); }
        q.startPreview (held, 16);
        const float back = run (20, 5);
        std::cout << "Аккорды выкл: " << on << " → " << off << "; Стоп: " << again << " → " << stopped << " (ноты дорожки " << viaTrack << "), Play снова " << back << "\n";
        if (on < 0.05f || off > 1e-4f || stopped > 1e-4f || viaTrack > 1e-4f || back < 0.05f) return 1;
    }
    // 0.18: агент тональности и кнопки питания ВЫХОД / ГОЛОС
    {
        NoteList cMaj, aMin;
        const int up[] = { 60, 62, 64, 65, 67, 69, 71, 72, 67, 64, 60 };
        for (int i = 0; i < 11; ++i) cMaj.push_back ({ up[i], i * 0.5, 0.5, 0.8f });
        const int am[] = { 57, 60, 64, 62, 60, 59, 57, 64, 65, 64, 60, 57 };
        for (int i = 0; i < 12; ++i) aMin.push_back ({ am[i], i * 0.5, i == 11 ? 2.0 : 0.5, 0.8f });
        const auto k1 = Analyzer::detectKey (cMaj), k2 = Analyzer::detectKey (aMin), k0 = Analyzer::detectKey ({ { 60, 0, 1, 0.8f } });
        std::cout << "Агент тональности: C мажор " << (k1.root == 0 && ! k1.minor) << " (" << k1.confidence << "), A минор "
                  << (k2.root == 9 && k2.minor) << " (" << k2.confidence << "), одна нота уверенность " << k0.confidence << "\n";
        if (k1.root != 0 || k1.minor || k2.root != 9 || ! k2.minor || k0.confidence >= k1.confidence) return 1;

        MelodyHelperProcessor q;
        q.setRateAndBufferSizeDetails (48000, 512);
        q.prepareToPlay (48000, 512);
        q.outputOn.store (false);
        q.startPreview ({ { 60, 0, 8, 0.9f } }, 8);
        float pk = 0;
        for (int b = 0; b < 20; ++b) { juce::MidiBuffer m; q.processBlock (buf, m); if (b > 4) pk = std::max (pk, buf.getMagnitude (0, 512)); }
        q.outputOn.store (true);
        q.startPreview ({ { 60, 0, 8, 0.9f } }, 8);
        float pk2 = 0;
        for (int b = 0; b < 20; ++b) { juce::MidiBuffer m; q.processBlock (buf, m); if (b > 4) pk2 = std::max (pk2, buf.getMagnitude (0, 512)); }
        q.voiceOn.store (false);
        q.voiceStart();
        const bool voiceBlocked = q.getVoiceState() == MelodyHelperProcessor::VoiceIdle;
        std::cout << "Питание: ВЫХОД выкл " << pk << ", вкл " << pk2 << "; ГОЛОС выкл не пишет " << voiceBlocked << "\n";
        if (pk > 1e-4f || pk2 < 0.05f || ! voiceBlocked) return 1;
    }
    // все звуки дают конечный, ненулевой сигнал
    for (int pr = 0; pr < Sounds::numPresets(); ++pr)
    {
        MelodyHelperProcessor q;
        q.setRateAndBufferSizeDetails (48000, 512);
        q.prepareToPlay (48000, 512);
        q.melodyPreset.store (pr);
        q.startPreview ({ { 60, 0, 1, 0.9f }, { 48, 0, 2, 0.6f, 2 } }, 4);
        float pk = 0; bool finite = true;
        for (int blk = 0; blk < 60; ++blk)
        {
            juce::MidiBuffer mb; q.processBlock (buf, mb);
            pk = std::max (pk, buf.getMagnitude (0, 512));
            for (int i = 0; i < 512; ++i) if (! std::isfinite (buf.getSample (0, i))) finite = false;
        }
        std::cout << Sounds::presets()[(size_t) pr].name << "=" << pk << " ";
        if (pk < 0.01f || ! finite) { std::cout << "ЗВУК " << Sounds::presets()[(size_t) pr].name << " пик " << pk << "\n"; return 1; }
    }
    std::cout << "Все " << Sounds::numPresets() << " звуков работают\n";

    // пауза FL останавливает прослушивание, Play продолжает
    {
        struct FakeHead : juce::AudioPlayHead
        {
            bool playing = true; double ppq = 0;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo pi; pi.setIsPlaying (playing); pi.setPpqPosition (ppq); pi.setBpm (120.0);
                return pi;
            }
        } head;
        MelodyHelperProcessor q;
        q.setRateAndBufferSizeDetails (48000, 512);
        q.prepareToPlay (48000, 512);
        q.setPlayHead (&head);
        q.drumsOn.store (true);
        q.startPreview ({ { 60, 0, 4, 0.9f } }, 4);
        float pk1 = 0, pk2 = 0, pk3 = 0;
        for (int blk = 0; blk < 40; ++blk) { juce::MidiBuffer mb; q.processBlock (buf, mb); head.ppq += 512 / 24000.0; pk1 = std::max (pk1, buf.getMagnitude (0, 512)); }
        head.playing = false;
        for (int blk = 0; blk < 120; ++blk) { juce::MidiBuffer mb; q.processBlock (buf, mb); if (blk > 80) pk2 = std::max (pk2, buf.getMagnitude (0, 512)); }
        const bool paused = q.isPausedWithHost() && ! q.isPreviewing();
        head.playing = true;
        for (int blk = 0; blk < 20; ++blk) { juce::MidiBuffer mb; q.processBlock (buf, mb); head.ppq += 512 / 24000.0; pk3 = std::max (pk3, buf.getMagnitude (0, 512)); }
        std::cout << "Транспорт: играет " << pk1 << ", пауза " << pk2 << " (флаг " << paused << "), снова " << pk3 << "\n";
        if (pk1 < 0.01f || pk2 > 0.01f || ! paused || pk3 < 0.01f || ! q.isPreviewing()) return 1;
        // «Оригинал» нажали, когда FL уже играет с середины длинной ноты — звук должен пойти сразу
        MelodyHelperProcessor c;
        c.setRateAndBufferSizeDetails (48000, 512);
        c.prepareToPlay (48000, 512);
        head.playing = true; head.ppq = 9.5;    // 9.5 mod 4 = 1.5 — внутри ноты 0…4
        c.setPlayHead (&head);
        for (int blk = 0; blk < 4; ++blk) { juce::MidiBuffer mb; c.processBlock (buf, mb); head.ppq += 512 / 24000.0; }
        c.startPreview ({ { 60, 0, 4, 0.9f } }, 4);
        float pkc = 0;
        for (int blk = 0; blk < 10; ++blk) { juce::MidiBuffer mb; c.processBlock (buf, mb); head.ppq += 512 / 24000.0; pkc = std::max (pkc, buf.getMagnitude (0, 512)); }
        std::cout << "Старт посреди ноты: звук " << pkc << "\n";
        if (pkc < 0.01f) return 1;
    }

    juce::MemoryBlock st; p.getStateInformation (st);
    MelodyHelperProcessor p2; p2.setStateInformation (st.getData(), (int) st.getSize());
    std::cout << "Состояние восстановлено: " << p2.getCapturedCount() << " нот\n";
    // окно закрыли и открыли снова: варианты и выбор остаются; и переживают сохранение проекта
    {
        MelodyHelperProcessor q;
        q.setCapturedNotes (cap);
        int nVar = 0, sel = -1; juce::String firstTitle;
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (q.createEditor());
            nVar = (int) q.session.variants.size();
            if (nVar > 3) q.session.selected = 2;
            sel = q.session.selected;
            if (nVar > 0) { q.session.variants[0].title = "Mine"; firstTitle = "Mine"; }
        }
        std::unique_ptr<juce::AudioProcessorEditor> ed2 (q.createEditor());
        const bool keep = nVar > 0 && (int) q.session.variants.size() == nVar && q.session.selected == sel
                          && q.session.variants[0].title == firstTitle;
        ed2.reset();
        juce::MemoryBlock ms; q.getStateInformation (ms);
        MelodyHelperProcessor q2; q2.setStateInformation (ms.getData(), (int) ms.getSize());
        const bool persisted = (int) q2.session.variants.size() == nVar && q2.session.selected == sel
                               && q2.session.variants[0].title == firstTitle && q2.session.analysis.valid
                               && q2.session.variants[0].notes.size() == q.session.variants[0].notes.size();
        std::cout << "Повторное открытие окна: вариантов " << nVar << ", сохранено " << keep << ", в проекте " << persisted << "\n";
        if (! keep || ! persisted) return 1;
        // смена тональности без записанной мелодии: выбранная мелодия переносится и не пропадает
        {
            MelodyHelperProcessor z;
            std::unique_ptr<juce::AudioProcessorEditor> ed (z.createEditor());
            juce::TextButton* mel = nullptr; juce::ComboBox* keyB = nullptr;
            for (auto* c : ed->getChildren())
            {
                if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == juce::String::fromUTF8 ("Мелодия")) mel = b;
                if (auto* cb = dynamic_cast<juce::ComboBox*> (c)) if (cb->getNumItems() == 25) keyB = cb;
            }
            if (mel == nullptr || keyB == nullptr) { std::cout << "нет кнопки/списка\n"; return 1; }
            mel->onClick();
            const int n = (int) z.session.variants.size();
            const int sel = z.session.selected;
            const int p0 = n > 0 && ! z.session.variants[0].notes.empty() ? z.session.variants[0].notes[0].pitch : -1;
            keyB->setSelectedId (14 + 10, juce::sendNotificationSync);   // A# минор
            const bool kept = n > 0 && (int) z.session.variants.size() == n && z.session.selected == sel
                              && z.session.analysis.keyRoot == 10 && z.session.analysis.minor
                              && z.session.variants[0].notes[0].pitch == p0 + 1;
            std::cout << "Смена тональности: вариантов " << n << ", мелодия перенесена " << kept << "\n";
            if (! kept) return 1;
            // «Обновить» второй участок: меняются только ноты под вторым аккордом
            {
                auto& ch = z.session.chords;
                auto before = z.session.variants[(size_t) z.session.selected].notes;
                auto* ed2 = dynamic_cast<MelodyHelperEditor*> (ed.get());
                juce::ignoreUnused (ed2);
                juce::Component* lane = nullptr;
                for (auto* c : ed->getChildren()) if (dynamic_cast<ChordLane*> (c)) lane = c;
                auto* cl = dynamic_cast<ChordLane*> (lane);
                if (cl == nullptr || ch.size() < 2 || ! cl->onRefresh) { std::cout << "нет участков\n"; return 1; }
                const double s0 = ch[1].start, s1 = s0 + ch[1].length;
                cl->onRefresh (1);
                auto after = z.session.variants[(size_t) z.session.selected].notes;
                auto outside = [&] (const NoteList& nl) { NoteList o; for (auto& n : nl) if (n.start < s0 - 1e-6 || n.start >= s1 - 1e-6) o.push_back (n); return o; };
                auto inside = [&] (const NoteList& nl) { NoteList o; for (auto& n : nl) if (n.start >= s0 - 1e-6 && n.start < s1 - 1e-6) o.push_back (n); return o; };
                const auto ob = outside (before), oa = outside (after), ib = inside (before), ia = inside (after);
                bool outSame = ob.size() == oa.size();
                for (size_t k = 0; outSame && k < ob.size(); ++k) outSame = ob[k].pitch == oa[k].pitch && std::abs (ob[k].start - oa[k].start) < 1e-6;
                bool inChanged = ib.size() != ia.size();
                for (size_t k = 0; ! inChanged && k < ib.size(); ++k) inChanged = ib[k].pitch != ia[k].pitch || std::abs (ib[k].start - ia[k].start) > 1e-6;
                std::cout << "Обновить участок: снаружи без изменений " << outSame << ", внутри новое " << inChanged << ", нот " << ia.size() << "\n";
                if (! outSame || ! inChanged || ia.empty()) return 1;
            }
            // «+ Аккорды» в ИДЕЯХ и разделы настроений A…H
            {
                juce::TextButton* ideas = nullptr;
                std::vector<juce::ToggleButton*> letters;
                juce::ListBox* lb = nullptr;
                for (auto* c : ed->getChildren())
                {
                    if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == juce::String::fromUTF8 ("Идеи")) ideas = b;
                    if (auto* t = dynamic_cast<juce::ToggleButton*> (c)) if (t->getButtonText().length() == 1) letters.push_back (t);
                    if (auto* l = dynamic_cast<juce::ListBox*> (c)) lb = l;
                }
                if (ideas == nullptr || letters.size() != (size_t) Moods::count || lb == nullptr) { std::cout << "нет кнопок настроений/аккордов\n"; return 1; }
                ideas->onClick();
                auto& vs = z.session.variants;
                const bool chordOk = ! vs.empty() && ! vs[0].chords.empty() && z.session.selected == 0
                                     && z.session.chords.size() == vs[0].chords.size() && vs[0].kind == juce::String::fromUTF8 ("Аккорды");
                int nIdeas = 0; for (auto& v : vs) if (! v.chords.empty() && v.mood < 0) ++nIdeas;
                std::cout << "Идеи аккордов: " << nIdeas << " (" << (vs.empty() ? juce::String() : vs[0].title) << "), встали на дорожку " << chordOk << "\n";
                if (! chordOk || nIdeas < 4) return 1;
                double meanP[Moods::count] = {}; double nNotes[Moods::count] = {};
                for (int m = 0; m < Moods::count; ++m)
                {
                    letters[(size_t) m]->onClick();
                    int cnt = 0, tot = 0; double sum = 0;
                    for (auto& v : vs) if (v.mood == m) { ++cnt; for (auto& n : v.notes) { sum += n.pitch; ++tot; } }
                    if (z.session.moodView != m || cnt < 4 || lb->getListBoxModel()->getNumRows() != cnt) { std::cout << "Настроение " << m << ": вариантов " << cnt << "\n"; return 1; }
                    meanP[m] = sum / juce::jmax (1, tot); nNotes[m] = tot / (double) cnt;
                }
                std::cout << "Настроения: весёлое " << meanP[0] << " / тёмное " << meanP[5] << " (высота), энергичное " << nNotes[2] << " / спокойное " << nNotes[3] << " (нот)\n";
                if (meanP[0] <= meanP[5] || nNotes[2] <= nNotes[3]) return 1;
                // клик по варианту раздела «Грустное» — встают его аккорды, но выключенные аккорды/мелодия/ударные так и остаются выключенными
                letters[1]->onClick();
                z.chordsInPreview.store (false); z.melodyOn.store (false); z.drumsOn.store (false);
                for (auto* c : ed->getChildren())
                    if (auto* t = dynamic_cast<juce::ToggleButton*> (c)) if (t->getButtonText() == juce::String::fromUTF8 ("Вкл")) t->setToggleState (false, juce::dontSendNotification);
                auto src = juce::Desktop::getInstance().getMainMouseSource();
                juce::MouseEvent me (src, {}, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, lb, lb, juce::Time::getCurrentTime(), {}, juce::Time::getCurrentTime(), 1, false);
                lb->getListBoxModel()->listBoxItemClicked (1, me);
                const int si = z.session.selected;
                const bool moodPick = si >= 0 && vs[(size_t) si].mood == 1 && z.session.chords.size() == vs[(size_t) si].chords.size()
                                      && z.session.chords[0].degree == vs[(size_t) si].chords[0].degree;
                {
                    int powers = 0;
                    for (auto* c : ed->getChildren())
                        if (auto* t = dynamic_cast<juce::ToggleButton*> (c)) if (t->getProperties()["style"].toString() == "power") ++powers;
                    std::cout << "Кнопки питания в шапках: " << powers << "\n";
                    if (powers != 5) return 1;
                }
                {
                    std::vector<OctaveWheel*> wheels;
                    for (auto* c : ed->getChildren()) if (auto* w = dynamic_cast<OctaveWheel*> (c)) wheels.push_back (w);
                    juce::MouseWheelDetails up {}; up.deltaY = 0.2f;
                    juce::MouseWheelDetails dn {}; dn.deltaY = -0.2f;
                    if (wheels.size() != 2) { std::cout << "нет переключателей октавы\n"; return 1; }
                    for (auto* w : wheels) { w->mouseWheelMove (me, up); w->mouseWheelMove (me, up); }
                    const bool upOk = z.melOctave.load() == 2 && z.chordOctave.load() == 2;
                    for (auto* w : wheels) for (int k = 0; k < 2; ++k) w->mouseWheelMove (me, dn);
                    std::cout << "Октава колесом: вверх " << upOk << ", обратно " << (z.melOctave.load() == 0 && z.chordOctave.load() == 0) << "\n";
                    if (! upOk || z.melOctave.load() != 0 || z.chordOctave.load() != 0) return 1;
                }
                const bool togglesKept = ! z.chordsInPreview.load() && ! z.melodyOn.load() && ! z.drumsOn.load();
                std::cout << "Выбор в разделе «Грустное»: " << moodPick << ", выключатели не тронуты " << togglesKept << "\n";
                if (! moodPick || ! togglesKept) return 1;
                z.chordsInPreview.store (true); z.melodyOn.store (true);
                for (auto* c : ed->getChildren())
                    if (auto* t = dynamic_cast<juce::ToggleButton*> (c)) if (t->getButtonText() == juce::String::fromUTF8 ("Вкл")) t->setToggleState (true, juce::dontSendNotification);
                // состояние раздела переживает сохранение проекта
                juce::MemoryBlock ms2; z.getStateInformation (ms2);
                MelodyHelperProcessor z2; z2.setStateInformation (ms2.getData(), (int) ms2.getSize());
                const bool moodSaved = z2.session.moodView == 1 && z2.session.variants.size() == vs.size()
                                       && ! z2.session.variants[(size_t) si].chords.empty() && z2.session.variants[(size_t) si].mood == 1;
                std::cout << "Раздел сохранён в проекте: " << moodSaved << "\n";
                if (! moodSaved) return 1;
                // Play / Стоп: играет то, что на экране, выбор не меняется
                juce::TextButton* playB = nullptr;
                for (auto* c : ed->getChildren()) if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == "Play") playB = b;
                if (playB == nullptr) { std::cout << "нет кнопки Play\n"; return 1; }
                z.stopPreview();
                const int selBefore = z.session.selected;
                playB->onClick();
                const bool started = z.isPreviewing() && z.session.selected == selBefore && z.session.playing == selBefore;
                playB->onClick();
                const bool stopped = ! z.isPreviewing() && z.isPreviewPaused() && z.session.selected == selBefore;
                playB->onClick();
                const bool resumed = z.isPreviewing() && ! z.isPreviewPaused();
                std::cout << "Play/Пауза: старт " << started << ", пауза " << stopped << ", продолжить " << resumed << "\n";
                if (! started || ! stopped || ! resumed) return 1;
                // ширина и интервалы: аккорд растягивается и обрастает интервалами, все ноты — ступени лада
                {
                    const auto& a2 = z.session.analysis;
                    Chord c0 { 0, 0, 0.0, 4.0 };
                    auto v0 = Chords::voicing (c0, a2.keyRoot, a2.minor, 0.0f, 0.0f);
                    auto v1 = Chords::voicing (c0, a2.keyRoot, a2.minor, 1.0f, 0.0f);
                    auto v2 = Chords::voicing (c0, a2.keyRoot, a2.minor, 0.0f, 1.0f);
                    auto span = [] (const std::vector<int>& v) { return v.back() - v.front(); };
                    bool inKey = true;
                    for (auto* vv : { &v0, &v1, &v2 })
                        for (int p : *vv) { const int pc = ((p - a2.keyRoot) % 12 + 12) % 12; inKey = inKey && std::find (a2.scale.begin(), a2.scale.end(), pc) != a2.scale.end(); }
                    std::cout << "Ширина: " << span (v0) << " → " << span (v1) << " полутонов; интервалы: " << v0.size() << " → " << v2.size() << " нот; в ладу " << inKey << "\n";
                    if (span (v1) <= span (v0) + 12 || v2.size() < v0.size() + 3 || ! inKey) return 1;
                }
                // аккорды узором: те же ноты аккорда, другой ритм
                const auto& a = z.session.analysis;
                auto flat = Chords::render (z.session.chords, a.keyRoot, a.minor, 0.6f, 0);
                bool allOk = true; size_t maxN = 0;
                for (int st = 1; st < Chords::styleNames().size(); ++st)
                {
                    auto pat = Chords::render (z.session.chords, a.keyRoot, a.minor, 0.6f, st);
                    maxN = std::max (maxN, pat.size());
                    for (auto& n : pat)
                    {
                        const Chord* ch = nullptr;
                        for (auto& c : z.session.chords) if (n.start >= c.start - 1e-6 && n.start < c.start + c.length - 1e-6) ch = &c;
                        bool inChord = false;
                        if (ch != nullptr) for (int p : Chords::pitches (*ch, a.keyRoot, a.minor)) inChord = inChord || (p - n.pitch) % 12 == 0;
                        if (! inChord || n.start + n.length > ch->start + ch->length + 1e-6) { allOk = false; std::cout << "  стиль " << st << " нота " << n.pitch << " @" << n.start << "\n"; break; }
                    }
                }
                std::cout << "Узоры аккордов: ровно " << flat.size() << " нот, узором до " << maxN << ", все ноты из аккорда " << allOk << "\n";
                if (! allOk || maxN <= flat.size()) return 1;
                // 0.16: МЕЛОДИЧНОСТЬ и РАНДОМ у аккордов — те же ноты аккорда, другой рисунок
                {
                    auto inChordAll = [&] (const NoteList& nl)
                    {
                        for (auto& n : nl)
                        {
                            const Chord* ch = nullptr;
                            for (auto& c : z.session.chords) if (n.start >= c.start - 1e-6 && n.start < c.start + c.length - 1e-6) ch = &c;
                            bool in = false;
                            if (ch != nullptr) for (int p : Chords::pitches (*ch, a.keyRoot, a.minor)) in = in || (p - n.pitch) % 12 == 0;
                            if (! in || n.start + n.length > ch->start + ch->length + 1e-6) return false;
                        }
                        return true;
                    };
                    auto mel = Chords::render (z.session.chords, a.keyRoot, a.minor, 0.6f, 0, 0.0f, 0.6f, 0.0f);
                    auto rnd = Chords::render (z.session.chords, a.keyRoot, a.minor, 0.6f, 0, 0.0f, 0.6f, 1.0f);
                    std::set<double> starts; for (auto& n : mel) starts.insert (n.start);
                    double sounding = 0; for (auto& n : mel) sounding += n.length;
                    // РАНДОМ теперь только меняет длины: те же ноты, те же начала, другие длительности
                    bool differ = false, sameNotes = rnd.size() == mel.size();
                    for (size_t k = 0; sameNotes && k < rnd.size(); ++k)
                    {
                        sameNotes = rnd[k].pitch == mel[k].pitch && std::abs (rnd[k].start - mel[k].start) < 1e-9;
                        differ = differ || std::abs (rnd[k].length - mel[k].length) > 1e-3;
                    }
                    differ = differ && sameNotes;
                    const bool mOk = inChordAll (mel) && inChordAll (rnd) && starts.size() > z.session.chords.size() * 4;
                    std::cout << "Мелодичность аккордов: ударов " << starts.size() << " (было " << z.session.chords.size()
                              << "), рандом меняет только длины " << differ << ", ноты из аккорда " << mOk << "\n";
                    if (! mOk || ! differ) return 1;
                    // «обновить аккорд»: меняется только этот участок
                    juce::Component* lane = nullptr;
                    for (auto* c : ed->getChildren()) if (dynamic_cast<ChordLane*> (c)) lane = c;
                    auto* cl = dynamic_cast<ChordLane*> (lane);
                    auto chBefore = z.session.chords;
                    if (cl == nullptr || ! cl->onRefreshChord || chBefore.size() < 2) { std::cout << "нет кнопки «обновить аккорд»\n"; return 1; }
                    cl->onRefreshChord (1);
                    auto chAfter = z.getChords();
                    bool othersSame = chAfter.size() == chBefore.size();
                    for (size_t k = 0; othersSame && k < chAfter.size(); ++k) if (k != 1) othersSame = chAfter[k].degree == chBefore[k].degree;
                    const bool changed = othersSame && chAfter[1].degree != chBefore[1].degree;
                    std::cout << "Обновить аккорд: " << Chords::name (chBefore[1], a.keyRoot, a.minor) << " → "
                              << Chords::name (chAfter[1], a.keyRoot, a.minor) << ", остальные те же " << othersSame << "\n";
                    if (! changed) return 1;
                    // три ручки МЕЛОДИИ
                    NoteList line { { 60 + a.keyRoot, 0.0, 2.0, 0.8f }, { 64 + a.keyRoot, 2.0, 2.0, 0.8f }, { 67 + a.keyRoot, 4.0, 1.0, 0.8f } };
                    if (a.minor) { line[1].pitch -= 1; }
                    auto w = MelodyShape::apply (line, a.keyRoot, a.minor, 1.0f, 0.0f, 0.0f);
                    auto m = MelodyShape::apply (line, a.keyRoot, a.minor, 0.0f, 0.8f, 0.0f);
                    auto r0 = MelodyShape::apply (line, a.keyRoot, a.minor, 0.0f, 0.0f, 0.0f);
                    int lo = 127, hi = 0; for (auto& n : w) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
                    bool inKey = true;
                    for (auto* nl : { &w, &m })
                        for (auto& n : *nl) { const int pc = ((n.pitch - a.keyRoot) % 12 + 12) % 12; inKey = inKey && std::find (a.scale.begin(), a.scale.end(), pc) != a.scale.end(); }
                    std::cout << "Ручки мелодии: ширина " << line.size() << " → " << w.size() << " нот (" << (hi - lo) << " полутонов), мелодичность "
                              << m.size() << " нот, ноль = без изменений " << (r0.size() == line.size()) << ", в ладу " << inKey << "\n";
                    if (w.size() < line.size() * 4 || hi - lo < 24 || m.size() < 8 || r0.size() != line.size() || ! inKey) return 1;
                    auto rl = MelodyShape::apply (line, a.keyRoot, a.minor, 0.0f, 0.0f, 1.0f);
                    bool lenOnly = rl.size() == line.size(), lenChanged = false;
                    for (size_t k = 0; lenOnly && k < rl.size(); ++k)
                    {
                        lenOnly = rl[k].pitch == line[k].pitch && rl[k].start == line[k].start;
                        lenChanged = lenChanged || std::abs (rl[k].length - line[k].length) > 1e-3;
                    }
                    auto o1 = MelodyShape::apply (line, a.keyRoot, a.minor, 0.0f, 0.0f, 0.0f, -1);
                    const bool octOk = o1.size() == line.size() && o1[0].pitch == line[0].pitch - 12;
                    std::cout << "Рандом мелодии: только длины " << (lenOnly && lenChanged) << "; октава −1 " << octOk << "\n";
                    if (! lenOnly || ! lenChanged || ! octOk) return 1;
                    // ручки сохраняются в проекте
                    z.chordMelodic.store (0.42f); z.melRandom.store (0.37f);
                    juce::MemoryBlock mb; z.getStateInformation (mb);
                    z.chordMelodic.store (0.0f); z.melRandom.store (0.0f);
                    z.setStateInformation (mb.getData(), (int) mb.getSize());
                    const bool kept2 = std::abs (z.chordMelodic.load() - 0.42f) < 1e-3 && std::abs (z.melRandom.load() - 0.37f) < 1e-3;
                    std::cout << "Ручки сохранены в проекте: " << kept2 << "\n";
                    if (! kept2) return 1;
                }
            }
            if (auto* shotPath = std::getenv ("MH_SHOT"))
            {
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
                juce::File f (juce::String (shotPath).replace (".png", "-key.png")); f.deleteFile();
                juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
            }
        }
        if (auto* shotPath = std::getenv ("MH_SHOT"))
        {
            for (int dark = 0; dark < 2; ++dark)
            {
                q2.session.darkTheme = dark == 1;
                q2.drumsOn.store (true);
                std::unique_ptr<juce::AudioProcessorEditor> ed (q2.createEditor());
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
                juce::File f (juce::String (shotPath).replace (".png", dark ? "-dark.png" : ".png")); f.deleteFile();
                juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
            }
        }
    }
    bool ok = total > 40 && cap.size() == 10 && peakPass > 0.01f && peak > 0.01f && tail < 0.02f && p2.getCapturedCount() == 10;
    std::cout << (ok ? "OK" : "FAIL") << "\n";
    return ok ? 0 : 1;
}
