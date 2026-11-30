#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace volante
{

/**
    Iteration 5b engineering miniature for the Advanced Drawer.

    Each tab is drawn in its own physical coordinate system on a translucent
    blueprint grid:
      1) amplitude vs phase/time  - a running sine with the real shaper;
      2) pitch/HF vs tape time    - wow/flutter spring, dropouts, L/R azimuth;
      3) decay/pitch vs echo tail - impulse cloud, ducking and time warp.

    Iteration 6 removed the HEAD MATRIX tab, so there are exactly three plots.

    It never touches the audio thread: a 40 Hz timer only advances a visual
    phase and repaints from the APVTS atomics.
*/
class WaveformPreviewComponent final : public juce::Component,
                                       private juce::Timer
{
public:
    explicit WaveformPreviewComponent (juce::AudioProcessorValueTreeState& apvts);

    void paint (juce::Graphics&) override;
    void visibilityChanged() override;
    void setTab (int index);

private:
    void timerCallback() override;
    float value (const char* id, float fallback = 0.0f) const;
    int valueInt (const char* id, int fallback = 0) const;

    juce::AudioProcessorValueTreeState& state;
    int tab = 0;
    double phase = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformPreviewComponent)
};

} // namespace volante
