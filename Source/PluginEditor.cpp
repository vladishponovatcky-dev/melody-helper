#include "PluginEditor.h"
#include "Analyzer.h"
#include "Generator.h"

namespace
{
const juce::Colour bg (0xff1e2127), panel (0xff2a2e36), accent (0xffff8a3d), textCol (0xffe6e6e6), dim (0xff9aa0aa);
const juce::Colour kindRemove (0xffe05a5a), kindAdd (0xff5ac46a), kindMove (0xff5a9be0);

juce::Colour kindColour (const juce::String& k)
{
    if (k == RU ("Убрать")) return kindRemove;
    if (k == RU ("Добавить")) return kindAdd;
    return kindMove;
}
}

// ================= Piano roll =================
void PianoRollView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);
    if (notes.empty())
    {
        g.setColour (dim);
        g.drawText (RU ("Нет нот"), getLocalBounds(), juce::Justification::centred);
        return;
    }
    int lo = 127, hi = 0;
    for (auto& n : notes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    lo -= 2; hi += 2;
    const float rowH = r.getHeight() / (float) (hi - lo + 1);
    const float beatW = r.getWidth() / (float) length;

    g.setColour (juce::Colours::white.withAlpha (0.06f));
    for (int b = 0; b <= (int) length; ++b)
        g.fillRect (r.getX() + b * beatW, r.getY(), (b % 4 == 0) ? 1.5f : 0.5f, r.getHeight());

    for (auto& n : notes)
    {
        juce::Rectangle<float> nr (r.getX() + (float) n.start * beatW, r.getBottom() - (n.pitch - lo + 1) * rowH,
                                   juce::jmax (2.0f, (float) n.length * beatW - 1.0f), juce::jmax (2.0f, rowH - 1.0f));
        g.setColour (accent.withAlpha (0.4f + 0.6f * n.velocity));
        g.fillRoundedRectangle (nr, 2.0f);
    }
    g.setColour (dim);
    g.setFont (12.0f);
    g.drawText (RU ("Потяни отсюда в FL, чтобы вставить как MIDI"), getLocalBounds().reduced (6, 3),
                juce::Justification::bottomRight);
}

void PianoRollView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || notes.empty() || ! makeMidiFile || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    auto f = makeMidiFile();
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this,
                                                                    [this] { dragging = false; });
}

