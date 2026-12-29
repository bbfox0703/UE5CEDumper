// ============================================================
// Sein — 贊恩 (僧侶・記錄者 — Priest, Chronicler)
// Logger: 5-category per-process file logging with rotation
// ============================================================

#include "Sein.h"
#include "Grimoire.h"
#include "BuildStamp.h"

#include <Windows.h>
#include <ShlObj.h>
#include <cstdio>
#include <share.h>       // _SH_DENYWR -- the log must stay READABLE while we hold it open
#include <cstdarg>
#include <cstring>
#include <cerrno>
#include <mutex>
#include <atomic>
#include <filesystem>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <vector>
#include <utility>

namespace fs = std::filesystem;

namespace Sein {

// ================================================================
// Log file categories
// ================================================================

enum LogFile : uint8_t {
    LF_Init = 0,   // init.log    — INIT, CEP, SUMMARY
    LF_Scan,        // scan.log    — SCAN:*, MEM
    LF_Offsets,     // offsets.log — DYNO:*, OARR, FNAM
    LF_Pipe,        // pipe.log    — PIPE:*
    LF_Walk,        // walk.log    — WALK:*, FLY
    LF_COUNT
};

// Both spellings on one line each so they cannot drift: the wide form names the
// file, the narrow one appears in the "this category could not open" notice, which
// is written with snprintf into a file that DID open.
struct LogFileName { const wchar_t* w; const char* a; };
static const LogFileName s_fileNames[LF_COUNT] = {
    { L"init",    "init"    },
    { L"scan",    "scan"    },
    { L"offsets", "offsets" },
    { L"pipe",    "pipe"    },
    { L"walk",    "walk"    },
};

// ================================================================
// Category → file routing (prefix-match, first match wins)
// ================================================================

struct CatMapping {
    const char* prefix;
    uint8_t     prefixLen;
    LogFile     file;
};

// First match wins, so a row must come before any shorter row whose prefix it
// extends — placed after it, it can never match. prefixLen must equal the
// literal's length. CatMapIsWellFormed (below the table) enforces both.
static constexpr CatMapping s_catMap[] = {
    { "WALK:StructP",  12, LF_Walk    },
    { "WALK:ArrayP",   11, LF_Walk    },
    { "PIPE:world",    10, LF_Pipe    },
    { "PIPE:watch",    10, LF_Pipe    },
    { "DYNO:Enum",      9, LF_Offsets },
    { "SCAN:GObj",      9, LF_Scan    },
    { "SCAN:GNam",      9, LF_Scan    },
    { "SCAN:GWld",      9, LF_Scan    },
    { "SCAN:Ver",       8, LF_Scan    },
    { "PIPE:svr",       8, LF_Pipe    },
    { "PIPE:cmd",       8, LF_Pipe    },
    { "SUMMARY",        7, LF_Init    },
    { "INIT",           4, LF_Init    },
    { "SCAN",           4, LF_Scan    },
    { "DYNO",           4, LF_Offsets },
    { "OARR",           4, LF_Offsets },
    { "FNAM",           4, LF_Offsets },
    { "WALK",           4, LF_Walk    },
    { "FLY",            3, LF_Walk    },   // Dunste fly worker (movement-related)
    { "PIPE",           4, LF_Pipe    },
    { "CEP",            3, LF_Init    },
    { "PROXY",          5, LF_Init    },   // what the loaded proxy DLL is, said at start
    { "SEETHRU",        7, LF_Walk    },   // Schlacht's worker, beside the other gameplay workers
    { "MEM",            3, LF_Scan    },
};

// Both table rules fail silently at runtime — every category still lands in SOME
// file — so they are checked here, at compile time.
static constexpr bool CatMapIsWellFormed() {
    for (size_t j = 0; j < std::size(s_catMap); ++j) {
        const char* p = s_catMap[j].prefix;
        size_t len = 0;
        while (p[len] != '\0') ++len;
        if (len != static_cast<size_t>(s_catMap[j].prefixLen)) return false;  // hand-typed length drifted
        for (size_t i = 0; i < j; ++i) {
            const char* q = s_catMap[i].prefix;
            size_t k = 0;
            while (q[k] != '\0' && q[k] == p[k]) ++k;
            if (q[k] == '\0') return false;   // row i is a prefix of row j: row j can never match
        }
    }
    return true;
}
static_assert(CatMapIsWellFormed(),
              "s_catMap: a prefixLen differs from its literal, or a row is shadowed by an earlier row");

static LogFile ResolveFile(const char* cat) {
    if (!cat || cat[0] == '\0') return LF_Init;
    for (const auto& m : s_catMap) {
        if (strncmp(cat, m.prefix, m.prefixLen) == 0) return m.file;
    }
    return LF_Init;  // fallback: unknown categories go to init.log
}

// ================================================================
// Per-file state
// ================================================================

struct LogFileState {
    FILE*          file    = nullptr;
    size_t         written = 0;
    fs::path       currentPath;
    std::wstring   baseName;
    const char*    baseNameA = "?";   // narrow twin, for the failure notices
};

static std::mutex     s_mutex;
static LogFileState   s_files[LF_COUNT];
static bool           s_filesOpen   = false;
static fs::path       s_logDir;                 // base: %LOCALAPPDATA%\UE5CEDumper\Logs
static fs::path       s_processDir;             // per-process subfolder
// TRUE only once s_processDir has actually been CREATED. Not derivable from
// `s_processDir.empty()`: InitProcessMirror assigns it BEFORE create_directories,
// so on the create-failure bail it is non-empty and names a directory that does not
// exist — and PruneStaleProcessFolders' own-folder guard is `fs::equivalent(entry,
// keep, ec)`, which is INERT against a nonexistent `keep`. Sweeping then could
// delete the folder we are about to log into.
static bool           s_processDirReady = false;

// Early buffering: lines logged before InitProcessMirror opens files
static std::vector<std::pair<LogFile, std::string>> s_earlyBuffer;
static bool           s_buffering   = true;
static constexpr size_t EARLY_BUFFER_MAX = 100;

// ================================================================
// Helpers
// ================================================================

static fs::path GetLogDirectory() {
    wchar_t* appdata = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &appdata))) {
        fs::path dir = fs::path(appdata) / Grimoire::LOG_FOLDER_NAME / Grimoire::LOG_SUBFOLDER;
        CoTaskMemFree(appdata);
        return dir;
    }
    return fs::path(L".");
}

