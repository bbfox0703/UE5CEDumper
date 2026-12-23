// ============================================================
// Lugner — 琉古納 (偽裝專家 — Master of Disguise)
// ProxyVersion: version.dll forwarding proxy
//
// This file is only compiled for the version.dll proxy build
// target (UE5_PROXY_VERSION_BUILD). It loads the real
// version.dll from System32 and forwards all 17 exports to it.
//
// Exports are defined via ProxyVersion.def (module definition
// file) to avoid name conflicts with winver.h declarations.
// Internal functions use a Proxy_ prefix; the .def file maps
// them to the real export names.
//
// Why version.dll? Almost every Windows process loads it
// (via GetFileVersionInfo calls during DLL init, COM, etc.).
// This makes it far more reliable than dinput8.dll, which
// only loads for games that use DirectInput8.
//
// Usage: Place the built version.dll in the game's root folder
//        (next to the .exe). Windows loads it before System32's
//        copy via DLL search order. Meanwhile, our DllMain
//        auto-start thread starts the pipe server.
// ============================================================

#ifdef UE5_PROXY_VERSION_BUILD

#include <Windows.h>
#define LOG_CAT "PROXY"
#include "Sein.h"
#include "Lugner.h"
#include "Utf8Helpers.h"   // [A2-CRC-PATH-LS] a wide path is logged as UTF-8, never through a wide format

// Real version.dll handle — loaded on first call
static HMODULE g_realVersion = nullptr;

static HMODULE LoadRealVersion()
{
    if (g_realVersion) return g_realVersion;

    // ⛔ PRE-CRT GATE — before LoadLibraryW and before any LOG_*, both of which are unsafe
    // when one of our exports is entered before `_DllMainCRTStartup` has run: LoadLibraryW
    // would recurse into a still-held loader lock, and LOG_* mallocs on a heap that does not
    // exist yet (`HeapAlloc(NULL, …)` → AV in `ntdll!RtlAllocateHeap`). Returning null makes
    // each forwarder below answer its own documented failure value instead.
    //
    // ⚠ This one is NOT theoretical for version.dll, and it is the reason the gate is here
    // rather than only in the dxgi proxy: `AcGenral.dll` — the AppCompat shim engine, loaded
    // at module [5], ahead of msvcrt — STATICALLY IMPORTS version.dll
    // (GetFileVersionInfoSizeW / GetFileVersionInfoW / VerQueryValueW), and version.dll is
    // NOT a KnownDLL, so on a shimmed game the copy it binds to is OURS. Today that is
    // survivable: a static import is initialised before its dependent, so our DllMain has
    // run by the time AcGenral calls in. This gate is what stops that from being load-bearing.
    // See docs/audit-2026-08-26-dxgi-appcompat-crash.md §5.
    //
    // Nothing is latched — `g_realVersion` stays null, so the next call retries.
    if (!Lugner::CrtReady()) { Lugner::NotePreCrtCall(); return nullptr; }

    // ⛔ SAME-THREAD RE-ENTRY GATE. The LoadLibraryW below can re-enter this function on this
    // very thread: on a shimmed game the loader raises apphelp!SE_DllLoaded for the module
    // being loaded and AcGenral resolves the proxied name back to US — see
    // Lugner::ResolveReentry. Returning null makes the nested forwarder answer its
    // documented failure value; the outer call still resolves.
    Lugner::ResolveReentry guard;
    if (guard.reentered) return nullptr;

    // Build path to the real version.dll in System32
    wchar_t realPath[MAX_PATH] = {};
    if (!Lugner::SystemDllPath(L"version.dll", realPath, MAX_PATH)) {
        LOG_ERROR("Could not resolve the System32 path of version.dll (err=%lu) — refusing "
                  "to load rather than falling through to a drive-root-relative path.",
                  GetLastError());
        return nullptr;
    }

    g_realVersion = LoadLibraryW(realPath);
    if (!g_realVersion) {
        const DWORD err = GetLastError();   // before the conversion below can touch it
        LOG_ERROR("Failed to load real version.dll from %s (err=%lu)",
                  Utf8Helpers::EncodeUtf16(realPath, wcslen(realPath)).c_str(), err);
    } else {
        LOG_INFO("Loaded real version.dll: %s", Utf8Helpers::EncodeUtf16(realPath, wcslen(realPath)).c_str());
    }
    return g_realVersion;
}

// Helper: resolve a function from the real version.dll
static FARPROC RealProc(const char* name)
{
    HMODULE real = LoadRealVersion();
    return real ? GetProcAddress(real, name) : nullptr;
}

