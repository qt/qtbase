// Copyright (C) 2018 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// Qt-Security score:significant reason:default

// This file is included from qnsview.mm, and only used to organize the code

using QWSI = QWindowSystemInterface;

#if defined(QT_NAMESPACE)
// AppKit detects Qt as a third party toolkit by looking up the QNSView
// class by its exact name, which fails for namespaced builds. Without
// this detection AppKit will not install its third party mouse emulation.
// Nor will it install its binary compatibility fallback emulation, since
// we install our own recognizer for Qt Quick and those widgets that do
// support touch. Since we rely on the AppKit third party touch emulation
// for Qt Widgets we explicitly opt in to it here.
static void optInToThirdPartyTouchToMouseEmulation()
{
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    NSString *key = @"NSApplicationRequiresGestureRecognizersFor3rdPartyToolKit";
    if (![defaults volatileDomainForName:NSRegistrationDomain][key]) {
        qCDebug(lcQpaTouch) << "Explicitly opting in to third party mouse emulation";
        [defaults registerDefaults:@{ key: @YES }];
    }
}
Q_CONSTRUCTOR_FUNCTION(optInToThirdPartyTouchToMouseEmulation);
#endif

@implementation QNSView (Touch)

- (void)initTouch
{
    // Touches from touch screens and Sidecar iPads are only
    // supported and delivered by the OS on macOS 27 and up.
    if (@available(macOS 27, *))
        [self initDirectTouch];
}

// -------------- NSTouchTypeIndirect (trackpad touches) -------------------

// Note: Indirect touches are only delivered on explicit request,
// via QCocoaWindow::enableTrackpadTouchDelivery(), as enabling them
// opens the floodgate of raw, non-coalesced touch events from the
// trackpads, which may have a performance impact.

// FIXME: Unify trackpad touch handling code with direct touch handling

- (bool)shouldSendSingleTouch
{
    if (!m_platformWindow)
        return true;

    // QtWidgets expects single-point touch events, QtDeclarative does not.
    // Until there is an API we solve this by looking at the window class type.
    return m_platformWindow->window()->inherits("QWidgetWindow");
}

- (void)touchesBeganWithEvent:(NSEvent *)event
{
    if (!m_platformWindow)
        return;

    const NSTimeInterval timestamp = [event timestamp];
    const QList<QWindowSystemInterface::TouchPoint> points = QCocoaTouch::getCurrentTouchPointList(event, [self shouldSendSingleTouch]);
    qCDebug(lcQpaTouch) << "touchesBeganWithEvent" << points << "from device" << Qt::hex << [event deviceID];
    QWindowSystemInterface::handleTouchEvent<QWindowSystemInterface::SynchronousDelivery>(
        m_platformWindow->window(), timestamp * 1000,
        QCocoaTouch::getTouchDevice(QInputDevice::DeviceType::TouchPad, [event deviceID]),
        points);
}

- (void)touchesMovedWithEvent:(NSEvent *)event
{
    if (!m_platformWindow)
        return;

    const NSTimeInterval timestamp = [event timestamp];

    QCocoaDrag* nativeDrag = QCocoaIntegration::instance()->drag();
    nativeDrag->setLastInputEvent(event, self);

    const QList<QWindowSystemInterface::TouchPoint> points = QCocoaTouch::getCurrentTouchPointList(event, [self shouldSendSingleTouch]);
    qCDebug(lcQpaTouch) << "touchesMovedWithEvent" << points << "from device" << Qt::hex << [event deviceID];
    QWindowSystemInterface::handleTouchEvent<QWindowSystemInterface::SynchronousDelivery>(
        m_platformWindow->window(), timestamp * 1000,
        QCocoaTouch::getTouchDevice(QInputDevice::DeviceType::TouchPad, [event deviceID]),
        points);
}

