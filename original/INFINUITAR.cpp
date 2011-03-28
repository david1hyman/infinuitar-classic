//-------------------------------------------------------------------------------------------------------
// INFINUITAR
//
// Category     : VST 2.x plug-in
// Filename     : INFINUITAR.cpp
// Created by   : David Hyman
// Description  : Infinite Guitar Sustain
//
// Copyright (c) 2011 David Hyman
// SPDX-License-Identifier: MIT
//-------------------------------------------------------------------------------------------------------

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <dspModules.h>


#ifndef __INFINUITAR__
#include "INFINUITAR.h"
#endif

//----------------------------------------------------------------------------- 
INFINUITARProgram::INFINUITARProgram ()
{
	// default Program Values
	fBypass		= 1.0;
	fTrigger	= 0.1;
	fLength		= 0.3;
	fHold		= 0.0;
	fRelease	= 0.3;
	fGuitAmp	= 1.0;
	fVolume		= 1.0;
	
	strcpy (name, "Init");
}

//-----------------------------------------------------------------------------
INFINUITAR::INFINUITAR (audioMasterCallback audioMaster)
: AudioEffectX (audioMaster, kNumPrograms, kNumParams)
{
	// init some variables
	size = getSampleRate();

	//set window sizes
	dftWindowLen  = 4096;//needs to be function of fs
	numOfVoices	  = 30;
	int j;
	
	//initialize buffers
	rmsBuffer     = new double[size/10];
	xFilterBuffer = new double[10];
	yFilterBuffer = new double[10];
	aCorrBuffer   = new double[size/10];
	aCorrVals     = new float[size/10];
	
	windowArray   = new double[dftWindowLen];
	dftInArray    = new float[dftWindowLen];
	dftOutArray   = new float[dftWindowLen];
	dftMagArray	  = new float[dftWindowLen];
	dftAcorrArray = new float[dftWindowLen];
		
	voiceArray	  = new AddSynthClass[numOfVoices];
	voiceCounter  = new bool[numOfVoices];
	for (j = 0; j < numOfVoices; j++) 
	{
		voiceCounter[j] = false;
	}

	infinuitarCnt = new int[numOfVoices];
	
	//initialize counters
	dftCounter			= 0;
	
	//initialize flags
	isAboveRMSThresh		= false;
	isInfinuitarSounding	= false;
	isInfinuitarSounding2	= false;
	fundamentalFound		= false;
	hold					= false;
	isBypassed				= false;

	//Amplitude modulation stuff
	depth          = .07;
	offset         = 1.0 - depth - .002;
	deltaAmpMod    = (2 * M_PI) * .8 / size;
	ampModPhi      = 0.0;
	deltaAmpModFM  = (2 * M_PI) * 1/size;
	ampModFMPhi    = 0.0;
	
	
	ffft::FFTRealFixLen <12> fft_object();
	
	//Generate a hamming window
	
	for (int k = 0; k < dftWindowLen; k++)
	{
		windowArray[k] = 0.54 - 0.46 * (cos(2 * M_PI * (double)k / ((double)dftWindowLen - 1)));
	}
	
	
	programs = new INFINUITARProgram[numPrograms];

	//initialize gui parameters
	fBypass = fLength = fHold = fTrigger = fRelease = fGuitAmp = fVolume = 0;
	
	if (programs)
		setProgram (0);
	
	canProcessReplacing(true); 
	setNumInputs (1);	// mono input
	setNumOutputs (2);	// stereo output
	
	setUniqueID ('INFI');	// this should be unique, use the Steinberg web page for plugin Id registration
	
	resume ();		// flush buffer
}

//------------------------------------------------------------------------
INFINUITAR::~INFINUITAR ()
{
	if (rmsBuffer)
		delete[] rmsBuffer;
	if (aCorrBuffer)
		delete[] aCorrBuffer;		
	if (aCorrVals)
		delete[] aCorrVals;		
	if (xFilterBuffer)
		delete[] xFilterBuffer;
	if (yFilterBuffer)
		delete[] yFilterBuffer;
	if (dftInArray)
		delete[] dftInArray;
	if (dftOutArray)
		delete [] dftOutArray;
	if (windowArray)
		delete [] windowArray;
	fft_object.~FFTRealFixLen();
	if (programs)
		delete[] programs;
	if (voiceCounter)
		delete [] voiceCounter;
	if (infinuitarCnt)
		delete [] infinuitarCnt;
	if (dftMagArray)
		delete [] dftMagArray;
	voiceArray->~AddSynthClass();	
}

//------------------------------------------------------------------------
void INFINUITAR::setProgram (VstInt32 program)
{
	INFINUITARProgram* ap = &programs[program];
	
	curProgram = program;
	setParameter (kBypass, ap->fBypass);
	setParameter (kTrigger, ap->fTrigger);	
	setParameter (kLength, ap->fLength);
	setParameter (kHold, ap->fHold);
	setParameter (kRelease, ap->fRelease);
	setParameter (kGuitAmp, ap->fGuitAmp);
	setParameter (kVolume, ap->fVolume);
}

