#pragma once

#include "toys/ToyBoxRackProcessor.h"
#include "toys/ToyProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>

namespace toys::plugin {

class ToysPluginProcessor final : public juce::AudioProcessor {
public:
    explicit ToysPluginProcessor(ToyId id);
    ~ToysPluginProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    ToyId getToyId() const noexcept { return toyId_; }
    const ToyMetadata& getMetadata() const noexcept { return meta_; }
    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts_; }
    ToyProcessor& getDsp() noexcept { return *dsp_; }
    ToyBoxRackProcessor* getRackDsp() noexcept;

    MeterSnapshot getLatestMeters() const noexcept;
    void loadPresetByIndex(int index);
    void saveSnapshotAB(bool slotB);
    void recallSnapshotAB(bool slotB);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout(const ToyMetadata& meta);

    ToyId toyId_;
    const ToyMetadata& meta_;
    std::unique_ptr<ToyProcessor> dsp_;
    juce::AudioProcessorValueTreeState apvts_;
    std::vector<std::atomic<float>*> paramPtrs_;

    int currentProgram_ = 0;
    int activeMidiNote_ = -1;
    float activeMidiVel_ = 0.0f;

    juce::MemoryBlock snapshotA_, snapshotB_;
    std::atomic<float> lastInL_{0.0f}, lastInR_{0.0f}, lastOutL_{0.0f}, lastOutR_{0.0f};
    MeterSnapshot cachedMeters_{};
    mutable juce::SpinLock meterLock_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToysPluginProcessor)
};

} // namespace toys::plugin
