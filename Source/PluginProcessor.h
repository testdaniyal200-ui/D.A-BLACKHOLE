// BLACKHOLE — PluginProcessor.h
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/SpectralEngine.h"
#include "Presets/FactoryPresets.h"

class BlackholeAudioProcessor : public juce::AudioProcessor {
public:
    BlackholeAudioProcessor();
    ~BlackholeAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter("bypass"); }
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BLACKHOLE"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return BH::kNumPresets; }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Parameters
    juce::AudioProcessorValueTreeState apvts;
    BH::SpectralEngine& engine() { return dsp; }

    // Preset management
    int loadFactoryPreset(int index);
    int getCurrentPresetIndex() const { return currentPreset; }
    void setCurrentPresetIndex(int i) { currentPreset = i; }
    bool isCustom() const { return customFlag; }
    void setCustom(bool c) { customFlag = c; }
    bool matchesFactory(int index) const;
    juce::String currentPresetName() const;

    // LIVE/STILL (stored in project state, not in audio presets)
    bool isAnimationLive() const { return animationLive; }
    void setAnimationLive(bool live) { animationLive = live; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    BH::SpectralEngine dsp;
    std::atomic<float>* pGravity = nullptr;
    std::atomic<float>* pPitchDive = nullptr;
    std::atomic<float>* pFreeze = nullptr;
    std::atomic<float>* pAbsorb = nullptr;
    std::atomic<float>* pWidth = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pBypass = nullptr;

    std::atomic<int> currentPreset{0};
    std::atomic<bool> customFlag{false};
    std::atomic<bool> animationLive{true};

    std::vector<float> dryL, dryR, tempL, tempR;

    void pushParamsToEngine();
    juce::String presetSignature(int index) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BlackholeAudioProcessor)
};
