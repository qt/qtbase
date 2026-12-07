// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include <qohosplatformwindow.h>

#include <QtCore/private/qohoslogger_p.h>
#include <QtCore/qpointer.h>
#include <QtGui/private/qguiapplication_p.h>
#include <QtGui/private/qhighdpiscaling_p.h>
#include <QtGui/private/qohoswindowhints_p.h>
#include <QtGui/private/qwindow_p.h>
#include <cmath>
#include <memory>
#include <qguiapplication.h>
#include <qohosdeviceinfo_p.h>
#include <qohosinputcontext.h>
#include <qohosinputmethodeventhandler.h>
#include <qohosjsmain.h>
#include <qohosplatformintegration.h>
#include <qohosplatformscreen.h>
#include <qohosruntimedevicetypeandmode.h>
#include <qohossettings.h>
#include <qohosutils.h>
#include <qpa/qwindowsysteminterface.h>
#include <render/qohosview.h>
#include <render/qwindowproxyregistry.h>

QT_BEGIN_NAMESPACE

namespace
{

constexpr int defaultWindowWidth = 160;
constexpr int defaultWindowHeight = 160;

QOhosView *getWindowsViewOrNull(QWindow *targetWindow)
{
    auto *platformWindow = QOhosPlatformWindow::fromQWindowOrNull(targetWindow);
    if (platformWindow == nullptr) {
        qCWarning(QtForOhos, "%s: Target window does not contain PlatformWindow", Q_FUNC_INFO);
        return nullptr;
    }

    auto *view = platformWindow->ownedViewOrNull();
    if (view == nullptr) {
        qCCritical(QtForOhos, "%s: Target window does not contain a view", Q_FUNC_INFO);
        return nullptr;
    }

    return view;
}

Qt::WindowType windowTypeOf(Qt::WindowFlags flags)
{
    return static_cast<Qt::WindowType>((flags & Qt::WindowType_Mask).toInt());
}

bool isShownWithoutDecorationWindowType(Qt::WindowType windowType)
{
    return windowType == Qt::Popup
        || windowType == Qt::SplashScreen
        || windowType == Qt::ToolTip;
}

}

const QOhosPropertyDescriptor<QWindow *> QOhosPlatformWindow::subWindowOfTagProperty{"_q_platform_ohos_subWindowOf"};
const QOhosPropertyDescriptor<bool> QOhosPlatformWindow::mainWindowTagProperty{"_q_platform_ohos_mainWindow"};
const QOhosPropertyDescriptor<bool> QOhosPlatformWindow::floatWindowTagProperty{QOhosWindowHints::floatWindowKey};
const QOhosPropertyDescriptor<double> QOhosPlatformWindow::windowCornerRadiusProperty{QOhosWindowHints::cornerRadiusKey};
const QOhosPropertyDescriptor<bool> QOhosPlatformWindow::windowPrivacyModeSettingProperty{QOhosWindowHints::privacyModeKey};
const QOhosPropertyDescriptor<QColor> QOhosPlatformWindow::surfaceBackgroundColorProperty{QOhosWindowHints::surfaceBackgroundColorKey};
const QOhosPropertyDescriptor<int> QOhosPlatformWindow::nativeNodeRenderFitPolicyHintProperty{QOhosWindowHints::renderFitKey};
const QOhosPropertyDescriptor<bool> QOhosPlatformWindow::windowKeepScreenOnProperty{QOhosWindowHints::keepScreenOnKey};
const QOhosPropertyDescriptor<bool> QOhosPlatformWindow::windowDragResizableProperty{QOhosWindowHints::dragResizableKey};
const QOhosPropertyDescriptor<bool> QOhosPlatformWindow::windowFixedSizeStateProperty{"_q_platform_ohos_fixedSizeState"};
const QOhosPropertyDescriptor<int> QOhosPlatformWindow::windowBrightnessProperty{QOhosWindowHints::brightnessKey};
const QOhosPropertyDescriptor<int> QOhosPlatformWindow::windowContrastProperty{QOhosWindowHints::contrastKey};
const QOhosPropertyDescriptor<int> QOhosPlatformWindow::windowSaturationProperty{QOhosWindowHints::saturationKey};

