#include "ToyFactories.h"
#include "toys/DspPrimitives.h"

#include <array>
#include <cmath>

namespace toys::internal {
using namespace toys::dsp;

namespace {

// -----------------------------------------------------------------------------
// 22. KlangQ (reimagines Sie-Q — Siemens W295b German broadcast EQ)
// Params:
// 0: LowDb (-15..15) @ 60 Hz inductor shelf
// 1: MidDb (-12..12) proportional-Q bell
// 2: MidFreqIdx (0=700, 1=1000, 2=1500, 3=2300, 4=3500, 5=5600 Hz)
// 3: HighDb (-15..15) airy 15 kHz curve (Nyquist-decramped)
// 4: Drive (0..10) discrete Class-A output transformer (ADAA)
// 5: OutputDb (-15..15)
// 6: ChannelMode (0=Stereo, 1=Mid, 2=Side, 3=WideAir) [X-MOD]
// 7: DynamicSilk (0..1) [X-MOD]
// -----------------------------------------------------------------------------
class KlangQProcessor final : public ToyProcessor {
public:
    static constexpr int kNumParams = 8;
    KlangQProcessor() { params_.initDefaults({0.0f, 0.0f, 2.0f, 0.0f, 1.5f, 0.0f, 0.0f, 0.35f}); }
    ToyId getId() const noexcept override { return ToyId::KlangQ; }

    void prepare(double sampleRate, int) override {
        sr_ = std::max(8000.0, sampleRate);
        for (int ch = 0; ch < 2; ++ch) {
            low_[ch].prepare(sr_);
            mid_[ch].prepare(sr_);
            high_[ch].prepare(sr_);
            airTop_[ch].prepare(sr_);
            silk_[ch].prepare(sr_);
            silkDet_[ch].prepare(sr_);
            dc_[ch].prepare(sr_);
            silkEnv_[ch].prepare(sr_, 1.8f, 65.0f);
        }
        params_.prepare(sr_, 12.0f);
        reset();
    }

    void reset() noexcept override {
        for (int ch = 0; ch < 2; ++ch) {
            low_[ch].reset();
            mid_[ch].reset();
            high_[ch].reset();
            airTop_[ch].reset();
            silk_[ch].reset();
            silkDet_[ch].reset();
            dc_[ch].reset();
            silkEnv_[ch].reset();
            xfmr_[ch].reset();
        }
        params_.snapToTargets();
    }

