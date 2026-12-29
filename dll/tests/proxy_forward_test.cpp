// proxy_forward_test.cpp
// UE5CEDumper -- the four proxy DLLs (Lugner.cpp, Lugner_Dinput8.cpp, Lugner_Dxgi.cpp, Lugner_Winmm.cpp): does a call
// made through one reach the same function of the real System32 DLL, with the same arguments, whenever it is made?
//
// WHAT IS REAL
//   Each proxy is a DLL of the product's own .cpp, .asm and .def (proxy_fixture.cpp), named and loaded as it ships. The
//   loader is the real one: a call before the proxy's C runtime exists is made while the loader is mapping it, and a
//   call that comes back in while the proxy loads the real DLL is made from the loader's own notification -- the two
//   moments Windows' AppCompat engine picks [docs/audit-2026-08-26-dxgi-appcompat-crash.md].
//
// WHAT IS FAKED
//   The System32 DLL (proxy_real_fixture.cpp): one function per export, each recording what it was given. Every export is
//   called, so none of the genuine functions could be. GetSystemDirectoryW, which names the folder it is in, and Sein.
//
// WHAT IS NOT COVERED HERE
//   Whether the .def files match the genuine DLLs: tools/check_proxy_exports.py.

#include "res/proxyfx.h"

#include <intrin.h>
#include <stdio.h>
#include <atomic>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
extern "C" void FxCall(void* fn, FxArgs* args);

// ══ checks ═══════════════════════════════════════════════════════════════════════════════════════════════════════
static int g_pass = 0, g_fail = 0;
static void check(const std::string& name, bool ok, const std::string& got = "") {
    if (ok) { ++g_pass; return; }
    ++g_fail;
    printf("  FAIL  %s%s%s\n", name.c_str(), got.empty() ? "" : "   got: ", got.c_str());
    fflush(stdout);
}
static std::string hex(uint64_t v) { char b[32]; snprintf(b, sizeof b, "%llx", v); return b; }
static std::string num(long long v) { return std::to_string(v); }

// ══ the four proxies ═════════════════════════════════════════════════════════════════════════════════════════════
// A proxy that forwards with C functions passes what their prototypes name, so each has its arguments here, from the
// Windows SDK's winver.h and dinput.h: p = 64 bits, d = 32. The answer's width comes first, and what the export answers
// while it cannot forward. GetFileVersionInfoByHandle is in no header: Windows 11's KernelBase reads rcx as 32 bits,
// opens rdx as a file, stores a pointer through r8 and a DWORD through r9.
struct CExport { const char* name; char width; const char* args; uint64_t refused; };
static const CExport kVersion[] = {
    {"GetFileVersionInfoA", 'd', "pddp", 0},       {"GetFileVersionInfoW", 'd', "pddp", 0},
    {"GetFileVersionInfoSizeA", 'd', "pp", 0},     {"GetFileVersionInfoSizeW", 'd', "pp", 0},
    {"GetFileVersionInfoExA", 'd', "dpddp", 0},    {"GetFileVersionInfoExW", 'd', "dpddp", 0},
    {"GetFileVersionInfoSizeExA", 'd', "dpp", 0},  {"GetFileVersionInfoSizeExW", 'd', "dpp", 0},
    {"GetFileVersionInfoByHandle", 'd', "dppp", 0},
    {"VerQueryValueA", 'd', "pppp", 0},            {"VerQueryValueW", 'd', "pppp", 0},
    {"VerFindFileA", 'd', "dppppppp", 0},          {"VerFindFileW", 'd', "dppppppp", 0},
    {"VerInstallFileA", 'd', "dppppppp", 0},       {"VerInstallFileW", 'd', "dppppppp", 0},
    {"VerLanguageNameA", 'd', "dpd", 0},           {"VerLanguageNameW", 'd', "dpd", 0},
};
static const CExport kDinput8[] = {
    {"DirectInput8Create", 'd', "pdppp", 0x80004005},
    {"DllCanUnloadNow", 'd', "", 1},               {"DllGetClassObject", 'd', "ppp", 0x80004005},
    {"DllRegisterServer", 'd', "", 0x80004005},    {"DllUnregisterServer", 'd', "", 0x80004005},
    {"GetdfDIJoystick", 'p', "", 0},
};

