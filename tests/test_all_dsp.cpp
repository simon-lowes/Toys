#include "toys/ToyBoxRackProcessor.h"
#include "toys/ToyProcessor.h"
#include "toys/DspPrimitives.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <memory>
#include <new>
#include <string>
#include <thread>
#include <vector>

namespace {
thread_local bool gForbidAudioThreadAlloc = false;
std::atomic<size_t> gAudioThreadAllocViolations{0};
thread_local bool gCountHeapBytes = false;
std::atomic<size_t> gCountedHeapBytes{0};
} // namespace

void* operator new(std::size_t sz) {
    if (gForbidAudioThreadAlloc) gAudioThreadAllocViolations.fetch_add(1, std::memory_order_relaxed);
    if (gCountHeapBytes) gCountedHeapBytes.fetch_add(sz, std::memory_order_relaxed);
    void* p = std::malloc(sz ? sz : 1);
    if (!p) throw std::bad_alloc();
    return p;
}

void operator delete(void* p) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept {
    std::free(p);
}

using namespace toys;
using namespace toys::dsp;

namespace {

int gFailures = 0;

void check(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++gFailures;
    }
}

float rms(const std::vector<float>& buf, int start = 0, int end = -1) {
    if (end < 0 || end > static_cast<int>(buf.size())) end = static_cast<int>(buf.size());
    if (end <= start) return 0.0f;
    double sum = 0.0;
    for (int i = start; i < end; ++i) sum += static_cast<double>(buf[static_cast<size_t>(i)]) * buf[static_cast<size_t>(i)];
    return static_cast<float>(std::sqrt(sum / static_cast<double>(end - start)));
}

float computeThd(const std::vector<float>& buf, double sr, double f0, int start, int len) {
    // Simple DFT power at fundamental vs harmonics 2..6
    auto powerAt = [&](double freq) {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < len; ++i) {
            const double w = 0.5 * (1.0 - std::cos(kTwoPi * i / len));
            const double s = buf[static_cast<size_t>(start + i)] * w;
            const double ph = kTwoPi * freq * i / sr;
            re += s * std::cos(ph);
            im -= s * std::sin(ph);
        }
        return std::sqrt(re * re + im * im);
    };
    const double p1 = std::max(1.0e-9, powerAt(f0));
    double phSum = 0.0;
    for (int h = 2; h <= 6; ++h) {
        const double hp = powerAt(f0 * h);
        phSum += hp * hp;
    }
    return static_cast<float>(std::sqrt(phSum) / p1);
}

void fillSine(std::vector<float>& l, std::vector<float>& r, double sr, double freq, float amp = 0.4f) {
    for (size_t i = 0; i < l.size(); ++i) {
        const float s = amp * static_cast<float>(std::sin(kTwoPi * freq * static_cast<double>(i) / sr));
        l[i] = r[i] = s;
    }
}

void runBlockStress(ToyId id, double sr, int blockSize) {
    auto proc = createToyProcessor(id);
    const auto& meta = getToyMetadata(id);
    proc->prepare(sr, blockSize);
    check(proc->getNumParams() == static_cast<int>(meta.params.size()),
          std::string(meta.name) + ": param count mismatch (" + std::to_string(proc->getNumParams()) +
          " vs " + std::to_string(meta.params.size()) + ")");

    TransportInfo tr;
    tr.bpm = 124.0;
    tr.isPlaying = true;
    tr.midiNote = 64;

    std::vector<float> l(static_cast<size_t>(blockSize)), r(static_cast<size_t>(blockSize));
    float maxPeak = 0.0f;
    bool bad = false;

    auto pump = [&](int numBlocks, float freq) {
        for (int b = 0; b < numBlocks; ++b) {
            for (int i = 0; i < blockSize; ++i) {
                const float t = static_cast<float>((b * blockSize + i) / sr);
                const float s = 0.45f * std::sin(kTwoPi * freq * t);
                l[static_cast<size_t>(i)] = s;
                r[static_cast<size_t>(i)] = s * 0.9f;
            }
            float* ptrs[2] = {l.data(), r.data()};
            proc->process(ptrs, 2, blockSize, tr);
            for (int i = 0; i < blockSize; ++i) {
                if (!std::isfinite(l[static_cast<size_t>(i)]) || !std::isfinite(r[static_cast<size_t>(i)])) bad = true;
                maxPeak = std::max(maxPeak, std::max(std::fabs(l[static_cast<size_t>(i)]), std::fabs(r[static_cast<size_t>(i)])));
            }
        }
    };

    // 1. Default params
    pump(6, 220.0f);
    // 2. Min params
    for (int p = 0; p < proc->getNumParams(); ++p) proc->setParam(p, meta.params[static_cast<size_t>(p)].minVal);
    pump(4, 180.0f);
    // 3. Max params (extreme stress: Chop + 100% resonance + max feedback!)
    for (int p = 0; p < proc->getNumParams(); ++p) proc->setParam(p, meta.params[static_cast<size_t>(p)].maxVal);
    pump(6, 330.0f);
    // 4. All factory presets
    for (const auto& preset : meta.presets) {
        for (size_t p = 0; p < preset.values.size() && p < meta.params.size(); ++p) {
            proc->setParam(static_cast<int>(p), preset.values[p]);
        }
        pump(3, 440.0f);
    }

    check(!bad, std::string(meta.name) + " produced NaN/Inf at sr=" + std::to_string(sr) + " bs=" + std::to_string(blockSize));
    check(maxPeak < 16.0f, std::string(meta.name) + " exceeded +24 dBFS safety bound: " + std::to_string(maxPeak));
}

float measureThdForToy(ToyId id, int driveParamIdx, float driveVal) {
    const double sr = 48000.0;
    const int n = 8192;
    auto proc = createToyProcessor(id);
    proc->prepare(sr, 512);
    proc->setParam(driveParamIdx, driveVal);
    std::vector<float> l(n), r(n);
    fillSine(l, r, sr, 250.0, 0.35f);
    for (int off = 0; off < n; off += 512) {
        float* ptrs[2] = {l.data() + off, r.data() + off};
        TransportInfo tr;
        proc->process(ptrs, 2, 512, tr);
    }
    return computeThd(l, sr, 250.0, 2048, 4096);
}

