#include "PluginEditor.h"
#include "Analyzer.h"
#include "Generator.h"
#include "BinaryData.h"
#include "Chords.h"
#include "LineGen.h"

namespace
{
const juce::Colour panel = Theme::panel, accent = Theme::accent, textCol = Theme::text, dim = Theme::dim;
const juce::Colour kindRemove = Theme::removeCol, kindAdd = Theme::addCol, kindMove = Theme::moveCol;

struct Meter { int num, den; };
const Meter meters[] = { {2,4},{3,4},{4,4},{5,4},{6,4},{7,4},{3,8},{5,8},{6,8},{7,8},{9,8},{12,8} };
constexpr int numMeters = (int) (sizeof (meters) / sizeof (meters[0]));

juce::Colour kindColour (const juce::String& k)
{
    if (k == RU ("Убрать")) return kindRemove;
    if (k == RU ("Добавить")) return kindAdd;
    if (k == RU ("Новое")) return juce::Colour (0xff8e6ad8);
    return kindMove;
}
}

// ================= Piano roll =================
void PianoRollView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);
    if (notes.empty() && chordNotes.empty())
    {
        g.setColour (dim);
        g.drawText (RU ("Нет нот"), getLocalBounds(), juce::Justification::centred);
        return;
    }
    int lo = 127, hi = 0;
    for (auto& n : notes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    for (auto& n : chordNotes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    lo -= 2; hi += 2;
    const float rowH = r.getHeight() / (float) (hi - lo + 1);
    const float beatW = r.getWidth() / (float) length;

    g.setColour (textCol.withAlpha (0.07f));
    for (int b = 0; b <= (int) length; ++b)
        g.fillRect (r.getX() + b * beatW, r.getY(), 0.5f, r.getHeight());
    g.setColour (textCol.withAlpha (0.25f));
    for (double b = 0; b <= length + 0.001; b += juce::jmax (0.5, barLen))
        g.fillRect (r.getX() + (float) b * beatW, r.getY(), 1.5f, r.getHeight());

    // аккорды — полупрозрачные зелёные блоки под мелодией
    for (auto& n : chordNotes)
    {
        juce::Rectangle<float> nr (r.getX() + (float) n.start * beatW + 1.0f, r.getBottom() - (n.pitch - lo + 1) * rowH,
                                   juce::jmax (2.0f, (float) n.length * beatW - 2.0f), juce::jmax (2.0f, rowH - 1.0f));
        g.setColour (Theme::addCol.withAlpha (0.35f));
        g.fillRoundedRectangle (nr, 2.5f);
    }
    for (auto& n : notes)
    {
        juce::Rectangle<float> nr (r.getX() + (float) n.start * beatW, r.getBottom() - (n.pitch - lo + 1) * rowH,
                                   juce::jmax (2.0f, (float) n.length * beatW - 1.0f), juce::jmax (2.0f, rowH - 1.0f));
        g.setColour (accent.withAlpha (0.45f + 0.55f * n.velocity));
        g.fillRoundedRectangle (nr, 2.5f);
    }
    g.setColour (dim);
    g.setFont (12.0f);
    g.drawText (RU ("Потяни отсюда в плейлист FL — появится новый паттерн"), getLocalBounds().reduced (6, 3),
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
    setLookAndFeel (&lnf);
    auto setupLabel = [this] (juce::Label& l, float size, juce::Colour c)
    {
        l.setFont (juce::FontOptions (size));
        l.setColour (juce::Label::textColourId, c);
        addAndMakeVisible (l);
    };
    title.setText ("Melody Helper", juce::dontSendNotification);
    setupLabel (title, 21.0f, accent);
    title.setFont (juce::FontOptions (21.0f, juce::Font::bold));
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
    genreBox.onChange = [this] { proc.genre.store (genreBox.getSelectedItemIndex()); updateDrumStyle(); regenerate(); };
    addAndMakeVisible (genreBox);

    meterBox.addItem (RU ("Размер: как в проекте"), 1);
    for (int i = 0; i < numMeters; ++i)
        meterBox.addItem (RU ("Размер ") + juce::String (meters[i].num) + "/" + juce::String (meters[i].den), i + 2);
    meterBox.setSelectedId (juce::jlimit (-1, numMeters - 1, proc.meterIndex.load()) + 2, juce::dontSendNotification);
    meterBox.onChange = [this] { proc.meterIndex.store (meterBox.getSelectedId() - 2); analyse(); };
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
        playing = -2;
        proc.clearCaptured();
        chords.clear();
        proc.setChords ({});
        chordLane.setChords ({}, 4.0, 4.0, 0, false);
        melody.clear(); variants.clear(); analysis = {}; selected = -1; scratchMode = false;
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
        playing = -1;
        restartPreview (false);
        roll.setNotes (melody, analysis.lengthBeats);
        statusLabel.setText (RU ("Играет: оригинал"), juce::dontSendNotification);
    };
    stopBtn.setButtonText (RU ("Стоп"));
    stopBtn.onClick = [this] { playing = -2; proc.stopPreview(); statusLabel.setText (RU ("Остановлено"), juce::dontSendNotification); };
    saveBtn.setButtonText (RU ("Сохранить .mid"));
    saveBtn.onClick = [this]
    {
        const bool haveVariant = selected >= 0 && selected < (int) variants.size();
        if (! haveVariant && melody.empty() && chords.empty())
        {
            statusLabel.setText (RU ("Нечего сохранять: сначала «Анализ» или «+ Мелодия»"), juce::dontSendNotification);
            return;
        }
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Melody Helper");
        if (! dir.createDirectory())
        {
            statusLabel.setText (RU ("Не удалось создать папку ") + dir.getFullPathName(), juce::dontSendNotification);
            return;
        }
        const juce::String name = haveVariant ? variants[(size_t) selected].title : RU ("оригинал");
        int saved = 0;
        juce::File first;
        if (haveVariant || ! melody.empty())
        {
            const auto& notes = haveVariant ? variants[(size_t) selected].notes : melody;
            auto tmp = writeMidi (notes, analysis.lengthBeats, name);
            first = dir.getNonexistentChildFile (tmp.getFileNameWithoutExtension(), ".mid");
            if (tmp.copyFileTo (first)) ++saved;
        }
        if (! chords.empty())
        {
            auto ct = writeMidi (Chords::toNotes (chords, analysis.keyRoot, analysis.minor, 0.7f), analysis.lengthBeats, name + "_chords");
            auto dest = dir.getNonexistentChildFile (ct.getFileNameWithoutExtension(), ".mid");
            if (ct.copyFileTo (dest)) { ++saved; if (! first.exists()) first = dest; }
        }
        if (saved > 0)
        {
            statusLabel.setText (RU ("Сохранено файлов: ") + juce::String (saved) + " → " + dir.getFullPathName(), juce::dontSendNotification);
            first.revealToUser(); // открыть папку в проводнике
        }
        else statusLabel.setText (RU ("Ошибка записи в ") + dir.getFullPathName(), juce::dontSendNotification);
    };
    sendBtn.setButtonText (RU ("В паттерн FL"));
    sendBtn.setTooltip (RU ("Подготовить вариант для вставки в паттерн через Piano Roll → Tools → Scripting → Melody Helper"));
    sendBtn.onClick = [this] { sendToFL(); };
    // ---- звук ----
    soundTitle.setText (RU ("Звук"), juce::dontSendNotification);
    setupLabel (soundTitle, 14.0f, textCol);
    soundTitle.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    melodyToggle.setButtonText (RU ("Мелодия"));
    melodyToggle.setTooltip (RU ("Включить/выключить мелодию при прослушивании"));
    melodyToggle.setToggleState (proc.melodyOn.load(), juce::dontSendNotification);
    melodyToggle.onClick = [this] { proc.melodyOn.store (melodyToggle.getToggleState()); };
    addAndMakeVisible (melodyToggle);
    volLabel.setText (RU ("Громкость"), juce::dontSendNotification);
    setupLabel (volLabel, 13.0f, textCol);
    auto fillPresets = [] (juce::ComboBox& box)
    {
        juce::String group;
        const auto& list = Sounds::presets();
        for (int i = 0; i < (int) list.size(); ++i)
        {
            if (RU (list[(size_t) i].group) != group)
            {
                group = RU (list[(size_t) i].group);
                box.addSectionHeading (group);
            }
            box.addItem (RU (list[(size_t) i].name), i + 1);
        }
    };
    fillPresets (melSoundBox);
    fillPresets (chordSoundBox);
    melSoundBox.setSelectedId (proc.melodyPreset.load() + 1, juce::dontSendNotification);
    chordSoundBox.setSelectedId (proc.chordPreset.load() + 1, juce::dontSendNotification);
    melSoundBox.onChange = [this] { proc.melodyPreset.store (melSoundBox.getSelectedId() - 1); };
    chordSoundBox.onChange = [this] { proc.chordPreset.store (chordSoundBox.getSelectedId() - 1); };
    drumsToggle.setButtonText (RU ("Ударные"));
    drumsToggle.setTooltip (RU ("Бит жанра (бочка, снейр, клэп, хэты) вместе с прослушиванием"));
    drumsToggle.setToggleState (proc.drumsOn.load(), juce::dontSendNotification);
    drumsToggle.onClick = [this] { proc.drumsOn.store (drumsToggle.getToggleState()); };
    kitBox.addItemList (Sounds::drumKitNames(), 1);
    kitBox.setSelectedItemIndex (proc.drumKit.load(), juce::dontSendNotification);
    kitBox.onChange = [this] { proc.drumKit.store (kitBox.getSelectedItemIndex()); };
    drumLevelSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    drumLevelSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    drumLevelSlider.setRange (0.0, 1.5, 0.01);
    drumLevelSlider.setValue (proc.drumLevel.load(), juce::dontSendNotification);
    drumLevelSlider.setTooltip (RU ("Громкость ударных"));
    drumLevelSlider.onValueChange = [this] { proc.drumLevel.store ((float) drumLevelSlider.getValue()); };
    volSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    volSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
    volSlider.setColour (juce::Slider::textBoxTextColourId, textCol);
    volSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    volAttach = std::make_unique<juce::SliderParameterAttachment> (*proc.volume, volSlider);
    volSlider.setTextValueSuffix (" dB");
    for (auto* c : std::initializer_list<juce::Component*> { &melSoundBox, &chordSoundBox, &drumsToggle, &kitBox, &drumLevelSlider, &volSlider })
        addAndMakeVisible (c);
    updateDrumStyle();

    // ---- дорожка аккордов ----
    chordsTitle.setText (RU ("Аккорды"), juce::dontSendNotification);
    setupLabel (chordsTitle, 14.0f, textCol);
    chordsTitle.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    chordGenBtn.setButtonText (RU ("Сгенерировать"));
    chordGenBtn.setTooltip (RU ("Новые аккорды под мелодию в текущей тональности"));
    chordGenBtn.onClick = [this] { seed = juce::Random::getSystemRandom().nextInt64(); generateChords(); };
    arpBtn.setButtonText (RU ("+ Арпеджио"));
    arpBtn.setTooltip (RU ("Сгенерировать арпеджио по аккордам (появятся вверху списка)"));
    arpBtn.onClick = [this] { seed = juce::Random::getSystemRandom().nextInt64(); generateLines (true); };
    melGenBtn.setButtonText (RU ("+ Мелодия"));
    melGenBtn.setTooltip (RU ("Сочинить новые мелодии по аккордам (работает и без записанной мелодии)"));
    melGenBtn.onClick = [this] { seed = juce::Random::getSystemRandom().nextInt64(); generateLines (false); };
    chordsToggle.setButtonText (RU ("Аккорды"));
    chordsToggle.setTooltip (RU ("Включить/выключить аккорды при прослушивании"));
    chordsToggle.setToggleState (proc.chordsInPreview.load(), juce::dontSendNotification);
    chordsToggle.onClick = [this] { proc.chordsInPreview.store (chordsToggle.getToggleState()); restartPreview (true); };
    addAndMakeVisible (chordsToggle);
    advSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    advSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    advSlider.setRange (0.0, 1.0, 0.01);
    advSlider.setValue (proc.adventurous.load(), juce::dontSendNotification);
    advSlider.onValueChange = [this] { proc.adventurous.store ((float) advSlider.getValue()); };
    advSlider.onDragEnd = [this] { generateChords(); };
    addAndMakeVisible (advSlider);
    advLeft.setText (RU ("Обычные"), juce::dontSendNotification);
    advRight.setText (RU ("Смелые"), juce::dontSendNotification);
    setupLabel (advLeft, 12.0f, dim);
    setupLabel (advRight, 12.0f, dim);
    advLeft.setJustificationType (juce::Justification::centredRight);
    chordLane.onChanged = [this] { chords = chordLane.getChords(); chordsChanged(); };
    chordLane.onAudition = [this] (const std::vector<int>& pitches, bool on) { proc.auditionNotes (pitches, on); };
    addAndMakeVisible (chordLane);

    for (auto* b : { &clearBtn, &analyseBtn, &shuffleBtn, &origBtn, &stopBtn, &saveBtn, &sendBtn, &plusBtn, &minusBtn, &chordGenBtn, &arpBtn, &melGenBtn })
        addAndMakeVisible (b);
    analyseBtn.setColour (juce::TextButton::buttonColourId, accent);
    analyseBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    sendBtn.setColour (juce::TextButton::buttonColourId, Theme::accentSoft);
    sendBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);

    list.setModel (this);
    list.setRowHeight (34);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (list);

    details.setMultiLine (true);
    details.setReadOnly (true);
    details.setCaretVisible (false);
    details.setColour (juce::TextEditor::backgroundColourId, panel);
    details.setColour (juce::TextEditor::highlightColourId, Theme::accentSoft.withAlpha (0.4f));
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
    setResizeLimits (900, 660, 1600, 1100);
    setSize (1000, 730);
    startTimerHz (5);

    if (proc.getCapturedCount() > 0) analyse();
}

