#include "ToyFactories.h"
#include "toys/ToyBoxRackProcessor.h"
#include "toys/DspPrimitives.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>

namespace toys {
using namespace toys::dsp;

struct ToyBoxRackProcessor::RecycleConditioner {
    SvfFilter lcL, lcR, hcL, hcR;
    DcBlocker dcL, dcR;
    StereoGrainShifter microShift;
    InterpolatedDelayLine safetyDelayL, safetyDelayR;
    AdaaTanh tapeAdaaL, tapeAdaaR;

    void prepare(double sr) {
        lcL.prepare(sr); lcR.prepare(sr);
        hcL.prepare(sr); hcR.prepare(sr);
        dcL.prepare(sr); dcR.prepare(sr);
        microShift.prepare(sr, 0.35f);
        safetyDelayL.prepare(sr, 0.1f);
        safetyDelayR.prepare(sr, 0.1f);
        reset();
    }

    void reset() noexcept {
        lcL.reset(); lcR.reset();
        hcL.reset(); hcR.reset();
        dcL.reset(); dcR.reset();
        microShift.reset();
        safetyDelayL.reset();
        safetyDelayR.reset();
        tapeAdaaL.reset();
        tapeAdaaR.reset();
    }
};

ToyBoxRackProcessor::ToyBoxRackProcessor()
    : recycleCond_(std::make_unique<RecycleConditioner>()) {
    globals_.initDefaults({
        0.0f,     // 0: InputDb
        0.0f,     // 1: OutputDb
        1.0f,     // 2: GlobalMix
        120.0f,   // 3: ManualBpm
        1.0f,     // 4: UseHostTempo
        0.0f,     // 5: Recycle
        140.0f,   // 6: RecycleLowCut
        6500.0f,  // 7: RecycleHighCut
        0.0f,     // 8: RecyclePitchShift (-12..12 st)
        0.5f,     // 9: MacroMorph
        0.0f      // 10: ParallelSplit (0=Serial, 1=DryMid/WetSide)
    });

    for (int s = 0; s < kMaxRackSlots; ++s) {
        slotOrder_[static_cast<size_t>(s)] = s;
        bays_[static_cast<size_t>(s)].mixSmooth.setCurrentAndTarget(1.0f);
        bays_[static_cast<size_t>(s)].activeSmooth.setCurrentAndTarget(1.0f);
        for (int t = 0; t < kNumIndividualToys; ++t) {
            const auto& meta = getToyMetadata(static_cast<ToyId>(t));
            for (size_t pi = 0; pi < meta.params.size() && pi < kMaxParamsPerToy; ++pi) {
                bays_[static_cast<size_t>(s)].savedParams[static_cast<size_t>(t)][pi] = meta.params[pi].defaultVal;
            }
        }
    }
    loadRackPreset(0);
}

ToyBoxRackProcessor::~ToyBoxRackProcessor() = default;

int ToyBoxRackProcessor::findBayForLogicalLocked(int slotIndex) const noexcept {
    if (slotIndex < 0 || slotIndex >= kMaxRackSlots) return -1;
    const int bay = slotOrder_[static_cast<size_t>(slotIndex)];
    return (bay >= 0 && bay < kMaxRackSlots) ? bay : -1;
}

int ToyBoxRackProcessor::computeTotalLatencyLocked() const noexcept {
    bool anySolo = false;
    for (int si = 0; si < kMaxRackSlots; ++si) {
        const auto& b = bays_[static_cast<size_t>(slotOrder_[static_cast<size_t>(si)])];
        if (b.occupied && b.solo) { anySolo = true; break; }
    }
    int total = 0;
    for (int si = 0; si < kMaxRackSlots; ++si) {
        const auto& b = bays_[static_cast<size_t>(slotOrder_[static_cast<size_t>(si)])];
        if (!b.occupied || b.bypassed || (anySolo && !b.solo)) continue;
        if (const auto* proc = b.proc.get()) {
            total += std::max(0, proc->getLatencySamples());
        }
    }
    return total;
}

void ToyBoxRackProcessor::prepare(double sampleRate, int maxBlockSize) {
    // Release any unused slot processors after rackLock_ unlocks so teardown never stalls audio
    std::array<std::unique_ptr<ToyProcessor>, kMaxRackSlots> retired{};
    {
        ScopedSpinLock lock(rackLock_);
        sampleRate_ = std::max(8000.0, sampleRate);
        maxBlockSize_ = std::max(64, maxBlockSize);

        const size_t n = static_cast<size_t>(maxBlockSize_);
        dryL_.assign(n, 0.0f);
        dryR_.assign(n, 0.0f);
        workL_.assign(n, 0.0f);
        workR_.assign(n, 0.0f);
        slotDryL_.assign(n, 0.0f);
        slotDryR_.assign(n, 0.0f);
        rackDryDelayL_.prepare(sampleRate_, 0.25f);
        rackDryDelayR_.prepare(sampleRate_, 0.25f);
        globals_.prepare(sampleRate_, 12.0f);

        if (recycleCond_) recycleCond_->prepare(sampleRate_);

        ++prepEpoch_;
        // Only allocate & prepare the active processor inside occupied bays (not 8 x 22 = 176!)
        for (int s = 0; s < kMaxRackSlots; ++s) {
            auto& bay = bays_[static_cast<size_t>(s)];
            bay.mixSmooth.prepare(sampleRate_, 10.0f);
            bay.mixSmooth.setCurrentAndTarget(bay.mix);
            bay.activeSmooth.prepare(sampleRate_, 8.0f);
            bay.activeSmooth.setCurrentAndTarget(bay.bypassed ? 0.0f : 1.0f);
            if (bay.occupied) {
                const int ti = static_cast<int>(bay.activeId);
                if (!bay.proc || bay.proc->getId() != bay.activeId) {
                    retired[static_cast<size_t>(s)] = std::move(bay.proc);
                    bay.proc = createToyProcessor(bay.activeId);
                }
                if (bay.proc && ti >= 0 && ti < kNumIndividualToys) {
                    const int np = bay.proc->getNumParams();
                    for (int pi = 0; pi < np && pi < kMaxParamsPerToy; ++pi) {
                        bay.proc->setParam(pi, bay.savedParams[static_cast<size_t>(ti)][static_cast<size_t>(pi)]);
                    }
                    bay.proc->prepare(sampleRate_, maxBlockSize_);
                }
            } else {
                retired[static_cast<size_t>(s)] = std::move(bay.proc);
            }
        }
        prepared_.store(true, std::memory_order_release);
        cachedLatency_.store(computeTotalLatencyLocked(), std::memory_order_relaxed);
        fbSampleL_ = fbSampleR_ = 0.0f;
    }
}

void ToyBoxRackProcessor::reset() noexcept {
    ScopedSpinLock lock(rackLock_);
    fbSampleL_ = fbSampleR_ = 0.0f;
    rackDryDelayL_.reset();
    rackDryDelayR_.reset();
    globals_.snapToTargets();
    if (recycleCond_) recycleCond_->reset();
    for (auto& bay : bays_) {
        bay.lastLevel = 0.0f;
        bay.mixSmooth.setCurrentAndTarget(bay.mix);
        bay.activeSmooth.setCurrentAndTarget(bay.bypassed ? 0.0f : 1.0f);
        if (bay.proc) bay.proc->reset();
    }
}

void ToyBoxRackProcessor::process(float* const* channels, int numChannels, int numSamples,
                                  const TransportInfo& transport) noexcept {
    DenormalGuard guard;
    if (numSamples <= 0 || numChannels <= 0) return;

    // Non-blocking try-lock: if UI is swapping presets/slots this exact millisecond, pass clean audio without stalling
    ScopedTrySpinLock lock(rackLock_);
    if (!lock.isLocked()) {
        return;
    }

    const int chunkMax = std::max(1, static_cast<int>(dryL_.size()));
    int offset = 0;
    while (offset < numSamples) {
        const int n = std::min(chunkMax, numSamples - offset);
        globals_.updateTargets();

        const bool useHostTempo = globals_.get(kUseHostTempo) >= 0.5f;
        const float manualBpm = globals_.get(kManualBpm);
        TransportInfo effTr = transport;
        if (!useHostTempo) {
            effTr.bpm = std::clamp(static_cast<double>(manualBpm), 30.0, 300.0);
        }

        MeterTracker tr;
        tr.beginBlock();

        const float recDelaySamp = std::max(8.0f, 0.018f * static_cast<float>(sampleRate_));
        float macroLast = globals_.get(kMacroMorph);
        float recycleLast = globals_.get(kRecycle);

        // Input conditioning + recycle feedback
        for (int i = 0; i < n; ++i) {
            const float rawL = sanitize(channels[0][offset + i]);
            const float rawR = numChannels > 1 ? sanitize(channels[1][offset + i]) : rawL;
            tr.addInput(rawL, rawR);

            const float inGain = dbToGain(clampf(globals_.next(kGlobalInputDb), -24.0f, 24.0f));
            const float recycleAmt = clampf(globals_.next(kRecycle), 0.0f, 0.96f);
            const float recLC = clampf(globals_.next(kRecycleLowCut), 20.0f, 1500.0f);
            const float recHC = clampf(globals_.next(kRecycleHighCut), 800.0f, 18000.0f);
            const float recShift = clampf(globals_.next(kRecyclePitchShift), -12.0f, 12.0f);
            recycleLast = recycleAmt;

            if ((i & 15) == 0 && recycleCond_) {
                recycleCond_->lcL.setCoeffs(SvfFilter::Mode::HP, recLC, 0.707f);
                recycleCond_->lcR.setCoeffs(SvfFilter::Mode::HP, recLC, 0.707f);
                recycleCond_->hcL.setCoeffs(SvfFilter::Mode::LP, recHC, 0.707f);
                recycleCond_->hcR.setCoeffs(SvfFilter::Mode::LP, recHC, 0.707f);
            }

            const float dL = rawL * inGain;
            const float dR = rawR * inGain;
            dryL_[static_cast<size_t>(i)] = rawL;
            dryR_[static_cast<size_t>(i)] = rawR;

            float fL = 0.0f, fR = 0.0f;
            if (recycleAmt > 0.002f && recycleCond_) {
                float rL = recycleCond_->safetyDelayL.readLinear(recDelaySamp);
                float rR = recycleCond_->safetyDelayR.readLinear(recDelaySamp);
                rL = recycleCond_->lcL.process(recycleCond_->hcL.process(rL));
                rR = recycleCond_->lcR.process(recycleCond_->hcR.process(rR));
                rL = recycleCond_->dcL.process(rL);
                rR = recycleCond_->dcR.process(rR);
                if (std::fabs(recShift) > 0.05f) {
                    recycleCond_->microShift.writeInput(rL, rR);
                    float sL = 0.0f, sR = 0.0f;
                    recycleCond_->microShift.readShifted(sL, sR, recShift, 68.0f, 10.0f, false, 0.15f);
                    rL = lerp(rL, sL, 0.5f);
                    rR = lerp(rR, sR, 0.5f);
                }
                fL = recycleCond_->tapeAdaaL.process(rL * 1.15f) * 0.85f * recycleAmt;
                fR = recycleCond_->tapeAdaaR.process(rR * 1.15f) * 0.85f * recycleAmt;
            }
            workL_[static_cast<size_t>(i)] = softLimit(dL + fL, 6.0f);
            workR_[static_cast<size_t>(i)] = softLimit(dR + fR, 6.0f);
        }

        // Determine active solo state and total slot PDC latency
        bool anySolo = false;
        for (int si = 0; si < kMaxRackSlots; ++si) {
            const auto& bay = bays_[static_cast<size_t>(slotOrder_[static_cast<size_t>(si)])];
            if (bay.occupied && bay.solo) { anySolo = true; break; }
        }

        const float macro = clampf(globals_.next(kMacroMorph), 0.0f, 1.0f);
        macroLast = macro;
        const float macroMixScale = lerp(0.45f, 1.35f, macro);

        int runningLatency = 0;
        for (int si = 0; si < kMaxRackSlots; ++si) {
            auto& bay = bays_[static_cast<size_t>(slotOrder_[static_cast<size_t>(si)])];
            const bool active = bay.occupied && !bay.bypassed && (!anySolo || bay.solo);
            bay.activeSmooth.setTarget(active ? 1.0f : 0.0f);
            bay.mixSmooth.setTarget(clampf(bay.mix * macroMixScale, 0.0f, 1.0f));

            if (!bay.occupied || (!active && bay.activeSmooth.isSettled() && bay.activeSmooth.get() < 0.001f)) {
                bay.lastLevel *= 0.7f;
                continue;
            }
            auto* proc = bay.proc.get();
            if (!proc) continue;

            if (active) runningLatency += std::max(0, proc->getLatencySamples());

            for (int i = 0; i < n; ++i) {
                slotDryL_[static_cast<size_t>(i)] = workL_[static_cast<size_t>(i)];
                slotDryR_[static_cast<size_t>(i)] = workR_[static_cast<size_t>(i)];
            }

            float* slotPtrs[2] = {workL_.data(), workR_.data()};
            proc->process(slotPtrs, 2, n, effTr);

            float peak = 0.0f;
            for (int i = 0; i < n; ++i) {
                const float effMix = bay.mixSmooth.next() * bay.activeSmooth.next();
                const float wL = lerp(slotDryL_[static_cast<size_t>(i)], sanitize(workL_[static_cast<size_t>(i)]), effMix);
                const float wR = lerp(slotDryR_[static_cast<size_t>(i)], sanitize(workR_[static_cast<size_t>(i)]), effMix);
                workL_[static_cast<size_t>(i)] = wL;
                workR_[static_cast<size_t>(i)] = wR;
                peak = std::max(peak, std::max(std::fabs(wL), std::fabs(wR)));
            }
            bay.lastLevel = clampf(peak, 0.0f, 1.0f);
        }
        cachedLatency_.store(runningLatency, std::memory_order_relaxed);

        const float dryDelaySamp = static_cast<float>(std::min(runningLatency, static_cast<int>(0.22 * sampleRate_)));
        for (int i = 0; i < n; ++i) {
            const float outGain = dbToGain(clampf(globals_.next(kGlobalOutputDb), -24.0f, 24.0f));
            const float globalMix = clampf(globals_.next(kGlobalMix), 0.0f, 1.0f);
            const float parallelSplit = clampf(globals_.next(kParallelSplit), 0.0f, 1.0f);

            // Delay dry path by exact sum of active slot latencies for phase-coherent parallel blend
            rackDryDelayL_.write(dryL_[static_cast<size_t>(i)]);
            rackDryDelayR_.write(dryR_[static_cast<size_t>(i)]);
            const float dryL = dryDelaySamp >= 1.0f ? rackDryDelayL_.readLinear(dryDelaySamp) : dryL_[static_cast<size_t>(i)];
            const float dryR = dryDelaySamp >= 1.0f ? rackDryDelayR_.readLinear(dryDelaySamp) : dryR_[static_cast<size_t>(i)];

            float wetL = sanitize(workL_[static_cast<size_t>(i)]);
            float wetR = sanitize(workR_[static_cast<size_t>(i)]);

            if (recycleCond_) {
                recycleCond_->safetyDelayL.write(recycleLast > 0.002f ? softLimit(wetL, 4.0f) : 0.0f);
                recycleCond_->safetyDelayR.write(recycleLast > 0.002f ? softLimit(wetR, 4.0f) : 0.0f);
            }

            if (parallelSplit > 0.01f) {
                const float dM = 0.5f * (dryL + dryR);
                const float dS = 0.5f * (dryL - dryR);
                const float wM = 0.5f * (wetL + wetR);
                const float wS = 0.5f * (wetL - wetR);
                const float m = lerp(wM, dM * 0.85f + wM * 0.35f, parallelSplit);
                const float s = lerp(wS, dS * 0.25f + wS * 1.15f, parallelSplit);
                wetL = m + s;
                wetR = m - s;
            }

            const float outL = softLimit(lerp(dryL, wetL * outGain, globalMix), 8.0f);
            const float outR = softLimit(lerp(dryR, wetR * outGain, globalMix), 8.0f);
            channels[0][offset + i] = outL;
            if (numChannels > 1) channels[1][offset + i] = outR;
            tr.addOutput(outL, outR);
        }

        MeterSnapshot nextMeters{};
        {
            ScopedTrySpinLock mLock(meterLock_);
            if (mLock.isLocked()) nextMeters = meters_;
        }
        for (int k = 0; k < kVizCurveSize; ++k) {
            const int slotIdx = clampi((k * kMaxRackSlots) / kVizCurveSize, 0, kMaxRackSlots - 1);
            const auto& bay = bays_[static_cast<size_t>(slotOrder_[static_cast<size_t>(slotIdx)])];
            nextMeters.vizCurve[static_cast<size_t>(k)] = bay.occupied ? (bay.bypassed ? 0.12f : clampf(0.18f + bay.lastLevel * 0.82f, 0.0f, 1.0f)) : 0.04f;
        }
        tr.finish(nextMeters, recycleLast * 12.0f, macroLast, recycleLast);
        {
            ScopedTrySpinLock mLock(meterLock_);
            if (mLock.isLocked()) meters_ = nextMeters;
        }

        offset += n;
    }
}

void ToyBoxRackProcessor::setParam(int index, float value) noexcept {
    globals_.set(index, value);
}

float ToyBoxRackProcessor::getParam(int index) const noexcept {
    return globals_.get(index);
}

MeterSnapshot ToyBoxRackProcessor::getMeters() const noexcept {
    ScopedSpinLock mLock(meterLock_);
    return meters_;
}

bool ToyBoxRackProcessor::addSlot(ToyId id) {
    if (id == ToyId::ToyBoxRack || static_cast<int>(id) < 0 || static_cast<int>(id) >= kNumIndividualToys) return false;
    bool isPrep = false;
    double sr = 48000.0;
    int blk = 512;
    uint64_t epoch = 0;
    {
        ScopedSpinLock lock(rackLock_);
        bool hasFree = false;
        for (int si = 0; si < kMaxRackSlots; ++si) {
            if (!bays_[static_cast<size_t>(slotOrder_[static_cast<size_t>(si)])].occupied) {
                hasFree = true;
                break;
            }
        }
        if (!hasFree) return false;
        isPrep = prepared_.load(std::memory_order_acquire);
        sr = sampleRate_;
        blk = maxBlockSize_;
        epoch = prepEpoch_;
    }

    // Allocate, initialize defaults, and prepare strictly OUTSIDE rackLock_ so audio tryLock never stalls
    auto fresh = createToyProcessor(id);
    if (!fresh) return false;
    const auto& meta = getToyMetadata(id);
    for (size_t pi = 0; pi < meta.params.size() && pi < kMaxParamsPerToy; ++pi) {
        fresh->setParam(static_cast<int>(pi), meta.params[pi].defaultVal);
    }
    if (isPrep) {
        fresh->prepare(sr, blk);
    }

    std::unique_ptr<ToyProcessor> retired;
    {
        ScopedSpinLock lock(rackLock_);
        for (int si = 0; si < kMaxRackSlots; ++si) {
            const int bayIdx = slotOrder_[static_cast<size_t>(si)];
            auto& bay = bays_[static_cast<size_t>(bayIdx)];
            if (!bay.occupied) {
                if (prepared_.load(std::memory_order_acquire) && prepEpoch_ != epoch) {
                    fresh->prepare(sampleRate_, maxBlockSize_);
                }
                const int ti = static_cast<int>(id);
                for (size_t pi = 0; pi < meta.params.size() && pi < kMaxParamsPerToy; ++pi) {
                    const float defVal = meta.params[pi].defaultVal;
                    bay.savedParams[static_cast<size_t>(ti)][pi] = defVal;
                    fresh->setParam(static_cast<int>(pi), defVal);
                }
                retired = std::move(bay.proc);
                bay.proc = std::move(fresh);
                bay.occupied = true;
                bay.activeId = id;
                bay.bypassed = false;
                bay.solo = false;
                bay.mix = 1.0f;
                bay.mixSmooth.prepare(sampleRate_, 10.0f);
                bay.mixSmooth.setCurrentAndTarget(1.0f);
                bay.activeSmooth.prepare(sampleRate_, 8.0f);
                bay.activeSmooth.setCurrentAndTarget(1.0f);
                cachedLatency_.store(computeTotalLatencyLocked(), std::memory_order_relaxed);
                return true;
            }
        }
    }
    return false;
}

bool ToyBoxRackProcessor::setSlotToy(int slotIndex, ToyId id) {
    if (id == ToyId::ToyBoxRack || static_cast<int>(id) < 0 || static_cast<int>(id) >= kNumIndividualToys) return false;
    std::array<float, kMaxParamsPerToy> saved{};
    bool isPrep = false;
    double sr = 48000.0;
    int blk = 512;
    uint64_t epoch = 0;
    {
        ScopedSpinLock lock(rackLock_);
        const int bayIdx = findBayForLogicalLocked(slotIndex);
        if (bayIdx < 0) return false;
        auto& bay = bays_[static_cast<size_t>(bayIdx)];
        if (bay.occupied && bay.activeId == id && bay.proc != nullptr) {
            if (prepared_.load(std::memory_order_acquire)) bay.proc->reset();
            cachedLatency_.store(computeTotalLatencyLocked(), std::memory_order_relaxed);
            return true;
        }
        saved = bay.savedParams[static_cast<size_t>(id)];
        isPrep = prepared_.load(std::memory_order_acquire);
        sr = sampleRate_;
        blk = maxBlockSize_;
        epoch = prepEpoch_;
    }

    // Allocate & prepare outside rackLock_
    auto fresh = createToyProcessor(id);
    if (!fresh) return false;
    const int np = fresh->getNumParams();
    for (int pi = 0; pi < np && pi < kMaxParamsPerToy; ++pi) {
        fresh->setParam(pi, saved[static_cast<size_t>(pi)]);
    }
    if (isPrep) {
        fresh->prepare(sr, blk);
    }

    std::unique_ptr<ToyProcessor> retired;
    {
        ScopedSpinLock lock(rackLock_);
        const int bayIdx = findBayForLogicalLocked(slotIndex);
        if (bayIdx < 0) return false;
        auto& bay = bays_[static_cast<size_t>(bayIdx)];
        if (prepared_.load(std::memory_order_acquire) && prepEpoch_ != epoch) {
            fresh->prepare(sampleRate_, maxBlockSize_);
        }
        const int ti = static_cast<int>(id);
        for (int pi = 0; pi < np && pi < kMaxParamsPerToy; ++pi) {
            fresh->setParam(pi, bay.savedParams[static_cast<size_t>(ti)][static_cast<size_t>(pi)]);
        }
        retired = std::move(bay.proc);
        bay.proc = std::move(fresh);
        bay.occupied = true;
        bay.activeId = id;
        cachedLatency_.store(computeTotalLatencyLocked(), std::memory_order_relaxed);
        return true;
    }
}

void ToyBoxRackProcessor::removeSlot(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= kMaxRackSlots) return;
    std::unique_ptr<ToyProcessor> retired;
    {
        ScopedSpinLock lock(rackLock_);
        const int removedBay = slotOrder_[static_cast<size_t>(slotIndex)];
        for (int i = slotIndex; i < kMaxRackSlots - 1; ++i) {
            slotOrder_[static_cast<size_t>(i)] = slotOrder_[static_cast<size_t>(i + 1)];
        }
        slotOrder_[static_cast<size_t>(kMaxRackSlots - 1)] = removedBay;
        auto& bay = bays_[static_cast<size_t>(removedBay)];
        retired = std::move(bay.proc);
        bay.occupied = false;
        bay.bypassed = false;
        bay.solo = false;
        bay.mix = 1.0f;
        bay.lastLevel = 0.0f;
        bay.activeSmooth.setCurrentAndTarget(0.0f);
        cachedLatency_.store(computeTotalLatencyLocked(), std::memory_order_relaxed);
    }
}

