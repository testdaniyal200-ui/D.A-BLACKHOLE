# QA handoff / release gate — BLACKHOLE

- [ ] Run GitHub Actions on Windows and macOS. Resolve all compile/link and packaging problems. Confirm both architecture slices on macOS; run auval and fix failures.
- [ ] Run pluginval (strictness 10 where practical) against VST3 on both platforms; retain logs. Validate repeated editor open/close, DAW shutdown with preset menu or file dialog open, plugin duplication and project reopen.
- [ ] Test FL Studio, Ableton Live, Cubase or REAPER on Windows; Logic Pro and at least one VST3 DAW on Mac. Confirm scan, stereo and mono bus, automation read/write, bypass, offline bounce and recall.
- [ ] Test rates 44.1/48/96/192 kHz and blocks 16–2048 including irregular sizes, stop/start, sample rate changes, rapid knob changes, multiple instances and session reopen.
- [ ] Listen to all 50 presets on vocals, drums, synths and full mix; tune GRAVITY/ABSORB/FREEZE by ear; check mono compatibility and output headroom; profile CPU at 192 kHz with several instances.
- [ ] GUI: compare to `Assets/Reference` and `assets/Layout/layout_manifest.json`; click preset name, all five categories, arrows, file load/save, bypass power, drag/reset/scroll each knob, automation, resizing 720×540→1600×1200, high DPI. Check text alignment with `D.A Production` branding and no clipping.
- [ ] Visualizer: LIVE/STILL toggle; confirm identical audio with animation on/off; verify ring reacts to bass/mids/highs; confirm state persists in project save.
- [ ] Save/restore project states and `.uwpreset` files; test corrupt and oversized XML, long paths, simultaneous instances, read-only directories.
- [ ] Verify JUCE/SDK licensing; product name clearance; unique manufacturer (`Dapr`) and plugin (`Blkh`) codes; add third-party notices and EULA/privacy as applicable.
- [ ] Developer ID signing + notarization (macOS), Windows signing if appropriate, installers and clean-machine install/uninstall. No activation system supplied — implement only if the distribution model requires it.
- [ ] Parameter ID freeze: once released, never change `gravity`, `pitchDive`, `freeze`, `absorb`, `width`, `mix`, `output`, `bypass`.
