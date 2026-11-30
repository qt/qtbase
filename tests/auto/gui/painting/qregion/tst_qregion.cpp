// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only


#include <QTest>
#include <qregion.h>

#include <qbitmap.h>
#include <qpainter.h>
#include <qpainterpath.h>
#include <qpolygon.h>

#include <QtCore/qdebug.h>
#include <QtCore/qscopeguard.h>
#include <QtCore/qvarlengtharray.h>

#include <QtCore/q20algorithm.h>
#include <array>
#include <numeric>
#include <optional>

#ifdef Q_OS_WIN
#  include <qt_windows.h>
#endif

class tst_QRegion : public QObject
{
    Q_OBJECT

public:
    tst_QRegion();

private slots:
    void moveSemantics();
    void boundingRect();
    void rangeFor();
    void rects();
    void swap();
    void setRects();
    void ellipseRegion();
    void polygonRegion();
    void bitmapRegion();
    void intersected_data();
    void intersected();
    void emptyPolygonRegion_data();
    void emptyPolygonRegion();

    void intersects_region_data();
    void intersects_region();
    void intersects_rect_data();
    void intersects_rect();
    void contains_point();
    void rectsAreYxBanded_data();
    void rectsAreYxBanded();
    void contains_point_banded_data();
    void contains_point_banded();

    void operator_plus_data();
    void operator_plus();
    void operator_minus_data();
    void operator_minus();
    void operator_intersect_data();
    void operator_intersect();
    void operator_xor_data();
    void operator_xor();

    void rectCount_data();
    void rectCount();

    void isEmpty_data();
    void isEmpty();

    void regionFromPath();
    void scaleRegions_data();
    void scaleRegions();

#ifdef QT_BUILD_INTERNAL
    void regionToPath_data();
    void regionToPath();
#endif

#ifdef Q_OS_WIN
    void winConversion();
#endif
};

tst_QRegion::tst_QRegion()
{
}

void tst_QRegion::moveSemantics()
{
    const QRegion rect(QRect(0, 0, 100, 100));

    // move assignment
    {
        QRegion r1 = rect;
        QRegion r2;
        r2 = std::move(r1);
        QVERIFY(r1.isNull());
        QCOMPARE(r2, rect);
    }

    // move construction
    {
        QRegion r1 = rect;
        QRegion r2 = std::move(r1);
        QVERIFY(r1.isNull());
        QCOMPARE(r2, rect);
    }
}

void tst_QRegion::boundingRect()
{
    {
        QRect rect;
        QRegion region(rect);
        QCOMPARE(region.boundingRect(), rect);
    }
    {
        QRect rect(10, -20, 30, 40);
        QRegion region(rect);
        QCOMPARE(region.boundingRect(), rect);
    }
    {
        QRect rect(15,25,10,10);
        QRegion region(rect);
        QCOMPARE(region.boundingRect(), rect);
    }

}

void tst_QRegion::rangeFor()
{
    // compile-only test for range-for over QRegion, so really useless
    // content otherwise:
    QRect rect(10, -20, 30, 40);
    QRegion region(rect);
    int equal = 0;
    for (const QRect &r : region) // check this compiles
        equal += int(r == rect); // can't use QCOMPARE here b/c of the
                                 // MSVC 201272013 parse bug re:
                                 // do-while in range-for loops
    QCOMPARE(equal, 1);
}

void tst_QRegion::rects()
{
    {
        QRect rect;
        QRegion region(rect);
        QVERIFY(region.isEmpty());
        QCOMPARE(region.begin(), region.end());
        QVERIFY(region.rects().isEmpty());
    }
    {
        QRect rect(10, -20, 30, 40);
        QRegion region(rect);
        QCOMPARE(region.end(), region.begin() + 1);
        QCOMPARE(*region.begin(), rect);
        QCOMPARE(region.rects().size(), 1);
        QCOMPARE(region.rects()[0], rect);
    }
    {
        QRect r(QPoint(10, 10), QPoint(40, 40));
        QRegion region(r);
        QVERIFY(region.contains(QPoint(10,10)));
        QVERIFY(region.contains(QPoint(20,40)));
        QVERIFY(region.contains(QPoint(40,20)));
        QVERIFY(!region.contains(QPoint(20,41)));
        QVERIFY(!region.contains(QPoint(41,20)));
    }
    {
        QRect r(10, 10, 30, 30);
        QRegion region(r);
        QVERIFY(region.contains(QPoint(10,10)));
        QVERIFY(region.contains(QPoint(20,39)));
        QVERIFY(region.contains(QPoint(39,20)));
        QVERIFY(!region.contains(QPoint(20,40)));
        QVERIFY(!region.contains(QPoint(40,20)));
    }
}

void tst_QRegion::swap()
{
    QRegion r1(QRect(0, 0,10,10));
    QRegion r2(QRect(10,10,10,10));
    r1.swap(r2);
    QCOMPARE(*r1.begin(), QRect(10,10,10,10));
    QCOMPARE(*r2.begin(), QRect(0, 0,10,10));
}

void tst_QRegion::setRects()
{
    {
        QRegion region;
        region.setRects(0, 0);
        QVERIFY(region.isEmpty());
        QCOMPARE(region.begin(), region.end());
    }
    {
        QRegion region;
        QRect rect;
        region.setRects(&rect, 0);
        QVERIFY(region.isEmpty());
        QCOMPARE(region, QRegion());
        QCOMPARE(region.begin(), region.end());
        QVERIFY(!region.boundingRect().isValid());
        QVERIFY(region.rects().isEmpty());
    }
    {
        QRegion region;
        QRect rect;
        region.setRects(&rect, 1);
        QCOMPARE(region.begin(), region.end());
        QVERIFY(!region.boundingRect().isValid());
        QVERIFY(region.rects().isEmpty());
    }
    {
        QRegion region;
        QRect rect(10, -20, 30, 40);
        region.setRects(&rect, 1);
        QCOMPARE(region.end(), region.begin() + 1);
        QCOMPARE(region.rects().size(), 1);
        QCOMPARE(region.rects()[0], rect);
        QCOMPARE(*region.begin(), rect);
    }
}

