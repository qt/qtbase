// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only


#include <QtCore/qcoreapplication_platform.h>
#include <QTest>
#include <QMimeData>
#include <QSignalSpy>
#if QT_CONFIG(process)
#include <QProcess>
#endif
#include <QtCore/QDebug>
#include <QtCore/QElapsedTimer>
#include <QtCore/QFileInfo>
#include <QtCore/QDir>
#include <QtCore/QUrl>
#include <QtCore/QVariant>
#include <QtGui/QGuiApplication>
#include <QtGui/QClipboard>
#include <QtGui/QImage>
#include <QtGui/QPixmap>
#include <QtGui/QColor>
#include "../../../shared/platformclipboard.h"
#ifdef Q_OS_ANDROID
#  include <QtCore/QThread>
#  include <QtCore/QJniObject>
#  include <QtCore/qnativeinterface.h>
#endif

#ifdef Q_OS_MACOS
#  include <QtGui/private/qmacmimeregistry_p.h>
#  include <QtGui/qutimimeconverter.h>
#  include <AppKit/AppKit.h>
#  include <algorithm>
#endif

#ifdef Q_OS_WIN
#  include <QtGui/private/qguiapplication_p.h>
#  include <QtGui/qwindowsmimeconverter.h>
#  include <QtGui/qpa/qplatformintegration.h>
#  include <QtCore/QScopeGuard>
#  include <QtCore/qt_windows.h>
#  include <ole2.h>
#endif

using namespace Qt::StringLiterals;

#ifdef Q_OS_ANDROID
QT_BEGIN_NAMESPACE
Q_DECLARE_JNI_CLASS(Object, "java/lang/Object")
Q_DECLARE_JNI_CLASS(CharSequence, "java/lang/CharSequence")
Q_DECLARE_JNI_CLASS(ClipboardManager, "android/content/ClipboardManager")
Q_DECLARE_JNI_CLASS(ClipData, "android/content/ClipData")
QT_END_NAMESPACE
#endif

class tst_QClipboard : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
#if QT_CONFIG(clipboard)
    void init();
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS) || defined(Q_OS_QNX)
    void copy_exit_paste();
    void copyImage();
#endif
#ifdef Q_OS_MACOS
    void copyUrls_data();
    void copyUrls();
    void fileUrlConversion_data();
    void fileUrlConversion();
    void pasteboardItems_data();
    void pasteboardItems();
#endif
    void capabilityFunctions();
    void modes();
    void testSignals();
    void setMimeData();
    void clearBeforeSetText();
    void clearBeforeSetMimeData();
    void getTextFromHTMLMimeType();
#ifdef Q_OS_ANDROID
    void mimeDataFormatsAndText();
    void externalChangeSignalsOnGuiThread();
#endif
#  ifdef Q_OS_WIN
    void testWindowsMimeRegisterType();
    void testWindowsMime_data();
    void testWindowsMime();
    void copyImageOffersPngStream();
#  endif // Q_OS_WIN
#endif // clipboard
};

void tst_QClipboard::initTestCase()
{
#if defined(Q_OS_HARMONY)
    QSKIP("Skipping qclipboard tests on OHOS due to pasteboard permission requirements");
#endif
#if !QT_CONFIG(clipboard)
    QSKIP("This test requires clipboard support");
#endif
    if (QGuiApplication::platformName().startsWith(QLatin1String("wayland"), Qt::CaseInsensitive))
        QSKIP("Wayland: Manipulating the clipboard requires real input events. Can't auto test.");
    if (qgetenv("XDG_CURRENT_DESKTOP").toLower().contains("ubuntu:gnome")
        && QSysInfo::productVersion() == "24.04"_L1
        && QSysInfo::prettyProductName() == "Ubuntu 24.04 LTS"_L1)
        QSKIP("This hangs on Ubuntu 24.04(.0) GNOME/X11, see also QTBUG-129567.");
}

#if QT_CONFIG(clipboard)
void tst_QClipboard::init()
{
#if QT_CONFIG(process) && !defined(Q_OS_ANDROID)
    const QString testdataDir = QFileInfo(QFINDTESTDATA("copier")).absolutePath();
    QVERIFY2(QDir::setCurrent(testdataDir), qPrintable("Could not chdir to " + testdataDir));
#endif
#if defined(Q_OS_QNX)
    QDir clipboardDir("clipboard");

    if (!clipboardDir.exists()) {
        QVERIFY2(clipboardDir.mkpath("."), "Failed to create clipboard directory");
    }

    QFile file("clipboard/.qnxclipboard");
    if (!file.exists()) {
        QVERIFY2(file.open(QIODevice::WriteOnly), "Failed to create .qnxclipboard");
        file.close();
    }

    qputenv("QQNX_CLIPBOARD", QFile::encodeName(clipboardDir.absolutePath()));
#endif
}

