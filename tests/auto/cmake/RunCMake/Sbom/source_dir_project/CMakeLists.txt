if(SBOM_SOURCE_DIR_EXPLICIT)
    project(SourceDirExplicit LANGUAGES CXX)
    # Relative to CMAKE_CURRENT_SOURCE_DIR, so this is SBOM_SOURCE_DIR_CASE_ROOT.
    set(source_dir_args SOURCE_DIR "..")
else()
    project(SourceDirDefault LANGUAGES CXX)
    set(source_dir_args "")
endif()

string(TOLOWER "${PROJECT_NAME}" sbom_project_name_lower)

_qt_internal_sbom_begin_project(
    SBOM_PROJECT_NAME "${PROJECT_NAME}"
    INSTALL_SBOM_DIR "sbom"
    SUPPLIER "QtProjectTest"
    SUPPLIER_URL "https://qt-project.org/SbomTest"
    VERSION "1.0.0"
    ${source_dir_args}
)
sbom_test_record_project()

set(tool "${sbom_project_name_lower}_tool")
add_executable(${tool})
target_sources(${tool} PRIVATE
    source_dir_helper.cpp
    "${SBOM_SOURCE_DIR_CASE_ROOT}/sources/tool_main.cpp"
)
install(TARGETS ${tool}
    RUNTIME DESTINATION bin
)
_qt_internal_add_sbom(${tool}
    TYPE "EXECUTABLE"
    RUNTIME_PATH bin
)

set(prefix "RelationshipComment: /src_dir/${sbom_project_name_lower}")
if(SBOM_SOURCE_DIR_EXPLICIT)
    add_assert_str_exists_in_spdx_v2_3_doc(
        "${prefix}/source_dir_project/source_dir_helper\\.cpp")
    add_assert_str_exists_in_spdx_v2_3_doc("${prefix}/sources/tool_main\\.cpp")

    # No absolute source path may end up in the document.
    string(REGEX REPLACE "([][+.*()^$?|\\\\])" "\\\\\\1" case_root_regex
        "${SBOM_SOURCE_DIR_CASE_ROOT}")
    add_assert_str_not_exists_in_spdx_v2_3_doc("${case_root_regex}")
else()
    add_assert_str_exists_in_spdx_v2_3_doc("${prefix}/source_dir_helper\\.cpp")
endif()

_qt_internal_sbom_end_project()
