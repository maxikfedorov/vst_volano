#include "ui/PedalCanvas.h"
#include "processor/VolanteAudioProcessor.h"
#include "processor/ParameterIDs.h"
#include "BinaryData.h"
#include "dsp/TempoSync.h"
#include <cmath>

namespace volante
{

PedalCanvas::PedalCanvas (VolanteAudioProcessor& p, LayoutManager& lm)
    : processor (p), layout (lm)
{
    pedalImage = juce::ImageCache::getFromMemory (BinaryData::pedal_bg_v4_png,
                                                  BinaryData::pedal_bg_v4_pngSize);
    buildPedalShadow();
    setOpaque (true);
    createControls();
}

void PedalCanvas::buildPedalShadow()
{
    if (! pedalImage.isValid())
        return;

    pedalShadow = juce::Image (juce::Image::ARGB, pedalImage.getWidth(),
                               pedalImage.getHeight(), true);
    {
        const juce::Image::BitmapData src (pedalImage, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData dst (pedalShadow, juce::Image::BitmapData::writeOnly);

        for (int y = 0; y < pedalImage.getHeight(); ++y)
        {
            for (int x = 0; x < pedalImage.getWidth(); ++x)
            {
                const auto colour = src.getPixelColour (x, y);
                const auto alpha = (juce::uint8) juce::jlimit (0, 255,
                    juce::roundToInt (colour.getAlpha() * 0.30f));
                dst.setPixelColour (x, y, juce::Colours::black.withAlpha (alpha));
            }
        }
    }

    juce::ImageConvolutionKernel kernel (17);
    kernel.createGaussianBlur (7.0f);
    kernel.applyToImage (pedalShadow, pedalShadow, pedalShadow.getBounds());
}

void PedalCanvas::createControls()
{
    auto& apvts = processor.getApvts();

    for (const auto& c : layout.getControls())
    {
        if (c.group == "knobs")
        {
            juce::String suffix;
            if (c.id == params::P_TIME)         suffix = " ms";
            else if (c.id == params::P_REPEATS) suffix = " %";
            else if (c.id == params::P_ECHO_LVL) suffix = " dB";

            auto* knob = knobs.add (new KnobComponent (apvts, c.id, c.label, suffix));

            // Musical default steps; Alt-drag bypasses them for fine tuning.
            if (c.id == params::P_SPACING)
            {
                knob->setSnapToIntegers (true, 0.05);
                knob->setStepSize (1.0);
            }
            else if (c.id == params::P_TIME)
            {
                knob->setStepSize (5.0);
                knob->setShiftDragCallback ([this]
                {
                    const float sync = processor.getParameterValue (params::SYS_TEMPO_SYNC);
                    if (sync <= 0.5f)
                        return;

                    const int division = juce::roundToInt (processor.getParameterValue (params::P_SYNC_DIV));
                    double bpm = 120.0;
                    if (auto* ph = processor.getPlayHead())
                        if (auto pos = ph->getPosition())
                            if (auto hostBpm = pos->getBpm())
                                bpm = juce::jlimit (20.0, 400.0, *hostBpm);

                    const float ms = (float) tempo::millisecondsForDivision (division, bpm);
                    auto setValue = [this] (const char* id, float value)
                    {
                        if (auto* p = processor.getApvts().getParameter (id))
                            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
                                r->setValueNotifyingHost (r->convertTo0to1 (value));
                    };
                    setValue (params::P_TIME, ms);
                    setValue (params::SYS_TEMPO_SYNC, 0.0f);
                    setTempoSync (false);
                });
            }
            else if (c.id == params::P_REPEATS)
                knob->setStepSize (1.0);
            else
                knob->setStepSize (0.1);
            addAndMakeVisible (knob);
        }
        else if (c.group == "toggles")
        {
            juce::StringArray choices { "Off", "Center", "On" };
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (c.id)))
                choices = choice->getAllValueStrings();
            auto* toggle = toggles.add (new ToggleComponent (apvts, c.id, c.label, choices));
            addAndMakeVisible (toggle);
        }
        else if (c.group == "head_buttons")
        {
            const bool feedback = c.id.startsWith ("H_FB");
            auto* head = headButtons.add (new HeadButtonComponent (apvts, c.id, c.label, feedback));
            head->setLensRadiusFraction (1.0f / 3.0f);
            addAndMakeVisible (head);
        }
        else if (c.group == "footswitches")
        {
            if (c.id == params::FS_TAP)
            {
                auto* fs = footswitches.add (new FootswitchComponent (
                    "Tap Tempo", [this] { if (onTap) onTap(); }));
                addAndMakeVisible (fs);
            }
            else
            {
                auto* fs = footswitches.add (new FootswitchComponent (apvts, c.id, c.label));
                addAndMakeVisible (fs);
            }
        }
        else if (c.group == "leds")
        {
            auto colour = juce::Colour (0xff3f9bdd);
            auto* led = leds.add (new LedComponent (colour, c.id));
            led->setLensRadiusFraction (1.0f / 3.0f);
            addAndMakeVisible (led);
        }
    }

