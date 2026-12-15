/*
 *  AddSynthClass.cpp
 *  INFINUITAR
 *
 *  Created by D Mac on 2/13/11.
 *  Copyright (c) 2011 David Hyman
 *  SPDX-License-Identifier: MIT
 *
 */
#include<math.h>
#include "dspModules.h"
#ifndef __AddSynthClass__
#include "AddSynthClass.h"
#endif


AddSynthClass::AddSynthClass()
{
	reset();
}

// Back to the freshly constructed state: nothing set, nothing playing.
void AddSynthClass::reset()
{
	length = 0;
	rTime = 0;
	susTime = 0;
	releaseCounter = 1;
	releaseDenom = 1;
	freeze = false;
	isReleaseSet = false;
	canRelease = false;
	dontCheckRelease = false;
	delta = ampScalar = doubleFs = asrScalar = attackTime = 0.0;
	numOfPartials = kNumPartials;
	addSin.fill(0.0);
	shimmerValue.fill(0.0);
	dPhi.fill(0.0);
	phi.fill(0.0);
	partialScalar.fill(0.0);
	for (int i = 0; i < kNumPartials; i++)
		addShimmer[i].reset(0x9E3779B9u * (i + 1));
}

void AddSynthClass::initInputs(double deltaPhi, double amplitudeScalar, double fs, double attackSamples)
{
	//inits
	isReleaseSet = false;
	canRelease	 = false;
	dontCheckRelease = false;
	releaseCounter = 1;
	delta     = deltaPhi;
	ampScalar = amplitudeScalar;
	doubleFs  = fs;
	attackTime = attackSamples >= 1.0 ? attackSamples : 1.0;	// 2026: the Attack Time control
	numOfPartials = kNumPartials;
	int i;
	addSin.fill(0.0);
	double tempPartScal [12] = {1.0, 0.5, 0.25, 0.25, 0.2, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1};
	for (i = 0; i < numOfPartials; i++)
		partialScalar[i] = tempPartScal[i];
		
	for (i = 0; i < numOfPartials; i++) 
		dPhi[i] = deltaPhi * (i + 1);
	
	phi.fill(0.0);
	
	for (i = 0; i < numOfPartials; i++) 
	{
		addShimmer[i].setSampleRate(fs);
		addShimmer[i].reset(0x9E3779B9u * (i + 1));
	}
	
	shimmerValue.fill(0.0);
}

void AddSynthClass::setSustainLength(int infinuitarLen) { length = infinuitarLen; }

int AddSynthClass::getSustainLength(void) { return length; }

void AddSynthClass::setHold(bool hold) { freeze = hold; }

bool AddSynthClass::getHold(void) { return freeze; }

void AddSynthClass::setReleaseLength(int release){ rTime = release; }

int  AddSynthClass::getReleaseLength(void) { return rTime;}


double AddSynthClass::guitGenerator(int infinuitarCounter)
{
	double addSound = 0;
	int infCounter = infinuitarCounter;
	// attackTime (samples) is set per note by initInputs; 2011 fixed it at doubleFs / 10.0
	int i = 0;
	
	//lower partials have no shimmer
	for (i = 0; i <= 6; i++) 
	{
		shimmerValue[i] = 1;
	}
	//create shimmer for upper partials
	for (i = 7; i < numOfPartials; i++) 
	{
		shimmerValue[i] = addShimmer[i].createShimmerValue();
	}
	
	/*===================================================================
	 Generate sine tones for each overtone
	 ===================================================================*/

	for (i = 0; i < numOfPartials; i++) 
	{
		phi[i] = (float)fmod(phi[i] + dPhi[i], (2 * M_PI));
	}
	
	for (i = 0; i< numOfPartials; i++) 
	{
		addSin[i] = (float)sin(phi[i]);
	}
	

	/*===================================================================
			ASR stuff
	 ===================================================================*/	
	
	//for the first 500ms the asrScalar is in the attack phase
	//create a line from 0 - 1 multiplied by the amplitudeScalar
	if(infCounter <= (int)attackTime)
	{
		susTime = this->getSustainLength();
		asrScalar = ampScalar * (double)infCounter/attackTime;
	}
	//if sustain time is set to zero secs this condition is necessary
	if(infCounter == (int)attackTime + 1)
	{
		canRelease	   = true;
	}	
	//sustain stage; always update sustain time
	if(infCounter > (int)attackTime && infCounter < susTime)
	{
		susTime = this->getSustainLength();
		asrScalar = ampScalar;//after 500ms go to steady state
	}
	//release portion
	if(infCounter >= susTime && canRelease)
	{
		//check release time, only once
		if (!isReleaseSet) 
		{
			releaseCounter = this->getReleaseLength();
			releaseDenom   = releaseCounter;
		}
		isReleaseSet = true;
		/*
		if infinuitar is in hold mode the infinuitarCounter  
		decrementing will not begin until it reaches the release portion, therefore, 
		when you move from hold to release, it immediately moves the the release portion
		if the length has already been reached
		also check the release time here
		 */
		freeze = this->getHold();
		if(freeze)
		{
			infCounter--;
			if(!dontCheckRelease)
			{	
				releaseCounter = this->getReleaseLength();
				releaseDenom   = releaseCounter;
			}
		}
		else
		{
			asrScalar = ampScalar * (float)releaseCounter / (float)(releaseDenom);
			releaseCounter--;
			dontCheckRelease = true;
		}
		
	}

	/*===================================================================
			Scale and accumulate
	 ===================================================================*/	

	for (i = 0; i < numOfPartials; i++) 
	{
		addSound = addSound + ((addSin[i] + shimmerValue[i]) * asrScalar * partialScalar[i]);
	}
//	addSound = iirFilter4thOrd(addSound, filtInBuff, filtOutBuff, 3);	(2011 experiment; buffers removed)
	return addSound * 0.6;
}

int AddSynthClass::releaseCount(void)
{
	return releaseCounter;
}
