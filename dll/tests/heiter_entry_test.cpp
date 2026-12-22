// heiter_entry_test.cpp
// UE5CEDumper -- what the DLL does the moment a game, a proxy load or Cheat Engine maps it (Heiter.cpp).
//
// WHAT IT DRIVES
//   DllMain, the auto-start thread of both flavours (injected DLL, proxy DLL), the watch on a pipe someone else serves,
//   and the log sweep. Each block loads a fresh copy of a DLL whose entry point is Heiter.cpp's, so the loader runs it,
//   under its own lock, and the threads it starts wait for that lock as they do in a game.
//
// WHAT IS FAKED
//   What those start, and the answers of the Win32 calls a block is about: heiter_fixture.cpp. A wait takes no time; a
//   block can act during one, which is how a shutdown lands in it.
//
// A copy stays mapped: the DLL pins itself. The folder they are in is removed by the next run.

#include "res/heiter_fixture.h"
#include "../src/Mimic.h"
#include "../src/Voll.h"

#include <stdio.h>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// ══ checks ═══════════════════════════════════════════════════════════════════════════════════════════════════════
static int g_pass = 0, g_fail = 0;
static void check(const char* name, bool ok, const std::string& got = "") {
    if (ok) { ++g_pass; return; }
    ++g_fail;
    printf("  FAIL  %s%s%s\n", name, got.empty() ? "" : "   got: ", got.c_str());
}
static std::string num(long long v) { return std::to_string(v); }
template <class F>
static bool waitFor(F&& f, int ms = 20000) {
    const ULONGLONG t0 = GetTickCount64();
    while (!f()) {
        if (GetTickCount64() - t0 > static_cast<ULONGLONG>(ms)) return false;
        Sleep(1);
    }
    return true;
}

// ══ what happened ════════════════════════════════════════════════════════════════════════════════════════════════
struct Event { std::string what; DWORD tid; int32_t state; bool crt; };
static std::mutex g_mu;
static std::vector<Event> g_events;
static std::vector<std::string> g_lines;
static HeiterFx* g_fx = nullptr;       // the copy a block is about
static std::function<void(DWORD)> g_onSleep;
static std::function<DWORD()> g_onOpen, g_onWait;
static std::function<bool()> g_onStartPipe, g_onAutoStart;
static std::function<const wchar_t*(int)> g_onHost;
static std::function<void()> g_onLock;

static void HkEvent(const char* what) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_events.push_back({what, GetCurrentThreadId(), *g_fx->state, g_fx->crtReady && *g_fx->crtReady != 0});
}
static void HkLog(char level, const char* line) { std::lock_guard<std::mutex> lk(g_mu); g_lines.push_back(std::string(1, level) + " " + line); }
static std::vector<Event> all() { std::lock_guard<std::mutex> lk(g_mu); return g_events; }
static int count(const std::string& what) { int n = 0; for (auto& e : all()) n += e.what == what; return n; }
static Event find(const std::string& what) { for (auto& e : all()) if (e.what == what) return e; return {"", 0, -1, false}; }
static std::string story(const std::string& skip = "") {
    std::string s;
    for (auto& e : all()) if (skip.empty() || e.what != skip) s += (s.empty() ? "" : " | ") + e.what;
    return s;
}
static int logged(const std::string& part, char level = 0) {
    std::lock_guard<std::mutex> lk(g_mu);
    int n = 0;
    for (auto& l : g_lines) n += (!level || l[0] == level) && l.find(part) != std::string::npos;
    return n;
}
static std::string lines() { std::lock_guard<std::mutex> lk(g_mu); std::string s; for (auto& l : g_lines) s += "\n        " + l.substr(0, 200); return s; }
static bool inOrder(std::initializer_list<const char*> want) {
    const auto ev = all();
    size_t at = 0;
    for (const char* w : want) {
        while (at < ev.size() && ev[at].what != w) ++at;
        if (at++ >= ev.size()) return false;
    }
    return true;
}

