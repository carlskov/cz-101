cmake_minimum_required(VERSION 3.22)

project(CZ101 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Keep the DSP test loop fast even in Debug builds.
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -O1")

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt")
    message(FATAL_ERROR "JUCE not found. Run: git clone --depth 1 --branch 9.0.6 https://github.com/juce-framework/JUCE.git third_party/JUCE")
endif()

add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)

# JUCE does not provide a CLAP wrapper. Fetch the maintained JUCE adapter with
# its CLAP headers so the same processor and editor can build as a CLAP plugin.
include(FetchContent)
FetchContent_Declare(
    clap_juce_extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG b37119e4ddf7da3cc386370ae51831c6b37c0333
    GIT_SUBMODULES_RECURSE TRUE)
FetchContent_MakeAvailable(clap_juce_extensions)

# ---------------------------------------------------------------------------
# Synthesis engine: plain C++, no JUCE. Unit tested and rendered offline.
# ---------------------------------------------------------------------------
add_library(cz101_dsp STATIC
    src/dsp/EnvelopeGenerator.cpp
    src/dsp/PhaseDistortionOscillator.cpp
    src/dsp/Upd933Oscillator.cpp
    src/dsp/SynthEngine.cpp
    src/dsp/Voice.cpp)
target_include_directories(cz101_dsp PUBLIC src)
target_compile_options(cz101_dsp PRIVATE -Wall -Wextra)

# ---------------------------------------------------------------------------
# JUCE code shared by the plugin, the desktop app and the preset tools.
# ---------------------------------------------------------------------------
add_library(cz101_shared STATIC
    src/Parameters.cpp
    src/PresetManager.cpp
    src/SysexParser.cpp
    src/SysexWriter.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/ui/LookAndFeel.cpp
    src/ui/Controls.cpp
    src/ui/LegendButton.cpp
    src/ui/ScopeComponent.cpp
    src/ui/WaveformDisplay.cpp
    src/ui/DcaEnvelopeDisplay.cpp
    src/ui/Envelope8Editor.cpp)
target_include_directories(cz101_shared PUBLIC src)
target_link_libraries(cz101_shared PUBLIC
    cz101_dsp
    juce::juce_audio_utils
    juce::juce_dsp)
target_compile_definitions(cz101_shared PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=1)

# The VST3 plugin (also builds AU and Standalone on macOS).
juce_add_plugin(CZ101
    FORMATS VST3 AU Standalone
    COMPANY_NAME "CZ101 Audio"
    BUNDLE_ID "com.cz101audio.cz101"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE CzAa
    PLUGIN_CODE Cz01
    PRODUCT_NAME "CZ101"
    VST3_CATEGORIES "Instrument"
    AU_MAIN_TYPE "kAudioUnitType_MusicDevice")
target_sources(CZ101 PRIVATE src/PluginEntry.cpp)
target_link_libraries(CZ101 PRIVATE cz101_shared)
juce_generate_juce_header(CZ101)

clap_juce_extensions_plugin(
    TARGET CZ101
    CLAP_ID "com.cz101audio.cz101.clap"
    CLAP_FEATURES instrument synthesizer
    CLAP_USE_JUCE_PARAMETER_RANGES ALL)

if(APPLE)
    # The adapter copies resources and installs before CMake's final signature.
    add_custom_command(TARGET CZ101_CLAP POST_BUILD
        COMMAND /usr/bin/codesign --force --sign - "$<TARGET_FILE_DIR:CZ101_CLAP>/../.."
        COMMAND ${CMAKE_COMMAND} -E make_directory "$ENV{HOME}/Library/Audio/Plug-Ins/CLAP"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "$<TARGET_FILE_DIR:CZ101_CLAP>/../.." "$ENV{HOME}/Library/Audio/Plug-Ins/CLAP/CZ101.clap"
        COMMENT "Sign and install CLAP bundle after adding resources"
        VERBATIM)
endif()

# Offline engine smoke test / demo renderer (no JUCE needed).
add_executable(cz101_render tools/render.cpp)
target_link_libraries(cz101_render PRIVATE cz101_dsp)

# Render all 16 ROM presets at 40 kHz for the MAME comparison workflow.
add_executable(cz101_mame_render
    tools/mame/render_all16.cpp
    src/SysexParser.cpp)
target_link_libraries(cz101_mame_render PRIVATE cz101_dsp)
target_compile_options(cz101_mame_render PRIVATE -Wall -Wextra)

# Renders the editor to a PNG for UI checks without opening a window.
add_executable(cz101_screenshot tools/screenshot.cpp)
target_link_libraries(cz101_screenshot PRIVATE cz101_shared)
target_compile_definitions(cz101_screenshot PRIVATE CZ101_NO_PLUGIN_ENTRY=1 JUCE_STANDALONE_APPLICATION=1)

enable_testing()
add_subdirectory(tests)
