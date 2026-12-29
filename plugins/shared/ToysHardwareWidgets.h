#pragma once

#include "ToysFaceplates.h"
#include "ToysLookAndFeel.h"
#include "toys/DspPrimitives.h"
#include "toys/ToyProcessor.h"
#include "toys/ToyTypes.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <optional>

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
// Shared parameter clipboard & async context menu (JUCE_MODAL_LOOPS_PERMITTED=0)
// =============================================================================
struct ParamClipboardCache {
    std::optional<float> value;
    juce::String formattedText;
};

inline ParamClipboardCache& getParamClipboard() noexcept {
    static ParamClipboardCache cache;
    return cache;
}

inline std::optional<float> resolvePasteValue(const ParamSpec& spec) {
    const auto clipText = juce::SystemClipboard::getTextFromClipboard().trim();
    const auto& cache = getParamClipboard();
    if (cache.value.has_value() && (clipText.isEmpty() || clipText == cache.formattedText)) {
        return juce::jlimit(spec.minVal, spec.maxVal, *cache.value);
    }
    if (clipText.isNotEmpty()) {
        if (spec.kind == ParamKind::Bool) {
            const auto low = clipText.toLowerCase();
            if (low == "on" || low == "true" || low == "1") return 1.0f;
            if (low == "off" || low == "false" || low == "0") return 0.0f;
        }
        if (spec.kind == ParamKind::Choice) {
            for (size_t i = 0; i < spec.choices.size(); ++i) {
                if (clipText.equalsIgnoreCase(spec.choices[i])) return static_cast<float>(i);
            }
        }
        if (clipText.containsAnyOf("0123456789")) {
            return static_cast<float>(parseSmartParamText(clipText, spec));
        }
    }
    if (cache.value.has_value()) {
        return juce::jlimit(spec.minVal, spec.maxVal, *cache.value);
    }
    return std::nullopt;
}

