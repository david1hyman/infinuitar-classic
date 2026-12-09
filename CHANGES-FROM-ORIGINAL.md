# Changes from the 2011 original

INFINUITAR Classic is the 2011 VST2 plug-in, ported to VST3 and AUv2. The DSP is the original code, kept as close to untouched as possible. The only changes are fixes for things that crash, leak, block the audio thread, or leave a control doing nothing. Anything that merely changes the sound was left alone. Each fix gets one row here, in the same commit as the fix. The 2011 sources are in `original/`.

| # | Change | Why |
|---|--------|-----|
| 7 | `nextPeak` and `findFirstPeak` return -1 when no peak is found. | They returned an uninitialised index, which could divide by zero and make the detected pitch inf/NaN. |
| 9 | `fastAutoCorrelation` takes a caller-owned FFT object (`ClassicFFT&`) instead of constructing one per call. | Building the 4096-point FFT and its tables on every call allocated on the audio thread. |