QOhosPlatformWindow::QOhosPlatformWindow(QWindow *window)
    : QPlatformWindow(window)
    , m_propertiesStore(window)
{
    QPlatformWindow::setGeometry(QHighDpi::toNativeWindowGeometry(window->geometry(), window));
    m_windowFlags = Qt::Widget;
    m_windowState = window->windowStates();
    m_windowId = QtOhos::InternalWindowId::generate();
}

void QOhosPlatformWindow::setGeometry(const QRect &rect)
{
    const bool frameTopLeftGiven =
        qt_window_private(window())->positionPolicy == QWindowPrivate::WindowFrameInclusive;
    const QMargins margins = frameMarginsOnScreen(geometryConversionScreen(rect));
    const QRect clientRect = frameTopLeftGiven
        ? rect.translated(margins.left(), margins.top())
        : rect;

    qOhosPrintfDebug(
        "%s: pos: %d,%d size: %d,%d",
        Q_FUNC_INFO,
        clientRect.x(), clientRect.y(),
        clientRect.width(), clientRect.height());

    m_lastRequestedWindowFrameGeometry = clientRect.marginsAdded(margins);
    QPlatformWindow::setGeometry(clientRect);
}

bool QOhosPlatformWindow::canBeShownOnScreen() const
{
    QRect availableGeometry = screen()->availableGeometry();
    return geometry().width() > 0
        && geometry().height() > 0
        && availableGeometry.width() > 0
        && availableGeometry.height() > 0;
}

void QOhosPlatformWindow::setVisible(bool visible)
{
    if (canBeShownOnScreen())
        QPlatformWindow::setVisible(visible);
}

void QOhosPlatformWindow::setCursor(const QCursor &cursor)
{
    auto *view = ownedViewOrNull();
    if (view != nullptr) {
        m_cursor = cursor;
        applyCursorToView();
    }
}

void QOhosPlatformWindow::setPointerOverNonClientArea(bool isPointerOverNonClientArea)
{
    if (m_isPointerOverNonClientArea == isPointerOverNonClientArea)
        return;

    m_isPointerOverNonClientArea = isPointerOverNonClientArea;
    applyCursorToView();
}

void QOhosPlatformWindow::applyCursorToView()
{
    auto *view = ownedViewOrNull();
    if (view && m_cursor)
        view->setCursor(m_isPointerOverNonClientArea ? QCursor(Qt::ArrowCursor) : *m_cursor);
}

void QOhosPlatformWindow::setWindowTitle(const QString &title)
{
    auto *view = ownedViewOrNull();
    if (view != nullptr)
        view->setTitle(title);
}

void QOhosPlatformWindow::setParent(const QPlatformWindow *newParent)
{
    if (newParent != nullptr && newParent->isForeignWindow())
        qOhosReportFatalErrorAndAbort("Reparenting to foreign windows is not supported");

    m_parent = parent();

    auto *view = ownedViewOrNull();

    if (newParent == nullptr) {
        view->tryDetachFromEmbeddedParent();
        return;
    }

    auto *parentView = static_cast<const QOhosPlatformWindow *>(newParent)->ownedViewOrNull();
    view->setParentOrReparent(*parentView);
}

QPlatformScreen *QOhosPlatformWindow::screen() const
{
    if (!m_displayId.has_value())
        return QPlatformWindow::screen();

    const auto &screenManager = *QOhosPlatformIntegration::instance()->screenManager();
    auto *platformScreen = screenManager.platformScreenForDisplayIdOrNull(m_displayId.value());
    if (platformScreen != nullptr)
        return platformScreen;

    qCWarning(QtForOhos)
        << Q_FUNC_INFO << "window:" << window()
        << "display id" << m_displayId.value().value()
        << "has no platform screen. Returning QWindow associated one.";

    return QPlatformWindow::screen();
}

