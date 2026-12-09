# Changes from the 2011 original

INFINUITAR Classic is the 2011 VST2 plug-in, ported to VST3 and AUv2. The DSP is the original code, kept as close to untouched as possible. The only changes are fixes for things that crash, leak, block the audio thread, or leave a control doing nothing. Anything that merely changes the sound was left alone. Each fix gets one row here, in the same commit as the fix. The 2011 sources are in `original/`.

| # | Change | Why |
|---|--------|-----|
| 2 | `AddSynthClass` and `ShimmerClass` hold their state in fixed `std::array` members (`kNumPartials` = 8) instead of `new[]`. The explicit `addShimmer->~ShimmerClass()` call is gone. | Calling `initInputs` again leaked every array, and the manual destructor call was wrong for an array of objects. Allocating on the audio thread is not allowed either. |
| 3 | `initInputs` zeroes the oscillator phases and the filter buffers. | They were uninitialised heap memory, so a note's first samples differed from run to run. |
| 4 | New `AddSynthClass::reset()` returns a voice to its freshly constructed state. | The original had no way to silence a voice or reuse it without reallocating. Also lets the constructor give every member a defined value. |
| 7 | `nextPeak` and `findFirstPeak` return -1 when no peak is found. | They returned an uninitialised index, which could divide by zero and make the detected pitch inf/NaN. |
| 9 | `fastAutoCorrelation` takes a caller-owned FFT object (`ClassicFFT&`) instead of constructing one per call. | Building the 4096-point FFT and its tables on every call allocated on the audio thread. |
| 10 | `ShimmerClass` draws its noise from a seeded xorshift32 generator instead of `rand()`. Each shimmer gets its own seed, `0x9E3779B9 * (i + 1)`, from `initInputs`. Its filter buffers are `std::array`. | `rand()` is global state shared across threads and not safe for the audio thread. A fixed seed makes the output repeatable. |
