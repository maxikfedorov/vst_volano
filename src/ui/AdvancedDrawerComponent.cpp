#include "ui/AdvancedDrawerComponent.h"
#include "ui/ModernKnobComponent.h"
#include "ui/SegmentedControl.h"
#include "processor/ParameterIDs.h"
#include "dsp/TempoSync.h"

#include <cmath>

namespace volante
{
namespace
{
juce::String pct (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; }
juce::String hz (double v) { return juce::String (juce::roundToInt (v)) + " Hz"; }
juce::String db (double v) { return juce::String (v, 1) + " dB"; }
juce::String ms (double v) { return juce::String (v, 1) + " ms"; }
juce::String panText (double v)
{
    const int p = juce::roundToInt (v * 100.0);
    if (p == 0) return "C";
    return p < 0 ? ("L " + juce::String (-p)) : ("R " + juce::String (p));
}
juce::String azimuthText (double v) { return juce::String (v * 4.5, 1) + juce::String::fromUTF8 (" \xc2\xb5s"); }
juce::String oneDecimal (double v) { return juce::String (v, 1); }

} // namespace

AdvancedDrawerComponent::AdvancedDrawerComponent (juce::AudioProcessorValueTreeState& apvts)
    : state (apvts)
{
    setOpaque (false);
    setPaintingIsUnclipped (false);

    for (int i = 0; i < numTabs; ++i)
    {
        auto& tab = tabs[(size_t) i];
        tab.setButtonText (tabNames[(size_t) i]);
        tab.setClickingTogglesState (false);
        tab.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        tab.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1a1f24));
        tab.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffa9e36b));
        tab.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffaeb7b0));
        tab.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff12160f));
        tab.onClick = [this, i] { setTab (i); };
        addAndMakeVisible (tab);
    }

    preview = std::make_unique<WaveformPreviewComponent> (state);
    addAndMakeVisible (*preview);

    buildPages();
    setTab (0);
    setVisible (false);

    if (auto* p = state.getParameter (params::SYS_TEMPO_SYNC))
    {
        tempoSyncAttachment = std::make_unique<juce::ParameterAttachment> (
            *p, [this] (float v) { updateWarpSpeedBinding (v > 0.5f); });
        tempoSyncAttachment->sendInitialUpdate();
    }
}

