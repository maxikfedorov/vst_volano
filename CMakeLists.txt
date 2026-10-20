cmake_minimum_required(VERSION 3.22)
project(VolanteClone VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)

add_subdirectory(external/JUCE)

# ---------------------------------------------------------------------------
# 1. DSP core: no GUI, no APVTS; shared by plugin and headless CLI.
# ---------------------------------------------------------------------------
add_library(volante_dsp STATIC
    src/dsp/HeadMatrix.cpp
    src/dsp/TapeModulation.cpp
    src/dsp/LoopFilters.cpp
    src/dsp/EnergyGuard.cpp
    src/dsp/SaturationModule.cpp
    src/dsp/MultiHeadDelayLine.cpp
    src/dsp/SpaceModule.cpp
    src/dsp/VolanteEngine.cpp
)
target_include_directories(volante_dsp PUBLIC src)
set_target_properties(volante_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(volante_dsp PUBLIC
    juce::juce_audio_basics
    juce::juce_dsp
    juce::juce_core
)
target_compile_definitions(volante_dsp PUBLIC
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
)

# ---------------------------------------------------------------------------
# 2. Embedded UI assets (PNG + layout.json).
# ---------------------------------------------------------------------------
juce_add_binary_data(VolanteAssets SOURCES
    assets/pedal_bg.png
    assets/pedal_bg_dark.png
    assets/pedal_bg_v2.png
    assets/pedal_bg_v3.png
    assets/knob_clean.png
    assets/switch_up_clean.png
    assets/switch_mid_clean.png
    assets/switch_down_clean.png
    assets/arrow_undo.png
    assets/arrow_redo.png
    assets/save.png
    assets/time_warp.png
    assets/pedal_icon.png
    assets/pedal_icon_adv.png
    assets/layout.json
)
set_target_properties(VolanteAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------------------
# 3. Processor + parameters + UI library (also used by the snapshot tool).
# ---------------------------------------------------------------------------
add_library(volante_ui STATIC
    src/processor/VolanteAudioProcessor.cpp
    src/processor/ParameterLayout.cpp
    src/ui/PedalLookAndFeel.cpp
    src/ui/SpriteMipCache.cpp
    src/ui/ModernKnobComponent.cpp
    src/ui/SegmentedControl.cpp
    src/ui/AdvancedDrawerComponent.cpp
    src/ui/WaveformPreviewComponent.cpp
    src/ui/AboutOverlayComponent.cpp
    src/ui/PedalIconButton.cpp
    src/ui/LayoutManager.cpp
    src/ui/KnobComponent.cpp
    src/ui/ToggleComponent.cpp
    src/ui/HeadButtonComponent.cpp
    src/ui/FootswitchComponent.cpp
    src/ui/LedComponent.cpp
    src/ui/GlyphButton.cpp
    src/ui/LevelMeterComponent.cpp
    src/ui/TapeVisualizerComponent.cpp
    src/ui/MusicNoteComponent.cpp
    src/ui/TimeWarpComponent.cpp
    src/ui/AdvancedPanel.cpp
    src/ui/PedalCanvas.cpp
    src/processor/VolanteAudioProcessorEditor.cpp
)
target_include_directories(volante_ui PUBLIC src)
set_target_properties(volante_ui PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(volante_ui PUBLIC
    volante_dsp
    VolanteAssets
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_gui_basics
    juce::juce_gui_extra
)
target_compile_definitions(volante_ui PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

# ---------------------------------------------------------------------------
# 4. Windows VST3 + Standalone plugin.
#    VST3_AUTO_MANIFEST is disabled only for cross builds (the helper is a
#    Windows .exe and cannot run in WSL).
# ---------------------------------------------------------------------------
set(VOLANTE_VST3_AUTO_MANIFEST TRUE)
if (CMAKE_CROSSCOMPILING)
    set(VOLANTE_VST3_AUTO_MANIFEST FALSE)
endif()

juce_add_plugin(VolanteClone
    COMPANY_NAME "Fedorov"
    PLUGIN_MANUFACTURER_CODE Fdrv
    PLUGIN_CODE Vlnt
    PRODUCT_NAME "VolanteClone"
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST ${VOLANTE_VST3_AUTO_MANIFEST}
)
target_sources(VolanteClone PRIVATE src/processor/PluginEntry.cpp)
target_link_libraries(VolanteClone PRIVATE volante_ui)
target_compile_definitions(VolanteClone PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="VolanteClone"
    JUCE_APPLICATION_VERSION_STRING="1.1.0"
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

# The cross build cannot execute the Windows manifest helper during the build,
# so build it as a separate tool. deploy_vst3.sh runs it under Wine and falls
# back gracefully when Wine/helper is unavailable.
if (CMAKE_CROSSCOMPILING)
    _juce_add_vst3_manifest_helper_target()
endif()

# ---------------------------------------------------------------------------
# 5. Native Linux headless renderer (never built for the Windows cross build).
# ---------------------------------------------------------------------------
if (NOT CMAKE_CROSSCOMPILING)
    add_executable(volante_cli src/cli/main.cpp)
    target_link_libraries(volante_cli PRIVATE
        volante_dsp
        juce::juce_audio_formats
        juce::juce_recommended_config_flags
    )

    # Offscreen GUI renderer: produces report snapshots without Ableton.
    add_executable(volante_ui_snapshot src/cli/snapshot_main.cpp)
    target_link_libraries(volante_ui_snapshot PRIVATE
        volante_ui
        juce::juce_gui_extra
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
    )
endif()
