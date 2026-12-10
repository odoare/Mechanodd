cmake_minimum_required(VERSION 3.22)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# These MUST stay before project(): that is where CMake configures the Apple
# toolchain and reads them. Set after project(), the deployment target is
# ignored outright and the architectures are unreliable, which on GitHub's
# Apple-Silicon runners yields a silently arm64-only "universal" build.
# 10.13 (not 11.0) because 11.0 excludes Catalina even with a good x86_64
# slice; the arm64 slice is clamped up to 11.0 by the toolchain anyway.
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS deployment version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Target architectures")
endif()

# The version is the git tag's (cmake/Version.cmake), nowhere else.
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Version.cmake)
project(MechanOdd VERSION ${MECHANODD_VERSION_NUMBER} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE, FxmeTools and FxmeFX: sibling clones (../JUCE, ...) or the pinned
# commits; sets JUCE_DIR, FXMETOOLS_DIR and FXMEFX_DIR, adds JUCE and
# includes FxmeTools.cmake (the module, FxmeCore, fxmetools_attach()).
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Dependencies.cmake)

juce_add_plugin(MechanOdd
    COMPANY_NAME                "FX-Mechanics"
    COMPANY_WEBSITE             "www.fx-mechanics.com"
    PLUGIN_MANUFACTURER_CODE    FXME
    PLUGIN_CODE                 MECO
    FORMATS                     AU VST3 Standalone
    COPY_PLUGIN_AFTER_BUILD     TRUE
    PRODUCT_NAME                "MechanOdd"
    DESCRIPTION                 "FX-Mechanics modular physical-modelling synth"
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES             Instrument Synth
    BUNDLE_ID                   "com.FXMechanics.MechanOdd"
)

# CLAP, beside AU/VST3/Standalone (clap-juce-extensions; see
# fxmetools_add_clap in FxmeTools.cmake). The ID is permanent once released.
fxmetools_add_clap(MechanOdd
    ID       "com.fx-mechanics.MechanOdd"
    FEATURES instrument synthesizer stereo)

# Source files are discovered recursively so adding a new module/component
# does not require editing this file. Re-run CMake configure after adding files.
file(GLOB_RECURSE MECHANODD_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h
)

target_sources(MechanOdd PRIVATE ${MECHANODD_SOURCES})

# The version the window shows, in a generated header (rewritten only when
# it changes, so a new commit recompiles the editor, not the whole plugin);
# version.txt for the release workflow (the macOS installer's version, and
# the check against the tag).
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/MechanOddVersion.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/generated/MechanOddVersion.h @ONLY)
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/version.txt "${MECHANODD_VERSION_NUMBER}\n")
target_include_directories(MechanOdd PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

# Link the FxmeTools module and compile + expose the WDL convolution engine
# (used by the reused Cab / ConvolReverb effects and FxmeTools' FirFilter).
fxmetools_attach(MechanOdd)

# Make every subdirectory under Source/ an include root so headers can be
# included by name regardless of where a module lives.
file(GLOB MECHANODD_INCLUDE_DIRS LIST_DIRECTORIES true
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*
)
list(FILTER MECHANODD_INCLUDE_DIRS EXCLUDE REGEX "\\.(c|cc|cpp|cxx|h|hpp|hxx|mm)$")
target_include_directories(MechanOdd PRIVATE ${MECHANODD_INCLUDE_DIRS})

# ── Reused FxmeFX effects ─────────────────────────────────────────────────────
# Compile each effect's DSP class and its component (not the standalone plugin
# wrappers PluginProcessor/PluginEditor/PdMain) into MechanOdd.

# The effect *Component.cpp files include Common/TopBar.h for the shared header
# sizing constants and paintComponentBackground(). That header also pulls in
# <FxmeCommonBinaryData.h> (the FX-Mechanics logo), whose generated header only
# lands on the include path via the FxmeCommonBinaryData target. Registering and
# linking it is what every FxmeFX plugin CMakeLists does; without it the build
# fails on all platforms with "'FxmeCommonBinaryData.h' file not found".
include(${FXMEFX_DIR}/Source/Common/CommonAssets.cmake)
target_link_libraries(MechanOdd PRIVATE FxmeCommonBinaryData)
set(FXMEFX_EFFECTS StereoDelay Tube Equalizer Oct VuMeter Compressor Limiter Transient Cab ConvolReverb
                   Chorus Flanger Phaser Reverb Crusher Tape)
set(FXMEFX_ASSETS "")
foreach(_fx IN LISTS FXMEFX_EFFECTS)
    set(_fxdir ${FXMEFX_DIR}/Source/${_fx})
    file(GLOB _fxsrcs ${_fxdir}/*.cpp)
    list(FILTER _fxsrcs EXCLUDE REGEX "(PluginProcessor|PluginEditor|PdMain)\\.cpp$")
    target_sources(MechanOdd PRIVATE ${_fxsrcs})
    target_include_directories(MechanOdd PRIVATE ${_fxdir})

    # Collect image assets and IR WAV files (Cab uses IR/, ConvolReverb uses ir/).
    file(GLOB _fxassets
        ${_fxdir}/img/*.png ${_fxdir}/img/*.jpg ${_fxdir}/Assets/*.png
        ${_fxdir}/IR/*.wav  ${_fxdir}/ir/*.wav)
    list(APPEND FXMEFX_ASSETS ${_fxassets})
endforeach()

# Add MechanOdd's own image assets and factory preset XML files.
file(GLOB MECHANODD_ASSETS ${CMAKE_CURRENT_SOURCE_DIR}/Source/Assets/*.png
                            ${CMAKE_CURRENT_SOURCE_DIR}/Source/Assets/*.jpg
                            ${CMAKE_CURRENT_SOURCE_DIR}/Source/Assets/*.xml)
list(APPEND FXMEFX_ASSETS ${MECHANODD_ASSETS})

# Factory module presets of the embedded effects (FxmeFX's
# Source/<Effect>/Presets/<Effect>_<Name>.xml), in their own binary-data
# namespace (FxmeModulePresets); also defines FXMEFX_HAS_MODULE_PRESETS. The
# effects' user presets live in FX-Mechanics/Modules/<Effect>/Presets, shared
# with FxmeFX's own plugins. VuMeter is a helper, not a slot effect.
include(${FXMEFX_DIR}/cmake/FxmeModulePresets.cmake)
fxmefx_add_module_presets(MechanOdd
    StereoDelay Tube Equalizer Oct Compressor Limiter Transient Cab ConvolReverb
    Chorus Flanger Phaser Reverb Crusher Tape)

if(FXMEFX_ASSETS)
    juce_add_binary_data(MechanOddBinaryData SOURCES ${FXMEFX_ASSETS})
    # Embedded WAV byte arrays don't benefit from LTO and can exhaust RAM at
    # compile time — disable both for the binary-data target only.
    set_target_properties(MechanOddBinaryData PROPERTIES
        INTERPROCEDURAL_OPTIMIZATION OFF)
    target_compile_options(MechanOddBinaryData PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-O0 -fno-lto>
        $<$<CXX_COMPILER_ID:MSVC>:/Od>)
    target_link_libraries(MechanOdd PRIVATE MechanOddBinaryData)
endif()

juce_generate_juce_header(MechanOdd)

target_compile_definitions(MechanOdd
    PUBLIC
        JUCE_STRICT_REFCOUNTEDPOINTER=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(MechanOdd
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_plugin_client
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_core
        juce::juce_data_structures
        juce::juce_dsp
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