void AdvancedDrawerComponent::buildPages()
{
    for (int i = 0; i < numTabs; ++i)
    {
        auto* page = pages.add (new juce::Component());
        addChildComponent (page);
    }

    auto addKnob = [this] (int pageIndex, const char* id, const char* name,
                           const char* suffix, int x, int y, int w, int h,
                           const juce::String& tooltip, bool compact = false,
                           std::function<juce::String (double)> formatter = {})
    {
        auto* knob = new ModernKnobComponent (state, id, name, suffix, compact);
        if (formatter)
            knob->setValueFormatter (std::move (formatter));
        knob->setBounds (x, y, w, h);
        pages[pageIndex]->addAndMakeVisible (knob);
        if (juce::String (id) == params::P_WARP_SPEED)
            warpSpeedKnob = knob;
        helpEntries.push_back ({ knob, tooltip });
    };

    auto addSegment = [this] (int pageIndex, const char* id, const char* name,
                              juce::StringArray choices, int x, int y, int w, int h,
                              const juce::String& tooltip)
    {
        auto* segment = new SegmentedControl (state, id, name, std::move (choices));
        segment->setBounds (x, y, w, h);
        pages[pageIndex]->addAndMakeVisible (segment);
        helpEntries.push_back ({ segment, tooltip });
    };

    // ------------------------------------------------------ DRIVE & FAT
    addSegment (0, params::ADV_SAT_TOPOLOGY, "SAT TOPOLOGY",
                { "Tape JA", "Moog Fat", "Thall Tight" },
                0, 2, 330, 44,
                "SAT TOPOLOGY\nTape JA: magnetic Jiles-Atherton hysteresis with soft tape compression.\n"
                "Moog Fat: asymmetric tube/diode stage with strong even harmonics.\n"
                "Thall Tight: tight low band with an aggressive high-band ladder.");
    addKnob (0, params::ADV_SAT_ASYM, "ASYMMETRY (2f)", " %", 0, 56, 132, 134,
             "ASYMMETRY (2f)\n0% is almost symmetric and produces mostly odd harmonics. "
             "100% adds a strong positive bias: the waveform becomes lopsided, with fat second-harmonic "
             "content, more low-mid body and a softer, rounder top.",
             false, pct);
    addKnob (0, params::ADV_PRE_TIGHT, "PRE-TIGHT CUT", "", 138, 56, 132, 134,
             "PRE-TIGHT CUT\nA 12 dB/oct high-pass before the saturator. Lower values let sub-bass "
             "drive the nonlinearity (more intermodulation, heavier low end). Higher values keep the "
             "bass out, tightening the distortion and clearing the midrange.",
             false, hz);
    addKnob (0, params::ADV_POST_BUMP, "SUB WEIGHT (75Hz)", "", 276, 56, 132, 134,
             "SUB WEIGHT (75 Hz)\nA resonant magnetic head bump after saturation. 0 dB is neutral; "
             "+12 dB adds a deep 70-80 Hz chest thump and makes repeats feel physically larger.",
             false, db);
    addKnob (0, params::ADV_FIZZ_TAME, "LADDER CUTOFF", "", 414, 56, 132, 134,
             "LADDER CUTOFF\n4-pole Moog-style low-pass after saturation. 16 kHz keeps the harmonics open "
             "and bright; 3 kHz turns the distortion into a dark, woolly wall with no digital fizz.",
             false, hz);

    // ------------------------------------------------------ TAPE & WOW
    addKnob (1, params::ADV_WOW_DEPTH, "WOW DEPTH", "", 0, 8, 128, 182,
             "WOW DEPTH\nSlow capstan drift. At 0 the tape is perfectly stable; at 10 the pitch "
             "breathes by several cents, producing a dreamy, seasick flutter.",
             false, oneDecimal);
    addKnob (1, params::ADV_WOW_RATE, "WOW RATE", "", 136, 8, 128, 182,
             "WOW RATE\nSpeed of the slow pitch drift, 0.2-2.5 Hz. Low rates feel like a worn "
             "capstan; high rates approach a gentle chorus.",
             false, hz);
    addKnob (1, params::ADV_FLUTTER_DEPTH, "FLUTTER", "", 272, 8, 128, 182,
             "FLUTTER\nFast 18 Hz tape flutter. Small amounts add analogue shimmer and make "
             "the repeats feel less digital; large amounts sound like a failing transport.",
             false, oneDecimal);
    addKnob (1, params::ADV_CRINKLE, "CRINKLE & DROPS", "", 408, 8, 128, 182,
             "CRINKLE & DROPS\nStochastic friction and dropouts. 0 is clean; 10 introduces random "
             "micro level dips and high-frequency loss as the tape loses contact.",
             false, oneDecimal);
    addKnob (1, params::ADV_AZIMUTH, "STEREO AZIMUTH", "", 544, 8, 128, 182,
             juce::String::fromUTF8 ("STEREO AZIMUTH\nTilts the magnetic head: up to 45 \xc2\xb5s of L/R time offset plus a sinc-like high-frequency shelf. 0 is perfectly aligned; 45 \xc2\xb5s is wide and dark."),
             false, azimuthText);

    // ------------------------------------------------------ HEAD MATRIX
    for (int h = 0; h < 4; ++h)
    {
        const char* gainIds[4] = { params::ADV_H1_GAIN, params::ADV_H2_GAIN,
                                   params::ADV_H3_GAIN, params::ADV_H4_GAIN };
        const char* panIds[4] = { params::H_PAN_1, params::H_PAN_2,
                                  params::H_PAN_3, params::H_PAN_4 };
        const char* offsetIds[4] = { params::ADV_H1_OFFSET, params::ADV_H2_OFFSET,
                                     params::ADV_H3_OFFSET, params::ADV_H4_OFFSET };
        const int x = h * 170;
        addKnob (2, gainIds[h], "GAIN", "", x, 0, 158, 60,
                 "HEAD GAIN\nPer-head playback level, -24..+6 dB. Use it to balance the four "
                 "taps or to fade a head completely out.", true, db);
        addKnob (2, panIds[h], "PAN", "", x, 62, 158, 60,
                 "HEAD PAN\nConstant-power stereo position of this head. L100/R100 spreads "
                 "the four repeats across the stereo field.", true, panText);
        addKnob (2, offsetIds[h], "OFFSET", "", x, 124, 158, 60,
                 "HEAD OFFSET\nFine delay offset, -25..+25 ms. Positive values push this head "
                 "later; negative values pull it earlier for odd polyrhythms.", true, ms);
    }

    // ------------------------------------------------------ SPACE & TIME
    addSegment (3, params::ADV_SPACE_MODE, "SPACE ALGORITHM",
                { "Warm Cloud", "Timeline Smear", "Dark Sub-Shimmer" },
                0, 2, 340, 44,
                "SPACE ALGORITHM\nWarm Cloud: the classic dark diffuser.\n"
                "Timeline Smear: short all-passes diffuse transients without a long tail.\n"
                "Dark Sub-Shimmer: an octave-down dual-head grain shifter for cinematic sub ambience.");
    addSegment (3, params::P_WARP_MODE, "WARP MODE",
                { "Smooth LFO", "Snap Back", "Random Snap" },
                348, 2, 340, 44,
                "WARP MODE\nSmooth LFO: the classic slow Whammy sine.\n"
                "Snap Back: sudden delay-time jumps followed by a smooth exponential return.\n"
                "Random Snap: random direction plus occasional skipped grid steps (or randomized intervals in free mode).");
    addKnob (3, params::ADV_SMEAR, "SMEAR DIFFUSION", "", 0, 56, 150, 132,
             "SMEAR DIFFUSION\nTimeline Smear diffusion depth. 0 is dry; 10 dissolves picks "
             "and keys into a dense velvet texture while keeping the tail short.",
             false, oneDecimal);
    addKnob (3, params::ADV_DUCKING, "DUCKING", "", 158, 56, 150, 132,
             "DUCKING\nAttenuates the space tail while the dry input is loud. 0 leaves the "
             "reverb fully open; 10 keeps busy playing articulate and pushes the tail back.",
             false, oneDecimal);
    addKnob (3, params::P_WARP_AMOUNT, "WARP DEPTH", "", 316, 56, 150, 132,
             "WARP DEPTH\nDepth of the Whammy-style delay-time dive. 0 is off; 10 stretches "
             "the tape dramatically and bends the repeats down in pitch.",
             false, oneDecimal);
    addKnob (3, params::P_WARP_SPEED, "WARP SPEED", "", 474, 56, 150, 132,
             "WARP SPEED / DIV\nFree mode: LFO or snap rate in Hz, 0.05-2.0 Hz. "
             "When the note icon next to TIME is active this knob becomes WARP DIV and locks "
             "the warp grid to a musical note value (1/16 ... 1/1) at the host BPM.",
             false, hz);
}

