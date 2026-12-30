#include "ToyFactories.h"
#include "toys/DspPrimitives.h"

#include <array>
#include <cmath>

namespace toys::internal {
using namespace toys::dsp;

namespace {

// -----------------------------------------------------------------------------
// 11. UltraPlate (5 electromechanical plate tanks)
// Params: 0 Model (0..4), 1 Preamp (0=Tube,1=SolidState,2=Clean),
//         2 DecaySec (0.5..30), 3 PreDelayMs (0..250), 4 ModRate (0.1..5),
//         5 ModAmount (0..1), 6 AutoDecay (0..1), 7 LowCutHz (20..600),
//         8 Tilt (-1..1), 9 Width (0..1), 10 Mix (0..1),
//         11 DispersionChirp (0..1) [X-MOD], 12 TransducerShimmer (0..1) [X-MOD],
//         13 Freeze (bool) [X-MOD], 14 PreDelaySync (bool), 15 PreDelayDiv (0..14)
// -----------------------------------------------------------------------------
class UltraPlateProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 16;
    UltraPlateProcessor() {
        params_.initDefaults({0.0f, 0.0f, 2.8f, 24.0f, 0.75f, 0.35f, 0.0f, 110.0f, 0.1f, 0.9f, 0.34f, 0.35f, 0.12f, 0.0f, 0.0f, 4.0f});
    }
    ToyId getId() const noexcept override { return ToyId::UltraPlate; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        preL_.prepare(sr_, 2.05f);
        preR_.prepare(sr_, 2.05f);
        preDelayMsSmooth_.prepare(sr_, 20.0f);
        tank_.prepare(sr_, 1.05f);
        shimmer_.prepare(sr_, 0.45f);
        for (int ch = 0; ch < 2; ++ch) {
            tiltL_[ch].prepare(sr_);
            tiltH_[ch].prepare(sr_);
        }
        autoEnv_.prepare(sr_, 5.0f, 320.0f);
        params_.prepare(sr_, 14.0f);
        reset();
    }

    void reset() noexcept override {
        preL_.reset();
        preR_.reset();
        preDelayMsSmooth_.setCurrentAndTarget(0.0f);
        preDelayPrimed_ = false;
        tank_.reset();
        shimmer_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            tiltL_[ch].reset();
            tiltH_[ch].reset();
            preAdaa_[ch].reset();
        }
        autoEnv_.reset();
        params_.snapToTargets();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        const int model = clampi(static_cast<int>(std::round(params_.get(0))), 0, 4);
        const int preamp = clampi(static_cast<int>(std::round(params_.get(1))), 0, 2);
        const bool freeze = params_.get(13) >= 0.5f;
        const bool pdSync = params_.get(14) >= 0.5f;
        const int pdDiv = clampi(static_cast<int>(std::round(params_.get(15))), 0, kNumPreDelayDivisions - 1);
        const float syncedMs = preDelayDivisionToMs(pdDiv, trInfo.bpm);

        // Model damping/scale/dispersion voicing: Steel, GoldFoil, StudioBright, CompactDark, ModernWide
        static constexpr std::array<float, 5> kDampHz = {7800.0f, 11500.0f, 6200.0f, 5200.0f, 13200.0f};
        static constexpr std::array<float, 5> kDispBase = {0.45f, 0.25f, 0.65f, 0.72f, 0.52f};
        static constexpr std::array<float, 5> kSizeScale = {1.05f, 0.78f, 1.14f, 0.94f, 1.22f};
        tank_.setSizeScale(kSizeScale[static_cast<size_t>(model)]);

        float lastDuck = 0.0f;
        float baseDecay01Last = 0.5f;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            // External sidechain support for Auto-Decay
            const float scL = trInfo.sidechainL ? sanitize(trInfo.sidechainL[i]) : inL;
            const float scR = trInfo.sidechainR ? sanitize(trInfo.sidechainR[i]) : (trInfo.sidechainL ? scL : inR);

