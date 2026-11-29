# KNOWN_ISSUES.md

1. **Full JUCE compile not verified in authoring environment** — no network to fetch JUCE; CI workflow provided. Expect possible minor API fixes on first CI run (e.g., ButtonParameterAttachment header include).
2. **Spectral freeze OLA is best-effort** — freeze adds a windowed additive tail at block boundaries; may produce subtle level modulation at extreme FREEZE=100% + high GRAVITY. Tune `gain = frz * 0.5f` after listening tests.
3. **Pitch dive uses two-tap varispeed** — not a formant-preserving pitch shifter; extreme ±12 st may show slight aliasing without oversampling (documented as intentional v1 scope).
4. **auval/unsigned CI builds** — macOS artifacts are ad-hoc signed; not notarized.
5. **Visualizer is decorative** — not a calibrated FFT analyzer or fluid simulation; documented in README.
