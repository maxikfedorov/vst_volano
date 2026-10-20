#include "ui/ToggleComponent.h"
#include "processor/ParameterIDs.h"
#include "BinaryData.h"

namespace volante
{
namespace
{
/** Maps a parameter choice index to the photographed lever position
    (0 = down, 1 = mid, 2 = up), following the printed v3 artwork labels.

    TYPE labels top-to-bottom: drum / tape / studio
    P_TYPE choices:  0 = Studio, 1 = Drum, 2 = Tape
    -> Studio = down, Drum = up, Tape = mid

    SPEED labels top-to-bottom: half / normal / double
    P_SPEED choices: 0 = Half, 1 = Norm, 2 = Double
    -> Half = up, Norm = mid, Double = down
*/
int spritePositionForChoice (const juce::String& controlId, int value)
{
    static constexpr int typeMap[3]  = { 0, 2, 1 };
    static constexpr int speedMap[3] = { 2, 1, 0 };

    const int index = juce::jlimit (0, 2, value);
    if (controlId == params::P_TYPE)  return typeMap[index];
    if (controlId == params::P_SPEED) return speedMap[index];
    return index;
}
}

ToggleComponent::ToggleComponent (juce::AudioProcessorValueTreeState& apvts,
                                  const juce::String& parameterID,
                                  const juce::String& displayName,
                                  const juce::StringArray& choices)
    : name (displayName), controlId (parameterID), labels (choices)
{
    addAndMakeVisible (valueSlider);
    valueSlider.setSliderStyle (juce::Slider::LinearBar);
    valueSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    valueSlider.setRange (0.0, (double) juce::jmax (1, labels.size() - 1), 1.0);
    valueSlider.setInterceptsMouseClicks (false, false);
    valueSlider.setVisible (false);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, parameterID, valueSlider);

    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setPaintingIsUnclipped (true);
}

void ToggleComponent::resized()
{
    valueSlider.setBounds (getLocalBounds());
}

void ToggleComponent::mouseDown (const juce::MouseEvent& e)
{
    pressed = true;
    repaint();
    const int count = juce::jmax (1, labels.size());
    int next = (int) std::lround (valueSlider.getValue()) + 1;
    if (e.mods.isRightButtonDown() || e.mods.isShiftDown())
        next -= 2;
    next = (next % count + count) % count;
    valueSlider.setValue ((double) next, juce::sendNotificationSync);
}

void ToggleComponent::mouseUp (const juce::MouseEvent&)
{
    pressed = false;
    repaint();
}

void ToggleComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const int value = juce::jlimit (0, juce::jmax (0, labels.size() - 1),
                                    (int) std::lround (valueSlider.getValue()));
    const int position = spritePositionForChoice (controlId, value);

    const auto* data = position <= 0 ? BinaryData::switch_down_clean_png
                     : position == 1 ? BinaryData::switch_mid_clean_png
                                     : BinaryData::switch_up_clean_png;
    const auto size = position <= 0 ? BinaryData::switch_down_clean_pngSize
                     : position == 1 ? BinaryData::switch_mid_clean_pngSize
                                     : BinaryData::switch_up_clean_pngSize;

    auto image = juce::ImageCache::getFromMemory (data, size);
    if (image.isValid())
    {
        // The prepared sprites share the same base centre (384, 384) and the
        // same normalised base diameter. The component is square and its centre
        // is the mounting ring centre, so the hex nut stays motionless while
        // only the lever changes position.
        g.setOpacity (pressed ? 0.94f : 1.0f);
        g.drawImage (image, bounds, juce::RectanglePlacement::stretchToFit);
        g.setOpacity (1.0f);
    }
}

} // namespace volante
