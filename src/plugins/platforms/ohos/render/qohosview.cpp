// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include <render/qohosview.h>

#include <QtCore/private/qnapi_p.h>
#include <QtCore/private/qohoscommon_p.h>
#include <QtCore/qscopeguard.h>
#include <QtGui/private/qguiapplication_p.h>
#include <QtGui/private/qhighdpiscaling_p.h>
#include <QtGui/private/qwindow_p.h>
#include <QtGui/qbitmap.h>
#include <QtGui/qpalette.h>
#include <ace/xcomponent/native_interface_xcomponent.h>
#include <arkui/native_type.h>
#include <functional>
#include <memory>
#include <qarkui/window.h>
#include <qohosdeviceinfo_p.h>
#include <qohosinputmethodeventhandler.h>
#include <qohosjsmain.h>
#include <qohosplatformbackingstore.h>
#include <qohosplatformintegration.h>
#include <qohosplatformscreen.h>
#include <qohosplatformwindow.h>
#include <qohosqabilityinstancesmanager.h>
#include <qohosutils.h>
#include <qpa/qplatformscreen.h>
#include <qpa/qplatformtheme.h>
#include <qpa/qwindowsysteminterface.h>
#include <render/qnativenode.h>
#include <render/qohoswindowproxy.h>
#include <render/qwindowproxyregistry.h>
#include <string>
#include <tuple>
#include <vector>

#include "qohoscloseeventcontext_p.h"

QT_BEGIN_NAMESPACE

namespace
{

struct ViewTypeInfo
{
    QOhosView::ViewType viewType;
    QWindow *optLogicalParent;
};

enum class WindowGeometryPersistenceState
{
    Disabled,
    Enabled,
};

std::optional<QOhosWindowProxy::ModalityType> mapQtWindowModalityToOhosOrDefault(
    Qt::WindowModality windowModality)
{
    using ModalityType = QOhosWindowProxy::ModalityType;

    switch (windowModality) {
    case Qt::WindowModality::NonModal:
        return std::nullopt;
    case Qt::WindowModality::WindowModal:
        return ModalityType::WINDOW_MODALITY;
    case Qt::WindowModality::ApplicationModal:
        return ModalityType::APPLICATION_MODALITY;
    }

    qOhosPrintfWarning(
        "%s: got illegal Qt::WindowModality value (%d), using the default instead",
        Q_FUNC_INFO, static_cast<int>(windowModality));

    return std::nullopt;
}

template<typename ...SignalParams>
std::function<void(SignalParams...)> makeViewConditionalSignalEmitter(
    QPointer<QOhosView> viewPtr, std::function<bool(QOhosView &)> predicate, void (QOhosView::*signalFuncPtr)(SignalParams ...))
{
    return [signalFuncPtr, viewPtr, predicate = std::move(predicate)](SignalParams ...args) {
        if (viewPtr && predicate(*viewPtr))
            Q_EMIT (*viewPtr.*signalFuncPtr)(args...);
    };
}

class AvoidAreaCache
{
public:
    using AvoidArea = QOhosWindowProxy::AvoidArea;
    using AvoidAreaType = QOhosWindowProxy::AvoidAreaType;

    explicit AvoidAreaCache(std::function<AvoidArea(AvoidAreaType)> avoidAreasProvider);

    void put(
        AvoidAreaType avoidAreaType,
        const AvoidArea &avoidArea);

    AvoidArea getStoredOrRetrieveFromWindowProxy(AvoidAreaType avoidAreaType);

private:
    std::function<AvoidArea(AvoidAreaType)> m_avoidAreasProvider;
    QMap<AvoidAreaType, AvoidArea> m_store;
};

AvoidAreaCache::AvoidAreaCache(std::function<AvoidArea(AvoidAreaType)> avoidAreasProvider)
    : m_avoidAreasProvider(std::move(avoidAreasProvider))
    , m_store()
{
}

void AvoidAreaCache::put(
    QOhosWindowProxy::AvoidAreaType avoidAreaType, const QOhosWindowProxy::AvoidArea &avoidArea)
{
    m_store[avoidAreaType] = avoidArea;
}

QOhosWindowProxy::AvoidArea AvoidAreaCache::getStoredOrRetrieveFromWindowProxy(
    QOhosWindowProxy::AvoidAreaType avoidAreaType)
{
    if (m_store.contains(avoidAreaType))
        return m_store.value(avoidAreaType);

    auto result = m_avoidAreasProvider(avoidAreaType);
    m_store[avoidAreaType] = result;
    return result;
}

void tryUpdateMaximumMarginsFromAvoidArea(QMargins &marginsToUpdate, const QOhosWindowProxy::AvoidArea &avoidArea)
{
    if (!avoidArea.visible)
        return;

    marginsToUpdate.setTop(qMax(marginsToUpdate.top(), avoidArea.topRect.height()));
    marginsToUpdate.setLeft(qMax(marginsToUpdate.left(), avoidArea.leftRect.width()));
    marginsToUpdate.setRight(qMax(marginsToUpdate.right(), avoidArea.rightRect.width()));
    marginsToUpdate.setBottom(qMax(marginsToUpdate.bottom(), avoidArea.bottomRect.height()));
}

QSize evaluateGeometrySizeBasedOnFrameGeometry(
    const QPoint &geometryOrigin, const QRect &frameGeometry)
{
    int topFrameMargin = qAbs(frameGeometry.top() - geometryOrigin.y());
    int sideAndBottomFrameMargin = qAbs(frameGeometry.left() - geometryOrigin.x());

    return {
        frameGeometry.width() - 2 * sideAndBottomFrameMargin,
        frameGeometry.height() - topFrameMargin - sideAndBottomFrameMargin
    };
}

QWindow *getFirstTopLevelWindowOrNull()
{
    auto visibleWindows = QWindowProxyRegistry::instance().queryWindowsWithVisibleSystemWindow();
    return !visibleWindows.empty()
        ? visibleWindows.front()
        : nullptr;
}

QWindow *getFirstTopLevelWindowWithSystemFocusOrNull()
{
    auto focusedWindows = QWindowProxyRegistry::instance().queryWindowsWithSystemWindowAndFocus();
    return !focusedWindows.empty()
        ? focusedWindows.front()
        : nullptr;
}

QWindow *syntheticParentForQWindowOrNull(QWindow *qWindow)
{
    auto *focusWindow = getFirstTopLevelWindowWithSystemFocusOrNull();
    auto *firstTopLevelWindow = getFirstTopLevelWindowOrNull();

    auto isValidSyntheticParent = [&](QWindow *w) {
        return w != nullptr && w != qWindow && w->isVisible();
    };

    return isValidSyntheticParent(focusWindow)
        ? focusWindow
        : isValidSyntheticParent(firstTopLevelWindow)
            ? firstTopLevelWindow
            : nullptr;
}

ViewTypeInfo determineViewTypeAndLogicalParent(const QOhosPlatformWindow *platformWindow)
{
    using ViewType = QOhosView::ViewType;

    auto *qWindow = platformWindow->window();
    auto *parent = qWindow->parent();
    auto *transientParent = qWindow->transientParent();

    auto windowType = qWindow->type();

    QWindow *subWindowTagValue = platformWindow->validSubWindowOfTagValueOrNull();

    static QSet<Qt::WindowType> fallbackToSubWindowWindowTypes{
        Qt::Popup,
        Qt::ToolTip,
        Qt::Dialog,
        Qt::Tool,
    };

    bool taggedAsMainWindow = platformWindow->mainWindowTagValueOrFalse();
    if (taggedAsMainWindow) {
        return ViewTypeInfo {
            .viewType = ViewType::MainWindow,
            .optLogicalParent = nullptr,
        };
    }

    bool taggedAsFloatWindow = platformWindow->floatWindowTagValueOrFalse();
    if (taggedAsFloatWindow) {
        return ViewTypeInfo {
            .viewType = ViewType::FloatWindow,
            .optLogicalParent = nullptr,
        };
    }

    bool overrideAsSubWindow = subWindowTagValue != nullptr;
    if (overrideAsSubWindow) {
        return ViewTypeInfo {
            .viewType = ViewType::SubWindow,
            .optLogicalParent = subWindowTagValue,
        };
    }

    if (parent != nullptr) {
        return ViewTypeInfo {
            .viewType = ViewType::EmbeddedWindow,
            .optLogicalParent = parent,
        };
    }

    if (transientParent != nullptr) {
        return ViewTypeInfo {
            .viewType = ViewType::SubWindow,
            .optLogicalParent = transientParent,
        };
    }

    auto *syntheticParent = syntheticParentForQWindowOrNull(platformWindow->window());

    bool automaticOverrideActive =
        fallbackToSubWindowWindowTypes.contains(windowType)
        && syntheticParent != nullptr;
    if (automaticOverrideActive) {
        return ViewTypeInfo {
            .viewType = ViewType::SubWindow,
            .optLogicalParent = syntheticParent,
        };
    }

    return ViewTypeInfo {
        .viewType = ViewType::MainWindow,
        .optLogicalParent = nullptr,
    };
}

// Reads the QWindow flags, since the platform flags drop the hint on frameless windows.
// QWidget gives popups and tool tips the hint by default, so they are excluded.
bool hasMaximizeButtonHintForSubWindow(const QWindow *qWindow)
{
    const auto windowType = qWindow->type();
    return qWindow->flags().testFlag(Qt::WindowMaximizeButtonHint)
        && windowType != Qt::Popup && windowType != Qt::ToolTip;
}

QBitmap getCursorBitmap(const QCursor &cursor)
{
    return cursor.bitmap();
}

QBitmap getCursorMask(const QCursor &cursor)
{
    return cursor.mask();
}

QImage createImageFromBitmapAndMask(const QBitmap &bitmap, const QBitmap &mask)
{
    const auto maskTransparentColor = QColor(Qt::color0).rgba();
    const auto transparentColor = QColor(Qt::transparent).rgba();

    QImage image = bitmap.toImage().convertToFormat(QImage::Format_RGBA8888);
    QImage maskImage = mask.toImage().convertToFormat(QImage::Format_RGB32);

    for (int row = 0; row < image.height(); ++row) {
        auto *imageData = reinterpret_cast<QRgb *>(image.scanLine(row));
        auto *maskData = reinterpret_cast<QRgb *>(maskImage.scanLine(row));
        for (int col = 0; col < image.width(); ++col) {
            if (maskData[col] == maskTransparentColor)
                imageData[col] = transparentColor;
        }
    }

    return image;
}

QCursor makeTransparentBitmapCursor(QSize cursorSize)
{
    QBitmap cursorPixels(cursorSize);
    cursorPixels.fill(Qt::transparent);
    QBitmap cursorMask(cursorSize);
    cursorMask.fill(Qt::color0);
    return QCursor(cursorPixels, cursorMask);
}

ViewGeometryPersistencePolicy determineViewGeometryPersistencePolicy()
{
    using WindowGeometryPersistencePolicy = QOhosPlatformIntegration::WindowGeometryPersistencePolicy;

    auto viewGeometryPersistencePolicy = ViewGeometryPersistencePolicy::Ignore;

    auto policy = QOhosPlatformIntegration::getMainWindowGeometryPersistencePolicy();
    switch (policy) {
    case WindowGeometryPersistencePolicy::Disabled:
        viewGeometryPersistencePolicy = ViewGeometryPersistencePolicy::Disabled;
        break;
    case WindowGeometryPersistencePolicy::Enabled:
        viewGeometryPersistencePolicy = ViewGeometryPersistencePolicy::Enabled;
        break;
    case WindowGeometryPersistencePolicy::FollowSystemSetting:
        viewGeometryPersistencePolicy = ViewGeometryPersistencePolicy::FollowSystemSetting;
        break;
    }

    return viewGeometryPersistencePolicy;
}

WindowGeometryPersistenceState syncWindowGeometryPersistenceState(
    QOhosWindowProxy *windowProxy, QtOhos::JsCallBatch &jsCallBatch)
{
    using WindowGeometryPersistencePolicy = QOhosPlatformIntegration::WindowGeometryPersistencePolicy;

    bool geometryPersistenceEnabled = false;
    auto policy = QOhosPlatformIntegration::getMainWindowGeometryPersistencePolicy();
    switch (policy) {
    case WindowGeometryPersistencePolicy::Disabled:
        windowProxy->setWindowRectAutoSave(false, jsCallBatch);
        break;
    case WindowGeometryPersistencePolicy::Enabled:
        windowProxy->setWindowRectAutoSave(true, jsCallBatch);
        geometryPersistenceEnabled = windowProxy->isWindowRectAutoSave();
        break;
    case WindowGeometryPersistencePolicy::FollowSystemSetting:
        geometryPersistenceEnabled = windowProxy->isWindowRectAutoSave();
        break;
    }

    return geometryPersistenceEnabled
        ? WindowGeometryPersistenceState::Enabled
        : WindowGeometryPersistenceState::Disabled;
}

std::optional<QOhosDisplayInfo::JsDisplayId> tryGetSubWindowJsDisplayId(
    QWindow *logicalParent, QOhosWindowProxy &windowProxy)
{
    auto *screen = logicalParent->screen();
    auto *ohosPlatformScreen = screen != nullptr
        ? static_cast<QOhosPlatformScreen *>(screen->handle())
        : nullptr;

    return ohosPlatformScreen != nullptr
        ? std::optional(ohosPlatformScreen->displayInfo().id)
        : windowProxy.tryGetMainWindowJsDisplayId();
}

std::optional<QColor> tryGetBackgroundColorFromWindow(QWindow *window)
{
    if (window != nullptr) {
        QWindowPrivate *windowPrivate = qt_window_private(window);
        QPalette palette = windowPrivate->windowPalette();
        QColor backgroundColor = palette.color(QPalette::Window);
        return backgroundColor;
    }
    return std::nullopt;
}

QOhosView *viewOrNull(QWindow *window)
{
    return QOhosPlatformWindow::fromQWindow(window)->ownedViewOrNull();
}

QOhosView *hostViewOrNull(QWindow *window)
{
    for (; window != nullptr; window = window->parent()) {
        auto *view = viewOrNull(window);
        if (view && view->viewType() != QOhosView::ViewType::EmbeddedWindow)
            return view;
    }
    return nullptr;
}

}

