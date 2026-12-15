// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QTest>
#include <QtCore/q20algorithm.h>
#include <QtCore/qbytearraylist.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <forward_list>
#include <functional>
#include <iterator>
#include <list>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

// A weak ordering (not a total one): "a" and "A" are equivalent, but not equal.
// Transparent, so we can also look up with a std::string_view needle.
struct CaseInsensitiveLess
{
    using is_transparent = void;

    static constexpr char lower(char c) noexcept { return c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c; }

    constexpr bool operator()(char lhs, char rhs) const noexcept
    { return lower(lhs) < lower(rhs); }

    constexpr bool operator()(std::string_view lhs, std::string_view rhs) const noexcept
    {
        const auto n = std::min(lhs.size(), rhs.size());
        for (std::size_t i = 0; i < n; ++i) {
            if (lower(lhs[i]) != lower(rhs[i]))
                return lower(lhs[i]) < lower(rhs[i]);
        }
        return lhs.size() < rhs.size();
    }
};

// Wraps any iterator so that it is only a ForwardIterator, even in constexpr contexts,
// where we can't use std::list.
template <typename It>
class ForwardOnly
{
    It it;
public:
    using iterator_category = std::forward_iterator_tag;
    using value_type = typename std::iterator_traits<It>::value_type;
    using difference_type = std::ptrdiff_t;
    using pointer = typename std::iterator_traits<It>::pointer;
    using reference = typename std::iterator_traits<It>::reference;

    constexpr ForwardOnly() = default;
    constexpr explicit ForwardOnly(It i) : it(i) {}

    constexpr reference operator*() const { return *it; }
    constexpr pointer operator->() const { return &*it; }
    constexpr ForwardOnly &operator++() { ++it; return *this; }
    constexpr ForwardOnly operator++(int) { auto t = *this; ++*this; return t; }

    friend constexpr bool operator==(const ForwardOnly &a, const ForwardOnly &b)
    { return a.it == b.it; }
    friend constexpr bool operator!=(const ForwardOnly &a, const ForwardOnly &b)
    { return !(a == b); }
};

static_assert(std::is_same_v<std::iterator_traits<ForwardOnly<const int *>>::iterator_category,
                             std::forward_iterator_tag>);

} // unnamed namespace

class tst_q20_algorithm : public QObject
{
    Q_OBJECT

private:
    static void adjacent_sorted_data();
    template <typename Container>
    void adjacent_sorted_impl();

    void bounds_data(bool caseInsensitive);
    template <typename Container, typename Compare>
    void bounds_impl();

private Q_SLOTS:
    void adjacent_sorted_vector_data() { adjacent_sorted_data(); }
    void adjacent_sorted_vector() { adjacent_sorted_impl<std::vector<int>>(); }
    void adjacent_sorted_list_data() { adjacent_sorted_data(); }
    void adjacent_sorted_list() { adjacent_sorted_impl<std::list<int>>(); }
    void adjacent_sorted_forward_list_data() { adjacent_sorted_data(); }
    void adjacent_sorted_forward_list() { adjacent_sorted_impl<std::forward_list<int>>(); }


    void bounds_vector_less_data() { bounds_data(false); }
    void bounds_vector_less() { bounds_impl<std::vector<std::string>, std::less<>>(); }
    void bounds_vector_ci_data() { bounds_data(true); }
    void bounds_vector_ci() { bounds_impl<std::vector<std::string>, CaseInsensitiveLess>(); }
    // actual ForwardIterators, ie. not random-access:
    void bounds_list_less_data() { bounds_data(false); }
    void bounds_list_less() { bounds_impl<std::list<std::string>, std::less<>>(); }
    void bounds_list_ci_data() { bounds_data(true); }
    void bounds_list_ci() { bounds_impl<std::list<std::string>, CaseInsensitiveLess>(); }
    void bounds_forward_list_less_data() { bounds_data(false); }
    void bounds_forward_list_less() { bounds_impl<std::forward_list<std::string>, std::less<>>(); }
    void bounds_forward_list_ci_data() { bounds_data(true); }
    void bounds_forward_list_ci() { bounds_impl<std::forward_list<std::string>, CaseInsensitiveLess>(); }

