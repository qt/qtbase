// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
#ifndef THEPLUGIN_H
#define THEPLUGIN_H

#include <QtCore/qobject.h>
#include <QtCore/qplugin.h>
#include "plugininterface2.h"

class Plugin2 : public QObject, public PluginInterface2, public FactoryInterface2
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.autotests.plugininterface2" FILE "plugin2.json")
    Q_INTERFACES(PluginInterface2 FactoryInterface2)

public:
    QString pluginName() const override;
    PluginInterface2 *create(const QString &key) override;
};

#endif // THEPLUGIN_H
