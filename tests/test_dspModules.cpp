/*
 *  test_dspModules.cpp
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "dspModules.h"

using Catch::Matchers::WithinAbs;

namespace {
const double kPi = 3.14159265358979323846;

// First local maximum of the correlation after lag 0 has fallen away.
int firstPeakLag(const double* v, int n)
{
    int i = 1;
    while (i < n - 1 && v[i] <= v[i - 1]) ++i; // descend, then
    while (i < n - 1 && v[i] < v[i + 1]) ++i;  // climb to the first top
    return i;
}

// The SDK builds with -ffast-math, which may fold std::isfinite to true; inspect the bits.
bool isFiniteBits(double d)
{
    std::uint64_t u;
    std::memcpy(&u, &d, sizeof u);
    return ((u >> 52) & 0x7FF) != 0x7FF;
}
} // namespace

TEST_CASE("dspModules: RMS of a unit sine is 1/sqrt2", "[dspModules]")
{
    std::vector<double> buf(4410);
    for (int n = 0; n < 4410; ++n)
        buf[n] = std::sin(2.0 * kPi * 100.0 * n / 44100.0);
    REQUIRE_THAT(RMS(buf.data(), 4410), WithinAbs(0.70711, 1e-3));
}

TEST_CASE("dspModules: IIR filters are stable", "[dspModules]")
{
    for (int coef = 1; coef <= 3; ++coef) {
        double in[5] = {0, 0, 0, 0, 0};
        double out[5] = {0, 0, 0, 0, 0};
        double maxTail = 0;
        bool finite = true;
        for (int n = 0; n < 200001; ++n) {
            double y = iirFilter4thOrd(n == 0 ? 1.0 : 0.0, in, out, coef);
            if (!isFiniteBits(y)) finite = false;
            if (n >= 200001 - 1000) maxTail = std::fmax(maxTail, std::fabs(y));
        }
        INFO("coefArrayNum " << coef);
        REQUIRE(finite);
        REQUIRE(maxTail < 1e-6);
    }
}

TEST_CASE("dspModules: fast autocorrelation peak lag matches naive", "[dspModules]")
{
    const int N = 4096, L = 2205;
    std::vector<float> in(N, 0.0f), spec(N), acorrSpec(N), fastVals(N);
    std::vector<double> naiveIn(L), naiveVals(L);
    for (int n = 0; n < L; ++n) {
        double ph = std::fmod(110.0 * n / 44100.0, 1.0);
        double s = 2.0 * ph - 1.0; // sawtooth
        in[n] = (float)s;
        naiveIn[n] = s;
    }
    autoCorrelation(naiveIn.data(), naiveVals.data(), L);
    ClassicFFT fft;
    fastAutoCorrelation(fft, in.data(), spec.data(), acorrSpec.data(), fastVals.data(), N);

    std::vector<double> fastD(fastVals.begin(), fastVals.end());
    int naiveLag = firstPeakLag(naiveVals.data(), L);
    int fastLag = firstPeakLag(fastD.data(), N);
    INFO("naiveLag " << naiveLag << " fastLag " << fastLag);
    REQUIRE(std::abs(fastLag - naiveLag) <= 1);
}

TEST_CASE("dspModules: peak pickers return -1 when there is no peak", "[dspModules]")
{
    std::vector<float> buf(4096);
    for (int i = 0; i < 4096; ++i) buf[i] = 1.0f - (float)i / 4095.0f;
    REQUIRE(nextPeak(buf.data(), 0, 4096) == -1);
    REQUIRE(findFirstPeak(buf.data(), 4096) == -1);
}

TEST_CASE("dspModules: fastAutoCorrelation reuses one FFT object", "[dspModules]")
{
    const int N = 4096;
    std::vector<float> in(N, 0.0f), spec(N), acorr(N), outA(N), outB(N);
    for (int n = 0; n < 1000; ++n) in[n] = (float)std::sin(2.0 * kPi * 220.0 * n / 44100.0);
    ClassicFFT fft;
    fastAutoCorrelation(fft, in.data(), spec.data(), acorr.data(), outA.data(), N);
    fastAutoCorrelation(fft, in.data(), spec.data(), acorr.data(), outB.data(), N);
    REQUIRE(outA == outB);
}
