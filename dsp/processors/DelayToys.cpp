#include "ToyFactories.h"
#include "toys/DspPrimitives.h"

#include <array>
#include <cmath>

namespace toys::internal {
using namespace toys::dsp;

namespace {

struct EchoStyleProfile {
    float lowCutHz;
    float highCutHz;
    float satDrive;
    float wobbleHz;
    float wobbleMs;
    float grit;
};

constexpr std::array<EchoStyleProfile, 12> kEchoStyles = {{
    {60.0f, 12500.0f, 1.15f, 0.55f, 0.35f, 0.0f},   // 0 Master Tape
    {95.0f,  9200.0f, 1.45f, 0.72f, 0.65f, 0.0f},   // 1 Studio Tape
    {130.0f, 6800.0f, 1.85f, 1.10f, 1.15f, 0.0f},   // 2 Echoplex
    {160.0f, 5200.0f, 2.05f, 0.90f, 1.35f, 0.0f},   // 3 Space Echo
    {140.0f, 4100.0f, 1.65f, 0.65f, 1.80f, 0.15f},  // 4 Memory Man BBD
    {180.0f, 3200.0f, 1.75f, 0.45f, 0.90f, 0.2f},   // 5 DM-2
    {220.0f, 4500.0f, 1.90f, 1.95f, 2.40f, 0.18f},  // 6 Oil Can
    {45.0f, 14500.0f, 1.05f, 0.30f, 0.12f, 0.08f},  // 7 PCM42
    {260.0f, 3800.0f, 2.35f, 1.60f, 2.10f, 0.28f},  // 8 Cheap Tape
    {480.0f, 2900.0f, 2.60f, 0.40f, 0.10f, 0.22f},  // 9 Telephone
    {310.0f, 7500.0f, 1.95f, 0.85f, 0.55f, 0.12f},  // 10 FM Radio
    {110.0f, 8200.0f, 1.25f, 0.38f, 1.45f, 0.0f}    // 11 Ambient Diffused
}};

// -----------------------------------------------------------------------------
// 6. EchoKid (reimagines EchoBoy)
// Params:
// 0: Mode (0=Single, 1=Dual, 2=Ping-Pong, 3=Rhythm)
// 1: TimeMs (10..2000)
// 2: Sync (bool)
// 3: Division (0..13)
// 4: Feedback (0..1.05)
// 5: Style (0..11)
// 6: Groove (-1..1)
// 7: Feel (-1..1)
// 8: Saturation (0..1)
// 9: LowCut (20..1200)
// 10: HighCut (800..18000)
// 11: Width (0..1)
// 12: Wobble (0..1)
// 13: Mix (0..1)
// 14: AutoDuck (0..1) [X-MOD]
// 15: ShimmerDrift (-1..1) [X-MOD]
// -----------------------------------------------------------------------------
class EchoKidProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 16;
    EchoKidProcessor() {
        params_.initDefaults({2.0f, 375.0f, 1.0f, 7.0f, 0.45f, 1.0f, 0.0f, 0.0f, 0.25f, 80.0f, 9000.0f, 0.75f, 0.22f, 0.38f, 0.25f, 0.0f});
    }
    ToyId getId() const noexcept override { return ToyId::EchoKid; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        delL_.prepare(sr_, 3.2f);
        delR_.prepare(sr_, 3.2f);
        for (int ch = 0; ch < 2; ++ch) {
            lc_[ch].prepare(sr_);
            hc_[ch].prepare(sr_);
            diff1_[ch].reset();
            diff2_[ch].reset();
            fbAdaa_[ch].reset();
        }
        shimmer_.prepare(sr_, 0.6f);
        duckEnv_.prepare(sr_, 6.0f, 220.0f);
        driftLP_.setCutoff(0.85f, sr_);
        rng_.seed(0xEC40C0DEu);
        params_.prepare(sr_, 14.0f);
        smDelayL_.prepare(sr_, 45.0f);
        smDelayR_.prepare(sr_, 45.0f);
        smDelayL_.setCurrentAndTarget(0.375f);
        smDelayR_.setCurrentAndTarget(0.375f);
        reset();
    }

