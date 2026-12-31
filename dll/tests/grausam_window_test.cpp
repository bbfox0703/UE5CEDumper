// grausam_window_test.cpp
// UE5CEDumper — the foreground lock (Grausam.cpp): its windows, its three hooks, and switching it on and off.
//
// The first cases are DLL LOW L10, second half: Grausam must RE-SUBCLASS the game window
// after the window is destroyed and recreated.
//
// WHY THIS EXISTS RATHER THAN A GAME SESSION
//   The row says "destroy and recreate the game window with a fullscreen toggle, with the
//   foreground lock enabled". That is a GAME PROCEDURE, not the claim. The claim is
//   Grausam's own state machine plus four ordinary Win32 calls over REAL HWNDs:
//     * one cached std::atomic<HWND>            (Grausam.cpp g_gameWindow)
//     * one invalidation predicate               `if (!gw || !::IsWindow(gw))`
//     * a non-blocking try_lock re-subclass      (so the hot hook never blocks)
//     * a GetPropW double-subclass guard         (SubclassEnumProc)
//   Nothing about Unreal, a GPU or a swapchain is asserted. A fullscreen toggle is just
//   one way to make IsWindow() go false; DestroyWindow is another, and it is the one a
//   test can drive deterministically.
//
// WHY IT #includes THE .cpp
//   HookedGetForegroundWindow, SubclassProc, SubclassAllGameWindows, g_gameWindow and
//   g_enabled all live in Grausam.cpp's ANONYMOUS namespace — deliberately, they are not
//   API. Including the translation unit is the only way to reach them without widening
//   the header for a test.
//
// ⚠ user32 IS NEVER PATCHED, AND THE USER'S CURSOR IS NEVER CONFINED
//   ClipCursor and SetCursorPos act on the whole desktop of whoever runs the test. The export
//   lookup is redirected, so the hooks go -- by the real MinHook, after the real pre-flight --
//   on stand-ins in this process that record what the system would have been asked.
//
// ⚠ THE ARMING PRECONDITION, satisfied BY CONSTRUCTION rather than by luck
//   HookedGetForegroundWindow returns early when the real foreground window belongs to
//   THIS process — "genuinely foreground, keep the truth". A test whose own window happens
//   to be foreground would therefore never reach the re-find, and would pass while
//   asserting nothing. So g_origGetForegroundWindow is pointed at a stub returning
//   nullptr: pid stays 0, 0 != GetCurrentProcessId(), and the path is always reached. That
//   also makes the test independent of whatever else is on the desktop.

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>   // getenv_s: the AddressSanitizer build's negative control
#include <MinHook.h>
#include <atomic>
#include <cstdarg>
#include <cstring>
#include <functional>
#include <string>
#include <thread>
#include <vector>

// Stubbed: compiling Sein.cpp would drag in the whole logging stack — file rotation,
// directory sweeps — none of which this test is about. Each line is kept, its level first.
static std::vector<std::string> g_log;
static void Keep(char level, const char* fmt, va_list a) {
    char line[1024];
    vsnprintf(line, sizeof line, fmt, a);
    g_log.push_back(std::string(1, level) + " " + line);
}
namespace Sein {
void Info(const char*, const char* fmt, ...) { va_list a; va_start(a, fmt); Keep('I', fmt, a); va_end(a); }
void Warn(const char*, const char* fmt, ...) { va_list a; va_start(a, fmt); Keep('W', fmt, a); va_end(a); }
void Error(const char*, const char* fmt, ...) { va_list a; va_start(a, fmt); Keep('E', fmt, a); va_end(a); }
}  // namespace Sein

// What the lock looks up in user32, in the order it asks: this process's stand-ins, or nothing.
static FARPROC g_gfw = nullptr, g_clip = nullptr, g_setPos = nullptr;
static HWND g_foreground = nullptr;                 // what Windows says is in front
static MH_STATUS g_initRc = MH_OK;                  // MH_OK: the real call's own answer
static LPVOID g_createFails = nullptr, g_enableFails = nullptr;
static LPVOID g_changes = nullptr;                  // another tool's patch lands here once MinHook has read it
static int g_created = 0;
static FARPROC WINAPI FxProc(HMODULE, const char* name) {
    return !strcmp(name, "GetForegroundWindow") ? g_gfw : !strcmp(name, "ClipCursor") ? g_clip : !strcmp(name, "SetCursorPos") ? g_setPos : nullptr;
}
static HWND WINAPI FxForeground() { return g_foreground; }
static MH_STATUS FxInitialize() { return g_initRc != MH_OK ? g_initRc : MH_Initialize(); }
static MH_STATUS FxCreate(LPVOID target, LPVOID detour, LPVOID* orig) {
    ++g_created;
    const MH_STATUS st = target == g_createFails ? MH_ERROR_MEMORY_ALLOC : MH_CreateHook(target, detour, orig);
    if (target == g_changes) static_cast<uint8_t*>(target)[0x20] ^= 1;
    return st;
}
static MH_STATUS FxEnable(LPVOID target) { return target == g_enableFails ? MH_ERROR_MEMORY_PROTECT : MH_EnableHook(target); }

