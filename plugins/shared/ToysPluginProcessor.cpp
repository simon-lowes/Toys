#include "ToysPluginProcessor.h"
#include "ToysPluginEditor.h"
#include "ToyBoxRackEditor.h"

namespace toys::plugin {

ToysPluginProcessor::ToysPluginProcessor(ToyId id)
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      toyId_(id),
      meta_(getToyMetadata(id)),
      dsp_(createToyProcessor(id)),
      apvts_(*this, nullptr, "TOYS_PARAMS", createLayout(meta_)) {
    paramPtrs_.reserve(meta_.params.size());
    for (const auto& p : meta_.params) {
        paramPtrs_.push_back(apvts_.getRawParameterValue(p.id));
    }
}

ToysPluginProcessor::~ToysPluginProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout ToysPluginProcessor::createLayout(const ToyMetadata& meta) {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& p : meta.params) {
        const juce::ParameterID pid{p.id, 1};
        if (p.kind == ParamKind::Bool) {
            layout.add(std::make_unique<juce::AudioParameterBool>(pid, p.name, p.defaultVal >= 0.5f));
        } else if (p.kind == ParamKind::Choice) {
            juce::StringArray arr;
            for (const char* c : p.choices) arr.add(c);
            const int defIdx = static_cast<int>(std::round(p.defaultVal));
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, p.name, arr, juce::jlimit(0, juce::jmax(0, arr.size() - 1), defIdx)));
        } else {
            juce::NormalisableRange<float> range(p.minVal, p.maxVal, p.step > 0.0f ? p.step : 0.0f, p.skew);
            const juce::String unitStr = p.unit ? juce::String(p.unit) : juce::String();
            auto attrs = juce::AudioParameterFloatAttributes().withLabel(unitStr);
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, p.name, range, p.defaultVal, attrs));
        }
    }
    return layout;
}

const juce::String ToysPluginProcessor::getName() const { return meta_.name; }
bool ToysPluginProcessor::acceptsMidi() const { return meta_.needsMidiInput; }
double ToysPluginProcessor::getTailLengthSeconds() const { return dsp_ ? dsp_->getTailSeconds() : 0.5; }

bool ToysPluginProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto outSet = layouts.getMainOutputChannelSet();
    if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == outSet;
}

void ToysPluginProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    if (dsp_) dsp_->prepare(sampleRate, juce::jmax(64, samplesPerBlock));
}

void ToysPluginProcessor::releaseResources() {
    if (dsp_) dsp_->reset();
}

void ToysPluginProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    // Handle MIDI note input (used by AlterKid Robot & Quantize modes)
    if (meta_.needsMidiInput) {
        for (const auto metadata : midiMessages) {
            const auto msg = metadata.getMessage();
            if (msg.isNoteOn()) {
                activeMidiNote_ = msg.getNoteNumber();
                activeMidiVel_ = msg.getFloatVelocity();
            } else if (msg.isNoteOff() && msg.getNoteNumber() == activeMidiNote_) {
                activeMidiNote_ = -1;
                activeMidiVel_ = 0.0f;
            }
        }
    }

    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    for (int ch = totalIn; ch < totalOut; ++ch) {
        buffer.clear(ch, 0, buffer.getNumSamples());
    }

    if (!dsp_) return;

    // Push current APVTS parameter values into DSP processor
    for (size_t i = 0; i < paramPtrs_.size(); ++i) {
        if (auto* ptr = paramPtrs_[i]) {
            dsp_->setParam(static_cast<int>(i), ptr->load(std::memory_order_relaxed));
        }
    }

    TransportInfo tr;
    tr.midiNote = activeMidiNote_;
    tr.midiVelocity = activeMidiVel_;
    if (auto* ph = getPlayHead()) {
        if (const auto pos = ph->getPosition()) {
            if (const auto bpm = pos->getBpm()) tr.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition()) tr.ppqPosition = *ppq;
            tr.isPlaying = pos->getIsPlaying();
            if (const auto ts = pos->getTimeSignature()) {
                tr.timeSigNum = ts->numerator;
                tr.timeSigDenom = ts->denominator;
            }
        }
    }

    float* chans[2] = {buffer.getWritePointer(0), buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : buffer.getWritePointer(0)};
    const int numCh = juce::jmin(2, buffer.getNumChannels());
    dsp_->process(chans, numCh, buffer.getNumSamples(), tr);

    const auto m = dsp_->getMeters();
    const juce::SpinLock::ScopedTryLockType lock(meterLock_);
    if (lock.isLocked()) {
        cachedMeters_ = m;
    }
}