// ══ loading a copy ═══════════════════════════════════════════════════════════════════════════════════════════════
struct LdrName { USHORT len, max; wchar_t* s; };
struct LdrData { ULONG flags; const LdrName* full; const LdrName* base; void* dllBase; ULONG size; };
static void* exportAt(void* m, const char* name) {
    auto b = static_cast<BYTE*>(m);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(b + reinterpret_cast<IMAGE_DOS_HEADER*>(b)->e_lfanew);
    auto d = reinterpret_cast<IMAGE_EXPORT_DIRECTORY*>(b + nt->OptionalHeader.DataDirectory[0].VirtualAddress);
    for (DWORD i = 0; i < d->NumberOfNames; ++i)
        if (!strcmp(reinterpret_cast<char*>(b + reinterpret_cast<DWORD*>(b + d->AddressOfNames)[i]), name))
            return b + reinterpret_cast<DWORD*>(b + d->AddressOfFunctions)[reinterpret_cast<WORD*>(b + d->AddressOfNameOrdinals)[i]];
    return nullptr;
}
static std::wstring g_loading;
static std::function<void(HeiterFx&)> g_setup;
static void CALLBACK onLdr(ULONG reason, const LdrData* d, void*) {
    if (reason != 1 || g_loading.empty() || _wcsicmp(std::wstring(d->full->s, d->full->len / 2).c_str(), g_loading.c_str())) return;
    g_fx = static_cast<HeiterFx*>(exportAt(d->dllBase, "g_fxHeiter"));
    g_fx->event = HkEvent;
    g_fx->log = HkLog;
    g_fx->sleep = [](DWORD ms) { if (g_onSleep) g_onSleep(ms); };
    g_fx->host = [](int nth) -> const wchar_t* { return g_onHost ? g_onHost(nth) : nullptr; };
    g_fx->open = [] { return g_onOpen ? g_onOpen() : static_cast<DWORD>(ERROR_FILE_NOT_FOUND); };
    g_fx->wait = [] { return g_onWait ? g_onWait() : static_cast<DWORD>(ERROR_FILE_NOT_FOUND); };
    g_fx->startPipe = [] { return !g_onStartPipe || g_onStartPipe(); };
    g_fx->autoStart = [] { return !g_onAutoStart || g_onAutoStart(); };
    g_fx->lockStart = [] { if (g_onLock) g_onLock(); };
    if (g_setup) g_setup(*g_fx);
}

static fs::path g_dir;
static int g_serial = 0;
static fs::path g_lastPath;
static void forget() { std::lock_guard<std::mutex> lk(g_mu); g_events.clear(); g_lines.clear(); }
static void fresh() {
    forget();
    g_onSleep = nullptr; g_onOpen = nullptr; g_onWait = nullptr; g_onStartPipe = nullptr; g_onAutoStart = nullptr;
    g_onHost = nullptr; g_onLock = nullptr; g_setup = nullptr;
}
static HMODULE load(bool proxy) {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    g_lastPath = g_dir / ((proxy ? L"proxy\u8907\u672c" : L"inject\u8907\u672c") + std::to_wstring(++g_serial) + L".dll");
    fs::copy_file(fs::path(exe).parent_path() / (proxy ? "heiter_fixture_proxy.dll" : "heiter_fixture_inject.dll"), g_lastPath);
    // Each block's proxies are a process of their own to each other.
    static std::vector<std::wstring*> suffixes;
    if (proxy) {
        suffixes.push_back(new std::wstring(L"_" + std::to_wstring(g_serial)));
        auto inner = g_setup;
        const wchar_t* s = suffixes.back()->c_str();
        g_setup = [inner, s](HeiterFx& f) { f.mutexSuffix = s; if (inner) inner(f); };
    }
    g_loading = g_lastPath.wstring();
    HMODULE h = LoadLibraryW(g_loading.c_str());
    g_loading.clear();
    if (!h) { printf("  FAIL  FIXTURE: %ls did not load (error %lu)\n", g_lastPath.c_str(), GetLastError()); exit(2); }
    return h;
}
static bool mapped(const fs::path& p) { return GetModuleHandleW(p.c_str()) != nullptr; }
static void settle() { Sleep(40); }    // long enough for a thread that would go on to have gone on

