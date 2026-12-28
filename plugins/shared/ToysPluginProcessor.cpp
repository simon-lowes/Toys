#include "ToysPluginProcessor.h"
#include "ToysPluginEditor.h"
#include "ToyBoxRackEditor.h"

namespace toys::plugin {

ToysPluginProcessor::ToysPluginProcessor(ToyId id)
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                         .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)),
      toyId_(id),
      meta_(getToyMetadata(id)),
      dsp_(createToyProcessor(id)),
      apvts_(*this, nullptr, "TOYS_PARAMS", createLayout(meta_)) {
    paramPtrs_.reserve(meta_.params.size());
    for (const auto& p : meta_.params) {
        paramPtrs_.push_back(apvts_.getRawParameterValue(p.id));
    }
    bypassParam_ = dynamic_cast<juce::AudioParameterBool*>(apvts_.getParameter("host_bypass"));
    bypassDelayL_.assign(16384, 0.0f);
    bypassDelayR_.assign(16384, 0.0f);
    bypassDelayMask_ = 16383;
    bypassGain_.setCurrentAndTarget(0.0f);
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
            auto attrs = juce::AudioParameterFloatAttributes()
                             .withLabel(unitStr)
                             .withStringFromValueFunction([](float v, int maxLen) -> juce::String {
                                 const float clean = (std::fabs(v) >= 100.0f)
                                                         ? (std::round(v * 10.0f) * 0.1f)
                                                         : (std::round(v * 100.0f) * 0.01f);
                                 juce::String s = (std::fabs(v) >= 100.0f)
                                                      ? juce::String(clean, 1)
                                                      : juce::String(clean, 2);
                                 if (s == "-0.00" || s == "-0.0") s = s.substring(1);
                                 return maxLen > 0 ? s.substring(0, maxLen) : s;
                             })
                             .withValueFromStringFunction([](const juce::String& text) -> float {
                                 return text.getFloatValue();
                             });
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, p.name, range, p.defaultVal, attrs));
        }
    }
    // Dedicated host bypass parameter for click-free VST3/CLAP/AU bypass automation
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"host_bypass", 1}, "Bypass", false));
    return layout;
}

const juce::String ToysPluginProcessor::getName() const { return meta_.name; }
bool ToysPluginProcessor::acceptsMidi() const { return meta_.needsMidiInput; }
double ToysPluginProcessor::getTailLengthSeconds() const { return dsp_ ? dsp_->getTailSeconds() : 0.5; }

bool ToysPluginProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn = layouts.getMainInputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    if (mainIn != juce::AudioChannelSet::mono() && mainIn != juce::AudioChannelSet::stereo())
        return false;
    // Allow Mono->Mono, Mono->Stereo, and Stereo->Stereo (disallow Stereo->Mono fold-down)
    if (mainIn.size() > mainOut.size())
        return false;

    if (layouts.inputBuses.size() > 1) {
        const auto sc = layouts.inputBuses.getReference(1);
        if (!sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    for (int i = 2; i < layouts.inputBuses.size(); ++i) {
        if (!layouts.inputBuses.getReference(i).isDisabled()) return false;
    }
    for (int i = 1; i < layouts.outputBuses.size(); ++i) {
        if (!layouts.outputBuses.getReference(i).isDisabled()) return false;
    }
    return true;
}

void ToysPluginProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    sampleRate_ = juce::jmax(8000.0, sampleRate);
    maxBlock_ = juce::jmax(64, samplesPerBlock);
    scBufL_.assign(static_cast<size_t>(maxBlock_), 0.0f);
    scBufR_.assign(static_cast<size_t>(maxBlock_), 0.0f);
    dryCopyL_.assign(static_cast<size_t>(maxBlock_), 0.0f);
    dryCopyR_.assign(static_cast<size_t>(maxBlock_), 0.0f);
    std::fill(bypassDelayL_.begin(), bypassDelayL_.end(), 0.0f);
    std::fill(bypassDelayR_.begin(), bypassDelayR_.end(), 0.0f);
    bypassWriteIdx_ = 0;

    bypassGain_.prepare(sampleRate_, 5.0f);
    const bool isByp = bypassParam_ != nullptr && bypassParam_->get();
    bypassGain_.setCurrentAndTarget(isByp ? 1.0f : 0.0f);

    if (dsp_) {
        // Push initial APVTS params before prepare so initial latency/smoothers are exact
        for (size_t i = 0; i < paramPtrs_.size(); ++i) {
            if (auto* ptr = paramPtrs_[i]) {
                dsp_->setParam(static_cast<int>(i), ptr->load(std::memory_order_relaxed));
            }
        }
        dsp_->prepare(sampleRate_, maxBlock_);
        reportedLatency_ = dsp_->getLatencySamples();
        setLatencySamples(reportedLatency_);
    }
}

