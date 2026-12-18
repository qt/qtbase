// Copyright (C) 2021 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QTest>

#include <qcoreapplication.h>
#include <qdebug.h>
#include <qdirlisting.h>
#include <qfileinfo.h>
#if QT_CONFIG(process)
#include <QProcess>
#endif
#include <qstringlist.h>
#include <QSet>
#include <QString>
#include <QScopeGuard>

#include <QtCore/private/qdir_p.h>
#include <QtCore/private/qfsfileengine_p.h>

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

#if defined(Q_OS_VXWORKS) || defined(Q_OS_HARMONY)
#define Q_NO_SYMLINKS
#endif

#include "../../../../shared/filesystem.h"

#ifdef Q_OS_ANDROID
#include <QStandardPaths>
#endif

#include <algorithm>

using namespace Qt::StringLiterals;

Q_DECLARE_METATYPE(QDirListing::IteratorFlags)

using ItFlag = QDirListing::IteratorFlag;

class tst_QDirListing : public QObject
{
    Q_OBJECT

    bool uncServerAvailable = false;

private: // convenience functions
    QStringList createdDirectories;
    QStringList createdFiles;

    QDir currentDir;
    bool createDirectory(const QString &dirName)
    {
        if (currentDir.mkdir(dirName)) {
            createdDirectories.prepend(dirName);
            return true;
        }
        return false;
    }

    bool createFile(const QString &fileName)
    {
        QFile file(fileName);
        return file.open(QIODevice::WriteOnly);
    }

    bool createLink(const QString &destination, const QString &linkName)
    {
        if (QFile::link(destination, linkName)) {
            createdFiles << linkName;
            return true;
        }
        return false;
    }

