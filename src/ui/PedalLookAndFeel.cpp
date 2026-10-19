#include "ui/PedalLookAndFeel.h"

namespace volante
{

PedalLookAndFeel::PedalLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, juce::Colour (0xff141619));
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1e2228));
    setColour (juce::ComboBox::textColourId, juce::Colour (0xffe8e3d6));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff5b6158));
    setColour (juce::ComboBox::arrowColourId, juce::Colour (0xffa9e36b));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1e2228));
    setColour (juce::PopupMenu::textColourId, juce::Colour (0xffe8e3d6));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffa9e36b));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xff141619));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff252a31));
    setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffa9e36b));
    setColour (juce::TextButton::textColourOffId, juce::Colour (0xffe8e3d6));
    setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141619));
    setColour (juce::Label::textColourId, juce::Colour (0xffe8e3d6));
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff1e2228));
    setColour (juce::TooltipWindow::textColourId, juce::Colour (0xffe8e3d6));
    setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xff5b6158));
}

juce::Font PedalLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (13.0f);
}

juce::Font PedalLookAndFeel::getLabelFont (juce::Label&)
{
    return juce::Font (13.0f);
}

juce::Font PedalLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::Font (juce::jmin (10.5f, juce::jmax (8.0f, buttonHeight * 0.45f)));
}

void PedalLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text,
                                    int width, int height)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    g.setColour (juce::Colour (0xf0181c21));
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (juce::Colour (0xffa9e36b).withAlpha (0.55f));
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);

    juce::StringArray lines;
    lines.addLines (text);
    if (lines.isEmpty())
        return;

    auto area = bounds.reduced (12.0f, 8.0f);
    g.setColour (juce::Colour (0xffa9e36b));
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawFittedText (lines[0], area.removeFromTop (17.0f).toNearestInt(),
                      juce::Justification::centredLeft, 1);

    g.setFont (juce::Font (11.0f));
    for (int i = 1; i < lines.size(); ++i)
    {
        const bool modifier = lines[i].containsIgnoreCase ("Double-click")
                           || lines[i].containsIgnoreCase ("Shift+")
                           || lines[i].containsIgnoreCase ("Click:");
        g.setColour (modifier ? juce::Colour (0xff8d968a) : juce::Colour (0xffe8e3d6));
        const int lineHeight = modifier ? 15 : 23;
        g.drawFittedText (lines[i], area.removeFromTop (lineHeight).toNearestInt(),
                          juce::Justification::topLeft, 2);
    }
}

void PedalLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                             const juce::Colour& backgroundColour,
                                             bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    auto base = backgroundColour;
    if (down)
        base = base.brighter (0.18f);
    else if (highlighted)
        base = base.brighter (0.10f);

    g.setColour (base);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (juce::Colour (0xff5b6158));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
}

} // namespace volante