inline void showParameterContextMenu(
    juce::Component& target,
    const ParamSpec& spec,
    float currentVal,
    double hostBpm,
    std::function<void(float)> applyVal,
    std::function<void()> openTextEditor = {},
    std::function<bool()> isLocked = {},
    std::function<void(bool)> setLocked = {},
    std::function<void()> unlockAll = {}) {
    juce::Component::SafePointer<juce::Component> safe(&target);
    auto safeApply = [safe, applyVal](float v) {
        if (safe != nullptr && applyVal) applyVal(v);
    };

    juce::PopupMenu menu;
    menu.addSectionHeader(juce::String(spec.name).toUpperCase() + ": " + formatParamReadout(spec, currentVal));

    menu.addItem("Reset to Default (" + formatParamReadout(spec, spec.defaultVal) + ")",
                 true, false, [safeApply, def = spec.defaultVal] { safeApply(def); });

    if (openTextEditor) {
        menu.addItem(juce::String::fromUTF8("Enter Exact Value\xE2\x80\xA6"),
                     true, false, [safe, openTextEditor] {
                         if (safe != nullptr) openTextEditor();
                     });
    }

    menu.addSeparator();

    if (spec.kind == ParamKind::Choice && !spec.choices.empty()) {
        const int curIdx = static_cast<int>(std::round(currentVal));
        for (size_t i = 0; i < spec.choices.size(); ++i) {
            const int idx = static_cast<int>(i);
            menu.addItem(spec.choices[i], true, curIdx == idx,
                         [safeApply, idx] { safeApply(static_cast<float>(idx)); });
        }
    } else if (spec.kind == ParamKind::Bool) {
        const bool isOn = currentVal >= 0.5f;
        menu.addItem("ON", true, isOn, [safeApply] { safeApply(1.0f); });
        menu.addItem("OFF", true, !isOn, [safeApply] { safeApply(0.0f); });
    } else {
        const char* unit = spec.unit ? spec.unit : "";
        if (std::strcmp(unit, "ms") == 0 || std::strcmp(unit, "s") == 0) {
            const bool inSec = (std::strcmp(unit, "s") == 0);
            const double safeBpm = (hostBpm > 1.0) ? hostBpm : 120.0;
            juce::PopupMenu divMenu;
            for (int i = 0; i < dsp::kNumPreDelayDivisions; ++i) {
                const float ms = dsp::preDelayDivisionToMs(i, safeBpm);
                const float val = inSec ? (ms * 0.001f) : ms;
                if (val >= spec.minVal - 1e-4f && val <= spec.maxVal + 1e-4f) {
                    const float clamped = juce::jlimit(spec.minVal, spec.maxVal, val);
                    const bool ticked = std::fabs(currentVal - clamped) <= (inSec ? 0.002f : 0.6f);
                    const juce::String label = juce::String(dsp::preDelayDivisionLabel(i))
                                             + "  (" + formatParamReadout(spec, clamped) + ")";
                    divMenu.addItem(label, true, ticked, [safeApply, clamped] { safeApply(clamped); });
                }
            }
            if (divMenu.getNumItems() > 0) {
                menu.addSubMenu("Set to Tempo Division (@ " + juce::String(static_cast<int>(std::round(safeBpm))) + " BPM)", divMenu);
                menu.addSeparator();
            }
        }

        if (isBipolarSpec(spec)) {
            menu.addItem("Minimum (" + formatParamReadout(spec, spec.minVal) + ")",
                         true, std::fabs(currentVal - spec.minVal) < 1e-3f,
                         [safeApply, v = spec.minVal] { safeApply(v); });
            menu.addItem("Center (0)",
                         true, std::fabs(currentVal) < 1e-3f,
                         [safeApply] { safeApply(0.0f); });
            menu.addItem("Maximum (" + formatParamReadout(spec, spec.maxVal) + ")",
                         true, std::fabs(currentVal - spec.maxVal) < 1e-3f,
                         [safeApply, v = spec.maxVal] { safeApply(v); });
        } else {
            struct PctStop { float norm; const char* label; };
            static constexpr PctStop kStops[] = {
                {0.00f, "0% (Min)"}, {0.25f, "25%"}, {0.50f, "50%"}, {0.75f, "75%"}, {1.00f, "100% (Max)"}
            };
            for (const auto& st : kStops) {
                const float v = normToParam(st.norm, spec);
                const bool ticked = std::fabs(paramToNorm(currentVal, spec) - st.norm) < 0.015f;
                menu.addItem(juce::String(st.label) + "  (" + formatParamReadout(spec, v) + ")",
                             true, ticked, [safeApply, v] { safeApply(v); });
            }
        }
    }

    menu.addSeparator();
    const juce::String copiedFmt = formatParamReadout(spec, currentVal);
    menu.addItem("Copy Value", true, false, [currentVal, copiedFmt] {
        auto& cache = getParamClipboard();
        cache.value = currentVal;
        cache.formattedText = copiedFmt;
        juce::SystemClipboard::copyTextToClipboard(copiedFmt);
    });

    const auto pasteCandidate = resolvePasteValue(spec);
    menu.addItem(pasteCandidate.has_value()
                     ? ("Paste Value (" + formatParamReadout(spec, *pasteCandidate) + ")")
                     : "Paste Value",
                 pasteCandidate.has_value(), false,
                 [safeApply, pasteCandidate] {
                     if (pasteCandidate.has_value()) safeApply(*pasteCandidate);
                 });

    if (isLocked && setLocked) {
        menu.addSeparator();
        const bool locked = isLocked();
        menu.addItem("Lock Parameter (Keep Across Presets)", true, locked,
                     [safe, setLocked, next = !locked] {
                         if (safe != nullptr) setLocked(next);
                     });
        if (unlockAll) {
            menu.addItem("Unlock All Parameters", true, false,
                         [safe, unlockAll] {
                             if (safe != nullptr) unlockAll();
                         });
        }
    }

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target));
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

    void mouseDown(const juce::MouseEvent&) override {
        peakLedHold_ = 0.0f;
        repaint();
    }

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

        const auto vuFrame = ToysLookAndFeel::getVuFrameImage();
        const bool has3dFrame = vuFrame.isValid();

        if (!has3dFrame) {
            // Double-bezel Bakelite housing fallback
            juce::ColourGradient house(juce::Colour(0xFF202226), outer.getX(), outer.getY(),
                                       juce::Colour(0xFF0A0B0D), outer.getX(), outer.getBottom(), false);
            g.setGradientFill(house);
            g.fillRoundedRectangle(outer, 5.5f);
            g.setColour(juce::Colours::black.withAlpha(0.92f));
            g.drawRoundedRectangle(outer, 5.5f, 1.1f);
            g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.12f));
            g.drawRoundedRectangle(outer.reduced(1.0f), 4.5f, 0.8f);

            // 4 tiny corner brass mounting screws on Bakelite bezel
            auto drawBrassPin = [&](float sx, float sy) {
                const float sr = 1.6f;
                g.setColour(juce::Colour(0xFF0A0B0D));
                g.fillEllipse(sx - sr - 0.5f, sy - sr - 0.5f, (sr + 0.5f) * 2.0f, (sr + 0.5f) * 2.0f);
                g.setColour(juce::Colour(0xFFC8A252));
                g.fillEllipse(sx - sr, sy - sr, sr * 2.0f, sr * 2.0f);
                g.setColour(juce::Colour(0xFF1A140A));
                g.drawLine(sx - sr * 0.65f, sy - sr * 0.25f, sx + sr * 0.65f, sy + sr * 0.25f, 0.6f);
            };
            if (outer.getWidth() >= 60.0f && outer.getHeight() >= 42.0f) {
                drawBrassPin(outer.getX() + 4.2f, outer.getY() + 4.2f);
                drawBrassPin(outer.getRight() - 4.2f, outer.getY() + 4.2f);
                drawBrassPin(outer.getX() + 4.2f, outer.getBottom() - 4.2f);
                drawBrassPin(outer.getRight() - 4.2f, outer.getBottom() - 4.2f);
            }
        }

        const auto face = has3dFrame
                              ? outer.reduced(outer.getWidth() * 0.08f, outer.getHeight() * 0.12f)
                              : outer.reduced(4.5f);
        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(face, 3.0f);
            g.reduceClipRegion(clip);

            const bool isBbc = (style_ == Style::BbcBlack);
            const juce::Colour bg = isBbc ? juce::Colour(0xFF15171A)
                                          : (style_ == Style::WestonBuff ? juce::Colour(0xFFF5E6C4)
                                                                         : juce::Colour(0xFFE7D3A3));
            g.setColour(bg);
            g.fillRect(face);

            // Signal-reactive incandescent #47 dual tungsten bulb glow for vintage dials
            if (!isBbc) {
                const float sigGlow = juce::jlimit(0.0f, 0.16f, needlePos_ * 0.16f);
                const float glowAlpha = (style_ == Style::VintageAged ? 0.46f : 0.28f) + sigGlow;
                juce::ColourGradient bL(juce::Colour(0xFFFFCA82).withAlpha(glowAlpha),
                                        face.getX() + face.getWidth() * 0.22f, face.getBottom() - 1.0f,
                                        juce::Colour(0xFFFFCA82).withAlpha(0.0f),
                                        face.getX() + face.getWidth() * 0.22f, face.getY() - face.getHeight() * 0.15f, true);
                g.setGradientFill(bL);
                g.fillRect(face);

                juce::ColourGradient bR(juce::Colour(0xFFFFCA82).withAlpha(glowAlpha),
                                        face.getRight() - face.getWidth() * 0.22f, face.getBottom() - 1.0f,
                                        juce::Colour(0xFFFFCA82).withAlpha(0.0f),
                                        face.getRight() - face.getWidth() * 0.22f, face.getY() - face.getHeight() * 0.15f, true);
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

            // Secondary % modulation arc (0..100% mapped beneath dB scale)
            if (face.getHeight() >= 42.0f) {
                const float pctR = arcR - 6.8f;
                juce::Path pctArc;
                pctArc.addCentredArc(cx, cy, pctR, pctR, 0.0f, aMin, aZero, true);
                g.setColour(ink.withAlpha(0.38f));
                g.strokePath(pctArc, juce::PathStrokeType(0.75f));
                g.setFont(juce::FontOptions(juce::jlimit(5.5f, 7.2f, face.getHeight() * 0.11f)));
                for (int p : {0, 50, 100}) {
                    const float pn = (p == 0) ? 0.02f : (p == 50 ? 0.38f : vuDbToNeedle01(0.0f));
                    const float pa = aMin + pn * (aMax - aMin);
                    const float psa = std::sin(pa), pca = -std::cos(pa);
                    g.drawLine(cx + psa * (pctR - 2.2f), cy + pca * (pctR - 2.2f),
                               cx + psa * (pctR + 1.0f), cy + pca * (pctR + 1.0f), 0.7f);
                    if (face.getHeight() >= 54.0f) {
                        g.drawText(juce::String(p),
                                   static_cast<int>(cx + psa * (pctR - 7.5f) - 10.0f),
                                   static_cast<int>(cy + pca * (pctR - 7.5f) - 4.0f),
                                   20, 8, juce::Justification::centred);
                    }
                }
            }

            // Primary dB scale arcs
            juce::Path mainArc;
            mainArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, aMin, aZero, true);
            g.setColour(ink.withAlpha(0.88f));
            g.strokePath(mainArc, juce::PathStrokeType(1.15f));

            juce::Path redArc;
            redArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, aZero, aMax, true);
            g.setColour(redZone);
            g.strokePath(redArc, juce::PathStrokeType(2.5f));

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
            g.setColour(ink.withAlpha(0.80f));
            g.setFont(juce::FontOptions(juce::jlimit(8.0f, 11.0f, face.getHeight() * 0.19f), juce::Font::bold));
            g.drawText(label_, static_cast<int>(face.getX()), static_cast<int>(face.getY() + face.getHeight() * 0.56f),
                       static_cast<int>(face.getWidth()), 14, juce::Justification::centred);

            // Tapered spade/lance moving-coil needle + parallax shadow
            const float na = aMin + needlePos_ * (aMax - aMin);
            const float tipR = arcR + 2.2f;
            juce::Path lance;
            lance.startNewSubPath(0.0f, -tipR);
            lance.lineTo(1.25f, -tipR * 0.28f);
            lance.lineTo(1.85f, -tipR * 0.18f);
            lance.lineTo(1.1f, 0.0f);
            lance.lineTo(-1.1f, 0.0f);
            lance.lineTo(-1.85f, -tipR * 0.18f);
            lance.lineTo(-1.25f, -tipR * 0.28f);
            lance.closeSubPath();

            if (!isBbc) {
                juce::Path shadow(lance);
                shadow.applyTransform(juce::AffineTransform::rotation(na).translated(cx + 2.1f, cy + 2.2f));
                g.setColour(juce::Colour(0xFF1A1208).withAlpha(0.28f));
                g.fillPath(shadow);
            }
            lance.applyTransform(juce::AffineTransform::rotation(na).translated(cx, cy));
            g.setColour(isBbc ? juce::Colour(0xFFF5F2EC) : juce::Colour(0xFF181614));
            g.fillPath(lance);

            // Lower pivot cap + brass zero-adjust slotted screw
            const float capR = juce::jmin(12.5f, face.getHeight() * 0.22f);
            g.setColour(juce::Colour(0xFF141518));
            g.fillEllipse(cx - capR, face.getBottom() - capR * 0.55f, capR * 2.0f, capR * 2.0f);
            g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.12f));
            g.drawEllipse(cx - capR, face.getBottom() - capR * 0.55f, capR * 2.0f, capR * 2.0f, 0.8f);

            const float zR = juce::jmin(3.5f, capR * 0.34f);
            const float zY = face.getBottom() - zR * 0.25f;
            g.setColour(juce::Colour(0xFFC8A252));
            g.fillEllipse(cx - zR, zY - zR, zR * 2.0f, zR * 2.0f);
            g.setColour(juce::Colour(0xFF1F160A));
            g.drawLine(cx - zR * 0.72f, zY, cx + zR * 0.72f, zY, 0.8f);

            // Recessed inner shadow & diagonal curved glass reflection
            juce::ColourGradient topSh(juce::Colours::black.withAlpha(0.48f), face.getX(), face.getY(),
                                       juce::Colours::transparentBlack, face.getX(), face.getY() + 11.0f, false);
            g.setGradientFill(topSh);
            g.fillRect(face.getX(), face.getY(), face.getWidth(), 11.0f);

            juce::ColourGradient glass(juce::Colours::white.withAlpha(0.14f), face.getX(), face.getY(),
                                       juce::Colours::transparentWhite, face.getCentreX(), face.getCentreY(), false);
            g.setGradientFill(glass);
            juce::Path sheen;
            sheen.addTriangle(face.getX(), face.getY(), face.getX() + face.getWidth() * 0.65f, face.getY(),
                              face.getX(), face.getBottom() * 0.7f);
            g.fillPath(sheen);

            // Domed ruby PK LED with chrome collar bezel
            const float px = face.getRight() - 9.5f;
            const float py = face.getY() + 7.0f;
            const float pr = 3.2f;
            const bool clipOn = peakLedHold_ > 0.0f;
            if (clipOn) {
                juce::ColourGradient bloom(juce::Colour(0xFFFF3A28).withAlpha(0.45f), px, py,
                                           juce::Colour(0xFFFF3A28).withAlpha(0.0f), px + pr * 2.6f, py + pr * 2.6f, true);
                g.setGradientFill(bloom);
                g.fillEllipse(px - pr * 2.6f, py - pr * 2.6f, pr * 5.2f, pr * 5.2f);
            }
            g.setColour(juce::Colour(0xFF9EA4AC));
            g.fillEllipse(px - pr - 1.0f, py - pr - 1.0f, (pr + 1.0f) * 2.0f, (pr + 1.0f) * 2.0f);
            g.setColour(clipOn ? juce::Colour(0xFFFF3E2E) : juce::Colour(0xFF3E1310));
            g.fillEllipse(px - pr, py - pr, pr * 2.0f, pr * 2.0f);
            g.setColour(juce::Colours::white.withAlpha(clipOn ? 0.78f : 0.28f));
            g.fillEllipse(px - pr * 0.55f, py - pr * 0.6f, 2.2f, 1.6f);
        }
        if (has3dFrame) {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(vuFrame, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
        } else {
            g.setColour(juce::Colours::black.withAlpha(0.88f));
            g.drawRoundedRectangle(face, 3.0f, 1.0f);
        }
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

    void mouseDown(const juce::MouseEvent&) override {
        peakHold_ = 0.0f;
        holdTimer_ = 0.0f;
        repaint();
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

        // Recessed optical trough
        g.setColour(juce::Colour(0xFF07080A));
        g.fillRoundedRectangle(well, 2.8f);
        g.setColour(juce::Colours::black.withAlpha(0.85f));
        g.drawRoundedRectangle(well, 2.8f, 0.9f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.10f));
        g.drawRoundedRectangle(well.expanded(0.4f), 3.0f, 0.65f);

        const auto inner = well.reduced(2.2f);
        const float gap = 2.0f;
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
            const juce::Colour offCol = onCol.interpolatedWith(juce::Colour(0xFF282018), 0.55f).darker(2.2f).withAlpha(0.55f);

            const bool isPeak = (i == peakIdx && peakHold_ > 0.03f);
            const bool isLit = (i < activeCount) || isPeak || (i == instantIdx);
            juce::Rectangle<float> sr;
            if (isVert) {
                const float y = (mode_ == Mode::GainReduction)
                                    ? (inner.getY() + static_cast<float>(i) * (segLen + gap))
                                    : (inner.getBottom() - static_cast<float>(i + 1) * segLen - static_cast<float>(i) * gap);
                sr = {inner.getX(), y, inner.getWidth(), segLen};
                // Dark optical divider rib beneath segment
                if (i + 1 < numSegs_) {
                    g.setColour(juce::Colour(0xFF030405));
                    g.fillRect(inner.getX() - 0.5f, sr.getBottom() + 0.4f, inner.getWidth() + 1.0f, 1.2f);
                }
            } else {
                const float x = (mode_ == Mode::GainReduction)
                                    ? (inner.getRight() - static_cast<float>(i + 1) * segLen - static_cast<float>(i) * gap)
                                    : (inner.getX() + static_cast<float>(i) * (segLen + gap));
                sr = {x, inner.getY(), segLen, inner.getHeight()};
                if (i + 1 < numSegs_) {
                    g.setColour(juce::Colour(0xFF030405));
                    g.fillRect(sr.getRight() + 0.4f, inner.getY() - 0.5f, 1.2f, inner.getHeight() + 1.0f);
                }
            }

            if (isLit) {
                g.setColour(onCol.withAlpha(0.28f));
                g.fillRoundedRectangle(sr.expanded(1.0f), 1.6f);
                g.setColour(isPeak ? onCol.interpolatedWith(juce::Colour(0xFFFFF4D8), 0.35f) : onCol);
                g.fillRoundedRectangle(sr, 1.0f);
                // Top specular glint inside light pipe
                g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(isPeak ? 0.65f : 0.30f));
                g.fillRect(sr.getX() + 0.5f, sr.getY() + 0.4f, juce::jmax(1.0f, sr.getWidth() - 1.0f), juce::jmin(1.2f, sr.getHeight() * 0.35f));
            } else {
                g.setColour(offCol);
                g.fillRoundedRectangle(sr, 1.0f);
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
// HardwareKnob — Jump-free delta-anchored drag, wheel, context menu & lock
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

        const juce::String tip = juce::String(spec.name) +
                                 " (Wheel=adjust | Shift=5x fine | Mid/Alt/Dbl=reset | Right-click=menu)";
        setTooltip(tip);
        setTitle(spec.name);
        setDescription(tip);
        setAccessible(true);
    }

    std::function<void(const juce::String&)> onHoverHint;
    std::function<double()> getBpmFn;
    std::function<bool()> isLockedFn;
    std::function<void(bool)> setLockedFn;
    std::function<void()> unlockAllFn;
    std::function<void()> beginGestureFn;
    std::function<void()> endGestureFn;

    void setLockedState(bool locked) {
        getProperties().set("locked", locked);
        repaint();
    }

    void setModDelta(float delta) noexcept {
        const float prev = getProperties().contains("modDelta") ? static_cast<float>(getProperties()["modDelta"]) : 0.0f;
        if (std::fabs(prev - delta) > 0.008f) {
            getProperties().set("modDelta", delta);
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) {
            const double bpm = getBpmFn ? getBpmFn() : 120.0;
            showParameterContextMenu(
                *this, spec_, static_cast<float>(getValue()), bpm,
                [this](float v) {
                    if (beginGestureFn) beginGestureFn();
                    setValue(v, juce::sendNotificationSync);
                    if (endGestureFn) endGestureFn();
                },
                [this] { showTextBox(); },
                isLockedFn, setLockedFn, unlockAllFn);
            return;
        }

        lastDragY_ = e.position.y;
        dragNorm_ = valueToProportionOfLength(getValue());
        dragMoved_ = false;
        dragging_ = true;
        dragGestureStarted_ = false;
        middleDown_ = e.mods.isMiddleButtonDown();
        modResetCandidate_ = e.mods.isAltDown() || e.mods.isCommandDown() || e.mods.isCtrlDown() || middleDown_;

        if (!modResetCandidate_) {
            startedDragging();
            dragGestureStarted_ = true;
            if (beginGestureFn) beginGestureFn();
        }
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (!dragging_) return;

        const float dy = lastDragY_ - e.position.y;
        lastDragY_ = e.position.y;

        if (!dragMoved_ && e.getDistanceFromDragStart() > 3) {
            dragMoved_ = true;
        }
        if (modResetCandidate_ && !dragMoved_) return;

        if (!dragGestureStarted_) {
            startedDragging();
            dragGestureStarted_ = true;
            if (beginGestureFn) beginGestureFn();
        }

        const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown() || e.mods.isCtrlDown() || middleDown_;
        dragNorm_ = juce::jlimit(0.0, 1.0, dragNorm_ + dy * (fine ? 0.001 : 0.005));
        setValue(proportionOfLengthToValue(dragNorm_), juce::sendNotificationSync);
    }

    void mouseUp(const juce::MouseEvent&) override {
        if (!dragging_) return;
        const bool doReset = (!dragMoved_ && modResetCandidate_);
        dragging_ = false;

        if (doReset) {
            if (!dragGestureStarted_ && beginGestureFn) beginGestureFn();
            setValue(spec_.defaultVal, juce::sendNotificationSync);
            if (!dragGestureStarted_ && endGestureFn) endGestureFn();
        }
        if (dragGestureStarted_) {
            dragGestureStarted_ = false;
            if (endGestureFn) endGestureFn();
            stoppedDragging();
        }
        modResetCandidate_ = false;
        middleDown_ = false;
        dragMoved_ = false;
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (e.mods.isShiftDown()) {
            showTextBox();
        } else {
            const bool ownGesture = !dragGestureStarted_;
            if (ownGesture && beginGestureFn) beginGestureFn();
            setValue(spec_.defaultVal, juce::sendNotificationSync);
            if (ownGesture && endGestureFn) endGestureFn();
        }
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override {
        const float raw = std::fabs(wheel.deltaY) >= std::fabs(wheel.deltaX) ? wheel.deltaY : wheel.deltaX;
        if (std::fabs(raw) < 1e-5f) return;

        if (spec_.isStepped || spec_.kind != ParamKind::Float) {
            wheelAcc_ += raw;
            const float stepVal = (spec_.step > 0.0f) ? spec_.step : 1.0f;
            constexpr float kThresh = 0.18f;
            if (std::fabs(wheelAcc_) >= kThresh) {
                const int steps = static_cast<int>(wheelAcc_ / kThresh);
                wheelAcc_ -= static_cast<float>(steps) * kThresh;
                const double next = juce::jlimit(static_cast<double>(spec_.minVal),
                                                 static_cast<double>(spec_.maxVal),
                                                 getValue() + static_cast<double>(steps) * stepVal);
                if (beginGestureFn) beginGestureFn();
                setValue(next, juce::sendNotificationSync);
                if (endGestureFn) endGestureFn();
            }
        } else {
            const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown() || e.mods.isCtrlDown();
            const double stepScale = fine ? 0.028 : 0.14;
            const double nextNorm = juce::jlimit(0.0, 1.0, valueToProportionOfLength(getValue()) + raw * stepScale);
            if (beginGestureFn) beginGestureFn();
            setValue(proportionOfLengthToValue(nextNorm), juce::sendNotificationSync);
            if (endGestureFn) endGestureFn();
        }
    }

    void mouseEnter(const juce::MouseEvent& e) override {
        emitHint();
        repaint();
        juce::Slider::mouseEnter(e);
    }

    void mouseExit(const juce::MouseEvent& e) override {
        if (onHoverHint) onHoverHint({});
        repaint();
        juce::Slider::mouseExit(e);
    }

    void valueChanged() override {
        juce::Slider::valueChanged();
        if (isMouseOverOrDragging() || hasKeyboardFocus(true)) emitHint();
    }

private:
    void emitHint() const {
        if (onHoverHint) {
            onHoverHint(juce::String(spec_.name).toUpperCase() +
                        juce::String::fromUTF8("  \xC2\xB7  ") +
                        formatParamReadout(spec_, static_cast<float>(getValue())) +
                        juce::String::fromUTF8("   \xE2\x80\x94   Wheel=adjust \xC2\xB7 Shift=5\xC3\x97 fine \xC2\xB7 Mid/Alt/Dbl=reset \xC2\xB7 Right-click=menu"));
        }
    }

    ParamSpec spec_;
    float lastDragY_ = 0.0f;
    double dragNorm_ = 0.0;
    bool dragMoved_ = false;
    bool dragging_ = false;
    bool dragGestureStarted_ = false;
    bool middleDown_ = false;
    bool modResetCandidate_ = false;
    float wheelAcc_ = 0.0f;
};

