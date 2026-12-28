#include "ToysLookAndFeel.h"

#include <cmath>

namespace toys::plugin {

namespace {

inline uint32_t hashU32(uint32_t x) noexcept {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

inline void drawPanelBevelAndVignette(juce::Graphics& g, juce::Rectangle<float> bounds,
                                      juce::Colour accent, float radius, bool showPinstripe) {
    // Subtle 315 deg overhead tungsten corner sheen & lower-right vignette
    juce::ColourGradient sheen(juce::Colour(0xFFFFF8E8).withAlpha(0.055f),
                               bounds.getX(), bounds.getY(),
                               juce::Colours::black.withAlpha(0.20f),
                               bounds.getRight(), bounds.getBottom(), false);
    g.setGradientFill(sheen);
    g.fillRoundedRectangle(bounds, radius);

    // Outer dark bevel
    g.setColour(juce::Colours::black.withAlpha(0.72f));
    g.drawRoundedRectangle(bounds, radius, 1.3f);

    // Upper-left warm specular rim
    const auto inner = bounds.reduced(1.1f);
    const float ir = juce::jmax(1.0f, radius - 1.0f);
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.11f));
    g.drawRoundedRectangle(inner, ir, 0.9f);

    if (showPinstripe) {
        g.setColour(accent.withAlpha(0.62f));
        g.fillRoundedRectangle(bounds.getX() + 18.0f, bounds.getY() + 1.8f,
                               juce::jmax(16.0f, bounds.getWidth() - 36.0f), 2.2f, 1.1f);
    }
}

inline juce::Colour colourFromProp(const juce::var& v, juce::Colour fallback) noexcept {
    if (v.isInt() || v.isInt64()) {
        const uint32_t raw = static_cast<uint32_t>(v.operator juce::int64());
        return juce::Colour((raw & 0xFF000000u) == 0u ? (0xFF000000u | raw) : raw);
    }
    if (v.isString()) {
        const auto s = v.toString().trimCharactersAtStart("#");
        if (s.length() == 6 || s.length() == 8) {
            return juce::Colour::fromString(s.length() == 6 ? ("FF" + s) : s);
        }
    }
    return fallback;
}

inline float deterministicJitter(int idx) noexcept {
    const uint32_t h = hashU32(static_cast<uint32_t>(idx) * 2654435761u + 97u);
    return static_cast<float>(h & 0xFFFFu) / 65535.0f;
}

} // namespace

ToysLookAndFeel::ToysLookAndFeel(uint32_t accentHex)
    : accent_(juce::Colour(0xFF000000u | accentHex)) {
    setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xFF131416));
    setColour(juce::Label::textColourId, juce::Colour(0xFFECE6D8));
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xFF121315));
    setColour(juce::ComboBox::textColourId, juce::Colour(0xFFECE6D8));
    setColour(juce::ComboBox::outlineColourId, juce::Colour(0xFF3E4248));
    setColour(juce::ComboBox::arrowColourId, juce::Colour(0xFFC4BCAE));
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xFF1A1C1F));
    setColour(juce::PopupMenu::textColourId, juce::Colour(0xFFECE6D8));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent_.withAlpha(0.82f));
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour(0xFF121212));
    setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF23262A));
    setColour(juce::TextButton::buttonOnColourId, accent_.withAlpha(0.86f));
    setColour(juce::TextButton::textColourOffId, juce::Colour(0xFFE4DDD0));
    setColour(juce::TextButton::textColourOnId, juce::Colour(0xFF141312));
    setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xFF151618));
    setColour(juce::TooltipWindow::textColourId, juce::Colour(0xFFECE6D8));
    setColour(juce::TooltipWindow::outlineColourId, accent_.withAlpha(0.55f));
}

void ToysLookAndFeel::setAccentColour(uint32_t accentHex) noexcept {
    accent_ = juce::Colour(0xFF000000u | accentHex);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent_.withAlpha(0.82f));
    setColour(juce::TextButton::buttonOnColourId, accent_.withAlpha(0.86f));
    setColour(juce::TooltipWindow::outlineColourId, accent_.withAlpha(0.55f));
}

juce::Image ToysLookAndFeel::getWrinkleNoiseTile() {
    static juce::Image tile = [] {
        constexpr int S = 96;
        juce::Image img(juce::Image::ARGB, S, S, true);
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const uint32_t h1 = hashU32(static_cast<uint32_t>(x + y * 131));
                const uint32_t h2 = hashU32(static_cast<uint32_t>((x >> 1) + (y >> 1) * 197 + 17));
                const float n = 0.6f * (static_cast<float>(h1 & 255u) / 255.0f)
                              + 0.4f * (static_cast<float>(h2 & 255u) / 255.0f);
                const uint8_t lum = n > 0.5f ? 255 : 0;
                const uint8_t alpha = static_cast<uint8_t>(std::fabs(n - 0.5f) * 34.0f);
                bd.setPixelColour(x, y, juce::Colour::fromRGBA(lum, lum, lum, alpha));
            }
        }
        return img;
    }();
    return tile;
}

juce::Image ToysLookAndFeel::getHammerDimpleTile() {
    static juce::Image tile = [] {
        constexpr int S = 96;
        juce::Image img(juce::Image::ARGB, S, S, true);
        juce::Graphics tg(img);
        for (int i = 0; i < 64; ++i) {
            const float cx = deterministicJitter(i * 3 + 1) * S;
            const float cy = deterministicJitter(i * 3 + 2) * S;
            const float r = 6.0f + deterministicJitter(i * 3 + 3) * 9.0f;
            juce::ColourGradient dimp(juce::Colour(0xFFFFF8E8).withAlpha(0.055f), cx - r * 0.3f, cy - r * 0.3f,
                                      juce::Colours::black.withAlpha(0.09f), cx + r * 0.5f, cy + r * 0.5f, true);
            tg.setGradientFill(dimp);
            tg.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
        }
        return img;
    }();
    return tile;
}

