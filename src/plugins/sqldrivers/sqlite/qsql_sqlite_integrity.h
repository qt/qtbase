// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// Qt-Security score:significant reason:default

#ifndef QSQL_SQLITE_INTEGRITY_H
#define QSQL_SQLITE_INTEGRITY_H

// Forced into the bundled SQLite on INTEGRITY, which lacks some POSIX functions.

#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

inline int getpagesize(void)
{
    return sysconf(_SC_PAGESIZE);
}

// INTEGRITY has no users.
inline uid_t geteuid(void)
{
    return 0;
}

inline uid_t getuid(void)
{
    return 0;
}

#define PATH_MAX 1024

#endif // QSQL_SQLITE_INTEGRITY_H
