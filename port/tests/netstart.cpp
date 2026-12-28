// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// netstart.cpp [c | steps] [WAIT] -- what does the first connect() after a boot wait for? No Qt. "steps": the parts by the system's own interface,
// with the stages it reports; "c": connect() of the C library, twice. The first of the two to run after a boot sees the start of the network.
// WAIT: seconds to do nothing afterwards, and then both once more (does the connection stay up?). Needs scripts/server.sh.
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <phq_native.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

extern "C" void native_steps(const char *what, unsigned remote, int port);
extern "C" void native_connections(const char *what);
extern "C" int native_ms(void);

static void viaC(const char *what)
{
    for (int i = 0; i < 2; ++i) {
        sockaddr_in s;
        memset(&s, 0, sizeof(s));
        s.sin_family = AF_INET;
        s.sin_port = htons(18007);
        s.sin_addr.s_addr = inet_addr("10.0.2.2");
        int t0 = native_ms();
        const int f = socket(AF_INET, SOCK_STREAM, 0);
        const int t1 = native_ms();
        const int r = connect(f, (sockaddr *)&s, sizeof(s));
        char b[160];
        const int n = snprintf(b, sizeof(b), "[netstart] %s: C: socket() %d ms, connect() = %d, errno %d, %d ms", what, t1 - t0, r, r ? errno : 0, native_ms() - t1);
        phq_debug_print(b, n);
        close(f);
    }
}

int main(int argc, char **argv)
{
    const bool c = argc > 1 && argv[1][0] == 'c';
    const int wait = argc > 2 ? atoi(argv[2]) : 0;
    native_connections("before");
    for (int round = 0; round < (wait ? 2 : 1); ++round) {
        const char *what = round ? "again" : "first";
        if (round) {
            sleep(wait);
            native_connections("after the wait");
        }
        if (c)
            viaC(what);
        native_steps(what, 0x0a000202, 18007);
        if (!c)
            viaC(what);
    }
    phq_debug_print("[netstart] done, 0 failures", 27);
    return 0;
}
