#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Chords.h"

// Дорожка аккордов: колесо = сменить аккорд (Shift/Ctrl + колесо = тип),
// перетаскивание границы = длина (сосед сжимается), зажатие = прослушать.
class ChordLane : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setChords (const ChordList& c, double totalLen, double barLen, int keyRoot, bool minor);
    const ChordList& getChords() const { return chords; }

    std::function<void()> onChanged;                               // аккорды изменены
    std::function<void (const std::vector<int>&, bool)> onAudition; // включить/выключить звук аккорда
    std::function<void()> onDragging;                              // граница тянется (живое обновление)
    std::function<void (int)> onRefresh;                           // «Обновить» мелодию только в участке аккорда
    std::function<void (int)> onRefreshChord;                      // «Обновить аккорд» в участке
    juce::String getTooltip() override;
    bool showRefresh = true;

    // Дорожка лежит поверх piano roll: сверху полоса с названиями, границы аккордов — на всю высоту.
    // Клики вне полосы и границ проходят в piano roll.
    int band = 28;
    bool hitTest (int x, int y) override { return y < band || boundaryAt ((float) x) >= 0 || dragBoundary >= 0 || refreshAt ((float) x, (float) y) >= 0; }

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; hoverBoundary = -1; hoverRefresh = -1; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    ChordList chords;
    double L = 4.0, bar = 4.0;
    int root = 0;
    bool minor = false;
    int hover = -1, held = -1, dragBoundary = -1, hoverBoundary = -1;
    std::vector<int> sounding;

    float xOf (double beat) const { return (float) (beat / L * getWidth()); }
    double beatOf (float x) const { return x / (double) juce::jmax (1, getWidth()) * L; }
    int chordAt (float x) const;
    int boundaryAt (float x) const; // индекс i: граница между i и i+1
    // кнопки внизу участка: kind 0 — обновить мелодию, 1 — обновить аккорд; код кнопки = i * 2 + kind
    juce::Rectangle<float> refreshRect (int i, int kind) const;
    int refreshAt (float x, float y) const;
    bool hasRefresh (int kind) const { return showRefresh && (kind == 0 ? (bool) onRefresh : (bool) onRefreshChord); }
    int hoverRefresh = -1, pressedRefresh = -1;
    void audition (int index);
    void silence();
    void showMenu (int index);
};