void QOhosPlatformWindow::setWindowState(Qt::WindowStates state)
{
    if (m_windowState == state)
        return;

    auto oldWindowState = std::exchange(m_windowState, state);
    onWindowStateChanged(oldWindowState, m_windowState);
}

void QOhosPlatformWindow::setWindowFlags(Qt::WindowFlags flags)
{
    static QSet<Qt::WindowType> disableFocusableWindowTypes{Qt::ToolTip, Qt::Popup};

    auto *qWindow = window();
    auto correctedFlags = flags;
    bool ohosOverrideDisableFocusableFeatures = disableFocusableWindowTypes.contains(qWindow->type());
    if (ohosOverrideDisableFocusableFeatures) {
        qCDebug(
            QtForOhos,
            "Setting Qt::WindowDoesNotAcceptFocus flag on window %s(%s) because of its type",
            qPrintable(internalWindowId().toString()),
            qPrintable(qWindow->objectName()));
        correctedFlags.setFlag(Qt::WindowDoesNotAcceptFocus, true);
    }

    if (correctedFlags.testFlag(Qt::FramelessWindowHint)
        || isShownWithoutDecorationWindowType(windowTypeOf(flags))) {
        correctedFlags.setFlag(Qt::WindowMaximizeButtonHint, false);
        correctedFlags.setFlag(Qt::WindowMinimizeButtonHint, false);
        correctedFlags.setFlag(Qt::WindowCloseButtonHint, false);
    } else if (!correctedFlags.testFlag(Qt::CustomizeWindowHint)) {
        correctedFlags.setFlag(Qt::WindowMaximizeButtonHint, true);
        correctedFlags.setFlag(Qt::WindowMinimizeButtonHint, true);
        correctedFlags.setFlag(Qt::WindowCloseButtonHint, true);
    }

    auto previousWindowFlags = std::exchange(m_windowFlags, correctedFlags);
    onWindowFlagsChanged(previousWindowFlags, m_windowFlags);
}

Qt::WindowFlags QOhosPlatformWindow::windowFlags() const
{
    return m_windowFlags;
}

QRect QOhosPlatformWindow::lastRequestedWindowFrameGeometry() const
{
    return m_lastRequestedWindowFrameGeometry;
}

const QPlatformScreen *QOhosPlatformWindow::geometryConversionScreen(const QRect &rect) const
{
    const bool frameTopLeftGiven =
        qt_window_private(window())->positionPolicy == QWindowPrivate::WindowFrameInclusive;
    if (frameTopLeftGiven || rect.topLeft() == geometry().topLeft())
        return QPlatformWindow::screen();

    const QPlatformScreen *screen = screenForGeometry(rect);
    if (screen != nullptr && screen->geometry().intersects(rect))
        return screen;
    return QPlatformWindow::screen();
}

void QOhosPlatformWindow::resetRequestedWindowFrameGeometryToCurrent()
{
    m_lastRequestedWindowFrameGeometry = geometry().marginsAdded(frameMargins());
}

void QOhosPlatformWindow::propagateSizeHints()
{
    auto *view = ownedViewOrNull();
    if (view == nullptr)
        return;

    setWindowOrWidgetProperty<bool, &windowFixedSizeStateProperty>(
        window(), windowMinimumSize() == windowMaximumSize());

    view->setSizeLimits(windowMinimumSize(), windowMaximumSize());
}

bool QOhosPlatformWindow::isExposed() const
{
    return m_exposed;
}

QtOhos::InternalWindowId QOhosPlatformWindow::internalWindowId() const
{
    return m_windowId;
}

std::optional<double> QOhosPlatformWindow::windowId() const
{
    auto internalId = internalWindowId();
    auto jsWinId = QWindowProxyRegistry::instance().tryMapInternalWindowIdToJsWindowId(internalId);
    if (!jsWinId.has_value())
        return std::nullopt;

    qOhosPrintfInfo(
        "PlatformWindow WIID: %s is returning JsWindowId: %f to the user",
        qPrintable(internalId.toString()), jsWinId.value().value());

    return jsWinId.value().value();
}

