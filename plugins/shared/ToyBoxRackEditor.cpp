#include "ToyBoxRackEditor.h"
#include "ToysBuildInfo.h"
#include "ToysReportOverlay.h"

#include <algorithm>
#include <cmath>

namespace toys::plugin {

namespace {
constexpr const char* kSlotDragPrefix = "TOYS_SLOT:";
constexpr int kWalnutW = 18;
constexpr int kRailW = 20;
constexpr int kCollapsedStripH = 66;
} // namespace

// =============================================================================
// SlotsBackdropComponent — renders vented steel blank plates for empty bay space
// =============================================================================
struct ToyBoxRackEditor::SlotsBackdropComponent final : public juce::Component {
    int occupiedBottomY = 0;
    int slotCount = 0;

    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xFF0A0B0D));
        const int h = getHeight();
        if (occupiedBottomY < h - 4) {
            const auto rem = juce::Rectangle<float>(2.0f, static_cast<float>(occupiedBottomY + 2),
                                                    static_cast<float>(getWidth() - 4),
                                                    static_cast<float>(h - occupiedBottomY - 4));
            if (rem.getHeight() >= 24.0f) {
                ToysLookAndFeel::drawVentedBlankPlate(g, rem, slotCount == 0, false);
            }
        }
    }
};

// =============================================================================
// SlotCardComponent — full mounted 19-inch hardware strip w/ inline mini-knobs,
// LedLadderComponent, jewel pilot lamp, drag-and-drop handle, & hinged drawer
// =============================================================================
struct ToyBoxRackEditor::SlotCardComponent final : public juce::Component,
                                                   public juce::DragAndDropTarget {
    struct DragGrip final : public juce::Component,
                            public juce::SettableTooltipClient {
        SlotCardComponent& card;
        explicit DragGrip(SlotCardComponent& c) : card(c) {
            setMouseCursor(juce::MouseCursor::DraggingHandCursor);
            setTooltip("Drag to reorder rack module");
        }
        void paint(juce::Graphics& g) override {
            const auto r = getLocalBounds().toFloat();
            g.setColour(juce::Colour(0xFFC8C0B2).withAlpha(0.55f));
            const float cx = r.getCentreX();
            for (int row = -2; row <= 2; ++row) {
                const float y = r.getCentreY() + static_cast<float>(row) * 5.0f;
                g.fillEllipse(cx - 3.0f, y - 1.2f, 2.4f, 2.4f);
                g.fillEllipse(cx + 0.6f, y - 1.2f, 2.4f, 2.4f);
            }
        }
        void mouseDrag(const juce::MouseEvent&) override {
            card.owner.startDragging(juce::String(kSlotDragPrefix) + juce::String(card.slotIdx), &card);
        }
    };

    struct InlineParam {
        int paramIdx = 0;
        std::unique_ptr<juce::Label> lbl;
        std::unique_ptr<HardwareKnob> knob;
    };

    struct DrawerParam {
        int paramIdx = 0;
        std::unique_ptr<juce::Label> lbl;
        std::unique_ptr<HardwareKnob> knob;
        std::unique_ptr<HardwareComboBox> box;
        std::unique_ptr<HardwareToggleButton> tog;
    };

    ToyBoxRackEditor& owner;
    int slotIdx = 0;
    ToyId toyId = ToyId::Guillotine;
    ToyFaceplateSpec fp;
    bool expanded = false;
    bool dragHoverTop = false;
    bool dragHoverBot = false;

    DragGrip grip;
    juce::ToggleButton bypassBtn{"ON"};
    juce::ToggleButton soloBtn{"S"};
    juce::TextButton upBtn{"^"};
    juce::TextButton downBtn{"v"};
    juce::TextButton expandBtn{"X-MOD"};
    juce::TextButton removeBtn{"x"};

    std::unique_ptr<HardwareKnob> mixKnob;
    juce::Label mixLbl;
    std::unique_ptr<LedLadderComponent> levelLadder;

    std::vector<InlineParam> inlineParams;
    std::vector<DrawerParam> drawerParams;
    std::unique_ptr<InteractiveVizComponent> drawerViz;

    float level = 0.0f;
    bool bypassedCached = false;

    SlotCardComponent(ToyBoxRackEditor& o, int idx, ToyId id, bool isExpanded)
        : owner(o), slotIdx(idx), toyId(id), fp(getToyFaceplateSpec(id)), expanded(isExpanded), grip(*this) {
        auto* rack = owner.processor_.getRackDsp();
        const auto& meta = getToyMetadata(id);
        const auto accent = juce::Colour(0xFF000000u | fp.accentHex);

        addAndMakeVisible(grip);

        bypassedCached = rack && rack->isSlotBypassed(idx);
        bypassBtn.getProperties().set("switchStyle", "pushbutton");
        bypassBtn.getProperties().set("switchColour", static_cast<juce::int64>(fp.accentHex));
        bypassBtn.setToggleState(!bypassedCached, juce::dontSendNotification);
        bypassBtn.setButtonText(bypassedCached ? "BYP" : "ON");
        bypassBtn.setTooltip("Power / Bypass this rack module");
        bypassBtn.onClick = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                const bool on = bypassBtn.getToggleState();
                bypassedCached = !on;
                r->setSlotBypass(slotIdx, bypassedCached);
                bypassBtn.setButtonText(on ? "ON" : "BYP");
                repaint();
            }
        };
        addAndMakeVisible(bypassBtn);

        soloBtn.getProperties().set("switchStyle", "pushbutton");
        soloBtn.getProperties().set("switchColour", static_cast<juce::int64>(0xFFE5A93Bu));
        soloBtn.setToggleState(rack && rack->isSlotSolo(idx), juce::dontSendNotification);
        soloBtn.setTooltip("Solo this rack slot");
        soloBtn.onClick = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                r->setSlotSolo(slotIdx, soloBtn.getToggleState());
            }
        };
        addAndMakeVisible(soloBtn);

        upBtn.setTooltip("Move module up");
        upBtn.onClick = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                if (slotIdx > 0 && r->moveSlot(slotIdx, slotIdx - 1)) {
                    if (owner.expandedSlot_ == slotIdx) owner.expandedSlot_ = slotIdx - 1;
                    owner.processor_.recordStep("Rack moved slot " + juce::String(slotIdx) + " -> " + juce::String(slotIdx - 1));
                    owner.processor_.updateCrashSnapshot();
                    owner.requestRebuildAsync();
                }
            }
        };
        downBtn.setTooltip("Move module down");
        downBtn.onClick = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                if (slotIdx + 1 < r->getSlotCount() && r->moveSlot(slotIdx, slotIdx + 1)) {
                    if (owner.expandedSlot_ == slotIdx) owner.expandedSlot_ = slotIdx + 1;
                    owner.processor_.recordStep("Rack moved slot " + juce::String(slotIdx) + " -> " + juce::String(slotIdx + 1));
                    owner.processor_.updateCrashSnapshot();
                    owner.requestRebuildAsync();
                }
            }
        };

        expandBtn.setButtonText(expanded ? "CLOSE" : "EDIT");
        expandBtn.setTooltip("Unfold/close full module drawer & interactive display");
        expandBtn.onClick = [this] {
            owner.expandedSlot_ = expanded ? -1 : slotIdx;
            owner.requestRebuildAsync();
        };

        removeBtn.setTooltip("Remove module from rack");
        removeBtn.onClick = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                const auto name = juce::String(getToyMetadata(toyId).name);
                r->removeSlot(slotIdx);
                if (owner.expandedSlot_ == slotIdx) owner.expandedSlot_ = -1;
                else if (owner.expandedSlot_ > slotIdx) --owner.expandedSlot_;
                owner.processor_.recordStep("Rack removed slot " + juce::String(slotIdx) + " (" + name + ")");
                owner.processor_.updateCrashSnapshot();
                owner.requestRebuildAsync();
            }
        };

        addAndMakeVisible(upBtn);
        addAndMakeVisible(downBtn);
        addAndMakeVisible(expandBtn);
        addAndMakeVisible(removeBtn);

        // Compact rotary Mix knob (with skew/double-click reset)
        ParamSpec mixSpec;
        mixSpec.id = "slotmix"; mixSpec.name = "Mix"; mixSpec.unit = "";
        mixSpec.kind = ParamKind::Float; mixSpec.minVal = 0.0f; mixSpec.maxVal = 1.0f;
        mixSpec.defaultVal = 1.0f; mixSpec.skew = 1.0f;
        mixLbl.setText("MIX", juce::dontSendNotification);
        mixLbl.setFont(juce::FontOptions(8.0f, juce::Font::bold));
        mixLbl.setJustificationType(juce::Justification::centred);
        mixLbl.setColour(juce::Label::textColourId, juce::Colour(0xFFCFC8BA));
        addAndMakeVisible(mixLbl);

        auto bpmFn = [this] { return owner.processor_.getCurrentBpm(); };

        mixKnob = std::make_unique<HardwareKnob>(mixSpec, "mini", accent, 0u, false);
        mixKnob->setValue(rack ? rack->getSlotMix(idx) : 1.0, juce::dontSendNotification);
        mixKnob->onHoverHint = [this](const juce::String& t) { owner.updateHint(t); };
        mixKnob->getBpmFn = bpmFn;
        mixKnob->onValueChange = [this] {
            if (auto* r = owner.processor_.getRackDsp()) {
                r->setSlotMix(slotIdx, static_cast<float>(mixKnob->getValue()));
            }
        };
        addAndMakeVisible(*mixKnob);

        // Live segmented LED level ladder on every strip
        levelLadder = std::make_unique<LedLadderComponent>(LedLadderComponent::Mode::Level,
                                                           LedLadderComponent::Orientation::Vertical, 10, "");
        addAndMakeVisible(*levelLadder);

        // 3-4 inline mini rotary knobs visible even when collapsed!
        for (int pIdx : fp.inlineRackParams) {
            if (pIdx < 0 || pIdx >= static_cast<int>(meta.params.size())) continue;
            const auto& ps = meta.params[static_cast<size_t>(pIdx)];
            if (ps.kind != ParamKind::Float) continue;
            if (std::strcmp(ps.id, "mix") == 0) continue; // Mix already has dedicated slot mix knob

            InlineParam ip;
            ip.paramIdx = pIdx;
            ip.lbl = std::make_unique<juce::Label>();
            ip.lbl->setText(getShortLabel(ps), juce::dontSendNotification);
            ip.lbl->setFont(juce::FontOptions(7.8f, juce::Font::bold));
            ip.lbl->setJustificationType(juce::Justification::centred);
            ip.lbl->setColour(juce::Label::textColourId, juce::Colour(0xFFDCD5C8));
            addAndMakeVisible(*ip.lbl);

            const auto capCol = getKnobCapColourForParam(toyId, ps);
            ip.knob = std::make_unique<HardwareKnob>(ps, "mini", accent, capCol, false);
            ip.knob->setValue(rack ? rack->getSlotParam(slotIdx, pIdx) : ps.defaultVal, juce::dontSendNotification);
            ip.knob->onHoverHint = [this](const juce::String& t) { owner.updateHint(t); };
            ip.knob->getBpmFn = bpmFn;
            ip.knob->onValueChange = [this, pIdx, k = ip.knob.get()] {
                if (auto* r = owner.processor_.getRackDsp()) {
                    const float v = static_cast<float>(k->getValue());
                    r->setSlotParam(slotIdx, pIdx, v);
                    syncDrawerParam(pIdx, v);
                }
            };
            addAndMakeVisible(*ip.knob);
            inlineParams.push_back(std::move(ip));
            if (inlineParams.size() >= 4) break;
        }

        // Expanded hinged drawer (all params w/ skew, units, dbl-click reset + compact InteractiveViz)
        if (expanded && rack) {
            drawerViz = std::make_unique<InteractiveVizComponent>(toyId, accent);
            drawerViz->setCompact(true);
            drawerViz->getBpmFn = bpmFn;
            drawerViz->getParam = [this](int pi) {
                auto* r = owner.processor_.getRackDsp();
                return r ? r->getSlotParam(slotIdx, pi) : 0.0f;
            };
            drawerViz->setParam = [this](int pi, float v) {
                if (auto* r = owner.processor_.getRackDsp()) {
                    r->setSlotParam(slotIdx, pi, v);
                    syncInlineParam(pi, v);
                    syncDrawerParam(pi, v);
                }
            };
            drawerViz->onHoverHint = [this](const juce::String& t) { owner.updateHint(t); };
            drawerViz->getScopeSamplesFn = [this](float* dst512) { return owner.processor_.copyRecentScopeSamples(dst512); };
            addAndMakeVisible(*drawerViz);

            for (size_t pi = 0; pi < meta.params.size(); ++pi) {
                const auto& ps = meta.params[pi];
                DrawerParam dp;
                dp.paramIdx = static_cast<int>(pi);
                const float cur = rack->getSlotParam(slotIdx, dp.paramIdx);

                dp.lbl = std::make_unique<juce::Label>();
                dp.lbl->setText(getShortLabel(ps), juce::dontSendNotification);
                dp.lbl->setFont(juce::FontOptions(8.8f, juce::Font::bold));
                dp.lbl->setJustificationType(juce::Justification::centred);
                dp.lbl->setColour(juce::Label::textColourId, ps.isXMod ? accent.brighter(0.32f) : juce::Colour(0xFFE0D9CC));
                addAndMakeVisible(*dp.lbl);

                if (ps.kind == ParamKind::Bool) {
                    dp.lbl->setVisible(false);
                    dp.tog = std::make_unique<HardwareToggleButton>(getShortLabel(ps));
                    dp.tog->attachParamSpec(ps);
                    dp.tog->getBpmFn = bpmFn;
                    dp.tog->onHoverHint = [this](const juce::String& t) { owner.updateHint(t); };
                    dp.tog->getProperties().set("switchStyle", getSwitchStyleForParam(ps));
                    dp.tog->getProperties().set("switchColour", static_cast<juce::int64>(getSwitchTintForParam(ps, accent).getARGB()));
                    dp.tog->setToggleState(cur >= 0.5f, juce::dontSendNotification);
                    dp.tog->onClick = [this, piInt = dp.paramIdx, btn = dp.tog.get()] {
                        if (auto* r = owner.processor_.getRackDsp())
                            r->setSlotParam(slotIdx, piInt, btn->getToggleState() ? 1.0f : 0.0f);
                    };
                    addAndMakeVisible(*dp.tog);
                } else if (ps.kind == ParamKind::Choice) {
                    dp.box = std::make_unique<HardwareComboBox>();
                    for (size_t ci = 0; ci < ps.choices.size(); ++ci) {
                        dp.box->addItem(ps.choices[ci], static_cast<int>(ci) + 1);
                    }
                    dp.box->attachParamSpec(ps);
                    dp.box->getBpmFn = bpmFn;
                    dp.box->onHoverHint = [this](const juce::String& t) { owner.updateHint(t); };
                    dp.box->setSelectedId(static_cast<int>(std::round(cur)) + 1, juce::dontSendNotification);
                    dp.box->onChange = [this, piInt = dp.paramIdx, box = dp.box.get()] {
                        if (auto* r = owner.processor_.getRackDsp())
                            r->setSlotParam(slotIdx, piInt, static_cast<float>(box->getSelectedId() - 1));
                    };
                    addAndMakeVisible(*dp.box);
                } else {
                    const auto kStyle = getKnobStyleForParam(toyId, ps, false);
                    const auto capCol = getKnobCapColourForParam(toyId, ps);
                    dp.knob = std::make_unique<HardwareKnob>(ps, kStyle, ps.isXMod ? accent.brighter(0.18f) : accent, capCol, true);
                    dp.knob->setValue(cur, juce::dontSendNotification);
                    dp.knob->onHoverHint = [this](const juce::String& t) { owner.updateHint(t); };
                    dp.knob->getBpmFn = bpmFn;
                    dp.knob->onValueChange = [this, piInt = dp.paramIdx, k = dp.knob.get()] {
                        if (auto* r = owner.processor_.getRackDsp()) {
                            const float v = static_cast<float>(k->getValue());
                            r->setSlotParam(slotIdx, piInt, v);
                            syncInlineParam(piInt, v);
                        }
                    };
                    addAndMakeVisible(*dp.knob);
                }
                drawerParams.push_back(std::move(dp));
            }
        }
    }

    void syncInlineParam(int paramIdx, float val) {
        for (auto& ip : inlineParams) {
            if (ip.paramIdx == paramIdx && ip.knob) {
                ip.knob->setValue(val, juce::dontSendNotification);
            }
        }
    }

    void syncDrawerParam(int paramIdx, float val) {
        for (auto& dp : drawerParams) {
            if (dp.paramIdx == paramIdx) {
                if (dp.knob) dp.knob->setValue(val, juce::dontSendNotification);
                else if (dp.tog) dp.tog->setToggleState(val >= 0.5f, juce::dontSendNotification);
                else if (dp.box) dp.box->setSelectedId(static_cast<int>(std::round(val)) + 1, juce::dontSendNotification);
            }
        }
    }

    int computeDesiredHeight(int cardWidth) const noexcept {
        if (!expanded) return kCollapsedStripH;
        const int innerW = juce::jmax(300, cardWidth - 52);
        const int vizW = innerW >= 540 ? 200 : 0;
        const int gridW = innerW - (vizW > 0 ? (vizW + 12) : 0);
        const int cols = juce::jlimit(4, 8, gridW / 76);
        const int count = static_cast<int>(drawerParams.size());
        const int rows = (count + cols - 1) / juce::jmax(1, cols);
        return kCollapsedStripH + 14 + juce::jmax(rows * 72, vizW > 0 ? 116 : 72);
    }

    // DragAndDropTarget
    bool isInterestedInDragSource(const SourceDetails& src) override {
        return src.description.toString().startsWith(kSlotDragPrefix);
    }

    void itemDragEnter(const SourceDetails& src) override { itemDragMove(src); }

    void itemDragMove(const SourceDetails& src) override {
        const bool isTop = src.localPosition.y < getHeight() / 2;
        if (dragHoverTop != isTop || dragHoverBot != !isTop) {
            dragHoverTop = isTop;
            dragHoverBot = !isTop;
            repaint();
        }
    }

    void itemDragExit(const SourceDetails&) override {
        dragHoverTop = false;
        dragHoverBot = false;
        repaint();
    }

    void itemDropped(const SourceDetails& src) override {
        dragHoverTop = false;
        dragHoverBot = false;
        const auto desc = src.description.toString();
        if (!desc.startsWith(kSlotDragPrefix)) return;
        const int fromIdx = desc.fromFirstOccurrenceOf(kSlotDragPrefix, false, false).getIntValue();
        int toIdx = slotIdx;
        if (fromIdx == toIdx) { repaint(); return; }
        if (auto* r = owner.processor_.getRackDsp()) {
            if (r->moveSlot(fromIdx, toIdx)) {
                if (owner.expandedSlot_ == fromIdx) owner.expandedSlot_ = toIdx;
                owner.processor_.recordStep("Rack reordered slot " + juce::String(fromIdx) + " -> " + juce::String(toIdx));
                owner.processor_.updateCrashSnapshot();
                owner.requestRebuildAsync();
            }
        }
    }

    void paint(juce::Graphics& g) override {
        const auto b = getLocalBounds().toFloat().reduced(1.0f);
        const auto& meta = getToyMetadata(toyId);
        const auto accent = juce::Colour(0xFF000000u | fp.accentHex);

        drawFaceplateBackground(g, b, fp, 5.0f);

        // Integrated rack ears + deterministically rotated #10-32 pan-head screws
        const float earX = 11.0f;
        const float a0 = static_cast<float>(slotIdx) * 0.63f - 0.35f;
        ToysLookAndFeel::drawRackScrew(g, {b.getX() + earX, b.getY() + 14.0f}, 4.5f, a0);
        ToysLookAndFeel::drawRackScrew(g, {b.getRight() - earX, b.getY() + 14.0f}, 4.5f, -a0 + 0.5f);
        ToysLookAndFeel::drawRackScrew(g, {b.getX() + earX, b.getBottom() - 14.0f}, 4.5f, a0 + 1.1f);
        ToysLookAndFeel::drawRackScrew(g, {b.getRight() - earX, b.getBottom() - 14.0f}, 4.5f, -a0 - 0.25f);

        // Dim overlay if bypassed
        if (bypassedCached) {
            g.setColour(juce::Colours::black.withAlpha(0.28f));
            g.fillRoundedRectangle(b.reduced(20.0f, 2.0f), 4.0f);
        }

        // Slot number badge & jewel lamp & title/lineage
        g.setColour(accent.withAlpha(bypassedCached ? 0.35f : 0.92f));
        g.fillRoundedRectangle(40.0f, 11.0f, 24.0f, 18.0f, 3.0f);
        g.setColour(juce::Colour(0xFF141312));
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText("0" + juce::String(slotIdx + 1), 40, 11, 24, 18, juce::Justification::centred);

        const float glow = bypassedCached ? 0.0f : juce::jlimit(0.6f, 1.25f, 0.6f + level * 1.4f);
        ToysLookAndFeel::drawJewelLamp(g, {69.0f, 13.0f, 14.0f, 14.0f}, accent, !bypassedCached, glow);

        g.setColour(juce::Colour(0xFFF2EEE6).withAlpha(bypassedCached ? 0.55f : 0.96f));
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.drawFittedText(juce::String(meta.name).toUpperCase(), 88, 9, 136, 18, juce::Justification::centredLeft, 1, 0.8f);

        g.setColour(juce::Colour(0xFFB8B0A2).withAlpha(0.8f));
        g.setFont(juce::FontOptions(8.5f));
        g.drawFittedText(meta.lineage, 88, 26, 140, 12, juce::Justification::centredLeft, 1, 0.8f);

        // Hinged drawer divider rule when expanded
        if (expanded) {
            g.setColour(juce::Colour(0xFF0A0B0D).withAlpha(0.8f));
            g.drawHorizontalLine(kCollapsedStripH, b.getX() + 22.0f, b.getRight() - 22.0f);
            g.setColour(accent.withAlpha(0.35f));
            g.drawHorizontalLine(kCollapsedStripH + 1, b.getX() + 22.0f, b.getRight() - 22.0f);
        }

        // Drag-and-drop insertion indicator line
        if (dragHoverTop || dragHoverBot) {
            const float ly = dragHoverTop ? 2.0f : static_cast<float>(getHeight() - 3);
            g.setColour(juce::Colour(0xFFE5A93B));
            g.fillRect(22.0f, ly, static_cast<float>(getWidth() - 44), 3.0f);
        }
    }

    void resized() override {
        // Pure relative slicing — zero fragile hardcoded offsets like `w - 604`!
        auto strip = juce::Rectangle<int>(0, 0, getWidth(), kCollapsedStripH);
        strip.removeFromLeft(22);  // left rack ear screws
        strip.removeFromRight(22); // right rack ear screws

        grip.setBounds(strip.removeFromLeft(16).reduced(0, 12));

        // Left identity column (slot badge + bypass/solo row beneath title)
        auto idCol = strip.removeFromLeft(182);
        auto btnRow = idCol.removeFromBottom(24).reduced(2, 2);
        btnRow.removeFromLeft(2);
        bypassBtn.setBounds(btnRow.removeFromLeft(44));
        btnRow.removeFromLeft(4);
        soloBtn.setBounds(btnRow.removeFromLeft(28));

        // Right utility & LED ladder column
        auto rightCol = strip.removeFromRight(170);
        auto ladderArea = rightCol.removeFromLeft(14).reduced(1, 6);
        levelLadder->setBounds(ladderArea);
        rightCol.removeFromLeft(6);
        auto actRow = rightCol.withSizeKeepingCentre(rightCol.getWidth() - 4, 24);
        removeBtn.setBounds(actRow.removeFromRight(24));
        actRow.removeFromRight(3);
        expandBtn.setBounds(actRow.removeFromRight(50));
        actRow.removeFromRight(4);
        downBtn.setBounds(actRow.removeFromRight(24));
        actRow.removeFromRight(2);
        upBtn.setBounds(actRow.removeFromRight(24));

        // Center inline mini-knobs + Mix knob (always visible!)
        auto knobZone = strip.reduced(4, 3);
        const int numInline = static_cast<int>(inlineParams.size());
        const int totalKnobs = numInline + 1;
        const int cellW = juce::jmin(72, knobZone.getWidth() / juce::jmax(1, totalKnobs));
        const int startX = knobZone.getRight() - cellW * totalKnobs;

        for (int i = 0; i < numInline; ++i) {
            auto cell = juce::Rectangle<int>(startX + i * cellW, knobZone.getY(), cellW, knobZone.getHeight()).reduced(2, 0);
            inlineParams[static_cast<size_t>(i)].lbl->setBounds(cell.removeFromTop(12));
            inlineParams[static_cast<size_t>(i)].knob->setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 44), juce::jmin(cell.getHeight(), 44)));
        }
        {
            auto cell = juce::Rectangle<int>(startX + numInline * cellW, knobZone.getY(), cellW, knobZone.getHeight()).reduced(2, 0);
            mixLbl.setBounds(cell.removeFromTop(12));
            mixKnob->setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 44), juce::jmin(cell.getHeight(), 44)));
        }

        // Expanded hinged drawer body
        if (expanded) {
            auto drawer = juce::Rectangle<int>(26, kCollapsedStripH + 6,
                                               juce::jmax(100, getWidth() - 52),
                                               juce::jmax(0, getHeight() - kCollapsedStripH - 12));
            if (drawerViz && drawer.getWidth() >= 540) {
                drawerViz->setVisible(true);
                drawerViz->setBounds(drawer.removeFromRight(200).reduced(2, 4));
                drawer.removeFromRight(10);
            } else if (drawerViz) {
                drawerViz->setVisible(false);
            }

            if (!drawerParams.empty()) {
                const int cols = juce::jlimit(4, 8, drawer.getWidth() / 76);
                const int count = static_cast<int>(drawerParams.size());
                const int cw = drawer.getWidth() / juce::jmax(1, cols);
                const int ch = 72;
                for (int i = 0; i < count; ++i) {
                    const int r = i / cols;
                    const int c = i % cols;
                    auto cell = juce::Rectangle<int>(drawer.getX() + c * cw, drawer.getY() + r * ch, cw, ch).reduced(3, 2);
                    auto& dp = drawerParams[static_cast<size_t>(i)];
                    if (dp.tog) {
                        dp.tog->setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 86), 28));
                    } else if (dp.box) {
                        dp.lbl->setBounds(cell.removeFromTop(13));
                        dp.box->setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 88), 22));
                    } else if (dp.knob) {
                        dp.lbl->setBounds(cell.removeFromTop(13));
                        dp.knob->setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 54), juce::jmin(cell.getHeight(), 56)));
                    }
                }
            }
        }
    }
};

