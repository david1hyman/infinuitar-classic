/*
 *  AddSynthClass.h
 *  INFINUITAR
 *
 *  Created by D Mac on 2/13/11.
 *  Copyright (c) 2011 David Hyman
 *  SPDX-License-Identifier: MIT
 *
 */
#ifndef __AddSynthClass__
#define __AddSynthClass__
#include <ShimmerClass.h>
#include <array>

//#include <INFINUITAR.h>


class AddSynthClass
{
public:
	AddSynthClass();
	// attackSamples: the attack length, latched for this note (2026: was always fs/10, 100 ms).
	void	initInputs(double deltaPhi, double amplitudeScalar, double fs, double attackSamples);
	double	guitGenerator(int infinuitarCounter);
	
	void	setSustainLength(int infinuitarLen);
	int		getSustainLength(void);
	
	void	setHold(bool hold);
	bool	getHold(void);
	
	void	setReleaseLength(int release);
	int		getReleaseLength(void);
	int		releaseCount(void);
	void	reset(void);

	static constexpr int kNumPartials = 8;
		
protected:
	int length;
	int rTime;
	int susTime;
	int releaseCounter;
	int releaseDenom;
	
	
	bool freeze;
	bool isReleaseSet;
	bool canRelease;
	bool dontCheckRelease;
	double delta, ampScalar, doubleFs, asrScalar, attackTime;
	
	int numOfPartials;
	std::array<double, kNumPartials> addSin;
	std::array<double, kNumPartials> shimmerValue;
	std::array<double, kNumPartials> dPhi;
	std::array<double, kNumPartials> phi;
	std::array<double, kNumPartials> partialScalar;
	std::array<ShimmerClass, kNumPartials> addShimmer;
};

#endif
