#include "Chords.h"
#include <cmath>
#include <algorithm>

namespace
{
const int majSteps[7] = { 0, 2, 4, 5, 7, 9, 11 };
const int minSteps[7] = { 0, 2, 3, 5, 7, 8, 10 };
const char* noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

int degPitch (int D, int root, bool minor)
{
    const int* st = minor ? minSteps : majSteps;
    const int oct = D >= 0 ? D / 7 : -((-D + 6) / 7);
    return root + 12 * oct + st[D - oct * 7];
}

std::vector<int> degreesFor (const Chord& c)
{
    const int d = c.degree;
    switch (c.type)
    {
        case 1:  return { d, d + 2, d + 4, d + 6 };
        case 2:  return { d, d + 1, d + 4 };
        case 3:  return { d, d + 3, d + 4 };
        case 4:  return { d, d + 2, d + 4, d + 8 };
        default: return { d, d + 2, d + 4 };
    }
}

// Вероятные переходы между ступенями (по поп/EDM-практике)
const double majPrior[7][7] = {
    // I    ii   iii  IV   V    vi   vii
    { 0.3, 0.6, 0.4, 0.9, 0.9, 0.8, 0.1 }, // I
    { 0.3, 0.2, 0.2, 0.4, 1.0, 0.3, 0.4 }, // ii
    { 0.3, 0.4, 0.2, 0.7, 0.3, 0.9, 0.1 }, // iii
    { 0.8, 0.5, 0.3, 0.2, 0.9, 0.5, 0.1 }, // IV
    { 1.0, 0.2, 0.3, 0.6, 0.2, 0.8, 0.1 }, // V
    { 0.4, 0.8, 0.5, 0.9, 0.6, 0.2, 0.1 }, // vi
    { 1.0, 0.1, 0.5, 0.2, 0.2, 0.3, 0.1 }, // vii°
};
const double minPrior[7][7] = {
    // i    ii°  III  iv   v    VI   VII
    { 0.3, 0.2, 0.6, 0.8, 0.5, 0.9, 0.8 }, // i
    { 0.4, 0.1, 0.2, 0.3, 0.7, 0.2, 0.3 }, // ii°
    { 0.5, 0.1, 0.2, 0.5, 0.3, 0.7, 0.7 }, // III
    { 0.7, 0.2, 0.3, 0.2, 0.6, 0.5, 0.7 }, // iv
    { 0.8, 0.1, 0.3, 0.4, 0.2, 0.6, 0.4 }, // v
    { 0.5, 0.2, 0.7, 0.6, 0.4, 0.2, 0.9 }, // VI
    { 0.9, 0.1, 0.8, 0.4, 0.3, 0.5, 0.2 }, // VII
};
}

