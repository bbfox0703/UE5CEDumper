// land_handoff_test.cpp
// UE5CEDumper -- two or more copies of the dumper in one process (Land.cpp): who takes over from whom, and how.
//
// WHAT IT DRIVES
//   Land's runtime half: RetireEarlierCopies and the hand-off thread it starts, AnyCopyToRetire, RetireInFlight,
//   BeginYield / FinishYield, RouteExport behind the LAND_FORWARD macros, and through the #include the mailbox's
//   take-over. The decisions in Land.h are dll_helpers_test's.
//
// WHAT IS REAL
//   The other copies: landcopy_fixture.dll, copied under several names and loaded, so the module list, its order,
//   GetProcAddress and the VERSIONINFO are the loader's own. The threads, the start lock, the process-wide pass lock.
//   This copy is one of those DLLs too -- g_hDllModule names it -- so copies exist before and after it.
//
// WHAT IS FAKED
//   What each copy's exports do (LandCopyHooks), Mimic::AdoptMailbox, Schlacht::AdoptLeftovers, Dunste::ExpectLeftover,
//   the build number, and Sein, which records every line. All write one event list, so a check can order them.
//
// WHY IT #includes THE .cpp
//   The hand-off state, the list of copies taken over and the start lock are statics: a block starts from none.
//
// THE SEAM
//   Inside Land.cpp only, the 30 s and 120 s waits are variables of this file's -- long unless a block is about running
//   out of one, so a slow machine fails nothing -- and CreateThread / CreateMutexW can be told to fail. The static_asserts under the include prove the shipped values are untouched.

#include "../src/Grimoire.h"
#include "../src/Land.h"

#include <process.h>
#include <windows.h>

#include <atomic>

constexpr int kLongWaitMs = 20000;
namespace Grimoire {
static std::atomic<int32_t> LAND_TEST_HIDDEN_WAIT_MS{kLongWaitMs};
constexpr int32_t LAND_TEST_HIDDEN_POLL_MS = 20;
}  // namespace Grimoire
namespace Land {
static std::atomic<DWORD> kTestRetireWaitMs{kLongWaitMs};
}  // namespace Land

static int g_failThreads = 0;   // how many of the next CreateThread calls fail
static bool g_failMutex = false;
static std::atomic<int> g_mutexAsks{0};   // how often a pass asked for the pass lock
static HANDLE WINAPI FxCreateThread(LPSECURITY_ATTRIBUTES a, SIZE_T s, LPTHREAD_START_ROUTINE f, LPVOID p, DWORD fl, LPDWORD id) {
    if (g_failThreads > 0) { --g_failThreads; SetLastError(ERROR_NOT_ENOUGH_MEMORY); return nullptr; }
    return CreateThread(a, s, f, p, fl, id);
}
static HANDLE WINAPI FxCreateMutexW(LPSECURITY_ATTRIBUTES a, BOOL own, LPCWSTR name) {
    g_mutexAsks.fetch_add(1);
    if (g_failMutex) { SetLastError(ERROR_ACCESS_DENIED); return nullptr; }
    return CreateMutexW(a, own, name);
}

#define LAND_HIDDEN_WAIT_MS LAND_TEST_HIDDEN_WAIT_MS
#define LAND_HIDDEN_POLL_MS LAND_TEST_HIDDEN_POLL_MS
#define kRetireWaitMs       kTestRetireWaitMs
#define CreateThread        FxCreateThread
#pragma push_macro("CreateMutexW")
#define CreateMutexW        FxCreateMutexW
#include "../src/Land.cpp"  // NOLINT -- see "WHY IT #includes THE .cpp" above
#undef LAND_HIDDEN_WAIT_MS
#undef LAND_HIDDEN_POLL_MS
#undef kRetireWaitMs
#undef CreateThread
#pragma pop_macro("CreateMutexW")
static_assert(Grimoire::LAND_HIDDEN_WAIT_MS == 120000 && Grimoire::LAND_HIDDEN_POLL_MS == 100 && Land::kRetireWaitMs == 30000,
              "the seam renames Land.cpp's uses only: the shipped waits are untouched");

#include "res/landcopy_fixture.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <chrono>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

// ══ checks ═══════════════════════════════════════════════════════════════════════════════════════════════════════
static int g_pass = 0, g_fail = 0;
static void check(const char* name, bool ok, const std::string& got = "") {
    if (ok) { ++g_pass; return; }
    ++g_fail;
    printf("  FAIL  %s%s%s\n", name, got.empty() ? "" : "   got: ", got.c_str());
}
static std::string num(long long v) { return std::to_string(v); }
template <class F>
static bool waitFor(F&& f, int ms) {
    const ULONGLONG t0 = GetTickCount64();
    while (!f()) {
        if (GetTickCount64() - t0 > static_cast<ULONGLONG>(ms)) return false;
        Sleep(2);
    }
    return true;
}

// ══ one event list for what the copies were asked and what this copy did ═════════════════════════════════════════
static std::mutex g_evMu;
static std::vector<std::string> g_ev, g_log;
static void ev(const std::string& s) { std::lock_guard<std::mutex> lk(g_evMu); g_ev.push_back(s); }
static std::string events() {
    std::lock_guard<std::mutex> lk(g_evMu);
    std::string s;
    for (const auto& e : g_ev) s += (s.empty() ? "" : " | ") + e;
    return s;
}
static int countEv(const std::string& what) {
    std::lock_guard<std::mutex> lk(g_evMu);
    int n = 0;
    for (const auto& e : g_ev) n += e == what;
    return n;
}
static int logged(const std::string& part, char level = 0) {
    std::lock_guard<std::mutex> lk(g_evMu);
    int n = 0;
    for (const auto& l : g_log) n += (!level || l[0] == level) && l.find(part) != std::string::npos;
    return n;
}
static std::string logText() {
    std::lock_guard<std::mutex> lk(g_evMu);
    std::string s;
    for (const auto& l : g_log) s += "\n        " + l;
    return s;
}
static void logV(char lvl, const char* fmt, va_list ap) {
    char b[4096];
    vsnprintf(b, sizeof b, fmt, ap);
    std::lock_guard<std::mutex> lk(g_evMu);
    g_log.push_back(std::string(1, lvl) + " " + b);
}
namespace Sein {
void Info(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); logV('I', fmt, ap); va_end(ap); }
void Error(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); logV('E', fmt, ap); va_end(ap); }
void Warn(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); logV('W', fmt, ap); va_end(ap); }
void Debug(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); logV('D', fmt, ap); va_end(ap); }
void Summary(const char*, ...) {}
}  // namespace Sein

