#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

/** Compact segmented choice strip with an APVTS parameter attachment. */
class SegmentedControl final : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    SegmentedControl (juce::AudioProcessorValueTreeState& apvts,
                      const juce::String& parameterID,
                      const juce::String& displayName,
                      juce::StringArray choices);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    juce::String getControlId() const { return controlId; }

private:
    juce::String displayName;
    juce::String controlId;
    juce::StringArray labels;
    int current = 0;
    bool hovered = false;
    std::unique_ptr<juce::ParameterAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SegmentedControl)
};

} // namespace volante
