cmake_minimum_required(VERSION 3.22)

project(Chopper VERSION 2.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: lokaler Pfad (-DJUCE_PATH=...) oder automatischer Download
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# CLAP (Bitwig u.a.) ueber clap-juce-extensions
if(NOT CHOPPER_NO_CLAP)
    include(FetchContent)
    FetchContent_Declare(
        clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG main
        GIT_SUBMODULES_RECURSE TRUE
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(clap-juce-extensions)
endif()

juce_add_plugin(Chopper
    COMPANY_NAME "Dani Koenig"
    BUNDLE_ID "ch.danikoenig.chopper"
    PLUGIN_MANUFACTURER_CODE Dkng
    PLUGIN_CODE Chpr
    FORMATS VST3 AU Standalone
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    PRODUCT_NAME "CHOPPER"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Sampler Drum)

target_sources(Chopper PRIVATE
    Source/Slicer.cpp
    Source/Effects.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/LoopBrowser.cpp
    Source/Look.cpp)

target_compile_definitions(Chopper PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Chopper
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(NOT CHOPPER_NO_CLAP)
    clap_juce_extensions_plugin(TARGET Chopper
        CLAP_ID "ch.danikoenig.chopper"
        CLAP_FEATURES instrument sampler drum-machine stereo)
endif()

# Optionaler Test (nur lokal): -DCHOPPER_TEST_SRC=tests/Smoke.cpp
if(CHOPPER_TEST_SRC)
    target_compile_definitions(Chopper PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)
    add_executable(ChopperTest ${CHOPPER_TEST_SRC})
    target_link_libraries(ChopperTest PRIVATE Chopper)
    target_include_directories(ChopperTest PRIVATE $<TARGET_PROPERTY:Chopper,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ChopperTest PRIVATE $<TARGET_PROPERTY:Chopper,COMPILE_DEFINITIONS>)
    add_executable(ChopperSeqTest tests/SeqTest.cpp)
    target_link_libraries(ChopperSeqTest PRIVATE Chopper)
    target_include_directories(ChopperSeqTest PRIVATE $<TARGET_PROPERTY:Chopper,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ChopperSeqTest PRIVATE $<TARGET_PROPERTY:Chopper,COMPILE_DEFINITIONS>)
endif()
