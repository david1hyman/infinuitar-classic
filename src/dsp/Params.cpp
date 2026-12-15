/*
 *  Params.cpp
 *  INFINUITAR Classic
 *
 *  Parameter names, labels and display text, from INFINUITAR::getParameterName,
 *  getParameterLabel and getParameterDisplay (2011). Attack Time is new (2026).
 *
 *  Copyright (c) 2011, 2026 David Hyman
 *  SPDX-License-Identifier: MIT
 */
#include "Params.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace classic {

namespace {

const ParamInfo kParamInfo[kNumParams] = {
	// name				units	default	stepCount
	{ "Bypass",			"",		1.0f,	1 },
	{ "Trigger Level",	"dB",	0.1f,	0 },
	{ "Attack Time",	"ms",	0.540696f,	0 },	// 5000^0.540696 = 100.0 ms, the 2011 attack
	{ "Sustain Time",	"secs",	0.3f,	0 },	// "Sustian Time" in 2011
	{ "Hold On/Off",	"",		0.0f,	1 },
	{ "Release Time",	"secs",	0.3f,	0 },
	{ "Guitar Level",	"dB",	1.0f,	0 },
	{ "Output Level",	"dB",	1.0f,	0 },
};

// Normalised values live in [0, 1]; NaN becomes 0 so the int conversions below stay defined.
float clamp01(float v)
{
	if (!(v >= 0.0f)) return 0.0f;
	if (v > 1.0f) return 1.0f;
	return v;
}

// The VST 2.4 SDK's dB2string, printed with two decimals.
std::string dB2string(float value)
{
	if (value <= 0)
		return "-oo";
	char text[32];
	std::snprintf(text, sizeof(text), "%.2f", 20. * std::log10((double)value));
	if (std::string(text) == "-0.00")	// a hair under unity gain reads 0.00, as unity does
		return "0.00";
	return text;
}

std::string int2string(int value)
{
	char text[16];
	std::snprintf(text, sizeof(text), "%d", value);
	return text;
}

std::string trim(const std::string& text)
{
	std::size_t b = 0, e = text.size();
	while (b < e && std::isspace((unsigned char)text[b])) b++;
	while (e > b && std::isspace((unsigned char)text[e - 1])) e--;
	return text.substr(b, e - b);
}

// Unit text a user may type after a number (any case), per kind of parameter. nullptr-terminated.
const char* const kDBUnits[] = { "dB", nullptr };
const char* const kSecsUnits[] = { "secs", "sec", "s", nullptr };
const char* const kMsUnits[] = { "ms", nullptr };

bool equalsIgnoreCase(const std::string& a, const char* b)
{
	std::size_t i = 0;
	for (; i < a.size() && b[i] != '\0'; i++)
		if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i]))
			return false;
	return i == a.size() && b[i] == '\0';
}

// rest is empty (after trimming) or one of units.
bool isEmptyOrUnit(const std::string& rest, const char* const* units)
{
	const std::string u = trim(rest);
	if (u.empty())
		return true;
	for (; *units; units++)
		if (equalsIgnoreCase(u, *units))
			return true;
	return false;
}

// A number, optionally followed by one of units ("-6 dB", "5s", "5 SECS").
bool parseNumber(const std::string& text, const char* const* units, double& out)
{
	const std::string t = trim(text);
	if (t.empty())
		return false;
	char* end = nullptr;
	const double v = std::strtod(t.c_str(), &end);
	if (end == t.c_str() || !std::isfinite(v))
		return false;
	if (!isEmptyOrUnit(std::string(end), units))
		return false;
	out = v;
	return true;
}

bool string2dB(const std::string& text, float& normalisedOut)
{
	const std::string t = trim(text);
	if (t.compare(0, 3, "-oo") == 0 && isEmptyOrUnit(t.substr(3), kDBUnits))
	{
		normalisedOut = 0.0f;
		return true;
	}
	double dB;
	if (!parseNumber(text, kDBUnits, dB))
		return false;
	normalisedOut = clamp01((float)std::pow(10.0, dB / 20.0));
	return true;
}

