#pragma once
#include "MelodyTypes.h"
#include "Chords.h"

// Новые линии поверх аккордов: арпеджио и мелодии
namespace LineGen
{
    std::vector<Variant> arpeggios (const ChordList& chords, const Analysis& a, int genre, juce::int64 seed, int count = 6);
    std::vector<Variant> melodies (const ChordList& chords, const Analysis& a, int genre, juce::int64 seed, int count = 6);
}
