/*
 *  test_params.cpp
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */

#include <catch2/catch_test_macros.hpp>

#include <string>

#include "Params.h"

using namespace classic;

TEST_CASE("params: names and defaults match the 2011 plugin", "[params]")
{
    struct Row { ParamId id; const char* name; const char* units; float def; int steps; };
    const Row rows[] = {
        { kBypass,  "Bypass",        "",     1.0f, 1 },
        { kTrigger, "Trigger Level", "dB",   0.1f, 0 },
        { kLength,  "Sustain Time",  "secs", 0.3f, 0 },
        { kHold,    "Hold On/Off",   "",     0.0f, 1 },
        { kRelease, "Release Time",  "secs", 0.3f, 0 },
        { kGuitAmp, "Guitar Level",  "dB",   1.0f, 0 },
        { kVolume,  "Output Level",  "dB",   1.0f, 0 },
    };
    REQUIRE(kNumParams == 7);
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
}
