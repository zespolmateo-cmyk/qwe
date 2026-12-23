#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

static constexpr int kChunk = 1024;   // dlugie bloki hosta sa dzielone

MateoVocalSuiteProcessor::MateoVocalSuiteProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput(mateo::params::pl("Wejście"), juce::AudioChannelSet::stereo(), true)
                         .withOutput(mateo::params::pl("Wyjście"), juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undoManager, "MateoVocalSuiteState", mateo::params::createParameterLayout()),
      currentPresetName(mateo::params::pl("Naturalny wokal R&B"))
{
    stateA = apvts.copyState();
    stateB = apvts.copyState();
    stylesA = stylesB = moduleStyleIdx;
    for (int pc = 0; pc < 12; ++pc) noteParams[static_cast<size_t>(pc)] = apvts.getRawParameterValue(mateo::params::noteLockParamId(pc));
}

void MateoVocalSuiteProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    rate = sampleRate;
    pitchTune.prepare(sampleRate);
    tone.prepare(sampleRate);
    dynamics.prepare(sampleRate);
    eq.prepare(sampleRate);
    doubler.prepare(sampleRate);
    delay.prepare(sampleRate);
    reverb.prepare(sampleRate);
    lufs.prepare(sampleRate);

    lastHqMode = readBool(mateo::params::ID::hqMode);
    int len = 1; while (len < juce::jmax(totalLatency(true), totalLatency(false)) + 8) len <<= 1;
    dryL.assign(static_cast<size_t>(len), 0.0f); dryR = dryL; dryWrite = 0;
    juce::ignoreUnused(samplesPerBlock);
    scratchL.assign(kChunk, 0.0f); scratchR.assign(kChunk, 0.0f);
    dryOutL.assign(kChunk, 0.0f); dryOutR.assign(kChunk, 0.0f);
    inputSmooth = mateo::dsp::dbToLin(readParam(mateo::params::ID::inputGain));
    gainK = 1.0f - std::exp(-1.0f / static_cast<float>(sampleRate * 0.015));
    dryDelay = dryDelayOld = totalLatency(lastHqMode); dryFade = 0.0f;
    bypassMix = readBool(mateo::params::ID::bypass) ? 1.0f : 0.0f;
    toneFade.x = readBool(mateo::params::ID::toneEnabled) ? 1.0f : 0.0f;
    dynFade.x  = readBool(mateo::params::ID::dynEnabled) ? 1.0f : 0.0f;
    eqFade.x   = readBool(mateo::params::ID::eqEnabled) ? 1.0f : 0.0f;
    wasPlaying = false; abTrimNow = 0.0f; slotSeconds = 0.0f;
    setLatencySamples(dryDelay);
}

void MateoVocalSuiteProcessor::releaseResources() {
    pitchTune.reset();
    tone.reset();
    dynamics.reset();
    eq.reset();
    doubler.reset();
    delay.reset();
    reverb.reset();
    lufs.reset();
}

bool MateoVocalSuiteProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == in || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

float MateoVocalSuiteProcessor::readParam(const char* id) const noexcept {
    if (auto* raw = apvts.getRawParameterValue(id))
        return raw->load(std::memory_order_relaxed);
    return 0.0f;
}

bool MateoVocalSuiteProcessor::readBool(const char* id) const noexcept {
    return readParam(id) >= 0.5f;
}

int MateoVocalSuiteProcessor::readInt(const char* id) const noexcept {
    return static_cast<int>(std::lround(readParam(id)));
}

uint16_t MateoVocalSuiteProcessor::readNoteLockMask() const noexcept {
    uint16_t mask = 0;
    for (size_t pc = 0; pc < 12; ++pc)
        if (noteParams[pc] != nullptr && noteParams[pc]->load(std::memory_order_relaxed) >= 0.5f)
            mask |= static_cast<uint16_t>(1u << pc);
    return mask;
}

