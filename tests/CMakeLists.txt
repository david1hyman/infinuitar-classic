# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT

include(FetchContent)
FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.9.1
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(Catch2)
list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
include(Catch)

add_executable(classic_tests
    test_dspModules.cpp
    test_voice.cpp
    test_params.cpp
    test_engine.cpp
    test_pitch.cpp
    support/Signals.cpp
)
target_link_libraries(classic_tests PRIVATE classic_dsp Catch2::Catch2WithMain)
target_include_directories(classic_tests PRIVATE support)
target_compile_features(classic_tests PRIVATE cxx_std_17)
if(APPLE)
    # Apple Silicon kills unsigned executables, and the SDK's build settings leave this one
    # unsigned. catch_discover_tests runs the binary right after linking, so ad-hoc sign first.
    add_custom_command(TARGET classic_tests POST_BUILD
        COMMAND codesign --force --sign - "$<TARGET_FILE:classic_tests>")
endif()
catch_discover_tests(classic_tests)
