// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// phq_native.h -- the system's own services for code that is compiled over the C library (its wchar_t and names clash with the native
// headers). Implemented in port/compat/phq_native.cpp, part of libphcompat.a.
#ifndef PHQ_NATIVE_H
#define PHQ_NATIVE_H
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct phq_volume { unsigned long long iSize, iFree, iUniqueId; int iDrive, iType, iReadOnly; char iName[32]; char iFileSystem[32]; };

int phq_program_path(unsigned short *buf, int max);         // UTF-16; the length, or a negative error of the system
unsigned phq_secure_id(void);
unsigned long long phq_process_id(void);
int phq_process_running(unsigned long long pid);
int phq_process_name(unsigned long long pid, unsigned short *buf, int max);    // the program's file name, UTF-16; the length or an error
unsigned long long phq_thread_id(void);
void phq_thread_name(const char *name);
int phq_cpu_count(void);
const char *phq_locale_name(void);                          // of the language of the device, as "en_GB"
void phq_kernel_version(int *major, int *minor, int *build);
void phq_debug_print(const char *text, int len);            // the kernel trace
int phq_volume_info(int drive, struct phq_volume *out);     // 0 = A:; 0 or a negative error of the system
int phq_library_load(const unsigned short *name, int length, void **handle);   // a DLL by its name; stays loaded for the process
void *phq_library_lookup(void *handle, int ordinal);        // from 1; 0 = there is none
int phq_trust_changes(unsigned char **data, int *length);   // the user's changes to the certificate authorities (phq_trust.cpp)
typedef struct { int family; unsigned char bytes[16]; } phq_net_address;    // 0 = none, 4, 6; in network order
typedef struct
{
    unsigned short name[64];
    int name_length, index, mtu;
    int up, loopback, point_to_point, can_broadcast, can_multicast;
    phq_net_address address, mask, broadcast;
    unsigned char hardware[8];
    int hardware_length;
} phq_net_interface;
int phq_net_lookup(const char *name, void (*seen)(void *arg, const phq_net_address *), void *arg);  // 0, 1 = no such name, or an error
int phq_net_interfaces(void (*seen)(void *arg, const phq_net_interface *), void *arg);  // once for each address (phq_net.cpp)
void *phq_pages_reserve(size_t size);                       // a range of addresses without memory (phq_pages.cpp); 0 = no room
int phq_pages_commit(void *at, size_t size);                // give a part of it memory, all zero; 0 or a negative error of the system
int phq_pages_decommit(void *at, size_t size);              // take it back
int phq_pages_release(void *base);
int phq_stack(void **lowest, void **end);                   // of the calling thread; it does not grow
unsigned phq_drives(void);                                  // bit 0 = A:

// ---- an event loop on the thread's active scheduler (phq_loop.cpp)
typedef struct phq_loop phq_loop;
enum { PHQ_LOOP_WOKEN = 1, PHQ_LOOP_NATIVE = 2 };           // phq_loop_wait: phq_loop_wake was called; other active objects ran
phq_loop *phq_loop_new(void);                               // for the calling thread, which must delete it too
void phq_loop_delete(phq_loop *loop);
void phq_loop_wake(phq_loop *loop);                         // from any thread
int phq_loop_wait(phq_loop *loop, long long time_out_us);   // -1 = for ever, 0 = run what is ready and return
void phq_loop_arm(phq_loop *loop, long long us);            // the timer, for a loop of native code that may start later: from now; -1 = none
void phq_loop_serve_nested(phq_loop *loop, void (*serve)(void *), void *arg);   // called when woken or due in a loop of native code

#ifdef __cplusplus
}
#ifdef QSTRING_H
namespace phq {
inline QT_PREPEND_NAMESPACE(QString) programPath()
{
    unsigned short b[256];
    const int n = phq_program_path(b, 256);
    return n > 0 ? QT_PREPEND_NAMESPACE(QString)::fromUtf16(reinterpret_cast<const char16_t *>(b), n).replace(u'\\', u'/')
                 : QT_PREPEND_NAMESPACE(QString)();
}
}
#endif
#endif
#endif
