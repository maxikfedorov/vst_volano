#include "ui/KnobComponent.h"
#include "BinaryData.h"
#include <cmath>

namespace volante
{

KnobComponent::KnobComponent (juce::AudioProcessorValueTreeState& apvts,
                              const juce::String& parameterID,
                              const juce::String& name,
                              const juce::String& suffix)
    : displayName (name), controlId (parameterID)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setPopupDisplayEnabled (true, true, nullptr);
    setMouseDragSensitivity (180);

    if (suffix.isNotEmpty())
        setTextValueSuffix (suffix);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, parameterID, *this);
}

void KnobComponent::parentHierarchyChanged()
{
    setPopupDisplayEnabled (true, true, getTopLevelComponent());
}

void KnobComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const auto centre = bounds.getCentre();
    const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    // Soft contact shadow.
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (juce::Rectangle<float> (radius * 1.9f, radius * 1.9f).withCentre (centre.translated (0.0f, 2.5f)));

    auto image = juce::ImageCache::getFromMemory (BinaryData::knob_clean_png,
                                                  BinaryData::knob_clean_pngSize);
    if (image.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (image, bounds, juce::RectanglePlacement::stretchToFit);
    }

    // Vector riska: -135 deg (7 o'clock) .. +135 deg (5 o'clock), 0 = 12 o'clock.
    const double normalised = getMaximum() > getMinimum()
        ? (getValue() - getMinimum()) / (getMaximum() - getMinimum())
        : 0.0;
    const double angleDeg = -135.0 + juce::jlimit (0.0, 1.0, normalised) * 270.0;
    const double rad = juce::degreesToRadians (angleDeg);

    const float inner = radius * 0.38f;
    const float outer = radius * 0.82f;
    const juce::Point<float> p0 (centre.x + std::sin ((float) rad) * inner,
                                 centre.y - std::cos ((float) rad) * inner);
    const juce::Point<float> p1 (centre.x + std::sin ((float) rad) * outer,
                                 centre.y - std::cos ((float) rad) * outer);

    // Baked-in light stays fixed on the sprite; only the riska rotates.  This
    // avoids the unnatural rotating studio highlight of the AI-rendered knob.
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine ({ p0.translated (1.2f, 1.8f), p1.translated (1.2f, 1.8f) }, 2.2f);
    g.setColour (juce::Colour (0xfff4e7c3));
    g.drawLine ({ p0, p1 }, 1.8f);
    g.setColour (juce::Colour (0xfffff6dc));
    g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (p1));

    if (hovered)
    {
        g.setColour (juce::Colour (0xffa9e36b).withAlpha (0.35f));
        g.drawEllipse (bounds.reduced (1.0f), 1.5f);
    }
}

void KnobComponent::mouseEnter (const juce::MouseEvent& e)
{
    hovered = true;
    repaint();
    juce::Slider::mouseEnter (e);
}

void KnobComponent::mouseExit (const juce::MouseEvent& e)
{
    hovered = false;
    repaint();
    juce::Slider::mouseExit (e);
}

double KnobComponent::snapValue (double attemptedValue, DragMode dragMode)
{
    if (snapEnabled)
    {
        const auto nearest = std::round (attemptedValue);
        if (std::abs (attemptedValue - nearest) <= snapTolerance)
            return nearest;
    }
    return juce::Slider::snapValue (attemptedValue, dragMode);
}

} // namespace volante