static std::string GetTimestamp() {
    // Use the Win32 GetLocalTime() API, NOT the CRT localtime_s/std::put_time
    // path. The CRT path triggers __tzset() + locale-facet init on first use,
    // which dereferences not-yet-ready CRT/process global state and AVs when
    // this DLL is loaded EARLY in a host EXE's static-import graph (its DllMain
    // runs before the process is "warm"). A dxgi.dll proxy can be such a case: in
    // a host that imports dxgi before d3d11, our DllMain's very first log line
    // would fault inside __tzset; the version.dll/dinput8.dll proxies escape it
    // only because they load late.
    // GetLocalTime reads the system clock + timezone via ntdll with zero CRT
    // global dependency, so it is safe at any load time.
    SYSTEMTIME st;
    GetLocalTime(&st);

    char buf[32];
    snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u:%02u.%03u",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute,
             st.wSecond, st.wMilliseconds);
    return std::string(buf);
}

// ================================================================
// Retention — archive by timestamp, then prune by age
// ================================================================
//
// The scheme here is:
//
//   <base>-0.log                 where the current run writes. Readers, docs and the UI
//                                depend on this, so it is deliberately unchanged. It starts
//                                with the last run's lines when a program held that file at the
//                                start; the newest "Logger started" line is where this run begins.
//   <base>-YYYYMMDD-HHMMSS.log   an archived earlier run
//   anything older than Grimoire::LOG_RETENTION_DAYS is deleted at startup
//
// The archive name is stamped from the file's OWN last-write time, never from
// "now". That is what makes the age prune honest — a log written a month ago but
// archived today still prunes on its real date. Stamping with the archive time
// would silently resurrect stale data for another full retention window.
//
// Why not a generation shuffle: it runs on EVERY process start, not only on size,
// so N launches of one game in an afternoon would evict everything ahead of them
// no matter how recent. An age policy cannot be expressed as a file count.

// Enumerate `dir` WITHOUT the throwing increment.
//
// A range-for over `fs::directory_iterator` advances with `operator++()`, which is
// the THROWING overload. `directory_iterator(p, ec)` only reports CONSTRUCTION
// failures — and on construction failure it compares equal to end(), so the loop
// body never runs and any `if (ec) break;` written INSIDE it is dead code. A
// mid-enumeration failure (a file vanishing under the cursor, an ACL change,
// FindNextFileW failing) would therefore throw a `filesystem_error` out of a sweep
// that must not throw. This file contains no `catch` at all and the DLL builds with
// /EHa, so that would unwind out of `InitProcessMirror` into DLL_PROCESS_ATTACH.
//
// Returns false when enumeration failed at ANY point — construction OR increment.
// Callers must not read that as "the directory is empty": the two are different
// facts, and one of them is a reason to delete things.
template <typename Fn>
static bool ForEachDirEntry(const fs::path& dir, Fn&& fn) {
    std::error_code ec;
    fs::directory_iterator it(dir, ec);
    if (ec) return false;

    const fs::directory_iterator last{};
    while (it != last) {
        fn(*it);
        it.increment(ec);
        if (ec) return false;
    }
    return true;
}

