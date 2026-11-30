// BLACKHOLE — PluginEditor.cpp
// The editor renders the reference design (Reference.jpg) as the static base,
// then overlays the dynamic elements (rotating knob pointers, value readouts,
// LED states, preset name, animated ring glow) on top.
#include "PluginEditor.h"

#include "BinaryData.h"

namespace {
// Reference design geometry (1408 x 768), from Assets/Layout/layout_manifest.json.
constexpr int    kRefW = 1408;
constexpr int    kRefH = 768;

// Knob columns (centre x) and the vertical bands of the control column.
constexpr int    kKnobCx[7]      = {165, 345, 525, 705, 885, 1065, 1245};
constexpr int    kKnobColTop     = 505;   // value readout band
constexpr int    kKnobBodyTop    = 555;   // knob body band
constexpr int    kKnobBodyH      = 130;
constexpr int    kKnobLEDBand    = 690;   // LED row
constexpr int    kKnobNameBand   = 715;   // name label (in reference)

// Display bezel (ring) centre + radius.
constexpr int    kDispCx = 700, kDispCy = 260, kDispR = 165;

// Preset bar bounds.
constexpr int    kPresetX = 535, kPresetY = 455, kPresetW = 330, kPresetH = 42;

// Power button centre.
constexpr int    kPowerCx = 1322, kPowerCy = 477;
}

// ======================== Knob ========================
BlackholeKnob::BlackholeKnob(juce::AudioProcessorValueTreeState& st,
                             const juce::String& id, const juce::String& lbl,
                             const juce::String& u, double lo, double hi)
    : apvts(st), paramId(id), label(lbl), unitStr(u), minV(lo), maxV(hi)
{
    addAndMakeVisible(slider);
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    slider.setRange(minV, maxV);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, paramId, slider);
    slider.onValueChange = [this] { refreshDisplay(); };
    slider.onDragStart = [this] { dragStartNorm = (float)slider.getValue(); };
    refreshDisplay();
    setWantsKeyboardFocus(true);
}

void BlackholeKnob::resized()
{
    scale = juce::jlimit(0.6f, 1.6f, static_cast<float>(getWidth()) / 140.0f);
}

void BlackholeKnob::refreshDisplay()
{
    const double v = slider.getValue();
    if (unitStr == "%")
        valueText = juce::String(static_cast<int>(std::round(v))) + " %";
    else if (unitStr == "dB")
        valueText = (v >= 0.0 ? "+" : "") + juce::String(v, 1) + " dB";
    else if (unitStr == "st")
        valueText = (std::abs(v) < 0.005 ? "0 st" : juce::String(v, 1) + " st");
    else
        valueText = juce::String(v, 2);

    double def = minV < 0 ? 0.0 : minV;
    if (paramId == "gravity") def = 40.0;
    else if (paramId == "absorb") def = 50.0;
    else if (paramId == "mix") def = 50.0;
    else if (paramId == "width") def = 100.0;
    isDefault = std::abs(v - def) < 0.001;
    repaint();
}