    void constExpr();
};

void tst_q20_algorithm::adjacent_sorted_data()
{
    QTest::addColumn<QList<int>>("seq");
    // expected result positions (== size() for "not found" / "sorted"):
    QTest::addColumn<int>("findEqual");    // adjacent_find(equal_to)
    QTest::addColumn<int>("findLess");     // adjacent_find(less)
    QTest::addColumn<int>("findLessEq");   // adjacent_find(less_equal)
    QTest::addColumn<int>("findGreater");  // adjacent_find(greater)
    QTest::addColumn<int>("untilLess");    // is_sorted_until(less)
    QTest::addColumn<int>("untilGreater"); // is_sorted_until(greater)

    auto row = [](const QList<int> seq, int fe, int fl, int fle, int fg, int sl, int sg) {
        // ### use qJoin()
        QByteArray joined;
        for (int i : seq) {
            joined += QByteArray::number(i);
            joined += ',';
        }
        if (!joined.isEmpty())
            joined.chop(1);
        QTest::addRow("%s", joined.isEmpty() ? "<empty>" : joined.constData())
                << seq << fe << fl << fle << fg << sl << sg;
    };

    row({},                    0, 0, 0, 0, 0, 0);
    row({1},                   1, 1, 1, 1, 1, 1);
    row({1, 1},                0, 2, 0, 2, 2, 2);
    row({1, 2},                2, 0, 0, 2, 2, 1);
    row({2, 1},                2, 2, 2, 0, 1, 2);
    row({1, 2, 3, 4, 5},       5, 0, 0, 5, 5, 1);
    row({1, 2, 2, 3, 3, 3, 5}, 1, 0, 0, 7, 7, 1);
    row({5, 4, 3, 2, 1},       5, 5, 5, 0, 1, 5);
    row({5, 5, 4, 3, 3, 1},    0, 6, 0, 1, 2, 6);
    row({7, 7, 7, 7},          0, 4, 0, 4, 4, 4);
    row({1, 1, 2, 3},          0, 1, 0, 4, 4, 2);
    row({1, 2, 3, 3},          2, 0, 0, 4, 4, 1);
    row({1, 2, 5, 3, 4, 6},    6, 0, 0, 2, 3, 1);
    row({1, 2, 3, 4, 0},       5, 0, 0, 3, 4, 1);
    row({2, 1, 3, 4},          4, 1, 1, 0, 1, 2);
    row({1, 3, 2, 4, 3, 5},    6, 0, 0, 1, 2, 1);
    row({1, 3, 2, 2, 4},       2, 0, 0, 1, 2, 1);
    row({1, 2, 1, 2, 1},       5, 0, 0, 1, 2, 1);
}

