// Copyright (c) 2011, 2026 David Hyman
// SPDX-License-Identifier: MIT

#include "Processor.h"
#include "ids.h"

#include <cstring>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace infinuitar {

Processor::Processor ()
{
	setControllerClass (kControllerUID);
}

tresult PLUGIN_API Processor::initialize (FUnknown* context)
{
	tresult result = AudioEffect::initialize (context);
	if (result != kResultOk)
		return result;

	addAudioInput (STR16 ("Mono In"), SpeakerArr::kMono);
	addAudioOutput (STR16 ("Stereo Out"), SpeakerArr::kStereo);
	return kResultOk;
}

tresult PLUGIN_API Processor::setBusArrangements (SpeakerArrangement* inputs, int32 numIns,
                                                  SpeakerArrangement* outputs, int32 numOuts)
{
	// Only mono in / stereo out.
	if (numIns == 1 && numOuts == 1 && inputs[0] == SpeakerArr::kMono &&
	    outputs[0] == SpeakerArr::kStereo)
		return AudioEffect::setBusArrangements (inputs, numIns, outputs, numOuts);
	return kResultFalse;
}

tresult PLUGIN_API Processor::process (ProcessData& data)
{
	// Parameter-only or flush calls: nothing to do with the buffers.
	if (data.numSamples <= 0 || data.numOutputs == 0)
		return kResultOk;

	AudioBusBuffers& out = data.outputs[0];
	if (out.numChannels < 2)
		return kResultOk;

	const auto numSamples = static_cast<size_t> (data.numSamples);
	const size_t numBytes = numSamples * sizeof (Sample32);
	Sample32* outL = out.channelBuffers32[0];
	Sample32* outR = out.channelBuffers32[1];

	const Sample32* in = (data.numInputs > 0 && data.inputs[0].numChannels > 0)
	                         ? data.inputs[0].channelBuffers32[0]
	                         : nullptr;
	if (!in)
	{
		std::memset (outL, 0, numBytes);
		std::memset (outR, 0, numBytes);
		out.silenceFlags = 0x3;
		return kResultOk;
	}

	if (outL != in)
		std::memcpy (outL, in, numBytes);
	if (outR != in)
		std::memcpy (outR, in, numBytes);

	out.silenceFlags = (data.inputs[0].silenceFlags & 0x1) ? 0x3 : 0;
	return kResultOk;
}

} // namespace infinuitar
