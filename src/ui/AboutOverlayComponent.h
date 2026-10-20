#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace volante
{

/**
    Iteration 5b / v1.1 About & Credits modal card.

    It is a single full-editor child: the dimmed backdrop, the centred card and
    the [ x ] close button are all painted here. Clicking outside the card, the
    close button, or pressing Esc closes it.
*/
class AboutOverlayComponent final : public juce::Component
{
public:
    AboutOverlayComponent();
    ~AboutOverlayComponent() override = default;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void open();
    void close();
    bool isOpen() const noexcept { return opened; }

    std::function<void()> onClose;

    /** Test hook: returns the centred card rectangle in local coordinates. */
    juce::Rectangle<float> getCardBounds() const;

private:
    juce::Rectangle<float> closeButtonBounds() const;
    juce::Rectangle<float> cardBounds() const;

    bool opened = false;
    bool closeHovered = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AboutOverlayComponent)
};

/**
    Transparent hit-area over the FEDOROV / VOLANTE logo. It paints a very
    light hover wash behind the two labels and opens the About card on click.
*/
class BrandLogoButton final : public juce::Component
{
public:
    BrandLogoButton();
    ~BrandLogoButton() override = default;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    std::function<void()> onClick;

private:
    bool hovered = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrandLogoButton)
};

} // namespace volante
