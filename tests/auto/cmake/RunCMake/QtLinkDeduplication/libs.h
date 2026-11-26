// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#ifndef LIBS_H
#define LIBS_H

#include <QtCore/qfile.h>
#include <QtCore/qglobal.h>
#include <QtCore/qstring.h>

#ifdef TEST_LIBS_SHARED
#  ifdef BUILD_BASE
#    define BASE_EXPORT Q_DECL_EXPORT
#  else
#    define BASE_EXPORT Q_DECL_IMPORT
#  endif
#  ifdef BUILD_MID_A
#    define MID_A_EXPORT Q_DECL_EXPORT
#  else
#    define MID_A_EXPORT Q_DECL_IMPORT
#  endif
#else
#  define BASE_EXPORT
#  define MID_A_EXPORT
#endif

// Returns the contents of the given resource file, or an error message if it can't be read.
inline QString readResource(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QStringLiteral("cannot open ") + path;
    return QString::fromUtf8(file.readAll()).trimmed();
}

BASE_EXPORT int baseValue();
BASE_EXPORT QString baseResource();

MID_A_EXPORT int midAValue();
MID_A_EXPORT QString midAResource();

// mid_b and mid_c are always static libraries that depend on each other. The helpers are in
// separate source files, so that a linker that processes archives in order needs to see each
// archive twice.
int midBValue(); // Uses midCHelper().
int midBHelper();
QString midBResource();

int midCValue(); // Uses midBHelper().
int midCHelper();
QString midCResource();

#endif // LIBS_H
