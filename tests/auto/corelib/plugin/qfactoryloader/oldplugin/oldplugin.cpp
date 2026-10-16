// Copyright (C) 2026 Intel Corporation.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

// Include first the stuff that will #error out if we change the version
#include <QtCore/qdatastream.h>
#include <QtCore/qobject.h>
#include <QtCore/qstring.h>

// Now pretend this plugin was built against an older Qt (minor version 0). An
// older plugin is still loadable, but it is a worse version match than a
// later-version plugin.
#undef QT_VERSION_MINOR
#define QT_VERSION_MINOR 0
#include "oldplugin.h"

static_assert(QPluginMetaData::Header{}.qt_minor_version == 0,
              "the Qt-version faking trick did not take effect");

QString OldPlugin::pluginName() const
{
    return QLatin1String("OldPlugin");
}

PluginInterface2 *OldPlugin::create(const QString &key)
{
    Q_UNUSED(key);
    return this;
}

#include "moc_oldplugin.cpp"
