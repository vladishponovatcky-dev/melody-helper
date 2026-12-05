#include "Generator.h"
#include "Analyzer.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>

namespace
{
// ---------- База жанров (офлайн-паттерны) ----------
// Ритм: 16 шестнадцатых на такт. 'x' = начало ноты, '-' = тянуть, '.' = пауза
// Арпеджио: цифра = ступень от корня аккорда (0 корень, 2 терция, 4 квинта, 7 октава), '.' = пауза
struct Genre
{
    const char* name;
    int bpmMin, bpmTypical, bpmMax;
    std::vector<const char*> rhythms;
    std::vector<const char*> arps;
    std::vector<const char*> tips;
    double pushAmount; // насколько сдвигать синкопы (в долях)
};

const std::vector<Genre>& genres()
{
    static const std::vector<Genre> g {
        { "Поп", 95, 110, 125,
          { "x-..x-..x-x-x---", "x-x-..x-x---x-..", "..x-x-x-x---x-x-", "x--x--x-x-x-x---", "x---x-x-..x-x---" },
          { "0.4.7.4.2.4.7.4.", "0...2...4...2...", "0.2.4.2.0.2.4.7." },
          { "Поп-хуки обычно строятся по схеме «вопрос — ответ»: фраза повторяется, а конец меняется.",
            "Кульминацию часто ставят в последней фразе припева — самая высокая нота ближе к концу.",
            "Хорошо работает повтор короткого мотива 2–3 раза подряд, слушатель запоминает быстрее.",
            "Оставляй паузы между фразами — вокалу/лиду нужно «дыхание»." },
          0.25 },
        { "EDM", 124, 128, 130,
          { "x-.x-.x-x-.x-.x-", "x.x.x.x.x-x-x---", "x--x--x---x-x-x-", "..x-..x-..x-x-x-", "x-.x-.x-.x-.x-x-" },
          { "0247024702470247", "0.4.7.4.0.4.7.4.", "7.4.2.0.7.4.2.0." },
          { "Лид-хук в EDM обычно из 3–5 нот, повторяется весь дроп, меняется только конец.",
            "Ритм «3+3+2» (x--x--x-) — один из самых частых в дропах.",
            "Перед дропом мелодию часто упрощают до одной-двух нот, а в дропе раскрывают.",
            "Прыжок на октаву вверх во второй половине фразы добавляет энергии." },
          0.25 },
        { "Drum and Bass", 170, 174, 176,
          { "x-------x--x----", "x---..x-x---..x-", "x-x---x---x-x---", "x-----x-x-------", "x---x-----x-x---" },
          { "0...4...7...4...", "0.......4...2...", "0...2...4.......", "7...4...2...0..." },
          { "Мелодии в DnB часто «полутемпом»: длинные ноты поверх быстрого бита.",
            "Лучше меньше нот и больше пространства — бит и бас и так плотные.",
            "Минорные лады и мотивы из 2–4 нот — классика жанра (liquid и neuro).",
            "Попробуй тянуть одну ноту целый такт, меняя только последнюю." },
          0.5 },
        { "Deep House", 118, 122, 125,
          { "..x-..x-..x-....", "x--x--x-........", "..x..x..x--x....", "x-..x-....x-x-..", "...x..x...x....." },
          { "..0..2..4..2....", "0..4..7.........", "..2...4...0....." },
          { "Deep House держится на повторе: 1–2-тактовый мотив крутится весь трек.",
            "Мало нот, много офбитов. Ноты чаще ставят между долями.",
            "Минорные септаккорды и мягкие мотивы из 3 нот звучат «по-дипхаусному».",
            "Меняй не ноты, а длительности и паузы — это даёт движение без суеты." },
          0.5 },
        { "Tropical House", 100, 108, 115,
          { "..x...x...x.x...", "x..x..x.x..x..x.", "..x.x...x.x.x.x.", "x.x.x...x.x.x...", "x..x..x...x.x..." },
          { "0.2.4.2.7.4.2.4.", "0..4..7.4..2....", "..0.2.4...4.2..." },
          { "Короткие «плаки» (маримба, стил-пэн, флейта): ноты короткие, отрывистые.",
            "Пентатоника звучит солнечно и почти всегда «попадает».",
            "Ритм «3+3+2» и офбиты — основа тропикал-хуков.",
            "Хорошо работает перекличка: фраза лида, затем ответ вокального чопа." },
          0.25 },
        { "Рок", 110, 125, 140,
          { "x-x-x-x-x-x-x-x-", "x---x-x-x---x-x-", "x-.xx-.xx-x-x---", "x-------x-x-x---", "x-x-x---x-x-x---" },
          { "0.4.7.0.4.7.0.4.", "0...4...7...4...", "0.0.4.4.7.7.4.4." },
          { "Риффы чаще на минорной пентатонике, акцент на сильную долю.",
            "Повтор риффа 3 раза + изменённый 4-й — классическая схема.",
            "Добавь «блюзовую» ноту (пониженная 5-я) как проходящую.",
            "Унисон или октава с басом делает рифф мощнее." },
          0.5 },
    };
    return g;
}

const Genre& genreAt (int i)
{
    auto& g = genres();
    return g[(size_t) juce::jlimit (0, (int) g.size() - 1, i)];
}

// ---------- Работа с ладом ----------
struct Scale
{
    int root;
    std::vector<int> steps;