template <typename Container>
void tst_q20_algorithm::adjacent_sorted_impl()
{
    QFETCH(const QList<int>, seq);
    QFETCH(const int, findEqual);
    QFETCH(const int, findLess);
    QFETCH(const int, findLessEq);
    QFETCH(const int, findGreater);
    QFETCH(const int, untilLess);
    QFETCH(const int, untilGreater);

    const Container c(seq.begin(), seq.end());
    const auto b = c.begin();
    const auto e = c.end();
    const auto idx = [&](auto it) { return int(std::distance(b, it)); };

    // Check q20:: against the expected value from the table, and against std::
    const auto checkFind = [&](int expected, auto pred) {
        const auto it = q20::adjacent_find(b, e, pred);
        QCOMPARE_EQ(idx(it), expected);
        QVERIFY(it == std::adjacent_find(b, e, pred));
    };
    const auto checkSorted = [&](int expected, auto comp) {
        const auto it = q20::is_sorted_until(b, e, comp);
        QCOMPARE_EQ(idx(it), expected);
        QVERIFY(it == std::is_sorted_until(b, e, comp));
        QCOMPARE_EQ(q20::is_sorted(b, e, comp), expected == int(seq.size()));
        QCOMPARE_EQ(q20::is_sorted(b, e, comp), std::is_sorted(b, e, comp));
    };

    checkFind(findEqual, std::equal_to<>{});
    if (QTest::currentTestFailed())
        return;
    checkFind(findLess, std::less<>{});
    if (QTest::currentTestFailed())
        return;
    checkFind(findLessEq, std::less_equal<>{}); // not a valid ordering, but a fine predicate here
    if (QTest::currentTestFailed())
        return;
    checkFind(findGreater, std::greater<>{});
    if (QTest::currentTestFailed())
        return;
    checkSorted(untilLess, std::less<>{});
    if (QTest::currentTestFailed())
        return;
    checkSorted(untilGreater, std::greater<>{});
    if (QTest::currentTestFailed())
        return;

    // default predicates:
    QVERIFY(q20::adjacent_find(b, e) == std::adjacent_find(b, e));
    QCOMPARE_EQ(idx(q20::adjacent_find(b, e)), findEqual);
    QVERIFY(q20::is_sorted_until(b, e) == std::is_sorted_until(b, e));
    QCOMPARE_EQ(idx(q20::is_sorted_until(b, e)), untilLess);
    QCOMPARE_EQ(q20::is_sorted(b, e), std::is_sorted(b, e));

    // the predicate is invoked once per adjacent pair, until a match is found:
    {
        int calls = 0;
        q20::adjacent_find(b, e, [&](int l, int r) { ++calls; return l == r; });
        const int pairs = std::max(int(seq.size()) - 1, 0);
        QCOMPARE_EQ(calls, findEqual == int(seq.size()) ? pairs : findEqual + 1);
    }
}

