#include "ui/LedComponent.h"

namespace volante
{

LedComponent::LedComponent (juce::Colour c, juce::String id)
    : colour (c), controlId (std::move (id))
{
    setInterceptsMouseClicks (false, false);
}

void LedComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    // Socket.
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre));

    if (on)
    {
        g.setColour (colour.withAlpha (0.18f));
        g.fillEllipse (juce::Rectangle<float> (radius * 3.4f, radius * 3.4f).withCentre (centre));
        g.setColour (colour.withAlpha (0.35f));
        g.fillEllipse (juce::Rectangle<float> (radius * 2.4f, radius * 2.4f).withCentre (centre));
        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (radius * 1.55f, radius * 1.55f).withCentre (centre));
        g.setColour (juce::Colours::white.withAlpha (0.65f));
        g.fillEllipse (juce::Rectangle<float> (radius * 0.55f, radius * 0.55f)
                           .withCentre (centre.translated (-radius * 0.2f, -radius * 0.2f)));
    }
    else
    {
        g.setColour (colour.withAlpha (0.18f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.4f, radius * 1.4f).withCentre (centre));
    }
}

} // namespace volante
