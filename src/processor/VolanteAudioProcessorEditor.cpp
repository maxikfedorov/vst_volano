#include "processor/VolanteAudioProcessorEditor.h"
#include "processor/VolanteAudioProcessor.h"
#include "processor/ParameterIDs.h"
#include "dsp/TempoSync.h"
#include "BinaryData.h"
#include <cmath>

namespace volante
{
namespace
{
constexpr int designWidth = 870;
constexpr int designHeight = 637;
constexpr int designTopBar = 48;

juce::String dbSuffix (float value)
{
    return juce::String (value, 1) + " dB";
}

juce::String mixSuffix (float value)
{
    return juce::String (juce::roundToInt (value)) + " %";
}
} // namespace

VolanteAudioProcessorEditor::VolanteAudioProcessorEditor (VolanteAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);
    setOpaque (true);
    setWantsKeyboardFocus (true);
    setSize (870, 637); // 100 % of the new 870 x 637 design surface.
    // The pedal artwork has a fixed aspect. The host must never be allowed to
    // drag a free system frame: window scale changes only through Settings >
    // Window Scale.
    setConstrainer (nullptr);
    setResizable (false, false);
    addAndMakeVisible (mainContent);
    mainContent.setBounds (0, 0, designWidth, designHeight);

    juce::String layoutError;
    if (! layoutManager.loadFromJson (LayoutManager::getEmbeddedJson(), layoutError))
        setStatus ("Layout load error: " + layoutError);

    brandLabel.setText ("FEDOROV", juce::dontSendNotification);
    brandLabel.setColour (juce::Label::textColourId, juce::Colour (0xfff1e8cc));
    brandLabel.setJustificationType (juce::Justification::centredLeft);
    mainContent.addAndMakeVisible (brandLabel);

    brandSubLabel.setText ("V O L A N T E", juce::dontSendNotification);
    brandSubLabel.setColour (juce::Label::textColourId, juce::Colour (0xffa9e36b));
    brandSubLabel.setJustificationType (juce::Justification::centredLeft);
    mainContent.addAndMakeVisible (brandSubLabel);