void ToyBoxRackProcessor::clearSlots() {
    std::array<std::unique_ptr<ToyProcessor>, kMaxRackSlots> retired{};
    {
        ScopedSpinLock lock(rackLock_);
        for (int i = 0; i < kMaxRackSlots; ++i) {
            slotOrder_[static_cast<size_t>(i)] = i;
            auto& bay = bays_[static_cast<size_t>(i)];
            retired[static_cast<size_t>(i)] = std::move(bay.proc);
            bay.occupied = false;
            bay.bypassed = false;
            bay.solo = false;
            bay.mix = 1.0f;
            bay.lastLevel = 0.0f;
            bay.activeSmooth.setCurrentAndTarget(0.0f);
        }
        cachedLatency_.store(0, std::memory_order_relaxed);
    }
}

bool ToyBoxRackProcessor::moveSlot(int fromIndex, int toIndex) {
    if (fromIndex < 0 || fromIndex >= kMaxRackSlots || toIndex < 0 || toIndex >= kMaxRackSlots) return false;
    if (fromIndex == toIndex) return true;
    ScopedSpinLock lock(rackLock_);
    const int bayFrom = slotOrder_[static_cast<size_t>(fromIndex)];
    const int bayTo = slotOrder_[static_cast<size_t>(toIndex)];
    if (!bays_[static_cast<size_t>(bayFrom)].occupied || !bays_[static_cast<size_t>(bayTo)].occupied) return false;
    std::swap(slotOrder_[static_cast<size_t>(fromIndex)], slotOrder_[static_cast<size_t>(toIndex)]);
    cachedLatency_.store(computeTotalLatencyLocked(), std::memory_order_relaxed);
    return true;
}

