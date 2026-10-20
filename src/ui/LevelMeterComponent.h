#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace volante
{

/** Two compact Distressor-style 6-LED level rows: IN and OUT. */
class LevelMeterComponent final : public juce::Component
{
public:
    LevelMeterComponent();

    void paint (juce::Graphics&) override;

    void setLevels (float inputDb, float outputDb);
    void setLevelsForTest (bool enabled, float inputDb = -1.0f, float outputDb = -6.0f);

    static constexpr int numLeds = 6;
    static constexpr std::array<float, numLeds> thresholds { -24.0f, -12.0f, -6.0f, -2.0f, 0.0f, 3.0f };

private:
    static void paintRow (juce::Graphics&, juce::Rectangle<float> row, float levelDb,
                          const juce::String& label);

    float inputDb = -100.0f;
    float outputDb = -100.0f;
    bool demo = false;
    float demoIn = -1.0f;
    float demoOut = -6.0f;
};

} // namespace volante