// =============================================================================
// ToyBoxRackEditor
// =============================================================================
ToyBoxRackEditor::ToyBoxRackEditor(ToysPluginProcessor& proc)
    : AudioProcessorEditor(&proc),
      processor_(proc),
      lnf_(0xD48C38) {
    setLookAndFeel(&lnf_);

    // Header preset browser w/ prev/next + Disk Save/Load
    prevPresetBtn_.setTooltip("Previous Rack Preset");
    prevPresetBtn_.onClick = [this] {
        const int n = presetBox_.getNumItems();
        if (n <= 0) return;
        const int curIdx = presetBox_.getSelectedItemIndex();
        const int nextIdx = (curIdx >= 0 ? curIdx - 1 + n : 0) % n;
        const int id = presetBox_.getItemId(nextIdx);
        if (id > 0) presetBox_.setSelectedId(id, juce::sendNotificationSync);
    };
    addAndMakeVisible(prevPresetBtn_);

    presetBox_.onChange = [this] {
        const int selId = presetBox_.getSelectedId();
        if (selId >= 1000) {
            const size_t uIdx = static_cast<size_t>(selId - 1000);
            if (uIdx < userPresets_.size() && processor_.loadUserPreset(userPresets_[uIdx])) {
                expandedSlot_ = 0;
                rebuildSlotCards();
                updateHint("LOADED USER RACK: " + userPresets_[uIdx].getFileNameWithoutExtension());
            }
        } else if (selId >= 1) {
            processor_.loadPresetByIndex(selId - 1);
            expandedSlot_ = 0;
            rebuildSlotCards();
        }
    };
    addAndMakeVisible(presetBox_);
    refreshPresetList();

    nextPresetBtn_.setTooltip("Next Rack Preset");
    nextPresetBtn_.onClick = [this] {
        const int n = presetBox_.getNumItems();
        if (n <= 0) return;
        const int curIdx = presetBox_.getSelectedItemIndex();
        const int nextIdx = (curIdx >= 0 ? curIdx + 1 : 0) % n;
        const int id = presetBox_.getItemId(nextIdx);
        if (id > 0) presetBox_.setSelectedId(id, juce::sendNotificationSync);
    };
    addAndMakeVisible(nextPresetBtn_);

    savePresetBtn_.setTooltip("Save current rack chain as a .toyspreset file on disk");
    savePresetBtn_.onClick = [this] { savePresetAsync(); };
    addAndMakeVisible(savePresetBtn_);

    loadPresetBtn_.setTooltip("Load a rack .toyspreset file from disk");
    loadPresetBtn_.onClick = [this] { loadPresetAsync(); };
    addAndMakeVisible(loadPresetBtn_);

    for (ToyId tid : getIndividualToyIds()) {
        const auto& m = getToyMetadata(tid);
        addToyBox_.addItem(juce::String(m.name) + " (" + m.lineage + ")", static_cast<int>(tid) + 1);
    }
    addToyBox_.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(addToyBox_);

    addBtn_.setTooltip("Mount selected TOY processor into the rack (max 8 slots)");
    addBtn_.onClick = [this] {
        if (auto* r = processor_.getRackDsp()) {
            const int id = addToyBox_.getSelectedId() - 1;
            if (id >= 0 && id < kNumIndividualToys && r->addSlot(static_cast<ToyId>(id))) {
                expandedSlot_ = r->getSlotCount() - 1;
                processor_.recordStep("Rack added slot " + juce::String(getToyMetadata(static_cast<ToyId>(id)).name));
                processor_.updateCrashSnapshot();
                rebuildSlotCards();
                scrollToSlot(expandedSlot_);
            }
        }
    };
    addAndMakeVisible(addBtn_);

    clearBtn_.setTooltip("Clear all mounted modules from the rack");
    clearBtn_.onClick = [this] {
        if (auto* r = processor_.getRackDsp()) {
            r->clearSlots();
            expandedSlot_ = -1;
            processor_.recordStep("Rack cleared all slots");
            processor_.updateCrashSnapshot();
            rebuildSlotCards();
        }
    };
    addAndMakeVisible(clearBtn_);

    reportBtn_.setTooltip("Report a bug or copy setup diagnostics");
    reportBtn_.onClick = [this] { openReportOverlay(); };
    addAndMakeVisible(reportBtn_);

    // Master Console Strip: stereo analog VU pair + Dorrough-style LED ladders
    vuL_ = std::make_unique<AnalogVuMeterComponent>(AnalogVuMeterComponent::Style::VintageAged, "VU L");
    vuR_ = std::make_unique<AnalogVuMeterComponent>(AnalogVuMeterComponent::Style::VintageAged, "VU R");
    dorroughL_ = std::make_unique<LedLadderComponent>(LedLadderComponent::Mode::Level, LedLadderComponent::Orientation::Vertical, 12, "L");
    dorroughR_ = std::make_unique<LedLadderComponent>(LedLadderComponent::Mode::Level, LedLadderComponent::Orientation::Vertical, 12, "R");
    addAndMakeVisible(*vuL_);
    addAndMakeVisible(*vuR_);
    addAndMakeVisible(*dorroughL_);
    addAndMakeVisible(*dorroughR_);

    // Interactive Macro x Recycle XY dub pad wired directly to APVTS
    auto& apvts = processor_.getApvts();
    const auto& meta = processor_.getMetadata();
    xyPad_ = std::make_unique<InteractiveVizComponent>(ToyId::ToyBoxRack, lnf_.getAccent());
    xyPad_->setCompact(true);
    xyPad_->getParam = [&apvts, &meta](int idx) {
        if (idx >= 0 && idx < static_cast<int>(meta.params.size())) {
            if (auto* raw = apvts.getRawParameterValue(meta.params[static_cast<size_t>(idx)].id))
                return raw->load(std::memory_order_relaxed);
        }
        return 0.0f;
    };
    xyPad_->setParam = [&apvts, &meta](int idx, float val) {
        if (idx >= 0 && idx < static_cast<int>(meta.params.size())) {
            if (auto* p = apvts.getParameter(meta.params[static_cast<size_t>(idx)].id))
                p->setValueNotifyingHost(p->convertTo0to1(val));
        }
    };
    xyPad_->beginGesture = [&apvts, &meta](int idx) {
        if (idx >= 0 && idx < static_cast<int>(meta.params.size())) {
            if (auto* p = apvts.getParameter(meta.params[static_cast<size_t>(idx)].id)) p->beginChangeGesture();
        }
    };
    xyPad_->endGesture = [&apvts, &meta](int idx) {
        if (idx >= 0 && idx < static_cast<int>(meta.params.size())) {
            if (auto* p = apvts.getParameter(meta.params[static_cast<size_t>(idx)].id)) p->endChangeGesture();
        }
    };
    xyPad_->onSelectSlot = [this](int sIdx) { scrollToSlot(sIdx); };
    xyPad_->onHoverHint = [this](const juce::String& t) { updateHint(t); };
    xyPad_->getBpmFn = [this] { return processor_.getCurrentBpm(); };
    xyPad_->getScopeSamplesFn = [this](float* dst512) { return processor_.copyRecentScopeSamples(dst512); };
    addAndMakeVisible(*xyPad_);

    // Global Rack & Conditioned Recycle Loop controls (all HardwareKnobs/HardwareToggleButtons w/ locks & BPM)
    for (size_t i = 0; i < meta.params.size(); ++i) {
        const auto& p = meta.params[i];
        const juce::String pid(p.id);
        GlobalCtrl gc;
        gc.paramIdx = static_cast<int>(i);
        gc.spec = &p;
        gc.label = std::make_unique<juce::Label>();
        gc.label->setText(getShortLabel(p), juce::dontSendNotification);
        gc.label->setFont(juce::FontOptions(8.5f, juce::Font::bold));
        gc.label->setJustificationType(juce::Justification::centred);
        gc.label->setColour(juce::Label::textColourId, p.isXMod ? lnf_.getAccent().brighter(0.32f) : juce::Colour(0xFFE0D9CC));
        addAndMakeVisible(*gc.label);

        auto bpmFn = [this] { return processor_.getCurrentBpm(); };
        auto isLockedFn = [this, pid] { return processor_.isParamLocked(pid); };
        auto setLockedFn = [this, pid](bool lk) {
            processor_.setParamLocked(pid, lk);
            syncLockBadges();
        };
        auto unlockAllFn = [this] {
            processor_.clearLockedParams();
            syncLockBadges();
        };
        auto beginGestFn = [&apvts, pid] {
            if (auto* param = apvts.getParameter(pid)) param->beginChangeGesture();
        };
        auto endGestFn = [&apvts, pid] {
            if (auto* param = apvts.getParameter(pid)) param->endChangeGesture();
        };

        if (p.kind == ParamKind::Bool) {
            gc.label->setVisible(false);
            gc.toggle = std::make_unique<HardwareToggleButton>(getShortLabel(p));
            gc.toggle->attachParamSpec(p);
            gc.toggle->getProperties().set("switchStyle", getSwitchStyleForParam(p));
            gc.toggle->getProperties().set("switchColour", static_cast<juce::int64>(getSwitchTintForParam(p, lnf_.getAccent()).getARGB()));
            gc.toggle->onHoverHint = [this](const juce::String& t) { updateHint(t); };
            gc.toggle->getBpmFn = bpmFn;
            gc.toggle->isLockedFn = isLockedFn;
            gc.toggle->setLockedFn = setLockedFn;
            gc.toggle->unlockAllFn = unlockAllFn;
            gc.toggle->beginGestureFn = beginGestFn;
            gc.toggle->endGestureFn = endGestFn;
            gc.btnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, p.id, *gc.toggle);
            addAndMakeVisible(*gc.toggle);
        } else {
            const auto kAccent = p.isXMod ? juce::Colour(0xFFE5A93B) : lnf_.getAccent();
            gc.knob = std::make_unique<HardwareKnob>(p, "collet", kAccent, 0u, true);
            gc.knob->onHoverHint = [this](const juce::String& t) { updateHint(t); };
            gc.knob->getBpmFn = bpmFn;
            gc.knob->isLockedFn = isLockedFn;
            gc.knob->setLockedFn = setLockedFn;
            gc.knob->unlockAllFn = unlockAllFn;
            gc.knob->beginGestureFn = beginGestFn;
            gc.knob->endGestureFn = endGestFn;
            gc.sliderAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, p.id, *gc.knob);
            addAndMakeVisible(*gc.knob);
        }
        globalCtrls_.push_back(std::move(gc));
    }

    syncLockBadges();
    slotsContainer_ = std::make_unique<SlotsBackdropComponent>();
    viewport_.setViewedComponent(slotsContainer_.get(), false);
    viewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport_);

    activeHint_ = "19-INCH MODULAR RACK  ·  Drag grips to reorder · Inline knobs stay live even when collapsed · Macro × Recycle XY pad below";
    lastTickSec_ = juce::Time::getMillisecondCounterHiRes() * 0.001;

    reportOverlay_ = std::make_unique<ToysReportOverlay>(processor_);
    addChildComponent(*reportOverlay_);

    setResizable(true, true);
    setResizeLimits(820, 560, 1440, 960);
    setSize(1040, 720);
    rebuildSlotCards();
    processor_.recordStep("Opened ToyBox Rack editor");
    startTimerHz(30);
}

