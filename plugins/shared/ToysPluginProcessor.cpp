#include "ToysPluginProcessor.h"
#include "ToysBuildInfo.h"
#include "ToysPluginEditor.h"
#include "ToysReportSender.h"
#include "ToyBoxRackEditor.h"

namespace toys::plugin {

namespace {

juce::String wrapperFormatLabel(juce::AudioProcessor::WrapperType wt) {
    if (wt == juce::AudioProcessor::wrapperType_Undefined)
        return "CLAP/Host";
    return juce::AudioProcessor::getWrapperTypeDescription(wt);
}

juce::String cpuArchLabel() {
#if defined(__aarch64__) || defined(_M_ARM64)
    return "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
    return "x86_64";
#elif defined(__i386__) || defined(_M_IX86)
    return "x86";
#elif defined(__arm__) || defined(_M_ARM)
    return "arm";
#else
    return "unknown";
#endif
}

void snapNormalizedParameters(juce::AudioProcessor& proc) {
    for (auto* p : proc.getParameters()) {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            const float cur01 = ranged->getValue();
            const float snapped01 = ranged->convertTo0to1(ranged->convertFrom0to1(cur01));
            if (!juce::approximatelyEqual(cur01, snapped01)) {
                ranged->setValueNotifyingHost(snapped01);
            }
        }
    }
}

} // namespace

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

    if (dsp_) {
        for (size_t i = 0; i < paramPtrs_.size(); ++i) {
            if (auto* ptr = paramPtrs_[i]) {
                dsp_->setParam(static_cast<int>(i), ptr->load(std::memory_order_relaxed));
            }
        }
        const int initLat = dsp_->getLatencySamples();
        reportedLatency_.store(initLat, std::memory_order_relaxed);
        setLatencySamples(initLat);
    }

    if (toys::buildInfo::autoCrashReportEnabled()) {
        const juce::String about = toys::buildInfo::diagnosticHeader()
                                 + "\nPlugin: " + juce::String(meta_.name)
                                 + " (" + juce::String(meta_.slug) + ", " + juce::String(meta_.code) + ")"
                                 + "\nFormat: " + wrapperFormatLabel(wrapperType);
        toys::crashReports::install(toys::crashReports::defaultFolder(), about);
    }

    recordStep("Loaded " + juce::String(meta_.name) + " (" + wrapperFormatLabel(wrapperType) + ")");
    updateCrashSnapshot();

    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr) {
        latencyTimer_.startTimerHz(20);
        if (toys::buildInfo::autoCrashReportEnabled()
            && toys::ReportSender::server().isNotEmpty()) {
            const auto alive = alive_;
            juce::MessageManager::callAsync([this, alive] {
                if (alive->load(std::memory_order_acquire))
                    drainPendingCrashReports();
            });
        }
    }
}

