// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include <qohosfloatingwindow.h>

#include <QtCore/private/qohoslogger_p.h>
#include "QtGui/private/qguiapplication_p.h"
#include <QtGui/private/qwindow_p.h>
#include <algorithm>
#include <qohosdeviceinfo_p.h>
#include <qohosinputcontext.h>
#include <qohosinputmethodeventhandler.h>
#include <qohosjsmain.h>
#include <qohosplatformbackingstore.h>
#include <qohosplatformintegration.h>
#include <qohosplatformwindow.h>
#include <qohosruntimedevicetypeandmode.h>
#include <qohossettings.h>
#include <render/qohossurface.h>
#include <render/qohoswindowproxy.h>
#include <render/qwindowproxyregistry.h>

QT_BEGIN_NAMESPACE

namespace {

bool isWindowRotatedByTabletScreenRotation(
    QWindow *window, QOhosWindowProxy::RectChangeOptions rectChangeOptions)
{
    return !QOhosSettings::instance().isWindowPcModeEnabled()
        && rectChangeOptions.rect.isValid()
        && window->geometry() != rectChangeOptions.rect
        && rectChangeOptions.reason == QOhosWindowProxy::RectChangeReason::UNDEFINED;
}

bool shouldClearQtFocusOnSystemFocusLoss(QWindow *windowLosingSystemFocus)
{
    auto *focusWindow = QGuiApplicationPrivate::focus_window;
    if (!focusWindow)
        return false;
    return focusWindow == windowLosingSystemFocus
        || windowLosingSystemFocus->isAncestorOf(focusWindow, QWindow::ExcludeTransients)
        || QOhosPlatformWindow::platformWindowFlagsForQWindow(focusWindow)
               .testFlag(Qt::WindowDoesNotAcceptFocus);
}

bool anyQtWindowHoldsSystemFocus()
{
    return !QWindowProxyRegistry::instance().queryWindowsWithSystemWindowAndFocus().empty();
}

QOhosFloatingWindow *parentFloatingWindowOfEmbeddedWindowOrNull(QWindow *window)
{
    auto *parentWindow = window->parent();
    if (!parentWindow || !QOhosPlatformWindow::isEmbeddedWindow(window))
        return nullptr;

    return static_cast<QOhosFloatingWindow *>(parentWindow->handle());
}

QOhosFloatingWindow *floatingWindowHandlingNodeFocusOrNull(QWindow *window)
{
    while (auto *parentWindow = parentFloatingWindowOfEmbeddedWindowOrNull(window))
        window = parentWindow->window();
    return static_cast<QOhosFloatingWindow *>(window->handle());
}

bool qtFocusIsInWindowTree(QWindow *window)
{
    auto *focusWindow = QGuiApplicationPrivate::focus_window;
    return focusWindow
        && (focusWindow == window
            || window->isAncestorOf(focusWindow, QWindow::ExcludeTransients));
}

bool anotherQtWindowHoldsSystemFocus(QWindow *window, const QWindowList &systemFocusedWindows)
{
    return std::any_of(systemFocusedWindows.begin(), systemFocusedWindows.end(), [window](QWindow *otherWindow) {
        return otherWindow != window;
    });
}

}

QOhosFloatingWindow::QOhosFloatingWindow(QWindow *window)
: QOhosPlatformWindow(window)
{
}

QOhosFloatingWindow::~QOhosFloatingWindow() = default;

void QOhosFloatingWindow::setGeometry(const QRect &rect)
{
    auto *view = ownedViewOrNull();
    bool geometryControlledBySystem =
        !QOhosSettings::instance().isWindowPcModeEnabled()
        && view != nullptr
        && view->viewType() == QOhosView::ViewType::MainWindow;

    if (geometryControlledBySystem) {
        const auto actualGeometry = QPlatformWindow::geometry();
        QPlatformWindow::setGeometry(rect);
        setWindowGeometryFromOhos(actualGeometry);
        return;
    }

    auto *targetScreen = geometryConversionScreen(rect);
    const bool onlyFramePositionChanged =
        qt_window_private(window())->positionPolicy == QWindowPrivate::WindowFrameInclusive
        && rect.size() == geometry().size();
    QOhosPlatformWindow::setGeometry(rect);
    m_lastRequestRecordedAsNormalGeometry =
        !windowStates().testAnyFlags(Qt::WindowMaximized | Qt::WindowFullScreen);
    if (m_lastRequestRecordedAsNormalGeometry)
        m_optNormalGeometry = geometry();
    const auto frameGeometry = lastRequestedWindowFrameGeometry();

    if (view != nullptr) {
        if (!qt_window_private(window())->positionAutomatic)
            view->setPosition(frameGeometry.topLeft());
        if (!onlyFramePositionChanged)
            view->setSize(frameGeometry.size());

        const QSize sizeBeforeRequest = lastReportedWindowGeometry().size();
        if (view->viewType() == QOhosView::ViewType::EmbeddedWindow)
            setWindowGeometryFromOhos(rect);

        if (rect.size() != sizeBeforeRequest)
            m_optSizeBeforeResizeRequest = sizeBeforeRequest;
        else
            m_optSizeBeforeResizeRequest.reset();
    }

    if (targetScreen != nullptr && targetScreen != QPlatformWindow::screen()) {
        QWindowSystemInterface::handleWindowScreenChanged<QWindowSystemInterface::SynchronousDelivery>(
            window(), targetScreen->screen());
    }
}

