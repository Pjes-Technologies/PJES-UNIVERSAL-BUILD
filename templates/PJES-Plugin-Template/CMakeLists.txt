cmake_minimum_required(VERSION 3.22)

if(CMAKE_OSX_ARCHITECTURES MATCHES "arm64")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version" FORCE)
elseif(CMAKE_OSX_ARCHITECTURES MATCHES "x86_64")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version" FORCE)
endif()

project(PJES_Universal_Plugin_Template VERSION 1.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../JUCE")
add_subdirectory("${JUCE_DIR}" JUCE)

set(PJES_PLUGIN_FORMATS VST3 Standalone)

if(APPLE)
    list(APPEND PJES_PLUGIN_FORMATS AU)
elseif(UNIX)
    list(APPEND PJES_PLUGIN_FORMATS LV2)
endif()

juce_add_plugin(PJESUniversalPlugin
    COMPANY_NAME "PJES Technologies"
    BUNDLE_ID com.pjestechnologies.universalplugin
    PLUGIN_MANUFACTURER_CODE PJES
    PLUGIN_CODE PJ01
    FORMATS ${PJES_PLUGIN_FORMATS}
    LV2URI "https://pjestech.com/plugins/pjes-universal-plugin"
    LV2URI "https://pjestech.com/plugins/pjes-universal-plugin"
    PRODUCT_NAME "PJES Universal Plugin"
    DESCRIPTION "PJES Technologies Universal Audio Plugin"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_generate_juce_header(PJESUniversalPlugin)
juce_add_binary_data(PJESBrandingData
    SOURCES
        ${CMAKE_CURRENT_LIST_DIR}/../../assets/branding/pjes-technologies-logo.png
)
target_sources(PJESUniversalPlugin
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
)

target_compile_definitions(PJESUniversalPlugin
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(PJESUniversalPlugin
    PRIVATE
        PJESBrandingData
        juce::juce_audio_utils
        juce::juce_dsp

    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