    void reset() noexcept override {
        delL_.reset();
        delR_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            lc_[ch].reset();
            hc_[ch].reset();
            diff1_[ch].reset();
            diff2_[ch].reset();
            fbAdaa_[ch].reset();
        }
        shimmer_.reset();
        duckEnv_.reset();
        driftLP_.reset();
        wobPhase_ = 0.0f;
        flutterPhase_ = 0.0f;
        driftVal_ = 0.0f;
        params_.snapToTargets();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& trInfo) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        const int mode = clampi(static_cast<int>(std::round(params_.get(0))), 0, 3);
        const bool sync = params_.get(2) >= 0.5f;
        const int styleIdx = clampi(static_cast<int>(std::round(params_.get(5))), 0, static_cast<int>(kEchoStyles.size()) - 1);
        const auto& st = kEchoStyles[static_cast<size_t>(styleIdx)];
        const int divIdx = static_cast<int>(std::round(params_.get(3)));

        float duckGainLast = 1.0f;
        float fbLast = clampf(params_.get(4), 0.0f, 1.05f);

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            // External sidechain ducking support
            const float scL = trInfo.sidechainL ? sanitize(trInfo.sidechainL[i]) : inL;
            const float scR = trInfo.sidechainR ? sanitize(trInfo.sidechainR[i]) : (trInfo.sidechainL ? scL : inR);

            const float timeMs = params_.next(1);
            const float fb = clampf(params_.next(4), 0.0f, 1.05f);
            const float groove = clampf(params_.next(6), -1.0f, 1.0f);
            const float feel = clampf(params_.next(7), -1.0f, 1.0f);
            const float sat = clampf(params_.next(8), 0.0f, 1.0f);
            const float lcHz = std::max(clampf(params_.next(9), 20.0f, 1200.0f), st.lowCutHz * 0.55f);
            const float hcHz = std::min(clampf(params_.next(10), 800.0f, 18000.0f), st.highCutHz * 1.25f);
            const float width = clampf(params_.next(11), 0.0f, 1.0f);
            const float wob = clampf(params_.next(12), 0.0f, 1.0f);
            const float mix = clampf(params_.next(13), 0.0f, 1.0f);
            const float duck = clampf(params_.next(14), 0.0f, 1.0f);
            const float shimDrift = clampf(params_.next(15), -1.0f, 1.0f);
            fbLast = fb;

            if ((i & 15) == 0) {
                const float baseSec = sync ? divisionToSeconds(divIdx, trInfo.bpm)
                                           : clampf(timeMs, 10.0f, 2000.0f) * 0.001f;
                const float feelScale = 1.0f + feel * 0.06f;
                float tL = clampf(baseSec * feelScale, 0.01f, 2.8f);
                float tR = tL;
                if (mode == 1) {
                    tR = clampf(tL * (1.0f + 0.333f + groove * 0.16f), 0.01f, 2.8f);
                } else if (mode == 2) {
                    tR = clampf(tL * (1.0f + groove * 0.14f), 0.01f, 2.8f);
                } else if (mode == 0 && width > 0.02f) {
                    tR = clampf(tL + width * 0.014f, 0.01f, 2.8f);
                }
                smDelayL_.setTarget(tL);
                smDelayR_.setTarget(tR);

                for (int ch = 0; ch < 2; ++ch) {
                    lc_[ch].setCoeffs(SvfFilter::Mode::HP, lcHz, 0.707f);
                    hc_[ch].setCoeffs(SvfFilter::Mode::LP, hcHz, 0.707f);
                }
                driftVal_ = driftLP_.process(rng_.nextBipolar()) * 1.8f;
            }

            const float drive = st.satDrive * (1.0f + sat * 2.2f);
            const float extraWob = std::max(0.0f, -shimDrift) * 2.4f;
            const float shimmerMix = std::max(0.0f, shimDrift) * 0.42f;
            const float wobScale = st.wobbleMs * (0.2f + wob * 1.4f + extraWob);

            // Dual-component tape capstan wow + pinch-roller flutter + slow filtered drift
            wobPhase_ += st.wobbleHz / static_cast<float>(sr_);
            if (wobPhase_ >= 1.0f) wobPhase_ -= 1.0f;
            flutterPhase_ += (st.wobbleHz * 7.3f) / static_cast<float>(sr_);
            if (flutterPhase_ >= 1.0f) flutterPhase_ -= 1.0f;

