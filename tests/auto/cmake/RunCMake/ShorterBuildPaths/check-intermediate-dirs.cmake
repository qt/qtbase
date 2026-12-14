# Checks that CMAKE_INTERMEDIATE_DIR_STRATEGY ends up being ${expected_strategy} and
# CMAKE_AUTOGEN_INTERMEDIATE_DIR_STRATEGY ${expected_autogen_strategy}, and that the metatypes and
# AUTOGEN dirs are placed accordingly.
file(STRINGS "${RunCMake_TEST_BINARY_DIR}/CMakeCache.txt" cache_lines
    REGEX "^CMAKE_(AUTOGEN_)?INTERMEDIATE_DIR_STRATEGY:")

set(expected_CMAKE_INTERMEDIATE_DIR_STRATEGY "${expected_strategy}")
set(expected_CMAKE_AUTOGEN_INTERMEDIATE_DIR_STRATEGY "${expected_autogen_strategy}")

foreach(var IN ITEMS CMAKE_INTERMEDIATE_DIR_STRATEGY CMAKE_AUTOGEN_INTERMEDIATE_DIR_STRATEGY)
    set(expected "${expected_${var}}")
    # CMake uses FULL when the variable is not set.
    set(actual_strategy "FULL")
    foreach(line IN LISTS cache_lines)
        if(line MATCHES "^${var}:[A-Z]+=(.*)$")
            set(actual_strategy "${CMAKE_MATCH_1}")
        endif()
    endforeach()
    if(NOT actual_strategy STREQUAL expected)
        string(APPEND RunCMake_TEST_FAILED
            "Expected ${var} to be '${expected}', got '${actual_strategy}'.\n")
    endif()
endforeach()

if(expected_strategy STREQUAL "SHORT")
    set(metatypes_glob "[._]o/*/meta_types/qt6metatypetest*_metatypes.json")
else()
    set(metatypes_glob "meta_types/qt6metatypetest*_metatypes.json")
endif()

if(expected_autogen_strategy STREQUAL "SHORT")
    set(autogen_glob "[._]o/*/autogen")
else()
    set(autogen_glob "MetaTypeTest_autogen")
endif()

foreach(glob IN ITEMS "${metatypes_glob}" "${autogen_glob}")
    file(GLOB found LIST_DIRECTORIES TRUE "${RunCMake_TEST_BINARY_DIR}/${glob}")
    if(NOT found)
        string(APPEND RunCMake_TEST_FAILED
            "Expected '${glob}' to exist in '${RunCMake_TEST_BINARY_DIR}'.\n")
    endif()
endforeach()
