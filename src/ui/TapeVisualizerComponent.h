#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace volante
{

class VolanteAudioProcessor;

/**
    Compact tape-transport visualiser: four glowing head pins whose x position
    follows the real head delay, a wavy tape line driven by Wow/Flutter and a
    moving splice marker. It reads only atomics / cheap snapshots from the
    audio thread and repaints at 30 Hz.
*/
class TapeVisualizerComponent final : public juce::Component,
                                      private juce::Timer
{
public:
    explicit TapeVisualizerComponent (VolanteAudioProcessor&);
    ~TapeVisualizerComponent() override = default;

    void paint (juce::Graphics&) override;
    void visibilityChanged() override;

    void setDemoMode (bool shouldUseDemo, float level = 0.65f);
    void setOpenForTest (bool open) { setVisible (open); }

private:
    void timerCallback() override;

    VolanteAudioProcessor& processor;
    std::array<float, 4> levels { 0.0f, 0.0f, 0.0f, 0.0f };
    std::array<float, 4> delays { 25.0f, 50.0f, 75.0f, 100.0f };
    float splice = 0.0f;
    float phase = 0.0f;
    bool demo = false;
    float demoLevel = 0.65f;
};

} // namespace volante
