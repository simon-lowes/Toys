#include "ToyBoxRackEditor.h"

namespace toys::plugin {

struct ToyBoxRackEditor::SlotCardComponent final : public juce::Component {
    ToyBoxRackEditor& owner;
    int slotIdx = 0;
    ToyId toyId = ToyId::Guillotine;
    bool expanded = false;
    float level = 0.0f;

    juce::TextButton bypassBtn{"ON"};
    juce::TextButton soloBtn{"S"};
    juce::TextButton upBtn{"^"};
    juce::TextButton downBtn{"v"};
    juce::TextButton expandBtn{"Edit"};
    juce::TextButton removeBtn{"X"};
    juce::Slider mixSlider;
    juce::Label mixLabel;

    struct MiniParam {
        std::unique_ptr<juce::Label> lbl;
        std::unique_ptr<juce::Slider> sld;
        std::unique_ptr<juce::ComboBox> box;
        std::unique_ptr<juce::ToggleButton> tog;
    };
    std::vector<MiniParam> miniParams;

    SlotCardComponent(ToyBoxRackEditor& o, int idx, ToyId id, bool isExpanded)
        : owner(o), slotIdx(idx), toyId(id), expanded(isExpanded) {
        auto* rack = owner.processor_.getRackDsp();
        const auto& meta = getToyMetadata(id);
        const auto accent = juce::Colour(0xFF000000u | meta.accentHex);

        bypassBtn.setClickingTogglesState(true);
        const bool byp = rack && rack->isSlotBypassed(idx);
        bypassBtn.setToggleState(!byp, juce::dontSendNotification);
        bypassBtn.setButtonText(byp ? "OFF" : "ON");
        bypassBtn.onClick = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                const bool on = bypassBtn.getToggleState();
                r->setSlotBypass(slotIdx, !on);
                bypassBtn.setButtonText(on ? "ON" : "OFF");
                repaint();
            }
        };
        addAndMakeVisible(bypassBtn);