- (void)touchesEndedWithEvent:(NSEvent *)event
{
    if (!m_platformWindow)
        return;

    const NSTimeInterval timestamp = [event timestamp];

    QCocoaDrag* nativeDrag = QCocoaIntegration::instance()->drag();
    nativeDrag->setLastInputEvent(event, self);

    const QList<QWindowSystemInterface::TouchPoint> points = QCocoaTouch::getCurrentTouchPointList(event, [self shouldSendSingleTouch]);
    qCDebug(lcQpaTouch) << "touchesEndedWithEvent" << points << "from device" << Qt::hex << [event deviceID];
    QWindowSystemInterface::handleTouchEvent<QWindowSystemInterface::SynchronousDelivery>(
        m_platformWindow->window(), timestamp * 1000,
        QCocoaTouch::getTouchDevice(QInputDevice::DeviceType::TouchPad, [event deviceID]),
        points);

    m_platformWindow->updateAllowedTouchTypes();
}

- (void)touchesCancelledWithEvent:(NSEvent *)event
{
    if (!m_platformWindow)
        return;

    const NSTimeInterval timestamp = [event timestamp];

    QCocoaDrag* nativeDrag = QCocoaIntegration::instance()->drag();
    nativeDrag->setLastInputEvent(event, self);

    const QList<QWindowSystemInterface::TouchPoint> points = QCocoaTouch::getCurrentTouchPointList(event, [self shouldSendSingleTouch]);
    qCDebug(lcQpaTouch) << "touchesCancelledWithEvent" << points << "from device" << Qt::hex << [event deviceID];
    QWindowSystemInterface::handleTouchEvent<QWindowSystemInterface::SynchronousDelivery>(
        m_platformWindow->window(), timestamp * 1000,
        QCocoaTouch::getTouchDevice(QInputDevice::DeviceType::TouchPad, [event deviceID]),
        points);

    m_platformWindow->updateAllowedTouchTypes();
}

// ------------- NSTouchTypeDirect (touch screen touches) -------------

- (void)initDirectTouch API_AVAILABLE(macos(27))
{
    // macOS has two machineries for handling gestures: the "legacy"
    // one in AppKit, and the modern one in Gestures.framework. The
    // latter one is used as long as the application's build SDK is
    // macOS 26 or later. Since we rely on the modern behaviors in
    // our implementation, we opt out of direct touch if the app was
    // built against an older SDK.
    static const bool isUsingGesturesFramework = QMacVersion::buildSDK(
        QMacVersion::ApplicationBinary) >= QOperatingSystemVersion::MacOSTahoe;
    if (!isUsingGesturesFramework) {
        qCDebug(lcQpaTouch) << "Application not using Gestures.framework. Disabling direct touch support.";
        return;
    }

    auto *touchEventRecognizer = [[QTouchEventRecognizer alloc] initWithTarget:self
        action:@selector(handleTouchEvents:)];
    touchEventRecognizer.delegate = self;
    touchEventRecognizer.allowedTouchTypes = NSTouchTypeMaskDirect;
#if QT_APPLE_SDK_EQUAL_OR_ABOVE(MACOS(26))
    touchEventRecognizer.name = @"Qt touch event recognizer";
#endif
    [self addGestureRecognizer:[touchEventRecognizer autorelease]];
    self.touchEventRecognizer = touchEventRecognizer;

#if QT_APPLE_SDK_EQUAL_OR_ABOVE(MACOS(27))
    // AppKit assumes two independent top level windows are capable
    // of processing gestures independently, and will also filter
    // the points in the NSEvent the window sees to only include those
    // that target the window, even if they are coming from the same
    // touch device (screen). But on an NSView level we don't get the
    // same event filtering convenience, and we're not tracking and
    // filtering active points per window ourselves, so we can't claim
    // to be capable of non-exclusive gestures. The default exclusivity
    // is to be exclusive, but the NSViewGestureRecognizerIsExclusive
    // Info.plist key may be set explicitly to NO, so we set it here too,
    // just in case.
    self.exclusiveGestureBehavior = NSViewExclusiveGestureBehaviorExclusive;
#endif
}

