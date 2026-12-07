// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#define Q_ASSERT(cond) ((cond) ? static_cast<void>(0) : qCritical(#cond))
#define Q_ASSERT_X(cond, x, msg) ((cond) ? static_cast<void>(0) \
                                         : qCritical("%s: %s returned false - %s", x, #cond, msg))

#include "tst_qrangemodeladapter.h"

#include <QtTest/qtest.h>
#include <QtTest/qsignalspy.h>
#include <QtCore/qpointer.h>
#include <QtCore/qrangemodeladapter.h>
#include <QtCore/qregularexpression.h>

#include <numeric>

using namespace Qt::StringLiterals;

void tst_QRangeModelAdapter::expectInvalidIndex(int count)
{
#ifndef QT_NO_DEBUG
    static QRegularExpression invalidIndex{".* - Index at .* is invalid"};

    for (int i = 0; i < count; ++i) // at and DataRef accesses when testing out-of-bounds
        QTest::ignoreMessage(QtCriticalMsg, invalidIndex);
#else
    Q_UNUSED(count);
#endif
}

void tst_QRangeModelAdapter::init()
{
    m_data.reset(new Data);
}

void tst_QRangeModelAdapter::cleanup()
{
    m_data.reset();
}

void tst_QRangeModelAdapter::construct()
{
    std::vector<int> data = { 1, 2, 3 };
    {
        QRangeModelAdapter<const std::vector<int>> const_adapter(data);
        QCOMPARE(const_adapter[0], data[0]); // unchanged, we operate on a local copy
    }

    {
        QRangeModelAdapter<std::vector<int>> adapter(std::as_const(data));
        adapter[0] = 0; // we can assign, but operate on a copy of data
        QCOMPARE(adapter[0], 0);
        QCOMPARE(data[0], 1); // unchanged
    }

    {
        std::initializer_list<int> list = { 1, 2, 3, 4 };
        QRangeModelAdapter<std::vector<int>> adapter(list);
    }
}


void tst_QRangeModelAdapter::modelLifetime()
{
    std::vector<int> data;
    QPointer<QRangeModel> model;
    QPointer<QRangeModel> model2;

    {
        QRangeModelAdapter adapter(&data);
        model = adapter.model();
        QVERIFY(model);
    }
    QVERIFY(!model);

    {
        auto adapter = QRangeModelAdapter(&data);
        model = adapter.model();
        QVERIFY(model);

        {
            auto adapterCopy = adapter;
            QVERIFY(model);
            QCOMPARE(adapterCopy.model(), adapter.model());

            {
                std::vector<int> data2;
                adapterCopy = QRangeModelAdapter(&data2);
                model2 = adapterCopy.model();
                QVERIFY(model2);
                QCOMPARE_NE(adapterCopy.model(), adapter.model());
            }
            QVERIFY(model2);
        }
        QVERIFY(!model2);
        QVERIFY(model);

        auto movedToAdapter = std::move(adapter);
        QVERIFY(!adapter.model());
        QVERIFY(movedToAdapter.model());
        QVERIFY(model);
    }
    QVERIFY(!model);
}

void tst_QRangeModelAdapter::valueBehavior()
{
    QRangeModelAdapter adapter(QList<int>{});
    // make sure we don't construct from range, but make a copy
    QRangeModelAdapter adapter2(adapter);
    static_assert(std::is_same_v<decltype(adapter), decltype(adapter2)>);
    QCOMPARE(adapter.model(), adapter2.model());
    auto copy = adapter;
    static_assert(std::is_same_v<decltype(adapter), decltype(copy)>);
    QCOMPARE(adapter, copy);
    QCOMPARE(copy.model(), adapter.model());
    auto movedTo = std::move(adapter);
    QCOMPARE(movedTo, copy);
    QCOMPARE_NE(movedTo, adapter);
    QVERIFY(!adapter.model());
}

void tst_QRangeModelAdapter::modelReset()
{
    {
        QRangeModelAdapter adapter(std::vector<int>{});
        QSignalSpy modelAboutToBeResetSpy(adapter.model(), &QAbstractItemModel::modelAboutToBeReset);
        QSignalSpy modelResetSpy(adapter.model(), &QAbstractItemModel::modelReset);

        QCOMPARE(adapter.range(), std::vector<int>());

        adapter.assign(std::vector<int>{1, 2, 3, 4, 5});
        QCOMPARE(modelAboutToBeResetSpy.count(), 1);
        QCOMPARE(modelResetSpy.count(), 1);

        QCOMPARE(adapter.rowCount(), 5);
        QCOMPARE(adapter[0], 1);

        adapter.assign({3, 2, 1});
        QCOMPARE(modelAboutToBeResetSpy.count(), 2);
        QCOMPARE(modelResetSpy.count(), 2);
        QCOMPARE(adapter.rowCount(), 3);
        QCOMPARE(adapter[0], 3);

        QCOMPARE(adapter, (std::vector<int>{3, 2, 1}));
        modelAboutToBeResetSpy.clear();
        modelResetSpy.clear();

        std::vector<int> modifiedData = adapter.range();

        adapter.assign(modifiedData.begin(), modifiedData.end());
        QCOMPARE(modelResetSpy.count(), 1);
        adapter.assign(std::vector<int>{3, 2, 1});
        QCOMPARE(modelResetSpy.count(), 2);
        std::vector<short> shorts = {10, 11, 12};
        adapter.assign(shorts.begin(), shorts.end());
        QCOMPARE(modelResetSpy.count(), 3);
    }

    {
        Object *object = new Object;
        QPointer<Object> watcher = object;

        QRangeModelAdapter adapter(QList<Object *>{object});
        adapter = {};
        QVERIFY(!watcher);
    }

    {
        QRangeModelAdapter adapter(createValueTree());
        adapter.at(0) = tree_row{};
        QCOMPARE(std::as_const(adapter).at(0, 0), "");
        QCOMPARE(std::as_const(adapter).at(0, 1), "");
        adapter.assign(createValueTree());
        QCOMPARE(std::as_const(adapter).at(0, 0), "1");
        QCOMPARE(std::as_const(adapter).at(0, 1), "one");
    }

    {
        QStringList list;
        QRangeModelAdapter adapter(list);
        auto setList = [](const QStringList &) {};
        setList(adapter.range());
        QVariant var = list;
    }
}

void tst_QRangeModelAdapter::assignCopies()
{
    {
        std::vector<int> data = {1, 2, 3};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy resetSpy(adapter.model(), &QAbstractItemModel::modelReset);

        adapter.assign(5, 7);
        QCOMPARE(data, (std::vector<int>{7, 7, 7, 7, 7}));
        QCOMPARE(adapter.size(), 5);
        QCOMPARE(resetSpy.size(), 1);

        adapter.assign(0, 7);
        QVERIFY(adapter.empty());
        QCOMPARE(resetSpy.size(), 2);

        // a count that is not an int doesn't select the iterator overload
        adapter.assign(data.size() + 2, 9);
        QCOMPARE(data, (std::vector<int>{9, 9}));
        adapter.assign(qsizetype(1), 8);
        QCOMPARE(data, (std::vector<int>{8}));
    }

    {
        QList<QString> data = {u"a"_s};
        QRangeModelAdapter adapter(&data);
        adapter.assign(2, u"x"_s);
        QCOMPARE(data, (QList<QString>{u"x"_s, u"x"_s}));
    }

    { // table
        std::list<std::vector<double>> data = {{1.0, 2.0}};
        QRangeModelAdapter adapter(&data);
        adapter.assign(3, {0.0, 0.5});
        QCOMPARE(adapter.size(), 3);
        QCOMPARE(adapter.columnCount(), 2);
        QCOMPARE(data.back(), (std::vector<double>{0.0, 0.5}));
    }

    { // the range can insert and erase, but has no assign(count, value)
        struct VectorWithoutAssignCount : std::vector<int>
        {
            using std::vector<int>::vector;
            void assign(size_type, const int &) = delete;
        };
        static_assert(!QRangeModelDetails::has_assign_count<VectorWithoutAssignCount>::value);

        VectorWithoutAssignCount data = {1, 2, 3};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy resetSpy(adapter.model(), &QAbstractItemModel::modelReset);
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        adapter.assign(5, 7);
        QCOMPARE(data, (VectorWithoutAssignCount{7, 7, 7, 7, 7}));
        QCOMPARE(adapter.size(), 5);
        QCOMPARE(resetSpy.size(), 1);

        adapter.assign(2, 9);
        QCOMPARE(data, (VectorWithoutAssignCount{9, 9}));
        QCOMPARE(adapter.size(), 2);

        adapter.assign(0, 7);
        QVERIFY(adapter.empty());
        QCOMPARE(resetSpy.size(), 3);
        QVERIFY(removedSpy.isEmpty());
        QVERIFY(insertedSpy.isEmpty());
    }
}

void tst_QRangeModelAdapter::listIterate()
{
    {
        std::vector<int> data = {0, 1, 2, 3, 4};
        QRangeModelAdapter adapter(std::ref(data));

        QCOMPARE(adapter.end() - adapter.begin(), 5);
        QCOMPARE(adapter.end() - adapter.end(), 0);
        QCOMPARE(adapter.begin() - adapter.end(), -5);

        // test special handling of moving back from end()
        auto end = adapter.end();
        QCOMPARE(*(--end), 4);
        end = adapter.end();
        QCOMPARE(end--, adapter.end());
        QCOMPARE(*end, 4);
        end = adapter.end();
        end -= 2;
        QCOMPARE(*end, 3);
        QCOMPARE(*(adapter.end() - 1), 4);

        std::vector<int> values;
        for (const auto &d : std::as_const(adapter))
            values.push_back(d);
        QCOMPARE(values, data);

        for (auto d : adapter)
            d = d + 1;
        QCOMPARE(data, (std::vector{1, 2, 3, 4, 5}));
    }
}

void tst_QRangeModelAdapter::listAccess()
{
    {
        std::vector<int> data = {0, 1, 2, 3, 4};
        const int size = int(data.size());

        {
            QRangeModelAdapter adapter(data);
            QCOMPARE(adapter.at(1), 1);
            QCOMPARE(adapter.data(1).metaType(), QMetaType::fromType<int>());
            QCOMPARE(adapter.data(1), 1);
            QCOMPARE(adapter[1], 1);
            QCOMPARE(adapter.at(4), 4);
            QCOMPARE(adapter.data(4), 4);
            // swapping data references is not possible, copy the values
            static_assert(!std::is_swappable_v<decltype(adapter[0])>);
            const int first = adapter[0];
            adapter[0] = adapter[4];
            adapter[4] = first;
            QCOMPARE(adapter.data(4), 0);
            QCOMPARE(adapter.data(0), 4);
            QVERIFY(adapter.setData(0, QVariant(0)));
            QVERIFY(adapter.setData(4, QVariant(4)));
            expectInvalidIndex(3);  // out-of-bounds access of vector and DataRef
            QCOMPARE(adapter.at(size), 0);
        }
        {
            QRangeModelAdapter adapter(std::as_const(data));
            QCOMPARE(adapter.at(1), 1);
            QCOMPARE(adapter.data(1), 1);
            QCOMPARE(adapter[1], 1);
            QCOMPARE(adapter.at(4), 4);
            expectInvalidIndex(1);  // out-of-bounds access of vector
            QCOMPARE(adapter.at(size), 0);
        }
        {
            const QRangeModelAdapter adapter(data);
            QCOMPARE(adapter.at(1), 1);
            QCOMPARE(adapter.data(1), 1);
            QCOMPARE(adapter[1], 1);
            QCOMPARE(adapter.at(4), 4);
            expectInvalidIndex(1);  // out-of-bounds access of vector
            QCOMPARE(adapter.at(size), 0);
        }
        {
            const QRangeModelAdapter adapter(std::as_const(data));
            QCOMPARE(adapter.at(1), 1);
            QCOMPARE(adapter.data(1), 1);
            QCOMPARE(adapter[1], 1);
            QCOMPARE(adapter.at(4), 4);
            expectInvalidIndex(1);  // out-of-bounds access of vector
            QCOMPARE(adapter[size], 0);
        }
    }

    { // this is a table (std::vector<Item>)
        QList<Item> gadgets = {m_data->vectorOfGadgets.begin(), m_data->vectorOfGadgets.end()};

        {
            const QRangeModelAdapter adapter(gadgets);
            QCOMPARE(adapter.at(1), gadgets.at(1));
            QCOMPARE(adapter.data(1, 0).metaType(), QMetaType::fromType<QString>());
            QCOMPARE(adapter.data(1, 1).metaType(), QMetaType::fromType<QColor>());
            QCOMPARE(adapter.data(1, 2).metaType(), QMetaType::fromType<QString>());
            QCOMPARE(adapter[1], gadgets[1]);
            QCOMPARE(adapter.at(2), gadgets.at(2));
        }
    }

    {
        auto gadgets = m_data->listOfMultiRoleGadgets;
        const int size = int(gadgets.size());

        {
            const QRangeModelAdapter adapter(gadgets);
            QCOMPARE(adapter.at(0), gadgets.at(0));
            QCOMPARE(adapter.data(0).metaType(), QMetaType::fromType<MultiRoleGadget>());
            QCOMPARE(adapter.data(0).value<MultiRoleGadget>(), gadgets.at(0));
            QCOMPARE(adapter.data(0, Qt::DisplayRole), gadgets.at(0).m_display);
            QCOMPARE(adapter.data(1, Qt::DecorationRole), gadgets.at(1).m_decoration);
            QCOMPARE(adapter.data(2, Qt::UserRole), gadgets.at(2).number());
            QCOMPARE(adapter.data(2, Qt::UserRole + 1), gadgets.at(2).m_user);
            QCOMPARE(adapter.at(size - 1), gadgets.at(size - 1));
            expectInvalidIndex(1);  // access of vector
            QCOMPARE(adapter.at(size), MultiRoleGadget{});
        }
    }
}

void tst_QRangeModelAdapter::listWriteAccess()
{
    auto gadgets = m_data->listOfMultiRoleGadgets;
    const int size = int(gadgets.size());

    QRangeModelAdapter adapter(&gadgets);
    QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);

    MultiRoleGadget first = adapter.at(0);
    MultiRoleGadget last = adapter.at(size - 1);
    QCOMPARE(first, gadgets.at(0));
    QCOMPARE(last, gadgets.at(size - 1));
    QCOMPARE(dataChangedSpy.size(), 0);

    adapter[0] = last;
    QCOMPARE(dataChangedSpy.size(), 1);
    adapter[size - 1] = first;
    QCOMPARE(dataChangedSpy.size(), 2);
    QCOMPARE(last, gadgets.at(0));
    QCOMPARE(first, gadgets.at(size - 1));
    QCOMPARE(dataChangedSpy.size(), 2);

    static_assert(!std::is_swappable_v<decltype(adapter.at(0))>);
    {
        const auto value = adapter.at(0).get();
        adapter.at(0) = adapter.at(size - 1);
        adapter.at(size - 1) = value;
    }
    QCOMPARE(dataChangedSpy.size(), 4);
    QCOMPARE(first, gadgets.at(0));
    QCOMPARE(last, gadgets.at(size - 1));
    QCOMPARE(dataChangedSpy.size(), 4);
    dataChangedSpy.clear();

    // DataRef(const DataRef &) should set the value on the model
    adapter[size - 1] = adapter.at(0);
    QCOMPARE(dataChangedSpy.size(), 1);
}

