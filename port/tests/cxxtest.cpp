// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// cxxtest.cpp -- what Qt needs of the C++ and C libraries, checked in the running system. Every line goes to the kernel's log.
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <typeinfo>
#include <variant>
#include <vector>
#include <cerrno>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/stat.h>
#include <unistd.h>
#include <poll.h>

extern "C" void phq_debug_print(const char*, int);
static int fails;
static void say(const char* f, ...)
{
    char b[200];
    int n = std::snprintf(b, sizeof b, "[cxxtest] ");
    va_list a;
    va_start(a, f);
    n += std::vsnprintf(b + n, sizeof b - n, f, a);
    va_end(a);
    phq_debug_print(b, std::strlen(b));
}
#define CHECK(name, cond) do { bool ok_ = (cond); if (!ok_) ++fails; say("%s %s", ok_ ? "ok  " : "FAIL", name); } while (0)

struct Counter {
    static std::atomic<int> made, gone;
    int v = 5;
    Counter() { ++made; }
    ~Counter() { ++gone; }
};
std::atomic<int> Counter::made, Counter::gone;
static thread_local Counter tl;
struct AtEnd { const char *n; ~AtEnd() { say("destroyed: %s", n); } };
static AtEnd atEndGlobal{"global (last)"};
static thread_local int tlInt = 41;

struct Base { virtual ~Base() = default; };
struct Derived : Base { int x = 3; };

static long long ms(std::chrono::steady_clock::duration d) { return std::chrono::duration_cast<std::chrono::milliseconds>(d).count(); }

