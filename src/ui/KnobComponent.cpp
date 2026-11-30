#include "ui/KnobComponent.h"
#include "ui/SpriteMipCache.h"
#include "BinaryData.h"
#include <cmath>

namespace volante
{

KnobComponent::KnobComponent (juce::AudioProcessorValueTreeState& apvts,
                              const juce::String& parameterID,
                              const juce::String& name,
                              const juce::String& suffix)
    : state (apvts), displayName (name), controlId (parameterID)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setPopupDisplayEnabled (true, true, nullptr);
    setMouseDragSensitivity (180);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);

    if (suffix.isNotEmpty())
        setTextValueSuffix (suffix);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, parameterID, *this);

    if (auto* p = apvts.getParameter (parameterID))
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            setDoubleClickReturnValue (true, ranged->getNormalisableRange().convertFrom0to1 (
                                                ranged->getDefaultValue()));
}

void KnobComponent::rebindTo (const juce::String& parameterID, bool snapIntegers)
{
    attachment.reset();
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, parameterID, *this);
    if (auto* p = state.getParameter (parameterID))
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            setDoubleClickReturnValue (true, ranged->getNormalisableRange().convertFrom0to1 (
                                                ranged->getDefaultValue()));
    snapEnabled = snapIntegers;
    snapTolerance = 0.05;
    repaint();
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

    if (minimalStyle)
    {
        const auto circle = bounds.reduced (1.6f);
        g.setColour (juce::Colour (0xff0c1014).withAlpha (0.92f));
        g.fillEllipse (circle);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawEllipse (circle.reduced (0.6f), 1.8f);

        const double normalised = getMaximum() > getMinimum()
            ? (getValue() - getMinimum()) / (getMaximum() - getMinimum()) : 0.0;
        const double angle = juce::degreesToRadians (-135.0 + juce::jlimit (0.0, 1.0, normalised) * 270.0);
        const auto p0 = centre.translated (std::sin ((float) angle) * radius * 0.10f,
                                           -std::cos ((float) angle) * radius * 0.10f);
        const auto p1 = centre.translated (std::sin ((float) angle) * radius * 0.82f,
                                           -std::cos ((float) angle) * radius * 0.82f);
        g.setColour (juce::Colours::white.withAlpha (0.96f));
        g.drawLine ({ p0, p1 }, 2.0f);
        return;
    }

    // Static, non-rotating contact shadow on the pedal surface.
    if (contactShadowVisible)
    {
        auto shadow = juce::Rectangle<float> (radius * 2.05f, radius * 1.55f)
                          .withCentre (centre.translated (0.0f, radius * 0.16f));
        juce::ColourGradient shadowGradient (juce::Colours::black.withAlpha (0.42f),
                                             centre.x, shadow.getCentreY(),
                                             juce::Colours::transparentBlack,
                                             centre.x, shadow.getBottom(), false);
        shadowGradient.addColour (0.55, juce::Colours::black.withAlpha (0.20f));
        g.setGradientFill (shadowGradient);
        g.fillEllipse (shadow);
    }

    const double normalised = getMaximum() > getMinimum()
        ? (getValue() - getMinimum()) / (getMaximum() - getMinimum())
        : 0.0;
    const double angleDeg = -135.0 + juce::jlimit (0.0, 1.0, normalised) * 270.0;
    const double rad = juce::degreesToRadians (angleDeg);

    auto image = SpriteMipCache::getInstance().getKnobImageForSize (
        bounds.getWidth() * juce::jmax (1.0f, getApproximateScaleFactorForComponent (this)));

    // The metal body and the pointer rotate together around the same centre.
    g.saveState();
    g.addTransform (juce::AffineTransform::rotation ((float) rad, centre.x, centre.y));

    if (image.isValid())
    {
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (image, bounds, juce::RectanglePlacement::stretchToFit);
    }

    const float inner = radius * 0.38f;
    const float outer = radius * 0.84f;
    const juce::Point<float> p0 (centre.x, centre.y - inner);
    const juce::Point<float> p1 (centre.x, centre.y - outer);

    g.setColour (juce::Colours::black.withAlpha (0.58f));
    g.drawLine ({ p0.translated (1.2f, 1.8f), p1.translated (1.2f, 1.8f) }, 2.4f);
    g.setColour (juce::Colour (0xfff4e7c3));
    g.drawLine ({ p0, p1 }, 1.9f);
    g.setColour (juce::Colour (0xfffff6dc));
    g.fillEllipse (juce::Rectangle<float> (3.2f, 3.2f).withCentre (p1));

    g.restoreState();

    if (hovered)
    {
        g.setColour (juce::Colour (0xff89bce6).withAlpha (0.40f));
        g.drawEllipse (bounds.reduced (1.0f), 1.5f);
    }
}

void KnobComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isShiftDown() && onShiftDrag)
        onShiftDrag();
    juce::Slider::mouseDown (e);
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
    // Alt (or Shift) is the fine-tune modifier: no musical step snapping.
    const auto mods = juce::ModifierKeys::getCurrentModifiers();
    const bool fine = mods.isAltDown() || mods.isShiftDown();

    if (! fine)
    {
        if (snapEnabled)
        {
            const auto nearest = std::round (attemptedValue);
            if (std::abs (attemptedValue - nearest) <= snapTolerance)
                return nearest;
        }

        if (stepSize > 0.0)
        {
            const double origin = getMinimum();
            const double stepped = origin
                + std::round ((attemptedValue - origin) / stepSize) * stepSize;
            return juce::jlimit (getMinimum(), getMaximum(), stepped);
        }
    }

    return juce::Slider::snapValue (attemptedValue, dragMode);
}

} // namespace volante
