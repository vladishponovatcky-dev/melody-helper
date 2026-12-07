#pragma once
#include "MelodyTypes.h"


namespace Chords
{
    constexpr int numTypes = 5;
    std::vector<int> pitches (const Chord& c, int keyRoot, bool minor);
    juce::String name (const Chord& c, int keyRoot, bool minor);
    juce::String roman (const Chord& c, int keyRoot, bool minor);
    // аккорды под мелодию: по одному на такт, adventurous 0..1
    ChordList generate (const NoteList& melody, const Analysis& a, double adventurous, juce::int64 seed);
    NoteList toNotes (const ChordList& chords, int keyRoot, bool minor, float velocity = 0.55f);
    // как играть аккорды: 0 — ровно (держатся весь участок), остальные — узором из тех же нот
    juce::StringArray styleNames();
    // spread 0..1 — насколько аккорд растянут по октавам; colour 0..1 — сколько добавочных интервалов (7, 9, 11, 13)
    std::vector<int> voicing (const Chord& c, int keyRoot, bool minor, float spread, float colour);
    // width — сколько нот и октав (вместе: интервалы + растяжка); melodic — аккорд распадается на мелодию,
    // в промежутках где-то убирает, где-то добавляет ноты того же аккорда; random — случайно удлиняет/укорачивает ноты
    NoteList render (const ChordList& chords, int keyRoot, bool minor, float velocity, int style,
                     float width = 0.0f, float melodic = 0.0f, float random = 0.0f);
    // «обновить аккорд»: другой аккорд в участке i (под мелодию и соседей), новый рисунок
    Chord alternative (const ChordList& chords, int i, const NoteList& melody, const Analysis& a, juce::int64 seed);
}