Q_DECLARE_METATYPE(QClipboard::Mode)

/*
    Tests that the capability functions are implemented on all
    platforms.
*/
void tst_QClipboard::capabilityFunctions()
{
    QClipboard * const clipboard =  QGuiApplication::clipboard();

    clipboard->supportsSelection();
    clipboard->supportsFindBuffer();
    clipboard->ownsSelection();
    clipboard->ownsClipboard();
    clipboard->ownsFindBuffer();
}

/*
    Test that text inserted into the clipboard in different modes is
    kept separate.
*/
void tst_QClipboard::modes()
{
    QClipboard * const clipboard =  QGuiApplication::clipboard();

    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");

    const QString defaultMode = "default mode text;";
    clipboard->setText(defaultMode);
    QCOMPARE(clipboard->text(), defaultMode);

    if (clipboard->supportsSelection()) {
        const QString selectionMode = "selection mode text";
        clipboard->setText(selectionMode, QClipboard::Selection);
        QCOMPARE(clipboard->text(QClipboard::Selection), selectionMode);
        QCOMPARE(clipboard->text(), defaultMode);
    }

    if (clipboard->supportsFindBuffer()) {
        const QString searchMode = "find mode text";
        clipboard->setText(searchMode, QClipboard::FindBuffer);
        QCOMPARE(clipboard->text(QClipboard::FindBuffer), searchMode);
        QCOMPARE(clipboard->text(), defaultMode);
    }
}

// A predicate to be used with a QSignalSpy / QTRY_VERIFY to ensure all delayed
// notifications are eaten. It waits at least one cycle and returns true when
// no new signals arrive.
class EatSignalSpyNotificationsPredicate
{
public:
    explicit EatSignalSpyNotificationsPredicate(QSignalSpy &spy) : m_spy(spy) { reset(); }

    operator bool() const
    {
        if (m_timer.elapsed() && !m_spy.size())
            return true;
        m_spy.clear();
        return false;
    }

    inline void reset() { m_timer.start(); }

private:
    QSignalSpy &m_spy;
    QElapsedTimer m_timer;
};

/*
    Test that the appropriate signals are emitted when the clipboard
    contents is changed by calling the qt functions.
*/
void tst_QClipboard::testSignals()
{
    qRegisterMetaType<QClipboard::Mode>("QClipboard::Mode");

    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");

    QClipboard * const clipboard =  QGuiApplication::clipboard();

    QSignalSpy changedSpy(clipboard, SIGNAL(changed(QClipboard::Mode)));
    QSignalSpy dataChangedSpy(clipboard, SIGNAL(dataChanged()));
    // Clipboard notifications are asynchronous with the new AddClipboardFormatListener
    // in Windows Vista (5.4). Eat away all signals to ensure they don't interfere
    // with the QTRY_COMPARE below.
    EatSignalSpyNotificationsPredicate noLeftOverDataChanges(dataChangedSpy);
    EatSignalSpyNotificationsPredicate noLeftOverChanges(changedSpy);
    QTRY_VERIFY(noLeftOverChanges && noLeftOverDataChanges);

    QSignalSpy searchChangedSpy(clipboard, SIGNAL(findBufferChanged()));
    QSignalSpy selectionChangedSpy(clipboard, SIGNAL(selectionChanged()));

    const QString text = "clipboard text;";

    // Test the default mode signal.
    clipboard->setText(text);
    QTRY_COMPARE(dataChangedSpy.size(), 1);
    QCOMPARE(searchChangedSpy.size(), 0);
    QCOMPARE(selectionChangedSpy.size(), 0);
    QCOMPARE(changedSpy.size(), 1);
    QCOMPARE(changedSpy.at(0).size(), 1);
    QCOMPARE(qvariant_cast<QClipboard::Mode>(changedSpy.at(0).at(0)), QClipboard::Clipboard);

    changedSpy.clear();

    // Test the selection mode signal.
    if (clipboard->supportsSelection()) {
        clipboard->setText(text, QClipboard::Selection);
        QCOMPARE(selectionChangedSpy.size(), 1);
        QCOMPARE(changedSpy.size(), 1);
        QCOMPARE(changedSpy.at(0).size(), 1);
        QCOMPARE(qvariant_cast<QClipboard::Mode>(changedSpy.at(0).at(0)), QClipboard::Selection);
    } else {
        QCOMPARE(selectionChangedSpy.size(), 0);
    }
    QCOMPARE(dataChangedSpy.size(), 1);
    QCOMPARE(searchChangedSpy.size(), 0);

    changedSpy.clear();

    // Test the search mode signal.
    if (clipboard->supportsFindBuffer()) {
        clipboard->setText(text, QClipboard::FindBuffer);
        QCOMPARE(searchChangedSpy.size(), 1);
        QCOMPARE(changedSpy.size(), 1);
        QCOMPARE(changedSpy.at(0).size(), 1);
        QCOMPARE(qvariant_cast<QClipboard::Mode>(changedSpy.at(0).at(0)), QClipboard::FindBuffer);
    } else {
        QCOMPARE(searchChangedSpy.size(), 0);
    }
    QCOMPARE(dataChangedSpy.size(), 1);
}

