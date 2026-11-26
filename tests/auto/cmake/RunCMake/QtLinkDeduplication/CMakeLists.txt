cmake_minimum_required(VERSION 3.16)

# Not using cmake_minimum_required(VERSION 3.29), because that would set the tested policies
# to NEW.
if(CMAKE_VERSION VERSION_LESS "3.29")
    message(FATAL_ERROR
        "The QtLinkDeduplication test project requires CMake 3.29 or newer, which introduced "
        "the CMP0156 policy. The CMake version used is ${CMAKE_VERSION}.")
endif()

project(${RunCMake_TEST} LANGUAGES CXX)
include(project.cmake NO_POLICY_SCOPE)