MelodyHelperEditor::~MelodyHelperEditor()
{
    stopTimer();
    list.setModel (nullptr);
    setLookAndFeel (nullptr);
}

void MelodyHelperEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (Theme::bgTop, 0, 0, Theme::bgBottom, 0, (float) getHeight(), false));
    g.fillAll();
    // мягкие «облака»
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.fillEllipse ((float) getWidth() * 0.55f, -80.0f, (float) getWidth() * 0.6f, 220.0f);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.fillEllipse (-120.0f, (float) getHeight() * 0.7f, (float) getWidth() * 0.5f, 260.0f);
    // подложка списка
    g.setColour (panel);
    g.fillRoundedRectangle (list.getBounds().toFloat().expanded (2.0f), 8.0f);
}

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
    meterBox.setBounds (row1.removeFromLeft (190).reduced (2));
    keyBox.setBounds (row1.removeFromLeft (230).reduced (2));
    octBox.setBounds (row1.removeFromLeft (210).reduced (2));

    r.removeFromTop (4);
    auto row3 = r.removeFromTop (30);
    soundTitle.setBounds (row3.removeFromLeft (48));
    melodyToggle.setBounds (row3.removeFromLeft (92));
    melSoundBox.setBounds (row3.removeFromLeft (128).reduced (2));
    row3.removeFromLeft (8);
    chordsToggle.setBounds (row3.removeFromLeft (92));
    chordSoundBox.setBounds (row3.removeFromLeft (128).reduced (2));
    row3.removeFromLeft (8);
    drumsToggle.setBounds (row3.removeFromLeft (92));
    kitBox.setBounds (row3.removeFromLeft (112).reduced (2));
    drumLevelSlider.setBounds (row3.removeFromLeft (60));
    row3.removeFromLeft (6);
    volLabel.setBounds (row3.removeFromLeft (66));
    volSlider.setBounds (row3.reduced (0, 3));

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
    const int detailsH = juce::jmax (100, r.getHeight() / 4);
    // аккорды — сразу над piano roll
    auto chordBar = r.removeFromTop (26);
    chordsTitle.setBounds (chordBar.removeFromLeft (80));
    chordGenBtn.setBounds (chordBar.removeFromLeft (130).reduced (1));
    chordBar.removeFromLeft (8);
    arpBtn.setBounds (chordBar.removeFromLeft (115).reduced (1));
    melGenBtn.setBounds (chordBar.removeFromLeft (110).reduced (1));
    advRight.setBounds (chordBar.removeFromRight (60));
    advSlider.setBounds (chordBar.removeFromRight (140));
    advLeft.setBounds (chordBar.removeFromRight (70));
    r.removeFromTop (2);
    auto lane = r.removeFromTop (58);
    lane.removeFromRight (48);
    chordLane.setBounds (lane);
    r.removeFromTop (2);
    auto rollArea = r.removeFromTop (r.getHeight() - detailsH - 8);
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

