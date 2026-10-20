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
    setPaintingIsUnclipped (true);
}

FootswitchComponent::FootswitchComponent (juce::String displayName,
                                          std::function<void()> action)
    : name (std::move (displayName)),
      controlId ("FS_TAP"),
      momentary (true),
      clickAction (std::move (action))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setPaintingIsUnclipped (true);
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

    // The metal footswitch lives in the photo. Do not paint a green body glow:
    // the separate LED above the switch is the only active indicator.
    if (pressed)
    {
        g.setColour (juce::Colours::black.withAlpha (0.34f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.60f, radius * 1.60f).withCentre (centre));
        g.setColour (juce::Colours::white.withAlpha (0.075f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.25f, radius * 0.50f)
                           .withCentre (centre.translated (0.0f, -radius * 0.36f)));
    }

    if (hovered)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.70f, radius * 1.70f).withCentre (centre));
    }
}

} // namespace volante
