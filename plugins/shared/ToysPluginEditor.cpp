#include "ToysPluginEditor.h"
#include "ToysBuildInfo.h"
#include "ToysReportOverlay.h"

#include <algorithm>
#include <cmath>

namespace toys::plugin {

ToysPluginEditor::ToysPluginEditor(ToysPluginProcessor& proc)
    : AudioProcessorEditor(&proc),
      processor_(proc),
      faceplate_(getToyFaceplateSpec(proc.getToyId())),
      lnf_(faceplate_.accentHex) {
    setLookAndFeel(&lnf_);

    const auto& meta = processor_.getMetadata();
    const auto accent = lnf_.getAccent();

    // Zone 1: Preset prev/next + ComboBox + Disk Save/Load
    prevPresetBtn_.setTooltip("Previous Preset");
    prevPresetBtn_.onClick = [this] { selectPresetOffset(-1); };
    addAndMakeVisible(prevPresetBtn_);

    presetBox_.setTextWhenNothingSelected("Factory Presets");
    presetBox_.onChange = [this] {
        const int selId = presetBox_.getSelectedId();
        if (selId >= 1000) {
            const size_t uIdx = static_cast<size_t>(selId - 1000);
            if (uIdx < userPresets_.size() && processor_.loadUserPreset(userPresets_[uIdx])) {
                updateHint("LOADED USER PRESET: " + userPresets_[uIdx].getFileNameWithoutExtension());
                repaint();
            }
        } else if (selId >= 1) {
            processor_.loadPresetByIndex(selId - 1);
        }
    };
    addAndMakeVisible(presetBox_);
    refreshPresetList();

    nextPresetBtn_.setTooltip("Next Preset");
    nextPresetBtn_.onClick = [this] { selectPresetOffset(1); };
    addAndMakeVisible(nextPresetBtn_);

    savePresetBtn_.setTooltip("Save current state as a .toyspreset file on disk");
    savePresetBtn_.onClick = [this] { savePresetAsync(); };
    addAndMakeVisible(savePresetBtn_);

    loadPresetBtn_.setTooltip("Load a .toyspreset file from disk");
    loadPresetBtn_.onClick = [this] { loadPresetAsync(); };
    addAndMakeVisible(loadPresetBtn_);

    // Dual A | B LED indicators + Copy
    processor_.saveSnapshotAB(false);
    processor_.saveSnapshotAB(true);

    btnA_.getProperties().set("switchStyle", "pushbutton");
    btnA_.getProperties().set("switchColour", static_cast<juce::int64>(0xFFE5A93Bu));
    btnA_.setClickingTogglesState(false);
    btnA_.setToggleState(true, juce::dontSendNotification);
    btnA_.setTooltip("Recall Snapshot A");
    btnA_.onClick = [this] { switchAB(false); };
    addAndMakeVisible(btnA_);

    btnB_.getProperties().set("switchStyle", "pushbutton");
    btnB_.getProperties().set("switchColour", static_cast<juce::int64>(0xFFE5A93Bu));
    btnB_.setClickingTogglesState(false);
    btnB_.setToggleState(false, juce::dontSendNotification);
    btnB_.setTooltip("Recall Snapshot B");
    btnB_.onClick = [this] { switchAB(true); };
    addAndMakeVisible(btnB_);

    copyAbBtn_.setTooltip("Copy active snapshot into the alternate A/B slot");
    copyAbBtn_.onClick = [this] {
        processor_.saveSnapshotAB(!viewingB_);
        updateHint(viewingB_ ? "COPIED STATE B  →  STATE A" : "COPIED STATE A  →  STATE B");
    };
    addAndMakeVisible(copyAbBtn_);

    bypassBtn_.getProperties().set("switchStyle", "pushbutton");
    bypassBtn_.getProperties().set("switchColour", static_cast<juce::int64>(0xFFE5A93Bu));
    bypassBtn_.setClickingTogglesState(true);
    bypassBtn_.setTooltip("Bypass this plugin (smooth 5 ms crossfade)");
    bypassBtn_.onClick = [this] {
        const bool bp = bypassBtn_.getToggleState();
        bypassBtn_.setButtonText(bp ? "BYPD" : "BYPASS");
        lastBypassed_ = bp;
        updateHint(bp ? "PLUGIN BYPASSED (DRY SIGNAL)" : "PLUGIN ACTIVE");
        repaint(headerRect_);
    };
    addAndMakeVisible(bypassBtn_);
    if (processor_.getApvts().getParameter("host_bypass") != nullptr) {
        bypassAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor_.getApvts(), "host_bypass", bypassBtn_);
        lastBypassed_ = bypassBtn_.getToggleState();
        bypassBtn_.setButtonText(lastBypassed_ ? "BYPD" : "BYPASS");
    }