    noteIcon = std::make_unique<MusicNoteComponent> (processor.getApvts());
    noteIcon->setSynced (processor.getParameterValue (params::SYS_TEMPO_SYNC) > 0.5f);
    noteIcon->onToggle = [this] (bool synced) { setTempoSync (synced); };
    addAndMakeVisible (*noteIcon);

    timeWarpIcon = std::make_unique<TimeWarpComponent> (processor.getApvts());
    timeWarpIcon->setOn (processor.getParameterValue (params::P_WARP_ON) > 0.5f);
    addAndMakeVisible (*timeWarpIcon);

    pingPongIcon = std::make_unique<PingPongComponent> (processor.getApvts());
    addAndMakeVisible (*pingPongIcon);

    updateTapLeds();
}

void PedalCanvas::rebuildTransform()
{
    auto crop = layout.getSourceCrop (56.0f);
    const float w = (float) getWidth();
    const float h = (float) getHeight();

    transform.crop = crop;
    transform.scale = juce::jmin (w / juce::jmax (1.0f, crop.getWidth()),
                                  h / juce::jmax (1.0f, crop.getHeight()));
    transform.offsetX = (w - crop.getWidth() * transform.scale) * 0.5f;
    transform.offsetY = (h - crop.getHeight() * transform.scale) * 0.5f;
}

void PedalCanvas::resized()
{
    rebuildTransform();
    updateControlBounds();
}

void PedalCanvas::updateControlBounds()
{
    auto place = [this] (juce::Component& comp, const juce::String& id, float radiusScale = 1.0f)
    {
        if (auto* c = layout.find (id))
        {
            const auto centre = transform.toScreen ({ c->x, c->y });
            const int size = juce::jmax (8, juce::roundToInt (2.0f * radiusScale
                                                             * c->radius * transform.scale));
            comp.setBounds (juce::roundToInt (centre.x) - size / 2,
                            juce::roundToInt (centre.y) - size / 2, size, size);
        }
    };

    for (auto* k : knobs)          place (*k, k->getControlId());
    for (auto* t : toggles)        place (*t, t->getControlId());
    // Lenses get a 3x-lens-radius component square so the 2.2x ambient halo
    // can never be clipped by a square edge. Hit-testing remains circular.
    for (auto* h : headButtons)    place (*h, h->getControlId(), 3.0f);
    for (auto* f : footswitches)   place (*f, f->getControlId());
    for (auto* l : leds)           place (*l, l->getControlId(), 3.0f);

    if (noteIcon != nullptr)
    {
        if (auto* c = layout.find (params::P_TIME))
        {
            const auto centre = transform.toScreen ({ c->x + 58.0f, c->y + 76.0f });
            const int size = juce::jmax (10, juce::roundToInt (26.0f * transform.scale));
            noteIcon->setBounds (juce::roundToInt (centre.x) - size / 2,
                                 juce::roundToInt (centre.y) - size / 2, size, size);
        }
    }

    if (timeWarpIcon != nullptr)
    {
        if (auto* c = layout.find (params::P_TIME))
        {
            // Symmetric twin of the music note on the other side of TIME.
            const auto centre = transform.toScreen ({ c->x - 58.0f, c->y + 76.0f });
            const int size = juce::jmax (10, juce::roundToInt (30.5f * transform.scale));
            timeWarpIcon->setBounds (juce::roundToInt (centre.x) - size / 2,
                                     juce::roundToInt (centre.y) - size / 2, size, size);
        }
    }

    if (pingPongIcon != nullptr)
    {
        if (auto* c = layout.find (params::P_TIME))
        {
            // Directly to the right of the music-note icon, same optical size.
            const auto centre = transform.toScreen ({ c->x + 96.0f, c->y + 76.0f });
            const int size = juce::jmax (12, juce::roundToInt (38.0f * transform.scale));
            pingPongIcon->setBounds (juce::roundToInt (centre.x) - size / 2,
                                     juce::roundToInt (centre.y) - size / 2, size, size);
        }
    }
}

