/*
 *  ShimmerClass.cpp
 *  INFINUITAR
 *
 *  Created by D Mac on 2/15/11.
 *  Copyright (c) 2011 David Hyman
 *  SPDX-License-Identifier: MIT
 *
 */
#ifndef __ShimmerClass__
#include "ShimmerClass.h"
#endif
#include <cstdlib>
#include <dspModules.h>

ShimmerClass::ShimmerClass()
{
	reset(2463534242u);
}

void ShimmerClass::reset(uint32_t seed)
{
	//inits
	shimmerInBuffer.fill(0.0);
	shimmerOutBuffer.fill(0.0);
	shimmerValue = 0.0;
	rngState = (seed != 0) ? seed : 2463534242u;	// xorshift32 must not start at zero
}

double ShimmerClass::createShimmerValue(void)
{
	// xorshift32: real-time safe, unlike rand()
	rngState ^= rngState << 13;
	rngState ^= rngState >> 17;
	rngState ^= rngState << 5;
	double doubleRand = ((double)rngState / 4294967296.0) - .5;	// [-0.5, 0.5)
	shimmerValue =  iirFilter4thOrd(doubleRand, shimmerInBuffer.data(), shimmerOutBuffer.data(), 2);
	return shimmerValue;	
}
