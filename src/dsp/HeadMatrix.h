#pragma once

#include <array>

namespace volante
{

/**
    Canonical 4-head spacing geometry, speed scaling and constant-power panning.

    Spacing is continuous in the host (0..3). Values between the canonical
    tables are linearly morphed, which keeps the head ratios monotonic and
    avoids jumps when the UI knob crosses a grid boundary.
*/
class HeadMatrix
{
public:
    static constexpr int numHeads = 4;

    // 0 = Even, 1 = Triplet, 2 = Golden, 3 = Silver.
    static constexpr float canonicalRatios[4][4] =
    {
        { 0.250000f, 0.500000f, 0.750000f, 1.000000f },
        { 0.333333f, 0.500000f, 0.666667f, 1.000000f },
        { 0.236068f, 0.381966f, 0.618034f, 1.000000f },
        { 0.292893f, 0.414214f, 0.707107f, 1.000000f }
    };

    static std::array<float, numHeads> ratiosForSpacing (float spacing) noexcept;
    static float speedScaleFor (int speed) noexcept;

    /** Constant-power pan: returns { left, right }, centre = -3 dB per side. */
    static std::array<float, 2> constantPowerPan (float pan) noexcept;

    void setSpacing (float spacing) noexcept;
    void setSpeed (int speed) noexcept;

    const std::array<float, numHeads>& getRatios() const noexcept { return ratios; }
    float getSpeedScale() const noexcept { return speedScale; }
    float getSpacing() const noexcept { return spacingValue; }
    int getSpeed() const noexcept { return speedValue; }

private:
    std::array<float, numHeads> ratios { 0.25f, 0.5f, 0.75f, 1.0f };
    float spacingValue = 0.0f;
    int speedValue = 1;
    float speedScale = 1.0f;
};

} // namespace volante
