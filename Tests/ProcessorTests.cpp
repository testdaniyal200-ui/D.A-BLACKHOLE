// JUCE wrapper regression checks; intentionally separate from dependency-free DSP tests.
#include "PluginProcessor.h"
#include <cstdio>
#include <cmath>

static int passed = 0, failed = 0;
#define CHECK(cond, msg) do { if (cond) ++passed; else { ++failed; std::printf("FAIL: %s\n", msg); } } while (0)

int main()
{
    juce::ScopedJuceInitialiser_GUI initialise;
    BlackholeAudioProcessor proc;
    CHECK(proc.getParameters().size() == 8, "eight stable parameters");
    for (const auto* id : {"gravity", "pitchDive", "freeze", "absorb", "width", "mix", "output", "bypass"})
        CHECK(proc.apvts.getParameter(id) != nullptr, "stable parameter ID exists");
    CHECK(proc.getBypassParameter() == proc.apvts.getParameter("bypass"), "host bypass exposed");
    CHECK(proc.getName() == "BLACKHOLE", "plugin name preserved");

    bool presetsOK = true;
    for (int i = 0; i < BH::kNumPresets; ++i) {
        proc.loadFactoryPreset(i);
        const bool ok = proc.matchesFactory(i) && proc.getCurrentProgram() == i;
        if (! ok) {
            std::printf("DIAG roundtrip idx=%d curProgram=%d g=%.6f p=%.6f f=%.6f a=%.6f w=%.6f m=%.6f o=%.6f\n",
                        i, proc.getCurrentProgram(),
                        proc.apvts.getParameter("gravity")->getValue(),
                        proc.apvts.getParameter("pitchDive")->getValue(),
                        proc.apvts.getParameter("freeze")->getValue(),
                        proc.apvts.getParameter("absorb")->getValue(),
                        proc.apvts.getParameter("width")->getValue(),
                        proc.apvts.getParameter("mix")->getValue(),
                        proc.apvts.getParameter("output")->getValue());
        }
        presetsOK = presetsOK && ok;
    }
    CHECK(presetsOK, "all 50 factory presets round trip through parameter ranges");

    proc.loadFactoryPreset(7);
    proc.setAnimationLive(false);
    juce::MemoryBlock state;
    proc.getStateInformation(state);
    proc.loadFactoryPreset(0);
    proc.setAnimationLive(true);
    proc.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    const bool recallOK = proc.getCurrentProgram() == 7 && proc.matchesFactory(7);
    if (! recallOK) {
        std::printf("DIAG recall curProgram=%d mf=%d g=%.6f p=%.6f f=%.6f a=%.6f w=%.6f m=%.6f o=%.6f\n",
                    proc.getCurrentProgram(), proc.matchesFactory(7),
                    proc.apvts.getParameter("gravity")->getValue(),
                    proc.apvts.getParameter("pitchDive")->getValue(),
                    proc.apvts.getParameter("freeze")->getValue(),
                    proc.apvts.getParameter("absorb")->getValue(),
                    proc.apvts.getParameter("width")->getValue(),
                    proc.apvts.getParameter("mix")->getValue(),
                    proc.apvts.getParameter("output")->getValue());
    }
    CHECK(recallOK, "project preset recall");
    CHECK(!proc.isAnimationLive(), "animation state recall");
    proc.setStateInformation("not XML", 7);
    const bool invalidOK = proc.getCurrentProgram() == 7 && proc.matchesFactory(7);
    if (! invalidOK) {
        std::printf("DIAG invalid curProgram=%d mf=%d g=%.6f p=%.6f f=%.6f a=%.6f w=%.6f m=%.6f o=%.6f\n",
                    proc.getCurrentProgram(), proc.matchesFactory(7),
                    proc.apvts.getParameter("gravity")->getValue(),
                    proc.apvts.getParameter("pitchDive")->getValue(),
                    proc.apvts.getParameter("freeze")->getValue(),
                    proc.apvts.getParameter("absorb")->getValue(),
                    proc.apvts.getParameter("width")->getValue(),
                    proc.apvts.getParameter("mix")->getValue(),
                    proc.apvts.getParameter("output")->getValue());
    }
    CHECK(invalidOK, "invalid state ignored");

    juce::MidiBuffer midi;
    for (int channels : {1, 2}) {
        const auto layout = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        CHECK(proc.setBusesLayout({{layout}, {layout}}), "mono/stereo layout accepted");
        proc.prepareToPlay(48000.0, 512);
        proc.apvts.getParameter("freeze")->setValueNotifyingHost(1.0f);
        bool finite = true;
        for (int n : {0, 16, 31, 64, 127, 256, 511, 512, 1024, 2048}) {
            juce::AudioBuffer<float> buffer(channels, n);
            for (int k = 0; k < 80; ++k) {
                for (int ch = 0; ch < channels; ++ch)
                    for (int i = 0; i < n; ++i)
                        buffer.setSample(ch, i, 0.2f * std::sin(0.1f * static_cast<float>(i)));
                proc.processBlock(buffer, midi);
                for (int ch = 0; ch < channels; ++ch)
                    for (int i = 0; i < n; ++i)
                        finite = finite && std::isfinite(buffer.getSample(ch, i));
            }
        }
        CHECK(finite, "irregular and oversized host blocks stay finite");
        proc.apvts.getParameter("bypass")->setValueNotifyingHost(1.0f);
        juce::AudioBuffer<float> buffer(channels, 512);
        for (int k = 0; k < 500; ++k) {
            for (int ch = 0; ch < channels; ++ch)
                for (int i = 0; i < 512; ++i) buffer.setSample(ch, i, 0.25f);
            proc.processBlock(buffer, midi);
        }
        bool transparent = true;
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < 512; ++i)
                transparent = transparent && std::abs(buffer.getSample(ch, i) - 0.25f) < 1.0e-6f;
        CHECK(transparent, "bypass transparent with freeze enabled");
        proc.apvts.getParameter("bypass")->setValueNotifyingHost(0.0f);
        proc.releaseResources();
    }
    std::printf("Processor checks: %d passed, %d failed (total %d)\n", passed, failed, passed + failed);
    return failed == 0 ? 0 : 1;
}