QRect QOhosFloatingWindow::normalGeometry() const
{
    return m_optNormalGeometry.value_or(QRect());
}

void QOhosFloatingWindow::setVisible(bool visible)
{
    if (!visible) {
        if (m_view->viewType() != QOhosView::ViewType::EmbeddedWindow
            && isFloatingAsRequestedAndReported()) {
            resetRequestedWindowFrameGeometryToCurrent();
        }
        m_view->hide();
    } else {
        m_view->showImmediate();
    }
    startAsyncWaitForNodeResizeIfNeeded();
}

WId QOhosFloatingWindow::winId() const
{
    auto windowObjectName = window()->objectName();

    qOhosPrintfDebug(
        "%s: winId called for window named: \"%s\"",
        Q_FUNC_INFO,
        windowObjectName.toStdString().c_str());

    return reinterpret_cast<WId>(m_view->viewWindowId());
}

void QOhosFloatingWindow::raise()
{
    auto *view = ownedViewOrNull();
    if (view != nullptr) {
        view->raise();
        window()->requestUpdate();
    }
}

void QOhosFloatingWindow::lower()
{
    auto *view = ownedViewOrNull();
    if (view != nullptr) {
        view->lower();
        window()->requestUpdate();
    }
}

QOhosSurface *QOhosFloatingWindow::ownedSurfaceOrNull() const
{
    auto *view = ownedViewOrNull();
    return view != nullptr ? view->surfaceOrNull() : nullptr;
}

QOhosView *QOhosFloatingWindow::ownedViewOrNull() const
{
    return m_view.get();
}

