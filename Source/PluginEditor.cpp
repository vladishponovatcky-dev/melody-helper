#include "PluginEditor.h"
#include "Analyzer.h"
#include "Generator.h"
#include "BinaryData.h"
#include "Chords.h"
#include "LineGen.h"

namespace
{
const juce::Colour& panel = Theme::panel;
const juce::Colour& accent = Theme::accent;
const juce::Colour& textCol = Theme::text;
const juce::Colour& dim = Theme::dim;

struct Meter { int num, den; };
const Meter meters[] = { {2,4},{3,4},{4,4},{5,4},{6,4},{7,4},{3,8},{5,8},{6,8},{7,8},{9,8},{12,8} };
constexpr int numMeters = (int) (sizeof (meters) / sizeof (meters[0]));

juce::Colour kindColour (const juce::String& k)
{
    if (k == RU ("Убрать")) return Theme::removeCol;
    if (k == RU ("Добавить")) return Theme::addCol;
    if (k == RU ("Новое")) return Theme::newCol;
    return Theme::moveCol;
}
}

// ================= Piano roll =================
void PianoRollView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Theme::panel);
    g.fillRoundedRectangle (r, 8.0f);
    if (topBand > 0)
    {
        g.setColour (textCol.withAlpha (Theme::dark ? 0.04f : 0.03f));
        g.fillRoundedRectangle (r.withHeight ((float) topBand), 8.0f);
    }
    if (notes.empty() && chordNotes.empty())
    {
        g.setColour (dim);
        g.setFont (Theme::font (13.0f));
        g.drawText (RU ("Здесь появятся ноты"), getLocalBounds(), juce::Justification::centred);
        return;
    }
    int lo = 127, hi = 0;
    for (auto& n : notes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    for (auto& n : chordNotes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    lo -= 2; hi += 2;
    const auto full = r;
    r = r.withTrimmedTop ((float) topBand).reduced (0.0f, 4.0f);
    const float rowH = r.getHeight() / (float) (hi - lo + 1);
    const float beatW = r.getWidth() / (float) length;

    // чёрные клавиши — чуть темнее строки
    for (int p = lo; p <= hi; ++p)
    {
        const int pc = p % 12;
        if (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10)
        {
            g.setColour (textCol.withAlpha (Theme::dark ? 0.035f : 0.025f));
            g.fillRect (r.getX(), r.getBottom() - (p - lo + 1) * rowH, r.getWidth(), rowH);
        }
    }
    g.setColour (textCol.withAlpha (0.05f));
    for (int b = 0; b <= (int) length; ++b)
        g.fillRect (r.getX() + b * beatW, r.getY(), 1.0f, r.getHeight());
    g.setColour (textCol.withAlpha (0.14f));
    for (double b = 0; b <= length + 0.001; b += juce::jmax (0.5, barLen))
        g.fillRect (r.getX() + (float) b * beatW, full.getY(), 1.0f, full.getHeight());

    // аккорды — мягкие зелёные блоки под мелодией
    for (auto& n : chordNotes)
    {
        juce::Rectangle<float> nr (r.getX() + (float) n.start * beatW + 1.0f, r.getBottom() - (n.pitch - lo + 1) * rowH,
                                   juce::jmax (2.0f, (float) n.length * beatW - 2.0f), juce::jmax (2.0f, rowH - 1.0f));
        g.setColour (Theme::addCol.withAlpha (0.22f));
        g.fillRoundedRectangle (nr, 3.0f);
    }
    for (auto& n : notes)
    {
        juce::Rectangle<float> nr (r.getX() + (float) n.start * beatW, r.getBottom() - (n.pitch - lo + 1) * rowH,
                                   juce::jmax (3.0f, (float) n.length * beatW - 1.5f), juce::jmax (3.0f, rowH - 1.0f));
        g.setColour (accent.withAlpha (0.55f + 0.45f * n.velocity));
        g.fillRoundedRectangle (nr, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.fillRoundedRectangle (nr.withHeight (juce::jmin (2.0f, nr.getHeight() * 0.3f)), 1.0f);
    }
    g.setColour (dim.withAlpha (0.8f));
    g.setFont (Theme::font (11.5f));
    g.drawText (RU ("Перетащи в плейлист FL, и появится новый паттерн"), getLocalBounds().reduced (10, 6),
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
    Theme::apply (ses.darkTheme);
    lnf.refresh();
    setLookAndFeel (&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
    auto setupLabel = [this] (juce::Label& l, float size, juce::Colour)
    {
        l.setFont (Theme::font (size));
        addAndMakeVisible (l);
    };
    title.setText ("Melody Helper", juce::dontSendNotification);
    setupLabel (title, 18.0f, textCol);
    title.setFont (Theme::fontBold (18.0f));
    versionLabel.setText ("0.7", juce::dontSendNotification);
    setupLabel (versionLabel, 11.0f, dim);
    versionLabel.setFont (Theme::fontMed (11.0f));
    for (auto* l : { &variantsTitle, &rollTitle, &detailsTitle })
    {
        setupLabel (*l, 13.0f, textCol);
        l->setFont (Theme::fontBold (13.0f));
    }
    variantsTitle.setText (RU ("Варианты"), juce::dontSendNotification);
    rollTitle.setText (RU ("Мелодия и аккорды"), juce::dontSendNotification);
    detailsTitle.setText (RU ("Подробно"), juce::dontSendNotification);
    setupLabel (infoLabel, 12.5f, textCol);
    infoLabel.setMinimumHorizontalScale (0.8f);
    setupLabel (bpmLabel, 12.5f, accent);
    bpmLabel.setFont (Theme::fontMed (12.5f));
    bpmLabel.setJustificationType (juce::Justification::centredRight);
    setupLabel (statusLabel, 12.0f, dim);
    themeBtn.setTooltip (RU ("Светлая / тёмная тема"));
    themeBtn.onClick = [this] { ses.darkTheme = ! ses.darkTheme; applyTheme(); };
    Theme::setStyle (themeBtn, "ghost");
    addAndMakeVisible (themeBtn);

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
    keyBox.onChange = [this] { proc.keyChoice.store (keyBox.getSelectedId() - 1); changeKey(); };
    addAndMakeVisible (keyBox);

    octBox.addItem (RU ("Октавы: без ограничений"), 1);
    octBox.addItem (RU ("В пределах 1 октавы"), 2);
    octBox.addItem (RU ("В пределах 2 октав"), 3);
    octBox.addItem (RU ("В пределах 3 октав"), 4);
    octBox.setSelectedId (1 + proc.octaves.load(), juce::dontSendNotification);
    octBox.onChange = [this] { proc.octaves.store (octBox.getSelectedId() - 1); analyse(); };
    addAndMakeVisible (octBox);

    Theme::setIcon (plusBtn, "plus");
    plusBtn.setTooltip (RU ("Добавить такт"));
    plusBtn.onClick = [this] { changeBars (1); };
    Theme::setIcon (minusBtn, "minus");
    minusBtn.setTooltip (RU ("Убрать такт"));
    minusBtn.onClick = [this] { changeBars (-1); };
    barsLabel.setJustificationType (juce::Justification::centred);
    barsLabel.setFont (Theme::fontMed (11.5f));
    barsLabel.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (barsLabel);

    recordToggle.setButtonText (RU ("Запись нот"));
    recordToggle.setToggleState (proc.recording.load(), juce::dontSendNotification);
    recordToggle.onClick = [this] { proc.recording.store (recordToggle.getToggleState()); };
    passToggle.setButtonText (RU ("Звук дорожки"));
    passToggle.setToggleState (proc.passThrough.load(), juce::dontSendNotification);
    passToggle.onClick = [this] { proc.passThrough.store (passToggle.getToggleState()); };
    for (auto* t : { &recordToggle, &passToggle })
        addAndMakeVisible (t);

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
    origBtn.setButtonText (RU ("Оригинал"));
    origBtn.setTooltip (RU ("Послушать записанную мелодию"));
    Theme::setIcon (origBtn, "play");
    origBtn.onClick = [this]
    {
        if (melody.empty()) return;
        playing = -1;
        restartPreview (false);
        roll.setNotes (melody, analysis.lengthBeats);
        statusLabel.setText (RU ("Играет: оригинал"), juce::dontSendNotification);
    };
    Theme::setIcon (stopBtn, "stop");
    stopBtn.setTooltip (RU ("Остановить прослушивание"));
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
    setupLabel (soundTitle, 13.0f, textCol);
    soundTitle.setFont (Theme::fontBold (13.0f));
    melodyToggle.setButtonText (RU ("Мелодия"));
    melodyToggle.setTooltip (RU ("Включить/выключить мелодию при прослушивании"));
    melodyToggle.setToggleState (proc.melodyOn.load(), juce::dontSendNotification);
    melodyToggle.onClick = [this] { proc.melodyOn.store (melodyToggle.getToggleState()); };
    addAndMakeVisible (melodyToggle);
    volLabel.setText (RU ("Громкость"), juce::dontSendNotification);
    setupLabel (volLabel, 12.5f, textCol);
    volLabel.setColour (juce::Label::textColourId, dim);
    volLabel.setJustificationType (juce::Justification::centredRight);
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
    volSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 50, 20);
    volAttach = std::make_unique<juce::SliderParameterAttachment> (*proc.volume, volSlider);
    volSlider.setTextValueSuffix (" dB");
    for (auto* c : std::initializer_list<juce::Component*> { &melSoundBox, &chordSoundBox, &drumsToggle, &kitBox, &drumLevelSlider, &volSlider })
        addAndMakeVisible (c);
    updateDrumStyle();

    // ---- дорожка аккордов ----
    chordsTitle.setText (RU ("Аккорды"), juce::dontSendNotification);
    setupLabel (chordsTitle, 13.0f, textCol);
    chordsTitle.setFont (Theme::fontMed (12.5f));
    chordGenBtn.setButtonText (RU ("Сгенерировать"));
    chordGenBtn.setTooltip (RU ("Новые аккорды под мелодию в текущей тональности"));
    chordGenBtn.onClick = [this] { seed = juce::Random::getSystemRandom().nextInt64(); generateChords(); };
    arpBtn.setButtonText (RU ("Арпеджио"));
    Theme::setIcon (arpBtn, "plus");
    arpBtn.setTooltip (RU ("Сгенерировать арпеджио по аккордам (появятся вверху списка)"));
    arpBtn.onClick = [this] { seed = juce::Random::getSystemRandom().nextInt64(); generateLines (true); };
    melGenBtn.setButtonText (RU ("Мелодия"));
    Theme::setIcon (melGenBtn, "plus");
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
    advLeft.setColour (juce::Label::textColourId, dim);
    advRight.setColour (juce::Label::textColourId, dim);
    advLeft.setJustificationType (juce::Justification::centredRight);
    chordLane.onChanged = [this] { chords = chordLane.getChords(); chordsChanged(); };
    chordLane.onAudition = [this] (const std::vector<int>& pitches, bool on) { proc.auditionNotes (pitches, on); };
    chordLane.onDragging = [this] { roll.setChordNotes (Chords::toNotes (chordLane.getChords(), analysis.keyRoot, analysis.minor)); };
    chordLane.setTooltip (RU ("Аккорды: колесо мыши над нотами = сменить аккорд, Shift+колесо = тип, "
                              "тянуть синюю границу = длина, зажать название = послушать, ПКМ = разделить/объединить"));
    roll.topBand = chordLane.band;
    roll.onWheel = [this] (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        chordLane.mouseWheelMove (e.getEventRelativeTo (&chordLane), w);
    };

    for (auto* b : { &clearBtn, &analyseBtn, &shuffleBtn, &origBtn, &stopBtn, &saveBtn, &sendBtn, &plusBtn, &minusBtn, &chordGenBtn, &arpBtn, &melGenBtn })
        addAndMakeVisible (b);
    Theme::setStyle (analyseBtn, "primary");
    Theme::setStyle (sendBtn, "primary");

    list.setModel (this);
    list.setRowHeight (46);
    list.setOutlineThickness (0);
    addAndMakeVisible (list);

    details.setMultiLine (true);
    details.setReadOnly (true);
    details.setCaretVisible (false);
    details.setFont (Theme::font (13.5f));
    details.setBorder ({ 0, 0, 0, 0 });
    details.setScrollbarsShown (true);
    addAndMakeVisible (details);

    roll.makeMidiFile = [this]
    {
        if (selected >= 0 && selected < (int) variants.size())
            return writeMidi (variants[(size_t) selected].notes, variants[(size_t) selected].lengthBeats, variants[(size_t) selected].title);
        return writeMidi (melody, analysis.lengthBeats, "original");
    };
    addAndMakeVisible (roll);
    addAndMakeVisible (chordLane);   // поверх piano roll

    infoLabel.setText (RU ("Запусти воспроизведение в FL — ноты этой дорожки запишутся. Или перетащи сюда .mid файл. Потом нажми «Анализ»."),
                       juce::dontSendNotification);
    updateBpmText();
    setResizable (true, true);
    setResizeLimits (980, 680, 1700, 1150);
    setSize (1080, 760);
    applyTheme();
    startTimerHz (5);

    lastSessionLoads = proc.sessionLoads.load();
    if (analysis.valid) restoreFromSession();      // окно открыли снова — всё как было
    else if (proc.getCapturedCount() > 0) analyse();
}

// Вернуть на экран всё, что было до закрытия окна (или из сохранённого проекта)
void MelodyHelperEditor::restoreFromSession()
{
    const double bar = analysis.valid ? analysis.beatsPerBar : barLength();
    roll.setBarLength (bar);
    proc.setBarLength (bar);
    if (chords.empty()) chords = proc.getChords();
    chordLane.setChords (chords, analysis.lengthBeats, analysis.beatsPerBar, analysis.keyRoot, analysis.minor);
    roll.setChordNotes (Chords::toNotes (chords, analysis.keyRoot, analysis.minor));
    barsLabel.setText (juce::String (analysis.bars) + RU ("\nтакт."), juce::dontSendNotification);
    list.updateContent();
    if (selected >= 0 && selected < (int) variants.size())
    {
        list.selectRow (selected, true, true);
        showVariant (selected);
    }
    else
    {
        list.deselectAllRows();
        roll.setNotes (melody, analysis.lengthBeats);
        details.setText (ses.details.isNotEmpty() ? ses.details
                                                  : RU ("Нажми на вариант слева, и он сразу заиграет."));
    }
    if (ses.listScroll > 0) list.getVerticalScrollBar().setCurrentRangeStart (ses.listScroll);
    infoLabel.setText (ses.info.isNotEmpty() ? ses.info : analysis.summary, juce::dontSendNotification);
    statusLabel.setText (proc.isPreviewing() && playing >= 0 && playing < (int) variants.size()
                             ? RU ("Играет: ") + variants[(size_t) playing].title
                             : RU ("Вариантов: ") + juce::String ((int) variants.size()),
                         juce::dontSendNotification);
    updateBpmText();
}

void MelodyHelperEditor::saveTexts()
{
    ses.info = infoLabel.getText();
    ses.details = details.getText();
    ses.listScroll = (int) list.getVerticalScrollBar().getCurrentRangeStart();
}

void MelodyHelperEditor::applyTheme()
{
    Theme::apply (ses.darkTheme);
    lnf.refresh();
    themeBtn.setButtonText (ses.darkTheme ? RU ("Светлая") : RU ("Тёмная"));
    for (auto* l : { &title, &infoLabel, &variantsTitle, &rollTitle, &detailsTitle, &soundTitle })
        l->setColour (juce::Label::textColourId, Theme::text);
    for (auto* l : { &statusLabel, &versionLabel, &advLeft, &advRight, &volLabel, &barsLabel, &chordsTitle })
        l->setColour (juce::Label::textColourId, Theme::dim);
    bpmLabel.setColour (juce::Label::textColourId, Theme::accent);
    details.applyColourToAllText (Theme::text);
    details.setColour (juce::TextEditor::textColourId, Theme::text);
    // обновить цвета у всех детей
    std::function<void (juce::Component&)> refreshAll = [&] (juce::Component& c)
    {
        c.sendLookAndFeelChange();
        c.repaint();
    };
    refreshAll (*this);
}

MelodyHelperEditor::~MelodyHelperEditor()
{
    saveTexts();
    stopTimer();
    if (&juce::LookAndFeel::getDefaultLookAndFeel() == &lnf)
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    list.setModel (nullptr);
    setLookAndFeel (nullptr);
}

void MelodyHelperEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
    for (auto& c : cards)
        Theme::drawCard (g, c.toFloat());

    // логотип: скруглённый квадрат с «нотными» столбиками
    auto logo = juce::Rectangle<float> (14.0f, 20.0f, 28.0f, 28.0f);
    g.setGradientFill (juce::ColourGradient (Theme::accent.brighter (0.15f), logo.getX(), logo.getY(),
                                             Theme::newCol, logo.getRight(), logo.getBottom(), false));
    g.fillRoundedRectangle (logo, 8.0f);
    g.setColour (juce::Colours::white);
    const float hs[] = { 8.0f, 14.0f, 10.0f, 16.0f };
    for (int i = 0; i < 4; ++i)
        g.fillRoundedRectangle (logo.getX() + 6.0f + i * 4.5f, logo.getCentreY() + 8.0f - hs[i], 2.6f, hs[i], 1.3f);

    // счётчик вариантов в заголовке
    if (! variants.empty())
    {
        auto tb = variantsTitle.getBounds();
        const auto txt = juce::String ((int) variants.size());
        g.setFont (Theme::fontMed (11.0f));
        const float w = juce::GlyphArrangement::getStringWidth (Theme::fontMed (11.0f), txt) + 12.0f;
        juce::Rectangle<float> pill ((float) tb.getX() + 74.0f, (float) tb.getCentreY() - 9.0f, w, 18.0f);
        g.setColour (Theme::accentSoft);
        g.fillRoundedRectangle (pill, 9.0f);
        g.setColour (Theme::accent);
        g.drawText (txt, pill, juce::Justification::centred);
    }
}

void MelodyHelperEditor::resized()
{
    cards.clear();
    const int m = 14, gap = 12, pad = 12;
    auto r = getLocalBounds().reduced (m);

    // ---- шапка ----
    auto head = r.removeFromTop (40);
    head.removeFromLeft (38);
    title.setBounds (head.removeFromLeft (138));
    versionLabel.setBounds (head.removeFromLeft (34).withTrimmedTop (4));
    themeBtn.setBounds (head.removeFromRight (90).reduced (0, 5));
    head.removeFromRight (8);
    passToggle.setBounds (head.removeFromRight (140));
    recordToggle.setBounds (head.removeFromRight (128));
    head.removeFromLeft (10);
    genreBox.setBounds (head.removeFromLeft (190).reduced (0, 4));
    head.removeFromLeft (8);
    sourceBox.setBounds (head.removeFromLeft (210).reduced (0, 4));
    r.removeFromTop (10);

    // ---- строка настроек ----
    auto tool = r.removeFromTop (50);
    cards.push_back (tool);
    tool = tool.reduced (pad, 9);
    meterBox.setBounds (tool.removeFromLeft (180));
    tool.removeFromLeft (8);
    keyBox.setBounds (tool.removeFromLeft (220));
    tool.removeFromLeft (8);
    octBox.setBounds (tool.removeFromLeft (200));
    tool.removeFromLeft (12);
    bpmLabel.setBounds (tool);
    r.removeFromTop (gap);

    // ---- низ: звук + статус ----
    statusLabel.setBounds (r.removeFromBottom (18).withTrimmedLeft (4));
    r.removeFromBottom (6);
    auto foot = r.removeFromBottom (54);
    cards.push_back (foot);
    foot = foot.reduced (pad, 11);
    soundTitle.setBounds (foot.removeFromLeft (44));
    melodyToggle.setBounds (foot.removeFromLeft (100));
    melSoundBox.setBounds (foot.removeFromLeft (122));
    foot.removeFromLeft (16);
    chordsToggle.setBounds (foot.removeFromLeft (100));
    chordSoundBox.setBounds (foot.removeFromLeft (122));
    foot.removeFromLeft (16);
    drumsToggle.setBounds (foot.removeFromLeft (100));
    kitBox.setBounds (foot.removeFromLeft (104));
    foot.removeFromLeft (6);
    drumLevelSlider.setBounds (foot.removeFromLeft (64));
    foot.removeFromLeft (8);
    volLabel.setBounds (foot.removeFromLeft (70));
    foot.removeFromLeft (4);
    volSlider.setBounds (foot);
    r.removeFromBottom (gap);

    // ---- слева: варианты ----
    auto side = r.removeFromLeft (300);
    cards.push_back (side);
    side = side.reduced (pad);
    variantsTitle.setBounds (side.removeFromTop (22));
    side.removeFromTop (6);
    auto btns = side.removeFromTop (32);
    const int bw = (btns.getWidth() - 12) / 3;
    analyseBtn.setBounds (btns.removeFromLeft (bw));
    btns.removeFromLeft (6);
    shuffleBtn.setBounds (btns.removeFromLeft (bw));
    btns.removeFromLeft (6);
    clearBtn.setBounds (btns);
    side.removeFromTop (8);
    list.setBounds (side);
    r.removeFromLeft (gap);

    // ---- подробно ----
    auto det = r.removeFromBottom (juce::jmax (120, r.getHeight() / 3));
    cards.push_back (det);
    det = det.reduced (pad);
    detailsTitle.setBounds (det.removeFromTop (20));
    det.removeFromTop (4);
    details.setBounds (det);
    r.removeFromBottom (gap);

    // ---- мелодия + аккорды в одном окне ----
    cards.push_back (r);
    auto rc = r.reduced (pad);
    auto rh = rc.removeFromTop (30);
    rollTitle.setBounds (rh.removeFromLeft (160));
    sendBtn.setBounds (rh.removeFromRight (124));
    rh.removeFromRight (6);
    saveBtn.setBounds (rh.removeFromRight (128));
    rh.removeFromRight (14);
    stopBtn.setBounds (rh.removeFromRight (34));
    rh.removeFromRight (6);
    origBtn.setBounds (rh.removeFromRight (108));
    rc.removeFromTop (8);
    auto chordBar = rc.removeFromTop (30);
    chordsTitle.setBounds (chordBar.removeFromLeft (64));
    chordGenBtn.setBounds (chordBar.removeFromLeft (124));
    chordBar.removeFromLeft (6);
    arpBtn.setBounds (chordBar.removeFromLeft (112));
    chordBar.removeFromLeft (6);
    melGenBtn.setBounds (chordBar.removeFromLeft (104));
    advRight.setBounds (chordBar.removeFromRight (52));
    advSlider.setBounds (chordBar.removeFromRight (110));
    advLeft.setBounds (chordBar.removeFromRight (66));
    rc.removeFromTop (6);
    infoLabel.setBounds (rc.removeFromTop (20));
    rc.removeFromTop (4);
    auto sideBtns = rc.removeFromRight (40);
    rc.removeFromRight (8);
    roll.setBounds (rc);
    chordLane.setBounds (rc);
    plusBtn.setBounds (sideBtns.removeFromTop (30));
    sideBtns.removeFromTop (6);
    minusBtn.setBounds (sideBtns.removeFromTop (30));
    barsLabel.setBounds (sideBtns.removeFromTop (40));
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
        if (selected >= 0 && selected < (int) variants.size()) showVariant (selected);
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

// Смена тональности: всё, что уже есть (оригинал, варианты, аккорды), переносится по ступеням —
// выбранная мелодия остаётся на экране и продолжает играть
void MelodyHelperEditor::changeKey()
{
    if (! analysis.valid) { analyse(); return; }
    const int k = proc.keyChoice.load();
    int root = 9; bool minor = true;     // без мелодии по умолчанию — ля минор
    if (k > 0) { root = (k - 1) % 12; minor = k > 12; }
    else if (! scratchMode)
    {
        const auto detected = Analyzer::analyse (Analyzer::normalise (proc.getCapturedNotes(), analysis.beatsPerBar), analysis.beatsPerBar);
        if (detected.valid) { root = detected.keyRoot; minor = detected.minor; }
    }
    const int fromRoot = analysis.keyRoot; const bool fromMinor = analysis.minor;
    if (root == fromRoot && minor == fromMinor) return;

    melody = Analyzer::transposeToKey (melody, fromRoot, fromMinor, root, minor);
    for (auto& v : variants)
        v.notes = Analyzer::transposeToKey (v.notes, fromRoot, fromMinor, root, minor);
    Analyzer::setKey (analysis, root, minor);
    analysis.manualKey = k > 0;

    chordsChanged();                      // аккорды хранятся ступенями — сами встанут в новую тональность
    if (selected >= 0 && selected < (int) variants.size()) showVariant (selected);
    else roll.setNotes (melody, analysis.lengthBeats);
    infoLabel.setText ((scratchMode ? RU ("Без записанной мелодии · тональность: ") : RU ("Тональность: "))
                           + Analyzer::keyName (analysis) + RU (" · тактов: ") + juce::String (analysis.bars),
                       juce::dontSendNotification);
    restartPreview (true);
    list.repaint();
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
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (2.0f, 3.0f);
    const auto kc = kindColour (v.kind);
    if (sel)
    {
        g.setColour (Theme::accentSoft);
        g.fillRoundedRectangle (r, 8.0f);
    }
    else if (row == playing)
    {
        g.setColour (Theme::field);
        g.fillRoundedRectangle (r, 8.0f);
    }
    // метка типа
    g.setColour (kc);
    g.fillEllipse (r.getX() + 10.0f, r.getY() + 9.0f, 7.0f, 7.0f);
    g.setFont (Theme::fontMed (10.5f));
    g.setColour (kc);
    g.drawText (v.kind.toUpperCase(), juce::Rectangle<float> (r.getX() + 22.0f, r.getY() + 4.0f, r.getWidth() - 80.0f, 16.0f),
                juce::Justification::centredLeft);
    g.setColour (textCol);
    g.setFont (Theme::fontMed (13.5f));
    g.drawText (v.title, juce::Rectangle<float> (r.getX() + 10.0f, r.getY() + 19.0f, r.getWidth() - 70.0f, 20.0f),
                juce::Justification::centredLeft);
    // оценка критика: 5 точек
    const int filled = juce::jlimit (1, 5, (int) std::lround (v.score * 5.0));
    for (int i = 0; i < 5; ++i)
    {
        g.setColour (i < filled ? accent : Theme::faint.withAlpha (0.6f));
        g.fillEllipse (r.getRight() - 54.0f + (float) i * 9.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f);
    }
    if (row == playing && proc.isPreviewing())
    {
        g.setColour (accent);
        juce::Path p;
        const float x = r.getRight() - 60.0f, y = r.getY() + 7.0f;
        p.addTriangle (x, y, x, y + 9.0f, x + 7.5f, y + 4.5f);
        g.fillPath (p);
    }
}

void MelodyHelperEditor::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    showVariant (row);
    playSelected();
}

void MelodyHelperEditor::timerCallback()
{
    if (proc.sessionLoads.load() != lastSessionLoads)   // FL загрузил проект/пресет, пока окно открыто
    {
        lastSessionLoads = proc.sessionLoads.load();
        applyTheme();
        if (analysis.valid) restoreFromSession();
    }
    saveTexts();
    list.repaint();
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
