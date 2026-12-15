/*
 *  dspUnits.cpp
 *  INFINUITAR
 *
 *  Created by D Mac on 2/11/11.
 *  Copyright (c) 2011 David Hyman
 *  SPDX-License-Identifier: MIT
 *
 */

#include "dspModules.h"
#include <math.h>
#include <complex>



double RMS(double *inBuffer, int bufferLength)
{
	double temp = 0;
	double doubleRmsWinLen = (double) bufferLength;
	for(int rmsInd = 0; rmsInd < bufferLength; rmsInd++)
		temp = temp + inBuffer[rmsInd] * inBuffer[rmsInd];//square and accumulate					
	double theRmsValue  = temp/doubleRmsWinLen;//take the mean
	theRmsValue  = sqrt(theRmsValue);//and the square root of the mean
	return theRmsValue;
}

int	maxPeak(float *inBuffer, int bufferLength)
{
	double previousTemp = 0;
	double temp = 0;
	int peakIndexTemp = 0;
	int peakIndex = 0;
	float foundPeak = 0;
	int i;
	for (i = 0; i < bufferLength; i++) 
	{
		previousTemp = fabs(temp);
		temp = fabs(inBuffer[i]);
		if (previousTemp > temp) 
		{
			peakIndexTemp = i - 1;
			foundPeak = previousTemp;
		}
		if (foundPeak > inBuffer[peakIndex]) 
		{
			peakIndex = peakIndexTemp;
		}
	}
	return peakIndex;
}

int	nextPeak(float *inBuffer, int maxPeakInd, int bufferLength)
{
	double previousTemp;
	double temp;
	int peakIndex = -1;//-1: no peak found
	int flipper;
	int i = 0;
	if (inBuffer[maxPeakInd] < 0) 
	{
		//is the max peak negative or positive
		flipper = -1;
	} else flipper = 1;
	for (i = maxPeakInd; i < bufferLength; i++) 
	{
		//search for a zero crossing
		temp = inBuffer[i];
		if (flipper * temp < 0) break;
	}
	for (; i < bufferLength; i++) 
	{
		//search for a value greater than .6
		temp = inBuffer[i];
		if (flipper * temp > 0.6) break;
	}
	for (; i < bufferLength; i++)
	{
		previousTemp = temp;
		temp = flipper * inBuffer[i];
		if(previousTemp > temp) 
		{
			//we have found our peak!!!
			//its index is the previous i
			peakIndex = i - 1;
			break;
		}
	}
	return peakIndex;	
}

int findFirstPeak(float *inBuffer, int bufferLength)
{
	double previousTemp;
	double temp;
	int peakIndex = -1;//-1: no peak found
	int i = 0;
	//start by looping through the autocorrelation values
	for(i = 0; i < bufferLength; i++)
	{	
		temp = inBuffer[i];
		//if the sign changes break and start looping again looking for value of .65(????)
		if(temp < 0) break;
	}
	for(; i < bufferLength; i++)
	{
		temp = inBuffer[i];
		if(temp > .35) break;
	}
	for(; i < bufferLength; i++)
	{
		previousTemp = temp;
		temp = inBuffer[i];
		if(previousTemp > temp) 
		{
			//we have found our peak!!!
			//its index is the previous i
			peakIndex = i - 1;
			break;
		}
	}
	return peakIndex;
	
}


void autoCorrelation(double * inBuffer, double *aCorrVals, int inBufferLength)
{
	for (int i = 0; i < inBufferLength; i++)//loop through every sample of the aCorr buffer
	{
		double temp = 0;//reset the start value for each sample frame to 0
		for (int j = 0; j < inBufferLength-i; j++)//loop through every remaining sample
		{
			temp += inBuffer[j] * inBuffer[j+i];//accumulate the aCorr values
		}
		aCorrVals[i] = temp;
	}
}

void fastAutoCorrelation(ClassicFFT& fft_object, float* dftInArray, float* dftOutArray, float*dftAcorrArray, float* aCorrVals, int fftLen)
{
	int fftLenHalf = fftLen/2;
	int i;
	
	//calculate fft
	fft_object.do_fft (dftOutArray, dftInArray);
	
	// dot multiply the dft values
	//(a + jb) * (a - jb) = a^2 + b^2: the power spectrum, which is real
	//first the DC and fs/2 values
	dftAcorrArray[0] = dftOutArray[0] * dftOutArray[0];
	dftAcorrArray[fftLenHalf] = dftOutArray[fftLenHalf] * dftOutArray[fftLenHalf];
	//now bins 1 through fftLen/2; a^2 + b^2
	for (i = 1; i < fftLenHalf; i++)
		dftAcorrArray[i] = pow(dftOutArray[i],2) + pow(dftOutArray[fftLenHalf + i], 2);
	//now bins fftLen/2+1 through fftLen: the imaginary parts, all zero.
	//2026: 2011 put 2ab here, (a + jb) * (a + jb) instead of times the conjugate. That added a
	//component that depended on where the 50 ms window happened to start in the waveform, so the
	//peak picker missed notes at some sample rates (110 Hz at 48 kHz; most low notes at 96 kHz).
	for (i = 1; i < fftLenHalf; i++)
		dftAcorrArray[fftLenHalf + i] =  0;
	
	//inverse fft
	fft_object.do_ifft (dftAcorrArray, aCorrVals);
}