            const float decaySec = clampf(params_.next(2), 0.5f, 30.0f);
            const float rawFreeMs = clampf(params_.next(3), 0.0f, 250.0f);
            const float modRate = clampf(params_.next(4), 0.1f, 5.0f);
            const float modAmt = clampf(params_.next(5), 0.0f, 1.0f);
            const float autoDecay = clampf(params_.next(6), 0.0f, 1.0f);
            const float lowCutHz = clampf(params_.next(7), 20.0f, 600.0f);
            const float tilt = clampf(params_.next(8), -1.0f, 1.0f);
            const float width = clampf(params_.next(9), 0.0f, 1.0f);
            const float mix = clampf(params_.next(10), 0.0f, 1.0f);
            const float chirp = clampf(params_.next(11), 0.0f, 1.0f);
            const float shimmerAmt = clampf(params_.next(12), 0.0f, 1.0f);
            (void)params_.next(14);
            (void)params_.next(15);

            const float targetPreMs = pdSync ? syncedMs : rawFreeMs;
            if (!preDelayPrimed_) {
                preDelayMsSmooth_.setCurrentAndTarget(targetPreMs);
                preDelayPrimed_ = true;
            } else {
                preDelayMsSmooth_.setTarget(targetPreMs);
            }
            const float effPreMs = preDelayMsSmooth_.next();

            const float baseDecay01 = clampf((std::log(decaySec) - std::log(0.5f)) / (std::log(30.0f) - std::log(0.5f)), 0.0f, 1.0f);
            baseDecay01Last = baseDecay01;
            const float preSamp = std::max(1.0f, effPreMs * 0.001f * static_cast<float>(sr_));

            if ((i & 15) == 0) {
                for (int ch = 0; ch < 2; ++ch) {
                    tiltL_[ch].setCoeffs(SvfFilter::Mode::LowShelf, 320.0f, 0.65f, -tilt * 5.0f);
                    tiltH_[ch].setCoeffs(SvfFilter::Mode::HighShelf, 3200.0f, 0.65f, tilt * 5.5f);
                }
            }

            // Auto-decay temporarily shortens tank decay on dense loud hits (or external SC hits)
            const float env = clampf(autoEnv_.process(0.5f * (std::fabs(scL) + std::fabs(scR))) * 3.5f, 0.0f, 1.0f);
            const float duckDecay = env * autoDecay * 0.45f;
            lastDuck = duckDecay;
            const float effDecay = clampf(baseDecay01 - duckDecay, 0.05f, 1.0f);

            // Input preamp coloration (ADAA)
            float pL = inL, pR = inR;
            if (preamp == 0) { // Tube
                pL = preAdaa_[0].process(pL * 1.45f + 0.08f) - fastTanh(0.08f);
                pR = preAdaa_[1].process(pR * 1.45f + 0.08f) - fastTanh(0.08f);
            } else if (preamp == 1) { // Solid-State
                pL = preAdaa_[0].process(pL * 1.85f) * 0.85f;
                pR = preAdaa_[1].process(pR * 1.85f) * 0.85f;
            }

            preL_.write(pL);
            preR_.write(pR);
            const float dInL = preL_.readLinear(preSamp);
            const float dInR = preR_.readLinear(preSamp);

            float tL = 0.0f, tR = 0.0f;
            const float disp = clampf(kDispBase[static_cast<size_t>(model)] + chirp * 0.4f, 0.0f, 1.0f);
            tank_.processStereo(dInL, dInR, tL, tR, effDecay, kDampHz[static_cast<size_t>(model)],
                                lowCutHz, modRate, modAmt * 1.85f, disp, freeze);

            // Subtle transducer octave overtone excitation
            shimmer_.writeInput(tL, tR);
            if (shimmerAmt > 0.005f) {
                float sL = 0.0f, sR = 0.0f;
                shimmer_.readShifted(sL, sR, 12.0f, 95.0f, 12.0f, false, 0.18f);
                tL += sL * shimmerAmt * 0.28f;
                tR += sR * shimmerAmt * 0.28f;
            }

