#pragma once
#include "MelodyTypes.h"

namespace Analyzer
{
    // «агент тональности»: в какой тональности звучат ноты (Крумханзль–Шмуклер), уверенность 0..1
    struct KeyGuess { int root = 0; bool minor = false; float confidence = 0.0f; bool valid = false; };
    KeyGuess detectKey (const NoteList& notes);
    // Убирает дубликаты (из-за повторов петли), сдвигает фразу к началу такта
    NoteList normalise (const NoteList& raw, double beatsPerBar);
    // forcedBars > 0 — длина задана вручную
    Analysis analyse (const NoteList& notes, double beatsPerBar, int forcedBars = 0);
    // перенос структуры в другую тональность (по ступеням лада)
    NoteList transposeToKey (const NoteList& notes, int srcRoot, bool srcMinor, int dstRoot, bool dstMinor);
    // сжать ноты в диапазон N октав вокруг центра
    void foldOctaves (NoteList& notes, int octaves, int center);
    int medianPitch (const NoteList& notes);
    // обрезать до длины L; если материала меньше половины — повторить по тактам
    void fitLength (NoteList& notes, double L, double barLen, bool tile);
    void setKey (Analysis& a, int root, bool minor);
    juce::String keyName (const Analysis& a);
}
