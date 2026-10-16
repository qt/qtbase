// Copyright (C) 2026 Intel Corporation.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
#ifndef OLDPLUGIN_H
#define OLDPLUGIN_H

#include <QtCore/qobject.h>
#include <QtCore/qplugin.h>
#include "../plugin2/plugininterface2.h"

// Advertises the same IID and the same "factory" key as plugin2, but its
// metadata claims an older Qt version (see oldplugin.cpp). It loads fine
// (older plugins are forward-compatible).
class OldPlugin : public QObject, public PluginInterface2, public FactoryInterface2
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.autotests.plugininterface2" FILE "oldplugin.json")
    Q_INTERFACES(PluginInterface2 FactoryInterface2)

public:
    QString pluginName() const override;
    PluginInterface2 *create(const QString &key) override;
};

#endif // OLDPLUGIN_H
