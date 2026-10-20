#include "ui/LevelMeterComponent.h"

#include <cmath>

namespace volante
{
namespace
{
juce::Colour ledColour (int index)
{
    switch (index)
    {
        case 3:  return juce::Colour (0xffffb020); // amber
        case 4:  return juce::Colour (0xffff8a1f); // warm orange
        case 5:  return juce::Colour (0xffff3b30); // clip
        default: return juce::Colour (0xff52e038); // green
    }
}
} // namespace

LevelMeterComponent::LevelMeterComponent()
{
    setInterceptsMouseClicks (false, false);
    setPaintingIsUnclipped (true);
}

void LevelMeterComponent::setLevels (float newInputDb, float newOutputDb)
{
    if (std::abs (newInputDb - inputDb) < 0.05f && std::abs (newOutputDb - outputDb) < 0.05f)
        return;

    inputDb = newInputDb;
    outputDb = newOutputDb;
    repaint();
}

void LevelMeterComponent::setLevelsForTest (bool enabled, float newInputDb, float newOutputDb)
{
    demo = enabled;
    demoIn = newInputDb;
    demoOut = newOutputDb;
    if (demo)
    {
        inputDb = demoIn;
        outputDb = demoOut;
    }
    repaint();
}

void LevelMeterComponent::paintRow (juce::Graphics& g, juce::Rectangle<float> row, float levelDb,
                                    const juce::String& label)
{
    g.setColour (juce::Colour (0xff79838a));
    g.setFont (juce::Font (7.5f, juce::Font::bold));
    g.drawText (label, row.removeFromLeft (13.0f), juce::Justification::centredLeft, false);

    const float diameter = 4.5f;
    const float step = 7.0f;
    const float y = row.getCentreY();
    float x = row.getX() + 1.0f;

    for (int i = 0; i < numLeds; ++i)
    {
        const bool on = levelDb >= thresholds[(size_t) i];
        const auto centre = juce::Point<float> (x + diameter * 0.5f, y);
        const auto colour = ledColour (i);

        g.setColour (juce::Colour (0xff101317));
        g.fillEllipse (juce::Rectangle<float> (diameter + 1.2f, diameter + 1.2f).withCentre (centre));

        if (on)
        {
            g.setColour (colour.withAlpha (0.22f));
            g.fillEllipse (juce::Rectangle<float> (diameter + 2.8f, diameter + 2.8f).withCentre (centre));
            g.setColour (colour.withAlpha (0.92f));
            g.fillEllipse (juce::Rectangle<float> (diameter, diameter).withCentre (centre));
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.fillEllipse (juce::Rectangle<float> (1.4f, 1.4f).withCentre (
                centre.translated (-0.8f, -0.9f)));
        }
        else
        {
            g.setColour (colour.withAlpha (0.12f));
            g.fillEllipse (juce::Rectangle<float> (diameter, diameter).withCentre (centre));
        }

        x += step;
    }
}

void LevelMeterComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float inDb = demo ? demoIn : inputDb;
    const float outDb = demo ? demoOut : outputDb;

    auto top = bounds.removeFromTop (bounds.getHeight() * 0.5f);
    paintRow (g, top, inDb, "IN");
    paintRow (g, bounds, outDb, "OUT");
}

} // namespace volante
