/*
 *  Signals.cpp
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */
#include "Signals.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {
const double kTwoPi = 6.28318530717958647692;
}

std::vector<float> pluck(double f0, double fs, double seconds, float amp)
{
    const std::size_t n = static_cast<std::size_t>(seconds * fs);
    std::vector<float> out(n, 0.0f);
    for (std::size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) / fs;
        double s = 0.0;
        for (int k = 1; k <= 6; ++k)
            s += (static_cast<double>(amp) / k) * std::sin(kTwoPi * f0 * k * t);
        out[i] = static_cast<float>(s * std::exp(-t / 1.0));
    }
    return out;
}

std::vector<float> silence(double fs, double seconds)
{
    return std::vector<float>(static_cast<std::size_t>(seconds * fs), 0.0f);
}

std::vector<float> whiteNoise(int n, float amp, std::uint32_t seed)
{
    std::vector<float> out(static_cast<std::size_t>(n > 0 ? n : 0));
    std::uint32_t state = seed;
    for (float& x : out)
    {
        state = state * 1664525u + 1013904223u;          // Numerical Recipes LCG
        const double u = (state >> 8) / 16777216.0;       // top 24 bits: [0, 1)
        x = static_cast<float>((2.0 * u - 1.0) * amp);
    }
    return out;
}

void append(std::vector<float>& dst, const std::vector<float>& src)
{
    dst.insert(dst.end(), src.begin(), src.end());
}

Out runEngine(classic::Engine& engine, const std::vector<float>& in, int block)
{
    Out out;
    out.L.assign(in.size(), 0.0f);
    out.R.assign(in.size(), 0.0f);
    for (std::size_t pos = 0; pos < in.size(); pos += static_cast<std::size_t>(block))
    {
        const int n = static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(block), in.size() - pos));
        engine.process(in.data() + pos, out.L.data() + pos, out.R.data() + pos, n);
    }
    return out;
}
