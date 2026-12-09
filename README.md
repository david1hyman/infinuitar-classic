<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/lockup-wide-on-dark.svg">
    <img src="docs/assets/lockup-wide-on-light.svg" alt="INFINUITAR logo: an infinity sign drawn from vibrating strings, next to the word INFINUITAR" width="520">
  </picture>
</p>

# INFINUITAR Classic

**The 2011 original of INFINUITAR: infinite guitar sustain.**

A VST®3 and Audio Unit (AUv2) effect for macOS, and a VST3 effect for Linux. It is the
2011 plugin's own code, made stable and buildable on today's machines.

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/VST_Compatible_Logo_Steinberg_with_TM_negative.svg">
    <img src="docs/assets/VST_Compatible_Logo_Steinberg_with_TM.svg" alt="VST Compatible logo. VST is a registered trademark of Steinberg Media Technologies GmbH." width="120">
  </picture>
</p>

## The story

<!-- DRAFT: David to rewrite -->
I wrote INFINUITAR in 2011, before my software career had really started. It was a VST2
plugin, and I didn't know how to link the SDK's headers into a project of my own, so the
whole thing lived inside one of the sample folders of Steinberg's VST 2.4 SDK.

In 2026, after a lot of searching, I found it again. It's where the modern INFINUITAR
started, so the original deserved a home of its own: the same 2011 DSP, fixed only where it
crashed, leaked or ignored a control, and built for the plugin formats people use today.
<!-- /DRAFT -->

Where it led: the modern INFINUITAR. <!-- LINK: modern INFINUITAR URL -->

## What it does

Play a note. INFINUITAR Classic detects its pitch and starts a synth voice at that pitch,
which holds the note at full level for as long as you set (or indefinitely, with Hold on),
then fades it out. Your dry guitar passes through underneath. Up to 30 notes can sound at
once.

## How it works

```mermaid
flowchart LR
    IN(["Guitar in<br/>(mono)"])

    subgraph detect ["Pitch detection: once per note"]
        direction TB
        RMS["RMS gate<br/>10 ms window<br/>vs. Trigger Level"]
        BP["Bandpass<br/>55–2205 Hz<br/>4th-order IIR"]
        CAP["Capture 50 ms<br/>zero-pad to 4096"]
        AC["FFT autocorrelation<br/>4096 points"]
        PK["Peak pick<br/>main peak → next peak"]
        F0["f0 = fs / lag<br/>doubled below 70 Hz"]
        RMS -- "above" --> CAP
        BP --> CAP
        CAP --> AC --> PK --> F0
    end

    subgraph synth ["Synthesis: every sample"]
        direction TB
        ALLOC["Voice allocator<br/>first free of 30"]
        V["Voice ×30<br/>8 partials + shimmer"]
        DC["DC blocker ~5 Hz<br/>(added in 2026)"]
        AM["AM chorus<br/>0.8 Hz + 1 Hz, depth 0.07"]
        ALLOC --> V --> DC --> AM
    end

    MIX(("+"))
    OUT(["Out L / Out R<br/>(identical)"])

    IN --> RMS
    IN --> BP
    detect -- "f0, level" --> synth
    synth --> MIX
    IN -- "× Guitar Level (dry)" --> MIX
    MIX -- "× Output Level" --> OUT
```

**Gate.** The plugin keeps a running RMS of the last 10 ms of the raw input (`fs/100`
samples). When it rises above Trigger Level, the detector starts listening. When it falls
back below, the detector resets and waits for the next onset. So it detects one pitch per
onset: a new note is picked up only if the level dips below the trigger first.

**Bandpass.** Pitch detection runs on a band-passed copy of the input: a 2nd-order
Butterworth bandpass from MATLAB, `butter(2, [.0025 .1])`, run as a 4th-order IIR with
hard-coded coefficients (`b = 0.0192, 0, -0.0384, 0, 0.0192`). That is 55–2205 Hz at
44.1 kHz. The coefficients don't change with the sample rate, so at 48 kHz the band is
60–2400 Hz.

**Autocorrelation.** After the onset it captures 50 ms (`fs/20` samples, 2205 at 44.1 kHz)
of the filtered signal, zero-pads it to 4096 and autocorrelates it with a 4096-point FFT
(FFTReal, `FFTRealFixLen<12>`): forward FFT, multiply the spectrum by itself, inverse FFT.

**Peak picking.** It finds the main peak of the autocorrelation, normalises to it, walks
past the first zero crossing to the first value above 0.6, and takes the top of that next
peak. The distance between the two peaks is one period: `f0 = fs / lag`. Anything below
70 Hz is assumed to be an octave error and doubled. If no peak is found, nothing plays.