void tst_QRegion::ellipseRegion()
{
    QRegion region(0, 0, 100, 100, QRegion::Ellipse);

    // These should not be inside the circe
    QVERIFY(!region.contains(QPoint(13, 13)));
    QVERIFY(!region.contains(QPoint(13, 86)));
    QVERIFY(!region.contains(QPoint(86, 13)));
    QVERIFY(!region.contains(QPoint(86, 86)));

    // These should be inside
    QVERIFY(region.contains(QPoint(16, 16)));
    QVERIFY(region.contains(QPoint(16, 83)));
    QVERIFY(region.contains(QPoint(83, 16)));
    QVERIFY(region.contains(QPoint(83, 83)));

    //     ..a..
    //   ..     ..
    //  .         .
    // .           .
    // b           c
    // .           .
    //  .         .
    //   ..     ..
    //     ..d..
    QVERIFY(region.contains(QPoint(50, 0)));   // Mid-top    (a)
    QVERIFY(region.contains(QPoint(0, 50)));   // Mid-left   (b)
    QVERIFY(region.contains(QPoint(99, 50)));  // Mid-right  (c)
    QVERIFY(region.contains(QPoint(50, 99)));  // Mid-bottom (d)

    QRect bounds = region.boundingRect();
    QCOMPARE(bounds.x(), 0);
    QCOMPARE(bounds.y(), 0);
    QCOMPARE(bounds.width(), 100);
    QCOMPARE(bounds.height(), 100);
}

void tst_QRegion::polygonRegion()
{
    QPolygon pa;
    {
        QRegion region (pa);
        QVERIFY(region.isEmpty());
    }
    {
        pa.setPoints(8, 10, 10, //  a____________b
                        40, 10, //  |            |
                        40, 20, //  |___      ___|
                        30, 20, //      |    |
                        30, 40, //      |    |
                        20, 40, //      |    |
                        20, 20, //      |____c
                        10, 20);

        QRegion region (pa);
        QVERIFY(!region.isEmpty());

        // These should not be inside the circle
        QVERIFY(!region.contains(QPoint( 9,  9)));
        QVERIFY(!region.contains(QPoint(30, 41)));
        QVERIFY(!region.contains(QPoint(41, 10)));
        QVERIFY(!region.contains(QPoint(31, 21)));

        // These should be inside
        QVERIFY(region.contains(QPoint(10, 10))); // Upper-left  (a)

    }
}

void tst_QRegion::emptyPolygonRegion_data()
{
    QTest::addColumn<QPolygon>("pa");
    QTest::addColumn<bool>("isEmpty");
    QTest::addColumn<int>("numRects");
    QTest::addColumn<QList<QRect>>("rects");

    QPolygon pa;

    QTest::newRow("no points") << pa << true << 0 << QList<QRect>();
    pa = QPolygon() << QPoint(10,10);
    QTest::newRow("one point") << pa << true << 0 << QList<QRect>();
    pa = QPolygon() << QPoint(10,10) << QPoint(10,20);
    QTest::newRow("two points, horizontal") << pa << true << 0 << QList<QRect>();

    pa = QPolygon() << QPoint(10,10) << QPoint(20,10);
    QTest::newRow("two points, vertical") << pa << true << 0 << QList<QRect>();

    pa = QPolygon() << QPoint(10,10) << QPoint(20,20);
    QTest::newRow("two points, diagonal") << pa << true << 0 << QList<QRect>();

    pa = QPolygon() << QPoint(10,10) << QPoint(15,15) << QPoint(10,15) << QPoint(10, 10) ;
    QList<QRect> v;
    v << QRect(10,11,1, 1) << QRect(10,12,2,1) << QRect(10,13,3,1) << QRect(10,14,4,1);
    QTest::newRow("triangle") << pa << false << 4 << v;

    v.clear();
    v << QRect(10,10,10,10);

    QTest::newRow("rectangle") << QPolygon(QRect(10,10,10,10))  << false << 1 << v;

}

void tst_QRegion::emptyPolygonRegion()
{
    QFETCH(QPolygon, pa);

    QRegion r(pa);
    QTEST(r.isEmpty(), "isEmpty");
    QTEST(int(std::distance(r.begin(), r.end())), "numRects");
    QList<QRect> rects{r.begin(), r.end()};
    QTEST(int(rects.size()), "numRects");
    QTEST(rects, "rects");
    const auto span = r.rects();
    rects.assign(span.begin(), span.end());
    QTEST(rects, "rects");
}


#if QT_CONFIG(imageformat_xpm)
static const char *circle_xpm[] = {
    "20 20 2 1",
    "  c #FFFFFF",
    ". c #000000",
    "       ......       ",
    "     ..........     ",
    "   ..............   ",
    "  ................  ",
    "  ................  ",
    " .................. ",
    " .................. ",
    "....................",
    "....................",
    "....................",
    "....................",
    "....................",
    "....................",
    " .................. ",
    " .................. ",
    "  ................  ",
    "  ................  ",
    "   ..............   ",
    "     ..........     ",
    "       ......       "
};
#endif

void tst_QRegion::bitmapRegion()
{
    QBitmap circle;
    {
        QRegion region(circle);
        QVERIFY(region.isEmpty());
    }
#if QT_CONFIG(imageformat_xpm)
    {
        circle = QBitmap::fromPixmap(QPixmap(circle_xpm));
        QRegion region(circle);

        //// These should not be inside the circe
        QVERIFY(!region.contains(QPoint(2,   2)));
        QVERIFY(!region.contains(QPoint(2,  17)));
        QVERIFY(!region.contains(QPoint(17,  2)));
        QVERIFY(!region.contains(QPoint(17, 17)));

        //// These should be inside
        QVERIFY(region.contains(QPoint(3,   3)));
        QVERIFY(region.contains(QPoint(3,  16)));
        QVERIFY(region.contains(QPoint(16,  3)));
        QVERIFY(region.contains(QPoint(16, 16)));

        QVERIFY(region.contains(QPoint(0, 10)));  // Mid-left
        QVERIFY(region.contains(QPoint(10, 0)));  // Mid-top
        QVERIFY(region.contains(QPoint(19, 10))); // Mid-right
        QVERIFY(region.contains(QPoint(10, 19))); // Mid-bottom
    }
#endif
}