ToyBoxRackEditor::~ToyBoxRackEditor() {
    processor_.recordStep("Closed ToyBox Rack editor");
    stopTimer();
    reportOverlay_.reset();
    setLookAndFeel(nullptr);
}

void ToyBoxRackEditor::openReportOverlay() {
    if (reportOverlay_) {
        reportOverlay_->open();
    }
}

void ToyBoxRackEditor::refreshPresetList(int selectUserIdx) {
    const auto& rackPresets = ToyBoxRackProcessor::getRackPresets();
    presetBox_.clear(juce::dontSendNotification);
    for (int i = 0; i < static_cast<int>(rackPresets.size()); ++i) {
        presetBox_.addItem(rackPresets[static_cast<size_t>(i)].name, i + 1);
    }
    userPresets_ = processor_.scanUserPresets();
    if (!userPresets_.empty()) {
        presetBox_.addSectionHeading("User Racks");
        for (int i = 0; i < static_cast<int>(userPresets_.size()); ++i) {
            presetBox_.addItem(userPresets_[static_cast<size_t>(i)].getFileNameWithoutExtension(), 1000 + i);
        }
    }
    if (selectUserIdx >= 0 && selectUserIdx < static_cast<int>(userPresets_.size())) {
        presetBox_.setSelectedId(1000 + selectUserIdx, juce::dontSendNotification);
    } else if (!rackPresets.empty()) {
        presetBox_.setSelectedId(juce::jlimit(1, static_cast<int>(rackPresets.size()), processor_.getCurrentProgram() + 1),
                                 juce::dontSendNotification);
    }
}