void QOhosView::handleSurfaceContentsUpdated()
{
    m_surfaceHasContent.store(true, std::memory_order_relaxed);
    auto optPostSurfaceDrawTask = std::exchange(m_optPostSurfaceDrawTask, {});
    if (optPostSurfaceDrawTask)
        optPostSurfaceDrawTask();
}

std::shared_ptr<QOhosWindowProxy> QOhosView::tryCreateWindowProxyIfNeeded(ViewType viewType, QWindow *optLogicalParent)
{
    QWindow *qWindow = m_ownerWindow;
    QOhosPlatformWindow *window = QOhosPlatformWindow::fromQWindow(qWindow);

    std::shared_ptr<QOhosWindowProxy> result;

    switch (viewType) {
    case ViewType::MainWindow:
    {
        // NOTE: treat windows automatically-created by the platform in a special way
        bool useAutoStartedMainWindow = QtOhos::acquireAndCleanPendingAutoStartedInstanceWindowFlag();
        if (useAutoStartedMainWindow) {
            QOhosWindowProxy::ExistingMainWindowCreateInfo createInfo;
            createInfo.qWindowRef = QtOhos::QObjectThreadSafeRef(qWindow);
            createInfo.qAbilityInstanceId =  QOhosJsThreadGateway::eval([](QOhosJsState &jsState) {
                return QtOhos::QAbilityInstancesManager::instance(jsState).defaultQAbilityPeer()->instanceId();
            },
            Q_FUNC_INFO);
            result = QOhosWindowProxy::createForExistingMainWindow(createInfo);
            m_geometryPersistencePolicy = determineViewGeometryPersistencePolicy();
        } else {
            QOhosWindowProxy::MainWindowCreateInfo createInfo;
            createInfo.qWindowRef = QtOhos::QObjectThreadSafeRef(qWindow);
            createInfo.windowId = window->internalWindowId();
            createInfo.windowTitle = qWindow->title().toStdString();
            createInfo.frameGeometry = window->lastRequestedWindowFrameGeometry();
            createInfo.fullscreen = qWindow->windowState() == Qt::WindowFullScreen;
            result = QOhosWindowProxy::createMainWindow(createInfo);
        }

        break;
    }
    case ViewType::SubWindow:
    {
        auto *targetWindowToBeSubWindowOf = optLogicalParent;

        if (Q_UNLIKELY(targetWindowToBeSubWindowOf == nullptr))
            qOhosReportFatalErrorAndAbort("Failed to determine valid parent of a SubWindow");

        if (!targetWindowToBeSubWindowOf->isVisible()) {
            auto *targetParentPlatformWindow = QOhosPlatformWindow::fromQWindowOrNull(targetWindowToBeSubWindowOf);
            if (targetParentPlatformWindow != nullptr)
                targetParentPlatformWindow->setVisible(true);
            else
                targetWindowToBeSubWindowOf->show();
        }

        auto *targetWindowToBeSubWindowOfView =
            QOhosPlatformWindow::fromQWindow(targetWindowToBeSubWindowOf)->ownedViewOrNull();

        const QOhosView *firstViewWithWindow = nullptr;
        switch (targetWindowToBeSubWindowOfView->viewType()) {
        case ViewType::MainWindow:
        case ViewType::SubWindow:
        case ViewType::FloatWindow:
            firstViewWithWindow = targetWindowToBeSubWindowOfView;
            break;
        case ViewType::EmbeddedWindow:
            firstViewWithWindow = targetWindowToBeSubWindowOfView->ancestorViewWithWindowOrNull();
            break;
        }

        if (firstViewWithWindow == nullptr)
            qOhosReportFatalErrorAndAbort("Failed to determine valid parent for this window.");

        auto parentWindowProxy = firstViewWithWindow->m_ohosWindowProxy;
        if (Q_UNLIKELY(!parentWindowProxy)) {
            qOhosReportFatalErrorAndAbort(
                "parentWindowProxy is null but should not be. This is most likely a programming error");
        }

        QOhosWindowProxy::SubWindowCreateInfo createInfo;
        createInfo.window = QtOhos::QObjectThreadSafeRef(qWindow);
        createInfo.windowTitle = qWindow->title().toStdString();
        createInfo.windowId = window->internalWindowId();
        createInfo.qAbilityInstanceId = parentWindowProxy->qAbilityInstanceId();

        createInfo.decorEnabled = window->decorationPreset() != QOhosPlatformWindow::DecorationPreset::Frameless;
        createInfo.disableWindowFocusableBeforeLoadContentHack = window->windowFlags().testFlag(Qt::WindowDoesNotAcceptFocus);
        createInfo.modal = qWindow->modality() != Qt::NonModal;
        // Sub window maximize is supported since API 19, but its maximize button can be
        // hidden only since API 26, which the fixed-size state needs.
        constexpr int minApiVersionWithSupportedWindowModesPerWindow = 26;
        createInfo.maximizeSupported =
            QOhosDeviceInfo::sdkApiVersion() >= minApiVersionWithSupportedWindowModesPerWindow
            && hasMaximizeButtonHintForSubWindow(qWindow);
        createInfo.windowRect = window->lastRequestedWindowFrameGeometry();
        result = parentWindowProxy->createSubWindow(createInfo);

        break;
    }
    case ViewType::EmbeddedWindow:
    {
        // NOTE - NativeNode is now always created during view instantiation
        break;
    }
    case ViewType::FloatWindow:
    {
        QOhosWindowProxy::FloatWindowCreateInfo createInfo = {
            .qWindowRef = QtOhos::QObjectThreadSafeRef(qWindow),
            .internalWindowId = window->internalWindowId(),
        };
        result = QOhosWindowProxy::createFloatWindow(createInfo);
        break;
    }
    default:
        qOhosReportFatalErrorAndAbort("Unsupported view type: %d", viewType);

    }

    if (result != nullptr) {
        JsCallBatch jsCallBatch(Q_FUNC_INFO);

        auto viewPtr = QPointer<QOhosView>(this);
        std::weak_ptr<QOhosWindowProxy> weakWindowProxy = result;
        auto shouldEmitSignalPredicate = [weakWindowProxy](QOhosView &view) {
            auto windowProxy = weakWindowProxy.lock();
            return windowProxy != nullptr && windowProxy.get() == view.m_ohosWindowProxy.get();
        };

        result->setWindowCallbackReceiver(
            std::make_unique<QOhosWindowProxy::WindowCallbacks>(
                QOhosWindowProxy::WindowCallbacks {
                    .onWindowEvent = makeViewConditionalSignalEmitter(viewPtr, shouldEmitSignalPredicate, &QOhosView::windowEvent),
                    .onWindowStatusChange = makeViewConditionalSignalEmitter(viewPtr, shouldEmitSignalPredicate, &QOhosView::windowStatusChange),
                    .onWindowVisibilityChange = makeViewConditionalSignalEmitter(viewPtr, shouldEmitSignalPredicate, &QOhosView::windowVisibilityChange),
                    .onTouchOutside = makeViewConditionalSignalEmitter(viewPtr, shouldEmitSignalPredicate, &QOhosView::windowTouchOutside),
                    .onAvoidAreaChange = makeViewConditionalSignalEmitter(viewPtr, shouldEmitSignalPredicate, &QOhosView::avoidAreaChanged),
                    .onWindowRectChange = makeViewConditionalSignalEmitter(viewPtr, shouldEmitSignalPredicate, &QOhosView::windowRectChanged),
                    .onWindowRectChangeInGlobalDisplay = makeViewConditionalSignalEmitter(
                        viewPtr, shouldEmitSignalPredicate, &QOhosView::windowRectChangedInGlobalDisplay),
                    .onWindowDisplayIdChange = makeViewConditionalSignalEmitter(viewPtr, shouldEmitSignalPredicate, &QOhosView::windowDisplayIdChanged),
                    .onWindowResizeRejected = makeViewConditionalSignalEmitter(viewPtr, shouldEmitSignalPredicate, &QOhosView::windowResizeRejected),
                    .onWindowMoveRejected = makeViewConditionalSignalEmitter(viewPtr, shouldEmitSignalPredicate, &QOhosView::windowMoveRejected),
                }),
            jsCallBatch);

        result->setNonClientAreaMouseWindowCallbackReceiver(
            this,
            [viewPtr, shouldEmitSignalPredicate](std::vector<QOhosWindowProxy::NonClientAreaMouseEvent> &&batch) {
                if (!viewPtr.isNull() && shouldEmitSignalPredicate(*viewPtr)) {
                    auto *inputEventHandler = QOhosPlatformIntegration::instance()->inputMethodEventHandler();
                    inputEventHandler->onNonClientAreaMouseEvents(viewPtr->m_ownerWindow, std::move(batch));
                }
            },
            jsCallBatch);

        result->setNonClientAreaTouchWindowCallbackReceiver(
            this,
            [viewPtr, shouldEmitSignalPredicate](std::vector<QOhosWindowProxy::NonClientAreaTouchEvent> &&batch) {
                if (!viewPtr.isNull() && shouldEmitSignalPredicate(*viewPtr)) {
                    auto *inputEventHandler = QOhosPlatformIntegration::instance()->inputMethodEventHandler();
                    inputEventHandler->onNonClientAreaTouchEvents(viewPtr->m_ownerWindow, std::move(batch));
                }
            },
            jsCallBatch);

        if (result->qtIsMainWindow() && result->isFocused().value_or(false)) {
            // HACK
            // WINDOW_ACTIVE event should be handled by QOhosFloatingWindow after OHOS system event received.
            // Until we cannot register this event properly, keep sending it manually here.
            sendAsyncSyntheticWindowActiveEvent();
        }
    }

    return result;
}