void tst_QRangeModelAdapter::tableIterate()
{
    {
        auto table = m_data->vectorOfFixedColumns;
        QRangeModelAdapter adapter(std::ref(table));
        QCOMPARE(adapter.end() - adapter.begin(), adapter.rowCount());

        QVariantList rowValues;
        QVariantList itemValues;
        { // const access
            for (const auto &row : std::as_const(adapter)) {
                std::tuple<int, QString> rowTuple = row;
                auto [number, string] = rowTuple;
                rowValues << number;
                rowValues << string;
                QCOMPARE(row.size(), 2);
                QCOMPARE(row.at(0), number);
                QCOMPARE(row.at(1), string);
                for (const auto &value : row)
                    itemValues << value;
            }
            QCOMPARE(rowValues, (QList<QVariant>{
                0, "null", 1, "one", 2, "two", 3, "three", 4, "four"
            }));
            QCOMPARE(itemValues, rowValues);
            rowValues.clear();
            itemValues.clear();
        }

        QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);

        { // read access via mutable iterators
            for (auto row : adapter) {
                std::tuple<int, QString> rowTuple = row;
                auto [number, string] = rowTuple;
                rowValues << number;
                rowValues << string;
                for (auto value : row)
                    itemValues << value;
            }
            QCOMPARE(rowValues, (QList<QVariant>{
                0, "null", 1, "one", 2, "two", 3, "three", 4, "four"
            }));
            QCOMPARE(itemValues, rowValues);
        }

        { // write access via mutable iterators
            for (auto row : adapter) {
                row = {0, "0"};
                for (auto value : row) {
                    QCOMPARE(value, 0);
                    value = 42;
                }
            }
            for (auto tableRow : table) {
                QCOMPARE(tableRow, std::tuple(42, u"42"_s));
            }
        }
    }
}

template <typename Adapter, typename Table>
void verifyTupleTable(Adapter &&adapter, const Table &table)
{
    const int size = int(table.size());

    QCOMPARE(adapter.at(0), table.at(0));
    // QCOMPARE(adapter.at(size), {}); // asserts, as it should
    QCOMPARE(adapter.at(0, 0), std::get<0>(table.at(0)));
    QCOMPARE(adapter.data(0, 0), adapter.at(0, 0));
    QCOMPARE(adapter.at(1, 1), std::get<1>(table.at(1)));
    QCOMPARE(adapter.at(size, 1), QVariant{});
    QCOMPARE(adapter.at(1, 2), QVariant{});
}

template <typename Adapter, typename Table>
void verifyGadgetTable(const Adapter &adapter, const Table &table)
{
    const int size = int(table.size());

    QCOMPARE(adapter.at(0), table.at(0));
    // QCOMPARE(adapter.at(size), {}); // asserts, as it should
    QCOMPARE(adapter.at(0, 0), table.at(0).display());
    QCOMPARE(adapter.data(0, 0).metaType(), QMetaType::fromType<QString>());
    QCOMPARE(adapter.data(0, 1).metaType(), QMetaType::fromType<QColor>());
    QCOMPARE(adapter.data(0, 0), table.at(0).display());
    QCOMPARE(adapter.at(1, 1), table.at(1).decoration());
    QCOMPARE(adapter.at(2, 2), table.at(2).toolTip());
    QCOMPARE(adapter.at(size, 1), QVariant{});
    QCOMPARE(adapter.at(0, 3), QVariant{});
}

template <typename Adapter, typename Table>
void verifyPointerTable(const Adapter &adapter, const Table &table)
{
    [[maybe_unused]] const int size = int(table.size());

    using ItemType = std::remove_reference_t<decltype(*table.at(0).at(0))>;

    // row
    QCOMPARE(adapter.at(0), table.at(0));

    // cell
    QCOMPARE(adapter.data(0, 0).metaType(), QMetaType::fromType<ItemType *>());
    QCOMPARE(adapter.data(0, 0), QVariant::fromValue(table.at(0).at(0)));
    QCOMPARE(adapter.at(0, 0), table.at(0).at(0));
}

void tst_QRangeModelAdapter::tableAccess()
{
    {
        auto table = m_data->vectorOfFixedColumns;
        {
            QRangeModelAdapter adapter(table);
            expectInvalidIndex(6); // at and DataRef accesses when testing out-of-bounds
            verifyTupleTable(adapter, table);
        }

        {
            QRangeModelAdapter adapter(std::as_const(table));
            expectInvalidIndex(2); // at and DataRef accesses when testing out-of-bounds
            verifyTupleTable(adapter, table);
        }

        {
            const QRangeModelAdapter adapter(table);
            expectInvalidIndex(2); // at and DataRef accesses when testing out-of-bounds
            verifyTupleTable(adapter, table);
        }

        {
            const QRangeModelAdapter adapter(std::as_const(table));
            expectInvalidIndex(2); // at and DataRef accesses when testing out-of-bounds
            verifyTupleTable(adapter, table);
        }
    }

    {
        auto table = m_data->vectorOfGadgets;
        {
            QRangeModelAdapter adapter(table);
            expectInvalidIndex(2); // at and DataRef accesses when testing out-of-bounds
            verifyGadgetTable(adapter, table);
        }

        {
            QRangeModelAdapter adapter(std::as_const(table));
            expectInvalidIndex(2); // at and DataRef accesses when testing out-of-bounds
            verifyGadgetTable(adapter, table);
        }

        {
            const QRangeModelAdapter adapter(table);
            expectInvalidIndex(2); // at and DataRef accesses when testing out-of-bounds
            verifyGadgetTable(adapter, table);
        }

        {
            const QRangeModelAdapter adapter(std::as_const(table));
            expectInvalidIndex(2); // at and DataRef accesses when testing out-of-bounds
            verifyGadgetTable(adapter, table);
        }
    }

    {
        auto table = m_data->tableOfPointers;
        {
            QRangeModelAdapter adapter(table);
            verifyPointerTable(adapter, table);
        }
        {
            QRangeModelAdapter adapter(std::as_const(table));
            verifyPointerTable(adapter, table);
        }
        {
            const QRangeModelAdapter adapter(table);
            verifyPointerTable(adapter, table);
        }
        {
            const QRangeModelAdapter adapter(std::as_const(table));
            verifyPointerTable(adapter, table);
        }
    }

    {
        std::vector<std::vector<Object *>> table = {
            {new Object, new Object},
            {new Object, new Object}
        };
        {
            QRangeModelAdapter adapter(table);
            verifyPointerTable(adapter, table);
        }
    }
}

