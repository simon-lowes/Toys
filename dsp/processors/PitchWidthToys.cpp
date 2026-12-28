#include "ToyFactories.h"
#include "toys/DspPrimitives.h"

#include <array>
#include <cmath>

namespace toys::internal {
using namespace toys::dsp;

namespace {

// Lightweight zero-crossing pitch detector & scale quantizer for AlterKid
float quantizeMidiNote(float midi, int scaleMode) noexcept {
    // scaleMode: 0=Chromatic, 1=Major (C), 2=Minor (A/C)
    if (scaleMode == 0) return std::round(midi);
    const int base = static_cast<int>(std::floor(midi / 12.0f)) * 12;
    const float pc = midi - static_cast<float>(base);
    static constexpr std::array<int, 7> kMaj = {0, 2, 4, 5, 7, 9, 11};
    static constexpr std::array<int, 7> kMin = {0, 2, 3, 5, 7, 8, 10};
    const auto& scale = (scaleMode == 1) ? kMaj : kMin;
    float best = static_cast<float>(base + scale[0]);
    float bestDist = 99.0f;
    for (int oct = -1; oct <= 1; ++oct) {
        for (int note : scale) {
            const float cand = static_cast<float>(base + oct * 12 + note);
            const float d = std::fabs(cand - midi);
            if (d < bestDist) {
                bestDist = d;
                best = cand;
            }
        }
    }
    (void)pc;
    return best;
}

// -----------------------------------------------------------------------------
// 14. AlterKid (reimagines Little AlterBoy)
// Params:
// 0: Pitch (-12..12 st)
// 1: Formant (-12..12 st)
// 2: Link (bool)
// 3: Mode (0=Transpose, 1=Quantize, 2=Robot)
// 4: Drive (0..10)
// 5: Mix (0..1)
// 6: ScaleLock (0=Chromatic, 1=Major, 2=Minor) [X-MOD]
// 7: TwinHarmony (0=Off, 1=-12, 2=+7, 3=+12) [X-MOD]
// 8: TwinMix (0..1) [X-MOD]
// -----------------------------------------------------------------------------
class AlterKidProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 9;
    AlterKidProcessor() { p_ = {0.0f, 0.0f, 0.0f, 0.0f, 1.5f, 1.0f, 0.0f, 0.0f, 0.0f}; }
    ToyId getId() const noexcept override { return ToyId::AlterKid; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        shifterMain_.prepare(sr_, 0.5f);
        shifterHarm_.prepare(sr_, 0.5f);
        for (int ch = 0; ch < 2; ++ch) {
            formant1_[ch].prepare(sr_);
            formant2_[ch].prepare(sr_);
            formant3_[ch].prepare(sr_);
        }
        reset();
    }

    void reset() noexcept override {
        shifterMain_.reset();
        shifterHarm_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            formant1_[ch].reset();
            formant2_[ch].reset();
            formant3_[ch].reset();
        }
        prevSample_ = 0.0f;
        periodSamples_ = static_cast<float>(sr_) / 220.0f;
        samplesSinceCross_ = 0;
        detectedHz_ = 220.0f;
        robotPhase_ = 0.0f;
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const float pitchKnob = clampf(p_[0], -12.0f, 12.0f);
        const bool linked = p_[2] >= 0.5f;
        const float formantKnob = linked ? pitchKnob : clampf(p_[1], -12.0f, 12.0f);
        const int mode = clampi(static_cast<int>(std::round(p_[3])), 0, 2);
        const float drive = dbToGain(clampf(p_[4], 0.0f, 10.0f) * 1.8f);
        const float mix = clampf(p_[5], 0.0f, 1.0f);
        const int scaleMode = clampi(static_cast<int>(std::round(p_[6])), 0, 2);
        const int harmIdx = clampi(static_cast<int>(std::round(p_[7])), 0, 3);
        const float harmMix = clampf(p_[8], 0.0f, 1.0f);

        static constexpr std::array<float, 4> kHarmSemi = {0.0f, -12.0f, 7.0f, 12.0f};
        const float harmOffset = kHarmSemi[static_cast<size_t>(harmIdx)];

