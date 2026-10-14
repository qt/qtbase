# Copyright (C) 2026 Intel Corporation.
# SPDX-License-Identifier: BSD-3-Clause

if(ANDROID OR OHOS)
    return()
endif()

## This plugin fails to load because it references an undefined imported data
## symbol. That linker trick does not work with the Windows linker, and on QNX,
## the dynamic loader crashes on exit if we try to load it (tracked as
## QTBUG-114682).
if(NOT WIN32 AND NOT QNX)
    qt_internal_add_cmake_library(tst_qfactoryloader_badplugin
        MODULE
        OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../bad/bin"
        SOURCES
        badplugin.cpp badplugin.h
        LIBRARIES
        Qt::Core
    )

    if(APPLE)
        target_link_options(tst_qfactoryloader_badplugin PRIVATE "-Wl,-undefined,dynamic_lookup")
    elseif(FEATURE_elf)
        # This should be the default, but just in case the user changed it
        target_link_options(tst_qfactoryloader_badplugin PRIVATE "-Wl,--allow-shlib-undefined" "-Wl,-z,undefs")
    endif()

    add_dependencies(tst_qfactoryloader tst_qfactoryloader_badplugin)

    qt_autogen_tools_initial_setup(tst_qfactoryloader_badplugin)
endif()

## This plugin fails to load because the helper library it links against
## ("missinglib") is not on the runtime search path.
qt_internal_add_cmake_library(tst_qfactoryloader_missinglib
    SHARED
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../baddep"
    SOURCES
        missinglib.cpp missinglib.h
    LIBRARIES
        Qt::Core
)
qt_internal_add_cmake_library(tst_qfactoryloader_badplugin2
    MODULE
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/../bad/bin"
    SOURCES
        badplugin2.cpp badplugin2.h
    LIBRARIES
        Qt::Core
        tst_qfactoryloader_missinglib
)

# On Apple, record the dependency as "@rpath/..." rather than an absolute
# build-tree path, so that stripping badplugin2's rpath below is enough to
# make the library unfindable at load time.
set_target_properties(tst_qfactoryloader_missinglib PROPERTIES
    MACOSX_RPATH ON
    INSTALL_NAME_DIR "@rpath"
    BUILD_WITH_INSTALL_NAME_DIR ON
)
set_target_properties(tst_qfactoryloader_badplugin2 PROPERTIES
    SKIP_BUILD_RPATH ON
)

add_dependencies(tst_qfactoryloader tst_qfactoryloader_badplugin2)

qt_autogen_tools_initial_setup(tst_qfactoryloader_badplugin2)