void ToyBoxRackEditor::savePresetAsync() {
    auto dir = processor_.getUserPresetDirectory();
    dir.createDirectory();
    const auto defaultFile = dir.getChildFile("MyRack.toyspreset");
    fileChooser_ = std::make_unique<juce::FileChooser>("Save ToyBox Rack Preset", defaultFile, "*.toyspreset");
    juce::Component::SafePointer<ToyBoxRackEditor> safe(this);
    fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                                  juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe](const juce::FileChooser& fc) {
                                  if (safe == nullptr) return;
                                  const auto f = fc.getResult();
                                  if (f != juce::File{}) {
                                      if (safe->processor_.saveUserPreset(f)) {
                                          safe->refreshPresetList();
                                          safe->updateHint("SAVED RACK PRESET: " + f.getFileName());
                                      } else {
                                          safe->updateHint("FAILED TO SAVE RACK PRESET");
                                      }
                                  }
                                  safe->fileChooser_.reset();
                              });
}

void ToyBoxRackEditor::loadPresetAsync() {
    auto dir = processor_.getUserPresetDirectory();
    dir.createDirectory();
    fileChooser_ = std::make_unique<juce::FileChooser>("Load ToyBox Rack Preset", dir, "*.toyspreset");
    juce::Component::SafePointer<ToyBoxRackEditor> safe(this);
    fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe](const juce::FileChooser& fc) {
                                  if (safe == nullptr) return;
                                  const auto f = fc.getResult();
                                  if (f != juce::File{}) {
                                      if (safe->processor_.loadUserPreset(f)) {
                                          safe->expandedSlot_ = 0;
                                          safe->rebuildSlotCards();
                                          safe->refreshPresetList();
                                          safe->updateHint("LOADED RACK PRESET: " + f.getFileNameWithoutExtension());
                                      } else {
                                          safe->updateHint("INVALID OR MISMATCHED .TOYSPRESET FILE");
                                      }
                                  }
                                  safe->fileChooser_.reset();
                              });
}