// ================= Окно =================
MelodyHelperEditor::MelodyHelperEditor (MelodyHelperProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    auto setupLabel = [this] (juce::Label& l, float size, juce::Colour c)
    {
        l.setFont (juce::FontOptions (size));
        l.setColour (juce::Label::textColourId, c);
        addAndMakeVisible (l);
    };
    title.setText ("Melody Helper", juce::dontSendNotification);
    setupLabel (title, 20.0f, accent);
    setupLabel (infoLabel, 14.0f, textCol);
    setupLabel (bpmLabel, 14.0f, accent.brighter (0.3f));
    setupLabel (statusLabel, 13.0f, dim);

    sourceBox.addItem (RU ("Источник: MIDI"), 1);
    sourceBox.addItem (RU ("Источник: аудио (скоро)"), 2);
    sourceBox.addItem (RU ("Источник: весь проект (скоро)"), 3);
    sourceBox.setItemEnabled (2, false);
    sourceBox.setItemEnabled (3, false);
    sourceBox.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (sourceBox);

    genreBox.addItemList (Generator::genreNames(), 1);
    genreBox.setSelectedItemIndex (proc.genre.load(), juce::dontSendNotification);
    genreBox.onChange = [this] { proc.genre.store (genreBox.getSelectedItemIndex()); regenerate(); };
    addAndMakeVisible (genreBox);

    recordToggle.setButtonText (RU ("Запись нот"));
    recordToggle.setToggleState (proc.recording.load(), juce::dontSendNotification);
    recordToggle.onClick = [this] { proc.recording.store (recordToggle.getToggleState()); };
    passToggle.setButtonText (RU ("Звук дорожки"));
    passToggle.setToggleState (proc.passThrough.load(), juce::dontSendNotification);
    passToggle.onClick = [this] { proc.passThrough.store (passToggle.getToggleState()); };
    for (auto* t : { &recordToggle, &passToggle })
    {
        t->setColour (juce::ToggleButton::textColourId, textCol);
        t->setColour (juce::ToggleButton::tickColourId, accent);
        addAndMakeVisible (t);
    }

    clearBtn.setButtonText (RU ("Очистить"));
    clearBtn.onClick = [this]
    {
        proc.stopPreview();
        proc.clearCaptured();
        melody.clear(); variants.clear(); analysis = {}; selected = -1;
        list.updateContent(); roll.setNotes ({}, 4.0); details.clear();
        infoLabel.setText (RU ("Очищено. Запусти воспроизведение в FL — ноты дорожки запишутся."), juce::dontSendNotification);
        updateBpmText();
    };
    analyseBtn.setButtonText (RU ("Анализ"));
    analyseBtn.onClick = [this] { analyse(); };
    shuffleBtn.setButtonText (RU ("Перемешать"));
    shuffleBtn.onClick = [this] { seed = juce::Random::getSystemRandom().nextInt64(); regenerate(); };
    origBtn.setButtonText (RU ("Слушать оригинал"));
    origBtn.onClick = [this]
    {
        if (melody.empty()) return;
        proc.startPreview (melody, analysis.lengthBeats);
        roll.setNotes (melody, analysis.lengthBeats);
        statusLabel.setText (RU ("Играет: оригинал"), juce::dontSendNotification);
    };
    stopBtn.setButtonText (RU ("Стоп"));
    stopBtn.onClick = [this] { proc.stopPreview(); statusLabel.setText (RU ("Остановлено"), juce::dontSendNotification); };
    saveBtn.setButtonText (RU ("Сохранить .mid"));
    saveBtn.onClick = [this]
    {
        if (selected < 0 || selected >= (int) variants.size()) return;
        auto& v = variants[(size_t) selected];
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Melody Helper");
        dir.createDirectory();
        auto tmp = writeMidi (v.notes, v.lengthBeats, v.title);
        auto dest = dir.getNonexistentChildFile (tmp.getFileNameWithoutExtension(), ".mid");
        tmp.copyFileTo (dest);
        statusLabel.setText (RU ("Сохранено: ") + dest.getFullPathName(), juce::dontSendNotification);
    };
    for (auto* b : { &clearBtn, &analyseBtn, &shuffleBtn, &origBtn, &stopBtn, &saveBtn })
    {
        b->setColour (juce::TextButton::buttonColourId, panel);
        b->setColour (juce::TextButton::textColourOffId, textCol);
        addAndMakeVisible (b);
    }
    analyseBtn.setColour (juce::TextButton::buttonColourId, accent.darker (0.3f));

    list.setModel (this);
    list.setRowHeight (34);
    list.setColour (juce::ListBox::backgroundColourId, panel);
    addAndMakeVisible (list);

    details.setMultiLine (true);
    details.setReadOnly (true);
    details.setCaretVisible (false);
    details.setColour (juce::TextEditor::backgroundColourId, panel);
    details.setColour (juce::TextEditor::textColourId, textCol);
    details.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    details.setFont (juce::FontOptions (14.0f));
    addAndMakeVisible (details);

    roll.makeMidiFile = [this]
    {
        if (selected >= 0 && selected < (int) variants.size())
            return writeMidi (variants[(size_t) selected].notes, variants[(size_t) selected].lengthBeats, variants[(size_t) selected].title);
        return writeMidi (melody, analysis.lengthBeats, "original");
    };
    addAndMakeVisible (roll);

    infoLabel.setText (RU ("Запусти воспроизведение в FL — ноты этой дорожки запишутся. Или перетащи сюда .mid файл. Потом нажми «Анализ»."),
                       juce::dontSendNotification);
    updateBpmText();
    setResizable (true, true);
    setResizeLimits (720, 460, 1400, 1000);
    setSize (860, 540);
    startTimerHz (5);

    if (proc.getCapturedCount() > 0) analyse();
}

