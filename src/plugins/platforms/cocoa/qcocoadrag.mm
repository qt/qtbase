// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// Qt-Security score:significant reason:default

#include <AppKit/AppKit.h>

#include "qcocoadrag.h"
#include "qmacclipboard.h"
#include "qcocoahelpers.h"

#include <QtGui/qfont.h>
#include <QtGui/qfontmetrics.h>
#include <QtGui/qpainter.h>
#include <QtGui/qutimimeconverter.h>
#include <QtGui/private/qcoregraphics_p.h>
#include <QtGui/private/qdnd_p.h>

#include <QtCore/qeventloop.h>
#include <QtCore/qscopeguard.h>
#include <QtCore/private/qcore_mac_p.h>

QT_USE_NAMESPACE

/*
    Provides the data of a pasteboard item in a dragging session by
    forwarding to the corresponding item on the pasteboard that
    QMacPasteboard has filled.

    The dragging session writes its items to the drag pasteboard
    itself, and refuses items that already belong to a pasteboard,
    so we can't hand it QMacPasteboard's items directly. Forwarding
    keeps QMacPasteboard's lazy promises intact.

    FIXME: Remove once QMacPasteboard can produce pasteboard items
    with data providers itself.
*/
@interface QT_MANGLE_NAMESPACE(QCocoaDragDataProvider) : NSObject <NSPasteboardItemDataProvider>
- (instancetype)initWithSourceItem:(NSPasteboardItem *)sourceItem;
@end

QT_NAMESPACE_ALIAS_OBJC_CLASS(QCocoaDragDataProvider);

@implementation QCocoaDragDataProvider {
    NSPasteboardItem *m_sourceItem;
}

- (instancetype)initWithSourceItem:(NSPasteboardItem *)sourceItem
{
    if ((self = [super init]))
        m_sourceItem = [sourceItem retain];
    return self;
}

- (void)dealloc
{
    [m_sourceItem release];
    [super dealloc];
}

- (void)pasteboard:(NSPasteboard *)pasteboard item:(NSPasteboardItem *)item
    provideDataForType:(NSPasteboardType)type
{
    Q_UNUSED(pasteboard);
    if (NSData *data = [m_sourceItem dataForType:type])
        [item setData:data forType:type];
}
@end

QT_BEGIN_NAMESPACE

using namespace Qt::StringLiterals;

static const int dragImageMaxChars = 26;

QCocoaDrag::QCocoaDrag() :
    m_drag(nullptr)
{
    m_lastEvent = nil;
    m_lastView = nil;
}

QCocoaDrag::~QCocoaDrag()
{
    [m_lastEvent release];
}

void QCocoaDrag::setLastInputEvent(NSEvent *event, NSView *view)
{
    [m_lastEvent release];
    m_lastEvent = [event copy];
    if (view != m_lastView)
        m_lastView = view;
}

QMimeData *QCocoaDrag::dragMimeData()
{
    if (m_drag)
        return m_drag->mimeData();

    return nullptr;
}

Qt::DropAction QCocoaDrag::defaultAction(Qt::DropActions possibleActions,
                                           Qt::KeyboardModifiers modifiers) const
{
    Qt::DropAction default_action = Qt::IgnoreAction;

    if (currentDrag()) {
        default_action = currentDrag()->defaultAction();
        possibleActions = currentDrag()->supportedActions();
    }

    if (default_action == Qt::IgnoreAction) {
        //This means that the drag was initiated by QDrag::start and we need to
        //preserve the old behavior
        default_action = Qt::CopyAction;
    }

    if (modifiers & Qt::ControlModifier && modifiers & Qt::AltModifier)
        default_action = Qt::LinkAction;
    else if (modifiers & Qt::AltModifier)
        default_action = Qt::CopyAction;
    else if (modifiers & Qt::ControlModifier)
        default_action = Qt::MoveAction;

#ifdef QDND_DEBUG
    qDebug("possible actions : %s", dragActionsToString(possibleActions).latin1());
#endif

    // Check if the action determined is allowed
    if (!(possibleActions & default_action)) {
        if (possibleActions & Qt::CopyAction)
            default_action = Qt::CopyAction;
        else if (possibleActions & Qt::MoveAction)
            default_action = Qt::MoveAction;
        else if (possibleActions & Qt::LinkAction)
            default_action = Qt::LinkAction;
        else
            default_action = Qt::IgnoreAction;
    }

#ifdef QDND_DEBUG
    qDebug("default action : %s", dragActionsToString(default_action).latin1());
#endif

    return default_action;
}


