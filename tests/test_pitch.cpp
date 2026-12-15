/*
 *  test_pitch.cpp
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <cmath>
#include <vector>

#include "Engine.h"
#include "Signals.h"

using Catch::Approx;

namespace {
double detect(double f0, double fs)
{
    classic::Engine engine;
    engine.prepare(fs);
    runEngine(engine, pluck(f0, fs, 0.5));
    return engine.lastDetectedF0();
}
}

TEST_CASE("pitch: detector finds every open string at every sample rate", "[pitch]")
{
    // 2026: the FFT grows with the sample rate and uses a true power spectrum. Before, 110 Hz at
    // 48 kHz was never detected and 96/192 kHz missed most notes (see CHANGES-FROM-ORIGINAL.md).
    for (double fs : { 22050.0, 32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
        for (double f0 : { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 })
        {
            DYNAMIC_SECTION("fs " << fs << " Hz, f0 " << f0 << " Hz")
            {
                REQUIRE(detect(f0, fs) == Approx(f0).epsilon(0.01));
            }
        }
}

TEST_CASE("pitch: where the note starts does not change the result", "[pitch]")
{
    // The 2011 2ab term made detection depend on the waveform's phase at the window start.
    for (double fs : { 48000.0, 96000.0 })
        for (int offset = 0; offset < 12; ++offset)
        {
            CAPTURE(fs, offset);
            classic::Engine engine;
            engine.prepare(fs);
            std::vector<float> in = silence(fs, offset / fs);
            append(in, pluck(110.0, fs, 0.5));
            runEngine(engine, in);
            REQUIRE(engine.lastDetectedF0() == Approx(110.0).epsilon(0.01));
        }
}

TEST_CASE("pitch: the FFT covers 50 ms at every sample rate", "[pitch]")
{
    struct Row { double fs; int len; };
    for (const Row r : { Row { 22050, 4096 }, Row { 44100, 4096 }, Row { 48000, 4096 },
                         Row { 88200, 8192 }, Row { 96000, 8192 }, Row { 192000, 16384 } })
    {
        classic::Engine engine;
        REQUIRE(engine.fftLength() == 0);
        engine.prepare(r.fs);
        CAPTURE(r.fs);
        REQUIRE(engine.fftLength() == r.len);
        REQUIRE(engine.fftLength() >= (int)(r.fs / 20));
    }
}
