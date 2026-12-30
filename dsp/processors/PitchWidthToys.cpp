#include "ToyFactories.h"
#include "toys/DspPrimitives.h"

#include <array>
#include <cmath>
#include <vector>

namespace toys::internal {
using namespace toys::dsp;

namespace {

float quantizeMidiNote(float midi, int scaleMode) noexcept {
    // scaleMode: 0=Chromatic, 1=Major (C), 2=Minor (A/C)
    if (scaleMode == 0) return std::round(midi);
    const int base = static_cast<int>(std::floor(midi / 12.0f)) * 12;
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
    return best;
}

// Real-time sample-rate-adaptive amortized YIN vocal pitch tracker (no periodic hop spikes!)
struct YinPitchTracker {
    static constexpr int kBufSize = 2048;
    static constexpr int kMask = kBufSize - 1;
    static constexpr int kHop = 64;
    static constexpr int kMaxLag = 512; // @ ~16 kHz decimated covers down to ~31 Hz

    std::array<float, kBufSize> ring{};
    std::array<float, kMaxLag> diff{};
    std::array<float, kMaxLag> cmnd{};
    int writeIdx = 0;
    int snapWriteIdx = 0;
    int hopCounter = 0;
    int decFactor = 3;
    int decCount = 0;
    float decAcc = 0.0f;
    double sr = 48000.0;
    double decSr = 16000.0;
    int minTau = 14;
    int maxTau = 290;
    int winLen = 320;
    int nextTau = 1;
    float runSum = 0.0f;
    bool frameActive = false;
    float detectedHz = 220.0f;
    float voicedConf = 0.0f;

    void prepare(double sampleRate) noexcept {
        sr = std::max(8000.0, sampleRate);
        decFactor = std::max(1, static_cast<int>(std::round(sr / 16000.0)));
        decSr = sr / static_cast<double>(decFactor);
        minTau = clampi(static_cast<int>(decSr / 1100.0), 4, kMaxLag - 4);
        maxTau = clampi(static_cast<int>(decSr / 55.0), minTau + 4, kMaxLag - 2);
        winLen = std::min(320, kBufSize - maxTau - kHop - 8);
        reset();
    }

    void reset() noexcept {
        ring.fill(0.0f);
        diff.fill(0.0f);
        cmnd.fill(1.0f);
        writeIdx = 0;
        snapWriteIdx = 0;
        hopCounter = 0;
        decCount = 0;
        decAcc = 0.0f;
        nextTau = 1;
        runSum = 0.0f;
        frameActive = false;
        detectedHz = 220.0f;
        voicedConf = 0.0f;
    }

    void pushSample(float mono) noexcept {
        // Sample-rate-adaptive boxcar anti-alias decimation targeting ~16 kHz
        decAcc += mono;
        ++decCount;
        if (decCount >= decFactor) {
            ring[static_cast<size_t>(writeIdx)] = decAcc / static_cast<float>(decFactor);
            writeIdx = (writeIdx + 1) & kMask;
            decAcc = 0.0f;
            decCount = 0;
            stepAnalysis();
        }
    }

    void stepAnalysis() noexcept {
        if (hopCounter == 0) {
            // Snapshot write position safely (kBufSize > maxTau + winLen + kHop)
            snapWriteIdx = writeIdx;
            float energy = 0.0f;
            for (int i = 0; i < winLen; i += 2) {
                const float s = ring[static_cast<size_t>((snapWriteIdx - 1 - i) & kMask)];
                energy += s * s;
            }
            const float rms = std::sqrt(energy / static_cast<float>(winLen / 2));
            if (rms < 0.004f) {
                voicedConf *= 0.85f;
                frameActive = false;
            } else {
                frameActive = true;
                diff[0] = 0.0f;
                cmnd[0] = 1.0f;
                runSum = 0.0f;
                nextTau = 1;
            }
        }

        if (frameActive) {
            const int tauEnd = ((hopCounter + 1) * maxTau) / kHop;
            for (; nextTau <= tauEnd; ++nextTau) {
                float d = 0.0f;
                for (int j = 0; j < winLen; j += 2) {
                    const float x0 = ring[static_cast<size_t>((snapWriteIdx - 1 - j) & kMask)];
                    const float xt = ring[static_cast<size_t>((snapWriteIdx - 1 - j - nextTau) & kMask)];
                    const float delta = x0 - xt;
                    d += delta * delta;
                }
                diff[static_cast<size_t>(nextTau)] = d;
                runSum += d;
                cmnd[static_cast<size_t>(nextTau)] = (runSum > 1.0e-9f)
                                                         ? (d * static_cast<float>(nextTau) / runSum)
                                                         : 1.0f;
            }

            if (hopCounter == kHop - 1) {
                finishFrame();
                frameActive = false;
            }
        }

        hopCounter = (hopCounter + 1) & (kHop - 1);
    }