bool QOhosView::isWindowTransparencyRequested() const
{
    return m_ownerWindow->requestedFormat().hasAlpha();
}

QOhosView::QOhosView(QWindow *ownerWindow, QSharedPointer<QNativeNode> nativeNode, QOhosPropertiesProvider windowPropertyProvider, QWindow *optLogicalParent)
    : m_windowPropertiesProvider(windowPropertyProvider)
    , m_ownerWindow(ownerWindow)
    , m_ohosWindowProxy()
    , m_nativeNode(std::move(nativeNode))
    , m_updateData()
    , m_updatePending(false)
    , m_avoidAreasProvider()
    , m_requireHandheldDeviceSupport(isHandheldDeviceType())
    , m_ownerWindowId(QOhosPlatformWindow::fromQWindow(ownerWindow)->internalWindowId())
    , m_optLogicalParent(optLogicalParent)
    , m_lastMainWindowHideMethod()
{
    auto avoidAreasProvider = std::make_shared<AvoidAreaCache>([this](AvoidAreaCache::AvoidAreaType avoidAreaType) {
        return m_ohosWindowProxy != nullptr
            ? m_ohosWindowProxy->getWindowAvoidArea(avoidAreaType)
            : AvoidAreaCache::AvoidArea{};
    });

    connect(
        this, &QOhosView::avoidAreaChanged,
        this,
        [avoidAreasProvider](QOhosWindowProxy::AvoidAreaType avoidAreaType, const QOhosWindowProxy::AvoidArea &avoidArea) {
            avoidAreasProvider->put(avoidAreaType, avoidArea);
        });

    m_avoidAreasProvider = [avoidAreasProvider](QOhosWindowProxy::AvoidAreaType type) {
        return avoidAreasProvider->getStoredOrRetrieveFromWindowProxy(type);
    };

    connect(
        m_nativeNode.get(), &QNativeNode::surfaceStatusChanged,
        this, [this](const std::optional<QSize> &optSurfaceSize) {
            m_surfaceHasContent.store(false, std::memory_order_relaxed);
            Q_EMIT surfaceStatusChanged(optSurfaceSize);
        });

    connect(
        m_nativeNode.get(), &QNativeNode::externalContentClickDetected,
        this, &QOhosView::externalContentInteractionDetected);

    connect(
        this, &QOhosView::windowEvent,
        this, [this](QOhosWindowProxy::WindowEvent event) {
            if (event.type != QOhosWindowProxy::WindowEventType::WINDOW_ACTIVE
                && event.type != QOhosWindowProxy::WindowEventType::WINDOW_INACTIVE) {
                return;
            }
            auto embeddedView = std::exchange(m_embeddedViewToActivateOnActive, nullptr);
            if (embeddedView != nullptr && event.type == QOhosWindowProxy::WindowEventType::WINDOW_ACTIVE)
                embeddedView->sendAsyncSyntheticWindowActiveEvent();
        });

    {
        JsCallBatch jsCallBatch(Q_FUNC_INFO);
        m_nativeNode->setNodeAreaChangeHandler(
            [this](auto nodeAreaChangeEvent) {
                Q_EMIT nodeAreaChanged(nodeAreaChangeEvent);
            },
            jsCallBatch);
        m_nativeNode->setNodeVisibilityChangeHandler(
            [this](bool visible) {
                if (m_ohosWindowProxy == nullptr)
                    Q_EMIT windowVisibilityChange(visible);
            },
            jsCallBatch);
    }

    std::vector<std::shared_ptr<void>> writeCallbacks = {
        m_windowPropertiesProvider.addPropertyWriteCallback<double, &QOhosPlatformWindow::windowCornerRadiusProperty>(
            [this](double windowCornerRadius) {
                setWindowCornerRadius(windowCornerRadius);
            }),
        m_windowPropertiesProvider.addPropertyWriteCallback<bool, &QOhosPlatformWindow::windowPrivacyModeSettingProperty>(
            [this](bool windowPrivacyModeSetting) {
                setPrivacyMode(windowPrivacyModeSetting);
            }),
        m_windowPropertiesProvider.addPropertyWriteCallback<QColor, &QOhosPlatformWindow::surfaceBackgroundColorProperty>(
            [this](QColor surfaceBackgroundColor) {
                setBackgroundColor(surfaceBackgroundColor);
            }),
        m_windowPropertiesProvider.addPropertyWriteCallback<bool, &QOhosPlatformWindow::windowKeepScreenOnProperty>(
            [this](bool keepScreenOn) {
                setWindowKeepScreenOn(keepScreenOn);
            }),
        m_windowPropertiesProvider.addPropertyWriteCallback<bool, &QOhosPlatformWindow::windowFixedSizeStateProperty>(
            [this](bool fixedSizeStateEnabled) {
                setFixedSizeStateEnabled(fixedSizeStateEnabled);
            }),
        m_windowPropertiesProvider.addPropertyWriteCallback<int, &QOhosPlatformWindow::windowBrightnessProperty>(
            [this](int brightness) {
                setBrightness(brightness);
            }),
        m_windowPropertiesProvider.addPropertyWriteCallback<int, &QOhosPlatformWindow::windowContrastProperty>(
            [this](int contrast) {
                setContrast(contrast);
            }),
        m_windowPropertiesProvider.addPropertyWriteCallback<int, &QOhosPlatformWindow::windowSaturationProperty>(
            [this](int saturation) {
                setSaturation(saturation);
            }),
        m_windowPropertiesProvider.addPropertyWriteCallback<bool, &QOhosPlatformWindow::windowDragResizableProperty>(
            [this](bool dragResizable) {
                setWindowDragResizable(dragResizable);
            }),
    };

    m_windowPropertiesProviderCallbacksHandle = QtOhos::moveToSharedPtr(std::move(writeCallbacks));
}

QOhosView::~QOhosView()
{
    // This call is necessary in order to avoid receiving callbacks
    // from the underlying XComponent after we terminate the window.
    // Not having this resulted in exceptions thrown from the system
    // because QOhosNativeXComponent reffered to the window object that is null.
    m_nativeNode.reset();
}

void QOhosView::setPosition(const QPoint &position)
{
    setSystemUpdateProperty(&SystemUpdateData::position, {position, {}});
}

void QOhosView::setSize(const QSize &size)
{
    setSystemUpdateProperty(&SystemUpdateData::size, size);
}

