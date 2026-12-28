#include "ToyFactories.h"
#include "toys/DspPrimitives.h"

#include <array>
#include <cmath>

namespace toys::internal {
using namespace toys::dsp;

namespace {

// 5 distinct analog circuit saturation transfer curves:
// 0=A (Ampex 350 tape triode), 1=E (EMI TG germanium), 2=N (Neve Class-A iron),
// 3=T (Culture Vulture triode starve), 4=P (Pentode odd-harmonic bite)
float evalAnalogCircuitAdaa(float x, int model, AdaaTanh& adaaT, AdaaPentode& adaaP) noexcept {
    switch (model) {
        case 0: { // A: Soft magnetic tape + subtle even warmth
            const float asym = x + 0.14f * x * x / (1.0f + std::fabs(x));
            return adaaT.process(asym * 1.15f);
        }
        case 1: { // E: Germanium soft-knee with slight crossover edge
            const float g = x * 1.25f;
            return adaaT.process(g - 0.12f * g * g * std::copysign(1.0f, g) / (1.0f + std::fabs(g)));
        }
        case 2: { // N: Thick Neve iron transformer compression
            const float y = x * 1.1f;
            const float yc = clampf(y, -1.5f, 1.5f);
            const float cubic = y - (1.0f / 3.0f) * yc * yc * yc * 0.25f;
            return adaaT.process(cubic * 1.2f) * 0.96f;
        }
        case 3: { // T: Asymmetric starved triode
            const float pos = x >= 0.0f ? (1.0f - std::exp(-1.55f * x)) : 0.0f;
            const float neg = x < 0.0f ? -(1.0f - std::exp(0.95f * x)) * 1.12f : 0.0f;
            return adaaT.process((pos + neg) * 1.05f);
        }
        case 4:
        default: { // P: Aggressive odd-harmonic pentode clip (exact ADAA)
            return adaaP.process(x * 1.45f, 0.9f);
        }
    }
}

// Stateless reference evaluation for scope transfer-curve visualization
float evalAnalogCircuitViz(float x, int model) noexcept {
    switch (model) {
        case 0: {
            const float asym = x + 0.14f * x * x / (1.0f + std::fabs(x));
            return fastTanh(asym * 1.15f);
        }
        case 1: {
            const float g = x * 1.25f;
            return fastTanh(g - 0.12f * g * g * std::copysign(1.0f, g) / (1.0f + std::fabs(g)));
        }
        case 2: {
            const float y = x * 1.1f;
            const float yc = clampf(y, -1.5f, 1.5f);
            const float cubic = y - (1.0f / 3.0f) * yc * yc * yc * 0.25f;
            return fastTanh(cubic * 1.2f) * 0.96f;
        }
        case 3: {
            const float pos = x >= 0.0f ? (1.0f - std::exp(-1.55f * x)) : 0.0f;
            const float neg = x < 0.0f ? -(1.0f - std::exp(0.95f * x)) * 1.12f : 0.0f;
            return fastTanh((pos + neg) * 1.05f);
        }
        case 4:
        default: {
            const float s = clampf(x * 1.45f, -3.5f, 3.5f);
            return s / std::sqrt(1.0f + s * s * 0.9f);
        }
    }
}

float evalMorphedCircuitAdaa(float x, float modelPos, AdaaTanh& adaaT0, AdaaTanh& adaaT1, AdaaPentode& adaaP) noexcept {
    const float pos = clampf(modelPos, 0.0f, 4.0f);
    const int i0 = clampi(static_cast<int>(std::floor(pos)), 0, 4);
    const int i1 = clampi(i0 + 1, 0, 4);
    const float t = pos - static_cast<float>(i0);
    if (t < 0.001f) return evalAnalogCircuitAdaa(x, i0, adaaT0, adaaP);
    const float v0 = evalAnalogCircuitAdaa(x, i0, adaaT0, adaaP);
    const float v1 = evalAnalogCircuitAdaa(x, i1, adaaT1, adaaP);
    return lerp(v0, v1, t);
}

float evalMorphedCircuitViz(float x, float modelPos) noexcept {
    const float pos = clampf(modelPos, 0.0f, 4.0f);
    const int i0 = clampi(static_cast<int>(std::floor(pos)), 0, 4);
    const int i1 = clampi(i0 + 1, 0, 4);
    const float t = pos - static_cast<float>(i0);
    return lerp(evalAnalogCircuitViz(x, i0), evalAnalogCircuitViz(x, i1), t);
}

// -----------------------------------------------------------------------------
// 1. Guillotine (reimagines Decapitator)
// Params:
// 0: Style (0..4: A, E, N, T, P)
// 1: Drive (0..10)
// 2: Punish (bool)
// 3: LowCut (20..500 Hz)
// 4: Thump (bool)
// 5: Tone (-1..1)
// 6: HighCut (1500..22000 Hz)
// 7: Steep (bool)
// 8: OutputDb (-24..24 dB)
// 9: AutoGain (bool)
// 10: Mix (0..1)
// 11: ModelMorph (-0.5..0.5) [X-MOD]
// 12: TransientGuard (-1..1) [X-MOD]
// 13: Oversample (0=1x, 1=2x, 2=4x) [X-MOD]
// -----------------------------------------------------------------------------
class GuillotineProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 14;
    static constexpr int kDryMask = 15;