// ══ what Land calls in this copy ═════════════════════════════════════════════════════════════════════════════════
HMODULE g_hDllModule = nullptr;
uint32_t g_cachedUEVersion = 504;
uintptr_t g_cachedGWorld = 0;
std::atomic<bool> g_initInProgress{false};
namespace Stark { void SetInvokeTimeoutMs(int32_t) {} }

static int g_ownBuild = 2000;
namespace BuildStamp { int BuildNumber() { return g_ownBuild; } }

struct Copy {
    std::string tag;
    HMODULE h = nullptr;
    std::wstring path;
    Mimic::MailboxData* box = nullptr;
    Mimic::MailboxContract* con = nullptr;
    LandCopyHooks* hooks = nullptr;
    std::function<int32_t(HMODULE)> yield;
    std::function<void()> shutdown;
    std::function<int32_t(uint64_t*, int32_t)> hidden;
    std::function<int32_t(int32_t)> forwarded;
};
constexpr int kCopies = 6;
constexpr int kOwn = 3;   // three copies before this one, two after
static Copy g_c[kCopies];
static Copy& copyOf(HMODULE h) {
    for (Copy& c : g_c)
        if (c.h == h) return c;
    printf("  FAIL  FIXTURE: a hook ran in a module that is no copy\n");
    exit(2);
}
static std::string tagOf(HMODULE h) {
    for (const Copy& c : g_c)
        if (c.h == h) return c.tag;
    return "?";
}

static bool g_adoptOk = true;
static std::atomic<bool> g_startLockHeld{false};   // whether the last AdoptLeftovers found the start lock taken
static std::vector<uint64_t> g_leftovers;
static bool startLockTaken() {
    bool taken = false;
    std::thread([&] {
        std::unique_lock<std::mutex> lk(Land::s_startMutex, std::try_to_lock);
        taken = !lk.owns_lock();
    }).join();
    return taken;
}
namespace Mimic {
bool AdoptMailbox(MailboxData* earlier, bool earlierForwards) {
    for (const Copy& c : g_c)
        if (c.box == earlier) ev("adopt " + c.tag + (earlierForwards ? " forwards" : " alone"));
    return g_adoptOk;
}
}  // namespace Mimic
namespace Schlacht {
void AdoptLeftovers(const uint64_t* actors, int32_t n) {
    ev("leftovers " + num(n));
    g_startLockHeld.store(startLockTaken());
    g_leftovers.insert(g_leftovers.end(), actors, actors + n);
}
}  // namespace Schlacht
namespace Dunste {
void ExpectLeftover() { ev("expect"); }
}  // namespace Dunste

// ══ the copies ═══════════════════════════════════════════════════════════════════════════════════════════════════
static int32_t HkYield(HMODULE self, HMODULE successor) {
    Copy& c = copyOf(self);
    ev("yield " + c.tag + " to " + tagOf(successor));
    if (c.yield) return c.yield(successor);
    c.box->initState = Mimic::INIT_SKIPPED;
    return Land::YIELD_DONE;
}
static void HkShutdown(HMODULE self) {
    Copy& c = copyOf(self);
    ev("shutdown " + c.tag);
    if (c.shutdown) { c.shutdown(); return; }
    c.box->initState = Mimic::INIT_IDLE;
}
static int32_t HkHidden(HMODULE self, uint64_t* out, int32_t cap) {
    Copy& c = copyOf(self);
    ev("hidden " + c.tag);
    return c.hidden ? c.hidden(out, cap) : 0;
}
static int32_t HkForwarded(HMODULE self, int32_t v) {
    Copy& c = copyOf(self);
    return c.forwarded ? c.forwarded(v) : v + 1000;
}

// Renames an export in the mapped image by its last character, which keeps the name table sorted, so GetProcAddress no
// longer finds it: that copy is a build from before the export existed. Again puts it back.
static void renameExport(HMODULE h, const char* name, bool hide) {
    auto* base = reinterpret_cast<uint8_t*>(h);
    const auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto* ex = reinterpret_cast<IMAGE_EXPORT_DIRECTORY*>(
        base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress);
    const auto* names = reinterpret_cast<uint32_t*>(base + ex->AddressOfNames);
    const size_t len = strlen(name);
    for (uint32_t i = 0; i < ex->NumberOfNames; ++i) {
        char* s = reinterpret_cast<char*>(base + names[i]);
        if (strlen(s) != len || strncmp(s, name, len - 1) != 0) continue;
        DWORD old = 0;
        VirtualProtect(s, len, PAGE_READWRITE, &old);
        s[len - 1] = hide ? '~' : name[len - 1];
        VirtualProtect(s, len, old, &old);
        return;
    }
    printf("  FAIL  FIXTURE: no export %s\n", name);
    exit(2);
}
static const char* const kExports[] = {"UE5_YieldToLaterCopy", "UE5_Shutdown", "UE5_HandOverHiddenActors",
                                       "UE5_LandTestForwarded", "g_mailboxContract", "g_invokeMailbox", "UE5_Init"};
static void hide(int i, std::initializer_list<const char*> names) {
    for (const char* n : names) renameExport(g_c[i].h, n, true);
}
static void protect(void* p, DWORD prot) {
    DWORD old = 0;
    if (!VirtualProtect(p, 4, prot, &old)) { printf("  FAIL  FIXTURE: VirtualProtect\n"); exit(2); }
}

namespace Land {
static void TestReset() {
    if (s_retiresInFlight.load() != 0) { printf("  FAIL  FIXTURE: a hand-off is still running\n"); exit(2); }
    s_state.store(static_cast<int32_t>(YieldState::None));
    s_successor.store(nullptr);
    for (auto& r : s_retired) r.store(nullptr);
}
}  // namespace Land

