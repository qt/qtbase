// Copyright (C) 2021 Klarälvdalens Datakonsult AB, a KDAB Group company, info@kdab.com, author Marc Mutz <marc.mutz@kdab.com>
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// Qt-Security score:significant reason:default
#ifndef Q20ALGORITHM_H
#define Q20ALGORITHM_H

#include <QtCore/qglobal.h>

#include <algorithm>
#include <QtCore/q20functional.h>
#include <QtCore/q20iterator.h>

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
// like std::<algorithm> (ie. not ranged, but constexpr)
#ifdef __cpp_lib_constexpr_algorithms
using std::adjacent_find;
using std::copy;
using std::copy_if;
using std::copy_n;
using std::fill;
using std::fill_n;
using std::is_sorted_until;
using std::is_sorted;
using std::transform;
#else
template <typename ForwardIterator, typename BinaryPredicate = std::equal_to<>>
constexpr ForwardIterator
adjacent_find(ForwardIterator first, ForwardIterator last, BinaryPredicate p = {})
{
    if (first == last)
        return first;
    auto prev = first;
    while (++first != last) {
        if (p(*prev, *first))
            return prev;
        prev = first;
    }
    return first;
}

template <typename InputIterator, typename OutputIterator>
constexpr OutputIterator
copy(InputIterator first, InputIterator last, OutputIterator dest)
{
    while (first != last) {
        *dest = *first;
        ++first;
        ++dest;
    }
    return dest;
}

template <typename InputIterator, typename OutputIterator, typename UnaryPredicate>
constexpr OutputIterator
copy_if(InputIterator first, InputIterator last, OutputIterator dest, UnaryPredicate pred)
{
    while (first != last) {
        if (pred(*first)) {
            *dest = *first;
            ++dest;
        }
        ++first;
    }
    return dest;
}

template <typename InputIterator, typename Size, typename OutputIterator>
constexpr OutputIterator
copy_n(InputIterator first, Size n, OutputIterator dest)
{
    while (n > Size{0}) {
        *dest = *first;
        ++first;
        ++dest;
        --n;
    }
    return dest;
}

template <typename ForwardIterator, typename Value>
constexpr void
fill(ForwardIterator first, ForwardIterator last, const Value &value)
{
    while (first != last) {
        *first = value;
        ++first;
    }
}

template <typename OutputIterator, typename Size, typename Value>
constexpr OutputIterator
fill_n(OutputIterator first, Size n, const Value &value)
{
    while (n > Size{0}) {
        *first = value;
        ++first;
        --n;
    }
    return first;
}

namespace isu_detail {
// https://en.wikipedia.org/wiki/Converse_relation
// ### move somewhere reusable
template <typename BinaryFunction>
constexpr auto converse_ref(BinaryFunction &f) {
    return [&f](auto &&lhs, auto &&rhs) {
        return f(std::forward<decltype(rhs)>(rhs),
                 std::forward<decltype(lhs)>(lhs));
    };
}
} // namespace isu_detail

template <typename ForwardIterator, typename BinaryPredicate = std::less<>>
constexpr ForwardIterator
is_sorted_until(ForwardIterator first, ForwardIterator last, BinaryPredicate p = {})
{
    // is_sorted_until = adjacent_find with the converse predicate:
    first = q20::adjacent_find(first, last, isu_detail::converse_ref(p));
    // and returning the second of a found pair, not the first:
    if (first != last)
        ++first;
    return first;
}

template <typename ForwardIterator, typename BinaryPredicate = std::less<>>
constexpr bool is_sorted(ForwardIterator first, ForwardIterator last, BinaryPredicate p = {})
{
    return q20::is_sorted_until(first, last, p) == last;
}

template <typename InputIterator, typename OutputIterator, typename UnaryFunction>
constexpr OutputIterator
transform(InputIterator first, InputIterator last, OutputIterator dest, UnaryFunction op)
{
    while (first != last) {
        *dest = op(*first);
        ++first;
        ++dest;
    }
    return dest;
}

// binary transform missing on purpose (no users)

#endif
}