// =============================================================================
// HardwareComboBox — Wheel-stepping, middle/alt reset, right-click menu & lock
// =============================================================================
class HardwareComboBox final : public juce::ComboBox {
public:
    explicit HardwareComboBox(const juce::String& name = {}) : juce::ComboBox(name) {}

    void attachParamSpec(const ParamSpec& spec) {
        spec_ = spec;
        hasParamSpec_ = true;
        setTooltip(juce::String(spec.name) + " (Wheel=cycle | Mid/Alt=reset | Right-click=menu)");
    }

    void setLockedState(bool locked) {
        getProperties().set("locked", locked);
        repaint();
    }

    std::function<void(const juce::String&)> onHoverHint;
    std::function<double()> getBpmFn;
    std::function<bool()> isLockedFn;
    std::function<void(bool)> setLockedFn;
    std::function<void()> unlockAllFn;
    std::function<void()> beginGestureFn;
    std::function<void()> endGestureFn;

    void mouseDown(const juce::MouseEvent& e) override {
        if (hasParamSpec_) {
            if (e.mods.isMiddleButtonDown() || e.mods.isAltDown()) {
                const int defId = static_cast<int>(std::round(spec_.defaultVal)) + 1;
                if (beginGestureFn) beginGestureFn();
                setSelectedId(defId, juce::sendNotificationSync);
                if (endGestureFn) endGestureFn();
                return;
            }
            if (e.mods.isPopupMenu()) {
                const double bpm = getBpmFn ? getBpmFn() : 120.0;
                showParameterContextMenu(
                    *this, spec_, static_cast<float>(juce::jmax(0, getSelectedId() - 1)), bpm,
                    [this](float v) {
                        const int nextId = static_cast<int>(std::round(v)) + 1;
                        if (beginGestureFn) beginGestureFn();
                        setSelectedId(nextId, juce::sendNotificationSync);
                        if (endGestureFn) endGestureFn();
                    },
                    {}, isLockedFn, setLockedFn, unlockAllFn);
                return;
            }
        }
        juce::ComboBox::mouseDown(e);
    }

    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override {
        const float raw = std::fabs(wheel.deltaY) >= std::fabs(wheel.deltaX) ? wheel.deltaY : wheel.deltaX;
        if (std::fabs(raw) < 1e-5f) return;

        wheelAcc_ += raw;
        constexpr float kThresh = 0.18f;
        if (std::fabs(wheelAcc_) < kThresh) return;

        const int dir = (wheelAcc_ > 0.0f) ? -1 : 1;
        wheelAcc_ = 0.0f;

        const int n = getNumItems();
        if (n <= 0) return;
        int idx = getSelectedItemIndex();
        if (idx < 0) idx = (dir > 0) ? -1 : n;

        for (int tries = 0; tries < n; ++tries) {
            idx += dir;
            if (idx < 0 || idx >= n) break;
            const int id = getItemId(idx);
            if (id != 0 && isItemEnabled(id)) {
                if (beginGestureFn) beginGestureFn();
                setSelectedId(id, juce::sendNotificationSync);
                if (endGestureFn) endGestureFn();
                emitHint();
                return;
            }
        }
    }

