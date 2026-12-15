/*
 *  Params.h
 *  INFINUITAR Classic
 *
 *  The seven parameters of the 2011 plug-in (INFINUITAR.h / INFINUITAR.cpp), plus Attack Time
 *  (added 2026): names, units, defaults, and the normalised value <-> display string conversions. All functions here are
 *  pure. In 2011 getParameterDisplay also computed the values the DSP used; that now happens in
 *  Engine::setParameter (fix 1), using the same helpers as the display.
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */
#pragma once

#include <string>

namespace classic {

enum ParamId : int
{
	// Parameters Tags
	kBypass = 0,
	kTrigger,
	kAttack,	// 2026: 2011 had a fixed 100 ms attack
	kLength,
	kHold,
	kRelease,
	kGuitAmp,
	kVolume,

	kNumParams
};

struct ParamInfo
{
	const char* name;
	const char* units;
	float       defaultNormalised;
	int         stepCount;	// 0 = continuous, 1 = on/off
};

const ParamInfo& paramInfo(ParamId id);

// Normalised value -> the 2011 display text (without units).
std::string paramToString(ParamId id, float normalised);

// Inverse of paramToString. Returns false, leaving normalisedOut untouched, on unparseable text.
bool paramFromString(ParamId id, const std::string& text, float& normalisedOut);

// Derived values, shared by the Engine and the display so they always agree.
float triggerThreshold(float normalised);	// linear RMS gate, clamped to [0.01, 0.7]
int   sustainSeconds(float normalised);		// int(v * 30): 0..30
int   releaseSeconds(float normalised);		// int(max(v * 10, 1)): 1..10
int   attackMilliseconds(float normalised);	// round(5000^v): 1..5000 ms, logarithmic; 100 ms default

constexpr int kAttackMaxMs = 5000;

} // namespace classic
