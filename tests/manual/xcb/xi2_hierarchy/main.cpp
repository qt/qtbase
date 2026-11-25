// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

// Manual test for XI2 device hierarchy changes.
//
// A slave that X moves to another master - XIRemoveMaster with
// return_mode=AttachToMaster - must stay in QInputDevice::devices(), with the
// new master as its QObject parent and the new master's seatName. X keeps
// reporting such a slave; without the fix in QXcbConnection::xi2SetupDevices()
// it would be deleted together with the removed master.
//
// The test drives the scenario itself, using the application's own X
// connection: it creates a master pair, detaches a real slave from the core
// pointer (it becomes floating) and makes Qt rescan the hierarchy so that Qt
// forgets it. It then attaches the slave to the new master and makes Qt rescan
// again, so that Qt registers the slave as a child of that master, and removes
// the master with return_mode=AttachToMaster to the virtual core pointer.
//
// Qt ignores SLAVE_ATTACHED and SLAVE_DETACHED events, so temporary masters are
// created and removed to make it rescan the hierarchy.
//
// Note: while the slave is detached from the core pointer, the pointer it
// belongs to does not move the cursor for a moment.

#include <QDebug>
#include <QGuiApplication>
#include <QInputDevice>
#include <QLoggingCategory>

#include <QtCore/qtestsupport_core.h>
#include <QtGui/qguiapplication_platform.h>

#include <xcb/xcb.h>
#include <xcb/xinput.h>

#include <cstdlib>
#include <cstring>

namespace {

struct Device
{
    int id = 0;
    int type = 0;
    int attachment = 0;
    QString name;
};

QList<Device> queryDevices(xcb_connection_t *connection)
{
    QList<Device> devices;
    auto *reply = xcb_input_xi_query_device_reply(
            connection, xcb_input_xi_query_device(connection, XCB_INPUT_DEVICE_ALL), nullptr);
    if (!reply)
        return devices;
    auto iterator = xcb_input_xi_query_device_infos_iterator(reply);
    for (; iterator.rem; xcb_input_xi_device_info_next(&iterator)) {
        devices.append({ int(iterator.data->deviceid), int(iterator.data->type),
                         int(iterator.data->attachment),
                         QString::fromUtf8(xcb_input_xi_device_info_name(iterator.data),
                                           xcb_input_xi_device_info_name_length(iterator.data)) });
    }
    std::free(reply);
    return devices;
}

QString deviceDump()
{
    QString dump;
    for (const QInputDevice *device : QInputDevice::devices()) {
        const auto *parent = qobject_cast<const QInputDevice *>(device->parent());
        dump += QStringLiteral("  \"%1\" id=%2 type=%3 parentId=%4 seatName=\"%5\"\n")
                        .arg(device->name())
                        .arg(device->systemId())
                        .arg(int(device->type()))
                        .arg(parent ? QString::number(parent->systemId())
                                    : QStringLiteral("<not a device>"))
                        .arg(device->seatName());
    }
    return dump;
}

qint64 parentId(const QInputDevice *device)
{
    const auto *parent = device ? qobject_cast<const QInputDevice *>(device->parent()) : nullptr;
    return parent ? parent->systemId() : -1;
}

const QInputDevice *deviceById(qint64 systemId)
{
    const auto devices = QInputDevice::devices();
    for (const QInputDevice *device : devices) {
        if (device->systemId() == systemId)
            return device;
    }
    return nullptr;
}

bool changeHierarchy(xcb_connection_t *connection, xcb_input_hierarchy_change_t *change)
{
    xcb_generic_error_t *error =
            xcb_request_check(connection,
                              xcb_input_xi_change_hierarchy_checked(connection, 1, change));
    const bool ok = !error;
    std::free(error);
    xcb_flush(connection);
    return ok;
}

bool addMaster(xcb_connection_t *connection, const QByteArray &name)
{
    const int length4 = int((sizeof(xcb_input_add_master_t) + name.size() + 3) / 4);
    QByteArray buffer(length4 * 4, '\0');
    auto *add = reinterpret_cast<xcb_input_add_master_t *>(buffer.data());
    add->type = XCB_INPUT_HIERARCHY_CHANGE_TYPE_ADD_MASTER;
    add->len = uint16_t(length4);
    add->name_len = uint16_t(name.size());
    add->send_core = 1;
    add->enable = 1;
    std::memcpy(buffer.data() + sizeof(*add), name.constData(), size_t(name.size()));
    return changeHierarchy(connection,
                           reinterpret_cast<xcb_input_hierarchy_change_t *>(buffer.data()));
}

bool attachSlave(xcb_connection_t *connection, int slave, int master)
{
    xcb_input_attach_slave_t attach = {};
    attach.type = XCB_INPUT_HIERARCHY_CHANGE_TYPE_ATTACH_SLAVE;
    attach.len = sizeof(attach) / 4;
    attach.deviceid = xcb_input_device_id_t(slave);
    attach.master = xcb_input_device_id_t(master);
    return changeHierarchy(connection, reinterpret_cast<xcb_input_hierarchy_change_t *>(&attach));
}

bool detachSlave(xcb_connection_t *connection, int slave)
{
    xcb_input_detach_slave_t detach = {};
    detach.type = XCB_INPUT_HIERARCHY_CHANGE_TYPE_DETACH_SLAVE;
    detach.len = sizeof(detach) / 4;
    detach.deviceid = xcb_input_device_id_t(slave);
    return changeHierarchy(connection, reinterpret_cast<xcb_input_hierarchy_change_t *>(&detach));
}

bool removeFloatingMaster(xcb_connection_t *connection, int master)
{
    xcb_input_remove_master_t remove = {};
    remove.type = XCB_INPUT_HIERARCHY_CHANGE_TYPE_REMOVE_MASTER;
    remove.len = sizeof(remove) / 4;
    remove.deviceid = xcb_input_device_id_t(master);
    remove.return_mode = XCB_INPUT_CHANGE_MODE_FLOAT;
    return changeHierarchy(connection, reinterpret_cast<xcb_input_hierarchy_change_t *>(&remove));
}

bool removeMaster(xcb_connection_t *connection, int master, int returnPointer, int returnKeyboard)
{
    xcb_input_remove_master_t remove = {};
    remove.type = XCB_INPUT_HIERARCHY_CHANGE_TYPE_REMOVE_MASTER;
    remove.len = sizeof(remove) / 4;
    remove.deviceid = xcb_input_device_id_t(master);
    remove.return_mode = XCB_INPUT_CHANGE_MODE_ATTACH;
    remove.return_pointer = xcb_input_device_id_t(returnPointer);
    remove.return_keyboard = xcb_input_device_id_t(returnKeyboard);
    return changeHierarchy(connection, reinterpret_cast<xcb_input_hierarchy_change_t *>(&remove));
}

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QLoggingCategory::setFilterRules(QStringLiteral("qt.qpa.input.devices=true"));

