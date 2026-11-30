// BLACKHOLE — PluginEditor.h
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include "PluginProcessor.h"

namespace BH {
// One control: a rotary knob (6 of them) or a toggle (FREEZE).
// The Slider is hidden and only exists to drive the APVTS attachment;
// all drawing and hit-testing is done by the editor so everything aligns
// to the single uniform scale of the reference design.
struct BHKnob {
    juce::Slider slider;
    juce::String id, label, unit;   // unit: "Hz", "%", "OFF", "" (plain), "dB"
    double minV = 0.0, maxV = 100.0;
    double defaultRaw = 0.0;
    bool toggle = false;            // FREEZE is a toggle switch
    juce::String valueText;
};
}

class BlackholeAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer {
public:
    explicit BlackholeAudioProcessorEditor(BlackholeAudioProcessor&);
    ~BlackholeAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    void refreshKnob(int i);
    void formatValue(BH::BHKnob& k, double v);
    juce::Rectangle<float> rect(int rx, int ry, int rw, int rh) const;
    juce::Point<float> mapPt(int rx, int ry) const;
    // reference-space -> editor-space scale/offset
    float scale = 1.0f, ox = 0.0f, oy = 0.0f;

    void showPresetMenu();
    void loadPreset(int idx);

    BlackholeAudioProcessor& proc;
    juce::Image refBackground;   // reference design, with static text erased

    // 7 controls: gravity, pitchDive, freeze(toggle), absorb, width, mix, output
    std::array<BH::BHKnob, 7> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 7>
        attachments;

    // visualizer animation state
    float low = 0.0f, mid = 0.0f, high = 0.0f, rms = 0.0f, phase = 0.0f;
    bool live = true;

    // preset-bar hit areas (reference coordinates)
    juce::Rectangle<float> nameArea, prevArea, nextArea;

    // drag / gesture state
    int dragKnob = -1;
    float dragStartNorm = 0.0f, dragStartY = 0.0f;
    bool gestureActive = false;

    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BlackholeAudioProcessorEditor)
};
