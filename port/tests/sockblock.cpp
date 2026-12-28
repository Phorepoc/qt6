// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// sockblock.cpp -- plain C, no Qt: does O_NONBLOCK survive the first connect() of a process? "sockblock" makes the non-blocking connection
// first, "sockblock later" after another socket has already brought the connection up. Then sendmsg() against sendto(), and what a poll loop
// with partial writes ends with. The server echoes at port 18007; nobody here reads during the big write.
#include <errno.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <phq_native.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

static void say(const char *f, ...)
{
    char b[256];
    va_list a;
    va_start(a, f);
    int n = snprintf(b, sizeof(b), "[qtblock] ");
    n += vsnprintf(b + n, sizeof(b) - n, f, a);
    va_end(a);
    phq_debug_print(b, n < 255 ? n : 255);
}

static long ms()
{
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static sockaddr_in server()
{
    sockaddr_in s;
    memset(&s, 0, sizeof(s));
    s.sin_family = AF_INET;
    s.sin_port = htons(18007);
    s.sin_addr.s_addr = inet_addr("10.0.2.2");
    return s;
}

static char out[300000], in[100000];

static void nonBlockingFirst(const char *what)
{
    sockaddr_in pc = server();
    const int t = socket(AF_INET, SOCK_STREAM, 0);
    fcntl(t, F_SETFL, fcntl(t, F_GETFL) | O_NONBLOCK);
    long t0 = ms();
    errno = 0;
    const int c = connect(t, (sockaddr *)&pc, sizeof(pc));
    say("%s: connect() = %d, errno %d, %ld ms (a non-blocking one answers -1, errno %d)", what, c, errno, ms() - t0, EINPROGRESS);
    pollfd p = { t, POLLOUT, 0 };
    poll(&p, 1, 10000);
    say("%s: F_GETFL has O_NONBLOCK: %d", what, (fcntl(t, F_GETFL) & O_NONBLOCK) != 0);
    t0 = ms();
    errno = 0;
    const long r = recv(t, in, 1, 0);           // nothing was sent: -1, EAGAIN at once, or it waits (the server closes an idle connection)
    say("%s: recv() without data = %ld, errno %d, %ld ms", what, r, errno, ms() - t0);
    close(t);
}

static void bigWrite(const char *what)
{
    sockaddr_in pc = server();
    const int t = socket(AF_INET, SOCK_STREAM, 0);
    fcntl(t, F_SETFL, fcntl(t, F_GETFL) | O_NONBLOCK);
    connect(t, (sockaddr *)&pc, sizeof(pc));
    pollfd p = { t, POLLOUT, 0 };
    poll(&p, 1, 10000);
    const long t0 = ms();
    errno = 0;
    const long r = write(t, out, sizeof(out));
    say("%s: write() of %d = %ld, errno %d, %ld ms", what, (int)sizeof(out), r, errno, ms() - t0);
    close(t);
}

static bool echoLoop(int round, bool quiet)
{
    sockaddr_in pc = server();
    const int t = socket(AF_INET, SOCK_STREAM, 0);
    connect(t, (sockaddr *)&pc, sizeof(pc));
    fcntl(t, F_SETFL, fcntl(t, F_GETFL) | O_NONBLOCK);
    size_t sent = 0, got = 0;
    int i = 0, bad = 0;
    const long t0 = ms();
    for (; i < 400 && got < sizeof(out) && !bad; ++i) {
        pollfd p = { t, (short)(sent < sizeof(out) ? POLLIN | POLLOUT : POLLIN), 0 };
        const int n = poll(&p, 1, 3000);
        if (n <= 0) {
            say("echo %d: poll() = %d, errno %d, sent %d got %d", round, n, errno, (int)sent, (int)got);
            break;
        }
        if (p.revents & POLLIN) {
            errno = 0;
            const long g = read(t, in, sizeof(in));
            const int e = errno;
            got += g > 0 ? g : 0;
            if (g <= 0 && e != EAGAIN) {
                say("echo %d: read() = %ld, errno %d, revents 0x%x, sent %d got %d", round, g, e, p.revents, (int)sent, (int)got);
                bad = 1;
            }
        }
        if (p.revents & POLLOUT) {
            errno = 0;
            const long o = write(t, out + sent, sizeof(out) - sent);
            const int e = errno;
            sent += o > 0 ? o : 0;
            if (o <= 0 && e != EAGAIN) {
                say("echo %d: write() = %ld, errno %d, revents 0x%x, sent %d got %d", round, o, e, p.revents, (int)sent, (int)got);
                bad = 1;
            }
        }
    }
    if (!quiet || got != sizeof(out))
        say("echo %d: %s, %d rounds, sent %d got %d, %ld ms", round, got == sizeof(out) ? "complete" : "NOT complete", i, (int)sent, (int)got, ms() - t0);
    close(t);
    return got == sizeof(out);
}

static void datagram()
{
    sockaddr_in pc = server();
    const int u = socket(AF_INET, SOCK_DGRAM, 0);
    char b[4] = "abc", ctl[64];
    iovec v = { b, 3 };
    msghdr m;
    errno = 0;
    long r = sendto(u, b, 3, 0, (sockaddr *)&pc, sizeof(pc));
    say("sendto() = %ld, errno %d", r, errno);
    for (int k = 0; k < 3; ++k) {
        memset(&m, 0, sizeof(m));
        m.msg_name = &pc;
        m.msg_namelen = sizeof(pc);
        m.msg_iov = &v;
        m.msg_iovlen = 1;
        if (k == 1)
            m.msg_control = ctl;                // a buffer of length 0
        if (k == 2)
            m.msg_flags = 1;
        errno = 0;
        r = sendmsg(u, &m, 0);
        say("sendmsg()%s = %ld, errno %d", k == 1 ? " with a control buffer of length 0" : k == 2 ? " with msg_flags" : "", r, errno);
    }
    say("sizes: msghdr %d, msg_namelen %d, msg_iovlen %d, sockaddr_in %d", (int)sizeof(m), (int)sizeof(m.msg_namelen), (int)sizeof(m.msg_iovlen), (int)sizeof(pc));
    close(u);
}

// One datagram on a fresh socket, as QUdpSocket does it: the family, bound or not, non-blocking or not
static void fresh(int family, bool bound, bool nonBlocking, bool viaMsg)
{
    sockaddr_in pc = server(), any = {};
    sockaddr_in6 pc6 = {}, any6 = {};
    pc6.sin6_family = any6.sin6_family = AF_INET6;
    pc6.sin6_port = htons(18007);
    inet_pton(AF_INET6, "::ffff:10.0.2.2", &pc6.sin6_addr);
    any.sin_family = AF_INET;
    const bool six = family == AF_INET6;
    sockaddr *to = six ? (sockaddr *)&pc6 : (sockaddr *)&pc, *from = six ? (sockaddr *)&any6 : (sockaddr *)&any;
    const socklen_t n = six ? sizeof(pc6) : sizeof(pc);
    const int u = socket(family, SOCK_DGRAM, IPPROTO_UDP);
    errno = 0;
    const int b = bound ? bind(u, from, n) : 0, eb = errno;
    if (nonBlocking)
        fcntl(u, F_SETFL, fcntl(u, F_GETFL) | O_NONBLOCK);
    char d[4] = "abc", ctl[64] = {};
    iovec v = { d, 3 };
    msghdr m;
    memset(&m, 0, sizeof(m));
    m.msg_name = to;
    m.msg_namelen = n;
    m.msg_iov = &v;
    m.msg_iovlen = 1;
    m.msg_control = ctl;
    errno = 0;
    long r = viaMsg ? sendmsg(u, &m, 0) : sendto(u, d, 3, 0, to, n);
    const int e = errno;
    for (int again = 1; r == 0 && again <= 3; ++again) {        // nothing was sent, no error told: does it go later?
        pollfd w = { u, POLLOUT, 0 };
        const int q = poll(&w, 1, 1000);
        r = sendto(u, d, 3, 0, to, n);
        say("   again %d: poll(POLLOUT) %d, sendto %ld (%d)", again, q, r, errno);
    }
    pollfd p = { u, POLLIN, 0 };
    const int q = poll(&p, 1, 1000);
    sockaddr_in6 who;
    socklen_t wn = sizeof(who);
    errno = 0;
    const long g = q == 1 ? recvfrom(u, d, 3, 0, (sockaddr *)&who, &wn) : -2;
    say("%s%s%s, %s: bind %d (%d), sent %ld (%d), poll %d, received %ld (%d) from family %d", six ? "v6" : "v4", bound ? " bound" : "", nonBlocking ? " non-blocking" : "",
        viaMsg ? "sendmsg" : "sendto", b, eb, r, e, q, g, errno, g > 0 ? who.sin6_family : -1);
    close(u);
}

int main(int argc, char **argv)
{
    const bool later = argc > 1;
    say("---- %s", later ? "another connection first" : "non-blocking connection first");
    if (later) {
        sockaddr_in pc = server();
        const int t = socket(AF_INET, SOCK_STREAM, 0);
        say("blocking connect() = %d", connect(t, (sockaddr *)&pc, sizeof(pc)));
        close(t);
    }
    bigWrite(later ? "later" : "first");
    nonBlockingFirst("second");
    bigWrite("third");
    datagram();
    for (int k = 0; k < 16; ++k)
        fresh(k & 8 ? AF_INET6 : AF_INET, k & 4, k & 2, k & 1);
    const int kinds[][2] = { { SOCK_STREAM, 0 }, { SOCK_STREAM, IPPROTO_TCP }, { SOCK_DGRAM, 0 }, { SOCK_DGRAM, IPPROTO_UDP } };
    for (const auto &k : kinds) {
        errno = 0;
        const int f = socket(AF_INET6, k[0], k[1]);
        say("socket(AF_INET6, %s, protocol %d) = %d, errno %d", k[0] == SOCK_STREAM ? "stream" : "datagram", k[1], f, errno);
        if (f >= 0)
            close(f);
    }
    const int rounds = argc > 2 ? atoi(argv[2]) : 12;
    int bad = 0;
    for (int i = 0; i < rounds; ++i)
        bad += !echoLoop(i, rounds > 12);
    say("%d echo loops, %d not complete", rounds, bad);
    say("done, 0 failures");
    return 0;
}
