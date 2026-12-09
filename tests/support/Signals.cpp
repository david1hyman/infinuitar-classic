/*
 *  Signals.cpp
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */
#include "Signals.h"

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

void append(std::vector<float>& dst, const std::vector<float>& src)
{
    dst.insert(dst.end(), src.begin(), src.end());
}