        soloBtn.setClickingTogglesState(true);
        soloBtn.setToggleState(rack && rack->isSlotSolo(idx), juce::dontSendNotification);
        soloBtn.onClick = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                r->setSlotSolo(slotIdx, soloBtn.getToggleState());
            }
        };
        addAndMakeVisible(soloBtn);

        upBtn.onClick = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                if (slotIdx > 0 && r->moveSlot(slotIdx, slotIdx - 1)) {
                    owner.expandedSlot_ = slotIdx - 1;
                    owner.rebuildSlotCards();
                }
            }
        };
        downBtn.onClick = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                if (slotIdx + 1 < r->getSlotCount() && r->moveSlot(slotIdx, slotIdx + 1)) {
                    owner.expandedSlot_ = slotIdx + 1;
                    owner.rebuildSlotCards();
                }
            }
        };
        expandBtn.setButtonText(expanded ? "Hide" : "Edit");
        expandBtn.onClick = [this] {
            owner.expandedSlot_ = expanded ? -1 : slotIdx;
            owner.rebuildSlotCards();
        };
        removeBtn.onClick = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                r->removeSlot(slotIdx);
                owner.rebuildSlotCards();
            }
        };
        addAndMakeVisible(upBtn);
        addAndMakeVisible(downBtn);
        addAndMakeVisible(expandBtn);
        addAndMakeVisible(removeBtn);

        mixLabel.setText("Mix", juce::dontSendNotification);
        mixLabel.setFont(juce::FontOptions(9.5f));
        mixLabel.setColour(juce::Label::textColourId, juce::Colour(0xFFACA79E));
        addAndMakeVisible(mixLabel);

        mixSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        mixSlider.setRange(0.0, 1.0, 0.01);
        mixSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        mixSlider.setColour(juce::Slider::trackColourId, accent);
        mixSlider.setValue(rack ? rack->getSlotMix(idx) : 1.0, juce::dontSendNotification);
        mixSlider.onValueChange = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                r->setSlotMix(slotIdx, static_cast<float>(mixSlider.getValue()));
            }
        };
        addAndMakeVisible(mixSlider);

        if (expanded && rack) {
            for (size_t pi = 0; pi < meta.params.size(); ++pi) {
                const auto& ps = meta.params[pi];
                MiniParam mp;
                const float cur = rack->getSlotParam(slotIdx, static_cast<int>(pi));
                mp.lbl = std::make_unique<juce::Label>();
                mp.lbl->setText(ps.name, juce::dontSendNotification);
                mp.lbl->setFont(juce::FontOptions(9.5f, ps.isXMod ? juce::Font::bold : juce::Font::plain));
                mp.lbl->setJustificationType(juce::Justification::centred);
                mp.lbl->setColour(juce::Label::textColourId, ps.isXMod ? accent.brighter(0.35f) : juce::Colour(0xFFD5D0C7));
                addAndMakeVisible(*mp.lbl);

                if (ps.kind == ParamKind::Bool) {
                    mp.lbl->setVisible(false);
                    mp.tog = std::make_unique<juce::ToggleButton>(ps.name);
                    mp.tog->setToggleState(cur >= 0.5f, juce::dontSendNotification);
                    mp.tog->onClick = [this, pi, btn = mp.tog.get()] {
                        if (auto* r = owner.processor_.getRackDsp())
                            r->setSlotParam(slotIdx, static_cast<int>(pi), btn->getToggleState() ? 1.0f : 0.0f);
                    };
                    addAndMakeVisible(*mp.tog);
                } else if (ps.kind == ParamKind::Choice) {
                    mp.box = std::make_unique<juce::ComboBox>();
                    for (size_t ci = 0; ci < ps.choices.size(); ++ci) {
                        mp.box->addItem(ps.choices[ci], static_cast<int>(ci) + 1);
                    }
                    mp.box->setSelectedId(static_cast<int>(std::round(cur)) + 1, juce::dontSendNotification);
                    mp.box->onChange = [this, pi, box = mp.box.get()] {
                        if (auto* r = owner.processor_.getRackDsp())
                            r->setSlotParam(slotIdx, static_cast<int>(pi), static_cast<float>(box->getSelectedId() - 1));
                    };
                    addAndMakeVisible(*mp.box);
                } else {
                    mp.sld = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
                    mp.sld->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 13);
                    mp.sld->setRange(ps.minVal, ps.maxVal, ps.step > 0.0f ? ps.step : 0.0);
                    mp.sld->setColour(juce::Slider::rotarySliderFillColourId, accent);
                    mp.sld->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
                    mp.sld->setValue(cur, juce::dontSendNotification);
                    mp.sld->onValueChange = [this, pi, sld = mp.sld.get()] {
                        if (auto* r = owner.processor_.getRackDsp())
                            r->setSlotParam(slotIdx, static_cast<int>(pi), static_cast<float>(sld->getValue()));
                    };
                    addAndMakeVisible(*mp.sld);
                }
                miniParams.push_back(std::move(mp));
            }
        }
    }

    void paint(juce::Graphics& g) override {
        const auto& meta = getToyMetadata(toyId);
        const auto accent = juce::Colour(0xFF000000u | meta.accentHex);
        const auto panelTop = juce::Colour(0xFF000000u | meta.panelAltHex);
        const auto panelBot = juce::Colour(0xFF000000u | meta.panelHex);
        ToysLookAndFeel::drawBrushedPanel(g, getLocalBounds().toFloat().reduced(2.0f), panelTop, panelBot, accent, 6.0f);

        // Slot number + title
        g.setColour(accent);
        g.fillRoundedRectangle(8.0f, 11.0f, 22.0f, 20.0f, 4.0f);
        g.setColour(juce::Colour(0xFF141414));
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(juce::String(slotIdx + 1), 8, 11, 22, 20, juce::Justification::centred);

        g.setColour(juce::Colour(0xFFF0ECE3));
        g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        g.drawText(meta.name, 38, 7, 175, 18, juce::Justification::centredLeft);

        g.setColour(juce::Colour(0xFFA9A398));
        g.setFont(juce::FontOptions(9.5f));
        g.drawText(meta.lineage, 38, 24, 195, 12, juce::Justification::centredLeft);

        // Mini slot output meter bar
        const float mW = 46.0f;
        const float mX = 244.0f;
        g.setColour(juce::Colour(0xFF0E1012));
        g.fillRoundedRectangle(mX, 17.0f, mW, 8.0f, 3.0f);
        g.setColour(bypassBtn.getToggleState() ? accent : juce::Colour(0xFF45484E));
        g.fillRoundedRectangle(mX, 17.0f, mW * juce::jlimit(0.0f, 1.0f, level), 8.0f, 3.0f);
    }

    void resized() override {
        const int w = getWidth();
        bypassBtn.setBounds(w - 268, 10, 42, 22);
        soloBtn.setBounds(w - 220, 10, 26, 22);
        upBtn.setBounds(w - 188, 10, 24, 22);
        downBtn.setBounds(w - 160, 10, 24, 22);
        expandBtn.setBounds(w - 130, 10, 48, 22);
        removeBtn.setBounds(w - 76, 10, 26, 22);

        mixLabel.setBounds(300, 10, 26, 22);
        mixSlider.setBounds(326, 11, juce::jmax(60, w - 604), 20);

        if (expanded && !miniParams.empty()) {
            const int cols = juce::jmin(8, juce::jmax(4, (w - 24) / 88));
            const int count = static_cast<int>(miniParams.size());
            const int cellW = (w - 24) / cols;
            const int cellH = 74;
            for (int i = 0; i < count; ++i) {
                const int r = i / cols;
                const int c = i % cols;
                auto cell = juce::Rectangle<int>(12 + c * cellW, 46 + r * cellH, cellW, cellH).reduced(3, 2);
                auto& mp = miniParams[static_cast<size_t>(i)];
                if (mp.tog) mp.tog->setBounds(cell.withSizeKeepingCentre(juce::jmin(cellW - 4, 82), 26));
                else if (mp.box) {
                    mp.lbl->setBounds(cell.removeFromTop(14));
                    mp.box->setBounds(cell.withSizeKeepingCentre(juce::jmin(cellW - 6, 86), 22));
                } else if (mp.sld) {
                    mp.lbl->setBounds(cell.removeFromTop(13));
                    mp.sld->setBounds(cell);
                }
            }
        }
    }
};

