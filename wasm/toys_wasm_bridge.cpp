#include "toys/ToyBoxRackProcessor.h"
#include "toys/ToyProcessor.h"

#include <cstring>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define TOYS_EXPORT extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define TOYS_EXPORT extern "C"
#endif

namespace {

std::unique_ptr<toys::ToyBoxRackProcessor> gRack;
std::unique_ptr<toys::ToyProcessor> gSingle;
int gSingleToyId = 0;
double gSampleRate = 48000.0;
int gMaxBlock = 512;
uint64_t gSampleCursor = 0;

std::string gCatalogJson;
std::string gRackStateJson;
std::string gRackPresetsJson;

void ensureInit() {
    if (!gRack) {
        gRack = std::make_unique<toys::ToyBoxRackProcessor>();
        gRack->prepare(gSampleRate, gMaxBlock);
    }
    if (!gSingle) {
        gSingle = toys::createToyProcessor(static_cast<toys::ToyId>(gSingleToyId));
        gSingle->prepare(gSampleRate, gMaxBlock);
    }
}

void jsonEscape(std::ostringstream& oss, const char* s) {
    if (!s) return;
    while (*s) {
        const char c = *s++;
        if (c == '"') oss << "\\\"";
        else if (c == '\\') oss << "\\\\";
        else if (c == '\n') oss << "\\n";
        else oss << c;
    }
}

void hexColor(std::ostringstream& oss, uint32_t hex) {
    oss << "\"#" << std::hex << std::setfill('0') << std::setw(6) << (hex & 0xFFFFFFu) << std::dec << "\"";
}

} // namespace

TOYS_EXPORT void toys_init(double sampleRate, int maxBlockSize) {
    gSampleRate = sampleRate > 8000.0 ? sampleRate : 48000.0;
    gMaxBlock = maxBlockSize > 32 ? maxBlockSize : 512;
    gRack = std::make_unique<toys::ToyBoxRackProcessor>();
    gRack->prepare(gSampleRate, gMaxBlock);
    gSingle = toys::createToyProcessor(static_cast<toys::ToyId>(gSingleToyId));
    gSingle->prepare(gSampleRate, gMaxBlock);
}

TOYS_EXPORT void toys_reset() {
    ensureInit();
    gRack->reset();
    gSingle->reset();
}

// Rack global parameters & slots
TOYS_EXPORT void toys_rack_set_global(int idx, float val) {
    ensureInit();
    gRack->setParam(idx, val);
}

TOYS_EXPORT float toys_rack_get_global(int idx) {
    ensureInit();
    return gRack->getParam(idx);
}

TOYS_EXPORT int toys_rack_get_slot_count() {
    ensureInit();
    return gRack->getSlotCount();
}

TOYS_EXPORT int toys_rack_add_slot(int toyId) {
    ensureInit();
    return gRack->addSlot(static_cast<toys::ToyId>(toyId)) ? 1 : 0;
}

TOYS_EXPORT void toys_rack_remove_slot(int slotIdx) {
    ensureInit();
    gRack->removeSlot(slotIdx);
}

TOYS_EXPORT void toys_rack_clear_slots() {
    ensureInit();
    gRack->clearSlots();
}

TOYS_EXPORT int toys_rack_move_slot(int fromIdx, int toIdx) {
    ensureInit();
    return gRack->moveSlot(fromIdx, toIdx) ? 1 : 0;
}

TOYS_EXPORT void toys_rack_set_slot_bypass(int slotIdx, int bypassed) {
    ensureInit();
    gRack->setSlotBypass(slotIdx, bypassed != 0);
}

TOYS_EXPORT void toys_rack_set_slot_solo(int slotIdx, int solo) {
    ensureInit();
    gRack->setSlotSolo(slotIdx, solo != 0);
}

TOYS_EXPORT void toys_rack_set_slot_mix(int slotIdx, float mix01) {
    ensureInit();
    gRack->setSlotMix(slotIdx, mix01);
}

TOYS_EXPORT void toys_rack_set_slot_param(int slotIdx, int paramIdx, float val) {
    ensureInit();
    gRack->setSlotParam(slotIdx, paramIdx, val);
}

