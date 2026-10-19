#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace volante
{

class FootswitchComponent final : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    // Latching / parameter-bound footswitch (FS_ON, FS_FAV).
    FootswitchComponent (juce::AudioProcessorValueTreeState& apvts,
                         const juce::String& parameterID,
                         const juce::String& displayName);

    // Momentary action footswitch (FS_TAP).
    FootswitchComponent (juce::String displayName, std::function<void()> action);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    juce::String getDisplayName() const { return name; }
    juce::String getControlId() const { return controlId; }
    bool isOn() const;

private:
    juce::String name;
    juce::String controlId;
    bool momentary = false;
    bool pressed = false;
    bool hovered = false;
    std::function<void()> clickAction;
    juce::Slider valueSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace volante
