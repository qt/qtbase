// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include "libs.h"

int baseValue()
{
    return 1;
}

QString baseResource()
{
    return readResource(QStringLiteral(":/base/base.txt"));
}