    statusLabel.setJustificationType (juce::Justification::centredRight);
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff7f878d));
    mainContent.addAndMakeVisible (statusLabel);

    auto setupButton = [this] (juce::TextButton& button)
    {
        button.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff242a31));
        button.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffa9e36b));
        button.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffd8d2c2));
        button.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141619));
        mainContent.addAndMakeVisible (button);
    };

    for (auto* b : { &undoButton, &redoButton, &copyButton, &settingsButton, &saveButton })
        mainContent.addAndMakeVisible (*b);

    for (auto* b : { &presetPrevButton, &presetNextButton,
                     &aButton, &bButton,
                     &warpButton, &advancedButton, &helpButton, &tapeButton })
        setupButton (*b);

    helpButton.setClickingTogglesState (true);
    warpButton.setClickingTogglesState (true);
    advancedButton.setClickingTogglesState (true);
    tapeButton.setClickingTogglesState (true);
    warpButton.setVisible (false); // Time Warp now lives on the pedal, left of TIME.

    presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff181c21));
    presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff4b535a));
    presetBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xffe8e3d6));
    mainContent.addAndMakeVisible (presetBox);

    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 100)
        {
            const int index = id - 100;
            if (index >= 0 && index < (int) userPresetFiles.size())
                loadPresetFile (userPresetFiles[(size_t) index]);
        }
        else if (id > 0)
        {
            loadBuiltInPreset (id - 1);
        }
    };

    undoButton.onClick = [this]
    {
        processor.getUndoManager().undo();
        updateUndoRedoButtons();
    };
    redoButton.onClick = [this]
    {
        processor.getUndoManager().redo();
        updateUndoRedoButtons();
    };
    presetPrevButton.onClick = [this]
    {
        if (presetBox.getNumItems() > 0)
        {
            const int index = (presetBox.getSelectedItemIndex() - 1 + presetBox.getNumItems())
                            % presetBox.getNumItems();
            presetBox.setSelectedItemIndex (index, juce::sendNotificationSync);
        }
    };
    presetNextButton.onClick = [this]
    {
        if (presetBox.getNumItems() > 0)
        {
            const int index = (presetBox.getSelectedItemIndex() + 1) % presetBox.getNumItems();
            presetBox.setSelectedItemIndex (index, juce::sendNotificationSync);
        }
    };
    saveButton.onClick = [this]
    {
        // Floppy = contextual save. Shift-click forces Save As.
        const auto mods = juce::ModifierKeys::getCurrentModifiers();
        savePreset (mods.isShiftDown() || mods.isRightButtonDown());
    };

    aButton.onClick = [this] { switchAB (true); };
    bButton.onClick = [this] { switchAB (false); };
    copyButton.onClick = [this] { copyAB(); };

    warpButton.onClick = [this]
    {
        setParameterValue (params::P_WARP_ON, warpButton.getToggleState() ? 1.0f : 0.0f);
        setStatus (warpButton.getToggleState() ? "Time Warp enabled" : "Time Warp disabled");
    };
    advancedButton.onClick = [this]
    {
        advancedOpen = advancedButton.getToggleState();
        if (advancedPanel != nullptr)
            advancedPanel->setVisible (advancedOpen && ! debugMode);
        setStatus (advancedOpen ? "Advanced panel" : "Advanced panel hidden");
        resized();
    };
    helpButton.onClick = [this] { toggleHelpMode(); };
    tapeButton.onClick = [this]
    {
        tapeOpen = tapeButton.getToggleState();
        if (tapeVisualizer != nullptr)
            tapeVisualizer->setVisible (tapeOpen);
        setStatus (tapeOpen ? "Tape visualiser open" : "Tape visualiser hidden");
    };
    settingsButton.onClick = [this] { showSettingsMenu(); };

    mixKnob = std::make_unique<KnobComponent> (processor.getApvts(), params::P_MIX, "Mix", " %");
    mixKnob->setStepSize (1.0);
    mixKnob->setMinimalStyle (true);
    mixKnob->setValueFormatter ([] (double v) { return juce::String (juce::roundToInt (v)); });
    mixKnob->setPopupDisplayEnabled (true, true, this);
    mainContent.addAndMakeVisible (*mixKnob);

    mixLabel.setText ("MIX", juce::dontSendNotification);
    mixLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    mixLabel.setJustificationType (juce::Justification::centred);
    mainContent.addAndMakeVisible (mixLabel);

    levelMeter = std::make_unique<LevelMeterComponent>();
    mainContent.addAndMakeVisible (*levelMeter);

    advancedPanel = std::make_unique<AdvancedPanel> (processor.getApvts());
    mainContent.addChildComponent (*advancedPanel);
    advancedButton.setVisible (false);
    advancedPanel->setVisible (false);

    canvas = std::make_unique<PedalCanvas> (processor, layoutManager);
    mainContent.addAndMakeVisible (*canvas);
    canvas->setOnTap ([this] { handleTapTempo(); });
    canvas->setOnStatus ([this] (const juce::String& text) { setStatus (text); });

    tapeVisualizer = std::make_unique<TapeVisualizerComponent> (processor);
    mainContent.addAndMakeVisible (*tapeVisualizer);
    tapeVisualizer->setVisible (false);

    tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 520);
    tooltipWindow->setLookAndFeel (&lookAndFeel);

    // Default startup preset list: Init + the five factory voices.
    builtIns =
    {
        { "Init", {} },
        { "Warm Tape", {
            { params::P_TYPE, 2 }, { params::P_REC_LVL, 5.5f }, { params::P_WEAR, 5.0f },
            { params::P_MECH, 4.0f }, { params::P_SPRING, 3.5f }, { params::P_SPACING, 2.0f },
            { params::P_TIME, 500.0f }, { params::P_REPEATS, 55.0f }, { params::P_ECHO_LVL, 0.0f },
            { params::P_MIX, 50.0f }, { params::P_LOW_CUT, 3.0f }, { params::H_FB_4, 1.0f } } },
        { "Fat Drum", {
            { params::P_TYPE, 1 }, { params::P_REC_LVL, 7.5f }, { params::P_WEAR, 6.0f },
            { params::P_MECH, 3.0f }, { params::P_SPRING, 1.5f }, { params::P_SPACING, 0.0f },
            { params::P_TIME, 350.0f }, { params::P_REPEATS, 60.0f }, { params::P_ECHO_LVL, 0.0f },
            { params::P_MIX, 50.0f }, { params::P_LOW_CUT, 4.0f }, { params::H_FB_4, 1.0f } } },
        { "Golden Cloud", {
            { params::P_TYPE, 2 }, { params::P_REC_LVL, 4.5f }, { params::P_WEAR, 4.5f },
            { params::P_MECH, 5.0f }, { params::P_SPRING, 6.0f }, { params::P_SPACING, 2.0f },
            { params::P_TIME, 600.0f }, { params::P_REPEATS, 70.0f }, { params::P_ECHO_LVL, -2.0f },
            { params::P_MIX, 60.0f }, { params::H_FB_3, 1.0f }, { params::H_FB_4, 1.0f } } },
        { "Silver Ambient", {
            { params::P_TYPE, 0 }, { params::P_REC_LVL, 3.0f }, { params::P_WEAR, 4.0f },
            { params::P_MECH, 5.0f }, { params::P_SPRING, 7.0f }, { params::P_SPACING, 3.0f },
            { params::P_SPEED, 0.0f }, { params::P_TIME, 650.0f }, { params::P_REPEATS, 80.0f },
            { params::P_ECHO_LVL, -3.0f }, { params::P_MIX, 65.0f },
            { params::H_FB_3, 1.0f }, { params::H_FB_4, 1.0f } } },
        { "Studio Clean", {
            { params::P_TYPE, 0 }, { params::P_REC_LVL, 1.5f }, { params::P_WEAR, 2.0f },
            { params::P_MECH, 1.5f }, { params::P_SPRING, 2.0f }, { params::P_SPACING, 0.0f },
            { params::P_TIME, 400.0f }, { params::P_REPEATS, 35.0f }, { params::P_ECHO_LVL, 0.0f },
            { params::P_MIX, 35.0f } } }
    };

    rebuildPresetList();
    presetBox.setSelectedId (1, juce::dontSendNotification);

    stateA = processor.getApvts().copyState();
    stateB = stateA;
    updateABButtons();
    updateUndoRedoButtons();
    updateSyncUi();

    // Tooltips are only populated while Help Mode is active.
    toggleHelpMode();
    helpButton.setToggleState (false, juce::dontSendNotification);

    startTimerHz (30);
    setStatus ("Ready");
    resized();
}

