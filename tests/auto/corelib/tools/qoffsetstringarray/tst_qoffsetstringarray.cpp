// Copyright (C) 2018 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QTest>
#include <QtTest/private/qcomparisontesthelper_p.h>

#include <QtCore/qstdlibdetection.h>
#include <private/qoffsetstringarray_p.h>

#include <algorithm>
#include <iterator>
#include <type_traits>

class tst_QOffsetStringArray : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void access();
    void contains();
    void iteration();
    void reverseIteration();
    void randomAccessIterator();
    void iteratorComparison();
    void iteratorOrdering_data();
    void iteratorOrdering();
};


constexpr const auto messages = qOffsetStringArray(
    "level - 0",
    "level - 1",
    "level - 2",
    "level - 3",
    "level - 4"
);
static_assert(messages.MaxElementLength == std::char_traits<char>::length("level - 0"));

// When compiled with C++20, this is using the native char8_t
constexpr auto utf8Messages = qOffsetStringArray(
    u8"level - 0",
    u8"level - 1",
    u8"level - 2",
    u8"level - 3",
    u8"level - 4"
);
static_assert(utf8Messages.MaxElementLength == std::char_traits<char>::length("level - 0"));

constexpr auto utf16Messages = qOffsetStringArray(
    u"level - 0",
    u"level - 1",
    u"level - 2",
    u"level - 3",
    u"level - 4"
);
static_assert(utf16Messages.MaxElementLength == std::char_traits<char>::length("level - 0"));

constexpr const auto messages257 = qOffsetStringArray(
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",

    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",

    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "", "", "", "",
    "", "", "", "", "", "", "end"
);
static_assert(messages257.MaxElementLength == std::char_traits<char>::length("end"));

constexpr const auto messagesBigOffsets = qOffsetStringArray(
    "        10        20        30        40        50        60        70        80        90",
    "        10        20        30        40        50        60        70        80        90",
    "        10        20        30        40        50        60        70        80        90",
    "        10        20        30        40        50        60        70        80        90"
);
static_assert(messagesBigOffsets.MaxElementLength == 90);

void tst_QOffsetStringArray::init()
{
    static_assert(messages.m_string.size() == 51);
    static_assert(messages.m_offsets.size() == 6);
    static_assert(std::is_same_v<decltype(messages.m_offsets)::value_type, quint8>);

    static_assert(utf8Messages.m_string.size() == 51);
    static_assert(utf8Messages.m_offsets.size() == 6);
    static_assert(std::is_same_v<decltype(utf8Messages.m_offsets)::value_type, quint8>);

    static_assert(utf16Messages.m_string.size() == 51);
    static_assert(utf16Messages.m_offsets.size() == 6);
    static_assert(std::is_same_v<decltype(utf16Messages.m_offsets)::value_type, quint8>);

    static_assert(messages257.m_offsets.size() == 258);
    static_assert(messages257.m_string.size() == 261);
    static_assert(std::is_same_v<decltype(messages257.m_offsets)::value_type, quint16>);

    static_assert(messagesBigOffsets.m_offsets.size() == 5);
    static_assert(messagesBigOffsets.m_string.size() == 365);
    static_assert(std::is_same_v<decltype(messagesBigOffsets.m_offsets)::value_type, quint16>);
}