static bool FileWriteTime(const fs::path& p, FILETIME& out) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fad)) return false;
    out = fad.ftLastWriteTime;
    return true;
}

static ULONGLONG AsU64(const FILETIME& ft) {
    ULARGE_INTEGER u;
    u.LowPart  = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return u.QuadPart;
}

// FILETIME ticks are 100 ns, so one day is 24*60*60*10^7.
static constexpr ULONGLONG kTicksPerDay = 864000000000ULL;

static ULONGLONG RetentionTicks() {
    return static_cast<ULONGLONG>(Grimoire::LOG_RETENTION_DAYS) * kTicksPerDay;
}

// "YYYYMMDD-HHMMSS" in LOCAL time. Uses the Win32 conversion rather than the CRT
// for the same reason GetTimestamp() does — see the comment there.
static std::wstring StampFor(const FILETIME& ft) {
    FILETIME local{};
    SYSTEMTIME st{};
    if (!FileTimeToLocalFileTime(&ft, &local)) return std::wstring();
    if (!FileTimeToSystemTime(&local, &st))    return std::wstring();
    wchar_t buf[32];
    swprintf(buf, 32, L"%04u%02u%02u-%02u%02u%02u",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return std::wstring(buf);
}

// Rename `src` to <base>-<its own mtime>.log. A file another program holds stays where it is; on any other failure
// it is removed rather than left behind: an un-archivable log would otherwise be invisible to
// the age prune (which keys on the dated name's mtime) and accumulate forever.
static void ArchiveByWriteTime(const fs::path& src, const fs::path& dir,
                               const wchar_t* baseName) {
    std::error_code ec;
    if (!fs::exists(src, ec)) return;

    FILETIME ft{};
    std::wstring stamp;
    if (FileWriteTime(src, ft)) stamp = StampFor(ft);
    if (stamp.empty()) { fs::remove(src, ec); return; }

    // Two rotations inside the same second are possible on a busy category
    // (8 MB fills fast during a scan), so disambiguate rather than overwrite.
    for (int dup = 0; dup < 100; ++dup) {
        std::wstring name = std::wstring(baseName) + L"-" + stamp;
        if (dup > 0) name += L"-" + std::to_wstring(dup);
        name += L".log";
        auto dst = dir / name;
        if (!fs::exists(dst, ec)) {
            fs::rename(src, dst, ec);
            if (!ec) return;
            // Another program has it open: kept, its next opening appends to it, and the next rotation tries again. A
            // remove here could succeed if the program let go meanwhile, and take everything written so far.
            if (ec.value() == ERROR_SHARING_VIOLATION) return;
            break;                 // it would fail every time (a path too long): removed, or it grows for good
        }
    }
    fs::remove(src, ec);
}

// Delete archived logs past the retention window. Only touches *.log, and never
// the live -0.log (callers archive that first, so it does not exist here).
// One error_code for ITERATION, a fresh one per filesystem call. A shared ec lets a
// failed fs::remove poison the loop's own `if (ec) break`: the first undeletable entry
// ends the sweep — and because enumeration order is stable, at the SAME entry on every
// launch, so the advertised 21-day retention would silently stop applying past that
// point forever. One locked file is enough to do that.
static void PruneAgedLogs(const fs::path& dir) {
    FILETIME nowFt{};
    GetSystemTimeAsFileTime(&nowFt);
    const ULONGLONG now    = AsU64(nowFt);
    const ULONGLONG maxAge = RetentionTicks();

    // Enumeration failure (either end) just ends the sweep early — same outcome the
    // old `if (iterEc) break;` intended, minus the throw. Nothing is deleted on the
    // strength of a partial read here because each decision is per-file.
    ForEachDirEntry(dir, [&](const fs::directory_entry& entry) {
        std::error_code ec;
        if (!entry.is_regular_file(ec)) return;
        if (entry.path().extension() != L".log") return;

        FILETIME ft{};
        if (!FileWriteTime(entry.path(), ft)) return;
        const ULONGLONG t = AsU64(ft);
        // A failure here is per-file and must not stop the sweep.
        if (now > t && (now - t) > maxAge) fs::remove(entry.path(), ec);
    });
}

// One-time migration of the pre-retention numbered generations (-1 .. -9).
// Without this they orphan: nothing rotates them any more, and the age prune
// would only reach them once they aged out on their own.
static void MigrateLegacyGenerations(const fs::path& dir, const wchar_t* baseName) {
    std::error_code ec;
    for (int i = 1; i <= 9; ++i) {
        auto legacy = dir / (std::wstring(baseName) + L"-" + std::to_wstring(i) + L".log");
        if (fs::exists(legacy, ec)) ArchiveByWriteTime(legacy, dir, baseName);
    }
}

// Append one already-formatted line to the first category whose file is open,
// bypassing WriteToFile (and therefore RotateIfNeeded), so a caller that is
// already handling a failed rotation can never re-enter it.
// LF_Init is index 0, so it is preferred — matching ResolveFile's own fallback.
static void EmergencyNote(const char* line) {
    for (int i = 0; i < LF_COUNT; ++i) {
        if (!s_files[i].file) continue;
        int n = fprintf(s_files[i].file, "%s\n", line);
        if (n > 0) s_files[i].written += static_cast<size_t>(n);
        fflush(s_files[i].file);
        return;
    }
}

static void RotateIfNeeded(LogFileState& fs_state) {
    if (fs_state.written < Grimoire::LOG_MAX_SIZE) return;

    fflush(fs_state.file);
    fclose(fs_state.file);
    fs_state.file = nullptr;

    ArchiveByWriteTime(fs_state.currentPath, fs_state.currentPath.parent_path(),
                       fs_state.baseName.c_str());

    // ⛔ _wfsopen, NOT _wfopen_s. `fopen_s`/`_wfopen_s` open with EXCLUSIVE (deny
    // read/write) access -- documented CRT behaviour, and the one difference from `_wfopen`
    // that matters here: with the _s form every live `<cat>-0.log` answers
    // ERROR_SHARING_VIOLATION (32) to EVERY reader -- no tail, no rig, no operator -- for as
    // long as the game runs. That silently breaks the capture method that
    // docs/verification-register.md and docs/log-verification-checklist.md are built on,
    // and it is invisible from the UI.
    // _wfsopen takes the share mode explicitly (_SH_DENYWR: we stay the only writer,
    // anyone may read) and, being an underscore-prefixed CRT extension rather than a
    // deprecated ISO name, raises no C4996 in the test target. errno is read only on the
    // failure path and immediately, so the clobber window the sibling call site documents
    // cannot open either.
    //
    // Appending, not truncating: a reader that does not share deletion makes the rename AND the remove above fail, and
    // the file still holds everything written so far. It goes on in place, and the next time at the limit tries again.
    std::error_code ec;
    const bool stillThere = fs::exists(fs_state.currentPath, ec);
    fs_state.file = _wfsopen(fs_state.currentPath.c_str(), L"a", _SH_DENYWR);
    const errno_t reopenErr = fs_state.file ? 0 : errno;
    fs_state.written = 0;

    if (fs_state.file) {
        auto ts = GetTimestamp();
        int n = fprintf(fs_state.file, stillThere
                            ? "[%s] [WARN] [INIT] Log could not be archived (another program may hold it): it goes on here | build: %s\n"
                            : "[%s] [INFO] [INIT] Log rotated | build: %s\n",
                        ts.c_str(), BuildStamp::VersionString());
        if (n > 0) fs_state.written += static_cast<size_t>(n);
        fflush(fs_state.file);
    } else {
        // The reopen failed (disk full, a viewer holding the file). The
        // category is dead for the rest of the process: WriteToFile's leading null
        // check means RotateIfNeeded is never reached again, so `written = 0` above
        // is not what strands it — the handle is. WriteLog reroutes this
        // category's lines to a file that IS open; say so once, or a later grep
        // reads the silence as "that code path never ran".
        auto ts = GetTimestamp();
        char line[384];
        snprintf(line, sizeof(line),
                 "[%s] [ERROR] [INIT] Logger: category '%s' could not be reopened after "
                 "rotation (errno=%d) — its lines are rerouted here for the rest of this run",
                 ts.c_str(), fs_state.baseNameA, reopenErr);
        EmergencyNote(line);
    }
}

// ================================================================
// Init / open / close files
// ================================================================

// Returns false when the category's -0.log could not be opened. THE CALLER MUST
// HONOUR IT: a category that did not open must not be treated as open.
[[nodiscard]] static bool OpenFileInDir(LogFileState& fs_state, const fs::path& dir,
                          const LogFileName& name, int* outErr) {
    const wchar_t* baseName = name.w;
    fs_state.baseName    = baseName;
    fs_state.baseNameA   = name.a;
    fs_state.currentPath = dir / (std::wstring(baseName) + L"-0.log");

    MigrateLegacyGenerations(dir, baseName);
    ArchiveByWriteTime(fs_state.currentPath, dir, baseName);   // last run -> dated archive

    // ⛔ _wfsopen, NOT _wfopen_s -- see RotateIfNeeded above: the _s form opens EXCLUSIVELY
    // and makes the live log unreadable to every other process for the life of the game.
    // _SH_DENYWR keeps us the sole writer while leaving the file readable. errno is
    // captured on the spot: the failure notice is written only after the later open
    // attempts, which would clobber it. Appending: the last run's file is still there when a reader kept it from being
    // archived, and its lines are worth keeping.
    fs_state.file = _wfsopen(fs_state.currentPath.c_str(), L"a", _SH_DENYWR);
    const errno_t openErr = fs_state.file ? 0 : errno;
    if (!fs_state.file) {
        if (outErr) *outErr = (openErr != 0) ? openErr : EACCES;
        return false;
    }
    fs_state.written = 0;

    auto ts = GetTimestamp();
    int n = fprintf(fs_state.file, "[%s] [INFO] [INIT] Logger started | build: %s\n",
                    ts.c_str(), BuildStamp::VersionString());
    if (n > 0) fs_state.written += static_cast<size_t>(n);
    fflush(fs_state.file);
    return true;
}

static void CloseFile(LogFileState& fs_state) {
    if (fs_state.file) {
        fflush(fs_state.file);
        fclose(fs_state.file);
        fs_state.file = nullptr;
    }
}

// Pick the file a line for `target` should actually land in: itself when its
// handle is open, otherwise the first category that IS open (LF_Init is index 0,
// so it wins — the same fallback ResolveFile already uses for unknown categories).
// Returns LF_COUNT when nothing is open at all.
//
// This is what stops a failed open from silently swallowing a category for the
// whole session. Without it log verification itself is misled: a grep that finds
// nothing reads as "this code path never ran" when the truth is "the file never
// opened".
static LogFile ResolveSink(LogFile target) {
    if (s_files[target].file) return target;
    for (int i = 0; i < LF_COUNT; ++i)
        if (s_files[i].file) return static_cast<LogFile>(i);
    return LF_COUNT;
}

// Write a pre-formatted line to a file
static void WriteToFile(LogFileState& fs_state, const char* line) {
    if (!fs_state.file) return;
    RotateIfNeeded(fs_state);
    // RotateIfNeeded RETURNS VOID and can leave `file` null: it closes the old handle
    // unconditionally, and the reopen can fail (disk full — the 21-day
    // retention has no size cap — or a viewer holding the file open). fprintf on a NULL
    // FILE* hits the UCRT invalid-parameter handler, which terminates the INJECTED GAME
    // with no message. Logging is best-effort; the game is not.
    //
    // The line that TRIGGERED the failed rotation would otherwise still be the one
    // line lost — WriteLog picked this sink while the handle was alive. Hand it to
    // EmergencyNote, which writes to the first surviving file without re-entering
    // rotation. Every LATER line for this category is rerouted by ResolveSink.
    if (!fs_state.file) { EmergencyNote(line); return; }
    int written = fprintf(fs_state.file, "%s\n", line);
    if (written > 0) fs_state.written += static_cast<size_t>(written);
    fflush(fs_state.file);
}

// ================================================================
// Process folder cleanup
// ================================================================

// Age-based, matching the file policy: a per-process folder goes when NOTHING in
// it has been written for LOG_RETENTION_DAYS. Judging by the newest file inside
// (not the folder's own mtime, which Windows does not reliably bump on writes to
// existing children) is also what makes this safe while another game is running:
// a live folder's files are seconds old, so it can never be selected.
//
// `keep` is the folder this process owns and is never removed, even in the
// pathological case of a system clock jump.
static void PruneStaleProcessFolders(const fs::path& parentDir, const fs::path& keep) {
    FILETIME nowFt{};
    GetSystemTimeAsFileTime(&nowFt);
    const ULONGLONG now    = AsU64(nowFt);
    const ULONGLONG maxAge = RetentionTicks();

    // Same per-entry error_code discipline as PruneAgedLogs: an undeletable folder
    // (a game still running, a viewer holding a file) must cost that folder, not the
    // rest of the sweep. Each entry declares fresh error_codes and the non-throwing
    // overloads are used, so no failure carries over to the next entry or ends the loop.
    ForEachDirEntry(parentDir, [&](const fs::directory_entry& entry) {
        std::error_code ec;
        if (!entry.is_directory(ec)) return;
        if (fs::equivalent(entry.path(), keep, ec)) return;

        ULONGLONG newest = 0;
        bool sawFile = false;
        const bool enumerated = ForEachDirEntry(entry.path(),
            [&](const fs::directory_entry& sub) {
                FILETIME ft{};
                if (!FileWriteTime(sub.path(), ft)) return;
                sawFile = true;
                const ULONGLONG t = AsU64(ft);
                if (t > newest) newest = t;
            });

        // Could not FULLY enumerate it — leave it alone rather than guess it is
        // empty. This covers a mid-iteration failure as well as a construction
        // failure. The distinction is not academic here — the very next branch
        // DELETES the folder when it saw no files, and a half-read folder must never
        // reach it.
        if (!enumerated) return;

        std::error_code rmEc;
        // An empty folder is removable immediately; there is nothing to retain.
        if (!sawFile) { fs::remove_all(entry.path(), rmEc); return; }
        if (now > newest && (now - newest) > maxAge) fs::remove_all(entry.path(), rmEc);
    });
}

// ================================================================
// Core write functions
// ================================================================

static void WriteLog(const char* level, const char* cat, const char* fmt, va_list args) {
    std::lock_guard<std::mutex> lock(s_mutex);

    auto ts = GetTimestamp();
    char msgBuf[4096];
    vsnprintf(msgBuf, sizeof(msgBuf), fmt, args);

    char lineBuf[4352];
    if (cat && cat[0] != '\0') {
        snprintf(lineBuf, sizeof(lineBuf), "[%s] [%s] [%s] %s", ts.c_str(), level, cat, msgBuf);
    } else {
        snprintf(lineBuf, sizeof(lineBuf), "[%s] [%s] %s", ts.c_str(), level, msgBuf);
    }

    LogFile target = ResolveFile(cat);

    if (s_filesOpen) {
        LogFile sink = ResolveSink(target);
        if (sink != LF_COUNT) WriteToFile(s_files[sink], lineBuf);
    } else if (s_buffering && s_earlyBuffer.size() < EARLY_BUFFER_MAX) {
        s_earlyBuffer.emplace_back(target, std::string(lineBuf));
    }
}

static void WriteSummary(const char* fmt, va_list args) {
    std::lock_guard<std::mutex> lock(s_mutex);

    auto ts = GetTimestamp();
    char msgBuf[4096];
    vsnprintf(msgBuf, sizeof(msgBuf), fmt, args);

    char lineBuf[4352];
    snprintf(lineBuf, sizeof(lineBuf), "[%s] [SUMMARY] %s", ts.c_str(), msgBuf);

    if (s_filesOpen) {
        LogFile sink = ResolveSink(LF_Init);
        if (sink != LF_COUNT) WriteToFile(s_files[sink], lineBuf);
    } else if (s_buffering && s_earlyBuffer.size() < EARLY_BUFFER_MAX) {
        s_earlyBuffer.emplace_back(LF_Init, std::string(lineBuf));
    }
}

// ================================================================
// Public API
// ================================================================

bool Init() {
    std::lock_guard<std::mutex> lock(s_mutex);

    s_logDir = GetLogDirectory();
    std::error_code ec;
    fs::create_directories(s_logDir, ec);

    // Enable early buffering — files will be opened in InitProcessMirror
    s_buffering = true;
    s_earlyBuffer.clear();
    s_earlyBuffer.reserve(EARLY_BUFFER_MAX);
    s_filesOpen = false;

    return true;
}

// The per-process log folder's name, from the host exe's leaf: the stem (last extension dropped), the nine
// characters a file name cannot hold made '_', then TRAILING spaces and dots trimmed -- [PATH-SEIN-TRAILING-SPACE].
// Win32 trims those from the LAST path segment only: for "Game .exe" create_directories would make "Game", every file
// opened inside "Game " would then fail, and the session would go unlogged with no notice. An empty result ('.exe') is
// "unknown", never Logs\ itself. The UI derives the same name (ProxyImportAnalyzer.ProcessLogFolderName, which
// LoggingService's mirror uses too) -- change the three together.
std::wstring ProcessFolderName(const std::wstring& processName) {
    std::wstring safeName = processName;
    auto dotPos = safeName.rfind(L'.');
    if (dotPos != std::wstring::npos) safeName = safeName.substr(0, dotPos);
    for (wchar_t& c : safeName) {
        if (c == L'/' || c == L'\\' || c == L':' || c == L'*' ||
            c == L'?' || c == L'"' || c == L'<' || c == L'>' || c == L'|') {
            c = L'_';
        }
    }
    while (!safeName.empty() && (safeName.back() == L' ' || safeName.back() == L'.')) safeName.pop_back();
    if (safeName.empty()) safeName = L"unknown";
    return safeName;
}

// [DUMPER-SECOND-COPY-AUTOSTART] The folder a SECOND writer of a process's logs uses. Each live -0.log is opened
// deny-write, so while one writer holds them -- another copy of the dumper in this process (a proxy, then a later
// injection), or another instance of the same game -- a second one would open none and log nothing at all. It
// writes beside the first instead, in <process folder>.<its module>.<pid>; the retention sweep ages that folder like any.
static std::wstring SecondWriterFolderName(const std::wstring& processFolder, const std::wstring& moduleStem,
                                           unsigned long pid) {
    return processFolder + L"." + moduleStem + L"." + std::to_wstring(pid);
}

// The stem of the image this code is in: UE5Dumper, dxgi, ... (the test executable in a test).
static std::wstring OwnModuleStem() {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&OwnModuleStem), &self))
        return L"module";
    wchar_t path[MAX_PATH] = {};
    if (!GetModuleFileNameW(self, path, MAX_PATH)) return L"module";
    return fs::path(path).stem().wstring();
}