QHarmonyJsObjectRef QOhosPlatformWindow::ability() const
{
    auto *view = ownedViewOrNull();
    return view ? view->abilityObjectRef() : QHarmonyJsObjectRef();
}

QHarmonyJsObjectRef QOhosPlatformWindow::jsWindow() const
{
    auto *view = ownedViewOrNull();
    return view ? view->jsWindowObjectRef() : QHarmonyJsObjectRef();
}

bool QOhosPlatformWindow::shouldDisplayAsOhosWindow() const
{
    return window()->isTopLevel();
}

QOhosPlatformWindow::DecorationPreset QOhosPlatformWindow::decorationPreset() const
{
    auto *qWindow = window();
    bool showWithoutDecoration =
        qWindow->parent() != nullptr
        || isShownWithoutDecorationWindowType(windowTypeOf(windowFlags()))
        || windowFlags().testFlag(Qt::WindowType::FramelessWindowHint)
        || floatWindowTagValueOrFalse();

    return showWithoutDecoration
        ? DecorationPreset::Frameless
        : DecorationPreset::Standard;
}

QMargins QOhosPlatformWindow::frameMargins() const
{
    if (m_optFrameMargins)
        return *m_optFrameMargins;

    return frameMarginsOnScreen(QPlatformWindow::screen());
}

QMargins QOhosPlatformWindow::frameMarginsOnScreen(const QPlatformScreen *platformScreen) const
{
    // TODO: Read this information from the system in the future
    // getWindowDecorHeight: https://developer.huawei.com/consumer/en/doc/harmonyos-references/arkts-apis-window-window#getwindowdecorheight11
    // WindowProperties.drawableRect: https://developer.huawei.com/consumer/en/doc/harmonyos-references/arkts-apis-window-i#windowproperties
    // Check if its viable and adapt the frameGeometry code in window to use getWIndowDecorHeight.

    const auto *ohosPlatformScreen = static_cast<const QOhosPlatformScreen *>(platformScreen);
    if (ohosPlatformScreen == nullptr)
        return QMargins{};

    if (decorationPreset() == DecorationPreset::Standard) {
        // https://gitcode.com/openharmony/window_window_manager/tree/master/utils/include/wm_common_inner.h
        constexpr auto predefinedWindowTitleBarHeight = 37;
        const int titlebarHeightPixels = std::round(predefinedWindowTitleBarHeight * ohosPlatformScreen->pixelScalingCoefficient());
        return QMargins{0, titlebarHeightPixels, 0, 0};
    }

    return QMargins{};
}

QOhosSurface *QOhosPlatformWindow::ownedSurfaceOrNull() const
{
    return nullptr;
}

QOhosPlatformWindow *QOhosPlatformWindow::fromQWindowOrNull(QWindow *window)
{
    auto *platformWindow = window->handle();
    return platformWindow != nullptr
        ? static_cast<QOhosPlatformWindow *>(platformWindow)
        : nullptr;
}

QOhosPlatformWindow *QOhosPlatformWindow::fromQWindow(QWindow *window)
{
    QOhosPlatformWindow *platformWindow = fromQWindowOrNull(window);
    if (platformWindow == nullptr)
        qOhosReportFatalErrorAndAbort("QWindow %s does not have QPlatformWindow", qPrintable(window->objectName()));
    return platformWindow;
}

void QOhosPlatformWindow::tagWindowOrWidgetAsSubWindowOf(QObject *windowOrWidgetToTag, QWindow *targetMainWindow)
{
    setWindowOrWidgetProperty<QWindow *, &subWindowOfTagProperty>(windowOrWidgetToTag, targetMainWindow);
}

void QOhosPlatformWindow::tagWindowOrWidgetAsMainWindow(QObject *windowOrWidgetToTag, bool forceMainWindow)
{
    setWindowOrWidgetProperty<bool, &mainWindowTagProperty>(windowOrWidgetToTag, forceMainWindow);
}