void tst_QRegion::intersected_data()
{
    QTest::addColumn<QRegion>("r1");
    QTest::addColumn<QRegion>("r2");
    QTest::addColumn<bool>("intersects");
    // QTest::addColumn<QRegion>("intersected");

    QPolygon ps1(8);
    QPolygon ps2(8);
    ps1.putPoints(0,8, 20,20, 50,20, 50,100, 70,100, 70,20, 120,20, 120,200, 20, 200);
    ps2.putPoints(0,8, 100,150, 140,150, 140,160, 160,160, 160,150, 200,150, 200,180, 100,180);
    QTest::newRow("task30716") << QRegion(ps1) << QRegion(ps2) << true;
}

void tst_QRegion::intersected()
{
    QFETCH(QRegion, r1);
    QFETCH(QRegion, r2);
    QFETCH(bool, intersects);

    QRegion interReg = r1.intersected(r2);
    QVERIFY(interReg.isEmpty() != intersects);
    // Need a way to test the intersected QRegion is right
}

void tst_QRegion::intersects_region_data()
{
    QTest::addColumn<QRegion>("r1");
    QTest::addColumn<QRegion>("r2");
    QTest::addColumn<bool>("intersects");

    QTest::newRow("rect overlap rect") << QRegion(100, 100, 200, 200)
                                       << QRegion(200, 200, 200, 200)
                                       << true;

    QTest::newRow("rect not overlap rect") << QRegion(100, 100, 200, 200)
                                           << QRegion(400, 400, 200, 200)
                                           << false;

    QTest::newRow("ellipse overlap ellipse") << QRegion(100, 100, 200, 200, QRegion::Ellipse)
                                             << QRegion(200, 200, 200, 200, QRegion::Ellipse)
                                             << true;

    QTest::newRow("ellipse not overlap ellipse") << QRegion(100, 100, 200, 200, QRegion::Ellipse)
                                                 << QRegion(400, 400, 200, 200, QRegion::Ellipse)
                                                 << false;
}

void tst_QRegion::intersects_region()
{
    QFETCH(QRegion, r1);
    QFETCH(QRegion, r2);
    QFETCH(bool, intersects);
    QCOMPARE(r1.intersects(r2), intersects);
}


void tst_QRegion::intersects_rect_data()
{
    QTest::addColumn<QRegion>("region");
    QTest::addColumn<QRect>("rect");
    QTest::addColumn<bool>("intersects");

    QTest::newRow("rect overlap rect") << QRegion(100, 100, 200, 200)
                                       << QRect(200, 200, 200, 200)
                                       << true;

    QTest::newRow("rect not overlap rect") << QRegion(100, 100, 200, 200)
                                           << QRect(400, 400, 200, 200)
                                           << false;

    QTest::newRow("ellipse overlap rect") << QRegion(100, 100, 200, 200, QRegion::Ellipse)
                                          << QRect(200, 200, 200, 200)
                                          << true;

    QTest::newRow("ellipse not overlap rect") << QRegion(100, 100, 200, 200, QRegion::Ellipse)
                                              << QRect(400, 400, 200, 200)
                                              << false;
}

void tst_QRegion::intersects_rect()
{
    QFETCH(QRegion, region);
    QFETCH(QRect, rect);
    QFETCH(bool, intersects);
    QCOMPARE(region.intersects(rect), intersects);
}

void tst_QRegion::contains_point()
{
    QCOMPARE(QRegion().contains(QPoint(1,1)),false);
    QCOMPARE(QRegion(0,0,2,2).contains(QPoint(1,1)),true);
}

namespace {

// Adds one row per test point, for every insertion order of \a rects: QRegion
// normalizes the inserted rects into Y-X bands, which is the precondition that
// contains() relies on. The order of the indices, not the order of the rects,
// is permuted.
void addBandedRows(const char *name, QSpan<const QRect> rects,
                   QSpan<const QPoint> contained, QSpan<const QPoint> outside)
{
    QVarLengthArray<std::size_t> order(rects.size());
    std::iota(order.begin(), order.end(), std::size_t(0));

    int permutation = 0;
    do {
        QRegion region;
        for (std::size_t index : order)
            region += rects[index];

        for (const QPoint &point : contained) {
            QTest::addRow("%s permutation %d, contained (%d, %d)", name, permutation,
                          point.x(), point.y()) << region << point << true;
        }
        for (const QPoint &point : outside) {
            QTest::addRow("%s permutation %d, outside (%d, %d)", name, permutation,
                          point.x(), point.y()) << region << point << false;
        }
        ++permutation;
    } while (std::next_permutation(order.begin(), order.end()));
}

constexpr auto byTopThenLeft = [](const QRect &lhs, const QRect &rhs) {
    return lhs.y() != rhs.y() ? lhs.y() < rhs.y() : lhs.x() < rhs.x();
};

} // unnamed namespace

