cmake_minimum_required(VERSION 3.22)
project(BLACKHOLE VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BH_DSP_ONLY "Build dependency-free DSP tests only" OFF)

if(BH_DSP_ONLY)
    enable_testing()
    add_executable(BH_DSPTests Tests/DSPTests.cpp)
    target_include_directories(BH_DSPTests PRIVATE Source)
    add_test(NAME DSPTests COMMAND BH_DSPTests)
    return()
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(BLACKHOLE
    COMPANY_NAME "D.A Production"
    BUNDLE_ID com.daproduction.blackhole
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Dapr
    PLUGIN_CODE Blkh
    FORMATS VST3 AU
    PRODUCT_NAME "BLACKHOLE")

target_sources(BLACKHOLE PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(BLACKHOLE PRIVATE Source)

# Embed the reference design image as the static base background.
# Dynamic elements (rotating pointers, value text, LED states, preset name,
# animated ring glow) are drawn on top of this base in the editor paint.
juce_add_binary_data(BLACKHOLE_BINDATA
    NAMESPACE BinaryData
    HEADER_NAME BinaryData.h
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/Assets/Reference/Reference.jpg)
target_link_libraries(BLACKHOLE PRIVATE BLACKHOLE_BINDATA)

target_compile_definitions(BLACKHOLE PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(BLACKHOLE
    PRIVATE
        juce::juce_audio_processors
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# macOS: make every plugin format a true universal binary (Apple Silicon + Intel).
if(APPLE)
    foreach(_bh_tgt BLACKHOLE BLACKHOLE_AU BLACKHOLE_VST3)
        if(TARGET ${_bh_tgt})
            set_target_properties(${_bh_tgt} PROPERTIES OSX_ARCHITECTURES "arm64;x86_64")
        endif()
    endforeach()
endif()

# ---- DSP test suite (also built standalone in CI) ----
enable_testing()
add_executable(BH_DSPTests Tests/DSPTests.cpp)
target_include_directories(BH_DSPTests PRIVATE Source)
add_test(NAME DSPTests COMMAND BH_DSPTests)

# Optional JUCE wrapper regression tests (no DAW required).
option(BH_BUILD_PROCESSOR_TESTS "Build JUCE processor integration tests" OFF)
if(BH_BUILD_PROCESSOR_TESTS)
    juce_add_console_app(BH_ProcessorTests PRODUCT_NAME "BLACKHOLE Processor Tests")
    target_sources(BH_ProcessorTests PRIVATE Tests/ProcessorTests.cpp)
    target_include_directories(BH_ProcessorTests PRIVATE Source)
    target_link_libraries(BH_ProcessorTests PRIVATE BLACKHOLE juce::juce_audio_utils)
    add_test(NAME ProcessorTests COMMAND BH_ProcessorTests)
endif()
