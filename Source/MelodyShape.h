#pragma once
#include "MelodyTypes.h"

// Три ручки модуля МЕЛОДИЯ — применяются поверх выбранной мелодии, исходные ноты не меняются.
namespace MelodyShape
{
    // width — сколько нот и октав (терция/секста ниже, октавные дубли);
    // melodic — длинные ноты распадаются на короткие ходы по ладу (с промежутками);
    // random — где-то убирает ноту, где-то добавляет ноту лада в промежуток.
    NoteList apply (const NoteList& melody, int keyRoot, bool minor, float width, float melodic, float random);
}
