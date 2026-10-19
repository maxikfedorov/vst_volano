#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace volante
{

struct ControlLayout
{
    juce::String id;
    juce::String label;
    juce::String group;       // knobs / toggles / head_buttons / footswitches / leds
    float x = 0.0f;
    float y = 0.0f;
    float radius = 16.0f;
};

/**
    Single source of truth for the pedal geometry.

    The plugin loads the JSON embedded by CMake (assets/layout.json); the debug
    editor can save an updated copy to disk and to the system clipboard.
*/
class LayoutManager
{
public:
    LayoutManager();

    bool loadFromJson (const juce::String& jsonText, juce::String& error);
    bool loadFromFile (const juce::File& file, juce::String& error);
    bool saveToFile (const juce::File& file, juce::String& error) const;

    juce::String toJson() const;

    ControlLayout* find (juce::StringRef id);
    const ControlLayout* find (juce::StringRef id) const;

    const std::vector<ControlLayout>& getControls() const noexcept { return controls; }
    std::vector<ControlLayout>& getControls() noexcept { return controls; }

    juce::Rectangle<float> getBodyBounds() const noexcept { return bodyBounds; }
    juce::Rectangle<float> getSourceCrop (float margin = 20.0f) const noexcept;
    float getDesignWidth() const noexcept { return designWidth; }
    float getDesignHeight() const noexcept { return designHeight; }

    static juce::String getEmbeddedJson();
    static juce::File getDefaultSaveFile();

private:
    std::vector<ControlLayout> controls;
    juce::Rectangle<float> bodyBounds { 58.0f, 268.0f, 1108.0f, 689.0f };
    float designWidth = 1254.0f;
    float designHeight = 1254.0f;
};

} // namespace volante