MeterSnapshot ToysPluginProcessor::getLatestMeters() const noexcept {
    const juce::SpinLock::ScopedLockType lock(meterLock_);
    return cachedMeters_;
}

ToyBoxRackProcessor* ToysPluginProcessor::getRackDsp() noexcept {
    return (toyId_ == ToyId::ToyBoxRack) ? static_cast<ToyBoxRackProcessor*>(dsp_.get()) : nullptr;
}

int ToysPluginProcessor::getNumPrograms() {
    if (toyId_ == ToyId::ToyBoxRack) {
        return static_cast<int>(ToyBoxRackProcessor::getRackPresets().size());
    }
    return juce::jmax(1, static_cast<int>(meta_.presets.size()));
}

int ToysPluginProcessor::getCurrentProgram() { return currentProgram_; }

const juce::String ToysPluginProcessor::getProgramName(int index) {
    if (toyId_ == ToyId::ToyBoxRack) {
        const auto& presets = ToyBoxRackProcessor::getRackPresets();
        if (index >= 0 && index < static_cast<int>(presets.size())) return presets[static_cast<size_t>(index)].name;
        return "Init Rack";
    }
    if (index >= 0 && index < static_cast<int>(meta_.presets.size())) {
        return meta_.presets[static_cast<size_t>(index)].name;
    }
    return "Default";
}

void ToysPluginProcessor::setCurrentProgram(int index) {
    loadPresetByIndex(index);
}

void ToysPluginProcessor::loadPresetByIndex(int index) {
    currentProgram_ = index;
    if (toyId_ == ToyId::ToyBoxRack) {
        if (auto* rack = getRackDsp()) {
            rack->loadRackPreset(index);
            // Sync APVTS global params back from rack preset
            for (int i = 0; i < ToyBoxRackProcessor::kNumGlobalParams && i < static_cast<int>(meta_.params.size()); ++i) {
                if (auto* param = apvts_.getParameter(meta_.params[static_cast<size_t>(i)].id)) {
                    const float val = rack->getParam(i);
                    param->setValueNotifyingHost(param->convertTo0to1(val));
                }
            }
        }
        return;
    }
    if (index < 0 || index >= static_cast<int>(meta_.presets.size())) return;
    const auto& preset = meta_.presets[static_cast<size_t>(index)];
    for (size_t i = 0; i < preset.values.size() && i < meta_.params.size(); ++i) {
        if (auto* param = apvts_.getParameter(meta_.params[i].id)) {
            param->setValueNotifyingHost(param->convertTo0to1(preset.values[i]));
        }
    }
}

void ToysPluginProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts_.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (toyId_ == ToyId::ToyBoxRack && dsp_) {
        xml->setAttribute("rackJson", juce::String(dsp_->getStateJson()));
    }
    xml->setAttribute("program", currentProgram_);
    copyXmlToBinary(*xml, destData);
}

void ToysPluginProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (!xml || !xml->hasTagName(apvts_.state.getType())) return;
    currentProgram_ = xml->getIntAttribute("program", 0);
    if (toyId_ == ToyId::ToyBoxRack && dsp_ && xml->hasAttribute("rackJson")) {
        dsp_->setStateJson(xml->getStringAttribute("rackJson").toStdString());
    }
    apvts_.replaceState(juce::ValueTree::fromXml(*xml));
}

void ToysPluginProcessor::saveSnapshotAB(bool slotB) {
    getStateInformation(slotB ? snapshotB_ : snapshotA_);
}

void ToysPluginProcessor::recallSnapshotAB(bool slotB) {
    const auto& blk = slotB ? snapshotB_ : snapshotA_;
    if (blk.getSize() > 0) {
        setStateInformation(blk.getData(), static_cast<int>(blk.getSize()));
    }
}

juce::AudioProcessorEditor* ToysPluginProcessor::createEditor() {
    if (toyId_ == ToyId::ToyBoxRack) {
        return new ToyBoxRackEditor(*this);
    }
    return new ToysPluginEditor(*this);
}

} // namespace toys::plugin
