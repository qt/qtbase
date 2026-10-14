// Copyright (C) 2026 Intel Corporation.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
#ifndef MISSINGLIB_H
#define MISSINGLIB_H

#include <QtCore/qglobal.h>

#if defined(MISSINGLIB_LIBRARY)
#  define MISSINGLIB_EXPORT Q_DECL_EXPORT
#else
#  define MISSINGLIB_EXPORT Q_DECL_IMPORT
#endif

MISSINGLIB_EXPORT int qt_qfactoryloader_missing_lib_symbol();

#endif // MISSINGLIB_H