    bool createJunction(const QString &destination, const QString &junction)
    {
#ifdef Q_OS_WIN
        struct MountPointBuffer {
            DWORD  ReparseTag;
            WORD   ReparseDataLength;
            WORD   Reserved;
            WORD   SubstituteNameOffset;
            WORD   SubstituteNameLength;
            WORD   PrintNameOffset;
            WORD   PrintNameLength;
            WCHAR  PathBuffer[1];
        };

        const std::wstring base = QDir::toNativeSeparators(m_dataDir->path()).toStdWString();
        const std::wstring dest = L"\\??\\" + base + L"\\" + QDir::toNativeSeparators(destination).toStdWString();
        const std::wstring jnct = base + L"\\" + QDir::toNativeSeparators(junction).toStdWString();

        // Create the directory that will become the junction
        if (!CreateDirectoryW(jnct.c_str(), nullptr))
            return false;

        // The directory is created - add it to the list
        createdDirectories.prepend(junction);

        // Open it without following reparse points
        HANDLE h = CreateFileW(jnct.c_str(),
                               GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr,
                               OPEN_EXISTING,
                               FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS,
                               nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;

        // Build the reparse data buffer
        size_t subNameLen  = dest.size() * sizeof(WCHAR);   // no null terminator
        size_t printNameLen = 0;                            // empty print name is fine
        size_t bufSize = offsetof(MountPointBuffer, PathBuffer)
                + subNameLen + sizeof(WCHAR)           // substitute name + null
                + printNameLen + sizeof(WCHAR);        // print name + null

        std::vector<char> buf(bufSize, 0);
        auto* rdb = reinterpret_cast<MountPointBuffer*>(buf.data());

        rdb->ReparseTag        = IO_REPARSE_TAG_MOUNT_POINT;
        rdb->ReparseDataLength = static_cast<WORD>(bufSize - offsetof(MountPointBuffer, SubstituteNameOffset));
        rdb->SubstituteNameOffset = 0;
        rdb->SubstituteNameLength = static_cast<WORD>(subNameLen);
        rdb->PrintNameOffset   = static_cast<WORD>(subNameLen + sizeof(WCHAR));
        rdb->PrintNameLength   = 0;

        memcpy(rdb->PathBuffer, dest.c_str(), subNameLen);
        // null terminators already zeroed by vector constructor

        DWORD bytesReturned = 0;
        bool ok = DeviceIoControl(
                h,
                FSCTL_SET_REPARSE_POINT,
                buf.data(), static_cast<DWORD>(bufSize),
                nullptr, 0,
                &bytesReturned,
                nullptr
                );
        CloseHandle(h);
        return ok;
#else
        Q_UNUSED(destination);
        Q_UNUSED(junction);
        return false;
#endif
    }

    bool removeJunction(const QString &junction)
    {
#ifdef Q_OS_WIN
        const std::wstring base = QDir::toNativeSeparators(m_dataDir->path()).toStdWString();
        const std::wstring jnct = base + L"\\" + QDir::toNativeSeparators(junction).toStdWString();

        // Open without following the reparse point
        HANDLE h = CreateFileW(jnct.c_str(),
                               GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr,
                               OPEN_EXISTING,
                               FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS,
                               nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;

        // To delete a reparse point, DeviceIoControl with FSCTL_DELETE_REPARSE_POINT
        // needs a REPARSE_GUID_DATA_BUFFER with just the tag set
        REPARSE_GUID_DATA_BUFFER rdb = {};
        rdb.ReparseTag = IO_REPARSE_TAG_MOUNT_POINT;

        DWORD bytesReturned = 0;
        bool ok = DeviceIoControl(
                h,
                FSCTL_DELETE_REPARSE_POINT,
                &rdb, REPARSE_GUID_DATA_BUFFER_HEADER_SIZE,
                nullptr, 0,
                &bytesReturned,
                nullptr
                );
        CloseHandle(h);

        if (!ok)
            return false;

        // Now it's a plain empty directory
        return RemoveDirectoryW(jnct.c_str());
#else
        Q_UNUSED(junction);
        return false;
#endif
    }

private slots:
    void initTestCase();
    void constructorsAndAssignment();
    void iterateRelativeDirectory_data();
    void iterateRelativeDirectory();
    void iterateResource_data();
    void iterateResource();
    void stopLinkLoop();
    void stopLinkLoopVisitOnce();
    void windowsJunctionLoop();
#ifdef QT_BUILD_INTERNAL
    void engineWithNoIterator();
    void testQFsFileEngineIterator_data() { iterateRelativeDirectory_data(); }
    void testQFsFileEngineIterator();
#endif
    void absoluteFilePathsFromRelativeIteratorPath();
    void recurseWithFilters() const;
    void longPath();
    void dirorder();
    void relativePaths();
    void dotNameFilters_data();
    void dotNameFilters();
#if defined(Q_OS_WIN)
    void uncPaths_data();
    void uncPaths();
#endif
#ifndef Q_OS_WIN
    void hidden_data();
    void hidden();
    void inaccessibleDir_data();
    void inaccessibleDir();
#endif
#ifdef Q_OS_LINUX
    void bindMountDuplicateId_data();
    void bindMountDuplicateId();
#endif

    void withStdAlgorithms();
    void debugStreamOperator_data();
    void debugStreamOperator();
private:
    QSharedPointer<QTemporaryDir> m_dataDir;
};

void tst_QDirListing::initTestCase()
{
    QString testdata_dir;
#ifdef Q_OS_ANDROID
    testdata_dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QString resourceSourcePath = QStringLiteral(":/testdata");
    for (const auto &dirEntry : QDirListing(resourceSourcePath, ItFlag::Recursive)) {
        if (!dirEntry.isDir()) {
            const QString &filePath = dirEntry.filePath();
            QString destination = testdata_dir + QLatin1Char('/')
                                  + filePath.sliced(resourceSourcePath.length());
            QFileInfo destinationFileInfo(destination);
            if (!destinationFileInfo.exists()) {
                QDir().mkpath(destinationFileInfo.path());
                if (!QFile::copy(filePath, destination))
                    qWarning("Failed to copy %s", qPrintable(filePath));
            }
        }

    }

    testdata_dir += QStringLiteral("/entrylist");
#elif defined(BUILTIN_TESTDATA)
    m_dataDir = QEXTRACTTESTDATA("/testdata");
    QVERIFY2(!m_dataDir.isNull(), qPrintable("Could not extract test data"));
    testdata_dir = m_dataDir->path();
#else
    m_dataDir.reset(new QTemporaryDir);
    testdata_dir = m_dataDir->path();
#endif

    QVERIFY(!testdata_dir.isEmpty());
    // Must call QDir::setCurrent() here because all the tests that use relative
    // paths depend on that.
    QVERIFY2(QDir::setCurrent(testdata_dir), qPrintable("Could not chdir to " + testdata_dir));

    createDirectory("entrylist");
    createDirectory("entrylist/directory");
    createFile("entrylist/file");
    createFile("entrylist/writable");
    createFile("entrylist/directory/dummy");

    createDirectory("recursiveDirs");
    createDirectory("recursiveDirs/dir1");
    createFile("recursiveDirs/textFileA.txt");
    createFile("recursiveDirs/dir1/aPage.html");
    createFile("recursiveDirs/dir1/textFileB.txt");

    createDirectory("foo");
    createDirectory("foo/bar");
    createFile("foo/bar/readme.txt");

    createDirectory("empty");

#ifndef Q_NO_SYMLINKS
#  if defined(Q_OS_WIN)
    // ### Sadly, this is a platform difference right now.
    createLink("entrylist/file", "entrylist/linktofile.lnk");
    createLink("entrylist/directory", "entrylist/linktodirectory.lnk");
    createLink("entrylist/nothing", "entrylist/brokenlink.lnk");
#  else
    createLink("file", "entrylist/linktofile.lnk");
    createLink("directory", "entrylist/linktodirectory.lnk");
    createLink("nothing", "entrylist/brokenlink.lnk");
#  endif
#endif

#ifdef Q_OS_WIN
    // "When used with directories, _access determines only whether the specified directory exists"
    if (_waccess(qUtf16Printable("//" + QTest::uncServerName() + "/testshare"), 0) == 0)
        uncServerAvailable = true;
#else
    createDirectory("hiddenDirs_hiddenFiles");
    createFile("hiddenDirs_hiddenFiles/normalFile");
    createFile("hiddenDirs_hiddenFiles/.hiddenFile");
    createDirectory("hiddenDirs_hiddenFiles/normalDirectory");
    createDirectory("hiddenDirs_hiddenFiles/.hiddenDirectory");
    createFile("hiddenDirs_hiddenFiles/normalDirectory/normalFile");
    createFile("hiddenDirs_hiddenFiles/normalDirectory/.hiddenFile");
    createFile("hiddenDirs_hiddenFiles/.hiddenDirectory/normalFile");
    createFile("hiddenDirs_hiddenFiles/.hiddenDirectory/.hiddenFile");
    createDirectory("hiddenDirs_hiddenFiles/normalDirectory/subdir");
    createDirectory("hiddenDirs_hiddenFiles/normalDirectory/.hidden-subdir");
    createDirectory("hiddenDirs_hiddenFiles/.hiddenDirectory/subdir");
    createDirectory("hiddenDirs_hiddenFiles/.hiddenDirectory/.hidden-subdir");
#endif
}

void tst_QDirListing::constructorsAndAssignment()
{
    using F = QDirListing::IteratorFlag;
    const QString path = "entrylist"_L1;
    const auto flags = QDirListing::IteratorFlags{F::IncludeDotAndDotDot | F::IncludeHidden};
    const QStringList nameFilters = {"*.cpp"_L1, "*.h"_L1};
    {
        const QDirListing dl{path, flags};
        QCOMPARE_EQ(dl.iteratorPath(), path);
        QCOMPARE_EQ(dl.iteratorFlags(), flags);
        QVERIFY(dl.nameFilters().isEmpty());
    }
    {
        const QDirListing dl{path, nameFilters, flags};
        QCOMPARE_EQ(dl.iteratorPath(), path);
        QCOMPARE_EQ(dl.iteratorFlags(), flags);
        QCOMPARE_EQ(dl.nameFilters(), nameFilters);
    }
    {
        QDirListing other{path, nameFilters, flags};
        QDirListing dl{std::move(other)};
        QCOMPARE_EQ(dl.iteratorPath(), path);
        QCOMPARE_EQ(dl.iteratorFlags(), flags);
        QCOMPARE_EQ(dl.nameFilters(), nameFilters);
    }
    {
        QDirListing dl{"foo"_L1};
        QDirListing other{path, nameFilters, flags};
        dl = std::move(other);
        QCOMPARE_EQ(dl.iteratorPath(), path);
        QCOMPARE_EQ(dl.iteratorFlags(), flags);
        QCOMPARE_EQ(dl.nameFilters(), nameFilters);
    }
}

void tst_QDirListing::iterateRelativeDirectory_data()
{
    QTest::addColumn<QString>("dirName"); // relative from current path or abs
    QTest::addColumn<QDirListing::IteratorFlags>("flags");
    QTest::addColumn<QStringList>("nameFilters");
    QTest::addColumn<QStringList>("entries");

    const auto linkToFile = u"entrylist/linktofile.lnk"_s;
    const auto linkToDir = u"entrylist/linktodirectory.lnk"_s;
    const auto brokenLink = u"entrylist/brokenlink.lnk"_s;

    const QStringList allSymlinks = {
#ifndef Q_NO_SYMLINKS
        linkToFile,
        brokenLink,
        linkToDir,
#endif
    };

    const QStringList nonBrokenSymlinks = {
#ifndef Q_NO_SYMLINKS
        linkToFile,
        linkToDir,
#endif
    };

    using F = QDirListing::IteratorFlag;
    QTest::newRow("Default_Flag")
        << QString("entrylist") << QDirListing::IteratorFlags{F::Default}
        << QStringList("*")
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/writable"_L1,
        } + allSymlinks;

    QTest::newRow("IncludeDotAndDotDot")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::IncludeDotAndDotDot}
        << QStringList("*")
        << QStringList{
            "entrylist/."_L1,
            "entrylist/.."_L1,
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/writable"_L1,
        } + allSymlinks;

