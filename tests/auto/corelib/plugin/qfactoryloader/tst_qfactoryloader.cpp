// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QtTest/qtest.h>
#include <QtCore/qdir.h>
#include <QtCore/qfileinfo.h>
#include <QtCore/qplugin.h>
#include <QtCore/qscopeguard.h>
#include <QtCore/qversionnumber.h>
#include <private/qfactoryloader_p.h>
#include <private/qlibrary_p.h>
#include "plugin1/plugininterface1.h"
#include "plugin2/plugininterface2.h"

#if !QT_CONFIG(library)
Q_IMPORT_PLUGIN(Plugin1)
Q_IMPORT_PLUGIN(Plugin2)
#endif

class tst_QFactoryLoader : public QObject
{
    Q_OBJECT

    QString binFolder;
public slots:
    void initTestCase();

private slots:
    void usingTwoFactoriesFromSameDir();
    void extraSearchPath();
    void multiplePaths();
    void ignoresFutureQtVersion();
    void prefersBetterQtVersionMatch();
    void qLoadPluginWithLoadError();
    void ranksFallbacksByMatch();
    void staticPlugin_data();
    void staticPlugin();
};

static const QLatin1StringView binFolderC("bin");

void tst_QFactoryLoader::initTestCase()
{
    // On Android the plugins are bundled into APK's libs subdir
#ifndef Q_OS_ANDROID
    binFolder = QFINDTESTDATA(binFolderC);
    QVERIFY2(!binFolder.isEmpty(), "Unable to locate 'bin' folder");
#endif

    QStringView baddepPath = u"/baddep";
#if defined(Q_OS_WIN)
#  define SYS_LIB_PATH_NAME     "PATH"
    baddepPath = u"\\baddep";
#elif defined(Q_OS_DARWIN)
#  define SYS_LIB_PATH_NAME     "DYLD_LIBRARY_PATH"
#else
#  define SYS_LIB_PATH_NAME     "LD_LIBRARY_PATH"
#endif
    QString sysLibraryPath = qEnvironmentVariable(SYS_LIB_PATH_NAME);
    QVERIFY2(!sysLibraryPath.contains(baddepPath),
             "Your " SYS_LIB_PATH_NAME " environment variable contains the bad dependency dir; "
             "if you're running this in Qt Creator, turn off the 'Add build library search path' "
             "setting or run from a shell.");
}