            tL = tiltH_[0].process(tiltL_[0].process(tL));
            tR = tiltH_[1].process(tiltL_[1].process(tR));

            const float mid = 0.5f * (tL + tR);
            const float side = 0.5f * (tL - tR) * (width * 1.35f);
            const float wetL = softLimit(mid + side, 6.0f);
            const float wetR = softLimit(mid - side, 6.0f);

            const float outL = lerp(inL, wetL, mix);
            const float outR = lerp(inR, wetR, mix);
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float curve = freeze ? 0.85f : std::exp(-t * lerp(6.0f, 0.7f, baseDecay01Last));
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(curve, 0.0f, 1.0f);
        }
        tr.finish(meters_, lastDuck * 16.0f, tank_.modPhase, freeze ? 1.0f : baseDecay01Last);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }
    double getTailSeconds() const noexcept override { return 10.0; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    InterpolatedDelayLine preL_{}, preR_{};
    SmoothedValue preDelayMsSmooth_{};
    bool preDelayPrimed_ = false;
    PlateReverbTank tank_{};
    StereoGrainShifter shimmer_{};
    std::array<AdaaTanh, 2> preAdaa_{};
    std::array<SvfFilter, 2> tiltL_{}, tiltH_{};
    EnvelopeFollower autoEnv_{};
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 12. PocketPlate (compact studio plate reverb)
// Params: 0 DecaySec (0.5..30), 1 LowCutHz, 2 ModOn (bool), 3 Mix,
//         4 GoldFoil (bool) [X-MOD], 5 PreDelayDuck (0..1) [X-MOD],
//         6 PreDelaySync (bool) [X-MOD], 7 PreDelayDiv (0..14) [X-MOD]
// -----------------------------------------------------------------------------
class PocketPlateProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 8;
    PocketPlateProcessor() { params_.initDefaults({2.4f, 110.0f, 1.0f, 0.35f, 0.0f, 0.2f, 0.0f, 4.0f}); }
    ToyId getId() const noexcept override { return ToyId::PocketPlate; }

    void prepare(double sampleRate, int maxBlockSize) override {
        params_.prepare(sampleRate, 14.0f);
        core_.prepare(sampleRate, maxBlockSize);
    }
    void reset() noexcept override {
        params_.snapToTargets();
        syncCoreParams();
        core_.reset();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& t) noexcept override {
        syncCoreParams();
        core_.process(channels, numChannels, numSamples, t);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return core_.getMeters(); }
    double getTailSeconds() const noexcept override { return 8.0; }

private:
    void syncCoreParams() noexcept {
        const float pd = clampf(params_.get(5), 0.0f, 1.0f);
        core_.setParam(0, params_.get(4) >= 0.5f ? 1.0f : 0.0f);
        core_.setParam(1, 0.0f);
        core_.setParam(2, params_.get(0));
        core_.setParam(3, pd * 85.0f);
        core_.setParam(4, 0.65f);
        core_.setParam(5, params_.get(2) >= 0.5f ? 0.55f : 0.0f);
        core_.setParam(6, pd * 0.65f);
        core_.setParam(7, params_.get(1));
        core_.setParam(8, params_.get(4) >= 0.5f ? 0.25f : 0.0f);
        core_.setParam(9, 0.9f);
        core_.setParam(10, params_.get(3));
        core_.setParam(11, 0.3f);
        core_.setParam(12, 0.0f);
        core_.setParam(13, 0.0f);
        core_.setParam(14, params_.get(6) >= 0.5f ? 1.0f : 0.0f);
        core_.setParam(15, params_.get(7));
    }
    RealtimeParamBank<kNumParams> params_{};
    UltraPlateProcessor core_{};
};

