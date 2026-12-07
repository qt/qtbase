#!cmake -P

cmake_minimum_required(VERSION 3.25)

# Test all expected incoming arguments are set:
set(missing_variables "")
foreach(var IN ITEMS TEST_NAME WORKING_DIRECTORY TEST_SCRIPT
                     TEST_PROPERTIES TEST_CONFIG)
    if(NOT DEFINED ${var})
        list(APPEND missing_variables ${var})
    endif()
endforeach()
if(missing_variables)
    list(JOIN missing_variables ", " missing_vars_string)
    message(FATAL_ERROR "The following required variable(s) are unset: ${missing_vars_string}")
endif()

# Per-config names, so that concurrent Debug and Release discoveries don't collide.
set(functions_stdout_file "${CMAKE_CURRENT_BINARY_DIR}/${TEST_NAME}${TEST_CONFIG}_functions.out")
set(functions_stderr_file "${CMAKE_CURRENT_BINARY_DIR}/${TEST_NAME}${TEST_CONFIG}_functions.err")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "TESTARGS=\"-functions\"" --unset=QT_MESSAGE_PATTERN --
                            "${CMAKE_COMMAND}" -P "${TEST_SCRIPT}"
    WORKING_DIRECTORY "${WORKING_DIRECTORY}"
    RESULT_VARIABLE functions_result
    OUTPUT_FILE "${functions_stdout_file}"
    ERROR_FILE "${functions_stderr_file}"
)
file(READ "${functions_stdout_file}" all_test_functions)
file(READ "${functions_stderr_file}" all_qmltest_functions)
set(testlib_type "QTestLib test")
if(NOT all_test_functions AND all_qmltest_functions)
    # The QML testlib for some reason outputs on stderr, unlike qtestlib
    set(all_test_functions ${all_qmltest_functions})
    set(testlib_type "QuickTest test")
endif()
string(REGEX REPLACE "(\r?\n)+" ";" all_functions "${all_test_functions}")
list(FILTER all_functions EXCLUDE REGEX "^$") # Remove empty lines

set(test_properties_text "")
foreach(prop IN LISTS TEST_PROPERTIES)
    string(APPEND test_properties_text " [=[${prop}]=]")
endforeach()
string(STRIP "${test_properties_text}" test_properties_text)

set(working_directory_text "")
if(WORKING_DIRECTORY)
    set(working_directory_text "WORKING_DIRECTORY [=[${WORKING_DIRECTORY}]=]")
endif()

string(CONFIGURE [==[# Qt generated Testfile for @testlib_type@ @TEST_NAME@

set(shared_test_properties
    SKIP_REGULAR_EXPRESSION "\nTotals: [012] passed, 0 failed, [0-9]+ skipped, [0-9]+ blacklisted"
    @working_directory_text@

    # Additional properties, if set:
    @test_properties_text@
)

if(NOT DEFINED CMAKE_COMMAND)
    set(CMAKE_COMMAND "@CMAKE_COMMAND@")
endif()
set(test_script "@TEST_SCRIPT@")

# Tests start here:
]==] file_output_content @ONLY)
set(any_tests_added OFF)
foreach(fn IN LISTS all_functions)
    # Verify that the line is formatted somewhat like a function,
    # ie. no whitespace and ends with (). Otherwise output an error.
    # Most likely this happens when a QMLTEST is missing some plugins
    # and outputs error messages instead of function names.
    if(NOT ("${fn}" MATCHES "^[^ \r\n\t]+\\(\\)$"))
        message(WARNING "Unexpected line while discovering tests in ${TEST_NAME}: '${fn}'")
        continue()
    endif()

    # Strip out the () at the end
    string(REGEX REPLACE "\\(\\)$" "" fn "${fn}")
    set(test_target_name "[=[${TEST_NAME}::${fn}]=]")

    string(CONFIGURE
[==[

add_test(@test_target_name@
    "${CMAKE_COMMAND}" -E env "TESTARGS=\"@fn@\"" --
        "${CMAKE_COMMAND}" -P "${test_script}"
)
set_tests_properties(@test_target_name@
    PROPERTIES
        ${shared_test_properties}
)
]==] test_entry @ONLY)
    set(any_tests_added ON)
    string(APPEND file_output_content ${test_entry})
    message(STATUS "Added test: ${TEST_NAME}::${fn}")
endforeach()

if(NOT ${any_tests_added})
    file(READ "${functions_stderr_file}" functions_stderr)
    message(FATAL_ERROR "No testcases were detected for ${TEST_NAME}.\n"
        "Running '-functions' via ${TEST_SCRIPT} exited with: ${functions_result}\n"
        "stderr:\n${functions_stderr}")
endif()

file(CONFIGURE
    OUTPUT CTestTestfile_${TEST_NAME}${TEST_CONFIG}.cmake
    CONTENT "${file_output_content}"
    @ONLY
)