        // Formant spectral tilt/resonant bandpass bank
        const float fScale = std::pow(2.0f, formantKnob * (1.0f / 12.0f));
        const float f1 = clampf(520.0f * fScale, 140.0f, 2200.0f);
        const float f2 = clampf(1450.0f * fScale, 400.0f, 5200.0f);
        const float f3 = clampf(2900.0f * fScale, 800.0f, 9500.0f);
        const float formantAmount = clampf(std::fabs(formantKnob) / 12.0f, 0.0f, 1.0f);

        for (int ch = 0; ch < 2; ++ch) {
            formant1_[ch].setCoeffs(SvfFilter::Mode::Bell, f1, 1.6f, formantKnob * 0.45f);
            formant2_[ch].setCoeffs(SvfFilter::Mode::Bell, f2, 1.8f, formantKnob * 0.55f);
            formant3_[ch].setCoeffs(SvfFilter::Mode::HighShelf, f3, 0.7f, formantKnob * 0.45f);
        }

        const float robotMidi = trInfo.midiNote >= 0 ? static_cast<float>(trInfo.midiNote) : (60.0f + pitchKnob);
        const float robotFreq = midiToFreq(robotMidi);

        float lastShift = pitchKnob;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            // Fast monophonic positive-slope zero-crossing pitch detector
            const float mono = 0.5f * (inL + inR);
            ++samplesSinceCross_;
            if (prevSample_ <= 0.0f && mono > 0.0f && samplesSinceCross_ > static_cast<int>(sr_ / 1200.0)) {
                if (samplesSinceCross_ < static_cast<int>(sr_ / 55.0)) {
                    const float inst = static_cast<float>(samplesSinceCross_);
                    periodSamples_ = lerp(periodSamples_, inst, 0.25f);
                    detectedHz_ = clampf(static_cast<float>(sr_) / std::max(16.0f, periodSamples_), 55.0f, 1200.0f);
                }
                samplesSinceCross_ = 0;
            }
            prevSample_ = mono;

            float effPitch = pitchKnob;
            if (mode == 1) { // Quantize hard-tune
                const float detMidi = freqToMidi(detectedHz_);
                const float targetMidi = quantizeMidiNote(detMidi + pitchKnob, scaleMode);
                effPitch = clampf(targetMidi - detMidi, -12.0f, 12.0f);
            } else if (mode == 2) { // Robot pitch lock
                const float detMidi = freqToMidi(detectedHz_);
                effPitch = clampf(robotMidi - detMidi, -24.0f, 24.0f);
            }
            lastShift = effPitch;

            // True-stereo phase-coherent granular pitch shifter (smaller 38 ms window for tight vocal transients)
            shifterMain_.writeInput(inL, inR);
            shifterHarm_.writeInput(inL, inR);

            float pL = 0.0f, pR = 0.0f;
            shifterMain_.readShifted(pL, pR, effPitch, 38.0f, 4.0f, false, 0.0f);

            if (mode == 2) {
                // Blend pitched buzzy vocal-robot ring modulation synced to MIDI / Pitch knob
                robotPhase_ += robotFreq / static_cast<float>(sr_);
                if (robotPhase_ >= 1.0f) robotPhase_ -= 1.0f;
                const float carrier = std::sin(kTwoPi * robotPhase_) * 0.65f +
                                      (robotPhase_ < 0.5f ? 0.35f : -0.35f);
                pL = lerp(pL, mono * (0.45f + 0.9f * carrier), 0.55f);
                pR = lerp(pR, mono * (0.45f + 0.9f * carrier), 0.55f);
            }

            if (harmIdx > 0 && harmMix > 0.01f) {
                float hL = 0.0f, hR = 0.0f;
                shifterHarm_.readShifted(hL, hR, effPitch + harmOffset, 46.0f, 12.0f, false, 0.2f);
                pL = lerp(pL, pL * 0.72f + hL * 0.58f, harmMix);
                pR = lerp(pR, pR * 0.72f + hR * 0.58f, harmMix);
            }

            // Formant spectral shifting
            if (formantAmount > 0.01f) {
                pL = formant3_[0].process(formant2_[0].process(formant1_[0].process(pL)));
                pR = formant3_[1].process(formant2_[1].process(formant1_[1].process(pR)));
            }

