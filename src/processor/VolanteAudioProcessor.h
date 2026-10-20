#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "dsp/VolanteEngine.h"

namespace volante
{

class VolanteAudioProcessorEditor;

class VolanteAudioProcessor final : public juce::AudioProcessor
{
public:
    VolanteAudioProcessor();
    ~VolanteAudioProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VolanteClone"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts; }
    const juce::AudioProcessorValueTreeState& getApvts() const noexcept { return apvts; }
    juce::UndoManager& getUndoManager() noexcept { return undoManager; }

    ParameterSnapshot readParameterSnapshot() const;
    float getParameterValue (const char* id) const;

    float getInputMeterDb() const noexcept { return inputMeterDb.load (std::memory_order_relaxed); }
    float getOutputMeterDb() const noexcept { return outputMeterDb.load (std::memory_order_relaxed); }
    float getInputRmsDb() const noexcept { return inputRmsDb.load (std::memory_order_relaxed); }
    float getOutputRmsDb() const noexcept { return outputRmsDb.load (std::memory_order_relaxed); }

    const VolanteEngine& getEngine() const noexcept { return engine; }
    VolanteEngine& getEngine() noexcept { return engine; }

private:
    void updateMeter (float blockPeak, float blockRms, bool output);

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    VolanteEngine engine;

    std::atomic<float> inputMeterDb { -100.0f };
    std::atomic<float> outputMeterDb { -100.0f };
    std::atomic<float> inputRmsDb { -100.0f };
    std::atomic<float> outputRmsDb { -100.0f };
    float inputPeakEnv = 0.0f;
    float outputPeakEnv = 0.0f;
    float inputRmsEnv = 0.0f;
    float outputRmsEnv = 0.0f;
    float meterAttackCoeff = 0.01f;
    float meterReleaseCoeff = 0.0001f;
    float meterRmsCoeff = 0.0001f;
    double currentSampleRate = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VolanteAudioProcessor)
};

} // namespace volante
