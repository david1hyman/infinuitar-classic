// Copyright (c) 2011, 2026 David Hyman
// SPDX-License-Identifier: MIT

#pragma once

#include "public.sdk/source/vst/vsteditcontroller.h"

namespace infinuitar {

// VST3 edit controller. No parameters yet; the host's generic UI will show them.
class Controller : public Steinberg::Vst::EditControllerEx1
{
public:
	static Steinberg::FUnknown* createInstance (void*)
	{
		return static_cast<Steinberg::Vst::IEditController*> (new Controller ());
	}

	Steinberg::tresult PLUGIN_API initialize (Steinberg::FUnknown* context) SMTG_OVERRIDE;
};

} // namespace infinuitar
