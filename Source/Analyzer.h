#pragma once
#include "MelodyTypes.h"

namespace Analyzer
{
    // Убирает дубликаты (из-за повторов петли), сдвигает фразу к началу такта
    NoteList normalise (const NoteList& raw, int beatsPerBar);
    Analysis analyse (const NoteList& notes, int beatsPerBar);
    juce::String keyName (const Analysis& a);
}
