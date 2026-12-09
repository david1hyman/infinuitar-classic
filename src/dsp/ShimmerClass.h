/*
 *  ShimmerClass.h
 *  INFINUITAR
 *
 *  Created by D Mac on 2/15/11.
 *  Copyright (c) 2011 David Hyman
 *  SPDX-License-Identifier: MIT
 *
 */
#ifndef __ShimmerClass__
#define __ShimmerClass__
#include <array>
#include <cstdint>

class ShimmerClass
{
public:
	ShimmerClass();
	void reset(uint32_t seed);
	double createShimmerValue(void);

protected:
	std::array<double, 10> shimmerInBuffer;
	std::array<double, 10> shimmerOutBuffer;
	double shimmerValue;
	uint32_t rngState;	// xorshift32 state, never zero
};

#endif