void tst_QOffsetStringArray::access()
{
    QCOMPARE(messages[0], "level - 0");
    QCOMPARE(messages[1], "level - 1");
    QCOMPARE(messages[2], "level - 2");
    QCOMPARE(messages[3], "level - 3");
    QCOMPARE(messages[4], "level - 4");
    // out of bounds returns empty strings:
    QCOMPARE(messages[5], "");
    QCOMPARE(messages[6], "");

    auto view0 = messages.viewAt(0);
    static_assert(std::is_same_v<decltype(view0), QByteArrayView>);
    QCOMPARE(view0, "level - 0");

    QCOMPARE(utf8Messages[0], QUtf8StringView(u8"level - 0"));
    QCOMPARE(utf8Messages[1], QUtf8StringView(u8"level - 1"));
    QCOMPARE(utf8Messages[2], QUtf8StringView(u8"level - 2"));
    QCOMPARE(utf8Messages[3], QUtf8StringView(u8"level - 3"));
    QCOMPARE(utf8Messages[4], QUtf8StringView(u8"level - 4"));
    QCOMPARE(utf8Messages[5], QUtf8StringView(u8""));
    QCOMPARE(utf8Messages[6], QUtf8StringView(u8""));

    auto u8view0 = utf8Messages.viewAt(0);
#ifdef __cpp_char8_t
    static_assert(std::is_same_v<decltype(u8view0), QUtf8StringView>);
#endif
    QCOMPARE(u8view0, u8"level - 0");
    QCOMPARE(utf8Messages.viewAt(1), u8"level - 1");
    QCOMPARE(utf8Messages.viewAt(2), u8"level - 2");
    QCOMPARE(utf8Messages.viewAt(3), u8"level - 3");
    QCOMPARE(utf8Messages.viewAt(4), u8"level - 4");
    // viewAt has no size checking!

    QCOMPARE(utf16Messages[0], QStringView(u"level - 0"));
    QCOMPARE(utf16Messages[1], QStringView(u"level - 1"));
    QCOMPARE(utf16Messages[2], QStringView(u"level - 2"));
    QCOMPARE(utf16Messages[3], QStringView(u"level - 3"));
    QCOMPARE(utf16Messages[4], QStringView(u"level - 4"));
    QCOMPARE(utf16Messages[5], QStringView(u""));
    QCOMPARE(utf16Messages[6], QStringView(u""));

    auto uview0 = utf16Messages.viewAt(0);
    static_assert(std::is_same_v<decltype(uview0), QStringView>);
    QCOMPARE(uview0, u"level - 0");
    QCOMPARE(utf16Messages.viewAt(1), u"level - 1");
    QCOMPARE(utf16Messages.viewAt(2), u"level - 2");
    QCOMPARE(utf16Messages.viewAt(3), u"level - 3");
    QCOMPARE(utf16Messages.viewAt(4), u"level - 4");
}

void tst_QOffsetStringArray::contains()
{
    QVERIFY(!messages.contains(""));
    QVERIFY( messages.contains("level - 0"));
    std::string l2 = "level - 2"; // make sure we don't compare pointer values
    QVERIFY( messages.contains(l2));
    QByteArray L4 = "Level - 4";
    QVERIFY( messages.contains(L4, Qt::CaseInsensitive));
    QVERIFY(!messages.contains(L4, Qt::CaseSensitive));

    QVERIFY(!utf8Messages.contains(u8""));
    QVERIFY( utf8Messages.contains(u8"level - 0"));
#ifdef __cpp_lib_char8_t
    std::u8string u8l2 = u8"level - 2"; // make sure we don't compare pointer values
    QVERIFY( utf8Messages.contains(u8l2));
#endif
    QUtf8StringView u8l4 = u8"Level - 4";
    QVERIFY( utf8Messages.contains(u8l4, Qt::CaseInsensitive));
    QVERIFY(!utf8Messages.contains(u8l4, Qt::CaseSensitive));

    QVERIFY(!utf16Messages.contains(u""));
    QVERIFY( utf16Messages.contains(u"level - 0"));
    std::u16string ul2 = u"level - 2"; // make sure we don't compare pointer values
    QVERIFY( utf16Messages.contains(ul2));
    QString ul4 = "Level - 4";
    QVERIFY( utf16Messages.contains(ul4, Qt::CaseInsensitive));
    QVERIFY(!utf16Messages.contains(ul4, Qt::CaseSensitive));
}