void tst_QFactoryLoader::usingTwoFactoriesFromSameDir()
{
#if QT_CONFIG(library) && !defined(Q_OS_ANDROID)
    // set the library path to contain the directory where the 'bin' dir is located
    QCoreApplication::setLibraryPaths( { QFileInfo(binFolder).absolutePath() });
#endif
    auto versionNumber = [](const QCborValue &value) {
        // Qt plugins only store major & minor versions in the metadata, so
        // the low 8 bits are always zero.
        qint64 v = value.toInteger();
        return QVersionNumber(v >> 16, uchar(v >> 8));
    };
    QVersionNumber qtVersion(QT_VERSION_MAJOR, 0);

    const QString suffix = QLatin1Char('/') + QLatin1String(binFolderC);
    QFactoryLoader loader1(PluginInterface1_iid, suffix, Qt::CaseInsensitive);
    const QFactoryLoader::MetaDataList list1 = loader1.metaData();
    const QList<QCborArray> keys1 = loader1.metaDataKeys();
    QCOMPARE(list1.size(), 1);
    QCOMPARE(keys1.size(), 1);
    QCOMPARE_GE(versionNumber(list1[0].value(QtPluginMetaDataKeys::QtVersion)), qtVersion);
    QCOMPARE(list1[0].value(QtPluginMetaDataKeys::IID), PluginInterface1_iid);
    QCOMPARE(list1[0].value(QtPluginMetaDataKeys::ClassName), "Plugin1");

    // plugin1's Q_PLUGIN_METADATA has FILE "plugin1.json"
    QCborValue metadata1 = list1[0].value(QtPluginMetaDataKeys::MetaData);
    QCOMPARE(metadata1.type(), QCborValue::Map);
    QCOMPARE(metadata1["Keys"], QCborArray{ "plugin1" });
    QCOMPARE(keys1[0], QCborArray{ "plugin1" });
    QCOMPARE(loader1.indexOf("Plugin1"), 0);
    QCOMPARE(loader1.indexOf("PLUGIN1"), 0);
    QCOMPARE(loader1.indexOf("Plugin2"), -1);

    QFactoryLoader loader2(PluginInterface2_iid, suffix);
    const QFactoryLoader::MetaDataList list2 = loader2.metaData();
    const QList<QCborArray> keys2 = loader2.metaDataKeys();
    QCOMPARE(list2.size(), 1);
    QCOMPARE(keys2.size(), 1);
    QCOMPARE_GE(versionNumber(list2[0].value(QtPluginMetaDataKeys::QtVersion)), qtVersion);
    QCOMPARE(list2[0].value(QtPluginMetaDataKeys::IID), PluginInterface2_iid);
    QCOMPARE(list2[0].value(QtPluginMetaDataKeys::ClassName), "Plugin2");

    // plugin2's Q_PLUGIN_METADATA has FILE "plugin2.json"
    QCborValue metadata2 = list2[0].value(QtPluginMetaDataKeys::MetaData);
    QCOMPARE(metadata2.type(), QCborValue::Map);
    QCOMPARE(metadata2["Keys"], QCborArray{ "factory" });
    QCOMPARE(keys2[0], QCborArray{ "factory" });
    QCOMPARE(loader2.indexOf("factory"), 0);
    QCOMPARE(loader2.indexOf("Plugin1"), -1);
    QCOMPARE(loader2.indexOf("Plugin2"), -1);

    QObject *obj1 = loader1.instance(0);
    PluginInterface1 *plugin1 = qobject_cast<PluginInterface1 *>(obj1);
    QVERIFY2(plugin1,
             qPrintable(QString::fromLatin1("Cannot load plugin '%1'")
                        .arg(QLatin1String(PluginInterface1_iid))));
    QCOMPARE(obj1->metaObject()->className(), "Plugin1");

    QObject *obj2 = loader2.instance(0);
    PluginInterface2 *plugin2 = qobject_cast<PluginInterface2 *>(obj2);
    QVERIFY2(plugin2,
             qPrintable(QString::fromLatin1("Cannot load plugin '%1'")
                        .arg(QLatin1String(PluginInterface2_iid))));
    QCOMPARE(obj2->metaObject()->className(), "Plugin2");
    auto interface2 = qLoadPluginInstance<FactoryInterface2>(&loader2, "factory");
    QVERIFY(interface2);
    QCOMPARE(interface2->create("factory"), plugin2);

    QCOMPARE(plugin1->pluginName(), QLatin1String("Plugin1 ok"));
    QCOMPARE(plugin2->pluginName(), QLatin1String("Plugin2 ok"));
}

void tst_QFactoryLoader::extraSearchPath()
{
#if defined(Q_OS_ANDROID) && !QT_CONFIG(library)
    QSKIP("Test not applicable in this configuration.");
#else
#ifdef Q_OS_ANDROID
    // On Android the libs are not stored in binFolder, but bundled into
    // APK's libs subdir
    const QStringList androidLibsPaths = QCoreApplication::libraryPaths();
    QCOMPARE(androidLibsPaths.size(), 1);
#endif
    QCoreApplication::setLibraryPaths(QStringList());

#ifndef Q_OS_ANDROID
    QString pluginsPath = QFileInfo(binFolder).absoluteFilePath();
    QFactoryLoader loader1(PluginInterface1_iid, "/nonexistent");
#else
    QString pluginsPath = androidLibsPaths.first();
    // On Android we still need to specify a valid suffix, because it's a part
    // of a file name, not directory structure
    const QString suffix = QLatin1Char('/') + QLatin1String(binFolderC);
    QFactoryLoader loader1(PluginInterface1_iid, suffix);
#endif

    // it shouldn't have scanned anything because we haven't given it a path yet
    QVERIFY(loader1.metaData().isEmpty());

    loader1.setExtraSearchPath(pluginsPath);
    PluginInterface1 *plugin1 = qobject_cast<PluginInterface1 *>(loader1.instance(0));
    QVERIFY2(plugin1,
             qPrintable(QString::fromLatin1("Cannot load plugin '%1'")
                        .arg(QLatin1String(PluginInterface1_iid))));

    QCOMPARE(plugin1->pluginName(), QLatin1String("Plugin1 ok"));

    // check that it forgets that plugin
    loader1.setExtraSearchPath(QString());
    QVERIFY(loader1.metaData().isEmpty());
#endif
}