            const float wobMsL = (std::sin(kTwoPi * wobPhase_) + 0.18f * std::sin(kTwoPi * flutterPhase_) + 0.22f * driftVal_) * wobScale;
            const float wobMsR = (std::cos(kTwoPi * wobPhase_ * 0.91f) + 0.18f * std::cos(kTwoPi * flutterPhase_ * 1.07f) - 0.18f * driftVal_) * wobScale;

            const float dSecL = smDelayL_.next();
            const float dSecR = smDelayR_.next();
            const float dSampL = std::max(8.0f, (dSecL * 1000.0f + wobMsL) * 0.001f * static_cast<float>(sr_));
            const float dSampR = std::max(8.0f, (dSecR * 1000.0f + wobMsR) * 0.001f * static_cast<float>(sr_));

            float rL = 0.0f, rR = 0.0f;
            if (mode == 3) {
                // 8-tap musical stereo rhythmic multi-tap array shaped by Groove & Feel
                static constexpr std::array<float, 8> kRatiosL = {0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f, 1.0f};
                static constexpr std::array<float, 8> kGainsL  = {0.22f,  0.34f, 0.18f,  0.26f, 0.14f,  0.30f, 0.16f,  0.36f};
                static constexpr std::array<float, 8> kRatiosR = {0.1875f, 0.3125f, 0.5f, 0.6875f, 0.8125f, 0.9375f, 1.0f, 1.125f};
                static constexpr std::array<float, 8> kGainsR  = {0.20f,   0.26f,   0.34f, 0.22f,  0.18f,   0.24f,   0.30f, 0.28f};
                const float swingAmt = groove * 0.08f;
                for (int t = 0; t < 8; ++t) {
                    const float sg = (t & 1) ? swingAmt : -swingAmt * 0.5f;
                    rL += kGainsL[static_cast<size_t>(t)] * delL_.readHermite(std::max(8.0f, dSampL * (kRatiosL[static_cast<size_t>(t)] + sg)));
                    rR += kGainsR[static_cast<size_t>(t)] * delR_.readHermite(std::max(8.0f, dSampR * (kRatiosR[static_cast<size_t>(t)] - sg)));
                }
                rL *= 0.68f;
                rR *= 0.68f;
            } else {
                rL = delL_.readHermite(dSampL);
                rR = delR_.readHermite(dSampR);
            }

            if (styleIdx == 11) {
                rL = diff1_[0].process(diff2_[0].process(rL, 0.55f), 0.45f);
                rR = diff1_[1].process(diff2_[1].process(rR, 0.52f), 0.48f);
            }

            shimmer_.writeInput(rL, rR);
            float shL = 0.0f, shR = 0.0f;
            if (shimmerMix > 0.005f) {
                shimmer_.readShifted(shL, shR, 12.0f, 110.0f, 18.0f, false, 0.25f);
            }

            float fbL = rL, fbR = rR;
            if (mode == 2) std::swap(fbL, fbR);

            fbL = lc_[0].process(hc_[0].process(fbAdaa_[0].process((fbL + shL * shimmerMix) * drive) / std::sqrt(drive)));
            fbR = lc_[1].process(hc_[1].process(fbAdaa_[1].process((fbR + shR * shimmerMix) * drive) / std::sqrt(drive)));

            const float writeL = softLimit((mode == 2 ? 0.5f * (inL + inR) : inL) + fbL * fb, 4.0f);
            const float writeR = softLimit((mode == 2 ? 0.0f : inR) + fbR * fb, 4.0f);
            delL_.writeDecimated(writeL, 1.0f, st.grit);
            delR_.writeDecimated(writeR, 1.0f, st.grit);

            const float wetMid = 0.5f * (rL + rR);
            const float wetSide = 0.5f * (rL - rR) * (0.2f + width * 1.25f);
            float wetL = wetMid + wetSide;
            float wetR = wetMid - wetSide;

            // Auto-Duck envelope follower (uses external sidechain if connected)
            const float env = duckEnv_.process(0.5f * (std::fabs(scL) + std::fabs(scR)));
            const float duckGain = 1.0f - clampf(env * 4.5f * duck, 0.0f, 0.88f);
            duckGainLast = duckGain;
            wetL *= duckGain;
            wetR *= duckGain;