**Voices.** Each detected pitch takes the first free voice of 30. A voice is an additive
synth: 8 harmonics (f0, 2·f0 … 8·f0) weighted 1, .5, .25, .25, .2, .1, .1, .1, at the
input's RMS level at detection × 0.8; the voice's output is then scaled by 0.6. The
"shimmer" is low-passed noise added to the 8th partial: uniform noise in [-0.5, 0.5]
through a 4th-order Butterworth low-pass at 22 Hz (`butter(4, .001)`). The first seven
partials get a constant 1 instead, which is a DC offset on the synth output; the DC
blocker added in 2026 (`R = 1 - 2π·5/fs`) removes it before the AM stage.

**AM chorus.** The summed voices are multiplied by a slow wobble:
`0.928 + 0.07 × (sin(2π·0.8·t) + 0.5·sin(2π·1·t))`, so the gain moves between about 0.82
and 1.03. The 2011 code calls the 1 Hz part "FM"; it is a second sine added to the first.

**Mix.** `out = (dry × Guitar Level + synth × AM) × Output Level`, the same on both
channels.

### A voice's life

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Idle
    Idle --> Attack: pitch detected, voice free
    Attack --> Sustain: after 100 ms
    Sustain --> Release: Sustain Time reached, Hold off
    Sustain --> Hold: Sustain Time reached, Hold on
    Hold --> Release: Hold switched off
    Release --> Hold: Hold switched on
    Release --> Idle: after Release Time
