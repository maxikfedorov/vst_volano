#include "ui/GlyphButton.h"
#include <cmath>

namespace volante
{

GlyphButton::GlyphButton (Glyph glyphToUse)
    : juce::Button ({}), glyph (glyphToUse)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void GlyphButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    auto base = down ? juce::Colour (0xff343b42)
                     : highlighted ? juce::Colour (0xff2b3138)
                                   : juce::Colour (0xff242a31);
    if (! isEnabled())
        base = base.withMultipliedAlpha (0.45f);

    g.setColour (base);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (juce::Colour (0xff5b6158));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    auto ink = isEnabled() ? juce::Colour (0xffe8e3d6) : juce::Colour (0xff5b6158);
    g.setColour (ink);

    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.24f;

    if (glyph == Glyph::Undo || glyph == Glyph::Redo)
    {
        const bool left = glyph == Glyph::Undo;
        const float dir = left ? -1.0f : 1.0f;
        juce::Path path;
        path.startNewSubPath (cx + dir * r * 0.15f, cy + r * 0.95f);
        path.quadraticTo (cx + dir * r * 1.25f, cy - r * 1.10f,
                          cx - dir * r * 0.85f, cy - r * 0.85f);
        path.quadraticTo (cx - dir * r * 0.20f, cy - r * 0.70f,
                          cx - dir * r * 0.20f, cy - r * 0.05f);
        g.strokePath (path, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));

        juce::Path head;
        const float hx = cx - dir * r * 0.85f;
        const float hy = cy - r * 0.85f;
        head.startNewSubPath (hx, hy - r * 0.55f);
        head.lineTo (hx + dir * r * 0.55f, hy);
        head.lineTo (hx, hy + r * 0.55f);
        g.strokePath (head, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
    }
    else if (glyph == Glyph::SettingsDots)
    {
        const float radius = juce::jmax (1.15f, r * 0.20f);
        for (int i = -1; i <= 1; ++i)
            g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f)
                               .withCentre ({ cx, cy + (float) i * radius * 3.1f }));
    }
    else
    {
        const float dir = glyph == Glyph::CopyRight ? 1.0f : -1.0f;
        juce::Path path;
        path.startNewSubPath (cx - dir * r * 0.30f, cy - r * 0.85f);
        path.lineTo (cx + dir * r * 0.55f, cy);
        path.lineTo (cx - dir * r * 0.30f, cy + r * 0.85f);
        g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
    }
}

} // namespace volante