void PedalCanvas::drawSourceCrop (juce::Graphics& g, const juce::Image& image,
                                  juce::Rectangle<float> sourceCrop)
{
    if (! image.isValid() || sourceCrop.isEmpty())
        return;

    // The 56 px studio air can extend past the transparent edge of the v4
    // canvas (body bottom + 56 > 1024). Draw only the real source intersection;
    // the missing strip is already the studio background.
    const juce::Rectangle<float> imageBounds (0.0f, 0.0f,
                                              (float) image.getWidth(),
                                              (float) image.getHeight());
    const auto src = sourceCrop.getIntersection (imageBounds);
    if (src.isEmpty())
        return;

    const auto scale = transform.scale;
    const juce::Rectangle<float> dst (
        transform.offsetX + (src.getX() - sourceCrop.getX()) * scale,
        transform.offsetY + (src.getY() - sourceCrop.getY()) * scale,
        src.getWidth() * scale,
        src.getHeight() * scale);

    g.drawImage (image,
                 juce::roundToInt (dst.getX()), juce::roundToInt (dst.getY()),
                 juce::roundToInt (dst.getWidth()), juce::roundToInt (dst.getHeight()),
                 juce::roundToInt (src.getX()), juce::roundToInt (src.getY()),
                 juce::roundToInt (src.getWidth()), juce::roundToInt (src.getHeight()));
}

void PedalCanvas::paint (juce::Graphics& g)
{
    // v3 pedal artwork is transparent; the studio surface defaults to white
    // and can be tinted for high-resolution showroom renders.
    g.fillAll (showcaseBackground);

    if (! pedalImage.isValid())
        return;

    // True alpha-silhouette shadow: no rectangular plate around the pedal.
    if (pedalShadow.isValid())
    {
        g.saveState();
        g.addTransform (juce::AffineTransform::translation (3.0f, 6.0f));
        g.setOpacity (0.72f);
        drawSourceCrop (g, pedalShadow, transform.crop);
        g.setOpacity (1.0f);
        g.restoreState();
    }

    drawSourceCrop (g, pedalImage, transform.crop);
}

