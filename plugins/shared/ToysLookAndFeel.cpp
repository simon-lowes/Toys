#include "ToysLookAndFeel.h"
#include <ToysUiAssets.h>

#include <cmath>
#include <vector>

namespace toys::plugin {

namespace {

inline juce::Image cachedAsset(const void* data, int size) {
    if (data == nullptr || size <= 0) return {};
    return juce::ImageCache::getFromMemory(data, size);
}

inline void drawTiledTexture(juce::Graphics& g, juce::Rectangle<float> bounds,
                             const void* data, int size, float alpha = 1.0f) {
    const auto img = cachedAsset(data, size);
    if (!img.isValid()) return;
    g.setTiledImageFill(img, static_cast<int>(bounds.getX()), static_cast<int>(bounds.getY()), alpha);
    g.fillRect(bounds);
}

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
    // 315 deg overhead tungsten key-light sheen & lower-right depth vignette
    juce::ColourGradient sheen(juce::Colour(0xFFFFF8E8).withAlpha(0.075f),
                               bounds.getX(), bounds.getY(),
                               juce::Colours::black.withAlpha(0.26f),
                               bounds.getRight(), bounds.getBottom(), false);
    sheen.addColour(0.45, juce::Colours::transparentBlack);
    g.setGradientFill(sheen);
    g.fillRoundedRectangle(bounds, radius);

    // Soft overhead horizontal reflection band across upper third
    juce::ColourGradient band(juce::Colour(0xFFFFF8E8).withAlpha(0.0f), bounds.getX(), bounds.getY(),
                              juce::Colour(0xFFFFF8E8).withAlpha(0.0f), bounds.getX(), bounds.getY() + bounds.getHeight() * 0.42f, false);
    band.addColour(0.22, juce::Colour(0xFFFFF8E8).withAlpha(0.045f));
    band.addColour(0.55, juce::Colour(0xFFFFF8E8).withAlpha(0.015f));
    g.setGradientFill(band);
    g.fillRoundedRectangle(bounds, radius);

    // Chamfered double-bevel frame (outer dark groove + mid machined ridge + inner warm specular rim)
    g.setColour(juce::Colours::black.withAlpha(0.84f));
    g.drawRoundedRectangle(bounds, radius, 1.5f);

    const auto midBevel = bounds.reduced(1.2f);
    const float mr = juce::jmax(1.0f, radius - 1.0f);
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.14f));
    g.drawRoundedRectangle(midBevel, mr, 0.9f);

    const auto innerBevel = bounds.reduced(2.4f);
    const float ir = juce::jmax(1.0f, radius - 2.0f);
    g.setColour(juce::Colours::black.withAlpha(0.42f));
    g.drawRoundedRectangle(innerBevel, ir, 0.8f);

    if (showPinstripe) {
        const float px = bounds.getX() + 20.0f;
        const float pw = juce::jmax(16.0f, bounds.getWidth() - 40.0f);
        juce::ColourGradient pin(accent.withAlpha(0.0f), px, bounds.getY(),
                                 accent.withAlpha(0.0f), px + pw, bounds.getY(), false);
        pin.addColour(0.08, accent.withAlpha(0.68f));
        pin.addColour(0.50, accent.interpolatedWith(juce::Colour(0xFFFFF2D6), 0.25f).withAlpha(0.88f));
        pin.addColour(0.92, accent.withAlpha(0.68f));
        g.setGradientFill(pin);
        g.fillRoundedRectangle(px, bounds.getY() + 2.0f, pw, 2.0f, 1.0f);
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

inline void drawAnisotropicCapSheen(juce::Graphics& g, juce::Point<float> centre,
                                    float r, float alphaScale = 1.0f) {
    // Stationary world-space 4-lobe conical brushed-metal reflection (never rotates with knob angle)
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addEllipse(centre.x - r, centre.y - r, r * 2.0f, r * 2.0f);
    g.reduceClipRegion(clip);

    constexpr int kLobes = 4;
    for (int i = 0; i < kLobes; ++i) {
        const float baseA = -0.785398f + static_cast<float>(i) * (juce::MathConstants<float>::halfPi);
        // Warm specular wedge
        const float span = 0.24f;
        juce::Path lobe;
        lobe.startNewSubPath(centre);
        lobe.lineTo(centre.x + std::cos(baseA - span) * r * 1.15f, centre.y + std::sin(baseA - span) * r * 1.15f);
        lobe.lineTo(centre.x + std::cos(baseA + span) * r * 1.15f, centre.y + std::sin(baseA + span) * r * 1.15f);
        lobe.closeSubPath();
        const float a = ((i % 2 == 0) ? 0.145f : 0.085f) * alphaScale;
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(a));
        g.fillPath(lobe);

        // Cool crevice wedge shifted by 45 deg
        const float darkA = baseA + 0.785398f;
        juce::Path shadow;
        shadow.startNewSubPath(centre);
        shadow.lineTo(centre.x + std::cos(darkA - span) * r * 1.15f, centre.y + std::sin(darkA - span) * r * 1.15f);
        shadow.lineTo(centre.x + std::cos(darkA + span) * r * 1.15f, centre.y + std::sin(darkA + span) * r * 1.15f);
        shadow.closeSubPath();
        g.setColour(juce::Colours::black.withAlpha(0.11f * alphaScale));
        g.fillPath(shadow);
    }

    // Subtle concentric lathe rings
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.045f * alphaScale));
    for (float ring = r * 0.30f; ring < r; ring += juce::jmax(2.6f, r * 0.22f)) {
        g.drawEllipse(centre.x - ring, centre.y - ring, ring * 2.0f, ring * 2.0f, 0.55f);
    }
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
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xFF17191C));
    setColour(juce::PopupMenu::textColourId, juce::Colour(0xFFECE6D8));
    setColour(juce::PopupMenu::headerTextColourId, juce::Colour(0xFFD48C38));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent_.withAlpha(0.84f));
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
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent_.withAlpha(0.84f));
    setColour(juce::TextButton::buttonOnColourId, accent_.withAlpha(0.86f));
    setColour(juce::TooltipWindow::outlineColourId, accent_.withAlpha(0.55f));
}