```

- **Attack:** a linear ramp from silence to the voice's level over 100 ms (`fs/10` samples).
- **Sustain:** full level until Sustain Time (0–30 s) has passed, counted from when the
  note is detected, so the attack is part of it. At 0 s the voice goes straight from attack to
  release (or to Hold).
- **Hold:** with Hold on, a voice that reaches the end of its sustain stays at full level
  until Hold is switched off. Switching Hold on during a release freezes the voice at its
  current level.
- **Release:** a linear fade to silence over Release Time (1–10 s). Then the voice is free
  again.

## Parameters

The plugin has no custom interface; your DAW shows these in its generic plugin editor.

| Parameter | Range | Default | What it does |
|-----------|-------|---------|--------------|
| Bypass | Bypassed / Engaged | Engaged | Bypassed stops detecting new notes. Voices already sounding carry on and the dry guitar is unaffected. This is the 2011 control, not a host bypass. |
| Trigger Level | -40.00 to -3.10 dB | -20.00 dB | The input RMS level a note must cross to be detected (linear 0.01–0.7). |
| Sustain Time | 0–30 secs, whole seconds | 9 secs | How long a voice stays at full level, counted from when the note is detected (the 100 ms attack included). |
| Hold On/Off | release / hold | release | hold keeps voices at full level once their sustain ends, until switched back. |
| Release Time | 1–10 secs, whole seconds | 3 secs | Length of the linear fade-out. |
| Guitar Level | -oo to 0.00 dB | 0.00 dB | Level of the dry guitar. |
| Output Level | -oo to 0.00 dB | 0.00 dB | Master level. |

## Install

Download from [GitHub Releases](https://github.com/david1hyman/infinuitar-classic/releases).
The plugin is mono in, stereo out: put it on a mono guitar track, or in an insert slot that
offers a mono input.

**macOS** (12.0 or later, universal: Apple silicon and Intel)

- `INFINUITAR-Classic-1.0.0-macOS.pkg` is signed and notarized. It installs
  - `/Library/Audio/Plug-Ins/VST3/INFINUITAR Classic.vst3`
  - `/Library/Audio/Plug-Ins/Components/INFINUITAR Classic.component` (Audio Unit)
- Or unzip `INFINUITAR-Classic-1.0.0-macOS.zip` and copy the two bundles into those folders
  yourself, or into `~/Library/Audio/Plug-Ins/VST3/` and `~/Library/Audio/Plug-Ins/Components/`
  for your user only.

**Linux** (x86_64, VST3 only)

```sh
mkdir -p ~/.vst3
tar -xzf INFINUITAR-Classic-1.0.0-linux-x86_64.tar.gz -C ~/.vst3
```

This puts `INFINUITAR Classic.vst3/` in `~/.vst3/`.

Then rescan plugins in your DAW. It shows up as **INFINUITAR Classic** by **INFINUITAR**.

## Build from source

You need CMake 3.25 or later and a C++17 compiler. On macOS that means Xcode: the Audio
Unit wrapper needs CMake's Xcode generator. On Linux, GCC and Ninja. The unit tests fetch
Catch2 at configure time, so the first configure needs a network connection.

```sh
git clone --recurse-submodules https://github.com/david1hyman/infinuitar-classic.git
cd infinuitar-classic
```

**macOS**

```sh
cmake --preset macos-release
cmake --build --preset macos-release
ctest --preset macos-release
scripts/validate-macos.sh build/macos-release
```

Build with `cmake --build --preset …`, not a bare `cmake --build build/…`: the build preset
sets `XCODE_XCCONFIG_FILE`, which the Audio Unit build needs. The bundles land in
`build/macos-release/VST3/Release/`. The Audio Unit wrapper also copies the `.component`
into `~/Library/Audio/Plug-Ins/Components/` after every build.
`scripts/validate-macos.sh` runs Steinberg's VST3 validator, installs the Audio Unit
there with the VST3 embedded, and runs `auval -v aufx InfC DaHy`.

**Linux**

```sh
cmake --preset linux-release
cmake --build --preset linux-release
ctest --preset linux-release
```

The bundle lands in `build/linux-release/VST3/Release/INFINUITAR Classic.vst3`.
`docker/linux.Dockerfile` reproduces the CI Linux job (Ubuntu 22.04: build, tests,
validator, pluginval, and an AddressSanitizer build); the commands are at the top of the
file.

| Preset | What it builds |
|--------|----------------|
| `macos-release` | Release, universal (arm64 + x86_64), VST3 + AU |
| `macos-dev` | Debug, arm64, AddressSanitizer + UBSan |
| `linux-release` | Release, GCC, x86_64 |
| `linux-asan` | Debug, GCC, AddressSanitizer + UBSan |

Each has a matching build and test preset. A `macos-dev` build also installs its
sanitizer-built Audio Unit, which a DAW can't load; rebuild `macos-release` before using
the AU.

## What changed from 2011

The DSP in `src/dsp/` is the 2011 code, kept as close to untouched as possible. It was
moved out of the VST 2.4 plug-in class into an SDK-free engine and wrapped as VST3 (and
AUv2 on macOS). The only other changes are 13 fixes for things that crashed, leaked,
blocked the audio thread or left a control doing nothing, such as Sustain, Release, Hold
and Bypass only working while the host happened to draw their values. Anything that merely
changes the sound was left alone.

- [`CHANGES-FROM-ORIGINAL.md`](CHANGES-FROM-ORIGINAL.md) lists every change, one row each.
- [`original/`](original/) holds the 2011 sources as they were. They don't build on their
  own: the SDK files they need are not redistributable.

## Known quirks

These are in the 2011 design and were kept on purpose. Details and measurements are in
[`docs/known-quirks.md`](docs/known-quirks.md).

- **Use 44.1 or 48 kHz.** Pitch detection is reliable there. At 96 or 192 kHz the
  4096-point window is too short for low notes, and detection is hit and miss. The plugin
  is stable at those rates (the 2011 version overran its buffer), but it may not trigger.
- **110 Hz (the open A string) at 48 kHz is not detected** in our tests on synthetic plucks:
  no voice starts. It is fine at 44.1 kHz. If a note seems to be ignored, play it again or
  slightly differently.
- **Octave fudge below 70 Hz.** A pitch under 70 Hz is doubled, even a genuine one.
- **Upper partials can fool the detector**, pulling the result up an octave or more.
- **The strongest-peak search compares a signed value against an absolute one.** Usually
  harmless.
- **30 voices.** When all are busy, a new note is silently dropped.
- **Whole seconds.** Sustain and Release are truncated to whole seconds.
- **Mono.** One input channel; both outputs carry the same signal.

## License & credits

MIT, © 2011, 2026 David Hyman. See [`LICENSE`](LICENSE).

- FFTReal by Laurent de Soras (WTFPL v2), vendored in `src/dsp/ffft/`.
- Built with the [Steinberg VST3 SDK](https://github.com/steinbergmedia/vst3sdk) (MIT) and
  [Apple's AudioUnitSDK](https://github.com/apple/AudioUnitSDK) (Apache-2.0), included as
  submodules in `extern/`. Their notices are in
  [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

VST is a registered trademark of Steinberg Media Technologies GmbH.

## Modern INFINUITAR

INFINUITAR Classic is where the modern INFINUITAR started. <!-- LINK: modern INFINUITAR URL -->

## Status

Archived. This is a historical release; no issues or PRs.
