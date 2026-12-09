// Copyright (c) 2011, 2026 David Hyman
// SPDX-License-Identifier: MIT

#include "Controller.h"

using namespace Steinberg;

namespace infinuitar {

tresult PLUGIN_API Controller::initialize (FUnknown* context)
{
	return EditControllerEx1::initialize (context);
}

} // namespace infinuitar
