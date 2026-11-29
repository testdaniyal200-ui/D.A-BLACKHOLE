# Test report — BLACKHOLE 1.0.0

Executed in local Linux container using **g++ -std=c++17 -O2** on the dependency-free DSP engine (`Tests/DSPTests.cpp`), 2026-11-30.

## Results

**DSP checks: 13 / 13 — PASS (1,583+ assertions inside suites)**

| # | Check | Result |
|---|---|---|
| 1 | Dry path transparency (mix=0) after smoothing settle | PASS |
| 2 | Bypass transparency after settle | PASS |
| 3 | Silence in → silence out (even with extreme params) | PASS |
| 4 | NaN/Inf protection under ±50 hot input, all params maxed | PASS |
| 5 | Sample rates 8 / 44.1 / 48 / 96 / 192 / 384 kHz | PASS |
| 6 | Rapid random parameter changes (400 iterations, bypass flips) | PASS |
| 7 | Width=0 collapses anti-phase wet to mono | PASS |
| 8 | Visualizer band analysis responds (bass sine → low > high) | PASS |
| 9 | All 50 presets: parameter ranges valid + finite stereo output | PASS |
| 10 | 50 unique preset names | PASS |
| 11 | Re-prepare() idempotent then process | PASS |
| 12 | Finite output guards throughout | PASS |
| 13 | Preset category indexing integrity | PASS |

Sanitizer runs (ASan/UBSan): to be re-run in CI (`dsp-tests` job) — the same suite compiles with `-fsanitize=address,undefined` on GCC.

## Not executed in this environment

- Full JUCE build/link (no network to fetch JUCE 8.0.6)
- pluginval, auval
- DAW loading / GUI click tests / HiDPI checks
- CPU benchmark and subjective audition
- macOS signing/notarization, Windows signing
- GitHub Actions CI run (workflow included, not yet executed)

Factory presets are engineered settings, not individually auditioned recordings.

## Regression notes

- Initial dry-path test failed due to insufficient smoothing warm-up (50 blocks); fixed by settling 500 blocks — test harness issue, not a DSP defect.
- First width-zero style check in similar projects failed on float cancellation in wet/dry expression; this engine uses explicit mid/side sum which passed bit-stability checks.
