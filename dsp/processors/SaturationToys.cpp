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
float evalAnalogCircuit(float x, int model) noexcept {
    switch (model) {
        case 0: { // A: Soft magnetic tape + subtle even warmth
            const float asym = x + 0.14f * x * x / (1.0f + std::fabs(x));
            return fastTanh(asym * 1.15f);
        }
        case 1: { // E: Germanium soft-knee with slight crossover edge
            const float g = x * 1.25f;
            return fastTanh(g - 0.12f * g * g * std::copysign(1.0f, g) / (1.0f + std::fabs(g)));
        }
        case 2: { // N: Thick Neve iron transformer compression
            const float y = x * 1.1f;
            const float cubic = y - (1.0f / 3.0f) * clampf(y, -1.5f, 1.5f) * clampf(y, -1.5f, 1.5f) * clampf(y, -1.5f, 1.5f) * 0.25f;
            return fastTanh(cubic * 1.2f) * 0.96f;
        }
        case 3: { // T: Asymmetric starved triode
            const float pos = x >= 0.0f ? (1.0f - std::exp(-1.55f * x)) : 0.0f;
            const float neg = x < 0.0f ? -(1.0f - std::exp(0.95f * x)) * 1.12f : 0.0f;
            return fastTanh((pos + neg) * 1.05f);
        }
        case 4:
        default: { // P: Aggressive odd-harmonic pentode clip
            const float s = clampf(x * 1.45f, -3.5f, 3.5f);
            return s / std::sqrt(1.0f + s * s * 0.9f);
        }
    }
}

