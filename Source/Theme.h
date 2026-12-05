#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Светло-голубая тема
namespace Theme
{
    const juce::Colour bgTop       (0xffe3f4fc);
    const juce::Colour bgBottom    (0xffa9d8f2);
    const juce::Colour panel       (0xb3ffffff);
    const juce::Colour accent      (0xff1e88e5);
    const juce::Colour accentSoft  (0xff64b5f6);
    const juce::Colour text        (0xff12324a);
    const juce::Colour dim         (0xff5b7c93);
    const juce::Colour chordTop    (0xfff7fcff);
    const juce::Colour chordBottom (0xffd2ebfa);
    const juce::Colour removeCol   (0xffe57373);
    const juce::Colour addCol      (0xff43a047);
    const juce::Colour moveCol     (0xff1e88e5);

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            setColourScheme ({ 0xffeaf6fd, 0xffffffff, 0xffffffff, 0xff9cc9e6, 0xff12324a,
                               0xff1e88e5, 0xffffffff, 0xff1e88e5, 0xff12324a });
            setColour (juce::TextButton::buttonColourId, juce::Colours::white.withAlpha (0.8f));
            setColour (juce::TextButton::textColourOffId, text);
            setColour (juce::ComboBox::backgroundColourId, juce::Colours::white.withAlpha (0.85f));
            setColour (juce::ComboBox::textColourId, text);
            setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff9cc9e6));
            setColour (juce::ComboBox::arrowColourId, accent);
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xfff4fbff));
            setColour (juce::PopupMenu::textColourId, text);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, accentSoft);
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
            setColour (juce::ToggleButton::textColourId, text);
            setColour (juce::ToggleButton::tickColourId, accent);
            setColour (juce::ToggleButton::tickDisabledColourId, dim);
            setColour (juce::Label::textColourId, text);
            setColour (juce::Slider::thumbColourId, accent);
            setColour (juce::Slider::trackColourId, accentSoft);
            setColour (juce::Slider::backgroundColourId, juce::Colour (0xffcfe6f5));
            setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xfff4fbff));
            setColour (juce::TooltipWindow::textColourId, text);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            auto c = bg;
            if (down) c = c.darker (0.12f); else if (over) c = c.brighter (0.08f);
            g.setColour (c);
            g.fillRoundedRectangle (r, r.getHeight() / 2.0f);
            g.setColour (accent.withAlpha (over ? 0.6f : 0.3f));
            g.drawRoundedRectangle (r, r.getHeight() / 2.0f, 1.0f);
        }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            juce::Rectangle<float> r (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f);
            g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (box.findColour (juce::ComboBox::outlineColourId));
            g.drawRoundedRectangle (r, 8.0f, 1.0f);
            juce::Path p;
            const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
            p.startNewSubPath (ax - 4.0f, ay - 2.0f);
            p.lineTo (ax, ay + 2.0f);
            p.lineTo (ax + 4.0f, ay - 2.0f);
            g.setColour (accent);
            g.strokePath (p, juce::PathStrokeType (1.8f));
        }
    };
}
