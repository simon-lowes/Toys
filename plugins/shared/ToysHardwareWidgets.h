#pragma once

#include "ToysFaceplates.h"
#include "ToysLookAndFeel.h"
#include "toys/ToyProcessor.h"
#include "toys/ToyTypes.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>

namespace toys::plugin {

// =============================================================================
// Shared parameter conversion & formatting helpers (mirrors ToyCatalog / §2.3)
// =============================================================================
inline bool isBipolarSpec(const ParamSpec& spec) noexcept {
    return spec.minVal < 0.0f && spec.maxVal > 0.0f && std::fabs(spec.defaultVal) < 0.01f;
}

inline float paramToNorm(float val, const ParamSpec& spec) noexcept {
    const float span = spec.maxVal - spec.minVal;
    if (span <= 0.0f) return 0.0f;
    const float t = juce::jlimit(0.0f, 1.0f, (val - spec.minVal) / span);
    return (spec.skew > 0.0f && std::fabs(spec.skew - 1.0f) > 1e-4f) ? std::pow(t, spec.skew) : t;
}

inline float normToParam(float norm, const ParamSpec& spec) noexcept {
    const float n = juce::jlimit(0.0f, 1.0f, norm);
    const float t = (spec.skew > 0.0f && std::fabs(spec.skew - 1.0f) > 1e-4f)
                        ? std::pow(n, 1.0f / spec.skew)
                        : n;
    float v = spec.minVal + t * (spec.maxVal - spec.minVal);
    if (spec.step > 0.0f) {
        v = spec.minVal + std::round((v - spec.minVal) / spec.step) * spec.step;
    }
    return juce::jlimit(spec.minVal, spec.maxVal, v);
}

inline juce::String formatParamReadout(const ParamSpec& spec, float val) {
    if (spec.kind == ParamKind::Bool) return val >= 0.5f ? "ON" : "OFF";
    if (spec.kind == ParamKind::Choice && !spec.choices.empty()) {
        const int idx = juce::jlimit(0, static_cast<int>(spec.choices.size()) - 1,
                                     static_cast<int>(std::round(val)));
        return juce::String(spec.choices[static_cast<size_t>(idx)]);
    }

    const char* unit = spec.unit ? spec.unit : "";
    const bool neg = val < -0.005f;
    const juce::String sign = isBipolarSpec(spec) && val > 0.005f ? "+" : (neg ? juce::String::charToString(0x2212) : "");
    const float av = std::fabs(val);

    if (std::strcmp(unit, "Hz") == 0) {
        if (av >= 1000.0f) return juce::String(av / 1000.0f, av >= 10000.0f ? 1 : 2) + " kHz";
        if (av >= 100.0f) return juce::String(static_cast<int>(std::round(av))) + " Hz";
        return juce::String(av, 1) + " Hz";
    }
    if (std::strcmp(unit, "ms") == 0) {
        if (av >= 1000.0f) return juce::String(av / 1000.0f, 2) + " s";
        if (av >= 100.0f) return juce::String(static_cast<int>(std::round(av))) + " ms";
        return juce::String(av, 1) + " ms";
    }
    if (std::strcmp(unit, "s") == 0) return juce::String(av, av >= 10.0f ? 1 : 2) + " s";
    if (std::strcmp(unit, "dB") == 0) return sign + juce::String(av, 1) + " dB";
    if (std::strcmp(unit, "st") == 0) return sign + juce::String(av, 1) + " st";
    if (std::strcmp(unit, "ct") == 0) return sign + juce::String(static_cast<int>(std::round(av))) + " ct";
    if (std::strcmp(unit, "BPM") == 0) return juce::String(static_cast<int>(std::round(val))) + " BPM";

    // Normalized 0..1 or -1..+1 parameters displayed as percentage
    if (spec.minVal >= -1.01f && spec.maxVal <= 1.01f && spec.step < 0.1f && unit[0] == '\0') {
        return sign + juce::String(static_cast<int>(std::round(av * 100.0f))) + "%";
    }
    return sign + juce::String(av, 1) + (unit[0] ? (juce::String(" ") + unit) : juce::String());
}

inline double parseSmartParamText(const juce::String& raw, const ParamSpec& spec) {
    auto s = raw.trim().toLowerCase();
    s = s.replaceCharacter(0x2212, '-');
    bool pct = s.endsWithChar('%');
    if (pct) s = s.dropLastCharacters(1).trim();
    float mult = 1.0f;
    if (s.endsWith("khz")) { mult = 1000.0f; s = s.dropLastCharacters(3).trim(); }
    else if (s.endsWithChar('k')) { mult = 1000.0f; s = s.dropLastCharacters(1).trim(); }
    else if (s.endsWith("hz")) { s = s.dropLastCharacters(2).trim(); }
    else if (s.endsWith("ms")) { s = s.dropLastCharacters(2).trim(); }
    else if (s.endsWith("db")) { s = s.dropLastCharacters(2).trim(); }
    else if (s.endsWith("st")) { s = s.dropLastCharacters(2).trim(); }
    else if (s.endsWith("ct")) { s = s.dropLastCharacters(2).trim(); }
    else if (s.endsWithChar('s') && spec.unit && std::strcmp(spec.unit, "ms") == 0) {
        mult = 1000.0f; s = s.dropLastCharacters(1).trim();
    } else if (s.endsWithChar('s')) {
        s = s.dropLastCharacters(1).trim();
    }
    double v = s.getDoubleValue() * mult;
    if (pct && spec.minVal >= -1.01f && spec.maxVal <= 1.01f) v *= 0.01;
    return juce::jlimit(static_cast<double>(spec.minVal), static_cast<double>(spec.maxVal), v);
}

// =============================================================================
// AnalogVuMeterComponent — ANSI C16.5 / IEC 60268-17 ballistic spring-mass VU
// zeta = 0.813, omega_n = 13.52 rad/s -> 99% @ 300ms, +1.24% overshoot
// =============================================================================
class AnalogVuMeterComponent final : public juce::Component {
public:
    enum class Style { WestonBuff, VintageAged, BbcBlack };

    explicit AnalogVuMeterComponent(Style s = Style::VintageAged, const juce::String& label = "VU")
        : style_(s), label_(label) {
        setOpaque(false);
        setAccessible(true);
        setTitle(label + " Meter");
    }

    void setStyle(Style s) noexcept { style_ = s; repaint(); }
    void setLabel(const juce::String& l) { label_ = l; repaint(); }

    // Feeds RMS linear (needle ballistics) and optional fast peak linear (clip LED)
    void setLevel(float rmsLinear, float peakLinear = -1.0f) noexcept {
        const float rms = juce::jmax(1.0e-5f, rmsLinear);
        // Calibrate 0 VU at ~0.35 RMS (-9 dBFS) so typical music dances naturally on the dial
        const float vuDb = 20.0f * std::log10(rms / 0.35f);
        targetPos_ = vuDbToNeedle01(vuDb);

        const float pk = (peakLinear >= 0.0f) ? peakLinear : rmsLinear;
        if (pk >= 0.94f) {
            peakLedHold_ = 0.8f;
        }
    }

    void step(float dtSec) noexcept {
        constexpr float kOmegaN = 13.52f;
        constexpr float kZeta = 0.813f;
        float rem = juce::jlimit(0.0f, 0.1f, dtSec);
        while (rem > 0.0f) {
            const float h = juce::jmin(0.004f, rem);
            const float acc = (kOmegaN * kOmegaN) * (targetPos_ - needlePos_)
                            - (2.0f * kZeta * kOmegaN) * needleVel_;
            needleVel_ += acc * h;
            needlePos_ += needleVel_ * h;
            rem -= h;
        }
        needlePos_ = juce::jlimit(-0.08f, 1.08f, needlePos_);
        peakLedHold_ = juce::jmax(0.0f, peakLedHold_ - dtSec);
        repaint();
    }

    void paint(juce::Graphics& g) override {
        const auto outer = getLocalBounds().toFloat().reduced(0.5f);
        if (outer.getWidth() < 24.0f || outer.getHeight() < 20.0f) return;

        // Recessed Bakelite enclosure
        g.setColour(juce::Colour(0xFF101114));
        g.fillRoundedRectangle(outer, 5.0f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.10f));
        g.drawRoundedRectangle(outer, 5.0f, 0.8f);

        const auto face = outer.reduced(3.5f);
        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(face, 3.0f);
            g.reduceClipRegion(clip);

            const bool isBbc = (style_ == Style::BbcBlack);
            const juce::Colour bg = isBbc ? juce::Colour(0xFF181A1C)
                                          : (style_ == Style::WestonBuff ? juce::Colour(0xFFF5E6C4)
                                                                         : juce::Colour(0xFFE8D5A8));
            g.setColour(bg);
            g.fillRect(face);

            // Incandescent #47 dual tungsten bulb glow for vintage dials
            if (!isBbc) {
                const float glowAlpha = style_ == Style::VintageAged ? 0.50f : 0.30f;
                juce::ColourGradient bL(juce::Colour(0xFFFFC680).withAlpha(glowAlpha),
                                        face.getX() + face.getWidth() * 0.24f, face.getBottom() - 2.0f,
                                        juce::Colour(0xFFFFC680).withAlpha(0.0f),
                                        face.getX() + face.getWidth() * 0.24f, face.getY() - face.getHeight() * 0.1f, true);
                g.setGradientFill(bL);
                g.fillRect(face);

                juce::ColourGradient bR(juce::Colour(0xFFFFC680).withAlpha(glowAlpha),
                                        face.getRight() - face.getWidth() * 0.24f, face.getBottom() - 2.0f,
                                        juce::Colour(0xFFFFC680).withAlpha(0.0f),
                                        face.getRight() - face.getWidth() * 0.24f, face.getY() - face.getHeight() * 0.1f, true);
                g.setGradientFill(bR);
                g.fillRect(face);
            }