- (BOOL)gestureRecognizer:(NSGestureRecognizer *)recognizer shouldReceiveTouch:(NSTouch *)touch
{
    Q_ASSERT(qt_objc_cast<QTouchEventRecognizer*>(recognizer));

    if (!m_platformWindow)
        return NO;

    if ([self isTransparentForUserInput])
        return NO;

    qCDebug(lcQpaTouch) << "👇❔ Checking if" << recognizer << "for" << self << "should receive" << touch;

    // AppKit will deliver new touch presses to the deepest hit-test view, and all
    // its superviews, as long as the recognizer of that view is possible, or is
    // already active (possibly running in parallel with other recognizers). As
    // Qt can not deal with multiple windows receiving the same touch point we
    // need to lock the point to a single view. On the initial press, that is the
    // deepest view. But since we do not yet support non-exclusive delivery of
    // different points to two different windows either, we need to treat all
    // future touches as belonging to the recognizer that started the sequence,
    // even if the subsequent presses happen in a subview, as otherwise we would
    // end up delivering the point from our (non-filtered) handleTouchEvent, but
    // without claiming it to AppKit, so we'd lose out on important state changes.
    if (recognizer.state == NSGestureRecognizerStatePossible) {
        if (auto *hitView = [self hitTest:[touch locationInView:self.superview]]; hitView != self) {
            qCDebug(lcQpaTouch) << "Ignoring touch sequence start for" << self << "in" << hitView;
            return NO;
        }
    }

    return YES;
}

/*
    We need to tell AppKit whether we're going to handle the touch
    sequence or not, so that it can install its mouse event emulators
    if we do not. To find out, we ask the window up front, without
    delivering any touch events.

    We do this here, rather than in gestureRecognizer:shouldReceiveTouch,
    as AppKit asks the latter once per began touch, which would give us
    one answer per touch, while we need a single answer for the event,
    covering all its touches.

    For now we only ask for the first event of the sequence, so declining
    hands the entire sequence over to AppKit. The stashed events are then
    discarded when the recognizer is reset.
*/
- (BOOL)gestureRecognizerShouldBegin:(NSGestureRecognizer *)recognizer
{
    if (!m_platformWindow)
        return NO;

    auto *touchRecognizer = qt_objc_cast<QTouchEventRecognizer*>(recognizer);
    Q_ASSERT(touchRecognizer);

    NSEvent *event = touchRecognizer.firstOutstandingEvent;
    Q_ASSERT(event);

    const auto *device = [self touchDeviceForEvent:event];

    // During delivery of the actual touch sequence we do not report the
    // device as having MouseEmulation, as AppKit will not emulate events
    // for touch sequences that our recognizer has taken. But during the
    // query we reflect what happens if the window declines, which is that
    // AppKit will emulate mouse, unless the app claims to be touch native.

    static const bool appClaimsToBeTouchNative = [&]() -> bool {
        NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
        if ([defaults objectForKey:@"NS3PToolKitIsTouchNative"])
            return [defaults boolForKey:@"NS3PToolKitIsTouchNative"];
        id value = NSBundle.mainBundle.infoDictionary[@"NSIsTouchNative"];
        if ([value isKindOfClass:NSNumber.class])
            return [value boolValue];
        return false;
    }();

    // Toggle capabilities of the device without emitting change signal
    auto *devicePrivate = QInputDevicePrivate::get(const_cast<QPointingDevice *>(device));
    QScopedValueRollback capabilitiesRollback(devicePrivate->capabilities);
    if (!appClaimsToBeTouchNative)
        devicePrivate->capabilities |= QInputDevice::Capability::MouseEmulation;

    auto *pressedTouches = [event touchesMatchingPhase:NSTouchPhaseBegan inView:self];

    QList<QWindowSystemInterface::TouchPoint> points;
    for (NSTouch *touch in pressedTouches)
        points.append([self pointForTouch:touch]);

    qCDebug(lcQpaTouch) << "👇🏁 Checking if" << recognizer << "for" << self
        << "should begin based on" << event << "with touches" << pressedTouches;

    if (!QWindowSystemInterface::handleTouchQuery(m_platformWindow->window(), device, points)) {
        qCDebug(lcQpaTouch) << "Touch query was not accepted by" << self
                            << "Leaving touch sequence to AppKit";
        return NO;
    }

    return YES;
}

