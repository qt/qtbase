// Copyright (C) 2017 The Qt Company Ltd.
// Copyright (C) 2022 Intel Corporation.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// Qt-Security score:significant reason:default

#ifndef QFACTORYLOADER_P_H
#define QFACTORYLOADER_P_H

//
//  W A R N I N G
//  -------------
//
// This file is not part of the Qt API.  It exists purely as an
// implementation detail.  This header file may change from version to
// version without notice, or even be removed.
//
// We mean it.
//

#include "QtCore/qglobal.h"
#ifndef QT_NO_QOBJECT

#include "QtCore/private/qplugin_p.h"
#include "QtCore/private/qduplicatetracker_p.h"
#include "QtCore/qcoreapplication.h"
#include "QtCore/qmap.h"
#include "QtCore/qmutex.h"
#include "QtCore/qobject.h"
#include "QtCore/qplugin.h"

#if QT_CONFIG(library)
#  include "QtCore/private/qlibrary_p.h"
#endif

#include <optional>

QT_BEGIN_NAMESPACE

class QJsonObject;
class QLibraryPrivate;

class Q_CORE_EXPORT QFactoryLoader
{
    Q_DECLARE_TR_FUNCTIONS(QFactoryLoader);

public:
    explicit QFactoryLoader(const char *iid,
                   const QString &suffix = QString(),
                   Qt::CaseSensitivity = Qt::CaseSensitive);

#if QT_CONFIG(library)
    ~QFactoryLoader();

    void update();
    static void refreshAll();
#endif // QT_CONFIG(library)

    void setExtraSearchPath(const QString &path);
    QMultiMap<int, QString> keyMap() const;

    int indexOf(const QString &needle) const;
    QList<int> indexesForKey(const QString &needle) const;

    using MetaDataList = QList<QPluginParsedMetaData>;

    MetaDataList metaData() const;
    QList<QCborArray> metaDataKeys() const;
    QObject *instance(int index) const;

private:
    struct Private {
        Private(const char *iid, Qt::CaseSensitivity cs)
            : iid(iid), cs(cs)
        {}
        QByteArray iid;
        mutable QMutex mutex;
        mutable QList<QtPluginInstanceFunction> usedStaticInstances;
#if QT_CONFIG(library)
        // A dynamically-discovered plugin together with whether instance() has
        // loaded it (so the destructor knows to unload it).
        struct Library {
            QLibraryPrivate::UniquePtr library;
            bool loaded = false;

            explicit Library(QLibraryPrivate::UniquePtr lib) noexcept
                : library(std::move(lib)) {}
        };

        // mutable: instance() latches the per-plugin loaded flag in place.
        mutable std::vector<Library> libraries;
        QString suffix;
        QString extraSearchPath;
        void updateSinglePath(const QString &pluginDir);
#endif
        Qt::CaseSensitivity cs;

        // for compat when we d was a pointer
        auto operator->() { return this; }
        auto operator->() const { return this; }
    } d;

    inline QObject *instanceHelper_locked(int index) const;
};

// Returns the first plugin providing `key` that loads and casts to
// FactoryInterface. Use this when you need the factory/plugin object itself
// (to call a create() overload with custom arguments, query it, etc.); for the
// common "create(key, args...)" case use qLoadPlugin().
template <class FactoryInterface>
FactoryInterface *qLoadPluginInstance(const QFactoryLoader *loader, const QString &key)
{
    const QList<int> indexes = loader->indexesForKey(key);
    for (int index : indexes) {
        if (FactoryInterface *factory = qobject_cast<FactoryInterface *>(loader->instance(index)))
            return factory;
    }
    return nullptr;
}

// Returns the object of type PluginInterface created by the first plugin
// providing `key`, which has a plugin factory of class FactoryInterface.
// The factory's create() method is called as "create(key, args...)".
template <class PluginInterface, class FactoryInterface, typename ...Args>
PluginInterface *qLoadPlugin(const QFactoryLoader *loader, const QString &key, Args &&...args)
{
    // More than one plugin may provide the same key. Try them in order until
    // one succeeds loading and whose factory succeds.
    const QList<int> indexes = loader->indexesForKey(key);
    for (int index : indexes) {
        QObject *factoryObject = loader->instance(index);
        if (FactoryInterface *factory = qobject_cast<FactoryInterface *>(factoryObject))
            // no std::move() because we may call create() more than once
            if (PluginInterface *result = factory->create(key, args...))
                return result;
    }
    return nullptr;
}

template <class PluginInterface, class FactoryInterface, typename Arg>
Q_DECL_DEPRECATED PluginInterface *qLoadPlugin1(const QFactoryLoader *loader, const QString &key, Arg &&arg)
{ return qLoadPlugin<PluginInterface, FactoryInterface>(loader, key, std::forward<Arg>(arg)); }

QT_END_NAMESPACE

#endif // QT_NO_QOBJECT

#endif // QFACTORYLOADER_P_H