    reportBtn_.setTooltip("Report a bug or copy setup diagnostics");
    reportBtn_.onClick = [this] { openReportOverlay(); };
    addAndMakeVisible(reportBtn_);

    // Zone 2: Interactive Direct-Manipulation Display + Ballistic VU & LED Ladders
    inMeterL_ = std::make_unique<LedLadderComponent>(LedLadderComponent::Mode::Level, LedLadderComponent::Orientation::Vertical, 12, "IL");
    inMeterR_ = std::make_unique<LedLadderComponent>(LedLadderComponent::Mode::Level, LedLadderComponent::Orientation::Vertical, 12, "IR");
    addAndMakeVisible(*inMeterL_);
    addAndMakeVisible(*inMeterR_);

    viz_ = std::make_unique<InteractiveVizComponent>(processor_.getToyId(), accent);
    auto& apvts = processor_.getApvts();
    viz_->getParam = [&apvts, &meta](int idx) {
        if (idx >= 0 && idx < static_cast<int>(meta.params.size())) {
            if (auto* raw = apvts.getRawParameterValue(meta.params[static_cast<size_t>(idx)].id)) {
                return raw->load(std::memory_order_relaxed);
            }
        }
        return 0.0f;
    };
    viz_->setParam = [&apvts, &meta](int idx, float val) {
        if (idx >= 0 && idx < static_cast<int>(meta.params.size())) {
            if (auto* p = apvts.getParameter(meta.params[static_cast<size_t>(idx)].id)) {
                p->setValueNotifyingHost(p->convertTo0to1(val));
            }
        }
    };
    viz_->beginGesture = [&apvts, &meta](int idx) {
        if (idx >= 0 && idx < static_cast<int>(meta.params.size())) {
            if (auto* p = apvts.getParameter(meta.params[static_cast<size_t>(idx)].id)) p->beginChangeGesture();
        }
    };
    viz_->endGesture = [&apvts, &meta](int idx) {
        if (idx >= 0 && idx < static_cast<int>(meta.params.size())) {
            if (auto* p = apvts.getParameter(meta.params[static_cast<size_t>(idx)].id)) p->endChangeGesture();
        }
    };
    viz_->onHoverHint = [this](const juce::String& txt) { updateHint(txt); };
    viz_->getBpmFn = [this] { return processor_.getCurrentBpm(); };
    viz_->getScopeSamplesFn = [this](float* dst512) { return processor_.copyRecentScopeSamples(dst512); };
    addAndMakeVisible(*viz_);

    // Right meter bay per faceplate archetype
    if (faceplate_.meter == MeterArchetype::LedGr) {
        auxLadder_ = std::make_unique<LedLadderComponent>(LedLadderComponent::Mode::GainReduction, LedLadderComponent::Orientation::Vertical, 12, "GR");
        addAndMakeVisible(*auxLadder_);
    } else {
        const auto vuStyle = (faceplate_.meter == MeterArchetype::BbcBlack)
                                 ? AnalogVuMeterComponent::Style::BbcBlack
                                 : (faceplate_.meter == MeterArchetype::WestonBuff
                                        ? AnalogVuMeterComponent::Style::WestonBuff
                                        : AnalogVuMeterComponent::Style::VintageAged);
        vuMeter_ = std::make_unique<AnalogVuMeterComponent>(vuStyle, faceplate_.meter == MeterArchetype::BbcBlack ? "PPM" : "VU");
        addAndMakeVisible(*vuMeter_);
    }
    outMeterL_ = std::make_unique<LedLadderComponent>(LedLadderComponent::Mode::Level, LedLadderComponent::Orientation::Vertical, 12, "OL");
    outMeterR_ = std::make_unique<LedLadderComponent>(LedLadderComponent::Mode::Level, LedLadderComponent::Orientation::Vertical, 12, "OR");
    addAndMakeVisible(*outMeterL_);
    addAndMakeVisible(*outMeterR_);

