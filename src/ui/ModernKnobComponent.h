#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

/** Modern vector knob with a glowing value arc, used by the Advanced Drawer. */
class ModernKnobComponent final : public juce::Slider
{
public:
    ModernKnobComponent (juce::AudioProcessorValueTreeState& apvts,
                         const juce::String& parameterID,
                         const juce::String& displayName,
                         const juce::String& suffix = {},
                         bool compact = false);

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void setValueFormatter (std::function<juce::String (double)> formatter)
    {
        textFromValueFunction = std::move (formatter);
        repaint();
    }

    void setCompact (bool shouldBeCompact) { compact = shouldBeCompact; repaint(); }
    void setDisplayName (juce::String n) { displayName = std::move (n); repaint(); }
    juce::String getControlId() const { return controlId; }

    /** Rebind to another APVTS parameter (used for Hz <-> note division). */
    void rebindTo (const juce::String& parameterID,
                   const juce::String& newSuffix,
                   std::function<juce::String (double)> formatter);

private:
    juce::AudioProcessorValueTreeState& state;
    juce::String displayName;
    juce::String controlId;
    juce::String suffix;
    bool compact = false;
    bool hovered = false;
    std::function<juce::String (double)> textFromValueFunction;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModernKnobComponent)
};

} // namespace volante