void QOhosFloatingWindow::initialize()
{
    QOhosPlatformWindow::initialize();
    m_view = QOhosView::createForWindow(this, propertiesProvider());

    auto *qWindow = window();

    // HACK
    // There is no functionality to fetch the initial window status from ohos
    // We can only listen for the changes - we need to assume sane default for tablets
    // so assign the default most-likely status of the tablet here.
    if (m_view->viewType() == QOhosView::ViewType::MainWindow
        && !QOhosSettings::instance().isWindowPcModeEnabled()
        && !m_lastWindowStatusType.has_value()) {
        m_lastWindowStatusType = QOhosWindowProxy::WindowStatusType::FULL_SCREEN;
    }

    if (isFloatingAsRequestedAndReported()) {
        m_optNormalGeometry = geometry();
        m_optConfirmedNormalGeometry = m_optNormalGeometry;
    }

    QObject::connect(
        m_view.get(), &QOhosView::externalContentInteractionDetected,
        qWindow, &QOhosPlatformWindow::closeAllActivePopups);

    QObject::connect(
        m_view.get(), &QOhosView::nodeAreaChanged, m_view.get(),
        [this](QArkUi::QQtEmbeddedWindowNode::NodeAreaInfo event) {
            handleNodeResizeEvent(event);
        });

    QObject::connect(
        m_view.get(), &QOhosView::windowEvent,
        qWindow,
        [this](QOhosWindowProxy::WindowEvent evt) { handleWindowEvent(evt); });

    QObject::connect(
        m_view.get(), &QOhosView::xComponentFocusChanged,
        qWindow,
        [this](bool focused, QWindow *otherQtWindow, const QWindowList &systemFocusedWindows) {
            if (focused)
                handleNodeFocusGained(systemFocusedWindows);
            else
                handleNodeFocusLost(otherQtWindow, systemFocusedWindows);
        });

    QObject::connect(
        m_view.get(), &QOhosView::windowStatusChange,
        qWindow,
        [this](QOhosWindowProxy::WindowStatus evt) { handleWindowStatusChange(evt); });

    QObject::connect(
        m_view.get(), &QOhosView::windowVisibilityChange,
        qWindow,
        [this](bool visible) { handleWindowVisibilityChange(visible); });

    QObject::connect(
        m_view.get(), &QOhosView::windowResizeRejected,
        qWindow,
        [this](QSize rejectedSize) { handleWindowResizeRejected(rejectedSize); });

    QObject::connect(
        m_view.get(), &QOhosView::windowMoveRejected,
        qWindow,
        [this](QPoint rejectedPosition) { handleWindowMoveRejected(rejectedPosition); });

    bool monitorAvoidAreaChange =
        !(isHandheldDeviceType() && m_view->viewType() == QOhosView::ViewType::SubWindow);

    if (monitorAvoidAreaChange) {
        QObject::connect(
            m_view.get(), &QOhosView::avoidAreaChanged,
            qWindow,
            [this](QOhosWindowProxy::AvoidAreaType avoidAreaType,
                   const QOhosWindowProxy::AvoidArea &systemAvoidArea) {
                handleAvoidAreaChanged(avoidAreaType, systemAvoidArea);
            });
    }

    QObject::connect(
        m_view.get(), &QOhosView::windowRectChangedInGlobalDisplay,
        qWindow,
        [this](const QOhosWindowProxy::RectChangeOptions &rectChangeOptions) {
            handleWindowRectChanged(rectChangeOptions);
        });

    QObject::connect(qWindow, &QWindow::modalityChanged, m_view.get(), &QOhosView::setModality);

    QObject::connect(qWindow, &QWindow::screenChanged, m_view.get(), [this]() { propagateSizeHints(); });

    QObject::connect(
        m_view.get(), &QOhosView::surfaceStatusChanged,
        qWindow,
        [this](const std::optional<QSize> &optSurfaceSize) { handleSurfaceStatusChanged(optSurfaceSize); });

    QObject::connect(qWindow, &QWindow::windowTitleChanged, m_view.get(), &QOhosView::setTitle);

    QObject::connect(
        m_view.get(), &QOhosView::windowDisplayIdChanged,
        qWindow,
        [this](QOhosDisplayInfo::JsDisplayId displayId) { handleWindowDisplayIdChanged(displayId); });
}

void QOhosFloatingWindow::onWindowFlagsChanged(
    Qt::WindowFlags previousWindowFlags, Qt::WindowFlags currentWindowFlags)
{
    auto *view = ownedViewOrNull();
    if (view == nullptr)
        return;

    view->handleWindowFlagsChange(previousWindowFlags, currentWindowFlags);
}

void QOhosFloatingWindow::onWindowStateChanged(
    Qt::WindowStates oldWindowState, Qt::WindowStates currentWindowState)
{
    auto *view = ownedViewOrNull();
    if (view == nullptr)
        return;

    view->handleWindowStateChange(oldWindowState, currentWindowState);
}

void QOhosFloatingWindow::internalHijackSystemFocusAsPopup()
{
    QWindowSystemInterface::handleFocusWindowChanged(window(), Qt::PopupFocusReason);
}

void QOhosFloatingWindow::focusHijackingPopupHidden()
{
    auto systemFocusedWindows = QWindowProxyRegistry::instance().queryWindowsWithSystemWindowAndFocus();
    QWindowSystemInterface::handleFocusWindowChanged(
        !systemFocusedWindows.empty() ? systemFocusedWindows.front() : nullptr,
        Qt::ActiveWindowFocusReason);
}

void QOhosFloatingWindow::setMask(const QRegion &region)
{
    m_windowMask = region;

    auto *view = ownedViewOrNull();
    if (view == nullptr)
        return;

    view->setWindowMask(QOhosWindowProxy::WindowMask{region});
}

bool QOhosFloatingWindow::startSystemMove()
{
    auto *view = ownedViewOrNull();
    if (view != nullptr)
        return view->startMoving();
    return false;
}

void QOhosFloatingWindow::requestActivateWindow()
{
    if (windowFlags().testFlag(Qt::WindowDoesNotAcceptFocus) && window()->type() == Qt::Popup) {
        internalHijackSystemFocusAsPopup();
        return;
    }

    QOhosPlatformWindow::requestActivateWindow();
}

