#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

#include "ui/LayoutManager.h"
#include "ui/KnobComponent.h"
#include "ui/ToggleComponent.h"
#include "ui/HeadButtonComponent.h"
#include "ui/FootswitchComponent.h"
#include "ui/LedComponent.h"
#include "ui/MusicNoteComponent.h"
#include "ui/TimeWarpComponent.h"
#include "ui/PingPongComponent.h"

namespace volante
{

class VolanteAudioProcessor;

/**
    Draws the cropped pedal photograph and hosts all interactive controls.

    The canvas paints the pedal artwork and hosts the live controls. Layout
    coordinates are locked for v1.1; the F12 editor has been removed.
*/
class PedalCanvas final : public juce::Component,
                          private juce::Timer
{
public:
    PedalCanvas (VolanteAudioProcessor&, LayoutManager&);
    ~PedalCanvas() override = default;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    void setHelpMode (bool shouldHelp);
    void setTempoSync (bool sync);
    KnobComponent* getKnob (const juce::String& id) const;
    void refreshLayout();
    void updateTapLeds();
    void setTapLed (bool shouldBeOn);
    void setAllLedsForTest (bool shouldBeOn);
    void setKnobShadowForTest (bool shouldBeVisible);
    void setShowcaseBackground (juce::Colour colour);

    /** Iteration 5 Advanced Drawer spotlight + lasso overlay. */
    void setAdvancedHighlight (const juce::StringArray& controlIds,
                               float strength,
                               juce::Point<float> lassoOriginCanvasCoords);
    void clearAdvancedHighlight();
    juce::Rectangle<float> getControlRectInCanvas (const juce::String& id) const;
    juce::Point<float> getControlCentreInCanvas (const juce::String& id) const;
    juce::Point<float> getLassoOriginForDrawerTop (int drawerTopInMainContent) const;

    std::function<void()> onTap;
    std::function<void (const juce::String&)> onStatus;

    void setOnTap (std::function<void()> cb) { onTap = std::move (cb); }
    void setOnStatus (std::function<void (const juce::String&)> cb) { onStatus = std::move (cb); }

private:
    struct Transform
    {
        float scale = 1.0f;
        float offsetX = 0.0f;
        float offsetY = 0.0f;
        juce::Rectangle<float> crop;

        juce::Point<float> toScreen (juce::Point<float> p) const
        {
            return { offsetX + (p.x - crop.getX()) * scale,
                     offsetY + (p.y - crop.getY()) * scale };
        }
    };

    VolanteAudioProcessor& processor;
    LayoutManager& layout;
    Transform transform;
    bool helpMode = false;
    int tempoSyncState = -1;

    juce::Image pedalImage;
    juce::Image pedalShadow;
    juce::Colour showcaseBackground { 0xffe3dac9 };

    juce::OwnedArray<KnobComponent> knobs;
    juce::OwnedArray<ToggleComponent> toggles;
    juce::OwnedArray<HeadButtonComponent> headButtons;
    juce::OwnedArray<FootswitchComponent> footswitches;
    juce::OwnedArray<LedComponent> leds;
    std::unique_ptr<MusicNoteComponent> noteIcon;
    std::unique_ptr<TimeWarpComponent> timeWarpIcon;
    std::unique_ptr<PingPongComponent> pingPongIcon;

    void createControls();
    void buildPedalShadow();
    void updateControlBounds();
    void rebuildTransform();
    void drawSourceCrop (juce::Graphics&, const juce::Image&, juce::Rectangle<float> sourceCrop);
    void timerCallback() override;

    juce::StringArray spotlightIds;
    float spotlightStrength = 0.0f;
    float spotlightAlpha = 0.0f;
    juce::Point<float> lassoOrigin;
    juce::Point<float> lassoHead;
    juce::Point<float> lassoTarget;
    bool lassoInitialised = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalCanvas)
};

} // namespace volante