juce::Image ToysLookAndFeel::getWrinkleNoiseTile() {
    static juce::Image tile = [] {
        constexpr int S = 160;
        std::vector<float> height(static_cast<size_t>(S * S), 0.0f);
        auto cellHash = [](int cx, int cy, int period, uint32_t seed) noexcept -> float {
            const int wx = ((cx % period) + period) % period;
            const int wy = ((cy % period) + period) % period;
            return static_cast<float>(hashU32(static_cast<uint32_t>(wx * 73856093u ^ wy * 19349663u ^ seed)) & 0xFFFFu) / 65535.0f;
        };
        auto tileNoise = [&](int x, int y, int scale, uint32_t seed) noexcept -> float {
            const int period = S / scale;
            const int gx = x / scale;
            const int gy = y / scale;
            const float fx = static_cast<float>(x % scale) / static_cast<float>(scale);
            const float fy = static_cast<float>(y % scale) / static_cast<float>(scale);
            const float sx = fx * fx * (3.0f - 2.0f * fx);
            const float sy = fy * fy * (3.0f - 2.0f * fy);
            const float a = cellHash(gx, gy, period, seed);
            const float b = cellHash(gx + 1, gy, period, seed);
            const float c = cellHash(gx, gy + 1, period, seed);
            const float d = cellHash(gx + 1, gy + 1, period, seed);
            return (a + (b - a) * sx) + ((c + (d - c) * sx) - (a + (b - a) * sx)) * sy;
        };
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const float coarse = tileNoise(x, y, 4, 17u);
                const float med = tileNoise(x, y, 2, 97u);
                const float fine = static_cast<float>(hashU32(static_cast<uint32_t>(x + y * 251 + 41)) & 255u) / 255.0f;
                height[y * S + x] = 0.44f * coarse + 0.34f * med + 0.22f * fine;
            }
        }
        juce::Image img(juce::Image::ARGB, S, S, true);
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < S; ++y) {
            const int ym = (y - 1 + S) % S;
            const int yp = (y + 1) % S;
            for (int x = 0; x < S; ++x) {
                const int xm = (x - 1 + S) % S;
                const int xp = (x + 1) % S;
                // 315 deg directional bump shading: warm top-left rim, cool lower-right crevice
                const float dx = height[y * S + xp] - height[y * S + xm];
                const float dy = height[yp * S + x] - height[ym * S + x];
                const float shade = -(dx + dy) * 1.45f;
                if (shade > 0.0f) {
                    const uint8_t a = static_cast<uint8_t>(juce::jlimit(0.0f, 32.0f, shade * 38.0f));
                    bd.setPixelColour(x, y, juce::Colour::fromRGBA(255, 246, 228, a));
                } else {
                    const uint8_t a = static_cast<uint8_t>(juce::jlimit(0.0f, 42.0f, -shade * 46.0f));
                    bd.setPixelColour(x, y, juce::Colour::fromRGBA(8, 10, 14, a));
                }
            }
        }
        return img;
    }();
    return tile;
}

juce::Image ToysLookAndFeel::getHammerDimpleTile() {
    static juce::Image tile = [] {
        constexpr int S = 160;
        juce::Image img(juce::Image::ARGB, S, S, true);
        juce::Graphics tg(img);
        for (int i = 0; i < 128; ++i) {
            const float cx = deterministicJitter(i * 3 + 1) * S;
            const float cy = deterministicJitter(i * 3 + 2) * S;
            const float r = (i < 42)
                                ? (11.0f + deterministicJitter(i * 3 + 3) * 12.0f)
                                : (5.0f + deterministicJitter(i * 3 + 3) * 7.5f);
            // Toroidal wrap so tile edges remain completely seamless
            for (int oy = -1; oy <= 1; ++oy) {
                for (int ox = -1; ox <= 1; ++ox) {
                    const float px = cx + ox * S;
                    const float py = cy + oy * S;
                    if (px + r < 0 || px - r > S || py + r < 0 || py - r > S) continue;
                    // Recessed shadow core + lower-right warm specular crater rim
                    juce::ColourGradient dimp(juce::Colours::black.withAlpha(0.11f), px - r * 0.25f, py - r * 0.25f,
                                              juce::Colour(0xFFFFF6E2).withAlpha(0.075f), px + r * 0.55f, py + r * 0.55f, true);
                    dimp.addColour(0.70, juce::Colours::black.withAlpha(0.045f));
                    tg.setGradientFill(dimp);
                    tg.fillEllipse(px - r, py - r, r * 2.0f, r * 2.0f);

                    tg.setColour(juce::Colour(0xFFFFF6E2).withAlpha(0.04f));
                    tg.drawEllipse(px - r + 0.5f, py - r + 0.5f, (r - 0.5f) * 2.0f, (r - 0.5f) * 2.0f, 0.7f);
                }
            }
        }
        return img;
    }();
    return tile;
}