void tst_QRangeModelAdapter::tableWriteAccess()
{
    using std::swap;
    {
        auto table = m_data->vectorOfFixedColumns;
        const int size = int(table.size());

        QRangeModelAdapter adapter(&table);
        QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);

        adapter[0] = {0, "null"};
        QCOMPARE(dataChangedSpy.size(), 1);
        QCOMPARE(dataChangedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(0, 0));
        QCOMPARE(dataChangedSpy.at(0).at(1).value<QModelIndex>(), adapter.index(0, 1));

        dataChangedSpy.clear();
        QCOMPARE(adapter.at(0, 0), 0);
        QCOMPARE(adapter.at(0, 1), "null");

        { // model outlives adapter
            QRangeModelAdapter adapterCopy = adapter;
            adapterCopy.at(0) = {-1, "dirty"};
            adapterCopy.at(0) = {0, "dirty"};
        }
        QCOMPARE(dataChangedSpy.size(), 2);
        QCOMPARE(dataChangedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(0, 0));
        QCOMPARE(dataChangedSpy.at(0).at(1).value<QModelIndex>(), adapter.index(0, 1));
        dataChangedSpy.clear();

        { // all modifications result in notification
            QRangeModelAdapter adapterCopy = adapter;
            adapterCopy.at(0) = {0, "null"};
            adapter.at(1) = {1, "dirty"};
        }
        QCOMPARE(dataChangedSpy.size(), 2);

        // order of signal emissions is defined
        QCOMPARE(dataChangedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(0, 0));
        QCOMPARE(dataChangedSpy.at(0).at(1).value<QModelIndex>(), adapter.index(0, 1));
        QCOMPARE(dataChangedSpy.at(1).at(0).value<QModelIndex>(), adapter.index(1, 0));
        QCOMPARE(dataChangedSpy.at(1).at(1).value<QModelIndex>(), adapter.index(1, 1));
        dataChangedSpy.clear();

        // swapping row references is not possible, copy the rows
        static_assert(!std::is_swappable_v<decltype(adapter[0])>);
        {
            const auto row = adapter[0].get();
            adapter[0] = adapter[size - 1];
            adapter[size - 1] = row;
        }
        QCOMPARE(dataChangedSpy.size(), 2);
        QCOMPARE(dataChangedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(0, 0));
        QCOMPARE(dataChangedSpy.at(0).at(1).value<QModelIndex>(), adapter.index(0, 1));
        QCOMPARE(dataChangedSpy.at(1).at(0).value<QModelIndex>(), adapter.index(size - 1, 0));
        QCOMPARE(dataChangedSpy.at(1).at(1).value<QModelIndex>(), adapter.index(size - 1, 1));
        dataChangedSpy.clear();

        QVERIFY(adapter.setData(0, 0, -1, Qt::DisplayRole));
        QVERIFY(adapter.setData(0, 1, "Minus one", Qt::DisplayRole));
        QCOMPARE(dataChangedSpy.size(), 2);
    }

    {
        auto table = m_data->tableOfNumbers;
        const int lastRow = int(table.size() - 1);
        const int lastColumn = int(table.at(0).size() - 1);

        QRangeModelAdapter adapter(&table);
        QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);

        QCOMPARE(adapter[0], table.at(0));

        adapter[lastRow] = adapter[0];
        QCOMPARE(dataChangedSpy.size(), 1);
        QCOMPARE(dataChangedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(lastRow, 0));
        QCOMPARE(dataChangedSpy.at(0).at(1).value<QModelIndex>(), adapter.index(lastRow, lastColumn));
        dataChangedSpy.clear();

        adapter[lastRow] = {21.1, 22.1, 23.1, 24.1, 25.1};
        QCOMPARE(dataChangedSpy.size(), 1);
        QCOMPARE(dataChangedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(lastRow, 0));
        QCOMPARE(dataChangedSpy.at(0).at(1).value<QModelIndex>(), adapter.index(lastRow, lastColumn));
        dataChangedSpy.clear();

        // this breaks table topology, and would assert; we have to do it last
#ifndef QT_NO_DEBUG
        QTest::ignoreMessage(QtCriticalMsg,
                             QRegularExpression(".* The new row has the wrong size!"));
#endif
        adapter[0] = std::vector<double>{1.0};
    }

    { // table with raw row pointers
        std::vector<Object *> table = {
            new Object,
            new Object,
        };
        QRangeModelAdapter adapter(std::ref(table));
        QCOMPARE(adapter.rowCount(), 2);
        QCOMPARE(adapter.columnCount(), 2);

        QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);

        adapter.at(0, 0) = "1/1";
        adapter.at(0, 1) = 10;
        QCOMPARE(table.at(0)->string(), "1/1");
        QCOMPARE(table.at(0)->number(), 10);
        QCOMPARE(dataChangedSpy.count(), 2);
        dataChangedSpy.clear();

        QVERIFY(adapter.at(0) != nullptr);
        QCOMPARE(dataChangedSpy.count(), 0); // nothing written to the wrapper

        adapter.at(0) = new Object;
        QCOMPARE(dataChangedSpy.count(), 1);
        // data in entire row changed
        QCOMPARE(dataChangedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(0, 0));
        QCOMPARE(dataChangedSpy.at(0).at(1).value<QModelIndex>(), adapter.index(0, 1));
    }

    { // table with item pointers
        std::vector<std::vector<Object *>> table = {
            {new Object, new Object},
            {new Object, new Object},
        };
        QRangeModelAdapter adapter(&table);
        QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);

        QVERIFY(adapter.at(0, 0) != nullptr);
        QCOMPARE(dataChangedSpy.count(), 0);
#ifndef QT_NO_DEBUG
        // we can't replace items that are pointers
        QTest::ignoreMessage(QtCriticalMsg,
                             QRegularExpression("Not able to assign QVariant"));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Writing value of type Object\\* to "
                             "role Qt::RangeModelAdapterRole at index .* failed"));
#endif
        adapter.at(0, 0) = new Object;
        QCOMPARE(dataChangedSpy.count(), 0);
    }

    { // table with smart item pointers
        std::vector<std::vector<std::shared_ptr<Object>>> table = {
            {std::make_shared<Object>("1.1", 1), std::make_shared<Object>("1.2", 2)},
            {std::make_shared<Object>("2.1", 3), std::make_shared<Object>("2.2", 4)},
        };
        QRangeModelAdapter adapter(&table);
        QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);

        // we only allow read-access to objects, as otherwise we'd not update
        // the model
        std::shared_ptr<const Object> topLeft = adapter.at(0, 0);
        QCOMPARE(topLeft, table.at(0).at(0));
        QCOMPARE(dataChangedSpy.count(), 0);
        adapter.at(0, 0) = std::make_shared<Object>("0", 0);
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(table.at(0).at(0)->string(), "0");
        QCOMPARE(table.at(0).at(0)->number(), 0);

        // we get a shared_ptr<const Object> and want to assign as a
        // shared_ptr<Object>. This is not possible - and that's ok, because
        // we'd end up with the same object in multiple places.
        // adapter.at(0, 0) = adapter.at(1, 1);
        // adapter.at(0, 0) = topLeft;

        // Explicitly getting a row yields a view-like wrapper around the
        // vector, preventing direct write access to the objects stored in the
        // table.
        auto row = adapter.at(0).get();
        QCOMPARE(row.at(0)->number(), table.at(0).at(0)->number());
        // row.at(0)->setNumber(3);
        auto begin = row.begin();
        QCOMPARE(begin->number(), row.at(0)->number());
        // not allowed (P2836R1)
        // std::vector<std::shared_ptr<Object>>::const_iterator it = begin;
        // (*it)->setNumber(3); // this would be possible

        int column = 0;
        for (const auto &cell : row) {
            QCOMPARE(row.at(column)->string(), cell->string());
            ++column;
            // cell.setNumber(3);
        }
    }
}

void tst_QRangeModelAdapter::frontBack()
{
    { // list
        std::vector<int> data = {0, 1, 2, 3, 4};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);

        QVERIFY(!adapter.empty());
        QVERIFY(!adapter.isEmpty());
        QCOMPARE(adapter.front(), 0);
        QCOMPARE(adapter.back(), 4);
        QCOMPARE(std::as_const(adapter).front(), 0);
        QCOMPARE(std::as_const(adapter).back(), 4);
        QCOMPARE(dataChangedSpy.size(), 0);

        adapter.front() = 10;
        QCOMPARE(dataChangedSpy.size(), 1);
        adapter.back() = 40;
        QCOMPARE(dataChangedSpy.size(), 2);
        QCOMPARE(data.front(), 10);
        QCOMPARE(data.back(), 40);
        QCOMPARE(adapter.front(), adapter.at(0));
        QCOMPARE(adapter.back(), adapter.at(adapter.size() - 1));

        QRangeModelAdapter emptyAdapter(std::vector<int>{});
        QVERIFY(emptyAdapter.empty());
        QVERIFY(emptyAdapter.isEmpty());
        QVERIFY(std::as_const(emptyAdapter).empty());
        QVERIFY(std::as_const(emptyAdapter).isEmpty());
    }

    { // read-only list
        const std::vector<int> data = {0, 1, 2};
        QRangeModelAdapter adapter(std::ref(data));
        QVERIFY(!adapter.empty());
        QCOMPARE(adapter.front(), 0);
        QCOMPARE(adapter.back(), 2);
    }

    { // table
        auto data = m_data->tableOfNumbers;
        const auto expectedFront = data.front();
        const auto expectedBack = data.back();
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);

        QVERIFY(!adapter.empty());
        QCOMPARE(std::as_const(adapter).front(), expectedFront);
        QCOMPARE(std::as_const(adapter).back(), expectedBack);
        QCOMPARE(adapter.front(), expectedFront);
        QCOMPARE(adapter.back(), expectedBack);

        // writing through the row reference updates the model
        adapter.front() = expectedBack;
        QCOMPARE(dataChangedSpy.size(), 1);
        QCOMPARE(data.front(), expectedBack);
        adapter.back()[0] = 42.0;
        QCOMPARE(dataChangedSpy.size(), 2);
        QCOMPARE(data.back().front(), 42.0);
    }

    { // tree
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));

        QVERIFY(!adapter.empty());
        QCOMPARE(adapter.front()->value(), "1");
        QCOMPARE(adapter.back()->value(), "5");
        QCOMPARE(std::as_const(adapter).front().value(), "1");
        QCOMPARE(std::as_const(adapter).back().value(), "5");

        // the front and back of a branch
        auto branch = adapter.at(1).children();
        QVERIFY(!branch.empty());
        QVERIFY(!branch.isEmpty());
        QCOMPARE(branch.front()->value(), "2.1");
        QCOMPARE(branch.back()->value(), "2.3");
        QVERIFY(branch.back().hasChildren());
        QCOMPARE(branch.back().children().front()->value(), "2.3.1");
        QCOMPARE(branch.back().children().back()->value(), "2.3.2");

        // a row without children
        QVERIFY(adapter.front().children().empty());
        QVERIFY(adapter.front().children().isEmpty());
    }
}

