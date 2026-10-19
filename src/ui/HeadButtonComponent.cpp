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
}

void HeadButtonComponent::resized()
{
    valueSlider.setBounds (getLocalBounds());
}

void HeadButtonComponent::mouseDown (const juce::MouseEvent& e)
{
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
    auto bounds = getLocalBounds().toFloat();
    auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const int value = juce::jlimit (0, feedback ? 1 : 2,
                                    (int) std::lround (valueSlider.getValue()));

    const auto lit = juce::Colour (0xffb8f06a);
    const auto dim = juce::Colour (0xff2a2f2b);

    // Recessed socket.
    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre));
    g.setColour (juce::Colour (0xff3a403c));
    g.drawEllipse (juce::Rectangle<float> (radius * 1.9f, radius * 1.9f).withCentre (centre), 1.0f);

    if (value > 0)
    {
        const float intensity = value == 1 ? 0.45f : 1.0f;
        g.setColour (lit.withAlpha (0.18f * intensity));
        g.fillEllipse (juce::Rectangle<float> (radius * 3.2f, radius * 3.2f).withCentre (centre));
        g.setColour (lit.withAlpha (0.30f * intensity));
        g.fillEllipse (juce::Rectangle<float> (radius * 2.4f, radius * 2.4f).withCentre (centre));
        g.setColour (lit.withAlpha (0.92f * intensity));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.35f, radius * 1.35f).withCentre (centre));
        g.setColour (juce::Colours::white.withAlpha (0.35f * intensity));
        g.fillEllipse (juce::Rectangle<float> (radius * 0.55f, radius * 0.55f)
                           .withCentre (centre.translated (-radius * 0.22f, -radius * 0.22f)));
    }
    else
    {
        g.setColour (dim);
        g.fillEllipse (juce::Rectangle<float> (radius * 1.35f, radius * 1.35f).withCentre (centre));
    }

    if (hovered)
    {
        g.setColour (juce::Colour (0xffe8e3d6).withAlpha (0.55f));
        g.drawEllipse (juce::Rectangle<float> (radius * 2.1f, radius * 2.1f).withCentre (centre), 1.2f);
    }
}

} // namespace volante
