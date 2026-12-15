/*
 *  test_params.cpp
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>

#include "Params.h"

using namespace classic;

TEST_CASE("params: names and defaults match the 2011 plugin, plus Attack Time", "[params]")
{
    struct Row { ParamId id; const char* name; const char* units; float def; int steps; };
    const Row rows[] = {
        { kBypass,  "Bypass",        "",     1.0f, 1 },
        { kTrigger, "Trigger Level", "dB",   0.1f, 0 },
        { kAttack,  "Attack Time",   "ms",   0.540696f, 0 },
        { kLength,  "Sustain Time",  "secs", 0.3f, 0 },
        { kHold,    "Hold On/Off",   "",     0.0f, 1 },
        { kRelease, "Release Time",  "secs", 0.3f, 0 },
        { kGuitAmp, "Guitar Level",  "dB",   1.0f, 0 },
        { kVolume,  "Output Level",  "dB",   1.0f, 0 },
    };
    REQUIRE(kNumParams == 8);
    for (const Row& r : rows)
    {
        CAPTURE(r.name);
        const ParamInfo& info = paramInfo(r.id);
        REQUIRE(std::string(info.name) == r.name);
        REQUIRE(std::string(info.units) == r.units);
        REQUIRE(info.defaultNormalised == r.def);
        REQUIRE(info.stepCount == r.steps);
    }
}

TEST_CASE("params: display strings", "[params]")
{
    REQUIRE(paramToString(kLength, 0.3f) == "9");
    REQUIRE(paramToString(kRelease, 0.0f) == "1");
    REQUIRE(paramToString(kTrigger, 0.1f) == "-20.00");
    REQUIRE(paramToString(kTrigger, 0.9f) == "-3.10"); // clamped to 0.7
    REQUIRE(paramToString(kVolume, 0.0f) == "-oo");
    REQUIRE(paramToString(kBypass, 0.0f) == "Bypassed");
    REQUIRE(paramToString(kHold, 1.0f) == "hold");

    REQUIRE(paramToString(kBypass, 1.0f) == "Engaged");
    REQUIRE(paramToString(kHold, 0.0f) == "release");
    REQUIRE(paramToString(kGuitAmp, 1.0f) == "0.00");
    REQUIRE(paramToString(kLength, 1.0f) == "30");
    REQUIRE(paramToString(kRelease, 1.0f) == "10");

    // Attack Time: 1 ms to 5 s on a log scale; the default is 2011's fixed 100 ms
    REQUIRE(paramToString(kAttack, paramInfo(kAttack).defaultNormalised) == "100");
    REQUIRE(paramToString(kAttack, 0.0f) == "1");
    REQUIRE(paramToString(kAttack, 1.0f) == "5000");
    REQUIRE(paramToString(kAttack, 0.5f) == "71");
    REQUIRE(attackMilliseconds(paramInfo(kAttack).defaultNormalised) == 100);
}

TEST_CASE("params: attack milliseconds rise with the control", "[params]")
{
    int last = 0;
    for (int i = 0; i <= 1000; ++i)
    {
        const int ms = attackMilliseconds(static_cast<float>(i) / 1000.0f);
        CAPTURE(i, ms);
        REQUIRE(ms >= last);
        REQUIRE(ms >= 1);
        REQUIRE(ms <= kAttackMaxMs);
        last = ms;
    }
    REQUIRE(attackMilliseconds(std::nanf("")) == 1);
    REQUIRE(attackMilliseconds(-3.0f) == 1);
    REQUIRE(attackMilliseconds(7.0f) == kAttackMaxMs);
}

TEST_CASE("params: string round trip is stable", "[params]")
{
    for (int id = 0; id < kNumParams; ++id)
    {
        for (int i = 0; i <= 20; ++i)
        {
            const float v = static_cast<float>(i) / 20.0f;
            const std::string s = paramToString(static_cast<ParamId>(id), v);
            CAPTURE(id, v, s);
            float v2 = -1.0f;
            REQUIRE(paramFromString(static_cast<ParamId>(id), s, v2));
            REQUIRE(v2 >= 0.0f);
            REQUIRE(v2 <= 1.0f);
            REQUIRE(paramToString(static_cast<ParamId>(id), v2) == s);
        }
    }
}

TEST_CASE("params: unparseable text is rejected", "[params]")
{
    float v = 0.5f;
    for (int id = 0; id < kNumParams; ++id)
    {
        CAPTURE(id);
        REQUIRE_FALSE(paramFromString(static_cast<ParamId>(id), "", v));
        REQUIRE_FALSE(paramFromString(static_cast<ParamId>(id), "banana", v));
    }
    REQUIRE(v == 0.5f);
    REQUIRE(paramFromString(kVolume, "-oo", v));
    REQUIRE(v == 0.0f);
}

TEST_CASE("params: huge seconds text clamps without overflow", "[params]")
{
    // Host text far outside the range used to reach an int cast of floor(-1e300): UB.
    float v = -1.0f;
    REQUIRE(paramFromString(kLength, "-1e300", v));
    REQUIRE(v == 0.0f);
    REQUIRE(paramToString(kLength, v) == "0");

    v = -1.0f;
    REQUIRE(paramFromString(kRelease, "1e300", v));
    REQUIRE(v == 1.0f);
    REQUIRE(paramToString(kRelease, v) == "10");

    v = -1.0f;
    REQUIRE(paramFromString(kRelease, "-1e300", v));
    REQUIRE(v == 0.0f);
    v = -1.0f;
    REQUIRE(paramFromString(kLength, "1e300", v));
    REQUIRE(v == 1.0f);

    v = -1.0f;
    REQUIRE(paramFromString(kAttack, "1e300", v));
    REQUIRE(paramToString(kAttack, v) == "5000");
    v = -1.0f;
    REQUIRE(paramFromString(kAttack, "-1e300", v));
    REQUIRE(paramToString(kAttack, v) == "1");
}

TEST_CASE("params: every whole attack time can be typed and reads back", "[params]")
{
    for (int ms = 1; ms <= kAttackMaxMs; ++ms)
    {
        float v = -1.0f;
        const std::string text = std::to_string(ms);
        REQUIRE(paramFromString(kAttack, text, v));
        if (paramToString(kAttack, v) != text)
        {
            // only allowed where two whole ms values share one float step: never, in practice
            CAPTURE(ms, v);
            FAIL("attack " << ms << " ms reads back as " << paramToString(kAttack, v));
        }
    }
}

TEST_CASE("params: typed text may carry the parameter's unit", "[params]")
{
    struct Ok { ParamId id; const char* text; const char* shows; };
    const Ok accepted[] = {
        { kVolume,  "-6 dB",     "-6.00" },
        { kVolume,  "-6dB",      "-6.00" },
        { kVolume,  "  -6  db ", "-6.00" },
        { kGuitAmp, "-12 DB",    "-12.00" },
        { kTrigger, "-20 dB",    "-20.00" },
        { kVolume,  "-oo dB",    "-oo" },
        { kLength,  "5 s",       "5" },
        { kLength,  "5 secs",    "5" },
        { kLength,  "5sec",      "5" },
        { kLength,  "12 SECS",   "12" },
        { kRelease, "3 s",       "3" },
        { kRelease, " 7 secs ",  "7" },
        { kAttack,  "250",       "250" },
        { kAttack,  "250 ms",    "250" },
        { kAttack,  "250ms",     "250" },
        { kAttack,  " 1 MS ",    "1" },
        { kAttack,  "0.4",       "1" },
        { kAttack,  "99.6 ms",   "100" },
    };
    for (const Ok& c : accepted)
    {
        CAPTURE(c.id, c.text);
        float v = -1.0f;
        REQUIRE(paramFromString(c.id, c.text, v));
        REQUIRE(paramToString(c.id, v) == c.shows);
    }

    struct Bad { ParamId id; const char* text; };
    const Bad rejected[] = {
        { kVolume,  "abc" },
        { kVolume,  "5 xyz" },
        { kVolume,  "-6 secs" },
        { kVolume,  "-6 dB dB" },
        { kVolume,  "dB" },
        { kVolume,  "-oo xyz" },
        { kLength,  "5 xyz" },
        { kLength,  "5 dB" },
        { kLength,  "5 s s" },
        { kLength,  "s" },
        { kRelease, "abc" },
        { kRelease, "3 ms" },
        { kBypass,  "1 dB" },
        { kHold,    "hold secs" },
        { kAttack,  "5 s" },
        { kAttack,  "5 secs" },
        { kAttack,  "ms" },
        { kAttack,  "5 dB" },
    };
    for (const Bad& c : rejected)
    {
        CAPTURE(c.id, c.text);
        float v = 0.5f;
        REQUIRE_FALSE(paramFromString(c.id, c.text, v));
        REQUIRE(v == 0.5f);
    }
}