Qt::DropAction QCocoaDrag::drag(QDrag *o)
{
    m_executed_drop_action = Qt::IgnoreAction;
    if (!m_lastView) {
        [m_lastEvent release];
        m_lastEvent = nil;
        return m_executed_drop_action;
    }

    m_drag = o;

    if (maybeDragMultipleItems())
        return m_executed_drop_action;

    QMacPasteboard dragBoard(CFStringRef(NSPasteboardNameDrag), QUtiMimeConverter::HandlerScopeFlag::DnD);
    m_drag->mimeData()->setData("application/x-qt-mime-type-name"_L1, QByteArray("dummy"));
    dragBoard.setMimeData(m_drag->mimeData(), QMacPasteboard::LazyRequest);

    QPoint hotSpot = m_drag->hotSpot();
    QPixmap pm = dragPixmap(m_drag, hotSpot);
    NSImage *dragImage = [NSImage imageFromQImage:pm.toImage()];
    Q_ASSERT(dragImage);

    NSPoint event_location = [m_lastEvent locationInWindow];
    NSWindow *theWindow = [m_lastEvent window];
    Q_ASSERT(theWindow);
    event_location.x -= hotSpot.x();
    CGFloat flippedY = dragImage.size.height - hotSpot.y();
    event_location.y -= flippedY;
    NSSize mouseOffset_unused = NSMakeSize(0.0, 0.0);
    NSPasteboard *pboard = [NSPasteboard pasteboardWithName:NSPasteboardNameDrag];

    [theWindow dragImage:dragImage
        at:event_location
        offset:mouseOffset_unused
        event:m_lastEvent
        pasteboard:pboard
        source:m_lastView
        slideBack:YES];

    m_drag = nullptr;
    return m_executed_drop_action;
}

bool QCocoaDrag::maybeDragMultipleItems()
{
    Q_ASSERT(m_drag && m_drag->mimeData());
    Q_ASSERT(m_executed_drop_action == Qt::IgnoreAction);

    const QMacAutoReleasePool pool;

    NSView *view = m_lastView ? static_cast<NSView*>(m_lastView) : m_lastEvent.window.contentView;
    if (![view respondsToSelector:@selector(draggingSession:sourceOperationMaskForDraggingContext:)])
        return false;

    auto *sourceView = static_cast<NSView<NSDraggingSource>*>(view);

    if (m_drag->mimeData()->urls().size() <= 1) {
        // Good old -dragImage: works perfectly for this ...
        return false;
    }

    // Let QMacPasteboard fill a private pasteboard, and build the dragging
    // items from that, as the dragging session writes the items to the drag
    // pasteboard itself. The private pasteboard and the QMacPasteboard need
    // to live for the duration of the drag, to keep the lazy promises.
    NSPasteboard *sourceBoard = [NSPasteboard pasteboardWithUniqueName];
    auto releaseSourceBoard = qScopeGuard([sourceBoard]{
        [sourceBoard releaseGlobally];
    });

    QMacPasteboard qtSourceBoard(CFStringRef(sourceBoard.name), QUtiMimeConverter::HandlerScopeFlag::DnD);
    m_drag->mimeData()->setData("application/x-qt-mime-type-name"_L1, QByteArray("dummy"));
    qtSourceBoard.setMimeData(m_drag->mimeData(), QMacPasteboard::LazyRequest);

    QPoint hotSpot = m_drag->hotSpot();
    const auto pixmap = dragPixmap(m_drag, hotSpot);
    NSImage *dragImage = [NSImage imageFromQImage:pixmap.toImage()];
    Q_ASSERT(dragImage);

    NSMutableArray<NSDraggingItem *> *dragItems = [[[NSMutableArray alloc] init] autorelease];

    // The dragging frame is where the image is when the drag starts, in the
    // (flipped) coordinate system of the source view. If we knew the rect of the
    // source item we could use that, and AppKit would keep the image's offset
    // from the cursor, or animate it to the cursor as the drag leaves the window.
    // QDrag doesn't give us that, so place the image under the cursor, respecting
    // the hotspot.
    const NSPoint cursorLocation = [sourceView convertPoint:m_lastEvent.locationInWindow fromView:nil];
    const NSPoint itemLocation = NSMakePoint(cursorLocation.x - hotSpot.x(), cursorLocation.y - hotSpot.y());
    const NSRect itemFrame = NSMakeRect(itemLocation.x, itemLocation.y,
                                        dragImage.size.width, dragImage.size.height);

    // One dragging item per item on the source pasteboard, so that the data
    // is grouped the same way QMacPasteboard grouped it. The image already
    // shows all the dragged data, so we only set it on the first item.
    NSImage *imageOrNil = dragImage;
    for (NSPasteboardItem *sourceItem in sourceBoard.pasteboardItems) {
        auto *dataProvider = [[[QCocoaDragDataProvider alloc] initWithSourceItem:sourceItem] autorelease];
        auto *pasteboardItem = [[[NSPasteboardItem alloc] init] autorelease];
        [pasteboardItem setDataProvider:dataProvider forTypes:sourceItem.types];

        auto *dragItem = [[[NSDraggingItem alloc] initWithPasteboardWriter:pasteboardItem] autorelease];
        [dragItem setDraggingFrame:itemFrame contents:imageOrNil];
        imageOrNil = nil;
        [dragItems addObject:dragItem];
    }

    if (dragItems.count) {
        [sourceView beginDraggingSessionWithItems:dragItems event:m_lastEvent source:sourceView];
        QEventLoop eventLoop;
        QScopedValueRollback updateGuard(m_internalDragLoop, &eventLoop);
        eventLoop.exec();
    }

    return true;
}

