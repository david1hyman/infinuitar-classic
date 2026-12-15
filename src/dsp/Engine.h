/*
 *  Engine.h
 *  INFINUITAR Classic
 *
 *  The 2011 INFINUITAR plug-in's DSP (its processReplacing and the state it kept), without any
 *  plug-in SDK: RMS gate -> FFT autocorrelation pitch detect -> 30 additive voices -> AM
 *  "chorus" -> mix. Mono in, stereo out (identical L/R).
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <memory>
#include <vector>

#include "AddSynthClass.h"
#include "Params.h"
#include "dspModules.h"

namespace classic {

class Engine
{
public:
	static constexpr int kNumVoices = 30;
	static constexpr int kMinFftLen = 4096;	// 2011's fixed length; also the minimum now
	static constexpr double kMaxSampleRate = 1536000.0;	// 8 x 192 kHz

	Engine();										// allocates nothing sample-rate dependent
	// All allocation happens here; calls reset(). A sample rate that is not finite, <= 0 or above
	// kMaxSampleRate is rejected: returns false and leaves the engine exactly as it was.
	bool prepare(double sampleRate);
	void reset();									// silence every voice and clear all state; no allocation
	void setParameter(ParamId id, float normalised);	// also recomputes derived values (fix 1)
	float getParameter(ParamId id) const;			// the stored normalised value, unchanged

	// in and outL must hold numSamples floats (in == outL is fine); outR may be null.
	// numSamples <= 0 does nothing. Before prepare(), or with in == nullptr, the output is silence.
	void process(const float* in, float* outL, float* outR, int numSamples);

	int activeVoiceCount() const;
	double lastDetectedF0() const;					// 0 until the first detection (and after reset)
	int fftLength() const;							// the detector's FFT length (0 before prepare)

	Engine(const Engine&) = delete;
	Engine& operator=(const Engine&) = delete;

private:
	void updateDerived();

	static constexpr int numOfVoices  = kNumVoices;

	// 2026: the FFT covers the 50 ms analysis window at any sample rate: the smallest power of two
	// >= fs/20, but never under 4096 (2011's fixed length, so 44.1 and 48 kHz are unchanged).
	int dftWindowLen;

	std::array<AddSynthClass, kNumVoices> voiceArray;

	// 2026: a ring buffer with a running sum of squares. 2011 shifted the whole fs/100 window
	// and re-summed it every sample, so the cost grew with the square of the sample rate.
	std::vector<double> rmsBuffer;		// fs/10 long; the window is the first fs/100
	int    rmsWinLen;
	int    rmsPos;
	int    rmsSinceResum;
	double rmsSumSq;
	Filter4 inputBandpass;				// 2026: 55-2205 Hz designed for fs (2011: 44.1 kHz only)
	std::vector<double> windowArray;	// dftWindowLen (only used by a commented-out experiment)
	std::vector<float> aCorrVals;		// dftWindowLen (fs/10 in 2011, overflowed below 40960 Hz)
	std::vector<float> dftInArray;		// dftWindowLen
	std::vector<float> dftOutArray;		// dftWindowLen
	std::vector<float> dftMagArray;		// dftWindowLen (only used by commented-out experiments)
	std::vector<float> dftAcorrArray;	// dftWindowLen
	std::array<bool, kNumVoices> voiceCounter;
	std::array<int, kNumVoices> infinuitarCnt;

	// parameters, normalised, as the host set them
	float fTrigger;
	float fAttack;
	float fLength;
	float fHold;
	float fRelease;
	float fBypass;
	float fGuitAmp;
	float fVolume;

	// derived in setParameter (fix 1; 2011 did this in getParameterDisplay)
	float threshold;
	int   sTime;
	int   rTime;
	double attackSamples;
	bool  hold;
	bool  isBypassed;

	double sampleRate;
	long   size;
	double deltaPhi;
	double amplitudeScalar;
	double f0;
	double detectedF0;
	double depth, ampMod, ampModPhi, deltaAmpMod, offset, ampModFMPhi, deltaAmpModFM;

	// fix 12: one-pole DC blocker on the summed voices, y = x - x1 + R * y1, about 5 Hz
	double dcBlockR, dcBlockX1, dcBlockY1;

	int  aCorrCounter;
	int  releaseCounter;
	int  dftCounter;

	bool isAboveRMSThresh;
	bool fundamentalFound;

	std::unique_ptr<ClassicFFT> fft_object;	// made in prepare() at dftWindowLen points
};

} // namespace classic
