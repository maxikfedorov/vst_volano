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
    brandLabel.setInterceptsMouseClicks (false, false);
    mainContent.addAndMakeVisible (brandLabel);

    brandSubLabel.setText ("V O L A N O", juce::dontSendNotification);
    brandSubLabel.setColour (juce::Label::textColourId, juce::Colour (0xff89bce6));
    brandSubLabel.setJustificationType (juce::Justification::centredLeft);
    brandSubLabel.setInterceptsMouseClicks (false, false);
    mainContent.addAndMakeVisible (brandSubLabel);

    mainContent.addAndMakeVisible (brandLogoButton);
    brandLogoButton.onClick = [this]
    {
        if (aboutOverlay != nullptr)
            aboutOverlay->open();
    };

    statusLabel.setJustificationType (juce::Justification::centredRight);
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff7f878d));
    mainContent.addChildComponent (statusLabel);
    statusLabel.setVisible (false);

    auto setupButton = [this] (juce::TextButton& button)
    {
        button.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        button.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff242a31));
        button.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff89bce6));
        button.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffd8d2c2));
        button.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141619));
        mainContent.addAndMakeVisible (button);
    };

    for (auto* b : { &undoButton, &redoButton, &copyButton, &settingsButton, &saveButton })
        mainContent.addAndMakeVisible (*b);

    for (auto* b : { &presetPrevButton, &presetNextButton,
                     &aButton, &bButton, &warpButton })
        setupButton (*b);

    warpButton.setClickingTogglesState (true);
    warpButton.setVisible (false); // Time Warp now lives on the pedal, left of TIME.

    mainContent.addAndMakeVisible (advancedIcon);
    advancedIcon.setClickingTogglesState (false);

    presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff181c21));
    presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff4b535a));
    presetBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xffe8e3d6));
    presetBox.setJustificationType (juce::Justification::centred);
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
    advancedIcon.onClick = [this]
    {
        advancedOpen = ! advancedOpen;
        advancedIcon.setToggleState (advancedOpen, juce::dontSendNotification);
        advancedIcon.setAdvanced (advancedOpen, true);
        if (advancedDrawer != nullptr)
            advancedDrawer->setOpen (advancedOpen, true);
        updateAdvancedSpotlight();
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

    outputKnob = std::make_unique<KnobComponent> (processor.getApvts(), params::P_OUTPUT, "Output", " dB");
    outputKnob->setStepSize (0.1);
    outputKnob->setMinimalStyle (true);
    outputKnob->setValueFormatter ([] (double v) { return juce::String (v, 1); });
    outputKnob->setPopupDisplayEnabled (true, true, this);
    mainContent.addAndMakeVisible (*outputKnob);

    outputLabel.setText ("OUT", juce::dontSendNotification);
    outputLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    outputLabel.setJustificationType (juce::Justification::centred);
    mainContent.addAndMakeVisible (outputLabel);

    levelMeter = std::make_unique<LevelMeterComponent>();
    mainContent.addAndMakeVisible (*levelMeter);

    canvas = std::make_unique<PedalCanvas> (processor, layoutManager);
    mainContent.addAndMakeVisible (*canvas);
    canvas->setOnTap ([this] { handleTapTempo(); });
    canvas->setOnStatus ([this] (const juce::String& text) { setStatus (text); });

    advancedDrawer = std::make_unique<AdvancedDrawerComponent> (processor.getApvts());
    mainContent.addAndMakeVisible (*advancedDrawer);
    advancedDrawer->setClosedTop (358);
    advancedDrawer->setOpenImmediate (false, 0);
    advancedDrawer->onStateChanged = [this] (int, float)
    {
        updateAdvancedSpotlight();
    };
    advancedDrawer->setVisible (false);

    aboutOverlay = std::make_unique<AboutOverlayComponent>();
    mainContent.addAndMakeVisible (*aboutOverlay);
    aboutOverlay->setBounds (0, 0, designWidth, designHeight);
    aboutOverlay->onClose = [this] { setStatus ("About closed"); };
    aboutOverlay->setVisible (false);

    tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 520);
    tooltipWindow->setLookAndFeel (&lookAndFeel);
    tooltipWindow->setOpaque (false);

    // Default startup preset list: Init + six v1.0 factory voices.
    builtIns =
    {
        { "Init", {} },
        { "Warm Tape", {
            { params::P_TYPE, 2 }, { params::P_REC_LVL, 5.5f }, { params::P_WEAR, 5.0f },
            { params::P_MECH, 4.0f }, { params::P_SPRING, 3.5f }, { params::P_SPACING, 2.0f },
            { params::P_TIME, 500.0f }, { params::P_REPEATS, 55.0f }, { params::P_ECHO_LVL, 0.0f },
            { params::P_MIX, 50.0f }, { params::P_LOW_CUT, 3.0f }, { params::H_FB_4, 1.0f },
            { params::ADV_SAT_TOPOLOGY, 0 }, { params::ADV_SAT_ASYM, 0.32f },
            { params::ADV_PRE_TIGHT, 80.0f }, { params::ADV_POST_BUMP, 3.5f },
            { params::ADV_FIZZ_TAME, 9000.0f }, { params::ADV_WOW_DEPTH, 2.4f },
            { params::ADV_WOW_RATE, 0.55f }, { params::ADV_FLUTTER_DEPTH, 1.4f },
            { params::ADV_CRINKLE, 0.8f }, { params::ADV_AZIMUTH, 1.5f },
            { params::P_OUTPUT, 0.0f } } },
        { "Moog Fat Drum", {
            { params::P_TYPE, 1 }, { params::P_REC_LVL, 7.5f }, { params::P_WEAR, 6.0f },
            { params::P_MECH, 3.0f }, { params::P_SPRING, 1.5f }, { params::P_SPACING, 0.0f },
            { params::P_TIME, 350.0f }, { params::P_REPEATS, 60.0f }, { params::P_ECHO_LVL, 0.0f },
            { params::P_MIX, 50.0f }, { params::P_LOW_CUT, 4.0f }, { params::H_FB_4, 1.0f },
            { params::ADV_SAT_TOPOLOGY, 1 }, { params::ADV_SAT_ASYM, 0.65f },
            { params::ADV_PRE_TIGHT, 70.0f }, { params::ADV_POST_BUMP, 5.5f },
            { params::ADV_FIZZ_TAME, 8000.0f }, { params::ADV_CRINKLE, 0.2f },
            { params::P_OUTPUT, -0.5f } } },
        { "Thall Tight Studio", {
            { params::P_TYPE, 0 }, { params::P_REC_LVL, 6.0f }, { params::P_WEAR, 2.5f },
            { params::P_MECH, 2.0f }, { params::P_SPRING, 2.0f }, { params::P_SPACING, 1.0f },
            { params::P_TIME, 420.0f }, { params::P_REPEATS, 48.0f }, { params::P_ECHO_LVL, 0.0f },
            { params::P_MIX, 45.0f }, { params::P_LOW_CUT, 5.5f },
            { params::ADV_SAT_TOPOLOGY, 2 }, { params::ADV_SAT_ASYM, 0.15f },
            { params::ADV_PRE_TIGHT, 150.0f }, { params::ADV_POST_BUMP, 2.0f },
            { params::ADV_FIZZ_TAME, 13000.0f }, { params::P_OUTPUT, 0.0f } } },
        { "Golden Cloud", {
            { params::P_TYPE, 2 }, { params::P_REC_LVL, 4.5f }, { params::P_WEAR, 4.5f },
            { params::P_MECH, 5.0f }, { params::P_SPRING, 6.0f }, { params::P_SPACING, 2.0f },
            { params::P_TIME, 600.0f }, { params::P_REPEATS, 70.0f }, { params::P_ECHO_LVL, -2.0f },
            { params::P_MIX, 60.0f }, { params::H_FB_3, 1.0f }, { params::H_FB_4, 1.0f },
            { params::ADV_SPACE_MODE, 0 }, { params::ADV_SMEAR, 3.0f },
            { params::ADV_DUCKING, 2.0f }, { params::ADV_AZIMUTH, 2.0f },
            { params::P_OUTPUT, 0.0f } } },
        { "Dark Sub-Shimmer", {
            { params::P_TYPE, 2 }, { params::P_REC_LVL, 4.0f }, { params::P_WEAR, 5.0f },
            { params::P_MECH, 5.5f }, { params::P_SPRING, 7.5f }, { params::P_SPACING, 3.0f },
            { params::P_SPEED, 0.0f }, { params::P_TIME, 700.0f }, { params::P_REPEATS, 72.0f },
            { params::P_ECHO_LVL, -3.0f }, { params::P_MIX, 65.0f },
            { params::H_FB_3, 1.0f }, { params::H_FB_4, 1.0f },
            { params::ADV_SPACE_MODE, 2 }, { params::ADV_DUCKING, 3.0f },
            { params::ADV_AZIMUTH, 3.5f }, { params::ADV_CRINKLE, 1.0f },
            { params::P_OUTPUT, -1.0f } } },
        { "Whammy Time Warp", {
            { params::P_TYPE, 1 }, { params::P_REC_LVL, 5.0f }, { params::P_WEAR, 3.5f },
            { params::P_MECH, 4.5f }, { params::P_SPRING, 3.0f }, { params::P_SPACING, 2.0f },
            { params::P_TIME, 450.0f }, { params::P_REPEATS, 52.0f }, { params::P_ECHO_LVL, 0.0f },
            { params::P_MIX, 50.0f }, { params::P_WARP_ON, 1.0f },
            { params::P_WARP_AMOUNT, 7.0f }, { params::P_WARP_SPEED, 0.22f },
            { params::ADV_SPACE_MODE, 1 }, { params::ADV_SMEAR, 5.0f },
            { params::P_OUTPUT, -0.5f } } }
    };

    rebuildPresetList();
    presetBox.setSelectedId (1, juce::dontSendNotification);
    snapshotPresetReference();
    refreshPresetLabel();

    stateA = processor.getApvts().copyState();
    stateB = stateA;
    updateABButtons();
    updateUndoRedoButtons();
    updateSyncUi();

    // Tooltips are only populated while Help Mode is active.
    setHelpMode (false);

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
    // the selected warm parchment surround (#E3DAC9).
    g.fillAll (juce::Colour (0xffe3dac9));

    drawTopBar (g);

    g.saveState();
    g.addTransform (mainContent.getTransform());
    g.restoreState();
}

void VolanteAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    if (presetDirty)
    {
        // Overlay instead of a non-editable ComboBox text change: the asterisk
        // is always visible on top of the preset field, at every window scale.
        const double scale = juce::jmin ((double) getWidth() / (double) designWidth,
                                         (double) getHeight() / (double) designHeight);
        const float offsetX = (float) ((getWidth() - designWidth * scale) * 0.5);
        const float offsetY = (float) ((getHeight() - designHeight * scale) * 0.5);
        g.setColour (juce::Colour (0xfff1e8cc));
        g.setFont (juce::Font (juce::jmax (9.0f, 15.0f * (float) scale), juce::Font::bold));
        g.drawText ("*",
                    juce::Rectangle<float> (offsetX + 479.0f * (float) scale,
                                            offsetY + 10.0f * (float) scale,
                                            16.0f * (float) scale,
                                            28.0f * (float) scale),
                    juce::Justification::centredRight, false);
    }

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
    g.setColour (juce::Colour (0xff89bce6).withAlpha (0.75f));
    // The underscore is measured from the actual rendered VOLANO word, so a
    // font/metrics change can never leave it too short or too long.
    const auto brandText = brandSubLabel.getText();
    const auto brandWidth = brandSubLabel.getFont().getStringWidthFloat (brandText);
    g.fillRect (offsetX + (float) (brandSubLabel.getX() + 5) * (float) scale,
                topH - 3.0f * (float) scale,
                brandWidth * (float) scale, 2.0f * (float) scale);
}

