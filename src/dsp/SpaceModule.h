#pragma once

#include "dsp/ISpaceModule.h"

#include <array>

namespace volante
{

/**
    Stereo Warm Cloud diffuser for P_SPRING.

    Four serial Schroeder all-passes per channel feed a cross-feedback stereo
    pair with a dark one-pole damping filter (~3.5 kHz) and slow delay
    modulation. The result is a soft, ambient cloud rather than a metallic
    reverb. ADV_SMEAR increases diffusion; ADV_DUCKING attenuates the tail
    while the dry input is loud.

    Mode 0 is the production Warm Cloud. Modes 1/2 are darker/longer variants
    and will be refined into Timeline Smear / Sub-Shimmer in iteration 4.
*/
class SpaceModule final : public ISpaceModule
{
public:
    void prepare (const ProcessContext& context) override;
    void reset() override;
    void setMode (int mode) override;
    void process (juce::dsp::AudioBlock<float>& wet,
                  const juce::dsp::AudioBlock<const float>& dry,
                  float amount01, float smear01, float ducking01) override;

private:
    static constexpr int numAllPasses = 4;
    static constexpr int maxChannels = 2;

    ProcessContext ctx;
    int currentMode = 0;

    std::array<juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear>,
               numAllPasses> allPasses;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> crossDelay;

    std::array<float, maxChannels> dampState {};
    float dampCoeff = 0.2f;
    double modPhase = 0.0;

    juce::SmoothedValue<float> amountSmoothed;
    juce::SmoothedValue<float> smearSmoothed;
    juce::SmoothedValue<float> duckingSmoothed;
    float envelope = 0.0f;
    float attackCoeff = 0.01f;
    float releaseCoeff = 0.0005f;
};

} // namespace volante
