#include "Generator.h"
#include "Analyzer.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <set>
#include <iterator>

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
    double density;    // типичная плотность лида, нот на долю
    double sync;       // типичная доля нот вне сильных долей
    int family;        // 0 поп, 1 EDM, 2 полутемп/DnB, 3 хаус, 4 тропикал/латин, 5 рок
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
          0.25, 1.5, 0.35, 0 },
        { "EDM", 124, 128, 130,
          { "x-.x-.x-x-.x-.x-", "x.x.x.x.x-x-x---", "x--x--x---x-x-x-", "..x-..x-..x-x-x-", "x-.x-.x-.x-.x-x-" },
          { "0247024702470247", "0.4.7.4.0.4.7.4.", "7.4.2.0.7.4.2.0." },
          { "Лид-хук в EDM обычно из 3–5 нот, повторяется весь дроп, меняется только конец.",
            "Ритм «3+3+2» (x--x--x-) — один из самых частых в дропах.",
            "Перед дропом мелодию часто упрощают до одной-двух нот, а в дропе раскрывают.",
            "Прыжок на октаву вверх во второй половине фразы добавляет энергии." },
          0.25, 2.0, 0.45, 1 },
        { "Drum and Bass", 170, 174, 176,
          { "x-------x--x----", "x---..x-x---..x-", "x-x---x---x-x---", "x-----x-x-------", "x---x-----x-x---" },
          { "0...4...7...4...", "0.......4...2...", "0...2...4.......", "7...4...2...0..." },
          { "Мелодии в DnB часто «полутемпом»: длинные ноты поверх быстрого бита.",
            "Лучше меньше нот и больше пространства — бит и бас и так плотные.",
            "Минорные лады и мотивы из 2–4 нот — классика жанра (liquid и neuro).",
            "Попробуй тянуть одну ноту целый такт, меняя только последнюю." },
          0.5, 0.7, 0.30, 2 },
        { "Deep House", 118, 122, 125,
          { "..x-..x-..x-....", "x--x--x-........", "..x..x..x--x....", "x-..x-....x-x-..", "...x..x...x....." },
          { "..0..2..4..2....", "0..4..7.........", "..2...4...0....." },
          { "Deep House держится на повторе: 1–2-тактовый мотив крутится весь трек.",
            "Мало нот, много офбитов. Ноты чаще ставят между долями.",
            "Минорные септаккорды и мягкие мотивы из 3 нот звучат «по-дипхаусному».",
            "Меняй не ноты, а длительности и паузы — это даёт движение без суеты." },
          0.5, 1.0, 0.65, 3 },
        { "Tropical House", 100, 108, 115,
          { "..x...x...x.x...", "x..x..x.x..x..x.", "..x.x...x.x.x.x.", "x.x.x...x.x.x...", "x..x..x...x.x..." },
          { "0.2.4.2.7.4.2.4.", "0..4..7.4..2....", "..0.2.4...4.2..." },
          { "Короткие «плаки» (маримба, стил-пэн, флейта): ноты короткие, отрывистые.",
            "Пентатоника звучит солнечно и почти всегда «попадает».",
            "Ритм «3+3+2» и офбиты — основа тропикал-хуков.",
            "Хорошо работает перекличка: фраза лида, затем ответ вокального чопа." },
          0.25, 1.5, 0.55, 4 },
        { "Рок", 110, 125, 140,
          { "x-x-x-x-x-x-x-x-", "x---x-x-x---x-x-", "x-.xx-.xx-x-x---", "x-------x-x-x---", "x-x-x---x-x-x---" },
          { "0.4.7.0.4.7.0.4.", "0...4...7...4...", "0.0.4.4.7.7.4.4." },
          { "Риффы чаще на минорной пентатонике, акцент на сильную долю.",
            "Повтор риффа 3 раза + изменённый 4-й — классическая схема.",
            "Добавь «блюзовую» ноту (пониженная 5-я) как проходящую.",
            "Унисон или октава с басом делает рифф мощнее." },
          0.5, 2.0, 0.25, 5 },
        { "Хип-хоп", 80, 90, 100,
          { "x-..x-x-..x-x-..", "x--.x-..x--.x-x-", "..x-x-..x-..x-x-" },
          { "0...2...4...2...", "0.4.....2.4....." },
          { "Короткий повторяющийся сэмпл-мотив на 1–2 такта — основа бита.",
            "Оставляй место для вокала: мелодия редкая, 3–5 нот на такт.",
            "Минорные лады и пентатоника, часто дорийский лад.",
            "Свинг 55–60% делает мелодию «качающей»." },
          0.25, 0.9, 0.45, 0 },
        { "Трэп", 130, 140, 160,
          { "x-----x---x-----", "x--x--x-....x-..", "x-......x-x-x---" },
          { "0...4...7...4...", "0..2..4..7......" },
          { "Мелодии часто в гармоническом миноре или фригийском ладу — мрачно.",
            "Темп 140, но ощущение полутемпа (70): ноты длинные.",
            "Короткий 4–8-нотный мотив (колокольчики, флейта, пианино) крутится весь трек.",
            "Октавные скачки и триоли дают «трэповый» характер." },
          0.5, 0.6, 0.35, 2 },
        { "R&B", 65, 85, 100,
          { "x--x--x-..x-x---", "..x-x--x--x-x-..", "x-.x-.x-x---...." },
          { "0.2.4.6.4.2.....", "0...4...6...4..." },
          { "Септ- и нон-аккорды (maj7, m9) — основа R&B-гармонии.",
            "Мелизмы: одна долгая нота украшается соседними нотами.",
            "Синкопы и сдвиг мелодии с сильной доли дают грув." },
          0.25, 1.2, 0.55, 0 },
        { "Lo-fi Hip-Hop", 70, 80, 90,
          { "x---..x-..x-....", "x-..x---..x-x-..", "..x-..x---x-...." },
          { "0.2.4.6.........", "0...4...6...2..." },
          { "Джазовые аккорды maj7/m7/9 и мягкие мотивы из 3–4 нот.",
            "Немного «неровно»: сдвиги нот и разная громкость звучат живо.",
            "Повтор 2–4-тактовой петли — это нормально для жанра." },
          0.25, 0.8, 0.45, 3 },
        { "Techno", 125, 130, 140,
          { "x.x.x.x.x.x.x.x.", "..x...x...x...x.", "x..x..x..x..x..." },
          { "0..0..4..0..7...", "0.0.4.0.0.4.7..." },
          { "Мелодия = короткий повторяющийся риф из 1–3 нот, развивается тембром.",
            "Ритм 3+3+2 и офбиты на одной ноте — классика.",
            "Минимум гармонии: часто одна-две ноты всю петлю." },
          0.5, 1.5, 0.5, 1 },
        { "Melodic Techno", 120, 124, 128,
          { "x.x.x.x.x.x.x.x.", "x..x..x.x..x..x.", "x-x-x-x-x-x-x-x-" },
          { "0.2.4.7.4.2.0.2.", "0.4.7.9.7.4....." },
          { "Арпеджио 1/16 по минорному аккорду — главный элемент лида.",
            "Медленно меняй 1–2 ноты в арпеджио каждые 8–16 тактов.",
            "Эпичные минорные прогрессии i–VI–III–VII." },
          0.25, 2.5, 0.4, 1 },
        { "Tech House", 124, 126, 128,
          { "..x...x...x.....", "x..x..x.........", "..x.x...x.x....." },
          { "..0...0...4.....", "0..0..2........." },
          { "Короткие вокальные чопы и одна-две ноты вместо длинной мелодии.",
            "Всё держится на офбитах и грув-басе.",
            "Повтор + небольшие ритмические изменения каждые 4 такта." },
          0.5, 0.7, 0.65, 3 },
        { "Progressive House", 124, 128, 130,
          { "x-.x-.x-x-.x-.x-", "x--x--x-x--x--x-", "x-x-x-x-..x-x-x-" },
          { "0.4.7.4.0.4.7.4.", "0.2.4.7.4.2....." },
          { "Длинные «эйфорические» мелодии, мажорные прогрессии IV–V–vi.",
            "Пиано- или пэд-аккорды + плак-мелодия 1/8.",
            "Кульминация мелодии — прыжок на октаву вверх в дропе." },
          0.25, 1.8, 0.4, 1 },
        { "Future House", 124, 126, 128,
          { "x--x--x---x-x-x-", "..x-..x-..x-x-x-", "x-.x-.x-..x-x..." },
          { "0..4..7...4.....", "0.0.4..7........" },
          { "Короткий «металлический» бас-лид, синкопы 3+3+2.",
            "Мелодия из 2–4 нот, часто октавные скачки.",
            "Вопрос-ответ между лидом и вокальным чопом." },
          0.25, 1.4, 0.55, 1 },
        { "Trance", 135, 138, 142,
          { "x.x.x.x.x.x.x.x.", "x-x-x-x-x-x-x-x-", "x.xx.xx.x.xx.xx." },
          { "0.2.4.7.4.2.0.2.", "07470747" },
          { "Гейтированные арпеджио 1/16 и длинные суперсо-лиды.",
            "Минорные прогрессии i–VI–III–VII и эпические подъёмы.",
            "Мелодия развивается: в каждом повторе меняется 1–2 ноты." },
          0.25, 2.6, 0.3, 1 },
        { "Dubstep", 140, 140, 150,
          { "x-------x-------", "x---..x-x-------", "x-x-....x---..x-" },
          { "0.......4.......", "0...0...7...4..." },
          { "Полутемп (70): дроп строится на ритме баса, не на мелодии.",
            "Мелодичный дабстеп: длинные ноты + аккорды сверху.",
            "Пауза перед дропом и «вопрос» в билдапе." },
          0.5, 0.6, 0.3, 2 },
        { "Future Bass", 140, 150, 160,
          { "x--x--x-..x-x-..", "..x-x-..x-x-x---", "x-x-..x-x-..x-x-" },
          { "0.2.4.6.4.2.....", "0...4...6...9..." },
          { "Пышные аккорды maj7/9 с «вау»-движением — основа жанра.",
            "Вокальные чопы как мелодия, синкопы и паузы.",
            "Полутемп-грув (75) при темпе 150." },
          0.25, 1.2, 0.55, 1 },
        { "Synthwave", 80, 100, 118,
          { "x-x-x-x-x-x-x-x-", "x---x---x-x-x---", "x-..x-..x-x-x-.." },
          { "0.4.7.4.0.4.7.4.", "0.2.4.2.0.2.4.7." },
          { "Мелодии в духе 80-х: простые, широкие, с арпеджио на 1/8.",
            "Прогрессии vi–IV–I–V и i–VI–III–VII.",
            "Длинные ноты лида поверх пульсирующего баса 1/8." },
          0.5, 1.3, 0.3, 0 },
        { "Hardstyle", 150, 150, 160,
          { "x-x-x---x-x-x---", "x---x-x-x---x-x-", "x-.x-.x-x---x---" },
          { "0.4.7.4.0.4.7.4.", "0...4...7...9..." },
          { "Эпическая мелодия-«лид» в миноре: широкие интервалы, кульминация.",
            "Мотив повторяется, каждый раз выше — нарастание.",
            "Длинные ноты в брейкдауне, рубленые 1/8 в дропе." },
          0.5, 1.6, 0.3, 1 },
        { "Afrobeats", 100, 108, 115,
          { "x..x..x...x.x...", "..x..x..x.x.....", "x.x..x.x..x....." },
          { "0..2..4.2..0....", "..0.2...4.2....." },
          { "Ритм тресильо (3+3+2) во всём: в мелодии, басе, перкуссии.",
            "Мажорная пентатоника, короткие повторяющиеся фразы.",
            "Перекличка вокала и инструмента." },
          0.25, 1.3, 0.6, 4 },
        { "Реггетон", 88, 95, 100,
          { "x..x..x.x..x..x.", "x..x...x..x.x...", "...x..x....x..x." },
          { "0..4..7.4..0....", "0..2..4........." },
          { "Ритм «дембоу» (3+3+2) задаёт место нот мелодии.",
            "Минорные лады, прогрессия i–VI–III–VII очень популярна.",
            "Короткие повторы мотива под вокал." },
          0.25, 1.2, 0.6, 4 },
        { "Phonk", 130, 140, 160,
          { "x.x.x.x.x-..x-..", "x..x..x.x..x..x.", "x-x-x-x-x---x---" },
          { "0.2.0.4.0.2.0.7.", "0..0..2..0..4..." },
          { "Короткий мотив «ковбелла» из 3–5 нот в миноре/фригийском ладу.",
            "Агрессивный повтор 1-тактового мотива.",
            "Полутона (b2) дают мрачный характер." },
          0.25, 2.0, 0.45, 1 },
        { "UK Garage", 130, 132, 136,
          { "x..x..x...x.x...", "..x..x.x..x..x..", "x.x..x...x.x...." },
          { "0..4..6...4.....", "0.2..4...6......" },
          { "Шаффл/свинг и пропущенные доли — главный характер.",
            "Аккорды m7/m9, вокальные чопы как мелодия.",
            "Синкопы 2-step: ноты избегают сильных долей." },
          0.25, 1.1, 0.7, 3 },
        { "Nu-Disco", 115, 120, 125,
          { "x.x.x.x.x.x.x.x.", "x-.xx-.xx-x-x---", "..x...x...x...x." },
          { "0.4.7.4.0.4.7.4.", "07..07..47..47.." },
          { "Октавный бас и фанковые аккорды на офбитах.",
            "Мелодия с хроматическими подходами и синкопами.",
            "Мажор, септаккорды maj7 и 7." },
          0.25, 1.6, 0.5, 3 },
        { "Фанк", 95, 105, 115,
          { "x.xx.x.xx.x..x.x", "x..x.x..x.xx..x.", "x-.x.x-.x.x.x..." },
          { "0.2.4.6.4.2.0...", "0..0..4.6......." },
          { "Короткие отрывистые ноты на 1/16, акцент на «раз».",
            "Доминантсептаккорды (7, 9) и блюзовая нота.",
            "Ритм важнее высоты: фразы по 1–2 такта." },
          0.25, 2.0, 0.55, 5 },
        { "Инди", 100, 115, 130,
          { "x-x-x-x-x-x-x-x-", "x---x-x-x---x-x-", "x-..x-..x-x-x---" },
          { "0.4.7.4.0.4.7.4.", "0...2...4...2..." },
          { "Простые, «поющиеся» мелодии в небольшом диапазоне.",
            "Повтор фразы с изменённым концом.",
            "Добавленные ноты в аккордах (add9, sus2) — фирменный звук." },
          0.5, 1.5, 0.3, 5 },
        { "Метал", 100, 140, 180,
          { "x.x.x.x.x.x.x.x.", "xxx.xxx.x.x.x...", "x-x-x---x-x-x---" },
          { "0.0.1.0.0.0.4.0.", "0.4.0.4.7.4.0..." },
          { "Риффы на минорной пентатонике и фригийском ладу (b2).",
            "Повтор риффа на одной ноте с акцентами (chug).",
            "Тритон и хроматика — для «тяжёлого» звучания." },
          0.5, 2.2, 0.25, 5 },
        { "Amapiano", 110, 112, 116,
          { "..x...x...x.....", "x..x..x.........", "..x..x..x....x.." },
          { "0.2.4.6.........", "..0...2...4....." },
          { "Джазовые аккорды и мягкое пиано на офбитах.",
            "Мелодия редкая, много пауз, лог-драм ведёт ритм.",
            "Повтор 2–4-тактового мотива с небольшими вариациями." },
          0.5, 0.8, 0.6, 3 },
        { "Дрилл", 140, 142, 145,
          { "x-----x-x-------", "x---..x---x-x---", "x--x--x-........" },
          { "0...1...4...1...", "0.......4...7..." },
          { "Мрачные мелодии в миноре/фригийском (пианино, струнные, хор).",
            "Скользящий бас (slide) и полутемп-ощущение.",
            "Короткий мотив с паузами и полутонами." },
          0.5, 0.7, 0.35, 2 },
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
            const juce::juce_wchar ch = pat[s % juce::jmax (1, pat.length())];
            if (ch < '0' || ch > '9') continue;
            int len = 1;
            while (s + len < steps && pat[(s + len) % juce::jmax (1, pat.length())] == '.') ++len;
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