            // Pivot placed beneath bottom edge for natural arc sweep
            const float cx = face.getCentreX();
            const float cy = face.getBottom() + face.getHeight() * 0.34f;
            const float arcR = juce::jmin(face.getWidth() * 0.56f, face.getHeight() * 1.12f);
            constexpr float aMin = -0.82f;
            constexpr float aMax = 0.82f;
            const float aZero = aMin + vuDbToNeedle01(0.0f) * (aMax - aMin);

            const juce::Colour ink = isBbc ? juce::Colour(0xFFEBE8E0) : juce::Colour(0xFF1F1B16);
            const juce::Colour redZone = juce::Colour(0xFFCC3333);

            // Scale arcs
            juce::Path mainArc;
            mainArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, aMin, aZero, true);
            g.setColour(ink.withAlpha(0.85f));
            g.strokePath(mainArc, juce::PathStrokeType(1.1f));

            juce::Path redArc;
            redArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, aZero, aMax, true);
            g.setColour(redZone);
            g.strokePath(redArc, juce::PathStrokeType(2.4f));

            // Ticks & numerals
            static constexpr float kTicks[] = {-20.0f, -10.0f, -7.0f, -5.0f, -3.0f, 0.0f, 1.0f, 2.0f, 3.0f};
            g.setFont(juce::FontOptions(juce::jlimit(6.5f, 9.0f, face.getHeight() * 0.145f), juce::Font::bold));
            for (float db : kTicks) {
                const float n = vuDbToNeedle01(db);
                const float a = aMin + n * (aMax - aMin);
                const float sa = std::sin(a), ca = -std::cos(a);
                const bool isRed = (db > 0.01f);
                const float r0 = arcR - (db == 0.0f || db == -20.0f ? 6.0f : 4.2f);
                g.setColour(isRed ? redZone : ink);
                g.drawLine(cx + sa * r0, cy + ca * r0, cx + sa * (arcR + 1.5f), cy + ca * (arcR + 1.5f),
                           db == 0.0f ? 1.4f : 0.9f);
                if (face.getHeight() >= 40.0f && (db == -20.0f || db == -10.0f || db == -3.0f || db == 0.0f || db == 3.0f)) {
                    const float tr = arcR - 11.5f;
                    const juce::String num = (db > 0.0f ? "+" : "") + juce::String(static_cast<int>(db));
                    g.drawText(num,
                               static_cast<int>(cx + sa * tr - 11.0f),
                               static_cast<int>(cy + ca * tr - 5.0f),
                               22, 10, juce::Justification::centred);
                }
            }

            // Center printed "VU" badge
            g.setColour(ink.withAlpha(0.76f));
            g.setFont(juce::FontOptions(juce::jlimit(8.0f, 11.0f, face.getHeight() * 0.19f), juce::Font::bold));
            g.drawText(label_, static_cast<int>(face.getX()), static_cast<int>(face.getY() + face.getHeight() * 0.56f),
                       static_cast<int>(face.getWidth()), 14, juce::Justification::centred);

            // Moving-coil needle + soft shadow on dial paper
            const float na = aMin + needlePos_ * (aMax - aMin);
            const float tipR = arcR + 1.8f;
            const float nx = cx + std::sin(na) * tipR;
            const float ny = cy - std::cos(na) * tipR;
            if (!isBbc) {
                g.setColour(juce::Colour(0xFF1A1208).withAlpha(0.28f));
                g.drawLine(cx + 1.8f, cy + 1.8f, nx + 1.8f, ny + 1.8f, 1.8f);
            }
            g.setColour(isBbc ? juce::Colour(0xFFF5F2EC) : juce::Colour(0xFF1A1A1A));
            g.drawLine(cx, cy, nx, ny, isBbc ? 1.2f : 1.7f);

            // Lower pivot cap
            const float capR = juce::jmin(12.0f, face.getHeight() * 0.22f);
            g.setColour(juce::Colour(0xFF18191C));
            g.fillEllipse(cx - capR, face.getBottom() - capR * 0.55f, capR * 2.0f, capR * 2.0f);

            // Recessed inner shadow & diagonal curved glass reflection
            juce::ColourGradient topSh(juce::Colours::black.withAlpha(0.45f), face.getX(), face.getY(),
                                       juce::Colours::transparentBlack, face.getX(), face.getY() + 10.0f, false);
            g.setGradientFill(topSh);
            g.fillRect(face.getX(), face.getY(), face.getWidth(), 10.0f);

            juce::ColourGradient glass(juce::Colours::white.withAlpha(0.14f), face.getX(), face.getY(),
                                       juce::Colours::transparentWhite, face.getCentreX(), face.getCentreY(), false);
            g.setGradientFill(glass);
            juce::Path sheen;
            sheen.addTriangle(face.getX(), face.getY(), face.getX() + face.getWidth() * 0.65f, face.getY(),
                              face.getX(), face.getBottom() * 0.7f);
            g.fillPath(sheen);

            // Peak / Clip LED corner indicator
            const float pr = 3.2f;
            const bool clipOn = peakLedHold_ > 0.0f;
            g.setColour(clipOn ? juce::Colour(0xFFFF4A38) : juce::Colour(0xFF3A1816));
            g.fillEllipse(face.getRight() - 9.0f - pr, face.getY() + 6.0f - pr, pr * 2.0f, pr * 2.0f);
            if (clipOn) {
                g.setColour(juce::Colour(0xFFFFD0B0).withAlpha(0.6f));
                g.fillEllipse(face.getRight() - 9.0f - 1.4f, face.getY() + 6.0f - 1.4f, 2.8f, 2.8f);
            }
        }
        g.setColour(juce::Colours::black.withAlpha(0.8f));
        g.drawRoundedRectangle(face, 3.0f, 1.0f);
    }

private:
    static float vuDbToNeedle01(float db) noexcept {
        // Non-linear ANSI scale mapping -20..+3 VU cleanly (0 VU sits near 0.72)
        const float clamped = juce::jlimit(-24.0f, 3.5f, db);
        const float lin = std::pow(10.0f, clamped / 20.0f);
        const float maxLin = std::pow(10.0f, 3.0f / 20.0f);
        return juce::jlimit(0.0f, 1.0f, lin / maxLin * 0.94f + 0.02f);
    }

    Style style_;
    juce::String label_;
    float targetPos_ = 0.0f;
    float needlePos_ = 0.0f;
    float needleVel_ = 0.0f;
    float peakLedHold_ = 0.0f;
};

// =============================================================================
// LedLadderComponent — 12-seg level or top-down GR ladder w/ peak hold & Dorrough
// =============================================================================
class LedLadderComponent final : public juce::Component {
public:
    enum class Mode { Level, GainReduction };
    enum class Orientation { Vertical, Horizontal };

    LedLadderComponent(Mode m = Mode::Level, Orientation o = Orientation::Vertical, int segs = 12,
                       const juce::String& label = "")
        : mode_(m), orient_(o), numSegs_(juce::jlimit(5, 20, segs)), label_(label) {
        setOpaque(false);
    }

    void setLevel(float linear) noexcept {
        const float db = 20.0f * std::log10(juce::jmax(1.0e-5f, linear));
        const float norm = juce::jlimit(0.0f, 1.0f, (db + 42.0f) / 45.0f); // -42..+3 dB
        value_ = juce::jmax(norm, value_ * 0.82f);
        avgValue_ = -1.0f;
        if (norm >= peakHold_) {
            peakHold_ = norm;
            holdTimer_ = 1.2f;
        }
    }

    void setAverageAndPeak(float avgLinear, float peakLinear) noexcept {
        const float avgDb = 20.0f * std::log10(juce::jmax(1.0e-5f, avgLinear));
        const float pkDb = 20.0f * std::log10(juce::jmax(1.0e-5f, peakLinear));
        avgValue_ = juce::jlimit(0.0f, 1.0f, (avgDb + 42.0f) / 45.0f);
        value_ = juce::jlimit(0.0f, 1.0f, (pkDb + 42.0f) / 45.0f);
        if (value_ >= peakHold_) {
            peakHold_ = value_;
            holdTimer_ = 1.2f;
        }
    }

    void setGrDb(float grDb) noexcept {
        const float norm = juce::jlimit(0.0f, 1.0f, grDb / 24.0f); // 0..24 dB top-down
        value_ = juce::jmax(norm, value_ * 0.78f);
        if (norm >= peakHold_) {
            peakHold_ = norm;
            holdTimer_ = 1.2f;
        }
    }

    void step(float dtSec) noexcept {
        if (holdTimer_ > 0.0f) holdTimer_ -= dtSec;
        else peakHold_ = juce::jmax(0.0f, peakHold_ - dtSec * 0.35f);
        repaint();
    }

    void paint(juce::Graphics& g) override {
        auto well = getLocalBounds().toFloat().reduced(0.5f);
        if (label_.isNotEmpty() && orient_ == Orientation::Vertical && well.getHeight() > 30.0f) {
            const auto lblArea = well.removeFromBottom(12.0f);
            g.setColour(juce::Colour(0xFFABA395));
            g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
            g.drawText(label_, lblArea.toNearestInt(), juce::Justification::centred);
        }

        // Smoked acrylic recessed bezel
        g.setColour(juce::Colour(0xFF0C0D0E));
        g.fillRoundedRectangle(well, 2.5f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.09f));
        g.drawRoundedRectangle(well, 2.5f, 0.75f);