void tst_QFactoryLoader::multiplePaths()
{
#if !QT_CONFIG(library) || defined(Q_OS_ANDROID) || defined(Q_OS_HARMONY)
    QSKIP("Test not applicable in this configuration.");
#else
    auto restoreLibraryPaths = qScopeGuard([&] {
        QCoreApplication::setLibraryPaths(QStringList());
    });

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QDir(dir.path()).mkdir(binFolderC);

    // copy "plugin1"'s file(s)
    for (const QFileInfo &src : QDir(binFolder).entryInfoList({ "*plugin1*" }))
        QVERIFY(QFile::copy(src.filePath(), dir.filePath(binFolderC + '/' + src.fileName())));

    QCoreApplication::setLibraryPaths({ QFileInfo(binFolder).absolutePath(), dir.path() });

    const QString suffix = QLatin1Char('/') + QLatin1String(binFolderC);
    QFactoryLoader loader1(PluginInterface1_iid, suffix);

    // it should have found the same plugin twice
    QCOMPARE(loader1.metaData().size(), 2);

    PluginInterface1 *plugin1 = qobject_cast<PluginInterface1 *>(loader1.instance(0));
    QVERIFY2(plugin1,
             qPrintable(QString::fromLatin1("Cannot load plugin '%1'")
                        .arg(QLatin1String(PluginInterface1_iid))));

    QCOMPARE(plugin1->pluginName(), QLatin1String("Plugin1 ok"));
#endif
}

void tst_QFactoryLoader::ignoresFutureQtVersion()
{
#if !QT_CONFIG(library) || defined(Q_OS_ANDROID)
    QSKIP("Test not applicable in this configuration.");
#else
    // a plugin built against a newer Qt than the one running cannot be loaded
    auto restoreLibraryPaths = qScopeGuard([&] {
        QCoreApplication::setLibraryPaths(QStringList());
    });

    const QString goodParent = QFileInfo(binFolder).absolutePath();
    const QString futureParent = goodParent + QLatin1String("/future");
    QCoreApplication::setLibraryPaths({ futureParent });

    const QString suffix = QLatin1Char('/') + QLatin1String(binFolderC);
    QFactoryLoader loader(PluginInterface2_iid, suffix);

    QCOMPARE(loader.metaData().size(), 0);
#endif
}