juce::Image ToysLookAndFeel::getStippleTile() {
    static juce::Image tile = [] {
        constexpr int S = 160;
        juce::Image img(juce::Image::ARGB, S, S, true);
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const uint32_t h1 = hashU32(static_cast<uint32_t>(x * 37 + y * 911));
                const uint32_t h2 = hashU32(static_cast<uint32_t>((x >> 1) * 89 + (y >> 1) * 353 + 13));
                const float n = 0.65f * (static_cast<float>(h1 & 255u) / 255.0f)
                              + 0.35f * (static_cast<float>(h2 & 255u) / 255.0f);
                if (n > 0.52f) {
                    const uint8_t alpha = static_cast<uint8_t>((n - 0.52f) * 42.0f);
                    bd.setPixelColour(x, y, juce::Colour::fromRGBA(255, 248, 232, alpha));
                } else {
                    const uint8_t alpha = static_cast<uint8_t>((0.52f - n) * 44.0f);
                    bd.setPixelColour(x, y, juce::Colour::fromRGBA(10, 12, 16, alpha));
                }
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

juce::Image ToysLookAndFeel::getVuFrameImage() {
    return cachedAsset(ToysUiAssets::vu_frame_png, ToysUiAssets::vu_frame_pngSize);
}

void ToysLookAndFeel::drawBrushedFaceplate(juce::Graphics& g, juce::Rectangle<float> bounds,
                                           juce::Colour topCol, juce::Colour botCol,
                                           juce::Colour accent, float radius, bool showPinstripe) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    drawTiledTexture(g, bounds, ToysUiAssets::tex_brushed_dark_jpg, ToysUiAssets::tex_brushed_dark_jpgSize, 1.0f);

    juce::ColourGradient grad(topCol.withAlpha(0.56f), bounds.getX(), bounds.getY(),
                              botCol.withAlpha(0.76f), bounds.getX(), bounds.getBottom(), false);
    grad.addColour(0.35, topCol.interpolatedWith(botCol, 0.25f).withAlpha(0.64f));
    g.setGradientFill(grad);
    g.fillRect(bounds);

    drawPanelBevelAndVignette(g, bounds, accent, radius, showPinstripe);
}

void ToysLookAndFeel::drawBrushedSilverPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                             juce::Colour topCol, juce::Colour botCol,
                                             juce::Colour accent, float radius) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    drawTiledTexture(g, bounds, ToysUiAssets::tex_brushed_silver_jpg, ToysUiAssets::tex_brushed_silver_jpgSize, 1.0f);

    juce::ColourGradient grad(topCol.withAlpha(0.42f), bounds.getX(), bounds.getY(),
                              botCol.withAlpha(0.58f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    drawPanelBevelAndVignette(g, bounds, accent, radius, true);
}

void ToysLookAndFeel::drawWrinklePanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                       juce::Colour baseCol, juce::Colour accent, float radius) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    drawTiledTexture(g, bounds, ToysUiAssets::tex_wrinkle_jpg, ToysUiAssets::tex_wrinkle_jpgSize, 1.0f);

    juce::ColourGradient grad(baseCol.brighter(0.10f).withAlpha(0.42f), bounds.getX(), bounds.getY(),
                              baseCol.darker(0.32f).withAlpha(0.68f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    drawPanelBevelAndVignette(g, bounds, accent, radius, true);
}

void ToysLookAndFeel::drawOlivePanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                     juce::Colour baseCol, juce::Colour accent, float radius) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    drawTiledTexture(g, bounds, ToysUiAssets::tex_hammered_olive_jpg, ToysUiAssets::tex_hammered_olive_jpgSize, 1.0f);

    juce::ColourGradient grad(baseCol.brighter(0.08f).withAlpha(0.54f), bounds.getX(), bounds.getY(),
                              baseCol.darker(0.30f).withAlpha(0.76f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    drawPanelBevelAndVignette(g, bounds, accent, radius, true);
}

void ToysLookAndFeel::drawHammertonePanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                          juce::Colour baseCol, juce::Colour accent, float radius) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    drawTiledTexture(g, bounds, ToysUiAssets::tex_hammertone_slate_jpg, ToysUiAssets::tex_hammertone_slate_jpgSize, 1.0f);

    juce::ColourGradient grad(baseCol.brighter(0.08f).withAlpha(0.48f), bounds.getX(), bounds.getY(),
                              baseCol.darker(0.28f).withAlpha(0.72f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    drawPanelBevelAndVignette(g, bounds, accent, radius, true);
}

void ToysLookAndFeel::drawPuttyPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                     juce::Colour baseCol, juce::Colour accent, float radius) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    drawTiledTexture(g, bounds, ToysUiAssets::tex_putty_bronze_jpg, ToysUiAssets::tex_putty_bronze_jpgSize, 1.0f);

    juce::ColourGradient grad(baseCol.brighter(0.10f).withAlpha(0.46f), bounds.getX(), bounds.getY(),
                              baseCol.darker(0.26f).withAlpha(0.68f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    drawPanelBevelAndVignette(g, bounds, accent, radius, true);
}

void ToysLookAndFeel::drawBroadcastPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                         juce::Colour baseCol, juce::Colour accent, float radius) {
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(bounds, radius);
    g.reduceClipRegion(clip);

    drawTiledTexture(g, bounds, ToysUiAssets::tex_brushed_silver_jpg, ToysUiAssets::tex_brushed_silver_jpgSize, 1.0f);

    juce::ColourGradient grad(baseCol.brighter(0.10f).withAlpha(0.64f), bounds.getX(), bounds.getY(),
                              baseCol.darker(0.26f).withAlpha(0.78f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(bounds);

    // Subtle DIN technical hairline double-trim rule
    g.setColour(juce::Colours::black.withAlpha(0.38f));
    g.drawHorizontalLine(static_cast<int>(bounds.getY() + 6.0f), bounds.getX() + 14.0f, bounds.getRight() - 14.0f);
    g.setColour(juce::Colour(0xFFECE6D8).withAlpha(0.20f));
    g.drawHorizontalLine(static_cast<int>(bounds.getY() + 7.0f), bounds.getX() + 14.0f, bounds.getRight() - 14.0f);

    drawPanelBevelAndVignette(g, bounds, accent, radius, true);
}

void ToysLookAndFeel::drawWalnutRail(juce::Graphics& g, juce::Rectangle<float> bounds, bool leftSide) {
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(bounds.toNearestInt());

    drawTiledTexture(g, bounds, ToysUiAssets::tex_walnut_jpg, ToysUiAssets::tex_walnut_jpgSize, 1.0f);

    const float x0 = leftSide ? bounds.getX() : bounds.getRight();
    const float x1 = leftSide ? bounds.getRight() : bounds.getX();
    juce::ColourGradient shade(juce::Colour(0xFFFFE2BA).withAlpha(0.18f), x0, bounds.getY(),
                               juce::Colour(0xFF140A04).withAlpha(0.64f), x1, bounds.getY(), false);
    shade.addColour(0.35, juce::Colour(0xFF3A2213).withAlpha(0.18f));
    g.setGradientFill(shade);
    g.fillRect(bounds);

    // Oil sheen band along outer chamfer
    const float sheenX = leftSide ? bounds.getX() + 3.0f : bounds.getRight() - 6.0f;
    g.setColour(juce::Colour(0xFFFFE7C8).withAlpha(0.10f));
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

void ToysLookAndFeel::drawRecessedWell(juce::Graphics& g, juce::Rectangle<float> bounds, float radius) {
    if (bounds.isEmpty()) return;
    // Deep recessed tray fill
    juce::ColourGradient fill(juce::Colours::black.withAlpha(0.32f), bounds.getX(), bounds.getY(),
                              juce::Colours::black.withAlpha(0.18f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(fill);
    g.fillRoundedRectangle(bounds, radius);

    // Inner top drop-shadow overhang
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(bounds, radius);
        g.reduceClipRegion(clip);
        juce::ColourGradient topSh(juce::Colours::black.withAlpha(0.45f), bounds.getX(), bounds.getY(),
                                   juce::Colours::transparentBlack, bounds.getX(), bounds.getY() + 10.0f, false);
        g.setGradientFill(topSh);
        g.fillRect(bounds.getX(), bounds.getY(), bounds.getWidth(), 10.0f);
    }

    // Outer dark cut groove + lower-right warm catchlight lip
    g.setColour(juce::Colours::black.withAlpha(0.72f));
    g.drawRoundedRectangle(bounds, radius, 1.1f);
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.10f));
    g.drawRoundedRectangle(bounds.expanded(0.9f), radius + 0.8f, 0.8f);
}

void ToysLookAndFeel::drawLockBadge(juce::Graphics& g, juce::Point<float> centre, float size) {
    const float w = size * 0.82f;
    const float h = size * 0.66f;
    const auto body = juce::Rectangle<float>(centre.x - w * 0.5f, centre.y - h * 0.25f, w, h);

    // Subtle dark recessed backing disk for instant readability over any texture
    const float br = size * 0.78f;
    g.setColour(juce::Colour(0xFF0A0B0D).withAlpha(0.88f));
    g.fillEllipse(centre.x - br, centre.y - br, br * 2.0f, br * 2.0f);
    g.setColour(juce::Colour(0xFFD4A24B).withAlpha(0.55f));
    g.drawEllipse(centre.x - br, centre.y - br, br * 2.0f, br * 2.0f, 0.7f);

    // Brass shackle arch
    const float sr = w * 0.30f;
    juce::Path shackle;
    shackle.addCentredArc(centre.x, body.getY() + 0.6f, sr, sr, 0.0f,
                          -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
    g.setColour(juce::Colour(0xFFE6C275));
    g.strokePath(shackle, juce::PathStrokeType(juce::jmax(1.0f, size * 0.14f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Machined brass body
    juce::ColourGradient brass(juce::Colour(0xFFF2D288), body.getX(), body.getY(),
                               juce::Colour(0xFF9C722B), body.getRight(), body.getBottom(), false);
    g.setGradientFill(brass);
    g.fillRoundedRectangle(body, 1.3f);

    // Tiny dark keyhole dot
    g.setColour(juce::Colour(0xFF1A1308));
    g.fillEllipse(centre.x - size * 0.09f, body.getCentreY() - size * 0.10f, size * 0.18f, size * 0.18f);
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
    const bool isLocked = props.contains("locked") && static_cast<bool>(props["locked"]);
    const float modDelta = props.contains("modDelta") ? static_cast<float>(props["modDelta"]) : 0.0f;
    const bool isMini = (style == "mini") || (radius < 19.0f);
    const bool hoveredOrDragging = slider.isMouseOverOrDragging() || slider.isMouseButtonDown();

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
            juce::Colour tc = juce::Colour(0xFFE6E0D2).withAlpha(isCenter ? 0.90f : (isEnd ? 0.72f : 0.38f));
            if (warnHigh && t >= 0.80f) tc = juce::Colour(0xFFD94A38).withAlpha(0.92f);
            g.setColour(tc);
            g.drawLine(centre.x + sa * r0, centre.y + ca * r0,
                       centre.x + sa * r1, centre.y + ca * r1,
                       isCenter ? 1.5f : 1.0f);
        }
    }

    // Hover / drag luminous halo ring
    if (hoveredOrDragging) {
        const float haloR = trackR + (isMini ? 1.4f : 2.4f);
        g.setColour(knobAccent.withAlpha(slider.isMouseButtonDown() ? 0.36f : 0.20f));
        g.drawEllipse(centre.x - haloR, centre.y - haloR, haloR * 2.0f, haloR * 2.0f, isMini ? 1.6f : 2.4f);
    }

    // 2. Recessed dark halo track
    const float strokeW = isMini ? 2.5f : 3.2f;
    {
        juce::Path bgArc;
        bgArc.addCentredArc(centre.x, centre.y, trackR, trackR, 0.0f, startAngle, endAngle, true);
        g.setColour(juce::Colour(0xFF090A0C));
        g.strokePath(bgArc, juce::PathStrokeType(strokeW + 1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.06f));
        g.strokePath(bgArc, juce::PathStrokeType(0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 3. Active value arc with wide phosphor halo, bright core, and endpoint pip
    auto strokeGlowingArc = [&](float a0, float a1) {
        juce::Path valArc;
        valArc.addCentredArc(centre.x, centre.y, trackR, trackR, 0.0f, a0, a1, true);
        g.setColour(knobAccent.withAlpha(0.24f));
        g.strokePath(valArc, juce::PathStrokeType(strokeW + 4.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(knobAccent);
        g.strokePath(valArc, juce::PathStrokeType(strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(knobAccent.interpolatedWith(juce::Colour(0xFFFFF6E2), 0.55f).withAlpha(0.75f));
        g.strokePath(valArc, juce::PathStrokeType(juce::jmax(0.8f, strokeW * 0.34f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // Endpoint phosphor pip
        const float px = centre.x + std::sin(angle) * trackR;
        const float py = centre.y - std::cos(angle) * trackR;
        g.setColour(knobAccent.withAlpha(0.38f));
        g.fillEllipse(px - 3.6f, py - 3.6f, 7.2f, 7.2f);
        g.setColour(juce::Colour(0xFFFFF6E2).withAlpha(0.92f));
        g.fillEllipse(px - 1.5f, py - 1.5f, 3.0f, 3.0f);
    };

    const float centerAngle = 0.0f;
    if (bipolar) {
        if (std::fabs(angle - centerAngle) > 0.02f) {
            strokeGlowingArc(juce::jmin(centerAngle, angle), juce::jmax(centerAngle, angle));
        }
        g.setColour(juce::Colour(0xFFECE6D8).withAlpha(0.82f));
        g.fillEllipse(centre.x - 1.6f, centre.y - trackR - 1.6f, 3.2f, 3.2f);
    } else if (sliderPos > 0.005f) {
        strokeGlowingArc(startAngle, angle);
    }

    // 4. Optional outer live modulation excursion ring
    if (std::fabs(modDelta) > 0.008f && !isMini) {
        const float modPos = juce::jlimit(0.0f, 1.0f, sliderPos + modDelta);
        const float modAngle = startAngle + modPos * (endAngle - startAngle);
        const float modR = trackR + 3.2f;
        juce::Path modArc;
        modArc.addCentredArc(centre.x, centre.y, modR, modR, 0.0f,
                             juce::jmin(angle, modAngle), juce::jmax(angle, modAngle), true);
        g.setColour(juce::Colour(0xFFE3B44C).withAlpha(0.88f));
        g.strokePath(modArc, juce::PathStrokeType(1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 5. Recessed metallic potentiometer bushing + 3D raytraced knob strip (procedural fallback)
    const float bodyR = juce::jmax(6.5f, trackR - (isMini ? 3.2f : 4.2f));
    const float bushR = bodyR + (isMini ? 1.2f : 1.9f);
    g.setColour(juce::Colour(0xFF0A0B0D).withAlpha(0.92f));
    g.fillEllipse(centre.x - bushR, centre.y - bushR, bushR * 2.0f, bushR * 2.0f);
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.11f));
    g.drawEllipse(centre.x - bushR, centre.y - bushR, bushR * 2.0f, bushR * 2.0f, 0.8f);

    const void* stripData = ToysUiAssets::knob_collet_png;
    int stripSize = ToysUiAssets::knob_collet_pngSize;
    if (style == "bakelite" && !isMini) {
        stripData = ToysUiAssets::knob_bakelite_png;
        stripSize = ToysUiAssets::knob_bakelite_pngSize;
    } else if (style == "fluted" && !isMini) {
        stripData = ToysUiAssets::knob_fluted_png;
        stripSize = ToysUiAssets::knob_fluted_pngSize;
    } else if (style == "chickenhead" && !isMini) {
        stripData = ToysUiAssets::knob_chickenhead_png;
        stripSize = ToysUiAssets::knob_chickenhead_pngSize;
    }

    const auto knobStrip = cachedAsset(stripData, stripSize);
    bool drew3dKnob = false;
    if (knobStrip.isValid() && knobStrip.getWidth() >= 84 * 49 && knobStrip.getHeight() >= 84) {
        const int frame = juce::jlimit(0, 48, static_cast<int>(std::round(sliderPos * 48.0f)));
        const int cellW = knobStrip.getWidth() / 49;
        const int cellH = knobStrip.getHeight();
        const float spriteR = trackR * 1.06f;
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(knobStrip,
                    static_cast<int>(std::round(centre.x - spriteR)),
                    static_cast<int>(std::round(centre.y - spriteR)),
                    static_cast<int>(std::round(spriteR * 2.0f)),
                    static_cast<int>(std::round(spriteR * 2.0f)),
                    frame * cellW, 0, cellW, cellH);

        // Preserve color-coded EQ / Gremlin cap differentiation
        if (props.contains("knobCapColour") && style != "chickenhead") {
            const float capTintR = bodyR * (style == "bakelite" ? 0.50f : 0.62f);
            g.setColour(capColour.withAlpha(0.28f));
            g.fillEllipse(centre.x - capTintR, centre.y - capTintR, capTintR * 2.0f, capTintR * 2.0f);
        }
        drew3dKnob = true;
    }

    if (!drew3dKnob) {
        for (int i = 3; i >= 1; --i) {
            const float f = static_cast<float>(i);
            const float sr = bodyR + f * (isMini ? 0.5f : 0.9f);
            const float dx = bodyR * (0.045f * f);
            const float dy = bodyR * (0.075f * f);
            g.setColour(juce::Colours::black.withAlpha(0.20f + (3 - i) * 0.12f));
            g.fillEllipse(centre.x - sr + dx, centre.y - sr + dy, sr * 2.0f, sr * 2.0f);
        }
    }

    if (!drew3dKnob && style == "bakelite" && !isMini) {
        // Daka-Ware skirted phenolic Bakelite
        juce::ColourGradient skirt(juce::Colour(0xFF2D3035), centre.x - bodyR * 0.5f, centre.y - bodyR * 0.5f,
                                   juce::Colour(0xFF0C0D0F), centre.x + bodyR * 0.65f, centre.y + bodyR * 0.65f, true);
        g.setGradientFill(skirt);
        g.fillEllipse(centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        // Brushed skirt trim rim
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.18f));
        g.drawEllipse(centre.x - bodyR + 0.6f, centre.y - bodyR + 0.6f, (bodyR - 0.6f) * 2.0f, (bodyR - 0.6f) * 2.0f, 0.9f);

        // Fluted phenolic barrel
        const float barrelR = bodyR * 0.74f;
        const int scallops = 16;
        for (int i = 0; i < scallops; ++i) {
            const float a = angle + static_cast<float>(i) * (juce::MathConstants<float>::twoPi / static_cast<float>(scallops));
            const float rx = centre.x + std::sin(a) * barrelR;
            const float ry = centre.y - std::cos(a) * barrelR;
            g.setColour(juce::Colour(0xFF101113));
            g.fillEllipse(rx - 1.9f, ry - 1.9f, 3.8f, 3.8f);
        }
        juce::ColourGradient barrel(juce::Colour(0xFF393D44), centre.x - barrelR * 0.45f, centre.y - barrelR * 0.5f,
                                    juce::Colour(0xFF121315), centre.x + barrelR * 0.6f, centre.y + barrelR * 0.6f, true);
        g.setGradientFill(barrel);
        g.fillEllipse(centre.x - barrelR, centre.y - barrelR, barrelR * 2.0f, barrelR * 2.0f);

        // Spun aluminum or custom color-coded top cap
        const float capR = bodyR * 0.52f;
        const auto cTop = props.contains("knobCapColour") ? capColour.brighter(0.30f) : juce::Colour(0xFFBCC0C4);
        const auto cBot = props.contains("knobCapColour") ? capColour.darker(0.34f) : juce::Colour(0xFF4C5056);
        juce::ColourGradient cap(cTop, centre.x - capR * 0.4f, centre.y - capR * 0.4f,
                                 cBot, centre.x + capR * 0.6f, centre.y + capR * 0.6f, true);
        g.setGradientFill(cap);
        g.fillEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

        // Stationary world-space 4-lobe conical anisotropic reflection on metallic cap
        drawAnisotropicCapSheen(g, centre, capR, props.contains("knobCapColour") ? 0.65f : 1.05f);

        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.24f));
        g.drawEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f, 0.8f);

        // Engraved ivory pointer line running from cap to skirt edge
        juce::Path ptr;
        ptr.addRoundedRectangle(-1.35f, -bodyR + 1.8f, 2.7f, bodyR * 0.72f, 1.0f);
        ptr.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.strokePath(ptr, juce::PathStrokeType(1.4f));
        g.setColour(juce::Colour(0xFFF3ECE0));
        g.fillPath(ptr);
    } else if (!drew3dKnob && style == "fluted" && !isMini) {
        // Fluted broadcast cylinder knob
        g.setColour(juce::Colour(0xFF141619));
        g.fillEllipse(centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        const int ribs = 14;
        for (int i = 0; i < ribs; ++i) {
            const float a = angle + static_cast<float>(i) * (juce::MathConstants<float>::twoPi / static_cast<float>(ribs));
            const float lx = centre.x + std::sin(a) * (bodyR - 1.1f);
            const float ly = centre.y - std::cos(a) * (bodyR - 1.1f);
            g.setColour(i % 2 == 0 ? juce::Colour(0xFF42474E) : juce::Colour(0xFF1B1E22));
            g.drawLine(centre.x + std::sin(a) * bodyR * 0.54f, centre.y - std::cos(a) * bodyR * 0.54f,
                       lx, ly, 2.2f);
        }

        // Color-coded recessed broadcast cap
        const float capR = bodyR * 0.64f;
        juce::ColourGradient cap(capColour.brighter(0.28f), centre.x - capR * 0.4f, centre.y - capR * 0.4f,
                                 capColour.darker(0.36f), centre.x + capR * 0.6f, centre.y + capR * 0.6f, true);
        g.setGradientFill(cap);
        g.fillEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

        // Stationary world-space 4-lobe conical anisotropic reflection
        drawAnisotropicCapSheen(g, centre, capR, 0.85f);

        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.drawEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

        // Cream triangular index wedge
        juce::Path tri;
        tri.addTriangle(-2.6f, -capR + 3.0f, 2.6f, -capR + 3.0f, 0.0f, -bodyR + 0.8f);
        tri.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.strokePath(tri, juce::PathStrokeType(1.1f));
        g.setColour(juce::Colour(0xFFF3ECE0));
        g.fillPath(tri);
    } else if (!drew3dKnob && style == "chickenhead" && !isMini) {
        // Circular base flange
        const float flangeR = bodyR * 0.86f;
        g.setColour(juce::Colour(0xFF141619));
        g.fillEllipse(centre.x - flangeR, centre.y - flangeR, flangeR * 2.0f, flangeR * 2.0f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.10f));
        g.drawEllipse(centre.x - flangeR, centre.y - flangeR, flangeR * 2.0f, flangeR * 2.0f, 0.8f);

        // Tapered concave beak silhouette
        juce::Path beak;
        beak.startNewSubPath(0.0f, -bodyR * 1.04f);
        beak.quadraticTo(bodyR * 0.28f, -bodyR * 0.25f, bodyR * 0.42f, bodyR * 0.48f);
        beak.quadraticTo(0.0f, bodyR * 0.72f, -bodyR * 0.42f, bodyR * 0.48f);
        beak.quadraticTo(-bodyR * 0.28f, -bodyR * 0.25f, 0.0f, -bodyR * 1.04f);
        beak.closeSubPath();

        juce::Path beakShadow(beak);
        beakShadow.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x + 2.0f, centre.y + 3.0f));
        g.setColour(juce::Colours::black.withAlpha(0.58f));
        g.fillPath(beakShadow);

        beak.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        juce::ColourGradient bGrad(capColour.brighter(0.34f), centre.x - bodyR * 0.35f, centre.y - bodyR * 0.4f,
                                   capColour.darker(0.40f), centre.x + bodyR * 0.5f, centre.y + bodyR * 0.5f, true);
        g.setGradientFill(bGrad);
        g.fillPath(beak);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.24f));
        g.strokePath(beak, juce::PathStrokeType(0.9f));

        // Tip stripe + center brass screw dot
        juce::Path tip;
        tip.addRoundedRectangle(-1.2f, -bodyR * 0.96f, 2.4f, bodyR * 0.52f, 0.9f);
        tip.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        const bool lightCap = capColour.getPerceivedBrightness() > 0.62f;
        g.setColour(lightCap ? juce::Colour(0xFF1A1C1F) : juce::Colour(0xFFF2EEE6));
        g.fillPath(tip);

        g.setColour(juce::Colour(0xFF0E0F11));
        g.fillEllipse(centre.x - 3.2f, centre.y - 3.2f, 6.4f, 6.4f);
        g.setColour(juce::Colour(0xFFCFA852));
        g.fillEllipse(centre.x - 2.4f, centre.y - 2.4f, 4.8f, 4.8f);
    } else if (!drew3dKnob) {
        // Machined brushed-aluminum collet (and compact mini rack knob)
        juce::ColourGradient collet(juce::Colour(0xFF60666E), centre.x - bodyR * 0.45f, centre.y - bodyR * 0.50f,
                                    juce::Colour(0xFF1A1C21), centre.x + bodyR * 0.6f, centre.y + bodyR * 0.6f, true);
        g.setGradientFill(collet);
        g.fillEllipse(centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        // Subtle outer knurl ticks spinning underneath the overhead reflection
        if (!isMini) {
            for (int i = 0; i < 24; ++i) {
                const float a = angle + static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 24.0f);
                g.setColour(i % 2 == 0 ? juce::Colour(0xFFFFF8E8).withAlpha(0.14f) : juce::Colours::black.withAlpha(0.26f));
                g.drawLine(centre.x + std::sin(a) * (bodyR - 2.6f), centre.y - std::cos(a) * (bodyR - 2.6f),
                           centre.x + std::sin(a) * bodyR, centre.y - std::cos(a) * bodyR, 0.8f);
            }
        }

        // Inner turned aluminum face
        const float innerR = bodyR * 0.78f;
        juce::ColourGradient face(juce::Colour(0xFF474C55), centre.x + innerR * 0.3f, centre.y + innerR * 0.3f,
                                  juce::Colour(0xFF23262C), centre.x - innerR * 0.4f, centre.y - innerR * 0.4f, true);
        g.setGradientFill(face);
        g.fillEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f);

        // Stationary world-space 4-lobe conical anisotropic reflection
        drawAnisotropicCapSheen(g, centre, innerR, isMini ? 0.75f : 1.0f);

        // Specular bevel rims
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.22f));
        g.drawEllipse(centre.x - bodyR + 0.4f, centre.y - bodyR + 0.4f, (bodyR - 0.4f) * 2.0f, (bodyR - 0.4f) * 2.0f, 0.85f);
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.drawEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f, 0.7f);

        // Anodized pointer slot + ivory glow tip
        juce::Path pointer;
        const float pW = isMini ? 2.0f : 2.6f;
        const float pLen = bodyR * (isMini ? 0.65f : 0.62f);
        pointer.addRoundedRectangle(-pW * 0.5f, -bodyR + 1.8f, pW, pLen, 1.0f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.strokePath(pointer, juce::PathStrokeType(1.0f));
        g.setColour(isMini ? juce::Colour(0xFFF2EEE6) : knobAccent.interpolatedWith(juce::Colour(0xFFF5F0E6), 0.60f));
        g.fillPath(pointer);
    }

    // Focus accessibility ring
    if (slider.hasKeyboardFocus(true)) {
        g.setColour(juce::Colour(0xFFECE6D8).withAlpha(0.75f));
        g.drawEllipse(centre.x - radius + 0.5f, centre.y - radius + 0.5f, (radius - 0.5f) * 2.0f, (radius - 0.5f) * 2.0f, 1.2f);
    }

    // Engraved mini brass padlock badge when parameter is locked across presets
    if (isLocked) {
        drawLockBadge(g, {centre.x + radius * 0.70f, centre.y + radius * 0.66f}, isMini ? 7.5f : 9.5f);
    }
}

void ToysLookAndFeel::drawIlluminatedCap(juce::Graphics& g, juce::Rectangle<float> bounds,
                                         const juce::String& text, juce::Colour baseTint,
                                         bool on, bool highlighted, bool down, bool isPunish) const {
    const auto well = bounds.reduced(1.2f);
    // Deep recessed bezel trough with subtle top chamfer
    g.setColour(juce::Colour(0xFF07080A));
    g.fillRoundedRectangle(well, 3.8f);
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.10f));
    g.drawRoundedRectangle(well.expanded(0.6f), 4.2f, 0.8f);

    auto cap = well.reduced(2.4f);
    if (on || down) cap.translate(0.0f, 1.4f);

    // Multi-layer internal diffuser spill when lit
    if (on) {
        g.setColour(baseTint.withAlpha(isPunish ? 0.18f : 0.14f));
        g.fillRoundedRectangle(well.expanded(2.0f), 5.5f);
        g.setColour(baseTint.withAlpha(isPunish ? 0.44f : 0.30f));
        g.fillRoundedRectangle(well.expanded(0.5f), 4.2f);
    } else {
        g.setColour(juce::Colours::black.withAlpha(0.86f));
        g.fillRoundedRectangle(cap.translated(0.0f, 2.2f), 2.5f);
    }

    if (on) {
        const juce::Colour core = isPunish ? juce::Colour(0xFFFFE5B8)
                                           : baseTint.interpolatedWith(juce::Colour(0xFFFFF4DC), 0.70f);
        const juce::Colour mid = isPunish ? juce::Colour(0xFFE84A2A) : baseTint;
        const juce::Colour edge = isPunish ? juce::Colour(0xFF881A10) : baseTint.darker(0.62f);
        juce::ColourGradient bloom(core, cap.getCentreX(), cap.getCentreY(),
                                   edge, cap.getRight(), cap.getBottom(), true);
        bloom.addColour(0.38, mid);
        g.setGradientFill(bloom);
    } else {
        const auto offTop = baseTint.darker(highlighted ? 0.78f : 1.12f);
        const auto offBot = baseTint.darker(1.85f);
        juce::ColourGradient unlit(offTop, cap.getX(), cap.getY(),
                                   offBot, cap.getX(), cap.getBottom(), false);
        g.setGradientFill(unlit);
    }
    g.fillRoundedRectangle(cap, 2.5f);

    // Subtle internal lens diffuser rib + top specular bevel
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(on ? 0.28f : 0.08f));
    g.fillRect(cap.getX() + 3.0f, cap.getY() + 2.0f, juce::jmax(2.0f, cap.getWidth() - 6.0f), 1.4f);
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(on ? 0.48f : 0.18f));
    g.drawRoundedRectangle(cap.reduced(0.4f), 2.2f, 0.9f);
    g.setColour(juce::Colours::black.withAlpha(0.38f));
    g.drawHorizontalLine(static_cast<int>(cap.getBottom() - 1.0f), cap.getX() + 2.0f, cap.getRight() - 2.0f);

    g.setColour(on ? juce::Colour(0xFF1A0F0A) : juce::Colour(0xFFE6E0D2).withAlpha(0.80f));
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.drawFittedText(text.toUpperCase(), cap.reduced(3.0f, 1.0f).toNearestInt(),
                     juce::Justification::centred, 1, 0.78f);
}