void tst_QRangeModelAdapter::reverseIterate()
{
    { // list
        std::vector<int> data = {0, 1, 2, 3, 4};
        QRangeModelAdapter adapter(std::ref(data));
        const std::vector<int> expected(data.rbegin(), data.rend());

        QCOMPARE(adapter.crend() - adapter.crbegin(), adapter.size());
        QCOMPARE(adapter.rend() - adapter.rbegin(), adapter.size());
        QCOMPARE(*adapter.crbegin(), adapter.back());
        QCOMPARE(*std::prev(adapter.crend()), adapter.front());

        QCOMPARE(std::vector<int>(adapter.crbegin(), adapter.crend()), expected);
        QCOMPARE(std::vector<int>(std::as_const(adapter).rbegin(),
                                  std::as_const(adapter).rend()), expected);

        // a mutable reverse iterator writes through to the model
        QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);
        int value = 0;
        for (auto it = adapter.rbegin(); it != adapter.rend(); ++it)
            *it = value++;
        QCOMPARE(dataChangedSpy.size(), adapter.size());
        QCOMPARE(data, expected);

        // conversion from mutable to const reverse iterator
        decltype(adapter)::const_reverse_iterator cit = adapter.rbegin();
        QCOMPARE(cit, adapter.crbegin());

        // empty
        QRangeModelAdapter emptyAdapter(std::vector<int>{});
        QCOMPARE(emptyAdapter.crbegin(), emptyAdapter.crend());
        QCOMPARE(emptyAdapter.rbegin(), emptyAdapter.rend());
    }

    { // read-only list
        const QList<int> data = {0, 1, 2};
        QRangeModelAdapter adapter(std::ref(data));
        QCOMPARE(QList<int>(adapter.rbegin(), adapter.rend()), (QList<int>{2, 1, 0}));
    }

    { // table
        auto data = m_data->tableOfNumbers;
        QRangeModelAdapter adapter(std::ref(data));

        auto expectedRow = data.crbegin();
        for (auto it = adapter.crbegin(); it != adapter.crend(); ++it, ++expectedRow)
            QCOMPARE(*it, *expectedRow);
        QCOMPARE(expectedRow, data.crend());

        // modify the last row via reverse iterator
        auto last = adapter.rbegin();
        (*last)[0] = 42.0;
        QCOMPARE(data.back().front(), 42.0);
    }

    { // tree
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));

        QStringList values;
        for (auto it = adapter.crbegin(); it != adapter.crend(); ++it)
            values << (*it)->value();
        QCOMPARE(values, (QStringList{"5", "4", "3", "2", "1"}));

        values.clear();
        auto branch = adapter.at(1).children();
        for (auto it = branch.rbegin(); it != branch.rend(); ++it)
            values << (*it)->value();
        QCOMPARE(values, (QStringList{"2.3", "2.2", "2.1"}));
    }
}

void tst_QRangeModelAdapter::referenceComparison()
{
    { // list: data references are equal if they refer to equal items
        std::vector<int> data = {1, 2, 1};
        QRangeModelAdapter adapter(std::ref(data));
        QVERIFY(adapter[0] == adapter[0]);
        QVERIFY(adapter[0] == adapter[2]);
        QVERIFY(adapter[0] != adapter[1]);
        QVERIFY(adapter[0] == 1);
        QVERIFY(1 == adapter[0]);
        QVERIFY(adapter[0] != 2);

        // ordered by the values
        QVERIFY(adapter[0] < adapter[1]);
        QVERIFY(adapter[1] > adapter[0]);
        QVERIFY(adapter[0] <= adapter[2]);
        QVERIFY(adapter[0] >= adapter[2]);
        QVERIFY(!(adapter[0] < adapter[2]));
        QVERIFY(adapter[0] < 2);
        QVERIFY(0 < adapter[0]);
        QVERIFY(adapter[1] >= 2);
        QVERIFY(2 <= adapter[1]);
    }

    { // relational operators of types that are only found through ADL
        QStringList data = {u"b"_s, u"c"_s, u"a"_s};
        QRangeModelAdapter adapter(&data);
        QVERIFY(adapter[0] < adapter[1]);
        QVERIFY(adapter[0] > adapter[2]);
        QVERIFY(adapter[0] < u"c"_s);
        QVERIFY(u"a"_s < adapter[0]);

        // no relational operators if the value type doesn't have them
        using Reference = QRangeModelAdapter<QList<QVariant>>::DataReference;
        static_assert(QTypeTraits::has_operator_equal_v<Reference>);
        static_assert(!QTypeTraits::has_operator_less_than_v<Reference>);
    }

    { // table: row references are equal if they refer to equal rows
        using Row = std::vector<int>;
        std::vector<Row> data = {{1, 10}, {2, 20}, {1, 10}, {1, 10}, {3, 30}};
        QRangeModelAdapter adapter(std::ref(data));
        const auto &constAdapter = std::as_const(adapter);

        QVERIFY(adapter.at(0) == adapter.at(0));
        QVERIFY(adapter.at(0) == adapter.at(2));
        QVERIFY(adapter.at(0) != adapter.at(1));
        const auto constRow = [&constAdapter](int row) { return *(constAdapter.cbegin() + row); };
        QVERIFY(constRow(0) == constRow(2));
        QVERIFY(constRow(0) != constRow(1));
        QVERIFY(adapter.at(0) == (Row{1, 10}));
        QVERIFY((Row{1, 10}) == adapter.at(0));
        QVERIFY(adapter.at(0) != (Row{2, 20}));
        QVERIFY(constRow(0) == (Row{1, 10}));
        QVERIFY(constRow(0) != (Row{2, 20}));

        // algorithms that compare rows with each other compare the data
        QCOMPARE(std::count(adapter.cbegin(), adapter.cend(), *adapter.cbegin()), 3);
        QCOMPARE(std::adjacent_find(adapter.cbegin(), adapter.cend()) - adapter.cbegin(), 2);

        // rows of two adapters of the same type
        std::vector<Row> otherData = data;
        QRangeModelAdapter other(std::ref(otherData));
        static_assert(std::is_same_v<decltype(other), decltype(adapter)>);
        QVERIFY(std::equal(adapter.cbegin(), adapter.cend(), other.cbegin(), other.cend()));
        QVERIFY(adapter.at(1) == other.at(1));
        otherData.back() = Row{4, 40};
        QVERIFY(adapter.at(4) != other.at(4));
        QVERIFY(!std::equal(adapter.cbegin(), adapter.cend(), other.cbegin(), other.cend()));

        // RowReference and ConstRowReference
        QVERIFY(adapter.at(0) == constRow(0));
        QVERIFY(constRow(0) == adapter.at(0));
        QVERIFY(adapter.at(0) == constRow(2));
        QVERIFY(adapter.at(0) != constRow(1));
        QVERIFY(constRow(1) != adapter.at(0));

        // rows of adapters of different types, for the same row type
        const std::vector<Row> constData = data;
        QRangeModelAdapter constAdapter2(std::ref(constData));
        static_assert(!std::is_same_v<decltype(constAdapter2), decltype(adapter)>);
        QVERIFY(*adapter.cbegin() == *constAdapter2.cbegin());
        QVERIFY(*constAdapter2.cbegin() == *adapter.cbegin());
        QVERIFY(adapter.at(0) == *constAdapter2.cbegin());
        QVERIFY(*adapter.cbegin() != *(constAdapter2.cbegin() + 1));
        QVERIFY(*(constAdapter2.cbegin() + 1) != *adapter.cbegin());
        QVERIFY(std::equal(adapter.cbegin(), adapter.cend(),
                           constAdapter2.cbegin(), constAdapter2.cend()));
        QVERIFY(!std::equal(other.cbegin(), other.cend(),
                            constAdapter2.cbegin(), constAdapter2.cend()));
    }

    { // tree: tree_row doesn't provide operator==, so references are only
      // equal if they refer to the same row
        static_assert(!QTypeTraits::has_operator_equal_v<tree_row>);
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QVERIFY(adapter.at(0) == adapter.at(0));
        QVERIFY(adapter.at(0) != adapter.at(1));
        QVERIFY(*(adapter.cbegin() + 1) == *(adapter.cbegin() + 1));
        QVERIFY(*(adapter.cbegin() + 1) != *(adapter.cbegin() + 2));
        QVERIFY(adapter.at(1) == *(adapter.cbegin() + 1));
        QVERIFY(adapter.at(1) != *(adapter.cbegin() + 2));
    }
}

