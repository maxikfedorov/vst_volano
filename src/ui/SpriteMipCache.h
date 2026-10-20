#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace volante
{

/**
    Progressive mip cache for the 1024x1024 knob sprite.

    The cache is built once on the message thread. Each level is produced by
    repeated half-size high-quality reductions, so drawing a knob at 80-130 px
    never resamples the full-size bitmap inside paint().
*/
class SpriteMipCache
{
public:
    static SpriteMipCache& getInstance();

    /** Returns the smallest pre-reduced image that is at least targetPx. */
    juce::Image getKnobImageForSize (float targetPx);

    static constexpr std::array<int, 4> cachedSizes { 128, 160, 192, 256 };

private:
    SpriteMipCache() = default;

    void ensureBuilt();
    static juce::Image progressiveDownscale (const juce::Image& source, int target);

    bool built = false;
    juce::Image source;
    std::array<juce::Image, 4> levels;
};

} // namespace volante