void PedalCanvas::paintOverChildren (juce::Graphics& g)
{
    if (spotlightAlpha <= 0.002f || spotlightIds.isEmpty())
        return;

    std::vector<juce::Rectangle<float>> circles;
    circles.reserve ((size_t) spotlightIds.size());
    juce::Rectangle<float> headBlock;
    bool hasHeadBlock = false;

    for (const auto& id : spotlightIds)
    {
        if (id.startsWith ("H_PB") || id.startsWith ("H_FB"))
        {
            const auto r = getControlRectInCanvas (id);
            if (! r.isEmpty())
            {
                headBlock = hasHeadBlock ? headBlock.getUnion (r) : r;
                hasHeadBlock = true;
            }
            continue;
        }

        if (id == params::P_WARP_ON && timeWarpIcon != nullptr)
        {
            circles.push_back (timeWarpIcon->getBounds().toFloat().expanded (3.0f));
            continue;
        }

        if (auto* c = layout.find (id))
        {
            // The layout radius is 60 source px for every pedal knob. A +3 px
            // halo therefore draws a circle at R = 63 source px, exactly on the
            // knob contour, instead of a rectangle that cut through the printed
            // labels underneath.
            const auto centre = transform.toScreen ({ c->x, c->y });
            const float radius = (c->radius + 3.0f) * transform.scale;
            circles.push_back (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f)
                                   .withCentre (centre));
        }
    }

    if (hasHeadBlock)
        headBlock = headBlock.expanded (7.0f);

    if (circles.empty() && ! hasHeadBlock)
        return;

    juce::Path mask;
    mask.addRectangle (getLocalBounds().toFloat());
    for (const auto& circle : circles)
        mask.addEllipse (circle);
    if (hasHeadBlock)
        mask.addRoundedRectangle (headBlock, 10.0f);
    mask.setUsingNonZeroWinding (false);

    g.setColour (juce::Colour (10, 12, 14).withAlpha (0.52f * spotlightAlpha));
    g.fillPath (mask);

    // Soft halos: no hard rectangle, just a luminous ring around the control.
    for (const auto& circle : circles)
    {
        g.setColour (juce::Colour (0xff5fa9e6).withAlpha (0.055f * spotlightAlpha));
        g.fillEllipse (circle.expanded (5.0f));

        g.setColour (juce::Colour (0xff5fa9e6).withAlpha (0.22f * spotlightAlpha));
        g.drawEllipse (circle, 5.0f);
        g.setColour (juce::Colour (0xff89bce6).withAlpha (0.86f * spotlightAlpha));
        g.drawEllipse (circle, 1.7f);
        g.setColour (juce::Colour (0xffcfe8fb).withAlpha (0.55f * spotlightAlpha));
        g.drawEllipse (circle.reduced (0.8f), 0.8f);
    }

    if (hasHeadBlock)
    {
        // The only rectangular spotlight is the unified 4x2 head-button block
        // on the HEAD MATRIX tab.
        g.setColour (juce::Colour (0xff5fa9e6).withAlpha (0.055f * spotlightAlpha));
        g.fillRoundedRectangle (headBlock.expanded (5.0f), 12.0f);
        g.setColour (juce::Colour (0xff5fa9e6).withAlpha (0.22f * spotlightAlpha));
        g.drawRoundedRectangle (headBlock, 10.0f, 5.0f);
        g.setColour (juce::Colour (0xff89bce6).withAlpha (0.86f * spotlightAlpha));
        g.drawRoundedRectangle (headBlock, 10.0f, 1.7f);
    }
}


KnobComponent* PedalCanvas::getKnob (const juce::String& id) const
{
    for (auto* knob : knobs)
        if (knob->getControlId() == id)
            return knob;
    return nullptr;
}

void PedalCanvas::setTempoSync (bool sync)
{
    const int state = sync ? 1 : 0;
    if (tempoSyncState == state)
        return;
    tempoSyncState = state;

    if (noteIcon != nullptr)
        noteIcon->setSynced (sync);

    if (auto* timeKnob = getKnob (params::P_TIME))
    {
        if (sync)
        {
            timeKnob->rebindTo (params::P_SYNC_DIV, true);
            timeKnob->setStepSize (1.0);
            timeKnob->setTextValueSuffix ({});
            timeKnob->setValueFormatter ([] (double v)
            {
                return juce::String (tempo::nameForDivision (juce::roundToInt (v)));
            });
        }
        else
        {
            timeKnob->rebindTo (params::P_TIME, false);
            timeKnob->setStepSize (5.0);
            timeKnob->setTextValueSuffix (" ms");
            timeKnob->setValueFormatter ([] (double v)
            {
                return juce::String (v, 1);
            });
        }
    }
}

