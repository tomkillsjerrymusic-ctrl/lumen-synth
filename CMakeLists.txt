cmake_minimum_required(VERSION 3.22)

project(Lumen VERSION 0.6.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- JUCE (GPLv3 while this project is open source) -------------------------
include(FetchContent)
FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.17-security
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(juce)

# ---- Plug-in ---------------------------------------------------------------
juce_add_plugin(Lumen
    COMPANY_NAME            "Lumen Audio"          # placeholder
    PLUGIN_MANUFACTURER_CODE Lmna
    PLUGIN_CODE             Lmn1
    PRODUCT_NAME            "Lumen"
    BUNDLE_ID               com.lumenaudio.lumen
    FORMATS                 VST3 Standalone
    IS_SYNTH                TRUE
    NEEDS_MIDI_INPUT        TRUE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    VST3_CATEGORIES         Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE
)

set(LUMEN_SOURCES
    source/FactoryPresets.cpp
    source/Parameters.cpp
    source/PresetManager.cpp
    source/PluginProcessor.cpp
    source/PluginEditor.cpp
    source/dsp/Arpeggiator.cpp
    source/dsp/FxChain.cpp
    source/dsp/Resynth.cpp
    source/dsp/Spectral.cpp
    source/dsp/SpectralOscillator.cpp
    source/dsp/Voice.cpp
    source/dsp/Wavetable.cpp
    source/ui/Displays.cpp
    source/ui/EasyPage.cpp
    source/ui/FxPanels.cpp
    source/ui/PresetBar.cpp
    source/ui/PatchBay.cpp
    source/ui/ModKnob.cpp
    source/ui/ModMatrix.cpp
    source/ui/ParamSection.cpp
    source/ui/Panels.cpp
    source/ui/Widgets.cpp
)

target_sources(Lumen PRIVATE ${LUMEN_SOURCES})

# The spectral sine banks need float re-association to vectorise their sum.
if (MSVC)
    set_source_files_properties(source/dsp/SpectralOscillator.cpp PROPERTIES COMPILE_OPTIONS "/fp:fast")
else()
    # GCC / Clang (Linux, macOS): the same permission, without -ffast-math's
    # assumption that NaN and infinity never occur.
    set_source_files_properties(source/dsp/SpectralOscillator.cpp PROPERTIES
        COMPILE_OPTIONS "-fno-math-errno;-fno-trapping-math;-fno-signed-zeros;-fassociative-math")
endif()

target_include_directories(Lumen PRIVATE source)

target_compile_definitions(Lumen PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(Lumen
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ---- Offline render test ------------------------------------------------------
# Compiles the plug-in sources directly into a console app (no host needed).
juce_add_console_app(LumenRenderTest PRODUCT_NAME "LumenRenderTest")
target_sources(LumenRenderTest PRIVATE tests/RenderTest.cpp ${LUMEN_SOURCES})
target_include_directories(LumenRenderTest PRIVATE source)
target_compile_definitions(LumenRenderTest PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JucePlugin_Name="Lumen"
    JucePlugin_VersionString="${PROJECT_VERSION}"
)
target_link_libraries(LumenRenderTest PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)