// ================= Техники из уроков продюсеров (v0.2) =================

// Call & response (EDMProd): ответ начинается выше, ритм вопроса, конец разрешается
std::optional<Variant> callResponse (Ctx& c)
{
    const double half = (c.a.bars >= 2) ? std::floor (c.a.bars / 2.0) * c.bpb : c.L / 2.0;
    NoteList call;
    for (auto& n : c.src) if (n.start < half) call.push_back (n);
    if (call.size() < 2) return {};
    NoteList out = call;
    // вопрос оставляем открытым: последняя нота — на II или V ступени
    {
        const int d = c.sc.degree (out.back().pitch);
        const int base = d - (((d % 7) + 7) % 7);
        out.back().pitch = c.sc.pitch (base + (c.r.nextBool() ? 4 : 1));
    }
    const bool octaveDown = c.r.nextFloat() < 0.3f;
    const int lift = octaveDown ? 0 : (c.r.nextBool() ? 2 : 1);
    NoteList resp = call;
    for (size_t i = 0; i < resp.size(); ++i)
    {
        auto& n = resp[i];
        n.start += half;
        n.pitch = c.sc.shift (n.pitch, lift) - (octaveDown ? 12 : 0);
        n.velocity *= 0.9f;
    }
    resp.back().pitch = c.sc.nearestTonic (resp.back().pitch);
    resp.back().length = std::max (resp.back().length, std::min (1.0, c.L - resp.back().start));
    out.insert (out.end(), resp.begin(), resp.end());
    return make ("Зов и ответ", "Ход",
                 octaveDown ? "Вторая половина — «ответ» тем же ритмом, но октавой ниже и тише, конец приходит на тонику."
                            : "Вторая половина — «ответ» тем же ритмом, начинается выше «зова» и приходит на тонику. Зов остаётся открытым.",
                 out, c.L);
}

