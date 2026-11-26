// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include "libs.h"

#include <QtCore/qcoreapplication.h>
#include <QtCore/qmetaobject.h>
#include <QtCore/qpluginloader.h>

#include <cstdio>

static int failures = 0;

template <typename T>
static void check(const char *what, const T &actual, const T &expected)
{
    if (actual == expected)
        return;
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
}

static void checkString(const char *what, const QString &actual, const char *expected)
{
    if (actual == QLatin1StringView(expected))
        return;
    std::fprintf(stderr, "FAIL: %s: got '%s', expected '%s'\n", what, qPrintable(actual), expected);
    ++failures;
}

static QObject *findPlugin()
{
#ifdef TEST_PLUGIN_PATH
    QPluginLoader loader(QStringLiteral(TEST_PLUGIN_PATH));
    QObject *instance = loader.instance();
    if (!instance)
        std::fprintf(stderr, "Plugin loading failed: %s\n", qPrintable(loader.errorString()));
    return instance;
#else
    const auto instances = QPluginLoader::staticInstances();
    for (QObject *instance : instances) {
        if (qstrcmp(instance->metaObject()->className(), "TestPlugin") == 0)
            return instance;
    }
    return nullptr;
#endif
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    check("baseValue", baseValue(), 1);
    check("midAValue", midAValue(), 11);
    check("midBValue", midBValue(), 1001);
    check("midCValue", midCValue(), 101);

    checkString("app resource", readResource(QStringLiteral(":/app/app.txt")), "app resource");
    checkString("base resource", baseResource(), "base resource");
    checkString("mid_a resource", midAResource(), "mid_a resource");
    checkString("mid_b resource", midBResource(), "mid_b resource");
    checkString("mid_c resource", midCResource(), "mid_c resource");

    QObject *plugin = findPlugin();
    if (!plugin) {
        std::fprintf(stderr, "FAIL: TestPlugin instance not found\n");
        ++failures;
    } else {
        int value = 0;
        QString resources;
        const bool invoked =
                QMetaObject::invokeMethod(plugin, "value", Q_RETURN_ARG(int, value))
                && QMetaObject::invokeMethod(plugin, "resources", Q_RETURN_ARG(QString, resources));
        check("plugin methods invoked", invoked, true);
        check("plugin value", value, 11002);
        checkString("plugin resources", resources, "plugin resource;mid_b resource;base resource");
    }

    if (failures == 0)
        std::printf("All checks passed.\n");
    return failures == 0 ? 0 : 1;
}
