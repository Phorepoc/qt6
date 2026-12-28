// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtnettest.cpp -- QtNetwork on the real system, against scripts/server.py (10.0.2.2 is the PC, seen from the virtual machine)
#include <QtCore>
#include <QtNetwork>
#include <sys/uio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <phq_native.h>

using namespace Qt::StringLiterals;

static QAtomicInt fails;
static void trace(QtMsgType, const QMessageLogContext &, const QString &text)
{
    const QByteArray b = "[qtnet] " + text.toUtf8();
    phq_debug_print(b.constData(), int(b.size()));
}
#define CHECK(name, cond) do { const bool ok_ = (cond); if (!ok_) ++fails; qInfo("%s %s", ok_ ? "ok  " : "FAIL", name); } while (0)

static const auto Server = "10.0.2.2"_L1;

static bool within(int ms, auto *of, auto signal)
{
    QEventLoop l;
    QObject::connect(of, signal, &l, &QEventLoop::quit);
    QTimer::singleShot(ms, &l, [&] { l.exit(1); });
    return l.exec() == 0;
}

static void sockets()
{
    QTcpSocket t;
    QElapsedTimer clock;
    clock.start();
    t.connectToHost(Server, 18007);
    const bool up = t.waitForConnected(20000);
    qInfo("connect: %d, %lld ms, %s; from %s", up, clock.elapsed(), qPrintable(t.errorString()), qPrintable(t.localAddress().toString()));
    CHECK("TCP connect", up);
    QByteArray sent(300000, Qt::Uninitialized), got;
    for (int i = 0; i < sent.size(); ++i)
        sent[i] = char(i * 13 >> 3);
    clock.restart();
    t.write(sent);
    int rounds = 0, writes = 0;
    qint64 last = clock.elapsed();
    qInfo("write() took %lld ms, %lld waiting", last, t.bytesToWrite());
    QObject::connect(&t, &QIODevice::bytesWritten, &t, [&](qint64 n) {
        if (++writes <= 6)
            qInfo("%lld written after %lld ms", n, clock.elapsed() - last);
        last = clock.elapsed();
    });
    while (got.size() < sent.size() && t.waitForReadyRead(5000)) {
        got += t.readAll();
        if (++rounds <= 4)
            qInfo("%lld ms: %lld read, %lld not yet written", clock.elapsed(), qint64(got.size()), t.bytesToWrite());
    }
    qInfo("echo of 300000 bytes: %lld ms, %d rounds, %lld read, %lld not yet written, %s", clock.elapsed(), rounds, qint64(got.size()), t.bytesToWrite(), qPrintable(t.errorString()));
    CHECK("TCP echo, waiting", got == sent);
    qInfo("%d writes", writes);
    t.disconnect(&t);
    got.clear();
    QObject::connect(&t, &QTcpSocket::readyRead, &t, [&] { got += t.readAll(); if (got.size() >= 5) emit t.aboutToClose(); });
    t.write("again");
    CHECK("TCP echo, signals", within(5000, &t, &QTcpSocket::aboutToClose) && got == "again");
    t.disconnectFromHost();
    CHECK("TCP close", t.state() == QAbstractSocket::UnconnectedState || t.waitForDisconnected(5000));

    QTcpSocket none;
    none.connectToHost(Server, 18009);
    CHECK("TCP refused", !none.waitForConnected(10000) && none.error() != QAbstractSocket::UnknownSocketError);
    qInfo("refused: %s", qPrintable(none.errorString()));

    QUdpSocket u;
    CHECK("UDP bind", u.bind(QHostAddress::AnyIPv4, 0));
    {   // the same datagram by the C library on Qt's socket
        sockaddr_in to = {};
        to.sin_family = AF_INET;
        to.sin_port = htons(18007);
        to.sin_addr.s_addr = inet_addr("10.0.2.2");
        char text[] = "direct";
        iovec v = { text, 6 };
        msghdr m = {};
        m.msg_name = &to;
        m.msg_namelen = sizeof(to);
        m.msg_iov = &v;
        m.msg_iovlen = 1;
        errno = 0;
        const long a = ::sendmsg(int(u.socketDescriptor()), &m, 0);
        const int ea = errno;
        errno = 0;
        const long b = ::sendto(int(u.socketDescriptor()), text, 6, 0, reinterpret_cast<sockaddr *>(&to), sizeof(to));
        qInfo("on Qt's socket: sendmsg %ld (%d), sendto %ld (%d)", a, ea, b, errno);
        QThread::msleep(300);
        char in[64];
        while (::recvfrom(int(u.socketDescriptor()), in, sizeof(in), 0, nullptr, nullptr) > 0) { }
    }
    qInfo("UDP: %s, port %d", qPrintable(u.errorString()), u.localPort());
    u.writeDatagram("datagram", QHostAddress(QString(Server)), 18007);
    const bool answer = within(5000, &u, &QUdpSocket::readyRead);
    const bool pending = u.hasPendingDatagrams();
    const qint64 size = u.pendingDatagramSize();
    const QNetworkDatagram d = u.receiveDatagram();
    qInfo("UDP: signal %d, pending %d of %lld, '%s' from %s port %d, %s", answer, pending, size, d.data().constData(), qPrintable(d.senderAddress().toString()), d.senderPort(), qPrintable(u.errorString()));
    CHECK("UDP echo", answer && d.data() == "margatad" && d.senderPort() == 18007);
    {
        QUdpSocket any;         // both families, as programs mostly write it
        const bool bound = any.bind(QHostAddress(QHostAddress::Any), 0);
        const qint64 sent = any.writeDatagram("to any", QHostAddress(u"10.0.2.2"_s), 18007);
        const bool answer = any.waitForReadyRead(3000);
        qInfo("UDP on Any: bind %d to %s port %d, sent %lld, answer %d, %s", bound, qPrintable(any.localAddress().toString()), any.localPort(), sent, answer, qPrintable(any.errorString()));
        CHECK("UDP on any address", bound && sent == 6 && answer);
        QUdpSocket free;        // no address at all: the first datagram finds one
        const qint64 first = free.writeDatagram("first", QHostAddress(u"10.0.2.2"_s), 18007);
        qInfo("UDP without an address: sent %lld, %s", first, qPrintable(free.errorString()));
        CHECK("UDP without bind()", first == 5 && free.waitForReadyRead(3000));
    }

    QTcpServer s;
    CHECK("listen on this device", s.listen(QHostAddress::LocalHost));
    QTcpSocket c;
    c.connectToHost(QHostAddress::LocalHost, s.serverPort());
    const bool in = s.waitForNewConnection(5000) && c.waitForConnected(5000);
    QTcpSocket *peer = in ? s.nextPendingConnection() : nullptr;
    CHECK("accept", peer);
    if (peer) {
        peer->write("local");
        CHECK("over the loopback", peer->waitForBytesWritten(2000) && c.waitForReadyRead(5000) && c.readAll() == "local");
    }
}

