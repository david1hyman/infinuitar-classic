// Copyright (c) 2011, 2026 David Hyman
// SPDX-License-Identifier: MIT

#pragma once

#include "public.sdk/source/vst/vsteditcontroller.h"

namespace infinuitar {

// VST3 edit controller: the 7 parameters of the 2011 plug-in, with its display strings,
// plus Attack Time (2026).
// No editor; the host's generic UI shows them.
class Controller : public Steinberg::Vst::EditControllerEx1
{
public:
	static Steinberg::FUnknown* createInstance (void*)
	{
		return static_cast<Steinberg::Vst::IEditController*> (new Controller ());
	}

	Steinberg::tresult PLUGIN_API initialize (Steinberg::FUnknown* context) SMTG_OVERRIDE;
	Steinberg::tresult PLUGIN_API setComponentState (Steinberg::IBStream* state) SMTG_OVERRIDE;
};

} // namespace infinuitar
