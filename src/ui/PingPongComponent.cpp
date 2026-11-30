#include "ui/PingPongComponent.h"
#include "processor/ParameterIDs.h"
#include "BinaryData.h"

namespace volante
{

PingPongComponent::PingPongComponent (juce::AudioProcessorValueTreeState& apvts)
    : state (apvts)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setInterceptsMouseClicks (true, false);

    icon = juce::ImageCache::getFromMemory (BinaryData::ppong_icon_png,
                                            BinaryData::ppong_icon_pngSize);

    if (icon.isValid())
    {
        tinted = juce::Image (juce::Image::ARGB, icon.getWidth(), icon.getHeight(), true);
        const juce::Image::BitmapData src (icon, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData dst (tinted, juce::Image::BitmapData::writeOnly);
        const auto accent = juce::Colour (0xff89bce6);
        for (int y = 0; y < icon.getHeight(); ++y)
            for (int x = 0; x < icon.getWidth(); ++x)
            {
                const auto a = src.getPixelColour (x, y).getAlpha();
                dst.setPixelColour (x, y, accent.withAlpha (a));
            }
    }

    if (auto* p = state.getParameter (params::P_PPONG_MODE))
    {
        attachment = std::make_unique<juce::ParameterAttachment> (
            *p, [this] (float) { repaint(); });
        attachment->sendInitialUpdate();
    }
}

int PingPongComponent::getMode() const
{
    if (auto* p = state.getRawParameterValue (params::P_PPONG_MODE))
        return juce::jlimit (0, 2, juce::roundToInt (p->load()));
    return 0;
}

void PingPongComponent::mouseDown (const juce::MouseEvent&)
{
    const int next = (getMode() + 1) % 3;
    if (auto* parameter = state.getParameter (params::P_PPONG_MODE))
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            ranged->setValueNotifyingHost (ranged->convertTo0to1 ((float) next));
    repaint();
}

void PingPongComponent::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void PingPongComponent::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void PingPongComponent::mouseMove (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PingPongComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const int mode = getMode();

    if (hovered)
    {
        g.setColour (juce::Colour (0xff5fa9e6).withAlpha (0.12f));
        g.fillEllipse (bounds.reduced (1.0f));
        g.setColour (juce::Colour (0xff89bce6).withAlpha (0.55f));
        g.drawEllipse (bounds.reduced (1.5f), 1.2f);
    }

    if (! icon.isValid())
        return;

    const auto image = mode == 2 ? tinted : icon;
    const auto alpha = mode == 0 ? 0.28f : 1.0f;
    const auto target = bounds.reduced (bounds.getWidth() * 0.02f);
    const auto scaled = target.withSizeKeepingCentre (
        target.getWidth(), target.getWidth() * (float) image.getHeight() / (float) image.getWidth());

    g.setOpacity (alpha);
    g.drawImage (image, scaled, juce::RectanglePlacement::centred, false);
    g.setOpacity (1.0f);
}

} // namespace volante
