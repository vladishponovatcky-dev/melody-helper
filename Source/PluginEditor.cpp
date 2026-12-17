#include "PluginEditor.h"
#include "Analyzer.h"
#include "Generator.h"
#include "BinaryData.h"
#include "Chords.h"
#include "LineGen.h"
#include "MelodyShape.h"

// Одна общая папка на рабочем столе: всё, что плагин сохраняет (MIDI, пресеты, «В проект»)
static juce::File userFolder (const juce::String& sub = {})
{
    auto d = juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("Melody Helper");
    return sub.isEmpty() ? d : d.getChildFile (sub);
}

namespace
{
const juce::Colour& panel = Theme::panel;
const juce::Colour& accent = Theme::accent;
const juce::Colour& textCol = Theme::text;
const juce::Colour& dim = Theme::dim;

// заглавные для кириллицы (juce::toUpperCase её не меняет)
juce::String capsRu (const juce::String& in)
{
    juce::String out;
    for (auto p = in.getCharPointer(); ! p.isEmpty(); )
    {
        auto c = p.getAndAdvance();
        if (c >= 0x430 && c <= 0x44F) c -= 0x20;
        else if (c == 0x451) c = 0x401;
        else if (c >= 'a' && c <= 'z') c -= 32;
        out += juce::String::charToString (c);
    }
    return out;
}

struct Meter { int num, den; };
const Meter meters[] = { {2,4},{3,4},{4,4},{5,4},{6,4},{7,4},{3,8},{5,8},{6,8},{7,8},{9,8},{12,8} };
constexpr int numMeters = (int) (sizeof (meters) / sizeof (meters[0]));

juce::Colour kindColour (const juce::String& k)
{
    if (k == RU ("Убрать")) return Theme::removeCol;
    if (k == RU ("Добавить")) return Theme::addCol;
    if (k == RU ("Новое")) return Theme::newCol;
    if (k == RU ("Аккорды")) return Theme::chordCol;
    if (k == RU ("Оригинал")) return Theme::addCol;
    for (int m = 0; m < Moods::count; ++m) if (k == Moods::name (m)) return juce::Colour (Moods::colour (m));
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
        g.setColour (Theme::text.withAlpha (0.13f));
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
    g.drawText (RU ("Перетащи в плейлист FL, и появится новый паттерн"), getLocalBounds().withTrimmedTop (topBand).reduced (10, 4),
                juce::Justification::topRight);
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
    versionLabel.setText ("0.18", juce::dontSendNotification);
    setupLabel (versionLabel, 11.0f, dim);
    versionLabel.setFont (Theme::fontMed (11.0f));
    for (auto* l : { &variantsTitle, &rollTitle, &detailsTitle })
    {
        setupLabel (*l, 13.0f, textCol);
        l->setFont (Theme::fontCaps (12.5f));
    }
    variantsTitle.setText (RU ("Варианты"), juce::dontSendNotification);
    rollTitle.setText (RU ("МЕЛОДИЯ И АККОРДЫ"), juce::dontSendNotification);
    detailsTitle.setText (RU ("ПОДРОБНО"), juce::dontSendNotification);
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

    sourceBox.addItem (RU ("Источник: MIDI дорожки"), 1);
    sourceBox.addItem (RU ("Голос: Voice Mic (канал FL)"), 2);
    sourceBox.addItem (RU ("Голос: микрофон напрямую"), 3);
    sourceBox.setSelectedId (juce::jlimit (0, 2, proc.source.load()) + 1, juce::dontSendNotification);
    sourceBox.onChange = [this] { proc.voiceStop(); proc.source.store (sourceBox.getSelectedId() - 1); updateVoiceUi(); };
    sourceBox.setTooltip (RU ("Откуда брать мелодию: ноты из Piano Roll или голос"));
    addAndMakeVisible (sourceBox);

    // ---- голос ----
    Theme::setStyle (recBtn, "rec");
    recBtn.setTooltip (RU ("Запись голоса: нажми и включи Play в FL. Остановка: Стоп в FL или ещё раз эта кнопка"));
    recBtn.onClick = [this]
    {
        if (proc.source.load() == 0)
        {
            proc.source.store (1);
            sourceBox.setSelectedId (2, juce::dontSendNotification);
        }
        const int st = proc.getVoiceState();
        if (st == MelodyHelperProcessor::VoiceRecording || st == MelodyHelperProcessor::VoiceWaiting) proc.voiceStop();
        else proc.voiceStart();
        updateVoiceUi();
    };
    addAndMakeVisible (recBtn);
    Theme::setIcon (micBtn, "mic");
    micBtn.setButtonText (RU ("Вход"));
    micBtn.setTooltip (RU ("Выбрать микрофон / вход звуковой карты (для режима «микрофон напрямую»)"));
    micBtn.onClick = [this] { showMicSetup(); };
    addAndMakeVisible (micBtn);
    voiceGridBox.addItem (RU ("Сетка 1/4"), 1);
    voiceGridBox.addItem (RU ("Сетка 1/8"), 2);
    voiceGridBox.addItem (RU ("Сетка 1/16"), 3);
    voiceGridBox.addItem (RU ("Сетка 1/32"), 4);
    voiceGridBox.addItem (RU ("Без сетки"), 5);
    voiceGridBox.setSelectedId (proc.voiceGrid.load() + 1, juce::dontSendNotification);
    voiceGridBox.onChange = [this] { proc.voiceGrid.store (voiceGridBox.getSelectedId() - 1); proc.retranscribe(); };
    voiceGridBox.setTooltip (RU ("К какой сетке выравнивать ноты голоса"));
    Theme::setColour (voiceGridBox, Theme::voiceCol);
    addAndMakeVisible (voiceGridBox);
    voiceStrength.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    voiceStrength.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    voiceStrength.setRange (0.0, 1.0, 0.01);
    voiceStrength.setValue (proc.voiceStrength.load(), juce::dontSendNotification);
    voiceStrength.onValueChange = [this] { proc.voiceStrength.store ((float) voiceStrength.getValue()); };
    voiceStrength.onDragEnd = [this] { proc.retranscribe(); };
    voiceStrength.setTooltip (RU ("Ровность: насколько сильно подтягивать ноты к сетке (100% = ровно по тактам)"));
    Theme::setColour (voiceStrength, Theme::voiceCol);
    addAndMakeVisible (voiceStrength);
    voiceSnap.setButtonText (RU ("Лад"));
    voiceSnap.setToggleState (proc.voiceSnap.load(), juce::dontSendNotification);
    voiceSnap.onClick = [this] { proc.voiceSnap.store (voiceSnap.getToggleState()); proc.retranscribe(); };
    voiceSnap.setTooltip (RU ("Подтягивать фальшивые ноты к ладу тональности"));
    Theme::setColour (voiceSnap, Theme::voiceCol);
    addAndMakeVisible (voiceSnap);
    voiceStatus.setFont (Theme::font (11.5f));
    voiceStatus.setJustificationType (juce::Justification::topLeft);
    voiceStatus.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (voiceStatus);
    for (auto* l : { &advLabel, &strengthLabel, &drumLabel, &spreadLabel, &colourLabel })
    {
        l->setFont (Theme::fontCaps (10.0f));
        l->setJustificationType (juce::Justification::centred);
        l->setMinimumHorizontalScale (0.7f);
        addAndMakeVisible (*l);
    }
    advLabel.setText (RU ("РАНДОМ"), juce::dontSendNotification);
    spreadLabel.setText (RU ("ШИРИНА"), juce::dontSendNotification);
    colourLabel.setText (RU ("МЕЛОДИЧН."), juce::dontSendNotification);
    strengthLabel.setText (RU ("РОВНОСТЬ"), juce::dontSendNotification);
    drumLabel.setText (RU ("УРОВЕНЬ"), juce::dontSendNotification);
    Theme::setIcon (prevGenre, "left");
    Theme::setIcon (nextGenre, "right");
    prevGenre.setTooltip (RU ("Предыдущий жанр"));
    nextGenre.setTooltip (RU ("Следующий жанр"));
    prevGenre.onClick = [this] { genreBox.setSelectedItemIndex ((genreBox.getSelectedItemIndex() + genreBox.getNumItems() - 1) % genreBox.getNumItems()); };
    nextGenre.onClick = [this] { genreBox.setSelectedItemIndex ((genreBox.getSelectedItemIndex() + 1) % genreBox.getNumItems()); };
    addAndMakeVisible (prevGenre);
    addAndMakeVisible (nextGenre);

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
        list.updateContent(); showNotes ({}, 4.0); details.clear();
        infoLabel.setText (RU ("Очищено. Запусти воспроизведение в FL — ноты дорожки запишутся."), juce::dontSendNotification);
        updateBpmText();
    };
    analyseBtn.setButtonText (RU ("Анализ"));
    analyseBtn.setTooltip (RU ("Разобрать записанную мелодию: тональность, размер, варианты"));
    analyseBtn.onClick = [this] { analyse(); };
    shuffleBtn.setButtonText ({});
    Theme::setIcon (shuffleBtn, "shuffle");
    shuffleBtn.setTooltip (RU ("Перемешать: новые варианты (и в открытом разделе настроения)"));
    shuffleBtn.onClick = [this]
    {
        seed = juce::Random::getSystemRandom().nextInt64();
        regenerate();
        if (moodView >= 0) setMoodView (moodView);
    };
    origBtn.setButtonText (RU ("Оригинал"));
    origBtn.setVisible (false);   // оригинал теперь первой строкой в списке вариантов
    origBtn.setTooltip (RU ("Послушать записанную мелодию"));
    Theme::setIcon (origBtn, "play");
    origBtn.onClick = [this]
    {
        // ноты записаны, но ещё не разобраны — сначала анализ
        if ((melody.empty() || ! analysis.valid) && ! proc.getCapturedNotes().empty()) analyse();
        if (melody.empty() || ! analysis.valid)
        {
            statusLabel.setText (RU ("Оригинала нет: запиши мелодию (Play в FL, голос или .mid) или выбери вариант слева"),
                                 juce::dontSendNotification);
            return;
        }
        playing = -1;
        shown = -1;
        restartPreview (false);
        { shown = -1; showNotes (melody, analysis.lengthBeats); }
        list.repaint();
        statusLabel.setText (RU ("Играет: оригинал"), juce::dontSendNotification);
    };
    Theme::setIcon (stopBtn, "play");
    stopBtn.setButtonText ("Play");
    stopBtn.setTooltip (RU ("Play / Пауза: играет то, что сейчас на экране, ничего не переключая; пауза продолжает с того же места"));
    stopBtn.onClick = [this] { togglePlay(); };
    Theme::setIcon (haltBtn, "stop");
    haltBtn.setButtonText (RU ("Стоп"));
    haltBtn.setTooltip (RU ("Стоп: весь звук из плагина прекращается — прослушивание, аккорды, мелодия, ударные и хвосты открытых синтов. "
                            "Звук вернётся после Play, клика по варианту или нового запуска FL"));
    haltBtn.onClick = [this]
    {
        proc.stopAllSound();
        statusLabel.setText (RU ("Стоп: звук плагина выключен. Play — играть с начала"), juce::dontSendNotification);
    };
    addAndMakeVisible (haltBtn);
    saveBtn.setButtonText (RU ("Сохранить .mid"));
    saveBtn.onClick = [this]
    {
        const bool haveVariant = selected >= 0 && selected < (int) variants.size();
        if (! haveVariant && melody.empty() && chords.empty())
        {
            statusLabel.setText (RU ("Нечего сохранять: сначала «Анализ» или «+ Мелодия»"), juce::dontSendNotification);
            return;
        }
        auto dir = userFolder ("MIDI");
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
            const auto notes = melOut (haveVariant ? variants[(size_t) selected].notes : melody);
            auto tmp = writeMidi (notes, analysis.lengthBeats, name);
            first = dir.getNonexistentChildFile (tmp.getFileNameWithoutExtension(), ".mid");
            if (tmp.copyFileTo (first)) ++saved;
        }
        if (! chords.empty())
        {
            auto ct = writeMidi (chordNotes (chords, 0.7f), analysis.lengthBeats, name + "_chords");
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
    exportBtn.setButtonText (RU ("В проект"));
    exportBtn.setTooltip (RU ("Сохранить пресеты своих синтов (.vstpreset) и MIDI мелодии и аккордов — чтобы открыть тот же синт с теми же настройками отдельным каналом в FL"));
    exportBtn.onClick = [this] { exportToProject(); };
    // ---- звук ----
    soundTitle.setText (RU ("Звук"), juce::dontSendNotification);
    setupLabel (soundTitle, 13.0f, textCol);
    soundTitle.setFont (Theme::fontBold (13.0f));
    melodyToggle.setButtonText (RU ("Вкл"));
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
    melSoundBox.onChange = [this] { soundChosen (false); };
    chordSoundBox.onChange = [this] { soundChosen (true); };
    for (auto* b : { &melWinBtn, &chordWinBtn })
    {
        Theme::setIcon (*b, "win");
        b->setTooltip (RU ("Открыть окно своего синта (подобрать пресет)"));
        addAndMakeVisible (*b);
    }
    melWinBtn.onClick = [this] { openSynthWindow (false); };
    chordWinBtn.onClick = [this] { openSynthWindow (true); };
    proc.melSlot.beforeUnload = [this] { melWin.reset(); };
    proc.chordSlot.beforeUnload = [this] { chordWin.reset(); };
    proc.melSlot.onChanged = [this] { refreshSoundBoxes(); };
    proc.chordSlot.onChanged = [this] { refreshSoundBoxes(); };
    refreshSoundBoxes();
    // части ударных
    static const char* partNames[] = { "Кик", "Снейр", "Клэп", "Хэт" };
    for (int i = 0; i < 4; ++i)
    {
        auto& t = drumParts[(size_t) i];
        t.setButtonText (RU (partNames[i]));
        t.setToggleState ((proc.drumMask.load() >> i) & 1, juce::dontSendNotification);
        t.onClick = [this, i]
        {
            const int bit = 1 << i;
            proc.drumMask.store (drumParts[(size_t) i].getToggleState() ? (proc.drumMask.load() | bit) : (proc.drumMask.load() & ~bit));
        };
        t.setTooltip (RU ("Включить/выключить эту часть ударных"));
        Theme::setColour (t, Theme::soundCol);
        Theme::setStyle (t, "chip");
        addAndMakeVisible (t);
    }
    drumsToggle.setButtonText (RU ("Вкл"));
    drumsToggle.setTooltip (RU ("Бит жанра (бочка, снейр, клэп, хэты) вместе с прослушиванием"));
    drumsToggle.setToggleState (proc.drumsOn.load(), juce::dontSendNotification);
    drumsToggle.onClick = [this] { proc.drumsOn.store (drumsToggle.getToggleState()); };
    kitBox.addItemList (Sounds::drumKitNames(), 1);
    kitBox.setSelectedItemIndex (proc.drumKit.load(), juce::dontSendNotification);
    kitBox.onChange = [this] { proc.drumKit.store (kitBox.getSelectedItemIndex()); };
    drumLevelSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    Theme::setColour (drumLevelSlider, Theme::soundCol);
    drumLevelSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    drumLevelSlider.setRange (0.0, 1.5, 0.01);
    drumLevelSlider.setValue (proc.drumLevel.load(), juce::dontSendNotification);
    drumLevelSlider.setTooltip (RU ("Громкость ударных"));
    drumLevelSlider.onValueChange = [this] { proc.drumLevel.store ((float) drumLevelSlider.getValue()); };
    volSlider.setSliderStyle (juce::Slider::LinearVertical);
    volSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
    Theme::setColour (volSlider, Theme::soundCol);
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
    {
        const auto names = Chords::styleNames();
        for (int i = 0; i < names.size(); ++i) chordStyleBox.addItem (names[i], i + 1);
        chordStyleBox.setSelectedId (proc.chordStyle.load() + 1, juce::dontSendNotification);
        chordStyleBox.setTooltip (RU ("Как играть аккорды: «Ровно» — держатся весь участок без пауз; узоры — те же ноты аккорда, но ритмом или по очереди (тональность не меняется)"));
        chordStyleBox.onChange = [this]
        {
            proc.chordStyle.store (juce::jmax (0, chordStyleBox.getSelectedId() - 1));
            roll.setChordNotes (chordNotes (chords, 0.55f));
            restartPreview (true);
        };
        addAndMakeVisible (chordStyleBox);
    }
    chordIdeasBtn.setButtonText (RU ("Идеи"));
    Theme::setIcon (chordIdeasBtn, "plus");
    chordIdeasBtn.setTooltip (RU ("Варианты аккордов под мелодию: популярные прогрессии (появятся вверху списка, клик — встанут на дорожку аккордов)"));
    chordIdeasBtn.onClick = [this] { seed = juce::Random::getSystemRandom().nextInt64(); generateChordIdeas(); };
    for (int m = 0; m < Moods::count; ++m)
    {
        auto& b = moodBtns[(size_t) m];
        b.setButtonText (Moods::letter (m));
        b.setClickingTogglesState (false);
        Theme::setStyle (b, "chip");
        Theme::setColour (b, juce::Colour (Moods::colour (m)));
        b.setTooltip (Moods::name (m) + ": " + Moods::hint (m) + RU (". Нажми ещё раз — вернуться ко всем вариантам."));
        b.onClick = [this, m] { setMoodView (moodView == m ? -1 : m); };
        addAndMakeVisible (b);
    }
    chordsToggle.setButtonText (RU ("Вкл"));
    chordsToggle.setTooltip (RU ("Включить/выключить аккорды при прослушивании"));
    chordsToggle.setToggleState (proc.chordsInPreview.load(), juce::dontSendNotification);
    chordsToggle.onClick = [this] { proc.chordsInPreview.store (chordsToggle.getToggleState()); restartPreview (true); };
    addAndMakeVisible (chordsToggle);
    // кнопки питания в шапках модулей: нажал — часть молчит, пока не нажмёшь снова (сами никогда не включаются)
    voicePower.setButtonText (RU ("Вкл"));
    voicePower.setToggleState (proc.voiceOn.load(), juce::dontSendNotification);
    voicePower.setTooltip (RU ("Питание ГОЛОСА: выключено — запись голоса не включается, пока не нажмёшь снова"));
    voicePower.onClick = [this]
    {
        proc.voiceOn.store (voicePower.getToggleState());
        if (! voicePower.getToggleState() && (proc.getVoiceState() == MelodyHelperProcessor::VoiceRecording || proc.getVoiceState() == MelodyHelperProcessor::VoiceWaiting)) proc.voiceStop();
        recBtn.setEnabled (voicePower.getToggleState());
        updateVoiceUi();
    };
    outPower.setButtonText (RU ("Вкл"));
    outPower.setToggleState (proc.outputOn.load(), juce::dontSendNotification);
    outPower.setTooltip (RU ("Питание ВЫХОДА: выключено — из плагина не идёт никакого звука, пока не нажмёшь снова"));
    outPower.onClick = [this] { proc.outputOn.store (outPower.getToggleState()); };
    for (auto* t : { &voicePower, &outPower, &chordsToggle, &melodyToggle, &drumsToggle })
    {
        Theme::setStyle (*t, "power");
        addAndMakeVisible (*t);
    }
    chordsToggle.setTooltip (RU ("Питание АККОРДОВ: выключено — аккорды не звучат, пока не нажмёшь снова (выбор вариантов их не включает)"));
    melodyToggle.setTooltip (RU ("Питание МЕЛОДИИ: выключено — мелодия не звучит, пока не нажмёшь снова"));
    drumsToggle.setTooltip (RU ("Питание УДАРНЫХ: выключено — бит не звучит, пока не нажмёшь снова"));
    recBtn.setEnabled (proc.voiceOn.load());
    keyNowLabel.setFont (Theme::fontMed (12.5f));
    keyNowLabel.setJustificationType (juce::Justification::centredLeft);
    keyNowLabel.setMinimumHorizontalScale (0.75f);
    keyNowLabel.setTooltip (RU ("Агент тональности: слушает ноты на экране (или записанные с дорожки) и говорит, в какой тональности они звучат"));
    addAndMakeVisible (keyNowLabel);
    advSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    advSlider.setTooltip (RU ("Рандом: случайно удлиняет или укорачивает ноты аккорда — ничего не убирает и не добавляет"));
    for (auto* k : { &spreadKnob, &colourKnob })
    {
        k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k->setRange (0.0, 1.0, 0.01);
        Theme::setColour (*k, Theme::chordCol);
        addAndMakeVisible (*k);
    }
    spreadKnob.setTooltip (RU ("Ширина: сколько нот в аккорде и сколько октав они задевают — от плотного трезвучия до широкого с 7/9/11/13"));
    colourKnob.setTooltip (RU ("Мелодичность: аккорд распадается на мелодию из своих же нот — чем больше, тем чаще удары; "
                               "в промежутках где-то нота убирается, где-то добавляется нота того же аккорда"));
    spreadKnob.setValue (proc.chordWidth.load(), juce::dontSendNotification);
    colourKnob.setValue (proc.chordMelodic.load(), juce::dontSendNotification);
    auto chordKnobChanged = [this]
    {
        proc.chordWidth.store ((float) spreadKnob.getValue());
        proc.chordMelodic.store ((float) colourKnob.getValue());
        proc.chordRandom.store ((float) advSlider.getValue());
        roll.setChordNotes (chordNotes (chords, 0.55f));
        restartPreview (true);
    };
    spreadKnob.onValueChange = chordKnobChanged;
    colourKnob.onValueChange = chordKnobChanged;
    Theme::setColour (advSlider, Theme::chordCol);
    advSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    advSlider.setRange (0.0, 1.0, 0.01);
    advSlider.setValue (proc.chordRandom.load(), juce::dontSendNotification);
    advSlider.onValueChange = chordKnobChanged;
    // переключатели октавы в шапках МЕЛОДИЯ и АККОРДЫ
    melOctave.value = proc.melOctave.load();
    chordOctave.value = proc.chordOctave.load();
    melOctave.setTooltip (RU ("Октава мелодии: наведи и крути колесо — вверх на октаву выше, вниз на октаву ниже (или клик по стрелке)"));
    chordOctave.setTooltip (RU ("Октава аккордов: наведи и крути колесо — вверх на октаву выше, вниз на октаву ниже (или клик по стрелке)"));
    melOctave.onChange = [this] (int v)
    {
        proc.melOctave.store (v);
        showNotes (rawShown, rawShownLen);
        restartPreview (true);
        statusLabel.setText (RU ("Мелодия: октава ") + (v > 0 ? "+" : "") + juce::String (v), juce::dontSendNotification);
    };
    chordOctave.onChange = [this] (int v)
    {
        proc.chordOctave.store (v);
        roll.setChordNotes (chordNotes (chords, 0.55f));
        restartPreview (true);
        statusLabel.setText (RU ("Аккорды: октава ") + (v > 0 ? "+" : "") + juce::String (v), juce::dontSendNotification);
    };
    addAndMakeVisible (melOctave);
    addAndMakeVisible (chordOctave);
    // МЕЛОДИЯ: те же три ручки
    {
        const char* names[] = { "ШИРИНА", "МЕЛОДИЧН.", "РАНДОМ" };
        const char* tips[] = { "Ширина мелодии: добавляет подголоски (терция, секста ниже) и октавы — больше нот, шире по октавам",
                               "Мелодичность: длинные ноты распадаются на короткие ходы по ладу; в промежутках где-то нота убирается, где-то добавляется",
                               "Рандом: случайно удлиняет или укорачивает ноты — ничего не убирает и не добавляет" };
        std::atomic<float>* vals[] = { &proc.melWidth, &proc.melMelodic, &proc.melRandom };
        for (int i = 0; i < 3; ++i)
        {
            auto& k = melKnobs[i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setRange (0.0, 1.0, 0.01);
            k.setValue (vals[i]->load(), juce::dontSendNotification);
            k.setTooltip (RU (tips[i]));
            Theme::setColour (k, Theme::ideasCol);
            k.onValueChange = [this, i, v = vals[i]]
            {
                v->store ((float) melKnobs[i].getValue());
                showNotes (rawShown, rawShownLen);
                restartPreview (true);
            };
            addAndMakeVisible (k);
            auto& l = melKnobLabels[i];
            l.setText (RU (names[i]), juce::dontSendNotification);
            l.setFont (Theme::fontCaps (10.0f));
            l.setJustificationType (juce::Justification::centred);
            l.setMinimumHorizontalScale (0.7f);
            l.setColour (juce::Label::textColourId, Theme::inkDim);
            addAndMakeVisible (l);
        }
    }
    addAndMakeVisible (advSlider);
    advLeft.setText (RU ("Обычные"), juce::dontSendNotification);
    advRight.setText (RU ("Смелые"), juce::dontSendNotification);
    setupLabel (advLeft, 12.0f, dim);
    setupLabel (advRight, 12.0f, dim);
    advLeft.setColour (juce::Label::textColourId, dim);
    advRight.setColour (juce::Label::textColourId, dim);
    advLeft.setJustificationType (juce::Justification::centredRight);
    chordLane.onChanged = [this] { chords = chordLane.getChords(); chordsChanged(); };
    chordLane.onAudition = [this] (const std::vector<int>& pitches, bool on)
    {
        auto ps = pitches;
        for (auto& p : ps) p = juce::jlimit (0, 127, p + proc.chordOctave.load() * 12);
        proc.auditionNotes (ps, on);
    };
    chordLane.onDragging = [this] { roll.setChordNotes (chordNotes (chordLane.getChords(), 0.55f)); };
    chordLane.setTooltip (RU ("Аккорды: колесо мыши над нотами = сменить аккорд, Shift+колесо = тип, "
                              "тянуть синюю границу = длина, зажать название = послушать, ПКМ = разделить/объединить"));
    roll.topBand = chordLane.band;
    chordLane.onRefresh = [this] (int i) { refreshSegment (i); };
    chordLane.onRefreshChord = [this] (int i) { refreshChord (i); };
    roll.onWheel = [this] (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        chordLane.mouseWheelMove (e.getEventRelativeTo (&chordLane), w);
    };

    for (auto* b : { &haltBtn, &clearBtn, &analyseBtn, &shuffleBtn, &stopBtn, &saveBtn, &sendBtn, &exportBtn, &plusBtn, &minusBtn, &chordGenBtn, &arpBtn, &melGenBtn, &chordIdeasBtn })
        addAndMakeVisible (b);
    Theme::setStyle (analyseBtn, "primary");
    Theme::setColour (analyseBtn, Theme::ideasCol);
    Theme::setStyle (exportBtn, "primary");
    Theme::setColour (exportBtn, Theme::soundCol);
    Theme::setStyle (sendBtn, "primary");
    Theme::setColour (sendBtn, Theme::chordCol);
    Theme::setStyle (chordGenBtn, "primary");
    Theme::setColour (chordGenBtn, Theme::chordCol);
    Theme::setColour (melodyToggle, Theme::ideasCol);
    Theme::setColour (drumsToggle, Theme::soundCol);
    Theme::setColour (chordsToggle, Theme::chordCol);
    Theme::setColour (voicePower, Theme::voiceCol);
    Theme::setColour (outPower, Theme::soundCol);
    keyNowLabel.setColour (juce::Label::textColourId, Theme::ink);
    for (auto* b : std::initializer_list<juce::Component*> { &keyBox, &meterBox, &octBox }) Theme::setColour (*b, Theme::harmonyCol);
    for (auto* b : std::initializer_list<juce::Component*> { &melSoundBox, &chordSoundBox, &kitBox }) Theme::setColour (*b, Theme::soundCol);
    Theme::setColour (origBtn, Theme::accent);
    Theme::setColour (stopBtn, Theme::accent);
    Theme::setStyle (stopBtn, "foot");
    Theme::setColour (haltBtn, Theme::accent);
    Theme::setStyle (haltBtn, "foot");
    Theme::setStyle (sendBtn, "dark");
    themeBtn.setVisible (false);
    bpmLabel.setJustificationType (juce::Justification::topLeft);
    bpmLabel.setMinimumHorizontalScale (1.0f);
    genreBox.setJustificationType (juce::Justification::centred);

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
        auto f = selected >= 0 && selected < (int) variants.size()
                   ? writeMidi (melOut (variants[(size_t) selected].notes), variants[(size_t) selected].lengthBeats, variants[(size_t) selected].title)
                   : writeMidi (melOut (melody), analysis.lengthBeats, "original");
        // копия перетащенного MIDI — в общую папку на рабочем столе
        auto dir = userFolder ("MIDI");
        if (f.existsAsFile() && dir.createDirectory()) f.copyFileTo (dir.getChildFile (f.getFileName()));
        return f;
    };
    addAndMakeVisible (roll);
    addAndMakeVisible (chordLane);   // поверх piano roll

    infoLabel.setText (RU ("Запусти воспроизведение в FL — ноты этой дорожки запишутся. Или перетащи сюда .mid файл. Потом нажми «Анализ»."),
                       juce::dontSendNotification);
    updateBpmText();
    setResizable (true, true);
    setResizeLimits (1060, 760, 1800, 1200);
    setSize (1140, 840);
    applyTheme();
    startTimerHz (15);

    lastSessionLoads = proc.sessionLoads.load();
    lastVoiceTakes = proc.voiceTakes.load();
    updateVoiceUi();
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
    roll.setChordNotes (chordNotes (chords, 0.55f));
    barsLabel.setText (juce::String (analysis.bars) + RU ("\nтакт."), juce::dontSendNotification);
    updateMoodUi();
    list.updateContent();
    if (selected >= 0 && selected < (int) variants.size())
    {
        selectInList (selected);
        showVariant (selected);
    }
    else
    {
        list.deselectAllRows();
        { shown = -1; showNotes (melody, analysis.lengthBeats); }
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
        l->setColour (juce::Label::textColourId, Theme::ink);
    for (auto* l : { &statusLabel, &versionLabel, &advLeft, &advRight, &volLabel, &barsLabel, &chordsTitle })
        l->setColour (juce::Label::textColourId, Theme::inkDim);
    bpmLabel.setColour (juce::Label::textColourId, juce::Colour (0xffc24a14));
    voiceStatus.setColour (juce::Label::textColourId, Theme::inkDim);
    for (auto* l : { &advLabel, &strengthLabel, &drumLabel, &volLabel }) l->setColour (juce::Label::textColourId, Theme::inkDim);
    updateMoodUi();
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
    proc.melSlot.beforeUnload = nullptr;   proc.chordSlot.beforeUnload = nullptr;
    proc.melSlot.onChanged = nullptr;      proc.chordSlot.onChanged = nullptr;
    melWin.reset(); chordWin.reset();
    saveTexts();
    stopTimer();
    if (&juce::LookAndFeel::getDefaultLookAndFeel() == &lnf)
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    list.setModel (nullptr);
    setLookAndFeel (nullptr);
}

void MelodyHelperEditor::paint (juce::Graphics& g)
{
    // фон: светлая крашеная панель с тонкой «шлифовкой» и мягким светом
    // фон: небесно-голубой корпус из шлифованного металла (кэш — перерисовывается только при смене размера)
    if (bgCache.getWidth() != getWidth() || bgCache.getHeight() != getHeight())
    {
        bgCache = juce::Image (juce::Image::ARGB, juce::jmax (1, getWidth()), juce::jmax (1, getHeight()), true);
        juce::Graphics bg (bgCache);
        juce::ColourGradient base (Theme::bgTop, 0, 0, Theme::bgBottom, 0, (float) getHeight(), false);
        bg.setGradientFill (base);
        bg.fillAll();
        bg.setTiledImageFill (brushedTex, 0, 0, 1.0f);
        bg.fillAll();
        // широкие мягкие блики, как на анодированном алюминии
        juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.0f), 0.0f, 0.0f,
                                    juce::Colours::white.withAlpha (0.0f), (float) getWidth(), (float) getHeight(), false);
        sheen.addColour (0.18, juce::Colours::white.withAlpha (0.0f));
        sheen.addColour (0.30, juce::Colours::white.withAlpha (0.35f));
        sheen.addColour (0.42, juce::Colours::white.withAlpha (0.0f));
        sheen.addColour (0.62, juce::Colours::white.withAlpha (0.0f));
        sheen.addColour (0.72, juce::Colours::white.withAlpha (0.18f));
        sheen.addColour (0.82, juce::Colours::white.withAlpha (0.0f));
        bg.setGradientFill (sheen);
        bg.fillAll();
        // фаска по краю корпуса
        bg.setColour (juce::Colours::white.withAlpha (0.8f));
        bg.drawRect (getLocalBounds().toFloat(), 1.5f);
        bg.setColour (juce::Colour (0xff4f6d86).withAlpha (0.4f));
        bg.drawLine (0.0f, (float) getHeight() - 0.5f, (float) getWidth(), (float) getHeight() - 0.5f, 1.0f);
    }
    g.drawImageAt (bgCache, 0, 0);
    // винты по углам
    for (auto pt : { juce::Point<float> (8.0f, 8.0f), juce::Point<float> ((float) getWidth() - 8.0f, 8.0f),
                     juce::Point<float> (8.0f, (float) getHeight() - 8.0f), juce::Point<float> ((float) getWidth() - 8.0f, (float) getHeight() - 8.0f) })
    {
        auto sc = juce::Rectangle<float> (9.0f, 9.0f).withCentre (pt);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffffff), sc.getX(), sc.getY(), juce::Colour (0xff8197ab), sc.getRight(), sc.getBottom(), false));
        g.fillEllipse (sc);
        g.setColour (juce::Colour (0xff4f6274));
        g.drawLine (sc.getX() + 2.0f, sc.getCentreY() + 1.5f, sc.getRight() - 2.0f, sc.getCentreY() - 1.5f, 1.2f);
    }

    // шапка: логотип и «дисплей» жанра
    auto logo = juce::Rectangle<float> (16.0f, 14.0f, 28.0f, 28.0f);
    {
        juce::Path lp; lp.addRoundedRectangle (logo, 7.0f);
        juce::DropShadow (Theme::accent.darker (0.5f).withAlpha (0.5f), 8, { 0, 2 }).drawForPath (g, lp);
    }
    g.setGradientFill (juce::ColourGradient (Theme::accent.brighter (0.2f), logo.getX(), logo.getY(), Theme::accent.darker (0.2f), logo.getRight(), logo.getBottom(), false));
    g.fillRoundedRectangle (logo, 7.0f);
    g.setColour (juce::Colour (0xff1a1917));
    const float hs[] = { 8.0f, 14.0f, 10.0f, 16.0f };
    for (int i = 0; i < 4; ++i)
        g.fillRoundedRectangle (logo.getX() + 6.0f + i * 4.5f, logo.getCentreY() + 8.0f - hs[i], 2.6f, hs[i], 1.3f);
    if (! genreDisplay.isEmpty())
    {
        Theme::drawScreen (g, genreDisplay.toFloat(), 6.0f);
        g.setColour (Theme::dim);
        g.setFont (Theme::fontCaps (9.5f));
        g.drawText (RU ("ЖАНР"), genreDisplay.toFloat().reduced (10.0f, 0.0f), juce::Justification::centredLeft);
        // ряды стрелок по бокам дисплея, звёздочка и крестик — маркировка корпуса
        const float cy = genreDisplay.toFloat().getCentreY();
        // сколько стрелок влезает в свободное место слева и справа
        const float leftFree = (float) prevGenre.getX() - 10.0f - ((float) versionLabel.getRight() + 12.0f);
        const int nl = juce::jlimit (0, 6, (int) (leftFree / 9.0f));
        if (nl > 0) Theme::drawArrowRow (g, (float) prevGenre.getX() - 10.0f - (float) nl * 9.0f, cy, nl, false, Theme::ink.withAlpha (0.7f));
        const float rightFree = (float) sourceBox.getX() - 34.0f - ((float) nextGenre.getRight() + 10.0f);
        const int nr = juce::jlimit (0, 6, (int) (rightFree / 9.0f));
        if (nr > 0) Theme::drawArrowRow (g, (float) nextGenre.getRight() + 10.0f, cy, nr, true, Theme::ink.withAlpha (0.7f));
        if (rightFree > 0.0f) Theme::drawCross (g, { (float) sourceBox.getX() - 17.0f, cy }, 4.5f, Theme::ink.withAlpha (0.7f));
    }


    for (auto& m : modules) Theme::drawModule (g, m.r, m.title, m.c, &brushedTex, m.arrows, m.led);
    for (auto* c : { &listCard, &rollCard, &detailsCard })
        if (! c->isEmpty()) Theme::drawCard (g, c->toFloat(), 10.0f, &brushedTex);
    // сетки точек в свободных местах модулей
    if (! voiceNoteRect.isEmpty() && modules.size() > 0)
    {
        auto mr = modules[0].r.toFloat();
        Theme::drawDotGrid (g, mr.getRight() - 58.0f, mr.getBottom() - 30.0f, 7, 3, Theme::ink.withAlpha (0.45f));
    }
    if (! listCard.isEmpty()) Theme::drawScreen (g, list.getBounds().toFloat().expanded (4.0f), 6.0f);
    if (! detailsCard.isEmpty()) Theme::drawScreen (g, details.getBounds().toFloat().expanded (6.0f, 4.0f), 6.0f);

    // счётчик вариантов
    if (! rows.empty())
    {
        auto tb = variantsTitle.getBounds();
        const auto txt = juce::String ((int) rows.size());
        const float w = juce::GlyphArrangement::getStringWidth (Theme::fontMed (11.0f), txt) + 12.0f;
        const float tw = juce::GlyphArrangement::getStringWidth (variantsTitle.getFont(), variantsTitle.getText());
        juce::Rectangle<float> pill ((float) tb.getX() + juce::jmax (90.0f, tw + 22.0f), (float) tb.getCentreY() - 9.0f, w, 18.0f);
        g.setColour (Theme::accent);
        g.fillRoundedRectangle (pill, 9.0f);
        g.setColour (juce::Colours::white);
        g.setFont (Theme::fontMed (11.0f));
        g.drawText (txt, pill, juce::Justification::centred);
    }

    // голос: экран с нотой и индикатор уровня
    if (! voiceNoteRect.isEmpty())
    {
        auto nr = voiceNoteRect.toFloat();
        Theme::drawScreen (g, nr);
        const int st = proc.getVoiceState();
        const float hz = proc.getVoicePitchHz();
        juce::String big = "--", small = RU ("ГОТОВ");
        juce::Colour c = Theme::dim;
        if (st == MelodyHelperProcessor::VoiceWaiting) { small = RU ("ЖДЁТ PLAY"); c = Theme::ideasCol; }
        if (st == MelodyHelperProcessor::VoiceRecording)
        {
            small = RU ("● ЗАПИСЬ"); c = Theme::recCol;
            if (hz > 0.0f) big = noteName ((int) std::lround (69.0 + 12.0 * std::log2 (hz / 440.0)));
        }
        else if (proc.source.load() == 1 && ! proc.isVoiceMicConnected()) small = RU ("НЕТ VOICE MIC");
        {
            // осциллограф: оранжевая волна, размах — от уровня голоса
            const float lvl = juce::jlimit (0.0f, 1.0f, std::sqrt (proc.getVoiceLevel()));
            const float amp = (nr.getHeight() - 26.0f) * (0.12f + 0.38f * lvl);
            const float ph = (float) (juce::Time::getMillisecondCounter() % 100000) * 0.004f;
            juce::Path wave;
            auto wr = nr.reduced (6.0f, 0.0f).withTrimmedBottom (16.0f);
            for (float x = 0.0f; x <= wr.getWidth(); x += 2.0f)
            {
                const float yy = wr.getCentreY() + amp * std::sin (x / wr.getWidth() * juce::MathConstants<float>::twoPi * 1.5f + ph);
                if (x == 0.0f) wave.startNewSubPath (wr.getX() + x, yy); else wave.lineTo (wr.getX() + x, yy);
            }
            g.setColour (Theme::accent.withAlpha (0.25f));
            g.strokePath (wave, juce::PathStrokeType (5.0f));
            g.setColour (Theme::accent.withAlpha (0.85f));
            g.strokePath (wave, juce::PathStrokeType (1.8f));
        }
        g.setColour (st == MelodyHelperProcessor::VoiceRecording ? juce::Colours::white : Theme::text.withAlpha (0.7f));
        g.setFont (Theme::fontBold (24.0f));
        g.drawText (big, nr.withTrimmedBottom (16.0f), juce::Justification::centred);
        g.setColour (c);
        g.setFont (Theme::fontCaps (9.5f));
        g.drawText (small, nr.removeFromBottom (18.0f), juce::Justification::centred);
    }
    if (! meterRect.isEmpty())
    {
        auto mr = meterRect.toFloat();
        Theme::drawScreen (g, mr, 3.0f);
        const float lvl = juce::jlimit (0.0f, 1.0f, std::sqrt (proc.getVoiceLevel()));
        const int segs = 14;
        const float sh = (mr.getHeight() - 4.0f) / (float) segs;
        for (int i = 0; i < segs; ++i)
        {
            const bool lit = (float) (i + 1) / (float) segs <= lvl + 0.001f;
            const auto col = i >= segs - 2 ? Theme::recCol : (i >= segs - 5 ? Theme::ideasCol : Theme::addCol);
            g.setColour (lit ? col : col.withAlpha (0.12f));
            g.fillRoundedRectangle (mr.getX() + 2.0f, mr.getBottom() - 2.0f - (float) (i + 1) * sh + 1.0f, mr.getWidth() - 4.0f, sh - 2.0f, 1.0f);
        }
    }
}