VolanteAudioProcessorEditor::~VolanteAudioProcessorEditor()
{
    stopTimer();
    if (tooltipWindow != nullptr)
        tooltipWindow->setLookAndFeel (nullptr);
    tooltipWindow.reset();
    setLookAndFeel (nullptr);
}

void VolanteAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Even if a host forces a non-standard aspect, the letterbox fields use
    // the dark studio colour instead of an blinding white rectangle.
    g.fillAll (juce::Colour (0xff181a1d));

    drawTopBar (g);

    g.saveState();
    g.addTransform (mainContent.getTransform());
    g.restoreState();
}

void VolanteAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    if (snapshotHelpDemo)
        drawSnapshotDemo (g);
}

void VolanteAudioProcessorEditor::drawTopBar (juce::Graphics& g)
{
    const double scale = juce::jmin ((double) getWidth() / (double) designWidth,
                                     (double) getHeight() / (double) designHeight);
    const float offsetX = (float) ((getWidth() - designWidth * scale) * 0.5);
    const float offsetY = (float) ((getHeight() - designHeight * scale) * 0.5);
    const float topH = offsetY + (float) designTopBar * (float) scale;

    // Full host width: no truncated black bar behind the centred design.
    juce::ColourGradient bar (juce::Colour (0xff15181d), 0.0f, 0.0f,
                              juce::Colour (0xff0b0d10), 0.0f, topH, false);
    g.setGradientFill (bar);
    g.fillRect (0.0f, 0.0f, (float) getWidth(), topH);

    g.setColour (juce::Colour (0xff2b3137));
    g.drawHorizontalLine (juce::roundToInt (topH - 1.0f), 0.0f, (float) getWidth());
    g.setColour (juce::Colour (0xffa9e36b).withAlpha (0.75f));
    g.fillRect (offsetX + 14.0f * (float) scale, topH - 3.0f * (float) scale,
                104.0f * (float) scale, 2.0f * (float) scale);
}

void VolanteAudioProcessorEditor::drawSnapshotDemo (juce::Graphics& g)
{
    const float s = (float) getWidth() / (float) designWidth;
    const int topH = juce::roundToInt (designTopBar * s);

    // Help card.
    juce::Rectangle<float> card (160.0f * s, (float) topH + 64.0f * s,
                                 430.0f * s, 144.0f * s);
    g.setColour (juce::Colour (0xee15191e));
    g.fillRoundedRectangle (card, 9.0f * s);
    g.setColour (juce::Colour (0xffa9e36b).withAlpha (0.55f));
    g.drawRoundedRectangle (card, 9.0f * s, 1.2f * s);

    auto inner = card.reduced (14.0f * s, 10.0f * s);
    auto titleRect = inner.removeFromTop (20.0f * s);
    auto modifierRect = inner.removeFromBottom (18.0f * s);

    g.setColour (juce::Colour (0xffa9e36b));
    g.setFont (juce::Font (juce::jmax (10.0f, 13.0f * s), juce::Font::bold));
    g.drawText ("SPACING  -  Head Timing Geometry", titleRect,
                juce::Justification::topLeft, false);
    g.setColour (juce::Colour (0xffe8e3d6));
    g.setFont (juce::Font (juce::jmax (9.0f, 11.0f * s)));
    g.drawFittedText ("Morphs playback heads 1-4 between Even, Triplet, Golden Ratio and Silver Ratio timing grids.",
                      inner.toNearestInt(), juce::Justification::topLeft, 4);
    g.setColour (juce::Colour (0xff8d968a));
    g.setFont (juce::Font (juce::jmax (8.0f, 9.5f * s)));
    g.drawText ("Double-click: Reset  |  Alt+Drag: Fine Tune", modifierRect,
                juce::Justification::centredLeft, false);

    // Settings menu preview.
    const float menuW = 246.0f * s;
    const float menuH = 176.0f * s;
    juce::Rectangle<float> menu ((float) getWidth() - menuW - 18.0f * s,
                                 (float) topH + 8.0f * s, menuW, menuH);
    g.setColour (juce::Colour (0xee1b2026));
    g.fillRoundedRectangle (menu, 6.0f * s);
    g.setColour (juce::Colour (0xff4b535a));
    g.drawRoundedRectangle (menu, 6.0f * s, 1.0f * s);

    auto row = menu.reduced (10.0f * s, 7.0f * s);
    const float rowH = 22.0f * s;
    g.setFont (juce::Font (juce::jmax (8.0f, 10.0f * s)));
    g.setColour (juce::Colour (0xff8d968a));
    g.drawText ("SETTINGS", row.removeFromTop (18.0f * s), juce::Justification::centredLeft, false);
    for (auto text : { "Oversampling      >", "Window Scale      >", "Kill Dry", "Edit Layout (F12)" })
    {
        g.setColour (juce::Colour (0xffe8e3d6));
        g.drawText (text, row.removeFromTop (rowH), juce::Justification::centredLeft, false);
    }
}

