#include "ui/ToggleComponent.h"

namespace volante
{

ToggleComponent::ToggleComponent (juce::AudioProcessorValueTreeState& apvts,
                                  const juce::String& parameterID,
                                  const juce::String& displayName,
                                  const juce::StringArray& choices)
    : name (displayName), controlId (parameterID), labels (choices)
{
    addAndMakeVisible (valueSlider);
    valueSlider.setSliderStyle (juce::Slider::LinearBar);
    valueSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    valueSlider.setRange (0.0, (double) juce::jmax (1, labels.size() - 1), 1.0);
    valueSlider.setInterceptsMouseClicks (false, false);
    valueSlider.setVisible (false);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, parameterID, valueSlider);

    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ToggleComponent::resized()
{
    valueSlider.setBounds (getLocalBounds());
}

void ToggleComponent::mouseDown (const juce::MouseEvent& e)
{
    const int count = juce::jmax (1, labels.size());
    int next = (int) std::lround (valueSlider.getValue()) + 1;
    if (e.mods.isRightButtonDown() || e.mods.isShiftDown())
        next -= 2;
    next = (next % count + count) % count;
    valueSlider.setValue ((double) next, juce::sendNotificationSync);
}

void ToggleComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    // Mounting plate / shadow.
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (juce::Rectangle<float> (radius * 1.9f, radius * 1.9f)
                       .withCentre (centre.translated (0.0f, 2.0f)));

    const int value = juce::jlimit (0, juce::jmax (0, labels.size() - 1),
                                    (int) std::lround (valueSlider.getValue()));

    // Lever geometry: 0 = down, 1 = centre, 2 = up.
    const float leverLength = radius * 1.15f;
    const float angle = ((float) value - 1.0f) * 0.55f; // radians-ish tilt
    juce::Point<float> tip (centre.x + std::sin (angle) * leverLength,
                            centre.y - std::cos (angle) * leverLength);

    g.setColour (juce::Colour (0xff141619).withAlpha (0.85f));
    g.fillEllipse (juce::Rectangle<float> (radius * 1.3f, radius * 1.3f).withCentre (centre));

    g.setColour (juce::Colour (0xff6d7278));
    g.drawLine (centre.x, centre.y, tip.x, tip.y, 5.0f);
    g.setColour (juce::Colour (0xffd8d2c2));
    g.drawLine (centre.x, centre.y, tip.x, tip.y, 2.0f);
    g.fillEllipse (juce::Rectangle<float> (radius * 0.55f, radius * 0.55f).withCentre (centre));

    // Active position pip.
    const auto active = juce::Colour (0xffa9e36b);
    g.setColour (active.withAlpha (0.25f));
    g.fillEllipse (juce::Rectangle<float> (radius * 1.65f, radius * 1.65f).withCentre (centre));
    g.setColour (active);
    g.fillEllipse (juce::Rectangle<float> (radius * 0.28f, radius * 0.28f).withCentre (tip));
}

} // namespace volante
