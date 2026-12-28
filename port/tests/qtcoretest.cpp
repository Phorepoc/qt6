// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtcoretest.cpp -- QtCore on the real system: every check prints "[qtcore] ok/FAIL ..." to the kernel trace. Exit code = failures.
#include <QtCore>
#include <atomic>
#include <fcntl.h>
#include <unistd.h>
#include <phq_native.h>

using namespace Qt::StringLiterals;

static int fails;
static void trace(QtMsgType, const QMessageLogContext &, const QString &text)
{
    const QByteArray b = "[qtcore] " + text.toUtf8();
    phq_debug_print(b.constData(), int(b.size()));
}
#define CHECK(name, cond) do { const bool ok_ = (cond); if (!ok_) ++fails; qInfo("%s %s", ok_ ? "ok  " : "FAIL", name); } while (0)

class Worker : public QObject
{
    Q_OBJECT
public slots:
    void work(int n) { where = QThread::currentThread(); emit done(n * 2, QThread::currentThread()->objectName()); }
signals:
    void done(int result, const QString &threadName);
public:
    QThread *where = nullptr;
};

static void strings()
{
    CHECK("QString arg", QStringLiteral("%1 + %2 = %3").arg(1).arg(2.5).arg(3.5) == "1 + 2.5 = 3.5"_L1);
    const QString greek = QString::fromUtf8("\xce\xba\xce\xb1\xce\xbb\xce\xb7\xce\xbc\xce\xad\xcf\x81\xce\xb1");
    CHECK("QString upper case", greek.toUpper() == QString::fromUtf8("\xce\x9a\xce\x91\xce\x9b\xce\x97\xce\x9c\xce\x88\xce\xa1\xce\x91"));
    CHECK("UTF-8 round trip", QString::fromUtf8(greek.toUtf8()) == greek && greek.size() == 8);
    CHECK("QRegularExpression", QRegularExpression("(\\d+)-(\\d+)"_L1).match("on 2026-12"_L1).captured(2) == "12"_L1);
    CHECK("double to text", QByteArray::number(0.1, 'g', 17) == "0.10000000000000001" && "1e300"_ba.toDouble() == 1e300);
    qInfo("locale %s, codec of the system %s", qPrintable(QLocale::system().name()), QStringDecoder(QStringDecoder::System).name());
    CHECK("QLocale German", QLocale(QLocale::German).toString(1234567.5, 'f', 1) == "1.234.567,5"_L1);
    CHECK("QLocale French date", QLocale(QLocale::French).toString(QDate(2026, 12, 27), "d MMMM yyyy"_L1) == QString::fromUtf8("27 d\xc3\xa9" "cembre 2026"));
    const QDateTime now = QDateTime::currentDateTime();
    qInfo("now %s, UTC %s, zone %s", qPrintable(now.toString(Qt::ISODateWithMs)), qPrintable(now.toUTC().toString(Qt::ISODate)), QTimeZone::systemTimeZoneId().constData());
    CHECK("QDateTime", now.isValid() && now.date().year() >= 2026);
    const QJsonDocument doc = QJsonDocument::fromJson(R"({"a":[1,2,{"b":"x"}],"c":1.5})");
    CHECK("QJsonDocument", doc["a"][2]["b"].toString() == "x"_L1 && doc["c"].toDouble() == 1.5);
    CHECK("SHA-256", QCryptographicHash::hash("abc", QCryptographicHash::Sha256).toHex().startsWith("ba7816bf8f01cfea"));
    CHECK("QUuid / QRandomGenerator", QUuid::createUuid() != QUuid::createUuid() && QRandomGenerator::system()->generate64() != QRandomGenerator::system()->generate64());
    CHECK("compress", qUncompress(qCompress(QByteArray(10000, 'x'))) == QByteArray(10000, 'x'));
    qInfo("system: %s | %s | %s | %s | %s | host %s", qPrintable(QSysInfo::productType()), qPrintable(QSysInfo::prettyProductName()), qPrintable(QSysInfo::kernelType()),
          qPrintable(QSysInfo::kernelVersion()), qPrintable(QSysInfo::buildAbi()), qPrintable(QSysInfo::machineHostName()));
}

