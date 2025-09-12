include(QtRunCMake)

# After the build, runs CHECK_FILE, which defaults to check-intermediate-dirs.cmake.
# That one checks that CMAKE_INTERMEDIATE_DIR_STRATEGY resolves to EXPECTED_STRATEGY, and
# CMAKE_AUTOGEN_INTERMEDIATE_DIR_STRATEGY to EXPECTED_AUTOGEN_STRATEGY, which defaults to
# EXPECTED_STRATEGY.
# SOURCE_DIR and BINARY_DIR can be passed to build a project prepared by the caller, instead of the
# test's own project.
# The generator is the one set in RunCMake_GENERATOR.
function(run_cmake_and_build case extra_cmake_args)
    set(single_value_options
        EXPECTED_STRATEGY
        EXPECTED_AUTOGEN_STRATEGY
        SOURCE_DIR
        BINARY_DIR
        CHECK_FILE
    )
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "${single_value_options}" "")
    if(NOT arg_CHECK_FILE)
        set(arg_CHECK_FILE "check-intermediate-dirs.cmake")
        if(NOT arg_EXPECTED_STRATEGY)
            message(FATAL_ERROR "EXPECTED_STRATEGY not specified")
        endif()
    endif()
    if(NOT arg_EXPECTED_AUTOGEN_STRATEGY)
        set(arg_EXPECTED_AUTOGEN_STRATEGY "${arg_EXPECTED_STRATEGY}")
    endif()

    # Set common build directory for configure and build
    if(arg_BINARY_DIR)
        set(RunCMake_TEST_BINARY_DIR "${arg_BINARY_DIR}")
    else()
        set(RunCMake_TEST_BINARY_DIR ${RunCMake_BINARY_DIR}/${case}-build)
    endif()
    if(arg_SOURCE_DIR)
        set(RunCMake_TEST_SOURCE_DIR "${arg_SOURCE_DIR}")
        # The caller prepared the dirs, which might contain the sources.
        set(RunCMake_TEST_NO_CLEAN 1)
    endif()
    set(options
        "-DQt6_DIR=${Qt6_DIR}"
        "-DCMAKE_INSTALL_PREFIX=${RunCMake_TEST_BINARY_DIR}/installed"
        ${extra_cmake_args}
    )

    set(is_multi_config "${RunCMake_GENERATOR_IS_MULTI_CONFIG}")

    # Forward the passed configurations to the RunCMake tests.
    if(CMAKE_CONFIGURATION_TYPES)
        set(configs "${CMAKE_CONFIGURATION_TYPES}")
    else()
        set(configs "${CMAKE_BUILD_TYPE}")
    endif()

    if(is_multi_config)
        if(configs)
            string(REPLACE ";" "\;" configuration_types "${configs}")
            list(APPEND options "-DCMAKE_CONFIGURATION_TYPES=${configuration_types}")
        endif()
    elseif(configs)
        # Use the first configuration for single-config builds.
        list(GET configs 0 configs)
        list(APPEND options "-DCMAKE_BUILD_TYPE=${configs}")
    endif()

    run_cmake_with_options(${case} ${options})

    # Do not remove the current RunCMake_TEST_BINARY_DIR
    set(RunCMake_TEST_NO_CLEAN 1)

    # Some build tool diagnostics go to stderr and would fail the test.
    set(RunCMake_TEST_OUTPUT_MERGE 1)

    foreach(config IN LISTS configs)
        set(config_opt "")
        if(is_multi_config)
            set(config_opt --config "${config}")
        endif()
        run_cmake_command(${case}-build ${CMAKE_COMMAND} --build . ${config_opt})
    endforeach()
    set(expected_strategy "${arg_EXPECTED_STRATEGY}")
    set(expected_autogen_strategy "${arg_EXPECTED_AUTOGEN_STRATEGY}")
    set(RunCMake-check-file "${arg_CHECK_FILE}")
    run_cmake_command(${case}-check-dirs ${CMAKE_COMMAND} -E true)
    unset(RunCMake-check-file)
    run_cmake_command(${case}-install ${CMAKE_COMMAND} --install .)
endfunction()

# Builds layout_project with its source and binary dirs arranged according to layout, all inside
# the RunCMake binary dir, so the test's source dir is not modified:
# - separate:   <case>/src and <case>/build
# - src_in_bin: <case>/build/src and <case>/build
# - bin_in_src: <case>/src and <case>/src/build
# - in_source:  <case>/src for both
# Checks that the target support dirs computed by Qt contain the targets' object files.
function(run_layout_case layout strategy generator_tag)
    string(TOLOWER "${strategy}" strategy_lower)
    set(case "layout_${layout}_${strategy_lower}_${generator_tag}")
    set(case_dir "${RunCMake_BINARY_DIR}/${case}")

    if(layout STREQUAL "separate")
        set(source_dir "${case_dir}/src")
        set(binary_dir "${case_dir}/build")
    elseif(layout STREQUAL "src_in_bin")
        set(binary_dir "${case_dir}/build")
        set(source_dir "${binary_dir}/src")
    elseif(layout STREQUAL "bin_in_src")
        set(source_dir "${case_dir}/src")
        set(binary_dir "${source_dir}/build")
    elseif(layout STREQUAL "in_source")
        set(source_dir "${case_dir}/src")
        set(binary_dir "${source_dir}")
    else()
        message(FATAL_ERROR "Unknown layout: ${layout}")
    endif()

    file(REMOVE_RECURSE "${case_dir}")
    file(COPY "${RunCMake_SOURCE_DIR}/layout_project/" DESTINATION "${source_dir}")
    file(MAKE_DIRECTORY "${binary_dir}")

    run_cmake_and_build(${case}
        "-DCMAKE_INTERMEDIATE_DIR_STRATEGY=${strategy}"
        SOURCE_DIR "${source_dir}"
        BINARY_DIR "${binary_dir}"
        CHECK_FILE "check-layout-dirs.cmake"
    )
