#include "Moods.h"
#include "LineGen.h"
#include "Generator.h"
#include <algorithm>
#include <cmath>

namespace
{
struct Prog { std::vector<int> deg; const char* nick; };

// ступени: мажор 0 I,1 ii,2 iii,3 IV,4 V,5 vi,6 vii° · минор 0 i,1 ii°,2 III,3 iv,4 v,5 VI,6 VII
const std::vector<Prog> majorIdeas {
    { { 0, 4, 5, 3 }, "поп-хит: тысячи песен на этих четырёх аккордах" },
    { { 5, 3, 0, 4 }, "грустный поп: тот же круг, но от vi" },
    { { 0, 5, 3, 4 }, "баллада 50-х (doo-wop)" },
    { { 3, 4, 2, 5 }, "Royal Road: J-pop, аниме, яркая тоска" },
    { { 1, 4, 0, 0 }, "джазовый каданс ii–V–I" },
    { { 0, 3, 0, 4 }, "рок и кантри: простой и честный" },
    { { 3, 0, 4, 5 }, "прогрессив-хаус и EDM-дропы" },
    { { 0, 2, 3, 4 }, "ступени вверх: подъём к припеву" },
    { { 5, 4, 3, 4 }, "эпичный: качели vi–V–IV" },
    { { 0, 4, 3, 4 }, "рок-гимн I–V–IV" },
};
const std::vector<Prog> minorIdeas {
    { { 0, 5, 2, 6 }, "эпичный поп в миноре" },
    { { 0, 6, 5, 6 }, "андалузские качели, рок" },
    { { 5, 6, 0, 0 }, "трэп и эпик: VI–VII–i" },
    { { 0, 3, 6, 2 }, "минорный круг: тёплый и плавный" },
    { { 0, 5, 3, 4 }, "dark pop" },
    { { 0, 3, 4, 0 }, "классика: тоника–субдоминанта–доминанта" },
    { { 2, 6, 0, 5 }, "светлый минор (как мажорный хит)" },
    { { 0, 6, 3, 5 }, "deep house, лоу-фай" },
    { { 3, 0, 6, 5 }, "кинематографичный" },
    { { 0, 2, 6, 5 }, "гимн в миноре" },
};

struct Mood
{
    const char* name; const char* hint; juce::uint32 col;
    std::vector<std::vector<int>> maj, min;
    int chordType;      // 0 трезвучия, 1 септаккорды, 2 sus2, 4 add9
    int centre;         // где звучит мелодия (MIDI)
    int density;        // -1 реже, 0 как есть, +1 чаще
    double artic;       // <1 отрывисто, 1 как есть, >1 связно (легато)
    float vel;          // громкость нот
    int ending;         // 0 как есть, 1 вверх на терцию, -1 вниз на тонику
};

const std::vector<Mood>& moods()
{
    static const std::vector<Mood> m {
        { "Весёлое", "светлые аккорды, высоко, отрывисто", 0xffffc23d,
          { { 0, 4, 5, 3 }, { 0, 3, 4, 3 }, { 0, 4, 3, 4 } }, { { 2, 6, 0, 5 }, { 2, 5, 6, 2 }, { 5, 6, 2, 2 } },
          0, 74, 0, 0.6, 0.85f, 1 },
        { "Грустное", "минорные ступени, ниже, протяжно", 0xff6b8cff,
          { { 5, 3, 0, 4 }, { 5, 2, 3, 0 }, { 1, 5, 3, 4 } }, { { 0, 5, 2, 6 }, { 0, 3, 0, 4 }, { 0, 5, 3, 4 } },
          0, 63, -1, 1.2, 0.6f, -1 },
        { "Энергичное", "плотный ритм, акценты, коротко", 0xffff4f4f,
          { { 0, 4, 5, 3 }, { 5, 3, 0, 4 }, { 3, 4, 5, 5 } }, { { 0, 6, 5, 6 }, { 0, 5, 6, 0 }, { 5, 6, 0, 0 } },
          0, 72, 1, 0.5, 0.95f, 0 },
        { "Спокойное", "мало нот, мягко, воздушные аккорды", 0xff3ddc97,
          { { 0, 3, 0, 3 }, { 0, 2, 3, 0 }, { 3, 0, 3, 4 } }, { { 0, 3, 0, 3 }, { 5, 2, 0, 6 }, { 0, 6, 3, 0 } },
          2, 67, -1, 1.2, 0.55f, 0 },
        { "Мечтательное", "септаккорды, высоко, плывёт", 0xffa77bff,
          { { 3, 4, 2, 5 }, { 0, 2, 5, 3 }, { 3, 0, 3, 4 } }, { { 5, 6, 0, 0 }, { 0, 5, 2, 6 }, { 0, 6, 3, 5 } },
          1, 79, -1, 1.2, 0.6f, 1 },
        { "Тёмное", "минор, низко, тяжело", 0xff9a6bff,
          { { 5, 2, 3, 5 }, { 5, 4, 3, 4 }, { 5, 3, 4, 2 } }, { { 0, 5, 3, 4 }, { 0, 3, 4, 0 }, { 0, 5, 0, 4 } },
          0, 57, 0, 0.85, 0.75f, -1 },
        { "Эпичное", "гимн: широко, громко, длинные ноты", 0xffff7a45,
          { { 5, 3, 0, 4 }, { 3, 4, 5, 5 }, { 0, 4, 5, 3 } }, { { 5, 6, 0, 0 }, { 0, 5, 2, 6 }, { 0, 2, 6, 5 } },
          0, 69, 0, 1.2, 0.95f, 0 },
        { "Романтичное", "тёплые септаккорды, плавно", 0xffff4f9a,
          { { 0, 5, 3, 4 }, { 0, 2, 5, 3 }, { 3, 2, 1, 0 } }, { { 0, 3, 6, 2 }, { 5, 3, 0, 4 }, { 0, 6, 5, 3 } },
          4, 70, 0, 1.2, 0.65f, 0 },
    };
    return m;
}

bool inScale (int p, const Analysis& a)
{
    const int pc = ((p - a.keyRoot) % 12 + 12) % 12;
    return std::find (a.scale.begin(), a.scale.end(), pc) != a.scale.end();
}

int scaleStep (int p, int dir, const Analysis& a)
{
    p += dir;
    for (int k = 0; k < 12 && ! inScale (p, a); ++k) p += dir;
    return p;
}

void sortNotes (NoteList& n) { std::sort (n.begin(), n.end(), [] (const MNote& x, const MNote& y) { return x.start < y.start; }); }

juce::String chordNames (const ChordList& c, const Analysis& a, int maxN = 4)
{
    juce::StringArray s;
    for (size_t i = 0; i < c.size() && (int) i < maxN; ++i) s.add (Chords::name (c[i], a.keyRoot, a.minor));
    return s.joinIntoString ("–");
}

juce::String romans (const std::vector<int>& deg, const Analysis& a)
{
    juce::StringArray s;
    for (int d : deg) s.add (Chords::roman ({ d, 0, 0.0, 1.0 }, a.keyRoot, a.minor));
    return s.joinIntoString ("–");
}

// характер настроения поверх нот
NoteList shape (NoteList n, const Mood& m, const Analysis& a, juce::Random& r)
{
    if (n.empty()) return n;
    sortNotes (n);
    // регистр — целыми октавами, чтобы не сломать гармонию
    double mean = 0; for (auto& x : n) mean += x.pitch; mean /= (double) n.size();
    const int oct = (int) std::lround ((m.centre - mean) / 12.0) * 12;
    for (auto& x : n) x.pitch = juce::jlimit (36, 96, x.pitch + oct);

    if (m.density < 0 && n.size() > 3)
    {
        // реже: слабые короткие ноты сливаем с предыдущей
        NoteList out { n.front() };
        for (size_t i = 1; i < n.size(); ++i)
        {
            const auto& x = n[i];
            const bool onBeat = std::abs (x.start - std::round (x.start)) < 0.01;
            if (onBeat || x.length >= 0.75) out.push_back (x);
            else out.back().length = juce::jmax (out.back().length, x.start + x.length - out.back().start);
        }
        if (out.size() >= 2) n = out;
    }
    else if (m.density > 0)
    {
        // чаще: длинные ноты дробим (повтор или соседняя ступень)
        NoteList out;
        for (auto x : n)
        {
            if (x.length >= 0.95 && x.start + x.length <= a.lengthBeats + 1e-6)
            {
                const double half = std::floor (x.length * 2.0) / 4.0; // кратно 1/4
                auto y = x;
                x.length = half;
                y.start = x.start + half;
                y.length = juce::jmax (0.25, y.length - half);
                if (r.nextFloat() < 0.5f) y.pitch = scaleStep (y.pitch, r.nextBool() ? 1 : -1, a);
                out.push_back (x); out.push_back (y);
            }
            else out.push_back (x);
        }
        n = out;
    }
    sortNotes (n);

    // артикуляция
    for (size_t i = 0; i < n.size(); ++i)
    {
        const double next = i + 1 < n.size() ? n[i + 1].start : a.lengthBeats;
        if (m.artic > 1.0) n[i].length = juce::jmax (n[i].length, next - n[i].start - 0.02);
        else if (m.artic < 1.0) n[i].length = juce::jmax (0.12, juce::jmin (n[i].length, next - n[i].start) * m.artic);
        n[i].length = juce::jmin (n[i].length, juce::jmax (0.1, a.lengthBeats - n[i].start));
    }
    // динамика: сильные доли громче
    for (auto& x : n)
    {
        const bool strong = std::abs (x.start - std::round (x.start)) < 0.01;
        x.velocity = juce::jlimit (0.2f, 1.0f, m.vel + (strong ? 0.07f : -0.05f));
    }
    // окончание
    auto& last = n.back();
    if (m.ending == -1)
    {
        int t = a.keyRoot; while (t + 12 <= last.pitch + 2) t += 12;
        last.pitch = t;
    }
    else if (m.ending == 1 && a.scale.size() > 2)
    {
        const int third = (a.keyRoot + a.scale[2]) % 12;
        int t = third; while (t < last.pitch - 2) t += 12;
        last.pitch = juce::jlimit (36, 96, t);
    }
    return n;
}

int typeFor (int base, int genre, juce::Random& r)
{
    if (base != 0) return base;
    const int fam = Generator::genreFamily (genre);
    if (fam == 3 && r.nextFloat() < 0.7f) return 1;  // хаус — септаккорды
    if (fam == 1 && r.nextFloat() < 0.3f) return 4;  // EDM — add9
    return 0;
}
}

