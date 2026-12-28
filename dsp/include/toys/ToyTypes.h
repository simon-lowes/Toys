#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace toys {

enum class ToyId : int {
    // Category A — Saturation, Tube Preamps & Dynamics Destruction
    Guillotine = 0,     // Decapitator
    GlowTube,           // Radiator
    PocketGlow,         // Little Radiator
    GremlinDeluxe,      // Devil-Loc Deluxe
    Gremlin,            // Devil-Loc

    // Category B — Echo, Tape, Retro Digital & Granular Delays
    EchoKid,            // EchoBoy
    EchoKidJr,          // EchoBoy Jr.
    TimeWarp93,         // PrimalTap
    PocketTap,          // Little PrimalTap
    PrismGrain,         // Crystallizer

    // Category C — Plate & Experimental Spatial Reverbs
    UltraPlate,         // SuperPlate
    PocketPlate,        // Little Plate
    NebulaBlender,      // SpaceBlender

    // Category D — Pitch, Vocal Formant & Stereo Widening
    AlterKid,           // Little AlterBoy
    WideShift,          // MicroShift
    PocketShift,        // Little MicroShift

    // Category E — Rhythmic Modulation, Filters, Phasing, Panning & Tremolo
    FreakFilter1,       // FilterFreak
    FreakFilter2,       // FilterFreak 2
    PhaseQueen,         // PhaseMistress
    PanBox,             // PanMan
    TremoloBox,         // Tremolator

    // Category F — Broadcast Console EQ
    KlangQ,             // Sie-Q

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
    const char* lineage = "";     // Soundtoys 1:1 lineage e.g. "Reimagines Decapitator"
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
