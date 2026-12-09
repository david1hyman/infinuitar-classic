# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT

# classic_dsp: the SDK-free DSP core. Must not include any VST3, AU or OS header.
add_library(classic_dsp STATIC
    dspModules.cpp
    dspModules.h
    AddSynthClass.cpp
    AddSynthClass.h
    ShimmerClass.cpp
    ShimmerClass.h
    Params.cpp
    Params.h
    Engine.cpp
    Engine.h
    DenormalGuard.h
)
target_include_directories(classic_dsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(classic_dsp PUBLIC cxx_std_17)
set_target_properties(classic_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)

# The VST3 SDK adds -ffast-math globally. The DSP relies on NaN/Inf checks, which fast-math
# makes undefined, and the 2011 build did not use it. Added last so it wins.
target_compile_options(classic_dsp PUBLIC
    "$<$<COMPILE_LANG_AND_ID:CXX,Clang,AppleClang,GNU>:-fno-fast-math>")
