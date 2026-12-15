// Copyright (c) 2011, 2026 David Hyman
// SPDX-License-Identifier: MIT

#include "Controller.h"
#include "Params.h"
#include "Processor.h"

#include "pluginterfaces/base/ustring.h"

#include <array>
#include <string>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace infinuitar {

namespace {

// One of the 8 parameters (the 2011 seven plus Attack Time). Names, units, defaults and text come from classic::Params, so the
// host shows the 2011 display strings. VST3 parameter IDs equal the classic::ParamId values.
class ClassicParameter : public Parameter
{
public:
	explicit ClassicParameter (classic::ParamId id) : id (id)
	{
		const classic::ParamInfo& p = classic::paramInfo (id);
		UString (info.title, USTRINGSIZE (info.title)).fromAscii (p.name);
		UString (info.shortTitle, USTRINGSIZE (info.shortTitle)).fromAscii (p.name);
		UString (info.units, USTRINGSIZE (info.units)).fromAscii (p.units);
		info.id = static_cast<ParamID> (id);
		info.stepCount = p.stepCount;
		info.defaultNormalizedValue = p.defaultNormalised;
		info.unitId = kRootUnitId;
		info.flags = ParameterInfo::kCanAutomate;
		setNormalized (p.defaultNormalised);
	}

	void toString (ParamValue valueNormalized, String128 string) const SMTG_OVERRIDE
	{
		const std::string text = classic::paramToString (id, static_cast<float> (valueNormalized));
		UString (string, 128).fromAscii (text.c_str ());
	}

	bool fromString (const TChar* string, ParamValue& valueNormalized) const SMTG_OVERRIDE
	{
		if (!string)
			return false;
		// Every valid text is ASCII; anything else is rejected.
		std::string text;
		for (int32 i = 0; i < 128 && string[i] != 0; ++i)
		{
			if (string[i] > 0x7F)
				return false;
			text.push_back (static_cast<char> (string[i]));
		}
		float v = 0.0f;
		if (!classic::paramFromString (id, text, v))
			return false;
		valueNormalized = v;
		return true;
	}

private:
	classic::ParamId id;
};

} // namespace

tresult PLUGIN_API Controller::initialize (FUnknown* context)
{
	tresult result = EditControllerEx1::initialize (context);
	if (result != kResultOk)
		return result;

	for (int id = 0; id < classic::kNumParams; ++id)
		parameters.addParameter (new ClassicParameter (static_cast<classic::ParamId> (id)));
	return kResultOk;
}

tresult PLUGIN_API Controller::setComponentState (IBStream* state)
{
	std::array<float, classic::kNumParams> values {};
	if (!readState (state, values))
		return kResultFalse;
	for (int id = 0; id < classic::kNumParams; ++id)
		setParamNormalized (static_cast<ParamID> (id), values[id]);
	return kResultOk;
}

} // namespace infinuitar
