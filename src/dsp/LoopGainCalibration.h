#pragma once

namespace volante
{

/**
    Iteration 7 feedback topology.

    The previous design fed the head signal through the non-linear record
    shaper on every pass. Its small-signal gain collapsed with REC LEVEL and
    the loop lost 20-30 dB per repeat. The record chain now saturates the
    input once, and the feedback is injected AFTER the shaper with this fixed
    loop gain:

        1 kHz / -30 dBFS small-signal loop gain = 0.96 (-0.35 dB)
        independent of P_TYPE, P_REC_LVL and P_SPRING.

    REPEATS therefore behaves like a real tape feedback control:
        65 %  -> 0.624 per pass  (measured 0.624 in all three topologies)
        95 %  -> 0.912 per pass  (long, decaying tail)
        115 % -> 1.104 per pass, softly limited into stable warm bloom.

    A post-saturation injection also keeps the delay ring at a sane level, so
    EnergyGuard no longer has to catch a hot feedback signal every block.
*/
struct LoopGainCalibration
{
    static constexpr float target = 0.96f;
};

} // namespace volante
