// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#ifndef TESTPLUGIN_H
#define TESTPLUGIN_H

#include <QtCore/qobject.h>
#include <QtCore/qstring.h>

class TestPlugin : public QObject
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.Test.QtLinkDeduplication")

public:
    Q_INVOKABLE int value() const;
    Q_INVOKABLE QString resources() const;
};

#endif // TESTPLUGIN_H