void QOhosPlatformWindow::tagWindowOrWidgetAsFloatWindow(
    QObject *windowOrWidgetToTag, bool showAsFloatWindow)
{
    setWindowOrWidgetProperty<bool, &floatWindowTagProperty>(windowOrWidgetToTag, showAsFloatWindow);
}

QWindow *QOhosPlatformWindow::validSubWindowOfTagValueOrNull() const
{
    auto *tagValue = QOhosPlatformWindow::getWindowOrWidgetAsSubWindowOfTagValue(window());
    const auto &allWindows = QGuiApplicationPrivate::window_list;
    bool tagValueValid = tagValue != nullptr && allWindows.contains(tagValue);
    qCDebug(
        QtForOhos, "Window %s(%s) - subWindowOf tag %s value: %p",
        qPrintable(internalWindowId().toString()), qPrintable(window()->objectName()),
        tagValueValid ? "valid" : "invalid",
        tagValue);

    return tagValueValid ? tagValue : nullptr;
}

bool QOhosPlatformWindow::mainWindowTagValueOrFalse() const
{
    return m_propertiesStore.tryGetProperty<bool, &mainWindowTagProperty>().value_or(false);
}

bool QOhosPlatformWindow::shouldShowWindowWithoutActivating() const
{
    const auto showWithoutActivating = window()->property("_q_showWithoutActivating");
    return showWithoutActivating.isValid() && showWithoutActivating.toBool() && window()->modality() == Qt::NonModal;
}

QWindow *QOhosPlatformWindow::getWindowOrWidgetAsSubWindowOfTagValue(QObject *windowOrWidget)
{
    return tryGetWindowOrWidgetProperty<QWindow *, &subWindowOfTagProperty>(windowOrWidget).value_or(nullptr);
}

Qt::WindowFlags QOhosPlatformWindow::platformWindowFlagsForQWindow(QWindow *window)
{
    auto *platformWindow = QOhosPlatformWindow::fromQWindow(window);
    return platformWindow->windowFlags();
}

bool QOhosPlatformWindow::isEmbeddedWindow(QWindow *window)
{
    auto *platformWindow = QOhosPlatformWindow::fromQWindowOrNull(window);
    auto *view = platformWindow != nullptr ? platformWindow->ownedViewOrNull() : nullptr;
    return view != nullptr && view->viewType() == QOhosView::ViewType::EmbeddedWindow;
}

void QOhosPlatformWindow::closeAllActivePopups()
{
    auto windows = qGuiApp->allWindows();
    for (auto *window : windows) {
        if (window->type() == Qt::Popup && window->isVisible())
            QWindowSystemInterface::handleCloseEvent(window);
    }
}

QOhosView *QOhosPlatformWindow::ownedViewOrNull() const
{
    return nullptr;
}

void QOhosPlatformWindow::initialize()
{
    auto *qWindow = window();

    setWindowFlags(qWindow->flags());

    auto initialWindowGeom = windowGeometry();
    auto initialGeom = initialGeometry(window(), initialWindowGeom, defaultWindowWidth, defaultWindowHeight);
    QOhosPlatformWindow::setGeometry(initialGeom);

    m_parent = parent();
}

Qt::WindowStates QOhosPlatformWindow::windowStates() const
{
    return m_windowState;
}

void QOhosPlatformWindow::setWindowStateFromOhos(Qt::WindowStates state)
{
    if (m_lastWindowState != state) {
        m_windowState = state;
        m_lastWindowState = state;
        QWindowSystemInterface::handleWindowStateChanged(window(), m_windowState);
    }
}

void QOhosPlatformWindow::requestActivateWindow()
{
    if (windowFlags().testFlag(Qt::WindowDoesNotAcceptFocus))
        return;

    auto *view = ownedViewOrNull();
    if (view != nullptr)
        view->requestActivate();
}

