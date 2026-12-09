// Copyright (C) 2021 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// Qt-Security score:significant reason:default
#ifndef Q20ITERATOR_H
#define Q20ITERATOR_H

#include <QtCore/qglobal.h>

#include <iterator>
#include <QtCore/qxptype_traits.h>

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

// like std::ssize
namespace q20 {
#ifdef __cpp_lib_ssize
    using std::ssize;
#else
    template<class C> constexpr auto ssize(const C &c)
      -> std::common_type_t<std::ptrdiff_t, std::make_signed_t<decltype(c.size())>>
    { return static_cast<std::common_type_t<std::ptrdiff_t, std::make_signed_t<decltype(c.size())>>>(c.size()); }

    template<class T, std::ptrdiff_t N> constexpr std::ptrdiff_t ssize(const T (&)[N]) noexcept
    { return N; }
#endif
} // namespace q20

// like std::iter_reference_t
namespace q20 {
#ifdef __cpp_lib_ranges
    using std::iter_reference_t;
#else
    template <typename Dereferencable> // unconstrained (constraint requires concepts)
    using iter_reference_t = decltype(*std::declval<Dereferencable&>());
#endif // __cpp_lib_ranges
} // namespace q20

// like std::ranges::{prev,next,advance,distance}
//   only taking iterator_concept into account, w/o sentinel, and iter_difference_t subtleties
namespace q20::ranges {
#ifdef __cpp_lib_ranges
    using std::ranges::next;
    using std::ranges::prev;
    using std::ranges::advance;
    using std::ranges::distance;
#else
[[maybe_unused]] inline constexpr class Distance { // Niebloid
protected:
    template <typename T>
    using iter_difference_t = typename std::iterator_traits<T>::difference_type;
    template <typename T>
    using iterator_concept_test = typename T::iterator_concept;
    template <typename T>
    using iter_concept = qxp::detected_or_t<
            typename std::iterator_traits<T>::iterator_category,
            Distance::iterator_concept_test, T>;

private:
    template <typename Iterator, typename Sentinel>
    static constexpr Distance::iter_difference_t<Iterator>
    impl(Iterator lhs, Sentinel rhs, std::random_access_iterator_tag)
    {
        return rhs - lhs;
    }
    template <typename Iterator, typename Sentinel>
    static constexpr Distance::iter_difference_t<Iterator>
    impl(Iterator lhs, Sentinel rhs, std::input_iterator_tag)
    {
        Distance::iter_difference_t<Iterator> n = 0;
        while (lhs != rhs) {
            ++lhs;
            ++n;
        }
        return n;
    }
public:
    template <typename Iterator, typename Sentinel>
    [[maybe_unused]] constexpr Distance::iter_difference_t<Iterator>
    operator()(Iterator lhs, Sentinel rhs) const
    {
        return Distance::impl(lhs, rhs, Distance::iter_concept<Iterator>{});
    }
} distance;

[[maybe_unused]] inline constexpr class Advance : protected Distance { // Niebloid
    template <typename Iterator, typename Size>
    static constexpr void impl(Iterator &it, Size n, std::random_access_iterator_tag)
    {
        it += n;
    }
    template <typename Iterator, typename Size>
    static constexpr void impl(Iterator &it, Size n, std::bidirectional_iterator_tag)
    {
        while (n > 0) {
            ++it;
            --n;
        }
        while (n < 0) {
            --it;
            ++n;
        }
    }
    template <typename Iterator, typename Size>
    static constexpr void impl(Iterator &it, Size n, std::input_iterator_tag)
    {
        while (n > 0) {
            ++it;
            --n;
        }
    }
public:
    template <typename Iterator>
    [[maybe_unused]] constexpr void
    operator()(Iterator &it, Distance::iter_difference_t<Iterator> n) const
    {
        Advance::impl(it, n, Distance::iter_concept<Iterator>{});
    }
} advance;

[[maybe_unused]] inline constexpr class : Advance { // Niebloid
public:
    template <typename Iterator>
    [[maybe_unused]] constexpr Iterator
    operator()(Iterator it, Distance::iter_difference_t<Iterator> n = 1) const
    {
        Advance::operator()(it, n);
        return it;
    }
} next;

[[maybe_unused]] inline constexpr class : Advance { // Niebloid
public:
    template <typename Iterator>
    [[maybe_unused]] constexpr Iterator
    operator()(Iterator it, Distance::iter_difference_t<Iterator> n = 1) const
    {
        Advance::operator()(it, -n);
        return it;
    }
} prev;

#endif // __cpp_lib_ranges
} // namespace q20::ranges

QT_END_NAMESPACE

#endif /* Q20ITERATOR_H */