void VolanteAudioProcessorEditor::drawSnapshotDemo (juce::Graphics& g)
{
    const float s = (float) getWidth() / (float) designWidth;
    const int topH = juce::roundToInt (designTopBar * s);

    // Help card: same 8 px corners, large 14.5/13/12 px typography as the
    // live TooltipWindow.
    juce::Rectangle<float> card (150.0f * s, (float) topH + 72.0f * s,
                                 490.0f * s, 178.0f * s);
    g.setColour (juce::Colour (0xf0181c21));
    g.fillRoundedRectangle (card, 8.0f * s);
    g.setColour (juce::Colour (0xff89bce6).withAlpha (0.62f));
    g.drawRoundedRectangle (card, 8.0f * s, 1.2f * s);

    auto inner = card.reduced (14.0f * s, 10.0f * s);
    auto titleRect = inner.removeFromTop (24.0f * s);
    auto modifierRect = inner.removeFromBottom (22.0f * s);

    g.setColour (juce::Colour (0xff89bce6));
    g.setFont (juce::Font (juce::jmax (11.0f, 14.5f * s), juce::Font::bold));
    g.drawText ("REC LEVEL  -  Magnetic Drive", titleRect,
                juce::Justification::topLeft, false);
    g.setColour (juce::Colour (0xffe8e3d6));
    g.setFont (juce::Font (juce::jmax (10.0f, 13.0f * s)));
    g.drawFittedText ("0 is clean headroom. Turning up pushes the tape into soft "
                      "compression, adds even harmonics around 200-800 Hz and makes "
                      "the low-mid body denser. The feedback loop stays bounded by "
                      "the internal EnergyGuard and never explodes.",
                      inner.toNearestInt(), juce::Justification::topLeft, 6);
    g.setColour (juce::Colour (0xffa4b5c4));
    g.setFont (juce::Font (juce::jmax (9.0f, 12.0f * s), juce::Font::bold));
    g.drawText ("Shift+Click: reset  |  Alt+Drag: fine tune  |  Double-click: default",
                modifierRect, juce::Justification::centredLeft, false);

    // Settings menu preview.
    const float menuW = 246.0f * s;
    const float menuH = 198.0f * s;
    juce::Rectangle<float> menu ((float) getWidth() - menuW - 18.0f * s,
                                 (float) topH + 8.0f * s, menuW, menuH);
    g.setColour (juce::Colour (0xee1b2026));
    g.fillRoundedRectangle (menu, 6.0f * s);
    g.setColour (juce::Colour (0xff4b535a));
    g.drawRoundedRectangle (menu, 6.0f * s, 1.0f * s);

    auto row = menu.reduced (10.0f * s, 7.0f * s);
    const float rowH = 22.0f * s;
    g.setFont (juce::Font (juce::jmax (8.0f, 10.0f * s)));
    g.setColour (juce::Colour (0xff93a6b4));
    g.drawText ("SETTINGS", row.removeFromTop (18.0f * s), juce::Justification::centredLeft, false);
    for (auto text : { "Oversampling      >", "Window Scale      >", "Kill Dry",
                       "Help Mode (Tooltips)" })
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
    brandLogoButton.setBounds (8, 2, 102, 42);
    brandLogoButton.toFront (false);
    brandLabel.toFront (false);
    brandSubLabel.toFront (false);

    undoButton.setBounds (124, 10, 28, 28);
    redoButton.setBounds (156, 10, 28, 28);

    aButton.setBounds (246, 10, 22, 28);
    copyButton.setBounds (272, 10, 26, 28);
    bButton.setBounds (302, 10, 22, 28);

    // 4 px of visual air between each arrow and the preset name field.
    presetPrevButton.setBounds (339, 10, 20, 28);
    presetBox.setBounds (363, 10, 150, 28);
    presetNextButton.setBounds (517, 10, 20, 28);
    saveButton.setBounds (541, 10, 28, 28);
    advancedIcon.setBounds (583, 8, 40, 32);

    if (mixKnob != nullptr)
        mixKnob->setBounds (662, 10, 20, 20);
    mixLabel.setBounds (656, 30, 32, 11);
    mixLabel.setFont (juce::Font (8.2f, juce::Font::bold));

    if (outputKnob != nullptr)
        outputKnob->setBounds (696, 10, 20, 20);
    outputLabel.setBounds (690, 30, 32, 11);
    outputLabel.setFont (juce::Font (8.2f, juce::Font::bold));

    if (levelMeter != nullptr)
        levelMeter->setBounds (730, 8, 70, 32);

    settingsButton.setBounds (812, 10, 30, 28);

    if (canvas != nullptr)
        canvas->setBounds (0, designTopBar, designWidth, designHeight - designTopBar);

    if (advancedDrawer != nullptr)
        advancedDrawer->setClosedTop (358);

    if (aboutOverlay != nullptr)
    {
        aboutOverlay->setBounds (0, 0, designWidth, designHeight);
        aboutOverlay->toFront (false);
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
    if (key == juce::KeyPress::escapeKey && aboutOverlay != nullptr && aboutOverlay->isOpen())
    {
        aboutOverlay->close();
        return true;
    }
    return false;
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
    setHelpMode (showHelpAndMenu);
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

void VolanteAudioProcessorEditor::setTapeVisualizerForTest (bool, bool)
{
    // Iteration 5: the tape visualiser is retired from the release Top-Bar.
    // The class and its sources remain in the tree for the future docked drawer.
}

void VolanteAudioProcessorEditor::setHelpModeForTest (bool enabled)
{
    setHelpMode (enabled);
}

void VolanteAudioProcessorEditor::setShowcaseBackgroundForTest (juce::Colour colour)
{
    if (canvas != nullptr)
        canvas->setShowcaseBackground (colour);
}

void VolanteAudioProcessorEditor::clickLogoForTest()
{
    if (brandLogoButton.onClick)
        brandLogoButton.onClick();
}

void VolanteAudioProcessorEditor::openAboutForTest()
{
    if (aboutOverlay != nullptr)
        aboutOverlay->open();
    setStatus ("About / Credits open");
}

void VolanteAudioProcessorEditor::closeAboutForTest()
{
    if (aboutOverlay != nullptr)
        aboutOverlay->close();
}

bool VolanteAudioProcessorEditor::isAboutOpenForTest() const
{
    return aboutOverlay != nullptr && aboutOverlay->isOpen();
}

juce::Rectangle<float> VolanteAudioProcessorEditor::getAboutCardBoundsForTest() const
{
    return aboutOverlay != nullptr ? aboutOverlay->getCardBounds()
                                   : juce::Rectangle<float>();
}

void VolanteAudioProcessorEditor::setAdvancedForTest (int tab, bool open)
{
    advancedOpen = open;
    advancedIcon.setToggleState (open, juce::dontSendNotification);
    advancedIcon.setAdvanced (open, false);
    if (advancedDrawer != nullptr)
        advancedDrawer->setOpenImmediate (open, tab);
    updateAdvancedSpotlight();
    resized();
}

void VolanteAudioProcessorEditor::setPingPongForTest (int mode)
{
    setParameterValue (params::P_PPONG_MODE, (float) juce::jlimit (0, 2, mode));
    if (canvas != nullptr)
        canvas->repaint();
}

int VolanteAudioProcessorEditor::getPingPongModeForTest() const
{
    return juce::jlimit (0, 2, juce::roundToInt (processor.getParameterValue (params::P_PPONG_MODE)));
}

void VolanteAudioProcessorEditor::setParameterForTest (const char* id, float value)
{
    setParameterValue (id, value);
}

void VolanteAudioProcessorEditor::refreshPresetDirtyForTest()
{
    updatePresetDirty();
}

void VolanteAudioProcessorEditor::markPresetCleanForTest()
{
    snapshotPresetReference();
    presetDirty = false;
    refreshPresetLabel();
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
    menu.addItem (22, "Help Mode (Tooltips)", true, helpMode);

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
        else if (result == 22)
        {
            setHelpMode (! helpMode);
        }
    });
}