void MelodyHelperEditor::updateDrumStyle()
{
    const auto name = genreBox.getText();
    int style = Generator::genreFamily (genreBox.getSelectedItemIndex());
    if (name == RU ("Трэп") || name == RU ("Дрилл") || name == "Phonk") style = 6;
    else if (name == "Drum and Bass") style = 7;
    proc.drumStyle.store (style);
}

double MelodyHelperEditor::barLength() const
{
    const int mi = proc.meterIndex.load();
    if (mi < 0) return proc.getHostMeterNum() * 4.0 / juce::jmax (1, proc.getHostMeterDen());
    const auto m = meters[juce::jlimit (0, numMeters - 1, mi)];
    return m.num * 4.0 / m.den;
}

// ---- аккорды ----
NoteList MelodyHelperEditor::withChords (const NoteList& n) const
{
    if (! proc.chordsInPreview.load() || chords.empty()) return n;
    NoteList out = n;
    auto cn = Chords::toNotes (chords, analysis.keyRoot, analysis.minor, 0.45f);
    out.insert (out.end(), cn.begin(), cn.end());
    return out;
}

void MelodyHelperEditor::restartPreview (bool keepPosition)
{
    if (playing == -2 || ! analysis.valid) return;
    if (playing == -1) proc.startPreview (withChords (melody), analysis.lengthBeats, keepPosition);
    else if (playing < (int) variants.size())
        proc.startPreview (withChords (variants[(size_t) playing].notes), variants[(size_t) playing].lengthBeats, keepPosition);
}

