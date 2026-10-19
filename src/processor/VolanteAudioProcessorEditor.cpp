#include "processor/VolanteAudioProcessorEditor.h"
#include "processor/VolanteAudioProcessor.h"
#include "processor/ParameterIDs.h"
#include "BinaryData.h"
#include <cmath>

namespace volante
{

VolanteAudioProcessorEditor::VolanteAudioProcessorEditor (VolanteAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);
    setOpaque (true);
    setWantsKeyboardFocus (true);
    setSize (1160, 780);

    juce::String layoutError;
    if (! layoutManager.loadFromJson (LayoutManager::getEmbeddedJson(), layoutError))
        setStatus ("Layout load error: " + layoutError);

    titleLabel.setText ("VOLANTE CLONE", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (18.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe8e3d6));
    addAndMakeVisible (titleLabel);

    oversampleLabel.setText ("OVERSAMPLE", juce::dontSendNotification);
    oversampleLabel.setFont (juce::Font (11.0f, juce::Font::bold));
    oversampleLabel.setColour (juce::Label::textColourId, juce::Colour (0xff8d968a));
    addAndMakeVisible (oversampleLabel);

    oversampleBox.addItemList ({ "1x", "2x", "4x", "8x" }, 1);
    addAndMakeVisible (oversampleBox);
    oversampleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.getApvts(), params::SYS_OVERSAMPLE, oversampleBox);

    layoutButton.onClick = [this] { setLayoutDebugMode (! debugMode); };
    addAndMakeVisible (layoutButton);

    saveButton.onClick = [this] { saveLayoutToDisk(); };
    addAndMakeVisible (saveButton);
    saveButton.setVisible (false);

    statusLabel.setFont (juce::Font (11.0f));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff8d968a));
    statusLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (statusLabel);

    canvas = std::make_unique<PedalCanvas> (processor, layoutManager);
    addAndMakeVisible (*canvas);
    canvas->setOnTap ([this] { handleTapTempo(); });
    canvas->setOnStatus ([this] (const juce::String& text) { setStatus (text); });

    startTimerHz (30);
    setStatus ("Ready - F12 for layout calibration");
    resized();
}

VolanteAudioProcessorEditor::~VolanteAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VolanteAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff141619));

    // Dark top bar.
    g.setColour (juce::Colour (0xff0d0f12));
    g.fillRect (0, 0, getWidth(), 40);
    g.setColour (juce::Colour (0xff2c3238));
    g.drawHorizontalLine (39, 0.0f, (float) getWidth());

    // Warm accent line under the title.
    g.setColour (juce::Colour (0xffa9e36b).withAlpha (0.75f));
    g.fillRect (16, 36, 126, 2);
}

void VolanteAudioProcessorEditor::parentHierarchyChanged()
{
    if (isShowing())
        grabKeyboardFocus();
}

void VolanteAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop (40);

    titleLabel.setBounds (top.removeFromLeft (190).withTrimmedLeft (16).withTrimmedTop (7).withHeight (26));
    top.removeFromLeft (18);

    oversampleLabel.setBounds (top.removeFromLeft (90).withTrimmedTop (14).withHeight (16));
    oversampleBox.setBounds (top.removeFromLeft (92).withTrimmedTop (8).withHeight (24));
    top.removeFromLeft (12);

    statusLabel.setBounds (top.removeFromRight (330).withTrimmedTop (10).withHeight (20));
    top.removeFromRight (5);

    saveButton.setBounds (top.removeFromRight (104).withTrimmedTop (7).withHeight (26));
    top.removeFromRight (6);
    layoutButton.setBounds (top.removeFromRight (132).withTrimmedTop (7).withHeight (26));

    if (canvas != nullptr)
        canvas->setBounds (area);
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

    layoutButton.setButtonText (debugMode ? "Layout Edit: ON" : "F12: Edit Layout");
    saveButton.setVisible (debugMode);

    if (debugMode)
    {
        setStatus ("LAYOUT DEBUG - drag controls, wheel = radius, Ctrl+S = save");
        grabKeyboardFocus();
    }
    else
    {
        setStatus ("Layout mode off");
    }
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

void VolanteAudioProcessorEditor::setStatus (const juce::String& text)
{
    statusLabel.setText (text, juce::dontSendNotification);
}

void VolanteAudioProcessorEditor::handleTapTempo()
{
    handleTapTempoAt (juce::Time::getMillisecondCounterHiRes());
}

void VolanteAudioProcessorEditor::handleTapTempoAt (double now)
{
    tapFlashUntilMs = now + 120.0;

    // A gap longer than 2.5 s starts a new tap series.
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
    {
        tapIntervals[(size_t) tapIntervalCount++] = interval;
    }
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

    if (auto* parameter = processor.getApvts().getParameter (params::P_TIME))
    {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
        {
            const float value = juce::jlimit (50.0f, 2000.0f, (float) averageMs);
            ranged->setValueNotifyingHost (ranged->convertTo0to1 (value));
        }
    }

    const double bpm = 60000.0 / juce::jmax (1.0, averageMs);
    setStatus ("Tap: " + juce::String (bpm, 1) + " BPM / "
               + juce::String (averageMs, 1) + " ms");
}

void VolanteAudioProcessorEditor::timerCallback()
{
    if (canvas == nullptr)
        return;

    canvas->updateTapLeds();

    const auto now = juce::Time::getMillisecondCounterHiRes();
    const bool tapFlash = now < tapFlashUntilMs;

    const double timeMs = juce::jmax (80.0, (double) processor.getParameterValue (params::P_TIME));
    const double phase = std::fmod (now, timeMs);
    const bool tempoBlink = phase < juce::jmin (90.0, timeMs * 0.12);

    canvas->setTapLed (tapFlash || tempoBlink);
}

} // namespace volante