// Every block starts from no copy started, all exports in place, and this copy never asked to yield.
static void reset(int own = kOwn) {
    waitFor([] { return !Land::RetireInFlight(); }, kLongWaitMs);
    Land::TestReset();
    Tot::ResetShutdown();
    g_failThreads = 0;
    g_failMutex = false;
    Grimoire::LAND_TEST_HIDDEN_WAIT_MS = kLongWaitMs;
    Land::kTestRetireWaitMs = kLongWaitMs;
    g_adoptOk = true;
    g_ownBuild = 2000;
    g_hDllModule = g_c[own].h;
    g_leftovers.clear();
    for (Copy& c : g_c) {
        for (const char* n : kExports) renameExport(c.h, n, false);
        protect(c.box, PAGE_READWRITE);
        protect(c.con, PAGE_READWRITE);
        memset(static_cast<void*>(c.box), 0, sizeof(*c.box));
        *c.con = {Mimic::MAILBOX_CONTRACT_MAGIC, Mimic::MAILBOX_CONTRACT, Mimic::MAILBOX_CONTRACT_MIN};
        *c.hooks = {HkYield, HkShutdown, HkHidden, HkForwarded};
        c.yield = nullptr; c.shutdown = nullptr; c.hidden = nullptr; c.forwarded = nullptr;
    }
    g_c[own].box->initState = Mimic::INIT_RUNNING;   // as every start path says before its pass
    std::lock_guard<std::mutex> lk(g_evMu);
    g_ev.clear();
    g_log.clear();
}
static void started(int i, int32_t state = Mimic::INIT_READY) { g_c[i].box->initState = state; }
static void clearRecords() { std::lock_guard<std::mutex> lk(g_evMu); g_ev.clear(); g_log.clear(); }

static std::filesystem::path g_dir;
static void loadCopies() {
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const std::filesystem::path beside = std::filesystem::path(exe).parent_path();
    g_dir = beside / (L"landcopies_" + std::to_wstring(GetCurrentProcessId()));
    std::filesystem::create_directory(g_dir);
    for (int i = 0; i < kCopies; ++i) {
        Copy& c = g_c[i];
        c.tag = "c" + num(i);
        // One path outside ASCII: the log carries it as UTF-8.
        c.path = (g_dir / (L"copy" + std::to_wstring(i) + (i == 1 ? L"_\u526F\u672C" : L"") + L".dll")).wstring();
        CopyFileW((beside / L"landcopy_fixture.dll").c_str(), c.path.c_str(), FALSE);
        c.h = LoadLibraryW(c.path.c_str());
        if (!c.h) { printf("  FAIL  FIXTURE: copy %d did not load (error %lu)\n", i, GetLastError()); exit(2); }
        c.box = reinterpret_cast<Mimic::MailboxData*>(GetProcAddress(c.h, "g_invokeMailbox"));
        c.con = reinterpret_cast<Mimic::MailboxContract*>(GetProcAddress(c.h, "g_mailboxContract"));
        c.hooks = reinterpret_cast<LandCopyHooks*>(GetProcAddress(c.h, "g_landCopyHooks"));
        if (!c.box || !c.con || !c.hooks) { printf("  FAIL  FIXTURE: copy %d lacks an export\n", i); exit(2); }
    }
}
static void unloadCopies() {
    for (Copy& c : g_c) FreeLibrary(c.h);
    std::error_code e;
    std::filesystem::remove_all(g_dir, e);
}

// ══ which copies ═════════════════════════════════════════════════════════════════════════════════════════════════
static void Blocks_Who() {
    reset();
    const auto copies = Land::CopiesInLoadOrder();
    check("WHO.01 the copies are found in the order they were loaded, this one among them",
          copies.size() == kCopies && [&] { for (int i = 0; i < kCopies; ++i) if (copies[i] != g_c[i].h) return false; return true; }());

    check("WHO.02 no copy started: nothing to retire", !Land::AnyCopyToRetire() && !Land::LaterCopyServes());
    for (const int32_t st : {Mimic::INIT_RUNNING, Mimic::INIT_READY, Mimic::INIT_FAILED, Mimic::INIT_SKIPPED}) {
        started(1, st);
        check("WHO.03 a started earlier copy is one to retire", Land::AnyCopyToRetire(), num(st));
    }
    started(1, 99);
    check("WHO.04 a state no build writes is not a started copy", !Land::AnyCopyToRetire());
    started(1, Mimic::INIT_IDLE);
    started(0);
    check("WHO.05 the earliest copy counts too", Land::AnyCopyToRetire());
    started(4);
    check("WHO.06 a later copy that started serves this process: nothing to retire", !Land::AnyCopyToRetire() && Land::LaterCopyServes());
    started(4, Mimic::INIT_IDLE);
    started(5, Mimic::INIT_RUNNING);
    check("WHO.07 ...the last one as well", !Land::AnyCopyToRetire());
    check("WHO.08 asking changes nothing", events().empty(), events());

    reset(0);
    check("WHO.09 the first copy has no earlier one, and does not count itself", !Land::AnyCopyToRetire());
    reset();
    started(1);
    g_hDllModule = reinterpret_cast<HMODULE>(static_cast<uintptr_t>(0x10000));
    check("WHO.10 a copy that is not in the module list retires nothing", !Land::AnyCopyToRetire());
    Land::RetireEarlierCopies();
    check("WHO.10 ...and says so", events().empty() && logged("not in the process's module list", 'W') == 1, events());

    reset();
    started(1);
    g_c[1].con->magic ^= 1;
    check("WHO.11 a contract block without the magic is not read: that copy is left", !Land::AnyCopyToRetire());
    Land::RetireEarlierCopies();
    check("WHO.11 ...and the log says why", events().empty() && logged("predates the mailbox contract", 'I') == 1, logText());
    g_c[1].con->magic ^= 1;
    hide(1, {"g_invokeMailbox"});
    check("WHO.12 so is one without a mailbox", !Land::AnyCopyToRetire());
    reset();
    started(1);
    protect(g_c[1].box, PAGE_NOACCESS);
    check("WHO.13 a mailbox that cannot be read is no started copy, and no fault", !Land::AnyCopyToRetire());
    protect(g_c[1].box, PAGE_READWRITE);
    check("WHO.13 control: readable again, it is", Land::AnyCopyToRetire());
}

