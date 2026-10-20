#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

/**
    Compact signal-response miniature for the Advanced Drawer.

    It does not touch the audio thread: a 30 Hz timer reads the APVTS values
    and renders a short synthetic waveform whose shape, wobble, head comb or
    space tail responds immediately to the visible knobs.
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
