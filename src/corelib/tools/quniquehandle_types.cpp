// Copyright (C) 2024 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// Qt-Security score:significant reason:default

#include <QtCore/private/quniquehandle_types_p.h>

#include <stdio.h>

#ifdef Q_OS_WIN
#  include <QtCore/qt_windows.h>
#  include <io.h>
#endif

#ifdef Q_OS_UNIX
#  include <QtCore/private/qcore_unix_p.h> // for qt_safe_close
#endif

QT_BEGIN_NAMESPACE

namespace QtUniqueHandleTraits {

#ifdef Q_OS_WIN

bool InvalidHandleTraits::close(Type handle) noexcept
{
    return ::CloseHandle(handle);
}

bool NullHandleTraits::close(Type handle) noexcept
{
    return ::CloseHandle(handle);
}

#endif

bool FileDescriptorHandleTraits::close(Type handle)
{
    // not noexcept because close() is a POSIX cancellation point
#ifdef Q_OS_WIN
    return ::_close(handle) == 0;
#else
    return qt_safe_close(handle) == 0;
#endif
}

bool FILEHandleTraits::close(Type handle)
{
    // not noexcept because fclose() is a POSIX cancellation point
    return ::fclose(handle);
}

} // namespace QtUniqueHandleTraits

QT_END_NAMESPACE