struct Flavour {
    const char* name;
    int exports;                       // how many the genuine DLL has by name
    const CExport* table; int rows;    // null for a proxy of thunks, which pass everything
    const char* probe;                 // an export to call when any will do
    const char* loaded;                // the line that says the real DLL was loaded
};
static const Flavour kFlavours[] = {
    {"version", 17, kVersion, _countof(kVersion), "VerQueryValueW", "Loaded real version.dll: "},
    {"dinput8", 6, kDinput8, _countof(kDinput8), "DirectInput8Create", "Loaded real dinput8.dll: "},
    {"dxgi", 20, nullptr, 0, "SetAppCompatStringPointer", "dxgi proxy: lazily forwarded 20/20 exports"},
    {"winmm", 180, nullptr, 0, "timeGetTime", "winmm proxy: lazily forwarded 180/180 exports"},
};
static const CExport* rowOf(const Flavour& f, const std::string& name) {
    for (int i = 0; i < f.rows; ++i) if (name == f.table[i].name) return &f.table[i];
    return nullptr;
}

// ══ modules: export tables read as the loader reads them ═════════════════════════════════════════════════════════
static fs::path g_dir;                 // <exe folder>\proxyfx: ours\ holds the proxies, system32\ the stand-ins
static IMAGE_EXPORT_DIRECTORY* exportDir(HMODULE m) {
    auto b = reinterpret_cast<BYTE*>(m);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(b + reinterpret_cast<IMAGE_DOS_HEADER*>(b)->e_lfanew);
    return reinterpret_cast<IMAGE_EXPORT_DIRECTORY*>(b + nt->OptionalHeader.DataDirectory[0].VirtualAddress);
}
struct Export { std::string name; DWORD ordinal; void* fn; char* nameAt; };
static std::vector<Export> exportsOf(HMODULE m) {
    auto b = reinterpret_cast<BYTE*>(m);
    auto d = exportDir(m);
    std::vector<Export> out;
    for (DWORD i = 0; i < d->NumberOfNames; ++i) {
        char* n = reinterpret_cast<char*>(b + reinterpret_cast<DWORD*>(b + d->AddressOfNames)[i]);
        const WORD o = reinterpret_cast<WORD*>(b + d->AddressOfNameOrdinals)[i];
        if (!strncmp(n, "g_fx", 4)) continue;
        out.push_back({n, d->Base + o, b + reinterpret_cast<DWORD*>(b + d->AddressOfFunctions)[o], n});
    }
    return out;
}
// Usable while the loader is still mapping the module, and it allocates nothing.
static void* exportAt(HMODULE m, const char* name) {
    auto b = reinterpret_cast<BYTE*>(m);
    auto d = exportDir(m);
    for (DWORD i = 0; i < d->NumberOfNames; ++i)
        if (!strcmp(reinterpret_cast<char*>(b + reinterpret_cast<DWORD*>(b + d->AddressOfNames)[i]), name))
            return b + reinterpret_cast<DWORD*>(b + d->AddressOfFunctions)[reinterpret_cast<WORD*>(b + d->AddressOfNameOrdinals)[i]];
    return nullptr;
}

