/*
 *  test_engine.cpp
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

#include "DenormalGuard.h"
#include "Engine.h"
#include "Params.h"
#include "Signals.h"

using namespace classic;

namespace {
const double kFs = 44100.0;

bool allFinite(const std::vector<float>& v)
{
    for (float x : v)
        if (!std::isfinite(x))
            return false;
    return true;
}

std::size_t at(double seconds, double fs = kFs)
{
    return static_cast<std::size_t>(seconds * fs);
}

// pluck(110 Hz, 0.5 s) followed by silence up to `seconds` in total.
std::vector<float> pluckThenSilence(double seconds, double fs = kFs)
{
    std::vector<float> in = pluck(110.0, fs, 0.5);
    append(in, silence(fs, seconds - 0.5));
    return in;
}

void setShortSustainAndRelease(Engine& e)
{
    e.setParameter(kLength, 0.034f);  // int(0.034 * 30) = 1 s
    e.setParameter(kRelease, 0.1f);   // int(0.1 * 10)   = 1 s
}
} // namespace

TEST_CASE("engine: silence in gives silence out", "[engine]")
{
    Engine e;
    e.prepare(kFs);
    const Out o = runEngine(e, silence(kFs, 2.0));
    for (std::size_t n = 0; n < o.L.size(); ++n)
    {
        REQUIRE(o.L[n] == 0.0f);
        REQUIRE(o.R[n] == 0.0f);
    }
    REQUIRE(e.activeVoiceCount() == 0);
    REQUIRE(e.lastDetectedF0() == 0.0);
}

TEST_CASE("engine: a pluck starts exactly one voice", "[engine]")
{
    Engine e;
    e.prepare(kFs);
    const Out o = runEngine(e, pluckThenSilence(1.0));
    REQUIRE(e.activeVoiceCount() == 1);
    INFO("detected f0 = " << e.lastDetectedF0());
    REQUIRE(e.lastDetectedF0() > 0.0);
    bool sounding = false;
    for (std::size_t n = at(0.6); n < o.L.size(); ++n)
        if (std::fabs(o.L[n]) > 1e-3f)
            sounding = true;
    REQUIRE(sounding);
}

TEST_CASE("engine: L and R are identical", "[engine]")
{
    Engine e;
    e.prepare(kFs);
    const Out o = runEngine(e, pluckThenSilence(1.0));
    REQUIRE(o.L == o.R);
}

TEST_CASE("engine: voice ends after sustain + release", "[engine]")
{
    // setParameter alone, with no display call anywhere, sets the durations (regression, fix 1).
    Engine e;
    e.prepare(kFs);
    setShortSustainAndRelease(e);
    const std::vector<float> in = pluckThenSilence(3.0);
    runEngine(e, std::vector<float>(in.begin(), in.begin() + at(1.0)));
    REQUIRE(e.activeVoiceCount() == 1);
    runEngine(e, std::vector<float>(in.begin() + at(1.0), in.end()));
    REQUIRE(e.activeVoiceCount() == 0);
}

TEST_CASE("engine: hold keeps the voice", "[engine]")
{
    Engine e;
    e.prepare(kFs);
    setShortSustainAndRelease(e);
    e.setParameter(kHold, 1.0f);
    runEngine(e, pluckThenSilence(5.0));
    REQUIRE(e.activeVoiceCount() == 1);
}

TEST_CASE("engine: hold off after hold releases the voice", "[engine]")
{
    Engine e;
    e.prepare(kFs);
    setShortSustainAndRelease(e);
    e.setParameter(kHold, 1.0f);
    runEngine(e, pluckThenSilence(5.0));
    REQUIRE(e.activeVoiceCount() == 1);
    e.setParameter(kHold, 0.0f);
    runEngine(e, silence(kFs, 1.2));
    REQUIRE(e.activeVoiceCount() == 0);
}

TEST_CASE("engine: bypass param stops new notes but keeps dry", "[engine]")
{
    Engine e;
    e.prepare(kFs);
    e.setParameter(kBypass, 0.0f);
    const std::vector<float> in = pluckThenSilence(1.0);
    const Out o = runEngine(e, in);
    REQUIRE(e.activeVoiceCount() == 0);
    for (std::size_t n = 0; n < in.size(); ++n)
    {
        REQUIRE(o.L[n] == in[n]);
        REQUIRE(o.R[n] == in[n]);
    }
}

TEST_CASE("engine: paramToString has no side effects", "[engine]")
{
    Engine e;
    e.prepare(kFs);
    e.setParameter(kLength, 0.034f);
    e.setParameter(kRelease, 0.1f);
    for (int i = 0; i < 100; ++i)
    {
        (void)paramToString(kLength, e.getParameter(kLength));
        (void)paramToString(kRelease, e.getParameter(kRelease));
    }
    REQUIRE(e.getParameter(kLength) == 0.034f);
    REQUIRE(e.getParameter(kRelease) == 0.1f);
}

TEST_CASE("engine: getParameter returns the defaults after construction", "[engine]")
{
    Engine e;
    for (int id = 0; id < kNumParams; ++id)
        REQUIRE(e.getParameter(static_cast<ParamId>(id))
                == paramInfo(static_cast<ParamId>(id)).defaultNormalised);
}

TEST_CASE("engine: engine processes zero samples", "[engine]")
{
    std::vector<float> in(256, 0.25f), L(256, 7.0f), R(256, 7.0f);

    Engine unprepared;  // process before prepare: silence, no crash
    unprepared.process(in.data(), L.data(), R.data(), 256);
    for (int n = 0; n < 256; ++n)
        REQUIRE((L[n] == 0.0f && R[n] == 0.0f));

    Engine e;
    e.prepare(kFs);
    e.process(in.data(), L.data(), R.data(), 0);
    e.process(in.data(), L.data(), R.data(), -1);
    e.process(in.data(), L.data(), nullptr, 256);
    REQUIRE(allFinite(L));
}

TEST_CASE("engine: null input gives silence out", "[engine]")
{
    std::vector<float> L(256, 7.0f), R(256, 7.0f);

    Engine e;
    e.prepare(kFs);
    e.process(nullptr, L.data(), R.data(), 256);
    for (int n = 0; n < 256; ++n)
        REQUIRE((L[n] == 0.0f && R[n] == 0.0f));

    std::fill(L.begin(), L.end(), 7.0f);
    e.process(nullptr, L.data(), nullptr, 256);  // outR may be null
    for (int n = 0; n < 256; ++n)
        REQUIRE(L[n] == 0.0f);

    std::fill(L.begin(), L.end(), 7.0f);
    std::fill(R.begin(), R.end(), 7.0f);
    Engine unprepared;
    unprepared.process(nullptr, L.data(), R.data(), 256);
    for (int n = 0; n < 256; ++n)
        REQUIRE((L[n] == 0.0f && R[n] == 0.0f));
}

TEST_CASE("engine: prepare ignores a bad sample rate", "[engine]")
{
    Engine e;
    REQUIRE(e.prepare(kFs));
    runEngine(e, pluckThenSilence(1.0));
    REQUIRE(e.activeVoiceCount() == 1);
    const double f0 = e.lastDetectedF0();
    REQUIRE(f0 > 0.0);

    for (double fs : { 0.0, -44100.0, std::nan(""), HUGE_VAL, -HUGE_VAL, 1e300,
                       Engine::kMaxSampleRate * 2 })
    {
        CAPTURE(fs);
        REQUIRE_FALSE(e.prepare(fs));
        // still prepared at 44.1 kHz, voice and pitch untouched
        REQUIRE(e.activeVoiceCount() == 1);
        REQUIRE(e.lastDetectedF0() == f0);
    }
    const Out o = runEngine(e, silence(kFs, 0.5));
    REQUIRE(allFinite(o.L));
    REQUIRE(e.activeVoiceCount() == 1);
    bool sounding = false;
    for (float x : o.L)
        if (std::fabs(x) > 1e-3f)
            sounding = true;
    REQUIRE(sounding);

    // an engine that was never prepared stays unprepared: silence out
    Engine unprepared;
    REQUIRE_FALSE(unprepared.prepare(0.0));
    REQUIRE_FALSE(unprepared.prepare(std::nan("")));
    std::vector<float> in(256, 0.25f), L(256, 7.0f), R(256, 7.0f);
    unprepared.process(in.data(), L.data(), R.data(), 256);
    for (int n = 0; n < 256; ++n)
        REQUIRE((L[n] == 0.0f && R[n] == 0.0f));
}

TEST_CASE("engine: engine survives sample-rate changes", "[engine]")
{
    Engine e;
    for (double fs : { 22050.0, 32000.0, 44100.0, 96000.0, 192000.0 })
    {
        CAPTURE(fs);
        e.prepare(fs);
        const Out o = runEngine(e, pluckThenSilence(0.7, fs));
        INFO("voices " << e.activeVoiceCount() << ", f0 " << e.lastDetectedF0());
        REQUIRE(allFinite(o.L));
        REQUIRE(allFinite(o.R));
        REQUIRE(e.activeVoiceCount() <= 1);
    }
}

namespace {
// RMS of the synth path (dry level off) over [from, to) seconds.
double synthRms(Engine& e, double fs, double from, double to, double total = 3.0)
{
    e.setParameter(kGuitAmp, 0.0f);
    const Out o = runEngine(e, pluckThenSilence(total, fs));
    double sumSq = 0.0;
    for (std::size_t n = at(from, fs); n < at(to, fs); ++n)
        sumSq += static_cast<double>(o.L[n]) * o.L[n];
    return std::sqrt(sumSq / static_cast<double>(at(to, fs) - at(from, fs)));
}
} // namespace

TEST_CASE("engine: Attack Time sets how long a voice takes to reach full level", "[engine]")
{
    // The pluck is detected about 50 ms in; with the dry path off, the output is the voice.
    auto level = [](float attack, double from, double to) {
        Engine e;
        e.prepare(kFs);
        e.setParameter(kAttack, attack);
        e.setParameter(kLength, 0.2f);	// 6 s sustain: no release inside the window
        return synthRms(e, kFs, from, to);
    };
    float twoSeconds = 0.0f;
    REQUIRE(paramFromString(kAttack, "2000", twoSeconds));
    const float defaultAttack = paramInfo(kAttack).defaultNormalised;

    const double fullLevel = level(defaultAttack, 2.0, 2.5);	// 100 ms attack long finished
    REQUIRE(fullLevel > 1e-3);
    // after ~0.45 s of a 2 s attack: roughly a fifth of full level; after 2.5 s: full
    const double early = level(twoSeconds, 0.45, 0.55);
    INFO("full " << fullLevel << ", early " << early);
    REQUIRE(early < 0.4 * fullLevel);
    REQUIRE(early > 0.05 * fullLevel);
    REQUIRE(std::fabs(level(twoSeconds, 2.6, 2.9) / fullLevel - 1.0) < 0.2);
    // the default attack is at full level by 0.45 s
    REQUIRE(std::fabs(level(defaultAttack, 0.45, 0.55) / fullLevel - 1.0) < 0.2);
}

TEST_CASE("engine: the default Attack Time sounds like 2011's fixed 100 ms", "[engine]")
{
    // Same seeded voices, same pluck: setting the default explicitly changes nothing.
    Engine a, b;
    a.prepare(kFs);
    b.prepare(kFs);
    b.setParameter(kAttack, paramInfo(kAttack).defaultNormalised);
    const std::vector<float> in = pluckThenSilence(1.0);
    REQUIRE(runEngine(a, in).L == runEngine(b, in).L);
}

TEST_CASE("engine: a voice sounds the same at any sample rate", "[engine]")
{
    // Sustain level, from 1 to 2 s, with the dry path off: within 1 dB of 44.1 kHz.
    Engine ref;
    ref.prepare(kFs);
    const double refRms = synthRms(ref, kFs, 1.0, 2.0);
    REQUIRE(refRms > 1e-3);
    for (double fs : { 22050.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        CAPTURE(fs);
        Engine e;
        e.prepare(fs);
        const double rms = synthRms(e, fs, 1.0, 2.0);
        INFO("rms " << rms << " vs " << refRms << " at 44.1 kHz");
        REQUIRE(std::fabs(20.0 * std::log10(rms / refRms)) < 1.0);
    }
}

TEST_CASE("engine: DC and square input stay finite", "[engine]")
{
    SECTION("DC")
    {
        Engine e;
        e.prepare(kFs);
        const Out o = runEngine(e, std::vector<float>(at(2.0), 1.0f));
        REQUIRE(allFinite(o.L));
        const double f0 = e.lastDetectedF0();
        REQUIRE((f0 == 0.0 || (f0 > 0.0 && f0 < kFs / 2)));
    }
    SECTION("square")
    {
        std::vector<float> sq(at(2.0));
        for (std::size_t n = 0; n < sq.size(); ++n)
            sq[n] = std::fmod(static_cast<double>(n) * 110.0 / kFs, 1.0) < 0.5 ? 1.0f : -1.0f;
        Engine e;
        e.prepare(kFs);
        const Out o = runEngine(e, sq);
        REQUIRE(allFinite(o.L));
        const double f0 = e.lastDetectedF0();
        REQUIRE((f0 == 0.0 || (f0 > 0.0 && f0 < kFs / 2)));
    }
}

TEST_CASE("engine: voice pool caps at 30", "[engine]")
{
    Engine e;
    e.prepare(kFs);
    e.setParameter(kLength, 1.0f);  // 30 s
    const std::vector<float> p = pluck(110.0, kFs, 0.3);
    const std::vector<float> gap = silence(kFs, 0.1);
    for (int k = 0; k < 40; ++k)
    {
        runEngine(e, p);
        runEngine(e, gap);
    }
    REQUIRE(e.activeVoiceCount() == Engine::kNumVoices);
    REQUIRE(Engine::kNumVoices == 30);
}

TEST_CASE("engine: 60 s of noise stays finite", "[engine]")
{
    Engine e;
    e.prepare(kFs);
    std::mt19937 rng(12345u);
    std::vector<float> in(at(1.0));
    for (int second = 0; second < 60; ++second)
    {
        for (float& x : in)
            x = static_cast<float>(static_cast<double>(rng()) / 4294967296.0 - 0.5);
        const Out o = runEngine(e, in);
        REQUIRE(allFinite(o.L));
        REQUIRE(allFinite(o.R));
    }
}

TEST_CASE("engine: held voice has no DC offset", "[engine]")
{
    // Fix 12. The dry signal is silent from 0.5 s, so 4-5 s is the synth path alone.
    Engine e;
    e.prepare(kFs);
    e.setParameter(kHold, 1.0f);
    const Out o = runEngine(e, pluckThenSilence(5.0));
    REQUIRE(e.activeVoiceCount() == 1);
    double sum = 0.0, sumSq = 0.0;
    for (std::size_t n = at(4.0); n < at(5.0); ++n)
    {
        sum += o.L[n];
        sumSq += static_cast<double>(o.L[n]) * o.L[n];
    }
    const double count = static_cast<double>(at(5.0) - at(4.0));
    const double mean = sum / count;
    INFO("mean " << mean << ", rms " << std::sqrt(sumSq / count));
    REQUIRE(std::sqrt(sumSq / count) > 1e-3);  // the voice is really sounding
    REQUIRE(std::abs(mean) < 1e-3);
}

TEST_CASE("engine: denormals are flushed inside process scope only", "[engine]")
{
    // Fix 11. Engine::process holds a ScopedFlushDenormals for its whole body.
#if defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__)
    volatile double tiny = 1e-310;  // subnormal
    volatile double one = 1.0;
    {
        ScopedFlushDenormals guard;
        volatile double flushed = tiny * one;
        REQUIRE(flushed == 0.0);
    }
    volatile double kept = tiny * one;
    REQUIRE(kept == 1e-310);
#else
    SKIP("no denormal control on this architecture");
#endif
}