#if defined(Q_OS_WIN) || defined(Q_OS_MACOS) || defined(Q_OS_QNX)
static bool runHelper(const QString &program, const QStringList &arguments, QByteArray *errorMessage)
{
#if QT_CONFIG(process)
    QProcess process;
    process.setProcessChannelMode(QProcess::ForwardedChannels);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("QT_QPA_PLATFORM"), QGuiApplication::platformName());
    process.setProcessEnvironment(env);
    process.start(program, arguments);
    if (!process.waitForStarted()) {
        *errorMessage = "Unable to start '" + program.toLocal8Bit() + " ': "
                        + process.errorString().toLocal8Bit();
        return false;
    }

    // Windows: Due to implementation changes, the event loop needs
    // to be spun since we ourselves also need to answer the
    // WM_DRAWCLIPBOARD message as we are in the chain of clipboard
    // viewers. Check for running before waitForFinished() in case
    // the process terminated while processEvents() was executed.
    bool running = true;
    for (int i = 0; i < 60 && running; ++i) {
        QGuiApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        if (process.state() != QProcess::Running || process.waitForFinished(500))
            running = false;
    }
    if (running) {
        process.kill();
        *errorMessage = "Timeout running '" + program.toLocal8Bit() + '\'';
        return false;
    }
    if (process.exitStatus() != QProcess::NormalExit) {
        *errorMessage = "Process '" + program.toLocal8Bit() + "' crashed.";
        return false;
    }
    if (process.exitCode()) {
        *errorMessage = "Process '" + program.toLocal8Bit() + "' returns "
                        + QByteArray::number(process.exitCode());
        return false;
    }
    return true;
#else // QT_CONFIG(process)
    Q_UNUSED(program);
    Q_UNUSED(arguments);
    Q_UNUSED(errorMessage);
    return false;
#endif // QT_CONFIG(process)
}

// Test that pasted text remains on the clipboard after a Qt application exits.
// This test does not make sense on X11 and embedded, copied data disappears from the clipboard when the application exits
void tst_QClipboard::copy_exit_paste()
{
#if QT_CONFIG(process)
    // ### It's still possible to test copy/paste - just keep the apps running
    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");
    if (QGuiApplication::platformName().startsWith(QLatin1String("offscreen"), Qt::CaseInsensitive))
        QSKIP("Offscreen platform does not support cross-process clipboard");
    const QString stringArgument(QStringLiteral("Test string."));
    QByteArray errorMessage;
    QVERIFY2(runHelper(QStringLiteral("copier/copier"), QStringList(stringArgument), &errorMessage),
             errorMessage.constData());
#ifdef Q_OS_MACOS
    // The Pasteboard needs a moment to breathe (at least on older Macs).
    QTest::qWait(100);
#endif // Q_OS_MACOS
    QVERIFY2(runHelper(QStringLiteral("paster/paster"),
                       QStringList() << QStringLiteral("--text") << stringArgument,
                       &errorMessage),
             errorMessage.constData());
#endif // QT_CONFIG(process)
}

void tst_QClipboard::copyImage()
{
#if QT_CONFIG(process)
    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");
    if (QGuiApplication::platformName().startsWith(QLatin1String("offscreen"), Qt::CaseInsensitive))
        QSKIP("Offscreen platform does not support cross-process clipboard");
    QImage image(100, 100, QImage::Format_ARGB32);
    image.fill(QColor(Qt::transparent));
    image.setPixel(QPoint(1, 0), QColor(Qt::blue).rgba());
    QGuiApplication::clipboard()->setImage(image);
#ifdef Q_OS_MACOS
    // The Pasteboard needs a moment to breathe (at least on older Macs).
    QTest::qWait(100);
#endif // Q_OS_MACOS
    // paster will perform hard-coded checks on the copied image.
    QByteArray errorMessage;
    QVERIFY2(runHelper(QStringLiteral("paster/paster"),
                       QStringList(QStringLiteral("--image")), &errorMessage),
             errorMessage.constData());
#endif // QT_CONFIG(process)
}

