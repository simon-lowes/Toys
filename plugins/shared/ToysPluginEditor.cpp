#include "ToysPluginEditor.h"

namespace toys::plugin {

ToysPluginEditor::ToysPluginEditor(ToysPluginProcessor& proc)
    : AudioProcessorEditor(&proc),
      processor_(proc),
      lnf_(proc.getMetadata().accentHex) {
    setLookAndFeel(&lnf_);

    const auto& meta = processor_.getMetadata();
    presetBox_.setTextWhenNothingSelected("Factory Presets");
    for (int i = 0; i < static_cast<int>(meta.presets.size()); ++i) {
        presetBox_.addItem(meta.presets[static_cast<size_t>(i)].name, i + 1);
    }
    if (!meta.presets.empty()) presetBox_.setSelectedId(1, juce::dontSendNotification);
    presetBox_.onChange = [this] {
        const int idx = presetBox_.getSelectedId() - 1;
        if (idx >= 0) processor_.loadPresetByIndex(idx);
    };
    addAndMakeVisible(presetBox_);

    processor_.saveSnapshotAB(false);
    processor_.saveSnapshotAB(true);
    abButton_.onClick = [this] {
        processor_.saveSnapshotAB(viewingB_);
        viewingB_ = !viewingB_;
        processor_.recallSnapshotAB(viewingB_);
        abButton_.setButtonText(viewingB_ ? "State: B" : "State: A");
    };
    abButton_.setButtonText("State: A");
    addAndMakeVisible(abButton_);

    auto& apvts = processor_.getApvts();
    for (const auto& p : meta.params) {
        ParamControl ctrl;
        ctrl.spec = &p;
        auto lbl = std::make_unique<juce::Label>();
        lbl->setText(p.name, juce::dontSendNotification);
        lbl->setJustificationType(juce::Justification::centred);
        lbl->setFont(juce::FontOptions(11.0f, p.isXMod ? juce::Font::bold : juce::Font::plain));
        lbl->setColour(juce::Label::textColourId,
                       p.isXMod ? lnf_.getAccent().brighter(0.35f) : juce::Colour(0xFFDAD5CB));
        addAndMakeVisible(*lbl);
        ctrl.label = std::move(lbl);

        if (p.kind == ParamKind::Bool) {
            auto btn = std::make_unique<juce::ToggleButton>(p.name);
            ctrl.label->setVisible(false);
            ctrl.btnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, p.id, *btn);
            addAndMakeVisible(*btn);
            ctrl.toggle = std::move(btn);
        } else if (p.kind == ParamKind::Choice) {
            auto box = std::make_unique<juce::ComboBox>();
            for (size_t ci = 0; ci < p.choices.size(); ++ci) {
                box->addItem(p.choices[ci], static_cast<int>(ci) + 1);
            }
            ctrl.comboAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, p.id, *box);
            addAndMakeVisible(*box);
            ctrl.combo = std::move(box);
        } else {
            auto sld = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                      juce::Slider::TextBoxBelow);
            sld->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
            sld->setColour(juce::Slider::rotarySliderFillColourId,
                           p.isXMod ? lnf_.getAccent().brighter(0.18f) : lnf_.getAccent());
            sld->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xFFDFDAD0));
            sld->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            if (p.unit && p.unit[0] != '\0') {
                sld->setTextValueSuffix(juce::String(" ") + p.unit);
            }
            ctrl.sliderAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, p.id, *sld);
            addAndMakeVisible(*sld);
            ctrl.slider = std::move(sld);
        }

        if (p.isXMod) xmodControls_.push_back(std::move(ctrl));
        else coreControls_.push_back(std::move(ctrl));
    }

    setResizable(true, true);
    setResizeLimits(680, 440, 1280, 820);
    setSize(820, 520);
    startTimerHz(30);
}

ToysPluginEditor::~ToysPluginEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void ToysPluginEditor::timerCallback() {
    latestMeters_ = processor_.getLatestMeters();
    repaint(scopeRect_.expanded(2));
}

