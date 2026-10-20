#include "ui/TimeWarpComponent.h"
#include "processor/ParameterIDs.h"
#include "BinaryData.h"

namespace volante
{

TimeWarpComponent::TimeWarpComponent (juce::AudioProcessorValueTreeState& apvts)
    : state (apvts)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    if (auto* p = state.getRawParameterValue (params::P_WARP_ON))
        on = p->load() > 0.5f;
    startTimerHz (12);
}

void TimeWarpComponent::setOn (bool shouldBeOn)
{
    if (on != shouldBeOn)
    {
        on = shouldBeOn;
        repaint();
    }
}

void TimeWarpComponent::timerCallback()
{
    if (auto* p = state.getRawParameterValue (params::P_WARP_ON))
        setOn (p->load() > 0.5f);
}

void TimeWarpComponent::mouseDown (const juce::MouseEvent&)
{
    const bool next = ! on;
    if (auto* parameter = state.getParameter (params::P_WARP_ON))
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            ranged->setValueNotifyingHost (ranged->convertTo0to1 (next ? 1.0f : 0.0f));
    setOn (next);
}

void TimeWarpComponent::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void TimeWarpComponent::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void TimeWarpComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    if (hovered)
    {
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.fillEllipse (bounds.reduced (1.0f));
    }

    auto image = juce::ImageCache::getFromMemory (BinaryData::time_warp_png,
                                                  BinaryData::time_warp_pngSize);
    if (! image.isValid())
        return;

    // Bright white icon when engaged; a faint silhouette when bypassed.
    g.setOpacity (on ? 1.0f : 0.28f);
    g.drawImageWithin (image, 0, 0, getWidth(), getHeight(),
                       juce::RectanglePlacement::centred, false);
    g.setOpacity (1.0f);
}

} // namespace volante