void AdvancedDrawerComponent::updateWarpSpeedBinding (bool tempoSynced)
{
    if (warpSpeedKnob == nullptr)
        return;

    if (tempoSynced)
    {
        // The note icon next to TIME also puts WARP SPEED on the musical grid.
        warpSpeedKnob->setDisplayName ("WARP DIV");
        warpSpeedKnob->rebindTo (params::P_WARP_SYNC_DIV, {},
            [] (double v) { return juce::String (tempo::nameForDivision (juce::roundToInt (v))); });
    }
    else
    {
        warpSpeedKnob->setDisplayName ("WARP SPEED");
        warpSpeedKnob->rebindTo (params::P_WARP_SPEED, " Hz",
            [] (double v) { return juce::String (v, 1); });
    }
}

void AdvancedDrawerComponent::setTab (int index)
{
    selectedTab = juce::jlimit (0, numTabs - 1, index);
    for (int i = 0; i < numTabs; ++i)
    {
        tabs[(size_t) i].setToggleState (i == selectedTab, juce::dontSendNotification);
        tabs[(size_t) i].setColour (juce::TextButton::buttonColourId,
            i == selectedTab ? juce::Colour (0xffa9e36b) : juce::Colour (0xff1a1f24));
        tabs[(size_t) i].setColour (juce::TextButton::textColourOffId,
            i == selectedTab ? juce::Colour (0xff12160f) : juce::Colour (0xffaeb7b0));
        if (pages[i] != nullptr)
            pages[i]->setVisible (i == selectedTab);
    }
    if (preview != nullptr)
        preview->setTab (selectedTab);
    if (onStateChanged)
        onStateChanged (selectedTab, progress);
    repaint();
}

