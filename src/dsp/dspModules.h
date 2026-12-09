/*
 *  dspUnits.h
 *  INFINUITAR
 *
 *  Created by D Mac on 2/11/11.
 *  Copyright (c) 2011 David Hyman
 *  SPDX-License-Identifier: MIT
 *
 */

double	RMS(double *inBuffer, int bufferLength);

int		maxPeak(float *inBuffer, int bufferLength);

int		nextPeak(float *inBuffer, int maxPeakInd, int bufferLength);

int		findFirstPeak(float *inBuffer, int bufferLength);

void	autoCorrelation(double * inBuffer, double *aCorrVals, int inBufferLength);

void	fastAutoCorrelation(float* dftInArray, float* dftOutArray, float*dftAcorrArray, float* aCorrVals, int fftLen);

double	iirFilter4thOrd(double currentSamp, double* inBuffer, double* outBuffer, int coefArrayNum);