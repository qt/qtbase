# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

include(QtRunCMake)
include(${RunCMake_SOURCE_DIR}/cases.cmake)

# Compilers print diagnostics to stdout or stderr, depending on the compiler and generator.
set(RunCMake_TEST_OUTPUT_MERGE 1)
set(RunCMake_TEST_BINARY_DIR "${RunCMake_BINARY_DIR}/build")
set(configure_options "-DQt6_DIR=${Qt6_DIR}")
if(TEST_TOOLCHAIN_FILE)
    list(APPEND configure_options "-DCMAKE_TOOLCHAIN_FILE=${TEST_TOOLCHAIN_FILE}")
endif()
run_cmake_with_options(configure ${configure_options})

set(RunCMake_TEST_NO_CLEAN TRUE)
run_cmake_command(sanity ${CMAKE_COMMAND} --build .)

file(READ "${RunCMake_SOURCE_DIR}/compilefail.cpp" source)
set(RunCMake_TEST_EXPECT_RESULT 1)
foreach(case IN LISTS compile_fail_cases)
    string(FIND "${source}" "defined(CASE_${case})\n" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "No snippet for CASE_${case} in compilefail.cpp.")
    endif()
    string(SUBSTRING "${source}" 0 ${pos} before)
    string(REGEX MATCHALL "\n" newlines "${before}")
    list(LENGTH newlines line)
    math(EXPR line "${line} + 2")

    # GCC and Clang print "compilefail.cpp:<line>:", MSVC prints "compilefail.cpp(<line>)".
    set(RunCMake_TEST_EXPECT_stdout "compilefail\\.cpp[:(]${line}[:)]")
    run_cmake_command(${case} ${CMAKE_COMMAND} --build . --target compilefail_${case})
endforeach()
