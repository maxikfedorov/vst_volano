#include "ui/MusicNoteComponent.h"
#include "processor/ParameterIDs.h"

namespace volante
{

MusicNoteComponent::MusicNoteComponent (juce::AudioProcessorValueTreeState& apvts)
    : state (apvts)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    if (auto* p = state.getRawParameterValue (params::SYS_TEMPO_SYNC))
        synced = p->load() > 0.5f;
}

void MusicNoteComponent::setSynced (bool shouldBeSynced)
{
    if (synced != shouldBeSynced)
    {
        synced = shouldBeSynced;
        repaint();
    }
}

void MusicNoteComponent::mouseDown (const juce::MouseEvent&)
{
    const bool next = ! synced;
    if (auto* parameter = state.getParameter (params::SYS_TEMPO_SYNC))
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            ranged->setValueNotifyingHost (ranged->convertTo0to1 (next ? 1.0f : 0.0f));
    setSynced (next);
    if (onToggle)
        onToggle (next);
}

void MusicNoteComponent::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void MusicNoteComponent::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void MusicNoteComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const auto cx = bounds.getCentreX();
    const auto cy = bounds.getCentreY();
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    if (hovered)
    {
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.fillEllipse (bounds.reduced (1.0f));
    }

    const auto ink = juce::Colours::white.withAlpha (synced ? 1.0f : 0.25f);
    g.setColour (ink);

    // Eighth note: oval head, stem and one flag.
    const float headW = r * 0.62f;
    const float headH = r * 0.42f;
    juce::Rectangle<float> head (cx - r * 0.52f, cy + r * 0.28f, headW, headH);
    g.fillEllipse (head);

    g.drawLine (cx + r * 0.05f, cy + r * 0.44f,
                cx + r * 0.05f, cy - r * 0.82f, juce::jmax (1.5f, r * 0.13f));

    juce::Path flag;
    flag.startNewSubPath (cx + r * 0.05f, cy - r * 0.82f);
    flag.quadraticTo (cx + r * 0.72f, cy - r * 0.52f,
                      cx + r * 0.42f, cy - r * 0.05f);
    g.strokePath (flag, juce::PathStrokeType (juce::jmax (1.5f, r * 0.13f),
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
}

} // namespace volante