void MelodyHelperEditor::resized()
{
    modules.clear();
    const int m = 14, gap = 10, pad = 12;
    auto r = getLocalBounds().reduced (m, 10);

    // ---- шапка ----
    auto head = r.removeFromTop (36);
    head.removeFromLeft (38);
    title.setBounds (head.removeFromLeft (136));
    versionLabel.setBounds (head.removeFromLeft (30).withTrimmedTop (4));
    passToggle.setBounds (head.removeFromRight (132));
    recordToggle.setBounds (head.removeFromRight (120));
    head.removeFromRight (10);
    sourceBox.setBounds (head.removeFromRight (230).reduced (0, 4));
    // жанр по центру как дисплей пресета
    auto gd = head.withSizeKeepingCentre (juce::jmin (330, head.getWidth() - 20), 30);
    prevGenre.setBounds (gd.removeFromLeft (30));
    nextGenre.setBounds (gd.removeFromRight (30));
    gd.reduce (6, 0);
    genreDisplay = gd;
    genreBox.setBounds (gd.reduced (40, 1).withTrimmedRight (-30));
    r.removeFromTop (gap);

    // ---- модули ----
    auto row = r.removeFromTop (240);
    const int total = row.getWidth() - 5 * gap;
    const int wVoice = total * 21 / 100, wHarm = total * 16 / 100, wChord = total * 21 / 100,
              wMel = total * 20 / 100, wDrum = total * 13 / 100;
    auto addModule = [&] (int w, const juce::String& t, juce::Colour c)
    {
        auto mr = w > 0 ? row.removeFromLeft (w) : row;
        if (w > 0) row.removeFromLeft (gap);
        modules.push_back ({ mr, t, c });
        return mr.withTrimmedTop (30).reduced (pad, 6).withTrimmedBottom (4);
    };
    // кнопка питания — слева в шапке модуля
    auto power = [&] (juce::ToggleButton& t)
    {
        modules.back().led = 2;
        const auto mr = modules.back().r;
        t.setBounds (mr.getX() + 13, mr.getY() + 4, 22, 22);
    };
    // ряд «звук + окно синта»
    auto soundRow = [&] (juce::Rectangle<int>& c, juce::ToggleButton&, juce::ComboBox& b, juce::Button* win)
    {
        auto rr = c.removeFromTop (26);
        if (win != nullptr) { win->setBounds (rr.removeFromRight (28)); rr.removeFromRight (4); }
        b.setBounds (rr);
        c.removeFromTop (6);
    };
    // ГОЛОС
    {
        auto c = addModule (wVoice, RU ("ГОЛОС"), Theme::voiceCol);
        power (voicePower);
        auto top = c.removeFromTop (78);
        recBtn.setBounds (top.removeFromLeft (64).withSizeKeepingCentre (60, 60));
        top.removeFromLeft (8);
        meterRect = top.removeFromRight (12).reduced (0, 4);
        top.removeFromRight (6);
        auto knob = top.removeFromRight (56);
        voiceStrength.setBounds (knob.removeFromTop (58));
        strengthLabel.setBounds (knob);
        top.removeFromRight (6);
        voiceNoteRect = top.reduced (0, 6);
        c.removeFromTop (8);
        auto r2 = c.removeFromTop (28);
        voiceGridBox.setBounds (r2.removeFromLeft (juce::jmax (92, r2.getWidth() - 150)));
        r2.removeFromLeft (6);
        micBtn.setBounds (r2.removeFromRight (64));
        r2.removeFromRight (4);
        voiceSnap.setBounds (r2);
        c.removeFromTop (6);
        voiceStatus.setBounds (c);
    }
    // ГАРМОНИЯ: тональность, размер, октавы, BPM; внизу «Анализ» и «Очистить»
    {
        auto c = addModule (wHarm, RU ("ГАРМОНИЯ"), Theme::harmonyCol);
        modules.back().led = 0;   // у гармонии нет питания — только надпись
        modules.back().arrows = false;
        keyBox.setBounds (c.removeFromTop (28));
        c.removeFromTop (5);
        meterBox.setBounds (c.removeFromTop (28));
        c.removeFromTop (5);
        octBox.setBounds (c.removeFromTop (28));
        c.removeFromTop (6);
        auto btns = c.removeFromBottom (28);
        analyseBtn.setBounds (btns.removeFromLeft (btns.getWidth() / 2 - 3));
        btns.removeFromLeft (6);
        clearBtn.setBounds (btns);
        c.removeFromBottom (4);
        keyNowLabel.setBounds (c.removeFromTop (20));
        bpmLabel.setBounds (c);
    }
    // АККОРДЫ: генерация, идеи, звук, как играть, ручки ШИРИНА / МЕЛОДИЧНОСТЬ / РАНДОМ
    {
        auto c = addModule (wChord, RU ("АККОРДЫ"), Theme::chordCol);
        modules.back().arrows = false;
        power (chordsToggle);
        chordOctave.setBounds (modules.back().r.getRight() - 16 - 72, modules.back().r.getY() + 5, 72, 20);
        auto r1 = c.removeFromTop (28);
        chordIdeasBtn.setBounds (r1.removeFromRight (juce::jmin (84, r1.getWidth() / 2)));
        r1.removeFromRight (6);
        chordGenBtn.setBounds (r1);
        c.removeFromTop (6);
        soundRow (c, chordsToggle, chordSoundBox, &chordWinBtn);
        chordStyleBox.setBounds (c.removeFromTop (26));
        c.removeFromTop (4);
        const int kw = c.getWidth() / 3;
        juce::Slider* ks[] = { &spreadKnob, &colourKnob, &advSlider };
        juce::Label* ls[] = { &spreadLabel, &colourLabel, &advLabel };
        for (int i = 0; i < 3; ++i)
        {
            auto col = i < 2 ? c.removeFromLeft (kw) : c;
            ls[i]->setBounds (col.removeFromBottom (14));
            ks[i]->setBounds (col.withSizeKeepingCentre (juce::jmin (col.getWidth(), col.getHeight()), juce::jmin (col.getWidth(), col.getHeight())));
        }
        advLeft.setVisible (false); advRight.setVisible (false);
        chordsTitle.setVisible (false);
    }
    // МЕЛОДИЯ: звук и генерация линий
    {
        auto c = addModule (wMel, RU ("МЕЛОДИЯ"), Theme::ideasCol);
        modules.back().arrows = false;
        power (melodyToggle);
        melOctave.setBounds (modules.back().r.getRight() - 16 - 72, modules.back().r.getY() + 5, 72, 20);
        auto r1 = c.removeFromTop (26);
        melWinBtn.setBounds (r1.removeFromRight (28));
        r1.removeFromRight (4);
        melSoundBox.setBounds (r1);
        c.removeFromTop (10);
        auto r2 = c.removeFromTop (28);
        melGenBtn.setBounds (r2.removeFromLeft (r2.getWidth() / 2 - 3));
        r2.removeFromLeft (6);
        arpBtn.setBounds (r2);
        c.removeFromTop (4);
        const int kw = c.getWidth() / 3;
        for (int i = 0; i < 3; ++i)
        {
            auto col = i < 2 ? c.removeFromLeft (kw) : c;
            melKnobLabels[i].setBounds (col.removeFromBottom (14));
            const int d = juce::jmin (col.getWidth(), col.getHeight());
            melKnobs[i].setBounds (col.withSizeKeepingCentre (d, d));
        }
    }
    // УДАРНЫЕ: набор, части, уровень
    {
        auto c = addModule (wDrum, RU ("УДАРНЫЕ"), Theme::soundCol);
        power (drumsToggle);
        kitBox.setBounds (c.removeFromTop (26));
        c.removeFromTop (6);
        for (int rr = 0; rr < 2; ++rr)
        {
            auto line = c.removeFromTop (24);
            const int pw = line.getWidth() / 2;
            drumParts[(size_t) (rr * 2)].setBounds (line.removeFromLeft (pw));
            drumParts[(size_t) (rr * 2 + 1)].setBounds (line);
            c.removeFromTop (4);
        }
        drumLabel.setBounds (c.removeFromBottom (14));
        drumLabel.setVisible (true);
        drumLevelSlider.setBounds (c.withSizeKeepingCentre (juce::jmin (c.getWidth(), c.getHeight()), juce::jmin (c.getWidth(), c.getHeight())));
    }
    // ВЫХОД: общая громкость
    {
        auto c = addModule (0, RU ("ВЫХОД"), Theme::soundCol);
        power (outPower);
        volLabel.setBounds (c.removeFromBottom (14));
        volLabel.setText (RU ("ГРОМК."), juce::dontSendNotification);
        volLabel.setFont (Theme::fontCaps (10.0f));
        volLabel.setJustificationType (juce::Justification::centred);
        volSlider.setBounds (c.withSizeKeepingCentre (juce::jmin (40, c.getWidth()), c.getHeight()));
        soundTitle.setVisible (false);
    }
    r.removeFromTop (gap);

    // ---- низ ----
    statusLabel.setBounds (r.removeFromBottom (18).withTrimmedLeft (4));
    r.removeFromBottom (4);

    // ---- варианты ----
    listCard = r.removeFromLeft (270);
    {
        auto c = listCard.reduced (pad);
        auto th = c.removeFromTop (24);
        shuffleBtn.setBounds (th.removeFromRight (30));
        variantsTitle.setBounds (th);
        c.removeFromTop (6);
        auto mr = c.removeFromTop (24);
        const int bw = mr.getWidth() / Moods::count;
        for (auto& b : moodBtns) b.setBounds (mr.removeFromLeft (bw).reduced (1, 0));
        c.removeFromTop (8);
        list.setBounds (c.reduced (4));
    }
    r.removeFromLeft (gap);

    // ---- подробно ----
    detailsCard = r.removeFromBottom (juce::jmax (104, r.getHeight() / 4));
    {
        auto c = detailsCard.reduced (pad);
        detailsTitle.setBounds (c.removeFromTop (20));
        c.removeFromTop (8);
        details.setBounds (c.reduced (6, 4));
    }
    r.removeFromBottom (gap);

    // ---- мелодия + аккорды ----
    rollCard = r;
    auto rc = r.reduced (pad);
    auto rh = rc.removeFromTop (30);
    rollTitle.setBounds (rh.removeFromLeft (150));
    sendBtn.setBounds (rh.removeFromRight (116));
    rh.removeFromRight (6);
    exportBtn.setBounds (rh.removeFromRight (104));
    rh.removeFromRight (6);
    saveBtn.setBounds (rh.removeFromRight (116));
    rh.removeFromRight (12);
    stopBtn.setBounds (rh.removeFromRight (92));
    rh.removeFromRight (6);
    haltBtn.setBounds (rh.removeFromRight (88));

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
    arpBtn.setVisible (true);
}

