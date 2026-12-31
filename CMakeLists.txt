cmake_minimum_required(VERSION 3.22)
project(ReverseReverb VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static MSVC runtime: the VST3 runs without the Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(RR_BUILD_PLUGIN "Build the VST3 plugin" ON)
option(RR_BUILD_TESTS "Build the test programs" ON)
set(JUCE_PATH "" CACHE PATH "Local JUCE checkout (downloaded automatically when empty)")

if(JUCE_PATH)
    add_subdirectory("${JUCE_PATH}" JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                         GIT_TAG 9.0.7 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(RR_CORE_SOURCES Source/AudioAnalyzer.cpp Source/ReverseReverbEngine.cpp
                    Source/AudioExporter.cpp Source/PresetManager.cpp)

set(RR_DEFINITIONS JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_USE_MP3AUDIOFORMAT=1)
if(UNIX AND NOT APPLE)   # only needed to run the tests on Linux without the optional X11 headers
    list(APPEND RR_DEFINITIONS JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XINPUT=0)
endif()

if(MSVC)
    add_compile_options(/utf-8)
endif()

if(RR_BUILD_PLUGIN)
    juce_add_plugin(ReverseReverb
        PRODUCT_NAME "REVERSE REVERB"
        COMPANY_NAME "Independent Audio Tools"
        BUNDLE_ID com.independentaudiotools.reversereverb
        PLUGIN_MANUFACTURER_CODE Iatl
        PLUGIN_CODE Rvrv
        FORMATS VST3
        VST3_CATEGORIES Fx Reverb
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)

    target_sources(ReverseReverb PRIVATE ${RR_CORE_SOURCES}
        Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(ReverseReverb PUBLIC ${RR_DEFINITIONS} JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(ReverseReverb
        PRIVATE juce::juce_audio_formats juce::juce_audio_processors juce::juce_dsp juce::juce_gui_basics
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

if(RR_BUILD_TESTS)
    enable_testing()
    juce_add_console_app(EngineTests)
    target_sources(EngineTests PRIVATE Tests/EngineTests.cpp ${RR_CORE_SOURCES})
    target_compile_definitions(EngineTests PRIVATE ${RR_DEFINITIONS})
    target_link_libraries(EngineTests PRIVATE juce::juce_audio_formats juce::juce_dsp juce::juce_data_structures
                          juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME engine COMMAND EngineTests)

    if(RR_BUILD_PLUGIN)
        add_executable(PluginTests Tests/PluginTests.cpp)
        target_link_libraries(PluginTests PRIVATE ReverseReverb)
        target_include_directories(PluginTests PRIVATE $<TARGET_PROPERTY:ReverseReverb,INCLUDE_DIRECTORIES>)
        target_compile_definitions(PluginTests PRIVATE $<TARGET_PROPERTY:ReverseReverb,COMPILE_DEFINITIONS>)
        add_test(NAME plugin COMMAND PluginTests)
    endif()
endif()
