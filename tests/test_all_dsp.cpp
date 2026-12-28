#include "toys/ToyBoxRackProcessor.h"
#include "toys/ToyProcessor.h"
#include "toys/DspPrimitives.h"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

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
    // 3. Max params (extreme stress: Punish + 100% resonance + max feedback!)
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

} // namespace

int main() {
    std::cout << "==> Running TOYS DSP test suite for all " << kNumToys << " processors...\n";
    const auto& allIds = getAllToyIds();
    check(static_cast<int>(allIds.size()) == 23, "Expected exactly 23 TOYS plugins");

    static constexpr double kRates[] = {44100.0, 48000.0, 96000.0};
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

    if (gFailures == 0) {
        std::cout << "\n==> ALL 23 DSP processor suites + ToyBox Rack PASSED (0 failures)!\n";
        return 0;
    } else {
        std::cerr << "\n==> FAILED with " << gFailures << " error(s)!\n";
        return 1;
    }
}