    void mouseEnter(const juce::MouseEvent& e) override {
        emitHint();
        repaint();
        juce::ComboBox::mouseEnter(e);
    }

    void mouseExit(const juce::MouseEvent& e) override {
        if (hasParamSpec_ && onHoverHint) onHoverHint({});
        repaint();
        juce::ComboBox::mouseExit(e);
    }

private:
    void emitHint() const {
        if (hasParamSpec_ && onHoverHint) {
            onHoverHint(juce::String(spec_.name).toUpperCase() +
                        juce::String::fromUTF8("  \xC2\xB7  ") +
                        getText() +
                        juce::String::fromUTF8("   \xE2\x80\x94   Wheel=cycle \xC2\xB7 Mid/Alt=reset \xC2\xB7 Right-click=menu"));
        }
    }

    ParamSpec spec_{};
    bool hasParamSpec_ = false;
    float wheelAcc_ = 0.0f;
};

// =============================================================================
// HardwareToggleButton — Wheel on/off, middle/alt reset, right-click menu & lock
// =============================================================================
class HardwareToggleButton final : public juce::ToggleButton {
public:
    explicit HardwareToggleButton(const juce::String& name = {}) : juce::ToggleButton(name) {}

    void attachParamSpec(const ParamSpec& spec) {
        spec_ = spec;
        hasParamSpec_ = true;
        setTooltip(juce::String(spec.name) + " (Click/Wheel=toggle | Mid/Alt=reset | Right-click=menu)");
    }

    void setLockedState(bool locked) {
        getProperties().set("locked", locked);
        repaint();
    }

    std::function<void(const juce::String&)> onHoverHint;
    std::function<double()> getBpmFn;
    std::function<bool()> isLockedFn;
    std::function<void(bool)> setLockedFn;
    std::function<void()> unlockAllFn;
    std::function<void()> beginGestureFn;
    std::function<void()> endGestureFn;

