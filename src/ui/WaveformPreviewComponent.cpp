#include "ui/WaveformPreviewComponent.h"
#include "processor/ParameterIDs.h"

#include <array>
#include <cmath>

namespace volante
{
namespace
{
const char* tabLabel (int tab)
{
    switch (tab)
    {
        case 0: return "SIGNAL PREVIEW  ·  DRIVE & FAT";
        case 1: return "SIGNAL PREVIEW  ·  TAPE & WOW";
        case 2: return "SIGNAL PREVIEW  ·  HEAD MATRIX";
        case 3: return "SIGNAL PREVIEW  ·  SPACE & TIME";
        default: return "SIGNAL PREVIEW";
    }
}
} // namespace

WaveformPreviewComponent::WaveformPreviewComponent (juce::AudioProcessorValueTreeState& apvts)
    : state (apvts)
{
    setInterceptsMouseClicks (false, false);
}

void WaveformPreviewComponent::visibilityChanged()
{
    if (isVisible())
        startTimerHz (30);
    else
        stopTimer();
}

void WaveformPreviewComponent::setTab (int index)
{
    tab = juce::jlimit (0, 3, index);
    repaint();
}

void WaveformPreviewComponent::timerCallback()
{
    phase += 0.035;
    if (phase >= 1.0)
        phase -= 1.0;
    repaint();
}

float WaveformPreviewComponent::value (const char* id, float fallback) const
{
    if (auto* p = state.getRawParameterValue (id))
        return p->load();
    return fallback;
}

int WaveformPreviewComponent::valueInt (const char* id, int fallback) const
{
    return juce::roundToInt (value (id, (float) fallback));
}

void WaveformPreviewComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101418).withAlpha (0.92f));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (juce::Colour (0xff343c43));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    auto label = bounds.removeFromTop (12.0f).reduced (8.0f, 0.0f);
    g.setColour (juce::Colour (0xff8e9992));
    g.setFont (juce::Font (7.8f, juce::Font::bold));
    g.drawText (tabLabel (tab), label.toNearestInt(), juce::Justification::centredLeft, false);

    g.setFont (juce::Font (7.0f, juce::Font::bold));
    g.setColour (juce::Colour (0xff59636b));
    g.drawText ("IN", juce::Rectangle<int> ((int) bounds.getRight() - 38, (int) bounds.getY() + 1, 14, 10),
                juce::Justification::centredRight, false);
    g.setColour (juce::Colour (0xffa9e36b));
    g.drawText ("OUT", juce::Rectangle<int> ((int) bounds.getRight() - 22, (int) bounds.getY() + 1, 18, 10),
                juce::Justification::centredRight, false);

    auto plot = bounds.reduced (8.0f, 3.0f);
    const float centreY = plot.getCentreY();
    g.setColour (juce::Colour (0xff222a31));
    g.drawHorizontalLine (juce::roundToInt (centreY), plot.getX(), plot.getRight());

    const int n = 220;
    std::array<float, 220> in {};
    std::array<float, 220> left {};
    std::array<float, 220> right {};

    const double twoPi = juce::MathConstants<double>::twoPi;
    const double phaseOffset = phase * 0.55;

    if (tab == 0)
    {
        const int topology = valueInt (params::ADV_SAT_TOPOLOGY, 0);
        const float asym = juce::jlimit (0.0f, 1.0f, value (params::ADV_SAT_ASYM, 0.2f));
        const float pre = juce::jlimit (20.0f, 300.0f, value (params::ADV_PRE_TIGHT, 95.0f));
        const float bump = juce::jlimit (0.0f, 12.0f, value (params::ADV_POST_BUMP, 0.0f));
        const float fizz = juce::jlimit (3000.0f, 16000.0f, value (params::ADV_FIZZ_TAME, 12000.0f));
        float lp = 0.0f;
        const float lpCoeff = juce::jlimit (0.05f, 1.0f, fizz / 12000.0f);
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) i / (float) (n - 1);
            const double ph = twoPi * (2.3 * u + phaseOffset * 0.08);
            const float base = (float) std::sin (ph)
                             + 0.28f * (float) std::sin (ph * 2.0 + 0.35)
                             + 0.10f * (float) std::sin (ph * 4.0);
            const float tight = 0.35f + 0.65f * (pre / 300.0f);
            const float x = base * (0.62f + 0.38f * tight);
            in[(size_t) i] = x;
            const float bias = asym * 0.62f;
            const float drive = 1.35f + 2.6f * asym + 0.45f * (float) topology;
            float y = std::tanh ((x + bias) * drive) - std::tanh (bias * drive);
            y = 0.78f * y + 0.22f * y * y * y;
            y += (bump / 12.0f) * 0.42f * (float) std::sin (ph * 0.47 + 0.4);
            lp += lpCoeff * (y - lp);
            left[(size_t) i] = right[(size_t) i] = lp;
        }
    }
    else if (tab == 1)
    {
        const float wow = juce::jlimit (0.0f, 10.0f, value (params::ADV_WOW_DEPTH, 2.0f));
        const float rate = juce::jlimit (0.2f, 2.0f, value (params::ADV_WOW_RATE, 0.6f));
        const float flutter = juce::jlimit (0.0f, 10.0f, value (params::ADV_FLUTTER_DEPTH, 1.5f));
        const float crinkle = juce::jlimit (0.0f, 10.0f, value (params::ADV_CRINKLE, 0.0f));
        const float azimuth = juce::jlimit (0.0f, 10.0f, value (params::ADV_AZIMUTH, 0.0f));
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) i / (float) (n - 1);
            double ph = twoPi * (2.25 * u + phaseOffset * 0.08);
            ph += 0.42 * (wow / 10.0) * std::sin (twoPi * (u * rate * 1.8 + phase * 0.20));
            ph += 0.045 * (flutter / 10.0) * std::sin (twoPi * u * 17.0);
            const float base = (float) std::sin (ph);
            in[(size_t) i] = base;
            const float noise = 0.28f * (crinkle / 10.0f)
                              * (float) (std::sin (ph * 31.7) + std::sin (ph * 53.1)) * 0.5f;
            left[(size_t) i] = base + noise;
            right[(size_t) i] = (float) std::sin (ph + 0.11 * (azimuth / 10.0)) + noise * 0.85f;
        }
    }
    else if (tab == 2)
    {
        const char* gains[4] = { params::ADV_H1_GAIN, params::ADV_H2_GAIN,
                                 params::ADV_H3_GAIN, params::ADV_H4_GAIN };
        const char* pans[4] = { params::H_PAN_1, params::H_PAN_2,
                                params::H_PAN_3, params::H_PAN_4 };
        const char* offsets[4] = { params::ADV_H1_OFFSET, params::ADV_H2_OFFSET,
                                   params::ADV_H3_OFFSET, params::ADV_H4_OFFSET };
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) i / (float) (n - 1);
            float sumL = 0.0f, sumR = 0.0f;
            for (int h = 0; h < 4; ++h)
            {
                const float gain = juce::Decibels::decibelsToGain (value (gains[h], 0.0f));
                const float pan = juce::jlimit (-1.0f, 1.0f, value (pans[h], 0.0f));
                const float off = juce::jlimit (-25.0f, 25.0f, value (offsets[h], 0.0f));
                const double ph = twoPi * (2.2 * u + phaseOffset * 0.08) - off * 0.012;
                const float centre = 1.0f - std::abs (pan) * 0.55f;
                const float l = gain * centre * (pan < 0.0f ? 1.0f : 1.0f - pan * 0.6f);
                const float r = gain * centre * (pan > 0.0f ? 1.0f : 1.0f + pan * 0.6f);
                sumL += l * (float) std::sin (ph);
                sumR += r * (float) std::sin (ph);
            }
            in[(size_t) i] = (float) std::sin (twoPi * (2.2 * u + phaseOffset * 0.08));
            left[(size_t) i] = 0.55f * sumL;
            right[(size_t) i] = 0.55f * sumR;
        }
    }
    else
    {
        const int mode = valueInt (params::ADV_SPACE_MODE, 0);
        const float smear = juce::jlimit (0.0f, 10.0f, value (params::ADV_SMEAR, 0.0f));
        const float duck = juce::jlimit (0.0f, 10.0f, value (params::ADV_DUCKING, 0.0f));
        const float warp = juce::jlimit (0.0f, 10.0f, value (params::P_WARP_AMOUNT, 6.5f));
        const float speed = juce::jlimit (0.05f, 2.0f, value (params::P_WARP_SPEED, 0.28f));
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) i / (float) (n - 1);
            double ph = twoPi * (2.15 * u + phaseOffset * 0.08);
            ph += (warp / 10.0) * 0.55 * std::sin (twoPi * (u * 1.4 + phase * speed));
            const float base = (float) std::sin (ph);
            in[(size_t) i] = base;
            float y = base;
            if (mode == 1)
                y = 0.72f * base + 0.28f * (smear / 10.0f)
                    * (float) (std::sin (ph * 1.7 + 0.3) + std::sin (ph * 2.3 - 0.4));
            else if (mode == 2)
                y = 0.55f * base + 0.68f * (float) std::sin (ph * 0.5 + 0.3)
                    + 0.18f * (smear / 10.0f) * (float) std::sin (ph * 1.9);
            const float tail = 0.18f * (1.0f - duck / 12.0f)
                             * (float) std::sin (ph * 0.37 + phase * 0.9);
            left[(size_t) i] = 0.78f * y + tail;
            right[(size_t) i] = 0.78f * y - tail * 0.7f;
        }
    }

    auto makePath = [&] (const std::array<float, 220>& samples, float amplitude)
    {
        juce::Path path;
        for (int i = 0; i < n; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (n - 1);
            const float y = centreY - juce::jlimit (-1.0f, 1.0f, samples[(size_t) i] * amplitude)
                                            * plot.getHeight() * 0.42f;
            if (i == 0) path.startNewSubPath (x, y);
            else path.lineTo (x, y);
        }
        return path;
    };

    const auto inputPath = makePath (in, 1.0f);
    const auto leftPath = makePath (left, 1.0f);
    const auto rightPath = makePath (right, 1.0f);

    g.setColour (juce::Colour (0xff6d787f).withAlpha (0.50f));
    g.strokePath (inputPath, juce::PathStrokeType (0.9f));
    g.setColour (juce::Colour (0xff88f050).withAlpha (0.20f));
    g.strokePath (leftPath, juce::PathStrokeType (3.4f));
    g.strokePath (rightPath, juce::PathStrokeType (3.4f));
    g.setColour (juce::Colour (0xffa9e36b));
    g.strokePath (leftPath, juce::PathStrokeType (1.25f));
    g.setColour (juce::Colour (0xffd7ffb0));
    g.strokePath (rightPath, juce::PathStrokeType (1.0f));
}

} // namespace volante