void ToysLookAndFeel::drawBatToggle(juce::Graphics& g, juce::Rectangle<float> bounds,
                                    const juce::String& text, bool on, bool highlighted) const {
    const float swW = 28.0f;
    const auto swRect = bounds.withWidth(swW).withSizeKeepingCentre(swW, juce::jmin(32.0f, bounds.getHeight()));
    const auto c = swRect.getCentre();

    const auto swImg = cachedAsset(ToysUiAssets::switch_toggle_png, ToysUiAssets::switch_toggle_pngSize);
    bool drew3dSw = false;
    if (swImg.isValid() && swImg.getWidth() >= 144 && swImg.getHeight() >= 84) {
        const int cellW = swImg.getWidth() / 2;
        const int cellH = swImg.getHeight();
        const int frame = on ? 1 : 0;
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(swImg,
                    static_cast<int>(std::round(swRect.getX())),
                    static_cast<int>(std::round(swRect.getY())),
                    static_cast<int>(std::round(swRect.getWidth())),
                    static_cast<int>(std::round(swRect.getHeight())),
                    frame * cellW, 0, cellW, cellH);
        drew3dSw = true;
    }

    if (!drew3dSw) {
        // Knurled outer bushing collar ring
        const float colR = 9.0f;
        g.setColour(juce::Colour(0xFF0A0B0D));
        g.fillEllipse(c.x - colR, c.y - colR, colR * 2.0f, colR * 2.0f);
        for (int i = 0; i < 16; ++i) {
            const float a = static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 16.0f);
            g.setColour(i % 2 == 0 ? juce::Colour(0xFF6B7078).withAlpha(0.55f) : juce::Colours::black.withAlpha(0.6f));
            g.drawLine(c.x + std::cos(a) * 7.2f, c.y + std::sin(a) * 7.2f,
                       c.x + std::cos(a) * colR, c.y + std::sin(a) * colR, 0.8f);
        }

        // Hex mounting nut
        juce::Path hex;
        const float hr = 7.0f;
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * (juce::MathConstants<float>::pi / 3.0f);
            const float px = c.x + std::cos(a) * hr;
            const float py = c.y + std::sin(a) * hr;
            if (i == 0) hex.startNewSubPath(px, py);
            else hex.lineTo(px, py);
        }
        hex.closeSubPath();
        juce::ColourGradient nutGrad(juce::Colour(0xFFDEE2E8), c.x - 4.0f, c.y - 4.0f,
                                     juce::Colour(0xFF4A5058), c.x + 5.0f, c.y + 5.0f, true);
        g.setGradientFill(nutGrad);
        g.fillPath(hex);
        g.setColour(juce::Colours::black.withAlpha(0.68f));
        g.strokePath(hex, juce::PathStrokeType(0.8f));

        // Threaded bushing recess
        g.setColour(juce::Colour(0xFF0A0B0D));
        g.fillEllipse(c.x - 3.6f, c.y - 3.6f, 7.2f, 7.2f);

        // 3D Chrome bat-handle shaft pivoting up (ON) or down (OFF)
        const float tipY = on ? c.y - 9.8f : c.y + 9.8f;
        g.setColour(juce::Colours::black.withAlpha(0.62f));
        g.drawLine(c.x + 1.4f, c.y + 1.2f, c.x + 2.8f, tipY + 1.8f, 4.2f);

        juce::ColourGradient bat(juce::Colour(0xFF555B64), c.x - 2.6f, c.y,
                                 juce::Colour(0xFF3E434B), c.x + 2.6f, c.y, false);
        bat.addColour(0.32, juce::Colour(0xFFF6F8FA));
        bat.addColour(0.55, juce::Colour(0xFFB5BCC4));
        g.setGradientFill(bat);
        juce::Path lever;
        lever.startNewSubPath(c.x - 1.5f, c.y);
        lever.lineTo(c.x - 2.8f, tipY);
        lever.lineTo(c.x + 2.8f, tipY);
        lever.lineTo(c.x + 1.5f, c.y);
        lever.closeSubPath();
        g.fillPath(lever);
        g.fillEllipse(c.x - 2.9f, tipY - 2.4f, 5.8f, 4.8f);
        // Specular tip glint
        g.setColour(juce::Colours::white.withAlpha(0.75f));
        g.fillEllipse(c.x - 1.6f, tipY - 1.5f, 2.0f, 1.4f);
    }

    // Recessed bezel pilot jewel lamp + label
    const float ledX = swRect.getRight() + 5.0f;
    g.setColour(juce::Colour(0xFF0A0B0D));
    g.fillEllipse(ledX - 1.2f, c.y - 5.2f, 10.4f, 10.4f);
    drawJewelLamp(g, {ledX, c.y - 4.0f, 8.0f, 8.0f}, accent_, on, on ? 1.05f : 0.0f);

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
    } else if (swStyle == "pushbutton") {
        const auto tint = colourFromProp(props["switchColour"], accent_);
        drawIlluminatedCap(g, bounds, btn.getButtonText(), tint, on, highlighted, down, false);
    } else if (swStyle == "toggle") {
        drawBatToggle(g, bounds, btn.getButtonText(), on, highlighted);
    } else {
        drawIlluminatedCap(g, bounds, btn.getButtonText(), accent_, on, highlighted, down, false);
    }

    if (props.contains("locked") && static_cast<bool>(props["locked"])) {
        drawLockBadge(g, {bounds.getRight() - 5.0f, bounds.getY() + 5.0f}, 7.5f);
    }
}

void ToysLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                                   int, int, int, int, juce::ComboBox& box) {
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    const auto bg = box.findColour(juce::ComboBox::backgroundColourId);

    // Recessed OLED glass body
    juce::ColourGradient fill(bg.darker(0.28f), r.getX(), r.getY(),
                              bg.brighter(isButtonDown ? 0.14f : 0.04f), r.getX(), r.getBottom(), false);
    g.setGradientFill(fill);
    g.fillRoundedRectangle(r, 3.8f);

    // Subtle upper-half OLED glass reflection sheen
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(r.reduced(0.5f), 3.4f);
        g.reduceClipRegion(clip);
        juce::ColourGradient glass(juce::Colour(0xFFFFF8E8).withAlpha(0.08f), r.getX(), r.getY(),
                                   juce::Colours::transparentWhite, r.getX(), r.getCentreY() + 1.0f, false);
        g.setGradientFill(glass);
        g.fillRect(r.withHeight(r.getHeight() * 0.55f));
    }

    // Outer recessed bevel & subtle highlight lip
    g.setColour(juce::Colours::black.withAlpha(0.80f));
    g.drawRoundedRectangle(r, 3.8f, 1.1f);
    g.setColour(box.isMouseOver() ? accent_.withAlpha(0.55f) : box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(r.reduced(0.8f), 3.0f, 0.8f);
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.08f));
    g.drawHorizontalLine(1, r.getX() + 3.0f, r.getRight() - 3.0f);

    // Chevron divider & arrow
    const float divX = static_cast<float>(width) - 21.0f;
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.drawVerticalLine(static_cast<int>(divX), r.getY() + 4.0f, r.getBottom() - 4.0f);

    juce::Path arrow;
    const float cx = static_cast<float>(width) - 11.0f;
    const float cy = static_cast<float>(height) * 0.5f;
    arrow.startNewSubPath(cx - 3.6f, cy - 1.6f);
    arrow.lineTo(cx, cy + 2.2f);
    arrow.lineTo(cx + 3.6f, cy - 1.6f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId));
    g.strokePath(arrow, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const auto& props = box.getProperties();
    if (props.contains("locked") && static_cast<bool>(props["locked"])) {
        drawLockBadge(g, {r.getRight() - 25.0f, r.getBottom() - 5.0f}, 7.0f);
    }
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
    g.setColour(juce::Colours::black.withAlpha(0.72f));
    g.drawRoundedRectangle(r, 3.5f, 1.0f);
    g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(btn.getToggleState() ? 0.25f : 0.10f));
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