// ══ the injected DLL ═════════════════════════════════════════════════════════════════════════════════════════════
static void Blocks_Inject() {
    const DWORD me = GetCurrentThreadId();
    {
        fresh();
        HMODULE h = load(false);
        check("INJ.01 setup: the auto-start ran", waitFor([] { return logged("auto-start returned") == 1 && count("sweep") == 1; }), story());
        check("INJ.02 the log opens, the folder is named, the image is pinned, then the threads start",
              inOrder({"log opened", "pin", "poller", "thread 0", "thread 1"}) && find("pin").tid == me && find("poller").tid == me, story());
        check("INJ.03 the wait for Cheat Engine comes first, then the held block, the pipe probe, the start",
              inOrder({"sleep 1000", "hold", "open", "auto-start"}) && count("sleep 1000") == 1, story());
        check("INJ.04 no block is held, nothing started and nothing swept on the loader's thread", find("hold").tid != me &&
              find("auto-start").tid && find("auto-start").tid != me && find("sweep").tid && find("sweep").tid != me);
        check("INJ.05 the scan starts the pipe, not the entry point", count("start pipe") == 0);
        check("INJ.06 the DLL knows its own handle", *g_fx->self == h);
        check("INJ.07 the state is left to the start", *g_fx->state == Mimic::INIT_IDLE, num(*g_fx->state));
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        check("INJ.08 the log names the host, the build and the process", logged("build: 9.9.9.9 test | process: " + fs::path(exe).string() + " [PID=" + num(GetCurrentProcessId()) + "]", 'I') == 1, lines());
        char base[32];
        snprintf(base, sizeof base, "base=0x%llX |", reinterpret_cast<unsigned long long>(h));
        const auto u8 = g_lastPath.u8string();
        const auto leaf = g_lastPath.filename().u8string();
        check("INJ.09 and this DLL, its address and its path in UTF-8",
              logged("Module identity: " + std::string(leaf.begin(), leaf.end()) + " | " + base + " path: " + std::string(u8.begin(), u8.end()), 'I') == 1, lines());
        const fs::path p = g_lastPath;
        for (int i = 0; i < 4; ++i) FreeLibrary(h);
        check("INJ.10 the image cannot be unmapped under its threads", mapped(p));
    }
    {
        fresh();
        g_setup = [](HeiterFx& f) { f.failPin = 1; f.failSelfName = 1; };
        load(false);
        waitFor([] { return logged("auto-start returned") == 1; });
        check("INJ.11 a pin that fails is said, with its code, and the DLL still starts", logged("PIN failed (err=126)", 'W') == 1 && count("auto-start") == 1, lines());
        check("INJ.12 a path that cannot be read is said too", logged("Module identity: UNKNOWN", 'W') == 1 && logged("(err=6)", 'W') == 1, lines());
    }
    {
        fresh();
        g_onHost = [](int) { return L"D:\\G\u00e4me \u2122\\\u904a\u6232-Win64-Shipping.exe"; };
        load(false);
        check("INJ.13 the log folder is the host's exe name, and the path in the log is UTF-8",
              count("mirror \xe9\x81\x8a\xe6\x88\xb2-Win64-Shipping.exe") == 1 && logged("process: D:\\G\xc3\xa4me \xe2\x84\xa2\\\xe9\x81\x8a\xe6\x88\xb2-Win64-Shipping.exe") == 1, story() + lines());
        waitFor([] { return logged("auto-start returned") == 1; });
    }
    // ── threads that cannot be created ──
    {
        fresh();
        g_setup = [](HeiterFx& f) { f.failThreads = 1; };
        load(false);
        check("INJ.14 without its thread the auto-start is given up, and said", logged("CreateThread failed (error=8)", 'E') == 1, lines());
        check("INJ.15 the poller and the sweep still run", waitFor([] { return count("sweep") == 1; }) && find("sweep").tid != me && count("poller") == 1, story());
        settle();
        check("INJ.16 and the state stays idle, so a script can start it", count("auto-start") == 0 && *g_fx->state == Mimic::INIT_IDLE);
    }
    {
        fresh();
        g_setup = [](HeiterFx& f) { f.failThreads = 2; };
        load(false);
        check("INJ.17 without its thread the sweep runs where it is", count("sweep") == 1 && find("sweep").tid == me && logged("sweep thread failed (err=8)", 'W') == 1, story());
        check("INJ.18 and the auto-start is not touched by that", waitFor([] { return count("auto-start") == 1; }));
    }
}