void VolanteAudioProcessorEditor::toggleHelpMode()
{
    setHelpMode (! helpMode);
}

void VolanteAudioProcessorEditor::setHelpMode (bool shouldHelp)
{
    helpMode = shouldHelp;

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
    tip (saveButton, "SAVE - Floppy\nClick: overwrite the current user preset (or Save As for a factory voice).\nShift+Click: Save As...");
    tip (aButton, "A SLOT\nInstant recall of the first A/B comparison state.");
    tip (bButton, "B SLOT\nInstant recall of the second A/B comparison state.");
    tip (copyButton, slotA ? "Copy A to B\nCopies the active A slot into B."
                           : "Copy B to A\nCopies the active B slot into A.");
    tip (advancedIcon, "ADVANCED MODE\nOpens the four-tab deep editing drawer. The icon morphs from the pedal to the circuit view.");
    tip (settingsButton, "SETTINGS\nOversampling, Window Scale, Kill Dry and Help Mode.");
    tip (brandLogoButton, "ABOUT / CREDITS\nClick the FEDOROV logo for the VOLANO v1.2 credits card.");
    if (mixKnob != nullptr)
        tip (*mixKnob, "MIX - Dry/Wet Balance\n0% is pure dry pedal, 100% is pure wet echo.\n"
                       "Shift+Click: snap to 50% | Alt+Drag: fine adjust | Double-click: reset.");
    if (outputKnob != nullptr)
        tip (*outputKnob, "OUTPUT - Final Master Trim\n-24 dB to +12 dB after MIX. A -0.1 dBFS safety limiter "
                          "always protects the DAW master bus.\nAlt+Drag: fine adjust | Double-click: reset.");

    if (canvas != nullptr)
        canvas->setHelpMode (helpMode);
    if (advancedDrawer != nullptr)
        advancedDrawer->setHelpMode (helpMode);

    setStatus (helpMode ? "Help Mode ON - hover a control" : "Help Mode OFF");
    repaint();
}