void VolanteAudioProcessorEditor::resized()
{
    const double sx = (double) getWidth() / (double) designWidth;
    const double sy = (double) getHeight() / (double) designHeight;
    const double scale = juce::jmin (sx, sy);
    const float offsetX = (float) ((getWidth() - designWidth * scale) * 0.5);
    const float offsetY = (float) ((getHeight() - designHeight * scale) * 0.5);

    mainContent.setBounds (0, 0, designWidth, designHeight);
    mainContent.setTransform (juce::AffineTransform ((float) scale, 0.0f, offsetX,
                                                     0.0f, (float) scale, offsetY));

    // All coordinates below are in the fixed 870 x 637 design space.
    brandLabel.setBounds (12, 4, 94, 23);
    brandLabel.setFont (juce::Font (15.0f, juce::Font::bold));
    brandSubLabel.setBounds (12, 27, 94, 14);
    brandSubLabel.setFont (juce::Font (8.5f, juce::Font::bold));

    undoButton.setBounds (110, 10, 28, 28);
    redoButton.setBounds (142, 10, 28, 28);

    presetPrevButton.setBounds (178, 10, 20, 28);
    presetBox.setBounds (200, 10, 116, 28);
    presetNextButton.setBounds (318, 10, 20, 28);
    saveButton.setBounds (380, 10, 28, 28);

    aButton.setBounds (454, 10, 22, 28);
    copyButton.setBounds (480, 10, 26, 28);
    bButton.setBounds (510, 10, 22, 28);

    warpButton.setBounds (540, 10, 44, 28);
    helpButton.setBounds (540, 10, 26, 28);

    if (mixKnob != nullptr)
        mixKnob->setBounds (578, 10, 19, 19);
    mixLabel.setBounds (572, 31, 32, 11);
    mixLabel.setFont (juce::Font (9.5f, juce::Font::bold));

    if (levelMeter != nullptr)
        levelMeter->setBounds (608, 8, 64, 32);

    tapeButton.setBounds (678, 10, 38, 28);
    statusLabel.setBounds (722, 10, 78, 28);
    statusLabel.setFont (juce::Font (9.5f));
    settingsButton.setBounds (814, 10, 30, 28);

    if (tapeVisualizer != nullptr)
        tapeVisualizer->setBounds (160, designTopBar + 6, 550, 68);

    if (canvas != nullptr)
        canvas->setBounds (0, designTopBar, designWidth, designHeight - designTopBar);

    if (advancedPanel != nullptr)
    {
        advancedPanel->setBounds (160, designTopBar + 6, 520, 104);
        advancedPanel->setVisible (false);
    }

    if (resizeCorner != nullptr)
    {
        resizeCorner->setBounds (getWidth() - 16, getHeight() - 16, 16, 16);
        resizeCorner->toFront (false);
    }
}

void VolanteAudioProcessorEditor::parentHierarchyChanged()
{
    if (isShowing())
        grabKeyboardFocus();
}

bool VolanteAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (key.getKeyCode() == juce::KeyPress::F12Key)
    {
        setLayoutDebugMode (! debugMode);
        return true;
    }

    const auto lower = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) key.getKeyCode());
    if (debugMode && key.getModifiers().isCommandDown() && lower == 's')
    {
        saveLayoutToDisk();
        return true;
    }
    return false;
}

void VolanteAudioProcessorEditor::setLayoutDebugMode (bool shouldBeDebug)
{
    debugMode = shouldBeDebug;
    if (canvas != nullptr)
        canvas->setDebugMode (debugMode);
    if (advancedPanel != nullptr)
        advancedPanel->setVisible (advancedOpen && ! debugMode);

    setStatus (debugMode ? "LAYOUT DEBUG - drag, wheel radius, Ctrl+S save" : "Layout mode off");
    grabKeyboardFocus();
    resized();
    repaint();
}

