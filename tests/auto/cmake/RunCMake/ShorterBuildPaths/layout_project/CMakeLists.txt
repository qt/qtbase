cmake_minimum_required(VERSION 3.16)
project(LayoutTest LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core)

add_library(t_top STATIC top.cpp)
add_subdirectory(sub)
# Binary dir outside of the top binary dir.
add_subdirectory(out "${CMAKE_BINARY_DIR}/../outside_bin")
# Binary dir inside of the top source dir.
add_subdirectory(gen "${CMAKE_SOURCE_DIR}/gen_bin")

# Query the dirs from the top level directory, rather than the targets' own directories, to make
# sure they are computed based on the targets' directories.
set(content "")
foreach(target IN ITEMS t_top t_sub t_out t_gen)
    _qt_internal_get_target_support_dir(support_dir ${target})
    string(APPEND content "${target};${support_dir}\n")
endforeach()
file(WRITE "${CMAKE_BINARY_DIR}/qt_support_dirs.txt" "${content}")
