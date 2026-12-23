cmake_minimum_required(VERSION 3.22)

project(MateoVocalSuite VERSION 1.3.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(MATEO_BUILD_TESTS "Build standalone C++ DSP smoke test" OFF)
set(JUCE_TAG "8.0.4" CACHE STRING "Git tag or branch of juce-framework/JUCE")

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        ${JUCE_TAG}
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# Grafika okna i czcionki wbudowane we wtyczke
file(GLOB MATEO_SKIN CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Resources/skin/*
    ${CMAKE_CURRENT_SOURCE_DIR}/Resources/fonts/*.ttf)
juce_add_binary_data(MateoVocalSuiteAssets SOURCES ${MATEO_SKIN})

juce_add_plugin(MateoVocalSuite
    COMPANY_NAME                "Mateo Audio"
    COMPANY_WEBSITE             "https://mateoaudio.local"
    COMPANY_EMAIL               "studio@mateoaudio.local"
    PLUGIN_MANUFACTURER_CODE    Mtao
    PLUGIN_CODE                 MVcs
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "Mateo Vocal Suite"
    BUNDLE_ID                   com.mateoaudio.mateovocalsuite
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx "Pitch Shift" EQ Dynamics Reverb Delay
)

target_sources(MateoVocalSuite
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
)

target_include_directories(MateoVocalSuite
    PRIVATE
        Source
        Source/DSP
)

target_compile_definitions(MateoVocalSuite
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        NOMINMAX
)

if(MSVC)
    target_compile_options(MateoVocalSuite PRIVATE /utf-8 /W3 /permissive-)
else()
    target_compile_options(MateoVocalSuite PRIVATE -Wall -Wextra)
endif()

target_link_libraries(MateoVocalSuite
    PRIVATE
        MateoVocalSuiteAssets
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(MATEO_BUILD_TESTS)
    enable_testing()
    add_executable(MateoDspSmokeTest tests/dsp_smoke_test.cpp)
    target_include_directories(MateoDspSmokeTest PRIVATE Source/DSP)
    add_test(NAME DspSmokeTest COMMAND MateoDspSmokeTest)
endif()
