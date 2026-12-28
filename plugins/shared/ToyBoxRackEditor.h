#pragma once

#include "ToysLookAndFeel.h"
#include "ToysPluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

namespace toys::plugin {

class ToyBoxRackEditor final : public juce::AudioProcessorEditor,
                               private juce::Timer {
public:
    explicit ToyBoxRackEditor(ToysPluginProcessor& proc);
    ~ToyBoxRackEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void rebuildSlotCards();

    ToysPluginProcessor& processor_;
    ToysLookAndFeel lnf_;

    juce::ComboBox presetBox_;
    juce::ComboBox addToyBox_;
    juce::TextButton addBtn_{"+ Add Toy"};

    struct GlobalCtrl {
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> btnAtt;
    };
    std::vector<GlobalCtrl> globalCtrls_;

    struct SlotCardComponent;
    std::unique_ptr<juce::Component> slotsContainer_;
    juce::Viewport viewport_;
    std::vector<std::unique_ptr<SlotCardComponent>> slotCards_;
    int expandedSlot_ = 0;

    MeterSnapshot latestMeters_{};
    juce::Rectangle<int> globalBarRect_;
    juce::Rectangle<int> meterStripRect_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToyBoxRackEditor)
};

} // namespace toys::plugin