    if (QGuiApplication::platformName() != QLatin1String("xcb")) {
        qWarning("This test needs the xcb platform plugin, but the platform is \"%s\".",
                 qPrintable(QGuiApplication::platformName()));
        return 77;
    }

    qInfo().noquote() << "XI2 device hierarchy test: attach a slave to a temporary master, then "
                         "remove that master with return_mode=AttachToMaster.";
    qInfo().noquote() << "Initial devices:\n" + deviceDump();

    const auto *x11 = qApp->nativeInterface<QNativeInterface::QX11Application>();
    if (!x11 || !x11->connection()) {
        qWarning("Cannot get the xcb connection of the application.");
        return 77;
    }
    xcb_connection_t *connection = x11->connection();

    const QList<Device> initialDevices = queryDevices(connection);
    const Device *corePointer = nullptr;
    const Device *coreKeyboard = nullptr;
    const Device *slave = nullptr;
    for (const Device &device : initialDevices) {
        if (device.type == XCB_INPUT_DEVICE_TYPE_MASTER_POINTER && !corePointer) {
            corePointer = &device;
        } else if (device.type == XCB_INPUT_DEVICE_TYPE_MASTER_KEYBOARD && !coreKeyboard) {
            coreKeyboard = &device;
        } else if (device.type == XCB_INPUT_DEVICE_TYPE_SLAVE_POINTER && !slave
                   && !device.name.contains(QLatin1String("XTEST"))) {
            slave = &device;
        }
    }
    if (!corePointer || !coreKeyboard || !slave) {
        qWarning("Need a core pointer, a core keyboard and a non-XTEST slave pointer.");
        return 77;
    }

    int failures = 0;
    const auto check = [&failures](bool ok, const QString &what) {
        qInfo().noquote() << (ok ? "PASS:" : "FAIL:") << what;
        if (!ok)
            ++failures;
    };
    const auto findMaster = [connection](const QByteArray &name, int type) {
        // X names the pair "<name> pointer" and "<name> keyboard".
        const QString prefix = QString::fromLatin1(name) + u' ';
        const QList<Device> devices = queryDevices(connection);
        for (const Device &device : devices) {
            if (device.type == type && device.name.startsWith(prefix))
                return device.id;
        }
        return 0;
    };

