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
	//inits
	shimmerInBuffer = new double[10];
	for(int i = 0; i < 10; i++)
		shimmerInBuffer[i] = 0.0;

	shimmerOutBuffer = new double[10];
	for(int i = 0; i < 10; i++)
		shimmerOutBuffer[i] = 0.0;
	
	shimmerValue = 0.0;	
}

ShimmerClass::~ShimmerClass() { }

double ShimmerClass::createShimmerValue(void)
{
	double doubleRand = ((double)rand() / RAND_MAX) - .5;
	shimmerValue =  iirFilter4thOrd(doubleRand, shimmerInBuffer, shimmerOutBuffer, 2);
	return shimmerValue;	
}