juce::StringArray VolanteAudioProcessorEditor::advancedTargetsForTab (int tab) const
{
    switch (tab)
    {
        case 0: return { params::P_REC_LVL, params::P_TYPE };
        case 1: return { params::P_MECH, params::P_LOW_CUT, params::P_WEAR, params::P_SPEED };
        case 2: return { params::H_PB_1, params::H_PB_2, params::H_PB_3, params::H_PB_4,
                         params::H_FB_1, params::H_FB_2, params::H_FB_3, params::H_FB_4,
                         params::P_SPACING };
        case 3: return { params::P_SPRING, params::P_REPEATS, params::P_TIME, params::P_WARP_ON };
        default: return {};
    }
}

void VolanteAudioProcessorEditor::updateAdvancedSpotlight()
{
    if (canvas == nullptr || advancedDrawer == nullptr)
        return;

    if (! advancedOpen || advancedDrawer->getProgress() <= 0.001f)
    {
        canvas->clearAdvancedHighlight();
        return;
    }

    const auto ids = advancedTargetsForTab (advancedDrawer->getSelectedTab());
    const auto origin = canvas->getLassoOriginForDrawerTop (advancedDrawer->getY());
    canvas->setAdvancedHighlight (ids, advancedDrawer->getProgress(), origin);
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
                       slotA ? juce::Colour (0xff89bce6) : juce::Colour (0xff242a31));
    bButton.setColour (juce::TextButton::buttonColourId,
                       slotA ? juce::Colour (0xff242a31) : juce::Colour (0xff89bce6));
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
    snapshotPresetReference();
    presetDirty = false;
    refreshPresetLabel();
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
    snapshotPresetReference();
    presetDirty = false;
    refreshPresetLabel();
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
    juce::FileChooser chooser ("Save VOLANO preset", suggested, "*.xml");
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
    currentPresetIndex = -1;
    rebuildPresetList();
    for (int i = 0; i < (int) userPresetFiles.size(); ++i)
        if (userPresetFiles[(size_t) i] == file)
            presetBox.setSelectedId (100 + i, juce::dontSendNotification);
    snapshotPresetReference();
    presetDirty = false;
    refreshPresetLabel();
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
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("FEDOROV").getChildFile ("VOLANO").getChildFile ("Presets");
    folder.createDirectory();
    return folder;
}