//------------------------------------------------------------------------
void INFINUITAR::setProgramName (char *name)
{
	strcpy (programs[curProgram].name, name);
}

//------------------------------------------------------------------------
void INFINUITAR::getProgramName (char *name)
{
	if (!strcmp (programs[curProgram].name, "Init"))
		sprintf (name, "%s %d", programs[curProgram].name, curProgram + 1);
	else
		strcpy (name, programs[curProgram].name);
}

//-----------------------------------------------------------------------------------------
bool INFINUITAR::getProgramNameIndexed (VstInt32 category, VstInt32 index, char* text)
{
	if (index < kNumPrograms)
	{
		strcpy (text, programs[index].name);
		return true;
	}
	return false;
}

//------------------------------------------------------------------------
void INFINUITAR::resume ()
{
	memset (rmsBuffer, 0, size/10 * sizeof (double));
	memset (aCorrBuffer, 0, size/10 * sizeof (double));
	memset (aCorrVals, 0, size/10 * sizeof (float));
	memset (xFilterBuffer, 0, 10 * sizeof (double));
	memset (yFilterBuffer, 0, 10 * sizeof (double));
	memset (dftInArray, 0, dftWindowLen * sizeof (float));
	memset (dftOutArray, 0, dftWindowLen * sizeof (float));
	memset (voiceCounter, 0, numOfVoices * sizeof(bool));
	memset (infinuitarCnt, 0, numOfVoices * sizeof(int));
	memset (voiceArray, 0, numOfVoices * sizeof(AddSynthClass));
	
	AudioEffectX::resume ();
}

//------------------------------------------------------------------------
void INFINUITAR::setParameter (VstInt32 index, float value)
{
	INFINUITARProgram* ap = &programs[curProgram];
	
	switch (index)
	{
		case kBypass	:	fBypass  = ap->fBypass  = value;	break;
		case kTrigger	:	fTrigger = ap->fTrigger	= value;	break;
		case kLength	:	fLength  = ap->fLength  = value;	break;
		case kHold		:	fHold    = ap->fHold    = value;	break;
		case kRelease	:	fRelease = ap->fRelease = value;	break;
		case kGuitAmp	:	fGuitAmp = ap->fGuitAmp = value;	break;
		case kVolume	:	fVolume  = ap->fVolume  = value;	break;
	}
}

//------------------------------------------------------------------------
float INFINUITAR::getParameter (VstInt32 index)
{
	float v = 0;
	
	switch (index)
	{
		case kBypass	:	v = fBypass;	break;
		case kTrigger	:	v = fTrigger;	break;
		case kLength	:	v = fLength;	break;
		case kHold		:	v = fHold;		break;
		case kRelease	:	v = fRelease;	break;
		case kGuitAmp	:	v = fGuitAmp;	break;
		case kVolume	:	v = fVolume;	break;
	}
	return v;
}

//------------------------------------------------------------------------
void INFINUITAR::getParameterName (VstInt32 index, char *label)
{
	switch (index)
	{
		case kBypass	:	strcpy (label, "Bypass");			break;
		case kTrigger	:	strcpy (label, "Trigger Level");	break;
		case kLength	:	strcpy (label, "Sustian Time");		break;
		case kHold		:	strcpy (label, "Hold On/Off");		break;
		case kRelease	:	strcpy (label, "Release Time");		break;
		case kGuitAmp	:	strcpy (label, "Guitar Level");		break;
		case kVolume	:	strcpy (label, "Output Level");		break;
	}
}

//------------------------------------------------------------------------
void INFINUITAR::getParameterDisplay (VstInt32 index, char *text)
{
	switch (index)
	{
		case kBypass :      
			if(fBypass < .5) 
			{
				fBypass     = 0;
				isBypassed  = true;
				strcpy(text, "Bypassed");
			} else 
			{
				fBypass		= 1;
				isBypassed	= false;
				strcpy(text, "Engaged");
			}														break;
		case kTrigger :    
			if (fTrigger < 0.01)
				fTrigger = 0.01;
			if (fTrigger > 0.7)
				fTrigger = 0.7;
			dB2string (fTrigger, text, kVstMaxParamStrLen);			break;
		case kLength : 
			fLength	= fLength * 30;
			sTime	= (int)fLength * size;			
			int2string (fLength, text, kVstMaxParamStrLen);			break;
		case kHold :      
			if(fHold < .5) 
			{
				fHold = 0;
				hold  = false;
				strcpy(text, "release");
			} else 
			{
				fHold = 1;
				hold  = true;
				strcpy(text, "hold");
			}														break;
		case kRelease:
			fRelease = fRelease * 10;
			if (fRelease < 1)
				fRelease = 1;
		    rTime = (int)fRelease * size;
			int2string(fRelease, text, kVstMaxParamStrLen);			break;
		case kGuitAmp :    
			dB2string (fGuitAmp, text, kVstMaxParamStrLen);			break;
		case kVolume :    
			dB2string (fVolume, text, kVstMaxParamStrLen);			break;			
	}
}