    void finishFrame() noexcept {
        // Absolute threshold search for FIRST true period dip (avoids subharmonic jumps)
        constexpr float kThreshold = 0.16f;
        int bestTau = -1;
        float globalMin = 10.0f;
        int globalTau = minTau;
        for (int tau = minTau; tau < maxTau - 1; ++tau) {
            const float v = cmnd[static_cast<size_t>(tau)];
            if (v < globalMin) {
                globalMin = v;
                globalTau = tau;
            }
            if (v < kThreshold) {
                while (tau + 1 < maxTau && cmnd[static_cast<size_t>(tau + 1)] < cmnd[static_cast<size_t>(tau)]) {
                    ++tau;
                }
                bestTau = tau;
                break;
            }
        }
        if (bestTau < 0 && globalMin < 0.35f) {
            bestTau = globalTau;
        }

        if (bestTau > minTau && bestTau < maxTau - 1) {
            const float a = cmnd[static_cast<size_t>(bestTau - 1)];
            const float b = cmnd[static_cast<size_t>(bestTau)];
            const float c = cmnd[static_cast<size_t>(bestTau + 1)];
            const float denom = 2.0f * (a - 2.0f * b + c);
            const float shift = std::fabs(denom) > 1.0e-6f ? clampf((a - c) / denom, -0.5f, 0.5f) : 0.0f;
            const float interpTau = static_cast<float>(bestTau) + shift;
            const float hz = clampf(static_cast<float>(decSr) / std::max(4.0f, interpTau), 55.0f, 1100.0f);
            const float conf = clampf(1.0f - b, 0.0f, 1.0f);
            if (conf > 0.55f) {
                const float alpha = voicedConf < 0.25f ? 0.65f : 0.35f;
                detectedHz = lerp(detectedHz, hz, alpha);
                voicedConf = lerp(voicedConf, conf, 0.5f);
            } else {
                voicedConf *= 0.8f;
            }
        } else {
            voicedConf *= 0.78f;
        }
    }
};

// 9-band log-spaced vocal spectral-envelope preserver & warper (residual topology: exact unity when gains == 1)
struct FormantEnvelopeShaper {
    static constexpr int kBands = 9;
    static constexpr std::array<float, kBands> kFreqs = {
        170.0f, 270.0f, 420.0f, 660.0f, 1050.0f, 1650.0f, 2600.0f, 4100.0f, 6400.0f
    };

    std::array<SvfFilter, kBands> anaDry{}, anaWet{}, resL{}, resR{};
    std::array<EnvelopeFollower, kBands> envDry{}, envWet{};
    std::array<float, kBands> bandGain{};
    double sr = 48000.0;