void tst_QRegion::rectsAreYxBanded_data()
{
    QTest::addColumn<QRegion>("region");
    QTest::addColumn<std::optional<int>>("rectCount");

    const auto addRow = [](const char *tag, const QRegion &region,
                           std::optional<int> rectCount = std::nullopt) {
        QTest::newRow(tag) << region << rectCount;
    };

    addRow("default-constructed", QRegion());
    addRow("empty rect", QRegion(0, 0, 0, 0));
    addRow("single 1x1 rect", QRegion(1, 1, 1, 1));
    addRow("single rect at negative coordinates", QRegion(-5, -7, 3, 4));
    addRow("single column", QRegion(0, 0, 1, 1000));
    addRow("single row", QRegion(0, 0, 1000, 1));

    // One band, two rects with a gap between them.
    QRegion oneBand;
    oneBand += QRect(0, 0, 10, 10);
    oneBand += QRect(30, 0, 10, 10);
    addRow("one band with a gap", oneBand, 2);

    // Rects that abut have to be merged into one.
    QRegion abutting;
    abutting += QRect(0, 0, 10, 10);
    abutting += QRect(10, 0, 10, 10);
    addRow("abutting rects are merged", abutting, 1);

    // The same rect added twice, and overlapping rects.
    QRegion overlapping;
    overlapping += QRect(0, 0, 10, 10);
    overlapping += QRect(0, 0, 10, 10);
    overlapping += QRect(5, 5, 10, 10);
    addRow("duplicate and overlapping rects", overlapping);

    // Several bands with gaps between them.
    QRegion bands;
    bands += QRect(0, 0, 10, 10);
    bands += QRect(20, 0, 10, 10);
    bands += QRect(0, 20, 10, 10);
    bands += QRect(20, 20, 10, 10);
    bands += QRect(10, 40, 10, 10);
    addRow("bands with gaps", bands);

    // Vertically adjacent bands: the first band's bottom() + 1 is the second
    // band's top(), and their x ranges differ.
    QRegion adjacent;
    adjacent += QRect(0, 0, 10, 10);
    adjacent += QRect(5, 10, 10, 10);
    addRow("adjacent bands", adjacent);

    // Transformations, including the TxScale path in QTransform::map(), which
    // uses setRects() internally.
    addRow("translated", bands.translated(-30, 17));
    addRow("rotated", QTransform().rotate(30).map(bands));
    addRow("scaled", QTransform::fromScale(3, 3).map(bands));
    addRow("scaled down", QTransform::fromScale(0.5, 0.5).map(bands));

    // setRects() takes the documented order for granted and does not sort.
    constexpr QRect sortedRects[] = {
        { 0,  0, 10, 10}, {20,  0, 10, 10},
        { 0, 20, 10, 10}, {20, 20, 10, 10},
        {10, 40, 10, 10},
    };
    static_assert(q20::is_sorted(std::begin(sortedRects), std::end(sortedRects),
                                 byTopThenLeft));
    QRegion viaSetRects;
    viaSetRects.setRects(sortedRects);
    addRow("setRects with sorted rects", viaSetRects, std::size(sortedRects));

    // Region operations.
    const QRegion left(QRect(0, 0, 100, 100));
    const QRegion right(QRect(50, 50, 100, 100));
    addRow("united", left | right);
    addRow("intersected", left & right);
    addRow("subtracted", left - right);
    addRow("xored", left ^ right);
    addRow("subtracted and united", left - right + QRect(10, 10, 5, 200));

    // Regions with many small rects.
    addRow("ellipse", QRegion(0, 0, 100, 100, QRegion::Ellipse));
    addRow("polygon", QRegion(QPolygon({{0, 0}, {100, 0}, {100, 100}, {50, 50}, {0, 100}})));

    // A larger deterministic set of overlapping rects, inserted in a fixed but
    // unsorted order.
    QRegion many;
    for (int i = 0; i < 500; ++i)
        many += QRect((i * 37) % 600, (i * 71) % 600, 30, 30);
    addRow("500 scattered rects", many);

    // Bands and gaps alternating, so that the band boundaries are covered.
    QRegion gaps;
    for (int y = 0; y < 100; y += 10)
        gaps += QRect(0, y, 5, 5);
    addRow("alternating bands and gaps", gaps);

    // Every insertion order has to give the same normalized representation.
    constexpr std::array<QRect, 5> unorderedRects = {{
        {20, 20, 10, 10}, {10, 40, 10, 10}, { 0,  0, 10, 10},
        {20,  0, 10, 10}, { 0, 20, 10, 10},
    }};
    std::array<std::size_t, unorderedRects.size()> order;
    std::iota(order.begin(), order.end(), std::size_t(0));
    int permutation = 0;
    do {
        QRegion region;
        for (std::size_t index : order)
            region += unorderedRects[index];
        QTest::addRow("permutation %d", permutation++) << region << std::optional<int>();
    } while (std::next_permutation(order.begin(), order.end()));
}

void tst_QRegion::rectsAreYxBanded()
{
    QFETCH(const QRegion, region);
    QFETCH(const std::optional<int>, rectCount);

    const QSpan<const QRect> rects = region.rects();
    for (qsizetype i = 1; i < rects.size(); ++i) {
        const QRect &prev = rects[i - 1];
        const QRect &rect = rects[i];

        auto printOnFailed = qScopeGuard([i] {
            qDebug("failed at rect index %lld", qlonglong(i));
        });
        QVERIFY(byTopThenLeft(prev, rect));
        if (prev.y() == rect.y()) {
            QCOMPARE(prev.height(), rect.height());
            QVERIFY(prev.right() + 1 != rect.left());
        }
        QVERIFY(!prev.intersects(rect));
        printOnFailed.dismiss();
    }

    if (rectCount)
        QCOMPARE(region.rectCount(), *rectCount);
}

void tst_QRegion::contains_point_banded_data()
{
    QTest::addColumn<QRegion>("region");
    QTest::addColumn<QPoint>("point");
    QTest::addColumn<bool>("contained");

    // y-x banded: 3 bands, gaps between
    // band0: y 0-9 : [0,10)x[0,10) [20,30)x[0,10)
    // band1: y 20-29: [0,10)x[20,30) [20,30)x[20,30)
    // band2: y 40-49: [10,20)x[40,50)
    constexpr std::array<QRect, 5> simpleRects = {{
        { 0,  0, 10, 10}, {20,  0, 10, 10},
        { 0, 20, 10, 10}, {20, 20, 10, 10},
        {10, 40, 10, 10},
    }};
    constexpr QPoint simpleContained[] = {
        { 5,  5}, {25,  5}, // first band
        { 5, 25},           // second band
        {15, 45},           // third band
        { 0,  0}, { 9,  9}, // rect borders are inclusive
        {19, 49},           // last row and column of the last band
        { 5, 20}, { 5, 29}, // top and bottom rows of the second band
        {10, 45}, {19, 45}, // third band does not start at extents.left()
    };
    constexpr QPoint simpleOutside[] = {
        { 15,  5},          // gap between rects in the same band
        {  5, 15},          // gap between bands
        { 15, 25},          // gap in the second band
        {  5, 45}, {25, 45}, // beside and right of the third band
        { 10,  5},          // just right of the first rect
        {  5, 10},          // just below the first band
        {  5, 19}, { 5, 30}, // rows in the gaps around the second band
        {  9, 45}, {20, 45}, // just left and right of the third band
        { 20, 49},          // just right of the last rect
        { 19, 50},          // just below the region
        {100, 100},         // outside the extents
    };

    // Vertically adjacent bands: the first band's bottom() + 1 is the second
    // band's top(). The x ranges differ, so the bands cannot be coalesced.
    constexpr std::array<QRect, 2> adjacentRects = {{
        { 0,  0, 10, 10},
        { 5, 10, 10, 10},
    }};
    constexpr QPoint adjacentContained[] = {
        { 0,  9}, { 5,  9}, // last row of the first band
        { 5, 10},           // first row of the second band
        {14, 19},           // last row and column of the second band
    };
    constexpr QPoint adjacentOutside[] = {
        { 0, 10}, // second band starts to the right of the first one
        {14,  9}, // the first band does not reach that far right
        {15, 19}, // just right of the second band
        { 0, 20}, // just past the region
    };

    // A single rect has extents == innerRect, which is checked before the
    // banded lookup.
    constexpr std::array<QRect, 1> singleRects = {{{10, 10, 100, 100}}};
    constexpr QPoint singleContained[] = {{10, 10}, {109, 109}};
    constexpr QPoint singleOutside[] = {{9, 10}, {110, 110}};

    addBandedRows("simple", simpleRects, simpleContained, simpleOutside);
    addBandedRows("adjacent", adjacentRects, adjacentContained, adjacentOutside);
    addBandedRows("single", singleRects, singleContained, singleOutside);
}

