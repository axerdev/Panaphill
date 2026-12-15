cmake_minimum_required(VERSION 3.22)
project(Panaphill VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/utf-8 /bigobj)
endif()
set(JUCE_DIR "" CACHE PATH "Optional JUCE 8.0.6 source directory")
if(JUCE_DIR)
    add_subdirectory("${JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.6.zip
        URL_HASH SHA256=89e32f3d989d43e87bec3bac82bb6ea19e58d96b14853c41a8151071598ba613)
    FetchContent_MakeAvailable(JUCE)
endif()

set(PANAPHILL_FORMATS VST3 Standalone)
if(APPLE)
    list(PREPEND PANAPHILL_FORMATS AU)
endif()
juce_add_plugin(Panaphill
    COMPANY_NAME "TULQ AUDIO"
    BUNDLE_ID "audio.panaphill.instrument"
    PLUGIN_MANUFACTURER_CODE Pnph PLUGIN_CODE Ph62
    FORMATS ${PANAPHILL_FORMATS}
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Instrument Organ
    COPY_PLUGIN_AFTER_BUILD FALSE
    PRODUCT_NAME "Panaphill")
juce_add_binary_data(PanelFont NAMESPACE PanelFont HEADER_NAME PanelFont.h SOURCES Roboto-Black.ttf)
juce_add_binary_data(AndazArt NAMESPACE AndazArt HEADER_NAME AndazArt.h SOURCES
    Art/Andaz/Andaz.png Art/Andaz/Pressed.png Art/Andaz/Pilot.png Art/Andaz/Fuzz.png Art/Andaz/Tone.png Art/Andaz/Level.png)
juce_add_binary_data(VitalisArt NAMESPACE VitalisArt HEADER_NAME VitalisArt.h SOURCES
    Art/Vitalis/Vitalis.png Art/Vitalis/VLamps.png Art/Vitalis/VPressed.png
    Art/Vitalis/VBlend.png Art/Vitalis/VTime.png Art/Vitalis/VDamping.png
    Art/Vitalis/VFeedback.png Art/Vitalis/VPre.png Art/Vitalis/VMode.png)
juce_add_binary_data(ConsoleArt NAMESPACE ConsoleArt HEADER_NAME ConsoleArt.h SOURCES
    Art/Console/Console.png Art/Console/StopsOn.png
    Art/Console/Half0.png Art/Console/Half1.png Art/Console/Half2.png
    Art/Console/Down0.png Art/Console/Down1.png Art/Console/Down2.png Art/Spotlight.png Art/PanaphillMark.png)
target_link_libraries(Panaphill PRIVATE PanelFont AndazArt VitalisArt ConsoleArt)
target_sources(Panaphill PRIVATE Plugin.cpp Editor.cpp)
target_compile_definitions(Panaphill PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(Panaphill PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
add_executable(EngineTest EngineTest.cpp)
enable_testing()
add_test(NAME EngineTest COMMAND EngineTest)
option(PANAPHILL_HOST "Build an independent VST3 load and render check" OFF)
if(PANAPHILL_HOST)
    add_executable(ConsoleTest ConsoleTest.cpp)
    target_include_directories(ConsoleTest PRIVATE "$<TARGET_PROPERTY:Panaphill,INCLUDE_DIRECTORIES>")
    target_compile_definitions(ConsoleTest PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
    target_link_libraries(ConsoleTest PRIVATE Panaphill)
    add_test(NAME ConsoleTest COMMAND ConsoleTest)
    juce_add_console_app(CheckHost PRODUCT_NAME "Panaphill Check")
    target_sources(CheckHost PRIVATE CheckHost.cpp)
    target_compile_definitions(CheckHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(CheckHost PRIVATE juce::juce_audio_processors juce::juce_audio_formats
        juce::juce_recommended_config_flags)
endif()