    void prepare(double sampleRate) noexcept {
        sr = std::max(8000.0, sampleRate);
        for (int b = 0; b < kBands; ++b) {
            const float fc = kFreqs[static_cast<size_t>(b)];
            const float q = 1.65f;
            anaDry[static_cast<size_t>(b)].prepare(sr);
            anaWet[static_cast<size_t>(b)].prepare(sr);
            resL[static_cast<size_t>(b)].prepare(sr);
            resR[static_cast<size_t>(b)].prepare(sr);
            anaDry[static_cast<size_t>(b)].setCoeffs(SvfFilter::Mode::BP, fc, q);
            anaWet[static_cast<size_t>(b)].setCoeffs(SvfFilter::Mode::BP, fc, q);
            resL[static_cast<size_t>(b)].setCoeffs(SvfFilter::Mode::BP, fc, q);
            resR[static_cast<size_t>(b)].setCoeffs(SvfFilter::Mode::BP, fc, q);
            envDry[static_cast<size_t>(b)].prepare(sr, 4.0f, 28.0f);
            envWet[static_cast<size_t>(b)].prepare(sr, 4.0f, 28.0f);
            bandGain[static_cast<size_t>(b)] = 1.0f;
        }
    }

    void reset() noexcept {
        for (int b = 0; b < kBands; ++b) {
            anaDry[static_cast<size_t>(b)].reset();
            anaWet[static_cast<size_t>(b)].reset();
            resL[static_cast<size_t>(b)].reset();
            resR[static_cast<size_t>(b)].reset();
            envDry[static_cast<size_t>(b)].reset();
            envWet[static_cast<size_t>(b)].reset();
            bandGain[static_cast<size_t>(b)] = 1.0f;
        }
    }

    void process(float refL, float refR, float& wL, float& wR, float formantSt, int sampleIdx) noexcept {
        const float octShift = clampf(formantSt, -12.0f, 12.0f) / 12.0f;
        // 9 bands span 170..6400 Hz (~5.23 octaves, ~0.65 oct/band)
        const float bandShift = octShift * 1.53f;
        const float refMono = 0.5f * (refL + refR);
        const float wetMono = 0.5f * (wL + wR);

        for (int b = 0; b < kBands; ++b) {
            const size_t idx = static_cast<size_t>(b);
            envDry[idx].process(anaDry[idx].process(refMono));
            envWet[idx].process(anaWet[idx].process(wetMono));
        }

        if ((sampleIdx & 15) == 0) {
            for (int b = 0; b < kBands; ++b) {
                const float srcPos = clampf(static_cast<float>(b) - bandShift, 0.0f, static_cast<float>(kBands - 1));
                const int i0 = clampi(static_cast<int>(std::floor(srcPos)), 0, kBands - 1);
                const int i1 = clampi(i0 + 1, 0, kBands - 1);
                const float t = srcPos - static_cast<float>(i0);
                const float targetEnv = lerp(envDry[static_cast<size_t>(i0)].env,
                                             envDry[static_cast<size_t>(i1)].env, t);
                const float wetEnv = envWet[static_cast<size_t>(b)].env;
                const float ratio = (targetEnv + 0.0025f) / (wetEnv + 0.0025f);
                const float clamped = clampf(ratio, 0.28f, 3.4f);
                bandGain[static_cast<size_t>(b)] = lerp(bandGain[static_cast<size_t>(b)], clamped, 0.32f);
            }
        }

        float corrL = 0.0f, corrR = 0.0f;
        for (int b = 0; b < kBands; ++b) {
            const size_t idx = static_cast<size_t>(b);
            const float g = bandGain[idx] - 1.0f;
            if (std::fabs(g) > 0.01f) {
                corrL += resL[idx].process(wL) * g * 0.42f;
                corrR += resR[idx].process(wR) * g * 0.42f;
            }
        }
        wL = sanitize(wL + corrL);
        wR = sanitize(wR + corrR);
    }
};

// -----------------------------------------------------------------------------
// 14. AlterKid (vocal pitch & formant shifter)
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
    static constexpr float kWindowMs = 38.0f;
    static constexpr float kBaseDelayMs = 4.0f;

    AlterKidProcessor() { params_.initDefaults({0.0f, 0.0f, 0.0f, 0.0f, 1.5f, 1.0f, 0.0f, 0.0f, 0.0f}); }
    ToyId getId() const noexcept override { return ToyId::AlterKid; }

