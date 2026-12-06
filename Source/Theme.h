#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// Тема «рэк»: тёмный металл, модули с цветными заголовками, ручки, фейдеры, экраны. Шрифт Inter (OFL).
namespace Theme
{
    inline juce::Colour bg, bgTop, bgBottom, card, cardBorder, field, fieldHover, panel, screen;
    inline juce::Colour accent, accentSoft, accentText, text, dim, faint;
    inline juce::Colour chordTop, chordBottom, removeCol, addCol, moveCol, newCol;
    // цвета модулей
    inline const juce::Colour voiceCol (0xffff7a45), harmonyCol (0xffff4f9a), chordCol (0xff3fa9ff),
                              ideasCol (0xffffc23d), soundCol (0xffa77bff), recCol (0xffff3b3b);
    inline bool dark = true;

    inline void apply (bool = true)
    {
        dark = true;
        bg = juce::Colour (0xff17191d);
        bgTop = juce::Colour (0xff23262c);
        bgBottom = juce::Colour (0xff141619);
        card = juce::Colour (0xff24272d);
        cardBorder = juce::Colour (0xff353941);
        field = juce::Colour (0xff2e3138);
        fieldHover = juce::Colour (0xff383c44);
        panel = juce::Colour (0xff111316);      // экран piano roll / списков
        screen = juce::Colour (0xff0e1013);
        accent = chordCol;
        accentSoft = juce::Colour (0xff1d3550);
        accentText = juce::Colours::white;
        text = juce::Colour (0xffe9ebef);
        dim = juce::Colour (0xff8c929d);
        faint = juce::Colour (0xff4a4f58);
        chordTop = juce::Colour (0xff2b2f37);
        chordBottom = juce::Colour (0xff23262d);
        removeCol = juce::Colour (0xffff6b6b);
        addCol = juce::Colour (0xff3ddc97);
        moveCol = chordCol;
        newCol = soundCol;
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
    inline void drawCard (juce::Graphics& g, juce::Rectangle<float> r, float radius = 10.0f)
    {
        juce::Path p;
        p.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 12, { 0, 3 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d34), r.getX(), r.getY(),
                                                 juce::Colour (0xff1f2227), r.getX(), r.getBottom(), false));
        g.fillPath (p);
        g.setColour (juce::Colours::white.withAlpha (0.06f));   // светлая кромка сверху
        g.drawLine (r.getX() + radius, r.getY() + 0.5f, r.getRight() - radius, r.getY() + 0.5f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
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
        g.setColour (on ? c : faint);
        g.strokePath (arc, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (cx, cy - rad - 1.0f, cx, cy - rad * 0.2f, 1.7f);
    }

    // Модуль: карточка + заголовок с «питанием» и названием цветом модуля
    inline void drawModule (juce::Graphics& g, juce::Rectangle<int> ri, const juce::String& title, juce::Colour c)
    {
        auto r = ri.toFloat();
        drawCard (g, r);
        auto head = r.removeFromTop (30.0f).reduced (10.0f, 0.0f);
        drawPower (g, head.removeFromLeft (18.0f), c, true);
        head.removeFromLeft (6.0f);
        g.setColour (c);
        g.setFont (fontCaps (12.5f));
        g.drawText (title.toUpperCase(), head, juce::Justification::centredLeft, false);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRect (r.getX() + 1.0f, r.getY(), r.getWidth() - 2.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRect (r.getX() + 1.0f, r.getY() + 1.0f, r.getWidth() - 2.0f, 1.0f);
    }

    // Экран (тёмное углубление)
    inline void drawScreen (juce::Graphics& g, juce::Rectangle<float> r, float radius = 6.0f)
    {
        g.setColour (screen);
        g.fillRoundedRectangle (r, radius);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawLine (r.getX() + radius, r.getBottom() - 0.5f, r.getRight() - radius, r.getBottom() - 0.5f, 1.0f);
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
            setColour (juce::TextButton::textColourOffId, text);
            setColour (juce::ComboBox::backgroundColourId, screen);
            setColour (juce::ComboBox::textColourId, text);
            setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
            setColour (juce::ComboBox::arrowColourId, dim);
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff202328));
            setColour (juce::PopupMenu::textColourId, text);
            setColour (juce::PopupMenu::headerTextColourId, dim);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, accentSoft);
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
            setColour (juce::ToggleButton::textColourId, text);
            setColour (juce::Label::textColourId, text);
            setColour (juce::Slider::textBoxTextColourId, dim);
            setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff2c3038));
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
            setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff22252b));
            setColour (juce::AlertWindow::textColourId, text);
            setColour (juce::AlertWindow::outlineColourId, cardBorder);
            setColour (juce::ResizableWindow::backgroundColourId, juce::Colour (0xff22252b));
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
                juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 8, { 0, 2 }).drawForPath (g, p);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3e46), cr.getX(), cr.getY(),
                                                         juce::Colour (0xff1e2126), cr.getX(), cr.getBottom(), false));
                g.fillEllipse (cr);
                g.setColour (juce::Colours::black.withAlpha (0.8f));
                g.drawEllipse (cr.reduced (0.5f), 1.0f);
                auto dot = cr.reduced (d * (on ? 0.27f : 0.3f));
                if (on)
                {
                    juce::Path gp; gp.addEllipse (dot.expanded (3.0f));
                    juce::DropShadow (recCol.withAlpha (0.9f), 16, {}).drawForPath (g, gp);
                }
                g.setColour (on ? recCol : (over ? recCol.withAlpha (0.75f) : recCol.withAlpha (0.55f)));
                g.fillEllipse (dot);
                return;
            }
            const float rad = 5.0f;
            juce::Path p; p.addRoundedRectangle (r, rad);
            if (style == "primary")
            {
                auto fill = c;
                if (down) fill = fill.darker (0.2f); else if (over) fill = fill.brighter (0.1f);
                juce::DropShadow (c.withAlpha (0.35f), 10, {}).drawForPath (g, p);
                g.setGradientFill (juce::ColourGradient (fill.brighter (0.15f), r.getX(), r.getY(), fill.darker (0.15f), r.getX(), r.getBottom(), false));
                g.fillPath (p);
            }
            else
            {
                const auto top = down ? juce::Colour (0xff25282e) : (over ? juce::Colour (0xff40444d) : juce::Colour (0xff383b43));
                const auto bot = down ? juce::Colour (0xff2c2f36) : (over ? juce::Colour (0xff30333a) : juce::Colour (0xff2a2d33));
                juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 4, { 0, 1 }).drawForPath (g, p);
                g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bot, r.getX(), r.getBottom(), false));
                g.fillPath (p);
                g.setColour (juce::Colours::white.withAlpha (down ? 0.02f : 0.07f));
                g.drawLine (r.getX() + rad, r.getY() + 0.7f, r.getRight() - rad, r.getY() + 0.7f, 1.0f);
            }
            g.setColour (juce::Colours::black.withAlpha (0.7f));
            g.strokePath (p, juce::PathStrokeType (1.0f));
        }

        juce::Font getTextButtonFont (juce::TextButton&, int h) override { return fontMed (juce::jmin (13.0f, h * 0.46f)); }

        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
        {
            const auto style = b.getProperties()["style"].toString();
            if (style == "rec") return;
            const auto icon = b.getProperties()["icon"].toString();
            const auto mc = colourOf (b, accent);
            juce::Colour c = style == "primary" ? juce::Colour (0xff101215) : text;
            if (! b.isEnabled()) c = c.withMultipliedAlpha (0.45f);
            auto r = b.getLocalBounds().toFloat().reduced (6.0f, 0.0f);
            auto f = getTextButtonFont (b, b.getHeight());
            g.setFont (f);
            const auto txt = b.getButtonText();
            const float tw = txt.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (f, txt);
            const float iconW = icon.isEmpty() ? 0.0f : (txt.isEmpty() ? (icon == "win" ? 11.0f : 10.0f) : 16.0f);
            float x = r.getCentreX() - (tw + iconW) * 0.5f;
            const float cy = r.getCentreY();
            if (icon.isNotEmpty())
            {
                g.setColour (style == "primary" ? c : (icon == "play" || icon == "stop" ? mc : c));
                juce::Path p;
                if (icon == "play")       p.addTriangle (x, cy - 5.0f, x, cy + 5.0f, x + 8.5f, cy);
                else if (icon == "stop")  p.addRoundedRectangle (x, cy - 4.5f, 9.0f, 9.0f, 1.5f);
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
            if (b.getProperties()["style"].toString() == "chip")
            {
                auto cr = r.reduced (1.5f, 1.0f);
                g.setColour (on ? c.withAlpha (0.22f) : juce::Colour (0xff1a1c20));
                g.fillRoundedRectangle (cr, cr.getHeight() * 0.5f);
                g.setColour (on ? c : (over ? faint.brighter (0.2f) : faint));
                g.drawRoundedRectangle (cr, cr.getHeight() * 0.5f, 1.0f);
                g.setColour (on ? text : dim);
                g.setFont (fontMed (11.0f));
                g.drawText (b.getButtonText(), cr, juce::Justification::centred, false);
                return;
            }
            auto icon = juce::Rectangle<float> (r.getX() + 1.0f, r.getCentreY() - 9.0f, 18.0f, 18.0f);
            drawPower (g, icon, c, on);
            g.setColour (on ? text : (over ? text.withAlpha (0.8f) : dim));
            g.setFont (fontMed (12.5f));
            g.drawText (b.getButtonText(), r.withTrimmedLeft (24.0f), juce::Justification::centredLeft, true);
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
            g.setColour (colourOf (box, dim));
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
            g.fillAll (juce::Colour (0xff202328));
            g.setColour (cardBorder);
            g.drawRect (0, 0, w, h);
        }
        void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name) override
        {
            g.setFont (fontCaps (11.0f));
            g.setColour (dim);
            g.drawText (name.toUpperCase(), area.reduced (12, 0).withTrimmedTop (4), juce::Justification::centredLeft, true);
        }

        // ---- ручки ----
        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
        {
            const auto c = colourOf (s, accent);
            const float d = (float) juce::jmin (w, h) - 4.0f;
            auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).withSizeKeepingCentre (d, d);
            const float cx = r.getCentreX(), cy = r.getCentreY(), rad = d * 0.5f;
            const float ang = a0 + pos * (a1 - a0);
            // дорожка и значение
            juce::Path track; track.addCentredArc (cx, cy, rad - 2.0f, rad - 2.0f, 0.0f, a0, a1, true);
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            juce::Path val; val.addCentredArc (cx, cy, rad - 2.0f, rad - 2.0f, 0.0f, a0, ang, true);
            g.setColour (c.withAlpha (0.3f));
            g.strokePath (val, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (c);
            g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            // корпус
            auto body = r.reduced (d * 0.17f);
            juce::Path bp; bp.addEllipse (body);
            juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 8, { 0, 3 }).drawForPath (g, bp);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4e57), body.getX(), body.getY(),
                                                     juce::Colour (0xff1c1e23), body.getRight(), body.getBottom(), false));
            g.fillEllipse (body);
            auto cap = body.reduced (body.getWidth() * 0.09f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3e46), cap.getX(), cap.getY(),
                                                     juce::Colour (0xff25282e), cap.getX(), cap.getBottom(), false));
            g.fillEllipse (cap);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.drawEllipse (cap.reduced (0.5f), 1.0f);
            // указатель
            const float r0 = cap.getWidth() * 0.12f, r1 = cap.getWidth() * 0.44f;
            g.setColour (juce::Colours::white.withAlpha (0.92f));
            g.drawLine (cx + std::sin (ang) * r0, cy - std::cos (ang) * r0, cx + std::sin (ang) * r1, cy - std::cos (ang) * r1, 2.2f);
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
                g.setColour (juce::Colours::black.withAlpha (0.7f));
                g.fillRoundedRectangle (groove, 2.0f);
                g.setColour (c.withAlpha (0.85f));
                g.fillRoundedRectangle (groove.withTop (pos), 2.0f);
                for (int i = 0; i <= 8; ++i)   // риски
                {
                    const float ty = (float) y + (float) h * (float) i / 8.0f;
                    g.setColour (juce::Colours::white.withAlpha (0.12f));
                    g.fillRect (cx - 12.0f, ty, 5.0f, 1.0f);
                    g.fillRect (cx + 7.0f, ty, 5.0f, 1.0f);
                }
                juce::Rectangle<float> capR (cx - 12.0f, pos - 7.0f, 24.0f, 14.0f);
                juce::Path cp; cp.addRoundedRectangle (capR, 3.0f);
                juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 6, { 0, 2 }).drawForPath (g, cp);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a5e67), capR.getX(), capR.getY(),
                                                         juce::Colour (0xff2c2f35), capR.getX(), capR.getBottom(), false));
                g.fillPath (cp);
                g.setColour (juce::Colours::white.withAlpha (0.85f));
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
            l->setColour (juce::Label::textColourId, dim);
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