    GuillotineProcessor() {
        params_.initDefaults({0.0f, 3.5f, 0.0f, 20.0f, 0.0f, 0.0f, 20000.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f});
    }

    ToyId getId() const noexcept override { return ToyId::Guillotine; }

    int getLatencySamples() const noexcept override {
        const int osMode = clampi(static_cast<int>(std::round(params_.get(13))), 0, 2);
        if (osMode == 1) return 6; // 17th-order Butterworth half-band 2x impulse peak
        if (osMode == 2) return 9; // Cascaded 4x impulse peak
        return 0;
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override {
        sr_ = std::max(8000.0, sampleRate);
        for (int ch = 0; ch < 2; ++ch) {
            lowCut_[ch].prepare(sr_);
            lowCut2_[ch].prepare(sr_);
            highCut_[ch].prepare(sr_);
            highCut2_[ch].prepare(sr_);
            toneLow_[ch].prepare(sr_);
            toneHigh_[ch].prepare(sr_);
            voicingPre_[ch].prepare(sr_);
            voicingPost_[ch].prepare(sr_);
            dc_[ch].prepare(sr_);
        }
        fastEnv_.prepare(sr_, 1.2f, 25.0f);
        slowEnv_.prepare(sr_, 22.0f, 140.0f);
        params_.prepare(sr_, 12.0f);
        reset();
    }

    void reset() noexcept override {
        for (int ch = 0; ch < 2; ++ch) {
            lowCut_[ch].reset();
            lowCut2_[ch].reset();
            highCut_[ch].reset();
            highCut2_[ch].reset();
            toneLow_[ch].reset();
            toneHigh_[ch].reset();
            voicingPre_[ch].reset();
            voicingPost_[ch].reset();
            dc_[ch].reset();
            osA_[ch].reset();
            osB_[ch].reset();
            adaaT0_[ch].reset();
            adaaT1_[ch].reset();
            adaaP_[ch].reset();
            dryDelay_[ch].fill(0.0f);
        }
        dryWriteIdx_ = 0;
        fastEnv_.reset();
        slowEnv_.reset();
        params_.snapToTargets();
    }

    void updateVoicing(float modelPos) noexcept {
        const int dom = clampi(static_cast<int>(std::round(modelPos)), 0, 4);
        // Circuit-authentic pre/post emphasis matching A/E/N/T/P hardware
        float preHz = 120.0f, preQ = 0.7f, preDb = 0.0f;
        float postHz = 10000.0f, postQ = 0.7f, postDb = 0.0f;
        SvfFilter::Mode preMode = SvfFilter::Mode::Bell;
        SvfFilter::Mode postMode = SvfFilter::Mode::HighShelf;
        switch (dom) {
            case 0: // A: Ampex head bump @ 68 Hz + gentle tape HF roll
                preHz = 68.0f; preQ = 0.85f; preDb = 1.6f;
                postHz = 14500.0f; postQ = 0.65f; postDb = -1.2f;
                break;
            case 1: // E: EMI TG presence push @ 1.8 kHz
                preHz = 1800.0f; preQ = 0.8f; preDb = 2.0f;
                postHz = 1800.0f; postQ = 0.8f; postDb = -1.1f; postMode = SvfFilter::Mode::Bell;
                break;
            case 2: // N: Neve Marinair iron weight @ 110 Hz
                preMode = SvfFilter::Mode::LowShelf; preHz = 110.0f; preQ = 0.65f; preDb = 2.2f;
                postHz = 12500.0f; postQ = 0.65f; postDb = -0.8f;
                break;
            case 3: // T: Culture Vulture triode warmth
                preHz = 380.0f; preQ = 0.75f; preDb = 1.4f;
                postHz = 9500.0f; postQ = 0.65f; postDb = -1.5f;
                break;
            case 4: // P: Pentode upper-mid bite @ 2.8 kHz
            default:
                preHz = 2800.0f; preQ = 0.9f; preDb = 2.4f;
                postHz = 5500.0f; postQ = 0.7f; postDb = -1.0f;
                break;
        }
        for (int ch = 0; ch < 2; ++ch) {
            voicingPre_[ch].setCoeffs(preMode, preHz, preQ, preDb);
            voicingPost_[ch].setCoeffs(postMode, postHz, postQ, postDb);
        }
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();

        const bool punish = params_.get(2) >= 0.5f;
        const bool thump = params_.get(4) >= 0.5f;
        const bool steep = params_.get(7) >= 0.5f;
        const bool autoGain = params_.get(9) >= 0.5f;
        const int osMode = clampi(static_cast<int>(std::round(params_.get(13))), 0, 2);
        const int dryLag = osMode == 1 ? 6 : (osMode == 2 ? 9 : 0);

        float driveMeter = 0.0f;
        float lastModelPos = clampf(params_.current(0) + params_.current(11), 0.0f, 4.0f);

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            // Store dry into latency-alignment ring buffer for phase-coherent parallel mix
            dryDelay_[0][static_cast<size_t>(dryWriteIdx_)] = inL;
            dryDelay_[1][static_cast<size_t>(dryWriteIdx_)] = inR;
            const int rIdx = (dryWriteIdx_ - dryLag) & kDryMask;
            const float alignedDryL = dryDelay_[0][static_cast<size_t>(rIdx)];
            const float alignedDryR = dryDelay_[1][static_cast<size_t>(rIdx)];
            dryWriteIdx_ = (dryWriteIdx_ + 1) & kDryMask;

            const float drvKnob = clampf(params_.next(1), 0.0f, 10.0f);
            const float lowCutHz = clampf(params_.next(3), 20.0f, 500.0f);
            const float tone = clampf(params_.next(5), -1.0f, 1.0f);
            const float highCutHz = clampf(params_.next(6), 1500.0f, 22000.0f);
            const float outGain = dbToGain(clampf(params_.next(8), -24.0f, 24.0f));
            const float mix = clampf(params_.next(10), 0.0f, 1.0f);
            const float modelPos = clampf(params_.get(0) + params_.next(11), 0.0f, 4.0f);
            const float transGuard = clampf(params_.next(12), -1.0f, 1.0f);
            lastModelPos = modelPos;

            if ((i & 15) == 0) {
                for (int ch = 0; ch < 2; ++ch) {
                    lowCut_[ch].setCoeffs(SvfFilter::Mode::HP, lowCutHz, thump ? 1.85f : 0.707f);
                    lowCut2_[ch].setCoeffs(SvfFilter::Mode::HP, lowCutHz, 0.707f);
                    highCut_[ch].setCoeffs(SvfFilter::Mode::LP, highCutHz, 0.707f);
                    highCut2_[ch].setCoeffs(SvfFilter::Mode::LP, highCutHz, 0.707f);
                    toneLow_[ch].setCoeffs(SvfFilter::Mode::LowShelf, 420.0f, 0.65f, -tone * 5.5f);
                    toneHigh_[ch].setCoeffs(SvfFilter::Mode::HighShelf, 2400.0f, 0.65f, tone * 5.5f);
                }
                updateVoicing(modelPos);
            }

            // Transient detector for Transient Guard X-MOD
            const float monoAbs = 0.5f * (std::fabs(inL) + std::fabs(inR));
            const float eFast = fastEnv_.process(monoAbs);
            const float eSlow = slowEnv_.process(monoAbs);
            const float trans = clampf((eFast - eSlow) * 6.0f, 0.0f, 1.0f);
            const float guardFactor = std::pow(2.0f, trans * transGuard * 1.6f);

            const float baseDriveGain = dbToGain(drvKnob * 2.7f + (punish ? 18.0f : 0.0f)) * guardFactor;
            // Smooth RMS-matched AutoGain law
            const float compGain = autoGain ? (1.0f / std::pow(std::max(1.0f, baseDriveGain * 0.85f), 0.52f)) : 1.0f;

            float outL = alignedDryL;
            float outR = alignedDryR;
            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                float x = (ch == 0) ? inL : inR;
                if (lowCutHz > 21.0f || thump) {
                    x = lowCut_[ch].process(x);
                    if (thump) x = lowCut2_[ch].process(x * 1.15f);
                }
                x = voicingPre_[ch].process(x);

                auto shapeFn = [&, ch, modelPos, baseDriveGain](float s) noexcept {
                    return evalMorphedCircuitAdaa(s * baseDriveGain, modelPos, adaaT0_[ch], adaaT1_[ch], adaaP_[ch]);
                };

                float sat = 0.0f;
                if (osMode == 0) {
                    sat = shapeFn(x);
                } else if (osMode == 1) {
                    sat = osA_[ch].process(x, shapeFn);
                } else {
                    sat = osA_[ch].process(x, [&](float s) noexcept {
                        return osB_[ch].process(s, shapeFn);
                    });
                }

                sat = dc_[ch].process(sat);
                sat = voicingPost_[ch].process(sat);
                sat = toneLow_[ch].process(sat);
                sat = toneHigh_[ch].process(sat);
                if (highCutHz < 19900.0f) {
                    sat = highCut_[ch].process(sat);
                    if (steep) sat = highCut2_[ch].process(sat);
                }

                const float wet = softLimit(sat * compGain * outGain, 8.0f);
                const float dry = (ch == 0) ? alignedDryL : alignedDryR;
                const float mixed = lerp(dry, wet, mix);
                if (ch == 0) outL = mixed; else outR = mixed;
            }
            if (numChannels == 1) outR = outL;

            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
            driveMeter = std::max(driveMeter, std::fabs(inL * baseDriveGain));
        }

