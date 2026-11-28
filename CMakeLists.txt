cmake_minimum_required(VERSION 3.22)
# Versionsnummer steht in der Datei VERSION (wird bei jeder Aenderung hochgezaehlt)
file(STRINGS VERSION ARPEGGIATOR_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)
project(Arpeggiator VERSION ${ARPEGGIATOR_VERSION})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Laufzeitbibliothek fest einbinden: das Plugin braucht dann kein VC++-Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(ENGINE_ONLY "Nur die Tests des Arpeggiator-Kerns bauen (ohne JUCE)" OFF)
include(CTest)
if(BUILD_TESTING)
    add_executable(EngineTests Tests/EngineTests.cpp)
    target_include_directories(EngineTests PRIVATE Source)
    if(MSVC)
        target_compile_options(EngineTests PRIVATE /utf-8)
    endif()
    add_test(NAME Engine COMMAND EngineTests)
endif()
if(ENGINE_ONLY)
    return()
endif()

set(ARPEGGIATOR_JUCE_PATH "" CACHE PATH "Lokaler JUCE-Ordner (leer = automatisch laden)")
set(ARPEGGIATOR_FORMATS "VST3" CACHE STRING "Plugin-Formate")

if(ARPEGGIATOR_JUCE_PATH)
    add_subdirectory(${ARPEGGIATOR_JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(ArpeggiatorAssets SOURCES Assets/logo.png)

# Instrument ohne eigenen Klang: nimmt Noten entgegen und gibt das Arpeggio als MIDI an eine andere
# Instrumentenspur weiter (gleiche Bauart wie Stromscore, damit der MIDI-Ausgang in Cubase und Studio One ankommt).
juce_add_plugin(Arpeggiator
    COMPANY_NAME "Stromschlag Audio"
    BUNDLE_ID "com.stromschlagaudio.arpeggiator"
    PLUGIN_MANUFACTURER_CODE Strm
    PLUGIN_CODE Arpg
    FORMATS ${ARPEGGIATOR_FORMATS}
    PRODUCT_NAME "Arpeggiator"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Generator
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Arpeggiator PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Arpeggiator PUBLIC
    PLUGIN_VERSION_TEXT="${ARPEGGIATOR_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

if(MSVC)
    target_compile_options(Arpeggiator PRIVATE /utf-8)
endif()

target_link_libraries(Arpeggiator
    PRIVATE
        ArpeggiatorAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(BUILD_TESTING)
    juce_add_console_app(ProcessorTests PRODUCT_NAME "Arpeggiator processor tests")
    target_sources(ProcessorTests PRIVATE Tests/ProcessorTests.cpp)
    target_include_directories(ProcessorTests PRIVATE Source $<TARGET_PROPERTY:Arpeggiator,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ProcessorTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    if(MSVC)
        target_compile_options(ProcessorTests PRIVATE /utf-8)
    endif()
    target_link_libraries(ProcessorTests PRIVATE Arpeggiator juce::juce_audio_utils)
    add_test(NAME Processor COMMAND ProcessorTests)
endif()

# Screenshot-Werkzeug fuer README: cmake --build build --target ArpeggiatorScreenshot
juce_add_console_app(ArpeggiatorScreenshot PRODUCT_NAME "Arpeggiator screenshot")
target_sources(ArpeggiatorScreenshot PRIVATE tools/screenshot.cpp)
target_include_directories(ArpeggiatorScreenshot PRIVATE Source $<TARGET_PROPERTY:Arpeggiator,INCLUDE_DIRECTORIES>)
target_compile_definitions(ArpeggiatorScreenshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 PLUGIN_VERSION_TEXT="${ARPEGGIATOR_VERSION}")
if(MSVC)
    target_compile_options(ArpeggiatorScreenshot PRIVATE /utf-8)
endif()
target_link_libraries(ArpeggiatorScreenshot PRIVATE Arpeggiator)
set_target_properties(ArpeggiatorScreenshot PROPERTIES EXCLUDE_FROM_ALL TRUE)
