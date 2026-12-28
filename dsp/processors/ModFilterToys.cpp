#include "ToyFactories.h"
#include "toys/DspPrimitives.h"

#include <array>
#include <cmath>

namespace toys::internal {
using namespace toys::dsp;

namespace {

inline float computeModRateHz(float rateHzParam, bool sync, int divIdx, double bpm) noexcept {
    if (!sync) return clampf(rateHzParam, 0.05f, 18.0f);
    const float sec = std::max(0.05f, divisionToSeconds(divIdx, bpm));
    return clampf(1.0f / sec, 0.05f, 18.0f);
}

// -----------------------------------------------------------------------------
// 17. FreakFilter1 (reimagines FilterFreak)
// Params: 0 Type (0=LP,1=BP,2=HP,3=Peak), 1 Poles (0=2p,1=4p,2=6p,3=8p),
//         2 FreqHz (40..16000), 3 Resonance (0..1), 4 Dirt (0..1),
//         5 ModMode (0=LFO,1=Rhythm,2=EnvUp,3=EnvDown,4=Random,5=Step),
//         6 RateHz (0.05..16), 7 Sync (bool), 8 Division (0..13), 9 Depth (-1..1),
//         10 Pattern (0..7), 11 Mix (0..1),
//         12 Topology (0=Ladder,1=SallenKey,2=SEM) [X-MOD],
//         13 StereoSpread (-1..1) [X-MOD]
// -----------------------------------------------------------------------------
class FreakFilter1Processor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 14;
    FreakFilter1Processor() {
        p_ = {0.0f, 1.0f, 900.0f, 0.45f, 0.25f, 0.0f, 1.6f, 1.0f, 6.0f, 0.65f, 0.0f, 1.0f, 0.0f, 0.2f};
    }
    ToyId getId() const noexcept override { return ToyId::FreakFilter1; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        mod_.prepare(sr_);
        for (int ch = 0; ch < 2; ++ch) {
            ladder_[ch].prepare(sr_);
            sk_[ch].prepare(sr_);
            svf1_[ch].prepare(sr_);
            svf2_[ch].prepare(sr_);
        }
        reset();
    }

    void reset() noexcept override {
        mod_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            ladder_[ch].reset();
            sk_[ch].reset();
            svf1_[ch].reset();
            svf2_[ch].reset();
        }
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const int fType = clampi(static_cast<int>(std::round(p_[0])), 0, 3);
        const int polesIdx = clampi(static_cast<int>(std::round(p_[1])), 0, 3);
        const float baseFreq = clampf(p_[2], 40.0f, 16000.0f);
        const float res = clampf(p_[3], 0.0f, 0.99f);
        const float dirt = dbToGain(clampf(p_[4], 0.0f, 1.0f) * 16.0f);
        const int modMode = clampi(static_cast<int>(std::round(p_[5])), 0, 5);
        const float rateHz = computeModRateHz(p_[6], p_[7] >= 0.5f, static_cast<int>(std::round(p_[8])), trInfo.bpm);
        const float depth = clampf(p_[9], -1.0f, 1.0f);
        const int pat = clampi(static_cast<int>(std::round(p_[10])), 0, 7);
        const float mix = clampf(p_[11], 0.0f, 1.0f);
        const int topo = clampi(static_cast<int>(std::round(p_[12])), 0, 2);
        const float spread = clampf(p_[13], -1.0f, 1.0f);

        const int numPoles = (polesIdx + 1) * 2;
        const float q = lerp(0.65f, 11.0f, res * res);
        float lastMod = 0.5f;
        float lastCut = baseFreq;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float m = mod_.tick(0.5f * (inL + inR), rateHz, modMode, 0, pat);
            lastMod = m;
            const float octMod = (m * 2.0f - 1.0f) * depth * 3.8f;
            const float fcL = clampf(baseFreq * std::pow(2.0f, octMod - spread * 0.75f), 32.0f, static_cast<float>(sr_) * 0.42f);
            const float fcR = clampf(baseFreq * std::pow(2.0f, octMod + spread * 0.75f), 32.0f, static_cast<float>(sr_) * 0.42f);
            lastCut = fcL;

            float outL = inL, outR = inR;
            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                const float dry = ch == 0 ? inL : inR;
                const float fc = ch == 0 ? fcL : fcR;
                float x = fastTanh(dry * dirt);
                float y = 0.0f;

