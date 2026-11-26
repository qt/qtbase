// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include "libs.h"

int midCValue()
{
    return baseValue() + midBHelper();
}

QString midCResource()
{
    return readResource(QStringLiteral(":/mid_c/mid_c.txt"));
}