#ifdef Q_OS_MACOS
static void addUrlRows()
{
    QTest::addColumn<QList<QUrl>>("urls");

    const QUrl localFile1 = QUrl::fromLocalFile(u"/tmp/qclipboard-test-1.txt"_s);
    const QUrl localFile2 = QUrl::fromLocalFile(u"/tmp/qclipboard-test-2.txt"_s);
    const QUrl remote1(u"https://www.qt.io/"_s);
    const QUrl remote2(u"https://doc.qt.io/"_s);

    QTest::newRow("local file") << QList<QUrl>{ localFile1 };
    QTest::newRow("remote url") << QList<QUrl>{ remote1 };
    QTest::newRow("local files") << QList<QUrl>{ localFile1, localFile2 };
    QTest::newRow("remote urls") << QList<QUrl>{ remote1, remote2 };
    QTest::newRow("local file and remote url") << QList<QUrl>{ localFile1, remote1 };
    QTest::newRow("remote url and local file") << QList<QUrl>{ remote1, localFile1 };
    QTest::newRow("remote urls before local files")
            << QList<QUrl>{ remote1, localFile1, remote2, localFile2 };
}

void tst_QClipboard::copyUrls_data()
{
    addUrlRows();
}

// Test that all URLs survive a round trip through the native clipboard,
// and not just the first one.
void tst_QClipboard::copyUrls()
{
#if QT_CONFIG(process)
    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");
    if (QGuiApplication::platformName().startsWith(QLatin1String("offscreen"), Qt::CaseInsensitive))
        QSKIP("Offscreen platform does not support cross-process clipboard");

    QFETCH(QList<QUrl>, urls);

    auto *mimeData = new QMimeData;
    mimeData->setUrls(urls);
    QGuiApplication::clipboard()->setMimeData(mimeData);
    // The Pasteboard needs a moment to breathe (at least on older Macs).
    QTest::qWait(100);

    QStringList arguments;
    for (const QUrl &url : std::as_const(urls))
        arguments << u"--url"_s << url.toString();

    QByteArray errorMessage;
    QVERIFY2(runHelper(QStringLiteral("paster/paster"), arguments, &errorMessage),
             errorMessage.constData());
#endif // QT_CONFIG(process)
}

void tst_QClipboard::fileUrlConversion_data()
{
    addUrlRows();
}

// Test that the public.file-url converter produces one entry per URL. The
// public.file-url of item i is entry i of the list, so URLs that are not
// local files must get an empty entry instead of being skipped, or the
// following items would get the wrong file URLs.
void tst_QClipboard::fileUrlConversion()
{
    QFETCH(QList<QUrl>, urls);

    const auto converters = QMacMimeRegistry::all(QUtiMimeConverter::HandlerScopeFlag::Clipboard);
    const auto it = std::find_if(converters.cbegin(), converters.cend(), [](const auto *converter) {
        return converter->utiForMime(u"text/uri-list"_s) == "public.file-url"_L1;
    });
    if (it == converters.cend())
        QSKIP("No converter for public.file-url registered on this platform");
    const QUtiMimeConverter *converter = *it;

    QMimeData mimeData;
    mimeData.setUrls(urls);
    QCOMPARE(converter->count(&mimeData), urls.size());

    QVariantList urlVariants;
    for (const QUrl &url : std::as_const(urls))
        urlVariants.append(url);
    const QList<QByteArray> fileUrls = converter->convertFromMime(
            u"text/uri-list"_s, urlVariants, u"public.file-url"_s);
    QCOMPARE(fileUrls.size(), urls.size());

    for (qsizetype i = 0; i < urls.size(); ++i) {
        if (urls.at(i).isLocalFile()) {
            const QUrl fileUrl = QUrl::fromEncoded(fileUrls.at(i));
            QVERIFY(fileUrl.isLocalFile());
            QCOMPARE(fileUrl.path(), urls.at(i).path());
        } else {
            QVERIFY(fileUrls.at(i).isEmpty());
        }
    }
}

// Returns the types of each item on the general pasteboard, without
// resolving any of the promised data.
static QList<QStringList> pasteboardItemTypes()
{
    QList<QStringList> items;
    @autoreleasepool {
        for (NSPasteboardItem *item in NSPasteboard.generalPasteboard.pasteboardItems) {
            QStringList types;
            for (NSPasteboardType type in item.types)
                types << QString::fromNSString(type);
            items << types;
        }
    }
    return items;
}