void tst_q20_algorithm::bounds_data(bool caseInsensitive)
{
    QTest::addColumn<QByteArrayList>("haystack"); // sorted according to the comparator
    QTest::addColumn<QByteArray>("needleData");

    struct Shape {
        const char *name;
        bool needsCaseInsensitive; // haystack only sorted under CaseInsensitiveLess
        QByteArrayList haystack;
        QByteArrayList needles;
    };
    const Shape shapes[] = {
        // all lower-case, so sorted under both comparators:
        {"empty",           false, {},                                     {"", "a"}},
        {"single",          false, {"m"},                                  {"a", "m", "z"}},
        {"single-empty",    false, {""},                                   {"", "a"}},
        {"two",             false, {"c", "e"},                             {"", "c", "d", "e", "z"}},
        {"all-equal",       false, {"k", "k", "k", "k"},                   {"j", "k", "l"}},
        {"all-equal-odd",   false, {"k", "k", "k"},                        {"j", "k", "l"}},
        {"dup-front",       false, {"a", "a", "b", "c"},                   {"a", "b", "c", "d"}},
        {"dup-back",        false, {"a", "b", "c", "c"},                   {"", "a", "c", "d"}},
        {"dup-middle",      false, {"a", "b", "b", "b", "c"},              {"a", "b", "bb", "c"}},
        {"empty-strings",   false, {"", "", "a"},                          {"", "a", "b"}},
        {"unique-odd",      false, {"a", "c", "e", "g", "i", "k", "m"},    {"", "a", "b", "g", "h", "m", "n"}},
        {"unique-even",     false, {"a", "c", "e", "g", "i", "k"},         {"", "a", "b", "g", "h", "k", "l"}},
        {"runs",            false, {"b", "b", "d", "d", "d", "f", "h", "h", "h", "h", "j", "l", "l", "n", "n", "n"},
                                   {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o"}},
        // equivalent, but not equal, elements:
        {"ci-single",       true,  {"A"},                                  {"a", "A", "b"}},
        {"ci-pair",         true,  {"a", "A"},                             {"a", "A", "b", "B"}},
        {"ci-runs",         true,  {"a", "A", "B", "b", "b", "C", "c", "c"},
                                   {"", "a", "A", "b", "B", "c", "C", "d"}},
        {"ci-between",      true,  {"a", "B", "c"},                        {"b", "B", "C", "A", "D"}},
        {"ci-strings",      true,  {"Apple", "apple", "APPLE", "Banana", "banana"},
                                   {"apple", "APPLE", "aPPle", "app", "applesauce", "BANANA", "cherry"}},
    };

    for (const Shape &s : shapes) {
        if (s.needsCaseInsensitive && !caseInsensitive)
            continue;
        for (const QByteArray &needle : s.needles)
            QTest::addRow("%s/needle=%s", s.name, needle.constData()) << s.haystack << needle;
    }
}

template <typename Container, typename Compare>
void tst_q20_algorithm::bounds_impl()
{
    QFETCH(const QByteArrayList, haystack);
    QFETCH(const QByteArray, needleData);
    const Compare comp;

    std::vector<std::string> tmp;
    for (const QByteArray &s : haystack)
        tmp.emplace_back(s.constData(), size_t(s.size()));
    const Container c(tmp.begin(), tmp.end());
    const std::string needle(needleData.constData(), size_t(needleData.size()));
    const std::string_view needleView = needle;

    // Valid input?
    QVERIFY(std::is_sorted(c.begin(), c.end(), comp));

    // The expected result, computed with a brute-force linear scan, so that the test doesn't
    // degenerate into comparing std:: with itself if q20:: is just an alias for std::
    // (the bounds of a sorted range are given by counting):
    const auto expectedLower = std::count_if(c.begin(), c.end(),
                                             [&](const std::string &x) { return comp(x, needle); });
    const auto expectedUpper = std::count_if(c.begin(), c.end(),
                                             [&](const std::string &x) { return !comp(needle, x); });
    QCOMPARE_LE(expectedLower, expectedUpper);

    const auto lower = q20::ranges::lower_bound(c.begin(), c.end(), needle, comp);
    const auto upper = q20::ranges::upper_bound(c.begin(), c.end(), needle, comp);
    QCOMPARE_EQ(std::distance(c.begin(), lower), expectedLower);
    QCOMPARE_EQ(std::distance(c.begin(), upper), expectedUpper);

    // ... same as std::
    QCOMPARE_EQ(lower, std::lower_bound(c.begin(), c.end(), needle, comp));
    QCOMPARE_EQ(upper, std::upper_bound(c.begin(), c.end(), needle, comp));

    // [lower, upper) is exactly the range of elements equivalent to needle:
    for (auto it = c.begin(); it != c.end(); ++it) {
        const bool equivalent = !comp(*it, needle) && !comp(needle, *it);
        const bool inRange = std::distance(c.begin(), it) >= expectedLower
                          && std::distance(c.begin(), it) < expectedUpper;
        QCOMPARE_EQ(inRange, equivalent);
    }

    // heterogeneous lookup:
    QVERIFY(q20::ranges::lower_bound(c.begin(), c.end(), needleView, comp) == lower);
    QVERIFY(q20::ranges::upper_bound(c.begin(), c.end(), needleView, comp) == upper);

    // default comparator:
    if constexpr (std::is_same_v<Compare, std::less<>>) {
        QVERIFY(q20::ranges::lower_bound(c.begin(), c.end(), needle) == lower);
        QVERIFY(q20::ranges::upper_bound(c.begin(), c.end(), needle) == upper);
    }
}

template <typename It, typename T, typename Compare = std::less<>>
constexpr std::ptrdiff_t lowerIndex(It first, It last, const T &value, Compare comp = {})
{ return q20::ranges::distance(first, q20::ranges::lower_bound(first, last, value, comp)); }

template <typename It, typename T, typename Compare = std::less<>>
constexpr std::ptrdiff_t upperIndex(It first, It last, const T &value, Compare comp = {})
{ return q20::ranges::distance(first, q20::ranges::upper_bound(first, last, value, comp)); }

template <typename It, typename T, typename Compare = std::less<>>
constexpr bool contains(It first, It last, const T &value, Compare comp = {})
{ return q20::ranges::binary_search(first, last, value, comp); }

void tst_q20_algorithm::constExpr()
{
    // random-access, strict total order
    {
        static constexpr std::array<int, 8> a = {1, 2, 2, 2, 4, 4, 7, 9};
        constexpr auto b = a.data();
        constexpr auto e = a.data() + a.size();
        static_assert(lowerIndex(b, e, 0) == 0);
        static_assert(upperIndex(b, e, 0) == 0);
        static_assert(lowerIndex(b, e, 1) == 0);
        static_assert(upperIndex(b, e, 1) == 1);
        static_assert(lowerIndex(b, e, 2) == 1);
        static_assert(upperIndex(b, e, 2) == 4);
        static_assert(lowerIndex(b, e, 3) == 4);
        static_assert(upperIndex(b, e, 3) == 4);
        static_assert(lowerIndex(b, e, 4) == 4);
        static_assert(upperIndex(b, e, 4) == 6);
        static_assert(lowerIndex(b, e, 9) == 7);
        static_assert(upperIndex(b, e, 9) == 8);
        static_assert(lowerIndex(b, e, 10) == 8);
        static_assert(upperIndex(b, e, 10) == 8);
        static_assert(!contains(b, e, 0));
        static_assert(contains(b, e, 2));
        static_assert(contains(b, e, 4));
        static_assert(contains(b, e, 7));
        static_assert(!contains(b, e, 8));
        static_assert(!contains(b, e, 10));
        // with explicit comparator:
        static_assert(lowerIndex(b, e, 2, std::less<int>{}) == 1);
        static_assert(upperIndex(b, e, 2, std::less<int>{}) == 4);
        // empty range:
        static_assert(lowerIndex(b, b, 2) == 0);
        static_assert(upperIndex(b, b, 2) == 0);
        // single element:
        static_assert(lowerIndex(b, b + 1, 1) == 0);
        static_assert(upperIndex(b, b + 1, 1) == 1);
        // descending: same algorithm with the comparator flipped
        static constexpr std::array<int, 5> d = {9, 7, 7, 3, 1};
        static_assert(lowerIndex(d.data(), d.data() + d.size(), 7, std::greater<>{}) == 1);
        static_assert(upperIndex(d.data(), d.data() + d.size(), 7, std::greater<>{}) == 3);
    }
    // forward-only iterators, weak order (equivalent, but not equal elements)
    {
        static constexpr std::array<char, 7> s = {'a', 'A', 'b', 'B', 'B', 'c', 'C'};
        constexpr ForwardOnly b(s.data());
        constexpr ForwardOnly e(s.data() + s.size());
        constexpr CaseInsensitiveLess ci;
        static_assert(lowerIndex(b, e, ' ', ci) == 0);
        static_assert(upperIndex(b, e, ' ', ci) == 0);
        static_assert(lowerIndex(b, e, 'a', ci) == 0);
        static_assert(upperIndex(b, e, 'a', ci) == 2);
        static_assert(lowerIndex(b, e, 'A', ci) == 0);
        static_assert(upperIndex(b, e, 'A', ci) == 2);
        static_assert(lowerIndex(b, e, 'b', ci) == 2);
        static_assert(upperIndex(b, e, 'b', ci) == 5);
        static_assert(lowerIndex(b, e, 'B', ci) == 2);
        static_assert(upperIndex(b, e, 'B', ci) == 5);
        static_assert(lowerIndex(b, e, 'C', ci) == 5);
        static_assert(upperIndex(b, e, 'C', ci) == 7);
        static_assert(lowerIndex(b, e, 'd', ci) == 7);
        static_assert(upperIndex(b, e, 'd', ci) == 7);
        static_assert(lowerIndex(b, b, 'a', ci) == 0);
        static_assert(upperIndex(b, b, 'a', ci) == 0);
        static_assert(!contains(b, e, ' ', ci));
        static_assert(contains(b, e, 'a', ci));
        static_assert(contains(q20::ranges::next(b), e, 'a', ci));
        static_assert(contains(b, e, 'A', ci));
        static_assert(contains(b, e, 'c', ci));
        static_assert(!contains(e, e, 'a', ci));

        // under plain std::less, 'A' < 'B' < 'C' < 'a' < ...; the array isn't sorted, so
        // don't do that. Instead, show that the weak order is what makes a difference:
        static constexpr std::array<char, 4> t = {'A', 'B', 'a', 'b'}; // sorted by std::less
        static_assert(lowerIndex(t.data(), t.data() + t.size(), 'a') == 2);
        static_assert(upperIndex(t.data(), t.data() + t.size(), 'a') == 3);
    }

    //
    // adjacent_find/is_sorted_until/is_sorted
    //
    {
        static constexpr std::array<int, 7> a = {1, 2, 2, 3, 5, 4, 6};
        constexpr auto b = a.data();
        constexpr auto e = a.data() + a.size();
        static_assert(q20::adjacent_find(b, e) == b + 1);
        static_assert(q20::adjacent_find(b + 2, e) == e);
        static_assert(q20::adjacent_find(b, e, std::greater<>{}) == b + 4);
        static_assert(q20::adjacent_find(b, b) == b);
        static_assert(q20::adjacent_find(b, b + 1) == b + 1);
        static_assert(q20::is_sorted_until(b, e) == b + 5);
        static_assert(!q20::is_sorted(b, e));
        static_assert(q20::is_sorted(b, b + 5));
        static_assert(q20::is_sorted(b, b));
        static_assert(q20::is_sorted(b, b + 1));
        static_assert(q20::adjacent_find(b, e, std::less_equal<>{}) == b);
        static_assert(q20::adjacent_find(b + 4, e, std::less_equal<>{}) == b + 5);
        static_assert(q20::is_sorted(b + 5, e));
        static_assert(q20::is_sorted_until(b, e, std::greater<>{}) == b + 1);
    }

    {
        static constexpr std::array<int, 6> u = {1, 2, 2, 3, 1, 4};
        constexpr auto ub = u.data();
        constexpr auto ue = u.data() + u.size();
        static_assert(q20::adjacent_find(ub, ue) == ub + 1);
        static_assert(q20::adjacent_find(ub, ub) == ub);
        static_assert(q20::adjacent_find(ub, ub + 1) == ub + 1);
        static_assert(q20::adjacent_find(ub, ue, std::greater<>{}) == ub + 3);
        static_assert(q20::is_sorted_until(ub, ue) == ub + 4);
        static_assert(!q20::is_sorted(ub, ue));
        static_assert(q20::is_sorted(ub, ub + 4));

        constexpr ForwardOnly fb(ub);
        constexpr ForwardOnly fe(ue);
        constexpr auto at = [](int i) { return ForwardOnly(u.data() + i); };
        static_assert(q20::adjacent_find(fb, fe) == at(1));
        static_assert(q20::adjacent_find(fb, fb) == fb);
        static_assert(q20::adjacent_find(fb, at(1)) == at(1));
        static_assert(q20::adjacent_find(fb, fe, std::greater<>{}) == at(3));
        static_assert(q20::is_sorted_until(fb, fe) == at(4));
        static_assert(!q20::is_sorted(fb, fe));
        static_assert(q20::is_sorted(fb, at(4)));
    }

    // forward-only iterators, weak order
    {
        static constexpr std::array<char, 6> s = {'a', 'A', 'b', 'B', 'c', 'b'};
        constexpr ForwardOnly fb(s.data());
        constexpr ForwardOnly fe(s.data() + s.size());
        static constexpr CaseInsensitiveLess ci;
        static_assert(*q20::is_sorted_until(fb, fe, ci) == 'b');
        static_assert(q20::is_sorted_until(fb, fe, ci) == ForwardOnly(s.data() + 5));
        static_assert(q20::is_sorted(fb, ForwardOnly(s.data() + 5), ci));
        static_assert(!q20::is_sorted(fb, fe, ci));
        static_assert(q20::adjacent_find(fb, fe, [&](char l, char r) { return ci(r, l); })
                      == ForwardOnly(s.data() + 4));
    }
}

QTEST_APPLESS_MAIN(tst_q20_algorithm)
#include "tst_q20_algorithm.moc"