void tst_QFactoryLoader::prefersBetterQtVersionMatch()
{
#if !QT_CONFIG(library) || defined(Q_OS_ANDROID)
    QSKIP("Test not applicable in this configuration.");
#elif QT_VERSION_MINOR == 0
    // oldplugin fakes Qt minor version 0; if the real Qt minor is also 0, it is
    // an exact match rather than a worse one, so there is nothing to reorder.
    QSKIP("Test needs a non-zero Qt minor version to make a worse match.");
#else
    // When several plugins offer the same key, QFactoryLoader ranks them by
    // how well their Qt version matches the running Qt, not merely by the
    // order in which they are found.

    auto restoreLibraryPaths = qScopeGuard([&] {
        QCoreApplication::setLibraryPaths(QStringList());
    });

    const QString goodParent = QFileInfo(binFolder).absolutePath();
    const QString oldParent = goodParent + QLatin1String("/old");

    // Search oldplugin's directory before plugin2's, so it is found first.
    QCoreApplication::setLibraryPaths({ oldParent, goodParent });

    const QString suffix = QLatin1Char('/') + QLatin1String(binFolderC);
    QFactoryLoader loader(PluginInterface2_iid, suffix);

    // Confirm that the plugins were found in the order we expected:
    const QFactoryLoader::MetaDataList md = loader.metaData();
    QCOMPARE(md.size(), 2);
    QCOMPARE(md[0].value(QtPluginMetaDataKeys::ClassName), "OldPlugin");
    QCOMPARE(md[1].value(QtPluginMetaDataKeys::ClassName), "Plugin2");

    // plugin2 is the better Qt-version match (it's an exact match), so
    // although it is scanned second it is the preferred provider of "factory"
    // and is returned first.
    QCOMPARE(loader.indexesForKey("factory"), (QList<int>{ 1, 0 }));

    PluginInterface2 *plugin =
            qLoadPlugin<PluginInterface2, FactoryInterface2>(&loader, "factory");
    QVERIFY(plugin);
    QCOMPARE(plugin->pluginName(), QLatin1String("Plugin2 ok"));
#endif
}

void tst_QFactoryLoader::qLoadPluginWithLoadError()
{
#if !QT_CONFIG(library) || defined(Q_OS_ANDROID) || defined(Q_OS_HARMONY)
    QSKIP("Test not applicable in this configuration.");
#else
    // When several plugins offer the same capability (here, the same interface
    // IID) and the one found first fails to load, qLoadPlugin() must fall back
    // to the next matching plugin instead of giving up.

    auto restoreLibraryPaths = qScopeGuard([&] {
        QCoreApplication::setLibraryPaths(QStringList());
    });

    const QString goodParent = QFileInfo(binFolder).absolutePath();
    const QString badParent = goodParent + QLatin1String("/bad");

    // Search the broken plugins' directory before plugin2's
    QCoreApplication::setLibraryPaths({ badParent, goodParent });

    const QString suffix = QLatin1Char('/') + QLatin1String(binFolderC);
    QFactoryLoader loader(PluginInterface2_iid, suffix);

    // Confirm that the plugins were found in the order we expected: the broken
    // plugins (in some order) first, then plugin2.
    const QFactoryLoader::MetaDataList md = loader.metaData();
    QCOMPARE_GE(md.size(), 2);
    for (int i = 0; i < md.size() - 1; ++i) {
        QString className = md[i].value(QtPluginMetaDataKeys::ClassName).toString();
        QVERIFY2(className.startsWith("BadPlugin"), qPrintable(className));
    }
    QCOMPARE(md.last().value(QtPluginMetaDataKeys::ClassName), "Plugin2");

    // There is no preference among those, so scan order must have been kept
    if (md.size() == 3)
        QCOMPARE(loader.indexesForKey("factory"), (QList<int>{ 0, 1, 2 }));
    else
        QCOMPARE(loader.indexesForKey("factory"), (QList<int>{ 0, 1 }));

    PluginInterface2 *plugin =
            qLoadPlugin<PluginInterface2, FactoryInterface2>(&loader, "factory");
    QVERIFY2(plugin, "QFactoryLoader did not fall back to a loadable plugin");
    QCOMPARE(plugin->pluginName(), QLatin1String("Plugin2 ok"));
#endif
}

