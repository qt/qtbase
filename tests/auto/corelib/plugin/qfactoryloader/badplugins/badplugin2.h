// Copyright (C) 2026 Intel Corporation.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
#ifndef BADPLUGIN2_H
#define BADPLUGIN2_H

#include <QtCore/qobject.h>
#include <QtCore/qplugin.h>
#include "../plugin2/plugininterface2.h"

// Advertises the same IID as plugin2, so a QFactoryLoader for PluginInterface2
// finds both. This one, however, fails to load at runtime because it links a
// helper library that is not on the runtime search path (see badplugin2.cpp).
class BadPlugin2 : public QObject, public PluginInterface2, public FactoryInterface2
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.autotests.plugininterface2" FILE "badplugin2.json")
    Q_INTERFACES(PluginInterface2 FactoryInterface2)

public:
    QString pluginName() const override;
    PluginInterface2 *create(const QString &key) override;
};

#endif // BADPLUGIN2_H