#define GetProcAddress FxProc
#define GetForegroundWindow FxForeground
#define MH_Initialize FxInitialize
#define MH_CreateHook FxCreate
#define MH_EnableHook FxEnable
#include "../src/Grausam.cpp"  // NOLINT — see "WHY IT #includes THE .cpp" above
#undef GetProcAddress
#undef GetForegroundWindow
#undef MH_Initialize
#undef MH_CreateHook
#undef MH_EnableHook

// ── harness ──────────────────────────────────────────────────────────

static int g_pass = 0, g_fail = 0;

static void check(const char* label, bool cond, const char* got = nullptr) {
    if (cond) { ++g_pass; }
    else {
        ++g_fail;
        printf("  FAIL  %s%s%s\n", label, got ? "   got: " : "", got ? got : "");
    }
}

// The last wParam the ORIGINAL wndproc was handed. This is the behavioural payoff: the
// subclass is supposed to rewrite WM_ACTIVATEAPP's wParam to TRUE on the way through, so
// what the original proc sees is the observable.
static std::atomic<WPARAM> g_lastActivateApp{0xDEAD};
static std::atomic<int>    g_activateAppSeen{0};
static std::string         g_seen;   // each activation or focus message, with its parameters, as the game's handler got it

static LRESULT CALLBACK TestWndProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (l == 0x55) {   // sent by a check: recorded, and kept from Windows, which would move the focus
        g_seen += std::to_string(msg) + ":" + std::to_string(w) + ":" + std::to_string(l) + " ";
        return 0;
    }
    if (msg == WM_ACTIVATEAPP) {
        g_lastActivateApp.store(w);
        g_activateAppSeen.fetch_add(1);
    }
    return ::DefWindowProcW(h, msg, w, l);
}

static std::atomic<int> g_earlierCopySeen{0};
static LRESULT CALLBACK EarlierCopyProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_ACTIVATEAPP) g_earlierCopySeen.fetch_add(1);
    return ::CallWindowProcW(reinterpret_cast<WNDPROC>(::GetPropW(h, L"UE5CEDumper_Grausam_OrigProc")), h, msg, w, l);
}

static const wchar_t* kClass = L"UE5CEDumperGrausamTestWnd";

static void RegisterTestClass() {
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = &TestWndProc;
    wc.hInstance     = ::GetModuleHandleW(nullptr);
    wc.lpszClassName = kClass;
    ::RegisterClassExW(&wc);
}

// WS_POPUP + WS_VISIBLE and NO owner — SubclassEnumProc requires visible, unowned and
// same-process. SW_SHOWNOACTIVATE keeps it off the foreground so the test does not fight
// the desktop; the stubbed g_origGetForegroundWindow makes that moot, but a window that
// steals focus on a developer's machine is rude.
static HWND MakeWindow() {
    HWND h = ::CreateWindowExW(WS_EX_TOOLWINDOW, kClass, L"grausam-test", WS_POPUP,
                               10, 10, 200, 150, nullptr, nullptr,
                               ::GetModuleHandleW(nullptr), nullptr);
    if (h) ::ShowWindow(h, SW_SHOWNOACTIVATE);
    return h;
}

static HWND WINAPI NoForegroundWindow() { return nullptr; }

static bool IsSubclassed(HWND h) { return ::GetPropW(h, Grausam::kOrigProcProp) != nullptr; }

// Put Grausam back to a known state between cases. The module has no Reset of its own —
// it is a process-lifetime singleton — so the test owns this.
static void ResetGrausam() {
    Grausam::g_enabled.store(false);
    Grausam::g_gameWindow.store(nullptr);
    Grausam::g_origGetForegroundWindow = &NoForegroundWindow;
}

