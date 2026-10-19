#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

/** Compact 2C advanced strip: Time Warp and saturation quick access. */
class AdvancedPanel final : public juce::Component
{
public:
    explicit AdvancedPanel (juce::AudioProcessorValueTreeState& apvts);

    void paint (juce::Graphics&) override;
    void resized() override;
    void setHelpMode (bool shouldHelp);

private:
    juce::Label title;
    juce::Label warpAmountLabel, warpSpeedLabel, satAsymLabel, spaceModeLabel;
    juce::Slider warpAmount, warpSpeed, satAsym;
    juce::ComboBox spaceMode;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> warpAmountAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> warpSpeedAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> satAsymAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> spaceModeAttachment;
};

} // namespace volante
