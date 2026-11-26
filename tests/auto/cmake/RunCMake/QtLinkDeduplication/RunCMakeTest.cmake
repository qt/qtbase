# Checks that projects using Qt commands to create libraries, plugins, resources and executables
# link and run with different values of the CMP0156 and CMP0179 policies.
# Static libraries and their resource and plugin initializer object libraries are mentioned
# multiple times on the link line, so the policies change which of them are de-duplicated.

if(CMAKE_VERSION VERSION_LESS "3.29")
    message(FATAL_ERROR
        "The QtLinkDeduplication test requires CMake 3.29 or newer, which introduced the "
        "CMP0156 policy. The CMake version used is ${CMAKE_VERSION}.")
endif()

include(QtRunCMake)

set(common_options "-DQt6_DIR=${Qt6_DIR}")
if(TEST_TOOLCHAIN_FILE)
    list(APPEND common_options "-DCMAKE_TOOLCHAIN_FILE=${TEST_TOOLCHAIN_FILE}")
endif()
if(TEST_CXX_COMPILER)
    list(APPEND common_options "-DCMAKE_CXX_COMPILER=${TEST_CXX_COMPILER}")
endif()
if(TEST_FORCE_SINGLE_QT_OSX_ARCHITECTURE)
    list(APPEND common_options "-DQT_FORCE_SINGLE_QT_OSX_ARCHITECTURE=ON")
endif()
set(build_options "")
if(TEST_BUILD_TYPE)
    list(APPEND common_options "-DCMAKE_BUILD_TYPE=${TEST_BUILD_TYPE}")
    list(APPEND build_options --config "${TEST_BUILD_TYPE}")
endif()

set(policy_cases
    default
    cmp0156_old
    cmp0156_new
    cmp0156_new_cmp0179_old
    cmp0156_new_cmp0179_new
    subdir_cmp0156_old
    subdir_cmp0156_new_cmp0179_old
    force_cmp0156_old
    force_cmp0179_old
)

# The CMP0179 policy was introduced in CMake 3.31.
if(CMAKE_VERSION VERSION_LESS "3.31")
    list(FILTER policy_cases EXCLUDE REGEX "cmp0179")
endif()

# Shared project libraries linking to a static Qt would each contain their own copy of Qt.
set(lib_types STATIC)
if(TEST_QT_IS_SHARED)
    list(APPEND lib_types SHARED)
endif()

# Compiler and linker warnings are not what is being tested.
set(RunCMake_TEST_OUTPUT_MERGE TRUE)

foreach(lib_type IN LISTS lib_types)
    string(TOLOWER "${lib_type}" lib_type_lower)
    foreach(policy_case IN LISTS policy_cases)
        set(case "${policy_case}-${lib_type_lower}")
        set(RunCMake_TEST_BINARY_DIR "${RunCMake_BINARY_DIR}/${case}-build")

        set(RunCMake_TEST_NO_CLEAN FALSE)
        run_cmake_with_options(${case} ${common_options}
            "-DPOLICY_CASE=${policy_case}"
            "-DLIB_TYPE=${lib_type}"
        )

        set(RunCMake_TEST_NO_CLEAN TRUE)
        run_cmake_command(${case}-build ${CMAKE_COMMAND} --build . ${build_options})

        if(TEST_CAN_RUN)
            run_cmake_command(${case}-run
                ${CMAKE_COMMAND} --build . --target run_app ${build_options})
        endif()
    endforeach()
endforeach()
