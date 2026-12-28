// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// phq_socket.cxx -- POSIX calls of the network that the C library has with gaps, so that programs can use them as elsewhere:
//   getaddrinfo   the library's cuts IPv6 addresses; this one asks the resolver of the TCP/IP stack
//   sendmsg       the library's ignores ancillary data (hop limit, source address) without a word: refused here with EOPNOTSUPP; the
//                 system knows no MSG_NOSIGNAL (and sends no signal)
//   recvmsg       the library's tells no sender; here one buffer, the sender, and no ancillary data
//   uname         the library's fails when the device has no host name
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <phq_native.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/utsname.h>
#include <unistd.h>

namespace {
struct Answer {
    addrinfo *first = nullptr, *last = nullptr;
    const addrinfo *hints = nullptr;
    unsigned short port = 0;            // in network order
    int error = 0;
};

// a node and its address in one block
void add(void *arg, const phq_net_address *a)
{
    Answer &to = *static_cast<Answer *>(arg);
    const int family = a->family == 6 ? AF_INET6 : AF_INET;
    if (to.hints && to.hints->ai_family != PF_UNSPEC && to.hints->ai_family != family)
        return;
    const socklen_t length = family == AF_INET6 ? sizeof(sockaddr_in6) : sizeof(sockaddr_in);
    for (const addrinfo *n = to.first; n; n = n->ai_next) {
        if (n->ai_family != family)
            continue;
        const void *known = family == AF_INET6 ? static_cast<const void *>(&reinterpret_cast<sockaddr_in6 *>(n->ai_addr)->sin6_addr)
                                               : static_cast<const void *>(&reinterpret_cast<sockaddr_in *>(n->ai_addr)->sin_addr);
        if (memcmp(known, a->bytes, a->family == 6 ? 16 : 4) == 0)
            return;
    }
    addrinfo *n = static_cast<addrinfo *>(calloc(1, sizeof(addrinfo) + sizeof(sockaddr_in6)));
    if (!n) {
        to.error = EAI_MEMORY;
        return;
    }
    n->ai_family = family;
    n->ai_socktype = to.hints ? to.hints->ai_socktype : 0;
    n->ai_protocol = to.hints ? to.hints->ai_protocol : 0;
    n->ai_addrlen = length;
    n->ai_addr = reinterpret_cast<sockaddr *>(n + 1);
    if (family == AF_INET6) {
        sockaddr_in6 *s = reinterpret_cast<sockaddr_in6 *>(n->ai_addr);
        s->sin6_family = AF_INET6;
        s->sin6_port = to.port;
        memcpy(&s->sin6_addr, a->bytes, 16);
    } else {
        sockaddr_in *s = reinterpret_cast<sockaddr_in *>(n->ai_addr);
        s->sin_family = AF_INET;
        s->sin_port = to.port;
        memcpy(&s->sin_addr, a->bytes, 4);
    }
    (to.last ? to.last->ai_next : to.first) = n;
    to.last = n;
}
}

extern "C" void freeaddrinfo(addrinfo *list)
{
    while (list) {
        addrinfo *next = list->ai_next;
        free(list);
        list = next;
    }
}

