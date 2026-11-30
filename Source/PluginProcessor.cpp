// BLACKHOLE — PluginProcessor.cpp
#include "PluginProcessor.h"
#include "PluginEditor.h"

BlackholeAudioProcessor::BlackholeAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createLayout())
{
    pGravity   = apvts.getRawParameterValue("gravity");
    pPitchDive = apvts.getRawParameterValue("pitchDive");
    pFreeze    = apvts.getRawParameterValue("freeze");
    pAbsorb    = apvts.getRawParameterValue("absorb");
    pWidth     = apvts.getRawParameterValue("width");
    pMix       = apvts.getRawParameterValue("mix");
    pOutput    = apvts.getRawParameterValue("output");
    pBypass    = apvts.getRawParameterValue("bypass");
}

juce::AudioProcessorValueTreeState::ParameterLayout BlackholeAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"gravity", 1}, "Gravity",
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 4.2f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"pitchDive", 1}, "Pitch Dive",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 60.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"freeze", 1}, "Freeze",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"absorb", 1}, "Absorb",
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 8.5f,
        juce::AudioParameterFloatAttributes().withLabel("")));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"width", 1}, "Width",
        juce::NormalisableRange<float>(0.0f, 200.0f, 0.1f), 95.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"mix", 1}, "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 45.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"output", 1}, "Output",
        juce::NormalisableRange<float>(-24.0f, 12.0f, 0.01f), 2.1f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"bypass", 1}, "Bypass", false));

    return layout;
}

void BlackholeAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const auto capacity = static_cast<size_t>(juce::jmax(1, samplesPerBlock));
    dryL.assign(capacity, 0.0f); dryR.assign(capacity, 0.0f);
    tempL.assign(capacity, 0.0f); tempR.assign(capacity, 0.0f);
    dsp.prepare(sampleRate, juce::jmax(1, samplesPerBlock));
    pushParamsToEngine();
}

bool BlackholeAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void BlackholeAudioProcessor::pushParamsToEngine()
{
    BH::Params p;
    p.gravity   = pGravity->load() / 10.0f;
    p.pitchDive = (pPitchDive->load() - 50.0f) / 50.0f * 12.0f;
    p.freeze    = pFreeze->load() / 100.0f;
    p.absorb    = pAbsorb->load() / 10.0f;
    p.width     = pWidth->load() / 100.0f;
    p.mix       = pMix->load() / 100.0f;
    p.outputDb  = pOutput->load();
    p.bypass    = pBypass->load() > 0.5f;
    dsp.setParams(p);
}

void BlackholeAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = juce::jmin(buffer.getNumChannels(), 2);
    if (numCh == 0 || n == 0 || dryL.empty()) return;
    pushParamsToEngine();

    // Preallocated scratch, including for hosts sending more than their advertised maximum.
    // Separate stereo destinations avoid aliasing the two engine outputs on mono buses.
    for (int offset = 0; offset < n;) {
        const int count = juce::jmin(n - offset, static_cast<int>(dryL.size()));
        const float* left = buffer.getReadPointer(0, offset);
        const float* right = buffer.getReadPointer(numCh > 1 ? 1 : 0, offset);
        std::memcpy(dryL.data(), left, sizeof(float) * static_cast<size_t>(count));
        std::memcpy(dryR.data(), right, sizeof(float) * static_cast<size_t>(count));
        dsp.publishAnalysis(dryL.data(), dryR.data(), count);
        dsp.process(tempL.data(), tempR.data(), dryL.data(), dryR.data(), count);
        if (numCh == 1) {
            auto* out = buffer.getWritePointer(0, offset);
            for (int i = 0; i < count; ++i)
                out[i] = 0.5f * (tempL[static_cast<size_t>(i)] + tempR[static_cast<size_t>(i)]);
        } else {
            buffer.copyFrom(0, offset, tempL.data(), count);
            buffer.copyFrom(1, offset, tempR.data(), count);
        }
        offset += count;
    }
}

void BlackholeAudioProcessor::setCurrentProgram(int index)
{
    if (index >= 0 && index < BH::kNumPresets)
        loadFactoryPreset(index);
}

