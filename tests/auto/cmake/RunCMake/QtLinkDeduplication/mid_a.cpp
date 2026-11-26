// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include "libs.h"

int midAValue()
{
    return baseValue() + 10;
}

QString midAResource()
{
    return readResource(QStringLiteral(":/mid_a/mid_a.txt"));
}