juce::Image ToysLookAndFeel::getStippleTile() {
    static juce::Image tile = [] {
        constexpr int S = 64;
        juce::Image img(juce::Image::ARGB, S, S, true);
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const uint32_t h = hashU32(static_cast<uint32_t>(x * 37 + y * 911));
                const float n = static_cast<float>(h & 255u) / 255.0f;
                const uint8_t lum = n > 0.52f ? 255 : 0;
                const uint8_t alpha = static_cast<uint8_t>(std::fabs(n - 0.5f) * 18.0f);
                bd.setPixelColour(x, y, juce::Colour::fromRGBA(lum, lum, lum, alpha));
            }
        }
        return img;
    }();
    return tile;
}

void ToysLookAndFeel::drawBrushedPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                       juce::Colour topCol, juce::Colour botCol,
                                       juce::Colour accent, float radius) {
    drawBrushedFaceplate(g, bounds, topCol, botCol, accent, radius, true);
}

void ToysLookAndFeel::drawBrushedFaceplate(juce::Graphics& g, juce::Rectangle<float> bounds,
                                           juce::Colour topCol, juce::Colour botCol,
                                           juce::Colour accent, float radius, bool showPinstripe) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    juce::ColourGradient grad(topCol, bounds.getX(), bounds.getY(),
                              botCol, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    // Fine horizontal brushed striations
    const int y0 = static_cast<int>(bounds.getY());
    const int y1 = static_cast<int>(bounds.getBottom());
    for (int y = y0; y < y1; y += 2) {
        const float j = deterministicJitter(y);
        if (j > 0.45f) {
            g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.015f + (j - 0.45f) * 0.04f));
        } else {
            g.setColour(juce::Colours::black.withAlpha(0.025f + (0.45f - j) * 0.04f));
        }
        g.drawHorizontalLine(y, bounds.getX(), bounds.getRight());
    }

    drawPanelBevelAndVignette(g, bounds, accent, radius, showPinstripe);
}

void ToysLookAndFeel::drawWrinklePanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                       juce::Colour baseCol, juce::Colour accent, float radius) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    juce::ColourGradient grad(baseCol.brighter(0.08f), bounds.getX(), bounds.getY(),
                              baseCol.darker(0.24f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    const auto& tile = getWrinkleNoiseTile();
    g.setTiledImageFill(tile, static_cast<int>(bounds.getX()), static_cast<int>(bounds.getY()), 0.85f);
    g.fillRect(bounds);

    drawPanelBevelAndVignette(g, bounds, accent, radius, true);
}

void ToysLookAndFeel::drawOlivePanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                     juce::Colour baseCol, juce::Colour accent, float radius) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    juce::ColourGradient grad(baseCol.brighter(0.10f), bounds.getX(), bounds.getY(),
                              baseCol.darker(0.26f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    const auto& tile = getHammerDimpleTile();
    g.setTiledImageFill(tile, static_cast<int>(bounds.getX()), static_cast<int>(bounds.getY()), 0.9f);
    g.fillRect(bounds);

    // Subtle olive-brass warmth glaze
    g.setColour(juce::Colour(0xFFC8A652).withAlpha(0.03f));
    g.fillRect(bounds);

    drawPanelBevelAndVignette(g, bounds, accent, radius, true);
}

void ToysLookAndFeel::drawBroadcastPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                         juce::Colour baseCol, juce::Colour accent, float radius) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    juce::ColourGradient grad(baseCol.brighter(0.11f), bounds.getX(), bounds.getY(),
                              baseCol.darker(0.20f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    const auto& tile = getStippleTile();
    g.setTiledImageFill(tile, static_cast<int>(bounds.getX()), static_cast<int>(bounds.getY()), 0.65f);
    g.fillRect(bounds);

    // Subtle DIN technical hairline trim
    g.setColour(juce::Colour(0xFFECE6D8).withAlpha(0.18f));
    g.drawHorizontalLine(static_cast<int>(bounds.getY() + 6.0f), bounds.getX() + 12.0f, bounds.getRight() - 12.0f);

    drawPanelBevelAndVignette(g, bounds, accent, radius, true);
}

void ToysLookAndFeel::drawWalnutRail(juce::Graphics& g, juce::Rectangle<float> bounds, bool leftSide) {
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(bounds.toNearestInt());

    const float x0 = leftSide ? bounds.getX() : bounds.getRight();
    const float x1 = leftSide ? bounds.getRight() : bounds.getX();
    juce::ColourGradient base(juce::Colour(0xFF4A3121), x0, bounds.getY(),
                              juce::Colour(0xFF29190F), x1, bounds.getY(), false);
    base.addColour(0.38, juce::Colour(0xFF3E281A));
    base.addColour(0.75, juce::Colour(0xFF322014));
    g.setGradientFill(base);
    g.fillRect(bounds);

    // Vertical oiled walnut grain veins
    const int w = static_cast<int>(bounds.getWidth());
    for (int i = 0; i < w; i += 2) {
        const float j = deterministicJitter(i * 11 + (leftSide ? 7 : 31));
        const float gx = bounds.getX() + static_cast<float>(i);
        if (j > 0.62f) {
            g.setColour(juce::Colour(0xFF6B462D).withAlpha(0.16f * (j - 0.5f) * 2.0f));
            g.fillRect(gx, bounds.getY(), 1.4f, bounds.getHeight());
        } else if (j < 0.35f) {
            g.setColour(juce::Colour(0xFF1A0E07).withAlpha(0.24f));
            g.fillRect(gx, bounds.getY(), 1.2f, bounds.getHeight());
        }
    }

    // Oil sheen band along outer chamfer
    const float sheenX = leftSide ? bounds.getX() + 3.0f : bounds.getRight() - 6.0f;
    g.setColour(juce::Colour(0xFFFFE7C8).withAlpha(0.08f));
    g.fillRect(sheenX, bounds.getY(), 3.0f, bounds.getHeight());

    // Inner contact shadow against steel rack rail
    const float shadowX = leftSide ? bounds.getRight() - 5.0f : bounds.getX();
    juce::ColourGradient cs(juce::Colours::black.withAlpha(leftSide ? 0.0f : 0.65f), shadowX, bounds.getY(),
                            juce::Colours::black.withAlpha(leftSide ? 0.65f : 0.0f), shadowX + 5.0f, bounds.getY(), false);
    g.setGradientFill(cs);
    g.fillRect(shadowX, bounds.getY(), 5.0f, bounds.getHeight());

    // Crisp outer rim
    g.setColour(juce::Colours::black.withAlpha(0.7f));
    g.drawRect(bounds, 1.0f);
}

void ToysLookAndFeel::drawAnodizedRail(juce::Graphics& g, juce::Rectangle<float> bounds,
                                       bool leftSide, float holeStepPx) {
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(bounds.toNearestInt());

    juce::ColourGradient grad(juce::Colour(0xFF282B30), bounds.getX(), bounds.getY(),
                              juce::Colour(0xFF1C1E22), bounds.getRight(), bounds.getY(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    // Subtle vertical brush streaks
    for (float x = bounds.getX() + 1.0f; x < bounds.getRight(); x += 2.0f) {
        const float j = deterministicJitter(static_cast<int>(x * 3.0f));
        g.setColour((j > 0.5f ? juce::Colour(0xFFFFF8E8) : juce::Colours::black).withAlpha(0.035f));
        g.drawVerticalLine(static_cast<int>(x), bounds.getY(), bounds.getBottom());
    }

    // Repeating EIA-310 oval cage-nut slots
    const float cx = bounds.getCentreX();
    const float holeW = juce::jmin(9.0f, bounds.getWidth() * 0.48f);
    const float holeH = 5.4f;
    for (float y = bounds.getY() + 16.0f; y < bounds.getBottom() - 10.0f; y += juce::jmax(20.0f, holeStepPx)) {
        const auto hr = juce::Rectangle<float>(cx - holeW * 0.5f, y - holeH * 0.5f, holeW, holeH);
        g.setColour(juce::Colour(0xFF08090B));
        g.fillRoundedRectangle(hr, holeH * 0.45f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.11f));
        g.drawHorizontalLine(static_cast<int>(hr.getBottom() + 0.5f), hr.getX() + 1.0f, hr.getRight() - 1.0f);
    }

    // Inner chamfer edge lip
    const float lipX = leftSide ? bounds.getRight() - 1.2f : bounds.getX() + 0.2f;
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.14f));
    g.drawVerticalLine(static_cast<int>(lipX), bounds.getY(), bounds.getBottom());
    g.setColour(juce::Colours::black.withAlpha(0.75f));
    g.drawRect(bounds, 0.8f);
}