// ══ the pass ═════════════════════════════════════════════════════════════════════════════════════════════════════
static void Blocks_Pass() {
    reset();
    started(1);
    Land::RetireEarlierCopies();
    check("PASS.01 a hand-off: yield to this copy, its hidden actors, Fly's leftover, its mailbox, in that order",
          events() == "yield c1 to c3 | hidden c1 | expect | adopt c1 forwards", events());
    check("PASS.01 ...finished when the pass returns", !Land::RetireInFlight() && logged("the earlier copy yielded in", 'I') == 1
          && logged("mailbox is served by this copy", 'I') == 1, logText());
    check("PASS.01 ...its mailbox and contract block left as they are",
          g_c[1].box->initState == Mimic::INIT_SKIPPED && g_c[1].con->magic == Mimic::MAILBOX_CONTRACT_MAGIC);
    char utf8[MAX_PATH * 3] = {};
    WideCharToMultiByte(CP_UTF8, 0, g_c[1].path.c_str(), -1, utf8, sizeof utf8, nullptr, nullptr);
    check("PASS.02 the log names the copy, its build and this one's",
          logged(std::string("taking over from the earlier copy at ") + utf8 + " (build 2000, ", 'W') == 1
          && logged("this copy is build 2000", 'W') == 1 && logged("NEWER") == 0, logText());
    clearRecords();
    started(1);   // what this copy mirrors into the mailbox it serves now
    check("PASS.03 a copy taken over is not one to retire again", !Land::AnyCopyToRetire());
    Land::RetireEarlierCopies();
    check("PASS.03 ...and a second pass leaves it alone", events().empty() && logged("copy1") == 0, events() + logText());

    reset();
    g_ownBuild = 1999;
    started(1);
    Land::RetireEarlierCopies();
    check("PASS.04 a newer earlier copy is taken over all the same, and the log says it is newer",
          countEv("adopt c1 forwards") == 1 && logged("NEWER than this one (build 2000 > 1999)", 'W') == 1, logText());

    reset();
    started(0); started(1); started(2);
    Land::RetireEarlierCopies();
    check("PASS.05 several: the latest first, one after the other",
          events() == "yield c2 to c3 | hidden c2 | expect | adopt c2 forwards | yield c1 to c3 | hidden c1 | expect | adopt c1 forwards"
                      " | yield c0 to c3 | hidden c0 | expect | adopt c0 forwards", events());

    reset();
    started(0);
    Land::RetireEarlierCopies();
    check("PASS.06 copies that never started are left, and named as such",
          events() == "yield c0 to c3 | hidden c0 | expect | adopt c0 forwards" && logged("it has not started (IDLE)", 'I') == 2, logText());
    started(2);
    clearRecords();
    Land::RetireEarlierCopies();
    check("PASS.06 ...one that starts later is taken over by the next pass", countEv("yield c2 to c3") == 1 && countEv("yield c0 to c3") == 0,
          events());

    reset();
    started(1); started(4);
    Land::RetireEarlierCopies();
    check("PASS.07 with a later copy started, this one takes over from nothing and names it",
          events().empty() && logged("a copy loaded after this one has started (", 'I') == 1 && logged("copy4.dll") == 1, logText());

    reset();
    started(1);
    hide(1, {"UE5_YieldToLaterCopy", "UE5_HandOverHiddenActors"});
    Land::RetireEarlierCopies();
    check("PASS.08 a build without the yield is shut down instead; it cannot forward, and has no actors to ask for",
          events() == "shutdown c1 | expect | adopt c1 alone" && logged("the earlier copy shut down in", 'I') == 1, events());

    reset();
    started(1);
    hide(1, {"UE5_YieldToLaterCopy", "UE5_Shutdown"});
    Land::RetireEarlierCopies();
    check("PASS.09 a build with neither runs on, and the log says so",
          events().empty() && logged("exports no shutdown", 'W') == 1 && !Land::RetireInFlight(), logText());
    clearRecords();
    Land::RetireEarlierCopies();
    check("PASS.09 ...once", events().empty() && logged("copy1") == 0, logText());

    reset();
    started(1);
    hide(1, {"UE5_HandOverHiddenActors"});
    const ULONGLONG began = GetTickCount64();
    Land::RetireEarlierCopies();
    check("PASS.10 a build that yields but cannot hand actors over is not asked for them, nor waited for",
          events() == "yield c1 to c3 | expect | adopt c1 forwards" && GetTickCount64() - began < kLongWaitMs / 2, events());

    reset();
    started(1); started(2);
    g_c[2].yield = [](HMODULE) { return static_cast<int32_t>(Land::YIELD_NOT_LATER); };
    Land::RetireEarlierCopies();
    check("PASS.11 a copy that refuses keeps its mailbox, its actors and its pawn, and the pass ends: it may serve the "
          "mailbox of a copy before it",
          events() == "yield c2 to c3" && logged("refused the hand-off", 'W') == 1 && !Land::RetireInFlight(), events());
    check("PASS.11 ...it is still one to retire", Land::AnyCopyToRetire());
    g_c[2].yield = nullptr;
    clearRecords();
    Land::RetireEarlierCopies();
    check("PASS.11 ...and the next pass asks it again",
          events() == "yield c2 to c3 | hidden c2 | expect | adopt c2 forwards | yield c1 to c3 | hidden c1 | expect | adopt c1 forwards",
          events());

    reset();
    started(1);
    int asked = 0;
    g_c[1].yield = [](HMODULE) { return static_cast<int32_t>(Land::YIELD_ALREADY); };
    g_c[1].hidden = [&](uint64_t* out, int32_t) { if (++asked < 4) return -1; out[0] = 0xA1; return 1; };
    Land::RetireEarlierCopies();
    check("PASS.12 a copy already handing over is asked for its actors until it has",
          asked == 4 && g_leftovers == std::vector<uint64_t>{0xA1} && countEv("expect") == 1 && countEv("adopt c1 forwards") == 1
          && logged("had already handed over", 'I') == 1, events());

    reset();
    started(1); started(0);
    g_c[1].yield = [](HMODULE) -> int32_t { throw std::runtime_error("boom"); };
    Land::RetireEarlierCopies();
    check("PASS.13 a hand-off that throws is contained: nothing is taken from it, and the pass goes on",
          countEv("adopt c1 forwards") == 0 && countEv("expect") == 1 && countEv("adopt c0 forwards") == 1 && !Land::RetireInFlight()
          && logged("boom", 'E') == 1, events());
    check("PASS.13 ...its mailbox, which nobody polls now, refuses a script", g_c[1].box->initState == Mimic::INIT_SKIPPED
          && g_c[1].con->magic == 0 && logged("did not finish", 'W') == 1, num(g_c[1].box->initState));

    reset();
    started(1); started(2);
    g_c[2].yield = [](HMODULE) { Tot::RequestShutdown(); return static_cast<int32_t>(Land::YIELD_DONE); };
    Land::RetireEarlierCopies();
    check("PASS.14 this copy shut down during its pass takes over from no further copy",
          countEv("yield c2 to c3") == 1 && countEv("yield c1 to c3") == 0, events());
    reset();
    started(1); started(2);
    Tot::RequestShutdown();
    Land::RetireEarlierCopies();
    check("PASS.15 a flag an earlier stop left up is not this start's: the pass runs to its end",
          countEv("adopt c2 forwards") == 1 && countEv("adopt c1 forwards") == 1, events());
}

