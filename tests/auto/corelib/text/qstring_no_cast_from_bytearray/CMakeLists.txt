# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

#####################################################################
## tst_qstring_no_cast_from_bytearray Test:
#####################################################################

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qstring_no_cast_from_bytearray LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

qt_internal_add_test(tst_qstring_no_cast_from_bytearray
    SOURCES
        tst_qstring_no_cast_from_bytearray.cpp
    DEFINES
        QT_NO_CAST_FROM_BYTEARRAY
    # No test functions besides init/cleanup, so there is nothing to discover.
    DISABLE_TESTCASE_DISCOVERY
)
