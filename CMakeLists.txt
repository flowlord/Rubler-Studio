cmake_minimum_required(VERSION 3.22)
project(RublerStudio VERSION 2.0.0 LANGUAGES C CXX)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(RUBLER_CORE_ONLY "Build the portable detector tests without JUCE" OFF)
include(CTest)
if(BUILD_TESTING)
    add_executable(engine_tests tests/engine_tests.cpp)
    target_include_directories(engine_tests PRIVATE Source)
    add_test(NAME engine COMMAND engine_tests)
endif()
if(RUBLER_CORE_ONLY)
    return()
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    URL https://codeload.github.com/juce-framework/JUCE/tar.gz/refs/tags/8.0.18-security
    URL_HASH SHA256=2e62c172517b7e22b1b1f20650a853223da418e197c4bfe27ade56e849abc3e2)
FetchContent_MakeAvailable(JUCE)
set(rubler_manifest TRUE)
if(CMAKE_CROSSCOMPILING)
    set(rubler_manifest FALSE)
endif()

juce_add_plugin(RublerStudio
    COMPANY_NAME "Solaryn"
    BUNDLE_ID fr.solaryn.rublerstudio
    PLUGIN_MANUFACTURER_CODE Slar
    PLUGIN_CODE Rbl2
    VST3_AUTO_MANIFEST ${rubler_manifest}
    FORMATS VST3 Standalone
    PRODUCT_NAME "Rubler Studio 2"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Tools
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Rubler converts live vocals into musical notes."
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(RublerStudio PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_sources(RublerStudio_Standalone PRIVATE Source/Standalone.cpp)
target_compile_definitions(RublerStudio PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_PLUGINHOST_VST3=1 JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(RublerStudio PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)
if(MSVC)
    target_compile_options(RublerStudio PRIVATE /utf-8 /bigobj)
    target_compile_options(RublerStudio_Standalone PRIVATE /utf-8)
endif()

if(BUILD_TESTING)
    add_executable(studio_tests tests/studio_tests.cpp)
    target_include_directories(studio_tests PRIVATE Source
        $<TARGET_PROPERTY:RublerStudio,INCLUDE_DIRECTORIES>)
    target_compile_definitions(studio_tests PRIVATE
        $<TARGET_PROPERTY:RublerStudio,COMPILE_DEFINITIONS>)
    target_link_libraries(studio_tests PRIVATE RublerStudio)
    if(MSVC)
        target_compile_options(studio_tests PRIVATE /utf-8)
    endif()
    add_dependencies(studio_tests RublerStudio_VST3)
    add_test(NAME studio COMMAND studio_tests
        "${CMAKE_CURRENT_BINARY_DIR}/RublerStudio_artefacts/$<CONFIG>/VST3/Rubler Studio 2.vst3")
    set(RUBLER_SCALE_RECORDING "" CACHE FILEPATH "Optional 48 kHz mono float32 C scale recording")
    if(RUBLER_SCALE_RECORDING)
        add_executable(recording_test tests/recording.cpp)
        target_include_directories(recording_test PRIVATE $<TARGET_PROPERTY:RublerStudio,INCLUDE_DIRECTORIES>)
        target_compile_definitions(recording_test PRIVATE $<TARGET_PROPERTY:RublerStudio,COMPILE_DEFINITIONS>)
        target_link_libraries(recording_test PRIVATE RublerStudio)
        add_dependencies(recording_test RublerStudio_VST3)
        add_test(NAME sung_scale COMMAND recording_test
            "${CMAKE_CURRENT_BINARY_DIR}/RublerStudio_artefacts/$<CONFIG>/VST3/Rubler Studio 2.vst3"
            "${RUBLER_SCALE_RECORDING}" --c-major)
    endif()
endif()