void testAcousticCharacteristics() {
    const double sr = 48000.0;
    TransportInfo tr;
    tr.bpm = 120.0;

    // 1. Saturation harmonic distortion monotonicity
    {
        const float tLow = measureThdForToy(ToyId::Guillotine, 1, 0.5f);
        const float tHigh = measureThdForToy(ToyId::Guillotine, 1, 9.0f);
        check(tHigh > tLow * 1.5f, "Guillotine THD must increase with Drive (" + std::to_string(tLow) + " -> " + std::to_string(tHigh) + ")");

        const float gLow = measureThdForToy(ToyId::GlowTube, 0, 0.5f);
        const float gHigh = measureThdForToy(ToyId::GlowTube, 0, 9.0f);
        check(gHigh > gLow * 1.5f, "GlowTube THD must increase with Input (" + std::to_string(gLow) + " -> " + std::to_string(gHigh) + ")");

        const float pLow = measureThdForToy(ToyId::PocketGlow, 0, 0.5f);
        const float pHigh = measureThdForToy(ToyId::PocketGlow, 0, 9.0f);
        check(pHigh > pLow * 1.5f, "PocketGlow THD must increase with Heat");

        const float grLow = measureThdForToy(ToyId::GremlinDeluxe, 1, 0.0f);
        const float grHigh = measureThdForToy(ToyId::GremlinDeluxe, 1, 9.5f);
        check(grHigh > grLow * 1.2f, "GremlinDeluxe THD must increase with Crunch");

        const float gmLow = measureThdForToy(ToyId::Gremlin, 1, 0.0f);
        const float gmHigh = measureThdForToy(ToyId::Gremlin, 1, 9.5f);
        check(gmHigh > gmLow * 1.2f, "Gremlin THD must increase with Crunch");
    }

    // 2. Delays: delayed echo tail + Auto-Duck
    {
        const int n = static_cast<int>(sr * 1.5);
        auto echo = createToyProcessor(ToyId::EchoKid);
        echo->prepare(sr, 512);
        echo->setParam(2, 0.0f);   // free ms mode
        echo->setParam(1, 200.0f); // 200 ms delay
        echo->setParam(4, 0.55f);
        echo->setParam(13, 1.0f);  // 100% wet
        echo->setParam(14, 0.0f);  // no duck
        std::vector<float> l(n, 0.0f), r(n, 0.0f);
        for (int i = 0; i < 2000; ++i) l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = 0.6f * std::sin(kTwoPi * 440.0f * i / sr);
        for (int off = 0; off < n; off += 512) {
            int bs = std::min(512, n - off);
            float* ptrs[2] = {l.data() + off, r.data() + off};
            echo->process(ptrs, 2, bs, tr);
        }
        const float echoEnergy = rms(l, static_cast<int>(sr * 0.18), static_cast<int>(sr * 0.35));
        check(echoEnergy > 0.05f, "EchoKid must produce delayed echo after dry burst (rms=" + std::to_string(echoEnergy) + ")");

        // Auto-duck attenuates wet output during sustained loud input
        auto duckTest = [&](float duckAmt) {
            auto e = createToyProcessor(ToyId::EchoKid);
            e->prepare(sr, 512);
            e->setParam(2, 0.0f); e->setParam(1, 100.0f); e->setParam(13, 1.0f); e->setParam(14, duckAmt);
            std::vector<float> dl(static_cast<int>(sr * 0.6)), dr(static_cast<int>(sr * 0.6));
            fillSine(dl, dr, sr, 440.0, 0.5f);
            for (int off = 0; off < static_cast<int>(dl.size()); off += 512) {
                int bs = std::min(512, static_cast<int>(dl.size()) - off);
                float* ptrs[2] = {dl.data() + off, dr.data() + off};
                e->process(ptrs, 2, bs, tr);
            }
            return rms(dl, static_cast<int>(sr * 0.25), static_cast<int>(sr * 0.55));
        };
        check(duckTest(0.95f) < duckTest(0.0f) * 0.7f, "EchoKid Auto-Duck must attenuate echoes during loud input");
    }

    // 3. Reverbs: diffuse tail & NebulaBlender Reverse/Bloom envelope shape vs Decay
    {
        auto measureReverbEnv = [&](float shapeMorph, int winStartMs, int winEndMs) {
            auto nb = createToyProcessor(ToyId::NebulaBlender);
            nb->prepare(sr, 512);
            nb->setParam(0, shapeMorph);
            nb->setParam(1, 1.2f);
            nb->setParam(6, 1.0f); // 100% wet
            const int n = static_cast<int>(sr * 1.4);
            std::vector<float> l(n, 0.0f), r(n, 0.0f);
            for (int i = 0; i < 600; ++i) l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = 0.7f * std::sin(kTwoPi * 350.0f * i / sr);
            for (int off = 0; off < n; off += 512) {
                int bs = std::min(512, n - off);
                float* ptrs[2] = {l.data() + off, r.data() + off};
                nb->process(ptrs, 2, bs, tr);
            }
            return rms(l, static_cast<int>(sr * winStartMs * 0.001), static_cast<int>(sr * winEndMs * 0.001));
        };
        const float revEarly = measureReverbEnv(0.33f, 30, 220);
        const float revLate  = measureReverbEnv(0.33f, 650, 1150);
        check(revLate > revEarly, "NebulaBlender Reverse shape must rise later than early window (" + std::to_string(revEarly) + " vs " + std::to_string(revLate) + ")");

        auto up = createToyProcessor(ToyId::UltraPlate);
        up->prepare(sr, 512);
        up->setParam(2, 4.0f);
        up->setParam(10, 1.0f);
        std::vector<float> l(static_cast<int>(sr * 1.2), 0.0f), r(static_cast<int>(sr * 1.2), 0.0f);
        for (int i = 0; i < 512; ++i) l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = 0.7f;
        for (int off = 0; off < static_cast<int>(l.size()); off += 512) {
            int bs = std::min(512, static_cast<int>(l.size()) - off);
            float* ptrs[2] = {l.data() + off, r.data() + off};
            up->process(ptrs, 2, bs, tr);
        }
        check(rms(l, static_cast<int>(sr * 0.4), static_cast<int>(sr * 0.9)) > 0.005f, "UltraPlate must sustain diffuse reverb tail");

        // Tempo-synced Pre-Delay helpers & acoustic timing (1/8 = 250 ms @ 120 BPM, 500 ms @ 60 BPM)
        check(std::string(preDelayDivisionLabel(4)) == "1/32", "preDelayDivisionLabel(4) must be 1/32");
        check(std::string(preDelayDivisionLabel(10)) == "1/8", "preDelayDivisionLabel(10) must be 1/8");
        check(std::fabs(preDelayDivisionToMs(4, 120.0) - 62.5f) < 0.01f, "1/32 @ 120 BPM must be 62.5 ms");
        check(std::fabs(preDelayDivisionToMs(10, 120.0) - 250.0f) < 0.01f, "1/8 @ 120 BPM must be 250 ms");
        check(std::fabs(preDelayDivisionToMs(10, 60.0) - 500.0f) < 0.01f, "1/8 @ 60 BPM must be 500 ms");
        check(std::fabs(preDelayDivisionToMs(14, 30.0) - 2000.0f) < 0.01f, "1/2 @ 30 BPM must clamp to 2000 ms");

        auto testSyncedPreDelay = [&](ToyId id, int mixIdx, int syncIdx, int divIdx, const char* label) {
            auto runAtBpm = [&](double bpm, int winStartMs, int winEndMs) {
                auto p = createToyProcessor(id);
                p->prepare(sr, 512);
                if (id == ToyId::NebulaBlender) {
                    p->setParam(0, 0.66f); // Decay shape for crisp onset after pre-delay
                    p->setParam(1, 0.5f);  // Short swarm span so energy arrives within test window
                }
                p->setParam(mixIdx, 1.0f);
                p->setParam(syncIdx, 1.0f);
                p->setParam(divIdx, 10.0f); // 1/8
                p->reset();
                TransportInfo bTr;
                bTr.bpm = bpm;
                bTr.isPlaying = true;
                const int n = static_cast<int>(sr * 0.9);
                std::vector<float> pl(static_cast<size_t>(n), 0.0f), pr(static_cast<size_t>(n), 0.0f);
                for (int i = 0; i < 512; ++i) {
                    pl[static_cast<size_t>(i)] = pr[static_cast<size_t>(i)] =
                        0.7f * static_cast<float>(std::sin(kTwoPi * 350.0 * static_cast<double>(i) / sr));
                }
                for (int off = 0; off < n; off += 512) {
                    const int bs = std::min(512, n - off);
                    float* ptrs[2] = {pl.data() + off, pr.data() + off};
                    p->process(ptrs, 2, bs, bTr);
                }
                return rms(pl, static_cast<int>(sr * winStartMs * 0.001), static_cast<int>(sr * winEndMs * 0.001));
            };

            const float e120Pre = runAtBpm(120.0, 0, 220);
            const float e120Wet = runAtBpm(120.0, 260, 420);
            check(e120Pre < 1.0e-4f, std::string(label) + " 1/8 @ 120 BPM must stay silent before 220 ms (rms=" + std::to_string(e120Pre) + ")");
            check(e120Wet > 0.005f, std::string(label) + " 1/8 @ 120 BPM must arrive in [260, 420] ms (rms=" + std::to_string(e120Wet) + ")");

            const float e60Pre = runAtBpm(60.0, 0, 450);
            const float e60Wet = runAtBpm(60.0, 510, 700);
            check(e60Pre < 1.0e-4f, std::string(label) + " 1/8 @ 60 BPM must stay silent before 450 ms (rms=" + std::to_string(e60Pre) + ")");
            check(e60Wet > 0.005f, std::string(label) + " 1/8 @ 60 BPM must arrive after 500 ms (rms=" + std::to_string(e60Wet) + ")");
        };

        testSyncedPreDelay(ToyId::UltraPlate, 10, 14, 15, "UltraPlate");
        testSyncedPreDelay(ToyId::PocketPlate, 3, 6, 7, "PocketPlate");
        testSyncedPreDelay(ToyId::NebulaBlender, 6, 10, 11, "NebulaBlender");

        // NebulaBlender zero pre-delay default must remain immediate when sync is off
        {
            auto nbZero = createToyProcessor(ToyId::NebulaBlender);
            nbZero->prepare(sr, 512);
            nbZero->setParam(0, 0.66f);
            nbZero->setParam(1, 0.5f);
            nbZero->setParam(6, 1.0f);
            nbZero->setParam(9, 0.0f);
            nbZero->setParam(10, 0.0f);
            nbZero->reset();
            const int n = static_cast<int>(sr * 0.3);
            std::vector<float> nl(static_cast<size_t>(n), 0.0f), nr(static_cast<size_t>(n), 0.0f);
            for (int i = 0; i < 512; ++i) {
                nl[static_cast<size_t>(i)] = nr[static_cast<size_t>(i)] =
                    0.7f * static_cast<float>(std::sin(kTwoPi * 350.0 * static_cast<double>(i) / sr));
            }
            for (int off = 0; off < n; off += 512) {
                const int bs = std::min(512, n - off);
                float* ptrs[2] = {nl.data() + off, nr.data() + off};
                nbZero->process(ptrs, 2, bs, tr);
            }
            const float earlyRms = rms(nl, static_cast<int>(sr * 0.015), static_cast<int>(sr * 0.17));
            check(earlyRms > 0.005f, "NebulaBlender default 0 ms pre-delay must respond immediately (rms=" + std::to_string(earlyRms) + ")");
        }
    }

    // 4. Pitch & Width: AlterKid +12 st shift (220 Hz -> ~440 Hz) and WideShift decorrelation + MonoSafe
    {
        auto ak = createToyProcessor(ToyId::AlterKid);
        ak->prepare(sr, 512);
        ak->setParam(0, 12.0f); // +12 st
        ak->setParam(4, 0.0f);
        ak->setParam(5, 1.0f);
        const int n = 24000;
        std::vector<float> l(n), r(n);
        fillSine(l, r, sr, 220.0, 0.4f);
        for (int off = 0; off < n; off += 512) {
            int bs = std::min(512, n - off);
            float* ptrs[2] = {l.data() + off, r.data() + off};
            ak->process(ptrs, 2, bs, tr);
        }
        int zc = 0;
        for (int i = 8000; i < 20000; ++i) {
            if (l[static_cast<size_t>(i - 1)] <= 0.0f && l[static_cast<size_t>(i)] > 0.0f) ++zc;
        }
        const float estFreq = static_cast<float>(zc) / (12000.0f / static_cast<float>(sr));
        check(estFreq > 380.0f && estFreq < 510.0f, "AlterKid +12 st should shift 220 Hz near 440 Hz (got " + std::to_string(estFreq) + " Hz)");

        auto ws = createToyProcessor(ToyId::WideShift);
        ws->prepare(sr, 512);
        ws->setParam(1, 1.0f);
        ws->setParam(5, 0.9f); // MonoSafe Guard high
        std::vector<float> wl(24000), wr(24000);
        fillSine(wl, wr, sr, 650.0, 0.4f);
        const float inRms = rms(wl, 8000, 20000);
        for (int off = 0; off < 24000; off += 512) {
            int bs = std::min(512, 24000 - off);
            float* ptrs[2] = {wl.data() + off, wr.data() + off};
            ws->process(ptrs, 2, bs, tr);
        }
        std::vector<float> diff(24000), sum(24000);
        for (int i = 0; i < 24000; ++i) {
            diff[static_cast<size_t>(i)] = wl[static_cast<size_t>(i)] - wr[static_cast<size_t>(i)];
            sum[static_cast<size_t>(i)] = 0.5f * (wl[static_cast<size_t>(i)] + wr[static_cast<size_t>(i)]);
        }
        check(rms(diff, 8000, 20000) > 0.05f, "WideShift must create stereo width from mono input");
        const float monoLossDb = gainToDb(rms(sum, 8000, 20000) / inRms);
        check(monoLossDb > -3.5f, "WideShift MonoSafe must protect mono-sum energy (loss=" + std::to_string(monoLossDb) + " dB)");
    }

    // 5. EQ: KlangQ +12 dB High air & -12 dB Low cut
    {
        auto measureGain = [&](float lowDb, float highDb, double freq) {
            auto eq = createToyProcessor(ToyId::KlangQ);
            eq->prepare(sr, 512);
            eq->setParam(0, lowDb);
            eq->setParam(3, highDb);
            eq->setParam(4, 0.0f);
            std::vector<float> l(8192), r(8192);
            fillSine(l, r, sr, freq, 0.25f);
            for (int off = 0; off < 8192; off += 512) {
                float* ptrs[2] = {l.data() + off, r.data() + off};
                eq->process(ptrs, 2, 512, tr);
            }
            return rms(l, 2048, 7168);
        };
        check(measureGain(0.0f, 12.0f, 12000.0) > measureGain(0.0f, 0.0f, 12000.0) * 1.8f, "KlangQ +12 dB High must boost 12 kHz");
        check(measureGain(-12.0f, 0.0f, 50.0) < measureGain(0.0f, 0.0f, 50.0) * 0.55f, "KlangQ -12 dB Low must cut 50 Hz");
    }

    // 6. ToyBoxRack: 4-slot chain + 0.85 Recycle stability over 10 seconds
    {
        ToyBoxRackProcessor rack;
        rack.prepare(sr, 512);
        rack.clearSlots();
        rack.addSlot(ToyId::Guillotine);
        rack.addSlot(ToyId::EchoKid);
        rack.addSlot(ToyId::PrismGrain);
        rack.addSlot(ToyId::NebulaBlender);
        rack.setParam(ToyBoxRackProcessor::kRecycle, 0.85f);
        rack.setParam(ToyBoxRackProcessor::kGlobalMix, 1.0f);

        const int totalBlocks = static_cast<int>((sr * 10.0) / 512.0);
        std::vector<float> l(512), r(512);
        float maxPeak = 0.0f;
        bool bad = false;
        float tailRms = 0.0f;

        for (int b = 0; b < totalBlocks; ++b) {
            for (int i = 0; i < 512; ++i) {
                const float s = (b < 20) ? 0.45f * std::sin(kTwoPi * 330.0f * (b * 512 + i) / sr) : 0.0f;
                l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = s;
            }
            float* ptrs[2] = {l.data(), r.data()};
            rack.process(ptrs, 2, 512, tr);
            for (int i = 0; i < 512; ++i) {
                if (!std::isfinite(l[static_cast<size_t>(i)]) || !std::isfinite(r[static_cast<size_t>(i)])) bad = true;
                maxPeak = std::max(maxPeak, std::fabs(l[static_cast<size_t>(i)]));
            }
            if (b == 120) tailRms = rms(l);
        }
        check(!bad, "ToyBoxRack Recycle 0.85 produced NaN/Inf");
        check(maxPeak < 12.5f, "ToyBoxRack Recycle 0.85 blew up: peak=" + std::to_string(maxPeak));
        check(tailRms > 0.005f, "ToyBoxRack Recycle 0.85 should sustain tail (rms=" + std::to_string(tailRms) + ")");

        // JSON state roundtrip
        const std::string json = rack.getStateJson();
        ToyBoxRackProcessor rack2;
        rack2.prepare(sr, 512);
        check(rack2.setStateJson(json), "ToyBoxRack setStateJson failed");
        check(rack2.getSlotCount() == 4, "ToyBoxRack JSON roundtrip slot count mismatch");
    }
}