        // Populate transfer curve for UI scope
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = (static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1)) * 2.0f - 1.0f;
            const float g = dbToGain(params_.get(1) * 2.7f + (punish ? 18.0f : 0.0f)) * 0.65f;
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.5f + 0.45f * evalMorphedCircuitViz(x * g, lastModelPos), 0.0f, 1.0f);
        }
        const float driveDb = clampf(gainToDb(std::max(1.0f, driveMeter)) * 0.6f, 0.0f, 24.0f);
        tr.finish(meters_, driveDb, clampf(params_.get(1) * 0.1f, 0.0f, 1.0f), lastModelPos / 4.0f);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    std::array<SvfFilter, 2> lowCut_{}, lowCut2_{}, highCut_{}, highCut2_{}, toneLow_{}, toneHigh_{};
    std::array<SvfFilter, 2> voicingPre_{}, voicingPost_{};
    std::array<DcBlocker, 2> dc_{};
    std::array<Oversampler2x, 2> osA_{}, osB_{};
    std::array<AdaaTanh, 2> adaaT0_{}, adaaT1_{};
    std::array<AdaaPentode, 2> adaaP_{};
    std::array<std::array<float, 16>, 2> dryDelay_{};
    int dryWriteIdx_ = 0;
    EnvelopeFollower fastEnv_{}, slowEnv_{};
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 2. GlowTube (reimagines Radiator — Altec 1567A dual-stage tube mixer)
// Params: 0 Input, 1 Output, 2 Bass, 3 Treble, 4 MicLine, 5 Noise, 6 Mix,
//         7 PowerSag [X-MOD], 8 VariBias [X-MOD]
// -----------------------------------------------------------------------------
class GlowTubeProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 9;
    GlowTubeProcessor() {
        params_.initDefaults({4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.25f, 0.35f});
    }
    ToyId getId() const noexcept override { return ToyId::GlowTube; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        for (int ch = 0; ch < 2; ++ch) {
            bass_[ch].prepare(sr_);
            treble_[ch].prepare(sr_);
            dc_[ch].prepare(sr_);
        }
        sagEnv_.prepare(sr_, 3.5f, 120.0f);
        params_.prepare(sr_, 12.0f);
        rng_.seed(0x1567A11u);
        reset();
    }

    void reset() noexcept override {
        for (int ch = 0; ch < 2; ++ch) {
            bass_[ch].reset();
            treble_[ch].reset();
            dc_[ch].reset();
            stage1_[ch].reset();
            stage2_[ch].reset();
            prevDry_[ch] = 0.0f;
        }
        sagEnv_.reset();
        params_.snapToTargets();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        const bool micBoost = params_.get(4) >= 0.5f;
        const bool noisy = params_.get(5) >= 0.5f;

        float maxSag = 0.0f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float inDb = clampf(params_.next(0), 0.0f, 10.0f) * 2.4f + (micBoost ? 10.0f : 0.0f);
            const float inGain = dbToGain(inDb);
            const float outGain = dbToGain(clampf(params_.next(1), -24.0f, 24.0f));
            const float bassDb = clampf(params_.next(2), -12.0f, 12.0f);
            const float trebDb = clampf(params_.next(3), -12.0f, 12.0f);
            const float mix = clampf(params_.next(6), 0.0f, 1.0f);
            const float sagAmt = clampf(params_.next(7), 0.0f, 1.0f);
            const float bias = clampf(params_.next(8), 0.0f, 1.0f);

            if ((i & 15) == 0) {
                for (int ch = 0; ch < 2; ++ch) {
                    bass_[ch].setCoeffs(SvfFilter::Mode::LowShelf, 140.0f, 0.58f, bassDb - trebDb * 0.12f);
                    treble_[ch].setCoeffs(SvfFilter::Mode::HighShelf, 3800.0f, 0.58f, trebDb - bassDb * 0.08f);
                }
            }

            // B+ rail power supply sag
            const float env = sagEnv_.process(0.5f * (std::fabs(inL) + std::fabs(inR)) * inGain * 0.35f);
            const float sag = clampf(env * sagAmt * 0.55f, 0.0f, 0.55f);
            const float railScale = 1.0f - sag;
            maxSag = std::max(maxSag, sag);

            const float humPhase = static_cast<float>(sampleCount_ % 800) * (kTwoPi / 800.0f);
            ++sampleCount_;
            const float noiseFloor = noisy ? (rng_.nextBipolar() * 0.0012f + std::sin(humPhase) * 0.0005f) : 0.0f;

            float outL = inL, outR = inR;
            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                const float dry = ch == 0 ? inL : inR;
                const float dryAligned = 0.5f * (dry + prevDry_[ch]);
                prevDry_[ch] = dry;

                float x = (dry + noiseFloor) * inGain;
                // Stage 1: ADAA input triode
                const float dcBias = bias * 0.28f;
                x = stage1_[ch].process((x + dcBias) * (0.9f + bias * 0.6f)) - fastTanh(dcBias);
                x = bass_[ch].process(x);
                x = treble_[ch].process(x);
                // Stage 2: ADAA output tube with rail sag
                x = stage2_[ch].process((x * 1.15f) / std::max(0.45f, railScale)) * railScale;
                x = dc_[ch].process(x);
                const float wet = softLimit(x * (outGain / std::pow(inGain, 0.45f)), 8.0f);
                if (ch == 0) outL = lerp(dryAligned, wet, mix);
                else outR = lerp(dryAligned, wet, mix);
            }
            if (numChannels == 1) outR = outL;

            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        const float biasViz = clampf(params_.get(8), 0.0f, 1.0f);
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = (static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1)) * 2.0f - 1.0f;
            const float b = biasViz * 0.28f;
            const float y = fastTanh((x * 1.8f + b)) - fastTanh(b);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.5f + 0.45f * y, 0.0f, 1.0f);
        }
        tr.finish(meters_, maxSag * 18.0f, maxSag, biasViz);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    std::array<SvfFilter, 2> bass_{}, treble_{};
    std::array<DcBlocker, 2> dc_{};
    std::array<AdaaTanh, 2> stage1_{}, stage2_{};
    std::array<float, 2> prevDry_{};
    EnvelopeFollower sagEnv_{};
    Rng rng_{};
    uint64_t sampleCount_ = 0;
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 3. PocketGlow (reimagines Little Radiator — Altec 1566A warmer)
// Params: 0 Heat, 1 Mix, 2 Bias (bool), 3 Noise (bool),
//         4 TransformerAir [X-MOD], 5 AutoTrim [X-MOD]
// -----------------------------------------------------------------------------
class PocketGlowProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 6;
    PocketGlowProcessor() { params_.initDefaults({3.5f, 1.0f, 0.0f, 0.0f, 0.3f, 1.0f}); }
    ToyId getId() const noexcept override { return ToyId::PocketGlow; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        for (int ch = 0; ch < 2; ++ch) {
            airShelf_[ch].prepare(sr_);
            warmth_[ch].prepare(sr_);
            dc_[ch].prepare(sr_);
        }
        params_.prepare(sr_, 12.0f);
        rng_.seed(0x1566A22u);
        reset();
    }

    void reset() noexcept override {
        for (int ch = 0; ch < 2; ++ch) {
            airShelf_[ch].reset();
            warmth_[ch].reset();
            dc_[ch].reset();
            adaa_[ch].reset();
            prevDry_[ch] = 0.0f;
        }
        params_.snapToTargets();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        const bool hotBias = params_.get(2) >= 0.5f;
        const bool noisy = params_.get(3) >= 0.5f;
        const bool autoTrim = params_.get(5) >= 0.5f;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float heat = clampf(params_.next(0), 0.0f, 10.0f);
            const float mix = clampf(params_.next(1), 0.0f, 1.0f);
            const float air = clampf(params_.next(4), 0.0f, 1.0f);

            const float drive = dbToGain(heat * 2.1f + (hotBias ? 6.0f : 0.0f));
            const float trim = autoTrim ? (1.0f / std::pow(drive, 0.62f)) : 1.0f;

            if ((i & 15) == 0) {
                for (int ch = 0; ch < 2; ++ch) {
                    airShelf_[ch].setCoeffs(SvfFilter::Mode::HighShelf, 11500.0f, 0.7f, air * 5.0f);
                    warmth_[ch].setCoeffs(SvfFilter::Mode::LowShelf, 120.0f, 0.7f, 1.2f + heat * 0.2f);
                }
            }

            const float nf = noisy ? rng_.nextBipolar() * 0.0009f : 0.0f;

            float outL = inL, outR = inR;
            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                const float dry = ch == 0 ? inL : inR;
                const float dryAligned = 0.5f * (dry + prevDry_[ch]);
                prevDry_[ch] = dry;

                float x = (dry + nf) * drive;
                const float offset = hotBias ? 0.22f : 0.08f;
                x = adaa_[ch].process(x + offset) - fastTanh(offset);
                x = dc_[ch].process(x);
                x = warmth_[ch].process(x);
                x = airShelf_[ch].process(x);
                const float wet = softLimit(x * trim, 8.0f);
                if (ch == 0) outL = lerp(dryAligned, wet, mix); else outR = lerp(dryAligned, wet, mix);
            }
            if (numChannels == 1) outR = outL;
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        const float heatViz = clampf(params_.get(0), 0.0f, 10.0f);
        const float airViz = clampf(params_.get(4), 0.0f, 1.0f);
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = (static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1)) * 2.0f - 1.0f;
            const float offset = hotBias ? 0.22f : 0.08f;
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.5f + 0.45f * (fastTanh(x * (1.0f + heatViz * 0.2f) + offset) - fastTanh(offset)), 0.0f, 1.0f);
        }
        tr.finish(meters_, clampf(heatViz * 1.4f, 0.0f, 20.0f), heatViz * 0.1f, airViz);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    std::array<SvfFilter, 2> airShelf_{}, warmth_{};
    std::array<DcBlocker, 2> dc_{};
    std::array<AdaaTanh, 2> adaa_{};
    std::array<float, 2> prevDry_{};
    Rng rng_{};
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 4. GremlinDeluxe (reimagines Devil-Loc Deluxe — Shure Level-Loc M62V)
// Params: 0 Crush, 1 Crunch, 2 ReleaseFast (bool), 3 Darkness, 4 Mix,
//         5 SubGuardHz (20..250) [X-MOD], 6 SmashGate (0..1) [X-MOD]
// -----------------------------------------------------------------------------
class GremlinDeluxeProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 7;
    GremlinDeluxeProcessor() { params_.initDefaults({5.5f, 4.0f, 0.0f, 3.0f, 1.0f, 80.0f, 0.0f}); }
    ToyId getId() const noexcept override { return ToyId::GremlinDeluxe; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        for (int ch = 0; ch < 2; ++ch) {
            darkLP_[ch].prepare(sr_);
            subHP_[ch].prepare(sr_);
            subLP_[ch].prepare(sr_);
        }
        scHP_.prepare(sr_);
        fastEnv_.prepare(sr_, 0.6f, 65.0f);
        memEnv_.prepare(sr_, 12.0f, 680.0f); // Shure Level-Loc dual-time-constant program cap
        gateEnv_.prepare(sr_, 1.5f, 95.0f);
        params_.prepare(sr_, 12.0f);
        reset();
    }

    void reset() noexcept override {
        for (int ch = 0; ch < 2; ++ch) {
            darkLP_[ch].reset();
            subHP_[ch].reset();
            subLP_[ch].reset();
            crunchAdaa_[ch].reset();
        }
        scHP_.reset();
        fastEnv_.reset();
        memEnv_.reset();
        gateEnv_.reset();
        gateGain_ = 1.0f;
        params_.snapToTargets();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        const bool fastRel = params_.get(2) >= 0.5f;
        fastEnv_.setTimes(sr_, 0.7f, fastRel ? 62.0f : 240.0f);

        float peakGr = 0.0f;
        float threshLast = 0.25f, crushLast = 5.5f, makeupLast = 2.0f, crunchDriveLast = 2.0f;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            // External sidechain detector support
            const float scL = trInfo.sidechainL ? sanitize(trInfo.sidechainL[i]) : inL;
            const float scR = trInfo.sidechainR ? sanitize(trInfo.sidechainR[i]) : (trInfo.sidechainL ? scL : inR);

            const float crush = clampf(params_.next(0), 0.0f, 10.0f);
            const float crunch = clampf(params_.next(1), 0.0f, 10.0f);
            const float dark = clampf(params_.next(3), 0.0f, 10.0f);
            const float mix = clampf(params_.next(4), 0.0f, 1.0f);
            const float subHz = clampf(params_.next(5), 20.0f, 250.0f);
            const float smashGate = clampf(params_.next(6), 0.0f, 1.0f);

            if ((i & 15) == 0) {
                const float darkHz = lerp(18000.0f, 950.0f, dark * 0.1f);
                scHP_.setCoeffs(SvfFilter::Mode::HP, subHz, 0.707f);
                for (int ch = 0; ch < 2; ++ch) {
                    darkLP_[ch].setCoeffs(SvfFilter::Mode::LP, darkHz, 0.65f);
                    subHP_[ch].setCoeffs(SvfFilter::Mode::HP, subHz, 0.707f);
                    subLP_[ch].setCoeffs(SvfFilter::Mode::LP, subHz, 0.707f);
                }
            }

            const float makeup = 1.0f + crush * 0.22f;
            const float thresh = lerp(0.55f, 0.04f, crush * 0.1f);
            const float crunchDrive = dbToGain(crunch * 2.2f);
            const float gateThresh = smashGate * 0.22f;
            threshLast = thresh; crushLast = crush; makeupLast = makeup; crunchDriveLast = crunchDrive;

            const float scMono = 0.5f * (scL + scR);
            const float detIn = subHz > 25.0f ? scHP_.process(scMono) : scMono;
            const float fastLvl = fastEnv_.process(detIn);
            const float memLvl = memEnv_.process(detIn);
            // Dual-time-constant program-dependent pumping recovery
            const float lvl = fastRel ? fastLvl : std::max(fastLvl, memLvl * 0.72f);

            float gr = 1.0f;
            if (lvl > thresh && crush > 0.05f) {
                const float ratio = lerp(2.0f, 20.0f, crush * 0.1f);
                const float overDb = gainToDb(lvl / thresh);
                const float redDb = overDb * (1.0f - 1.0f / ratio);
                gr = dbToGain(-redDb);
                peakGr = std::max(peakGr, redDb);
            }

            // SmashGate linked 80s gated-room cutoff
            if (smashGate > 0.01f) {
                const float gDet = gateEnv_.process(std::fabs(detIn));
                const float targetG = gDet > gateThresh ? 1.0f : 0.0f;
                gateGain_ += (targetG > gateGain_ ? 0.06f : 0.0025f) * (targetG - gateGain_);
            } else {
                gateGain_ = 1.0f;
            }

            float outL = inL, outR = inR;
            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                const float dry = ch == 0 ? inL : inR;
                const float subClean = (subHz > 25.0f) ? subLP_[ch].process(dry) : 0.0f;
                const float body = (subHz > 25.0f) ? subHP_[ch].process(dry) : dry;
                float y = body * gr * makeup * gateGain_;
                // Post-leveler Level-Loc transistor ADAA crunch
                y = crunchAdaa_[ch].process(y * crunchDrive) / std::sqrt(std::max(1.0f, crunchDrive * 0.8f));
                y = darkLP_[ch].process(y);
                const float wet = softLimit(y + subClean * 0.72f, 8.0f);
                if (ch == 0) outL = lerp(dry, wet, mix); else outR = lerp(dry, wet, mix);
            }
            if (numChannels == 1) outR = outL;
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            float y = x;
            if (x > threshLast && crushLast > 0.05f) {
                const float ratio = lerp(2.0f, 20.0f, crushLast * 0.1f);
                y = threshLast * std::pow(x / threshLast, 1.0f / ratio);
            }
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(fastTanh(y * makeupLast * crunchDriveLast * 0.85f), 0.0f, 1.0f);
        }
        tr.finish(meters_, peakGr, clampf(peakGr / 24.0f, 0.0f, 1.0f), gateGain_);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    std::array<SvfFilter, 2> darkLP_{}, subHP_{}, subLP_{};
    SvfFilter scHP_{};
    std::array<AdaaTanh, 2> crunchAdaa_{};
    EnvelopeFollower fastEnv_{}, memEnv_{}, gateEnv_{};
    float gateGain_ = 1.0f;
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 5. Gremlin (reimagines Devil-Loc — compact 2-knob + X-MOD insert trims)
// Params: 0 Crush, 1 Crunch, 2 Mix [X-MOD], 3 SubGuard [X-MOD], 4 FastRel [X-MOD]
// -----------------------------------------------------------------------------
class GremlinProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 5;
    GremlinProcessor() { params_.initDefaults({5.0f, 3.5f, 0.65f, 0.3f, 0.0f}); }
    ToyId getId() const noexcept override { return ToyId::Gremlin; }

    void prepare(double sampleRate, int maxBlockSize) override {
        params_.prepare(sampleRate, 12.0f);
        core_.prepare(sampleRate, maxBlockSize);
    }
    void reset() noexcept override {
        params_.snapToTargets();
        core_.reset();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& t) noexcept override {
        core_.setParam(0, params_.get(0));
        core_.setParam(1, params_.get(1));
        core_.setParam(2, params_.get(4));
        core_.setParam(3, 2.2f);
        core_.setParam(4, params_.get(2));
        core_.setParam(5, lerp(20.0f, 180.0f, clampf(params_.get(3), 0.0f, 1.0f)));
        core_.setParam(6, 0.0f);
        core_.process(channels, numChannels, numSamples, t);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return core_.getMeters(); }

private:
    RealtimeParamBank<kNumParams> params_{};
    GremlinDeluxeProcessor core_{};
};

} // namespace

std::unique_ptr<ToyProcessor> createGuillotine() { return std::make_unique<GuillotineProcessor>(); }
std::unique_ptr<ToyProcessor> createGlowTube() { return std::make_unique<GlowTubeProcessor>(); }
std::unique_ptr<ToyProcessor> createPocketGlow() { return std::make_unique<PocketGlowProcessor>(); }
std::unique_ptr<ToyProcessor> createGremlinDeluxe() { return std::make_unique<GremlinDeluxeProcessor>(); }
std::unique_ptr<ToyProcessor> createGremlin() { return std::make_unique<GremlinProcessor>(); }

} // namespace toys::internal
