# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Checks that every library in QT.<module>.uses of a public qt_lib_<module>.pri file is defined
# in a public .pri file. Distributions may package the _private.pri files separately.
cmake_minimum_required(VERSION 3.16)
project(test_qmake_pri_libs LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core)

# Qt6HostInfo is already loaded when cross-compiling. Otherwise, the host Qt is the Qt under test.
if(NOT DEFINED QT6_HOST_INFO_MKSPECSDIR)
    find_package(Qt6HostInfo CONFIG REQUIRED PATHS "${Qt6_DIR}/.." NO_DEFAULT_PATH)
endif()
set(modules_dir "${QT6_INSTALL_PREFIX}/${QT6_HOST_INFO_MKSPECSDIR}/modules")
if(NOT EXISTS "${modules_dir}/qt_lib_core.pri")
    message(FATAL_ERROR "No qmake module .pri files found in ${modules_dir}.")
endif()

file(GLOB pri_files "${modules_dir}/qt_lib_*.pri")
list(FILTER pri_files EXCLUDE REGEX "_private\\.pri$")

set(used_libs "")
set(defined_libs "")
foreach(pri_file IN LISTS pri_files)
    file(STRINGS "${pri_file}" lines REGEX "^(QT\\.[^.]+\\.uses|QMAKE_LIBS_[A-Za-z0-9_]+) *=")
    foreach(line IN LISTS lines)
        if(line MATCHES "^QT\\.[^.]+\\.uses *=(.*)$")
            string(STRIP "${CMAKE_MATCH_1}" uses)
            separate_arguments(uses UNIX_COMMAND "${uses}")
            foreach(lib IN LISTS uses)
                string(REGEX REPLACE "/nolink$" "" lib "${lib}")
                string(TOUPPER "${lib}" lib)
                string(REPLACE "-" "_" lib "${lib}")
                list(APPEND used_libs "${lib}")
            endforeach()
        elseif(line MATCHES "^QMAKE_LIBS_([A-Za-z0-9_]+) *=")
            list(APPEND defined_libs "${CMAKE_MATCH_1}")
        endif()
    endforeach()
endforeach()

list(REMOVE_DUPLICATES used_libs)
foreach(lib IN LISTS used_libs)
    if(NOT lib IN_LIST defined_libs)
        message(SEND_ERROR "QMAKE_LIBS_${lib} is not defined in a public .pri file in "
            "${modules_dir}.")
    endif()
endforeach()
