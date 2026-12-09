# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT

# classic_dsp: the SDK-free DSP core. Must not include any VST3, AU or OS header.
add_library(classic_dsp STATIC
    dspModules.cpp
    dspModules.h
)
target_include_directories(classic_dsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(classic_dsp PUBLIC cxx_std_17)
set_target_properties(classic_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
