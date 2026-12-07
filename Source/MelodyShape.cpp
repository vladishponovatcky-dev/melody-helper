#include "MelodyShape.h"
#include <algorithm>
#include <cmath>

namespace MelodyShape
{
namespace
{
    const int majorSteps[7] = { 0, 2, 4, 5, 7, 9, 11 };
    const int minorSteps[7] = { 0, 2, 3, 5, 7, 8, 10 };

    // номер ступени (сквозной, с октавами) ближайшей ноты лада
    int toDegree (int p, int root, bool minor)
    {
        const int* s = minor ? minorSteps : majorSteps;
        const int rel = p - root;
        const int oct = (int) std::floor (rel / 12.0);
        const int pc = rel - oct * 12;
        int best = 0, bestD = 99;
        for (int i = 0; i < 7; ++i)
        {
            const int d = std::abs (s[i] - pc);
            if (d < bestD) { bestD = d; best = i; }
        }
        if (std::abs (12 - pc) < bestD) return (oct + 1) * 7;
        return oct * 7 + best;
    }

    int fromDegree (int deg, int root, bool minor)
    {
        const int* s = minor ? minorSteps : majorSteps;
        const int oct = (int) std::floor (deg / 7.0);
        return root + oct * 12 + s[deg - oct * 7];
    }

    // сдвиг на k ступеней лада (нота вне лада сначала прилипает к ладу)
    int moveScale (int p, int k, int root, bool minor) { return fromDegree (toDegree (p, root, minor) + k, root, minor); }

    juce::int64 seedOf (const NoteList& n)
    {
        juce::int64 h = 1469598103;
        for (auto& x : n) h = h * 31 + x.pitch * 7 + (juce::int64) std::lround (x.start * 96.0);
        return h;
    }