void ToyBoxRackEditor::updateHint(const juce::String& text) {
    const juce::String next = text.isNotEmpty()
                                  ? text
                                  : juce::String("19-INCH MODULAR RACK  ·  Drag grips to reorder · Wheel=adjust · Shift=5× fine · Mid/Alt/Dbl=reset · Right-click=menu");
    if (next != activeHint_) {
        activeHint_ = next;
        repaint(hintBarRect_);
    }
}

void ToyBoxRackEditor::syncLockBadges() {
    for (auto& gc : globalCtrls_) {
        if (!gc.spec) continue;
        const bool locked = processor_.isParamLocked(gc.spec->id);
        if (gc.knob) gc.knob->setLockedState(locked);
        if (gc.toggle) gc.toggle->setLockedState(locked);
    }
}

void ToyBoxRackEditor::requestRebuildAsync() {
    juce::Component::SafePointer<ToyBoxRackEditor> safe(this);
    juce::MessageManager::callAsync([safe] {
        if (safe != nullptr) safe->rebuildSlotCards();
    });
}

void ToyBoxRackEditor::scrollToSlot(int slotIdx) {
    if (slotIdx < 0 || slotIdx >= static_cast<int>(slotCards_.size())) return;
    expandedSlot_ = slotIdx;
    rebuildSlotCards();
    if (slotIdx < static_cast<int>(slotCards_.size())) {
        viewport_.setViewPosition(0, juce::jmax(0, slotCards_[static_cast<size_t>(slotIdx)]->getY() - 4));
    }
}