static void DestroyAndSettle(HWND h) {
    ::DestroyWindow(h);
    // Drain this thread's queue so the destroy actually completes before IsWindow is read.
    MSG m;
    while (::PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { ::TranslateMessage(&m); ::DispatchMessageW(&m); }
}

// ── the lock itself, on and off, over stand-ins for the three exports ────────────────

static std::string g_asked;   // what the system was asked: "clip(l,t,r,b)" / "clip()" / "pos(x,y)"
static BOOL g_answer = TRUE;
static BOOL WINAPI SystemClip(const RECT* r) {
    g_asked += r ? "clip(" + std::to_string(r->left) + "," + std::to_string(r->top) + "," + std::to_string(r->right) + "," + std::to_string(r->bottom) + ")" : "clip()";
    return g_answer;
}
static BOOL WINAPI SystemSetPos(int x, int y) { g_asked += "pos(" + std::to_string(x) + "," + std::to_string(y) + ")"; return g_answer; }

// An export's entry: a page of its own, so each can be made one MinHook takes, refuses, or must not touch.
enum class Entry { Good, MinHookRefuses, Unreadable };
static std::vector<void*> g_pages;
static FARPROC Export(const void* to, Entry e = Entry::Good) {
    auto* p = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!p) return nullptr;
    g_pages.push_back(p);
    memset(p, 0xCC, 0x1000);
    int at = 0;
    if (e == Entry::MinHookRefuses) { p[at++] = 0xE3; p[at++] = 0x40; }   // jrcxz out of the patched bytes
    p[at++] = 0x48; p[at++] = 0xB8;                                         // mov rax, to; jmp rax
    memcpy(p + at, &to, 8);
    p[at + 8] = 0xFF; p[at + 9] = 0xE0;
    if (e == Entry::Unreadable) { DWORD was = 0; VirtualProtect(p, 0x1000, PAGE_NOACCESS, &was); }
    return reinterpret_cast<FARPROC>(p);
}

static void ResetLock() {
    MH_Uninitialize();
    for (void* p : g_pages) VirtualFree(p, 0, MEM_RELEASE);
    g_pages.clear();
    Grausam::g_enabled.store(false);
    Grausam::g_gameWindow.store(nullptr);
    Grausam::g_origGetForegroundWindow = nullptr;
    Grausam::g_origClipCursor = nullptr;
    Grausam::g_origSetCursorPos = nullptr;
    Grausam::g_hookInstalled = Grausam::g_mhInitialized = false;
    g_gfw = Export(reinterpret_cast<const void*>(&FxForeground));
    g_clip = Export(reinterpret_cast<const void*>(&SystemClip));
    g_setPos = Export(reinterpret_cast<const void*>(&SystemSetPos));
    g_foreground = GetDesktopWindow();   // another process's
    g_initRc = MH_OK;
    g_createFails = g_enableFails = g_changes = nullptr;
    g_created = 0;
    g_answer = TRUE;
    g_asked.clear();
    g_log.clear();
}

// The game's calls, through the export as it calls them.
static HWND GameForeground() { return reinterpret_cast<HWND(WINAPI*)()>(g_gfw)(); }
static BOOL GameClip(const RECT* r) { return reinterpret_cast<BOOL(WINAPI*)(const RECT*)>(g_clip)(r); }
static BOOL GameSetPos(int x, int y) { return reinterpret_cast<BOOL(WINAPI*)(int, int)>(g_setPos)(x, y); }
static std::string Asked() { std::string s; s.swap(g_asked); return s; }
// A call's answer, then what the system was asked for it: a function, so the call is made before its record is read.
static std::string Said(BOOL answer) { return std::to_string(answer) + Asked(); }
static int Level(char level) { int n = 0; for (auto& l : g_log) n += l[0] == level; return n; }
static int Lines(const char* part) { int n = 0; for (auto& l : g_log) n += l.find(part) != std::string::npos; return n; }
static std::string AllLines() { std::string s; for (auto& l : g_log) s += l + " / "; return s; }

static HWND MakeSized(int w, int h, bool show = true, HWND owner = nullptr) {
    HWND x = ::CreateWindowExW(WS_EX_TOOLWINDOW, kClass, L"grausam-test", WS_POPUP, 10, 10, w, h, owner, nullptr, ::GetModuleHandleW(nullptr), nullptr);
    if (x && show) ::ShowWindow(x, SW_SHOWNOACTIVATE);
    return x;
}