void ToysPluginEditor::paint(juce::Graphics& g) {
    const auto& meta = processor_.getMetadata();
    const auto accent = lnf_.getAccent();
    const auto panelTop = juce::Colour(0xFF000000u | meta.panelAltHex);
    const auto panelBot = juce::Colour(0xFF000000u | meta.panelHex);

    g.fillAll(juce::Colour(0xFF141517));
    ToysLookAndFeel::drawBrushedPanel(g, getLocalBounds().toFloat().reduced(6.0f),
                                      panelTop, panelBot, accent, 10.0f);

    // Header Title + Lineage
    g.setColour(juce::Colour(0xFFF3EFE6));
    g.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    g.drawText(meta.name, 22, 16, 360, 28, juce::Justification::centredLeft);

    g.setColour(accent.brighter(0.25f));
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    g.drawText(juce::String(meta.lineage).toUpperCase(), 24, 44, 380, 16, juce::Justification::centredLeft);

    // Core Panel box
    if (!coreSectionRect_.isEmpty()) {
        g.setColour(juce::Colours::black.withAlpha(0.26f));
        g.fillRoundedRectangle(coreSectionRect_.toFloat(), 7.0f);
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.drawRoundedRectangle(coreSectionRect_.toFloat(), 7.0f, 1.0f);
        g.setColour(juce::Colour(0xFF9F9B93));
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText("CORE CIRCUIT", coreSectionRect_.getX() + 12, coreSectionRect_.getY() + 6, 140, 14, juce::Justification::centredLeft);
    }

    // X-MOD Creative Upgrade Strip
    if (!xmodSectionRect_.isEmpty()) {
        g.setColour(accent.withAlpha(0.09f));
        g.fillRoundedRectangle(xmodSectionRect_.toFloat(), 7.0f);
        g.setColour(accent.withAlpha(0.45f));
        g.drawRoundedRectangle(xmodSectionRect_.toFloat(), 7.0f, 1.1f);
        g.setColour(accent.brighter(0.32f));
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText("X-MOD  //  REIMAGINED UPGRADES", xmodSectionRect_.getX() + 12, xmodSectionRect_.getY() + 6, 320, 14, juce::Justification::centredLeft);
    }

    // Live Hardware Scope & Meters
    if (!scopeRect_.isEmpty()) {
        const auto sr = scopeRect_.toFloat();
        g.setColour(juce::Colour(0xFF0E1012));
        g.fillRoundedRectangle(sr, 6.0f);
        g.setColour(juce::Colours::white.withAlpha(0.12f));
        g.drawRoundedRectangle(sr, 6.0f, 1.0f);

        // Subtle horizontal scope gridlines
        g.setColour(juce::Colours::white.withAlpha(0.05f));
        g.drawHorizontalLine(static_cast<int>(sr.getCentreY()), sr.getX() + 8.0f, sr.getRight() - 8.0f);

        // Plot live vizCurve
        const auto curveArea = sr.reduced(60.0f, 10.0f);
        juce::Path p;
        for (int i = 0; i < kVizCurveSize; ++i) {
            const float x = curveArea.getX() + (static_cast<float>(i) / static_cast<float>(kVizCurveSize - 1)) * curveArea.getWidth();
            const float v = juce::jlimit(0.0f, 1.0f, latestMeters_.vizCurve[static_cast<size_t>(i)]);
            const float y = curveArea.getBottom() - v * curveArea.getHeight();
            if (i == 0) p.startNewSubPath(x, y);
            else p.lineTo(x, y);
        }
        g.setColour(accent);
        g.strokePath(p, juce::PathStrokeType(2.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Fill underneath
        p.lineTo(curveArea.getRight(), curveArea.getBottom());
        p.lineTo(curveArea.getX(), curveArea.getBottom());
        p.closeSubPath();
        g.setColour(accent.withAlpha(0.18f));
        g.fillPath(p);

        // Stereo In / Out vertical meter bars
        auto drawBar = [&](float x, float level, juce::Colour col, const char* lbl) {
            const float h = sr.getHeight() - 24.0f;
            const float filled = juce::jlimit(0.0f, 1.0f, level) * h;
            g.setColour(juce::Colour(0xFF1A1C1F));
            g.fillRect(x, sr.getY() + 8.0f, 10.0f, h);
            g.setColour(col);
            g.fillRect(x, sr.getY() + 8.0f + (h - filled), 10.0f, filled);
            g.setColour(juce::Colour(0xFF8C8880));
            g.setFont(juce::FontOptions(8.5f));
            g.drawText(lbl, static_cast<int>(x - 4), static_cast<int>(sr.getBottom() - 14), 18, 12, juce::Justification::centred);
        };
        drawBar(sr.getX() + 14.0f, latestMeters_.inPeakL, juce::Colour(0xFF7FA66D), "IL");
        drawBar(sr.getX() + 28.0f, latestMeters_.inPeakR, juce::Colour(0xFF7FA66D), "IR");
        drawBar(sr.getRight() - 38.0f, latestMeters_.outPeakL, accent, "OL");
        drawBar(sr.getRight() - 24.0f, latestMeters_.outPeakR, accent, "OR");

        // Correlation readout
        g.setColour(juce::Colour(0xFF9E9A92));
        g.setFont(juce::FontOptions(9.5f));
        g.drawText("CORR " + juce::String(latestMeters_.correlation, 2) +
                   (latestMeters_.gainReductionDb > 0.2f ? ("   GR " + juce::String(latestMeters_.gainReductionDb, 1) + " dB") : ""),
                   static_cast<int>(curveArea.getX()), static_cast<int>(sr.getY() + 5),
                   static_cast<int>(curveArea.getWidth()), 14, juce::Justification::centredRight);
    }

    // Bottom upgrade note
    g.setColour(juce::Colour(0xFF9C988F));
    g.setFont(juce::FontOptions(10.5f));
    g.drawText(meta.upgradeNote, 20, getHeight() - 24, getWidth() - 40, 14, juce::Justification::centredLeft);
}

void ToysPluginEditor::resized() {
    const int w = getWidth();
    const int h = getHeight();

    presetBox_.setBounds(w - 292, 22, 185, 26);
    abButton_.setBounds(w - 98, 22, 76, 26);

    scopeRect_ = {18, 68, w - 36, 78};

    const int bodyTop = scopeRect_.getBottom() + 12;
    const int footerH = 30;
    const int availH = h - bodyTop - footerH;

    const bool hasXmod = !xmodControls_.empty();
    const int xmodH = hasXmod ? juce::jlimit(105, 130, availH * 34 / 100) : 0;
    const int coreH = availH - xmodH - (hasXmod ? 10 : 0);

    coreSectionRect_ = {18, bodyTop, w - 36, coreH};
    if (hasXmod) xmodSectionRect_ = {18, coreSectionRect_.getBottom() + 10, w - 36, xmodH};
    else xmodSectionRect_ = {};

    auto layoutGrid = [](std::vector<ParamControl>& ctrls, juce::Rectangle<int> rect) {
        if (ctrls.empty() || rect.isEmpty()) return;
        const auto inner = rect.reduced(12, 24);
        const int count = static_cast<int>(ctrls.size());
        const int cols = (rect.getHeight() > 165 && count > 7) ? ((count + 1) / 2) : count;
        const int rows = (count + cols - 1) / cols;
        const int cellW = inner.getWidth() / juce::jmax(1, cols);
        const int cellH = inner.getHeight() / juce::jmax(1, rows);

        for (int i = 0; i < count; ++i) {
            const int r = i / cols;
            const int c = i % cols;
            auto cell = juce::Rectangle<int>(inner.getX() + c * cellW, inner.getY() + r * cellH, cellW, cellH).reduced(4, 2);
            auto& ctrl = ctrls[static_cast<size_t>(i)];
            if (ctrl.toggle) {
                ctrl.toggle->setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 110), 28));
            } else if (ctrl.combo) {
                ctrl.label->setBounds(cell.removeFromTop(16));
                ctrl.combo->setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 116), 24));
            } else if (ctrl.slider) {
                ctrl.label->setBounds(cell.removeFromTop(15));
                ctrl.slider->setBounds(cell);
            }
        }
    };

    layoutGrid(coreControls_, coreSectionRect_);
    layoutGrid(xmodControls_, xmodSectionRect_);
}

} // namespace toys::plugin
