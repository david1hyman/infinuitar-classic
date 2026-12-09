// Copyright (c) 2011, 2026 David Hyman
// SPDX-License-Identifier: MIT

#pragma once

#include "pluginterfaces/base/funknown.h"

namespace infinuitar {

// Class IDs for INFINUITAR Classic, generated with uuidgen on 2026-12-09.
// Never change these: hosts identify the plug-in (and saved projects) by them.
// 5F64E4F3-3927-4B85-B105-E6523A5CF744
static const Steinberg::FUID kProcessorUID (0x5F64E4F3, 0x39274B85, 0xB105E652, 0x3A5CF744);
// C95E222F-8921-43FD-B43A-C9BC044C1AE5
static const Steinberg::FUID kControllerUID (0xC95E222F, 0x892143FD, 0xB43AC9BC, 0x044C1AE5);

// VST3 sub-category (Steinberg::Vst::PlugType::kFx).
constexpr const char* kSubCategories = "Fx";

} // namespace infinuitar
