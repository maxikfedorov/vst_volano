#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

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
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void parentHierarchyChanged() override;

    double snapValue (double attemptedValue, DragMode dragMode) override;

    void setDisplayName (juce::String n) { displayName = std::move (n); }
    void setValueFormatter (std::function<juce::String (double)> formatter)
    {
        textFromValueFunction = std::move (formatter);
    }
    void rebindTo (const juce::String& parameterID, bool snapIntegers);
    void setSnapToIntegers (bool shouldSnap, double tolerance = 0.05)
    {
        snapEnabled = shouldSnap;
        snapTolerance = tolerance;
    }
    void setStepSize (double step) { stepSize = step; }
    void setMinimalStyle (bool shouldBeMinimal) { minimalStyle = shouldBeMinimal; repaint(); }
    void setContactShadowVisible (bool shouldBeVisible)
    {
        contactShadowVisible = shouldBeVisible;
        repaint();
    }
    void setShiftDragCallback (std::function<void()> callback)
    {
        onShiftDrag = std::move (callback);
    }

    juce::String getDisplayName() const { return displayName; }
    juce::String getControlId() const { return controlId; }

private:
    juce::AudioProcessorValueTreeState& state;
    juce::String displayName;
    juce::String controlId;
    bool snapEnabled = false;
    double snapTolerance = 0.05;
    double stepSize = 0.0;
    std::function<void()> onShiftDrag;
    bool hovered = false;
    bool minimalStyle = false;
    bool contactShadowVisible = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobComponent)
};

} // namespace volante
