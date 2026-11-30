#include "ui/SegmentedControl.h"

#include <cmath>

namespace volante
{

SegmentedControl::SegmentedControl (juce::AudioProcessorValueTreeState& apvts,
                                    const juce::String& parameterID,
                                    const juce::String& name,
                                    juce::StringArray choices)
    : displayName (name), controlId (parameterID), labels (std::move (choices))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    if (auto* parameter = apvts.getParameter (parameterID))
    {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
        {
            attachment = std::make_unique<juce::ParameterAttachment> (
                *ranged,
                [this] (float value)
                {
                    current = juce::jlimit (0, juce::jmax (0, labels.size() - 1),
                                            juce::roundToInt (value));
                    repaint();
                });
        }
    }
}

void SegmentedControl::mouseDown (const juce::MouseEvent& e)
{
    if (labels.isEmpty())
        return;

    auto area = getLocalBounds().toFloat();
    area.removeFromTop (16.0f);
    const float segmentWidth = area.getWidth() / (float) labels.size();
    const int index = juce::jlimit (0, labels.size() - 1,
                                    (int) std::floor ((e.position.x - area.getX()) / segmentWidth));
    if (attachment != nullptr)
        attachment->setValueAsCompleteGesture ((float) index);
}

void SegmentedControl::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void SegmentedControl::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void SegmentedControl::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    auto labelArea = bounds.removeFromTop (16.0f);
    g.setColour (juce::Colour (0xffaeb7b0));
    g.setFont (juce::Font (9.5f, juce::Font::bold));
    g.drawText (displayName.toUpperCase(), labelArea.toNearestInt(),
                juce::Justification::centredLeft, false);

    const float segmentWidth = bounds.getWidth() / (float) juce::jmax (1, labels.size());
    for (int i = 0; i < labels.size(); ++i)
    {
        auto segment = juce::Rectangle<float> (bounds.getX() + segmentWidth * (float) i,
                                               bounds.getY(),
                                               segmentWidth - 2.0f, bounds.getHeight());
        const bool active = i == current;
        g.setColour (active ? juce::Colour (0xff89bce6)
                            : juce::Colour (0xff161b20).withAlpha (hovered ? 0.90f : 0.78f));
        g.fillRoundedRectangle (segment, 4.0f);
        g.setColour (active ? juce::Colour (0xffb9dcf7) : juce::Colour (0xff3a4249));
        g.drawRoundedRectangle (segment.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (active ? juce::Colour (0xff0f1418) : juce::Colour (0xffc3d3df));
        g.setFont (juce::Font (9.2f, juce::Font::bold));
        g.drawText (labels[i], segment.toNearestInt(), juce::Justification::centred, false);
    }
}

} // namespace volante