TOYS_EXPORT void toys_rack_load_preset(int presetIdx) {
    ensureInit();
    gRack->loadRackPreset(presetIdx);
}

TOYS_EXPORT const char* toys_rack_get_state_json() {
    ensureInit();
    gRackStateJson = gRack->getStateJson();
    return gRackStateJson.c_str();
}

TOYS_EXPORT int toys_rack_set_state_json(const char* json) {
    ensureInit();
    if (!json) return 0;
    return gRack->setStateJson(std::string(json)) ? 1 : 0;
}

// Single pedestal mode
TOYS_EXPORT void toys_single_select(int toyId) {
    if (toyId < 0 || toyId >= toys::kNumIndividualToys) return;
    gSingleToyId = toyId;
    gSingle = toys::createToyProcessor(static_cast<toys::ToyId>(toyId));
    gSingle->prepare(gSampleRate, gMaxBlock);
}

TOYS_EXPORT void toys_single_set_param(int paramIdx, float val) {
    ensureInit();
    gSingle->setParam(paramIdx, val);
}

TOYS_EXPORT void toys_single_load_preset(int presetIdx) {
    ensureInit();
    const auto& meta = toys::getToyMetadata(static_cast<toys::ToyId>(gSingleToyId));
    if (presetIdx < 0 || presetIdx >= static_cast<int>(meta.presets.size())) return;
    const auto& pr = meta.presets[static_cast<size_t>(presetIdx)];
    for (size_t i = 0; i < pr.values.size() && i < meta.params.size(); ++i) {
        gSingle->setParam(static_cast<int>(i), pr.values[i]);
    }
}

// Contiguous float32 block processing across JS/Wasm boundary (never per-sample!)
TOYS_EXPORT void toys_rack_process(float* bufL, float* bufR, int numSamples, double bpm, int midiNote) {
    ensureInit();
    toys::TransportInfo tr;
    tr.bpm = bpm > 30.0 ? bpm : 120.0;
    tr.ppqPosition = (static_cast<double>(gSampleCursor) / gSampleRate) * (tr.bpm / 60.0);
    tr.isPlaying = true;
    tr.midiNote = midiNote;
    float* chans[2] = {bufL, bufR};
    gRack->process(chans, 2, numSamples, tr);
    gSampleCursor += static_cast<uint64_t>(numSamples > 0 ? numSamples : 0);
}

TOYS_EXPORT void toys_single_process(float* bufL, float* bufR, int numSamples, double bpm, int midiNote) {
    ensureInit();
    toys::TransportInfo tr;
    tr.bpm = bpm > 30.0 ? bpm : 120.0;
    tr.ppqPosition = (static_cast<double>(gSampleCursor) / gSampleRate) * (tr.bpm / 60.0);
    tr.isPlaying = true;
    tr.midiNote = midiNote;
    float* chans[2] = {bufL, bufR};
    gSingle->process(chans, 2, numSamples, tr);
    gSampleCursor += static_cast<uint64_t>(numSamples > 0 ? numSamples : 0);
}

// Write meter telemetry into float[52]:
// [0..11]: inPeakL, inPeakR, outPeakL, outPeakR, inRmsL, inRmsR, outRmsL, outRmsR, grDb, corr, mod, aux
// [12..43]: vizCurve[32]
// [44..51]: rack slot levels[8]
TOYS_EXPORT void toys_get_meters(int modeSingle, float* outFloats52) {
    ensureInit();
    if (!outFloats52) return;
    const auto m = modeSingle ? gSingle->getMeters() : gRack->getMeters();
    outFloats52[0] = m.inPeakL;
    outFloats52[1] = m.inPeakR;
    outFloats52[2] = m.outPeakL;
    outFloats52[3] = m.outPeakR;
    outFloats52[4] = m.inRmsL;
    outFloats52[5] = m.inRmsR;
    outFloats52[6] = m.outRmsL;
    outFloats52[7] = m.outRmsR;
    outFloats52[8] = m.gainReductionDb;
    outFloats52[9] = m.correlation;
    outFloats52[10] = m.modValue;
    outFloats52[11] = m.auxValue;
    for (int i = 0; i < toys::kVizCurveSize; ++i) {
        outFloats52[12 + i] = m.vizCurve[static_cast<size_t>(i)];
    }
    for (int s = 0; s < toys::kMaxRackSlots; ++s) {
        outFloats52[44 + s] = gRack->getSlotLevel(s);
    }
}