void ToyBoxRackEditor::rebuildSlotCards() {
    slotCards_.clear();
    slotsContainer_->removeAllChildren();
    auto* rack = processor_.getRackDsp();
    if (!rack) return;

    const int n = rack->getSlotCount();
    for (int i = 0; i < n; ++i) {
        const ToyId tid = rack->getSlotToyId(i);
        const bool exp = (i == expandedSlot_);
        auto card = std::make_unique<SlotCardComponent>(*this, i, tid, exp);
        slotsContainer_->addAndMakeVisible(*card);
        slotCards_.push_back(std::move(card));
    }
    slotsContainer_->slotCount = n;
    layoutSlotCards();
    repaint();
}

void ToyBoxRackEditor::layoutSlotCards() {
    if (!slotsContainer_) return;
    const int cw = juce::jmax(640, viewport_.getMaximumVisibleWidth() - 4);
    int y = 4;
    for (auto& card : slotCards_) {
        const int ch = card->computeDesiredHeight(cw);
        card->setBounds(0, y, cw, ch);
        y += ch + 5;
    }
    slotsContainer_->occupiedBottomY = y;
    slotsContainer_->setSize(cw, juce::jmax(y, viewport_.getHeight()));
    slotsContainer_->repaint();
}

void ToyBoxRackEditor::timerCallback() {
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = static_cast<float>(juce::jlimit(0.001, 0.1, now - lastTickSec_));
    lastTickSec_ = now;

    latestMeters_ = processor_.getLatestMeters();

    // Update stereo Master Console VU needles & Dorrough LED ladders
    vuL_->setLevel(latestMeters_.outRmsL, latestMeters_.outPeakL);
    vuR_->setLevel(latestMeters_.outRmsR, latestMeters_.outPeakR);
    vuL_->step(dt);
    vuR_->step(dt);

    dorroughL_->setAverageAndPeak(latestMeters_.outRmsL, latestMeters_.outPeakL);
    dorroughR_->setAverageAndPeak(latestMeters_.outRmsR, latestMeters_.outPeakR);
    dorroughL_->step(dt);
    dorroughR_->step(dt);

    // Update mounted slot LED ladders & drawer scopes
    std::array<float, kMaxRackSlots> sLevels{};
    if (auto* rack = processor_.getRackDsp()) {
        for (size_t i = 0; i < slotCards_.size(); ++i) {
            const float lv = rack->getSlotLevel(static_cast<int>(i));
            if (i < kMaxRackSlots) sLevels[i] = lv;
            auto& card = *slotCards_[i];
            card.level = lv;
            if (card.levelLadder) {
                card.levelLadder->setLevel(lv);
                card.levelLadder->step(dt);
            }
            if (card.drawerViz && card.drawerViz->isVisible()) {
                card.drawerViz->setMeters(latestMeters_);
            }
        }
    }
    xyPad_->setSlotLevels(sLevels);
    xyPad_->setMeters(latestMeters_);
}