void tst_QOffsetStringArray::iteration()
{
    using It = decltype(messages)::const_iterator;
    static_assert(std::is_same_v<It, decltype(messages)::iterator>);
    static_assert(std::is_same_v<decltype(messages.begin()), It>);
    static_assert(std::is_same_v<decltype(messages.cbegin()), It>);
#ifdef __cpp_lib_ranges
    static_assert(std::input_iterator<It>);
    static_assert(std::random_access_iterator<It>);
    static_assert(std::sentinel_for<It, It>);
#endif

    // char: iteration yields QByteArrayView
    {
        const QList seen(messages.begin(), messages.end()); // CTAD
        static_assert(std::is_same_v<typename decltype(seen)::value_type, QByteArrayView>);
        const QList<QByteArrayView> expected = {
            "level - 0",
            "level - 1",
            "level - 2",
            "level - 3",
            "level - 4",
        };
        QCOMPARE_EQ(seen, expected);
    }

    // explicit iterator loop, post-increment
    {
        int n = 0;
        for (auto it = messages.cbegin(); it != messages.cend(); it++)
            QCOMPARE(*it, messages.viewAt(n++));
        QCOMPARE(n, messages.count());
    }

    // operator-> gives access to the view's members
    {
        QCOMPARE(messages.begin()->size(), qsizetype(9));
        QCOMPARE((messages.begin() + 4)->data()[8], '4');
    }

    // std algorithms work with the iterators
    {
        QCOMPARE(std::distance(messages.begin(), messages.end()),
                 messages.count());
        QCOMPARE(std::count_if(messages.begin(), messages.end(),
                               [](QByteArrayView v) { return v.endsWith('2') || v.endsWith('3'); }),
                 2);
        auto found = std::find(messages.begin(), messages.end(), QByteArrayView("level - 3"));
        QCOMPARE(found - messages.begin(), 3);
    }

    // iteration over the big array (uint16 offsets, with empty strings)
    {
        qsizetype total = 0;
        qsizetype nonEmpty = 0;
        for (QByteArrayView v : messages257) {
            total += v.size();
            nonEmpty += !v.isEmpty();
        }
        QCOMPARE(total, qsizetype(3));
        QCOMPARE(nonEmpty, qsizetype(1));
        QCOMPARE(qsizetype(std::distance(messages257.begin(), messages257.end())), qsizetype(257));
        QCOMPARE(messages257.begin()[256], QByteArrayView("end"));
    }

    // UTF-16: iteration yields QStringView
    {
        const QList seen(utf16Messages.begin(), utf16Messages.end()); // CTAD
        static_assert(std::is_same_v<typename decltype(seen)::value_type, QStringView>);
        const QList<QStringView> expected = {
            u"level - 0",
            u"level - 1",
            u"level - 2",
            u"level - 3",
            u"level - 4",
        };
        QCOMPARE(seen, expected);
    }
}

void tst_QOffsetStringArray::reverseIteration()
{
    {
        auto rit = messages.crbegin();
        QCOMPARE(*rit, "level - 4");
        QCOMPARE(*(rit + 1), "level - 3");
        QCOMPARE(rit[4], "level - 0");
        ++rit;
        QCOMPARE(*rit, "level - 3");
    }

    {
        const QList seen(messages.crbegin(), messages.crend()); // CTAD
        static_assert(std::is_same_v<typename decltype(seen)::value_type, QByteArrayView>);
        const QList<QByteArrayView> expected = {
            "level - 4",
            "level - 3",
            "level - 2",
            "level - 1",
            "level - 0",
        };
        QCOMPARE(seen, expected);
    }

    // std algorithms work with the iterators
    {
        QCOMPARE(std::distance(messages.rbegin(), messages.rend()),
                 messages.count());
        QCOMPARE(std::distance(utf8Messages.rbegin(), utf8Messages.rend()),
                 utf8Messages.count());
        QCOMPARE(*utf8Messages.rbegin(), QUtf8StringView(u8"level - 4"));
        QCOMPARE(*utf16Messages.rbegin(), QStringView(u"level - 4"));
    }

    // operator-> gives access to the view's members
    {
#ifdef __cpp_lib_ranges
        // libc++ < 20 does not implement https://wg21.link/LWG3725
# if !defined(Q_STL_LIBCPP) || _LIBCPP_VERSION >= 200000
        // std::reverse_iterator::operator->() only works for iterators that return
        // by value (like ours) since C++20 (it used to take the address of op*())
        QCOMPARE(messages.rbegin()->size(), qsizetype(9));
        QCOMPARE((messages.rbegin() + 4)->data()[8], '0');
# endif // old libc++
#endif
    }
}

