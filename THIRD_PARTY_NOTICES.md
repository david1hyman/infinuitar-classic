# Third-party notices

INFINUITAR Classic is MIT-licensed (see `LICENSE`). It is built with, and its binaries
contain code from, the components below. Each keeps its own license.

VST is a registered trademark of Steinberg Media Technologies GmbH.

The VST Compatible logo files in `docs/assets/` (`VST_Compatible_Logo_Steinberg_with_TM*.png`) are
Steinberg's, copied unchanged from the VST3 SDK's `doc/artwork/` and used as its
`VST3_Usage_Guidelines.pdf` requires.

| Component | Version | License | Used for |
|-----------|---------|---------|----------|
| [Steinberg VST3 SDK](https://github.com/steinbergmedia/vst3sdk) | `v3.8.1_build_84` (`extern/vst3sdk`) | MIT | VST3 plug-in, AUv2 wrapper, validator |
| [Apple AudioUnitSDK](https://github.com/apple/AudioUnitSDK) | `AudioUnitSDK-1.4.0` (`extern/AudioUnitSDK`) | Apache-2.0 | Audio Unit (macOS only) |
| FFTReal, by Laurent de Soras | as used in 2011 (`src/dsp/ffft`) | WTFPL v2 | FFT in the pitch detector |
| [Catch2](https://github.com/catchorg/Catch2) | v3 (fetched at build time) | BSL-1.0 | Unit tests only; not in the plug-in binaries |

The Audio Unit is built from the SDK's `public.sdk/source/vst/auwrapper/auwrapper.mm` with one
change, made at build time by `src/plugin/CMakeLists.txt`: it reports that there is no custom
Cocoa view. The submodule itself is unmodified.

## Steinberg VST3 SDK (MIT)

```
MIT License

Copyright (c) 2026, Steinberg Media Technologies GmbH

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Apple AudioUnitSDK (Apache-2.0)

Copyright © 2000-2025 Apple Inc. All rights reserved. Licensed under the Apache License,
Version 2.0. The full text is in `extern/AudioUnitSDK/LICENSE.txt` (in the plug-in bundles:
`Contents/Resources/AudioUnitSDK-LICENSE.txt`) and at
<https://www.apache.org/licenses/LICENSE-2.0>.

## FFTReal (WTFPL v2)

By Laurent de Soras. "This program is free software. It comes without any warranty, to
the extent permitted by applicable law. You can redistribute it and/or modify it under
the terms of the Do What The Fuck You Want To Public License, Version 2, as published by
Sam Hocevar." See <http://www.wtfpl.net/about/>.

## Catch2 (BSL-1.0)

Used only to build and run the unit tests; no Catch2 code is in the plug-in. Boost
Software License 1.0: <https://www.boost.org/LICENSE_1_0.txt>.