void ToyBoxRackProcessor::setSlotBypass(int slotIndex, bool bypassed) noexcept {
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    if (bayIdx >= 0) {
        bays_[static_cast<size_t>(bayIdx)].bypassed = bypassed;
        cachedLatency_.store(computeTotalLatencyLocked(), std::memory_order_relaxed);
    }
}

void ToyBoxRackProcessor::setSlotSolo(int slotIndex, bool solo) noexcept {
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    if (bayIdx >= 0) {
        bays_[static_cast<size_t>(bayIdx)].solo = solo;
        cachedLatency_.store(computeTotalLatencyLocked(), std::memory_order_relaxed);
    }
}

void ToyBoxRackProcessor::setSlotMix(int slotIndex, float mix01) noexcept {
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    if (bayIdx >= 0) bays_[static_cast<size_t>(bayIdx)].mix = clampf(mix01, 0.0f, 1.0f);
}

void ToyBoxRackProcessor::setSlotParam(int slotIndex, int paramIndex, float value) noexcept {
    if (paramIndex < 0 || paramIndex >= kMaxParamsPerToy) return;
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    if (bayIdx < 0) return;
    auto& bay = bays_[static_cast<size_t>(bayIdx)];
    const int ti = static_cast<int>(bay.activeId);
    if (ti < 0 || ti >= kNumIndividualToys) return;
    bay.savedParams[static_cast<size_t>(ti)][static_cast<size_t>(paramIndex)] = value;
    if (auto* proc = bay.proc.get()) {
        proc->setParam(paramIndex, value);
        cachedLatency_.store(computeTotalLatencyLocked(), std::memory_order_relaxed);
    }
}

