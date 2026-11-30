// BLACKHOLE — PluginEditor.cpp
// The editor renders the reference design (Reference.jpg) as the static base,
// with the static value/preset text and the FREEZE toggle erased (filled black)
// so the dynamic overlays can be drawn exactly once on top. A single uniform
// scale factor drives every font, band, knob, LED and the ring at every size.
#include "PluginEditor.h"
#include "ReferenceImage.h"

namespace {
// Reference design geometry (1408 x 768), from Assets/Layout/layout_manifest.json
// and pixel measurements of Assets/Reference/Reference.jpg.
constexpr int kRefW = 1408, kRefH = 768;

// Knob column centre x (GRAVITY .. OUTPUT).
constexpr int kKnobCx[7] = {165, 345, 525, 705, 885, 1065, 1245};

// Knob body: filled dim circle ~90 px, centre y 606, radius 45.
constexpr int kKnobBodyCy = 606, kKnobBodyR = 45;

// Value readout band (text rows 510-525), drawn once dynamically.
constexpr int kValueY = 508, kValueH = 20;

// LED row: round dot centre y 683, ~11 px.
constexpr int kLEDcy = 683;

// FREEZE toggle switch: track rect + knob.
constexpr int kToggleX = 500, kToggleY = 670, kToggleW = 56, kToggleH = 26;

// Preset bar: x 535-865, y 455-497. Text drawn once at the reference position.
constexpr int kPresetTextX = 595, kPresetTextY = 459, kPresetTextW = 182, kPresetTextH = 18;

// Black-hole ring: single soft ring 132 x 132, centre (704, 248).
constexpr int kRingCx = 704, kRingCy = 248, kRingR = 66;
} // namespace

BlackholeAudioProcessorEditor::BlackholeAudioProcessorEditor(BlackholeAudioProcessor& p)
    : AudioProcessorEditor(&p), proc(p)
{
    // Load the embedded reference design as the static base background.
    refBackground = juce::ImageFileFormat::loadFrom(
        BH::referenceJpgData, (size_t)BH::referenceJpgDataSize);

    // Control definitions. Order matches kKnobCx and the parameter IDs.
    struct KnobDef { const char* id; const char* label; const char* unit;
                     double lo, hi, def, step; bool toggle; };
    const KnobDef defs[7] = {
        {"gravity",  "GRAVITY",   "Hz",   0.0,  10.0,  4.2,  0.01, false},
        {"pitchDive","PITCH DIVE","%",    0.0, 100.0, 60.0,  0.1,  false},
        {"freeze",   "FREEZE",    "OFF",  0.0, 100.0,  0.0,  1.0,  true },
        {"absorb",   "ABSORB",    "",     0.0,  10.0,  8.5,  0.01, false},
        {"width",    "WIDTH",     "%",    0.0, 200.0, 95.0,  0.1,  false},
        {"mix",      "MIX",       "%",    0.0, 100.0, 45.0,  0.1,  false},
        {"output",   "OUTPUT",    "dB",  -24.0, 12.0,  2.1,  0.01, false},
    };

    for (int i = 0; i < 7; ++i) {
        auto& k = knobs[i];
        k.id = defs[i].id;
        k.label = defs[i].label;
        k.unit = defs[i].unit;
        k.minV = defs[i].lo;
        k.maxV = defs[i].hi;
        k.defaultRaw = defs[i].def;
        k.toggle = defs[i].toggle;

        k.slider.setRange(defs[i].lo, defs[i].hi, defs[i].step);
        k.slider.setValue(defs[i].def, juce::sendNotificationSync);
        k.slider.setSliderStyle(juce::Slider::LinearHorizontal);
        k.slider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);

        int idx = i;
        k.slider.onValueChange = [this, idx] { refreshKnob(idx); };
        refreshKnob(i);

        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            proc.apvts, defs[i].id, k.slider);
    }

    // Preset-bar hit areas (reference coordinates). The chevrons live at
    // x ≈ 782 (<) and x ≈ 808 (>); align the clickable areas to them so the
    // previous/next buttons actually respond where the chevrons are drawn.
    nameArea = juce::Rectangle<float>(539.0f, 459.0f, 229.0f, 18.0f);
    prevArea = juce::Rectangle<float>(770.0f, 457.0f, 25.0f, 23.0f);
    nextArea = juce::Rectangle<float>(800.0f, 457.0f, 25.0f, 23.0f);

    setSize(kRefW, kRefH);
    setResizable(true, true);
    setResizeLimits(720, 540, 1600, 1200);
    resized();

    live = proc.isAnimationLive();
    startTimerHz(30);
}

