#include "ui/TapeVisualizerComponent.h"
#include "processor/VolanteAudioProcessor.h"

#include <cmath>

namespace volante
{

TapeVisualizerComponent::TapeVisualizerComponent (VolanteAudioProcessor& p)
    : processor (p)
{
    setInterceptsMouseClicks (false, false);
    setPaintingIsUnclipped (true);
}

void TapeVisualizerComponent::visibilityChanged()
{
    if (isVisible())
        startTimerHz (30);
    else
        stopTimer();
}

void TapeVisualizerComponent::timerCallback()
{
    if (demo)
    {
        phase += 0.035f;
        if (phase >= 1.0f) phase -= 1.0f;
        for (int h = 0; h < 4; ++h)
            levels[(size_t) h] = demoLevel * (0.55f + 0.45f * (float) std::sin (
                juce::MathConstants<double>::twoPi * (phase + 0.17 * h)));
        splice = 0.35f + 0.65f * std::abs (std::sin (
            juce::MathConstants<double>::twoPi * phase));
        repaint();
        return;
    }

    const auto& engine = processor.getEngine();
    bool changed = false;
    for (int h = 0; h < 4; ++h)
    {
        const float peak = engine.getHeadPeak (h);
        const float target = juce::jlimit (0.0f, 1.0f, peak * 3.0f);
        if (std::abs (target - levels[(size_t) h]) > 0.01f)
        {
            levels[(size_t) h] = target;
            changed = true;
        }
        delays[(size_t) h] = engine.getHeadDelayMs (h);
    }
    splice = engine.getSpliceVisual();
    phase += 0.035f;
    if (phase >= 1.0f) phase -= 1.0f;
    if (changed || splice > 0.01f)
        repaint();
}

void TapeVisualizerComponent::setDemoMode (bool shouldUseDemo, float level)
{
    demo = shouldUseDemo;
    demoLevel = level;
    repaint();
}

void TapeVisualizerComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xee12161b));
    g.fillRoundedRectangle (bounds, 7.0f);
    g.setColour (juce::Colour (0xff3f4850));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 7.0f, 1.0f);

    auto inner = bounds.reduced (12.0f, 8.0f);
    auto header = inner.removeFromTop (13.0f);
    g.setColour (juce::Colour (0xffa9e36b));
    g.setFont (juce::Font (9.0f, juce::Font::bold));
    g.drawText ("TAPE  -  HEAD TIMELINE", header, juce::Justification::centredLeft, false);
    g.setColour (juce::Colour (0xff778188));
    g.setFont (juce::Font (7.5f));
    g.drawText ("SPLICE", header, juce::Justification::centredRight, false);

    const float lineY = inner.getCentreY() + 3.0f;
    const float x0 = inner.getX() + 4.0f;
    const float x1 = inner.getRight() - 4.0f;
    const float width = juce::jmax (1.0f, x1 - x0);

    float maxDelay = 100.0f;
    for (auto d : delays)
        maxDelay = juce::jmax (maxDelay, d);

    // Wavy tape line: Wow / Flutter deformation.
    juce::Path tape;
    const int segments = 96;
    for (int i = 0; i <= segments; ++i)
    {
        const float t = (float) i / (float) segments;
        const float x = x0 + width * t;
        const float wave = 2.2f * std::sin (juce::MathConstants<float>::twoPi * (t * 3.0f + phase))
                         + 1.1f * std::sin (juce::MathConstants<float>::twoPi * (t * 7.0f - phase * 2.0f));
        if (i == 0) tape.startNewSubPath (x, lineY + wave);
        else tape.lineTo (x, lineY + wave);
    }
    g.setColour (juce::Colour (0xff66716f).withAlpha (0.75f));
    g.strokePath (tape, juce::PathStrokeType (1.1f));

    // Splice marker.
    const float spliceX = x0 + width * phase;
    g.setColour (juce::Colour (0xffffd166).withAlpha (0.25f + 0.65f * splice));
    g.fillRect (juce::Rectangle<float> (spliceX - 1.0f, inner.getY() + 14.0f, 2.0f, inner.getHeight() - 16.0f));

    for (int h = 0; h < 4; ++h)
    {
        const float level = juce::jlimit (0.0f, 1.0f, levels[(size_t) h]);
        const float x = x0 + width * juce::jlimit (0.0f, 1.0f, delays[(size_t) h] / maxDelay);
        const float pinH = 10.0f + 18.0f * level;

        g.setColour (juce::Colour (0xff52e038).withAlpha (0.12f + 0.28f * level));
        g.fillEllipse (juce::Rectangle<float> (14.0f + 10.0f * level, 14.0f + 10.0f * level)
                           .withCentre ({ x, lineY }));
        g.setColour (juce::Colour (0xffb8ff9a).withAlpha (0.35f + 0.65f * level));
        g.drawLine (x, lineY + 3.0f, x, lineY + 3.0f - pinH, 1.6f + 1.4f * level);
        g.setColour (juce::Colour (0xfffff0c0).withAlpha (0.45f + 0.55f * level));
        g.fillEllipse (juce::Rectangle<float> (3.4f, 3.4f).withCentre ({ x, lineY + 2.0f }));

        g.setColour (juce::Colour (0xff9aa5a0));
        g.setFont (juce::Font (7.0f, juce::Font::bold));
        g.drawText ("H" + juce::String (h + 1),
                    juce::Rectangle<float> (x - 9.0f, lineY + 5.0f, 18.0f, 9.0f),
                    juce::Justification::centred, false);
    }
}

} // namespace volante
