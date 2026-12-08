cmake_minimum_required(VERSION 3.22)

# ---- platform settings (must come before project()) -------------------------
# macOS: one universal binary (Apple Silicon + Intel) that runs on 10.13+
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures" FORCE)
endif()
# Windows: static MSVC runtime, so users don't need the VC++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The release script bumps this version; the plugin's version comes from it.
project(PrismSpiral VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Copying into the system plugin folders needs admin rights on Windows, so it's off there.
if(WIN32)
    set(_prism_copy_default OFF)
else()
    set(_prism_copy_default ON)
endif()
option(PRISM_COPY_AFTER_BUILD "Install the plugins into your plugin folders after building" ${_prism_copy_default})

set(PRISM_FORMATS VST3 LV2 Standalone)
if(APPLE)
    list(APPEND PRISM_FORMATS AU)
endif()

# JUCE is downloaded automatically on first configure (pinned version).
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(PrismSpiral
    COMPANY_NAME            "PrismAudio"
    PRODUCT_NAME            "Prism Spiral"
    BUNDLE_ID               "com.prismaudio.prismspiral"
    PLUGIN_MANUFACTURER_CODE Prsm
    PLUGIN_CODE             PrSp
    FORMATS                 ${PRISM_FORMATS}
    LV2URI                  "urn:prismaudio:prismspiral"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        TRUE     # CC control + expression pedal over MIDI
    NEEDS_MIDI_OUTPUT       FALSE
    VST3_CATEGORIES         Fx Pitch Shift Delay Modulation
    AU_MAIN_TYPE            kAudioUnitType_MusicEffect # 'aumf': an effect that receives MIDI
    # macOS standalone app must ask for the mic, or it gets no guitar input
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Prism Spiral needs audio input to process your instrument."
    COPY_PLUGIN_AFTER_BUILD ${PRISM_COPY_AFTER_BUILD})

target_sources(PrismSpiral PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/AdvancedPanel.cpp
    Source/Presets.cpp
    Source/PresetBar.cpp)

target_compile_definitions(PrismSpiral PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(PrismSpiral
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC  juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

# Linux: bundle the C++ runtime so the plugin loads on older distros too
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(PrismSpiral PUBLIC -static-libstdc++ -static-libgcc)
endif()

# ---- tests & tools ---------------------------------------------------------
# Offline renderer / stress test for the DSP engine (no JUCE).
add_executable(prism_render_test Tests/render_test.cpp)
target_include_directories(prism_render_test PRIVATE Source)

# Mini "DAW" that loads the built VST3 and exercises it.
juce_add_console_app(prism_host_test PRODUCT_NAME "prism_host_test")
target_sources(prism_host_test PRIVATE Tests/host_test.cpp)
target_compile_definitions(prism_host_test PRIVATE
    JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(prism_host_test PRIVATE
    juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)

# Renders the editor (all themes) to PNGs. Not built by default:
#   cmake --build build --target prism_editor_snapshot
add_executable(prism_editor_snapshot EXCLUDE_FROM_ALL Tests/editor_snapshot.cpp)
target_include_directories(prism_editor_snapshot PRIVATE $<TARGET_PROPERTY:PrismSpiral,INCLUDE_DIRECTORIES>)
target_compile_definitions(prism_editor_snapshot PRIVATE $<TARGET_PROPERTY:PrismSpiral,COMPILE_DEFINITIONS>)
target_link_libraries(prism_editor_snapshot PRIVATE PrismSpiral)

# Checks the advanced settings (JSON export/import, session state, user default, panel). Not built by default:
#   cmake --build build --target prism_voicing_test
add_executable(prism_voicing_test EXCLUDE_FROM_ALL Tests/voicing_test.cpp)
target_include_directories(prism_voicing_test PRIVATE $<TARGET_PROPERTY:PrismSpiral,INCLUDE_DIRECTORIES>)
target_compile_definitions(prism_voicing_test PRIVATE $<TARGET_PROPERTY:PrismSpiral,COMPILE_DEFINITIONS>)
target_link_libraries(prism_voicing_test PRIVATE PrismSpiral)

# Checks presets (factory list, save / rename / delete, session, the preset bar). Not built by default:
#   cmake --build build --target prism_preset_test
add_executable(prism_preset_test EXCLUDE_FROM_ALL Tests/preset_test.cpp)
target_include_directories(prism_preset_test PRIVATE $<TARGET_PROPERTY:PrismSpiral,INCLUDE_DIRECTORIES>)
target_compile_definitions(prism_preset_test PRIVATE $<TARGET_PROPERTY:PrismSpiral,COMPILE_DEFINITIONS>)
target_link_libraries(prism_preset_test PRIVATE PrismSpiral)
