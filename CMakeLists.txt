cmake_minimum_required(VERSION 3.22)
project(MUSCINAE VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()

if(MSVC)
    # static runtime: no Visual C++ redistributable needed on the user's machine
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(MUSCINAE_BUILD_TESTS "Build the offline test host" OFF)
set(MUSCINAE_JUCE_PATH "" CACHE PATH "Path to a local JUCE checkout (otherwise JUCE 8.0.15 is fetched)")

if(MUSCINAE_JUCE_PATH)
    add_subdirectory(${MUSCINAE_JUCE_PATH} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Muscinae
    COMPANY_NAME "trockenmoos"
    COMPANY_WEBSITE "https://www.trockenmoos.com"
    BUNDLE_ID "com.trockenmoos.muscinae"
    PLUGIN_MANUFACTURER_CODE Trkm
    PLUGIN_CODE Mscn
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "MUSCINAE"
    DESCRIPTION "Experimental granular multi-effect"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Delay Reverb
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Muscinae PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Params.cpp
    Source/Presets.cpp)

target_include_directories(Muscinae PRIVATE Source)

target_compile_definitions(Muscinae PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Muscinae
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MUSCINAE_BUILD_TESTS)
    juce_add_console_app(MuscinaeTestHost PRODUCT_NAME "MuscinaeTestHost")
    target_sources(MuscinaeTestHost PRIVATE tests/TestHost.cpp)
    target_compile_definitions(MuscinaeTestHost PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(MuscinaeTestHost PRIVATE
        juce::juce_audio_processors juce::juce_audio_formats juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

if(MUSCINAE_BUILD_TESTS)
    juce_add_console_app(MuscinaeSnapshot PRODUCT_NAME "MuscinaeSnapshot")
    target_sources(MuscinaeSnapshot PRIVATE tests/Snapshot.cpp)
    target_include_directories(MuscinaeSnapshot PRIVATE $<TARGET_PROPERTY:Muscinae,INCLUDE_DIRECTORIES>)
    target_compile_definitions(MuscinaeSnapshot PRIVATE $<TARGET_PROPERTY:Muscinae,COMPILE_DEFINITIONS>)
    target_link_libraries(MuscinaeSnapshot PRIVATE Muscinae)
endif()
