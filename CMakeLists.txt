cmake_minimum_required(VERSION 3.22)

project(Polybeat VERSION 1.0.0 LANGUAGES C CXX)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(PolybeatAssets
    SOURCES
        Resources/Samples/kick.wav
        Resources/Samples/snare.wav
        Resources/Samples/hihat.wav
        Resources/Samples/conga.wav
        Resources/Samples/cowbell.wav
)

juce_add_plugin(Polybeat
    COMPANY_NAME "Dexter U.S."
    BUNDLE_ID "com.polybeat.audio"
    PLUGIN_MANUFACTURER_CODE DxUS
    PLUGIN_CODE Plbt
    PRODUCT_NAME "Polybeat"
    DESCRIPTION "A polyrhythm drum sequencer"
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_generate_juce_header(Polybeat)

target_sources(Polybeat
    PRIVATE
        Source/PluginEditor.cpp
        Source/PluginProcessor.cpp
)

target_compile_features(Polybeat PRIVATE cxx_std_17)

if(DEFINED ENV{NIX_CFLAGS_COMPILE})
    separate_arguments(POLYBEAT_NIX_CFLAGS NATIVE_COMMAND "$ENV{NIX_CFLAGS_COMPILE}")
    set(POLYBEAT_NIX_INCLUDE_DIRS)
    set(POLYBEAT_NIX_OTHER_FLAGS)
    set(POLYBEAT_EXPECT_INCLUDE_PATH FALSE)
    foreach(POLYBEAT_FLAG IN LISTS POLYBEAT_NIX_CFLAGS)
        if(POLYBEAT_FLAG STREQUAL "-isystem")
            set(POLYBEAT_EXPECT_INCLUDE_PATH TRUE)
        elseif(POLYBEAT_EXPECT_INCLUDE_PATH)
            list(APPEND POLYBEAT_NIX_INCLUDE_DIRS "${POLYBEAT_FLAG}")
            set(POLYBEAT_EXPECT_INCLUDE_PATH FALSE)
        else()
            list(APPEND POLYBEAT_NIX_OTHER_FLAGS "${POLYBEAT_FLAG}")
        endif()
    endforeach()
    target_include_directories(Polybeat SYSTEM PRIVATE ${POLYBEAT_NIX_INCLUDE_DIRS})
    target_compile_options(Polybeat PRIVATE ${POLYBEAT_NIX_OTHER_FLAGS})
endif()

target_compile_definitions(Polybeat
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Polybeat
    PRIVATE
        PolybeatAssets
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
