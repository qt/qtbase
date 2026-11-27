// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#undef QTEST_THROW_ON_FAIL

#include <QtTest/qtest.h>

class tst_BlacklistedGlobal : public QObject
{
    Q_OBJECT

private slots:
    void pass();
    void fail();
};

void tst_BlacklistedGlobal::pass()
{
    QVERIFY(true);
}

void tst_BlacklistedGlobal::fail()
{
    QFAIL("This failure is blacklisted");
}

QTEST_MAIN(tst_BlacklistedGlobal)
#include "tst_blacklistedglobal.moc"