endfunction()

set(generators "Ninja")
if(NOT CMAKE_HOST_WIN32)
    list(APPEND generators "Unix Makefiles")
endif()

if(QT_TEST_MSVC)
    qt_internal_get_visual_studio_generator(visual_studio_generator)
    if(visual_studio_generator)
        list(APPEND generators "${visual_studio_generator}")
    endif()

    # The CI provides jom outside of PATH.
    find_program(jom_path NAMES jom HINTS "$ENV{CI_JOM_PATH}")
    if(jom_path)
        list(APPEND generators "NMake Makefiles JOM")
    endif()
endif()

# Short generator tags keep the build dirs within the Windows path length limits.
foreach(generator IN LISTS generators)
    if(generator STREQUAL "Ninja")
        set(generator_tag "ninja")
    elseif(generator STREQUAL "Unix Makefiles")
        set(generator_tag "make")
    elseif(generator MATCHES "^Visual Studio")
        set(generator_tag "vs")
    elseif(generator STREQUAL "NMake Makefiles JOM")
        set(generator_tag "jom")
    endif()

    set(RunCMake_GENERATOR "${generator}")
    set(RunCMake_GENERATOR_PLATFORM "")
    set(RunCMake_GENERATOR_TOOLSET "")
    set(RunCMake_GENERATOR_INSTANCE "")
    if(generator MATCHES "^Visual Studio")
        set(RunCMake_GENERATOR_IS_MULTI_CONFIG TRUE)
    else()
        set(RunCMake_GENERATOR_IS_MULTI_CONFIG FALSE)
    endif()
    if(generator STREQUAL "NMake Makefiles JOM")
        set(RunCMake_MAKE_PROGRAM "${jom_path}")
    else()
        set(RunCMake_MAKE_PROGRAM "")
    endif()

    set(extra_cmake_args
        -DCMAKE_INTERMEDIATE_DIR_STRATEGY=FULL
        -DCMAKE_AUTOGEN_INTERMEDIATE_DIR_STRATEGY=FULL
    )
    run_cmake_and_build(case_full_usual_full_autogen_${generator_tag}
        "${extra_cmake_args}"
        EXPECTED_STRATEGY FULL
    )

    set(extra_cmake_args
        -DCMAKE_INTERMEDIATE_DIR_STRATEGY=SHORT
        -DCMAKE_AUTOGEN_INTERMEDIATE_DIR_STRATEGY=FULL
    )
    run_cmake_and_build(case_short_usual_full_autogen_${generator_tag}
        "${extra_cmake_args}"
        EXPECTED_STRATEGY SHORT
        EXPECTED_AUTOGEN_STRATEGY FULL
    )

    set(extra_cmake_args
        -DCMAKE_INTERMEDIATE_DIR_STRATEGY=FULL
        -DCMAKE_AUTOGEN_INTERMEDIATE_DIR_STRATEGY=SHORT
    )
    run_cmake_and_build(case_full_usual_short_autogen_${generator_tag}
        "${extra_cmake_args}"
        EXPECTED_STRATEGY FULL
        EXPECTED_AUTOGEN_STRATEGY SHORT
    )

    set(extra_cmake_args
        -DCMAKE_INTERMEDIATE_DIR_STRATEGY=SHORT
        -DCMAKE_AUTOGEN_INTERMEDIATE_DIR_STRATEGY=SHORT
    )
    run_cmake_and_build(case_short_usual_short_autogen_${generator_tag}
        "${extra_cmake_args}"
        EXPECTED_STRATEGY SHORT
    )

    set(extra_cmake_args
        -DQT_USE_SHORTER_BUILD_PATHS=ON
    )
    run_cmake_and_build(case_qt_on_${generator_tag}
        "${extra_cmake_args}"
        EXPECTED_STRATEGY SHORT
    )

    set(extra_cmake_args
        -DQT_USE_SHORTER_BUILD_PATHS=OFF
    )
    run_cmake_and_build(case_qt_off_${generator_tag}
        "${extra_cmake_args}"
        EXPECTED_STRATEGY FULL
    )

    # QT_USE_SHORTER_BUILD_PATHS takes precedence over the CMake strategy variables.
    set(extra_cmake_args
        -DQT_USE_SHORTER_BUILD_PATHS=ON
        -DCMAKE_INTERMEDIATE_DIR_STRATEGY=FULL
        -DCMAKE_AUTOGEN_INTERMEDIATE_DIR_STRATEGY=FULL
    )
    run_cmake_and_build(case_qt_on_overrides_full_${generator_tag}
        "${extra_cmake_args}"
        EXPECTED_STRATEGY SHORT
    )

    set(extra_cmake_args
        -DQT_USE_SHORTER_BUILD_PATHS=OFF
        -DCMAKE_INTERMEDIATE_DIR_STRATEGY=SHORT
        -DCMAKE_AUTOGEN_INTERMEDIATE_DIR_STRATEGY=SHORT
    )
    run_cmake_and_build(case_qt_off_overrides_short_${generator_tag}
        "${extra_cmake_args}"
        EXPECTED_STRATEGY FULL
    )

    foreach(layout IN ITEMS separate src_in_bin bin_in_src in_source)
        foreach(strategy IN ITEMS FULL SHORT)
            run_layout_case(${layout} ${strategy} ${generator_tag})
        endforeach()
    endforeach()
endforeach()

