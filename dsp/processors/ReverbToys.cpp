#include "ToyFactories.h"
#include "toys/DspPrimitives.h"

#include <array>
#include <cmath>

namespace toys::internal {
using namespace toys::dsp;

namespace {

// -----------------------------------------------------------------------------
// 11. UltraPlate (reimagines SuperPlate — 5 electromechanical plate models)
// Params: 0 Model (0..4), 1 Preamp (0=Tube,1=SolidState,2=Clean),
//         2 DecaySec (0.5..30), 3 PreDelayMs (0..250), 4 ModRate (0.1..5),
//         5 ModAmount (0..1), 6 AutoDecay (0..1), 7 LowCutHz (20..600),
//         8 Tilt (-1..1), 9 Width (0..1), 10 Mix (0..1),
//         11 DispersionChirp (0..1) [X-MOD], 12 TransducerShimmer (0..1) [X-MOD],
//         13 Freeze (bool) [X-MOD]
// -----------------------------------------------------------------------------
class UltraPlateProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 14;
    UltraPlateProcessor() {
        p_ = {0.0f, 0.0f, 2.8f, 24.0f, 0.75f, 0.35f, 0.0f, 110.0f, 0.1f, 0.9f, 0.34f, 0.35f, 0.12f, 0.0f};
    }
    ToyId getId() const noexcept override { return ToyId::UltraPlate; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        preL_.prepare(sr_, 0.35f);
        preR_.prepare(sr_, 0.35f);
        tank_.prepare(sr_, {29.7f, 37.1f, 41.3f, 47.9f});
        shimmer_.prepare(sr_, 0.45f);
        for (int ch = 0; ch < 2; ++ch) {
            tiltL_[ch].prepare(sr_);
            tiltH_[ch].prepare(sr_);
        }
        autoEnv_.prepare(sr_, 5.0f, 320.0f);
        reset();
    }

    void reset() noexcept override {
        preL_.reset();
        preR_.reset();
        tank_.reset();
        shimmer_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            tiltL_[ch].reset();
            tiltH_[ch].reset();
        }
        autoEnv_.reset();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const int model = clampi(static_cast<int>(std::round(p_[0])), 0, 4);
        const int preamp = clampi(static_cast<int>(std::round(p_[1])), 0, 2);
        const float decaySec = clampf(p_[2], 0.5f, 30.0f);
        const float preMs = clampf(p_[3], 0.0f, 250.0f);
        const float modRate = clampf(p_[4], 0.1f, 5.0f);
        const float modAmt = clampf(p_[5], 0.0f, 1.0f);
        const float autoDecay = clampf(p_[6], 0.0f, 1.0f);
        const float lowCutHz = clampf(p_[7], 20.0f, 600.0f);
        const float tilt = clampf(p_[8], -1.0f, 1.0f);
        const float width = clampf(p_[9], 0.0f, 1.0f);
        const float mix = clampf(p_[10], 0.0f, 1.0f);
        const float chirp = clampf(p_[11], 0.0f, 1.0f);
        const float shimmerAmt = clampf(p_[12], 0.0f, 1.0f);
        const bool freeze = p_[13] >= 0.5f;

        // Model damping/scale voicing: Classic140, Gold240, Audicon, EcoPlate, Stock4000
        static constexpr std::array<float, 5> kDampHz = {7800.0f, 11500.0f, 6200.0f, 5200.0f, 13200.0f};
        static constexpr std::array<float, 5> kDispBase = {0.45f, 0.25f, 0.65f, 0.72f, 0.52f};

        const float baseDecay01 = clampf((std::log(decaySec) - std::log(0.5f)) / (std::log(30.0f) - std::log(0.5f)), 0.0f, 1.0f);
        const float preSamp = std::max(1.0f, preMs * 0.001f * static_cast<float>(sr_));

        for (int ch = 0; ch < 2; ++ch) {
            tiltL_[ch].setCoeffs(SvfFilter::Mode::LowShelf, 320.0f, 0.65f, -tilt * 5.0f);
            tiltH_[ch].setCoeffs(SvfFilter::Mode::HighShelf, 3200.0f, 0.65f, tilt * 5.5f);
        }

