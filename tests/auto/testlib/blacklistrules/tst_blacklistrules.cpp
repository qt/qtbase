// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QtTest/qtest.h>
#include <QtTest/private/qtestblacklist_p.h>

class tst_BlacklistRules : public QObject
{
    Q_OBJECT

private slots:
    void negatedCondition();
    void conditionThatDoesNotMatch();
    void functionListedInTwoSections();
    void dataTag();
    void globalDataTag();
    void globalAndLocalDataTag();
    void conditionCombinations();
    void trailingComments();
};

void tst_BlacklistRules::negatedCondition()
{
    QVERIFY(QTestPrivate::checkBlackLists("negated", nullptr));
    QVERIFY(!QTestPrivate::checkBlackLists("negatedNotMatching", nullptr));
}

void tst_BlacklistRules::conditionThatDoesNotMatch()
{
    QVERIFY(!QTestPrivate::checkBlackLists("notMatching", nullptr));
    QVERIFY(!QTestPrivate::checkBlackLists("notListed", nullptr));
}

void tst_BlacklistRules::functionListedInTwoSections()
{
    QVERIFY(QTestPrivate::checkBlackLists("listedTwice", nullptr));
}

void tst_BlacklistRules::dataTag()
{
    QVERIFY(QTestPrivate::checkBlackLists("withData", "row"));
    QVERIFY(!QTestPrivate::checkBlackLists("withData", "otherRow"));
    QVERIFY(!QTestPrivate::checkBlackLists("withData", nullptr));
    QVERIFY(QTestPrivate::checkBlackLists("withData", "row", "otherGlobal"));
    QVERIFY(!QTestPrivate::checkBlackLists("withData", "otherRow", "otherGlobal"));
}

void tst_BlacklistRules::globalDataTag()
{
    QVERIFY(QTestPrivate::checkBlackLists("withGlobal", nullptr, "global"));
    QVERIFY(QTestPrivate::checkBlackLists("withGlobal", "row", "global"));
    QVERIFY(!QTestPrivate::checkBlackLists("withGlobal", nullptr, "otherGlobal"));
    QVERIFY(!QTestPrivate::checkBlackLists("withGlobal", "row", "otherGlobal"));
    QVERIFY(!QTestPrivate::checkBlackLists("withGlobal", nullptr));
}

void tst_BlacklistRules::globalAndLocalDataTag()
{
    QVERIFY(QTestPrivate::checkBlackLists("withGlobalAndData", "row", "global"));
    QVERIFY(!QTestPrivate::checkBlackLists("withGlobalAndData", "otherRow", "global"));
    QVERIFY(!QTestPrivate::checkBlackLists("withGlobalAndData", "row", nullptr));
    QVERIFY(!QTestPrivate::checkBlackLists("withGlobalAndData", nullptr, "global"));
    QVERIFY(!QTestPrivate::checkBlackLists("withGlobalAndData", "row", "otherGlobal"));
}

void tst_BlacklistRules::conditionCombinations()
{
    QVERIFY(!QTestPrivate::checkBlackLists("andNotMatching", nullptr));
    QVERIFY(QTestPrivate::checkBlackLists("andMatching", nullptr));
    QVERIFY(QTestPrivate::checkBlackLists("orInSection", nullptr));
}

void tst_BlacklistRules::trailingComments()
{
    QVERIFY(QTestPrivate::checkBlackLists("withComment", nullptr));
}

QTEST_APPLESS_MAIN(tst_BlacklistRules)
#include "tst_blacklistrules.moc"