// Rhythm before pitch (MusicRadar): ритм мелодии на 1–2 нотах — моно-хук
std::optional<Variant> oneNoteHook (Ctx& c)
{
    if (c.src.size() < 4) return {};
    NoteList out = c.src;
    const int tonic = c.sc.nearestTonic (Analyzer::medianPitch (c.src));
    const int other = c.r.nextBool() ? c.sc.shift (tonic, 4) : tonic + 12;
    for (size_t i = 0; i < out.size(); ++i)
    {
        const bool accent = std::fmod (out[i].start, c.bpb) < 0.01 || (i % 4 == 3);
        out[i].pitch = accent && c.r.nextFloat() < 0.6f ? other : tonic;
    }
    out.back().pitch = c.sc.shift (tonic, 2);
    return make ("Моно-хук (ритм важнее нот)", "Ход",
                 "Ритм твоей мелодии сохранён, но сыгран на 1–2 нотах (тоника + квинта/октава). Так делают цепляющие хуки в EDM и хаусе: сначала ритм, потом высоты.",
                 out, c.L);
}

// Note spacing (MusicRadar): большинство нот короткие, акценты длинные
std::optional<Variant> spacing (Ctx& c)
{
    if (c.src.size() < 3) return {};
    NoteList out = c.src;
    int changed = 0;
    for (size_t i = 0; i < out.size(); ++i)
    {
        const double next = (i + 1 < out.size()) ? out[i + 1].start : c.L;
        const bool phraseEnd = (next - out[i].start) >= 1.0 || i + 1 == out.size() || std::fmod (next, c.bpb) < 0.01;
        if (phraseEnd) out[i].length = std::max (out[i].length, next - out[i].start);
        else { out[i].length = std::min (out[i].length, 0.2); out[i].velocity = std::min (1.0f, out[i].velocity * 1.05f); }
        ++changed;
    }
    return make ("Контраст длительностей", "Ход",
                 "Большинство нот сделаны короткими (стаккато), а последние ноты фраз — длинными. Ритм становится чётче, а концы фраз — весомее.",
                 out, c.L);
}