// ══ calling ══════════════════════════════════════════════════════════════════════════════════════════════════════
struct Result { uint64_t rax = 0; DWORD fault = 0; uint64_t at = 0; };
static FxArgs argsFor(int salt) {
    FxArgs a{};
    for (int i = 0; i < 4; ++i) a.gp[i] = 0xA100000000000000ull + (static_cast<uint64_t>(i + 1) << 40) + 0x81230000u + salt * 16 + i;
    for (int i = 0; i < 4; ++i) a.stack[i] = 0xB200000000000000ull + (static_cast<uint64_t>(i + 1) << 40) + 0x91230000u + salt * 16 + i;
    for (int i = 0; i < 4; ++i) { a.xmm[i][0] = 0xC300000000000000ull + salt * 16 + i; a.xmm[i][1] = 0xD400000000000000ull + salt * 16 + i; }
    return a;
}
static int note(EXCEPTION_POINTERS* e, Result* r) {
    r->fault = e->ExceptionRecord->ExceptionCode;
    r->at = reinterpret_cast<uint64_t>(e->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_EXECUTE_HANDLER;
}
static void callInto(void* fn, FxArgs* a, Result* r) {
    __try { FxCall(fn, a); r->rax = a->rax; } __except (note(GetExceptionInformation(), r)) {}
}
static Result call(void* fn, int salt = 1) {
    FxArgs a = argsFor(salt);
    Result r;
    callInto(fn, &a, &r);
    return r;
}
static std::string show(const Result& r) { return r.fault ? "fault " + hex(r.fault) + " at " + hex(r.at) : hex(r.rax); }

// ══ the loader's notifications: what a compatibility layer hooks ═════════════════════════════════════════════════
struct LdrName { USHORT len, max; wchar_t* s; };
struct LdrData { ULONG flags; const LdrName* full; const LdrName* base; void* dllBase; ULONG size; };
using LdrFn = void(CALLBACK*)(ULONG reason, const LdrData* data, void* ctx);
static std::atomic<bool> g_onMapSet{false};
static std::function<void(const std::wstring& path, HMODULE m)> g_onMap;   // runs under the loader lock
static void CALLBACK onLdr(ULONG reason, const LdrData* d, void*) {
    if (reason == 1 && g_onMapSet.load()) g_onMap(std::wstring(d->full->s, d->full->len / 2), static_cast<HMODULE>(d->dllBase));
}
static void hookMap(std::function<void(const std::wstring&, HMODULE)> f) {
    g_onMapSet = false;
    g_onMap = std::move(f);
    g_onMapSet = static_cast<bool>(g_onMap);
}

// ══ one proxy, freshly loaded ════════════════════════════════════════════════════════════════════════════════════
static HMODULE loadedAt(const fs::path& p) {
    HMODULE m = nullptr;
    return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, p.c_str(), &m) ? m : nullptr;
}
static void unload(const fs::path& p) { for (int i = 0; i < 4000; ++i) { HMODULE m = loadedAt(p); if (!m) return; FreeLibrary(m); } }

struct Proxy {
    const Flavour& f;
    fs::path oursPath, realPath;
    HMODULE ours = nullptr;
    FxProxyCtl* ctl = nullptr;
    explicit Proxy(const Flavour& fl, bool ready = true, const fs::path& sys = g_dir / "system32")
        : f(fl), oursPath(g_dir / "ours" / (std::string(fl.name) + ".dll")), realPath(sys / (std::string(fl.name) + ".dll")) {
        ours = LoadLibraryW(oursPath.c_str());
        ctl = ours ? static_cast<FxProxyCtl*>(exportAt(ours, "g_fxProxy")) : nullptr;
        check(std::string(fl.name) + ": the fixture loads", ctl != nullptr, num(GetLastError()));
        if (!ctl) { printf("no fixture, nothing to test\n"); exit(1); }
        setSystem(sys);
        if (ready) ctl->markCrtReady();
    }
    ~Proxy() { hookMap(nullptr); unload(oursPath); unload(realPath); }
    void setSystem(const fs::path& p) { wcscpy_s(ctl->systemDir, p.c_str()); }
    void* fn(const char* n = nullptr) { return exportAt(ours, n ? n : f.probe); }
    HMODULE real() { return loadedAt(realPath); }
    FxRealCall* seen() { HMODULE m = real(); return m ? static_cast<FxRealCall*>(exportAt(m, "g_fxReal")) : nullptr; }
    // The stand-in, loaded by the test itself so its answer can be set before the proxy's first call.
    FxRealCall* preload(uint64_t answer) { LoadLibraryW(realPath.c_str()); auto s = seen(); if (s) s->answer = answer; return s; }
    long long calls() { auto s = seen(); return s ? s->calls : 0; }
    uint64_t refused(const char* n = nullptr) { auto r = rowOf(f, n ? n : f.probe); return r ? r->refused : 0; }
    uint64_t width(uint64_t v, const char* n = nullptr) { auto r = rowOf(f, n ? n : f.probe); return r && r->width == 'd' ? static_cast<uint32_t>(v) : v; }
    uint64_t got(const Result& r, const char* n = nullptr) { return width(r.rax, n); }
};
static std::string tag(const Flavour& f, const char* what) { return std::string(f.name) + ": " + what; }

