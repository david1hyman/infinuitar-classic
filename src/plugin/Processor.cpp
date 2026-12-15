// Copyright (c) 2011, 2026 David Hyman
// SPDX-License-Identifier: MIT

#include "Processor.h"
#include "ids.h"

#include "base/source/fstreamer.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"

#include <algorithm>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace infinuitar {

namespace {

// Host values should be in [0, 1]; NaN becomes 0.
float clampNormalised (ParamValue v)
{
	return static_cast<float> (std::min (1.0, std::max (0.0, v)));
}

} // namespace

bool readState (IBStream* state, std::array<float, classic::kNumParams>& values)
{
	if (!state)
		return false;
	IBStreamer streamer (state, kLittleEndian);
	int32 version = 0;
	if (!streamer.readInt32 (version) || (version != 1 && version != kStateVersion))
		return false;
	std::array<float, classic::kNumParams> read {};
	for (int id = 0; id < classic::kNumParams; ++id)
	{
		float& v = read[id];
		if (version == 1 && id == classic::kAttack)
		{
			// version 1 had no Attack Time: use its default, the 2011 attack
			v = classic::paramInfo (classic::kAttack).defaultNormalised;
			continue;
		}
		if (!streamer.readFloat (v) || !(v >= 0.0f && v <= 1.0f))
			return false;
	}
	values = read;
	return true;
}

Processor::Processor ()
{
	setControllerClass (kControllerUID);
	for (int id = 0; id < classic::kNumParams; ++id)
		params[id].store (classic::paramInfo (static_cast<classic::ParamId> (id)).defaultNormalised);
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
	// Mono or stereo in, stereo out. A stereo input is summed to mono: the 2011 plug-in was mono
	// in, and Ableton Live only hosts Audio Unit effects as stereo in / stereo out.
	if (numIns == 1 && numOuts == 1 &&
	    (inputs[0] == SpeakerArr::kMono || inputs[0] == SpeakerArr::kStereo) &&
	    outputs[0] == SpeakerArr::kStereo)
		return AudioEffect::setBusArrangements (inputs, numIns, outputs, numOuts);
	return kResultFalse;
}

tresult PLUGIN_API Processor::setupProcessing (ProcessSetup& newSetup)
{
	// Not called while processing, so the engine may allocate here.
	if (canProcessSampleSize (newSetup.symbolicSampleSize) != kResultTrue)
		return kResultFalse;
	if (!engine.prepare (newSetup.sampleRate))
		return kResultFalse;
	monoIn.assign (static_cast<size_t> (std::max<int32> (newSetup.maxSamplesPerBlock, 1)), 0.0f);
	syncEngineParameters ();
	return AudioEffect::setupProcessing (newSetup);
}

tresult PLUGIN_API Processor::setActive (TBool state)
{
	if (state)
	{
		syncEngineParameters ();
		engine.reset ();
	}
	return AudioEffect::setActive (state);
}

uint32 PLUGIN_API Processor::getTailSamples ()
{
	// A held voice sounds for as long as Hold stays on, so never stop calling process on silence.
	return kInfiniteTail;
}

void Processor::syncEngineParameters ()
{
	for (int id = 0; id < classic::kNumParams; ++id)
	{
		const auto pid = static_cast<classic::ParamId> (id);
		const float v = params[id].load (std::memory_order_relaxed);
		if (engine.getParameter (pid) != v)
			engine.setParameter (pid, v);
	}
}

tresult PLUGIN_API Processor::process (ProcessData& data)
{
	// Parameter changes: the last point of each queue, applied at block start (sample-accurate
	// automation is not needed).
	if (IParameterChanges* changes = data.inputParameterChanges)
	{
		const int32 numQueues = changes->getParameterCount ();
		for (int32 i = 0; i < numQueues; ++i)
		{
			IParamValueQueue* queue = changes->getParameterData (i);
			if (!queue)
				continue;
			const ParamID id = queue->getParameterId ();
			const int32 numPoints = queue->getPointCount ();
			if (id >= static_cast<ParamID> (classic::kNumParams) || numPoints <= 0)
				continue;
			int32 sampleOffset = 0;
			ParamValue value = 0.0;
			if (queue->getPoint (numPoints - 1, sampleOffset, value) == kResultTrue)
				params[id].store (clampNormalised (value), std::memory_order_relaxed);
		}
	}
	syncEngineParameters ();

	// Parameter-only or flush calls: nothing to do with the buffers.
	if (data.numSamples <= 0 || data.numOutputs == 0 || !data.outputs)
		return kResultOk;

	AudioBusBuffers& out = data.outputs[0];
	if (out.numChannels < 2 || !out.channelBuffers32)
		return kResultOk;

	Sample32* outL = out.channelBuffers32[0];
	Sample32* outR = out.channelBuffers32[1];
	if (!outL)
		std::swap (outL, outR);	// the engine needs a first channel; outR may be null
	if (!outL)
		return kResultOk;

	const Sample32* inL = nullptr;
	const Sample32* inR = nullptr;
	if (data.numInputs > 0 && data.inputs && data.inputs[0].numChannels > 0 &&
	    data.inputs[0].channelBuffers32)
	{
		inL = data.inputs[0].channelBuffers32[0];
		if (data.inputs[0].numChannels > 1)
			inR = data.inputs[0].channelBuffers32[1];
	}
	if (!inL)
		std::swap (inL, inR);

	if (inL && inR && !monoIn.empty ())
	{
		// Stereo in: (L + R) / 2, in chunks of monoIn's size. Summed into monoIn, not into an
		// output buffer, because the host may process in place (outL == inL).
		const int32 chunk = static_cast<int32> (monoIn.size ());
		for (int32 start = 0; start < data.numSamples; start += chunk)
		{
			const int32 n = std::min (chunk, data.numSamples - start);
			for (int32 k = 0; k < n; ++k)
				monoIn[k] = 0.5f * (inL[start + k] + inR[start + k]);
			engine.process (monoIn.data (), outL + start, outR ? outR + start : nullptr, n);
		}
		out.silenceFlags = 0;
		return kResultOk;
	}

	// Mono in. With no input the engine writes silence.
	const Sample32* in = inL;
	engine.process (in, outL, outR, data.numSamples);
	out.silenceFlags = in ? 0 : 0x3;
	return kResultOk;
}

tresult PLUGIN_API Processor::setState (IBStream* state)
{
	std::array<float, classic::kNumParams> values {};
	if (!readState (state, values))
		return kResultFalse;
	for (int id = 0; id < classic::kNumParams; ++id)
		params[id].store (values[id], std::memory_order_relaxed);
	return kResultOk;
}

tresult PLUGIN_API Processor::getState (IBStream* state)
{
	if (!state)
		return kResultFalse;
	IBStreamer streamer (state, kLittleEndian);
	if (!streamer.writeInt32 (kStateVersion))
		return kResultFalse;
	for (int id = 0; id < classic::kNumParams; ++id)
	{
		if (!streamer.writeFloat (params[id].load (std::memory_order_relaxed)))
			return kResultFalse;
	}
	return kResultOk;
}

} // namespace infinuitar