ToyBoxRackEditor::ToyBoxRackEditor(ToysPluginProcessor& proc)
    : AudioProcessorEditor(&proc),
      processor_(proc),
      lnf_(proc.getMetadata().accentHex) {
    setLookAndFeel(&lnf_);

    const auto& rackPresets = ToyBoxRackProcessor::getRackPresets();
    for (int i = 0; i < static_cast<int>(rackPresets.size()); ++i) {
        presetBox_.addItem(rackPresets[static_cast<size_t>(i)].name, i + 1);
    }
    presetBox_.setSelectedId(1, juce::dontSendNotification);
    presetBox_.onChange = [this] {
        const int idx = presetBox_.getSelectedId() - 1;
        if (idx >= 0) {
            processor_.loadPresetByIndex(idx);
            expandedSlot_ = 0;
            rebuildSlotCards();
        }
    };
    addAndMakeVisible(presetBox_);

    for (ToyId tid : getIndividualToyIds()) {
        const auto& m = getToyMetadata(tid);
        addToyBox_.addItem(juce::String(m.name) + " (" + m.lineage + ")", static_cast<int>(tid) + 1);
    }
    addToyBox_.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(addToyBox_);

    addBtn_.onClick = [this] {
        if (auto* r = processor_.getRackDsp()) {
            const int id = addToyBox_.getSelectedId() - 1;
            if (id >= 0 && id < kNumIndividualToys && r->addSlot(static_cast<ToyId>(id))) {
                expandedSlot_ = r->getSlotCount() - 1;
                rebuildSlotCards();
            }
        }
    };
    addAndMakeVisible(addBtn_);

    // Global Rack & Recycle Conditioner controls from APVTS
    auto& apvts = processor_.getApvts();
    const auto& meta = processor_.getMetadata();
    for (const auto& p : meta.params) {
        GlobalCtrl gc;
        gc.label = std::make_unique<juce::Label>();
        gc.label->setText(p.name, juce::dontSendNotification);
        gc.label->setFont(juce::FontOptions(9.5f, p.isXMod ? juce::Font::bold : juce::Font::plain));
        gc.label->setJustificationType(juce::Justification::centred);
        gc.label->setColour(juce::Label::textColourId, p.isXMod ? lnf_.getAccent().brighter(0.3f) : juce::Colour(0xFFD5D0C7));
        addAndMakeVisible(*gc.label);

        if (p.kind == ParamKind::Bool) {
            gc.label->setVisible(false);
            gc.toggle = std::make_unique<juce::ToggleButton>(p.name);
            gc.btnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, p.id, *gc.toggle);
            addAndMakeVisible(*gc.toggle);
        } else {
            gc.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            gc.slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 13);
            gc.slider->setColour(juce::Slider::rotarySliderFillColourId, lnf_.getAccent());
            gc.slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            gc.sliderAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, p.id, *gc.slider);
            addAndMakeVisible(*gc.slider);
        }
        globalCtrls_.push_back(std::move(gc));
    }

    slotsContainer_ = std::make_unique<juce::Component>();
    viewport_.setViewedComponent(slotsContainer_.get(), false);
    viewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport_);

    setResizable(true, true);
    setResizeLimits(820, 560, 1440, 960);
    setSize(980, 680);
    rebuildSlotCards();
    startTimerHz(30);
}

