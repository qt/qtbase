// Copyright (C) 2026 Intel Corporation.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
#ifndef BADPLUGIN_H
#define BADPLUGIN_H

#include <QtCore/qobject.h>
#include <QtCore/qplugin.h>
#include "../plugin2/plugininterface2.h"

// Advertises the same IID as plugin2, so a QFactoryLoader for PluginInterface2
// finds both. This one, however, fails to load at runtime (see badplugin.cpp).
class BadPlugin : public QObject, public PluginInterface2, public FactoryInterface2
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.autotests.plugininterface2" FILE "badplugin.json")
    Q_INTERFACES(PluginInterface2 FactoryInterface2)

public:
    QString pluginName() const override;
    PluginInterface2 *create(const QString &key) override;
};

#endif // BADPLUGIN_H