bool MelodyHelperEditor::ensureAnalysis()
{
    if (analysis.valid) return true;
    // мелодии нет — создаём пустую фразу в выбранной тональности
    scratchMode = true;
    const double bar = barLength();
    if (proc.bars.load() <= 0) proc.bars.store (4);
    const int k = proc.keyChoice.load();
    Analysis a;
    Analyzer::setKey (a, k > 0 ? (k - 1) % 12 : 9, k > 0 ? k > 12 : true);
    a.beatsPerBar = bar;
    a.bars = proc.bars.load();
    a.lengthBeats = a.bars * bar;
    a.density = 0; a.center = 69; a.valid = true;
    a.manualKey = k > 0;
    analysis = a;
    roll.setBarLength (bar);
    proc.setBarLength (bar);
    roll.setNotes ({}, a.lengthBeats);
    barsLabel.setText (juce::String (a.bars) + RU ("\nтакт."), juce::dontSendNotification);
    infoLabel.setText (RU ("Без записанной мелодии · тональность: ") + Analyzer::keyName (a)
                       + RU (" · тактов: ") + juce::String (a.bars), juce::dontSendNotification);
    updateBpmText();
    return true;
}

void MelodyHelperEditor::generateLines (bool arpeggio)
{
    ensureAnalysis();
    if (chords.empty()) generateChords();
    auto lines = arpeggio ? LineGen::arpeggios (chords, analysis, proc.genre.load(), seed)
                          : LineGen::melodies (chords, analysis, proc.genre.load(), seed);
    if (lines.empty()) return;
    // убираем прошлые сгенерированные линии того же типа
    const juce::String src = lines.front().source;
    variants.erase (std::remove_if (variants.begin(), variants.end(), [&] (const Variant& v) { return v.source == src; }), variants.end());
    variants.insert (variants.begin(), lines.begin(), lines.end());
    list.updateContent();
    list.selectRow (0);
    list.scrollToEnsureRowIsOnscreen (0);
    showVariant (0);
    playSelected();
}