void ToyBoxRackEditor::paint(juce::Graphics& g) {
    const auto accent = lnf_.getAccent();
    g.fillAll(juce::Colour(0xFF0E0F11));

    // Top Header Bridge (brushed gunmetal anodized panel)
    ToysLookAndFeel::drawBrushedFaceplate(g, headerRect_.toFloat(),
                                          juce::Colour(0xFF2B2E33), juce::Colour(0xFF1A1C20), accent, 6.0f, true);

    ToysLookAndFeel::drawJewelLamp(g, {static_cast<float>(headerRect_.getX() + 14), static_cast<float>(headerRect_.getCentreY() - 8), 16.0f, 16.0f},
                                   accent, true, 0.95f);

    const int titleSpace = juce::jmax(100, (prevPresetBtn_.getX() - 8) - (headerRect_.getX() + 38));
    const bool showPlaque = titleSpace >= 175;
    const int plaqueW = showPlaque ? 42 : 0;
    const int titleMaxW = titleSpace - (showPlaque ? (plaqueW + 6) : 0);

    g.setColour(juce::Colour(0xFFF2EEE6));
    g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
    g.drawFittedText("TOYBOX RACK", headerRect_.getX() + 38, headerRect_.getY() + 6, titleMaxW, 22,
                     juce::Justification::centredLeft, 1, 0.78f);
    g.setColour(accent.brighter(0.24f));
    g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
    g.drawFittedText("19-INCH 8-SLOT CHASSIS  //  EFFECT RACK", headerRect_.getX() + 39, headerRect_.getY() + 28,
                     titleMaxW, 12, juce::Justification::centredLeft, 1, 0.72f);

    if (showPlaque) {
        const auto plaque = juce::Rectangle<float>(static_cast<float>(prevPresetBtn_.getX() - plaqueW - 8),
                                                   static_cast<float>(headerRect_.getCentreY() - 9),
                                                   static_cast<float>(plaqueW), 18.0f);
        g.setColour(juce::Colour(0xFF121316));
        g.fillRoundedRectangle(plaque, 3.0f);
        g.setColour(accent.withAlpha(0.55f));
        g.drawRoundedRectangle(plaque, 3.0f, 0.9f);
        g.setColour(juce::Colour(0xFFE6C882));
        g.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 9.5f, juce::Font::bold));
        g.drawText("TYRK", plaque.toNearestInt(), juce::Justification::centred);
    }

    // 19-Inch Cabinet Walnut Side Cheeks & Punched Anodized Rails flanking viewport_
    if (!cabinetRect_.isEmpty()) {
        const float ch = static_cast<float>(cabinetRect_.getHeight());
        const float cy = static_cast<float>(cabinetRect_.getY());
        const float cx = static_cast<float>(cabinetRect_.getX());
        const float cr = static_cast<float>(cabinetRect_.getRight());

        ToysLookAndFeel::drawWalnutRail(g, {cx, cy, static_cast<float>(kWalnutW), ch}, true);
        ToysLookAndFeel::drawWalnutRail(g, {cr - kWalnutW, cy, static_cast<float>(kWalnutW), ch}, false);
        ToysLookAndFeel::drawAnodizedRail(g, {cx + kWalnutW, cy, static_cast<float>(kRailW), ch}, true, 42.0f);
        ToysLookAndFeel::drawAnodizedRail(g, {cr - kWalnutW - kRailW, cy, static_cast<float>(kRailW), ch}, false, 42.0f);
    }

    // Master Console Strip (Bottom 19-inch bridge)
    if (!masterStripRect_.isEmpty()) {
        const auto ms = masterStripRect_.toFloat();
        ToysLookAndFeel::drawBrushedFaceplate(g, ms,
                                              juce::Colour(0xFF282B30), juce::Colour(0xFF17191D), accent, 6.0f, true);
        if (dorroughR_ && xyPad_) {
            const float wellX = static_cast<float>(dorroughR_->getRight() + 6);
            const float wellR = static_cast<float>(xyPad_->getX() - 6);
            if (wellR > wellX + 40.0f) {
                ToysLookAndFeel::drawRecessedWell(g, {wellX, ms.getY() + 4.0f, wellR - wellX, ms.getHeight() - 8.0f}, 5.0f);
            }
        }
        ToysLookAndFeel::drawRackScrew(g, {ms.getX() + 10.0f, ms.getY() + 12.0f}, 4.2f, 0.3f);
        ToysLookAndFeel::drawRackScrew(g, {ms.getRight() - 10.0f, ms.getY() + 12.0f}, 4.2f, -0.6f);
        ToysLookAndFeel::drawRackScrew(g, {ms.getX() + 10.0f, ms.getBottom() - 12.0f}, 4.2f, 1.0f);
        ToysLookAndFeel::drawRackScrew(g, {ms.getRight() - 10.0f, ms.getBottom() - 12.0f}, 4.2f, -0.2f);
    }

    // Bottom Hint Bar
    if (!hintBarRect_.isEmpty()) {
        const auto hb = hintBarRect_.toFloat();
        g.setColour(juce::Colour(0xFF0C0D10).withAlpha(0.94f));
        g.fillRoundedRectangle(hb, 3.5f);
        g.setColour(juce::Colours::black.withAlpha(0.85f));
        g.drawRoundedRectangle(hb, 3.5f, 0.9f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.08f));
        g.drawRoundedRectangle(hb.reduced(0.8f), 3.0f, 0.65f);
        const auto hintInner = hintBarRect_.reduced(10, 1);
        g.setColour(juce::Colour(0xFFD0C9BC));
        g.setFont(juce::FontOptions(10.0f));
        g.drawFittedText(activeHint_, hintInner.withTrimmedRight(180), juce::Justification::centredLeft, 1, 0.85f);
        g.setColour(juce::Colour(0xFF8A8376));
        g.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 9.5f, juce::Font::plain));
        g.drawFittedText(toys::buildInfo::buildLine(), hintInner.withTrimmedLeft(juce::jmax(0, hintInner.getWidth() - 176)),
                         juce::Justification::centredRight, 1, 0.8f);
    }
}

