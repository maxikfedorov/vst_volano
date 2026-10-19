#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include "ui/PedalLookAndFeel.h"
#include "ui/LayoutManager.h"
#include "ui/PedalCanvas.h"

namespace volante
{

class VolanteAudioProcessor;

class VolanteAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit VolanteAudioProcessorEditor (VolanteAudioProcessor&);
    ~VolanteAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    bool keyPressed (const juce::KeyPress&) override;

    void setLayoutDebugMode (bool shouldBeDebug);
    bool isLayoutDebugMode() const noexcept { return debugMode; }

    void saveLayoutToDisk();
    void saveLayoutToFile (const juce::File& file);
    void copyLayoutToClipboard();

    /** Used by volante_ui_snapshot to render the whole editor offscreen. */
    void writeSnapshotToFile (const juce::File& file);

    void setStatus (const juce::String& text);

    /** Test hook: feed a synthetic tap timestamp (milliseconds). */
    void handleTapTempoAt (double nowMs);

private:
    void timerCallback() override;
    void updateTapLed();
    void handleTapTempo();

    VolanteAudioProcessor& processor;
    PedalLookAndFeel lookAndFeel;
    LayoutManager layoutManager;

    juce::Label titleLabel;
    juce::Label oversampleLabel;
    juce::Label statusLabel;
    juce::ComboBox oversampleBox;
    juce::TextButton layoutButton { "F12: Edit Layout" };
    juce::TextButton saveButton { "Save Layout" };

    std::unique_ptr<PedalCanvas> canvas;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversampleAttachment;

    bool debugMode = false;
    double tapFlashUntilMs = 0.0;
    double lastTapMs = 0.0;
    std::array<double, 3> tapIntervals {};
    int tapIntervalCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VolanteAudioProcessorEditor)
};

} // namespace volante