// ⚠ EVERY forwarder below caches with `static Fn fn = nullptr; if (!fn) fn = …`, NOT with
// `static auto fn = reinterpret_cast<Fn>(RealProc(…))`. This is required, not stylistic:
//
//   * A magic static evaluates its initialiser EXACTLY ONCE and latches the result forever.
//     RealProc can now legitimately return null on a first call — that is precisely what the
//     pre-CRT gate in LoadRealVersion does — and latching that null would leave the export
//     permanently dead for the life of the process, which is a worse failure than the crash
//     the gate removes.
//   * A magic static also drags in the CRT's thread-safe-init machinery
//     (`_Init_thread_header` / `_Init_thread_footer`), which is exactly the kind of CRT
//     global state that is not ready on the path this gate exists to survive.
//
// The retry is unsynchronised on purpose: two racers call GetProcAddress on the same module
// for the same name and write the SAME pointer, so the work is idempotent and the worst case
// is doing it twice — the same argument Lugner_Winmm.cpp's resolver makes.

// ── Forwarded exports (17 total) ─────────────────────────────
// Internal names use Proxy_ prefix; ProxyVersion.def maps them
// to the real export names (GetFileVersionInfoA, etc.).

// --- GetFileVersionInfo family ---

extern "C" BOOL WINAPI Proxy_GetFileVersionInfoA(
    LPCSTR lptstrFilename, DWORD dwHandle, DWORD dwLen, LPVOID lpData)
{
    using Fn = BOOL(WINAPI*)(LPCSTR, DWORD, DWORD, LPVOID);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("GetFileVersionInfoA"));
    return fn ? fn(lptstrFilename, dwHandle, dwLen, lpData) : FALSE;
}

extern "C" BOOL WINAPI Proxy_GetFileVersionInfoW(
    LPCWSTR lptstrFilename, DWORD dwHandle, DWORD dwLen, LPVOID lpData)
{
    using Fn = BOOL(WINAPI*)(LPCWSTR, DWORD, DWORD, LPVOID);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("GetFileVersionInfoW"));
    return fn ? fn(lptstrFilename, dwHandle, dwLen, lpData) : FALSE;
}

extern "C" DWORD WINAPI Proxy_GetFileVersionInfoSizeA(
    LPCSTR lptstrFilename, LPDWORD lpdwHandle)
{
    using Fn = DWORD(WINAPI*)(LPCSTR, LPDWORD);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("GetFileVersionInfoSizeA"));
    return fn ? fn(lptstrFilename, lpdwHandle) : 0;
}

extern "C" DWORD WINAPI Proxy_GetFileVersionInfoSizeW(
    LPCWSTR lptstrFilename, LPDWORD lpdwHandle)
{
    using Fn = DWORD(WINAPI*)(LPCWSTR, LPDWORD);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("GetFileVersionInfoSizeW"));
    return fn ? fn(lptstrFilename, lpdwHandle) : 0;
}

// --- GetFileVersionInfoEx family (Vista+) ---

extern "C" BOOL WINAPI Proxy_GetFileVersionInfoExA(
    DWORD dwFlags, LPCSTR lpwstrFilename, DWORD dwHandle, DWORD dwLen, LPVOID lpData)
{
    using Fn = BOOL(WINAPI*)(DWORD, LPCSTR, DWORD, DWORD, LPVOID);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("GetFileVersionInfoExA"));
    return fn ? fn(dwFlags, lpwstrFilename, dwHandle, dwLen, lpData) : FALSE;
}

extern "C" BOOL WINAPI Proxy_GetFileVersionInfoExW(
    DWORD dwFlags, LPCWSTR lpwstrFilename, DWORD dwHandle, DWORD dwLen, LPVOID lpData)
{
    using Fn = BOOL(WINAPI*)(DWORD, LPCWSTR, DWORD, DWORD, LPVOID);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("GetFileVersionInfoExW"));
    return fn ? fn(dwFlags, lpwstrFilename, dwHandle, dwLen, lpData) : FALSE;
}

extern "C" DWORD WINAPI Proxy_GetFileVersionInfoSizeExA(
    DWORD dwFlags, LPCSTR lpwstrFilename, LPDWORD lpdwHandle)
{
    using Fn = DWORD(WINAPI*)(DWORD, LPCSTR, LPDWORD);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("GetFileVersionInfoSizeExA"));
    return fn ? fn(dwFlags, lpwstrFilename, lpdwHandle) : 0;
}

extern "C" DWORD WINAPI Proxy_GetFileVersionInfoSizeExW(
    DWORD dwFlags, LPCWSTR lpwstrFilename, LPDWORD lpdwHandle)
{
    using Fn = DWORD(WINAPI*)(DWORD, LPCWSTR, LPDWORD);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("GetFileVersionInfoSizeExW"));
    return fn ? fn(dwFlags, lpwstrFilename, lpdwHandle) : 0;
}

// --- GetFileVersionInfoByHandle (undocumented, but exported) ---
//
// In no SDK header. Read from KernelBase's code: it stores the block it allocates through the third argument and the
// block's size through the fourth, so both are pointers. [PROXY-BYHANDLE-PTR-2026-12-22]