int ToyBoxRackProcessor::getSlotCount() const noexcept {
    ScopedSpinLock lock(rackLock_);
    int c = 0;
    for (int si = 0; si < kMaxRackSlots; ++si) {
        if (bays_[static_cast<size_t>(slotOrder_[static_cast<size_t>(si)])].occupied) ++c;
    }
    return c;
}

bool ToyBoxRackProcessor::isSlotOccupied(int slotIndex) const noexcept {
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    return bayIdx >= 0 && bays_[static_cast<size_t>(bayIdx)].occupied;
}

ToyId ToyBoxRackProcessor::getSlotToyId(int slotIndex) const noexcept {
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    return bayIdx >= 0 ? bays_[static_cast<size_t>(bayIdx)].activeId : ToyId::Guillotine;
}

bool ToyBoxRackProcessor::isSlotBypassed(int slotIndex) const noexcept {
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    return bayIdx >= 0 && bays_[static_cast<size_t>(bayIdx)].bypassed;
}

bool ToyBoxRackProcessor::isSlotSolo(int slotIndex) const noexcept {
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    return bayIdx >= 0 && bays_[static_cast<size_t>(bayIdx)].solo;
}

float ToyBoxRackProcessor::getSlotMix(int slotIndex) const noexcept {
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    return bayIdx >= 0 ? bays_[static_cast<size_t>(bayIdx)].mix : 1.0f;
}