void QOhosView::setSizeLimits(const QSize &minSize, const QSize &maxSize)
{
    setSystemUpdateProperty(&SystemUpdateData::sizeLimits, std::make_pair(minSize, maxSize));
}

void QOhosView::setTransparentBackground(bool transparent)
{
    setSystemUpdateProperty(&SystemUpdateData::backgroundTransparent, transparent);
}

void QOhosView::setFocusable(bool focusable)
{
    setSystemUpdateProperty(&SystemUpdateData::focusable, focusable);
}

void QOhosView::setBackgroundColor(const QColor &color)
{
    setSystemUpdateProperty(&SystemUpdateData::backgroundColor, color);
}

void QOhosView::setBrightness(int brightness)
{
    setSystemUpdateProperty(&SystemUpdateData::brightness, brightness);
}

void QOhosView::setContrast(int contrast)
{
    setSystemUpdateProperty(&SystemUpdateData::contrast, contrast);
}

void QOhosView::setSaturation(int saturation)
{
    setSystemUpdateProperty(&SystemUpdateData::saturation, saturation);
}

void QOhosView::setWindowKeepScreenOn(bool keepScreenOn, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr)
        m_ohosWindowProxy->setWindowKeepScreenOn(keepScreenOn, jsCallBatch);
}

void QOhosView::setFixedSizeStateEnabled(bool enabled, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy == nullptr)
        return;

    const bool systemMaximizable = viewType() == ViewType::MainWindow
        || (viewType() == ViewType::SubWindow && m_ohosWindowProxy->isSubWindowMaximizeSupported());
    if (!systemMaximizable)
        return;

    if (queryQOhosRuntimeDeviceAndMode() == QOhosRuntimeDeviceTypeAndMode::HandheldDeviceFullScreen) {
        qOhosPrintfWarning(
            "%s: fixed size state is not supported while in HandheldDeviceFullScreen mode",
            Q_FUNC_INFO);
        return;
    }

    using SupportWindowMode = QOhosWindowProxy::SupportWindowMode;
    const auto supportedWindowModes = enabled
        ? std::set<SupportWindowMode>({SupportWindowMode::FLOATING})
        : viewType() == ViewType::MainWindow
            ? std::set<SupportWindowMode>({SupportWindowMode::FULL_SCREEN, SupportWindowMode::FLOATING, SupportWindowMode::SPLIT})
            : std::set<SupportWindowMode>({SupportWindowMode::FULL_SCREEN, SupportWindowMode::FLOATING});

    m_ohosWindowProxy->setSupportedWindowModes(supportedWindowModes, jsCallBatch);
}

void QOhosView::showWindow(JsCallBatch &jsCallBatch)
{
    auto *ohosPlatformWindow = static_cast<QOhosPlatformWindow *>(m_ownerWindow->handle());
    m_ohosWindowProxy->showWindow(
        QOhosWindowProxy::ShowWindowOptions{
            .focusOnShow = ohosPlatformWindow->shouldShowWindowWithoutActivating()
                ? std::optional(false)
                : std::nullopt,
        },
        jsCallBatch);
}

void QOhosView::sendAsyncSyntheticWindowActiveEvent()
{
     QMetaObject::invokeMethod(
        this,
        [this]() {
            QOhosWindowProxy::WindowEvent syntheticWindowActiveEvent = {
                .type = QOhosWindowProxy::WindowEventType::WINDOW_ACTIVE,
            };
            Q_EMIT windowEvent(syntheticWindowActiveEvent);
        },
        Qt::QueuedConnection);
}

void QOhosView::setCursor(const QCursor &cursor)
{
    setSystemUpdateProperty(&SystemUpdateData::cursor, cursor);
}

void QOhosView::setModality(Qt::WindowModality modality)
{
    setSystemUpdateProperty(&SystemUpdateData::modality, modality);
}

void QOhosView::setTitle(const QString &title)
{
    setSystemUpdateProperty(&SystemUpdateData::title, title);
}

void QOhosView::raise()
{
    if (m_ohosWindowProxy == nullptr) {
        m_nativeNode->raise();
        return;
    }

    switch (viewType()) {
    case ViewType::MainWindow:
        showWindow();
        break;
    case ViewType::SubWindow:
        m_ohosWindowProxy->raiseToAppTop();
        break;
    case ViewType::FloatWindow:
    case ViewType::EmbeddedWindow:
        break;
    }
}

void QOhosView::lower()
{
    if (m_ohosWindowProxy != nullptr && m_ownerWindow->isVisible())
        showWindow();
    else
        m_nativeNode->lower();
}

void QOhosView::updateWindowSize(const QSize &size, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr)
        m_ohosWindowProxy->setSize(size, jsCallBatch);
    else
        m_nativeNode->setSize(size, jsCallBatch);
}

void QOhosView::updateWindowPosition(
    const std::pair<QPoint, std::optional<QOhosDisplayInfo::JsDisplayId>> &positionProp, JsCallBatch &jsCallBatch)
{
    QPoint position;
    std::optional<QOhosDisplayInfo::JsDisplayId> displayId;
    std::tie(position, displayId) = positionProp;

    if (m_ohosWindowProxy != nullptr) {
        m_ohosWindowProxy->moveWindowToGlobalOrGlobalDisplay(position, displayId, jsCallBatch);
    } else {
        m_nativeNode->setPosition(position, jsCallBatch);
    }
}

void QOhosView::updateWindowBackgroundTransparency(bool transparent, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr) {
        auto opaqueSystemBackgroundRgb = QGuiApplicationPrivate::platformTheme()
            ->palette(QPlatformTheme::SystemPalette)
            ->window()
            .color()
            .rgb();
        m_ohosWindowProxy->setWindowBackgroundColor(
            transparent
                ? QColor(Qt::transparent)
                : tryGetBackgroundColorFromWindow(m_ownerWindow).value_or(
                    QColor(opaqueSystemBackgroundRgb)),
            jsCallBatch);
    }
}

void QOhosView::updateWindowCursor(const QCursor &cursor, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy == nullptr)
        return;

    if (cursor.shape() == Qt::BitmapCursor || cursor.shape() == Qt::BlankCursor) {
        auto bitmapCursor =
            cursor.shape() == Qt::BlankCursor
                ? makeTransparentBitmapCursor({1, 1})
                : cursor;

        QImage bitmapCursorImage = bitmapCursor.pixmap().isNull()
            ? createImageFromBitmapAndMask(getCursorBitmap(bitmapCursor), getCursorMask(bitmapCursor))
            : bitmapCursor.pixmap().toImage();

        m_ohosWindowProxy->setCustomCursor(bitmapCursorImage, bitmapCursor.hotSpot(), jsCallBatch);
    } else {
        m_ohosWindowProxy->setPointerStyleSync(cursor, jsCallBatch);
    }
}

void QOhosView::updateWindowFocusable(bool focusable, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr)
        m_ohosWindowProxy->setWindowFocusable(focusable, jsCallBatch);
    m_nativeNode->setFocusable(focusable, jsCallBatch);
}

void QOhosView::updateWindowBackgroundColor(const QColor &color, JsCallBatch &jsCallBatch)
{
    m_nativeNode->setBackgroundColor(color, jsCallBatch);
}

void QOhosView::updateWindowBrightness(int brightness, JsCallBatch &jsCallBatch)
{
    m_nativeNode->setBrightness(brightness, jsCallBatch);
}

void QOhosView::updateWindowContrast(int contrast, JsCallBatch &jsCallBatch)
{
    m_nativeNode->setContrast(contrast, jsCallBatch);
}

void QOhosView::updateWindowSaturation(int saturation, JsCallBatch &jsCallBatch)
{
    m_nativeNode->setSaturation(saturation, jsCallBatch);
}

void QOhosView::updateWindowTransparentForInput(bool transparentForInput, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr)
        m_ohosWindowProxy->setWindowTouchable(!transparentForInput, jsCallBatch);
    m_nativeNode->setTransparentForInput(transparentForInput, jsCallBatch);
}

void QOhosView::updateWindowSizeLimits(const std::pair<QSize, QSize> &sizeLimits, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr) {
        auto windowMargins = QOhosPlatformWindow::fromQWindow(m_ownerWindow)->frameMargins();
        // HACK: the system reads a minimum size of 0 as "not set" and applies
        // its default (320x72 vp), so send at least 1.
        m_ohosWindowProxy->setWindowLimits(
            sizeLimits.first.grownBy(windowMargins).expandedTo(QSize(1, 1)),
            sizeLimits.second.grownBy(windowMargins).expandedTo(QSize(1, 1)),
            jsCallBatch);
    }
}

void QOhosView::updateWindowModality(Qt::WindowModality modality, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr) {
        if (viewType() != ViewType::SubWindow) {
            qCWarning(QtForOhos, "%s: Modality is supported only for sub-windows.", Q_FUNC_INFO);
            return;
        }
        if (modality == Qt::WindowModality::ApplicationModal) {
            qCWarning(
                QtForOhos,
                "%s: Qt::ApplicationModal policy is unsupported by the platform. The window will behave like Qt::WindowModal.",
                Q_FUNC_INFO);
        }

        auto ohosModalityType = mapQtWindowModalityToOhosOrDefault(modality);
        if (ohosModalityType.has_value())
            m_ohosWindowProxy->setSubWindowModalEnabled(ohosModalityType.value(), jsCallBatch);
        else
            m_ohosWindowProxy->setSubWindowModalDisabled(jsCallBatch);
    }
}

void QOhosView::updateWindowTitle(const QString &title, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr)
        m_ohosWindowProxy->setTitle(title, jsCallBatch);
}

void QOhosView::scheduleSystemUpdateIfNeeded()
{
    if (m_updatePending)
        return;
    m_updatePending = QMetaObject::invokeMethod(
        this,
        [this]() {
            JsCallBatch jsCallBatch(Q_FUNC_INFO);
            flushSystemPropertyUpdatesImmediate(jsCallBatch);
        },
        Qt::QueuedConnection);
}

QWindow *QOhosView::ownerWindow() const
{
    return m_ownerWindow;
}

