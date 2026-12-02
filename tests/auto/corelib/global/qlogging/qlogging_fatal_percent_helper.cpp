// Copyright (C) 2026 Klarälvdalens Datakonsult AB, a KDAB Group company, info@kdab.com, author Giuseppe D'Angelo <giuseppe.dangelo@kdab.com>
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QCoreApplication>
#include <QtLogging>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    qFatal("%s", "do not crash with substitutions: %s %n %d");
}
