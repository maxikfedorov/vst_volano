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
    pedalImage = juce::ImageCache::getFromMemory (BinaryData::pedal_bg_v3_png,
                                                  BinaryData::pedal_bg_v3_pngSize);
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
            auto colour = juce::Colour (0xff52e038);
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
}

void PedalCanvas::paint (juce::Graphics& g)
{
    // v3 pedal artwork is transparent; the studio surface defaults to white
    // and can be tinted for high-resolution showroom renders.
    g.fillAll (showcaseBackground);

    if (! pedalImage.isValid())
        return;

    const auto dest = juce::Rectangle<float> (
        transform.offsetX, transform.offsetY,
        transform.crop.getWidth() * transform.scale,
        transform.crop.getHeight() * transform.scale);

    // True alpha-silhouette shadow: no rectangular plate around the pedal.
    if (pedalShadow.isValid())
    {
        const auto shadowDest = dest.translated (3.0f, 6.0f);
        g.setOpacity (0.72f);
        g.drawImage (pedalShadow,
                     juce::roundToInt (shadowDest.getX()), juce::roundToInt (shadowDest.getY()),
                     juce::roundToInt (shadowDest.getWidth()), juce::roundToInt (shadowDest.getHeight()),
                     juce::roundToInt (transform.crop.getX()), juce::roundToInt (transform.crop.getY()),
                     juce::roundToInt (transform.crop.getWidth()), juce::roundToInt (transform.crop.getHeight()));
        g.setOpacity (1.0f);
    }
    g.drawImage (pedalImage,
                 (int) std::lround (dest.getX()), (int) std::lround (dest.getY()),
                 (int) std::lround (dest.getWidth()), (int) std::lround (dest.getHeight()),
                 (int) std::lround (transform.crop.getX()), (int) std::lround (transform.crop.getY()),
                 (int) std::lround (transform.crop.getWidth()), (int) std::lround (transform.crop.getHeight()));

}