void QOhosPlatformWindow::resetRefusedMaximizeState()
{
    const auto refusedState = m_windowState;
    m_windowState &= ~(Qt::WindowMaximized | Qt::WindowFullScreen);
    QWindowSystemInterface::handleWindowStateChanged(window(), m_windowState, refusedState);
}

void QOhosPlatformWindow::setWindowMarginsFromOhos(const QMargins &margins)
{
    bool marginsChanged = !m_optFrameMargins || *m_optFrameMargins != margins;
    if (!marginsChanged)
        return;

    if (m_optFrameMargins) {
        *m_optFrameMargins = margins;
    } else {
        m_optFrameMargins = std::make_unique<QMargins>(margins);
    }

    qCDebug(QtForOhos) << "Window margins changed: " << *m_optFrameMargins;
}

QMargins QOhosPlatformWindow::safeAreaMargins() const
{
    return m_safeAreaMargins;
}

void QOhosPlatformWindow::setSafeAreaMarginsFromOhos(const QMargins &margins)
{
    if (m_safeAreaMargins == margins)
        return;

    m_safeAreaMargins = margins;
    qCDebug(QtForOhos) << "Safe area margins changed: " << m_safeAreaMargins;
    QWindowSystemInterface::handleSafeAreaMarginsChanged(window());
}

void QOhosPlatformWindow::setExposedFromOhos(bool exposed)
{
    m_exposed = exposed;

    if (exposed && !m_optLastReportedWindowGeometry) {
        m_optLastReportedWindowGeometry = geometry();
        QWindowSystemInterface::handleGeometryChange(window(), geometry());
    }

    sendExposeUpdate();
}

void QOhosPlatformWindow::handleDpiChange()
{
    auto *qWindow = window();
    auto *view = ownedViewOrNull();
    bool needsGeometryUpdate =
        view != nullptr
            && view->viewType() == QOhosView::ViewType::EmbeddedWindow
            && window()->isVisible();
    if (needsGeometryUpdate) {
        auto scaledGeometry = window()->geometry();
        qWindow->setGeometry(scaledGeometry);
        view->forceGeometryUpdate();
    }

    qWindow->requestUpdate();
    setWindowGeometryFromOhos(windowGeometry());
}

std::shared_ptr<void> QOhosPlatformWindow::setSurfaceConsumer(
    QWindow *targetWindow, QObject *surfaceConsumerContext,
    std::function<void(std::optional<void *>)> surfaceConsumer)
{
    qCDebug(
        QtForOhos,
        "%s: %s",
        Q_FUNC_INFO,
        surfaceConsumerContext->metaObject()->className());

    auto *view = getWindowsViewOrNull(targetWindow);
    if (view == nullptr)
        return nullptr;

    if (surfaceConsumerContext->thread() != view->thread() || view->thread() != QThread::currentThread()) {
        qOhosReportFatalErrorAndAbort(
            "%s: inter-thread surface consumer connection is not supported", Q_FUNC_INFO);
    }

    auto sharedSurfaceConsumer = QtOhos::moveToSharedPtr(std::move(surfaceConsumer));

    auto *surface = view->surfaceOrNull();
    if (surface != nullptr) {
        QMetaObject::invokeMethod(
            surfaceConsumerContext,
            [weakSurfaceConsumer = std::weak_ptr<decltype(surfaceConsumer)>(sharedSurfaceConsumer),
            targetWindow = QPointer<QWindow>(targetWindow)]() {
                auto sharedSurfaceConsumer = weakSurfaceConsumer.lock();
                if (!sharedSurfaceConsumer || targetWindow == nullptr)
                    return;

                auto *view = getWindowsViewOrNull(targetWindow);
                if (view == nullptr)
                    return;

                auto *surface = view->surfaceOrNull();
                (*sharedSurfaceConsumer)(
                    surface != nullptr
                        ? std::optional<void *>(surface->nativeWindow())
                        : std::nullopt);
            },
            Qt::QueuedConnection);
    }

    auto surfaceStatusChangedConnectionHandle = QObject::connect(
        view, &QOhosView::surfaceStatusChanged, surfaceConsumerContext,
        [view = QPointer<QOhosView>(view), sharedSurfaceConsumer](const std::optional<QSize> &) {
            if (view == nullptr)
                return;
            auto *surface = view->surfaceOrNull();
            (*sharedSurfaceConsumer)(
                surface != nullptr
                    ? std::optional<void *>(surface->nativeWindow())
                    : std::nullopt);
        });

    if (!surfaceStatusChangedConnectionHandle) {
        qCCritical(
            QtForOhos,
            "%s: Connection between ohos view and surface consumer context failed",
            Q_FUNC_INFO);
        return nullptr;
    }

    auto viewDestroyedConnectionHandle = QObject::connect(
        view, &QObject::destroyed, surfaceConsumerContext,
        [sharedSurfaceConsumer]() {
            (*sharedSurfaceConsumer)({});
        },
        Qt::QueuedConnection);

    if (!viewDestroyedConnectionHandle) {
        qCCritical(
            QtForOhos,
            "%s: Connecting view destroyed signal to surface consumer context failed",
            Q_FUNC_INFO);
        return nullptr;
    }

    return QtOhos::makeDestroyNotifier(
        [surfaceStatusChangedConnectionHandle = std::move(surfaceStatusChangedConnectionHandle),
         viewDestroyedConnectionHandle = std::move(viewDestroyedConnectionHandle)] () mutable {
            QObject::disconnect(surfaceStatusChangedConnectionHandle);
            QObject::disconnect(viewDestroyedConnectionHandle);
        });
}

