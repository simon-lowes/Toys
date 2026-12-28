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

    static void drawBrushedPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                 juce::Colour topCol, juce::Colour botCol,
                                 juce::Colour accent, float radius = 8.0f);

private:
    juce::Colour accent_;
};

} // namespace toys::plugin