void VolanteAudioProcessorEditor::saveLayoutToDisk()
{
    auto file = LayoutManager::getDefaultSaveFile();
    saveLayoutToFile (file);
    copyLayoutToClipboard();
    setStatus ("Saved + copied: " + file.getFullPathName());
}

void VolanteAudioProcessorEditor::saveLayoutToFile (const juce::File& file)
{
    juce::String error;
    if (layoutManager.saveToFile (file, error))
        setStatus ("Saved layout: " + file.getFullPathName());
    else
        setStatus ("Layout save failed: " + error);
}

void VolanteAudioProcessorEditor::copyLayoutToClipboard()
{
    juce::SystemClipboard::copyTextToClipboard (layoutManager.toJson());
}

void VolanteAudioProcessorEditor::writeSnapshotToFile (const juce::File& file)
{
    auto image = createComponentSnapshot (getLocalBounds(), true, 1.0f);
    juce::PNGImageFormat png;
    file.deleteFile();
    if (auto stream = file.createOutputStream())
        png.writeImageToStream (image, *stream);
}

void VolanteAudioProcessorEditor::prepareSnapshotDemo (bool showHelpAndMenu)
{
    snapshotHelpDemo = showHelpAndMenu;
    helpMode = showHelpAndMenu;
    helpButton.setToggleState (showHelpAndMenu, juce::dontSendNotification);
    if (canvas != nullptr) canvas->setHelpMode (showHelpAndMenu);
    if (advancedPanel != nullptr) advancedPanel->setHelpMode (showHelpAndMenu);
    repaint();
}

juce::String VolanteAudioProcessorEditor::getTimeKnobTextForTest() const
{
    if (canvas != nullptr)
        if (auto* knob = canvas->getKnob (params::P_TIME))
            return knob->getTextFromValue (knob->getValue());
    return {};
}

void VolanteAudioProcessorEditor::setTempoSyncForTest (bool sync)
{
    if (canvas != nullptr)
        canvas->setTempoSync (sync);
}

void VolanteAudioProcessorEditor::setLedDemoForTest (bool allOn)
{
    if (canvas != nullptr)
        canvas->setAllLedsForTest (allOn);
}

void VolanteAudioProcessorEditor::setKnobShadowForTest (bool shouldBeVisible)
{
    if (canvas != nullptr)
        canvas->setKnobShadowForTest (shouldBeVisible);
}

void VolanteAudioProcessorEditor::setMeterDemoForTest (bool enabled)
{
    if (levelMeter != nullptr)
        levelMeter->setLevelsForTest (enabled);
}

void VolanteAudioProcessorEditor::setTapeVisualizerForTest (bool open, bool demo)
{
    tapeOpen = open;
    tapeButton.setToggleState (open, juce::dontSendNotification);
    if (tapeVisualizer != nullptr)
    {
        tapeVisualizer->setVisible (open);
        tapeVisualizer->setDemoMode (demo);
    }
}

void VolanteAudioProcessorEditor::setSwitchStatesForTest (int typeValue, int speedValue)
{
    setParameterValue (params::P_TYPE, (float) typeValue);
    setParameterValue (params::P_SPEED, (float) speedValue);
    if (canvas != nullptr)
        canvas->repaint();
}

void VolanteAudioProcessorEditor::setTimeWarpForTest (bool shouldBeOn)
{
    setParameterValue (params::P_WARP_ON, shouldBeOn ? 1.0f : 0.0f);
    warpButton.setToggleState (shouldBeOn, juce::dontSendNotification);
    if (canvas != nullptr)
        canvas->repaint();
}

void VolanteAudioProcessorEditor::setHeadStatesForTest (int playbackChoice, int feedbackChoice)
{
    for (auto* id : { params::H_PB_1, params::H_PB_2, params::H_PB_3, params::H_PB_4 })
        setParameterValue (id, (float) playbackChoice);
    for (auto* id : { params::H_FB_1, params::H_FB_2, params::H_FB_3, params::H_FB_4 })
        setParameterValue (id, (float) feedbackChoice);
    if (canvas != nullptr)
        canvas->repaint();
}

void VolanteAudioProcessorEditor::setStatus (const juce::String& text)
{
    statusLabel.setText (text, juce::dontSendNotification);
}

void VolanteAudioProcessorEditor::setWindowScale (double scale)
{
    const double s = juce::jlimit (0.85, 1.50, scale);
    setSize (juce::roundToInt (designWidth * s), juce::roundToInt (designHeight * s));
}

