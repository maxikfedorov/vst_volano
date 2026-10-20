#include "ui/LedComponent.h"

namespace volante
{

LedComponent::LedComponent (juce::Colour c, juce::String id)
    : colour (c), controlId (std::move (id))
{
    setInterceptsMouseClicks (false, false);
    setPaintingIsUnclipped (true);
}

void LedComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto centre = bounds.getCentre();
    const float lensRadius = juce::jmin (bounds.getWidth(), bounds.getHeight())
                           * 0.5f * lensRadiusFraction;
    const auto lensRect = juce::Rectangle<float> (lensRadius * 2.0f, lensRadius * 2.0f)
                              .withCentre (centre);

    if (! on)
    {
        // Only matte the original green lens; no black socket, no sticker.
        juce::ColourGradient matte (juce::Colours::black.withAlpha (0.10f),
                                    centre.x, centre.y,
                                    juce::Colours::black.withAlpha (0.34f),
                                    centre.x, centre.y + lensRadius, true);
        g.setGradientFill (matte);
        g.fillEllipse (lensRect);
        return;
    }

    const auto haloColour = juce::Colour (0xff7cff50);
    const auto coreGreen = juce::Colour (0xff52e038);
    const auto coreWhite = juce::Colour (0xffe6ffb8);

    juce::ColourGradient halo (haloColour.withAlpha (0.22f), centre.x, centre.y,
                               juce::Colours::transparentBlack,
                               centre.x + lensRadius * 2.2f, centre.y, true);
    halo.addColour (0.34, haloColour.withAlpha (0.14f));
    halo.addColour (0.75, haloColour.withAlpha (0.030f));
    halo.addColour (0.95, juce::Colours::transparentBlack);
    g.setGradientFill (halo);
    const auto haloDiameter = lensRadius * 4.4f;
    g.fillEllipse (juce::Rectangle<float> (haloDiameter, haloDiameter)
                       .withCentre (centre));

    juce::ColourGradient core (coreWhite.withAlpha (0.88f),
                               centre.x - lensRadius * 0.10f,
                               centre.y - lensRadius * 0.12f,
                               juce::Colours::transparentBlack,
                               centre.x + lensRadius, centre.y, true);
    core.addColour (0.22, coreWhite.withAlpha (0.78f));
    core.addColour (0.55, coreGreen.withAlpha (0.66f));
    core.addColour (0.78, coreGreen.withAlpha (0.38f));
    core.addColour (1.0, juce::Colours::transparentBlack);
    g.setGradientFill (core);
    g.fillEllipse (lensRect);
}

} // namespace volante