extern "C" int getaddrinfo(const char *node, const char *service, const addrinfo *hints, addrinfo **result)
{
    if (!node && !service)
        return EAI_NONAME;
    if (hints && (hints->ai_flags & AI_CANONNAME))
        return EAI_BADFLAGS;            // the resolver's answer has no such name here
    if (hints && hints->ai_family != PF_UNSPEC && hints->ai_family != AF_INET && hints->ai_family != AF_INET6)
        return EAI_FAMILY;
    Answer to;
    to.hints = hints;
    if (service) {
        char *end;
        const unsigned long n = strtoul(service, &end, 10);
        if (*service && !*end && n < 65536) {
            to.port = htons(static_cast<unsigned short>(n));
        } else {
            const servent *s = hints && (hints->ai_flags & AI_NUMERICSERV) ? nullptr
                    : getservbyname(service, hints && hints->ai_socktype == SOCK_DGRAM ? "udp" : "tcp");
            if (!s)
                return EAI_SERVICE;
            to.port = static_cast<unsigned short>(s->s_port);
        }
    }
    const phq_net_address loopback4 = { 4, { 127, 0, 0, 1 } };
    int r = 0;
    if (!node) {
        const bool passive = hints && (hints->ai_flags & AI_PASSIVE);
        phq_net_address any4 = { 4, {} }, any6 = { 6, {} }, loopback6 = { 6, {} };
        loopback6.bytes[15] = 1;
        add(&to, passive ? &any6 : &loopback6);
        add(&to, passive ? &any4 : &loopback4);
    } else {
        phq_net_address numeric = {};
        numeric.family = inet_pton(AF_INET, node, numeric.bytes) == 1 ? 4 : inet_pton(AF_INET6, node, numeric.bytes) == 1 ? 6 : 0;
        if (numeric.family) {
            add(&to, &numeric);
        } else if (hints && (hints->ai_flags & AI_NUMERICHOST)) {
            return EAI_NONAME;
        } else {
            // The stack knows ::1 only for this name; servers of the device mostly listen on the other one
            if (strcasecmp(node, "localhost") == 0)
                add(&to, &loopback4);
            r = phq_net_lookup(node, add, &to);
        }
    }
    if (to.error) {
        freeaddrinfo(to.first);
        return to.error;
    }
    if (to.first) {
        *result = to.first;
        return 0;
    }
    if (r > 1 || r < 0) {
        errno = EIO;
        return EAI_AGAIN;
    }
    return EAI_NONAME;
}

extern "C" ssize_t sendmsg(int fd, const msghdr *msg, int flags)
{
    if (msg->msg_controllen != 0) {
        errno = EOPNOTSUPP;
        return -1;
    }
#ifdef MSG_NOSIGNAL
    flags &= ~MSG_NOSIGNAL;             // sendto() fails with a flag it does not know
#endif
    // a datagram has to go in one call
    size_t all = 0;
    for (int i = 0; i < int(msg->msg_iovlen); ++i)
        all += msg->msg_iov[i].iov_len;
    char *joined = nullptr;
    const void *data = msg->msg_iovlen == 1 ? msg->msg_iov->iov_base : nullptr;
    if (msg->msg_iovlen > 1) {
        data = joined = static_cast<char *>(malloc(all ? all : 1));
        if (!joined) {
            errno = ENOMEM;
            return -1;
        }
        size_t at = 0;
        for (int i = 0; i < int(msg->msg_iovlen); at += msg->msg_iov[i].iov_len, ++i)
            memcpy(joined + at, msg->msg_iov[i].iov_base, msg->msg_iov[i].iov_len);
    }
    const sockaddr *to = static_cast<const sockaddr *>(msg->msg_name);
    ssize_t sent = sendto(fd, data, all, flags, to, msg->msg_namelen);
    if (sent == 0 && all > 0) {
        // The first datagram of a non-blocking socket without an address: nothing sent and no error told. It goes a moment later
        pollfd p = { fd, POLLOUT, 0 };
        poll(&p, 1, 1000);
        sent = sendto(fd, data, all, flags, to, msg->msg_namelen);
        if (sent == 0) {
            errno = EAGAIN;
            sent = -1;
        }
    }
    const int error = errno;
    free(joined);
    errno = error;
    return sent;
}

extern "C" ssize_t recvmsg(int fd, msghdr *msg, int flags)
{
    if (msg->msg_iovlen != 1) {
        errno = EOPNOTSUPP;
        return -1;
    }
    msg->msg_controllen = 0;
    msg->msg_flags = 0;
    return recvfrom(fd, msg->msg_iov->iov_base, msg->msg_iov->iov_len, flags, static_cast<sockaddr *>(msg->msg_name),
                    msg->msg_name ? &msg->msg_namelen : nullptr);
}

extern "C" int uname(utsname *u)
{
    if (!u) {
        errno = EFAULT;
        return -1;
    }
    memset(u, 0, sizeof(*u));
    int major, minor, build;
    phq_kernel_version(&major, &minor, &build);
    strcpy(u->sysname, "Phorepoc");
    snprintf(u->release, sizeof(u->release), "%d.%d.%d", major, minor, build);
    strcpy(u->version, "EKA2");
#ifdef __aarch64__
    strcpy(u->machine, "aarch64");
#else
    strcpy(u->machine, "x86_64");
#endif
    if (gethostname(u->nodename, sizeof(u->nodename) - 1) != 0)
        u->nodename[0] = 0;             // no name is no reason to fail
    return 0;
}