        const auto inner = well.reduced(2.0f);
        const float gap = 1.6f;
        const bool isVert = (orient_ == Orientation::Vertical);
        const float segLen = ((isVert ? inner.getHeight() : inner.getWidth()) - gap * static_cast<float>(numSegs_ - 1))
                           / static_cast<float>(numSegs_);
        if (segLen < 1.2f) return;

        const float activeVal = (avgValue_ >= 0.0f) ? avgValue_ : value_;
        const int activeCount = static_cast<int>(std::ceil(activeVal * static_cast<float>(numSegs_) - 0.02f));
        const int peakIdx = static_cast<int>(std::round(peakHold_ * static_cast<float>(numSegs_ - 1)));
        const int instantIdx = (avgValue_ >= 0.0f && value_ > 0.02f)
                                   ? static_cast<int>(std::round(value_ * static_cast<float>(numSegs_ - 1)))
                                   : -1;

        for (int i = 0; i < numSegs_; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(juce::jmax(1, numSegs_ - 1));
            juce::Colour onCol;
            if (mode_ == Mode::GainReduction) {
                onCol = t < 0.45f ? juce::Colour(0xFFE89E38)
                                  : (t < 0.78f ? juce::Colour(0xFFD94A3A) : juce::Colour(0xFFFF4536));
            } else {
                onCol = t < 0.65f ? juce::Colour(0xFF68B25E)
                                  : (t < 0.86f ? juce::Colour(0xFFE5A93B) : juce::Colour(0xFFD94236));
            }
            const juce::Colour offCol = onCol.darker(2.4f).withAlpha(0.55f);

            const bool isLit = (i < activeCount) || (i == peakIdx && peakHold_ > 0.03f) || (i == instantIdx);
            juce::Rectangle<float> sr;
            if (isVert) {
                const float y = (mode_ == Mode::GainReduction)
                                    ? (inner.getY() + static_cast<float>(i) * (segLen + gap))
                                    : (inner.getBottom() - static_cast<float>(i + 1) * segLen - static_cast<float>(i) * gap);
                sr = {inner.getX(), y, inner.getWidth(), segLen};
            } else {
                const float x = (mode_ == Mode::GainReduction)
                                    ? (inner.getRight() - static_cast<float>(i + 1) * segLen - static_cast<float>(i) * gap)
                                    : (inner.getX() + static_cast<float>(i) * (segLen + gap));
                sr = {x, inner.getY(), segLen, inner.getHeight()};
            }

            g.setColour(isLit ? onCol : offCol);
            g.fillRoundedRectangle(sr, 1.0f);
            if (isLit) {
                g.setColour(juce::Colours::white.withAlpha(0.22f));
                g.fillRect(sr.getX() + 0.5f, sr.getY() + 0.5f, sr.getWidth() - 1.0f, juce::jmin(1.1f, sr.getHeight() * 0.35f));
            }
        }
    }

private:
    Mode mode_;
    Orientation orient_;
    int numSegs_;
    juce::String label_;
    float value_ = 0.0f;
    float avgValue_ = -1.0f;
    float peakHold_ = 0.0f;
    float holdTimer_ = 0.0f;
};

// =============================================================================
// HardwareKnob — JUCE Slider w/ 200px drag, Alt/DblClick reset, skew, tooltips
// =============================================================================
class HardwareKnob final : public juce::Slider {
public:
    explicit HardwareKnob(const ParamSpec& spec, const juce::String& knobStyle = "collet",
                          juce::Colour accent = juce::Colour(0xFFD95D39),
                          uint32_t capColourHex = 0u, bool showTextBox = true)
        : spec_(spec) {
        setSliderStyle(juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle(showTextBox ? juce::Slider::TextBoxBelow : juce::Slider::NoTextBox,
                        false, 64, 14);
        setVelocityBasedMode(false);
        setMouseDragSensitivity(200);
        setRange(spec.minVal, spec.maxVal, spec.step > 0.0f ? spec.step : 0.0);
        if (spec.skew > 0.0f && std::fabs(spec.skew - 1.0f) > 1e-4f) {
            setSkewFactor(spec.skew);
        }
        setDoubleClickReturnValue(true, spec.defaultVal);
        setColour(juce::Slider::rotarySliderFillColourId, accent);
        setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xFFE6E0D2));
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);

        if (spec.unit && spec.unit[0] != '\0') {
            setTextValueSuffix(juce::String(" ") + spec.unit);
        }
        textFromValueFunction = [this](double v) {
            return formatParamReadout(spec_, static_cast<float>(v));
        };
        valueFromTextFunction = [this](const juce::String& s) {
            return parseSmartParamText(s, spec_);
        };

        getProperties().set("knobStyle", knobStyle);
        getProperties().set("bipolar", isBipolarSpec(spec));
        if (capColourHex != 0u) {
            getProperties().set("knobCapColour", static_cast<juce::int64>(0xFF000000u | capColourHex));
        }
        if (std::strcmp(spec.id, "drive") == 0 || std::strcmp(spec.id, "crush") == 0 ||
            std::strcmp(spec.id, "heat") == 0 || std::strcmp(spec.id, "recycle") == 0) {
            getProperties().set("warnHigh", true);
        }

        const juce::String tip = juce::String(spec.name) + " (Shift+drag: fine | Dbl-click/Alt+click: reset)";
        setTooltip(tip);
        setTitle(spec.name);
        setDescription(tip);
        setAccessible(true);
    }

    std::function<void(const juce::String&)> onHoverHint;

    void setModDelta(float delta) noexcept {
        const float prev = getProperties().contains("modDelta") ? static_cast<float>(getProperties()["modDelta"]) : 0.0f;
        if (std::fabs(prev - delta) > 0.008f) {
            getProperties().set("modDelta", delta);
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isAltDown()) {
            setValue(spec_.defaultVal, juce::sendNotificationSync);
            return;
        }
        juce::Slider::mouseDown(e);
    }

    void mouseEnter(const juce::MouseEvent& e) override {
        emitHint();
        juce::Slider::mouseEnter(e);
    }

    void mouseExit(const juce::MouseEvent& e) override {
        if (onHoverHint) onHoverHint({});
        juce::Slider::mouseExit(e);
    }

    void valueChanged() override {
        juce::Slider::valueChanged();
        if (isMouseOverOrDragging() || hasKeyboardFocus(true)) emitHint();
    }

private:
    void emitHint() const {
        if (onHoverHint) {
            onHoverHint(juce::String(spec_.name).toUpperCase() + "  ·  " +
                        formatParamReadout(spec_, static_cast<float>(getValue())) +
                        "   —   Shift=5× fine · Dbl-click/Alt=reset · Default " +
                        formatParamReadout(spec_, spec_.defaultVal));
        }
    }

    ParamSpec spec_;
    const ParamSpec* specPtr_ = nullptr;
};

// =============================================================================
// InteractiveVizComponent — direct-manipulation CRT scopes for all 22 + Rack
// =============================================================================
class InteractiveVizComponent final : public juce::Component {
public:
    explicit InteractiveVizComponent(ToyId id, juce::Colour accent = juce::Colour(0xFFD95D39))
        : toyId_(id), meta_(getToyMetadata(id)), accent_(accent) {
        setOpaque(false);
        setMouseCursor(juce::MouseCursor::CrosshairCursor);
        setAccessible(true);
        setTitle(juce::String(meta_.name) + " Interactive Display");
    }

    void setToy(ToyId id, juce::Colour accent) {
        toyId_ = id;
        accent_ = accent;
        repaint();
    }

    void setMeters(const MeterSnapshot& m) noexcept {
        meters_ = m;
        repaint();
    }

    void setSlotLevels(const std::array<float, kMaxRackSlots>& lv) noexcept {
        slotLevels_ = lv;
    }

    void setCompact(bool c) noexcept { compact_ = c; }

    // Wiring callbacks (APVTS or ToyBoxRackProcessor slot API)
    std::function<float(int paramIdx)> getParam;
    std::function<void(int paramIdx, float rawVal)> setParam;
    std::function<void(int paramIdx)> beginGesture;
    std::function<void(int paramIdx)> endGesture;
    std::function<void(int slotIdx)> onSelectSlot;
    std::function<void(const juce::String&)> onHoverHint;