    QTest::newRow("Recursive-IncludeDotAndDotDot")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::Recursive | F::IncludeDotAndDotDot}
        << QStringList("*")
        << QStringList{
            "entrylist/."_L1,
            "entrylist/.."_L1,
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/directory/."_L1,
            "entrylist/directory/.."_L1,
            "entrylist/directory/dummy"_L1,
            "entrylist/writable"_L1,
        } + allSymlinks;

    QTest::newRow("Recursive")
        << QString("entrylist")
        << QDirListing::IteratorFlags(F::Recursive)
        << QStringList("*")
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/directory/dummy"_L1,
            "entrylist/writable"_L1,
        } + allSymlinks;

    QTest::newRow("IncludeBrokenSymlinks")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::IncludeBrokenSymlinks}
        << QStringList()
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/writable"_L1,
        } + allSymlinks;

    QTest::newRow("IncludeBrokenSymlinks-FilesOnly")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::IncludeBrokenSymlinks | F::FilesOnly}
        << QStringList()
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/writable"_L1,
#if !defined(Q_NO_SYMLINKS)
            brokenLink,
#endif
        };

    QTest::newRow("IncludeBrokenSymlinks-DirsOnly")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::IncludeBrokenSymlinks | F::DirsOnly}
        << QStringList()
        << QStringList{
            "entrylist/directory"_L1,
#if !defined(Q_NO_SYMLINKS)
            brokenLink,
#endif
        };

    QTest::newRow("ResolveSymlinks")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::ResolveSymlinks}
        << QStringList("*")
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/writable"_L1,
        } + nonBrokenSymlinks;

    QTest::newRow("ResolveSymlinks-IncludeBrokenSymlinks")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::ResolveSymlinks | F::IncludeBrokenSymlinks}
        << QStringList()
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/writable"_L1,
        } + allSymlinks;

    QTest::newRow("ResolveSymlinks-IncludeBrokenSymlinks-FilesOnly")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::ResolveSymlinks | F::IncludeBrokenSymlinks | F::FilesOnly}
        << QStringList()
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/writable"_L1,
#if !defined(Q_NO_SYMLINKS)
            linkToFile,
            brokenLink,
#endif
        };

    QTest::newRow("ResolveSymlinks-IncludeBrokenSymlinks-DirsOnly")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::ResolveSymlinks | F::IncludeBrokenSymlinks | F::DirsOnly}
        << QStringList()
        << QStringList{
            "entrylist/directory"_L1,
#if !defined(Q_NO_SYMLINKS)
            linkToDir,
            brokenLink,
#endif
        };

    QTest::newRow("Recursive-ResolveSymlinks")
        << QString("entrylist")
        << QDirListing::IteratorFlags(F::Recursive | F::ResolveSymlinks)
        << QStringList("*")
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/directory/dummy"_L1,
            "entrylist/writable"_L1,
        } + nonBrokenSymlinks;

    QTest::newRow("Recursive-ResolveSymlinks-IncludeBrokenSymlinks")
        << QString("entrylist")
        << QDirListing::IteratorFlags(F::Recursive | F::ResolveSymlinks | F::IncludeBrokenSymlinks)
        << QStringList()
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/directory/dummy"_L1,
            "entrylist/writable"_L1,
        } + allSymlinks;

    QTest::newRow("Recursive-ResolveSymlinks-IncludeBrokenSymlinks-FilesOnly")
        << QString("entrylist")
        << QDirListing::IteratorFlags(F::Recursive | F::ResolveSymlinks | F::IncludeBrokenSymlinks | F::FilesOnly)
        << QStringList()
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory/dummy"_L1,
            "entrylist/writable"_L1,
#if !defined(Q_NO_SYMLINKS)
            linkToFile,
            brokenLink,
#endif
        };

    QTest::newRow("Recursive-FilesOnly")
        << QString("entrylist")
        << QDirListing::IteratorFlags(F::Recursive | F::FilesOnly)
        << QStringList("*")
        << QStringList{
            "entrylist/directory/dummy"_L1,
            "entrylist/file"_L1,
            "entrylist/writable"_L1,
        };

    QTest::newRow("Recursive-FilesOnly-ResolveSymlinks")
        << QString("entrylist")
        << QDirListing::IteratorFlags(F::Recursive | F::FilesOnly | F::ResolveSymlinks)
        << QStringList("*")
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory/dummy"_L1,
            "entrylist/writable"_L1,
#ifndef Q_NO_SYMLINKS
            linkToFile,
