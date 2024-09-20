# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qcoreapplication LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

if(NOT QT_FEATURE_private_tests)
    return()
endif()

#####################################################################
## tst_qcoreapplication Test:
#####################################################################

if (WIN32)
    set(target_version "1.2.3.4")
else()
    set(target_version "1.2.3")
endif()

qt_internal_add_test(tst_qcoreapplication
    VERSION ${target_version}
    SOURCES
        tst_qcoreapplication.cpp tst_qcoreapplication.h
        apphelper.h
    LIBRARIES
        Qt::CorePrivate
)

if (APPLE)
    set_target_properties(tst_qcoreapplication PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_VERSION "${target_version}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "1.2"
    )
endif()

if (ANDROID)
    set_property(TARGET tst_qcoreapplication PROPERTY QT_ANDROID_VERSION_NAME ${target_version})
endif()

qt_internal_add_test(tst_static_qcoreapplication
    SOURCES
        tst_static_qcoreapplication.cpp
        maybeshow.h
    LIBRARIES
        Qt::CorePrivate
    DISABLE_TESTCASE_DISCOVERY # Only has one testcase, and may qFatal when running -functions
)

if(QT_FEATURE_process)
    qt_internal_add_executable(apphelper_core
        OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/"
        SOURCES
            apphelper.cpp
            maybeshow.h
        LIBRARIES
            Qt::CorePrivate
    )
    set_target_properties(apphelper_core PROPERTIES OUTPUT_NAME apphelper)

    add_dependencies(tst_qcoreapplication
        apphelper_core
    )

    if(QT_FEATURE_library)
        qt_internal_add_cmake_library(apphelper_core_plugin
            MODULE
            SOURCES
                apphelper_plugin.cpp
            NO_PCH_SOURCES
                apphelper_plugin.cpp
            LIBRARIES
                Qt::Core
        )
        set_target_properties(apphelper_core_plugin PROPERTIES DEBUG_POSTFIX "")
        qt_autogen_tools_initial_setup(apphelper_core_plugin)
        add_dependencies(apphelper_core apphelper_core_plugin)
    endif()
endif()