void QOhosFloatingWindow::handleNodeFocusGained(const QWindowList &systemFocusedWindows)
{
    if (auto *parentWindow = parentFloatingWindowOfEmbeddedWindowOrNull(window())) {
        parentWindow->handleNodeFocusGained(systemFocusedWindows);
        return;
    }
    if (!systemFocusedWindows.contains(window()))
        return;

    auto *inputContext = qobject_cast<QOhosInputContext *>(QOhosPlatformIntegration::instance()->inputContext());
    if (!qtFocusIsInWindowTree(window())) {
        if (inputContext)
            inputContext->cancelInvalidatedInputMethodConnectionRestore();
        activateFromOhos();
    } else if (inputContext) {
        inputContext->restoreInvalidatedInputMethodConnection();
    }
}

void QOhosFloatingWindow::handleNodeFocusLost(QWindow *otherQtWindow, const QWindowList &systemFocusedWindows)
{
    if (auto *parentWindow = parentFloatingWindowOfEmbeddedWindowOrNull(window())) {
        parentWindow->handleNodeFocusLost(otherQtWindow, systemFocusedWindows);
        return;
    }
    if (!systemFocusedWindows.contains(window()))
        return;

    auto *otherWindow = otherQtWindow
        ? floatingWindowHandlingNodeFocusOrNull(otherQtWindow)
        : nullptr;
    if (otherWindow == this)
        return;
    const bool focusStaysInQt = otherWindow && systemFocusedWindows.contains(otherWindow->window());

    m_activationEventDeferredUntilExposed.reset();
    m_activationEventDeferredUntilWindowUnblocked.reset();

    auto *inputContext = qobject_cast<QOhosInputContext *>(QOhosPlatformIntegration::instance()->inputContext());
    if (inputContext)
        inputContext->invalidateInputMethodConnection();
    if (!focusStaysInQt)
        deactivateFromOhos([&] { return anotherQtWindowHoldsSystemFocus(window(), systemFocusedWindows); });
}

void QOhosFloatingWindow::activateFromOhos()
{
    auto *qWindow = window();

    if (m_view->viewType() != QOhosView::ViewType::EmbeddedWindow && !isExposed()) {
        m_activationEventDeferredUntilExposed = QOhosWindowProxy::WindowEvent {
            .type = QOhosWindowProxy::WindowEventType::WINDOW_ACTIVE,
        };
        return;
    }

    QWindow *modalWindow = nullptr;
    if (QGuiApplicationPrivate::instance()->isWindowBlocked(qWindow, &modalWindow)
        && qWindow != modalWindow) {
        if (qWindow->isTopLevel())
            m_activationEventDeferredUntilWindowUnblocked = QOhosWindowProxy::WindowEvent {
                .type = QOhosWindowProxy::WindowEventType::WINDOW_ACTIVE,
            };
        modalWindow->requestActivate();
        return;
    }

    if (checkWindowAcceptsFocus() && checkWindowAcceptsInput()) {
        QWindowSystemInterface::handleFocusWindowChanged(qWindow, Qt::ActiveWindowFocusReason);
        notifyInputSystemsWindowActiveStatusChanged(true);
    }
}

void QOhosFloatingWindow::deactivateFromOhos(const QOhosSupplier<bool> &otherQtWindowHoldsSystemFocus)
{
    auto *qWindow = window();
    if (!checkWindowAcceptsFocus() || !checkWindowAcceptsInput())
        return;
    if (shouldClearQtFocusOnSystemFocusLoss(qWindow) && !otherQtWindowHoldsSystemFocus())
        QWindowSystemInterface::handleFocusWindowChanged(nullptr, Qt::ActiveWindowFocusReason);
    notifyInputSystemsWindowActiveStatusChanged(false);
}