// ══ the waits, the locks, a thread that cannot start ═════════════════════════════════════════════════════════════
static std::wstring passLockName() {
    return L"Local\\UE5CEDumper_Land_" + std::to_wstring(GetCurrentProcessId());
}
static void Blocks_Wait() {
    reset();
    started(1); started(0);
    std::atomic<bool> go{false};
    g_c[1].yield = [&](HMODULE) { waitFor([&] { return go.load(); }, kLongWaitMs); return static_cast<int32_t>(Land::YIELD_DONE); };
    Land::kTestRetireWaitMs = 400;
    const ULONGLONG t0 = GetTickCount64();
    Land::RetireEarlierCopies();
    const ULONGLONG took = GetTickCount64() - t0;
    check("WAIT.01 a slow hand-off is waited for only so long, then the pass goes on to the next copy",
          took >= 350 && took < kLongWaitMs / 2 && countEv("adopt c0 forwards") == 1 && logged("still shutting down after", 'W') == 1, num(took));
    check("WAIT.01 ...it is still in flight, its mailbox not taken", Land::RetireInFlight() && countEv("adopt c1 forwards") == 0);
    check("WAIT.01 ...and not one to retire a second time", !Land::AnyCopyToRetire());
    Land::RetireEarlierCopies();
    check("WAIT.01 ...so a second pass leaves it alone", countEv("yield c1 to c3") == 1, events());
    go.store(true);
    check("WAIT.02 when it returns its mailbox is taken after all",
          waitFor([] { return !Land::RetireInFlight(); }, kLongWaitMs) && countEv("adopt c1 forwards") == 1, events());

    reset();
    started(1); started(2);
    g_failThreads = 1;
    Land::RetireEarlierCopies();
    check("WAIT.03 no thread for the hand-off: the copy keeps running, the pass ends there, nothing is in flight",
          events().empty() && !Land::RetireInFlight() && logged("could not start the hand-off thread (error=8)", 'E') == 1, logText());
    check("WAIT.03 ...it is still one to retire", Land::AnyCopyToRetire());
    Land::RetireEarlierCopies();
    check("WAIT.03 ...and the next pass takes it over", events() == "yield c2 to c3 | hidden c2 | expect | adopt c2 forwards | yield c1 to c3 | hidden c1 | expect | adopt c1 forwards", events());

    // The pass lock, held by another copy's pass until `body` returns.
    const auto withLockHeld = [](bool abandon, const std::function<void(const std::function<void()>&)>& body) {
        std::atomic<bool> held{false}, stop{false};
        std::thread other([&] {
            HANDLE m = CreateMutexW(nullptr, FALSE, passLockName().c_str());
            WaitForSingleObject(m, INFINITE);
            held.store(true);
            waitFor([&] { return stop.load(); }, 2 * kLongWaitMs);
            if (!abandon) ReleaseMutex(m);
            CloseHandle(m);
        });
        waitFor([&] { return held.load(); }, kLongWaitMs);
        body([&] { stop.store(true); });
        stop.store(true);
        other.join();
    };
    // Runs a pass while another copy's holds the lock, does `meanwhile` once this pass waits for it, then lets it go.
    const auto passBehindTheLock = [&](const std::function<void()>& meanwhile) {
        withLockHeld(false, [&](const std::function<void()>& release) {
            const int asks = g_mutexAsks.load();
            std::thread pass([] { Land::RetireEarlierCopies(); });
            waitFor([&] { return g_mutexAsks.load() > asks; }, kLongWaitMs);
            Sleep(50);
            meanwhile();
            release();
            pass.join();
        });
    };
    HANDLE keep = CreateMutexW(nullptr, FALSE, passLockName().c_str());   // so an abandoned lock is still there to find
    reset();
    started(1);
    std::string whileHeld = "?";
    passBehindTheLock([&] { whileHeld = events(); });
    check("WAIT.04 a pass waits for another copy's pass to end", whileHeld.empty() && countEv("adopt c1 forwards") == 1, whileHeld);
    check("WAIT.04 ...and says nothing of it", logged("take-over lock could not be had") == 0);
    reset();
    started(1);
    passBehindTheLock([] { std::ignore = Land::BeginYield(g_c[4].h); });
    check("OVER.03 taken over while waiting for the pass lock: nothing is retired", events().empty(), events());
    reset();
    started(1);
    passBehindTheLock([] { started(4); });
    check("OVER.04 a later copy that started meanwhile serves this process: nothing is retired",
          events().empty() && logged("a copy loaded after this one has started (", 'I') == 1, events());
    reset();
    started(1);
    passBehindTheLock([] { Tot::RequestShutdown(); });
    check("PASS.16 this copy shut down while its pass waited for the lock takes over from nothing", events().empty(), events());
    reset();
    started(1);
    Land::kTestRetireWaitMs = 100;
    withLockHeld(false, [](const std::function<void()>&) {
        Land::RetireEarlierCopies();
    });
    waitFor([] { return !Land::RetireInFlight(); }, kLongWaitMs);
    check("WAIT.05 a pass that waited too long runs without the lock, and says so",
          countEv("adopt c1 forwards") == 1 && logged("take-over lock could not be had", 'W') == 1, logText());
    reset();
    started(1);
    withLockHeld(true, [](const std::function<void()>&) {});
    Land::RetireEarlierCopies();
    check("WAIT.06 a lock whose holder died is taken", countEv("adopt c1 forwards") == 1 && logged("take-over lock could not be had") == 0);
    bool free = false;
    std::thread([&] { free = WaitForSingleObject(keep, 0) == WAIT_OBJECT_0; if (free) ReleaseMutex(keep); }).join();
    check("WAIT.07 the pass gives the lock back", free);
    reset();
    started(1);
    g_failMutex = true;
    Land::RetireEarlierCopies();
    check("WAIT.08 without the lock the pass runs all the same, and says so",
          countEv("adopt c1 forwards") == 1 && logged("take-over lock could not be had", 'W') == 1);
    reset();
    started(1);
    bool passHoldsIt = false;
    g_c[1].yield = [&](HMODULE) {
        passHoldsIt = WaitForSingleObject(keep, 0) == WAIT_TIMEOUT;
        return static_cast<int32_t>(Land::YIELD_DONE);
    };
    Land::RetireEarlierCopies();
    check("WAIT.09 the lock is held through the hand-off", passHoldsIt);
    CloseHandle(keep);
}