//------------------------------------------------------------------------
void INFINUITAR::getParameterLabel (VstInt32 index, char *label)
{
	switch (index)
	{
		case kTrigger	:	strcpy (label, "dB");	break;
		case kLength	:	strcpy (label, "secs");	break;
		case kHold		:	strcpy (label, "");		break;
		case kRelease	:	strcpy (label, "secs");	break;		
		case kGuitAmp	:	strcpy (label, "dB");	break;		
		case kVolume	:	strcpy (label, "dB");	break;		
	}
}

//------------------------------------------------------------------------
bool INFINUITAR::getEffectName (char* name)
{
	strcpy (name, "INFINUITAR");
	return true;
}

//------------------------------------------------------------------------
bool INFINUITAR::getProductString (char* text)
{
	strcpy (text, "INFINUITAR");
	return true;
}

//------------------------------------------------------------------------
bool INFINUITAR::getVendorString (char* text)
{
	strcpy (text, "Steinberg Media Technologies");
	return true;
}

//---------------------------------------------------------------------------
void INFINUITAR::process (float** inputs, float** outputs, VstInt32 sampleFrames)
{}

/*The Process method gets audio data, does something to it and then adds the result to the original data. This is done like this :
 resultsample := dosomethingwith(currentsample) + currentsample;
 ProcessReplacing on the other hand doesn't care about the original sample data once it's done its work.
 resultsample := dosomethingwith(currentsample);
 */

void INFINUITAR::processReplacing (float** inputs, float** outputs, VstInt32 sampleFrames)
{
	float* in   = inputs[0];
	float* out1 = outputs[0];
	float* out2 = outputs[1];
	
	float x;
	double xFiltered;
	
	double fs = (double) getSampleRate();
	int fsInt = (int) getSampleRate();

	int rmsWinLen = (int)((getSampleRate())/100);//this makes the window length around 10ms
	int aCorrInLen  = fsInt/20;//this length works for signals down to ~76Hz (low E is 82.407)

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
			
		xFiltered = iirFilter4thOrd((double)x, xFilterBuffer, yFilterBuffer, 1);

		/*===================================================================
				Running RMS 
		 ===================================================================*/
		
		//increment the rms buffer. buffer[0] becomes buffer [1] and so on
		for(int rmsInd = rmsWinLen - 2; rmsInd >= 0; rmsInd--)
			rmsBuffer[rmsInd + 1] = rmsBuffer[rmsInd];
		rmsBuffer[0] = x;//set buffer[0] to the current input; now the buffer is full
		
		
		//calculate RMS
		theRmsValue = RMS(rmsBuffer, rmsWinLen);
		
		if(theRmsValue > fTrigger) isAboveRMSThresh = true;//flip the flag;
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
			for (dftCounter; dftCounter < dftWindowLen; dftCounter++)
				dftInArray[dftCounter] = 0;
		}
		//check conditions to call autocorrelation function
		if(dftCounter >= dftWindowLen && !fundamentalFound && !isBypassed)
		{
			dftCounter = 0;//reset counter
			
			//run autorcorrelation
			fastAutoCorrelation(dftInArray, dftOutArray, dftAcorrArray, aCorrVals, dftWindowLen);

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
			maxPeakInd = maxPeak(aCorrVals, dftWindowLen);
			aCorrPeakMag = aCorrVals[maxPeakInd];
			
			// normalize acorr values based on the max peak value
			for(i = 0; i < dftWindowLen; i++)
			{
				aCorrVals[i] = aCorrVals[i]/(float)aCorrPeakMag;
			}
			
			// find the peak after the max peak
			nextPeakInd = nextPeak(aCorrVals, maxPeakInd, dftWindowLen);
			
//			aCorrPeakInd = findFirstPeak(aCorrVals, aCorrInLen);

			//simple calculation for f0
			f0 = fs / (double)(nextPeakInd - maxPeakInd);
			if(f0 < 70) f0 = f0 * 2;
			
			fundamentalFound = true;
			
			deltaPhi = (2 * M_PI) * f0 / fs;//compute delta phi for the synthesis			
			amplitudeScalar	= theRmsValue * 0.8;//grabs the RMS value aCorrWinLen # of samples after the onset
			
			for(i = 0; i < numOfVoices; i++)
			{
				if(!voiceCounter[i])//find the first unused voice
				{
					voiceArray[i].initInputs(deltaPhi, amplitudeScalar, fs);//initialize voice
					voiceCounter[i] = true;//flag voice[i] as sounding
					infinuitarCnt[i] = 0;//reset counter for voice[i]
					releaseCounter = 1;//release counter cannot be zero at this point,
									   //has to do with ASR conditions in AddSynthClass
					break;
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