    int getLatencySamples() const noexcept override {
        return latencySamples_;
    }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        latencySamples_ = std::max(16, static_cast<int>(std::round((kBaseDelayMs + kWindowMs * 0.5f) * 0.001 * sr_)));
        shifterMain_.prepare(sr_, 0.5f);
        shifterHarm_.prepare(sr_, 0.5f);
        dryAlignL_.prepare(sr_, 0.12f);
        dryAlignR_.prepare(sr_, 0.12f);
        yin_.prepare(sr_);
        formantShaper_.prepare(sr_);
        params_.prepare(sr_, 12.0f);
        reset();
    }

    void reset() noexcept override {
        shifterMain_.reset();
        shifterHarm_.reset();
        dryAlignL_.reset();
        dryAlignR_.reset();
        yin_.reset();
        formantShaper_.reset();
        for (auto& a : driveAdaa_) a.reset();
        robotPhase_ = 0.0f;
        params_.snapToTargets();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        const bool linked = params_.get(2) >= 0.5f;
        const int mode = clampi(static_cast<int>(std::round(params_.get(3))), 0, 2);
        const int scaleMode = clampi(static_cast<int>(std::round(params_.get(6))), 0, 2);
        const int harmIdx = clampi(static_cast<int>(std::round(params_.get(7))), 0, 3);
        static constexpr std::array<float, 4> kHarmSemi = {0.0f, -12.0f, 7.0f, 12.0f};
        const float harmOffset = kHarmSemi[static_cast<size_t>(harmIdx)];

        float lastShift = params_.get(0);
        float lastFormant = linked ? lastShift : params_.get(1);

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float pitchKnob = clampf(params_.next(0), -12.0f, 12.0f);
            const float formantKnob = linked ? pitchKnob : clampf(params_.next(1), -12.0f, 12.0f);
            const float drive = dbToGain(clampf(params_.next(4), 0.0f, 10.0f) * 1.8f);
            const float mix = clampf(params_.next(5), 0.0f, 1.0f);
            const float harmMix = clampf(params_.next(8), 0.0f, 1.0f);
            lastFormant = formantKnob;

            const float robotMidi = trInfo.midiNote >= 0 ? static_cast<float>(trInfo.midiNote) : (60.0f + pitchKnob);
            const float robotFreq = midiToFreq(robotMidi);

            // Delay dry path so parallel Mix aligns phase-coherently with granular center delay
            dryAlignL_.write(inL);
            dryAlignR_.write(inR);
            const float dSamp = static_cast<float>(latencySamples_);
            const float dryL = dryAlignL_.readLinear(dSamp);
            const float dryR = dryAlignR_.readLinear(dSamp);

            // Real-time YIN pitch tracking with voiced/unvoiced confidence gate
            const float mono = 0.5f * (inL + inR);
            yin_.pushSample(mono);

            float effPitch = pitchKnob;
            if (mode == 1) { // Quantize hard-tune (gated on voiced confidence!)
                if (yin_.voicedConf > 0.42f) {
                    const float detMidi = freqToMidi(yin_.detectedHz);
                    const float targetMidi = quantizeMidiNote(detMidi + pitchKnob, scaleMode);
                    effPitch = lerp(0.0f, clampf(targetMidi - detMidi, -12.0f, 12.0f), clampf((yin_.voicedConf - 0.35f) * 2.5f, 0.0f, 1.0f));
                } else {
                    effPitch = 0.0f;
                }
            } else if (mode == 2) { // Robot pitch lock
                const float detMidi = freqToMidi(yin_.detectedHz);
                effPitch = yin_.voicedConf > 0.35f ? clampf(robotMidi - detMidi, -24.0f, 24.0f) : 0.0f;
            }
            lastShift = effPitch;

            shifterMain_.writeInput(inL, inR);
            shifterHarm_.writeInput(inL, inR);

            float pL = 0.0f, pR = 0.0f;
            shifterMain_.readShifted(pL, pR, effPitch, kWindowMs, kBaseDelayMs, false, 0.0f);

            if (mode == 2 && yin_.voicedConf > 0.25f) {
                robotPhase_ += robotFreq / static_cast<float>(sr_);
                if (robotPhase_ >= 1.0f) robotPhase_ -= 1.0f;
                const float carrier = std::sin(kTwoPi * robotPhase_) * 0.65f +
                                      (robotPhase_ < 0.5f ? 0.35f : -0.35f);
                const float rBlend = 0.55f * clampf(yin_.voicedConf, 0.0f, 1.0f);
                pL = lerp(pL, 0.5f * (dryL + dryR) * (0.45f + 0.9f * carrier), rBlend);
                pR = lerp(pR, 0.5f * (dryL + dryR) * (0.45f + 0.9f * carrier), rBlend);
            }

            if (harmIdx > 0 && harmMix > 0.01f) {
                float hL = 0.0f, hR = 0.0f;
                shifterHarm_.readShifted(hL, hR, effPitch + harmOffset, 46.0f, 12.0f, false, 0.2f);
                pL = lerp(pL, pL * 0.72f + hL * 0.58f, harmMix);
                pR = lerp(pR, pR * 0.72f + hR * 0.58f, harmMix);
            }

            // Preserve natural vocal formants during pitch shift & apply independent formant warp!
            if (std::fabs(effPitch) > 0.15f || std::fabs(formantKnob) > 0.15f) {
                formantShaper_.process(dryL, dryR, pL, pR, formantKnob, i);
            }

            // Classic tube Drive output stage (ADAA)
            const float wetL = softLimit(driveAdaa_[0].process(pL * drive) / std::sqrt(drive), 8.0f);
            const float wetR = softLimit(driveAdaa_[1].process(pR * drive) / std::sqrt(drive), 8.0f);

            const float outL = lerp(dryL, wetL, mix);
            const float outR = lerp(dryR, wetR, mix);
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        // Visualize formant / pitch profile
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float fc = 0.2f + 0.6f * ((lastFormant + 12.0f) / 24.0f);
            const float pPos = 0.5f + 0.35f * (lastShift / 12.0f);
            const float bump1 = 0.55f * std::exp(-(t - fc) * (t - fc) * 24.0f);
            const float bump2 = 0.45f * std::exp(-(t - pPos) * (t - pPos) * 40.0f);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.18f + bump1 + bump2, 0.0f, 1.0f);
        }
        tr.finish(meters_, clampf(params_.get(4) * 1.2f, 0.0f, 16.0f), (lastShift + 12.0f) / 24.0f, yin_.detectedHz);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    int latencySamples_ = 1104;
    RealtimeParamBank<kNumParams> params_{};
    StereoGrainShifter shifterMain_{}, shifterHarm_{};
    InterpolatedDelayLine dryAlignL_{}, dryAlignR_{};
    YinPitchTracker yin_{};
    FormantEnvelopeShaper formantShaper_{};
    std::array<AdaaTanh, 2> driveAdaa_{};
    float robotPhase_ = 0.0f;
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 15. WideShift (micro-pitch stereo ADT doubler)
// Params: 0 Style (0=I, 1=II, 2=III), 1 Mix, 2 FocusHz (80..2000),
//         3 Delay (0=Tight..1=Loose), 4 Detune (0..1),
//         5 MonoSafe (0..1) [X-MOD]
// -----------------------------------------------------------------------------
class WideShiftProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 6;
    WideShiftProcessor() { params_.initDefaults({0.0f, 0.65f, 160.0f, 0.45f, 0.55f, 0.6f}); }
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
        params_.prepare(sr_, 12.0f);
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
        params_.snapToTargets();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        const int style = clampi(static_cast<int>(std::round(params_.get(0))), 0, 2);
        static constexpr std::array<float, 3> kBaseCents = {9.0f, 16.0f, 26.0f};
        static constexpr std::array<float, 3> kBaseDelayL = {8.5f, 13.0f, 21.0f};
        static constexpr std::array<float, 3> kBaseDelayR = {13.5f, 22.0f, 34.0f};

        float lastCents = 9.0f, lastMonoSafe = 0.6f, lastMix = 0.65f, lastDetune = 0.55f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float mix = clampf(params_.next(1), 0.0f, 1.0f);
            const float focusHz = clampf(params_.next(2), 80.0f, 2000.0f);
            const float delay01 = clampf(params_.next(3), 0.0f, 1.0f);
            const float detune01 = clampf(params_.next(4), 0.0f, 1.0f);
            const float monoSafe = clampf(params_.next(5), 0.0f, 1.0f);

            const float cents = kBaseCents[static_cast<size_t>(style)] * lerp(0.25f, 1.75f, detune01);
            const float semi = cents * 0.01f;
            const float delL = kBaseDelayL[static_cast<size_t>(style)] * lerp(0.45f, 1.65f, delay01);
            const float delR = kBaseDelayR[static_cast<size_t>(style)] * lerp(0.45f, 1.65f, delay01);
            lastCents = cents; lastMonoSafe = monoSafe; lastMix = mix; lastDetune = detune01;

            if ((i & 15) == 0) {
                for (int ch = 0; ch < 2; ++ch) {
                    focusLP_[ch].setCoeffs(SvfFilter::Mode::LP, focusHz, 0.707f);
                    focusHP_[ch].setCoeffs(SvfFilter::Mode::HP, focusHz, 0.707f);
                }
            }

            const float lowL = focusLP_[0].process(inL);
            const float lowR = focusLP_[1].process(inR);
            const float hiL = focusHP_[0].process(inL);
            const float hiR = focusHP_[1].process(inR);

            shiftL_.writeInput(hiL, hiL);
            shiftR_.writeInput(hiR, hiR);

            float dL1 = 0.0f, dL2 = 0.0f, dR1 = 0.0f, dR2 = 0.0f;
            shiftL_.readShifted(dL1, dL2, +semi, 42.0f, delL, false, 0.0f);
            shiftR_.readShifted(dR1, dR2, -semi, 44.0f, delR, false, 0.0f);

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

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = (static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1)) * 2.0f - 1.0f;
            const float spread = lerp(0.25f, 1.0f, lastMix * lastDetune);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.2f + 0.7f * std::exp(-(x * x) / (0.12f + spread * 0.65f)), 0.0f, 1.0f);
        }
        tr.finish(meters_, 0.0f, lastMonoSafe, lastCents / 45.0f);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    StereoGrainShifter shiftL_{}, shiftR_{};
    std::array<SvfFilter, 2> focusLP_{}, focusHP_{};
    AllPassStage apMonoL_{}, apMonoR_{};
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 16. PocketShift (one-knob ADT stereo widener)
// Params: 0 Style (0=I,1=II,2=III), 1 Mix,
//         2 BassFocus (0..1) [X-MOD], 3 MonoAudition (bool) [X-MOD]
// -----------------------------------------------------------------------------
class PocketShiftProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 4;
    PocketShiftProcessor() { params_.initDefaults({1.0f, 0.55f, 0.5f, 0.0f}); }
    ToyId getId() const noexcept override { return ToyId::PocketShift; }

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
        core_.setParam(2, lerp(60.0f, 650.0f, clampf(params_.get(2), 0.0f, 1.0f)));
        core_.setParam(3, 0.5f);
        core_.setParam(4, 0.6f);
        core_.setParam(5, 0.7f);
        core_.process(channels, numChannels, numSamples, t);

        if (params_.get(3) >= 0.5f && numChannels > 1) {
            for (int i = 0; i < numSamples; ++i) {
                const float m = 0.5f * (channels[0][i] + channels[1][i]);
                channels[0][i] = channels[1][i] = m;
            }
        }
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return core_.getMeters(); }

private:
    RealtimeParamBank<kNumParams> params_{};
    WideShiftProcessor core_{};
};

} // namespace

std::unique_ptr<ToyProcessor> createAlterKid() { return std::make_unique<AlterKidProcessor>(); }
std::unique_ptr<ToyProcessor> createWideShift() { return std::make_unique<WideShiftProcessor>(); }
std::unique_ptr<ToyProcessor> createPocketShift() { return std::make_unique<PocketShiftProcessor>(); }

} // namespace toys::internal