float ToyBoxRackProcessor::getSlotParam(int slotIndex, int paramIndex) const noexcept {
    if (paramIndex < 0 || paramIndex >= kMaxParamsPerToy) return 0.0f;
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    if (bayIdx < 0) return 0.0f;
    const auto& bay = bays_[static_cast<size_t>(bayIdx)];
    const int ti = static_cast<int>(bay.activeId);
    if (ti < 0 || ti >= kNumIndividualToys) return 0.0f;
    return bay.savedParams[static_cast<size_t>(ti)][static_cast<size_t>(paramIndex)];
}

float ToyBoxRackProcessor::getSlotLevel(int slotIndex) const noexcept {
    ScopedSpinLock lock(rackLock_);
    const int bayIdx = findBayForLogicalLocked(slotIndex);
    return bayIdx >= 0 ? bays_[static_cast<size_t>(bayIdx)].lastLevel : 0.0f;
}

// 30 curated multi-effect chain presets
const std::vector<RackPresetSpec>& ToyBoxRackProcessor::getRackPresets() {
    static const std::vector<RackPresetSpec> kPresets = {
        {"Vocal Throw Dub", "Vocals", 0.72f, 0.25f, 220.0f, 5200.0f, 0.0f, 0.5f, 0.3f, {
            {ToyId::PocketGlow, {3.8f, 0.7f, 0.0f, 0.0f, 0.45f, 1.0f}},
            {ToyId::KlangQ, {-1.5f, 1.5f, 4.0f, 4.5f, 2.0f, 0.0f, 0.0f, 0.5f}},
            {ToyId::EchoKid, {2.0f, 375.0f, 1.0f, 7.0f, 0.55f, 2.0f, 0.1f, 0.0f, 0.35f, 240.0f, 6500.0f, 0.85f, 0.3f, 0.38f, 0.65f, 0.0f}},
            {ToyId::UltraPlate, {1.0f, 0.0f, 2.6f, 35.0f, 0.8f, 0.35f, 0.35f, 220.0f, 0.25f, 1.0f, 0.28f, 0.3f, 0.15f, 0.0f, 0.0f, 4.0f}}
        }},
        {"Crushed Drum Room", "Drums", 0.65f, 0.0f, 120.0f, 6500.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::GremlinDeluxe, {7.5f, 6.2f, 1.0f, 3.5f, 0.85f, 95.0f, 0.28f}},
            {ToyId::Guillotine, {2.0f, 5.5f, 0.0f, 40.0f, 1.0f, 0.1f, 14000.0f, 0.0f, 0.0f, 1.0f, 0.7f, 0.2f, -0.45f, 1.0f}},
            {ToyId::PocketPlate, {1.3f, 160.0f, 1.0f, 0.28f, 0.0f, 0.15f, 0.0f, 4.0f}}
        }},
        {"Cosmic Bloom Guitar", "Ambient", 0.85f, 0.42f, 200.0f, 8200.0f, 0.0f, 0.5f, 0.4f, {
            {ToyId::GlowTube, {3.5f, 0.0f, 1.0f, 2.0f, 0.0f, 0.0f, 0.8f, 0.4f, 0.35f}},
            {ToyId::PrismGrain, {1200.0f, 210.0f, 260.0f, 0.52f, 1.0f, 0.25f, 240.0f, 11000.0f, 0.45f, 5.0f, 0.85f}},
            {ToyId::NebulaBlender, {1.0f, 4.5f, 0.3f, 0.2f, 0.55f, 0.0f, 0.55f, 0.0f, 0.65f, 0.0f, 0.0f, 7.0f}}
        }},
        {"Micro-Pitch Crystal Shimmer", "Ambient", 0.9f, 0.52f, 280.0f, 10500.0f, 12.0f, 0.5f, 0.55f, {
            {ToyId::WideShift, {2.0f, 0.55f, 220.0f, 0.6f, 0.75f, 0.8f}},
            {ToyId::PrismGrain, {1200.0f, 175.0f, 180.0f, 0.55f, 1.0f, 0.15f, 220.0f, 12500.0f, 0.55f, 2.0f, 0.9f}},
            {ToyId::UltraPlate, {4.0f, 2.0f, 5.5f, 42.0f, 1.1f, 0.55f, 0.1f, 240.0f, 0.45f, 1.0f, 0.5f, 0.6f, 0.55f, 0.0f, 0.0f, 4.0f}}
        }},
        {"Analog Synth Motion", "Synth", 0.88f, 0.0f, 120.0f, 7000.0f, 0.0f, 0.5f, 0.25f, {
            {ToyId::FreakFilter1, {0.0f, 1.0f, 680.0f, 0.62f, 0.4f, 1.0f, 2.0f, 1.0f, 5.0f, 0.72f, 0.0f, 0.95f, 0.0f, 0.45f}},
            {ToyId::PhaseQueen, {3.0f, 920.0f, 0.68f, 0.0f, 0.55f, 1.0f, 8.0f, 0.75f, 0.25f, 0.65f, 0.55f, 1.0f, 110.0f}},
            {ToyId::PanBox, {0.0f, 0.85f, 1.8f, 1.0f, 7.0f, 2.0f, 0.2f, 0.3f, 0.1f, 0.6f, 140.0f}},
            {ToyId::EchoKid, {1.0f, 250.0f, 1.0f, 5.0f, 0.48f, 4.0f, 0.2f, 0.0f, 0.35f, 140.0f, 6200.0f, 0.9f, 0.35f, 0.35f, 0.35f, 0.0f}}
        }},
        {"Lo-Fi Tape Cassette", "Creative", 0.92f, 0.0f, 120.0f, 5000.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::Guillotine, {0.0f, 5.2f, 0.0f, 110.0f, 0.0f, -0.35f, 7200.0f, 1.0f, 0.0f, 1.0f, 0.85f, 0.0f, 0.0f, 1.0f}},
            {ToyId::TimeWarp93, {180.0f, 210.0f, 2.0f, 0.45f, 0.38f, 1.0f, 1.15f, 0.48f, 4100.0f, 0.0f, 0.42f, 0.0f, 0.55f}},
            {ToyId::TremoloBox, {0.32f, 3.2f, 1.0f, 5.0f, 0.45f, 0.15f, 1.0f, 0.0f, 0.0f, 0.0f, 0.35f, 0.5f, 0.4f}}
        }},
        {"Lead Vocal Gloss", "Vocals", 0.8f, 0.0f, 120.0f, 8000.0f, 0.0f, 0.5f, 0.2f, {
            {ToyId::KlangQ, {-1.0f, 1.5f, 3.0f, 5.5f, 2.2f, 0.0f, 3.0f, 0.65f}},
            {ToyId::WideShift, {0.0f, 0.38f, 260.0f, 0.35f, 0.45f, 0.85f}},
            {ToyId::PocketPlate, {1.8f, 210.0f, 1.0f, 0.26f, 1.0f, 0.45f, 0.0f, 4.0f}}
        }},
        {"Robot Choir Harmonies", "Vocals", 0.88f, 0.18f, 200.0f, 7800.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::AlterKid, {0.0f, 2.5f, 0.0f, 2.0f, 3.5f, 0.82f, 1.0f, 2.0f, 0.58f}},
            {ToyId::WideShift, {2.0f, 0.65f, 180.0f, 0.6f, 0.8f, 0.75f}},
            {ToyId::UltraPlate, {4.0f, 1.0f, 3.4f, 28.0f, 0.9f, 0.45f, 0.2f, 200.0f, 0.3f, 1.0f, 0.38f, 0.4f, 0.25f, 0.0f, 0.0f, 4.0f}}
        }},
        {"Infinite Dub Tank", "Dub", 0.82f, 0.74f, 260.0f, 3800.0f, 0.0f, 0.5f, 0.35f, {
            {ToyId::GlowTube, {6.5f, 0.0f, 2.5f, -3.0f, 1.0f, 0.0f, 0.9f, 0.6f, 0.65f}},
            {ToyId::EchoKid, {2.0f, 375.0f, 1.0f, 7.0f, 0.68f, 3.0f, 0.25f, 0.0f, 0.55f, 220.0f, 3800.0f, 0.95f, 0.5f, 0.55f, 0.25f, -0.45f}},
            {ToyId::NebulaBlender, {0.0f, 1.4f, 0.15f, -0.45f, 0.4f, 0.0f, 0.35f, 0.0f, 0.5f, 0.0f, 0.0f, 7.0f}}
        }},
        {"Slammed Parallel Bass", "Bass", 0.68f, 0.0f, 120.0f, 6000.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::Guillotine, {3.0f, 6.8f, 0.0f, 110.0f, 1.0f, -0.15f, 6800.0f, 0.0f, 0.0f, 1.0f, 0.85f, 0.0f, 0.3f, 2.0f}},
            {ToyId::Gremlin, {6.2f, 4.5f, 0.55f, 0.75f, 1.0f}},
            {ToyId::KlangQ, {4.5f, 2.0f, 1.0f, 1.5f, 2.8f, 0.0f, 0.0f, 0.2f}}
        }},
        {"Acid Vowel Morph", "Synth", 0.9f, 0.22f, 180.0f, 8500.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::FreakFilter2, {520.0f, 0.72f, 1.0f, 1450.0f, 0.68f, 1.0f, 1.0f, 0.0f, 1.6f, 1.0f, 5.0f, 0.8f, -0.7f, 0.5f, 0.95f, 0.88f, 0.28f}},
            {ToyId::Guillotine, {4.0f, 4.8f, 0.0f, 65.0f, 0.0f, 0.2f, 11000.0f, 0.0f, 0.0f, 1.0f, 0.6f, 0.0f, 0.0f, 1.0f}},
            {ToyId::EchoKidJr, {2.0f, 250.0f, 1.0f, 4.0f, 0.45f, 0.45f, 2.0f, 0.5f, 0.35f, 0.4f, 0.0f}}
        }},
        {"Harmonic Amp Tremverb", "Guitar", 0.9f, 0.0f, 120.0f, 6500.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::GlowTube, {4.2f, 0.0f, 2.0f, 1.5f, 0.0f, 0.0f, 0.75f, 0.55f, 0.5f}},
            {ToyId::TremoloBox, {0.78f, 4.8f, 1.0f, 6.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.25f, 0.0f, 0.3f, 0.92f, 0.65f}},
            {ToyId::UltraPlate, {0.0f, 0.0f, 2.4f, 18.0f, 0.6f, 0.35f, 0.0f, 120.0f, -0.15f, 0.85f, 0.35f, 0.2f, 0.0f, 0.0f, 0.0f, 4.0f}}
        }},
        {"Reverse Ghost Vox", "Ambient", 0.85f, 0.32f, 240.0f, 7500.0f, 0.0f, 0.5f, 0.5f, {
            {ToyId::NebulaBlender, {0.33f, 2.8f, 0.35f, -0.1f, 0.45f, 0.0f, 0.62f, 0.0f, 0.75f, 0.0f, 0.0f, 7.0f}},
            {ToyId::PrismGrain, {0.0f, 260.0f, 160.0f, 0.45f, 1.0f, 0.4f, 260.0f, 8200.0f, 0.42f, 1.0f, 0.75f}}
        }},
        {"Barberpole Jetstream", "Modulation", 0.88f, 0.2f, 160.0f, 9500.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::PhaseQueen, {5.0f, 760.0f, 0.82f, 0.0f, 0.42f, 1.0f, 11.0f, 0.85f, 0.35f, 0.8f, 0.78f, 1.0f, 120.0f}},
            {ToyId::PanBox, {0.0f, 0.9f, 0.8f, 1.0f, 9.0f, 0.0f, 0.0f, 0.0f, 0.1f, 0.72f, 150.0f}}
        }},
        {"Mix Bus Glue & Air", "Mix Bus", 0.75f, 0.0f, 120.0f, 12000.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::PocketGlow, {2.2f, 0.55f, 0.0f, 0.0f, 0.55f, 1.0f}},
            {ToyId::KlangQ, {2.0f, 0.5f, 2.0f, 3.8f, 1.8f, 0.0f, 3.0f, 0.7f}},
            {ToyId::WideShift, {0.0f, 0.18f, 450.0f, 0.25f, 0.3f, 0.95f}}
        }},
        {"Breakbeat Chopper", "Drums", 0.88f, 0.15f, 180.0f, 7200.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::GremlinDeluxe, {6.5f, 5.0f, 1.0f, 2.0f, 0.75f, 110.0f, 0.0f}},
            {ToyId::TremoloBox, {0.92f, 8.0f, 1.0f, 2.0f, 0.35f, 0.0f, 3.0f, 4.0f, 0.0f, 0.0f, 0.25f, 0.0f, 0.3f}},
            {ToyId::FreakFilter1, {0.0f, 1.0f, 1200.0f, 0.58f, 0.35f, 5.0f, 4.0f, 1.0f, 4.0f, 0.65f, 1.0f, 0.7f, 1.0f, 0.5f}}
        }},
        {"Clock-Divided 8x Lo-Fi", "Creative", 0.86f, 0.38f, 180.0f, 3600.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::TimeWarp93, {160.0f, 240.0f, 3.0f, 0.55f, 0.58f, 1.0f, 0.85f, 0.55f, 2900.0f, 0.0f, 0.55f, 0.25f, 0.65f}},
            {ToyId::PocketGlow, {4.5f, 0.65f, 1.0f, 1.0f, 0.15f, 1.0f}}
        }},
        {"Stereo Synth Choir", "Synth", 0.85f, 0.0f, 120.0f, 8500.0f, 0.0f, 0.5f, 0.35f, {
            {ToyId::PocketShift, {2.0f, 0.68f, 0.65f, 0.0f}},
            {ToyId::PhaseQueen, {2.0f, 1100.0f, 0.45f, 0.0f, 0.35f, 1.0f, 12.0f, 0.65f, 0.15f, 0.9f, 0.48f, 0.0f, 120.0f}},
            {ToyId::UltraPlate, {1.0f, 2.0f, 3.8f, 30.0f, 0.95f, 0.48f, 0.0f, 180.0f, 0.35f, 1.0f, 0.42f, 0.35f, 0.18f, 0.0f, 0.0f, 4.0f}}
        }},
        {"Slapback Rockabilly", "Guitar", 0.78f, 0.0f, 120.0f, 6500.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::Guillotine, {1.0f, 4.2f, 0.0f, 65.0f, 0.0f, 0.25f, 12500.0f, 0.0f, 0.0f, 1.0f, 0.75f, 0.0f, -0.25f, 1.0f}},
            {ToyId::EchoKidJr, {1.0f, 112.0f, 0.0f, 2.0f, 0.18f, 0.55f, 1.0f, 0.35f, 0.42f, 0.0f, 0.0f}},
            {ToyId::PocketPlate, {1.1f, 180.0f, 0.0f, 0.22f, 0.0f, 0.1f, 0.0f, 4.0f}}
        }},
        {"Shimmer Drone Pad", "Ambient", 0.92f, 0.68f, 180.0f, 9200.0f, 0.0f, 0.5f, 0.4f, {
            {ToyId::NebulaBlender, {1.0f, 7.5f, 0.18f, 0.35f, 0.5f, 0.0f, 0.75f, 1.0f, 0.8f, 0.0f, 0.0f, 7.0f}},
            {ToyId::UltraPlate, {1.0f, 0.0f, 9.0f, 45.0f, 0.55f, 0.6f, 0.0f, 210.0f, 0.4f, 1.0f, 0.52f, 0.5f, 0.48f, 0.0f, 0.0f, 4.0f}}
        }},
        {"Dark Industrial Grit", "Creative", 0.82f, 0.44f, 160.0f, 4500.0f, -5.0f, 0.5f, 0.0f, {
            {ToyId::Guillotine, {4.0f, 7.2f, 1.0f, 55.0f, 1.0f, -0.25f, 6500.0f, 1.0f, -2.0f, 1.0f, 0.9f, 0.0f, 0.6f, 2.0f}},
            {ToyId::GremlinDeluxe, {8.2f, 7.5f, 0.0f, 4.8f, 0.8f, 80.0f, 0.35f}},
            {ToyId::PocketTap, {195.0f, 0.55f, 0.25f, 2.0f, 0.0f, 0.35f, 0.0f, 0.55f}}
        }},
        {"Dream Pop Tine EP", "Keys", 0.82f, 0.18f, 180.0f, 8500.0f, 0.0f, 0.5f, 0.25f, {
            {ToyId::PanBox, {0.0f, 0.68f, 1.2f, 1.0f, 7.0f, 0.0f, 0.0f, 0.0f, 0.15f, 0.48f, 160.0f}},
            {ToyId::WideShift, {1.0f, 0.42f, 180.0f, 0.5f, 0.55f, 0.85f}},
            {ToyId::EchoKid, {0.0f, 410.0f, 1.0f, 8.0f, 0.42f, 11.0f, 0.0f, 0.0f, 0.25f, 150.0f, 7200.0f, 0.95f, 0.45f, 0.34f, 0.4f, 0.32f}}
        }},
        {"Telephone Radio Intro", "Creative", 0.9f, 0.0f, 120.0f, 6500.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::KlangQ, {-14.0f, 8.5f, 2.0f, -12.0f, 6.5f, 0.0f, 0.0f, 0.0f}},
            {ToyId::EchoKid, {0.0f, 180.0f, 0.0f, 5.0f, 0.28f, 9.0f, 0.0f, 0.0f, 0.65f, 520.0f, 2900.0f, 0.1f, 0.15f, 0.35f, 0.0f, 0.0f}}
        }},
        {"Octave Down Sub-Vox", "Vocals", 0.82f, 0.0f, 120.0f, 6500.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::AlterKid, {-12.0f, -7.0f, 0.0f, 0.0f, 3.0f, 0.52f, 0.0f, 0.0f, 0.0f}},
            {ToyId::Guillotine, {2.0f, 4.0f, 0.0f, 45.0f, 1.0f, -0.1f, 8500.0f, 0.0f, 0.0f, 1.0f, 0.65f, 0.0f, 0.0f, 1.0f}},
            {ToyId::WideShift, {2.0f, 0.45f, 220.0f, 0.45f, 0.55f, 0.9f}}
        }},
        {"Swarm Gate Snare", "Drums", 0.78f, 0.0f, 120.0f, 7500.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::Gremlin, {6.0f, 4.0f, 0.55f, 0.5f, 1.0f}},
            {ToyId::NebulaBlender, {0.0f, 0.45f, 0.22f, 0.18f, 0.28f, 0.0f, 0.52f, 0.0f, 0.45f, 0.0f, 0.0f, 7.0f}}
        }},
        {"Radio Air Polish", "Mix Bus", 0.7f, 0.0f, 120.0f, 12000.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::KlangQ, {2.5f, -1.0f, 1.0f, 5.2f, 1.2f, 0.0f, 3.0f, 0.85f}},
            {ToyId::PocketGlow, {1.8f, 0.35f, 0.0f, 0.0f, 0.65f, 1.0f}}
        }},
        // 4 New Studio Pro Chains (27..30)
        {"Mastering Tape & Air", "Mix Bus", 0.85f, 0.0f, 120.0f, 14000.0f, 0.0f, 0.5f, 0.15f, {
            {ToyId::Guillotine, {0.0f, 1.6f, 0.0f, 24.0f, 0.0f, 0.05f, 20000.0f, 0.0f, 0.0f, 1.0f, 0.42f, 0.0f, -0.2f, 2.0f}},
            {ToyId::KlangQ, {1.2f, -0.5f, 2.0f, 2.8f, 1.1f, 0.0f, 3.0f, 0.75f}},
            {ToyId::PocketGlow, {1.4f, 0.28f, 0.0f, 0.0f, 0.55f, 1.0f}}
        }},
        {"Parallel Vocal Doubler", "Vocals", 0.72f, 0.0f, 180.0f, 9500.0f, 0.0f, 0.5f, 0.65f, {
            {ToyId::AlterKid, {0.0f, 1.8f, 0.0f, 0.0f, 1.8f, 0.65f, 0.0f, 0.0f, 0.0f}},
            {ToyId::WideShift, {1.0f, 0.68f, 210.0f, 0.48f, 0.62f, 0.92f}},
            {ToyId::KlangQ, {-2.0f, 1.8f, 3.0f, 4.2f, 1.5f, 0.0f, 2.0f, 0.65f}}
        }},
        {"Acid Techno Filter Line", "Synth", 0.94f, 0.34f, 160.0f, 6800.0f, 0.0f, 0.5f, 0.0f, {
            {ToyId::FreakFilter1, {0.0f, 2.0f, 520.0f, 0.78f, 0.65f, 1.0f, 4.0f, 1.0f, 2.0f, 0.85f, 6.0f, 1.0f, 1.0f, 0.35f}},
            {ToyId::Guillotine, {4.0f, 5.8f, 0.0f, 60.0f, 1.0f, 0.15f, 9800.0f, 0.0f, -1.0f, 1.0f, 0.78f, 0.0f, 0.25f, 2.0f}},
            {ToyId::EchoKid, {3.0f, 375.0f, 1.0f, 5.0f, 0.56f, 4.0f, 0.32f, 0.0f, 0.45f, 180.0f, 5200.0f, 0.9f, 0.28f, 0.38f, 0.55f, 0.0f}}
        }},
        {"Cinematic Shimmer Wash", "Ambient", 0.95f, 0.58f, 220.0f, 10800.0f, 12.0f, 0.5f, 0.6f, {
            {ToyId::EchoKid, {2.0f, 500.0f, 1.0f, 8.0f, 0.62f, 11.0f, 0.15f, 0.0f, 0.2f, 180.0f, 8800.0f, 1.0f, 0.42f, 0.45f, 0.3f, 0.75f}},
            {ToyId::NebulaBlender, {1.0f, 6.2f, 0.22f, 0.48f, 0.48f, 0.0f, 0.68f, 0.0f, 0.78f, 0.0f, 0.0f, 7.0f}},
            {ToyId::UltraPlate, {4.0f, 2.0f, 8.5f, 55.0f, 0.65f, 0.52f, 0.18f, 200.0f, 0.45f, 1.0f, 0.55f, 0.62f, 0.58f, 0.0f, 0.0f, 4.0f}}
        }}
    };
    return kPresets;
}

