# Copyright (c) 2011, 2026 David Hyman
# SPDX-License-Identifier: MIT

smtg_add_vst3plugin(InfinuitarClassic
    PACKAGE_NAME "INFINUITAR Classic"
    SOURCES_LIST
        ids.h
        version.h
        Processor.h
        Processor.cpp
        Controller.h
        Controller.cpp
        Factory.cpp
)

target_link_libraries(InfinuitarClassic
    PRIVATE
        sdk
        classic_dsp
)

# projectversion.h, generated from project(VERSION ...) and included by version.h.
# The SDK helper writes it to this directory's binary dir but adds PROJECT_BINARY_DIR
# to the include path, so add the real location too.
smtg_target_configure_version_file(InfinuitarClassic)
target_include_directories(InfinuitarClassic PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

if(SMTG_MAC)
    smtg_target_set_bundle(InfinuitarClassic
        BUNDLE_IDENTIFIER com.davidhyman.infinuitar.classic
        COMPANY_NAME "INFINUITAR"
    )
    # NSHumanReadableCopyright (the SDK sets "© <build year> <COMPANY_NAME>.").
    set_target_properties(InfinuitarClassic PROPERTIES
        MACOSX_BUNDLE_COPYRIGHT "Copyright © 2011, 2026 David Hyman")
endif()

# License texts, shipped in Contents/Resources of every bundle: our MIT license, the
# third-party notices (VST3 SDK MIT text), and the AudioUnitSDK's Apache-2.0 license, whose
# code the AU binary contains. The bundle-copy helper keeps file names, so give the Apache
# text a name that says whose it is.
configure_file(
    "${PROJECT_SOURCE_DIR}/extern/AudioUnitSDK/LICENSE.txt"
    "${CMAKE_CURRENT_BINARY_DIR}/notices/AudioUnitSDK-LICENSE.txt"
    COPYONLY
)
set(INFINUITAR_LICENSE_FILES
    "${PROJECT_SOURCE_DIR}/LICENSE"
    "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
    "${CMAKE_CURRENT_BINARY_DIR}/notices/AudioUnitSDK-LICENSE.txt"
)
smtg_target_add_plugin_resources(InfinuitarClassic RESOURCES ${INFINUITAR_LICENSE_FILES})

# --- AUv2 (macOS, Xcode generator only) -----------------------------------------
if(SMTG_MAC AND XCODE AND SMTG_ENABLE_AUV2_BUILDS)
    list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/extern/vst3sdk/cmake/modules")
    include(SMTG_AddVST3AuV2)

    # AudioComponent version: 0xMMMMmmbb (1.0.0 -> 65536).
    math(EXPR INFINUITAR_AU_VERSION
        "(${PROJECT_VERSION_MAJOR} << 16) | (${PROJECT_VERSION_MINOR} << 8) | ${PROJECT_VERSION_PATCH}")
    configure_file(
        "${PROJECT_SOURCE_DIR}/resources/au/Info.plist.in"
        "${CMAKE_CURRENT_BINARY_DIR}/au/Info.plist"
        @ONLY
    )

    smtg_target_add_auv2(InfinuitarClassic_AU
        BUNDLE_NAME "INFINUITAR Classic"
        BUNDLE_IDENTIFIER com.davidhyman.infinuitar.classic.au
        INFO_PLIST_TEMPLATE "${CMAKE_CURRENT_BINARY_DIR}/au/Info.plist"
        VST3_PLUGIN_TARGET InfinuitarClassic
    )
    # AudioUnitSDK 1.4.0 headers need C++23 (std::expected, concepts, std::span). Only the AU
    # wrapper target sees them; the plug-in itself stays C++17.
    set_target_properties(InfinuitarClassic_AU PROPERTIES CXX_STANDARD 23)
    # The component's own Contents/Resources (beside the embedded plugin.vst3).
    smtg_target_add_plugin_resources(InfinuitarClassic_AU RESOURCES ${INFINUITAR_LICENSE_FILES})
elseif(SMTG_MAC)
    message(WARNING "AUv2 target InfinuitarClassic_AU needs the Xcode generator (use the macos-* presets).")
endif()
