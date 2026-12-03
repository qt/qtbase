# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

set(compile_fail_cases
    void
    create_forward_declared
    const_dropping_static_cast
    const_dropping_dynamic_cast
    const_dropping_object_cast
    const_dropping_qobject_cast
    compare_unrelated
    invalid_static_cast
    invalid_dynamic_cast
    invalid_const_cast
    invalid_object_cast
    incompatible_deleter_function
    incompatible_deleter_functor
    incompatible_deleter_lambda
)