void BlackholeKnob::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float s = scale;

    // The knob body circle is part of the reference background; we draw only the
    // dynamic overlay: value readout, illuminated arc, pointer, LED.
    // Knob centre: the body band starts at kKnobBodyTop within the column.
    const float bodyTop = (float)(kKnobBodyTop - kKnobColTop) * s;
    const float cx = r.getWidth() * 0.5f;
    const float cy = bodyTop + (kKnobBodyH * 0.5f) * s;
    const float rad = (kKnobBodyH * 0.42f) * s;

    // value readout (above the knob)
    g.setColour(juce::Colours::whitesmoke);
    g.setFont(juce::Font(juce::FontOptions(15.0f * s)));
    g.drawText(valueText,
               juce::Rectangle<float>(cx - 45.0f * s, r.getY(), 90.0f * s, 20.0f * s),
               juce::Justification::centred);

    // illuminated parameter arc (-135deg .. current angle)
    const float norm = (float)((slider.getValue() - minV) / (maxV - minV));
    const float ang = juce::degreesToRadians(-135.0f + 270.0f * norm);
    juce::Path arc;
    arc.addCentredArc(cx, cy, rad * 1.06f, rad * 1.06f,
                      juce::degreesToRadians(-135.0f), ang, true);
    g.setColour(juce::Colour(0xffdfeaf5).withAlpha(0.92f));
    g.strokePath(arc, juce::PathStrokeType(2.6f * s));

    // pointer
    g.setColour(juce::Colours::white);
    const float px = cx + std::sin(ang) * rad * 0.82f;
    const float py = cy - std::cos(ang) * rad * 0.82f;
    g.drawLine(cx, cy, px, py, 2.6f * s);
    g.fillEllipse(cx - 3.0f * s, cy - 3.0f * s, 6.0f * s, 6.0f * s);

    // LED (lit when parameter != default)
    const float ledY = (float)(kKnobLEDBand - kKnobColTop) * s;
    const float lx = cx, ly = ledY;
    if (isDefault) {
        g.setColour(juce::Colour(0xff3a3f46));
        g.fillEllipse(lx - 4.0f * s, ly - 4.0f * s, 8.0f * s, 8.0f * s);
    } else {
        g.setColour(juce::Colours::white.withAlpha(0.30f));
        g.fillEllipse(lx - 8.0f * s, ly - 8.0f * s, 16.0f * s, 16.0f * s);
        g.setColour(juce::Colour(0xffdfeaf5));
        g.fillEllipse(lx - 4.0f * s, ly - 4.0f * s, 8.0f * s, 8.0f * s);
    }
}

void BlackholeKnob::setValueFromDelta(float dy)
{
    const float range = (float)(maxV - minV);
    float delta = -dy / 180.0f * range;
    if (juce::ModifierKeys::currentModifiers.isShiftDown()) delta *= 0.2f;
    double v = juce::jlimit(minV, maxV, (double)(dragStartNorm + delta));
    slider.setValue(v, juce::sendNotificationSync);
}

void BlackholeKnob::mouseDown(const juce::MouseEvent& e)
{
    dragStartNorm = (float)slider.getValue();
    dragStartY = e.position.y;
    if (auto* param = apvts.getParameter(paramId))
        param->beginChangeGesture();
    gestureActive = true;
}

void BlackholeKnob::mouseUp(const juce::MouseEvent&)
{
    if (gestureActive) {
        if (auto* param = apvts.getParameter(paramId))
            param->endChangeGesture();
        gestureActive = false;
    }
}

void BlackholeKnob::mouseDrag(const juce::MouseEvent& e)
{
    setValueFromDelta(e.position.y - dragStartY);
}

void BlackholeKnob::mouseDoubleClick(const juce::MouseEvent&)
{
    double def = minV < 0 ? 0.0 : minV;
    if (paramId == "gravity") def = 40.0;
    else if (paramId == "absorb") def = 50.0;
    else if (paramId == "mix") def = 50.0;
    else if (paramId == "width") def = 100.0;
    if (auto* param = apvts.getParameter(paramId)) {
        param->beginChangeGesture();
        param->setValueNotifyingHost(param->convertTo0to1((float)def));
        param->endChangeGesture();
    }
}

void BlackholeKnob::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const float range = (float)(maxV - minV);
    double step = range / 100.0 * (w.deltaY > 0 ? 1 : -1) *
                  (juce::ModifierKeys::currentModifiers.isShiftDown() ? 0.2 : 1.0);
    if (auto* param = apvts.getParameter(paramId)) {
        param->beginChangeGesture();
        param->setValueNotifyingHost(
            param->convertTo0to1((float)juce::jlimit(minV, maxV, slider.getValue() + step)));
        param->endChangeGesture();
    }
}

// ======================== Preset bar ========================
PresetBar::PresetBar(BlackholeAudioProcessor& p) : proc(p)
{
    setWantsKeyboardFocus(true);
}

