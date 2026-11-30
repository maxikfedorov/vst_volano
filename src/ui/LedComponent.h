#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

class LedComponent final : public juce::Component
{
public:
    explicit LedComponent (juce::Colour colour = juce::Colour (0xff8fc5ee),
                           juce::String controlId = {});

    juce::String getControlId() const { return controlId; }

    void paint (juce::Graphics&) override;

    void setOn (bool shouldBeOn)
    {
        if (on != shouldBeOn)
        {
            on = shouldBeOn;
            repaint();
        }
    }

    bool isOn() const noexcept { return on; }
    void setLedColour (juce::Colour c) { colour = c; repaint(); }
    void setLensRadiusFraction (float fraction)
    {
        lensRadiusFraction = juce::jlimit (0.10f, 1.0f, fraction);
        repaint();
    }

private:
    juce::Colour colour;
    juce::String controlId;
    bool on = false;
    float lensRadiusFraction = 1.0f;
};

} // namespace volante