template <class Fn>
void MateoVocalSuiteProcessor::runFaded(Fader& f, bool on, float* l, float* r, int n, Fn&& process) noexcept {
    const float target = on ? 1.0f : 0.0f;
    if (f.x == target) { process(on); return; }
    std::copy_n(l, n, scratchL.data());
    if (r) std::copy_n(r, n, scratchR.data());
    process(true);
    const float step = 1.0f / static_cast<float>(rate * 0.010);
    for (int i = 0; i < n; ++i) {
        f.x = on ? juce::jmin(1.0f, f.x + step) : juce::jmax(0.0f, f.x - step);
        l[i] = scratchL[static_cast<size_t>(i)] + f.x * (l[i] - scratchL[static_cast<size_t>(i)]);
        if (r) r[i] = scratchR[static_cast<size_t>(i)] + f.x * (r[i] - scratchR[static_cast<size_t>(i)]);
    }
}

mateo::dsp::DynamicsParams MateoVocalSuiteProcessor::getCurrentDynamicsParams() const noexcept {
    using namespace mateo::params::ID;
    mateo::dsp::DynamicsParams dp;
    dp.enabled      = readBool(dynEnabled);
    dp.gateThreshDb = readParam(dynGateThresh);
    dp.thresholdDb  = readParam(dynThreshold);
    dp.ratio        = readParam(dynRatio);
    dp.attackMs     = readParam(dynAttack);
    dp.releaseMs    = readParam(dynRelease);
    dp.makeupDb     = readParam(dynMakeup);
    dp.deEsserPct   = readParam(dynDeEsser);
    dp.mix          = readParam(dynMix);
    return dp;
}

mateo::dsp::EqParams MateoVocalSuiteProcessor::getCurrentEqParams() const noexcept {
    using namespace mateo::params::ID;
    mateo::dsp::EqParams p;
    p.enabled  = readBool(eqEnabled);
    p.hpfHz    = readParam(eqHpfHz);
    p.lowFreq  = readParam(eqLowFreq);
    p.lowGain  = readParam(eqLowGain);
    p.mid1Freq = readParam(eqMid1Freq);
    p.mid1Gain = readParam(eqMid1Gain);
    p.mid1Q    = readParam(eqMid1Q);
    p.mid2Freq = readParam(eqMid2Freq);
    p.mid2Gain = readParam(eqMid2Gain);
    p.mid2Q    = readParam(eqMid2Q);
    p.airFreq  = readParam(eqAirFreq);
    p.airGain  = readParam(eqAirGain);
    p.lpfHz    = readParam(eqLpfHz);
    return p;
}

void MateoVocalSuiteProcessor::setModuleStyleIndex(int modIdx, int styleIdx) {
    if (modIdx < 0 || modIdx >= 8) return;
    const int s = std::clamp(styleIdx, 0, mateo::PresetManager::kNumStyles - 1);
    moduleStyleIdx[static_cast<size_t>(modIdx)] = s;
    mateo::PresetManager::applyModuleStylePreset(apvts, modIdx, s);
}

void MateoVocalSuiteProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    using namespace mateo::params::ID;

    const int numSamples = buffer.getNumSamples();
    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear(ch, 0, numSamples);

    if (numSamples <= 0 || totalOut <= 0) return;

    if (totalIn == 1 && totalOut >= 2)
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);

    float* left = buffer.getWritePointer(0);
    float* right = (totalOut >= 2) ? buffer.getWritePointer(1) : nullptr;

    double bpm = 120.0;
    bool started = false;
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto hostBpm = pos->getBpm()) bpm = *hostBpm;
            const bool playing = pos->getIsPlaying();
            started = playing && !wasPlaying;
            wasPlaying = playing;
        }
    }
    const bool hq = readBool(hqMode);
    if (hq != lastHqMode) {
        lastHqMode = hq;
        dryDelayOld = dryDelay; dryDelay = totalLatency(hq); dryFade = 1.0f;
        triggerAsyncUpdate();
    }

    float peaks[4] {};
    for (int pos = 0; pos < numSamples; pos += kChunk)
        processChunk(left + pos, right ? right + pos : nullptr, juce::jmin(kChunk, numSamples - pos), hq, bpm, started && pos == 0, peaks);
    inPeakL.store(peaks[0], std::memory_order_relaxed);
    inPeakR.store(peaks[1], std::memory_order_relaxed);
    outPeakL.store(peaks[2], std::memory_order_relaxed);
    outPeakR.store(peaks[3], std::memory_order_relaxed);
}

