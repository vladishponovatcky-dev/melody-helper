#include "LineGen.h"
#include "Generator.h"
#include <algorithm>
#include <cmath>

namespace
{
const Chord* chordAt (const ChordList& ch, double beat)
{
    for (auto& c : ch) if (beat >= c.start - 1e-6 && beat < c.start + c.length - 1e-6) return &c;
    return ch.empty() ? nullptr : &ch.back();
}

int scaleShift (int pitch, int steps, const Analysis& a)
{
    // сдвиг по ступеням лада
    auto inScale = [&] (int p) { const int pc = ((p - a.keyRoot) % 12 + 12) % 12; return std::find (a.scale.begin(), a.scale.end(), pc) != a.scale.end(); };
    int p = pitch;
    while (! inScale (p)) --p;
    const int dir = steps > 0 ? 1 : -1;
    for (int k = 0; k < std::abs (steps); ++k) { p += dir; while (! inScale (p)) p += dir; }
    return p;
}

int nearestOf (const std::vector<int>& pcs, int target)
{
    int best = target, bd = 100;
    for (int o = 2; o <= 8; ++o)
        for (int pc : pcs)
        {
            const int p = o * 12 + pc;
            if (std::abs (p - target) < bd) { bd = std::abs (p - target); best = p; }
        }
    return best;
}

std::vector<int> chordPcs (const Chord& c, const Analysis& a)
{
    std::vector<int> out;
    for (int p : Chords::pitches (c, a.keyRoot, a.minor)) out.push_back (p % 12);
    return out;
}
}