void ToysLookAndFeel::drawRackScrew(juce::Graphics& g, juce::Point<float> centre,
                                    float radius, float slotAngleRad) {
    // Black nylon shoulder washer
    const float washR = radius * 1.22f;
    g.setColour(juce::Colour(0xFF101113));
    g.fillEllipse(centre.x - washR, centre.y - washR, washR * 2.0f, washR * 2.0f);

    // 315 deg cast shadow
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillEllipse(centre.x - radius + 0.9f, centre.y - radius + 1.2f, radius * 2.0f, radius * 2.0f);

    // Pan-head steel gradient
    juce::ColourGradient head(juce::Colour(0xFFBFC4CA), centre.x - radius * 0.45f, centre.y - radius * 0.45f,
                              juce::Colour(0xFF45494F), centre.x + radius * 0.65f, centre.y + radius * 0.65f, true);
    g.setGradientFill(head);
    g.fillEllipse(centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.drawEllipse(centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 0.7f);

    // Rotated Phillips / slotted recess
    juce::Path slot;
    const float slLen = radius * 1.32f;
    const float slW = juce::jmax(1.2f, radius * 0.24f);
    slot.addRoundedRectangle(-slLen * 0.5f, -slW * 0.5f, slLen, slW, 0.5f);
    slot.addRoundedRectangle(-slW * 0.5f, -slLen * 0.40f, slW, slLen * 0.80f, 0.5f);
    slot.applyTransform(juce::AffineTransform::rotation(slotAngleRad).translated(centre.x, centre.y));
    g.setColour(juce::Colour(0xFF1C1E21));
    g.fillPath(slot);

    // Catchlight glint
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.32f));
    g.fillEllipse(centre.x - radius * 0.52f, centre.y - radius * 0.52f, radius * 0.36f, radius * 0.28f);
}