MelodyHelperEditor::~MelodyHelperEditor()
{
    stopTimer();
    list.setModel (nullptr);
}

void MelodyHelperEditor::paint (juce::Graphics& g) { g.fillAll (bg); }

void MelodyHelperEditor::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto top = r.removeFromTop (30);
    title.setBounds (top.removeFromLeft (150));
    sourceBox.setBounds (top.removeFromLeft (230).reduced (2));
    genreBox.setBounds (top.removeFromLeft (170).reduced (2));
    recordToggle.setBounds (top.removeFromLeft (115));
    passToggle.setBounds (top.removeFromLeft (125));

    r.removeFromTop (6);
    auto row2 = r.removeFromTop (30);
    for (auto* b : { &analyseBtn, &shuffleBtn, &clearBtn })
    {
        b->setBounds (row2.removeFromLeft (110).reduced (2));
    }
    row2.removeFromLeft (20);
    origBtn.setBounds (row2.removeFromLeft (140).reduced (2));
    stopBtn.setBounds (row2.removeFromLeft (80).reduced (2));
    saveBtn.setBounds (row2.removeFromLeft (130).reduced (2));

    r.removeFromTop (6);
    infoLabel.setBounds (r.removeFromTop (22));
    bpmLabel.setBounds (r.removeFromTop (22));
    statusLabel.setBounds (r.removeFromBottom (20));
    r.removeFromTop (6);

    list.setBounds (r.removeFromLeft (260));
    r.removeFromLeft (10);
    roll.setBounds (r.removeFromTop (r.getHeight() / 2));
    r.removeFromTop (8);
    details.setBounds (r);
}

void MelodyHelperEditor::analyse()
{
    proc.stopPreview();
    melody = Analyzer::normalise (proc.getCapturedNotes(), proc.getBeatsPerBar());
    analysis = Analyzer::analyse (melody, proc.getBeatsPerBar());
    if (! analysis.valid)
    {
        infoLabel.setText (RU ("Нот пока нет. Запусти воспроизведение в FL или перетащи .mid файл в окно."), juce::dontSendNotification);
        return;
    }
    infoLabel.setText (analysis.summary, juce::dontSendNotification);
    roll.setNotes (melody, analysis.lengthBeats);
    regenerate();
}

void MelodyHelperEditor::regenerate()
{
    updateBpmText();
    if (! analysis.valid) return;
    variants = Generator::makeVariants (melody, analysis, proc.genre.load(), seed);
    selected = -1;
    list.updateContent();
    list.deselectAllRows();
    list.repaint();
    details.setText (RU ("Нажми на вариант слева — он сразу заиграет.\n\nСовет по жанру: ")
                     + Generator::genreTip (proc.genre.load(), seed));
    statusLabel.setText (RU ("Вариантов: ") + juce::String ((int) variants.size()), juce::dontSendNotification);
}

void MelodyHelperEditor::updateBpmText()
{
    bpmLabel.setText (Generator::recommendBpm (analysis, proc.genre.load(), proc.getHostBpm()), juce::dontSendNotification);
}

void MelodyHelperEditor::showVariant (int index)
{
    if (index < 0 || index >= (int) variants.size()) return;
    selected = index;
    auto& v = variants[(size_t) index];
    roll.setNotes (v.notes, v.lengthBeats);
    details.setText (v.kind + ": " + v.title + "\n\n" + v.description + RU ("\n\nОпыт жанра: ") + v.tip
                     + RU ("\n\nДлина: ") + juce::String (v.lengthBeats / analysis.beatsPerBar, 0) + RU (" такт(ов), нот: ")
                     + juce::String ((int) v.notes.size()));
}