void tst_QFactoryLoader::ranksFallbacksByMatch()
{
#if !QT_CONFIG(library) || defined(Q_OS_ANDROID) || defined(Q_OS_HARMONY)
    QSKIP("Test not applicable in this configuration.");
#elif QT_VERSION_MINOR == 0
    // oldplugin fakes Qt minor version 0; if the real Qt minor is also 0, it is
    // an exact match rather than a worse one, so it would not sort to the tail.
    QSKIP("Test needs a non-zero Qt minor version to make a worse match.");
#else
    // Same as above, but test the whole match quality:
    //
    // Several plugins offer the "factory" key: the exact-version plugin2, one
    // or more broken plugins, plus the worse-version oldplugin. They are
    // searched in the order plugin2, oldplugin, then the broken plugins, so
    // scan order alone would keep oldplugin in the middle. Instead the exact
    // matches must come first (ties broken by discovery order) and the
    // old-version plugin must drop to the tail.

    auto restoreLibraryPaths = qScopeGuard([&] {
        QCoreApplication::setLibraryPaths(QStringList());
    });

    const QString goodParent = QFileInfo(binFolder).absolutePath();
    const QString oldParent = goodParent + QLatin1String("/old");
    const QString badParent = goodParent + QLatin1String("/bad");

    QCoreApplication::setLibraryPaths({ goodParent, oldParent, badParent });

    const QString suffix = QLatin1Char('/') + QLatin1String(binFolderC);
    QFactoryLoader loader(PluginInterface2_iid, suffix);

    // Confirm that the plugins were found in the order we expected: plugin2,
    // then oldplugin, then the broken plugins (in some order).
    const QFactoryLoader::MetaDataList md = loader.metaData();
    QCOMPARE_GE(md.size(), 3);
    QCOMPARE(md[0].value(QtPluginMetaDataKeys::ClassName), "Plugin2");
    QCOMPARE(md[1].value(QtPluginMetaDataKeys::ClassName), "OldPlugin");
    for (int i = 2; i < md.size(); ++i) {
        QString className = md[i].value(QtPluginMetaDataKeys::ClassName).toString();
        QVERIFY2(className.startsWith("BadPlugin"), qPrintable(className));
    }

    // Ranked best-first: the exact-version plugin2 and the exact-version broken
    // plugins lead (in scan order), and the worse-version oldplugin is the last
    // resort. Scan order would have kept oldplugin (index 1) in the middle.
    if (md.size() == 3)
        QCOMPARE(loader.indexesForKey("factory"), (QList<int>{ 0, 2, 1 }));
    else
        QCOMPARE(loader.indexesForKey("factory"), (QList<int>{ 0, 2, 3, 1 }));
#endif
}

Q_IMPORT_PLUGIN(StaticPlugin1)
Q_IMPORT_PLUGIN(StaticPlugin2)
constexpr bool IsDebug =
#ifdef QT_NO_DEBUG
        false &&
#endif
        true;

void tst_QFactoryLoader::staticPlugin_data()
{
    QTest::addColumn<QString>("iid");
    auto addRow = [](const char *iid) {
        QTest::addRow("%s", iid) << QString(iid);
    };
    addRow("StaticPlugin1");
    addRow("StaticPlugin2");
}

void tst_QFactoryLoader::staticPlugin()
{
    QFETCH(QString, iid);
    QFactoryLoader loader(iid.toLatin1(), "/irrelevant");
    QFactoryLoader::MetaDataList list = loader.metaData();
    QCOMPARE(list.size(), 1);

    QCborMap map = list.at(0).toCbor();
    QCOMPARE(map[int(QtPluginMetaDataKeys::QtVersion)],
            QT_VERSION_CHECK(QT_VERSION_MAJOR, QT_VERSION_MINOR, 0));
    QCOMPARE(map[int(QtPluginMetaDataKeys::IID)], iid);
    QCOMPARE(map[int(QtPluginMetaDataKeys::ClassName)], iid);
    QCOMPARE(map[int(QtPluginMetaDataKeys::IsDebug)], IsDebug);

    QCborValue metaData = map[int(QtPluginMetaDataKeys::MetaData)];
    QVERIFY(metaData.isMap());
    QCOMPARE(metaData["Keys"], QCborArray{ "Value" });
    QCOMPARE(loader.metaDataKeys(), QList{ QCborArray{ "Value" } });
    QCOMPARE(loader.indexOf("Value"), 0);

    // instantiate
    QObject *instance = loader.instance(0);
    QVERIFY(instance);
    QCOMPARE(instance->metaObject()->className(), iid);
}

QTEST_MAIN(tst_QFactoryLoader)
#include "tst_qfactoryloader.moc"
