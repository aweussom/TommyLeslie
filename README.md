# TommyLeslie

A rotary speaker as a VST3 effect for Windows 11: valve amplifier, treble horn, bass drum, two microphones. For organ, electric piano,
guitar, anything. AGPL-3.0-or-later. Nothing to download, no account.

- **Speed:** Slow, Fast or Stop, on the panel, as a parameter, or from the modulation wheel (CC1: below 64 slow, from 64 fast) where the host
  sends MIDI to an effect. The horn changes speed faster than the drum.
- **Model:** LazyWheel (tight bass), setBfree (the same rotors with all of the bass) or Calf (another rotor, milder, nearly the same in both
  channels). The amplifier works with all three; Direct and Distance do nothing in Calf's.
- Mono or stereo in (a cabinet has one input, so stereo is summed), stereo out.
- **Amp** off leaves the rotors alone. **Mix** 0 % is the sound as it came in. **Direct** is what leaves the cabinet past the rotors.

Load: 3.4 to 3.8 % of one core at 48 kHz, 13 % at 192 kHz (Ryzen 9 5950X, blocks of 256, 2026-12-17).

## Building

The folder belongs in `instruments/effects/`, beside `instruments/common`, whose build script, look and fonts it uses. From `instruments/`:

```
pwsh -File common\build.ps1 effects\TommyLeslie -Test
```

`source/Rotary.h` is the cabinet (TommyTone uses it too: test both after a change), `engine/` the code from others (`CREDITS.md`).
