// BLACKHOLE — PluginEditor.cpp
#include "PluginEditor.h"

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
    // Derive a local scale from the knob's own height so internal bands stay proportional.
    scale = juce::jlimit(0.6f, 1.6f, static_cast<float>(getHeight()) / 200.0f);
}

void BlackholeKnob::refreshDisplay()
{
    const double v = slider.getValue();
    if (unitStr == "%")
        valueText = juce::String(static_cast<int>(std::round(v))) + " %";
    else if (unitStr == "dB") {
        // Emit an explicit sign so +dB is shown, not just "2.1 dB".
        valueText = (v >= 0.0 ? "+" : "") + juce::String(v, 1) + " dB";
    } else if (unitStr == "st") {
        if (std::abs(v) < 0.005) valueText = "0 st";
        else valueText = juce::String(v, 1) + " st";
    } else
        valueText = juce::String(v, 2);

    const double def = slider.getProperties().contains("default")
                           ? (double)slider.getProperties()["default"]
                           : (paramId == "gravity" ? 40.0 : paramId == "absorb" ? 50.0
                             : paramId == "mix" ? 50.0 : paramId == "width" ? 100.0 : 0.0);
    isDefault = std::abs(v - def) < 0.001;
    repaint();
}

void BlackholeKnob::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float labelH = 18.0f * scale;
    const float ledH = 10.0f * scale;
    const float valueH = 20.0f * scale;
    auto labelR = r.removeFromBottom(labelH);
    auto ledR = r.removeFromBottom(ledH);
    auto valueR = r.removeFromTop(valueH);
    auto knobR = r.reduced(4.0f * scale);

    // value
    g.setColour(juce::Colours::whitesmoke);
    g.setFont(juce::Font(juce::FontOptions(14.0f * scale)));
    g.drawText(valueText, valueR, juce::Justification::centred);

    // knob body
    const float cx = knobR.getCentreX(), cy = knobR.getCentreY();
    const float rad = std::min(knobR.getWidth(), knobR.getHeight()) * 0.42f;

    g.setColour(juce::Colour(0xff1a1d21));
    g.fillEllipse(cx - rad, cy - rad, rad * 2, rad * 2);
    g.setColour(juce::Colour(0xff3a3f46));
    g.drawEllipse(cx - rad, cy - rad, rad * 2, rad * 2, 1.4f * scale);

    // tick marks (brighter) + 0/10 scale numbers
    g.setColour(juce::Colour(0xff8a9098));
    for (int i = 0; i <= 10; ++i) {
        const float a = juce::degreesToRadians(-135.0f + 27.0f * i);
        const float x0 = cx + std::sin(a) * rad * 1.12f;
        const float y0 = cy - std::cos(a) * rad * 1.12f;
        const float x1 = cx + std::sin(a) * rad * 1.22f;
        const float y1 = cy - std::cos(a) * rad * 1.22f;
        g.drawLine(x0, y0, x1, y1, 1.4f * scale);
    }
    g.setColour(juce::Colour(0xff6a7078));
    g.setFont(juce::Font(juce::FontOptions(9.0f * scale)));
    g.drawText("0", juce::Rectangle<float>(cx - 14.0f * scale, cy + rad * 1.28f,
                                            28.0f * scale, 12.0f * scale),
               juce::Justification::centred);
    g.drawText("10", juce::Rectangle<float>(cx - 14.0f * scale, cy - rad * 1.62f,
                                             28.0f * scale, 12.0f * scale),
               juce::Justification::centred);

    // parameter arc
    const float norm = (float)((slider.getValue() - minV) / (maxV - minV));
    const float ang = juce::degreesToRadians(-135.0f + 270.0f * norm);
    juce::Path arc;
    arc.addCentredArc(cx, cy, rad * 1.08f, rad * 1.08f,
                      juce::degreesToRadians(-135.0f), ang, true);
    g.setColour(juce::Colour(0xffe8edf3).withAlpha(0.9f));
    g.strokePath(arc, juce::PathStrokeType(2.2f * scale));

    // pointer
    g.setColour(juce::Colours::white);
    const float px = cx + std::sin(ang) * rad * 0.85f;
    const float py = cy - std::cos(ang) * rad * 0.85f;
    g.drawLine(cx, cy, px, py, 2.4f * scale);
    g.fillEllipse(cx - 3 * scale, cy - 3 * scale, 6 * scale, 6 * scale);

    // LED (lit when != default)
    const float lx = ledR.getCentreX(), ly = ledR.getCentreY();
    if (isDefault) {
        g.setColour(juce::Colour(0xff3a3f46));
        g.fillEllipse(lx - 4, ly - 4, 8, 8);
    } else {
        g.setColour(juce::Colour(0xffdfeaf5));
        g.fillEllipse(lx - 4, ly - 4, 8, 8);
        g.setColour(juce::Colours::white.withAlpha(0.35f));
        g.fillEllipse(lx - 7, ly - 7, 14, 14);
    }

    // label
    g.setColour(juce::Colour(0xffe8edf3));
    g.setFont(juce::Font(juce::FontOptions(13.0f * scale, juce::Font::bold)));
    g.drawText(label, labelR, juce::Justification::centred);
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
    double def = 0.0;
    if (paramId == "gravity") def = 40.0;
    else if (paramId == "absorb") def = 50.0;
    else if (paramId == "mix") def = 50.0;
    else if (paramId == "width") def = 100.0;
    else def = minV < 0 ? 0.0 : minV;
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
    scale = juce::jlimit(0.7f, 1.5f, static_cast<float>(getHeight()) / 40.0f);
    // Layout the hit areas in resized() (not paint) so centred text stays centred.
    auto lb = getLocalBounds();
    const int arrowW = static_cast<int>(40.0f * scale);
    nextArea = lb.removeFromRight(arrowW).reduced(2);
    prevArea = lb.removeFromRight(arrowW).reduced(2);
    nameArea = lb.reduced(4);
}

