// [CPP-TEST-TARGET-GAP-2026-11-23] A DLL whose entry point is Heiter.cpp's, for heiter_entry_test: DllMain, the
// auto-start thread, the watch on a held pipe and the log sweep run as they ship, under the real loader.
//
// WHAT IS FAKED
//   What they call: Sein, the mailbox poller, the pipe start and the scan, MinHook's held block, Land -- each an event
//   the test reads in order. The Win32 calls whose answer a block chooses: the host's path, the pipe probe and watch, a
//   thread, mutex or pin that fails. Sleep, so a wait of a second or of five minutes takes no time.
#include "heiter_fixture.h"
#include "../../src/Utf8Helpers.h"

#include <stdarg.h>
#include <stdio.h>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>

extern "C" __declspec(dllexport) extern HeiterFx g_fxHeiter;
static void Ev(const std::string& s) { if (g_fxHeiter.event) g_fxHeiter.event(s.c_str()); }

static DWORD WINAPI FxGetModuleFileNameW(HMODULE m, LPWSTR out, DWORD cch) {
    static LONG asked = 0;
    if (m) {
        if (g_fxHeiter.failSelfName) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
        return GetModuleFileNameW(m, out, cch);
    }
    const wchar_t* p = g_fxHeiter.host ? g_fxHeiter.host(InterlockedIncrement(&asked)) : nullptr;
    if (!p) return GetModuleFileNameW(m, out, cch);
    wcsncpy_s(out, cch, p, _TRUNCATE);
    return static_cast<DWORD>(wcslen(out));
}
// The unused ones: one flavour asks for the mutex, the other for the pipe.
static HANDLE WINAPI FxCreateThread(LPSECURITY_ATTRIBUTES a, SIZE_T s, LPTHREAD_START_ROUTINE f, LPVOID p, DWORD fl, LPDWORD id) {
    static LONG nth = 0;
    const LONG n = InterlockedIncrement(&nth) - 1;
    Ev("thread " + std::to_string(n));
    if (g_fxHeiter.failThreads & (1 << n)) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return nullptr; }
    return CreateThread(a, s, f, p, fl, id);
}
[[maybe_unused]] static HANDLE WINAPI FxCreateMutexW(LPSECURITY_ATTRIBUTES a, BOOL own, LPCWSTR name) {
    std::wstring n(name);
    Ev("mutex " + Utf8Helpers::EncodeUtf16(n.c_str(), n.size()));
    if (g_fxHeiter.failMutex) { SetLastError(ERROR_ACCESS_DENIED); return nullptr; }
    if (g_fxHeiter.mutexSuffix) n += g_fxHeiter.mutexSuffix;
    return CreateMutexW(a, own, n.c_str());
}
static BOOL WINAPI FxGetModuleHandleExW(DWORD flags, LPCWSTR name, HMODULE* out) {
    Ev("pin");
    if (g_fxHeiter.failPin) { SetLastError(ERROR_MOD_NOT_FOUND); return FALSE; }
    return GetModuleHandleExW(flags, name, out);
}
[[maybe_unused]] static HANDLE WINAPI FxCreateFileW(LPCWSTR name, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t) {
    Ev("open");
    if (!g_fxHeiter.open) return CreateFileW(name, acc, share, sa, disp, fl, t);
    const DWORD err = g_fxHeiter.open();
    if (!err) return CreateEventW(nullptr, TRUE, FALSE, nullptr);
    SetLastError(err);
    return INVALID_HANDLE_VALUE;
}
[[maybe_unused]] static BOOL WINAPI FxGetNamedPipeServerProcessId(HANDLE h, PULONG pid) {
    if (!g_fxHeiter.open) return GetNamedPipeServerProcessId(h, pid);
    *pid = g_fxHeiter.holderPid;
    return g_fxHeiter.holderPid != 0;
}
[[maybe_unused]] static BOOL WINAPI FxWaitNamedPipeW(LPCWSTR name, DWORD ms) {
    if (!g_fxHeiter.wait) return WaitNamedPipeW(name, ms);
    const DWORD err = g_fxHeiter.wait();
    SetLastError(err);
    return err == 0;
}
static VOID WINAPI FxSleep(DWORD ms) {
    Ev("sleep " + std::to_string(ms));
    if (g_fxHeiter.sleep) g_fxHeiter.sleep(ms);
}

#define GetModuleFileNameW FxGetModuleFileNameW
#define CreateThread FxCreateThread
#define CreateMutexW FxCreateMutexW
#define GetModuleHandleExW FxGetModuleHandleExW
#define CreateFileW FxCreateFileW
#define GetNamedPipeServerProcessId FxGetNamedPipeServerProcessId
#define WaitNamedPipeW FxWaitNamedPipeW
#define Sleep FxSleep
#include "../../src/Heiter.cpp"  // NOLINT -- its DllMain is this DLL's entry point
#undef GetModuleFileNameW
#undef CreateThread
#undef CreateMutexW
#undef GetModuleHandleExW
#undef CreateFileW
#undef GetNamedPipeServerProcessId
#undef WaitNamedPipeW
#undef Sleep

extern "C" __declspec(dllexport) Mimic::MailboxData g_invokeMailbox = {};
HeiterFx g_fxHeiter = {
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 0, 0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr, 0, false, false, false,
    &Tot::g_shutdown, &g_isCEPlugin, &g_hDllModule,
#ifdef UE5_PROXY_BUILD
    &Lugner::g_crtReady, &Lugner::g_preCrtCalls,
#else
    nullptr, nullptr,
#endif
    &g_invokeMailbox.initState,
};

static void LogV(char level, const char* fmt, va_list ap) {
    std::string line(4096, '\0');
    line.resize(static_cast<size_t>(vsnprintf(line.data(), line.size(), fmt, ap)));
    if (g_fxHeiter.log) g_fxHeiter.log(level, line.c_str());
}
namespace Sein {
void Info(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); LogV('I', fmt, ap); va_end(ap); }
void Error(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); LogV('E', fmt, ap); va_end(ap); }
void Warn(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); LogV('W', fmt, ap); va_end(ap); }
void Debug(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); LogV('D', fmt, ap); va_end(ap); }
bool Init() { Ev("log opened"); return true; }
void InitProcessMirror(const std::wstring& n) { Ev("mirror " + Utf8Helpers::EncodeUtf16(n.c_str(), n.size())); }
void RunRetentionSweep() {
    Ev("sweep");
    if (g_fxHeiter.throwInSweep) throw std::runtime_error("a folder went away");
}
}  // namespace Sein
namespace BuildStamp { const char* VersionString() { return "9.9.9.9 test"; } }
namespace Mimic { void StartThread() { Ev("poller"); } }
namespace Stark { void HoldTrampolineBlock() { Ev("hold"); } }
namespace Land {
YieldState State() { return static_cast<YieldState>(g_fxHeiter.landState); }
bool AnyCopyToRetire() { return g_fxHeiter.anyCopyToRetire; }
std::unique_lock<std::mutex> LockStart() {
    static std::mutex m;
    Ev("start lock");
    if (g_fxHeiter.lockStart) g_fxHeiter.lockStart();
    return std::unique_lock<std::mutex>(m);
}
}  // namespace Land
static bool Start(const char* what, bool (*answer)()) {
    Ev(what);
    if (g_fxHeiter.throwInStart) throw std::runtime_error("out of memory");
    return !answer || answer();
}
bool UE5_StartPipeServer() { return Start("start pipe", g_fxHeiter.startPipe); }
bool UE5_AutoStartBlocking() { return Start("auto-start", g_fxHeiter.autoStart); }