// ══ this copy taken over in the middle of its own pass ═══════════════════════════════════════════════════════════
static void Blocks_Overtaken() {
    reset();
    started(1);
    check("OVER.01 setup: this copy begins to yield", Land::BeginYield(g_c[4].h) == Land::YIELD_DONE);
    check("OVER.01 a copy being taken over has nothing to retire", !Land::AnyCopyToRetire());
    Land::RetireEarlierCopies();
    check("OVER.01 ...and its pass does nothing", events().empty(), events());

    reset();
    started(2); started(1);
    g_c[2].yield = [](HMODULE) { std::ignore = Land::BeginYield(g_c[4].h); return static_cast<int32_t>(Land::YIELD_DONE); };
    Land::RetireEarlierCopies();
    check("OVER.02 taken over during a hand-off: the actors and the mailbox stay for the copy taking over, and the pass stops",
          countEv("hidden c2") == 0 && countEv("adopt c2 forwards") == 0 && countEv("yield c1 to c3") == 0
          && logged("this copy is itself being taken over", 'I') == 2, events() + logText());
    check("OVER.02 ...nothing left in flight", !Land::RetireInFlight());

    reset();
    started(1);
    check("WHO.15 setup: a later copy from before the take-over", (started(4), hide(4, {"UE5_YieldToLaterCopy"}), Land::AnyCopyToRetire()) == false);
    check("WHO.15 ...takes nothing over, so it serves no other copy's mailbox", !Land::LaterCopyServes());

    reset();
    started(1);
    const int asks = g_mutexAsks.load();
    std::ignore = Land::BeginYield(g_c[4].h);
    Land::RetireEarlierCopies();
    check("OVER.05 a copy being taken over does not queue for the pass lock", g_mutexAsks.load() == asks);

    // Taken over while it still asks the earlier copy for its actors, 120 s at most: the copy taking over may serve that
    // mailbox already, so nothing here touches it.
    reset();
    started(2);
    g_c[2].con->current = Mimic::MAILBOX_CONTRACT + 1;
    std::atomic<bool> askedOnce{false};
    g_c[2].yield = [](HMODULE) { return static_cast<int32_t>(Land::YIELD_ALREADY); };
    g_c[2].hidden = [&](uint64_t*, int32_t) { askedOnce.store(true); return -1; };
    std::thread later([&] {
        waitFor([&] { return askedOnce.load(); }, kLongWaitMs);
        std::ignore = Land::BeginYield(g_c[4].h);
    });
    Land::RetireEarlierCopies();
    later.join();
    check("OVER.06 taken over while asking for the actors: the asking ends, and the mailbox stays as it is",
          !Land::RetireInFlight() && countEv("adopt c2 forwards") == 0 && g_c[2].box->initState == Mimic::INIT_READY
          && g_c[2].con->magic == Mimic::MAILBOX_CONTRACT_MAGIC, events() + logText());

    // The state is read under the start lock the yield takes.
    reset();
    started(1);
    std::thread pass;
    {
        const auto start = Land::LockStart();
        pass = std::thread([] { Land::RetireEarlierCopies(); });
        waitFor([] { return countEv("yield c1 to c3") == 1; }, kLongWaitMs);
        Sleep(100);
        Land::s_successor.store(g_c[4].h);
        Land::s_state.store(static_cast<int32_t>(Land::YieldState::Yielding));
    }
    pass.join();
    check("OVER.07 taken over while waiting to ask for the actors: they stay with the earlier copy", countEv("hidden c1") == 0, events());

    // A build without the yield says IDLE once it is shut down, which the copy taking over would read as not started.
    const auto oldCopyOvertaken = [](bool handedOver, int32_t leaves) {
        reset();
        started(1);
        hide(1, {"UE5_YieldToLaterCopy", "UE5_HandOverHiddenActors"});
        g_c[1].shutdown = [=] {
            g_c[1].box->initState = leaves;
            if (Land::BeginYield(g_c[4].h) == Land::YIELD_DONE && handedOver) Land::FinishYield();
        };
        Land::RetireEarlierCopies();
    };
    oldCopyOvertaken(false, Mimic::INIT_IDLE);
    check("OVER.08 taken over while an old build shuts down: its mailbox says SKIPPED, for the copy taking over to find",
          countEv("adopt c1 alone") == 0 && g_c[1].box->initState == Mimic::INIT_SKIPPED && g_c[1].con->magic != 0,
          num(g_c[1].box->initState));
    Land::TestReset();
    g_hDllModule = g_c[4].h;
    clearRecords();
    Land::RetireEarlierCopies();
    check("OVER.08 ...and it does", countEv("adopt c1 alone") == 1 && countEv("adopt c3 forwards") == 1, events());
    oldCopyOvertaken(true, Mimic::INIT_IDLE);
    check("OVER.09 once this copy has handed over, that copy's pass is past it: the mailbox refuses a script",
          countEv("adopt c1 alone") == 0 && g_c[1].box->initState == Mimic::INIT_SKIPPED && g_c[1].con->magic == 0,
          num(g_c[1].box->initState));
    oldCopyOvertaken(false, Mimic::INIT_RUNNING);
    check("OVER.10 one started again on its own is left to itself", g_c[1].box->initState == Mimic::INIT_RUNNING && g_c[1].con->magic != 0);
}