// Chord-based melody (MusicRadar): сильные доли — на тоны аккорда
std::optional<Variant> chordTones (Ctx& c)
{
    NoteList out = c.src;
    int changed = 0;
    const int bars = std::max (1, c.a.bars);
    // простая гармония: I–VI–IV–V (поп/EDM) или i–VI–III–VII (минор)
    static const int progMaj[4] = { 0, 5, 3, 4 }, progMin[4] = { 0, 5, 2, 6 };
    const int* prog = c.a.minor ? progMin : progMaj;
    for (auto& n : out)
    {
        const int bar = std::min (bars - 1, (int) (n.start / c.bpb));
        const bool strong = std::abs (n.start - std::round (n.start)) < 0.01;
        if (! strong) continue;
        const int rootDeg = prog[bar % 4];
        const int d = c.sc.degree (n.pitch);
        int best = d, bestDist = 100;
        for (int k = -9; k <= 9; ++k)
        {
            const int cand = d + k;
            const int rel = (((cand - rootDeg) % 7) + 7) % 7;
            if ((rel == 0 || rel == 2 || rel == 4) && std::abs (k) < bestDist) { best = cand; bestDist = std::abs (k); }
        }
        if (best != d) { n.pitch = c.sc.pitch (best); ++changed; }
    }
    if (changed == 0) return {};
    return make (c.a.minor ? "По аккордам i–VI–III–VII" : "По аккордам I–VI–IV–V", "Ход",
                 "Ноты на сильных долях подведены к тонам популярной прогрессии (по такту на аккорд), слабые доли оставлены как проходящие. Мелодия лучше ляжет на аккорды.",
                 out, c.L);
}

