#include "dsp/HeadMatrix.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>

namespace volante
{

std::array<float, HeadMatrix::numHeads> HeadMatrix::ratiosForSpacing (float spacing) noexcept
{
    const float s = std::clamp (spacing, 0.0f, 3.0f);
    const int i0 = std::clamp ((int) std::floor (s), 0, 2);
    const int i1 = std::min (i0 + 1, 3);
    const float f = s - (float) i0;

    std::array<float, numHeads> result {};
    for (int h = 0; h < numHeads; ++h)
        result[(size_t) h] = canonicalRatios[i0][h] * (1.0f - f) + canonicalRatios[i1][h] * f;

    return result;
}

float HeadMatrix::speedScaleFor (int speed) noexcept
{
    switch (speed)
    {
        case 0:  return 2.0f;   // Half speed -> twice the delay time.
        case 2:  return 0.5f;   // Double speed -> half the delay time.
        default: return 1.0f;   // Normal.
    }
}

std::array<float, 2> HeadMatrix::constantPowerPan (float pan) noexcept
{
    const float p = std::clamp (pan, -1.0f, 1.0f);
    const float angle = (p + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    return { std::cos (angle), std::sin (angle) };
}

void HeadMatrix::setSpacing (float spacing) noexcept
{
    spacingValue = std::clamp (spacing, 0.0f, 3.0f);
    ratios = ratiosForSpacing (spacingValue);
}

void HeadMatrix::setSpeed (int speed) noexcept
{
    speedValue = std::clamp (speed, 0, 2);
    speedScale = speedScaleFor (speedValue);
}

} // namespace volante
