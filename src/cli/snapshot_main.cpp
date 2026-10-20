#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>

#include "processor/VolanteAudioProcessor.h"
#include "processor/VolanteAudioProcessorEditor.h"
#include "processor/ParameterIDs.h"
#include <cmath>

namespace
{
void pumpMessages (int ms = 60)
{
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating())
        mm->runDispatchLoopUntil (ms);
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const bool listParams = argc > 1 && juce::String (argv[1]) == "--list-params";
    const bool tapTest = argc > 1 && juce::String (argv[1]) == "--tap-test";
    const bool uiTest = argc > 1 && juce::String (argv[1]) == "--ui-test";

    auto outDir = juce::File::getCurrentWorkingDirectory().getChildFile ("reports/iter_2E_plots");
    if (argc > 1 && ! juce::String (argv[1]).startsWith ("--"))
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

    pedalEditor->setSize (870, 637);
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

    const auto writeSnap = [&] (const juce::String& name)
    {
        const auto file = outDir.getChildFile (name);
        pedalEditor->writeSnapshotToFile (file);
        std::cout << "wrote " << file.getFullPathName() << "\n";
    };

    const auto writeShot = [&] (const juce::String& name)
    {
        pumpMessages();
        writeSnap (name);
    };

    // --- 2E default state -------------------------------------------------
    // Requirement: default snapshot shows the native lenses ignited.
    pumpMessages();
    pedalEditor->setLedDemoForTest (true);
    pedalEditor->setMeterDemoForTest (true);
    pedalEditor->setTapeVisualizerForTest (false, false);
    writeSnap ("ui_2e_default.png");
    writeSnap ("ui_3_default.png");
    writeSnap ("ui_4_default.png");

    // --- Iteration 4: tape visualiser ------------------------------------
    pedalEditor->setTapeVisualizerForTest (true, true);
    pumpMessages (100);
    writeSnap ("ui_4_tape_visualizer.png");
    pedalEditor->setTapeVisualizerForTest (false, false);
    pumpMessages (40);

    // --- Iteration 3: knob contact shadow comparison --------------------
    pedalEditor->setKnobShadowForTest (true);
    pumpMessages (60);
    writeSnap ("ui_3_shadow_on.png");

    pedalEditor->setKnobShadowForTest (false);
    pumpMessages (60);
    writeSnap ("ui_3_shadow_off.png");

    pedalEditor->setKnobShadowForTest (true);
    pumpMessages (40);

    // --- Iteration 3: Time Warp icon on the pedal ------------------------
    pedalEditor->setTimeWarpForTest (false);
    pumpMessages (80);
    writeSnap ("ui_3_timewarp_off.png");

    pedalEditor->setTimeWarpForTest (true);
    pumpMessages (80);
    writeSnap ("ui_3_timewarp_on.png");

    // --- Iteration 3: head lenses on/off (square-halo regression) --------
    pedalEditor->setHeadStatesForTest (2, 1);
    pumpMessages (60);
    writeSnap ("ui_3_heads_on.png");

    pedalEditor->setHeadStatesForTest (0, 0);
    pumpMessages (60);
    writeSnap ("ui_3_heads_off.png");

    pedalEditor->setHeadStatesForTest (2, 1);
    pedalEditor->setTimeWarpForTest (false);
    pumpMessages (60);

    // --- Iteration 3: host-forced non-standard aspect --------------------
    pedalEditor->setSize (1100, 637);
    writeShot ("ui_3_letterbox.png");
    pedalEditor->setSize (870, 637);
    pumpMessages (40);

    pedalEditor->prepareSnapshotDemo (true);
    writeShot ("ui_2e_help_tooltip.png");
    pedalEditor->prepareSnapshotDemo (false);

    pedalEditor->setLayoutDebugMode (true);
    writeShot ("ui_2e_debug_mode.png");
    pedalEditor->setLayoutDebugMode (false);

    // --- switches: 0 = down, 1 = mid, 2 = up ------------------------------
    // Parameter choices must follow the printed artwork labels:
    //   TYPE  Studio=down, Tape=mid, Drum=up
    //   SPEED Double=down, Norm=mid, Half=up
    const auto setSwitchPosition = [&] (int position)
    {
        const int typeChoice  = position == 0 ? 0 : position == 1 ? 2 : 1;
        const int speedChoice = position == 0 ? 2 : position == 1 ? 1 : 0;
        pedalEditor->setSwitchStatesForTest (typeChoice, speedChoice);
    };

    pedalEditor->setStatus ("Ready");

    setSwitchPosition (0);
    writeShot ("ui_2e_switch_down.png");
    writeShot ("ui_4_switch_down.png");

    setSwitchPosition (1);
    writeShot ("ui_2e_switch_mid.png");
    writeShot ("ui_4_switch_mid.png");

    setSwitchPosition (2);
    writeShot ("ui_2e_switch_up.png");
    writeShot ("ui_4_switch_up.png");

    setSwitchPosition (1);
    pedalEditor->setStatus ("Ready");

    // --- footswitch LEDs --------------------------------------------------
    // The editor timer rewrites the LED states every 33 ms, so force the demo
    // state *after* pumping the message loop and snapshot immediately.
    pumpMessages();
    pedalEditor->setLedDemoForTest (false);
    writeSnap ("ui_2e_leds_off.png");

    pumpMessages();
    pedalEditor->setLedDemoForTest (true);
    writeSnap ("ui_2e_leds_on.png");

    // --- window scaling ---------------------------------------------------
    pedalEditor->setSize (740, 541);
    writeShot ("ui_2e_resized_85pct.png");

    pedalEditor->setSize (1305, 956);
    writeShot ("ui_2e_resized_150pct.png");

    pedalEditor->setSize (870, 637);
    pedalEditor->setStatus ("Ready");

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
