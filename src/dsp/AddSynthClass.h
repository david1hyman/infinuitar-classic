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

//#include <INFINUITAR.h>


class AddSynthClass
{
public:
	AddSynthClass();
	~AddSynthClass();
	void	initInputs(double deltaPhi, double amplitudeScalar, double fs);
	double	guitGenerator(int infinuitarCounter);
	
	void	setSustainLength(int infinuitarLen);
	int		getSustainLength(void);
	
	void	setHold(bool hold);
	bool	getHold(void);
	
	void	setReleaseLength(int release);
	int		getReleaseLength(void);
	int		releaseCount(void);
		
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
	double delta, ampScalar, doubleFs, asrScalar;
	
	int numOfPartials;
	double* addSin;
	double* shimmerValue;
	double* dPhi;
	double* phi;
	double* partialScalar;
	double* filtInBuff;
	double* filtOutBuff;
	ShimmerClass* addShimmer;
};

#endif