    // Zone 3 & 4: Core controls & hinged X-MOD controls
    xmodLatchBtn_.setTooltip("Fold or expand the X-MOD creative upgrade tray");
    xmodLatchBtn_.onClick = [this] {
        xmodOpen_ = !xmodOpen_;
        xmodLatchBtn_.setButtonText(xmodOpen_ ? "X-MOD -" : "X-MOD +");
        for (auto& c : xmodControls_) {
            if (c->label) c->label->setVisible(xmodOpen_ && c->toggle == nullptr);
            if (c->knob) c->knob->setVisible(xmodOpen_);
            if (c->toggle) c->toggle->setVisible(xmodOpen_);
            if (c->combo) c->combo->setVisible(xmodOpen_);
        }
        resized();
        repaint();
    };
    xmodLatchBtn_.setButtonText("X-MOD -");
    addAndMakeVisible(xmodLatchBtn_);

    for (size_t i = 0; i < meta.params.size(); ++i) {
        const auto& p = meta.params[i];
        const juce::String pid(p.id);
        auto ctrl = std::make_unique<ParamControl>();
        ctrl->paramIdx = static_cast<int>(i);
        ctrl->spec = &p;
        ctrl->isHero = std::find(faceplate_.heroParams.begin(), faceplate_.heroParams.end(), static_cast<int>(i))
                       != faceplate_.heroParams.end();

        auto lbl = std::make_unique<juce::Label>();
        lbl->setText(getShortLabel(p), juce::dontSendNotification);
        lbl->setJustificationType(juce::Justification::centred);
        lbl->setFont(juce::FontOptions(ctrl->isHero ? 10.5f : 9.5f, juce::Font::bold));
        lbl->setColour(juce::Label::textColourId,
                       p.isXMod ? accent.brighter(0.32f) : juce::Colour(0xFFE4DDD0));
        addAndMakeVisible(*lbl);
        ctrl->label = std::move(lbl);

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
            ctrl->label->setVisible(false);
            auto btn = std::make_unique<HardwareToggleButton>(getShortLabel(p));
            btn->attachParamSpec(p);
            btn->getProperties().set("switchStyle", getSwitchStyleForParam(p));
            btn->getProperties().set("switchColour", static_cast<juce::int64>(getSwitchTintForParam(p, accent).getARGB()));
            btn->onHoverHint = [this](const juce::String& txt) { updateHint(txt); };
            btn->getBpmFn = bpmFn;
            btn->isLockedFn = isLockedFn;
            btn->setLockedFn = setLockedFn;
            btn->unlockAllFn = unlockAllFn;
            btn->beginGestureFn = beginGestFn;
            btn->endGestureFn = endGestFn;
            ctrl->btnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, p.id, *btn);
            addAndMakeVisible(*btn);
            ctrl->toggle = std::move(btn);
        } else if (p.kind == ParamKind::Choice) {
            auto box = std::make_unique<HardwareComboBox>();
            for (size_t ci = 0; ci < p.choices.size(); ++ci) {
                box->addItem(p.choices[ci], static_cast<int>(ci) + 1);
            }
            box->attachParamSpec(p);
            box->onHoverHint = [this](const juce::String& txt) { updateHint(txt); };
            box->getBpmFn = bpmFn;
            box->isLockedFn = isLockedFn;
            box->setLockedFn = setLockedFn;
            box->unlockAllFn = unlockAllFn;
            box->beginGestureFn = beginGestFn;
            box->endGestureFn = endGestFn;
            ctrl->comboAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, p.id, *box);
            addAndMakeVisible(*box);
            ctrl->combo = std::move(box);
        } else {
            const auto kStyle = getKnobStyleForParam(processor_.getToyId(), p, ctrl->isHero);
            const auto capCol = getKnobCapColourForParam(processor_.getToyId(), p);
            const auto kAccent = p.isXMod ? accent.brighter(0.18f) : accent;
            auto knob = std::make_unique<HardwareKnob>(p, kStyle, kAccent, capCol, true);
            knob->onHoverHint = [this](const juce::String& txt) { updateHint(txt); };
            knob->getBpmFn = bpmFn;
            knob->isLockedFn = isLockedFn;
            knob->setLockedFn = setLockedFn;
            knob->unlockAllFn = unlockAllFn;
            knob->beginGestureFn = beginGestFn;
            knob->endGestureFn = endGestFn;
            ctrl->sliderAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, p.id, *knob);
            addAndMakeVisible(*knob);
            ctrl->knob = std::move(knob);
        }

        if (p.isXMod) xmodControls_.push_back(std::move(ctrl));
        else coreControls_.push_back(std::move(ctrl));
    }

    syncLockBadges();
    xmodLatchBtn_.setVisible(!xmodControls_.empty());
    activeHint_ = meta.upgradeNote;
    lastTickSec_ = juce::Time::getMillisecondCounterHiRes() * 0.001;

    reportOverlay_ = std::make_unique<ToysReportOverlay>(processor_);
    addChildComponent(*reportOverlay_);

    setResizable(true, true);
    setResizeLimits(720, 500, 1280, 820);
    setSize(920, 620);
    processor_.recordStep("Opened editor " + juce::String(meta.name));
    startTimerHz(30);
}

