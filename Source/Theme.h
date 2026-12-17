#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// Тема «железо»: светлая крашеная панель, чёрные ручки, тёмные экраны с оранжевой графикой. Шрифт Inter (OFL).
namespace Theme
{
    inline juce::Colour bg, bgTop, bgBottom, card, cardBorder, field, fieldHover, panel, screen;
    inline juce::Colour accent, accentSoft, accentText, text, dim, faint;
    inline juce::Colour chordTop, chordBottom, removeCol, addCol, moveCol, newCol;
    inline juce::Colour ink, inkDim;      // надписи на светлой панели (text/dim — на тёмных экранах)
    // цвета модулей: одна оранжевая семья, как на железе
    inline const juce::Colour voiceCol (0xffff6a1f), harmonyCol (0xffe0561f), chordCol (0xffff7a2e),
                              ideasCol (0xffff9a1f), soundCol (0xffee5a24), recCol (0xffe8322a);
    inline bool dark = true;

    inline void apply (bool = true)
    {
        dark = true;
        // небесно-голубой градиент панели
        bg = juce::Colour (0xffcfe7fa);
        bgTop = juce::Colour (0xffeef8ff);
        bgBottom = juce::Colour (0xffa9d3f3);
        card = juce::Colour (0xffe3f1fc);
        cardBorder = juce::Colour (0xff9fb9d0);
        field = juce::Colour (0xffeaf3fb);
        fieldHover = juce::Colour (0xfff6fbff);
        panel = juce::Colour (0xff1e1d1b);      // экран piano roll
        screen = juce::Colour (0xff1a1917);     // экраны: списки, дисплеи
        accent = juce::Colour (0xffff6a1f);
        accentSoft = juce::Colour (0xff4a2a19);
        accentText = juce::Colours::white;
        text = juce::Colour (0xfff3ece2);       // на тёмном экране
        dim = juce::Colour (0xffa59c90);
        faint = juce::Colour (0xff5a554e);
        ink = juce::Colour (0xff1b2430);        // на светлой панели
        inkDim = juce::Colour (0xff566a7e);
        chordTop = juce::Colour (0xff2b2a27);
        chordBottom = juce::Colour (0xff232220);
        removeCol = juce::Colour (0xffff5a4e);
        addCol = juce::Colour (0xff8fd18a);
        moveCol = accent;
        newCol = juce::Colour (0xffffc477);
    }