- (BOOL)gestureRecognizer:(NSGestureRecognizer *)recognizer
        shouldRecognizeSimultaneouslyWithGestureRecognizer:(NSGestureRecognizer *)otherRecognizer
{
    Q_ASSERT(qt_objc_cast<QTouchEventRecognizer*>(recognizer));

    qCDebug(lcQpaTouch) << "Disallowing"
        << otherRecognizer << "in" << otherRecognizer.view
        << "to recognize simultaneously with" << recognizer << "in" << self;

    // FIXME: Extend once we make our recognizer non-exclusive

    // FIXME: What about NSWindowServerSideDragGestureRecognizer,
    // and NSWindowActivationGestureRecognizer, which target the
    // theme frame. Shouldn't we allow those to recognize alongside
    // ours? The default implementation of this method returns
    // NO, so for now we stick with that.

    return NO;
}

/*
    Handles queued up touch events from the gesture recognizer.

    Called from the macOS gesture recognizer machinery, based
    on our recognizer changing its state and being allowed to
    take responsibility for the touch sequence.
 */
- (void)handleTouchEvents:(NSGestureRecognizer *)recognizer
{
    if (!m_platformWindow)
        return;

    qCDebug(lcQpaTouch) << "Handling touches for" << recognizer << "in" << self;
    auto touchRecognizer = qt_objc_cast<QTouchEventRecognizer*>(recognizer);

    // Store state up front, before delivery, so that state changes of the
    // recognizer during delivery (for example when AppKit takes over the
    // touch for a drag, with the drag loop running nested inside our
    // delivery) are not mistakenly treated as having been dealt with by us
    const auto stateBeforeDelivery = recognizer.state;

    if (stateBeforeDelivery == NSGestureRecognizerStateCancelled) {
        // The touch sequence may be cancelled both with outstanding events,
        // or without, and we need to handle both cases, so that Qt gets a
        // notification about the cancellations. If there are outstanding
        // events we skip sending them, as those points are stale.

        // Note also that macOS might in some cases cancel only some of the points,
        // for example when initiating exposé with four fingers instead of the minimum
        // three, in which case one of the points are left stationary. Qt does not have
        // granular touch cancellation (yet), so we treat any cancellation as a
        // full cancel of all touch points.

        Q_ASSERT(touchRecognizer.activeDevice);
        qCDebug(lcQpaTouch) << "✋ Cancelling touches for" << touchRecognizer.activeDevice;
        QWindowSystemInterface::handleTouchCancelEvent<QWSI::SynchronousDelivery>(
            m_platformWindow->window(), NSProcessInfo.processInfo.systemUptime * 1000,
            touchRecognizer.activeDevice);
    } else {
        // Send any outstanding touch events to Qt
        [touchRecognizer enumerateOutstandingEvents:^(NSEvent *event) {
            // Guard against window closing during delivery
            if (!m_platformWindow)
                return;

            // Remember the device we deliver to, so that reset can cancel the
            // sequence in Qt if it never sees an Ended or Cancelled action (see
            // reset). Our action runs inside the gesture coordinator's update
            // pass, so AppKit shouldn't reset the recognizer or call the action
            // again while we deliver, but as precaution we set it before delivery.
            if (!touchRecognizer.activeDevice)
                touchRecognizer.activeDevice = [self touchDeviceForEvent:event];

            qCDebug(lcQpaTouch) << "👇" << event << [event touchesForView:self]
                                << "for" << touchRecognizer.activeDevice
                                << "\n   to" << self;

            Q_ASSERT_X([event touchesMatchingPhase:NSTouchPhaseCancelled inView:self].count == 0,
                "QTouchEventRecognizer", "Got cancelled touches for non-cancelled recognizer");

            QList<QWindowSystemInterface::TouchPoint> points;
            for (NSTouch *touch in [event touchesForView:self])
                points.append([self pointForTouch:touch]);

            QCocoaDrag *nativeDrag = QCocoaIntegration::instance()->drag();
            nativeDrag->setLastInputEvent(event, self);

            QWindowSystemInterface::handleTouchEvent<QWSI::SynchronousDelivery>(
                m_platformWindow->window(), event.timestamp * 1000,
                touchRecognizer.activeDevice, points);
        }];
    }

    if (stateBeforeDelivery == NSGestureRecognizerStateEnded
        || stateBeforeDelivery == NSGestureRecognizerStateCancelled) {
        // We've seen the end/cancel state, so we don't have to do
        // anything during the following reset of the recognizer.
        touchRecognizer.activeDevice = nullptr;
    }
}