ToysPluginEditor::~ToysPluginEditor() {
    processor_.recordStep("Closed editor " + juce::String(processor_.getMetadata().name));
    stopTimer();
    reportOverlay_.reset();
    setLookAndFeel(nullptr);
}

void ToysPluginEditor::openReportOverlay() {
    if (reportOverlay_) {
        reportOverlay_->open();
    }
}

void ToysPluginEditor::selectPresetOffset(int delta) {
    const int n = presetBox_.getNumItems();
    if (n <= 0) return;
    const int cur = presetBox_.getSelectedItemIndex();
    const int next = ((cur >= 0 ? cur : 0) + delta + n) % n;
    const int id = presetBox_.getItemId(next);
    if (id > 0) presetBox_.setSelectedId(id, juce::sendNotificationSync);
}

void ToysPluginEditor::refreshPresetList(int selectUserIdx) {
    const auto& meta = processor_.getMetadata();
    presetBox_.clear(juce::dontSendNotification);
    for (int i = 0; i < static_cast<int>(meta.presets.size()); ++i) {
        presetBox_.addItem(meta.presets[static_cast<size_t>(i)].name, i + 1);
    }
    userPresets_ = processor_.scanUserPresets();
    if (!userPresets_.empty()) {
        presetBox_.addSectionHeading("User Presets");
        for (int i = 0; i < static_cast<int>(userPresets_.size()); ++i) {
            presetBox_.addItem(userPresets_[static_cast<size_t>(i)].getFileNameWithoutExtension(), 1000 + i);
        }
    }
    if (selectUserIdx >= 0 && selectUserIdx < static_cast<int>(userPresets_.size())) {
        presetBox_.setSelectedId(1000 + selectUserIdx, juce::dontSendNotification);
    } else if (!meta.presets.empty()) {
        presetBox_.setSelectedId(juce::jlimit(1, static_cast<int>(meta.presets.size()), processor_.getCurrentProgram() + 1),
                                 juce::dontSendNotification);
    }
}

void ToysPluginEditor::savePresetAsync() {
    auto dir = processor_.getUserPresetDirectory();
    dir.createDirectory();
    const auto defaultFile = dir.getChildFile("MyPreset.toyspreset");
    fileChooser_ = std::make_unique<juce::FileChooser>("Save TOYS Preset", defaultFile, "*.toyspreset");
    juce::Component::SafePointer<ToysPluginEditor> safe(this);
    fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                                  juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe](const juce::FileChooser& fc) {
                                  if (safe == nullptr) return;
                                  const auto f = fc.getResult();
                                  if (f != juce::File{}) {
                                      if (safe->processor_.saveUserPreset(f)) {
                                          safe->refreshPresetList();
                                          safe->updateHint("SAVED PRESET: " + f.getFileName());
                                      } else {
                                          safe->updateHint("FAILED TO SAVE PRESET");
                                      }
                                  }
                                  safe->fileChooser_.reset();
                              });
}