void VolanteAudioProcessorEditor::showSettingsMenu()
{
    auto& apvts = processor.getApvts();
    const auto value = [&apvts] (const char* id)
    {
        if (auto* p = apvts.getRawParameterValue (id))
            return p->load();
        return 0.0f;
    };

    const int oversample = juce::roundToInt (value (params::SYS_OVERSAMPLE));
    const double scale = (double) getWidth() / (double) designWidth;
    const double scales[] = { 0.85, 1.00, 1.15, 1.30, 1.50 };
    int nearestScale = 1;
    double best = 99.0;
    for (int i = 0; i < 5; ++i)
    {
        const double d = std::abs (scales[i] - scale);
        if (d < best) { best = d; nearestScale = i; }
    }

    juce::PopupMenu menu;
    juce::PopupMenu os;
    os.addItem (1, "1x (Off)", true, oversample == 0);
    os.addItem (2, "2x", true, oversample == 1);
    os.addItem (3, "4x (Default)", true, oversample == 2);
    os.addItem (4, "8x (Ultra)", true, oversample == 3);
    menu.addSubMenu ("Oversampling", os);

    juce::PopupMenu ws;
    ws.addItem (11, "85%", true, nearestScale == 0);
    ws.addItem (12, "100% (Default)", true, nearestScale == 1);
    ws.addItem (13, "115%", true, nearestScale == 2);
    ws.addItem (14, "130%", true, nearestScale == 3);
    ws.addItem (15, "150%", true, nearestScale == 4);
    menu.addSubMenu ("Window Scale", ws);

    menu.addSeparator();
    menu.addItem (20, "Kill Dry", true, value (params::SYS_KILL_DRY) > 0.5f);
    menu.addItem (21, "Edit Layout (F12)", true, debugMode);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&settingsButton),
                        [this] (int result)
    {
        if (result >= 1 && result <= 4)
        {
            setParameterValue (params::SYS_OVERSAMPLE, (float) (result - 1));
            setStatus ("Oversampling: " + juce::String (result == 1 ? "1x" : result == 2 ? "2x"
                                                        : result == 3 ? "4x" : "8x"));
        }
        else if (result >= 11 && result <= 15)
        {
            static const double scales[] = { 0.85, 1.00, 1.15, 1.30, 1.50 };
            setWindowScale (scales[result - 11]);
        }
        else if (result == 20)
        {
            setParameterValue (params::SYS_KILL_DRY,
                               processor.getParameterValue (params::SYS_KILL_DRY) > 0.5f ? 0.0f : 1.0f);
        }
        else if (result == 21)
        {
            setLayoutDebugMode (! debugMode);
        }
    });
}

void VolanteAudioProcessorEditor::toggleHelpMode()
{
    helpMode = helpButton.getToggleState();

    auto tip = [this] (juce::Component& component, const juce::String& text)
    {
        if (auto* client = dynamic_cast<juce::SettableTooltipClient*> (&component))
            client->setTooltip (helpMode ? text : juce::String());
    };

    tip (undoButton, "UNDO - Step Backward\nReverts the last parameter gesture.");
    tip (redoButton, "REDO - Step Forward\nRe-applies the last undone gesture.");
    tip (presetPrevButton, "PREVIOUS PRESET\nSteps backward through the factory and user preset list.");
    tip (presetNextButton, "NEXT PRESET\nSteps forward through the factory and user preset list.");
    tip (presetBox, "PRESET\nSelect a factory voice or a user preset XML.");
    tip (saveButton, "SAVE - Floppy\nClick: overwrite the current user preset (or Save As for a factory voice). Shift-click: Save As...");
    tip (aButton, "A SLOT\nInstant recall of the first A/B comparison state.");
    tip (bButton, "B SLOT\nInstant recall of the second A/B comparison state.");
    tip (copyButton, slotA ? "Copy A to B\nCopies the active A slot into B."
                           : "Copy B to A\nCopies the active B slot into A.");
    tip (warpButton, "WARP - Time Warp / Whammy\nEnables the slow pitch-dive time modulator.");
    tip (advancedButton, "ADVANCED\nOpens quick access to Time Warp and saturation controls.");
    tip (helpButton, "HELP MODE\nHover any control to see a short English description.");
    tip (tapeButton, "TAPE VISUALISER\nShows the four head positions, their live levels, Wow/Flutter and the splice marker.");
    tip (settingsButton, "SETTINGS\nOversampling, window scale, Kill Dry and F12 layout editor.");
    tip (*mixKnob, "MIX - Dry/Wet Balance\n0% is pure dry, 100% is pure wet.");

    if (canvas != nullptr)
        canvas->setHelpMode (helpMode);
    if (advancedPanel != nullptr)
        advancedPanel->setHelpMode (helpMode);

    setStatus (helpMode ? "Help Mode ON - hover a control" : "Help Mode OFF");
    repaint();
}

void VolanteAudioProcessorEditor::updateUndoRedoButtons()
{
    undoButton.setEnabled (processor.getUndoManager().canUndo());
    redoButton.setEnabled (processor.getUndoManager().canRedo());
}

