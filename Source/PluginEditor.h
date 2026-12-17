#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ChordLane.h"
#include "Moods.h"
#include "Theme.h"

// Мини piano roll: показывает ноты, из него можно перетащить вариант в FL как .mid
class PianoRollView : public juce::Component
{
public:
    void setNotes (const NoteList& n, double len) { notes = n; length = len; repaint(); }
    void setBarLength (double b) { barLen = b; repaint(); }
    void setChordNotes (const NoteList& c) { chordNotes = c; repaint(); }
    std::function<juce::File()> makeMidiFile;
    std::function<void (const juce::MouseEvent&, const juce::MouseWheelDetails&)> onWheel;
    int topBand = 0;   // сверху полоса названий аккордов
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (onWheel) onWheel (e, w); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    NoteList notes, chordNotes;
    double length = 4.0;
    double barLen = 4.0;
    bool dragging = false;
};

// Переключатель октавы в шапке модуля: навести курсор и крутить колесо (вверх — октава выше, вниз — ниже).
// Клик по левой/правой стрелке — то же самое.
class OctaveWheel : public juce::Component, public juce::SettableTooltipClient
{
public:
    int value = 0;
    int minV = -3, maxV = 3;
    std::function<void (int)> onChange;
    void set (int v, bool notify)
    {
        v = juce::jlimit (minV, maxV, v);
        if (v == value) return;
        value = v; repaint();
        if (notify && onChange) onChange (value);
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        acc += w.deltaY;
        if (std::abs (acc) >= 0.08f) { set (value + (acc > 0 ? 1 : -1), true); acc = 0.0f; }
    }
    void mouseDown (const juce::MouseEvent& e) override { set (value + (e.position.x < getWidth() * 0.5f ? -1 : 1), true); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; acc = 0.0f; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        Theme::drawScreen (g, r, r.getHeight() * 0.35f);
        if (hover) { g.setColour (Theme::accent.withAlpha (0.18f)); g.fillRoundedRectangle (r, r.getHeight() * 0.35f); }
        const float cy = r.getCentreY(), s = r.getHeight() * 0.28f;
        juce::Path dn, up;
        const float lx = r.getX() + 9.0f, rx = r.getRight() - 9.0f;
        dn.addTriangle (lx - s, cy - s * 0.6f, lx + s, cy - s * 0.6f, lx, cy + s * 0.8f);
        up.addTriangle (rx - s, cy + s * 0.6f, rx + s, cy + s * 0.6f, rx, cy - s * 0.8f);
        g.setColour (value > minV ? Theme::accent : Theme::dim.withAlpha (0.4f)); g.fillPath (dn);
        g.setColour (value < maxV ? Theme::accent : Theme::dim.withAlpha (0.4f)); g.fillPath (up);
        g.setColour (value == 0 ? Theme::dim : Theme::accent);
        g.setFont (Theme::fontBold (r.getHeight() * 0.62f));
        const juce::String t = value == 0 ? juce::String::fromUTF8 ("ОКТ 0") : (value > 0 ? "+" : juce::String::fromUTF8 ("\u2212")) + juce::String (std::abs (value));
        g.drawText (t, r.reduced (16.0f, 0.0f), juce::Justification::centred, false);
    }
private:
    float acc = 0.0f;
    bool hover = false;
};