- (QWindowSystemInterface::TouchPoint)pointForTouch:(NSTouch*)touch
{
    Q_ASSERT(touch.type == NSTouchTypeDirect);

    QWindowSystemInterface::TouchPoint point;

    point.id = [&]{
        // NSTouch.identity encodes both the device and a 64-bit touch ID, and
        // the OS recycles touch IDs, so a single small map suffices to maintain
        // stable touch point IDs across all views and devices.
        static NSMutableDictionary<id<NSCopying>, NSNumber *> *s_touchIds
            = [NSMutableDictionary new];

        id<NSCopying> identity = touch.identity;
        NSNumber *touchId = s_touchIds[identity];
        if (!touchId) {
            touchId = @(s_touchIds.count);
            s_touchIds[identity] = touchId;
        }
        return touchId.intValue;
    }();

    point.state = [&]{
        switch (touch.phase) {
        case NSTouchPhaseBegan: return QEventPoint::State::Pressed;
        case NSTouchPhaseMoved: return QEventPoint::State::Updated;
        case NSTouchPhaseStationary: return QEventPoint::State::Stationary;
        case NSTouchPhaseEnded: return QEventPoint::State::Released;
        default: Q_UNREACHABLE_RETURN(QEventPoint::State::Unknown);
        }
    }();

    // Direct touch devices (screens) do not expose pressure, and we
    // don't claim the QPointingDevice::Capability::Pressure capability,
    // but fill in a meaningful value in case clients use it anyway.
    point.pressure = point.state == QEventPoint::State::Released ? 0.0 : 1.0;

    const auto globalPosition = [&]() -> QPointF {
        const auto localViewPosition = QPointF::fromCGPoint([touch locationInView:self]);
        return self.platformWindow->mapToGlobalF(localViewPosition);
    }();

    point.area = QRectF(globalPosition - QPointF(0.5, 0.5), QSizeF(1, 1));

    return point;
}

- (const QPointingDevice*)touchDeviceForEvent:(NSEvent*)event
{
    // Resolve pointing device via NSTouch.device, rather than NSEvent.deviceID,
    // as the latter is documented to only be valid for tablet-point and -proximity
    // events, and has also been observed to report 0 for touch cancellation, not
    // matching the deviceID that generated the initial touches.

    return [self touchDeviceForTouch:[event touchesForView:self].anyObject];
}