    void mouseDown(const juce::MouseEvent& e) override {
        if (hasParamSpec_) {
            if (e.mods.isMiddleButtonDown() || e.mods.isAltDown()) {
                if (beginGestureFn) beginGestureFn();
                setToggleState(spec_.defaultVal >= 0.5f, juce::sendNotificationSync);
                if (endGestureFn) endGestureFn();
                return;
            }
            if (e.mods.isPopupMenu()) {
                const double bpm = getBpmFn ? getBpmFn() : 120.0;
                showParameterContextMenu(
                    *this, spec_, getToggleState() ? 1.0f : 0.0f, bpm,
                    [this](float v) {
                        if (beginGestureFn) beginGestureFn();
                        setToggleState(v >= 0.5f, juce::sendNotificationSync);
                        if (endGestureFn) endGestureFn();
                    },
                    {}, isLockedFn, setLockedFn, unlockAllFn);
                return;
            }
        }
        juce::ToggleButton::mouseDown(e);
    }

    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override {
        if (!hasParamSpec_) return;
        const float raw = std::fabs(wheel.deltaY) >= std::fabs(wheel.deltaX) ? wheel.deltaY : wheel.deltaX;
        if (raw > 0.08f && !getToggleState()) {
            if (beginGestureFn) beginGestureFn();
            setToggleState(true, juce::sendNotificationSync);
            if (endGestureFn) endGestureFn();
            emitHint();
        } else if (raw < -0.08f && getToggleState()) {
            if (beginGestureFn) beginGestureFn();
            setToggleState(false, juce::sendNotificationSync);
            if (endGestureFn) endGestureFn();
            emitHint();
        }
    }

    void mouseEnter(const juce::MouseEvent& e) override {
        emitHint();
        juce::ToggleButton::mouseEnter(e);
    }

    void mouseExit(const juce::MouseEvent& e) override {
        if (hasParamSpec_ && onHoverHint) onHoverHint({});
        juce::ToggleButton::mouseExit(e);
    }

private:
    void emitHint() const {
        if (hasParamSpec_ && onHoverHint) {
            onHoverHint(juce::String(spec_.name).toUpperCase() +
                        juce::String::fromUTF8("  \xC2\xB7  ") +
                        (getToggleState() ? "ON" : "OFF") +
                        juce::String::fromUTF8("   \xE2\x80\x94   Wheel=ON/OFF \xC2\xB7 Mid/Alt=reset \xC2\xB7 Right-click=menu"));
        }
    }

    ParamSpec spec_{};
    bool hasParamSpec_ = false;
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
    std::function<double()> getBpmFn;
    std::function<bool(float* dst512)> getScopeSamplesFn;

