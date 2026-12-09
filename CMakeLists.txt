# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.25)

# Must be set before project(); the presets set it too.
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version (Xcode 27 minimum)")

project(InfinuitarClassic
    VERSION 1.0.0
    DESCRIPTION "INFINUITAR Classic: the 2011 INFINUITAR as a VST3 / AUv2 plug-in"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- VST3 SDK (extern/vst3sdk, v3.8.1_build_84) -------------------------------
# Cache defaults; override with -D or a preset.
set(SMTG_ENABLE_VSTGUI_SUPPORT OFF CACHE BOOL "No VSTGUI: the plug-in uses the host's generic UI")
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "Do not build the SDK's example plug-ins")
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "Do not build the SDK's hosting examples (the validator is still built)")
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "Do not symlink the plug-in into the user's VST3 folder")
if(APPLE)
    # The Apple AudioUnitSDK (extern/AudioUnitSDK, AudioUnitSDK-1.4.0). In SDK 3.8.1 this is
    # SMTG_AUDIOUNIT_SDK_PATH; SMTG_COREAUDIO_SDK_PATH is for the old "CoreAudio SDK" layout.
    set(SMTG_AUDIOUNIT_SDK_PATH "${CMAKE_CURRENT_SOURCE_DIR}/extern/AudioUnitSDK" CACHE PATH "Apple AudioUnitSDK")
    # Ad-hoc signing for local and CI builds. Release signing is done separately.
    set(SMTG_CODE_SIGN_IDENTITY_MAC "-" CACHE STRING "macOS code sign identity")
endif()

add_subdirectory(extern/vst3sdk)
smtg_enable_vst3_sdk()

# --- DSP library and tests -------------------------------------------------------
enable_testing()
add_subdirectory(src/dsp)         # classic_dsp: the SDK-free core
option(CLASSIC_BUILD_TESTS "Build the classic_tests unit tests" ON)
if(CLASSIC_BUILD_TESTS)
    add_subdirectory(tests)
endif()

# --- Plug-in (VST3 + AUv2) ------------------------------------------------------
add_subdirectory(src/plugin)