void MateoVocalSuiteProcessor::processChunk(float* left, float* right, int numSamples, bool hq, double bpm, bool started, float* peaks) noexcept {
    using namespace mateo::params::ID;

    // wejscie: pomiar i zapis do drogi suchej
    const int mask = static_cast<int>(dryL.size()) - 1;
    for (int i = 0; i < numSamples; ++i) {
        left[i] = mateo::dsp::sanitize(left[i]);
        if (right) right[i] = mateo::dsp::sanitize(right[i]);
        const float r = right ? right[i] : left[i];
        peaks[0] = std::max(peaks[0], std::abs(left[i]));
        peaks[1] = std::max(peaks[1], std::abs(r));
        dryL[static_cast<size_t>(dryWrite)] = left[i];
        dryR[static_cast<size_t>(dryWrite)] = r;
        const float a = dryL[static_cast<size_t>((dryWrite - dryDelay) & mask)], b = dryR[static_cast<size_t>((dryWrite - dryDelay) & mask)];
        float dl = a, dr = b;
        if (dryFade > 0.0f) {
            dl += dryFade * (dryL[static_cast<size_t>((dryWrite - dryDelayOld) & mask)] - a);
            dr += dryFade * (dryR[static_cast<size_t>((dryWrite - dryDelayOld) & mask)] - b);
            dryFade = juce::jmax(0.0f, dryFade - 1.0f / static_cast<float>(rate * 0.010));
        }
        dryOutL[static_cast<size_t>(i)] = dl;
        dryOutR[static_cast<size_t>(i)] = dr;
        dryWrite = (dryWrite + 1) & mask;
    }
    lufs.measureMainIn(left, right, numSamples);

    // Input gain trim
    const float inLin = mateo::dsp::dbToLin(readParam(inputGain));
    for (int i = 0; i < numSamples; ++i) {
        inputSmooth += gainK * (inLin - inputSmooth);
        left[i] *= inputSmooth;
        if (right) right[i] *= inputSmooth;
    }

    // 1. STROJENIE
    {
        mateo::dsp::PitchTuneParams tp;
        tp.enabled          = readBool(tuneEnabled);
        tp.key              = readInt(tuneKey);
        tp.scale            = readInt(tuneScale);
        tp.noteLock         = readBool(tuneNoteLock);
        tp.customNoteMask   = readNoteLockMask();
        tp.mode             = readInt(tuneMode);
        tp.pitchPct         = readParam(tunePitchPct);
        tp.formantPct       = readParam(tuneFormantPct);
        tp.preserveVibrato  = readBool(tunePreserveVibrato);
        tp.sibilanceProtect = readBool(tuneSibilanceProtect);
        tp.speed            = readParam(tuneSpeed);
        tp.depth            = readParam(tuneDepth);
        tp.expression       = readParam(tuneExpression);
        tp.transition       = readParam(tuneTransition);
        tp.mix              = readParam(tuneMix);
        tp.hqMode           = hq;
        pitchTune.process(left, right, numSamples, tp);
    }

    // 2. BARWA
    {
        mateo::dsp::ToneParams tp;
        tp.enabled = readBool(toneEnabled);
        tp.mode    = readInt(toneMode);
        tp.drive   = readParam(toneDrive);
        tp.warmth  = readParam(toneWarmth);
        tp.body    = readParam(toneBody);
        tp.air     = readParam(toneAir);
        tp.mix     = readParam(toneMix);
        tp.hqMode  = hq;
        runFaded(toneFade, tp.enabled, left, right, numSamples, [&](bool on) { tp.enabled = on; tone.process(left, right, numSamples, tp); });
    }

    // 3. DYNAMIKA
    {
        auto dp = getCurrentDynamicsParams();
        runFaded(dynFade, dp.enabled, left, right, numSamples, [&](bool on) { dp.enabled = on; dynamics.process(left, right, numSamples, dp); });
    }

    // 4. KOREKTOR
    {
        auto ep = getCurrentEqParams();
        runFaded(eqFade, ep.enabled, left, right, numSamples, [&](bool on) { ep.enabled = on; eq.process(left, right, numSamples, ep); });
    }

    // 5. DUBLER
    {
        mateo::dsp::DoublerParams dbl;
        dbl.enabled     = readBool(dblEnabled);
        dbl.voices      = (readInt(dblVoices) == 1) ? 4 : 2;
        dbl.detuneCents = readParam(dblDetune);
        dbl.delayMs     = readParam(dblDelay);
        dbl.widthPct    = readParam(dblWidth);
        dbl.humanizePct = readParam(dblHumanize);
        dbl.lowCutHz    = readParam(dblLowCut);
        dbl.mix         = readParam(dblMix);
        doubler.process(left, right, numSamples, dbl);
    }

    // 6. OPÓŹNIENIE
    {
        mateo::dsp::DelayParams dl;
        dl.enabled     = readBool(dlyEnabled);
        dl.timeMs      = readParam(dlyTimeMs);
        dl.syncBpm     = readBool(dlySync);
        dl.syncDiv     = readInt(dlySyncDiv);
        dl.hostBpm     = bpm;
        dl.feedbackPct = readParam(dlyFeedback);
        dl.pingPong    = readBool(dlyPingPong);
        dl.lowCutHz    = readParam(dlyLowCut);
        dl.highCutHz   = readParam(dlyHighCut);
        dl.duckingPct  = readParam(dlyDucking);
        dl.mix         = readParam(dlyMix);
        delay.process(left, right, numSamples, dl);
    }

    // 7. POGŁOS
    {
        mateo::dsp::ReverbParams rv;
        rv.enabled    = readBool(revEnabled);
        rv.sizePct    = readParam(revSize);
        rv.decaySec   = readParam(revDecay);
        rv.preDelayMs = readParam(revPreDelay);
        rv.dampingPct = readParam(revDamping);
        rv.widthPct   = readParam(revWidth);
        rv.lowCutHz   = readParam(revLowCut);
        rv.duckingPct = readParam(revDucking);
        rv.mix        = readParam(revMix);
        reverb.process(left, right, numSamples, rv);
    }

    // 8. LUFS / PLATFORMY & True Peak Limiter
    {
        mateo::dsp::LufsParams lp;
        lp.enabled      = readBool(lufsEnabled);
        lp.platformIdx  = readInt(lufsPlatform);
        lp.autoMode     = readInt(lufsAutoMode);
        lp.targetLufs   = readParam(lufsTarget);
        lp.ceilingTpDb  = readParam(lufsCeilingTp);
        lp.autoStrength = readParam(lufsAutoStrength);
        lp.autoSpeed    = readParam(lufsAutoSpeed);
        lp.lraTargetLu  = readParam(lufsLraTarget);
        lp.limiterTpOn  = readBool(lufsLimiterTp);
        lp.autoLearn    = readBool(lufsAutoLearn);
        lp.restart      = started;

        // wyrownanie A/B: slot B dostaje taka poprawke, zeby gral tak glosno jak A (przed limiterem)
        const int slot = audioSlot.load(std::memory_order_acquire);
        if (slotChanged.exchange(false, std::memory_order_acq_rel)) { slotSeconds = 0.0f; liveGainDb.store(kUnknown, std::memory_order_relaxed); }
        const float ga = slotGainDb[0].load(std::memory_order_relaxed), gb = slotGainDb[1].load(std::memory_order_relaxed);
        const float wantTrim = (slot == 1 && readBool(abLoudnessMatch) && ga != kUnknown && gb != kUnknown) ? juce::jlimit(-12.0f, 12.0f, ga - gb) : 0.0f;
        if (std::abs(wantTrim - abTrimNow) > 0.01f) { abTrimNow = wantTrim; slotSeconds = 0.0f; }
        lp.outputTrimDb = readParam(outputGain) + abTrimNow;
        lufs.process(left, right, numSamples, lp);
    }

    // obejscie: oryginal z tym samym opoznieniem, przejscie bez trzasku
    const bool byp = readBool(bypass);
    const float step = 1.0f / static_cast<float>(rate * 0.010);
    for (int i = 0; i < numSamples; ++i) {
        bypassMix = byp ? juce::jmin(1.0f, bypassMix + step) : juce::jmax(0.0f, bypassMix - step);
        if (bypassMix > 0.0f) {
            left[i] += bypassMix * (dryOutL[static_cast<size_t>(i)] - left[i]);
            if (right) right[i] += bypassMix * (dryOutR[static_cast<size_t>(i)] - right[i]);
            if (bypassMix >= 1.0f) { left[i] = dryOutL[static_cast<size_t>(i)]; if (right) right[i] = dryOutR[static_cast<size_t>(i)]; }
        }
        peaks[2] = std::max(peaks[2], std::abs(left[i]));
        peaks[3] = std::max(peaks[3], std::abs(right ? right[i] : left[i]));
    }
    lufs.measureOut(left, right, numSamples);

    // zapamietanie, ile dany slot dodaje glosnosci (po 3,5 s sluchania)
    if (!byp && lufs.getMainInShortTerm() > -50.0f && lufs.getOutShortTerm() > -50.0f) {
        slotSeconds += static_cast<float>(numSamples / rate);
        const auto s = static_cast<size_t>(audioSlot.load(std::memory_order_relaxed));
        if (slotSeconds > 3.5f) {
            const float g = lufs.getOutShortTerm() - abTrimNow - lufs.getMainInShortTerm();
            liveGainDb.store(g, std::memory_order_relaxed);
            if (slotGainDb[s].load(std::memory_order_relaxed) == kUnknown) slotGainDb[s].store(g, std::memory_order_relaxed);
        }
    }
}

