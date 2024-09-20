# Copyright (C) 2022 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

#####################################################################
## tst_qinputmethod Test:
#####################################################################

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qinputmethod LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

if(APPLE)
    enable_language(OBJCXX)
    set_source_files_properties(tst_qinputmethod.cpp PROPERTIES LANGUAGE OBJCXX)
endif()

qt_internal_add_test(tst_qinputmethod
    SOURCES
        tst_qinputmethod.cpp
    LIBRARIES
        Qt::CorePrivate
        Qt::Gui
        Qt::GuiPrivate
    # Test functions depend on state set by earlier ones.
    DISABLE_TESTCASE_DISCOVERY
)