// ======================== geometry ========================
juce::Point<float> BlackholeAudioProcessorEditor::mapPt(int rx, int ry) const
{
    return { ox + rx * scale, oy + ry * scale };
}

juce::Rectangle<float> BlackholeAudioProcessorEditor::rect(int rx, int ry, int rw, int rh) const
{
    return { ox + rx * scale, oy + ry * scale, rw * scale, rh * scale };
}

// ======================== value formatting ========================
void BlackholeAudioProcessorEditor::formatValue(BH::BHKnob& k, double v)
{
    if (k.unit == "Hz")
        k.valueText = juce::String(v, 1) + " Hz";
    else if (k.unit == "%")
        k.valueText = juce::String(static_cast<int>(std::round(v))) + " %";
    else if (k.unit == "OFF")
        k.valueText = (v <= 0.0) ? "OFF" : "ON";
    else if (k.unit == "dB")
        k.valueText = (v >= 0.0 ? "+" : "") + juce::String(v, 1) + " dB";
    else
        k.valueText = juce::String(v, 1); // plain number (Absorb)
}

void BlackholeAudioProcessorEditor::refreshKnob(int i)
{
    formatValue(knobs[i], knobs[i].slider.getValue());
    repaint();
}

// ======================== paint ========================
void BlackholeAudioProcessorEditor::paint(juce::Graphics& g)
{
    if (refBackground.isValid())
        g.drawImage(refBackground, rect(0, 0, kRefW, kRefH));
    else {
        g.setColour(juce::Colour(0xff0c0e11));
        g.fillAll();
    }

    // Erase the static value / preset text and the static FREEZE toggle from the
    // base by painting black over those regions (their local background is
    // black), so the dynamic overlays below are drawn exactly once — no ghosting.
    // Per-knob recess widths measured from the reference (avoids black patches
    // on the surrounding gray chassis).
    static const int kValueErase[7][4] = {
        {135, 509, 64, 18},  // GRAVITY   136-198
        {320, 509, 48, 18},  // PITCH DIVE 321-366
        {505, 509, 40, 18},  // FREEZE    506-543
        {688, 509, 32, 18},  // ABSORB    689-718
        {861, 509, 44, 18},  // WIDTH     862-902
        {1041, 509, 43, 18}, // MIX       1042-1081
        {1205, 509, 74, 18}, // OUTPUT   1206-1276
    };
    g.setColour(juce::Colours::black);
    for (int i = 0; i < 7; ++i)
        g.fillRect(rect(kValueErase[i][0], kValueErase[i][1], kValueErase[i][2], kValueErase[i][3]));
    g.fillRect(rect(595, 458, 183, 18));  // preset text (chevrons stay in base)
    g.fillRect(rect(478, 654, 95, 47));  // FREEZE toggle area

    // Knobs / toggle
    for (int i = 0; i < 7; ++i) {
        if (knobs[i].toggle) {
            // ---- FREEZE toggle switch ----
            auto track = rect(kToggleX, kToggleY, kToggleW, kToggleH);
            g.setColour(juce::Colour(0xff26292f));
            g.fillRoundedRectangle(track, 12.0f * scale);
            const bool on = knobs[i].slider.getValue() > 50.0;
            const float kx = on ? track.getX() + track.getWidth() - 12.0f * scale
                                : track.getX() + 12.0f * scale;
            const float ky = track.getCentreY();
            const float kr = 10.0f * scale;
            g.setColour(on ? juce::Colours::whitesmoke : juce::Colour(0xff454952));
            g.fillEllipse(kx - kr, ky - kr, kr * 2, kr * 2);

            g.setColour(juce::Colours::whitesmoke);
            g.setFont(juce::Font(juce::FontOptions(15.0f * scale)));
            g.drawText(knobs[i].valueText,
                       rect(kKnobCx[i] - 45, kValueY, 90, kValueH),
                       juce::Justification::centred);
        } else {
            // ---- Rotary knob: value text + short pointer + LED ----
            const int cx = kKnobCx[i];
            auto center = mapPt(cx, kKnobBodyCy);
            const float r = kKnobBodyR * scale;

            g.setColour(juce::Colours::whitesmoke);
            g.setFont(juce::Font(juce::FontOptions(15.0f * scale)));
            g.drawText(knobs[i].valueText,
                       rect(cx - 45, kValueY, 90, kValueH),
                       juce::Justification::centred);

            // Short pointer inside the knob body — no illuminated arc.
            const double v = knobs[i].slider.getValue();
            const double norm = (v - knobs[i].minV) / (knobs[i].maxV - knobs[i].minV);
            const float ang = juce::degreesToRadians(
                -135.0f + 270.0f * static_cast<float>(juce::jlimit(0.0, 1.0, norm)));
            const juce::Point<float> tip(
                center.x + std::sin(ang) * r * 0.62f,
                center.y - std::cos(ang) * r * 0.62f);
            g.setColour(juce::Colours::white);
            g.drawLine(center.x, center.y, tip.x, tip.y, 2.0f * scale);
            g.fillEllipse(center.x - 2.0f * scale, center.y - 2.0f * scale,
                          4.0f * scale, 4.0f * scale);

            // LED: uniform bright round dot with soft halo.
            auto led = mapPt(cx, kLEDcy);
            const float lr = 6.0f * scale;
            g.setColour(juce::Colours::whitesmoke.withAlpha(0.22f));
            g.fillEllipse(led.x - lr * 1.6f, led.y - lr * 1.6f, lr * 3.2f, lr * 3.2f);
            g.setColour(juce::Colours::whitesmoke);
            g.fillEllipse(led.x - lr * 0.5f, led.y - lr * 0.5f, lr, lr);
        }
    }

    // Preset bar: dynamic name drawn once at the reference text position.
    g.setColour(juce::Colours::whitesmoke);
    g.setFont(juce::Font(juce::FontOptions(16.0f * scale)));
    g.drawText("PRESET: " + proc.currentPresetName(),
               rect(kPresetTextX, kPresetTextY, kPresetTextW, kPresetTextH),
               juce::Justification::centred);

    // Visualizer: a single, very subtle soft glow inside the ring. No second
    // hard ring, no starfield — the static ring from the reference stays clean.
    {
        auto rc = mapPt(kRingCx, kRingCy);
        const float rad = kRingR * scale;
        juce::Path clip;
        clip.addEllipse(rc.x - rad, rc.y - rad, rad * 2, rad * 2);
        g.saveState();
        g.reduceClipRegion(clip);
        const float energy = low * 0.5f + mid * 0.3f + high * 0.5f;
        const float alpha = juce::jlimit(0.0f, 0.12f, 0.02f + energy * 0.6f);
        // soft outer halo + brighter core (simple ellipses, no gradient API)
        g.setColour(juce::Colours::white.withAlpha(alpha * 0.4f));
        g.fillEllipse(rc.x - rad * 0.9f, rc.y - rad * 0.9f, rad * 1.8f, rad * 1.8f);
        g.setColour(juce::Colours::white.withAlpha(alpha));
        g.fillEllipse(rc.x - rad * 0.5f, rc.y - rad * 0.5f, rad, rad);
        g.restoreState();
    }
}

