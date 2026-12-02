// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#define QT_SHAREDPOINTER_TRACK_POINTERS
#include <QtCore/qobject.h>
#include <QtCore/qsharedpointer.h>

#include <cstring>

struct Data
{
    int i = 0;
};

int main(int argc, char *argv[])
{
    if (argc != 2)
        return 2;

    if (std::strcmp(argv[1], "same-pointer") == 0) {
        Data *data = new Data;
        QSharedPointer<Data> ptr1(data);
        QSharedPointer<Data> ptr2(data);
    } else if (std::strcmp(argv[1], "same-pointer-to-qobject") == 0) {
        QObject *obj = new QObject;
        QSharedPointer<QObject> ptr1(obj);
        QSharedPointer<QObject> ptr2(obj);
    } else if (std::strcmp(argv[1], "re-creation") == 0) {
        Data *data = new Data;
        QSharedPointer<Data> ptr1(data);
        ptr1 = QSharedPointer<Data>(data);
    } else {
        return 2;
    }
    return 0;
}