void MelodyHelperEditor::playSelected()
{
    if (selected < 0 || selected >= (int) variants.size()) return;
    auto& v = variants[(size_t) selected];
    proc.startPreview (v.notes, v.lengthBeats);
    statusLabel.setText (RU ("Играет: ") + v.title + RU (" (по кругу, в темпе проекта)"), juce::dontSendNotification);
}

void MelodyHelperEditor::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel)
{
    if (row < 0 || row >= (int) variants.size()) return;
    auto& v = variants[(size_t) row];
    if (sel) g.fillAll (accent.withAlpha (0.25f));
    g.setColour (kindColour (v.kind));
    g.fillRect (0, 4, 4, h - 8);
    g.setColour (kindColour (v.kind).brighter (0.2f));
    g.setFont (11.0f);
    g.drawText (v.kind.toUpperCase(), 12, 2, w - 16, 13, juce::Justification::left);
    g.setColour (textCol);
    g.setFont (14.0f);
    g.drawText (v.title, 12, 15, w - 16, 17, juce::Justification::left);
}

void MelodyHelperEditor::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    showVariant (row);
    playSelected();
}

void MelodyHelperEditor::timerCallback()
{
    if (melody.empty())
    {
        const int n = proc.getCapturedCount();
        if (n > 0)
            infoLabel.setText (RU ("Записано нот: ") + juce::String (n) + RU (". Нажми «Анализ»."), juce::dontSendNotification);
    }
    updateBpmText();
}

// ---- MIDI-файлы ----
juce::File MelodyHelperEditor::writeMidi (const NoteList& notes, double lengthBeats, const juce::String& name)
{
    constexpr int tpq = 960;
    juce::MidiMessageSequence seq;
    const double bpm = proc.getHostBpm() > 0 ? proc.getHostBpm() : 120.0;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0);
    for (auto& n : notes)
    {
        seq.addEvent (juce::MidiMessage::noteOn (1, n.pitch, juce::jlimit (0.05f, 1.0f, n.velocity)), n.start * tpq);
        seq.addEvent (juce::MidiMessage::noteOff (1, n.pitch), (n.start + n.length) * tpq - 1);
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), lengthBeats * tpq);
    seq.sort();
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MelodyHelper");
    dir.createDirectory();
    auto safe = juce::File::createLegalFileName (name).replaceCharacter (' ', '_');
    auto f = dir.getChildFile ("MelodyHelper_" + safe + ".mid");
    f.deleteFile();
    if (auto os = f.createOutputStream()) mf.writeTo (*os);
    return f;
}

bool MelodyHelperEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi")) return true;
    return false;
}

void MelodyHelperEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& path : files)
    {
        juce::File f (path);
        juce::FileInputStream in (f);
        juce::MidiFile mf;
        if (! in.openedOk() || ! mf.readFrom (in)) continue;
        const int tpq = juce::jmax (1, (int) mf.getTimeFormat());
        NoteList notes;
        for (int t = 0; t < mf.getNumTracks(); ++t)
        {
            juce::MidiMessageSequence seq (*mf.getTrack (t));
            seq.updateMatchedPairs();
            for (auto* e : seq)
                if (e->message.isNoteOn())
                {
                    const double s = e->message.getTimeStamp() / tpq;
                    const double end = e->noteOffObject ? e->noteOffObject->message.getTimeStamp() / tpq : s + 0.25;
                    notes.push_back ({ e->message.getNoteNumber(), s, end - s, e->message.getFloatVelocity() });
                }
        }
        if (! notes.empty())
        {
            proc.setCapturedNotes (notes);
            analyse();
            statusLabel.setText (RU ("Загружено из файла: ") + f.getFileName(), juce::dontSendNotification);
            return;
        }
    }
}
