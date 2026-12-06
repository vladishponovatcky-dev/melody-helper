#pragma once
#include "MelodyTypes.h"
#include <functional>

// Голос → MIDI: определение высоты (YIN), разбиение на ноты, подтягивание к ладу и выравнивание по сетке.
// Чистый C++ (без звука и окон), чтобы проверять тестами.
namespace VoiceToMidi
{
    struct Settings
    {
        double grid = 0.25;          // шаг сетки в долях (0.25 = 1/16); 0 = без выравнивания
        double strength = 1.0;       // сила выравнивания 0..1
        bool snapToScale = true;     // подтягивать ноты к ладу
        int keyChoice = 0;           // 0 = определить по пению, 1..12 мажор C..B, 13..24 минор C..B
        double minNoteSec = 0.07;    // короче — шум/согласная, выбрасываем
        float fminHz = 70.0f, fmaxHz = 1100.0f;
    };

    struct Result
    {
        NoteList notes;              // start/length — в долях проекта (ppq)
        int keyRoot = 0; bool minor = false; bool keyFound = false;
        int framesVoiced = 0, frames = 0;
    };

    // x — моно-сигнал с частотой sr; secToPpq переводит секунды от начала записи в доли проекта
    Result transcribe (const float* x, int n, double sr, const std::function<double (double)>& secToPpq, const Settings& s);

    // Одна оценка высоты (для индикатора): Гц или 0, если не тон
    float pitchOf (const float* x, int n, double sr, float fmin = 70.0f, float fmax = 1100.0f, float* confidence = nullptr);
}