juce::Font ToysLookAndFeel::getPopupMenuFont() {
    return juce::Font(juce::FontOptions(12.0f));
}

void ToysLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height) {
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    juce::ColourGradient bg(juce::Colour(0xFF212327), r.getX(), r.getY(),
                            juce::Colour(0xFF121315), r.getX(), r.getBottom(), false);
    g.setGradientFill(bg);
    g.fillRect(r);

    // Subtle horizontal brushed texture
    for (int y = 0; y < height; y += 3) {
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.014f));
        g.drawHorizontalLine(y, 0.0f, static_cast<float>(width));
    }

    g.setColour(juce::Colours::black.withAlpha(0.9f));
    g.drawRect(r, 1.0f);
    g.setColour(accent_.withAlpha(0.42f));
    g.drawRect(r.reduced(1.0f), 0.8f);
}

void ToysLookAndFeel::drawPopupMenuSectionHeader(juce::Graphics& g, const juce::Rectangle<int>& area,
                                                 const juce::String& sectionName) {
    const auto rf = area.toFloat();
    g.setColour(accent_.interpolatedWith(juce::Colour(0xFFECE6D8), 0.35f));
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.drawFittedText(sectionName.toUpperCase(),
                     area.withTrimmedLeft(10).withTrimmedRight(10),
                     juce::Justification::centredLeft, 1, 0.85f);
    g.setColour(accent_.withAlpha(0.30f));
    g.drawHorizontalLine(static_cast<int>(rf.getBottom() - 1.5f), rf.getX() + 8.0f, rf.getRight() - 8.0f);
}

