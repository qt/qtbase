# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

#####################################################################
## tst_qevent Test:
#####################################################################

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qevent LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

qt_internal_add_test(tst_qevent
    SOURCES
        tst_qevent.cpp
    LIBRARIES
        Qt::Gui
        Qt::CorePrivate
    # exhaustEventTypeRegistration needs registerEventType to have run first.
    DISABLE_TESTCASE_DISCOVERY
)
