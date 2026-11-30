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
    const bool aboutTest = argc > 1 && juce::String (argv[1]) == "--about-test";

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

    if (aboutTest)
    {
        pedalEditor->clickLogoForTest();
        const bool opened = pedalEditor->isAboutOpenForTest();
        const auto card = pedalEditor->getAboutCardBoundsForTest();
        pedalEditor->closeAboutForTest();
        const bool closed = ! pedalEditor->isAboutOpenForTest();
        std::cout << "{\n"
                  << "  \"opened\": " << (opened ? "true" : "false") << ",\n"
                  << "  \"closed\": " << (closed ? "true" : "false") << ",\n"
                  << "  \"card\": [" << card.getX() << ", " << card.getY() << ", "
                  << card.getWidth() << ", " << card.getHeight() << "],\n"
                  << "  \"pass\": " << ((opened && closed && card.getWidth() > 500.0f) ? "true" : "false")
                  << "\n}\n";
        return 0;
    }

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

    // --- Iteration 6 rebrand / Ping-Pong / 3-tab release UI ----------------
    pumpMessages();
    pedalEditor->setLedDemoForTest (true);
    pedalEditor->setMeterDemoForTest (true);
    pedalEditor->setPingPongForTest (1);
    pedalEditor->markPresetCleanForTest();
    pedalEditor->setAdvancedForTest (0, false);
    writeSnap ("ui_6_default.png");

    for (int mode = 0; mode <= 2; ++mode)
    {
        pedalEditor->setPingPongForTest (mode);
        pumpMessages (80);
        writeSnap ("ui_6_ppong_" + juce::String (mode) + ".png");
    }
    pedalEditor->setPingPongForTest (1);
    pumpMessages (60);

    pedalEditor->markPresetCleanForTest();
    for (int tab = 0; tab < 3; ++tab)
    {
        pedalEditor->setAdvancedForTest (tab, true);
        pumpMessages (300);
        writeSnap ("ui_6_advanced_" + juce::String (tab + 1) + ".png");
    }

    pedalEditor->setAdvancedForTest (0, false);
    pumpMessages (120);

    pedalEditor->clickLogoForTest();
    pumpMessages (90);
    writeSnap ("ui_6_about.png");
    pedalEditor->closeAboutForTest();
    pumpMessages (60);

    // Dirty-preset asterisk: restore Ping-Pong first so the clean shot is
    // truly identical to the Init reference, then change TIME.
    pedalEditor->setPingPongForTest (0);
    pedalEditor->setParameterForTest (volante::params::P_TIME, 500.0f);
    pedalEditor->markPresetCleanForTest();
    pumpMessages (60);
    writeSnap ("ui_6_preset_clean.png");
    pedalEditor->setParameterForTest (volante::params::P_TIME, 777.0f);
    pedalEditor->refreshPresetDirtyForTest();
    std::cout << "dirty=" << (pedalEditor->isPresetDirtyForTest() ? "true" : "false") << "\n";
    pumpMessages (60);
    writeSnap ("ui_6_preset_dirty.png");
    pedalEditor->setParameterForTest (volante::params::P_TIME, 500.0f);
    pedalEditor->refreshPresetDirtyForTest();

    // Help Mode card: large 14.5/13/12 px typography and 8 px corners.
    pedalEditor->prepareSnapshotDemo (true);
    pumpMessages (80);
    writeSnap ("ui_6_help.png");
    pedalEditor->prepareSnapshotDemo (false);
    pumpMessages (40);

    // --- switches: 0 = down, 1 = mid, 2 = up ------------------------------
    const auto setSwitchPosition = [&] (int position)
    {
        const int typeChoice  = position == 0 ? 0 : position == 1 ? 2 : 1;
        const int speedChoice = position == 0 ? 2 : position == 1 ? 1 : 0;
        pedalEditor->setSwitchStatesForTest (typeChoice, speedChoice);
    };

    setSwitchPosition (0);
    writeShot ("ui_5_switch_down.png");
    setSwitchPosition (1);
    writeShot ("ui_5_switch_mid.png");
    setSwitchPosition (2);
    writeShot ("ui_5_switch_up.png");
    setSwitchPosition (1);

    // --- HiDPI scale reference -------------------------------------------
    pedalEditor->setSize (1305, 956);
    writeShot ("ui_5_scale_150.png");
    pedalEditor->setSize (870, 637);
    pumpMessages (80);

    // --- v1.0 showroom renders on designer background colours -------------
    struct BgChoice { const char* hex; const char* name; };
    static const BgChoice backgrounds[] = {
        { "6595B8", "6595b8" }, { "B86765", "b86765" }, { "EFF6EC", "eff6ec" },
        { "E3DAC9", "e3dac9" }, { "F7F1DE", "f7f1de" }, { "8BA7A1", "8ba7a1" },
        { "6593A4", "6593a4" }
    };
    pedalEditor->setAdvancedForTest (0, false);
    pedalEditor->setSize (1740, 1274);
    for (const auto& bg : backgrounds)
    {
        pedalEditor->setShowcaseBackgroundForTest (juce::Colour::fromString (
            juce::String ("ff") + bg.hex));
        pumpMessages (80);
        writeSnap (juce::String ("ui_6_bg_") + bg.name + ".png");
    }
    pedalEditor->setShowcaseBackgroundForTest (juce::Colour (0xffe3dac9));
    pedalEditor->setSize (870, 637);
    pumpMessages (80);

    return 0;
}