#endif
        };

    QTest::newRow("Recursive-DirsOnly")
        << QString("entrylist")
        << QDirListing::IteratorFlags(F::Recursive | F::DirsOnly)
        << QStringList("*")
        << QStringList{ "entrylist/directory"_L1, };

    QTest::newRow("Recursive-DirsOnly-ResolveSymlinks")
        << QString("entrylist")
        << QDirListing::IteratorFlags(F::Recursive | F::DirsOnly | F::ResolveSymlinks)
        << QStringList("*")
        << QStringList{
            "entrylist/directory"_L1,
#ifndef Q_NO_SYMLINKS
            linkToDir,
#endif
        };

    QTest::newRow("FollowDirSymlinks")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::FollowDirSymlinks}
        << QStringList("*")
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/writable"_L1,
        } + allSymlinks;

    QTest::newRow("FollowDirSymlinks-Recursive")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::FollowDirSymlinks | F::Recursive}
        << QStringList("*")
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/directory/dummy"_L1,
            "entrylist/writable"_L1,
        } + allSymlinks;

    QTest::newRow("FollowDirSymlinks-Recursive-ResolveSymlinks")
        << QString("entrylist")
        << QDirListing::IteratorFlags{F::FollowDirSymlinks | F::Recursive | F::ResolveSymlinks}
        << QStringList("*")
        << QStringList{
            "entrylist/file"_L1,
            "entrylist/directory"_L1,
            "entrylist/directory/dummy"_L1,
            "entrylist/writable"_L1,
        } + nonBrokenSymlinks;

    QTest::newRow("empty-dir-IncludeDotAndDotDot")
        << QString("empty")
        << QDirListing::IteratorFlags{F::IncludeDotAndDotDot}
        << QStringList("*")
        << QStringList{
            "empty/."_L1,
            "empty/.."_L1
        };

        QTest::newRow("empty-dir-Default-Flag")
            << QString("empty") << QDirListing::IteratorFlags{}
            << QStringList("*")
            << QStringList();

    QTest::newRow("empty-path")
        << u""_s << QDirListing::IteratorFlags{F::IncludeHidden}
        << QStringList{} << QStringList{};
    QTest::newRow("missing-shortcut")
        << u"entrylist/missing.lnk"_s << QDirListing::IteratorFlags{F::IncludeHidden}
        << QStringList{} << QStringList{};

    QTest::newRow("Recursive-nameFilter")
        << u"entrylist"_s
        << QDirListing::IteratorFlags(F::Recursive)
        << QStringList{"dummy"_L1}
        << QStringList{"entrylist/directory/dummy"_L1};
}

void tst_QDirListing::iterateRelativeDirectory()
{
    QFETCH(QString, dirName);
    QFETCH(QDirListing::IteratorFlags, flags);
    QFETCH(QStringList, nameFilters);
    QFETCH(const QStringList, entries);

    const QDirListing lister(dirName, nameFilters, flags);

    if (nameFilters.isEmpty() || nameFilters == QStringList("*"_L1))
        QVERIFY(lister.nameFilters().isEmpty());
    else
        QCOMPARE_EQ(lister.nameFilters(), nameFilters);

    QCOMPARE(lister.iteratorFlags(), flags);
    QCOMPARE(lister.iteratorPath(), dirName);

    // If canonicalFilePath is empty (e.g. for broken symlinks), use absoluteFilePath()
    QStringList list;
    for (const auto &dirEntry : lister) {
        QString filePath = dirEntry.canonicalFilePath();
        list.emplace_back(!filePath.isEmpty()? filePath : dirEntry.absoluteFilePath());
    }

    // The order of items returned by QDirListing is not guaranteed.
    list.sort();

    QStringList sortedEntries;
    for (const QString &item : entries) {
        QFileInfo fi(item);
        QString filePath = fi.canonicalFilePath();
        sortedEntries.emplace_back(!filePath.isEmpty()? filePath : fi.absoluteFilePath());
    }
    sortedEntries.sort();

    QCOMPARE_EQ(list, sortedEntries);
}

void tst_QDirListing::iterateResource_data()
{
    QTest::addColumn<QString>("dirName"); // relative from current path or abs
    QTest::addColumn<QDirListing::IteratorFlags>("flags");
    QTest::addColumn<QStringList>("nameFilters");
    QTest::addColumn<QStringList>("entries");

    QTest::newRow("invalid") << QString::fromLatin1(":/testdata/burpaburpa")
                             << QDirListing::IteratorFlags{ItFlag::Default}
                             << QStringList{u"*"_s} << QStringList();

    QTest::newRow("qrc:/testdata") << u":/testdata/"_s << QDirListing::IteratorFlags{}
                                   << QStringList(QLatin1String("*"))
                                   << QStringList{u":/testdata/entrylist"_s};

    QTest::newRow("qrc:/testdata/entrylist")
        << u":/testdata/entrylist"_s
        << QDirListing::IteratorFlags{}
        << QStringList(QLatin1String("*"))
        << QStringList{u":/testdata/entrylist/directory"_s,
                       u":/testdata/entrylist/file"_s};

    QTest::newRow("qrc:/testdata recursive")
        << u":/testdata"_s
        << QDirListing::IteratorFlags(ItFlag::Recursive)
        << QStringList(QLatin1String("*"))
        << QStringList{u":/testdata/entrylist"_s,
                       u":/testdata/entrylist/directory"_s,
                       u":/testdata/entrylist/directory/dummy"_s,
                       u":/testdata/entrylist/file"_s};

#ifdef Q_OS_HARMONY
    QTest::newRow("rawfile invalid")
        << u"rawfile:/tst_qdirlisting/testdata/burpaburpa"_s
        << QDirListing::IteratorFlags{}
        << QStringList(QLatin1String("*"))
        << QStringList();
    QTest::newRow("rawfile:/tst_qdirlisting/testdata")
        << u"rawfile:/tst_qdirlisting/testdata/"_s
        << QDirListing::IteratorFlags{}
        << QStringList(QLatin1String("*"))
        << QStringList{
            u"rawfile:/tst_qdirlisting/testdata/entrylist"_s,
        };
    QTest::newRow("rawfile:/tst_qdirlisting/testdata/entrylist")
        << u"rawfile:/tst_qdirlisting/testdata/entrylist"_s
        << QDirListing::IteratorFlags{}
        << QStringList(QLatin1String("*"))
        << QStringList{
            u"rawfile:/tst_qdirlisting/testdata/entrylist/directory"_s,
            u"rawfile:/tst_qdirlisting/testdata/entrylist/file"_s,
        };
    QTest::newRow("rawfile:/tst_qdirlisting/testdata recursive")
        << u"rawfile:/tst_qdirlisting/testdata"_s
        << QDirListing::IteratorFlags(ItFlag::Recursive)
        << QStringList(QLatin1String("*"))
        << QStringList{
            u"rawfile:/tst_qdirlisting/testdata/entrylist"_s,
            u"rawfile:/tst_qdirlisting/testdata/entrylist/directory"_s,
            u"rawfile:/tst_qdirlisting/testdata/entrylist/directory/dummy"_s,
            u"rawfile:/tst_qdirlisting/testdata/entrylist/file"_s,
        };
#endif
}

void tst_QDirListing::iterateResource()
{
    QFETCH(QString, dirName);
    QFETCH(QDirListing::IteratorFlags, flags);
    QFETCH(QStringList, nameFilters);
    QFETCH(QStringList, entries);

    QStringList list;
    for (const auto &dirEntry : QDirListing(dirName, nameFilters, flags)) {
        QString dir = dirEntry.fileInfo().filePath();
        if (!dir.startsWith(":/qt-project.org"))
            list.emplace_back(std::move(dir));
    }

    list.sort();
    QStringList sortedEntries = entries;
    sortedEntries.sort();

    if (sortedEntries != list) {
        qDebug() << "ACTUAL:" << list;
        qDebug() << "EXPECTED:" << sortedEntries;
    }

    QCOMPARE(list, sortedEntries);
}