    void process(float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept override {
        DenormalGuard guard;
        MeterTracker tr;
        tr.beginBlock();

        params_.updateTargets();
        static constexpr std::array<float, 6> kMidFreqs = {700.0f, 1000.0f, 1500.0f, 2300.0f, 3500.0f, 5600.0f};
        const float midHz = kMidFreqs[clampi(static_cast<int>(std::round(params_.get(2))), 0, 5)];
        const int chMode = clampi(static_cast<int>(std::round(params_.get(6))), 0, 3);

        // Nyquist-decramping compensation ratio for the airy W295b high shelf at 44.1 / 48 kHz
        const float nyqScale = clampf(static_cast<float>(96000.0 / sr_), 1.0f, 2.2f);
        const float airFc = std::min(static_cast<float>(sr_) * 0.43f, 10500.0f);
        const float airPeakFc = std::min(static_cast<float>(sr_) * 0.41f, 15200.0f);

        float maxSilkGr = 0.0f;
        float lowViz = 0.0f, midViz = 0.0f, highViz = 0.0f, midQViz = 0.75f;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(channels[0][i]);
            const float inR = numChannels > 1 ? sanitize(channels[1][i]) : inL;
            tr.addInput(inL, inR);

            const float lowDb = clampf(params_.next(0), -15.0f, 15.0f);
            const float midDb = clampf(params_.next(1), -12.0f, 12.0f);
            const float highDb = clampf(params_.next(3), -15.0f, 15.0f);
            const float drive = dbToGain(clampf(params_.next(4), 0.0f, 10.0f) * 1.15f);
            const float outGain = dbToGain(clampf(params_.next(5), -15.0f, 15.0f));
            const float dynSilk = clampf(params_.next(7), 0.0f, 1.0f);
            const float midQ = lerp(0.75f, 1.9f, std::fabs(midDb) / 12.0f);
            lowViz = lowDb; midViz = midDb; highViz = highDb; midQViz = midQ;

            if ((i & 15) == 0) {
                for (int ch = 0; ch < 2; ++ch) {
                    low_[ch].setCoeffs(SvfFilter::Mode::LowShelf, 95.0f, 0.55f, lowDb);
                    mid_[ch].setCoeffs(SvfFilter::Mode::Bell, midHz, midQ, midDb);
                    const float effHighDb = (chMode == 3 && ch == 1) ? (highDb + 3.0f) : highDb;
                    // Open-top decramped shelf: pair smooth 10.5 kHz shelf with gentle 15.2 kHz compensation bell
                    high_[ch].setCoeffs(SvfFilter::Mode::HighShelf, airFc, lerp(0.52f, 0.62f, (nyqScale - 1.0f) * 0.6f), effHighDb * 0.85f);
                    airTop_[ch].setCoeffs(SvfFilter::Mode::Bell, airPeakFc, 0.68f, effHighDb * 0.28f * std::sqrt(nyqScale));
                    silkDet_[ch].setCoeffs(SvfFilter::Mode::BP, 6200.0f, 1.3f);
                }
            }

            float c0 = inL, c1 = inR;
            const bool isMS = (chMode != 0) && (numChannels > 1);
            if (isMS) {
                c0 = 0.5f * (inL + inR); // Mid
                c1 = 0.5f * (inL - inR); // Side
            }

            for (int ch = 0; ch < (numChannels > 1 ? 2 : 1); ++ch) {
                const bool processThis = !isMS || chMode == 3 || (chMode == 1 && ch == 0) || (chMode == 2 && ch == 1);
                float x = (ch == 0) ? c0 : c1;
                if (processThis) {
                    x = low_[ch].process(x);
                    x = mid_[ch].process(x);
                    x = high_[ch].process(x);
                    x = airTop_[ch].process(x);

                    // Dynamic Silk tames harsh 4-9 kHz peaks when High air is boosted
                    if (dynSilk > 0.01f && highDb > 1.0f) {
                        const float hEnv = silkEnv_[ch].process(silkDet_[ch].process(x));
                        const float excess = std::max(0.0f, hEnv - 0.14f) * dynSilk * (highDb / 15.0f) * 28.0f;
                        const float cutDb = -clampf(excess, 0.0f, 7.5f);
                        maxSilkGr = std::max(maxSilkGr, -cutDb);
                        if ((i & 7) == 0) {
                            silk_[ch].setCoeffs(SvfFilter::Mode::Bell, 6400.0f, 1.4f, cutDb);
                        }
                        x = silk_[ch].process(x);
                    }

                    // Discrete Class-A output transformer ADAA saturation
                    x = xfmr_[ch].process(x * drive) / std::sqrt(drive);
                    x = dc_[ch].process(x);
                }
                if (ch == 0) c0 = x; else c1 = x;
            }

            float outL = c0, outR = numChannels > 1 ? c1 : c0;
            if (isMS) {
                outL = c0 + c1;
                outR = c0 - c1;
            }
            outL = softLimit(outL * outGain, 8.0f);
            outR = softLimit(outR * outGain, 8.0f);
            channels[0][i] = outL;
            if (numChannels > 1) channels[1][i] = outR;
            tr.addOutput(outL, outR);
        }

        // Approximate EQ magnitude response curve across 20 Hz..20 kHz
        for (int k = 0; k < kVizCurveSize; ++k) {
            const float norm = static_cast<float>(k) / static_cast<float>(kVizCurveSize - 1);
            const float f = 20.0f * std::pow(1000.0f, norm);
            const float lW = 1.0f / (1.0f + std::pow(f / 110.0f, 2.0f));
            const float hW = 1.0f / (1.0f + std::pow(9500.0f / f, 1.8f));
            const float mDist = std::log2(f / midHz);
            const float mW = std::exp(-mDist * mDist * midQViz * 1.4f);
            const float db = lowViz * lW + midViz * mW + highViz * hW;
            meters_.vizCurve[static_cast<size_t>(k)] = clampf(0.5f + db / 34.0f, 0.04f, 0.96f);
        }
        tr.finish(meters_, maxSilkGr, clampf(maxSilkGr / 8.0f, 0.0f, 1.0f), midHz / 5600.0f);
    }

    void setParam(int index, float value) noexcept override { params_.set(index, value); }
    float getParam(int index) const noexcept override { return params_.get(index); }
    int getNumParams() const noexcept override { return kNumParams; }
    MeterSnapshot getMeters() const noexcept override { return meters_; }

private:
    double sr_ = 48000.0;
    RealtimeParamBank<kNumParams> params_{};
    std::array<SvfFilter, 2> low_{}, mid_{}, high_{}, airTop_{}, silk_{}, silkDet_{};
    std::array<AdaaTanh, 2> xfmr_{};
    std::array<DcBlocker, 2> dc_{};
    std::array<EnvelopeFollower, 2> silkEnv_{};
    MeterSnapshot meters_{};
};

} // namespace

std::unique_ptr<ToyProcessor> createKlangQ() { return std::make_unique<KlangQProcessor>(); }

} // namespace toys::internal
