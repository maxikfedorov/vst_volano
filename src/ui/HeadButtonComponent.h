#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

class HeadButtonComponent final : public juce::Component,
                              public juce::SettableTooltipClient
{
public:
    HeadButtonComponent (juce::AudioProcessorValueTreeState& apvts,
                         const juce::String& parameterID,
                         const juce::String& displayName,
                         bool isFeedback);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void setDisplayName (juce::String n) { name = std::move (n); }
    juce::String getDisplayName() const { return name; }
    juce::String getControlId() const { return controlId; }

private:
    juce::String name;
    juce::String controlId;
    bool feedback = false;
    bool hovered = false;
    bool pressed = false;
    juce::Slider valueSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace volante