    void sortNotes (NoteList& n)
    {
        std::sort (n.begin(), n.end(), [] (const MNote& a, const MNote& b) { return a.start < b.start || (a.start == b.start && a.pitch < b.pitch); });
    }
}

NoteList apply (const NoteList& melody, int keyRoot, bool minor, float width, float melodic, float random, int octave)
{
    if (octave != 0)
    {
        NoteList up = melody;
        for (auto& x : up) x.pitch = juce::jlimit (0, 127, x.pitch + octave * 12);
        return apply (up, keyRoot, minor, width, melodic, random, 0);
    }
    if (melody.empty() || (width <= 0.02f && melodic <= 0.02f && random <= 0.02f)) return melody;
    juce::Random r (seedOf (melody));
    const int root = ((keyRoot % 12) + 12) % 12;
    NoteList mel = melody;
    sortNotes (mel);
    double end = 0.0;
    for (auto& x : mel) end = std::max (end, x.start + x.length);

    // МЕЛОДИЧНОСТЬ: длинная нота распадается на ход по ладу к следующей ноте
    if (melodic > 0.02f)
    {
        const double step = melodic < 0.34f ? 1.0 : (melodic < 0.67f ? 0.5 : 0.25);
        NoteList res;
        for (size_t i = 0; i < mel.size(); ++i)
        {
            const auto& x = mel[i];
            if (x.length < step * 1.5) { res.push_back (x); continue; }
            const int target = i + 1 < mel.size() ? mel[i + 1].pitch : x.pitch;
            int deg = toDegree (x.pitch, root, minor);
            const int tDeg = toDegree (target, root, minor);
            const int lo = deg - 4, hi = deg + 4;   // не уходить далеко от исходной ноты
            int sub = 0;
            for (double t = x.start; t < x.start + x.length - 1e-6; t += step, ++sub)
            {
                int p = x.pitch;
                if (sub > 0)
                {
                    int dir = tDeg > deg ? 1 : (tDeg < deg ? -1 : (r.nextBool() ? 1 : -1));
                    if (r.nextFloat() < 0.3f * melodic) dir = -dir;                     // иногда шаг назад
                    deg = juce::jlimit (lo, hi, deg + dir * (r.nextFloat() < 0.8f ? 1 : 2));
                    if (r.nextFloat() < 0.25f) deg = toDegree (x.pitch, root, minor);    // возврат к опорной ноте
                    p = fromDegree (deg, root, minor);
                }
                const double nl = std::min (step * (0.92 - 0.35 * melodic), x.start + x.length - t);
                if (nl > 0.04)
                    res.push_back ({ juce::jlimit (24, 108, p), t, nl,
                                     juce::jlimit (0.05f, 1.0f, sub == 0 ? x.velocity : x.velocity * (0.78f + 0.17f * r.nextFloat())), x.channel });
            }
        }
        mel = res;
        sortNotes (mel);
    }

    // МЕЛОДИЧНОСТЬ (вторая половина): где-то убрать, где-то добавить ноту в промежуток
    if (melodic > 0.02f && ! mel.empty())
    {
        const float amt = melodic * 0.8f;
        NoteList res;
        for (size_t i = 0; i < mel.size(); ++i)
            if (i == 0 || r.nextFloat() >= amt * 0.35f) res.push_back (mel[i]);
        const double grid = melodic > 0.67f ? 0.25 : 0.5;
        const size_t kept = res.size();
        for (double t = grid; t < end - grid * 0.5; t += grid)
        {
            bool busy = false;
            const MNote* prev = nullptr;
            for (size_t k = 0; k < kept; ++k)
            {
                const auto& x = res[k];
                busy = busy || (x.start <= t + 1e-6 && x.start + x.length > t + 0.02);
                if (x.start <= t && (prev == nullptr || x.start > prev->start)) prev = &x;
            }
            if (busy || prev == nullptr || r.nextFloat() > amt * 0.5f) continue;
            const int p = moveScale (prev->pitch, r.nextInt (5) - 2, root, minor);
            res.push_back ({ juce::jlimit (24, 108, p), t, std::min (grid * 0.85, end - t), prev->velocity * (0.75f + 0.2f * r.nextFloat()), prev->channel });
        }
        mel = res;
        sortNotes (mel);
    }

    // РАНДОМ: ничего не убирает и не добавляет — случайно удлиняет или укорачивает ноты
    if (random > 0.02f && ! mel.empty())
    {
        juce::Random rl (seedOf (melody) * 7 + 3);
        for (size_t i = 0; i < mel.size(); ++i)
        {
            auto& x = mel[i];
            const double k = rl.nextBool() ? 1.0 + random * 1.2 * rl.nextDouble() : 1.0 - random * 0.65 * rl.nextDouble();
            double limit = end - x.start;                       // не дальше конца фразы
            for (size_t j = i + 1; j < mel.size(); ++j)         // и не наезжать на ту же ноту дальше
                if (mel[j].pitch == x.pitch && mel[j].start > x.start + 1e-6) { limit = std::min (limit, mel[j].start - x.start - 0.01); break; }
            x.length = juce::jlimit (0.06, std::max (0.06, limit), x.length * k);
        }
    }

    // ШИРИНА: подголоски и октавы — чем больше, тем больше нот и октав
    if (width > 0.02f)
    {
        NoteList res;
        for (auto& x : mel)
        {
            res.push_back (x);
            auto add = [&] (int p, float k) { res.push_back ({ juce::jlimit (24, 108, p), x.start, x.length, x.velocity * k, x.channel }); };
            if (width > 0.15f) add (moveScale (x.pitch, -2, root, minor), 0.72f);          // терция ниже
            if (width > 0.40f) add (x.pitch - 12, 0.7f);                                     // октава ниже
            if (width > 0.60f) add (moveScale (x.pitch, -5, root, minor), 0.62f);          // секста ниже (ещё нота)
            if (width > 0.80f) add (x.pitch + 12, 0.55f);                                    // октава сверху
            if (width > 0.95f) add (x.pitch - 24, 0.6f);                                     // две октавы вниз
        }
        mel = res;
        sortNotes (mel);
    }
    return mel;
}
}
