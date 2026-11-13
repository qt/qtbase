// Copyright (C) 2023 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#define QT_GUI_BUILD_REMOVED_API

#include "qtguiglobal.h"

QT_USE_NAMESPACE

#if QT_GUI_REMOVED_SINCE(6, 4)

#include "qpagesize.h" // removed duplicate declaration of op==
                       // (still caused an symbol on some platforms)

// #include "qotherheader.h"
// // implement removed functions from qotherheader.h
// order sections alphabetically

#endif // QT_GUI_REMOVED_SINCE(6, 4)

#if QT_GUI_REMOVED_SINCE(6, 6)

#include "qpixmapcache.h" // inlined API

// #include "qotherheader.h"
// // implement removed functions from qotherheader.h
// order sections alphabetically

#endif // QT_GUI_REMOVED_SINCE(6, 6)

#if QT_GUI_REMOVED_SINCE(6, 7)

#include "qtextdocument.h"

bool Qt::mightBeRichText(const QString& text)
{
    return Qt::mightBeRichText(qToStringViewIgnoringNull(text));
}

// #include "qotherheader.h"
// // implement removed functions from qotherheader.h
// order sections alphabetically

#endif // QT_GUI_REMOVED_SINCE(6, 7)

#if QT_GUI_REMOVED_SINCE(6, 8)

#include "qpagelayout.h"

bool QPageLayout::setMargins(const QMarginsF &margins)
{
    return setMargins(margins, OutOfBoundsPolicy::Reject);
}

bool QPageLayout::setLeftMargin(qreal leftMargin)
{
    return setLeftMargin(leftMargin, OutOfBoundsPolicy::Reject);
}

bool QPageLayout::setRightMargin(qreal rightMargin)
{
    return setRightMargin(rightMargin, OutOfBoundsPolicy::Reject);
}

bool QPageLayout::setTopMargin(qreal topMargin)
{
    return setTopMargin(topMargin, OutOfBoundsPolicy::Reject);
}

bool QPageLayout::setBottomMargin(qreal bottomMargin)
{
    return setBottomMargin(bottomMargin, OutOfBoundsPolicy::Reject);
}

// #include "qotherheader.h"
// // implement removed functions from qotherheader.h
// order sections alphabetically

#endif // QT_GUI_REMOVED_SINCE(6, 8)

#if QT_GUI_REMOVED_SINCE(6, 11)

#include "qpainter.h" // inlined API

#include "qquaternion.h" // inlined API (also one added Q_WEAK_OVERLOAD)


// #include "qotherheader.h"
// // implement removed functions from qotherheader.h
// order sections alphabetically

#endif // QT_GUI_REMOVED_SINCE(6, 11)

#if QT_GUI_REMOVED_SINCE(6, 12)

#ifndef QT_NO_CONTEXTMENU
#include <qpa/qwindowsysteminterface.h>

template<typename Delivery>
bool QWindowSystemInterface::handleContextMenuEvent(QWindow *window, bool mouseTriggered,
                                                    const QPoint &pos, const QPoint &globalPos,
                                                    Qt::KeyboardModifiers modifiers)
{
    return handleContextMenuEvent<Delivery>(window,
        mouseTriggered ? QPointingDevice::primaryPointingDevice()
                       : QInputDevice::primaryKeyboard(),
        pos, globalPos, modifiers);
}

#define INSTANTIATE_CONTEXT_MENU_HANDLER(Delivery) \
    template Q_GUI_EXPORT bool QWindowSystemInterface::handleContextMenuEvent< \
        QWindowSystemInterface::Delivery>(QWindow *, bool, const QPoint &, const QPoint &, \
                                          Qt::KeyboardModifiers);
INSTANTIATE_CONTEXT_MENU_HANDLER(DefaultDelivery)
INSTANTIATE_CONTEXT_MENU_HANDLER(SynchronousDelivery)
INSTANTIATE_CONTEXT_MENU_HANDLER(AsynchronousDelivery)
#undef INSTANTIATE_CONTEXT_MENU_HANDLER
#endif // QT_NO_CONTEXTMENU

// #include "qotherheader.h"
// // implement removed functions from qotherheader.h
// order sections alphabetically

#endif // QT_GUI_REMOVED_SINCE(6, 12)
