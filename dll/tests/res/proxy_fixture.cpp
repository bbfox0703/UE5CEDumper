// [CPP-TEST-TARGET-GAP-2026-11-23] One of the four proxy DLLs, built for proxy_forward_test: the product's forwarders
// (Lugner*.cpp), thunks (.asm) and export map (.def less our own exports), with none of the dumper behind them.
//
// WHAT IS FAKED
//   GetSystemDirectoryW, so "System32" is the test's folder and can be missing; it also overwrites every volatile
//   register, which any callee may. Sein: it allocates before it formats, as the real one does, so a line logged before
//   the C runtime is up faults here too. DllMain leaves the CRT-ready latch to the test (Heiter sets it in the product).
#include "proxyfx.h"

#include <wchar.h>

extern "C" bool FxTrash();
extern "C" __declspec(dllexport) FxProxyCtl g_fxProxy = {};

static UINT WINAPI FxGetSystemDirectoryW(LPWSTR out, UINT cch) {
    InterlockedIncrement(&g_fxProxy.dirAsks);
    if (g_fxProxy.onDirAsk) g_fxProxy.onDirAsk();
    const UINT n = static_cast<UINT>(wcslen(g_fxProxy.systemDir));
    if (n && n < cch) wmemcpy(out, g_fxProxy.systemDir, n + 1);
    if (!n) SetLastError(ERROR_ACCESS_DENIED);
    if (!FxTrash()) InterlockedIncrement(&g_fxProxy.badStack);
    return n < cch ? n : n + 1;
}

#define GetSystemDirectoryW FxGetSystemDirectoryW
#if defined(UE5_PROXY_VERSION_BUILD)
#include "../../src/Lugner.cpp"  // NOLINT -- the forwarders are this DLL's subject
#elif defined(UE5_PROXY_DINPUT8_BUILD)
#include "../../src/Lugner_Dinput8.cpp"  // NOLINT
#elif defined(UE5_PROXY_DXGI_BUILD)
#include "../../src/Lugner_Dxgi.cpp"  // NOLINT
#elif defined(UE5_PROXY_WINMM_BUILD)
#include "../../src/Lugner_Winmm.cpp"  // NOLINT
#else
#error "one UE5_PROXY_*_BUILD per fixture"
#endif
#undef GetSystemDirectoryW

#include <stdarg.h>
#include <stdio.h>
#include <mutex>
#include <string>
#include <vector>

static std::vector<std::string>* g_lines = nullptr;
static SRWLOCK g_lineLock = SRWLOCK_INIT;
static void Log(char level, const char* fmt, va_list ap) {
    std::string line(1024, '\0');
    line.resize(static_cast<size_t>(vsnprintf(line.data(), line.size(), fmt, ap)));
    AcquireSRWLockExclusive(&g_lineLock);
    if (!g_lines) g_lines = new std::vector<std::string>();
    g_lines->push_back(std::string(1, level) + " " + line);
    ReleaseSRWLockExclusive(&g_lineLock);
}
namespace Sein {
void Info(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Log('I', fmt, ap); va_end(ap); }
void Error(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Log('E', fmt, ap); va_end(ap); }
void Warn(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Log('W', fmt, ap); va_end(ap); }
void Debug(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Log('D', fmt, ap); va_end(ap); }
}  // namespace Sein

static int LogCount(char level, const char* part) {
    AcquireSRWLockShared(&g_lineLock);
    int n = 0;
    if (g_lines) for (const auto& l : *g_lines) n += (!level || l[0] == level) && l.find(part) != std::string::npos;
    ReleaseSRWLockShared(&g_lineLock);
    return n;
}
static const char* LogText() {
    static std::string s;
    s.clear();
    if (g_lines) for (const auto& l : *g_lines) s += "\n        " + l;
    return s.c_str();
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_fxProxy.crtReady = &Lugner::g_crtReady;
        g_fxProxy.preCrtCalls = &Lugner::g_preCrtCalls;
        g_fxProxy.resolvingTid = &Lugner::g_resolvingTid;
        g_fxProxy.markCrtReady = [] { Lugner::MarkCrtReady(); };
        g_fxProxy.logCount = LogCount;
        g_fxProxy.logText = LogText;
#if defined(UE5_PROXY_DXGI_BUILD) || defined(UE5_PROXY_WINMM_BUILD)
        g_fxProxy.slots = mProcs;
        g_fxProxy.slotCount = static_cast<int>(sizeof mProcs / sizeof mProcs[0]);
        g_fxProxy.resolveAttempted = &mResolveAttempted;
#endif
        InterlockedExchange(&g_fxProxy.attached, 1);
        if (g_fxProxy.onAttach) g_fxProxy.onAttach();
    }
    return TRUE;
}