const juce::String BlackholeAudioProcessor::getProgramName(int index)
{
    if (index >= 0 && index < BH::kNumPresets)
        return BH::factoryPresets()[static_cast<size_t>(index)].name;
    return {};
}

int BlackholeAudioProcessor::loadFactoryPreset(int index)
{
    if (index < 0 || index >= BH::kNumPresets) return currentPreset;
    const auto& pr = BH::factoryPresets()[static_cast<size_t>(index)];

    apvts.getParameter("gravity")->setValueNotifyingHost(pr.p.gravity * 10.0f);
    apvts.getParameter("pitchDive")->setValueNotifyingHost(
        pr.p.pitchDive / 12.0f * 50.0f + 50.0f);
    apvts.getParameter("freeze")->setValueNotifyingHost(pr.p.freeze * 100.0f);
    apvts.getParameter("absorb")->setValueNotifyingHost(pr.p.absorb * 10.0f);
    apvts.getParameter("width")->setValueNotifyingHost(pr.p.width / 2.0f);
    apvts.getParameter("mix")->setValueNotifyingHost(pr.p.mix * 100.0f);
    apvts.getParameter("output")->setValueNotifyingHost((pr.p.outputDb + 24.0f) / 36.0f);

    currentPreset = index;
    customFlag = false;
    return index;
}

juce::String BlackholeAudioProcessor::presetSignature(int index) const
{
    const auto& pr = BH::factoryPresets()[static_cast<size_t>(index)];
    juce::String s;
    s << pr.p.gravity << "|" << pr.p.pitchDive << "|" << pr.p.freeze << "|"
      << pr.p.absorb << "|" << pr.p.width << "|" << pr.p.mix << "|" << pr.p.outputDb;
    return s;
}

bool BlackholeAudioProcessor::matchesFactory(int index) const
{
    if (index < 0 || index >= BH::kNumPresets) return false;
    BH::Params cur;
    cur.gravity = pGravity->load() / 10.0f;
    cur.pitchDive = (pPitchDive->load() - 50.0f) / 50.0f * 12.0f;
    cur.freeze = pFreeze->load() / 100.0f;
    cur.absorb = pAbsorb->load() / 10.0f;
    cur.width = pWidth->load() / 100.0f;
    cur.mix = pMix->load() / 100.0f;
    cur.outputDb = pOutput->load();
    const auto& pr = BH::factoryPresets()[static_cast<size_t>(index)];
    auto close = [](float a, float b) { return std::abs(a - b) < 0.001f; };
    return close(cur.gravity, pr.p.gravity) && close(cur.pitchDive, pr.p.pitchDive) &&
           close(cur.freeze, pr.p.freeze) && close(cur.absorb, pr.p.absorb) &&
           close(cur.width, pr.p.width) && close(cur.mix, pr.p.mix) &&
           close(cur.outputDb, pr.p.outputDb);
}

juce::String BlackholeAudioProcessor::currentPresetName() const
{
    if (customFlag) return "Custom";
    if (currentPreset >= 0 && currentPreset < BH::kNumPresets)
        return BH::factoryPresets()[static_cast<size_t>(currentPreset)].name;
    return "Default";
}

void BlackholeAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("presetIndex", currentPreset.load(), nullptr);
    state.setProperty("custom", customFlag.load(), nullptr);
    state.setProperty("animationLive", animationLive.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void BlackholeAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes)) {
        if (!xml->hasTagName(apvts.state.getType())) return;
        auto state = juce::ValueTree::fromXml(*xml);
        if (state.isValid()) {
            apvts.replaceState(state);
            currentPreset = juce::jlimit(0, BH::kNumPresets - 1, static_cast<int>(state.getProperty("presetIndex", 0)));
            customFlag = static_cast<bool>(state.getProperty("custom", false));
            animationLive = static_cast<bool>(state.getProperty("animationLive", true));
        }
    }
}

juce::AudioProcessorEditor* BlackholeAudioProcessor::createEditor()
{
    return new BlackholeAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BlackholeAudioProcessor();
}