// ══ a throw in a thread ══════════════════════════════════════════════════════════════════════════════════════════
static void Blocks_Throw() {
    for (const bool proxy : {false, true}) {
        fresh();
        g_setup = [](HeiterFx& f) { f.throwInStart = true; f.throwInSweep = true; };
        load(proxy);
        check("THROW.01 a throw in the start or the sweep ends that thread, not the game",
              waitFor([] { return logged("(out of memory)", 'E') == 1 && logged("(a folder went away)", 'E') == 1; }), lines());
    }
}

// ══ Cheat Engine as the host ═════════════════════════════════════════════════════════════════════════════════════
static void Blocks_CheatEngine() {
    const DWORD me = GetCurrentThreadId();
    for (const wchar_t* exe : {L"C:\\CE\\cheatengine-x86_64-SSE4-AVX2.exe", L"C:\\CE\\Cheat Engine.exe"}) {
        fresh();
        g_onHost = [exe](int) { return exe; };
        HMODULE h = load(false);
        check("CE.01 no thread is started in Cheat Engine", count("thread 0") == 0 && count("poller") == 0, story());
        check("CE.02 and its state says skipped", *g_fx->state == Mimic::INIT_SKIPPED, num(*g_fx->state));
        check("CE.03 the log sweep runs before the entry point returns", count("sweep") == 1 && find("sweep").tid == me, story());
        check("CE.04 the reason is in the log", logged("host is Cheat Engine", 'W') == 1, lines());
        const fs::path p = g_lastPath;
        FreeLibrary(h);
        check("CE.05 Cheat Engine can unload it, and unloading does nothing", count("pin") == 0 && !mapped(p) && count("sweep") == 1, story());
    }
    {
        fresh();
        g_onSleep = [](DWORD) { g_fx->isPlugin->store(true); };
        load(false);
        check("CE.06 registered as a plugin during the wait: skipped, nothing scanned",
              waitFor([] { return *g_fx->state == Mimic::INIT_SKIPPED; }) && logged("CE plugin host") == 1, lines());
        settle();
        check("CE.07 and no block held, no pipe opened, no start", count("hold") + count("open") + count("auto-start") == 0, story());
    }
    {
        fresh();
        g_onHost = [](int nth) { return nth == 1 ? L"C:\\g\\Game.exe" : L"C:\\g\\cheatengine-\u6e2c\u8a66.exe"; };
        load(false);
        check("CE.08 the start asks again itself, and names the host in UTF-8",
              waitFor([] { return *g_fx->state == Mimic::INIT_SKIPPED; }) && logged("host process is 'cheatengine-\xe6\xb8\xac\xe8\xa9\xa6.exe'", 'W') == 1, lines());
        settle();
        check("CE.09 and starts nothing", count("hold") + count("open") + count("auto-start") == 0, story());
    }
}