void tst_QOffsetStringArray::randomAccessIterator()
{
    const auto b = messages.begin();
    const auto e = messages.end();

    QCOMPARE(e - b, messages.count());
    QCOMPARE(b - e, -messages.count());

    {
        auto it = b;
        it += 2;
        QCOMPARE(*it, "level - 2");
        it -= 1;
        QCOMPARE(*it, "level - 1");
        QCOMPARE(*(it + 3), "level - 4");
        QCOMPARE(*(3 + it), "level - 4");
        QCOMPARE(*(it - 1), "level - 0");
        QCOMPARE(it[0], "level - 1");
        QCOMPARE(it[2], "level - 3");
        QCOMPARE(it[-1], "level - 0");
        QCOMPARE(it - b, 1);
        QCOMPARE((it + 3) - it, 3);
    }

    // pre/post decrement
    {
        auto it = e;
        QCOMPARE(*--it, "level - 4");
        QCOMPARE(*it--, "level - 4");
        QCOMPARE(*it,   "level - 3");
        QCOMPARE(it - b, messages.count() - 2);
    }

    // pre/post increment
    {
        auto it = b;
        QCOMPARE(*++it, "level - 1");
        QCOMPARE(*it++, "level - 1");
        QCOMPARE(*it,   "level - 2");
        QCOMPARE(it - b, 2);
    }

    // stepping to end and back
    {
        auto it = b + messages.count();
        QCOMPARE_EQ(it, e);
        QCOMPARE(it - b, messages.count());
        QCOMPARE(*(it - 1), "level - 4");
    }

    // reverse iterator arithmetic
    {
        auto rit = messages.rbegin();
        QCOMPARE_EQ(rit + messages.count(), messages.rend());
        QCOMPARE(messages.rend() - rit, messages.count());
    }

    // the big array: jump across the uint16-offset range
    {
        auto bigB = messages257.begin();
        QCOMPARE_EQ(bigB + 257, messages257.end());
        QCOMPARE((bigB + 256) - bigB, 256);
        QCOMPARE(*(messages257.end() - 1), QByteArrayView("end"));
    }
}

void tst_QOffsetStringArray::iteratorComparison()
{
    QTestPrivate::testAllComparisonOperatorsCompile<decltype(messages)::iterator>();

    const auto b = messages.begin();
    const auto e = messages.end();
    auto mid = b + 2;

    QCOMPARE_EQ(b, messages.cbegin());
    QCOMPARE_NE(b, e);
    QCOMPARE_EQ(mid, b + 2);
    QCOMPARE_NE(mid, b + 3);

    QCOMPARE_LT(b, mid);
    QCOMPARE_LT(mid, e);
    QCOMPARE_GT(e, mid);
    QCOMPARE_LE(b, b);
    QCOMPARE_GE(e, mid);
    QVERIFY(!(mid < b));
    QVERIFY(!(mid > e));

    // value-initialized iterators compare equal to each other
    decltype(messages)::iterator d1 = {}, d2 = {};
    QCOMPARE_EQ(d1, d2);
}

constexpr auto one = qOffsetStringArray("one", "1");
constexpr auto two = qOffsetStringArray("two", "2");

void tst_QOffsetStringArray::iteratorOrdering_data()
{
    // two arrays with different content, but identical type:
    using O = decltype(one);
    static_assert(std::is_same_v<O, decltype(two)>);

    QTest::addColumn<O::iterator>("lhs");
    QTest::addColumn<O::iterator>("rhs");
    QTest::addColumn<Qt::partial_ordering>("expected");

    const auto b1 = one.begin();
    const auto e1 = one.end();
    const auto b2 = two.begin();
    const auto e2 = two.end();

    QTest::addRow("b1-b1") << b1 << b1 << Qt::partial_ordering::equivalent;
    QTest::addRow("e1-b1") << e1 << b1 << Qt::partial_ordering::greater;
    QTest::addRow("b1-e1") << b1 << e1 << Qt::partial_ordering::less;
    QTest::addRow("e1-e1") << e1 << e1 << Qt::partial_ordering::equivalent;

    QTest::addRow("b2-b1") << b2 << b1 << Qt::partial_ordering::unordered;
    QTest::addRow("e1-b2") << e1 << b2 << Qt::partial_ordering::unordered;
    QTest::addRow("b2-e1") << b2 << e1 << Qt::partial_ordering::unordered;
    QTest::addRow("e1-e2") << e1 << e2 << Qt::partial_ordering::unordered;
}

void tst_QOffsetStringArray::iteratorOrdering()
{
    using O = decltype(one);
    QFETCH(const O::iterator, lhs);
    QFETCH(const O::iterator, rhs);
    QFETCH(const Qt::partial_ordering, expected);

    QTestPrivate::testAllComparisonOperators(lhs, rhs, expected);
}

QTEST_APPLESS_MAIN(tst_QOffsetStringArray)
#include "tst_qoffsetstringarray.moc"
