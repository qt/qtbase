# Copyright (C) 2025 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Save the current value of the given policy in a property of the current directory scope.
function(__qt_internal_save_directory_scope_policy policy)
    if(NOT POLICY ${policy})
        return()
    endif()

    # Exit early if we already saved the policy value for this directory scope.
    get_property(policy_value_set DIRECTORY PROPERTY _qt_internal_policy_${policy}_value_set)
    if(policy_value_set)
        return()
    endif()

    # Inherited, so that targets created in subdirectories that don't find Qt themselves use the
    # value saved in the parent directory.
    define_property(DIRECTORY PROPERTY _qt_internal_policy_${policy}_value INHERITED)

    cmake_policy(GET ${policy} policy_value)
    set_property(DIRECTORY PROPERTY _qt_internal_policy_${policy}_value "${policy_value}")
    set_property(DIRECTORY PROPERTY _qt_internal_policy_${policy}_value_set "TRUE")
endfunction()

function(__qt_internal_get_directory_scope_policy policy out_var)
    get_property(policy_value DIRECTORY PROPERTY _qt_internal_policy_${policy}_value)
    set(${out_var} "${policy_value}" PARENT_SCOPE)
endfunction()
