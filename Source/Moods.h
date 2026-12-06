#pragma once
#include "MelodyTypes.h"
#include "Chords.h"

// Идеи аккордов и разделы настроений (A, B, C…)
namespace Moods
{
    constexpr int count = 8;
    juce::String letter (int mood);          // "A"…
    juce::String name (int mood);            // «Весёлое»…
    juce::String hint (int mood);            // коротко: чем звучит
    juce::uint32 colour (int mood);          // ARGB

    // прогрессия по ступеням, разложенная на длину фразы
    ChordList layout (const std::vector<int>& degrees, const std::vector<int>& types, const Analysis& a);
    // насколько аккорды подходят к мелодии (-0.5…1)
    double fit (const ChordList& chords, const NoteList& melody, const Analysis& a);

    // «+ Аккорды»: варианты популярных прогрессий под мелодию (ноты варианта = base)
    std::vector<Variant> chordIdeas (const NoteList& base, const Analysis& a, int genre, juce::int64 seed, int n = 6);
    // раздел настроения: мелодии + свои аккорды
    std::vector<Variant> make (int mood, const NoteList& original, const Analysis& a, int genre, juce::int64 seed, int n = 6);
}