void QOhosFloatingWindow::handleWindowEvent(QOhosWindowProxy::WindowEvent evt)
{
    auto *qWindow = window();
    auto previousWindowEventType = std::exchange(m_lastWindowEventType, evt.type);

    if (evt.type != QOhosWindowProxy::WindowEventType::WINDOW_SHOWN)
        m_activationEventDeferredUntilWindowUnblocked.reset();
    if (evt.type == QOhosWindowProxy::WindowEventType::WINDOW_INACTIVE
        || evt.type == QOhosWindowProxy::WindowEventType::WINDOW_HIDDEN) {
        m_activationEventDeferredUntilExposed.reset();
    }

    switch (evt.type) {
    case QOhosWindowProxy::WindowEventType::WINDOW_ACTIVE:
        activateFromOhos();
        break;
    case QOhosWindowProxy::WindowEventType::WINDOW_INACTIVE:
    {
        auto *inputContext = qobject_cast<QOhosInputContext *>(QOhosPlatformIntegration::instance()->inputContext());
        if (inputContext)
            inputContext->releaseInvalidatedInputMethodConnection();
        deactivateFromOhos(anyQtWindowHoldsSystemFocus);
        break;
    }
    case QOhosWindowProxy::WindowEventType::WINDOW_HIDDEN:
        if (!checkWindowAcceptsFocus() && QGuiApplicationPrivate::focus_window == qWindow)
            focusHijackingPopupHidden();
        updateMinimizedFromPlatformVisibility(false);
        setShownFromOhos(false);
        break;
    case QOhosWindowProxy::WindowEventType::WINDOW_SHOWN:
        // HACK
        // This is a fix for the windows hidden using `QWidget::hide()`.
        // When a window is hidden and then bring back from the system Dock
        // Qt side keeps wrong (hidden) state. This causes different issues due to
        // improper state. To fix it - change visibility state based on the system
        // window state.
        if (previousWindowEventType == QOhosWindowProxy::WindowEventType::WINDOW_HIDDEN && !qWindow->isVisible())
            qWindow->setVisible(true);
        updateMinimizedFromPlatformVisibility(true);
        setShownFromOhos(true);
        startAsyncWaitForNodeResizeIfNeeded();
        break;
    case QOhosWindowProxy::WindowEventType::WINDOW_DESTROYED:
        notifyWindowDestroyedFromOhos();
        return;
    }
}

void QOhosFloatingWindow::updateMinimizedFromPlatformVisibility(bool platformShown)
{
    if (m_view->viewType() != QOhosView::ViewType::SubWindow)
        return;

    const bool platformHidden = !platformShown;
    if (platformHidden && !window()->isVisible())
        return;

    auto states = windowStates();
    if (states.testFlag(Qt::WindowMinimized) == platformHidden)
        return;

    states.setFlag(Qt::WindowMinimized, platformHidden);
    setWindowStateFromOhos(states);
}

void QOhosFloatingWindow::handleWindowStatusChange(QOhosWindowProxy::WindowStatus evt)
{
    auto *qWindow = window();
    qCDebug(
        QtForOhos,
        "Window status changed, window: %p(%s) status: %d",
        qWindow,
        qPrintable(qWindow->objectName()),
        evt.type);

    // Drop duplicate FULL_SCREEN notifications; MainWindow views in non-PC mode
    // are exempt because initialize() pre-seeds their status to FULL_SCREEN.
    if (m_lastWindowStatusType == evt.type
        && m_lastWindowStatusType == QOhosWindowProxy::WindowStatusType::FULL_SCREEN
        && !(m_view->viewType() == QOhosView::ViewType::MainWindow
             && !QOhosSettings::instance().isWindowPcModeEnabled())) {
        qCDebug(QtForOhos, "Window status is the same as the previous one");
        return;
    }

    Qt::WindowStates windowStatesToSet = windowStates();
    m_lastWindowStatusType = evt.type;

    switch (evt.type) {
    // NOTE - Qt::WindowFullScreen and Qt::WindowMaximized represent the exact same
    // OHOS Window state.
    case QOhosWindowProxy::WindowStatusType::FULL_SCREEN:
    case QOhosWindowProxy::WindowStatusType::MAXIMIZE:
        windowStatesToSet = m_view->isFullscreenImmersiveModeEnabled()
            ? Qt::WindowState::WindowFullScreen
            : Qt::WindowState::WindowMaximized;
        break;
    case QOhosWindowProxy::WindowStatusType::MINIMIZE:
        if (m_view->consumePendingSelfMinimizeEcho()) {
            // The window is hidden in Qt's view, so ignore this echo entirely.
            // Deliberately skip setWindowStateFromOhos() and the node-resize
            // reconciliation below: reporting WindowMinimized would cause a
            // spurious restore -> QShowEvent, and the reconciliation would apply
            // the minimized node's geometry to a window Qt still considers to be
            // at its normal (pre-hide) geometry. showImmediate() reconciles it
            // when the window is shown again.
            return;
        }
        windowStatesToSet.setFlag(Qt::WindowState::WindowMinimized);
        break;
    case QOhosWindowProxy::WindowStatusType::UNDEFINED:
    case QOhosWindowProxy::WindowStatusType::FLOATING:
    case QOhosWindowProxy::WindowStatusType::SPLIT_SCREEN:
        windowStatesToSet = Qt::WindowState::WindowNoState;
        break;
    }

    setWindowStateFromOhos(windowStatesToSet);

    // HACK
    // There is no functionality in OHOS to fetch the window status that would allow checking
    // the value while processing the WINDOW_SHOWN window event type. Therefore, the window
    // geometry view needs to be recalculated with any change.
    startAsyncWaitForNodeResizeIfNeeded();
}