// ══ every export reaches its own function, with what it was given ════════════════════════════════════════════════
constexpr uint64_t kAnswer = 0x7766554433221100ull;
static void testEveryExport(const Flavour& f) {
    Proxy p(f);
    check(tag(f, "nothing of the real DLL is touched before the first call"), !p.real() && !p.ctl->dirAsks);
    FxRealCall* s = p.preload(kAnswer);
    if (!s) { check(tag(f, "the stand-in loads"), false, num(GetLastError())); return; }
    std::map<std::string, Export> real;
    for (auto& e : exportsOf(p.real())) real[e.name] = e;
    const auto ours = exportsOf(p.ours);
    check(tag(f, "the proxy has every export by name"), static_cast<int>(ours.size()) == f.exports && real.size() == ours.size(), num(ours.size()));

    int salt = 0;
    std::string wrongFn, wrongArg, wrongAns, wrongOrd, unknown;
    for (const auto& e : ours) {
        // Twice: the first through the resolver, the second straight through.
        if (p.ctl->slots) memset(p.ctl->slots, 0, sizeof(uintptr_t) * p.ctl->slotCount);
        for (int pass = 0; pass < 2; ++pass) {
            const FxArgs a = argsFor(++salt);
            const LONG64 before = s->calls;
            const Result r = call(e.fn, salt);
            const std::string at = " " + e.name + (pass ? "(again)" : "(first)");
            if (s->calls != before + 1 || s->fn != reinterpret_cast<uint64_t>(real[e.name].fn)) { wrongFn += at; continue; }
            if (p.got(r, e.name.c_str()) != p.width(kAnswer, e.name.c_str())) wrongAns += at + "=" + show(r);
            const CExport* row = rowOf(f, e.name);
            if (f.table && !row) { unknown += at; continue; }
            const int n = row ? static_cast<int>(strlen(row->args)) : 8;
            for (int i = 0; i < n; ++i) {
                const uint64_t want = i < 4 ? a.gp[i] : a.stack[i - 4], have = i < 4 ? s->gp[i] : s->stack[i - 4];
                const bool ok = row && row->args[i] == 'd' ? static_cast<uint32_t>(want) == static_cast<uint32_t>(have) : want == have;
                if (!ok) wrongArg += at + "#" + num(i + 1) + "=" + hex(have);
            }
            if (!row && memcmp(a.xmm, s->xmm, sizeof a.xmm)) wrongArg += at + " xmm";
        }
        if (GetProcAddress(p.ours, MAKEINTRESOURCEA(e.ordinal)) != e.fn || real[e.name].ordinal != e.ordinal) wrongOrd += " " + e.name;
    }
    check(tag(f, "each export reaches the function of its own name"), wrongFn.empty(), wrongFn);
    check(tag(f, "each argument arrives whole"), wrongArg.empty(), wrongArg);
    check(tag(f, "each answer comes back"), wrongAns.empty(), wrongAns);
    check(tag(f, "each export is found by its ordinal"), wrongOrd.empty(), wrongOrd);
    check(tag(f, "each C forwarder has its arguments listed here"), unknown.empty(), unknown);
    check(tag(f, "the resolver runs on an aligned stack"), p.ctl->dirAsks > 0 && !p.ctl->badStack, num(p.ctl->badStack));
    check(tag(f, "the log says once that the real DLL is loaded"), p.ctl->logCount('I', f.loaded) == 1 && p.ctl->logCount(0, "") == 1, p.ctl->logText());
}

