#include "ToysLookAndFeel.h"

namespace toys::plugin {

ToysLookAndFeel::ToysLookAndFeel(uint32_t accentHex)
    : accent_(juce::Colour(0xFF000000u | accentHex)) {
    setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xFF1A1B1D));
    setColour(juce::Label::textColourId, juce::Colour(0xFFE8E4DC));
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xFF161719));
    setColour(juce::ComboBox::textColourId, juce::Colour(0xFFECE8E0));
    setColour(juce::ComboBox::outlineColourId, juce::Colour(0xFF45484E));
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xFF1E2024));
    setColour(juce::PopupMenu::textColourId, juce::Colour(0xFFECE8E0));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent_.withAlpha(0.85f));
    setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF282A2E));
    setColour(juce::TextButton::textColourOffId, juce::Colour(0xFFDCD8D0));
}

void ToysLookAndFeel::setAccentColour(uint32_t accentHex) noexcept {
    accent_ = juce::Colour(0xFF000000u | accentHex);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent_.withAlpha(0.85f));
}

void ToysLookAndFeel::drawBrushedPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
                                       juce::Colour topCol, juce::Colour botCol,
                                       juce::Colour accent, float radius) {
    juce::ColourGradient grad(topCol, bounds.getX(), bounds.getY(),
                              botCol, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, radius);

    // Subtle horizontal brushed-metal hairlines
    g.setColour(juce::Colours::white.withAlpha(0.022f));
    for (float y = bounds.getY() + 2.0f; y < bounds.getBottom() - 2.0f; y += 3.0f) {
        g.drawHorizontalLine(static_cast<int>(y), bounds.getX() + 4.0f, bounds.getRight() - 4.0f);
    }

    // Crisp recessed metallic bevel border
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.drawRoundedRectangle(bounds, radius, 1.4f);
    g.setColour(juce::Colours::white.withAlpha(0.09f));
    g.drawRoundedRectangle(bounds.reduced(1.2f), juce::jmax(1.0f, radius - 1.0f), 0.9f);

    // Subtle top accent pinstripe
    g.setColour(accent.withAlpha(0.55f));
    g.fillRoundedRectangle(bounds.getX() + 18.0f, bounds.getY() + 1.5f,
                           juce::jmax(20.0f, bounds.getWidth() - 36.0f), 2.5f, 1.25f);
}

void ToysLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float startAngle, float endAngle,
                                       juce::Slider& slider) {
    const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(4.0f);
    const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const auto knobAccent = slider.findColour(juce::Slider::rotarySliderFillColourId).isTransparent()
                                ? accent_
                                : slider.findColour(juce::Slider::rotarySliderFillColourId);

    // Outer recessed track
    const float trackR = radius - 3.0f;
    juce::Path bgArc;
    bgArc.addCentredArc(centre.x, centre.y, trackR, trackR, 0.0f, startAngle, endAngle, true);
    g.setColour(juce::Colour(0xFF101113));
    g.strokePath(bgArc, juce::PathStrokeType(4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active modulation/value arc
    if (sliderPos > 0.001f) {
        juce::Path valArc;
        valArc.addCentredArc(centre.x, centre.y, trackR, trackR, 0.0f, startAngle, angle, true);
        g.setColour(knobAccent);
        g.strokePath(valArc, juce::PathStrokeType(3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Shadow under cap
    const float capR = juce::jmax(8.0f, radius - 9.0f);
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillEllipse(centre.x - capR + 1.0f, centre.y - capR + 3.0f, capR * 2.0f, capR * 2.0f);

    // Machined aluminum knob cap
    juce::ColourGradient capGrad(juce::Colour(0xFF3E4045), centre.x - capR * 0.4f, centre.y - capR * 0.5f,
                                 juce::Colour(0xFF1E2023), centre.x + capR * 0.5f, centre.y + capR * 0.6f, true);
    g.setGradientFill(capGrad);
    g.fillEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

    // Rim highlight
    g.setColour(juce::Colours::white.withAlpha(0.14f));
    g.drawEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

    // Crisp indicator needle
    juce::Path pointer;
    const float pLen = capR * 0.62f;
    pointer.addRoundedRectangle(-1.4f, -capR + 2.5f, 2.8f, pLen, 1.2f);
    pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
    g.setColour(juce::Colour(0xFFF6F2E9));
    g.fillPath(pointer);
}

void ToysLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& btn,
                                       bool highlighted, bool /*down*/) {
    const auto bounds = btn.getLocalBounds().toFloat().reduced(2.0f);
    const bool on = btn.getToggleState();
    const auto bg = on ? accent_.withAlpha(highlighted ? 0.95f : 0.82f)
                       : juce::Colour(highlighted ? 0xFF32353A : 0xFF202226);

    g.setColour(bg);
    g.fillRoundedRectangle(bounds, 5.0f);
    g.setColour(on ? accent_.brighter(0.2f) : juce::Colour(0xFF4B4F57));
    g.drawRoundedRectangle(bounds, 5.0f, 1.0f);

    // Status LED dot
    const float ledR = 3.2f;
    g.setColour(on ? juce::Colour(0xFFFFF4D6) : juce::Colour(0xFF141517));
    g.fillEllipse(bounds.getX() + 9.0f - ledR, bounds.getCentreY() - ledR, ledR * 2.0f, ledR * 2.0f);

    g.setColour(on ? juce::Colour(0xFF161616) : juce::Colour(0xFFE0DCD4));
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    g.drawFittedText(btn.getButtonText(),
                     bounds.withTrimmedLeft(18.0f).withTrimmedRight(6.0f).toNearestInt(),
                     juce::Justification::centredLeft, 1);
}

void ToysLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                                   int, int, int, int, juce::ComboBox& box) {
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);

    juce::Path arrow;
    const float cx = static_cast<float>(width) - 12.0f;
    const float cy = static_cast<float>(height) * 0.5f;
    arrow.addTriangle(cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour(juce::Colour(0xFFBCB8AF));
    g.fillPath(arrow);
}

void ToysLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& btn,
                                           const juce::Colour& bg, bool highlighted, bool down) {
    const auto r = btn.getLocalBounds().toFloat().reduced(0.8f);
    auto c = bg;
    if (down) c = c.darker(0.2f);
    else if (highlighted) c = c.brighter(0.14f);
    g.setColour(c);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(juce::Colours::white.withAlpha(0.12f));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
}

} // namespace toys::plugin