// ---- звук: встроенный или свой синт ----
void MelodyHelperEditor::refreshSoundBoxes()
{
    auto fill = [this] (juce::ComboBox& box, SynthSlot& slot, bool external, int preset)
    {
        box.clear (juce::dontSendNotification);
        juce::String group;
        const auto& list = Sounds::presets();
        for (int i = 0; i < (int) list.size(); ++i)
        {
            if (RU (list[(size_t) i].group) != group) { group = RU (list[(size_t) i].group); box.addSectionHeading (group); }
            box.addItem (RU (list[(size_t) i].name), i + 1);
        }
        box.addSectionHeading (RU ("Свои синты (VST3)"));
        if (slot.isActive()) box.addItem (slot.getName(), 900);
        box.addItem (RU ("Выбрать синт…"), 901);
        box.setSelectedId (external && slot.isActive() ? 900 : preset + 1, juce::dontSendNotification);
    };
    fill (melSoundBox, proc.melSlot, proc.melExternal.load(), proc.melodyPreset.load());
    fill (chordSoundBox, proc.chordSlot, proc.chordExternal.load(), proc.chordPreset.load());
    melWinBtn.setEnabled (proc.melSlot.isActive() && proc.melExternal.load());
    chordWinBtn.setEnabled (proc.chordSlot.isActive() && proc.chordExternal.load());
}