    void mouseDown(const juce::MouseEvent& e) override {
        const auto pos = e.position;
        if (toyId_ == ToyId::ToyBoxRack && !slotStripArea().isEmpty() && slotStripArea().contains(pos)) {
            const auto sa = slotStripArea();
            const int sIdx = juce::jlimit(0, kMaxRackSlots - 1,
                                          static_cast<int>((pos.x - sa.getX()) / (sa.getWidth() / kMaxRackSlots)));
            if (onSelectSlot) onSelectSlot(sIdx);
            return;
        }
        activeHandle_ = pickHandle(pos);
        lastDragPos_ = pos;
        if (activeHandle_ >= 0) {
            beginHandleGestures(activeHandle_);
            applyDrag(pos, e.mods.isShiftDown(), true);
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (activeHandle_ >= 0) {
            applyDrag(e.position, e.mods.isShiftDown(), false);
            lastDragPos_ = e.position;
        }
    }

    void mouseUp(const juce::MouseEvent&) override {
        if (activeHandle_ >= 0) {
            endHandleGestures(activeHandle_);
            activeHandle_ = -1;
            repaint();
        }
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        const int h = pickHandle(e.position);
        if (h < 0) return;
        resetHandle(h);
        repaint();
    }

    void mouseMove(const juce::MouseEvent& e) override {
        const int h = pickHandle(e.position);
        if (h != hoverHandle_) {
            hoverHandle_ = h;
            repaint();
        }
        emitHoverHint();
    }

    void mouseExit(const juce::MouseEvent&) override {
        hoverHandle_ = -1;
        if (onHoverHint) onHoverHint({});
        repaint();
    }

    void paint(juce::Graphics& g) override {
        const auto sr = getLocalBounds().toFloat().reduced(0.5f);
        if (sr.getWidth() < 40.0f || sr.getHeight() < 36.0f) return;

        // Recessed phosphor CRT glass enclosure
        const juce::Colour bg = (toyId_ == ToyId::NebulaBlender) ? juce::Colour(0xFF0C1516)
                                : (toyId_ == ToyId::EchoKid || toyId_ == ToyId::EchoKidJr) ? juce::Colour(0xFF101511)
                                : (toyId_ == ToyId::KlangQ) ? juce::Colour(0xFF14181C)
                                : juce::Colour(0xFF0D0E10);
        g.setColour(bg);
        g.fillRoundedRectangle(sr, 6.0f);

        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(sr.reduced(1.5f), 5.0f);
            g.reduceClipRegion(clip);

            switch (toyId_) {
                case ToyId::KlangQ:           paintKlangQ(g, plotArea()); break;
                case ToyId::NebulaBlender:    paintNebula(g, plotArea()); break;
                case ToyId::Guillotine:
                case ToyId::GlowTube:
                case ToyId::PocketGlow:
                case ToyId::GremlinDeluxe:
                case ToyId::Gremlin:          paintSaturation(g, plotArea()); break;
                case ToyId::EchoKid:
                case ToyId::EchoKidJr:
                case ToyId::TimeWarp93:
                case ToyId::PocketTap:        paintEchoTimeline(g, plotArea()); break;
                case ToyId::PrismGrain:       paintPrismGrain(g, plotArea()); break;
                case ToyId::AlterKid:         paintAlterKid(g, plotArea()); break;
                case ToyId::WideShift:
                case ToyId::PocketShift:      paintStereoWidth(g, plotArea()); break;
                case ToyId::UltraPlate:
                case ToyId::PocketPlate:      paintPlateDecay(g, plotArea()); break;
                case ToyId::ToyBoxRack:       paintRackXY(g, plotArea(), slotStripArea()); break;
                default:                      paintFilterMod(g, plotArea()); break;
            }

            // Inner top shadow for recessed screen glass depth
            juce::ColourGradient sh(juce::Colours::black.withAlpha(0.45f), sr.getX(), sr.getY(),
                                    juce::Colours::transparentBlack, sr.getX(), sr.getY() + 12.0f, false);
            g.setGradientFill(sh);
            g.fillRect(sr.getX(), sr.getY(), sr.getWidth(), 12.0f);
        }

        // Outer screen bezel
        g.setColour(juce::Colours::black.withAlpha(0.85f));
        g.drawRoundedRectangle(sr, 6.0f, 1.3f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.10f));
        g.drawRoundedRectangle(sr.reduced(1.0f), 5.0f, 0.8f);
    }

