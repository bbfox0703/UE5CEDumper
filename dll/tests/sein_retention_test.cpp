// sein_retention_test.cpp
// UE5CEDumper — the logger: the retention sweep, run off the DllMain loader lock, and what a log file holds.
//
// WHAT THIS COVERS
//   Which file a category's lines go to, the lines logged before the files are open, a run's log archived by its own
//   time, the rotation at the size limit, and where lines go when a file cannot be opened.
//   Sein::RunRetentionSweep and the two sweeps it drives (PruneAgedLogs,
//   PruneStaleProcessFolders). Between them they hold the only `remove_all` in the DLL
//   and decide what gets deleted from the user's log tree on every process start.
//
// ⚠⚠ THE SAFETY GATE IS NOT OPTIONAL AND MUST NOT BE "SIMPLIFIED"
//   This test drives code whose job is recursive deletion, and it does it by pointing
//   Sein's file-static paths at a fixture. A fixture bug that left those pointing at
//   %LOCALAPPDATA%\UE5CEDumper\Logs would delete the real log corpus, which is the
//   evidence base for closed verification rows and is not regenerable. So EVERY case
//   routes through Fixture, which refuses to run unless its root is: non-empty, under
//   %TEMP%, not the live log dir, and carrying a sentinel file this test itself wrote.
//   AssertSafe() is called again immediately before the sweep, not just at construction.
//
// WHY IT #includes THE .cpp
//   Sein::s_logDir / Sein::s_processDir / Sein::s_processDirReady / Sein::s_sweepDone are file statics with no
//   accessor, deliberately. Including the TU is the only way to point them at a fixture
//   without adding a test-only hook to shipping code. Same pattern as
//   grausam_window_test.
//
// ⚠ THE LATCH RESET IS LOad-BEARING
//   Sein::s_sweepDone is a process-global one-shot, so the SECOND case to call
//   RunRetentionSweep would no-op and pass vacuously — including under the negative
//   controls the cases exist to catch. Reset() clears it before every case. Because the
//   TU includes Sein.cpp the static is directly reachable; no shipping-code hook needed.

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>   // getenv_s: the AddressSanitizer build's negative control
#include <share.h>
#include <shlobj.h>
#include <string>
#include <vector>

namespace BuildStamp { const char* VersionString(); }

// Where %LOCALAPPDATA% is, and which log files cannot be opened, as a block says. No answer until one is given: the real
// folder is never this test's.
static std::wstring g_appData;
static std::wstring g_refuse[5];       // a file name's beginning, L"*" for every one
static int g_refuseErrno = 13;
static HRESULT FxKnownFolder(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR* out) {
    if (g_appData.empty()) return E_FAIL;
    *out = static_cast<PWSTR>(CoTaskMemAlloc((g_appData.size() + 1) * sizeof(wchar_t)));
    wcscpy_s(*out, g_appData.size() + 1, g_appData.c_str());
    return S_OK;
}
static FILE* FxOpen(const wchar_t* path, const wchar_t* how, int share) {
    const wchar_t* leaf = wcsrchr(path, L'\\');
    for (const auto& r : g_refuse)
        if (!r.empty() && (r == L"*" || (leaf && wcsncmp(leaf + 1, r.c_str(), r.size()) == 0))) { errno = g_refuseErrno; return nullptr; }
    return _wfsopen(path, how, share);
}
#define SHGetKnownFolderPath FxKnownFolder
#define _wfsopen FxOpen
#include "../src/Sein.cpp"  // NOLINT — see "WHY IT #includes THE .cpp"
#undef SHGetKnownFolderPath
#undef _wfsopen

namespace BuildStamp { const char* VersionString() { return "sein_retention_test"; } }

// ── harness ──────────────────────────────────────────────────────────

static int g_pass = 0, g_fail = 0;

// Print each case as it STARTS, house style (freeze_helper_test does the same). Not
// decoration: this test drives recursive deletion and can crash, and a crash with no
// output cannot be located -- build.ps1 sets `DLL_TEST_TRACE` under CI for the same shape in
// dll_helpers_test.
static void blk(const char* name) { printf("- %s\n", name); }

static void check(const char* label, bool cond, const char* got = nullptr) {
    if (cond) { ++g_pass; }
    else { ++g_fail; printf("  FAIL  %s%s%s\n", label, got ? "   got: " : "", got ? got : ""); }
}

static fs::path TempRoot() {
    wchar_t buf[MAX_PATH]{};
    ::GetTempPathW(MAX_PATH, buf);
    return fs::path(buf) / (L"ue5-sein-test-" + std::to_wstring(::GetCurrentProcessId()));
}

