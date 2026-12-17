# Tried, or looked at, and not done

Measured 2026-12-17 at fast speed, left microphone, sines through each model. Calf and LeslieSim were written out again from their sources for the
test, so the numbers are those of the re-creations, not of their binaries.

| Model | Level swing, dB, at 110 / 220 / 440 / 1k / 2k / 4k Hz | Left against right |
|---|---|---|
| setBfree (TommyTone), LazyWheel | 6.6 / 9.1 / 16 / 24 / 25 / 21.5 | 0.16 and 0.04 |
| Calf | 0.1 to 19.6, weak in the low and middle | 0.78 |
| LeslieSim | 0.2 / 6.5 / 3.4 / 7 / 19 / 28 | 0.10 |

## Calf's rotary speaker instead of the others

**Verdict: no, but as one of them.** Little movement below 1 kHz, and the sides are nearly the same. **Update 2026-12-17:** the user likes all of them, so
it is a model in the plug-in.

## LeslieSim

**Verdict: no.** Uneven over the keyboard, its speeds change without inertia. It has no licence, so it cannot be passed on, and for that reason
it is not among the models either.

## setBfree's rotor as it is in TommyTone

**Verdict: both, LazyWheel's first.** The same rotor (within 0.1 dB of swing), but the drum lifts 40 Hz by 8 dB; with LazyWheel's high-pass it is -3.4.

## Moving the corner of the drum's high-pass to change model

**Verdict: no** (2026-12-17). New coefficients on an old filter state clicked (14 times the bend of the sine), and the setting did not take hold at
96 kHz. The filter now stands in front of the rotors and is faded out.