    // 1. Create the master that the slave will be attached to. The name gets
    //    a per-process suffix so that devices a previous run left behind
    //    cannot be mistaken for the ones created here.
    const QByteArray nameSuffix = QByteArrayLiteral("-")
            + QByteArray::number(QCoreApplication::applicationPid());
    const QByteArray masterName = QByteArrayLiteral("qt-xi2-test") + nameSuffix;
    qInfo().noquote() << "Creating master" << masterName;
    if (!addMaster(connection, masterName)) {
        qWarning("Failed to create the master.");
        return 1;
    }
    const int masterPointer = findMaster(masterName, XCB_INPUT_DEVICE_TYPE_MASTER_POINTER);
    const int masterKeyboard = findMaster(masterName, XCB_INPUT_DEVICE_TYPE_MASTER_KEYBOARD);
    if (!masterPointer || !masterKeyboard) {
        qWarning("The new master pair was not found.");
        return 1;
    }
    check(QTest::qWaitFor([&] { return deviceById(masterPointer) != nullptr; }),
          "Qt knows the new master");

    // Create and remove a temporary master: MASTER_ADDED makes Qt rescan the
    // hierarchy.
    const auto rescan = [&](const QByteArray &name, auto &&condition, const char *what) {
        qInfo().noquote() << "Creating master" << name << "to make Qt rescan the hierarchy";
        check(addMaster(connection, name), "the temporary master was created");
        check(QTest::qWaitFor(condition), what);
        const int triggerPointer = findMaster(name, XCB_INPUT_DEVICE_TYPE_MASTER_POINTER);
        if (triggerPointer) {
            check(removeFloatingMaster(connection, triggerPointer),
                  "the temporary master was removed");
            check(QTest::qWaitFor([&] { return deviceById(triggerPointer) == nullptr; }),
                  "Qt forgot the temporary master");
        }
    };

    // 2. Detach the slave from the core pointer. Qt ignores SLAVE_DETACHED, so
    //    the rescan in step 3 is what makes it forget the floating slave.
    qInfo().noquote() << QStringLiteral("Detaching slave \"%1\" (id %2) from the core pointer")
                                 .arg(slave->name).arg(slave->id);
    check(detachSlave(connection, slave->id), "the slave was detached");

    // 3. Make Qt rescan the hierarchy: it skips floating slaves, so it drops
    //    the slave from QInputDevice::devices().
    rescan(QByteArrayLiteral("qt-xi2-rescan") + nameSuffix,
           [&] { return deviceById(slave->id) == nullptr; },
           "Qt forgot the floating slave");

    // 4. Attach the slave to the new master. Qt ignores SLAVE_ATTACHED, so the
    //    rescan in step 5 is what makes it register the slave as a child of
    //    the new master.
    qInfo().noquote() << QStringLiteral("Attaching slave \"%1\" (id %2) to master %3")
                                 .arg(slave->name).arg(slave->id).arg(masterPointer);
    check(attachSlave(connection, slave->id, masterPointer), "the slave was attached");

    // 5. Make Qt rescan the hierarchy: the slave is new to Qt, so it is
    //    registered as a child of the new master.
    rescan(QByteArrayLiteral("qt-xi2-rescan-attach") + nameSuffix,
           [&] { return parentId(deviceById(slave->id)) == masterPointer; },
           "Qt now parents the slave to the new master");

    // 6. Remove the master the slave is attached to, asking X to move the slave
    //    to the core pointer instead of removing it. Without the fix in
    //    xi2SetupDevices(), deleting the master deletes the slave with it.
    qInfo().noquote() << QStringLiteral("Removing master %1 with return_mode=AttachToMaster to the "
                                        "core pointer (id %2)").arg(masterPointer).arg(corePointer->id);
    check(removeMaster(connection, masterPointer, corePointer->id, coreKeyboard->id),
          "the master was removed");
    const auto movedToCorePointer = [&] {
        const QInputDevice *moved = deviceById(slave->id);
        const QInputDevice *core = deviceById(corePointer->id);
        return moved && core && parentId(moved) == corePointer->id
                && moved->seatName() == core->seatName();
    };
    check(QTest::qWaitFor(movedToCorePointer), "the slave moved to the core pointer");

    const QInputDevice *moved = deviceById(slave->id);
    check(moved, "the slave is still in QInputDevice::devices()");
    check(parentId(moved) == corePointer->id, "the slave's parent is the core pointer");
    const QInputDevice *corePointerDevice = deviceById(corePointer->id);
    check(moved && corePointerDevice && moved->seatName() == corePointerDevice->seatName(),
          "the slave's seatName matches the core pointer's");

    qInfo().noquote() << "Final devices:\n" + deviceDump();

    if (failures) {
        qWarning("%d check(s) failed", failures);
        return 1;
    }
    qInfo("All checks passed.");
    return 0;
}
