#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>

#include "processor/VolanteAudioProcessor.h"
#include "processor/VolanteAudioProcessorEditor.h"
#include "processor/ParameterIDs.h"
#include <cmath>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const bool listParams = argc > 1 && juce::String (argv[1]) == "--list-params";
    const bool tapTest = argc > 1 && juce::String (argv[1]) == "--tap-test";
    const bool uiTest = argc > 1 && juce::String (argv[1]) == "--ui-test";

    auto outDir = juce::File::getCurrentWorkingDirectory().getChildFile ("reports/iter_1B_plots");
    if (argc > 1 && juce::String (argv[1]) != "--save-layout"
        && juce::String (argv[1]) != "--tap-test"
        && juce::String (argv[1]) != "--ui-test")
        outDir = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1]));

    if (! outDir.exists() && ! outDir.createDirectory().wasOk())
    {
        std::cerr << "Cannot create output directory: " << outDir.getFullPathName() << "\n";
        return 2;
    }

    volante::VolanteAudioProcessor processor;
    processor.prepareToPlay (48000.0, 512);

    if (listParams)
    {
        for (auto* p : processor.getParameters())
        {
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                std::cout << rp->getParameterID() << " | " << rp->getName (64) << "\n";
        }
        return 0;
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* pedalEditor = dynamic_cast<volante::VolanteAudioProcessorEditor*> (editor.get());
    if (pedalEditor == nullptr)
    {
        std::cerr << "Unexpected editor type\n";
        return 3;
    }

    pedalEditor->setSize (986, 716);
    pedalEditor->setVisible (true);

    if (uiTest)
    {
        pedalEditor->setTempoSyncForTest (true);
        const auto syncText = pedalEditor->getTimeKnobTextForTest();
        pedalEditor->setTempoSyncForTest (false);
        const auto freeText = pedalEditor->getTimeKnobTextForTest();

        std::cout << "{\n"
                  << "  \"sync_display\": \"" << syncText << "\",\n"
                  << "  \"free_display\": \"" << freeText << "\",\n"
                  << "  \"pass\": " << ((syncText.indexOf ("ms") < 0
                                           && freeText.contains ("ms")) ? "true" : "false")
                  << "\n}\n";
        return 0;
    }

    if (tapTest)
    {
        auto readTime = [&processor]
        {
            return processor.getParameterValue (volante::params::P_TIME);
        };

        double t = 1000.0;
        pedalEditor->handleTapTempoAt (t);          // first click
        t += 500.0; pedalEditor->handleTapTempoAt (t);
        const float afterSecond = readTime();
        t += 500.0; pedalEditor->handleTapTempoAt (t);
        t += 500.0; pedalEditor->handleTapTempoAt (t);
        const float afterFourth = readTime();
        t += 3000.0; pedalEditor->handleTapTempoAt (t); // new series
        const float afterReset = readTime();

        std::cout << "{\n"
                  << "  \"after_second_click\": " << afterSecond << ",\n"
                  << "  \"after_fourth_click\": " << afterFourth << ",\n"
                  << "  \"after_gap_reset\": " << afterReset << ",\n"
                  << "  \"pass\": " << ((std::abs (afterSecond - 500.0f) < 1.0f
                                           && std::abs (afterFourth - 500.0f) < 1.0f
                                           && std::abs (afterReset - 500.0f) < 1.0f) ? "true" : "false")
                  << "\n}\n";
        return 0;
    }

    const auto defaultFile = outDir.getChildFile ("ui_2d_default.png");
    pedalEditor->writeSnapshotToFile (defaultFile);
    std::cout << "wrote " << defaultFile.getFullPathName() << "\n";

    pedalEditor->prepareSnapshotDemo (true);
    const auto helpFile = outDir.getChildFile ("ui_2d_help_tooltip.png");
    pedalEditor->writeSnapshotToFile (helpFile);
    std::cout << "wrote " << helpFile.getFullPathName() << "\n";
    pedalEditor->prepareSnapshotDemo (false);

    pedalEditor->setLayoutDebugMode (true);
    const auto debugFile = outDir.getChildFile ("ui_2d_debug_mode.png");
    pedalEditor->writeSnapshotToFile (debugFile);
    std::cout << "wrote " << debugFile.getFullPathName() << "\n";

    pedalEditor->setLayoutDebugMode (false);
    pedalEditor->setStatus ("Ready");

    pedalEditor->setSize (870, 632);
    const auto scaled75 = outDir.getChildFile ("ui_2d_resized_75pct.png");
    pedalEditor->writeSnapshotToFile (scaled75);
    std::cout << "wrote " << scaled75.getFullPathName() << "\n";

    pedalEditor->setSize (1450, 1053);
    const auto scaled125 = outDir.getChildFile ("ui_2d_resized_125pct.png");
    pedalEditor->writeSnapshotToFile (scaled125);
    std::cout << "wrote " << scaled125.getFullPathName() << "\n";

    pedalEditor->setSize (986, 716);

    for (int i = 1; i + 1 < argc; ++i)
    {
        if (juce::String (argv[i]) == "--save-layout")
        {
            auto target = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[i + 1]));
            pedalEditor->saveLayoutToFile (target);
            std::cout << "saved layout " << target.getFullPathName() << "\n";
        }
    }
    return 0;
}
