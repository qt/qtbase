// Copyright (C) 2026 Intel Corporation.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
#include <QtCore/qstring.h>
#include "badplugin.h"

// An undefined, imported data symbol. Because it is a variable (not a
// function), the dynamic linker must resolve it when the plugin is loaded,
// even with lazy binding. It is defined nowhere, so dlopen() of this plugin
// fails with an unresolved-symbol error.
extern "C" Q_DECL_IMPORT int qt_qfactoryloader_missing_symbol;

QString BadPlugin::pluginName() const
{
    return QString::number(qt_qfactoryloader_missing_symbol);
}

PluginInterface2 *BadPlugin::create(const QString &key)
{
    Q_UNUSED(key);
    return this;
}

#include "moc_badplugin.cpp"
