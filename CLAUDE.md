# TommyLeslie: rules

- Windows 11 and VST3 only. The panel is plain, drawn JUCE controls.
- Saved in projects, so never renamed or reordered: the parameter ids in `source/PluginProcessor.h`, the order of the speeds, the plug-in code `TmLs`.
- `engine/` is copied unchanged from LazyWheel (`CREDITS.md`), except `host.c`, which is ours. `Rotary::prepare` turns off the drum's
  high-pass in there and does it in front of the rotors. Changes go into `source/Rotary.h`.
- The rotors' fields are set directly and then `computeRotationSpeeds`; the microphones move at most 0.03 cm per 64 samples, or it clicks.
- `source/CalfRotary.h` is LGPL-2.1-or-later and keeps its notice. The order of the models is saved in projects: new ones at the end.
- Nothing is allocated, locked or printed on the audio thread; `prepare` allocates.
- The tests open no sound card: `common/build.ps1 effects/TommyLeslie -Test`. `[.snapshot]` draws the panel, `[.file]` sends a file through.
