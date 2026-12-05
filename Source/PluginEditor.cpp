#include "PluginEditor.h"
#include "Analyzer.h"
#include "Generator.h"
#include "BinaryData.h"

namespace
{
const juce::Colour bg (0xff1e2127), panel (0xff2a2e36), accent (0xffff8a3d), textCol (0xffe6e6e6), dim (0xff9aa0aa);
const juce::Colour kindRemove (0xffe05a5a), kindAdd (0xff5ac46a), kindMove (0xff5a9be0);

struct Meter { int num, den; };
const Meter meters[] = { {2,4},{3,4},{4,4},{5,4},{6,4},{7,4},{3,8},{5,8},{6,8},{7,8},{9,8},{12,8} };
constexpr int numMeters = (int) (sizeof (meters) / sizeof (meters[0]));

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
        g.fillRect (r.getX() + b * beatW, r.getY(), 0.5f, r.getHeight());
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    for (double b = 0; b <= length + 0.001; b += juce::jmax (0.5, barLen))
        g.fillRect (r.getX() + (float) b * beatW, r.getY(), 1.5f, r.getHeight());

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

    for (int i = 0; i < numMeters; ++i)
        meterBox.addItem (RU ("Размер ") + juce::String (meters[i].num) + "/" + juce::String (meters[i].den), i + 1);
    meterBox.setSelectedItemIndex (juce::jlimit (0, numMeters - 1, proc.meterIndex.load()), juce::dontSendNotification);
    meterBox.onChange = [this] { proc.meterIndex.store (meterBox.getSelectedItemIndex()); analyse(); };
    addAndMakeVisible (meterBox);