void tst_QDirListing::stopLinkLoop()
{
#ifdef Q_OS_WIN
    // ### Sadly, this is a platform difference right now.
    createLink(QDir::currentPath() + QLatin1String("/entrylist"), "entrylist/entrylist1.lnk");
    createLink("entrylist/.", "entrylist/entrylist2.lnk");
    createLink("entrylist/../entrylist/.", "entrylist/entrylist3.lnk");
    createLink("entrylist/..", "entrylist/entrylist4.lnk");
    createLink(QDir::currentPath() + QLatin1String("/entrylist"), "entrylist/directory/entrylist1.lnk");
    createLink("entrylist/.", "entrylist/directory/entrylist2.lnk");
    createLink("entrylist/../directory/.", "entrylist/directory/entrylist3.lnk");
    createLink("entrylist/..", "entrylist/directory/entrylist4.lnk");
#else
    createLink(QDir::currentPath() + QLatin1String("/entrylist"), "entrylist/entrylist1.lnk");
    createLink(".", "entrylist/entrylist2.lnk");
    createLink("../entrylist/.", "entrylist/entrylist3.lnk");
    createLink("..", "entrylist/entrylist4.lnk");
    createLink(QDir::currentPath() + QLatin1String("/entrylist"), "entrylist/directory/entrylist1.lnk");
    createLink(".", "entrylist/directory/entrylist2.lnk");
    createLink("../directory/.", "entrylist/directory/entrylist3.lnk");
    createLink("..", "entrylist/directory/entrylist4.lnk");
#endif

    constexpr auto flags = ItFlag::Recursive | ItFlag::FollowDirSymlinks;
    QDirListing dirIter(u"entrylist"_s, flags);
    QStringList list;
    int max = 200;
    auto it = dirIter.begin();
    while (--max && it != dirIter.end())
        ++it;
    QCOMPARE_GT(max, 0);

    // The goal of this test is only to ensure that the test above don't malfunction
}

void tst_QDirListing::stopLinkLoopVisitOnce()
{
#ifdef Q_NO_SYMLINKS
    QSKIP("This platform does not support symlinks");
#else
    // A self-contained tree in which every symlink loops back to a directory
    // that has already been visited by the time the symlink is encountered.
    // Following the loops must therefore never traverse (and hence list) any
    // directory a second time, so the exact set of visited entries is
    // deterministic regardless of the order in which readdir() returns them.
    createDirectory("linkloop");
    createDirectory("linkloop/a");
    createFile("linkloop/a/file");
#  ifdef Q_OS_WIN
    // On Windows QFile::link() stores an absolute target in the .lnk shortcut.
    const QString root = QDir::currentPath() + "/linkloop"_L1;
    createLink(root, "linkloop/a/loopabs.lnk");             // -> linkloop
    createLink(root + "/a"_L1, "linkloop/a/loopdot.lnk");   // -> linkloop/a
    createLink(root, "linkloop/a/loopdotdot.lnk");          // -> linkloop
    createLink(root + "/a"_L1, "linkloop/a/loopsub.lnk");   // -> linkloop/a
#  else
    // On Unix the target is stored verbatim, relative to the link's directory.
    createLink(QDir::currentPath() + "/linkloop"_L1, "linkloop/a/loopabs.lnk"); // -> linkloop
    createLink(".", "linkloop/a/loopdot.lnk");         // -> linkloop/a
    createLink("..", "linkloop/a/loopdotdot.lnk");     // -> linkloop
    createLink("../a", "linkloop/a/loopsub.lnk");      // -> linkloop/a
#  endif

    constexpr auto flags = ItFlag::Recursive | ItFlag::FollowDirSymlinks;
    QStringList visited;
    int max = 200;
    QDirListing dirList(u"linkloop"_s, flags);
    auto it = dirList.begin();
    for ( ; --max && it != dirList.end(); ++it)
        visited << it->filePath();
    QCOMPARE_GT(max, 0); // iteration must terminate

    QStringList expected = {
        u"linkloop/a"_s,
        u"linkloop/a/file"_s,
        u"linkloop/a/loopabs.lnk"_s,
        u"linkloop/a/loopdot.lnk"_s,
        u"linkloop/a/loopdotdot.lnk"_s,
        u"linkloop/a/loopsub.lnk"_s,
    };
    visited.sort();
    expected.sort();
    QCOMPARE(visited, expected);
#endif
}

void tst_QDirListing::windowsJunctionLoop()
{
#ifdef Q_OS_WIN
    createDirectory("junction");
    createDirectory("junction/a");
    createDirectory("junction/a/b");

    if (!createJunction("junction/a", "junction/a/b/loop"))
        QSKIP("Failed to create a junction point. The test will not work.");

    auto guard = qScopeGuard([this]{ removeJunction("junction/a/b/loop"); });

    QDirListing dirIter("junction", QDirListing::IteratorFlag::Recursive);
    QList<QString> readEntries;
    for (const auto &entry : dirIter)
        readEntries.append(entry.filePath());

    // We should stop when we saw the junction for the second time
    const QList<QString> expectedEntries = { "junction/a",
                                             "junction/a/b",
                                             "junction/a/b/loop",
                                             "junction/a/b/loop/b",
                                             "junction/a/b/loop/b/loop" };
    QCOMPARE_EQ(readEntries, expectedEntries);
#else
    QSKIP("This test is Windows-only.");
#endif
}

#ifdef QT_BUILD_INTERNAL
class EngineWithNoIterator : public QFSFileEngine
{
public:
    EngineWithNoIterator(const QString &fileName)
        : QFSFileEngine(fileName)
    { }

    IteratorUniquePtr beginEntryList(const QString &, QDirListing::IteratorFlags,
                                     const QStringList &) override
    { return nullptr; }
};

class EngineWithNoIteratorHandler : public QAbstractFileEngineHandler
{
    Q_DISABLE_COPY_MOVE(EngineWithNoIteratorHandler)
public:
    EngineWithNoIteratorHandler() = default;

    std::unique_ptr<QAbstractFileEngine> create(const QString &fileName) const override
    {
        return std::make_unique<EngineWithNoIterator>(fileName);
    }
};
#endif