void PedalCanvas::paintOverChildren (juce::Graphics& g)
{
    if (spotlightAlpha > 0.002f && ! spotlightIds.isEmpty())
    {
        std::vector<juce::Rectangle<float>> holes;
        holes.reserve ((size_t) spotlightIds.size());
        for (const auto& id : spotlightIds)
        {
            const auto r = getControlRectInCanvas (id);
            if (! r.isEmpty())
                holes.push_back (r.expanded (5.0f));
        }

        if (! holes.empty())
        {
            juce::Path mask;
            mask.addRectangle (getLocalBounds().toFloat());
            for (const auto& hole : holes)
                mask.addRoundedRectangle (hole, juce::jmin (12.0f, hole.getHeight() * 0.5f));
            mask.setUsingNonZeroWinding (false);
            g.setColour (juce::Colour (10, 12, 14).withAlpha (0.52f * spotlightAlpha));
            g.fillPath (mask);

            for (const auto& hole : holes)
            {
                g.setColour (juce::Colour (0xff88f050).withAlpha (0.25f * spotlightAlpha));
                g.drawRoundedRectangle (hole, 10.0f, 5.0f);
                g.setColour (juce::Colour (0xff88f050).withAlpha (0.78f * spotlightAlpha));
                g.drawRoundedRectangle (hole, 10.0f, 1.6f);
            }

            // Iteration 5b: the lasso connector is intentionally parked. The
            // spotlight windows and rings remain, but the line from the drawer
            // to the controls is disabled until the interaction is revisited.
            constexpr bool drawAdvancedLasso = false;
            if (drawAdvancedLasso && lassoInitialised)
            {
                const float midY = (lassoOrigin.y + lassoHead.y) * 0.5f;
                juce::Path lasso;
                lasso.startNewSubPath (lassoOrigin);
                lasso.cubicTo (lassoOrigin.x, midY, lassoHead.x, midY,
                               lassoHead.x, lassoHead.y);
                g.setColour (juce::Colour (0xff88f050).withAlpha (0.25f * spotlightAlpha));
                g.strokePath (lasso, juce::PathStrokeType (5.0f,
                              juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (juce::Colour (0xff88f050).withAlpha (0.92f * spotlightAlpha));
                g.strokePath (lasso, juce::PathStrokeType (2.0f,
                              juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (juce::Colour (0xffb8ff9a).withAlpha (0.9f * spotlightAlpha));
                g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (lassoHead));
            }
        }
    }

    if (! debugMode)
        return;

    g.saveState();

    // 50 px design grid.
    g.setColour (juce::Colour (0xff39d9ff).withAlpha (0.20f));
    for (float x = 0.0f; x <= layout.getDesignWidth(); x += 50.0f)
    {
        const auto p0 = transform.toScreen ({ x, 0.0f });
        const auto p1 = transform.toScreen ({ x, layout.getDesignHeight() });
        g.drawLine ({ p0, p1 }, (int) x % 100 == 0 ? 1.0f : 0.5f);
    }
    for (float y = 0.0f; y <= layout.getDesignHeight(); y += 50.0f)
    {
        const auto p0 = transform.toScreen ({ 0.0f, y });
        const auto p1 = transform.toScreen ({ layout.getDesignWidth(), y });
        g.drawLine ({ p0, p1 }, (int) y % 100 == 0 ? 1.0f : 0.5f);
    }

    g.setFont (11.0f);
    for (const auto& c : layout.getControls())
    {
        const auto centre = transform.toScreen ({ c.x, c.y });
        const float r = c.radius * transform.scale;
        const bool selected = c.id == selectedId;

        g.setColour (selected ? juce::Colour (0xffffd54a) : juce::Colour (0xffff4fc8));
        g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (centre),
                       selected ? 2.5f : 1.2f);
        g.drawLine (centre.x - 6.0f, centre.y, centre.x + 6.0f, centre.y, 1.0f);
        g.drawLine (centre.x, centre.y - 6.0f, centre.x, centre.y + 6.0f, 1.0f);

        const auto text = c.id + "  (" + juce::String (juce::roundToInt (c.x)) + ","
                        + juce::String (juce::roundToInt (c.y)) + ")  R="
                        + juce::String (juce::roundToInt (c.radius));
        const float textWidth = juce::Font (11.0f).getStringWidthFloat (text) + 10.0f;
        float labelX = centre.x + r + 4.0f;
        if (labelX + textWidth > (float) getWidth() - 4.0f)
            labelX = centre.x - r - textWidth - 4.0f;
        const juce::Rectangle<float> labelRect (labelX, centre.y - 9.0f, textWidth, 17.0f);
        g.setColour (juce::Colour (0xff141619).withAlpha (0.82f));
        g.fillRoundedRectangle (labelRect, 3.0f);
        g.setColour (selected ? juce::Colour (0xffffe082) : juce::Colour (0xffd8f7ff));
        g.drawText (text, labelRect.reduced (5.0f, 0.0f),
                    juce::Justification::centredLeft, false);
    }

    g.setColour (juce::Colour (0xff141619).withAlpha (0.78f));
    g.fillRoundedRectangle (8.0f, 8.0f, 360.0f, 24.0f, 5.0f);
    g.setColour (juce::Colour (0xffb8f06a));
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText ("LAYOUT DEBUG  |  drag = move  |  wheel = radius  |  Ctrl+S = save",
                juce::Rectangle<int> (14, 10, 350, 20), juce::Justification::centredLeft, true);

    g.restoreState();
}

ControlLayout* PedalCanvas::hitTest (juce::Point<float> screenPoint)
{
    ControlLayout* best = nullptr;
    float bestDist = 1.0e9f;

    for (auto& c : layout.getControls())
    {
        const auto centre = transform.toScreen ({ c.x, c.y });
        const float r = juce::jmax (10.0f, c.radius * transform.scale) + 7.0f;
        const float d = centre.getDistanceFrom (screenPoint);
        if (d <= r && d < bestDist)
        {
            bestDist = d;
            best = &c;
        }
    }
    return best;
}

void PedalCanvas::mouseDown (const juce::MouseEvent& e)
{
    if (auto* top = getTopLevelComponent())
        top->grabKeyboardFocus();

    if (! debugMode)
        return;

    if (auto* c = hitTest (e.position))
    {
        selectedId = c->id;
        dragStart = e.position;
        controlStart = { c->x, c->y };
        radiusStart = c->radius;
        if (onStatus)
            onStatus ("Selected " + c->id + " - drag to move, wheel to resize");
    }
    else
    {
        selectedId.clear();
        if (onStatus)
            onStatus ("No control selected");
    }
    repaint();
}

void PedalCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (! debugMode || selectedId.isEmpty())
        return;

    if (auto* c = layout.find (selectedId))
    {
        const auto delta = (e.position - dragStart) / juce::jmax (0.0001f, transform.scale);
        c->x = juce::jlimit (0.0f, layout.getDesignWidth(), controlStart.x + delta.x);
        c->y = juce::jlimit (0.0f, layout.getDesignHeight(), controlStart.y + delta.y);
        updateControlBounds();
        if (onStatus)
            onStatus (c->id + "  x=" + juce::String (juce::roundToInt (c->x))
                      + "  y=" + juce::String (juce::roundToInt (c->y))
                      + "  R=" + juce::String (juce::roundToInt (c->radius)));
        repaint();
    }
}

void PedalCanvas::mouseUp (const juce::MouseEvent&)
{
}

void PedalCanvas::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (! debugMode || selectedId.isEmpty())
        return;

    if (auto* c = layout.find (selectedId))
    {
        c->radius = juce::jlimit (6.0f, 120.0f, radiusStart + wheel.deltaY * 30.0f);
        radiusStart = c->radius;
        updateControlBounds();
        if (onStatus)
            onStatus (c->id + "  R=" + juce::String (juce::roundToInt (c->radius)));
        repaint();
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
}

void PedalCanvas::setDebugMode (bool shouldBeDebug)
{
    if (debugMode == shouldBeDebug)
        return;

    debugMode = shouldBeDebug;
    setChildClicksEnabled (! debugMode);
    selectedId.clear();
    repaint();
}

void PedalCanvas::setChildClicksEnabled (bool enabled)
{
    for (auto* k : knobs)        k->setInterceptsMouseClicks (enabled, enabled);
    for (auto* t : toggles)      t->setInterceptsMouseClicks (enabled, enabled);
    for (auto* h : headButtons)  h->setInterceptsMouseClicks (enabled, enabled);
    for (auto* f : footswitches) f->setInterceptsMouseClicks (enabled, enabled);
    for (auto* l : leds)         l->setInterceptsMouseClicks (false, false);
    if (noteIcon != nullptr)     noteIcon->setInterceptsMouseClicks (enabled, enabled);
    if (timeWarpIcon != nullptr) timeWarpIcon->setInterceptsMouseClicks (enabled, enabled);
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