// Повтор + изменённый конец (3+1, «мелодическая математика»)
std::optional<Variant> repeatVaryEnd (Ctx& c)
{
    const double unit = (c.a.bars >= 2) ? c.bpb : c.bpb / 2.0;
    NoteList motif;
    for (auto& n : c.src) if (n.start < unit) motif.push_back (n);
    if (motif.size() < 2) return {};
    const int reps = std::max (2, (int) std::lround (c.L / unit));
    NoteList out;
    for (int k = 0; k < reps; ++k)
        for (auto n : motif) { n.start += k * unit; out.push_back (n); }
    // последний повтор: два последних звука идут к тонике
    const size_t m = motif.size();
    if (out.size() >= 2)
    {
        out.back().pitch = c.sc.nearestTonic (out.back().pitch);
        if (m >= 3) out[out.size() - 2].pitch = c.sc.shift (out.back().pitch, c.r.nextBool() ? 1 : -1);
        out.back().length = std::max (out.back().length, std::min (1.0, c.L - out.back().start));
    }
    return make ("Повтор 3+1", "Ход",
                 "Первый мотив повторяется, а в последнем повторе конец меняется и приходит на тонику. Классическая схема поп- и рок-хуков: слушатель узнаёт мотив и получает развязку.",
                 out, c.L);
}

// Симметрия фраз: вторая фраза — ритм первой, свои ноты
std::optional<Variant> phraseSymmetry (Ctx& c)
{
    if (c.a.bars < 2) return {};
    const double half = std::floor (c.a.bars / 2.0) * c.bpb;
    NoteList a, b;
    for (auto& n : c.src) (n.start < half ? a : b).push_back (n);
    if (a.size() < 2 || b.empty()) return {};
    NoteList out = a;
    for (size_t i = 0; i < a.size(); ++i)
    {
        MNote n = a[i];
        n.start += half;
        n.pitch = b[i % b.size()].pitch;
        out.push_back (n);
    }
    out.back().pitch = c.sc.nearestTonic (out.back().pitch);
    return make ("Симметрия фраз", "Ход",
                 "Вторая половина получила тот же ритм и число нот, что и первая, но со своими высотами. «Мелодическая математика» хитмейкеров: одинаковый ритм фраз = легко запомнить.",
                 out, c.L);
}