#ifdef QT_BUILD_INTERNAL
void tst_QDirListing::engineWithNoIterator()
{
    EngineWithNoIteratorHandler handler;

    QDir("entrylist").entryList();
    QVERIFY(true); // test that the above line doesn't crash
}

class CustomEngineHandler : public QAbstractFileEngineHandler
{
    Q_DISABLE_COPY_MOVE(CustomEngineHandler)
public:
    CustomEngineHandler() = default;

    std::unique_ptr<QAbstractFileEngine> create(const QString &fileName) const override
    {
        // We want to test QFSFileEngine specifically, so force QDirListing to use it
        // over the default QFileSystemEngine
        return std::make_unique<QFSFileEngine>(fileName);
    }
};

void tst_QDirListing::testQFsFileEngineIterator()
{
    QFETCH(QString, dirName);
    QFETCH(QStringList, nameFilters);
    QFETCH(QDirListing::IteratorFlags, flags);

    if (dirName == u"empty")
        return; // This row isn't useful in this test

    CustomEngineHandler handler;
    bool isEmpty = true;
    for (const auto &dirEntry : QDirListing(u"entrylist"_s, nameFilters, flags)) {
        if (dirEntry.filePath().contains(u"entrylist"))
            isEmpty = false;  // At least one entry in `entrylist` dir
    }
    QVERIFY(!isEmpty); // At least one entry
}
#endif

void tst_QDirListing::absoluteFilePathsFromRelativeIteratorPath()
{
    for (const auto &dirEntry : QDirListing(u"entrylist/"_s, QDirListing::IteratorFlag::Recursive))
        QVERIFY(dirEntry.absoluteFilePath().contains("entrylist"));
}

void tst_QDirListing::recurseWithFilters() const
{
    QSet<QString> actualEntries;
    QSet<QString> expectedEntries;
    expectedEntries.insert(QString::fromLatin1("recursiveDirs/dir1/textFileB.txt"));
    expectedEntries.insert(QString::fromLatin1("recursiveDirs/textFileA.txt"));

    constexpr auto flags = ItFlag::ExcludeDirs | ItFlag::ExcludeOther| ItFlag::Recursive;
    for (const auto &dirEntry : QDirListing(u"recursiveDirs/"_s, QStringList{u"*.txt"_s}, flags))
        actualEntries.insert(dirEntry.filePath());

    QCOMPARE_EQ(actualEntries, expectedEntries);
}

void tst_QDirListing::longPath()
{
    QDir dir;
    dir.mkdir("longpaths");
    dir.cd("longpaths");

    QString dirName = "x";
    qsizetype n = 0;
    while (dir.exists(dirName) || dir.mkdir(dirName)) {
        ++n;
        dirName.append('x');
    }

    constexpr auto flags = ItFlag::ExcludeFiles | ItFlag::ExcludeOther| ItFlag::Recursive;
    QDirListing dirList(dir.absolutePath(), flags);
    qsizetype m = 0;
    for (auto it = dirList.begin(); it != dirList.end(); ++it)
        ++m;

    QCOMPARE(n, m);

    dirName.chop(1);
    while (dirName.size() > 0 && dir.exists(dirName) && dir.rmdir(dirName))
        dirName.chop(1);

    dir.cdUp();
    dir.rmdir("longpaths");
}

void tst_QDirListing::dirorder()
{
    QStringList entries;
    for (const auto &dirEntry : QDirListing(u"foo"_s, ItFlag::Recursive))
        entries.append(dirEntry.filePath());

    QCOMPARE_GT(entries.indexOf(u"foo/bar"_s), entries.indexOf(u"foo"_s));
}

void tst_QDirListing::relativePaths()
{
    for (const auto &dirEntry : QDirListing(u"*"_s, ItFlag::Recursive))
        QCOMPARE(dirEntry.filePath(), QDir::cleanPath(dirEntry.filePath()));
}

void tst_QDirListing::dotNameFilters_data()
{
    QTest::addColumn<QStringList>("nameFilters");
    QTest::addColumn<QDirListing::IteratorFlags>("flags");
    QTest::addColumn<QDir::Filters>("dirFilters");
    QTest::addColumn<QStringList>("expected");

    using F = QDirListing::IteratorFlag;

    QTest::newRow("dirLister-default-flags")
        << QStringList{u"."_s}
        << QDirListing::IteratorFlags{}
        << QDir::Filters(QDir::NoFilter)
        << QStringList{};

    QTest::newRow("dirLister-IncludeDotAndDotDot")
        << QStringList{u"."_s}
        << QDirListing::IteratorFlags(F::IncludeDotAndDotDot)
        << QDir::Filters(QDir::NoFilter)
        << QStringList{u"."_s};

    QTest::newRow("dirLister-IncludeDotAndDotDot-glob-everything")
        << QStringList{u".*"_s}
        << QDirListing::IteratorFlags(F::IncludeDotAndDotDot)
        << QDir::Filters(QDir::NoFilter)
        << QStringList{u"."_s, u".."_s};

    // Test legacy filters code path
    QTest::newRow("legacy-NoDotAndDotDot")
        << QStringList{u"."_s}
        << QDirListing::IteratorFlags{}
        << QDir::Filters(QDir::AllEntries | QDir::NoDotAndDotDot)
        << QStringList{};

    QTest::newRow("legacy-default-dirfilters")
        << QStringList{u"."_s}
        << QDirListing::IteratorFlags{}
        << QDir::Filters(QDir::AllEntries)
        << QStringList{u"."_s};

    QTest::newRow("legacy-glob-everything")
        << QStringList{u".*"_s}
        << QDirListing::IteratorFlags{}
        << QDir::Filters(QDir::AllEntries)
        << QStringList{u"."_s, u".."_s};
}

void tst_QDirListing::dotNameFilters()
{
    QFETCH(QStringList, nameFilters);
    QFETCH(QDirListing::IteratorFlags, flags);
    QFETCH(QDir::Filters, dirFilters);
    QFETCH(QStringList, expected);

    const auto dirPath = u"empty"_s;
    QVERIFY(QFileInfo(dirPath).isDir());

    if (dirFilters == QDir::NoFilter) {
        QStringList entries;
        for (const auto &dirEntry : QDirListing(dirPath, nameFilters, flags))
            entries.append(dirEntry.fileName());
        entries.sort();
        QCOMPARE_EQ(entries, expected);
    } else {
        // legacy filters code path
        QStringList entries = QDir(dirPath).entryList(nameFilters, dirFilters);
        entries.sort();
        QCOMPARE_EQ(entries, expected);
    }
}

