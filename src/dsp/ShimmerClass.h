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

class ShimmerClass
{
public:
	ShimmerClass();
	~ShimmerClass();
	double createShimmerValue(void);

protected:
	double* shimmerInBuffer;
	double* shimmerOutBuffer;
	double shimmerValue;
};

#endif