namespace LineGen
{
std::vector<Variant> arpeggios (const ChordList& chords, const Analysis& a, int genre, juce::int64 seed, int count)
{
    std::vector<Variant> out;
    if (chords.empty()) return out;
    struct Pat { const char* name; std::vector<int> idx; };
    static const std::vector<Pat> pats {
        { "вверх", { 0, 1, 2, 3 } }, { "вниз", { 3, 2, 1, 0 } }, { "вверх-вниз", { 0, 1, 2, 3, 2, 1 } },
        { "ломаное", { 0, 2, 1, 3 } }, { "Альберти", { 0, 2, 1, 2 } }, { "корень-верх", { 0, 3, 1, 3, 2, 3 } },
        { "пульс", { 0, 3, 0, 4 } }, { "волна", { 0, 1, 2, 3, 4, 3, 2, 1 } },
    };
    juce::Random r (seed ^ 0x5a17);
    const double dens = Generator::genreDensity (genre);
    std::vector<int> order ((size_t) pats.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = (int) i;
    for (int i = (int) order.size() - 1; i > 0; --i) std::swap (order[(size_t) i], order[(size_t) r.nextInt (i + 1)]);

    for (int n = 0; n < count && n < (int) order.size(); ++n)
    {
        const auto& pat = pats[(size_t) order[(size_t) n]];
        // темп нот: плотные жанры — 1/16, спокойные — 1/8, иногда триоли
        double step = (dens > 1.7 || r.nextFloat() < 0.35f) ? 0.25 : 0.5;
        juce::String rateName = step < 0.3 ? "1/16" : "1/8";
        if (r.nextFloat() < 0.15f) { step = 1.0 / 3.0; rateName = RU ("триоли"); }
        const bool stacc = r.nextBool();
        const int octUp = r.nextFloat() < 0.3f ? 24 : 12;

        NoteList notes;
        int k = 0;
        for (double t = 0; t < a.lengthBeats - 1e-6; t += step, ++k)
        {
            const Chord* c = chordAt (chords, t);
            if (c == nullptr) break;
            auto tones = Chords::pitches (*c, a.keyRoot, a.minor);
            const size_t base = tones.size();
            for (size_t i = 0; i < base; ++i) tones.push_back (tones[i] + 12); // вторая октава
            const int idx = pat.idx[(size_t) k % pat.idx.size()];
            const int p = tones[(size_t) juce::jlimit (0, (int) tones.size() - 1, idx)] + octUp - 12 + 12;
            const float vel = (std::fmod (t, 1.0) < 1e-6) ? 0.85f : 0.65f;
            notes.push_back ({ juce::jlimit (36, 100, p), t, step * (stacc ? 0.55 : 0.95), vel });
        }
        Variant v;
        v.title = RU ("Арпеджио: ") + RU (pat.name) + " " + rateName;
        v.kind = RU ("Новое");
        v.description = RU ("Арпеджио по твоим аккордам: ") + RU (pat.name) + ", " + rateName
                      + (stacc ? RU (", отрывисто") : RU (", связно"))
                      + RU (". Меняешь аккорды — нажми «Арпеджио» ещё раз, и оно подстроится.");
        v.source = RU ("Генератор арпеджио по аккордам");
        v.notes = std::move (notes);
        v.lengthBeats = a.lengthBeats;
        v.score = Generator::judgeNotes (v.notes, {}, a, genre, v.why);
        v.tip = Generator::randomTip (genre, r);
        out.push_back (std::move (v));
    }
    return out;
}

std::vector<Variant> melodies (const ChordList& chords, const Analysis& a, int genre, juce::int64 seed, int count)
{
    std::vector<Variant> cands;
    if (chords.empty()) return cands;
    const double bar = a.beatsPerBar;
    const int bars = std::max (1, a.bars);
    const int steps = std::max (1, (int) std::lround (bar * 4.0));

    for (int attempt = 0; attempt < count * 3; ++attempt)
    {
        juce::Random r (seed * 31 + attempt * 7919 + 3);
        // ритмы: A — главный, B — контраст; схема A A B A (или A B A B)
        const juce::String rA = Generator::randomRhythm (genre, r), rB = Generator::randomRhythm (genre, r);
        const bool aaba = r.nextFloat() < 0.65f;
        const int center = 67 + r.nextInt (7);
        int prev = nearestOf (chordPcs (chords.front(), a), center);
        NoteList notes;
        NoteList firstBar; // для повторения мотива

        for (int b = 0; b < bars; ++b)
        {
            const bool useB = aaba ? (b % 4 == 2) : (b % 2 == 1);
            const juce::String rh = useB ? rB : rA;
            const bool repeatMotif = ! useB && b > 0 && ! firstBar.empty() && r.nextFloat() < 0.6f;
            if (repeatMotif)
            {
                // тот же мотив, высоты подогнаны под текущий аккорд
                const Chord* c = chordAt (chords, b * bar);
                const int shift = r.nextBool() ? 0 : (r.nextBool() ? 1 : -1);
                for (auto n : firstBar)
                {
                    n.start += b * bar;
                    n.pitch = scaleShift (n.pitch, shift, a);
                    if (std::abs (n.start - std::round (n.start)) < 1e-6 && c != nullptr)
                        n.pitch = nearestOf (chordPcs (*c, a), n.pitch);
                    notes.push_back (n);
                    prev = n.pitch;
                }
                continue;
            }
            for (int s = 0; s < steps; ++s)
            {
                if (rh[s % 16] != 'x') continue;
                int len = 1;
                while (s + len < steps && rh[(s + len) % 16] == '-') ++len;
                const double t = b * bar + s * 0.25;
                const Chord* c = chordAt (chords, t);
                const bool strong = (s % 4) == 0;
                int p;
                if (strong && c != nullptr)
                {
                    auto pcs = chordPcs (*c, a);
                    // тон аккорда рядом с предыдущей нотой, иногда — скачок
                    int target = prev + (r.nextFloat() < 0.2f ? (r.nextBool() ? 5 : -5) : 0);
                    target += (center - target) / 4; // тянемся к центру диапазона
                    p = nearestOf (pcs, target);
                }
                else
                {
                    const int dir = prev > center + 5 ? -1 : prev < center - 5 ? 1 : (r.nextBool() ? 1 : -1);
                    p = scaleShift (prev, r.nextFloat() < 0.8f ? dir : 2 * dir, a);
                }
                notes.push_back ({ juce::jlimit (48, 96, p), t, len * 0.25 * 0.92, strong ? 0.85f : 0.7f });
                prev = p;
            }
            if (b == 0) firstBar = notes;
        }
        if (notes.size() < 2) continue;
        // конец — на тонику, нота подлиннее
        auto& last = notes.back();
        int tonic = a.keyRoot;
        while (tonic < last.pitch - 6) tonic += 12;
        last.pitch = tonic;
        last.length = std::max (last.length, std::min (2.0, a.lengthBeats - last.start));

        Variant v;
        v.title = RU ("Новая мелодия ") + juce::String (attempt + 1);
        v.kind = RU ("Новое");
        v.description = RU ("Мелодия, сочинённая по твоим аккордам: на сильных долях — тоны аккорда, между ними — плавные ходы по ладу. Схема ")
                      + (aaba ? "A-A-B-A" : "A-B-A-B") + RU (", ритм из базы жанра, конец на тонике.");
        v.source = RU ("Генератор мелодий: тоны аккорда + проходящие ноты + повтор мотива");
        v.notes = std::move (notes);
        v.lengthBeats = a.lengthBeats;
        v.score = Generator::judgeNotes (v.notes, {}, a, genre, v.why);
        v.tip = Generator::randomTip (genre, r);
        cands.push_back (std::move (v));
    }
    std::sort (cands.begin(), cands.end(), [] (const Variant& x, const Variant& y) { return x.score > y.score; });
    if ((int) cands.size() > count) cands.resize ((size_t) count);
    for (size_t i = 0; i < cands.size(); ++i) cands[i].title = RU ("Новая мелодия ") + juce::String ((int) i + 1);
    return cands;
}
}