void ToyBoxRackEditor::resized() {
    auto b = getLocalBounds().reduced(6, 6);

    // Header Bar (48px)
    headerRect_ = b.removeFromTop(48);
    {
        auto hr = headerRect_.reduced(10, 10);
        hr.removeFromLeft(214);
        reportBtn_.setBounds(hr.removeFromRight(52));
        hr.removeFromRight(6);
        clearBtn_.setBounds(hr.removeFromRight(42));
        hr.removeFromRight(3);
        addBtn_.setBounds(hr.removeFromRight(64));
        hr.removeFromRight(3);
        const int addW = juce::jlimit(110, 196, hr.getWidth() * 32 / 100);
        addToyBox_.setBounds(hr.removeFromRight(addW));
        hr.removeFromRight(6);
        loadPresetBtn_.setBounds(hr.removeFromRight(38));
        hr.removeFromRight(2);
        savePresetBtn_.setBounds(hr.removeFromRight(38));
        hr.removeFromRight(4);
        nextPresetBtn_.setBounds(hr.removeFromRight(22));
        prevPresetBtn_.setBounds(hr.removeFromLeft(22));
        presetBox_.setBounds(hr.reduced(2, 0));
    }

    if (reportOverlay_) {
        reportOverlay_->setBounds(getLocalBounds());
    }

    b.removeFromTop(4);

    // Hint bar (22px)
    hintBarRect_ = b.removeFromBottom(22);
    b.removeFromBottom(4);

    // Master Console Strip (136px)
    masterStripRect_ = b.removeFromBottom(136);
    {
        auto ms = masterStripRect_.reduced(18, 6);
        // Left: Stereo VU pair + Dorrough-style LED ladders
        const int meterW = getWidth() < 900 ? 150 : 186;
        auto leftM = ms.removeFromLeft(meterW);
        dorroughR_->setBounds(leftM.removeFromRight(12));
        leftM.removeFromRight(3);
        dorroughL_->setBounds(leftM.removeFromRight(12));
        leftM.removeFromRight(6);
        const int vuH = (leftM.getHeight() - 6) / 2;
        vuL_->setBounds(leftM.removeFromTop(vuH));
        leftM.removeFromTop(6);
        vuR_->setBounds(leftM);

        ms.removeFromLeft(12);

        // Right: Interactive Macro x Recycle XY dub pad
        const int xyW = getWidth() < 900 ? 156 : 196;
        xyPad_->setBounds(ms.removeFromRight(xyW));
        ms.removeFromRight(12);

        // Center: 11 APVTS controls in 2 neat balanced rows (5 top + 6 bottom)
        const int n = static_cast<int>(globalCtrls_.size());
        const int row1Count = juce::jmin(5, n);
        const int row2Count = juce::jmax(0, n - row1Count);
        auto row1 = ms.removeFromTop(ms.getHeight() / 2);
        auto row2 = ms;

        auto layoutRow = [this](int start, int count, juce::Rectangle<int> rowRect) {
            if (count <= 0) return;
            const int cw = rowRect.getWidth() / count;
            for (int k = 0; k < count; ++k) {
                auto cell = juce::Rectangle<int>(rowRect.getX() + k * cw, rowRect.getY(), cw, rowRect.getHeight()).reduced(2, 0);
                auto& gc = globalCtrls_[static_cast<size_t>(start + k)];
                if (gc.toggle) {
                    gc.toggle->setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 78), 26));
                } else if (gc.knob) {
                    gc.label->setBounds(cell.removeFromTop(11));
                    gc.knob->setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 56), juce::jmin(cell.getHeight(), 50)));
                }
            }
        };
        layoutRow(0, row1Count, row1);
        layoutRow(row1Count, row2Count, row2);
    }

    b.removeFromBottom(4);

    // Center 19-Inch Cabinet Bay flanking viewport_
    cabinetRect_ = b;
    const int sideMargin = kWalnutW + kRailW;
    viewport_.setBounds(cabinetRect_.getX() + sideMargin,
                        cabinetRect_.getY() + 2,
                        juce::jmax(200, cabinetRect_.getWidth() - sideMargin * 2),
                        juce::jmax(100, cabinetRect_.getHeight() - 4));

    // NON-DESTRUCTIVE resize: reposition existing slot cards without rebuilding!
    layoutSlotCards();
}

} // namespace toys::plugin