// seconds / scale, nudged up an ulp at a time if float rounding would show one second less.
bool string2secs(const std::string& text, float scale, int (*toSeconds)(float), float& normalisedOut)
{
	double secs;
	if (!parseNumber(text, kSecsUnits, secs))
		return false;
	// clamp first: host text such as "-1e300" would overflow the int cast below (UB)
	if (secs < 0.0) secs = 0.0;
	if (secs > scale) secs = scale;
	float v = clamp01((float)(secs / scale));
	const int want = (int)std::floor(secs);
	for (int k = 0; k < 4 && toSeconds(v) < want && v < 1.0f; k++)
		v = std::nextafter(v, 1.0f);
	normalisedOut = v;
	return true;
}

// Milliseconds -> the normalised value whose attackMilliseconds() is round(ms).
bool string2ms(const std::string& text, float& normalisedOut)
{
	double ms;
	if (!parseNumber(text, kMsUnits, ms))
		return false;
	if (ms < 1.0) ms = 1.0;
	if (ms > kAttackMaxMs) ms = kAttackMaxMs;
	const int want = (int)std::lround(ms);
	float v = clamp01((float)(std::log((double)want) / std::log((double)kAttackMaxMs)));
	// float rounding can land a hair off; step until the display reads back what was typed
	for (int k = 0; k < 64 && attackMilliseconds(v) < want && v < 1.0f; k++)
		v = std::nextafter(v, 1.0f);
	for (int k = 0; k < 64 && attackMilliseconds(v) > want && v > 0.0f; k++)
		v = std::nextafter(v, 0.0f);
	normalisedOut = v;
	return true;
}

bool string2list(const std::string& text, const char* zero, const char* one, float& normalisedOut)
{
	const std::string t = trim(text);
	if (t == zero) { normalisedOut = 0.0f; return true; }
	if (t == one)  { normalisedOut = 1.0f; return true; }
	return false;
}

} // namespace

const ParamInfo& paramInfo(ParamId id)
{
	if (id < 0 || id >= kNumParams)
		id = kBypass;
	return kParamInfo[id];
}

float triggerThreshold(float fTrigger)
{
	fTrigger = clamp01(fTrigger);
	if (fTrigger < 0.01)
		fTrigger = 0.01;
	if (fTrigger > 0.7)
		fTrigger = 0.7;
	return fTrigger;
}

int sustainSeconds(float fLength)
{
	fLength	= clamp01(fLength) * 30;
	return (int)fLength;
}

int releaseSeconds(float fRelease)
{
	fRelease = clamp01(fRelease) * 10;
	if (fRelease < 1)
		fRelease = 1;
	return (int)fRelease;
}

int attackMilliseconds(float fAttack)
{
	const double ms = std::pow((double)kAttackMaxMs, (double)clamp01(fAttack));
	const long r = std::lround(ms);
	if (r < 1) return 1;
	if (r > kAttackMaxMs) return kAttackMaxMs;
	return (int)r;
}

std::string paramToString(ParamId id, float v)
{
	switch (id)
	{
		case kBypass	:	return v < .5 ? "Bypassed" : "Engaged";
		case kTrigger	:	return dB2string(triggerThreshold(v));
		case kAttack	:	return int2string(attackMilliseconds(v));
		case kLength	:	return int2string(sustainSeconds(v));
		case kHold		:	return v < .5 ? "release" : "hold";
		case kRelease	:	return int2string(releaseSeconds(v));
		case kGuitAmp	:	return dB2string(v);
		case kVolume	:	return dB2string(v);
		default			:	return "";
	}
}

bool paramFromString(ParamId id, const std::string& text, float& normalisedOut)
{
	switch (id)
	{
		case kBypass	:	return string2list(text, "Bypassed", "Engaged", normalisedOut);
		case kTrigger	:	return string2dB(text, normalisedOut);
		case kAttack	:	return string2ms(text, normalisedOut);
		case kLength	:	return string2secs(text, 30.0f, sustainSeconds, normalisedOut);
		case kHold		:	return string2list(text, "release", "hold", normalisedOut);
		case kRelease	:	return string2secs(text, 10.0f, releaseSeconds, normalisedOut);
		case kGuitAmp	:	return string2dB(text, normalisedOut);
		case kVolume	:	return string2dB(text, normalisedOut);
		default			:	return false;
	}
}

} // namespace classic
