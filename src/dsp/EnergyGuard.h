#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>

namespace volante
{

/**
    Emergency feedback-loop guard.

    Tracks a 10 ms RMS window and applies a gentle gain reduction once the loop
    exceeds 0 dBFS RMS, with a hard peak ceiling at +6 dBFS. Non-finite values
    reset the guard state and are replaced by silence. Denormals are flushed.
    The class is allocation-free and safe to call from the audio thread.
*/
class EnergyGuard
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void process (juce::AudioBuffer<float>& buffer, int numSamples) noexcept;

    float getRms() const noexcept { return rms; }
    float getReductionDb() const noexcept { return reductionDb.load (std::memory_order_relaxed); }
    bool hasTripped() const noexcept { return tripped.load (std::memory_order_relaxed); }

    static constexpr float peakCeiling = 1.9952623f; // +6 dBFS

private:
    double sampleRate = 48000.0;
    float rmsCoeff = 0.002f;
    float rms = 0.0f;
    std::atomic<float> reductionDb { 0.0f };
    std::atomic<bool> tripped { false };
};

} // namespace volante