    void mouseDown(const juce::MouseEvent& e) override {
        const auto pos = e.position;
        if (e.mods.isPopupMenu()) {
            juce::Component::SafePointer<InteractiveVizComponent> safe(this);
            juce::PopupMenu menu;
            menu.addSectionHeader(juce::String(meta_.name).toUpperCase() + " DISPLAY");
            menu.addItem("Reset Display Parameters to Default", true, false, [safe] {
                if (safe == nullptr) return;
                if (safe->toyId_ == ToyId::KlangQ) {
                    for (int h = 0; h < 3; ++h) {
                        safe->beginHandleGestures(h);
                        safe->resetHandle(h);
                        safe->endHandleGestures(h);
                    }
                } else {
                    safe->beginHandleGestures(0);
                    safe->resetHandle(0);
                    safe->endHandleGestures(0);
                }
                safe->emitHoverHint();
                safe->repaint();
            });
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this));
            return;
        }

        if (toyId_ == ToyId::ToyBoxRack && !slotStripArea().isEmpty() && slotStripArea().contains(pos)) {
            const auto sa = slotStripArea();
            const int sIdx = juce::jlimit(0, kMaxRackSlots - 1,
                                          static_cast<int>((pos.x - sa.getX()) / (sa.getWidth() / kMaxRackSlots)));
            if (onSelectSlot) onSelectSlot(sIdx);
            return;
        }

        activeHandle_ = pickHandle(pos);
        lastDragPos_ = pos;
        dragMoved_ = false;
        gestureActive_ = false;
        middleDown_ = e.mods.isMiddleButtonDown();
        modResetCandidate_ = e.mods.isAltDown() || middleDown_;

        if (activeHandle_ >= 0 && !modResetCandidate_) {
            beginHandleGestures(activeHandle_);
            gestureActive_ = true;
            const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown() || e.mods.isCtrlDown();
            applyDrag(pos, fine, true);
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (activeHandle_ < 0) return;
        if (!dragMoved_ && e.getDistanceFromDragStart() > 3) {
            dragMoved_ = true;
        }
        if (modResetCandidate_ && !dragMoved_) return;

        if (!gestureActive_) {
            beginHandleGestures(activeHandle_);
            gestureActive_ = true;
        }
        const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown() || e.mods.isCtrlDown() || middleDown_;
        applyDrag(e.position, fine, false);
        lastDragPos_ = e.position;
    }

    void mouseUp(const juce::MouseEvent&) override {
        if (activeHandle_ >= 0) {
            if (!dragMoved_ && modResetCandidate_) {
                beginHandleGestures(activeHandle_);
                resetHandle(activeHandle_);
                endHandleGestures(activeHandle_);
            } else if (gestureActive_) {
                endHandleGestures(activeHandle_);
            }
            activeHandle_ = -1;
            gestureActive_ = false;
            modResetCandidate_ = false;
            middleDown_ = false;
            dragMoved_ = false;
            emitHoverHint();
            repaint();
        }
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        const int h = pickHandle(e.position);
        if (h < 0) return;
        const bool ownGesture = !gestureActive_;
        if (ownGesture) beginHandleGestures(h);
        resetHandle(h);
        if (ownGesture) endHandleGestures(h);
        emitHoverHint();
        repaint();
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override {
        const float raw = std::fabs(wheel.deltaY) >= std::fabs(wheel.deltaX) ? wheel.deltaY : wheel.deltaX;
        if (std::fabs(raw) < 1e-5f) return;

        const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown() || e.mods.isCtrlDown();
        auto nudgeFloat = [this, raw, fine](int idx) {
            if (idx < 0 || idx >= static_cast<int>(meta_.params.size())) return;
            const auto& ps = meta_.params[static_cast<size_t>(idx)];
            const float curNorm = paramToNorm(readP(idx), ps);
            const float nextNorm = juce::jlimit(0.0f, 1.0f, curNorm + raw * (fine ? 0.028f : 0.14f));
            callBegin(idx);
            writeP(idx, normToParam(nextNorm, ps));
            callEnd(idx);
        };
        auto stepChoice = [this, raw](int idx) {
            if (idx < 0 || idx >= static_cast<int>(meta_.params.size())) return;
            const auto& ps = meta_.params[static_cast<size_t>(idx)];
            wheelAcc_ += raw;
            constexpr float kThresh = 0.18f;
            if (std::fabs(wheelAcc_) >= kThresh) {
                const int steps = static_cast<int>(wheelAcc_ / kThresh);
                wheelAcc_ -= static_cast<float>(steps) * kThresh;
                const float next = juce::jlimit(ps.minVal, ps.maxVal, std::round(readP(idx)) + static_cast<float>(steps));
                callBegin(idx);
                writeP(idx, next);
                callEnd(idx);
            }
        };

        switch (toyId_) {
            case ToyId::KlangQ:
                if (hoverHandle_ == 1 || activeHandle_ == 1) stepChoice(2);
                else nudgeFloat(7);
                break;
            case ToyId::UltraPlate:
                if (meta_.params.size() > 15 && readP(14) >= 0.5f) stepChoice(15);
                else nudgeFloat(3);
                break;
            case ToyId::PocketPlate:
                if (meta_.params.size() > 7 && readP(6) >= 0.5f) stepChoice(7);
                else nudgeFloat(5);
                break;
            case ToyId::NebulaBlender:
                if (meta_.params.size() > 11 && readP(10) >= 0.5f) stepChoice(11);
                else nudgeFloat(2);
                break;
            case ToyId::EchoKid:
            case ToyId::EchoKidJr:
            case ToyId::TimeWarp93:    nudgeFloat(4); break;
            case ToyId::PocketTap:     nudgeFloat(1); break;
            case ToyId::FreakFilter1:  nudgeFloat(3); break;
            case ToyId::FreakFilter2:  nudgeFloat(1); break;
            case ToyId::PhaseQueen:    nudgeFloat(2); break;
            case ToyId::Guillotine:    nudgeFloat(5); break;
            case ToyId::GlowTube:      nudgeFloat(8); break;
            case ToyId::PocketGlow:    nudgeFloat(4); break;
            case ToyId::GremlinDeluxe:
            case ToyId::Gremlin:       nudgeFloat(1); break;
            case ToyId::PrismGrain:    nudgeFloat(3); break;
            case ToyId::AlterKid:      nudgeFloat(4); break;
            case ToyId::WideShift:
            case ToyId::PocketShift:   nudgeFloat(2); break;
            case ToyId::PanBox:        nudgeFloat(1); break;
            case ToyId::TremoloBox:    nudgeFloat(4); break;
            case ToyId::ToyBoxRack:    nudgeFloat(5); break;
            default: break;
        }
        emitHoverHint();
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
        const juce::Colour bg = (toyId_ == ToyId::NebulaBlender) ? juce::Colour(0xFF0A1314)
                                : (toyId_ == ToyId::EchoKid || toyId_ == ToyId::EchoKidJr) ? juce::Colour(0xFF0E1410)
                                : (toyId_ == ToyId::KlangQ) ? juce::Colour(0xFF12161A)
                                : juce::Colour(0xFF0B0C0E);
        g.setColour(bg);
        g.fillRoundedRectangle(sr, 6.0f);

        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(sr.reduced(1.5f), 5.0f);
            g.reduceClipRegion(clip);

            // Subtle Tektronix millimeter crosshair graticule ticks on center axes
            const auto pa = plotArea();
            g.setColour(juce::Colour(0xFFECE6D8).withAlpha(0.055f));
            const float cx = pa.getCentreX();
            const float cy = pa.getCentreY();
            for (float tx = pa.getX(); tx <= pa.getRight(); tx += 12.0f) {
                const bool major = (std::fmod(tx - pa.getX(), 48.0f) < 1.0f);
                g.drawVerticalLine(static_cast<int>(tx), cy - (major ? 4.0f : 2.0f), cy + (major ? 4.0f : 2.0f));
            }
            for (float ty = pa.getY(); ty <= pa.getBottom(); ty += 12.0f) {
                const bool major = (std::fmod(ty - pa.getY(), 36.0f) < 1.0f);
                g.drawHorizontalLine(static_cast<int>(ty), cx - (major ? 4.0f : 2.0f), cx + (major ? 4.0f : 2.0f));
            }

            // Live lock-free 512-sample FFT spectrum & phosphor oscilloscope behind curve
            paintLiveAudioSpectrumAndWave(g, pa);

            switch (toyId_) {
                case ToyId::KlangQ:           paintKlangQ(g, pa); break;
                case ToyId::NebulaBlender:    paintNebula(g, pa); break;
                case ToyId::Guillotine:
                case ToyId::GlowTube:
                case ToyId::PocketGlow:
                case ToyId::GremlinDeluxe:
                case ToyId::Gremlin:          paintSaturation(g, pa); break;
                case ToyId::EchoKid:
                case ToyId::EchoKidJr:
                case ToyId::TimeWarp93:
                case ToyId::PocketTap:        paintEchoTimeline(g, pa); break;
                case ToyId::PrismGrain:       paintPrismGrain(g, pa); break;
                case ToyId::AlterKid:         paintAlterKid(g, pa); break;
                case ToyId::WideShift:
                case ToyId::PocketShift:      paintStereoWidth(g, pa); break;
                case ToyId::UltraPlate:
                case ToyId::PocketPlate:      paintPlateDecay(g, pa); break;
                case ToyId::ToyBoxRack:       paintRackXY(g, pa, slotStripArea()); break;
                default:                      paintFilterMod(g, pa); break;
            }

            // Subtle horizontal CRT scanlines
            g.setColour(juce::Colours::black.withAlpha(0.11f));
            for (float sy = sr.getY() + 2.0f; sy < sr.getBottom() - 2.0f; sy += 3.0f) {
                g.drawHorizontalLine(static_cast<int>(sy), sr.getX() + 1.0f, sr.getRight() - 1.0f);
            }

            // Inner glass overhang shadow & upper diagonal reflection sheen
            juce::ColourGradient sh(juce::Colours::black.withAlpha(0.50f), sr.getX(), sr.getY(),
                                    juce::Colours::transparentBlack, sr.getX(), sr.getY() + 14.0f, false);
            g.setGradientFill(sh);
            g.fillRect(sr.getX(), sr.getY(), sr.getWidth(), 14.0f);

            juce::ColourGradient sheen(juce::Colour(0xFFFFF8E8).withAlpha(0.05f), sr.getX(), sr.getY(),
                                       juce::Colours::transparentWhite, sr.getCentreX(), sr.getCentreY(), false);
            g.setGradientFill(sheen);
            g.fillRect(sr.getX(), sr.getY(), sr.getWidth(), sr.getHeight() * 0.42f);
        }

        // Outer machined screen bezel
        g.setColour(juce::Colours::black.withAlpha(0.90f));
        g.drawRoundedRectangle(sr, 6.0f, 1.4f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.11f));
        g.drawRoundedRectangle(sr.reduced(1.0f), 5.0f, 0.8f);

        // 4 tiny corner bezel screws
        if (!compact_ && sr.getWidth() >= 140.0f && sr.getHeight() >= 80.0f) {
            auto drawBezelScrew = [&](float sx, float sy) {
                g.setColour(juce::Colour(0xFF0A0B0D));
                g.fillEllipse(sx - 2.6f, sy - 2.6f, 5.2f, 5.2f);
                g.setColour(juce::Colour(0xFF6A6D73));
                g.fillEllipse(sx - 1.9f, sy - 1.9f, 3.8f, 3.8f);
                g.setColour(juce::Colour(0xFF1A1C1F));
                g.drawLine(sx - 1.2f, sy - 0.5f, sx + 1.2f, sy + 0.5f, 0.65f);
            };
            drawBezelScrew(sr.getX() + 6.0f, sr.getY() + 6.0f);
            drawBezelScrew(sr.getRight() - 6.0f, sr.getY() + 6.0f);
            drawBezelScrew(sr.getX() + 6.0f, sr.getBottom() - 6.0f);
            drawBezelScrew(sr.getRight() - 6.0f, sr.getBottom() - 6.0f);
        }
    }

