#include "ui/AboutOverlayComponent.h"

namespace volante
{
namespace
{
constexpr float cardWidth = 690.0f;
constexpr float cardHeight = 438.0f;
constexpr float closeSize = 26.0f;
} // namespace

AboutOverlayComponent::AboutOverlayComponent()
{
    setOpaque (false);
    setWantsKeyboardFocus (true);
    setVisible (false);
}

juce::Rectangle<float> AboutOverlayComponent::cardBounds() const
{
    return juce::Rectangle<float> (cardWidth, cardHeight)
        .withCentre (getLocalBounds().toFloat().getCentre());
}

juce::Rectangle<float> AboutOverlayComponent::getCardBounds() const
{
    return cardBounds();
}

juce::Rectangle<float> AboutOverlayComponent::closeButtonBounds() const
{
    const auto card = cardBounds();
    return juce::Rectangle<float> (closeSize, closeSize)
        .withCentre ({ card.getRight() - 24.0f, card.getY() + 24.0f });
}

void AboutOverlayComponent::open()
{
    opened = true;
    setVisible (true);
    toFront (false);
    grabKeyboardFocus();
    repaint();
}

void AboutOverlayComponent::close()
{
    if (! opened)
        return;

    opened = false;
    closeHovered = false;
    setVisible (false);
    if (onClose)
        onClose();
}

void AboutOverlayComponent::paint (juce::Graphics& g)
{
    auto full = getLocalBounds().toFloat();

    // Dimmed interface behind the card.
    g.setColour (juce::Colour (5, 7, 9).withAlpha (0.72f));
    g.fillRect (full);

    const auto card = cardBounds();

    // Soft drop shadow.
    for (int i = 5; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.085f));
        g.fillRoundedRectangle (card.expanded ((float) i * 2.5f).translated (0.0f, 4.0f), 14.0f + (float) i);
    }

    juce::ColourGradient body (juce::Colour (0xff20262c), card.getCentreX(), card.getY(),
                               juce::Colour (0xff0e1216), card.getCentreX(), card.getBottom(), false);
    body.addColour (0.58, juce::Colour (0xff171c21));
    g.setGradientFill (body);
    g.fillRoundedRectangle (card, 14.0f);

    g.setColour (juce::Colour (0xffa9e36b).withAlpha (0.72f));
    g.drawRoundedRectangle (card.reduced (0.5f), 14.0f, 1.4f);
    g.setColour (juce::Colour (0xff3a4048));
    g.drawHorizontalLine (juce::roundToInt (card.getY() + 78.0f),
                          card.getX() + 24.0f, card.getRight() - 24.0f);

    auto area = card.reduced (30.0f, 22.0f);

    auto title = area.removeFromTop (28.0f);
    g.setColour (juce::Colour (0xfff1e8cc));
    g.setFont (juce::Font (21.0f, juce::Font::bold));
    g.drawText (juce::String::fromUTF8 ("FEDOROV AUDIO LABS  \xe2\x80\x94  VOLANTE v1.1.1 (Golden Master)"),
                title, juce::Justification::centredLeft, false);

    auto subtitle = area.removeFromTop (23.0f);
    g.setColour (juce::Colour (0xffa9e36b));
    g.setFont (juce::Font (13.5f, juce::Font::bold));
    g.drawText ("Progressive Multi-Head Magnetic Echo & Zero-Fizz Saturation Engine",
                subtitle, juce::Justification::centredLeft, false);

    area.removeFromTop (22.0f);

    struct Paragraph { const char* text; float height; };
    const Paragraph paragraphs[] = {
        { "\"Created & Architected by Maxim Fedorov (2026).\"", 23.0f },
        { "\"Built with pure C++20, systemic perfectionism, and zero tolerance for chaos, "
          "digital fizz, or +143 dB feedback explosions.\"", 48.0f },
        { "\"Features: Jiles-Atherton Magnetic Hysteresis, 4-Pole Moog Ladder, Thall Tight "
          "Low-Dist, Golden Ratio Head Matrix & Whammy Time Warp.\"", 48.0f },
        { "\"No proprietary binary was harmed during Clean-Room DSP engineering. Powered by "
          "Gongfu Tea (Shu Pu'er & GABA Oolong) and progressive metal riffs.\"", 58.0f }
    };

    g.setFont (juce::Font (14.0f));
    for (const auto& paragraph : paragraphs)
    {
        auto line = area.removeFromTop (paragraph.height);
        g.setColour (juce::Colour (0xffd9d5c8));
        g.drawFittedText (paragraph.text, line.toNearestInt(),
                          juce::Justification::topLeft, 3, 0.92f);
    }

    // Build status plate.
    auto plate = card.reduced (30.0f, 0.0f).removeFromBottom (34.0f);
    g.setColour (juce::Colour (0xffa9e36b).withAlpha (0.10f));
    g.fillRoundedRectangle (plate, 6.0f);
    g.setColour (juce::Colour (0xffa9e36b).withAlpha (0.42f));
    g.drawRoundedRectangle (plate.reduced (0.5f), 6.0f, 1.0f);
    g.setColour (juce::Colour (0xffcfe6bb));
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText ("VST3 x64  |  4x Oversampling  |  Zero-Click Engine",
                plate, juce::Justification::centred, false);

    // Close button.
    const auto close = closeButtonBounds();
    g.setColour (closeHovered ? juce::Colour (0xffa9e36b).withAlpha (0.22f)
                              : juce::Colours::transparentBlack);
    g.fillEllipse (close);
    g.setColour (closeHovered ? juce::Colour (0xffd7ffb0) : juce::Colour (0xffaeb7b0));
    g.setFont (juce::Font (18.0f, juce::Font::bold));
    g.drawText (juce::String::fromUTF8 ("\xc3\x97"), close, juce::Justification::centred, false);
}

void AboutOverlayComponent::mouseMove (const juce::MouseEvent& e)
{
    const bool hover = closeButtonBounds().contains (e.position);
    if (hover != closeHovered)
    {
        closeHovered = hover;
        setMouseCursor (hover ? juce::MouseCursor::PointingHandCursor
                              : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void AboutOverlayComponent::mouseDown (const juce::MouseEvent& e)
{
    if (closeButtonBounds().contains (e.position) || ! cardBounds().contains (e.position))
        close();
}

bool AboutOverlayComponent::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        close();
        return true;
    }
    return false;
}

//==============================================================================
BrandLogoButton::BrandLogoButton()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setInterceptsMouseClicks (true, false);
}

void BrandLogoButton::paint (juce::Graphics& g)
{
    if (! hovered)
        return;

    auto b = getLocalBounds().toFloat().reduced (1.0f);
    juce::ColourGradient wash (juce::Colour (0xffa9e36b).withAlpha (0.14f),
                               b.getCentreX(), b.getY(),
                               juce::Colour (0xffa9e36b).withAlpha (0.02f),
                               b.getCentreX(), b.getBottom(), false);
    g.setGradientFill (wash);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (juce::Colour (0xffa9e36b).withAlpha (0.30f));
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
}

void BrandLogoButton::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void BrandLogoButton::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void BrandLogoButton::mouseMove (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void BrandLogoButton::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && onClick)
        onClick();
}

} // namespace volante