void QOhosFloatingWindow::handleWindowVisibilityChange(bool visible)
{
    auto *qWindow = window();
    qCDebug(
        QtForOhos,
        "Window %p(%s) visibility changed: %s",
        qWindow,
        qPrintable(qWindow->objectName()),
        visible ? "true" : "false");
    if (visible && m_windowMask.has_value())
        m_view->setWindowMask(QOhosWindowProxy::WindowMask{m_windowMask.value()});

    setShownFromOhos(visible);
}

void QOhosFloatingWindow::setShownFromOhos(bool shown)
{
    m_shownFromOhos = shown;
    updateExposedFromOhos();
}

void QOhosFloatingWindow::updateExposedFromOhos()
{
    const bool exposed = m_shownFromOhos && m_view->surfaceOrNull();
    if (exposed == isExposed())
        return;

    setExposedFromOhos(exposed);
    activateIfDeferredUntilExposed();
}

void QOhosFloatingWindow::activateIfDeferredUntilExposed()
{
    if (!isExposed())
        return;

    if (auto deferredActivationEvent = std::exchange(m_activationEventDeferredUntilExposed, std::nullopt))
        handleWindowEvent(*deferredActivationEvent);
}

void QOhosFloatingWindow::handleAvoidAreaChanged(
    QOhosWindowProxy::AvoidAreaType avoidAreaType,
    const QOhosWindowProxy::AvoidArea &systemAvoidArea)
{
    const auto &cached = m_avoidAreaCache[avoidAreaType];

    bool actuallyChanged =
        cached.visible != systemAvoidArea.visible
        || cached.leftRect != systemAvoidArea.leftRect
        || cached.rightRect != systemAvoidArea.rightRect
        || cached.bottomRect != systemAvoidArea.bottomRect
        || cached.topRect != systemAvoidArea.topRect;

    if (actuallyChanged) {
        m_avoidAreaCache[avoidAreaType] = systemAvoidArea;
        qCDebug(QtForOhos) << "Avoid area changed:"
            << static_cast<int>(avoidAreaType)
            << "visible:" << systemAvoidArea.visible
            << "top:" <<  systemAvoidArea.topRect
            << "left:" <<  systemAvoidArea.leftRect
            << "right:" <<  systemAvoidArea.rightRect
            << "bottom:" <<  systemAvoidArea.bottomRect;
        startAsyncWaitForNodeResizeIfNeeded();
    }
}

void QOhosFloatingWindow::handleSurfaceStatusChanged(const std::optional<QSize> &optSurfaceSize)
{
    m_optLastSurfaceSize = optSurfaceSize;
    bool hasSurface = m_view->surfaceOrNull() != nullptr;
    if (m_view->viewType() == QOhosView::ViewType::EmbeddedWindow) {
        setExposedFromOhos(hasSurface);
    } else {
        updateExposedFromOhos();
    }

    if (hasSurface)
        startAsyncWaitForNodeResizeIfNeeded();
}

void QOhosFloatingWindow::handleWindowDisplayIdChanged(QOhosDisplayInfo::JsDisplayId displayId)
{
    setDisplayIdFromOhos(displayId);
    startAsyncWaitForNodeResizeIfNeeded();
}

void QOhosFloatingWindow::handleWindowRectChanged(
    const QOhosWindowProxy::RectChangeOptions &rectChangeOptions)
{
    bool needsCloseAllActivePopups = rectChangeOptions.reason == QOhosWindowProxy::RectChangeReason::DRAG_START;

    qCDebug(QtForOhos)
        << "windowRectChanged window:" << window()
        << "rect:" << rectChangeOptions.rect
        << "reason:" << static_cast<int>(rectChangeOptions.reason);

    if (rectChangeOptions.rect.size() != lastRequestedWindowFrameGeometry().size())
        m_optSizeBeforeResizeRequest.reset();

    startAsyncWaitForNodeResizeIfNeeded();

    if (isWindowRotatedByTabletScreenRotation(window(), rectChangeOptions))
        needsCloseAllActivePopups = true;

    if (needsCloseAllActivePopups)
        QOhosPlatformWindow::closeAllActivePopups();
}