namespace Moods
{
juce::String letter (int m) { return juce::String::charToString ((juce::juce_wchar) ('A' + m)); }
juce::String name (int m) { return m >= 0 && m < count ? RU (moods()[(size_t) m].name) : RU ("Варианты"); }
juce::String hint (int m) { return m >= 0 && m < count ? RU (moods()[(size_t) m].hint) : juce::String(); }
juce::uint32 colour (int m) { return m >= 0 && m < count ? moods()[(size_t) m].col : 0xff3fa9ff; }

ChordList layout (const std::vector<int>& deg, const std::vector<int>& types, const Analysis& a)
{
    ChordList out;
    if (deg.empty() || ! a.valid) return out;
    const int bars = std::max (1, a.bars);
    // 4+ такта — аккорд на такт; 1–2 такта — четыре аккорда на фразу
    const int slots = bars >= 3 ? bars : 4;
    const double len = bars >= 3 ? a.beatsPerBar : a.lengthBeats / 4.0;
    for (int s = 0; s < slots; ++s)
    {
        Chord c;
        c.degree = deg[(size_t) s % deg.size()];
        c.type = types.empty() ? 0 : types[(size_t) s % types.size()];
        if (c.degree == (a.minor ? 1 : 6)) c.type = 0;   // уменьшённый — без надстроек
        c.start = s * len;
        c.length = len;
        out.push_back (c);
    }
    out.back().length = a.lengthBeats - out.back().start;
    return out;
}

double fit (const ChordList& chords, const NoteList& melody, const Analysis& a)
{
    double f = 0, total = 0;
    for (auto& c : chords)
    {
        std::vector<int> pcs;
        for (int p : Chords::pitches (c, a.keyRoot, a.minor)) pcs.push_back (p % 12);
        const double t0 = c.start, t1 = c.start + c.length;
        for (auto& n : melody)
        {
            const double ov = std::min (t1, n.start + n.length) - std::max (t0, n.start);
            if (ov <= 0) continue;
            const bool strong = std::abs (n.start - std::round (n.start)) < 0.01;
            const double w = ov * (strong ? 1.5 : 1.0);
            f += std::find (pcs.begin(), pcs.end(), n.pitch % 12) != pcs.end() ? w : -0.5 * w;
            total += w;
        }
    }
    return total > 0 ? f / total : 0.3;
}

std::vector<Variant> chordIdeas (const NoteList& base, const Analysis& a, int genre, juce::int64 seed, int n)
{
    std::vector<Variant> out;
    if (! a.valid) return out;
    juce::Random r (seed ^ 0xc40d5);
    const auto& ideas = a.minor ? minorIdeas : majorIdeas;
    struct Cand { size_t i; ChordList ch; double sc; };
    std::vector<Cand> cands;
    for (size_t i = 0; i < ideas.size(); ++i)
    {
        std::vector<int> types;
        for (int k = 0; k < 4; ++k) types.push_back (typeFor (0, genre, r));
        if (i == 4 && ! a.minor) types = { 1, 1, 1, 1 };   // ii–V–I — септаккорды
        auto ch = layout (ideas[i].deg, types, a);
        const double f = base.empty() ? 0.5 : fit (ch, base, a);
        cands.push_back ({ i, ch, f + r.nextDouble() * 0.35 });
    }
    std::sort (cands.begin(), cands.end(), [] (const Cand& x, const Cand& y) { return x.sc > y.sc; });
    for (int k = 0; k < n && k < (int) cands.size(); ++k)
    {
        const auto& c = cands[(size_t) k];
        Variant v;
        v.kind = RU ("Аккорды");
        v.title = chordNames (c.ch, a);
        v.description = romans (ideas[c.i].deg, a) + " — " + RU (ideas[c.i].nick)
                      + RU (". Аккорды встают на дорожку аккордов, мелодия остаётся твоей. Длины можно поправить прямо на piano roll.");
        v.source = RU ("Популярные прогрессии, подобранные под ноты мелодии");
        v.notes = base;
        v.lengthBeats = a.lengthBeats;
        v.chords = c.ch;
        const double f = base.empty() ? 0.6 : fit (c.ch, base, a);
        v.score = juce::jlimit (0.1, 1.0, 0.35 + f * 0.65);
        v.why = base.empty() ? RU ("+ мелодии нет, оценка по популярности")
                             : (f > 0.5 ? RU ("+ ноты мелодии хорошо ложатся на аккорды") : f > 0.2 ? RU ("+ ложится неплохо, есть напряжение")
                                                                                     : RU ("- много нот мимо аккордов — интересно, но рискованно"));
        v.tip = Generator::randomTip (genre, r);
        out.push_back (std::move (v));
    }
    return out;
}

std::vector<Variant> make (int mood, const NoteList& original, const Analysis& a, int genre, juce::int64 seed, int n)
{
    std::vector<Variant> out;
    if (mood < 0 || mood >= count || ! a.valid) return out;
    const auto& m = moods()[(size_t) mood];
    const auto& progs = a.minor ? m.min : m.maj;
    juce::Random r (seed * 131 + mood * 977 + 5);
    auto chordsOf = [&] (size_t p)
    {
        std::vector<int> types;
        for (int k = 0; k < 4; ++k) types.push_back (typeFor (m.chordType, genre, r));
        return layout (progs[p % progs.size()], types, a);
    };
    auto finish = [&] (Variant& v, const ChordList& ch, const juce::String& title)
    {
        v.kind = RU (m.name);
        v.title = title;
        v.chords = ch;
        v.mood = mood;
        v.lengthBeats = a.lengthBeats;
        v.description = RU ("Настроение «") + RU (m.name) + RU ("»: ") + RU (m.hint) + RU (". Аккорды: ") + chordNames (ch, a, 8)
                      + RU (". Нажми — встанут и мелодия, и аккорды.");
        v.score = Generator::judgeNotes (v.notes, original, a, genre, v.why);
        v.tip = Generator::randomTip (genre, r);
    };

    // 1) твоя мелодия в этом настроении — с аккордами, которые к ней лучше подходят
    if (! original.empty())
    {
        ChordList best; double bf = -1e9;
        for (size_t p = 0; p < progs.size(); ++p)
        {
            auto ch = chordsOf (p);
            const double f = fit (ch, original, a);
            if (f > bf) { bf = f; best = ch; }
        }
        Variant v;
        v.notes = shape (original, m, a, r);
        v.source = RU ("Твоя мелодия: регистр, ритм, артикуляция и аккорды под настроение");
        finish (v, best, RU ("Твоя мелодия · ") + chordNames (best, a));
        v.score = juce::jmax (v.score, 0.6);   // своя мелодия — всегда вверху
        out.push_back (std::move (v));
    }
    // 2) новые мелодии на аккордах настроения
    std::vector<Variant> gen;
    for (size_t p = 0; p < progs.size(); ++p)
    {
        const auto ch = chordsOf (p);
        auto lines = LineGen::melodies (ch, a, genre, seed + (juce::int64) (p * 7 + (size_t) mood * 101), 2);
        for (auto& l : lines)
        {
            Variant v;
            v.notes = shape (l.notes, m, a, r);
            v.source = RU ("Генератор мелодий + характер настроения");
            finish (v, ch, chordNames (ch, a));
            gen.push_back (std::move (v));
        }
    }
    std::sort (gen.begin(), gen.end(), [] (const Variant& x, const Variant& y) { return x.score > y.score; });
    for (auto& v : gen)
    {
        if ((int) out.size() >= n) break;
        out.push_back (std::move (v));
    }
    for (size_t i = 0; i < out.size(); ++i)
        if (! out[i].title.startsWith (RU ("Твоя"))) out[i].title = juce::String ((int) i + 1) + " · " + out[i].title;
    return out;
}
}