void MelodyHelperEditor::soundChosen (bool chordsSlot)
{
    auto& box = chordsSlot ? chordSoundBox : melSoundBox;
    auto& slot = chordsSlot ? proc.chordSlot : proc.melSlot;
    auto& ext = chordsSlot ? proc.chordExternal : proc.melExternal;
    const int id = box.getSelectedId();
    if (id == 901) { chooseSynth (chordsSlot); return; }
    if (id == 900) { ext.store (true); refreshSoundBoxes(); openSynthWindow (chordsSlot); return; }
    if (id <= 0) return;
    ext.store (false);
    (chordsSlot ? proc.chordPreset : proc.melodyPreset).store (id - 1);
    juce::ignoreUnused (slot);
    refreshSoundBoxes();
}

void MelodyHelperEditor::chooseSynth (bool chordsSlot)
{
    auto& lib = SynthLibrary::get();
    juce::PopupMenu m;
    const auto list = lib.instruments();
    juce::String maker;
    juce::PopupMenu sub;
    std::vector<juce::PluginDescription> items (list.begin(), list.end());
    for (size_t i = 0; i < items.size(); ++i)
    {
        const auto mk = items[i].manufacturerName.isEmpty() ? RU ("Другие") : items[i].manufacturerName;
        if (mk != maker && sub.getNumItems() > 0) { m.addSubMenu (maker, sub); sub = juce::PopupMenu(); }
        maker = mk;
        sub.addItem ((int) i + 1, items[i].name);
    }
    if (sub.getNumItems() > 0) m.addSubMenu (maker, sub);
    if (items.empty()) m.addItem (-100, RU ("Синты ещё не найдены"), false);
    m.addSeparator();
    m.addItem (-1, lib.isScanning() ? RU ("Идёт поиск синтов…") : RU ("Найти установленные синты (VST3)"), ! lib.isScanning());
    juce::Component::SafePointer<MelodyHelperEditor> safe (this);
    auto& box = chordsSlot ? chordSoundBox : melSoundBox;
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&box), [safe, items, chordsSlot] (int r)
    {
        if (safe == nullptr) return;
        auto* ed = safe.getComponent();
        if (r == -1)
        {
            ed->statusLabel.setText (RU ("Ищу установленные синты VST3… (первый раз до минуты)"), juce::dontSendNotification);
            SynthLibrary::get().startScan ([safe, chordsSlot]
            {
                if (safe == nullptr) return;
                safe->statusLabel.setText (RU ("Найдено синтов: ") + juce::String (SynthLibrary::get().instruments().size()),
                                           juce::dontSendNotification);
                safe->chooseSynth (chordsSlot);
            });
            ed->refreshSoundBoxes();
            return;
        }
        if (r <= 0 || r > (int) items.size()) { ed->refreshSoundBoxes(); return; }
        const auto d = items[(size_t) r - 1];
        auto& slot = chordsSlot ? ed->proc.chordSlot : ed->proc.melSlot;
        ed->statusLabel.setText (RU ("Загружаю ") + d.name + "…", juce::dontSendNotification);
        slot.load (d, [safe, chordsSlot, name = d.name] (const juce::String& err)
        {
            if (safe == nullptr) return;
            if (err.isNotEmpty()) { safe->statusLabel.setText (RU ("Не удалось загрузить ") + name + ": " + err, juce::dontSendNotification); safe->refreshSoundBoxes(); return; }
            (chordsSlot ? safe->proc.chordExternal : safe->proc.melExternal).store (true);
            safe->refreshSoundBoxes();
            safe->statusLabel.setText (name + RU (chordsSlot ? " — звук аккордов" : " — звук мелодии"), juce::dontSendNotification);
            safe->openSynthWindow (chordsSlot);
        });
    });
}