void QOhosFloatingWindow::handleWindowResizeRejected(const QSize &rejectedSize)
{
    qCDebug(QtForOhos) << "window resize rejected, window:" << window() << "size:" << rejectedSize;

    if (rejectedSize != lastRequestedWindowFrameGeometry().size())
        return;

    m_optSizeBeforeResizeRequest.reset();
    if (m_lastRequestRecordedAsNormalGeometry)
        m_optNormalGeometry = m_optConfirmedNormalGeometry;
    startAsyncWaitForNodeResizeIfNeeded();
    reportWindowStatesAfterRejectedGeometryUpdateIfNeeded();
}

void QOhosFloatingWindow::handleWindowMoveRejected(const QPoint &rejectedPosition)
{
    qCDebug(QtForOhos) << "window move rejected, window:" << window() << "position:" << rejectedPosition;

    if (rejectedPosition != lastRequestedWindowFrameGeometry().topLeft())
        return;

    if (m_lastRequestRecordedAsNormalGeometry)
        m_optNormalGeometry = m_optConfirmedNormalGeometry;
    startAsyncWaitForNodeResizeIfNeeded();
    reportWindowStatesAfterRejectedGeometryUpdateIfNeeded();

    auto *reportedScreen = QOhosPlatformWindow::screen();
    if (reportedScreen != nullptr && reportedScreen != QPlatformWindow::screen()) {
        QWindowSystemInterface::handleWindowScreenChanged<QWindowSystemInterface::SynchronousDelivery>(
            window(), reportedScreen->screen());
    }
}

void QOhosFloatingWindow::reportWindowStatesAfterRejectedGeometryUpdateIfNeeded()
{
    // HACK
    // QWidget clears Maximized and FullScreen on a move or resize and restores them only from a
    // reported window state.
    if (windowStates().testAnyFlags(Qt::WindowMaximized | Qt::WindowFullScreen))
        QWindowSystemInterface::handleWindowStateChanged(window(), windowStates());
}

bool QOhosFloatingWindow::windowEvent(QEvent *event)
{
    if (event->type() == QEvent::WindowUnblocked) {
        auto deferredActivationEvent =
            std::exchange(m_activationEventDeferredUntilWindowUnblocked, std::nullopt);
        const QWindow *windowHoldingFocus = QGuiApplicationPrivate::focus_window;
        bool noVisibleWindowHoldsFocus =
            windowHoldingFocus == nullptr || !windowHoldingFocus->isVisible();
        if (deferredActivationEvent && noVisibleWindowHoldsFocus)
            handleWindowEvent(*deferredActivationEvent);
    }

    if (event->type() == QEvent::Timer) {
        auto *timerEvent = static_cast<QTimerEvent *>(event);
        if (m_view && timerEvent->timerId() == m_geometryChangeTimer.timerId()) {
            auto syntheticEvent = m_view->nodeAreaInfo();
            handleNodeResizeEvent(syntheticEvent);
        }
    }

    return QOhosPlatformWindow::windowEvent(event);
}

bool QOhosFloatingWindow::isFloatingAsRequestedAndReported() const
{
    constexpr auto nonFloatingStates =
        Qt::WindowMinimized | Qt::WindowMaximized | Qt::WindowFullScreen;
    const bool floatingRequested = !windowStates().testAnyFlags(nonFloatingStates);
    const bool floatingReported = !m_lastWindowStatusType
        || *m_lastWindowStatusType == QOhosWindowProxy::WindowStatusType::FLOATING;
    return floatingRequested && floatingReported;
}

void QOhosFloatingWindow::startAsyncWaitForNodeResizeIfNeeded()
{
    constexpr auto geometryChangeEventTimeoutMs = std::chrono::milliseconds(16);

    if (!m_geometryChangeTimer.isActive()) {
        m_geometryChangeTimer.start(
            geometryChangeEventTimeoutMs.count(),
            Qt::PreciseTimer,
            window());
    }
}

