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
#include <dspModules.h>
#include <math.h>

ShimmerClass::ShimmerClass()
{
	designedFs = 0.0;
	noiseGain = 1.0;
	setSampleRate(44100.0);
	reset(2463534242u);
}

void ShimmerClass::setSampleRate(double fs)
{
	if (fs == designedFs || !(fs > 0.0))
		return;
	designedFs = fs;
	lowpass = butterLowpass4(kShimmerLowpassHz, fs);
	// Low-passed white noise has power proportional to cutoff / fs. Scaling the noise by
	// sqrt(fs / 44100) keeps the shimmer's depth what it was at 44.1 kHz.
	noiseGain = sqrt(fs / 44100.0);
}

void ShimmerClass::reset(uint32_t seed)
{
	//inits
	lowpass.clear();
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
	shimmerValue =  lowpass.process(doubleRand * noiseGain);	// was iirFilter4thOrd(..., 2), 44.1 kHz only
	return shimmerValue;	
}