// Stutter (EDM): нарезка начала фразы
std::optional<Variant> stutter (Ctx& c)
{
    if (c.src.size() < 2) return {};
    NoteList out;
    int done = 0;
    const double phrase = (c.a.bars >= 2) ? 2.0 * c.bpb : c.bpb;
    for (auto& n : c.src)
    {
        const bool phraseStart = std::fmod (n.start, phrase) < 0.01 && n.length >= 0.5;
        if (phraseStart && c.r.nextFloat() < 0.8f)
        {
            for (int k = 0; k < 4; ++k)
                out.push_back ({ n.pitch, n.start + k * 0.125, 0.1, n.velocity * (0.6f + 0.1f * k) });
            out.push_back ({ n.pitch, n.start + 0.5, n.length - 0.5, n.velocity });
            ++done;
        }
        else out.push_back (n);
    }
    if (done == 0) return {};
    return make ("Статтер", "Добавить",
                 "Начало каждой фразы «заикается» быстрыми повторами (1/32) с нарастанием громкости. Приём для билдапов и дропов в EDM.",
                 out, c.L);
}

// Offbeat (Deep House): ноты переносятся на «и»
std::optional<Variant> offbeat (Ctx& c)
{
    NoteList out;
    for (auto n : c.src)
    {
        n.start = std::floor (n.start) + 0.5;
        n.length = c.r.nextBool() ? 0.25 : 0.4;
        if (out.empty() || std::abs (out.back().start - n.start) > 0.01) out.push_back (n);
    }
    if (out.size() < 2) return {};
    return make ("Офбит-стабы", "Ход",
                 "Ноты перенесены на слабые «и» между долями и укорочены — как аккордовые стабы в Deep House (между бочками).",
                 out, c.L);
}

// Half-time (DnB): мелодия растянута вдвое
std::optional<Variant> halfTime (Ctx& c)
{
    NoteList out;
    for (auto n : c.src)
        if (n.start < c.L / 2.0) { n.start *= 2.0; n.length *= 2.0; out.push_back (n); }
    if (out.size() < 2) return {};
    return make ("Полутемп", "Ход",
                 "Первая половина мелодии растянута вдвое (ноты в 2 раза длиннее). В DnB так лид звучит спокойно поверх быстрого бита.",
                 out, c.L);
}

// Blue note (рок): хроматическая пониженная V
std::optional<Variant> blueNote (Ctx& c)
{
    NoteList out = c.src;
    int added = 0;
    const int b5 = (c.sc.root + 6) % 12;
    for (size_t i = 0; i + 1 < c.src.size(); ++i)
    {
        const auto& x = c.src[i];
        const auto& y = c.src[i + 1];
        const int lo = std::min (x.pitch, y.pitch), hi = std::max (x.pitch, y.pitch);
        int target = -1;
        for (int p = lo + 1; p < hi; ++p) if (p % 12 == b5) target = p;
        if (target < 0 || x.length < 0.5) continue;
        const double t = y.start - 0.25;
        if (t <= x.start + 0.15) continue;
        out[i].length = std::min (out[i].length, t - x.start);
        out.push_back ({ target, t, 0.25, x.velocity * 0.9f });
        ++added;
    }
    if (added == 0)
    {
        // нет подходящих мест — короткий блюзовый подход к последней ноте
        auto& last = out.back();
        if (last.start < 0.5 || last.length < 0.5) return {};
        const int tgt = last.pitch;
        last.start += 0.25; last.length -= 0.25;
        out.push_back ({ tgt - 1, last.start - 0.25, 0.25, last.velocity * 0.85f });
    }
    return make ("Блюзовая нота", "Добавить",
                 "Добавлены хроматические проходящие ноты (пониженная V или подход на полутон снизу). Типичный рок/блюз-приём для «грязи» в риффе.",
                 out, c.L);
}

// Заполнение скачка (теория мелодии): после большого скачка — шаг назад
std::optional<Variant> leapRecovery (Ctx& c)
{
    NoteList out = c.src;
    int fixed = 0;
    for (size_t i = 1; i + 1 < out.size(); ++i)
    {
        const int leap = out[i].pitch - out[i - 1].pitch;
        if (std::abs (leap) < 5) continue;
        const int dir = leap > 0 ? -1 : 1;
        const int want = c.sc.shift (out[i].pitch, dir);
        if (out[i + 1].pitch != want) { out[i + 1].pitch = want; ++fixed; }
    }
    if (fixed == 0) return {};
    return make ("Компенсация скачков", "Ход",
                 "После каждого большого скачка следующая нота идёт на ступень назад. Старое правило мелодии: так скачки звучат естественно и поются легче.",
                 out, c.L);
}

// ================= «Критик»: оценка варианта =================
struct Verdict { double score; juce::String why; };

