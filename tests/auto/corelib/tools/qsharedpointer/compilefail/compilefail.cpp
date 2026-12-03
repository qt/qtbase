// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

// Each CASE_* define selects a snippet that must not compile. Without any define, the file must
// compile. Each snippet is the single line after its CASE_* check, because RunCMakeTest.cmake
// expects the compiler output to refer to that line.

#define QT_SHAREDPOINTER_TRACK_POINTERS
#include <QtCore/qcoreapplication.h>
#include <QtCore/qsharedpointer.h>

struct Data
{
    int i;
};
struct DerivedData : public Data
{
    int j;
};
class ForwardDeclared;

void incompatibleCustomDeleter(int *);
struct IncompatibleCustomDeleter
{
    void operator()(int *);
};

void test()
{
    QSharedPointer<Data> baseptr;
    QSharedPointer<DerivedData> ptr;
    QSharedPointer<const Data> constptr;
    QSharedPointer<const QObject> constobjptr;
    QSharedPointer<int> intptr;
    Q_UNUSED(baseptr);
    Q_UNUSED(ptr);
    Q_UNUSED(constptr);
    Q_UNUSED(constobjptr);
    Q_UNUSED(intptr);

#if defined(CASE_void)
    QSharedPointer<void> voidptr;
#elif defined(CASE_create_forward_declared)
    QSharedPointer<ForwardDeclared>::create();
#elif defined(CASE_const_dropping_static_cast)
    qSharedPointerStaticCast<DerivedData>(constptr);
#elif defined(CASE_const_dropping_dynamic_cast)
    qSharedPointerDynamicCast<DerivedData>(constptr);
#elif defined(CASE_const_dropping_object_cast)
    qSharedPointerObjectCast<QCoreApplication>(constobjptr);
#elif defined(CASE_const_dropping_qobject_cast)
    qobject_cast<QCoreApplication *>(constobjptr);
#elif defined(CASE_compare_unrelated)
    [[maybe_unused]] bool equal = intptr == baseptr;
#elif defined(CASE_invalid_static_cast)
    qSharedPointerStaticCast<int>(baseptr);
#elif defined(CASE_invalid_dynamic_cast)
    qSharedPointerDynamicCast<int>(baseptr);
#elif defined(CASE_invalid_const_cast)
    qSharedPointerConstCast<int>(baseptr);
#elif defined(CASE_invalid_object_cast)
    qSharedPointerObjectCast<int>(baseptr);
#elif defined(CASE_incompatible_deleter_function)
    QSharedPointer<Data> p(new Data, incompatibleCustomDeleter);
#elif defined(CASE_incompatible_deleter_functor)
    QSharedPointer<Data> p(new Data, IncompatibleCustomDeleter());
#elif defined(CASE_incompatible_deleter_lambda)
    QSharedPointer<Data> p(new Data, [](int *) {});
#endif
}
