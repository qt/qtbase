// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QTest>

#include <QtCore/q20functional.h>
#include <memory>
#include <type_traits>
#include <utility>

namespace {

struct Base
{
    int m = 42;
    constexpr int get() const noexcept { return m; }
    constexpr int add(int a, int b) { return m + a + b; }
    constexpr int lref() & { return 1; }
    constexpr int rref() && { return 2; }
    constexpr int cref() const & { return 3; }
};
struct Derived : Base {};

constexpr int freeFn(int a, int b) { return a * 10 + b; }
constexpr int freeFnNoexcept(int a) noexcept { return a; }

struct Functor
{
    constexpr int operator()(int a) & { return a + 1; }
    constexpr int operator()(int a) && { return a + 2; }
    constexpr int operator()(int a) const & { return a + 3; }
};

// non-copyable, to test perfect forwarding
struct MoveOnly
{
    int v;
    constexpr explicit MoveOnly(int i) : v(i) {}
    constexpr MoveOnly(MoveOnly &&o) noexcept : v(o.v) { o.v = -1; }
};
constexpr int consume(MoveOnly m) { return m.v; }

// constexpr-friendly smart-pointer-like
template <typename T>
struct Ptr
{
    T *p;
    constexpr T &operator*() const { return *p; }
};

// Checks that q20::invoke and std::invoke agree in result type, value and noexcept-ness;
// the call must be usable in constant expressions.
template <typename...Args>
void check_same(Args&&...args) {
    static_assert(std::is_same_v<decltype(q20::invoke(std::forward<Args>(args)...)),
                                 decltype(std::invoke(std::forward<Args>(args)...))>);
#ifndef Q_STL_DINKUMWARE // QNX ¯\_(ツ)_/¯
    static_assert(noexcept(q20::invoke(std::forward<Args>(args)...))
               == noexcept(std::invoke(std::forward<Args>(args)...)));
#endif
}

} // unnamed namespace

class tst_q20_functional : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void freeFunctions();
    void functors();
    void memberFunctions();
    void memberObjects();
    void forwarding();
    void runtimeMatchesStd();
};

void tst_q20_functional::freeFunctions()
{
    constexpr auto r = q20::invoke(freeFn, 4, 2);
    static_assert(r == 42);
    static_assert(q20::invoke(&freeFn, 1, 2) == 12);
    static_assert(q20::invoke([](int i) constexpr { return i * 2; }, 21) == 42);
    check_same(freeFn, 1, 2);
    check_same(&freeFn, 1, 2);
    check_same(freeFnNoexcept, 1);
#if !defined(Q_OS_QNX) && !defined(Q_OS_INTEGRITY) // ¯\_(ツ)_/¯
    static_assert(noexcept(q20::invoke(freeFnNoexcept, 1)));
    static_assert(!noexcept(q20::invoke(freeFn, 1, 2)));
#endif
    QCOMPARE(q20::invoke(freeFnNoexcept, 7), 7);
}

void tst_q20_functional::functors()
{
    {
        constexpr auto r = []() constexpr {
            Functor f = {};
            return q20::invoke(f, 0) * 100 + q20::invoke(std::as_const(f), 0) * 10
                   + q20::invoke(Functor{}, 0);
        }();
        static_assert(r == 1 * 100 + 3 * 10 + 2);
    }
    Functor f;
    check_same(f, 0);
    check_same(std::as_const(f), 0);
    check_same(Functor{}, 0);
    check_same(std::ref(f), 0);
}

