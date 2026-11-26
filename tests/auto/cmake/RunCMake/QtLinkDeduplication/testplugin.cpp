// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include "testplugin.h"
#include "libs.h"

int TestPlugin::value() const
{
    return midBValue() + baseValue() + 10000;
}

QString TestPlugin::resources() const
{
    return readResource(QStringLiteral(":/plugin/plugin.txt")) + QLatin1Char(';')
            + midBResource() + QLatin1Char(';') + baseResource();
}
