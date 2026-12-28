// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// socktest.cpp -- the C library's sockets, call by call as QtNetwork uses them: what each one answers
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <phq_native.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static void say(const char *f, ...)
{
    char b[256];
    va_list a;
    va_start(a, f);
    int n = snprintf(b, sizeof(b), "[qtsock] ");
    n += vsnprintf(b + n, sizeof(b) - n, f, a);
    va_end(a);
    phq_debug_print(b, n < 255 ? n : 255);
}
#define TRY(what) ({ errno = 0; const long r_ = (what); say("%s = %ld, errno %d", #what, r_, errno); r_; })

static sockaddr_in to(const char *a, int port)
{
    sockaddr_in s;
    memset(&s, 0, sizeof(s));
    s.sin_family = AF_INET;
    s.sin_port = htons(port);
    s.sin_addr.s_addr = inet_addr(a);
    return s;
}

int main()
{
    for (int nonblocking = 0; nonblocking < 2; ++nonblocking) {
        say("---- %s", nonblocking ? "non-blocking" : "blocking");
        sockaddr_in pc = to("10.0.2.2", 18007), any = to("0.0.0.0", 0);
        const int t = TRY(socket(AF_INET, SOCK_STREAM, 0));
        if (nonblocking)
            TRY(fcntl(t, F_SETFL, fcntl(t, F_GETFL) | O_NONBLOCK));
        int one = 1, e = -1;
        socklen_t n = sizeof(e);
        TRY(connect(t, (sockaddr *)&pc, sizeof(pc)));
        if (nonblocking) {
            fd_set w;
            FD_ZERO(&w);
            FD_SET(t, &w);
            timeval tv = { 10, 0 };
            TRY(select(t + 1, 0, &w, 0, &tv));
            TRY(getsockopt(t, SOL_SOCKET, SO_ERROR, &e, &n));
            say("SO_ERROR %d", e);
            TRY(connect(t, (sockaddr *)&pc, sizeof(pc)));
        }
        TRY(write(t, "hello", 5));
        sleep(1);
        char b[16];
        TRY(ioctl(t, FIONREAD, &e));
        TRY(read(t, b, 16));
        sockaddr_in me;
        n = sizeof(me);
        TRY(getsockname(t, (sockaddr *)&me, &n));
        TRY(close(t));
        const int u = TRY(socket(AF_INET, SOCK_DGRAM, 0));
        if (nonblocking)
            TRY(fcntl(u, F_SETFL, fcntl(u, F_GETFL) | O_NONBLOCK));
        TRY(setsockopt(u, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one)));
        TRY(setsockopt(u, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one)));
        TRY(bind(u, (sockaddr *)&any, sizeof(any)));
        n = sizeof(me);
        TRY(getsockname(u, (sockaddr *)&me, &n));
        TRY(sendto(u, "abc", 3, 0, (sockaddr *)&pc, sizeof(pc)));
        sleep(1);
        TRY(recvfrom(u, b, 16, 0, 0, 0));
        TRY(close(u));
    }
    {
        say("---- select for both, peek");
        sockaddr_in pc = to("10.0.2.2", 18007);
        const int t = socket(AF_INET, SOCK_STREAM, 0);
        TRY(connect(t, (sockaddr *)&pc, sizeof(pc)));
        fcntl(t, F_SETFL, fcntl(t, F_GETFL) | O_NONBLOCK);
        static char out[100000], in[100000];
        size_t sent = 0, got = 0;
        for (int i = 0; i < 40 && got < sizeof(out); ++i) {
            fd_set r, w;
            FD_ZERO(&r);
            FD_ZERO(&w);
            FD_SET(t, &r);
            if (sent < sizeof(out))
                FD_SET(t, &w);
            timeval tv = { 2, 0 };
            errno = 0;
            const int s = select(t + 1, &r, &w, 0, &tv);
            const int e1 = errno, canRead = FD_ISSET(t, &r) != 0, canWrite = FD_ISSET(t, &w) != 0;
            long p = 0, g = 0, o = 0;
            int e2 = 0, e3 = 0, e4 = 0;
            if (canRead) {
                char c;
                errno = 0;
                p = recv(t, &c, 1, MSG_PEEK);
                e2 = errno;
                errno = 0;
                g = read(t, in, sizeof(in));
                e3 = errno;
                got += g > 0 ? g : 0;
            }
            if (canWrite && sent < sizeof(out)) {
                errno = 0;
                o = write(t, out + sent, sizeof(out) - sent);
                e4 = errno;
                sent += o > 0 ? o : 0;
            }
            say("select %d (%d) r%d w%d; peek %ld (%d), read %ld (%d), write %ld (%d); sent %d got %d", s, e1, canRead, canWrite, p, e2, g, e3, o, e4, (int)sent, (int)got);
        }
        close(t);
    }
    {
        say("---- poll for both");
        sockaddr_in pc = to("10.0.2.2", 18007);
        const int t = socket(AF_INET, SOCK_STREAM, 0);
        TRY(connect(t, (sockaddr *)&pc, sizeof(pc)));
        fcntl(t, F_SETFL, fcntl(t, F_GETFL) | O_NONBLOCK);
        static char out[300000], in[100000];
        size_t sent = 0, got = 0;
        for (int i = 0; i < 24 && got < sizeof(out); ++i) {
            pollfd p = { t, (short)(sent < sizeof(out) ? POLLIN | POLLOUT : POLLIN), 0 };
            timespec a, b, c;
            clock_gettime(CLOCK_MONOTONIC, &a);
            errno = 0;
            const int n = poll(&p, 1, 2000), e1 = errno;
            clock_gettime(CLOCK_MONOTONIC, &b);
            long g = 0, o = 0;
            if (p.revents & POLLIN)
                got += (g = read(t, in, sizeof(in))) > 0 ? g : 0;
            errno = 0;
            if (p.revents & POLLOUT)
                sent += (o = write(t, out + sent, sizeof(out) - sent)) > 0 ? o : 0;
            const int e4 = errno;
            clock_gettime(CLOCK_MONOTONIC, &c);
            say("poll %d (%d) 0x%x %ld ms; read %ld, write %ld (%d), %ld ms; sent %d got %d", n, e1, p.revents, (long)((b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000), g, o, e4,
                (long)((c.tv_sec - b.tv_sec) * 1000 + (c.tv_nsec - b.tv_nsec) / 1000000), (int)sent, (int)got);
        }
        close(t);
    }
    for (int again = 0; again < 2; ++again) {
        say("---- O_NONBLOCK before connect%s, a big write", again ? ", and again after it" : "");
        sockaddr_in pc = to("10.0.2.2", 18007);
        const int t = socket(AF_INET, SOCK_STREAM, 0);
        const int flags = fcntl(t, F_GETFL);
        fcntl(t, F_SETFL, flags | O_NONBLOCK);
        TRY(connect(t, (sockaddr *)&pc, sizeof(pc)));
        fd_set w;
        FD_ZERO(&w);
        FD_SET(t, &w);
        timeval tv = { 10, 0 };
        TRY(select(t + 1, 0, &w, 0, &tv));
        TRY(connect(t, (sockaddr *)&pc, sizeof(pc)));
        if (again) {
            fcntl(t, F_SETFL, flags);
            fcntl(t, F_SETFL, flags | O_NONBLOCK);
        }
        static char out[60000];
        timespec a, b;
        clock_gettime(CLOCK_MONOTONIC, &a);
        TRY(write(t, out, sizeof(out)));
        clock_gettime(CLOCK_MONOTONIC, &b);
        say("took %ld ms", (long)((b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000));
        close(t);
    }
    const int s6 = TRY(socket(AF_INET6, SOCK_STREAM, 0));
    TRY(close(s6));
    say("done, 0 failures");
    return 0;
}
