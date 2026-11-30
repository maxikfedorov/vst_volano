#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

/**
    Iteration 6 triple-state Ping-Pong button (assets/ppong.png).

    Off        - 28 % opaque white silhouette, normal head panning.
    R-L-R-L    - 100 % opaque white.
    L-R-L-R    - 100 % opaque sky blue (#89BCE6), mirrored panning.

    The component only owns the parameter value. The actual pan crossfade is
    smoothed inside VolanteEngine, so clicking during playback is clickless.
*/
class PingPongComponent final : public juce::Component,
                                public juce::SettableTooltipClient
{
public:
    explicit PingPongComponent (juce::AudioProcessorValueTreeState& apvts);
    ~PingPongComponent() override = default;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    int getMode() const;

private:
    juce::AudioProcessorValueTreeState& state;
    juce::Image icon;
    juce::Image tinted;
    bool hovered = false;
    std::unique_ptr<juce::ParameterAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PingPongComponent)
};

} // namespace volante