float evalMorphedCircuit(float x, float modelPos) noexcept {
    const float pos = clampf(modelPos, 0.0f, 4.0f);
    const int i0 = clampi(static_cast<int>(std::floor(pos)), 0, 4);
    const int i1 = clampi(i0 + 1, 0, 4);
    const float t = pos - static_cast<float>(i0);
    return lerp(evalAnalogCircuit(x, i0), evalAnalogCircuit(x, i1), t);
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
    GuillotineProcessor() {
        p_ = {0.0f, 3.5f, 0.0f, 20.0f, 0.0f, 0.0f, 20000.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f};
    }

    ToyId getId() const noexcept override { return ToyId::Guillotine; }

    void prepare(double sampleRate, int /*maxBlockSize*/) override {
        sr_ = std::max(8000.0, sampleRate);
        for (int ch = 0; ch < 2; ++ch) {
            lowCut_[ch].prepare(sr_);
            lowCut2_[ch].prepare(sr_);
            highCut_[ch].prepare(sr_);
            highCut2_[ch].prepare(sr_);
            toneLow_[ch].prepare(sr_);
            toneHigh_[ch].prepare(sr_);
            dc_[ch].prepare(sr_);
            osA_[ch].reset();
            osB_[ch].reset();
        }
        fastEnv_.prepare(sr_, 1.2f, 25.0f);
        slowEnv_.prepare(sr_, 22.0f, 140.0f);
        smDrive_.prepare(sr_, 12.0f);
        smOut_.prepare(sr_, 12.0f);
        smMix_.prepare(sr_, 12.0f);
        smDrive_.setCurrentAndTarget(p_[1]);
        smOut_.setCurrentAndTarget(dbToGain(p_[8]));
        smMix_.setCurrentAndTarget(p_[10]);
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
            dc_[ch].reset();
            osA_[ch].reset();
            osB_[ch].reset();
        }
        fastEnv_.reset();
        slowEnv_.reset();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const bool punish = p_[2] >= 0.5f;
        const bool thump = p_[4] >= 0.5f;
        const bool steep = p_[7] >= 0.5f;
        const bool autoGain = p_[9] >= 0.5f;
        const int osMode = clampi(static_cast<int>(std::round(p_[13])), 0, 2);
        const float modelPos = clampf(p_[0] + p_[11], 0.0f, 4.0f);
        const float lowCutHz = clampf(p_[3], 20.0f, 500.0f);
        const float highCutHz = clampf(p_[6], 1500.0f, 22000.0f);
        const float tone = clampf(p_[5], -1.0f, 1.0f);
        const float transGuard = clampf(p_[12], -1.0f, 1.0f);

        smDrive_.setTarget(clampf(p_[1], 0.0f, 10.0f));
        smOut_.setTarget(dbToGain(clampf(p_[8], -24.0f, 24.0f)));
        smMix_.setTarget(clampf(p_[10], 0.0f, 1.0f));

        for (int ch = 0; ch < 2; ++ch) {
            lowCut_[ch].setCoeffs(SvfFilter::Mode::HP, lowCutHz, thump ? 1.85f : 0.707f);
            lowCut2_[ch].setCoeffs(SvfFilter::Mode::HP, lowCutHz, 0.707f);
            highCut_[ch].setCoeffs(SvfFilter::Mode::LP, highCutHz, 0.707f);
            highCut2_[ch].setCoeffs(SvfFilter::Mode::LP, highCutHz, 0.707f);
            toneLow_[ch].setCoeffs(SvfFilter::Mode::LowShelf, 420.0f, 0.65f, -tone * 5.5f);
            toneHigh_[ch].setCoeffs(SvfFilter::Mode::HighShelf, 2400.0f, 0.65f, tone * 5.5f);
        }

        float driveMeter = 0.0f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float drvKnob = smDrive_.next();
            const float outGain = smOut_.next();
            const float mix = smMix_.next();

            // Transient detector for Transient Guard X-MOD
            const float monoAbs = 0.5f * (std::fabs(inL) + std::fabs(inR));
            const float eFast = fastEnv_.process(monoAbs);
            const float eSlow = slowEnv_.process(monoAbs);
            const float trans = clampf((eFast - eSlow) * 6.0f, 0.0f, 1.0f);
            const float guardFactor = std::pow(2.0f, trans * transGuard * 1.6f); // -1 ducks drive on attacks, +1 slams attacks

            const float baseDriveGain = dbToGain(drvKnob * 2.7f + (punish ? 18.0f : 0.0f)) * guardFactor;
            const float compGain = autoGain ? (1.0f / std::sqrt(std::max(1.0f, baseDriveGain * 0.85f))) : 1.0f;

            auto shapeFn = [modelPos, baseDriveGain](float s) noexcept {
                return evalMorphedCircuit(s * baseDriveGain, modelPos);
            };

            float outL = inL;
            float outR = inR;
            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                float x = (ch == 0) ? inL : inR;
                if (lowCutHz > 21.0f || thump) {
                    x = lowCut_[ch].process(x);
                    if (thump) x = lowCut2_[ch].process(x * 1.15f);
                }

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
                sat = toneLow_[ch].process(sat);
                sat = toneHigh_[ch].process(sat);
                if (highCutHz < 19900.0f) {
                    sat = highCut_[ch].process(sat);
                    if (steep) sat = highCut2_[ch].process(sat);
                }

                const float wet = softLimit(sat * compGain * outGain, 8.0f);
                const float dry = (ch == 0) ? inL : inR;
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
            const float g = dbToGain(p_[1] * 2.7f + (punish ? 18.0f : 0.0f)) * 0.65f;
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.5f + 0.45f * evalMorphedCircuit(x * g, modelPos), 0.0f, 1.0f);
        }
        const float driveDb = clampf(gainToDb(std::max(1.0f, driveMeter)) * 0.6f, 0.0f, 24.0f);
        tr.finish(meters_, driveDb, clampf(p_[1] * 0.1f, 0.0f, 1.0f), modelPos / 4.0f);
    }

    void setParam(int index, float value) noexcept override {
        if (index >= 0 && index < kNumParams) p_[static_cast<size_t>(index)] = value;
    }
    float getParam(int index) const noexcept override {
        return (index >= 0 && index < kNumParams) ? p_[static_cast<size_t>(index)] : 0.0f;
    }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    std::array<float, kNumParams> p_{};
    std::array<SvfFilter, 2> lowCut_{}, lowCut2_{}, highCut_{}, highCut2_{}, toneLow_{}, toneHigh_{};
    std::array<DcBlocker, 2> dc_{};
    std::array<Oversampler2x, 2> osA_{}, osB_{};
    EnvelopeFollower fastEnv_{}, slowEnv_{};
    SmoothedValue smDrive_{}, smOut_{}, smMix_{};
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
        p_ = {4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.25f, 0.35f};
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
        rng_.seed(0x1567A11u);
        reset();
    }

    void reset() noexcept override {
        for (int ch = 0; ch < 2; ++ch) {
            bass_[ch].reset();
            treble_[ch].reset();
            dc_[ch].reset();
        }
        sagEnv_.reset();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const float inDb = clampf(p_[0], 0.0f, 10.0f) * 2.4f + (p_[4] >= 0.5f ? 10.0f : 0.0f);
        const float inGain = dbToGain(inDb);
        const float outGain = dbToGain(clampf(p_[1], -24.0f, 24.0f));
        const float bassDb = clampf(p_[2], -12.0f, 12.0f);
        const float trebDb = clampf(p_[3], -12.0f, 12.0f);
        const bool noisy = p_[5] >= 0.5f;
        const float mix = clampf(p_[6], 0.0f, 1.0f);
        const float sagAmt = clampf(p_[7], 0.0f, 1.0f);
        const float bias = clampf(p_[8], 0.0f, 1.0f);

        for (int ch = 0; ch < 2; ++ch) {
            // Interactive Altec passive tube shelving
            bass_[ch].setCoeffs(SvfFilter::Mode::LowShelf, 140.0f, 0.58f, bassDb - trebDb * 0.12f);
            treble_[ch].setCoeffs(SvfFilter::Mode::HighShelf, 3800.0f, 0.58f, trebDb - bassDb * 0.08f);
        }

        float maxSag = 0.0f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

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
                float x = ((ch == 0 ? inL : inR) + noiseFloor) * inGain;
                // Stage 1: input triode
                const float dcBias = bias * 0.28f;
                x = fastTanh((x + dcBias) * (0.9f + bias * 0.6f)) - fastTanh(dcBias);
                x = bass_[ch].process(x);
                x = treble_[ch].process(x);
                // Stage 2: output tube with rail sag
                x = fastTanh((x * 1.15f) / std::max(0.45f, railScale)) * railScale;
                x = dc_[ch].process(x);
                const float wet = softLimit(x * (outGain / std::pow(inGain, 0.45f)), 8.0f);
                const float dry = ch == 0 ? inL : inR;
                if (ch == 0) outL = lerp(dry, wet, mix);
                else outR = lerp(dry, wet, mix);
            }
            if (numChannels == 1) outR = outL;

            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = (static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1)) * 2.0f - 1.0f;
            const float b = bias * 0.28f;
            const float y = fastTanh((x * 1.8f + b)) - fastTanh(b);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.5f + 0.45f * y, 0.0f, 1.0f);
        }
        tr.finish(meters_, maxSag * 18.0f, maxSag, bias);
    }

    void setParam(int index, float value) noexcept override {
        if (index >= 0 && index < kNumParams) p_[static_cast<size_t>(index)] = value;
    }
    float getParam(int index) const noexcept override {
        return (index >= 0 && index < kNumParams) ? p_[static_cast<size_t>(index)] : 0.0f;
    }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    std::array<float, kNumParams> p_{};
    std::array<SvfFilter, 2> bass_{}, treble_{};
    std::array<DcBlocker, 2> dc_{};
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
    PocketGlowProcessor() { p_ = {3.5f, 1.0f, 0.0f, 0.0f, 0.3f, 1.0f}; }
    ToyId getId() const noexcept override { return ToyId::PocketGlow; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        for (int ch = 0; ch < 2; ++ch) {
            airShelf_[ch].prepare(sr_);
            warmth_[ch].prepare(sr_);
            dc_[ch].prepare(sr_);
        }
        rng_.seed(0x1566A22u);
        reset();
    }

    void reset() noexcept override {
        for (int ch = 0; ch < 2; ++ch) {
            airShelf_[ch].reset();
            warmth_[ch].reset();
            dc_[ch].reset();
        }
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const float heat = clampf(p_[0], 0.0f, 10.0f);
        const float mix = clampf(p_[1], 0.0f, 1.0f);
        const bool hotBias = p_[2] >= 0.5f;
        const bool noisy = p_[3] >= 0.5f;
        const float air = clampf(p_[4], 0.0f, 1.0f);
        const bool autoTrim = p_[5] >= 0.5f;

        const float drive = dbToGain(heat * 2.1f + (hotBias ? 6.0f : 0.0f));
        const float trim = autoTrim ? (1.0f / std::pow(drive, 0.62f)) : 1.0f;

        for (int ch = 0; ch < 2; ++ch) {
            airShelf_[ch].setCoeffs(SvfFilter::Mode::HighShelf, 11500.0f, 0.7f, air * 5.0f);
            warmth_[ch].setCoeffs(SvfFilter::Mode::LowShelf, 120.0f, 0.7f, 1.2f + heat * 0.2f);
        }

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);
            const float nf = noisy ? rng_.nextBipolar() * 0.0009f : 0.0f;

            float outL = inL, outR = inR;
            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                const float dry = ch == 0 ? inL : inR;
                float x = (dry + nf) * drive;
                const float offset = hotBias ? 0.22f : 0.08f;
                x = fastTanh(x + offset) - fastTanh(offset);
                x = dc_[ch].process(x);
                x = warmth_[ch].process(x);
                x = airShelf_[ch].process(x);
                const float wet = softLimit(x * trim, 8.0f);
                if (ch == 0) outL = lerp(dry, wet, mix); else outR = lerp(dry, wet, mix);
            }
            if (numChannels == 1) outR = outL;
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = (static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1)) * 2.0f - 1.0f;
            const float offset = hotBias ? 0.22f : 0.08f;
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.5f + 0.45f * (fastTanh(x * (1.0f + heat * 0.2f) + offset) - fastTanh(offset)), 0.0f, 1.0f);
        }
        tr.finish(meters_, clampf(heat * 1.4f, 0.0f, 20.0f), heat * 0.1f, air);
    }

    void setParam(int index, float value) noexcept override {
        if (index >= 0 && index < kNumParams) p_[static_cast<size_t>(index)] = value;
    }
    float getParam(int index) const noexcept override {
        return (index >= 0 && index < kNumParams) ? p_[static_cast<size_t>(index)] : 0.0f;
    }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    std::array<float, kNumParams> p_{};
    std::array<SvfFilter, 2> airShelf_{}, warmth_{};
    std::array<DcBlocker, 2> dc_{};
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
    GremlinDeluxeProcessor() { p_ = {5.5f, 4.0f, 0.0f, 3.0f, 1.0f, 80.0f, 0.0f}; }
    ToyId getId() const noexcept override { return ToyId::GremlinDeluxe; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        for (int ch = 0; ch < 2; ++ch) {
            darkLP_[ch].prepare(sr_);
            subHP_[ch].prepare(sr_);
            subLP_[ch].prepare(sr_);
        }
        scHP_.prepare(sr_);
        env_.prepare(sr_, 0.6f, 220.0f);
        gateEnv_.prepare(sr_, 1.5f, 95.0f);
        reset();
    }

    void reset() noexcept override {
        for (int ch = 0; ch < 2; ++ch) {
            darkLP_[ch].reset();
            subHP_[ch].reset();
            subLP_[ch].reset();
        }
        scHP_.reset();
        env_.reset();
        gateEnv_.reset();
        gateGain_ = 1.0f;
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const float crush = clampf(p_[0], 0.0f, 10.0f);
        const float crunch = clampf(p_[1], 0.0f, 10.0f);
        const bool fastRel = p_[2] >= 0.5f;
        const float dark = clampf(p_[3], 0.0f, 10.0f);
        const float mix = clampf(p_[4], 0.0f, 1.0f);
        const float subHz = clampf(p_[5], 20.0f, 250.0f);
        const float smashGate = clampf(p_[6], 0.0f, 1.0f);

        env_.setTimes(sr_, 0.8f, fastRel ? 65.0f : 380.0f);
        const float darkHz = lerp(18000.0f, 950.0f, dark * 0.1f);
        scHP_.setCoeffs(SvfFilter::Mode::HP, subHz, 0.707f);
        for (int ch = 0; ch < 2; ++ch) {
            darkLP_[ch].setCoeffs(SvfFilter::Mode::LP, darkHz, 0.65f);
            subHP_[ch].setCoeffs(SvfFilter::Mode::HP, subHz, 0.707f);
            subLP_[ch].setCoeffs(SvfFilter::Mode::LP, subHz, 0.707f);
        }

        const float makeup = 1.0f + crush * 0.22f;
        const float thresh = lerp(0.55f, 0.04f, crush * 0.1f);
        const float crunchDrive = dbToGain(crunch * 2.2f);
        const float gateThresh = smashGate * 0.22f;

        float peakGr = 0.0f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float detIn = subHz > 25.0f ? scHP_.process(0.5f * (inL + inR)) : 0.5f * (inL + inR);
            const float lvl = env_.process(detIn);
            // Extreme FET/diode limiting gain law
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
                // Post-leveler Level-Loc transistor crunch
                y = fastTanh(y * crunchDrive) / std::sqrt(std::max(1.0f, crunchDrive * 0.8f));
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
            const float lvl = x;
            float y = lvl;
            if (lvl > thresh && crush > 0.05f) {
                const float ratio = lerp(2.0f, 20.0f, crush * 0.1f);
                y = thresh * std::pow(lvl / thresh, 1.0f / ratio);
            }
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(fastTanh(y * makeup * crunchDrive * 0.85f), 0.0f, 1.0f);
        }
        tr.finish(meters_, peakGr, clampf(peakGr / 24.0f, 0.0f, 1.0f), gateGain_);
    }

    void setParam(int index, float value) noexcept override {
        if (index >= 0 && index < kNumParams) p_[static_cast<size_t>(index)] = value;
    }
    float getParam(int index) const noexcept override {
        return (index >= 0 && index < kNumParams) ? p_[static_cast<size_t>(index)] : 0.0f;
    }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    std::array<float, kNumParams> p_{};
    std::array<SvfFilter, 2> darkLP_{}, subHP_{}, subLP_{};
    SvfFilter scHP_{};
    EnvelopeFollower env_{}, gateEnv_{};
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
    GremlinProcessor() { p_ = {5.0f, 3.5f, 0.65f, 0.3f, 0.0f}; }
    ToyId getId() const noexcept override { return ToyId::Gremlin; }

    void prepare(double sampleRate, int maxBlockSize) override {
        core_.prepare(sampleRate, maxBlockSize);
    }
    void reset() noexcept override { core_.reset(); }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& t) noexcept override {
        core_.setParam(0, p_[0]);
        core_.setParam(1, p_[1]);
        core_.setParam(2, p_[4]);
        core_.setParam(3, 2.2f);
        core_.setParam(4, p_[2]);
        core_.setParam(5, lerp(20.0f, 180.0f, clampf(p_[3], 0.0f, 1.0f)));
        core_.setParam(6, 0.0f);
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

private:
    std::array<float, kNumParams> p_{};
    GremlinDeluxeProcessor core_{};
};

} // namespace

std::unique_ptr<ToyProcessor> createGuillotine() { return std::make_unique<GuillotineProcessor>(); }
std::unique_ptr<ToyProcessor> createGlowTube() { return std::make_unique<GlowTubeProcessor>(); }
std::unique_ptr<ToyProcessor> createPocketGlow() { return std::make_unique<PocketGlowProcessor>(); }
std::unique_ptr<ToyProcessor> createGremlinDeluxe() { return std::make_unique<GremlinDeluxeProcessor>(); }
std::unique_ptr<ToyProcessor> createGremlin() { return std::make_unique<GremlinProcessor>(); }

} // namespace toys::internal
