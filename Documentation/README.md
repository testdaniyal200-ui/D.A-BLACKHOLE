# D.A Production — BLACKHOLE 1.0.0

Spectral Gravity Effect — source release candidate. Mono/stereo immersive effect that pulls audio toward a dark space: pitch dive, spectral freeze, and frequency absorption. Not a signed, host-certified binary release.

## Build on GitHub Actions

1. Extract the source ZIP.
2. Create a **private** GitHub repository and upload all contents, including the hidden `.github/workflows/build.yml` directory, at repository root. `CMakeLists.txt` must be at root (GitHub Desktop recommended so hidden folders are not skipped).
3. Push to `main` or `master`. In **Actions**, select **Build BLACKHOLE** and run manually if needed. The workflow fetches JUCE 8.0.6 automatically; do not commit the fetched dependency.
4. Download artifacts: Windows x64 VST3; macOS universal (arm64 + x86_64) AU `.component` + VST3. The outer artifact contains a nested platform ZIP — extract both layers. The macOS job runs `auval`; resolve failures before release.

### Install

- **Windows:** copy the whole `BLACKHOLE.vst3` bundle to `C:\Program Files\Common Files\VST3`
- **macOS:** copy `BLACKHOLE.component` to `~/Library/Audio/Plug-Ins/Components` (VST3 to `~/Library/Audio/Plug-Ins/VST3`)
- Rescan in your DAW. Keep bundles intact.

### Local build (Windows)

Visual Studio 2022 (Desktop C++), CMake 3.22+, git:

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target BLACKHOLE_VST3 --parallel 2
```

### Local build (macOS)

```
cmake -S . -B build -G Xcode -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64'
cmake --build build --config Release --target BLACKHOLE_AU --parallel 2
```

## Controls

| Parameter | Range | Function |
|---|---|---|
| GRAVITY | 0–100% | Spectral gravity pull: darker modulated diffusion, sinking energy |
| PITCH DIVE | −12..+12 st | Two-tap varispeed pitch dive |
| FREEZE | 0–100% | Spectral freeze (FFT frame hold + additive tail) |
| ABSORB | 0–100% | Feedback comb + high-frequency damping |
| WIDTH | 0–200% | Wet mid/side width (0 = mono wet) |
| MIX | 0–100% | Dry/wet |
| OUTPUT | −24..+12 dB | Final gain (no limiter) |
| POWER | — | Smoothed bypass |

All knobs: vertical drag, mouse wheel, double-click = default, Shift = fine, host automation with proper gestures. Click the **preset name** to open 50 factory presets in five groups of ten; `<` `>` cycle; folder/disk icons load/save `.uwpreset` user files. Session state via APVTS.

**LIVE / STILL** toggles the audio-reactive black-hole visualizer (30 FPS target). Analysis is pre-effect input; low band → ring swell, mid → ripple, high → shimmer. Animation never modifies audio.

Resizable editor 720×540 → 1600×1200 (base 1400×780).

## Architecture

- `Source/DSP/SpectralEngine.h` — dependency-free C++17 DSP: radix-2 FFT freeze, pitch dive, gravity diffusion, absorb comb; atomic parameter reads, smoothing, finite guards; no heap/locks in the audio path after `prepare()`.
- `Source/PluginProcessor.*` — JUCE wrapper, APVTS, presets, state.
- `Source/PluginEditor.*` — layered GUI, knobs, preset menu, visualizer.
- `Source/Presets/FactoryPresets.h` — 50 presets (Essentials, Vocals, Drums & Bass, Melodic, Creative FX).
- `Assets/` — chassis, knob layers, display bezel, visualizer, buttons + `layout_manifest.json`.

## Independent DSP tests

```
cmake -S . -B build-tests -DBH_DSP_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests --parallel 2
ctest --test-dir build-tests --output-on-failure
```

See `TEST_REPORT.md` and `RELEASE_CHECKLIST.md`. Full JUCE compile and DAW audition were not performed in the authoring environment (no network for JUCE fetch, no Windows/macOS host). No guarantee of zero bugs.

## Commercial release

JUCE 8.0.6 is dual-licensed AGPLv3/commercial — a suitable licence may be required for closed-source distribution: https://juce.com/legal/juce-8-licence/ . macOS CI uses ad-hoc signatures only; commercial release needs Developer ID signing and Apple notarization. Confirm product name clearance and unique manufacturer/plugin IDs before launch. Do not change parameter IDs once public sessions depend on them.