- (const QPointingDevice*)touchDeviceForTouch:(NSTouch*)touch
{
    Q_ASSERT(touch.type == NSTouchTypeDirect);

    const auto deviceId = qint64(touch.device);
    auto *device = QInputDevicePrivate::fromId(deviceId);

    if (!device) {
        // FIXME: The built in trackpad on a MacBook Pro, or the touch screen on
        // a PROLED MacBook, supports 10 concurrent touch points, but an external
        // trackpad, or a Sidecar touch screen, only supports 5. Find a way to resolve
        // this number from the device itself. For now we use the upper bound.
        const int maxTouchPoints = 10;
        constexpr int buttonCount = 0;

        // Touch sequences are only delivered to Qt once our recognizer has
        // taken them, at which point AppKit will not emulate mouse events
        // for them. The device therefore does not claim MouseEmulation,
        // so that Qt synthesizes mouse events for touches that are not
        // accepted. See gestureRecognizerShouldBegin for how this
        // is reflected during touch queries.
        const QInputDevice::Capabilities capabilities = QInputDevice::Capability::Position;

        device = new QPointingDevice("Touch Screen"_L1, deviceId,
            QInputDevice::DeviceType::TouchScreen,
            QPointingDevice::PointerType::Finger,
            capabilities, maxTouchPoints, buttonCount);

        QWindowSystemInterface::registerInputDevice(device);
    }

    return static_cast<const QPointingDevice*>(device);
}

@end // QNSView (Touch)

@implementation QTouchEventRecognizer {
    NSMutableArray<NSEvent *> *m_outstandingEvents;
    QMacKeyValueObserver m_modalSessionObserver;
}

@dynamic view;

- (instancetype)initWithTarget:(id)target action:(SEL)action
{
    if ((self = [super initWithTarget:target action:action]))
        m_outstandingEvents = [NSMutableArray new];

    return self;
}

- (void)dealloc
{
    [m_outstandingEvents release];
    [super dealloc];
}

- (void)touchesBeganWithEvent:(NSEvent *)event
{
    [self stashEventIfUnique:event];

    if (self.state == NSGestureRecognizerStatePossible) {
        [self observeModalSessions];
        self.state = NSGestureRecognizerStateBegan;
    } else {
        self.state = NSGestureRecognizerStateChanged;
    }
}

/*
    AppKit drops direct touch events for windows that are blocked by an
    application modal session (NSAlert runModal, runModalForWindow:,
    runModalSession:). If the modal session is started from within our
    action, AppKit cancels the recognizer, but if it's started outside
    of touch handling, for example from a timer, the recognizer is not
    cancelled, and never sees the touch sequence end, leaving it active
    (FB25997035).

    To ensure Qt sees the end of the sequence we observe the application's
    modal window while the recognizer is active, and cancel the recognizer
    if a modal session that blocks our window begins. Sheets do not start
    an application modal session, and do not block the touch sequence,
    so those are left alone.
*/
- (void)observeModalSessions
{
    m_modalSessionObserver = QMacKeyValueObserver(NSApp, @"modalWindow", [self]{
        NSWindow *modalWindow = NSApp.modalWindow;
        if (!modalWindow)
            return;

        NSWindow *window = self.view.window;
        if (modalWindow == window || window.worksWhenModal)
            return;

        if (self.state != NSGestureRecognizerStateBegan
            && self.state != NSGestureRecognizerStateChanged)
            return;

        qCDebug(lcQpaTouch) << "✋ Cancelling" << self << "in" << self.view
                            << "due to modal session for" << modalWindow;
        self.state = NSGestureRecognizerStateCancelled;
    });
}

- (void)touchesMovedWithEvent:(NSEvent *)event
{
    [self stashEventIfUnique:event];
    self.state = NSGestureRecognizerStateChanged;
}

- (void)touchesEndedWithEvent:(NSEvent *)event
{
    [self stashEventIfUnique:event];

    if ([event touchesMatchingPhase:NSTouchPhaseTouching inView:self.view].count > 0)
        self.state = NSGestureRecognizerStateChanged;
    else
        self.state = NSGestureRecognizerStateEnded;
}

- (void)touchesCancelledWithEvent:(NSEvent *)event
{
    [self stashEventIfUnique:event];
    self.state = NSGestureRecognizerStateCancelled;
}

