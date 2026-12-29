#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdint>

namespace toys::plugin {

class ToysLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    explicit ToysLookAndFeel(uint32_t accentHex = 0xD95D39);

    void setAccentColour(uint32_t accentHex) noexcept;
    juce::Colour getAccent() const noexcept { return accent_; }

    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider&) override;

    void drawToggleButton(juce::Graphics&, juce::ToggleButton&,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics&, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox&) override;

    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour& bg,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawButtonText(juce::Graphics&, juce::TextButton&,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;

    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int x, int y,
                       int width, int height, bool isScrollbarVertical,
                       int thumbStartPosition, int thumbSize,
                       bool isMouseOver, bool isMouseDown) override;

    void drawTooltip(juce::Graphics&, const juce::String& text, int width, int height) override;

    void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;
    void drawPopupMenuItem(juce::Graphics&, const juce::Rectangle<int>& area,
                           bool isSeparator, bool isActive, bool isHighlighted,
                           bool isTicked, bool hasSubMenu,
                           const juce::String& text, const juce::String& shortcutKeyText,
                           const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawPopupMenuSectionHeader(juce::Graphics&, const juce::Rectangle<int>& area,
                                    const juce::String& sectionName) override;
    juce::Font getPopupMenuFont() override;

    // -------------------------------------------------------------------------
    // Authentic studio surface & hardware renderers (315 deg overhead key light)
    // -------------------------------------------------------------------------
    static void drawBrushedPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                 juce::Colour topCol, juce::Colour botCol,
                                 juce::Colour accent, float radius = 8.0f);

    static void drawBrushedFaceplate(juce::Graphics& g, juce::Rectangle<float> bounds,
                                     juce::Colour topCol, juce::Colour botCol,
                                     juce::Colour accent, float radius = 8.0f,
                                     bool showPinstripe = true);

    static void drawWrinklePanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                 juce::Colour baseCol, juce::Colour accent,
                                 float radius = 8.0f);

    static void drawOlivePanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                               juce::Colour baseCol, juce::Colour accent,
                               float radius = 8.0f);

    static void drawBroadcastPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                   juce::Colour baseCol, juce::Colour accent,
                                   float radius = 8.0f);

    static void drawBrushedSilverPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                       juce::Colour topCol, juce::Colour botCol,
                                       juce::Colour accent, float radius = 8.0f);

    static void drawHammertonePanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                    juce::Colour baseCol, juce::Colour accent,
                                    float radius = 8.0f);

    static void drawPuttyPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                               juce::Colour baseCol, juce::Colour accent,
                               float radius = 8.0f);

    static juce::Image getVuFrameImage();

    static void drawWalnutRail(juce::Graphics& g, juce::Rectangle<float> bounds,
                               bool leftSide);

    static void drawAnodizedRail(juce::Graphics& g, juce::Rectangle<float> bounds,
                                 bool leftSide, float holeStepPx = 42.0f);

    static void drawRackScrew(juce::Graphics& g, juce::Point<float> centre,
                              float radius = 6.0f, float slotAngleRad = 0.4f);

    static void drawVentedBlankPlate(juce::Graphics& g, juce::Rectangle<float> bounds,
                                     bool showDropHint = false, bool dragHover = false);

    static void drawJewelLamp(juce::Graphics& g, juce::Rectangle<float> bounds,
                              juce::Colour tint, bool lit, float intensity = 1.0f);

    static void drawRecessedWell(juce::Graphics& g, juce::Rectangle<float> bounds,
                                 float radius = 6.0f);

    static void drawLockBadge(juce::Graphics& g, juce::Point<float> centre, float size = 9.0f);

private:
    static juce::Image getWrinkleNoiseTile();
    static juce::Image getHammerDimpleTile();
    static juce::Image getStippleTile();

    void drawIlluminatedCap(juce::Graphics& g, juce::Rectangle<float> bounds,
                            const juce::String& text, juce::Colour baseTint,
                            bool on, bool highlighted, bool down, bool isPunish) const;
    void drawBatToggle(juce::Graphics& g, juce::Rectangle<float> bounds,
                       const juce::String& text, bool on, bool highlighted) const;

    juce::Colour accent_;
};

} // namespace toys::plugin