static void Block_Lock() {
    const RECT view{ 1, 2, 300, 400 };
    ResetLock();
    HWND small_ = MakeSized(100, 80), game = MakeSized(300, 200);
    HWND hidden = MakeSized(900, 700, false), dialog = MakeSized(800, 600, true, game);
    check("LOCK off: nothing is said to be on", Grausam::IsForegroundLockEnabled() == 0);
    const int on = Grausam::SetForegroundLock(true);
    check("LOCK on ⭐: it says so, and the game's window is its largest one a player sees", on == 1 && Grausam::IsForegroundLockEnabled() == 1
          && Grausam::g_gameWindow.load() == game && Lines("I Foreground lock ENABLED") == 1 && Level('E') == 0 && Level('W') == 0, AllLines().c_str());
    check("LOCK on: every top window of the game is covered, none that is hidden or a dialog", IsSubclassed(small_) && IsSubclassed(game)
          && !IsSubclassed(hidden) && !IsSubclassed(dialog));

    check("LOCK behind another app ⭐: the game reads itself in front", GameForeground() == game);
    g_foreground = nullptr;
    check("LOCK nothing in front: the game still reads itself", GameForeground() == game);
    g_foreground = small_;
    check("LOCK really in front: the game reads the truth", GameForeground() == small_);

    g_foreground = GetDesktopWindow();
    g_answer = FALSE;
    std::string s = Said(GameClip(&view));
    s += " " + Said(GameClip(nullptr));
    s += " " + Said(GameSetPos(5, 6));
    check("LOCK behind another app ⭐: a confinement becomes a release, and a recentring is taken for done", s == "0clip() 0clip() 1", s.c_str());
    g_foreground = game;
    s = Said(GameClip(&view));
    s += " " + Said(GameSetPos(5, 6));
    g_answer = TRUE;
    s += " " + Said(GameClip(&view));
    s += " " + Said(GameSetPos(-7, 8));
    check("LOCK really in front ⭐: both are the game's own", s == "0clip(1,2,300,400) 0pos(5,6) 1clip(1,2,300,400) 1pos(-7,8)", s.c_str());

    int off = Grausam::SetForegroundLock(false);
    check("LOCK off in front: a confinement the game set stays", off == 0 && Asked().empty() && Grausam::IsForegroundLockEnabled() == 0
          && Lines("I Foreground lock DISABLED") == 1);
    const int made = g_created;
    check("LOCK on again: no hook is made twice", Grausam::SetForegroundLock(true) == 1 && g_created == made && made == 3);
    g_foreground = GetDesktopWindow();
    off = Grausam::SetForegroundLock(false);
    s = Asked();
    check("LOCK off behind another app ⭐: the cursor is let go", off == 0 && s == "clip()", s.c_str());
    s = Said(GameClip(&view));
    s += " " + Said(GameSetPos(5, 6));
    check("LOCK off: the game's calls are its own again", s == "1clip(1,2,300,400) 1pos(5,6)" && GameForeground() == GetDesktopWindow(), s.c_str());

    DestroyAndSettle(dialog);
    DestroyAndSettle(game);
    check("LOCK on again: the window is looked for anew", Grausam::SetForegroundLock(true) == 1 && Grausam::g_gameWindow.load() == small_);
    HWND recreated = MakeSized(320, 240);
    DestroyAndSettle(small_);
    check("LOCK a window gone: the next one is found once and kept", GameForeground() == recreated && Grausam::g_gameWindow.load() == recreated && IsSubclassed(recreated));

    // The sweep the hook makes is given up, never waited for, while the lock is being switched on.
    DestroyAndSettle(recreated);
    HWND late = MakeSized(320, 240);
    HWND seen = nullptr;
    {
        std::lock_guard<std::mutex> busy(Grausam::g_mutex);
        std::thread([&] { seen = GameForeground(); }).join();
    }
    check("LOCK busy: the hook answers at once and leaves the sweep", seen == late && !IsSubclassed(late));
    DestroyAndSettle(late);
    check("LOCK no window at all: the truth", GameForeground() == GetDesktopWindow());
    DestroyAndSettle(hidden);

    HWND first = MakeSized(200, 100), second = MakeSized(200, 100);
    ::SetWindowPos(first, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    check("LOCK two windows of one size: the one on top", Grausam::FindGameWindow() == first);
    DestroyAndSettle(first);
    DestroyAndSettle(second);
}

static void Block_Messages() {
    ResetLock();
    HWND w = MakeWindow();
    Grausam::SubclassAllGameWindows();
    auto sent = [&](UINT msg, WPARAM wp) {
        g_seen.clear();
        ::SendMessageW(w, msg, wp, 0x55);
        return g_seen;
    };
    const WPARAM inactive = MAKEWPARAM(WA_INACTIVE, 1), active = MAKEWPARAM(WA_ACTIVE, 1);
    auto line = [](UINT m, WPARAM wp) { return std::to_string(m) + ":" + std::to_string(wp) + ":85 "; };
    std::string s = sent(WM_ACTIVATEAPP, FALSE) + sent(WM_NCACTIVATE, FALSE) + sent(WM_ACTIVATE, inactive) + sent(WM_KILLFOCUS, 9);
    check("MSG off: every message as it was sent", s == line(WM_ACTIVATEAPP, 0) + line(WM_NCACTIVATE, 0) + line(WM_ACTIVATE, inactive) + line(WM_KILLFOCUS, 9), s.c_str());
    Grausam::g_enabled.store(true);
    s = sent(WM_ACTIVATEAPP, FALSE) + sent(WM_NCACTIVATE, FALSE) + sent(WM_ACTIVATE, inactive) + sent(WM_KILLFOCUS, 9) + sent(WM_APP + 1, 4);
    check("MSG on ⭐: each one that says 'no longer active' says 'active', a lost focus is not told, the rest is as sent",
          s == line(WM_ACTIVATEAPP, 1) + line(WM_NCACTIVATE, 1) + line(WM_ACTIVATE, active) + line(WM_APP + 1, 4), s.c_str());
    HANDLE orig = ::RemovePropW(w, Grausam::kOrigProcProp);
    g_seen.clear();
    const LRESULT len = ::SendMessageW(w, WM_GETTEXTLENGTH, 0, 0);
    check("MSG a window whose own handler is not known: Windows' answer", len == 12 && g_seen.empty(), std::to_string(len).c_str());
    ::SetPropW(w, Grausam::kOrigProcProp, orig);
    DestroyAndSettle(w);
}

static void Block_Refusals() {
    ResetLock();
    HWND w = MakeWindow();
    // `again`: what the next try gives once the cause is gone.
    auto refused = [&](const char* label, int want, const char* says, const std::function<void()>& cause) {
        ResetLock();
        cause();
        const int rc = Grausam::SetForegroundLock(true);
        const bool left = Grausam::IsForegroundLockEnabled() == 0 && !IsSubclassed(w) && Lines("ENABLED") == 0;
        const std::string said = AllLines();
        const bool told = Lines(says) == 1;
        const int offRc = Grausam::SetForegroundLock(false);
        g_initRc = MH_OK;
        g_createFails = g_enableFails = g_changes = nullptr;
        if (!g_gfw || said.find("pre-flight") != std::string::npos || said.find("GetForegroundWindow: ") != std::string::npos)
            g_gfw = Export(reinterpret_cast<const void*>(&FxForeground));
        const int again = Grausam::SetForegroundLock(true);
        check(label, rc == want && left && told && offRc == 0 && again == 1 && GameForeground() == w, (std::to_string(rc) + " " + std::to_string(again) + " " + said).c_str());
        ::SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(::RemovePropW(w, Grausam::kOrigProcProp)));
    };
    refused("REFUSED MinHook does not start: -1, and the next try starts it", -1, "E MH_Initialize failed: MH_ERROR_MEMORY_ALLOC", [] { g_initRc = MH_ERROR_MEMORY_ALLOC; });
    refused("REFUSED no such export: -2", -2, "E GetProcAddress(user32!GetForegroundWindow) failed", [] { g_gfw = nullptr; });
    refused("REFUSED ⭐ an export MinHook must not touch: -3, by the pre-flight", -3, "E GetForegroundWindow hook refused by the trampoline pre-flight", [] { g_gfw = Export(&g_answer, Entry::Unreadable); });
    refused("REFUSED an export MinHook will not take: -3, and why", -3, "W GetForegroundWindow: ", [] { g_gfw = Export(&g_answer, Entry::MinHookRefuses); });
    refused("REFUSED the hook is not made: -3", -3, "E MH_CreateHook(GetForegroundWindow) failed: MH_ERROR_MEMORY_ALLOC", [] { g_createFails = reinterpret_cast<LPVOID>(g_gfw); });
    refused("REFUSED ⭐ the hook is not switched on: -4, and nothing of it is left in the way of the next try", -4, "E MH_EnableHook(GetForegroundWindow) failed: MH_ERROR_MEMORY_PROTECT",
            [] { g_enableFails = reinterpret_cast<LPVOID>(g_gfw); });
    refused("REFUSED ⭐ the export is patched after the pre-flight read it: -3, and the next try checks it anew", -3,
            "E GetForegroundWindow hook refused: its code changed after the trampoline pre-flight read it", [] { g_changes = reinterpret_cast<LPVOID>(g_gfw); });

    ResetLock();
    MH_Initialize();
    check("TAKEN MinHook started by another module: no failure", Grausam::SetForegroundLock(true) == 1);

    // The cursor's two hooks are worth having, not worth refusing the lock for: each failure is said, and costs itself alone.
    const RECT view{ 1, 2, 300, 400 };
    struct Cause { const char* name; std::function<void(FARPROC&)> make; };
    const Cause causes[] = {
        { "missing", [](FARPROC& p) { p = nullptr; } },
        { "unreadable", [](FARPROC& p) { p = Export(&g_answer, Entry::Unreadable); } },
        { "not made", [](FARPROC& p) { g_createFails = reinterpret_cast<LPVOID>(p); } },
        { "not switched on", [](FARPROC& p) { g_enableFails = reinterpret_cast<LPVOID>(p); } },
        { "patched since the pre-flight", [](FARPROC& p) { g_changes = reinterpret_cast<LPVOID>(p); } },
    };
    for (const Cause& c : causes)
        for (bool clip : { true, false }) {
            ResetLock();
            c.make(clip ? g_clip : g_setPos);
            const int rc = Grausam::SetForegroundLock(true);
            const int told = Lines(clip ? "E ClipCursor hook unavailable" : "E SetCursorPos hook unavailable");
            const int other = Lines(clip ? "E SetCursorPos hook unavailable" : "E ClipCursor hook unavailable");
            const std::string rest = clip ? Said(GameSetPos(1, 1)) : Said(GameClip(&view));
            const std::string label = std::string("CURSOR ") + (clip ? "ClipCursor " : "SetCursorPos ") + c.name + ": said, and the rest of the lock works";
            check(label.c_str(), rc == 1 && told == 1 && other == 0 && rest == (clip ? "1" : "1clip()") && Grausam::SetForegroundLock(false) == 0, (rest + " " + AllLines()).c_str());
        }

    ResetLock();
    g_foreground = w;
    check("BARE each hook before its original is known: no call into nothing", Grausam::HookedClipCursor(&view) == FALSE
          && Grausam::HookedSetCursorPos(1, 2) == FALSE && Grausam::HookedGetForegroundWindow() == w && Asked().empty());
    g_foreground = nullptr;
    check("BARE nothing in front is not the game in front", !Grausam::GameGenuinelyForeground());
    ResetLock();
    DestroyAndSettle(w);
}

