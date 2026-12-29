#pragma once

#include "toys/ToyTypes.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>

#if defined(__SSE2__)
#include <xmmintrin.h>
#if defined(__SSE3__)
#include <pmmintrin.h>
#endif
#endif

namespace toys::dsp {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kMaxSafePeak = 12.0f; // +21.6 dBFS ceiling to prevent runaway blowup

inline float clampf(float x, float lo, float hi) noexcept {
    return x < lo ? lo : (x > hi ? hi : x);
}

inline int clampi(int x, int lo, int hi) noexcept {
    return x < lo ? lo : (x > hi ? hi : x);
}

inline float sanitize(float x) noexcept {
    if (!std::isfinite(x)) return 0.0f;
    if (std::fabs(x) < 1.0e-24f) return 0.0f;
    return clampf(x, -kMaxSafePeak, kMaxSafePeak);
}

inline float dbToGain(float db) noexcept {
    return std::pow(10.0f, db * 0.05f);
}

inline float gainToDb(float g) noexcept {
    return 20.0f * std::log10(std::max(g, 1.0e-6f));
}

inline float fastTanh(float x) noexcept {
    if (x < -4.0f) return -1.0f;
    if (x > 4.0f) return 1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float softLimit(float x, float ceiling = 8.0f) noexcept {
    if (!std::isfinite(x)) return 0.0f;
    const float ax = std::fabs(x);
    if (ax <= ceiling * 0.7f) return x;
    return ceiling * fastTanh(x / ceiling);
}

inline float midiToFreq(float note) noexcept {
    return 440.0f * std::pow(2.0f, (note - 69.0f) * (1.0f / 12.0f));
}

inline float freqToMidi(float freq) noexcept {
    return 69.0f + 12.0f * std::log2(std::max(freq, 20.0f) / 440.0f);
}

inline float lerp(float a, float b, float t) noexcept {
    return a + (b - a) * t;
}

// Scoped FTZ/DAZ guard for x86/SSE targets
struct DenormalGuard {
#if defined(__SSE2__)
    unsigned int prevCsr = 0;
    DenormalGuard() noexcept {
        prevCsr = _mm_getcsr();
        _mm_setcsr(prevCsr | 0x8040u); // FTZ + DAZ
    }
    ~DenormalGuard() noexcept {
        _mm_setcsr(prevCsr);
    }
#else
    DenormalGuard() noexcept {}
    ~DenormalGuard() noexcept {}
#endif
};

// Fast deterministic xorshift32 PRNG (allocation-free, real-time safe)
struct Rng {
    uint32_t state = 0x12345678u;
    void seed(uint32_t s) noexcept { state = s ? s : 0x9E3779B9u; }
    uint32_t nextU32() noexcept {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }
    float nextBipolar() noexcept {
        return static_cast<float>(static_cast<int32_t>(nextU32())) * (1.0f / 2147483648.0f);
    }
    float nextUnipolar() noexcept {
        return static_cast<float>(nextU32() >> 8) * (1.0f / 16777216.0f);
    }
};

// One-pole exponential parameter smoother
struct SmoothedValue {
    float current = 0.0f;
    float target = 0.0f;
    float coeff = 0.01f;

    void prepare(double sampleRate, float smoothMs = 15.0f) noexcept {
        const float tau = std::max(0.0005f, smoothMs * 0.001f);
        coeff = 1.0f - std::exp(-1.0f / static_cast<float>(sampleRate * tau));
    }
    void setCurrentAndTarget(float v) noexcept { current = target = v; }
    void setTarget(float v) noexcept { target = v; }
    float next() noexcept {
        current += (target - current) * coeff;
        if (std::fabs(target - current) < 1.0e-7f) current = target;
        return current;
    }
    bool isSettled() const noexcept { return std::fabs(target - current) <= 1.0e-6f; }
    float get() const noexcept { return current; }
};

// Lightweight zero-OS C++20 atomic spinlock for rare UI/audio routing swaps
struct AtomicSpinLock {
    std::atomic_flag flag = ATOMIC_FLAG_INIT;
    void lock() noexcept {
        while (flag.test_and_set(std::memory_order_acquire)) {}
    }
    bool tryLock() noexcept {
        return !flag.test_and_set(std::memory_order_acquire);
    }
    void unlock() noexcept {
        flag.clear(std::memory_order_release);
    }
};

struct ScopedSpinLock {
    AtomicSpinLock& lck;
    explicit ScopedSpinLock(AtomicSpinLock& l) noexcept : lck(l) { lck.lock(); }
    ~ScopedSpinLock() noexcept { lck.unlock(); }
    ScopedSpinLock(const ScopedSpinLock&) = delete;
    ScopedSpinLock& operator=(const ScopedSpinLock&) = delete;
};

struct ScopedTrySpinLock {
    AtomicSpinLock& lck;
    bool locked = false;
    explicit ScopedTrySpinLock(AtomicSpinLock& l) noexcept : lck(l), locked(l.tryLock()) {}
    ~ScopedTrySpinLock() noexcept { if (locked) lck.unlock(); }
    bool isLocked() const noexcept { return locked; }
    ScopedTrySpinLock(const ScopedTrySpinLock&) = delete;
    ScopedTrySpinLock& operator=(const ScopedTrySpinLock&) = delete;
};

// Thread-safe atomic parameter bank with per-parameter audio-rate smoothing
template <size_t N>
struct RealtimeParamBank {
    std::array<std::atomic<float>, N> raw{};
    std::array<SmoothedValue, N> smooth{};

    void initDefaults(std::initializer_list<float> vals) noexcept {
        size_t i = 0;
        for (float v : vals) {
            if (i >= N) break;
            raw[i].store(v, std::memory_order_relaxed);
            smooth[i].setCurrentAndTarget(v);
            ++i;
        }
    }

    void prepare(double sampleRate, float smoothMs = 10.0f) noexcept {
        for (size_t i = 0; i < N; ++i) {
            smooth[i].prepare(sampleRate, smoothMs);
            smooth[i].setCurrentAndTarget(raw[i].load(std::memory_order_relaxed));
        }
    }

    void setSmoothMs(size_t idx, double sampleRate, float smoothMs) noexcept {
        if (idx < N) smooth[idx].prepare(sampleRate, smoothMs);
    }

    void snapToTargets() noexcept {
        for (size_t i = 0; i < N; ++i) {
            smooth[i].setCurrentAndTarget(raw[i].load(std::memory_order_relaxed));
        }
    }

    void set(int idx, float val) noexcept {
        if (idx >= 0 && static_cast<size_t>(idx) < N) {
            raw[static_cast<size_t>(idx)].store(val, std::memory_order_relaxed);
        }
    }

    float get(int idx) const noexcept {
        if (idx >= 0 && static_cast<size_t>(idx) < N) {
            return raw[static_cast<size_t>(idx)].load(std::memory_order_relaxed);
        }
        return 0.0f;
    }

    float get(size_t idx) const noexcept {
        return idx < N ? raw[idx].load(std::memory_order_relaxed) : 0.0f;
    }

    void updateTargets() noexcept {
        for (size_t i = 0; i < N; ++i) {
            smooth[i].setTarget(raw[i].load(std::memory_order_relaxed));
        }
    }

    float next(size_t idx) noexcept { return smooth[idx].next(); }
    float current(size_t idx) const noexcept { return smooth[idx].get(); }
    bool isSettled(size_t idx) const noexcept { return smooth[idx].isSettled(); }
};

// 1st-order Antiderivative Anti-Aliasing (ADAA) tanh waveshaper
struct AdaaTanh {
    float x1 = 0.0f;
    float F1 = 0.0f;

    static float antideriv(float x) noexcept {
        // Overflow-safe ln(cosh(x)) = |x| + ln(1 + exp(-2|x|)) - ln(2)
        const float ax = std::fabs(x);
        if (ax > 18.0f) return ax - 0.69314718f;
        return ax + std::log1p(std::exp(-2.0f * ax)) - 0.69314718f;
    }

    void reset() noexcept {
        x1 = 0.0f;
        F1 = 0.0f;
    }

    float process(float x) noexcept {
        const float sx = clampf(sanitize(x), -24.0f, 24.0f);
        const float F = antideriv(sx);
        const float dx = sx - x1;
        float y = 0.0f;
        if (std::fabs(dx) < 1.0e-4f) {
            y = fastTanh(0.5f * (sx + x1));
        } else {
            y = (F - F1) / dx;
        }
        x1 = sx;
        F1 = F;
        return sanitize(y);
    }
};

// 1st-order ADAA algebraic soft clipper f(x) = x / sqrt(1 + a*x^2)
struct AdaaPentode {
    float x1 = 0.0f;
    float F1 = 0.0f;

    static float antideriv(float x, float a) noexcept {
        return (std::sqrt(1.0f + a * x * x) - 1.0f) / a;
    }

    void reset() noexcept {
        x1 = 0.0f;
        F1 = 0.0f;
    }

    float process(float x, float a = 0.9f) noexcept {
        const float sx = clampf(sanitize(x), -24.0f, 24.0f);
        const float F = antideriv(sx, a);
        const float dx = sx - x1;
        float y = 0.0f;
        if (std::fabs(dx) < 1.0e-4f) {
            const float xm = 0.5f * (sx + x1);
            y = xm / std::sqrt(1.0f + a * xm * xm);
        } else {
            y = (F - F1) / dx;
        }
        x1 = sx;
        F1 = F;
        return sanitize(y);
    }
};

// Convenience ADAA soft-clip wrapper matching standard tanh ceiling behavior
using AdaaSoftClip = AdaaTanh;

// Tempo-sync note division helpers
inline float divisionBeats(int index) noexcept {
    // 0: 1/32, 1: 1/16T, 2: 1/16, 3: 1/8T, 4: 1/16D, 5: 1/8, 6: 1/4T, 7: 1/8D, 8: 1/4, 9: 1/2T, 10: 1/4D, 11: 1/2, 12: 1/1, 13: 2/1
    static constexpr std::array<float, 14> kBeats = {
        0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.375f, 0.5f, 2.0f / 3.0f,
        0.75f, 1.0f, 4.0f / 3.0f, 1.5f, 2.0f, 4.0f, 8.0f
    };
    return kBeats[clampi(index, 0, static_cast<int>(kBeats.size()) - 1)];
}

inline float divisionToSeconds(int index, double bpm) noexcept {
    const double safeBpm = std::clamp(bpm, 30.0, 300.0);
    return static_cast<float>(divisionBeats(index) * 60.0 / safeBpm);
}

inline constexpr int kNumPreDelayDivisions = 15;

inline const char* preDelayDivisionLabel(int index) noexcept {
    static constexpr std::array<const char*, kNumPreDelayDivisions> kLabels = {
        "1/64T", "1/64", "1/32T", "1/64D", "1/32", "1/16T", "1/32D",
        "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4", "1/2"
    };
    return kLabels[static_cast<size_t>(clampi(index, 0, kNumPreDelayDivisions - 1))];
}

inline float preDelayDivisionBeats(int index) noexcept {
    static constexpr std::array<float, kNumPreDelayDivisions> kBeats = {
        1.0f / 24.0f, 0.0625f, 1.0f / 12.0f, 0.09375f, 0.125f,
        1.0f / 6.0f, 0.1875f, 0.25f, 1.0f / 3.0f, 0.375f,
        0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 2.0f
    };
    return kBeats[static_cast<size_t>(clampi(index, 0, kNumPreDelayDivisions - 1))];
}

inline float preDelayDivisionToMs(int index, double bpm) noexcept {
    const double safeBpm = std::clamp(bpm > 1.0 ? bpm : 120.0, 30.0, 300.0);
    return clampf(static_cast<float>(preDelayDivisionBeats(index) * 60000.0 / safeBpm), 0.0f, 2000.0f);
}

// Simple one-pole filters + DC blocker
struct OnePoleLP {
    float z = 0.0f;
    float a = 0.5f;
    void setCutoff(float freqHz, double sr) noexcept {
        const float w = clampf(freqHz, 10.0f, static_cast<float>(sr) * 0.48f);
        a = 1.0f - std::exp(-kTwoPi * w / static_cast<float>(sr));
    }
    void reset() noexcept { z = 0.0f; }
    float process(float x) noexcept {
        z += a * (x - z);
        return sanitize(z);
    }
};

struct OnePoleHP {
    OnePoleLP lp;
    void setCutoff(float freqHz, double sr) noexcept { lp.setCutoff(freqHz, sr); }
    void reset() noexcept { lp.reset(); }
    float process(float x) noexcept { return x - lp.process(x); }
};

struct DcBlocker {
    float x1 = 0.0f;
    float y1 = 0.0f;
    float r = 0.995f;
    void prepare(double sr) noexcept {
        r = std::exp(-kTwoPi * 12.0f / static_cast<float>(sr));
    }
    void reset() noexcept { x1 = y1 = 0.0f; }
    float process(float x) noexcept {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = sanitize(y);
        return y1;
    }
};

// Cytomic Topology-Preserving Transform State-Variable Filter
struct SvfFilter {
    enum class Mode { LP = 0, BP, HP, Notch, Peak, LowShelf, HighShelf, Bell, AllPass };

    double sr = 48000.0;
    float ic1eq = 0.0f;
    float ic2eq = 0.0f;
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float m0 = 1.0f, m1 = 0.0f, m2 = 0.0f;

    void prepare(double sampleRate) noexcept {
        sr = std::max(8000.0, sampleRate);
        reset();
    }
    void reset() noexcept { ic1eq = ic2eq = 0.0f; }

    void setCoeffs(Mode mode, float freqHz, float q = 0.707f, float gainDb = 0.0f) noexcept {
        const float fc = clampf(freqHz, 16.0f, static_cast<float>(sr) * 0.45f);
        const float safeQ = clampf(q, 0.15f, 20.0f);
        const float A = std::pow(10.0f, gainDb * 0.025f);
        float g = std::tan(kPi * fc / static_cast<float>(sr));
        float k = 1.0f / safeQ;

        switch (mode) {
            case Mode::LP: m0 = 0.0f; m1 = 0.0f; m2 = 1.0f; break;
            case Mode::BP: m0 = 0.0f; m1 = 1.0f; m2 = 0.0f; break;
            case Mode::HP: m0 = 1.0f; m1 = -k; m2 = -1.0f; break;
            case Mode::Notch: m0 = 1.0f; m1 = -k; m2 = 0.0f; break;
            case Mode::Peak: m0 = 1.0f; m1 = -k; m2 = -2.0f; break;
            case Mode::AllPass: m0 = 1.0f; m1 = -2.0f * k; m2 = 0.0f; break;
            case Mode::Bell:
                k = 1.0f / (safeQ * A);
                m0 = 1.0f; m1 = k * (A * A - 1.0f); m2 = 0.0f;
                break;
            case Mode::LowShelf:
                g /= std::sqrt(std::max(A, 0.01f));
                k = 1.0f / safeQ;
                m0 = 1.0f; m1 = k * (A - 1.0f); m2 = A * A - 1.0f;
                break;
            case Mode::HighShelf:
                g *= std::sqrt(std::max(A, 0.01f));
                k = 1.0f / safeQ;
                m0 = A * A; m1 = k * (1.0f - A) * A; m2 = 1.0f - A * A;
                break;
        }
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    float process(float v0) noexcept {
        const float v3 = v0 - ic2eq;
        const float v1 = a1 * ic1eq + a2 * v3;
        const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
        ic1eq = sanitize(2.0f * v1 - ic1eq);
        ic2eq = sanitize(2.0f * v2 - ic2eq);
        return sanitize(m0 * v0 + m1 * v1 + m2 * v2);
    }
};

// Non-linear 4-pole transistor ladder filter
struct LadderFilter {
    double sr = 48000.0;
    std::array<float, 4> s{};
    void prepare(double sampleRate) noexcept { sr = std::max(8000.0, sampleRate); reset(); }
    void reset() noexcept { s.fill(0.0f); }

    float process(float input, float cutoffHz, float res01, int poles = 4, float drive = 1.0f) noexcept {
        const float fc = clampf(cutoffHz, 20.0f, static_cast<float>(sr) * 0.42f);
        const float f = clampf(std::tan(kPi * fc / static_cast<float>(sr)), 0.0005f, 0.92f);
        const float g = f / (1.0f + f);
        const float k = clampf(res01, 0.0f, 1.05f) * 3.85f;
        const float x = fastTanh(input * drive);
        // Zero-delay approximate feedback compensation
        const float fb = fastTanh(s[3]);
        const float u = fastTanh(x - k * fb);
        std::array<float, 4> y{};
        float stageIn = u;
        for (int i = 0; i < 4; ++i) {
            const float v = (stageIn - s[i]) * g;
            y[i] = sanitize(v + s[i]);
            s[i] = sanitize(y[i] + v);
            stageIn = fastTanh(y[i]);
        }
        const int idx = clampi(poles - 1, 0, 3);
        return sanitize(y[idx]);
    }
};

// Dual Sallen-Key resonant filter
struct SallenKeyFilter {
    double sr = 48000.0;
    float z1 = 0.0f, z2 = 0.0f;
    void prepare(double sampleRate) noexcept { sr = std::max(8000.0, sampleRate); reset(); }
    void reset() noexcept { z1 = z2 = 0.0f; }

    float process(float input, float cutoffHz, float res01, bool highPass, float drive = 1.2f) noexcept {
        const float fc = clampf(cutoffHz, 25.0f, static_cast<float>(sr) * 0.42f);
        const float g = std::tan(kPi * fc / static_cast<float>(sr));
        const float G = g / (1.0f + g);
        const float k = clampf(res01, 0.0f, 1.02f) * 1.98f;
        const float x = input * drive;
        const float fb = fastTanh(z1 - z2);
        const float hp1 = x - z1 - k * fb;
        const float y1 = fastTanh(z1 + G * hp1);
        z1 = sanitize(y1 + G * hp1);
        const float y2 = fastTanh(z2 + G * (y1 - z2));
        z2 = sanitize(y2 + G * (y1 - z2));
        return sanitize(highPass ? (x - y2) : y2);
    }
};

// Single first-order all-pass stage for phasers & dispersion
struct AllPassStage {
    float x1 = 0.0f;
    float y1 = 0.0f;
    void reset() noexcept { x1 = y1 = 0.0f; }
    float process(float x, float a) noexcept {
        const float y = -a * x + x1 + a * y1;
        x1 = x;
        y1 = sanitize(y);
        return y1;
    }
};

// Fractional Hermite cubic delay line with optional clock-divider sample-rate reduction & compander grit
struct InterpolatedDelayLine {
    std::vector<float> buf;
    int mask = 0;
    int writeIdx = 0;
    double sr = 48000.0;
    float heldSample = 0.0f;
    float decPhase = 0.0f;

    void prepare(double sampleRate, float maxSeconds) noexcept {
        sr = std::max(8000.0, sampleRate);
        const int needed = static_cast<int>(sr * std::max(0.05f, maxSeconds)) + 16;
        int pow2 = 1024;
        while (pow2 < needed) pow2 <<= 1;
        buf.assign(static_cast<size_t>(pow2), 0.0f);
        mask = pow2 - 1;
        writeIdx = 0;
        heldSample = 0.0f;
        decPhase = 0.0f;
    }

    void reset() noexcept {
        std::fill(buf.begin(), buf.end(), 0.0f);
        writeIdx = 0;
        heldSample = 0.0f;
        decPhase = 0.0f;
    }

    void write(float x) noexcept {
        if (buf.empty()) return;
        buf[static_cast<size_t>(writeIdx)] = sanitize(x);
        writeIdx = (writeIdx + 1) & mask;
    }

    // Write with vintage clock-divider decimation & optional bit-crush companding
    void writeDecimated(float x, float clockDivisor, float bitGrit01) noexcept {
        decPhase += 1.0f / std::max(1.0f, clockDivisor);
        if (decPhase >= 1.0f) {
            decPhase -= 1.0f;
            float s = sanitize(x);
            if (bitGrit01 > 0.001f) {
                // Mu-law-style vintage compander quantization
                const float levels = lerp(4096.0f, 18.0f, clampf(bitGrit01, 0.0f, 1.0f));
                const float comp = std::copysign(std::log1p(std::fabs(s) * 15.0f) / std::log(16.0f), s);
                const float q = std::round(comp * levels) / levels;
                s = std::copysign((std::pow(16.0f, std::fabs(q)) - 1.0f) / 15.0f, q);
            }
            heldSample = s;
        }
        write(heldSample);
    }

    float readLinear(float delaySamples) const noexcept {
        if (buf.empty()) return 0.0f;
        const float maxD = static_cast<float>(mask - 4);
        const float d = clampf(delaySamples, 1.0f, maxD);
        const float rPos = static_cast<float>(writeIdx) - 1.0f - d;
        const int i0 = static_cast<int>(std::floor(rPos));
        const float frac = rPos - static_cast<float>(i0);
        const float a = buf[static_cast<size_t>(i0 & mask)];
        const float b = buf[static_cast<size_t>((i0 + 1) & mask)];
        return lerp(a, b, frac);
    }

    float readHermite(float delaySamples) const noexcept {
        if (buf.empty()) return 0.0f;
        const float maxD = static_cast<float>(mask - 4);
        const float d = clampf(delaySamples, 2.0f, maxD);
        const float rPos = static_cast<float>(writeIdx) - 1.0f - d;
        const int i1 = static_cast<int>(std::floor(rPos));
        const float t = rPos - static_cast<float>(i1);
        const float xm1 = buf[static_cast<size_t>((i1 - 1) & mask)];
        const float x0  = buf[static_cast<size_t>(i1 & mask)];
        const float x1  = buf[static_cast<size_t>((i1 + 1) & mask)];
        const float x2  = buf[static_cast<size_t>((i1 + 2) & mask)];
        const float c0 = x0;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return sanitize(((c3 * t + c2) * t + c1) * t + c0);
    }

    // Freeze read at arbitrary offset from current write head (0..loopLen)
    float readOffsetFromLoop(float loopLen, float pos) const noexcept {
        if (buf.empty()) return 0.0f;
        const float safeLen = clampf(loopLen, 8.0f, static_cast<float>(mask - 8));
        float wrapped = std::fmod(pos, safeLen);
        if (wrapped < 0.0f) wrapped += safeLen;
        return readHermite(safeLen - wrapped);
    }
};

// Fast envelope follower (peak/level detector)
struct EnvelopeFollower {
    float env = 0.0f;
    float attCoeff = 0.01f;
    float relCoeff = 0.001f;

    void prepare(double sr, float attackMs, float releaseMs) noexcept {
        setTimes(sr, attackMs, releaseMs);
        env = 0.0f;
    }
    void setTimes(double sr, float attackMs, float releaseMs) noexcept {
        const float aSec = std::max(0.0001f, attackMs * 0.001f);
        const float rSec = std::max(0.001f, releaseMs * 0.001f);
        attCoeff = 1.0f - std::exp(-1.0f / static_cast<float>(sr * aSec));
        relCoeff = 1.0f - std::exp(-1.0f / static_cast<float>(sr * rSec));
    }
    void reset() noexcept { env = 0.0f; }
    float process(float x) noexcept {
        const float ax = std::fabs(sanitize(x));
        const float c = (ax > env) ? attCoeff : relCoeff;
        env += c * (ax - env);
        return env;
    }
};

// 17th-order Butterworth polyphase half-band upsampler/downsampler (>100 dB stopband rejection, 0.0007 dB passband ripple)
struct Oversampler2x {
    static constexpr int kStages = 4;
    static constexpr int kLatencySamples = 6;

    std::array<float, kStages> upA{}, upB{};
    std::array<float, kStages> dnA{}, dnB{};
    float dnPrev = 0.0f;

    // Exact closed-form 17th-order Butterworth half-band polyphase all-pass coefficients: tan^2(pi*k / 34)
    static constexpr std::array<float, kStages> kA = {
        0.008586551f, 0.080954209f,
        0.247945074f, 0.570274096f
    };
    static constexpr std::array<float, kStages> kB = {
        0.034943721f, 0.150080359f,
        0.383376177f, 0.831051850f
    };

    void reset() noexcept {
        upA.fill(0.0f);
        upB.fill(0.0f);
        dnA.fill(0.0f);
        dnB.fill(0.0f);
        dnPrev = 0.0f;
    }

    static float ap(float x, float& s, float c) noexcept {
        const float y = c * x + s;
        s = sanitize(x - c * y);
        return sanitize(y);
    }

    static float runBranch(float x, std::array<float, kStages>& st, const std::array<float, kStages>& coeffs) noexcept {
        float y = x;
        for (int i = 0; i < kStages; ++i) {
            y = ap(y, st[static_cast<size_t>(i)], coeffs[static_cast<size_t>(i)]);
        }
        return y;
    }

    template <typename Fn>
    float process(float input, Fn&& shaper) noexcept {
        // Upsample 1 -> 2 samples via polyphase all-pass branches
        const float s0 = runBranch(input, upA, kA);
        const float s1 = runBranch(input, upB, kB);

        const float y0 = sanitize(shaper(s0));
        const float y1 = sanitize(shaper(s1));

        // Downsample 2 -> 1
        const float a = runBranch(y0, dnA, kA);
        const float b = runBranch(dnPrev, dnB, kB);
        dnPrev = y1;
        return sanitize(0.5f * (a + b));
    }
};

// Shared Rhythmic Modulation Engine for FreakFilter 1/2, PhaseQueen, PanBox, TremoloBox
struct RhythmModEngine {
    double sr = 48000.0;
    float phase = 0.0f;
    float smoothVal = 0.5f;
    float shTarget = 0.5f;
    int lastStep = -1;
    EnvelopeFollower env;
    Rng rng;

    static constexpr int kNumPatterns = 8;
    static constexpr std::array<std::array<float, 16>, kNumPatterns> kPatterns = {{
        {{1.0f, 0.2f, 0.7f, 0.2f, 0.9f, 0.15f, 0.6f, 0.35f, 1.0f, 0.25f, 0.8f, 0.2f, 0.9f, 0.4f, 0.7f, 0.1f}}, // Classic Funk
        {{1.0f, 0.0f, 0.0f, 0.8f, 0.0f, 0.0f, 0.9f, 0.0f, 1.0f, 0.0f, 0.5f, 0.8f, 0.0f, 0.6f, 0.0f, 0.3f}}, // Tresillo
        {{1.0f, 0.85f, 0.65f, 0.45f, 0.25f, 0.1f, 0.0f, 0.2f, 0.9f, 0.7f, 0.5f, 0.3f, 0.15f, 0.0f, 0.4f, 0.7f}}, // Ramp Down
        {{0.1f, 0.9f, 0.1f, 0.9f, 0.1f, 0.9f, 0.1f, 0.9f, 0.2f, 1.0f, 0.2f, 1.0f, 0.1f, 0.8f, 0.4f, 0.6f}}, // Trance Gate
        {{1.0f, 0.0f, 0.4f, 0.9f, 0.2f, 0.0f, 1.0f, 0.3f, 0.0f, 0.8f, 0.5f, 0.0f, 0.9f, 0.2f, 0.7f, 0.1f}}, // Breakbeat
        {{0.0f, 0.2f, 0.5f, 0.8f, 1.0f, 0.8f, 0.5f, 0.2f, 0.0f, 0.3f, 0.7f, 1.0f, 0.6f, 0.3f, 0.1f, 0.0f}}, // Swell Wave
        {{1.0f, 0.0f, 0.7f, 0.0f, 0.5f, 1.0f, 0.0f, 0.8f, 0.0f, 0.4f, 1.0f, 0.0f, 0.7f, 0.0f, 0.9f, 0.2f}}, // Euclidean 5/16
        {{0.95f, 0.4f, 0.8f, 0.2f, 0.6f, 0.9f, 0.1f, 0.5f, 1.0f, 0.3f, 0.75f, 0.15f, 0.85f, 0.5f, 0.25f, 0.65f}} // Randomish
    }};

    void prepare(double sampleRate) noexcept {
        sr = std::max(8000.0, sampleRate);
        env.prepare(sr, 4.0f, 110.0f);
        rng.seed(0xC0FFEE11u);
        reset();
    }

    void reset() noexcept {
        phase = 0.0f;
        smoothVal = 0.5f;
        shTarget = 0.5f;
        lastStep = -1;
        env.reset();
    }

    // shape: 0=Sine, 1=Triangle, 2=RampUp, 3=RampDown, 4=Square, 5=Random S&H
    static float evalWave(float ph, int shape) noexcept {
        ph = ph - std::floor(ph);
        switch (shape) {
            case 0: return 0.5f - 0.5f * std::cos(kTwoPi * ph);
            case 1: return ph < 0.5f ? (ph * 2.0f) : (2.0f - ph * 2.0f);
            case 2: return ph;
            case 3: return 1.0f - ph;
            case 4: return ph < 0.5f ? 1.0f : 0.0f;
            default: return 0.5f - 0.5f * std::cos(kTwoPi * ph);
        }
    }

    // mode: 0=LFO, 1=Rhythm, 2=EnvUp, 3=EnvDown, 4=Random, 5=Step
    float tick(float audioIn, float rateHz, int mode, int lfoShape, int patternIdx, float groove01 = 0.0f, float feel = 0.0f) noexcept {
        return evalFromPhase(audioIn, rateHz, mode, lfoShape, patternIdx, groove01, feel, false, 0.0);
    }

    // Host PPQ-locked tick for deterministic DAW automation and bounce repeatability
    float tickSynced(float audioIn, float rateHz, bool sync, int divisionIdx,
                     const TransportInfo& tr, int sampleIdx, int mode, int lfoShape,
                     int patternIdx, float groove01 = 0.0f, float feel = 0.0f,
                     float phaseOffset01 = 0.0f) noexcept {
        if (sync && tr.isPlaying && tr.bpm > 1.0) {
            const double safeBpm = std::clamp(tr.bpm, 30.0, 300.0);
            const double beat = tr.ppqPosition + (static_cast<double>(sampleIdx) / sr) * (safeBpm / 60.0);
            const double cycBeats = static_cast<double>(divisionBeats(divisionIdx)) *
                                    ((mode == 1 || mode == 5) ? 4.0 : 1.0);
            double target = std::fmod(beat / std::max(0.0625, cycBeats) + static_cast<double>(phaseOffset01), 1.0);
            if (target < 0.0) target += 1.0;
            return evalFromPhase(audioIn, rateHz, mode, lfoShape, patternIdx, groove01, feel, true, target);
        }
        return evalFromPhase(audioIn, rateHz, mode, lfoShape, patternIdx, groove01, feel, false, 0.0, phaseOffset01);
    }

    float evalFromPhase(float audioIn, float rateHz, int mode, int lfoShape, int patternIdx,
                        float groove01, float feel, bool useExternalPhase, double extPhase,
                        float extraOffset = 0.0f) noexcept {
        const float envVal = clampf(env.process(audioIn) * 3.5f, 0.0f, 1.0f);
        if (useExternalPhase) {
            const float targetP = static_cast<float>(extPhase);
            float diff = targetP - phase;
            if (diff > 0.5f) diff -= 1.0f;
            if (diff < -0.5f) diff += 1.0f;
            if (std::fabs(diff) > 0.02f) {
                phase += diff * 0.25f;
                phase -= std::floor(phase);
            } else {
                phase = targetP;
            }
        } else {
            const float safeRate = clampf(rateHz, 0.03f, 24.0f);
            phase += safeRate / static_cast<float>(sr);
            if (phase >= 1.0f) phase -= std::floor(phase);
        }

        float swungPhase = phase + feel * 0.08f + extraOffset;
        swungPhase -= std::floor(swungPhase);
        if (groove01 > 0.001f) {
            const float g = clampf(groove01, 0.0f, 1.0f) * 0.22f;
            // Apply swing warp inside each 1/8 pair
            const float pairPos = std::fmod(swungPhase * 8.0f, 1.0f);
            const float pairIdx = std::floor(swungPhase * 8.0f);
            const float split = 0.5f + g;
            const float warped = (pairPos < split)
                ? (pairPos / split) * 0.5f
                : 0.5f + ((pairPos - split) / (1.0f - split)) * 0.5f;
            swungPhase = (pairIdx + warped) * (1.0f / 8.0f);
        }

        const int step = clampi(static_cast<int>(swungPhase * 16.0f), 0, 15);
        if (step != lastStep) {
            lastStep = step;
            shTarget = rng.nextUnipolar();
        }

        float raw = 0.5f;
        const int pat = clampi(patternIdx, 0, kNumPatterns - 1);
        switch (mode) {
            case 0: // LFO
                raw = (lfoShape == 5) ? shTarget : evalWave(swungPhase, lfoShape);
                break;
            case 1: // Rhythm (smoothed pulse envelope)
                raw = kPatterns[static_cast<size_t>(pat)][static_cast<size_t>(step)];
                break;
            case 2: // Env Up
                raw = envVal;
                break;
            case 3: // Env Down
                raw = 1.0f - envVal;
                break;
            case 4: // Random S&H
                raw = shTarget;
                break;
            case 5: // Step hard
                raw = kPatterns[static_cast<size_t>(pat)][static_cast<size_t>(step)];
                smoothVal += 0.12f * (raw - smoothVal); // Click-free ultra-fast step transition (~0.2 ms)
                return clampf(smoothVal, 0.0f, 1.0f);
            default:
                raw = evalWave(swungPhase, 0);
                break;
        }
        const float sm = (mode == 1) ? 0.008f : 0.0035f;
        smoothVal += sm * (raw - smoothVal);
        return clampf(smoothVal, 0.0f, 1.0f);
    }

    float getEnv() const noexcept { return clampf(env.env * 3.5f, 0.0f, 1.0f); }
};

// Tracks stereo RMS, peak, and phase correlation per block
struct MeterTracker {
    float inPeakL = 0.0f, inPeakR = 0.0f;
    float outPeakL = 0.0f, outPeakR = 0.0f;
    float inSumSqL = 0.0f, inSumSqR = 0.0f;
    float outSumSqL = 0.0f, outSumSqR = 0.0f;
    float corrLL = 0.0f, corrRR = 0.0f, corrLR = 0.0f;
    int count = 0;

    void beginBlock() noexcept {
        inPeakL = inPeakR = outPeakL = outPeakR = 0.0f;
        inSumSqL = inSumSqR = outSumSqL = outSumSqR = 0.0f;
        corrLL = corrRR = corrLR = 0.0f;
        count = 0;
    }

    void addInput(float l, float r) noexcept {
        inPeakL = std::max(inPeakL, std::fabs(l));
        inPeakR = std::max(inPeakR, std::fabs(r));
        inSumSqL += l * l;
        inSumSqR += r * r;
    }

    void addOutput(float l, float r) noexcept {
        outPeakL = std::max(outPeakL, std::fabs(l));
        outPeakR = std::max(outPeakR, std::fabs(r));
        outSumSqL += l * l;
        outSumSqR += r * r;
        corrLL += l * l;
        corrRR += r * r;
        corrLR += l * r;
        ++count;
    }

    void finish(MeterSnapshot& snap, float grDb = 0.0f, float modVal = 0.0f, float auxVal = 0.0f) const noexcept {
        const float inv = count > 0 ? (1.0f / static_cast<float>(count)) : 0.0f;
        snap.inPeakL = std::max(inPeakL, snap.inPeakL * 0.7f);
        snap.inPeakR = std::max(inPeakR, snap.inPeakR * 0.7f);
        snap.outPeakL = std::max(outPeakL, snap.outPeakL * 0.7f);
        snap.outPeakR = std::max(outPeakR, snap.outPeakR * 0.7f);
        snap.inRmsL = std::sqrt(inSumSqL * inv);
        snap.inRmsR = std::sqrt(inSumSqR * inv);
        snap.outRmsL = std::sqrt(outSumSqL * inv);
        snap.outRmsR = std::sqrt(outSumSqR * inv);
        snap.gainReductionDb = grDb;
        const float denom = std::sqrt(corrLL * corrRR);
        snap.correlation = denom > 1.0e-8f ? clampf(corrLR / denom, -1.0f, 1.0f) : 1.0f;
        snap.modValue = modVal;
        snap.auxValue = auxVal;
    }
};

// Compact delay-line Schroeder all-pass diffuser for lush transient density
struct DelayAllPass {
    std::vector<float> buf;
    int mask = 0;
    int writeIdx = 0;
    int delaySamp = 64;

    void prepare(double sr, float delayMs) noexcept {
        delaySamp = std::max(8, static_cast<int>(std::round(delayMs * 0.001 * sr)));
        int pow2 = 64;
        while (pow2 < delaySamp + 8) pow2 <<= 1;
        buf.assign(static_cast<size_t>(pow2), 0.0f);
        mask = pow2 - 1;
        writeIdx = 0;
    }

    void reset() noexcept {
        std::fill(buf.begin(), buf.end(), 0.0f);
        writeIdx = 0;
    }

    float process(float x, float g = 0.62f) noexcept {
        if (buf.empty()) return x;
        const float d = buf[static_cast<size_t>((writeIdx - delaySamp) & mask)];
        const float v = sanitize(x + g * d);
        buf[static_cast<size_t>(writeIdx)] = v;
        writeIdx = (writeIdx + 1) & mask;
        return sanitize(d - g * v);
    }
};

// 8-line modulated Walsh-Hadamard FDN Plate Reverb Tank with Schroeder diffusers & chirp dispersion
struct PlateReverbTank {
    static constexpr int kLines = 8;
    std::array<DelayAllPass, 4> preDiffL{}, preDiffR{};
    std::array<AllPassStage, 4> diffL{}, diffR{};
    std::array<InterpolatedDelayLine, kLines> lines{};
    std::array<OnePoleLP, kLines> dampLP{};
    std::array<OnePoleHP, kLines> lowCutHP{};
    std::array<float, kLines> tankState{};
    double sr = 48000.0;
    float modPhase = 0.0f;
    float sizeScale = 1.0f;
    float lastDampHz = -1.0f;
    float lastLowCutHz = -1.0f;
    std::array<float, kLines> baseMs = {23.3f, 29.7f, 34.9f, 41.3f, 47.9f, 54.7f, 61.9f, 70.1f};

    void prepare(double sampleRate, float scale = 1.0f) noexcept {
        static constexpr std::array<float, kLines> kPrimeMs = {
            23.3f, 29.7f, 34.9f, 41.3f, 47.9f, 54.7f, 61.9f, 70.1f
        };
        sizeScale = clampf(scale, 0.55f, 1.5f);
        prepare(sampleRate, kPrimeMs);
    }

    void prepare(double sampleRate, const std::array<float, kLines>& lineMs) noexcept {
        sr = std::max(8000.0, sampleRate);
        baseMs = lineMs;
        static constexpr std::array<float, 4> kPreMsL = {2.13f, 3.79f, 5.87f, 8.63f};
        static constexpr std::array<float, 4> kPreMsR = {2.39f, 4.07f, 6.19f, 9.11f};
        for (int i = 0; i < 4; ++i) {
            preDiffL[static_cast<size_t>(i)].prepare(sr, kPreMsL[static_cast<size_t>(i)]);
            preDiffR[static_cast<size_t>(i)].prepare(sr, kPreMsR[static_cast<size_t>(i)]);
        }
        for (int i = 0; i < kLines; ++i) {
            lines[static_cast<size_t>(i)].prepare(sr, 0.25f);
            dampLP[static_cast<size_t>(i)].setCutoff(6500.0f, sr);
            lowCutHP[static_cast<size_t>(i)].setCutoff(110.0f, sr);
        }
        lastDampHz = 6500.0f;
        lastLowCutHz = 110.0f;
        reset();
    }

    void setSizeScale(float scale) noexcept {
        sizeScale = clampf(scale, 0.55f, 1.5f);
    }

    void reset() noexcept {
        for (auto& d : preDiffL) d.reset();
        for (auto& d : preDiffR) d.reset();
        for (auto& d : diffL) d.reset();
        for (auto& d : diffR) d.reset();
        for (auto& l : lines) l.reset();
        for (auto& f : dampLP) f.reset();
        for (auto& f : lowCutHP) f.reset();
        tankState.fill(0.0f);
        modPhase = 0.0f;
    }

    void processStereo(float inL, float inR, float& outL, float& outR,
                       float decay01, float dampHz, float lowCutHz,
                       float modRateHz, float modDepthMs,
                       float dispersion, bool freeze) noexcept {
        // 1. Input Schroeder delay-line diffusion cascade for smooth transient smear
        float xL = inL;
        float xR = inR;
        const float diffG = clampf(0.48f + dispersion * 0.22f, 0.35f, 0.72f);
        for (int i = 0; i < 4; ++i) {
            xL = preDiffL[static_cast<size_t>(i)].process(xL, diffG);
            xR = preDiffR[static_cast<size_t>(i)].process(xR, diffG);
        }

        // 2. First-order dispersive chirp all-passes for authentic metallic plate whip
        static constexpr std::array<float, 4> kDiffA = {0.625f, 0.56f, 0.49f, 0.42f};
        const float dispScale = clampf(0.65f + dispersion * 0.3f, 0.4f, 0.92f);
        for (int i = 0; i < 4; ++i) {
            xL = diffL[static_cast<size_t>(i)].process(xL, kDiffA[static_cast<size_t>(i)] * dispScale);
            xR = diffR[static_cast<size_t>(i)].process(xR, kDiffA[static_cast<size_t>(i)] * dispScale);
        }

        if (std::fabs(dampHz - lastDampHz) > 2.0f) {
            lastDampHz = dampHz;
            for (int i = 0; i < kLines; ++i) dampLP[static_cast<size_t>(i)].setCutoff(dampHz, sr);
        }
        if (std::fabs(lowCutHz - lastLowCutHz) > 1.0f) {
            lastLowCutHz = lowCutHz;
            for (int i = 0; i < kLines; ++i) lowCutHP[static_cast<size_t>(i)].setCutoff(lowCutHz, sr);
        }

        modPhase += clampf(modRateHz, 0.05f, 6.0f) / static_cast<float>(sr);
        if (modPhase >= 1.0f) modPhase -= 1.0f;

        // Map decay01 (0.5s .. 30s) calibrated for 8-line average loop (~45 ms)
        const float fb = freeze ? 0.9992f
                                : clampf(0.76f + 0.232f * std::pow(clampf(decay01, 0.0f, 1.0f), 0.55f), 0.45f, 0.994f);
        const float inject = freeze ? 0.0f : 0.62f;

        std::array<float, kLines> r{};
        for (int i = 0; i < kLines; ++i) {
            const float ph = modPhase + 0.125f * static_cast<float>(i);
            const float modMs = std::sin(kTwoPi * ph) * modDepthMs;
            const float dSamp = std::max(8.0f, (baseMs[static_cast<size_t>(i)] * sizeScale + modMs) * 0.001f * static_cast<float>(sr));
            r[static_cast<size_t>(i)] = lines[static_cast<size_t>(i)].readHermite(dSamp);
        }

        // Fast 3-stage 8x8 Walsh-Hadamard orthogonal butterfly (unitary scale = 1/sqrt(8))
        std::array<float, kLines> m = r;
        for (int stride = 1; stride < kLines; stride <<= 1) {
            for (int i = 0; i < kLines; i += stride * 2) {
                for (int j = 0; j < stride; ++j) {
                    const float u = m[static_cast<size_t>(i + j)];
                    const float v = m[static_cast<size_t>(i + j + stride)];
                    m[static_cast<size_t>(i + j)] = u + v;
                    m[static_cast<size_t>(i + j + stride)] = u - v;
                }
            }
        }
        constexpr float kH8Scale = 0.35355339f; // 1 / sqrt(8)

        const std::array<float, kLines> in = {
            xL, xR,
            xL * 0.8f + xR * 0.2f, xR * 0.8f + xL * 0.2f,
            xL * 0.6f - xR * 0.4f, xR * 0.6f - xL * 0.4f,
            -xL * 0.7f - xR * 0.3f, -xR * 0.7f - xL * 0.3f
        };

        for (int i = 0; i < kLines; ++i) {
            float v = m[static_cast<size_t>(i)] * kH8Scale * fb;
            if (!freeze) {
                v = dampLP[static_cast<size_t>(i)].process(v);
                v = lowCutHP[static_cast<size_t>(i)].process(v);
            }
            v = softLimit(v + in[static_cast<size_t>(i)] * inject, 3.5f);
            lines[static_cast<size_t>(i)].write(v);
            tankState[static_cast<size_t>(i)] = r[static_cast<size_t>(i)];
        }

        // Decorrelated stereo tap extraction across all 8 lines
        outL = sanitize(0.56f * (r[0] + r[2] - r[4] + r[6] - 0.32f * r[1]));
        outR = sanitize(0.56f * (r[1] - r[3] + r[5] + r[7] - 0.32f * r[0]));
    }
};

// 4-grain quadrature Hann overlapping granular pitch/splice helper for PrismGrain & AlterKid
struct StereoGrainShifter {
    static constexpr int kGrains = 4;
    InterpolatedDelayLine bufL, bufR;
    double sr = 48000.0;
    std::array<float, kGrains> phases = {0.0f, 0.25f, 0.5f, 0.75f};
    std::array<float, kGrains> jitters = {0.0f, 0.0f, 0.0f, 0.0f};
    std::array<float, kGrains> pans = {0.5f, 0.5f, 0.5f, 0.5f};
    float phaseA = 0.0f;
    float phaseB = 0.5f;
    Rng rng;

    void prepare(double sampleRate, float maxSec = 1.5f) noexcept {
        sr = std::max(8000.0, sampleRate);
        bufL.prepare(sr, maxSec);
        bufR.prepare(sr, maxSec);
        rng.seed(0xA17E2B0Fu);
        reset();
    }

    void reset() noexcept {
        bufL.reset();
        bufR.reset();
        phases = {0.0f, 0.25f, 0.5f, 0.75f};
        jitters.fill(0.0f);
        pans.fill(0.5f);
        phaseA = 0.0f;
        phaseB = 0.5f;
    }

    void writeInput(float l, float r) noexcept {
        bufL.write(l);
        bufR.write(r);
    }

    void readShifted(float& outL, float& outR,
                     float pitchSemitones,
                     float windowMs,
                     float baseDelayMs,
                     bool reverseGrain,
                     float scatter01) noexcept {
        const float semi = clampf(pitchSemitones, -24.0f, 24.0f);
        const float winSamp = std::max(128.0f, clampf(windowMs, 12.0f, 800.0f) * 0.001f * static_cast<float>(sr));
        const float baseSamp = std::max(8.0f, baseDelayMs * 0.001f * static_cast<float>(sr));

        // Phase-pure unity passthrough at exact center latency when unshifted & non-reversed
        if (std::fabs(semi) < 0.005f && !reverseGrain && scatter01 < 0.01f) {
            const float center = baseSamp + 0.5f * winSamp;
            outL = sanitize(bufL.readHermite(center));
            outR = sanitize(bufR.readHermite(center));
            return;
        }

        const float ratio = std::pow(2.0f, semi * (1.0f / 12.0f));
        const float rate = std::max(1.0f / winSamp * 0.02f,
                                    std::fabs(reverseGrain ? (ratio + 1.0f) : (1.0f - ratio)) / winSamp);
        const bool sweepUp = reverseGrain ? true : (ratio < 1.0f);

        float sumL = 0.0f;
        float sumR = 0.0f;
        for (int g = 0; g < kGrains; ++g) {
            float& ph = phases[static_cast<size_t>(g)];
            ph += rate;
            if (ph >= 1.0f) {
                ph -= std::floor(ph);
                jitters[static_cast<size_t>(g)] = rng.nextBipolar() * scatter01 * winSamp * 0.45f;
                pans[static_cast<size_t>(g)] = clampf(0.5f + rng.nextBipolar() * scatter01 * 0.48f, 0.0f, 1.0f);
            }

            const float off = baseSamp + std::max(0.0f, (sweepUp ? ph : (1.0f - ph)) * winSamp + jitters[static_cast<size_t>(g)]);
            // 4 quadrature Hann windows sum to exactly 2.0 -> scale by 0.5 for unity gain
            const float w = 0.25f * (1.0f - std::cos(kTwoPi * ph));
            const float gL = bufL.readHermite(off) * w;
            const float gR = bufR.readHermite(off) * w;

            if (scatter01 > 0.02f) {
                const float pan = pans[static_cast<size_t>(g)];
                const float pgL = std::cos(pan * kPi * 0.5f) * 1.414f;
                const float pgR = std::sin(pan * kPi * 0.5f) * 1.414f;
                const float mono = 0.5f * (gL + gR);
                sumL += lerp(gL, mono * pgL, scatter01);
                sumR += lerp(gR, mono * pgR, scatter01);
            } else {
                sumL += gL;
                sumR += gR;
            }
        }
        phaseA = phases[0];
        phaseB = phases[2];
        outL = sanitize(sumL);
        outR = sanitize(sumR);
    }
};

} // namespace toys::dsp