void MelodyHelperEditor::generateChords()
{
    if (! analysis.valid) return;
    chords = Chords::generate (melody, analysis, proc.adventurous.load(), seed);
    chordsChanged();
}

void MelodyHelperEditor::chordsChanged()
{
    chordKeyRoot = analysis.keyRoot; chordKeyMinor = analysis.minor; chordLen = analysis.lengthBeats;
    proc.setChords (chords);
    chordLane.setChords (chords, analysis.lengthBeats, analysis.beatsPerBar, analysis.keyRoot, analysis.minor);
    roll.setChordNotes (Chords::toNotes (chords, analysis.keyRoot, analysis.minor));
    restartPreview (true);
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
    proc.setBarLength (bar);
    NoteList raw = Analyzer::normalise (proc.getCapturedNotes(), bar);
    const Analysis detected = Analyzer::analyse (raw, bar);
    if (! detected.valid && scratchMode)
    {
        analysis = {};
        melody.clear();
        ensureAnalysis();
        generateChords();
        return;
    }
    if (detected.valid) scratchMode = false;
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

    // аккорды: сохраняем ступени, если длина та же; иначе генерируем заново
    chords = proc.getChords();
    double total = 0;
    for (auto& c : chords) total += c.length;
    if (chords.empty() || std::abs (total - analysis.lengthBeats) > 1e-3) generateChords();
    else chordsChanged();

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
    playing = selected;
    restartPreview (false);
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
    if (proc.isPausedWithHost() && ! statusLabel.getText().startsWith (RU ("Пауза")))
        statusLabel.setText (RU ("Пауза вместе с FL — нажми Play в FL, чтобы продолжить"), juce::dontSendNotification);
    else if (! proc.isPausedWithHost() && statusLabel.getText().startsWith (RU ("Пауза")))
        statusLabel.setText (proc.isPreviewing() ? RU ("Играет вместе с FL") : juce::String(), juce::dontSendNotification);
    if (proc.meterIndex.load() < 0 && (proc.getHostMeterNum() != lastHostNum || proc.getHostMeterDen() != lastHostDen))
    {
        lastHostNum = proc.getHostMeterNum();
        lastHostDen = proc.getHostMeterDen();
        if (analysis.valid) analyse();
    }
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
        statusLabel.setText (RU ("Сначала «Анализ» или «+ Мелодия», потом выбери вариант"), juce::dontSendNotification);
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
    juce::Array<juce::var> carr;
    for (auto& n : Chords::toNotes (chords, analysis.keyRoot, analysis.minor, 0.7f))
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("p", n.pitch);
        o->setProperty ("s", n.start);
        o->setProperty ("l", n.length);
        o->setProperty ("v", (double) n.velocity);
        carr.add (juce::var (o));
    }
    root->setProperty ("chords", carr);
    dataFile.replaceWithText (juce::JSON::toString (juce::var (root)), false, false, "\n");

    // ставим/обновляем скрипт в папку скриптов Piano Roll.
    // Путь к данным пишем в виде \uXXXX — скрипт остаётся чистым ASCII (кириллица в имени пользователя не ломает его)
    auto scriptDir = docs.getChildFile ("Image-Line/FL Studio/Settings/Piano roll scripts");
    scriptDir.createDirectory();
    juce::String escaped;
    for (auto c : dataFile.getFullPathName())
    {
        if (c == '\\') escaped << "\\\\";
        else if (c < 128) escaped << juce::String::charToString (c);
        else escaped << "\\u" << juce::String::toHexString ((int) c).paddedLeft ('0', 4);
    }
    juce::String script = juce::String::fromUTF8 (BinaryData::MelodyHelper_pyscript_in, BinaryData::MelodyHelper_pyscript_inSize)
                              .replace ("@DATA_FILE@", escaped);
    const auto scriptFile = scriptDir.getChildFile ("Melody Helper.pyscript");
    const bool ok = scriptFile.replaceWithText (script, false, false, "\n");
    // копия данных рядом со скриптом — запасной путь
    scriptDir.getChildFile ("melody_helper_data.json").replaceWithText (dataFile.loadFileAsString(), false, false, "\n");

    statusLabel.setText (ok ? RU ("Готово к вставке: «") + title + RU ("» — шаги в окне подсказки")
                            : RU ("Не удалось записать скрипт: ") + scriptFile.getFullPathName(),
                         juce::dontSendNotification);
    if (ok)
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, RU ("Вставка в паттерн FL"),
            RU ("Плагин VST не может сам создавать паттерны в FL — это делает скрипт Piano Roll (уже установлен).\n\n"
                "1. В FL нажми F4 — выберется новый пустой паттерн (или выбери нужный).\n"
                "2. Открой Piano Roll канала, куда вставить (например, этот Melody Helper или любой синт).\n"
                "3. В Piano Roll: меню (стрелка слева вверху) → Tools → Scripting → Melody Helper.\n"
                "4. Выбери «Мелодия + аккорды» / «Только мелодия» / «Только аккорды» и нажми Accept.\n\n"
                "Паттерн появится в списке паттернов — перетащи его на дорожку плейлиста.\n"
                "Быстрее: просто перетащи мини piano roll из плагина прямо в плейлист — FL сам создаст новый паттерн."),
            "OK", this);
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
