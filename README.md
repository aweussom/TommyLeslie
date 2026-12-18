# TommyLeslie

**[Download TommyLeslie for Windows (TommyLeslie-Setup.exe, 4 MB)](https://github.com/aweussom/TommyLeslie/releases/latest/download/TommyLeslie-Setup.exe)**,
or [all the Tommy instruments at once](https://github.com/aweussom/TommyCommon/releases/latest/download/TommyInstruments-Setup.exe) (a small installer that lets you tick the ones you want and fetches them).
Windows 10 or 11, 64-bit; it installs the VST3 plug-in where every host looks for it. Windows may say the installer is from an
unknown publisher (it is not code-signed): click *More info*, then *Run anyway*. Uninstall it under *Settings > Apps*.

A rotary speaker as a VST3 effect for Windows 11: valve amplifier, treble horn, bass drum, two microphones. For organ, electric piano,
guitar, anything. AGPL-3.0-or-later.

- **Speed:** Slow, Fast or Stop, on the panel, as a parameter, or from the modulation wheel (CC1: below 64 slow, from 64 fast) where the host
  sends MIDI to an effect. The horn changes speed faster than the drum.
- **Speed Up Time** and **Slow Down Time** set how long the rotors take, **Slow Speed** and **Fast Speed** how fast they turn.
- **Model:** LazyWheel (tight bass), setBfree (the same rotors with all of the bass) or Calf (another rotor, milder, nearly the same in both
  channels). The amplifier works with all three; Direct and Distance do nothing in Calf's.
- Mono or stereo in (a cabinet has one input, so stereo is summed), stereo out.
- **Amp** off leaves the rotors alone. **Mix** 0 % is the sound as it came in. **Direct** is what leaves the cabinet past the rotors.

**What it is for.** It was made for playing along with Yamaha arranger styles (Genos, and older Tyros and PSR styles) in a fork of
[JJazzLab](https://github.com/jjazzboss/JJazzLab): a rotary speaker for an electric piano or any track the style plays through one. It is an ordinary VST3 effect, though, and plays in any host, for anything.

## Installing

The plug-in is the folder `TommyLeslie.vst3` (6 MB), with everything inside: no runtime, sample library or other file is needed.
`build.ps1 <folder> -Install` copies it to `%LOCALAPPDATA%\Programs\Common\VST3`. For another PC, copy the whole folder to the same place there,
not only the file of the same name inside it.

## Load

3.4 to 3.8 % of one core at 48 kHz, 13 % at 192 kHz (Ryzen 9 5950X, blocks of 256, 2026-12-17).

## Building

The folder belongs in `instruments/effects/`, beside `instruments/common`, whose build script, look and fonts it uses. From `instruments/`:

```
pwsh -File common\build.ps1 effects\TommyLeslie -Test
```

`source/Rotary.h` is the cabinet (TommyOrgan uses it too: test both after a change), `engine/` the code from others (`CREDITS.md`).

TommyOrgan has this speaker built in, so an organ from there needs no TommyLeslie. Open work: `TODO.md`. Tried and dropped: `TODONT.md`.

## Code signing policy

Free code signing provided by [SignPath.io](https://about.signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).
Releases are built on GitHub from this repository (`.github/workflows/release.yml`) and signed only from those builds.

- Committers and reviewers: [aweussom](https://github.com/aweussom)
- Approvers: [aweussom](https://github.com/aweussom)

**Privacy policy:** this program will not transfer any information to other networked systems unless specifically requested by the
user or the person installing or operating it.