void tst_QRangeModelAdapter::iteratorValueType()
{
    { // list
        std::vector<int> data(50);
        std::iota(data.rbegin(), data.rend(), 0);
        const auto original = data;
        QRangeModelAdapter adapter(std::ref(data));

        // a copy of the value is independent of the model
        auto it = adapter.begin();
        typename std::iterator_traits<decltype(it)>::value_type value = *it;
        *it = -1;
        QCOMPARE(value, 49);
        *it = value;
        QCOMPARE(data, original);

#ifdef QRMA_RANGES_MINMAX_USES_VALUE_TYPE
        // which is what algorithms that hold elements in temporaries rely on
        QCOMPARE(std::ranges::max(adapter), 49);
        QCOMPARE(std::ranges::min(adapter), 0);
        QCOMPARE(data, original);
#endif
#ifdef __cpp_lib_ranges
        // the iterators of a const adapter don't return proxies
        QCOMPARE(std::ranges::max(std::as_const(adapter)), 49);
        QCOMPARE(std::ranges::min(std::as_const(adapter)), 0);
        QCOMPARE(data, original);
#endif
    }

    { // table
        std::vector<std::vector<int>> data;
        for (int i = 0; i < 40; ++i)
            data.push_back({(i * 17) % 40, i, 40 - i});
        const auto original = data;
        QRangeModelAdapter adapter(std::ref(data));

        auto it = adapter.begin();
        typename std::iterator_traits<decltype(it)>::value_type row = *it;
        *it = std::vector<int>{-1, -1, -1};
        QCOMPARE(row, (std::vector<int>{0, 0, 40}));
        *it = row;
        QCOMPARE(data, original);

#ifdef __cpp_lib_ranges
        const auto byFirstColumn = [](const auto &lhs, const auto &rhs) {
            return lhs.at(0) < rhs.at(0);
        };
#ifdef QRMA_RANGES_MINMAX_USES_VALUE_TYPE
        QCOMPARE(std::ranges::max(adapter, byFirstColumn), (std::vector<int>{39, 7, 33}));
        QCOMPARE(data, original);

        // the columns of a row
        QCOMPARE(std::ranges::max(*adapter.begin()), 40);
        QCOMPARE(data, original);
#endif
        // assigning to a reference to a const row rebinds it
        QCOMPARE(std::ranges::max(std::as_const(adapter), byFirstColumn),
                 (std::vector<int>{39, 7, 33}));
        QCOMPARE(std::ranges::max(*std::as_const(adapter).begin()), 40);
        QCOMPARE(data, original);
#endif
    }
}

void tst_QRangeModelAdapter::insertRow()
{
    {
        QList<int> data;
        QRangeModelAdapter adapter(std::ref(data));

        for (int i = 0; i < 2; ++i) {
            QVERIFY(adapter.insertRow(data.size(), i));
            if (i)
                QVERIFY(adapter.insertRow(0, -i));
        }

        QCOMPARE(data, (QList<int>{-1, 0, 1}));
    }

    {
        auto data = m_data->vectorOfFixedColumns;
        auto oldSize = data.size();

        QRangeModelAdapter adapter(std::ref(data));
        // append
        QVERIFY(adapter.insertRow(int(oldSize), {5, "five"}));
        QCOMPARE(data.size(), ++oldSize);

        // inserted
        std::tuple<int, QString> newRow = {6, "six"};
        QVERIFY(adapter.insertRow(int(oldSize / 2), newRow));
        // not moved
        QVERIFY(!std::get<QString>(newRow).isEmpty());
        QCOMPARE(data.size(), ++oldSize);

        // prepend
        QVERIFY(adapter.insertRow(0, newRow));
        QCOMPARE(data.size(), ++oldSize);

        // move
        QVERIFY(adapter.insertRow(0, std::move(newRow)));
        QCOMPARE(data.size(), ++oldSize);
        QVERIFY(std::get<QString>(newRow).isEmpty());
    }
}

void tst_QRangeModelAdapter::insertRows()
{
#if defined Q_CC_MSVC && _MSC_VER < 1944
    QSKIP("Internal compiler error with older MSVC versions");
#else
    {
        QList<QString> data;
        QList<QString> newData = {u"one"_s, u"two"_s, u"three"_s};
        QRangeModelAdapter adapter(&data);

        QVERIFY(adapter.insertRows(0, newData));
        QCOMPARE(data, newData);
        data.clear();

        // move newData into data
        const auto oldNewData = newData;
        QVERIFY(adapter.insertRows(0, std::move(newData)));
        QVERIFY(newData.at(0).isEmpty());
        QCOMPARE(data, oldNewData);
    }

    {
        auto data = m_data->vectorOfFixedColumns;
        QRangeModelAdapter adapter(std::ref(data));

        // std::vector has insert(pos, first, last)
        for (int i = 0; i < 10; ++i) {
            auto localCopy = data;
            const size_t oldSize = data.size();
            QVERIFY(adapter.insertRows(0, localCopy));
            QCOMPARE(data.size(), oldSize * 2);
        }

        // inserting into self is UB, so verify that we handle that gracefully. However,
        // the inner inserter returning false doesn't abort the begin/endInsertRows, as we
        // don't have a way of canceling such an operation - so expect_fail here until we
        // have a solution.
        QEXPECT_FAIL("", "QAIM has no way to cancel an ongoing insertion operation", Continue);
        QVERIFY(!adapter.insertRows(0, data));
    }
#endif
}

void tst_QRangeModelAdapter::insertAtIterator()
{
    { // list, single values
        std::vector<int> data = {1, 3};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        auto it = adapter.insert(adapter.begin() + 1, 2);
        QCOMPARE(it, adapter.begin() + 1);
        QCOMPARE(*it, 2);
        QCOMPARE(data, (std::vector<int>{1, 2, 3}));
        QCOMPARE(insertedSpy.size(), 1);
        QCOMPARE(insertedSpy.at(0).at(1).toInt(), 1);
        QCOMPARE(insertedSpy.at(0).at(2).toInt(), 1);

        // append, using a const_iterator
        it = adapter.insert(adapter.cend(), 4);
        QCOMPARE(it, adapter.end() - 1);
        QCOMPARE(*it, 4);

        // prepend, lvalue
        const int zero = 0;
        it = adapter.insert(adapter.cbegin(), zero);
        QCOMPARE(it, adapter.begin());
        QCOMPARE(data, (std::vector<int>{0, 1, 2, 3, 4}));
        QCOMPARE(insertedSpy.size(), 3);
    }

    { // iterators refer to row numbers, not to elements
        std::list<int> data = {1, 2, 3};
        QRangeModelAdapter adapter(std::ref(data));
        const auto second = adapter.cbegin() + 1;
        const auto last = adapter.cend() - 1;
        adapter.insert(adapter.begin(), 0);
        QCOMPARE(*second, 1);
        QCOMPARE(*last, 2);
        QCOMPARE(last + 1, adapter.cend() - 1);
        QCOMPARE(*(last + 1), 3);
    }

    { // list, count copies
        QList<QString> data = {u"a"_s, u"d"_s};
        QRangeModelAdapter adapter(&data);
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        auto it = adapter.insert(adapter.begin() + 1, 2, u"x"_s);
        QCOMPARE(it, adapter.begin() + 1);
        QCOMPARE(data, (QList<QString>{u"a"_s, u"x"_s, u"x"_s, u"d"_s}));
        QCOMPARE(insertedSpy.size(), 1);
        QCOMPARE(insertedSpy.at(0).at(1).toInt(), 1);
        QCOMPARE(insertedSpy.at(0).at(2).toInt(), 2);

        // inserting no copies doesn't emit signals
        it = adapter.insert(adapter.begin() + 1, 0, u"y"_s);
        QCOMPARE(it, adapter.begin() + 1);
        QCOMPARE(insertedSpy.size(), 1);
        QCOMPARE(data.size(), 4);
    }

    { // list, count copies with count and value of the same type
        std::vector<int> data = {0, 3};
        QRangeModelAdapter adapter(std::ref(data));
        auto it = adapter.insert(adapter.cbegin() + 1, 2, 7);
        QCOMPARE(it, adapter.begin() + 1);
        QCOMPARE(data, (std::vector<int>{0, 7, 7, 3}));
    }

    { // list, iterator range and initializer_list
        std::list<int> data = {0, 5};
        QRangeModelAdapter adapter(&data);
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        const std::vector<int> values = {1, 2};
        auto it = adapter.insert(adapter.begin() + 1, values.begin(), values.end());
        QCOMPARE(it, adapter.begin() + 1);
        QCOMPARE(insertedSpy.size(), 1);
        QCOMPARE(insertedSpy.at(0).at(1).toInt(), 1);
        QCOMPARE(insertedSpy.at(0).at(2).toInt(), 2);

        it = adapter.insert(adapter.begin() + 3, {3, 4});
        QCOMPARE(it, adapter.begin() + 3);
        QCOMPARE(insertedSpy.size(), 2);
        QCOMPARE(data, (std::list<int>{0, 1, 2, 3, 4, 5}));

        // inserting an empty range doesn't emit signals
        it = adapter.insert(adapter.end(), values.end(), values.end());
        QCOMPARE(it, adapter.end());
        QCOMPARE(insertedSpy.size(), 2);
    }

    { // table, moving in a row
        auto data = m_data->vectorOfFixedColumns;
        const auto oldSize = data.size();
        QRangeModelAdapter adapter(std::ref(data));

        std::tuple<int, QString> row = {6, u"six"_s};
        auto it = adapter.insert(adapter.begin(), std::move(row));
        QCOMPARE(it, adapter.begin());
        QVERIFY(std::get<QString>(row).isEmpty());
        QCOMPARE(data.size(), oldSize + 1);
        QCOMPARE(std::get<QString>(data.front()), u"six"_s);
    }

    { // tree, insert into a branch through the children() adapter
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        auto branch = adapter.at(1).children();
        auto it = branch.insert(branch.begin() + 1, tree_row{u"2.x"_s, u"two.x"_s});
        QCOMPARE((*it)->value(), u"2.x"_s);
        QCOMPARE(branch.size(), 4);
        QCOMPARE(insertedSpy.size(), 1);
        QCOMPARE(insertedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(1, 0));
        QCOMPARE(insertedSpy.at(0).at(1).toInt(), 1);
        QCOMPARE(tree[1].childRows()->at(1).parentRow(), &tree[1]);

        it = adapter.insert(adapter.cend(), tree_row{u"6"_s, u"six"_s});
        QCOMPARE(it, adapter.end() - 1);
        QCOMPARE(adapter.back()->value(), u"6"_s);
        QCOMPARE(insertedSpy.size(), 2);
        QVERIFY(!insertedSpy.at(1).at(0).value<QModelIndex>().isValid());
    }
}