void testProReadinessBenchmarks() {
    const double sr = 48000.0;
    TransportInfo tr;
    tr.bpm = 120.0;
    tr.isPlaying = true;

    // 1. 250-Preset Catalog Integrity
    {
        int totalIndiv = 0;
        for (ToyId id : getIndividualToyIds()) {
            const auto& meta = getToyMetadata(id);
            check(static_cast<int>(meta.presets.size()) >= 10,
                  std::string(meta.name) + ": expected >= 10 presets, got " + std::to_string(meta.presets.size()));
            totalIndiv += static_cast<int>(meta.presets.size());
            for (const auto& pr : meta.presets) {
                check(pr.values.size() == meta.params.size(),
                      std::string(meta.name) + " preset '" + pr.name + "' param count mismatch");
                for (size_t pi = 0; pi < pr.values.size() && pi < meta.params.size(); ++pi) {
                    const float v = pr.values[pi];
                    const auto& spec = meta.params[pi];
                    check(v >= spec.minVal - 1e-4f && v <= spec.maxVal + 1e-4f,
                          std::string(meta.name) + " preset '" + pr.name + "' param '" + spec.id + "' out of range");
                }
            }
        }
        const auto& rackPresets = ToyBoxRackProcessor::getRackPresets();
        check(static_cast<int>(rackPresets.size()) >= 30,
              "ToyBoxRack: expected >= 30 presets, got " + std::to_string(rackPresets.size()));
        for (const auto& rp : rackPresets) {
            for (const auto& [tid, vals] : rp.slots) {
                const auto& sm = getToyMetadata(tid);
                check(vals.size() == sm.params.size(),
                      std::string("Rack preset '") + rp.name + "' slot '" + sm.name + "' param count mismatch");
                for (size_t pi = 0; pi < vals.size() && pi < sm.params.size(); ++pi) {
                    check(vals[pi] >= sm.params[pi].minVal - 1e-4f && vals[pi] <= sm.params[pi].maxVal + 1e-4f,
                          std::string("Rack preset '") + rp.name + "' slot '" + sm.name + "' param '" + sm.params[pi].id + "' out of range");
                }
            }
        }
        std::cout << "  [OK] Preset Integrity: " << totalIndiv << " individual + " << rackPresets.size() << " rack = "
                  << (totalIndiv + static_cast<int>(rackPresets.size())) << " presets verified\n";
    }

    // 2. ADAA + 17th-order Polyphase Oversampling Anti-Aliasing Benchmark
    // Input: 6350 Hz @ 48 kHz -> 7th harmonic (44450 Hz) aliases cleanly to 3550 Hz
    {
        constexpr int N = 16384;
        constexpr int start = 4096;
        constexpr int len = 8192;
        constexpr double f0 = 6350.0;
        constexpr double fAlias = 3550.0; // 48000 - 7*6350
        auto dftMag = [&](const std::vector<float>& buf, double freq) {
            double re = 0.0, im = 0.0;
            for (int i = 0; i < len; ++i) {
                const double w = 0.5 * (1.0 - std::cos(kTwoPi * i / len));
                const double s = buf[static_cast<size_t>(start + i)] * w;
                const double ph = kTwoPi * freq * i / sr;
                re += s * std::cos(ph);
                im -= s * std::sin(ph);
            }
            return std::sqrt(re * re + im * im);
        };

        std::vector<float> naive(N);
        const float gDrive = dbToGain(8.5f * 2.7f + 18.0f);
        for (int i = 0; i < N; ++i) {
            const float x = 0.5f * static_cast<float>(std::sin(kTwoPi * f0 * i / sr));
            const float s = clampf(x * gDrive * 1.45f, -3.5f, 3.5f);
            naive[static_cast<size_t>(i)] = s / std::sqrt(1.0f + s * s * 0.9f);
        }
        const double naiveRatio = dftMag(naive, fAlias) / std::max(1e-9, dftMag(naive, f0));

        auto guil = createToyProcessor(ToyId::Guillotine);
        guil->prepare(sr, 512);
        guil->setParam(0, 4.0f);  // Pentode
        guil->setParam(1, 8.5f);  // Drive
        guil->setParam(2, 1.0f);  // Chop
        guil->setParam(9, 1.0f);  // AutoGain
        guil->setParam(10, 1.0f); // Mix
        guil->setParam(13, 2.0f); // 4x oversampling
        std::vector<float> l(N), r(N);
        fillSine(l, r, sr, f0, 0.5f);
        for (int off = 0; off < N; off += 512) {
            float* ptrs[2] = {l.data() + off, r.data() + off};
            guil->process(ptrs, 2, 512, tr);
        }
        const double os4Ratio = dftMag(l, fAlias) / std::max(1e-9, dftMag(l, f0));
        const float suppDb = static_cast<float>(20.0 * std::log10((naiveRatio + 1e-12) / (os4Ratio + 1e-12)));
        std::cout << "  [OK] Guillotine 4x + ADAA Alias Suppression @ 3550 Hz: " << suppDb << " dB cleaner than naive\n";
        check(suppDb > 18.0f, "Guillotine 4x+ADAA should suppress 3550 Hz alias >18 dB vs naive (got " + std::to_string(suppDb) + " dB)");
    }

    // 3. YIN Vocal Pitch Tracker + PDC Latency Impulse Alignment
    {
        auto ak = createToyProcessor(ToyId::AlterKid);
        ak->prepare(sr, 512);
        ak->setParam(0, 0.0f);
        ak->setParam(1, 0.0f);
        ak->setParam(3, 1.0f); // Quantize (exercises YIN)
        ak->setParam(4, 0.0f);
        ak->setParam(5, 1.0f);
        std::vector<float> l(512), r(512);
        for (int b = 0; b < 8; ++b) {
            for (int i = 0; i < 512; ++i) {
                const double t = static_cast<double>(b * 512 + i) / sr;
                // Complex harmonic vocal wave where 2nd & 3rd harmonics dominate fundamental!
                const float s = static_cast<float>(
                    0.18 * std::sin(kTwoPi * 220.0 * t) +
                    0.35 * std::sin(kTwoPi * 440.0 * t) +
                    0.25 * std::sin(kTwoPi * 660.0 * t));
                l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = s;
            }
            float* ptrs[2] = {l.data(), r.data()};
            ak->process(ptrs, 2, 512, tr);
        }
        const float detHz = ak->getMeters().auxValue;
        std::cout << "  [OK] AlterKid YIN Pitch Tracker (strong 2nd/3rd harmonics): " << detHz << " Hz (target 220 Hz)\n";
        check(detHz >= 210.0f && detHz <= 230.0f, "YIN should track 220 Hz fundamental (got " + std::to_string(detHz) + " Hz)");

        // PDC impulse alignment: AlterKid
        auto akImp = createToyProcessor(ToyId::AlterKid);
        akImp->prepare(sr, 512);
        akImp->setParam(0, 0.0f);
        akImp->setParam(1, 0.0f);
        akImp->setParam(4, 0.0f);
        akImp->setParam(5, 1.0f);
        const int akLat = akImp->getLatencySamples();
        std::vector<float> impL(2048, 0.0f), impR(2048, 0.0f);
        impL[0] = impR[0] = 0.8f;
        for (int off = 0; off < 2048; off += 512) {
            float* ptrs[2] = {impL.data() + off, impR.data() + off};
            akImp->process(ptrs, 2, 512, tr);
        }
        int akPeakIdx = 0;
        for (int i = 1; i < 2048; ++i) {
            if (std::fabs(impL[static_cast<size_t>(i)]) > std::fabs(impL[static_cast<size_t>(akPeakIdx)])) akPeakIdx = i;
        }
        std::cout << "  [OK] AlterKid PDC Latency: reported=" << akLat << ", peak=" << akPeakIdx << "\n";
        check(akLat > 0 && std::abs(akPeakIdx - akLat) <= 2,
              "AlterKid impulse peak (" + std::to_string(akPeakIdx) + ") must match reported latency (" + std::to_string(akLat) + ")");

        // PDC impulse alignment: Guillotine 4x
        auto gImp = createToyProcessor(ToyId::Guillotine);
        gImp->prepare(sr, 64);
        gImp->setParam(1, 0.0f);
        gImp->setParam(9, 0.0f);
        gImp->setParam(10, 1.0f);
        gImp->setParam(13, 2.0f); // 4x
        const int gLat = gImp->getLatencySamples();
        std::vector<float> gL(64, 0.0f), gR(64, 0.0f);
        gL[0] = gR[0] = 0.5f;
        float* gp[2] = {gL.data(), gR.data()};
        gImp->process(gp, 2, 64, tr);
        int gPeakIdx = 0;
        for (int i = 1; i < 64; ++i) {
            if (std::fabs(gL[static_cast<size_t>(i)]) > std::fabs(gL[static_cast<size_t>(gPeakIdx)])) gPeakIdx = i;
        }
        std::cout << "  [OK] Guillotine 4x PDC Latency: reported=" << gLat << ", peak=" << gPeakIdx << "\n";
        check(std::abs(gPeakIdx - gLat) <= 2,
              "Guillotine 4x impulse peak (" + std::to_string(gPeakIdx) + ") must match reported latency (" + std::to_string(gLat) + ")");
    }

    // 4. Zipper-Free Parameter Automation Derivative Test across all 23 processors
    {
        float worstStep = 0.0f;
        std::string worstToy;
        for (ToyId id : getAllToyIds()) {
            auto proc = createToyProcessor(id);
            const auto& meta = getToyMetadata(id);
            proc->prepare(sr, 256);
            int mixIdx = -1;
            for (size_t pi = 0; pi < meta.params.size(); ++pi) {
                const std::string pid = meta.params[pi].id;
                if (pid == "mix" || pid == "output" || pid == "depth") {
                    mixIdx = static_cast<int>(pi);
                    if (pid == "mix") break;
                }
            }
            if (mixIdx < 0) continue;
            const auto& spec = meta.params[static_cast<size_t>(mixIdx)];
            const float vLow = lerp(spec.minVal, spec.maxVal, 0.1f);
            const float vHigh = lerp(spec.minVal, spec.maxVal, 0.95f);

            std::vector<float> l(256), r(256);
            float prevSample = 0.0f;
            float maxDeriv = 0.0f;
            for (int b = 0; b < 8; ++b) {
                proc->setParam(mixIdx, (b % 2 == 0) ? vLow : vHigh);
                for (int i = 0; i < 256; ++i) {
                    const float s = 0.25f * std::sin(kTwoPi * 220.0f * (b * 256 + i) / static_cast<float>(sr));
                    l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = s;
                }
                float* ptrs[2] = {l.data(), r.data()};
                proc->process(ptrs, 2, 256, tr);
                if (b >= 2) {
                    // Focus right around block boundary (where unsmoothed zipper clicks appear)
                    const float boundaryStep = std::fabs(l[0] - prevSample);
                    maxDeriv = std::max(maxDeriv, boundaryStep);
                }
                prevSample = l[255];
            }
            if (maxDeriv > worstStep) { worstStep = maxDeriv; worstToy = meta.name; }
            check(maxDeriv < 0.45f,
                  std::string(meta.name) + " automation click at block boundary: max |dy|=" + std::to_string(maxDeriv));
        }
        std::cout << "  [OK] Zipper-Free Automation (23/23): worst boundary |dy|=" << worstStep << " (" << worstToy << ")\n";
    }

    // 5. Host PPQ Transport Phase-Lock Repeatability
    {
        auto renderTremAtPpq8 = [&](bool scrambleFirst) {
            auto tb = createToyProcessor(ToyId::TremoloBox);
            tb->prepare(sr, 256);
            tb->setParam(0, 0.9f); // Depth
            tb->setParam(2, 1.0f); // Sync
            tb->setParam(3, 5.0f); // 1/8
            tb->setParam(9, 0.0f); // DynRate off
            std::vector<float> l(256), r(256);
            if (scrambleFirst) {
                for (int b = 0; b < 13; ++b) {
                    TransportInfo sc;
                    sc.bpm = 120.0; sc.isPlaying = true;
                    sc.ppqPosition = 0.37 * (b + 1);
                    fillSine(l, r, sr, 440.0, 0.4f);
                    float* ptrs[2] = {l.data(), r.data()};
                    tb->process(ptrs, 2, 256, sc);
                }
            }
            const double blockBeats = (256.0 / sr) * (120.0 / 60.0);
            TransportInfo tSettle; tSettle.bpm = 120.0; tSettle.isPlaying = true; tSettle.ppqPosition = 8.0 - blockBeats;
            fillSine(l, r, sr, 440.0, 0.4f);
            float* ps[2] = {l.data(), r.data()};
            tb->process(ps, 2, 256, tSettle);

            TransportInfo tTarget; tTarget.bpm = 120.0; tTarget.isPlaying = true; tTarget.ppqPosition = 8.0;
            fillSine(l, r, sr, 440.0, 0.4f);
            float* pt[2] = {l.data(), r.data()};
            tb->process(pt, 2, 256, tTarget);
            return l;
        };
        const auto a = renderTremAtPpq8(false);
        const auto b = renderTremAtPpq8(true);
        double sumSq = 0.0;
        for (size_t i = 0; i < a.size(); ++i) {
            const double d = static_cast<double>(a[i] - b[i]);
            sumSq += d * d;
        }
        const float rmsDiff = static_cast<float>(std::sqrt(sumSq / static_cast<double>(a.size())));
        std::cout << "  [OK] PPQ Transport Phase-Lock Repeatability (TremoloBox): rmsDiff=" << rmsDiff << "\n";
        check(rmsDiff < 0.02f, "TremoloBox PPQ lock diverged after scramble: rmsDiff=" + std::to_string(rmsDiff));
    }

    // 6. Multi-Threaded ToyBoxRack Concurrent UI + Audio Stress Test
    {
        ToyBoxRackProcessor rack;
        rack.prepare(sr, 256);
        std::atomic<bool> done{false};
        std::thread uiThread([&] {
            for (int i = 0; i < 400; ++i) {
                if (i % 10 == 0) {
                    rack.loadRackPreset(i % static_cast<int>(ToyBoxRackProcessor::getRackPresets().size()));
                }
                rack.addSlot(static_cast<ToyId>(i % kNumIndividualToys));
                const int sc = rack.getSlotCount();
                if (sc >= 2) rack.moveSlot(0, sc - 1);
                if (sc >= 1) {
                    rack.setSlotBypass(0, (i & 1) != 0);
                    rack.setSlotParam(0, 0, static_cast<float>(i % 3));
                    rack.removeSlot(sc - 1);
                }
                if (i % 25 == 0) {
                    const auto j = rack.getStateJson();
                    (void)j;
                }
            }
            done.store(true, std::memory_order_release);
        });

        std::vector<float> l(256), r(256);
        bool bad = false;
        float maxPeak = 0.0f;
        int blocks = 0;
        while (!done.load(std::memory_order_acquire) || blocks < 200) {
            fillSine(l, r, sr, 260.0, 0.35f);
            float* ptrs[2] = {l.data(), r.data()};
            rack.process(ptrs, 2, 256, tr);
            for (int i = 0; i < 256; ++i) {
                if (!std::isfinite(l[static_cast<size_t>(i)]) || !std::isfinite(r[static_cast<size_t>(i)])) bad = true;
                maxPeak = std::max(maxPeak, std::max(std::fabs(l[static_cast<size_t>(i)]), std::fabs(r[static_cast<size_t>(i)])));
            }
            ++blocks;
        }
        uiThread.join();
        std::cout << "  [OK] Multi-Threaded ToyBoxRack Stress: " << blocks << " audio blocks vs 400 UI ops, maxPeak=" << maxPeak << "\n";
        check(!bad, "Multi-threaded ToyBoxRack produced NaN/Inf");
        check(maxPeak < 16.0f, "Multi-threaded ToyBoxRack exceeded peak bound: " + std::to_string(maxPeak));
    }
}

