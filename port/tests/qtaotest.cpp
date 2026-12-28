// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtaotest.cpp -- a native active object and a Qt event loop in one thread; and the costs of the runtime's basic operations.
#include <QtCore>
#include <phq_native.h>

using namespace Qt::StringLiterals;
extern "C" void *native_ticker_start(void (*fn)(void *, int), void *arg);
extern "C" void native_ticker_stop(void *t);
extern "C" void native_modal_wait(int ms);

static int fails;
static void trace(QtMsgType, const QMessageLogContext &, const QString &text)
{
    const QByteArray b = "[qtcore] " + text.toUtf8();
    phq_debug_print(b.constData(), int(b.size()));
}
#define CHECK(name, cond) do { const bool ok_ = (cond); if (!ok_) ++fails; qInfo("%s %s", ok_ ? "ok  " : "FAIL", name); } while (0)

static thread_local int counter;
__attribute__((noinline)) static int bump() { return ++counter; }

class Emitter : public QObject
{
    Q_OBJECT
signals:
    void hit(int n);
};

int main(int argc, char **argv)
{
    qInstallMessageHandler(trace);
    QCoreApplication app(argc, argv);
    QEventLoop l;
    struct Seen { int native = 0; int last = 0; QEventLoop *l; } seen;
    seen.l = &l;
    int qt = 0;
    QTimer t;
    QObject::connect(&t, &QTimer::timeout, [&] { ++qt; });
    t.start(20);
    void *ticker = native_ticker_start([](void *p, int n) {
        Seen *s = static_cast<Seen *>(p);
        ++s->native;
        s->last = n;
        if (n == 5)
            s->l->quit();
    }, &seen);
    QElapsedTimer c;
    c.start();
    QTimer::singleShot(3000, &l, &QEventLoop::quit);
    l.exec();
    qint64 took = c.elapsed();              // (once: writing a line to a serial port takes its time too)
    qInfo("native timer 5 x 50 ms: %d runs in %lld ms; Qt timer of 20 ms meanwhile: %d", seen.native, took, qt);
    CHECK("native active object in the Qt loop", ticker && seen.native == 5 && took < 600 && qt >= 8);
    native_ticker_stop(ticker);

    // native code that starts the scheduler again (a dialog that waits): events, timers and signals from threads go on in it
    bool posted = false, queued = false;
    QTimer::singleShot(0, &app, [&] { posted = true; });
    QScopedPointer<QThread> other(QThread::create([&] { QMetaObject::invokeMethod(&app, [&] { queued = true; }, Qt::QueuedConnection); }));
    other->start();
    qt = 0;                                 // the start of a thread is not a part of the wait: 130 to 170 ms in the emulator
    c.restart();
    native_modal_wait(200);
    const qint64 waited = c.nsecsElapsed() / 1000;
    const int during = qt;
    QTimer::singleShot(100, &l, &QEventLoop::quit);
    l.exec();
    // the timer keeps to its raster of 20 ms: the time that passed gives the number of ticks, one more or less for the borders. The wait itself is
    // longer than 200 ms: the system's timer rounds up, and a busy PC adds to it
    const auto fits = [](int ticks, qint64 us) { return ticks >= us / 20000 - 2 && ticks <= us / 20000 + 1; };
    qInfo("native modal wait: %d Qt ticks in its %.1f ms, %d in 100 ms after it", during, waited / 1000.0, qt - during);
    CHECK("Qt timers in a native modal wait", during >= 8 && fits(during, waited));
    CHECK("events and signals of other threads in it", posted && queued);
    CHECK("Qt goes on after a native modal wait", qt - during >= 3);
    int wrong = 0, least = 99, most = 0;
    qint64 shortest = 1000000, longest = 0;
    for (int i = 0; i < 20; ++i) {
        QTimer::singleShot(7 * i % 20, &l, &QEventLoop::quit);     // begin at another place of the raster
        l.exec();
        qt = 0;
        c.restart();
        native_modal_wait(200);
        const qint64 us = c.nsecsElapsed() / 1000;
        least = qMin(least, qt);
        most = qMax(most, qt);
        shortest = qMin(shortest, us);
        longest = qMax(longest, us);
        if (!fits(qt, us)) {
            ++wrong;
            qInfo("wait %d: %d ticks in %.1f ms", i, qt, us / 1000.0);
        }
    }
    qInfo("20 native modal waits of 200 ms took %.1f to %.1f ms, with %d to %d ticks", shortest / 1000.0, longest / 1000.0, least, most);
    CHECK("as many ticks as the time that passed, 20 times", wrong == 0);
    // the same from an event handler, as a button would do it; and quit() in the native loop ends the loop around it
    qt = 0;
    QTimer::singleShot(0, &l, [&] { native_modal_wait(200); });
    QTimer::singleShot(100, &l, &QEventLoop::quit);
    c.restart();
    l.exec();
    took = c.elapsed();
    qInfo("modal wait in a handler: %d Qt ticks, loop ended after %lld ms", qt, took);
    CHECK("native modal wait in a handler of Qt", qt >= 8 && took >= 195 && took < 260);

    // a thread that has a loop only for native objects and signals
    c.restart();
    int n = 0;
    for (int i = 0; i < 1000000; ++i)
        n = bump();
    void *block = nullptr;
    void *volatile *sink = &block;
    qInfo("thread_local access: %lld ns each (%d)", c.nsecsElapsed() / 1000000, n);
    c.restart();
    for (int i = 0; i < 1000000; ++i)
        *sink = malloc(64), free(*sink);
    qInfo("malloc + free of 64 bytes: %lld ns", c.nsecsElapsed() / 1000000);
    static QMutex m;
    c.restart();
    for (int i = 0; i < 1000000; ++i) {
        m.lock();
        m.unlock();
    }
    qInfo("QMutex lock + unlock: %lld ns", c.nsecsElapsed() / 1000000);
    c.restart();
    for (int i = 0; i < 100; ++i) {
        QScopedPointer<QThread> th(QThread::create([] {}));
        th->start();
        th->wait();
    }
    qInfo("QThread start + wait: %lld us", c.nsecsElapsed() / 100000);
    Emitter a;
    int hits = 0;
    QObject::connect(&a, &Emitter::hit, [&] { ++hits; });
    c.restart();
    for (int i = 0; i < 100000; ++i)
        emit a.hit(i);
    qInfo("signal to a lambda: %lld ns (%d)", c.nsecsElapsed() / 100000, hits);
    qInfo("done, %d failures", fails);
    return fails;
}

#include "qtaotest.moc"
