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

We plucked six open-string-ish notes (a sum of six decaying harmonics) at the
two supported sample rates. Detected pitch:

| Note (Hz) | 44.1 kHz | 48 kHz |
|-----------|----------|--------|
| 82.41     | 82.12    | 81.77  |
| 110.00    | 109.98   | **none** |
| 146.83    | 146.51   | 147.24 |
| 196.00    | 195.13   | 195.92 |
| 246.94    | 246.37   | 246.15 |
| 329.63    | 329.10   | 328.77 |

Everything is within about 1% (peak positions are whole samples, so the pitch
is quantised), except one case.

**110 Hz at 48 kHz is not detected at all.** The detector reports no pitch, so
no synth voices start. Likely cause: after the first zero crossing the peak
picker looks for a value above 0.6 of the main peak. With only ~5 periods in
the 50 ms window, the first repeat peak of the autocorrelation can fall short of
that bar, so the search runs off the end of the buffer. A different note or
sample rate shifts the numbers enough to dodge it, which is why 110 Hz at
44.1 kHz is fine. If a note seems to be ignored, play it again or slightly
differently.

### Reliable only at 44.1 and 48 kHz

The FFT window is fixed at 4096 samples. At 44.1/48 kHz the detector needs
about 2200 to 2400 of them. At 96 or 192 kHz, 50 ms would be 4800 or 9600
samples, so the window is clamped to 4096 (43 ms at 96 kHz, 21 ms at 192 kHz).
That is too short to see two periods of a low note. The plugin is stable at
these rates (the 2011 version overran its buffer), but it may not trigger, and
when it does the result can be off. What we measured:

| Note (Hz) | 96 kHz | 192 kHz |
|-----------|--------|---------|
| 82.41     | 83.12  | none    |
| 110.00    | 110.09 | none    |
| 146.83    | none   | 146.90  |
| 196.00    | none   | 197.53  |
| 246.94    | none   | 247.42  |
| 329.63    | 327.65 | none    |

So it is hit and miss, not simply "low notes fail". If you work at a high
sample rate, run the plugin at 44.1 or 48 kHz.

### Other detector oddities (kept as-is)

- **Octave fudge below 70 Hz.** If the computed pitch is under 70 Hz it is
  doubled, on the assumption that a very low reading is really an octave error.
  A genuine note that low gets doubled too.
- **Signed versus absolute peak.** The search for the strongest autocorrelation
  peak compares a signed value against an absolute value. Usually harmless,
  occasionally picks a different peak than you would expect.
- **Upper partials can fool it.** The detected pitch is not checked against
  aliasing, so a strong upper partial can pull the result up an octave or more.
- **The FFT autocorrelation is not a true power spectrum.** The original's
  `fastAutoCorrelation` builds the imaginary part of each bin with a `2ab`
  term, which is not what a textbook power spectrum does. In practice the
  peak lag still matches a naive time-domain autocorrelation (lag 401 for a
  110 Hz sawtooth at 44.1 kHz), so pitch results are fine. It is a
  curiosity, not a bug.

## Voices and timing

- **Dropped notes at 30 voices.** There are 30 voices. If all are busy, a new
  note is silently ignored.
- **Whole-second sustain and release.** The Sustain and Release times are
  truncated to whole seconds, so there are no fractional-second settings in
  practice.
- **Mono only.** The plugin processes a single input channel and
  feeds the same synth output to both sides.
- **RMS cost.** The level meter shifts its buffer on every sample, about 441
  operations per sample at 44.1 kHz. It is cheap enough that it was not worth
  changing.