void ToyBoxRackProcessor::loadRackPreset(int presetIndex) {
    const auto& presets = getRackPresets();
    if (presetIndex < 0 || presetIndex >= static_cast<int>(presets.size())) return;
    const auto& rp = presets[static_cast<size_t>(presetIndex)];
    globals_.set(kGlobalMix, rp.globalMix);
    globals_.set(kRecycle, rp.recycle);
    globals_.set(kRecycleLowCut, rp.recycleLowCut);
    globals_.set(kRecycleHighCut, rp.recycleHighCut);
    globals_.set(kRecyclePitchShift, rp.recycleShift);
    globals_.set(kMacroMorph, rp.macro);
    globals_.set(kParallelSplit, rp.parallelSplit);

    clearSlots();
    for (const auto& [tid, vals] : rp.slots) {
        const int idx = getSlotCount();
        if (!addSlot(tid)) break;
        for (size_t pi = 0; pi < vals.size() && pi < kMaxParamsPerToy; ++pi) {
            setSlotParam(idx, static_cast<int>(pi), vals[pi]);
        }
    }
}

std::string ToyBoxRackProcessor::getStateJson() const {
    ScopedSpinLock lock(rackLock_);
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);
    oss << "{\"globals\":[";
    for (int i = 0; i < kNumGlobalParams; ++i) {
        if (i) oss << ",";
        oss << globals_.get(i);
    }
    oss << "],\"slots\":[";
    bool first = true;
    for (int si = 0; si < kMaxRackSlots; ++si) {
        const auto& bay = bays_[static_cast<size_t>(slotOrder_[static_cast<size_t>(si)])];
        if (!bay.occupied) continue;
        if (!first) oss << ",";
        first = false;
        const auto& meta = getToyMetadata(bay.activeId);
        oss << "{\"toy\":\"" << meta.slug << "\",\"bypass\":" << (bay.bypassed ? "true" : "false")
            << ",\"solo\":" << (bay.solo ? "true" : "false")
            << ",\"mix\":" << bay.mix << ",\"params\":[";
        const int ti = static_cast<int>(bay.activeId);
        for (size_t pi = 0; pi < meta.params.size() && pi < kMaxParamsPerToy; ++pi) {
            if (pi) oss << ",";
            oss << bay.savedParams[static_cast<size_t>(ti)][pi];
        }
        oss << "]}";
    }
    oss << "]}";
    return oss.str();
}

