#pragma once

#include "dsp/ISaturationModule.h"

namespace volante
{

/**
    12 dB/oct loop-conditioning filters.

    P_LOW_CUT  : HPF 20 .. 380 Hz (exponential), Q = 0.707
    P_WEAR     : LPF 14 kHz .. 1.2 kHz (exponential), Q = 0.85 .. 0.92
                 multiplied by the speed factor (Half 0.65x, Norm 1.0x, Double 1.35x)

    These filters sit inside the record/feedback loop, so every repeat is
    progressively darker and thinner. A 24 dB/oct slope would compound to
    96 dB/oct by the fourth repeat and choke the tail, hence the deliberate
    12 dB/oct choice plus a gentle magnetic-head resonance.
*/
class LoopFilters
{
public:
    void prepare (const ProcessContext& context);
    void reset();
    void setParameters (float lowCut, float wear, int speed);
    void process (juce::dsp::AudioBlock<float>& block);

    static float lowCutHz (float lowCut) noexcept;
    static float wearHz (float wear, int speed) noexcept;

private:
    ProcessContext ctx;
    juce::dsp::StateVariableTPTFilter<float> highPass;
    juce::dsp::StateVariableTPTFilter<float> lowPass;
    bool bypass = false;
};

} // namespace volante
