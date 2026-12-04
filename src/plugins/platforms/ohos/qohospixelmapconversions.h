// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSPIXELMAPCONVERSIONS_H
#define QOHOSPIXELMAPCONVERSIONS_H

#include <QtCore/private/qcore_ohos_p.h>
#include <QtCore/qglobal.h>
#include <QtGui/qimage.h>
#include <multimedia/image_framework/image/pixelmap_native.h>

QT_BEGIN_NAMESPACE

QImage createQImageFromNativePixelMap(::OH_PixelmapNative *pixelMap);
::PIXELMAP_ALPHA_TYPE getPixelMapAlphaType(::OH_PixelmapNative *pixelMap);

QNapi::Object makeDisplayDensityScaledJsPixelMapFromQImage(QOhosJsState &jsState, const QImage &image);

QT_END_NAMESPACE

#endif