void AdvancedDrawerComponent::setOpen (bool shouldOpen, bool animate)
{
    if (open == shouldOpen && ! animating)
        return;

    open = shouldOpen;
    if (open)
        setVisible (true);

    if (! animate)
    {
        progress = open ? 1.0f : 0.0f;
        animPhase = 1.0f;
        animStartProgress = progress;
        animating = false;
        stopTimer();
        updateAnimationBounds();
        setVisible (open);
        if (onStateChanged)
            onStateChanged (selectedTab, progress);
        return;
    }

    animStartProgress = progress;
    animPhase = 0.0f;
    animating = true;
    lastTickMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

void AdvancedDrawerComponent::setOpenImmediate (bool shouldOpen, int tab)
{
    setTab (tab);
    setOpen (shouldOpen, false);
}

void AdvancedDrawerComponent::updateAnimationBounds()
{
    const int h = drawerHeight();
    const int y = juce::roundToInt (637.0f - progress * (float) h);
    setBounds (0, y, 870, h);
    if (onStateChanged)
        onStateChanged (selectedTab, progress);
}

void AdvancedDrawerComponent::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const double dt = juce::jlimit (0.0, 0.05, (now - lastTickMs) / 1000.0);
    lastTickMs = now;

    animPhase = juce::jlimit (0.0f, 1.0f, animPhase + (float) (dt / 0.180));
    const float eased = 1.0f - std::pow (1.0f - animPhase, 3.0f);
    const float target = open ? 1.0f : 0.0f;
    progress = animStartProgress + (target - animStartProgress) * eased;
    updateAnimationBounds();

    if (animPhase >= 1.0f)
    {
        progress = target;
        animating = false;
        stopTimer();
        updateAnimationBounds();
        if (! open)
        {
            visibleProgress = false;
            setVisible (false);
        }
    }
}

void AdvancedDrawerComponent::setHelpMode (bool shouldHelp)
{
    for (auto& entry : helpEntries)
        if (auto* client = dynamic_cast<juce::SettableTooltipClient*> (entry.first))
            client->setTooltip (shouldHelp ? entry.second : juce::String());
}

void AdvancedDrawerComponent::resized()
{
    for (int i = 0; i < numTabs; ++i)
        tabs[(size_t) i].setBounds (8, 14 + i * 48, 142, 40);

    for (int i = 0; i < pages.size(); ++i)
        pages[i]->setBounds (165, 14, 690, 190);

    if (preview != nullptr)
        preview->setBounds (165, 204, 690, 72);
}

void AdvancedDrawerComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour (22, 25, 29).withAlpha (0.92f));
    g.fillRect (bounds);

    g.setColour (juce::Colour (0xff3a4048));
    g.fillRect (0.0f, 0.0f, bounds.getWidth(), 1.5f);
    g.setColour (juce::Colour (0xff2a3036));
    g.fillRect (158.0f, 10.0f, 1.0f, bounds.getHeight() - 20.0f);

    g.setColour (juce::Colour (0xff88938b));
    g.setFont (juce::Font (8.0f, juce::Font::bold));
    g.drawText ("ADVANCED", 10, bounds.getHeight() - 16.0f, 140, 12,
                juce::Justification::centredLeft, false);
}

} // namespace volante