void tst_QClipboard::pasteboardItems_data()
{
    addUrlRows();
}

// Test that each URL is written as its own pasteboard item with a public.url,
// and that only the items for local files promise a public.file-url, as we
// can't deliver one for the other URLs.
void tst_QClipboard::pasteboardItems()
{
    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");
    if (QGuiApplication::platformName().startsWith(QLatin1String("offscreen"), Qt::CaseInsensitive))
        QSKIP("Offscreen platform does not use the native pasteboard");

    QFETCH(QList<QUrl>, urls);

    NSPasteboard *pasteboard = NSPasteboard.generalPasteboard;
    const NSInteger changeCountBefore = pasteboard.changeCount;

    auto *mimeData = new QMimeData;
    mimeData->setUrls(urls);
    QGuiApplication::clipboard()->setMimeData(mimeData);

    // The pasteboard server may not have seen our write yet, in which
    // case we would read back the contents from before the write.
    QTRY_VERIFY(pasteboard.changeCount != changeCountBefore);

    const QList<QStringList> items = pasteboardItemTypes();
    QCOMPARE(items.size(), urls.size());
    for (qsizetype i = 0; i < urls.size(); ++i) {
        const QStringList &types = items.at(i);
        QVERIFY2(types.contains(u"public.url"_s),
                 qPrintable(u"Item %1 has types %2"_s.arg(i).arg(types.join(u", "))));
        QCOMPARE(types.contains(u"public.file-url"_s), urls.at(i).isLocalFile());
    }
}
#endif // Q_OS_MACOS

#endif // Q_OS_WIN || Q_OS_MACOS || Q_OS_QNX

void tst_QClipboard::setMimeData()
{
    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");
    QMimeData *mimeData = new QMimeData;
    const QString TestName(QLatin1String("tst_QClipboard::setMimeData() mimeData"));
    mimeData->setObjectName(TestName);

    QGuiApplication::clipboard()->setMimeData(mimeData);
    QCOMPARE(QGuiApplication::clipboard()->mimeData(), (const QMimeData *)mimeData);
    QCOMPARE(QGuiApplication::clipboard()->mimeData()->objectName(), TestName);

    // set it to the same data again, it shouldn't delete mimeData (and crash as a result)
    QGuiApplication::clipboard()->setMimeData(mimeData);
    QCOMPARE(QGuiApplication::clipboard()->mimeData(), (const QMimeData *)mimeData);
    QCOMPARE(QGuiApplication::clipboard()->mimeData()->objectName(), TestName);
    QGuiApplication::clipboard()->clear();
    const QMimeData *appMimeData = QGuiApplication::clipboard()->mimeData();
    QVERIFY(appMimeData != mimeData || appMimeData->objectName() != TestName);

    // check for crash when using the same mimedata object on several clipboards
    QMimeData *data = new QMimeData;
    data->setText("foo");

    QGuiApplication::clipboard()->setMimeData(data, QClipboard::Clipboard);
    if (QGuiApplication::clipboard()->supportsSelection())
        QGuiApplication::clipboard()->setMimeData(data, QClipboard::Selection);
    if (QGuiApplication::clipboard()->supportsFindBuffer())
        QGuiApplication::clipboard()->setMimeData(data, QClipboard::FindBuffer);

    QSignalSpy spySelection(QGuiApplication::clipboard(), SIGNAL(selectionChanged()));
    QSignalSpy spyData(QGuiApplication::clipboard(), SIGNAL(dataChanged()));
    // Clipboard notifications are asynchronous with the new AddClipboardFormatListener
    // in Windows Vista (5.4). Eat away all signals to ensure they don't interfere
    // with the QTRY_COMPARE below.
    EatSignalSpyNotificationsPredicate noLeftOverDataChanges(spyData);
    QTRY_VERIFY(noLeftOverDataChanges);
    QSignalSpy spyFindBuffer(QGuiApplication::clipboard(), SIGNAL(findBufferChanged()));

    QGuiApplication::clipboard()->clear(QClipboard::Clipboard);
    QGuiApplication::clipboard()->clear(QClipboard::Selection); // used to crash on X11
    QGuiApplication::clipboard()->clear(QClipboard::FindBuffer);

    if (QGuiApplication::clipboard()->supportsSelection())
        QCOMPARE(spySelection.size(), 1);
    else
        QCOMPARE(spySelection.size(), 0);

    if (QGuiApplication::clipboard()->supportsFindBuffer())
        QCOMPARE(spyFindBuffer.size(), 1);
    else
        QCOMPARE(spyFindBuffer.size(), 0);

    QTRY_COMPARE(spyData.size(), 1);

    // an other crash test
    data = new QMimeData;
    data->setText("foo");

    QGuiApplication::clipboard()->setMimeData(data, QClipboard::Clipboard);
    if (QGuiApplication::clipboard()->supportsSelection())
        QGuiApplication::clipboard()->setMimeData(data, QClipboard::Selection);
    if (QGuiApplication::clipboard()->supportsFindBuffer())
        QGuiApplication::clipboard()->setMimeData(data, QClipboard::FindBuffer);

    QMimeData *newData = new QMimeData;
    newData->setText("bar");

    spySelection.clear();
    noLeftOverDataChanges.reset();
    QTRY_VERIFY(noLeftOverDataChanges);
    spyFindBuffer.clear();

    QGuiApplication::clipboard()->setMimeData(newData, QClipboard::Clipboard);
    if (QGuiApplication::clipboard()->supportsSelection())
        QGuiApplication::clipboard()->setMimeData(newData, QClipboard::Selection); // used to crash on X11
    if (QGuiApplication::clipboard()->supportsFindBuffer())
        QGuiApplication::clipboard()->setMimeData(newData, QClipboard::FindBuffer);

    if (QGuiApplication::clipboard()->supportsSelection())
        QCOMPARE(spySelection.size(), 1);
    else
        QCOMPARE(spySelection.size(), 0);

    if (QGuiApplication::clipboard()->supportsFindBuffer())
        QCOMPARE(spyFindBuffer.size(), 1);
    else
        QCOMPARE(spyFindBuffer.size(), 0);

    QTRY_COMPARE(spyData.size(), 1);
}

