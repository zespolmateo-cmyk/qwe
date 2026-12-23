#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include "PluginParameters.h"
#include "PresetManager.h"
#include "DSP/PitchTuneModule.h"
#include "DSP/ToneModule.h"
#include "DSP/DynamicsModule.h"
#include "DSP/EqModule.h"
#include "DSP/DoublerModule.h"
#include "DSP/DelayModule.h"
#include "DSP/ReverbModule.h"
#include "DSP/LufsModule.h"

class MateoVocalSuiteProcessor : public juce::AudioProcessor, private juce::AsyncUpdater {
public:
    MateoVocalSuiteProcessor();
    ~MateoVocalSuiteProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Mateo Vocal Suite"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter(mateo::params::ID::bypass); }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    juce::UndoManager& getUndoManager() noexcept { return undoManager; }

    // A/B compare with optional loudness match
    void selectSlotAB(bool useB);
    void copyCurrentToOtherAB();
    bool isSlotBActive() const noexcept { return slotBActive; }

    // Per-tab style preset tracking
    int getModuleStyleIndex(int modIdx) const noexcept {
        return (modIdx >= 0 && modIdx < 8) ? moduleStyleIdx[static_cast<size_t>(modIdx)] : 0;
    }
    void setModuleStyleIndex(int modIdx, int styleIdx);

    // Telemetry getters for GUI
    const mateo::dsp::PitchTuneModule& getPitchTune() const noexcept { return pitchTune; }
    const mateo::dsp::ToneModule& getTone() const noexcept { return tone; }
    const mateo::dsp::DynamicsModule& getDynamics() const noexcept { return dynamics; }
    mateo::dsp::DynamicsParams getCurrentDynamicsParams() const noexcept;
    const mateo::dsp::EqModule& getEqModule() const noexcept { return eq; }
    mateo::dsp::EqParams getCurrentEqParams() const noexcept;
    const mateo::dsp::DelayModule& getDelay() const noexcept { return delay; }
    mateo::dsp::LufsModule& getLufs() noexcept { return lufs; }
    const mateo::dsp::LufsModule& getLufs() const noexcept { return lufs; }

    float getInPeakL() const noexcept  { return inPeakL.load(std::memory_order_relaxed); }
    float getInPeakR() const noexcept  { return inPeakR.load(std::memory_order_relaxed); }
    float getOutPeakL() const noexcept { return outPeakL.load(std::memory_order_relaxed); }
    float getOutPeakR() const noexcept { return outPeakR.load(std::memory_order_relaxed); }

    void setCurrentPresetName(const juce::String& name) { currentPresetName = name; }
    juce::String getCurrentPresetName() const { return currentPresetName; }

private:
    float readParam(const char* id) const noexcept;
    bool readBool(const char* id) const noexcept;
    int readInt(const char* id) const noexcept;
    uint16_t readNoteLockMask() const noexcept;
    int totalLatency(bool hq) const noexcept { return pitchTune.getLatencySamples(hq) + lufs.getLatencySamples(); }
    void handleAsyncUpdate() override { setLatencySamples(totalLatency(readBool(mateo::params::ID::hqMode))); }

    // plynne wlaczanie i wylaczanie modulu (bez trzasku)
    struct Fader { float x = 0.0f; };
    template <class Fn> void runFaded(Fader& f, bool on, float* l, float* r, int n, Fn&& process) noexcept;

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

    mateo::dsp::PitchTuneModule pitchTune;
    mateo::dsp::ToneModule tone;
    mateo::dsp::DynamicsModule dynamics;
    mateo::dsp::EqModule eq;
    mateo::dsp::DoublerModule doubler;
    mateo::dsp::DelayModule delay;
    mateo::dsp::ReverbModule reverb;
    mateo::dsp::LufsModule lufs;

    juce::ValueTree stateA, stateB;
    bool slotBActive = false;
    // wyrownanie glosnosci A/B: porownuje wzmocnienie calego toru, wiec nie zalezy od miejsca w utworze
    static constexpr float kUnknown = 999.0f;
    std::array<std::atomic<float>, 2> slotGainDb { kUnknown, kUnknown };
    std::atomic<float> liveGainDb { kUnknown };
    std::atomic<int> audioSlot { 0 };
    std::atomic<bool> slotChanged { false };
    float abTrimNow = 0.0f, slotSeconds = 0.0f;
    juce::ValueTree withCommonSettings(const juce::ValueTree& slot) const;

    std::array<const std::atomic<float>*, 12> noteParams {};
    std::vector<float> dryL, dryR, scratchL, scratchR, dryOutL, dryOutR;   // droga sucha dla obejscia
    float inputSmooth = 1.0f, gainK = 0.01f;
    std::array<int, 8> stylesA {}, stylesB {};
    void processChunk(float* left, float* right, int n, bool hq, double bpm, bool started, float* peaks) noexcept;
    int dryWrite = 0, dryDelay = 0, dryDelayOld = 0;
    float bypassMix = 0.0f, dryFade = 0.0f;
    Fader toneFade, dynFade, eqFade;
    bool wasPlaying = false;

    std::array<int, 8> moduleStyleIdx { 0, 1, 2, 5, 4, 3, 6, 7 }; // matches approved v1.3 mockups!
    int currentProgramIdx = 0;
    juce::String currentPresetName;
    bool lastHqMode = true;
    double rate = 48000.0;

    std::atomic<float> inPeakL{0.0f}, inPeakR{0.0f};
    std::atomic<float> outPeakL{0.0f}, outPeakR{0.0f};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MateoVocalSuiteProcessor)
};
