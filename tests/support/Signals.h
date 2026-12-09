/*
 *  Signals.h
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */
#ifndef CLASSIC_TESTS_SIGNALS_H
#define CLASSIC_TESTS_SIGNALS_H

#include <cstdint>
#include <vector>

#include "Engine.h"

// Test signal helpers shared by the Catch2 tests.

// Sum of harmonics k = 1..6 of f0 at amp/k, decaying as exp(-t/1.0).
std::vector<float> pluck(double f0, double fs, double seconds, float amp = 0.5f);

std::vector<float> silence(double fs, double seconds);

// n samples of white noise, uniform in [-amp, amp). The same seed gives the same samples on
// every platform (a 32-bit LCG, not <random>, whose distributions differ between libraries).
std::vector<float> whiteNoise(int n, float amp, std::uint32_t seed);

void append(std::vector<float>& dst, const std::vector<float>& src);

// Runs `in` through the engine in blocks of `block` samples; returns both output channels.
struct Out { std::vector<float> L, R; };
Out runEngine(classic::Engine& engine, const std::vector<float>& in, int block = 256);

#endif
