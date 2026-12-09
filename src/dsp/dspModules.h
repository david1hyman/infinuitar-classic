/*
 *  dspUnits.h
 *  INFINUITAR
 *
 *  Created by D Mac on 2/11/11.
 *  Copyright (c) 2011 David Hyman
 *  SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "ffft/FFTRealFixLen.h"

// One FFT object (4096 points), owned by the caller and reused across calls.
using ClassicFFT = ffft::FFTRealFixLen<12>;

double	RMS(double *inBuffer, int bufferLength);

int		maxPeak(float *inBuffer, int bufferLength);

int		nextPeak(float *inBuffer, int maxPeakInd, int bufferLength);

int		findFirstPeak(float *inBuffer, int bufferLength);

void	autoCorrelation(double * inBuffer, double *aCorrVals, int inBufferLength);

void	fastAutoCorrelation(ClassicFFT& fft, float* dftInArray, float* dftOutArray, float*dftAcorrArray, float* aCorrVals, int fftLen);

double	iirFilter4thOrd(double currentSamp, double* inBuffer, double* outBuffer, int coefArrayNum);