// Every category failed as a sharing violation: another writer holds them. A partial failure is something else, and
// is rerouted into the files that did open.
static bool AllHeldByAnotherWriter(const int (&errs)[LF_COUNT]) {
    for (int e : errs)
        if (e != EACCES) return false;
    return true;
}

void InitProcessMirror(const std::wstring& processName) {
    std::lock_guard<std::mutex> lock(s_mutex);

    if (processName.empty()) return;

    s_processDir = s_logDir / ProcessFolderName(processName);
    std::error_code ec;
    fs::create_directories(s_processDir, ec);
    if (ec) return;
    s_processDirReady = true;

    // Open every category file. Each archives its own previous -0.log first.
    //
    // The bool is HONOURED: a failed category would otherwise be dead for the process
    // with nothing said anywhere, and the early buffer flushed into its NULL FILE* and
    // then clear()ed — destroying lines that another, healthy file can take.
    bool opened[LF_COUNT] = {};
    int  openErr[LF_COUNT] = {};
    int  openCount = 0;
    for (int i = 0; i < LF_COUNT; ++i) {
        opened[i] = OpenFileInDir(s_files[i], s_processDir, s_fileNames[i], &openErr[i]);
        if (opened[i]) ++openCount;
    }

    // [DUMPER-SECOND-COPY-AUTOSTART] Another writer holds every live file: log beside it rather than not at all.
    std::wstring heldFolder;
    if (openCount == 0 && AllHeldByAnotherWriter(openErr)) {
        const std::wstring folder = ProcessFolderName(processName);
        const fs::path beside = s_logDir / SecondWriterFolderName(folder, OwnModuleStem(), GetCurrentProcessId());
        std::error_code besideErr;
        fs::create_directories(beside, besideErr);
        if (!besideErr) {
            heldFolder = folder;
            s_processDir = beside;
            for (int i = 0; i < LF_COUNT; ++i) {
                opened[i] = OpenFileInDir(s_files[i], s_processDir, s_fileNames[i], &openErr[i]);
                if (opened[i]) ++openCount;
            }
        }
    }

    if (openCount > 0) {
        s_filesOpen = true;
        s_buffering = false;

        // Name the failures FIRST, so the top of the surviving log says which
        // categories are missing and where their lines went. Written with snprintf
        // + WriteToFile rather than through Sein::Warn on purpose: WriteLog takes
        // s_mutex, this function already holds it, and std::mutex is not recursive.
        for (int i = 0; i < LF_COUNT; ++i) {
            if (opened[i]) continue;
            auto ts = GetTimestamp();
            char line[512];
            snprintf(line, sizeof(line),
                     "[%s] [ERROR] [INIT] Logger: category '%s' could not open "
                     "'%s-0.log' (errno=%d) — its lines are rerouted here for this run",
                     ts.c_str(), s_fileNames[i].a, s_fileNames[i].a, openErr[i]);
            LogFile sink = ResolveSink(static_cast<LogFile>(i));
            if (sink != LF_COUNT) WriteToFile(s_files[sink], line);
        }

        if (!heldFolder.empty()) {
            char folderA[MAX_PATH * 3] = {};
            WideCharToMultiByte(CP_UTF8, 0, heldFolder.c_str(), -1, folderA, static_cast<int>(sizeof(folderA)), nullptr,
                                nullptr);
            auto ts = GetTimestamp();
            char line[1024];
            snprintf(line, sizeof(line),
                     "[%s] [INFO] [INIT] Logger: the logs in '%s' are held by another writer -- another copy of the "
                     "dumper in this process, or another instance of this game -- so this copy logs in this folder",
                     ts.c_str(), folderA);
            LogFile sink = ResolveSink(LF_Init);
            if (sink != LF_COUNT) WriteToFile(s_files[sink], line);
        }

        // Flush the early buffer, rerouting anything whose own category did not
        // open so no buffered line is thrown away.
        for (auto& [target, line] : s_earlyBuffer) {
            LogFile sink = ResolveSink(target);
            if (sink != LF_COUNT) WriteToFile(s_files[sink], line.c_str());
        }
        s_earlyBuffer.clear();
        s_earlyBuffer.shrink_to_fit();
    }
    // else: NOTHING opened. Keep buffering and keep the buffer — it is capped at
    // EARLY_BUFFER_MAX, so the cost is bounded, and clearing it would destroy the
    // only record of the run for no gain. The retention sweeps below are unaffected
    // by our own files and still run.

    // The retention sweep does not run here, under the loader lock: it is
    // RunRetentionSweep() below, called by DllMain — see the contract in Sein.h. It must
    // run AFTER the files are open, so the live -0.log of every category already exists
    // and the archives are the only *.log left to age out; that call site is later still.
}

