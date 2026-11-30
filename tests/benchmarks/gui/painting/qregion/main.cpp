// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// This file contains benchmarks for QRegion functions.

#include <QDebug>
#include <qtest.h>

class tst_qregion : public QObject
{
    Q_OBJECT
private slots:
    void map_data();
    void map();

    void intersects_data();
    void intersects();

    void contains_data();
    void contains();
};


void tst_qregion::map_data()
{
    QTest::addColumn<QRegion>("region");

    {
        QRegion region(0, 0, 100, 100);
        QTest::newRow("single rect") << region;
    }
    {
        QRegion region;
        region = region.united(QRect(0, 0, 100, 100));
        region = region.united(QRect(120, 20, 100, 100));

        QTest::newRow("two rects") << region;
    }
    {
        QRegion region(0, 0, 100, 100, QRegion::Ellipse);
        QTest::newRow("ellipse") << region;
    }
}

void tst_qregion::map()
{
    QFETCH(QRegion, region);

    QTransform transform;
    transform.rotate(30);
    QBENCHMARK {
        transform.map(region);
    }
}

void tst_qregion::intersects_data()
{
    QTest::addColumn<QRegion>("region");
    QTest::addColumn<QRect>("rect");

    QRegion region(0, 0, 100, 100);
    QRegion complexRegion;
    complexRegion = complexRegion.united(QRect(0, 0, 100, 100));
    complexRegion = complexRegion.united(QRect(120, 20, 100, 100));

    {
        QRect rect(0, 0, 100, 100);
        QTest::newRow("same -- simple") << region << rect;
    }
    {
        QRect rect(10, 10, 10, 10);
        QTest::newRow("inside -- simple") << region << rect;
    }
    {
        QRect rect(110, 110, 10, 10);
        QTest::newRow("outside -- simple") << region << rect;
    }

    {
        QRect rect(0, 0, 100, 100);
        QTest::newRow("same -- complex") << complexRegion << rect;
    }
    {
        QRect rect(10, 10, 10, 10);
        QTest::newRow("inside -- complex") << complexRegion << rect;
    }
    {
        QRect rect(110, 110, 10, 10);
        QTest::newRow("outside -- complex") << complexRegion << rect;
    }
}

void tst_qregion::intersects()
{
    QFETCH(QRegion, region);
    QFETCH(QRect, rect);

    QBENCHMARK {
        region.intersects(rect);
    }
}

void tst_qregion::contains_data()
{
    QTest::addColumn<QRegion>("region");
    QTest::addColumn<QPoint>("point");

    // Scattered rects, same layout as in tst_qregion's banded brute-force test.
    const int sizes[] = {10, 50, 100, 500};
    for (int n : sizes) {
        QRegion region;
        for (int i = 0; i < n; ++i)
            region += QRect((i * 37) % 600, (i * 71) % 600, 30, 30);
        // Inside the extents but not in the region. A hit may be found before
        // the whole region has been scanned, which would hide the difference
        // between the linear scan and the band lookup; a miss has to be ruled
        // out over the whole region in both cases.
        const QRect extents = region.boundingRect();
        QPoint point = extents.center();
        for (int y = extents.top(); y <= extents.bottom(); ++y) {
            for (int x = extents.left(); x <= extents.right(); ++x) {
                if (!region.contains(QPoint(x, y))) {
                    point = QPoint(x, y);
                    break;
                }
            }
            if (!region.contains(point))
                break;
        }
        QTest::addRow("%d rects", n) << region << point;
    }
}

void tst_qregion::contains()
{
    QFETCH(const QRegion, region);
    QFETCH(const QPoint, point);

    QBENCHMARK {
        [[maybe_unused]] const auto r = region.contains(point);
    }
}

QTEST_MAIN(tst_qregion)

#include "main.moc"