static void files()
{
    CHECK("cleanPath", QDir::cleanPath("C:/a/../b//c/."_L1) == "C:/b/c"_L1 && QDir::cleanPath("C:/a/.."_L1) == "C:/"_L1 && QDir::cleanPath("C:/.."_L1) == "C:/.."_L1);
    CHECK("separators", QDir::toNativeSeparators("C:/a/b"_L1) == "C:\\a\\b"_L1 && QDir::fromNativeSeparators("C:\\a\\b"_L1) == "C:/a/b"_L1);
    CHECK("absolute paths", QDir::isAbsolutePath("C:/x"_L1) && QDir::isAbsolutePath("/c/x"_L1) && !QDir::isAbsolutePath("x/y"_L1) && QDir("C:/"_L1).isRoot());
    CHECK("file URL", QUrl::fromLocalFile("C:/a b/c.txt"_L1).toString() == "file:///C:/a b/c.txt"_L1 && QUrl("file:///C:/a%20b"_L1).toLocalFile() == "C:/a b"_L1);
    qInfo("application %s in %s", qPrintable(QCoreApplication::applicationFilePath()), qPrintable(QCoreApplication::applicationDirPath()));
    CHECK("applicationFilePath", QFileInfo(QCoreApplication::applicationFilePath()).fileName().compare("qtcoretest.exe"_L1, Qt::CaseInsensitive) == 0);
    qInfo("current %s, home %s, temp %s, root %s", qPrintable(QDir::currentPath()), qPrintable(QDir::homePath()), qPrintable(QDir::tempPath()), qPrintable(QDir::rootPath()));
    for (int t = 0; t <= int(QStandardPaths::GenericStateLocation); ++t) {
        const auto l = QStandardPaths::StandardLocation(t);
        qInfo("  %s: %s", QMetaEnum::fromType<QStandardPaths::StandardLocation>().valueToKey(t), qPrintable(QStandardPaths::standardLocations(l).join(" ; "_L1)));
    }
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    CHECK("mkpath", QDir().mkpath(dir) && QDir(dir).exists());
    QFile f(dir + QString(u"/\u03b1 test.txt"));
    CHECK("QFile write", f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write("line 1\nline 2\n") == 14 && f.flush());
    f.close();
    CHECK("QFile read", f.open(QIODevice::ReadOnly) && f.readLine() == "line 1\n" && f.seek(7) && f.readAll() == "line 2\n");
    f.close();
    const QFileInfo i(f.fileName());
    qInfo("file %s: %lld bytes, changed %s", qPrintable(i.absoluteFilePath()), i.size(), qPrintable(i.lastModified().toString(Qt::ISODate)));
    CHECK("QFileInfo", i.exists() && i.isFile() && i.size() == 14 && qAbs(i.lastModified().secsTo(QDateTime::currentDateTime())) < 10);
    CHECK("QDir lists it", QDir(dir).entryList(QDir::Files).contains(QString(u"\u03b1 test.txt")));
    CHECK("copy and rename", QFile::copy(f.fileName(), dir + "/copy.txt"_L1) && QFile::rename(dir + "/copy.txt"_L1, dir + "/moved.txt"_L1) && QFile::exists(dir + "/moved.txt"_L1) && !QFile::exists(dir + "/copy.txt"_L1));
    CHECK("open of a missing file", !QFile(dir + "/none"_L1).open(QIODevice::ReadOnly) && !QFile::exists(dir + "/none"_L1));
    QFile map(f.fileName());
    CHECK("open for map", map.open(QIODevice::ReadOnly));
    const uchar *m = map.map(0, 14);
    qInfo("QFile::map: %s", m ? "works" : qPrintable(map.errorString()));
    if (m) {
        CHECK("what is mapped", memcmp(m, "line 1\nline 2\n", 14) == 0);
        CHECK("QFile::unmap", map.unmap(const_cast<uchar *>(m)));
    }
    map.close();                    // the file server deletes no file that is open or mapped
    {
        const QByteArray tmp = QDir::tempPath().toUtf8(), d2 = dir.toUtf8();
        struct { QByteArray name; int flags, mode; } tries[] = {
            { d2 + "/a.t1", O_CREAT | O_EXCL | O_RDWR, 0666 }, { d2 + "/a.t2", O_CREAT | O_EXCL | O_RDWR, 0600 },
            { tmp + "/a.t3", O_CREAT | O_EXCL | O_RDWR, 0666 }, { tmp + "/a.t4", O_CREAT | O_EXCL | O_RDWR, 0600 } };
        for (const auto &x : tries) {
            errno = 0;
            const int fd = ::open(x.name.constData(), x.flags, x.mode);
            qInfo("open %s 0%o: %d errno %d; its directory exists: %d", x.name.constData(), x.mode, fd, fd < 0 ? errno : 0, QFileInfo(QString::fromUtf8(x.name)).dir().exists());
            if (fd >= 0) { ::close(fd); ::unlink(x.name.constData()); }
        }
    }
    {
        QTemporaryFile t;
        qInfo("temporary file: %s, %s", t.open() ? "open" : qPrintable(t.errorString()), qPrintable(t.fileName()));
        CHECK("QTemporaryFile", t.isOpen() && t.write("x") == 1 && QFile::exists(t.fileName()));
        QSaveFile s(dir + "/saved.txt"_L1);
        CHECK("QSaveFile", s.open(QIODevice::WriteOnly) && s.write("saved") == 5 && s.commit() && QFileInfo(dir + "/saved.txt"_L1).size() == 5);
        QSaveFile s2(dir + "/saved.txt"_L1);
        CHECK("QSaveFile over a file", s2.open(QIODevice::WriteOnly) && s2.write("again!") == 6 && s2.commit() && QFileInfo(dir + "/saved.txt"_L1).size() == 6);
    }
    {
        QSettings s(dir + "/settings.ini"_L1, QSettings::IniFormat);
        s.setValue("group/key"_L1, 42);
        s.sync();
        CHECK("QSettings", s.status() == QSettings::NoError && QSettings(dir + "/settings.ini"_L1, QSettings::IniFormat).value("group/key"_L1).toInt() == 42);
    }
    QLockFile lock(dir + "/lock"_L1), second(dir + "/lock"_L1);
    CHECK("QLockFile", lock.tryLock() && !second.tryLock(100));
    lock.unlock();
    const bool removed = QDir(dir).removeRecursively() && !QDir(dir).exists();
    if (!removed) {
        for (const QFileInfo &left : QDir(dir).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)) {
            errno = 0;
            const QByteArray path = left.filePath().toUtf8();
            const int r = left.isDir() ? ::rmdir(path.constData()) : ::unlink(path.constData());
            qInfo("left: %s, %lld bytes, deleting it again gives %d, errno %d", path.constData(), left.size(), r, errno);
        }
        errno = 0;
        const int r = ::rmdir(dir.toUtf8().constData());
        qInfo("rmdir %s: %d, errno %d", qPrintable(dir), r, errno);
    }
    CHECK("removeRecursively", removed);
    for (const QStorageInfo &v : QStorageInfo::mountedVolumes())
        qInfo("volume %s '%s' %s: %lld of %lld bytes free%s", qPrintable(v.rootPath()), qPrintable(v.name()), v.fileSystemType().constData(), v.bytesFree(), v.bytesTotal(), v.isReadOnly() ? ", read only" : "");
    CHECK("QStorageInfo", QStorageInfo("C:/Data"_L1).bytesTotal() > 1000000 && QStorageInfo("Z:/sys/bin"_L1).isReadOnly());
}

