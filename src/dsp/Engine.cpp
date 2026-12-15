//-------------------------------------------------------------------------------------------------------
// INFINUITAR Classic
//
// Filename     : Engine.cpp
// Created by   : David Hyman
// Description  : Infinite Guitar Sustain. The DSP of INFINUITAR.cpp (2011): its constructor,
//                resume, setParameter and processReplacing, moved out of the VST 2.4 plug-in class.
//
// Copyright (c) 2011, 2026 David Hyman
// SPDX-License-Identifier: MIT
//-------------------------------------------------------------------------------------------------------

#include "Engine.h"

#include <math.h>
#include <algorithm>
#include <climits>
#include <cmath>

#include "DenormalGuard.h"

namespace classic {

//-----------------------------------------------------------------------------
Engine::Engine()
{
	// init some variables
	// (the sample rate is not known yet; prepare() sizes the buffers, fix 5)
	sampleRate = 0.0;
	size       = 0;
	dftWindowLen = 0;
	rmsWinLen = rmsPos = rmsSinceResum = 0;
	rmsSumSq = 0.0;
	attackSamples = 0.0;

	//initialize counters
	dftCounter			= 0;
	aCorrCounter		= 0;
	releaseCounter		= 0;

	//initialize flags
	isAboveRMSThresh		= false;
	fundamentalFound		= false;
	hold					= false;
	isBypassed				= false;

	//Amplitude modulation stuff
	depth          = .07;
	offset         = 1.0 - depth - .002;
	deltaAmpMod    = 0.0;	// set in prepare(): (2 * M_PI) * .8 / fs
	ampModPhi      = 0.0;
	deltaAmpModFM  = 0.0;	// set in prepare(): (2 * M_PI) * 1 / fs
	ampModFMPhi    = 0.0;
	ampMod         = 0.0;

	dcBlockR = dcBlockX1 = dcBlockY1 = 0.0;
	deltaPhi = amplitudeScalar = f0 = detectedF0 = 0.0;

	//initialize gui parameters: the 2011 program defaults
	//(its 16 identical "Init" programs are gone; host presets replace them)
	fBypass		= paramInfo(kBypass).defaultNormalised;
	fTrigger	= paramInfo(kTrigger).defaultNormalised;
	fAttack		= paramInfo(kAttack).defaultNormalised;
	fLength		= paramInfo(kLength).defaultNormalised;
	fHold		= paramInfo(kHold).defaultNormalised;
	fRelease	= paramInfo(kRelease).defaultNormalised;
	fGuitAmp	= paramInfo(kGuitAmp).defaultNormalised;
	fVolume		= paramInfo(kVolume).defaultNormalised;
	updateDerived();

	reset ();		// flush buffer
}

//-----------------------------------------------------------------------------
bool Engine::prepare(double newSampleRate)
{
	// a bad rate would make the (long) cast below undefined and every rate-derived value garbage
	if (!std::isfinite(newSampleRate) || newSampleRate <= 0.0 || newSampleRate > kMaxSampleRate)
		return false;

	// fix 5: 2011 read the sample rate once, in the constructor, before the host had set it
	sampleRate = newSampleRate;
	size       = (long)newSampleRate;

	// 2026: the FFT length follows the sample rate (see Engine.h)
	const int aCorrInLen = (int)newSampleRate / 20;
	int fftLen = kMinFftLen;
	while (fftLen < aCorrInLen)
		fftLen *= 2;
	if (!fft_object || dftWindowLen != fftLen)
		fft_object = std::make_unique<ClassicFFT>(fftLen);
	dftWindowLen = fftLen;

	// 2026: the input band-pass is designed for this sample rate (2011: MATLAB, 44.1 kHz only)
	inputBandpass = butterBandpass4(kInputBandLowHz, kInputBandHighHz, newSampleRate);

	//initialize buffers (fix 8: RAII containers, no new[] / delete[])
	rmsWinLen = std::max(1, (int)(newSampleRate / 100));	//this makes the window length around 10ms
	rmsBuffer.assign(std::max<long>(size/10, rmsWinLen), 0.0);
	windowArray.assign(dftWindowLen, 0.0);
	aCorrVals.assign(dftWindowLen, 0.0f);	// fix 5: was size/10, too short for the 4096-point IFFT below 40960 Hz
	dftInArray.assign(dftWindowLen, 0.0f);
	dftOutArray.assign(dftWindowLen, 0.0f);
	dftMagArray.assign(dftWindowLen, 0.0f);
	dftAcorrArray.assign(dftWindowLen, 0.0f);

	//Amplitude modulation stuff
	deltaAmpMod    = (2 * M_PI) * .8 / sampleRate;
	deltaAmpModFM  = (2 * M_PI) * 1/sampleRate;

	// fix 12: DC blocker pole, about 5 Hz
	dcBlockR = 1.0 - (2 * M_PI) * 5.0 / sampleRate;

	//Generate a hamming window

	for (int k = 0; k < dftWindowLen; k++)
	{
		windowArray[k] = 0.54 - 0.46 * (cos(2 * M_PI * (double)k / ((double)dftWindowLen - 1)));
	}

	updateDerived();	// sTime and rTime are in samples
	reset ();
	return true;
}

//------------------------------------------------------------------------
void Engine::reset()
{
	// was resume(). It memset the AddSynthClass array; now each voice resets itself (fix 4).
	std::fill(rmsBuffer.begin(), rmsBuffer.end(), 0.0);
	rmsPos = rmsSinceResum = 0;
	rmsSumSq = 0.0;
	inputBandpass.clear();
	std::fill(aCorrVals.begin(), aCorrVals.end(), 0.0f);
	std::fill(dftInArray.begin(), dftInArray.end(), 0.0f);
	std::fill(dftOutArray.begin(), dftOutArray.end(), 0.0f);
	std::fill(dftMagArray.begin(), dftMagArray.end(), 0.0f);
	std::fill(dftAcorrArray.begin(), dftAcorrArray.end(), 0.0f);
	voiceCounter.fill(false);
	infinuitarCnt.fill(0);
	for (AddSynthClass& voice : voiceArray)
		voice.reset();

	dftCounter			= 0;
	aCorrCounter		= 0;
	releaseCounter		= 0;
	isAboveRMSThresh	= false;
	fundamentalFound	= false;

	ampModPhi   = 0.0;
	ampModFMPhi = 0.0;
	ampMod      = 0.0;
	dcBlockX1   = 0.0;
	dcBlockY1   = 0.0;
	deltaPhi = amplitudeScalar = f0 = detectedF0 = 0.0;
}

//------------------------------------------------------------------------
void Engine::setParameter(ParamId index, float value)
{
	switch (index)
	{
		case kBypass	:	fBypass  = value;	break;
		case kTrigger	:	fTrigger = value;	break;
		case kAttack	:	fAttack  = value;	break;
		case kLength	:	fLength  = value;	break;
		case kHold		:	fHold    = value;	break;
		case kRelease	:	fRelease = value;	break;
		case kGuitAmp	:	fGuitAmp = value;	break;
		case kVolume	:	fVolume  = value;	break;
		default			:	return;
	}
	updateDerived();
}

//------------------------------------------------------------------------
// fix 1: 2011 computed these in getParameterDisplay, so they only changed when the host drew the
// value (and each redraw multiplied fLength and fRelease again).
void Engine::updateDerived()
{
	isBypassed	= fBypass < .5;
	threshold	= triggerThreshold(fTrigger);
	sTime		= sustainSeconds(fLength) * (int)size;
	hold		= fHold >= .5;
	rTime		= releaseSeconds(fRelease) * (int)size;
	attackSamples = attackMilliseconds(fAttack) * sampleRate / 1000.0;	// 100 ms at 44.1 kHz: 4410, as 2011's fs/10
}

//------------------------------------------------------------------------
float Engine::getParameter(ParamId index) const
{
	float v = 0;

	switch (index)
	{
		case kBypass	:	v = fBypass;	break;
		case kTrigger	:	v = fTrigger;	break;
		case kAttack	:	v = fAttack;	break;
		case kLength	:	v = fLength;	break;
		case kHold		:	v = fHold;		break;
		case kRelease	:	v = fRelease;	break;
		case kGuitAmp	:	v = fGuitAmp;	break;
		case kVolume	:	v = fVolume;	break;
		default			:	break;
	}
	return v;
}

//------------------------------------------------------------------------
int Engine::activeVoiceCount() const
{
	int count = 0;
	for (bool sounding : voiceCounter)
		if (sounding)
			count++;
	return count;
}

//------------------------------------------------------------------------
double Engine::lastDetectedF0() const
{
	return detectedF0;
}

//------------------------------------------------------------------------
int Engine::fftLength() const
{
	return dftWindowLen;
}

/*The Process method gets audio data, does something to it and then adds the result to the original data. This is done like this :
 resultsample := dosomethingwith(currentsample) + currentsample;
 ProcessReplacing on the other hand doesn't care about the original sample data once it's done its work.
 resultsample := dosomethingwith(currentsample);
 */

// was INFINUITAR::processReplacing
void Engine::process(const float* in, float* outL, float* outR, int numSamples)
{
	if (numSamples <= 0)
		return;
	if (rmsBuffer.empty() || in == nullptr || outL == nullptr)
	{
		// not prepared yet (no buffers to work with) or no input: silence
		if (outL)
			std::fill(outL, outL + numSamples, 0.0f);
		if (outR)
			std::fill(outR, outR + numSamples, 0.0f);
		return;
	}

	ScopedFlushDenormals noDenormals;	// fix 11: denormals in the IIR and voice tails cost CPU on silence

	float* out1 = outL;
	float* out2 = outR;
	int sampleFrames = numSamples;

	float x;
	double xFiltered;

	double fs = sampleRate;
	int fsInt = (int) sampleRate;

	int aCorrInLen  = fsInt/20;//this length works for signals down to ~76Hz (low E is 82.407)
	if (aCorrInLen > dftWindowLen)
		aCorrInLen = dftWindowLen;//fix 6: above 81920 Hz, fs/20 overflowed dftInArray

	double theRmsValue;
	int    nextPeakInd;
	int    maxPeakInd;
	double aCorrPeakMag;
	double addSound;
	double thisAddSound;



	int i;


	while (--sampleFrames >= 0)
	{
		x = *in++;

		/*===================================================================
				Filter the input
		 ===================================================================*/

		xFiltered = inputBandpass.process((double)x);	// 2011: iirFilter4thOrd(x, ..., 1), 44.1 kHz coefficients

		/*===================================================================
				Running RMS
		 ===================================================================*/

		// 2026: the same RMS over the last rmsWinLen inputs, from a ring buffer and a running sum
		// of squares (2011 shifted the buffer and re-summed it every sample).
		{
			const double oldest = rmsBuffer[rmsPos];
			rmsBuffer[rmsPos] = x;
			if (++rmsPos == rmsWinLen)
				rmsPos = 0;
			if (++rmsSinceResum >= rmsWinLen)
			{
				// re-sum once per window so rounding in the running sum can't build up
				rmsSinceResum = 0;
				rmsSumSq = 0.0;
				for (int k = 0; k < rmsWinLen; k++)
					rmsSumSq += rmsBuffer[k] * rmsBuffer[k];
			}
			else
				rmsSumSq += (double)x * x - oldest * oldest;
			if (rmsSumSq < 0.0)
				rmsSumSq = 0.0;
		}
		theRmsValue = sqrt(rmsSumSq / (double)rmsWinLen);

		if(theRmsValue > threshold) isAboveRMSThresh = true;//flip the flag;
		else
		{
			//reset stuff
			isAboveRMSThresh = false;
			fundamentalFound = false;
			aCorrCounter = 0;
			dftCounter   = 0;
		}

		/*===================================================================
				Autocorrelation
		 ===================================================================*/

		/*Autocorrelation will only run if the buffer is full
		the buffer will only fill as long as the RMS remains above the threshold
		autocorrelation gets skipped in bypassed mode*/

		//fill dft in array with fs/20 samples
		if (isAboveRMSThresh && dftCounter < aCorrInLen && !fundamentalFound)
		{
			dftInArray[dftCounter] = xFiltered;// * windowArray[dftCounter];
			dftCounter++;
		}

		//zero pad dft input array
		if (dftCounter == aCorrInLen)
		{
			for (; dftCounter < dftWindowLen; dftCounter++)
				dftInArray[dftCounter] = 0;
		}
		//check conditions to call autocorrelation function
		if(dftCounter >= dftWindowLen && !fundamentalFound && !isBypassed)
		{
			dftCounter = 0;//reset counter

			//run autorcorrelation
			fastAutoCorrelation(*fft_object, dftInArray.data(), dftOutArray.data(), dftAcorrArray.data(), aCorrVals.data(), dftWindowLen);

//			dftMagArray[0] = pow(pow(dftOutArray[0],2), .5); // DC
//			dftMagArray[dftWindowLen/2] = pow(pow(dftOutArray[dftWindowLen/2],2), .5); // Nyquist

			//(dftR[i]^2 + dftI[i]^2)^.5
/*			for (i = 1; i < dftWindowLen/2; i++)
				dftMagArray[i] = pow(pow(dftOutArray[i],2) + pow(dftOutArray[offset + i],2), .5);

			for (i = 1; i < dftWindowLen/2; i++)
				dftMagArray[offset + i] = 0;//dftMagArray[offset - i];

			for (i = 0; i < dftWindowLen; i++)
				dftMagArray[i] = dftMagArray[i] * dftMagArray[i];
*/
//			for (i = 1; i < dftWindowLen/2; i++)
//				dftMagArray[dftWindowLen/2 + i] = pow(pow(dftOutArray[dftWindowLen/2 - i],2) + pow(dftOutArray[dftWindowLen - i],2),.5);



			/*==============================
					PEAK PICKING
			 ==============================*/


			// find the max peak
			maxPeakInd = maxPeak(aCorrVals.data(), dftWindowLen);
			aCorrPeakMag = aCorrVals[maxPeakInd];

			nextPeakInd = -1;//fix 7: -1 is "no peak"; a zero or non-finite max peak can't be normalised
			if (aCorrPeakMag != 0 && std::isfinite(aCorrPeakMag))
			{
				// normalize acorr values based on the max peak value
				for(i = 0; i < dftWindowLen; i++)
				{
					aCorrVals[i] = aCorrVals[i]/(float)aCorrPeakMag;
				}

				// find the peak after the max peak
				nextPeakInd = nextPeak(aCorrVals.data(), maxPeakInd, dftWindowLen);
			}

//			aCorrPeakInd = findFirstPeak(aCorrVals, aCorrInLen);

			//simple calculation for f0
			f0 = 0;//fix 7: 0 is "no pitch"; 2011 divided by zero or by a garbage index here
			if (nextPeakInd > maxPeakInd)
			{
				f0 = fs / (double)(nextPeakInd - maxPeakInd);
				if(f0 < 70) f0 = f0 * 2;
			}

			fundamentalFound = true;//also when no pitch was found: wait for the next onset, don't retry every sample

			//fix 7: only start a voice on a usable pitch
			if (f0 > 0 && f0 < fs / 2)
			{
				detectedF0 = f0;

				deltaPhi = (2 * M_PI) * f0 / fs;//compute delta phi for the synthesis
				amplitudeScalar	= theRmsValue * 0.8;//grabs the RMS value aCorrWinLen # of samples after the onset

				for(i = 0; i < numOfVoices; i++)
				{
					if(!voiceCounter[i])//find the first unused voice
					{
						voiceArray[i].initInputs(deltaPhi, amplitudeScalar, fs, attackSamples);//initialize voice
						voiceCounter[i] = true;//flag voice[i] as sounding
						infinuitarCnt[i] = 0;//reset counter for voice[i]
						releaseCounter = 1;//release counter cannot be zero at this point,
										   //has to do with ASR conditions in AddSynthClass
						break;
					}
				}
			}
		}

		addSound = 0.0f;//reset add sound or shit will blow up

		/*
		  loop through all voices
		  if voiceCounter is true
		  update parameters, time step,
		  and check to see if the voice
		  has finished sounding
		*/
		for (i = 0; i < numOfVoices; i++)
		{
			if(voiceCounter[i])
			{
				voiceArray[i].setSustainLength(sTime);
				voiceArray[i].setReleaseLength(rTime);
				voiceArray[i].setHold(hold);
				thisAddSound = voiceArray[i].guitGenerator(infinuitarCnt[i]);//time step the synthesizer
				if (infinuitarCnt[i] < INT_MAX)//fix 13: a held voice counted past INT_MAX (UB, then a blast)
					infinuitarCnt[i]++;
				addSound = addSound + thisAddSound;//accumulate the synthesizer output
				releaseCounter = voiceArray[i].releaseCount();

				//if the voice has finished sounding, reset it to false
				if (releaseCounter == 0)
				{
					voiceCounter[i] = false;
				}
			}
		}

		/*===================================================================
				Block DC (fix 12)
		 ===================================================================*/

		// every voice adds shimmerValue = 1 to partials 0-6, a DC offset; high-pass it out at ~5 Hz
		double dcBlocked = addSound - dcBlockX1 + dcBlockR * dcBlockY1;
		dcBlockX1 = addSound;
		dcBlockY1 = dcBlocked;
		addSound  = dcBlocked;

		/*===================================================================
				Generate amplitude modulator with FM
		 ===================================================================*/

		ampModPhi = (float)fmod(ampModPhi + deltaAmpMod, (2 * M_PI));
		ampModFMPhi  = (float)fmod(ampModFMPhi + deltaAmpModFM, (2 * M_PI));
		ampMod    = (float)((sin(ampModPhi) + (.5 * sin(ampModFMPhi))) * depth) + (float)offset;


		/*===================================================================
				Sum everything
		 ===================================================================*/

		*out1++ = ((x * fGuitAmp) + ((float)addSound * (float)ampMod)) * fVolume;
		if(out2)
			*out2++ = ((x * fGuitAmp) + ((float)addSound * (float)ampMod)) * fVolume;
	}
}

} // namespace classic