void QOhosFloatingWindow::handleNodeResizeEvent(const QArkUi::QQtEmbeddedWindowNode::NodeAreaInfo &areaChangeEvent)
{
    m_geometryChangeTimer.stop();

    if (Q_UNLIKELY(!m_view))
        return;

    if (m_view->viewType() != QOhosView::ViewType::EmbeddedWindow) {
        if (!m_view->hasWindowProxy())
            return;

        const QSize size = areaChangeEvent.screenGeometryPixels.size();
        if (size.isEmpty())
            return;

        if (size != m_optSizeBeforeResizeRequest) {
            m_optSizeBeforeResizeRequest.reset();
            const QRect nodeGeometry(areaChangeEvent.globalRelativeOffsetPixels, size);
            const bool isAlreadyReported =
                nodeGeometry == lastReportedWindowGeometry() && nodeGeometry == geometry();
            if (isFloatingAsRequestedAndReported()) {
                m_optNormalGeometry = nodeGeometry;
                m_optConfirmedNormalGeometry = nodeGeometry;
            }
            if (!isAlreadyReported)
                setWindowGeometryFromOhos(nodeGeometry);
        }
    }

    updateSafeAreaMargins();
}

// Map display-space cutout rects to window-relative margins, each attributed to
// the nearest window edge.
static QMargins cutoutMarginsForWindow(const QList<QRect> &cutoutRects, const QRect &windowRect)
{
    QMargins margins;
    for (const QRect &cutout : cutoutRects) {
        if (cutout.isEmpty() || !cutout.intersects(windowRect))
            continue;
        const int distTop = cutout.top() - windowRect.top();
        const int distBottom = windowRect.bottom() - cutout.bottom();
        const int distLeft = cutout.left() - windowRect.left();
        const int distRight = windowRect.right() - cutout.right();
        int nearest = qMin(qMin(distTop, distBottom), qMin(distLeft, distRight));
        if (nearest == distTop)
            margins.setTop(qMax(margins.top(), cutout.bottom() + 1 - windowRect.top()));
        else if (nearest == distBottom)
            margins.setBottom(qMax(margins.bottom(), windowRect.bottom() + 1 - cutout.top()));
        else if (nearest == distLeft)
            margins.setLeft(qMax(margins.left(), cutout.right() + 1 - windowRect.left()));
        else
            margins.setRight(qMax(margins.right(), windowRect.right() + 1 - cutout.left()));
    }
    return margins;
}

void QOhosFloatingWindow::updateSafeAreaMargins()
{
    // The system bar and navigation indicator avoid areas are window-relative
    // and visibility-aware: they report zero when hidden (e.g. in fullscreen).
    static constexpr QOhosWindowProxy::AvoidAreaType kSafeAreaContributors[] = {
        QOhosWindowProxy::AvoidAreaType::TYPE_SYSTEM,
        QOhosWindowProxy::AvoidAreaType::TYPE_NAVIGATION_INDICATOR,
    };

    // Avoid-area sizes are relative to the full window; subtract the inset the
    // compositor already applies (frame vs. true on-screen content) so a normal
    // window reports no safe area, matching Android's max(0, inset - offset).
    // nodeScreenGeometryPixels() is the real content rect; drawableRect lies.
    const QRect frame = m_view->viewGeometry().frameGeometry;
    const QRect content = m_view->nodeScreenGeometryPixels();
    if (!frame.contains(content))
        return;
    const int alreadyTop = content.top() - frame.top();
    const int alreadyLeft = content.left() - frame.left();
    const int alreadyRight = frame.right() - content.right();
    const int alreadyBottom = frame.bottom() - content.bottom();

    QMargins combined;
    for (auto type : kSafeAreaContributors) {
        const QMargins m = m_view->avoidAreaMargins(type);
        combined.setTop(qMax(combined.top(), qMax(0, m.top() - alreadyTop)));
        combined.setLeft(qMax(combined.left(), qMax(0, m.left() - alreadyLeft)));
        combined.setRight(qMax(combined.right(), qMax(0, m.right() - alreadyRight)));
        combined.setBottom(qMax(combined.bottom(), qMax(0, m.bottom() - alreadyBottom)));
    }

    // The display cutout is not in the avoid areas; fold it in from
    // getCutoutInfo() (fetched fresh as it rotates with the display) and report
    // it even in fullscreen, mapped against the content area.
    const QMargins cutout = cutoutMarginsForWindow(m_view->displayCutoutRects(), content);
    combined.setTop(qMax(combined.top(), cutout.top()));
    combined.setLeft(qMax(combined.left(), cutout.left()));
    combined.setRight(qMax(combined.right(), cutout.right()));
    combined.setBottom(qMax(combined.bottom(), cutout.bottom()));

    setSafeAreaMarginsFromOhos(combined);
}

QT_END_NAMESPACE