// ══ the earlier copy's mailbox ═══════════════════════════════════════════════════════════════════════════════════
static void Blocks_Mailbox() {
    const auto refusedBox = [](const char* name, std::function<void()> make) {
        reset();
        started(1);
        g_c[1].yield = [](HMODULE) { return static_cast<int32_t>(Land::YIELD_DONE); };   // leaves READY behind
        make();
        Land::RetireEarlierCopies();
        check(name, g_c[1].box->initState == Mimic::INIT_SKIPPED && g_c[1].con->magic == 0
              && logged("cannot be served by this copy", 'W') == 1 && logged("it says SKIPPED, and", 'W') == 1
              && logged("is refused at its contract check", 'W') == 1, num(g_c[1].box->initState) + logText());
    };
    refusedBox("BOX.01 a contract newer than this copy's is not served: SKIPPED, and its magic cleared", [] {
        g_c[1].con->current = Mimic::MAILBOX_CONTRACT + 1;
    });
    check("BOX.01 ...it is not adopted", countEv("adopt c1 forwards") == 0);
    refusedBox("BOX.02 nor one from before this layout", [] { g_c[1].con->current = Mimic::MAILBOX_LAYOUT_SINCE - 1; });
    check("BOX.02 ...it is not adopted", countEv("adopt c1 forwards") == 0);
    refusedBox("BOX.02 ...from a build that cannot forward either, whose IDLE would have a script start it again", [] {
        g_c[1].con->current = Mimic::MAILBOX_LAYOUT_SINCE - 1;
        hide(1, {"UE5_YieldToLaterCopy", "UE5_HandOverHiddenActors"});
    });
    refusedBox("BOX.03 nor one that accepts scripts this copy does not", [] { g_c[1].con->minimum = Mimic::MAILBOX_CONTRACT_MIN - 1; });
    check("BOX.03 ...it is not adopted", countEv("adopt c1 forwards") == 0);
    refusedBox("BOX.04 a mailbox this copy has no slot for says the same", [] { g_adoptOk = false; });
    check("BOX.04 ...after it was asked", countEv("adopt c1 forwards") == 1);

    reset();
    started(1);
    g_c[1].con->current = Mimic::MAILBOX_LAYOUT_SINCE;
    Land::RetireEarlierCopies();
    check("BOX.05 the oldest contract with this layout is served", countEv("adopt c1 forwards") == 1 && g_c[1].con->magic != 0);

    reset();
    started(1);
    g_c[1].con->current = Mimic::MAILBOX_CONTRACT + 1;
    g_c[1].yield = [](HMODULE) { protect(g_c[1].box, PAGE_READONLY); protect(g_c[1].con, PAGE_READONLY); return static_cast<int32_t>(Land::YIELD_DONE); };
    Land::RetireEarlierCopies();
    check("BOX.06 a mailbox that cannot be written is said to be so",
          logged("SKIPPED (the write FAILED)", 'W') == 1 && logged("its contract block could not be cleared", 'W') == 1, logText());

    for (const int32_t st : {Mimic::INIT_RUNNING, Mimic::INIT_READY, Mimic::INIT_FAILED, Mimic::INIT_SKIPPED}) {
        reset();
        started(1);
        hide(1, {"UE5_YieldToLaterCopy"});
        g_c[1].shutdown = [st] { g_c[1].box->initState = st; };
        Land::RetireEarlierCopies();
        check("BOX.07 an old copy started again on its own serves its mailbox itself",
              countEv("adopt c1 alone") == 0 && g_c[1].box->initState == st && g_c[1].con->magic != 0
              && logged("was started again on its own (initState " + num(st) + ")", 'W') == 1, events() + logText());
    }
}

// ══ the actors See-through left hidden ═══════════════════════════════════════════════════════════════════════════
static void Blocks_Hidden() {
    uint64_t next = 1;
    int rounds = 0, unlocked = 0;
    const auto give = [&](std::vector<int32_t> sizes) {
        reset();
        started(1);
        next = 1; rounds = 0; unlocked = 0;
        g_c[1].hidden = [&next, &rounds, &unlocked, sizes](uint64_t* out, int32_t cap) {
            unlocked += !startLockTaken();
            const int32_t n = rounds < static_cast<int>(sizes.size()) ? sizes[rounds] : 0;
            ++rounds;
            for (int32_t i = 0; i < n && i < cap; ++i) out[i] = next++;
            return n;
        };
        Land::RetireEarlierCopies();
    };
    const auto all = [&](size_t n) {
        if (g_leftovers.size() != n) return false;
        for (size_t i = 0; i < n; ++i) if (g_leftovers[i] != i + 1) return false;
        return true;
    };
    constexpr int32_t B = Grimoire::LAND_HIDDEN_BATCH;
    give({B, B, 10});
    check("HIDE.01 every batch is taken, up to the first that is not full", all(2 * B + 10) && rounds == 3, num(g_leftovers.size()));
    check("HIDE.01 ...asked for and adopted under the start lock", g_startLockHeld.load() && unlocked == 0, num(unlocked));
    check("HIDE.01 ...and the log counts them", logged("left " + num(2 * B + 10) + " actor(s) hidden", 'W') == 1, logText());
    check("HIDE.01 ...the lock is free again", !startLockTaken());
    give({B});
    check("HIDE.02 a full last batch is followed by an empty one", all(B) && rounds == 2, num(rounds));
    give({});
    check("HIDE.03 none left hidden: nothing adopted, nothing said", countEv("hidden c1") == 1 && g_leftovers.empty() && logged("hidden") == 0);
    give(std::vector<int32_t>(40, B));
    check("HIDE.04 a copy that never stops answering is asked 16 times", rounds == 16 && all(16 * B), num(rounds));
    give({B, -1, 5});
    check("HIDE.05 'not yet' after a batch ends it", all(B) && rounds == 2, num(rounds));
    give({B + 5});
    check("HIDE.06 a count past the buffer is cut to it", !g_leftovers.empty() && g_leftovers.size() <= static_cast<size_t>(2 * B)
          && countEv("leftovers " + num(B)) == 1, events());

    reset();
    started(1);
    g_c[1].hidden = [](uint64_t*, int32_t) { return -1; };
    Land::kTestRetireWaitMs = 300;
    const ULONGLONG since = GetTickCount64();
    Land::RetireEarlierCopies();   // returns after the retire wait; the poll runs on
    check("HIDE.07 setup: still asking", Land::RetireInFlight());
    Grimoire::LAND_TEST_HIDDEN_WAIT_MS = 1;
    check("HIDE.07 a copy that never hands over is given up on, and its mailbox taken",
          waitFor([] { return !Land::RetireInFlight(); }, kLongWaitMs) && logged("had not handed over after", 'W') == 1
          && countEv("adopt c1 forwards") == 1 && countEv("expect") == 1, logText());
    const int asks = countEv("hidden c1");
    check("HIDE.07 ...asked again and again, at the poll's own pace", asks >= 2
          && asks <= static_cast<int>((GetTickCount64() - since) / 10) + 2, num(asks));

    reset();
    started(1);
    g_c[1].hidden = [](uint64_t*, int32_t) { Tot::RequestShutdown(); return -1; };
    const ULONGLONG t0 = GetTickCount64();
    Land::RetireEarlierCopies();
    check("HIDE.08 a shutdown of this copy ends the asking", countEv("hidden c1") == 1 && GetTickCount64() - t0 < kLongWaitMs / 2
          && !Land::RetireInFlight(), num(countEv("hidden c1")));
}

