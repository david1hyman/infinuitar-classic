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

#include "ffft/FFTReal.h"

// One FFT object, owned by the caller and reused across calls. 2011 used a fixed 4096-point
// FFTRealFixLen<12>; the length now follows the sample rate (Engine::prepare), so it is
// FFTReal, which takes its (power-of-two) length at construction.
using ClassicFFT = ffft::FFTReal<float>;

double	RMS(double *inBuffer, int bufferLength);

int		maxPeak(float *inBuffer, int bufferLength);

int		nextPeak(float *inBuffer, int maxPeakInd, int bufferLength);

int		findFirstPeak(float *inBuffer, int bufferLength);

void	autoCorrelation(double * inBuffer, double *aCorrVals, int inBufferLength);

void	fastAutoCorrelation(ClassicFFT& fft, float* dftInArray, float* dftOutArray, float*dftAcorrArray, float* aCorrVals, int fftLen);

// The 2011 filters, with their MATLAB coefficients for 44.1 kHz. Kept as the reference the
// sample-rate-aware designs below are tested against; the DSP no longer calls it.
double	iirFilter4thOrd(double currentSamp, double* inBuffer, double* outBuffer, int coefArrayNum);

// A 4th-order IIR filter as two cascaded biquads (transposed direct form II), designed for the
// actual sample rate. The same filters as 2011's MATLAB designs, which were only right at 44.1 kHz.
// Two biquads rather than one 4th-order section: at high sample rates the 22 Hz low-pass's poles
// sit so close to z = 1 that a single 4th-order section loses precision.
struct Biquad
{
	double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;	// a0 = 1
	double z1 = 0, z2 = 0;
	double process(double x)
	{
		const double y = b0 * x + z1;
		z1 = b1 * x - a1 * y + z2;
		z2 = b2 * x - a2 * y;
		return y;
	}
};

struct Filter4
{
	Biquad s[2];
	double process(double x) { return s[1].process(s[0].process(x)); }
	void clear() { for (Biquad& q : s) q.z1 = q.z2 = 0; }
};

// MATLAB butter(4, fc / (fs/2)): 4th-order Butterworth low-pass. Coefficients only; state is clear.
Filter4 butterLowpass4(double fc, double fs);

// MATLAB butter(2, [f1 f2] / (fs/2)): 4th-order Butterworth band-pass (2nd-order prototype).
Filter4 butterBandpass4(double f1, double f2, double fs);

// The 2011 filters' corner frequencies: MATLAB's normalised corners times 22050 Hz.
constexpr double kInputBandLowHz  = 0.0025 * 22050.0;	// 55.125 Hz, butter(2, [.0025 .1])
constexpr double kInputBandHighHz = 0.1 * 22050.0;		// 2205 Hz
constexpr double kShimmerLowpassHz = 0.001 * 22050.0;	// 22.05 Hz, butter(4, .001)