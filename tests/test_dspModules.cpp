/*
 *  test_dspModules.cpp
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "Signals.h"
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
            if (!std::isfinite(y)) finite = false;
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
    ClassicFFT fft(N);
    fastAutoCorrelation(fft, in.data(), spec.data(), acorrSpec.data(), fastVals.data(), N);

    // 2026: a true power spectrum, so for lags where the 4096-point FFT doesn't wrap the result
    // is the autocorrelation itself (2011's 2ab term made it only peak in the same place).
    for (int lag = 0; lag < N - L; lag += 37)
    {
        CAPTURE(lag);
        REQUIRE_THAT(fastVals[lag] / fastVals[0], WithinAbs(naiveVals[lag] / naiveVals[0], 1e-4));
    }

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

TEST_CASE("dspModules: peak pickers on seeded noise", "[dspModules]")
{
    const int N = 4096;
    // A clear peak, written over the noise: rises to 1.0 at `top`, then falls.
    const float bump[] = { 0.5f, 0.7f, 0.8f, 0.9f, 1.0f, 0.9f, 0.8f, 0.7f, 0.5f };
    const int bumpTop = 4;
    auto withBump = [&](std::vector<float> buf, int top) {
        for (int k = 0; k < 9; ++k) buf[top - bumpTop + k] = bump[k];
        return buf;
    };

    for (std::uint32_t seed : { 1u, 2u, 3u, 0x1BADB002u })
    {
        CAPTURE(seed);
        // Noise stays inside +-0.3: below both pickers' thresholds (0.35 and 0.6).
        const std::vector<float> noise = whiteNoise(N, 0.3f, seed);
        REQUIRE(*std::max_element(noise.begin(), noise.end()) < 0.3f);
        REQUIRE(*std::min_element(noise.begin(), noise.end()) >= -0.3f);

        // No peak: noise alone never reaches the threshold.
        std::vector<float> buf = noise;
        REQUIRE(findFirstPeak(buf.data(), N) == -1);
        REQUIRE(nextPeak(buf.data(), 0, N) == -1);

        // One clear peak: maxPeak and findFirstPeak find its top.
        buf = withBump(noise, 2500);
        REQUIRE(maxPeak(buf.data(), N) == 2500);
        REQUIRE(findFirstPeak(buf.data(), N) == 2500);

        // Two peaks: nextPeak, started at the first, finds the second.
        buf = withBump(withBump(noise, 1000), 3000);
        REQUIRE(nextPeak(buf.data(), 1000, N) == 3000);
        REQUIRE(findFirstPeak(buf.data(), N) == 1000);
    }
}

TEST_CASE("dspModules: fastAutoCorrelation reuses one FFT object", "[dspModules]")
{
    const int N = 4096;
    std::vector<float> in(N, 0.0f), spec(N), acorr(N), outA(N), outB(N);
    for (int n = 0; n < 1000; ++n) in[n] = (float)std::sin(2.0 * kPi * 220.0 * n / 44100.0);
    ClassicFFT fft(N);
    fastAutoCorrelation(fft, in.data(), spec.data(), acorr.data(), outA.data(), N);
    fastAutoCorrelation(fft, in.data(), spec.data(), acorr.data(), outB.data(), N);
    REQUIRE(outA == outB);
}

namespace {
// Multiplies the two biquads out into one 4th-order filter: b[0..4], a[0..4] with a[0] = 1.
void expand(const Filter4& f, double b[5], double a[5])
{
    const Biquad& p = f.s[0];
    const Biquad& q = f.s[1];
    const double pb[3] = { p.b0, p.b1, p.b2 }, pa[3] = { 1.0, p.a1, p.a2 };
    const double qb[3] = { q.b0, q.b1, q.b2 }, qa[3] = { 1.0, q.a1, q.a2 };
    for (int k = 0; k < 5; ++k) { b[k] = 0.0; a[k] = 0.0; }
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
        {
            b[i + j] += pb[i] * qb[j];
            a[i + j] += pa[i] * qa[j];
        }
}

double gainAt(const Filter4& f, double hz, double fs)
{
    // magnitude of a long sine's steady state, measured over its last second
    Filter4 g = f;
    g.clear();
    const int n = (int)(fs * 4.0);
    double peak = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double y = g.process(std::sin(2.0 * kPi * hz * i / fs));
        if (i > n - (int)fs)
            peak = std::fmax(peak, std::fabs(y));
    }
    return peak;
}
} // namespace

TEST_CASE("dspModules: designed filters at 44.1 kHz are 2011's MATLAB filters", "[dspModules]")
{
    // The coefficients iirFilter4thOrd hard-codes (MATLAB butter, 44.1 kHz).
    struct Ref { const char* name; Filter4 f; double b[5]; double a[5]; };
    const Ref refs[] = {
        { "band-pass 55-2205 Hz", butterBandpass4(kInputBandLowHz, kInputBandHighHz, 44100.0),
          { 0.019182772074501, 0.0, -0.038365544149002, 0.0, 0.019182772074501 },
          { 1.0, -3.567334806122046, 4.784054790093675, -2.865221266792221, 0.648506259767516 } },
        { "low-pass 22 Hz", butterLowpass4(kShimmerLowpassHz, 44100.0),
          { 0.0000000000060632124321280, 0.0000000000242528497285122, 0.0000000000363792745927682,
            0.0000000000242528497285122, 0.0000000000060632124321280 },
          { 1.0, -3.991790624414473, 5.975405553386736, -3.975439152644421, 0.991824223769169 } },
    };
    for (const Ref& r : refs)
    {
        CAPTURE(r.name);
        double b[5], a[5];
        expand(r.f, b, a);
        for (int k = 0; k < 5; ++k)
        {
            CAPTURE(k, a[k], r.a[k], b[k], r.b[k]);
            REQUIRE_THAT(a[k], WithinAbs(r.a[k], 1e-9));
            // numerators to 1e-4 relative (0.001 dB of gain): MATLAB's own 22 Hz numerator is
            // only good to about 1e-5, the precision problem the two biquads avoid
            REQUIRE_THAT(b[k], WithinAbs(r.b[k], 1e-4 * std::fabs(r.b[0]) + 1e-20));
        }
    }
}

TEST_CASE("dspModules: designed filters keep their corners at any sample rate", "[dspModules]")
{
    const double minus3dB = std::sqrt(0.5);
    for (double fs : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        CAPTURE(fs);
        const Filter4 bp = butterBandpass4(kInputBandLowHz, kInputBandHighHz, fs);
        REQUIRE_THAT(gainAt(bp, std::sqrt(kInputBandLowHz * kInputBandHighHz), fs), WithinAbs(1.0, 0.01));
        REQUIRE_THAT(gainAt(bp, kInputBandLowHz, fs), WithinAbs(minus3dB, 0.01));
        REQUIRE_THAT(gainAt(bp, kInputBandHighHz, fs), WithinAbs(minus3dB, 0.01));
        REQUIRE(gainAt(bp, std::min(10000.0, fs * 0.4), fs) < 0.25);	// two octaves up and more

        const Filter4 lp = butterLowpass4(kShimmerLowpassHz, fs);
        REQUIRE_THAT(gainAt(lp, 2.0, fs), WithinAbs(1.0, 0.01));
        REQUIRE_THAT(gainAt(lp, kShimmerLowpassHz, fs), WithinAbs(minus3dB, 0.01));
        REQUIRE(gainAt(lp, 200.0, fs) < 1e-3);
    }
}

TEST_CASE("dspModules: the 22 Hz low-pass is stable at the highest sample rate", "[dspModules]")
{
    // Its poles sit closest to z = 1 here; two biquads keep it accurate.
    Filter4 lp = butterLowpass4(kShimmerLowpassHz, 1536000.0);
    double y = 0.0, sum = 0.0;
    for (int n = 0; n < 1536000 * 2; ++n)
    {
        y = lp.process(n == 0 ? 1.0 : 0.0);
        REQUIRE(std::isfinite(y));
        sum += y;
    }
    REQUIRE(std::fabs(y) < 1e-9);			// the impulse response has died away
    REQUIRE_THAT(sum, WithinAbs(1.0, 1e-3));	// unity gain at DC
}