void tst_q20_functional::memberFunctions()
{
    constexpr auto r = []() constexpr {
        Derived d;
        Base b;
        Base *pb = &b;
        Derived *pd = &d;
        int sum = 0;
        sum += q20::invoke(&Base::get, d);                      // derived object
        sum += q20::invoke(&Base::get, b);                      // object
        sum += q20::invoke(&Base::get, pb);                     // pointer
        sum += q20::invoke(&Base::get, pd);                     // pointer to derived
        sum += q20::invoke(&Base::get, Ptr<Base>{pb});          // smart pointer
        #ifdef __cpp_lib_constexpr_functional
        auto rw = std::ref(b);
        sum += q20::invoke(&Base::get, rw);                     // reference_wrapper
        sum += q20::invoke(&Base::add, rw, 1, 2);               // args
        #else
        sum += 42;
        sum += 45;
        #endif
        sum += q20::invoke(&Base::add, b, 1, 2);
        return sum;
    }();
    static_assert(r == 6 * 42 + 2 * 45);

    static_assert(q20::invoke(&Base::rref, Base{}) == 2);
#if __cplusplus >= 201707L // needs https://wg21.link/p0704 (no __cpp macro; adopted 2017-07)
    static_assert(q20::invoke(&Base::cref, Base{}) == 3);
#endif

    Base b;
    Derived d;
    check_same(&Base::get, b);
    check_same(&Base::get, d);
    check_same(&Base::get, &b);
    check_same(&Base::get, std::ref(b));
    check_same(&Base::get, std::cref(b));
    check_same(&Base::get, std::make_unique<Base>());
    check_same(&Base::add, b, 1, 2);
    check_same(&Base::lref, b);
    check_same(&Base::rref, Base{});
    check_same(&Base::cref, std::as_const(b));
}

void tst_q20_functional::memberObjects()
{
    constexpr auto r = []() constexpr {
        Derived d;
        Base b;
        int sum = 0;
        // Known to ICE on 1936..1951, unknown outside that range;
        // https://qt.godbolt.org/z/ffjMnqbjW
        // non-salient feature, so just hide for now:
        #if !defined(Q_CC_MSVC_ONLY) // || Q_CC_MSVC > 1951
        sum += q20::invoke(&Base::m, d);
        #else
        sum += 42;
        #endif
        sum += q20::invoke(&Base::m, b);
        sum += q20::invoke(&Base::m, &b);
        sum += q20::invoke(&Base::m, Ptr<Base>{&b});
        #ifdef __cpp_lib_constexpr_functional
        auto rw = std::ref(b);
        sum += q20::invoke(&Base::m, rw);
        #else
        sum += 42;
        #endif
        sum += q20::invoke(&Base::m, Base{});
        // Compiles, but yields an incorrect result:
        // https://qt.godbolt.org/z/ffjMnqbjW
        #if defined(__cpp_lib_constexpr_functional) || !defined(Q_CC_MSVC_ONLY) // || Q_CC_MSVC > 1951
        q20::invoke(&Base::m, b) = 7;           // lvalue result is assignable
        #else
        b.m = 7;
        #endif
        return sum + b.m;
    }();
    static_assert(r == 6 * 42 + 7);

    Base b;
    const Base cb;
    check_same(&Base::m, b);                    // int &
    check_same(&Base::m, cb);                   // const int &
    check_same(&Base::m, Base{});               // int &&
    check_same(&Base::m, &b);
    check_same(&Base::m, std::ref(b));
    check_same(&Base::m, std::cref(b));
    static_assert(std::is_same_v<decltype(q20::invoke(&Base::m, b)), int &>);
    static_assert(std::is_same_v<decltype(q20::invoke(&Base::m, cb)), const int &>);
    static_assert(std::is_same_v<decltype(q20::invoke(&Base::m, Base{})), int &&>);
    static_assert(std::is_same_v<decltype(q20::invoke(&Base::m, &b)), int &>);
}

void tst_q20_functional::forwarding()
{
    static_assert(q20::invoke(consume, MoveOnly{5}) == 5);
    MoveOnly m(6);
    QCOMPARE(q20::invoke(consume, std::move(m)), 6);
    QCOMPARE(m.v, -1);
}

void tst_q20_functional::runtimeMatchesStd()
{
    Base b;
    Derived d;
    auto up = std::make_unique<Base>();
    QCOMPARE(q20::invoke(&Base::add, b, 1, 2),
             std::invoke(&Base::add, b, 1, 2));
    QCOMPARE(q20::invoke(&Base::add, d, 1, 2),
             std::invoke(&Base::add, d, 1, 2));
    QCOMPARE(q20::invoke(&Base::get, up),
             std::invoke(&Base::get, up));
    QCOMPARE(q20::invoke(&Base::m, up),
             std::invoke(&Base::m, up));
    QCOMPARE(q20::invoke(&Base::m, std::ref(b)),
             std::invoke(&Base::m, std::ref(b)));
    QCOMPARE(q20::invoke(freeFn, 3, 4),
             std::invoke(freeFn, 3, 4));
    QCOMPARE(&q20::invoke(&Base::m, b), &b.m);
}

QTEST_APPLESS_MAIN(tst_q20_functional)
#include "tst_q20_functional.moc"