ToysPluginProcessor::~ToysPluginProcessor() {
    latencyTimer_.stopTimer();
    alive_->store(false, std::memory_order_release);
    crashDrainSender_.reset();
    if (inFlightCrash_.has_value()) {
        toys::crashReports::completeClaim(*inFlightCrash_, false);
        inFlightCrash_.reset();
    }
}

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
    const double sr = juce::jmax(8000.0, sampleRate);
    const int blk = juce::jmax(64, samplesPerBlock);
    sampleRate_.store(sr, std::memory_order_relaxed);
    maxBlock_.store(blk, std::memory_order_relaxed);
    scBufL_.assign(static_cast<size_t>(blk), 0.0f);
    scBufR_.assign(static_cast<size_t>(blk), 0.0f);
    dryCopyL_.assign(static_cast<size_t>(blk), 0.0f);
    dryCopyR_.assign(static_cast<size_t>(blk), 0.0f);
    std::fill(bypassDelayL_.begin(), bypassDelayL_.end(), 0.0f);
    std::fill(bypassDelayR_.begin(), bypassDelayR_.end(), 0.0f);
    bypassWriteIdx_ = 0;

    bypassGain_.prepare(sr, 5.0f);
    const bool isByp = bypassParam_ != nullptr && bypassParam_->get();
    bypassGain_.setCurrentAndTarget(isByp ? 1.0f : 0.0f);

    if (dsp_) {
        // Push initial APVTS params before prepare so initial latency/smoothers are exact
        for (size_t i = 0; i < paramPtrs_.size(); ++i) {
            if (auto* ptr = paramPtrs_[i]) {
                dsp_->setParam(static_cast<int>(i), ptr->load(std::memory_order_relaxed));
            }
        }
        dsp_->prepare(sr, blk);
        const int lat = dsp_->getLatencySamples();
        reportedLatency_.store(lat, std::memory_order_relaxed);
        setLatencySamples(lat);
    }

    recordStep("prepareToPlay " + juce::String(sr, 0) + " Hz / " + juce::String(blk) + " blk");
    updateCrashSnapshot();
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
    if (curLat != reportedLatency_.load(std::memory_order_relaxed)) {
        reportedLatency_.store(curLat, std::memory_order_relaxed);
    }

    const bool bypassed = forceBypass || (bypassParam_ != nullptr && bypassParam_->get());
    bypassGain_.setTarget(bypassed ? 1.0f : 0.0f);

    TransportInfo baseTr;
    baseTr.midiNote = activeMidiNote_;
    baseTr.midiVelocity = activeMidiVel_;
    if (auto* ph = getPlayHead()) {
        if (const auto pos = ph->getPosition()) {
            if (const auto bpm = pos->getBpm()) {
                baseTr.bpm = *bpm;
                if (*bpm > 1.0) {
                    lastBpm_.store(*bpm, std::memory_order_relaxed);
                }
            }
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
    const int lag = juce::jlimit(0, bypassDelayMask_ - 2, reportedLatency_.load(std::memory_order_relaxed));
    const double sr = sampleRate_.load(std::memory_order_relaxed);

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
            chunkTr.ppqPosition += (static_cast<double>(offset) / sr) * (std::clamp(chunkTr.bpm, 30.0, 300.0) / 60.0);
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

        // Push mono-sum output into lock-free ring buffer for live UI FFT/oscilloscope
        uint32_t wp = vizScopeWrite_.load(std::memory_order_relaxed);
        bool sawSignal = false;
        for (int i = 0; i < n; ++i) {
            const float mono = (numProcCh > 1) ? 0.5f * (chL[i] + chR[i]) : chL[i];
            if (std::fabs(mono) > 1.0e-5f) sawSignal = true;
            vizScopeRing_[wp & (kVizScopeSize - 1u)].store(mono, std::memory_order_relaxed);
            ++wp;
        }
        vizScopeWrite_.store(wp, std::memory_order_release);
        if (sawSignal) vizScopeHasAudio_.store(true, std::memory_order_relaxed);

        offset += n;
    }

    const auto m = dsp_->getMeters();
    const juce::SpinLock::ScopedTryLockType lock(meterLock_);
    if (lock.isLocked()) {
        cachedMeters_ = m;
    }
}

bool ToysPluginProcessor::copyRecentScopeSamples(float* dst512) const noexcept {
    if (dst512 == nullptr || !vizScopeHasAudio_.load(std::memory_order_relaxed)) return false;
    const uint32_t wp = vizScopeWrite_.load(std::memory_order_acquire);
    const uint32_t start = wp - kVizScopeSize;
    float energy = 0.0f;
    for (uint32_t i = 0; i < kVizScopeSize; ++i) {
        const float s = vizScopeRing_[(start + i) & (kVizScopeSize - 1u)].load(std::memory_order_relaxed);
        dst512[i] = s;
        energy += std::fabs(s);
    }
    return energy > 1.0e-4f;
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

bool ToysPluginProcessor::isParamLocked(const juce::String& paramId) const {
    const juce::SpinLock::ScopedLockType lock(lockMutex_);
    return lockedParamIds_.find(paramId) != lockedParamIds_.end();
}

void ToysPluginProcessor::setParamLocked(const juce::String& paramId, bool locked) {
    const juce::SpinLock::ScopedLockType lock(lockMutex_);
    if (locked) lockedParamIds_.insert(paramId);
    else lockedParamIds_.erase(paramId);
}

void ToysPluginProcessor::clearLockedParams() {
    const juce::SpinLock::ScopedLockType lock(lockMutex_);
    lockedParamIds_.clear();
}

bool ToysPluginProcessor::hasLockedParams() const {
    const juce::SpinLock::ScopedLockType lock(lockMutex_);
    return !lockedParamIds_.empty();
}

void ToysPluginProcessor::syncLatencyOnMessageThread(bool refreshFromDsp) {
    if (refreshFromDsp && dsp_) {
        reportedLatency_.store(dsp_->getLatencySamples(), std::memory_order_relaxed);
    }
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating()) {
        if (!mm->isThisTheMessageThread()) return;
    }
    const int lat = reportedLatency_.load(std::memory_order_relaxed);
    if (lat != getLatencySamples()) {
        setLatencySamples(lat);
    }
}

