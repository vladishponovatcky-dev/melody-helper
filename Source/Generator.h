#pragma once
#include "MelodyTypes.h"

namespace Generator
{
    juce::StringArray genreNames();
    int genreFamily (int genre);
    juce::String randomRhythm (int genre, juce::Random& r);
    double genreDensity (int genre);
    juce::String randomTip (int genre, juce::Random& r);
    // оценка «критика» для любых нот (0..1) + пояснение
    double judgeNotes (const NoteList& notes, const NoteList& original, const Analysis& a, int genre, juce::String& why);
    std::vector<Variant> makeVariants (const NoteList& melody, const Analysis& a, int genre, juce::int64 seed);
    juce::String recommendBpm (const Analysis& a, int genre, double hostBpm);
    juce::String genreTip (int genre, juce::int64 seed);
}
