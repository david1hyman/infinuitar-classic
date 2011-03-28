//-------------------------------------------------------------------------------------------------------
// INFINUITAR
//
// Category     : VST 2.x plug-in
// Filename     : INFINUITARmain.cpp
// Created by   : David Hyman
// Description  : Infinite guitar sustain
//
// Copyright (c) 2011 David Hyman
// SPDX-License-Identifier: MIT
//-------------------------------------------------------------------------------------------------------

#ifndef __INFINUITAR__
#include "INFINUITAR.h"
#endif

//-------------------------------------------------------------------------------------------------------
AudioEffect* createEffectInstance (audioMasterCallback audioMaster)
{
	return new INFINUITAR (audioMaster);
}