void ToysPluginProcessor::loadPresetByIndex(int index) {
    currentProgram_.store(index, std::memory_order_relaxed);
    if (toyId_ == ToyId::ToyBoxRack) {
        if (auto* rack = getRackDsp()) {
            std::vector<std::pair<int, float>> savedLocked;
            for (int i = 0; i < ToyBoxRackProcessor::kNumGlobalParams && i < static_cast<int>(meta_.params.size()); ++i) {
                const juce::String pid(meta_.params[static_cast<size_t>(i)].id);
                if (isParamLocked(pid)) {
                    const float cur = (static_cast<size_t>(i) < paramPtrs_.size() && paramPtrs_[static_cast<size_t>(i)] != nullptr)
                                          ? paramPtrs_[static_cast<size_t>(i)]->load(std::memory_order_relaxed)
                                          : rack->getParam(i);
                    savedLocked.emplace_back(i, cur);
                }
            }

            rack->loadRackPreset(index);

            for (const auto& [idx, val] : savedLocked) {
                rack->setParam(idx, val);
            }

            for (int i = 0; i < ToyBoxRackProcessor::kNumGlobalParams && i < static_cast<int>(meta_.params.size()); ++i) {
                const juce::String pid(meta_.params[static_cast<size_t>(i)].id);
                if (isParamLocked(pid)) continue;
                if (auto* param = apvts_.getParameter(pid)) {
                    const float val = rack->getParam(i);
                    param->setValueNotifyingHost(param->convertTo0to1(val));
                }
            }
        }
        syncLatencyOnMessageThread(true);
        recordStep("Loaded rack preset #" + juce::String(index) + " (" + getProgramName(index) + ")");
        updateCrashSnapshot();
        return;
    }
    if (index < 0 || index >= static_cast<int>(meta_.presets.size())) return;
    const auto& preset = meta_.presets[static_cast<size_t>(index)];
    for (size_t i = 0; i < preset.values.size() && i < meta_.params.size(); ++i) {
        const juce::String pid(meta_.params[i].id);
        if (isParamLocked(pid)) continue;
        if (auto* param = apvts_.getParameter(pid)) {
            param->setValueNotifyingHost(param->convertTo0to1(preset.values[i]));
        }
    }
    if (dsp_) {
        for (size_t i = 0; i < paramPtrs_.size(); ++i) {
            if (auto* ptr = paramPtrs_[i]) dsp_->setParam(static_cast<int>(i), ptr->load(std::memory_order_relaxed));
        }
    }
    syncLatencyOnMessageThread(true);
    recordStep("Loaded preset #" + juce::String(index) + " (" + juce::String(preset.name) + ")");
    updateCrashSnapshot();
}

void ToysPluginProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts_.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (toyId_ == ToyId::ToyBoxRack && dsp_) {
        for (size_t i = 0; i < paramPtrs_.size(); ++i) {
            if (auto* ptr = paramPtrs_[i]) dsp_->setParam(static_cast<int>(i), ptr->load(std::memory_order_relaxed));
        }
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
    snapNormalizedParameters(*this);
    if (dsp_) {
        for (size_t i = 0; i < paramPtrs_.size(); ++i) {
            if (auto* ptr = paramPtrs_[i]) dsp_->setParam(static_cast<int>(i), ptr->load(std::memory_order_relaxed));
        }
    }
    syncLatencyOnMessageThread(true);
    recordStep("Restored state (" + juce::String(sizeInBytes) + " bytes)");
    updateCrashSnapshot();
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

juce::String ToysPluginProcessor::buildDiagnosticDetails() const {
    const juce::PluginHostType hostType;
    const juce::String hostDesc = toys::crashReports::scrubHomePath(juce::String(hostType.getHostDescription()));
    juce::String hostPath = juce::PluginHostType::getHostPath();
    if (hostPath.isEmpty()) {
        hostPath = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName();
    }
    hostPath = toys::crashReports::scrubHomePath(hostPath);

    const juce::String osName = juce::SystemStats::getOperatingSystemName().trim();
    const juce::String cpuModel = juce::SystemStats::getCpuModel().trim();
    const juce::String cpuVendor = juce::SystemStats::getCpuVendor().trim();
    const int cores = juce::SystemStats::getNumCpus();
    const int ramMb = juce::SystemStats::getMemorySizeInMegabytes();

    const int inCh = getTotalNumInputChannels();
    const int outCh = getTotalNumOutputChannels();
    const bool sidechainEnabled = (getBusCount(true) > 1
                                   && getBus(true, 1) != nullptr
                                   && getBus(true, 1)->isEnabled());
    const bool bypassed = (bypassParam_ != nullptr && bypassParam_->get());
    const int progIdx = currentProgram_.load(std::memory_order_relaxed);
    juce::String presetName = "Default";
    if (toyId_ == ToyId::ToyBoxRack) {
        const auto& rackPresets = ToyBoxRackProcessor::getRackPresets();
        presetName = (progIdx >= 0 && progIdx < static_cast<int>(rackPresets.size()))
                         ? juce::String(rackPresets[static_cast<size_t>(progIdx)].name)
                         : juce::String("Init Rack");
    } else if (progIdx >= 0 && progIdx < static_cast<int>(meta_.presets.size())) {
        presetName = juce::String(meta_.presets[static_cast<size_t>(progIdx)].name);
    }

    juce::String out;
    out.preallocateBytes(2048);
    out << toys::buildInfo::diagnosticHeader() << "\n";
    out << "Plugin: " << meta_.name << " (slug: " << meta_.slug << ", code: " << meta_.code
        << ", format: " << wrapperFormatLabel(wrapperType) << ")\n";
    out << "Host: " << (hostDesc.isNotEmpty() ? hostDesc : juce::String("Unknown"))
        << " (" << hostPath << ")\n";
    out << "System: " << osName
        << ", " << (cpuModel.isNotEmpty() ? cpuModel : juce::String("Unknown CPU"))
        << " (" << (cpuVendor.isNotEmpty() ? cpuVendor : juce::String("unknown")) << ")"
        << ", " << cpuArchLabel()
        << ", " << cores << " cores"
        << ", " << ramMb << " MB RAM\n";
    out << "Sample rate: " << juce::String(sampleRate_.load(std::memory_order_relaxed), 0) << " Hz"
        << ", Block size: " << maxBlock_.load(std::memory_order_relaxed)
        << ", In: " << inCh << " ch"
        << ", Out: " << outCh << " ch"
        << ", Sidechain: " << (sidechainEnabled ? "on" : "off")
        << ", Bypass: " << (bypassed ? "on" : "off")
        << ", PDC latency: " << reportedLatency_.load(std::memory_order_relaxed) << " samples\n";
    out << "Preset: " << presetName << " (#" << progIdx << ")\n";

    if (toyId_ == ToyId::ToyBoxRack && dsp_) {
        const auto rackJson = dsp_->getStateJson();
        out << "Rack state: " << (rackJson.empty() ? juce::String("{}") : juce::String(rackJson));
    } else {
        out << "Parameters: ";
        for (size_t i = 0; i < meta_.params.size(); ++i) {
            if (i > 0) out << ", ";
            const auto& p = meta_.params[i];
            const float v = (i < paramPtrs_.size() && paramPtrs_[i] != nullptr)
                                ? paramPtrs_[i]->load(std::memory_order_relaxed)
                                : p.defaultVal;
            out << p.id << "=";
            if (p.kind == ParamKind::Bool) {
                out << (v >= 0.5f ? "1" : "0");
            } else if (p.kind == ParamKind::Choice) {
                out << static_cast<int>(std::round(v));
            } else {
                out << juce::String(v, 3);
            }
        }
    }
    return out;
}

void ToysPluginProcessor::recordStep(const juce::String& what) {
    toys::crashReports::step(what);
}

void ToysPluginProcessor::updateCrashSnapshot() {
    toys::crashReports::updateStateSnapshot(buildDiagnosticDetails());
}

void ToysPluginProcessor::drainPendingCrashReports() {
    if (!toys::buildInfo::autoCrashReportEnabled() || toys::ReportSender::server().isEmpty())
        return;
    if (alive_ == nullptr || !alive_->load(std::memory_order_acquire))
        return;
    if (crashDrainSender_ && crashDrainSender_->isSending())
        return;

    auto claim = toys::crashReports::claimPending(toys::crashReports::defaultFolder());
    if (!claim.has_value())
        return;

    if (!crashDrainSender_)
        crashDrainSender_ = std::make_unique<toys::ReportSender>();

    inFlightCrash_ = *claim;
    const auto alive = alive_;
    const auto claimedCopy = *claim;
    crashDrainSender_->sendRawJson(claimedCopy.jsonText, [this, alive, claimedCopy](int status) {
        const bool delivered = (status == 200);
        toys::crashReports::completeClaim(claimedCopy, delivered);
        if (!alive->load(std::memory_order_acquire))
            return;
        inFlightCrash_.reset();
        if (delivered && juce::MessageManager::getInstanceWithoutCreating() != nullptr) {
            juce::MessageManager::callAsync([this, alive] {
                if (alive->load(std::memory_order_acquire))
                    drainPendingCrashReports();
            });
        }
    });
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
        for (size_t i = 0; i < paramPtrs_.size(); ++i) {
            if (auto* ptr = paramPtrs_[i]) dsp_->setParam(static_cast<int>(i), ptr->load(std::memory_order_relaxed));
        }
        root->setAttribute("rackJson", juce::String(dsp_->getStateJson()));
    }
    const bool ok = root->writeTo(target);
    if (ok) {
        recordStep("Saved user preset " + target.getFileName());
        updateCrashSnapshot();
    }
    return ok;
}

