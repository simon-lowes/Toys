cmake_minimum_required(VERSION 3.22)

if(APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(ToysAudioSuite VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "${CMAKE_OSX_ARCHITECTURES}" CACHE STRING "macOS Architectures")
endif()

option(TOYS_BUILD_PLUGINS "Build all 23 native VST3/AU/CLAP plugins" ON)
option(TOYS_BUILD_TESTS "Build DSP tests and plugin validator" ON)

# Enable ccache if available for lightning rebuilds
find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM)
    set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

# ------------------------------------------------------------------------------
# Pure C++20 real-time DSP static library (shared by native plugins & tests)
# ------------------------------------------------------------------------------
add_library(toys_dsp STATIC
    dsp/processors/ToyCatalog.cpp
    dsp/processors/SaturationToys.cpp
    dsp/processors/DelayToys.cpp
    dsp/processors/ReverbToys.cpp
    dsp/processors/PitchWidthToys.cpp
    dsp/processors/ModFilterToys.cpp
    dsp/processors/EqToys.cpp
    dsp/processors/ToyBoxRack.cpp
)
target_include_directories(toys_dsp PUBLIC
    ${CMAKE_SOURCE_DIR}/dsp/include
    ${CMAKE_SOURCE_DIR}/dsp/processors
)
set_target_properties(toys_dsp PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    VISIBILITY_INLINES_HIDDEN ON
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
)
if(MSVC)
    target_compile_options(toys_dsp PRIVATE /W4 /fp:fast)
