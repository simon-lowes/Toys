#pragma once

#include "ToysCrashReports.h"
#include "toys/ToyBoxRackProcessor.h"
#include "toys/ToyProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace toys {
class ReportSender;
}

namespace toys::plugin {

class ToysPluginProcessor final : public juce::AudioProcessor {
public:
    explicit ToysPluginProcessor(ToyId id);
    ~ToysPluginProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam_; }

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
    bool copyRecentScopeSamples(float* dst512) const noexcept;
    double getCurrentBpm() const noexcept { return lastBpm_.load(std::memory_order_relaxed); }

    bool isParamLocked(const juce::String& paramId) const;
    void setParamLocked(const juce::String& paramId, bool locked);
    void clearLockedParams();
    bool hasLockedParams() const;

    void loadPresetByIndex(int index);
    void saveSnapshotAB(bool slotB);
    void recallSnapshotAB(bool slotB);

    // Diagnostics, breadcrumbs & offline crash report drain (non-realtime only)
    juce::String buildDiagnosticDetails() const;
    void recordStep(const juce::String& what);
    void updateCrashSnapshot();
    void drainPendingCrashReports();

    // Cross-platform user preset disk management (~/Documents/Toys/Presets/<slug>/*.toyspreset)
    juce::File getUserPresetDirectory() const;
    std::vector<juce::File> scanUserPresets() const;
    bool saveUserPreset(const juce::File& file);
    bool loadUserPreset(const juce::File& file);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout(const ToyMetadata& meta);
    void processInternal(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages, bool forceBypass);
    void syncLatencyOnMessageThread(bool refreshFromDsp = false);

    struct LatencySyncTimer final : juce::Timer {
        explicit LatencySyncTimer(ToysPluginProcessor& o) noexcept : owner(o) {}
        void timerCallback() override { owner.syncLatencyOnMessageThread(false); }
        ToysPluginProcessor& owner;
    };

    ToyId toyId_;
    const ToyMetadata& meta_;
    std::unique_ptr<ToyProcessor> dsp_;
    juce::AudioProcessorValueTreeState apvts_;
    std::vector<std::atomic<float>*> paramPtrs_;
    juce::AudioParameterBool* bypassParam_ = nullptr;

    std::atomic<int> currentProgram_{0};
    int activeMidiNote_ = -1;
    float activeMidiVel_ = 0.0f;
    std::atomic<int> reportedLatency_{0};
    std::atomic<double> lastBpm_{120.0};
    LatencySyncTimer latencyTimer_{*this};

    // Pre-allocated real-time safe scratch buffers for sidechain, chunked processing, & smooth latency-aligned bypass
    std::atomic<double> sampleRate_{48000.0};
    std::atomic<int> maxBlock_{512};
    std::vector<float> scBufL_, scBufR_;
    std::vector<float> dryCopyL_, dryCopyR_;
    std::vector<float> bypassDelayL_, bypassDelayR_;
    int bypassDelayMask_ = 16383;
    int bypassWriteIdx_ = 0;
    dsp::SmoothedValue bypassGain_{};

    static constexpr uint32_t kVizScopeSize = 512u;
    std::atomic<float> vizScopeRing_[kVizScopeSize]{};
    std::atomic<uint32_t> vizScopeWrite_{0u};
    std::atomic<bool> vizScopeHasAudio_{false};

    juce::MemoryBlock snapshotA_, snapshotB_;
    MeterSnapshot cachedMeters_{};
    mutable juce::SpinLock meterLock_;

    mutable juce::SpinLock lockMutex_;
    std::set<juce::String> lockedParamIds_;

    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
    std::unique_ptr<toys::ReportSender> crashDrainSender_;
    std::optional<toys::crashReports::PendingCrash> inFlightCrash_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToysPluginProcessor)
};

} // namespace toys::plugin
