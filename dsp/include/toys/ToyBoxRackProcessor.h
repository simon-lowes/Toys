#pragma once

#include "toys/ToyProcessor.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace toys {

struct RackSlotState {
    bool occupied = false;
    ToyId toyId = ToyId::Guillotine;
    bool bypassed = false;
    bool solo = false;
    float mix = 1.0f;
    std::array<float, kMaxParamsPerToy> params{};
};

struct RackPresetSpec {
    const char* name = "";
    const char* category = "";
    float globalMix = 1.0f;
    float recycle = 0.0f;
    float recycleLowCut = 120.0f;
    float recycleHighCut = 6500.0f;
    float recycleShift = 0.0f;
    float macro = 0.5f;
    float parallelSplit = 0.0f;
    std::vector<std::pair<ToyId, std::vector<float>>> slots;
};

class ToyBoxRackProcessor final : public ToyProcessor {
public:
    // Global rack APVTS parameter indices
    enum GlobalParam : int {
        kGlobalInputDb = 0,
        kGlobalOutputDb,
        kGlobalMix,
        kManualBpm,
        kUseHostTempo,
        kRecycle,
        kRecycleLowCut,
        kRecycleHighCut,
        kRecyclePitchShift,
        kMacroMorph,
        kParallelSplit,
        kNumGlobalParams
    };

    ToyBoxRackProcessor();
    ~ToyBoxRackProcessor() override;

    ToyId getId() const noexcept override { return ToyId::ToyBoxRack; }
    void prepare(double sampleRate, int maxBlockSize) override;
    void reset() noexcept override;
    void process(float* const* channels, int numChannels, int numSamples,
                 const TransportInfo& transport) noexcept override;

    void setParam(int index, float value) noexcept override;
    float getParam(int index) const noexcept override;
    int getNumParams() const noexcept override { return kNumGlobalParams; }

    MeterSnapshot getMeters() const noexcept override;
    double getTailSeconds() const noexcept override { return 8.0; }

    // Slot management (called from UI / message thread or before audio starts)
    // Pre-allocates all 22 ToyProcessors per slot so swapping in real time causes zero heap allocations!
    bool addSlot(ToyId id);
    bool setSlotToy(int slotIndex, ToyId id);
    void removeSlot(int slotIndex);
    void clearSlots();
    bool moveSlot(int fromIndex, int toIndex);
    void setSlotBypass(int slotIndex, bool bypassed) noexcept;
    void setSlotSolo(int slotIndex, bool solo) noexcept;
    void setSlotMix(int slotIndex, float mix01) noexcept;
    void setSlotParam(int slotIndex, int paramIndex, float value) noexcept;

    int getSlotCount() const noexcept;
    bool isSlotOccupied(int slotIndex) const noexcept;
    ToyId getSlotToyId(int slotIndex) const noexcept;
    bool isSlotBypassed(int slotIndex) const noexcept;
    bool isSlotSolo(int slotIndex) const noexcept;
    float getSlotMix(int slotIndex) const noexcept;
    float getSlotParam(int slotIndex, int paramIndex) const noexcept;
    float getSlotLevel(int slotIndex) const noexcept;

    void loadRackPreset(int presetIndex);
    static const std::vector<RackPresetSpec>& getRackPresets();

    std::string getStateJson() const override;
    bool setStateJson(const std::string& json) override;

private:
    struct SlotRuntime {
        bool occupied = false;
        ToyId activeId = ToyId::Guillotine;
        bool bypassed = false;
        bool solo = false;
        float mix = 1.0f;
        float lastLevel = 0.0f;
        std::array<std::unique_ptr<ToyProcessor>, kNumIndividualToys> pool{};
        std::array<std::array<float, kMaxParamsPerToy>, kNumIndividualToys> savedParams{};
    };

    void ensurePoolPrepared(int slotIndex);
    void applyDefaultsToSlotToy(int slotIndex, ToyId id);

    std::array<float, kNumGlobalParams> globals{};
    std::array<SlotRuntime, kMaxRackSlots> slots{};
    double sampleRate_ = 48000.0;
    int maxBlockSize_ = 512;
    bool prepared_ = false;

    std::vector<float> dryL_, dryR_, workL_, workR_, slotDryL_, slotDryR_;
    std::vector<float> recycleBufL_, recycleBufR_;
    float fbSampleL_ = 0.0f;
    float fbSampleR_ = 0.0f;

    // Recycle conditioner state (filters + micro-shift + tape safety)
    struct RecycleConditioner;
    std::unique_ptr<RecycleConditioner> recycleCond_;
    MeterSnapshot meters_{};
};

} // namespace toys
