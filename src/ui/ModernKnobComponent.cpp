#include "ui/ModernKnobComponent.h"

#include <cmath>

namespace volante
{

ModernKnobComponent::ModernKnobComponent (juce::AudioProcessorValueTreeState& apvts,
                                          const juce::String& parameterID,
                                          const juce::String& name,
                                          const juce::String& suffixText,
                                          bool shouldBeCompact)
    : state (apvts), displayName (name), controlId (parameterID),
      suffix (suffixText), compact (shouldBeCompact)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setPopupDisplayEnabled (true, true, nullptr);
    setMouseDragSensitivity (180);
    setVelocityBasedMode (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, parameterID, *this);

    if (auto* p = apvts.getParameter (parameterID))
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            setDoubleClickReturnValue (true, ranged->getNormalisableRange().convertFrom0to1 (
                                                ranged->getDefaultValue()));
}

void ModernKnobComponent::rebindTo (const juce::String& parameterID,
                                    const juce::String& newSuffix,
                                    std::function<juce::String (double)> formatter)
{
    attachment.reset();
    controlId = parameterID;
    suffix = newSuffix;
    setTextValueSuffix (suffix);
    textFromValueFunction = std::move (formatter);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, parameterID, *this);

    if (auto* p = state.getParameter (parameterID))
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            setDoubleClickReturnValue (true, ranged->getNormalisableRange().convertFrom0to1 (
                                                ranged->getDefaultValue()));

    setValue (getValue(), juce::dontSendNotification);
    repaint();
}

void ModernKnobComponent::mouseEnter (const juce::MouseEvent& e)
{
    hovered = true;
    repaint();
    juce::Slider::mouseEnter (e);
}

void ModernKnobComponent::mouseExit (const juce::MouseEvent& e)
{
    hovered = false;
    repaint();
    juce::Slider::mouseExit (e);
}

void ModernKnobComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float labelH = compact ? 12.0f : 16.0f;
    const float valueH = compact ? 14.0f : 18.0f;
    auto labelArea = bounds.removeFromTop (labelH);
    auto valueArea = bounds.removeFromBottom (valueH);

    g.setColour (hovered ? juce::Colour (0xffd7e6cc) : juce::Colour (0xffaeb7b0));
    g.setFont (juce::Font (compact ? 9.0f : 10.5f, juce::Font::bold));
    g.drawText (displayName.toUpperCase(), labelArea.toNearestInt(),
                juce::Justification::centred, false);

    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float radius = diameter * 0.5f - 1.2f;
    const auto circle = juce::Rectangle<float> (diameter, diameter).withCentre (centre);

    // Dark glass body with a softly lit rim.
    juce::ColourGradient body (juce::Colour (0xff242a30), centre.x, centre.y - radius,
                               juce::Colour (0xff090c0f), centre.x, centre.y + radius, false);
    body.addColour (0.55, juce::Colour (0xff141a1f));
    g.setGradientFill (body);
    g.fillEllipse (circle);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawEllipse (circle.reduced (0.4f), 1.2f);
    g.setColour (juce::Colour (0xff46515a).withAlpha (hovered ? 0.95f : 0.62f));
    g.drawEllipse (circle.reduced (1.4f), 1.0f);

    const double normalised = getMaximum() > getMinimum()
        ? juce::jlimit (0.0, 1.0, (getValue() - getMinimum()) / (getMaximum() - getMinimum()))
        : 0.0;
    constexpr float startAngle = -2.35619449f;
    constexpr float endAngle = 2.35619449f;
    const float arcRadius = radius - 1.0f;

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                         startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff2e353c));
    g.strokePath (track, juce::PathStrokeType (2.2f,
                  juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (normalised > 0.0001)
    {
        const float activeEnd = startAngle + (endAngle - startAngle) * (float) normalised;
        juce::Path active;
        active.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                              startAngle, activeEnd, true);
        g.setColour (juce::Colour (0xff88f050).withAlpha (0.26f));
        g.strokePath (active, juce::PathStrokeType (5.2f,
                      juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xffa9e36b));
        g.strokePath (active, juce::PathStrokeType (2.1f,
                      juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float angle = startAngle + (endAngle - startAngle) * (float) normalised;
    const float pointerLength = radius * 0.64f;
    const auto p0 = centre.translated (std::sin (angle) * radius * 0.20f,
                                       -std::cos (angle) * radius * 0.20f);
    const auto p1 = centre.translated (std::sin (angle) * pointerLength,
                                       -std::cos (angle) * pointerLength);
    g.setColour (juce::Colours::black.withAlpha (0.60f));
    g.drawLine ({ p0.translated (0.7f, 1.0f), p1.translated (0.7f, 1.0f) }, 2.3f);
    g.setColour (juce::Colour (0xfff4f7ef));
    g.drawLine ({ p0, p1 }, 1.7f);

    const auto valueText = textFromValueFunction
        ? textFromValueFunction (getValue())
        : getTextFromValue (getValue());
    g.setColour (juce::Colour (0xffe8e3d6));
    g.setFont (juce::Font (compact ? 9.5f : 11.0f, juce::Font::bold));
    g.drawText (valueText + (suffix.isNotEmpty() && ! valueText.endsWith (suffix) ? suffix : ""),
                valueArea.toNearestInt(), juce::Justification::centred, false);
}

} // namespace volante
