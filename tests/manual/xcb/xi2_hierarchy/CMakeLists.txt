# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(xi2_hierarchy LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

#####################################################################
## xi2_hierarchy Binary:
#####################################################################

find_package(XCB COMPONENTS XCB XINPUT)

qt_internal_add_manual_test(xi2_hierarchy
    GUI
    SOURCES
        main.cpp
    LIBRARIES
        Qt::Gui
        XCB::XCB
        XCB::XINPUT
)