// The other side closes while this one still sends: an error, not the end of the program
static void closedPeer()
{
    for (const bool reset : { false, true }) {
        QTcpServer s;
        QTcpSocket c;
        const bool up = s.listen(QHostAddress::LocalHost) && (c.connectToHost(QHostAddress::LocalHost, s.serverPort()), s.waitForNewConnection(5000)) && c.waitForConnected(5000);
        QTcpSocket *peer = up ? s.nextPendingConnection() : nullptr;
        CHECK("connection to a peer that closes", peer);
        if (!peer)
            continue;
        const int fd = int(c.socketDescriptor());
        char text[] = "flag";
        iovec v = { text, 4 };
        msghdr m = {};
        m.msg_iov = &v;
        m.msg_iovlen = 1;
        errno = 0;
        const long whole = ::sendmsg(fd, &m, MSG_NOSIGNAL);
        const int error = errno;
        const bool arrived = peer->waitForReadyRead(5000) && peer->readAll() == "flag";
        qInfo("sendmsg() with MSG_NOSIGNAL: %ld, errno %d, arrived %d", whole, error, arrived);
        CHECK("sendmsg() with MSG_NOSIGNAL", whole == 4 && arrived);
        if (reset)
            peer->abort();
        else
            peer->close();
        long r = 0;
        int calls = 0;
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < 10000) {
            errno = 0;
            r = calls++ % 2 ? ::sendmsg(fd, &m, MSG_NOSIGNAL) : ::send(fd, text, 4, MSG_NOSIGNAL);
            if (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
                break;
            QThread::msleep(20);
        }
        qInfo("after %s: call %d gives %ld, errno %d, %lld ms", reset ? "abort()" : "close()", calls, r, errno, clock.elapsed());
        CHECK("an error from the closed connection", r < 0);
        const QByteArray block(65536, 'x');
        clock.restart();
        while (c.state() == QAbstractSocket::ConnectedState && clock.elapsed() < 10000) {
            c.write(block);
            c.waitForBytesWritten(200);
        }
        qInfo("QTcpSocket: state %d, %s, %lld ms", int(c.state()), qPrintable(c.errorString()), clock.elapsed());
        CHECK("QTcpSocket notices the closed connection", c.state() != QAbstractSocket::ConnectedState);
    }
}

