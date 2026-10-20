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

void HeadButtonComponent::mouseDown (const juce::MouseEvent& e)
{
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
    auto bounds = getLocalBounds().toFloat();
    const float pressScale = pressed ? 0.96f : 1.0f;
    const auto visual = bounds.withSizeKeepingCentre (bounds.getWidth() * pressScale,
                                                           bounds.getHeight() * pressScale)
                              .translated (0.0f, pressed ? 2.0f : 0.0f);
    const auto centre = visual.getCentre();
    const float radius = juce::jmin (visual.getWidth(), visual.getHeight()) * 0.5f;
    const int value = juce::jlimit (0, feedback ? 1 : 2,
                                    (int) std::lround (valueSlider.getValue()));

    const auto lit = juce::Colour (0xffb8f06a);
    const auto dim = juce::Colour (0xff20251f);

    // No decorative ring in normal mode: the pad is a soft body, and the
    // active state is a warm radial glow spilled over the pedal surface.
    if (value > 0)
    {
        const float intensity = value == 1 ? 0.45f : 1.0f;
        juce::ColourGradient glow (lit.withAlpha (0.46f * intensity), centre.x, centre.y,
                                   juce::Colours::transparentBlack,
                                   centre.x + radius * 1.25f, centre.y, true);
        glow.addColour (0.55, lit.withAlpha (0.16f * intensity));
        glow.addColour (0.82, lit.withAlpha (0.04f * intensity));
        g.setGradientFill (glow);
        g.fillEllipse (juce::Rectangle<float> (radius * 2.5f, radius * 2.5f).withCentre (centre));

        juce::ColourGradient body (lit.withAlpha (0.98f * intensity), centre.x - radius * 0.25f,
                                   centre.y - radius * 0.30f,
                                   lit.darker (0.35f).withAlpha (0.90f * intensity),
                                   centre.x + radius * 0.55f, centre.y + radius * 0.60f, false);
        g.setGradientFill (body);
        g.fillEllipse (juce::Rectangle<float> (radius * 1.45f, radius * 1.45f).withCentre (centre));
        g.setColour (juce::Colours::white.withAlpha (0.30f * intensity));
        g.fillEllipse (juce::Rectangle<float> (radius * 0.50f, radius * 0.50f)
                           .withCentre (centre.translated (-radius * 0.22f, -radius * 0.24f)));
    }
    else
    {
        g.setColour (dim.withAlpha (pressed ? 0.95f : 0.82f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.40f, radius * 1.40f).withCentre (centre));
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.15f, radius * 0.70f)
                           .withCentre (centre.translated (-radius * 0.10f, -radius * 0.22f)));
    }

    if (pressed)
    {
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.5f, radius * 1.5f).withCentre (centre));
    }
}

} // namespace volante