void tst_QRegion::contains_point_banded()
{
    QFETCH(const QRegion, region);
    QFETCH(const QPoint, point);
    QFETCH(const bool, contained);

    QCOMPARE(region.contains(point), contained);
}

void tst_QRegion::operator_plus_data()
{
    QTest::addColumn<QRegion>("r1");
    QTest::addColumn<QRegion>("r2");
    QTest::addColumn<QRegion>("expected");

    QTest::newRow("empty 0") << QRegion() << QRegion() << QRegion();
    QTest::newRow("empty 1") << QRegion() << QRegion(QRect(10, 10, 10, 10))
                             << QRegion(QRect(10, 10, 10, 10));
    QTest::newRow("empty 2") << QRegion(QRect(10, 10, 10, 10)) << QRegion()
                             << QRegion(QRect(10, 10, 10, 10));

    QRegion expected;
    QList<QRect> rects;
    rects << QRect(10, 10, 10, 10) << QRect(22, 10, 10, 10);
    expected.setRects(rects.constData(), rects.size());
    QTest::newRow("non overlapping") << QRegion(10, 10, 10, 10)
                                     << QRegion(22, 10, 10, 10)
                                     << expected;

    rects.clear();
    rects << QRect(50, 0, 50, 2);
    expected.setRects(rects.constData(), rects.size());
    QTest::newRow("adjacent y-rects") << QRegion(50, 0, 50, 1)
                                      << QRegion(50, 1, 50, 1)
                                      << expected;

    rects.clear();
    rects << QRect(50, 0, 2, 1);
    expected.setRects(rects.constData(), rects.size());
    QTest::newRow("adjacent x-rects") << QRegion(50, 0, 1, 1)
                                      << QRegion(51, 0, 1, 1)
                                      << expected;

    rects.clear();
    rects << QRect(10, 10, 10, 10) << QRect(10, 20, 5, 10);
    QRegion r1;
    r1.setRects(rects.constData(), rects.size());
    QTest::newRow("double merge") << r1 << QRegion(15, 20, 5, 10)
                                  << QRegion(10, 10, 10, 20);
    rects.clear();
    rects << QRect(15, 10, 5, 10) << QRect(10, 20, 10, 10);
    r1.setRects(rects.constData(), rects.size());
    QTest::newRow("double merge 2") << r1 << QRegion(10, 10, 5, 10)
                                    << QRegion(10, 10, 10, 20);
    QTest::newRow("overlapping x") << QRegion(10, 10, 10, 10)
                                   << QRegion(15, 10, 10, 10)
                                   << QRegion(10, 10, 15, 10);
    QTest::newRow("overlapping y") << QRegion(10, 10, 10, 10)
                                   << QRegion(10, 15, 10, 10)
                                   << QRegion(10, 10, 10, 15);
    rects.clear();
    rects << QRect(10, 10, 10, 10) << QRect(10, 20, 5, 10);
    r1.setRects(rects.constData(), rects.size());
    rects.clear();
    rects << QRect(15, 20, 5, 10) << QRect(10, 30, 10, 10);
    QRegion r2;
    r2.setRects(rects.constData(), rects.size());
    QTest::newRow("triple merge") << r1 << r2
                                  << QRegion(10, 10, 10, 30);

    rects.clear();
    rects << QRect(10, 10, 4, 10) << QRect(15, 10, 10, 10);
    r1.setRects(rects.constData(), rects.size());
    rects.clear();
    rects << QRect(15, 20, 10, 10);
    r2.setRects(rects.constData(), rects.size());
    rects.clear();
    rects << QRect(10, 10, 4, 10) << QRect(15, 10, 10, 10)
          << QRect(15, 20, 10, 10);
    expected.setRects(rects.constData(), rects.size());
    QTest::newRow("don't merge y") << r1 << r2 << expected;

    QTest::newRow("equal 1") << QRegion(10, 10, 10, 10)
                             << QRegion(10, 10, 10, 10)
                             << QRegion(10, 10, 10, 10);
    QTest::newRow("equal 2") << expected << expected << expected;
}