ToyBoxRackEditor::~ToyBoxRackEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void ToyBoxRackEditor::rebuildSlotCards() {
    slotCards_.clear();
    slotsContainer_->removeAllChildren();
    auto* rack = processor_.getRackDsp();
    if (!rack) return;

    const int n = rack->getSlotCount();
    int y = 4;
    const int cw = juce::jmax(720, viewport_.getMaximumVisibleWidth() - 6);
    for (int i = 0; i < n; ++i) {
        const ToyId tid = rack->getSlotToyId(i);
        const bool exp = (i == expandedSlot_);
        auto card = std::make_unique<SlotCardComponent>(*this, i, tid, exp);
        int ch = 44;
        if (exp) {
            const int cols = juce::jmin(8, juce::jmax(4, (cw - 24) / 88));
            const int rows = (static_cast<int>(getToyMetadata(tid).params.size()) + cols - 1) / cols;
            ch = 54 + rows * 74;
        }
        card->setBounds(0, y, cw, ch);
        y += ch + 6;
        slotsContainer_->addAndMakeVisible(*card);
        slotCards_.push_back(std::move(card));
    }
    slotsContainer_->setSize(cw, juce::jmax(y, 120));
    repaint();
}

void ToyBoxRackEditor::timerCallback() {
    latestMeters_ = processor_.getLatestMeters();
    if (auto* rack = processor_.getRackDsp()) {
        for (size_t i = 0; i < slotCards_.size(); ++i) {
            slotCards_[i]->level = rack->getSlotLevel(static_cast<int>(i));
            slotCards_[i]->repaint(240, 14, 54, 14);
        }
    }
    repaint(meterStripRect_);
}

void ToyBoxRackEditor::paint(juce::Graphics& g) {
    const auto accent = lnf_.getAccent();
    g.fillAll(juce::Colour(0xFF141517));
    ToysLookAndFeel::drawBrushedPanel(g, getLocalBounds().toFloat().reduced(5.0f),
                                      juce::Colour(0xFF282B2F), juce::Colour(0xFF1C1E21), accent, 10.0f);

    g.setColour(juce::Colour(0xFFF4F0E7));
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawText("TOYBOX RACK", 20, 14, 240, 26, juce::Justification::centredLeft);

    g.setColour(accent.brighter(0.2f));
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText("8-SLOT MULTI-FX CHAINER  //  REIMAGINES EFFECT RACK", 22, 39, 360, 14, juce::Justification::centredLeft);

    if (!globalBarRect_.isEmpty()) {
        g.setColour(juce::Colours::black.withAlpha(0.28f));
        g.fillRoundedRectangle(globalBarRect_.toFloat(), 7.0f);
        g.setColour(accent.withAlpha(0.35f));
        g.drawRoundedRectangle(globalBarRect_.toFloat(), 7.0f, 1.0f);
    }

    if (!meterStripRect_.isEmpty()) {
        const auto ms = meterStripRect_.toFloat();
        g.setColour(juce::Colour(0xFF0E1012));
        g.fillRoundedRectangle(ms, 4.0f);
        g.setColour(juce::Colour(0xFF7FA66D));
        g.fillRect(ms.getX() + 6.0f, ms.getY() + 6.0f, (ms.getWidth() * 0.42f) * juce::jlimit(0.0f, 1.0f, latestMeters_.inPeakL), 6.0f);
        g.setColour(accent);
        g.fillRect(ms.getX() + ms.getWidth() * 0.52f, ms.getY() + 6.0f, (ms.getWidth() * 0.44f) * juce::jlimit(0.0f, 1.0f, latestMeters_.outPeakL), 6.0f);
    }
}

void ToyBoxRackEditor::resized() {
    const int w = getWidth();
    const int h = getHeight();

    presetBox_.setBounds(w - 520, 18, 175, 25);
    addToyBox_.setBounds(w - 336, 18, 224, 25);
    addBtn_.setBounds(w - 104, 18, 84, 25);

    meterStripRect_ = {18, 56, w - 36, 18};
    const int globalH = 104;
    globalBarRect_ = {18, h - globalH - 14, w - 36, globalH};

    const int n = static_cast<int>(globalCtrls_.size());
    const int cw = (globalBarRect_.getWidth() - 16) / juce::jmax(1, n);
    for (int i = 0; i < n; ++i) {
        auto cell = juce::Rectangle<int>(globalBarRect_.getX() + 8 + i * cw, globalBarRect_.getY() + 8, cw, globalBarRect_.getHeight() - 16).reduced(2, 0);
        auto& gc = globalCtrls_[static_cast<size_t>(i)];
        if (gc.toggle) gc.toggle->setBounds(cell.withSizeKeepingCentre(juce::jmin(cw - 4, 86), 28));
        else if (gc.slider) {
            gc.label->setBounds(cell.removeFromTop(14));
            gc.slider->setBounds(cell);
        }
    }

    viewport_.setBounds(18, 82, w - 36, globalBarRect_.getY() - 92);
    rebuildSlotCards();
}

} // namespace toys::plugin