// ══ this copy's own hand-off, and where its exports go ═══════════════════════════════════════════════════════════
extern "C" int32_t UE5_LandTestForwarded(int32_t v) {
    LAND_FORWARD(UE5_LandTestForwarded, v);
    return v + 1;
}
extern "C" int32_t UE5_LandTestAbsent(int32_t v) {
    LAND_FORWARD(UE5_LandTestAbsent, v);
    return v + 1;
}
static bool g_keepHere = false;
static int32_t keptUnless(int32_t v) {
    LAND_FORWARD_UNLESS(g_keepHere, UE5_LandTestForwarded, v);
    return v + 1;
}

static void Blocks_Yield() {
    reset();
    check("YIELD.01 an earlier copy, an unknown module and this copy itself are refused",
          Land::BeginYield(g_c[1].h) == Land::YIELD_NOT_LATER && Land::BeginYield(GetModuleHandleW(L"kernel32.dll")) == Land::YIELD_NOT_LATER
          && Land::BeginYield(g_hDllModule) == Land::YIELD_NOT_LATER && Land::State() == Land::YieldState::None);
    check("YIELD.01 ...and an export still runs here", UE5_LandTestForwarded(5) == 6);
    check("YIELD.02 a later copy is accepted", Land::BeginYield(g_c[4].h) == Land::YIELD_DONE && Land::State() == Land::YieldState::Yielding);
    check("YIELD.02 ...while it shuts down its exports run here", UE5_LandTestForwarded(5) == 6);
    check("YIELD.03 a second one is told a hand-off had begun", Land::BeginYield(g_c[5].h) == Land::YIELD_ALREADY);
    check("YIELD.03 ...one that is not later is still refused", Land::BeginYield(g_c[1].h) == Land::YIELD_NOT_LATER);
    Land::FinishYield();
    check("YIELD.04 handed over, and the log names the copy", Land::State() == Land::YieldState::Yielded && logged("copy4.dll", 'W') == 1, logText());
    HMODULE ranIn = nullptr;
    g_c[4].forwarded = [&](int32_t v) { ranIn = g_c[4].h; return v + 1000; };
    g_c[5].forwarded = [&](int32_t v) { ranIn = g_c[5].h; return v + 2000; };
    check("YIELD.04 ...its exports run in the first one that asked", UE5_LandTestForwarded(5) == 1005 && ranIn == g_c[4].h);
    check("YIELD.05 one with state of its own runs here while it must", (g_keepHere = true, keptUnless(5)) == 6);
    check("YIELD.05 ...and there otherwise", (g_keepHere = false, keptUnless(5)) == 1005);
    clearRecords();
    check("YIELD.06 an export the other copy lacks is refused, not run here", UE5_LandTestAbsent(5) == -1);
    check("YIELD.06 ...the log says so", logged("UE5_LandTestAbsent refused", 'W') == 1 && logged("does not export it", 'W') == 1, logText());
    check("YIELD.06 ...once", UE5_LandTestAbsent(5) == -1 && logged("refused") == 1);
    // Two copies that each forward to the other: the calls end.
    int depth = 0;
    g_c[4].forwarded = [&](int32_t v) { ++depth; return UE5_LandTestForwarded(v); };
    check("YIELD.07 a call passed back and forth ends in a refusal after four hops", UE5_LandTestForwarded(5) == -1 && depth == Land::kMaxForwardHops,
          num(depth));
    g_c[4].forwarded = nullptr;
    check("YIELD.07 ...and the next call goes through", UE5_LandTestForwarded(5) == 1005);
    int32_t there = 0;
    g_c[4].forwarded = [&](int32_t v) {
        if (v == 5) { Land::HopScope a, b, c; std::thread([&] { there = UE5_LandTestForwarded(6); }).join(); return 0; }
        return v + 1000;
    };
    std::ignore = UE5_LandTestForwarded(5);
    check("YIELD.08 another thread's hops are its own", there == 1006, num(there));

    reset();
    std::atomic<bool> done{false};
    std::thread t;
    {
        const auto start = Land::LockStart();
        t = std::thread([&] { std::ignore = Land::BeginYield(g_c[4].h); done.store(true); });
        Sleep(100);
        check("YIELD.09 a yield waits for a start that has begun", !done.load() && Land::State() == Land::YieldState::None);
    }
    t.join();
    check("YIELD.09 ...then goes on", done.load() && Land::State() == Land::YieldState::Yielding);

    reset();
    int32_t reply[2] = {-1, -1};
    std::thread two[2];
    {
        const auto start = Land::LockStart();
        for (int i = 0; i < 2; ++i) two[i] = std::thread([&, i] { reply[i] = Land::BeginYield(g_c[4 + i].h); });
        Sleep(100);
    }
    for (std::thread& x : two) x.join();
    const int won = reply[0] == Land::YIELD_DONE ? 0 : 1;
    check("YIELD.10 of two copies that ask at once one is told done, and the exports go there", reply[won] == Land::YIELD_DONE
          && reply[1 - won] == Land::YIELD_ALREADY && Land::s_successor.load() == g_c[4 + won].h, num(reply[0]) + "/" + num(reply[1]));
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("land_handoff_test -- one copy of the dumper taking over from another (Land.cpp), in this process\n");
#ifdef __SANITIZE_ADDRESS__
    printf("asan: on\n");
    size_t negLen = 0;
    if (getenv_s(&negLen, nullptr, 0, "UE5_ASAN_NEGATIVE_CONTROL") == 0 && negLen > 0) {
        char* volatile p = new char[16];
        p[16] = 1;   // heap-buffer-overflow: ASan ends the process here
        delete[] p;
    }
#endif
    loadCopies();
    Blocks_Who();
    Blocks_Pass();
    Blocks_Wait();
    Blocks_Overtaken();
    Blocks_Mailbox();
    Blocks_Hidden();
    Blocks_Yield();
    reset();
    unloadCopies();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return (g_fail > 0 || g_pass == 0) ? 1 : 0;
}