private:
    void paintLiveAudioSpectrumAndWave(juce::Graphics& g, juce::Rectangle<float> pa) const {
        if (!getScopeSamplesFn || pa.getWidth() < 60.0f || pa.getHeight() < 32.0f) return;
        float samples[512]{};
        if (!getScopeSamplesFn(samples)) return;

        // In-place 512-point radix-2 Cooley-Tukey FFT with Hann window (zero heap allocs)
        float re[512]{};
        float im[512]{};
        constexpr float kTwoPi = 6.28318530717958647692f;
        for (int i = 0; i < 512; ++i) {
            const float win = 0.5f - 0.5f * std::cos(kTwoPi * static_cast<float>(i) / 511.0f);
            re[i] = samples[i] * win;
            im[i] = 0.0f;
        }
        // Bit-reversal permutation
        for (int i = 1, j = 0; i < 512; ++i) {
            int bit = 256;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) {
                std::swap(re[i], re[j]);
                std::swap(im[i], im[j]);
            }
        }
        for (int len = 2; len <= 512; len <<= 1) {
            const float ang = -kTwoPi / static_cast<float>(len);
            const float wlenR = std::cos(ang);
            const float wlenI = std::sin(ang);
            for (int i = 0; i < 512; i += len) {
                float wr = 1.0f;
                float wi = 0.0f;
                const int half = len >> 1;
                for (int k = 0; k < half; ++k) {
                    const float ur = re[i + k];
                    const float ui = im[i + k];
                    const float vr = re[i + k + half] * wr - im[i + k + half] * wi;
                    const float vi = re[i + k + half] * wi + im[i + k + half] * wr;
                    re[i + k] = ur + vr;
                    im[i + k] = ui + vi;
                    re[i + k + half] = ur - vr;
                    im[i + k + half] = ui - vi;
                    const float nwr = wr * wlenR - wi * wlenI;
                    wi = wr * wlenI + wi * wlenR;
                    wr = nwr;
                }
            }
        }

        // 48 log-spaced phosphor spectrum columns
        constexpr int kBars = 48;
        const float barSlot = pa.getWidth() / static_cast<float>(kBars);
        const float barW = juce::jmax(1.5f, barSlot * 0.72f);
        for (int b = 0; b < kBars; ++b) {
            const float t0 = static_cast<float>(b) / static_cast<float>(kBars);
            const float t1 = static_cast<float>(b + 1) / static_cast<float>(kBars);
            const int k0 = juce::jlimit(1, 255, static_cast<int>(std::round(std::pow(255.0f, t0))));
            const int k1 = juce::jlimit(k0 + 1, 256, static_cast<int>(std::round(std::pow(255.0f, t1))));
            float peakMag = 0.0f;
            for (int k = k0; k < k1; ++k) {
                const float mag = std::sqrt(re[k] * re[k] + im[k] * im[k]) / 128.0f;
                if (mag > peakMag) peakMag = mag;
            }
            const float db = 20.0f * std::log10(juce::jmax(1.0e-5f, peakMag));
            const float norm = juce::jlimit(0.0f, 1.0f, (db + 64.0f) / 60.0f);
            if (norm <= 0.01f) continue;

            const float h = norm * pa.getHeight() * 0.78f;
            const float bx = pa.getX() + static_cast<float>(b) * barSlot + (barSlot - barW) * 0.5f;
            const float by = pa.getBottom() - h;
            g.setColour(accent_.withAlpha(0.16f + norm * 0.24f));
            g.fillRect(bx, by, barW, h);
            g.setColour(accent_.interpolatedWith(juce::Colour(0xFFFFF6E2), 0.55f).withAlpha(0.45f + norm * 0.35f));
            g.fillRect(bx, by, barW, 1.5f);
        }

        // Subtle live phosphor oscilloscope waveform across center axis
        juce::Path wave;
        const float midY = pa.getCentreY();
        const float ampY = pa.getHeight() * 0.34f;
        for (int i = 0; i < 128; ++i) {
            const float x = pa.getX() + (static_cast<float>(i) / 127.0f) * pa.getWidth();
            const float y = midY - juce::jlimit(-1.0f, 1.0f, samples[i * 4]) * ampY;
            if (i == 0) wave.startNewSubPath(x, y);
            else wave.lineTo(x, y);
        }
        g.setColour(accent_.withAlpha(0.16f));
        g.strokePath(wave, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0xFFFFF2D6).withAlpha(0.32f));
        g.strokePath(wave, juce::PathStrokeType(1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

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

    static void strokePhosphorPath(juce::Graphics& g, const juce::Path& path,
                                   juce::Colour col, float width = 2.1f) {
        // 3-pass CRT phosphor trace: wide translucent halo + vivid core + hot-ivory filament
        g.setColour(col.withAlpha(0.20f));
        g.strokePath(path, juce::PathStrokeType(width * 3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(col);
        g.strokePath(path, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(col.interpolatedWith(juce::Colour(0xFFFFF8E8), 0.72f).withAlpha(0.75f));
        g.strokePath(path, juce::PathStrokeType(juce::jmax(0.75f, width * 0.36f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    static void drawBadgeChip(juce::Graphics& g, juce::Rectangle<float> pa,
                              const juce::String& text, juce::Colour accentCol,
                              bool topRight = true) {
        const float w = juce::jlimit(58.0f, pa.getWidth() * 0.48f, static_cast<float>(text.length()) * 6.4f + 16.0f);
        const float h = 16.0f;
        const auto chip = topRight
                              ? juce::Rectangle<float>(pa.getRight() - w - 2.0f, pa.getY() + 2.0f, w, h)
                              : juce::Rectangle<float>(pa.getX() + 2.0f, pa.getY() + 2.0f, w, h);
        g.setColour(juce::Colour(0xFF0E1415).withAlpha(0.90f));
        g.fillRoundedRectangle(chip, 3.0f);
        g.setColour(accentCol.withAlpha(0.78f));
        g.drawRoundedRectangle(chip, 3.0f, 0.9f);
        g.setColour(juce::Colour(0xFFECE6D8));
        g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
        g.drawFittedText(text, chip.reduced(3.0f, 0.5f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }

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
        if (active) {
            // Glowing crosshair reticle arms on active/hovered handle
            g.setColour(col.withAlpha(0.45f));
            g.drawLine(pt.x - r * 2.6f, pt.y, pt.x - r - 2.0f, pt.y, 0.9f);
            g.drawLine(pt.x + r + 2.0f, pt.y, pt.x + r * 2.6f, pt.y, 0.9f);
            g.drawLine(pt.x, pt.y - r * 2.6f, pt.x, pt.y - r - 2.0f, 0.9f);
            g.drawLine(pt.x, pt.y + r + 2.0f, pt.x, pt.y + r * 2.6f, 0.9f);
        }
        g.setColour(col.withAlpha(active ? 0.34f : 0.18f));
        g.fillEllipse(pt.x - r * 1.9f, pt.y - r * 1.9f, r * 3.8f, r * 3.8f);
        g.setColour(juce::Colour(0xFF0E1012));
        g.fillEllipse(pt.x - r, pt.y - r, r * 2.0f, r * 2.0f);
        g.setColour(active ? juce::Colour(0xFFFFF4D6) : col);
        g.drawEllipse(pt.x - r, pt.y - r, r * 2.0f, r * 2.0f, active ? 2.2f : 1.7f);
        g.setColour(active ? juce::Colour(0xFFFFF8E8) : col.brighter(0.3f));
        g.fillEllipse(pt.x - 1.7f, pt.y - 1.7f, 3.4f, 3.4f);

        if (tag.isNotEmpty()) {
            g.setColour(juce::Colour(0xFFECE6D8).withAlpha(active ? 0.98f : 0.78f));
            g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
            g.drawText(tag, static_cast<int>(pt.x - 38.0f), static_cast<int>(pt.y - r - 14.0f),
                       76, 12, juce::Justification::centred);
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

    std::pair<int, int> getHandlePair(int h) const noexcept {
        switch (toyId_) {
            case ToyId::KlangQ:
                if (h == 0) return {0, -1};
                if (h == 1) return {1, 2};
                return {3, -1};
            case ToyId::NebulaBlender: return {0, 1};
            case ToyId::Guillotine:    return {11, 1};
            case ToyId::GlowTube:      return {8, 0};
            case ToyId::PocketGlow:    return {4, 0};
            case ToyId::GremlinDeluxe:
            case ToyId::Gremlin:       return {1, 0};
            case ToyId::EchoKid:
            case ToyId::EchoKidJr:     return {1, 4};
            case ToyId::TimeWarp93:    return {0, 4};
            case ToyId::PocketTap:     return {0, 1};
            case ToyId::PrismGrain:    return {2, 0};
            case ToyId::AlterKid:      return {1, 0};
            case ToyId::WideShift:
            case ToyId::PocketShift:   return {2, 1};
            case ToyId::UltraPlate:    return {3, 2};
            case ToyId::PocketPlate:   return {5, 0};
            case ToyId::FreakFilter1:  return {2, 3};
            case ToyId::FreakFilter2:  return {0, 1};
            case ToyId::PhaseQueen:    return {1, 2};
            case ToyId::PanBox:        return {0, 1};
            case ToyId::TremoloBox:    return {1, 0};
            case ToyId::ToyBoxRack:    return {9, 5};
            default:                   return {0, 1};
        }
    }

    void beginHandleGestures(int h) const {
        const auto [a, b] = getHandlePair(h);
        if (a >= 0) callBegin(a);
        if (b >= 0) callBegin(b);
    }

    void endHandleGestures(int h) const {
        const auto [a, b] = getHandlePair(h);
        if (a >= 0) callEnd(a);
        if (b >= 0) callEnd(b);
    }

    void resetHandle(int h) const {
        auto rst = [this](int idx) {
            if (idx >= 0 && idx < static_cast<int>(meta_.params.size()))
                writeP(idx, meta_.params[static_cast<size_t>(idx)].defaultVal);
        };
        const auto [a, b] = getHandlePair(h);
        if (a >= 0) rst(a);
        if (b >= 0) rst(b);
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
        if (toyId_ == ToyId::KlangQ) {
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
        } else {
            const auto [xIdx, yIdx] = getHandlePair(activeHandle_);
            dragPair(xIdx, yIdx, p, fine, absolute);
            if (toyId_ == ToyId::ToyBoxRack && !fine) {
                if (std::fabs(readP(9) - 0.5f) < 0.03f) writeP(9, 0.5f);
                if (readP(5) < 0.03f) writeP(5, 0.0f);
            }
        }
        emitHoverHint();
        repaint();
    }

    void emitHoverHint() const {
        if (!onHoverHint) return;
        juce::String msg;
        switch (toyId_) {
            case ToyId::KlangQ:        msg = "INTERACTIVE EQ  ·  Drag Low/Mid/High · Wheel=Silk (Mid Freq on Mid node) · Shift/Ctrl/Mid=fine · Alt/Mid/Dbl=reset · Right-click=menu"; break;
            case ToyId::NebulaBlender: msg = "ENVELOPE MORPH PAD  ·  Drag X: Shape · Y: Time · Wheel=Texture/PD Div · Shift/Ctrl=fine · Alt/Mid/Dbl=reset · Right-click=menu"; break;
            case ToyId::UltraPlate:
            case ToyId::PocketPlate:   msg = "PLATE DECAY DISPLAY  ·  Drag X: Pre-Delay/Duck · Y: Decay · Wheel=Pre-Dly/PD Div · Shift/Ctrl=fine · Alt/Mid/Dbl=reset · Right-click=menu"; break;
            case ToyId::Guillotine:    msg = "TRANSFER CURVE  ·  Drag Y: Drive · X: Model Morph · Wheel=Tone · Shift/Ctrl=fine · Alt/Mid/Dbl=reset · Right-click=menu"; break;
            case ToyId::ToyBoxRack:    msg = "DUB MATRIX XY PAD  ·  X: Macro · Y: Recycle · Wheel=Recycle · Click bottom strip to focus slot · Right-click=reset"; break;
            case ToyId::AlterKid:      msg = "PITCH × FORMANT HUD  ·  Drag X: Formant · Y: Pitch · Wheel=Drive · Shift/Ctrl=fine · Alt/Mid/Dbl=reset · Right-click=menu"; break;
            case ToyId::PrismGrain:    msg = "STEREO GRAIN CLOUD  ·  Drag X: Delay · Y: Pitch · Wheel=Recycle · Shift/Ctrl=fine · Alt/Mid/Dbl=reset · Right-click=menu"; break;
            default:                   msg = juce::String(meta_.name).toUpperCase() + " DISPLAY  ·  Drag X/Y · Wheel=secondary param · Shift/Ctrl=fine · Alt/Mid/Dbl=reset · Right-click=menu"; break;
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
        g.setColour(strokeCol.withAlpha(0.16f));
        g.fillPath(fill);
        strokePhosphorPath(g, curve, strokeCol, 2.1f);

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
        const bool hasPd = meta_.params.size() > 11;
        const float predelayMs = hasPd ? readP(9, 0.0f) : 0.0f;
        const bool pdSync = hasPd && readP(10) >= 0.5f;
        const int pdDiv = hasPd ? juce::jlimit(0, dsp::kNumPreDelayDivisions - 1, static_cast<int>(std::round(readP(11)))) : 0;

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
                                teal.withAlpha(0.03f), pa.getX(), baseY, false);
        g.setGradientFill(fg);
        g.fillPath(fill);
        strokePhosphorPath(g, env, freeze ? amber : teal, 2.2f);

        // Pre-delay / Tempo Sync badge
        if (pdSync) {
            const double bpm = getBpmFn ? getBpmFn() : 120.0;
            const float ms = dsp::preDelayDivisionToMs(pdDiv, bpm);
            drawBadgeChip(g, pa,
                          compact_ ? ("SYNC " + juce::String(dsp::preDelayDivisionLabel(pdDiv)))
                                   : ("SYNC " + juce::String(dsp::preDelayDivisionLabel(pdDiv)) + " · " + juce::String(static_cast<int>(std::round(ms))) + " ms"),
                          juce::Colour(0xFF3E9B8F), true);
        } else if (predelayMs > 0.5f && !compact_) {
            drawBadgeChip(g, pa, "PRE-DLY " + juce::String(static_cast<int>(std::round(predelayMs))) + " ms",
                          amber, true);
        }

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
            g.drawText("CHOP +18 dB", graph.reduced(6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft);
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

        strokePhosphorPath(g, curve, accent_, 2.2f);

        // Live harmonic excursion dot
        const float ex = juce::jlimit(-1.0f, 1.0f, juce::jmax(meters_.inPeakL, meters_.inPeakR));
        const float ey = std::tanh(ex * gain);
        g.setColour(accent_.withAlpha(0.35f));
        g.fillEllipse(graph.getCentreX() + ex * graph.getWidth() * 0.5f - 7.0f,
                      graph.getCentreY() - ey * graph.getHeight() * 0.45f - 7.0f, 14.0f, 14.0f);
        g.setColour(juce::Colour(0xFFFFE6B0));
        g.fillEllipse(graph.getCentreX() + ex * graph.getWidth() * 0.5f - 3.6f,
                      graph.getCentreY() - ey * graph.getHeight() * 0.45f - 3.6f, 7.2f, 7.2f);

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
                g.setColour(juce::Colour(0xFF141619));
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
            drawBadgeChip(g, pa, "FREEZE HOLD", juce::Colour(0xFFE5A93B), true);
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
            drawBadgeChip(g, pa, "IN: " + juce::String(kNotes[nIdx]) + juce::String(oct) + " " + (ct >= 0 ? "+" : "") + juce::String(ct) + " ct", accent_, true);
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
            drawBadgeChip(g, pa, "CORR " + juce::String(corr, 2), cCol, true);
        }
    }

    void paintPlateDecay(juce::Graphics& g, juce::Rectangle<float> pa) const {
        const bool isUltra = (toyId_ == ToyId::UltraPlate);
        const bool gold = (isUltra && static_cast<int>(std::round(readP(0))) == 1)
                       || (!isUltra && readP(4) >= 0.5f);
        const auto tint = gold ? juce::Colour(0xFFD1B36A) : accent_;

        const int syncIdx = isUltra ? 14 : 6;
        const int divParamIdx = isUltra ? 15 : 7;
        const bool hasSync = static_cast<int>(meta_.params.size()) > divParamIdx;
        const bool pdSync = hasSync && readP(syncIdx) >= 0.5f;
        const int pdDiv = hasSync ? juce::jlimit(0, dsp::kNumPreDelayDivisions - 1, static_cast<int>(std::round(readP(divParamIdx)))) : 0;

        juce::Path p;
        const float baseY = pa.getBottom() - 8.0f;
        const float h = pa.getHeight() - 18.0f;
        for (int i = 0; i < kVizCurveSize; ++i) {
            const float x = pa.getX() + (static_cast<float>(i) / static_cast<float>(kVizCurveSize - 1)) * pa.getWidth();
            const float y = baseY - juce::jlimit(0.0f, 1.0f, meters_.vizCurve[static_cast<size_t>(i)]) * h;
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        juce::Path f(p); f.lineTo(pa.getRight(), baseY); f.lineTo(pa.getX(), baseY); f.closeSubPath();
        g.setColour(tint.withAlpha(0.20f));
        g.fillPath(f);
        strokePhosphorPath(g, p, tint, 2.2f);

        const int decIdx = isUltra ? 2 : 0;
        const int pdIdx = isUltra ? 3 : 5;
        float handleXVal = readP(pdIdx);
        if (pdSync) {
            const double bpm = getBpmFn ? getBpmFn() : 120.0;
            const float syncMs = dsp::preDelayDivisionToMs(pdDiv, bpm);
            if (isUltra) handleXVal = syncMs;
            drawBadgeChip(g, pa,
                          compact_ ? ("SYNC " + juce::String(dsp::preDelayDivisionLabel(pdDiv)))
                                   : ("SYNC " + juce::String(dsp::preDelayDivisionLabel(pdDiv)) + " · " + juce::String(static_cast<int>(std::round(syncMs))) + " ms"),
                          juce::Colour(0xFF3E9B8F), true);
        }

        drawHandle(g, {pa.getX() + paramToNorm(handleXVal, meta_.params[static_cast<size_t>(pdIdx)]) * pa.getWidth(),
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
        strokePhosphorPath(g, p, accent_, 2.2f);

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
    bool dragMoved_ = false;
    bool gestureActive_ = false;
    bool modResetCandidate_ = false;
    bool middleDown_ = false;
    float wheelAcc_ = 0.0f;
    juce::Point<float> lastDragPos_;
};

} // namespace toys::plugin
