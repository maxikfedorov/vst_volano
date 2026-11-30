#include "ui/HeadButtonComponent.h"
#include <cmath>

namespace volante
{

HeadButtonComponent::HeadButtonComponent (juce::AudioProcessorValueTreeState& apvts,
                                          const juce::String& parameterID,
                                          const juce::String& displayName,
                                          bool isFeedback)
    : name (displayName), controlId (parameterID), feedback (isFeedback)
{
    addAndMakeVisible (valueSlider);
    valueSlider.setSliderStyle (juce::Slider::LinearBar);
    valueSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    valueSlider.setRange (0.0, feedback ? 1.0 : 2.0, 1.0);
    valueSlider.setInterceptsMouseClicks (false, false);
    valueSlider.setVisible (false);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, parameterID, valueSlider);

    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setPaintingIsUnclipped (true);
}

void HeadButtonComponent::resized()
{
    valueSlider.setBounds (getLocalBounds());
}

bool HeadButtonComponent::hitTest (int x, int y)
{
    const auto bounds = getLocalBounds().toFloat();
    const float lensRadius = juce::jmin (bounds.getWidth(), bounds.getHeight())
                           * 0.5f * lensRadiusFraction;
    return bounds.getCentre().getDistanceFrom ({ (float) x, (float) y }) <= lensRadius * 1.15f;
}

void HeadButtonComponent::mouseDown (const juce::MouseEvent& e)
{
    const auto bounds = getLocalBounds().toFloat();
    const float lensRadius = juce::jmin (bounds.getWidth(), bounds.getHeight())
                           * 0.5f * lensRadiusFraction;
    if (bounds.getCentre().getDistanceFrom (e.position) > lensRadius * 1.15f)
        return;

    pressed = true;
    repaint();
    const int current = (int) std::lround (valueSlider.getValue());

    if (feedback)
    {
        valueSlider.setValue (current == 0 ? 1.0 : 0.0, juce::sendNotificationSync);
        return;
    }

    if (e.mods.isShiftDown() || e.mods.isRightButtonDown())
    {
        valueSlider.setValue (1.0, juce::sendNotificationSync);
        return;
    }

    valueSlider.setValue (current == 0 ? 2.0 : 0.0, juce::sendNotificationSync);
}

void HeadButtonComponent::mouseUp (const juce::MouseEvent&)
{
    pressed = false;
    repaint();
}

void HeadButtonComponent::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void HeadButtonComponent::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void HeadButtonComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto centre = bounds.getCentre();
    const float lensRadius = juce::jmin (bounds.getWidth(), bounds.getHeight())
                           * 0.5f * lensRadiusFraction;
    const int value = juce::jlimit (0, feedback ? 1 : 2,
                                    (int) std::lround (valueSlider.getValue()));

    const auto lensRect = juce::Rectangle<float> (lensRadius * 2.0f, lensRadius * 2.0f)
                              .withCentre (centre);

    if (value <= 0)
    {
        // OFF: never paint a new coloured pad. Only make the original green
        // lens in pedal_bg_v3 look matte.
        juce::ColourGradient matte (juce::Colours::black.withAlpha (0.10f),
                                    centre.x, centre.y,
                                    juce::Colours::black.withAlpha (0.34f),
                                    centre.x, centre.y + lensRadius, true);
        g.setGradientFill (matte);
        g.fillEllipse (lensRect);
        if (pressed)
        {
            g.setColour (juce::Colours::black.withAlpha (0.20f));
            g.fillEllipse (lensRect);
        }
        return;
    }

    const float intensity = value == 1 ? 0.52f : 1.0f;
    const auto haloColour = juce::Colour (0xff5fa9e6);
    const auto coreGreen  = juce::Colour (0xff3f9bdd);
    const auto coreWhite  = juce::Colour (0xffddefff);

    // Wide ambient halo, 2.2 x lens radius, very low alpha at the centre.
    juce::ColourGradient halo (haloColour.withAlpha (0.20f * intensity),
                               centre.x, centre.y,
                               juce::Colours::transparentBlack,
                               centre.x + lensRadius * 2.2f, centre.y, true);
    halo.addColour (0.35, haloColour.withAlpha (0.13f * intensity));
    halo.addColour (0.75, haloColour.withAlpha (0.030f * intensity));
    halo.addColour (0.95, juce::Colours::transparentBlack);
    g.setGradientFill (halo);
    const auto haloDiameter = lensRadius * 4.4f;
    g.fillEllipse (juce::Rectangle<float> (haloDiameter, haloDiameter)
                       .withCentre (centre));

    // Core ignition, strictly inside the photographed green lens.
    juce::ColourGradient core (coreWhite.withAlpha (0.85f * intensity),
                               centre.x - lensRadius * 0.10f,
                               centre.y - lensRadius * 0.12f,
                               coreGreen.withAlpha (0.0f),
                               centre.x + lensRadius, centre.y, true);
    core.addColour (0.22, coreWhite.withAlpha (0.70f * intensity));
    core.addColour (0.55, coreGreen.withAlpha (0.62f * intensity));
    core.addColour (0.78, coreGreen.withAlpha (0.34f * intensity));
    core.addColour (1.0, juce::Colours::transparentBlack);
    g.setGradientFill (core);
    g.fillEllipse (lensRect);

    g.setColour (juce::Colours::white.withAlpha (0.22f * intensity));
    g.fillEllipse (juce::Rectangle<float> (lensRadius * 0.34f, lensRadius * 0.34f)
                       .withCentre (centre.translated (-lensRadius * 0.18f,
                                                       -lensRadius * 0.22f)));
}

} // namespace volante
