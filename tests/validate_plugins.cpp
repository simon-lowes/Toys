#include "toys/ToyProcessor.h"
#include "clap/clap.h"

#include <dlfcn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

template <typename Fn>
bool runIsolated(Fn&& fn, const std::string& label) {
    std::cout << std::flush;
    std::cerr << std::flush;
    pid_t pid = fork();
    if (pid < 0) {
        std::cerr << "  [FAIL] fork failed for " << label << "\n";
        return false;
    }
    if (pid == 0) {
        const bool ok = fn();
        std::cout << std::flush;
        std::cerr << std::flush;
        _exit(ok ? 0 : 1);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return true;
    std::cerr << "  [FAIL] " << label << " crashed or failed (status=" << status << ")\n";
    return false;
}

struct PluginTarget {
    toys::ToyId id;
    const char* target;
    const char* productName;
};

const std::vector<PluginTarget>& targets() {
    static const std::vector<PluginTarget> kTargets = {
        {toys::ToyId::Guillotine,    "ToysGuillotine",    "Guillotine"},
        {toys::ToyId::GlowTube,      "ToysGlowTube",      "GlowTube"},
        {toys::ToyId::PocketGlow,    "ToysPocketGlow",    "PocketGlow"},
        {toys::ToyId::GremlinDeluxe, "ToysGremlinDeluxe", "Gremlin Deluxe"},
        {toys::ToyId::Gremlin,       "ToysGremlin",       "Gremlin"},
        {toys::ToyId::EchoKid,       "ToysEchoKid",       "EchoKid"},
        {toys::ToyId::EchoKidJr,     "ToysEchoKidJr",     "EchoKid Jr"},
        {toys::ToyId::TimeWarp93,    "ToysTimeWarp93",    "TimeWarp 93"},
        {toys::ToyId::PocketTap,     "ToysPocketTap",     "PocketTap"},
        {toys::ToyId::PrismGrain,    "ToysPrismGrain",    "PrismGrain"},
        {toys::ToyId::UltraPlate,    "ToysUltraPlate",    "UltraPlate"},
        {toys::ToyId::PocketPlate,   "ToysPocketPlate",   "PocketPlate"},
        {toys::ToyId::NebulaBlender, "ToysNebulaBlender", "NebulaBlender"},
        {toys::ToyId::AlterKid,      "ToysAlterKid",      "AlterKid"},
        {toys::ToyId::WideShift,     "ToysWideShift",     "WideShift"},
        {toys::ToyId::PocketShift,   "ToysPocketShift",   "PocketShift"},
        {toys::ToyId::FreakFilter1,  "ToysFreakFilter1",  "FreakFilter 1"},
        {toys::ToyId::FreakFilter2,  "ToysFreakFilter2",  "FreakFilter 2"},
        {toys::ToyId::PhaseQueen,    "ToysPhaseQueen",    "PhaseQueen"},
        {toys::ToyId::PanBox,        "ToysPanBox",        "PanBox"},
        {toys::ToyId::TremoloBox,    "ToysTremoloBox",    "TremoloBox"},
        {toys::ToyId::KlangQ,        "ToysKlangQ",        "Klang-Q"},
        {toys::ToyId::ToyBoxRack,    "ToysToyBoxRack",    "ToyBox Rack"}
    };
    return kTargets;
}

// Minimal stub CLAP host callbacks
static const void* hostGetExtension(const clap_host_t*, const char*) { return nullptr; }
static void hostRequestRestart(const clap_host_t*) {}
static void hostRequestProcess(const clap_host_t*) {}
static void hostRequestCallback(const clap_host_t*) {}

clap_host_t makeHost() {
    clap_host_t h{};
    h.clap_version = CLAP_VERSION_INIT;
    h.host_data = nullptr;
    h.name = "ToysValidator";
    h.vendor = "Toys";
    h.url = "https://github.com/simon-lowes/Toys";
    h.version = "1.0.0";
    h.get_extension = hostGetExtension;
    h.request_restart = hostRequestRestart;
    h.request_process = hostRequestProcess;
    h.request_callback = hostRequestCallback;
    return h;
}

bool validateClap(const fs::path& clapPath, const std::string& expectedId) {
    void* handle = dlopen(clapPath.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        std::cerr << "  [CLAP FAIL] dlopen " << clapPath << ": " << dlerror() << "\n";
        return false;
    }

    auto* entry = reinterpret_cast<const clap_plugin_entry_t*>(dlsym(handle, "clap_entry"));
    if (!entry || !entry->init(clapPath.c_str())) {
        std::cerr << "  [CLAP FAIL] missing/failed clap_entry in " << clapPath << "\n";
        dlclose(handle);
        return false;
    }

    auto* factory = reinterpret_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    if (!factory || factory->get_plugin_count(factory) < 1) {
        std::cerr << "  [CLAP FAIL] no plugin factory in " << clapPath << "\n";
        entry->deinit();
        dlclose(handle);
        return false;
    }

    const clap_plugin_descriptor_t* desc = factory->get_plugin_descriptor(factory, 0);
    if (!desc || std::string(desc->id) != expectedId) {
        std::cerr << "  [CLAP FAIL] descriptor id mismatch: got " << (desc ? desc->id : "null") << " expected " << expectedId << "\n";
        entry->deinit();
        dlclose(handle);
        return false;
    }

    clap_host_t host = makeHost();
    const clap_plugin_t* plugin = factory->create_plugin(factory, &host, desc->id);
    if (!plugin || !plugin->init(plugin)) {
        std::cerr << "  [CLAP FAIL] create/init failed for " << desc->id << "\n";
        entry->deinit();
        dlclose(handle);
        return false;
    }

    // Query parameter extension
    uint32_t paramCount = 0;
    if (auto* params = reinterpret_cast<const clap_plugin_params_t*>(plugin->get_extension(plugin, CLAP_EXT_PARAMS))) {
        paramCount = params->count(plugin);
    }

    // Activate and run stereo audio block
    bool ok = plugin->activate(plugin, 48000.0, 64, 512);
    if (ok) {
        plugin->start_processing(plugin);
        constexpr uint32_t kN = 256;
        std::vector<float> inL(kN), inR(kN), scL(kN, 0.0f), scR(kN, 0.0f), outL(kN, 0.0f), outR(kN, 0.0f);
        for (uint32_t i = 0; i < kN; ++i) {
            inL[i] = inR[i] = 0.25f * std::sin(2.0f * 3.14159265f * 440.0f * i / 48000.0f);
        }
        float* inPtrs[2] = {inL.data(), inR.data()};
        float* scPtrs[2] = {scL.data(), scR.data()};
        float* outPtrs[2] = {outL.data(), outR.data()};
        clap_audio_buffer_t inBufs[2]{};
        inBufs[0].data32 = inPtrs;
        inBufs[0].channel_count = 2;
        inBufs[1].data32 = scPtrs;
        inBufs[1].channel_count = 2;
        clap_audio_buffer_t outBuf{};
        outBuf.data32 = outPtrs;
        outBuf.channel_count = 2;

        uint32_t numInPorts = 1;
        if (auto* ports = reinterpret_cast<const clap_plugin_audio_ports_t*>(plugin->get_extension(plugin, CLAP_EXT_AUDIO_PORTS))) {
            numInPorts = std::min<uint32_t>(2, std::max<uint32_t>(1, ports->count(plugin, true)));
        }

        clap_input_events_t inEv{};
        inEv.size = [](const clap_input_events_t*) -> uint32_t { return 0; };
        inEv.get = [](const clap_input_events_t*, uint32_t) -> const clap_event_header_t* { return nullptr; };
        clap_output_events_t outEv{};
        outEv.try_push = [](const clap_output_events_t*, const clap_event_header_t*) -> bool { return true; };

        clap_process_t proc{};
        proc.frames_count = kN;
        proc.audio_inputs = inBufs;
        proc.audio_inputs_count = numInPorts;
        proc.audio_outputs = &outBuf;
        proc.audio_outputs_count = 1;
        proc.in_events = &inEv;
        proc.out_events = &outEv;

        const auto st = plugin->process(plugin, &proc);
        if (st == CLAP_PROCESS_ERROR) ok = false;
        for (uint32_t i = 0; i < kN; ++i) {
            if (!std::isfinite(outL[i]) || !std::isfinite(outR[i])) ok = false;
        }
        plugin->stop_processing(plugin);
        plugin->deactivate(plugin);
    }

    plugin->destroy(plugin);
    entry->deinit();
    dlclose(handle);

    if (ok) {
        std::cout << "  [CLAP OK] " << desc->name << " (" << desc->id << ", " << paramCount << " params)\n";
    }
    return ok;
}

bool validateVst3(const fs::path& vst3Bundle) {
    if (!fs::exists(vst3Bundle)) {
        std::cerr << "  [VST3 FAIL] missing bundle " << vst3Bundle << "\n";
        return false;
    }
    // Check architecture .so and moduleinfo.json inside Contents/
    const fs::path soPath = vst3Bundle / "Contents" / "x86_64-linux";
    fs::path foundSo;
    if (fs::exists(soPath)) {
        for (const auto& entry : fs::directory_iterator(soPath)) {
            if (entry.path().extension() == ".so") { foundSo = entry.path(); break; }
        }
    }
    if (foundSo.empty()) {
        std::cerr << "  [VST3 FAIL] missing .so inside " << soPath << "\n";
        return false;
    }

    void* handle = dlopen(foundSo.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        std::cerr << "  [VST3 FAIL] dlopen " << foundSo << ": " << dlerror() << "\n";
        return false;
    }
    using InitFn = bool (*)();
    using ExitFn = bool (*)();
    using FactoryFn = void* (*)();
    auto* modEntry = reinterpret_cast<InitFn>(dlsym(handle, "ModuleEntry"));
    auto* getFactory = reinterpret_cast<FactoryFn>(dlsym(handle, "GetPluginFactory"));
    auto* modExit = reinterpret_cast<ExitFn>(dlsym(handle, "ModuleExit"));
    if (!getFactory || (modEntry && !modEntry())) {
        std::cerr << "  [VST3 FAIL] missing GetPluginFactory or ModuleEntry failed in " << foundSo << "\n";
        dlclose(handle);
        return false;
    }
    void* f = getFactory();
    const bool ok = (f != nullptr);
    if (modExit) modExit();
    dlclose(handle);
    if (!ok) {
        std::cerr << "  [VST3 FAIL] GetPluginFactory returned null for " << foundSo << "\n";
        return false;
    }
    const bool hasManifest = fs::exists(vst3Bundle / "Contents" / "Resources" / "moduleinfo.json") ||
                             fs::exists(vst3Bundle / "Contents" / "moduleinfo.json");
    std::cout << "  [VST3 OK] " << vst3Bundle.filename().string()
              << (hasManifest ? " (moduleinfo.json present)" : " (no manifest)") << "\n";
    return true;
}

} // namespace