int main()
{
    using namespace std::chrono_literals;
    say("start, sizeof long %d, wchar_t %d, max_align_t %d", int(sizeof(long)), int(sizeof(wchar_t)), int(alignof(std::max_align_t)));
    // exceptions, within the program and out of the library
    try { throw std::runtime_error("own"); } catch (const std::exception& e) { CHECK("throw and catch", !std::strcmp(e.what(), "own")); }
    try { std::string().at(3); CHECK("throw out of the library", false); } catch (const std::out_of_range&) { CHECK("throw out of the library", true); }
    try { std::vector<int> v; v.reserve(~size_t(0)); } catch (const std::length_error&) { CHECK("length_error", true); }
    try { std::variant<int, std::string> v = 3; (void)std::get<std::string>(v); } catch (const std::bad_variant_access&) { CHECK("bad_variant_access", true); }
    try { char* p = new char[size_t(1) << 40]; CHECK("bad_alloc", !p); } catch (const std::bad_alloc&) { CHECK("bad_alloc", true); }
    std::unique_ptr<Base> b(new Derived);
    CHECK("dynamic_cast", dynamic_cast<Derived*>(b.get()) != nullptr && typeid(*b) == typeid(Derived));
    // alignment of the heap
    size_t worst = 64;
    for (size_t n : {1, 8, 16, 24, 40, 100, 1000, 5000, 100000})
        for (int i = 0; i < 4; ++i) { uintptr_t p = reinterpret_cast<uintptr_t>(std::malloc(n)); while (p % worst) worst /= 2; }
    say("malloc alignment: %d", int(worst));
    struct alignas(64) Big { char c[64]; };
    std::unique_ptr<Big> big(new Big);
    CHECK("aligned new", reinterpret_cast<uintptr_t>(big.get()) % 64 == 0);
    // clocks
    auto t0 = std::chrono::steady_clock::now();
    auto s0 = std::chrono::system_clock::now();
    std::this_thread::sleep_for(50ms);
    long long d = ms(std::chrono::steady_clock::now() - t0), ds = ms(std::chrono::system_clock::now() - s0);
    say("sleep 50 ms: steady %d ms, system %d ms, year %d", int(d), int(ds), int(1970 + std::chrono::system_clock::to_time_t(s0) / 31556952));
    CHECK("steady clock", d >= 49 && d < 200);
    CHECK("system clock", ds >= 49 && ds < 200);
    // threads, thread_local
    int other = 0;
    std::thread th([&] { tlInt += 1; tl.v = 9; other = tlInt; });
    th.join();
    CHECK("thread_local value", other == 42 && tlInt == 41);
    say("thread_local objects: %d made, %d gone", Counter::made.load(), Counter::gone.load());
    CHECK("thread_local objects destroyed with the thread", Counter::made == 1 && Counter::gone == 1);
    static AtEnd atEndLocal{"local static (first)"};
    std::mutex m;
    std::condition_variable cv;
    bool ready = false;
    std::thread t2([&] { std::this_thread::sleep_for(20ms); { std::lock_guard l(m); ready = true; } cv.notify_one(); });
    { std::unique_lock l(m); CHECK("condition variable", cv.wait_for(l, 2s, [&] { return ready; })); }
    t2.join();
    t0 = std::chrono::steady_clock::now();
    { std::unique_lock l(m); CHECK("condition variable times out", cv.wait_for(l, 60ms) == std::cv_status::timeout); }
    d = ms(std::chrono::steady_clock::now() - t0);
    say("wait_for 60 ms took %d ms", int(d));
    CHECK("the time of the time-out", d >= 58 && d < 300);
    std::atomic<int> sum{0};
    { std::vector<std::thread> v; for (int i = 0; i < 8; ++i) v.emplace_back([&] { for (int k = 0; k < 20000; ++k) ++sum; }); for (auto& x : v) x.join(); }
    CHECK("eight threads", sum == 160000);
    auto fut = std::async(std::launch::async, [] { return 7 * 6; });
    CHECK("std::async", fut.get() == 42);
    auto fut2 = std::async(std::launch::async, []() -> int { throw std::logic_error("over there"); });
    try { fut2.get(); CHECK("exception across threads", false); } catch (const std::logic_error& e) { CHECK("exception across threads", true); }
    static std::once_flag once;
    int n = 0;
    std::call_once(once, [&] { ++n; }); std::call_once(once, [&] { ++n; });
    CHECK("call_once", n == 1);
    sem_t sem;
    sem_init(&sem, 0, 0);
    timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += 50000000; if (ts.tv_nsec >= 1000000000) { ts.tv_nsec -= 1000000000; ++ts.tv_sec; }
    t0 = std::chrono::steady_clock::now();
    int r = sem_timedwait(&sem, &ts);
    d = ms(std::chrono::steady_clock::now() - t0);
    say("sem_timedwait 50 ms: %d, errno %d, %d ms", r, errno, int(d));
    CHECK("sem_timedwait", r == -1 && errno == ETIMEDOUT && d >= 45 && d < 300);
    // files
    FILE* f = std::fopen("C:\\Data\\cxxtest.txt", "w");
    CHECK("fopen", f);
    if (f) { std::fputs("hello\n", f); std::fclose(f); }
    struct stat st;
    CHECK("stat with a drive letter", stat("C:\\Data\\cxxtest.txt", &st) == 0 && st.st_size == 6);
    CHECK("stat with a POSIX path", stat("/c/Data/cxxtest.txt", &st) == 0 || stat("C:/Data/cxxtest.txt", &st) == 0);
    say("  C:/ %d, /c/ %d", stat("C:/Data/cxxtest.txt", &st), stat("/c/Data/cxxtest.txt", &st));
    std::error_code ec;
    CHECK("std::filesystem size", std::filesystem::file_size("C:/Data/cxxtest.txt", ec) == 6);
    int cnt = 0;
    for (auto it = std::filesystem::directory_iterator("C:/Data", ec); it != std::filesystem::directory_iterator(); it.increment(ec)) { ++cnt; if (ec) break; }
    say("std::filesystem found %d entries in C:/Data (%s)", cnt, ec.message().c_str());
    CHECK("std::filesystem directory", cnt > 0);
    char cwd[256] = "";
    CHECK("getcwd", getcwd(cwd, sizeof cwd));
    say("cwd %s, HOME %s, TMPDIR %s, PATH %s", cwd, std::getenv("HOME") ? std::getenv("HOME") : "-", std::getenv("TMPDIR") ? std::getenv("TMPDIR") : "-", std::getenv("PATH") ? std::getenv("PATH") : "-");
    // the pipe of an event loop: poll() with a time-out and a wake-up from another thread
    int p[2] = {-1, -1};
    CHECK("pipe", pipe(p) == 0);
    CHECK("pipe non-blocking", fcntl(p[0], F_SETFL, fcntl(p[0], F_GETFL) | O_NONBLOCK) == 0);
    pollfd pf = {p[0], POLLIN, 0};
    t0 = std::chrono::steady_clock::now();
    r = poll(&pf, 1, 80);
    d = ms(std::chrono::steady_clock::now() - t0);
    say("poll without data: %d after %d ms", r, int(d));
    CHECK("poll times out", r == 0 && d >= 78 && d < 300);
    std::thread t3([&] { std::this_thread::sleep_for(30ms); char c = 'x'; (void)!write(p[1], &c, 1); });
    t0 = std::chrono::steady_clock::now();
    r = poll(&pf, 1, 3000);
    d = ms(std::chrono::steady_clock::now() - t0);
    t3.join();
    say("poll woken: %d, revents %x after %d ms", r, pf.revents, int(d));
    CHECK("poll is woken", r == 1 && (pf.revents & POLLIN) && d < 300);
    char c;
    CHECK("read of the pipe", read(p[0], &c, 1) == 1 && c == 'x');
    say("read of the empty pipe: %d errno %d (EAGAIN %d)", int(read(p[0], &c, 1)), errno, EAGAIN);
    say("done, %d failures", fails);
    return fails;
}