static void Backdate(const fs::path& p, int days) {
    HANDLE h = ::CreateFileW(p.c_str(), FILE_WRITE_ATTRIBUTES,
                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    FILETIME now{};
    ::GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER u{};
    u.LowPart = now.dwLowDateTime; u.HighPart = now.dwHighDateTime;
    u.QuadPart -= static_cast<ULONGLONG>(days) * 24ull * 60 * 60 * 10'000'000ull;
    FILETIME ft{};
    ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart;
    // ftLastWriteTime is the field FileWriteTime reads (Sein.cpp), so it is the one the
    // sweep judges by. Setting only creation/access would age nothing.
    ::SetFileTime(h, nullptr, nullptr, &ft);
    ::CloseHandle(h);
}

static void Write(const fs::path& p, const char* text = "x") {
    fs::create_directories(p.parent_path());
    FILE* f = nullptr;
    if (_wfopen_s(&f, p.c_str(), L"wb") == 0 && f) { fputs(text, f); fclose(f); }
}

// ── the fixture, and the gate that keeps it from eating the real corpus ──

struct Fixture {
    fs::path root;
    fs::path proc;

    Fixture() {
        root = TempRoot();
        std::error_code ec;
        fs::remove_all(root, ec);              // safe: TempRoot() is pid-scoped under %TEMP%
        fs::create_directories(root, ec);
        Write(root / "SENTINEL.ue5test", "sein_retention_test fixture");
        proc = root / "TestProc";
        fs::create_directories(proc, ec);

        // Point Sein at the fixture.
        Sein::s_logDir           = root;
        Sein::s_processDir       = proc;
        Sein::s_processDirReady  = true;
        Sein::s_sweepDone.store(false);   // the latch reset — see the header note
    }

    ~Fixture() {
        std::error_code ec;
        fs::remove_all(root, ec);
        Sein::s_logDir.clear(); Sein::s_processDir.clear(); Sein::s_processDirReady = false;
    }

    // Called at construction AND again immediately before every sweep. Four independent
    // conditions; any one failing aborts the process rather than deleting something.
    void AssertSafe(const char* where) const {
        const std::wstring r = Sein::s_logDir.wstring();
        bool ok = !r.empty();
        if (ok) {
            wchar_t tmp[MAX_PATH]{}; ::GetTempPathW(MAX_PATH, tmp);
            ok = r.rfind(std::wstring(tmp), 0) == 0;                       // under %TEMP%
        }
        if (ok) ok = r.find(L"ue5-sein-test-") != std::wstring::npos;      // our name
        if (ok) ok = fs::exists(Sein::s_logDir / "SENTINEL.ue5test");            // our sentinel
        if (ok) ok = r.find(L"LOCALAPPDATA") == std::wstring::npos
                  && r.find(L"AppData\\Local\\UE5CEDumper") == std::wstring::npos;
        if (!ok) {
            printf("\n*** ABORT (%s): fixture root is not a safe scratch dir. "
                   "Refusing to run a recursive delete. ***\n", where);
            fflush(stdout);
            ::TerminateProcess(::GetCurrentProcess(), 2);
        }
    }

    void Sweep() {
        AssertSafe("pre-sweep");
        Sein::s_sweepDone.store(false);
        Sein::RunRetentionSweep();
    }
};

// A log file's lines, read while it may still be open for writing.
static std::vector<std::string> Lines(const fs::path& p) {
    std::vector<std::string> out;
    FILE* f = _wfsopen(p.c_str(), L"rb", _SH_DENYNO);
    if (!f) return out;
    std::string text;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) text.append(buf, n);
    fclose(f);
    for (size_t at = 0; at < text.size();) {
        const size_t end = text.find("\r\n", at);
        if (end == std::string::npos) { out.push_back("(unfinished) " + text.substr(at)); break; }
        out.push_back(text.substr(at, end - at));
        at = end + 2;
    }
    return out;
}
// A line without its time, which every line starts with.
static std::string Said(const std::string& line) { return line.size() > 26 && line[0] == '[' && line[24] == ']' ? line.substr(26) : "(no time) " + line; }
static size_t Count(const std::vector<std::string>& lines, const std::string& said) {
    size_t n = 0;
    for (const auto& l : lines) n += Said(l) == said;
    return n;
}
static std::string Joined(const std::vector<std::string>& lines) {
    std::string s;
    for (const auto& l : lines) s += "\n      " + l.substr(0, 200);
    return s;
}
// A file last written at a local time.
static void WrittenAt(const fs::path& p, WORD y, WORD mo, WORD d, WORD h, WORD mi, WORD s) {
    SYSTEMTIME st{};
    st.wYear = y; st.wMonth = mo; st.wDay = d; st.wHour = h; st.wMinute = mi; st.wSecond = s;
    FILETIME local{}, ft{};
    SystemTimeToFileTime(&st, &local);
    LocalFileTimeToFileTime(&local, &ft);
    HANDLE f = CreateFileW(p.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    SetFileTime(f, nullptr, nullptr, &ft);
    CloseHandle(f);
}

static bool Exists(const fs::path& p) { std::error_code ec; return fs::exists(p, ec); }

// ── cases ────────────────────────────────────────────────────────────

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("sein_retention_test — AB9, the retention sweep off the loader lock\n");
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

    const int keep = Grimoire::LOG_RETENTION_DAYS;   // 21 at time of writing; derived, not typed
    printf("  (retention window: %d days)\n", keep);

    {   // ---- PruneAgedLogs: what ages out of OUR OWN process folder ----
        Fixture fx;
        blk("PruneAgedLogs: own-folder archives");
        auto old_ = fx.proc / "init-20260101-000000.log";
        auto new_ = fx.proc / "init-20260820-000000.log";
        auto note = fx.proc / "notes.txt";
        auto live = fx.proc / "scan-0.log";
        Write(old_); Write(new_); Write(note); Write(live);
        Backdate(old_, keep + 1);
        Backdate(new_, keep - 1);
        Backdate(note, 100);
        // live keeps its current mtime

        fx.Sweep();

        check("T1 an archive past the window is removed",      !Exists(old_));
        check("T2 an archive inside the window is kept",        Exists(new_));
        check("T3 a non-.log file is kept however old",         Exists(note));
        check("T4 the live -0.log is kept",                     Exists(live));
    }

    {   // ---- PruneStaleProcessFolders: whole folders, and the guard on our own ----
        Fixture fx;
        blk("PruneStaleProcessFolders: whole folders + own-folder guard");
        // ⚠ OUR OWN FOLDER MUST BE MADE A GENUINE CANDIDATE FOR REMOVAL, or the guard
        // under test is never reached. PruneStaleProcessFolders judges a folder by the
        // NEWEST FILE INSIDE it, not by the folder's own mtime — so a current init-0.log
        // here keeps the folder "fresh" and it survives whether the guard exists or not.
        // With a fresh file, deleting the fs::equivalent guard does not fail this case at
        // all. So put ONE aged archive in and nothing else: PruneAgedLogs deletes
        // it, PruneStaleProcessFolders then sees an EMPTY folder — which it removes — and
        // the only thing that can save ours is the guard.
        auto ourOld = fx.proc / "init-20260101-000000.log";
        Write(ourOld);
        Backdate(ourOld, keep + 1);
        Backdate(fx.proc, keep + 1);

        auto stale = fx.root / "StaleGame";
        auto fresh = fx.root / "FreshGame";
        auto empty = fx.root / "EmptyGame";
        Write(stale / "init-0.log");
        Write(fresh / "init-0.log");
        std::error_code ec; fs::create_directories(empty, ec);
        Backdate(stale / "init-0.log", keep + 1);
        Backdate(stale, keep + 1);

        // ⚠ The case that matters most: age OUR OWN folder past the window. The sweep
        // must keep it anyway — otherwise it deletes the folder it is logging into.
        Backdate(fx.proc, 100);

        fx.Sweep();

        check("T5 a stale sibling folder is removed",           !Exists(stale));
        check("T6 a fresh sibling folder is kept",               Exists(fresh));
        check("T7 an EMPTY sibling folder is removed",          !Exists(empty));
        check("T8 our OWN folder is kept even when backdated",   Exists(fx.proc));
        check("T8b ...even after PruneAgedLogs emptied it",      Exists(fx.proc)
                                                                 && !Exists(ourOld));
    }

    {   // ---- the readiness guard ----
        Fixture fx;
        blk("readiness guard (this change)");
        auto stale = fx.root / "StaleGame";
        Write(stale / "init-0.log");
        Backdate(stale / "init-0.log", keep + 1);
        Backdate(stale, keep + 1);

        // The state after InitProcessMirror bailed on create_directories: Sein::s_processDir is
        // NON-EMPTY (it is assigned before the create) but the folder was never made. A
        // guard written as `if (procDir.empty()) return;` would sweep here — and
        // PruneStaleProcessFolders' own-folder check is fs::equivalent against a path that
        // does not exist, which is inert.
        Sein::s_processDirReady = false;
        Sein::s_processDir = fx.root / "NeverCreated";
        Sein::s_sweepDone.store(false);
        fx.AssertSafe("readiness-guard");
        Sein::RunRetentionSweep();

        check("T9 not-ready -> the sweep does nothing at all", Exists(stale));
    }

    {   // ---- and the latch ----
        Fixture fx;
        blk("the one-shot latch");
        auto a = fx.proc / "init-20260101-000000.log";
        Write(a); Backdate(a, keep + 1);
        fx.Sweep();
        check("T10 first call sweeps", !Exists(a));

        auto b = fx.proc / "scan-20260101-000000.log";
        Write(b); Backdate(b, keep + 1);
        Sein::RunRetentionSweep();            // NOT via fx.Sweep() — the latch stays set
        check("T11 the latch makes a second call a no-op", Exists(b));
    }

    {   // ---- ⭐ THE POINT OF THE OFF-LOCK SWEEP: the sweep does not hold the log mutex ----
        //
        // InitProcessMirror holds Sein::s_mutex for its whole body, so a sweep on another
        // thread that still held that lock would move the stall from the loader lock onto
        // every logging thread rather than remove it. This probes the mutex while a sweep
        // runs over a fixture big enough to take real time.
        Fixture fx;
        blk("the sweep must NOT hold the log mutex");
        for (int i = 0; i < 400; ++i) {
            auto f = fx.root / ("Game" + std::to_string(i)) / "init-0.log";
            Write(f);
            Backdate(f, keep + 1);
            Backdate(fx.root / ("Game" + std::to_string(i)), keep + 1);
        }

        std::atomic<bool> running{true};
        std::atomic<int>  acquired{0};
        std::thread prober([&] {
            while (running.load()) {
                if (Sein::s_mutex.try_lock()) { Sein::s_mutex.unlock(); acquired.fetch_add(1); }
                ::Sleep(0);
            }
        });

        fx.Sweep();
        running.store(false);
        prober.join();

        check("T12 the log mutex was acquirable DURING the sweep", acquired.load() > 0,
              std::to_string(acquired.load()).c_str());
        check("T12b and the sweep still did its work", !Exists(fx.root / "Game0"));
    }

    {   // ---- [PATH-SEIN-TRAILING-SPACE] the per-process folder name ----
        //
        // Taken raw, a stem ending in a space or in 2+ dots ("Game .exe", "Game...exe") gives Logs\Game \:
        // create_directories succeeds -- Win32 trims the LAST segment and creates "Game" -- but every file opened
        // INSIDE "Game " fails, because an intermediate segment is not trimmed. The whole session would go unlogged,
        // with no notice.
        Fixture fx;
        blk("the process folder name");
        check("P1 'Game .exe' -> 'Game'", Sein::ProcessFolderName(L"Game .exe") == L"Game");
        check("P2 'Game...exe' -> 'Game'", Sein::ProcessFolderName(L"Game...exe") == L"Game");
        check("P3 'My Game  .exe' -> 'My Game'", Sein::ProcessFolderName(L"My Game  .exe") == L"My Game");
        check("P4 interior double space kept", Sein::ProcessFolderName(L"DragonSword  Awakening.exe")
                                                   == L"DragonSword  Awakening");
        check("P5 leading space kept (Win32 keeps it)", Sein::ProcessFolderName(L" Game.exe") == L" Game");
        check("P6 '.exe' (empty stem) -> 'unknown', never loose files in Logs\\",
              Sein::ProcessFolderName(L".exe") == L"unknown");
        check("P7 the nine characters still map to '_'", Sein::ProcessFolderName(L"a?b:c.exe") == L"a_b_c");
        check("P8 a single trailing dot of the stem is trimmed too", Sein::ProcessFolderName(L"Game..exe") == L"Game");
        // The maintainer's letterlike folder name as an exe stem (tools/verify/path_shape_folders.py): kept as is.
        check("P12 a letterlike-symbol stem is kept",
              Sein::ProcessFolderName(L"\u2122 \u2123 \u2124 \u2125 \u03A9 \u2127 \u2128 \u2129 K \u00C5 \u212C \u212D \u212E \u212F \u2130 \u2131 \u2132 \u2133 \u2134 \u2135.exe") == L"\u2122 \u2123 \u2124 \u2125 \u03A9 \u2127 \u2128 \u2129 K \u00C5 \u212C \u212D \u212E \u212F \u2130 \u2131 \u2132 \u2133 \u2134 \u2135");
        check("P11 Win32 trims ASCII space and dot only: an ideographic-space stem is kept",
              Sein::ProcessFolderName(L"\u3000.exe") == L"\u3000");

        // The trap itself, measured through the same calls Sein makes.
        std::error_code ec;
        fs::create_directories(fx.root / L"Game ", ec);
        FILE* bad = _wfsopen((fx.root / L"Game " / L"init-0.log").c_str(), L"ab", _SH_DENYNO);
        check("P9 (the trap) a file inside 'Game ' cannot be opened", bad == nullptr);
        if (bad) fclose(bad);
        const fs::path good = fx.root / Sein::ProcessFolderName(L"Game .exe");
        fs::create_directories(good, ec);
        FILE* ok = _wfsopen((good / L"init-0.log").c_str(), L"ab", _SH_DENYNO);
        check("P10 inside the sanitised folder it can", ok != nullptr);
        if (ok) fclose(ok);
    }

    {   // ---- InitProcessMirror ITSELF, on the trap name ----
        //
        // P1-P10 pin the name function and the trap, not the function that USES the name: InitProcessMirror logging
        // under the raw stem would pass them all. This drives it and reads back what it wrote.
        // ⚠ LAST CASE ON PURPOSE: Sein::Shutdown (needed to close the five files before the fixture removes them)
        // ends buffering for the rest of the process.
        Fixture fx;
        blk("InitProcessMirror logs into the sanitised folder");
        fx.AssertSafe("pre-mirror");
        // Undo what Fixture() presets, so M1-M3 read what InitProcessMirror set -- with s_processDirReady left true,
        // M2 would pass with that assignment deleted (retention then never runs).
        Sein::s_processDir.clear();
        Sein::s_processDirReady = false;
        Sein::s_filesOpen = false;
        Sein::InitProcessMirror(L"Game .exe");
        check("M1 the process folder is <root>\\Game", Sein::s_processDir == fx.root / L"Game");
        check("M2 the folder is ready", Sein::s_processDirReady);
        check("M3 the category files opened", Sein::s_filesOpen);
        Sein::Info("TEST", "sein_retention_test mirror probe %d", 4242);   // an unmapped category goes to init
        Sein::Shutdown();
        std::string text;
        if (FILE* f = _wfsopen((fx.root / L"Game" / L"init-0.log").c_str(), L"rb", _SH_DENYNO)) {
            char buf[4096]; size_t n;
            while ((n = fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, n);
            fclose(f);
        }
        check("M4 the line reached <root>\\Game\\init-0.log",
              text.find("mirror probe 4242") != std::string::npos);
    }

    // [DUMPER-SECOND-COPY-AUTOSTART] Each live file is opened deny-write, so a second writer of a process's logs -- a
    // later copy of the dumper beside a proxy, or a second instance of the same game -- could open none of them, and
    // would log nothing at all unless it logs beside the first.
    {
        Fixture fx;
        blk("InitProcessMirror: a second writer logs beside the first");
        const fs::path primary = fx.root / L"Game";
        std::error_code ec;
        fs::create_directories(primary, ec);
        std::vector<FILE*> held;
        for (const auto& n : Sein::s_fileNames)
            held.push_back(_wfsopen((primary / (std::wstring(n.w) + L"-0.log")).c_str(), L"w", _SH_DENYWR));
        bool allHeld = true;
        for (FILE* f : held) allHeld = allHeld && f != nullptr;
        check("S0 setup: every category's live file is held deny-write, as a first writer holds it", allHeld);
        wchar_t self[MAX_PATH]{};
        ::GetModuleFileNameW(nullptr, self, MAX_PATH);
        const fs::path beside = fx.root / (L"Game." + fs::path(self).stem().wstring() + L"." +
                                           std::to_wstring(::GetCurrentProcessId()));
        Sein::s_filesOpen = false;
        Sein::InitProcessMirror(L"Game.exe");
        check("S1 the second writer's folder is <root>\\Game.<module>.<pid>", Sein::s_processDir == beside);
        check("S2 its category files opened", Sein::s_filesOpen);
        Sein::Info("TEST", "second writer probe %d", 4343);
        Sein::Shutdown();
        std::string text;
        if (FILE* f = _wfsopen((beside / L"init-0.log").c_str(), L"rb", _SH_DENYNO)) {
            char buf[4096]; size_t n;
            while ((n = fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, n);
            fclose(f);
        }
        check("S3 its lines reach that folder", text.find("second writer probe 4343") != std::string::npos);
        check("S4 it says why it logs there", text.find("held by another writer") != std::string::npos);
        check("S5 the first writer's live file is untouched", fs::file_size(primary / L"init-0.log", ec) == 0 && !ec);
        for (FILE* f : held)
            if (f) fclose(f);
    }
    {
        Fixture fx;
        blk("InitProcessMirror: one writer keeps the process folder (control)");
        Sein::s_filesOpen = false;
        Sein::InitProcessMirror(L"Game.exe");
        check("S6 control: with nobody holding the files the logs stay in <root>\\Game", Sein::s_processDir == fx.root / L"Game");
        Sein::Shutdown();
    }

    // ── what a log file holds ───────────────────────────────────────────────────────────────────────────────────────

    // The start of a process: nothing open, lines kept for the files to come.
    auto starts = [&](Fixture& fx) {
        for (auto& r : g_refuse) r.clear();
        g_refuseErrno = 13;
        g_appData = fx.root.wstring();
        const bool ok = Sein::Init();
        fx.root /= fs::path(Grimoire::LOG_FOLDER_NAME) / Grimoire::LOG_SUBFOLDER;
        Write(fx.root / "SENTINEL.ue5test", "sein_retention_test fixture");
        Sein::s_processDirReady = false;
        return ok && Sein::s_logDir == fx.root;
    };
    auto ends = [&](Fixture& fx) { Sein::Shutdown(); fx.root = TempRoot(); };
    const std::string started = "[INFO] [INIT] Logger started | build: sein_retention_test";

    {   Fixture fx;
        blk("START - lines logged before the files are open wait for them");
        check("START: the log folder is the user's own, made if it is not there", starts(fx) && Exists(fx.root));
        const std::string before = Sein::GetTimestamp();
        Sein::InitProcessMirror(L"");
        Sein::Info("INIT", "first %d %s", 7, "seven");
        Sein::Warn("PIPE:cmd", "second");
        Sein::Error("", "third");
        Sein::Debug(nullptr, "fourth");
        Sein::Summary("fifth %d", 5);
        for (int i = 6; i <= 101; ++i) Sein::Info("SCAN", "line %d", i);
        check("START ⭐: a hundred wait, and no more", Sein::s_earlyBuffer.size() == 100 && !Sein::s_filesOpen);
        Sein::Summary("one more");
        check("START: a summary neither", Sein::s_earlyBuffer.size() == 100);
        Sein::InitProcessMirror(L"Game.exe");
        const std::string after = Sein::GetTimestamp();
        const auto init = Lines(fx.root / "Game/init-0.log"), scan = Lines(fx.root / "Game/scan-0.log"), pipe = Lines(fx.root / "Game/pipe-0.log");
        check("START ⭐: ...then each is in its file, in its order", init.size() == 5 && Said(init[0]) == started && Said(init[1]) == "[INFO] [INIT] first 7 seven"
              && Said(init[2]) == "[ERROR] third" && Said(init[3]) == "[DEBUG] fourth" && Said(init[4]) == "[SUMMARY] fifth 5", Joined(init).c_str());
        check("START: ...the warning in its own", pipe.size() == 2 && Said(pipe[0]) == started && Said(pipe[1]) == "[WARN] [PIPE:cmd] second", Joined(pipe).c_str());
        check("START: ...up to the hundredth", scan.size() == 96 && Said(scan[1]) == "[INFO] [SCAN] line 6" && Said(scan.back()) == "[INFO] [SCAN] line 100",
              std::to_string(scan.size()).c_str());
        const std::string told = init.size() > 1 ? init[1].substr(1, 23) : std::string();
        check("START ⭐: a line's time is when it was logged", before <= told && told <= after && told.size() == before.size(), told.c_str());
        check("START: and nothing waits any longer", Sein::s_earlyBuffer.empty() && !Sein::s_buffering);
        Sein::Summary("the end");
        Sein::Info("INIT", "%s", std::string(5000, 'x').c_str());
        const auto more = Lines(fx.root / "Game/init-0.log");
        check("START: a summary goes to init, and a line is in the file at once", more.size() == 7 && Said(more[5]) == "[SUMMARY] the end", Joined(more).c_str());
        check("START: one that is too long is cut, not lost", Said(more.back()) == "[INFO] [INIT] " + std::string(4095, 'x'), std::to_string(more.back().size()).c_str());
        FILE* second = _wfsopen((fx.root / "Game/init-0.log").c_str(), L"a", _SH_DENYNO);
        check("START ⭐: a live log is anybody's to read and nobody else's to write", !more.empty() && !second);
        if (second) fclose(second);
        Sein::Shutdown();
        Sein::Info("INIT", "after the end");
        Sein::Summary("after the end");
        check("START: after the end nothing is written or kept", Lines(fx.root / "Game/init-0.log").size() == 7 && Sein::s_earlyBuffer.empty());
        ends(fx);
    }

    {   Fixture fx;
        blk("ROUTE - which file each category's lines go to");
        starts(fx);
        Sein::InitProcessMirror(L"Game.exe");
        const struct { const char* cat; const char* file; } to[] = {
            { "INIT", "init" }, { "CEP", "init" }, { "SUMMARY", "init" }, { "GOD", "init" }, { "PIP", "init" }, { "PROXY", "init" },
            { "SCAN", "scan" }, { "SCAN:GObj", "scan" }, { "SCAN:GNam", "scan" }, { "SCAN:GWld", "scan" }, { "SCAN:Ver", "scan" }, { "MEM", "scan" },
            { "DYNO", "offsets" }, { "DYNO:Enum", "offsets" }, { "OARR", "offsets" }, { "FNAM", "offsets" },
            { "PIPE", "pipe" }, { "PIPE:svr", "pipe" }, { "PIPE:cmd", "pipe" }, { "PIPE:world", "pipe" }, { "PIPE:watch", "pipe" },
            { "WALK", "walk" }, { "WALK:StructP", "walk" }, { "WALK:ArrayP", "walk" }, { "FLY", "walk" }, { "SEETHRU", "walk" } };
        for (const auto& t : to) Sein::Info(t.cat, "routed");
        for (const auto& t : to) {
            std::string in;
            for (const char* f : { "init", "scan", "offsets", "pipe", "walk" })
                if (Count(Lines(fx.root / "Game" / (std::string(f) + "-0.log")), std::string("[INFO] [") + t.cat + "] routed")) in += f;
            check((std::string("ROUTE: ") + t.cat).c_str(), in == t.file, in.c_str());
        }
        ends(fx);
    }

    {   Fixture fx;
        blk("ARCHIVE - the last run's log is kept under the time it was last written");
        starts(fx);
        const fs::path dir = fx.root / "Game";
        Write(dir / "init-0.log", "last run");         WrittenAt(dir / "init-0.log", 2026, 3, 4, 5, 6, 7);
        Write(dir / "init-1.log", "same second");      WrittenAt(dir / "init-1.log", 2026, 3, 4, 5, 6, 7);
        Write(dir / "init-9.log", "same second too");  WrittenAt(dir / "init-9.log", 2026, 3, 4, 5, 6, 7);
        Write(dir / "init-10.log", "no generation");
        Write(dir / "scan-5.log", "an old generation");  WrittenAt(dir / "scan-5.log", 2025, 12, 31, 23, 59, 58);
        Sein::InitProcessMirror(L"Game.exe");
        auto holds = [&](const char* leaf) { const auto l = Lines(dir / leaf); return l.size() == 1 ? l[0] : std::string("(none)"); };
        check("ARCHIVE ⭐: three of the same second, none over another", holds("init-20260304-050607.log") == "(unfinished) same second"
              && holds("init-20260304-050607-1.log") == "(unfinished) same second too" && holds("init-20260304-050607-2.log") == "(unfinished) last run",
              holds("init-20260304-050607.log").c_str());
        check("ARCHIVE: the numbered ones of old are gone from their names, another file is left", !Exists(dir / "init-1.log") && !Exists(dir / "init-9.log")
              && Exists(dir / "init-10.log") && !Exists(dir / "scan-5.log") && holds("scan-20251231-235958.log") == "(unfinished) an old generation");
        const auto live = Lines(dir / "init-0.log");
        check("ARCHIVE: this run starts its own", live.size() == 1 && Said(live[0]) == started, Joined(live).c_str());
        ends(fx);
    }

    {   Fixture fx;
        blk("ROTATE - a file at its limit is archived, and the lines go on");
        starts(fx);
        const fs::path dir = fx.root / "Game";
        Sein::InitProcessMirror(L"Game.exe");
        auto& pipe = Sein::s_files[Sein::LF_Pipe];
        Sein::Info("PIPE", "early");
        check("ROTATE: what is written is counted", pipe.written == fs::file_size(dir / "pipe-0.log") - 2, std::to_string(pipe.written).c_str());   // a \n is one, not two
        pipe.written = Grimoire::LOG_MAX_SIZE - 1;
        Sein::Info("PIPE", "the last");
        check("ROTATE: below the limit it stays", Lines(dir / "pipe-0.log").size() == 3);
        pipe.written = Grimoire::LOG_MAX_SIZE;
        Sein::Info("PIPE", "the next");
        const auto live = Lines(dir / "pipe-0.log");
        std::vector<fs::path> kept;
        for (const auto& e : fs::directory_iterator(dir)) if (e.path().filename().wstring().rfind(L"pipe-2", 0) == 0) kept.push_back(e.path());
        const auto old = kept.empty() ? std::vector<std::string>() : Lines(kept[0]);
        check("ROTATE ⭐: at it the old one is kept, whole", kept.size() == 1 && old.size() == 3 && Said(old[2]) == "[INFO] [PIPE] the last", Joined(old).c_str());
        check("ROTATE ⭐: ...and the new one says so and takes the line", live.size() == 2 && Said(live[0]) == "[INFO] [INIT] Log rotated | build: sein_retention_test"
              && Said(live[1]) == "[INFO] [PIPE] the next", Joined(live).c_str());
        check("ROTATE: counted from the start again", pipe.written > 0 && pipe.written < 1000, std::to_string(pipe.written).c_str());
        Sein::Info("PIPE", "and on");
        check("ROTATE: once", Lines(dir / "pipe-0.log").size() == 3);
        // The file cannot be opened again: a viewer holds it, or the disk is full.
        g_refuse[0] = L"pipe-0"; g_refuseErrno = 28;
        const size_t initWas = Sein::s_files[Sein::LF_Init].written;
        pipe.written = Grimoire::LOG_MAX_SIZE;
        Sein::Info("PIPE", "homeless");
        Sein::Info("PIPE", "homeless too");
        const auto init = Lines(dir / "init-0.log");
        check("ROTATE ⭐: one that cannot be opened again: said once, and its lines go to init", init.size() == 4
              && Said(init[1]) == "[ERROR] [INIT] Logger: category 'pipe' could not be reopened after rotation (errno=28) — its lines are rerouted here for the rest of this run"
              && Said(init[2]) == "[INFO] [PIPE] homeless" && Said(init[3]) == "[INFO] [PIPE] homeless too", Joined(init).c_str());
        check("ROTATE: ...where they count", Sein::s_files[Sein::LF_Init].written > initWas + 200);
        g_refuse[1] = L"init-0"; g_refuse[2] = L"scan-0";
        Sein::s_files[Sein::LF_Init].written = Grimoire::LOG_MAX_SIZE;
        Sein::Info("INIT", "nor this");
        check("ROTATE: with init gone too, the next file that is open", Count(Lines(dir / "scan-0.log"), "[INFO] [INIT] nor this") == 1);
        for (int i = 1; i < Sein::LF_COUNT; ++i) { Sein::CloseFile(Sein::s_files[i]); }
        Sein::Info("INIT", "nowhere");
        Sein::Summary("nowhere");
        Sein::EmergencyNote("nowhere");
        check("ROTATE: with none open, no crash and nothing written", Count(Lines(dir / "scan-0.log"), "[INFO] [INIT] nowhere") == 0);
        ends(fx);
    }

    {   Fixture fx;
        blk("HELD - another program has the file open and does not let it be renamed");
        starts(fx);
        const fs::path dir = fx.root / "Game";
        const auto hold = [&](const char* leaf) {   // as a log viewer that asks for no delete sharing
            return ::CreateFileW((dir / leaf).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        };
        Write(dir / "init-0.log", "last run\r\n");
        HANDLE viewer = hold("init-0.log");
        Sein::InitProcessMirror(L"Game.exe");
        const auto first = Lines(dir / "init-0.log");
        check("HELD ⭐: at the start, the last run's lines stay and this run's follow", first.size() == 2 && first[0] == "last run" && Said(first[1]) == started, Joined(first).c_str());
        ::CloseHandle(viewer);

        auto& pipe = Sein::s_files[Sein::LF_Pipe];
        Sein::Info("PIPE", "early");
        viewer = hold("pipe-0.log");
        pipe.written = Grimoire::LOG_MAX_SIZE;
        Sein::Info("PIPE", "the next");
        const auto live = Lines(dir / "pipe-0.log");
        check("HELD ⭐: at the limit, what was written is kept and the lines go on", live.size() == 4 && Said(live[1]) == "[INFO] [PIPE] early" && Said(live[3]) == "[INFO] [PIPE] the next", Joined(live).c_str());
        check("HELD: ...and it says it was not archived", live.size() == 4 && Said(live[2]).find("could not be archived") != std::string::npos, Joined(live).c_str());
        check("HELD: counted from there, so it is not tried again on every line", pipe.written > 0 && pipe.written < 1000, std::to_string(pipe.written).c_str());
        ::CloseHandle(viewer);
        pipe.written = Grimoire::LOG_MAX_SIZE;
        Sein::Info("PIPE", "let go");
        const auto after = Lines(dir / "pipe-0.log");
        int kept = 0;
        for (const auto& e : fs::directory_iterator(dir)) if (e.path().filename().wstring().rfind(L"pipe-2", 0) == 0) kept += static_cast<int>(Lines(e.path()).size());
        check("HELD: once let go, the next time archives all of it", kept == 4 && after.size() == 2 && Said(after[1]) == "[INFO] [PIPE] let go", Joined(after).c_str());
        ends(fx);
    }

    {   Fixture fx;
        blk("LONG - a folder with no room for the dated name: nothing holds the file, so it is not kept growing");
        starts(fx);
        const std::wstring game(242 - fx.root.wstring().size() - 1, L'g');   // the live name fits in MAX_PATH, the dated one does not
        const fs::path dir = fx.root / game;
        Sein::InitProcessMirror((game + L".exe").c_str());
        auto& pipe = Sein::s_files[Sein::LF_Pipe];
        Sein::Info("PIPE", "early");
        pipe.written = Grimoire::LOG_MAX_SIZE;
        Sein::Info("PIPE", "the next");
        const auto live = Lines(dir / "pipe-0.log");
        check("LONG: started again", live.size() == 2 && Said(live[0]).find("Log rotated") != std::string::npos && Said(live[1]) == "[INFO] [PIPE] the next", Joined(live).c_str());
        ends(fx);
    }

    {   Fixture fx;
        blk("CLOSED - a file that cannot be opened at the start");
        starts(fx);
        const fs::path dir = fx.root / "Game";
        g_refuse[0] = L"init-0"; g_refuse[1] = L"walk-0"; g_refuseErrno = 2;
        Sein::Info("INIT", "waited");
        Sein::Info("WALK", "waited as well");
        Sein::InitProcessMirror(L"Game.exe");
        Sein::Info("WALK", "later");
        const auto scan = Lines(dir / "scan-0.log");
        check("CLOSED ⭐: said, and what waited for it is in the first that did open", scan.size() == 6 && Said(scan[0]) == started
              && Said(scan[1]) == "[ERROR] [INIT] Logger: category 'init' could not open 'init-0.log' (errno=2) — its lines are rerouted here for this run"
              && Said(scan[2]) == "[ERROR] [INIT] Logger: category 'walk' could not open 'walk-0.log' (errno=2) — its lines are rerouted here for this run"
              && Said(scan[3]) == "[INFO] [INIT] waited" && Said(scan[4]) == "[INFO] [WALK] waited as well" && Said(scan[5]) == "[INFO] [WALK] later", Joined(scan).c_str());
        check("CLOSED: the others say nothing of it", Lines(dir / "pipe-0.log").size() == 1);
        ends(fx);
    }

    {   Fixture fx;
        blk("NONE - no file can be opened at all");
        starts(fx);
        g_refuse[0] = L"*"; g_refuseErrno = 28;
        Sein::Info("INIT", "waiting");
        Sein::InitProcessMirror(L"Game.exe");
        size_t folders = 0;
        for (const auto& e : fs::directory_iterator(fx.root)) folders += e.is_directory();
        check("NONE ⭐: what was logged is kept, and it is not taken for another writer's", Sein::s_earlyBuffer.size() == 1 && Sein::s_buffering && !Sein::s_filesOpen && folders == 1,
              std::to_string(folders).c_str());
        g_refuse[0].clear();
        Sein::InitProcessMirror(L"Game.exe");
        check("NONE: ...for the files that open later", Count(Lines(fx.root / "Game/init-0.log"), "[INFO] [INIT] waiting") == 1);
        ends(fx);
    }

    {   Fixture fx;
        blk("HELD - whose files are held is said by name");
        starts(fx);
        g_refuse[0] = L"*"; g_refuseErrno = 13;
        Sein::InitProcessMirror(L"\u30B2\u30FC\u30E0.exe");
        const bool waits = !Sein::s_filesOpen && Sein::s_processDir.filename().wstring().rfind(L"\u30B2\u30FC\u30E0.", 0) == 0;
        check("HELD: refused beside as well: it still waits", waits && Sein::s_buffering);
        for (auto& r : g_refuse) r.clear();
        fs::create_directories(fx.root / L"\u30B2\u30FC\u30E0");
        std::vector<FILE*> held;
        for (const auto& n : Sein::s_fileNames) held.push_back(_wfsopen((fx.root / L"\u30B2\u30FC\u30E0" / (std::wstring(n.w) + L"-0.log")).c_str(), L"w", _SH_DENYWR));
        Sein::InitProcessMirror(L"\u30B2\u30FC\u30E0.exe");
        const auto init = Lines(Sein::s_processDir / "init-0.log");
        check("HELD ⭐: in letters of any language", init.size() == 2 && Said(init[1]) == "[INFO] [INIT] Logger: the logs in '\xE3\x82\xB2\xE3\x83\xBC\xE3\x83\xA0' are held by another "
              "writer -- another copy of the dumper in this process, or another instance of this game -- so this copy logs in this folder", Joined(init).c_str());
        for (FILE* f : held) if (f) fclose(f);
        ends(fx);
    }

    {   Fixture fx;
        blk("AGES - what the sweep judges a folder by");
        const auto mixed = fx.root / "Mixed", mixed2 = fx.root / "Mixed2", future = fx.root / "Future";
        Write(mixed / "a-0.log"); Write(mixed / "b-0.log");    Backdate(mixed / "a-0.log", keep + 5);
        Write(mixed2 / "a-0.log"); Write(mixed2 / "b-0.log");  Backdate(mixed2 / "b-0.log", keep + 5);
        Write(future / "a-0.log");                             Backdate(future / "a-0.log", -(keep + 5));
        Write(fx.root / "loose.log");                          Backdate(fx.root / "loose.log", keep + 5);
        Write(fx.proc / "init-ahead.log");                     Backdate(fx.proc / "init-ahead.log", -(keep + 5));
        fx.Sweep();
        check("AGES ⭐: by its newest file, wherever that comes", Exists(mixed) && Exists(mixed2));
        check("AGES: one from a clock that ran ahead is kept", Exists(future) && Exists(fx.proc / "init-ahead.log"));
        check("AGES: a file beside the folders is not a folder", Exists(fx.root / "loose.log"));
        check("P13 every character a name cannot hold", Sein::ProcessFolderName(L"a/b\\c:d*e?f\"g<h>i|j.exe") == L"a_b_c_d_e_f_g_h_i_j");
    }

    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