static void names()
{
    for (const char *n : { "localhost", "example.com", "nothing.invalid" }) {
        QElapsedTimer clock;
        clock.start();
        const QHostInfo h = QHostInfo::fromName(QLatin1StringView(n));
        QStringList a;
        for (const QHostAddress &x : h.addresses())
            a += x.toString();
        qInfo("%s: %s (%s), %lld ms", n, qPrintable(a.join(u' ')), qPrintable(h.errorString()), clock.elapsed());
    }
    CHECK("look up a name that is there", !QHostInfo::fromName("example.com"_L1).addresses().isEmpty());
    CHECK("look up a name that is not", QHostInfo::fromName("nothing.invalid"_L1).error() == QHostInfo::HostNotFound);
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces()) {
        QStringList a;
        for (const QNetworkAddressEntry &e : i.addressEntries())
            a += e.ip().toString() + u'/' + QString::number(e.prefixLength());
        qInfo("interface %d %s: %s, flags 0x%x", i.index(), qPrintable(i.name()), qPrintable(a.join(u' ')), i.flags().toInt());
    }
    CHECK("interfaces", !QNetworkInterface::allAddresses().isEmpty());
}

struct Answer { int status = 0; QByteArray body; QNetworkReply::NetworkError error = QNetworkReply::NoError; QString text; QList<QSslError> ssl; QByteArray sum; qint64 ms = 0; };

static Answer ask(QNetworkAccessManager &m, const QNetworkRequest &q, const QByteArray &post = {})
{
    QElapsedTimer clock;
    clock.start();
    Answer a;
    QNetworkReply *r = post.isNull() ? m.get(q) : m.post(q, post);
    QObject::connect(r, &QNetworkReply::sslErrors, r, [&](const QList<QSslError> &e) { a.ssl = e; });
    if (!r->isFinished() && !within(60000, r, &QNetworkReply::finished))
        r->abort();
    a.status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    a.body = r->readAll();
    a.error = r->error();
    a.text = r->errorString();
    a.sum = r->rawHeader("X-Sum");
    a.ms = clock.elapsed();
    r->deleteLater();
    return a;
}

static void http(const QString &base, const QSslConfiguration &ssl)
{
    QNetworkAccessManager m;
    auto to = [&](const char *path) {
        QNetworkRequest q(QUrl(base + QLatin1StringView(path)));
        q.setSslConfiguration(ssl);
        return q;
    };
    const QByteArray kind = QUrl(base).scheme().toUtf8() + ": ";
    Answer a = ask(m, to("/hello1"));
    qInfo("%s%d, %d %s, %lld ms", kind.constData(), a.status, a.error, qPrintable(a.text), a.ms);
    CHECK((kind + "get").constData(), a.status == 200 && a.body == "hello 1");
    a = ask(m, to("/hello2"));
    qInfo("%ssecond get, same connection: %lld ms", kind.constData(), a.ms);
    CHECK((kind + "second get").constData(), a.body == "hello 2");
    a = ask(m, to("/big"));
    qInfo("%s4 MiB: %lld ms", kind.constData(), a.ms);
    CHECK((kind + "4 MiB").constData(), a.body.size() == 4 << 20 && QCryptographicHash::hash(a.body, QCryptographicHash::Sha256).toHex() == a.sum);
    CHECK((kind + "chunks").constData(), ask(m, to("/chunked")).body.startsWith("0,0,0,"));
    CHECK((kind + "redirect").constData(), ask(m, to("/redirect")).body == "hello ");
    CHECK((kind + "404").constData(), ask(m, to("/none")).error == QNetworkReply::ContentNotFoundError);
    const QByteArray body(100000, 'q');
    CHECK((kind + "post").constData(), ask(m, to("/post"), body).body == QCryptographicHash::hash(body, QCryptographicHash::Sha256).toHex());
}