juce::String VolanteAudioProcessorEditor::presetBaseName() const
{
    if (currentPresetIndex >= 0 && currentPresetIndex < (int) builtIns.size())
        return builtIns[(size_t) currentPresetIndex].name;
    if (currentPresetFile.existsAsFile())
        return currentPresetFile.getFileNameWithoutExtension();
    return presetBox.getText().trimCharactersAtEnd (" *");
}

void VolanteAudioProcessorEditor::snapshotPresetReference()
{
    presetReference.clear();
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            presetReference.push_back (ranged->getValue());
}

void VolanteAudioProcessorEditor::updatePresetDirty()
{
    if (presetReference.empty())
        return;

    bool dirty = false;
    size_t index = 0;
    for (auto* p : processor.getParameters())
    {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            if (index < presetReference.size()
                && std::abs (ranged->getValue() - presetReference[index]) > 1.0e-7f)
            {
                dirty = true;
                break;
            }
            ++index;
        }
    }

    if (dirty != presetDirty)
    {
        presetDirty = dirty;
        refreshPresetLabel();
    }
}

void VolanteAudioProcessorEditor::refreshPresetLabel()
{
    // A non-editable ComboBox ignores setText(), so the asterisk is a dedicated
    // label painted inside the right edge of the preset field.
    repaint();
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
    updatePresetDirty();

    if (levelMeter != nullptr)
        levelMeter->setLevels (processor.getInputMeterDb(), processor.getOutputMeterDb());
}

} // namespace volante
