#pragma once
#include "MelodyTypes.h"

namespace Generator
{
    juce::StringArray genreNames();
    std::vector<Variant> makeVariants (const NoteList& melody, const Analysis& a, int genre, juce::int64 seed);
    juce::String recommendBpm (const Analysis& a, int genre, double hostBpm);
    juce::String genreTip (int genre, juce::int64 seed);
}
