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

TEST_CASE("pitch: 2011 detector on guitar-string pluck", "[pitch]")
{
    // fs, f0, expected (0 = detector reports no pitch)
    struct Row { double fs, f0, expected; };
    const Row rows[] = {
        {44100, 82.41, 82.41},  {44100, 110.0, 110.0}, {44100, 146.83, 146.83},
        {44100, 196.0, 196.0},  {44100, 246.94, 246.94}, {44100, 329.63, 329.63},
        {48000, 82.41, 82.41},  {48000, 110.0, 110.0}, {48000, 146.83, 146.83},
        {48000, 196.0, 196.0},  {48000, 246.94, 246.94}, {48000, 329.63, 329.63},
    };
    for (const Row& r : rows) {
        DYNAMIC_SECTION("fs " << r.fs << " Hz, f0 " << r.f0 << " Hz") {
            const double got = detect(r.f0, r.fs);
            if (r.fs == 48000 && r.f0 == 110.0) {
                // QUIRK: 2011 detector reports no pitch (0 Hz) for 110 Hz at 48 kHz (see docs/known-quirks.md)
                REQUIRE(got == 0.0);
            } else {
                REQUIRE(got == Approx(r.expected).epsilon(0.03));
            }
        }
    }
}

TEST_CASE("pitch: high sample rates are stable (informational, no pitch asserted)", "[pitch][highrate]")
{
    // At 96/192 kHz the 4096-point window only covers ~43/21 ms, so low notes can be missed.
    // We only check that the result is finite and inside (0, Nyquist) or exactly 0.
    for (double fs : {96000.0, 192000.0})
        for (double f0 : {110.0, 329.63}) {
            const double got = detect(f0, fs);
            REQUIRE(std::isfinite(got));
            REQUIRE(got >= 0.0);
            REQUIRE(got < fs / 2);
        }
}
