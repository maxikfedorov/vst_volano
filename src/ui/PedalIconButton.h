#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

/** Pedal icon button with a 180 ms normal <-> advanced cross-morph. */
class PedalIconButton final : public juce::Button,
                              private juce::Timer
{
public:
    PedalIconButton();

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

    void setAdvanced (bool shouldBeAdvanced, bool animate = true);
    bool isAdvanced() const noexcept { return advanced; }

private:
    void timerCallback() override;

    juce::Image normalIcon;
    juce::Image advancedIcon;
    bool advanced = false;
    float morph = 0.0f;
    float morphStart = 0.0f;
    float morphTarget = 0.0f;
    double morphStartMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalIconButton)
};

} // namespace volante