            const float outL = lerp(inL, wetL, mix);
            const float outR = lerp(inR, wetR, mix);
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float tapPos = std::fmod(t * 6.0f, 1.0f);
            const float tapHit = std::exp(-tapPos * 12.0f);
            const float decay = std::pow(clampf(fbLast, 0.05f, 0.96f), t * 5.0f);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(tapHit * decay, 0.0f, 1.0f);
        }
        tr.finish(meters_, (1.0f - duckGainLast) * 18.0f, wobPhase_, 1.0f - duckGainLast);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }
    double getTailSeconds() const noexcept override { return 4.5; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    InterpolatedDelayLine delL_{}, delR_{};
    std::array<SvfFilter, 2> lc_{}, hc_{};
    std::array<AllPassStage, 2> diff1_{}, diff2_{};
    std::array<AdaaTanh, 2> fbAdaa_{};
    StereoGrainShifter shimmer_{};
    EnvelopeFollower duckEnv_{};
    OnePoleLP driftLP_{};
    Rng rng_{};
    SmoothedValue smDelayL_{}, smDelayR_{};
    float wobPhase_ = 0.0f;
    float flutterPhase_ = 0.0f;
    float driftVal_ = 0.0f;
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 7. EchoKidJr (reimagines EchoBoy Jr.)
// Params: 0 Style (0..6), 1 TimeMs, 2 Sync, 3 Division, 4 Feedback, 5 Saturation,
//         6 Mode (0=Normal, 1=Wide, 2=PingPong), 7 Glide, 8 Mix,
//         9 Duck [X-MOD], 10 DubHold (bool) [X-MOD]
// -----------------------------------------------------------------------------
class EchoKidJrProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 11;
    EchoKidJrProcessor() {
        params_.initDefaults({1.0f, 320.0f, 1.0f, 5.0f, 0.42f, 0.3f, 2.0f, 0.4f, 0.35f, 0.25f, 0.0f});
    }
    ToyId getId() const noexcept override { return ToyId::EchoKidJr; }

    void prepare(double sampleRate, int maxBlockSize) override {
        params_.prepare(sampleRate, 14.0f);
        core_.prepare(sampleRate, maxBlockSize);
    }
    void reset() noexcept override {
        params_.snapToTargets();
        core_.reset();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& t) noexcept override {
        static constexpr std::array<int, 7> kStyleMap = {1, 2, 3, 4, 11, 8, 9};
        const int st = kStyleMap[clampi(static_cast<int>(std::round(params_.get(0))), 0, 6)];
        const int modeIdx = clampi(static_cast<int>(std::round(params_.get(6))), 0, 2);
        const bool hold = params_.get(10) >= 0.5f;
        core_.setParam(0, modeIdx == 2 ? 2.0f : 0.0f);
        core_.setParam(1, params_.get(1));
        core_.setParam(2, params_.get(2));
        core_.setParam(3, params_.get(3));
        core_.setParam(4, hold ? 1.0f : clampf(params_.get(4), 0.0f, 0.98f));
        core_.setParam(5, static_cast<float>(st));
        core_.setParam(6, 0.0f);
        core_.setParam(7, 0.0f);
        core_.setParam(8, params_.get(5));
        core_.setParam(9, 95.0f);
        core_.setParam(10, 9500.0f);
        core_.setParam(11, modeIdx == 0 ? 0.0f : 0.9f);
        core_.setParam(12, lerp(0.08f, 0.65f, clampf(params_.get(7), 0.0f, 1.0f)));
        core_.setParam(13, params_.get(8));
        core_.setParam(14, hold ? 0.0f : params_.get(9));
        core_.setParam(15, 0.0f);
        core_.process(channels, numChannels, numSamples, t);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return core_.getMeters(); }
    double getTailSeconds() const noexcept override { return 4.0; }

private:
    RealtimeParamBank<kNumParams> params_{};
    EchoKidProcessor core_{};
};

