// BLACKHOLE — factory presets: 5 categories x 10 presets
#pragma once
#include <array>
#include <string>
#include "DSP/SpectralEngine.h"

namespace BH {

struct Preset {
    const char* name;
    Params p;
};

enum class PresetCategory : int { Essentials = 0, Vocals = 1, DrumsBass = 2, Melodic = 3, CreativeFX = 4, Count = 5 };

constexpr int kPresetsPerCategory = 10;
constexpr int kNumPresets = 50;

inline Params mk(float grav, float pitch, float frz, float abs_, float wid, float mix, float outDb) {
    Params p;
    p.gravity = grav; p.pitchDive = pitch; p.freeze = frz;
    p.absorb = abs_; p.width = wid; p.mix = mix; p.outputDb = outDb;
    return p;
}

inline const std::array<Preset, kNumPresets>& factoryPresets() {
    static const std::array<Preset, kNumPresets> presets = {{
        // ---- Essentials (0-9) ----
        {"DEFAULT",            mk(0.42f,  2.4f, 0.00f, 0.85f, 0.95f, 0.45f,  2.1f)},
        {"First Sink",         mk(0.25f, -1.0f, 0.00f, 0.35f, 1.00f, 0.35f,  0.0f)},
        {"Soft Gravity",       mk(0.30f,  0.0f, 0.00f, 0.40f, 1.10f, 0.40f, -1.0f)},
        {"Deep Space",         mk(0.65f, -2.0f, 0.00f, 0.65f, 1.20f, 0.55f, -2.0f)},
        {"Event Horizon",      mk(0.85f, -4.0f, 0.10f, 0.80f, 1.30f, 0.60f, -3.0f)},
        {"Parallel Dive",      mk(0.50f, -1.0f, 0.00f, 0.50f, 1.00f, 0.30f,  0.0f)},
        {"Wide Orbit",         mk(0.35f,  0.0f, 0.00f, 0.45f, 1.60f, 0.50f, -1.0f)},
        {"Mono Well",          mk(0.70f, -2.0f, 0.00f, 0.70f, 0.20f, 0.55f, -2.0f)},
        {"Surface Tension",    mk(0.20f,  0.0f, 0.00f, 0.30f, 1.15f, 0.35f,  0.0f)},
        {"Full Collapse",      mk(0.95f, -6.0f, 0.15f, 0.90f, 1.40f, 0.65f, -4.0f)},

        // ---- Vocals (10-19) ----
        {"Vocal Submerge",     mk(0.45f, -1.0f, 0.00f, 0.55f, 1.20f, 0.35f, -1.0f)},
        {"Breath Below",       mk(0.35f,  0.0f, 0.05f, 0.45f, 1.10f, 0.30f, -1.0f)},
        {"Drowned Whisper",    mk(0.60f, -2.0f, 0.10f, 0.65f, 1.30f, 0.45f, -2.0f)},
        {"Siren Chamber",      mk(0.55f,  2.0f, 0.00f, 0.60f, 1.40f, 0.40f, -1.0f)},
        {"Verse Distance",     mk(0.40f, -1.0f, 0.00f, 0.50f, 1.15f, 0.35f,  0.0f)},
        {"Hook Wash",          mk(0.50f,  0.0f, 0.08f, 0.55f, 1.50f, 0.45f, -1.0f)},
        {"Vocal Transition",   mk(0.70f, -3.0f, 0.05f, 0.70f, 1.25f, 0.50f, -2.0f)},
        {"Soft Doubler",       mk(0.30f,  0.0f, 0.00f, 0.40f, 1.70f, 0.30f, -1.0f)},
        {"Ghost Harmony",      mk(0.65f, -2.0f, 0.25f, 0.60f, 1.35f, 0.45f, -2.0f)},
        {"Low Tide Voice",     mk(0.55f, -4.0f, 0.00f, 0.65f, 1.10f, 0.45f, -3.0f)},

        // ---- Drums & Bass (20-29) ----
        {"Kick Below Deck",    mk(0.75f, -2.0f, 0.00f, 0.70f, 1.00f, 0.50f, -2.0f)},
        {"Snare Splash",       mk(0.45f, -1.0f, 0.00f, 0.55f, 1.30f, 0.40f, -1.0f)},
        {"Hollow Percussion",  mk(0.60f, -3.0f, 0.05f, 0.65f, 1.15f, 0.45f, -2.0f)},
        {"Hi-Hat Dive",        mk(0.35f,  0.0f, 0.00f, 0.75f, 1.20f, 0.40f, -1.0f)},
        {"Sub Anchor",         mk(0.85f, -1.0f, 0.00f, 0.60f, 0.60f, 0.55f, -3.0f)},
        {"808 Undertow",       mk(0.90f, -2.0f, 0.00f, 0.55f, 0.80f, 0.55f, -4.0f)},
        {"Breakbeat Bath",     mk(0.55f,  0.0f, 0.10f, 0.60f, 1.40f, 0.50f, -2.0f)},
        {"Drum Bus Mist",      mk(0.40f,  0.0f, 0.00f, 0.50f, 1.25f, 0.35f, -1.0f)},
        {"Sunken Loop",        mk(0.65f, -4.0f, 0.15f, 0.70f, 1.10f, 0.50f, -3.0f)},
        {"Mono Abyss",         mk(0.80f, -2.0f, 0.00f, 0.75f, 0.10f, 0.55f, -3.0f)},

        // ---- Melodic (30-39) ----
        {"Liquid Keys",        mk(0.45f,  0.0f, 0.05f, 0.50f, 1.35f, 0.40f, -1.0f)},
        {"Coral Piano",        mk(0.35f,  0.0f, 0.00f, 0.45f, 1.20f, 0.35f,  0.0f)},
        {"Guitar Below",       mk(0.55f, -2.0f, 0.00f, 0.60f, 1.15f, 0.45f, -2.0f)},
        {"Distant Pluck",      mk(0.60f, -1.0f, 0.10f, 0.55f, 1.45f, 0.45f, -2.0f)},
        {"Floating Pad",       mk(0.50f,  0.0f, 0.20f, 0.50f, 1.60f, 0.50f, -2.0f)},
        {"Pearl Synth",        mk(0.40f,  2.0f, 0.05f, 0.45f, 1.30f, 0.40f, -1.0f)},
        {"Tidal Arp",          mk(0.55f, -2.0f, 0.08f, 0.60f, 1.40f, 0.45f, -2.0f)},
        {"Sunken Strings",     mk(0.65f, -1.0f, 0.15f, 0.65f, 1.50f, 0.50f, -3.0f)},
        {"Blue Organ",         mk(0.45f,  0.0f, 0.00f, 0.50f, 1.25f, 0.40f, -1.0f)},
        {"Reef Bells",         mk(0.35f, -1.0f, 0.12f, 0.40f, 1.55f, 0.40f, -1.0f)},

        // ---- Creative FX (40-49) ----
        {"Abyssal Cinema",     mk(0.80f, -3.0f, 0.25f, 0.75f, 1.50f, 0.55f, -3.0f)},
        {"Pressure Chamber",   mk(0.90f, -5.0f, 0.10f, 0.85f, 1.20f, 0.60f, -4.0f)},
        {"Emergency Dive",     mk(0.95f, -8.0f, 0.05f, 0.90f, 1.10f, 0.65f, -5.0f)},
        {"Wide Ocean",         mk(0.60f,  0.0f, 0.20f, 0.55f, 1.90f, 0.50f, -2.0f)},
        {"Sunlight Through",   mk(0.30f,  1.0f, 0.05f, 0.35f, 1.45f, 0.35f, -1.0f)},
        {"Dark Horizon",       mk(0.85f, -4.0f, 0.30f, 0.80f, 1.35f, 0.55f, -3.0f)},
        {"Liquid Radio",       mk(0.50f, -1.0f, 0.40f, 0.55f, 1.25f, 0.50f, -2.0f)},
        {"Storm Surge",        mk(0.75f, -2.0f, 0.15f, 0.70f, 1.65f, 0.55f, -3.0f)},
        {"Surface Return",     mk(0.20f,  2.0f, 0.00f, 0.30f, 1.30f, 0.30f,  0.0f)},
        {"Parallel Depth",     mk(0.70f, -6.0f, 0.50f, 0.65f, 1.80f, 0.50f, -3.0f)}
    }};
    return presets;
}

inline int categoryStart(PresetCategory c) { return static_cast<int>(c) * kPresetsPerCategory; }

inline const char* categoryName(PresetCategory c) {
    switch (c) {
        case PresetCategory::Essentials:  return "Essentials";
        case PresetCategory::Vocals:      return "Vocals";
        case PresetCategory::DrumsBass:   return "Drums & Bass";
        case PresetCategory::Melodic:     return "Melodic";
        case PresetCategory::CreativeFX:  return "Creative FX";
        default: return "";
    }
}

} // namespace BH
