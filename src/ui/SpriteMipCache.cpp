#include "ui/SpriteMipCache.h"
#include "BinaryData.h"

#include <algorithm>

namespace volante
{

SpriteMipCache& SpriteMipCache::getInstance()
{
    static SpriteMipCache cache;
    return cache;
}

void SpriteMipCache::ensureBuilt()
{
    if (built)
        return;

    source = juce::ImageCache::getFromMemory (BinaryData::knob_clean_png,
                                               BinaryData::knob_clean_pngSize);
    if (! source.isValid())
    {
        built = true;
        return;
    }

    for (size_t i = 0; i < cachedSizes.size(); ++i)
        levels[i] = progressiveDownscale (source, cachedSizes[i]);

    built = true;
}

juce::Image SpriteMipCache::progressiveDownscale (const juce::Image& src, int target)
{
    if (! src.isValid() || target <= 0)
        return {};

    juce::Image current = src;
    int size = src.getWidth();

    while (size / 2 >= target)
    {
        const int nextSize = size / 2;
        juce::Image next (juce::Image::ARGB, nextSize, nextSize, true);
        {
            juce::Graphics g (next);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (current, 0, 0, nextSize, nextSize,
                         0, 0, current.getWidth(), current.getHeight());
        }
        current = next;
        size = nextSize;
    }

    if (size != target)
    {
        juce::Image next (juce::Image::ARGB, target, target, true);
        {
            juce::Graphics g (next);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (current, 0, 0, target, target,
                         0, 0, current.getWidth(), current.getHeight());
        }
        current = next;
    }

    return current;
}

juce::Image SpriteMipCache::getKnobImageForSize (float targetPx)
{
    ensureBuilt();

    if (! levels[0].isValid())
        return source;

    // Choose the smallest level that is at least the physical target. The
    // final draw therefore downsamples by roughly 1.0..1.5x, never 8x.
    for (const auto& level : levels)
        if ((float) level.getWidth() >= targetPx)
            return level;

    return levels.back();
}

void SpriteMipCache::ensureSwitchesBuilt()
{
    if (switchesBuilt)
        return;

    switchDownSource = juce::ImageCache::getFromMemory (BinaryData::switch_down_clean_png,
                                                        BinaryData::switch_down_clean_pngSize);
    switchMidSource = juce::ImageCache::getFromMemory (BinaryData::switch_mid_clean_png,
                                                       BinaryData::switch_mid_clean_pngSize);

    if (switchDownSource.isValid())
        for (size_t i = 0; i < switchCachedSizes.size(); ++i)
            switchDownLevels[i] = progressiveDownscale (switchDownSource, switchCachedSizes[i]);

    if (switchMidSource.isValid())
        for (size_t i = 0; i < switchCachedSizes.size(); ++i)
            switchMidLevels[i] = progressiveDownscale (switchMidSource, switchCachedSizes[i]);

    switchesBuilt = true;
}

juce::Image SpriteMipCache::getSwitchImageForSize (float targetPx, bool mid)
{
    ensureSwitchesBuilt();

    const auto& levelsToUse = mid ? switchMidLevels : switchDownLevels;
    if (! levelsToUse[0].isValid())
        return mid ? switchMidSource : switchDownSource;

    for (const auto& level : levelsToUse)
        if ((float) level.getWidth() >= targetPx)
            return level;

    return levelsToUse.back();
}

} // namespace volante
