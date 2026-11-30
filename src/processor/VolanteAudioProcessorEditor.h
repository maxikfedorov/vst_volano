#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>
#include "ui/PedalLookAndFeel.h"
#include "ui/LayoutManager.h"
#include "ui/PedalCanvas.h"
#include "ui/GlyphButton.h"
#include "ui/LevelMeterComponent.h"
#include "ui/AdvancedDrawerComponent.h"
#include "ui/PedalIconButton.h"
#include "ui/AboutOverlayComponent.h"

namespace volante
{

class VolanteAudioProcessor;

class VolanteAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit VolanteAudioProcessorEditor (VolanteAudioProcessor&);
    ~VolanteAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    bool keyPressed (const juce::KeyPress&) override;

    /** Used by volante_ui_snapshot to render the whole editor offscreen. */
    void writeSnapshotToFile (const juce::File& file);
    void prepareSnapshotDemo (bool showHelpAndMenu);

    void setStatus (const juce::String& text);

    /** Test hook: feed a synthetic tap timestamp (milliseconds). */
    void handleTapTempoAt (double nowMs);

    /** UI smoke-test hooks used by volante_ui_snapshot --ui-test. */
    juce::String getTimeKnobTextForTest() const;
    void setTempoSyncForTest (bool sync);
    void setLedDemoForTest (bool allOn);
    void setKnobShadowForTest (bool shouldBeVisible);
    void setMeterDemoForTest (bool enabled);
    void setTapeVisualizerForTest (bool open, bool demo);
    void setHelpModeForTest (bool enabled);
    void setAdvancedForTest (int tab, bool open);
    void setShowcaseBackgroundForTest (juce::Colour colour);

    /** Iteration 5b About overlay hooks. */
    void clickLogoForTest();
    void openAboutForTest();
    void closeAboutForTest();
    bool isAboutOpenForTest() const;
    juce::Rectangle<float> getAboutCardBoundsForTest() const;

    /** Iteration 6 rebrand / Ping-Pong / dirty-preset hooks. */
    void setPingPongForTest (int mode);
    int getPingPongModeForTest() const;
    void setParameterForTest (const char* id, float value);
    void refreshPresetDirtyForTest();
    void markPresetCleanForTest();
    bool isPresetDirtyForTest() const { return presetDirty; }
    juce::String getPresetTextForTest() const { return presetBox.getText(); }

    /** Test hook: force P_TYPE / P_SPEED choices (0=down, 1=mid, 2=up). */
    void setSwitchStatesForTest (int typeValue, int speedValue);

    /** Iteration 3 snapshot hooks. */
    void setTimeWarpForTest (bool shouldBeOn);
    void setHeadStatesForTest (int playbackChoice, int feedbackChoice);

private:
    struct BuiltInPreset
    {
        juce::String name;
        std::vector<std::pair<juce::String, float>> values;
    };

    void timerCallback() override;
    void updateTapLed();
    void handleTapTempo();

    void setWindowScale (double scale);
    void updateUndoRedoButtons();
    void updateABButtons();
    void updateSyncUi();
    void toggleHelpMode();
    void setHelpMode (bool shouldHelp);
    void updateAdvancedSpotlight();
    juce::StringArray advancedTargetsForTab (int tab) const;
    void showSettingsMenu();
    void rebuildPresetList();
    void snapshotPresetReference();
    void updatePresetDirty();
    void refreshPresetLabel();
    juce::String presetBaseName() const;
    void selectPresetIndex (int index, bool notify);
    void loadBuiltInPreset (int index);
    void loadPresetFile (const juce::File& file);
    void savePreset (bool saveAs);
    void savePresetFile (const juce::File& file);
    void switchAB (bool toA);
    void copyAB();
    void setParameterValue (const char* id, float value);
    void resetToDefaults();
    juce::File getPresetFolder() const;
    void drawTopBar (juce::Graphics&);
    void drawSnapshotDemo (juce::Graphics&);

    VolanteAudioProcessor& processor;
    PedalLookAndFeel lookAndFeel;
    LayoutManager layoutManager;

    // All UI children live in this 870 x 637 design surface. The editor applies
    // one AffineTransform to the whole surface, so pedal, top-bar, fonts and
    // controls always scale as one coherent artwork.
    juce::Component mainContent;

    juce::Label brandLabel;
    juce::Label brandSubLabel;
    juce::Label statusLabel;
    juce::Label mixLabel;
    juce::Label outputLabel;

    GlyphButton undoButton { GlyphButton::Glyph::Undo };
    GlyphButton redoButton { GlyphButton::Glyph::Redo };
    juce::TextButton presetPrevButton { "<" };
    juce::TextButton presetNextButton { ">" };
    GlyphButton saveButton { GlyphButton::Glyph::Save };
    juce::ComboBox presetBox;
    juce::TextButton aButton { "A" };
    juce::TextButton bButton { "B" };
    GlyphButton copyButton { GlyphButton::Glyph::CopyRight };
    juce::TextButton warpButton { "WARP" };
    PedalIconButton advancedIcon;
    GlyphButton settingsButton { GlyphButton::Glyph::SettingsDots };

    std::unique_ptr<KnobComponent> mixKnob;
    std::unique_ptr<KnobComponent> outputKnob;
    std::unique_ptr<PedalCanvas> canvas;
    std::unique_ptr<AdvancedDrawerComponent> advancedDrawer;
    std::unique_ptr<AboutOverlayComponent> aboutOverlay;
    BrandLogoButton brandLogoButton;
    std::unique_ptr<LevelMeterComponent> levelMeter;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;
    std::unique_ptr<juce::ComponentBoundsConstrainer> resizeConstrainer;
    std::unique_ptr<juce::ResizableCornerComponent> resizeCorner;

    std::vector<BuiltInPreset> builtIns;
    std::vector<juce::File> userPresetFiles;
    juce::File currentPresetFile;
    int currentPresetIndex = -1;
    std::vector<float> presetReference;
    bool presetDirty = false;

    juce::ValueTree stateA;
    juce::ValueTree stateB;
    bool slotA = true;

    bool helpMode = false;
    bool advancedOpen = false;
    bool snapshotHelpDemo = false;
    double tapFlashUntilMs = 0.0;
    double lastTapMs = 0.0;
    std::array<double, 3> tapIntervals {};
    int tapIntervalCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VolanteAudioProcessorEditor)
};

} // namespace volante