// Latched one-shot. The sweep is pure maintenance and there is nothing to gain from
// running it twice in a process; the latch is what lets DllMain call it from either the
// inline (CE host) or the threaded path without either having to know about the other.
static std::atomic<bool> s_sweepDone{false};

void RunRetentionSweep() {
    // ORDER IS THE POINT: copy under the lock, RELEASE, then sweep unlocked.
    //
    // Holding s_mutex across the sweep would MOVE the stall — off the loader lock and onto
    // every thread that logs. And the obvious shape (one lock_guard at the top of this
    // function) SELF-DEADLOCKS: the !ready branch below calls LOG_WARN, WriteLog takes
    // s_mutex unconditionally, and std::mutex is not recursive. Nothing the sweep touches
    // is shared state: PruneAgedLogs only deletes *.log ARCHIVES in our own folder (the
    // live -0.log files are open and carry a current mtime), and PruneStaleProcessFolders
    // is explicitly told to keep ours.
    fs::path logDir, procDir;
    bool ready = false;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        logDir  = s_logDir;
        procDir = s_processDir;
        ready   = s_processDirReady;
    }

    if (!ready) {
        // Not an error worth a dialog, but it must not be SILENT: it means the sweep was
        // called before InitProcessMirror succeeded, so retention did not run this session.
        LOG_WARN("Sein::RunRetentionSweep: per-process folder not ready — retention skipped");
        return;
    }

    // Latch AFTER the readiness check, so an early call does not consume the one-shot and
    // leave a later, valid call doing nothing.
    if (s_sweepDone.exchange(true)) return;

    // Timed and LOGGED: deferred work leaves no other trace that it ran, and the line is
    // also the measurement -- a sweep suspected of being slow has its number in the log.
    const ULONGLONG t0 = ::GetTickCount64();
    PruneAgedLogs(procDir);
    PruneStaleProcessFolders(logDir, procDir);
    LOG_INFO("Sein::RunRetentionSweep: retention sweep done in %llu ms (off the loader lock)",
             static_cast<unsigned long long>(::GetTickCount64() - t0));
}

void Shutdown() {
    std::lock_guard<std::mutex> lock(s_mutex);
    for (int i = 0; i < LF_COUNT; ++i) {
        CloseFile(s_files[i]);
    }
    s_filesOpen = false;
    s_buffering = false;
    s_earlyBuffer.clear();
}

void SetChannel(LogChannel /*ch*/) {
    // No-op: category routing replaces channel switching
}

LogChannel GetChannel() {
    return LogChannel::Scan;  // No-op
}

void Info(const char* cat, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLog("INFO", cat, fmt, args);
    va_end(args);
}

void Error(const char* cat, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLog("ERROR", cat, fmt, args);
    va_end(args);
}

void Warn(const char* cat, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLog("WARN", cat, fmt, args);
    va_end(args);
}

void Debug(const char* cat, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLog("DEBUG", cat, fmt, args);
    va_end(args);
}

void Summary(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteSummary(fmt, args);
    va_end(args);
}

} // namespace Sein