void tst_QClipboard::clearBeforeSetText()
{
    QGuiApplication::processEvents();

    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");

    const QString text = "tst_QClipboard::clearBeforeSetText()";

    // setText() should work after processEvents()
    QGuiApplication::clipboard()->setText(text);
    QCOMPARE(QGuiApplication::clipboard()->text(), text);
    QGuiApplication::processEvents();
    QCOMPARE(QGuiApplication::clipboard()->text(), text);

    // same with clear(): we must give up ownership. We can't assert that the
    // system clipboard is empty on xcb, since a desktop clipboard manager may
    // immediately reclaim the selection and republish its own persisted content.
    QGuiApplication::clipboard()->clear();
    QVERIFY(!QGuiApplication::clipboard()->ownsClipboard());
    if (!QGuiApplication::platformName().startsWith("xcb"_L1))
        QVERIFY(QGuiApplication::clipboard()->text().isEmpty());
    QGuiApplication::processEvents();
    QVERIFY(!QGuiApplication::clipboard()->ownsClipboard());
    if (!QGuiApplication::platformName().startsWith("xcb"_L1))
        QVERIFY(QGuiApplication::clipboard()->text().isEmpty());

    // setText() again
    QGuiApplication::clipboard()->setText(text);
    QCOMPARE(QGuiApplication::clipboard()->text(), text);
    QGuiApplication::processEvents();
    QCOMPARE(QGuiApplication::clipboard()->text(), text);

    // clear() immediately followed by setText() should still return the text
    QGuiApplication::clipboard()->clear();
    QVERIFY(!QGuiApplication::clipboard()->ownsClipboard());
    if (!QGuiApplication::platformName().startsWith("xcb"_L1))
        QVERIFY(QGuiApplication::clipboard()->text().isEmpty());
    QGuiApplication::clipboard()->setText(text);
    QCOMPARE(QGuiApplication::clipboard()->text(), text);
    QGuiApplication::processEvents();
    QCOMPARE(QGuiApplication::clipboard()->text(), text);
}