namespace Chords
{
std::vector<int> pitches (const Chord& c, int keyRoot, bool minor)
{
    std::vector<int> out;
    for (int D : degreesFor (c)) out.push_back (degPitch (D, keyRoot, minor));
    // корень аккорда в октаве 48..59 (C3..B3)
    int shift = 0;
    while (out[0] + shift < 48) shift += 12;
    while (out[0] + shift >= 60) shift -= 12;
    for (auto& p : out) p += shift;
    return out;
}

juce::String name (const Chord& c, int keyRoot, bool minor)
{
    const int r = degPitch (c.degree, keyRoot, minor);
    const int third = degPitch (c.degree + 2, keyRoot, minor) - r;
    const int fifth = degPitch (c.degree + 4, keyRoot, minor) - r;
    juce::String n = noteNames[((r % 12) + 12) % 12];
    juce::String q = (third == 3 && fifth == 6) ? "dim" : (third == 3) ? "m" : (fifth == 8) ? "aug" : "";
    switch (c.type)
    {
        case 1:
        {
            const int sev = degPitch (c.degree + 6, keyRoot, minor) - r;
            if (q == "dim") return n + "m7b5";
            if (q == "m") return n + (sev == 11 ? "m(maj7)" : "m7");
            return n + (sev == 11 ? "maj7" : "7");
        }
        case 2:  return n + "sus2";
        case 3:  return n + "sus4";
        case 4:  return n + q + "add9";
        default: return n + q;
    }
}

juce::String roman (const Chord& c, int keyRoot, bool minor)
{
    static const char* up[7] = { "I", "II", "III", "IV", "V", "VI", "VII" };
    static const char* lo[7] = { "i", "ii", "iii", "iv", "v", "vi", "vii" };
    const int r = degPitch (c.degree, keyRoot, minor);
    const int third = degPitch (c.degree + 2, keyRoot, minor) - r;
    const int fifth = degPitch (c.degree + 4, keyRoot, minor) - r;
    juce::String s = third == 3 ? lo[c.degree] : up[c.degree];
    if (third == 3 && fifth == 6) s << juce::String::fromUTF8 ("°");
    return s;
}

ChordList generate (const NoteList& melody, const Analysis& a, double adventurous, juce::int64 seed)
{
    ChordList out;
    if (! a.valid) return out;
    juce::Random r (seed);
    const double bar = a.beatsPerBar;
    const int slots = std::max (1, a.bars);
    const auto& prior = a.minor ? minPrior : majPrior;
    const double temp = 0.12 + adventurous * 0.9;
    int prev = -1;

    for (int s = 0; s < slots; ++s)
    {
        const double t0 = s * bar, t1 = t0 + bar;
        double score[7];
        for (int d = 0; d < 7; ++d)
        {
            Chord c { d, 0, t0, bar };
            std::vector<int> pcs;
            for (int p : pitches (c, a.keyRoot, a.minor)) pcs.push_back (p % 12);
            double fit = 0, total = 0;
            for (auto& n : melody)
            {
                const double ov = std::min (t1, n.start + n.length) - std::max (t0, n.start);
                if (ov <= 0) continue;
                const bool strong = std::abs (n.start - std::round (n.start)) < 0.01;
                const double w = ov * (strong ? 1.5 : 1.0);
                const bool inChord = std::find (pcs.begin(), pcs.end(), n.pitch % 12) != pcs.end();
                fit += inChord ? w : -0.5 * w;
                total += w;
            }
            double sc = total > 0 ? fit / total : 0.3;
            sc += 0.6 * (prev < 0 ? (d == 0 ? 0.9 : d == 5 ? 0.5 : 0.2) : prior[prev][d]);
            if (s == slots - 1 && slots > 1)
                sc += (d == 0 || d == 4 || (a.minor && d == 6)) ? 0.25 : 0.0;
            if (d == (a.minor ? 1 : 6)) sc -= 0.4; // уменьшённые — редко
            if (d == prev) sc -= 0.35;             // не повторять аккорд подряд
            score[d] = sc;
        }
        // softmax-выбор: «смелость» = температура
        double mx = *std::max_element (score, score + 7), sum = 0, pr[7];
        for (int d = 0; d < 7; ++d) { pr[d] = std::exp ((score[d] - mx) / temp); sum += pr[d]; }
        double x = r.nextDouble() * sum;
        int pick = 0;
        for (int d = 0; d < 7; ++d) { x -= pr[d]; if (x <= 0) { pick = d; break; } }

        Chord c { pick, 0, t0, bar };   // добавочные интервалы — ручкой «Интервалы» при игре
        out.push_back (c);
        prev = pick;
    }
    // последний аккорд — до конца фразы
    if (! out.empty()) out.back().length = a.lengthBeats - out.back().start;
    return out;
}

NoteList toNotes (const ChordList& chords, int keyRoot, bool minor, float velocity)
{
    NoteList out;
    for (auto& c : chords)
        for (int p : pitches (c, keyRoot, minor))
            out.push_back ({ p, c.start, std::max (0.1, c.length - 0.02), velocity, 2 });
    return out;
}

juce::StringArray styleNames()
{
    return { juce::String::fromUTF8 ("Ровно (держать)"), juce::String::fromUTF8 ("Пульс 1/4"), juce::String::fromUTF8 ("Пульс 1/8"),
             juce::String::fromUTF8 ("Синкопа 3-3-2"), juce::String::fromUTF8 ("Арпеджио вверх"), juce::String::fromUTF8 ("Арпеджио вниз"),
             juce::String::fromUTF8 ("Вверх-вниз"), juce::String::fromUTF8 ("Ломаное 1/16"), juce::String::fromUTF8 ("Альберти"),
             juce::String::fromUTF8 ("Бас + аккорд") };
}

std::vector<int> voicing (const Chord& c, int keyRoot, bool minor, float spread, float colour)
{
    // ступени аккорда + добавочные интервалы по «Интервалам»
    auto degs = degreesFor (c);
    auto has = [&] (int d) { return std::find (degs.begin(), degs.end(), d) != degs.end(); };
    const int d = c.degree;
    const bool dim = d == (minor ? 1 : 6);
    if (! dim)
    {
        if (colour > 0.2f && ! has (d + 6)) degs.push_back (d + 6);    // септима
        if (colour > 0.45f && ! has (d + 8)) degs.push_back (d + 8);   // нона
        if (colour > 0.7f && ! has (d + 10)) degs.push_back (d + 10);  // ундецима
        if (colour > 0.88f && ! has (d + 12)) degs.push_back (d + 12); // терцдецима
    }
    std::vector<int> p;
    for (int D : degs) p.push_back (degPitch (D, keyRoot, minor));
    int shift = 0;
    while (p[0] + shift < 48) shift += 12;
    while (p[0] + shift >= 60) shift -= 12;
    for (auto& x : p) x += shift;
    std::sort (p.begin(), p.end());
    // растяжка по октавам: открытое расположение, бас ниже, дубль сверху
    if (spread > 0.2f && p.size() >= 3)
        for (size_t i = 1; i < p.size(); i += 2) p[i] += 12;         // каждый второй голос на октаву выше
    const int root = p.front();
    auto above = [&] (int pc) { int x = pc; const int top = *std::max_element (p.begin(), p.end()); while (x <= top) x += 12; return x; };
    if (spread > 0.45f) p.push_back (root - 12);                                   // бас октавой ниже
    if (spread > 0.7f)  p.push_back (above (root % 12));                            // корень сверху
    if (spread > 0.9f)  p.push_back (above (degPitch (d + 4, keyRoot, minor) % 12)); // квинта ещё выше
    std::sort (p.begin(), p.end());
    p.erase (std::unique (p.begin(), p.end()), p.end());
    for (auto& x : p) x = juce::jlimit (24, 108, x);
    return p;
}

NoteList render (const ChordList& chords, int keyRoot, bool minor, float velocity, int style, float width, float melodic, float random)
{
    NoteList out;
    for (size_t ci = 0; ci < chords.size(); ++ci)
    {
        const auto& c = chords[ci];
        auto tones = voicing (c, keyRoot, minor, width, width);
        if (tones.empty()) continue;
        const double s0 = c.start, end = c.start + c.length;
        NoteList seg;
        auto add = [&] (int p, double t, double len, float v)
        {
            len = std::min (len, end - t - 0.01);
            if (len > 0.04 && t >= s0 - 1e-6 && t < end - 1e-6)
                seg.push_back ({ juce::jlimit (24, 108, p), t, len, juce::jlimit (0.05f, 1.0f, v), 2 });
        };
        const float acc = velocity * 1.1f, soft = velocity * 0.85f;
        auto block = [&] (double t, double len, float v) { for (int p : tones) add (p, t, len, v); };
        std::vector<int> two (tones);
        for (int p : tones) two.push_back (p + 12);
        auto line = [&] (const std::vector<int>& idx, double step)
        {
            int k = 0;
            for (double t = s0; t < end - 1e-6; t += step, ++k)
            {
                const int i = idx[(size_t) k % idx.size()];
                const bool on = std::abs (std::fmod (t, 1.0)) < 1e-6;
                add (two[(size_t) juce::jlimit (0, (int) two.size() - 1, i)], t, step * 0.95, on ? acc : soft);
            }
        };
        const int n = (int) tones.size();
        switch (style)
        {
            case 1: for (double t = s0; t < end - 1e-6; t += 1.0) block (t, 0.9, std::abs (std::fmod (t, 2.0)) < 1e-6 ? acc : soft); break;
            case 2: for (double t = s0; t < end - 1e-6; t += 0.5) block (t, 0.42, std::abs (std::fmod (t, 1.0)) < 1e-6 ? acc : soft); break;
            case 3:
            {
                static const double hits[] = { 0.0, 0.75, 1.5, 2.0, 2.75, 3.5 };
                for (double bar = s0; bar < end - 1e-6; bar += 4.0)
                    for (double h : hits) if (bar + h < end - 1e-6) block (bar + h, 0.6, h == 0.0 || h == 2.0 ? acc : soft);
                break;
            }
            case 4: { std::vector<int> idx; for (int i = 0; i <= n; ++i) idx.push_back (i); line (idx, 0.5); break; }
            case 5: { std::vector<int> idx; for (int i = n; i >= 0; --i) idx.push_back (i); line (idx, 0.5); break; }
            case 6: { std::vector<int> idx; for (int i = 0; i <= n; ++i) idx.push_back (i); for (int i = n - 1; i > 0; --i) idx.push_back (i); line (idx, 0.5); break; }
            case 7: line ({ 0, 2, 1, n }, 0.25); break;
            case 8: line ({ 0, n - 1, 1, n - 1 }, 0.5); break;
            case 9:
            {
                std::vector<int> upper (tones.begin() + 1, tones.end());
                upper.push_back (tones[0] + 12);
                for (double t = s0; t < end - 1e-6; t += 1.0)
                {
                    const bool bass = std::abs (std::fmod (t - s0, 2.0)) < 1e-6;
                    if (bass) add (tones[0] - 12, t, 1.0, acc);
                    else for (int p : upper) add (p, t, 0.85, soft);
                }
                break;
            }
            default: block (s0, c.length - 0.02, velocity); break;
        }

        juce::Random r ((juce::int64) c.var * 7919 + (juce::int64) ci * 131 + c.degree * 17 + 3);

        // МЕЛОДИЧНОСТЬ: каждый удар аккорда распадается на мелодию из его же нот
        if (melodic > 0.02f && ! seg.empty())
        {
            const double step = melodic < 0.34f ? 1.0 : (melodic < 0.67f ? 0.5 : 0.25);
            std::sort (seg.begin(), seg.end(), [] (const MNote& x, const MNote& y) { return x.start < y.start || (x.start == y.start && x.pitch < y.pitch); });
            NoteList res;
            int ptr = r.nextInt (juce::jmax (1, n));
            int dir = r.nextBool() ? 1 : -1;
            size_t i = 0;
            while (i < seg.size())
            {
                // один «удар» — ноты с одинаковым началом
                size_t j = i;
                std::vector<int> hit;
                double len = 0.0;
                while (j < seg.size() && std::abs (seg[j].start - seg[i].start) < 1e-6) { hit.push_back (seg[j].pitch); len = std::max (len, seg[j].length); ++j; }
                std::sort (hit.begin(), hit.end());
                const double t0 = seg[i].start;
                const float v0 = seg[i].velocity;
                const int hn = (int) hit.size();
                if (len < step * 1.5 && hn <= 1) { for (size_t k = i; k < j; ++k) res.push_back (seg[k]); i = j; continue; }
                const int keep = juce::jlimit (1, hn, (int) std::lround (hn * (1.0f - melodic * 0.85f)));
                int sub = 0;
                for (double t = t0; t < t0 + std::max (len, step) - 1e-6 && t < end - 1e-6; t += step, ++sub)
                {
                    std::vector<int> pick;
                    if (sub == 0) pick.push_back (hit.front());        // на сильную долю — бас аккорда
                    ptr += dir * (r.nextFloat() < 0.75f ? 1 : 2);       // «мелодия» ходит по нотам аккорда
                    if (ptr >= hn) { ptr = hn - 1 - (ptr - hn); dir = -1; }
                    if (ptr < 0) { ptr = -ptr; dir = 1; }
                    ptr = juce::jlimit (0, hn - 1, ptr);
                    pick.push_back (hit[(size_t) ptr]);
                    while ((int) pick.size() < keep) pick.push_back (hit[(size_t) r.nextInt (hn)]);
                    std::sort (pick.begin(), pick.end());
                    pick.erase (std::unique (pick.begin(), pick.end()), pick.end());
                    const double nl = step * (0.92 - 0.35 * melodic);   // промежутки между ударами
                    for (int p : pick)
                        res.push_back ({ p, t, std::min (nl, end - t - 0.01), juce::jlimit (0.05f, 1.0f, sub == 0 ? v0 : v0 * (0.8f + 0.15f * r.nextFloat())), 2 });
                }
                i = j;
            }
            seg = res;
        }

        // МЕЛОДИЧНОСТЬ (вторая половина): в промежутках где-то убрать ноту, где-то добавить ноту того же аккорда
        if (melodic > 0.02f && ! seg.empty())
        {
            const float amt = melodic * 0.8f;
            std::sort (seg.begin(), seg.end(), [] (const MNote& x, const MNote& y) { return x.start < y.start; });
            NoteList res;
            const double first = seg.front().start;
            for (auto& x : seg)
            {
                const bool firstHit = std::abs (x.start - first) < 1e-6;
                if (! firstHit && r.nextFloat() < amt * 0.4f) continue;   // убрать
                res.push_back (x);
            }
            const double grid = melodic > 0.67f ? 0.25 : 0.5;
            for (double t = s0 + grid; t < end - grid * 0.5; t += grid)
            {
                bool busy = false;
                for (auto& x : res) busy = busy || (x.start <= t + 1e-6 && x.start + x.length > t + 0.02);
                if (busy || r.nextFloat() > amt * 0.55f) continue;
                int p = tones[(size_t) r.nextInt (n)];
                if (r.nextFloat() < 0.3f) p += 12;
                res.push_back ({ juce::jlimit (24, 108, p), t, std::min (grid * 0.85, end - t - 0.01), velocity * (0.7f + 0.2f * r.nextFloat()), 2 });
            }
            seg = res;
        }

        // РАНДОМ: ноты не убираются и не добавляются — случайно длиннее или короче (в пределах аккорда)
        if (random > 0.02f && ! seg.empty())
        {
            juce::Random rl ((juce::int64) c.var * 104729 + (juce::int64) ci * 977 + 11);
            for (auto& x : seg)
            {
                const double k = rl.nextBool() ? 1.0 + random * 1.2 * rl.nextDouble()      // длиннее
                                               : 1.0 - random * 0.65 * rl.nextDouble();    // короче
                x.length = juce::jlimit (0.06, std::max (0.06, end - x.start - 0.01), x.length * k);
            }
        }
        out.insert (out.end(), seg.begin(), seg.end());
    }
    return out;
}

Chord alternative (const ChordList& chords, int i, const NoteList& melody, const Analysis& a, juce::int64 seed)
{
    Chord c = chords[(size_t) i];
    juce::Random r (seed);
    const auto& prior = a.minor ? minPrior : majPrior;
    const int prev = i > 0 ? chords[(size_t) i - 1].degree : -1;
    const int next = i + 1 < (int) chords.size() ? chords[(size_t) i + 1].degree : -1;
    const double t0 = c.start, t1 = c.start + c.length;
    double score[7], best = -1e9;
    for (int d = 0; d < 7; ++d)
    {
        Chord t { d, c.type, t0, c.length };
        std::vector<int> pcs;
        for (int p : pitches (t, a.keyRoot, a.minor)) pcs.push_back (p % 12);
        double fit = 0, total = 0;
        for (auto& n : melody)
        {
            const double ov = std::min (t1, n.start + n.length) - std::max (t0, n.start);
            if (ov <= 0) continue;
            fit += std::find (pcs.begin(), pcs.end(), n.pitch % 12) != pcs.end() ? ov : -0.5 * ov;
            total += ov;
        }
        double sc = total > 0 ? fit / total : 0.3;
        sc += 0.5 * (prev < 0 ? 0.5 : prior[prev][d]) + 0.3 * (next < 0 ? 0.5 : prior[d][next]);
        if (d == (a.minor ? 1 : 6)) sc -= 0.4;
        if (d == c.degree) sc = -1e9;                 // нужен другой аккорд
        score[d] = sc;
        best = std::max (best, sc);
    }
    double pr[7], sum = 0;
    for (int d = 0; d < 7; ++d) { pr[d] = d == c.degree ? 0.0 : std::exp ((score[d] - best) / 0.35); sum += pr[d]; }
    double x = r.nextDouble() * sum;
    for (int d = 0; d < 7; ++d) { x -= pr[d]; if (x <= 0 && pr[d] > 0) { c.degree = d; break; } }
    c.var = r.nextInt (100000);
    return c;
}
}