void ToysPluginProcessor::releaseResources() {
    if (dsp_) dsp_->reset();
}

void ToysPluginProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    processInternal(buffer, midiMessages, false);
}

void ToysPluginProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    processInternal(buffer, midiMessages, true);
}

void ToysPluginProcessor::processInternal(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages, bool forceBypass) {
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0) return;

    auto mainIn = getBusBuffer(buffer, true, 0);
    auto mainOut = getBusBuffer(buffer, false, 0);
    const int inCh = mainIn.getNumChannels();
    const int outCh = mainOut.getNumChannels();
    if (outCh <= 0) return;

    // Handle Mono -> Stereo expansion & silence any unmapped output channels
    if (inCh == 0) {
        mainOut.clear();
    } else if (inCh == 1 && outCh >= 2) {
        mainOut.copyFrom(1, 0, mainIn, 0, 0, numSamples);
    }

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

    if (!dsp_) return;

    // Push current APVTS parameter values into atomic DSP param bank
    for (size_t i = 0; i < paramPtrs_.size(); ++i) {
        if (auto* ptr = paramPtrs_[i]) {
            dsp_->setParam(static_cast<int>(i), ptr->load(std::memory_order_relaxed));
        }
    }

    const int curLat = dsp_->getLatencySamples();
    if (curLat != reportedLatency_) {
        reportedLatency_ = curLat;
        setLatencySamples(reportedLatency_);
    }

    const bool bypassed = forceBypass || (bypassParam_ != nullptr && bypassParam_->get());
    bypassGain_.setTarget(bypassed ? 1.0f : 0.0f);

    TransportInfo baseTr;
    baseTr.midiNote = activeMidiNote_;
    baseTr.midiVelocity = activeMidiVel_;
    if (auto* ph = getPlayHead()) {
        if (const auto pos = ph->getPosition()) {
            if (const auto bpm = pos->getBpm()) baseTr.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition()) baseTr.ppqPosition = *ppq;
            baseTr.isPlaying = pos->getIsPlaying();
            if (const auto ts = pos->getTimeSignature()) {
                baseTr.timeSigNum = ts->numerator;
                baseTr.timeSigDenom = ts->denominator;
            }
        }
    }

    bool hasSc = false;
    juce::AudioBuffer<float> scBus;
    if (getBusCount(true) > 1 && getBus(true, 1) != nullptr && getBus(true, 1)->isEnabled()) {
        scBus = getBusBuffer(buffer, true, 1);
        hasSc = (scBus.getNumChannels() > 0 && scBus.getNumSamples() >= numSamples);
    }

    const int chunkCap = juce::jmax(1, static_cast<int>(dryCopyL_.size()));
    const int numProcCh = juce::jmin(2, outCh);
    const int lag = juce::jlimit(0, bypassDelayMask_ - 2, reportedLatency_);

    int offset = 0;
    while (offset < numSamples) {
        const int n = juce::jmin(chunkCap, numSamples - offset);
        float* chL = mainOut.getWritePointer(0) + offset;
        float* chR = (numProcCh > 1) ? (mainOut.getWritePointer(1) + offset) : chL;

        // Snapshot dry input and prime latency-aligned bypass buffer
        for (int i = 0; i < n; ++i) {
            const float dL = chL[i];
            const float dR = chR[i];
            bypassDelayL_[static_cast<size_t>(bypassWriteIdx_)] = dL;
            bypassDelayR_[static_cast<size_t>(bypassWriteIdx_)] = dR;
            const int rIdx = (bypassWriteIdx_ - lag) & bypassDelayMask_;
            dryCopyL_[static_cast<size_t>(i)] = bypassDelayL_[static_cast<size_t>(rIdx)];
            dryCopyR_[static_cast<size_t>(i)] = bypassDelayR_[static_cast<size_t>(rIdx)];
            bypassWriteIdx_ = (bypassWriteIdx_ + 1) & bypassDelayMask_;
        }

        // Skip heavy DSP when completely settled in bypass
        if (bypassed && bypassGain_.isSettled() && bypassGain_.get() > 0.999f) {
            for (int i = 0; i < n; ++i) {
                chL[i] = dryCopyL_[static_cast<size_t>(i)];
                if (numProcCh > 1) chR[i] = dryCopyR_[static_cast<size_t>(i)];
            }
            offset += n;
            continue;
        }

        TransportInfo chunkTr = baseTr;
        if (chunkTr.isPlaying && chunkTr.bpm > 1.0 && offset > 0) {
            chunkTr.ppqPosition += (static_cast<double>(offset) / sampleRate_) * (std::clamp(chunkTr.bpm, 30.0, 300.0) / 60.0);
        }
        if (hasSc) {
            const float* scInL = scBus.getReadPointer(0) + offset;
            const float* scInR = scBus.getNumChannels() > 1 ? (scBus.getReadPointer(1) + offset) : scInL;
            std::copy_n(scInL, n, scBufL_.data());
            std::copy_n(scInR, n, scBufR_.data());
            chunkTr.sidechainL = scBufL_.data();
            chunkTr.sidechainR = scBufR_.data();
        }

        float* ptrs[2] = {chL, chR};
        dsp_->process(ptrs, numProcCh, n, chunkTr);

        // Smooth 5 ms crossfade between wet DSP output and latency-aligned dry bypass signal
        if (bypassed || !bypassGain_.isSettled() || bypassGain_.get() > 0.0001f) {
            for (int i = 0; i < n; ++i) {
                const float bg = bypassGain_.next();
                chL[i] = dsp::lerp(chL[i], dryCopyL_[static_cast<size_t>(i)], bg);
                if (numProcCh > 1) chR[i] = dsp::lerp(chR[i], dryCopyR_[static_cast<size_t>(i)], bg);
            }
        }

        offset += n;
    }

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

