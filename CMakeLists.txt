cmake_minimum_required(VERSION 3.22)

project(Cellal
    VERSION 1.0.4
    DESCRIPTION "CELLAL — égaliseur intelligent. Made By Diagnostic Music (Khus)"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    # static runtime: works on PCs without the Visual C++ redistributable (Cubase 5 era PCs)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(CELLAL_BUILD_TESTS "Build the DSP and assistant tests" ON)
option(CELLAL_BUILD_HOSTTEST "Build the VST3 host test (loads the plugin like a DAW)" ON)
option(CELLAL_LTO "Link-time optimisation for release builds" ON)
set(CELLAL_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout")

include(cmake/ArchitectureConfig.cmake)
include(cmake/Dependencies.cmake)

add_library(cellal_options INTERFACE)
if(MSVC)
    target_compile_options(cellal_options INTERFACE /W4 /permissive- /Zc:__cplusplus /MP /utf-8
        $<$<CONFIG:Release>:/O2> $<$<CONFIG:Release>:/Oi> $<$<CONFIG:Release>:/fp:fast>)
    if(CELLAL_ARCH_X86)
        target_compile_options(cellal_options INTERFACE /arch:SSE2)
    endif()
    target_compile_definitions(cellal_options INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(cellal_options INTERFACE -Wall -Wextra -Wno-float-equal)
endif()

# DSP + assistant: plain C++ (no JUCE), shared by the plugin and the tests
add_library(CellalCore STATIC
    src/dsp/CellalEngine.cpp
    src/assistant/VoiceDoctor.cpp)
target_include_directories(CellalCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CellalCore PUBLIC cellal_options)

juce_add_plugin(Cellal
    COMPANY_NAME "Diagnostic Music"
    COMPANY_WEBSITE "https://github.com/abdoulhamadywone-dot"
    BUNDLE_ID "com.diagnosticmusic.cellal"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE DgMu
    PLUGIN_CODE Clal
    FORMATS VST3 Standalone
    PRODUCT_NAME "CELLAL"
    VST3_CATEGORIES Fx EQ)

target_sources(Cellal PRIVATE
    src/plugin/PluginProcessor.cpp
    src/plugin/PluginEditor.cpp
    src/core/Lang.cpp
    src/core/Updater.cpp
    src/ui/Style.cpp
    src/ui/EqDisplay.cpp
    src/ui/Panels.cpp)

target_compile_definitions(Cellal PUBLIC
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Cellal,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Cellal,JUCE_VERSION>")

target_link_libraries(Cellal PRIVATE
    CellalCore
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_cryptography
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(CELLAL_LTO)
    target_link_libraries(Cellal PRIVATE juce::juce_recommended_lto_flags)
endif()
if(NOT MSVC)
    target_compile_options(Cellal PRIVATE -Wno-float-equal)
endif()

# Single-file VST3 next to the bundle: the original VST3 layout, the only one old hosts such as
# Cubase 5 (2009) recognise. The installer puts this file in Common Files\VST3.
if(WIN32)
    add_custom_command(TARGET Cellal_VST3 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/dist/plugins/${CELLAL_ARCH_NAME}"
        COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:Cellal_VST3>"
                "${CMAKE_SOURCE_DIR}/dist/plugins/${CELLAL_ARCH_NAME}/CELLAL.vst3"
        COMMENT "Single-file VST3 for Cubase 5: dist/plugins/${CELLAL_ARCH_NAME}/CELLAL.vst3")
endif()

if(CELLAL_BUILD_TESTS)
    enable_testing()
    add_executable(CellalTests tests/TestCellal.cpp)
    target_link_libraries(CellalTests PRIVATE CellalCore)
    add_test(NAME CellalDspAndAssistant COMMAND CellalTests)
endif()

if(CELLAL_BUILD_HOSTTEST)
    juce_add_console_app(CellalHostTest PRODUCT_NAME "CELLAL Host Test")
    target_sources(CellalHostTest PRIVATE tests/HostSmokeTest.cpp)
    target_compile_definitions(CellalHostTest PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(CellalHostTest PRIVATE
        juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags ${CMAKE_DL_LIBS})
endif()

# the plugin's own code, driven directly (assistant end to end, presets, A/B, state)
if(CELLAL_BUILD_TESTS)
    juce_add_console_app(CellalProcessorTest PRODUCT_NAME "CELLAL Processor Test")
    target_sources(CellalProcessorTest PRIVATE
        tests/ProcessorTest.cpp src/plugin/PluginProcessor.cpp src/plugin/PluginEditor.cpp src/core/Lang.cpp src/core/Updater.cpp
        src/ui/Style.cpp src/ui/EqDisplay.cpp src/ui/Panels.cpp)
    target_compile_definitions(CellalProcessorTest PRIVATE
        JucePlugin_VersionString="${PROJECT_VERSION}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0 CELLAL_UPDATE_NO_AUTOCHECK=1 CELLAL_UPDATE_NO_LAUNCH=1)
    target_link_libraries(CellalProcessorTest PRIVATE CellalCore juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography juce::juce_recommended_config_flags)
    add_test(NAME CellalProcessor COMMAND CellalProcessorTest)
    # pictures of the interface (not a test: run by hand with CELLAL_SHOTS=<folder>)
    juce_add_console_app(CellalShots PRODUCT_NAME "CELLAL Shots")
    target_sources(CellalShots PRIVATE
        tests/Screenshots.cpp src/plugin/PluginProcessor.cpp src/plugin/PluginEditor.cpp src/core/Lang.cpp src/core/Updater.cpp
        src/ui/Style.cpp src/ui/EqDisplay.cpp src/ui/Panels.cpp)
    target_compile_definitions(CellalShots PRIVATE
        JucePlugin_VersionString="${PROJECT_VERSION}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0 CELLAL_UPDATE_NO_AUTOCHECK=1 CELLAL_UPDATE_NO_LAUNCH=1)
    target_link_libraries(CellalShots PRIVATE CellalCore juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography juce::juce_recommended_config_flags)
endif()