double iirFilter4thOrd(double currentSamp, double* inBuffer, double* outBuffer, int coefArrayNum)
{
	//declare variables for filter coefficients and for the output
	double a2, a3, a4, a5, b1, b2, b3, b4, b5;
	double xFiltered;
	
	if(coefArrayNum == 1)
	{
		/*===================================================================
		 Bandpass filter : 2nd order Butterworth : 55-2205 Hz
		 MATLAB Function [b a] = butter(2, [.0025 .1])
		 ===================================================================*/
		a2 = -3.567334806122046;
		a3 =  4.784054790093675;
		a4 = -2.865221266792221;
		a5 =  0.648506259767516;
		b1 =  0.019182772074501;
		b2 =  0.0;
		b3 = -0.038365544149002;
		b4 =  0.0;
		b5 =  0.019182772074501;
	}
	if(coefArrayNum == 2)
	{
		/*===================================================================
		 Lowpass filter : 4th order Butterworth : 22HZ
		 MATLAB Function [b a] = butter(4, .001)
		 ===================================================================*/
		a2 = -3.991790624414473;
		a3 =  5.975405553386736;
		a4 = -3.975439152644421;
		a5 =  0.991824223769169;
		b1 =  0.0000000000060632124321280;
		b2 =  0.0000000000242528497285122;
		b3 =  0.0000000000363792745927682;
		b4 =  0.0000000000242528497285122;
		b5 =  0.0000000000060632124321280;
		
	}
	
	if(coefArrayNum == 3)
	{
		/*===================================================================
		 Lowpass filter : 4th order Butterworth : 2205HZ
		 MATLAB Function [b a] = butter(4, .1)
		 ===================================================================*/
		a2 = -3.180638548874721;
		a3 =  3.861194348994217;
		a4 = -2.112155355110971;
		a5 =  0.438265142261981;
		b1 =  0.000416599204407;
		b2 =  0.001666396817626;
		b3 =  0.002499595226439;
		b4 =  0.001666396817626;
		b5 =  0.000416599204407;
		
	}
	
	//do the calculation
	xFiltered = (b1 * currentSamp) + (b2 * inBuffer[0])  + (b3 * inBuffer[1])  + (b4 * inBuffer[2])  + (b5 * inBuffer[3]) 
								   - (a2 * outBuffer[0]) - (a3 * outBuffer[1]) - (a4 * outBuffer[2]) - (a5 * outBuffer[3]);
	
	//shift the filter buffers
	for(int j = 3; j >= 0; j--)
	{
		inBuffer[j+1]  = inBuffer[j];
		outBuffer[j+1] = outBuffer[j];
	}
	inBuffer[0]  = currentSamp;
	outBuffer[0] = xFiltered;
	

	return xFiltered;
}

/*===================================================================
 Sample-rate-aware filter design (2026). Bilinear transform with
 pre-warped corners, as MATLAB's butter() does.
 ===================================================================*/

namespace {

using cplx = std::complex<double>;

// One biquad from a conjugate pole pair p (s-plane, rad/s) and the zero placement: lowpass puts
// both zeros at z = -1; bandpass puts one at z = 1 and one at z = -1. Gain is set later.
Biquad biquadFromPole(cplx p, double fs, bool bandpass)
{
	const double k = 2.0 * fs;
	const cplx z = (k + p) / (k - p);		// bilinear transform of the pole
	Biquad q;
	q.a1 = -2.0 * z.real();
	q.a2 = std::norm(z);
	if (bandpass) { q.b0 = 1.0; q.b1 = 0.0;	q.b2 = -1.0; }
	else          { q.b0 = 1.0; q.b1 = 2.0;	q.b2 = 1.0; }
	return q;
}

cplx response(const Filter4& f, double w)	// at digital frequency w (rad/sample)
{
	const cplx zi = std::exp(cplx(0.0, -w));
	cplx h = 1.0;
	for (const Biquad& q : f.s)
		h *= (q.b0 + q.b1 * zi + q.b2 * zi * zi) / (1.0 + q.a1 * zi + q.a2 * zi * zi);
	return h;
}

void scaleTo(Filter4& f, double w, double gain)
{
	const double g = gain / std::abs(response(f, w));
	f.s[0].b0 *= g;	f.s[0].b1 *= g;	f.s[0].b2 *= g;
}

double prewarp(double f, double fs) { return 2.0 * fs * tan(M_PI * f / fs); }

} // namespace

Filter4 butterLowpass4(double fc, double fs)
{
	const double wc = prewarp(fc, fs);
	Filter4 f;
	for (int k = 0; k < 2; k++)
	{
		// analog Butterworth poles: wc * exp(j*pi*(2k + 5)/8) for the upper half-plane pair
		const double theta = M_PI * (2.0 * k + 5.0) / 8.0;
		f.s[k] = biquadFromPole(wc * std::exp(cplx(0.0, theta)), fs, false);
	}
	scaleTo(f, 0.0, 1.0);	// unity gain at DC
	return f;
}

Filter4 butterBandpass4(double f1, double f2, double fs)
{
	const double w1 = prewarp(f1, fs), w2 = prewarp(f2, fs);
	const double bw = w2 - w1, w0sq = w1 * w2;
	// 2nd-order Butterworth prototype pole (upper half-plane); its conjugate gives the conjugates.
	const cplx proto = std::exp(cplx(0.0, 3.0 * M_PI / 4.0));
	// lowpass -> bandpass: s^2 - proto*bw*s + w0^2 = 0 gives two poles from one prototype pole
	const cplx d = std::sqrt(proto * proto * bw * bw - 4.0 * w0sq);
	const cplx pa = (proto * bw + d) / 2.0, pb = (proto * bw - d) / 2.0;
	Filter4 f;
	f.s[0] = biquadFromPole(pa, fs, true);
	f.s[1] = biquadFromPole(pb, fs, true);
	// unity gain at the centre frequency, as for an analog Butterworth band-pass
	scaleTo(f, 2.0 * atan(sqrt(w0sq) / (2.0 * fs)), 1.0);
	return f;
}
