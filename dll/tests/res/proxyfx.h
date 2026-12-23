#pragma once
// proxy_forward_test's blocks shared with its fixture DLLs (proxy_fixture.cpp, proxy_real_fixture.cpp, proxyfx*.asm).
// The .asm files address the fields by offset, so a field moves only together with them (the static_asserts).
#include <windows.h>
#include <cstddef>
#include <cstdint>

// What a stand-in for a System32 DLL saw in its last call, and what it answers. g_fxReal, exported.
struct FxRealCall {
    volatile LONG64 calls;        // 0
    uint64_t fn;                  // 8    the function that was reached
    uint64_t gp[4];               // 16   rcx rdx r8 r9
    uint64_t xmm[4][2];           // 48
    uint64_t stack[4];            // 112  arguments 5 to 8
    uint64_t answer;              // 144  returned in rax
};
static_assert(offsetof(FxRealCall, xmm) == 48 && offsetof(FxRealCall, stack) == 112 && offsetof(FxRealCall, answer) == 144);

// One call made by FxCall (proxyfx.asm, in the test).
struct FxArgs {
    uint64_t gp[4];               // 0
    uint64_t xmm[4][2];           // 32
    uint64_t stack[4];            // 96
    uint64_t rax;                 // 128  what came back
};
static_assert(offsetof(FxArgs, xmm) == 32 && offsetof(FxArgs, stack) == 96 && offsetof(FxArgs, rax) == 128);

// The test's hold on a proxy built as a fixture. g_fxProxy, exported and constant-initialised: the test writes it
// before the DLL's C runtime exists.
struct FxProxyCtl {
    wchar_t systemDir[MAX_PATH];  // what GetSystemDirectoryW answers the proxy; empty = it fails
    volatile LONG dirAsks;        // how often the proxy asked
    volatile LONG badStack;       // it asked with a misaligned stack
    volatile LONG attached;       // our DllMain ran
    void (*onAttach)();           // called from it, under the loader lock; set while the DLL is being mapped
    void (*onDirAsk)();           // called while the proxy asks for the System32 folder
    volatile LONG* crtReady;      // Lugner::g_crtReady, g_preCrtCalls, g_resolvingTid
    volatile LONG* preCrtCalls;
    volatile LONG* resolvingTid;
    void (*markCrtReady)();
    uintptr_t* slots;             // mProcs, or null for a proxy that has none
    int slotCount;
    uintptr_t* resolveAttempted;
    int (*logCount)(char level, const char* part);
    const char* (*logText)();
};