void QCocoaDrag::setAcceptedAction(Qt::DropAction act)
{
    m_executed_drop_action = act;
}

void QCocoaDrag::exitDragLoop()
{
    if (m_internalDragLoop) {
        Q_ASSERT(m_internalDragLoop->isRunning());
        m_internalDragLoop->exit();
    }
}


QPixmap QCocoaDrag::dragPixmap(QDrag *drag, QPoint &hotSpot) const
{
    const QMimeData* data = drag->mimeData();
    QPixmap pm = drag->pixmap();

    if (pm.isNull()) {
        QFont f(qApp->font());
        f.setPointSize(12);
        QFontMetrics fm(f);

        if (data->hasImage()) {
            QImage img = data->imageData().value<QImage>();
            if (!img.isNull()) {
                pm = QPixmap::fromImage(std::move(img)).scaledToWidth(dragImageMaxChars *fm.averageCharWidth());
            }
        }

        if (pm.isNull() && (data->hasText() || data->hasUrls()) ) {
            QString s = data->hasText() ? data->text() : data->urls().constFirst().toString();
            if (s.length() > dragImageMaxChars)
                s = s.left(dragImageMaxChars -3) + QChar(0x2026);
            if (!s.isEmpty()) {
                const int width = fm.horizontalAdvance(s);
                const int height = fm.height();
                if (width > 0 && height > 0) {
                    qreal dpr = 1.0;
                    QWindow *window = qobject_cast<QWindow *>(drag->source());
                    if (!window && drag->source()->metaObject()->indexOfMethod("_q_closestWindowHandle()") != -1) {
                        QMetaObject::invokeMethod(drag->source(), "_q_closestWindowHandle",
                            Q_RETURN_ARG(QWindow *, window));
                    }
                    if (!window)
                        window = qApp->focusWindow();

                    if (window)
                        dpr = window->devicePixelRatio();

                    pm = QPixmap(width * dpr, height * dpr);
                    pm.setDevicePixelRatio(dpr);
                    QPainter p(&pm);
                    p.fillRect(0, 0, pm.width(), pm.height(), Qt::color0);
                    p.setPen(Qt::color1);
                    p.setFont(f);
                    p.drawText(0, fm.ascent(), s);
                    p.end();
                    hotSpot = QPoint(width / 2, height / 2);
                }
            }
        }
    }

    if (pm.isNull())
        pm = defaultPixmap();

    return pm;
}

QCocoaDropData::QCocoaDropData(NSPasteboard *pasteboard)
{
    dropPasteboard = reinterpret_cast<CFStringRef>(const_cast<const NSString *>([pasteboard name]));
    CFRetain(dropPasteboard);
}

QCocoaDropData::~QCocoaDropData()
{
    CFRelease(dropPasteboard);
}

QStringList QCocoaDropData::formats_sys() const
{
    QStringList formats;
    PasteboardRef board;
    if (PasteboardCreate(dropPasteboard, &board) != noErr) {
        qDebug("DnD: Cannot get PasteBoard!");
        return formats;
    }
    formats = QMacPasteboard(board, QUtiMimeConverter::HandlerScopeFlag::DnD).formats();
    return formats;
}

QVariant QCocoaDropData::retrieveData_sys(const QString &mimeType, QMetaType) const
{
    QVariant data;
    PasteboardRef board;
    if (PasteboardCreate(dropPasteboard, &board) != noErr) {
        qDebug("DnD: Cannot get PasteBoard!");
        return data;
    }
    data = QMacPasteboard(board, QUtiMimeConverter::HandlerScopeFlag::DnD).retrieveData(mimeType);
    CFRelease(board);
    return data;
}

bool QCocoaDropData::hasFormat_sys(const QString &mimeType) const
{
    bool has = false;
    PasteboardRef board;
    if (PasteboardCreate(dropPasteboard, &board) != noErr) {
        qDebug("DnD: Cannot get PasteBoard!");
        return has;
    }
    has = QMacPasteboard(board, QUtiMimeConverter::HandlerScopeFlag::DnD).hasFormat(mimeType);
    CFRelease(board);
    return has;
}


QT_END_NAMESPACE