int main(int argc, char** argv) {
    fs::path buildDir = (argc > 1) ? fs::path(argv[1]) : fs::path(TOYS_BUILD_DIR);
    int clapOk = 0, vst3Ok = 0, failures = 0;

    std::cout << "==> Validating all 46 native TOYS plugin binaries in " << buildDir << "...\n";
    for (const auto& t : targets()) {
        const auto& meta = toys::getToyMetadata(t.id);
        const fs::path base = buildDir / (std::string(t.target) + "_artefacts") / "Release";
        const fs::path clapPath = base / "CLAP" / (std::string(t.productName) + ".clap");
        const fs::path vst3Path = base / "VST3" / (std::string(t.productName) + ".vst3");

        if (runIsolated([&] { return validateClap(clapPath, std::string("com.toysaudio.") + meta.slug); }, clapPath.filename().string())) ++clapOk;
        else ++failures;

        if (runIsolated([&] { return validateVst3(vst3Path); }, vst3Path.filename().string())) ++vst3Ok;
        else ++failures;
    }

    std::cout << "\n==> Validation Summary: " << clapOk << "/23 CLAP OK, " << vst3Ok << "/23 VST3 OK (" << (clapOk + vst3Ok) << "/46 total)\n";
    return failures == 0 ? 0 : 1;
}
