# Needed to make the sbom functions available.
find_package(Qt6 REQUIRED Core)

sbom_test_begin()

_qt_internal_setup_sbom(
    GENERATE_SBOM_DEFAULT "TRUE"
)

# Each SBOM project belongs to a nested CMake project in a subdirectory, like a tools project
# inside a repository. The nested project also builds a source file from outside its own
# directory. With SOURCE_DIR, paths are mapped relative to SOURCE_DIR, otherwise relative to the
# nested PROJECT_SOURCE_DIR.
set(SBOM_SOURCE_DIR_CASE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")

set(SBOM_SOURCE_DIR_EXPLICIT TRUE)
add_subdirectory(source_dir_project source_dir_explicit)

set(SBOM_SOURCE_DIR_EXPLICIT FALSE)
add_subdirectory(source_dir_project source_dir_default)

sbom_test_end()
