/*
 *  Signals.h
 *  INFINUITAR Classic
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */
#ifndef CLASSIC_TESTS_SIGNALS_H
#define CLASSIC_TESTS_SIGNALS_H

#include <vector>

// Test signal helpers shared by the Catch2 tests.

// Sum of harmonics k = 1..6 of f0 at amp/k, decaying as exp(-t/1.0).
std::vector<float> pluck(double f0, double fs, double seconds, float amp = 0.5f);

std::vector<float> silence(double fs, double seconds);

void append(std::vector<float>& dst, const std::vector<float>& src);

#endif
