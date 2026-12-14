// Copyright (C) 2021 Klarälvdalens Datakonsult AB, a KDAB Group company, info@kdab.com, author Marc Mutz <marc.mutz@kdab.com>
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// Qt-Security score:significant reason:default
#ifndef Q20FUNCTIONAL_H
#define Q20FUNCTIONAL_H

#include <QtCore/qglobal.h>

#include <functional>
#include <QtCore/q20type_traits.h>

//
//  W A R N I N G
//  -------------
//
// This file is not part of the Qt API. Types and functions defined in this
// file can reliably be replaced by their std counterparts, once available.
// You may use these definitions in your own code, but be aware that we
// will remove them once Qt depends on the C++ version that supports
// them in namespace std. There will be NO deprecation warning, the
// definitions will JUST go away.
//
// If you can't agree to these terms, don't use these definitions!
//
// We mean it.
//

QT_BEGIN_NAMESPACE

namespace q20 {
// like std::identity
#ifdef __cpp_lib_ranges
using std::identity;
#else
struct identity
{
    struct is_transparent {};
    template <typename T>
    constexpr T &&operator()(T&& t) const noexcept { return std::forward<T>(t); }
};
#endif // __cpp_lib_ranges
} // namespace q20

namespace q20 {
// like std::invoke in C++20 (= C++17 + constexpr)
#ifdef __cpp_lib_constexpr_functional
using std::invoke;
#else
namespace invoke_detail {
template <typename T> struct is_reference_wrapper : std::false_type {};
template <typename T> struct is_reference_wrapper<std::reference_wrapper<T>> : std::true_type {};

template <typename C, typename O>
constexpr decltype(auto) unwrap(O &&o)
{
    using OO = q20::remove_cvref_t<O>;
    if constexpr (std::is_base_of_v<C, OO>) {
        // https://eel.is/c++draft/func.require#1 (1.1), (1.4)
        return std::forward<O>(o);
    } else if constexpr (invoke_detail::is_reference_wrapper<OO>::value) {
        // https://eel.is/c++draft/func.require#1 (1.2), (1.5)
        return o.get();
    } else {
        // https://eel.is/c++draft/func.require#1 (1.3), (1.6)
        return *std::forward<O>(o);
    }
}

template <typename R, typename C, typename O, typename...Args>
constexpr decltype(auto) invoke_memfn(R C::*m, O &&o, Args&&...args)
{
    return (invoke_detail::unwrap<C>(std::forward<O>(o)).*m)(std::forward<Args>(args)...);
}

template <typename R, typename C, typename O>
constexpr decltype(auto) invoke_memob(R C::*m, O &&o)
{
    return invoke_detail::unwrap<C>(std::forward<O>(o)).*m;
}

} // namespace invoke_detail

template <typename F, typename...Args>
constexpr std::invoke_result_t<F, Args...>
invoke(F &&f, Args&&...args)
    noexcept(std::is_nothrow_invocable_v<F, Args...>)
{
    using FF = q20::remove_cvref_t<F>;

    if constexpr (std::is_member_function_pointer_v<FF>) {
        // https://eel.is/c++draft/func.require#1 (1.1)-(1.3)
        return invoke_detail::invoke_memfn(std::forward<F>(f), std::forward<Args>(args)...);
    } else if constexpr (sizeof...(Args) == 1 && std::is_member_object_pointer_v<FF>) {
        // https://eel.is/c++draft/func.require#1 (1.4)-(1.6)
        return invoke_detail::invoke_memob(std::forward<F>(f), std::forward<Args>(args)...);
    } else {
        // https://eel.is/c++draft/func.require#1 (1.7)
        return std::forward<F>(f)(std::forward<Args>(args)...);
    }
}

#endif // __cpp_lib_constexpr_functional
} // namespace q20

QT_END_NAMESPACE

#endif /* Q20FUNCTIONAL_H */