int MateoVocalSuiteProcessor::getNumPrograms() {
    return mateo::PresetManager::getTotalGlobalPresets();
}

int MateoVocalSuiteProcessor::getCurrentProgram() {
    return currentProgramIdx;
}

void MateoVocalSuiteProcessor::setCurrentProgram(int index) {
    if (index < 0 || index >= getNumPrograms()) return;
    currentProgramIdx = index;
    currentPresetName = mateo::PresetManager::getGlobalPresetName(index);
    mateo::PresetManager::applyFactoryPreset(apvts, index);
    const int fCount = static_cast<int>(mateo::PresetManager::getFactoryPresets().size());
    if (index >= fCount) {
        const int s = index - fCount;
        moduleStyleIdx.fill(s);
    }
}

const juce::String MateoVocalSuiteProcessor::getProgramName(int index) {
    return mateo::PresetManager::getGlobalPresetName(index);
}

// Obejscie i wlacznik wyrownania glosnosci sa wspolne dla A i B
juce::ValueTree MateoVocalSuiteProcessor::withCommonSettings(const juce::ValueTree& slot) const {
    auto v = slot.createCopy();
    for (const char* id : { mateo::params::ID::bypass, mateo::params::ID::abLoudnessMatch }) {
        auto child = v.getChildWithProperty("id", juce::String(id));
        if (child.isValid()) child.setProperty("value", readParam(id), nullptr);
    }
    return v;
}