    static const char* keys[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    keyBox.addItem (RU ("Тональность: как в мелодии"), 1);
    for (int i = 0; i < 12; ++i) keyBox.addItem (juce::String (keys[i]) + RU (" мажор"), 2 + i);
    for (int i = 0; i < 12; ++i) keyBox.addItem (juce::String (keys[i]) + RU (" минор"), 14 + i);
    keyBox.setSelectedId (1 + proc.keyChoice.load(), juce::dontSendNotification);
    keyBox.onChange = [this] { proc.keyChoice.store (keyBox.getSelectedId() - 1); analyse(); };
    addAndMakeVisible (keyBox);

    octBox.addItem (RU ("Октавы: без ограничений"), 1);
    octBox.addItem (RU ("В пределах 1 октавы"), 2);
    octBox.addItem (RU ("В пределах 2 октав"), 3);
    octBox.addItem (RU ("В пределах 3 октав"), 4);
    octBox.setSelectedId (1 + proc.octaves.load(), juce::dontSendNotification);
    octBox.onChange = [this] { proc.octaves.store (octBox.getSelectedId() - 1); analyse(); };
    addAndMakeVisible (octBox);

    plusBtn.setButtonText ("+");
    plusBtn.setTooltip (RU ("Добавить такт"));
    plusBtn.onClick = [this] { changeBars (1); };
    minusBtn.setButtonText (RU ("−"));
    minusBtn.setTooltip (RU ("Убрать такт"));
    minusBtn.onClick = [this] { changeBars (-1); };
    barsLabel.setJustificationType (juce::Justification::centred);
    barsLabel.setFont (juce::FontOptions (12.0f));
    barsLabel.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (barsLabel);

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
        proc.bars.store (0);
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
    sendBtn.setButtonText (RU ("В паттерн FL"));
    sendBtn.setTooltip (RU ("Подготовить вариант для вставки в паттерн через Piano Roll → Tools → Scripting → Melody Helper"));
    sendBtn.onClick = [this] { sendToFL(); };
    for (auto* b : { &clearBtn, &analyseBtn, &shuffleBtn, &origBtn, &stopBtn, &saveBtn, &sendBtn, &plusBtn, &minusBtn })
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
    setResizeLimits (760, 500, 1400, 1000);
    setSize (900, 580);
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

    r.removeFromTop (4);
    auto row1 = r.removeFromTop (30);
    meterBox.setBounds (row1.removeFromLeft (150).reduced (2));
    keyBox.setBounds (row1.removeFromLeft (230).reduced (2));
    octBox.setBounds (row1.removeFromLeft (210).reduced (2));

    r.removeFromTop (4);
    auto row2 = r.removeFromTop (30);
    for (auto* b : { &analyseBtn, &shuffleBtn, &clearBtn })
        b->setBounds (row2.removeFromLeft (110).reduced (2));
    row2.removeFromLeft (20);
    origBtn.setBounds (row2.removeFromLeft (140).reduced (2));
    stopBtn.setBounds (row2.removeFromLeft (80).reduced (2));
    saveBtn.setBounds (row2.removeFromLeft (130).reduced (2));
    sendBtn.setBounds (row2.removeFromLeft (130).reduced (2));

    r.removeFromTop (6);
    infoLabel.setBounds (r.removeFromTop (22));
    bpmLabel.setBounds (r.removeFromTop (22));
    statusLabel.setBounds (r.removeFromBottom (20));
    r.removeFromTop (6);

    list.setBounds (r.removeFromLeft (260));
    r.removeFromLeft (10);
    auto rollArea = r.removeFromTop (r.getHeight() / 2);
    auto side = rollArea.removeFromRight (44);
    rollArea.removeFromRight (4);
    roll.setBounds (rollArea);
    plusBtn.setBounds (side.removeFromTop (30));
    side.removeFromTop (4);
    minusBtn.setBounds (side.removeFromTop (30));
    barsLabel.setBounds (side.removeFromTop (36));
    r.removeFromTop (8);
    details.setBounds (r);
}

double MelodyHelperEditor::barLength() const
{
    const auto m = meters[juce::jlimit (0, numMeters - 1, proc.meterIndex.load())];
    return m.num * 4.0 / m.den;
}

void MelodyHelperEditor::changeBars (int delta)
{
    if (! analysis.valid) return;
    proc.bars.store (juce::jlimit (1, 32, analysis.bars + delta));
    analyse();
}

void MelodyHelperEditor::analyse()
{
    proc.stopPreview();
    const double bar = barLength();
    roll.setBarLength (bar);
    NoteList raw = Analyzer::normalise (proc.getCapturedNotes(), bar);
    const Analysis detected = Analyzer::analyse (raw, bar);
    if (! detected.valid)
    {
        melody.clear(); variants.clear(); list.updateContent();
        infoLabel.setText (RU ("Нот пока нет. Запусти воспроизведение в FL или перетащи .mid файл в окно."), juce::dontSendNotification);
        return;
    }

    if (proc.bars.load() <= 0) proc.bars.store (juce::jlimit (1, 32, detected.bars));
    const int bars = proc.bars.load();

    melody = raw;
    Analyzer::fitLength (melody, bars * bar, bar, false);

    // тональность: только если выбрана вручную
    const int k = proc.keyChoice.load();
    int root = detected.keyRoot;
    bool minor = detected.minor;
    if (k > 0)
    {
        root = (k - 1) % 12;
        minor = k > 12;
        melody = Analyzer::transposeToKey (melody, detected.keyRoot, detected.minor, root, minor);
    }

    const int center = Analyzer::medianPitch (melody);
    Analyzer::foldOctaves (melody, proc.octaves.load(), center);

    analysis = Analyzer::analyse (melody, bar, bars);
    if (! analysis.valid) analysis = detected;
    Analyzer::setKey (analysis, root, minor);
    analysis.manualKey = k > 0;
    analysis.octaveLimit = proc.octaves.load();
    analysis.center = center;

    juce::String keyText = RU ("Тональность: ") + Analyzer::keyName (analysis);
    if (k > 0) keyText << RU (" (было ") << Analyzer::keyName (detected) << ")";
    infoLabel.setText (keyText + analysis.summary, juce::dontSendNotification);
    barsLabel.setText (juce::String (bars) + RU ("\nтакт."), juce::dontSendNotification);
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
    details.setText (v.kind + ": " + v.title + "\n\n" + v.description
                     + RU ("\n\nОценка: ") + juce::String ((int) std::lround (v.score * 100)) + "%  " + v.why
                     + RU ("\nТехника: ") + v.source
                     + RU ("\n\nОпыт жанра: ") + v.tip
                     + RU ("\n\nДлина: ") + juce::String ((int) std::lround (v.lengthBeats / analysis.beatsPerBar)) + RU (" такт(ов), нот: ")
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
    g.drawText (v.title, 12, 15, w - 60, 17, juce::Justification::left);
    // оценка критика: 5 точек
    const int filled = juce::jlimit (1, 5, (int) std::lround (v.score * 5.0));
    for (int i = 0; i < 5; ++i)
    {
        g.setColour (i < filled ? accent : dim.withAlpha (0.35f));
        g.fillEllipse ((float) (w - 52 + i * 9), (float) (h / 2 - 3), 6.0f, 6.0f);
    }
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

// ---- Перенос в паттерн через скрипт Piano Roll ----
void MelodyHelperEditor::sendToFL()
{
    const bool haveVariant = selected >= 0 && selected < (int) variants.size();
    if (! haveVariant && melody.empty())
    {
        statusLabel.setText (RU ("Сначала выбери вариант"), juce::dontSendNotification);
        return;
    }
    const NoteList& notes = haveVariant ? variants[(size_t) selected].notes : melody;
    const juce::String title = haveVariant ? variants[(size_t) selected].title : RU ("оригинал");

    auto docs = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    auto dataDir = docs.getChildFile ("Melody Helper");
    dataDir.createDirectory();
    auto dataFile = dataDir.getChildFile ("to_fl.json");

    juce::Array<juce::var> arr;
    for (auto& n : notes)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("p", n.pitch);
        o->setProperty ("s", n.start);
        o->setProperty ("l", n.length);
        o->setProperty ("v", (double) n.velocity);
        arr.add (juce::var (o));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("title", title);
    root->setProperty ("lengthBeats", haveVariant ? variants[(size_t) selected].lengthBeats : analysis.lengthBeats);
    root->setProperty ("notes", arr);
    dataFile.replaceWithText (juce::JSON::toString (juce::var (root)), false, false, "\n");

    // ставим/обновляем скрипт в папку скриптов Piano Roll
    auto scriptDir = docs.getChildFile ("Image-Line/FL Studio/Settings/Piano roll scripts");
    scriptDir.createDirectory();
    juce::String script = juce::String::fromUTF8 (BinaryData::MelodyHelper_pyscript_in, BinaryData::MelodyHelper_pyscript_inSize)
                              .replace ("@DATA_FILE@", dataFile.getFullPathName());
    const bool ok = scriptDir.getChildFile ("Melody Helper.pyscript").replaceWithText (script, false, false, "\n");

    statusLabel.setText (ok ? RU ("Готово: открой Piano Roll нужного паттерна → Tools → Scripting → Melody Helper")
                            : RU ("Не удалось записать скрипт в папку FL"),
                         juce::dontSendNotification);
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
