# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

#####################################################################
## tst_qsharedpointer Test:
#####################################################################

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qsharedpointer LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

qt_internal_add_test(tst_qsharedpointer
    SOURCES
        forwarddeclared.cpp
        nontracked.cpp
        wrapper.cpp
        tst_qsharedpointer.cpp
    LIBRARIES
        Qt::CorePrivate
        Qt::TestPrivate
)

if(QT_FEATURE_process AND NOT ANDROID AND NOT OHOS)
    qt_internal_add_executable(qsharedpointer_trackinghelper
        NO_INSTALL
        OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        SOURCES
            trackinghelper.cpp
            ../../../../shared/disablecoredumps.cpp
        LIBRARIES
            Qt::Core
    )
    add_dependencies(tst_qsharedpointer qsharedpointer_trackinghelper)
endif()

if(TARGET Qt6::Core)
    # In-tree build: find the Qt packages in the build dir.
    qt_internal_set_up_build_dir_package_paths()
endif()
find_package(Qt6 REQUIRED COMPONENTS TestInternalsPrivate)
set(compilefail_args "")
if(CMAKE_TOOLCHAIN_FILE)
    list(APPEND compilefail_args "-DTEST_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
endif()
qt_internal_add_RunCMake_test(qsharedpointer_compilefail TEST_DIR compilefail ${compilefail_args})