void tst_QRegion::operator_plus()
{
    QFETCH(QRegion, r1);
    QFETCH(QRegion, r2);
    QFETCH(QRegion, expected);

    if (r1 + r2 != expected) {
        qDebug() << "r1 + r2" << (r1 + r2);
        qDebug() << "expected" << expected;
    }
    QCOMPARE(r1 + r2, expected);
    if (r2.rectCount() == 1) {
        if (r1 + r2.boundingRect() != expected) {
            qDebug() << "r1 + QRect(r2)" << (r1 + r2.boundingRect());
            qDebug() << "expected" << expected;
        }
        QCOMPARE(r1 + r2.boundingRect(), expected);
    }

    if (r2 + r1 != expected) {
        qDebug() << "r2 + r1" << (r2 + r1);
        qDebug() << "expected" << expected;
    }
    QCOMPARE(r2 + r1, expected);
    if (r1.rectCount() == 1) {
        if (r1 + r2.boundingRect() != expected) {
            qDebug() << "r2 + QRect(r1)" << (r2 + r1.boundingRect());
            qDebug() << "expected" << expected;
        }
        QCOMPARE(r2 + r1.boundingRect(), expected);
    }

    QRegion result1 = r1;
    result1 += r2;
    if (result1 != expected) {
        qDebug() << "r1 += r2" << result1;
        qDebug() << "expected" << expected;
    }
    QCOMPARE(result1, expected);
    if (r2.rectCount() == 1) {
        result1 = r1;
        result1 += r2.boundingRect();
        if (result1 != expected) {
            qDebug() << "r1 += QRect(r2)" << result1;
            qDebug() << "expected" << expected;
        }
        QCOMPARE(result1, expected);
    }

    QRegion result2 = r2;
    result2 += r1;
    if (result2 != expected) {
        qDebug() << "r2 += r1" << result2;
        qDebug() << "expected" << expected;
    }
    QCOMPARE(result2, expected);
    if (r1.rectCount() == 1) {
        result2 = r2;
        result2 += r1.boundingRect();
        if (result2 != expected) {
            qDebug() << "r2 += QRect(r1)" << result2;
            qDebug() << "expected" << expected;
        }
        QCOMPARE(result2, expected);
    }
}

void tst_QRegion::operator_minus_data()
{
    QTest::addColumn<QRegion>("dest");
    QTest::addColumn<QRegion>("subtract");
    QTest::addColumn<QRegion>("expected");

    QTest::newRow("empty 0") << QRegion() << QRegion() << QRegion();
    QTest::newRow("empty 1") << QRegion() << QRegion(QRect(10, 10, 10, 10))
                             << QRegion();
    QTest::newRow("empty 2") << QRegion(QRect(10, 10, 10, 10)) << QRegion()
                             << QRegion(QRect(10, 10, 10, 10));

    QRegion dest;
    QList<QRect> rects;
    rects << QRect(10, 10, 10, 10) << QRect(22, 10, 10, 10);
    dest.setRects(rects.constData(), rects.size());
    QTest::newRow("simple 1") << dest
                              << QRegion(22, 10, 10, 10)
                              << QRegion(10, 10, 10, 10);
    QTest::newRow("simple 2") << dest
                              << QRegion(10, 10, 10, 10)
                              << QRegion(22, 10, 10, 10);

    rects.clear();
    rects << QRect(0, 0, 10, 10) << QRect(15, 0, 10, 10);
    dest.setRects(rects.constData(), rects.size());

    QRegion minus;
    rects.clear();
    rects << QRect(0, 0, 12, 12) << QRect(15, 0, 12, 12);
    minus.setRects(rects.constData(), rects.size());
    QTest::newRow("empty 3") << dest << minus << QRegion();
}

void tst_QRegion::operator_minus()
{
    QFETCH(QRegion, dest);
    QFETCH(QRegion, subtract);
    QFETCH(QRegion, expected);

    if (dest - subtract != expected) {
        qDebug() << "dest - subtract" << (dest - subtract);
        qDebug() << "expected" << expected;
    };
    QCOMPARE(dest - subtract, expected);

    dest -= subtract;

    if (dest != expected) {
        qDebug() << "dest" << dest;
        qDebug() << "expected" << expected;
    };
    QCOMPARE(dest, expected);
}

void tst_QRegion::operator_intersect_data()
{
    QTest::addColumn<QRegion>("r1");
    QTest::addColumn<QRegion>("r2");
    QTest::addColumn<QRegion>("expected");

    QTest::newRow("empty 0") << QRegion() << QRegion() << QRegion();
    QTest::newRow("empty 1") << QRegion() << QRegion(QRect(10, 10, 10, 10))
                             << QRegion();
    QTest::newRow("empty 2") << QRegion(QRect(10, 10, 10, 10)) << QRegion()
                             << QRegion();

    QRegion dest;
    QList<QRect> rects;
    rects << QRect(10, 10, 10, 10) << QRect(22, 10, 10, 10);
    dest.setRects(rects.constData(), rects.size());
    QTest::newRow("simple 1") << dest
                              << QRegion(22, 10, 10, 10)
                              << QRegion(22, 10, 10, 10);
    QTest::newRow("simple 2") << dest
                              << QRegion(10, 10, 10, 10)
                              << QRegion(10, 10, 10, 10);

    rects.clear();
    rects << QRect(10, 10, 10, 10) << QRect(10, 20, 15, 10);
    dest.setRects(rects.constData(), rects.size());
    QTest::newRow("merge 1") << dest
                             << QRegion(10, 10, 10, 20)
                             << QRegion(10, 10, 10, 20);

    rects.clear();
    rects << QRect(11, 11, 218, 117) << QRect(11, 128, 218, 27)
          << QRect(264, 128, 122, 27) << QRect(11, 155, 218, 43)
          << QRect(11, 198, 218, 27) << QRect(264, 198, 122, 27)
          << QRect(11, 225, 218, 221);
    dest.setRects(rects.constData(), rects.size());
    QTest::newRow("merge 2") << dest << QRegion(11, 11, 218, 458)
                             << QRegion(11, 11, 218, 435);

    rects.clear();
    rects << QRect(0, 0, 10, 10) << QRect(20, 0, 10, 10);
    dest.setRects(rects.constData(), rects.size());
    QTest::newRow("empty 3") << dest << QRegion(11, 0, 5, 5) << QRegion();

    QTest::newRow("extents check") << dest << QRegion(0, 0, 15, 15)
                                   << QRegion(0, 0, 10, 10);

    rects.clear();
    rects << QRect(10, 10, 10, 10) << QRect(10, 20, 10, 10)
          << QRect(30, 20, 10, 10) << QRect(10, 30, 10, 10);
    dest.setRects(rects.constData(), rects.size());
    rects.clear();
    rects << QRect(10, 10, 10, 10) << QRect(10, 20, 10, 10)
          << QRect(30, 20, 10, 10);
    QRegion expected;
    expected.setRects(rects.constData(), rects.size());
    QTest::newRow("dont merge") << dest << QRegion(0, 0, 100, 30)
                                << expected;
}