// -----------------------------------------------------------------------------
// 8. TimeWarp93 (reimagines PrimalTap — Lexicon Prime Time Model 93)
// Params: 0 DelayAMs (20..1024), 1 DelayBMs (20..1024), 2 Multiply (0=1x,1=2x,2=4x,3=8x),
//         3 InputDrive, 4 Feedback, 5 FbMode (0=Normal,1=Cross,2=Parallel),
//         6 VcoRate, 7 VcoDepth, 8 RolloffHz, 9 Freeze (bool), 10 Mix,
//         11 StutterSlice (0..1) [X-MOD], 12 BitGrit (0..1) [X-MOD]
// -----------------------------------------------------------------------------
class TimeWarp93Processor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 13;
    TimeWarp93Processor() {
        params_.initDefaults({256.0f, 384.0f, 1.0f, 0.25f, 0.55f, 1.0f, 0.7f, 0.28f, 6200.0f, 0.0f, 0.42f, 0.0f, 0.2f});
    }
    ToyId getId() const noexcept override { return ToyId::TimeWarp93; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        delA_.prepare(sr_, 9.0f);
        delB_.prepare(sr_, 9.0f);
        lpA_.prepare(sr_);
        lpB_.prepare(sr_);
        params_.prepare(sr_, 16.0f);
        reset();
    }

    void reset() noexcept override {
        delA_.reset();
        delB_.reset();
        lpA_.reset();
        lpB_.reset();
        driveAdaaA_.reset();
        driveAdaaB_.reset();
        vcoPhase_ = 0.0f;
        freezePosA_ = freezePosB_ = 0.0f;
        wasFrozen_ = false;
        params_.snapToTargets();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        const int multIdx = clampi(static_cast<int>(std::round(params_.get(2))), 0, 3);
        const float mult = static_cast<float>(1 << multIdx);
        const int fbMode = clampi(static_cast<int>(std::round(params_.get(5))), 0, 2);
        const bool freeze = params_.get(9) >= 0.5f;

        if (freeze && !wasFrozen_) {
            freezePosA_ = 0.0f;
            freezePosB_ = 0.0f;
        }
        wasFrozen_ = freeze;

        float bitGritLast = 0.2f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float baseA = clampf(params_.next(0), 20.0f, 1024.0f) * 0.001f * mult;
            const float baseB = clampf(params_.next(1), 20.0f, 1024.0f) * 0.001f * mult;
            const float drive = dbToGain(clampf(params_.next(3), 0.0f, 1.0f) * 16.0f);
            const float fb = clampf(params_.next(4), 0.0f, 1.08f);
            const float vcoRate = clampf(params_.next(6), 0.05f, 10.0f);
            const float vcoDepthMs = clampf(params_.next(7), 0.0f, 1.0f) * 14.0f;
            const float rolloffHz = std::min(clampf(params_.next(8), 600.0f, 16000.0f), 16000.0f / std::sqrt(mult));
            const float mix = clampf(params_.next(10), 0.0f, 1.0f);
            const float stutter = clampf(params_.next(11), 0.0f, 1.0f);
            const float bitGrit = clampf(params_.next(12), 0.0f, 1.0f) + multIdx * 0.14f;
            bitGritLast = bitGrit;

            if ((i & 15) == 0) {
                lpA_.setCoeffs(SvfFilter::Mode::LP, rolloffHz, 0.707f);
                lpB_.setCoeffs(SvfFilter::Mode::LP, rolloffHz, 0.707f);
            }

            const float loopLenA = std::max(64.0f, std::min(baseA, 8.2f) * static_cast<float>(sr_));
            const float loopLenB = std::max(64.0f, std::min(baseB, 8.2f) * static_cast<float>(sr_));
            const float sliceLenA = stutter > 0.05f ? std::max(64.0f, loopLenA / (2.0f + std::floor(stutter * 6.0f))) : loopLenA;
            const float sliceLenB = stutter > 0.05f ? std::max(64.0f, loopLenB / (2.0f + std::floor(stutter * 6.0f))) : loopLenB;

            vcoPhase_ += vcoRate / static_cast<float>(sr_);
            if (vcoPhase_ >= 1.0f) vcoPhase_ -= 1.0f;
            const float modSamp = std::sin(kTwoPi * vcoPhase_) * vcoDepthMs * 0.001f * static_cast<float>(sr_);

            float aOut = 0.0f, bOut = 0.0f;
            if (freeze) {
                aOut = delA_.readHermite(clampf(loopLenA - freezePosA_ + modSamp, 4.0f, loopLenA));
                bOut = delB_.readHermite(clampf(loopLenB - freezePosB_ + modSamp, 4.0f, loopLenB));
                freezePosA_ += 1.0f;
                freezePosB_ += 1.0f;
                if (freezePosA_ >= sliceLenA) freezePosA_ = 0.0f;
                if (freezePosB_ >= sliceLenB) freezePosB_ = 0.0f;
                delA_.write(aOut);
                delB_.write(bOut);
            } else {
                aOut = delA_.readHermite(std::max(4.0f, loopLenA + modSamp));
                bOut = delB_.readHermite(std::max(4.0f, loopLenB - modSamp));

                const float dryDrivenL = driveAdaaA_.process(inL * drive) / std::sqrt(drive);
                const float dryDrivenR = driveAdaaB_.process(inR * drive) / std::sqrt(drive);
                float fbA = aOut, fbB = bOut;
                if (fbMode == 1) std::swap(fbA, fbB);
                const float inB = (fbMode == 2) ? dryDrivenR : (dryDrivenR + aOut * 0.35f);

                const float wA = softLimit(lpA_.process(dryDrivenL + fbA * fb), 4.0f);
                const float wB = softLimit(lpB_.process(inB + fbB * fb), 4.0f);
                delA_.writeDecimated(wA, mult, clampf(bitGrit, 0.0f, 1.0f));
                delB_.writeDecimated(wB, mult, clampf(bitGrit, 0.0f, 1.0f));
            }

            const float outL = lerp(inL, aOut, mix);
            const float outR = lerp(inR, bOut, mix);
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float wave = 0.5f + 0.45f * std::sin(kTwoPi * (t * 2.0f + vcoPhase_));
            meters_.vizCurve[static_cast<size_t>(k)] = freeze ? (0.85f * (0.5f + 0.5f * std::sin(t * 25.0f))) : clampf(wave * (1.0f - t * 0.35f), 0.0f, 1.0f);
        }
        tr.finish(meters_, clampf(bitGritLast * 12.0f, 0.0f, 20.0f), vcoPhase_, freeze ? 1.0f : 0.0f);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }
    double getTailSeconds() const noexcept override { return 8.0; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    InterpolatedDelayLine delA_{}, delB_{};
    SvfFilter lpA_{}, lpB_{};
    AdaaTanh driveAdaaA_{}, driveAdaaB_{};
    float vcoPhase_ = 0.0f;
    float freezePosA_ = 0.0f, freezePosB_ = 0.0f;
    bool wasFrozen_ = false;
    MeterSnapshot meters_{};
};

