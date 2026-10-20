#include "ui/WaveformPreviewComponent.h"
#include "processor/ParameterIDs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace volante
{
namespace
{
constexpr int sampleCount = 260;

juce::Colour gridColour()  { return juce::Colour (0xff6e7885); }
juce::Colour lime()        { return juce::Colour (0xffa9e36b); }
juce::Colour limeBright()  { return juce::Colour (0xffd7ffb0); }
juce::Colour tapeCyan()    { return juce::Colour (0xff9fe8e0); }

struct AxisText
{
    const char* y;
    const char* x;
};

AxisText axesForTab (int tab)
{
    switch (tab)
    {
        case 0:  return { "Y: AMPLITUDE", "X: PHASE / TIME" };
        case 1:  return { "Y: PITCH & HF", "X: TAPE TIME" };
        case 2:  return { "Y: GAIN (dB) / PAN", "X: DELAY TIME (0..100% T)" };
        default: return { "Y: DECAY & PITCH", "X: ECHO TAIL" };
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
        startTimerHz (40);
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
    phase += 0.012;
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
    g.setColour (juce::Colour (0xff0b0f13).withAlpha (0.96f));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (juce::Colour (0xff343c43));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    auto plot = bounds.reduced (10.0f, 6.0f);
    auto labelRow = plot.removeFromBottom (12.0f);
    auto yLabelRow = plot.removeFromLeft (0.0f); // reserved for the grid origin
    juce::ignoreUnused (yLabelRow);

    const auto axis = axesForTab (tab);
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.setColour (gridColour());
    g.drawText (axis.y, plot.removeFromTop (11.0f).toNearestInt(),
                juce::Justification::topLeft, false);
    // Re-add the label strip so the grid still owns the full plotting area.
    plot = bounds.reduced (10.0f, 6.0f);
    plot.removeFromBottom (12.0f);

    // ------------------------------------------------------------- blueprint grid
    const auto gridArea = plot.reduced (0.0f, 2.0f);
    g.setColour (gridColour().withAlpha (0.13f));
    for (int i = 0; i <= 8; ++i)
    {
        const float x = gridArea.getX() + gridArea.getWidth() * (float) i / 8.0f;
        g.drawVerticalLine (juce::roundToInt (x), gridArea.getY(), gridArea.getBottom());
    }
    for (int i = 0; i <= 4; ++i)
    {
        const float y = gridArea.getY() + gridArea.getHeight() * (float) i / 4.0f;
        g.drawHorizontalLine (juce::roundToInt (y), gridArea.getX(), gridArea.getRight());
    }

    g.setColour (gridColour().withAlpha (0.42f));
    g.drawHorizontalLine (juce::roundToInt (gridArea.getCentreY()),
                          gridArea.getX(), gridArea.getRight());
    g.drawVerticalLine (juce::roundToInt (gridArea.getX()),
                        gridArea.getY(), gridArea.getBottom());
    g.setColour (gridColour().withAlpha (0.30f));
    g.drawRect (gridArea, 1.0f);

    // Small engineering tick labels.
    g.setFont (juce::Font (8.0f, juce::Font::bold));
    g.setColour (gridColour().withAlpha (0.82f));
    g.drawText ("+1", juce::Rectangle<int> ((int) gridArea.getX() + 2, (int) gridArea.getY() + 1, 18, 10),
                juce::Justification::centredLeft, false);
    g.drawText ("0", juce::Rectangle<int> ((int) gridArea.getX() + 2, (int) gridArea.getCentreY() - 5, 12, 10),
                juce::Justification::centredLeft, false);
    g.drawText ("-1", juce::Rectangle<int> ((int) gridArea.getX() + 2, (int) gridArea.getBottom() - 11, 18, 10),
                juce::Justification::centredLeft, false);

    const float centreY = gridArea.getCentreY();
    const float amp = gridArea.getHeight() * 0.38f;

    auto makePath = [&] (const std::vector<float>& samples, float amplitudeScale = 1.0f)
    {
        juce::Path path;
        const float x0 = gridArea.getX() + 4.0f;
        const float width = gridArea.getWidth() - 8.0f;
        const int n = (int) samples.size();
        for (int i = 0; i < n; ++i)
        {
            const float x = x0 + width * (float) i / (float) juce::jmax (1, n - 1);
            const float y = centreY - juce::jlimit (-1.2f, 1.2f, samples[(size_t) i] * amplitudeScale)
                                        * amp;
            if (i == 0) path.startNewSubPath (x, y);
            else path.lineTo (x, y);
        }
        return path;
    };

    auto strokeGlow = [&] (const juce::Path& path, juce::Colour colour)
    {
        g.setColour (colour.withAlpha (0.14f));
        g.strokePath (path, juce::PathStrokeType (4.6f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        g.setColour (colour.withAlpha (0.30f));
        g.strokePath (path, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (1.35f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    };

    const double twoPi = juce::MathConstants<double>::twoPi;
    const float uStep = 1.0f / (float) (sampleCount - 1);

    if (tab == 0)
    {
        // ------------------------------------------------- DRIVE & FAT: running wave
        const int topology = valueInt (params::ADV_SAT_TOPOLOGY, 0);
        const float asym = juce::jlimit (0.0f, 1.0f, value (params::ADV_SAT_ASYM, 0.2f));
        const float bump = juce::jlimit (0.0f, 12.0f, value (params::ADV_POST_BUMP, 0.0f));
        const float fizz = juce::jlimit (3000.0f, 16000.0f, value (params::ADV_FIZZ_TAME, 12000.0f));
        const float drive = 1.25f + 2.9f * asym + 0.55f * (float) topology;
        const float bias = asym * 0.62f;
        const float zero = std::tanh (bias * drive);
        const float lpCoeff = juce::jlimit (0.08f, 0.82f, (fizz - 2500.0f) / 14500.0f);

        std::vector<float> reference ((size_t) sampleCount), shaped ((size_t) sampleCount);
        float lp = 0.0f;
        for (int i = 0; i < sampleCount; ++i)
        {
            const float u = (float) i * uStep;
            const double ph = twoPi * (3.2 * u - phase);
            const float ref = (float) std::sin (ph);
            reference[(size_t) i] = ref;

            float y = std::tanh (drive * (ref + bias)) - zero;
            y /= juce::jmax (0.22f, std::tanh (drive * 1.4f) - zero);
            const float body = (bump / 12.0f) * 0.42f * (float) std::sin (ph * 0.5 + 0.55);
            y += body;
            lp += lpCoeff * (y - lp);
            shaped[(size_t) i] = lp;
        }

        const auto refPath = makePath (reference, 0.78f);
        juce::Path dashed;
        const float dashLengths[] = { 2.2f, 2.6f };
        juce::PathStrokeType (0.8f).createDashedStroke (dashed, refPath, dashLengths, 2);
        g.setColour (juce::Colour (0xff9aa4ad).withAlpha (0.46f));
        g.fillPath (dashed);

        strokeGlow (makePath (shaped), lime());
    }
    else if (tab == 1)
    {
        // ------------------------------------ TAPE & WOW: spring / dropouts / azimuth
        const float wow = juce::jlimit (0.0f, 10.0f, value (params::ADV_WOW_DEPTH, 2.0f));
        const float rate = juce::jlimit (0.2f, 2.0f, value (params::ADV_WOW_RATE, 0.6f));
        const float flutter = juce::jlimit (0.0f, 10.0f, value (params::ADV_FLUTTER_DEPTH, 1.5f));
        const float crinkle = juce::jlimit (0.0f, 10.0f, value (params::ADV_CRINKLE, 0.0f));
        const float azimuth = juce::jlimit (0.0f, 10.0f, value (params::ADV_AZIMUTH, 0.0f));

        std::vector<float> left ((size_t) sampleCount), right ((size_t) sampleCount);
        for (int i = 0; i < sampleCount; ++i)
        {
            const float u = (float) i * uStep;
            double ph = twoPi * (2.6 * u - phase * 1.35);
            ph += 0.58 * (wow / 10.0) * std::sin (twoPi * (u * rate * 1.7 + phase * 0.8));
            ph += 0.060 * (flutter / 10.0) * std::sin (twoPi * u * 21.0);

            const float dropShape = (float) std::sin (twoPi * (float) (u * 8.0 + phase * 2.1));
            const float dropout = 1.0f - (crinkle / 10.0f) * 0.62f
                * std::pow (juce::jmax (0.0f, dropShape), 9.0f);
            const float grit = (crinkle / 10.0f) * 0.16f
                * (float) (std::sin (ph * 23.0) + 0.5 * std::sin (ph * 41.0));

            left[(size_t) i] = ((float) std::sin (ph) + grit) * dropout;
            right[(size_t) i] = ((float) std::sin (ph + 0.16 * (azimuth / 10.0)) + grit * 0.8f)
                              * dropout;
        }

        strokeGlow (makePath (left), lime());
        g.setColour (tapeCyan().withAlpha (0.22f));
        g.strokePath (makePath (right), juce::PathStrokeType (3.8f));
        g.setColour (tapeCyan().withAlpha (0.92f));
        g.strokePath (makePath (right), juce::PathStrokeType (1.1f));

        // L / R legend, kept in the top-right corner of the plot.
        g.setFont (juce::Font (8.5f, juce::Font::bold));
        g.setColour (lime().withAlpha (0.9f));
        g.drawText ("L", juce::Rectangle<int> ((int) gridArea.getRight() - 26,
                                               (int) gridArea.getY() + 2, 10, 10),
                    juce::Justification::centredRight, false);
        g.setColour (tapeCyan().withAlpha (0.9f));
        g.drawText ("R", juce::Rectangle<int> ((int) gridArea.getRight() - 14,
                                               (int) gridArea.getY() + 2, 10, 10),
                    juce::Justification::centredRight, false);
    }
    else if (tab == 2)
    {
        // ------------------------------- HEAD MATRIX: 4-head time / gain / pan chart
        const float spacing = juce::jlimit (0.0f, 3.0f, value (params::P_SPACING, 1.0f));
        const float timeMs = juce::jlimit (50.0f, 2000.0f, value (params::P_TIME, 500.0f));
        const int s0 = juce::jlimit (0, 3, (int) std::floor (spacing));
        const int s1 = juce::jmin (3, s0 + 1);
        const float morph = spacing - (float) s0;
        static const float grids[4][4] = {
            { 0.25f, 0.50f, 0.75f, 1.00f },
            { 1.0f / 3.0f, 0.50f, 2.0f / 3.0f, 1.00f },
            { 0.236f, 0.382f, 0.618f, 1.00f },
            { 0.293f, 0.414f, 0.707f, 1.00f }
        };

        const char* gains[4] = { params::ADV_H1_GAIN, params::ADV_H2_GAIN,
                                 params::ADV_H3_GAIN, params::ADV_H4_GAIN };
        const char* pans[4] = { params::H_PAN_1, params::H_PAN_2,
                                params::H_PAN_3, params::H_PAN_4 };
        const char* offsets[4] = { params::ADV_H1_OFFSET, params::ADV_H2_OFFSET,
                                   params::ADV_H3_OFFSET, params::ADV_H4_OFFSET };
        const char* states[4] = { params::H_PB_1, params::H_PB_2,
                                  params::H_PB_3, params::H_PB_4 };

        const float baseline = gridArea.getBottom() - 15.0f;
        const float usableH = gridArea.getHeight() - 28.0f;

        for (int h = 0; h < 4; ++h)
        {
            const float frac = grids[s0][h] + (grids[s1][h] - grids[s0][h]) * morph;
            const float off = juce::jlimit (-25.0f, 25.0f, value (offsets[h], 0.0f));
            const float shift = juce::jlimit (-0.22f, 0.22f, off / juce::jmax (80.0f, timeMs));
            const float x = gridArea.getX() + 8.0f
                          + (gridArea.getWidth() - 16.0f) * juce::jlimit (0.0f, 1.0f, frac + shift);

            // Dotted canonical spacing grid.
            const float nominalX = gridArea.getX() + 8.0f
                                 + (gridArea.getWidth() - 16.0f) * grids[s0][h];
            for (float y = gridArea.getY() + 4.0f; y < baseline; y += 5.0f)
            {
                g.setColour (gridColour().withAlpha (0.40f));
                g.fillRect (nominalX - 0.5f, y, 1.0f, 2.4f);
            }

            const float gainDb = juce::jlimit (-24.0f, 6.0f, value (gains[h], 0.0f));
            const int mode = juce::jlimit (0, 2, valueInt (states[h], 2));
            const float gain = juce::jmap (gainDb, -24.0f, 6.0f, 0.12f, 1.0f)
                             * (mode == 0 ? 0.20f : mode == 1 ? 0.62f : 1.0f);
            const float height = usableH * juce::jlimit (0.03f, 1.0f, gain);
            const float top = baseline - height;

            // Glowing head impulse.
            g.setColour (lime().withAlpha (mode == 0 ? 0.07f : 0.14f));
            g.fillRoundedRectangle (x - 4.5f, top, 9.0f, height, 3.0f);
            g.setColour (lime().withAlpha (mode == 0 ? 0.22f : 0.92f));
            g.fillRoundedRectangle (x - 1.6f, top, 3.2f, height, 1.6f);
            g.setColour (limeBright().withAlpha (mode == 0 ? 0.18f : 0.75f));
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ x, top }));

            // Echo decay reflections to the right.
            for (int e = 1; e <= 4; ++e)
            {
                const float ex = x + (float) e * (gridArea.getWidth() * 0.045f);
                if (ex > gridArea.getRight() - 3.0f)
                    break;
                const float eh = height * std::exp (-0.55f * (float) e);
                g.setColour (lime().withAlpha ((mode == 0 ? 0.08f : 0.34f) / (float) e));
                g.fillRect (ex, baseline - eh, 1.6f, eh);
            }

            // Pan marker: L / C / R and a small tilt.
            const float pan = juce::jlimit (-1.0f, 1.0f, value (pans[h], 0.0f));
            const float markerX = x + pan * 9.0f;
            const float markerY = top - 8.0f;
            g.setColour (juce::Colour (0xffd7ffb0).withAlpha (mode == 0 ? 0.25f : 0.85f));
            g.drawLine ({ x, top - 2.0f, markerX, markerY }, 1.2f);
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ markerX, markerY }));
            g.setFont (juce::Font (7.5f, juce::Font::bold));
            g.setColour (gridColour().withAlpha (0.95f));
            const auto panText = pan < -0.08f ? "L" : pan > 0.08f ? "R" : "C";
            g.drawText (panText, juce::Rectangle<int> ((int) markerX - 5, (int) markerY - 12, 10, 9),
                        juce::Justification::centred, false);

            // Head name on the baseline.
            g.setColour (lime().withAlpha (mode == 0 ? 0.30f : 0.95f));
            g.setFont (juce::Font (8.5f, juce::Font::bold));
            g.drawText ("H" + juce::String (h + 1),
                        juce::Rectangle<int> ((int) x - 10, (int) baseline + 2, 20, 10),
                        juce::Justification::centred, false);
        }

        g.setColour (gridColour().withAlpha (0.55f));
        g.drawHorizontalLine (juce::roundToInt (baseline), gridArea.getX(), gridArea.getRight());
    }
    else
    {
        // -------------------------------- SPACE & TIME: echo cloud / duck / warp
        const int mode = valueInt (params::ADV_SPACE_MODE, 0);
        const float smear = juce::jlimit (0.0f, 10.0f, value (params::ADV_SMEAR, 0.0f));
        const float duck = juce::jlimit (0.0f, 10.0f, value (params::ADV_DUCKING, 0.0f));
        const float warp = juce::jlimit (0.0f, 10.0f, value (params::P_WARP_AMOUNT, 6.5f));
        const float speed = juce::jlimit (0.05f, 2.0f, value (params::P_WARP_SPEED, 0.28f));

        std::vector<float> tail ((size_t) sampleCount);
        std::vector<float> sub ((size_t) sampleCount);
        const float peakWidth = 0.010f + (smear / 10.0f) * 0.075f;

        for (int i = 0; i < sampleCount; ++i)
        {
            const float u = (float) i * uStep;
            const float warpOffset = (warp / 10.0f) * 0.045f
                                   * std::sin (twoPi * (float) (u * 1.5 + phase * speed * 0.9));
            const float t = juce::jlimit (0.0f, 1.0f, u + warpOffset);

            float envelope = 0.0f;
            for (int k = 0; k < 6; ++k)
            {
                const float centre = 0.085f + 0.145f * (float) k;
                const float d = (t - centre) / peakWidth;
                float amp = std::exp (-0.42f * (float) k) * std::exp (-0.5f * d * d);
                if (duck > 0.01f)
                    amp *= 1.0f - (duck / 10.0f) * 0.75f * std::exp (-1.1f * (float) k);
                envelope += amp;
            }
            envelope = juce::jlimit (0.0f, 1.0f, envelope * 0.92f);

            if (mode == 1)
            {
                // Timeline Smear: keep the diffusion widened but the tail short.
                envelope *= 0.86f;
            }
            else if (mode == 2)
            {
                // Dark Sub-Shimmer: a deep octave-down layer beneath the main tail.
                const float subLayer = 0.34f * std::exp (-1.55f * t)
                                     * (0.55f + 0.45f * std::sin (twoPi * (float) (t * 1.7 + phase * 0.6)));
                sub[(size_t) i] = juce::jmax (0.0f, subLayer);
            }

            tail[(size_t) i] = envelope;
        }

        auto envelopePath = [&] (const std::vector<float>& samples, bool closePath)
        {
            juce::Path p;
            const float x0 = gridArea.getX() + 3.0f;
            const float width = gridArea.getWidth() - 6.0f;
            for (int i = 0; i < sampleCount; ++i)
            {
                const float x = x0 + width * (float) i / (float) (sampleCount - 1);
                const float y = gridArea.getBottom() - 5.0f
                              - samples[(size_t) i] * (gridArea.getHeight() - 20.0f);
                if (i == 0) p.startNewSubPath (x, y);
                else p.lineTo (x, y);
            }
            if (closePath)
            {
                p.lineTo (x0 + width, gridArea.getBottom() - 5.0f);
                p.lineTo (x0, gridArea.getBottom() - 5.0f);
                p.closeSubPath();
            }
            return p;
        };

        if (mode == 2)
        {
            auto subPath = envelopePath (sub, true);
            juce::ColourGradient subGrad (juce::Colour (0xff1e6f7a).withAlpha (0.62f),
                                          gridArea.getCentreX(), gridArea.getBottom(),
                                          juce::Colour (0xff0b1a1d).withAlpha (0.05f),
                                          gridArea.getCentreX(), gridArea.getY(), false);
            g.setGradientFill (subGrad);
            g.fillPath (subPath);
            g.setColour (juce::Colour (0xff58d7d0).withAlpha (0.55f));
            g.strokePath (subPath, juce::PathStrokeType (1.0f));
        }

        auto fill = envelopePath (tail, true);
        juce::ColourGradient tailGrad (lime().withAlpha (0.26f),
                                       gridArea.getCentreX(), gridArea.getBottom(),
                                       lime().withAlpha (0.01f),
                                       gridArea.getCentreX(), gridArea.getY(), false);
        g.setGradientFill (tailGrad);
        g.fillPath (fill);
        strokeGlow (envelopePath (tail, false), lime());

        if (duck > 0.01f)
        {
            const float y = gridArea.getBottom() - 5.0f
                          - (1.0f - duck / 10.0f * 0.55f) * (gridArea.getHeight() - 20.0f) * 0.55f;
            const float dash[] = { 3.0f, 3.0f };
            juce::Path line;
            line.startNewSubPath (gridArea.getX() + 3.0f, y);
            line.lineTo (gridArea.getRight() - 3.0f, y);
            juce::Path dashed;
            juce::PathStrokeType (0.9f).createDashedStroke (dashed, line, dash, 2);
            g.setColour (juce::Colour (0xffffb84d).withAlpha (0.70f));
            g.fillPath (dashed);
            g.setFont (juce::Font (7.5f, juce::Font::bold));
            g.drawText ("DUCK", juce::Rectangle<int> ((int) gridArea.getRight() - 48, (int) y - 10, 42, 9),
                        juce::Justification::centredRight, false);
        }
    }

    // ------------------------------------------------------------- axis captions
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.setColour (gridColour());
    g.drawText ("Y", juce::Rectangle<int> ((int) bounds.getX() + 2,
                                           (int) bounds.getY() + 1, 10, 10),
                juce::Justification::centredLeft, false);
    g.drawText (axis.y, juce::Rectangle<int> ((int) bounds.getX() + 13,
                                              (int) bounds.getY() + 1, 180, 10),
                juce::Justification::centredLeft, false);
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.setColour (gridColour());
    g.drawText ("X", juce::Rectangle<int> ((int) labelRow.getRight() - 12,
                                           (int) labelRow.getY() + 1, 10, 10),
                juce::Justification::centredRight, false);
    g.drawText (axis.x, juce::Rectangle<int> ((int) labelRow.getX(),
                                              (int) labelRow.getY() + 1,
                                              (int) labelRow.getWidth() - 14, 10),
                juce::Justification::centredRight, false);
}

} // namespace volante