class MelodyHelperEditor : public juce::AudioProcessorEditor,
                           public juce::DragAndDropContainer,
                           public juce::FileDragAndDropTarget,
                           private juce::ListBoxModel,
                           private juce::Timer
{
public:
    explicit MelodyHelperEditor (MelodyHelperProcessor&);
    ~MelodyHelperEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    MelodyHelperProcessor& proc;
    Theme::LookAndFeel lnf;
    juce::Image brushedTex { Theme::makeBrushed() };   // шлифованный металл
    juce::Image bgCache;

    juce::Label title, infoLabel, bpmLabel, statusLabel;
    juce::ComboBox sourceBox, genreBox, meterBox, keyBox, octBox;
    juce::Label barsLabel;
    juce::TextButton plusBtn, minusBtn;
    juce::ToggleButton recordToggle, passToggle;
    juce::TextButton haltBtn;   // «Стоп»: полная тишина из плагина
    juce::TextButton clearBtn, analyseBtn, shuffleBtn, origBtn, stopBtn, saveBtn, sendBtn, exportBtn;
    juce::ListBox list;
    juce::TextEditor details;
    PianoRollView roll;
    ChordLane chordLane;
    juce::TextButton chordGenBtn, arpBtn, melGenBtn, chordIdeasBtn;
    juce::ComboBox chordStyleBox;          // аккорды: ровно / узором
    juce::Slider spreadKnob, colourKnob;   // аккорды: ШИРИНА, МЕЛОДИЧНОСТЬ (РАНДОМ — advSlider)
    juce::Label spreadLabel, colourLabel;
    juce::Slider melKnobs[3];              // мелодия: ШИРИНА, МЕЛОДИЧНОСТЬ, РАНДОМ
    juce::Label melKnobLabels[3];
    NoteList chordNotes (const ChordList& c, float vel) const;
    NoteList melOut (const NoteList& n) const;             // мелодия после трёх ручек модуля МЕЛОДИЯ
    void showNotes (const NoteList& n, double len);        // на piano roll — уже с ручками
    NoteList rawShown; double rawShownLen = 4.0;
    void refreshChord (int i);                             // «обновить аккорд» в участке i
    int shown = -1;                        // что сейчас на экране: -1 оригинал, иначе индекс варианта
    void togglePlay();
    juce::ToggleButton chordsToggle;
    juce::Slider advSlider;
    juce::Label chordsTitle, advLeft, advRight;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Label soundTitle, melSoundLabel, chordSoundLabel, volLabel;
    juce::ComboBox melSoundBox, chordSoundBox, kitBox;
    juce::ToggleButton drumsToggle, melodyToggle;
    juce::Slider volSlider, drumLevelSlider;
    std::unique_ptr<juce::SliderParameterAttachment> volAttach;
    void updateDrumStyle();

    // состояние живёт в процессоре — не теряется при закрытии окна
    EditorSession& ses = proc.session;
    NoteList& melody = ses.melody;
    Analysis& analysis = ses.analysis;
    std::vector<Variant>& variants = ses.variants;
    int& selected = ses.selected;
    juce::int64& seed = ses.seed;
    ChordList& chords = ses.chords;
    int& playing = ses.playing;
    bool& scratchMode = ses.scratchMode;
    int& chordKeyRoot = ses.chordKeyRoot; bool& chordKeyMinor = ses.chordKeyMinor; double& chordLen = ses.chordLen;
    int lastHostNum = 4, lastHostDen = 4;
    int lastSessionLoads = 0;
    juce::TextButton themeBtn;
    // голос
    juce::TextButton recBtn, micBtn, prevGenre, nextGenre;
    juce::ComboBox voiceGridBox;
    juce::Slider voiceStrength;
    juce::ToggleButton voiceSnap;
    juce::Label voiceStatus;
    juce::Label advLabel, strengthLabel, drumLabel;
    juce::Rectangle<int> voiceNoteRect, meterRect;
    int lastVoiceTakes = 0, slowTick = 0;
    struct Module { juce::Rectangle<int> r; juce::String title; juce::Colour c; bool arrows = true; int led = 1; };
    juce::ToggleButton voicePower, outPower;   // питание ГОЛОС / ВЫХОД (аккорды, мелодия, ударные — их тумблеры в шапках)
    juce::Label keyNowLabel;                   // «агент тональности»: в какой тональности звучит мелодия
    void updateKeyNow();
    int keyNowTick = 0;
    OctaveWheel melOctave, chordOctave;   // октава мелодии / аккордов (колесо мыши в шапке модуля)
    std::vector<Module> modules;
    juce::Rectangle<int> genreDisplay, rollCard, listCard, detailsCard;
    void updateVoiceUi();
    // свои синты и части ударных
    juce::TextButton melWinBtn, chordWinBtn;
    std::unique_ptr<SynthWindow> melWin, chordWin;
    std::array<juce::ToggleButton, 4> drumParts;
    void refreshSoundBoxes();
    void soundChosen (bool chordsSlot);
    void chooseSynth (bool chordsSlot);
    void openSynthWindow (bool chordsSlot);
    void showMicSetup();
    juce::Label variantsTitle, rollTitle, detailsTitle, versionLabel;
    std::vector<juce::Rectangle<int>> cards;
    void restoreFromSession();
    void applyTheme();
    void saveTexts();

    void analyse();
    void changeKey();
    void refreshSegment (int chordIndex);
    void generateChords();
    void generateLines (bool arpeggio);
    bool ensureAnalysis();
    void chordsChanged();
    void restartPreview (bool keepPosition);
    NoteList withChords (const NoteList& n) const;
    double barLength() const;
    void changeBars (int delta);
    void sendToFL();
    void exportToProject();   // «В проект»: пресеты своих синтов + MIDI в папку
    void regenerate();
    void showVariant (int index);
    void playSelected();
    void updateBpmText();
    juce::File writeMidi (const NoteList& notes, double lengthBeats, const juce::String& name);

    // разделы настроений A, B, C… — список показывает только варианты открытого раздела
    int& moodView = ses.moodView;
    std::array<juce::ToggleButton, Moods::count> moodBtns;
    std::vector<int> rows;                 // строка списка → индекс в variants
    void rebuildRows();
    int rowOf (int index) const;
    void setMoodView (int mood);
    void generateMood (int mood);
    void generateChordIdeas();
    void selectInList (int index);
    void activateVariant (int index);   // клик по варианту: аккорды (если свои) + показать + играть
    void updateMoodUi();

    int getNumRows() override { rebuildRows(); return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selectedRow) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyHelperEditor)
};