void PresetBar::resized()
{
    scale = juce::jlimit(0.7f, 1.5f, static_cast<float>(getHeight()) / 42.0f);
    auto lb = getLocalBounds();
    const int arrowW = static_cast<int>(40.0f * scale);
    nextArea = lb.removeFromRight(arrowW).reduced(2);
    prevArea = lb.removeFromRight(arrowW).reduced(2);
    nameArea = lb.reduced(4);
}

void PresetBar::paint(juce::Graphics& g)
{
    // The bar background + arrows are part of the reference; we draw only the
    // dynamic preset name centred in the bar.
    g.setColour(juce::Colours::whitesmoke);
    g.setFont(juce::Font(juce::FontOptions(16.0f * scale)));
    juce::String txt = "PRESET: " + proc.currentPresetName();
    g.drawText(txt, nameArea, juce::Justification::centred);
}

void PresetBar::mouseUp(const juce::MouseEvent& e)
{
    auto pos = e.getPosition();
    if (nextArea.contains(pos)) {
        int next = (proc.getCurrentPresetIndex() + 1) % BH::kNumPresets;
        proc.loadFactoryPreset(next);
    } else if (prevArea.contains(pos)) {
        int prev = (proc.getCurrentPresetIndex() - 1 + BH::kNumPresets) % BH::kNumPresets;
        proc.loadFactoryPreset(prev);
    } else if (nameArea.contains(pos)) {
        showMenu();
    }
    repaint();
}

