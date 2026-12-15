# Known quirks

INFINUITAR Classic is a faithful port of a 2011 plugin. The release fixes the
things that crashed, leaked, blocked the audio thread or made a control do
nothing (see `CHANGES-FROM-ORIGINAL.md`). Everything below only changes the
*sound* or the *edge-case behaviour*, so it was left alone on purpose.

## Pitch detection

The detector band-passes the input, waits for the level to cross the trigger
threshold, then takes the first 50 ms of signal, autocorrelates it with an FFT
and picks the second peak. The distance between the two peaks gives the pitch.
It is simple and it works well on single plucked notes. These are its limits.

### Measured on synthetic guitar notes

We plucked six open-string-ish notes (a sum of six decaying harmonics) at eight
sample rates. Detected pitch:

| Note (Hz) | 22.05 kHz | 32 kHz | 44.1 kHz | 48 kHz | 88.2 kHz | 96 kHz | 176.4 kHz | 192 kHz |
|-----------|-----------|--------|----------|--------|----------|--------|-----------|---------|
| 82.41     | 82.58     | 82.69  | 82.58    | 82.62  | 82.58    | 82.62  | 82.62     | 82.62   |
| 110.00    | 110.25    | 110.34 | 110.25   | 110.09 | 110.11   | 110.22 | 110.18    | 110.15  |
| 146.83    | 147.00    | 146.79 | 147.00   | 146.79 | 147.00   | 147.01 | 147.00    | 147.01  |
| 196.00    | 196.88    | 196.32 | 196.00   | 195.92 | 196.00   | 196.32 | 196.22    | 196.12  |
| 246.94    | 247.75    | 246.15 | 247.75   | 247.42 | 247.06   | 247.42 | 247.06    | 247.10  |
| 329.63    | 329.10    | 329.90 | 329.10   | 328.77 | 330.34   | 329.90 | 329.72    | 329.90  |

Everything is within about 0.5%. Peak positions are whole samples, so the pitch
is quantised: a little coarser at low sample rates, finer at high ones.

Before the 2026 sample-rate changes (see `CHANGES-FROM-ORIGINAL.md`, rows A2–A4)
this table had holes. 110 Hz at 48 kHz was never detected, and at 96 and
192 kHz most notes were missed, because the 4096-point FFT was too short and the
2011 autocorrelation depended on where in the waveform the 50 ms window began.

### Other detector oddities (kept as-is)

- **Octave fudge below 70 Hz.** If the computed pitch is under 70 Hz it is
  doubled, on the assumption that a very low reading is really an octave error.
  A genuine note that low gets doubled too.
- **Signed versus absolute peak.** The search for the strongest autocorrelation
  peak compares a signed value against an absolute value. Usually harmless,
  occasionally picks a different peak than you would expect.
- **Upper partials can fool it.** The detected pitch is not checked against
  aliasing, so a strong upper partial can pull the result up an octave or more.

## Voices and timing

- **Dropped notes at 30 voices.** There are 30 voices. If all are busy, a new
  note is silently ignored.
- **Whole-second sustain and release.** The Sustain and Release times are
  truncated to whole seconds, so there are no fractional-second settings in
  practice.
- **Mono only.** The plugin processes a single input channel (a stereo input
  is summed to mono) and feeds the same synth output to both sides.