void ToysLookAndFeel::drawVentedBlankPlate(juce::Graphics& g, juce::Rectangle<float> bounds,
                                           bool showDropHint, bool dragHover) {
    if (bounds.getHeight() < 16.0f || bounds.getWidth() < 40.0f) return;

    drawBrushedFaceplate(g, bounds, juce::Colour(0xFF1C1E22), juce::Colour(0xFF141619),
                         dragHover ? juce::Colour(0xFFD48C38) : juce::Colour(0xFF2E3137), 4.0f, dragHover);

    // Louver ventilation slots
    const float padX = juce::jmin(36.0f, bounds.getWidth() * 0.06f);
    const float slotAreaX = bounds.getX() + padX;
    const float slotAreaW = bounds.getWidth() - padX * 2.0f;
    if (slotAreaW > 60.0f) {
        const float colW = 34.0f;
        const float colGap = 10.0f;
        const int numCols = juce::jmax(1, static_cast<int>((slotAreaW + colGap) / (colW + colGap)));
        const float usedW = static_cast<float>(numCols) * colW + static_cast<float>(numCols - 1) * colGap;
        const float startX = bounds.getCentreX() - usedW * 0.5f;

        for (float y = bounds.getY() + 14.0f; y < bounds.getBottom() - 12.0f; y += 11.0f) {
            for (int c = 0; c < numCols; ++c) {
                const float sx = startX + static_cast<float>(c) * (colW + colGap);
                g.setColour(juce::Colour(0xFF07080A));
                g.fillRoundedRectangle(sx, y, colW, 3.6f, 1.5f);
                g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.055f));
                g.drawHorizontalLine(static_cast<int>(y + 4.1f), sx + 1.0f, sx + colW - 1.0f);
            }
        }
    }

    // Corner mounting screws
    const float sr = 4.6f;
    const float ox = 11.0f;
    drawRackScrew(g, {bounds.getX() + ox, bounds.getY() + 12.0f}, sr, 0.35f);
    drawRackScrew(g, {bounds.getRight() - ox, bounds.getY() + 12.0f}, sr, -0.55f);
    if (bounds.getHeight() > 48.0f) {
        drawRackScrew(g, {bounds.getX() + ox, bounds.getBottom() - 12.0f}, sr, 1.05f);
        drawRackScrew(g, {bounds.getRight() - ox, bounds.getBottom() - 12.0f}, sr, -0.2f);
    }

    if (showDropHint || dragHover) {
        const auto plaque = bounds.withSizeKeepingCentre(juce::jmin(260.0f, bounds.getWidth() - 60.0f), 26.0f);
        g.setColour(dragHover ? juce::Colour(0xFF2B2114) : juce::Colour(0xFF1A1814));
        g.fillRoundedRectangle(plaque, 3.0f);
        g.setColour(dragHover ? juce::Colour(0xFFD48C38) : juce::Colour(0xFF8C7348).withAlpha(0.65f));
        g.drawRoundedRectangle(plaque, 3.0f, 1.0f);
        g.setColour(dragHover ? juce::Colour(0xFFF5E6C4) : juce::Colour(0xFFCBB68E).withAlpha(0.85f));
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawText(dragHover ? "RELEASE TO MOUNT MODULE" : "DROP MODULE HERE  //  USE + ADD TOY",
                   plaque.toNearestInt(), juce::Justification::centred);
    }
}

void ToysLookAndFeel::drawJewelLamp(juce::Graphics& g, juce::Rectangle<float> bounds,
                                    juce::Colour tint, bool lit, float intensity) {
    const auto c = bounds.getCentre();
    const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    if (r < 3.0f) return;

    const float clamped = juce::jlimit(0.0f, 1.25f, intensity);

    // Subtle soft faceplate bloom when lit
    if (lit && clamped > 0.05f) {
        juce::ColourGradient bloom(tint.withAlpha(0.32f * juce::jmin(1.0f, clamped)), c.x, c.y,
                                   tint.withAlpha(0.0f), c.x + r * 1.65f, c.y + r * 1.65f, true);
        g.setGradientFill(bloom);
        g.fillEllipse(c.x - r * 1.65f, c.y - r * 1.65f, r * 3.3f, r * 3.3f);
    }

    // Chrome knurled outer collar
    juce::ColourGradient bezel(juce::Colour(0xFFD5DAE0), c.x - r * 0.45f, c.y - r * 0.45f,
                               juce::Colour(0xFF3E4248), c.x + r * 0.6f, c.y + r * 0.6f, true);
    g.setGradientFill(bezel);
    g.fillEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f);

    // Inner dark socket recess
    const float socketR = r * 0.78f;
    g.setColour(juce::Colour(0xFF0C0A08));
    g.fillEllipse(c.x - socketR, c.y - socketR, socketR * 2.0f, socketR * 2.0f);

    // Cut-glass jewel dome
    const float domeR = r * 0.68f;
    const juce::Colour coreCol = lit ? tint.interpolatedWith(juce::Colour(0xFFFFF2CF), 0.58f * juce::jmin(1.0f, clamped))
                                     : tint.darker(0.76f);
    const juce::Colour edgeCol = lit ? tint.darker(0.28f) : tint.darker(1.4f);
    juce::ColourGradient dome(coreCol, c.x - domeR * 0.12f, c.y - domeR * 0.12f,
                              edgeCol, c.x + domeR, c.y + domeR, true);
    g.setGradientFill(dome);
    g.fillEllipse(c.x - domeR, c.y - domeR, domeR * 2.0f, domeR * 2.0f);

    // Faceted 8-sided cut lines
    g.setColour(juce::Colours::white.withAlpha(lit ? 0.22f : 0.08f));
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 8.0f);
        g.drawLine(c.x + std::cos(a) * domeR * 0.32f, c.y + std::sin(a) * domeR * 0.32f,
                   c.x + std::cos(a) * domeR, c.y + std::sin(a) * domeR, 0.55f);
    }

    // 10:30 specular glass crescent
    g.setColour(juce::Colours::white.withAlpha(lit ? 0.68f : 0.28f));
    g.fillEllipse(c.x - domeR * 0.52f, c.y - domeR * 0.52f, domeR * 0.42f, domeR * 0.28f);
}

void ToysLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float startAngle, float endAngle,
                                       juce::Slider& slider) {
    const auto rawBounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(2.0f);
    const float radius = juce::jmax(10.0f, juce::jmin(rawBounds.getWidth(), rawBounds.getHeight()) * 0.5f);
    const auto centre = rawBounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    const auto& props = slider.getProperties();
    const juce::String style = props.contains("knobStyle") ? props["knobStyle"].toString() : juce::String("collet");
    const bool bipolar = props.contains("bipolar") && static_cast<bool>(props["bipolar"]);
    const bool warnHigh = props.contains("warnHigh") && static_cast<bool>(props["warnHigh"]);
    const float modDelta = props.contains("modDelta") ? static_cast<float>(props["modDelta"]) : 0.0f;
    const bool isMini = (style == "mini") || (radius < 19.0f);

    const auto knobAccent = !slider.findColour(juce::Slider::rotarySliderFillColourId).isTransparent()
                                ? slider.findColour(juce::Slider::rotarySliderFillColourId)
                                : accent_;
    const auto capColour = colourFromProp(props["knobCapColour"],
                                          style == "chickenhead" ? juce::Colour(0xFFA8322D) : juce::Colour(0xFF282B30));

    // 1. Graduated tick scale (painted on faceplate, never rotates)
    const float tickOuter = radius - 0.8f;
    const float trackR = radius - (isMini ? 3.5f : 5.2f);
    if (!isMini && radius >= 22.0f) {
        const int numTicks = bipolar ? 13 : 11;
        for (int i = 0; i < numTicks; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(numTicks - 1);
            const float ta = startAngle + t * (endAngle - startAngle);
            const bool isCenter = bipolar && (i == numTicks / 2);
            const bool isEnd = (i == 0 || i == numTicks - 1);
            const float tLen = isCenter ? 4.4f : (isEnd ? 3.5f : 2.3f);
            const float r0 = tickOuter - tLen;
            const float r1 = tickOuter;
            const float sa = std::sin(ta);
            const float ca = -std::cos(ta);
            juce::Colour tc = juce::Colour(0xFFE6E0D2).withAlpha(isCenter ? 0.88f : (isEnd ? 0.68f : 0.36f));
            if (warnHigh && t >= 0.80f) tc = juce::Colour(0xFFCC3333).withAlpha(0.9f);
            g.setColour(tc);
            g.drawLine(centre.x + sa * r0, centre.y + ca * r0,
                       centre.x + sa * r1, centre.y + ca * r1,
                       isCenter ? 1.5f : 1.0f);
        }
    }

    // 2. Recessed dark halo track
    const float strokeW = isMini ? 2.6f : 3.2f;
    {
        juce::Path bgArc;
        bgArc.addCentredArc(centre.x, centre.y, trackR, trackR, 0.0f, startAngle, endAngle, true);
        g.setColour(juce::Colour(0xFF0A0B0D));
        g.strokePath(bgArc, juce::PathStrokeType(strokeW + 1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 3. Active value arc (bipolar originates at 12 o'clock = 0 rad)
    const float centerAngle = 0.0f;
    if (bipolar) {
        if (std::fabs(angle - centerAngle) > 0.02f) {
            const float a0 = juce::jmin(centerAngle, angle);
            const float a1 = juce::jmax(centerAngle, angle);
            juce::Path valArc;
            valArc.addCentredArc(centre.x, centre.y, trackR, trackR, 0.0f, a0, a1, true);
            g.setColour(knobAccent);
            g.strokePath(valArc, juce::PathStrokeType(strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        // Subtle 12-o'clock dot when centered
        g.setColour(juce::Colour(0xFFECE6D8).withAlpha(0.75f));
        g.fillEllipse(centre.x - 1.5f, centre.y - trackR - 1.5f, 3.0f, 3.0f);
    } else if (sliderPos > 0.005f) {
        juce::Path valArc;
        valArc.addCentredArc(centre.x, centre.y, trackR, trackR, 0.0f, startAngle, angle, true);
        g.setColour(knobAccent);
        g.strokePath(valArc, juce::PathStrokeType(strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 4. Optional outer live modulation excursion ring (FabFilter Saturn 2 feel)
    if (std::fabs(modDelta) > 0.008f && !isMini) {
        const float modPos = juce::jlimit(0.0f, 1.0f, sliderPos + modDelta);
        const float modAngle = startAngle + modPos * (endAngle - startAngle);
        const float modR = trackR + 3.2f;
        juce::Path modArc;
        modArc.addCentredArc(centre.x, centre.y, modR, modR, 0.0f,
                             juce::jmin(angle, modAngle), juce::jmax(angle, modAngle), true);
        g.setColour(juce::Colour(0xFFE3B44C).withAlpha(0.85f));
        g.strokePath(modArc, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 5. Recessed collar shadow under physical body
    const float bodyR = juce::jmax(6.5f, trackR - (isMini ? 3.2f : 4.2f));
    const float shadowDx = bodyR * 0.14f;
    const float shadowDy = bodyR * 0.22f;
    g.setColour(juce::Colours::black.withAlpha(0.58f));
    g.fillEllipse(centre.x - bodyR + shadowDx, centre.y - bodyR + shadowDy, bodyR * 2.0f, bodyR * 2.0f);

    if (style == "bakelite" && !isMini) {
        // Daka-Ware skirted phenolic Bakelite
        juce::ColourGradient skirt(juce::Colour(0xFF282A2E), centre.x - bodyR * 0.5f, centre.y - bodyR * 0.5f,
                                   juce::Colour(0xFF0E0F11), centre.x + bodyR * 0.6f, centre.y + bodyR * 0.6f, true);
        g.setGradientFill(skirt);
        g.fillEllipse(centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        // Brushed skirt trim rim
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.16f));
        g.drawEllipse(centre.x - bodyR + 0.6f, centre.y - bodyR + 0.6f, (bodyR - 0.6f) * 2.0f, (bodyR - 0.6f) * 2.0f, 0.9f);

        // Fluted phenolic barrel
        const float barrelR = bodyR * 0.74f;
        const int scallops = 16;
        for (int i = 0; i < scallops; ++i) {
            const float a = angle + static_cast<float>(i) * (juce::MathConstants<float>::twoPi / static_cast<float>(scallops));
            const float rx = centre.x + std::sin(a) * barrelR;
            const float ry = centre.y - std::cos(a) * barrelR;
            g.setColour(juce::Colour(0xFF121315));
            g.fillEllipse(rx - 1.8f, ry - 1.8f, 3.6f, 3.6f);
        }
        juce::ColourGradient barrel(juce::Colour(0xFF34373D), centre.x - barrelR * 0.4f, centre.y - barrelR * 0.5f,
                                    juce::Colour(0xFF141517), centre.x + barrelR * 0.6f, centre.y + barrelR * 0.6f, true);
        g.setGradientFill(barrel);
        g.fillEllipse(centre.x - barrelR, centre.y - barrelR, barrelR * 2.0f, barrelR * 2.0f);

        // Spun aluminum or custom color-coded top cap
        const float capR = bodyR * 0.52f;
        const auto cTop = props.contains("knobCapColour") ? capColour.brighter(0.28f) : juce::Colour(0xFFAEB2B6);
        const auto cBot = props.contains("knobCapColour") ? capColour.darker(0.32f) : juce::Colour(0xFF4E5258);
        juce::ColourGradient cap(cTop, centre.x - capR * 0.4f, centre.y - capR * 0.4f,
                                 cBot, centre.x + capR * 0.6f, centre.y + capR * 0.6f, true);
        g.setGradientFill(cap);
        g.fillEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

        // Engraved ivory pointer line running from cap to skirt edge
        juce::Path ptr;
        ptr.addRoundedRectangle(-1.35f, -bodyR + 1.8f, 2.7f, bodyR * 0.72f, 1.0f);
        ptr.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(juce::Colour(0xFFF0EADF));
        g.fillPath(ptr);
    } else if (style == "fluted" && !isMini) {
        // Siemens / Sitral W295b broadcast fluted cylinder
        g.setColour(juce::Colour(0xFF16181A));
        g.fillEllipse(centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        const int ribs = 14;
        for (int i = 0; i < ribs; ++i) {
            const float a = angle + static_cast<float>(i) * (juce::MathConstants<float>::twoPi / static_cast<float>(ribs));
            const float lx = centre.x + std::sin(a) * (bodyR - 1.2f);
            const float ly = centre.y - std::cos(a) * (bodyR - 1.2f);
            g.setColour(i % 2 == 0 ? juce::Colour(0xFF3A3F45) : juce::Colour(0xFF1B1E22));
            g.drawLine(centre.x + std::sin(a) * bodyR * 0.56f, centre.y - std::cos(a) * bodyR * 0.56f,
                       lx, ly, 2.0f);
        }

        // Color-coded recessed plastic broadcast cap
        const float capR = bodyR * 0.64f;
        juce::ColourGradient cap(capColour.brighter(0.24f), centre.x - capR * 0.4f, centre.y - capR * 0.4f,
                                 capColour.darker(0.35f), centre.x + capR * 0.6f, centre.y + capR * 0.6f, true);
        g.setGradientFill(cap);
        g.fillEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.drawEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

        // Cream triangular index wedge
        juce::Path tri;
        tri.addTriangle(-2.6f, -capR + 3.0f, 2.6f, -capR + 3.0f, 0.0f, -bodyR + 0.8f);
        tri.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(juce::Colour(0xFFF0EADF));
        g.fillPath(tri);
    } else if (style == "chickenhead" && !isMini) {
        // Circular base flange
        const float flangeR = bodyR * 0.86f;
        g.setColour(juce::Colour(0xFF16181A));
        g.fillEllipse(centre.x - flangeR, centre.y - flangeR, flangeR * 2.0f, flangeR * 2.0f);

        // Tapered concave beak silhouette
        juce::Path beak;
        beak.startNewSubPath(0.0f, -bodyR * 1.04f);
        beak.quadraticTo(bodyR * 0.28f, -bodyR * 0.25f, bodyR * 0.42f, bodyR * 0.48f);
        beak.quadraticTo(0.0f, bodyR * 0.72f, -bodyR * 0.42f, bodyR * 0.48f);
        beak.quadraticTo(-bodyR * 0.28f, -bodyR * 0.25f, 0.0f, -bodyR * 1.04f);
        beak.closeSubPath();

        // Screen-space cast shadow rotated silhouette
        juce::Path beakShadow(beak);
        beakShadow.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x + 2.0f, centre.y + 3.0f));
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillPath(beakShadow);

        beak.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        juce::ColourGradient bGrad(capColour.brighter(0.32f), centre.x - bodyR * 0.35f, centre.y - bodyR * 0.4f,
                                   capColour.darker(0.38f), centre.x + bodyR * 0.5f, centre.y + bodyR * 0.5f, true);
        g.setGradientFill(bGrad);
        g.fillPath(beak);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.22f));
        g.strokePath(beak, juce::PathStrokeType(0.9f));

        // Tip stripe + center brass screw dot
        juce::Path tip;
        tip.addRoundedRectangle(-1.2f, -bodyR * 0.96f, 2.4f, bodyR * 0.52f, 0.9f);
        tip.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        const bool lightCap = capColour.getPerceivedBrightness() > 0.62f;
        g.setColour(lightCap ? juce::Colour(0xFF1A1C1F) : juce::Colour(0xFFF2EEE6));
        g.fillPath(tip);

        g.setColour(juce::Colour(0xFFC4A04E));
        g.fillEllipse(centre.x - 2.6f, centre.y - 2.6f, 5.2f, 5.2f);
    } else {
        // Machined brushed-aluminum collet (and compact mini rack knob)
        juce::ColourGradient collet(juce::Colour(0xFF565B63), centre.x - bodyR * 0.45f, centre.y - bodyR * 0.50f,
                                    juce::Colour(0xFF1D1F24), centre.x + bodyR * 0.6f, centre.y + bodyR * 0.6f, true);
        g.setGradientFill(collet);
        g.fillEllipse(centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        // Inner turned aluminum face
        const float innerR = bodyR * 0.78f;
        juce::ColourGradient face(juce::Colour(0xFF3E424A), centre.x + innerR * 0.3f, centre.y + innerR * 0.3f,
                                  juce::Colour(0xFF23262C), centre.x - innerR * 0.4f, centre.y - innerR * 0.4f, true);
        g.setGradientFill(face);
        g.fillEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f);

        // Subtle outer knurl ticks
        if (!isMini) {
            g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.10f));
            for (int i = 0; i < 24; ++i) {
                const float a = angle + static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 24.0f);
                g.drawLine(centre.x + std::sin(a) * (bodyR - 2.2f), centre.y - std::cos(a) * (bodyR - 2.2f),
                           centre.x + std::sin(a) * bodyR, centre.y - std::cos(a) * bodyR, 0.7f);
            }
        }

        // Specular rim highlight
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.18f));
        g.drawEllipse(centre.x - bodyR + 0.4f, centre.y - bodyR + 0.4f, (bodyR - 0.4f) * 2.0f, (bodyR - 0.4f) * 2.0f, 0.85f);

        // Anodized pointer slot + ivory dot
        juce::Path pointer;
        const float pW = isMini ? 2.0f : 2.6f;
        const float pLen = bodyR * (isMini ? 0.65f : 0.62f);
        pointer.addRoundedRectangle(-pW * 0.5f, -bodyR + 1.8f, pW, pLen, 1.0f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(isMini ? juce::Colour(0xFFF2EEE6) : knobAccent.interpolatedWith(juce::Colour(0xFFF5F0E6), 0.58f));
        g.fillPath(pointer);
    }

    // Focus / hover subtle accessibility ring
    if (slider.hasKeyboardFocus(true)) {
        g.setColour(juce::Colour(0xFFECE6D8).withAlpha(0.75f));
        g.drawEllipse(centre.x - radius + 0.5f, centre.y - radius + 0.5f, (radius - 0.5f) * 2.0f, (radius - 0.5f) * 2.0f, 1.2f);
    }
}

void ToysLookAndFeel::drawIlluminatedCap(juce::Graphics& g, juce::Rectangle<float> bounds,
                                         const juce::String& text, juce::Colour baseTint,
                                         bool on, bool highlighted, bool down, bool isPunish) const {
    const auto well = bounds.reduced(1.5f);
    g.setColour(juce::Colour(0xFF0A0B0D));
    g.fillRoundedRectangle(well, 3.5f);

    auto cap = well.reduced(2.2f);
    if (on || down) cap.translate(0.0f, 1.4f);

    // Optional soft spill inside bezel when lit
    if (on) {
        g.setColour(baseTint.withAlpha(isPunish ? 0.42f : 0.28f));
        g.fillRoundedRectangle(well.expanded(1.0f), 4.5f);
    } else {
        // Raised skirt shadow
        g.setColour(juce::Colours::black.withAlpha(0.8f));
        g.fillRoundedRectangle(cap.translated(0.0f, 2.0f), 2.5f);
    }

    if (on) {
        const juce::Colour core = isPunish ? juce::Colour(0xFFFFE0B0)
                                           : baseTint.interpolatedWith(juce::Colour(0xFFFFF4DC), 0.65f);
        const juce::Colour mid = isPunish ? juce::Colour(0xFFE84A2A) : baseTint;
        const juce::Colour edge = isPunish ? juce::Colour(0xFF8F1E14) : baseTint.darker(0.55f);
        juce::ColourGradient bloom(core, cap.getCentreX(), cap.getCentreY(),
                                   edge, cap.getRight(), cap.getBottom(), true);
        bloom.addColour(0.45, mid);
        g.setGradientFill(bloom);
    } else {
        const auto offTop = baseTint.darker(highlighted ? 0.85f : 1.15f);
        const auto offBot = baseTint.darker(1.75f);
        juce::ColourGradient unlit(offTop, cap.getX(), cap.getY(),
                                   offBot, cap.getX(), cap.getBottom(), false);
        g.setGradientFill(unlit);
    }
    g.fillRoundedRectangle(cap, 2.5f);

    // Cap upper specular bevel
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(on ? 0.45f : 0.16f));
    g.drawRoundedRectangle(cap.reduced(0.5f), 2.2f, 0.9f);

    g.setColour(on ? juce::Colour(0xFF1A0F0A) : juce::Colour(0xFFE6E0D2).withAlpha(0.76f));
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.drawFittedText(text.toUpperCase(), cap.reduced(3.0f, 1.0f).toNearestInt(),
                     juce::Justification::centred, 1, 0.78f);
}

void ToysLookAndFeel::drawBatToggle(juce::Graphics& g, juce::Rectangle<float> bounds,
                                    const juce::String& text, bool on, bool highlighted) const {
    const float swW = 24.0f;
    const auto swRect = bounds.withWidth(swW).withSizeKeepingCentre(swW, juce::jmin(26.0f, bounds.getHeight()));
    const auto c = swRect.getCentre();

    // Hex mounting nut
    juce::Path hex;
    const float hr = 7.2f;
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * (juce::MathConstants<float>::pi / 3.0f);
        const float px = c.x + std::cos(a) * hr;
        const float py = c.y + std::sin(a) * hr;
        if (i == 0) hex.startNewSubPath(px, py);
        else hex.lineTo(px, py);
    }
    hex.closeSubPath();
    juce::ColourGradient nutGrad(juce::Colour(0xFFD0D5DC), c.x - 4.0f, c.y - 4.0f,
                                 juce::Colour(0xFF565C64), c.x + 5.0f, c.y + 5.0f, true);
    g.setGradientFill(nutGrad);
    g.fillPath(hex);
    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.strokePath(hex, juce::PathStrokeType(0.8f));

    // Threaded bushing recess
    g.setColour(juce::Colour(0xFF0E1012));
    g.fillEllipse(c.x - 3.6f, c.y - 3.6f, 7.2f, 7.2f);

    // Chrome bat-handle shaft pivoting up (ON) or down (OFF)
    const float tipY = on ? c.y - 9.5f : c.y + 9.5f;
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.drawLine(c.x + 1.2f, c.y + 1.2f, c.x + 2.4f, tipY + 1.5f, 3.8f);

    juce::ColourGradient bat(juce::Colour(0xFFE8ECEF), c.x - 2.0f, juce::jmin(c.y, tipY),
                             juce::Colour(0xFF626870), c.x + 2.5f, juce::jmax(c.y, tipY), false);
    g.setGradientFill(bat);
    juce::Path lever;
    lever.startNewSubPath(c.x - 1.5f, c.y);
    lever.lineTo(c.x - 2.6f, tipY);
    lever.lineTo(c.x + 2.6f, tipY);
    lever.lineTo(c.x + 1.5f, c.y);
    lever.closeSubPath();
    g.fillPath(lever);
    g.fillEllipse(c.x - 2.7f, tipY - 2.2f, 5.4f, 4.4f);

    // Tiny pilot LED + label
    const float ledX = swRect.getRight() + 5.0f;
    drawJewelLamp(g, {ledX, c.y - 4.0f, 8.0f, 8.0f}, accent_, on, on ? 0.95f : 0.0f);

    g.setColour(on ? juce::Colour(0xFFF5EFE3) : (highlighted ? juce::Colour(0xFFECE6D8) : juce::Colour(0xFFCFC8BA)));
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.drawFittedText(text.toUpperCase(),
                     bounds.withTrimmedLeft(swW + 16.0f).withTrimmedRight(2.0f).toNearestInt(),
                     juce::Justification::centredLeft, 1, 0.78f);
}

void ToysLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& btn,
                                       bool highlighted, bool down) {
    const auto bounds = btn.getLocalBounds().toFloat().reduced(1.5f);
    const bool on = btn.getToggleState();
    const auto& props = btn.getProperties();
    const juce::String swStyle = props.contains("switchStyle") ? props["switchStyle"].toString() : juce::String("toggle");

    if (swStyle == "punish") {
        drawIlluminatedCap(g, bounds, btn.getButtonText(), juce::Colour(0xFFD93E28), on, highlighted, down, true);
        return;
    }
    if (swStyle == "pushbutton") {
        const auto tint = colourFromProp(props["switchColour"], accent_);
        drawIlluminatedCap(g, bounds, btn.getButtonText(), tint, on, highlighted, down, false);
        return;
    }
    if (swStyle == "toggle") {
        drawBatToggle(g, bounds, btn.getButtonText(), on, highlighted);
        return;
    }

    drawIlluminatedCap(g, bounds, btn.getButtonText(), accent_, on, highlighted, down, false);
}

void ToysLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                                   int, int, int, int, juce::ComboBox& box) {
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(r, 3.5f);
    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(r, 3.5f, 1.0f);
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.06f));
    g.drawHorizontalLine(1, r.getX() + 2.0f, r.getRight() - 2.0f);

    juce::Path arrow;
    const float cx = static_cast<float>(width) - 12.0f;
    const float cy = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(cx - 3.8f, cy - 1.8f, cx + 3.8f, cy - 1.8f, cx, cy + 2.8f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId));
    g.fillPath(arrow);
}

void ToysLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& btn,
                                           const juce::Colour& bg, bool highlighted, bool down) {
    const auto& props = btn.getProperties();
    const juce::String swStyle = props.contains("switchStyle") ? props["switchStyle"].toString() : juce::String();
    const auto r = btn.getLocalBounds().toFloat().reduced(0.8f);

    if (swStyle == "punish" || swStyle == "pushbutton") {
        const auto tint = colourFromProp(props["switchColour"], swStyle == "punish" ? juce::Colour(0xFFD93E28) : accent_);
        drawIlluminatedCap(g, r, juce::String(), tint, btn.getToggleState(), highlighted, down, swStyle == "punish");
        return;
    }

    auto c = btn.getToggleState() ? bg : juce::Colour(0xFF23262A);
    if (!btn.getToggleState() && bg.getPerceivedBrightness() > 0.1f) c = bg;
    if (down) c = c.darker(0.24f);
    else if (highlighted) c = c.brighter(0.14f);

    g.setColour(c);
    g.fillRoundedRectangle(r, 3.5f);
    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.drawRoundedRectangle(r, 3.5f, 1.0f);
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(btn.getToggleState() ? 0.25f : 0.09f));
    g.drawHorizontalLine(static_cast<int>(r.getY() + 1.0f), r.getX() + 2.0f, r.getRight() - 2.0f);
}

void ToysLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& btn,
                                     bool /*highlighted*/, bool /*down*/) {
    const auto& props = btn.getProperties();
    const juce::String swStyle = props.contains("switchStyle") ? props["switchStyle"].toString() : juce::String();
    if (swStyle == "punish" || swStyle == "pushbutton") {
        const bool on = btn.getToggleState();
        g.setColour(on ? juce::Colour(0xFF1A0F0A) : juce::Colour(0xFFE6E0D2).withAlpha(0.84f));
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawFittedText(btn.getButtonText().toUpperCase(),
                         btn.getLocalBounds().reduced(3, 1),
                         juce::Justification::centred, 1, 0.78f);
        return;
    }
    juce::LookAndFeel_V4::drawButtonText(g, btn, false, false);
}

void ToysLookAndFeel::drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y,
                                    int width, int height, bool isVertical,
                                    int thumbStartPosition, int thumbSize,
                                    bool isMouseOver, bool isMouseDown) {
    g.setColour(juce::Colour(0xFF0E1012));
    g.fillRect(x, y, width, height);
    if (thumbSize <= 0) return;

    auto thumb = isVertical
                     ? juce::Rectangle<float>(static_cast<float>(x + 2), static_cast<float>(thumbStartPosition),
                                              static_cast<float>(width - 4), static_cast<float>(thumbSize))
                     : juce::Rectangle<float>(static_cast<float>(thumbStartPosition), static_cast<float>(y + 2),
                                              static_cast<float>(thumbSize), static_cast<float>(height - 4));
    const auto col = isMouseDown ? accent_ : (isMouseOver ? juce::Colour(0xFF565B63) : juce::Colour(0xFF393D44));
    g.setColour(col);
    g.fillRoundedRectangle(thumb, 3.0f);
}

void ToysLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) {
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(juce::Colour(0xFF141518));
    g.fillRoundedRectangle(r, 3.5f);
    g.setColour(accent_.withAlpha(0.65f));
    g.drawRoundedRectangle(r, 3.5f, 1.0f);
    g.setColour(juce::Colour(0xFFECE6D8));
    g.setFont(juce::FontOptions(11.0f));
    g.drawFittedText(text, r.reduced(6.0f, 3.0f).toNearestInt(), juce::Justification::centredLeft, 3);
}

} // namespace toys::plugin