void PresetBar::showMenu()
{
    juce::Component::SafePointer<PresetBar> safeThis(this);
    juce::PopupMenu menu;
    for (int c = 0; c < static_cast<int>(BH::PresetCategory::Count); ++c) {
        auto cat = static_cast<BH::PresetCategory>(c);
        juce::PopupMenu sub;
        const int start = BH::categoryStart(cat);
        for (int i = 0; i < BH::kPresetsPerCategory; ++i) {
            const int idx = start + i;
            sub.addItem(juce::String(BH::factoryPresets()[static_cast<size_t>(idx)].name),
                        [safeThis, idx] {
                            if (safeThis != nullptr) {
                                safeThis->proc.loadFactoryPreset(idx);
                                safeThis->repaint();
                            }
                        });
        }
        menu.addSubMenu(BH::categoryName(cat), sub);
    }
    menu.addSeparator();
    menu.addItem("Save User Preset...", [safeThis] {
        if (safeThis == nullptr) return;
        auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                       .getChildFile("D.A Production")
                       .getChildFile("BLACKHOLE")
                       .getChildFile("Presets");
        if (dir.createDirectory().failed()) return;
        safeThis->fileChooser = std::make_unique<juce::FileChooser>(
            "Save preset", dir.getChildFile("MyPreset.uwpreset"), "*.uwpreset");
        safeThis->fileChooser->launchAsync(juce::FileBrowserComponent::saveMode |
                                 juce::FileBrowserComponent::canSelectFiles |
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
                       .getChildFile("D.A Production")
                       .getChildFile("BLACKHOLE")
                       .getChildFile("Presets");
        safeThis->fileChooser = std::make_unique<juce::FileChooser>(
            "Load preset", dir, "*.uwpreset");
        safeThis->fileChooser->launchAsync(juce::FileBrowserComponent::openMode |
                                 juce::FileBrowserComponent::canSelectFiles,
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

void PresetBar::refresh() { repaint(); }

// ======================== Visualizer ========================
Visualizer::Visualizer(BlackholeAudioProcessor& p) : proc(p)
{
    startTimerHz(30);
}

void Visualizer::setLive(bool live)
{
    if (!live) stopTimer();
    else startTimerHz(30);
}

void Visualizer::timerCallback()
{
    auto& e = proc.engine();
    low = low + (e.getBandLow() - low) * 0.3f;
    mid = mid + (e.getBandMid() - mid) * 0.3f;
    high = high + (e.getBandHigh() - high) * 0.3f;
    rms = rms + (e.getRmsIn() - rms) * 0.25f;
    phase += 0.05f + low * 1.5f;
    repaint();
}

void Visualizer::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float cx = r.getCentreX(), cy = r.getCentreY();
    // The static ring + bezel are part of the reference background; we draw only
    // the animated glow / shimmer on top, clipped to the circular display.
    const float rad = std::min(r.getWidth(), r.getHeight()) * 0.5f;

    juce::Path clip;
    clip.addEllipse(cx - rad, cy - rad, rad * 2, rad * 2);
    g.saveState();
    g.reduceClipRegion(clip);

    const float boost = 1.0f + low * 1.2f + mid * 0.4f;
    const float ringR = rad * 0.55f * boost;

    // soft halo
    g.setColour(juce::Colours::white.withAlpha(juce::jlimit(0.0f, 1.0f, 0.10f + high * 0.7f)));
    g.fillEllipse(cx - ringR * 1.7f, cy - ringR * 1.7f, ringR * 3.4f, ringR * 3.4f);

    // glowing ring
    juce::Path ring;
    ring.addEllipse(cx - ringR, cy - ringR, ringR * 2, ringR * 2);
    g.setColour(juce::Colours::white.withAlpha(juce::jlimit(0.0f, 1.0f, 0.22f + high * 1.8f)));
    g.strokePath(ring, juce::PathStrokeType(rad * 0.09f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
    g.setColour(juce::Colours::white);
    g.strokePath(ring, juce::PathStrokeType(rad * 0.032f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));

    // drifting starfield shimmer
    g.setColour(juce::Colours::white.withAlpha(0.45f));
    for (int i = 0; i < 36; ++i) {
        float sx = cx + std::sin(i * 12.9898f + phase * 0.1f) * rad * 0.85f;
        float sy = cy + std::cos(i * 78.233f + phase * 0.08f) * rad * 0.85f;
        g.fillEllipse(sx, sy, 1.4f, 1.4f);
    }

    g.restoreState();
}

// ======================== Editor ========================
BlackholeAudioProcessorEditor::BlackholeAudioProcessorEditor(BlackholeAudioProcessor& p)
    : AudioProcessorEditor(&p), proc(p),
      visualizer(p), presetBar(p)
{
    // Load the embedded reference design as the static base background.
    if (BinaryData::Reference__jpg != nullptr && BinaryData::Reference__jpgSize > 0)
        refBackground = juce::ImageFileFormat::loadFrom(
            BinaryData::Reference__jpg, (size_t)BinaryData::Reference__jpgSize);

    addAndMakeVisible(visualizer);
    addAndMakeVisible(presetBar);

    knobGravity = std::make_unique<BlackholeKnob>(p.apvts, "gravity", "GRAVITY", "%", 0, 100);
    knobPitch   = std::make_unique<BlackholeKnob>(p.apvts, "pitchDive", "PITCH DIVE", "st", -12, 12);
    knobFreeze  = std::make_unique<BlackholeKnob>(p.apvts, "freeze", "FREEZE", "%", 0, 100);
    knobAbsorb  = std::make_unique<BlackholeKnob>(p.apvts, "absorb", "ABSORB", "%", 0, 100);
    knobWidth   = std::make_unique<BlackholeKnob>(p.apvts, "width", "WIDTH", "%", 0, 200);
    knobMix     = std::make_unique<BlackholeKnob>(p.apvts, "mix", "MIX", "%", 0, 100);
    knobOutput  = std::make_unique<BlackholeKnob>(p.apvts, "output", "OUTPUT", "dB", -24, 12);

    for (auto* k : {knobGravity.get(), knobPitch.get(), knobFreeze.get(), knobAbsorb.get(),
                    knobWidth.get(), knobMix.get(), knobOutput.get()})
        addAndMakeVisible(k);

    addAndMakeVisible(powerBtn);
    powerBtn.setClickingTogglesState(false);
    powerBtn.setButtonText("BYPASS");

    addAndMakeVisible(liveBtn);
    liveBtn.setButtonText(proc.isAnimationLive() ? "LIVE" : "STILL");
    liveBtn.onClick = [this] {
        bool live = !proc.isAnimationLive();
        proc.setAnimationLive(live);
        liveBtn.setButtonText(live ? "LIVE" : "STILL");
        visualizer.setLive(live);
    };

    bypassAttachment = std::make_unique<juce::ButtonParameterAttachment>(
        *proc.apvts.getParameter("bypass"), powerBtn);
    visualizer.setLive(proc.isAnimationLive());

    setSize(1408, 768);
    setResizable(true, true);
    setResizeLimits(720, 540, 2400, 1800);
}

void BlackholeAudioProcessorEditor::paint(juce::Graphics& g)
{
    if (refBackground.isValid()) {
        // Cover-scale the reference to fill the editor (no black bars, no distortion).
        const float sw = (float)getWidth() / (float)kRefW;
        const float sh = (float)getHeight() / (float)kRefH;
        const float sc = juce::jmax(sw, sh);
        const float dw = kRefW * sc, dh = kRefH * sc;
        const float ox = ((float)getWidth() - dw) * 0.5f;
        const float oy = ((float)getHeight() - dh) * 0.5f;
        g.drawImage(refBackground,
                    juce::Rectangle<float>(ox, oy, dw, dh));
    } else {
        g.setColour(juce::Colour(0xff0c0e11));
        g.fillAll();
    }
}

void BlackholeAudioProcessorEditor::resized()
{
    scale = juce::jlimit(0.7f, 1.6f, static_cast<float>(getWidth()) / 1408.0f);

    // Cover-scale transform: reference (1408x768) -> editor bounds.
    const float sw = (float)getWidth() / (float)kRefW;
    const float sh = (float)getHeight() / (float)kRefH;
    const float sc = juce::jmax(sw, sh);
    const float ox = ((float)getWidth() - kRefW * sc) * 0.5f;
    const float oy = ((float)getHeight() - kRefH * sc) * 0.5f;
    auto map = [&](int rx, int ry) -> juce::Point<int> {
        return { (int)(ox + rx * sc), (int)(oy + ry * sc) };
    };
    auto mapW = [&](int rw) -> int { return (int)(rw * sc); };

    // Display visualizer (bezel area).
    {
        auto p = map(kDispCx - kDispR, kDispCy - kDispR);
        visualizer.setBounds(p.x, p.y, mapW(kDispR * 2), mapW(kDispR * 2));
    }

    // Preset bar.
    presetBar.setBounds(map(kPresetX, kPresetY).x, map(kPresetY, kPresetY).y,
                        mapW(kPresetW), mapW(kPresetH));

    // Power + LIVE buttons (top-right area, near the reference power button).
    {
        auto pp = map(kPowerCx - 26, kPowerCy - 22);
        powerBtn.setBounds(pp.x, pp.y, mapW(52), mapW(44));
    }
    {
        auto lp = map(1240, 477 - 22);
        liveBtn.setBounds(lp.x, lp.y, mapW(52), mapW(44));
    }

    // Knob columns. Each column covers value band -> LED band.
    const int colW = mapW(140);
    const int colH = mapW(kKnobLEDBand - kKnobColTop + 25);
    const int colTop = map(0, kKnobColTop).y;
    BlackholeKnob* knobs[7] = {knobGravity.get(), knobPitch.get(), knobFreeze.get(),
                               knobAbsorb.get(), knobWidth.get(), knobMix.get(),
                               knobOutput.get()};
    for (int i = 0; i < 7; ++i) {
        auto p = map(kKnobCx[i] - 70, kKnobColTop);
        knobs[i]->setBounds(p.x, p.y, colW, colH);
        knobs[i]->resized();
    }
    presetBar.resized();
}
