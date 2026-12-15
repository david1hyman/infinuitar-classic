// Copyright (c) 2011, 2026 David Hyman
// SPDX-License-Identifier: MIT

#pragma once

#include "Engine.h"
#include "Params.h"

#include "public.sdk/source/vst/vstaudioeffect.h"

#include <array>
#include <atomic>
#include <vector>

namespace infinuitar {

// State blob written by Processor::getState and read by setState and
// Controller::setComponentState: int32 version, then kNumParams floats (normalised, ParamId
// order), little-endian. Version 1, from before Attack Time was added, held 7 floats without it;
// it still loads, with Attack Time at its default (100 ms).
constexpr Steinberg::int32 kStateVersion = 2;

// Reads a state blob into values. Returns false, leaving values untouched, on a null stream,
// an unknown version, a short read, or a value outside [0, 1].
bool readState (Steinberg::IBStream* state, std::array<float, classic::kNumParams>& values);

// VST3 audio processor: 1 input (mono, or stereo summed to mono), 1 stereo output, running
// classic::Engine.
class Processor : public Steinberg::Vst::AudioEffect
{
public:
	Processor ();

	static Steinberg::FUnknown* createInstance (void*)
	{
		return static_cast<Steinberg::Vst::IAudioProcessor*> (new Processor ());
	}

	Steinberg::tresult PLUGIN_API initialize (Steinberg::FUnknown* context) SMTG_OVERRIDE;
	Steinberg::tresult PLUGIN_API setBusArrangements (Steinberg::Vst::SpeakerArrangement* inputs,
	                                                  Steinberg::int32 numIns,
	                                                  Steinberg::Vst::SpeakerArrangement* outputs,
	                                                  Steinberg::int32 numOuts) SMTG_OVERRIDE;
	Steinberg::tresult PLUGIN_API setupProcessing (Steinberg::Vst::ProcessSetup& newSetup) SMTG_OVERRIDE;
	Steinberg::tresult PLUGIN_API setActive (Steinberg::TBool state) SMTG_OVERRIDE;
	Steinberg::tresult PLUGIN_API process (Steinberg::Vst::ProcessData& data) SMTG_OVERRIDE;
	Steinberg::uint32 PLUGIN_API getTailSamples () SMTG_OVERRIDE;

	Steinberg::tresult PLUGIN_API setState (Steinberg::IBStream* state) SMTG_OVERRIDE;
	Steinberg::tresult PLUGIN_API getState (Steinberg::IBStream* state) SMTG_OVERRIDE;

private:
	// Copies any value in params that differs from the engine's into the engine.
	void syncEngineParameters ();

	// The current normalised values. setState may run on another thread than process, so the
	// values live here and the engine picks them up at the start of the next block.
	static_assert (std::atomic<float>::is_always_lock_free,
	               "process() reads these on the audio thread: they must not take a lock");
	std::array<std::atomic<float>, classic::kNumParams> params;
	classic::Engine engine;
	// A stereo input is summed to mono here (sized in setupProcessing; no audio-thread allocation).
	std::vector<float> monoIn;
};

} // namespace infinuitar
