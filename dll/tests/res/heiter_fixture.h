#pragma once
// heiter_entry_test's hold on a DLL whose DllMain is Heiter.cpp's. g_fxHeiter, exported and constant-initialised: the
// test fills it in from the loader's notification, while the DLL is mapped and its entry point has not run.
#include <windows.h>
#include <atomic>
#include <cstdint>

struct HeiterFx {
    // ── set by the test; null or 0 means the real thing, or success ──
    void (*event)(const char* what);                  // every call the entry point makes, in order
    void (*log)(char level, const char* line);
    const wchar_t* (*host)(int nth);                  // the host's exe path, for the nth time it is asked
    void (*sleep)(DWORD ms);                          // null: no wait at all
    DWORD (*open)();                                  // the pipe probe's error, 0 = it opens
    DWORD (*wait)();                                  // the watch's error, 0 = an instance listens
    DWORD holderPid;                                  // who serves the pipe; 0 = cannot be read
    LONG failThreads;                                 // bit n: the nth CreateThread fails
    LONG failMutex, failPin, failSelfName;
    const wchar_t* mutexSuffix;                       // keeps one block's proxies apart from the next one's
    bool (*startPipe)();
    bool (*autoStart)();
    void (*lockStart)();
    int32_t landState;                                // Land::YieldState
    bool anyCopyToRetire;
    bool throwInStart, throwInSweep;
    // ── of the DLL ──
    std::atomic<bool>* shutdown;                      // Tot::g_shutdown
    std::atomic<bool>* isPlugin;                      // g_isCEPlugin
    HMODULE* self;                                    // g_hDllModule
    volatile LONG* crtReady;                          // Lugner's latch and count, proxy flavour
    volatile LONG* preCrtCalls;
    volatile int32_t* state;                          // the mailbox's initState
};
