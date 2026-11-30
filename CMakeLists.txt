cmake_minimum_required(VERSION 3.22)
project(VOLANO VERSION 1.2.1 LANGUAGES C CXX)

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
# Release SIMD-friendly code generation. Deliberately no -march=native/-mavx2:
# the public Windows VST3 must run on every x86-64 CPU.
if (NOT MSVC)
    target_compile_options(volante_dsp PRIVATE
        $<$<CONFIG:Release>:-O3>
        $<$<CONFIG:Release>:-fno-math-errno>
        $<$<CONFIG:Release>:-ffp-contract=fast>)
endif()

# ---------------------------------------------------------------------------
# 2. Embedded UI assets (PNG + layout.json).
# ---------------------------------------------------------------------------
juce_add_binary_data(VolanteAssets SOURCES
    assets/pedal_bg.png
    assets/pedal_bg_dark.png
    assets/pedal_bg_v2.png
    assets/pedal_bg_v3.png
    assets/pedal_bg_v4.png
    assets/ppong.png
    assets/ppong_icon.png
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
    src/ui/PingPongComponent.cpp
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
if (NOT MSVC)
    target_compile_options(volante_ui PRIVATE
        $<$<CONFIG:Release>:-O3>
        $<$<CONFIG:Release>:-fno-math-errno>)
endif()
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

juce_add_plugin(VOLANO
    COMPANY_NAME "FEDOROV"
    PLUGIN_MANUFACTURER_CODE Fdrv
    PLUGIN_CODE Vlno
    PRODUCT_NAME "VOLANO"
    ICON_BIG assets/volano_icon.png
    ICON_SMALL assets/volano_icon.png
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST ${VOLANTE_VST3_AUTO_MANIFEST}
)
target_sources(VOLANO PRIVATE src/processor/PluginEntry.cpp)
target_link_libraries(VOLANO PRIVATE volante_ui)
target_compile_definitions(VOLANO PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="VOLANO"
    JUCE_APPLICATION_VERSION_STRING="1.2.1"
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

# Release stripping: shrink the Windows binaries but keep the VST3 exports.
if (CMAKE_CROSSCOMPILING AND CMAKE_STRIP)
    foreach(_volano_target VOLANO_VST3 VOLANO_Standalone)
        if (TARGET ${_volano_target})
            add_custom_command(TARGET ${_volano_target} POST_BUILD
                COMMAND ${CMAKE_STRIP} --strip-unneeded "$<TARGET_FILE:${_volano_target}>"
                COMMENT "Stripping ${_volano_target} release binary")
        endif()
    endforeach()
endif()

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

    # Saturation loop-gain probe (Iteration 7 calibration gate).
    add_executable(sat_probe src/cli/sat_probe.cpp)
    target_link_libraries(sat_probe PRIVATE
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
