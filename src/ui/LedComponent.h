#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

class LedComponent final : public juce::Component
{
public:
    explicit LedComponent (juce::Colour colour = juce::Colour (0xffb8f06a),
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

private:
    juce::Colour colour;
    juce::String controlId;
    bool on = false;
};

} // namespace volante