    static int floorDiv (int a, int b) { return (a >= 0) ? a / b : -((-a + b - 1) / b); }

    int snap (int pitch) const
    {
        for (int d = 0; d < 12; ++d)
        {
            if (inScale (pitch - d)) return pitch - d;
            if (inScale (pitch + d)) return pitch + d;
        }
        return pitch;
    }
    bool inScale (int pitch) const
    {
        const int pc = ((pitch - root) % 12 + 12) % 12;
        return std::find (steps.begin(), steps.end(), pc) != steps.end();
    }
    int degree (int pitch) const
    {
        const int p = snap (pitch);
        const int rel = p - root;
        const int oct = floorDiv (rel, 12);
        const int pc = rel - oct * 12;
        const int n = (int) steps.size();
        int idx = 0;
        for (int i = 0; i < n; ++i) if (steps[(size_t) i] == pc) idx = i;
        return oct * n + idx;
    }
    int pitch (int deg) const
    {
        const int n = (int) steps.size();
        const int oct = floorDiv (deg, n);
        const int idx = deg - oct * n;
        return root + oct * 12 + steps[(size_t) idx];
    }
    int shift (int p, int degrees) const { return pitch (degree (p) + degrees); }
    // ближайшая тоника к ноте
    int nearestTonic (int p) const
    {
        int best = p, bestDist = 100;
        for (int o = -1; o <= 10; ++o)
        {
            const int t = root + o * 12;
            if (std::abs (t - p) < bestDist) { bestDist = std::abs (t - p); best = t; }
        }
        return best;
    }
};

struct Ctx
{
    const NoteList& src;
    const Analysis& a;
    const Genre& g;
    juce::Random& r;
    Scale sc;
    double L;   // длина фразы
    double bpb; // длина такта в четвертях
};

void tidy (NoteList& notes, double L)
{
    for (auto& n : notes)
    {
        n.pitch = juce::jlimit (24, 108, n.pitch);
        n.length = std::max (0.06, n.length);
    }
    notes.erase (std::remove_if (notes.begin(), notes.end(),
                                 [L] (const MNote& n) { return n.start < -0.001 || n.start >= L - 0.001; }),
                 notes.end());
    std::sort (notes.begin(), notes.end(), [] (const MNote& x, const MNote& y)
               { return x.start < y.start || (std::abs (x.start - y.start) < 1e-9 && x.pitch < y.pitch); });
    // одинаковые высоты не должны перекрываться
    for (size_t i = 0; i < notes.size(); ++i)
    {
        for (size_t j = i + 1; j < notes.size(); ++j)
        {
            if (notes[j].pitch != notes[i].pitch) continue;
            if (notes[j].start < notes[i].start + notes[i].length)
                notes[i].length = std::max (0.06, notes[j].start - notes[i].start);
            break;
        }
        notes[i].length = std::min (notes[i].length, L - notes[i].start);
    }
    // удаляем точные дубликаты
    notes.erase (std::unique (notes.begin(), notes.end(), [] (const MNote& x, const MNote& y)
                              { return x.pitch == y.pitch && std::abs (x.start - y.start) < 0.01; }),
                 notes.end());
}

juce::String pick (juce::Random& r, const std::vector<const char*>& v)
{
    return RU (v[(size_t) r.nextInt ((int) v.size())]);
}

Variant make (const char* title, const char* kind, const char* desc, NoteList notes, double L)
{
    Variant v;
    v.title = RU (title);
    v.kind = RU (kind);
    v.description = RU (desc);
    tidy (notes, L);
    v.notes = std::move (notes);
    v.lengthBeats = L;
    return v;
}

// ---------- Варианты ----------

// Убрать: оставить по одной главной ноте на долю
std::optional<Variant> simplify (Ctx& c)
{
    if ((double) c.src.size() < c.L * 0.8) return {};
    NoteList out;
    for (int beat = 0; beat < (int) c.L; ++beat)
    {
        const MNote* best = nullptr;
        for (auto& n : c.src)
            if (n.start >= beat - 0.001 && n.start < beat + 0.999)
                if (best == nullptr || n.length > best->length || (std::abs (n.start - beat) < 0.01 && std::abs (best->start - beat) >= 0.01))
                    best = &n;
        if (best) out.push_back (*best);
    }
    if (out.size() >= c.src.size()) return {};
    for (size_t i = 0; i < out.size(); ++i)
    {
        const double next = (i + 1 < out.size()) ? out[i + 1].start : c.L;
        out[i].length = std::min (2.0, next - out[i].start);
    }
    return make ("Упростить", "Убрать",
                 "Оставлена одна главная нота на каждую долю, остальные убраны. Ноты дотянуты до следующей.", out, c.L);
}

// Убрать: слить повторяющиеся ноты
std::optional<Variant> mergeRepeats (Ctx& c)
{
    NoteList out;
    int merged = 0;
    for (auto& n : c.src)
    {
        if (! out.empty() && out.back().pitch == n.pitch && n.start - (out.back().start + out.back().length) < 0.05)
        {
            out.back().length = n.start + n.length - out.back().start;
            ++merged;
        }
        else out.push_back (n);
    }
    if (merged == 0) return {};
    return make ("Убрать повторы", "Убрать",
                 "Подряд идущие одинаковые ноты слиты в одну длинную — мелодия звучит спокойнее.", out, c.L);
}

// Убрать: пауза-«дыхание»
std::optional<Variant> breathe (Ctx& c)
{
    if (c.src.size() < 4) return {};
    NoteList out;
    const double unit = (c.a.bars >= 2) ? 2.0 * c.bpb : c.bpb; // каждые 2 такта
    for (auto& n : c.src)
    {
        const double pos = std::fmod (n.start, unit);
        if (pos >= unit * 0.75) continue;
        out.push_back (n);
    }
    if (out.size() == c.src.size() || out.empty()) return {};
    return make ("Пауза-дыхание", "Убрать",
                 "Убраны ноты в конце каждой фразы — появляется пауза, хук «дышит» и лучше запоминается.", out, c.L);
}

// Добавить: проходящие ноты
std::optional<Variant> passing (Ctx& c)
{
    NoteList out = c.src;
    int added = 0;
    for (size_t i = 0; i + 1 < c.src.size(); ++i)
    {
        const auto& x = c.src[i];
        const auto& y = c.src[i + 1];
        if (std::abs (y.pitch - x.pitch) < 3 || x.length < 0.5 || c.r.nextFloat() > 0.75f) continue;
        const double t = y.start - 0.25;
        if (t <= x.start + 0.2) continue;
        out[i].length = std::min (out[i].length, t - x.start);
        const int dir = (y.pitch > x.pitch) ? -1 : 1;
        out.push_back ({ c.sc.shift (y.pitch, dir), t, 0.25, x.velocity * 0.85f });
        ++added;
    }
    if (added == 0) return {};
    return make ("Проходящие ноты", "Добавить",
                 "Между далёкими нотами добавлены короткие ноты лада — переходы стали плавнее.", out, c.L);
}

// Добавить: терция сверху
std::optional<Variant> thirds (Ctx& c)
{
    NoteList out = c.src;
    const bool below = c.a.highest > 84;
    for (auto& n : c.src)
    {
        const bool strong = std::abs (n.start - std::round (n.start)) < 0.01;
        if (strong || n.length >= 0.5)
            out.push_back ({ c.sc.shift (n.pitch, below ? -2 : 2), n.start, n.length, n.velocity * 0.75f });
    }
    return make (below ? "Терция снизу" : "Терция сверху", "Добавить",
                 below ? "К главным нотам добавлен второй голос терцией ниже (по ладу)."
                       : "К главным нотам добавлен второй голос терцией выше (по ладу) — звучит богаче.",
                 out, c.L);
}

// Ход: жанровый ритм
std::optional<Variant> genreRhythm (Ctx& c)
{
    std::vector<int> pitches;
    for (auto& n : c.src) pitches.push_back (n.pitch);
    if (pitches.empty()) return {};
    NoteList out;
    size_t pi = 0;
    const double step = 0.25;
    const int steps = juce::jmax (1, (int) std::lround (c.bpb * 4.0)); // шестнадцатых в такте
    const juce::String pattern = pick (c.r, c.g.rhythms);
    for (int bar = 0; bar < c.a.bars; ++bar)
    {
        for (int s = 0; s < steps; ++s)
        {
            if (pattern[s % 16] != 'x') continue;
            int len = 1;
            while (s + len < steps && pattern[(s + len) % 16] == '-') ++len;
            out.push_back ({ pitches[pi % pitches.size()], bar * c.bpb + s * step, len * step * 0.95, 0.8f });
            ++pi;
        }
    }
    Variant v = make ("Ритм жанра", "Ход", "", out, c.L);
    v.description = RU ("Твои ноты переложены на типичный ритм жанра ") + RU (c.g.name) + RU (": ") + pattern
                  + RU (" (x — нота, - — тянуть, . — пауза).");
    return v;
}

// Ход: вопрос — ответ
std::optional<Variant> questionAnswer (Ctx& c)
{
    const double half = (c.a.bars >= 2) ? std::floor (c.a.bars / 2.0) * c.bpb : c.L / 2.0;
    const double L = c.L;
    NoteList q;
    for (auto& n : c.src) if (n.start < half) q.push_back (n);
    if (q.size() < 2) return {};

    NoteList out = q;
    // вопрос заканчивается на V ступени (неустойчиво)
    if (c.r.nextBool())
        out.back().pitch = c.sc.pitch (c.sc.degree (out.back().pitch) - (c.sc.degree (out.back().pitch) % 7) + 4);
    NoteList ans = q;
    for (auto& n : ans) n.start += half;
    ans.back().pitch = c.sc.nearestTonic (ans.back().pitch);           // ответ — на тонику
    if (ans.size() >= 3) ans[ans.size() - 2].pitch = c.sc.shift (ans.back().pitch, c.r.nextBool() ? 1 : 2);
    ans.back().length = std::max (ans.back().length, std::min (1.0, L - ans.back().start));
    out.insert (out.end(), ans.begin(), ans.end());
    return make ("Вопрос — ответ", "Ход",
                 "Первая половина — «вопрос» (заканчивается неустойчиво), вторая повторяет её, но приходит на тонику.",
                 out, L);
}

// Ход: секвенция
std::optional<Variant> sequence (Ctx& c)
{
    const double motifLen = (c.a.bars >= 2) ? c.bpb : c.bpb / 2.0;
    NoteList motif;
    for (auto& n : c.src) if (n.start < motifLen) motif.push_back (n);
    if (motif.size() < 2) return {};
    const int s = c.r.nextBool() ? 1 : -1;
    const int moves[4] = { 0, s, 2 * s, 0 };
    const int reps = juce::jmax (2, (int) std::lround (c.L / motifLen));
    NoteList out;
    for (int bar = 0; bar < reps; ++bar)
        for (auto n : motif)
        {
            n.pitch = c.sc.shift (n.pitch, (bar == reps - 1) ? 0 : moves[bar % 4]);
            n.start += bar * motifLen;
            out.push_back (n);
        }
    out.back().pitch = c.sc.nearestTonic (out.back().pitch);
    return make (s > 0 ? "Секвенция вверх" : "Секвенция вниз", "Ход",
                 s > 0 ? "Первый такт повторяется, каждый раз на ступень выше, в конце возврат и тоника."
                       : "Первый такт повторяется, каждый раз на ступень ниже, в конце возврат и тоника.",
                 out, c.L);
}

// Ход: кульминация октавой выше
std::optional<Variant> climax (Ctx& c)
{
    NoteList out = c.src;
    const double from = c.L - (c.a.bars >= 2 ? c.bpb : c.bpb / 2.0);
    const bool up = c.a.highest + 12 <= 96;
    int changed = 0;
    for (auto& n : out)
        if (n.start >= from) { n.pitch += up ? 12 : -12; ++changed; }
    if (changed == 0) return {};
    return make (up ? "Кульминация октавой выше" : "Спад октавой ниже", "Ход",
                 up ? "Конец фразы поднят на октаву — пик энергии, как перед/в дропе."
                    : "Конец фразы опущен на октаву — фраза «садится», звучит завершённо.",
                 out, c.L);
}

// Ход: синкопы
std::optional<Variant> syncopate (Ctx& c)
{
    NoteList out = c.src;
    int moved = 0;
    for (auto& n : out)
    {
        const bool onBeat = std::abs (n.start - std::round (n.start)) < 0.01;
        const double inBar = std::fmod (n.start, c.bpb);
        const bool barStart = inBar < 0.01 || inBar > c.bpb - 0.01;
        if (onBeat && ! barStart && n.start > 0.5 && c.r.nextFloat() < 0.7f)
        {
            n.start -= c.g.pushAmount;
            n.length += c.g.pushAmount;
            ++moved;
        }
    }
    if (moved == 0) return {};
    return make ("Синкопы", "Ход",
                 "Ноты на долях сдвинуты чуть раньше («подталкивание») — ритм становится живее и качает.", out, c.L);
}

// Ход: пентатонический хук
std::optional<Variant> pentaHook (Ctx& c)
{
    Scale penta { c.sc.root, c.a.minor ? std::vector<int> { 0, 3, 5, 7, 10 } : std::vector<int> { 0, 2, 4, 7, 9 } };
    const double motifLen = c.bpb / 2.0;
    NoteList motif;
    for (auto& n : c.src) if (n.start < motifLen) motif.push_back (n);
    if (motif.size() < 2)
    {
        motif.clear();
        for (size_t i = 0; i < std::min<size_t> (3, c.src.size()); ++i)
            motif.push_back ({ c.src[i].pitch, i * motifLen / 3.0, motifLen / 3.0, 0.8f });
    }
    NoteList out;
    const int reps = (int) std::round (c.L / motifLen);
    for (int k = 0; k < reps; ++k)
        for (auto n : motif)
        {
            n.pitch = penta.snap (n.pitch);
            n.start += k * motifLen;
            n.length = std::min (n.length, 0.5);
            out.push_back (n);
        }
    // последний повтор — другой конец
    if (! out.empty()) out.back().pitch = penta.pitch (penta.degree (out.back().pitch) + (c.r.nextBool() ? 1 : -1));
    return make ("Пентатонический хук", "Ход",
                 "Начало мелодии (полтакта) повторяется как короткий хук на пентатонике, конец каждый раз чуть другой.",
                 out, c.L);
}

// Ход: обращение второй половины
std::optional<Variant> inversion (Ctx& c)
{
    if (c.src.size() < 4) return {};
    const double half = c.L / 2.0;
    NoteList out;
    int axis = -1;
    for (auto n : c.src)
    {
        if (n.start >= half)
        {
            if (axis < 0) axis = c.sc.degree (n.pitch);
            n.pitch = c.sc.pitch (2 * axis - c.sc.degree (n.pitch));
        }
        out.push_back (n);
    }
    if (axis < 0) return {};
    return make ("Зеркало", "Ход",
                 "Вторая половина отражена: где мелодия шла вверх — теперь идёт вниз, и наоборот (по ладу).", out, c.L);
}

// Добавить: арпеджио по гармонии мелодии
std::optional<Variant> arpeggio (Ctx& c)
{
    NoteList out;
    const juce::String pat = pick (c.r, c.g.arps);
    const double step = 0.25;
    const int steps = juce::jmax (1, (int) std::lround (c.bpb * 4.0));
    for (int bar = 0; bar < c.a.bars; ++bar)
    {
        const MNote* main = nullptr;
        for (auto& n : c.src)
            if (n.start >= bar * c.bpb && n.start < (bar + 1) * c.bpb)
                if (main == nullptr || n.length > main->length) main = &n;
        if (main == nullptr) continue;
        // корень аккорда: главная нота как терция или корень (случайно)
        int rootDeg = c.sc.degree (main->pitch) - (c.r.nextBool() ? 0 : 2);
        for (int s = 0; s < steps; ++s)
        {
            const juce::juce_wchar ch = pat[s % 16];
            if (ch < '0' || ch > '9') continue;
            int len = 1;
            while (s + len < steps && pat[(s + len) % 16] == '.') ++len;
            out.push_back ({ c.sc.pitch (rootDeg + (int) (ch - '0')), bar * c.bpb + s * step,
                             std::min (len, 4) * step * 0.9, 0.75f });
        }
    }
    if (out.empty()) return {};
    return make ("Арпеджио", "Добавить",
                 "Из главных нот каждого такта построены аккорды и сыграны арпеджио в стиле жанра — можно как второй слой.",
                 out, c.L);
}

// Добавить: дробление длинных нот
std::optional<Variant> chop (Ctx& c)
{
    NoteList out;
    int split = 0;
    const double unit = (c.g.pushAmount < 0.4) ? 0.25 : 0.5;
    for (auto& n : c.src)
    {
        if (n.length >= 1.0)
        {
            for (double t = 0; t < n.length - 0.01; t += unit)
                out.push_back ({ n.pitch, n.start + t, unit * 0.6, (t < 0.001 ? n.velocity : n.velocity * 0.7f) });
            ++split;
        }
        else out.push_back (n);
    }
    if (split == 0) return {};
    return make ("Нарезка (плаки)", "Добавить",
                 "Длинные ноты нарезаны на короткие повторы — как плаки в EDM/Tropical, добавляет пульс.", out, c.L);
}
} // namespace

