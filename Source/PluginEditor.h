#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "ChordLane.h"
#include "Theme.h"

// Мини piano roll: показывает ноты, из него можно перетащить вариант в FL как .mid
class PianoRollView : public juce::Component
{
public:
    void setNotes (const NoteList& n, double len) { notes = n; length = len; repaint(); }
    void setBarLength (double b) { barLen = b; repaint(); }
    void setChordNotes (const NoteList& c) { chordNotes = c; repaint(); }
    std::function<juce::File()> makeMidiFile;
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    NoteList notes, chordNotes;
    double length = 4.0;
    double barLen = 4.0;
    bool dragging = false;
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

    juce::Label title, infoLabel, bpmLabel, statusLabel;
    juce::ComboBox sourceBox, genreBox, meterBox, keyBox, octBox;
    juce::Label barsLabel;
    juce::TextButton plusBtn, minusBtn;
    juce::ToggleButton recordToggle, passToggle;
    juce::TextButton clearBtn, analyseBtn, shuffleBtn, origBtn, stopBtn, saveBtn, sendBtn;
    juce::ListBox list;
    juce::TextEditor details;
    PianoRollView roll;
    ChordLane chordLane;
    juce::TextButton chordGenBtn, arpBtn, melGenBtn;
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

    NoteList melody;
    Analysis analysis;
    std::vector<Variant> variants;
    int selected = -1;
    juce::int64 seed = 1;
    ChordList chords;
    int playing = -2;       // -2 тишина, -1 оригинал, >=0 вариант
    int lastHostNum = 4, lastHostDen = 4;
    int chordKeyRoot = -1; bool chordKeyMinor = false; double chordLen = 0;

    void analyse();
    void generateChords();
    void generateLines (bool arpeggio);
    bool ensureAnalysis();
    bool scratchMode = false;
    void chordsChanged();
    void restartPreview (bool keepPosition);
    NoteList withChords (const NoteList& n) const;
    double barLength() const;
    void changeBars (int delta);
    void sendToFL();
    void regenerate();
    void showVariant (int index);
    void playSelected();
    void updateBpmText();
    juce::File writeMidi (const NoteList& notes, double lengthBeats, const juce::String& name);

    int getNumRows() override { return (int) variants.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selectedRow) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyHelperEditor)
};
