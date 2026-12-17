# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

#####################################################################
## tst_bench_qmimedatabase Binary:
#####################################################################

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_bench_qmimedatabase LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

file(GLOB_RECURSE mimetypes_files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} files/*)

qt_internal_add_benchmark(tst_bench_qmimedatabase
    SOURCES
        tst_bench_qmimedatabase.cpp
    LIBRARIES
        Qt::Test
    TESTDATA ${mimetypes_files}
)