                if (topo == 0 && fType == 0) { // Moog Ladder LP
                    y = ladder_[ch].process(x, fc, res, std::min(4, numPoles / 2 + 1), 1.0f + p_[4] * 0.9f);
                } else if (topo == 1 && (fType == 0 || fType == 2)) { // MS-20 Sallen-Key
                    y = sk_[ch].process(x, fc, res, fType == 2, 1.15f + p_[4] * 0.8f);
                } else {
                    const SvfFilter::Mode sm = fType == 0 ? SvfFilter::Mode::LP :
                                               fType == 1 ? SvfFilter::Mode::BP :
                                               fType == 2 ? SvfFilter::Mode::HP : SvfFilter::Mode::Bell;
                    svf1_[ch].setCoeffs(sm, fc, q, fType == 3 ? 12.0f * res + 3.0f : 0.0f);
                    y = svf1_[ch].process(x);
                    if (numPoles >= 4) {
                        svf2_[ch].setCoeffs(sm, fc, q * 0.75f, 0.0f);
                        y = svf2_[ch].process(y);
                    }
                }
                const float wet = softLimit(y / std::sqrt(dirt * 0.75f + 0.25f), 6.0f);
                if (ch == 0) outL = lerp(dry, wet, mix); else outR = lerp(dry, wet, mix);
            }
            if (numChannels == 1) outR = outL;
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        // Approximate filter frequency response curve for UI scope
        const float normCut = clampf((std::log(lastCut) - std::log(32.0f)) / (std::log(16000.0f) - std::log(32.0f)), 0.0f, 1.0f);
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float d = x - normCut;
            float resp = 0.5f;
            if (fType == 0) resp = 1.0f / (1.0f + std::exp(d * 18.0f));
            else if (fType == 2) resp = 1.0f / (1.0f + std::exp(-d * 18.0f));
            else resp = std::exp(-d * d * 28.0f);
            const float bump = res * 0.45f * std::exp(-d * d * 95.0f);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(resp * 0.75f + bump, 0.02f, 1.0f);
        }
        tr.finish(meters_, 0.0f, lastMod, normCut);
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
    RhythmModEngine mod_{};
    std::array<LadderFilter, 2> ladder_{};
    std::array<SallenKeyFilter, 2> sk_{};
    std::array<SvfFilter, 2> svf1_{}, svf2_{};
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 18. FreakFilter2 (reimagines FilterFreak 2 — Dual analog filter + Vowel Morph + X-Mod FM)
// Params: 0 Freq1, 1 Res1, 2 Type1 (0..3), 3 Freq2, 4 Res2, 5 Type2 (0..3),
//         6 Parallel (bool), 7 ModMode (0..5), 8 RateHz, 9 Sync, 10 Division,
//         11 Depth1 (-1..1), 12 Depth2 (-1..1), 13 Dirt, 14 Mix,
//         15 VowelMorph (0..1) [X-MOD], 16 CrossFM (0..1) [X-MOD]
// -----------------------------------------------------------------------------
class FreakFilter2Processor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 17;
    FreakFilter2Processor() {
        p_ = {480.0f, 0.55f, 0.0f, 1850.0f, 0.55f, 1.0f, 1.0f, 0.0f, 1.2f, 1.0f, 6.0f, 0.55f, -0.5f, 0.25f, 1.0f, 0.0f, 0.0f};
    }
    ToyId getId() const noexcept override { return ToyId::FreakFilter2; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        mod_.prepare(sr_);
        for (int ch = 0; ch < 2; ++ch) {
            f1_[ch].prepare(sr_);
            f2_[ch].prepare(sr_);
        }
        reset();
    }

    void reset() noexcept override {
        mod_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            f1_[ch].reset();
            f2_[ch].reset();
        }
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const bool parallel = p_[6] >= 0.5f;
        const int t1 = clampi(static_cast<int>(std::round(p_[2])), 0, 3);
        const int t2 = clampi(static_cast<int>(std::round(p_[5])), 0, 3);
        const float r1 = clampf(p_[1], 0.0f, 0.99f);
        const float r2 = clampf(p_[4], 0.0f, 0.99f);
        const float dirt = dbToGain(clampf(p_[13], 0.0f, 1.0f) * 14.0f);
        const float rateHz = computeModRateHz(p_[8], p_[9] >= 0.5f, static_cast<int>(std::round(p_[10])), trInfo.bpm);
        const float mix = clampf(p_[14], 0.0f, 1.0f);
        const float vowel = clampf(p_[15], 0.0f, 1.0f);
        const float xfm = clampf(p_[16], 0.0f, 1.0f);

        // Vowel Formant Morph targets (A-E-I-O-U)
        static constexpr std::array<float, 5> kVF1 = {730.0f, 530.0f, 270.0f, 570.0f, 300.0f};
        static constexpr std::array<float, 5> kVF2 = {1090.0f, 1840.0f, 2290.0f, 840.0f, 870.0f};

        const auto modeFromInt = [](int t) noexcept {
            return t == 0 ? SvfFilter::Mode::LP : t == 1 ? SvfFilter::Mode::BP : t == 2 ? SvfFilter::Mode::HP : SvfFilter::Mode::Bell;
        };

        float lastMod = 0.5f;
        float fc1Last = p_[0], fc2Last = p_[3];
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float m = mod_.tick(0.5f * (inL + inR), rateHz, static_cast<int>(std::round(p_[7])), 0, 0);
            lastMod = m;

            float baseF1 = clampf(p_[0], 40.0f, 16000.0f);
            float baseF2 = clampf(p_[3], 40.0f, 16000.0f);
            if (vowel > 0.01f) {
                const float vp = clampf(lerp(vowel, m, 0.35f), 0.0f, 0.999f) * 4.0f;
                const int vi = clampi(static_cast<int>(vp), 0, 3);
                const float vf = vp - static_cast<float>(vi);
                baseF1 = lerp(baseF1, lerp(kVF1[static_cast<size_t>(vi)], kVF1[static_cast<size_t>(vi + 1)], vf), vowel);
                baseF2 = lerp(baseF2, lerp(kVF2[static_cast<size_t>(vi)], kVF2[static_cast<size_t>(vi + 1)], vf), vowel);
            }

            const float fc1 = clampf(baseF1 * std::pow(2.0f, (m * 2.0f - 1.0f) * p_[11] * 3.0f), 35.0f, static_cast<float>(sr_) * 0.42f);
            const float fc2Base = clampf(baseF2 * std::pow(2.0f, (m * 2.0f - 1.0f) * p_[12] * 3.0f), 35.0f, static_cast<float>(sr_) * 0.42f);
            fc1Last = fc1;
            fc2Last = fc2Base;

            float outL = inL, outR = inR;
            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                const float dry = ch == 0 ? inL : inR;
                const float x = fastTanh(dry * dirt);
                f1_[ch].setCoeffs(vowel > 0.1f ? SvfFilter::Mode::BP : modeFromInt(t1), fc1, lerp(0.7f, 10.0f, r1 * r1), 6.0f);
                const float y1 = f1_[ch].process(x);
                const float fmScale = std::pow(2.0f, clampf(y1, -2.0f, 2.0f) * xfm * 2.2f);
                f2_[ch].setCoeffs(vowel > 0.1f ? SvfFilter::Mode::BP : modeFromInt(t2), clampf(fc2Base * fmScale, 35.0f, static_cast<float>(sr_) * 0.42f), lerp(0.7f, 10.0f, r2 * r2), 6.0f);
                const float y2 = f2_[ch].process(parallel ? x : y1);
                const float wet = softLimit((parallel ? 0.65f * (y1 + y2) : y2) / std::sqrt(dirt * 0.7f + 0.3f), 6.0f);
                if (ch == 0) outL = lerp(dry, wet, mix); else outR = lerp(dry, wet, mix);
            }
            if (numChannels == 1) outR = outL;
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        const float n1 = clampf((std::log(fc1Last) - std::log(35.0f)) / (std::log(16000.0f) - std::log(35.0f)), 0.0f, 1.0f);
        const float n2 = clampf((std::log(fc2Last) - std::log(35.0f)) / (std::log(16000.0f) - std::log(35.0f)), 0.0f, 1.0f);
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float p1 = std::exp(-(x - n1) * (x - n1) * 45.0f) * (0.45f + r1 * 0.5f);
            const float p2 = std::exp(-(x - n2) * (x - n2) * 45.0f) * (0.45f + r2 * 0.5f);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.12f + p1 + p2, 0.0f, 1.0f);
        }
        tr.finish(meters_, 0.0f, lastMod, vowel);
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
    RhythmModEngine mod_{};
    std::array<SvfFilter, 2> f1_{}, f2_{};
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 19. PhaseQueen (reimagines PhaseMistress — 2..24 stage phaser + Barberpole + SubBypass)
// Params: 0 Stages (0=2,1=4,2=6,3=8,4=12,5=18,6=24), 1 CenterHz (80..4500),
//         2 Resonance (-0.95..0.95), 3 ModMode (0..4), 4 RateHz, 5 Sync,
//         6 Division, 7 Depth (0..1), 8 Grit (0..1), 9 StereoOffset (0..1),
//         10 Mix (0..1), 11 Barberpole (-1=Down,0=Off,1=Up) [X-MOD],
//         12 SubBypassHz (20..250) [X-MOD]
// -----------------------------------------------------------------------------
class PhaseQueenProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 13;
    PhaseQueenProcessor() {
        p_ = {2.0f, 820.0f, 0.62f, 0.0f, 0.65f, 1.0f, 8.0f, 0.72f, 0.2f, 0.45f, 0.55f, 0.0f, 90.0f};
    }
    ToyId getId() const noexcept override { return ToyId::PhaseQueen; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        mod_.prepare(sr_);
        for (int ch = 0; ch < 2; ++ch) {
            for (auto& st : apA_[ch]) st.reset();
            for (auto& st : apB_[ch]) st.reset();
            subLP_[ch].prepare(sr_);
            subHP_[ch].prepare(sr_);
        }
        reset();
    }

    void reset() noexcept override {
        mod_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            for (auto& st : apA_[ch]) st.reset();
            for (auto& st : apB_[ch]) st.reset();
            subLP_[ch].reset();
            subHP_[ch].reset();
            fbA_[ch] = fbB_[ch] = 0.0f;
        }
        bpPhase_ = 0.0f;
    }

    float runStages(std::array<AllPassStage, 24>& bank, float x, int stages, float freqHz) const noexcept {
        const float fc = clampf(freqHz, 40.0f, static_cast<float>(sr_) * 0.42f);
        const float t = std::tan(kPi * fc / static_cast<float>(sr_));
        const float a = clampf((t - 1.0f) / (t + 1.0f), -0.98f, 0.98f);
        float y = x;
        for (int s = 0; s < stages; ++s) y = bank[static_cast<size_t>(s)].process(y, a);
        return sanitize(y);
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        static constexpr std::array<int, 7> kStageTbl = {2, 4, 6, 8, 12, 18, 24};
        const int stages = kStageTbl[clampi(static_cast<int>(std::round(p_[0])), 0, 6)];
        const float centerHz = clampf(p_[1], 80.0f, 4500.0f);
        const float res = clampf(p_[2], -0.95f, 0.95f);
        const float rateHz = computeModRateHz(p_[4], p_[5] >= 0.5f, static_cast<int>(std::round(p_[6])), trInfo.bpm);
        const float depth = clampf(p_[7], 0.0f, 1.0f);
        const float grit = dbToGain(clampf(p_[8], 0.0f, 1.0f) * 10.0f);
        const float stOff = clampf(p_[9], 0.0f, 1.0f);
        const float mix = clampf(p_[10], 0.0f, 1.0f);
        const int barber = clampi(static_cast<int>(std::round(p_[11])), -1, 1);
        const float subHz = clampf(p_[12], 20.0f, 250.0f);

        for (int ch = 0; ch < 2; ++ch) {
            subLP_[ch].setCoeffs(SvfFilter::Mode::LP, subHz, 0.707f);
            subHP_[ch].setCoeffs(SvfFilter::Mode::HP, subHz, 0.707f);
        }

        float lastMod = 0.5f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float m = mod_.tick(0.5f * (inL + inR), rateHz, static_cast<int>(std::round(p_[3])), 0, 0);
            lastMod = m;

            bpPhase_ += (barber != 0 ? (barber * rateHz * 0.5f) : 0.0f) / static_cast<float>(sr_);
            bpPhase_ -= std::floor(bpPhase_);

            float outL = inL, outR = inR;
            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                const float dry = ch == 0 ? inL : inR;
                const float lowKeep = subHz > 25.0f ? subLP_[ch].process(dry) : 0.0f;
                const float hi = subHz > 25.0f ? subHP_[ch].process(dry) : dry;

                const float driven = fastTanh(hi * grit) / std::sqrt(grit);
                float wet = 0.0f;
                if (barber != 0) {
                    // Dual crossfaded Shepard/barberpole all-pass banks
                    const float pA = std::fmod(bpPhase_ + (ch == 1 ? stOff * 0.5f : 0.0f), 1.0f);
                    const float pB = std::fmod(pA + 0.5f, 1.0f);
                    const float wA = std::sin(kPi * pA);
                    const float wB = std::sin(kPi * pB);
                    const float fA = centerHz * std::pow(2.0f, (pA * 2.0f - 1.0f) * depth * 3.0f);
                    const float fB = centerHz * std::pow(2.0f, (pB * 2.0f - 1.0f) * depth * 3.0f);
                    const float yA = runStages(apA_[ch], driven + fbA_[ch] * res * 0.72f, std::min(stages, 12), fA);
                    const float yB = runStages(apB_[ch], driven + fbB_[ch] * res * 0.72f, std::min(stages, 12), fB);
                    fbA_[ch] = yA;
                    fbB_[ch] = yB;
                    wet = (yA * wA + yB * wB) * 0.8f;
                } else {
                    const float phM = std::fmod(m + (ch == 1 ? stOff * 0.5f : 0.0f), 1.0f);
                    const float sweep = std::sin(kTwoPi * phM * 0.5f);
                    const float fc = centerHz * std::pow(2.0f, (sweep * 2.0f - 1.0f) * depth * 2.6f);
                    const float y = runStages(apA_[ch], driven + fbA_[ch] * res * 0.75f, stages, fc);
                    fbA_[ch] = y;
                    wet = y;
                }

                const float phased = softLimit(lowKeep + lerp(hi, wet, mix), 6.0f);
                if (ch == 0) outL = phased; else outR = phased;
            }
            if (numChannels == 1) outR = outL;
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        const int notches = std::max(1, stages / 2);
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float wave = 0.5f + 0.45f * std::cos(kTwoPi * (x * static_cast<float>(notches) * 0.5f + lastMod));
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(wave, 0.05f, 1.0f);
        }
        tr.finish(meters_, 0.0f, barber != 0 ? bpPhase_ : lastMod, static_cast<float>(stages) / 24.0f);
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
    RhythmModEngine mod_{};
    std::array<std::array<AllPassStage, 24>, 2> apA_{}, apB_{};
    std::array<SvfFilter, 2> subLP_{}, subHP_{};
    std::array<float, 2> fbA_{}, fbB_{};
    float bpPhase_ = 0.0f;
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 20. PanBox (reimagines PanMan — Auto-panner + 3D Haas + Bass Center Anchor)
// Params: 0 Offset (-1..1), 1 Width (0..1), 2 RateHz, 3 Sync, 4 Division,
//         5 ModMode (0=LFO,1=Rhythm,2=PingPong,3=Random), 6 Shape (0=Sine..1=HardChop),
//         7 DynTrigger (0..1), 8 Dirt (0..1),
//         9 Haas3D (0..1) [X-MOD], 10 BassAnchorHz (20..250) [X-MOD]
// -----------------------------------------------------------------------------
class PanBoxProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 11;
    PanBoxProcessor() { p_ = {0.0f, 0.85f, 1.4f, 1.0f, 6.0f, 0.0f, 0.25f, 0.0f, 0.15f, 0.35f, 140.0f}; }
    ToyId getId() const noexcept override { return ToyId::PanBox; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        mod_.prepare(sr_);
        haasL_.prepare(sr_, 0.02f);
        haasR_.prepare(sr_, 0.02f);
        for (int ch = 0; ch < 2; ++ch) {
            bassLP_[ch].prepare(sr_);
            bassHP_[ch].prepare(sr_);
        }
        reset();
    }

    void reset() noexcept override {
        mod_.reset();
        haasL_.reset();
        haasR_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            bassLP_[ch].reset();
            bassHP_[ch].reset();
        }
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const float offset = clampf(p_[0], -1.0f, 1.0f);
        const float width = clampf(p_[1], 0.0f, 1.0f);
        const float rateHz = computeModRateHz(p_[2], p_[3] >= 0.5f, static_cast<int>(std::round(p_[4])), trInfo.bpm);
        const int mode = clampi(static_cast<int>(std::round(p_[5])), 0, 3);
        const float shape = clampf(p_[6], 0.0f, 1.0f);
        const float dynTrig = clampf(p_[7], 0.0f, 1.0f);
        const float dirt = dbToGain(clampf(p_[8], 0.0f, 1.0f) * 8.0f);
        const float haas = clampf(p_[9], 0.0f, 1.0f);
        const float bassHz = clampf(p_[10], 20.0f, 250.0f);

        for (int ch = 0; ch < 2; ++ch) {
            bassLP_[ch].setCoeffs(SvfFilter::Mode::LP, bassHz, 0.707f);
            bassHP_[ch].setCoeffs(SvfFilter::Mode::HP, bassHz, 0.707f);
        }

        const int modEngineMode = mode == 1 ? 1 : mode == 3 ? 4 : 0;
        float lastPan = 0.5f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float env = mod_.getEnv();
            const float effRate = rateHz * (1.0f + env * dynTrig * 2.2f);
            float m = mod_.tick(0.5f * (inL + inR), effRate, modEngineMode, mode == 2 ? 1 : 0, 0);
            // Smooth-to-hard-chop shaping
            if (shape > 0.05f) {
                const float centered = m * 2.0f - 1.0f;
                const float shaped = fastTanh(centered * lerp(1.0f, 9.0f, shape * shape));
                m = 0.5f + 0.5f * shaped;
            }
            const float dynW = width * lerp(1.0f, clampf(0.2f + env * 1.4f, 0.0f, 1.0f), dynTrig);
            const float pan = clampf(0.5f + offset * 0.5f + (m - 0.5f) * dynW, 0.0f, 1.0f);
            lastPan = pan;

            const float gL = std::cos(pan * kPi * 0.5f) * 1.32f;
            const float gR = std::sin(pan * kPi * 0.5f) * 1.32f;

            const float lowL = bassLP_[0].process(inL);
            const float lowR = bassLP_[1].process(inR);
            const float hiL = fastTanh(bassHP_[0].process(inL) * dirt) / std::sqrt(dirt);
            const float hiR = fastTanh(bassHP_[1].process(inR) * dirt) / std::sqrt(dirt);

            haasL_.write(hiL);
            haasR_.write(hiR);
            const float dMaxSamp = 0.00062f * static_cast<float>(sr_) * haas; // up to 0.62 ms ITD
            const float pHiL = haasL_.readLinear(1.0f + pan * dMaxSamp) * gL;
            const float pHiR = haasR_.readLinear(1.0f + (1.0f - pan) * dMaxSamp) * gR;

            const float outL = softLimit(lowL + pHiL, 6.0f);
            const float outR = softLimit(lowR + pHiR, 6.0f);
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float x = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(std::exp(-(x - lastPan) * (x - lastPan) * 32.0f), 0.0f, 1.0f);
        }
        tr.finish(meters_, 0.0f, lastPan, haas);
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
    RhythmModEngine mod_{};
    InterpolatedDelayLine haasL_{}, haasR_{};
    std::array<SvfFilter, 2> bassLP_{}, bassHP_{};
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 21. TremoloBox (reimagines Tremolator — Opto/Bias/Gate + Brownface Harmonic Tremolo)
// Params: 0 Depth (0..1), 1 RateHz, 2 Sync, 3 Division, 4 Groove (0..1),
//         5 Feel (-1..1), 6 Shape (0=Opto,1=Bias,2=Vibro,3=Gate), 7 Pattern (0..7),
//         8 DynAccent (0..1), 9 DynRate (0..1), 10 TubeDrive (0..1),
//         11 HarmonicSplit (0..1) [X-MOD], 12 StereoPhase (0..1) [X-MOD]
// -----------------------------------------------------------------------------
class TremoloBoxProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 13;
    TremoloBoxProcessor() {
        p_ = {0.72f, 4.2f, 1.0f, 5.0f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.2f, 0.35f, 0.25f};
    }
    ToyId getId() const noexcept override { return ToyId::TremoloBox; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        modL_.prepare(sr_);
        modR_.prepare(sr_);
        for (int ch = 0; ch < 2; ++ch) {
            lowSplit_[ch].prepare(sr_);
            highSplit_[ch].prepare(sr_);
        }
        reset();
    }

    void reset() noexcept override {
        modL_.reset();
        modR_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            lowSplit_[ch].reset();
            highSplit_[ch].reset();
        }
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        const float depth = clampf(p_[0], 0.0f, 1.0f);
        const float rateHz = computeModRateHz(p_[1], p_[2] >= 0.5f, static_cast<int>(std::round(p_[3])), trInfo.bpm);
        const float groove = clampf(p_[4], 0.0f, 1.0f);
        const float feel = clampf(p_[5], -1.0f, 1.0f);
        const int shape = clampi(static_cast<int>(std::round(p_[6])), 0, 3);
        const int pat = clampi(static_cast<int>(std::round(p_[7])), 0, 7);
        const float dynAccent = clampf(p_[8], 0.0f, 1.0f);
        const float dynRate = clampf(p_[9], 0.0f, 1.0f);
        const float drive = dbToGain(clampf(p_[10], 0.0f, 1.0f) * 12.0f);
        const float harmSplit = clampf(p_[11], 0.0f, 1.0f);
        const float stPhase = clampf(p_[12], 0.0f, 1.0f);

        for (int ch = 0; ch < 2; ++ch) {
            lowSplit_[ch].setCoeffs(SvfFilter::Mode::LP, 520.0f, 0.707f);
            highSplit_[ch].setCoeffs(SvfFilter::Mode::HP, 520.0f, 0.707f);
        }

        // Sync stereo phase offset gently
        if (stPhase > 0.01f) {
            modR_.phase = std::fmod(modL_.phase + stPhase * 0.5f, 1.0f);
        }

        float lastGain = 1.0f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float env = modL_.getEnv();
            const float effRate = rateHz * (1.0f + env * dynRate * 2.0f);
            const int engMode = shape == 3 ? 5 : 0;
            const int lfoSh = shape == 0 ? 0 : shape == 1 ? 1 : shape == 2 ? 2 : 4;

            const float mL = modL_.tick(0.5f * (inL + inR), effRate, engMode, lfoSh, pat, groove, feel);
            const float mR = stPhase > 0.01f
                ? modR_.tick(0.5f * (inL + inR), effRate, engMode, lfoSh, pat, groove, feel)
                : mL;

            const float effDepth = clampf(depth * lerp(1.0f, clampf(0.15f + env * 1.4f, 0.0f, 1.0f), dynAccent), 0.0f, 1.0f);
            const float gL = 1.0f - effDepth * (1.0f - mL);
            const float gR = 1.0f - effDepth * (1.0f - mR);
            const float gLInv = 1.0f - effDepth * mL;
            const float gRInv = 1.0f - effDepth * mR;
            lastGain = gL;

            float outL = inL, outR = inR;
            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                const float dry = ch == 0 ? inL : inR;
                const float x = fastTanh(dry * drive) / std::sqrt(drive);
                const float g = ch == 0 ? gL : gR;
                const float gi = ch == 0 ? gLInv : gRInv;
                const float standard = x * g;
                float y = standard;
                if (harmSplit > 0.02f) {
                    // Brownface Harmonic Tremolo: low & high bands alternate 180 deg out of phase!
                    const float lo = lowSplit_[ch].process(x) * g;
                    const float hi = highSplit_[ch].process(x) * gi;
                    y = lerp(standard, lo + hi, harmSplit);
                }
                if (ch == 0) outL = softLimit(y, 6.0f); else outR = softLimit(y, 6.0f);
            }
            if (numChannels == 1) outR = outL;
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            float v = shape == 3 ? RhythmModEngine::kPatterns[static_cast<size_t>(pat)][static_cast<size_t>(clampi(static_cast<int>(t * 16.0f), 0, 15))]
                                 : RhythmModEngine::evalWave(t + modL_.phase, shape == 0 ? 0 : shape == 1 ? 1 : 2);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(1.0f - depth * (1.0f - v), 0.02f, 1.0f);
        }
        tr.finish(meters_, (1.0f - lastGain) * 18.0f, lastGain, harmSplit);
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
    RhythmModEngine modL_{}, modR_{};
    std::array<SvfFilter, 2> lowSplit_{}, highSplit_{};
    MeterSnapshot meters_{};
};

} // namespace

std::unique_ptr<ToyProcessor> createFreakFilter1() { return std::make_unique<FreakFilter1Processor>(); }
std::unique_ptr<ToyProcessor> createFreakFilter2() { return std::make_unique<FreakFilter2Processor>(); }
std::unique_ptr<ToyProcessor> createPhaseQueen() { return std::make_unique<PhaseQueenProcessor>(); }
std::unique_ptr<ToyProcessor> createPanBox() { return std::make_unique<PanBoxProcessor>(); }
std::unique_ptr<ToyProcessor> createTremoloBox() { return std::make_unique<TremoloBoxProcessor>(); }

} // namespace toys::internal