#if defined(Q_OS_WIN)
void tst_QDirListing::uncPaths_data()
{
    if (!uncServerAvailable)
        QSKIP("UNC server not available");

    QTest::addColumn<QString>("dirName");
    QTest::newRow("uncserver")
            <<QString("//" + QTest::uncServerName());
    QTest::newRow("uncserver/testshare")
            <<QString("//" + QTest::uncServerName() + "/testshare");
    QTest::newRow("uncserver/testshare/tmp")
            <<QString("//" + QTest::uncServerName() + "/testshare/tmp");
}
void tst_QDirListing::uncPaths()
{
    QFETCH(QString, dirName);
    for (const auto &dirEntry : QDirListing(dirName, ItFlag::Recursive)) {
        const QString &filePath = dirEntry.filePath();
        QCOMPARE(filePath, QDir::cleanPath(filePath));
    }
}
#endif

#ifndef Q_OS_WIN
// In Unix it is easy to create hidden files, but in Windows it requires
// a special call since hidden files need to be "marked" while in Unix
// anything starting by a '.' is a hidden file.
// For that reason these two tests aren't run on Windows.

void tst_QDirListing::hidden_data()
{
    QTest::addColumn<QDirListing::IteratorFlags>("flags");
    QTest::addColumn<QStringList>("expected");

    using F = QDirListing::IteratorFlag;

    QTest::newRow("Recursive-ExcludeDirs")
        << (F::ExcludeDirs | F::IncludeHidden | F::Recursive)
        << QStringList{
        "hiddenDirs_hiddenFiles/.hiddenDirectory/.hiddenFile"_L1,
        "hiddenDirs_hiddenFiles/.hiddenDirectory/normalFile"_L1,
        "hiddenDirs_hiddenFiles/.hiddenFile"_L1,
        "hiddenDirs_hiddenFiles/normalDirectory/.hiddenFile"_L1,
        "hiddenDirs_hiddenFiles/normalDirectory/normalFile"_L1,
        "hiddenDirs_hiddenFiles/normalFile"_L1,
        };

    QTest::newRow("Recursive-ExcludeFiles")
        << (F::ExcludeFiles | F::IncludeHidden | F::Recursive)
        << QStringList{
        "hiddenDirs_hiddenFiles/.hiddenDirectory"_L1,
        "hiddenDirs_hiddenFiles/.hiddenDirectory/.hidden-subdir"_L1,
        "hiddenDirs_hiddenFiles/.hiddenDirectory/subdir"_L1,
        "hiddenDirs_hiddenFiles/normalDirectory"_L1,
        "hiddenDirs_hiddenFiles/normalDirectory/.hidden-subdir"_L1,
        "hiddenDirs_hiddenFiles/normalDirectory/subdir"_L1,
        };
}

void tst_QDirListing::hidden()
{
    QFETCH(QDirListing::IteratorFlags, flags);
    QFETCH(QStringList, expected);

    QStringList list;
    list.reserve(expected.size());
    bool isDir = flags.testFlags(ItFlag::ExcludeFiles);
    for (const auto &dirEntry : QDirListing(u"hiddenDirs_hiddenFiles"_s, flags)) {
        QVERIFY(isDir ? dirEntry.isDir() : dirEntry.isFile());
        list.emplace_back(dirEntry.filePath());
    }
    list.sort();

    QCOMPARE_EQ(list, expected);
}

// Not tested on Windows because on Windows all directories have read and write
// rights (I don't see how that makes sense, but it's what the docs[1] claim).
// This test is intended to verify that QDirListing can cope with unreadable
// directories and symlinks to them.
// [1] https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/access-waccess
void tst_QDirListing::inaccessibleDir_data()
{
    QTest::addColumn<QDirListing::IteratorFlags>("flags");

    QTest::newRow("no-follow") << QDirListing::IteratorFlags(ItFlag::Recursive);
    QTest::newRow("follow-symlinks")
            << QDirListing::IteratorFlags(ItFlag::Recursive | ItFlag::FollowDirSymlinks);
}

void tst_QDirListing::inaccessibleDir()
{
#ifdef Q_NO_SYMLINKS
    QSKIP("This platform does not support symlinks");
#else
    QFETCH(QDirListing::IteratorFlags, flags);

    const QString parent = u"parent"_s;
    const QString subDir = parent + "/sub"_L1;
    const QString file = subDir + "/file"_L1;
    const QString link = parent + "/symlink"_L1;
    QVERIFY(createDirectory(parent));
    QVERIFY(createDirectory(subDir));
    QVERIFY(createFile(file));
    QVERIFY(createLink("sub", link)); // relative to the link's directory (the parent)

    // QFile is (perhaps surprisingly) how one changes a directory's permissions.
    QFile subAsFile(subDir);
    QVERIFY(subAsFile.setPermissions({}));
    const auto cleanup = qScopeGuard([&] {
        // removeRecursively can't remove a non-empty, non-accessible directory.
        subAsFile.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                 | QFileDevice::ExeOwner);
        QDir(parent).removeRecursively();
    });

    // Check that we don't have superpowers and can read into unreadable
    // directories.
    if (::access(QFile::encodeName(subDir).constData(), R_OK) == 0) {
        QSKIP("Directory is still readable after dropping permissions (running as root?); "
              "cannot test");
    }

    // Listing the parent recursively must still succeed and see both the
    // subdirectory and the symlink entries, but not anything inside.
    QStringList found;
    for (const auto &dirEntry : QDirListing(parent, flags))
        found << dirEntry.filePath();

    auto showListing = qScopeGuard([&found] {
        qInfo() << "Listing was" << found;
    });
    QVERIFY(found.contains(subDir));
    QVERIFY(found.contains(link));
    QVERIFY2(!found.contains(file), "QDirListing could read the unreadable dir, check test source code");
    showListing.dismiss();
#endif // Q_NO_SYMLINKS
}

#endif // Q_OS_WIN

#ifdef Q_OS_LINUX
void tst_QDirListing::bindMountDuplicateId_data()
{
    QTest::addColumn<QDirListing::IteratorFlags>("flags");
    QTest::addColumn<int>("expectedLeafCount");

    // Without FollowDirSymlinks the native-id loop guard is inactive, so every
    // path is descended and all three copies of the file are listed. With it,
    // the three siblings share one (device, inode), so only the first-visited is
    // descended and the file is listed exactly once.
    QTest::newRow("no-follow")
            << QDirListing::IteratorFlags(ItFlag::Recursive) << 3;
    QTest::newRow("follow-symlinks")
            << QDirListing::IteratorFlags(ItFlag::Recursive | ItFlag::FollowDirSymlinks) << 1;
}

