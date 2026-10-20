#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

/** Time Warp icon on the pedal, left of the printed TIME label. It is the
    symmetric twin of the music-note Sync icon: bright when P_WARP_ON is true,
    a 28 % silhouette when off. */
class TimeWarpComponent final : public juce::Component,
                                public juce::SettableTooltipClient,
                                private juce::Timer
{
public:
    explicit TimeWarpComponent (juce::AudioProcessorValueTreeState& apvts);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void setOn (bool shouldBeOn);
    bool isOn() const noexcept { return on; }

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& state;
    bool on = false;
    bool hovered = false;
};

} // namespace volante