void QOhosView::showImmediate()
{
    auto *platformWindow = QOhosPlatformWindow::fromQWindow(m_ownerWindow);

    auto currentViewTypeInfo = determineViewTypeAndLogicalParent(platformWindow);
    const bool hadWindowProxy = m_ohosWindowProxy != nullptr;
    const bool needsWindowProxy = !hadWindowProxy
        && currentViewTypeInfo.viewType != ViewType::EmbeddedWindow;
    const bool windowProxyRoleChanged = hadWindowProxy
        && viewType() != currentViewTypeInfo.viewType;
    const bool windowProxySetupNeeded = needsWindowProxy || windowProxyRoleChanged;

    const auto qOhosWindowProxy = windowProxySetupNeeded
        ? tryCreateWindowProxyIfNeeded(currentViewTypeInfo.viewType, currentViewTypeInfo.optLogicalParent)
        : nullptr;

    if (windowProxySetupNeeded) {
        if (qOhosWindowProxy != nullptr
            && currentViewTypeInfo.viewType == ViewType::SubWindow) {
            constexpr bool preventSubWindowClose = true;
            qOhosWindowProxy->setSubWindowCloseHandler(
                [this]() {
                    if (!m_ownerWindow.isNull()) {
                        qOhosPrintfDebug("onSubWindowCloseHandler: calling close()");
                        QOhosCloseEventContext::runWithCloseRootCauseSet(
                            QOhosCloseEventContext::CloseRootCause::SubWindowClose,
                            [&]() {
                                m_ownerWindow->close();
                            });
                    }
                },
                preventSubWindowClose);
        }

        m_viewType = currentViewTypeInfo.viewType;
        setOrResetWindowProxy(qOhosWindowProxy, currentViewTypeInfo.optLogicalParent);
    } else {
        syncWindowStateImmediate();
    }

    {
        JsCallBatch jsCallBatch(Q_FUNC_INFO);

        if (windowProxySetupNeeded) {
            if (qOhosWindowProxy != nullptr) {
                // Keep these two adjacent in one batch, or ArkUI can lay out the node between them.
                m_nativeNode->setParent(qOhosWindowProxy->nodeXComponent(), jsCallBatch);
                m_nativeNode->fillToParent(jsCallBatch);
            }
#if QT_CONFIG(draganddrop)
            m_nativeNode->enableDropDisallowedBadge(jsCallBatch);
#endif
        }

        if (viewType() == ViewType::MainWindow) {
            const auto windowStates = m_ownerWindow->windowStates();
            if (windowStates.testFlag(Qt::WindowState::WindowFullScreen)) {
                // A phone window created fullscreen still shows the system bars, so
                // hide them explicitly. On 2-in-1/tablet the window is already
                // immersive at creation; re-applying would only make it twitch.
                if (hadWindowProxy || QOhosDeviceInfo::isPhone())
                    updateWindowFullScreen(jsCallBatch);
            } else if (windowStates.testFlag(Qt::WindowState::WindowMaximized)) {
                updateWindowMaximized(jsCallBatch);
            } else if (QOhosDeviceInfo::isPhone()
                       && m_ownerWindow->flags().testFlag(Qt::ExpandedClientAreaHint)) {
                applyPhoneWindowChrome(jsCallBatch);
            }
        } else if (viewType() == ViewType::SubWindow && m_ohosWindowProxy != nullptr) {
            m_ohosWindowProxy->setFollowParentMultiScreenPolicy(true, jsCallBatch);
        }

        if (m_ohosWindowProxy != nullptr) {
            if (hadWindowProxy)
                updateMainWindowRestored(jsCallBatch);
            showWindow(jsCallBatch);
        }

        // A sub window ignores maximize requests until it is shown.
        if (viewType() == ViewType::SubWindow && m_ohosWindowProxy != nullptr) {
            const auto windowStates = m_ownerWindow->windowStates();
            if (windowStates.testFlag(Qt::WindowState::WindowFullScreen))
                updateWindowFullScreen(jsCallBatch);
            else if (windowStates.testFlag(Qt::WindowState::WindowMaximized))
                updateWindowMaximized(jsCallBatch);
        }
    }

    auto *surface = surfaceOrNull();
    const bool isVulkanWindow =
        m_ownerWindow && m_ownerWindow->surfaceType() == QSurface::VulkanSurface;

    if (surface != nullptr && !isVulkanWindow
            && !m_surfaceHasContent.load(std::memory_order_relaxed))
        surface->clearNativeWindowSurface();

    m_nativeNode->setVisibility(true);

    // Mirrors hide(): ArkUI does not report the node visibility change for an
    // embedded window, so the view has to.
    if (viewType() == ViewType::EmbeddedWindow)
        Q_EMIT windowVisibilityChange(true);
}

void QOhosView::applyPhoneWindowChrome(JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy == nullptr)
        return;

    // Lay the window out under the system bars when fullscreen or when the
    // client area is expanded; only fullscreen also hides the bars.
    const bool fullScreen = m_ownerWindow->windowStates().testFlag(Qt::WindowFullScreen);
    const bool expanded = m_ownerWindow->flags().testFlag(Qt::ExpandedClientAreaHint);
    m_ohosWindowProxy->setWindowLayoutFullScreen(fullScreen || expanded, jsCallBatch);
    m_ohosWindowProxy->setWindowSystemBarEnable(
        fullScreen ? QStringList{}
                   : QStringList{ QStringLiteral("status"), QStringLiteral("navigation") },
        jsCallBatch);
}

void QOhosView::setFullScreen()
{
    JsCallBatch jsCallBatch(Q_FUNC_INFO);
    updateWindowFullScreen(jsCallBatch);
}

void QOhosView::updateWindowFullScreen(JsCallBatch &jsCallBatch)
{
    auto *windowProxy = windowProxyAfterPropertyUpdatesOrNull(jsCallBatch);
    if (windowProxy == nullptr)
        return;

    if (QOhosDeviceInfo::isPhone()) {
        applyPhoneWindowChrome(jsCallBatch);
        return;
    }

    if (!isMaximizeRequestSupportedOrLogWarning()) {
        QOhosPlatformWindow::fromQWindow(m_ownerWindow)->resetRefusedMaximizeState();
        return;
    }

    if (!windowProxy->tryMaximize(QOhosWindowProxy::MaximizePresentation::ENTER_IMMERSIVE))
        QOhosPlatformWindow::fromQWindow(m_ownerWindow)->resetRefusedMaximizeState();
}

void QOhosView::recover()
{
    JsCallBatch jsCallBatch(Q_FUNC_INFO);

    auto *windowProxy = windowProxyAfterPropertyUpdatesOrNull(jsCallBatch);
    if (windowProxy == nullptr)
        return;

    if (!QOhosDeviceInfo::isPhone())
        windowProxy->recover(jsCallBatch);
    else
        applyPhoneWindowChrome(jsCallBatch);
}

void QOhosView::minimize()
{
    JsCallBatch jsCallBatch(Q_FUNC_INFO);
    auto *windowProxy = windowProxyAfterPropertyUpdatesOrNull(jsCallBatch);
    if (windowProxy != nullptr)
        windowProxy->minimize(jsCallBatch);
}

bool QOhosView::canShiftSystemFocus(const QOhosView *fromHostView, const QOhosView *toHostView)
{
    return fromHostView
        && toHostView
        && fromHostView != toHostView
        && fromHostView->m_ohosWindowProxy
        && toHostView->m_ohosWindowProxy;
}

void QOhosView::requestActivate()
{
    if (m_ohosWindowProxy != nullptr) {
        if (QGuiApplicationPrivate::focus_window) {
            const auto *focusView = viewOrNull(QGuiApplicationPrivate::focus_window);
            if (focusView && focusView != this) {
                if (focusView->m_ohosWindowProxy) {
                    focusView->m_ohosWindowProxy->tryShiftAppWindowFocus(*m_ohosWindowProxy);
                } else {
                    const auto *focusHostView =
                        hostViewOrNull(QGuiApplicationPrivate::focus_window);
                    if (canShiftSystemFocus(focusHostView, this)) {
                        focusHostView->m_ohosWindowProxy->tryShiftAppWindowFocus(*m_ohosWindowProxy);
                    } else {
                        // If the previously focused window is an EmbeddedWindow of this window.
                        sendAsyncSyntheticWindowActiveEvent();
                    }
                }
            }
        }
    } else {
        auto *hostView = hostViewOrNull(m_ownerWindow);
        const auto *focusHostView = hostViewOrNull(QGuiApplicationPrivate::focus_window);
        if (canShiftSystemFocus(focusHostView, hostView)) {
            hostView->m_embeddedViewToActivateOnActive = this;
            if (!focusHostView->m_ohosWindowProxy->tryShiftAppWindowFocus(*hostView->m_ohosWindowProxy))
                hostView->m_embeddedViewToActivateOnActive = nullptr;
        } else {
            // for EmbeddedWindow
            sendAsyncSyntheticWindowActiveEvent();
        }
    }
}

void QOhosView::maximize()
{
    JsCallBatch jsCallBatch(Q_FUNC_INFO);
    updateWindowMaximized(jsCallBatch);
}

void QOhosView::updateWindowMaximized(JsCallBatch &jsCallBatch)
{
    auto *windowProxy = windowProxyAfterPropertyUpdatesOrNull(jsCallBatch);
    if (windowProxy == nullptr)
        return;

    if (!isMaximizeRequestSupportedOrLogWarning()) {
        QOhosPlatformWindow::fromQWindow(m_ownerWindow)->resetRefusedMaximizeState();
        return;
    }

    if (!windowProxy->tryMaximize(QOhosWindowProxy::MaximizePresentation::EXIT_IMMERSIVE))
        QOhosPlatformWindow::fromQWindow(m_ownerWindow)->resetRefusedMaximizeState();
}