void testRealtimeSafetyAndPerformance() {
    const double sr = 48000.0;
    constexpr int kBs = 64;
    TransportInfo tr;
    tr.bpm = 124.0;
    tr.isPlaying = true;
    tr.midiNote = 60;

    std::vector<float> l(kBs), r(kBs);
    auto fillComplex = [&](int b) {
        for (int i = 0; i < kBs; ++i) {
            const float t = static_cast<float>((b * kBs + i) / sr);
            l[static_cast<size_t>(i)] =
                0.22f * std::sin(kTwoPi * 220.0f * t) +
                0.15f * std::sin(kTwoPi * 440.0f * t) +
                0.08f * std::sin(kTwoPi * 1760.0f * t);
            r[static_cast<size_t>(i)] = l[static_cast<size_t>(i)] * 0.92f;
        }
    };

    // 1. Zero audio-thread heap allocations across all 23 processors + heavy 8-slot ToyBoxRack
    {
        gAudioThreadAllocViolations.store(0, std::memory_order_relaxed);
        for (ToyId id : getAllToyIds()) {
            auto proc = createToyProcessor(id);
            const auto& meta = getToyMetadata(id);
            proc->prepare(sr, kBs);
            if (id == ToyId::Guillotine) proc->setParam(13, 2.0f);
            if (id == ToyId::AlterKid) {
                proc->setParam(3, 1.0f);
                proc->setParam(7, 2.0f);
                proc->setParam(8, 0.7f);
            }
            for (int b = 0; b < 64; ++b) {
                fillComplex(b);
                const float mod = 0.5f + 0.4f * std::sin(0.05f * static_cast<float>(b));
                float* ptrs[2] = {l.data(), r.data()};
                gForbidAudioThreadAlloc = true;
                if (proc->getNumParams() > 1) {
                    const auto& p1 = meta.params[1];
                    proc->setParam(1, p1.minVal + (p1.maxVal - p1.minVal) * mod);
                }
                proc->process(ptrs, 2, kBs, tr);
                gForbidAudioThreadAlloc = false;
            }
        }
        // Heavy 8-slot ToyBoxRack with Recycle + PitchShift
        {
            ToyBoxRackProcessor rack;
            rack.prepare(sr, kBs);
            rack.clearSlots();
            rack.addSlot(ToyId::Guillotine);
            rack.addSlot(ToyId::AlterKid);
            rack.addSlot(ToyId::EchoKid);
            rack.addSlot(ToyId::PrismGrain);
            rack.addSlot(ToyId::UltraPlate);
            rack.addSlot(ToyId::NebulaBlender);
            rack.addSlot(ToyId::FreakFilter2);
            rack.addSlot(ToyId::KlangQ);
            rack.setSlotParam(0, 13, 2.0f);
            rack.setSlotParam(1, 3, 1.0f);
            rack.setParam(ToyBoxRackProcessor::kRecycle, 0.75f);
            rack.setParam(ToyBoxRackProcessor::kRecyclePitchShift, 7.0f);
            for (int b = 0; b < 64; ++b) {
                fillComplex(b);
                float* ptrs[2] = {l.data(), r.data()};
                gForbidAudioThreadAlloc = true;
                rack.process(ptrs, 2, kBs, tr);
                gForbidAudioThreadAlloc = false;
            }
        }
        const size_t violations = gAudioThreadAllocViolations.load(std::memory_order_relaxed);
        std::cout << "  [OK] Zero Audio-Thread Allocations (23/23 + 8-slot heavy rack): " << violations << " allocs\n";
        check(violations == 0, "Detected " + std::to_string(violations) + " audio-thread heap allocations");
    }

    // 2. Multi-Instance 96 kHz ToyBoxRack RAM & prepare() Speed Gate + live slot swaps
    {
        std::array<std::unique_ptr<ToyBoxRackProcessor>, 4> racks{};
        gCountedHeapBytes.store(0, std::memory_order_relaxed);
        const auto t0 = std::chrono::steady_clock::now();
        gCountHeapBytes = true;
        for (auto& rk : racks) {
            rk = std::make_unique<ToyBoxRackProcessor>();
            rk->prepare(96000.0, 512);
        }
        gCountHeapBytes = false;
        const auto t1 = std::chrono::steady_clock::now();
        const size_t bytes = gCountedHeapBytes.load(std::memory_order_relaxed);
        const double ramMb = static_cast<double>(bytes) / (1024.0 * 1024.0);
        const double prepMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
        std::cout << "  [OK] 4x ToyBoxRack @ 96 kHz: RAM=" << ramMb << " MB, prepare=" << prepMs << " ms\n";
        check(bytes < static_cast<size_t>(96) * 1024u * 1024u,
              "4x ToyBoxRack @ 96 kHz exceeded 96 MB budget (got " + std::to_string(ramMb) + " MB)");
        check(prepMs < 600.0,
              "4x ToyBoxRack @ 96 kHz exceeded 600 ms prepare budget (got " + std::to_string(prepMs) + " ms)");

        // Exercise post-prepare lazy addSlot, setSlotToy, setSlotParam, and removeSlot alongside audio
        auto& r0 = *racks[0];
        bool bad = false;
        gAudioThreadAllocViolations.store(0, std::memory_order_relaxed);
        r0.clearSlots();
        check(r0.addSlot(ToyId::NebulaBlender), "Post-prepare addSlot(NebulaBlender) failed");
        check(r0.setSlotToy(0, ToyId::AlterKid), "Post-prepare setSlotToy(AlterKid) failed");
        r0.setSlotParam(0, 3, 1.0f);
        r0.addSlot(ToyId::Guillotine);
        r0.setSlotParam(1, 13, 2.0f);
        check(r0.getLatencySamples() > 0, "Rack latency should reflect AlterKid + Guillotine 4x after setSlotParam");
        std::vector<float> blkL(512), blkR(512);
        for (int b = 0; b < 8; ++b) {
            fillSine(blkL, blkR, 96000.0, 220.0, 0.35f);
            float* ptrs[2] = {blkL.data(), blkR.data()};
            gForbidAudioThreadAlloc = true;
            r0.process(ptrs, 2, 512, tr);
            gForbidAudioThreadAlloc = false;
            for (int i = 0; i < 512; ++i) {
                if (!std::isfinite(blkL[static_cast<size_t>(i)]) || !std::isfinite(blkR[static_cast<size_t>(i)])) bad = true;
            }
        }
        r0.removeSlot(0);
        check(!bad, "Post-prepare lazy ToyBoxRack swaps produced NaN/Inf");
        check(gAudioThreadAllocViolations.load(std::memory_order_relaxed) == 0,
              "Post-prepare lazy ToyBoxRack process() allocated on audio thread");
    }

    // 3. Periodic Block-Spike & Throughput Gate (POSIX CLOCK_THREAD_CPUTIME_ID)
#if defined(__linux__) || defined(__APPLE__)
    {
        auto threadCpuUs = []() -> double {
            struct timespec ts{};
            clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
            return static_cast<double>(ts.tv_sec) * 1.0e6 + static_cast<double>(ts.tv_nsec) * 1.0e-3;
        };
        const double budgetUs = (static_cast<double>(kBs) / sr) * 1.0e6;
        constexpr int kMeasBlocks = 600;

        auto benchCpu = [&](ToyId id, const char* label, bool checkSpikeRatio) {
            auto proc = createToyProcessor(id);
            proc->prepare(sr, kBs);
            if (id == ToyId::AlterKid) {
                proc->setParam(3, 1.0f); // Quantize (YIN active)
                proc->setParam(7, 2.0f); // TwinHarmony
                proc->setParam(8, 0.7f);
            }
            // Warmup with voiced complex signal so YIN frameActive stays engaged
            for (int b = 0; b < 60; ++b) {
                fillComplex(b);
                float* ptrs[2] = {l.data(), r.data()};
                proc->process(ptrs, 2, kBs, tr);
            }
            std::vector<double> times(kMeasBlocks);
            for (int b = 0; b < kMeasBlocks; ++b) {
                fillComplex(b + 60);
                float* ptrs[2] = {l.data(), r.data()};
                const double t0 = threadCpuUs();
                proc->process(ptrs, 2, kBs, tr);
                const double t1 = threadCpuUs();
                times[static_cast<size_t>(b)] = t1 - t0;
            }
            std::sort(times.begin(), times.end());
            double sum = 0.0;
            for (double v : times) sum += v;
            const double avgPct = (sum / static_cast<double>(kMeasBlocks)) / budgetUs * 100.0;
            const double medUs = std::max(0.1, times[kMeasBlocks / 2]);
            const double p95Us = times[static_cast<size_t>(kMeasBlocks * 0.95)];
            const double p99Us = times[static_cast<size_t>(kMeasBlocks * 0.99)];
            const double p99Pct = p99Us / budgetUs * 100.0;
            const double ratio = p95Us / medUs;
            std::cout << "  [OK] CPU " << label << " @ 48 kHz/64: avg=" << avgPct
                      << "%, med=" << medUs << " us, p95=" << p95Us << " us, p99=" << p99Us
                      << " us (" << p99Pct << "%), p95/med=" << ratio << "\n";
            check(avgPct < 20.0, std::string(label) + " exceeded 20% single-core CPU budget (got " + std::to_string(avgPct) + "%)");
            if (checkSpikeRatio) {
                check(p99Pct < 25.0, std::string(label) + " P99 block CPU exceeded 25% (got " + std::to_string(p99Pct) + "%)");
                check(ratio <= 4.5, std::string(label) + " periodic block spike p95/med exceeded 4.5 (got " + std::to_string(ratio) + ")");
            }
        };

        benchCpu(ToyId::AlterKid, "AlterKid", true);
        benchCpu(ToyId::NebulaBlender, "NebulaBlender", false);
    }
#endif

    // 4. Silence / Denormal Tail Gate across all 23 processors
    {
        bool bad = false;
        const auto t0 = std::chrono::steady_clock::now();
        for (ToyId id : getAllToyIds()) {
            auto proc = createToyProcessor(id);
            proc->prepare(sr, kBs);
            for (int b = 0; b < 8; ++b) {
                fillComplex(b);
                float* ptrs[2] = {l.data(), r.data()};
                proc->process(ptrs, 2, kBs, tr);
            }
            for (int b = 0; b < 200; ++b) {
                std::fill(l.begin(), l.end(), 0.0f);
                std::fill(r.begin(), r.end(), 0.0f);
                float* ptrs[2] = {l.data(), r.data()};
                proc->process(ptrs, 2, kBs, tr);
                for (int i = 0; i < kBs; ++i) {
                    if (!std::isfinite(l[static_cast<size_t>(i)]) || !std::isfinite(r[static_cast<size_t>(i)])) bad = true;
                }
            }
        }
        const auto t1 = std::chrono::steady_clock::now();
        const double silMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
        std::cout << "  [OK] Silence / Denormal Tail Gate (23/23 x 200 blocks): " << silMs << " ms total\n";
        check(!bad, "Silence/denormal tail gate produced NaN/Inf");
        check(silMs < 2000.0, "Silence/denormal tail gate exceeded 2000 ms (got " + std::to_string(silMs) + " ms)");
    }
}

} // namespace