void MelodyHelperEditor::openSynthWindow (bool chordsSlot)
{
    auto& slot = chordsSlot ? proc.chordSlot : proc.melSlot;
    auto& win = chordsSlot ? chordWin : melWin;
    if (slot.getInstance() == nullptr) return;
    if (win != nullptr)
    {
        if (win->isMinimised()) win->setMinimised (false);
        win->toFront (true);
        return;
    }
    juce::Component::SafePointer<MelodyHelperEditor> safe (this);
    win = std::make_unique<SynthWindow> (*slot.getInstance(), [safe, chordsSlot]
    {
        if (safe != nullptr) juce::MessageManager::callAsync ([safe, chordsSlot] { if (safe != nullptr) (chordsSlot ? safe->chordWin : safe->melWin).reset(); });
    });
}

void MelodyHelperEditor::updateVoiceUi()
{
    const int st = proc.getVoiceState();
    const bool rec = st == MelodyHelperProcessor::VoiceRecording || st == MelodyHelperProcessor::VoiceWaiting;
    recBtn.setToggleState (rec, juce::dontSendNotification);
    micBtn.setEnabled (proc.source.load() == 2);
    juce::String txt;
    const int src = proc.source.load();
    if (st == MelodyHelperProcessor::VoiceWaiting) txt = RU ("Включи Play в FL и пой");
    else if (st == MelodyHelperProcessor::VoiceRecording) txt = RU ("Пой… Стоп в FL или кнопка = готово");
    else if (proc.voiceMessage.isNotEmpty()) txt = proc.voiceMessage;
    else if (src == 0) txt = RU ("Нажми ● — источник переключится на голос");
    else if (src == 1) txt = proc.isVoiceMicConnected() ? RU ("Voice Mic на связи. Нажми ● и включи Play")
                                                        : RU ("Поставь Voice Mic на канал микшера с микрофоном");
    else txt = proc.getMic().isOpen() ? RU ("Микрофон: ") + proc.getMic().deviceName() : RU ("Выбери «Вход» и нажми ●");
    voiceStatus.setText (txt, juce::dontSendNotification);
    repaint (voiceNoteRect.expanded (2));
    repaint (meterRect.expanded (2));
}

