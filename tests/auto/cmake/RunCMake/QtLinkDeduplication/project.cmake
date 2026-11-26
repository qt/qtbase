# The policies must be set before find_package(Qt6), because Qt saves the project's values when it
# is found and applies them to the targets that Qt commands create.
if(POLICY_CASE MATCHES "^(subdir_)?cmp0156_old")
    cmake_policy(SET CMP0156 OLD)
elseif(POLICY_CASE MATCHES "^(subdir_)?cmp0156_new")
    cmake_policy(SET CMP0156 NEW)
endif()
if(POLICY_CASE MATCHES "cmp0179_old$")
    cmake_policy(SET CMP0179 OLD)
elseif(POLICY_CASE MATCHES "cmp0179_new$")
    cmake_policy(SET CMP0179 NEW)
endif()

if(POLICY_CASE STREQUAL "force_cmp0156_old")
    set(QT_FORCE_CMP0156_TO_VALUE OLD)
elseif(POLICY_CASE STREQUAL "force_cmp0179_old")
    set(QT_FORCE_CMP0179_TO_VALUE OLD)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core)

set(CMAKE_AUTOMOC ON)
# The shared plugin links to the libraries, which are static in some configurations.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

get_property(supports_shared_libs GLOBAL PROPERTY TARGET_SUPPORTS_SHARED_LIBS)
if(LIB_TYPE STREQUAL "SHARED" AND NOT supports_shared_libs)
    message(STATUS "Shared libraries are not supported by the target platform, using STATIC.")
    set(LIB_TYPE STATIC)
endif()
if(LIB_TYPE STREQUAL "SHARED")
    add_compile_definitions(TEST_LIBS_SHARED)
endif()

# The subdir cases create the targets in a subdirectory that doesn't find Qt itself, so the
# policy values saved when finding Qt in this directory must be used there.
if(POLICY_CASE MATCHES "^subdir_")
    add_subdirectory(subdir)
else()
    include(targets.cmake)
endif()
