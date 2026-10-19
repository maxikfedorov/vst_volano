#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

class KnobComponent final : public juce::Slider
{
public:
    KnobComponent (juce::AudioProcessorValueTreeState& apvts,
                   const juce::String& parameterID,
                   const juce::String& displayName,
                   const juce::String& suffix = {});

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void parentHierarchyChanged() override;

    double snapValue (double attemptedValue, DragMode dragMode) override;

    void setDisplayName (juce::String n) { displayName = std::move (n); }
    void setSnapToIntegers (bool shouldSnap, double tolerance = 0.05)
    {
        snapEnabled = shouldSnap;
        snapTolerance = tolerance;
    }

    juce::String getDisplayName() const { return displayName; }
    juce::String getControlId() const { return controlId; }

private:
    juce::String displayName;
    juce::String controlId;
    bool snapEnabled = false;
    double snapTolerance = 0.05;
    bool hovered = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobComponent)
};

} // namespace volante
