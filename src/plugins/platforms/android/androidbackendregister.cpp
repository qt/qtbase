// Copyright (C) 2024 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// Qt-Security score:significant reason:default

#include "androidbackendregister.h"

#include "androidjnimain.h"

QT_BEGIN_NAMESPACE

Q_LOGGING_CATEGORY(lcAndroidBackendRegister, "qt.qpa.androidbackendregister")

Q_DECLARE_JNI_CLASS(BackendRegister, "org/qtproject/qt/android/BackendRegister");

bool AndroidBackendRegister::registerNatives()
{
    return QtJniTypes::BackendRegister::registerNativeMethods(
            { Q_JNI_NATIVE_SCOPED_METHOD(isNull, AndroidBackendRegister),
              Q_JNI_NATIVE_SCOPED_METHOD(registerBackend, AndroidBackendRegister),
              Q_JNI_NATIVE_SCOPED_METHOD(unregisterBackend, AndroidBackendRegister) });
}

// Keyed by the JNI form of the name, which is what Traits::className() gives.
static QByteArray interfaceName(jclass interfaceClass)
{
    const QJniObject classObject(static_cast<jobject>(interfaceClass));
    QByteArray name = classObject.callMethod<QString>("getName").toUtf8();
    name.replace('.', '/');
    return name;
}

jboolean AndroidBackendRegister::isNull(JNIEnv *, jclass)
{
    return QtAndroid::backendRegister() == nullptr;
}

void AndroidBackendRegister::registerBackend(JNIEnv *, jclass, jclass interfaceClass,
                                             jobject interface)
{
    if (AndroidBackendRegister *reg = QtAndroid::backendRegister()) {
        QMutexLocker lock(&reg->m_registerMutex);
        reg->m_register[interfaceName(interfaceClass)] = QJniObject(interface);
    } else {
        qCWarning(lcAndroidBackendRegister)
                << "AndroidBackendRegister pointer is null, cannot register functionality";
    }
}

void AndroidBackendRegister::unregisterBackend(JNIEnv *, jclass, jclass interfaceClass)
{
    if (AndroidBackendRegister *reg = QtAndroid::backendRegister()) {
        QMutexLocker lock(&reg->m_registerMutex);
        reg->m_register.remove(interfaceName(interfaceClass));
    } else {
        qCWarning(lcAndroidBackendRegister)
                << "AndroidBackendRegister pointer is null, cannot unregister functionality";
    }
}

QT_END_NAMESPACE