// -----------------------------------------------------------------------------
// 13. NebulaBlender (non-linear morphable swarm reverb)
// 32-tap velvet/golden-ratio decorrelated stereo swarm + 4-zone progressive Spectral Evolution
// Params:
// 0: ShapeMorph (0=Gate, 0.33=Reverse, 0.66=Decay, 1.0=Bloom)
// 1: TimeSec (0.1..20.0)
// 2: Texture (0=DenseLush .. 1=SparseGrainySwarm)
// 3: SpectralEvo (-1=DarkenOverTime .. +1=BrightenOverTime)
// 4: Modulation (0..1)
// 5: Freeze (bool)
// 6: Mix (0..1)
// 7: TunedSwarm (0=Off, 1..12=C..B note drone resonator) [X-MOD]
// 8: BinauralOrbit (0..1) [X-MOD]
// 9: PreDelayMs (0..250) [X-MOD]
// 10: PreDelaySync (bool) [X-MOD]
// 11: PreDelayDiv (0..14) [X-MOD]
// -----------------------------------------------------------------------------
class NebulaBlenderProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 12;
    static constexpr int kTaps = 32;
    static constexpr int kZones = 4;

    NebulaBlenderProcessor() {
        params_.initDefaults({0.33f, 2.2f, 0.25f, 0.15f, 0.35f, 0.0f, 0.45f, 0.0f, 0.35f, 0.0f, 0.0f, 7.0f});
    }
    ToyId getId() const noexcept override { return ToyId::NebulaBlender; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        preL_.prepare(sr_, 2.05f);
        preR_.prepare(sr_, 2.05f);
        preDelayMsSmooth_.prepare(sr_, 20.0f);
        swarmL_.prepare(sr_, 20.2f);
        swarmR_.prepare(sr_, 20.2f);
        for (int z = 0; z < kZones; ++z) {
            zoneLpL_[static_cast<size_t>(z)].prepare(sr_);
            zoneLpR_[static_cast<size_t>(z)].prepare(sr_);
            zoneHpL_[static_cast<size_t>(z)].prepare(sr_);
            zoneHpR_[static_cast<size_t>(z)].prepare(sr_);
        }
        for (int ch = 0; ch < 2; ++ch) {
            resA_[ch].prepare(sr_);
            resB_[ch].prepare(sr_);
        }
        tank_.prepare(sr_, 1.15f);
        params_.prepare(sr_, 16.0f);

        // Precompute golden-ratio velvet-spaced normalized tap positions (0.02..0.99)
        // and angle-addition trig tables so per-block LFO updates need only 1 sin/cos pair
        for (int t = 0; t < kTaps; ++t) {
            const float base = (static_cast<float>(t) + 0.5f) / static_cast<float>(kTaps);
            const float golden = std::fmod(static_cast<float>(t + 1) * 0.61803398875f, 1.0f) - 0.5f;
            tapBasePos_[static_cast<size_t>(t)] = clampf(base + golden * (0.65f / static_cast<float>(kTaps)), 0.02f, 0.99f);
            const float tapAngle = kTwoPi * static_cast<float>(t) * 0.071f;
            tapModCos_[static_cast<size_t>(t)] = std::cos(tapAngle);
            tapModSin_[static_cast<size_t>(t)] = std::sin(tapAngle);
        }
        reset();
    }

    void reset() noexcept override {
        preL_.reset();
        preR_.reset();
        preDelayMsSmooth_.setCurrentAndTarget(0.0f);
        preDelayPrimed_ = false;
        swarmL_.reset();
        swarmR_.reset();
        for (int z = 0; z < kZones; ++z) {
            zoneLpL_[static_cast<size_t>(z)].reset();
            zoneLpR_[static_cast<size_t>(z)].reset();
            zoneHpL_[static_cast<size_t>(z)].reset();
            zoneHpR_[static_cast<size_t>(z)].reset();
        }
        for (int ch = 0; ch < 2; ++ch) {
            resA_[ch].reset();
            resB_[ch].reset();
        }
        tank_.reset();
        orbitPhase_ = 0.0f;
        modPhase_ = 0.0f;
        params_.snapToTargets();
    }

    static float evalShapeEnvelope(float normT, float shapeMorph) noexcept {
        const float t = clampf(normT, 0.0f, 1.0f);
        const float gate = t < 0.72f ? 1.0f : std::max(0.0f, 1.0f - (t - 0.72f) / 0.28f);
        const float rev  = std::pow(t, 2.4f) * (t < 0.92f ? 1.0f : (1.0f - t) / 0.08f);
        const float dec  = std::exp(-t * 3.4f);
        const float bloom = std::sin(kPi * std::pow(t, 0.78f));

        const float m = clampf(shapeMorph, 0.0f, 1.0f) * 3.0f;
        if (m <= 1.0f) return lerp(gate, rev, m);
        if (m <= 2.0f) return lerp(rev, dec, m - 1.0f);
        return lerp(dec, bloom, m - 2.0f);
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        const bool freeze = params_.get(5) >= 0.5f;
        const int tunedIdx = clampi(static_cast<int>(std::round(params_.get(7))), 0, 12);
        const bool pdSync = params_.get(10) >= 0.5f;
        const int pdDiv = clampi(static_cast<int>(std::round(params_.get(11))), 0, kNumPreDelayDivisions - 1);
        const float syncedMs = preDelayDivisionToMs(pdDiv, trInfo.bpm);

        const float rootFreq = tunedIdx > 0 ? midiToFreq(static_cast<float>(48 + (tunedIdx - 1))) : 220.0f;
        if (tunedIdx > 0) {
            for (int ch = 0; ch < 2; ++ch) {
                resA_[ch].setCoeffs(SvfFilter::Mode::BP, rootFreq, 9.0f);
                resB_[ch].setCoeffs(SvfFilter::Mode::BP, rootFreq * 1.4983f, 9.0f);
            }
        }

        // Compute per-tap delay & weights at block head using smoothed targets
        const float shapeBlk = clampf(params_.get(0), 0.0f, 1.0f);
        const float timeSecBlk = clampf(params_.get(1), 0.1f, 20.0f);
        const float textureBlk = clampf(params_.get(2), 0.0f, 1.0f);
        const float evoBlk = clampf(params_.get(3), -1.0f, 1.0f);

        // 4-zone progressive spectral evolution filters (Early -> Mid-Early -> Mid-Late -> Late)
        for (int z = 0; z < kZones; ++z) {
            const float zFrac = static_cast<float>(z) / static_cast<float>(kZones - 1); // 0, 0.33, 0.66, 1
            float lpHz = 16500.0f;
            float hpHz = 35.0f;
            if (evoBlk < 0.0f) {
                // Darken progressively from 15 kHz early down to ~900 Hz late
                lpHz = lerp(15000.0f, lerp(15000.0f, 900.0f, -evoBlk), zFrac);
            } else if (evoBlk > 0.0f) {
                // Brighten progressively: thin early lows slightly, open air late
                lpHz = lerp(lerp(15000.0f, 4500.0f, evoBlk * 0.65f), 17500.0f, zFrac);
                hpHz = lerp(35.0f, lerp(35.0f, 1650.0f, evoBlk), zFrac);
            }
            const size_t zi = static_cast<size_t>(z);
            zoneLpL_[zi].setCoeffs(SvfFilter::Mode::LP, lpHz, 0.65f);
            zoneLpR_[zi].setCoeffs(SvfFilter::Mode::LP, lpHz, 0.65f);
            zoneHpL_[zi].setCoeffs(SvfFilter::Mode::HP, hpHz, 0.65f);
            zoneHpR_[zi].setCoeffs(SvfFilter::Mode::HP, hpHz, 0.65f);
        }

        std::array<float, kTaps> tapSamp{};
        std::array<float, kTaps> tapW{};
        float wSum = 0.0f;
        for (int t = 0; t < kTaps; ++t) {
            const float jitter = textureBlk * ((t % 2 == 0) ? 0.018f : -0.015f);
            const float nt = clampf(tapBasePos_[static_cast<size_t>(t)] + jitter, 0.015f, 0.99f);
            tapSamp[static_cast<size_t>(t)] = std::max(8.0f, nt * timeSecBlk * static_cast<float>(sr_));
            tapW[static_cast<size_t>(t)] = evalShapeEnvelope(nt, shapeBlk);
            wSum += tapW[static_cast<size_t>(t)];
        }
        const float wNorm = wSum > 0.01f ? (1.45f / wSum) : 0.05f;
        const float tankLp = evoBlk < 0.0f ? lerp(13500.0f, 2400.0f, -evoBlk) : 14500.0f;
        const float tankHp = evoBlk > 0.0f ? lerp(60.0f, 900.0f, evoBlk) : 60.0f;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float shape = clampf(params_.next(0), 0.0f, 1.0f);
            (void)shape;
            (void)params_.next(1);
            const float texture = clampf(params_.next(2), 0.0f, 1.0f);
            (void)params_.next(3);
            const float mod = clampf(params_.next(4), 0.0f, 1.0f);
            const float mix = clampf(params_.next(6), 0.0f, 1.0f);
            const float orbit = clampf(params_.next(8), 0.0f, 1.0f);
            const float freePreMs = clampf(params_.next(9), 0.0f, 250.0f);
            (void)params_.next(10);
            (void)params_.next(11);

            const float targetPreMs = pdSync ? syncedMs : freePreMs;
            if (!preDelayPrimed_) {
                preDelayMsSmooth_.setCurrentAndTarget(targetPreMs);
                preDelayPrimed_ = true;
            } else {
                preDelayMsSmooth_.setTarget(targetPreMs);
            }
            const float effPreMs = preDelayMsSmooth_.next();

            preL_.write(inL);
            preR_.write(inR);
            float srcL = inL;
            float srcR = inR;
            if (effPreMs > 0.05f) {
                const float preSamp = std::max(1.0f, effPreMs * 0.001f * static_cast<float>(sr_));
                srcL = preL_.readLinear(preSamp);
                srcR = preR_.readLinear(preSamp);
            }

            modPhase_ += (0.18f + mod * 1.6f) / static_cast<float>(sr_);
            if (modPhase_ >= 1.0f) modPhase_ -= 1.0f;
            orbitPhase_ += (0.09f + orbit * 0.48f) / static_cast<float>(sr_);
            if (orbitPhase_ >= 1.0f) orbitPhase_ -= 1.0f;

            // Feed 8-line FDN tank for dense lush core when texture is low
            float dL = 0.0f, dR = 0.0f;
            const float tankDecay = freeze ? 0.99f : clampf(0.45f + (1.0f - texture) * 0.36f, 0.3f, 0.84f);
            tank_.processStereo(srcL, srcR, dL, dR, tankDecay, tankLp, tankHp, 0.5f + mod * 1.4f, mod * 2.1f, 0.65f, freeze);

            const float writeL = freeze ? swarmL_.readLinear(tapSamp[0]) : lerp(dL, srcL, texture * 0.78f);
            const float writeR = freeze ? swarmR_.readLinear(tapSamp[1]) : lerp(dR, srcR, texture * 0.78f);
            swarmL_.write(writeL);
            swarmR_.write(writeR);

            // Update 32-tap LFO delays and binaural orbit rotation at control rate (every 16 samples)
            if ((i & 15) == 0) {
                const float sinP = std::sin(kTwoPi * modPhase_);
                const float cosP = std::cos(kTwoPi * modPhase_);
                const float modScale = mod * 110.0f;
                for (int t = 0; t < kTaps; ++t) {
                    const size_t ti = static_cast<size_t>(t);
                    const float modOff = (sinP * tapModCos_[ti] + cosP * tapModSin_[ti]) * modScale;
                    const float d = std::max(8.0f, tapSamp[ti] + modOff);
                    curTapDelay_[ti] = d;
                    curTapDelaySpread_[ti] = d * 1.012f;
                }
                if (orbit > 0.02f) {
                    const float angle = kTwoPi * orbitPhase_ * orbit;
                    orbitCos_ = std::cos(angle);
                    orbitSin_ = std::sin(angle);
                }
            }

            // Accumulate 32 velvet-spaced taps into 4 spectral evolution zones
            std::array<float, kZones> zL{}, zR{};
            for (int t = 0; t < kTaps; ++t) {
                const int zone = t >> 3; // 0..3 (8 taps per zone)
                const size_t ti = static_cast<size_t>(t);
                const float d = curTapDelay_[ti];
                const float dSpread = curTapDelaySpread_[ti];
                const float w = tapW[ti] * wNorm;
                const size_t zi = static_cast<size_t>(zone);
                if ((t & 1) == 0) {
                    zL[zi] += swarmL_.readLinear(d) * w;
                    zR[zi] += swarmR_.readLinear(dSpread) * w * 0.82f;
                } else {
                    zR[zi] += swarmR_.readLinear(d) * w;
                    zL[zi] += swarmL_.readLinear(dSpread) * w * 0.82f;
                }
            }

            float sL = 0.0f, sR = 0.0f;
            for (int z = 0; z < kZones; ++z) {
                const size_t zi = static_cast<size_t>(z);
                sL += zoneHpL_[zi].process(zoneLpL_[zi].process(zL[zi]));
                sR += zoneHpR_[zi].process(zoneLpR_[zi].process(zR[zi]));
            }

            if (tunedIdx > 0) {
                sL = lerp(sL, resA_[0].process(sL) * 2.2f + resB_[0].process(sL) * 1.7f, 0.38f);
                sR = lerp(sR, resA_[1].process(sR) * 2.2f + resB_[1].process(sR) * 1.7f, 0.38f);
            }

            if (orbit > 0.02f) {
                const float rL = sL * orbitCos_ - sR * orbitSin_;
                const float rR = sL * orbitSin_ + sR * orbitCos_;
                sL = lerp(sL, rL, orbit * 0.7f);
                sR = lerp(sR, rR, orbit * 0.7f);
            }

            const float wetL = softLimit(sL, 6.0f);
            const float wetR = softLimit(sR, 6.0f);
            const float outL = lerp(inL, wetL, mix);
            const float outR = lerp(inR, wetR, mix);
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float nt = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float env = evalShapeEnvelope(nt, shapeBlk);
            const float grainRipple = textureBlk * 0.14f * std::sin(nt * 42.0f + modPhase_ * kTwoPi);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(env + grainRipple * env, 0.0f, 1.0f);
        }
        tr.finish(meters_, 0.0f, orbitPhase_, shapeBlk);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }
    double getTailSeconds() const noexcept override { return 12.0; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    InterpolatedDelayLine preL_{}, preR_{};
    SmoothedValue preDelayMsSmooth_{};
    bool preDelayPrimed_ = false;
    InterpolatedDelayLine swarmL_{}, swarmR_{};
    PlateReverbTank tank_{};
    std::array<float, kTaps> tapBasePos_{};
    std::array<float, kTaps> tapModCos_{}, tapModSin_{};
    std::array<float, kTaps> curTapDelay_{}, curTapDelaySpread_{};
    std::array<SvfFilter, kZones> zoneLpL_{}, zoneLpR_{}, zoneHpL_{}, zoneHpR_{};
    std::array<SvfFilter, 2> resA_{}, resB_{};
    float orbitPhase_ = 0.0f;
    float orbitCos_ = 1.0f;
    float orbitSin_ = 0.0f;
    float modPhase_ = 0.0f;
    MeterSnapshot meters_{};
};

} // namespace

std::unique_ptr<ToyProcessor> createUltraPlate() { return std::make_unique<UltraPlateProcessor>(); }
std::unique_ptr<ToyProcessor> createPocketPlate() { return std::make_unique<PocketPlateProcessor>(); }
std::unique_ptr<ToyProcessor> createNebulaBlender() { return std::make_unique<NebulaBlenderProcessor>(); }

} // namespace toys::internal