bool QOhosPlatformWindow::floatWindowTagValueOrFalse() const
{
    return m_propertiesStore.tryGetProperty<bool, &floatWindowTagProperty>().value_or(false);
}

QPixmap QOhosPlatformWindow::makeSnapshot() const
{
    return ownedViewOrNull() != nullptr ? ownedViewOrNull()->makeSnapshot() : QPixmap();
}

void QOhosPlatformWindow::setDisplayIdFromOhos(std::optional<QOhosDisplayInfo::JsDisplayId> displayId)
{
    if (m_displayId != displayId) {
        m_displayId = displayId;

        qCDebug(QtForOhos)
            << "Screen changed - window:" << window()
            << "displayId:" << (displayId.has_value()
                ? QString::number(displayId.value().value())
                : QString::fromUtf8("<NO DISPLAY>"));

        QOhosPlatformScreen *screen = m_displayId.has_value()
            ? QOhosPlatformIntegration::instance()
                ->screenManager()->platformScreenForDisplayIdOrNull(m_displayId.value())
            : nullptr;

        QWindowSystemInterface::handleWindowScreenChanged(
            window(),
            screen != nullptr
                ? screen->screen()
                : nullptr);
    }
}

void QOhosPlatformWindow::setWindowGeometryFromOhos(const QRect &nativeWindowDrawGeometry)
{
    qCDebug(QtForOhos) << "window:" << window() << "geometry change to:" << nativeWindowDrawGeometry;
    m_optLastReportedWindowGeometry = nativeWindowDrawGeometry;
    QWindowSystemInterface::handleGeometryChange(window(), nativeWindowDrawGeometry);

    if (isExposed() && window()->isVisible())
        sendExposeUpdate();
}

QRect QOhosPlatformWindow::lastReportedWindowGeometry() const
{
    return m_optLastReportedWindowGeometry.value_or(
        QHighDpi::toNativeWindowGeometry(qt_window_private(window())->geometry, window()));
}

void QOhosPlatformWindow::notifyWindowDestroyedFromOhos()
{
    m_displayId.reset();
    QWindowSystemInterface::handleCloseEvent(window());
}

