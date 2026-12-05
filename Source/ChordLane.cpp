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
    const float bh = (float) band;
    if (chords.empty())
    {
        g.setColour (Theme::dim.withAlpha (0.8f));
        g.setFont (Theme::font (12.0f));
        g.drawText (juce::String::fromUTF8 ("Аккорды: нажми «Анализ» или «Сгенерировать»"),
                    juce::Rectangle<float> (10.0f, 0.0f, r.getWidth() - 20.0f, bh), juce::Justification::centredLeft);
        return;
    }
    for (int i = 0; i < (int) chords.size(); ++i)
    {
        const auto& c = chords[(size_t) i];
        const float x0 = xOf (c.start), w = xOf (c.length);
        const bool active = i == held, hov = i == hover;
        // подсветка столбца под аккордом
        if (active || hov)
        {
            g.setColour (Theme::accent.withAlpha (active ? 0.08f : 0.04f));
            g.fillRect (x0, bh, w, r.getHeight() - bh);
        }
        juce::Rectangle<float> cell (x0 + 2.0f, 3.0f, w - 4.0f, bh - 6.0f);
        if (active || hov)
        {
            g.setColour (Theme::accent.withAlpha (active ? 0.22f : 0.10f));
            g.fillRoundedRectangle (cell, 6.0f);
        }
        // название — полупрозрачно, чтобы не мешать нотам
        g.setColour (Theme::text.withAlpha (active ? 0.95f : (hov ? 0.8f : 0.5f)));
        g.setFont (Theme::fontBold (w > 50 ? 13.5f : 11.5f));
        g.drawText (Chords::name (c, root, minor), cell, juce::Justification::centred, true);
        if (w > 70)
        {
            g.setFont (Theme::fontMed (10.0f));
            g.setColour (Theme::dim.withAlpha (hov || active ? 0.9f : 0.55f));
            g.drawText (Chords::roman (c, root, minor), cell.reduced (6.0f, 0.0f), juce::Justification::centredLeft, false);
        }
        // граница с предыдущим аккордом — на всю высоту
        if (i > 0)
        {
            const bool bhov = hoverBoundary == i - 1 || dragBoundary == i - 1;
            g.setColour (Theme::accent.withAlpha (bhov ? 0.8f : 0.28f));
            g.fillRect (x0 - (bhov ? 1.0f : 0.5f), 0.0f, bhov ? 2.0f : 1.0f, r.getHeight());
            if (bhov)
            {
                g.fillRoundedRectangle (x0 - 3.0f, bh * 0.5f - 7.0f, 6.0f, 14.0f, 3.0f);
            }
        }
    }
    // линия под полосой названий
    g.setColour (Theme::text.withAlpha (0.08f));
    g.fillRect (0.0f, bh - 0.5f, r.getWidth(), 1.0f);
}

void ChordLane::mouseMove (const juce::MouseEvent& e)
{
    const float x = (float) e.position.x;
    const int bnd = boundaryAt (x);
    setMouseCursor (bnd >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::PointingHandCursor);
    const int h = e.position.y < (float) band || bnd >= 0 ? chordAt (x) : -1;
    if (h != hover || bnd != hoverBoundary) { hover = h; hoverBoundary = bnd; repaint(); }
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
    if (onDragging) onDragging();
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