void tst_QRangeModelAdapter::emplace()
{
    { // list
        std::vector<int> data = {1, 3};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);
        QSignalSpy dataChangedSpy(adapter.model(), &QAbstractItemModel::dataChanged);

        auto it = adapter.emplace(adapter.begin() + 1, 2);
        QCOMPARE(it, adapter.begin() + 1);
        QCOMPARE(*it, 2);
        QCOMPARE(insertedSpy.size(), 1);

        // default-constructed row
        it = adapter.emplace(adapter.cend());
        QCOMPARE(it, adapter.end() - 1);
        QCOMPARE(*it, 0);
        QCOMPARE(insertedSpy.size(), 2);

        // the returned reference writes through to the model
        adapter.emplace_back(5) = 4;
        QCOMPARE(dataChangedSpy.size(), 1);
        adapter.emplace_front() = 0;
        QCOMPARE(data, (std::vector<int>{0, 1, 2, 3, 0, 4}));
        QCOMPARE(insertedSpy.size(), 4);
        QCOMPARE(insertedSpy.at(3).at(1).toInt(), 0);
    }

    { // table with fixed columns, constructed in place
        std::list<std::tuple<int, QString>> data;
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        auto row = adapter.emplace_back(2, u"two"_s);
        QCOMPARE(row[1], u"two"_s);
        adapter.emplace_front(1, u"one"_s);
        adapter.emplace(adapter.cend(), 3, u"three"_s);
        QCOMPARE(insertedSpy.size(), 3);
        QCOMPARE(data, (std::list<std::tuple<int, QString>>{
            {1, u"one"_s}, {2, u"two"_s}, {3, u"three"_s}
        }));
    }

    { // table with dynamic columns; a default row has the right number of columns
        auto data = m_data->tableOfNumbers;
        const auto columnCount = data.front().size();
        QRangeModelAdapter adapter(std::ref(data));

        auto it = adapter.emplace(adapter.cbegin());
        QCOMPARE(it, adapter.begin());
        QCOMPARE(data.front().size(), columnCount);
        QCOMPARE(adapter.emplace_back().size(), int(columnCount));
        QCOMPARE(data.back().size(), columnCount);
    }

    { // tree
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        auto branch = adapter.at(1).children();
        auto row = branch.emplace_back(u"2.4"_s, u"two.four"_s);
        QCOMPARE(row->value(), u"2.4"_s);
        QCOMPARE(branch.size(), 4);
        QCOMPARE(insertedSpy.size(), 1);
        QCOMPARE(insertedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(1, 0));
        QCOMPARE(tree[1].childRows()->back().parentRow(), &tree[1]);

        // default row created by the model
        auto it = branch.emplace(branch.cbegin());
        QCOMPARE(it, branch.begin());
        QVERIFY((*it)->value().isEmpty());
        QCOMPARE(tree[1].childRows()->front().parentRow(), &tree[1]);

        adapter.emplace_front(u"0"_s, u"zero"_s);
        QCOMPARE(adapter.front()->value(), u"0"_s);
        QCOMPARE(insertedSpy.size(), 3);
    }
}

void tst_QRangeModelAdapter::pushBack()
{
    { // list
        QList<QString> data;
        QRangeModelAdapter adapter(&data);
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        const QString one = u"one"_s;
        adapter.push_back(one);
        QString two = u"two"_s;
        adapter.push_back(std::move(two));
        QVERIFY(two.isEmpty());
        QCOMPARE(data, (QList<QString>{u"one"_s, u"two"_s}));
        QCOMPARE(insertedSpy.size(), 2);
        QCOMPARE(insertedSpy.at(1).at(1).toInt(), 1);

        // use with std::back_inserter
        const QStringList more = {u"three"_s, u"four"_s};
        std::copy(more.begin(), more.end(), std::back_inserter(adapter));
        QCOMPARE(data, (QList<QString>{u"one"_s, u"two"_s, u"three"_s, u"four"_s}));
        QCOMPARE(insertedSpy.size(), 4);
    }

    { // table
        auto data = m_data->vectorOfFixedColumns;
        const auto oldSize = data.size();
        QRangeModelAdapter adapter(std::ref(data));
        adapter.push_back({6, u"six"_s});
        QCOMPARE(data.size(), oldSize + 1);
        QCOMPARE(std::get<QString>(data.back()), u"six"_s);
    }

    { // tree branch, move-only rows
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        auto branch = adapter.at(1).children();
        branch.push_back(tree_row{u"2.4"_s, u"two.four"_s});
        QCOMPARE(branch.back()->value(), u"2.4"_s);
        QCOMPARE(tree[1].childRows()->back().parentRow(), &tree[1]);
        QCOMPARE(insertedSpy.size(), 1);
        QCOMPARE(insertedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(1, 0));
    }
}

void tst_QRangeModelAdapter::pushFront()
{
    { // list
        std::vector<QString> data;
        QRangeModelAdapter adapter(&data);
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        const QString two = u"two"_s;
        adapter.push_front(two);
        QString one = u"one"_s;
        adapter.push_front(std::move(one));
        QVERIFY(one.isEmpty());
        QCOMPARE(data, (std::vector<QString>{u"one"_s, u"two"_s}));
        QCOMPARE(insertedSpy.size(), 2);
        QCOMPARE(insertedSpy.at(1).at(1).toInt(), 0);

        // use with std::front_inserter
        const QStringList more = {u"zero"_s, u"minus one"_s};
        std::copy(more.begin(), more.end(), std::front_inserter(adapter));
        QCOMPARE(data, (std::vector<QString>{u"minus one"_s, u"zero"_s, u"one"_s, u"two"_s}));
        QCOMPARE(insertedSpy.size(), 4);
    }

    { // tree branch, move-only rows
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);

        auto branch = adapter.at(1).children();
        branch.push_front(tree_row{u"2.0"_s, u"two.zero"_s});
        QCOMPARE(branch.front()->value(), u"2.0"_s);
        QCOMPARE(branch.size(), 4);
        QCOMPARE(tree[1].childRows()->front().parentRow(), &tree[1]);
        QCOMPARE(insertedSpy.size(), 1);
        QCOMPARE(insertedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(1, 0));
        QCOMPARE(insertedSpy.at(0).at(1).toInt(), 0);
    }
}

void tst_QRangeModelAdapter::removeRow()
{
    QList<int> data = {0, 1, 2, 3, 4};
    QRangeModelAdapter adapter(&data);
    QVERIFY(adapter.removeRow(0));
    QCOMPARE(data, (QList<int>{1, 2, 3, 4}));
}

void tst_QRangeModelAdapter::removeRows()
{
    std::vector<std::vector<int>> data = {
        {0},
        {1},
        {2},
        {3},
        {4},
    };
    QRangeModelAdapter adapter(&data);
    QVERIFY(adapter.removeRows(1, 3));
    QVERIFY(!adapter.removeRows(1, 7));
    QCOMPARE(data, (std::vector<std::vector<int>>{{0},{4}}));
}

void tst_QRangeModelAdapter::erase()
{
    { // iterators refer to row numbers, not to elements
        std::list<int> data = {0, 1, 2, 3};
        QRangeModelAdapter adapter(std::ref(data));
        const auto second = adapter.cbegin() + 1;
        const auto third = adapter.cbegin() + 2;
        const auto oldEnd = adapter.cend();
        adapter.erase(adapter.begin());
        QCOMPARE(*second, 2);
        QCOMPARE(*third, 3);
        QCOMPARE(third + 1, adapter.cend());
        QCOMPARE_NE(oldEnd, adapter.cend());
    }

    { // list, single rows
        std::vector<int> data = {0, 1, 2, 3, 4, 5};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        auto it = adapter.erase(adapter.begin() + 1);
        QCOMPARE(it, adapter.begin() + 1);
        QCOMPARE(*it, 2);
        QCOMPARE(removedSpy.size(), 1);
        QCOMPARE(removedSpy.at(0).at(1).toInt(), 1);
        QCOMPARE(removedSpy.at(0).at(2).toInt(), 1);

        // erasing the last row returns end()
        it = adapter.erase(adapter.cend() - 1);
        QCOMPARE(it, adapter.end());
        QCOMPARE(data, (std::vector<int>{0, 2, 3, 4}));

        // the erase-in-a-loop idiom
        for (auto it = adapter.begin(); it != adapter.end();) {
            if (*it % 2)
                it = adapter.erase(it);
            else
                ++it;
        }
        QCOMPARE(data, (std::vector<int>{0, 2, 4}));
        QCOMPARE(removedSpy.size(), 3);
    }

    { // list, ranges
        QList<int> data = {0, 1, 2, 3, 4, 5};
        QRangeModelAdapter adapter(&data);
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        auto it = adapter.erase(adapter.cbegin() + 1, adapter.cbegin() + 3);
        QCOMPARE(it, adapter.begin() + 1);
        QCOMPARE(*it, 3);
        QCOMPARE(data, (QList<int>{0, 3, 4, 5}));
        QCOMPARE(removedSpy.size(), 1);
        QCOMPARE(removedSpy.at(0).at(1).toInt(), 1);
        QCOMPARE(removedSpy.at(0).at(2).toInt(), 2);

        // empty range doesn't emit signals
        it = adapter.erase(adapter.begin() + 2, adapter.begin() + 2);
        QCOMPARE(it, adapter.begin() + 2);
        QCOMPARE(removedSpy.size(), 1);

        it = adapter.erase(adapter.begin(), adapter.end());
        QCOMPARE(it, adapter.end());
        QVERIFY(adapter.empty());
        QVERIFY(data.isEmpty());
        QCOMPARE(removedSpy.size(), 2);
    }

    { // table
        auto data = m_data->tableOfNumbers;
        const auto expectedFront = data.at(1);
        QRangeModelAdapter adapter(std::ref(data));
        auto it = adapter.erase(adapter.begin());
        QCOMPARE(it, adapter.begin());
        QCOMPARE(data.front(), expectedFront);
    }

    { // tree, erasing a row with children
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        auto branch = adapter.at(1).children();
        QCOMPARE(branch.size(), 3);
        QVERIFY(branch.back().hasChildren());
        auto it = branch.erase(branch.cend() - 1);
        QCOMPARE(it, branch.end());
        QCOMPARE(branch.size(), 2);
        QCOMPARE(removedSpy.size(), 1);
        QCOMPARE(removedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(1, 0));
        QCOMPARE(removedSpy.at(0).at(1).toInt(), 2);

        // erasing a top-level row with children
        it = adapter.erase(adapter.begin() + 1);
        QCOMPARE((*it)->value(), u"3"_s);
        QCOMPARE(adapter.size(), 4);
        QCOMPARE(removedSpy.size(), 2);
        QVERIFY(!removedSpy.at(1).at(0).value<QModelIndex>().isValid());
    }
}