static void tls()
{
    qInfo("TLS: supported %d, %s, back end %s of %s", QSslSocket::supportsSsl(), qPrintable(QSslSocket::sslLibraryVersionString()),
          qPrintable(QSslSocket::activeBackend()), qPrintable(QSslSocket::availableBackends().join(u' ')));
    CHECK("TLS there", QSslSocket::supportsSsl());
    if (!QSslSocket::supportsSsl())
        return;
    QElapsedTimer clock;
    clock.start();
    const QList<QSslCertificate> system = QSslConfiguration::systemCaCertificates();
    qInfo("authorities of the system: %lld, %lld ms", qint64(system.size()), clock.elapsed());
    CHECK("authorities of the system", system.size() > 50 && std::none_of(system.begin(), system.end(), [](const QSslCertificate &c) { return c.isNull(); }));

    const QString s = "https://"_L1 + Server + ":18443"_L1;
    {
        QNetworkAccessManager m;
        const Answer a = ask(m, QNetworkRequest(QUrl(s + "/hello"_L1)));
        qInfo("server of an unknown authority: %s; %s", qPrintable(a.text), a.ssl.isEmpty() ? "-" : qPrintable(a.ssl.first().errorString()));
        CHECK("an unknown authority is refused", a.error == QNetworkReply::SslHandshakeFailedError && a.body.isEmpty() && !a.ssl.isEmpty());
    }
    QSslConfiguration c = QSslConfiguration::defaultConfiguration();
    const QList<QSslCertificate> own = QSslCertificate::fromPath("C:/net/ca.crt"_L1);
    CHECK("read a certificate", own.size() == 1 && own.first().subjectInfo(QSslCertificate::CommonName).contains("Qt port test authority"_L1));
    c.addCaCertificates(own);
    http(s, c);
    {
        QNetworkAccessManager m;
        QNetworkRequest q(QUrl(s + "/hello"_L1));
        q.setSslConfiguration(c);
        q.setPeerVerifyName("other.test"_L1);
        CHECK("a wrong name is refused", ask(m, q).error == QNetworkReply::SslHandshakeFailedError);
    }
    for (QSsl::SslProtocol p : { QSsl::TlsV1_2, QSsl::TlsV1_3 }) {
        QSslSocket t;
        c.setProtocol(p);
        t.setSslConfiguration(c);
        t.connectToHostEncrypted(Server, 18443);
        const bool ok = t.waitForEncrypted(20000);
        qInfo("%s: %s %s", p == QSsl::TlsV1_2 ? "TLS 1.2" : "TLS 1.3", qPrintable(t.sessionCipher().name()), qPrintable(t.errorString()));
        CHECK("QSslSocket", ok && t.sessionProtocol() == p);
    }

    // Four threads with connections of their own, while this one reads certificates
    c.setProtocol(QSsl::SecureProtocols);
    QAtomicInt good, bad;
    QList<QThread *> threads;
    clock.restart();
    for (int i = 0; i < 4; ++i) {
        threads += QThread::create([&, i] {
            for (int n = 0; n < 12; ++n) {
                QNetworkAccessManager m;
                QNetworkRequest q(QUrl(s + "/hello"_L1 + QString::number(i * 100 + n)));
                if (n % 4 != 3)
                    q.setSslConfiguration(c);       // (every fourth without the authority, to leave errors behind)
                const Answer a = ask(m, q);
                const bool ok = n % 4 != 3 ? a.body == "hello " + QByteArray::number(i * 100 + n) : a.error == QNetworkReply::SslHandshakeFailedError;
                if (!ok)
                    qInfo("thread %d, request %d: %s", i, n, qPrintable(a.text));
                ++(ok ? good : bad);
            }
        });
        threads.last()->start();
    }
    int read = 0;
    while (std::any_of(threads.begin(), threads.end(), [](QThread *t) { return !t->isFinished(); })) {
        read += int(QSslCertificate::fromPath("C:/net/ca.crt"_L1).size());
        QThread::msleep(5);
    }
    for (QThread *t : threads) {
        t->wait();
        delete t;
    }
    qInfo("four threads: %d good, %d bad, %lld ms; meanwhile %d certificates read", good.loadRelaxed(), bad.loadRelaxed(), clock.elapsed(), read);
    CHECK("TLS in four threads", good.loadRelaxed() == 48);
}

int main(int argc, char **argv)
{
    qInstallMessageHandler(trace);
    QCoreApplication app(argc, argv);
    qInfo("library paths %s", qPrintable(app.libraryPaths().join(u' ')));
    closedPeer();
    if (app.arguments().contains(u"-loopback"_s)) {
        qInfo("done, %d failures", fails.loadRelaxed());
        return fails.loadRelaxed();
    }
    sockets();
    names();
    http("http://"_L1 + Server + ":18080"_L1, {});
    tls();
    qInfo("done, %d failures", fails.loadRelaxed());
    return fails.loadRelaxed();
}
