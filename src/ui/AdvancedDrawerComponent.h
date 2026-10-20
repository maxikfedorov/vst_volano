#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>
#include <vector>

#include "ui/WaveformPreviewComponent.h"
#include "ui/ModernKnobComponent.h"

namespace volante
{

/**
    Iteration 5 Advanced Drawer.

    Four vertically stacked category tabs and a modern vector control surface.
    The component animates its own Y position at 60 Hz with a cubic ease so the
    top edge lands exactly below the pedal's black face plate.
*/
class AdvancedDrawerComponent final : public juce::Component,
                                      private juce::Timer
{
public:
    explicit AdvancedDrawerComponent (juce::AudioProcessorValueTreeState& apvts);
    ~AdvancedDrawerComponent() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void setClosedTop (int y) { closedTop = y; if (progress <= 0.0f) setBounds (0, getParentHeight(), 870, drawerHeight()); }
    void setOpen (bool shouldOpen, bool animate = true);
    void setOpenImmediate (bool shouldOpen, int tab);
    bool isOpen() const noexcept { return open; }
    int getSelectedTab() const noexcept { return selectedTab; }
    float getProgress() const noexcept { return progress; }
    int getClosedTop() const noexcept { return closedTop; }

    void setTab (int index);
    void setHelpMode (bool shouldHelp);
    void setTabForTest (int index) { setTab (index); }

    std::function<void (int, float)> onStateChanged;

    static constexpr int numTabs = 4;
    static constexpr std::array<const char*, numTabs> tabNames {
        "DRIVE & FAT", "TAPE & WOW", "HEAD MATRIX", "SPACE & TIME"
    };

private:
    void timerCallback() override;
    void buildPages();
    void updateAnimationBounds();
    void updateWarpSpeedBinding (bool tempoSynced);
    int drawerHeight() const noexcept { return juce::jmax (120, 637 - closedTop); }

    juce::AudioProcessorValueTreeState& state;
    std::array<juce::TextButton, numTabs> tabs;
    juce::OwnedArray<juce::Component> pages;
    std::unique_ptr<WaveformPreviewComponent> preview;
    ModernKnobComponent* warpSpeedKnob = nullptr;
    std::unique_ptr<juce::ParameterAttachment> tempoSyncAttachment;
    std::vector<std::pair<juce::Component*, juce::String>> helpEntries;

    int selectedTab = 0;
    int closedTop = 358;
    bool open = false;
    bool visibleProgress = false;
    float progress = 0.0f;
    float animStartProgress = 0.0f;
    float animPhase = 0.0f;
    bool animating = false;
    double lastTickMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdvancedDrawerComponent)
};

} // namespace volante