void QOhosPlatformWindow::notifyInputSystemsWindowActiveStatusChanged(bool active)
{
    if (active) {
        auto *ohosInputContext = qobject_cast<QOhosInputContext *>(QOhosPlatformIntegration::instance()->inputContext());
        if (ohosInputContext != nullptr) {
            ohosInputContext->setLastInputTypeToTriggerSoftKeyboard(QOhosInputContext::RequestKeyboardReason::NONE);
        }
    } else {
        if (QOhosPlatformIntegration::instance()->inputContext()->isInputPanelVisible())
            QOhosPlatformIntegration::instance()->inputContext()->hideInputPanel();
    }
}

void QOhosPlatformWindow::onWindowFlagsChanged(Qt::WindowFlags, Qt::WindowFlags)
{
}

void QOhosPlatformWindow::onWindowStateChanged(Qt::WindowStates, Qt::WindowStates)
{
}

QOhosPropertiesProvider QOhosPlatformWindow::propertiesProvider()
{
    return QOhosPropertiesProvider(m_propertiesStore);
}

bool QOhosPlatformWindow::setMouseGrabEnabled(bool grab)
{
    qCDebug(QtForOhos) << Q_FUNC_INFO << "window:" << window() << "grab:" << grab;

    auto *inputHandler = QOhosPlatformIntegration::instance()->inputMethodEventHandler();
    if (grab)
        inputHandler->grabMouse(window());
    else
        inputHandler->stopAnyMouseGrab();

    return true;
}

bool QOhosPlatformWindow::setKeyboardGrabEnabled(bool grab)
{
    qCDebug(QtForOhos) << Q_FUNC_INFO << "window:" << window() << "grab:" << grab;

    auto *inputHandler = QOhosPlatformIntegration::instance()->inputMethodEventHandler();
    if (grab)
        inputHandler->grabKeyboard(window());
    else
        inputHandler->stopAnyKeyboardGrab();

    return true;
}

bool QOhosPlatformWindow::checkWindowAcceptsFocus() const
{
    auto platformWindowFlags = QOhosPlatformWindow::platformWindowFlagsForQWindow(window());
    return !platformWindowFlags.testFlag(Qt::WindowDoesNotAcceptFocus);
}

bool QOhosPlatformWindow::checkWindowAcceptsInput() const
{
    auto platformWindowFlags = QOhosPlatformWindow::platformWindowFlagsForQWindow(window());
    return !platformWindowFlags.testFlag(Qt::WindowTransparentForInput);
}

bool QOhosPlatformWindow::windowEvent(QEvent *event)
{
    switch (event->type()) {
    case QEvent::ApplicationPaletteChange:
        if (auto *ohosView = ownedViewOrNull())
            ohosView->handlePaletteChange();
        break;
    case QEvent::DynamicPropertyChange: {
        auto propertyName = static_cast<QDynamicPropertyChangeEvent *>(event)->propertyName();
        m_propertiesStore.notifyPropertyWrite(propertyName);
        break;
    }
    case QEvent::Leave:
    case QEvent::WindowUnblocked:
        if (auto *inputMethodEventHandler = QOhosPlatformIntegration::instance()->inputMethodEventHandler())
            inputMethodEventHandler->forgetEnteredWindow(window());
        break;
    case QEvent::WindowBlocked:
        if (auto *inputMethodEventHandler = QOhosPlatformIntegration::instance()->inputMethodEventHandler())
            inputMethodEventHandler->releaseMouseButtons(window());
        break;
    default: break;
    }

    return QPlatformWindow::windowEvent(event);
}

bool QOhosPlatformWindow::isWindowBeingClosedOrDestroyed(QWindow *window)
{
    QWindowPrivate *windowPriv = qt_window_private(window);
    return windowPriv && (windowPriv->inClose || windowPriv->visibilityOnDestroy);
}

void QOhosPlatformWindow::sendExposeUpdate()
{
    auto exposedSize = m_exposed
        ? geometry().size()
        : QSize();

    QWindowSystemInterface::handleExposeEvent(window(), QRegion(QRect(QPoint(), exposedSize)));
}

QT_END_NAMESPACE
