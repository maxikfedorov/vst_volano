#include "ui/PedalCanvas.h"
#include "processor/VolanteAudioProcessor.h"
#include "processor/ParameterIDs.h"
#include "BinaryData.h"
#include <cmath>

namespace volante
{

PedalCanvas::PedalCanvas (VolanteAudioProcessor& p, LayoutManager& lm)
    : processor (p), layout (lm)
{
    pedalImage = juce::ImageCache::getFromMemory (BinaryData::pedal_bg_dark_png,
                                                  BinaryData::pedal_bg_dark_pngSize);
    setOpaque (true);
    createControls();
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

            auto* knob = knobs.add (new KnobComponent (apvts, c.id, c.label, suffix));
            if (c.id == params::P_SPACING)
                knob->setSnapToIntegers (true, 0.05);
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
            auto colour = c.id == "FS_TAP_LED" ? juce::Colour (0xff6fe3ff)
                                               : juce::Colour (0xffb8f06a);
            auto* led = leds.add (new LedComponent (colour, c.id));
            addAndMakeVisible (led);
        }
    }

    updateTapLeds();
}

void PedalCanvas::rebuildTransform()
{
    auto crop = layout.getSourceCrop (24.0f);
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
    auto place = [this] (juce::Component& comp, const juce::String& id)
    {
        if (auto* c = layout.find (id))
        {
            const auto centre = transform.toScreen ({ c->x, c->y });
            const int size = juce::jmax (8, juce::roundToInt (2.0f * c->radius * transform.scale));
            comp.setBounds (juce::roundToInt (centre.x) - size / 2,
                            juce::roundToInt (centre.y) - size / 2, size, size);
        }
    };

    for (auto* k : knobs)          place (*k, k->getControlId());
    for (auto* t : toggles)        place (*t, t->getControlId());
    for (auto* h : headButtons)    place (*h, h->getControlId());
    for (auto* f : footswitches)   place (*f, f->getControlId());
    for (auto* l : leds)           place (*l, l->getControlId());
}

void PedalCanvas::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff141619));

    if (! pedalImage.isValid())
        return;

    const auto dest = juce::Rectangle<float> (
        transform.offsetX, transform.offsetY,
        transform.crop.getWidth() * transform.scale,
        transform.crop.getHeight() * transform.scale);

    // Ambient shadow under the pedal photograph.
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (dest.expanded (7.0f), 22.0f);

    g.setOpacity (1.0f);
    g.drawImage (pedalImage,
                 (int) std::lround (dest.getX()), (int) std::lround (dest.getY()),
                 (int) std::lround (dest.getWidth()), (int) std::lround (dest.getHeight()),
                 (int) std::lround (transform.crop.getX()), (int) std::lround (transform.crop.getY()),
                 (int) std::lround (transform.crop.getWidth()), (int) std::lround (transform.crop.getHeight()));

    // Very light edge shading; keep the pedal photo bright and readable.
    g.setColour (juce::Colours::black.withAlpha (0.10f));
    g.drawRoundedRectangle (dest, 18.0f, 2.0f);
}

void PedalCanvas::paintOverChildren (juce::Graphics& g)
{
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

} // namespace volante
