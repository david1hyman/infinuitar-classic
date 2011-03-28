//-------------------------------------------------------------------------------------------------------
// INFINUITAR
//
// Category     : VST 2.x plug-in
// Filename     : INFINUITAR.h
// Created by   : David Hyman
// Description  : Infinite Guitar Sustain
//
// Copyright (c) 2011 David Hyman
// SPDX-License-Identifier: MIT
//-------------------------------------------------------------------------------------------------------

#ifndef __INFINUITAR__
#define __INFINUITAR__

#ifndef __AddSynthClass__
#include <AddSynthClass.h>
#endif

#include "ffft/FFTRealFixLen.h"

#include "public.sdk/source/vst2.x/audioeffectx.h"

enum
{
	// Global
	kNumPrograms = 16,
	
	// Parameters Tags
	kBypass = 0,
	kTrigger,
	kLength,
	kHold,
	kRelease,
	kGuitAmp,
	kVolume,
	
	kNumParams
};

class INFINUITAR;

//------------------------------------------------------------------------
class INFINUITARProgram
{
	friend class INFINUITAR;
public:
	INFINUITARProgram ();
	~INFINUITARProgram () {}
	
private:	
	float fBypass;
	float fTrigger;
	float fLength;
	float fHold;
	float fRelease;
	float fGuitAmp;
	float fVolume;
	char name[24];
};

//------------------------------------------------------------------------
class INFINUITAR : public AudioEffectX
{
public:
	INFINUITAR (audioMasterCallback audioMaster);
	~INFINUITAR ();
	
	//---from AudioEffect-----------------------
	virtual void process (float** inputs, float** outputs, VstInt32 sampleFrames);
	
	virtual void processReplacing (float** inputs, float** outputs, VstInt32 sampleFrames);
	virtual void setProgram (VstInt32 program);
	virtual void setProgramName (char* name);
	virtual void getProgramName (char* name);
	virtual bool getProgramNameIndexed (VstInt32 category, VstInt32 index, char* text);
	
	virtual void setParameter (VstInt32 index, float value);
	virtual float getParameter (VstInt32 index);
	virtual void getParameterLabel (VstInt32 index, char* label);
	virtual void getParameterDisplay (VstInt32 index, char* text);
	virtual void getParameterName (VstInt32 index, char* text);
	
	virtual void resume ();
	
	virtual bool getEffectName (char* name);
	virtual bool getVendorString (char* text);
	virtual bool getProductString (char* text);
	virtual VstInt32 getVendorVersion () { return 1000; }
	
	virtual VstPlugCategory getPlugCategory () { return kPlugCategEffect; }
	
	
protected:	
	
	INFINUITARProgram* programs;
	AddSynthClass* voiceArray;
	
	double* rmsBuffer;
	double* aCorrBuffer;
	float* aCorrVals;
	double* xFilterBuffer;
	double* yFilterBuffer;
	double* windowArray;
	float* dftInArray;
	float* dftOutArray;
	float* dftMagArray;
	float* dftAcorrArray;
	bool* voiceCounter;
	int* infinuitarCnt;
	
	float fTrigger;
	float fLength;
	float fHold;
	float fRelease;
	float fBypass;
	float fGuitAmp;
	float fVolume;
	double deltaPhi;
	double amplitudeScalar;
	double f0;
	double depth, ampMod, ampModPhi, deltaAmpMod, offset, ampModFMPhi, deltaAmpModFM;
	
	long size;
	int  releaseLength;
	int  aCorrCounter;
	int  sTime;
	int  rTime;
	int  releaseCounter;
	int  dftWindowLen;
	int  dftCounter;
	int  numOfVoices;
	
	bool isAboveRMSThresh;
	bool peakPickinTime;
	bool isInfinuitarSounding;
	bool isInfinuitarSounding2;
	bool fundamentalFound;
	bool hold;
	bool isBypassed;
	
	ffft::FFTRealFixLen <12> fft_object;

};

#endif
