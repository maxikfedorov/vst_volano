#include "processor/VolanteAudioProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new volante::VolanteAudioProcessor();
}