void ToysPluginEditor::loadPresetAsync() {
    auto dir = processor_.getUserPresetDirectory();
    dir.createDirectory();
    fileChooser_ = std::make_unique<juce::FileChooser>("Load TOYS Preset", dir, "*.toyspreset");
    juce::Component::SafePointer<ToysPluginEditor> safe(this);
    fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe](const juce::FileChooser& fc) {
                                  if (safe == nullptr) return;
                                  const auto f = fc.getResult();
                                  if (f != juce::File{}) {
                                      if (safe->processor_.loadUserPreset(f)) {
                                          safe->refreshPresetList();
                                          safe->updateHint("LOADED PRESET: " + f.getFileNameWithoutExtension());
                                          safe->repaint();
                                      } else {
                                          safe->updateHint("INVALID OR MISMATCHED .TOYSPRESET FILE");
                                      }
                                  }
                                  safe->fileChooser_.reset();
                              });
}

void ToysPluginEditor::switchAB(bool targetB) {
    if (targetB == viewingB_) return;
    processor_.saveSnapshotAB(viewingB_);
    viewingB_ = targetB;
    processor_.recallSnapshotAB(viewingB_);
    btnA_.setToggleState(!viewingB_, juce::dontSendNotification);
    btnB_.setToggleState(viewingB_, juce::dontSendNotification);
    copyAbBtn_.setButtonText(viewingB_ ? "B>A" : "A>B");
    presetBox_.setSelectedId(processor_.getCurrentProgram() + 1, juce::dontSendNotification);
    updateHint(viewingB_ ? "RECALLED SNAPSHOT B" : "RECALLED SNAPSHOT A");
    repaint();
}

void ToysPluginEditor::updateHint(const juce::String& text) {
    const auto& meta = processor_.getMetadata();
    const juce::String next = text.isNotEmpty() ? text : juce::String(meta.upgradeNote);
    if (next != activeHint_) {
        activeHint_ = next;
        repaint(hintBarRect_);
    }
}

void ToysPluginEditor::syncLockBadges() {
    auto applyList = [this](std::vector<std::unique_ptr<ParamControl>>& list) {
        for (auto& c : list) {
            if (!c || !c->spec) continue;
            const bool locked = processor_.isParamLocked(c->spec->id);
            if (c->knob) c->knob->setLockedState(locked);
            if (c->toggle) c->toggle->setLockedState(locked);
            if (c->combo) c->combo->setLockedState(locked);
        }
    };
    applyList(coreControls_);
    applyList(xmodControls_);
}

void ToysPluginEditor::timerCallback() {
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = static_cast<float>(juce::jlimit(0.001, 0.1, now - lastTickSec_));
    lastTickSec_ = now;

    latestMeters_ = processor_.getLatestMeters();
    inMeterL_->setLevel(latestMeters_.inPeakL);
    inMeterR_->setLevel(latestMeters_.inPeakR);
    inMeterL_->step(dt);
    inMeterR_->step(dt);

    outMeterL_->setLevel(latestMeters_.outPeakL);
    outMeterR_->setLevel(latestMeters_.outPeakR);
    outMeterL_->step(dt);
    outMeterR_->step(dt);

    if (vuMeter_) {
        vuMeter_->setLevel(0.5f * (latestMeters_.outRmsL + latestMeters_.outRmsR),
                           juce::jmax(latestMeters_.outPeakL, latestMeters_.outPeakR));
        vuMeter_->step(dt);
    }
    if (auxLadder_) {
        auxLadder_->setGrDb(latestMeters_.gainReductionDb);
        auxLadder_->step(dt);
    }

    viz_->setMeters(latestMeters_);

    const bool isBypassed = processor_.getBypassParameter() != nullptr
                            && processor_.getBypassParameter()->getValue() >= 0.5f;
    if (isBypassed != lastBypassed_) {
        lastBypassed_ = isBypassed;
        bypassBtn_.setButtonText(isBypassed ? "BYPD" : "BYPASS");
        repaint(headerRect_);
    }

    // Subtle jewel intensity pulse on output signal (only when active)
    if (!isBypassed) {
        const float outEnv = juce::jmax(latestMeters_.outRmsL, latestMeters_.outRmsR);
        if (outEnv > 0.02f || latestMeters_.gainReductionDb > 0.2f) {
            repaint(headerRect_.getX(), headerRect_.getY(), 260, headerRect_.getHeight());
        }
    }
}