        float lastDuck = 0.0f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            // Auto-decay temporarily shortens tank decay on dense loud hits
            const float env = clampf(autoEnv_.process(0.5f * (std::fabs(inL) + std::fabs(inR))) * 3.5f, 0.0f, 1.0f);
            const float duckDecay = env * autoDecay * 0.45f;
            lastDuck = duckDecay;
            const float effDecay = clampf(baseDecay01 - duckDecay, 0.05f, 1.0f);

            // Input preamp coloration
            float pL = inL, pR = inR;
            if (preamp == 0) { // Tube
                pL = fastTanh(pL * 1.45f + 0.08f) - fastTanh(0.08f);
                pR = fastTanh(pR * 1.45f + 0.08f) - fastTanh(0.08f);
            } else if (preamp == 1) { // Solid-State
                pL = fastTanh(pL * 1.85f) * 0.85f;
                pR = fastTanh(pR * 1.85f) * 0.85f;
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
            const float curve = freeze ? 0.85f : std::exp(-t * lerp(6.0f, 0.7f, baseDecay01));
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(curve, 0.0f, 1.0f);
        }
        tr.finish(meters_, lastDuck * 16.0f, tank_.modPhase, freeze ? 1.0f : baseDecay01);
    }

    void setParam(int index, float value) noexcept override {
        if (index >= 0 && index < kNumParams) p_[static_cast<size_t>(index)] = value;
    }
    float getParam(int index) const noexcept override {
        return (index >= 0 && index < kNumParams) ? p_[static_cast<size_t>(index)] : 0.0f;
    }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }
    double getTailSeconds() const noexcept override { return 10.0; }

private:
    double sr_ = 48000.0;
    std::array<float, kNumParams> p_{};
    InterpolatedDelayLine preL_{}, preR_{};
    PlateReverbTank tank_{};
    StereoGrainShifter shimmer_{};
    std::array<SvfFilter, 2> tiltL_{}, tiltH_{};
    EnvelopeFollower autoEnv_{};
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 12. PocketPlate (reimagines Little Plate)
// Params: 0 DecaySec (0.5..30), 1 LowCutHz, 2 ModOn (bool), 3 Mix,
//         4 GoldFoil (bool) [X-MOD], 5 PreDelayDuck (0..1) [X-MOD]
// -----------------------------------------------------------------------------
class PocketPlateProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 6;
    PocketPlateProcessor() { p_ = {2.4f, 110.0f, 1.0f, 0.35f, 0.0f, 0.2f}; }
    ToyId getId() const noexcept override { return ToyId::PocketPlate; }

    void prepare(double sampleRate, int maxBlockSize) override { core_.prepare(sampleRate, maxBlockSize); }
    void reset() noexcept override { core_.reset(); }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& t) noexcept override {
        const float pd = clampf(p_[5], 0.0f, 1.0f);
        core_.setParam(0, p_[4] >= 0.5f ? 1.0f : 0.0f);
        core_.setParam(1, 0.0f);
        core_.setParam(2, p_[0]);
        core_.setParam(3, pd * 85.0f);
        core_.setParam(4, 0.65f);
        core_.setParam(5, p_[2] >= 0.5f ? 0.55f : 0.0f);
        core_.setParam(6, pd * 0.65f);
        core_.setParam(7, p_[1]);
        core_.setParam(8, p_[4] >= 0.5f ? 0.25f : 0.0f);
        core_.setParam(9, 0.9f);
        core_.setParam(10, p_[3]);
        core_.setParam(11, 0.3f);
        core_.setParam(12, 0.0f);
        core_.setParam(13, 0.0f);
        core_.process(channels, numChannels, numSamples, t);
    }

    void setParam(int index, float value) noexcept override {
        if (index >= 0 && index < kNumParams) p_[static_cast<size_t>(index)] = value;
    }
    float getParam(int index) const noexcept override {
        return (index >= 0 && index < kNumParams) ? p_[static_cast<size_t>(index)] : 0.0f;
    }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return core_.getMeters(); }
    double getTailSeconds() const noexcept override { return 8.0; }

private:
    std::array<float, kNumParams> p_{};
    UltraPlateProcessor core_{};
};