Verdict judge (const NoteList& v, const NoteList& orig, const Ctx& c)
{
    if (v.empty()) return { 0.0, {} };
    juce::StringArray plus, minus;
    double sum = 0, wsum = 0;
    auto add = [&] (double val, double w) { sum += juce::jlimit (0.0, 1.0, val) * w; wsum += w; };

    // 1. ноты в ладу
    int inSc = 0;
    for (auto& n : v) if (c.sc.inScale (n.pitch)) ++inSc;
    const double inRatio = (double) inSc / v.size();
    add (inRatio >= 0.9 ? 1.0 : inRatio, 1.5);
    if (inRatio < 0.85) minus.add (RU ("много нот вне лада"));

    // 2. скачки и их компенсация
    int big = 0, recovered = 0, steps = 0;
    for (size_t i = 1; i < v.size(); ++i)
    {
        const int d = v[i].pitch - v[i - 1].pitch;
        if (std::abs (d) <= 2) ++steps;
        if (std::abs (d) > 7)
        {
            ++big;
            if (i + 1 < v.size() && (v[i + 1].pitch - v[i].pitch) * d < 0) ++recovered;
        }
    }
    const double nInt = std::max<size_t> (1, v.size() - 1);
    add (1.0 - 2.0 * (big - recovered) / nInt, 1.0);
    if (big > recovered + 1) minus.add (RU ("резкие скачки"));
    else if (steps / nInt > 0.5) plus.add (RU ("плавное движение"));

    // 3. диапазон
    int lo = 127, hi = 0;
    for (auto& n : v) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
    const int range = hi - lo;
    add (range <= 12 ? 1.0 : range <= 19 ? 0.7 : 0.35, 0.7);
    if (range > 19) minus.add (RU ("слишком широкий диапазон"));

    // 4. устойчивое окончание
    const int endRel = (((v.back().pitch - c.sc.root) % 12) + 12) % 12;
    const int third = c.a.minor ? 3 : 4;
    const double endVal = endRel == 0 ? 1.0 : (endRel == third || endRel == 7) ? 0.8 : 0.35;
    add (endVal, 1.0);
    if (endRel == 0) plus.add (RU ("завершается на тонике"));
    else if (endVal < 0.5) minus.add (RU ("конец звучит незавершённо"));

    // 5. плотность под жанр
    const double dens = v.size() / std::max (1.0, c.L);
    const double dScore = std::exp (-std::abs (std::log (std::max (0.05, dens) / c.g.density)));
    add (dScore, 1.0);
    if (dScore > 0.8) plus.add (RU ("плотность в духе жанра"));
    else if (dens > c.g.density * 1.8) minus.add (RU ("слишком много нот для жанра"));
    else if (dens < c.g.density * 0.5) minus.add (RU ("мало нот для жанра"));

    // 6. синкопы под жанр
    int weak = 0;
    for (auto& n : v) { const double f = n.start - std::floor (n.start); if (f > 0.05 && f < 0.95) ++weak; }
    const double sync = (double) weak / v.size();
    add (1.0 - 2.0 * std::abs (sync - c.g.sync), 0.7);
    if (std::abs (sync - c.g.sync) < 0.15) plus.add (RU ("ритм в духе жанра"));

    // 7. повторяемость мотива (запоминаемость)
    if (c.a.bars >= 2)
    {
        auto onsets = [&] (int bar)
        {
            std::set<int> s;
            for (auto& n : v)
                if (n.start >= bar * c.bpb && n.start < (bar + 1) * c.bpb)
                    s.insert ((int) std::lround ((n.start - bar * c.bpb) * 4));
            return s;
        };
        const auto first = onsets (0);
        double sim = 0;
        for (int b = 1; b < c.a.bars; ++b)
        {
            const auto o = onsets (b);
            std::vector<int> inter;
            std::set_intersection (first.begin(), first.end(), o.begin(), o.end(), std::back_inserter (inter));
            const size_t uni = first.size() + o.size() - inter.size();
            sim += uni ? (double) inter.size() / uni : 1.0;
        }
        sim /= (c.a.bars - 1);
        add (sim >= 0.35 && sim <= 0.85 ? 1.0 : sim > 0.85 ? 0.75 : 0.4 + sim, 0.8);
        if (sim >= 0.35 && sim <= 0.85) plus.add (RU ("мотив повторяется с вариацией"));
        else if (sim < 0.2) minus.add (RU ("нет повторяющегося мотива"));
    }

    // 8. новизна относительно оригинала
    std::set<std::pair<int, int>> so, sv;
    for (auto& n : orig) so.insert ({ n.pitch, (int) std::lround (n.start * 4) });
    for (auto& n : v) sv.insert ({ n.pitch, (int) std::lround (n.start * 4) });
    std::vector<std::pair<int, int>> inter;
    std::set_intersection (so.begin(), so.end(), sv.begin(), sv.end(), std::back_inserter (inter));
    const double same = (double) inter.size() / std::max<size_t> (1, so.size() + sv.size() - inter.size());
    add (same > 0.92 ? 0.2 : 1.0, 0.8);
    if (same > 0.92) minus.add (RU ("почти не отличается от оригинала"));

    juce::String why;
    if (! plus.isEmpty()) why << "+ " << plus.joinIntoString (", ");
    if (! minus.isEmpty()) why << (why.isEmpty() ? "" : "; ") << "- " << minus.joinIntoString (", ");
    return { wsum > 0 ? sum / wsum : 0.0, why };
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

int genreFamily (int genre) { return genreAt (genre).family; }
juce::String randomRhythm (int genre, juce::Random& r) { return pick (r, genreAt (genre).rhythms); }
double genreDensity (int genre) { return genreAt (genre).density; }
juce::String randomTip (int genre, juce::Random& r) { return pick (r, genreAt (genre).tips); }

double judgeNotes (const NoteList& notes, const NoteList& original, const Analysis& a, int genre, juce::String& why)
{
    juce::Random r (1);
    Ctx c { original, a, genreAt (genre), r, Scale { a.keyRoot, a.scale }, a.lengthBeats, a.beatsPerBar };
    auto v = judge (notes, original, c);
    why = v.why;
    return juce::jlimit (0.05, 1.0, (v.score - 0.55) / 0.45);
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

    const Genre& g = genreAt (genre);
    using Fn = std::optional<Variant> (*) (Ctx&);
    // жанры, где приём особенно уместен (биты: 0 поп, 1 EDM, 2 DnB, 3 Deep, 4 Tropical, 5 рок)
    struct Tech { Fn fn; const char* source; int genres; };
    static const Tech techs[] = {
        { simplify,       "Минимализм: меньше нот — сильнее хук (EDMProd, Loop Trap)", 0b011110 },
        { mergeRepeats,   "Упрощение ритма", 0b001100 },
        { breathe,        "Паузы между фразами (поп-топлайн)", 0b000001 },
        { passing,        "Проходящие ноты (теория мелодии)", 0b100001 },
        { thirds,         "Гармонизация терцией", 0b110001 },
        { genreRhythm,    "Типовые ритмы жанра (3+3+2, офбиты)", 0b111111 },
        { questionAnswer, "Вопрос — ответ (поп-songwriting)", 0b000001 },
        { sequence,       "Секвенция (теория мелодии)", 0b100011 },
        { climax,         "Кульминация в конце фразы", 0b000011 },
        { syncopate,      "Синкопа-«подталкивание»", 0b011011 },
        { pentaHook,      "Пентатоника (Splice: Tropical House)", 0b110000 },
        { inversion,      "Обращение мотива (теория мелодии)", 0b000000 },
        { arpeggio,       "Мелодия из аккорда + арпеджио (MusicRadar)", 0b010110 },
        { chop,           "Плаки-повторы (EDM/Tropical)", 0b010010 },
        { callResponse,   "Call & response (EDMProd)", 0b111111 },
        { oneNoteHook,    "Rhythm before pitch (MusicRadar, 16 hook tips)", 0b001010 },
        { spacing,        "Note spacing (MusicRadar, 16 hook tips)", 0b010011 },
        { chordTones,     "Chord-based melody (MusicRadar, 16 hook tips)", 0b010011 },
        { repeatVaryEnd,  "Повтор + изменённый конец (Max Martin, рок-риффы 3+1)", 0b100011 },
        { phraseSymmetry, "Melodic math — симметрия фраз (Max Martin)", 0b000011 },
        { stutter,        "Stutter (MusicRadar, EDM-билдапы)", 0b000010 },
        { offbeat,        "Офбит-стабы (EDMProd: Classic Deep House)", 0b011000 },
        { halfTime,       "Half-time (EDMProd: Liquid DnB)", 0b000100 },
        { blueNote,       "Блюзовая нота (рок/блюз)", 0b100000 },
        { leapRecovery,   "Компенсация скачка (теория мелодии)", 0b000000 },
    };

    int ti = 0;
    for (auto& t : techs)
    {
        std::optional<Variant> best;
        // несколько попыток со случайными параметрами — критик выбирает лучшую
        for (int attempt = 0; attempt < 4; ++attempt)
        {
            juce::Random r (seed * 7919 + ti * 104729 + attempt * 31 + 1);
            Ctx c { melody, a, g, r, Scale { a.keyRoot, a.scale }, a.lengthBeats, a.beatsPerBar };
            auto v = t.fn (c);
            if (! v) break;
            Analyzer::fitLength (v->notes, c.L, c.bpb, true);
            Analyzer::foldOctaves (v->notes, a.octaveLimit, a.center);
            tidy (v->notes, c.L);
            v->lengthBeats = c.L;
            if (v->notes.empty()) continue;
            auto verdict = judge (v->notes, melody, c);
            v->score = verdict.score + (((t.genres >> g.family) & 1) ? 0.06 : 0.0);
            v->why = verdict.why;
            v->source = RU (t.source);
            v->tip = pick (r, g.tips);
            if (! best || v->score > best->score) best = std::move (v);
        }
        if (best) out.push_back (std::move (*best));
        ++ti;
    }

    std::stable_sort (out.begin(), out.end(), [] (const Variant& x, const Variant& y) { return x.score > y.score; });
    // растягиваем шкалу, чтобы разница между вариантами была заметна
    for (auto& v : out) v.score = juce::jlimit (0.05, 1.0, (v.score - 0.55) / 0.45);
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
    if (genreAt (genre).family == 2 && a.valid && a.density > 1.5)
        s << RU (". Совет: в этом жанре сыграй мелодию полутемпом (ноты вдвое длиннее).");
    return s;
}
}
