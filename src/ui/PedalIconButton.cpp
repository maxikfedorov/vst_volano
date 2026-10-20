#include "ui/PedalIconButton.h"
#include "BinaryData.h"
#include <cmath>

namespace volante
{

PedalIconButton::PedalIconButton()
    : juce::Button ("Advanced Mode")
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("ADVANCED MODE\nOpens the four-tab deep editing drawer.");
}

void PedalIconButton::setAdvanced (bool shouldBeAdvanced, bool animate)
{
    if (advanced == shouldBeAdvanced && (animate || morph == (shouldBeAdvanced ? 1.0f : 0.0f)))
        return;

    advanced = shouldBeAdvanced;
    morphStart = morph;
    morphTarget = advanced ? 1.0f : 0.0f;
    morphStartMs = juce::Time::getMillisecondCounterHiRes();

    if (! animate)
    {
        morph = morphTarget;
        stopTimer();
        repaint();
        return;
    }

    startTimerHz (60);
    repaint();
}

void PedalIconButton::timerCallback()
{
    const double elapsed = juce::Time::getMillisecondCounterHiRes() - morphStartMs;
    const float t = juce::jlimit (0.0f, 1.0f, (float) (elapsed / 180.0));
    const float eased = 1.0f - std::pow (1.0f - t, 3.0f);
    morph = morphStart + (morphTarget - morphStart) * eased;

    if (t >= 1.0f)
    {
        morph = morphTarget;
        stopTimer();
    }
    repaint();
}

void PedalIconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto bounds = getLocalBounds().toFloat();
    auto plate = bounds.reduced (0.5f);

    g.setColour (juce::Colour (0xff171c21).withAlpha (down ? 0.98f : 0.86f));
    g.fillRoundedRectangle (plate, 6.0f);
    g.setColour (advanced ? juce::Colour (0xffa9e36b).withAlpha (0.85f)
                          : juce::Colour (0xff3a4249).withAlpha (highlighted ? 0.95f : 0.72f));
    g.drawRoundedRectangle (plate, 6.0f, 1.0f);

    if (advanced)
    {
        g.setColour (juce::Colour (0xff88f050).withAlpha (0.16f));
        g.fillRoundedRectangle (plate.expanded (2.0f), 8.0f);
    }

    auto imageArea = bounds.reduced (4.0f, 3.0f);
    auto normal = juce::ImageCache::getFromMemory (BinaryData::pedal_icon_png,
                                                    BinaryData::pedal_icon_pngSize);
    auto advancedImage = juce::ImageCache::getFromMemory (BinaryData::pedal_icon_adv_png,
                                                           BinaryData::pedal_icon_adv_pngSize);

    const float zoomNormal = 1.0f - 0.07f * morph;
    const float zoomAdvanced = 0.93f + 0.07f * morph;

    if (normal.isValid() && morph < 0.999f)
    {
        g.setOpacity ((1.0f - morph) * (highlighted ? 1.0f : 0.92f));
        g.drawImage (normal,
                     imageArea.withSizeKeepingCentre (imageArea.getWidth() * zoomNormal,
                                                      imageArea.getHeight() * zoomNormal),
                     juce::RectanglePlacement::centred, false);
    }
    if (advancedImage.isValid() && morph > 0.001f)
    {
        g.setOpacity (morph);
        g.drawImage (advancedImage,
                     imageArea.withSizeKeepingCentre (imageArea.getWidth() * zoomAdvanced,
                                                      imageArea.getHeight() * zoomAdvanced),
                     juce::RectanglePlacement::centred, false);
    }
    g.setOpacity (1.0f);
}

} // namespace volante
