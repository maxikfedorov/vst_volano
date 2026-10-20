#include "ui/GlyphButton.h"
#include "BinaryData.h"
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
        const bool undo = glyph == Glyph::Undo;

        // Prepared white-on-transparent arrow artwork from assets/.
        const auto* data = undo ? BinaryData::arrow_undo_png : BinaryData::arrow_redo_png;
        const auto dataSize = undo ? BinaryData::arrow_undo_pngSize
                                   : BinaryData::arrow_redo_pngSize;
        auto arrow = juce::ImageCache::getFromMemory (data, dataSize);

        if (arrow.isValid())
        {
            const auto iconRect = getLocalBounds().toFloat().reduced (3.0f);
            g.setOpacity (isEnabled() ? 1.0f : 0.45f);
            g.drawImage (arrow, iconRect,
                         juce::RectanglePlacement::centred
                             | juce::RectanglePlacement::onlyReduceInSize);
            g.setOpacity (1.0f);
            return;
        }

        // Vector fallback: standard 24 x 24 Lucide / Feather geometry
        // (M3 7v6h6 + big arc), rendered at 1.8 px stroke with a 6 px inset.
        juce::Path icon;

        if (undo)
        {
            icon.startNewSubPath (3.0f, 7.0f);
            icon.lineTo (3.0f, 13.0f);
            icon.lineTo (9.0f, 13.0f);

            icon.startNewSubPath (21.0f, 17.0f);
            icon.addCentredArc (12.0f, 17.0f, 9.0f, 9.0f, 0.0f, 0.0f, -2.30f, false);
            icon.lineTo (3.0f, 13.0f);
        }
        else
        {
            icon.startNewSubPath (21.0f, 7.0f);
            icon.lineTo (21.0f, 13.0f);
            icon.lineTo (15.0f, 13.0f);

            icon.startNewSubPath (3.0f, 17.0f);
            icon.addCentredArc (12.0f, 17.0f, 9.0f, 9.0f, 0.0f,
                                juce::MathConstants<float>::pi,
                                juce::MathConstants<float>::pi + 2.30f, false);
            icon.lineTo (21.0f, 13.0f);
        }

        const auto iconRect = getLocalBounds().toFloat().reduced (6.0f);
        const float iconScale = juce::jmin (iconRect.getWidth(), iconRect.getHeight()) / 24.0f;
        icon.applyTransform (juce::AffineTransform::scale (iconScale)
                                 .translated (iconRect.getX(), iconRect.getY()));

        g.strokePath (icon, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
    }
    else if (glyph == Glyph::Save)
    {
        // Prepared white floppy artwork from assets/save.png.
        auto save = juce::ImageCache::getFromMemory (BinaryData::save_png,
                                                     BinaryData::save_pngSize);
        if (save.isValid())
        {
            const auto iconRect = getLocalBounds().toFloat().reduced (1.5f);
            g.setOpacity (isEnabled() ? 1.0f : 0.45f);
            g.drawImage (save, iconRect,
                         juce::RectanglePlacement::centred
                             | juce::RectanglePlacement::onlyReduceInSize);
            g.setOpacity (1.0f);
            return;
        }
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