void tst_QRangeModelAdapter::popBack()
{
    { // list
        std::vector<int> data = {0, 1, 2};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        adapter.pop_back();
        QCOMPARE(data, (std::vector<int>{0, 1}));
        QCOMPARE(removedSpy.size(), 1);
        QCOMPARE(removedSpy.at(0).at(1).toInt(), 2);
        QCOMPARE(removedSpy.at(0).at(2).toInt(), 2);

        adapter.pop_back();
        adapter.pop_back();
        QVERIFY(adapter.empty());
        QCOMPARE(removedSpy.size(), 3);
    }

    { // tree branch, removing a row with children
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        auto branch = adapter.at(1).children();
        QVERIFY(branch.back().hasChildren());
        branch.pop_back();
        QCOMPARE(branch.size(), 2);
        QCOMPARE(branch.back()->value(), u"2.2"_s);
        QCOMPARE(removedSpy.size(), 1);
        QCOMPARE(removedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(1, 0));
    }
}

void tst_QRangeModelAdapter::popFront()
{
    { // list
        std::vector<int> data = {0, 1, 2};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        adapter.pop_front();
        QCOMPARE(data, (std::vector<int>{1, 2}));
        QCOMPARE(removedSpy.size(), 1);
        QCOMPARE(removedSpy.at(0).at(1).toInt(), 0);
        QCOMPARE(removedSpy.at(0).at(2).toInt(), 0);

        adapter.pop_front();
        adapter.pop_front();
        QVERIFY(adapter.empty());
        QCOMPARE(removedSpy.size(), 3);
    }

    { // tree, removing a top-level row with children
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        adapter.pop_front();
        QVERIFY(adapter.front().hasChildren());
        adapter.pop_front();
        QCOMPARE(adapter.size(), 3);
        QCOMPARE(adapter.front()->value(), u"3"_s);
        QCOMPARE(removedSpy.size(), 2);
        QVERIFY(!removedSpy.at(1).at(0).value<QModelIndex>().isValid());
    }
}

void tst_QRangeModelAdapter::clear()
{
    { // list
        QList<int> data = {0, 1, 2};
        QRangeModelAdapter adapter(&data);
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        adapter.clear();
        QVERIFY(adapter.empty());
        QVERIFY(data.isEmpty());
        QCOMPARE(removedSpy.size(), 1);
        QCOMPARE(removedSpy.at(0).at(1).toInt(), 0);
        QCOMPARE(removedSpy.at(0).at(2).toInt(), 2);

        // clearing an empty model doesn't emit signals
        adapter.clear();
        QCOMPARE(removedSpy.size(), 1);
    }

    { // tree, clearing a branch, and then the whole tree
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        auto branch = adapter.at(1).children();
        branch.clear();
        QVERIFY(branch.empty());
        QVERIFY(!adapter.at(1).hasChildren());
        QCOMPARE(adapter.size(), 5);
        QCOMPARE(removedSpy.size(), 1);
        QCOMPARE(removedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(1, 0));

        adapter.clear();
        QVERIFY(adapter.empty());
        QVERIFY(tree.empty());
        QCOMPARE(removedSpy.size(), 2);
    }
}

void tst_QRangeModelAdapter::resize()
{
    { // list
        std::vector<int> data = {1, 2, 3};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy insertedSpy(adapter.model(), &QAbstractItemModel::rowsInserted);
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        adapter.resize(5);
        QCOMPARE(data, (std::vector<int>{1, 2, 3, 0, 0}));
        QCOMPARE(insertedSpy.size(), 1);
        QCOMPARE(insertedSpy.at(0).at(1).toInt(), 3);
        QCOMPARE(insertedSpy.at(0).at(2).toInt(), 4);

        adapter.resize(2);
        QCOMPARE(data, (std::vector<int>{1, 2}));
        QCOMPARE(removedSpy.size(), 1);
        QCOMPARE(removedSpy.at(0).at(1).toInt(), 2);
        QCOMPARE(removedSpy.at(0).at(2).toInt(), 4);

        adapter.resize(4, 7);
        QCOMPARE(data, (std::vector<int>{1, 2, 7, 7}));
        QCOMPARE(insertedSpy.size(), 2);

        adapter.resize(1, 7);
        QCOMPARE(data, (std::vector<int>{1}));
        QCOMPARE(removedSpy.size(), 2);

        // no change, no signals
        adapter.resize(1);
        adapter.resize(1, 7);
        QCOMPARE(insertedSpy.size(), 2);
        QCOMPARE(removedSpy.size(), 2);

        adapter.resize(0);
        QVERIFY(adapter.empty());
    }

    { // table with dynamic columns; new rows have the right number of columns
        auto data = m_data->tableOfNumbers;
        const auto columnCount = data.front().size();
        const auto oldSize = data.size();
        QRangeModelAdapter adapter(std::ref(data));

        adapter.resize(int(oldSize) + 2);
        QCOMPARE(data.size(), oldSize + 2);
        QCOMPARE(data.back().size(), columnCount);
    }

    { // tree branch
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        auto branch = adapter.at(1).children();
        branch.resize(1);
        QCOMPARE(branch.size(), 1);
        QCOMPARE(branch.front()->value(), u"2.1"_s);
        QCOMPARE(removedSpy.size(), 1);
        QCOMPARE(removedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(1, 0));

        branch.resize(3);
        QCOMPARE(branch.size(), 3);
        QCOMPARE(tree[1].childRows()->back().parentRow(), &tree[1]);
        QCOMPARE(adapter.size(), 5);
    }
}

void tst_QRangeModelAdapter::removeIf()
{
    { // list; one removal per contiguous run of matching rows
        std::vector<int> data = {0, 1, 2, 3, 4, 5, 6, 7};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        int calls = 0;
        const auto removed = adapter.removeIf([&calls](int value) {
            ++calls;
            return value == 1 || value == 2 || value == 5;
        });
        QCOMPARE(removed, 3);
        QCOMPARE(calls, 8);
        QCOMPARE(data, (std::vector<int>{0, 3, 4, 6, 7}));
        QCOMPARE(removedSpy.size(), 2);
        // removed from the back
        QCOMPARE(removedSpy.at(0).at(1).toInt(), 5);
        QCOMPARE(removedSpy.at(0).at(2).toInt(), 5);
        QCOMPARE(removedSpy.at(1).at(1).toInt(), 1);
        QCOMPARE(removedSpy.at(1).at(2).toInt(), 2);

        // no match, no signals
        QCOMPARE(adapter.removeIf([](int) { return false; }), 0);
        QCOMPARE(removedSpy.size(), 2);

        // all match, one signal
        QCOMPARE(adapter.removeIf([](int) { return true; }), 5);
        QVERIFY(adapter.empty());
        QCOMPARE(removedSpy.size(), 3);

        // empty model
        QCOMPARE(adapter.removeIf([](int) { return true; }), 0);
    }

    { // range without random access
        std::list<int> data = {0, 1, 2, 3, 4, 5, 6, 7, 8};
        QRangeModelAdapter adapter(std::ref(data));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        const auto removed = adapter.removeIf([](int value) {
            return value == 0 || value == 3 || value == 4 || value == 8;
        });
        QCOMPARE(removed, 4);
        QCOMPARE(data, (std::list<int>{1, 2, 5, 6, 7}));
        QCOMPARE(removedSpy.size(), 3);
        QCOMPARE(removedSpy.at(0).at(1).toInt(), 8);
        QCOMPARE(removedSpy.at(0).at(2).toInt(), 8);
        QCOMPARE(removedSpy.at(1).at(1).toInt(), 3);
        QCOMPARE(removedSpy.at(1).at(2).toInt(), 4);
        QCOMPARE(removedSpy.at(2).at(1).toInt(), 0);
        QCOMPARE(removedSpy.at(2).at(2).toInt(), 0);
    }

    { // table; the predicate gets the row
        auto data = m_data->vectorOfFixedColumns;
        const auto oldSize = data.size();
        QRangeModelAdapter adapter(std::ref(data));
        const auto removed = adapter.removeIf([](const std::tuple<int, QString> &row) {
            return std::get<0>(row) % 2 == 0;
        });
        QCOMPARE(data.size() + removed, oldSize);
        QVERIFY(removed > 0);
        for (const auto &row : data)
            QCOMPARE_NE(std::get<0>(row) % 2, 0);
    }

    { // tree branch, removing a row with children
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        auto branch = adapter.at(1).children();
        const auto removed = branch.removeIf([](const tree_row &row) {
            return row.value() != u"2.2"_s;
        });
        QCOMPARE(removed, 2);
        QCOMPARE(branch.size(), 1);
        QCOMPARE(branch.front()->value(), u"2.2"_s);
        QCOMPARE(tree[1].childRows()->front().parentRow(), &tree[1]);
        QCOMPARE(removedSpy.size(), 2);
        QCOMPARE(removedSpy.at(0).at(0).value<QModelIndex>(), adapter.index(1, 0));
        QCOMPARE(adapter.size(), 5);

        // a row without children
        removedSpy.clear();
        auto leaf = adapter.at(0).children();
        QVERIFY(!tree[0].childRows());
        QVERIFY(leaf.empty());
        bool called = false;
        QCOMPARE(leaf.removeIf([&called](const tree_row &) { called = true; return true; }), 0);
        QVERIFY(!called);
        QVERIFY(removedSpy.isEmpty());
    }
}

void tst_QRangeModelAdapter::removeAll()
{
    QList<QString> data = {u"a"_s, u"b"_s, u"a"_s, u"a"_s, u"c"_s};
    QRangeModelAdapter adapter(&data);
    QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

    QCOMPARE(adapter.removeAll(u"a"_s), 3);
    QCOMPARE(data, (QList<QString>{u"b"_s, u"c"_s}));
    QCOMPARE(removedSpy.size(), 2);

    // with a type that compares with the value type
    QCOMPARE(adapter.removeAll(QLatin1StringView("c")), 1);
    QCOMPARE(data, (QList<QString>{u"b"_s}));

    QCOMPARE(adapter.removeAll(u"x"_s), 0);
    QCOMPARE(removedSpy.size(), 3);
}

// Call through namespace-scope helpers, as within the test class, the erase()
// test function hides the erase() hidden friend from ADL.
template <typename Adapter, typename T>
static auto callErase(Adapter &adapter, const T &value)
{
    return erase(adapter, value);
}

template <typename Adapter, typename Predicate>
static auto callEraseIf(Adapter &adapter, Predicate pred)
{
    return erase_if(adapter, pred);
}