// ======================== resize (single uniform scale) ========================
void BlackholeAudioProcessorEditor::resized()
{
    // Honour the declared maximum: clamp the editor box itself.
    if (getWidth() > 1600 || getHeight() > 1200) {
        setSize(juce::jlimit(720, 1600, getWidth()),
                juce::jlimit(540, 1200, getHeight()));
        return;
    }
    // Single uniform scale factor for everything (fonts, bands, ring).
    scale = static_cast<float>(juce::jmin(static_cast<double>(getWidth()) / kRefW,
                                           static_cast<double>(getHeight()) / kRefH));
    scale = juce::jmax(0.3f, scale);
    ox = (static_cast<float>(getWidth()) - kRefW * scale) * 0.5f;
    oy = (static_cast<float>(getHeight()) - kRefH * scale) * 0.5f;
}

// ======================== animation timer ========================
void BlackholeAudioProcessorEditor::timerCallback()
{
    if (!live) return;
    auto& e = proc.engine();
    low  = low  + (e.getBandLow()  - low)  * 0.30f;
    mid  = mid  + (e.getBandMid()  - mid)  * 0.30f;
    high = high + (e.getBandHigh() - high) * 0.30f;
    rms  = rms  + (e.getRmsIn()    - rms)  * 0.25f;
    phase += 0.05f + low * 1.5f;
    repaint();
}

