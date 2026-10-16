// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
#include <QtCore/qstring.h>
#include "plugin2.h"

QString Plugin2::pluginName() const
{
    return QLatin1String("Plugin2 ok");
}

PluginInterface2 *Plugin2::create(const QString &key)
{
    Q_UNUSED(key);
    return this;
}

#include "moc_plugin2.cpp"
