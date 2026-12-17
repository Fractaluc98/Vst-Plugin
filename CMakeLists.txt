cmake_minimum_required(VERSION 3.22)
project(FractalKeys VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

# JUCE: lokaler Ordner (JUCE_DIR) oder automatisch von GitHub laden
set(JUCE_DIR "" CACHE PATH "Pfad zu einem lokalen JUCE-Ordner (optional)")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(PSY_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PSY_FORMATS AU)
endif()

juce_add_plugin(FractalKeys
    COMPANY_NAME "Fractaluc"
    PRODUCT_NAME "FractalKeys"
    BUNDLE_ID "com.fractaluc.fractalkeys"
    PLUGIN_MANUFACTURER_CODE Frcl
    PLUGIN_CODE Fky1
    FORMATS ${PSY_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Generator
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

target_sources(FractalKeys PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

# 17.12.: sichtbare Versionsnummer (Build-Nummer der GitHub-Aktion, Datum, Commit)
set(FK_BUILD_NO "$ENV{GITHUB_RUN_NUMBER}")
if(FK_BUILD_NO STREQUAL "")
    set(FK_BUILD_NO "lokal")
endif()
string(TIMESTAMP FK_BUILD_DATE "%d.%m.%Y" UTC)
set(FK_BUILD_SHA "$ENV{GITHUB_SHA}")
string(SUBSTRING "${FK_BUILD_SHA}0000000" 0 7 FK_BUILD_SHA)

target_compile_definitions(FractalKeys PUBLIC
    FK_BUILD_NO="${FK_BUILD_NO}"
    FK_BUILD_DATE="${FK_BUILD_DATE}"
    FK_BUILD_SHA="${FK_BUILD_SHA}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(FractalKeys
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Optional: Screenshot-Werkzeug für die Design-Kontrolle (nur im CI)
option(FK_BUILD_SNAPSHOT "Snapshot-Tool bauen" OFF)
if(FK_BUILD_SNAPSHOT)
    add_executable(FractalKeysSnapshot tools/Snapshot.cpp)
    target_include_directories(FractalKeysSnapshot PRIVATE $<TARGET_PROPERTY:FractalKeys,INCLUDE_DIRECTORIES>)
    target_compile_definitions(FractalKeysSnapshot PRIVATE $<TARGET_PROPERTY:FractalKeys,COMPILE_DEFINITIONS>)
    target_compile_features(FractalKeysSnapshot PRIVATE cxx_std_17)
    target_link_libraries(FractalKeysSnapshot PRIVATE FractalKeys)
    if (APPLE)
        target_link_options(FractalKeysSnapshot PRIVATE "-Wl,-stack_size,0x4000000")   # 17.12.: 64 MB wie unter Windows
    endif()
    if (MSVC)
        # Prüfwerkzeug legt mehrere Processor-Objekte (je ca. 125 KB) als lokale Variablen an; MSVC-Standard 1 MB Stack reicht nicht mehr
        target_link_options(FractalKeysSnapshot PRIVATE "/STACK:67108864")   # 17.12.: 64 MB Reserve (MIDI-Tests legen viele Processor-Objekte an)
    endif()
endif()
