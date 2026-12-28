#pragma once

#include "toys/ToyTypes.h"

#include <memory>
#include <string>
#include <vector>

namespace toys {

class ToyProcessor {
public:
    virtual ~ToyProcessor() = default;

    virtual ToyId getId() const noexcept = 0;
    virtual void prepare(double sampleRate, int maxBlockSize) = 0;
    virtual void reset() noexcept = 0;

    // Real-time safe: zero heap allocations, noexcept.
    virtual void process(float* const* channels,
                         int numChannels,
                         int numSamples,
                         const TransportInfo& transport) noexcept = 0;

    virtual void setParam(int index, float value) noexcept = 0;
    virtual float getParam(int index) const noexcept = 0;
    virtual int getNumParams() const noexcept = 0;

    virtual MeterSnapshot getMeters() const noexcept = 0;
    virtual double getTailSeconds() const noexcept { return 0.5; }
    virtual int getLatencySamples() const noexcept { return 0; }

    // Optional JSON state serialization (used primarily by ToyBoxRack)
    virtual std::string getStateJson() const { return {}; }
    virtual bool setStateJson(const std::string& /*json*/) { return false; }
};

// Catalog & factory functions (implemented in ToyCatalog.cpp)
const ToyMetadata& getToyMetadata(ToyId id);
const std::vector<ToyId>& getAllToyIds();
const std::vector<ToyId>& getIndividualToyIds();
std::unique_ptr<ToyProcessor> createToyProcessor(ToyId id);

// Convenience lookup by slug ("guillotine") or index
bool findToyBySlug(const char* slug, ToyId& outId);
const char* toyCategoryName(ToyCategory cat);

} // namespace toys
