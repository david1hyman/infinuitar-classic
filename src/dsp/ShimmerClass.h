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
#include "dspModules.h"

class ShimmerClass
{
public:
	ShimmerClass();
	void reset(uint32_t seed);
	// Redesigns the 22 Hz low-pass for fs (only when fs changes; no allocation). 2011's MATLAB
	// coefficients were for 44.1 kHz, so at 96 kHz the shimmer moved about twice as fast.
	void setSampleRate(double fs);
	double createShimmerValue(void);

protected:
	Filter4 lowpass;
	double designedFs;
	double noiseGain;	// sqrt(fs / 44100): keeps the filtered noise as loud as at 44.1 kHz
	double shimmerValue;
	uint32_t rngState;	// xorshift32 state, never zero
};

#endif

