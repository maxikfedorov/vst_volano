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
    pressed = true;
    repaint();
    const int count = juce::jmax (1, labels.size());
    int next = (int) std::lround (valueSlider.getValue()) + 1;
    if (e.mods.isRightButtonDown() || e.mods.isShiftDown())
        next -= 2;
    next = (next % count + count) % count;
    valueSlider.setValue ((double) next, juce::sendNotificationSync);
}

void ToggleComponent::mouseUp (const juce::MouseEvent&)
{
    pressed = false;
    repaint();
}

void ToggleComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float pressScale = pressed ? 0.96f : 1.0f;
    const auto visual = bounds.withSizeKeepingCentre (bounds.getWidth() * pressScale,
                                                       bounds.getHeight() * pressScale)
                              .translated (0.0f, pressed ? 2.0f : 0.0f);
    const auto centre = visual.getCentre();
    const float radius = juce::jmin (visual.getWidth(), visual.getHeight()) * 0.5f;

    const int value = juce::jlimit (0, juce::jmax (0, labels.size() - 1),
                                    (int) std::lround (valueSlider.getValue()));

    // Lever geometry: 0 = down, 1 = centre, 2 = up.
    const float leverLength = radius * 1.05f;
    const float angle = ((float) value - 1.0f) * 0.55f;
    juce::Point<float> tip (centre.x + std::sin (angle) * leverLength,
                            centre.y - std::cos (angle) * leverLength);

    g.setColour (juce::Colour (0xff111316).withAlpha (0.55f));
    g.fillEllipse (juce::Rectangle<float> (radius * 0.95f, radius * 0.95f).withCentre (centre));

    g.setColour (juce::Colour (0xff5c6268));
    g.drawLine (centre.x, centre.y, tip.x, tip.y, 5.0f);
    g.setColour (juce::Colour (0xffe1dac8));
    g.drawLine (centre.x, centre.y, tip.x, tip.y, 2.0f);
    g.fillEllipse (juce::Rectangle<float> (radius * 0.48f, radius * 0.48f).withCentre (centre));

    const auto active = juce::Colour (0xffa9e36b);
    juce::ColourGradient glow (active.withAlpha (0.38f), tip.x, tip.y,
                               active.withAlpha (0.0f), tip.x + radius * 0.9f, tip.y, false);
    g.setGradientFill (glow);
    g.fillEllipse (juce::Rectangle<float> (radius * 1.8f, radius * 1.8f).withCentre (tip));
    g.setColour (active);
    g.fillEllipse (juce::Rectangle<float> (radius * 0.30f, radius * 0.30f).withCentre (tip));
}

} // namespace volante