namespace {
void skipWs(const std::string& s, size_t& i) {
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
}
bool parseNumber(const std::string& s, size_t& i, float& out) {
    skipWs(s, i);
    const char* start = s.c_str() + i;
    char* end = nullptr;
    out = std::strtof(start, &end);
    if (end == start) return false;
    i = static_cast<size_t>(end - s.c_str());
    return true;
}
bool parseString(const std::string& s, size_t& i, std::string& out) {
    skipWs(s, i);
    if (i >= s.size() || s[i] != '"') return false;
    ++i;
    out.clear();
    while (i < s.size() && s[i] != '"') {
        if (s[i] == '\\' && i + 1 < s.size()) ++i;
        out.push_back(s[i++]);
    }
    if (i < s.size() && s[i] == '"') ++i;
    return true;
}
} // namespace

bool ToyBoxRackProcessor::setStateJson(const std::string& json) {
    if (json.empty()) return false;
    auto gPos = json.find("\"globals\"");
    if (gPos != std::string::npos) {
        size_t i = json.find('[', gPos);
        if (i != std::string::npos) {
            ++i;
            int gi = 0;
            while (i < json.size() && gi < kNumGlobalParams) {
                skipWs(json, i);
                if (json[i] == ']') break;
                float val = 0.0f;
                if (parseNumber(json, i, val)) globals_.set(gi++, val);
                skipWs(json, i);
                if (i < json.size() && json[i] == ',') ++i;
            }
        }
    }

    auto sPos = json.find("\"slots\"");
    if (sPos == std::string::npos) return false;
    size_t i = json.find('[', sPos);
    if (i == std::string::npos) return false;
    ++i;

    clearSlots();
    while (i < json.size() && getSlotCount() < kMaxRackSlots) {
        size_t objStart = json.find('{', i);
        size_t arrEnd = json.find(']', i);
        if (objStart == std::string::npos || (arrEnd != std::string::npos && arrEnd < objStart)) break;
        size_t objEnd = json.find('}', objStart);
        if (objEnd == std::string::npos) break;
        const std::string obj = json.substr(objStart, objEnd - objStart + 1);
        i = objEnd + 1;

        std::string slug;
        auto tPos = obj.find("\"toy\"");
        if (tPos != std::string::npos) {
            size_t c = obj.find(':', tPos);
            if (c != std::string::npos) { ++c; parseString(obj, c, slug); }
        }
        ToyId tid = ToyId::Guillotine;
        if (!findToyBySlug(slug.c_str(), tid) || tid == ToyId::ToyBoxRack) continue;
        const int slotIdx = getSlotCount();
        if (!addSlot(tid)) break;

        auto bPos = obj.find("\"bypass\"");
        if (bPos != std::string::npos && obj.find("true", bPos) < obj.find(',', bPos)) {
            setSlotBypass(slotIdx, true);
        }
        auto soPos = obj.find("\"solo\"");
        if (soPos != std::string::npos && obj.find("true", soPos) < obj.find(',', soPos)) {
            setSlotSolo(slotIdx, true);
        }
        auto mPos = obj.find("\"mix\"");
        if (mPos != std::string::npos) {
            size_t c = obj.find(':', mPos);
            float mv = 1.0f;
            if (c != std::string::npos && parseNumber(obj, ++c, mv)) setSlotMix(slotIdx, mv);
        }
        auto pPos = obj.find("\"params\"");
        if (pPos != std::string::npos) {
            size_t pi = obj.find('[', pPos);
            if (pi != std::string::npos) {
                ++pi;
                int k = 0;
                while (pi < obj.size() && k < kMaxParamsPerToy) {
                    skipWs(obj, pi);
                    if (obj[pi] == ']') break;
                    float pv = 0.0f;
                    if (parseNumber(obj, pi, pv)) setSlotParam(slotIdx, k++, pv);
                    skipWs(obj, pi);
                    if (pi < obj.size() && obj[pi] == ',') ++pi;
                }
            }
        }
    }
    return true;
}

namespace internal {
std::unique_ptr<ToyProcessor> createToyBoxRack() {
    return std::make_unique<ToyBoxRackProcessor>();
}
} // namespace internal

} // namespace toys