// ══ a pipe that is already served ════════════════════════════════════════════════════════════════════════════════
static void Blocks_HeldPipe() {
    {
        fresh();
        g_onOpen = [] { return DWORD{0}; };
        g_setup = [](HeiterFx& f) { f.holderPid = GetCurrentProcessId(); };
        load(false);
        check("PIPE.01 served by a copy in this process: it starts at once", waitFor([] { return count("auto-start") == 1; }) && count("sleep 500") == 0, story());
    }
    struct Held { const char* name; DWORD open, pid; };
    for (const Held& c : {Held{"another process", 0, 4242}, Held{"a holder that cannot be read", 0, 0},
                          Held{"every instance busy", ERROR_PIPE_BUSY, 0}, Held{"a pipe it may not open", ERROR_ACCESS_DENIED, 0}}) {
        fresh();
        static int waits;
        static std::atomic<bool> letGo;
        waits = 0;
        letGo = false;
        g_onOpen = [&c] { return c.open; };
        g_onWait = [] {
            static const DWORD kServed[] = {0, ERROR_SEM_TIMEOUT, ERROR_PIPE_BUSY, ERROR_ACCESS_DENIED};
            if (waits < 4) return kServed[waits++];
            while (!letGo.load()) Sleep(1);
            return static_cast<DWORD>(ERROR_FILE_NOT_FOUND);
        };
        g_setup = [&c](HeiterFx& f) { f.holderPid = c.pid; };
        load(false);
        check((std::string("PIPE.02 it waits while the pipe is served: ") + c.name).c_str(), waitFor([] { return waits == 4; }), story());
        check("PIPE.03 and says skipped meanwhile", *g_fx->state == Mimic::INIT_SKIPPED && count("auto-start") == 0, num(*g_fx->state));
        check("PIPE.04 the log names the holder", logged("pipe is held by PID " + num(c.pid) + " ", 'W') == 1, lines());
        letGo = true;
        check("PIPE.05 when the pipe goes it starts", waitFor([] { return logged("deferred auto-start returned") == 1; }) && count("auto-start") == 1, story());
        check("PIPE.06 and says how long it waited", logged("pipe freed by PID " + num(c.pid) + " after 2500 ms", 'W') == 1 && count("sleep 500") == 5, lines());
    }
    {
        fresh();
        g_onOpen = [] { return static_cast<DWORD>(ERROR_PIPE_BUSY); };
        g_setup = [](HeiterFx& f) { f.anyCopyToRetire = true; };
        load(false);
        check("PIPE.07 a busy pipe of a copy it takes over from is not waited for",
              waitFor([] { return count("auto-start") == 1; }) && logged("not deferring", 'W') == 1 && count("sleep 500") == 0, story() + lines());
    }
    {
        fresh();
        g_onOpen = [] { return DWORD{0}; };
        g_onWait = [] { return DWORD{0}; };
        g_setup = [](HeiterFx& f) { f.holderPid = 4242; };
        load(false);
        check("PIPE.08 it gives up after five minutes, and says that nothing can connect",
              waitFor([] { return logged("still holds the pipe after 300 s", 'W') == 1; }) && count("sleep 500") == 600, num(count("sleep 500")));
        check("PIPE.09 without starting", count("auto-start") == 0 && *g_fx->state == Mimic::INIT_SKIPPED);
    }
    {
        // The real pipe, with a free instance: the probe connects, and must leave.
        fresh();
        HANDLE server = CreateNamedPipeW(Voll::OwnPipeName().c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE, 1, 64, 64, 0, nullptr);
        g_setup = [](HeiterFx& f) { f.open = nullptr; };
        load(false);
        check("PIPE.13 this process's own real pipe is known as such", waitFor([] { return count("auto-start") == 1; }) && count("sleep 500") == 0, story() + lines());
        const BOOL connected = PeekNamedPipe(server, nullptr, 0, nullptr, nullptr, nullptr);
        check("PIPE.14 and the probe has hung up", !connected && GetLastError() == ERROR_BROKEN_PIPE, num(connected) + "/" + num(GetLastError()));
        CloseHandle(server);
    }
    {
        // The real pipe: this process serves its own name, then stops.
        fresh();
        HANDLE server = CreateNamedPipeW(Voll::OwnPipeName().c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE, 1, 64, 64, 0, nullptr);
        HANDLE client = CreateFileW(Voll::OwnPipeName().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        check("PIPE.10 setup: the one instance is taken", server != INVALID_HANDLE_VALUE && client != INVALID_HANDLE_VALUE, num(GetLastError()));
        g_onSleep = [](DWORD ms) { if (ms == 500) Sleep(5); };
        g_setup = [](HeiterFx& f) { f.open = nullptr; f.wait = nullptr; };
        load(false);
        check("PIPE.11 a real busy pipe is waited for", waitFor([] { return count("sleep 500") > 3; }) && count("auto-start") == 0 && logged("held by PID 0 ") == 1, story("sleep 500") + lines());
        CloseHandle(client);
        CloseHandle(server);
        check("PIPE.12 and its end is seen", waitFor([] { return count("auto-start") == 1; }), story("sleep 500"));
    }
}

// ══ shut down before it started ══════════════════════════════════════════════════════════════════════════════════
static void Blocks_ShutDown() {
    for (const bool held : {false, true}) {
        // During the first second, or during the pipe's probe -- which finds another process serving it.
        fresh();
        if (held) g_onOpen = [] { g_fx->shutdown->store(true); return DWORD{0}; };
        else g_onSleep = [](DWORD) { g_fx->shutdown->store(true); };
        g_setup = [](HeiterFx& f) { f.holderPid = 4242; };
        load(false);
        waitFor([] { return logged("shut down before", 'W') == 1; }, 3000);
        settle();
        check("STOP.01 a shutdown before the auto-start is not undone by it", count("auto-start") == 0 && count("sleep 500") == 0, story());
        check("STOP.02 and the state it left stays", *g_fx->state == Mimic::INIT_IDLE && logged("shut down before", 'W') == 1, num(*g_fx->state) + lines());
    }
    for (int when : {1, 3}) {
        fresh();
        static int sleeps;
        sleeps = 0;
        g_onOpen = [] { return DWORD{0}; };
        g_onWait = [when] { return sleeps < when ? DWORD{0} : static_cast<DWORD>(ERROR_FILE_NOT_FOUND); };
        g_onSleep = [when](DWORD ms) { if (ms == 500 && ++sleeps == when) g_fx->shutdown->store(true); };
        g_setup = [](HeiterFx& f) { f.holderPid = 4242; };
        load(false);
        check("STOP.03 setup: the shutdown lands in the watch's wait, and the pipe goes in it too", waitFor([when] { return sleeps == when; }));
        settle();
        check("STOP.04 the watch ends without starting", count("auto-start") == 0 && sleeps == when, story() + " sleeps " + num(sleeps));
        check("STOP.05 and says so", logged("AutoStartWatcher: shut down", 'I') == 1, lines());
    }
    {
        fresh();
        g_onSleep = [](DWORD) { g_fx->shutdown->store(true); };
        load(true);
        waitFor([] { return count("sleep 500") == 1; });
        settle();
        check("STOP.06 a proxy shut down during its delay serves no pipe", count("start pipe") == 0, story());
        check("STOP.07 and publishes nothing", logged("shut down before", 'W') == 1 && count("start lock") == 0, lines());
    }
    struct Late { const char* name; bool ok; int32_t left, want; };
    for (const Late& c : {Late{"a shutdown, before the pipe is up", false, Mimic::INIT_IDLE, Mimic::INIT_IDLE},
                          Late{"a shutdown, once the pipe is up", true, Mimic::INIT_IDLE, Mimic::INIT_IDLE},
                          Late{"a stop of the server alone", true, Mimic::INIT_RUNNING, Mimic::INIT_IDLE}}) {
        fresh();
        g_onStartPipe = [&c] { g_fx->shutdown->store(true); *g_fx->state = c.left; return c.ok; };
        load(true);
        waitFor([] { return logged("pipe server ", 'W') == 1 || logged("pipe server ", 'I') == 2; }, 3000);
        settle();
        check((std::string("STOP.08 a proxy stopped while its pipe started says so: ") + c.name).c_str(),
              *g_fx->state == c.want && logged("shut down while", 'W') == 1, num(*g_fx->state) + lines());
    }
}

// ══ the proxy DLL ════════════════════════════════════════════════════════════════════════════════════════════════
static void Blocks_Proxy() {
    const DWORD me = GetCurrentThreadId();
    {
        fresh();
        HMODULE h = load(true);
        check("PRX.01 setup: it started", waitFor([] { return logged("pipe server started", 'I') == 1 && count("sweep") == 1; }), story());
        check("PRX.02 the C runtime is marked ready before anything else", all().front().crt, all().front().what);
        check("PRX.03 whether another proxy is here is asked before the log opens",
              inOrder({("mutex Local\\UE5CEDumper_PrimaryProxy_" + num(GetCurrentProcessId())).c_str(), "log opened", "pin", "poller", "thread 0", "thread 1"}), story());
        check("PRX.04 the block is held first, then the delay, then the pipe", inOrder({"hold", "sleep 500", "start pipe", "start lock"}), story());
        check("PRX.05 it scans nothing by itself", count("auto-start") == 0 && count("open") == 0, story());
        check("PRX.06 it says running from the first step, and ready after the pipe",
              find("hold").state == Mimic::INIT_RUNNING && find("start pipe").state == Mimic::INIT_RUNNING && *g_fx->state == Mimic::INIT_READY, num(*g_fx->state));
        check("PRX.07 none of it on the loader's thread", find("hold").tid != me && find("sweep").tid != me && *g_fx->self == h);
        check("PRX.08 no refused early call is reported when there was none", logged("BEFORE our CRT") == 0 && logged("NOT armed") == 0, lines());
    }
    {
        // A second proxy of the same process: the first one's name for the lock.
        fresh();
        static wchar_t suffix[32];
        swprintf_s(suffix, L"_pair");
        g_setup = [](HeiterFx& f) { f.mutexSuffix = suffix; };
        auto pair = g_setup;
        load(true);
        waitFor([] { return logged("pipe server started") == 1 && count("sweep") == 1; });
        check("PRX.09 setup: the first of two", count("start pipe") == 1);
        forget();
        g_setup = pair;
        load(true);
        settle();
        check("PRX.10 a second proxy only forwards", all().size() == 1 && all()[0].what.rfind("mutex ", 0) == 0 && logged("") == 0, story() + lines());
        check("PRX.11 but its forwarders work", *g_fx->crtReady == 1);
        check("PRX.12 and its state is idle", *g_fx->state == Mimic::INIT_IDLE);
    }
    {
        fresh();
        g_setup = [](HeiterFx& f) { f.failMutex = 1; *f.preCrtCalls = 3; };
        load(true);
        check("PRX.13 a lock that cannot be made is said, with the code of that call", logged("guard is NOT armed (CreateMutexW failed, err=5)", 'W') == 1, lines());
        check("PRX.14 and the calls refused before the C runtime are counted in the log", logged("3 forwarded call(s) arrived BEFORE", 'W') == 1, lines());
        check("PRX.15 and it starts all the same", waitFor([] { return *g_fx->state == Mimic::INIT_READY; }), story());
    }
    for (const wchar_t* ui : {L"C:\\t\\UE5DumpUI.exe", L"C:\\t\\ue5dumpui.EXE"}) {
        fresh();
        g_onHost = [ui](int) { return ui; };
        load(true);
        check("PRX.16 in the UI's own process it skips", waitFor([] { return *g_fx->state == Mimic::INIT_SKIPPED; }), story());
        settle();
        check("PRX.17 with no hook and no pipe", count("hold") + count("start pipe") == 0 && logged("loaded by UE5DumpUI.exe", 'W') == 1, story());
    }
    {
        fresh();
        g_onStartPipe = [] { return false; };
        load(true);
        check("PRX.18 a pipe that does not start is a failure", waitFor([] { return logged("FAILED to start") == 1; }) && *g_fx->state == Mimic::INIT_FAILED, num(*g_fx->state));
    }
    {
        // A later copy takes over while the pipe starts: its hand-off wrote this state.
        fresh();
        g_onLock = [] { g_fx->landState = 1; *g_fx->state = Mimic::INIT_SKIPPED; };
        load(true);
        check("PRX.19 a copy taken over meanwhile publishes nothing", waitFor([] { return logged("publishing nothing", 'W') == 1; }) && *g_fx->state == Mimic::INIT_SKIPPED, num(*g_fx->state));
    }
    {
        fresh();
        g_onHost = [](int) { return L"C:\\CE\\cheatengine-x86_64.exe"; };
        load(true);
        check("PRX.20 a proxy in Cheat Engine starts no thread either", count("thread 0") == 0 && count("poller") == 0 && *g_fx->state == Mimic::INIT_SKIPPED, story());
    }
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("heiter_entry_test -- the DLL's entry point and auto-start (Heiter.cpp)\n");
#ifdef __SANITIZE_ADDRESS__
    printf("asan: on\n");
    size_t negLen = 0;
    if (getenv_s(&negLen, nullptr, 0, "UE5_ASAN_NEGATIVE_CONTROL") == 0 && negLen > 0) {
        char* volatile p = new char[16];
        p[16] = 1;   // heap-buffer-overflow: ASan ends the process here
        delete[] p;
    }
#endif
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const fs::path root = fs::path(exe).parent_path() / "heiterfx";
    std::error_code ec;
    if (fs::exists(root)) for (auto& e : fs::directory_iterator(root)) { std::error_code busy; fs::remove_all(e.path(), busy); }
    g_dir = root / std::to_wstring(GetCurrentProcessId());
    fs::create_directories(g_dir, ec);
    using LdrFn = void(CALLBACK*)(ULONG, const LdrData*, void*);
    auto reg = reinterpret_cast<LONG(NTAPI*)(ULONG, LdrFn, void*, void**)>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "LdrRegisterDllNotification"));
    void* cookie = nullptr;
    if (!reg || reg(0, onLdr, nullptr, &cookie)) { printf("  FAIL  FIXTURE: no loader notification\n"); return 2; }
    Blocks_Inject();
    Blocks_Throw();
    Blocks_CheatEngine();
    Blocks_HeldPipe();
    Blocks_ShutDown();
    Blocks_Proxy();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail ? 1 : 0;
}