extern "C" BOOL WINAPI Proxy_GetFileVersionInfoByHandle(
    DWORD dwFlags, HANDLE hFile, LPVOID* lplpData, PDWORD pdwLen)
{
    using Fn = BOOL(WINAPI*)(DWORD, HANDLE, LPVOID*, PDWORD);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("GetFileVersionInfoByHandle"));
    return fn ? fn(dwFlags, hFile, lplpData, pdwLen) : FALSE;
}

// --- VerQueryValue ---

extern "C" BOOL WINAPI Proxy_VerQueryValueA(
    LPCVOID pBlock, LPCSTR lpSubBlock, LPVOID* lplpBuffer, PUINT puLen)
{
    using Fn = BOOL(WINAPI*)(LPCVOID, LPCSTR, LPVOID*, PUINT);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("VerQueryValueA"));
    return fn ? fn(pBlock, lpSubBlock, lplpBuffer, puLen) : FALSE;
}

extern "C" BOOL WINAPI Proxy_VerQueryValueW(
    LPCVOID pBlock, LPCWSTR lpSubBlock, LPVOID* lplpBuffer, PUINT puLen)
{
    using Fn = BOOL(WINAPI*)(LPCVOID, LPCWSTR, LPVOID*, PUINT);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("VerQueryValueW"));
    return fn ? fn(pBlock, lpSubBlock, lplpBuffer, puLen) : FALSE;
}

// --- VerFindFile ---

extern "C" DWORD WINAPI Proxy_VerFindFileA(
    DWORD uFlags, LPCSTR szFileName, LPCSTR szWinDir, LPCSTR szAppDir,
    LPSTR szCurDir, PUINT puCurDirLen, LPSTR szDestDir, PUINT puDestDirLen)
{
    using Fn = DWORD(WINAPI*)(DWORD, LPCSTR, LPCSTR, LPCSTR, LPSTR, PUINT, LPSTR, PUINT);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("VerFindFileA"));
    return fn ? fn(uFlags, szFileName, szWinDir, szAppDir, szCurDir, puCurDirLen, szDestDir, puDestDirLen) : 0;
}

extern "C" DWORD WINAPI Proxy_VerFindFileW(
    DWORD uFlags, LPCWSTR szFileName, LPCWSTR szWinDir, LPCWSTR szAppDir,
    LPWSTR szCurDir, PUINT puCurDirLen, LPWSTR szDestDir, PUINT puDestDirLen)
{
    using Fn = DWORD(WINAPI*)(DWORD, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, PUINT, LPWSTR, PUINT);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("VerFindFileW"));
    return fn ? fn(uFlags, szFileName, szWinDir, szAppDir, szCurDir, puCurDirLen, szDestDir, puDestDirLen) : 0;
}

// --- VerInstallFile ---

extern "C" DWORD WINAPI Proxy_VerInstallFileA(
    DWORD uFlags, LPCSTR szSrcFileName, LPCSTR szDestFileName,
    LPCSTR szSrcDir, LPCSTR szDestDir, LPCSTR szCurDir,
    LPSTR szTmpFile, PUINT puTmpFileLen)
{
    using Fn = DWORD(WINAPI*)(DWORD, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPSTR, PUINT);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("VerInstallFileA"));
    return fn ? fn(uFlags, szSrcFileName, szDestFileName, szSrcDir, szDestDir, szCurDir, szTmpFile, puTmpFileLen) : 0;
}

extern "C" DWORD WINAPI Proxy_VerInstallFileW(
    DWORD uFlags, LPCWSTR szSrcFileName, LPCWSTR szDestFileName,
    LPCWSTR szSrcDir, LPCWSTR szDestDir, LPCWSTR szCurDir,
    LPWSTR szTmpFile, PUINT puTmpFileLen)
{
    using Fn = DWORD(WINAPI*)(DWORD, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, PUINT);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("VerInstallFileW"));
    return fn ? fn(uFlags, szSrcFileName, szDestFileName, szSrcDir, szDestDir, szCurDir, szTmpFile, puTmpFileLen) : 0;
}

// --- VerLanguageName ---

extern "C" DWORD WINAPI Proxy_VerLanguageNameA(DWORD wLang, LPSTR szLang, DWORD cchLang)
{
    using Fn = DWORD(WINAPI*)(DWORD, LPSTR, DWORD);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("VerLanguageNameA"));
    return fn ? fn(wLang, szLang, cchLang) : 0;
}

extern "C" DWORD WINAPI Proxy_VerLanguageNameW(DWORD wLang, LPWSTR szLang, DWORD cchLang)
{
    using Fn = DWORD(WINAPI*)(DWORD, LPWSTR, DWORD);
    static Fn fn = nullptr;
    if (!fn) fn = reinterpret_cast<Fn>(RealProc("VerLanguageNameW"));
    return fn ? fn(wLang, szLang, cchLang) : 0;
}

// Note: g_realVersion is never freed. FreeLibrary from DllMain
// detach is documented as undefined behavior (loader-lock deadlock
// risk). The OS reclaims the loaded version.dll automatically when
// the host process exits.

#endif // UE5_PROXY_VERSION_BUILD