TOYS_EXPORT const char* toys_get_catalog_json() {
    if (!gCatalogJson.empty()) return gCatalogJson.c_str();
    std::ostringstream oss;
    oss << "[";
    const auto& ids = toys::getAllToyIds();
    for (size_t idx = 0; idx < ids.size(); ++idx) {
        if (idx) oss << ",";
        const auto& m = toys::getToyMetadata(ids[idx]);
        oss << "{\"id\":" << static_cast<int>(m.id)
            << ",\"name\":\""; jsonEscape(oss, m.name); oss << "\""
            << ",\"slug\":\"" << m.slug << "\""
            << ",\"code\":\"" << m.code << "\""
            << ",\"category\":\"" << toys::toyCategoryName(m.category) << "\""
            << ",\"categoryId\":" << static_cast<int>(m.category)
            << ",\"lineage\":\""; jsonEscape(oss, m.lineage); oss << "\""
            << ",\"tagline\":\""; jsonEscape(oss, m.tagline); oss << "\""
            << ",\"upgrade\":\""; jsonEscape(oss, m.upgradeNote); oss << "\""
            << ",\"accent\":"; hexColor(oss, m.accentHex);
        oss << ",\"panel\":"; hexColor(oss, m.panelHex);
        oss << ",\"panelAlt\":"; hexColor(oss, m.panelAltHex);
        oss << ",\"params\":[";
        for (size_t pi = 0; pi < m.params.size(); ++pi) {
            if (pi) oss << ",";
            const auto& p = m.params[pi];
            oss << "{\"id\":\"" << p.id << "\",\"name\":\""; jsonEscape(oss, p.name); oss << "\""
                << ",\"unit\":\"" << (p.unit ? p.unit : "") << "\""
                << ",\"kind\":" << static_cast<int>(p.kind)
                << ",\"min\":" << p.minVal
                << ",\"max\":" << p.maxVal
                << ",\"def\":" << p.defaultVal
                << ",\"step\":" << p.step
                << ",\"skew\":" << p.skew
                << ",\"stepped\":" << (p.isStepped ? "true" : "false")
                << ",\"xmod\":" << (p.isXMod ? "true" : "false")
                << ",\"choices\":[";
            for (size_t ci = 0; ci < p.choices.size(); ++ci) {
                if (ci) oss << ",";
                oss << "\""; jsonEscape(oss, p.choices[ci]); oss << "\"";
            }
            oss << "]}";
        }
        oss << "],\"presets\":[";
        for (size_t pri = 0; pri < m.presets.size(); ++pri) {
            if (pri) oss << ",";
            const auto& pr = m.presets[pri];
            oss << "{\"name\":\""; jsonEscape(oss, pr.name); oss << "\""
                << ",\"category\":\"" << pr.category << "\",\"values\":[";
            for (size_t vi = 0; vi < pr.values.size(); ++vi) {
                if (vi) oss << ",";
                oss << pr.values[vi];
            }
            oss << "]}";
        }
        oss << "]}";
    }
    oss << "]";
    gCatalogJson = oss.str();
    return gCatalogJson.c_str();
}

TOYS_EXPORT const char* toys_get_rack_presets_json() {
    if (!gRackPresetsJson.empty()) return gRackPresetsJson.c_str();
    std::ostringstream oss;
    oss << "[";
    const auto& presets = toys::ToyBoxRackProcessor::getRackPresets();
    for (size_t i = 0; i < presets.size(); ++i) {
        if (i) oss << ",";
        const auto& rp = presets[i];
        oss << "{\"index\":" << i
            << ",\"name\":\""; jsonEscape(oss, rp.name); oss << "\""
            << ",\"category\":\"" << rp.category << "\""
            << ",\"slots\":[";
        for (size_t s = 0; s < rp.slots.size(); ++s) {
            if (s) oss << ",";
            oss << static_cast<int>(rp.slots[s].first);
        }
        oss << "]}";
    }
    oss << "]";
    gRackPresetsJson = oss.str();
    return gRackPresetsJson.c_str();
}