std::unique_ptr<QOhosView> QOhosView::createForWindow(QOhosPlatformWindow *window, QOhosPropertiesProvider windowPropertiesProvider)
{
    auto *qWindow = window->window();
    QNativeNode::CreateInfo createInfo;
    createInfo.geometry = window->geometry();
    createInfo.window = qWindow;
    createInfo.backgroundColor = windowPropertiesProvider.tryGetProperty<QColor, &QOhosPlatformWindow::surfaceBackgroundColorProperty>();
    createInfo.renderFitPolicyHint = qTransform(
        windowPropertiesProvider.tryGetProperty<int, &QOhosPlatformWindow::nativeNodeRenderFitPolicyHintProperty>(),
        [](int renderFit) {
            return static_cast<::ArkUI_RenderFit>(renderFit);
        });

    QPlatformWindow *parentPlatformWindow = window->parent();

    if (parentPlatformWindow != nullptr) {
        auto *parentPlatformWindow = static_cast<QOhosPlatformWindow *>(window->parent());
        auto *parentView = parentPlatformWindow->ownedViewOrNull();
        createInfo.optParent = parentView != nullptr
            ? std::optional(parentView->m_nativeNode.get())
            : std::nullopt;
    }

    auto nativeNode = QSharedPointer<QNativeNode>::create(createInfo);
    return std::make_unique<QOhosView>(qWindow, nativeNode, windowPropertiesProvider,
                                       createInfo.optParent ? qWindow->parent() : nullptr);
}

QOhosView::ViewGeometry QOhosView::viewGeometry() const
{
    QOhosView::ViewGeometry result;
    if (m_ohosWindowProxy != nullptr) {
        auto windowProperties = m_ohosWindowProxy->getWindowProperties();
        result.frameGeometry = windowProperties.windowRect;
        // Translate relative coordinates of the window to absolute screen values
        result.geometry = windowProperties.drawableRect.translated(windowProperties.windowRect.topLeft());
        // HACK:
        // "result.geometry" might contain invalid size but (1) it will likely contain proper
        // top-left corner coords and (2) "result.frameGeometry" is also valid, so adjust the
        // invalidated size based on these two.
        result.geometry.setSize(
            evaluateGeometrySizeBasedOnFrameGeometry(result.geometry.topLeft(), result.frameGeometry));
        result.displayId = windowProperties.displayId;
    } else {
        result.frameGeometry = m_nativeNode->geometry().toRect();
        result.geometry = result.frameGeometry;

        const auto *ancestorViewWithWindow = ancestorViewWithWindowOrNull();
        result.displayId = ancestorViewWithWindow != nullptr
            ? ancestorViewWithWindow->m_ohosWindowProxy->getWindowProperties().displayId
            : std::nullopt;
    }

    return result;
}

QMargins QOhosView::avoidAreaMargins(QOhosWindowProxy::AvoidAreaType type) const
{
    auto avoidArea = m_avoidAreasProvider(type);
    QMargins margins;
    tryUpdateMaximumMarginsFromAvoidArea(margins, avoidArea);
    return margins;
}

QList<QRect> QOhosView::displayCutoutRects() const
{
    return m_ohosWindowProxy != nullptr ? m_ohosWindowProxy->getDisplayCutoutRects()
                                        : QList<QRect>();
}

QOhosView::ViewType QOhosView::viewType() const
{
    return m_viewType.value_or(ViewType::EmbeddedWindow);
}

bool QOhosView::hasWindowProxy() const
{
    return m_ohosWindowProxy != nullptr;
}

void QOhosView::forceGeometryUpdate()
{
    auto *platformWindow = QOhosPlatformWindow::fromQWindow(m_ownerWindow);
    auto targetWindowGeometry = platformWindow->geometry().marginsAdded(platformWindow->frameMargins());

    m_updateData.position.optPendingUpdateRequest = {targetWindowGeometry.topLeft(), {}};
    m_updateData.size.optPendingUpdateRequest = targetWindowGeometry.size();
    scheduleSystemUpdateIfNeeded();
}

void QOhosView::hide()
{
    switch (viewType()) {
    case ViewType::MainWindow:
    {
        JsCallBatch jsCallBatch(Q_FUNC_INFO);
        hideMainWindow(jsCallBatch);
        m_nativeNode->setVisibility(false, jsCallBatch);
        break;
    }
    case ViewType::FloatWindow:
    case ViewType::SubWindow:
    {
        setOrResetWindowProxy(nullptr, nullptr);
        auto syntheticWindowHiddenEvent = QOhosWindowProxy::WindowEvent {
            .type = QOhosWindowProxy::WindowEventType::WINDOW_HIDDEN,
        };
        Q_EMIT windowEvent(syntheticWindowHiddenEvent);
        m_nativeNode->setVisibility(false);
        break;
    }
    case ViewType::EmbeddedWindow:
        Q_EMIT windowVisibilityChange(false);
        m_nativeNode->setVisibility(false);
        break;
    }
}

void QOhosView::handlePaletteChange()
{
    setTransparentBackground(isWindowTransparencyRequested());
}

void QOhosView::setWindowMask(const QOhosWindowProxy::WindowMask &mask)
{
    if (m_ohosWindowProxy != nullptr)
        m_ohosWindowProxy->setWindowMask(mask);
}

QOhosSurface *QOhosView::surfaceOrNull() const
{
    return m_nativeNode->surfaceOrNull();
}

QHarmonyJsObjectRef QOhosView::abilityObjectRef() const
{
    return m_ohosWindowProxy ? m_ohosWindowProxy->abilityObjectRef() : QHarmonyJsObjectRef();
}

QHarmonyJsObjectRef QOhosView::jsWindowObjectRef() const
{
    return m_ohosWindowProxy ? m_ohosWindowProxy->jsWindowObjectRef() : QHarmonyJsObjectRef();
}

WId QOhosView::viewWindowId() const
{
    return m_nativeNode->windowId();
}

void QOhosView::setParentOrReparent(QOhosView &parentView)
{
    qCDebug(QtForOhos) << "view:" << this << "setParentOrReparent parentView:" << &parentView;
    m_nativeNode->setParent(*parentView.m_nativeNode);
    m_viewType.reset();
    setOrResetWindowProxy(nullptr, parentView.ownerWindow());
}

void QOhosView::tryDetachFromEmbeddedParent()
{
    if (viewType() != ViewType::EmbeddedWindow) {
        qCDebug(QtForOhos) << Q_FUNC_INFO << m_ownerWindow;
        return;
    }

    m_nativeNode->detachFromParentIfPresent();
    m_optLogicalParent = nullptr;

    if (m_ownerWindow->isVisible() && !m_ohosWindowProxy)
        showImmediate();
}

void QOhosView::updateNativeNodeVisibility(bool visible, JsCallBatch &jsCallBatch)
{
    m_nativeNode->setVisibility(visible, jsCallBatch);
    m_lastMainWindowHideMethod = WindowHideMethod::NativeNodeVisibility;
}

void QOhosView::hideMainWindow(JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy == nullptr) {
        updateNativeNodeVisibility(false, jsCallBatch);
        return;
    }

    if (m_ohosWindowProxy->tryHideAbility()) {
        m_lastMainWindowHideMethod = WindowHideMethod::HideAbility;
        return;
    }

    if (QOhosPlatformWindow::isWindowBeingClosedOrDestroyed(m_ownerWindow)) {
        updateNativeNodeVisibility(false, jsCallBatch);
        return;
    }

    m_ohosWindowProxy->minimize(jsCallBatch);
    m_lastMainWindowHideMethod = WindowHideMethod::Minimize;

    auto *platformWindow = QOhosPlatformWindow::fromQWindow(m_ownerWindow);
    if (!platformWindow->windowStates().testFlag(Qt::WindowMinimized))
        ++m_pendingSelfMinimizeEchoes;
}