void PedalCanvas::setHelpMode (bool shouldHelp)
{
    helpMode = shouldHelp;

    auto helpFor = [] (const juce::String& id) -> juce::String
    {
        if (id == params::P_REC_LVL)
            return "REC LEVEL - Magnetic Drive\n0 is clean headroom; turning up compresses peaks, adds 2nd/3rd harmonics around 200-800 Hz and thickens the low-mid body. The loop stays bounded.\nShift+Click: Reset | Alt+Drag: Fine Tune";
        if (id == params::P_MECH)
            return "MECHANICS - Tape Motion\n0 is a perfectly stable transport. Higher values deepen slow Wow, fast Flutter and random Crinkle, making pitch and repeats drift like a worn tape.\nShift+Click: Reset | Alt+Drag: Fine Tune";
        if (id == params::P_WEAR)
            return "WEAR - Magnetic Highs\n0 keeps a 14 kHz loop ceiling; 10 closes it to about 1.2 kHz. Each repeat gets darker and softer, with a gentle magnetic-head resonance.\nShift+Click: Reset | Alt+Drag: Fine Tune";
        if (id == params::P_LOW_CUT)
            return "LOW CUT - Loop Sub Control\n20 Hz leaves the full sub-bass in the loop; 380 Hz removes rumble and makes every repeat tight and mid-focused.\nShift+Click: Reset | Alt+Drag: Fine Tune";
        if (id == params::P_TIME)
            return "TIME - Head 4 Delay\n50 ms is a short slap; 2000 ms is a long ambient trail. With SYNC on, the knob selects 1/16 to 1/1 note divisions at the host BPM.\nShift+Click: Reset | Alt+Drag: Fine Tune";
        if (id == params::P_SPACING)
            return "SPACING - Head Timing Geometry\nEven is a classic 1/4, 1/2, 3/4, 1 delay grid; Triplet, Golden and Silver ratios spread the four heads into complex polyrhythms.\nShift+Click: Reset | Alt+Drag: Fine Tune";
        if (id == params::P_REPEATS)
            return "REPEATS - Feedback\n0 is a single echo; 95% is long and dense; above 100% the loop approaches warm self-oscillation, limited by the EnergyGuard.\nShift+Click: Reset | Alt+Drag: Fine Tune";
        if (id == params::P_SPRING)
            return "SPRING - Space Amount\n0 is a dry delay. Higher values blend in Warm Cloud, Timeline Smear or Dark Sub-Shimmer, adding diffusion, width and a dark ambient tail.\nShift+Click: Reset | Alt+Drag: Fine Tune";
        if (id == params::P_ECHO_LVL)
            return "ECHO LEVEL - Wet Master\n-12 dB hides the echo under the dry signal; 0 dB is unity; +6 dB pushes the wet repeats forward without changing feedback.\nShift+Click: Reset | Alt+Drag: Fine Tune";
        if (id == params::P_TYPE)
            return "TYPE - Record Character\nStudio is open and tight; Drum adds strong even-harmonic bite and low-mid compression; Tape is dark, rounded and magnetic. Switching is clickless.";
        if (id == params::P_SPEED)
            return "SPEED - Tape Speed\nHalf doubles all head times and darkens the Wear ceiling; Double halves the times and opens the high end. Normal is the reference transport.";
        if (id.startsWith ("H_PB"))
            return id + " - Playback Head\nOff mutes the tap, Half plays at -6 dB, Full plays at unity. Click cycles it; Shift+Click steps backward.";
        if (id.startsWith ("H_FB"))
            return id + " - Feedback Head\nRoutes this head back into the record path. Enabling several heads creates interacting polyrhythmic feedback and longer, more complex tails.";
        if (id == params::FS_ON)
            return "ON - Soft Bypass\nCloses the input to the tape while the delay and space tails continue.";
        if (id == params::FS_FAV)
            return "FAVORITE - Infinite Hold\nRamps feedback to 106% and freezes the tape into warm oscillation.";
        if (id == params::FS_TAP)
            return "TAP - Tap Tempo\nClick twice or more to set the delay time from the average interval.";
        return {};
    };

    for (auto* k : knobs)          k->setTooltip (helpMode ? helpFor (k->getControlId()) : juce::String());
    for (auto* t : toggles)        t->setTooltip (helpMode ? helpFor (t->getControlId()) : juce::String());
    for (auto* h : headButtons)    h->setTooltip (helpMode ? helpFor (h->getControlId()) : juce::String());
    for (auto* f : footswitches)   f->setTooltip (helpMode ? helpFor (f->getControlId()) : juce::String());

    if (noteIcon != nullptr)
        noteIcon->setTooltip (helpMode
            ? "TIME NOTE - Tempo Sync\nBright: note divisions locked to host BPM. Dim: free milliseconds. Click or Shift-drag TIME to switch."
            : juce::String());

    if (timeWarpIcon != nullptr)
        timeWarpIcon->setTooltip (helpMode
            ? "TIME WARP - Whammy Modulator\nBright: the tape time is slowly compressed and stretched. Dim: bypassed. Click to toggle."
            : juce::String());

    if (pingPongIcon != nullptr)
        pingPongIcon->setTooltip (helpMode
            ? "PING-PONG - Stereo Head Pattern\nClick to cycle Off -> R-L-R-L (white) -> L-R-L-R (sky blue). Head pans are crossfaded over 20 ms, so switching while playing is clickless."
            : juce::String());
}