// ======================== mouse / gestures ========================
namespace {
// Map an editor-space point to reference coordinates.
inline juce::Point<float> toRef(const juce::MouseEvent& e, float ox, float oy, float scale)
{
    return { (e.x - ox) / scale, (e.y - oy) / scale };
}
} // namespace

void BlackholeAudioProcessorEditor::mouseDown(const juce::MouseEvent& e)
{
    const auto r = toRef(e, ox, oy, scale);
    const float rx = r.x, ry = r.y;

    // Preset bar
    if (rx >= 535.0f && rx <= 865.0f && ry >= 455.0f && ry <= 497.0f) {
        if (prevArea.contains(rx, ry))
            loadPreset((proc.getCurrentPresetIndex() - 1 + BH::kNumPresets) % BH::kNumPresets);
        else if (nextArea.contains(rx, ry))
            loadPreset((proc.getCurrentPresetIndex() + 1) % BH::kNumPresets);
        else if (nameArea.contains(rx, ry))
            showPresetMenu();
        repaint();
        return;
    }

    // FREEZE toggle
    if (rx >= 478.0f && rx <= 572.0f && ry >= 654.0f && ry <= 701.0f) {
        auto* param = proc.apvts.getParameter(knobs[2].id);
        if (param) {
            param->beginChangeGesture();
            const double nv = knobs[2].slider.getValue() > 50.0 ? 0.0 : 100.0;
            knobs[2].slider.setValue(nv, juce::sendNotificationSync);
            param->endChangeGesture();
        }
        repaint();
        return;
    }

    // Rotary knobs
    for (int i = 0; i < 7; ++i) {
        if (knobs[i].toggle) continue;
        const int cx = kKnobCx[i];
        if (rx >= cx - 55.0f && rx <= cx + 55.0f && ry >= 545.0f && ry <= 685.0f) {
            dragKnob = i;
            dragStartNorm = static_cast<float>(knobs[i].slider.getValue());
            dragStartY = static_cast<float>(e.y);
            gestureActive = true;
            if (auto* param = proc.apvts.getParameter(knobs[i].id))
                param->beginChangeGesture();
            return;
        }
    }
}

void BlackholeAudioProcessorEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (dragKnob < 0 || !gestureActive) return;
    auto& k = knobs[dragKnob];
    const float range = static_cast<float>(k.maxV - k.minV);
    float delta = -(static_cast<float>(e.y) - dragStartY) / 180.0f * range;
    if (juce::ModifierKeys::currentModifiers.isShiftDown()) delta *= 0.2f;
    const double v = juce::jlimit(k.minV, k.maxV,
                                  static_cast<double>(dragStartNorm + delta));
    k.slider.setValue(v, juce::sendNotificationSync);
}

void BlackholeAudioProcessorEditor::mouseUp(const juce::MouseEvent&)
{
    if (gestureActive) {
        if (dragKnob >= 0) {
            if (auto* param = proc.apvts.getParameter(knobs[dragKnob].id))
                param->endChangeGesture();
        }
        gestureActive = false;
        dragKnob = -1;
    }
}

void BlackholeAudioProcessorEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto r = toRef(e, ox, oy, scale);
    for (int i = 0; i < 7; ++i) {
        if (knobs[i].toggle) continue;
        const int cx = kKnobCx[i];
        if (r.x >= cx - 55.0f && r.x <= cx + 55.0f && r.y >= 545.0f && r.y <= 685.0f) {
            if (auto* param = proc.apvts.getParameter(knobs[i].id)) {
                param->beginChangeGesture();
                param->setValueNotifyingHost(
                    param->convertTo0to1(static_cast<float>(knobs[i].defaultRaw)));
                param->endChangeGesture();
            }
            repaint();
            return;
        }
    }
}

