// Copyright (C) 2026 Intel Corporation.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
#include <QtCore/qstring.h>
#include "badplugin2.h"
#include "missinglib.h"

// Calls into the helper library so that badplugin2 records a link-time
// dependency on it. This library won't be found at load time.
QString BadPlugin2::pluginName() const
{
    return QString::number(qt_qfactoryloader_missing_lib_symbol());
}

PluginInterface2 *BadPlugin2::create(const QString &key)
{
    Q_UNUSED(key);
    return this;
}

#include "moc_badplugin2.cpp"
