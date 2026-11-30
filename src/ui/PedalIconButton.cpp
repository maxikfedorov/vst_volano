#include "ui/PedalIconButton.h"
#include "BinaryData.h"
#include <cmath>

namespace volante
{
namespace
{
/*
    The source illustrations are 1254x1254 with a lot of transparent air.
    Squeezing the full canvas into a 34 px button left only ~20 px of actual
    pedal, so the icon turned into a noisy smear. Crop to the alpha bounds,
    fit the content into a 64 px cache with padding, and only then draw it.
*/
juce::Image makeCachedIcon (const void* data, size_t size, int target = 64)
{
    auto source = juce::ImageCache::getFromMemory (data, (int) size);
    if (! source.isValid())
        return {};

    const juce::Image::BitmapData pixels (source, juce::Image::BitmapData::readOnly);
    int minX = source.getWidth(), minY = source.getHeight(), maxX = -1, maxY = -1;
    for (int y = 0; y < source.getHeight(); ++y)
        for (int x = 0; x < source.getWidth(); ++x)
        {
            if (pixels.getPixelColour (x, y).getAlpha() > 8)
            {
                minX = juce::jmin (minX, x);
                minY = juce::jmin (minY, y);
                maxX = juce::jmax (maxX, x);
                maxY = juce::jmax (maxY, y);
            }
        }

    if (maxX < minX || maxY < minY)
        return {};

    auto cropped = source.getClippedImage ({ minX, minY, maxX - minX + 1, maxY - minY + 1 });
    juce::Image result (juce::Image::ARGB, target, target, true);
    juce::Graphics g (result);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    const float inner = (float) target - 6.0f;
    const float scale = juce::jmin (inner / (float) cropped.getWidth(),
                                    inner / (float) cropped.getHeight());
    const float w = (float) cropped.getWidth() * scale;
    const float h = (float) cropped.getHeight() * scale;
    g.drawImage (cropped, juce::Rectangle<float> (w, h).withCentre (
        { (float) target * 0.5f, (float) target * 0.5f }),
        juce::RectanglePlacement::centred, false);
    return result;
}
} // namespace

PedalIconButton::PedalIconButton()
    : juce::Button ("Advanced Mode")
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("ADVANCED MODE\nOpens the four-tab deep editing drawer.");

    normalIcon = makeCachedIcon (BinaryData::pedal_icon_png,
                                 (size_t) BinaryData::pedal_icon_pngSize);
    advancedIcon = makeCachedIcon (BinaryData::pedal_icon_adv_png,
                                   (size_t) BinaryData::pedal_icon_adv_pngSize);
}

void PedalIconButton::setAdvanced (bool shouldBeAdvanced, bool animate)
{
    if (advanced == shouldBeAdvanced && (animate || morph == (shouldBeAdvanced ? 1.0f : 0.0f)))
        return;

    advanced = shouldBeAdvanced;
    morphStart = morph;
    morphTarget = advanced ? 1.0f : 0.0f;
    morphStartMs = juce::Time::getMillisecondCounterHiRes();

    if (! animate)
    {
        morph = morphTarget;
        stopTimer();
        repaint();
        return;
    }

    startTimerHz (60);
    repaint();
}

void PedalIconButton::timerCallback()
{
    const double elapsed = juce::Time::getMillisecondCounterHiRes() - morphStartMs;
    const float t = juce::jlimit (0.0f, 1.0f, (float) (elapsed / 180.0));
    const float eased = 1.0f - std::pow (1.0f - t, 3.0f);
    morph = morphStart + (morphTarget - morphStart) * eased;

    if (t >= 1.0f)
    {
        morph = morphTarget;
        stopTimer();
    }
    repaint();
}

void PedalIconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto bounds = getLocalBounds().toFloat();
    auto plate = bounds.reduced (0.5f);

    g.setColour (juce::Colour (0xff171c21).withAlpha (down ? 0.98f : 0.86f));
    g.fillRoundedRectangle (plate, 6.0f);
    g.setColour (advanced ? juce::Colour (0xff89bce6).withAlpha (0.85f)
                          : juce::Colour (0xff3a4249).withAlpha (highlighted ? 0.95f : 0.72f));
    g.drawRoundedRectangle (plate, 6.0f, 1.0f);

    if (advanced)
    {
        g.setColour (juce::Colour (0xff5fa9e6).withAlpha (0.16f));
        g.fillRoundedRectangle (plate.expanded (2.0f), 8.0f);
    }

    auto imageArea = bounds.reduced (4.0f, 3.0f);
    const float zoomNormal = 1.0f - 0.07f * morph;
    const float zoomAdvanced = 0.93f + 0.07f * morph;

    if (normalIcon.isValid() && morph < 0.999f)
    {
        g.setOpacity ((1.0f - morph) * (highlighted ? 1.0f : 0.92f));
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (normalIcon,
                     imageArea.withSizeKeepingCentre (imageArea.getWidth() * zoomNormal,
                                                      imageArea.getHeight() * zoomNormal),
                     juce::RectanglePlacement::centred, false);
    }
    if (advancedIcon.isValid() && morph > 0.001f)
    {
        g.setOpacity (morph);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (advancedIcon,
                     imageArea.withSizeKeepingCentre (imageArea.getWidth() * zoomAdvanced,
                                                      imageArea.getHeight() * zoomAdvanced),
                     juce::RectanglePlacement::centred, false);
    }
    g.setOpacity (1.0f);
}

} // namespace volante