namespace Generator
{
juce::StringArray genreNames()
{
    juce::StringArray s;
    for (auto& g : genres()) s.add (RU (g.name));
    return s;
}

juce::String genreTip (int genre, juce::int64 seed)
{
    juce::Random r (seed);
    return pick (r, genreAt (genre).tips);
}

std::vector<Variant> makeVariants (const NoteList& melody, const Analysis& a, int genre, juce::int64 seed)
{
    std::vector<Variant> out;
    if (! a.valid || melody.empty()) return out;

    juce::Random r (seed);
    const Genre& g = genreAt (genre);
    Ctx c { melody, a, g, r, Scale { a.keyRoot, a.scale }, a.lengthBeats, a.beatsPerBar };

    using Fn = std::function<std::optional<Variant> (Ctx&)>;
    std::vector<Fn> fns { simplify, mergeRepeats, breathe, passing, thirds, genreRhythm, questionAnswer,
                          sequence, climax, syncopate, pentaHook, inversion, arpeggio, chop };

    for (auto& f : fns)
        if (auto v = f (c))
        {
            v->tip = pick (r, g.tips);
            // единая длина и диапазон для всех вариантов
            Analyzer::fitLength (v->notes, c.L, c.bpb, true);
            Analyzer::foldOctaves (v->notes, a.octaveLimit, a.center);
            tidy (v->notes, c.L);
            v->lengthBeats = c.L;
            if (! v->notes.empty()) out.push_back (std::move (*v));
        }

    // перемешиваем порядок
    for (int i = (int) out.size() - 1; i > 0; --i)
        std::swap (out[(size_t) i], out[(size_t) r.nextInt (i + 1)]);
    return out;
}

juce::String recommendBpm (const Analysis& a, int genre, double hostBpm)
{
    const Genre& g = genreAt (genre);
    double bpm = g.bpmTypical;
    juce::String why;
    if (a.valid)
    {
        if (a.density > 2.0) { bpm = (g.bpmMin + g.bpmTypical) / 2.0; why = RU (" — мелодия плотная, лучше чуть медленнее"); }
        else if (a.density < 0.75) { bpm = (g.bpmTypical + g.bpmMax) / 2.0; why = RU (" — нот мало, можно чуть быстрее"); }
    }
    juce::String s = RU ("Рекомендуемый BPM: ") + juce::String ((int) std::round (bpm))
                   + RU (" (жанр обычно ") + juce::String (g.bpmMin) + "–" + juce::String (g.bpmMax) + ")" + why;
    if (hostBpm > 0)
    {
        s << RU (". Сейчас: ") << juce::String ((int) std::round (hostBpm));
        if (hostBpm < g.bpmMin - 2 || hostBpm > g.bpmMax + 2) s << RU (" — вне диапазона жанра");
    }
    if (genre == 2 && a.valid && a.density > 1.5)
        s << RU (". Совет: в DnB сыграй эту мелодию полутемпом (ноты вдвое длиннее).");
    return s;
}
}
