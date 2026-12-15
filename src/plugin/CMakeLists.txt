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

    # No custom AU view. The SDK's AU wrapper always advertises kAudioUnitProperty_CocoaUI, and when
    # the VST3 controller has no editor (ours has none: hosts show generic controls) its Cocoa view
    # class crashes while cleaning up (aucocoaview.mm calls [self dealloc] on a failed init).
    # Ableton Live asks for that view as soon as the AU is loaded. So the wrapper is compiled from
    # a copy of auwrapper.mm that reports the property as unsupported, as an AU without a custom
    # view should. The two edits are checked here: if the SDK changes, configuration stops.
    get_target_property(INFINUITAR_AU_SOURCES InfinuitarClassic_AU SOURCES)
    set(INFINUITAR_AUWRAPPER_SRC "")
    foreach(src IN LISTS INFINUITAR_AU_SOURCES)
        if(src MATCHES "/auwrapper/auwrapper\\.mm$")
            set(INFINUITAR_AUWRAPPER_SRC "${src}")
        endif()
    endforeach()
    if(NOT INFINUITAR_AUWRAPPER_SRC)
        message(FATAL_ERROR "auwrapper.mm not found in InfinuitarClassic_AU's sources")
    endif()
    file(READ "${INFINUITAR_AUWRAPPER_SRC}" INFINUITAR_AUWRAPPER_TEXT)
    # (SDK text, replacement) pairs; CMake turns the \n and \t into newlines and tabs. Plain
    # variables, not a list: the C++ text has semicolons.
    set(INFINUITAR_FROM_1 "outDataSize = sizeof (AudioUnitCocoaViewInfo);\n\t\t\treturn noErr;")	# GetPropertyInfo
    set(INFINUITAR_TO_1 "return kAudioUnitErr_InvalidProperty; // INFINUITAR Classic: no custom view")
    set(INFINUITAR_FROM_2 "case kAudioUnitProperty_CocoaUI:\n\t\t{\n\t\t\tAutoreleasePool ap;")	# GetProperty
    set(INFINUITAR_TO_2 "case kAudioUnitProperty_CocoaUI:\n\t\t{\n\t\t\tif (true) return kAudioUnitErr_InvalidProperty; // INFINUITAR Classic: no custom view\n\t\t\tAutoreleasePool ap;")
    foreach(i 1 2)
        string(FIND "${INFINUITAR_AUWRAPPER_TEXT}" "${INFINUITAR_FROM_${i}}" pos)
        if(pos EQUAL -1)
            message(FATAL_ERROR "auwrapper.mm changed: cannot apply no-custom-view edit ${i}")
        endif()
        string(REPLACE "${INFINUITAR_FROM_${i}}" "${INFINUITAR_TO_${i}}"
            INFINUITAR_AUWRAPPER_TEXT "${INFINUITAR_AUWRAPPER_TEXT}")
    endforeach()
    # Written to a scratch file, then copied with COPYONLY: no @VAR@ substitution, and the copy is
    # only touched when its content changes, so reconfiguring doesn't force a rebuild.
    set(INFINUITAR_AUWRAPPER_COPY "${CMAKE_CURRENT_BINARY_DIR}/au/auwrapper.mm")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/au/auwrapper.mm.new" "${INFINUITAR_AUWRAPPER_TEXT}")
    configure_file("${CMAKE_CURRENT_BINARY_DIR}/au/auwrapper.mm.new" "${INFINUITAR_AUWRAPPER_COPY}" COPYONLY)
    list(TRANSFORM INFINUITAR_AU_SOURCES REPLACE ".*/auwrapper/auwrapper\\.mm$" "${INFINUITAR_AUWRAPPER_COPY}")
    set_property(TARGET InfinuitarClassic_AU PROPERTY SOURCES ${INFINUITAR_AU_SOURCES})
    get_filename_component(INFINUITAR_AUWRAPPER_DIR "${INFINUITAR_AUWRAPPER_SRC}" DIRECTORY)
    # its quoted includes ("auwrapper.h", "aucocoaview.h", ...) are beside the original
    target_include_directories(InfinuitarClassic_AU PRIVATE "${INFINUITAR_AUWRAPPER_DIR}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${INFINUITAR_AUWRAPPER_SRC}")
elseif(SMTG_MAC)
    message(WARNING "AUv2 target InfinuitarClassic_AU needs the Xcode generator (use the macos-* presets).")
endif()