static void loop()
{
    qInfo("event dispatcher %s", QAbstractEventDispatcher::instance()->metaObject()->className());
    QElapsedTimer clock;
    clock.start();
    int ticks = 0;
    QEventLoop l;
    QTimer timer;
    timer.setInterval(20);
    timer.setTimerType(Qt::PreciseTimer);
    QObject::connect(&timer, &QTimer::timeout, [&] { if (++ticks == 10) l.quit(); });
    timer.start();
    l.exec();
    qInfo("10 ticks of 20 ms: %lld ms", clock.elapsed());
    CHECK("QTimer", ticks == 10 && clock.elapsed() >= 195 && clock.elapsed() < 400);

    timer.stop();
    int order = 0, zero = 0, posted = 0;
    QTimer::singleShot(0, [&] { zero = ++order; });
    QMetaObject::invokeMethod(&l, [&] { posted = ++order; }, Qt::QueuedConnection);
    QTimer::singleShot(30, &l, &QEventLoop::quit);
    l.exec();
    CHECK("single shot and posted call", zero && posted);

    QThread thread;
    thread.setObjectName("worker"_L1);
    Worker w;
    w.moveToThread(&thread);
    int result = 0;
    QString threadName;
    QThread *slotThread = nullptr;
    QObject::connect(&w, &Worker::done, &l, [&](int r, const QString &n) { result = r; threadName = n; slotThread = QThread::currentThread(); l.quit(); });
    thread.start();
    clock.restart();
    QMetaObject::invokeMethod(&w, "work", Qt::QueuedConnection, Q_ARG(int, 21));
    QTimer::singleShot(3000, &l, &QEventLoop::quit);
    l.exec();
    qInfo("signal to a thread and back: %lld us", clock.nsecsElapsed() / 1000);
    CHECK("signals over threads", result == 42 && w.where == &thread && slotThread == QThread::currentThread() && threadName == "worker"_L1);
    clock.restart();
    int n = 0;
    QObject c;
    const auto con = QObject::connect(&w, &Worker::done, &c, [&] { if (++n < 1000) QMetaObject::invokeMethod(&w, "work", Qt::QueuedConnection, Q_ARG(int, n)); });
    QMetaObject::invokeMethod(&w, "work", Qt::QueuedConnection, Q_ARG(int, 0));
    while (n < 1000 && clock.elapsed() < 10000)
        QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents);
    qInfo("%d round trips between two event loops: %lld us each", n, clock.nsecsElapsed() / 1000 / qMax(1, n));
    QObject::disconnect(con);
    CHECK("1000 round trips", n == 1000);
    thread.quit();
    CHECK("thread ends", thread.wait(3000) && thread.isFinished());

    clock.restart();
    {
        QMutex m;
        QMutexLocker a(&m);
        CHECK("QMutex time-out", !m.tryLock(50) && clock.elapsed() >= 49);
    }
    qInfo("ideal thread count %d", QThread::idealThreadCount());
    std::atomic<int> sum = 0;
    QThreadPool pool;
    for (int i = 1; i <= 100; ++i)
        pool.start([&sum, i] { sum += i; });
    CHECK("QThreadPool", pool.waitForDone(5000) && sum == 5050);
    static QThreadStorage<QString> store;
    store.setLocalData("main"_L1);
    QString inThread;
    QScopedPointer<QThread> t(QThread::create([&] { inThread = store.hasLocalData() ? "shared"_L1 : "empty"_L1; }));
    t->start();
    CHECK("QThreadStorage", t->wait(3000) && inThread == "empty"_L1 && store.localData() == "main"_L1);
    {
        QScopedPointer<QThread> hi(QThread::create([] {}));
        hi->start(QThread::HighPriority);
        CHECK("thread with a priority", hi->wait(3000));
    }

    // a socket notifier (on a pipe) wakes the loop, and only when there is data
    int fds[2];
    if (pipe(fds) == 0) {
        QSocketNotifier sn(fds[0], QSocketNotifier::Read);
        int hits = 0;
        char c = 0;
        QObject::connect(&sn, &QSocketNotifier::activated, &l, [&] { ++hits; if (::read(fds[0], &c, 1) == 1) l.quit(); });
        QScopedPointer<QThread> writer(QThread::create([&] { QThread::msleep(100); (void)!::write(fds[1], "y", 1); }));
        clock.restart();
        writer->start();
        QTimer::singleShot(3000, &l, &QEventLoop::quit);
        l.exec();
        qInfo("socket notifier after %lld ms, %d activations", clock.elapsed(), hits);
        CHECK("QSocketNotifier", hits == 1 && c == 'y' && clock.elapsed() < 400);
        writer->wait();
        sn.setEnabled(false);
        ::close(fds[0]);
        ::close(fds[1]);
    }

    // idle: the loop must sleep, not spin
    clock.restart();
    int wakes = 0;
    QTimer::singleShot(500, &l, &QEventLoop::quit);
    QObject::connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake, &l, [&] { ++wakes; });
    l.exec();
    qInfo("idle for %lld ms: %d wake-ups", clock.elapsed(), wakes);
    CHECK("idle loop sleeps", wakes < 10);
}

int main(int argc, char **argv)
{
    qInstallMessageHandler(trace);
    QElapsedTimer up;
    up.start();
    QCoreApplication app(argc, argv);
    qInfo("Qt %s, built with %s; QCoreApplication after %lld us", qVersion(), QT_VERSION_STR, up.nsecsElapsed() / 1000);
    strings();
    files();
    loop();
    QTimer::singleShot(10, &app, [] { QCoreApplication::exit(7); });
    CHECK("exit code of exec()", app.exec() == 7);
    qInfo("done, %d failures", fails);
    return fails;
}

#include "qtcoretest.moc"