void PedalCanvas::refreshLayout()
{
    updateControlBounds();
    repaint();
}

void PedalCanvas::updateTapLeds()
{
    auto& apvts = processor.getApvts();
    auto value = [&apvts] (const char* id)
    {
        if (auto* p = apvts.getRawParameterValue (id))
            return p->load();
        return 0.0f;
    };

    for (auto* led : leds)
    {
        if (led->getControlId() == "FS_ON_LED")
            led->setOn (value (params::FS_ON) > 0.5f);
        else if (led->getControlId() == "FS_FAV_LED")
            led->setOn (value (params::FS_FAV) > 0.5f);
    }
}

void PedalCanvas::setTapLed (bool shouldBeOn)
{
    for (auto* led : leds)
        if (led->getControlId() == "FS_TAP_LED")
            led->setOn (shouldBeOn);
}

void PedalCanvas::setAllLedsForTest (bool shouldBeOn)
{
    for (auto* led : leds)
        led->setOn (shouldBeOn);
}

void PedalCanvas::setKnobShadowForTest (bool shouldBeVisible)
{
    for (auto* knob : knobs)
        knob->setContactShadowVisible (shouldBeVisible);
}

void PedalCanvas::setShowcaseBackground (juce::Colour colour)
{
    showcaseBackground = colour;
    repaint();
}

juce::Rectangle<float> PedalCanvas::getControlRectInCanvas (const juce::String& id) const
{
    if (id == params::P_WARP_ON && timeWarpIcon != nullptr)
        return timeWarpIcon->getBounds().toFloat().expanded (4.0f);

    if (auto* c = layout.find (id))
    {
        const auto centre = transform.toScreen ({ c->x, c->y });
        const float radius = c->radius * transform.scale * 1.12f;
        return juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre);
    }
    return {};
}

juce::Point<float> PedalCanvas::getControlCentreInCanvas (const juce::String& id) const
{
    return getControlRectInCanvas (id).getCentre();
}

juce::Point<float> PedalCanvas::getLassoOriginForDrawerTop (int drawerTopInMainContent) const
{
    return { (float) getWidth() * 0.5f, (float) (drawerTopInMainContent - getY()) };
}

void PedalCanvas::setAdvancedHighlight (const juce::StringArray& controlIds,
                                        float strength,
                                        juce::Point<float> lassoOriginCanvasCoords)
{
    spotlightIds = controlIds;
    spotlightStrength = juce::jlimit (0.0f, 1.0f, strength);
    lassoOrigin = lassoOriginCanvasCoords;

    juce::Point<float> sum;
    int count = 0;
    for (const auto& id : spotlightIds)
    {
        const auto r = getControlRectInCanvas (id);
        if (! r.isEmpty())
        {
            sum += r.getCentre();
            ++count;
        }
    }
    if (count > 0)
        lassoTarget = sum / (float) count;

    if (! lassoInitialised)
    {
        lassoHead = lassoTarget;
        lassoInitialised = true;
    }

    if ((spotlightStrength > 0.001f || spotlightAlpha > 0.001f) && count > 0)
        startTimerHz (60);
    repaint();
}

void PedalCanvas::clearAdvancedHighlight()
{
    spotlightStrength = 0.0f;
    if (spotlightAlpha > 0.001f)
        startTimerHz (60);
    else
        repaint();
}

void PedalCanvas::timerCallback()
{
    constexpr float smoothing = 0.28f;
    spotlightAlpha += (spotlightStrength - spotlightAlpha) * smoothing;
    lassoHead += (lassoTarget - lassoHead) * smoothing;

    if (std::abs (spotlightStrength - spotlightAlpha) < 0.004f
        && lassoHead.getDistanceFrom (lassoTarget) < 0.3f)
    {
        spotlightAlpha = spotlightStrength;
        lassoHead = lassoTarget;
        stopTimer();
    }

    repaint();
}

} // namespace volante
