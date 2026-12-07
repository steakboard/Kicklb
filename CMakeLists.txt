cmake_minimum_required(VERSION 3.22)

# Statically link the MSVC runtime so the VST3 runs without any "Visual C++ Redistributable".
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "")

project(KickLab VERSION 1.0.0)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.8
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(KickLabAssets SOURCES
    Assets/robot_head.png Assets/robot_torso.png
    Assets/robot_handl.png Assets/robot_handr.png
    Assets/robot_footl.png Assets/robot_footr.png)

juce_add_plugin(KickLab
    COMPANY_NAME "KickLab Audio"
    BUNDLE_ID "audio.kicklab.KickLab"
    PLUGIN_MANUFACTURER_CODE KLab
    PLUGIN_CODE Kck1
    FORMATS VST3 Standalone
    PRODUCT_NAME "KICK LAB"
    DESCRIPTION "Creative kick drum synthesizer and processor"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth)

target_sources(KickLab PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_features(KickLab PRIVATE cxx_std_17)
target_compile_definitions(KickLab PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(KickLab
    PRIVATE
        KickLabAssets
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Optional headless test (no audio device needed): cmake -DKICKLAB_BUILD_TESTS=ON
option(KICKLAB_BUILD_TESTS "Build the headless KickLab test" OFF)
if(KICKLAB_BUILD_TESTS)
    juce_add_console_app(KickLabTest PRODUCT_NAME "KickLabTest")
    target_sources(KickLabTest PRIVATE
        Tests/KickLabTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_features(KickLabTest PRIVATE cxx_std_17)
    target_compile_definitions(KickLabTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(KickLabTest
        PRIVATE KickLabAssets juce::juce_audio_utils juce::juce_audio_processors
                juce::juce_audio_formats juce::juce_dsp juce::juce_gui_extra
        PUBLIC juce::juce_recommended_config_flags)
endif()
