#pragma once

#include "ToysLookAndFeel.h"
#include "ToysPluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

namespace toys::plugin {

class ToysPluginEditor final : public juce::AudioProcessorEditor,
                               private juce::Timer {
public:
    explicit ToysPluginEditor(ToysPluginProcessor& proc);
    ~ToysPluginEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct ParamControl {
        const ParamSpec* spec = nullptr;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> btnAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
    };

    ToysPluginProcessor& processor_;
    ToysLookAndFeel lnf_;

    juce::ComboBox presetBox_;
    juce::TextButton abButton_{"A / B"};
    bool viewingB_ = false;

    std::vector<ParamControl> coreControls_;
    std::vector<ParamControl> xmodControls_;

    MeterSnapshot latestMeters_{};
    juce::Rectangle<int> scopeRect_;
    juce::Rectangle<int> coreSectionRect_;
    juce::Rectangle<int> xmodSectionRect_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToysPluginEditor)
};

} // namespace toys::plugin