void QOhosView::syncWindowStateImmediate(WindowStateSyncReason reason)
{
    if (m_ohosWindowProxy == nullptr && m_optLogicalParent == nullptr)
        return;

    std::vector<std::function<void()>> postSurfaceDrawTasks;
    auto updatePostSurfaceDrawTask = qScopeGuard([&]() {
        if (!postSurfaceDrawTasks.empty()) {
            m_optPostSurfaceDrawTask = [postSurfaceDrawTasks = std::move(postSurfaceDrawTasks)]() {
                for (const auto &task: postSurfaceDrawTasks)
                    task();
            };
        }
    });

    if (reason == WindowStateSyncReason::ViewTypeChanged && m_ohosWindowProxy
            && viewType() == ViewType::MainWindow) {
        postSurfaceDrawTasks.emplace_back(
            [weakWindowProxy = QtOhos::makeWeakPtr(m_ohosWindowProxy)]() {
                auto windowProxy = weakWindowProxy.lock();
                if (windowProxy)
                    windowProxy->removeStartingWindow();
            });
    }

    auto *platformWindow = QOhosPlatformWindow::fromQWindow(m_ownerWindow);

    auto targetWindowLimitsToSet =
        viewType() == ViewType::EmbeddedWindow
            ? std::make_pair(m_ownerWindow->minimumSize(), m_ownerWindow->maximumSize())
            : std::make_pair(platformWindow->windowMinimumSize(), platformWindow->windowMaximumSize());

    auto windowFlags = QOhosPlatformWindow::platformWindowFlagsForQWindow(m_ownerWindow);
    bool focusable = !windowFlags.testFlag(Qt::WindowDoesNotAcceptFocus);

    auto submitSystemPropertyUpdate = [](auto &targetProperty, const auto &targetValue) {
        targetProperty.optPendingUpdateRequest = targetValue;
    };

    auto submitOrResetSystemPropertyUpdate = [&submitSystemPropertyUpdate](
        auto &targetProperty,
        const auto &targetValue,
        WindowGeometryPersistenceState windowGeometryPersistenceState) {
        if (windowGeometryPersistenceState == WindowGeometryPersistenceState::Enabled)
            targetProperty.optPendingUpdateRequest.reset();
        else
            submitSystemPropertyUpdate(targetProperty, targetValue);
    };

    submitSystemPropertyUpdate(m_updateData.title, m_ownerWindow->title());

    std::optional<QOhosDisplayInfo::JsDisplayId> optDisplayIdToSynchronize;
    {
        JsCallBatch jsCallBatch(Q_FUNC_INFO);

        auto windowGeometryPersistenceState =
            viewType() == ViewType::MainWindow
                && m_geometryPersistencePolicy != ViewGeometryPersistencePolicy::Ignore
            ? syncWindowGeometryPersistenceState(m_ohosWindowProxy.get(), jsCallBatch)
            : WindowGeometryPersistenceState::Disabled;

        auto currentRuntimeDeviceTypeAndMode = queryQOhosRuntimeDeviceAndMode();
        bool windowGeometrySyncEnabled = false;
        switch (currentRuntimeDeviceTypeAndMode) {
        case QOhosRuntimeDeviceTypeAndMode::HandheldDeviceWindowPcMode:
        case QOhosRuntimeDeviceTypeAndMode::_2in1:
            windowGeometrySyncEnabled = true;
            break;
        case QOhosRuntimeDeviceTypeAndMode::HandheldDeviceFullScreen:
            windowGeometrySyncEnabled = viewType() != ViewType::MainWindow;
            break;
        }

        std::optional<QOhosDisplayInfo::JsDisplayId> targetDisplayId;
        switch (viewType()) {
        case ViewType::SubWindow:
            if (m_optLogicalParent == nullptr)
                qOhosReportFatalErrorAndAbort("%s: logical parent for a subwindow is null", Q_FUNC_INFO);
            targetDisplayId = tryGetSubWindowJsDisplayId(m_optLogicalParent, *m_ohosWindowProxy);
            break;
        case ViewType::MainWindow:
        {
            targetDisplayId = m_ohosWindowProxy->tryGetMainWindowJsDisplayId();
            break;
        }
        case ViewType::FloatWindow:
        case ViewType::EmbeddedWindow:
            break;
        }

        auto targetGeometryToSet = platformWindow->lastRequestedWindowFrameGeometry();

        if (windowGeometrySyncEnabled) {
            submitSystemPropertyUpdate(m_updateData.sizeLimits, targetWindowLimitsToSet);
            submitOrResetSystemPropertyUpdate(
                m_updateData.size, targetGeometryToSet.size(), windowGeometryPersistenceState);

            if (!qt_window_private(m_ownerWindow)->positionAutomatic) {
                submitOrResetSystemPropertyUpdate(
                    m_updateData.position,
                    std::make_pair(targetGeometryToSet.topLeft(), targetDisplayId),
                    windowGeometryPersistenceState);
            }
        }

        submitSystemPropertyUpdate(m_updateData.backgroundTransparent, isWindowTransparencyRequested());

        if (currentRuntimeDeviceTypeAndMode == QOhosRuntimeDeviceTypeAndMode::_2in1)
            submitSystemPropertyUpdate(m_updateData.focusable, focusable);

        if (viewType() == ViewType::SubWindow)
            submitSystemPropertyUpdate(m_updateData.modality, m_ownerWindow->modality());

        submitSystemPropertyUpdate(
            m_updateData.windowMinMaxCloseButtonsState,
            WindowMinMaxCloseButtonsState{
                .maxButtonShown = windowFlags.testFlag(Qt::WindowMaximizeButtonHint),
                .minButtonShown = windowFlags.testFlag(Qt::WindowMinimizeButtonHint),
                .closeButtonShown = windowFlags.testFlag(Qt::WindowCloseButtonHint),
            });

        submitSystemPropertyUpdate(
            m_updateData.windowStaysOnTop, windowFlags.testFlag(Qt::WindowStaysOnTopHint));

        submitSystemPropertyUpdate(
            m_updateData.frameless,
            platformWindow->decorationPreset() == QOhosPlatformWindow::DecorationPreset::Frameless);

        submitSystemPropertyUpdate(
            m_updateData.windowTransparentForInput, windowFlags.testFlag(Qt::WindowTransparentForInput));

        flushSystemPropertyUpdatesImmediate(jsCallBatch);

        bool disableWindowShadow = windowFlags.testFlag(Qt::WindowType::NoDropShadowWindowHint);
        if (disableWindowShadow)
            updateWindowShadowDisabled(jsCallBatch);

        if (!m_ownerWindow->mask().isNull() && m_ohosWindowProxy != nullptr) {
            m_ohosWindowProxy->setWindowMask(
                QOhosWindowProxy::WindowMask {
                    .windowMaskRegion = m_ownerWindow->mask(),
                },
                targetGeometryToSet.size(),
                jsCallBatch);
        }
        const auto privacyModeSetting = m_windowPropertiesProvider
            .tryGetProperty<bool, &QOhosPlatformWindow::windowPrivacyModeSettingProperty>();
        if (privacyModeSetting.has_value())
            setPrivacyMode(privacyModeSetting.value(), jsCallBatch);

        const auto windowCornerRadius = m_windowPropertiesProvider
            .tryGetProperty<double, &QOhosPlatformWindow::windowCornerRadiusProperty>();
        if (windowCornerRadius.has_value())
            setWindowCornerRadius(windowCornerRadius.value(), jsCallBatch);

        const auto keepScreenOn = m_windowPropertiesProvider
            .tryGetProperty<bool, &QOhosPlatformWindow::windowKeepScreenOnProperty>();
        if (keepScreenOn.has_value())
            setWindowKeepScreenOn(keepScreenOn.value(), jsCallBatch);

        auto fixedSizeStateEnabled = m_windowPropertiesProvider
            .tryGetProperty<bool, &QOhosPlatformWindow::windowFixedSizeStateProperty>();
        if (fixedSizeStateEnabled.has_value())
            setFixedSizeStateEnabled(fixedSizeStateEnabled.value(), jsCallBatch);

        auto windowDragResizable = m_windowPropertiesProvider
            .tryGetProperty<bool, &QOhosPlatformWindow::windowDragResizableProperty>();
        if (windowDragResizable.has_value())
            setWindowDragResizable(windowDragResizable.value(), jsCallBatch);

        // NOTE - when position automatic is set we do not control window position
        // therefore no window callback about window position change will be sent
        // and the screen that given window belongs to needs to be synchronized
        bool shouldSynchronizeTargetDisplayIdWithQpa =
            qt_window_private(m_ownerWindow)->positionAutomatic
            && reason == WindowStateSyncReason::ViewTypeChanged
            && m_ohosWindowProxy != nullptr;

        if (shouldSynchronizeTargetDisplayIdWithQpa)
            optDisplayIdToSynchronize = m_ohosWindowProxy->getWindowProperties().displayId;
    }

    if (optDisplayIdToSynchronize) {
        QOhosDisplayInfo::JsDisplayId syntheticDisplayIdChangeEvent = optDisplayIdToSynchronize.value();
        Q_EMIT windowDisplayIdChanged(syntheticDisplayIdChangeEvent);
    }
}

void QOhosView::flushSystemPropertyUpdatesImmediate(JsCallBatch &jsCallBatch)
{
    static const auto systemDataPropertyUpdateFuncPairsTuple = makeSystemUpdateDataPropertyUpdateFuncPairsTuple();

    QtOhos::tupleForEach(
        systemDataPropertyUpdateFuncPairsTuple,
        [&](const auto &updateDataMemberPtrUpdateFuncPair) {
            auto memberPtr = updateDataMemberPtrUpdateFuncPair.first;
            auto updateFuncPtr = updateDataMemberPtrUpdateFuncPair.second;
            auto &property = m_updateData.*memberPtr;
            auto optUpdateRequest = std::exchange(property.optPendingUpdateRequest, {});
            if (optUpdateRequest.has_value())
                (this->*updateFuncPtr)(optUpdateRequest.value(), jsCallBatch);
    });
    m_updatePending = false;
}

QOhosWindowProxy *QOhosView::windowProxyAfterPropertyUpdatesOrNull(JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy == nullptr)
        return nullptr;

    flushSystemPropertyUpdatesImmediate(jsCallBatch);
    return m_ohosWindowProxy.get();
}

void QOhosView::addForeignWindowChild(QOhosForeignWindow *foreignWindow)
{
    m_nativeNode->addForeignWindowChild(foreignWindow);
}

std::optional<QSize> QOhosView::surfaceResolution() const
{
    auto *surface = m_nativeNode->surfaceOrNull();
    return surface != nullptr
        ? surface->surfaceResolution()
        : std::nullopt;
}

bool QOhosView::isFullscreenImmersiveModeEnabled()
{
    return m_ohosWindowProxy != nullptr
        ? m_ohosWindowProxy->getImmersiveModeEnabledState()
        : false;
}

bool QOhosView::isSubWindowCoveringFullScreen() const
{
    if (viewType() == ViewType::SubWindow) {
        auto *screen = m_ownerWindow->screen();
        return screen != nullptr && m_ownerWindow->geometry().size() == screen->geometry().size();
    }

    return false;
}

void QOhosView::updateWindowMinMaxCloseButtonsState(
    const WindowMinMaxCloseButtonsState &state, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr) {
        m_ohosWindowProxy->setWindowTitleButtonVisible(
            state.maxButtonShown, state.minButtonShown, state.closeButtonShown, jsCallBatch);
    }
}

void QOhosView::updateWindowStaysOnTop(bool staysOnTop, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr)
        m_ohosWindowProxy->setWindowTopmost(staysOnTop, jsCallBatch);
}

void QOhosView::updateWindowFrameless(bool frameless, JsCallBatch &jsCallBatch)
{
    bool supportsFramelessWindow = viewType() == ViewType::MainWindow || viewType() == ViewType::SubWindow;
    if (m_ohosWindowProxy != nullptr && supportsFramelessWindow) {
        m_ohosWindowProxy->setWindowDecorVisible(!frameless, jsCallBatch);
        m_ohosWindowProxy->setWindowTitleMoveEnabled(!frameless, jsCallBatch);
    }
}

void QOhosView::setWindowDragResizable(bool dragResizable, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr)
        m_ohosWindowProxy->enableDrag(dragResizable, jsCallBatch);
}

void QOhosView::setWindowMinMaxCloseButtonState(const WindowMinMaxCloseButtonsState &state)
{
    setSystemUpdateProperty(&SystemUpdateData::windowMinMaxCloseButtonsState, state);
}