void VolanteAudioProcessorEditor::updateABButtons()
{
    aButton.setToggleState (slotA, juce::dontSendNotification);
    bButton.setToggleState (! slotA, juce::dontSendNotification);
    aButton.setColour (juce::TextButton::buttonColourId,
                       slotA ? juce::Colour (0xffa9e36b) : juce::Colour (0xff242a31));
    bButton.setColour (juce::TextButton::buttonColourId,
                       slotA ? juce::Colour (0xff242a31) : juce::Colour (0xffa9e36b));
    aButton.setColour (juce::TextButton::textColourOffId,
                       slotA ? juce::Colour (0xff141619) : juce::Colour (0xffd8d2c2));
    bButton.setColour (juce::TextButton::textColourOffId,
                       slotA ? juce::Colour (0xffd8d2c2) : juce::Colour (0xff141619));
    copyButton.setGlyph (slotA ? GlyphButton::Glyph::CopyRight : GlyphButton::Glyph::CopyLeft);
    if (helpMode)
        copyButton.setTooltip (slotA ? "Copy A to B" : "Copy B to A");
}

void VolanteAudioProcessorEditor::updateSyncUi()
{
    const bool sync = processor.getParameterValue (params::SYS_TEMPO_SYNC) > 0.5f;
    warpButton.setToggleState (processor.getParameterValue (params::P_WARP_ON) > 0.5f,
                               juce::dontSendNotification);
    if (canvas != nullptr)
        canvas->setTempoSync (sync);
}

void VolanteAudioProcessorEditor::setParameterValue (const char* id, float value)
{
    if (auto* parameter = processor.getApvts().getParameter (id))
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            ranged->setValueNotifyingHost (ranged->convertTo0to1 (value));
}

void VolanteAudioProcessorEditor::resetToDefaults()
{
    for (auto* parameter : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());
}

void VolanteAudioProcessorEditor::loadBuiltInPreset (int index)
{
    if (index < 0 || index >= (int) builtIns.size())
        return;

    processor.getUndoManager().beginNewTransaction ("Load preset: " + builtIns[(size_t) index].name);
    resetToDefaults();
    for (const auto& value : builtIns[(size_t) index].values)
        setParameterValue (value.first.toRawUTF8(), value.second);

    currentPresetIndex = index;
    currentPresetFile = juce::File();
    presetBox.setSelectedId (index + 1, juce::dontSendNotification);
    setStatus ("Preset: " + builtIns[(size_t) index].name);
}

void VolanteAudioProcessorEditor::loadPresetFile (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (processor.getApvts().state.getType()))
    {
        setStatus ("Cannot load preset: " + file.getFileName());
        return;
    }

    processor.getUndoManager().beginNewTransaction ("Load preset: " + file.getFileNameWithoutExtension());
    processor.getApvts().replaceState (juce::ValueTree::fromXml (*xml));
    currentPresetFile = file;
    currentPresetIndex = -1;
    setStatus ("Preset: " + file.getFileNameWithoutExtension());
}

void VolanteAudioProcessorEditor::savePreset (bool saveAs)
{
    if (! saveAs && currentPresetFile.existsAsFile())
    {
        savePresetFile (currentPresetFile);
        return;
    }

    auto folder = getPresetFolder();
    folder.createDirectory();
    auto suggested = folder.getChildFile ((presetBox.getText().isEmpty() ? "My Preset" : presetBox.getText()) + ".xml");
    juce::FileChooser chooser ("Save Volante preset", suggested, "*.xml");
    if (chooser.browseForFileToSave (true))
        savePresetFile (chooser.getResult().withFileExtension ("xml"));
}

void VolanteAudioProcessorEditor::savePresetFile (const juce::File& file)
{
    file.getParentDirectory().createDirectory();
    auto xml = processor.getApvts().copyState().createXml();
    if (xml == nullptr || ! file.replaceWithText (xml->toString()))
    {
        setStatus ("Preset save failed: " + file.getFileName());
        return;
    }

    currentPresetFile = file;
    rebuildPresetList();
    for (int i = 0; i < (int) userPresetFiles.size(); ++i)
        if (userPresetFiles[(size_t) i] == file)
            presetBox.setSelectedId (100 + i, juce::dontSendNotification);
    setStatus ("Saved preset: " + file.getFileNameWithoutExtension());
}

void VolanteAudioProcessorEditor::rebuildPresetList()
{
    const int oldId = presetBox.getSelectedId();
    presetBox.clear (juce::dontSendNotification);

    for (int i = 0; i < (int) builtIns.size(); ++i)
        presetBox.addItem (builtIns[(size_t) i].name, i + 1);

    userPresetFiles.clear();
    auto folder = getPresetFolder();
    if (folder.isDirectory())
    {
        for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*.xml"))
            userPresetFiles.push_back (entry.getFile());
    }
    std::sort (userPresetFiles.begin(), userPresetFiles.end(),
               [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });

    for (int i = 0; i < (int) userPresetFiles.size(); ++i)
        presetBox.addItem (userPresetFiles[(size_t) i].getFileNameWithoutExtension(), 100 + i);

    if (oldId > 0)
        presetBox.setSelectedId (oldId, juce::dontSendNotification);
    else
        presetBox.setSelectedId (1, juce::dontSendNotification);
}

