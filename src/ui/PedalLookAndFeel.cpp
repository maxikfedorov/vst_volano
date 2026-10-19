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
    return juce::Font (juce::jmin (13.0f, buttonHeight * 0.55f));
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