namespace q20::ranges {
// like std::ranges::{any,all,none}_of, just unconstrained, so no range-overload
#ifdef __cpp_lib_ranges
using std::ranges::any_of;
using std::ranges::all_of;
using std::ranges::none_of;
#else
[[maybe_unused]] inline constexpr struct { // Niebloid
    template <typename InputIterator, typename Sentinel,
              typename Predicate, typename Projection = q20::identity>
    [[maybe_unused]] constexpr bool operator()(InputIterator first, Sentinel last, Predicate pred, Projection proj = {}) const
    {
        while (first != last) {
            if (q20::invoke(pred, q20::invoke(proj, *first)))
                return true;
            ++first;
        }
        return false;
    }
} any_of;
[[maybe_unused]] inline constexpr struct { // Niebloid
    template <typename InputIterator, typename Sentinel,
              typename Predicate, typename Projection = q20::identity>
    [[maybe_unused]] constexpr bool operator()(InputIterator first, Sentinel last, Predicate pred, Projection proj = {}) const
    {
        while (first != last) {
            if (!q20::invoke(pred, q20::invoke(proj, *first)))
                return false;
            ++first;
        }
        return true;
    }
} all_of;
[[maybe_unused]] inline constexpr struct { // Niebloid
    template <typename InputIterator, typename Sentinel,
              typename Predicate, typename Projection = q20::identity>
    [[maybe_unused]] constexpr bool operator()(InputIterator first, Sentinel last, Predicate pred, Projection proj = {}) const
    {
        while (first != last) {
            if (q20::invoke(pred, q20::invoke(proj, *first)))
                return false;
            ++first;
        }
        return true;
    }
} none_of;
#endif // __cpp_lib_ranges
} // namespace q20::ranges

namespace q20::ranges {
// like std::ranges::{upper,lower}_bound, just unconstrained, so no range-overload
#ifdef __cpp_lib_ranges
using std::ranges::lower_bound;
using std::ranges::upper_bound;
using std::ranges::binary_search;
#else
namespace lb_detail {
// Adapted from EoP Chapter 6.6 "Forward Iterators":
// https://elementsofprogramming.com/eop_coloredlinks.pdf
// with projection added

template <typename T, typename Compare>
constexpr auto lower_bound_predicate(const T &value, Compare comp)
{
    return [&value, comp] (const auto &x) { return q20::invoke(comp, x, value); };
}

template <typename T, typename Compare>
constexpr auto upper_bound_predicate(const T &value, Compare comp)
{
    return [&value, comp] (const auto &x) { return !q20::invoke(comp, value, x); };
}

template <typename ForwardIterator, typename Size, typename Projection, typename UnaryPredicate>
constexpr ForwardIterator
partition_point_n(ForwardIterator first, Size n, UnaryPredicate p, Projection proj)
{
    while (n) {
        const Size h = n / 2;
        const auto mid = q20::ranges::next(first, h);
        if (!q20::invoke(p, q20::invoke(proj, *mid))) {
            n = h;
        } else {
            n -= h + 1;
            first = q20::ranges::next(mid);
        }
    }
    return first;
}

template <typename ForwardIterator, typename Size, typename T, typename Projection, typename Compare>
constexpr ForwardIterator
lower_bound_n(ForwardIterator first, Size n, const T &value, Compare comp, Projection proj)
{
    return lb_detail::partition_point_n(first, n,
                                        lb_detail::lower_bound_predicate(value, comp),
                                        proj);
}

template <typename ForwardIterator, typename Size, typename T, typename Projection, typename Compare>
constexpr ForwardIterator
upper_bound_n(ForwardIterator first, Size n, const T &value, Compare comp, Projection proj)
{
    return lb_detail::partition_point_n(first, n,
                                        lb_detail::upper_bound_predicate(value, comp),
                                        proj);
}

} // namespace lb_detail

[[maybe_unused]] inline constexpr struct { // Niebloid
    template <typename ForwardIterator, typename Sentinel,
              typename T, typename Projection = q20::identity, typename Compare = std::less<>>
    [[maybe_unused]] constexpr ForwardIterator
    operator()(ForwardIterator first, Sentinel last, const T &value, Compare comp = {}, Projection proj = {}) const
    {
        return lb_detail::lower_bound_n(first, q20::ranges::distance(first, last),
                                        value, comp, proj);
    }
} lower_bound;

[[maybe_unused]] inline constexpr struct { // Niebloid
    template <typename ForwardIterator, typename Sentinel,
              typename T, typename Projection = q20::identity, typename Compare = std::less<>>
    [[maybe_unused]] constexpr ForwardIterator
    operator()(ForwardIterator first, Sentinel last, const T &value, Compare comp = {}, Projection proj = {}) const
    {
        return lb_detail::upper_bound_n(first, q20::ranges::distance(first, last),
                                        value, comp, proj);
    }
} upper_bound;

[[maybe_unused]] inline constexpr struct { // Niebloid
    template <typename ForwardIterator, typename Sentinel,
              typename T, typename Projection = q20::identity, typename Compare = std::less<>>
    [[maybe_unused]] constexpr bool
    operator()(ForwardIterator first, Sentinel last, const T &value, Compare comp = {}, Projection proj = {}) const
    {
        auto it = q20::ranges::lower_bound(first, last, value, comp, proj);
        return it != last && !q20::invoke(comp, value, q20::invoke(proj, *it));
    }
} binary_search;

#endif // __cpp_lib_ranges
} // namespace q20::ranges

QT_END_NAMESPACE

#endif /* Q20ALGORITHM_H */
