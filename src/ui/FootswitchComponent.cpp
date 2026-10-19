#include "ui/FootswitchComponent.h"
#include <cmath>

namespace volante
{

FootswitchComponent::FootswitchComponent (juce::AudioProcessorValueTreeState& apvts,
                                          const juce::String& parameterID,
                                          const juce::String& displayName)
    : name (displayName), controlId (parameterID)
{
    addAndMakeVisible (valueSlider);
    valueSlider.setSliderStyle (juce::Slider::LinearBar);
    valueSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    valueSlider.setRange (0.0, 1.0, 1.0);
    valueSlider.setInterceptsMouseClicks (false, false);
    valueSlider.setVisible (false);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, parameterID, valueSlider);

    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

FootswitchComponent::FootswitchComponent (juce::String displayName,
                                          std::function<void()> action)
    : name (std::move (displayName)),
      controlId ("FS_TAP"),
      momentary (true),
      clickAction (std::move (action))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void FootswitchComponent::resized()
{
    valueSlider.setBounds (getLocalBounds());
}

bool FootswitchComponent::isOn() const
{
    return ! momentary && valueSlider.getValue() > 0.5;
}

void FootswitchComponent::mouseDown (const juce::MouseEvent&)
{
    pressed = true;
    repaint();
}

void FootswitchComponent::mouseUp (const juce::MouseEvent&)
{
    pressed = false;
    repaint();

    if (momentary)
    {
        if (clickAction)
            clickAction();
    }
    else
    {
        valueSlider.setValue (isOn() ? 0.0 : 1.0, juce::sendNotificationSync);
    }
}

void FootswitchComponent::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void FootswitchComponent::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void FootswitchComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float pressScale = pressed ? 0.96f : 1.0f;
    const auto visual = bounds.withSizeKeepingCentre (bounds.getWidth() * pressScale,
                                                           bounds.getHeight() * pressScale)
                              .translated (0.0f, pressed ? 2.0f : 0.0f);
    const auto centre = visual.getCentre();
    const float radius = juce::jmin (visual.getWidth(), visual.getHeight()) * 0.5f;

    const bool on = isOn();
    const auto glow = juce::Colour (0xffb8f06a);

    // The photo already contains the metal footswitch. We only overlay a soft
    // organic glow (On) or a pressed-in shadow; no vector outline in normal mode.
    if (on)
    {
        juce::ColourGradient halo (glow.withAlpha (0.36f), centre.x, centre.y,
                                   glow.withAlpha (0.0f), centre.x + radius * 2.4f, centre.y, false);
        halo.addColour (0.45, glow.withAlpha (0.14f));
        g.setGradientFill (halo);
        g.fillEllipse (juce::Rectangle<float> (radius * 3.0f, radius * 3.0f).withCentre (centre));
        g.setColour (glow.withAlpha (0.38f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.55f, radius * 1.55f).withCentre (centre));
    }

    if (pressed)
    {
        g.setColour (juce::Colours::black.withAlpha (0.32f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.62f, radius * 1.62f).withCentre (centre));
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.30f, radius * 0.55f)
                           .withCentre (centre.translated (0.0f, -radius * 0.35f)));
    }

    if (hovered)
    {
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.75f, radius * 1.75f).withCentre (centre));
    }
}

} // namespace volante
