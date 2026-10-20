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
    bool hitTest (int x, int y) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void setDisplayName (juce::String n) { name = std::move (n); }
    juce::String getDisplayName() const { return name; }
    juce::String getControlId() const { return controlId; }

    /** Component radius = lens radius / fraction. A value of 1/3 gives a
        component square three lens radii wide from the centre, so the 2.2x
        ambient halo is never clipped by a square edge. */
    void setLensRadiusFraction (float fraction)
    {
        lensRadiusFraction = juce::jlimit (0.10f, 1.0f, fraction);
        repaint();
    }

private:
    juce::String name;
    juce::String controlId;
    bool feedback = false;
    bool hovered = false;
    bool pressed = false;
    float lensRadiusFraction = 1.0f;
    juce::Slider valueSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace volante