void tst_QDirListing::bindMountDuplicateId()
{
#if !QT_CONFIG(process)
    QSKIP("This test requires QProcess");
#elif defined(Q_OS_ANDROID) || defined(Q_OS_HARMONY)
    QSKIP("Helper process cannot be found.");
#else
    QFETCH(QDirListing::IteratorFlags, flags);
    QFETCH(int, expectedLeafCount);

    const QString lister = QCoreApplication::applicationDirPath() + "/lister"_L1;
    QVERIFY2(QFile::exists(lister), qPrintable(lister));

    // Create a new user + mount namespace so we can bind-mount without real root
    // (mapping our uid to root inside) and have the mounts torn down on exit.
    const QStringList nsArgs = {
        u"--user"_s, u"--map-root-user"_s, u"--mount"_s, u"--propagation"_s, u"private"_s,
    };

    // Unprivileged user namespaces are disabled on many hardened/CI kernels;
    // find out by trying to run /bin/true, and skip if that doesn't run.
    {
        QProcess probe;
        probe.start(u"unshare"_s, nsArgs + QStringList{u"true"_s});
        if (!probe.waitForFinished())
            QSKIP("Could not run unshare(1): " + probe.errorString().toLocal8Bit());
        if (probe.exitStatus() != QProcess::NormalExit || probe.exitCode() != 0) {
            QSKIP("Unprivileged user/mount namespaces are unavailable: "
                  + probe.readAllStandardError().trimmed());
        }
    }

    // A source directory holding one file, plus two empty mountpoints. Inside the
    // namespace we bind-mount the source onto both, giving three sibling paths
    // (source, mnt1, mnt2) that share a single (device, inode) identity.
    const QString base = u"bindMountBase"_s;
    QVERIFY(createDirectory(base));
    const auto cleanup = qScopeGuard([&] { QDir(base).removeRecursively(); });
    QVERIFY(createDirectory(base + "/source"_L1));
    QVERIFY(createDirectory(base + "/mnt1"_L1));
    QVERIFY(createDirectory(base + "/mnt2"_L1));
    QVERIFY(createFile(base + "/source/leaf"_L1));

    const QString absBase = QDir::current().absoluteFilePath(base);
    const bool follow = flags.testAnyFlags(ItFlag::FollowDirSymlinks);
    // Paths are passed through the environment to avoid any shell quoting issues;
    // -e makes the shell abort if either bind mount fails.
    const QString script =
            "mount --bind \"$BASE/source\" \"$BASE/mnt1\"\n"
            "mount --bind \"$BASE/source\" \"$BASE/mnt2\"\n"
            "exec \"$LISTER\" ${FOLLOW:+--follow} \"$BASE\"\n"_L1;

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(u"BASE"_s, absBase);
    env.insert(u"LISTER"_s, lister);
    if (follow)
        env.insert(u"FOLLOW"_s, u"1"_s);

    QProcess p;
    p.setProcessEnvironment(env);
    p.start(u"unshare"_s, nsArgs + QStringList{u"/bin/sh"_s, u"-e"_s, u"-c"_s, script});
    QVERIFY2(p.waitForFinished(), qPrintable(p.errorString()));
    const QByteArray err = p.readAllStandardError();
    QCOMPARE(p.exitStatus(), QProcess::NormalExit);
    QVERIFY2(p.exitCode() == 0, err.constData());

    const QList<QByteArray> lines = p.readAllStandardOutput().split('\n');
    int dirCount = 0;   // entries for the three sibling directories themselves
    int leafCount = 0;  // entries for the file inside them
    for (const QByteArray &line : lines) {
        if (line.endsWith("/source") || line.endsWith("/mnt1") || line.endsWith("/mnt2"))
            ++dirCount;
        else if (line.endsWith("/leaf"))
            ++leafCount;
    }

    auto showListing = qScopeGuard([&lines] {
        qInfo() << "Listing was" << lines;
    });
    QCOMPARE(dirCount, 3);
    QCOMPARE(leafCount, expectedLeafCount);
    showListing.dismiss();
#endif // QT_CONFIG(process)
}
#endif // Q_OS_LINUX

void tst_QDirListing::withStdAlgorithms()
{
#ifndef __cpp_lib_ranges
    QSKIP("This test requires C++20 ranges support enabled in the standard library");
#else
#ifdef __cpp_lib_concepts
    static_assert(std::ranges::input_range<QDirListing&>);
#endif
    QDirListing dirList(u"entrylist"_s, ItFlag::Recursive);

    std::ranges::for_each(dirList.cbegin(), dirList.cend(), [](const auto &dirEntry) {
        QVERIFY(dirEntry.absoluteFilePath().contains("entrylist"));
    });

    const auto fileName = "dummy"_L1;
    auto it = std::ranges::find_if(dirList.cbegin(), dirList.cend(), [fileName](const auto &dirEntry) {
        return dirEntry.fileName() == fileName;
    });
    QVERIFY(it != dirList.cend());
    QCOMPARE(it->fileName(), fileName);
#endif
}

void tst_QDirListing::debugStreamOperator_data()
{
    QTest::addColumn<QDirListing::IteratorFlags>("flags");
    QTest::addColumn<QByteArray>("expected");

    auto addRow = [](const char *tagName, QDirListing::IteratorFlags f) {
        QTest::newRow(tagName)
            << f
            << QByteArray("QFlags<QDirListing::IteratorFlag>("_ba + tagName + ')');
    };

    using F = QDirListing::IteratorFlag;
    addRow("Default", F::Default);
    addRow("ExcludeFiles|IncludeDotAndDotDot", F::ExcludeFiles | F::IncludeDotAndDotDot);
    addRow("ResolveSymlinks|IncludeHidden", F::ResolveSymlinks | F::IncludeHidden);

    QTest::addRow("ExcludeFiles|ExcludeOther|Recursive")
        << QDirListing::IteratorFlags(F::ExcludeFiles | F:: ExcludeOther | F::Recursive)
        << "QFlags<QDirListing::IteratorFlag>(DirsOnly|Recursive)"_ba;

    addRow("DirsOnly|Recursive", F::DirsOnly | F::Recursive);
}

void tst_QDirListing::debugStreamOperator()
{
    QFETCH(QDirListing::IteratorFlags, flags);
    QFETCH(QByteArray, expected);

    QCOMPARE(QDebug::toBytes(flags), expected);
}

QTEST_MAIN(tst_QDirListing)

#include "tst_qdirlisting.moc"