void PresetBar::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff14171b));
    g.fillRoundedRectangle(r, 8.0f * scale);
    g.setColour(juce::Colour(0xff3a3f46));
    g.drawRoundedRectangle(r, 8.0f * scale, 1.0f);

    g.setColour(juce::Colours::whitesmoke);
    g.setFont(juce::Font(juce::FontOptions(15.0f * scale)));
    juce::String txt = "PRESET: " + proc.currentPresetName();
    g.drawText(txt, nameArea, juce::Justification::centred);

    g.setFont(juce::Font(juce::FontOptions(18.0f * scale)));
    g.drawText("<", prevArea, juce::Justification::centred);
    g.drawText(">", nextArea, juce::Justification::centred);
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
    const float rad = std::min(r.getWidth(), r.getHeight()) * 0.42f;

    // circular clip
    juce::Path clip;
    clip.addEllipse(cx - rad, cy - rad, rad * 2, rad * 2);
    g.saveState();
    g.reduceClipRegion(clip);

    // soft radial background (light centre falling to corners)
    juce::ColourGradient bg(juce::Colour(0xff1a2028), juce::Point<float>(cx, cy - rad),
                            juce::Colour(0xff050608), juce::Point<float>(cx, cy + rad), false);
    g.setGradientFill(bg);
    g.fillEllipse(cx - rad, cy - rad, rad * 2, rad * 2);

    // stars
    g.setColour(juce::Colours::white.withAlpha(0.5f));
    for (int i = 0; i < 40; ++i) {
        float sx = cx + std::sin(i * 12.9898f + phase * 0.1f) * rad * 0.9f;
        float sy = cy + std::cos(i * 78.233f) * rad * 0.9f;
        g.fillEllipse(sx, sy, 1.5f, 1.5f);
    }

    // accretion ring — circular glowing ring with soft halo (no flattened ellipse, no streak)
    const float boost = 1.0f + low * 1.2f + mid * 0.4f;
    const float ringR = rad * 0.55f * boost;

    // soft halo (wide falloff)
    g.setColour(juce::Colours::white.withAlpha(juce::jlimit(0.0f, 1.0f, 0.12f + high * 0.8f)));
    g.fillEllipse(cx - ringR * 1.6f, cy - ringR * 1.6f, ringR * 3.2f, ringR * 3.2f);

    // glowing ring (circular, via Path::addEllipse which exists in JUCE 8)
    juce::Path ring;
    ring.addEllipse(cx - ringR, cy - ringR, ringR * 2, ringR * 2);
    g.setColour(juce::Colours::white.withAlpha(juce::jlimit(0.0f, 1.0f, 0.25f + high * 2.0f)));
    g.strokePath(ring,
                 juce::PathStrokeType(rad * 0.10f, juce::PathStrokeType::curved,
                                      juce::PathStrokeType::rounded));
    g.setColour(juce::Colours::white);
    g.strokePath(ring,
                 juce::PathStrokeType(rad * 0.035f, juce::PathStrokeType::curved,
                                      juce::PathStrokeType::rounded));

    // black hole core
    const float coreR = rad * 0.30f * (1.0f + low * 0.15f);
    g.setColour(juce::Colours::black);
    g.fillEllipse(cx - coreR, cy - coreR, coreR * 2, coreR * 2);
    g.setColour(juce::Colour(0xff22262b));
    g.drawEllipse(cx - coreR, cy - coreR, coreR * 2, coreR * 2, 1.2f);

    g.restoreState();

    // bezel
    g.setColour(juce::Colour(0xff2a2e33));
    g.drawEllipse(cx - rad, cy - rad, rad * 2, rad * 2, 2.0f);
}