// ── cases ────────────────────────────────────────────────────────────

int main() {
    // UNBUFFERED. A crash mid-run must still show what was already established: this
    // test can genuinely crash -- removing the double-subclass guard makes SubclassProc
    // save ITSELF as the original, and the next dispatched message recurses until the
    // stack blows, exit 127 with no output. build.ps1 sets `DLL_TEST_TRACE` under CI for the
    // same shape in dll_helpers_test: a crash that leaves ZERO output.
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("grausam_window_test — the foreground lock: its windows, its hooks, on and off\n");
#ifdef __SANITIZE_ADDRESS__
    // [CPP-HARDENING-2026-11-14] The AddressSanitizer build only: the banner and negative control
    // build_dll.py --asan --run needs (a deliberate heap overflow that must be reported).
    printf("asan: on\n");
    {
        size_t negLen = 0;
        if (getenv_s(&negLen, nullptr, 0, "UE5_ASAN_NEGATIVE_CONTROL") == 0 && negLen > 0) {
            char* volatile p = new char[16];
            p[16] = 1;   // heap-buffer-overflow: ASan ends the process here
            delete[] p;
        }
    }
#endif
    RegisterTestClass();

    {   // 1. The baseline: SubclassAllGameWindows installs the subclass at all.
        ResetGrausam();
        HWND a = MakeWindow();
        check("setup: a test window was created", a != nullptr);
        if (!a) { printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail); return 1; }

        check("baseline: not subclassed before the call", !IsSubclassed(a));
        Grausam::SubclassAllGameWindows();
        check("baseline: subclassed after the call", IsSubclassed(a));

        // The double-subclass guard: a second sweep must not save OUR proc as "the
        // original", which would make the chain call itself forever.
        WNDPROC saved = reinterpret_cast<WNDPROC>(::GetPropW(a, Grausam::kOrigProcProp));
        Grausam::SubclassAllGameWindows();
        check("baseline: a second sweep does not re-save the proc",
              reinterpret_cast<WNDPROC>(::GetPropW(a, Grausam::kOrigProcProp)) == saved);
        check("baseline: and the saved proc is NOT SubclassProc itself",
              saved != &Grausam::SubclassProc);
        DestroyAndSettle(a);
    }

    {   // 2. ⭐ THE ROW: the cached window is destroyed and a new one appears. The GFW
        //    hook must notice IsWindow() went false, re-find, and re-subclass.
        ResetGrausam();
        HWND a = MakeWindow();
        Grausam::SubclassAllGameWindows();
        Grausam::g_gameWindow.store(a);
        Grausam::g_enabled.store(true);

        // ARMING PRECONDITION 1 — the early return must not swallow the case.
        HWND real = Grausam::g_origGetForegroundWindow();
        DWORD pid = 0; if (real) ::GetWindowThreadProcessId(real, &pid);
        check("re-find: the arming precondition holds (foreground is not this process)",
              pid != ::GetCurrentProcessId());

        DestroyAndSettle(a);
        // ARMING PRECONDITION 2 — the premise the "fullscreen toggle" phrasing assumes.
        // Asserted because USER handles are recycled: a stale HWND can silently become
        // valid again, and then the predicate never fires.
        check("re-find: the old window really is gone (IsWindow false)", !::IsWindow(a));

        HWND b = MakeWindow();
        check("re-find: the new window is not subclassed yet", b && !IsSubclassed(b));

        HWND got = Grausam::HookedGetForegroundWindow();
        check("re-find: the hook now reports the NEW window", got == b);
        check("re-find: and it SUBCLASSED the new window", b && IsSubclassed(b));

        // ⭐ BEHAVIOURAL PAYOFF — not "a prop exists" but "deactivation is neutralised".
        // SendMessageW dispatches straight into the wndproc on this thread, so no pump is
        // needed. WM_ACTIVATEAPP with wParam FALSE ("app is being deactivated") must reach
        // the original proc as TRUE.
        g_lastActivateApp.store(0xDEAD); g_activateAppSeen.store(0);
        ::SendMessageW(b, WM_ACTIVATEAPP, FALSE, 0);
        check("re-find: the original proc SAW the message", g_activateAppSeen.load() == 1);
        check("re-find: WM_ACTIVATEAPP(FALSE) was rewritten to TRUE",
              g_lastActivateApp.load() == TRUE);
        DestroyAndSettle(b);
    }

    {   // [GRAUSAM-SUBCLASS-PROP-SHARED] Another copy of the dumper had this window, and then handed over: its handler
        // stays on it, switched off, and passes on to what it kept under a name of its own -- or, an older build's, under
        // the one name every copy used.
        ResetGrausam();
        HWND a = MakeWindow();
        ::SetPropW(a, L"UE5CEDumper_Grausam_OrigProc", reinterpret_cast<HANDLE>(::GetWindowLongPtrW(a, GWLP_WNDPROC)));
        ::SetWindowLongPtrW(a, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&EarlierCopyProc));
        Grausam::SubclassAllGameWindows();
        Grausam::g_enabled.store(true);
        g_lastActivateApp.store(0xDEAD); g_activateAppSeen.store(0); g_earlierCopySeen.store(0);
        ::SendMessageW(a, WM_ACTIVATEAPP, FALSE, 0);
        check("second copy: a window an earlier copy had is told it is active", g_lastActivateApp.load() == TRUE);
        check("second copy: once, through the earlier copy's handler",
              g_activateAppSeen.load() == 1 && g_earlierCopySeen.load() == 1);
        ::SetPropW(a, L"UE5CEDumper_Grausam_OrigProc", nullptr);
        DestroyAndSettle(a);
    }

    {   // 3. CONTROL (a): without the hook call, nothing re-subclasses. Proves case 2's
        //    pass came from the hook and not from some ambient sweep.
        ResetGrausam();
        HWND a = MakeWindow();
        Grausam::SubclassAllGameWindows();
        Grausam::g_gameWindow.store(a);
        Grausam::g_enabled.store(true);
        DestroyAndSettle(a);
        HWND b = MakeWindow();
        check("control(a): no hook call -> the new window stays unsubclassed", !IsSubclassed(b));

        g_lastActivateApp.store(0xDEAD);
        ::SendMessageW(b, WM_ACTIVATEAPP, FALSE, 0);
        check("control(a): and WM_ACTIVATEAPP arrives unmodified (FALSE)",
              g_lastActivateApp.load() == FALSE);
        DestroyAndSettle(b);
    }

    {   // 4. CONTROL (b): the PREDICATE, not the mere call. With the cached window still
        //    alive, the hook must NOT re-find — so a window created afterwards stays
        //    unsubclassed even though the hook ran.
        ResetGrausam();
        HWND a = MakeWindow();
        Grausam::SubclassAllGameWindows();
        Grausam::g_gameWindow.store(a);
        Grausam::g_enabled.store(true);

        HWND b = MakeWindow();          // a is still alive
        HWND got = Grausam::HookedGetForegroundWindow();
        check("control(b): the cached window is still reported", got == a);
        check("control(b): IsWindow(a) still true -> no re-find -> b untouched",
              !IsSubclassed(b));
        DestroyAndSettle(b);
        DestroyAndSettle(a);
    }

    {   // 5. CONTROL (c): the message rewrite reads g_enabled. A subclassed window with
        //    the lock OFF must pass FALSE through — otherwise the subclass would keep
        //    lying after the user disabled the feature.
        ResetGrausam();
        HWND a = MakeWindow();
        Grausam::SubclassAllGameWindows();
        check("control(c): the window is subclassed", IsSubclassed(a));
        Grausam::g_enabled.store(false);

        g_lastActivateApp.store(0xDEAD);
        ::SendMessageW(a, WM_ACTIVATEAPP, FALSE, 0);
        check("control(c): lock OFF -> WM_ACTIVATEAPP passes through as FALSE",
              g_lastActivateApp.load() == FALSE);

        Grausam::g_enabled.store(true);
        g_lastActivateApp.store(0xDEAD);
        ::SendMessageW(a, WM_ACTIVATEAPP, FALSE, 0);
        check("control(c): lock ON  -> the same message becomes TRUE",
              g_lastActivateApp.load() == TRUE);
        DestroyAndSettle(a);
    }

    {   // 6. ⭐ THE LEG A LIVE SESSION COULD NEVER OBSERVE: concurrent GFW-hook threads.
        //    Grausam.cpp's own comment says the non-blocking try_lock exists so concurrent
        //    hook threads cannot race SubclassEnumProc's check-then-act, "which would
        //    corrupt the saved WNDPROC". The corruption shape is specific and checkable:
        //    the saved prop ends up pointing at SubclassProc itself, and every message
        //    then recurses. Nobody can arrange this by toggling fullscreen.
        ResetGrausam();
        HWND w = MakeWindow();
        Grausam::g_enabled.store(true);

        std::atomic<bool> stop{false};
        std::atomic<int>  corrupted{0};
        std::vector<std::thread> ts;
        for (int i = 0; i < 4; ++i) {
            ts.emplace_back([&] {
                for (int n = 0; n < 400 && !stop.load(); ++n) {
                    Grausam::g_gameWindow.store(nullptr);   // force the re-find every time
                    Grausam::HookedGetForegroundWindow();
                    auto p = reinterpret_cast<WNDPROC>(::GetPropW(w, Grausam::kOrigProcProp));
                    if (p == &Grausam::SubclassProc) corrupted.fetch_add(1);
                }
            });
        }
        for (auto& t : ts) t.join();

        check("concurrency: the saved WNDPROC never became SubclassProc itself",
              corrupted.load() == 0);
        check("concurrency: the window ended up subclassed exactly once", IsSubclassed(w));
        auto finalProc = reinterpret_cast<WNDPROC>(::GetPropW(w, Grausam::kOrigProcProp));
        check("concurrency: and the saved proc is the ORIGINAL one",
              finalProc == &TestWndProc);
        DestroyAndSettle(w);
    }

    Block_Lock();
    Block_Messages();
    Block_Refusals();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
