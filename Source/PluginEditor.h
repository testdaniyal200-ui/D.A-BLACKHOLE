// BLACKHOLE — PluginEditor.h
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// ---- Rotary knob: draws dynamic pointer/arc/value/LED on top of the
//      reference background (the knob body is part of the reference image). ----
class BlackholeKnob : public juce::Component {
public:
    BlackholeKnob(juce::AudioProcessorValueTreeState& st, const juce::String& paramId,
                  const juce::String& labelText, const juce::String& unit, double lo, double hi);
    ~BlackholeKnob() override = default;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    void setValueFromDelta(float dy);
    void refreshDisplay();

    juce::AudioProcessorValueTreeState& apvts;
    juce::Slider slider; // hidden, for attachment + automation gestures
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String paramId, label, unitStr;
    double minV, maxV;
    float dragStartNorm = 0.0f, dragStartY = 0.0f;
    juce::String valueText;
    bool isDefault = true;
    bool gestureActive = false;
    float scale = 1.0f; // UI scale factor (editor width / 1408)
    void mouseUp(const juce::MouseEvent& e) override;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BlackholeKnob)
};

// ---- Preset bar: draws the dynamic preset name on top of the reference bar. ----
class PresetBar : public juce::Component {
public:
    explicit PresetBar(BlackholeAudioProcessor& p);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;
    void refresh();
private:
    void showMenu();
    std::unique_ptr<juce::FileChooser> fileChooser;
    BlackholeAudioProcessor& proc;
    juce::Rectangle<int> nameArea, prevArea, nextArea;
    float scale = 1.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetBar)
};

// ---- Audio-reactive black hole visualizer: draws the animated ring glow
//      on top of the static ring in the reference background. ----
class Visualizer : public juce::Component, private juce::Timer {
public:
    explicit Visualizer(BlackholeAudioProcessor& p);
    ~Visualizer() override = default;
    void paint(juce::Graphics& g) override;
    void setLive(bool live);
private:
    void timerCallback() override;
    BlackholeAudioProcessor& proc;
    float low = 0, mid = 0, high = 0, rms = 0;
    float phase = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Visualizer)
};

class BlackholeAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit BlackholeAudioProcessorEditor(BlackholeAudioProcessor&);
    ~BlackholeAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    BlackholeAudioProcessor& proc;

    juce::Image refBackground; // reference design rendered as the static base
    Visualizer visualizer;
    PresetBar presetBar;
    std::unique_ptr<BlackholeKnob> knobGravity, knobPitch, knobFreeze,
        knobAbsorb, knobWidth, knobMix, knobOutput;

    juce::TextButton powerBtn {"BYPASS"};
    juce::TextButton liveBtn {"LIVE"};

    std::unique_ptr<juce::ButtonParameterAttachment> bypassAttachment;
    float scale = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BlackholeAudioProcessorEditor)
};
