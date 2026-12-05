#pragma once
#include <juce_core/juce_core.h>
#include <vector>

#define RU(x) juce::String::fromUTF8(x)

struct MNote
{
    int pitch = 60;
    double start = 0.0;   // в долях (четвертях) от начала фразы
    double length = 1.0;  // в долях
    float velocity = 0.8f;
    int channel = 1;      // 1 мелодия, 2 аккорды
};

using NoteList = std::vector<MNote>;

struct Analysis
{
    bool valid = false;
    int keyRoot = 0;          // 0 = C
    bool minor = false;
    std::vector<int> scale;   // ступени лада (полутоны от тоники)
    int lowest = 60, highest = 72;
    double lengthBeats = 4.0; // длина фразы, кратна такту
    int bars = 1;
    double beatsPerBar = 4.0; // длина такта в четвертях (6/8 = 3.0)
    int octaveLimit = 0;      // 0 = без ограничения
    int center = 66;          // центр диапазона для ограничения октав
    bool manualKey = false;
    double density = 1.0;     // нот на долю
    double avgLength = 0.5;
    double syncopation = 0.0; // доля нот не на сильных позициях
    juce::String summary;
};

struct Variant
{
    juce::String title;
    juce::String kind;        // Убрать / Добавить / Ход
    juce::String description;
    juce::String tip;
    juce::String source;      // откуда техника
    juce::String why;         // почему вариант получил такую оценку
    double score = 0.0;       // 0..1, оценка «критика»
    NoteList notes;
    double lengthBeats = 4.0;
};

juce::String noteName (int pitch);