int main() {
    std::cout << "==> Running TOYS DSP test suite for all " << kNumToys << " processors...\n";
    const auto& allIds = getAllToyIds();
    check(static_cast<int>(allIds.size()) == 23, "Expected exactly 23 TOYS plugins");

    static constexpr double kRates[] = {11025.0, 44100.0, 48000.0, 96000.0, 192000.0};
    static constexpr int kBlocks[] = {1, 64, 128, 512, 1024};

    for (ToyId id : allIds) {
        for (double sr : kRates) {
            runBlockStress(id, sr, 256);
        }
        for (int bs : kBlocks) {
            runBlockStress(id, 48000.0, bs);
        }
        const auto& meta = getToyMetadata(id);
        std::cout << "  [OK] " << meta.name << " (" << meta.code << ") — " << meta.lineage << "\n";
    }

    testAcousticCharacteristics();
    std::cout << "\n==> Running pro-readiness quantitative benchmarks...\n";
    testProReadinessBenchmarks();
    std::cout << "\n==> Running real-time safety & performance regression gates...\n";
    testRealtimeSafetyAndPerformance();

    if (gFailures == 0) {
        std::cout << "\n==> ALL 23 DSP processor suites + ToyBox Rack + pro/RT benchmarks PASSED (0 failures)!\n";
        return 0;
    } else {
        std::cerr << "\n==> FAILED with " << gFailures << " error(s)!\n";
        return 1;
    }
}