// -----------------------------------------------------------------------------
// 9. PocketTap (reimagines Little PrimalTap)
// Params: 0 TimeMs, 1 Feedback, 2 Adjust, 3 Multiply (0..3), 4 Freeze, 5 Mix,
//         6 ReverseFreeze [X-MOD], 7 VcoDrift [X-MOD]
// -----------------------------------------------------------------------------
class PocketTapProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 8;
    PocketTapProcessor() { params_.initDefaults({300.0f, 0.5f, 0.5f, 1.0f, 0.0f, 0.4f, 0.0f, 0.3f}); }
    ToyId getId() const noexcept override { return ToyId::PocketTap; }

    void prepare(double sampleRate, int maxBlockSize) override {
        sr_ = std::max(8000.0, sampleRate);
        revBufL_.prepare(sr_, 4.5f);
        revBufR_.prepare(sr_, 4.5f);
        params_.prepare(sr_, 14.0f);
        core_.prepare(sr_, maxBlockSize);
    }
    void reset() noexcept override {
        revBufL_.reset();
        revBufR_.reset();
        params_.snapToTargets();
        core_.reset();
        revPos_ = 0.0f;
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo& t) noexcept override {
        params_.updateTargets();
        const bool freeze = params_.get(4) >= 0.5f;
        const bool rev = params_.get(6) >= 0.5f;
        const float timeMs = clampf(params_.get(0), 20.0f, 1024.0f);
        core_.setParam(0, timeMs);
        core_.setParam(1, timeMs * 1.125f);
        core_.setParam(2, params_.get(3));
        core_.setParam(3, 0.25f);
        core_.setParam(4, params_.get(1));
        core_.setParam(5, 1.0f);
        core_.setParam(6, lerp(0.2f, 2.2f, clampf(params_.get(7), 0.0f, 1.0f)));
        core_.setParam(7, clampf(params_.get(7), 0.0f, 1.0f) * 0.6f);
        core_.setParam(8, lerp(2500.0f, 12000.0f, clampf(params_.get(2), 0.0f, 1.0f)));
        core_.setParam(9, freeze ? 1.0f : 0.0f);
        core_.setParam(10, params_.get(5));
        core_.setParam(11, 0.0f);
        core_.setParam(12, 0.25f);
        if (!freeze || !rev) {
            for (int i = 0; i < numSamples; ++i) {
                revBufL_.write(channels[0][i]);
                revBufR_.write(numChannels > 1 ? channels[1][i] : channels[0][i]);
            }
            core_.process(channels, numChannels, numSamples, t);
            return;
        }
        const float loopSamp = std::max(128.0f, timeMs * 0.001f * static_cast<float>(sr_));
        for (int i = 0; i < numSamples; ++i) {
            const float mix = clampf(params_.next(5), 0.0f, 1.0f);
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            const float rL = revBufL_.readHermite(revPos_ + 4.0f);
            const float rR = revBufR_.readHermite(revPos_ + 4.0f);
            revPos_ += 1.0f;
            if (revPos_ >= loopSamp) revPos_ = 0.0f;
            channels[0][i] = lerp(inL, rL, mix);
            if (numChannels > 1) channels[1][i] = lerp(inR, rR, mix);
        }
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return core_.getMeters(); }
    double getTailSeconds() const noexcept override { return 6.0; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    InterpolatedDelayLine revBufL_{}, revBufR_{};
    float revPos_ = 0.0f;
    TimeWarp93Processor core_{};
};

