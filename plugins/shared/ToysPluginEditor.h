#pragma once

#include "ToysFaceplates.h"
#include "ToysHardwareWidgets.h"
#include "ToysLookAndFeel.h"
#include "ToysPluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

namespace toys::plugin {

class ToysReportOverlay;

class ToysPluginEditor final : public juce::AudioProcessorEditor,
                               private juce::Timer {
public:
    explicit ToysPluginEditor(ToysPluginProcessor& proc);
    ~ToysPluginEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct ParamControl {
        int paramIdx = 0;
        const ParamSpec* spec = nullptr;
        bool isHero = false;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<HardwareKnob> knob;
        std::unique_ptr<HardwareToggleButton> toggle;
        std::unique_ptr<HardwareComboBox> combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> btnAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
    };

    void timerCallback() override;
    void selectPresetOffset(int delta);
    void refreshPresetList(int selectUserIdx = -1);
    void savePresetAsync();
    void loadPresetAsync();
    void openReportOverlay();
    void switchAB(bool targetB);
    void updateHint(const juce::String& text);
    void syncLockBadges();
    void layoutSection(std::vector<ParamControl*>& ctrls, juce::Rectangle<int> rect, bool isCore);

    ToysPluginProcessor& processor_;
    ToyFaceplateSpec faceplate_;
    ToysLookAndFeel lnf_;
    juce::TooltipWindow tooltipWindow_{this, 450};

    // Zone 1: Header controls
    juce::TextButton prevPresetBtn_{"<"};
    HardwareComboBox presetBox_;
    juce::TextButton nextPresetBtn_{">"};
    juce::TextButton savePresetBtn_{"SAVE"};
    juce::TextButton loadPresetBtn_{"LOAD"};
    std::vector<juce::File> userPresets_;
    std::unique_ptr<juce::FileChooser> fileChooser_;
    juce::TextButton btnA_{"A"};
    juce::TextButton btnB_{"B"};
    juce::TextButton copyAbBtn_{"A>B"};
    juce::TextButton bypassBtn_{"BYPASS"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt_;
    bool lastBypassed_ = false;
    juce::TextButton reportBtn_{"Report"};
    std::unique_ptr<ToysReportOverlay> reportOverlay_;
    bool viewingB_ = false;

    // Zone 2: Hero Interactive Visualizer + Analog VU / LED Ladder bay
    std::unique_ptr<LedLadderComponent> inMeterL_;
    std::unique_ptr<LedLadderComponent> inMeterR_;
    std::unique_ptr<InteractiveVizComponent> viz_;
    std::unique_ptr<AnalogVuMeterComponent> vuMeter_;
    std::unique_ptr<LedLadderComponent> auxLadder_; // GR or Out
    std::unique_ptr<LedLadderComponent> outMeterL_;
    std::unique_ptr<LedLadderComponent> outMeterR_;

    // Zone 3 & 4: Core controls & Hinged X-MOD drawer
    juce::TextButton xmodLatchBtn_{"X-MOD"};
    bool xmodOpen_ = true;
    std::vector<std::unique_ptr<ParamControl>> coreControls_;
    std::vector<std::unique_ptr<ParamControl>> xmodControls_;

    MeterSnapshot latestMeters_{};
    juce::String activeHint_;
    double lastTickSec_ = 0.0;

    juce::Rectangle<int> headerRect_;
    juce::Rectangle<int> vizBayRect_;
    juce::Rectangle<int> coreSectionRect_;
    juce::Rectangle<int> xmodSectionRect_;
    juce::Rectangle<int> hintBarRect_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToysPluginEditor)
};

} // namespace toys::plugin