// ══ called before the proxy's C runtime exists ═══════════════════════════════════════════════════════════════════
static void testBeforeTheCrt(const Flavour& f) {
    // The loader maps the proxy, tells its listeners, and only then runs its entry point.
    const fs::path ours = g_dir / "ours" / (std::string(f.name) + ".dll");
    int mapped = 0;
    LONG attached = -1, asks = -1;
    std::vector<Result> early(exportsOf(LoadLibraryW(ours.c_str())).size());
    std::vector<std::string> names;
    for (auto& e : exportsOf(loadedAt(ours))) names.push_back(e.name);
    unload(ours);
    hookMap([&](const std::wstring& path, HMODULE m) {
        if (_wcsicmp(path.c_str(), ours.c_str())) return;
        ++mapped;
        auto ctl = static_cast<FxProxyCtl*>(exportAt(m, "g_fxProxy"));
        wcscpy_s(ctl->systemDir, (g_dir / "system32").c_str());
        for (size_t i = 0; i < names.size(); ++i) early[i] = call(exportAt(m, names[i].c_str()));
        attached = ctl->attached;
        asks = ctl->dirAsks;
    });
    Proxy p(f, false);
    hookMap(nullptr);
    std::string bad;
    for (size_t i = 0; i < names.size(); ++i)
        if (early[i].fault || p.got(early[i], names[i].c_str()) != p.refused(names[i].c_str())) bad += " " + names[i] + "=" + show(early[i]);
    check(tag(f, "setup: called while it was mapped, before its entry point"), mapped == 1 && attached == 0 && p.ctl->attached == 1);
    check(tag(f, "a call before the C runtime answers that it failed"), bad.empty(), bad);
    check(tag(f, "and looks for nothing"), asks == 0 && !p.real());
    check(tag(f, "and is counted"), *p.ctl->preCrtCalls == static_cast<LONG>(names.size()), num(*p.ctl->preCrtCalls));

    // The runtime is up, but the entry point has not said so yet.
    const Result still = call(p.fn());
    check(tag(f, "a call before the latch is refused too"), !still.fault && p.got(still) == p.refused() && !p.ctl->dirAsks, show(still));
    check(tag(f, "and no line is written for it"), p.ctl->logCount(0, "") == 0, p.ctl->logText());

    p.ctl->markCrtReady();
    FxRealCall* s = p.preload(kAnswer);
    bad.clear();
    for (auto& n : names) { const Result r = call(p.fn(n.c_str())); if (r.fault || p.got(r, n.c_str()) != p.width(kAnswer, n.c_str())) bad += " " + n + "=" + show(r); }
    check(tag(f, "once it is up, each export that was refused forwards"), bad.empty() && s && s->calls == static_cast<LONG64>(names.size()), bad);
    check(tag(f, "and those are not counted"), *p.ctl->preCrtCalls == static_cast<LONG>(names.size()) + 1, num(*p.ctl->preCrtCalls));
}

// ══ called back while it loads the real DLL ══════════════════════════════════════════════════════════════════════
static void testReentry(const Flavour& f) {
    Proxy p(f);
    int nested = 0;
    Result inner;
    uintptr_t attemptedInside = 9;
    LONG tidInside = 0;
    hookMap([&](const std::wstring& path, HMODULE m) {
        if (_wcsicmp(path.c_str(), p.realPath.c_str())) return;
        ++nested;
        static_cast<FxRealCall*>(exportAt(m, "g_fxReal"))->answer = kAnswer;
        tidInside = *p.ctl->resolvingTid;
        inner = call(p.fn());
        if (p.ctl->resolveAttempted) attemptedInside = *p.ctl->resolveAttempted;
    });
    const Result outer = call(p.fn());
    hookMap(nullptr);
    check(tag(f, "setup: called again from inside the load"), nested == 1 && tidInside == static_cast<LONG>(GetCurrentThreadId()));
    check(tag(f, "the call inside answers that it failed"), !inner.fault && p.got(inner) == p.refused(), show(inner));
    check(tag(f, "the call outside forwards"), !outer.fault && p.got(outer) == p.width(kAnswer) && p.calls() == 1, show(outer) + " calls " + num(p.calls()));
    check(tag(f, "and nobody is marked as resolving after it"), *p.ctl->resolvingTid == 0);
    if (p.ctl->resolveAttempted)
        check(tag(f, "the table is announced once it is full"), attemptedInside == 0 && *p.ctl->resolveAttempted == 1, num(attemptedInside));
    check(tag(f, "a later call forwards"), p.got(call(p.fn())) == p.width(kAnswer) && p.calls() == 2);
}

