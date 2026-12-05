#pragma once
#include "MelodyTypes.h"

namespace Analyzer
{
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
