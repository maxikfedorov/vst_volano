#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace volante
{

/** Small vector-icon button for the studio top bar. */
class GlyphButton final : public juce::Button
{
public:
    enum class Glyph { Undo, Redo, CopyRight, CopyLeft, SettingsDots, Save };

    explicit GlyphButton (Glyph glyphToUse);
    void setGlyph (Glyph newGlyph) { glyph = newGlyph; repaint(); }
    Glyph getGlyph() const noexcept { return glyph; }

    void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override;

private:
    Glyph glyph;
};

} // namespace volante