// ======================== Editor ========================
BlackholeAudioProcessorEditor::BlackholeAudioProcessorEditor(BlackholeAudioProcessor& p)
    : AudioProcessorEditor(&p), proc(p),
      visualizer(p), presetBar(p)
{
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
    // Allow the editor to grow with the host; the proportional layout + full-bounds
    // chassis keep the content filling the frame at any size (no black bars).
    setResizable(true, true);
    setResizeLimits(720, 540, 2400, 1800);
}

void BlackholeAudioProcessorEditor::paint(juce::Graphics& g)
{
    // chassis fills the entire editor bounds (no foreign black area)
    g.setColour(juce::Colour(0xff0c0e11));
    g.fillAll();
    auto body = getLocalBounds().reduced(6).toFloat();
    g.setColour(juce::Colour(0xff14171b));
    g.fillRoundedRectangle(body, 14.0f * scale);
    g.setColour(juce::Colour(0xff2a2e33));
    g.drawRoundedRectangle(body, 14.0f * scale, 1.5f);

    // corner screws — visible with rim highlight
    g.setColour(juce::Colour(0xff22262b));
    for (auto pt : {juce::Point<float>(24, 24), juce::Point<float>(getWidth() - 24.0f, 24),
                    juce::Point<float>(24, getHeight() - 24.0f),
                    juce::Point<float>(getWidth() - 24.0f, getHeight() - 24.0f)}) {
        g.fillEllipse(pt.x - 13, pt.y - 13, 26, 26);
        g.setColour(juce::Colour(0xff3a3f46));
        g.drawEllipse(pt.x - 13, pt.y - 13, 26, 26, 1.5f);
        g.setColour(juce::Colour(0xff4a5058));
        g.drawLine(pt.x - 6, pt.y, pt.x + 6, pt.y, 2.0f);
        g.setColour(juce::Colour(0xff22262b));
    }

    // titles (scaled, reference-aligned geometry)
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(juce::FontOptions(58.0f * scale, juce::Font::bold)));
    g.drawText("BLACKHOLE", 70, 45, 420, 70, juce::Justification::centredLeft);

    g.setFont(juce::Font(juce::FontOptions(30.0f * scale)));
    g.drawText("D.A Production", getWidth() - 1040.0f, 55, 300, 40,
               juce::Justification::centredRight);
}

void BlackholeAudioProcessorEditor::resized()
{
    // Single scale factor driving all fonts/bands/radii.
    scale = juce::jlimit(0.7f, 1.6f, static_cast<float>(getWidth()) / 1408.0f);

    auto r = getLocalBounds().reduced(20);
    const int h = r.getHeight();

    // Proportional vertical bands with a hard minimum on the knob row.
    const int topH = juce::jmax(80, static_cast<int>(h * 0.12f));
    auto top = r.removeFromTop(topH);
    powerBtn.setBounds(top.removeFromRight(static_cast<int>(70.0f * scale)).reduced(4));
    liveBtn.setBounds(top.removeFromRight(static_cast<int>(70.0f * scale)).reduced(4));

    const int displayH = juce::jmax(160, static_cast<int>(h * 0.42f));
    auto displayR = r.removeFromTop(displayH).reduced(10);
    // No hard 400 px cap: derive the display size from the actual available box.
    const int disp = juce::jmin(displayR.getWidth(), displayR.getHeight());
    visualizer.setBounds(displayR.withSizeKeepingCentre(disp, disp));

    const int presetH = juce::jmax(36, static_cast<int>(h * 0.06f));
    auto presetBounds = r.removeFromTop(presetH);
    juce::Rectangle<int> presetBox = presetBounds.withWidth(juce::jmin(330, r.getWidth()));
    presetBar.setBounds(presetBox.withCentre(presetBox.getCentre()));

    r.removeFromTop(10);
    auto knobRow = r;
    // Hard minimum so the seven knobs always exist even at the declared minimum size.
    const int minKnobH = 150;
    if (knobRow.getHeight() < minKnobH) {
        // Steal height from the display if necessary.
        const int need = minKnobH - knobRow.getHeight();
        if (displayR.getHeight() > 160 + need) {
            knobRow.setHeight(knobRow.getHeight() + need);
        } else {
            knobRow.setHeight(minKnobH);
        }
    }
    const int n = 7;
    const int w = knobRow.getWidth() / n;
    BlackholeKnob* knobs[7] = {knobGravity.get(), knobPitch.get(), knobFreeze.get(),
                               knobAbsorb.get(), knobWidth.get(), knobMix.get(),
                               knobOutput.get()};
    for (int i = 0; i < n; ++i)
        knobs[i]->setBounds(knobRow.getX() + i * w, knobRow.getY(), w, knobRow.getHeight());

    for (auto* k : knobs)
        k->resized();
    presetBar.resized();
}