int ToysPluginProcessor::getCurrentProgram() { return currentProgram_.load(std::memory_order_relaxed); }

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
    currentProgram_.store(index, std::memory_order_relaxed);
    if (toyId_ == ToyId::ToyBoxRack) {
        if (auto* rack = getRackDsp()) {
            rack->loadRackPreset(index);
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
    xml->setAttribute("program", currentProgram_.load(std::memory_order_relaxed));
    copyXmlToBinary(*xml, destData);
}

void ToysPluginProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (!data || sizeInBytes <= 0) return;
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (!xml || !xml->hasTagName(apvts_.state.getType())) return;
    currentProgram_.store(xml->getIntAttribute("program", 0), std::memory_order_relaxed);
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

juce::File ToysPluginProcessor::getUserPresetDirectory() const {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("Toys")
        .getChildFile("Presets")
        .getChildFile(meta_.slug);
}

std::vector<juce::File> ToysPluginProcessor::scanUserPresets() const {
    std::vector<juce::File> out;
    const auto dir = getUserPresetDirectory();
    if (!dir.isDirectory()) return out;
    juce::Array<juce::File> found;
    dir.findChildFiles(found, juce::File::findFiles, false, "*.toyspreset");
    found.sort();
    for (const auto& f : found) out.push_back(f);
    return out;
}

bool ToysPluginProcessor::saveUserPreset(const juce::File& file) {
    juce::File target = file;
    if (!target.hasFileExtension(".toyspreset")) {
        target = target.withFileExtension(".toyspreset");
    }
    if (!target.getParentDirectory().exists()) {
        target.getParentDirectory().createDirectory();
    }
    auto root = std::make_unique<juce::XmlElement>("TOYS_PRESET");
    root->setAttribute("slug", meta_.slug);
    root->setAttribute("version", "1.0");
    auto state = apvts_.copyState();
    root->addChildElement(state.createXml().release());
    if (toyId_ == ToyId::ToyBoxRack && dsp_) {
        root->setAttribute("rackJson", juce::String(dsp_->getStateJson()));
    }
    return root->writeTo(target);
}

bool ToysPluginProcessor::loadUserPreset(const juce::File& file) {
    if (!file.existsAsFile()) return false;
    auto root = juce::XmlDocument::parse(file);
    if (!root || !root->hasTagName("TOYS_PRESET")) return false;
    if (root->hasAttribute("slug") && root->getStringAttribute("slug") != juce::String(meta_.slug)) {
        return false;
    }
    if (toyId_ == ToyId::ToyBoxRack && dsp_ && root->hasAttribute("rackJson")) {
        dsp_->setStateJson(root->getStringAttribute("rackJson").toStdString());
    }
    if (auto* paramsXml = root->getChildByName(apvts_.state.getType())) {
        apvts_.replaceState(juce::ValueTree::fromXml(*paramsXml));
        return true;
    }
    return false;
}

juce::AudioProcessorEditor* ToysPluginProcessor::createEditor() {
    if (toyId_ == ToyId::ToyBoxRack) {
        return new ToyBoxRackEditor(*this);
    }
    return new ToysPluginEditor(*this);
}

} // namespace toys::plugin
