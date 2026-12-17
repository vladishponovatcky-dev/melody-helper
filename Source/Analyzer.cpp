#include <set>
#include "Analyzer.h"
#include <algorithm>
#include <cmath>
#include <map>

juce::String noteName (int pitch)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((pitch % 12) + 12) % 12]) + juce::String (pitch / 12 - 1);
}

namespace Analyzer
{
NoteList normalise (const NoteList& raw, double beatsPerBar)
{
    if (raw.empty()) return {};

    std::map<std::pair<int, long>, MNote> uniq;
    for (auto n : raw)
    {
        if (n.length <= 0.01) n.length = 0.25;
        auto key = std::make_pair (n.pitch, (long) std::lround (n.start * 48.0));
        uniq[key] = n;
    }

    NoteList out;
    for (auto& kv : uniq) out.push_back (kv.second);
    std::sort (out.begin(), out.end(), [] (const MNote& a, const MNote& b) { return a.start < b.start; });

    const double offset = std::floor (out.front().start / beatsPerBar) * beatsPerBar;
    for (auto& n : out) n.start -= offset;

    // не больше 16 тактов
    const double maxLen = 32.0 * beatsPerBar;
    out.erase (std::remove_if (out.begin(), out.end(), [maxLen] (const MNote& n) { return n.start >= maxLen; }), out.end());
    for (auto& n : out) n.length = std::min (n.length, maxLen - n.start);
    return out;
}

static double corr (const double* a, const double* b)
{
    double ma = 0, mb = 0;
    for (int i = 0; i < 12; ++i) { ma += a[i]; mb += b[i]; }
    ma /= 12; mb /= 12;
    double num = 0, da = 0, db = 0;
    for (int i = 0; i < 12; ++i)
    {
        num += (a[i] - ma) * (b[i] - mb);
        da += (a[i] - ma) * (a[i] - ma);
        db += (b[i] - mb) * (b[i] - mb);
    }
    return (da > 0 && db > 0) ? num / std::sqrt (da * db) : 0.0;
}

KeyGuess detectKey (const NoteList& notes)
{
    KeyGuess g;
    if (notes.empty()) return g;
    // Крумханзль–Шмуклер: гистограмма классов высот с весом длительности
    static const double majorP[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double minorP[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    double hist[12] = {};
    for (auto& n : notes) hist[n.pitch % 12] += std::max (0.1, n.length);
    std::set<int> pcs;
    for (auto& n : notes) pcs.insert (n.pitch % 12);
    // первая и последняя по времени нота (ноты могут прийти не по порядку)
    const MNote* first = &notes.front();
    const MNote* last = &notes.front();
    for (auto& n : notes) { if (n.start < first->start) first = &n; if (n.start >= last->start) last = &n; }

    double best = -1e9, second = -1e9;
    for (int root = 0; root < 12; ++root)
    {
        double rot[12];
        for (int i = 0; i < 12; ++i) rot[i] = hist[(i + root) % 12];
        // штраф за ноты вне лада (для коротких мелодий профиль ненадёжен)
        static const int majS[7] = { 0, 2, 4, 5, 7, 9, 11 }, minS[7] = { 0, 2, 3, 5, 7, 8, 10 };
        double total = 0, outMaj = 0, outMin = 0;
        for (int i = 0; i < 12; ++i)
        {
            total += rot[i];
            if (std::find (majS, majS + 7, i) == majS + 7) outMaj += rot[i];
            if (std::find (minS, minS + 7, i) == minS + 7) outMin += rot[i];
        }
        total = std::max (total, 1e-9);
        // тоника в конце/начале — небольшой бонус
        const double tonicBonus = 0.05 * ((last->pitch % 12) == root) + 0.03 * ((first->pitch % 12) == root);
        const double c[2] = { corr (rot, majorP) - 1.5 * outMaj / total + tonicBonus,
                              corr (rot, minorP) - 1.5 * outMin / total + tonicBonus };
        for (int m = 0; m < 2; ++m)
        {
            if (c[m] > best) { second = best; best = c[m]; g.root = root; g.minor = m == 1; }
            else if (c[m] > second) second = c[m];
        }
    }
    // уверенность: отрыв лучшей тональности от второй и сколько разных нот звучало
    const double margin = best - second;
    const double variety = juce::jlimit (0.0, 1.0, ((double) pcs.size() - 2.0) / 4.0);
    g.confidence = (float) juce::jlimit (0.0, 1.0, (0.35 + margin * 4.0) * (0.4 + 0.6 * variety));
    g.valid = true;
    return g;
}

Analysis analyse (const NoteList& notes, double beatsPerBar, int forcedBars)
{
    Analysis a;
    a.beatsPerBar = beatsPerBar;
    if (notes.empty()) return a;

    {
        const auto k = detectKey (notes);
        a.keyRoot = k.root; a.minor = k.minor;
    }
    setKey (a, a.keyRoot, a.minor);

    double end = 0, lenSum = 0;
    int offBeat = 0;
    a.lowest = 127; a.highest = 0;
    for (auto& n : notes)
    {
        a.lowest = std::min (a.lowest, n.pitch);
        a.highest = std::max (a.highest, n.pitch);
        end = std::max (end, n.start + n.length);
        lenSum += n.length;
        const double frac = n.start - std::floor (n.start);
        if (frac > 0.05 && std::abs (frac - 0.5) > 0.05 && frac < 0.95) ++offBeat; // 16-е вне восьмых
    }
    int weak = 0;
    for (auto& n : notes)
    {
        const double frac = n.start - std::floor (n.start);
        if (frac > 0.05 && frac < 0.95) ++weak;
    }

    a.bars = forcedBars > 0 ? forcedBars : std::max (1, (int) std::ceil (end / beatsPerBar - 0.02));
    a.lengthBeats = a.bars * beatsPerBar;
    a.density = notes.size() / a.lengthBeats;
    a.avgLength = lenSum / notes.size();
    a.syncopation = (double) (weak + offBeat) / (2.0 * notes.size());
    a.valid = true;

    a.summary = RU (" · тактов: ") + juce::String (a.bars)
              + RU (" · нот: ") + juce::String ((int) notes.size())
              + RU (" · диапазон ") + noteName (a.lowest) + "–" + noteName (a.highest);
    return a;
}

void setKey (Analysis& a, int root, bool minor)
{
    a.keyRoot = ((root % 12) + 12) % 12;
    a.minor = minor;
    a.scale = minor ? std::vector<int> { 0, 2, 3, 5, 7, 8, 10 } : std::vector<int> { 0, 2, 4, 5, 7, 9, 11 };
}

NoteList transposeToKey (const NoteList& notes, int srcRoot, bool srcMinor, int dstRoot, bool dstMinor)
{
    static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, mnr[7] = { 0, 2, 3, 5, 7, 8, 10 };
    const int* ss = srcMinor ? mnr : maj;
    const int* ds = dstMinor ? mnr : maj;
    int shift = ((dstRoot - srcRoot) % 12 + 12) % 12;
    if (shift > 6) shift -= 12; // ближайшее направление
    NoteList out = notes;
    for (auto& n : out)
    {
        const int rel = n.pitch - srcRoot;
        const int oct = (rel >= 0) ? rel / 12 : -((-rel + 11) / 12);
        const int pc = rel - oct * 12;
        // ближайшая ступень снизу + хроматический остаток
        int idx = 0;
        for (int i = 0; i < 7; ++i) if (ss[i] <= pc) idx = i;
        const int chrom = pc - ss[idx];
        n.pitch = juce::jlimit (0, 127, srcRoot + shift + oct * 12 + ds[idx] + chrom);
    }
    return out;
}

int medianPitch (const NoteList& notes)
{
    if (notes.empty()) return 66;
    std::vector<int> p;
    for (auto& n : notes) p.push_back (n.pitch);
    std::sort (p.begin(), p.end());
    return p[p.size() / 2];
}

void foldOctaves (NoteList& notes, int octaves, int center)
{
    if (octaves <= 0) return;
    const int lo = center - 6 * octaves, hi = center + 6 * octaves;
    for (auto& n : notes)
    {
        while (n.pitch > hi) n.pitch -= 12;
        while (n.pitch < lo) n.pitch += 12;
    }
}

void fitLength (NoteList& notes, double L, double barLen, bool tile)
{
    if (notes.empty()) return;
    double end = 0;
    for (auto& n : notes) end = std::max (end, n.start + n.length);
    if (tile && end <= L * 0.5 + 0.01)
    {
        const double period = std::max (barLen, std::ceil (end / barLen - 0.02) * barLen);
        const NoteList base = notes;
        for (double off = period; off < L - 0.001; off += period)
            for (auto n : base) { n.start += off; notes.push_back (n); }
    }
    notes.erase (std::remove_if (notes.begin(), notes.end(), [L] (const MNote& n) { return n.start >= L - 0.001; }), notes.end());
    for (auto& n : notes) n.length = std::min (n.length, L - n.start);
}

juce::String keyName (const Analysis& a)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[a.keyRoot]) + (a.minor ? RU (" минор") : RU (" мажор"));
}
}