else()
    target_compile_options(toys_dsp PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ------------------------------------------------------------------------------
# DSP Automated Test Suite
# ------------------------------------------------------------------------------
if(TOYS_BUILD_TESTS)
    enable_testing()
    add_executable(toys_test_all_dsp tests/test_all_dsp.cpp)
    target_link_libraries(toys_test_all_dsp PRIVATE toys_dsp)
    add_test(NAME AllDspProcessors COMMAND toys_test_all_dsp)
endif()

# ------------------------------------------------------------------------------
# Native DAW Plugins (23 VST3 + CLAP on Linux/Windows; AU + VST3 + CLAP on macOS)
# ------------------------------------------------------------------------------
if(TOYS_BUILD_PLUGINS)
    if(NOT EXISTS "${CMAKE_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt")
        message(FATAL_ERROR "JUCE not found in third_party/JUCE. Run scripts/fetch-deps.sh first.")
    endif()
    if(NOT EXISTS "${CMAKE_SOURCE_DIR}/third_party/clap-juce-extensions/CMakeLists.txt")
        message(FATAL_ERROR "clap-juce-extensions not found in third_party/clap-juce-extensions. Run scripts/fetch-deps.sh first.")
    endif()

    add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)
    set(CLAP_JUCE_EXTENSIONS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory(third_party/clap-juce-extensions EXCLUDE_FROM_ALL)

    include(plugins/cmake/ToysJucePrecompiled.cmake)
    toys_setup_precompiled_juce()

    # Category A — Saturation, Tube Preamps & Dynamics Destruction
    toys_add_plugin(TARGET ToysGuillotine    ENUM_NAME Guillotine    PRODUCT_NAME "Guillotine"     SLUG guillotine    PLUGIN_CODE TyGu VST3_CAT "Fx|Distortion"  CLAP_FEATURES audio-effect distortion)
    toys_add_plugin(TARGET ToysGlowTube      ENUM_NAME GlowTube      PRODUCT_NAME "GlowTube"       SLUG glowtube      PLUGIN_CODE TyGt VST3_CAT "Fx|Distortion"  CLAP_FEATURES audio-effect distortion)
    toys_add_plugin(TARGET ToysPocketGlow    ENUM_NAME PocketGlow    PRODUCT_NAME "PocketGlow"     SLUG pocketglow    PLUGIN_CODE TyPg VST3_CAT "Fx|Distortion"  CLAP_FEATURES audio-effect distortion)
    toys_add_plugin(TARGET ToysGremlinDeluxe ENUM_NAME GremlinDeluxe PRODUCT_NAME "Gremlin Deluxe" SLUG gremlindeluxe PLUGIN_CODE TyGd VST3_CAT "Fx|Dynamics"    CLAP_FEATURES audio-effect compressor distortion)
    toys_add_plugin(TARGET ToysGremlin       ENUM_NAME Gremlin       PRODUCT_NAME "Gremlin"        SLUG gremlin       PLUGIN_CODE TyGm VST3_CAT "Fx|Dynamics"    CLAP_FEATURES audio-effect compressor distortion)

    # Category B — Echo, Tape, Retro Digital & Granular Delays
    toys_add_plugin(TARGET ToysEchoKid       ENUM_NAME EchoKid       PRODUCT_NAME "EchoKid"        SLUG echokid       PLUGIN_CODE TyEk VST3_CAT "Fx|Delay"       CLAP_FEATURES audio-effect delay)
    toys_add_plugin(TARGET ToysEchoKidJr     ENUM_NAME EchoKidJr     PRODUCT_NAME "EchoKid Jr"     SLUG echokidjr     PLUGIN_CODE TyEj VST3_CAT "Fx|Delay"       CLAP_FEATURES audio-effect delay)
    toys_add_plugin(TARGET ToysTimeWarp93    ENUM_NAME TimeWarp93    PRODUCT_NAME "TimeWarp 93"    SLUG timewarp93    PLUGIN_CODE TyTw VST3_CAT "Fx|Delay"       CLAP_FEATURES audio-effect delay)
    toys_add_plugin(TARGET ToysPocketTap     ENUM_NAME PocketTap     PRODUCT_NAME "PocketTap"      SLUG pockettap     PLUGIN_CODE TyPt VST3_CAT "Fx|Delay"       CLAP_FEATURES audio-effect delay)
    toys_add_plugin(TARGET ToysPrismGrain    ENUM_NAME PrismGrain    PRODUCT_NAME "PrismGrain"     SLUG prismgrain    PLUGIN_CODE TyPr VST3_CAT "Fx|Delay"       CLAP_FEATURES audio-effect granular delay)

    # Category C — Plate & Experimental Spatial Reverbs
    toys_add_plugin(TARGET ToysUltraPlate    ENUM_NAME UltraPlate    PRODUCT_NAME "UltraPlate"     SLUG ultraplate    PLUGIN_CODE TyUp VST3_CAT "Fx|Reverb"      CLAP_FEATURES audio-effect reverb)
    toys_add_plugin(TARGET ToysPocketPlate   ENUM_NAME PocketPlate   PRODUCT_NAME "PocketPlate"    SLUG pocketplate   PLUGIN_CODE TyPp VST3_CAT "Fx|Reverb"      CLAP_FEATURES audio-effect reverb)
    toys_add_plugin(TARGET ToysNebulaBlender ENUM_NAME NebulaBlender PRODUCT_NAME "NebulaBlender"  SLUG nebulablender PLUGIN_CODE TyNb VST3_CAT "Fx|Reverb"      CLAP_FEATURES audio-effect reverb)

    # Category D — Pitch, Vocal Formant & Stereo Widening
    toys_add_plugin(TARGET ToysAlterKid      ENUM_NAME AlterKid      PRODUCT_NAME "AlterKid"       SLUG alterkid      PLUGIN_CODE TyAk VST3_CAT "Fx|Pitch Shift" CLAP_FEATURES audio-effect pitch-shifter NEEDS_MIDI_INPUT)
    toys_add_plugin(TARGET ToysWideShift     ENUM_NAME WideShift     PRODUCT_NAME "WideShift"      SLUG wideshift     PLUGIN_CODE TyWs VST3_CAT "Fx|Spatial"     CLAP_FEATURES audio-effect chorus stereo)
    toys_add_plugin(TARGET ToysPocketShift   ENUM_NAME PocketShift   PRODUCT_NAME "PocketShift"    SLUG pocketshift   PLUGIN_CODE TyPs VST3_CAT "Fx|Spatial"     CLAP_FEATURES audio-effect chorus stereo)

    # Category E — Rhythmic Modulation, Filters, Phasing, Panning & Tremolo
    toys_add_plugin(TARGET ToysFreakFilter1  ENUM_NAME FreakFilter1  PRODUCT_NAME "FreakFilter 1"  SLUG freakfilter1  PLUGIN_CODE TyF1 VST3_CAT "Fx|Filter"      CLAP_FEATURES audio-effect filter)
    toys_add_plugin(TARGET ToysFreakFilter2  ENUM_NAME FreakFilter2  PRODUCT_NAME "FreakFilter 2"  SLUG freakfilter2  PLUGIN_CODE TyF2 VST3_CAT "Fx|Filter"      CLAP_FEATURES audio-effect filter)
    toys_add_plugin(TARGET ToysPhaseQueen    ENUM_NAME PhaseQueen    PRODUCT_NAME "PhaseQueen"     SLUG phasequeen    PLUGIN_CODE TyPq VST3_CAT "Fx|Modulation"  CLAP_FEATURES audio-effect phaser)
    toys_add_plugin(TARGET ToysPanBox        ENUM_NAME PanBox        PRODUCT_NAME "PanBox"         SLUG panbox        PLUGIN_CODE TyPb VST3_CAT "Fx|Modulation"  CLAP_FEATURES audio-effect panner)
    toys_add_plugin(TARGET ToysTremoloBox    ENUM_NAME TremoloBox    PRODUCT_NAME "TremoloBox"     SLUG tremolobox    PLUGIN_CODE TyTb VST3_CAT "Fx|Modulation"  CLAP_FEATURES audio-effect tremolo)

    # Category F — Broadcast Console EQ
    toys_add_plugin(TARGET ToysKlangQ        ENUM_NAME KlangQ        PRODUCT_NAME "Klang-Q"        SLUG klangq        PLUGIN_CODE TyKq VST3_CAT "Fx|EQ"          CLAP_FEATURES audio-effect equalizer)

    # Category G — Master Multi-Effect Chaining Rack
    toys_add_plugin(TARGET ToysToyBoxRack    ENUM_NAME ToyBoxRack    PRODUCT_NAME "ToyBox Rack"    SLUG toyboxrack    PLUGIN_CODE TyRk VST3_CAT "Fx"             CLAP_FEATURES audio-effect multi-effects)

    if(TOYS_BUILD_TESTS)
        add_executable(toys_test_telemetry tests/test_telemetry.cpp)
        target_link_libraries(toys_test_telemetry PRIVATE
            toys_juce_shared
            juce::juce_recommended_config_flags
        )
        add_test(NAME Telemetry COMMAND toys_test_telemetry)
    endif()

    if(TOYS_BUILD_TESTS AND UNIX AND NOT APPLE)
        add_executable(toys_validate_plugins tests/validate_plugins.cpp)
        target_include_directories(toys_validate_plugins PRIVATE
            ${CMAKE_SOURCE_DIR}/third_party/clap-juce-extensions/clap-libs/clap/include
        )
        target_link_libraries(toys_validate_plugins PRIVATE ${CMAKE_DL_LIBS} toys_dsp)
        target_compile_definitions(toys_validate_plugins PRIVATE
            TOYS_BUILD_DIR="${CMAKE_BINARY_DIR}"
        )
    endif()
endif()
