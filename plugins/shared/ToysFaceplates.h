#pragma once

#include "ToysLookAndFeel.h"
#include "toys/ToyTypes.h"

#include <cstring>
#include <vector>

namespace toys::plugin {

enum class PanelFinish : int {
    WrinkleBlack = 0,
    BrushedDark,
    BrushedSilver,
    HammertoneBlueGrey,
    HammeredOlive,
    BroadcastBlueGrey,
    PuttyBronze
};

enum class MeterArchetype : int {
    WestonBuff = 0,
    VintageAged,
    BbcBlack,
    LedLevel,
    LedGr
};

struct ToyFaceplateSpec {
    PanelFinish finish = PanelFinish::BrushedDark;
    uint32_t topHex = 0x25272B;
    uint32_t botHex = 0x191B1E;
    uint32_t accentHex = 0xD95D39;
    MeterArchetype meter = MeterArchetype::WestonBuff;
    int rackUnits = 2; // 1 = compact strip, 2 = standard, 3 = flagship
    const char* defaultKnobStyle = "collet";
    std::vector<int> heroParams;       // 1-2 oversized hero knobs
    std::vector<int> inlineRackParams; // 3-4 compact knobs visible even when collapsed
};

inline ToyFaceplateSpec getToyFaceplateSpec(ToyId id) {
    switch (id) {
        case ToyId::Guillotine:
            return {PanelFinish::WrinkleBlack, 0x242528, 0x131416, 0xD95D39,
                    MeterArchetype::VintageAged, 2, "bakelite", {1}, {1, 5, 8, 10}};
        case ToyId::GlowTube:
            return {PanelFinish::HammeredOlive, 0x425444, 0x253227, 0xDF7A2E,
                    MeterArchetype::VintageAged, 2, "bakelite", {0}, {0, 2, 3, 6}};
        case ToyId::PocketGlow:
            return {PanelFinish::HammeredOlive, 0x3A4A3C, 0x222D23, 0xE28E36,
                    MeterArchetype::VintageAged, 1, "bakelite", {0}, {0, 4, 1}};
        case ToyId::GremlinDeluxe:
            return {PanelFinish::WrinkleBlack, 0x302928, 0x191515, 0xC83E3B,
                    MeterArchetype::LedGr, 2, "bakelite", {0, 1}, {0, 1, 3, 4}};
        case ToyId::Gremlin:
            return {PanelFinish::WrinkleBlack, 0x2C2626, 0x171414, 0xB8423F,
                    MeterArchetype::LedGr, 1, "bakelite", {0, 1}, {0, 1, 2, 3}};

        case ToyId::EchoKid:
            return {PanelFinish::HammeredOlive, 0x2E3F34, 0x16201A, 0x7FA36E,
                    MeterArchetype::WestonBuff, 3, "bakelite", {1, 4}, {1, 4, 12, 13}};
        case ToyId::EchoKidJr:
            return {PanelFinish::HammeredOlive, 0x2A392E, 0x162019, 0x7FA36E,
                    MeterArchetype::WestonBuff, 2, "bakelite", {1}, {1, 4, 5, 8}};
        case ToyId::TimeWarp93:
            return {PanelFinish::BrushedDark, 0x22292E, 0x15191D, 0x4E8E9E,
                    MeterArchetype::LedLevel, 2, "collet", {0, 1}, {0, 1, 4, 10}};
        case ToyId::PocketTap:
            return {PanelFinish::BrushedDark, 0x232A2F, 0x161B1F, 0x629CAD,
                    MeterArchetype::LedLevel, 1, "collet", {0}, {0, 1, 2, 5}};
        case ToyId::PrismGrain:
            return {PanelFinish::PuttyBronze, 0x332D23, 0x1A1712, 0xC99B3B,
                    MeterArchetype::WestonBuff, 3, "collet", {0, 2}, {0, 1, 2, 8}};

        case ToyId::UltraPlate:
            return {PanelFinish::BrushedSilver, 0x5E6260, 0x3F4341, 0xB89F62,
                    MeterArchetype::WestonBuff, 2, "fluted", {2}, {2, 3, 8, 10}};
        case ToyId::PocketPlate:
            return {PanelFinish::BrushedSilver, 0x545753, 0x393C39, 0xC6B27A,
                    MeterArchetype::WestonBuff, 1, "fluted", {0}, {0, 1, 5, 3}};
        case ToyId::NebulaBlender:
            // Zero purple: seafoam-teal + tungsten amber over ocean-slate phosphor chassis
            return {PanelFinish::BrushedDark, 0x1B2728, 0x101718, 0x3E9B8F,
                    MeterArchetype::LedLevel, 3, "collet", {0, 1}, {0, 1, 2, 6}};

        case ToyId::AlterKid:
            return {PanelFinish::PuttyBronze, 0x362C2B, 0x1E1818, 0xCF6A4E,
                    MeterArchetype::VintageAged, 2, "collet", {0, 1}, {0, 1, 4, 5}};
        case ToyId::WideShift:
            return {PanelFinish::HammertoneBlueGrey, 0x3A4A56, 0x222C34, 0x5D97B8,
                    MeterArchetype::LedLevel, 2, "collet", {1}, {1, 2, 3, 4}};
        case ToyId::PocketShift:
            return {PanelFinish::HammertoneBlueGrey, 0x35444F, 0x1F2830, 0x5D97B8,
                    MeterArchetype::LedLevel, 1, "collet", {1}, {1, 2}};

        case ToyId::FreakFilter1:
            return {PanelFinish::PuttyBronze, 0x332B23, 0x1C1713, 0xC67B35,
                    MeterArchetype::LedLevel, 2, "bakelite", {2}, {2, 3, 4, 11}};
        case ToyId::FreakFilter2:
            return {PanelFinish::PuttyBronze, 0x352C23, 0x1C1712, 0xD2863D,
                    MeterArchetype::LedLevel, 3, "bakelite", {0, 3}, {0, 1, 3, 14}};
        case ToyId::PhaseQueen:
            // Earth terracotta-oxide, zero purple/magenta
            return {PanelFinish::WrinkleBlack, 0x312626, 0x191313, 0xA8584D,
                    MeterArchetype::LedLevel, 2, "bakelite", {1}, {1, 2, 4, 10}};
        case ToyId::PanBox:
            return {PanelFinish::HammertoneBlueGrey, 0x2C363D, 0x192025, 0x6B8FA3,
                    MeterArchetype::LedLevel, 2, "collet", {0, 1}, {0, 1, 2, 9}};
        case ToyId::TremoloBox:
            return {PanelFinish::PuttyBronze, 0x342C21, 0x1B1711, 0xB89B50,
                    MeterArchetype::VintageAged, 2, "bakelite", {0, 1}, {0, 1, 4, 10}};

        case ToyId::KlangQ:
            return {PanelFinish::BroadcastBlueGrey, 0x4E565C, 0x31373D, 0xC49A42,
                    MeterArchetype::BbcBlack, 1, "fluted", {3}, {0, 1, 3, 4}};

        case ToyId::ToyBoxRack:
        default:
            return {PanelFinish::BrushedDark, 0x25272B, 0x16181B, 0xD48C38,
                    MeterArchetype::VintageAged, 2, "collet", {2, 5}, {0, 1, 2, 5}};
    }
}

inline void drawFaceplateBackground(juce::Graphics& g, juce::Rectangle<float> bounds,
                                    const ToyFaceplateSpec& fp, float radius = 8.0f) {
    const auto topCol = juce::Colour(0xFF000000u | fp.topHex);
    const auto botCol = juce::Colour(0xFF000000u | fp.botHex);
    const auto accent = juce::Colour(0xFF000000u | fp.accentHex);

    switch (fp.finish) {
        case PanelFinish::WrinkleBlack:
            ToysLookAndFeel::drawWrinklePanel(g, bounds, topCol, accent, radius);
            break;
        case PanelFinish::HammeredOlive:
            ToysLookAndFeel::drawOlivePanel(g, bounds, topCol, accent, radius);
            break;
        case PanelFinish::BroadcastBlueGrey:
            ToysLookAndFeel::drawBroadcastPanel(g, bounds, topCol, accent, radius);
            break;
        case PanelFinish::HammertoneBlueGrey:
            ToysLookAndFeel::drawHammertonePanel(g, bounds, topCol, accent, radius);
            break;
        case PanelFinish::BrushedSilver:
            ToysLookAndFeel::drawBrushedSilverPanel(g, bounds, topCol, botCol, accent, radius);
            break;
        case PanelFinish::PuttyBronze:
            ToysLookAndFeel::drawPuttyPanel(g, bounds, topCol, accent, radius);
            break;
        case PanelFinish::BrushedDark:
        default:
            ToysLookAndFeel::drawBrushedFaceplate(g, bounds, topCol, botCol, accent, radius, true);
            break;
    }
}

inline const char* getKnobStyleForParam(ToyId id, const ParamSpec& spec, bool isHero) {
    if (spec.kind == ParamKind::Choice) return "chickenhead";
    if (id == ToyId::KlangQ) return "fluted";
    if (id == ToyId::Gremlin || id == ToyId::GremlinDeluxe) return "bakelite";
    if (id == ToyId::Guillotine) {
        if (std::strcmp(spec.id, "drive") == 0 || std::strcmp(spec.id, "output") == 0 ||
            std::strcmp(spec.id, "tone") == 0 || std::strcmp(spec.id, "mix") == 0) {
            return "bakelite";
        }
        return "collet";
    }
    if (isHero) return getToyFaceplateSpec(id).defaultKnobStyle;
    if (spec.isXMod) return "collet";
    return getToyFaceplateSpec(id).defaultKnobStyle;
}

inline uint32_t getKnobCapColourForParam(ToyId id, const ParamSpec& spec) {
    if (id == ToyId::KlangQ) {
        if (std::strcmp(spec.id, "high") == 0) return 0xFFB84238u;   // Brick Red (Air)
        if (std::strcmp(spec.id, "mid") == 0) return 0xFF5F6E7Au;    // Slate (Mid)
        if (std::strcmp(spec.id, "low") == 0) return 0xFF282B30u;    // Charcoal (Low)
        if (std::strcmp(spec.id, "drive") == 0 || std::strcmp(spec.id, "output") == 0) return 0xFFB88E40u; // Brass
    }
    if (id == ToyId::Gremlin || id == ToyId::GremlinDeluxe) {
        if (std::strcmp(spec.id, "crush") == 0 || std::strcmp(spec.id, "crunch") == 0) return 0xFF9C2C2Au; // Oxblood
    }
    if (spec.kind == ParamKind::Choice) {
        if (id == ToyId::EchoKid || id == ToyId::EchoKidJr) return 0xFFD9D1C0u; // Cream chicken-head
        if (id == ToyId::FreakFilter1 || id == ToyId::FreakFilter2) return 0xFFA8322Du; // Signal red
        return 0xFF5E6268u;
    }
    return 0u; // default look-and-feel colour
}

inline const char* getSwitchStyleForParam(const ParamSpec& spec) {
    if (std::strcmp(spec.id, "punish") == 0) return "punish";
    if (std::strcmp(spec.id, "freeze") == 0 || std::strcmp(spec.id, "hold") == 0 ||
        std::strcmp(spec.id, "mono") == 0 || std::strcmp(spec.id, "link") == 0 ||
        std::strcmp(spec.id, "hosttempo") == 0 || std::strcmp(spec.id, "parallel") == 0 ||
        std::strcmp(spec.id, "pdsync") == 0 || std::strcmp(spec.id, "sync") == 0) {
        return "pushbutton";
    }
    return "toggle";
}

inline juce::Colour getSwitchTintForParam(const ParamSpec& spec, juce::Colour fallback) {
    if (std::strcmp(spec.id, "punish") == 0) return juce::Colour(0xFFD93E28);
    if (std::strcmp(spec.id, "freeze") == 0 || std::strcmp(spec.id, "hold") == 0) return juce::Colour(0xFFD98C28);
    if (std::strcmp(spec.id, "hosttempo") == 0 || std::strcmp(spec.id, "pdsync") == 0 ||
        std::strcmp(spec.id, "sync") == 0) return juce::Colour(0xFF3E9B8F);
    if (std::strcmp(spec.id, "mono") == 0) return juce::Colour(0xFFD9A44B);
    return fallback;
}

inline juce::String getShortLabel(const ParamSpec& spec) {
    const char* id = spec.id;
    if (std::strcmp(id, "air") == 0) return "AIR";
    if (std::strcmp(id, "chirp") == 0) return "CHIRP";
    if (std::strcmp(id, "shimmer") == 0) return "OVERTONE";
    if (std::strcmp(id, "duck") == 0) return "DUCK";
    if (std::strcmp(id, "subguard") == 0) return "SUB SC";
    if (std::strcmp(id, "silk") == 0) return "SILK";
    if (std::strcmp(id, "parallel") == 0 && std::strstr(spec.name, "Mid")) return "M/S SPLIT";
    if (std::strcmp(id, "reclc") == 0) return "REC LC";
    if (std::strcmp(id, "rechc") == 0) return "REC HC";
    if (std::strcmp(id, "recshift") == 0) return "REC ST";
    if (std::strcmp(id, "macro") == 0) return "MACRO";
    if (std::strcmp(id, "tguard") == 0) return "T-GUARD";
    if (std::strcmp(id, "morph") == 0) return "MORPH";
    if (std::strcmp(id, "shimdrift") == 0) return "DRIFT";
    if (std::strcmp(id, "predelay") == 0) return "PRE-DLY";
    if (std::strcmp(id, "pdsync") == 0) return "PD SYNC";
    if (std::strcmp(id, "pddiv") == 0) return "PD DIV";
    if (std::strcmp(id, "pdduck") == 0) return "PD/DUCK";
    if (std::strcmp(id, "tuned") == 0) return "SWARM";
    if (std::strcmp(id, "orbit") == 0) return "ORBIT";
    if (std::strcmp(id, "monosafe") == 0) return "MONOSAFE";
    if (std::strcmp(id, "bassfocus") == 0) return "BASS FOC";
    if (std::strcmp(id, "subbypass") == 0) return "SUB BYP";
    if (std::strcmp(id, "stphase") == 0) return "ST PHASE";
    if (std::strcmp(id, "harmonic") == 0) return "HARM SPL";
    if (std::strcmp(id, "low") == 0) return "LOW 60";
    if (std::strcmp(id, "high") == 0) return "HIGH AIR";
    if (std::strcmp(id, "midfreq") == 0) return "MID HZ";
    if (std::strcmp(id, "chmode") == 0) return "CH MODE";
    if (std::strcmp(id, "autotrim") == 0) return "AUTO-TRM";
    if (std::strcmp(id, "autogain") == 0) return "AUTO-GN";
    if (std::strcmp(id, "hosttempo") == 0) return "SYNC";
    if (std::strcmp(id, "bpm") == 0) return "BPM";
    if (std::strcmp(id, "mix") == 0) return "MIX";
    if (std::strcmp(id, "gateduck") == 0) return "GATE/DK";
    if (std::strcmp(id, "dynaccent") == 0) return "DYN ACC";
    if (std::strcmp(id, "dynrate") == 0) return "DYN RT";
    if (std::strcmp(id, "dyntrig") == 0) return "DYN TRG";
    return juce::String(spec.name).toUpperCase();
}

} // namespace toys::plugin