// Another thread that resolves at the same time leaves its own mark; this one's end does not take it away.
static void testReentryOfTwo(const Flavour& f) {
    Proxy p(f);
    hookMap([&](const std::wstring& path, HMODULE) { if (!_wcsicmp(path.c_str(), p.realPath.c_str())) InterlockedExchange(p.ctl->resolvingTid, 0x7ffffff0); });
    call(p.fn());
    hookMap(nullptr);
    check(tag(f, "another thread's mark is left alone"), *p.ctl->resolvingTid == 0x7ffffff0, num(*p.ctl->resolvingTid));
}

// ══ many threads make the first call ═════════════════════════════════════════════════════════════════════════════
static void testManyThreads(const Flavour& f) {
    Proxy p(f);
    hookMap([&](const std::wstring& path, HMODULE m) {
        if (_wcsicmp(path.c_str(), p.realPath.c_str())) return;
        static_cast<FxRealCall*>(exportAt(m, "g_fxReal"))->answer = kAnswer;
        Sleep(60);                     // hold the load, so the others arrive during it
    });
    const auto names = exportsOf(p.ours);
    constexpr int kThreads = 12;
    std::atomic<int> atGate{0};
    std::atomic<bool> go{false};
    Result res[kThreads];
    std::vector<std::thread> th;
    for (int i = 0; i < kThreads; ++i) th.emplace_back([&, i] {
        atGate.fetch_add(1);
        while (!go.load()) YieldProcessor();
        res[i] = call(names[i % names.size()].fn, i);
    });
    while (atGate.load() != kThreads) Sleep(1);
    go = true;
    for (auto& t : th) t.join();
    hookMap(nullptr);
    std::string bad;
    for (int i = 0; i < kThreads; ++i) {
        const char* n = names[i % names.size()].name.c_str();
        if (res[i].fault || p.got(res[i], n) != p.width(kAnswer, n)) bad += " " + num(i) + "=" + show(res[i]);
    }
    check(tag(f, "none of the threads that race for the first call is refused"), bad.empty() && p.calls() == kThreads, bad + " calls " + num(p.calls()));
    if (p.ctl->slots) check(tag(f, "and the race is one line in the log"), p.ctl->logCount(0, "") == 1, p.ctl->logText());
}