juce::File VolanteAudioProcessorEditor::getPresetFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("VolanteClone").getChildFile ("Presets");
}

void VolanteAudioProcessorEditor::switchAB (bool toA)
{
    if (slotA == toA)
        return;

    auto& apvts = processor.getApvts();
    if (slotA) stateA = apvts.copyState(); else stateB = apvts.copyState();
    slotA = toA;
    apvts.replaceState (slotA ? stateA : stateB);
    updateABButtons();
    setStatus (slotA ? "A/B: A" : "A/B: B");
}

void VolanteAudioProcessorEditor::copyAB()
{
    auto state = processor.getApvts().copyState();
    if (slotA) stateB = state; else stateA = state;
    setStatus (slotA ? "Copied A -> B" : "Copied B -> A");
}

void VolanteAudioProcessorEditor::handleTapTempo()
{
    handleTapTempoAt (juce::Time::getMillisecondCounterHiRes());
}

void VolanteAudioProcessorEditor::handleTapTempoAt (double now)
{
    tapFlashUntilMs = now + 120.0;

    if (lastTapMs <= 0.0 || now - lastTapMs > 2500.0)
    {
        lastTapMs = now;
        tapIntervalCount = 0;
        setStatus ("Tap: first click");
        return;
    }

    const double interval = now - lastTapMs;
    lastTapMs = now;

    if (interval < 100.0 || interval > 2000.0)
    {
        setStatus ("Tap: interval outside 100..2000 ms");
        return;
    }

    if (tapIntervalCount < (int) tapIntervals.size())
        tapIntervals[(size_t) tapIntervalCount++] = interval;
    else
    {
        tapIntervals[0] = tapIntervals[1];
        tapIntervals[1] = tapIntervals[2];
        tapIntervals[2] = interval;
    }

    double sum = 0.0;
    for (int i = 0; i < tapIntervalCount; ++i)
        sum += tapIntervals[(size_t) i];
    const double averageMs = sum / (double) juce::jmax (1, tapIntervalCount);

    const bool sync = processor.getParameterValue (params::SYS_TEMPO_SYNC) > 0.5f;
    if (sync)
    {
        double bpm = 120.0;
        if (auto* ph = processor.getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto hostBpm = pos->getBpm())
                    bpm = juce::jlimit (20.0, 400.0, *hostBpm);

        int best = 5;
        double bestDiff = 1.0e9;
        for (int i = 0; i < tempo::numDivisions; ++i)
        {
            const double ms = tempo::millisecondsForDivision (i, bpm);
            const double diff = std::abs (ms - averageMs);
            if (diff < bestDiff) { bestDiff = diff; best = i; }
        }
        setParameterValue (params::P_SYNC_DIV, (float) best);
        setStatus ("Tap: " + juce::String (tempo::nameForDivision (best))
                   + " @ " + juce::String (bpm, 1) + " BPM");
    }
    else
    {
        setParameterValue (params::P_TIME, (float) juce::jlimit (50.0, 2000.0, averageMs));
        const double bpm = 60000.0 / juce::jmax (1.0, averageMs);
        setStatus ("Tap: " + juce::String (bpm, 1) + " BPM / "
                   + juce::String (averageMs, 1) + " ms");
    }
}

void VolanteAudioProcessorEditor::updateTapLed()
{
    if (canvas == nullptr)
        return;

    canvas->updateTapLeds();
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const bool tapFlash = now < tapFlashUntilMs;

    double timeMs = juce::jmax (80.0, (double) processor.getParameterValue (params::P_TIME));
    if (processor.getParameterValue (params::SYS_TEMPO_SYNC) > 0.5f)
    {
        double bpm = 120.0;
        if (auto* ph = processor.getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto hostBpm = pos->getBpm())
                    bpm = juce::jlimit (20.0, 400.0, *hostBpm);
        timeMs = tempo::millisecondsForDivision (
            juce::roundToInt (processor.getParameterValue (params::P_SYNC_DIV)), bpm);
    }

    const double phase = std::fmod (now, juce::jmax (80.0, timeMs));
    const bool tempoBlink = phase < juce::jmin (90.0, timeMs * 0.12);
    canvas->setTapLed (tapFlash || tempoBlink);
}

void VolanteAudioProcessorEditor::timerCallback()
{
    updateTapLed();
    updateSyncUi();
    updateUndoRedoButtons();

    if (levelMeter != nullptr)
        levelMeter->setLevels (processor.getInputMeterDb(), processor.getOutputMeterDb());
}

} // namespace volante