    // ---- шрифты ----
    inline juce::Typeface::Ptr regular()
    {
        static auto t = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize);
        return t;
    }
    inline juce::Typeface::Ptr medium()
    {
        static auto t = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize);
        return t;
    }
    inline juce::Typeface::Ptr semibold()
    {
        static auto t = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize);
        return t;
    }
    inline juce::Font font (float h)     { return juce::Font (juce::FontOptions (regular()).withHeight (h)); }
    inline juce::Font fontMed (float h)  { return juce::Font (juce::FontOptions (medium()).withHeight (h)); }
    inline juce::Font fontBold (float h) { return juce::Font (juce::FontOptions (semibold()).withHeight (h)); }
    inline juce::Font fontCaps (float h) { return fontBold (h).withExtraKerningFactor (0.12f); }

    // ---- панели ----
    // Текстура шлифованного металла: тонкие горизонтальные риски (белые/чёрные с малой прозрачностью), бесшовная по X
    inline juce::Image makeBrushed()
    {
        const int W = 512, H = 256;
        juce::Image im (juce::Image::ARGB, W, H, true);
        juce::Random r (11);
        const float twoPi = juce::MathConstants<float>::twoPi;
        for (int y = 0; y < H; ++y)
        {
            const float row = r.nextFloat() * 2.0f - 1.0f;
            float f[3], ph[3], a[3];
            for (int k = 0; k < 3; ++k) { f[k] = (float) (1 + r.nextInt (24)); ph[k] = r.nextFloat() * twoPi; a[k] = 0.3f + r.nextFloat() * 0.5f; }
            for (int x = 0; x < W; ++x)
            {
                float v = row * 0.8f + (r.nextFloat() - 0.5f) * 0.35f;
                for (int k = 0; k < 3; ++k) v += a[k] * 0.5f * std::sin (twoPi * f[k] * (float) x / (float) W + ph[k]);
                const float al = juce::jlimit (0.0f, 0.085f, std::abs (v) * 0.045f);
                im.setPixelAt (x, y, (v > 0.0f ? juce::Colours::white : juce::Colour (0xff20384c)).withAlpha (al));
            }
        }
        return im;
    }

    // Винт: хромированная шляпка со шлицем
    inline void drawScrew (juce::Graphics& g, juce::Point<float> c, float d, float angle)
    {
        auto sc = juce::Rectangle<float> (d, d).withCentre (c);
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillEllipse (sc.translated (0.0f, 0.8f).expanded (0.6f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffffff), sc.getX(), sc.getY(),
                                                 juce::Colour (0xff7f95a8), sc.getRight(), sc.getBottom(), false));
        g.fillEllipse (sc);
        g.setColour (juce::Colour (0xff5a6d7e).withAlpha (0.8f));
        g.drawEllipse (sc, 0.6f);
        const float rr = d * 0.34f, dx = rr * std::cos (angle), dy = rr * std::sin (angle);
        g.setColour (juce::Colour (0xff42546a));
        g.drawLine (c.x - dx, c.y - dy, c.x + dx, c.y + dy, juce::jmax (1.0f, d * 0.16f));
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawLine (c.x - dx, c.y - dy + 0.7f, c.x + dx, c.y + dy + 0.7f, 0.5f);
    }

    // Металлическая пластина: выпуклая, с фаской, шлифовкой и винтами по углам
    inline void drawCard (juce::Graphics& g, juce::Rectangle<float> r, float radius = 10.0f, const juce::Image* tex = nullptr, bool screws = true)
    {
        juce::Path p;
        p.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colour (0xff1f3a52).withAlpha (0.32f), 10, { 0, 3 }).drawForPath (g, p);
        juce::ColourGradient body (juce::Colour (0xfff6fbff), r.getX(), r.getY(), juce::Colour (0xffbcd7ed), r.getX(), r.getBottom(), false);
        body.addColour (0.42, juce::Colour (0xffe2effa));
        body.addColour (0.55, juce::Colour (0xffd3e6f6));
        g.setGradientFill (body);
        g.fillPath (p);
        if (tex != nullptr && tex->isValid())
        {
            g.saveState();
            g.reduceClipRegion (p);
            g.setTiledImageFill (*tex, (int) r.getX() * 3, (int) r.getY() * 7, 1.0f);
            g.fillRect (r);
            g.restoreState();
        }
        // блик по диагонали — металл отражает свет
        {
            g.saveState();
            g.reduceClipRegion (p);
            juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.0f), r.getX(), r.getY(),
                                        juce::Colours::white.withAlpha (0.0f), r.getRight(), r.getBottom(), false);
            sheen.addColour (0.30, juce::Colours::white.withAlpha (0.0f));
            sheen.addColour (0.40, juce::Colours::white.withAlpha (0.28f));
            sheen.addColour (0.52, juce::Colours::white.withAlpha (0.0f));
            g.setGradientFill (sheen);
            g.fillRect (r);
            g.restoreState();
        }
        // фаска: светлая сверху-слева, тёмная снизу-справа
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.95f), r.getX(), r.getY(),
                                                 juce::Colour (0xff4f6d86).withAlpha (0.55f), r.getRight(), r.getBottom(), false));
        g.strokePath (p, juce::PathStrokeType (1.4f));
        juce::Path inner; inner.addRoundedRectangle (r.reduced (2.0f), juce::jmax (1.0f, radius - 2.0f));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.strokePath (inner, juce::PathStrokeType (0.8f));
        if (screws && r.getWidth() > 60.0f && r.getHeight() > 60.0f)
        {
            const float o = 6.5f;
            const float ang[] = { 0.6f, 2.1f, 1.2f, 2.7f };
            const juce::Point<float> pts[] = { { r.getX() + o, r.getY() + o }, { r.getRight() - o, r.getY() + o },
                                               { r.getX() + o, r.getBottom() - o }, { r.getRight() - o, r.getBottom() - o } };
            for (int i = 0; i < 4; ++i) drawScrew (g, pts[i], 6.5f, ang[i]);
        }
    }

    // ---- украшения корпуса ----
    inline void drawArrowRow (juce::Graphics& g, float x, float cy, int n, bool right, juce::Colour c, float size = 7.0f)
    {
        for (int i = 0; i < n; ++i)
        {
            const float px = x + (float) i * (size + 2.0f);
            juce::Path t;
            if (right) t.addTriangle (px, cy - size * 0.5f, px, cy + size * 0.5f, px + size * 0.8f, cy);
            else       t.addTriangle (px + size * 0.8f, cy - size * 0.5f, px + size * 0.8f, cy + size * 0.5f, px, cy);
            g.setColour (c);
            g.fillPath (t);
        }
    }
    inline void drawDotGrid (juce::Graphics& g, float x, float y, int cols, int rows, juce::Colour c, float step = 6.0f)
    {
        g.setColour (c);
        for (int i = 0; i < cols; ++i)
            for (int j = 0; j < rows; ++j)
                g.fillEllipse (x + (float) i * step, y + (float) j * step, 2.2f, 2.2f);
    }
    inline void drawStar (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col)
    {
        juce::Path p;
        p.startNewSubPath (c.x, c.y - r);
        p.quadraticTo (c.x, c.y, c.x + r, c.y);
        p.quadraticTo (c.x, c.y, c.x, c.y + r);
        p.quadraticTo (c.x, c.y, c.x - r, c.y);
        p.quadraticTo (c.x, c.y, c.x, c.y - r);
        p.closeSubPath();
        g.setColour (col);
        g.fillPath (p);
    }
    inline void drawCross (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col)
    {
        g.setColour (col);
        g.drawLine (c.x - r, c.y - r, c.x + r, c.y + r, 2.0f);
        g.drawLine (c.x - r, c.y + r, c.x + r, c.y - r, 2.0f);
    }

    // Значок «питание» (кружок с чёрточкой)
    inline void drawPower (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool on)
    {
        const auto cx = r.getCentreX(), cy = r.getCentreY(), rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.38f;
        juce::Path arc;
        arc.addCentredArc (cx, cy, rad, rad, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
        if (on)
        {
            g.setColour (c.withAlpha (0.35f));
            g.strokePath (arc, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (on ? c : inkDim.withAlpha (0.6f));
        g.strokePath (arc, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (cx, cy - rad - 1.0f, cx, cy - rad * 0.2f, 1.7f);
    }

    // Модуль: карточка + заголовок с «питанием» и названием цветом модуля
    // led: 1 — светодиод, 0 — ничего (только надпись), 2 — место под кнопку питания (рисует сама кнопка)
    inline void drawModule (juce::Graphics& g, juce::Rectangle<int> ri, const juce::String& title, juce::Colour c, const juce::Image* tex = nullptr, bool arrows = true, int ledMode = 1)
    {
        auto r = ri.toFloat();
        drawCard (g, r, 10.0f, tex);
        auto head = r.removeFromTop (30.0f).reduced (14.0f, 0.0f);
        if (ledMode == 2) head.removeFromLeft (26.0f);   // место под кнопку питания
        if (ledMode == 1)
        {
        // светодиод
        auto led = head.removeFromLeft (10.0f).withSizeKeepingCentre (7.0f, 7.0f);
        juce::Path lp; lp.addEllipse (led.expanded (2.0f));
        juce::DropShadow (c.withAlpha (0.8f), 8, {}).drawForPath (g, lp);
        g.setColour (c);
        g.fillEllipse (led);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.fillEllipse (led.reduced (2.2f).translated (-0.6f, -0.6f));
        head.removeFromLeft (8.0f);
        }
        g.setColour (ink);
        g.setFont (fontCaps (12.0f));
        g.drawText (title.toUpperCase(), head, juce::Justification::centredLeft, false);
        // три оранжевых стрелки справа — как маркировка на корпусе (если есть место)
        for (int i = 0; i < (arrows && r.getWidth() > 130.0f ? 3 : 0); ++i)
        {
            const float x = head.getRight() - 6.0f - (float) i * 9.0f, y = head.getCentreY();
            juce::Path t; t.addTriangle (x - 3.5f, y + 3.0f, x + 3.5f, y + 3.0f, x, y - 3.0f);
            g.setColour (c.withAlpha (1.0f - (float) i * 0.25f));
            g.fillPath (t);
        }
        // гравированная линия под заголовком
        g.setColour (juce::Colours::black.withAlpha (0.13f));
        g.fillRect (r.getX() + 10.0f, r.getY(), r.getWidth() - 20.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.fillRect (r.getX() + 10.0f, r.getY() + 1.0f, r.getWidth() - 20.0f, 1.0f);
    }

    // Экран (тёмное углубление)
    inline void drawScreen (juce::Graphics& g, juce::Rectangle<float> r, float radius = 6.0f)
    {
        // светлая фаска вокруг, как утопленное стекло в корпусе
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawRoundedRectangle (r.expanded (1.0f).translated (0.0f, 0.6f), radius + 1.0f, 1.0f);
        g.setColour (screen);
        g.fillRoundedRectangle (r, radius);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), r.getX(), r.getY(),
                                                 juce::Colours::transparentBlack, r.getX(), r.getY() + 8.0f, false));
        g.fillRoundedRectangle (r.withHeight (juce::jmin (10.0f, r.getHeight())), radius);
        g.setColour (juce::Colour (0xff0d0c0b));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    // Свойства компонентов: "style" (primary / ghost / rec), "icon" (play/stop/plus/minus/rec/left/right), "colour"
    inline void setStyle (juce::Component& c, const char* style) { c.getProperties().set ("style", style); }
    inline void setIcon (juce::Component& c, const char* icon)   { c.getProperties().set ("icon", icon); }
    inline void setColour (juce::Component& c, juce::Colour col) { c.getProperties().set ("colour", (juce::int64) col.getARGB()); }
    inline juce::Colour colourOf (const juce::Component& c, juce::Colour def)
    {
        const auto v = c.getProperties()["colour"];
        return v.isVoid() ? def : juce::Colour ((juce::uint32) (juce::int64) v);
    }

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel() { refresh(); }

        void refresh()
        {
            setColourScheme ({ bg, card, card, cardBorder, text, accent, accentText, accent, text });
            setColour (juce::TextButton::buttonColourId, field);
            setColour (juce::TextButton::textColourOffId, ink);
            setColour (juce::ComboBox::backgroundColourId, screen);
            setColour (juce::ComboBox::textColourId, text);
            setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
            setColour (juce::ComboBox::arrowColourId, accent);
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff22211f));
            setColour (juce::PopupMenu::textColourId, text);
            setColour (juce::PopupMenu::headerTextColourId, dim);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, accentSoft);
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
            setColour (juce::ToggleButton::textColourId, ink);
            setColour (juce::Label::textColourId, ink);
            setColour (juce::Slider::textBoxTextColourId, inkDim);
            setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff2a2825));
            setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
            setColour (juce::TooltipWindow::outlineColourId, juce::Colours::transparentBlack);
            setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
            setColour (juce::ScrollBar::thumbColourId, faint);
            setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
            setColour (juce::TextEditor::textColourId, text);
            setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
            setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
            setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.3f));
            setColour (juce::CaretComponent::caretColourId, accent);
            setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff262422));
            setColour (juce::AlertWindow::textColourId, text);
            setColour (juce::AlertWindow::outlineColourId, cardBorder);
            setColour (juce::ResizableWindow::backgroundColourId, juce::Colour (0xff262422));
        }

        juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
        {
            if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName()
                || f.getTypefaceName() == "<Sans-Serif>" || f.getTypefaceName().isEmpty())
                return f.isBold() ? semibold() : regular();
            return juce::LookAndFeel_V4::getTypefaceForFont (f);
        }

        // ---- кнопки: «металлические» клавиши; primary — подсвечены цветом модуля ----
        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (1.0f);
            const auto style = b.getProperties()["style"].toString();
            const auto c = colourOf (b, accent);
            if (style == "rec")
            {
                const bool on = b.getToggleState();
                const float d = juce::jmin (r.getWidth(), r.getHeight());
                auto cr = r.withSizeKeepingCentre (d, d);
                juce::Path p; p.addEllipse (cr);
                juce::DropShadow (juce::Colours::black.withAlpha (0.4f), 10, { 0, 3 }).drawForPath (g, p);
                // хромированный обод
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffffff), cr.getX(), cr.getY(),
                                                         juce::Colour (0xff7d766c), cr.getRight(), cr.getBottom(), false));
                g.fillEllipse (cr);
                // оранжевое тело с кольцами
                auto ob = cr.reduced (d * 0.07f);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffa45c), ob.getX(), ob.getY(),
                                                         juce::Colour (0xffd9480f), ob.getRight(), ob.getBottom(), false));
                g.fillEllipse (ob);
                for (int k = 1; k <= 3; ++k)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.10f));
                    g.drawEllipse (ob.reduced (d * 0.045f * (float) k), 1.0f);
                }
                if (over) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillEllipse (ob); }
                auto dot = cr.reduced (d * (on ? 0.29f : 0.32f));
                g.setColour (juce::Colour (0xff1a1917));
                g.fillEllipse (dot.expanded (d * 0.035f));
                if (on)
                {
                    juce::Path gp; gp.addEllipse (dot.expanded (3.0f));
                    juce::DropShadow (recCol.withAlpha (0.9f), 16, {}).drawForPath (g, gp);
                }
                g.setColour (on ? recCol : (over ? recCol.withAlpha (0.8f) : recCol.withAlpha (0.6f)));
                g.fillEllipse (dot);
                return;
            }
            if (style == "foot")
            {
                // металлическая кнопка-футсвич: хромированная, с насечкой
                juce::Path p; p.addRoundedRectangle (r, r.getHeight() * 0.5f);
                juce::DropShadow (juce::Colours::black.withAlpha (0.4f), 6, { 0, 2 }).drawForPath (g, p);
                g.setGradientFill (juce::ColourGradient (down ? juce::Colour (0xffb8b1a7) : juce::Colour (0xfffdfcfb), r.getX(), r.getY(),
                                                         juce::Colour (0xff8d867c), r.getX(), r.getBottom(), false));
                g.fillPath (p);
                g.saveState();
                g.reduceClipRegion (p);
                g.setColour (juce::Colours::black.withAlpha (0.06f));
                for (float xx = r.getX() - r.getHeight(); xx < r.getRight(); xx += 4.0f)
                    g.drawLine (xx, r.getBottom(), xx + r.getHeight(), r.getY(), 1.0f);
                g.restoreState();
                g.setColour (juce::Colour (0xff6e675e));
                g.strokePath (p, juce::PathStrokeType (1.0f));
                return;
            }
            const float rad = 5.0f;
            juce::Path p; p.addRoundedRectangle (r, rad);
            if (style == "primary")
            {
                auto fill = c;
                if (down) fill = fill.darker (0.2f); else if (over) fill = fill.brighter (0.08f);
                juce::DropShadow (c.darker (0.4f).withAlpha (0.45f), 8, { 0, 2 }).drawForPath (g, p);
                g.setGradientFill (juce::ColourGradient (fill.brighter (0.18f), r.getX(), r.getY(), fill.darker (0.12f), r.getX(), r.getBottom(), false));
                g.fillPath (p);
                g.setColour (juce::Colours::white.withAlpha (down ? 0.1f : 0.35f));
                g.drawLine (r.getX() + rad, r.getY() + 1.0f, r.getRight() - rad, r.getY() + 1.0f, 1.0f);
                g.setColour (c.darker (0.45f));
            }
            else if (style == "dark")
            {
                const auto top = down ? juce::Colour (0xff141312) : (over ? juce::Colour (0xff3a3835) : juce::Colour (0xff2e2c2a));
                juce::DropShadow (juce::Colours::black.withAlpha (0.35f), 6, { 0, 2 }).drawForPath (g, p);
                g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), juce::Colour (0xff161514), r.getX(), r.getBottom(), false));
                g.fillPath (p);
                g.setColour (juce::Colours::white.withAlpha (down ? 0.03f : 0.12f));
                g.drawLine (r.getX() + rad, r.getY() + 1.0f, r.getRight() - rad, r.getY() + 1.0f, 1.0f);
                g.setColour (juce::Colours::black);
            }
            else
            {
                // светлая клавиша, как на корпусе
                // шлифованный алюминий: светлый верх, тёмная полоса посередине, отражение снизу
                const auto top = down ? juce::Colour (0xffc9dbea) : (over ? juce::Colour (0xffffffff) : juce::Colour (0xfffafdff));
                const auto bot = down ? juce::Colour (0xffdbe8f3) : (over ? juce::Colour (0xffeaf3fa) : juce::Colour (0xffe3eef8));
                if (! down) juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 5, { 0, 2 }).drawForPath (g, p);
                juce::ColourGradient mg (top, r.getX(), r.getY(), bot, r.getX(), r.getBottom(), false);
                mg.addColour (0.46, down ? juce::Colour (0xffbfd3e4) : juce::Colour (0xffe1ecf6));
                mg.addColour (0.54, down ? juce::Colour (0xffb3c9dc) : juce::Colour (0xffc9dbea));
                g.setGradientFill (mg);
                g.fillPath (p);
                g.saveState();
                g.reduceClipRegion (p);
                g.setColour (juce::Colours::white.withAlpha (0.18f));
                for (float yy = r.getY() + 2.0f; yy < r.getBottom(); yy += 2.0f) g.fillRect (r.getX(), yy, r.getWidth(), 0.5f);
                g.restoreState();
                g.setColour (juce::Colours::white.withAlpha (down ? 0.2f : 0.95f));
                g.drawLine (r.getX() + rad, r.getY() + 1.0f, r.getRight() - rad, r.getY() + 1.0f, 1.0f);
                g.setColour (juce::Colour (0xff8ea6bc));
            }
            g.strokePath (p, juce::PathStrokeType (1.0f));
        }

        juce::Font getTextButtonFont (juce::TextButton&, int h) override { return fontMed (juce::jmin (13.0f, h * 0.46f)); }

        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
        {
            const auto style = b.getProperties()["style"].toString();
            if (style == "rec") return;
            const auto icon = b.getProperties()["icon"].toString();
            const auto mc = colourOf (b, accent);
            juce::Colour c = style == "primary" ? juce::Colours::white : (style == "dark" ? juce::Colour (0xfff3ece2) : ink);
            if (style == "foot") c = ink;
            if (! b.isEnabled()) c = c.withMultipliedAlpha (0.45f);
            auto r = b.getLocalBounds().toFloat().reduced (6.0f, 0.0f);
            auto f = getTextButtonFont (b, b.getHeight());
            g.setFont (f);
            const auto txt = b.getButtonText();
            const float tw = txt.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (f, txt);
            const float iconW = icon.isEmpty() ? 0.0f : (txt.isEmpty() ? (icon == "win" ? 11.0f : icon == "shuffle" ? 14.0f : 10.0f) : 16.0f);
            float x = r.getCentreX() - (tw + iconW) * 0.5f;
            const float cy = r.getCentreY();
            if (icon.isNotEmpty())
            {
                g.setColour (style == "primary" ? c : (icon == "play" || icon == "stop" || icon == "pause" || icon == "plus" || icon == "shuffle" ? mc : c));
                juce::Path p;
                if (icon == "play")       p.addTriangle (x, cy - 5.0f, x, cy + 5.0f, x + 8.5f, cy);
                else if (icon == "stop")  p.addRoundedRectangle (x, cy - 4.5f, 9.0f, 9.0f, 1.5f);
                else if (icon == "pause") { p.addRoundedRectangle (x, cy - 5.0f, 3.2f, 10.0f, 1.0f); p.addRoundedRectangle (x + 5.5f, cy - 5.0f, 3.2f, 10.0f, 1.0f); }
                else if (icon == "shuffle")
                {
                    juce::Path a;
                    a.startNewSubPath (x - 2.0f, cy + 4.0f); a.cubicTo (x + 4.0f, cy + 4.0f, x + 5.0f, cy - 4.0f, x + 11.0f, cy - 4.0f);
                    a.startNewSubPath (x - 2.0f, cy - 4.0f); a.cubicTo (x + 4.0f, cy - 4.0f, x + 5.0f, cy + 4.0f, x + 11.0f, cy + 4.0f);
                    g.strokePath (a, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    p.addTriangle (x + 10.0f, cy - 7.0f, x + 14.0f, cy - 4.0f, x + 10.0f, cy - 1.0f);
                    p.addTriangle (x + 10.0f, cy + 1.0f, x + 14.0f, cy + 4.0f, x + 10.0f, cy + 7.0f);
                }
                else if (icon == "plus")  { p.addRectangle (x, cy - 1.0f, 10.0f, 2.0f); p.addRectangle (x + 4.0f, cy - 5.0f, 2.0f, 10.0f); }
                else if (icon == "minus") p.addRectangle (x, cy - 1.0f, 10.0f, 2.0f);
                else if (icon == "left")  p.addTriangle (x + 7.0f, cy - 5.0f, x + 7.0f, cy + 5.0f, x + 1.0f, cy);
                else if (icon == "right") p.addTriangle (x + 2.0f, cy - 5.0f, x + 2.0f, cy + 5.0f, x + 8.0f, cy);
                else if (icon == "win")
                {
                    juce::Path w; w.addRoundedRectangle (x, cy - 5.0f, 11.0f, 10.0f, 1.5f);
                    g.strokePath (w, juce::PathStrokeType (1.4f));
                    p.addRectangle (x, cy - 5.0f, 11.0f, 3.0f);
                }
                else if (icon == "mic")
                {
                    p.addRoundedRectangle (x + 2.5f, cy - 6.0f, 5.0f, 8.0f, 2.5f);
                    juce::Path arc; arc.addCentredArc (x + 5.0f, cy - 1.0f, 4.5f, 4.5f, 0.0f, juce::MathConstants<float>::pi * 0.5f,
                                                       juce::MathConstants<float>::pi * 1.5f, true);
                    g.strokePath (arc, juce::PathStrokeType (1.3f));
                    p.addRectangle (x + 4.4f, cy + 3.5f, 1.2f, 2.5f);
                }
                g.fillPath (p);
                x += iconW;
            }
            if (txt.isNotEmpty())
            {
                g.setColour (c);
                g.drawText (txt, juce::Rectangle<float> (x, r.getY(), tw + 2.0f, r.getHeight()), juce::Justification::centredLeft, false);
            }
        }

        // ---- переключатели: светодиод + надпись ----
        void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
        {
            auto r = b.getLocalBounds().toFloat();
            const auto c = colourOf (b, accent);
            const bool on = b.getToggleState();
            if (b.getProperties()["style"].toString() == "power")
            {
                // кнопка питания в шапке модуля: светится цветом модуля, когда включено
                auto pr = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight())).reduced (1.0f);
                juce::Path cp; cp.addEllipse (pr);
                juce::DropShadow (juce::Colours::black.withAlpha (0.28f), 4, { 0, 1 }).drawForPath (g, cp);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbfdff), pr.getX(), pr.getY(), juce::Colour (0xffb9cde0), pr.getX(), pr.getBottom(), false));
                g.fillEllipse (pr);
                g.setColour (juce::Colour (0xff7f97ad));
                g.drawEllipse (pr, 0.8f);
                if (on)
                {
                    juce::Path gp; gp.addEllipse (pr.reduced (3.0f));
                    juce::DropShadow (c.withAlpha (0.55f), 8, {}).drawForPath (g, gp);
                }
                if (over) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillEllipse (pr); }
                drawPower (g, pr.reduced (2.5f), c, on);
                return;
            }
            if (b.getProperties()["style"].toString() == "chip")
            {
                auto cr = r.reduced (1.5f, 1.0f);
                g.setColour (on ? c : (over ? juce::Colour (0xfffafdff) : juce::Colour (0xffeaf3fb)));
                g.fillRoundedRectangle (cr, cr.getHeight() * 0.5f);
                g.setColour (on ? c.darker (0.3f) : juce::Colour (0xff98b0c6));
                g.drawRoundedRectangle (cr, cr.getHeight() * 0.5f, 1.0f);
                g.setColour (on ? juce::Colours::white : ink);
                g.setFont (fontMed (11.0f));
                g.drawText (b.getButtonText(), cr, juce::Justification::centred, false);
                return;
            }
            // маленький тумблер: тёмный паз, металлический рычажок, оранжевый огонёк когда включено
            auto slot = juce::Rectangle<float> (r.getX() + 1.0f, r.getCentreY() - 7.0f, 26.0f, 14.0f);
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.drawRoundedRectangle (slot.translated (0.0f, 0.8f), 7.0f, 1.0f);
            g.setColour (on ? c.darker (0.35f) : juce::Colour (0xff2a2826));
            g.fillRoundedRectangle (slot, 7.0f);
            if (on)
            {
                g.setColour (c.withAlpha (0.9f));
                g.fillRoundedRectangle (slot.reduced (1.5f), 5.5f);
            }
            auto knob = juce::Rectangle<float> (on ? slot.getRight() - 13.0f : slot.getX() + 1.0f, slot.getY() + 1.0f, 12.0f, 12.0f);
            juce::Path kp; kp.addEllipse (knob);
            juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 3, { 0, 1 }).drawForPath (g, kp);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffdfcfa), knob.getX(), knob.getY(),
                                                     juce::Colour (0xffb9b2a8), knob.getX(), knob.getBottom(), false));
            g.fillEllipse (knob);
            g.setColour (on ? ink : (over ? ink.withAlpha (0.85f) : inkDim));
            g.setFont (fontMed (12.5f));
            g.drawText (b.getButtonText(), r.withTrimmedLeft (33.0f), juce::Justification::centredLeft, true);
        }

        // ---- выпадающие списки: «дисплей» ----
        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            juce::Rectangle<float> r (0.0f, 0.0f, (float) w, (float) h);
            drawScreen (g, r.reduced (0.5f), 5.0f);
            if (box.isMouseOver (true))
            {
                g.setColour (juce::Colours::white.withAlpha (0.04f));
                g.fillRoundedRectangle (r.reduced (1.0f), 5.0f);
            }
            juce::Path p;
            const float ax = (float) w - 13.0f, ay = (float) h * 0.5f;
            p.startNewSubPath (ax - 3.5f, ay - 1.5f);
            p.lineTo (ax, ay + 2.0f);
            p.lineTo (ax + 3.5f, ay - 1.5f);
            g.setColour (colourOf (box, accent));
            g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        juce::Font getComboBoxFont (juce::ComboBox& b) override { return fontMed (juce::jmin (12.5f, b.getHeight() * 0.5f)); }
        void positionComboBoxText (juce::ComboBox& box, juce::Label& l) override
        {
            l.setBounds (8, 1, box.getWidth() - 24, box.getHeight() - 2);
            l.setFont (getComboBoxFont (box));
        }

        // ---- меню ----
        juce::Font getPopupMenuFont() override { return font (13.5f); }
        void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
        {
            g.fillAll (juce::Colour (0xff22211f));
            g.setColour (cardBorder);
            g.drawRect (0, 0, w, h);
        }
        void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name) override
        {
            g.setFont (fontCaps (11.0f));
            g.setColour (dim);
            g.drawText (name.toUpperCase(), area.reduced (12, 0).withTrimmedTop (4), juce::Justification::centredLeft, true);
        }

        // ---- ручки: чёрные, с рифлёной юбкой и шкалой точек ----
        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
        {
            const auto c = colourOf (s, accent);
            const float d = (float) juce::jmin (w, h) - 4.0f;
            auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).withSizeKeepingCentre (d, d);
            const float cx = r.getCentreX(), cy = r.getCentreY(), rad = d * 0.5f;
            const float ang = a0 + pos * (a1 - a0);
            // шкала: точки по кругу, пройденные — оранжевые
            const int dots = d > 80.0f ? 21 : 11;
            for (int i = 0; i < dots; ++i)
            {
                const float t = (float) i / (float) (dots - 1);
                const float a = a0 + t * (a1 - a0);
                const float dr = d > 80.0f ? 1.8f : 1.4f;
                g.setColour (t <= pos + 1e-4f ? c : ink.withAlpha (0.35f));
                g.fillEllipse (cx + std::sin (a) * (rad - 2.0f) - dr, cy - std::cos (a) * (rad - 2.0f) - dr, dr * 2.0f, dr * 2.0f);
            }
            // металлический ободок
            auto ring = r.reduced (d * 0.09f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbfaf8), ring.getX(), ring.getY(),
                                                     juce::Colour (0xff8a8379), ring.getRight(), ring.getBottom(), false));
            g.fillEllipse (ring);
            // юбка
            auto body = r.reduced (d * 0.13f);
            juce::Path bp; bp.addEllipse (body);
            juce::DropShadow (juce::Colours::black.withAlpha (0.35f), (int) (d * 0.08f) + 3, { 0, (int) (d * 0.04f) + 1 }).drawForPath (g, bp);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3936), body.getX(), body.getY(),
                                                     juce::Colour (0xff0c0b0b), body.getRight(), body.getBottom(), false));
            g.fillEllipse (body);
            // рифление
            const int ribs = 28;
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            for (int i = 0; i < ribs; ++i)
            {
                const float a = ang + juce::MathConstants<float>::twoPi * (float) i / (float) ribs;
                const float r0 = body.getWidth() * 0.43f, r1 = body.getWidth() * 0.5f - 1.0f;
                g.drawLine (cx + std::sin (a) * r0, cy - std::cos (a) * r0, cx + std::sin (a) * r1, cy - std::cos (a) * r1, 1.0f);
            }
            // верх
            auto cap = body.reduced (body.getWidth() * 0.13f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2f2d2b), cap.getX(), cap.getY(),
                                                     juce::Colour (0xff121110), cap.getX(), cap.getBottom(), false));
            g.fillEllipse (cap);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), cap.getCentreX(), cap.getY(),
                                                     juce::Colours::transparentWhite, cap.getCentreX(), cap.getCentreY(), false));
            g.fillEllipse (cap.reduced (cap.getWidth() * 0.06f));
            g.setColour (juce::Colours::black.withAlpha (0.8f));
            g.drawEllipse (cap, 1.0f);
            // указатель
            const float r0 = cap.getWidth() * 0.18f, r1 = cap.getWidth() * 0.46f;
            g.setColour (juce::Colours::white.withAlpha (0.95f));
            g.drawLine (cx + std::sin (ang) * r0, cy - std::cos (ang) * r0, cx + std::sin (ang) * r1, cy - std::cos (ang) * r1,
                        juce::jmax (2.0f, d * 0.025f));
        }

        // ---- фейдеры (вертикальные) и тонкие горизонтальные ----
        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                               juce::Slider::SliderStyle st, juce::Slider& s) override
        {
            const auto c = colourOf (s, accent);
            if (st == juce::Slider::LinearVertical)
            {
                const float cx = (float) x + (float) w * 0.5f;
                juce::Rectangle<float> groove (cx - 2.0f, (float) y, 4.0f, (float) h);
                g.setColour (juce::Colour (0xff1c1b19));
                g.fillRoundedRectangle (groove, 2.0f);
                g.setColour (c.withAlpha (0.9f));
                g.fillRoundedRectangle (groove.withTop (pos), 2.0f);
                for (int i = 0; i <= 8; ++i)   // риски
                {
                    const float ty = (float) y + (float) h * (float) i / 8.0f;
                    g.setColour (ink.withAlpha (0.35f));
                    g.fillRect (cx - 12.0f, ty, 5.0f, 1.0f);
                    g.fillRect (cx + 7.0f, ty, 5.0f, 1.0f);
                }
                juce::Rectangle<float> capR (cx - 12.0f, pos - 7.0f, 24.0f, 14.0f);
                juce::Path cp; cp.addRoundedRectangle (capR, 3.0f);
                juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 6, { 0, 2 }).drawForPath (g, cp);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3835), capR.getX(), capR.getY(),
                                                         juce::Colour (0xff111010), capR.getX(), capR.getBottom(), false));
                g.fillPath (cp);
                g.setColour (c);
                g.fillRect (capR.getX() + 3.0f, capR.getCentreY() - 0.75f, capR.getWidth() - 6.0f, 1.5f);
                return;
            }
            const float cy = (float) y + (float) h * 0.5f;
            juce::Rectangle<float> track ((float) x + 2.0f, cy - 2.0f, (float) w - 4.0f, 4.0f);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRoundedRectangle (track, 2.0f);
            g.setColour (c);
            g.fillRoundedRectangle (track.withRight (pos), 2.0f);
            const float d = 13.0f;
            juce::Rectangle<float> thumb (pos - d * 0.5f, cy - d * 0.5f, d, d);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff60646d), thumb.getX(), thumb.getY(),
                                                     juce::Colour (0xff2c2f35), thumb.getX(), thumb.getBottom(), false));
            g.fillEllipse (thumb);
            g.setColour (juce::Colours::black.withAlpha (0.7f));
            g.drawEllipse (thumb, 1.0f);
        }
        juce::Label* createSliderTextBox (juce::Slider& s) override
        {
            auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
            l->setFont (fontMed (11.5f));
            l->setColour (juce::Label::textColourId, inkDim);
            l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
            l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
            return l;
        }

        void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                            int thumbStart, int thumbSize, bool over, bool) override
        {
            juce::Rectangle<float> t = vertical ? juce::Rectangle<float> ((float) x + (float) w * 0.5f - 2.0f, (float) thumbStart, 4.0f, (float) thumbSize)
                                                : juce::Rectangle<float> ((float) thumbStart, (float) y + (float) h * 0.5f - 2.0f, (float) thumbSize, 4.0f);
            g.setColour (over ? dim : faint);
            g.fillRoundedRectangle (t, 2.0f);
        }

        void drawTooltip (juce::Graphics& g, const juce::String& txt, int w, int h) override
        {
            g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
            g.fillRoundedRectangle (0, 0, (float) w, (float) h, 5.0f);
            g.setColour (juce::Colours::white);
            g.setFont (font (13.0f));
            g.drawFittedText (txt, juce::Rectangle<int> (w, h).reduced (8, 4), juce::Justification::centredLeft, 4);
        }
        juce::Rectangle<int> getTooltipBounds (const juce::String& txt, juce::Point<int> pos, juce::Rectangle<int> parent) override
        {
            const float tw = juce::GlyphArrangement::getStringWidth (font (13.0f), txt);
            const int w = juce::jmin (320, (int) tw + 20);
            const int h = 10 + (1 + (int) tw / 300) * 17;
            return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                                         pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h)
                       .constrainedWithin (parent);
        }

        juce::Font getAlertWindowMessageFont() override { return font (14.0f); }
        juce::Font getAlertWindowTitleFont() override { return fontBold (16.0f); }
    };
}