void ToysPluginEditor::paint(juce::Graphics& g) {
    const auto& meta = processor_.getMetadata();
    const auto accent = lnf_.getAccent();

    g.fillAll(juce::Colour(0xFF101113));
    drawFaceplateBackground(g, getLocalBounds().toFloat().reduced(5.0f), faceplate_, 10.0f);

    // Subtle corner pan-head mounting screws on plugin faceplate
    const auto fb = getLocalBounds().toFloat().reduced(5.0f);
    ToysLookAndFeel::drawRackScrew(g, {fb.getX() + 12.0f, fb.getY() + 12.0f}, 4.5f, 0.4f);
    ToysLookAndFeel::drawRackScrew(g, {fb.getRight() - 12.0f, fb.getY() + 12.0f}, 4.5f, -0.7f);
    ToysLookAndFeel::drawRackScrew(g, {fb.getX() + 12.0f, fb.getBottom() - 12.0f}, 4.5f, 1.1f);
    ToysLookAndFeel::drawRackScrew(g, {fb.getRight() - 12.0f, fb.getBottom() - 12.0f}, 4.5f, -0.25f);

    // Zone 1: Jewel Pilot Lamp + Title + Lineage + Engraved Model Plaque
    const bool isBypassed = processor_.getBypassParameter() != nullptr
                            && processor_.getBypassParameter()->getValue() >= 0.5f;
    const float outGlow = juce::jlimit(0.65f, 1.25f, 0.65f + juce::jmax(latestMeters_.outRmsL, latestMeters_.outRmsR) * 1.4f);
    ToysLookAndFeel::drawJewelLamp(g, {28.0f, static_cast<float>(headerRect_.getCentreY() - 9), 18.0f, 18.0f},
                                   accent, !isBypassed, isBypassed ? 0.0f : outGlow);

    const int titleSpace = juce::jmax(100, (prevPresetBtn_.getX() - 8) - 54);
    const bool showPlaque = titleSpace >= 205;
    const int plaqueW = showPlaque ? 46 : 0;
    const int titleMaxW = titleSpace - (showPlaque ? (plaqueW + 8) : 0);

    g.setColour(juce::Colour(0xFFF2EEE6));
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawFittedText(juce::String(meta.name).toUpperCase(), 54, headerRect_.getY() + 4, titleMaxW, 26,
                     juce::Justification::centredLeft, 1, 0.72f);

    g.setColour(accent.brighter(0.28f));
    g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    g.drawFittedText(juce::String(meta.lineage).toUpperCase(),
                     55, headerRect_.getY() + 29, titleMaxW, 14,
                     juce::Justification::centredLeft, 1, 0.72f);

    if (showPlaque) {
        const auto plaque = juce::Rectangle<float>(static_cast<float>(prevPresetBtn_.getX() - plaqueW - 10),
                                                   static_cast<float>(headerRect_.getCentreY() - 10),
                                                   static_cast<float>(plaqueW), 20.0f);
        g.setColour(juce::Colour(0xFF121316));
        g.fillRoundedRectangle(plaque, 3.0f);
        g.setColour(accent.withAlpha(0.55f));
        g.drawRoundedRectangle(plaque, 3.0f, 0.9f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.10f));
        g.drawHorizontalLine(static_cast<int>(plaque.getY() + 1.0f), plaque.getX() + 2.0f, plaque.getRight() - 2.0f);
        g.setColour(juce::Colour(0xFFE6C882));
        g.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 10.0f, juce::Font::bold));
        g.drawText(juce::String(meta.code).toUpperCase(), plaque.toNearestInt(), juce::Justification::centred);
    }

    // Zone 2: Recessed meter bay frame
    if (!vizBayRect_.isEmpty()) {
        ToysLookAndFeel::drawRecessedWell(g, vizBayRect_.toFloat().expanded(2.0f), 7.0f);
    }

    // Zone 3: Core Circuit recessed sub-well
    if (!coreSectionRect_.isEmpty()) {
        ToysLookAndFeel::drawRecessedWell(g, coreSectionRect_.toFloat(), 6.0f);
        g.setColour(juce::Colour(0xFFCFC8BA).withAlpha(0.88f));
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText("CORE CIRCUIT", coreSectionRect_.getX() + 12, coreSectionRect_.getY() + 5, 130, 13, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xFFECE6D8).withAlpha(0.14f));
        g.drawHorizontalLine(coreSectionRect_.getY() + 12, coreSectionRect_.getX() + 110.0f, coreSectionRect_.getRight() - 12.0f);
    }

    // Zone 4: Hinged X-MOD recessed tray
    if (!xmodSectionRect_.isEmpty()) {
        const auto xm = xmodSectionRect_.toFloat();
        ToysLookAndFeel::drawRecessedWell(g, xm, 6.0f);
        g.setColour(accent.withAlpha(0.08f));
        g.fillRoundedRectangle(xm, 6.0f);
        g.setColour(accent.withAlpha(0.45f));
        g.drawRoundedRectangle(xm, 6.0f, 1.0f);
        g.setColour(accent.brighter(0.32f));
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText("X-MOD  //  REIMAGINED UPGRADES", xmodSectionRect_.getX() + 86, xmodSectionRect_.getY() + 5, 280, 13, juce::Justification::centredLeft);
    }

    // Zone 5: Self-documenting bottom hint bar
    if (!hintBarRect_.isEmpty()) {
        const auto hb = hintBarRect_.toFloat();
        g.setColour(juce::Colour(0xFF0C0D10).withAlpha(0.92f));
        g.fillRoundedRectangle(hb, 4.0f);
        g.setColour(juce::Colours::black.withAlpha(0.85f));
        g.drawRoundedRectangle(hb, 4.0f, 0.9f);
        g.setColour(juce::Colour(0xFFFFF8E8).withAlpha(0.08f));
        g.drawRoundedRectangle(hb.reduced(0.8f), 3.4f, 0.7f);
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

void ToysPluginEditor::layoutSection(std::vector<ParamControl*>& ctrls, juce::Rectangle<int> rect, bool isCore) {
    if (ctrls.empty() || rect.isEmpty()) return;
    auto inner = rect.reduced(12, 22);
    inner.setY(rect.getY() + 21);
    inner.setBottom(rect.getBottom() - 6);

    const int count = static_cast<int>(ctrls.size());
    const int cols = (isCore && count > 7 && (inner.getHeight() >= 116 || count > 9)) ? ((count + 1) / 2) : count;
    const int rows = (count + cols - 1) / juce::jmax(1, cols);
    const int cellW = inner.getWidth() / juce::jmax(1, cols);
    const int cellH = inner.getHeight() / juce::jmax(1, rows);

    // Cap knob diameters so 1280x820 stays crisp and proportional
    const int maxKnob = isCore ? (rows >= 2 ? 72 : 78) : 54;
    const int maxHero = (rows >= 2) ? 80 : 96;
    const int lblH = (cellH < 78) ? 12 : 14;

    for (int i = 0; i < count; ++i) {
        const int r = i / cols;
        const int c = i % cols;
        auto cell = juce::Rectangle<int>(inner.getX() + c * cellW, inner.getY() + r * cellH, cellW, cellH).reduced(4, 1);
        auto* ctrl = ctrls[static_cast<size_t>(i)];

        if (ctrl->toggle) {
            const bool isBig = std::strcmp(ctrl->spec->id, "punish") == 0 ||
                               std::strcmp(ctrl->spec->id, "freeze") == 0 ||
                               std::strcmp(ctrl->spec->id, "hold") == 0;
            const int bw = juce::jmin(cell.getWidth(), isBig ? 102 : 108);
            const int bh = juce::jmin(cell.getHeight(), isBig ? 34 : 28);
            ctrl->toggle->setBounds(cell.withSizeKeepingCentre(bw, bh));
        } else if (ctrl->combo) {
            ctrl->label->setBounds(cell.removeFromTop(lblH));
            ctrl->combo->setBounds(cell.withSizeKeepingCentre(juce::jmin(cell.getWidth(), 116), juce::jmin(cell.getHeight(), 24)));
        } else if (ctrl->knob) {
            ctrl->label->setBounds(cell.removeFromTop(lblH));
            const int cap = ctrl->isHero ? maxHero : maxKnob;
            const int sideW = juce::jmin(cell.getWidth(), cap);
            const int sideH = juce::jmin(cell.getHeight(), cap + 12);
            ctrl->knob->setBounds(cell.withSizeKeepingCentre(sideW, sideH));
        }
    }
}

void ToysPluginEditor::resized() {
    auto b = getLocalBounds().reduced(16, 12);

    // Zone 1: Header (48px)
    headerRect_ = b.removeFromTop(48);
    {
        auto hr = headerRect_;
        auto right = hr.removeFromRight(juce::jmin(638, juce::jmax(380, hr.getWidth() - 230)));
        reportBtn_.setBounds(right.removeFromRight(52).reduced(1, 10));
        right.removeFromRight(6);
        bypassBtn_.setBounds(right.removeFromRight(54).reduced(1, 10));
        right.removeFromRight(6);
        copyAbBtn_.setBounds(right.removeFromRight(38).reduced(1, 10));
        right.removeFromRight(3);
        btnB_.setBounds(right.removeFromRight(26).reduced(1, 10));
        btnA_.setBounds(right.removeFromRight(26).reduced(1, 10));
        right.removeFromRight(6);
        loadPresetBtn_.setBounds(right.removeFromRight(40).reduced(1, 10));
        right.removeFromRight(2);
        savePresetBtn_.setBounds(right.removeFromRight(40).reduced(1, 10));
        right.removeFromRight(4);
        nextPresetBtn_.setBounds(right.removeFromRight(22).reduced(1, 10));
        prevPresetBtn_.setBounds(right.removeFromLeft(22).reduced(1, 10));
        presetBox_.setBounds(right.reduced(2, 10));
    }

    if (reportOverlay_) {
        reportOverlay_->setBounds(getLocalBounds());
    }

    b.removeFromTop(6);

    // Zone 2: Hero Interactive Visualizer + VU / LED Meter bay
    const int vizH = juce::jlimit(128, 192, getHeight() * 26 / 100);
    vizBayRect_ = b.removeFromTop(vizH);
    {
        auto vr = vizBayRect_.reduced(4, 4);
        inMeterL_->setBounds(vr.removeFromLeft(14));
        vr.removeFromLeft(4);
        inMeterR_->setBounds(vr.removeFromLeft(14));
        vr.removeFromLeft(10);

        outMeterR_->setBounds(vr.removeFromRight(14));
        vr.removeFromRight(4);
        outMeterL_->setBounds(vr.removeFromRight(14));
        vr.removeFromRight(8);

        if (vuMeter_) {
            const int vuW = juce::jmin(156, juce::jmax(112, vr.getWidth() / 5));
            vuMeter_->setBounds(vr.removeFromRight(vuW).reduced(0, 10));
            vr.removeFromRight(10);
        } else if (auxLadder_) {
            auxLadder_->setBounds(vr.removeFromRight(22));
            vr.removeFromRight(10);
        }
        viz_->setBounds(vr);
    }

    b.removeFromTop(10);

    // Zone 5: Bottom Hint Bar (24px)
    hintBarRect_ = b.removeFromBottom(24);
    b.removeFromBottom(8);

    // Zone 4: Hinged X-MOD Strip
    const bool hasXmod = !xmodControls_.empty();
    if (hasXmod) {
        const int xmodH = xmodOpen_ ? juce::jlimit(88, 122, b.getHeight() * 32 / 100) : 26;
        xmodSectionRect_ = b.removeFromBottom(xmodH);
        xmodLatchBtn_.setBounds(xmodSectionRect_.getX() + 8, xmodSectionRect_.getY() + 3, 70, 18);
        b.removeFromBottom(8);
    } else {
        xmodSectionRect_ = {};
    }

    // Zone 3: Core Circuit Faceplate
    coreSectionRect_ = b;

    std::vector<ParamControl*> corePtrs, xmodPtrs;
    corePtrs.reserve(coreControls_.size());
    for (auto& c : coreControls_) corePtrs.push_back(c.get());
    layoutSection(corePtrs, coreSectionRect_, true);

    if (hasXmod && xmodOpen_) {
        xmodPtrs.reserve(xmodControls_.size());
        for (auto& c : xmodControls_) xmodPtrs.push_back(c.get());
        layoutSection(xmodPtrs, xmodSectionRect_, false);
    }
}

} // namespace toys::plugin
