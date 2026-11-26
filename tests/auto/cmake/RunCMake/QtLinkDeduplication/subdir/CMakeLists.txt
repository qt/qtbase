# The policy value saved by Qt in the parent directory must be visible here, because it is
# applied to the targets created below.
cmake_policy(GET CMP0156 expected_value)
__qt_internal_get_directory_scope_policy_cmp0156(saved_value)
if(NOT saved_value STREQUAL expected_value)
    message(FATAL_ERROR "The CMP0156 value saved by Qt is '${saved_value}' in the "
        "subdirectory, expected '${expected_value}'.")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/../targets.cmake")
