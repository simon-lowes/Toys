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

class ToyBoxRackEditor final : public juce::AudioProcessorEditor,
                               public juce::DragAndDropContainer,
                               private juce::Timer {
public:
    explicit ToyBoxRackEditor(ToysPluginProcessor& proc);
    ~ToyBoxRackEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void rebuildSlotCards();
    void layoutSlotCards();
    void scrollToSlot(int slotIdx);
    void refreshPresetList(int selectUserIdx = -1);
    void savePresetAsync();
    void loadPresetAsync();
    void openReportOverlay();
    void updateHint(const juce::String& text);
    void syncLockBadges();
    void requestRebuildAsync();

    ToysPluginProcessor& processor_;
    ToysLookAndFeel lnf_;
    juce::TooltipWindow tooltipWindow_{this, 450};

    // Header bar
    juce::TextButton prevPresetBtn_{"<"};
    HardwareComboBox presetBox_;
    juce::TextButton nextPresetBtn_{">"};
    juce::TextButton savePresetBtn_{"SAVE"};
    juce::TextButton loadPresetBtn_{"LOAD"};
    std::vector<juce::File> userPresets_;
    std::unique_ptr<juce::FileChooser> fileChooser_;
    HardwareComboBox addToyBox_;
    juce::TextButton addBtn_{"+ Add Toy"};
    juce::TextButton clearBtn_{"Clear"};
    juce::TextButton reportBtn_{"Report"};
    std::unique_ptr<ToysReportOverlay> reportOverlay_;

    // Master Console Strip controls (global APVTS params)
    struct GlobalCtrl {
        int paramIdx = 0;
        const ParamSpec* spec = nullptr;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<HardwareKnob> knob;
        std::unique_ptr<HardwareToggleButton> toggle;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> btnAtt;
    };
    std::vector<GlobalCtrl> globalCtrls_;

    // Master Console Strip metering + interactive Macro x Recycle XY dub pad
    std::unique_ptr<AnalogVuMeterComponent> vuL_;
    std::unique_ptr<AnalogVuMeterComponent> vuR_;
    std::unique_ptr<LedLadderComponent> dorroughL_;
    std::unique_ptr<LedLadderComponent> dorroughR_;
    std::unique_ptr<InteractiveVizComponent> xyPad_;

    struct SlotsBackdropComponent;
    struct SlotCardComponent;
    std::unique_ptr<SlotsBackdropComponent> slotsContainer_;
    juce::Viewport viewport_;
    std::vector<std::unique_ptr<SlotCardComponent>> slotCards_;
    int expandedSlot_ = 0;

    MeterSnapshot latestMeters_{};
    juce::String activeHint_;
    double lastTickSec_ = 0.0;

    juce::Rectangle<int> headerRect_;
    juce::Rectangle<int> cabinetRect_;
    juce::Rectangle<int> masterStripRect_;
    juce::Rectangle<int> hintBarRect_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToyBoxRackEditor)
};

} // namespace toys::plugin