void tst_QRangeModelAdapter::freeErase()
{
    { // list
        QList<int> data = {0, 1, 2, 1, 3};
        QRangeModelAdapter adapter(&data);
        QSignalSpy removedSpy(adapter.model(), &QAbstractItemModel::rowsRemoved);

        QCOMPARE(callErase(adapter, 1), 2);
        QCOMPARE(data, (QList<int>{0, 2, 3}));
        QCOMPARE(removedSpy.size(), 2);

        QCOMPARE(callEraseIf(adapter, [](int value) { return value > 1; }), 2);
        QCOMPARE(data, (QList<int>{0}));
        QCOMPARE(removedSpy.size(), 3);
    }

    { // tree branch
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        auto branch = adapter.at(1).children();
        QCOMPARE(callEraseIf(branch, [](const tree_row &row) {
            return row.value().startsWith(u"2.1"_s);
        }), 1);
        QCOMPARE(branch.size(), 2);
        QCOMPARE(branch.front()->value(), u"2.2"_s);
    }
}

void tst_QRangeModelAdapter::moveRow()
{
    std::list<int> data = {0, 1, 2, 3, 4};
    QRangeModelAdapter adapter(&data);
    QVERIFY(adapter.moveRow(0, 4));
    QCOMPARE(data, (std::list<int>{1, 2, 3, 0, 4}));
}

void tst_QRangeModelAdapter::moveRows()
{
    std::list<int> data = {0, 1, 2, 3, 4};
    QRangeModelAdapter adapter(&data);
    QVERIFY(adapter.moveRows(3, 2, 0));
    QCOMPARE(data, (std::list<int>{3, 4, 0, 1, 2}));
}

void tst_QRangeModelAdapter::insertColumn()
{
    std::vector<std::vector<QString>> table = {
        {"1"},
        {"11"},
        {"21"}
    };
    QRangeModelAdapter adapter(std::ref(table));
    QVERIFY(adapter.insertColumn(0));

    QCOMPARE(table, (std::vector<std::vector<QString>>{
        {"", "1"},
        {"", "11"},
        {"", "21"}
    }));

    QVERIFY(adapter.insertColumn(2, u"100"_s));
    QCOMPARE(table, (std::vector<std::vector<QString>>{
        {"", "1", "100"},
        {"", "11", "100"},
        {"", "21", "100"}
    }));

    QVERIFY(adapter.insertColumn(1, QList<QString>{
        "one", "eleven"
    }));
    QCOMPARE(table, (std::vector<std::vector<QString>>{
        {"", "one", "1", "100"},
        {"", "eleven", "11", "100"},
        {"", "one", "21", "100"}
    }));
}

void tst_QRangeModelAdapter::insertColumns()
{
    { // with insert(range)
        std::vector<std::vector<int>> table = {
            {0},
            {10},
            {20}
        };
        QRangeModelAdapter adapter(std::ref(table));
        QVERIFY(adapter.insertColumns(1, QList{1, 2}));
        QCOMPARE(table, (std::vector<std::vector<int>>{
            {0, 1, 2},
            {10, 1, 2},
            {20, 1, 2}
        }));
    }

    { // without insert(range)
        QList<QList<int>> table = {
            {0},
            {10},
            {20}
        };

        QRangeModelAdapter adapter(std::ref(table));
        QVERIFY(adapter.insertColumns(1, QList{1, 2}));
        QCOMPARE(table, (QList<QList<int>>{
            {0, 1, 2},
            {10, 1, 2},
            {20, 1, 2}
        }));

        QVERIFY(adapter.insertColumns(0, QList<QList<int>>{
            {-2, -1},
            {-12, -11}
        }));

        QCOMPARE(table, (QList<QList<int>>{
            {-2, -1, 0, 1, 2},
            {-12, -11, 10, 1, 2},
            {-2, -1, 20, 1, 2}
        }));
    }
}

void tst_QRangeModelAdapter::removeColumn()
{
    {
        QList<QList<QString>> table = {
            {"1"},
            {"11"},
            {"21"}
        };
        QRangeModelAdapter adapter(&table);
        QVERIFY(adapter.removeColumn(0));
        QVERIFY(!adapter.removeColumn(0));
        QCOMPARE(table, (QList<QList<QString>>{{}, {}, {}}));
    }
    {
        QList<QList<QString>> table = {
            {"01", "02"},
            {"11", "12"},
            {"21", "22"}
        };
        QRangeModelAdapter adapter(&table);
        QVERIFY(adapter.removeColumn(1));
        QCOMPARE(table, (QList<QList<QString>>{
            {"01"},
            {"11"},
            {"21"}
        }));
    }
}

void tst_QRangeModelAdapter::removeColumns()
{
    {
        QList<QList<QString>> table = {
            {"1"},
            {"11"},
            {"21"}
        };
        QRangeModelAdapter adapter(&table);
        QVERIFY(!adapter.removeColumns(0, 5));
        QVERIFY(adapter.removeColumns(0, 1));
        QCOMPARE(table, (QList<QList<QString>>{{}, {}, {}}));
    }
    {
        QList<QList<QString>> table = {
            {"01", "02"},
            {"11", "12"},
            {"21", "22"}
        };
        QRangeModelAdapter adapter(&table);
        QVERIFY(adapter.removeColumns(0, 2));
        QCOMPARE(table, (QList<QList<QString>>{{}, {}, {}}));
    }
    {
        QList<QList<QString>> table = {
            {"01", "02", "03", "04"},
            {"11", "12", "13", "14"},
            {"21", "22", "23", "24"}
        };
        QRangeModelAdapter adapter(&table);
        QVERIFY(adapter.removeColumns(1, 2));
        QCOMPARE(table, (QList<QList<QString>>{
            {"01", "04"},
            {"11", "14"},
            {"21", "24"}
        }));
    }
}

void tst_QRangeModelAdapter::moveColumn()
{
    QList<QList<QString>> table = {
        {"01", "02", "03", "04"},
        {"11", "12", "13", "14"},
        {"21", "22", "23", "24"}
    };
    QRangeModelAdapter adapter(&table);
    QVERIFY(adapter.moveColumn(0, 2));
    QCOMPARE(table, (QList<QList<QString>>{
        {"02", "01", "03", "04"},
        {"12", "11", "13", "14"},
        {"22", "21", "23", "24"}
    }));
}

void tst_QRangeModelAdapter::moveColumns()
{
    std::vector<std::vector<int>> table = {
        {1, 2, 3, 4},
        {11, 12, 13, 14},
        {21, 22, 23, 24}
    };
    QRangeModelAdapter adapter(&table);
    adapter.moveColumns(0, 2, 3);
    QCOMPARE(table, (std::vector<std::vector<int>>{
        {3, 1, 2, 4},
        {13, 11, 12, 14},
        {23, 21, 22, 24}
    }));
}

QTEST_MAIN(tst_QRangeModelAdapter)
void tst_QRangeModelAdapter::sortRows()
{
    const QStringList layoutSignals = {u"layoutAboutToBeChanged"_s, u"layoutChanged"_s};
    const auto emittedSignals = [](const auto &spies) {
        QStringList result;
        for (const auto &spy : spies) {
            if (!spy->isEmpty())
                result << QString::fromLatin1(spy->signal()).section(u'(', 0, 0);
        }
        return result;
    };
    const auto spyOnModel = [](QAbstractItemModel *model) {
        std::vector<std::unique_ptr<QSignalSpy>> spies;
        spies.emplace_back(std::make_unique<QSignalSpy>(model, &QAbstractItemModel::dataChanged));
        spies.emplace_back(std::make_unique<QSignalSpy>(model,
                                                        &QAbstractItemModel::layoutAboutToBeChanged));
        spies.emplace_back(std::make_unique<QSignalSpy>(model, &QAbstractItemModel::layoutChanged));
        return spies;
    };

    { // list
        std::vector<int> data = {5, 3, 9, 1, 7, 2, 8, 6, 4, 0};
        QRangeModelAdapter adapter(std::ref(data));
        const auto spies = spyOnModel(adapter.model());
        const QPersistentModelIndex nine = adapter.index(2);
        const QPersistentModelIndex zero = adapter.index(9);

        adapter.sort();
        QCOMPARE(data, (std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9}));
        QCOMPARE(emittedSignals(spies), layoutSignals);
        // persistent indexes follow the items
        QCOMPARE(nine.row(), 9);
        QCOMPARE(nine.data(Qt::RangeModelAdapterRole), 9);
        QCOMPARE(zero.row(), 0);

        adapter.sort(0, Qt::DescendingOrder);
        QCOMPARE(data, (std::vector<int>{9, 8, 7, 6, 5, 4, 3, 2, 1, 0}));
        QCOMPARE(nine.row(), 0);
        QCOMPARE(zero.row(), 9);
    }

    { // table, by column
        using Row = std::vector<int>;
        std::vector<Row> data = {{1, 30}, {2, 10}, {3, 20}};
        QRangeModelAdapter adapter(std::ref(data));
        const QPersistentModelIndex cell = adapter.index(0, 1);
        adapter.sort(1);
        QCOMPARE(data, (std::vector<Row>{{2, 10}, {3, 20}, {1, 30}}));
        QCOMPARE(cell.row(), 2);
        QCOMPARE(cell.column(), 1);
        QCOMPARE(cell.data(), 30);
    }

    { // tree, with move-only rows; the children are sorted as well
        auto tree = createValueTree();
        QRangeModelAdapter adapter(std::ref(tree));
        const auto spies = spyOnModel(adapter.model());
        const QModelIndex branch = adapter.index(1, 0);
        const QPersistentModelIndex persistentBranch = branch;
        const QPersistentModelIndex child = adapter.model()->index(0, 0, branch);
        QCOMPARE(child.data().toString(), u"2.1"_s);

        adapter.sort(0, Qt::DescendingOrder);
        QStringList values;
        for (const tree_row &row : tree)
            values << row.value();
        QCOMPARE(values, (QStringList{u"5"_s, u"4"_s, u"3"_s, u"2"_s, u"1"_s}));
        QCOMPARE(emittedSignals(spies), layoutSignals);
        QCOMPARE(persistentBranch.row(), 3);
        QCOMPARE(child.parent(), QModelIndex(persistentBranch));
        QCOMPARE(child.row(), 2);
        QCOMPARE(child.data().toString(), u"2.1"_s);
        for (const tree_row &row : tree) {
            if (row.childRows()) {
                for (const tree_row &grandChild : *row.childRows())
                    QCOMPARE(grandChild.parentRow(), &row);
            }
        }
    }
}

#include "moc_tst_qrangemodeladapter.cpp"