void tst_QRegion::operator_intersect()
{
    QFETCH(QRegion, r1);
    QFETCH(QRegion, r2);
    QFETCH(QRegion, expected);

    if ((r1 & r2) != expected) {
        qDebug() << "r1 & r2" << (r1 & r2);
        qDebug() << "expected" << expected;
    }
    QCOMPARE(r1 & r2, expected);

    if ((r2 & r1) != expected) {
        qDebug() << "r2 & r1" << (r2 & r1);
        qDebug() << "expected" << expected;
    }
    QCOMPARE(r2 & r1, expected);

    r1 &= r2;
    QCOMPARE(r1, expected);
}

void tst_QRegion::operator_xor_data()
{
    QTest::addColumn<QRegion>("dest");
    QTest::addColumn<QRegion>("arg");
    QTest::addColumn<QRegion>("expected");

    QTest::newRow("empty 0") << QRegion() << QRegion() << QRegion();
    QTest::newRow("empty 1") << QRegion() << QRegion(QRect(10, 10, 10, 10))
                             << QRegion(QRect(10, 10, 10, 10));
    QTest::newRow("empty 2") << QRegion(QRect(10, 10, 10, 10)) << QRegion()
                             << QRegion(QRect(10, 10, 10, 10));

    QRegion dest;
    QList<QRect> rects;
    rects << QRect(10, 10, 10, 10) << QRect(22, 10, 10, 10);
    dest.setRects(rects.constData(), rects.size());
    QTest::newRow("simple 1") << dest
                              << QRegion(22, 10, 10, 10)
                              << QRegion(10, 10, 10, 10);
    QTest::newRow("simple 2") << dest
                              << QRegion(10, 10, 10, 10)
                              << QRegion(22, 10, 10, 10);
    QTest::newRow("simple 3") << dest << dest << QRegion();
    QTest::newRow("simple 4") << QRegion(10, 10, 10, 10)
                              << QRegion(10, 10, 5, 10)
                              << QRegion(15, 10, 5, 10);
    QTest::newRow("simple 5") << QRegion(10, 10, 10, 10)
                              << QRegion(10, 10, 10, 5)
                              << QRegion(10, 15, 10, 5);

    const QRegion rgnA(0, 0, 100, 100);
    const QRegion rgnB(0, 0, 10, 10);

    QTest::newRow("simple 6") << rgnA
                              << rgnA - rgnB
                              << rgnB;

    QTest::newRow("simple 7") << rgnB
                              << rgnA
                              << rgnA - rgnB;
}

void tst_QRegion::operator_xor()
{
    QFETCH(QRegion, dest);
    QFETCH(QRegion, arg);
    QFETCH(QRegion, expected);

    QCOMPARE(dest ^ arg, expected);
    QCOMPARE(dest.xored(arg), expected);

    dest ^= arg;
    QCOMPARE(dest, expected);
}

void tst_QRegion::rectCount_data()
{
    QTest::addColumn<QRegion>("region");
    QTest::addColumn<int>("expected");

    QTest::newRow("empty") << QRegion() << 0;
    QTest::newRow("rect") << QRegion(10, 10, 10, 10) << 1;

    QRegion dest;
    QList<QRect> rects;
    rects << QRect(10, 10, 10, 10) << QRect(22, 10, 10, 10);
    dest.setRects(rects.constData(), rects.size());

    QTest::newRow("2 rects") << dest << rects.size();
}

void tst_QRegion::rectCount()
{
    QFETCH(QRegion, region);
    QFETCH(int, expected);

    QCOMPARE(region.rectCount(), expected);
}

void tst_QRegion::isEmpty_data()
{
    QTest::addColumn<QRegion>("region");

    QTest::newRow("QRegion") << QRegion();

    QList<QRect> rects;
    rects << QRect(0, 0, 10, 10) << QRect(15, 0, 10, 10);
    QRegion r1;
    r1.setRects(rects.constData(), rects.size());

    QRegion r2;
    rects.clear();
    rects << QRect(0, 0, 12, 12) << QRect(15, 0, 12, 12);
    r2.setRects(rects.constData(), rects.size());
    QTest::newRow("minus") << (r1 - r2);
}

void tst_QRegion::isEmpty()
{
    QFETCH(QRegion, region);

    QVERIFY(region.isEmpty());
    QCOMPARE(region.begin(), region.end());
    QCOMPARE(region, QRegion());
    QCOMPARE(region.rectCount(), 0);
    QCOMPARE(region.boundingRect(), QRect());
    QVERIFY(region.rects().isEmpty());
}

void tst_QRegion::regionFromPath()
{
    {
        QPainterPath path;
        path.addRect(0, 0, 10, 10);
        path.addRect(0, 100, 100, 1000);

        QRegion rgn(path.toFillPolygon().toPolygon());

        QCOMPARE(rgn.end(), rgn.begin() + 2);
        QCOMPARE(rgn.begin()[0], QRect(0, 0, 10, 10));
        QCOMPARE(rgn.begin()[1], QRect(0, 100, 100, 1000));

        QCOMPARE(rgn.rects().size(), 2);
        QCOMPARE(rgn.rects()[0], QRect(0, 0, 10, 10));
        QCOMPARE(rgn.rects()[1], QRect(0, 100, 100, 1000));

        QCOMPARE(rgn.boundingRect(), QRect(0, 0, 100, 1100));
    }

    {
        QPainterPath path;
        path.addRect(0, 0, 100, 100);
        path.addRect(10, 10, 80, 80);

        QRegion rgn(path.toFillPolygon().toPolygon());

        QCOMPARE(rgn.end(), rgn.begin() + 4);
        QCOMPARE(rgn.begin()[0], QRect(0, 0, 100, 10));
        QCOMPARE(rgn.begin()[1], QRect(0, 10, 10, 80));
        QCOMPARE(rgn.begin()[2], QRect(90, 10, 10, 80));
        QCOMPARE(rgn.begin()[3], QRect(0, 90, 100, 10));

        QCOMPARE(rgn.rects().size(), 4);
        QCOMPARE(rgn.rects()[0], QRect(0, 0, 100, 10));
        QCOMPARE(rgn.rects()[1], QRect(0, 10, 10, 80));
        QCOMPARE(rgn.rects()[2], QRect(90, 10, 10, 80));
        QCOMPARE(rgn.rects()[3], QRect(0, 90, 100, 10));

        QCOMPARE(rgn.boundingRect(), QRect(0, 0, 100, 100));
    }
}