void tst_QClipboard::clearBeforeSetMimeData() // QTBUG-108346
{
    QGuiApplication::processEvents();

    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");
    if (QGuiApplication::platformName().startsWith("offscreen"_L1, Qt::CaseInsensitive))
        QSKIP("Offscreen platform does not support clipboard");

    const QString html = QStringLiteral("<b>Hello <i>world</i></b>");
    const QString text = QStringLiteral("Hello world");

    // clear() immediately followed by setMimeData() should expose the new data,
    // with no stale leftover formats from before the clear(). On platforms where
    // a desktop clipboard manager can race in to claim the selection after clear()
    // releases it (e.g. to persist the outgoing content),
    // reusing a stale cached ownership timestamp when re-claiming it in setMimeData() would
    // lose that race, and this would then fail or time out below.
    QGuiApplication::clipboard()->clear();
    QVERIFY(!QGuiApplication::clipboard()->ownsClipboard());
    // QTBUG-108346 regression check; not valid on xcb, where a clipboard manager may reclaim
    if (!QGuiApplication::platformName().startsWith("xcb"_L1))
        QVERIFY(QGuiApplication::clipboard()->mimeData()->formats().isEmpty());

    auto *mimeData = new QMimeData;
    mimeData->setHtml(html);
    mimeData->setText(text);
    QGuiApplication::clipboard()->setMimeData(mimeData);

    QTRY_VERIFY(QGuiApplication::clipboard()->mimeData()->hasHtml());
    QVERIFY(QGuiApplication::clipboard()->mimeData()->hasText());
    QCOMPARE(QGuiApplication::clipboard()->mimeData()->html(), html);
    QCOMPARE(QGuiApplication::clipboard()->mimeData()->text(), text);
}

void tst_QClipboard::getTextFromHTMLMimeType()
{
    QClipboard * clipboard = QGuiApplication::clipboard();
    QMimeData * mimeData = new QMimeData();
    const QString testString("TEST");
    const QString htmlString(QLatin1String("<html><body>") + testString + QLatin1String("</body></html>"));

    mimeData->setText(testString);
    mimeData->setHtml(htmlString);
    clipboard->setMimeData(mimeData);

    QCOMPARE(clipboard->text(), testString);
    QVERIFY(clipboard->mimeData()->hasText());
    QVERIFY(clipboard->mimeData()->hasHtml());
    QCOMPARE(clipboard->mimeData()->text(), testString);
    QCOMPARE(clipboard->mimeData()->html(), htmlString);
}

#ifdef Q_OS_ANDROID
void tst_QClipboard::mimeDataFormatsAndText()
{
    QClipboard *clipboard = QGuiApplication::clipboard();
    const QString text = QStringLiteral("Qt clipboard test");
    clipboard->setText(text);

    const QMimeData *mimeData = clipboard->mimeData();
    QVERIFY(mimeData->hasText());
    QCOMPARE(mimeData->text(), text);

    const QList<QUrl> urls{QUrl(QStringLiteral("https://qt.io"))};
    QMimeData *urlMimeData = new QMimeData;
    urlMimeData->setUrls(urls);
    clipboard->setMimeData(urlMimeData);

    mimeData = clipboard->mimeData();
    QVERIFY(mimeData->hasUrls());
    QCOMPARE(mimeData->urls(), urls);
}

void tst_QClipboard::externalChangeSignalsOnGuiThread()
{
    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");

    QClipboard *clipboard = QGuiApplication::clipboard();

    QThread *dataChangedThread = nullptr;
    QThread *changedThread = nullptr;
    connect(clipboard, &QClipboard::dataChanged, clipboard, [&] {
        dataChangedThread = QThread::currentThread();
    }, Qt::DirectConnection);
    connect(clipboard, &QClipboard::changed, clipboard, [&](QClipboard::Mode mode) {
        if (mode == QClipboard::Clipboard)
            changedThread = QThread::currentThread();
    }, Qt::DirectConnection);

    auto *iface = qApp->nativeInterface<QNativeInterface::QAndroidApplication>();
    QVERIFY(iface);
    using namespace QtJniTypes;
    auto service = iface->context().callMethod<Object>(
            "getSystemService", QStringLiteral("clipboard"));
    QVERIFY(service.isValid());
    auto clipboardManager = ClipboardManager::fromJObject(service.object<jobject>());
    QVERIFY(clipboardManager.isValid());
    auto clip = ClipData::callStaticMethod<ClipData>(
            "newPlainText",
            CharSequence(QJniObject::fromString("external")),
            CharSequence(QJniObject::fromString("Qt clipboard test")));
    QVERIFY(clip.isValid());
    clipboardManager.callMethod<void>("setPrimaryClip", clip);

    QTRY_VERIFY(dataChangedThread);
    QTRY_VERIFY(changedThread);
    QCOMPARE(dataChangedThread, clipboard->thread());
    QCOMPARE(changedThread, clipboard->thread());
}

#endif

#  ifdef Q_OS_WIN

using QWindowsMimeConverter = QWindowsMimeConverter;
using QWindowsApplication = QNativeInterface::Private::QWindowsApplication;

class TestMime : public QWindowsMimeConverter
{
public:
    bool canConvertFromMime(const FORMATETC &, const QMimeData *) const override
    {
        return false;
    }

