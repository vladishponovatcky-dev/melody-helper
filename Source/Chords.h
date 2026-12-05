#pragma once
#include "MelodyTypes.h"

struct Chord
{
    int degree = 0;      // ступень лада 0..6
    int type = 0;        // 0 трезвучие, 1 септаккорд, 2 sus2, 3 sus4, 4 add9
    double start = 0.0;  // в четвертях
    double length = 4.0;
};

using ChordList = std::vector<Chord>;

namespace Chords
{
    constexpr int numTypes = 5;
    std::vector<int> pitches (const Chord& c, int keyRoot, bool minor);
    juce::String name (const Chord& c, int keyRoot, bool minor);
    juce::String roman (const Chord& c, int keyRoot, bool minor);
    // аккорды под мелодию: по одному на такт, adventurous 0..1
    ChordList generate (const NoteList& melody, const Analysis& a, double adventurous, juce::int64 seed);
    NoteList toNotes (const ChordList& chords, int keyRoot, bool minor, float velocity = 0.55f);
}