void MelodyHelperEditor::showMicSetup()
{
    if (! proc.getMic().isOpen())
    {
        const auto err = proc.openMic();
        if (err.isNotEmpty()) { proc.voiceMessage = err; updateVoiceUi(); return; }
    }
    auto* sel = new juce::AudioDeviceSelectorComponent (proc.getMic().getManager(), 1, 2, 0, 0, false, false, false, false);
    sel->setSize (460, 300);
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (sel);
    o.dialogTitle = RU ("Вход для голоса");
    o.componentToCentreAround = this;
    o.dialogBackgroundColour = juce::Colour (0xff22252b);
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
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
NoteList MelodyHelperEditor::chordNotes (const ChordList& c, float vel) const
{
    auto out = Chords::render (c, analysis.keyRoot, analysis.minor, vel, proc.chordStyle.load(),
                               proc.chordWidth.load(), proc.chordMelodic.load(), proc.chordRandom.load());
    if (const int o = proc.chordOctave.load())
        for (auto& n : out) n.pitch = juce::jlimit (0, 127, n.pitch + o * 12);
    return out;
}

NoteList MelodyHelperEditor::melOut (const NoteList& n) const
{
    return MelodyShape::apply (n, analysis.keyRoot, analysis.minor, proc.melWidth.load(), proc.melMelodic.load(), proc.melRandom.load(),
                               proc.melOctave.load());
}

void MelodyHelperEditor::showNotes (const NoteList& n, double len)
{
    rawShown = n; rawShownLen = len;
    roll.setNotes (melOut (n), len);
    updateKeyNow();
}

NoteList MelodyHelperEditor::withChords (const NoteList& n) const
{
    if (! proc.chordsInPreview.load() || chords.empty()) return n;
    NoteList out = n;
    auto cn = chordNotes (chords, 0.45f);
    out.insert (out.end(), cn.begin(), cn.end());
    return out;
}

void MelodyHelperEditor::restartPreview (bool keepPosition)
{
    if (playing == -2 || ! analysis.valid) return;
    if (playing == -1) proc.startPreview (withChords (melOut (melody)), analysis.lengthBeats, keepPosition);
    else if (playing < (int) variants.size())
        proc.startPreview (withChords (melOut (variants[(size_t) playing].notes)), variants[(size_t) playing].lengthBeats, keepPosition);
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
    showNotes ({}, a.lengthBeats);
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
    moodView = -1;
    updateMoodUi();
    list.updateContent();
    selectInList (0);
    showVariant (0);
    playSelected();
}

// ---- «+ Аккорды»: популярные прогрессии под мелодию ----
void MelodyHelperEditor::generateChordIdeas()
{
    ensureAnalysis();
    const bool haveVariant = selected >= 0 && selected < (int) variants.size() && variants[(size_t) selected].chords.empty();
    const NoteList base = haveVariant ? variants[(size_t) selected].notes : melody;
    auto ideas = Moods::chordIdeas (base, analysis, proc.genre.load(), seed);
    if (ideas.empty()) return;
    const auto src = ideas.front().source;
    variants.erase (std::remove_if (variants.begin(), variants.end(), [&] (const Variant& v) { return v.source == src; }), variants.end());
    variants.insert (variants.begin(), ideas.begin(), ideas.end());
    moodView = -1;
    updateMoodUi();
    list.updateContent();
    activateVariant (0);
    selectInList (0);
}

// ---- разделы настроений ----
void MelodyHelperEditor::rebuildRows()
{
    rows.clear();
    if (moodView < 0 && ! melody.empty() && ! scratchMode && analysis.valid) rows.push_back (-1);   // твоя мелодия
    for (int i = 0; i < (int) variants.size(); ++i)
        if (variants[(size_t) i].mood == moodView) rows.push_back (i);
}

int MelodyHelperEditor::rowOf (int index) const
{
    for (int r = 0; r < (int) rows.size(); ++r) if (rows[(size_t) r] == index) return r;
    return -1;
}

void MelodyHelperEditor::selectInList (int index)
{
    rebuildRows();
    const int r = rowOf (index);
    if (r >= 0) { list.selectRow (r, true, true); list.scrollToEnsureRowIsOnscreen (r); }
    else list.deselectAllRows();
}

void MelodyHelperEditor::updateMoodUi()
{
    if (moodView >= Moods::count) moodView = -1;
    for (int m = 0; m < Moods::count; ++m) moodBtns[(size_t) m].setToggleState (m == moodView, juce::dontSendNotification);
    variantsTitle.setText (moodView < 0 ? RU ("ВАРИАНТЫ") : capsRu (Moods::name (moodView)), juce::dontSendNotification);
    variantsTitle.setColour (juce::Label::textColourId, moodView < 0 ? Theme::ink : juce::Colour (Moods::colour (moodView)).darker (0.35f));
    rebuildRows();
    repaint();
}

void MelodyHelperEditor::generateMood (int mood)
{
    ensureAnalysis();
    // выбранный и играющий варианты не должны «съехать» на другие после удаления старого раздела
    auto remap = [&] (int& idx, int gone)
    {
        if (idx < 0 || idx >= (int) variants.size()) return;
        if (variants[(size_t) idx].mood == mood) { idx = gone; return; }
        int shift = 0;
        for (int i = 0; i < idx; ++i) if (variants[(size_t) i].mood == mood) ++shift;
        idx -= shift;
    };
    remap (selected, -1);
    remap (playing, -2);
    variants.erase (std::remove_if (variants.begin(), variants.end(), [&] (const Variant& v) { return v.mood == mood; }), variants.end());
    if (selected >= (int) variants.size()) selected = -1;
    auto vs = Moods::make (mood, scratchMode ? NoteList() : melody, analysis, proc.genre.load(), seed);
    variants.insert (variants.end(), vs.begin(), vs.end());
}

void MelodyHelperEditor::setMoodView (int mood)
{
    if (mood >= 0)
    {
        bool have = false;
        for (auto& v : variants) have = have || v.mood == mood;
        if (! have || moodView == mood) generateMood (mood);   // повторное открытие после «Перемешать» — заново
    }
    moodView = mood;
    updateMoodUi();
    list.updateContent();
    selectInList (selected);
    list.repaint();
    statusLabel.setText (mood < 0 ? RU ("Вариантов: ") + juce::String ((int) rows.size())
                                  : Moods::letter (mood) + " · " + Moods::name (mood) + ": " + Moods::hint (mood)
                                        + RU (". Нажми на вариант — встанут мелодия и аккорды."),
                         juce::dontSendNotification);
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
    roll.setChordNotes (chordNotes (chords, 0.55f));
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
    { shown = -1; showNotes (melody, analysis.lengthBeats); }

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
    else { shown = -1; showNotes (melody, analysis.lengthBeats); }
    infoLabel.setText ((scratchMode ? RU ("Без записанной мелодии · тональность: ") : RU ("Тональность: "))
                           + Analyzer::keyName (analysis) + RU (" · тактов: ") + juce::String (analysis.bars),
                       juce::dontSendNotification);
    restartPreview (true);
    list.repaint();
}

// «Обновить» участок: новая мелодия только под одним аккордом, остальное не трогаем
void MelodyHelperEditor::refreshChord (int i)
{
    if (i < 0 || i >= (int) chords.size()) return;
    ensureAnalysis();
    const auto& mel = selected >= 0 && selected < (int) variants.size() ? variants[(size_t) selected].notes : melody;
    const auto before = Chords::name (chords[(size_t) i], analysis.keyRoot, analysis.minor);
    chords[(size_t) i] = Chords::alternative (chords, i, mel, analysis, juce::Random::getSystemRandom().nextInt64());
    chordsChanged();
    statusLabel.setText (RU ("Аккорд обновлён: ") + before + " → " + Chords::name (chords[(size_t) i], analysis.keyRoot, analysis.minor),
                         juce::dontSendNotification);
}

void MelodyHelperEditor::refreshSegment (int chordIndex)
{
    if (chordIndex < 0 || chordIndex >= (int) chords.size()) return;
    ensureAnalysis();
    if (selected < 0 || selected >= (int) variants.size())
    {
        // правим не сам оригинал, а его копию
        Variant v;
        v.title = melody.empty() ? RU ("Новая мелодия") : RU ("Правка оригинала");
        v.kind = RU ("Новое");
        v.description = RU ("Мелодия, в которой отдельные участки обновлены кнопкой «Обновить».");
        v.source = RU ("Ручная правка по участкам");
        v.score = 0.7;
        v.notes = melody;
        v.lengthBeats = analysis.lengthBeats;
        v.mood = moodView;
        variants.insert (variants.begin(), v);
        if (playing >= 0) ++playing;
        selected = 0;
        list.updateContent();
        selectInList (0);
    }
    auto& v = variants[(size_t) selected];
    const double s0 = chords[(size_t) chordIndex].start, s1 = s0 + chords[(size_t) chordIndex].length;
    const bool arp = v.source == RU ("Генератор арпеджио по аккордам");

    // соседние ноты — чтобы новый кусок плавно стыковался
    int prevPitch = -1, nextPitch = -1;
    double prevStart = -1e9, nextStart = 1e9;
    for (auto& n : v.notes)
    {
        if (n.start < s0 - 1e-6 && n.start > prevStart) { prevStart = n.start; prevPitch = n.pitch; }
        if (n.start >= s1 - 1e-6 && n.start < nextStart) { nextStart = n.start; nextPitch = n.pitch; }
    }
    int lo = 127, hi = 0;
    for (auto& n : v.notes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }

    NoteList best; double bestCost = 1e18;
    juce::Random rnd (juce::Random::getSystemRandom().nextInt64());
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        auto lines = arp ? LineGen::arpeggios (chords, analysis, proc.genre.load(), rnd.nextInt64())
                         : LineGen::melodies (chords, analysis, proc.genre.load(), rnd.nextInt64());
        for (auto& l : lines)
        {
            NoteList seg;
            for (auto n : l.notes)
                if (n.start >= s0 - 1e-6 && n.start < s1 - 1e-6)
                {
                    n.length = juce::jmin (n.length, s1 - n.start);
                    seg.push_back (n);
                }
            if (seg.empty()) continue;
            // такой же кусок, как был — не годится
            NoteList old;
            for (auto& n : v.notes) if (n.start >= s0 - 1e-6 && n.start < s1 - 1e-6) old.push_back (n);
            bool same = old.size() == seg.size();
            for (size_t k = 0; same && k < seg.size(); ++k) same = old[k].pitch == seg[k].pitch && std::abs (old[k].start - seg[k].start) < 1e-6;
            if (same) continue;
            // переносим по октавам ближе к диапазону мелодии и оцениваем стыки
            if (! v.notes.empty())
            {
                const int centre = (lo + hi) / 2;
                int mid = 0; for (auto& n : seg) mid += n.pitch; mid /= (int) seg.size();
                const int shift = (int) std::lround ((centre - mid) / 12.0) * 12;
                for (auto& n : seg) n.pitch = juce::jlimit (0, 127, n.pitch + shift);
            }
            double cost = rnd.nextDouble() * 2.0;
            if (prevPitch >= 0) cost += std::abs (seg.front().pitch - prevPitch);
            if (nextPitch >= 0) cost += std::abs (seg.back().pitch - nextPitch);
            if (cost < bestCost) { bestCost = cost; best = seg; }
        }
    }
    if (best.empty()) { statusLabel.setText (RU ("Не получилось обновить участок"), juce::dontSendNotification); return; }

    NoteList out;
    for (auto& n : v.notes)
        if (n.start < s0 - 1e-6 || n.start >= s1 - 1e-6)
        {
            auto m = n;
            if (m.start < s0 && m.start + m.length > s0) m.length = s0 - m.start;   // не залезать в обновлённый участок
            out.push_back (m);
        }
    out.insert (out.end(), best.begin(), best.end());
    std::sort (out.begin(), out.end(), [] (const MNote& a, const MNote& b) { return a.start < b.start; });
    v.notes = out;
    showVariant (selected);
    playSelected();
    list.repaint();
    statusLabel.setText (RU ("Обновлён участок ") + juce::String (chordIndex + 1) + RU (" (аккорд ")
                             + Chords::name (chords[(size_t) chordIndex], analysis.keyRoot, analysis.minor) + ")",
                         juce::dontSendNotification);
}