// -----------------------------------------------------------------------------
// 10. PrismGrain (reimagines Crystallizer — Eventide H3000 Reverse-Shift)
// Params: 0 PitchCents (-2400..2400), 1 SpliceMs (25..700), 2 DelayMs (0..1500),
//         3 Recycle (0..0.96), 4 Reverse (bool), 5 GateDuck (-1..1),
//         6 LowCutHz, 7 HighCutHz, 8 Mix,
//         9 HarmonicCloud (0..5) [X-MOD], 10 StereoScatter (0..1) [X-MOD]
// -----------------------------------------------------------------------------
class PrismGrainProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 11;
    PrismGrainProcessor() {
        params_.initDefaults({1200.0f, 180.0f, 240.0f, 0.48f, 1.0f, 0.0f, 160.0f, 11000.0f, 0.45f, 2.0f, 0.55f});
    }
    ToyId getId() const noexcept override { return ToyId::PrismGrain; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        grainA_.prepare(sr_, 2.4f);
        grainB_.prepare(sr_, 2.4f);
        for (int ch = 0; ch < 2; ++ch) {
            lc_[ch].prepare(sr_);
            hc_[ch].prepare(sr_);
        }
        env_.prepare(sr_, 5.0f, 180.0f);
        params_.prepare(sr_, 14.0f);
        reset();
    }

    void reset() noexcept override {
        grainA_.reset();
        grainB_.reset();
        for (int ch = 0; ch < 2; ++ch) {
            lc_[ch].reset();
            hc_[ch].reset();
        }
        env_.reset();
        fbL_ = fbR_ = 0.0f;
        params_.snapToTargets();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        const bool reverse = params_.get(4) >= 0.5f;
        const int chord = clampi(static_cast<int>(std::round(params_.get(9))), 0, 5);
        static constexpr std::array<float, 6> kInterval2 = {0.0f, 7.0f, 12.0f, 11.0f, 10.0f, 19.0f};
        float scatterLast = 0.55f;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float pitchSt = clampf(params_.next(0), -2400.0f, 2400.0f) * 0.01f;
            const float spliceMs = clampf(params_.next(1), 25.0f, 700.0f);
            const float delayMs = clampf(params_.next(2), 0.0f, 1500.0f);
            const float recycle = clampf(params_.next(3), 0.0f, 0.96f);
            const float gateDuck = clampf(params_.next(5), -1.0f, 1.0f);
            const float lcHz = clampf(params_.next(6), 20.0f, 2000.0f);
            const float hcHz = clampf(params_.next(7), 1200.0f, 20000.0f);
            const float mix = clampf(params_.next(8), 0.0f, 1.0f);
            const float scatter = clampf(params_.next(10), 0.0f, 1.0f);
            scatterLast = scatter;

            if ((i & 15) == 0) {
                for (int ch = 0; ch < 2; ++ch) {
                    lc_[ch].setCoeffs(SvfFilter::Mode::HP, lcHz, 0.707f);
                    hc_[ch].setCoeffs(SvfFilter::Mode::LP, hcHz, 0.707f);
                }
            }

            const float pitch2St = clampf(pitchSt + kInterval2[static_cast<size_t>(chord)], -24.0f, 24.0f);
            const float wL = softLimit(inL + fbL_ * recycle, 4.0f);
            const float wR = softLimit(inR + fbR_ * recycle, 4.0f);
            grainA_.writeInput(wL, wR);
            grainB_.writeInput(wL, wR);

            float g1L = 0.0f, g1R = 0.0f, g2L = 0.0f, g2R = 0.0f;
            grainA_.readShifted(g1L, g1R, pitchSt, spliceMs, delayMs + 8.0f, reverse, scatter);
            if (chord > 0) {
                grainB_.readShifted(g2L, g2R, pitch2St, spliceMs * 1.19f, delayMs + 34.0f, reverse, scatter);
            }
            const float voiceMix = chord > 0 ? 0.45f : 0.0f;
            float wetL = lc_[0].process(hc_[0].process(g1L * (1.0f - voiceMix * 0.4f) + g2L * voiceMix));
            float wetR = lc_[1].process(hc_[1].process(g1R * (1.0f - voiceMix * 0.4f) + g2R * voiceMix));

            fbL_ = wetL;
            fbR_ = wetR;

            const float envVal = clampf(env_.process(0.5f * (std::fabs(inL) + std::fabs(inR))) * 4.5f, 0.0f, 1.0f);
            float dyn = 1.0f;
            if (gateDuck > 0.02f) dyn = 1.0f - envVal * gateDuck * 0.85f;
            else if (gateDuck < -0.02f) dyn = lerp(1.0f, envVal, -gateDuck);
            wetL *= dyn;
            wetR *= dyn;

            const float outL = lerp(inL, wetL, mix);
            const float outR = lerp(inR, wetR, mix);
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        for (int k = 0; k < kVizCurveSize; ++k) {
            const float pos = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float dA = std::fabs(pos - grainA_.phaseA);
            const float dB = std::fabs(pos - grainB_.phaseB);
            const float peakA = std::exp(-dA * dA * 90.0f);
            const float peakB = (chord > 0 ? 0.85f : 0.4f) * std::exp(-dB * dB * 90.0f);
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(peakA + peakB, 0.0f, 1.0f);
        }
        tr.finish(meters_, 0.0f, grainA_.phaseA, scatterLast);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }
    double getTailSeconds() const noexcept override { return 5.0; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    StereoGrainShifter grainA_{}, grainB_{};
    std::array<SvfFilter, 2> lc_{}, hc_{};
    EnvelopeFollower env_{};
    float fbL_ = 0.0f, fbR_ = 0.0f;
    MeterSnapshot meters_{};
};

} // namespace

std::unique_ptr<ToyProcessor> createEchoKid() { return std::make_unique<EchoKidProcessor>(); }
std::unique_ptr<ToyProcessor> createEchoKidJr() { return std::make_unique<EchoKidJrProcessor>(); }
std::unique_ptr<ToyProcessor> createTimeWarp93() { return std::make_unique<TimeWarp93Processor>(); }
std::unique_ptr<ToyProcessor> createPocketTap() { return std::make_unique<PocketTapProcessor>(); }
std::unique_ptr<ToyProcessor> createPrismGrain() { return std::make_unique<PrismGrainProcessor>(); }

} // namespace toys::internal
