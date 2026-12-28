// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// dllendtest.cpp -- built twice, as dllendtest.dll and as dllendtest.exe (scripts/dllendtest.sh). The library has a static object, a static
// object inside a function and a thread_local one, and says when they are made and destroyed.
//   ldrprobe lib:dllendtest.dll lib:dllendtest.dll lib:phestdcxx.dll    a program without any C++ of its own: everything twice, no fault
//   dllendtest                                                          a C++ program: unload, load again, unload at the end of the program
#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <phq_native.h>
#include <dlfcn.h>
#include <stdlib.h>

static void say(const std::string &s)
{
    const std::string t = "[dllend] " + s;
    phq_debug_print(t.data(), int(t.size()));
}

struct Object
{
    explicit Object(const char *n) : name(n) { say(name + " made"); }
    ~Object() { say(name + " destroyed"); }
    std::string name;
};

#ifdef PHQ_DLL
static Object file("static object of the library");

extern "C" __attribute__((visibility("default"))) int dllend_use()
{
    static Object function("static object in a function");
    static thread_local Object thread("thread_local object");
    return int(function.name.size() + thread.name.size());
}
static const int used = dllend_use();
#else
static Object file("static object of the program");

int main()
{
    int failures = 0;
    atexit([] { say("atexit() of main"); });
    for (int i = 0; i < 2; ++i) {
        void *lib = dlopen("dllendtest.dll", RTLD_NOW);
        say(lib ? "loaded" : "FAIL: not loaded");
        failures += !lib;
        if (!lib)
            continue;
        std::atomic<int> step{0};
        std::thread other([&] {                        // has a thread_local object of the library, and outlives it
            if (auto use = reinterpret_cast<int (*)()>(dlsym(lib, "1"))) {     // (the system's libraries export numbers)
                say("another thread");
                use();
            } else {
                say("FAIL: the function is not found");
                ++failures;
            }
            step = 1;
            while (step != 2)
                std::this_thread::yield();
        });
        while (step != 1)
            std::this_thread::yield();
        dlclose(lib);
        say("unloaded");
        step = 2;
        other.join();
    }
    say(dlopen("dllendtest.dll", RTLD_NOW) ? "loaded until the end" : "FAIL: not loaded");
    say("done, " + std::to_string(failures) + " failures");
}
#endif