// -----------------------------------------------------------------------------
// 13. NebulaBlender (reimagines SpaceBlender from Soundtoys 5.5)
// Non-linear morphable Gate -> Reverse -> Decay -> Bloom reverb + Swarm Resonator + Binaural Orbit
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
// -----------------------------------------------------------------------------
class NebulaBlenderProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 9;
    static constexpr int kTaps = 8;

    NebulaBlenderProcessor() {
        p_ = {0.33f, 2.2f, 0.25f, 0.15f, 0.35f, 0.0f, 0.45f, 0.0f, 0.35f};
    }
    ToyId getId() const noexcept override { return ToyId::NebulaBlender; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        swarmL_.prepare(sr_, 22.0f);
        swarmR_.prepare(sr_, 22.0f);
        for (int ch = 0; ch < 2; ++ch) {
            evoLP_[ch].prepare(sr_);
            evoHP_[ch].prepare(sr_);
            resA_[ch].prepare(sr_);
            resB_[ch].prepare(sr_);
        }
        tank_.prepare(sr_, {31.3f, 43.7f, 59.1f, 73.9f});
        reset();
    }

    void reset() noexcept override {
        swarmL_.reset();
        swarmR_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            evoLP_[ch].reset();
            evoHP_[ch].reset();
            resA_[ch].reset();
            resB_[ch].reset();
        }
        tank_.reset();
        orbitPhase_ = 0.0f;
        modPhase_ = 0.0f;
    }

    // Continuous morph across Gate (0.0), Reverse (0.33), Decay (0.66), Bloom (1.0)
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

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const float shape = clampf(p_[0], 0.0f, 1.0f);
        const float timeSec = clampf(p_[1], 0.1f, 20.0f);
        const float texture = clampf(p_[2], 0.0f, 1.0f);
        const float evo = clampf(p_[3], -1.0f, 1.0f);
        const float mod = clampf(p_[4], 0.0f, 1.0f);
        const bool freeze = p_[5] >= 0.5f;
        const float mix = clampf(p_[6], 0.0f, 1.0f);
        const int tunedIdx = clampi(static_cast<int>(std::round(p_[7])), 0, 12);
        const float orbit = clampf(p_[8], 0.0f, 1.0f);

        // Spectral evolution filter shaping
        const float lpHz = evo < 0.0f ? lerp(14000.0f, 1400.0f, -evo) : 16000.0f;
        const float hpHz = evo > 0.0f ? lerp(40.0f, 1800.0f, evo) : 35.0f;
        for (int ch = 0; ch < 2; ++ch) {
            evoLP_[ch].setCoeffs(SvfFilter::Mode::LP, lpHz, 0.65f);
            evoHP_[ch].setCoeffs(SvfFilter::Mode::HP, hpHz, 0.65f);
        }

        // Tuned Swarm Resonator (root + 5th)
        const float rootFreq = tunedIdx > 0 ? midiToFreq(static_cast<float>(48 + (tunedIdx - 1))) : 220.0f;
        if (tunedIdx > 0) {
            for (int ch = 0; ch < 2; ++ch) {
                resA_[ch].setCoeffs(SvfFilter::Mode::BP, rootFreq, 9.0f);
                resB_[ch].setCoeffs(SvfFilter::Mode::BP, rootFreq * 1.4983f, 9.0f);
            }
        }

        // Precompute tap times & shape weights across [0..timeSec]
        std::array<float, kTaps> tapSamp{};
        std::array<float, kTaps> tapW{};
        float wSum = 0.0f;
        static constexpr std::array<float, kTaps> kNormPos = {0.06f, 0.17f, 0.29f, 0.43f, 0.56f, 0.70f, 0.83f, 0.96f};
        for (int t = 0; t < kTaps; ++t) {
            const float jitter = texture * ((t % 2 == 0) ? 0.025f : -0.02f);
            const float nt = clampf(kNormPos[static_cast<size_t>(t)] + jitter, 0.01f, 0.99f);
            tapSamp[static_cast<size_t>(t)] = std::max(8.0f, nt * timeSec * static_cast<float>(sr_));
            tapW[static_cast<size_t>(t)] = evalShapeEnvelope(nt, shape);
            wSum += tapW[static_cast<size_t>(t)];
        }
        const float wNorm = wSum > 0.01f ? (1.25f / wSum) : 0.2f;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            modPhase_ += (0.18f + mod * 1.6f) / static_cast<float>(sr_);
            if (modPhase_ >= 1.0f) modPhase_ -= 1.0f;
            orbitPhase_ += (0.09f + orbit * 0.48f) / static_cast<float>(sr_);
            if (orbitPhase_ >= 1.0f) orbitPhase_ -= 1.0f;

            // Feed diffuse tank first for lush density when texture is low
            float dL = 0.0f, dR = 0.0f;
            const float tankDecay = freeze ? 0.99f : clampf(0.45f + (1.0f - texture) * 0.35f, 0.3f, 0.82f);
            tank_.processStereo(inL, inR, dL, dR, tankDecay, lpHz, hpHz, 0.5f + mod * 1.4f, mod * 2.1f, 0.65f, freeze);

            const float writeL = freeze ? swarmL_.readLinear(tapSamp[0]) : lerp(dL, inL, texture * 0.8f);
            const float writeR = freeze ? swarmR_.readLinear(tapSamp[1]) : lerp(dR, inR, texture * 0.8f);
            swarmL_.write(writeL);
            swarmR_.write(writeR);

            // Sum shape-weighted swarm taps
            float sL = 0.0f, sR = 0.0f;
            for (int t = 0; t < kTaps; ++t) {
                const float modOff = std::sin(kTwoPi * (modPhase_ + static_cast<float>(t) * 0.137f)) * mod * 120.0f;
                const float d = std::max(8.0f, tapSamp[static_cast<size_t>(t)] + modOff);
                const float w = tapW[static_cast<size_t>(t)] * wNorm;
                if (t % 2 == 0) {
                    sL += swarmL_.readHermite(d) * w;
                    sR += swarmR_.readHermite(d * 1.015f) * w * 0.82f;
                } else {
                    sR += swarmR_.readHermite(d) * w;
                    sL += swarmL_.readHermite(d * 1.015f) * w * 0.82f;
                }
            }

            if (tunedIdx > 0) {
                sL = lerp(sL, resA_[0].process(sL) * 2.2f + resB_[0].process(sL) * 1.7f, 0.38f);
                sR = lerp(sR, resA_[1].process(sR) * 2.2f + resB_[1].process(sR) * 1.7f, 0.38f);
            }

            sL = evoHP_[0].process(evoLP_[0].process(sL));
            sR = evoHP_[1].process(evoLP_[1].process(sR));

            // Binaural orbit gentle stereo rotation
            if (orbit > 0.02f) {
                const float angle = kTwoPi * orbitPhase_ * orbit;
                const float c = std::cos(angle);
                const float s = std::sin(angle);
                const float rL = sL * c - sR * s;
                const float rR = sL * s + sR * c;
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

        // Send exact 32-point morph envelope curve to UI visualizer!
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float nt = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float env = evalShapeEnvelope(nt, shape);
            const float grainRipple = texture * 0.14f * std::sin(nt * 42.0f + modPhase_ * kTwoPi);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(env + grainRipple * env, 0.0f, 1.0f);
        }
        tr.finish(meters_, 0.0f, orbitPhase_, shape);
    }

    void setParam(int index, float value) noexcept override {
        if (index >= 0 && index < kNumParams) p_[static_cast<size_t>(index)] = value;
    }
    float getParam(int index) const noexcept override {
        return (index >= 0 && index < kNumParams) ? p_[static_cast<size_t>(index)] : 0.0f;
    }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }
    double getTailSeconds() const noexcept override { return 12.0; }

private:
    double sr_ = 48000.0;
    std::array<float, kNumParams> p_{};
    InterpolatedDelayLine swarmL_{}, swarmR_{};
    PlateReverbTank tank_{};
    std::array<SvfFilter, 2> evoLP_{}, evoHP_{}, resA_{}, resB_{};
    float orbitPhase_ = 0.0f;
    float modPhase_ = 0.0f;
    MeterSnapshot meters_{};
};

} // namespace

std::unique_ptr<ToyProcessor> createUltraPlate() { return std::make_unique<UltraPlateProcessor>(); }
std::unique_ptr<ToyProcessor> createPocketPlate() { return std::make_unique<PocketPlateProcessor>(); }
std::unique_ptr<ToyProcessor> createNebulaBlender() { return std::make_unique<NebulaBlenderProcessor>(); }

} // namespace toys::internal
