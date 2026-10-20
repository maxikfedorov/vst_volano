#include "ui/PedalLookAndFeel.h"
#include <cmath>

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
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colours::transparentBlack);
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
    return juce::Font (juce::jlimit (11.0f, 13.5f, buttonHeight * 0.48f));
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

    auto area = bounds.reduced (14.0f, 10.0f);
    g.setColour (juce::Colour (0xffa9e36b));
    g.setFont (juce::Font (14.5f, juce::Font::bold));
    g.drawFittedText (lines[0], area.removeFromTop (21.0f).toNearestInt(),
                      juce::Justification::centredLeft, 1);

    g.setFont (juce::Font (13.0f));
    for (int i = 1; i < lines.size(); ++i)
    {
        const bool modifier = lines[i].containsIgnoreCase ("Double-click")
                           || lines[i].containsIgnoreCase ("Shift+")
                           || lines[i].containsIgnoreCase ("Alt+")
                           || lines[i].containsIgnoreCase ("Click:");
        g.setColour (modifier ? juce::Colour (0xff8d968a) : juce::Colour (0xffe8e3d6));
        const int lineHeight = modifier ? 18 : 26;
        g.setFont (juce::Font (modifier ? 12.0f : 13.0f));
        g.drawFittedText (lines[i], area.removeFromTop (lineHeight).toNearestInt(),
                          juce::Justification::topLeft, 2);
    }
}

juce::Rectangle<int> PedalLookAndFeel::getTooltipBounds (const juce::String& tipText,
                                                        juce::Point<int> screenPos,
                                                        juce::Rectangle<int> parentArea)
{
    const int width = 560;
    const int contentWidth = width - 28;
    juce::StringArray lines;
    lines.addLines (tipText);

    int height = 20;
    for (int i = 0; i < lines.size(); ++i)
    {
        const bool title = i == 0;
        const bool modifier = lines[i].containsIgnoreCase ("Double-click")
                           || lines[i].containsIgnoreCase ("Shift+")
                           || lines[i].containsIgnoreCase ("Alt+")
                           || lines[i].containsIgnoreCase ("Click:");
        const juce::Font font (title ? 14.5f : modifier ? 12.0f : 13.0f,
                               title ? juce::Font::bold : juce::Font::plain);
        const float textWidth = font.getStringWidthFloat (lines[i]);
        const int wrapped = juce::jmax (1, (int) std::ceil (textWidth / (float) contentWidth));
        height += wrapped * (title ? 24 : modifier ? 18 : 26);
    }
    height = juce::jlimit (70, 320, height + 10);

    int x = screenPos.x + 16;
    int y = screenPos.y + 24;
    if (x + width > parentArea.getRight())
        x = parentArea.getRight() - width - 8;
    if (y + height > parentArea.getBottom())
        y = screenPos.y - height - 12;
    x = juce::jlimit (parentArea.getX() + 4, juce::jmax (parentArea.getX() + 4,
                                                        parentArea.getRight() - width - 4), x);
    y = juce::jlimit (parentArea.getY() + 4, juce::jmax (parentArea.getY() + 4,
                                                        parentArea.getBottom() - height - 4), y);
    return { x, y, width, height };
}

void PedalLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,                                             const juce::Colour& backgroundColour,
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
