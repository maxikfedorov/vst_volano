#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace volante
{

/** Eighth-note icon beside TIME; click toggles free-ms mode. */
class MusicNoteComponent final : public juce::Component,
                                 public juce::SettableTooltipClient
{
public:
    explicit MusicNoteComponent (juce::AudioProcessorValueTreeState& apvts);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void setSynced (bool shouldBeSynced);
    bool isSynced() const noexcept { return synced; }
    std::function<void (bool)> onToggle;

private:
    juce::AudioProcessorValueTreeState& state;
    bool synced = true;
    bool hovered = false;
};

} // namespace volante