// A thread in some other DLL's entry point holds the loader lock and calls the proxy, while the first caller is on its
// way to loading the real DLL and so to that lock: a lock of the proxy's own would leave each waiting for the other.
static std::atomic<int> g_first{0}, g_inEntry{0};
static void* g_probeFn = nullptr;
static Result g_fromEntry;
// Bounded by the clock: a Sleep(1) can last a whole timer tick, so a count of them is no limit the watchdog can rely on.
static void waitFor(const std::atomic<int>& flag) {
    for (const ULONGLONG end = GetTickCount64() + 10000; !flag.load() && GetTickCount64() < end;) Sleep(1);
}
static void meetThere(std::atomic<int>& mine, const std::atomic<int>& other) {
    mine = 1;
    waitFor(other);
}
static void testFromAnEntryPoint(const Flavour& f, const Flavour& other) {
    Proxy p(f);
    const fs::path host = g_dir / "ours" / (std::string(other.name) + ".dll");
    g_first = g_inEntry = 0;
    g_probeFn = p.fn();
    g_fromEntry = {};
    p.ctl->onDirAsk = [] { if (!g_first.load()) meetThere(g_first, g_inEntry); };
    hookMap([&](const std::wstring& path, HMODULE m) {
        if (!_wcsicmp(path.c_str(), p.realPath.c_str())) static_cast<FxRealCall*>(exportAt(m, "g_fxReal"))->answer = kAnswer;
        if (!_wcsicmp(path.c_str(), host.c_str()))
            static_cast<FxProxyCtl*>(exportAt(m, "g_fxProxy"))->onAttach = [] { meetThere(g_inEntry, g_first); g_fromEntry = call(g_probeFn); };
    });
    Result first;
    std::thread a([&] { first = call(g_probeFn); });
    waitFor(g_first);   // a thread takes the loader lock to start, so one started while b holds it would never get here
    std::thread b([&] { LoadLibraryW(host.c_str()); });
    a.join();
    b.join();
    hookMap(nullptr);
    check(tag(f, "setup: both were under way at once"), g_first.load() == 1 && g_inEntry.load() == 1);
    check(tag(f, "a call from another DLL's entry point does not wait for the first caller"),
          p.got(first) == p.width(kAnswer) && p.got(g_fromEntry) == p.width(kAnswer) && p.calls() == 2, show(first) + " / " + show(g_fromEntry));
    unload(host);
}

// ══ the real DLL cannot be had ═══════════════════════════════════════════════════════════════════════════════════
// A C forwarder answers its failure value; a thunk jumps to 0, on purpose: a function with no known prototype has no
// failure value, and a made-up one would be believed.
static bool failsAsItShould(Proxy& p, const Result& r, const char* n = nullptr) {
    return p.f.table ? !r.fault && p.got(r, n) == p.refused(n) : r.fault == EXCEPTION_ACCESS_VIOLATION && r.at == 0;
}
static void testNoSystemDirectory(const Flavour& f) {
    Proxy p(f);
    p.ctl->systemDir[0] = 0;
    const Result r = call(p.fn());
    check(tag(f, "no System32 path: the call fails"), failsAsItShould(p, r) && !p.real(), show(r));
    check(tag(f, "no System32 path: an error is logged with its code"), p.ctl->logCount('E', "(err=5)") == 1 && p.ctl->logCount(0, "") == 1, p.ctl->logText());
    check(tag(f, "no System32 path: nobody is marked as resolving"), *p.ctl->resolvingTid == 0);
    p.setSystem(g_dir / "system32");
    p.preload(kAnswer);
    check(tag(f, "no System32 path: the next call tries again"), p.got(call(p.fn())) == p.width(kAnswer) && p.calls() == 1);
}
static void testNoRealDll(const Flavour& f) {
    const fs::path empty = g_dir / L"\u7cfb\u7d71 \u00e9";
    fs::create_directories(empty);
    Proxy p(f, true, empty);
    const Result r = call(p.fn());
    check(tag(f, "no real DLL: the call fails"), failsAsItShould(p, r), show(r));
    check(tag(f, "no real DLL: an error is logged with its code"), p.ctl->logCount('E', "(err=126)") == 1 && p.ctl->logCount(0, "") == 1, p.ctl->logText());
    if (f.table) check(tag(f, "no real DLL: the line has the path"), p.ctl->logCount('E', "\xe7\xb3\xbb\xe7\xb5\xb1 \xc3\xa9\\") == 1, p.ctl->logText());
    std::error_code ec;
    fs::copy_file(g_dir / "system32" / (std::string(f.name) + ".dll"), p.realPath, fs::copy_options::overwrite_existing, ec);
    p.preload(kAnswer);
    check(tag(f, "no real DLL: the next call tries again"), p.got(call(p.fn())) == p.width(kAnswer) && p.calls() == 1, ec.message());
    if (f.table) check(tag(f, "the line of a load has the path"), p.ctl->logCount('I', "\xe7\xb3\xbb\xe7\xb5\xb1 \xc3\xa9\\") == 1, p.ctl->logText());
    unload(p.realPath);
    fs::remove(p.realPath, ec);
}

