#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

/** Three-position TYPE/SPEED switch drawn on top of the pedal photo. */
class ToggleComponent final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    ToggleComponent (juce::AudioProcessorValueTreeState& apvts,
                     const juce::String& parameterID,
                     const juce::String& displayName,
                     const juce::StringArray& choices);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    void setDisplayName (juce::String n) { name = std::move (n); }
    juce::String getDisplayName() const { return name; }
    juce::String getControlId() const { return controlId; }

private:
    juce::String name;
    juce::String controlId;
    juce::StringArray labels;
    bool pressed = false;
    juce::Slider valueSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace volante
