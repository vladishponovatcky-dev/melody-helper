#include "ChordLane.h"
#include "Theme.h"

void ChordLane::setChords (const ChordList& c, double totalLen, double barLen, int keyRoot, bool isMinor)
{
    chords = c; L = juce::jmax (0.25, totalLen); bar = juce::jmax (0.25, barLen);
    root = keyRoot; minor = isMinor;
    repaint();
}

int ChordLane::chordAt (float x) const
{
    const double b = beatOf (x);
    for (int i = 0; i < (int) chords.size(); ++i)
        if (b >= chords[(size_t) i].start && b < chords[(size_t) i].start + chords[(size_t) i].length) return i;
    return -1;
}

int ChordLane::boundaryAt (float x) const
{
    for (int i = 0; i + 1 < (int) chords.size(); ++i)
        if (std::abs (xOf (chords[(size_t) i + 1].start) - x) < 6.0f) return i;
    return -1;
}

void ChordLane::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Theme::panel);
    g.fillRoundedRectangle (r, 8.0f);

    if (chords.empty())
    {
        g.setColour (Theme::dim);
        g.setFont (Theme::font (13.0f));
        g.drawText (juce::String::fromUTF8 ("Аккорды появятся после «Анализ» или «Сгенерировать»"), getLocalBounds(), juce::Justification::centred);
        return;
    }
    // такты
    g.setColour (Theme::text.withAlpha (0.10f));
    for (double b = bar; b < L - 0.001; b += bar) g.fillRect (xOf (b), r.getY(), 1.0f, r.getHeight());

    for (int i = 0; i < (int) chords.size(); ++i)
    {
        const auto& c = chords[(size_t) i];
        juce::Rectangle<float> cr (xOf (c.start) + 2.0f, r.getY() + 3.0f, xOf (c.length) - 4.0f, r.getHeight() - 6.0f);
        const bool active = i == held, hov = i == hover;
        juce::ColourGradient grad (active ? Theme::accent : Theme::chordTop, cr.getX(), cr.getY(),
                                   active ? Theme::accent.darker (0.2f) : Theme::chordBottom, cr.getX(), cr.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (cr, 6.0f);
        g.setColour (hov ? Theme::accent : (Theme::dark ? Theme::cardBorder.brighter (0.3f) : Theme::cardBorder.darker (0.05f)));
        g.drawRoundedRectangle (cr, 6.0f, hov ? 1.5f : 1.0f);

        g.setColour (active ? juce::Colours::white : Theme::text);
        g.setFont (Theme::fontBold (cr.getWidth() > 60 ? 16.0f : 12.5f));
        g.drawText (Chords::name (c, root, minor), cr.withTrimmedTop (8), juce::Justification::centred);
        g.setFont (Theme::fontMed (10.5f));
        g.setColour (active ? juce::Colours::white.withAlpha (0.85f) : Theme::dim);
        g.drawText (Chords::roman (c, root, minor), cr.reduced (6, 3), juce::Justification::topLeft);
    }
    // подсказка
    if (hover >= 0 && held < 0)
    {
        g.setColour (Theme::dim);
        g.setFont (Theme::font (10.5f));
        g.drawText (juce::String::fromUTF8 ("колесо — аккорд · Shift+колесо — тип · край — длина · ПКМ — меню"),
                    getLocalBounds().reduced (8, 2), juce::Justification::bottomRight);
    }
}

void ChordLane::mouseMove (const juce::MouseEvent& e)
{
    const float x = (float) e.position.x;
    setMouseCursor (boundaryAt (x) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::PointingHandCursor);
    const int h = chordAt (x);
    if (h != hover) { hover = h; repaint(); }
}

void ChordLane::mouseDown (const juce::MouseEvent& e)
{
    const float x = (float) e.position.x;
    if (e.mods.isPopupMenu())
    {
        const int i = chordAt (x);
        if (i >= 0) showMenu (i);
        return;
    }
    dragBoundary = boundaryAt (x);
    if (dragBoundary >= 0) return;
    held = chordAt (x);
    if (held >= 0) audition (held);
    repaint();
}

void ChordLane::mouseDrag (const juce::MouseEvent& e)
{
    if (dragBoundary < 0) return;
    auto& a = chords[(size_t) dragBoundary];
    auto& b = chords[(size_t) dragBoundary + 1];
    const double end = b.start + b.length;
    double t = std::round (beatOf ((float) e.position.x) * 4.0) / 4.0; // шаг 1/16 такта 4/4 = 1/4 доли
    t = juce::jlimit (a.start + 0.25, end - 0.25, t);
    a.length = t - a.start;
    b.start = t;
    b.length = end - t;
    repaint();
}

void ChordLane::mouseUp (const juce::MouseEvent&)
{
    if (dragBoundary >= 0)
    {
        dragBoundary = -1;
        if (onChanged) onChanged();
    }
    if (held >= 0) { silence(); held = -1; repaint(); }
}

void ChordLane::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = held >= 0 ? held : chordAt ((float) e.position.x);
    if (i < 0 || std::abs (w.deltaY) < 0.0001f) return;
    const int step = w.deltaY > 0 ? 1 : -1;
    auto& c = chords[(size_t) i];
    if (e.mods.isShiftDown() || e.mods.isCtrlDown())
        c.type = (c.type + step + Chords::numTypes) % Chords::numTypes;
    else
        c.degree = (c.degree + step + 7) % 7;
    if (held == i) audition (i);
    repaint();
    if (onChanged) onChanged();
}

void ChordLane::audition (int index)
{
    silence();
    sounding = Chords::pitches (chords[(size_t) index], root, minor);
    if (onAudition) onAudition (sounding, true);
}

void ChordLane::silence()
{
    if (! sounding.empty() && onAudition) onAudition (sounding, false);
    sounding.clear();
}

void ChordLane::showMenu (int i)
{
    juce::PopupMenu m;
    const auto& c = chords[(size_t) i];
    m.addItem (1, juce::String::fromUTF8 ("Разделить пополам"), c.length >= 0.5);
    m.addItem (2, juce::String::fromUTF8 ("Объединить со следующим"), i + 1 < (int) chords.size());
    m.addSeparator();
    m.addItem (3, juce::String::fromUTF8 ("Трезвучие"), true, c.type == 0);
    m.addItem (4, juce::String::fromUTF8 ("Септаккорд"), true, c.type == 1);
    m.addItem (5, "sus2", true, c.type == 2);
    m.addItem (6, "sus4", true, c.type == 3);
    m.addItem (7, "add9", true, c.type == 4);
    juce::Component::SafePointer<ChordLane> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, i] (int res)
    {
        if (safe == nullptr || res == 0 || i >= (int) safe->chords.size()) return;
        auto& ch = safe->chords;
        if (res == 1)
        {
            Chord second = ch[(size_t) i];
            const double half = std::round (ch[(size_t) i].length * 2.0) / 4.0;
            ch[(size_t) i].length = half;
            second.start += half;
            second.length -= half;
            ch.insert (ch.begin() + i + 1, second);
        }
        else if (res == 2)
        {
            ch[(size_t) i].length += ch[(size_t) i + 1].length;
            ch.erase (ch.begin() + i + 1);
        }
        else ch[(size_t) i].type = res - 3;
        safe->repaint();
        if (safe->onChanged) safe->onChanged();
    });
}
