// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

// Include this first: GCC 8 otherwise confuses QRangeModelDetails::adl_begin()
// with QSpanPrivate::adl_begin() from qspan.h, which cannot be called with a
// std::reference_wrapper.
#include <QtCore/qrangemodeladapter.h>

#include <QTest>

#include <QtCore/qelapsedtimer.h>
#include <QtCore/qlist.h>

#include <algorithm>
#include <list>
#include <vector>

class tst_bench_QRangeModelAdapter : public QObject
{
    Q_OBJECT

public:
    // Which rows the predicate matches. The number of contiguous blocks of
    // matching rows is what makes the difference for removeIf(), as each
    // block gets removed separately.
    enum class Pattern {
        None,           // no row, measures the evaluation of the predicate
        All,            // every row, one block
        FirstHalf,      // one block, with all remaining rows following it
        Sparse,         // every 100th row, size / 100 blocks of one row
        Alternating,    // every second row, size / 2 blocks of one row
    };
    Q_ENUM(Pattern)

private slots:
    void removeIf_QList_data() { removeIf_data(); }
    void removeIf_QList() { removeIf<QList<int>>(); }
    void removeIf_stdVector_data() { removeIf_data(); }
    void removeIf_stdVector() { removeIf<std::vector<int>>(); }
    void removeIf_stdList_data() { removeIf_data(); }
    void removeIf_stdList() { removeIf<std::list<int>>(); }

private:
    void removeIf_data();
    template <typename Range> void removeIf();
};

void tst_bench_QRangeModelAdapter::removeIf_data()
{
    QTest::addColumn<Pattern>("pattern");
    QTest::addColumn<int>("size");

    const auto patterns = QMetaEnum::fromType<Pattern>();
    for (int i = 0; i < patterns.keyCount(); ++i) {
        for (int size : {1000, 10000})
            QTest::addRow("%s:%d", patterns.key(i), size) << Pattern(patterns.value(i)) << size;
    }
}

template <typename Range>
void tst_bench_QRangeModelAdapter::removeIf()
{
    QFETCH(const Pattern, pattern);
    QFETCH(const int, size);

    Range pristine;
    for (int i = 0; i < size; ++i)
        pristine.push_back(i);

    const auto matches = [pattern, size](int value) {
        switch (pattern) {
        case Pattern::None:
            return false;
        case Pattern::All:
            return true;
        case Pattern::FirstHalf:
            return value < size / 2;
        case Pattern::Sparse:
            return value % 100 == 0;
        case Pattern::Alternating:
            return value % 2 == 0;
        }
        Q_UNREACHABLE_RETURN(false);
    };
    const auto expected = std::count_if(pristine.begin(), pristine.end(), matches);

    // removeIf() modifies the range, so every iteration needs a new range and
    // adapter. Time only the call, which QBENCHMARK cannot do.
    constexpr qint64 minimumNSecs = 100'000'000;
    constexpr int maximumIterations = 10'000;
    qint64 nsecs = 0;
    int iterations = 0;
    do {
        Range data = pristine;
        QRangeModelAdapter adapter(std::ref(data));

        QElapsedTimer timer;
        timer.start();
        const auto removed = adapter.removeIf(matches);
        nsecs += timer.nsecsElapsed();
        ++iterations;

        QCOMPARE(removed, expected);
        QCOMPARE(std::count_if(data.begin(), data.end(), matches), 0);
    } while (nsecs < minimumNSecs && iterations < maximumIterations);

    QTest::setBenchmarkResult(qreal(nsecs) / iterations, QTest::WalltimeNanoseconds);
}

QTEST_MAIN(tst_bench_QRangeModelAdapter)
#include "tst_bench_qrangemodeladapter.moc"
