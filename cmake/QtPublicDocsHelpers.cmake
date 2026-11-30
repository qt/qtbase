# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Returns the binary and source directory that doc generation uses for <target>.
function(_qt_internal_get_docs_target_dirs target out_bin_dir out_source_dir)
    get_target_property(target_type ${target} TYPE)
    if(NOT target_type STREQUAL "INTERFACE_LIBRARY")
        get_target_property(bin_dir ${target} BINARY_DIR)
        get_target_property(source_dir ${target} SOURCE_DIR)
    else()
        set(bin_dir "${CMAKE_CURRENT_BINARY_DIR}")
        set(source_dir "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
    set(${out_bin_dir} "${bin_dir}" PARENT_SCOPE)
    set(${out_source_dir} "${source_dir}" PARENT_SCOPE)
endfunction()

# Creates the custom targets that run qdoc and qhelpgenerator for the documentation project
# described by <target> and its .qdocconf file.
#
# QDOCCONF_PATH - absolute path to the .qdocconf file.
#
# Per-target targets: prepare_docs_<target>, generate_docs_<target>, html_docs_<target>,
# qch_docs_<target>, docs_<target>, install_html_docs_<target>, install_qch_docs_<target>,
# install_docs_<target>, plus generate_top_level_docs_<target> and qch_top_level_docs_<target>,
# which the aggregate targets use so that all prepare steps run before any generate step.
#
# Aggregate targets, which the function creates if they do not exist yet: prepare_docs,
# generate_docs, html_docs, qch_docs, docs, install_html_docs, install_qch_docs, install_docs.
#
# NO_GLOBAL_TARGETS - neither create nor extend the aggregate targets, and skip
# generate_top_level_docs_<target> and qch_top_level_docs_<target>.
#
# QDOC_EXECUTABLE - path, target or generator expression for qdoc.
#
# QHELPGENERATOR_EXECUTABLE - path, target or generator expression for qhelpgenerator. Only with
# it, qch_docs_<target>, qch_top_level_docs_<target> and install_qch_docs_<target> exist.
#
# OUTPUT_BASE_DIR - HTML goes to <dir>/<docname>, the .qch file to <dir>/<docname>.qch, where
# <docname> is the base name of the .qdocconf file.
#
# INDEX_DIRECTORIES - directories that both qdoc phases receive as -indexdir.
#
# ENVIRONMENT - complete list of VAR=VALUE assignments for the qdoc environment.
#
# INSTALL_DESTINATION - install directory for HTML (<dir>/<docname>) and qch files. Without it,
# the install targets do nothing.
#
# INSTALL_HTML_COMPONENT, INSTALL_QCH_COMPONENT - install components of the HTML and qch install
# rules. The defaults are _install_html_docs_<target> and _install_qch_docs_<target>.
#
# INSTALL_OPTIONAL - mark the install rules OPTIONAL, so that installing a component without
# built documentation does not fail.
#
# PASS_COMPILE_DEFINITIONS - pass the compile definitions of <target> to qdoc.
#
# DEPENDS - other documentation targets whose prepare step runs before the generate step of
# <target>.
#
# QDOC_EXTRA_ARGS, QDOC_PREPARE_EXTRA_ARGS, QDOC_GENERATE_EXTRA_ARGS - extra qdoc arguments for
# both phases, the prepare phase and the generate phase.
#
# TOOL_DEPENDS - files or targets the qdoc steps depend on.
#
# QCH_TOOL_DEPENDS - files or targets the qhelpgenerator steps depend on.
#
# REPO_PREPARE_TARGET, REPO_GENERATE_TARGET, REPO_QCH_TARGET, REPO_INSTALL_HTML_TARGET,
# REPO_INSTALL_QCH_TARGET - existing aggregate targets of a group of documentation projects.
# Qt's per-repository doc targets use them. Pass all of them or none. With them, the function
# also creates generate_repo_docs_<target> and qch_repo_docs_<target>.
#
# OUT_DOC_NAME - variable that receives <docname>.
function(_qt_internal_add_docs_targets target)
    set(opt_args
        PASS_COMPILE_DEFINITIONS
        NO_GLOBAL_TARGETS
        INSTALL_OPTIONAL
    )
    set(single_args
        QDOCCONF_PATH
        QDOC_EXECUTABLE
        QHELPGENERATOR_EXECUTABLE
        OUTPUT_BASE_DIR
        INSTALL_DESTINATION
        INSTALL_HTML_COMPONENT
        INSTALL_QCH_COMPONENT
        OUT_DOC_NAME
        REPO_PREPARE_TARGET
        REPO_GENERATE_TARGET
        REPO_QCH_TARGET
        REPO_INSTALL_HTML_TARGET
        REPO_INSTALL_QCH_TARGET
    )
    set(multi_args
        INDEX_DIRECTORIES
        ENVIRONMENT
        DEPENDS
        QDOC_EXTRA_ARGS
        QDOC_PREPARE_EXTRA_ARGS
        QDOC_GENERATE_EXTRA_ARGS
        TOOL_DEPENDS
        QCH_TOOL_DEPENDS
    )
    cmake_parse_arguments(PARSE_ARGV 1 arg "${opt_args}" "${single_args}" "${multi_args}")
    _qt_internal_validate_all_args_are_parsed(arg)

    foreach(required_arg QDOCCONF_PATH QDOC_EXECUTABLE OUTPUT_BASE_DIR)
        if(NOT arg_${required_arg})
            message(FATAL_ERROR "_qt_internal_add_docs_targets: ${required_arg} is required.")
        endif()
    endforeach()

    set(repo_args
        REPO_PREPARE_TARGET
        REPO_GENERATE_TARGET
        REPO_QCH_TARGET
        REPO_INSTALL_HTML_TARGET
        REPO_INSTALL_QCH_TARGET
    )
    set(has_repo_targets FALSE)
    if(arg_REPO_PREPARE_TARGET)
        set(has_repo_targets TRUE)
    endif()
    foreach(repo_arg IN LISTS repo_args)
        if(has_repo_targets AND NOT arg_${repo_arg})
            message(FATAL_ERROR "_qt_internal_add_docs_targets: Pass all REPO_* arguments or "
                "none. ${repo_arg} is missing.")
        elseif(NOT has_repo_targets AND arg_${repo_arg})
            message(FATAL_ERROR "_qt_internal_add_docs_targets: Pass all REPO_* arguments or "
                "none. REPO_PREPARE_TARGET is missing.")
        endif()
    endforeach()

    get_filename_component(doc_name "${arg_QDOCCONF_PATH}" NAME_WLE)
    if(arg_OUT_DOC_NAME)
        set(${arg_OUT_DOC_NAME} "${doc_name}" PARENT_SCOPE)
    endif()

    set(html_output_dir "${arg_OUTPUT_BASE_DIR}/${doc_name}")
    set(qch_file_path "${arg_OUTPUT_BASE_DIR}/${doc_name}.qch")

    _qt_internal_get_docs_target_dirs(${target} target_bin_dir target_source_dir)
    get_target_property(target_type ${target} TYPE)

    # Response file with include paths and, optionally, compile definitions.
    if(NOT target_type STREQUAL "UTILITY")
        set(prop_prefix "")
        if(target_type STREQUAL "INTERFACE_LIBRARY")
            set(prop_prefix "INTERFACE_")
        endif()
        set(include_paths "$<TARGET_PROPERTY:${target},${prop_prefix}INCLUDE_DIRECTORIES>")
        set(response_file_content
            "$<$<BOOL:${include_paths}>:-I$<JOIN:${include_paths},\n-I>>")
        if(arg_PASS_COMPILE_DEFINITIONS)
            set(defines "$<TARGET_PROPERTY:${target},${prop_prefix}COMPILE_DEFINITIONS>")
            string(APPEND response_file_content
                "\n$<$<BOOL:${defines}>:-D$<JOIN:${defines},\n-D>>")
        endif()
        set(response_file "${target_bin_dir}/.doc/${target}/$<CONFIG>/includes.txt")
        # qdoc parses C++ only, so evaluate once for CXX instead of once per enabled language.
        set(condition_args "")
        get_property(enabled_languages GLOBAL PROPERTY ENABLED_LANGUAGES)
        if(CXX IN_LIST enabled_languages)
            set(condition_args CONDITION "$<COMPILE_LANGUAGE:CXX>")
        endif()
        file(GENERATE
            OUTPUT "${response_file}"
            CONTENT "${response_file_content}"
            ${condition_args}
        )
        set(response_file_arg "@${response_file}")
    else()
        set(response_file_arg "")
    endif()

    set(index_dir_args "")
    foreach(index_dir IN LISTS arg_INDEX_DIRECTORIES)
        list(APPEND index_dir_args -indexdir "${index_dir}")
    endforeach()

    set(qdoc_depends_files "")
    set(qdoc_depends_targets "")
    foreach(dep IN LISTS arg_TOOL_DEPENDS)
        if(TARGET "${dep}")
            list(APPEND qdoc_depends_targets "${dep}")
        else()
            list(APPEND qdoc_depends_files "${dep}")
        endif()
    endforeach()
    set(qdoc_depends_arg "")
    if(qdoc_depends_files)
        set(qdoc_depends_arg DEPENDS ${qdoc_depends_files})
    endif()

    set(prepare_qdoc_args
        ${arg_QDOC_EXTRA_ARGS}
        -outputdir "${html_output_dir}"
        "${arg_QDOCCONF_PATH}"
        -prepare
        ${index_dir_args}
        -no-link-errors
        "${response_file_arg}"
        ${arg_QDOC_PREPARE_EXTRA_ARGS}
    )
    set(generate_qdoc_args
        ${arg_QDOC_EXTRA_ARGS}
        -outputdir "${html_output_dir}"
        "${arg_QDOCCONF_PATH}"
        -generate
        ${index_dir_args}
        "${response_file_arg}"
        ${arg_QDOC_GENERATE_EXTRA_ARGS}
    )

    add_custom_target(prepare_docs_${target}
        ${qdoc_depends_arg}
        COMMAND ${CMAKE_COMMAND} -E env ${arg_ENVIRONMENT}
        ${arg_QDOC_EXECUTABLE}
        ${prepare_qdoc_args}
        COMMENT "Running qdoc for ${target}..."
    )

    if(qdoc_depends_targets)
        add_dependencies(prepare_docs_${target} ${qdoc_depends_targets})
    endif()

    set(generate_target_prefixes generate_top_level_docs generate_docs)
    if(arg_NO_GLOBAL_TARGETS)
        list(REMOVE_ITEM generate_target_prefixes generate_top_level_docs)
    endif()
    if(has_repo_targets)
        list(APPEND generate_target_prefixes generate_repo_docs)
    endif()
    foreach(target_prefix IN LISTS generate_target_prefixes)
        add_custom_target(${target_prefix}_${target}
            ${qdoc_depends_arg}
            COMMAND ${CMAKE_COMMAND} -E env ${arg_ENVIRONMENT}
            ${arg_QDOC_EXECUTABLE}
            ${generate_qdoc_args}
            COMMENT "Generating documentation for ${target}..."
        )
        if(qdoc_depends_targets)
            add_dependencies(${target_prefix}_${target} ${qdoc_depends_targets})
        endif()
    endforeach()

    if(NOT arg_NO_GLOBAL_TARGETS)
        if(NOT TARGET prepare_docs)
            add_custom_target(prepare_docs)
        endif()
        if(NOT TARGET generate_docs)
            add_custom_target(generate_docs)
        endif()
        if(NOT TARGET html_docs)
            add_custom_target(html_docs)
            add_dependencies(html_docs generate_docs)
        endif()
        if(NOT TARGET qch_docs)
            add_custom_target(qch_docs)
        endif()
        if(NOT TARGET docs)
            add_custom_target(docs)
            add_dependencies(docs html_docs qch_docs)
        endif()
        if(NOT TARGET install_html_docs)
            add_custom_target(install_html_docs)
        endif()
        if(NOT TARGET install_qch_docs)
            add_custom_target(install_qch_docs)
        endif()
        if(NOT TARGET install_docs)
            add_custom_target(install_docs)
            add_dependencies(install_docs install_html_docs install_qch_docs)
        endif()
    endif()

    add_dependencies(generate_docs_${target} prepare_docs_${target})
    foreach(dep IN LISTS arg_DEPENDS)
        add_dependencies(generate_docs_${target} prepare_docs_${dep})
    endforeach()
    if(NOT arg_NO_GLOBAL_TARGETS)
        add_dependencies(generate_top_level_docs_${target} prepare_docs)
        add_dependencies(prepare_docs prepare_docs_${target})
        add_dependencies(generate_docs generate_top_level_docs_${target})
    endif()

    add_custom_target(html_docs_${target})
    add_dependencies(html_docs_${target} generate_docs_${target})

    add_custom_target(docs_${target})
    add_dependencies(docs_${target} html_docs_${target})

    if(arg_QHELPGENERATOR_EXECUTABLE)
        set(qch_depends_files "")
        set(qch_depends_targets "")
        foreach(dep IN LISTS arg_QCH_TOOL_DEPENDS)
            if(TARGET "${dep}")
                list(APPEND qch_depends_targets "${dep}")
            else()
                list(APPEND qch_depends_files "${dep}")
            endif()
        endforeach()
        set(qch_depends_arg "")
        if(qch_depends_files)
            set(qch_depends_arg DEPENDS ${qch_depends_files})
        endif()

        set(qch_target_prefixes qch_top_level_docs qch_docs)
        if(arg_NO_GLOBAL_TARGETS)
            list(REMOVE_ITEM qch_target_prefixes qch_top_level_docs)
        endif()
        if(has_repo_targets)
            list(APPEND qch_target_prefixes qch_repo_docs)
        endif()
        foreach(target_prefix IN LISTS qch_target_prefixes)
            add_custom_target(${target_prefix}_${target}
                ${qch_depends_arg}
                COMMAND ${arg_QHELPGENERATOR_EXECUTABLE}
                "${html_output_dir}/${doc_name}.qhp"
                -o "${qch_file_path}"
                COMMENT "Building QtHelp files for ${target}..."
            )
            if(qch_depends_targets)
                add_dependencies(${target_prefix}_${target} ${qch_depends_targets})
            endif()
        endforeach()
        add_dependencies(qch_docs_${target} generate_docs_${target})
        if(NOT arg_NO_GLOBAL_TARGETS)
            add_dependencies(qch_top_level_docs_${target} generate_docs)
            add_dependencies(qch_docs qch_top_level_docs_${target})
        endif()
        add_dependencies(docs_${target} qch_docs_${target})
    endif()

    set(install_optional_arg "")
    if(arg_INSTALL_OPTIONAL)
        set(install_optional_arg OPTIONAL)
    endif()
    set(html_component "_install_html_docs_${target}")
    if(arg_INSTALL_HTML_COMPONENT)
        set(html_component "${arg_INSTALL_HTML_COMPONENT}")
    endif()
    set(qch_component "_install_qch_docs_${target}")
    if(arg_INSTALL_QCH_COMPONENT)
        set(qch_component "${arg_INSTALL_QCH_COMPONENT}")
    endif()
    if(arg_INSTALL_DESTINATION)
        install(DIRECTORY "${html_output_dir}/"
            DESTINATION "${arg_INSTALL_DESTINATION}/${doc_name}"
            COMPONENT "${html_component}"
            EXCLUDE_FROM_ALL
            ${install_optional_arg}
        )
        add_custom_target(install_html_docs_${target}
            COMMAND ${CMAKE_COMMAND}
            --install "${CMAKE_BINARY_DIR}"
            --component "${html_component}"
            COMMENT "Installing html docs for target ${target}"
        )
    else()
        add_custom_target(install_html_docs_${target})
    endif()
    add_custom_target(install_docs_${target})
    add_dependencies(install_docs_${target} install_html_docs_${target})
    if(NOT arg_NO_GLOBAL_TARGETS)
        add_dependencies(install_html_docs install_html_docs_${target})
    endif()

    if(arg_QHELPGENERATOR_EXECUTABLE)
        if(arg_INSTALL_DESTINATION)
            install(FILES "${qch_file_path}"
                DESTINATION "${arg_INSTALL_DESTINATION}"
                COMPONENT "${qch_component}"
                EXCLUDE_FROM_ALL
                ${install_optional_arg}
            )
            add_custom_target(install_qch_docs_${target}
                COMMAND ${CMAKE_COMMAND}
                --install "${CMAKE_BINARY_DIR}"
                --component "${qch_component}"
                COMMENT "Installing qch docs for target ${target}"
            )
        else()
            add_custom_target(install_qch_docs_${target})
        endif()
        add_dependencies(install_docs_${target} install_qch_docs_${target})
        if(NOT arg_NO_GLOBAL_TARGETS)
            add_dependencies(install_qch_docs install_qch_docs_${target})
        endif()
    endif()

    if(has_repo_targets)
        add_dependencies(${arg_REPO_PREPARE_TARGET} prepare_docs_${target})
        add_dependencies(generate_repo_docs_${target} ${arg_REPO_PREPARE_TARGET})
        add_dependencies(${arg_REPO_GENERATE_TARGET} generate_repo_docs_${target})
        add_dependencies(${arg_REPO_INSTALL_HTML_TARGET} install_html_docs_${target})
        if(arg_QHELPGENERATOR_EXECUTABLE)
            add_dependencies(qch_repo_docs_${target} ${arg_REPO_GENERATE_TARGET})
            add_dependencies(${arg_REPO_QCH_TARGET} qch_repo_docs_${target})
            add_dependencies(${arg_REPO_INSTALL_QCH_TARGET} install_qch_docs_${target})
        endif()
    endif()
endfunction()