void BlackholeAudioProcessorEditor::mouseWheelMove(const juce::MouseEvent& e,
                                                   const juce::MouseWheelDetails& wheel)
{
    const auto r = toRef(e, ox, oy, scale);
    for (int i = 0; i < 7; ++i) {
        if (knobs[i].toggle) continue;
        const int cx = kKnobCx[i];
        if (r.x >= cx - 55.0f && r.x <= cx + 55.0f && r.y >= 545.0f && r.y <= 685.0f) {
            auto& k = knobs[i];
            const float range = static_cast<float>(k.maxV - k.minV);
            const double step = range / 100.0 * (wheel.deltaY > 0 ? 1.0 : -1.0) *
                (juce::ModifierKeys::currentModifiers.isShiftDown() ? 0.2 : 1.0);
            if (auto* param = proc.apvts.getParameter(k.id)) {
                param->beginChangeGesture();
                param->setValueNotifyingHost(param->convertTo0to1(
                    static_cast<float>(juce::jlimit(k.minV, k.maxV,
                                                     k.slider.getValue() + step))));
                param->endChangeGesture();
            }
            repaint();
            return;
        }
    }
}

// ======================== preset menu ========================
void BlackholeAudioProcessorEditor::loadPreset(int idx)
{
    proc.loadFactoryPreset(idx);
    // refresh all value readouts
    for (int i = 0; i < 7; ++i) refreshKnob(i);
}

void BlackholeAudioProcessorEditor::showPresetMenu()
{
    juce::Component::SafePointer<BlackholeAudioProcessorEditor> safeThis(this);
    juce::PopupMenu menu;
    for (int c = 0; c < static_cast<int>(BH::PresetCategory::Count); ++c) {
        auto cat = static_cast<BH::PresetCategory>(c);
        juce::PopupMenu sub;
        const int start = BH::categoryStart(cat);
        for (int i = 0; i < BH::kPresetsPerCategory; ++i) {
            const int idx = start + i;
            sub.addItem(juce::String(BH::factoryPresets()[static_cast<size_t>(idx)].name),
                        [safeThis, idx] {
                            if (safeThis != nullptr) safeThis->loadPreset(idx);
                        });
        }
        menu.addSubMenu(BH::categoryName(cat), sub);
    }
    menu.addSeparator();
    menu.addItem("Save User Preset...", [safeThis] {
        if (safeThis == nullptr) return;
        auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                       .getChildFile("D.A Production").getChildFile("BLACKHOLE")
                       .getChildFile("Presets");
        if (dir.createDirectory().failed()) return;
        safeThis->fileChooser = std::make_unique<juce::FileChooser>(
            "Save preset", dir.getChildFile("MyPreset.uwpreset"), "*.uwpreset");
        safeThis->fileChooser->launchAsync(
            juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                juce::FileBrowserComponent::warnAboutOverwriting,
            [safeThis](const juce::FileChooser& fc) {
                if (safeThis == nullptr) return;
                auto f = fc.getResult();
                if (f == juce::File()) return;
                juce::MemoryBlock mb;
                safeThis->proc.getStateInformation(mb);
                if (f.replaceWithData(mb.getData(), mb.getSize())) {
                    safeThis->proc.setCustom(true);
                    safeThis->repaint();
                }
            });
    });
    menu.addItem("Load User Preset...", [safeThis] {
        if (safeThis == nullptr) return;
        auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                       .getChildFile("D.A Production").getChildFile("BLACKHOLE")
                       .getChildFile("Presets");
        safeThis->fileChooser = std::make_unique<juce::FileChooser>(
            "Load preset", dir, "*.uwpreset");
        safeThis->fileChooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safeThis](const juce::FileChooser& fc) {
                if (safeThis == nullptr) return;
                auto f = fc.getResult();
                juce::MemoryBlock mb;
                if (f.existsAsFile() && f.getSize() <= 1024 * 1024 && f.loadFileAsData(mb)) {
                    safeThis->proc.setStateInformation(mb.getData(), (int)mb.getSize());
                    safeThis->repaint();
                }
            });
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this));
}
