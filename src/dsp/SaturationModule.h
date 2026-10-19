#pragma once

#include "dsp/ISaturationModule.h"

#include <array>
#include <memory>

namespace volante
{

/**
    Iteration 2B drive stage.

        optional 2x/4x/8x oversampling
        -> Pre-Tight HPF
        -> asymmetric soft waveshaper (even harmonics)
        -> DC blocker
        -> Post Sub-Bump peaking EQ at 75 Hz
        -> Fizz Tame LPF

    P_TYPE changes the character:
        Studio: bias 0.18, wide band, smooth low end
        Drum:   bias 0.38, mid focus, early soft compression
        Tape:   bias 0.25, +3.5 dB head bump, softer top

    Deep Giles-Atherton hysteresis and the three ADV_SAT_TOPOLOGY models are
    deliberately left for iteration 3.
*/
class SaturationModule final : public ISaturationModule
{
public:
    void prepare (const ProcessContext& context) override;
    void reset() override;
    void setOversamplingFactor (int factor) override;
    void process (juce::dsp::AudioBlock<float>& block, const SatParams& params) override;
    int getLatencySamples() const noexcept override;

    int getOversamplingFactor() const noexcept { return requestedFactor; }

private:
    static constexpr int maxChannels = 2;

    void processBaseRate (juce::dsp::AudioBlock<float>& block, const SatParams& params);
    void processShaper (juce::dsp::AudioBlock<float>& block, const SatParams& params, double sr);
    void updateFilters (const SatParams& params);
    void processPostFilters (juce::dsp::AudioBlock<float>& block);

    ProcessContext ctx;
    int requestedFactor = 4;
    bool prepared = false;

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> oversamplers;

    juce::dsp::StateVariableTPTFilter<float> preTight;
    juce::dsp::StateVariableTPTFilter<float> fizz;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> postBump;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> midFocus;

    std::array<float, maxChannels> dcX1 {};
    std::array<float, maxChannels> dcY1 {};
    float dcCoeff = 0.999f;

    float cachedPreTightHz = -1.0f;
    float cachedFizzHz = -1.0f;
    float cachedBumpDb = -999.0f;
    int cachedType = -1;
};

} // namespace volante