// ══ a Windows without one of the functions ═══════════════════════════════════════════════════════════════════════
static void testAbsentExport(const Flavour& f) {
    Proxy p(f);
    p.preload(kAnswer);
    const auto real = exportsOf(p.real());
    const Export& gone = real[real.size() / 2];
    const Export& kept = real[real.size() / 2 + 1];
    DWORD old = 0;
    char* last = gone.nameAt + gone.name.size() - 1;
    VirtualProtect(last, 1, PAGE_READWRITE, &old);   // its last letter goes up a little: still sorted, no longer that name
    *last = static_cast<char>(*last + 1);
    const Result r = call(p.fn(gone.name.c_str()));
    check(tag(f, "a function this Windows lacks fails"), failsAsItShould(p, r, gone.name.c_str()) && p.calls() == 0, gone.name + " " + show(r));
    check(tag(f, "and the others forward"), p.got(call(p.fn(kept.name.c_str())), kept.name.c_str()) == p.width(kAnswer, kept.name.c_str()) && p.calls() == 1, kept.name);
    if (p.ctl->slots)
        check(tag(f, "and the log counts what was found"), p.ctl->logCount('I', ("forwarded " + num(f.exports - 1) + "/" + num(f.exports) + " exports").c_str()) == 1, p.ctl->logText());
}

// ══ found once, it is not looked for again ═══════════════════════════════════════════════════════════════════════
static void testResolvedOnce(const Flavour& f) {
    Proxy p(f);
    p.preload(kAnswer);
    const auto names = exportsOf(p.ours);
    for (auto& e : names) call(e.fn);
    const LONG asks = p.ctl->dirAsks;
    p.ctl->systemDir[0] = 0;
    std::string bad;
    for (auto& e : names) if (p.got(call(e.fn), e.name.c_str()) != p.width(kAnswer, e.name.c_str())) bad += " " + e.name;
    check(tag(f, "the real DLL is looked for once"), asks == 1 && p.ctl->dirAsks == 1, num(p.ctl->dirAsks));
    check(tag(f, "and every export is remembered"), bad.empty(), bad);
}

// A resolver that waits for itself hangs under the loader lock, which nothing in this process can undo.
static DWORD WINAPI watchdog(LPVOID) {
    Sleep(60000);
    printf("  FAIL  a call never came back\n%d checks, %d failure(s) (hung)\n", g_pass + g_fail + 1, g_fail + 1);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 3);
    return 0;
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
#ifdef __SANITIZE_ADDRESS__
    printf("asan: on\n");
    size_t negLen = 0;
    if (getenv_s(&negLen, nullptr, 0, "UE5_ASAN_NEGATIVE_CONTROL") == 0 && negLen > 0) {
        char* volatile p = new char[16];
        p[16] = 1;   // heap-buffer-overflow: ASan ends the process here
        delete[] p;
    }
#endif
    SetConsoleOutputCP(CP_UTF8);
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    g_dir = fs::path(exe).parent_path() / "proxyfx";
    CloseHandle(CreateThread(nullptr, 0, watchdog, nullptr, 0, nullptr));
    auto reg = reinterpret_cast<LONG(NTAPI*)(ULONG, LdrFn, void*, void**)>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "LdrRegisterDllNotification"));
    void* cookie = nullptr;
    check("setup: the loader's notifications", reg && reg(0, onLdr, nullptr, &cookie) == 0);
    for (const auto& f : kFlavours) {
        printf("%s\n", f.name);
        testEveryExport(f);
        testBeforeTheCrt(f);
        testReentry(f);
        testReentryOfTwo(f);
        testManyThreads(f);
        testFromAnEntryPoint(f, &f == kFlavours ? kFlavours[1] : kFlavours[0]);
        testNoSystemDirectory(f);
        testNoRealDll(f);
        testAbsentExport(f);
        testResolvedOnce(f);
    }
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail ? 1 : 0;
}