/*
    Stash the event, for later consumption when the gesture machinery
    calls our recognizer's action method (handleTouchEvents).

    It's important to not send the touch events prematurely,
    from the individual touch callbacks in the recognizer,
    as the gesture machinery may decide that another recognizer
    should handle the events, and we only know that we are the
    one to handle them once we get a callback to our action method.

    We might also get multiple event callbacks for the same event,
    in case the event contains touch points in different states,
    so we make sure to not add the event more than once.
*/
- (void)stashEventIfUnique:(NSEvent *)event
{
    // Only compare the last object, since we'll only get into this
    // situation for events with touches in more than one phase.
    if (m_outstandingEvents.lastObject != event)
        [m_outstandingEvents addObject:event];
}

- (NSEvent *)firstOutstandingEvent
{
    return m_outstandingEvents.firstObject;
}

/*
    Pass the outstanding events stashed before the current action
    to the block, oldest first, removing each from the queue.

    Our action runs inside the gesture coordinator's update pass, so in
    practice AppKit does not stash events, reset the recognizer, or call
    the action again during delivery. But in case it ever does, we leave
    events stashed during delivery for a later action, stop delivery once
    the recognizer has been reset, and let a nested call of the action take
    over delivery of the remaining events, which keeps them in order.
*/
- (void)enumerateOutstandingEvents:(void (^)(NSEvent *))block
{
    if (!m_outstandingEvents.count)
        return;

    // Retained, so that a new event can't reuse its address after a reset
    NSEvent *lastSeenEvent = [m_outstandingEvents.lastObject retain];

    while ([m_outstandingEvents indexOfObjectIdenticalTo:lastSeenEvent] != NSNotFound) {
        NSEvent *event = [m_outstandingEvents.firstObject retain];
        [m_outstandingEvents removeObjectAtIndex:0];
        block(event);
        [event release];
    }

    [lastSeenEvent release];
}

- (void)reset
{
    qCDebug(lcQpaTouch) << "Reset of" << self << "in" << self.view
        << "with active device" << self.activeDevice
        << [&]() -> QByteArray {
            if (!m_outstandingEvents.count)
                return QByteArray();
            auto *events = [NSMutableArray array];
            for (NSEvent *event in m_outstandingEvents) {
                [events addObject:event];
                [events addObject:event.allTouches.allObjects];
            }
            return "and outstanding events " + QByteArray(events.description.UTF8String);
        }().constData();

    // We only deliver touches to Qt from our action, which AppKit calls
    // once the gesture has officially Began. From then on, any end of the
    // sequence should reach the action as Ended or Cancelled, which clears
    // the activeDevice. If we're reset with activeDevice still set, we missed
    // the end, and Qt is left tracking the points as active, so cancel them
    // here as a safety net.
    if (self.activeDevice && self.view.platformWindow) {
        qCWarning(lcQpaTouch) << "✋⚠️ Cancelling touches for" << self.activeDevice
                              << "due to missed action callback";
        QWindowSystemInterface::handleTouchCancelEvent<QWSI::SynchronousDelivery>(
            self.view.platformWindow->window(), NSProcessInfo.processInfo.systemUptime * 1000,
            self.activeDevice);
    }

    self.activeDevice = nullptr;
    [m_outstandingEvents removeAllObjects];
    m_modalSessionObserver.removeObserver();
}

- (NSPoint)locationInView:(NSView *)view
{
    // AppKit asks for the location of the gesture when we start a drag
    // from a touch, so we base the location on the event that initiated
    // the drag. FIXME: Track the last delivered event without QCocoaDrag.
    auto *event = QCocoaIntegration::instance()->drag()->lastInputEvent();
    if (!event)
        return NSZeroPoint;

    if (event.type != NSEventTypeDirectTouch)
        return NSZeroPoint;

    // Once AppKit takes over the drag it does so by emulating the mouse based
    // on an arbitrary touch in the window, so for drags started with multiple
    // fingers touching the behavior is not predictable. Pick the touch the same
    // way, so that the start location has a higher chance of matching the right
    // finger in practice.
    NSTouch *touch = [event touchesMatchingPhase:NSTouchPhaseTouching inView:nil].anyObject;
    if (!touch)
        touch = event.allTouches.anyObject;

    return touch ? [touch locationInView:view] : NSZeroPoint;
}

@end