private:
    float readP(int idx, float fallback = 0.0f) const noexcept {
        if (getParam && idx >= 0 && idx < static_cast<int>(meta_.params.size())) {
            return getParam(idx);
        }
        if (idx >= 0 && idx < static_cast<int>(meta_.params.size())) {
            return meta_.params[static_cast<size_t>(idx)].defaultVal;
        }
        return fallback;
    }

    void writeP(int idx, float rawVal) const {
        if (setParam && idx >= 0 && idx < static_cast<int>(meta_.params.size())) {
            const auto& ps = meta_.params[static_cast<size_t>(idx)];
            float v = juce::jlimit(ps.minVal, ps.maxVal, rawVal);
            if (ps.step > 0.0f) v = ps.minVal + std::round((v - ps.minVal) / ps.step) * ps.step;
            setParam(idx, juce::jlimit(ps.minVal, ps.maxVal, v));
        }
    }

    void callBegin(int idx) const { if (beginGesture && idx >= 0) beginGesture(idx); }
    void callEnd(int idx) const { if (endGesture && idx >= 0) endGesture(idx); }

    juce::Rectangle<float> plotArea() const noexcept {
        auto r = getLocalBounds().toFloat().reduced(compact_ ? 8.0f : 12.0f, compact_ ? 6.0f : 10.0f);
        if (toyId_ == ToyId::ToyBoxRack) {
            r.removeFromBottom(compact_ ? 14.0f : 20.0f);
        }
        return r;
    }

    juce::Rectangle<float> slotStripArea() const noexcept {
        if (toyId_ != ToyId::ToyBoxRack) return {};
        auto r = getLocalBounds().toFloat().reduced(8.0f, 5.0f);
        return r.removeFromBottom(compact_ ? 12.0f : 16.0f);
    }

    static void drawHandle(juce::Graphics& g, juce::Point<float> pt, juce::Colour col, bool active,
                           const juce::String& tag = "") {
        const float r = active ? 7.0f : 5.5f;
        g.setColour(col.withAlpha(active ? 0.30f : 0.16f));
        g.fillEllipse(pt.x - r * 1.8f, pt.y - r * 1.8f, r * 3.6f, r * 3.6f);
        g.setColour(juce::Colour(0xFF101214));
        g.fillEllipse(pt.x - r, pt.y - r, r * 2.0f, r * 2.0f);
        g.setColour(active ? juce::Colour(0xFFFFF2CF) : col);
        g.drawEllipse(pt.x - r, pt.y - r, r * 2.0f, r * 2.0f, active ? 2.2f : 1.7f);
        if (tag.isNotEmpty()) {
            g.setColour(juce::Colour(0xFFECE6D8).withAlpha(active ? 0.96f : 0.72f));
            g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
            g.drawText(tag, static_cast<int>(pt.x - 36.0f), static_cast<int>(pt.y - r - 14.0f),
                       72, 12, juce::Justification::centred);
        }
    }

    static float freqToX(float f, juce::Rectangle<float> pa) noexcept {
        return pa.getX() + (std::log10(juce::jlimit(20.0f, 20000.0f, f) / 20.0f) / 3.0f) * pa.getWidth();
    }

    static float xToFreq(float x, juce::Rectangle<float> pa) noexcept {
        const float t = juce::jlimit(0.0f, 1.0f, (x - pa.getX()) / juce::jmax(1.0f, pa.getWidth()));
        return 20.0f * std::pow(1000.0f, t);
    }

    int pickHandle(juce::Point<float> p) const noexcept {
        const auto pa = plotArea();
        if (toyId_ == ToyId::KlangQ) {
            static constexpr float kMidHz[6] = {700, 1000, 1500, 2300, 3500, 5600};
            const float lowY = pa.getCentreY() - (readP(0) / 16.0f) * (pa.getHeight() * 0.45f);
            const int mi = juce::jlimit(0, 5, static_cast<int>(std::round(readP(2))));
            const float midX = freqToX(kMidHz[mi], pa);
            const float midY = pa.getCentreY() - (readP(1) / 16.0f) * (pa.getHeight() * 0.45f);
            const float hiY = pa.getCentreY() - (readP(3) / 16.0f) * (pa.getHeight() * 0.45f);
            const juce::Point<float> pts[3] = {{freqToX(60.0f, pa), lowY}, {midX, midY}, {freqToX(12000.0f, pa), hiY}};
            float best = 24.0f;
            int idx = -1;
            for (int i = 0; i < 3; ++i) {
                const float d = p.getDistanceFrom(pts[i]);
                if (d < best) { best = d; idx = i; }
            }
            return idx;
        }
        return pa.contains(p) ? 0 : -1;
    }

    void beginHandleGestures(int h) const {
        if (toyId_ == ToyId::KlangQ) {
            if (h == 0) callBegin(0);
            else if (h == 1) { callBegin(1); callBegin(2); }
            else if (h == 2) callBegin(3);
        } else if (toyId_ == ToyId::NebulaBlender) { callBegin(0); callBegin(1); }
        else if (toyId_ == ToyId::ToyBoxRack) { callBegin(9); callBegin(5); }
        else if (toyId_ == ToyId::AlterKid) { callBegin(0); callBegin(1); }
        else if (toyId_ == ToyId::PrismGrain) { callBegin(0); callBegin(2); }
        else { callBegin(0); callBegin(1); }
    }

    void endHandleGestures(int h) const {
        if (toyId_ == ToyId::KlangQ) {
            if (h == 0) callEnd(0);
            else if (h == 1) { callEnd(1); callEnd(2); }
            else if (h == 2) callEnd(3);
        } else if (toyId_ == ToyId::NebulaBlender) { callEnd(0); callEnd(1); }
        else if (toyId_ == ToyId::ToyBoxRack) { callEnd(9); callEnd(5); }
        else if (toyId_ == ToyId::AlterKid) { callEnd(0); callEnd(1); }
        else if (toyId_ == ToyId::PrismGrain) { callEnd(0); callEnd(2); }
        else { callEnd(0); callEnd(1); }
    }

    void resetHandle(int h) const {
        auto rst = [this](int idx) {
            if (idx >= 0 && idx < static_cast<int>(meta_.params.size()))
                writeP(idx, meta_.params[static_cast<size_t>(idx)].defaultVal);
        };
        if (toyId_ == ToyId::KlangQ) {
            if (h == 0) rst(0);
            else if (h == 1) { rst(1); rst(2); }
            else if (h == 2) rst(3);
        } else if (toyId_ == ToyId::NebulaBlender) { rst(0); rst(1); }
        else if (toyId_ == ToyId::ToyBoxRack) { rst(9); writeP(5, 0.0f); }
        else if (toyId_ == ToyId::AlterKid) { rst(0); rst(1); }
        else if (toyId_ == ToyId::PrismGrain) { rst(0); rst(2); }
        else if (toyId_ == ToyId::Guillotine) { rst(1); rst(11); }
        else if (toyId_ == ToyId::GlowTube) { rst(0); rst(8); }
        else if (toyId_ == ToyId::EchoKid || toyId_ == ToyId::EchoKidJr) { rst(1); rst(4); }
        else if (toyId_ == ToyId::TimeWarp93) { rst(0); rst(4); }
        else if (toyId_ == ToyId::UltraPlate) { rst(2); rst(3); }
        else if (toyId_ == ToyId::PocketPlate) { rst(0); rst(5); }
        else if (toyId_ == ToyId::FreakFilter1) { rst(2); rst(3); }
        else if (toyId_ == ToyId::FreakFilter2) { rst(0); rst(1); }
        else if (toyId_ == ToyId::PhaseQueen) { rst(1); rst(2); }
        else if (toyId_ == ToyId::PanBox) { rst(0); rst(1); }
        else if (toyId_ == ToyId::TremoloBox) { rst(1); rst(0); }
        else if (toyId_ == ToyId::WideShift) { rst(2); rst(1); }
        else if (toyId_ == ToyId::PocketShift) { rst(2); rst(1); }
    }

    void dragPair(int xIdx, int yIdx, juce::Point<float> p, bool fine, bool absolute) {
        const auto pa = plotArea();
        const float w = juce::jmax(1.0f, pa.getWidth());
        const float h = juce::jmax(1.0f, pa.getHeight());
        if (xIdx >= 0 && xIdx < static_cast<int>(meta_.params.size())) {
            const auto& px = meta_.params[static_cast<size_t>(xIdx)];
            float nx = paramToNorm(readP(xIdx), px);
            if (fine && !absolute) nx += ((p.x - lastDragPos_.x) / w) * 0.2f;
            else nx = (p.x - pa.getX()) / w;
            writeP(xIdx, normToParam(nx, px));
        }
        if (yIdx >= 0 && yIdx < static_cast<int>(meta_.params.size())) {
            const auto& py = meta_.params[static_cast<size_t>(yIdx)];
            float ny = paramToNorm(readP(yIdx), py);
            if (fine && !absolute) ny += ((lastDragPos_.y - p.y) / h) * 0.2f;
            else ny = (pa.getBottom() - p.y) / h;
            writeP(yIdx, normToParam(ny, py));
        }
    }

    void applyDrag(juce::Point<float> p, bool fine, bool absolute) {
        const auto pa = plotArea();
        switch (toyId_) {
            case ToyId::KlangQ: {
                if (activeHandle_ == 0) {
                    const float db = juce::jlimit(-15.0f, 15.0f, ((pa.getCentreY() - p.y) / (pa.getHeight() * 0.45f)) * 16.0f);
                    writeP(0, fine && !absolute ? readP(0) + (lastDragPos_.y - p.y) * 0.04f : db);
                } else if (activeHandle_ == 1) {
                    const float db = juce::jlimit(-12.0f, 12.0f, ((pa.getCentreY() - p.y) / (pa.getHeight() * 0.45f)) * 16.0f);
                    writeP(1, fine && !absolute ? readP(1) + (lastDragPos_.y - p.y) * 0.04f : db);
                    static constexpr float kMidHz[6] = {700, 1000, 1500, 2300, 3500, 5600};
                    const float fx = xToFreq(p.x, pa);
                    int best = 0; float bd = 1e9f;
                    for (int i = 0; i < 6; ++i) {
                        const float d = std::fabs(std::log2(fx / kMidHz[i]));
                        if (d < bd) { bd = d; best = i; }
                    }
                    writeP(2, static_cast<float>(best));
                } else if (activeHandle_ == 2) {
                    const float db = juce::jlimit(-15.0f, 15.0f, ((pa.getCentreY() - p.y) / (pa.getHeight() * 0.45f)) * 16.0f);
                    writeP(3, fine && !absolute ? readP(3) + (lastDragPos_.y - p.y) * 0.04f : db);
                }
                break;
            }
            case ToyId::NebulaBlender: dragPair(0, 1, p, fine, absolute); break;
            case ToyId::Guillotine:    dragPair(11, 1, p, fine, absolute); break;
            case ToyId::GlowTube:      dragPair(8, 0, p, fine, absolute); break;
            case ToyId::PocketGlow:    dragPair(4, 0, p, fine, absolute); break;
            case ToyId::GremlinDeluxe:
            case ToyId::Gremlin:       dragPair(1, 0, p, fine, absolute); break;
            case ToyId::EchoKid:
            case ToyId::EchoKidJr:     dragPair(1, 4, p, fine, absolute); break;
            case ToyId::TimeWarp93:    dragPair(0, 4, p, fine, absolute); break;
            case ToyId::PocketTap:     dragPair(0, 1, p, fine, absolute); break;
            case ToyId::PrismGrain:    dragPair(2, 0, p, fine, absolute); break;
            case ToyId::AlterKid:      dragPair(1, 0, p, fine, absolute); break;
            case ToyId::WideShift:
            case ToyId::PocketShift:   dragPair(2, 1, p, fine, absolute); break;
            case ToyId::UltraPlate:    dragPair(3, 2, p, fine, absolute); break;
            case ToyId::PocketPlate:   dragPair(5, 0, p, fine, absolute); break;
            case ToyId::FreakFilter1:  dragPair(2, 3, p, fine, absolute); break;
            case ToyId::FreakFilter2:  dragPair(0, 1, p, fine, absolute); break;
            case ToyId::PhaseQueen:    dragPair(1, 2, p, fine, absolute); break;
            case ToyId::PanBox:        dragPair(0, 1, p, fine, absolute); break;
            case ToyId::TremoloBox:    dragPair(1, 0, p, fine, absolute); break;
            case ToyId::ToyBoxRack: {
                dragPair(9, 5, p, fine, absolute);
                if (!fine) {
                    if (std::fabs(readP(9) - 0.5f) < 0.03f) writeP(9, 0.5f);
                    if (readP(5) < 0.03f) writeP(5, 0.0f);
                }
                break;
            }
            default: break;
        }
        emitHoverHint();
        repaint();
    }

    void emitHoverHint() const {
        if (!onHoverHint) return;
        juce::String msg;
        switch (toyId_) {
            case ToyId::KlangQ:        msg = "INTERACTIVE EQ  ·  Drag Low/Mid/High nodes (Mid X snaps W295b frequencies) · Dbl-click resets"; break;
            case ToyId::NebulaBlender: msg = "ENVELOPE MORPH PAD  ·  Drag X: Shape (Gate→Rev→Decay→Bloom) · Y: Time · Dbl-click resets"; break;
            case ToyId::Guillotine:    msg = "TRANSFER CURVE  ·  Drag Y: Drive · X: Model Morph · Shift=fine · Dbl-click resets"; break;
            case ToyId::ToyBoxRack:    msg = "DUB MATRIX XY PAD  ·  X: Macro Morph · Y: Recycle Loop · Click bottom strip to focus slot"; break;
            case ToyId::AlterKid:      msg = "PITCH × FORMANT HUD  ·  Drag X: Formant · Y: Pitch · Live detected note from audio input"; break;
            case ToyId::PrismGrain:    msg = "STEREO GRAIN CLOUD  ·  Drag X: Delay · Y: Pitch · Live dual-voice Hann particles"; break;
            default:                   msg = juce::String(meta_.name).toUpperCase() + " DISPLAY  ·  Drag to shape primary X/Y params · Shift=fine · Dbl-click resets"; break;
        }
        onHoverHint(msg);
    }

    // -------------------------------------------------------------------------
    // Per-Category Direct-Manipulation Painters
    // -------------------------------------------------------------------------
    void paintKlangQ(juce::Graphics& g, juce::Rectangle<float> pa) const {
        static constexpr float kFreqs[] = {50, 100, 200, 500, 1000, 2000, 5000, 10000};
        g.setFont(juce::FontOptions(8.5f));
        for (float f : kFreqs) {
            const float x = freqToX(f, pa);
            g.setColour(juce::Colours::white.withAlpha(0.06f));
            g.drawVerticalLine(static_cast<int>(x), pa.getY(), pa.getBottom());
            if (!compact_) {
                g.setColour(juce::Colour(0xFF918C84));
                g.drawText(f >= 1000.0f ? (juce::String(static_cast<int>(f / 1000)) + "k") : juce::String(static_cast<int>(f)),
                           static_cast<int>(x - 14), static_cast<int>(pa.getBottom() - 12), 28, 11, juce::Justification::centred);
            }
        }
        for (int db = -12; db <= 12; db += 6) {
            const float y = pa.getCentreY() - (static_cast<float>(db) / 16.0f) * (pa.getHeight() * 0.45f);
            g.setColour(juce::Colours::white.withAlpha(db == 0 ? 0.16f : 0.05f));
            g.drawHorizontalLine(static_cast<int>(y), pa.getX(), pa.getRight());
        }

        const float lowDb = readP(0);
        const float midDb = readP(1);
        static constexpr float kMidHz[6] = {700, 1000, 1500, 2300, 3500, 5600};
        const int midIdx = juce::jlimit(0, 5, static_cast<int>(std::round(readP(2))));
        const float midHz = kMidHz[midIdx];
        const float highDb = readP(3);
        const float drive = readP(4);
        const int chMode = static_cast<int>(std::round(readP(6)));
        const float midQ = 0.75f + (1.9f - 0.75f) * (std::fabs(midDb) / 12.0f);

        juce::Path curve, ghost;
        constexpr int N = 96;
        for (int i = 0; i < N; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(N - 1);
            const float f = 20.0f * std::pow(1000.0f, t);
            const float lW = 1.0f / (1.0f + std::pow(f / 110.0f, 2.0f));
            const float hW = 1.0f / (1.0f + std::pow(9500.0f / f, 1.8f));
            const float mDist = std::log2(f / midHz);
            const float mW = std::exp(-mDist * mDist * midQ * 1.4f);
            const float db = lowDb * lW + midDb * mW + highDb * hW;
            const float x = pa.getX() + t * pa.getWidth();
            const float y = pa.getCentreY() - (db / 16.0f) * (pa.getHeight() * 0.45f);
            if (i == 0) curve.startNewSubPath(x, y); else curve.lineTo(x, y);

            if (chMode == 3) {
                const float y2 = pa.getCentreY() - ((db + 3.0f * hW) / 16.0f) * (pa.getHeight() * 0.45f);
                if (i == 0) ghost.startNewSubPath(x, y2); else ghost.lineTo(x, y2);
            }
        }

        // Dynamic Silk amber attenuation ribbon (4k-9k)
        if (meters_.gainReductionDb > 0.1f) {
            const float x0 = freqToX(4000.0f, pa);
            const float x1 = freqToX(9000.0f, pa);
            const float grH = juce::jlimit(0.0f, 1.0f, meters_.gainReductionDb / 8.0f) * pa.getHeight() * 0.35f;
            g.setColour(juce::Colour(0xFFE5A93B).withAlpha(0.28f));
            g.fillRect(x0, pa.getY(), x1 - x0, grH);
        }

        if (chMode == 3) {
            g.setColour(juce::Colour(0xFFD4A85C).withAlpha(0.55f));
            g.strokePath(ghost, juce::PathStrokeType(1.3f));
        }

        const auto strokeCol = accent_.interpolatedWith(juce::Colour(0xFFC69D5E), juce::jlimit(0.0f, 1.0f, drive / 10.0f) * 0.65f);
        juce::Path fill(curve);
        fill.lineTo(pa.getRight(), pa.getCentreY());
        fill.lineTo(pa.getX(), pa.getCentreY());
        fill.closeSubPath();
        g.setColour(strokeCol.withAlpha(0.18f));
        g.fillPath(fill);
        g.setColour(strokeCol);
        g.strokePath(curve, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        drawHandle(g, {freqToX(60.0f, pa), pa.getCentreY() - (lowDb / 16.0f) * (pa.getHeight() * 0.45f)},
                   juce::Colour(0xFFB5BAC0), hoverHandle_ == 0 || activeHandle_ == 0,
                   compact_ ? "" : ("LOW " + juce::String(lowDb, 1)));
        drawHandle(g, {freqToX(midHz, pa), pa.getCentreY() - (midDb / 16.0f) * (pa.getHeight() * 0.45f)},
                   juce::Colour(0xFF9EB1BE), hoverHandle_ == 1 || activeHandle_ == 1,
                   compact_ ? "" : ("MID " + juce::String(midDb, 1)));
        drawHandle(g, {freqToX(12000.0f, pa), pa.getCentreY() - (highDb / 16.0f) * (pa.getHeight() * 0.45f)},
                   juce::Colour(0xFFD16658), hoverHandle_ == 2 || activeHandle_ == 2,
                   compact_ ? "" : ("AIR " + juce::String(highDb, 1)));
    }

    static float evalNebulaEnv(float t, float shapeMorph) noexcept {
        t = juce::jlimit(0.0f, 1.0f, t);
        const float gate = t < 0.72f ? 1.0f : juce::jmax(0.0f, 1.0f - (t - 0.72f) / 0.28f);
        const float rev = std::pow(t, 2.4f) * (t < 0.92f ? 1.0f : (1.0f - t) / 0.08f);
        const float dec = std::exp(-t * 3.4f);
        const float bloom = std::sin(juce::MathConstants<float>::pi * std::pow(t, 0.78f));
        const float m = juce::jlimit(0.0f, 1.0f, shapeMorph) * 3.0f;
        if (m <= 1.0f) return gate + (rev - gate) * m;
        if (m <= 2.0f) return rev + (dec - rev) * (m - 1.0f);
        return dec + (bloom - dec) * (m - 2.0f);
    }

    void paintNebula(juce::Graphics& g, juce::Rectangle<float> pa) const {
        const float shape = readP(0, 0.33f);
        const float timeSec = readP(1, 2.2f);
        const float texture = readP(2, 0.25f);
        const bool freeze = readP(5) >= 0.5f;
        const auto teal = juce::Colour(0xFF5CC2B3);
        const auto amber = juce::Colour(0xFFE8A348);

        // Landmarks
        static constexpr const char* kMarks[4] = {"GATE", "REV", "DECAY", "BLOOM"};
        g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
        for (int i = 0; i < 4; ++i) {
            const float mx = pa.getX() + (static_cast<float>(i) / 3.0f) * pa.getWidth();
            g.setColour(teal.withAlpha(0.14f));
            g.drawVerticalLine(static_cast<int>(mx), pa.getY(), pa.getBottom());
            if (!compact_) {
                g.setColour(teal.withAlpha(0.68f));
                g.drawText(kMarks[i], static_cast<int>(mx - 22), static_cast<int>(pa.getY()), 44, 12, juce::Justification::centred);
            }
        }

        // Adjacent ghost shapes + main envelope
        juce::Path env;
        const float baseY = pa.getBottom() - 8.0f;
        const float envH = pa.getHeight() - 24.0f;
        constexpr int N = 72;
        for (int i = 0; i < N; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(N - 1);
            const float e = freeze ? 0.85f : evalNebulaEnv(t, shape);
            const float ripple = texture * 0.08f * std::sin(t * 28.0f + meters_.modValue * 6.28318f);
            const float x = pa.getX() + t * pa.getWidth();
            const float y = baseY - juce::jlimit(0.0f, 1.0f, e + ripple) * envH;
            if (i == 0) env.startNewSubPath(x, y); else env.lineTo(x, y);
        }
        juce::Path fill(env);
        fill.lineTo(pa.getRight(), baseY);
        fill.lineTo(pa.getX(), baseY);
        fill.closeSubPath();
        juce::ColourGradient fg(teal.withAlpha(0.32f), pa.getX(), pa.getY(),
                                teal.withAlpha(0.04f), pa.getX(), baseY, false);
        g.setGradientFill(fg);
        g.fillPath(fill);
        g.setColour(freeze ? amber : teal);
        g.strokePath(env, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Binaural orbit dot in corner
        if (!compact_) {
            const float ox = pa.getRight() - 26.0f, oy = pa.getBottom() - 26.0f, orad = 14.0f;
            g.setColour(teal.withAlpha(0.24f));
            g.drawEllipse(ox - orad, oy - orad, orad * 2.0f, orad * 2.0f, 1.0f);
            const float oa = meters_.modValue * juce::MathConstants<float>::twoPi;
            g.setColour(amber);
            g.fillEllipse(ox + std::cos(oa) * (orad - 3.0f) - 3.0f, oy + std::sin(oa) * (orad - 3.0f) - 3.0f, 6.0f, 6.0f);
        }

        const float px = pa.getX() + shape * pa.getWidth();
        const float py = pa.getBottom() - paramToNorm(timeSec, meta_.params[1]) * pa.getHeight();
        drawHandle(g, {px, py}, freeze ? amber : teal, activeHandle_ >= 0 || hoverHandle_ >= 0,
                   compact_ ? "" : (juce::String(timeSec, 1) + " s"));
    }

    static float evalSatCurve(float x, int model) noexcept {
        switch (model) {
            case 0: return std::tanh((x + 0.14f * x * x / (1.0f + std::fabs(x))) * 1.15f);
            case 1: { const float gx = x * 1.25f; return std::tanh(gx - 0.12f * gx * gx * std::copysign(1.0f, gx) / (1.0f + std::fabs(gx))); }
            case 2: { const float y = x * 1.1f; const float cy = juce::jlimit(-1.5f, 1.5f, y); return std::tanh((y - (cy * cy * cy) / 12.0f) * 1.2f) * 0.96f; }
            case 3: return std::tanh(((x >= 0.0f ? (1.0f - std::exp(-1.55f * x)) : -(1.0f - std::exp(0.95f * x)) * 1.12f)) * 1.05f);
            default: { const float s = juce::jlimit(-3.5f, 3.5f, x * 1.45f); return s / std::sqrt(1.0f + s * s * 0.9f); }
        }
    }

    void paintSaturation(juce::Graphics& g, juce::Rectangle<float> pa) const {
        const float sqW = juce::jmin(pa.getWidth() * 0.68f, pa.getHeight() * 1.65f);
        const auto graph = pa.withWidth(compact_ ? pa.getWidth() : sqW);

        // Unity 1:1 diagonal ref
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.drawLine(graph.getX(), graph.getBottom(), graph.getRight(), graph.getY(), 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        g.drawHorizontalLine(static_cast<int>(graph.getCentreY()), graph.getX(), graph.getRight());
        g.drawVerticalLine(static_cast<int>(graph.getCentreX()), graph.getY(), graph.getBottom());

        const bool isGuill = (toyId_ == ToyId::Guillotine);
        const float drive = readP(isGuill ? 1 : 0, 3.5f);
        const bool punish = isGuill && readP(2) >= 0.5f;
        const float gain = std::pow(10.0f, (drive * 1.6f + (punish ? 18.0f : 0.0f)) / 20.0f) * 0.45f;
        const float modelPos = isGuill ? juce::jlimit(0.0f, 4.0f, readP(0) + readP(11)) : 0.0f;

        if (punish) {
            g.setColour(juce::Colour(0xFFE84A2A).withAlpha(0.12f));
            g.fillRect(graph);
            g.setColour(juce::Colour(0xFFFFD8B0));
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawText("PUNISH +18 dB", graph.reduced(6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft);
        }

        juce::Path curve;
        constexpr int N = 64;
        for (int i = 0; i < N; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(N - 1);
            const float xIn = t * 2.0f - 1.0f;
            float yOut = 0.0f;
            if (isGuill) {
                const int i0 = juce::jlimit(0, 4, static_cast<int>(std::floor(modelPos)));
                const int i1 = juce::jlimit(0, 4, i0 + 1);
                const float frac = modelPos - static_cast<float>(i0);
                yOut = evalSatCurve(xIn * gain, i0) * (1.0f - frac) + evalSatCurve(xIn * gain, i1) * frac;
            } else {
                const float bias = (toyId_ == ToyId::GlowTube) ? (readP(8) - 0.5f) * 0.35f : 0.0f;
                yOut = std::tanh((xIn + bias) * gain * 1.2f);
            }
            const float px = graph.getX() + t * graph.getWidth();
            const float py = graph.getCentreY() - juce::jlimit(-1.0f, 1.0f, yOut) * (graph.getHeight() * 0.45f);
            if (i == 0) curve.startNewSubPath(px, py); else curve.lineTo(px, py);
        }

        const float glow = juce::jlimit(0.08f, 0.38f, meters_.gainReductionDb / 24.0f + 0.08f);
        g.setColour(accent_.withAlpha(glow));
        g.strokePath(curve, juce::PathStrokeType(6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(accent_.brighter(0.28f));
        g.strokePath(curve, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Live harmonic excursion dot
        const float ex = juce::jlimit(-1.0f, 1.0f, juce::jmax(meters_.inPeakL, meters_.inPeakR));
        const float ey = std::tanh(ex * gain);
        g.setColour(juce::Colour(0xFFFFE0A8));
        g.fillEllipse(graph.getCentreX() + ex * graph.getWidth() * 0.5f - 4.0f,
                      graph.getCentreY() - ey * graph.getHeight() * 0.45f - 4.0f, 8.0f, 8.0f);

        // Right panel: Harmonic / GR bar
        if (!compact_) {
            const auto side = pa.withLeft(graph.getRight() + 14.0f);
            if (side.getWidth() > 54.0f) {
                g.setColour(juce::Colour(0xFF9F998E));
                g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
                g.drawText("DRIVE / GR", static_cast<int>(side.getX()), static_cast<int>(side.getY()),
                           static_cast<int>(side.getWidth()), 14, juce::Justification::centredLeft);
                const float barW = side.getWidth() - 8.0f;
                const float grNorm = juce::jlimit(0.0f, 1.0f, meters_.gainReductionDb / 24.0f);
                g.setColour(juce::Colour(0xFF1A1C20));
                g.fillRoundedRectangle(side.getX(), side.getY() + 18.0f, barW, 12.0f, 2.5f);
                g.setColour(accent_);
                g.fillRoundedRectangle(side.getX(), side.getY() + 18.0f, barW * grNorm, 12.0f, 2.5f);
                g.setColour(juce::Colour(0xFFECE6D8));
                g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
                g.drawText(juce::String(meters_.gainReductionDb, 1) + " dB",
                           static_cast<int>(side.getX()), static_cast<int>(side.getY() + 34.0f),
                           static_cast<int>(barW), 16, juce::Justification::centredLeft);
            }
        }

        const float hx = graph.getX() + (isGuill ? paramToNorm(readP(11), meta_.params[11]) : 0.5f) * graph.getWidth();
        const float hy = graph.getBottom() - juce::jlimit(0.0f, 1.0f, drive / 10.0f) * graph.getHeight();
        drawHandle(g, {hx, hy}, accent_, activeHandle_ >= 0 || hoverHandle_ >= 0,
                   compact_ ? "" : ("DRV " + juce::String(drive, 1)));
    }

    void paintEchoTimeline(juce::Graphics& g, juce::Rectangle<float> pa) const {
        const float cy = pa.getCentreY();
        g.setColour(accent_.withAlpha(0.22f));
        g.drawHorizontalLine(static_cast<int>(cy), pa.getX(), pa.getRight());

        const bool isTW = (toyId_ == ToyId::TimeWarp93 || toyId_ == ToyId::PocketTap);
        const int timeIdx = (toyId_ == ToyId::EchoKid || toyId_ == ToyId::EchoKidJr) ? 1 : 0;
        const int fbIdx = isTW ? (toyId_ == ToyId::TimeWarp93 ? 4 : 1) : 4;
        const float timeMs = readP(timeIdx, 300.0f);
        const float fb = juce::jlimit(0.0f, 1.08f, readP(fbIdx, 0.5f));
        const bool freeze = (toyId_ == ToyId::TimeWarp93 && readP(9) >= 0.5f)
                         || (toyId_ == ToyId::PocketTap && readP(4) >= 0.5f);

        const float groove = (toyId_ == ToyId::EchoKid) ? readP(6) : 0.0f;
        const float tapStepX = juce::jmax(18.0f, pa.getWidth() * (0.10f + 0.08f * paramToNorm(timeMs, meta_.params[static_cast<size_t>(timeIdx)])));
        for (int i = 0; i < 6; ++i) {
            const float sw = (i % 2 == 1) ? groove * 12.0f : 0.0f;
            const float tx = pa.getX() + 24.0f + static_cast<float>(i) * tapStepX + sw;
            if (tx > pa.getRight() - 8.0f) break;
            const float amp = std::pow(juce::jlimit(0.0f, 0.99f, fb), static_cast<float>(i)) * (pa.getHeight() * 0.42f);
            const float dir = (i % 2 == 0) ? -1.0f : 1.0f;
            const auto tapCol = (fb > 0.95f || freeze) ? juce::Colour(0xFFE5A93B) : accent_;
            g.setColour(tapCol.withAlpha(juce::jmax(0.18f, 1.0f - static_cast<float>(i) * 0.14f)));
            g.fillRoundedRectangle(tx - 3.5f, dir < 0 ? (cy - amp) : cy, 7.0f, juce::jmax(4.0f, amp), 2.0f);
        }

        // Wobble/VCO playhead cursor
        const float modX = pa.getX() + meters_.modValue * pa.getWidth();
        g.setColour(juce::Colour(0xFFFFE4A8).withAlpha(0.35f));
        g.drawVerticalLine(static_cast<int>(modX), pa.getY(), pa.getBottom());

        if (freeze) {
            g.setColour(juce::Colour(0xFFE5A93B));
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawText("FREEZE HOLD", pa.reduced(4.0f, 2.0f).toNearestInt(), juce::Justification::topRight);
        }

        const float hx = pa.getX() + paramToNorm(timeMs, meta_.params[static_cast<size_t>(timeIdx)]) * pa.getWidth();
        const float hy = pa.getBottom() - juce::jlimit(0.0f, 1.0f, fb) * pa.getHeight();
        drawHandle(g, {hx, hy}, accent_, activeHandle_ >= 0 || hoverHandle_ >= 0,
                   compact_ ? "" : (juce::String(static_cast<int>(timeMs)) + " ms"));
    }

    void paintPrismGrain(juce::Graphics& g, juce::Rectangle<float> pa) const {
        const float pitch = readP(0, 1200.0f);
        const float delay = readP(2, 240.0f);
        const float scatter = readP(10, 0.5f);
        const bool rev = readP(4) >= 0.5f;

        g.setColour(accent_.withAlpha(0.14f));
        g.drawHorizontalLine(static_cast<int>(pa.getCentreY()), pa.getX(), pa.getRight());
        g.drawVerticalLine(static_cast<int>(pa.getCentreX()), pa.getY(), pa.getBottom());

        const float px = pa.getX() + paramToNorm(delay, meta_.params[2]) * pa.getWidth();
        const float py = pa.getBottom() - paramToNorm(pitch, meta_.params[0]) * pa.getHeight();

        // Fixed zero-alloc 24-particle pool visual cloud
        const float phase = meters_.modValue;
        for (int i = 0; i < 24; ++i) {
            const float seed = static_cast<float>(i) * 0.6180339f;
            const float frac = seed - std::floor(seed);
            const float drift = std::fmod(phase + frac, 1.0f);
            const float gx = px + (rev ? -1.0f : 1.0f) * (drift - 0.5f) * (40.0f + scatter * pa.getWidth() * 0.55f);
            const float gy = py + std::sin(seed * 25.13f + phase * 6.283f) * (10.0f + scatter * 28.0f);
            const float w = 10.0f + (1.0f - drift) * 18.0f;
            const float alpha = std::sin(drift * juce::MathConstants<float>::pi) * 0.55f;
            g.setColour((i % 3 == 0 ? juce::Colour(0xFFF2EEE6) : accent_).withAlpha(alpha));
            g.fillRoundedRectangle(gx - w * 0.5f, gy - 2.2f, w, 4.4f, 2.2f);
        }

        drawHandle(g, {px, py}, accent_, activeHandle_ >= 0 || hoverHandle_ >= 0,
                   compact_ ? "" : (juce::String(pitch / 100.0f, 1) + " st"));
    }

    void paintAlterKid(juce::Graphics& g, juce::Rectangle<float> pa) const {
        const float pitch = readP(0, 0.0f);
        const float formant = readP(1, 0.0f);
        const bool link = readP(2) >= 0.5f;

        g.setColour(juce::Colours::white.withAlpha(0.10f));
        g.drawHorizontalLine(static_cast<int>(pa.getCentreY()), pa.getX(), pa.getRight());
        g.drawVerticalLine(static_cast<int>(pa.getCentreX()), pa.getY(), pa.getBottom());
        if (link) {
            g.setColour(accent_.withAlpha(0.28f));
            g.drawLine(pa.getX(), pa.getBottom(), pa.getRight(), pa.getY(), 1.2f);
        }

        // Live detected pitch Hz readout from meters_.auxValue
        if (meters_.auxValue > 25.0f) {
            static constexpr const char* kNotes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            const float midi = 69.0f + 12.0f * std::log2(meters_.auxValue / 440.0f);
            const int mRound = static_cast<int>(std::round(midi));
            const int nIdx = ((mRound % 12) + 12) % 12;
            const int oct = (mRound / 12) - 1;
            const int ct = static_cast<int>(std::round((midi - static_cast<float>(mRound)) * 100.0f));
            g.setColour(juce::Colour(0xFFE6DEC8));
            g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
            g.drawText("IN: " + juce::String(kNotes[nIdx]) + juce::String(oct) + " " + (ct >= 0 ? "+" : "") + juce::String(ct) + " ct",
                       pa.reduced(4.0f, 2.0f).toNearestInt(), juce::Justification::topRight);
        }

        const float px = pa.getX() + paramToNorm(formant, meta_.params[1]) * pa.getWidth();
        const float py = pa.getBottom() - paramToNorm(pitch, meta_.params[0]) * pa.getHeight();
        drawHandle(g, {px, py}, accent_, activeHandle_ >= 0 || hoverHandle_ >= 0,
                   compact_ ? "" : ("P" + juce::String(pitch, 1) + " F" + juce::String(formant, 1)));
    }

    void paintStereoWidth(juce::Graphics& g, juce::Rectangle<float> pa) const {
        const float mix = readP(1, 0.5f);
        const float cx = pa.getCentreX(), cy = pa.getBottom() - 16.0f;
        const float r = juce::jmin(pa.getWidth() * 0.42f, pa.getHeight() * 0.78f);

        juce::Path arc;
        arc.addCentredArc(cx, cy, r, r, 0.0f, -1.25f, 1.25f, true);
        g.setColour(accent_.withAlpha(0.26f));
        g.strokePath(arc, juce::PathStrokeType(3.0f));

        // Stereo width lobe
        const float spread = mix * r * 0.85f;
        g.setColour(accent_.withAlpha(0.24f));
        g.fillEllipse(cx - spread, cy - r * 0.65f, spread * 2.0f, r * 0.65f);

        // Phase correlation needle (-1..+1)
        const float corr = juce::jlimit(-1.0f, 1.0f, meters_.correlation);
        const auto cCol = corr > 0.2f ? juce::Colour(0xFF68B25E) : (corr > -0.2f ? juce::Colour(0xFFE5A93B) : juce::Colour(0xFFD94236));
        const float na = -corr * 0.9f;
        g.setColour(cCol);
        g.drawLine(cx, cy, cx + std::sin(na) * r, cy - std::cos(na) * r, 2.0f);

        if (!compact_) {
            g.setColour(cCol);
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawText("CORR " + juce::String(corr, 2), pa.reduced(4.0f, 2.0f).toNearestInt(), juce::Justification::topRight);
        }
    }

    void paintPlateDecay(juce::Graphics& g, juce::Rectangle<float> pa) const {
        const bool isUltra = (toyId_ == ToyId::UltraPlate);
        const bool gold = (isUltra && static_cast<int>(std::round(readP(0))) == 1)
                       || (!isUltra && readP(4) >= 0.5f);
        const auto tint = gold ? juce::Colour(0xFFD1B36A) : accent_;

        juce::Path p;
        const float baseY = pa.getBottom() - 8.0f;
        const float h = pa.getHeight() - 18.0f;
        for (int i = 0; i < kVizCurveSize; ++i) {
            const float x = pa.getX() + (static_cast<float>(i) / static_cast<float>(kVizCurveSize - 1)) * pa.getWidth();
            const float y = baseY - juce::jlimit(0.0f, 1.0f, meters_.vizCurve[static_cast<size_t>(i)]) * h;
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        juce::Path f(p); f.lineTo(pa.getRight(), baseY); f.lineTo(pa.getX(), baseY); f.closeSubPath();
        g.setColour(tint.withAlpha(0.22f));
        g.fillPath(f);
        g.setColour(tint);
        g.strokePath(p, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const int decIdx = isUltra ? 2 : 0;
        const int pdIdx = isUltra ? 3 : 5;
        drawHandle(g, {pa.getX() + paramToNorm(readP(pdIdx), meta_.params[static_cast<size_t>(pdIdx)]) * pa.getWidth(),
                       pa.getBottom() - paramToNorm(readP(decIdx), meta_.params[static_cast<size_t>(decIdx)]) * pa.getHeight()},
                   tint, activeHandle_ >= 0 || hoverHandle_ >= 0,
                   compact_ ? "" : (juce::String(readP(decIdx), 1) + " s"));
    }

    void paintFilterMod(juce::Graphics& g, juce::Rectangle<float> pa) const {
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.drawHorizontalLine(static_cast<int>(pa.getCentreY()), pa.getX(), pa.getRight());
        juce::Path p;
        for (int i = 0; i < kVizCurveSize; ++i) {
            const float x = pa.getX() + (static_cast<float>(i) / static_cast<float>(kVizCurveSize - 1)) * pa.getWidth();
            const float y = pa.getBottom() - juce::jlimit(0.0f, 1.0f, meters_.vizCurve[static_cast<size_t>(i)]) * pa.getHeight();
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        juce::Path f(p); f.lineTo(pa.getRight(), pa.getBottom()); f.lineTo(pa.getX(), pa.getBottom()); f.closeSubPath();
        g.setColour(accent_.withAlpha(0.18f));
        g.fillPath(f);
        g.setColour(accent_);
        g.strokePath(p, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Live mod cursor
        const float mx = pa.getX() + juce::jlimit(0.0f, 1.0f, meters_.modValue) * pa.getWidth();
        g.setColour(juce::Colour(0xFFFFE4A8).withAlpha(0.45f));
        g.drawVerticalLine(static_cast<int>(mx), pa.getY(), pa.getBottom());
    }

    void paintRackXY(juce::Graphics& g, juce::Rectangle<float> pa, juce::Rectangle<float> strip) const {
        const float macro = juce::jlimit(0.0f, 1.0f, readP(9, 0.5f));
        const float recycle = juce::jlimit(0.0f, 0.96f, readP(5, 0.0f));
        const float gMix = juce::jlimit(0.0f, 1.0f, readP(2, 1.0f));
        const auto padCol = juce::Colour(0xFF7B7F85).interpolatedWith(accent_, 0.35f + 0.65f * gMix);

        // Reticle rings
        g.setColour(padCol.withAlpha(0.16f));
        g.drawHorizontalLine(static_cast<int>(pa.getCentreY()), pa.getX(), pa.getRight());
        g.drawVerticalLine(static_cast<int>(pa.getCentreX()), pa.getY(), pa.getBottom());
        if (recycle > 0.78f) {
            g.setColour(juce::Colour(0xFFD94236).withAlpha(0.16f));
            g.fillRect(pa.withHeight(pa.getHeight() * 0.22f));
        }

        const float px = pa.getX() + macro * pa.getWidth();
        const float py = pa.getBottom() - (recycle / 0.96f) * pa.getHeight();
        const float pulseR = 10.0f + (recycle + meters_.auxValue) * 16.0f;
        g.setColour(padCol.withAlpha(0.28f));
        g.drawEllipse(px - pulseR, py - pulseR, pulseR * 2.0f, pulseR * 2.0f, 1.1f);

        drawHandle(g, {px, py}, padCol, activeHandle_ >= 0 || hoverHandle_ >= 0,
                   compact_ ? "" : ("M" + juce::String(static_cast<int>(macro * 100)) + " R" + juce::String(static_cast<int>(recycle * 100))));

        // Axis micro-labels
        g.setColour(juce::Colour(0xFF9F998E));
        g.setFont(juce::FontOptions(7.5f, juce::Font::bold));
        g.drawText("MACRO × RECYCLE", pa.reduced(3.0f, 1.0f).toNearestInt(), juce::Justification::topLeft);

        // 8-slot activity strip
        const float cellW = strip.getWidth() / static_cast<float>(kMaxRackSlots);
        for (int s = 0; s < kMaxRackSlots; ++s) {
            const auto cell = juce::Rectangle<float>(strip.getX() + static_cast<float>(s) * cellW + 1.0f,
                                                     strip.getY(), cellW - 2.0f, strip.getHeight());
            g.setColour(juce::Colour(0xFF181A1E));
            g.fillRoundedRectangle(cell, 2.0f);
            const float lv = juce::jlimit(0.0f, 1.0f, slotLevels_[static_cast<size_t>(s)]);
            if (lv > 0.01f) {
                g.setColour(padCol.withAlpha(0.85f));
                g.fillRoundedRectangle(cell.withWidth(cell.getWidth() * lv), 2.0f);
            }
            g.setColour(juce::Colour(0xFFADA597));
            g.setFont(juce::FontOptions(7.5f, juce::Font::bold));
            g.drawText(juce::String(s + 1), cell.toNearestInt(), juce::Justification::centred);
        }
    }

    ToyId toyId_;
    const ToyMetadata& meta_;
    juce::Colour accent_;
    MeterSnapshot meters_{};
    std::array<float, kMaxRackSlots> slotLevels_{};
    bool compact_ = false;
    int activeHandle_ = -1;
    int hoverHandle_ = -1;
    juce::Point<float> lastDragPos_;
};

} // namespace toys::plugin