    bool convertFromMime(const FORMATETC &, const QMimeData *, STGMEDIUM *) const override
    {
        return false;
    }

    QList<FORMATETC> formatsForMime(const QString &, const QMimeData *) const override
    {
        formatsForMimeCalled = true;
        return {};
    }

    bool canConvertToMime(const QString &, IDataObject *) const override
    {
        return false;
    }

    QVariant convertToMime(const QString &, IDataObject *, QMetaType) const override
    {
        return QVariant();
    }

    QString mimeForFormat(const FORMATETC &) const override
    {
        return {};
    }

    mutable bool formatsForMimeCalled = false;
};

void tst_QClipboard::testWindowsMimeRegisterType()
{
    auto nativeWindowsApp = dynamic_cast<QWindowsApplication *>(QGuiApplicationPrivate::platformIntegration());
    QVERIFY(nativeWindowsApp);
    const int type = nativeWindowsApp->registerMimeType("foo/bar");
    QVERIFY2(type >= 0, QByteArray::number(type));
}

void tst_QClipboard::testWindowsMime_data()
{
    QTest::addColumn<QVariant>("data");
    QTest::newRow("string") << QVariant(QStringLiteral("bla"));
    QPixmap pm(10, 10);
    pm.fill(Qt::black);
    QTest::newRow("pixmap") << QVariant(pm);
}

void tst_QClipboard::testWindowsMime()
{
    QFETCH(QVariant, data);
    // Basic smoke test for crashes, copy some text into clipboard and check whether
    // the test implementation is called.
    TestMime testMime;
    auto nativeWindowsApp = dynamic_cast<QWindowsApplication *>(QGuiApplicationPrivate::platformIntegration());
    QVERIFY(nativeWindowsApp);
    nativeWindowsApp->registerMime(&testMime);

    auto clipboard = QGuiApplication::clipboard();
    switch (data.metaType().id()) {
    case QMetaType::QString:
        clipboard->setText(data.toString());
        break;
    case QMetaType::QPixmap:
        clipboard->setPixmap(data.value<QPixmap>());
        break;
    default:
        break;
    }
    QTRY_VERIFY(testMime.formatsForMimeCalled);

    nativeWindowsApp->unregisterMime(&testMime);
}

// Regression test for QTBUG-126191: MS Office requests CF_PNG via
// TYMED_ISTREAM and rejects results delivered with any other tymed.
void tst_QClipboard::copyImageOffersPngStream()
{
    if (!PlatformClipboard::isAvailable())
        QSKIP("Native clipboard not working in this setup");
    if (QGuiApplication::platformName().startsWith("offscreen"_L1, Qt::CaseInsensitive))
        QSKIP("Offscreen platform does not support clipboard");

    QImage source(2, 1, QImage::Format_ARGB32);
    source.setPixel(0, 0, qRgba(0xff, 0x00, 0x00, 0xff)); // opaque
    source.setPixel(1, 0, qRgba(0x00, 0x00, 0x00, 0x00)); // transparent
    QGuiApplication::clipboard()->setImage(source);

    IDataObject *pDataObj = nullptr;
    QVERIFY(SUCCEEDED(::OleGetClipboard(&pDataObj)));
    auto releaseDataObj = qScopeGuard([&] { pDataObj->Release(); });

    FORMATETC fc = { CLIPFORMAT(::RegisterClipboardFormat(L"PNG")),
                     nullptr, DVASPECT_CONTENT, -1, TYMED_ISTREAM };
    STGMEDIUM medium = {};
    QCOMPARE(pDataObj->GetData(&fc, &medium), S_OK);
    auto releaseMedium = qScopeGuard([&] { ::ReleaseStgMedium(&medium); });
    QCOMPARE(medium.tymed, DWORD(TYMED_ISTREAM));

    QByteArray pngBytes;
    char buf[4096];
    ULONG bytesRead = 0;
    while (medium.pstm->Read(buf, sizeof(buf), &bytesRead) == S_OK && bytesRead > 0)
        pngBytes.append(buf, qsizetype(bytesRead));

    QImage decoded;
    QVERIFY(decoded.loadFromData(pngBytes, "PNG"));
    QCOMPARE(qAlpha(decoded.pixel(0, 0)), 0xff);
    QCOMPARE(qAlpha(decoded.pixel(1, 0)), 0x00);
}

#  endif // Q_OS_WIN

#endif // QT_CONFIG(clipboard)

QTEST_MAIN(tst_QClipboard)

#include "tst_qclipboard.moc"
