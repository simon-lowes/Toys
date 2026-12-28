#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace toys {

enum class ToyId : int {
    // Category A — Saturation, Tube Preamps & Dynamics Destruction
    Guillotine = 0,     // Five-circuit analog saturator
    GlowTube,           // Dual-stage vacuum tube preamp
    PocketGlow,         // Single-stage tube warmer
    GremlinDeluxe,      // Program limiter & crunch
    Gremlin,            // Two-knob dynamics smasher

    // Category B — Echo, Tape, Retro Digital & Granular Delays
    EchoKid,            // Multi-voice tape & BBD echo
    EchoKidJr,          // Compact analog echo pedal
    TimeWarp93,         // Dual clock-divided retro delay
    PocketTap,          // Lo-fi clock-halving delay
    PrismGrain,         // Reverse granular pitch shimmer

    // Category C — Plate & Experimental Spatial Reverbs
    UltraPlate,         // Five-tank electromechanical plate
    PocketPlate,        // Little Plate
    NebulaBlender,      // Non-linear swarm reverb

    // Category D — Pitch, Vocal Formant & Stereo Widening
    AlterKid,           // Vocal pitch & formant shifter
    WideShift,          // Micro-pitch stereo doubler
    PocketShift,        // One-knob ADT stereo widener

    // Category E — Rhythmic Modulation, Filters, Phasing, Panning & Tremolo
    FreakFilter1,       // Rhythmic multi-pole analog filter
    FreakFilter2,       // Dual serial/parallel formant filter
    PhaseQueen,         // Multi-stage barberpole phaser
    PanBox,             // Rhythmic psychoacoustic auto-panner
    TremoloBox,         // Harmonic & rhythmic tube tremolo

    // Category F — Broadcast Console EQ
    KlangQ,             // Inductor air broadcast equalizer

    // Category G — Master Multi-Effect Chaining Rack
    ToyBoxRack,         // Effect Rack

    Count
};

constexpr int kNumToys = static_cast<int>(ToyId::Count);
constexpr int kNumIndividualToys = kNumToys - 1;
constexpr int kMaxRackSlots = 8;
constexpr int kMaxParamsPerToy = 24;
constexpr int kVizCurveSize = 32;

enum class ToyCategory : int {
    Saturation = 0,
    Delay,
    Reverb,
    PitchWidth,
    ModFilter,
    Eq,
    Rack
};

enum class ParamKind : int {
    Float = 0,
    Choice,
    Bool
};

struct ParamSpec {
    const char* id = "";
    const char* name = "";
    const char* unit = "";
    ParamKind kind = ParamKind::Float;
    float minVal = 0.0f;
    float maxVal = 1.0f;
    float defaultVal = 0.0f;
    float step = 0.0f;
    float skew = 1.0f;            // >1 expands high end, <1 expands low end
    bool isXMod = false;          // True for creative upgrade "X-MOD" controls
    bool isStepped = false;
    std::vector<const char*> choices;
};

struct PresetSpec {
    const char* name = "";
    const char* category = "";
    std::vector<float> values;    // Ordered matching metadata.params
};

struct ToyMetadata {
    ToyId id = ToyId::Guillotine;
    const char* name = "";
    const char* slug = "";        // e.g. "guillotine"
    const char* code = "";        // 4-char AU/VST code e.g. "TyGu"
    const char* lineage = "";     // Hardware archetype subtitle
    const char* tagline = "";
    const char* upgradeNote = ""; // Short description of creative upgrades
    ToyCategory category = ToyCategory::Saturation;
    uint32_t accentHex = 0xD95D39;
    uint32_t panelHex = 0x232426;
    uint32_t panelAltHex = 0x2D2F33;
    const char* vst3Category = "Fx";
    bool needsMidiInput = false;
    std::vector<ParamSpec> params;
    std::vector<PresetSpec> presets;
};

struct TransportInfo {
    double bpm = 120.0;
    double ppqPosition = 0.0;
    bool isPlaying = false;
    int timeSigNum = 4;
    int timeSigDenom = 4;
    int midiNote = -1;            // Latest active MIDI note (0..127), -1 if none
    float midiVelocity = 0.0f;
    const float* sidechainL = nullptr;
    const float* sidechainR = nullptr;
};

struct MeterSnapshot {
    float inPeakL = 0.0f;
    float inPeakR = 0.0f;
    float outPeakL = 0.0f;
    float outPeakR = 0.0f;
    float inRmsL = 0.0f;
    float inRmsR = 0.0f;
    float outRmsL = 0.0f;
    float outRmsR = 0.0f;
    float gainReductionDb = 0.0f;  // Positive dB reduction or drive intensity
    float correlation = 1.0f;      // Stereo phase correlation (-1..+1)
    float modValue = 0.0f;         // Current LFO / envelope / rhythm value (0..1)
    float auxValue = 0.0f;         // Detected pitch Hz, grain count, or recycle level
    std::array<float, kVizCurveSize> vizCurve{}; // Mode-aware curve (0..1 normalized)
};

} // namespace toys