            // Classic tube Drive output stage
            const float wetL = softLimit(fastTanh(pL * drive) / std::sqrt(drive), 8.0f);
            const float wetR = softLimit(fastTanh(pR * drive) / std::sqrt(drive), 8.0f);

            const float outL = lerp(inL, wetL, mix);
            const float outR = lerp(inR, wetR, mix);
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        // Visualize formant / pitch profile
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float fc = 0.2f + 0.6f * ((formantKnob + 12.0f) / 24.0f);
            const float pPos = 0.5f + 0.35f * (lastShift / 12.0f);
            const float bump1 = 0.55f * std::exp(-(t - fc) * (t - fc) * 24.0f);
            const float bump2 = 0.45f * std::exp(-(t - pPos) * (t - pPos) * 40.0f);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.18f + bump1 + bump2, 0.0f, 1.0f);
        }
        tr.finish(meters_, clampf(p_[4] * 1.2f, 0.0f, 16.0f), (lastShift + 12.0f) / 24.0f, detectedHz_);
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
    StereoGrainShifter shifterMain_{}, shifterHarm_{};
    std::array<SvfFilter, 2> formant1_{}, formant2_{}, formant3_{};
    float prevSample_ = 0.0f;
    float periodSamples_ = 218.0f;
    int samplesSinceCross_ = 0;
    float detectedHz_ = 220.0f;
    float robotPhase_ = 0.0f;
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 15. WideShift (reimagines MicroShift — H3000/AMS stereo ADT doubler)
// Params: 0 Style (0=I, 1=II, 2=III), 1 Mix, 2 FocusHz (80..2000),
//         3 Delay (0=Tight..1=Loose), 4 Detune (0..1),
//         5 MonoSafe (0..1) [X-MOD]
// -----------------------------------------------------------------------------
class WideShiftProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 6;
    WideShiftProcessor() { p_ = {0.0f, 0.65f, 160.0f, 0.45f, 0.55f, 0.6f}; }
    ToyId getId() const noexcept override { return ToyId::WideShift; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        shiftL_.prepare(sr_, 0.35f);
        shiftR_.prepare(sr_, 0.35f);
        for (int ch = 0; ch < 2; ++ch) {
            focusLP_[ch].prepare(sr_);
            focusHP_[ch].prepare(sr_);
        }
        apMonoL_.reset();
        apMonoR_.reset();
        reset();
    }

    void reset() noexcept override {
        shiftL_.reset();
        shiftR_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            focusLP_[ch].reset();
            focusHP_[ch].reset();
        }
        apMonoL_.reset();
        apMonoR_.reset();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const int style = clampi(static_cast<int>(std::round(p_[0])), 0, 2);
        const float mix = clampf(p_[1], 0.0f, 1.0f);
        const float focusHz = clampf(p_[2], 80.0f, 2000.0f);
        const float delay01 = clampf(p_[3], 0.0f, 1.0f);
        const float detune01 = clampf(p_[4], 0.0f, 1.0f);
        const float monoSafe = clampf(p_[5], 0.0f, 1.0f);

        // Classic 80s pitch/delay offsets for Styles I, II, III
        static constexpr std::array<float, 3> kBaseCents = {9.0f, 16.0f, 26.0f};
        static constexpr std::array<float, 3> kBaseDelayL = {8.5f, 13.0f, 21.0f};
        static constexpr std::array<float, 3> kBaseDelayR = {13.5f, 22.0f, 34.0f};

        const float cents = kBaseCents[static_cast<size_t>(style)] * lerp(0.25f, 1.75f, detune01);
        const float semi = cents * 0.01f;
        const float delL = kBaseDelayL[static_cast<size_t>(style)] * lerp(0.45f, 1.65f, delay01);
        const float delR = kBaseDelayR[static_cast<size_t>(style)] * lerp(0.45f, 1.65f, delay01);

        for (int ch = 0; ch < 2; ++ch) {
            focusLP_[ch].setCoeffs(SvfFilter::Mode::LP, focusHz, 0.707f);
            focusHP_[ch].setCoeffs(SvfFilter::Mode::HP, focusHz, 0.707f);
        }

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            // Split around Focus crossover so low-end stays mono & solid
            const float lowL = focusLP_[0].process(inL);
            const float lowR = focusLP_[1].process(inR);
            const float hiL = focusHP_[0].process(inL);
            const float hiR = focusHP_[1].process(inR);

            shiftL_.writeInput(hiL, hiL);
            shiftR_.writeInput(hiR, hiR);

            float dL1 = 0.0f, dL2 = 0.0f, dR1 = 0.0f, dR2 = 0.0f;
            shiftL_.readShifted(dL1, dL2, +semi, 42.0f, delL, false, 0.0f);
            shiftR_.readShifted(dR1, dR2, -semi, 44.0f, delR, false, 0.0f);

            // MonoSafe Guard: anchor Mid to phase-coherent dry signal and put orthogonal micro-pitch spread on Side
            // so summing L+R to mono yields near-zero hollow comb cancellation!
            const float pMid = 0.5f * (dL1 + dR1);
            const float pSideRaw = 0.5f * (dL1 - dR1);
            const float pSideSafe = apMonoL_.process(dL1, 0.42f) - apMonoR_.process(dR1, -0.42f);
            const float side = lerp(pSideRaw, 0.58f * pSideSafe, monoSafe);
            const float dryMid = 0.5f * (hiL + hiR);
            const float safeMid = lerp(pMid, dryMid, monoSafe);

            const float wHiL = safeMid + side * 1.25f;
            const float wHiR = safeMid - side * 1.25f;

            const float wetL = softLimit(lowL + wHiL, 6.0f);
            const float wetR = softLimit(lowR + wHiR, 6.0f);
            const float outL = lerp(inL, wetL, mix);
            const float outR = lerp(inR, wetR, mix);
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        // Stereo width spread curve
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = (static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1)) * 2.0f - 1.0f;
            const float spread = lerp(0.25f, 1.0f, mix * detune01);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.2f + 0.7f * std::exp(-(x * x) / (0.12f + spread * 0.65f)), 0.0f, 1.0f);
        }
        tr.finish(meters_, 0.0f, monoSafe, cents / 45.0f);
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
    StereoGrainShifter shiftL_{}, shiftR_{};
    std::array<SvfFilter, 2> focusLP_{}, focusHP_{};
    AllPassStage apMonoL_{}, apMonoR_{};
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 16. PocketShift (reimagines Little MicroShift)
// Params: 0 Style (0=I,1=II,2=III), 1 Mix,
//         2 BassFocus (0..1) [X-MOD], 3 MonoAudition (bool) [X-MOD]
// -----------------------------------------------------------------------------
class PocketShiftProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 4;
    PocketShiftProcessor() { p_ = {1.0f, 0.55f, 0.5f, 0.0f}; }
    ToyId getId() const noexcept override { return ToyId::PocketShift; }

    void prepare(double sampleRate, int maxBlockSize) override { core_.prepare(sampleRate, maxBlockSize); }
    void reset() noexcept override { core_.reset(); }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& t) noexcept override {
        core_.setParam(0, p_[0]);
        core_.setParam(1, p_[1]);
        core_.setParam(2, lerp(60.0f, 650.0f, clampf(p_[2], 0.0f, 1.0f)));
        core_.setParam(3, 0.5f);
        core_.setParam(4, 0.6f);
        core_.setParam(5, 0.7f);
        core_.process(channels, numChannels, numSamples, t);

        if (p_[3] >= 0.5f && numChannels > 1) {
            for (int i = 0; i < numSamples; ++i) {
                const float m = 0.5f * (channels[0][i] + channels[1][i]);
                channels[0][i] = channels[1][i] = m;
            }
        }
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
    WideShiftProcessor core_{};
};

} // namespace

std::unique_ptr<ToyProcessor> createAlterKid() { return std::make_unique<AlterKidProcessor>(); }
std::unique_ptr<ToyProcessor> createWideShift() { return std::make_unique<WideShiftProcessor>(); }
std::unique_ptr<ToyProcessor> createPocketShift() { return std::make_unique<PocketShiftProcessor>(); }

} // namespace toys::internal
