#include "dsp/EnergyGuard.h"

#include <cmath>

namespace volante
{

void EnergyGuard::prepare (double sr) noexcept
{
    sampleRate = sr > 0.0 ? sr : 48000.0;
    // 10 ms one-pole RMS window.
    rmsCoeff = (float) (1.0 - std::exp (-1.0 / (0.010 * sampleRate)));
    reset();
}

void EnergyGuard::reset() noexcept
{
    rms = 0.0f;
    reductionDb.store (0.0f, std::memory_order_relaxed);
    tripped.store (false, std::memory_order_relaxed);
}

void EnergyGuard::process (juce::AudioBuffer<float>& buffer, int numSamples) noexcept
{
    const int channels = buffer.getNumChannels();
    if (channels <= 0 || numSamples <= 0)
        return;

    bool resetNeeded = false;

    for (int i = 0; i < numSamples; ++i)
    {
        float frameEnergy = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
        {
            const float v = buffer.getSample (ch, i);
            if (! std::isfinite (v))
            {
                resetNeeded = true;
                buffer.setSample (ch, i, 0.0f);
                continue;
            }
            const float a = std::abs (v);
            frameEnergy += a * a;
        }
        frameEnergy /= (float) channels;

        rms += rmsCoeff * (frameEnergy - rms);

        float limitGain = 1.0f;
        constexpr float rmsCeiling = 1.0f; // 0 dBFS RMS
        if (rms > rmsCeiling)
        {
            limitGain = std::sqrt (rmsCeiling / rms);
            tripped.store (true, std::memory_order_relaxed);
        }

        const float reduction = limitGain < 0.9999f
            ? -20.0f * std::log10 (juce::jmax (1.0e-6f, limitGain))
            : 0.0f;
        reductionDb.store (reduction, std::memory_order_relaxed);

        for (int ch = 0; ch < channels; ++ch)
        {
            float v = buffer.getSample (ch, i) * limitGain;

            // Soft peak ceiling at +6 dBFS. Normal loop levels are far below
            // this, so the tanh never colours the musical signal.
            if (std::abs (v) > 1.0f)
                v = peakCeiling * std::tanh (v / peakCeiling);

            if (std::abs (v) < 1.0e-20f)
                v = 0.0f;

            buffer.setSample (ch, i, v);
        }
    }

    if (resetNeeded)
        rms = 0.0f;
}

} // namespace volante