void MateoVocalSuiteProcessor::selectSlotAB(bool useB) {
    if (useB == slotBActive) return;
    (slotBActive ? stateB : stateA) = apvts.copyState();
    (slotBActive ? stylesB : stylesA) = moduleStyleIdx;
    if (const float g = liveGainDb.exchange(kUnknown); g != kUnknown) slotGainDb[slotBActive ? 1u : 0u].store(g);
    slotBActive = useB;
    apvts.replaceState(withCommonSettings(slotBActive ? stateB : stateA));
    moduleStyleIdx = slotBActive ? stylesB : stylesA;
    audioSlot.store(useB ? 1 : 0, std::memory_order_release);
    slotChanged.store(true, std::memory_order_release);
}

void MateoVocalSuiteProcessor::copyCurrentToOtherAB() {
    (slotBActive ? stateA : stateB) = apvts.copyState();
    (slotBActive ? stylesA : stylesB) = moduleStyleIdx;
    const float live = liveGainDb.load();
    const auto cur = live != kUnknown ? live : slotGainDb[slotBActive ? 1u : 0u].load();
    slotGainDb[slotBActive ? 0u : 1u].store(cur);
}

void MateoVocalSuiteProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("presetName", currentPresetName, nullptr);
    state.setProperty("program", currentProgramIdx, nullptr);
    auto join = [](const std::array<int, 8>& a) { juce::StringArray s; for (int v : a) s.add(juce::String(v)); return s.joinIntoString(","); };
    state.setProperty("styles", join(moduleStyleIdx), nullptr);
    state.setProperty("slotB", slotBActive, nullptr);
    state.setProperty("otherStyles", join(slotBActive ? stylesA : stylesB), nullptr);
    state.setProperty("otherSlot", (slotBActive ? stateA : stateB).toXmlString(juce::XmlElement::TextFormat().singleLine()), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void MateoVocalSuiteProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    auto vt = juce::ValueTree::fromXml(*xml);
    if (vt.hasProperty("presetName")) currentPresetName = vt.getProperty("presetName").toString();
    currentProgramIdx = juce::jlimit(0, getNumPrograms() - 1, static_cast<int>(vt.getProperty("program", 0)));
    auto split = [](const juce::String& s, std::array<int, 8>& a) {
        const auto t = juce::StringArray::fromTokens(s, ",", "");
        if (t.size() == 8) for (int i = 0; i < 8; ++i) a[static_cast<size_t>(i)] = juce::jlimit(0, mateo::PresetManager::kNumStyles - 1, t[i].getIntValue());
    };
    split(vt.getProperty("styles").toString(), moduleStyleIdx);
    stylesA = stylesB = moduleStyleIdx;
    slotBActive = vt.getProperty("slotB", false);
    split(vt.getProperty("otherStyles").toString(), slotBActive ? stylesA : stylesB);
    const auto other = juce::ValueTree::fromXml(vt.getProperty("otherSlot").toString());
    for (const char* k : { "presetName", "program", "styles", "slotB", "otherStyles", "otherSlot" }) vt.removeProperty(k, nullptr);
    apvts.replaceState(vt);
    stateA = apvts.copyState();
    stateB = apvts.copyState();
    if (other.isValid() && other.hasType(apvts.state.getType())) (slotBActive ? stateA : stateB) = other;
    slotGainDb[0].store(kUnknown); slotGainDb[1].store(kUnknown);
    audioSlot.store(slotBActive ? 1 : 0); slotChanged.store(true);
    undoManager.clearUndoHistory();
}

juce::AudioProcessorEditor* MateoVocalSuiteProcessor::createEditor() {
    return new MateoVocalSuiteEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new MateoVocalSuiteProcessor();
}
