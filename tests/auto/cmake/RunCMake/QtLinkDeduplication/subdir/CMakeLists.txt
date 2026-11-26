# The policy values saved by Qt in the parent directory must be visible here, because they are
# applied to the targets created below.
foreach(policy IN ITEMS CMP0156 CMP0179)
    if(NOT POLICY ${policy})
        continue()
    endif()
    cmake_policy(GET ${policy} expected_value)
    __qt_internal_get_directory_scope_policy(${policy} saved_value)
    if(NOT saved_value STREQUAL expected_value)
        message(FATAL_ERROR "The ${policy} value saved by Qt is '${saved_value}' in the "
            "subdirectory, expected '${expected_value}'.")
    endif()
endforeach()

include("${CMAKE_CURRENT_SOURCE_DIR}/../targets.cmake")