void MelodyHelperEditor::regenerate()
{
    updateBpmText();
    if (! analysis.valid) return;
    variants = Generator::makeVariants (melody, analysis, proc.genre.load(), seed);
    selected = -1;
    if (playing >= 0) playing = -2;
    if (moodView >= 0) generateMood (moodView);
    updateMoodUi();
    list.updateContent();
    list.deselectAllRows();
    list.repaint();
    details.setText (RU ("Нажми на вариант слева — он сразу заиграет.\n\nСовет по жанру: ")
                     + Generator::genreTip (proc.genre.load(), seed));
    statusLabel.setText (RU ("Вариантов: ") + juce::String ((int) rows.size()), juce::dontSendNotification);
}

void MelodyHelperEditor::updateBpmText()
{
    bpmLabel.setText (Generator::recommendBpm (analysis, proc.genre.load(), proc.getHostBpm()), juce::dontSendNotification);
}

// Play / Стоп: то, что на экране (выбранный вариант или оригинал), без переключений
void MelodyHelperEditor::togglePlay()
{
    if (proc.isPreviewing() || proc.isPausedWithHost())
    {
        proc.pausePreview();
        statusLabel.setText (RU ("Пауза — Play продолжит с этого места"), juce::dontSendNotification);
        return;
    }
    if (proc.isPreviewPaused() && playing == shown)
    {
        proc.resumePreview();
        statusLabel.setText (RU ("Играет: ") + (shown < 0 ? RU ("твоя мелодия") : variants[(size_t) shown].title), juce::dontSendNotification);
        return;
    }
    int what = shown;
    if (what >= (int) variants.size()) what = -1;
    if (what < 0 && selected >= 0 && selected < (int) variants.size() && melody.empty()) what = selected;
    if (what < 0 && (melody.empty() || ! analysis.valid))
    {
        statusLabel.setText (RU ("Нечего играть: выбери вариант слева или запиши мелодию"), juce::dontSendNotification);
        return;
    }
    playing = what;
    restartPreview (false);
    list.repaint();
    statusLabel.setText (RU ("Играет: ") + (what < 0 ? RU ("оригинал") : variants[(size_t) what].title), juce::dontSendNotification);
}