void QOhosView::setWindowStaysOnTop(bool staysOnTop)
{
    setSystemUpdateProperty(&SystemUpdateData::windowStaysOnTop, staysOnTop);
}

void QOhosView::setFramelessWindow(bool frameless)
{
    setSystemUpdateProperty(&SystemUpdateData::frameless, frameless);
}

void QOhosView::updateWindowShadowDisabled(JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr) {
        constexpr double windowShadowDisabledRadius = 0.0;
        m_ohosWindowProxy->setWindowShadowRadius(windowShadowDisabledRadius, jsCallBatch);
    }
}

void QOhosView::setWindowCornerRadius(double radius, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr)
        m_ohosWindowProxy->setWindowCornerRadius(radius, jsCallBatch);
}

void QOhosView::setWindowTransparentForInput(bool transparentForInput)
{
    setSystemUpdateProperty(&SystemUpdateData::windowTransparentForInput, transparentForInput);
}

bool QOhosView::startMoving()
{
    if (m_ohosWindowProxy != nullptr)
        return m_ohosWindowProxy->startMoving();
    return false;
}

void QOhosView::setPrivacyMode(bool privacyModeEnabled, JsCallBatch &jsCallBatch)
{
    if (m_ohosWindowProxy != nullptr)
        m_ohosWindowProxy->setWindowPrivacyMode(privacyModeEnabled, jsCallBatch);
}

void QOhosView::startDrag(
    const std::vector<QImage> &images, const QPointF &hotspot,
    const QMimeData &mimeData, QOhosConsumer<Qt::DropAction> dropActionConsumer)
{
    m_nativeNode->startDrag(images, hotspot, mimeData, std::move(dropActionConsumer));
}

void QOhosView::restoreMainWindow()
{
    updateMainWindowRestored();
}

void QOhosView::updateMainWindowRestored(JsCallBatch &jsCallBatch)
{
    const auto lastMainWindowHideMethod = std::exchange(m_lastMainWindowHideMethod, {});
    if (m_ohosWindowProxy == nullptr || !m_ohosWindowProxy->qtIsMainWindow())
        return;

    if (!lastMainWindowHideMethod.has_value()) {
        m_ohosWindowProxy->restore(jsCallBatch);
        return;
    }

    switch (lastMainWindowHideMethod.value()) {
    case WindowHideMethod::NativeNodeVisibility:
    case WindowHideMethod::Minimize:
        m_ohosWindowProxy->restore(jsCallBatch);
        break;
    case WindowHideMethod::HideAbility:
        m_ohosWindowProxy->showAbility(jsCallBatch);
        break;
    }
}

void QOhosView::handleWindowStateChange(
    Qt::WindowStates previousWindowState, Qt::WindowStates currentWindowState)
{
    auto stateChange = previousWindowState ^ currentWindowState;
    if (stateChange.testFlag(Qt::WindowState::WindowMinimized) && !currentWindowState.testFlag(Qt::WindowState::WindowMinimized)) {
        if (viewType() == ViewType::MainWindow)
            restoreMainWindow();
        else if (m_ohosWindowProxy)
            showWindow();
    }

    if (stateChange.testFlag(Qt::WindowState::WindowMaximized) && currentWindowState.testFlag(Qt::WindowState::WindowMaximized)) {
        maximize();
        return;
    }

    if (stateChange.testFlag(Qt::WindowState::WindowFullScreen) && currentWindowState.testFlag(Qt::WindowState::WindowFullScreen)) {
        setFullScreen();
        return;
    }

    if (stateChange.testFlag(Qt::WindowState::WindowMinimized) && currentWindowState.testFlag(Qt::WindowState::WindowMinimized)) {
        minimize();
        return;
    }

    if (!currentWindowState) {
        recover();
        return;
    }
}

void QOhosView::handleWindowFlagsChange(
    Qt::WindowFlags previousWindowFlags, Qt::WindowFlags currentWindowFlags)
{
    const auto flagsChange = previousWindowFlags ^ currentWindowFlags;

    bool minMaxCloseButtonStateChanged = (flagsChange & (Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint)) != 0;
    bool windowTypeChanged =
        (previousWindowFlags & Qt::WindowType_Mask) != (currentWindowFlags & Qt::WindowType_Mask);
    bool framelessChanged = (flagsChange & Qt::FramelessWindowHint) != 0 || windowTypeChanged;

    if (minMaxCloseButtonStateChanged || framelessChanged) {
        setWindowMinMaxCloseButtonState(QOhosView::WindowMinMaxCloseButtonsState{
            .maxButtonShown = currentWindowFlags.testFlag(Qt::WindowMaximizeButtonHint),
            .minButtonShown = currentWindowFlags.testFlag(Qt::WindowMinimizeButtonHint),
            .closeButtonShown = currentWindowFlags.testFlag(Qt::WindowCloseButtonHint),
        });
    }

    bool windowStaysOnTopChanged = (flagsChange & Qt::WindowStaysOnTopHint) != 0;
    if (windowStaysOnTopChanged)
        setWindowStaysOnTop(currentWindowFlags.testFlag(Qt::WindowStaysOnTopHint));

    bool transparentForInputChanged = (flagsChange & Qt::WindowTransparentForInput) != 0;
    if (transparentForInputChanged)
        setWindowTransparentForInput(currentWindowFlags.testFlag(Qt::WindowTransparentForInput));

    if (framelessChanged) {
        auto *platformWindow = QOhosPlatformWindow::fromQWindow(m_ownerWindow);
        setFramelessWindow(
            platformWindow->decorationPreset() == QOhosPlatformWindow::DecorationPreset::Frameless);
    }

    bool focusableChanged = (flagsChange & Qt::WindowDoesNotAcceptFocus) != 0;
    if (focusableChanged) {
        bool windowAcceptsFocus = !currentWindowFlags.testFlag(Qt::WindowDoesNotAcceptFocus);
        setFocusable(windowAcceptsFocus);
    }

    {
        JsCallBatch jsCallBatch(Q_FUNC_INFO);

        bool disableWindowShadowChanged = (flagsChange & Qt::NoDropShadowWindowHint) != 0;
        if (disableWindowShadowChanged && currentWindowFlags.testFlag(Qt::NoDropShadowWindowHint))
            updateWindowShadowDisabled(jsCallBatch);

        bool expandedClientAreaChanged = (flagsChange & Qt::ExpandedClientAreaHint) != 0;
        if (expandedClientAreaChanged && QOhosDeviceInfo::isPhone())
            applyPhoneWindowChrome(jsCallBatch);
    }
}

QArkUi::QQtEmbeddedWindowNode::NodeAreaInfo QOhosView::nodeAreaInfo() const
{
    return m_nativeNode->nodeAreaInfo();
}

bool QOhosView::WindowMinMaxCloseButtonsState::operator==(const WindowMinMaxCloseButtonsState &other) const
{
    return maxButtonShown == other.maxButtonShown
        && minButtonShown == other.minButtonShown
        && closeButtonShown == other.closeButtonShown;
}

bool QOhosView::WindowMinMaxCloseButtonsState::operator!=(const WindowMinMaxCloseButtonsState &other) const
{
    return !(*this == other);
}

void QOhosView::setOrResetWindowProxy(std::shared_ptr<QOhosWindowProxy> windowProxy, QWindow *optLogicalParent)
{
    m_ohosWindowProxy.reset();
    m_ohosWindowProxy = windowProxy
        ? QtOhos::makeSharedPtrWithAttachedExtraData<QOhosWindowProxy>(
            windowProxy,
            QWindowProxyRegistry::instance().registerQWindowWithWindowProxy(ownerWindow(), *windowProxy))
        : nullptr;
    m_optLogicalParent = optLogicalParent;
    syncWindowStateImmediate(WindowStateSyncReason::ViewTypeChanged);
}

const QOhosView *QOhosView::viewParentOrNull() const
{
    auto *platformWindow = m_optLogicalParent != nullptr
        ? QOhosPlatformWindow::fromQWindowOrNull(m_optLogicalParent)
        : nullptr;

    return platformWindow != nullptr
        ? platformWindow->ownedViewOrNull()
        : nullptr;
}

const QOhosView *QOhosView::ancestorViewWithWindowOrNull() const
{
    const QOhosView *parent = viewParentOrNull();
    while (parent != nullptr && !parent->m_ohosWindowProxy)
        parent = parent->viewParentOrNull();

    return parent != nullptr && parent->m_ohosWindowProxy
        ? parent
        : nullptr;
}

QPixmap QOhosView::makeSnapshot() const
{
    return m_ohosWindowProxy ? m_ohosWindowProxy->snapshot() : QPixmap();
}

QRect QOhosView::nodeScreenGeometryPixels() const
{
    return m_nativeNode->nodeScreenGeometryPixels();
}

QRect QOhosView::nodeParentRelativeGeometryPixels() const
{
    return m_nativeNode->nodeParentRelativeGeometryPixels();
}

bool QOhosView::consumePendingSelfMinimizeEcho()
{
    if (m_pendingSelfMinimizeEchoes <= 0)
        return false;

    --m_pendingSelfMinimizeEchoes;
    return true;
}

bool QOhosView::isFixedSizeStateEnabled() const
{
    return m_windowPropertiesProvider
        .tryGetProperty<bool, &QOhosPlatformWindow::windowFixedSizeStateProperty>()
        .value_or(false);
}

bool QOhosView::isMaximizeRequestSupportedOrLogWarning() const
{
    if (viewType() != ViewType::SubWindow)
        return true;

    if (!m_ohosWindowProxy->isSubWindowMaximizeSupported()) {
        qCWarning(QtForOhos) << Q_FUNC_INFO << m_ownerWindow
            << "maximize request ignored: the sub window was created without maximize support"
               " (requires API 26, Qt::WindowMaximizeButtonHint and free window mode at creation)";
        return false;
    }

    if (isFixedSizeStateEnabled()) {
        qCWarning(QtForOhos) << Q_FUNC_INFO << m_ownerWindow
            << "maximize request ignored: the sub window has a fixed size";
        return false;
    }

    return true;
}

QT_END_NAMESPACE
