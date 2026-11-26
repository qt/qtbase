// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include "libs.h"

int midBValue()
{
    return baseValue() + midCHelper();
}

QString midBResource()
{
    return readResource(QStringLiteral(":/mid_b/mid_b.txt"));
}
