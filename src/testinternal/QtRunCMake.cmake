include(${CMAKE_CURRENT_LIST_DIR}/3rdparty/cmake/RunCMake.cmake)

# Returns the newest Visual Studio generator that can be used on the host, or an empty string if
# there is none.
# The Visual Studio generators known to the running CMake are tried from newest to oldest, by
# configuring a minimal C++ project with each of them in RunCMake_BINARY_DIR.
# Needs CMake 3.19 for string(JSON) and list(SORT COMPARE NATURAL).
function(qt_internal_get_visual_studio_generator out_var)
    set(${out_var} "" PARENT_SCOPE)

    if(NOT CMAKE_HOST_WIN32)
        return()
    endif()

    if(CMAKE_VERSION VERSION_LESS "3.19")
        message(AUTHOR_WARNING "Finding a Visual Studio generator needs CMake 3.19 or later, "
            "but CMake ${CMAKE_VERSION} is used. No Visual Studio generator will be used.")
        return()
    endif()

    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E capabilities
        OUTPUT_VARIABLE capabilities
        RESULT_VARIABLE result
    )
    if(NOT result EQUAL 0)
        return()
    endif()

    string(JSON generator_count LENGTH "${capabilities}" generators)
    math(EXPR last_generator_index "${generator_count} - 1")
    set(visual_studio_generators "")
    foreach(index RANGE ${last_generator_index})
        string(JSON generator GET "${capabilities}" generators ${index} name)
        if(generator MATCHES "^Visual Studio [0-9]+ [0-9]+$")
            list(APPEND visual_studio_generators "${generator}")
        endif()
    endforeach()

    list(SORT visual_studio_generators COMPARE NATURAL ORDER DESCENDING)

    set(probe_dir "${RunCMake_BINARY_DIR}/vs_probe")
    file(REMOVE_RECURSE "${probe_dir}")
    file(WRITE "${probe_dir}/src/CMakeLists.txt"
        "cmake_minimum_required(VERSION 3.16)\n"
        "project(VsGeneratorProbe LANGUAGES CXX)\n"
    )

    foreach(generator IN LISTS visual_studio_generators)
        string(MAKE_C_IDENTIFIER "${generator}" generator_id)
        execute_process(
            COMMAND "${CMAKE_COMMAND}"
                -S "${probe_dir}/src"
                -B "${probe_dir}/${generator_id}"
                -G "${generator}"
            OUTPUT_QUIET
            ERROR_QUIET
            RESULT_VARIABLE result
        )
        if(result EQUAL 0)
            message(STATUS "Using the '${generator}' generator.")
            set(${out_var} "${generator}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
endfunction()