void tst_QRegion::scaleRegions_data()
{
    QTest::addColumn<qreal>("scale");
    QTest::addColumn<QList<QRect>>("inputRects");
    QTest::addColumn<QList<QRect>>("expectedRects");

    QTest::newRow("1.0 single") << 1.0 << QList<QRect> { QRect(10, 10, 20, 20) }
                                << QList<QRect> { QRect(10, 10, 20, 20) };
    QTest::newRow("1.0 multi") << 1.0
                               << QList<QRect> { QRect(10, 10, 20, 20), QRect(40, 10, 20, 20) }
                               << QList<QRect> { QRect(10, 10, 20, 20), QRect(40, 10, 20, 20) };
    QTest::newRow("2.0 single") << 2.0 << QList<QRect> { QRect(10, 10, 20, 20) }
                                << QList<QRect> { QRect(20, 20, 40, 40) };
    QTest::newRow("2.0 multi") << 2.0
                               << QList<QRect> { QRect(10, 10, 20, 20), QRect(40, 10, 20, 20) }
                               << QList<QRect> { QRect(20, 20, 40, 40), QRect(80, 20, 40, 40) };
    QTest::newRow("-1.0 single") << -1.0 << QList<QRect> { QRect(10, 10, 20, 20) }
                                 << QList<QRect> { QRect(-30, -30, 20, 20) };
    QTest::newRow("-1.0 multi") << -1.0
                                << QList<QRect> { QRect(10, 10, 20, 20), QRect(40, 10, 20, 20) }
                                << QList<QRect> { QRect(-60, -30, 20, 20),
                                                  QRect(-30, -30, 20, 20) };
    QTest::newRow("-2.0 single") << -2.0 << QList<QRect> { QRect(10, 10, 20, 20) }
                                 << QList<QRect> { QRect(-60, -60, 40, 40) };
    QTest::newRow("-2.0 multi") << -2.0
                                << QList<QRect> { QRect(10, 10, 20, 20), QRect(40, 10, 20, 20) }
                                << QList<QRect> { QRect(-120, -60, 40, 40),
                                                  QRect(-60, -60, 40, 40) };
}

void tst_QRegion::scaleRegions()
{
    QFETCH(qreal, scale);
    QFETCH(QList<QRect>, inputRects);
    QFETCH(QList<QRect>, expectedRects);

    QRegion region;
    region.setRects(inputRects.constData(), inputRects.size());

    QRegion expected(expectedRects.first());
    expected.setRects(expectedRects.constData(), expectedRects.size());

    QTransform t;
    t.scale(scale, scale);

    auto result = t.map(region);

    QCOMPARE(result.rectCount(), expectedRects.size());
    QCOMPARE(result, expected);
}

Q_DECLARE_METATYPE(QPainterPath)

#ifdef QT_BUILD_INTERNAL
void tst_QRegion::regionToPath_data()
{
    QTest::addColumn<QPainterPath>("path");
    {
        QPainterPath path;
        path.addRect(QRect(0, 0, 10, 10));

        QTest::newRow("Rectangle") << path;
    }

    {
        QPainterPath path;
        path.addRect(QRect(0, 0, 10, 10));
        path.addRect(QRect(20, 0, 10, 10));

        QTest::newRow("Two rects") << path;
    }

    {
        QPainterPath path;
        path.addEllipse(QRect(0, 0, 10, 10));

        QTest::newRow("Ellipse") << path;
    }

    {
        QPainterPath path;
        path.addRect(QRect(0, 0, 3, 8));
        path.addRect(QRect(6, 0, 3, 8));
        path.addRect(QRect(3, 3, 3, 2));
        path.addRect(QRect(12, 3, 3, 2));

        QTest::newRow("H-dot") << path;
    }

    {
        QPainterPath path;
        for (int y = 0; y <= 10; ++y) {
            for (int x = 0; x <= 10; ++x) {
                if (!(y & 1) || ((x ^ y) & 1))
                    path.addRect(QRect(x, y, 1, 1));
            }
        }

        QTest::newRow("Grid") << path;
    }
}
#endif

#ifdef QT_BUILD_INTERNAL
QT_BEGIN_NAMESPACE
extern QPainterPath qt_regionToPath(const QRegion &region);
QT_END_NAMESPACE
#endif

#ifdef QT_BUILD_INTERNAL
void tst_QRegion::regionToPath()
{

    QFETCH(QPainterPath, path);

    for (int i = 0; i < 360; i += 10) {

        QTransform transform;
        transform.scale(5, 5);
        transform.rotate(i);

        QPainterPath mapped = transform.map(path);
        QRegion region(mapped.toFillPolygon().toPolygon());

        QPainterPath a;
        a.addRegion(region);

        QPainterPath b = qt_regionToPath(region);

        QRect r = a.boundingRect().toAlignedRect();
        QImage ia(r.size(), QImage::Format_RGB32);
        ia.fill(0xffffffff);
        QImage ib = ia;

        QPainter p(&ia);
        p.translate(-r.x(), -r.y());
        p.fillPath(a, Qt::red);
        p.end();
        p.begin(&ib);
        p.translate(-r.x(), -r.y());
        p.fillPath(b, Qt::red);
        p.end();

        QCOMPARE(ia, ib);
        QCOMPARE(a.boundingRect(), b.boundingRect());
    }
}
#endif // QT_BUILD_INTERNAL

#ifdef Q_OS_WIN
void tst_QRegion::winConversion()
{
    const QList<QRect> rects{QRect(10, 10, 10, 10), QRect(10, 20, 10, 10),
                             QRect(30, 20, 10, 10), QRect(10, 30, 10, 10)};
    QRegion region;
    region.setRects(rects.constData(), rects.size());
    auto hrgn = region.toHRGN();
    QVERIFY(hrgn);
    QRegion convertedBack = QRegion::fromHRGN(hrgn);
    QCOMPARE(region, convertedBack);
}
#endif // Q_OS_WIN

QTEST_MAIN(tst_QRegion)
#include "tst_qregion.moc"