void MelodyHelperEditor::showVariant (int index)
{
    if (index < 0 || index >= (int) variants.size()) return;
    selected = index;
    shown = index;
    auto& v = variants[(size_t) index];
    showNotes (v.notes, v.lengthBeats);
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

void MelodyHelperEditor::paintListBoxItem (int listRow, juce::Graphics& g, int w, int h, bool sel)
{
    if (listRow < 0 || listRow >= (int) rows.size()) return;
    const int row = rows[(size_t) listRow];
    if (row >= (int) variants.size()) return;
    Variant orig;
    if (row < 0)
    {
        orig.kind = RU ("Оригинал");
        orig.title = RU ("Твоя мелодия");
        orig.score = 1.0;
    }
    auto& v = row < 0 ? orig : variants[(size_t) row];
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (2.0f, 3.0f);
    const auto kc = kindColour (v.kind);
    if (sel)
    {
        g.setColour (Theme::accentSoft);
        g.fillRoundedRectangle (r, 8.0f);
    }
    else if (row == playing)
    {
        g.setColour (Theme::text.withAlpha (0.06f));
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

void MelodyHelperEditor::listBoxItemClicked (int listRow, const juce::MouseEvent&)
{
    rebuildRows();
    if (listRow < 0 || listRow >= (int) rows.size()) return;
    if (rows[(size_t) listRow] < 0)
    {
        // оригинал: показать и сыграть записанную мелодию
        selected = -1;
        shown = -1;
        playing = -1;
        showNotes (melody, analysis.lengthBeats);
        details.setText (RU ("Твоя мелодия — как записана (с дорожки FL, голосом или из .mid).\n\n") + analysis.summary);
        restartPreview (false);
        list.repaint();
        statusLabel.setText (RU ("Играет: твоя мелодия"), juce::dontSendNotification);
        return;
    }
    activateVariant (rows[(size_t) listRow]);
}

void MelodyHelperEditor::activateVariant (int index)
{
    if (index < 0 || index >= (int) variants.size()) return;
    auto& v = variants[(size_t) index];
    if (! v.chords.empty())
    {
        // идея аккордов / настроение: аккорды встают на дорожку;
        // «Вкл» у аккордов/мелодии/ударных не трогаем — их меняет только пользователь
        chords = v.chords;
        chordsChanged();
    }
    showVariant (index);
    playSelected();
}

// Агент тональности: что сейчас на экране (с ручками и октавой), а если пусто — что записано с дорожки
void MelodyHelperEditor::updateKeyNow()
{
    NoteList notes = melOut (rawShown);
    if (notes.empty()) notes = proc.getCapturedNotes();
    if (notes.empty())
    {
        keyNowLabel.setText (RU ("Тональность мелодии: нот пока нет"), juce::dontSendNotification);
        keyNowLabel.setColour (juce::Label::textColourId, Theme::inkDim);
        return;
    }
    const auto k = Analyzer::detectKey (notes);
    Analysis tmp; Analyzer::setKey (tmp, k.root, k.minor);
    juce::String t = RU ("Звучит в: ") + Analyzer::keyName (tmp);
    if (k.confidence >= 0.7f) t << RU (" (уверенно)");
    else if (k.confidence >= 0.4f) t << RU (" (скорее всего)");
    else t << RU (" (нот мало, неточно)");
    if (analysis.valid && (k.root != analysis.keyRoot || k.minor != analysis.minor))
        t << RU (" · выбрано ") << Analyzer::keyName (analysis);
    keyNowLabel.setText (t, juce::dontSendNotification);
    keyNowLabel.setColour (juce::Label::textColourId, Theme::ink);
}

void MelodyHelperEditor::timerCallback()
{
    if (++keyNowTick >= 8) { keyNowTick = 0; updateKeyNow(); }   // ~2 раза в секунду
    if (proc.sessionLoads.load() != lastSessionLoads)   // FL загрузил проект/пресет, пока окно открыто
    {
        lastSessionLoads = proc.sessionLoads.load();
        applyTheme();
        if (analysis.valid) restoreFromSession();
    }
    updateVoiceUi();
    {
        const bool on = proc.isPreviewing() || proc.isPausedWithHost();
        if (stopBtn.getButtonText() != (on ? RU ("Пауза") : juce::String ("Play")))
        {
            Theme::setIcon (stopBtn, on ? "pause" : "play");
            stopBtn.setButtonText (on ? RU ("Пауза") : juce::String ("Play"));
        }
    }
    if (SynthLibrary::get().isScanning())
        statusLabel.setText (RU ("Поиск синтов: ") + juce::String ((int) (SynthLibrary::get().progress() * 100)) + "%  "
                             + SynthLibrary::get().currentFile().fromLastOccurrenceOf ("\\", false, false), juce::dontSendNotification);
    if (proc.voiceTakes.load() != lastVoiceTakes)   // пришёл распознанный голос
    {
        lastVoiceTakes = proc.voiceTakes.load();
        proc.bars.store (0);
        selected = -1;
        analyse();
        { shown = -1; showNotes (melody, analysis.lengthBeats); }
        statusLabel.setText (proc.voiceMessage, juce::dontSendNotification);
    }
    if (++slowTick % 3 != 0) return;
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
    const NoteList notes = melOut (haveVariant ? variants[(size_t) selected].notes : melody);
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
    for (auto& n : chordNotes (chords, 0.7f))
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

// ---- «В проект»: тот же синт с теми же настройками + MIDI ----
void MelodyHelperEditor::exportToProject()
{
    const bool haveVariant = selected >= 0 && selected < (int) variants.size();
    const auto mel = melOut (haveVariant ? variants[(size_t) selected].notes : melody);
    const double len = haveVariant ? variants[(size_t) selected].lengthBeats : analysis.lengthBeats;
    if (mel.empty() && chords.empty())
    {
        statusLabel.setText (RU ("Нечего переносить: сначала «Анализ», «+ Мелодия» или голос"), juce::dontSendNotification);
        return;
    }
    auto dir = userFolder (RU ("В проект"))
                   .getChildFile (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"));
    if (! dir.createDirectory())
    {
        statusLabel.setText (RU ("Не удалось создать папку ") + dir.getFullPathName(), juce::dontSendNotification);
        return;
    }

    juce::StringArray steps;
    int presets = 0, mids = 0;
    auto part = [&] (const juce::String& title, bool external, SynthSlot& slot, const NoteList& notes, double lenBeats)
    {
        if (notes.empty()) return;
        auto tmp = writeMidi (notes, lenBeats, title);
        juce::String midName = title + ".mid";
        if (tmp.copyFileTo (dir.getChildFile (midName))) ++mids;
        if (external && slot.isActive())
        {
            const auto synth = juce::File::createLegalFileName (slot.getName());
            const auto mb = slot.getPreset();
            if (mb.getSize() > 0)
            {
                const auto presetName = title + " - " + synth + ".vstpreset";
                dir.getChildFile (presetName).replaceWithData (mb.getData(), mb.getSize());
                // все пресеты ещё и в одном месте: Рабочий стол\Melody Helper\Пресеты
                auto all = userFolder (RU ("Пресеты"));
                if (all.createDirectory())
                    all.getNonexistentChildFile (title + " - " + synth, ".vstpreset").replaceWithData (mb.getData(), mb.getSize());
                // копия в стандартную папку пресетов VST3 — её видят многие синты и хосты
                auto std3 = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VST3 Presets");
                auto vendor = juce::File::createLegalFileName (slot.getVendor());
                std3 = (vendor.isNotEmpty() ? std3.getChildFile (vendor) : std3).getChildFile (synth);
                if (std3.createDirectory())
                    std3.getChildFile ("Melody Helper - " + title + ".vstpreset").replaceWithData (mb.getData(), mb.getSize());
                ++presets;
                steps.add (title + ": " + RU ("добавь в Channel Rack синт «") + slot.getName()
                           + RU ("», перетащи на его окно файл «") + presetName
                           + RU ("» (или: меню пресетов синта → Load preset). Потом перетащи «") + midName
                           + RU ("» на этот канал в Piano roll или в плейлист."));
                return;
            }
        }
        steps.add (title + RU (": перетащи «") + midName + RU ("» в плейлист или на любой канал FL (звук встроенный — он остаётся в Melody Helper)."));
    };
    part (RU ("Мелодия"), proc.melExternal.load(), proc.melSlot, mel, len);
    if (! chords.empty())
        part (RU ("Аккорды"), proc.chordExternal.load(), proc.chordSlot,
              chordNotes (chords, 0.7f), analysis.lengthBeats);

    juce::String help = RU ("Как перенести в проект FL\n\n");
    for (int i = 0; i < steps.size(); ++i) help << juce::String (i + 1) << ". " << steps[i] << "\n\n";
    help << RU ("Все пресеты собраны в Рабочий стол\\Melody Helper\\Пресеты. Если FL не принял .vstpreset: копия лежит и в Документы\\VST3 Presets — открой её из браузера пресетов самого синта.");
    dir.getChildFile (RU ("Как перенести.txt")).replaceWithText (help);

    statusLabel.setText (RU ("В проект: пресетов ") + juce::String (presets) + ", MIDI " + juce::String (mids)
                         + " → " + dir.getFullPathName(), juce::dontSendNotification);
    dir.startAsProcess();   // открыть папку в проводнике
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, RU ("В проект"), help, "OK", this);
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
