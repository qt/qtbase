# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.16)
project(compilefail LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core)

include(cases.cmake)

add_library(compilefail_sanity OBJECT compilefail.cpp)
target_link_libraries(compilefail_sanity PRIVATE Qt6::Core)

foreach(case IN LISTS compile_fail_cases)
    add_library(compilefail_${case} OBJECT EXCLUDE_FROM_ALL compilefail.cpp)
    target_link_libraries(compilefail_${case} PRIVATE Qt6::Core)
    target_compile_definitions(compilefail_${case} PRIVATE CASE_${case})
endforeach()
