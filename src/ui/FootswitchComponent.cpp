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
    auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    const bool on = isOn();
    const auto glow = juce::Colour (0xffb8f06a);

    if (on)
    {
        g.setColour (glow.withAlpha (0.12f));
        g.fillEllipse (juce::Rectangle<float> (radius * 2.2f, radius * 2.2f).withCentre (centre));
        g.setColour (glow.withAlpha (0.85f));
        g.drawEllipse (juce::Rectangle<float> (radius * 1.85f, radius * 1.85f).withCentre (centre),
                       pressed ? 3.0f : 2.0f);
    }
    else
    {
        g.setColour (juce::Colours::black.withAlpha (pressed ? 0.35f : 0.15f));
        g.drawEllipse (juce::Rectangle<float> (radius * 1.85f, radius * 1.85f).withCentre (centre), 1.0f);
    }

    if (pressed)
    {
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.7f, radius * 1.7f).withCentre (centre));
    }

    if (hovered)
    {
        g.setColour (juce::Colour (0xffe8e3d6).withAlpha (0.55f));
        g.drawEllipse (juce::Rectangle<float> (radius * 2.05f, radius * 2.05f).withCentre (centre), 1.0f);
    }
}

} // namespace volante
