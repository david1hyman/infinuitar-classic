// Copyright (c) 2011, 2026 David Hyman
// SPDX-License-Identifier: MIT

#include "Controller.h"
#include "Processor.h"
#include "ids.h"
#include "version.h"

#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"

#define stringVendor     "INFINUITAR"
#define stringVendorURL  "https://github.com/david1hyman/infinuitar-classic"
#define stringVendorMail ""
#define stringPluginName "INFINUITAR Classic"

using namespace Steinberg;
using namespace Steinberg::Vst;

BEGIN_FACTORY_DEF (stringVendor, stringVendorURL, stringVendorMail)

	DEF_CLASS2 (INLINE_UID_FROM_FUID (infinuitar::kProcessorUID),
	            PClassInfo::kManyInstances,
	            kVstAudioEffectClass,
	            stringPluginName,
	            Vst::kDistributable,
	            infinuitar::kSubCategories,
	            FULL_VERSION_STR,
	            kVstVersionString,
	            infinuitar::Processor::createInstance)

	DEF_CLASS2 (INLINE_UID_FROM_FUID (infinuitar::kControllerUID),
	            PClassInfo::kManyInstances,
	            kVstComponentControllerClass,
	            stringPluginName " Controller",
	            0,
	            "",
	            FULL_VERSION_STR,
	            kVstVersionString,
	            infinuitar::Controller::createInstance)

END_FACTORY