void ToysLookAndFeel::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                                        bool isSeparator, bool isActive, bool isHighlighted,
                                        bool isTicked, bool hasSubMenu,
                                        const juce::String& text, const juce::String& shortcutKeyText,
                                        const juce::Drawable* icon, const juce::Colour* textColour) {
    if (isSeparator) {
        const auto r = area.reduced(8, 0).toFloat();
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.drawHorizontalLine(static_cast<int>(r.getCentreY()), r.getX(), r.getRight());
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.08f));
        g.drawHorizontalLine(static_cast<int>(r.getCentreY() + 1.0f), r.getX(), r.getRight());
        return;
    }

    auto r = area.reduced(3, 1);
    const bool lit = isHighlighted && isActive;
    if (lit) {
        juce::ColourGradient hi(accent_.brighter(0.12f), static_cast<float>(r.getX()), static_cast<float>(r.getY()),
                                accent_.darker(0.18f), static_cast<float>(r.getX()), static_cast<float>(r.getBottom()), false);
        g.setGradientFill(hi);
        g.fillRoundedRectangle(r.toFloat(), 3.0f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.28f));
        g.drawHorizontalLine(r.getY(), static_cast<float>(r.getX() + 2), static_cast<float>(r.getRight() - 2));
    }

    const juce::Colour baseFg = textColour != nullptr ? *textColour
                                                      : (lit ? juce::Colour(0xFF121212) : juce::Colour(0xFFECE6D8));
    g.setColour(isActive ? baseFg : baseFg.withAlpha(0.36f));

    auto inner = r.reduced(6, 0);
    const auto tickArea = inner.removeFromLeft(16);
    if (icon != nullptr) {
        icon->drawWithin(g, tickArea.toFloat().reduced(1.0f), juce::RectanglePlacement::centred, isActive ? 1.0f : 0.4f);
    } else if (isTicked) {
        juce::Path tick;
        const auto tc = tickArea.toFloat().getCentre();
        tick.startNewSubPath(tc.x - 4.0f, tc.y);
        tick.lineTo(tc.x - 1.2f, tc.y + 3.0f);
        tick.lineTo(tc.x + 4.2f, tc.y - 3.2f);
        g.strokePath(tick, juce::PathStrokeType(1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    if (hasSubMenu) {
        const auto arrowArea = inner.removeFromRight(14).toFloat();
        const auto ac = arrowArea.getCentre();
        juce::Path tri;
        tri.addTriangle(ac.x - 2.0f, ac.y - 3.8f, ac.x - 2.0f, ac.y + 3.8f, ac.x + 2.8f, ac.y);
        g.fillPath(tri);
    }

    g.setFont(getPopupMenuFont());
    g.drawFittedText(text, inner, juce::Justification::centredLeft, 1, 0.85f);

    if (shortcutKeyText.isNotEmpty()) {
        g.setFont(juce::FontOptions(10.5f));
        g.setColour((lit ? juce::Colour(0xFF121212) : juce::Colour(0xFFABA395)).withAlpha(isActive ? 0.85f : 0.35f));
        g.drawText(shortcutKeyText, inner, juce::Justification::centredRight, true);
    }
}

} // namespace toys::plugin
