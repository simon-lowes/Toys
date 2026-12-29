#include "ToyFactories.h"
#include "toys/ToyProcessor.h"

#include <cstring>
#include <vector>

namespace toys {

namespace {

ParamSpec pFloat(const char* id, const char* name, float minV, float maxV, float defV,
                 const char* unit = "", float skew = 1.0f, bool xmod = false, float step = 0.0f) {
    ParamSpec p;
    p.id = id; p.name = name; p.unit = unit; p.kind = ParamKind::Float;
    p.minVal = minV; p.maxVal = maxV; p.defaultVal = defV;
    p.step = step; p.skew = skew; p.isXMod = xmod;
    return p;
}

ParamSpec pBool(const char* id, const char* name, bool defV, bool xmod = false) {
    ParamSpec p;
    p.id = id; p.name = name; p.kind = ParamKind::Bool;
    p.minVal = 0.0f; p.maxVal = 1.0f; p.defaultVal = defV ? 1.0f : 0.0f;
    p.step = 1.0f; p.isXMod = xmod; p.isStepped = true;
    return p;
}

ParamSpec pChoice(const char* id, const char* name, std::vector<const char*> choices,
                  int defIdx, bool xmod = false) {
    ParamSpec p;
    p.id = id; p.name = name; p.kind = ParamKind::Choice;
    p.minVal = 0.0f;
    p.maxVal = static_cast<float>(choices.size() > 0 ? choices.size() - 1 : 0);
    p.defaultVal = static_cast<float>(defIdx);
    p.step = 1.0f; p.isXMod = xmod; p.isStepped = true;
    p.choices = std::move(choices);
    return p;
}

const std::vector<const char*>& divisions() {
    static const std::vector<const char*> d = {
        "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T",
        "1/8D", "1/4", "1/2T", "1/4D", "1/2", "1/1", "2/1"
    };
    return d;
}

const std::vector<const char*>& preDelayDivisions() {
    static const std::vector<const char*> d = {
        "1/64T", "1/64", "1/32T", "1/64D", "1/32", "1/16T", "1/32D",
        "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4", "1/2"
    };
    return d;
}

const std::vector<const char*>& patterns() {
    static const std::vector<const char*> p = {
        "Funk", "Tresillo", "Ramp Down", "Trance Gate",
        "Breakbeat", "Swell", "Euclidean 5/16", "Jitter"
    };
    return p;
}

const std::vector<ToyMetadata>& buildCatalog() {
    static const std::vector<ToyMetadata> kCatalog = {
        // 0. Guillotine
        {ToyId::Guillotine, "Guillotine", "guillotine", "TyGu",
         "Five-Circuit Analog Saturator",
         "Five-circuit analog saturation, +18 dB Chop boost, and transient-aware clipping.",
         "X-MOD: Continuous Model Morph, Transient Guard, 2x/4x polyphase oversampling.",
         ToyCategory::Saturation, 0xD95D39, 0x222325, 0x2E2F33, "Fx|Distortion", false,
         {
             pChoice("style", "Style", {"I · Tape", "II · Germanium", "III · Iron", "IV · Triode", "V · Pentode"}, 0),
             pFloat("drive", "Drive", 0, 10, 3.5f, ""),
             pBool("punish", "Chop", false),
             pFloat("lowcut", "Low Cut", 20, 500, 20.0f, "Hz", 0.4f),
             pBool("thump", "Thump", false),
             pFloat("tone", "Tone", -1, 1, 0.0f, ""),
             pFloat("highcut", "High Cut", 1500, 22000, 20000.0f, "Hz", 0.4f),
             pBool("steep", "Steep", false),
             pFloat("output", "Output", -24, 24, 0.0f, "dB"),
             pBool("autogain", "Auto Gain", true),
             pFloat("mix", "Mix", 0, 1, 1.0f, ""),
             pFloat("morph", "Model Morph", -0.5f, 0.5f, 0.0f, "", 1.0f, true),
             pFloat("tguard", "Transient Guard", -1, 1, 0.0f, "", 1.0f, true),
             pChoice("oversample", "Oversample", {"1x", "2x", "4x"}, 1, true)
         },
         {
             {"Warm Tape Console", "Subtle", {0, 2.8f, 0, 30, 0, 0.05f, 18500, 0, 0, 1, 1, 0, 0, 1}},
             {"Beefy Drum Bus", "Drums", {2, 5.2f, 0, 45, 1, 0.1f, 14500, 0, 0, 1, 0.65f, 0.25f, -0.55f, 1}},
             {"Chopped Snare", "Drums", {4, 6.5f, 1, 100, 1, 0.2f, 11000, 0, -2, 1, 0.55f, 0, 0.4f, 2}},
             {"Triode Vocal Edge", "Vocals", {3, 4.2f, 0, 95, 0, 0.25f, 16000, 0, 0, 1, 0.72f, 0, -0.25f, 1}},
             {"Dirty Synth Fuzz", "Synth", {1, 8.2f, 1, 60, 0, -0.15f, 7500, 1, -1, 1, 1, 0.35f, 0.5f, 2}},
             {"808 Sub Growl", "Bass", {2, 6.0f, 0, 35, 1, -0.25f, 4200, 1, -1.5f, 1, 0.78f, 0.3f, 0.25f, 2}},
             {"Mastering Tape Kiss", "Mix Bus", {0, 1.4f, 0, 22, 0, 0.02f, 20000, 0, 0, 1, 0.45f, 0, -0.15f, 2}},
             {"Lo-Fi Radio Break", "Creative", {1, 7.0f, 0, 320, 0, 0.35f, 3400, 1, 0, 1, 1, 0, 0, 1}},
             {"Acoustic Body Warm", "Guitar", {0, 2.5f, 0, 80, 0, -0.12f, 15000, 0, 0, 1, 0.5f, 0.2f, -0.3f, 1}},
             {"Crunchy Parallel Vox", "Vocals", {4, 5.8f, 1, 160, 0, 0.3f, 13000, 0, -3, 1, 0.32f, -0.2f, -0.4f, 2}}
         }},

        // 1. GlowTube
        {ToyId::GlowTube, "GlowTube", "glowtube", "TyGt",
         "Dual-Stage Vacuum Tube Preamp",
         "Dual-stage vintage vacuum tube mixer with interactive passive tone stacks.",
         "X-MOD: B+ rail Power Sag compression and Vari-Bias harmonic asymmetry.",
         ToyCategory::Saturation, 0xDF7A2E, 0x262420, 0x33302B, "Fx|Distortion", false,
         {
             pFloat("input", "Input", 0, 10, 4.0f),
             pFloat("output", "Output", -24, 24, 0.0f, "dB"),
             pFloat("bass", "Bass", -12, 12, 0.0f, "dB"),
             pFloat("treble", "Treble", -12, 12, 0.0f, "dB"),
             pBool("micline", "Mic Boost", false),
             pBool("noise", "Hum/Noise", false),
             pFloat("mix", "Mix", 0, 1, 1.0f),
             pFloat("sag", "Power Sag", 0, 1, 0.25f, "", 1.0f, true),
             pFloat("bias", "Vari-Bias", 0, 1, 0.35f, "", 1.0f, true)
         },
         {
             {"Soul DI Warmth", "Bass", {4.5f, 0, 3.0f, -1.5f, 0, 0, 1, 0.45f, 0.3f}},
             {"Sagged Guitar Pre", "Guitar", {7.2f, -1, 1.5f, 2.5f, 1, 0, 0.9f, 0.78f, 0.65f}},
             {"Broadcast Vocal", "Vocals", {3.8f, 0, -1.0f, 3.5f, 0, 0, 0.7f, 0.2f, 0.25f}},
             {"Hot Tube Overload", "Creative", {9.5f, -3, 2.0f, 1.0f, 1, 1, 0.85f, 0.85f, 0.85f}},
             {"Smooth Drum Glue", "Drums", {5.0f, -0.5f, 2.5f, 1.5f, 0, 0, 0.55f, 0.52f, 0.4f}},
             {"Silk Tine EP Preamp", "Keys", {3.2f, 0, 1.0f, 2.8f, 0, 0, 0.8f, 0.32f, 0.2f}},
             {"Fat Synth Thickener", "Synth", {6.4f, -1.5f, 3.5f, -0.5f, 0, 0, 0.85f, 0.62f, 0.55f}},
             {"Clean Console Line", "Mix Bus", {1.8f, 0, 0.5f, 0.8f, 0, 0, 0.5f, 0.12f, 0.15f}},
             {"Lo-Fi Dusty Mic", "Lo-Fi", {6.8f, -1, -3.5f, -4.0f, 1, 1, 0.9f, 0.7f, 0.75f}},
             {"Punchy Kick Iron", "Drums", {5.8f, -1, 4.5f, 0.0f, 0, 0, 0.7f, 0.68f, 0.42f}}
         }},

        // 2. PocketGlow
        {ToyId::PocketGlow, "PocketGlow", "pocketglow", "TyPg",
         "Single-Stage Tube Warmer",
         "Compact single-knob vacuum tube warmer with vintage transformer bloom.",
         "X-MOD: 12 kHz inductive Transformer Air and loudness-matched Auto-Trim.",
         ToyCategory::Saturation, 0xE28E36, 0x262523, 0x34322E, "Fx|Distortion", false,
         {
             pFloat("heat", "Heat", 0, 10, 3.5f),
             pFloat("mix", "Mix", 0, 1, 1.0f),
             pBool("bias", "Hot Bias", false),
             pBool("noise", "Noise", false),
             pFloat("air", "Transformer Air", 0, 1, 0.3f, "", 1.0f, true),
             pBool("autotrim", "Auto-Trim", true, true)
         },
         {
             {"Subtle Glue", "Mix Bus", {2.2f, 0.55f, 0, 0, 0.45f, 1}},
             {"Silky Air Vocal", "Vocals", {3.8f, 0.8f, 0, 0, 0.85f, 1}},
             {"Cranked Stomp", "Guitar", {8.4f, 1.0f, 1, 0, 0.35f, 1}},
             {"Dusty Room", "Lo-Fi", {6.0f, 0.75f, 1, 1, 0.1f, 1}},
             {"Bass Tube DI", "Bass", {5.2f, 0.85f, 0, 0, 0.2f, 1}},
             {"Bright Acoustic Lift", "Guitar", {2.8f, 0.65f, 0, 0, 0.78f, 1}},
             {"Parallel Drum Heat", "Drums", {7.4f, 0.42f, 1, 0, 0.5f, 1}},
             {"Mastering Air Polish", "Mix Bus", {1.2f, 0.35f, 0, 0, 0.68f, 1}},
             {"Analog Synth Spark", "Synth", {6.2f, 0.7f, 1, 0, 0.62f, 1}},
             {"Velvet Keys", "Keys", {3.0f, 0.6f, 0, 0, 0.32f, 1}}
         }},

        // 3. GremlinDeluxe
        {ToyId::GremlinDeluxe, "Gremlin Deluxe", "gremlindeluxe", "TyGd",
         "Program Limiter & Crunch",
         "Brutal PA distance-limiter smasher with post-crush transistor clip.",
         "X-MOD: SubGuard sidechain HPF/clean sub blend and linked 80s SmashGate.",
         ToyCategory::Saturation, 0xC83E3B, 0x242121, 0x322C2C, "Fx|Dynamics", false,
         {
             pFloat("crush", "Crush", 0, 10, 5.5f),
             pFloat("crunch", "Crunch", 0, 10, 4.0f),
             pBool("fast", "Fast Release", false),
             pFloat("darkness", "Darkness", 0, 10, 3.0f),
             pFloat("mix", "Mix", 0, 1, 1.0f),
             pFloat("subguard", "SubGuard SC", 20, 250, 80.0f, "Hz", 0.5f, true),
             pFloat("smashgate", "SmashGate", 0, 1, 0.0f, "", 1.0f, true)
         },
         {
             {"Exploding Drum Room", "Drums", {7.5f, 6.0f, 0, 4.0f, 0.7f, 95, 0}},
             {"80s Gated Snare", "Drums", {8.2f, 5.0f, 1, 2.5f, 0.85f, 120, 0.45f}},
             {"Punchy Parallel Bus", "Drums", {6.0f, 3.2f, 1, 1.8f, 0.42f, 140, 0}},
             {"Blown Out Break", "Creative", {9.8f, 8.8f, 1, 5.5f, 0.9f, 60, 0.2f}},
             {"Vocal Whisper Smash", "Vocals", {5.2f, 2.4f, 0, 2.2f, 0.35f, 160, 0}},
             {"Dark Pumping Room", "Drums", {8.5f, 4.5f, 0, 7.2f, 0.6f, 110, 0}},
             {"Aggressive Bass Grit", "Bass", {6.5f, 6.8f, 1, 3.0f, 0.55f, 180, 0}},
             {"Tight Overhead Bite", "Drums", {4.8f, 2.0f, 1, 1.2f, 0.32f, 220, 0}},
             {"Gated Synth Stabs", "Synth", {7.2f, 5.5f, 1, 2.8f, 0.75f, 90, 0.58f}},
             {"Subtle Density Blend", "Mix Bus", {3.2f, 1.5f, 0, 1.5f, 0.22f, 130, 0}}
         }},

        // 4. Gremlin
        {ToyId::Gremlin, "Gremlin", "gremlin", "TyGm",
         "Two-Knob Dynamics Smasher",
         "Instant two-knob FET/diode smashing for drums, bass, and mangled rooms.",
         "X-MOD: Built-in Mix, SubGuard bass anchor, and Fast/Slow release trim.",
         ToyCategory::Saturation, 0xB8423F, 0x242222, 0x332E2E, "Fx|Dynamics", false,
         {
             pFloat("crush", "Crush", 0, 10, 5.0f),
             pFloat("crunch", "Crunch", 0, 10, 3.5f),
             pFloat("mix", "Mix", 0, 1, 0.65f, "", 1.0f, true),
             pFloat("subguard", "SubGuard", 0, 1, 0.3f, "", 1.0f, true),
             pBool("fast", "Fast Release", false, true)
         },
         {
             {"Instant Attitude", "Drums", {5.5f, 3.5f, 0.5f, 0.5f, 0}},
             {"Heavy Parallel Smash", "Drums", {8.8f, 7.2f, 0.38f, 0.7f, 1}},
             {"Filthy Mono Bass", "Bass", {6.8f, 6.5f, 0.6f, 0.85f, 1}},
             {"Room Mic Monster", "Drums", {9.5f, 5.0f, 0.72f, 0.4f, 0}},
             {"Vocal Edge Kiss", "Vocals", {4.2f, 2.2f, 0.25f, 0.75f, 1}},
             {"Broken Breakbeat", "Creative", {9.8f, 9.0f, 0.85f, 0.2f, 1}},
             {"Snare Crack", "Drums", {6.4f, 4.8f, 0.45f, 0.6f, 1}},
             {"Guitar Sustain Fuzz", "Guitar", {7.5f, 6.2f, 0.62f, 0.35f, 0}},
             {"Light Drum Glue", "Drums", {3.0f, 1.8f, 0.32f, 0.65f, 0}},
             {"Synth Pump Crush", "Synth", {8.0f, 5.4f, 0.52f, 0.5f, 1}}
         }},

        // 5. EchoKid
        {ToyId::EchoKid, "EchoKid", "echokid", "TyEk",
         "Multi-Voice Tape & BBD Echo",
         "Twelve vintage tape, BBD, oil-can, and radio echo voicings with swing groove.",
         "X-MOD: Envelope-following Auto-Duck and bipolar Tape Drift / Octave Shimmer.",
         ToyCategory::Delay, 0x6A8D5E, 0x1F241F, 0x2B332A, "Fx|Delay", false,
         {
             pChoice("mode", "Mode", {"Single", "Dual", "Ping-Pong", "Rhythm"}, 2),
             pFloat("time", "Time", 10, 2000, 375.0f, "ms", 0.45f),
             pBool("sync", "Tempo Sync", true),
             pChoice("division", "Division", divisions(), 7),
             pFloat("feedback", "Feedback", 0, 1.05f, 0.45f),
             pChoice("style", "Style", {
                 "Master Tape", "Studio Tape", "Tube Tape", "Multi-Head",
                 "Chorus BBD", "Dark BBD", "Oil Can", "Studio Digital",
                 "Cheap Tape", "Telephone", "FM Radio", "Ambient"
             }, 1),
             pFloat("groove", "Groove", -1, 1, 0.0f),
             pFloat("feel", "Feel", -1, 1, 0.0f),
             pFloat("sat", "Saturation", 0, 1, 0.25f),
             pFloat("lowcut", "Low Cut", 20, 1200, 80.0f, "Hz", 0.5f),
             pFloat("highcut", "High Cut", 800, 18000, 9000.0f, "Hz", 0.45f),
             pFloat("width", "Width", 0, 1, 0.75f),
             pFloat("wobble", "Wobble", 0, 1, 0.22f),
             pFloat("mix", "Mix", 0, 1, 0.38f),
             pFloat("duck", "Auto-Duck", 0, 1, 0.25f, "", 1.0f, true),
             pFloat("shimdrift", "Drift / Shimmer", -1, 1, 0.0f, "", 1.0f, true)
         },
         {
             {"Dotted 8th Ping-Pong", "Vocals", {2, 375, 1, 7, 0.52f, 2, 0.05f, 0, 0.35f, 180, 7200, 0.9f, 0.25f, 0.36f, 0.55f, 0}},
             {"Dub Multi-Head", "Dub", {2, 375, 1, 7, 0.78f, 3, 0.15f, 0.1f, 0.65f, 200, 4200, 0.85f, 0.52f, 0.48f, 0.2f, -0.55f}},
             {"Shimmering Tape Clouds", "Ambient", {1, 500, 1, 8, 0.64f, 11, 0, 0, 0.25f, 140, 10500, 1.0f, 0.35f, 0.45f, 0.3f, 0.72f}},
             {"Rhythm Groove Taps", "Synth", {3, 375, 1, 5, 0.46f, 4, 0.35f, 0, 0.4f, 160, 5600, 0.95f, 0.3f, 0.4f, 0.3f, 0}},
             {"Vintage Slapback", "Guitar", {0, 115, 0, 2, 0.16f, 1, 0, 0, 0.5f, 120, 6800, 0.45f, 0.2f, 0.38f, 0, 0}},
             {"Stereo Dual 1/4 + 1/8", "Vocals", {1, 500, 1, 8, 0.44f, 0, 0.0f, 0.05f, 0.18f, 220, 8800, 0.95f, 0.15f, 0.32f, 0.62f, 0}},
             {"BBD Dark Analog", "Guitar", {0, 310, 1, 5, 0.58f, 5, 0, 0, 0.42f, 190, 3400, 0.6f, 0.4f, 0.36f, 0.25f, -0.25f}},
             {"Telephone Throw", "Vocals", {2, 250, 1, 5, 0.55f, 9, 0, 0, 0.68f, 540, 2800, 0.75f, 0.12f, 0.42f, 0.65f, 0}},
             {"Oil Can Pulse", "Keys", {0, 280, 0, 6, 0.52f, 6, 0.2f, 0.1f, 0.48f, 210, 4600, 0.8f, 0.75f, 0.4f, 0.15f, -0.35f}},
             {"Clean Digital Micro", "Mix Bus", {1, 45, 0, 1, 0.14f, 7, 0, 0, 0.08f, 180, 13500, 0.92f, 0.08f, 0.22f, 0, 0}}
         }},

        // 6. EchoKidJr
        {ToyId::EchoKidJr, "EchoKid Jr.", "echokidjr", "TyEj",
         "Compact Analog Echo Pedal",
         "Seven iconic tape and analog echo voices in an effortless pedalboard layout.",
         "X-MOD: One-knob Auto-Duck and momentary Dub Hold / Infinite Throw.",
         ToyCategory::Delay, 0x7FA36E, 0x202520, 0x2D342C, "Fx|Delay", false,
         {
             pChoice("style", "Style", {"Studio", "Tube Tape", "Multi-Head", "Chorus BBD", "Ambient", "Cheap", "Transmitter"}, 1),
             pFloat("time", "Time", 10, 2000, 320.0f, "ms", 0.45f),
             pBool("sync", "Sync", true),
             pChoice("division", "Division", divisions(), 5),
             pFloat("feedback", "Feedback", 0, 0.98f, 0.42f),
             pFloat("sat", "Saturation", 0, 1, 0.3f),
             pChoice("mode", "Mode", {"Normal", "Wide", "Ping-Pong"}, 2),
             pFloat("glide", "Glide", 0, 1, 0.4f),
             pFloat("mix", "Mix", 0, 1, 0.35f),
             pFloat("duck", "Duck", 0, 1, 0.25f, "", 1.0f, true),
             pBool("hold", "Dub Hold", false, true)
         },
         {
             {"Quick Vocal Bounce", "Vocals", {1, 300, 1, 7, 0.42f, 0.35f, 2, 0.35f, 0.35f, 0.55f, 0}},
             {"Wide Chorus BBD Wash", "Guitar", {3, 420, 1, 8, 0.58f, 0.42f, 1, 0.65f, 0.44f, 0.25f, 0}},
             {"Transmitter Slap", "Lo-Fi", {6, 140, 0, 2, 0.3f, 0.72f, 0, 0.2f, 0.42f, 0, 0}},
             {"Dub Space Swell", "Dub", {2, 375, 1, 7, 0.78f, 0.55f, 2, 0.55f, 0.5f, 0.2f, 0}},
             {"Ambient Diffused Pad", "Ambient", {4, 520, 1, 10, 0.68f, 0.25f, 1, 0.72f, 0.48f, 0.3f, 0}},
             {"Cheap Tape Grit", "Lo-Fi", {5, 220, 0, 4, 0.48f, 0.78f, 1, 0.68f, 0.4f, 0.1f, 0}},
             {"Lead Guitar Quarter", "Guitar", {1, 480, 1, 8, 0.38f, 0.4f, 0, 0.3f, 0.32f, 0.42f, 0}},
             {"Snare Throw 1/4D", "Drums", {0, 350, 1, 10, 0.44f, 0.3f, 2, 0.25f, 0.28f, 0.65f, 0}},
             {"Tight Double Wide", "Vocals", {0, 68, 0, 1, 0.12f, 0.22f, 1, 0.15f, 0.26f, 0, 0}},
             {"Infinite Dub Hold", "Creative", {2, 320, 1, 5, 0.85f, 0.6f, 2, 0.5f, 0.52f, 0, 1}}
         }},

        // 7. TimeWarp93
        {ToyId::TimeWarp93, "TimeWarp 93", "timewarp93", "TyTw",
         "Dual Clock-Divided Retro Delay",
         "1978 dual retro digital delay with 2x/4x/8x clock-divider lo-fi magic.",
         "X-MOD: Beat-sliced Stutter Freeze and variable mu-law Bit Grit companding.",
         ToyCategory::Delay, 0x4E8E9E, 0x1E2326, 0x293136, "Fx|Delay", false,
         {
             pFloat("delayA", "Delay A", 20, 1024, 256.0f, "ms", 0.55f),
             pFloat("delayB", "Delay B", 20, 1024, 384.0f, "ms", 0.55f),
             pChoice("multiply", "Multiply", {"1x", "2x", "4x", "8x"}, 1),
             pFloat("drive", "Input Drive", 0, 1, 0.25f),
             pFloat("feedback", "Feedback", 0, 1.08f, 0.55f),
             pChoice("fbmode", "FB Mode", {"Normal", "Cross", "Parallel"}, 1),
             pFloat("vcorate", "VCO Rate", 0.05f, 10, 0.7f, "Hz", 0.5f),
             pFloat("vcodepth", "VCO Depth", 0, 1, 0.28f),
             pFloat("rolloff", "Rolloff", 600, 16000, 6200.0f, "Hz", 0.45f),
             pBool("freeze", "Freeze", false),
             pFloat("mix", "Mix", 0, 1, 0.42f),
             pFloat("stutter", "Stutter Slice", 0, 1, 0.0f, "", 1.0f, true),
             pFloat("bitgrit", "Bit Grit", 0, 1, 0.2f, "", 1.0f, true)
         },
         {
             {"Classic Cross-Tap 2x", "Delay", {256, 384, 1, 0.25f, 0.55f, 1, 0.7f, 0.28f, 6200, 0, 0.42f, 0, 0.2f}},
             {"8x Crushed Memory", "Lo-Fi", {180, 270, 3, 0.55f, 0.62f, 1, 1.2f, 0.55f, 2800, 0, 0.52f, 0, 0.72f}},
             {"Metallic Flange Tap", "Synth", {28, 37, 0, 0.35f, 0.72f, 1, 0.45f, 0.65f, 9500, 0, 0.45f, 0, 0.15f}},
             {"Stutter Loop Rig", "Creative", {220, 330, 1, 0.3f, 0.5f, 2, 0.3f, 0.15f, 7000, 1, 0.65f, 0.65f, 0.25f}},
             {"Warm 1x Stereo Slap", "Vocals", {92, 138, 0, 0.22f, 0.24f, 0, 0.55f, 0.18f, 8800, 0, 0.34f, 0, 0.05f}},
             {"Dark 4x Dub Matrix", "Dub", {160, 240, 2, 0.48f, 0.74f, 1, 0.85f, 0.4f, 3400, 0, 0.48f, 0, 0.42f}},
             {"Wide Chorus Drift", "Guitar", {24, 31, 0, 0.18f, 0.35f, 2, 1.45f, 0.58f, 10500, 0, 0.5f, 0, 0.0f}},
             {"Driven Preamp Echo", "Guitar", {310, 465, 1, 0.78f, 0.52f, 1, 0.6f, 0.32f, 5200, 0, 0.38f, 0, 0.28f}},
             {"Long Ambient Decay", "Ambient", {480, 720, 2, 0.2f, 0.68f, 1, 0.35f, 0.45f, 4500, 0, 0.5f, 0, 0.35f}},
             {"Polyrhythm 3:4", "Synth", {250, 333, 1, 0.32f, 0.58f, 0, 0.9f, 0.22f, 7600, 0, 0.44f, 0, 0.18f}}
         }},

        // 8. PocketTap
        {ToyId::PocketTap, "PocketTap", "pockettap", "TyPt",
         "Lo-Fi Clock-Halving Delay",
         "Focused retro digital delay with lo-fi clock halving and instant Freeze.",
         "X-MOD: Reverse Freeze loop playback and organic VCO Drift.",
         ToyCategory::Delay, 0x629CAD, 0x1F2427, 0x2A3236, "Fx|Delay", false,
         {
             pFloat("time", "Time", 20, 1024, 300.0f, "ms", 0.55f),
             pFloat("feedback", "Feedback", 0, 1.05f, 0.5f),
             pFloat("adjust", "Adjust", 0, 1, 0.5f),
             pChoice("multiply", "Multiply", {"1x", "2x", "4x", "8x"}, 1),
             pBool("freeze", "Freeze", false),
             pFloat("mix", "Mix", 0, 1, 0.4f),
             pBool("revfreeze", "Reverse Freeze", false, true),
             pFloat("drift", "VCO Drift", 0, 1, 0.3f, "", 1.0f, true)
         },
         {
             {"Retro Warble", "Delay", {300, 0.5f, 0.45f, 1, 0, 0.42f, 0, 0.45f}},
             {"Broken Tape Loop", "Lo-Fi", {420, 0.68f, 0.25f, 3, 0, 0.5f, 0, 0.8f}},
             {"Reverse Drone Hold", "Ambient", {500, 0.7f, 0.65f, 1, 1, 0.65f, 1, 0.35f}},
             {"Clean 1x Vocal Slap", "Vocals", {115, 0.2f, 0.78f, 0, 0, 0.32f, 0, 0.12f}},
             {"Dub 4x Cavern", "Dub", {240, 0.76f, 0.38f, 2, 0, 0.46f, 0, 0.52f}},
             {"Jet Comb Sweep", "Synth", {25, 0.74f, 0.72f, 0, 0, 0.48f, 0, 0.85f}},
             {"Lo-Fi Keys Trail", "Keys", {380, 0.54f, 0.42f, 2, 0, 0.38f, 0, 0.6f}},
             {"Guitar Thickener", "Guitar", {64, 0.28f, 0.65f, 0, 0, 0.35f, 0, 0.32f}},
             {"8x Radio Ghost", "Creative", {190, 0.62f, 0.18f, 3, 0, 0.52f, 0, 0.7f}},
             {"Short Freeze Hitch", "Drums", {140, 0.5f, 0.55f, 0, 1, 0.6f, 0, 0.15f}}
         }},

        // 9. PrismGrain
        {ToyId::PrismGrain, "PrismGrain", "prismgrain", "TyPr",
         "Reverse Granular Pitch Shimmer",
         "Reverse-shift granular echo synth inspired by classic rack shimmer units.",
         "X-MOD: Dual-voice Harmonic Cloud intervals and 3D Stereo Scatter.",
         ToyCategory::Delay, 0xC99B3B, 0x24221C, 0x332F25, "Fx|Delay", false,
         {
             pFloat("pitch", "Pitch", -2400, 2400, 1200.0f, "ct"),
             pFloat("splice", "Splice", 25, 700, 180.0f, "ms", 0.5f),
             pFloat("delay", "Delay", 0, 1500, 240.0f, "ms", 0.5f),
             pFloat("recycle", "Recycle", 0, 0.96f, 0.48f),
             pBool("reverse", "Reverse", true),
             pFloat("gateduck", "Gate / Duck", -1, 1, 0.0f),
             pFloat("lowcut", "Low Cut", 20, 2000, 160.0f, "Hz", 0.5f),
             pFloat("highcut", "High Cut", 1200, 20000, 11000.0f, "Hz", 0.45f),
             pFloat("mix", "Mix", 0, 1, 0.45f),
             pChoice("cloud", "Harmonic Cloud", {"Unison", "+5th", "+Oct", "Maj7", "Min7", "5th+Oct"}, 2, true),
             pFloat("scatter", "Stereo Scatter", 0, 1, 0.55f, "", 1.0f, true)
         },
         {
             {"Heavenly Octave Shimmer", "Ambient", {1200, 190, 220, 0.55f, 1, 0.2f, 220, 12500, 0.48f, 5, 0.85f}},
             {"Reverse Chord Swell", "Synth", {0, 260, 140, 0.48f, 1, 0.35f, 180, 9500, 0.52f, 3, 0.7f}},
             {"Sub-Octave Glitch", "Creative", {-1200, 110, 120, 0.45f, 1, -0.25f, 80, 6200, 0.42f, 1, 0.65f}},
             {"Forward Pitch Arp", "Guitar", {700, 140, 320, 0.62f, 0, 0.1f, 240, 11000, 0.44f, 2, 0.9f}},
             {"Minor 7th Halo", "Ambient", {0, 310, 260, 0.58f, 1, 0.4f, 250, 10800, 0.45f, 4, 0.82f}},
             {"Ducked Vocal Sparkle", "Vocals", {1200, 165, 190, 0.38f, 1, 0.68f, 420, 12000, 0.34f, 2, 0.78f}},
             {"Reverse Tape Echo", "Guitar", {0, 420, 380, 0.42f, 1, 0.0f, 180, 7200, 0.46f, 0, 0.35f}},
             {"Gated Percussion Spark", "Drums", {1200, 80, 95, 0.32f, 0, -0.65f, 360, 11500, 0.38f, 1, 0.92f}},
             {"Fifth Choir Drone", "Synth", {700, 340, 290, 0.72f, 1, 0.25f, 200, 8800, 0.55f, 5, 0.75f}},
             {"Micro Detune Cloud", "Keys", {18, 220, 110, 0.4f, 0, 0.1f, 180, 13000, 0.36f, 3, 0.68f}}
         }},

        // 10. UltraPlate
        {ToyId::UltraPlate, "UltraPlate", "ultraplate", "TyUp",
         "Five-Tank Electromechanical Plate",
         "Five classic steel & gold-foil plate tanks with Tube/SS/Clean preamps.",
         "X-MOD: Variable mechanical Dispersion Chirp, Transducer Shimmer, Freeze, and tempo-synced Pre-Delay.",
         ToyCategory::Reverb, 0xB89F62, 0x222321, 0x2F302D, "Fx|Reverb", false,
         {
             pChoice("model", "Plate Model", {"Steel Classic", "Gold Foil", "Studio Bright", "Compact Dark", "Modern Wide"}, 0),
             pChoice("preamp", "Preamp", {"Tube", "Solid-State", "Clean"}, 0),
             pFloat("decay", "Decay", 0.5f, 30.0f, 2.8f, "s", 0.35f),
             pFloat("predelay", "Pre-Delay", 0, 250, 24.0f, "ms"),
             pFloat("modrate", "Mod Rate", 0.1f, 5.0f, 0.75f, "Hz", 0.5f),
             pFloat("modamt", "Mod Amount", 0, 1, 0.35f),
             pFloat("autodecay", "Auto-Decay", 0, 1, 0.0f),
             pFloat("lowcut", "Low Cut", 20, 600, 110.0f, "Hz", 0.5f),
             pFloat("tilt", "Tilt EQ", -1, 1, 0.1f),
             pFloat("width", "Width", 0, 1, 0.9f),
             pFloat("mix", "Mix", 0, 1, 0.34f),
             pFloat("chirp", "Dispersion Chirp", 0, 1, 0.35f, "", 1.0f, true),
             pFloat("shimmer", "Transducer Overtone", 0, 1, 0.12f, "", 1.0f, true),
             pBool("freeze", "Freeze", false, true),
             pBool("pdsync", "Pre-Delay Sync", false),
             pChoice("pddiv", "Pre-Delay Div", preDelayDivisions(), 4)
         },
         {
             {"Classic Steel Vocal", "Vocals", {0, 0, 2.6f, 32, 0.75f, 0.35f, 0.3f, 180, 0.18f, 1, 0.32f, 0.35f, 0.05f, 0, 0, 4}},
             {"Gold Foil Shimmer", "Synth", {1, 2, 5.8f, 45, 0.95f, 0.55f, 0, 210, 0.45f, 1, 0.45f, 0.25f, 0.55f, 0, 1, 5}},
             {"Snare Plate Snap", "Drums", {2, 1, 1.4f, 14, 0.6f, 0.2f, 0.4f, 160, 0.25f, 0.9f, 0.36f, 0.6f, 0, 0, 0, 4}},
             {"Infinite Steel Tank", "Ambient", {4, 0, 18.0f, 60, 1.2f, 0.62f, 0, 150, 0.3f, 1, 0.62f, 0.5f, 0.38f, 1, 0, 4}},
             {"Short Drum Chamber", "Drums", {3, 1, 0.85f, 12, 0.45f, 0.22f, 0.25f, 140, -0.1f, 0.85f, 0.26f, 0.45f, 0, 0, 0, 4}},
             {"Warm Ballad Hall", "Vocals", {0, 0, 4.4f, 52, 0.68f, 0.42f, 0.38f, 220, -0.18f, 1, 0.38f, 0.32f, 0.08f, 0, 0, 4}},
             {"Bright Pop Lead", "Vocals", {4, 2, 2.1f, 28, 0.82f, 0.3f, 0.48f, 260, 0.42f, 0.95f, 0.28f, 0.25f, 0.12f, 0, 1, 4}},
             {"Vintage Dark Plate", "Guitar", {3, 0, 3.2f, 22, 0.7f, 0.48f, 0, 180, -0.45f, 0.8f, 0.35f, 0.65f, 0, 0, 0, 4}},
             {"Massive Cinematic Tail", "Ambient", {0, 0, 14.0f, 78, 0.55f, 0.65f, 0.15f, 160, 0.15f, 1, 0.55f, 0.58f, 0.42f, 0, 0, 4}},
             {"Tight Guitar Ambience", "Guitar", {1, 1, 1.1f, 8, 0.5f, 0.18f, 0, 130, 0.08f, 0.72f, 0.22f, 0.2f, 0, 0, 0, 4}}
         }},

        // 11. PocketPlate
        {ToyId::PocketPlate, "PocketPlate", "pocketplate", "TyPp",
         "Compact Studio Plate Reverb",
         "One-slider electromechanical steel & gold-foil plate warmth with lush infinite decay.",
         "X-MOD: Steel / Gold Foil tank toggle and combined Pre-Delay & Duck knob.",
         ToyCategory::Reverb, 0xC6B27A, 0x242422, 0x31312E, "Fx|Reverb", false,
         {
             pFloat("decay", "Decay", 0.5f, 30.0f, 2.4f, "s", 0.35f),
             pFloat("lowcut", "Low Cut", 20, 600, 110.0f, "Hz", 0.5f),
             pBool("mod", "Mod", true),
             pFloat("mix", "Mix", 0, 1, 0.35f),
             pBool("gold", "Gold Foil", false, true),
             pFloat("pdduck", "Pre-Delay / Duck", 0, 1, 0.2f, "", 1.0f, true),
             pBool("pdsync", "Pre-Delay Sync", false, true),
             pChoice("pddiv", "Pre-Delay Div", preDelayDivisions(), 4, true)
         },
         {
             {"Tight Studio Plate", "Drums", {1.2f, 140, 1, 0.28f, 0, 0.15f, 0, 4}},
             {"Lush Lead Vocal", "Vocals", {3.2f, 220, 1, 0.35f, 1, 0.55f, 0, 4}},
             {"Endless Gold Tail", "Ambient", {16.0f, 160, 1, 0.58f, 1, 0.25f, 0, 4}},
             {"Dry Snare Touch", "Drums", {0.75f, 180, 0, 0.22f, 0, 0.05f, 0, 4}},
             {"Ducked Rap Adlib", "Vocals", {2.6f, 280, 1, 0.4f, 1, 0.85f, 1, 4}},
             {"Acoustic Body", "Guitar", {1.8f, 150, 1, 0.26f, 0, 0.32f, 0, 4}},
             {"Synth Wash 8s", "Synth", {8.0f, 200, 1, 0.48f, 1, 0.4f, 0, 4}},
             {"Vintage Mono Slap", "Lo-Fi", {1.5f, 260, 0, 0.32f, 0, 0.0f, 0, 4}},
             {"Bright Gold Air", "Keys", {3.8f, 240, 1, 0.3f, 1, 0.45f, 0, 4}},
             {"Subtle Room Glue", "Mix Bus", {0.9f, 220, 1, 0.14f, 0, 0.6f, 0, 4}}
         }},

        // 12. NebulaBlender
        {ToyId::NebulaBlender, "NebulaBlender", "nebulablender", "TyNb",
         "Non-Linear Swarm Reverb",
         "Imaginary non-linear reverb morphing seamlessly across Gate, Reverse, Decay & Bloom.",
         "X-MOD: Tuned Swarm Resonator (root+5th drone) and rotating Binaural Orbit.",
         ToyCategory::Reverb, 0x3E9B8F, 0x1A2423, 0x233230, "Fx|Reverb", false,
         {
             pFloat("shape", "Shape Morph", 0, 1, 0.33f),
             pFloat("time", "Time", 0.1f, 20.0f, 2.2f, "s", 0.4f),
             pFloat("texture", "Texture", 0, 1, 0.25f),
             pFloat("evo", "Spectral Evo", -1, 1, 0.15f),
             pFloat("mod", "Modulation", 0, 1, 0.35f),
             pBool("freeze", "Freeze", false),
             pFloat("mix", "Mix", 0, 1, 0.45f),
             pChoice("tuned", "Tuned Swarm", {"Off", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 0, true),
             pFloat("orbit", "Binaural Orbit", 0, 1, 0.35f, "", 1.0f, true),
             pFloat("predelay", "Pre-Delay", 0, 250, 0.0f, "ms", 1.0f, true),
             pBool("pdsync", "Pre-Delay Sync", false, true),
             pChoice("pddiv", "Pre-Delay Div", preDelayDivisions(), 7, true)
         },
         {
             {"Reverse Gravity Swell", "Ambient", {0.33f, 2.4f, 0.25f, 0.18f, 0.45f, 0, 0.52f, 0, 0.65f, 0, 0, 7}},
             {"Gated 80s Burst", "Drums", {0.0f, 0.42f, 0.18f, 0.2f, 0.2f, 0, 0.48f, 0, 0.25f, 0, 0, 7}},
             {"Tuned C-Drone Bloom", "Synth", {1.0f, 6.5f, 0.22f, 0.35f, 0.55f, 0, 0.68f, 1, 0.85f, 0, 0, 7}},
             {"Grainy Swarm Dark", "Creative", {0.66f, 4.2f, 0.88f, -0.55f, 0.72f, 0, 0.55f, 0, 0.9f, 0, 0, 7}},
             {"Bright Shimmer Decay", "Vocals", {0.66f, 3.4f, 0.15f, 0.75f, 0.4f, 0, 0.42f, 0, 0.5f, 0, 0, 7}},
             {"Reverse Snare Pull", "Drums", {0.33f, 0.68f, 0.2f, 0.25f, 0.18f, 0, 0.44f, 0, 0.15f, 0, 0, 7}},
             {"A-Minor Pad Halo", "Keys", {1.0f, 5.2f, 0.3f, 0.3f, 0.6f, 0, 0.58f, 10, 0.72f, 0, 0, 7}},
             {"Darkening Cave Wash", "Ambient", {0.72f, 9.0f, 0.35f, -0.82f, 0.5f, 0, 0.6f, 0, 0.68f, 0, 0, 7}},
             {"Scattered Particle Cloud", "Creative", {0.5f, 3.1f, 0.96f, 0.42f, 0.85f, 0, 0.5f, 0, 0.95f, 0, 0, 7}},
             {"Frozen Glass Pad", "Ambient", {0.88f, 8.0f, 0.2f, 0.2f, 0.35f, 1, 0.64f, 8, 0.4f, 0, 0, 7}}
         }},

        // 13. AlterKid
        {ToyId::AlterKid, "AlterKid", "alterkid", "TyAk",
         "Vocal Pitch & Formant Shifter",
         "Pitch & formant vocal transformer with hard-tune Quantize, Robot MIDI & tube Drive.",
         "X-MOD: True-stereo phase coherence, Scale Lock quantizer, and Twin Harmony voice.",
         ToyCategory::PitchWidth, 0xCF6A4E, 0x252020, 0x332B2A, "Fx|Pitch Shift", true,
         {
             pFloat("pitch", "Pitch", -12, 12, 0.0f, "st", 1.0f, false, 0.1f),
             pFloat("formant", "Formant", -12, 12, 0.0f, "st", 1.0f, false, 0.1f),
             pBool("link", "Link", false),
             pChoice("mode", "Mode", {"Transpose", "Quantize", "Robot"}, 0),
             pFloat("drive", "Drive", 0, 10, 1.5f),
             pFloat("mix", "Mix", 0, 1, 1.0f),
             pChoice("scale", "Scale Lock", {"Chromatic", "Major", "Minor"}, 0, true),
             pChoice("harmony", "Twin Harmony", {"Off", "-12 st", "+7 st", "+12 st"}, 0, true),
             pFloat("harmmix", "Twin Mix", 0, 1, 0.0f, "", 1.0f, true)
         },
         {
             {"Deep Formant Double", "Vocals", {0, -4.5f, 0, 0, 2.5f, 0.5f, 0, 0, 0}},
             {"Pop Hard-Tune Major", "Vocals", {0, 0.5f, 0, 1, 1.5f, 1.0f, 1, 0, 0}},
             {"MIDI Robot Choir", "Vocals", {0, 2.0f, 0, 2, 3.8f, 0.9f, 1, 2, 0.62f}},
             {"Chipmunk Hook +12", "Creative", {12, 9.0f, 0, 0, 2.2f, 0.65f, 0, 1, 0.35f}},
             {"Monster Demon -12", "Creative", {-12, -8.5f, 0, 0, 5.5f, 0.85f, 0, 0, 0}},
             {"Subtle Airy Lift", "Vocals", {0, 2.2f, 0, 0, 1.2f, 0.38f, 0, 0, 0}},
             {"Trap Minor Hard-Tune", "Vocals", {0, -1.0f, 0, 1, 2.0f, 1.0f, 2, 0, 0}},
             {"Power Fifth Stack", "Guitar", {0, 0, 0, 0, 3.2f, 0.72f, 0, 2, 0.68f}},
             {"Octave Up Sparkle", "Vocals", {12, 0, 0, 0, 1.8f, 0.32f, 0, 0, 0}},
             {"Warm Tube Doubler", "Vocals", {0, -1.5f, 0, 0, 4.2f, 0.45f, 0, 3, 0.25f}}
         }},

        // 14. WideShift
        {ToyId::WideShift, "WideShift", "wideshift", "TyWs",
         "Micro-Pitch Stereo Doubler",
         "Three classic studio ADT micro-pitch wideners with low-frequency Focus crossover.",
         "X-MOD: Orthogonal all-pass MonoSafe Guard eliminates hollow mono-sum cancellation.",
         ToyCategory::PitchWidth, 0x4C86A8, 0x1D2227, 0x272F36, "Fx|Spatial", false,
         {
             pChoice("style", "Style", {"Style I (Tight)", "Style II (Dual)", "Style III (Lush)"}, 0),
             pFloat("mix", "Mix", 0, 1, 0.65f),
             pFloat("focus", "Focus", 80, 2000, 160.0f, "Hz", 0.5f),
             pFloat("delay", "Delay", 0, 1, 0.45f),
             pFloat("detune", "Detune", 0, 1, 0.55f),
             pFloat("monosafe", "MonoSafe Guard", 0, 1, 0.6f, "", 1.0f, true)
         },
         {
             {"Tight Vocal Spread", "Vocals", {0, 0.48f, 240, 0.35f, 0.45f, 0.85f}},
             {"Wide 80s Guitar", "Guitar", {1, 0.68f, 160, 0.65f, 0.72f, 0.75f}},
             {"Massive Synth Halo", "Synth", {2, 0.82f, 180, 0.85f, 0.9f, 0.65f}},
             {"Acoustic Double", "Guitar", {0, 0.42f, 320, 0.4f, 0.38f, 0.92f}},
             {"Mix Bus Top Width", "Mix Bus", {0, 0.18f, 650, 0.28f, 0.32f, 0.96f}},
             {"Lush Backing Vox", "Vocals", {2, 0.76f, 280, 0.72f, 0.78f, 0.82f}},
             {"Thick Snare Presence", "Drums", {1, 0.34f, 450, 0.25f, 0.48f, 0.9f}},
             {"Analog Bass Chorus", "Bass", {1, 0.46f, 220, 0.5f, 0.6f, 0.95f}},
             {"Wide Electric Piano", "Keys", {2, 0.58f, 180, 0.62f, 0.65f, 0.78f}},
             {"Subtle Mono-Safe Glue", "Mix Bus", {0, 0.24f, 480, 0.32f, 0.4f, 1.0f}}
         }},

        // 15. PocketShift
        {ToyId::PocketShift, "PocketShift", "pocketshift", "TyPs",
         "One-Knob ADT Stereo Widener",
         "Instant one-knob stereo ADT widening across three iconic hardware voices.",
         "X-MOD: Bass Focus low-mono anchor and instant Mono Audition check button.",
         ToyCategory::PitchWidth, 0x5D97B8, 0x1E2328, 0x283138, "Fx|Spatial", false,
         {
             pChoice("style", "Style", {"Style I", "Style II", "Style III"}, 1),
             pFloat("mix", "Mix", 0, 1, 0.55f),
             pFloat("bassfocus", "Bass Focus", 0, 1, 0.5f, "", 1.0f, true),
             pBool("mono", "Mono Audition", false, true)
         },
         {
             {"Vocal Width Touch", "Vocals", {0, 0.4f, 0.65f, 0}},
             {"Chorus Stack", "Synth", {2, 0.75f, 0.45f, 0}},
             {"Acoustic Double", "Guitar", {1, 0.52f, 0.55f, 0}},
             {"Lead Air Halo", "Vocals", {2, 0.46f, 0.78f, 0}},
             {"Rock Rhythm Thick", "Guitar", {1, 0.64f, 0.42f, 0}},
             {"Pad Horizon", "Ambient", {2, 0.88f, 0.35f, 0}},
             {"Bass Top Spread", "Bass", {0, 0.38f, 0.92f, 0}},
             {"Tight Overhead Lift", "Drums", {0, 0.28f, 0.85f, 0}},
             {"Keys Detune Bloom", "Keys", {1, 0.58f, 0.5f, 0}},
             {"Mono Check Reference", "Mix Bus", {0, 0.5f, 0.7f, 1}}
         }},

        // 16. FreakFilter1
        {ToyId::FreakFilter1, "FreakFilter 1", "freakfilter1", "TyF1",
         "Rhythmic Multi-Pole Analog Filter",
         "Self-oscillating 2–8 pole analog filter with LFO, Envelope, Rhythm & Step mod.",
         "X-MOD: Ladder / Dual Sallen-Key / State-Variable circuit selector & Stereo Cutoff Spread.",
         ToyCategory::ModFilter, 0xC67B35, 0x24211D, 0x332E27, "Fx|Filter", false,
         {
             pChoice("type", "Type", {"LP", "BP", "HP", "Peak"}, 0),
             pChoice("poles", "Poles", {"2-Pole", "4-Pole", "6-Pole", "8-Pole"}, 1),
             pFloat("freq", "Frequency", 40, 16000, 900.0f, "Hz", 0.35f),
             pFloat("res", "Resonance", 0, 0.99f, 0.45f),
             pFloat("dirt", "Dirt", 0, 1, 0.25f),
             pChoice("modmode", "Mod Mode", {"LFO", "Rhythm", "Env Up", "Env Down", "Random", "Step"}, 0),
             pFloat("rate", "Rate", 0.05f, 16, 1.6f, "Hz", 0.45f),
             pBool("sync", "Sync", true),
             pChoice("division", "Division", divisions(), 6),
             pFloat("depth", "Depth", -1, 1, 0.65f),
             pChoice("pattern", "Pattern", patterns(), 0),
             pFloat("mix", "Mix", 0, 1, 1.0f),
             pChoice("topology", "Circuit", {"Ladder", "Sallen-Key", "State-Var"}, 0, true),
             pFloat("spread", "Stereo Spread", -1, 1, 0.2f, "", 1.0f, true)
         },
         {
             {"Funk Auto-Wah", "Guitar", {1, 1, 680, 0.72f, 0.35f, 2, 1.5f, 1, 5, 0.85f, 0, 1, 2, 0.15f}},
             {"Rhythmic Ladder Chops", "Synth", {0, 1, 750, 0.62f, 0.45f, 1, 2.0f, 1, 5, 0.78f, 0, 0.95f, 0, 0.55f}},
             {"Screaming Sallen Sweep", "Creative", {0, 2, 920, 0.85f, 0.7f, 0, 0.8f, 1, 9, 0.8f, 0, 1, 1, -0.45f}},
             {"8-Pole Sub Swell", "Bass", {0, 3, 420, 0.52f, 0.38f, 0, 0.65f, 1, 11, 0.68f, 0, 1, 0, 0.0f}},
             {"Tresillo Synth Gate", "Synth", {0, 1, 1100, 0.68f, 0.5f, 5, 3.0f, 1, 4, 0.82f, 1, 0.92f, 0, 0.42f}},
             {"Vocal Telephone Band", "Vocals", {1, 1, 1450, 0.42f, 0.32f, 0, 0.4f, 1, 12, 0.12f, 0, 0.9f, 2, 0.1f}},
             {"Ducking Drum HPF", "Drums", {2, 1, 320, 0.55f, 0.25f, 3, 2.0f, 1, 5, 0.72f, 0, 0.8f, 1, 0.0f}},
             {"Random S&H Arp", "Synth", {0, 2, 980, 0.76f, 0.42f, 4, 4.0f, 1, 2, 0.78f, 7, 0.95f, 2, 0.68f}},
             {"Euclidean 5/16 Acid", "Creative", {0, 2, 620, 0.88f, 0.65f, 1, 3.0f, 1, 2, 0.88f, 6, 1, 1, 0.35f}},
             {"Silky Peak Resonator", "Keys", {3, 0, 1250, 0.6f, 0.2f, 0, 0.9f, 1, 10, 0.5f, 0, 0.65f, 2, 0.5f}}
         }},

        // 17. FreakFilter2
        {ToyId::FreakFilter2, "FreakFilter 2", "freakfilter2", "TyF2",
         "Dual Serial/Parallel Formant Filter",
         "Dual resonant analog filters in Serial or Parallel with independent mod depth.",
         "X-MOD: A-E-I-O-U Vowel Formant Morph and Cross-Filter audio-rate FM.",
         ToyCategory::ModFilter, 0xD2863D, 0x25211C, 0x342E26, "Fx|Filter", false,
         {
             pFloat("freq1", "Freq 1", 40, 16000, 480.0f, "Hz", 0.35f),
             pFloat("res1", "Res 1", 0, 0.99f, 0.55f),
             pChoice("type1", "Type 1", {"LP", "BP", "HP", "Peak"}, 0),
             pFloat("freq2", "Freq 2", 40, 16000, 1850.0f, "Hz", 0.35f),
             pFloat("res2", "Res 2", 0, 0.99f, 0.55f),
             pChoice("type2", "Type 2", {"LP", "BP", "HP", "Peak"}, 1),
             pBool("parallel", "Parallel", true),
             pChoice("modmode", "Mod Mode", {"LFO", "Rhythm", "Env Up", "Env Down", "Random", "Step"}, 0),
             pFloat("rate", "Rate", 0.05f, 16, 1.2f, "Hz", 0.45f),
             pBool("sync", "Sync", true),
             pChoice("division", "Division", divisions(), 6),
             pFloat("depth1", "Depth 1", -1, 1, 0.55f),
             pFloat("depth2", "Depth 2", -1, 1, -0.5f),
             pFloat("dirt", "Dirt", 0, 1, 0.25f),
             pFloat("mix", "Mix", 0, 1, 1.0f),
             pFloat("vowel", "Vowel Morph", 0, 1, 0.0f, "", 1.0f, true),
             pFloat("xfm", "Cross-Filter FM", 0, 1, 0.0f, "", 1.0f, true)
         },
         {
             {"Talking Vowel Synth", "Synth", {520, 0.72f, 1, 1450, 0.7f, 1, 1, 0, 1.2f, 1, 6, 0.75f, -0.7f, 0.45f, 0.95f, 0.9f, 0.15f}},
             {"Dual Band Sweep", "Guitar", {420, 0.65f, 1, 2200, 0.6f, 1, 1, 2, 1.5f, 1, 5, 0.6f, -0.5f, 0.3f, 0.85f, 0, 0}},
             {"FM Acid Screamer", "Creative", {360, 0.82f, 0, 1600, 0.72f, 0, 0, 0, 2.5f, 1, 5, 0.55f, 0.75f, 0.65f, 0.9f, 0, 0.78f}},
             {"Bandpass Focus Split", "Mix Bus", {260, 0.45f, 2, 4200, 0.45f, 0, 0, 0, 0.5f, 1, 12, 0.08f, -0.08f, 0.2f, 0.75f, 0, 0}},
             {"Auto-Wah Robot Vox", "Vocals", {600, 0.68f, 1, 1900, 0.72f, 1, 1, 2, 1.5f, 1, 5, 0.82f, 0.65f, 0.32f, 0.88f, 0.78f, 0}},
             {"Contra-Motion Pads", "Ambient", {380, 0.58f, 0, 2400, 0.55f, 2, 1, 0, 0.42f, 1, 12, 0.68f, -0.68f, 0.15f, 0.82f, 0, 0}},
             {"Step Rhythmic Split", "Drums", {520, 0.75f, 0, 2600, 0.68f, 1, 1, 5, 2.5f, 1, 4, 0.85f, -0.82f, 0.42f, 0.8f, 0, 0}},
             {"Dub Low/Mid Chamber", "Dub", {280, 0.62f, 0, 980, 0.58f, 1, 1, 1, 1.0f, 1, 8, 0.48f, -0.42f, 0.5f, 0.86f, 0.35f, 0}},
             {"Alien Talker S&H", "Creative", {480, 0.8f, 1, 1750, 0.78f, 1, 1, 4, 3.2f, 1, 2, 0.88f, -0.78f, 0.55f, 0.92f, 0.85f, 0.42f}},
             {"Warm Serial Sculpt", "Bass", {180, 0.48f, 2, 1100, 0.64f, 0, 0, 2, 1.0f, 1, 8, -0.25f, 0.72f, 0.38f, 0.9f, 0, 0.18f}}
         }},

        // 18. PhaseQueen
        {ToyId::PhaseQueen, "PhaseQueen", "phasequeen", "TyPq",
         "Multi-Stage Barberpole Phaser",
         "Lush 2–24 stage analog phaser with positive/negative resonance & grit.",
         "X-MOD: Endless Barberpole Shepard sweep and Sub-Bass Bypass crossover.",
         ToyCategory::ModFilter, 0xA8584D, 0x241F1F, 0x332B2B, "Fx|Modulation", false,
         {
             pChoice("stages", "Stages", {"2", "4", "6", "8", "12", "18", "24"}, 2),
             pFloat("center", "Center Freq", 80, 4500, 820.0f, "Hz", 0.45f),
             pFloat("res", "Resonance", -0.95f, 0.95f, 0.62f),
             pChoice("modmode", "Mod Mode", {"LFO", "Rhythm", "Env Up", "Env Down", "Random"}, 0),
             pFloat("rate", "Rate", 0.05f, 12, 0.65f, "Hz", 0.45f),
             pBool("sync", "Sync", true),
             pChoice("division", "Division", divisions(), 8),
             pFloat("depth", "Depth", 0, 1, 0.72f),
             pFloat("grit", "Analog Grit", 0, 1, 0.2f),
             pFloat("stereo", "Stereo Offset", 0, 1, 0.45f),
             pFloat("mix", "Mix", 0, 1, 0.55f),
             pChoice("barberpole", "Barberpole", {"Down", "Off", "Up"}, 1, true),
             pFloat("subbypass", "Sub Bypass", 20, 250, 90.0f, "Hz", 0.5f, true)
         },
         {
             {"Classic 6-Stage Swirl", "Guitar", {2, 820, 0.62f, 0, 0.65f, 1, 8, 0.72f, 0.2f, 0.45f, 0.55f, 1, 90}},
             {"Infinite Up Jet", "Synth", {5, 720, 0.8f, 0, 0.35f, 1, 11, 0.88f, 0.35f, 0.85f, 0.78f, 2, 120}},
             {"Hollow Negative Phase", "Keys", {4, 1250, -0.78f, 0, 0.48f, 1, 9, 0.65f, 0.15f, 0.6f, 0.6f, 1, 110}},
             {"Subtle 2-Stage Sheen", "Vocals", {0, 1400, 0.35f, 0, 0.3f, 1, 12, 0.42f, 0.08f, 0.5f, 0.38f, 1, 160}},
             {"Slow Falling Spiral", "Ambient", {6, 950, 0.76f, 0, 0.22f, 1, 13, 0.92f, 0.25f, 0.95f, 0.72f, 0, 110}},
             {"Funk Clav 4-Stage", "Keys", {1, 680, 0.72f, 2, 1.5f, 1, 5, 0.78f, 0.28f, 0.35f, 0.62f, 1, 130}},
             {"Heavy Drum Overhead", "Drums", {3, 1800, 0.68f, 1, 1.2f, 1, 8, 0.64f, 0.4f, 0.7f, 0.45f, 1, 180}},
             {"Ladder-Style Bass Phase", "Bass", {2, 540, 0.58f, 0, 0.5f, 1, 10, 0.68f, 0.32f, 0.4f, 0.5f, 1, 210}},
             {"Hyper 24-Stage Wash", "Creative", {6, 1100, 0.88f, 0, 0.8f, 1, 7, 0.95f, 0.45f, 1.0f, 0.82f, 2, 95}},
             {"Dual-Phase Tine EP", "Keys", {4, 780, 0.52f, 0, 0.4f, 1, 11, 0.68f, 0.12f, 0.85f, 0.58f, 1, 100}}
         }},

        // 19. PanBox
        {ToyId::PanBox, "PanBox", "panbox", "TyPb",
         "Rhythmic Psychoacoustic Auto-Panner",
         "Rhythmic stereo auto-panner with dynamic envelope speed & width triggers.",
         "X-MOD: Psychoacoustic 3D Haas ITD micro-delay and Bass Center Anchor.",
         ToyCategory::ModFilter, 0x6B8FA3, 0x1E2326, 0x283035, "Fx|Modulation", false,
         {
             pFloat("offset", "Offset", -1, 1, 0.0f),
             pFloat("width", "Width", 0, 1, 0.85f),
             pFloat("rate", "Rate", 0.05f, 16, 1.4f, "Hz", 0.45f),
             pBool("sync", "Sync", true),
             pChoice("division", "Division", divisions(), 6),
             pChoice("mode", "Mode", {"LFO", "Rhythm", "Ping-Pong", "Random"}, 0),
             pFloat("shape", "Shape", 0, 1, 0.25f),
             pFloat("dyntrig", "Dyn Trigger", 0, 1, 0.0f),
             pFloat("dirt", "Analog Dirt", 0, 1, 0.15f),
             pFloat("haas", "3D Haas", 0, 1, 0.35f, "", 1.0f, true),
             pFloat("anchor", "Bass Anchor", 20, 250, 140.0f, "Hz", 0.5f, true)
         },
         {
             {"Silky Tine EP Ping-Pong", "Keys", {0, 0.72f, 1.2f, 1, 7, 2, 0.15f, 0, 0.15f, 0.52f, 160}},
             {"3D Psychoacoustic Drift", "Ambient", {0, 1.0f, 0.35f, 1, 11, 0, 0.08f, 0, 0.1f, 0.92f, 180}},
             {"Hard Chopping Hats", "Drums", {0, 0.95f, 6.0f, 1, 2, 1, 0.92f, 0.4f, 0.25f, 0.3f, 140}},
             {"Random Perk Scatter", "Drums", {0, 0.88f, 3.0f, 1, 4, 3, 0.45f, 0.0f, 0.12f, 0.65f, 160}},
             {"Dynamic Vocal Sway", "Vocals", {0, 0.6f, 1.0f, 1, 8, 0, 0.12f, 0.65f, 0.08f, 0.4f, 200}},
             {"Wide Guitar Bounce", "Guitar", {0, 0.82f, 2.0f, 1, 5, 2, 0.32f, 0, 0.28f, 0.58f, 150}},
             {"Hard Square 1/8 Gate", "Synth", {0, 1.0f, 4.0f, 1, 5, 0, 0.98f, 0, 0.2f, 0.25f, 120}},
             {"Subtle Bass-Safe Tilt", "Mix Bus", {0, 0.32f, 0.5f, 1, 12, 0, 0.05f, 0, 0.05f, 0.2f, 220}},
             {"Right-Biased Orbit", "Creative", {0.35f, 0.78f, 0.85f, 1, 9, 0, 0.18f, 0.3f, 0.16f, 0.8f, 140}},
             {"Speed-Up Shimmer", "Synth", {0, 0.92f, 1.5f, 0, 6, 2, 0.28f, 0.88f, 0.22f, 0.7f, 160}}
         }},

        // 20. TremoloBox
        {ToyId::TremoloBox, "TremoloBox", "tremolobox", "TyTb",
         "Harmonic & Rhythmic Tube Tremolo",
         "Opto, bias-tube, and trance-gate tremolo with swing groove & dynamic rate.",
         "X-MOD: Vintage amp Harmonic split tremolo and Stereo Phase Spread.",
         ToyCategory::ModFilter, 0x9C8444, 0x24221D, 0x332F27, "Fx|Modulation", false,
         {
             pFloat("depth", "Depth", 0, 1, 0.72f),
             pFloat("rate", "Rate", 0.2f, 18, 4.2f, "Hz", 0.45f),
             pBool("sync", "Sync", true),
             pChoice("division", "Division", divisions(), 5),
             pFloat("groove", "Groove", 0, 1, 0.25f),
             pFloat("feel", "Feel", -1, 1, 0.0f),
             pChoice("shape", "Shape", {"Opto", "Bias Tube", "Vibro", "Gate"}, 0),
             pChoice("pattern", "Pattern", patterns(), 0),
             pFloat("dynaccent", "Dyn Accent", 0, 1, 0.0f),
             pFloat("dynrate", "Dyn Rate", 0, 1, 0.0f),
             pFloat("drive", "Tube Drive", 0, 1, 0.2f),
             pFloat("harmonic", "Harmonic Split", 0, 1, 0.35f, "", 1.0f, true),
             pFloat("stphase", "Stereo Phase", 0, 1, 0.25f, "", 1.0f, true)
         },
         {
             {"Harmonic Amp Classic", "Guitar", {0.75f, 4.5f, 1, 5, 0.1f, 0, 0, 0, 0.2f, 0, 0.35f, 0.9f, 0.45f}},
             {"Trance Gate 1/16", "Synth", {0.95f, 8.0f, 1, 2, 0.3f, 0, 3, 3, 0, 0, 0.15f, 0, 0.35f}},
             {"Dynamic Pick Speedup", "Guitar", {0.82f, 3.2f, 0, 5, 0, 0, 1, 0, 0.55f, 0.8f, 0.3f, 0.4f, 0.2f}},
             {"Swung Tine EP Pulse", "Keys", {0.62f, 3.8f, 1, 5, 0.58f, 0.1f, 0, 0, 0, 0, 0.25f, 0.72f, 0.65f}},
             {"Euclidean Chop 5/16", "Creative", {0.9f, 6.0f, 1, 2, 0.15f, 0, 3, 6, 0, 0, 0.28f, 0.2f, 0.5f}},
             {"Slow Underwater Pad", "Ambient", {0.68f, 0.9f, 1, 11, 0, 0, 0, 0, 0, 0, 0.12f, 0.95f, 0.88f}},
             {"Breakbeat Stutter", "Drums", {0.88f, 8.0f, 1, 2, 0.22f, 0, 3, 4, 0, 0, 0.32f, 0, 0.25f}},
             {"Tube Bias Surf", "Guitar", {0.78f, 5.4f, 0, 5, 0, 0, 2, 0, 0, 0, 0.4f, 0.25f, 0.15f}},
             {"Bias Tube Throb", "Bass", {0.58f, 2.8f, 1, 5, 0.32f, 0, 1, 0, 0.3f, 0, 0.45f, 0.55f, 0.0f}},
             {"Hard Stereo Helicopter", "Creative", {1.0f, 7.2f, 1, 2, 0, 0, 3, 1, 0, 0, 0.2f, 0, 1.0f}}
         }},

        // 21. KlangQ
        {ToyId::KlangQ, "Klang-Q", "klangq", "TyKq",
         "Inductor Air Broadcast Equalizer",
         "Vintage inductor broadcast EQ with silky 15 kHz air, proportional-Q mid & iron drive.",
         "X-MOD: Mid/Side & WideAir stereo modes plus Dynamic Silk harshness tamer.",
         ToyCategory::Eq, 0x8A939B, 0x222528, 0x2D3236, "Fx|EQ", false,
         {
             pFloat("low", "Low (60 Hz)", -15, 15, 0.0f, "dB"),
             pFloat("mid", "Mid Gain", -12, 12, 0.0f, "dB"),
             pChoice("midfreq", "Mid Freq", {"700 Hz", "1.0 kHz", "1.5 kHz", "2.3 kHz", "3.5 kHz", "5.6 kHz"}, 2),
             pFloat("high", "High (Air)", -15, 15, 0.0f, "dB"),
             pFloat("drive", "Drive", 0, 10, 1.5f),
             pFloat("output", "Output", -15, 15, 0.0f, "dB"),
             pChoice("chmode", "Channel Mode", {"Stereo", "Mid Only", "Side Only", "Wide Air"}, 0, true),
             pFloat("silk", "Dynamic Silk", 0, 1, 0.35f, "", 1.0f, true)
         },
         {
             {"Vocal Air Sheen", "Vocals", {-1.5f, 2.0f, 3, 6.5f, 2.2f, 0, 0, 0.72f}},
             {"Wide Mix Bus Polish", "Mix Bus", {2.2f, -1.0f, 1, 4.2f, 1.8f, 0, 3, 0.65f}},
             {"Kick Sub Punch", "Drums", {5.5f, -2.5f, 0, 2.0f, 3.0f, 0, 0, 0.25f}},
             {"Lo-Fi Radio Box", "Creative", {-14.0f, 9.0f, 2, -13.0f, 6.2f, 0, 0, 0}},
             {"Acoustic Sparkle", "Guitar", {-2.0f, 1.2f, 4, 5.8f, 1.4f, 0, 0, 0.6f}},
             {"Mid-Focused Snare", "Drums", {1.5f, 4.2f, 2, 3.0f, 3.5f, 0, 0, 0.3f}},
             {"Warm Mastering Tilt", "Mix Bus", {1.8f, 0.0f, 1, 2.4f, 1.2f, 0, 3, 0.85f}},
             {"Bass Finger Cut", "Bass", {4.0f, 3.2f, 1, -2.5f, 4.0f, 0, 0, 0.1f}},
             {"Side Air Expander", "Mix Bus", {0.0f, 1.5f, 5, 6.0f, 1.0f, 0, 2, 0.78f}},
             {"Smooth Dark Keys", "Keys", {2.8f, -1.8f, 3, -3.5f, 2.5f, 0, 0, 0.2f}}
         }},

        // 22. ToyBoxRack
        {ToyId::ToyBoxRack, "ToyBox Rack", "toyboxrack", "TyRk",
         "8-Slot Modular Multi-FX Rack",
         "8-slot modular multi-effect chainer hosting all 22 TOYS processors in series.",
         "X-MOD: Filtered/pitch-shifted safe Recycle loop, Macro morph & Dry-Mid/Wet-Side split.",
         ToyCategory::Rack, 0xD48C38, 0x1E2023, 0x292C30, "Fx", false,
         {
             pFloat("input", "Input", -24, 24, 0.0f, "dB"),
             pFloat("output", "Output", -24, 24, 0.0f, "dB"),
             pFloat("mix", "Global Mix", 0, 1, 1.0f),
             pFloat("bpm", "Manual BPM", 40, 240, 120.0f, "BPM"),
             pBool("hosttempo", "Host Tempo", true),
             pFloat("recycle", "Recycle", 0, 0.96f, 0.0f, "", 1.0f, true),
             pFloat("reclc", "Recycle LowCut", 20, 1500, 140.0f, "Hz", 0.5f, true),
             pFloat("rechc", "Recycle HighCut", 800, 18000, 6500.0f, "Hz", 0.45f, true),
             pFloat("recshift", "Recycle Shift", -12, 12, 0.0f, "st", 1.0f, true),
             pFloat("macro", "Macro Morph", 0, 1, 0.5f, "", 1.0f, true),
             pFloat("parallel", "DryMid / WetSide", 0, 1, 0.0f, "", 1.0f, true)
         },
         {}}
    };
    return kCatalog;
}

} // namespace

const ToyMetadata& getToyMetadata(ToyId id) {
    const auto& cat = buildCatalog();
    const int idx = static_cast<int>(id);
    if (idx >= 0 && idx < static_cast<int>(cat.size())) return cat[static_cast<size_t>(idx)];
    return cat[0];
}

const std::vector<ToyId>& getAllToyIds() {
    static const std::vector<ToyId> ids = [] {
        std::vector<ToyId> v;
        v.reserve(kNumToys);
        for (int i = 0; i < kNumToys; ++i) v.push_back(static_cast<ToyId>(i));
        return v;
    }();
    return ids;
}

const std::vector<ToyId>& getIndividualToyIds() {
    static const std::vector<ToyId> ids = [] {
        std::vector<ToyId> v;
        v.reserve(kNumIndividualToys);
        for (int i = 0; i < kNumIndividualToys; ++i) v.push_back(static_cast<ToyId>(i));
        return v;
    }();
    return ids;
}

std::unique_ptr<ToyProcessor> createToyProcessor(ToyId id) {
    switch (id) {
        case ToyId::Guillotine:    return internal::createGuillotine();
        case ToyId::GlowTube:      return internal::createGlowTube();
        case ToyId::PocketGlow:    return internal::createPocketGlow();
        case ToyId::GremlinDeluxe: return internal::createGremlinDeluxe();
        case ToyId::Gremlin:       return internal::createGremlin();

        case ToyId::EchoKid:       return internal::createEchoKid();
        case ToyId::EchoKidJr:     return internal::createEchoKidJr();
        case ToyId::TimeWarp93:    return internal::createTimeWarp93();
        case ToyId::PocketTap:     return internal::createPocketTap();
        case ToyId::PrismGrain:    return internal::createPrismGrain();

        case ToyId::UltraPlate:    return internal::createUltraPlate();
        case ToyId::PocketPlate:   return internal::createPocketPlate();
        case ToyId::NebulaBlender: return internal::createNebulaBlender();

        case ToyId::AlterKid:      return internal::createAlterKid();
        case ToyId::WideShift:     return internal::createWideShift();
        case ToyId::PocketShift:   return internal::createPocketShift();

        case ToyId::FreakFilter1:  return internal::createFreakFilter1();
        case ToyId::FreakFilter2:  return internal::createFreakFilter2();
        case ToyId::PhaseQueen:    return internal::createPhaseQueen();
        case ToyId::PanBox:        return internal::createPanBox();
        case ToyId::TremoloBox:    return internal::createTremoloBox();

        case ToyId::KlangQ:        return internal::createKlangQ();
        case ToyId::ToyBoxRack:    return internal::createToyBoxRack();
        default:                   return internal::createGuillotine();
    }
}

bool findToyBySlug(const char* slug, ToyId& outId) {
    if (!slug) return false;
    const auto& cat = buildCatalog();
    for (const auto& m : cat) {
        if (std::strcmp(m.slug, slug) == 0) {
            outId = m.id;
            return true;
        }
    }
    return false;
}

const char* toyCategoryName(ToyCategory cat) {
    switch (cat) {
        case ToyCategory::Saturation: return "Saturation & Dynamics";
        case ToyCategory::Delay:      return "Echo & Granular";
        case ToyCategory::Reverb:     return "Plates & Spaces";
        case ToyCategory::PitchWidth: return "Pitch & Width";
        case ToyCategory::ModFilter:  return "Modulation & Filters";
        case ToyCategory::Eq:         return "Broadcast EQ";
        case ToyCategory::Rack:       return "Multi-FX Rack";
        default:                      return "Effects";
    }
}

} // namespace toys