bool ToysPluginProcessor::loadUserPreset(const juce::File& file) {
    if (!file.existsAsFile()) return false;
    auto root = juce::XmlDocument::parse(file);
    if (!root || !root->hasTagName("TOYS_PRESET")) return false;
    if (root->hasAttribute("slug") && root->getStringAttribute("slug") != juce::String(meta_.slug)) {
        return false;
    }

    struct SavedParam {
        int idx = 0;
        juce::String id;
        float value = 0.0f;
    };
    std::vector<SavedParam> savedLocked;
    for (size_t i = 0; i < meta_.params.size(); ++i) {
        const juce::String pid(meta_.params[i].id);
        if (isParamLocked(pid)) {
            const float cur = (i < paramPtrs_.size() && paramPtrs_[i] != nullptr)
                                  ? paramPtrs_[i]->load(std::memory_order_relaxed)
                                  : meta_.params[i].defaultVal;
            savedLocked.push_back({static_cast<int>(i), pid, cur});
        }
    }

    if (toyId_ == ToyId::ToyBoxRack && dsp_ && root->hasAttribute("rackJson")) {
        dsp_->setStateJson(root->getStringAttribute("rackJson").toStdString());
        for (const auto& sp : savedLocked) {
            if (sp.idx < ToyBoxRackProcessor::kNumGlobalParams) {
                dsp_->setParam(sp.idx, sp.value);
            }
        }
    }
    if (auto* paramsXml = root->getChildByName(apvts_.state.getType())) {
        apvts_.replaceState(juce::ValueTree::fromXml(*paramsXml));
        snapNormalizedParameters(*this);
        for (const auto& sp : savedLocked) {
            if (auto* param = apvts_.getParameter(sp.id)) {
                param->setValueNotifyingHost(param->convertTo0to1(sp.value));
            }
            if (toyId_ == ToyId::ToyBoxRack && dsp_ && sp.idx < ToyBoxRackProcessor::kNumGlobalParams) {
                dsp_->setParam(sp.idx, sp.value);
            }
        }
        if (dsp_) {
            for (size_t i = 0; i < paramPtrs_.size(); ++i) {
                if (auto* ptr = paramPtrs_[i]) dsp_->setParam(static_cast<int>(i), ptr->load(std::memory_order_relaxed));
            }
        }
        syncLatencyOnMessageThread(true);
        recordStep("Loaded user preset " + file.getFileName());
        updateCrashSnapshot();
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
