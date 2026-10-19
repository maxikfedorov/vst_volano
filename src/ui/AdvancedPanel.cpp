#include "ui/AdvancedPanel.h"
#include "processor/ParameterIDs.h"

namespace volante
{

AdvancedPanel::AdvancedPanel (juce::AudioProcessorValueTreeState& apvts)
{
    title.setText ("ADVANCED  /  TIME WARP + SATURATION", juce::dontSendNotification);
    title.setFont (juce::Font (12.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, juce::Colour (0xffa9e36b));
    addAndMakeVisible (title);

    auto configureLabel = [this] (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (juce::Font (10.0f, juce::Font::bold));
        label.setColour (juce::Label::textColourId, juce::Colour (0xffc8c2b3));
        addAndMakeVisible (label);
    };

    configureLabel (warpAmountLabel, "WARP AMOUNT");
    configureLabel (warpSpeedLabel, "WARP SPEED");
    configureLabel (satAsymLabel, "SAT ASYMMETRY");
    configureLabel (spaceModeLabel, "SPACE MODE");

    auto configureSlider = [this] (juce::Slider& slider)
    {
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 18);
        slider.setColour (juce::Slider::trackColourId, juce::Colour (0xffa9e36b));
        slider.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff2b3037));
        slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffe8e3d6));
        slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff171a1e));
        addAndMakeVisible (slider);
    };

    configureSlider (warpAmount);
    configureSlider (warpSpeed);
    configureSlider (satAsym);

    warpAmountAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, params::P_WARP_AMOUNT, warpAmount);
    warpSpeedAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, params::P_WARP_SPEED, warpSpeed);
    satAsymAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, params::ADV_SAT_ASYM, satAsym);

    spaceMode.addItemList ({ "Warm Cloud", "Timeline Smear", "Dark Sub-Shimmer" }, 1);
    spaceMode.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff171a1e));
    addAndMakeVisible (spaceMode);
    spaceModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        apvts, params::ADV_SPACE_MODE, spaceMode);
}

void AdvancedPanel::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    title.setBounds (area.removeFromTop (18));

    const int gap = 10;
    const int cell = juce::jmax (60, (area.getWidth() - gap * 3) / 4);
    auto row = area.removeFromTop (area.getHeight());

    auto place = [&row, cell, gap] (juce::Label& label, juce::Component& control)
    {
        auto c = row.removeFromLeft (cell);
        label.setBounds (c.removeFromTop (14));
        control.setBounds (c.reduced (0, 2));
        row.removeFromLeft (gap);
    };

    place (warpAmountLabel, warpAmount);
    place (warpSpeedLabel, warpSpeed);
    place (satAsymLabel, satAsym);

    auto c = row.removeFromLeft (cell);
    spaceModeLabel.setBounds (c.removeFromTop (14));
    spaceMode.setBounds (c.reduced (0, 2));
}

void AdvancedPanel::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (0xee14171b));
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (juce::Colour (0xff3b4148));
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);
    g.setColour (juce::Colour (0xffa9e36b).withAlpha (0.45f));
    g.fillRect (12.0f, 7.0f, 42.0f, 2.0f);
}

void AdvancedPanel::setHelpMode (bool shouldHelp)
{
    auto text = [shouldHelp] (const juce::String& value)
    {
        return shouldHelp ? value : juce::String();
    };

    warpAmount.setTooltip (text ("WARP AMOUNT - Whammy Depth\nSets the maximum time dive/pull from 15 to 80 ms.\nDouble-click: Reset | Alt+Drag: Fine Tune"));
    warpSpeed.setTooltip (text ("WARP SPEED - Drift Rate\nControls the slow auto-warp LFO from 0.05 to 2 Hz."));
    satAsym.setTooltip (text ("SAT ASYMMETRY - Even Harmonics\nAdds 2f/4f warmth to the magnetic record stage."));
    spaceMode.setTooltip (text ("SPACE MODE - Diffusion Character\nWarm Cloud, Timeline Smear or Dark Sub-Shimmer."));
}

} // namespace volante
