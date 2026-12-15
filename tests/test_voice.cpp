/*
 *  test_voice.cpp
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <vector>

#include "AddSynthClass.h"
#include "ShimmerClass.h"

namespace {
const double kPi = 3.14159265358979323846;
const double kFs = 48000.0;

void setUp(AddSynthClass& v, bool hold)
{
    v.initInputs(2.0 * kPi * 220.0 / kFs, 0.3, kFs, kFs / 10.0);	// 100 ms attack
    v.setSustainLength(1 * 48000);
    v.setReleaseLength(1 * 48000);
    v.setHold(hold);
}
} // namespace

TEST_CASE("voice: output is finite and nonzero during sustain", "[voice]")
{
    AddSynthClass v;
    setUp(v, false);
    double s = 0.0;
    for (int n = 0; n <= 24000; ++n)
        s = v.guitGenerator(n);
    REQUIRE(std::isfinite(s));
    REQUIRE(s != 0.0);
}

TEST_CASE("voice: releases to releaseCount()==0 after sustain + release", "[voice]")
{
    AddSynthClass v;
    setUp(v, false);
    int first = -1;
    for (int n = 0; n < 120000 && first < 0; ++n)
    {
        v.guitGenerator(n);
        if (v.releaseCount() == 0)
            first = n;
    }
    REQUIRE(first >= 96000 - 2);
    REQUIRE(first <= 96000 + 2);
}

TEST_CASE("voice: held voice does not release", "[voice]")
{
    AddSynthClass v;
    setUp(v, true);
    for (int n = 0; n <= 240000; ++n)
        v.guitGenerator(n);
    REQUIRE(v.releaseCount() > 0);
}

TEST_CASE("voice: initInputs twice does not leak or change partial count", "[voice]")
{
    // Leaks are caught by the Linux ASan job (LeakSanitizer); Apple clang has none.
    REQUIRE(AddSynthClass::kNumPartials == 8);
    AddSynthClass v;
    setUp(v, false);
    setUp(v, false);
    for (int n = 0; n < 1000; ++n)
        REQUIRE(std::isfinite(v.guitGenerator(n)));
    REQUIRE(AddSynthClass::kNumPartials == 8);
}

TEST_CASE("voice: first sample after initInputs is deterministic", "[voice]")
{
    // A voice that has already played, then re-initialised with the same inputs, must sound
    // exactly like a fresh one. Catches any state that initInputs forgets to zero.
    AddSynthClass fresh, reused;
    setUp(reused, false);
    for (int n = 0; n < 5000; ++n)
        reused.guitGenerator(n);
    setUp(reused, false);
    setUp(fresh, false);
    for (int n = 0; n < 1000; ++n)
        REQUIRE(reused.guitGenerator(n) == fresh.guitGenerator(n));
}

TEST_CASE("voice: the attack lasts attackSamples", "[voice]")
{
    // Peak level in a 5 ms window: the attack is a linear ramp, so it tracks n / attackSamples.
    auto peakAround = [](double attackSamples, int at) {
        AddSynthClass v;
        v.initInputs(2.0 * kPi * 220.0 / kFs, 0.3, kFs, attackSamples);
        v.setSustainLength(10 * 48000);
        v.setReleaseLength(1 * 48000);
        v.setHold(false);
        double peak = 0.0;
        for (int n = 0; n < at + 240; ++n)
        {
            const double s = v.guitGenerator(n);
            if (n >= at)
                peak = std::fmax(peak, std::fabs(s));
        }
        return peak;
    };
    const double full = peakAround(480.0, 48000);       // 10 ms attack, long finished
    REQUIRE(full > 0.0);
    // a 1 s attack is at about a quarter of full level at 0.25 s, and at full level after 1 s
    const double quarter = peakAround(48000.0, 12000);
    INFO("full " << full << ", quarter " << quarter);
    REQUIRE(quarter > 0.15 * full);
    REQUIRE(quarter < 0.35 * full);
    REQUIRE(std::fabs(peakAround(48000.0, 60000) - full) < 0.05 * full);
    // an attack shorter than a sample still starts from silence and does not divide by zero
    REQUIRE(std::isfinite(peakAround(0.0, 0)));
}

TEST_CASE("voice: shimmer level and speed do not depend on the sample rate", "[voice]")
{
    // 2011's 22 Hz low-pass had 44.1 kHz coefficients: at 192 kHz it sat near 96 Hz.
    struct Stats { double rms, crossingsPerSecond; };
    auto stats = [](double fs) {
        ShimmerClass s;
        s.setSampleRate(fs);
        s.reset(777u);
        const int n = (int)(fs * 20.0);
        double sumSq = 0.0, prev = 0.0;
        int crossings = 0;
        for (int i = 0; i < n; ++i)
        {
            const double x = s.createShimmerValue();
            if (i > 0 && (x < 0.0) != (prev < 0.0))
                ++crossings;
            sumSq += x * x;
            prev = x;
        }
        return Stats { std::sqrt(sumSq / n), crossings / 20.0 };
    };
    const Stats ref = stats(44100.0);
    for (double fs : { 22050.0, 48000.0, 96000.0, 192000.0 })
    {
        const Stats s = stats(fs);
        CAPTURE(fs, ref.rms, s.rms, ref.crossingsPerSecond, s.crossingsPerSecond);
        REQUIRE(std::fabs(s.rms / ref.rms - 1.0) < 0.15);
        REQUIRE(std::fabs(s.crossingsPerSecond / ref.crossingsPerSecond - 1.0) < 0.15);
    }
}

TEST_CASE("voice: shimmer is bounded and seeded", "[voice]")
{
    ShimmerClass a, b;
    a.reset(12345u);
    b.reset(12345u);
    for (int i = 0; i < 1000000; ++i)
    {
        const double x = a.createShimmerValue();
        REQUIRE(std::fabs(x) < 0.5);
        REQUIRE(x == b.createShimmerValue());
    }
}

TEST_CASE("voice: reset returns to the constructed state", "[voice]")
{
    AddSynthClass fresh, used;
    setUp(used, true);
    for (int n = 0; n < 5000; ++n)
        used.guitGenerator(n);
    used.reset();
    REQUIRE(used.getSustainLength() == fresh.getSustainLength());
    REQUIRE(used.getReleaseLength() == fresh.getReleaseLength());
    REQUIRE(used.getHold() == fresh.getHold());
    REQUIRE(used.releaseCount() == fresh.releaseCount());
}
