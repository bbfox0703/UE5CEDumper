// fern_pipe_test.cpp
// UE5CEDumper — the pipe server (Fern.cpp) over real named pipes: its connections, its stop, who owns what a client
// turned on, and its commands.
//
// WHAT IT DRIVES
//   The framing of requests and replies; the instance limit and who holds the connections; a client that leaves in the
//   middle of a command; Stop, from every place a thread can be parked; a restart beside a connection the stop could not
//   end; the hold ledger's owners, an if_free refusal and what goes when a client leaves; the debug-camera release that
//   stays owed; the watches; the scan and rescan jobs; the version override; and each gameplay command's arguments and
//   reply. The commands that read a game: its objects, classes, functions, values and world, the value and group scans,
//   the lookups and paths, a write to memory, an invoke, a data table, a snapshot, and the call profiler and its trace.
//
// WHAT IS FAKED
//   * The client's process id (one seam): several clients of this test are then several processes.
//   * The gameplay modules, Stark and Frieren's half: each records what it was asked and answers what the block chose.
//   * The game is memory this test fills: names, reflection and a few objects. What reads it is the real Aura, Ubel, Serie,
//     Radar and Linie; the calls the hook would report are made by the test.
//   * Genau's sweeps, which would search this process, and Flamme's writes, which would reach the user's hint cache.
//   The pipes, the threads, the ledger (Voll), the watch slots (Kanne) and Sense are the real ones.

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>   // getenv_s: the AddressSanitizer build's negative control
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <deque>
#include <fstream>
#include <psapi.h>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "Fern.h"
#include "Flamme.h"
#include "Genau.h"
#include "Grimoire.h"

// ── what the fakes record. Declared before Fern.cpp, whose threads may outlive a block ───────────────────────────

static std::mutex g_mu;
static std::vector<std::string> g_log;     // every line logged, formatted
static std::vector<std::string> g_calls;   // what the modules were asked, in order
static void Line(std::vector<std::string>& into, const char* fmt, va_list ap) {
    char b[2048];
    vsnprintf(b, sizeof b, fmt, ap);
    std::lock_guard<std::mutex> lk(g_mu);
    into.emplace_back(b);
}
static std::string g_throwAtLog;            // logging a line with this in it throws, as running out of memory does
static void Call(const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(g_calls, fmt, ap); va_end(ap); }
static void Throwing() {
    std::lock_guard<std::mutex> lk(g_mu);
    if (g_throwAtLog.empty() || g_log.empty() || g_log.back().find(g_throwAtLog) == std::string::npos) return;
    g_throwAtLog.clear();   // once
    throw std::bad_alloc();
}
static void ThrowAtLog(const char* text) { std::lock_guard<std::mutex> lk(g_mu); g_throwAtLog = text; }
static bool Threw() { std::lock_guard<std::mutex> lk(g_mu); return g_throwAtLog.empty(); }
namespace Sein {
void Info(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(g_log, fmt, ap); va_end(ap); Throwing(); }
void Warn(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(g_log, fmt, ap); va_end(ap); }
void Error(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(g_log, fmt, ap); va_end(ap); }
void Debug(const char*, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    Line(g_log, fmt, ap);
    va_end(ap);
    Throwing();
}
}  // namespace Sein

// ── the seams ───────────────────────────────────────────────────────────────────────────────────────────────────

static std::atomic<DWORD> g_clientPid{0};       // the process the next client is; 0: this one, as Windows says
static std::atomic<bool>  g_pidUnreadable{false};
static std::atomic<int>   g_accepted{0};        // how many clients the server has taken
static BOOL WINAPI FxClientPid(HANDLE pipe, PULONG pid) {
    const DWORD as = g_clientPid.load();
    BOOL ok = GetNamedPipeClientProcessId(pipe, pid);
    if (g_pidUnreadable.load()) ok = FALSE;
    else if (as) *pid = as;
    g_accepted.fetch_add(1);
    return ok;
}
static std::mutex g_seamMu;
static std::function<void()> g_onCreated;       // after the server made an instance, before it listens on it
static HANDLE WINAPI FxCreatePipe(LPCWSTR name, DWORD open, DWORD mode, DWORD max, DWORD out, DWORD in, DWORD timeout,
                                  LPSECURITY_ATTRIBUTES sa) {
    const HANDLE h = CreateNamedPipeW(name, open, mode, max, out, in, timeout, sa);
    const DWORD err = GetLastError();
    std::function<void()> then;
    { std::lock_guard<std::mutex> lk(g_seamMu); then = g_onCreated; }
    if (then) then();
    SetLastError(err);
    return h;
}
static void OnCreated(std::function<void()> f) { std::lock_guard<std::mutex> lk(g_seamMu); g_onCreated = std::move(f); }

namespace Genau {
uintptr_t FxSweep();
size_t FxSweepMany(uintptr_t avoid, size_t max, std::vector<uintptr_t>& out);
uintptr_t FxSweepWorld();
bool FxValidate(uint32_t ueVersion);
uintptr_t FxGEngine(EnginePointers& out);
}  // namespace Genau
namespace Flamme {
ScanHints FxLoadHints(const char* peHash);
bool FxSaveOverride(const char* peHash, uint32_t version, const char* process);
bool FxSaveTimeout(const char* peHash, int32_t ms, const char* process);
void FxMethod(const char* peHash, const char* method);
}  // namespace Flamme

#define GetNamedPipeClientProcessId FxClientPid
#define CreateNamedPipeW FxCreatePipe
#define ExtraScanGObjects FxSweep
#define ExtraScanGObjectsCandidates FxSweepMany
#define ExtraScanGWorld FxSweepWorld
#define ValidateAndFixOffsets FxValidate
#define ResolveGEngineDeferred FxGEngine
#define LoadHints FxLoadHints
#define SaveUserOverride FxSaveOverride
#define SaveInvokeTimeout FxSaveTimeout
#define UpdateGObjectsMethod FxMethod
#undef LOG_CAT   // Routine.h brought Sein.h's empty default in; Fern.cpp names its own
#include "../src/Fern.cpp"  // NOLINT -- the seams above, and its file statics
#undef GetNamedPipeClientProcessId
#undef CreateNamedPipeW
#undef ExtraScanGObjects
#undef ExtraScanGObjectsCandidates
#undef ExtraScanGWorld
#undef ValidateAndFixOffsets
#undef ResolveGEngineDeferred
#undef LoadHints
#undef SaveUserOverride
#undef SaveInvokeTimeout
#undef UpdateGObjectsMethod

#include "../src/Lineal.h"
#include "fern_pipe_replies.h"

// ── harness ─────────────────────────────────────────────────────────────────────────────────────────────────────

static int g_pass = 0, g_fail = 0;
static void check(const char* label, bool cond, const std::string& got = {}) {
    if (cond) { ++g_pass; return; }
    ++g_fail;
    printf("  FAIL  %s%s%s\n", label, got.empty() ? "" : "   got: ", got.substr(0, 700).c_str());
}
static void blk(const char* name) { printf("- %s\n", name); }
static bool waitFor(const std::function<bool()>& cond, int ms) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end) {
        if (cond()) return true;
        Sleep(2);
    }
    return cond();
}
static size_t Logged(const char* needle) {
    std::lock_guard<std::mutex> lk(g_mu);
    size_t n = 0;
    for (const auto& l : g_log) n += l.find(needle) != std::string::npos;
    return n;
}
static size_t Called(const std::string& what) {
    std::lock_guard<std::mutex> lk(g_mu);
    size_t n = 0;
    for (const auto& c : g_calls) n += c == what;
    return n;
}
static std::string Joined() {
    std::lock_guard<std::mutex> lk(g_mu);
    std::string s;
    for (const auto& c : g_calls) s += (s.empty() ? "" : " | ") + c;
    return s;
}
static void Forget() { std::lock_guard<std::mutex> lk(g_mu); g_log.clear(); g_calls.clear(); }

// ── the fakes: Frieren's half ───────────────────────────────────────────────────────────────────────────────────

HMODULE g_hDllModule = nullptr;
std::atomic<bool> g_initInProgress{false};
std::atomic<uint32_t> g_initRun{1};
uintptr_t g_cachedGObjects = 0, g_cachedGNames = 0, g_cachedGWorld = 0, g_cachedGEngine = 0, g_cachedSparseDelegates = 0;
uint32_t g_cachedUEVersion = 504, g_cachedPreLadderUEVersion = 504;
bool g_cachedVersionDetected = true, g_cachedIsUserOverride = false, g_cachedIsLowConfidence = false;
bool g_cachedPreLadderLowConfidence = false, g_cachedAutoPending = false, g_cachedVersionTooOld = false;
bool g_cachedUObjectHeadShifted = false;
char g_cachedPeHash[17] = "00112233AABBCCDD";
const char *g_cachedPublisherThumbprint = nullptr;
const char *g_cachedGObjectsMethod = "aob", *g_cachedGNamesMethod = "aob", *g_cachedGWorldMethod = "aob",
           *g_cachedGEngineMethod = nullptr, *g_cachedSparseDelegatesMethod = "aob";
const char *g_cachedGObjectsPatternId = nullptr, *g_cachedGNamesPatternId = nullptr, *g_cachedGWorldPatternId = nullptr,
           *g_cachedGEnginePatternId = nullptr, *g_cachedSparseDelegatesPatternId = nullptr;
const char *g_cachedGWorldAob = nullptr, *g_cachedGWorldExport = nullptr, *g_cachedGObjectsExport = nullptr,
           *g_cachedGEngineAob = nullptr, *g_cachedGEngineExport = nullptr;
int g_cachedGObjectsAdjustment = 1, g_cachedGNamesAdjustment = 2;
int g_cachedGObjectsTried = 11, g_cachedGObjectsHit = 12, g_cachedGNamesTried = 13, g_cachedGNamesHit = 14,
    g_cachedGWorldTried = 15, g_cachedGWorldHit = 16;
int g_cachedGWorldAobPos = 3, g_cachedGWorldAobLen = 7, g_cachedGEngineAobPos = 0, g_cachedGEngineAobLen = 0;
uintptr_t g_cachedGObjectsScanAddr = 0xA1, g_cachedGNamesScanAddr = 0xA2, g_cachedGWorldScanAddr = 0xA3,
          g_cachedGEngineScanAddr = 0xA4, g_cachedSparseDelegatesScanAddr = 0xA5;
namespace ScanProgress {
std::atomic<int> phase{0};
std::string statusText;
std::mutex statusMutex;
std::string GetStatusText() { std::lock_guard<std::mutex> lk(statusMutex); return statusText; }
}  // namespace ScanProgress

static std::function<void()> g_onScan;           // during UE5_Init
static bool g_scanOk = true;
extern "C" bool UE5_Init() {
    Call("init");
    if (g_onScan) g_onScan();
    ScanProgress::phase = 7;
    return g_scanOk;
}
// An invoke: what ran, over which buffer, and what the game does with it.
static int32_t g_invokeRc = 0;
static std::string g_paramRefusal;
static std::function<void(uint8_t* params, uint32_t size)> g_onInvoke;
static uint32_t g_invokeSize = 0;
extern "C" uintptr_t UE5_GetObjectClass(uintptr_t obj) { return Ubel::GetClass(obj); }
extern "C" uintptr_t UE5_FindFunctionByName(uintptr_t cls, const char* name) {
    for (; cls; cls = Ubel::WalkClassEx(cls).SuperClass)
        for (const auto& f : Ubel::WalkFunctions(cls)) if (f.name == name) return f.address;
    return 0;
}
extern "C" int32_t UE5_CallProcessEventDirect(uintptr_t obj, uintptr_t fn, uintptr_t params) {
    Call("direct %s on %s", Ubel::GetName(fn).c_str(), Ubel::GetName(obj).c_str());
    if (g_onInvoke) g_onInvoke(reinterpret_cast<uint8_t*>(params), 0);
    return g_invokeRc;
}
extern "C" int32_t UE5_CallProcessEvent(uintptr_t, uintptr_t, uintptr_t) { return 0; }
extern "C" int32_t UE5_CallProcessEventEx(uintptr_t obj, uintptr_t fn, uintptr_t params, uint32_t size) {
    Call("queued %s on %s", Ubel::GetName(fn).c_str(), Ubel::GetName(obj).c_str());
    g_invokeSize = size;
    if (g_onInvoke) g_onInvoke(reinterpret_cast<uint8_t*>(params), size);
    return g_invokeRc;
}
static std::atomic<bool> g_hookActive{true}, g_hookInstalls{true};
extern "C" bool UE5_EnsureGameThreadHook() {
    Call("ensure hook");
    if (g_hookInstalls) g_hookActive = true;
    return g_hookActive;
}
extern "C" bool UE5_IsGameThreadHookActive() { return g_hookActive; }
static int g_peOffset = 0x260;
extern "C" int UE5_GetProcessEventOffset() { return g_peOffset; }

// What is on now. A feature that is asked on is on; `g_rc` below 0 refuses and changes nothing.
static std::atomic<int32_t> g_rc{0};
static std::mutex g_onMu;
static std::map<std::string, bool> g_on;
static bool On(const std::string& what) { std::lock_guard<std::mutex> lk(g_onMu); return g_on[what]; }
static void SetOn(const std::string& what, bool v) { std::lock_guard<std::mutex> lk(g_onMu); g_on[what] = v; }
static int32_t Turn(const std::string& what, bool on) {
    if (g_rc < 0) return g_rc;
    SetOn(what, on);
    return on ? 1 : 0;
}
static std::function<void()> g_inGodRead, g_inCursorRead;   // what happens inside get_god_mode and get_mouse_cursor
extern "C" int32_t UE5_SetGodMode(int32_t on) { Call("god mode %d", on); return Turn("god", on != 0); }
extern "C" int32_t UE5_GetGodMode() { if (g_inGodRead) g_inGodRead(); return g_rc < 0 ? g_rc.load() : On("god"); }
extern "C" int32_t UE5_GetProtectState(int32_t* want, int32_t* live, int32_t* resolvable) {
    *want = On("god"); *live = 0; *resolvable = 1;
    return g_rc;
}
// The debug camera: on, or an ON on its way, and what the next OFF answers.
static std::atomic<int32_t> g_camera{0}, g_cameraOffAnswer{0};
static std::atomic<uint64_t> g_cameraPendingBy{0}, g_cameraJoinedBy{0};
static std::atomic<bool> g_cameraOutstanding{false};
static std::function<void()> g_onCameraRead;
extern "C" int32_t UE5_GetDebugCameraState() { if (g_onCameraRead) g_onCameraRead(); return g_camera; }
extern "C" int32_t UE5_SetDebugCamera(int32_t on) {
    Call("camera %d%s", on, Tot::IsBackgroundWorker() ? " as a worker" : "");
    if (g_rc < 0) return g_rc;
    if (!on && g_cameraOffAnswer != 0) return g_cameraOffAnswer;
    g_camera = on;
    return on;
}
namespace FrierenDebugCamera {
bool PendingOn(uint64_t& owner) { owner = g_cameraPendingBy; return owner != 0; }
bool ConsumeJoin(uint64_t caller, uint64_t& joinedBy) {
    Call("join asked by %llu", (unsigned long long)caller);
    joinedBy = g_cameraJoinedBy.exchange(0);
    return joinedBy != 0;
}
bool ToggleOutstanding() { return g_cameraOutstanding; }
}  // namespace FrierenDebugCamera
static bool g_initHeld = false;   // another command settles the engine state
static ::DynOff::StructuralVersion g_climb{};
static Genau::ReplaceResult g_replace{};
namespace FrierenInit {
void BeginApply() { Call("fence up"); }
void EndApply() { Call("fence down"); }
DynOff::StructuralVersion CorrectVersionStructurally(unsigned v, bool user, const char* who) {
    Call("climb %u %d %s", v, user ? 1 : 0, who);
    DynOff::StructuralVersion r = g_climb;
    if (r.version == 0) r.version = v;
    return r;
}
bool TryHoldInit() { return !g_initHeld; }
void ReleaseInitHold() { Call("init released"); }
Genau::ReplaceResult ReplaceDecoyGObjects(uintptr_t published, const std::vector<uintptr_t>& c) {
    Call("replace %llX with %zu", (unsigned long long)published, c.size());
    if (g_replace.outcome == Genau::ReplaceOutcome::Replaced) g_cachedGObjects = c.front();
    return g_replace;
}
bool CheckAndRecoverGWorld(const char* who) { Call("gworld check %s", who); return true; }
}  // namespace FrierenInit
namespace FrierenInvoke {
bool PrepareObjectParams(uintptr_t fn, uint8_t* params, size_t size, bool, std::string& why) {
    int32_t first = 0;
    if (params && size >= 4) memcpy(&first, params, 4);
    Call("prepare %s, first %d", Ubel::GetName(fn).c_str(), first);
    why = g_paramRefusal;
    return why.empty();
}
}  // namespace FrierenInvoke

// ── the fakes: Stark ────────────────────────────────────────────────────────────────────────────────────────────

static std::atomic<bool> g_hasOriginal{true};
static std::atomic<uint64_t> g_sinceFire{10};
static std::atomic<int32_t> g_timeoutMs{5000};
static std::vector<std::pair<uint64_t, int32_t>> g_outstanding;
static int32_t g_dropped = 0;
static uint64_t g_blocker = 0, g_ifFreeBlocker = 0;
static thread_local uint64_t t_owner = 0;
static thread_local bool t_ifFree = false;
namespace Stark {
bool HasOriginal() { return g_hasOriginal; }
bool IsHookActive() { return g_hookActive; }
uint64_t MsSinceLastHookFire() { return g_sinceFire; }
uint64_t GetHookFireCount() { return 77; }
bool IsGameThreadResponsive(int32_t) { return g_sinceFire < 500; }
static std::atomic<GameThreadLiveness> g_live{GameThreadLiveness::Responsive};
GameThreadLiveness GetGameThreadLiveness(int32_t) { return g_live; }
void SetInvokeTimeoutMs(int32_t ms) { g_timeoutMs = ms ? ms : kDefaultInvokeTimeoutMs; }
int32_t GetInvokeTimeoutMs() { return g_timeoutMs; }
static uintptr_t g_hooked = 0;
uintptr_t HookedAddress() { return g_hooked; }
uint64_t LastInvokeBlocker() { return g_blocker; }
uint64_t IfFreeBlocker(uint64_t) { return g_ifFreeBlocker; }
std::vector<std::pair<uint64_t, int32_t>> OutstandingInvokes() { return g_outstanding; }
int32_t DropQueuedInvokesOf(uint64_t owner) { Call("drop invokes of %llu", (unsigned long long)owner); return g_dropped; }
InvokeOwnerScope::InvokeOwnerScope(uint64_t owner, bool ifFree) : m_prevOwner(t_owner), m_prevIfFree(t_ifFree) {
    t_owner = owner;
    t_ifFree = ifFree;
}
InvokeOwnerScope::~InvokeOwnerScope() { t_owner = m_prevOwner; t_ifFree = m_prevIfFree; }
}  // namespace Stark

// ── the fakes: the gameplay modules ─────────────────────────────────────────────────────────────────────────────

// How much of a field's place is known: 0 all of it, 1 not resolved, 2 no owner, 3 no offset, 4 the offset is 0.
static int g_half = 0;
template <class I> static I Halved(I i) {
    if (g_half == 1) i.resolved = false;
    if (g_half == 2) i.ownerAddr = 0;
    if (g_half >= 3) i.fieldOffset = g_half == 3 ? -1 : 0;
    return i;
}
namespace Laufen {
static KnobInfo Knob(int32_t k) {
    KnobInfo i;
    i.resolved = true; i.current = 600 + k; i.base = 300 + k; i.multiplier = 2; i.active = On("knob" + std::to_string(k));
    i.ownerAddr = 0x1000 + k; i.fieldOffset = 0x20 + k; i.fieldName = "Knob" + std::to_string(k);
    return Halved(i);
}
static GravDirInfo Dir() {
    GravDirInfo g;
    g.resolved = true; g.x = 1; g.y = 2; g.z = 3; g.active = On("gravdir");
    g.ownerAddr = 0x1010; g.fieldOffset = 0x30; g.fieldName = "GravityDirection";
    return Halved(g);
}
int32_t GetSnapshot(Snapshot& out) {
    out.hasCmc = g_half != 1; out.cmcAddr = g_half == 2 ? 0 : 0xCC;
    for (int k = 0; k < KNOB_COUNT; ++k) out.knobs[k] = Knob(k);
    out.gravDir = Dir();
    return g_rc;
}
int32_t GetKnob(int32_t k, KnobInfo& out) { out = Knob(k); return 0; }
int32_t SetMultiplier(int32_t k, double m) { Call("knob %d x%g", k, m); return Turn("knob" + std::to_string(k), true); }
int32_t ResetKnob(int32_t k) { Call("knob %d reset", k); return Turn("knob" + std::to_string(k), false); }
int32_t SetGravityDirection(double x, double y, double z) {
    Call("gravity to %g %g %g", x, y, z);
    return Turn("gravdir", x != 0 || y != 0 || z != 0);
}
int32_t ResetGravityDirection() { Call("gravity reset"); return Turn("gravdir", false); }
int32_t GetGravityDirection(GravDirInfo& out) { out = Dir(); return 0; }
}  // namespace Laufen
namespace Hemmung {
static DilationInfo Dil(int32_t t) {
    DilationInfo d;
    d.resolved = true; d.current = 0.5 + t; d.base = 1; d.value = 0.25; d.active = On("time" + std::to_string(t));
    d.ownerAddr = 0x2000 + t; d.fieldOffset = 0x40 + t; d.fieldName = "Dilation" + std::to_string(t);
    return Halved(d);
}
int32_t GetSnapshot(Snapshot& out) { out.dils[0] = Dil(0); out.dils[1] = Dil(1); return g_rc; }
int32_t GetDilation(int32_t t, DilationInfo& out) { out = Dil(t); return 0; }
int32_t SetDilation(int32_t t, double v) { Call("time %d %g", t, v); return Turn("time" + std::to_string(t), true); }
int32_t ResetDilation(int32_t t) { Call("time %d reset", t); return Turn("time" + std::to_string(t), false); }
}  // namespace Hemmung
static std::mutex g_forceMu;
static std::vector<Solide::ForcedFieldInfo> g_forced;
static int32_t g_heldCount = 3, g_forceState = 0;
namespace Solide {
int32_t AddForce(const char* cls, const char* field, int32_t kind, double value) {
    Call("force %s.%s %d %g", cls, field, kind, value);
    if (g_rc < 0) return g_rc;
    const auto plain = [](std::string s) { return s.size() > 3 && s.substr(s.size() - 3) == "[0]" ? s.substr(0, s.size() - 3) : s; };
    ForcedFieldInfo f;
    f.className = cls; f.fieldName = field; f.kind = kind; f.value = value; f.held = g_heldCount;
    f.poolTruncated = true; f.templatesSkipped = 4; f.sampleOwner = g_half == 2 ? 0 : 0x3000; f.sampleOffset = g_half >= 3 ? 3 - g_half + (g_half == 3 ? -1 : 1) : 0x50;
    std::lock_guard<std::mutex> lk(g_forceMu);
    for (auto& was : g_forced)
        if (was.className == f.className && plain(was.fieldName) == plain(field)) { f.fieldName = plain(field); was = f; return g_heldCount; }
    g_forced.push_back(f);
    return g_heldCount;
}
int32_t RemoveForce(const char* cls, const char* field) {
    Call("unforce %s.%s", cls, field);
    std::lock_guard<std::mutex> lk(g_forceMu);
    for (auto it = g_forced.begin(); it != g_forced.end(); ++it)
        if (it->className == cls && it->fieldName == field) { g_forced.erase(it); return 0; }
    return FR_ERR_NO_TARGET;
}
int32_t ClearAll() { Call("unforce all"); std::lock_guard<std::mutex> lk(g_forceMu); g_forced.clear(); return 0; }
int32_t GetState(std::vector<ForcedFieldInfo>& out) { std::lock_guard<std::mutex> lk(g_forceMu); out = g_forced; return g_forceState; }
int32_t FindStealthMeter(std::vector<StealthCandidate>& out, int32_t max, Aura::RelatedObjectsStats* stats) {
    Call("stealth %d", max);
    StealthCandidate c;
    c.className = "Hero"; c.classAddr = 0x51; c.fieldName = "Noise"; c.typeName = "FloatProperty"; c.ownerAddr = 0x52;
    c.current = 0.5; c.score = 8;
    out.push_back(c);
    stats->deadlineHit = true;
    stats->maxResults = 9;
    return g_rc;
}
}  // namespace Solide
static int32_t g_flyPreset = 0;
static double g_flySpeed = 1200;
namespace Dunste {
int32_t SetEnabled(bool on) { Call("fly %d", on ? 1 : 0); return Turn("fly", on); }
int32_t SetSpeed(double v) { Call("fly speed %g", v); g_flySpeed = v; return 0; }
int32_t SetPreset(int32_t p) { if (p < 0 || p > 2) return -1; Call("fly preset %d", p); g_flyPreset = p; return p; }
int32_t SetNoclip(bool on) { Call("fly noclip %d", on ? 1 : 0); SetOn("noclip", on); return 0; }
int32_t GetStatus(FlyStatus& s) {
    s.code = g_rc; s.active = On("fly"); s.noclip = On("noclip"); s.hasCmc = g_half != 1; s.cmcAddr = g_half == 2 ? 0 : 0xCC; s.preset = g_flyPreset;
    s.speed = g_flySpeed; s.modeResolved = true; s.currentMode = 5; s.collision = 0;
    return g_rc;
}
}  // namespace Dunste
static std::vector<uint64_t> g_seeThrough;   // who claims it
static std::mutex g_seeMu;
namespace Schlacht {
int32_t SetEnabled(bool on, uint64_t owner) {
    Call("see-through %d by %llu", on ? 1 : 0, (unsigned long long)owner);
    if (g_rc < 0) return g_rc;
    std::lock_guard<std::mutex> lk(g_seeMu);
    if (on) ClaimOwner(g_seeThrough, owner); else g_seeThrough.clear();
    return on ? 1 : 0;
}
OwnerRelease Release(uint64_t owner, const std::function<bool(uint64_t)>& live) {
    const bool still = live && live(owner);
    std::lock_guard<std::mutex> lk(g_seeMu);
    const OwnerRelease r = ReleaseOwner(g_seeThrough, owner, still);
    if (r != OwnerRelease::NotHeld) Call("see-through claim of %llu %s", (unsigned long long)owner, still ? "stays" : "goes");
    return r;
}
void SetPierceCount(int32_t n) { Call("pierce %d", n); }
int32_t GetStatus(SeeThroughStatus& s, uint64_t caller) {
    std::lock_guard<std::mutex> lk(g_seeMu);
    s.code = g_rc; s.active = !g_seeThrough.empty(); s.hasTarget = true; s.hiddenCount = 2; s.hiddenActors = { 0x61, 0x62 };
    s.pierceCount = 3; s.claims = static_cast<int32_t>(g_seeThrough.size()); s.ceClaimed = HasOwner(g_seeThrough, kOwnerCe);
    s.callerClaimed = HasOwner(g_seeThrough, caller); s.restorePending = true; s.restoreAbandoned = false;
    return g_rc;
}
}  // namespace Schlacht
namespace Grausam {
int SetForegroundLock(bool on) { Call("foreground %d", on ? 1 : 0); return Turn("foreground", on); }
int IsForegroundLockEnabled() { return On("foreground") ? 1 : 0; }
}  // namespace Grausam
static Edel::CurrentTargetResult g_target;
namespace Edel { CurrentTargetResult DetectCurrentTarget(int32_t max) { Call("target %d", max); return g_target; } }

static std::string g_throwText;   // the next marker clear throws this
static bool g_throwOdd = false;   // ...or something that is no std::exception
static Wirbel::Marker g_marker{};
static bool g_parentRel = false, g_landingKnown = true, g_moves = true, g_resolved = true, g_hasPawn = true;
namespace Wirbel {
static Pose P(double base) { return { base, base + 1, base + 2, base + 3, base + 4, base + 5 }; }
int32_t GetPoseAndMovement(Pose& p, char* map, int32_t cap, uint8_t* source, MovementState& mv, bool* rel) {
    p = P(10);
    snprintf(map, static_cast<size_t>(cap), "MapA");
    *source = g_parentRel ? 0 : 1;
    *rel = g_parentRel;
    mv.PawnAddr = 0x71;
    mv.HasMovement = g_moves;
    mv.VelX = 1; mv.VelY = 2; mv.VelZ = 3; mv.AccX = 4; mv.AccY = 5; mv.AccZ = 6; mv.Speed = 7;
    if (g_resolved) {
        mv.LocOwnerAddr = 0x72; mv.LocFieldOffset = 0x10; mv.RotOwnerAddr = 0x73; mv.RotFieldOffset = 0x11;
        mv.VelOwnerAddr = 0x74; mv.VelFieldOffset = 0x12; mv.AccOwnerAddr = 0x75; mv.AccFieldOffset = 0x13;
        if (g_half == 2) mv.LocOwnerAddr = mv.RotOwnerAddr = mv.VelOwnerAddr = mv.AccOwnerAddr = 0;
        if (g_half >= 3) mv.LocFieldOffset = mv.RotFieldOffset = mv.VelFieldOffset = mv.AccFieldOffset = g_half == 3 ? -1 : 0;
    }
    return g_rc;
}
int32_t GetTrainerOffsets(TrainerOffsets& t) {
    t.ChainCount = 2;
    snprintf(t.Chain[0].Field, sizeof t.Chain[0].Field, "GameInstance");
    t.Chain[0].Offset = 0x1D8;
    snprintf(t.Chain[1].Field, sizeof t.Chain[1].Field, "LocalPlayers[0]");
    t.Chain[1].Offset = 0x38; t.Chain[1].Deref = false;
    t.PawnToRoot = 1; t.RootToRelLoc = 2; t.FVectorWidth = 3; t.PawnToCmc = 4; t.WalkSpeedOff = 5; t.GravityOff = 6;
    t.JumpOff = 7; t.CtrlRotOff = 8; t.CtrlRotSize = 9; t.PawnToController = 10; t.MoveModeOff = 11; t.VelocityOff = 12;
    t.VelocitySize = 13;
    return g_rc;
}
int32_t GetPov(Pov& v) {
    v.Cam = P(20); v.Fov = 90; v.HasPawn = g_hasPawn; v.Pawn = P(30); v.Source = g_resolved ? 1 : 0;
    if (g_resolved) { v.CamOwnerAddr = 0x81; v.CamLocFieldOffset = 0x21; v.CamRotFieldOffset = 0x22; v.CamFovFieldOffset = 0x23; }
    if (g_half >= 3) v.CamLocFieldOffset = v.CamRotFieldOffset = v.CamFovFieldOffset = g_half == 3 ? -1 : 0;
    return g_rc;
}
int32_t SaveMarker(int32_t s) { Call("save %d", s); return g_rc; }
int32_t RecallMarker(int32_t s, bool force, uint8_t* tier) { Call("recall %d %d", s, force ? 1 : 0); *tier = 2; return g_rc; }
int32_t RecallExplicit(const Pose& p, bool rot, uint8_t* tier, bool keep) {
    Call("go %g %g %g %g %g %g rot %d keep %d", p.X, p.Y, p.Z, p.Pitch, p.Yaw, p.Roll, rot ? 1 : 0, keep ? 1 : 0);
    *tier = 1;
    return g_rc;
}
int32_t TeleportToCursor(double z, int32_t ch, bool center, Pose* hit, uint8_t* tier, bool* used) {
    Call("cursor %g %d %d", z, ch, center ? 1 : 0);
    *hit = P(40); *tier = 3; *used = true;
    return g_rc;
}
int32_t GetMarker(int32_t s, Marker& out) {
    if (s != 1) return TP_ERR_EMPTY_MARKER;
    out = g_marker;
    return 0;
}
int32_t ClearMarker(int32_t s) {
    Call("clear %d", s);
    if (g_throwOdd) throw 42;
    if (!g_throwText.empty()) throw std::runtime_error(g_throwText);
    return g_rc;
}
int32_t RecallLast(uint8_t* tier) { Call("last"); *tier = 1; return g_rc; }
int32_t GetLast(Marker& out) { if (!g_marker.Valid) return TP_ERR_EMPTY_MARKER; out = g_marker; return 0; }
int32_t TeleportRelative(double d, bool horizontal, Pose& p, uint8_t* tier, bool* known) {
    Call("step %g %d", d, horizontal ? 1 : 0);
    p = P(50); *tier = 2; *known = g_landingKnown;
    return g_rc;
}
int32_t SetMouseCursor(bool show, bool* state) { Call("mouse %d", show ? 1 : 0); *state = show; return g_rc; }
int32_t GetMouseCursor(bool* state) { if (g_inCursorRead) g_inCursorRead(); *state = true; return g_rc; }
bool GetCurrentMapName(char* b, int32_t cap) { snprintf(b, static_cast<size_t>(cap), "MapB"); return true; }
}  // namespace Wirbel

// ── the fakes: the sweeps and the hint cache ────────────────────────────────────────────────────────────────────

static std::function<void()> g_inSweep;
static uintptr_t g_sweepGObjects = 0, g_sweepGWorld = 0;
static std::vector<uintptr_t> g_sweepMany;
static bool g_validateOk = true;
static uintptr_t g_gengine = 0;
namespace Genau {
uintptr_t FxSweep() { Call("sweep"); if (g_inSweep) g_inSweep(); return g_sweepGObjects; }
size_t FxSweepMany(uintptr_t avoid, size_t max, std::vector<uintptr_t>& out) {
    Call("sweep past %llX max %zu", (unsigned long long)avoid, max);
    if (g_inSweep) g_inSweep();
    out = g_sweepMany;
    return out.size();
}
uintptr_t FxSweepWorld() { Call("sweep gworld"); if (g_inSweep) g_inSweep(); return g_sweepGWorld; }
bool FxValidate(uint32_t v) { Call("validate %u", v); DynOff::bOffsetsProbeRan = true; return g_validateOk; }
uintptr_t FxGEngine(EnginePointers& e) {
    Call("gengine");
    if (g_gengine) { e.GEngine = g_gengine; e.gengineMethod = "found"; e.genginePatternId = "GENG_9"; e.gengineScanAddr = 0xA9; e.gengineAob = "48 8B"; e.gengineExport = "GEngine"; e.gengineAobPos = 5; e.gengineAobLen = 9; }
    return g_gengine;
}
}  // namespace Genau
static Flamme::ScanHints g_hints{};
static bool g_saveOk = true;
namespace Flamme {
ScanHints FxLoadHints(const char*) { return g_hints; }
bool FxSaveOverride(const char* h, uint32_t v, const char* p) { Call("save override %s %u %s", h, v, p); return g_saveOk; }
bool FxSaveTimeout(const char* h, int32_t ms, const char* p) { Call("save timeout %s %d %s", h, ms, p); return g_saveOk; }
void FxMethod(const char*, const char* m) { Call("hint cache %s", m); }
}  // namespace Flamme

// ── a client ────────────────────────────────────────────────────────────────────────────────────────────────────

struct Client {
    HANDLE h = INVALID_HANDLE_VALUE;
    std::string buf;
    std::vector<json> events;
    int id = 100;
    explicit Client(DWORD pid = 0, int ms = 3000) { Open(pid, ms); }
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    ~Client() { Close(); }
    bool Open(DWORD pid = 0, int ms = 3000) {
        const int before = g_accepted;
        g_clientPid = pid;
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        do {
            h = CreateFileW(Voll::OwnPipeName().c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE) break;
            Sleep(2);
        } while (std::chrono::steady_clock::now() < end);
        return h != INVALID_HANDLE_VALUE && waitFor([&] { return g_accepted > before; }, ms);
    }
    void Close() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); h = INVALID_HANDLE_VALUE; }
    bool Send(const std::string& raw) {
        DWORD n = 0;
        return WriteFile(h, raw.data(), static_cast<DWORD>(raw.size()), &n, nullptr) && n == raw.size();
    }
    // The next line, or "" when none came in time or the server closed the connection (`gone`).
    bool gone = false;
    std::string Read(int ms = 5000) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        for (;;) {
            const size_t nl = buf.find('\n');
            if (nl != std::string::npos) { std::string l = buf.substr(0, nl); buf.erase(0, nl + 1); return l; }
            DWORD avail = 0;
            if (!PeekNamedPipe(h, nullptr, 0, nullptr, &avail, nullptr)) { gone = true; return {}; }
            if (avail) {
                std::string got(avail, '\0');
                DWORD n = 0;
                if (!ReadFile(h, got.data(), avail, &n, nullptr)) { gone = true; return {}; }
                buf.append(got.data(), n);
                continue;
            }
            if (std::chrono::steady_clock::now() >= end) return {};
            Sleep(1);
        }
    }
    json Reply(int ms = 5000) {
        for (;;) {
            const std::string l = Read(ms);
            if (l.empty()) return json::object();
            json j = json::parse(l, nullptr, false);
            if (j.is_object() && j.contains("event")) { events.push_back(j); continue; }
            return j;
        }
    }
    // One request and its reply. An answer to another request, or none, reads as {}.
    json Ask(const std::string& cmd, json args = json::object(), int ms = 5000) {
        args["cmd"] = cmd;
        args["id"] = ++id;
        if (!Send(args.dump() + "\n")) return json::object();
        const json r = Reply(ms);
        return r.value("id", -1) == id ? r : json::object();
    }
};
static bool Ok(const json& r) { return r.is_object() && r.value("ok", false); }
static std::string Err(const json& r) { return r.is_object() && !r.value("ok", true) ? r.value("error", "") : ""; }
template <class T> static T Get(const json& j, const char* path, T def) {
    try { return j.at(json::json_pointer(path)).get<T>(); } catch (...) { return def; }
}
static std::string Str(const json& j, const char* path) { return Get<std::string>(j, path, "?"); }
static std::string Self() {
    char path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    return strrchr(path, '\\') + 1;
}
static bool Has(const json& j, const char* key) { return j.is_object() && j.contains(key); }

// ── a server ────────────────────────────────────────────────────────────────────────────────────────────────────

static std::unique_ptr<Fern> g_server;
// Stop on a thread of its own: one that never returns fails the check, and the clients this then sends wake what it
// waits for, so the rest of the test still runs.
static long long StopIt(Fern& f, int ms = 4000) {
    const auto t0 = std::chrono::steady_clock::now();
    auto done = std::async(std::launch::async, [&f] { f.Stop(true); });
    long long took = -1;
    if (done.wait_for(std::chrono::milliseconds(ms)) == std::future_status::ready)
        took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    std::vector<HANDLE> wake;
    while (done.wait_for(std::chrono::milliseconds(20)) != std::future_status::ready) {
        const HANDLE h = CreateFileW(Voll::OwnPipeName().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) wake.push_back(h);
    }
    for (HANDLE h : wake) CloseHandle(h);
    return took;
}
static void Fresh() {
    OnCreated(nullptr);
    g_inGodRead = nullptr; g_inCursorRead = nullptr; g_onScan = nullptr; g_inSweep = nullptr; g_onCameraRead = nullptr;
    if (g_server) { StopIt(*g_server); g_server.reset(); }
    { std::lock_guard<std::mutex> lk(g_onMu); g_on.clear(); }
    { std::lock_guard<std::mutex> lk(g_forceMu); g_forced.clear(); }
    { std::lock_guard<std::mutex> lk(g_seeMu); g_seeThrough.clear(); }
    for (const auto& [hold, owner] : Voll::Holds().Snapshot()) Voll::Holds().SetOwner(hold, 0);
    g_rc = 0; g_camera = 0; g_cameraOffAnswer = 0; g_cameraPendingBy = 0; g_cameraJoinedBy = 0; g_cameraOutstanding = false;
    g_peOffset = 0x260; g_hookActive = true; g_hookInstalls = true; g_hasOriginal = true; g_sinceFire = 10; g_outstanding.clear(); g_dropped = 0;
    g_heldCount = 3; g_forceState = 0; g_half = 0; g_throwText.clear(); g_throwOdd = false; g_parentRel = false; g_landingKnown = true;
    g_moves = true; g_resolved = true; g_hasPawn = true; g_marker = {}; g_initHeld = false; g_climb = {}; g_replace = {};
    g_sweepGObjects = 0; g_sweepGWorld = 0; g_sweepMany.clear(); g_validateOk = true; g_gengine = 0; g_hints = {};
    g_saveOk = true; g_scanOk = true; g_pidUnreadable = false; g_blocker = 0; g_ifFreeBlocker = 0;
    g_invokeRc = 0; g_paramRefusal.clear(); g_onInvoke = nullptr; g_invokeSize = 0;
    g_cachedGObjects = g_cachedGNames = g_cachedGWorld = g_cachedGEngine = 0;
    g_cachedGObjectsMethod = g_cachedGWorldMethod = "aob"; g_cachedGEngineMethod = nullptr; g_cachedVersionTooOld = false;
    g_cachedUEVersion = g_cachedPreLadderUEVersion = 504; g_cachedIsUserOverride = false; g_cachedIsLowConfidence = false;
    g_cachedVersionDetected = true; g_cachedAutoPending = false; g_cachedPreLadderLowConfidence = false;
    g_cachedPublisherThumbprint = nullptr;
    g_cachedGEnginePatternId = g_cachedGEngineAob = g_cachedGEngineExport = nullptr;
    g_cachedGEngineAobPos = g_cachedGEngineAobLen = 0; g_cachedGEngineScanAddr = 0xA4;
    g_flyPreset = 0; g_flySpeed = 1200;
    g_initInProgress = false;
    DynOff::bOffsetsProbeRan = false;
    DynOff::UFUNCTION_TAIL_MEASURED.store(-1);
    ScanProgress::phase = 0;
    Tot::ResetShutdown();
    Tot::ResetPerCommand();
    Forget();
    g_server = std::make_unique<Fern>();
}
static void Serve() { Fresh(); g_server->Start(); }
static size_t Clients() {
    Client c;
    const json r = c.Ask("pipe_clients");
    return r.contains("clients") ? r["clients"].size() - 1 : 0;
}
static json HoldRow(const json& holds, const char* name) {
    if (holds.contains("holds"))
        for (const auto& h : holds["holds"])
            if (h.value("hold", "") == name) return h;
    return json::object();
}
// A gate a command waits in until the test lets it go.
struct Gate {
    std::atomic<int> inside{0};
    std::atomic<bool> open{false};
    std::atomic<bool> cut{false};        // the wait ended because this thread was asked to stop
    std::atomic<bool> heed{true};        // give up when asked, as a scan does
    void Wait() {
        ++inside;
        while (!open) {
            if (heed && Tot::Requested()) { cut = true; break; }
            Sleep(2);
        }
        --inside;
    }
};

// ── the blocks ──────────────────────────────────────────────────────────────────────────────────────────────────

static void Lines() {
    blk("LINE: one JSON object a line, one reply a request");
    Serve();
    Client c;
    json r = c.Ask("get_god_mode");
    check("LINE.01 a request is answered under its own id", Ok(r) && r.value("id", 0) == c.id && Get(r, "/state", -9) == 0, r.dump());
    c.Send("{\"id\":7,\"cmd\":\"get_god_mode\"}\r\n");
    r = c.Reply();
    check("LINE.02 a CR before the newline is not part of the request", Ok(r) && r.value("id", 0) == 7, r.dump());
    c.Send("{\"id\":8,\"cmd\":\"get_god_mode\"}\n{\"id\":9,\"cmd\":\"get_mouse_cursor\"}\n{\"id\":");
    r = c.Reply();
    const json second = c.Reply();
    check("LINE.03 two requests in one write are answered in order", r.value("id", 0) == 8 && second.value("id", 0) == 9);
    c.Send("10,\"cmd\":\"get_god_mode\"}\n");
    r = c.Reply();
    check("LINE.04 a request in two writes is one request", Ok(r) && r.value("id", 0) == 10, r.dump());
    c.Send("this is no JSON\n");
    r = c.Reply();
    check("LINE.05 what is no JSON is answered, not dropped", Err(r) == "Invalid JSON", r.dump());
    for (const char* odd : { "42\n", "[1]\n", "{\"id\":\"x\",\"cmd\":\"init\"}\n", "{\"id\":5,\"cmd\":7}\n", "null\n" }) {
        c.Send(odd);
        r = c.Reply();
        check("LINE.06 a request of the wrong shape is refused", Err(r).rfind("Internal error", 0) == 0, std::string(odd) + r.dump());
    }
    r = c.Ask("no_such_command");
    check("LINE.07 an unknown command is named", Err(r) == "Unknown command: no_such_command", r.dump());
    c.Send("\n\r\n{\"id\":11,\"cmd\":\"get_god_mode\"}\n");
    r = c.Reply();
    check("LINE.08 an empty line is no goodbye: the next request is answered", Ok(r) && r.value("id", 0) == 11, r.dump());

    Client big;
    big.Send("{\"id\":12,\"cmd\":\"get_god_mode\",\"pad\":\"" + std::string(Grimoire::PIPE_BUF_SIZE, 'x') + "\"}\n");
    r = big.Reply();
    check("LINE.09 a request over the limit is refused in words, under its own id", Err(r).find("too long") != std::string::npos
          && r.value("id", 0) == 12, r.dump());
    big.Send("{\"pad\":\"" + std::string(Grimoire::PIPE_BUF_SIZE * 3, 'x') + "\",\"id\":14}\n");
    r = big.Reply();
    check("LINE.12 ...also when its id comes last", Err(r).find("too long") != std::string::npos
          && r.value("id", -1) == 14, r.dump());
    big.Send("{\"id\":15.5,\"pad\":\"" + std::string(Grimoire::PIPE_BUF_SIZE, 'x') + "\",\"args\":{\"id\":16}}\n");
    r = big.Reply();
    check("LINE.13 ...and an id that is another's, or none, is not guessed at", Err(r).find("too long") != std::string::npos
          && r.value("id", -1) == 0, r.dump());
    r = big.Ask("get_god_mode");
    check("LINE.10 ...and the next one on that connection is answered", Ok(r), r.dump());
    const std::string fits = "{\"id\":13,\"cmd\":\"get_god_mode\",\"pad\":\"";
    c.Send(fits + std::string(Grimoire::PIPE_BUF_SIZE - fits.size() - 2, 'x') + "\"}\n");
    r = c.Reply();
    check("LINE.11 the longest request that fits is answered", Ok(r) && r.value("id", 0) == 13, r.dump());
}

// A number that does not fit is no other number: cut to 32 bits, a slot of 2^32 is marker 0.
static void Numbers() {
    blk("NUM: a number that does not fit is refused, never cut");
    Serve();
    Client c;
    const int64_t wide = 4294967296;
    struct Case { const char* cmd; const char* key; int64_t value; json rest; const char* never; };
    for (const Case& t : { Case{ "teleport_clear_marker", "slot", wide, json::object(), "clear 0" }, Case{ "teleport_save_marker", "slot", wide, json::object(), "save 0" },
                           Case{ "teleport_save_marker", "slot", -wide, json::object(), "save 0" }, Case{ "teleport_save_marker", "slot", 2147483648, json::object(), "save -2147483648" },
                           Case{ "set_ue_version_override", "version", wide + 502, json::object(), "save override" }, Case{ "set_ue_version_override", "version", wide, json::object(), "save override" },
                           Case{ "seethrough_set", "count", wide + 3, json::object(), "pierce 3" } }) {
        json args = t.rest;
        args[t.key] = t.value;
        Forget();
        const json r = c.Ask(t.cmd, args);
        check("NUM.01 a number wider than its field is named and changes nothing", Err(r).find(t.key) != std::string::npos && Err(r).find(std::to_string(t.value)) != std::string::npos
              && Joined().find(t.never) == std::string::npos, std::string(t.cmd) + ": " + r.dump() + Joined());
    }
    check("NUM.02 a size too", Err(c.Ask("read_mem", { { "addr", Renge::AddrToStr(reinterpret_cast<uintptr_t>(&wide)) }, { "size", wide + 1 } })).find("size") != std::string::npos);
    Forget();
    json r = c.Ask("teleport_save_marker", { { "slot", 1.5 } });
    check("NUM.03 a fraction is no slot", Err(r).find("slot") != std::string::npos && Called("save 1") == 0, r.dump());
    r = c.Ask("teleport_save_marker", { { "slot", 2.0 } });
    check("NUM.04 a whole number written with a point is", Ok(r) && Called("save 2") == 1, r.dump() + Joined());
    for (int32_t v : { INT32_MAX, INT32_MIN }) {
        Forget();
        c.Ask("teleport_save_marker", { { "slot", v } });
        check("NUM.05 the widest that fit arrive as they are", Called("save " + std::to_string(v)) == 1, Joined());
    }
    for (const char* line : { "{\"id\":4294967303,\"cmd\":\"get_god_mode\"}\n", "{\"id\":15.5,\"cmd\":\"get_god_mode\"}\n", "{\"id\":1e300,\"cmd\":\"get_god_mode\"}\n" }) {
        c.Send(line);
        r = c.Reply(5000);
        check("NUM.06 a request whose id cannot be echoed is refused, under none", !Ok(r) && r.value("id", -1) == 0 && Err(r).find("id") != std::string::npos, r.dump());
    }
}

static void Throws() {
    blk("THROW: a command that throws costs its reply, not the connection");
    Serve();
    Client c;
    g_throwText = "out of luck";
    json r = c.Ask("teleport_clear_marker", { { "slot", 1 } });
    check("THROW.01 the reply says what went wrong", Err(r) == "Internal error: out of luck", r.dump());
    // What Windows says of an error in this PC's own language, in its ANSI code page: no UTF-8.
    g_throwText = "\xA6\x73\xA8\xFA\xB3\x51\xA9\xDA\xB5\xB4";
    r = c.Ask("teleport_clear_marker", { { "slot", 1 } });
    check("THROW.02 a message that is no UTF-8 is still a reply", Err(r).rfind("Internal error: ", 0) == 0, r.dump());
    g_throwText.clear();
    g_throwOdd = true;
    r = c.gone ? json() : c.Ask("teleport_clear_marker", { { "slot", 1 } });
    check("THROW.03 what is no exception is a reply too", Err(r) == "Internal error (non-standard exception)", r.dump());
    g_throwOdd = false;
    r = c.gone ? json() : c.Ask("teleport_clear_marker", { { "slot", 1 } });
    check("THROW.04 the connection goes on", Ok(r) && Get(r, "/slot", 0) == 1, r.dump());
    c.Close();
    check("THROW.05 ...and is given back when its client leaves", waitFor([] { return !g_server->IsClientConnected(); }, 1000));
    Client d(9001);
    d.Ask("set_god_mode", { { "enable", true }, { "background", true } });
    ThrowAtLog("Received: {\"cmd\":\"get_mouse_cursor\"");
    d.Ask("get_mouse_cursor", json::object(), 1500);
    check("THROW.06 a throw outside any command ends that connection the way a goodbye does", d.gone
          && waitFor([] { return !g_server->IsClientConnected() && Called("god mode 0") == 1; }, 1000), Joined());
}

static void Connections() {
    blk("CONN: who is connected");
    Serve();
    check("CONN.01 a started server runs, with nobody there", g_server->IsRunning() && !g_server->IsClientConnected());
    check("CONN.02 a second start is a success that changes nothing", g_server->Start() && Logged("Already running") == 1);
    {
        Client a(4242), b(4243);
        json r = a.Ask("pipe_clients");
        check("CONN.03 every client is listed", g_server->IsClientConnected() && r["clients"].size() == 2, r.dump());
        check("CONN.04 with the limit", Get(r, "/cap_in_force", 0) == 6 && Get(r, "/build_cap", 0) == 6
              && Str(r, "/pipe") == "\\\\.\\pipe\\UE5DumpBfx_" + std::to_string(GetCurrentProcessId()), r.dump());
        const json me = r["clients"][0], other = r["clients"][1];
        check("CONN.05 the asker as itself, in its command", me.value("pid", 0u) == 4242 && me.value("self", false)
              && me.value("in_flight", false) && me.value("last_cmd", "") == "pipe_clients" && me.value("phase", "") == "Dispatching", me.dump());
        check("CONN.06 the other as idle, with no command yet", other.value("pid", 0u) == 4243 && !other.value("self", true)
              && !other.value("in_flight", true) && other.value("last_cmd", "x").empty() && other.value("last_cmd_age_ms", 0LL) == -1
              && other.value("phase", "") == "Reading", other.dump());
        b.Ask("get_god_mode", { { "background", true } });
        r = a.Ask("pipe_clients");
        check("CONN.07 one that marks its requests background is told apart", r["clients"][1].value("background", false)
              && !r["clients"][0].value("background", true) && r["clients"][1].value("last_cmd_age_ms", -1LL) >= 0, r.dump());
    }
    check("CONN.08 they leave the list when they leave", waitFor([] { return !g_server->IsClientConnected(); }, 1000));
    {
        Client own;
        const json r = own.Ask("pipe_clients");
        check("CONN.09 this process by its own name", Str(r, "/clients/0/exe") == Self()
              && Get(r, "/clients/0/pid", 0u) == GetCurrentProcessId(), r.dump());
        g_pidUnreadable = true;
        Client nameless;
        g_pidUnreadable = false;
        const json n = nameless.Ask("pipe_clients");
        check("CONN.10 a client Windows does not name is listed without one", Get(n, "/clients/1/pid", 9u) == 0
              && Str(n, "/clients/1/exe") == "?", n.dump());
    }

    Fresh();
    {
        // Made and left before the server listens on it.
        std::atomic<int> visits{0};
        OnCreated([&] {
            if (visits++) return;
            const HANDLE h = CreateFileW(Voll::OwnPipeName().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        });
        g_server->Start();
        Client c;
        check("CONN.11 a client that left before it was taken is no error", Ok(c.Ask("get_god_mode")) && Logged("ConnectNamedPipe failed") == 0);
        OnCreated(nullptr);
    }

    Fresh();
    ThrowAtLog("Waiting for client connection");
    g_server->Start();
    {
        // The throw first: a client that takes the instance made before it is hung up on with that instance.
        check("CONN.12 set up: it threw", waitFor([] { return Threw(); }, 3000));
        Client c(4244);
        check("CONN.12 a throw before a client came costs nobody the server", Ok(c.Ask("get_god_mode")));
        ThrowAtLog("Client connected (conns=2)");
        Client lost(4245, 500);
        lost.Read(1500);
        check("CONN.13 one while a client is taken in hangs up on that client", lost.gone && c.Ask("pipe_clients")["clients"].size() == 1);
        Client next(4246);
        check("CONN.14 ...and the next is served", Ok(next.Ask("get_god_mode")));
    }

    blk("FULL: every instance taken");
    Serve();
    std::vector<std::unique_ptr<Client>> all;
    for (int i = 0; i < 6; ++i) all.push_back(std::make_unique<Client>(static_cast<DWORD>(5000 + i)));
    for (auto& c : all) check("FULL.01 six clients are served at once", Ok(c->Ask("get_god_mode")));
    check("FULL.02 a full pipe is said once, with who holds it", waitFor([] { return Logged("pipe instances in use") == 1; }, 2500)
          && Logged("\"pid\":5005") == 1, std::to_string(Logged("pipe instances in use")));
    const HANDLE seventh = CreateFileW(Voll::OwnPipeName().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check("FULL.03 a seventh is told the pipe is busy", seventh == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PIPE_BUSY);
    if (seventh != INVALID_HANDLE_VALUE) CloseHandle(seventh);
    Sleep(1100);
    check("FULL.04 ...and it is not said again", Logged("pipe instances in use") == 1);
    all.front()->Close();
    Client late(6000);
    check("FULL.05 a freed place is taken by the next", Ok(late.Ask("get_god_mode")) && Logged("slot freed") == 1);
    all.clear();
    late.Close();

    // [PIPE-HOLDERS-PARTIAL-UNSAID] An instance this copy did not make: a second copy of the DLL in the game has it.
    Fresh();
    const HANDLE theirs = CreateNamedPipeW(Voll::OwnPipeName().c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE, 6, 512, 512, 0, nullptr);
    const HANDLE itsClient = CreateFileW(Voll::OwnPipeName().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check("FULL.06 set up: a client on another copy's instance", theirs != INVALID_HANDLE_VALUE && itsClient != INVALID_HANDLE_VALUE);
    g_server->Start();
    for (int i = 0; i < 5; ++i) all.push_back(std::make_unique<Client>(static_cast<DWORD>(7000 + i)));
    for (auto& c : all) check("FULL.07 the five left are served", Ok(c->Ask("get_god_mode")));
    check("FULL.08 the list of holders says one is not on it", waitFor([] { return Logged("pipe instances in use") == 1; }, 2500)
          && Logged("\"pid\":7004") == 1 && Logged(" more=1") == 1, std::to_string(Logged(" more=")));
    CloseHandle(itsClient);
    CloseHandle(theirs);
}

static void Leaves() {
    blk("LEAVE: a client that goes in the middle of a command");
    Serve();
    Gate slow, other;
    g_inGodRead = [&] { slow.Wait(); };
    g_inCursorRead = [&] { other.Wait(); };
    Client stays(7001), leaves(7002);
    stays.Send("{\"id\":1,\"cmd\":\"get_mouse_cursor\"}\n");
    leaves.Send("{\"id\":1,\"cmd\":\"get_god_mode\"}\n");
    check("LEAVE.01 both are at work", waitFor([&] { return slow.inside == 1 && other.inside == 1; }, 2000));
    Sleep(450);
    check("LEAVE.02 nobody is cut while both are there", !slow.cut && !other.cut);
    // A call Cheat Engine makes into the DLL: a thread no connection owns.
    std::atomic<bool> done{false}, ownerlessCut{false};
    std::thread ownerless([&] { while (!done) { if (Tot::Requested()) ownerlessCut = true; Sleep(1); } });
    leaves.Close();
    check("LEAVE.03 the command of the one that left is cut", waitFor([&] { return slow.cut.load(); }, 1500));
    check("LEAVE.04 ...and the other client's goes on", !other.cut && other.inside == 1);
    Sleep(450);
    done = true;
    ownerless.join();
    check("LEAVE.05 ...and so does a thread no client owns; the leaving is said once",
          !ownerlessCut && Logged("client gone mid-command") == 1);
    other.open = true;
    const json r = stays.Reply();
    check("LEAVE.06 its reply arrives whole", Ok(r) && Get(r, "/state", false), r.dump());
    g_inGodRead = nullptr;
    check("LEAVE.07 and its next command is not cut", Ok(stays.Ask("get_god_mode")));
}

static void Stops() {
    blk("STOP: from wherever the threads are");
    Serve();
    long long ms = StopIt(*g_server);
    check("STOP.01 with nobody there it is quick", ms >= 0 && ms < 1000, std::to_string(ms));
    check("STOP.02 and it is over", !g_server->IsRunning() && !g_server->IsClientConnected() && !g_server->HasStragglerConnections());
    const HANDLE after = CreateFileW(Voll::OwnPipeName().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check("STOP.03 the pipe is gone", after == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_NOT_FOUND);
    if (after != INVALID_HANDLE_VALUE) CloseHandle(after);
    g_server->Stop(true);
    check("STOP.04 a second stop does nothing", Logged("Stop entry") == 1);
    check("STOP.05 it starts again, and nothing is left of the stop", g_server->Start() && !Tot::ShutdownRequested());
    {
        Client c;
        check("STOP.06 ...and serves", Ok(c.Ask("get_god_mode")));
    }
    Serve();
    {
        Client a, b, c;
        a.Ask("get_god_mode");
        ms = StopIt(*g_server);
        check("STOP.07 clients waiting between commands do not hold it up", ms >= 0 && ms < 1500 && Logged("drain satisfied") == 1, std::to_string(ms));
        a.Read(500);
        check("STOP.08 they are hung up on", a.gone);
    }
    Serve();
    {
        Gate g;
        g_inGodRead = [&] { g.Wait(); };
        Client c;
        c.Send("{\"id\":1,\"cmd\":\"get_god_mode\"}\n");
        waitFor([&] { return g.inside == 1; }, 2000);
        ms = StopIt(*g_server);
        check("STOP.09 a command is asked to end", g.cut && ms >= 0 && ms < 1500, std::to_string(ms));
    }
    Serve();
    {
        // A client that stopped reading: its reply fills the pipe and the write waits.
        Client c;
        std::string many;
        for (int i = 0; i < 6000; ++i) many += "{\"id\":1,\"cmd\":\"fly_get_state\"}\n";
        std::thread feeder([&] { c.Send(many); });
        Sleep(400);
        ms = StopIt(*g_server);
        check("STOP.10 a client that does not read does not hold it up", ms >= 0 && ms < 1500, std::to_string(ms));
        feeder.join();
    }

    // The listener: a stop that comes while the server makes its next instance.
    int hung = 0;
    long long worst = 0;
    for (int i = 0; i < 40; ++i) {
        Serve();
        if (i % 2) { Client c; c.Ask("get_god_mode"); }
        ms = StopIt(*g_server, 1500);
        if (ms < 0) ++hung; else worst = (std::max)(worst, ms);
    }
    check("STOP.11 a stop right after a start, or after a client came, ends", hung == 0, std::to_string(hung) + " of 40 never ended");
    // [STOP-HANGS-IN-CANCEL-2026-12-23] The stop lands while the server is just going to wait, for a client and then for
    // a command: moved a microsecond at a time over the time that takes. One that hangs ends the round.
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    const auto spin = [&](int us) {
        LARGE_INTEGER from, now;
        QueryPerformanceCounter(&from);
        do QueryPerformanceCounter(&now); while ((now.QuadPart - from.QuadPart) * 1000000 / freq.QuadPart < us);
    };
    int at = -1;
    for (int i = 0; i < 1000 && at < 0; ++i) {
        std::atomic<bool> made{false};
        OnCreated([&] { made = true; });
        g_server->Start();
        while (!made) YieldProcessor();
        spin(i % 100);
        if (StopIt(*g_server, 1500) < 0) at = i;
        OnCreated(nullptr);
    }
    check("STOP.12 a stop as the server starts to wait for a client ends", at < 0, "hung in round " + std::to_string(at));
    at = -1;
    for (int i = 0; i < 300 && at < 0; ++i) {
        g_server->Start();
        Client c;
        c.Ask("get_god_mode");
        spin(i % 100);
        if (StopIt(*g_server, 1500) < 0) at = i;
    }
    check("STOP.13 a stop as a connection goes back to wait for a command ends", at < 0, "hung in round " + std::to_string(at));
    Fresh();
    {
        std::atomic<bool> made{false}, go{false};
        OnCreated([&] { made = true; waitFor([&] { return go.load(); }, 3000); });
        g_server->Start();
        waitFor([&] { return made.load(); }, 2000);
        std::thread letGo([&] { waitFor([] { return Logged("Stop entry") == 1; }, 2000); Sleep(100); go = true; });
        ms = StopIt(*g_server, 2500);
        letGo.join();
        check("STOP.12 one that comes between making an instance and listening on it ends", ms >= 0, std::to_string(ms));
        OnCreated(nullptr);
    }
    Fresh();
    {
        // Another copy of the DLL in this process serves the same name: a client is handed its instance, the older one.
        const HANDLE theirs = CreateNamedPipeW(Voll::OwnPipeName().c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
                                               PIPE_TYPE_BYTE | PIPE_WAIT, 6, 512, 512, 0, nullptr);
        OVERLAPPED ov{};
        ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        ConnectNamedPipe(theirs, &ov);
        g_server->Start();
        check("STOP.13 a name another copy serves is said", waitFor([] { return Logged("a second copy of UE5Dumper serves it") == 1; }, 2000));
        waitFor([] { return Logged("Waiting for client connection") == 1; }, 2000);
        ms = StopIt(*g_server, 2500);
        check("STOP.14 the stop ends beside that copy", ms >= 0, std::to_string(ms));
        CancelIoEx(theirs, &ov);
        DWORD n = 0;
        GetOverlappedResult(theirs, &ov, &n, TRUE);
        CloseHandle(theirs);
        CloseHandle(ov.hEvent);
    }

    blk("LEFT: a stop that gives up on a command, and the start after it");
    Serve();
    {
        Gate g;
        g.heed = false;
        g_inGodRead = [&] { g.Wait(); };
        Client c(7100);
        c.Send("{\"id\":1,\"cmd\":\"get_god_mode\"}\n");
        waitFor([&] { return g.inside == 1; }, 2000);
        std::atomic<int> refused{-1};
        std::thread early([&] {
            waitFor([] { return Logged("Stop cancels+wake done") == 1; }, 3000);
            refused = g_server->Start() ? 0 : 1;
        });
        ms = StopIt(*g_server, 8000);
        early.join();
        check("LEFT.01 the stop waits five seconds for it, then goes on", ms >= 4900 && ms < 6500, std::to_string(ms));
        check("LEFT.02 it says which command", Logged("straggler: INSIDE a command") == 1 && Logged("last cmd 'get_god_mode'") == 1);
        check("LEFT.03 a start meanwhile is refused", refused == 1);
        check("LEFT.04 the connection is known to be this copy's own", g_server->HasStragglerConnections());
        check("LEFT.05 the server starts again beside it", g_server->Start() && !g_server->HasStragglerConnections());
        g.heed = true;
        check("LEFT.09 the command is still asked to end", waitFor([&] { return g.cut.load(); }, 1500));
        g.open = true;
        waitFor([&] { return g.inside == 0; }, 1000);
        Sleep(50);
        g_inGodRead = nullptr;
        c.Reply();
        const json again = c.Ask("get_god_mode", json::object(), 1500);
        check("LEFT.06 the old connection ends with its command: the new server does not list it, so it does not serve it",
              !Ok(again) && c.gone, again.dump());
        Client fresh(7101);
        check("LEFT.07 a new one is served", Ok(fresh.Ask("get_god_mode")));
        ms = StopIt(*g_server);
        check("LEFT.08 and the next stop is quick", ms >= 0 && ms < 1500, std::to_string(ms));
    }

    blk("EXIT: at process exit nothing is waited for");
    {
        Serve();
        g_server->Stop(false);
        check("EXIT.01 it returns at once and says why", !g_server->IsRunning() && Logged("process exit") == 1 && Logged("Stop conn drain") == 0);
        Fern* gone = g_server.release();   // its threads end on their own; the object must outlive them
        const HANDLE h = CreateFileW(Voll::OwnPipeName().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        waitFor([] { return Logged("AcceptLoop exiting") >= 1; }, 2000);
        Sleep(300);
        (void)gone;
    }
}

struct HoldCase { const char* hold; const char* on; json onArgs; const char* off; json offArgs; const char* offCall; };
static std::vector<HoldCase> HoldCases() {
    return {
        { "god_mode", "set_god_mode", { { "enable", true } }, "set_god_mode", { { "enable", false } }, "god mode 0" },
        { "foreground_lock", "set_foreground_lock", { { "enable", true } }, "set_foreground_lock", { { "enable", false } }, "foreground 0" },
        { "gravity_direction", "set_gravity_direction", { { "x", 1.0 } }, "reset_gravity_direction", json::object(), "gravity reset" },
        { "fly", "fly_set", { { "enable", true } }, "fly_set", { { "enable", false } }, "fly 0" },
        { "debug_camera", "set_debug_camera", { { "enable", true } }, "set_debug_camera", { { "enable", false } }, "camera 0" },
        { "movement:walk_speed", "set_movement_multiplier", { { "knob", "walk_speed" }, { "multiplier", 2.0 } }, "reset_movement", { { "knob", "walk_speed" } }, "knob 0 reset" },
        { "movement:gravity", "set_movement_multiplier", { { "knob", "gravity" }, { "multiplier", 2.0 } }, "reset_movement", { { "knob", "gravity" } }, "knob 1 reset" },
        { "movement:jump", "set_movement_multiplier", { { "knob", "jump" }, { "multiplier", 2.0 } }, "reset_movement", { { "knob", "jump" } }, "knob 2 reset" },
        { "time:global", "set_time_dilation", { { "value", 0.5 } }, "reset_time_dilation", json::object(), "time 0 reset" },
        { "time:pawn", "set_time_dilation", { { "target", "pawn" }, { "value", 0.5 } }, "reset_time_dilation", { { "target", "pawn" } }, "time 1 reset" },
        { "force_field:Hero::Health", "force_field", { { "class_name", "Hero" }, { "field_name", "Health" }, { "kind", "numeric" }, { "value", 5.0 } },
          "reset_field", { { "class_name", "Hero" }, { "field_name", "Health" } }, "unforce Hero.Health" },
    };
}

static void Owners() {
    blk("OWN: what a client turned on is its own");
    for (const HoldCase& h : HoldCases()) {
        Serve();
        const std::string at = std::string(h.hold) + ": ";
        Client a(8001), b(8002), ai(8003);
        json none = HoldRow(a.Ask("get_holds"), h.hold);
        const bool job = std::string(h.hold).rfind("force_field:", 0) == 0;
        check("OWN.01 at first it is off and nobody's", job ? none.empty() : !none.value("active", true) && Str(none, "/holder/kind") == "none", at + none.dump());
        a.Ask(h.on, h.onArgs);
        json row = HoldRow(b.Ask("get_holds"), h.hold);
        check("OWN.02 whoever turned it on holds it", row.value("active", false) && Get(row, "/holder/pid", 0u) == 8001
              && Str(row, "/holder/kind") == "client" && !Get(row, "/holder/you", true), at + row.dump());
        json want = h.onArgs;
        want["if_free"] = true;
        const std::string before = Joined();
        json r = b.Ask(h.on, want);
        check("OWN.03 another that asks for it only if free is refused, and told who", Get(r, "/code", 0) == -20 && Str(r, "/hold") == h.hold
              && Get(r, "/holder/pid", 0u) == 8001 && Joined() == before, at + r.dump());
        r = a.Ask(h.on, want);
        check("OWN.04 its holder is not refused", Get(r, "/code", 0) != -20 && Ok(r), at + r.dump());
        want["background"] = true;
        b.Ask(h.off, h.offArgs);
        row = HoldRow(a.Ask("get_holds"), h.hold);
        check("OWN.05 once off it is nobody's, whoever turned it off", job ? row.empty() : !row.value("active", true)
              && Str(row, "/holder/kind") == "none", at + row.dump());
        r = ai.Ask(h.on, want);
        row = HoldRow(ai.Ask("get_holds"), h.hold);
        check("OWN.06 a free one is the asker's", Get(row, "/holder/pid", 0u) == 8003 && Get(row, "/holder/you", false)
              && Get(row, "/holder/background", false), at + row.dump());
        Forget();
        ai.Close();
        check("OWN.07 an AI's goes when it leaves", waitFor([&] { return Called(h.offCall) == 1; }, 2000), at + Joined());
        row = HoldRow(a.Ask("get_holds"), h.hold);
        check("OWN.08 ...and is free again", job ? row.empty() : !row.value("active", true), at + row.dump());
        a.Ask(h.on, h.onArgs);
        Forget();
        a.Close();
        waitFor([] { return Logged("Client disconnected") == 1; }, 2000);
        check("OWN.09 the user's own outlives the connection", Called(h.offCall) == 0 && HoldRow(b.Ask("get_holds"), h.hold).value("active", false), at + Joined());
    }

    for (const bool plainFirst : { true, false }) {   // [FIXED-ARRAY-REST-2026-12-23]
        Serve();
        Client a(8001), b(8002);
        json args = { { "class_name", "Gun" }, { "field_name", plainFirst ? "Ammo" : "Ammo[0]" }, { "kind", "numeric" }, { "value", 5.0 } };
        a.Ask("force_field", args);
        const json row = HoldRow(b.Ask("get_holds"), "force_field:Gun::Ammo");
        check("OWN.13 a hold on an array's first value is listed by the property's name", Get(row, "/holder/pid", 0u) == 8001, row.dump());
        args["field_name"] = plainFirst ? "Ammo[0]" : "Ammo";
        args["if_free"] = true;
        json r = b.Ask("force_field", args);
        check("OWN.14 ...and not free by its other one", Get(r, "/code", 0) == -20 && Get(r, "/holder/pid", 0u) == 8001, r.dump());
        for (const char* name : { "Ammo[0]", "Ammo" }) {
            args["field_name"] = name;
            r = a.Ask("force_field", args);
            check("OWN.16 ...and its holder's next set says all the first did", Get(r, "/truncated", false) && Get(r, "/templates_skipped", 0) == 4, r.dump());
        }
        args["field_name"] = "Ammo[1]";
        r = b.Ask("force_field", args);
        check("OWN.15 ...where the next value is", Ok(r) && Get(r, "/code", 0) != -20, r.dump());
    }

    for (const HoldCase& h : HoldCases()) {
        const std::string hold = h.hold, at = hold + ": ";
        const bool job = hold.rfind("force_field:", 0) == 0;
        if (!job && hold.rfind("movement:", 0) != 0 && hold.rfind("time:", 0) != 0 && hold != "gravity_direction") continue;
        Serve();
        Client a(8001), ai(8003);
        a.Ask(h.on, h.onArgs);
        json args = h.onArgs;
        args["background"] = true;
        g_rc = -4;
        ai.Ask(h.on, args);
        json row = HoldRow(a.Ask("get_holds"), h.hold);
        check("OWN.10 one that was refused changed nothing: the hold is still its holder's", Get(row, "/holder/pid", 0u) == 8001, at + row.dump());
        g_rc = -10;
        ai.Ask(h.on, args);
        row = HoldRow(a.Ask("get_holds"), h.hold);
        // A forced field nobody could write goes back to what it was; the others keep the new value and try again.
        check("OWN.11 ...and one whose first write failed is the asker's only where its value stays asked for",
              Get(row, "/holder/pid", 0u) == (job ? 8001u : 8003u), at + row.dump());
        g_rc = 0;
        Forget();
        ai.Close();
        waitFor([] { return Logged("Client disconnected") == 1; }, 2000);
        check("OWN.12 so the user's stays when the refused one leaves", Called(h.offCall) == (job ? 0 : 1), at + Joined());
    }

    // Fly refused with no pawn to fly, and an OFF of the camera that did not come through: both are still on.
    struct Refused { const char* hold; const char* cmd; int32_t code; bool on; bool taken; };
    for (const Refused& x : { Refused{ "fly", "fly_set", -3, true, false }, Refused{ "debug_camera", "set_debug_camera", -1, false, false },
                              // An ON that faulted may have turned it on all the same.
                              Refused{ "debug_camera", "set_debug_camera", -1, true, true } }) {
        const std::string at = std::string(x.hold) + (x.on ? " on: " : " off: ");
        Serve();
        Client a(8001), ai(8003);
        a.Ask(x.cmd, { { "enable", true } });
        g_rc = x.code;
        ai.Ask(x.cmd, { { "enable", x.on }, { "background", true } });
        const json row = HoldRow(a.Ask("get_holds"), x.hold);
        check("OWN.13 a refused change of what stays on leaves it its holder's", row.value("active", false) && Get(row, "/holder/pid", 0u) == (x.taken ? 8003u : 8001u), at + row.dump());
        g_rc = 0;
    }

    blk("LANE: one owner is a process, not a connection");
    Serve();
    {
        Client user(8001), one(8003), two(8003);
        one.Ask("set_god_mode", { { "enable", true }, { "background", true } });
        one.Ask("set_time_dilation", { { "value", 0.5 }, { "background", true } });
        one.Ask("seethrough_set", { { "enable", true }, { "background", true } });
        user.Ask("set_time_dilation", { { "value", 0.7 } });
        Forget();
        one.Close();
        waitFor([] { return Logged("Client disconnected") == 1; }, 2000);
        check("LANE.01 one of its two connections leaves: nothing goes", Called("god mode 0") == 0 && Called("see-through claim of 8003 stays") == 1, Joined());
        g_dropped = 2;
        Forget();
        two.Close();
        check("LANE.02 the last one leaves: what it still holds goes", waitFor([] { return Called("god mode 0") == 1; }, 2000)
              && Called("see-through claim of 8003 goes") == 1, Joined());
        waitFor([] { return Logged("Client disconnected") == 1; }, 2000);
        check("LANE.03 what the user took over since stays", Called("time 0 reset") == 0
              && Get(HoldRow(user.Ask("get_holds"), "time:global"), "/holder/pid", 0u) == 8001, Joined());
        check("LANE.04 its queued calls are dropped first", Called("drop invokes of 8003") == 1 && Joined().rfind("see-through", 0) == 0
              && Joined().find("drop invokes") < Joined().find("god mode 0") && Logged("2 queued invoke(s) of it dropped") == 1, Joined());
        user.Ask("seethrough_set", { { "enable", true } });
        Forget();
        user.Close();
        check("LANE.05 the user's See-through claim goes with the user, and its calls are left alone",
              waitFor([] { return Logged("Client disconnected") == 1; }, 2000) && Called("see-through claim of 8001 goes") == 1
              && Called("drop invokes of 8001") == 0, Joined());
    }
    Serve();
    {
        // Gone in the middle of a command: that connection's own cancel is up, and what it held must still be read.
        Gate g;
        g_inCursorRead = [&] { g.Wait(); };
        std::atomic<bool> read{false}, asked{false};
        Client ai(8003);
        ai.Ask("set_debug_camera", { { "enable", true }, { "background", true } });
        g_onCameraRead = [&] { read = true; if (Tot::Requested()) asked = true; };
        ai.Send("{\"id\":1,\"cmd\":\"get_mouse_cursor\"}\n");
        waitFor([&] { return g.inside == 1; }, 2000);
        ai.Close();
        check("LANE.06 a client that left in the middle of a command: its camera is read to the end, and turned off",
              waitFor([] { return Called("camera 0") == 1; }, 2500) && g.cut && read && !asked, Joined());
        waitFor([] { return Logged("Client disconnected") == 1; }, 2000);
        g_onCameraRead = nullptr;
    }
    Serve();
    {
        // The server stops with the client still there. The shutdown cuts scans short, and this read is no scan.
        std::atomic<bool> read{false}, asked{false};
        Client ai(8003);
        ai.Ask("set_debug_camera", { { "enable", true }, { "background", true } });
        g_onCameraRead = [&] { read = true; if (Tot::Requested()) asked = true; };
        Forget();
        g_server->Stop(true);
        check("LANE.07 a stop reads and turns off the camera of a background client too", Called("camera 0") == 1 && read && !asked
              && Tot::ShutdownRequested(), Joined());
        g_onCameraRead = nullptr;
    }
    Serve();
    {
        g_pidUnreadable = true;
        Client a, b;
        g_pidUnreadable = false;
        a.Ask("set_god_mode", { { "enable", true } });
        const json mine = HoldRow(a.Ask("get_holds"), "god_mode"), theirs = HoldRow(b.Ask("get_holds"), "god_mode");
        check("LANE.07 two clients Windows does not name are two owners", Get(mine, "/holder/you", false) && !Get(theirs, "/holder/you", true)
              && !theirs["holder"].contains("pid"), mine.dump() + theirs.dump());
    }

    blk("HOLD: a refused change, a request that names no hold, every job at once");
    Serve();
    {
        Client a(8001), b(8002);
        g_rc = -3;
        a.Ask("set_god_mode", { { "enable", true } });
        g_rc = 0;
        check("HOLD.01 a feature that refused is nobody's", Str(HoldRow(a.Ask("get_holds"), "god_mode"), "/holder/kind") == "none");
        a.Ask("fly_set", { { "enable", true } });
        json r = b.Ask("fly_set", { { "preset", 9 }, { "speed", 5.0 }, { "enable", false } });
        check("HOLD.02 a preset that is none changes nothing", Err(r).find("nothing was changed") != std::string::npos && Called("fly speed 5") == 0
              && Called("fly 0") == 0 && Get(HoldRow(b.Ask("get_holds"), "fly"), "/holder/pid", 0u) == 8001, r.dump());
        a.Ask("set_god_mode", { { "enable", true } });
        r = b.Ask("set_god_mode", { { "enable", "yes" } });
        check("HOLD.11 a request that throws takes nothing from its holder", !Ok(r)
              && Get(HoldRow(b.Ask("get_holds"), "god_mode"), "/holder/pid", 0u) == 8001, r.dump());
        r = b.Ask("set_foreground_lock", { { "enable", 1 } });
        check("HOLD.12 ...and makes nobody the holder of what is off", !Ok(r)
              && Str(HoldRow(b.Ask("get_holds"), "foreground_lock"), "/holder/kind") == "none", r.dump());
        for (const json& odd : { json{ { "count", 4 }, { "enable", "yes" } }, json{ { "count", "many" }, { "enable", true } } }) {
            Forget();
            r = b.Ask("seethrough_set", odd);
            check("HOLD.13 ...nor does one of See-through's change half of it", !Ok(r) && Called("pierce 4") == 0 && Joined().find("see-through 1") == std::string::npos, r.dump() + Joined());
        }
        {
            // On, and nobody's: the user turned it on in the game itself.
            Client ai(8003);
            g_camera = 1;
            r = ai.Ask("set_debug_camera", { { "enable", "yes" }, { "background", true } });
            json row = HoldRow(b.Ask("get_holds"), "debug_camera");
            check("HOLD.14 a request that throws does not take what is on and nobody's", !Ok(r) && row.value("active", false) && Str(row, "/holder/kind") != "client", row.dump());
            Forget();
            ai.Close();
            waitFor([] { return Logged("Client disconnected") == 1; }, 2000);
            check("HOLD.15 ...so it stays on when that client leaves", Called("camera 0") == 0, Joined());
            g_camera = 0;
        }
        g_flyPreset = 0;
        for (const json& odd : { json{ { "preset", 1 }, { "speed", "fast" } }, json{ { "preset", 1 }, { "noclip", 3 } }, json{ { "speed", 7 }, { "enable", "yes" } } }) {
            Forget();
            r = b.Ask("fly_set", odd);
            check("HOLD.10 a value of the wrong kind changes nothing either", !Ok(r) && Joined().empty()
                  && Get(HoldRow(b.Ask("get_holds"), "fly"), "/holder/pid", 0u) == 8001, odd.dump() + r.dump() + Joined());
        }
        for (const char* knob : { "", "Walk_Speed", "swim" }) {
            r = a.Ask("set_movement_multiplier", { { "knob", knob } });
            check("HOLD.03 a knob that is none is named", Err(r) == std::string("Unknown movement knob: ") + knob, r.dump());
            r = a.Ask("reset_movement", { { "knob", knob } });
            check("HOLD.04 ...by the reset too", Err(r) == std::string("Unknown movement knob: ") + knob, r.dump());
        }
        r = a.Ask("set_time_dilation", { { "target", "enemy" } });
        check("HOLD.05 a time target that is none is named", Err(r) == "Unknown time target: enemy", r.dump());
        r = a.Ask("reset_time_dilation", { { "target", "enemy" } });
        check("HOLD.06 ...by the reset too", Err(r) == "Unknown time target: enemy", r.dump());
        a.Ask("force_field", { { "class_name", "Hero" }, { "field_name", "A" }, { "on", true } });
        b.Ask("force_field", { { "class_name", "Hero" }, { "field_name", "B" }, { "on", true } });
        r = a.Ask("reset_all_fields", { { "if_free", true } });
        check("HOLD.07 all of them only if free: one is another's", Get(r, "/code", 0) == -20 && Str(r, "/hold") == "force_field:Hero::B"
              && Called("unforce all") == 0, r.dump());
        r = a.Ask("reset_all_fields");
        const json left = a.Ask("get_holds");
        check("HOLD.08 all of them", Ok(r) && Called("unforce all") == 1 && HoldRow(left, "force_field:Hero::A").empty(), left.dump());
        g_outstanding = { { 8002, 3 }, { 0, 5 }, { ~0ull, 1 } };
        r = a.Ask("get_holds");
        check("HOLD.09 each client's queued calls, and not the DLL's own", r["invokes"].size() == 2 && Get(r, "/invokes/0/outstanding", 0) == 3
              && Get(r, "/invokes/0/holder/pid", 0u) == 8002 && Str(r, "/invokes/1/holder/kind") == "ce", r["invokes"].dump());
    }
}

static void Camera() {
    blk("CAM: the debug camera, whose ON can be on its way");
    Serve();
    {
        Client a(8001), b(8002);
        g_cameraPendingBy = 8001;
        json r = b.Ask("set_debug_camera", { { "enable", true }, { "if_free", true } });
        check("CAM.01 an ON on its way counts as held", Get(r, "/code", 0) == -20 && Str(r, "/hold") == "debug_camera" && Called("camera 1") == 0, r.dump());
        json row = HoldRow(a.Ask("get_holds"), "debug_camera");
        check("CAM.02 ...and is listed so", row.value("pending", false) && !row.value("active", true), row.dump());
        g_rc = -5;
        a.Ask("set_debug_camera", { { "enable", true } });
        check("CAM.03 it is its sender's before it lands", Get(HoldRow(a.Ask("get_holds"), "debug_camera"), "/holder/pid", 0u) == 8001);
        b.Ask("set_debug_camera", { { "enable", true } });
        check("CAM.04 one that found it queued takes nothing", Get(HoldRow(a.Ask("get_holds"), "debug_camera"), "/holder/pid", 0u) == 8001);
        g_rc = 0;
        g_cameraPendingBy = 0;
        g_cameraJoinedBy = 8002;
        a.Ask("set_debug_camera", { { "enable", true } });
        check("CAM.05 a client that joined the ON was told it is its own: it is", Get(HoldRow(a.Ask("get_holds"), "debug_camera"), "/holder/pid", 0u) == 8002);
        g_rc = Stark::kInvokeHeldByOther;
        g_blocker = 8002;
        r = a.Ask("set_debug_camera", { { "enable", false } });
        check("CAM.06 the queue's own refusal names who is in it", Get(r, "/state", 0) == -25 && Get(r, "/code", 0) == -20
              && Str(r, "/hold") == "invoke_queue" && Get(r, "/holder/pid", 0u) == 8002, r.dump());
        g_rc = Stark::kInvokeNeedsGameThread;
        r = a.Ask("set_debug_camera", { { "enable", false } });
        check("CAM.07 no game thread is its own code", Get(r, "/code", 0) == -27 && !Has(r, "hold"), r.dump());
        g_rc = 0;
        g_camera = -1;
        r = a.Ask("get_debug_camera_state");
        check("CAM.08 a camera that cannot be read says so", Get(r, "/state", 0) == -1 && !Has(r, "code"), r.dump());
    }

    // An AI leaves while the game thread stalls: its OFF is queued, and must be sent again once that one ran.
    auto owe = [](Client& ai) {
        ai.Ask("set_debug_camera", { { "enable", true }, { "background", true } });
        g_cameraOffAnswer = Stark::kInvokeTimedOutStillQueued;
        g_cameraOutstanding = true;
        g_sinceFire = 9000;
        Forget();
        ai.Close();
        return waitFor([] { return Logged("Client disconnected") == 1; }, 2000) && Called("camera 0") == 1;
    };
    blk("OWED: a release the stalled game thread could not run");
    Serve();
    {
        Client user(8001), ai(8003);
        check("OWED.01 the OFF is queued, and the release stays owed", owe(ai)
              && HoldRow(user.Ask("get_holds"), "debug_camera").value("release_owed", false), Joined());
        Sleep(450);
        check("OWED.02 while the queued one has not run, none is sent", Called("camera 0 as a worker") == 0);
        g_cameraOutstanding = false;
        Sleep(450);
        check("OWED.03 nor while the game thread stands", Called("camera 0 as a worker") == 0);
        g_cameraOffAnswer = 0;
        g_sinceFire = 10;
        g_hookActive = false;
        check("OWED.04 then it is sent, through a hook it brings back, never as a direct call",
              waitFor([] { return Called("camera 0 as a worker") == 1; }, 1500) && Called("ensure hook") == 1, Joined());
        Sleep(450);
        check("OWED.05 once", Called("camera 0 as a worker") == 1 && !Has(HoldRow(user.Ask("get_holds"), "debug_camera"), "release_owed")
              && Logged("release is done") == 1);
    }
    struct End { const char* what; std::function<void(Client&)> then; const char* said; int sent; };
    const End ends[] = {
        { "the queued one turned it off itself", [](Client&) { g_camera = 0; }, "release is done", 0 },
        { "the user took the camera", [](Client& u) { g_rc = 0; u.Ask("set_debug_camera", { { "enable", true } }); }, "held by another client or CE", 0 },
        { "an ON is on its way", [](Client&) { g_cameraPendingBy = 8001; }, "an ON is on its way", 0 },
        { "the camera cannot be read", [](Client&) { g_camera = -1; }, "cannot be read", 0 },
        { "the second OFF is refused", [](Client&) { g_cameraOffAnswer = -4; }, "answered -4", 1 },
        { "the hook does not come back", [](Client&) { g_hookActive = false; g_hookInstalls = false; }, "no game-thread hook", 0 },
    };
    for (const End& e : ends) {
        Serve();
        Client user(8001), ai(8003);
        owe(ai);
        g_cameraOffAnswer = 0;
        e.then(user);
        g_cameraOutstanding = false;
        g_sinceFire = 10;
        const bool said = waitFor([&] { return Logged(e.said) == 1; }, 1500);
        Sleep(250);
        check("OWED.06 each other end of it", said && static_cast<int>(Called("camera 0 as a worker")) == e.sent
              && !Has(HoldRow(user.Ask("get_holds"), "debug_camera"), "release_owed"), std::string(e.what) + ": " + Joined());
        g_cameraPendingBy = 0;
    }
    Serve();
    {
        Client user(8001), ai(8003);
        owe(ai);
        g_cameraOutstanding = false;
        g_sinceFire = 10;
        check("OWED.07 a second OFF that is queued again stays owed", waitFor([] { return Called("camera 0 as a worker") >= 2; }, 2000)
              && HoldRow(user.Ask("get_holds"), "debug_camera").value("release_owed", false));
        g_cameraOutstanding = true;
        StopIt(*g_server);
        check("OWED.08 a stop drops it, and says so", Logged("release is dropped at stop") == 1);
        Forget();
        g_server->Start();
        g_cameraOutstanding = false;
        g_cameraOffAnswer = 0;
        Sleep(500);
        check("OWED.09 the next start does not turn off a camera that is the user's by now", Called("camera 0 as a worker") == 0);
    }
}

static void Watches() {
    blk("WATCH: a piece of memory, read on a thread of its own");
    Serve();
    static volatile uint32_t value = 0x11223344;
    const std::string at = Renge::AddrToStr(reinterpret_cast<uintptr_t>(&value));
    Client a(8001), b(8002);
    json r = a.Ask("watch", { { "addr", at }, { "size", 4 }, { "interval_ms", 1 } });
    check("WATCH.01 it starts, no faster than the floor", Ok(r) && Get(r, "/interval_ms", 0) == 50, r.dump());
    Sleep(180);
    a.events.clear();
    a.Ask("get_god_mode");
    check("WATCH.02 its samples come with the next reply", a.events.size() == 1 && Str(a.events[0], "/bytes") == "44332211"
          && Str(a.events[0], "/addr") == at && Get(a.events[0], "/samples", 0) >= 2
          && Str(a.events[0], "/event") == "watch", a.events.empty() ? "none" : a.events[0].dump());
    b.Ask("get_god_mode");
    check("WATCH.03 only to the client that asked", b.events.empty());
    value = 0x55667788;
    Sleep(120);
    a.events.clear();
    a.Ask("get_god_mode");
    check("WATCH.04 the latest reading", !a.events.empty() && Str(a.events.back(), "/bytes") == "88776655");
    r = b.Ask("unwatch", { { "addr", at } });
    check("WATCH.05 another client's watch cannot be stopped", Ok(r) && !Get(r, "/stopped", true), r.dump());
    a.Ask("watch", { { "addr", at }, { "size", 2 }, { "interval_ms", 60 } });
    Sleep(150);
    a.events.clear();
    a.Ask("get_god_mode");
    check("WATCH.06 asked again, it is replaced, not doubled", a.events.size() == 1 && Str(a.events[0], "/bytes") == "8877");
    r = a.Ask("unwatch", { { "addr", at } });
    a.events.clear();
    Sleep(120);
    const json after = a.Ask("unwatch", { { "addr", at } });
    check("WATCH.07 stopped, it is quiet, and stopping again finds none", Get(r, "/stopped", false) && a.events.empty() && !Get(after, "/stopped", true));
    check("WATCH.08 an address is needed", Err(a.Ask("watch")) == "Missing addr" && Err(a.Ask("unwatch")) == "Missing addr");
    for (int size : { 0, -1, 65537 })
        check("WATCH.09 a size it cannot read is refused", Err(a.Ask("watch", { { "addr", at }, { "size", size } })).rfind("Invalid size", 0) == 0);
    r = a.Ask("watch", { { "addr", "0x[ply_base]" } });
    check("WATCH.10 what is no address is refused, not watched as 0", Err(r).rfind("Invalid addr", 0) == 0, r.dump());
    r = a.Ask("watch", { { "addr", "0x10" } });
    check("WATCH.11 memory that cannot be read is refused, not watched in silence", Err(r).find("cannot be read") != std::string::npos, r.dump());
    r = a.Ask("unwatch", { { "addr", "nonsense" } });
    check("WATCH.12 the stop wants an address too", Err(r).rfind("Invalid addr", 0) == 0, r.dump());

    static uint8_t many[128];
    auto fill = [&](Client& c, int from) {
        int ok = 0;
        for (int i = 0; i < 40; ++i)
            ok += Ok(c.Ask("watch", { { "addr", Renge::AddrToStr(reinterpret_cast<uintptr_t>(many + from + i)) }, { "size", 1 }, { "interval_ms", 5000 } }));
        return ok;
    };
    check("WATCH.13 a client has at most 32", fill(a, 0) == 32);
    check("WATCH.14 the game at most 64", fill(b, 0) == 32);
    Client c(8003);
    r = c.Ask("watch", { { "addr", at } });
    check("WATCH.15 ...and says so", Err(r).find("in this game (at most 64)") != std::string::npos, r.dump());
    r = a.Ask("watch", { { "addr", Renge::AddrToStr(reinterpret_cast<uintptr_t>(many)) }, { "size", 2 } });
    check("WATCH.16 one it has can still be replaced", Ok(r), r.dump());
    a.Close();
    waitFor([] { return Logged("Client disconnected") == 1; }, 2000);
    check("WATCH.17 a client's go when it leaves", Ok(c.Ask("watch", { { "addr", at } })));
    const long long ms = StopIt(*g_server);
    check("WATCH.18 a stop does not wait their interval out", ms >= 0 && ms < 1500, std::to_string(ms));
}

static void Scans() {
    blk("SCAN: the engine scan, once at a time");
    Serve();
    {
        Client a(8001), b(8002);
        Gate g;
        g_onScan = [&] { ScanProgress::phase = 3; g.Wait(); };
        json r = a.Ask("scan_status");
        check("SCAN.01 before any there is nothing", !Get(r, "/running", true) && !Has(r, "scanned") && Get(r, "/phase", -1) == 0, r.dump());
        r = a.Ask("trigger_scan");
        check("SCAN.02 it starts", Get(r, "/started", false) && !Has(r, "in_progress"), r.dump());
        waitFor([&] { return g.inside == 1; }, 2000);
        r = b.Ask("trigger_scan");
        check("SCAN.03 another client's ask joins it", !Get(r, "/started", true) && Get(r, "/in_progress", false), r.dump());
        r = b.Ask("rescan");
        check("SCAN.04 an Extra Scan waits for it", Err(r) == "A scan is still running -- wait for it to finish", r.dump());
        r = b.Ask("scan_status");
        check("SCAN.05 it is seen running", Get(r, "/running", false) && Get(r, "/phase", 0) == 3 && !Has(r, "scanned") && !Get(r, "/applying", true), r.dump());
        a.Close();
        Sleep(300);
        check("SCAN.06 it goes on when the client that asked leaves", !g.cut && g.inside == 1);
        g_cachedGObjects = 0xABC0;
        g.open = true;
        waitFor([&] { return !Get(b.Ask("scan_status"), "/running", true); }, 2000);
        r = b.Ask("scan_status");
        check("SCAN.07 finished, everyone reads what it found", Get(r, "/scanned", false) && Str(r, "/gobjects") == "0xABC0" && Get(r, "/phase", 0) == 7, r.dump().substr(0, 300));
        g_scanOk = false;
        g_onScan = nullptr;
        b.Ask("trigger_scan");
        waitFor([&] { return !Get(b.Ask("scan_status"), "/running", true); }, 2000);
        check("SCAN.08 one that did not finish is not 'scanned'", !Has(b.Ask("scan_status"), "scanned"));
        g_onScan = [] { throw std::runtime_error("scan"); };
        b.Ask("trigger_scan");
        check("SCAN.09 one that throws is over", waitFor([&] { return !Get(b.Ask("scan_status"), "/running", true); }, 2000)
              && !Has(b.Ask("scan_status"), "scanned"));
        g_initInProgress = true;
        r = b.Ask("scan_status");
        const json busy = b.Ask("rescan");
        g_initInProgress = false;
        check("SCAN.10 pointers being settled outside a scan are said", Get(r, "/applying", false) && Err(busy).rfind("A scan is still", 0) == 0, r.dump());
        Gate cutMe;
        g_onScan = [&] { cutMe.Wait(); };
        b.Ask("trigger_scan");
        waitFor([&] { return cutMe.inside == 1; }, 2000);
        const long long ms = StopIt(*g_server);
        check("SCAN.11 a stop ends it", cutMe.cut && ms >= 0 && ms < 1500, std::to_string(ms));
    }

    auto rescanned = [](Client& c) { return waitFor([&] { return !Get(c.Ask("rescan_status"), "/running", true); }, 3000); };
    blk("RESCAN: the pointers a scan did not find");
    Serve();
    {
        Client a(8001);
        json r = a.Ask("rescan_status");
        check("RESCAN.01 before any there is nothing", Get(r, "/phase", -1) == 0 && !Has(r, "found_gobjects"), r.dump());
        r = a.Ask("apply_rescan");
        check("RESCAN.02 and nothing to apply", Ok(r) && !Get(r, "/applied", true) && Str(r, "/gobjects_outcome") == "not_sought"
              && Called("fence up") == 1 && Called("fence down") == 1, r.dump());
        Gate g;
        g_inSweep = [&] { g.Wait(); };
        g_sweepGObjects = 0xDD00;
        g_cachedGNames = 0x99;
        r = a.Ask("rescan");
        check("RESCAN.03 no GObjects: that is what it seeks", Get(r, "/started", false) && Get(r, "/scanning_gobjects", false)
              && !Get(r, "/scanning_gworld", true) && !Get(r, "/replacing", true) && Called("init released") == 1, r.dump());
        waitFor([&] { return g.inside == 1; }, 2000);
        r = a.Ask("rescan");
        check("RESCAN.04 asked again it joins", Get(r, "/in_progress", false) && !Get(r, "/started", true), r.dump());
        r = a.Ask("rescan_status");
        check("RESCAN.05 it is seen at work", Get(r, "/running", false) && Get(r, "/phase", 0) == 1 && Str(r, "/status_text").find("GObjects") != std::string::npos
              && !Has(r, "found_gobjects"), r.dump());
        check("RESCAN.06 nothing is applied from one at work", Err(a.Ask("apply_rescan")) == "Rescan still running");
        g.open = true;
        rescanned(a);
        r = a.Ask("rescan_status");
        check("RESCAN.07 what it found", Get(r, "/phase", 0) == 3 && Get(r, "/found_gobjects", false) && !Get(r, "/found_gworld", true)
              && Str(r, "/gobjects_addr") == "0xDD00" && Str(r, "/gobjects_method") == "data_heuristic" && !Get(r, "/cancelled", true)
              && Get(r, "/gobjects_candidates", 0) == 1 && Str(r, "/gworld_method") == "not_found", r.dump());
        g_gengine = 0xEE00;
        g_climb = { 427, true, false };
        r = a.Ask("apply_rescan");
        check("RESCAN.08 applied: published, the offsets probed, the version climbed, GEngine looked for",
              Get(r, "/applied", false) && Str(r, "/gobjects") == "0xDD00" && Str(r, "/gobjects_outcome") == "filled" && Called("validate 504") == 1
              && Called("climb 504 0 apply_rescan") == 1 && g_cachedUEVersion == 427 && g_cachedIsLowConfidence && g_cachedGEngine == 0xEE00, r.dump() + Joined());
        a.Ask("apply_rescan");
        check("RESCAN.09 the offsets are probed once", Called("validate 427") == 0);
        g_cachedVersionTooOld = true;
        check("RESCAN.10 an engine that is too old is refused by both", Err(a.Ask("rescan")).rfind("Unsupported engine", 0) == 0
              && Err(a.Ask("apply_rescan")).rfind("Unsupported engine", 0) == 0);
        g_cachedVersionTooOld = false;
        g_initHeld = true;
        check("RESCAN.11 not while another command settles the state", Err(a.Ask("rescan")).find("being settled") != std::string::npos);
        g_initHeld = false;
    }
    Serve();
    {
        Client a(8001);
        g_cachedGObjects = 0xBAD0;
        g_cachedGNames = 0x99;
        g_sweepMany = { 0xC1, 0xC2, 0xC3 };
        json r = a.Ask("rescan");
        check("RESCAN.12 a GObjects that reads no objects is to be replaced", Get(r, "/replacing", false), r.dump());
        rescanned(a);
        r = a.Ask("rescan_status");
        check("RESCAN.13 its candidates are counted", Get(r, "/gobjects_candidates", 0) == 3 && Get(r, "/replacing", false)
              && Called("sweep past BAD0 max " + std::to_string(Genau::kRescanMaxCandidates)) == 1, r.dump() + Joined());
        g_replace.outcome = Genau::ReplaceOutcome::Replaced;
        g_replace.scored = 2;
        r = a.Ask("apply_rescan");
        check("RESCAN.14 one is chosen, GWorld checked and the hint cache told", Get(r, "/applied", false) && Str(r, "/gobjects_outcome") == "replaced"
              && Get(r, "/gobjects_candidates_scored", 0) == 2 && Get(r, "/gworld_recovered", false) && Called("replace BAD0 with 3") == 1
              && Called("gworld check apply_rescan") == 1 && Called("hint cache data_heuristic") == 1 && Called("validate 504") == 0, r.dump() + Joined());
        g_cachedGObjects = 0xBAD0;
        r = a.Ask("apply_rescan");
        check("RESCAN.15 the same candidates are not tried twice", Str(r, "/gobjects_outcome") == "already_applied" && Called("replace BAD0 with 3") == 1, r.dump());
        a.Ask("rescan");
        rescanned(a);
        g_replace.outcome = Genau::ReplaceOutcome::NoneQualified;
        Forget();
        r = a.Ask("apply_rescan");
        check("RESCAN.16 none that fits: nothing changes", !Get(r, "/applied", true) && Str(r, "/gobjects_outcome") == "none_qualified"
              && !Get(r, "/gworld_recovered", true) && Called("gworld check apply_rescan") == 0 && Called("hint cache data_heuristic") == 0, r.dump());
        g_inSweep = [] { throw std::runtime_error("sweep"); };
        a.Ask("rescan");
        rescanned(a);
        r = a.Ask("rescan_status");
        check("RESCAN.17 one that throws is over, and does not say it looked everywhere", Get(r, "/phase", 0) == 3 && Get(r, "/cancelled", false)
              && Str(r, "/status_text").rfind("Scanning", 0) != 0, r.dump());
        Gate g;
        g_inSweep = [&] { g.Wait(); };
        a.Ask("rescan");
        waitFor([&] { return g.inside == 1; }, 2000);
        const long long ms = StopIt(*g_server);
        check("RESCAN.18 a stop ends it", g.cut && ms >= 0 && ms < 1500 && Logged("finished (foundGObj=0xC1") == 1, std::to_string(ms));
    }
    Serve();
    {
        Client a(8001);
        g_cachedGNames = 0x99;
        g_gengine = 0;
        g_sweepMany.clear();
        g_sweepGObjects = 0xDD00;
        g_inSweep = {};
        a.Ask("rescan");
        rescanned(a);
        DynOff::bUFunctionFuncDetected.store(true);
        DynOff::bUEnumNamesFailed.store(true);
        json r = a.Ask("apply_rescan");
        check("RESCAN.19 GObjects alone is something applied, and what was not found without it is looked for again", Get(r, "/applied", false) && Str(r, "/gobjects_outcome") == "filled"
              && g_cachedGEngine == 0 && !DynOff::bUFunctionFuncDetected.load() && !DynOff::bUEnumNamesFailed.load(), r.dump());
        g_cachedGObjects = 0xBAD0;
        g_sweepMany = { 0xC1 };
        a.Ask("rescan");
        rescanned(a);
        g_replace.outcome = Genau::ReplaceOutcome::ReinitInPlace;
        Forget();
        r = a.Ask("apply_rescan");
        check("RESCAN.20 the same GObjects read again in place is applied too, and the hint cache keeps its own", Get(r, "/applied", false) && Str(r, "/gobjects_outcome") == "reinit_in_place"
              && Get(r, "/gworld_recovered", false) && Called("gworld check apply_rescan") == 1 && Called("hint cache data_heuristic") == 0, r.dump() + Joined());
        g_replace.outcome = Genau::ReplaceOutcome::NoneQualified;
    }
}

static void Version() {
    blk("VERSION: the user's word on the engine's version");
    Serve();
    Client a(8001);
    json r = a.Ask("init");
    check("VERSION.01 what is known", Get(r, "/ue_version", 0) == 504 && Get(r, "/version_detected", false) && !Get(r, "/is_user_override", true)
          && Get(r, "/build_number", -1) == BuildStamp::BuildNumber() && Str(r, "/build_git") == BuildStamp::GitShort()
          && Str(r, "/publisher_thumbprint").empty(), r.dump());
    g_cachedIsLowConfidence = true;
    r = a.Ask("init");
    g_cachedIsLowConfidence = false;
    check("VERSION.16 a version the scan is not sure of says so, and the build is named whole", Get(r, "/is_low_confidence", false)
          && !Get(a.Ask("init"), "/is_low_confidence", true) && Str(r, "/build_hash") == BuildStamp::GitHash()
          && Str(r, "/build_time") == BuildStamp::Timestamp() && Str(r, "/build_info") == BuildStamp::VersionString(), r.dump());
    for (int v : { 1, 399, 410, 599, -5 })
        check("VERSION.02 a version that is none is refused", Err(a.Ask("set_ue_version_override", { { "version", v } })).rfind("version out of supported range", 0) == 0);
    g_initHeld = true;
    r = a.Ask("set_ue_version_override", { { "version", 502 } });
    g_initInProgress = true;
    const json scanning = a.Ask("set_ue_version_override", { { "version", 502 } });
    g_initInProgress = g_initHeld = false;
    check("VERSION.03 not while the state is being settled", Err(r).find("being settled") != std::string::npos
          && Err(scanning).rfind("A scan is still running", 0) == 0 && g_cachedUEVersion == 504, r.dump());
    DynOff::SOFTPTR_PATH = 0x18;
    DynOff::LAZYPTR_GUID = 0x0C;
    g_cachedIsLowConfidence = g_cachedPreLadderLowConfidence = g_cachedAutoPending = true;
    g_cachedVersionDetected = false;
    r = a.Ask("set_ue_version_override", { { "version", 502 } });
    check("VERSION.17 ...as a version known for certain", Get(r, "/version_detected", false) && !Get(r, "/auto_pending", true) && !g_cachedPreLadderLowConfidence,
          r.dump());
    check("VERSION.04 it is in force, saved, and what follows from the old one is measured again", Get(r, "/ue_version", 0) == 502
          && Get(r, "/is_user_override", false) && !Get(r, "/is_low_confidence", true) && Get(r, "/persisted", false) && !Has(r, "auto_restore")
          && Called("save override 00112233AABBCCDD 502 " + Self()) == 1 && DynOff::SOFTPTR_PATH == -1 && DynOff::LAZYPTR_GUID == -1
          && g_cachedPreLadderUEVersion == 502 && Called("init released") == 1, r.dump() + Joined());
    r = a.Ask("set_ue_version_override", { { "version", 503 }, { "persist", false } });
    check("VERSION.05 for this session only: nothing is saved", Get(r, "/ue_version", 0) == 503 && !Get(r, "/persisted", true) && Joined().find(" 503 ") == std::string::npos);
    g_saveOk = false;
    r = a.Ask("set_ue_version_override", { { "version", 501 } });
    g_saveOk = true;
    check("VERSION.06 a save the disk refused is not called saved", Get(r, "/ue_version", 0) == 501 && !Get(r, "/persisted", true), r.dump());
    r = a.Ask("set_ue_version_override", { { "version", 0 } });
    check("VERSION.07 Auto with no detection on record waits for the next launch", Str(r, "/auto_restore") == "no_detection" && Get(r, "/auto_pending", false)
          && Get(r, "/ue_version", 0) == 501 && Get(r, "/is_user_override", false), r.dump());
    r = a.Ask("get_pointers");
    check("VERSION.08 ...and every reading of the state says so", Get(r, "/auto_pending", false) && Get(r, "/is_user_override", false));
    g_hints.hasVersionHint = true;
    g_hints.ueVersion = 505;
    g_hints.versionDetected = true;
    g_hints.versionDetectRev = Genau::kVersionDetectLogicRev;
    r = a.Ask("set_ue_version_override", { { "version", 0 } });
    check("VERSION.09 with one it is back, climbed as a start climbs it", Str(r, "/auto_restore") == "restored" && Get(r, "/ue_version", 0) == 505
          && !Get(r, "/is_user_override", true) && !Get(r, "/auto_pending", true) && Called("climb 505 0 set_ue_version_override") == 1
          && g_cachedPreLadderUEVersion == 505, r.dump() + Joined());
    a.Ask("set_ue_version_override", { { "version", 502 } });
    g_hints.versionDetected = false;
    g_hints.lowConfidence = true;
    DynOff::SOFTPTR_PATH = 0x18;
    DynOff::LAZYPTR_GUID = 0x0C;
    r = a.Ask("set_ue_version_override", { { "version", 0 } });
    check("VERSION.18 ...as sure as it was then, and what followed from the override is measured again", Str(r, "/auto_restore") == "restored"
          && !Get(r, "/version_detected", true) && Get(r, "/is_low_confidence", false) && g_cachedPreLadderLowConfidence
          && DynOff::SOFTPTR_PATH == -1 && DynOff::LAZYPTR_GUID == -1, r.dump());
    a.Ask("set_ue_version_override", { { "version", 502 } });
    g_hints.versionDetected = true;
    g_hints.lowConfidence = false;
    r = a.Ask("set_ue_version_override", { { "version", 0 } });
    r = a.Ask("set_ue_version_override", { { "version", 0 } });
    check("VERSION.10 Auto without an override changes nothing", Str(r, "/auto_restore") == "not_overridden" && Get(r, "/ue_version", 0) == 505);
    // This game's UFunctions keep their counters where 4.18 and later keep them.
    const int flags = DynOff::FunctionFlagsPrimaryFor(427, DynOff::bCasePreservingName, DynOff::USTRUCT_PROPSSIZE, false, DynOff::bUseFProperty, DynOff::bPropsSizeLicensee);
    DynOff::UFUNCTION_TAIL_MEASURED.store(DynOff::FunctionTailBaseFor(427, flags, 0));
    r = a.Ask("set_ue_version_override", { { "version", 411 } });
    check("VERSION.11 a version this game's functions contradict is refused, and nothing is saved", Err(r).find("UE 4.11 does not fit this game") != std::string::npos
          && g_cachedUEVersion == 505 && Joined().find(" 411 ") == std::string::npos, r.dump());
    check("VERSION.12 one they fit is taken", Get(a.Ask("set_ue_version_override", { { "version", 427 } }), "/ue_version", 0) == 427);

    for (int ms : { 1, 99, 600001, -1 })
        check("VERSION.13 a wait for the game thread that is none is refused", Err(a.Ask("set_invoke_timeout", { { "timeout_ms", ms } })).rfind("timeout_ms out of", 0) == 0);
    r = a.Ask("set_invoke_timeout", { { "timeout_ms", 250 } });
    check("VERSION.14 one that is, is in force and saved", Get(r, "/invoke_timeout_ms", 0) == 250 && Get(r, "/persisted", false)
          && Called("save timeout 00112233AABBCCDD 250 " + Self()) == 1, r.dump());
    for (int ms : { 100, 600000 })
        check("VERSION.19 ...at either end of the range", Get(a.Ask("set_invoke_timeout", { { "timeout_ms", ms } }), "/invoke_timeout_ms", 0) == ms);
    r = a.Ask("set_invoke_timeout", { { "timeout_ms", 0 }, { "persist", false } });
    check("VERSION.15 0 is the default again", Get(r, "/invoke_timeout_ms", 0) == 5000 && !Get(r, "/persisted", true), r.dump());
}

static void State() {
    blk("STATE: the pointers, and the DLL's own health");
    Serve();
    Client a(8001);
    g_cachedGObjects = 0x1234;
    g_cachedGWorldAob = "48 8B";
    json r = a.Ask("get_pointers");
    check("STATE.01 the pointers and how they were found", Str(r, "/gobjects") == "0x1234" && Str(r, "/gobjects_method") == "aob" && Str(r, "/gworld_aob") == "48 8B"
          && Get(r, "/gworld_aob_pos", 0) == 3 && Get(r, "/gworld_aob_len", 0) == 7 && Str(r, "/gobjects_scan_addr") == "0xA1" && Str(r, "/gnames_scan_addr") == "0xA2"
          && Str(r, "/gworld_scan_addr") == "0xA3" && Str(r, "/gengine_scan_addr") == "0xA4" && Str(r, "/sparse_delegates_scan_addr") == "0xA5", r.dump());
    check("STATE.02 how hard each was looked for", Get(r, "/scan_stats/gobjects_tried", 0) == 11 && Get(r, "/scan_stats/gobjects_hit", 0) == 12
          && Get(r, "/scan_stats/gnames_tried", 0) == 13 && Get(r, "/scan_stats/gnames_hit", 0) == 14 && Get(r, "/scan_stats/gworld_tried", 0) == 15
          && Get(r, "/scan_stats/gworld_hit", 0) == 16 && Get(r, "/gobjects_adjustment", 0) == 1 && Get(r, "/gnames_adjustment", 0) == 2, r.dump());
    check("STATE.03 one never found is empty, not null", Str(r, "/gengine_aob").empty() && Str(r, "/gengine_method") == "not_found" && Str(r, "/gworld_export").empty()
          && Str(r, "/gobjects_pattern_id").empty(), r.dump());
    check("STATE.04 which process answers, and how the DLL came in", Get(r, "/pid", 0u) == GetCurrentProcessId() && Str(r, "/module_name") == Self()
          && Str(r, "/load_mode") == "unknown" && Str(r, "/pe_hash") == "00112233AABBCCDD" && Str(r, "/process_creation_time").size() >= 15, r.dump());
    g_hDllModule = GetModuleHandleW(nullptr);
    check("STATE.05 ...by its own file's name", Str(a.Ask("get_pointers"), "/load_mode") == "loaded:" + Self());
    g_hDllModule = nullptr;

    a.Ask("reset_diagnostics");
    a.Ask("fly_get_state");
    a.Ask("fly_get_state");
    r = a.Ask("get_diagnostics");
    json fly;
    for (const auto& c : r["commands"]) if (c.value("cmd", "") == "fly_get_state") fly = c;
    check("STATE.06 what each command cost", fly.value("count", 0) == 2 && fly.value("total_ms", -1.0) > 0 && fly.value("max_ms", -1.0) <= fly.value("total_ms", 0.0)
          && Get(r, "/total_dispatches", 0) >= 3 && Get(r, "/uptime_ms", -1) >= 0, r["commands"].dump());
    check("STATE.07 the process", Get(r, "/process/thread_count", 0) > 2 && Get(r, "/process/working_set_bytes", 0) > 1000000, r["process"].dump());
    check("STATE.08 the game thread", Str(r, "/game_thread/liveness") == "responsive" && Get(r, "/game_thread/hook_fire_count", 0) == 77
          && Get(r, "/game_thread/ms_since_last_fire", 0) == 10 && Get(r, "/game_thread/invoke_timeout_ms", 0) == 5000, r["game_thread"].dump());
    Sense::RecordDispatch("walk_class", 9000000, GetCurrentProcessId() + 4);   // another client's
    auto lists = [&](const json& args) {
        std::string s;
        for (const auto& c : a.Ask("get_diagnostics", args)["commands"]) if (c.value("cmd", "") != "get_diagnostics") s += c.value("cmd", "") + " ";
        return s;
    };
    const std::string own = lists({ { "own_commands", true } }), all = lists({ { "own_commands", false } });
    check("STATE.12 the commands of the asking process alone, when it asks for them", own.find("fly_get_state") != std::string::npos && own.find("walk_class") == std::string::npos, own);
    check("STATE.13 ...every client's otherwise", all.rfind("walk_class ", 0) == 0 && all.find("fly_get_state") != std::string::npos && lists(json::object()) == all, all);
    g_sinceFire = UINT64_MAX;
    Stark::g_live = Stark::GameThreadLiveness::Unknown;
    r = a.Ask("get_diagnostics", { { "limit", 1 } });
    check("STATE.09 a hook that never fired is -1, a number every reader takes", Get(r, "/game_thread/ms_since_last_fire", 0) == -1
          && Str(r, "/game_thread/liveness") == "unknown" && r["commands"].size() == 1, r["game_thread"].dump());
    Stark::g_live = Stark::GameThreadLiveness::Stalled;
    r = a.Ask("get_diagnostics", { { "limit", -5 } });
    check("STATE.10 a stall is said, and a limit below 1 is none", Str(r, "/game_thread/liveness") == "stalled" && r["commands"].size() > 1);
    Stark::g_live = Stark::GameThreadLiveness::Responsive;
    g_initInProgress = true;
    g_initRun = 41;
    a.Ask("get_pointers");
    a.Ask("get_object_count");
    g_initInProgress = false;
    check("STATE.11 what is read while the engine state is being settled is served, and noted", Logged("arrived during an init or rescan apply") >= 1);
}

static void Features() {
    blk("PLAY: each gameplay command's arguments and reply");
    Serve();
    Client a(8001);
    struct Row { const char* cmd; json args; const char* call; };
    const Row rows[] = {
        { "set_god_mode", { { "enable", true } }, "god mode 1" }, { "set_god_mode", json::object(), "god mode 0" },
        { "set_foreground_lock", { { "enable", true } }, "foreground 1" }, { "set_foreground_lock", json::object(), "foreground 0" },
        { "set_movement_multiplier", { { "knob", "walk_speed" }, { "multiplier", 2.5 } }, "knob 0 x2.5" },
        { "set_movement_multiplier", { { "knob", "gravity" } }, "knob 1 x1" }, { "set_movement_multiplier", { { "knob", "jump" }, { "multiplier", 3 } }, "knob 2 x3" },
        { "reset_movement", { { "knob", "jump" } }, "knob 2 reset" }, { "set_gravity_direction", { { "x", 1 }, { "y", 2 }, { "z", 3 } }, "gravity to 1 2 3" },
        { "reset_gravity_direction", json::object(), "gravity reset" },
        { "set_time_dilation", { { "value", 0.25 } }, "time 0 0.25" }, { "set_time_dilation", { { "target", "pawn" } }, "time 1 1" },
        { "reset_time_dilation", { { "target", "global" } }, "time 0 reset" }, { "reset_time_dilation", { { "target", "pawn" } }, "time 1 reset" },
        { "force_field", { { "class_name", "C" }, { "field_name", "F" }, { "on", true } }, "force C.F 0 1" },
        { "force_field", { { "class_name", "C" }, { "field_name", "F" }, { "value", 7 } }, "force C.F 0 0" },
        { "force_field", { { "class_name", "C" }, { "field_name", "F" }, { "kind", "numeric" }, { "value", 7 } }, "force C.F 2 7" },
        { "force_field", { { "class_name", "C" }, { "field_name", "F" }, { "kind", "object_null" } }, "force C.F 1 0" },
        { "reset_field", { { "class_name", "C" }, { "field_name", "F" } }, "unforce C.F" }, { "reset_all_fields", json::object(), "unforce all" },
        { "find_stealth_meter", json::object(), "stealth 8" }, { "find_stealth_meter", { { "max", 3 } }, "stealth 3" },
        { "teleport_save_marker", { { "slot", 2 } }, "save 2" }, { "teleport_save_marker", json::object(), "save -1" },
        { "teleport_recall_marker", { { "slot", 2 } }, "recall 2 0" }, { "teleport_recall_marker", { { "slot", 2 }, { "force", true } }, "recall 2 1" },
        { "teleport_recall_marker", { { "x", 1 }, { "y", 2 }, { "z", 3 } }, "go 1 2 3 0 0 0 rot 0 keep 0" },
        { "teleport_recall_marker", { { "x", 1 }, { "y", 2 }, { "z", 3 }, { "yaw", 5 }, { "roll", 6 }, { "keep_undo", true } }, "go 1 2 3 0 5 6 rot 1 keep 1" },
        { "teleport_recall_marker", { { "x", 1 }, { "y", 2 }, { "z", 3 }, { "pitch", 4 } }, "go 1 2 3 4 0 0 rot 1 keep 0" },
        { "teleport_recall_marker", { { "x", 1 }, { "y", 2 }, { "slot", 1 } }, "recall 1 0" },
        { "teleport_to_cursor", { { "zOffset", 12 }, { "channel", 2 }, { "fallbackCenter", false } }, "cursor 12 2 0" },
        { "teleport_clear_marker", { { "slot", 3 } }, "clear 3" }, { "teleport_recall_last", json::object(), "last" },
        { "teleport_relative", { { "distance", -50 } }, "step -50 1" }, { "teleport_relative", { { "distance", 9 }, { "horizontal", false } }, "step 9 0" },
        { "set_mouse_cursor", { { "show", false } }, "mouse 0" }, { "set_mouse_cursor", json::object(), "mouse 1" },
        { "fly_set", { { "speed", 900 } }, "fly speed 900" }, { "fly_set", { { "preset", 2 } }, "fly preset 2" },
        { "fly_set", { { "noclip", true } }, "fly noclip 1" }, { "fly_set", { { "enable", true } }, "fly 1" },
        { "seethrough_set", { { "count", 4 } }, "pierce 4" }, { "seethrough_set", { { "enable", true } }, "see-through 1 by 8001" },
        { "seethrough_set", { { "enable", false } }, "see-through 0 by 8001" },
    };
    for (const Row& row : rows) {
        Forget();
        const json r = a.Ask(row.cmd, row.args);
        check("PLAY.01 the arguments reach the feature", Ok(r) && Joined() == row.call, std::string(row.cmd) + row.args.dump() + " -> " + Joined() + " " + r.dump());
    }
    Forget();
    a.Ask("teleport_to_cursor");
    char call[64];
    snprintf(call, sizeof call, "cursor %g 0 1", Grimoire::TELEPORT_DEFAULT_ZOFFSET);
    check("PLAY.02 the cursor's own defaults", Called(call) == 1, Joined());

    // A feature's refusal is a code beside ok:true, and none is 0.
    for (const char* cmd : { "set_god_mode", "get_god_mode", "get_protect_state", "set_foreground_lock", "get_movement_params", "set_gravity_direction",
                             "set_time_dilation", "get_time_state", "teleport_get_pose", "get_trainer_offsets", "teleport_save_marker", "teleport_to_cursor",
                             "teleport_recall_last", "teleport_clear_marker", "teleport_get_pov", "teleport_relative", "set_mouse_cursor", "get_mouse_cursor",
                             "find_stealth_meter", "fly_get_state", "seethrough_get_state" }) {
        g_rc = -3;
        const json no = a.Ask(cmd);
        g_rc = 0;
        const json yes = a.Ask(cmd);
        check("PLAY.03 a refusal is its code", Ok(no) && Get(no, "/code", 0) == -3 && Get(yes, "/code", -9) == 0, std::string(cmd) + no.dump() + yes.dump());
        for (const char* key : { "x", "hitX", "camX", "chain", "landing_unknown" })
            if (strcmp(cmd, "set_gravity_direction") != 0)   // its reply is the knob as it is, active or not
                check("PLAY.04 a refusal carries no position", !Has(no, key), std::string(cmd) + no.dump());
    }

    SetOn("knob1", true);
    json r = a.Ask("get_movement_params");
    check("PLAY.05 the movement knobs, each its own", Get(r, "/knobs/walk_speed/current", 0) == 600 && Get(r, "/knobs/gravity/current", 0) == 601
          && Get(r, "/knobs/jump/base", 0) == 302 && Get(r, "/knobs/gravity/active", false) && !Get(r, "/knobs/jump/active", true)
          && Str(r, "/knobs/jump/owner_addr") == "0x1002" && Get(r, "/knobs/jump/field_offset", 0) == 0x22 && Str(r, "/knobs/jump/field_name") == "Knob2"
          && Get(r, "/has_cmc", false) && Str(r, "/cmc_addr") == "0xCC" && Get(r, "/gravity_direction/y", 0) == 2
          && Str(r, "/gravity_direction/field_name") == "GravityDirection", r.dump());
    r = a.Ask("set_movement_multiplier", { { "knob", "jump" }, { "multiplier", 2 } });
    check("PLAY.06 a knob set answers with that knob", Get(r, "/state", 0) == 1 && Get(r, "/current", 0) == 602 && Get(r, "/active", false) && Str(r, "/field_name") == "Knob2", r.dump());
    r = a.Ask("reset_movement", { { "knob", "gravity" } });
    check("PLAY.07 ...and a knob reset", Get(r, "/base", 0) == 301 && !Get(r, "/active", true) && Get(r, "/multiplier", 0) == 2, r.dump());
    r = a.Ask("set_gravity_direction", { { "x", 1 } });
    check("PLAY.08 the direction set", Get(r, "/state", 0) == 1 && Get(r, "/z", 0) == 3 && Get(r, "/active", false) && Str(r, "/owner_addr") == "0x1010", r.dump());
    r = a.Ask("reset_gravity_direction");
    check("PLAY.09 ...and reset", Get(r, "/code", -1) == 0 && !Get(r, "/active", true) && Get(r, "/x", 0) == 1, r.dump());
    SetOn("time0", false);
    SetOn("time1", true);
    r = a.Ask("get_time_state");
    check("PLAY.10 the two clocks", Get(r, "/dilation/global/current", 0.0) == 0.5 && Get(r, "/dilation/pawn/current", 0.0) == 1.5 && Get(r, "/dilation/pawn/active", false)
          && !Get(r, "/dilation/global/active", true) && Str(r, "/dilation/pawn/field_name") == "Dilation1" && Get(r, "/dilation/pawn/value", 0.0) == 0.25, r.dump());
    r = a.Ask("set_time_dilation", { { "target", "pawn" } });
    check("PLAY.11 one set answers with that one", Str(r, "/target") == "pawn" && Str(r, "/dilation/owner_addr") == "0x2001" && Get(r, "/state", 0) == 1, r.dump());
    r = a.Ask("reset_time_dilation", { { "target", "pawn" } });
    check("PLAY.12 ...and one reset", Str(r, "/target") == "pawn" && !Get(r, "/dilation/active", true) && Get(r, "/dilation/base", 0) == 1, r.dump());
    a.Ask("set_god_mode", { { "enable", true } });
    r = a.Ask("get_protect_state");
    check("PLAY.13 what is wanted and what is so", Get(r, "/want", 0) == 1 && Get(r, "/godmode", 9) == 0 && Get(r, "/resolvable", false), r.dump());
    check("PLAY.14 the lock's state", Get(a.Ask("set_foreground_lock", { { "enable", true } }), "/state", 0) == 1 && Get(a.Ask("get_foreground_lock"), "/state", 0) == 1);

    for (const char* missing : { "class_name", "field_name" }) {
        json args = { { "class_name", "C" }, { "field_name", "F" } };
        args.erase(missing);
        check("PLAY.15 a forced field needs both names", Err(a.Ask("force_field", args)).find("missing") != std::string::npos
              && Err(a.Ask("reset_field", args)).find("missing") != std::string::npos);
    }
    check("PLAY.16 and a kind there is", Err(a.Ask("force_field", { { "class_name", "C" }, { "field_name", "F" }, { "kind", "text" } })) == "force_field: unknown kind: text");
    r = a.Ask("force_field", { { "class_name", "C" }, { "field_name", "F" }, { "on", true } });
    check("PLAY.17 how many it holds, and what it passed over", Get(r, "/held", 0) == 3 && Get(r, "/resolved", false) && Get(r, "/truncated", false)
          && Get(r, "/templates_skipped", 0) == 4 && Get(r, "/code", -1) == 0, r.dump());
    a.Ask("reset_all_fields");
    g_heldCount = 0;
    r = a.Ask("force_field", { { "class_name", "C" }, { "field_name", "F" }, { "on", true } });
    check("PLAY.18 none yet: armed, unresolved", Get(r, "/held", 9) == 0 && !Get(r, "/resolved", true) && !Has(r, "truncated") && Get(r, "/templates_skipped", 0) == 4, r.dump());
    g_heldCount = 3;
    g_rc = -12;
    r = a.Ask("force_field", { { "class_name", "C" }, { "field_name", "F" }, { "on", true } });
    g_rc = 0;
    check("PLAY.19 a refusal holds none", Get(r, "/held", 9) == 0 && Get(r, "/code", 0) == -12 && !Get(r, "/resolved", true) && !Has(r, "templates_skipped"), r.dump());
    a.Ask("reset_all_fields");
    a.Ask("force_field", { { "class_name", "C" }, { "field_name", "F" }, { "kind", "numeric" }, { "value", 7 } });
    a.Ask("force_field", { { "class_name", "D" }, { "field_name", "G" }, { "kind", "object_null" } });
    r = a.Ask("get_forced_fields");
    check("PLAY.20 every field held", r["fields"].size() == 2 && Str(r, "/fields/0/kind") == "numeric" && Get(r, "/fields/0/value", 0) == 7 && Str(r, "/fields/1/kind") == "object_null"
          && Str(r, "/fields/1/class_name") == "D" && Str(r, "/fields/0/owner_addr") == "0x3000" && Get(r, "/fields/0/field_offset", 0) == 0x50
          && Get(r, "/fields/0/truncated", false) && Get(r, "/fields/0/held", 0) == 3, r.dump());
    r = a.Ask("find_stealth_meter");
    check("PLAY.21 the noise meter's candidates, and why the walk stopped", Str(r, "/candidates/0/field_name") == "Noise" && Str(r, "/candidates/0/owner_addr") == "0x52"
          && Str(r, "/candidates/0/class_addr") == "0x51" && Str(r, "/candidates/0/prop_type") == "FloatProperty" && Get(r, "/candidates/0/score", 0) == 8
          && Get(r, "/stops/deadline_hit", false) && !Get(r, "/stops/cancelled", true) && Get(r, "/stops/max_results", 0) == 9, r.dump());

    r = a.Ask("fly_set", { { "enable", true } });
    check("PLAY.22 fly answers with what is so", Get(r, "/state", 0) == 1 && Get(r, "/active", false) && Get(r, "/current_mode", 0) == 5 && Get(r, "/collision", 9) == 0
          && Str(r, "/cmc_addr") == "0xCC" && Get(r, "/mode_resolved", false), r.dump());
    r = a.Ask("fly_set", { { "speed", 5 } });
    check("PLAY.23 a setting alone leaves it on", Get(r, "/state", 0) == 1 && Get(r, "/speed", 0) == 5, r.dump());
    a.Ask("fly_set", { { "enable", false } });
    check("PLAY.24 ...or off", Get(a.Ask("fly_set", { { "speed", 6 } }), "/state", 9) == 0);
    g_rc = -5;
    check("PLAY.25 one it cannot is its code", Get(a.Ask("fly_set", { { "enable", true } }), "/state", 0) == -5);
    g_rc = 0;

    Client b(8002);
    a.Ask("seethrough_set", { { "enable", true } });
    b.Ask("seethrough_set", { { "enable", true } });
    r = a.Ask("seethrough_get_state");
    check("PLAY.26 See-through: what is hidden, and whose it is", Get(r, "/active", false) && Get(r, "/claims", 0) == 2 && Get(r, "/you", false) && !Get(r, "/ce_claimed", true)
          && Get(r, "/hidden_count", 0) == 2 && r["hidden_actors"].dump() == "[\"0x61\",\"0x62\"]" && Get(r, "/pierce_count", 0) == 3 && Get(r, "/hook_active", false)
          && Get(r, "/restore_pending", false) && !Get(r, "/restore_abandoned", true) && Get(r, "/has_target", false), r.dump());
    r = a.Ask("seethrough_set", { { "enable", false }, { "own_claim", true } });
    check("PLAY.27 a client's own OFF leaves the other's on", Str(r, "/released") == "still_held" && Get(r, "/state", 0) == 1 && !Get(r, "/you", true), r.dump());
    r = a.Ask("seethrough_set", { { "enable", false }, { "own_claim", true } });
    check("PLAY.28 asked again it holds none", Str(r, "/released") == "not_held", r.dump());
    r = b.Ask("seethrough_set", { { "enable", false }, { "own_claim", true } });
    check("PLAY.29 the last one's turns it off", Str(r, "/released") == "off" && Get(r, "/state", 9) == 0, r.dump());
    Forget();
    b.Ask("seethrough_set", { { "enable", true }, { "own_claim", true } });
    check("PLAY.30 own_claim on an ON is an ON", Called("see-through 1 by 8002") == 1, Joined());

    r = a.Ask("teleport_get_pose");
    check("PLAY.31 the pose", Get(r, "/x", 0) == 10 && Get(r, "/z", 0) == 12 && Get(r, "/pitch", 0) == 13 && Get(r, "/roll", 0) == 15 && Str(r, "/map") == "MapA"
          && Str(r, "/source") == "invoke" && !Has(r, "parent_relative") && Str(r, "/pawn_addr") == "0x71" && Get(r, "/vel_y", 0) == 2 && Get(r, "/acc_z", 0) == 6
          && Get(r, "/speed", 0) == 7, r.dump());
    check("PLAY.32 and where each part lives", Str(r, "/loc_owner_addr") == "0x72" && Get(r, "/loc_field_offset", 0) == 0x10 && Str(r, "/rot_owner_addr") == "0x73"
          && Get(r, "/rot_field_offset", 0) == 0x11 && Str(r, "/vel_owner_addr") == "0x74" && Get(r, "/vel_field_offset", 0) == 0x12 && Str(r, "/acc_owner_addr") == "0x75"
          && Get(r, "/acc_field_offset", 0) == 0x13 && Str(r, "/loc_field_name") == "RelativeLocation" && Str(r, "/rot_field_name") == "ControlRotation"
          && Str(r, "/vel_field_name") == "Velocity" && Str(r, "/acc_field_name") == "Acceleration", r.dump());
    g_parentRel = true; g_moves = false; g_resolved = false; g_hasPawn = false;
    r = a.Ask("teleport_get_pose");
    check("PLAY.33 a pose that is not the world's says so; what is not there is not sent", Get(r, "/parent_relative", false) && Str(r, "/source") == "raw"
          && !Get(r, "/has_movement", true) && !Has(r, "vel_x") && !Has(r, "loc_owner_addr") && !Has(r, "rot_owner_addr") && !Has(r, "vel_owner_addr"), r.dump());
    r = a.Ask("teleport_get_pov");
    check("PLAY.34 a view with no pawn", Get(r, "/camX", 0) == 20 && !Get(r, "/hasPawn", true) && !Has(r, "pawnX") && Str(r, "/source") == "invoke" && !Has(r, "cam_owner_addr"), r.dump());
    g_parentRel = false; g_moves = true; g_resolved = true; g_hasPawn = true;
    r = a.Ask("teleport_get_pov");
    check("PLAY.35 the view", Get(r, "/fov", 0) == 90 && Get(r, "/yaw", 0) == 24 && Get(r, "/pawnY", 0) == 31 && Str(r, "/source") == "raw" && Str(r, "/cam_owner_addr") == "0x81"
          && Get(r, "/cam_loc_field_offset", 0) == 0x21 && Get(r, "/cam_rot_field_offset", 0) == 0x22 && Get(r, "/cam_fov_field_offset", 0) == 0x23
          && Str(r, "/cam_fov_field_name") == "CameraCachePrivate.POV.FOV", r.dump());
    g_marker.Valid = true;
    g_marker.P = { 1, 2, 3, 4, 5, 6 };
    snprintf(g_marker.MapName, sizeof g_marker.MapName, "MapC");
    r = a.Ask("teleport_save_marker", { { "slot", 1 } });
    check("PLAY.36 a saved marker is read back, healthy or not", Get(r, "/y", 0) == 2 && Str(r, "/map") == "MapC" && Has(r, "parent_relative") && !Get(r, "/parent_relative", true), r.dump());
    g_marker.ParentRelative = true;
    r = a.Ask("teleport_get_markers");
    check("PLAY.37 every slot, then the last place", r["markers"].size() == Grimoire::TELEPORT_SLOTS + 1 && !Get(r, "/markers/0/valid", true) && Get(r, "/markers/1/valid", false)
          && Get(r, "/markers/1/roll", 0) == 6 && Get(r, "/markers/1/parent_relative", false) && r["markers"].back().value("slot", 0) == -1
          && r["markers"].back().value("valid", false) && r["markers"].back().value("map", "") == "MapC", r.dump());
    g_rc = Wirbel::TP_ERR_MAP_MISMATCH;
    r = a.Ask("teleport_recall_marker", { { "slot", 1 } });
    g_rc = 0;
    check("PLAY.38 a marker of another map: both maps", Get(r, "/code", 0) == -7 && Str(r, "/markerMap") == "MapC" && Str(r, "/map") == "MapB" && Get(r, "/tier", 0) == 2, r.dump());
    r = a.Ask("teleport_to_cursor");
    check("PLAY.39 where the cursor led", Get(r, "/hitX", 0) == 40 && Get(r, "/hitZ", 0) == 42 && Get(r, "/usedCenter", false) && Get(r, "/tier", 0) == 3, r.dump());
    r = a.Ask("teleport_relative", { { "distance", 1 } });
    check("PLAY.40 a step's landing", Get(r, "/x", 0) == 50 && Get(r, "/roll", 0) == 55 && !Has(r, "landing_unknown"), r.dump());
    g_landingKnown = false;
    r = a.Ask("teleport_relative", { { "distance", 1 } });
    g_landingKnown = true;
    check("PLAY.41 one that was not seen is not a place", Get(r, "/landing_unknown", false) && !Has(r, "x") && Get(r, "/tier", 0) == 2, r.dump());
    check("PLAY.42 the mouse", !Get(a.Ask("set_mouse_cursor", { { "show", false } }), "/state", true) && Get(a.Ask("get_mouse_cursor"), "/state", false));
    r = a.Ask("get_trainer_offsets");
    check("PLAY.43 what a table without the DLL needs", Str(r, "/chain/0/field") == "GameInstance" && Get(r, "/chain/0/offset", 0) == 0x1D8 && Get(r, "/chain/0/deref", false)
          && !Get(r, "/chain/1/deref", true) && r["chain"].size() == 2, r.dump());
    const char* offs[] = { "pawn_to_root", "root_to_relloc", "fvector_width", "pawn_to_cmc", "walk_speed_off", "gravity_off", "jump_off", "ctrl_rot_off", "ctrl_rot_size",
                           "pawn_to_controller", "move_mode_off", "velocity_off", "velocity_size" };
    for (int i = 0; i < 13; ++i) check("PLAY.44 each offset under its own name", r.value(offs[i], 0) == i + 1, offs[i]);
    check("PLAY.45 no world: no bits, and that is no error", r["god_bits"].is_array() && r["god_bits"].empty(), r["god_bits"].dump());
}

// ── a game: names, memory and reflection for the commands that read one ─────────────────────────────────────────────

static uint8_t g_names[512][0x60];
static uintptr_t g_nameChunk[512];
static uintptr_t g_nameChunks[2];
static std::map<std::string, int32_t> g_nameIdx;
static int32_t FName(const char* s) {
    auto it = g_nameIdx.find(s);
    if (it != g_nameIdx.end()) return it->second;
    const int32_t i = static_cast<int32_t>(g_nameIdx.size()) + 1;   // index 0 is None
    if (i >= 512 || strlen(s) + 1 > sizeof g_names[0] - 0x10) { printf("fixture: name table full\n"); exit(2); }
    memcpy(g_names[i] + 0x10, s, strlen(s) + 1);
    g_nameChunk[i] = reinterpret_cast<uintptr_t>(g_names[i]);
    g_nameIdx.emplace(s, i);
    return i;
}
static std::vector<std::unique_ptr<uint8_t[]>> g_arena;
// Zeros follow each block: a raw read of an object whose class gives no size covers 0x400 past its header, and what
// the heap holds there is another run's.
static constexpr size_t kAfterBlob = 0x480;
static uintptr_t Blob(size_t n = 0x200) {
    g_arena.emplace_back(new uint8_t[n + kAfterBlob]());
    return reinterpret_cast<uintptr_t>(g_arena.back().get());
}
static uint8_t* B(uintptr_t a) { return reinterpret_cast<uint8_t*>(a); }
static void PutP(uintptr_t at, int off, uintptr_t v) { memcpy(B(at) + off, &v, sizeof v); }
static void Put32(uintptr_t at, int off, int32_t v) { memcpy(B(at) + off, &v, sizeof v); }
static void Put16(uintptr_t at, int off, uint16_t v) { memcpy(B(at) + off, &v, sizeof v); }
static uintptr_t GetP(uintptr_t at, int off) { uintptr_t v = 0; memcpy(&v, B(at) + off, sizeof v); return v; }

static uintptr_t g_metaClass = 0, g_metaFunction = 0, g_metaPackage = 0, g_metaStruct = 0;
static void InitObj(uintptr_t o, uintptr_t cls, const char* name, uintptr_t outer = 0, uint32_t flags = 0) {
    PutP(o, Grimoire::OFF_UOBJECT_CLASS, cls);
    Put32(o, Grimoire::OFF_UOBJECT_NAME, FName(name));
    PutP(o, DynOff::UOBJECT_OUTER, outer);
    Put32(o, Grimoire::OFF_UOBJECT_FLAGS, static_cast<int32_t>(flags));
}
static uintptr_t Obj(uintptr_t cls, const char* name, uintptr_t outer = 0, uint32_t flags = 0) {
    const uintptr_t o = Blob();
    InitObj(o, cls, name, outer, flags);
    return o;
}
static std::map<std::string, uintptr_t> g_fieldClass;
static uintptr_t FieldClass(const char* type) {
    auto it = g_fieldClass.find(type);
    if (it != g_fieldClass.end()) return it->second;
    const uintptr_t fc = Blob(0x40);
    Put32(fc, DynOff::FFIELDCLASS_NAME, FName(type));
    g_fieldClass.emplace(type, fc);
    return fc;
}
struct Prop { const char* type; const char* name; int32_t off; int32_t size; uint64_t flags = 0; };
static std::map<std::string, uintptr_t> g_field;   // the last property built under each name
static uintptr_t Props(const std::vector<Prop>& list) {
    uintptr_t first = 0, prev = 0;
    for (const Prop& p : list) {
        const uintptr_t f = Blob();
        PutP(f, DynOff::FFIELD_CLASS, FieldClass(p.type));
        Put32(f, DynOff::FFIELD_NAME, FName(p.name));
        Put32(f, DynOff::FPROPERTY_OFFSET, p.off);
        Put32(f, DynOff::FPROPERTY_ELEMSIZE, p.size);
        Put32(f, DynOff::FPROPERTY_ELEMSIZE - 4, 1);   // ArrayDim
        PutP(f, DynOff::FPROPERTY_FLAGS, p.flags);
        g_field[p.name] = f;
        if (prev) PutP(prev, DynOff::FFIELD_NEXT, f); else first = f;
        prev = f;
    }
    return first;
}
static uintptr_t Class(const char* name, uintptr_t super, uintptr_t props, int32_t size, uintptr_t outer = 0) {
    const uintptr_t c = Obj(g_metaClass, name, outer);
    PutP(c, DynOff::USTRUCT_SUPER, super);
    PutP(c, DynOff::USTRUCT_CHILDPROPS, props);
    Put32(c, DynOff::USTRUCT_PROPSSIZE, size);
    return c;
}
// A native UFunction, added in front of its class's others.
static uintptr_t Func(const char* name, uintptr_t cls, uint32_t flags = 0x401, uintptr_t params = 0, int nParms = 0,
                      int parmsSize = 0, int ret = 0xFFFF) {
    const uintptr_t f = Obj(g_metaFunction, name, cls);
    PutP(f, DynOff::USTRUCT_CHILDPROPS, params);
    Put32(f, 0xB0, static_cast<int32_t>(flags));
    B(f)[0xB4] = static_cast<uint8_t>(nParms);
    Put16(f, 0xB6, static_cast<uint16_t>(parmsSize));
    Put16(f, 0xB8, static_cast<uint16_t>(ret));
    PutP(f, DynOff::UFIELD_NEXT, GetP(cls, DynOff::USTRUCT_CHILDREN));
    PutP(cls, DynOff::USTRUCT_CHILDREN, f);
    return f;
}

struct ArrayFx {
    std::unique_ptr<uint8_t[]> items{ new uint8_t[Grimoire::OBJECTS_PER_CHUNK * 24]() };
    uintptr_t table[1];
    alignas(16) uint8_t header[0x80] = {};
    ArrayFx() {
        table[0] = reinterpret_cast<uintptr_t>(items.get());
        const uintptr_t t = reinterpret_cast<uintptr_t>(table);
        const int32_t maxElements = Grimoire::OBJECTS_PER_CHUNK, one = 1;
        memcpy(header + 0x10, &t, sizeof t);
        memcpy(header + 0x20, &maxElements, 4);
        memcpy(header + 0x28, &one, 4);
        memcpy(header + 0x2C, &one, 4);
    }
    uintptr_t Addr() const { return reinterpret_cast<uintptr_t>(header); }
    // The objects, then `pad` more slots repeating the last one: a longer array of the same content.
    void Fill(const std::vector<uintptr_t>& objs, int32_t pad = 0, bool own = true) {
        const int32_t n = static_cast<int32_t>(objs.size()) + pad;
        for (int32_t i = 0; i < n; ++i) {
            const uintptr_t o = objs.empty() ? 0 : objs[std::min<size_t>(static_cast<size_t>(i), objs.size() - 1)];
            memset(items.get() + static_cast<size_t>(i) * 24, 0, 24);   // its flags too: another layout may have been here
            memcpy(items.get() + static_cast<size_t>(i) * 24, &o, sizeof o);
            memcpy(items.get() + static_cast<size_t>(i) * 24 + 12, &i, 4);
            if (own && i < static_cast<int32_t>(objs.size()) && o) Put32(o, Grimoire::OFF_UOBJECT_INDEX, i);
        }
        memcpy(header + 0x24, &n, 4);
    }
};


// What each part of the game is, by name. Built once: what the modules remember about an address stays true.
struct Game {
    std::map<std::string, uintptr_t> at;
    std::vector<uintptr_t> all;
    ArrayFx objects;
    uintptr_t worldSlot = 0;
    uintptr_t operator[](const char* n) const { auto it = at.find(n); return it == at.end() ? 0 : it->second; }
    uintptr_t Add(const char* n, uintptr_t o) { at[n] = o; all.push_back(o); return o; }
};
static std::unique_ptr<Game> g_game;
static std::string Hex(uintptr_t a) { return Renge::AddrToStr(a); }
static void PutF(uintptr_t at, int off, float v) { memcpy(B(at) + off, &v, sizeof v); }
static void Build() {
    g_game = std::make_unique<Game>();
    Game& g = *g_game;
    g_nameChunks[0] = reinterpret_cast<uintptr_t>(g_nameChunk);
    Serie::InitUE4(reinterpret_cast<uintptr_t>(g_nameChunks), 0x10);
    DynOff::bUseFProperty = true;
    DynOff::bCasePreservingName = false;
    DynOff::UFUNCTION_FLAGS = 0xB0;
    DynOff::UFUNCTION_TAIL_EXTRA = 0;
    DynOff::UFUNCTION_TAIL_MEASURED.store(-1);
    DynOff::bUFunctionFlagsDetected.store(true);
    DynOff::UCLASS_INTERFACES.store(0xC0);
    DynOff::bUEnumNamesDetected.store(true);

    g_metaClass = g.Add("Class", Blob());
    InitObj(g_metaClass, g_metaClass, "Class");
    g_metaFunction = g.Add("Function", Obj(g_metaClass, "Function"));
    g_metaPackage = g.Add("Package", Obj(g_metaClass, "Package"));
    g_metaStruct = g.Add("ScriptStruct", Obj(g_metaClass, "ScriptStruct"));
    const uintptr_t metaEnum = g.Add("Enum", Obj(g_metaClass, "Enum"));
    const uintptr_t engine = g.Add("/Script/Engine", Obj(g_metaPackage, "/Script/Engine"));
    const uintptr_t game = g.Add("/Game/Hero", Obj(g_metaPackage, "/Game/Hero"));
    const uintptr_t map = g.Add("/Game/Map", Obj(g_metaPackage, "/Game/Map"));
    const uintptr_t cObject = g.Add("Object", Class("Object", 0, 0, 0x28, engine));

    // EColor { Red = 0, Green = 5 }
    const uintptr_t eColor = g.Add("EColor", Obj(metaEnum, "EColor", game));
    const uintptr_t pairs = Blob(0x20);
    Put32(pairs, 0, FName("EColor::Red"));   PutP(pairs, 8, 0);
    Put32(pairs, 16, FName("EColor::Green")); PutP(pairs, 24, 5);
    PutP(eColor, DynOff::UENUM_NAMES, pairs); Put32(eColor, DynOff::UENUM_NAMES + 8, 2); Put32(eColor, DynOff::UENUM_NAMES + 12, 2);

    const uintptr_t eEmpty = g.Add("EEmpty", Obj(metaEnum, "EEmpty", game));   // an enum whose names nobody can read

    const uintptr_t sStats = g.Add("StatSet", Obj(g_metaStruct, "StatSet", game));
    PutP(sStats, DynOff::USTRUCT_CHILDPROPS, Props({ { "FloatProperty", "Mana", 0, 4 }, { "IntProperty", "Rank", 4, 4 } }));
    Put32(sStats, DynOff::USTRUCT_PROPSSIZE, 8);

    const uintptr_t cComp = g.Add("ActorComponent", Class("ActorComponent", cObject, Props({ { "BoolProperty", "bActive", 0x30, 1 } }), 0x38, engine));
    const uint8_t native[4] = { 1, 0, 1, 0xFF };
    memcpy(B(g_field["bActive"]) + DynOff::FBOOLPROP_FIELDSIZE, native, 4);
    const uintptr_t cActor = g.Add("Actor", Class("Actor", cObject, Props({ { "FloatProperty", "Health", 0x30, 4, 5 },
                                                                            { "BoolProperty", "bHidden", 0x34, 1 },
                                                                            { "ObjectProperty", "Owner", 0x38, 8 } }), 0x40, engine));
    PutP(g_field["Owner"], DynOff::FSTRUCTPROP_STRUCT, cActor);
    const uint8_t packed[4] = { 1, 0, 0x04, 0x04 };
    memcpy(B(g_field["bHidden"]) + DynOff::FBOOLPROP_FIELDSIZE, packed, 4);
    const uintptr_t cHero = g.Add("BP_Hero_C", Class("BP_Hero_C", cActor, Props({
        { "IntProperty", "Gold", 0x40, 4 }, { "UInt32Property", "Gems", 0x44, 4 }, { "StructProperty", "Stats", 0x48, 8 },
        { "ObjectProperty", "Mover", 0x50, 8 }, { "ArrayProperty", "Bag", 0x58, 16 }, { "EnumProperty", "Colour", 0x68, 1 },
        { "StrProperty", "Title", 0x70, 16 }, { "StructProperty", "Spot", 0x80, 12 } }), 0x90, game));
    g.at["Hero.Gold"] = g_field["Gold"];
    PutP(g_field["Stats"], DynOff::FSTRUCTPROP_STRUCT, sStats);
    PutP(g_field["Mover"], DynOff::FSTRUCTPROP_STRUCT, cComp);
    const uintptr_t inner = Props({ { "IntProperty", "BagItem", 0, 4 } });
    g.at["Bag.Inner"] = inner;
    PutP(g_field["Bag"], DynOff::FARRAYPROP_INNER, inner);
    PutP(g_field["Colour"], DynOff::FENUMPROP_ENUM, eColor);
    PutP(g_field["Colour"], DynOff::FENUMPROP_ENUM - 8, Props({ { "ByteProperty", "UnderlyingType", 0, 1 } }));
    const uintptr_t sVector = g.Add("Vector", Obj(g_metaStruct, "Vector", g.Add("/Script/CoreUObject", Obj(g_metaPackage, "/Script/CoreUObject"))));
    PutP(sVector, DynOff::USTRUCT_CHILDPROPS, Props({ { "FloatProperty", "X", 0, 4 }, { "FloatProperty", "Y", 4, 4 }, { "FloatProperty", "Z", 8, 4 } }));
    Put32(sVector, DynOff::USTRUCT_PROPSSIZE, 12);
    PutP(g_field["Spot"], DynOff::FSTRUCTPROP_STRUCT, sVector);

    // CPF_Parm 0x80, CPF_OutParm 0x100, CPF_ReturnParm 0x400
    g.Add("SetActorHiddenInGame", Func("SetActorHiddenInGame", cActor, 0x401, Props({ { "BoolProperty", "bNewHidden", 0, 1, 0x80 } }), 1, 1));
    g.Add("GiveGold", Func("GiveGold", cHero, 0x04000401, Props({ { "IntProperty", "Amount", 0, 4, 0x80 }, { "ObjectProperty", "Giver", 8, 8, 0x80 },
                                                                 { "IntProperty", "ReturnValue", 16, 4, 0x580 } }), 3, 20, 16));
    PutP(g_field["Giver"], DynOff::FSTRUCTPROP_STRUCT, cActor);
    g.Add("Rename", Func("Rename", cHero, 0x04000401, Props({ { "StrProperty", "NewTitle", 0, 16, 0x80 }, { "StrProperty", "OldTitle", 16, 16, 0x180 } }), 2, 32));
    g.Add("Helper", Func("Helper", cHero, 0x04002401));
    const uintptr_t sLatent = g.Add("LatentActionInfo", Obj(g_metaStruct, "LatentActionInfo", engine));
    PutP(sLatent, DynOff::USTRUCT_CHILDPROPS, Props({ { "IntProperty", "Linkage", 0, 4 } }));
    Put32(sLatent, DynOff::USTRUCT_PROPSSIZE, 4);
    g.Add("Delay", Func("Delay", cComp, 0x04000401, Props({ { "StructProperty", "LatentInfo", 0, 4, 0x80 } }), 1, 4));
    PutP(g_field["LatentInfo"], DynOff::FSTRUCTPROP_STRUCT, sLatent);
    g.Add("CallByName", Func("CallByName", cComp, 0x04000401, Props({ { "StrProperty", "FunctionName", 0, 16, 0x80 } }), 1, 16));
    g.Add("EventGraph", Func("EventGraph", cComp, 0x04000401 | Voll::FUNC_FLAG_UBERGRAPH, Props({ { "IntProperty", "EntryPoint", 0, 4, 0x80 } }), 1, 4));

    g.Add("ToggleDebugCamera", Func("ToggleDebugCamera", cComp, 0x04000401));
    // One whose parameter's struct nobody can open, and one with a parameter that has no size.
    g.Add("Opaque", Func("Opaque", cComp, 0x04000401, Props({ { "StructProperty", "Payload", 0, 8, 0x80 } }), 1, 8));
    g.Add("Broken", Func("Broken", cComp, 0x04000401, Props({ { "IntProperty", "Nothing", 0, 0, 0x80 } }), 1, 4));

    // An interface the hero implements, and a class with a default object and nothing alive.
    const uintptr_t iTalker = g.Add("Talker", Class("Talker", cObject, 0, 0x28, engine));
    g.Add("Talk", Func("Talk", iTalker, 0x04000401));
    const uintptr_t ifaces = Blob(0x10);
    PutP(ifaces, 0, iTalker);
    PutP(cHero, 0xC0, ifaces); Put32(cHero, 0xC8, 1); Put32(cHero, 0xCC, 1);
    const uintptr_t cBoss = g.Add("BP_Boss_C", Class("BP_Boss_C", cActor, 0, 0x40, game));
    g.Add("Default__BP_Boss_C", Obj(cBoss, "Default__BP_Boss_C", game, Grimoire::RF_CLASS_DEFAULT_OBJECT));

    const uintptr_t cLevel = g.Add("Level", Class("Level", cObject, 0, 0x40, engine));
    const uintptr_t cWorld = g.Add("World", Class("World", cObject, Props({ { "ObjectProperty", "PersistentLevel", 0x30, 8 } }), 0x40, engine));
    PutP(g_field["PersistentLevel"], DynOff::FSTRUCTPROP_STRUCT, cLevel);
    const uintptr_t world = g.Add("Map", Obj(cWorld, "Map", map));
    const uintptr_t level = g.Add("PersistentLevel", Obj(cLevel, "PersistentLevel", world));
    PutP(world, 0x30, level);
    g.Add("Default__BP_Hero_C", Obj(cHero, "Default__BP_Hero_C", game, Grimoire::RF_CLASS_DEFAULT_OBJECT));
    const uintptr_t mover = g.Add("Mover0", Obj(cComp, "Mover0"));
    static int32_t bag[3] = { 11, 22, 33 };
    static const wchar_t title[] = L"Knight";
    for (int i = 0; i < 3; ++i) {
        const std::string n = "Hero" + std::to_string(i);
        const uintptr_t h = g.Add(n.c_str(), Obj(cHero, n.c_str(), level));
        PutF(h, 0x30, 100.0f + i); B(h)[0x34] = i == 1 ? 0x04 : 0xFB;
        Put32(h, 0x40, 10 + i); Put32(h, 0x44, 4000000000u + i); PutF(h, 0x48, 7.5f); Put32(h, 0x4C, 3 + i);
        PutP(h, 0x58, reinterpret_cast<uintptr_t>(bag)); Put32(h, 0x60, 3); Put32(h, 0x64, 3);
        B(h)[0x68] = 5;
        PutP(h, 0x70, reinterpret_cast<uintptr_t>(title)); Put32(h, 0x78, 7); Put32(h, 0x7C, 7);
        PutF(h, 0x80, 1.0f); PutF(h, 0x84, 2.0f); PutF(h, 0x88, 3.0f + i);
    }
    PutP(g["Hero0"], 0x50, mover);
    PutP(mover, DynOff::UOBJECT_OUTER, g["Hero0"]);
    PutP(g["Hero1"], 0x38, g["Hero0"]);
    // A data table: { Price int, Label string, Icon object, Tint EColor, Kind EEmpty, bRare bit 1 of a byte, bSold } a row; row 1 was removed, "Key" has no data.
    const uintptr_t sRow = g.Add("ItemRow", Obj(g_metaStruct, "ItemRow", game));
    PutP(sRow, DynOff::USTRUCT_CHILDPROPS, Props({ { "IntProperty", "Price", 0, 4 }, { "StrProperty", "Label", 8, 16 },
                                                   { "ObjectProperty", "Icon", 0x18, 8 }, { "EnumProperty", "Tint", 0x20, 1 },
                                                   { "EnumProperty", "Kind", 0x21, 1 }, { "BoolProperty", "bRare", 0x22, 1 }, { "BoolProperty", "bSold", 0x23, 1 },
                                                   { "EnumProperty", "Grade", 0x24, 2 } }));
    const uint8_t second[4] = { 1, 0, 2, 2 };
    memcpy(B(g_field["bRare"]) + DynOff::FBOOLPROP_FIELDSIZE, second, 4);
    memcpy(B(g_field["bSold"]) + DynOff::FBOOLPROP_FIELDSIZE, native, 4);
    PutP(g_field["Kind"], DynOff::FENUMPROP_ENUM, eEmpty);
    PutP(g_field["Tint"], DynOff::FENUMPROP_ENUM, eColor);
    PutP(g_field["Grade"], DynOff::FENUMPROP_ENUM, eColor);
    PutP(g_field["Icon"], DynOff::FSTRUCTPROP_STRUCT, cActor);
    Put32(sRow, DynOff::USTRUCT_PROPSSIZE, 0x28);
    const uintptr_t cTable = g.Add("DataTable", Class("DataTable", cObject, Props({ { "ObjectProperty", "RowStruct", 0x28, 8 } }), 0xA0, engine));
    const uintptr_t shop = g.Add("Shop", Obj(cTable, "Shop", game));
    PutP(shop, 0x28, sRow);
    const uintptr_t elements = Blob(24 * 4);
    PutP(shop, 0x30, elements); Put32(shop, 0x38, 4); Put32(shop, 0x3C, 4); Put32(shop, 0x40, 0xD);
    Put32(shop, 0x58, 4); Put32(shop, 0x5C, 128); Put32(shop, 0x60, 1); Put32(shop, 0x64, 1);
    const char* rowNames[4] = { "Sword", "", "Bow", "Key" };
    for (int i = 0; i < 3; ++i) {
        if (i == 1) continue;
        const uintptr_t row = Blob(0x28);
        Put32(row, 0, 100 + i); PutP(row, 8, reinterpret_cast<uintptr_t>(title)); Put32(row, 16, 7); Put32(row, 20, 7);
        PutP(row, 0x18, i ? 0 : g["Hero0"]); B(row)[0x20] = 5;
        Put16(row, 0x24, 5);
        B(row)[0x22] = 4; B(row)[0x23] = 1;   // 4: another field's bit beside bRare's
        PutP(elements, i * 24 + 8, row);
        g.at[rowNames[i]] = row;
    }
    for (int i : { 0, 2, 3 }) Put32(elements, i * 24, FName(rowNames[i]));
    g.worldSlot = world;
    g.objects.Fill(g.all);
    Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
}
// A server in a process that has a game.
static Game& Play() {
    if (!g_game) Build();
    Serve();
    g_cachedGWorld = reinterpret_cast<uintptr_t>(&g_game->worldSlot);
    return *g_game;
}

// The reply without what differs between any two replies.
static json Body(json r) { r.erase("id"); r.erase("game_thread_stalled"); return r; }
static json RowOf(const json& rows, const char* key, const std::string& value) {
    if (rows.is_array()) for (const auto& r : rows) if (r.is_object() && r.contains(key) && r[key] == value) return r;
    return json::object();
}
static size_t Len(const json& r, const char* key) { return r.is_object() && r.contains(key) ? r[key].size() : 9999; }
static constexpr int kBig = 0x7FFFFFFF;

static void Objects() {
    blk("OBJ: the object list, one object, and the two searches");
    Game& g = Play();
    Client c;
    const int n = static_cast<int>(g.all.size());
    json r = c.Ask("get_object_list");
    check("OBJ.01 every named object, and how far the page went", Ok(r) && Get(r, "/total", -1) == n && Get(r, "/scanned", -1) == n
          && Len(r, "objects") == static_cast<size_t>(n), Body(r).dump());
    json row = RowOf(r["objects"], "name", "Hero0");
    check("OBJ.02 its address, class and outer, and nothing that was not asked for", row.value("addr", "") == Hex(g["Hero0"])
          && row.value("class", "") == "BP_Hero_C" && row.value("outer", "") == Hex(g["PersistentLevel"]) && !Has(row, "index") && !Has(row, "full_path"),
          row.dump());
    check("OBJ.03 no outer is an empty one", RowOf(r["objects"], "name", "Class").value("outer", "?").empty());
    const int hero0 = Ubel::GetIndex(g["Hero0"]);
    r = c.Ask("get_object_list", { { "offset", hero0 }, { "limit", 2 }, { "include_path", true }, { "include_index", true } });
    check("OBJ.04 a page: its rows, their slots and paths", Len(r, "objects") == 2 && Get(r, "/scanned", -1) == 2 && Get(r, "/objects/0/index", -1) == hero0
          && Str(r, "/objects/0/full_path") == "//Game/Map/Map/PersistentLevel.Hero0", Body(r).dump());
    r = c.Ask("get_object_list", { { "offset", 1 }, { "limit", kBig } });
    check("OBJ.05 a limit past any array reads to the end", Len(r, "objects") == static_cast<size_t>(n - 1) && Get(r, "/scanned", -1) == n - 1, Body(r).dump());
    r = c.Ask("get_object_list", { { "offset", n + 50 }, { "limit", 10 } });
    check("OBJ.06 a page past the end scanned nothing", Ok(r) && Len(r, "objects") == 0 && Get(r, "/scanned", -1) == 0, Body(r).dump());
    r = c.Ask("get_object_list", { { "offset", -4 }, { "limit", 6 } });
    check("OBJ.07 a page before the start starts at the start", Len(r, "objects") == 6 && Get(r, "/scanned", -1) == 6, Body(r).dump());
    r = c.Ask("get_object_list", { { "offset", 2 }, { "limit", -6 } });
    check("OBJ.08 a negative limit is an empty page", Ok(r) && Len(r, "objects") == 0 && Get(r, "/scanned", -1) == 0, Body(r).dump());

    {
        // A slot whose object is gone, and an object with no name.
        const int32_t none = 0x00FFFFFF, was = Ubel::GetIndex(g["Hero2"]);
        const uintptr_t zero = 0, hero2 = g["Hero2"];
        const uintptr_t anon = Blob();
        InitObj(anon, g["BP_Hero_C"], "Hero1");
        Put32(anon, Grimoire::OFF_UOBJECT_NAME, none);
        memcpy(g.objects.items.get() + was * 24, &zero, 8);
        json gap = c.Ask("get_object_list", { { "offset", was }, { "limit", 1 } });
        memcpy(g.objects.items.get() + was * 24, &anon, 8);
        json unnamed = c.Ask("get_object_list", { { "offset", was }, { "limit", 1 } });
        memcpy(g.objects.items.get() + was * 24, &hero2, 8);
        check("OBJ.24 an empty slot and an object with no name are no rows, and are counted as read", Len(gap, "objects") == 0 && Get(gap, "/scanned", 0) == 1
              && Len(unnamed, "objects") == 0 && Get(unnamed, "/scanned", 0) == 1, gap.dump() + unnamed.dump());
        check("OBJ.25 how many there are", Get(c.Ask("get_object_count"), "/count", -1) == n);
    }

    r = c.Ask("get_object", { { "addr", Hex(g["Hero0"]) } });
    check("OBJ.10 one object", Str(r, "/addr") == Hex(g["Hero0"]) && Str(r, "/name") == "Hero0" && Str(r, "/class") == "BP_Hero_C" && Str(r, "/class_addr") == Hex(g["BP_Hero_C"])
          && Str(r, "/outer") == "PersistentLevel" && Str(r, "/outer_addr") == Hex(g["PersistentLevel"]) && Str(r, "/template") == ""
          && Str(r, "/full_name") == "//Game/Map/Map/PersistentLevel.Hero0", Body(r).dump());
    r = c.Ask("get_object", { { "addr", Hex(g["Default__BP_Hero_C"]) } });
    check("OBJ.11 a class default says so", Str(r, "/template") == "class_default", Body(r).dump());
    check("OBJ.12 no address is refused", Err(c.Ask("get_object")) == "Missing addr");

    r = c.Ask("find_object", { { "path", "Hero1" } });
    check("OBJ.13 by name", Str(r, "/addr") == Hex(g["Hero1"]) && Str(r, "/name") == "Hero1", r.dump());
    r = c.Ask("find_object", { { "path", "/Game/Map.Map:PersistentLevel.Hero2" } });
    check("OBJ.14 by path", Str(r, "/addr") == Hex(g["Hero2"]), r.dump());
    check("OBJ.15 no such object, and no name", Err(c.Ask("find_object", { { "path", "Hero9" } })) == "Object not found"
          && Err(c.Ask("find_object")) == "Missing path");

    r = c.Ask("search_objects", { { "query", "hErO" } });
    check("OBJ.16 a search by part of a name, in any case", Len(r, "objects") == 6 && Get(r, "/total", -1) == 6 && !Get(r, "/truncated", true)
          && Get(r, "/scanned", -1) == n, Body(r).dump());
    row = RowOf(r["objects"], "name", "Hero2");
    check("OBJ.17 ...with what each is", row.value("addr", "") == Hex(g["Hero2"]) && row.value("class", "") == "BP_Hero_C"
          && row.value("outer", "") == Hex(g["PersistentLevel"]), row.dump());
    r = c.Ask("search_objects", { { "query", "hero" }, { "instances_only", true } });
    check("OBJ.18 ...of what lives in the game only", Len(r, "objects") >= 3 && RowOf(r["objects"], "name", "BP_Hero_C").empty()
          && !RowOf(r["objects"], "name", "Hero0").empty(), Body(r).dump());
    r = c.Ask("search_objects", { { "query", "hero" }, { "limit", 2 } });
    check("OBJ.19 a full page says more may exist", Len(r, "objects") == 2 && Get(r, "/truncated", false), Body(r).dump());
    check("OBJ.20 no query is refused", Err(c.Ask("search_objects")) == "Missing query");
    check("OBJ.21 a search that was not cut short says so", c.Ask("search_objects", { { "query", "hero" } }).contains("aborted") && !Get(c.Ask("search_objects", { { "query", "hero" } }), "/aborted", true));
    {
        Tot::RequestShutdown();
        const json cut = c.Ask("search_objects", { { "query", "hero" } }), name = c.Ask("find_object", { { "path", "Hero1" } }),
                   path = c.Ask("find_object", { { "path", "/Game/Map.Map:PersistentLevel.Hero1" } });
        Tot::ResetShutdown();
        check("OBJ.22 ...and one that was, says that", Get(cut, "/aborted", false), cut.dump());
        check("OBJ.23 an object not found because the look was cut short is not 'not found'", Err(name) == Renge::ObjectLookupCancelledText("Hero1")
              && Err(path) == Renge::ObjectLookupCancelledText("/Game/Map.Map:PersistentLevel.Hero1"), name.dump() + path.dump());
    }
}

static void Classes() {
    blk("CLASS: what a class, an enum and a function are made of");
    Game& g = Play();
    Client c;
    const std::string hero = Hex(g["BP_Hero_C"]), actor = Hex(g["Actor"]);
    json r = c.Ask("walk_class", { { "addr", hero } });
    const json one = r.value("class", json::object());
    check("CLASS.01 a class and its parent", Str(one, "/name") == "BP_Hero_C" && Str(one, "/super_name") == "Actor" && Str(one, "/super_addr") == actor
          && Str(one, "/full_path") == "//Game/Hero/BP_Hero_C" && Get(one, "/props_size", 0) == 0x90 && Get(one, "/super_props_size", 0) == 0x40
          && Get(one, "/own_props_start", 0) == 0x40 && Len(one, "fields") == 11, one.dump());
    auto field = [&](const char* name) { return RowOf(one["fields"], "name", name); };
    check("CLASS.02 a plain field: where, how large, its flags", field("Health").value("offset", 0) == 0x30 && field("Health").value("size", 0) == 4
          && field("Health").value("type", "") == "FloatProperty" && field("Health").value("prop_flags", "") == "0x5"
          && !Has(field("Gold"), "prop_flags") && !Has(field("Gold"), "array_dim") && !Has(field("Gold"), "bool_mask")
          && field("Gold").value("addr", "") == Hex(g["Hero.Gold"]), field("Health").dump() + field("Gold").dump());
    check("CLASS.03 a packed bool's bit", field("bHidden").value("bool_mask", 0) == 4, field("bHidden").dump());
    check("CLASS.04 what an object, a struct, an array and an enum field hold", field("Mover").value("obj_class", "") == "ActorComponent"
          && field("Stats").value("struct_type", "") == "StatSet" && field("Bag").value("inner_type", "") == "IntProperty"
          && field("Colour").value("enum_name", "") == "EColor" && field("Colour").value("enum_underlying", "") == "ByteProperty", one["fields"].dump());
    check("CLASS.05 no address", Err(c.Ask("walk_class")) == "Missing addr");
    r = c.Ask("walk_class", { { "addr", "0xDEAD0000" } });
    check("CLASS.06 an address that is no object is not walked", Err(r).rfind("Not a live class at 0xDEAD0000", 0) == 0, r.dump());
    r = c.Ask("walk_class", { { "addr", Hex(g["Hero0"]) } });
    check("CLASS.07 an object that is no class is named, and what would do is said", Err(r).find("it holds Hero0 (BP_Hero_C)") != std::string::npos
          && Err(r).find("walk_class reads a class, a struct or a function") != std::string::npos && Err(r).find("level travel") == std::string::npos, r.dump());
    // A class walked before the game freed it: its old fields are still remembered here, and are not given.
    const std::string level = Hex(g["Level"]);
    check("CLASS.27 a class that is gone is not answered from memory", Ok(c.Ask("walk_class", { { "addr", level } })) && [&] {
        const int32_t slot = Ubel::GetIndex(g["Level"]);
        const uintptr_t was = g["Level"];
        memset(g.objects.items.get() + slot * 24, 0, 8);
        const std::string e = Err(c.Ask("walk_class", { { "addr", level } }));
        memcpy(g.objects.items.get() + slot * 24, &was, 8);
        return e;
    }().rfind("Not a live class at " + level, 0) == 0);

    r = c.Ask("walk_class_batch", { { "addrs", { hero, actor } } });
    check("CLASS.08 several at once, each as it is alone", Get(r, "/count", 0) == 2 && r["classes"][0] == one && Str(r, "/classes/1/name") == "Actor", Body(r).dump());
    r = c.Ask("walk_class_batch", { { "addrs", { hero, 7, "", "no address", nullptr, actor } } });
    check("CLASS.09 an entry that is no address keeps its place: the answers are read by position", Get(r, "/count", 0) == 6 && Len(r, "classes") == 6
          && Str(r, "/classes/0/name") == "BP_Hero_C" && Str(r, "/classes/5/name") == "Actor" && Str(r, "/classes/1/name") == ""
          && Str(r, "/classes/3/name") == "", Body(r).dump());
    check("CLASS.10 no list of addresses", Err(c.Ask("walk_class_batch", { { "addrs", hero } })) == "Missing or non-array 'addrs'"
          && Err(c.Ask("walk_class_batch")) == "Missing or non-array 'addrs'");
    r = c.Ask("walk_class_batch", { { "addrs", json::array() } });
    check("CLASS.11 an empty list is an empty answer", Ok(r) && Get(r, "/count", -1) == 0);

    r = c.Ask("list_enums");
    check("CLASS.12 the enums and their entries", Get(r, "/count", 0) == 2 && Len(r["enums"][1], "entries") == 0 && Str(r, "/enums/0/name") == "EColor" && Str(r, "/enums/0/addr") == Hex(g["EColor"])
          && Str(r, "/enums/0/full_path") == "//Game/Hero/EColor" && Str(r, "/enums/0/entries/1/n") == "EColor::Green" && Get(r, "/enums/0/entries/1/v", 0) == 5
          && !Has(r, "truncated") && !Has(r, "enum_names_failed"), Body(r).dump());
    DynOff::bUEnumNamesFailed.store(true);
    check("CLASS.13 ...and why they are empty when their names were never found", Get(c.Ask("list_enums"), "/enum_names_failed", false)
          && Get(c.Ask("walk_instance", { { "addr", Hex(g["Hero0"]) } }), "/enum_names_failed", false)
          && Get(c.Ask("walk_instance", { { "addr", Hex(g["Hero0"]) }, { "lean", true } }), "/enum_names_failed", false)
          && Get(c.Ask("walk_instance_batch", { { "items", { { { "addr", Hex(g["Hero0"]) }, { "lean", true } } } } }), "/instances/0/enum_names_failed", false)
          && Get(c.Ask("walk_datatable_rows", { { "addr", Hex(g["Shop"]) } }), "/enum_names_failed", false));
    DynOff::bUEnumNamesFailed.store(false);

    r = c.Ask("walk_functions", { { "addr", hero } });
    check("CLASS.14 a class's own functions", Get(r, "/count", 0) == 3 && Len(r, "functions") == 3, Body(r).dump());
    json fn = RowOf(r["functions"], "name", "GiveGold");
    check("CLASS.15 one: where, its flags and sizes", fn.value("addr", "") == Hex(g["GiveGold"]) && fn.value("full", "") == "//Game/Hero/BP_Hero_C.GiveGold"
          && fn.value("flags", 0u) == 0x04000401u && fn.value("num_parms", 0) == 3 && fn.value("parms_size", 0) == 20 && fn.value("ret_offset", 0) == 16
          && fn.value("ret", "") == "IntProperty" && !Has(fn, "interface"), fn.dump());
    json p = fn["params"][1];
    check("CLASS.16 a parameter", p.value("name", "") == "Giver" && p.value("type", "") == "ObjectProperty" && p.value("size", 0) == 8 && p.value("offset", 0) == 8
          && !p.value("out", true) && !p.value("ret", true) && p.value("parm", false) && p.value("obj_class", "") == "Actor", p.dump());
    p = fn["params"][2];
    check("CLASS.17 ...and what comes back", p.value("out", false) && p.value("ret", false) && p.value("offset", 0) == 16, p.dump());
    check("CLASS.18 no address", Err(c.Ask("walk_functions")) == "Missing addr");
    r = c.Ask("walk_functions", { { "addr", hero }, { "include_interfaces", true } });
    check("CLASS.28 ...and its interfaces' when asked, each named", Get(r, "/count", 0) == 4 && RowOf(r["functions"], "name", "Talk").value("interface", "") == "Talker"
          && !Has(RowOf(r["functions"], "name", "GiveGold"), "interface"), Body(r).dump());

    {   // [USMAP-NESTED-CONTAINER-2026-12-30] an inner that is a container itself, or an enum wider than a byte
        const std::vector<uintptr_t> was = g.all;
        const uintptr_t cVault = Class("BP_Vault_C", g["Object"], Props({
            { "OptionalProperty", "Loot", 0x28, 16 }, { "OptionalProperty", "Index", 0x38, 80 }, { "OptionalProperty", "Twice", 0x88, 8 },
            { "MapProperty", "Table", 0x90, 80 }, { "SetProperty", "Seen", 0xE0, 80 }, { "ArrayProperty", "Flags", 0x130, 16 },
            { "ArrayProperty", "Ranks", 0x140, 16 }, { "OptionalProperty", "Deep", 0x150, 40 } }), 0x178, g["/Game/Hero"]);
        const auto inner = [](const char* type, int32_t size, uintptr_t a = 0, uintptr_t b = 0) {
            const uintptr_t p = Props({ { type, "Inner", 0, size } });
            if (a) PutP(p, DynOff::FSTRUCTPROP_STRUCT, a);
            if (b) PutP(p, DynOff::FSTRUCTPROP_STRUCT + 8, b);
            return p;
        };
        const auto of = [&](const char* name, uintptr_t a, uintptr_t b = 0) {
            PutP(g_field[name], DynOff::FARRAYPROP_INNER, a);
            if (b) PutP(g_field[name], DynOff::FSTRUCTPROP_STRUCT + 8, b);
        };
        const auto enumOf = [&](const char* under, int32_t size) {
            const uintptr_t p = Props({ { "EnumProperty", "Inner", 0, size } });
            PutP(p, DynOff::FENUMPROP_ENUM, g["EColor"]);
            PutP(p, DynOff::FENUMPROP_ENUM - 8, Props({ { under, "UnderlyingType", 0, size } }));
            return p;
        };
        of("Loot", inner("ArrayProperty", 16, inner("StructProperty", 8, g["StatSet"])));
        of("Index", inner("MapProperty", 80, inner("NameProperty", 8), enumOf("UInt32Property", 4)));
        of("Twice", inner("OptionalProperty", 8, inner("IntProperty", 4)));
        of("Table", inner("NameProperty", 8), inner("OptionalProperty", 16, inner("ObjectProperty", 8, g["Actor"])));
        of("Seen", enumOf("Int16Property", 2));
        of("Flags", enumOf("UInt32Property", 4));
        of("Ranks", enumOf("ByteProperty", 1));
        uintptr_t deep = inner("IntProperty", 4);
        for (int i = 0; i < 20; ++i) deep = inner("OptionalProperty", 8, deep);
        PutP(deep, DynOff::FARRAYPROP_INNER, deep);   // one that holds itself, as what is no property may read
        of("Deep", deep);
        g.all.push_back(cVault);
        g.objects.Fill(g.all);
        Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
        const json vault = c.Ask("walk_class", { { "addr", Hex(cVault) } }).value("class", json::object());
        g.all = was;
        g.objects.Fill(g.all);
        Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
        const auto have = [&](const char* name) { return RowOf(vault["fields"], "name", name); };
        const json loot = have("Loot"), index = have("Index"), table = have("Table");
        check("CLASS.29 what an optional's list, map or optional holds", Str(loot, "/inner_type") == "ArrayProperty" && Str(loot, "/inner_of/type") == "ArrayProperty"
              && Get(loot, "/inner_of/size", 0) == 16 && Str(loot, "/inner_of/inner_type") == "StructProperty" && Str(loot, "/inner_of/inner_struct_type") == "StatSet"
              && Str(index, "/inner_of/key_type") == "NameProperty" && Str(index, "/inner_of/value_type") == "EnumProperty" && Str(index, "/inner_of/value_enum") == "EColor"
              && Str(index, "/inner_of/value_of/enum_underlying") == "UInt32Property"
              && Str(have("Twice"), "/inner_of/inner_type") == "IntProperty", loot.dump() + index.dump() + have("Twice").dump());
        check("CLASS.30 ...or a map's optional", !Has(table, "key_of") && Str(table, "/value_of/inner_type") == "ObjectProperty"
              && Str(table, "/value_of/inner_obj_class") == "Actor", table.dump());
        check("CLASS.31 an enum wider than a byte, how wide", Get(have("Flags"), "/inner_of/size", 0) == 4 && Str(have("Flags"), "/inner_of/enum_underlying") == "UInt32Property"
              && Str(have("Flags"), "/inner_of/enum_name") == "EColor" && Get(have("Seen"), "/elem_of/size", 0) == 2
              && Str(have("Seen"), "/elem_of/enum_underlying") == "Int16Property", have("Flags").dump() + have("Seen").dump());
        check("CLASS.32 a plain inner says nothing more", !Has(have("Ranks"), "inner_of") && !Has(field("Bag"), "inner_of"), have("Ranks").dump());
        check("CLASS.33 one that never ends is cut", Str(have("Deep"), "/inner_of/inner_of/type") == "OptionalProperty" && have("Deep").dump().size() < 4000, have("Deep").dump());
    }

    r = c.Ask("list_classes", { { "game_only", true } });
    json row = RowOf(r["classes"], "class_name", "BP_Hero_C");
    check("CLASS.19 the game's classes", row.value("class_addr", "") == hero && row.value("super_name", "") == "Actor" && row.value("property_count", 0) == 11
          && row.value("properties_size", 0) == 0x90 && row.value("class_path", "") == "//Game/Hero/BP_Hero_C" && row.value("score", -1) > 0
          && RowOf(r["classes"], "class_name", "Actor").empty() && !Get(r, "/truncated", true) && Get(r, "/total", -1) == static_cast<int>(Len(r, "classes")), Body(r).dump());
    const int mine = Get(r, "/total_classes", 0);
    r = c.Ask("list_classes", { { "game_only", false } });
    check("CLASS.20 ...and the engine's when asked", !RowOf(r["classes"], "class_name", "Actor").empty() && Get(r, "/total_classes", 0) > mine, Body(r).dump());
    const int allClasses = Get(r, "/total_classes", 0);
    r = c.Ask("list_classes", { { "game_only", false }, { "limit", -3 } });
    check("CLASS.21 a page of them says it is one, and how many there are", Len(r, "classes") == 1 && Get(r, "/truncated", false)
          && Get(r, "/total_classes", 0) == allClasses, Body(r).dump());

    r = c.Ask("list_all_functions");
    fn = RowOf(r["functions"], "func_name", "Rename");
    check("CLASS.22 every function of the game's classes", Get(r, "/total", 0) == 3 && Get(r, "/total_functions", 0) == 3 && !Get(r, "/truncated", true)
          && !Get(r, "/aborted", true) && fn.value("class_name", "") == "BP_Hero_C" && fn.value("class_addr", "") == hero
          && fn.value("func_addr", "") == Hex(g["Rename"]) && fn.value("num_parms", 0) == 2 && fn.value("parms_size", 0) == 32
          && fn.value("buffer_bytes", 0) == 32 && fn.value("function_flags", 0u) == 0x04000401u && fn.value("super_name", "") == "Actor", Body(r).dump());
    r = c.Ask("list_all_functions", { { "game_only", false }, { "limit", 1 } });
    check("CLASS.23 a page of them says it is one", Len(r, "functions") >= 1 && Get(r, "/truncated", false) && Get(r, "/limit", 0) == 1, Body(r).dump());
    r = c.Ask("list_all_functions", { { "limit", -5 } });
    check("CLASS.24 a limit below one is one, as in every other list", Len(r, "functions") >= 1 && Get(r, "/limit", 0) == 1, Body(r).dump());

    r = c.Ask("detect_noise_classes", { { "class_names", { "Actor", 5, "BP_Hero_C", "Nope" } } });
    check("CLASS.25 which class names are the engine's", Len(r, "classes") == 3 && Str(r, "/classes/0/class_name") == "Actor" && Get(r, "/classes/0/is_noise", false)
          && Str(r, "/classes/0/reason") == "engine package" && !Get(r, "/classes/1/is_noise", true) && Str(r, "/classes/2/class_name") == "Nope"
          && !Get(r, "/classes/2/is_noise", true), Body(r).dump());
    r = c.Ask("detect_noise_classes");
    check("CLASS.26 no names, no verdicts", Ok(r) && Len(r, "classes") == 0);
}

static void Properties() {
    blk("PROP: fields by name, one keyword or many");
    Game& g = Play();
    Client c;
    json r = c.Ask("search_properties", { { "query", "GOLD" } });
    json row = r["results"][0];
    check("PROP.01 a field by part of its name", Get(r, "/total", 0) == 1 && row.value("prop_name", "") == "Gold" && row.value("class_name", "") == "BP_Hero_C"
          && row.value("class_addr", "") == Hex(g["BP_Hero_C"]) && row.value("prop_type", "") == "IntProperty" && row.value("prop_offset", 0) == 0x40
          && row.value("prop_size", 0) == 4 && row.value("super_name", "") == "Actor" && row.value("defining_class_name", "") == "BP_Hero_C"
          && row.value("defining_class_addr", "") == Hex(g["BP_Hero_C"]) && row.value("defining_class_path", "") == "//Game/Hero/BP_Hero_C"
          && row.value("class_path", "") == "//Game/Hero/BP_Hero_C" && row.value("field_addr", "") == Hex(g["Hero.Gold"])
          && row.value("preview", "") == "10" && !Has(row, "bool_mask") && !Has(row, "bool_native") && !Has(row, "is_nested") && !Has(row, "prop_flags")
          && !Get(r, "/truncated", true) && !Get(r, "/aborted", true), Body(r).dump());
    r = c.Ask("search_properties", { { "query", "h" }, { "game_only", false } });
    row = RowOf(r["results"], "prop_name", "Health");
    check("PROP.02 an inherited field once, under the class that has it", row.value("class_name", "") == "Actor" && row.value("inherited_by_count", 0) == 2
          && row.value("prop_flags", "") == "0x5", row.dump());
    row = RowOf(r["results"], "prop_name", "bHidden");
    check("PROP.03 a packed bool's bit", row.value("bool_mask", 0) == 4 && !Has(row, "bool_native"), row.dump());
    check("PROP.14 a native one says so, in both searches: it has no bit to write", c.Ask("search_properties", { { "query", "bActive" }, { "game_only", false } })["results"][0].value("bool_native", false)
          && Get(c.Ask("search_properties_batch", { { "queries", { "bActive" } }, { "game_only", false } }), "/per_query/0/results/0/bool_native", false));
    r = c.Ask("search_properties", { { "types", { "ArrayProperty", 3 } }, { "game_only", false } });
    check("PROP.04 by type alone", Get(r, "/total", 0) == 1 && Str(r, "/results/0/prop_name") == "Bag" && Str(r, "/results/0/inner_type") == "IntProperty", Body(r).dump());
    check("PROP.05 neither a name nor a type", Err(c.Ask("search_properties")) == "Missing query or type filter");
    r = c.Ask("search_properties", { { "query", "e" }, { "game_only", false }, { "limit", 0 } });
    check("PROP.06 a limit below one is one, and the page says so", Len(r, "results") == 1 && Get(r, "/truncated", false), Body(r).dump());
    r = c.Ask("search_properties", { { "query", "mana" }, { "deep", true } });
    row = r["results"][0];
    check("PROP.07 a field of a struct inside, when asked", row.value("prop_name", "") == "Stats.Mana" && row.value("is_nested", false), Body(r).dump());

    r = c.Ask("search_properties", { { "types", { "FloatProperty" } }, { "deep", true } });
    row = RowOf(r["results"], "prop_name", "Stats.Mana");
    check("PROP.15 ...by its type alone too", row.value("is_nested", false) && row.value("prop_type", "") == "FloatProperty", Body(r).dump());
    check("PROP.16 the class above the one that has it, whichever class was read first", RowOf(c.Ask("search_properties", { { "query", "health" }, { "game_only", true } })["results"], "prop_name", "Health").value("super_name", "") == "Object"
          && Str(c.Ask("search_properties_batch", { { "queries", { "health" } }, { "game_only", true } }), "/per_query/0/results/0/super_name") == "Object"
          && row.value("super_name", "") == "Actor", row.dump());

    r = c.Ask("search_properties_batch", { { "queries", { "gold", "", 4, "heal" } }, { "game_only", false } });
    check("PROP.08 several names in one pass, each with its own rows", Get(r, "/query_count", 0) == 2 && Get(r, "/total", 0) == 2
          && Str(r, "/per_query/0/query") == "gold" && Str(r, "/per_query/0/results/0/prop_name") == "Gold" && Get(r, "/per_query/0/match_count", 0) == 1
          && Str(r, "/per_query/1/query") == "heal" && Str(r, "/per_query/1/results/0/prop_name") == "Health" && !Get(r, "/per_query/1/truncated", true)
          && !Get(r, "/aborted", true), Body(r).dump());
    json single = c.Ask("search_properties", { { "query", "heal" }, { "game_only", false } })["results"][0];
    single.erase("preview");
    check("PROP.09 ...the same rows one search gives, without the preview", r["per_query"][1]["results"][0] == single, r["per_query"][1].dump() + single.dump());
    r = c.Ask("search_properties_batch", { { "queries", { "e" } }, { "game_only", false }, { "limit", 1 } });
    check("PROP.10 a full one says so", Get(r, "/per_query/0/match_count", 0) == 1 && Get(r, "/per_query/0/truncated", false), Body(r).dump());
    r = c.Ask("search_properties_batch", { { "queries", { "e" } }, { "game_only", false }, { "limit", 0 } });
    check("PROP.11 a limit below one is one here too", Get(r, "/per_query/0/match_count", 0) == 1, Body(r).dump());
    r = c.Ask("search_properties_batch", { { "queries", { "o" } }, { "types", { "StrProperty" } } });
    check("PROP.12 ...of one type", Get(r, "/total", -1) == 0, Body(r).dump());
    check("PROP.13 no names", Err(c.Ask("search_properties_batch")) == "Missing or empty 'queries' array"
          && Err(c.Ask("search_properties_batch", { { "queries", json::array() } })) == "Missing or empty 'queries' array"
          && Err(c.Ask("search_properties_batch", { { "queries", { "", 3 } } })) == "All queries empty after filtering");
}

static void Memory() {
    blk("MEM: bytes read and written, and what is never written");
    Game& g = Play();
    Client c;
    std::string refusals;
    auto write = [&](json args) {
        const json a = c.Ask("write_mem", args);
        if (!Ok(a)) refusals += Err(a) + "\n";
        return a;
    };
    uint8_t* page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x4000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    const uintptr_t at = reinterpret_cast<uintptr_t>(page);
    for (int i = 0; i < 16; ++i) page[i] = static_cast<uint8_t>(i);
    json r = c.Ask("read_mem", { { "addr", Hex(at + 1) }, { "size", 3 } });
    check("MEM.01 bytes, in order", Str(r, "/bytes") == "010203", r.dump());
    check("MEM.02 256 of them when nothing is said", Str(c.Ask("read_mem", { { "addr", Hex(at) } }), "/bytes").size() == 512);
    check("MEM.03 no address, or no size that can be", Err(c.Ask("read_mem")) == "Missing addr" && Err(c.Ask("read_mem", { { "addr", Hex(at) }, { "size", 0 } })) == "Invalid size"
          && Err(c.Ask("read_mem", { { "addr", Hex(at) }, { "size", 65537 } })) == "Invalid size");
    check("MEM.04 what cannot be read says so", Err(c.Ask("read_mem", { { "addr", "0x10" } })) == "Read failed");

    r = write({ { "addr", Hex(at) }, { "bytes", "AABB" } });
    check("MEM.05 a write, and what was there before", Ok(r) && Str(r, "/before") == "0001" && page[0] == 0xAA && page[1] == 0xBB && page[2] == 2, r.dump());
    check("MEM.06 half a request", Err(write({ { "addr", Hex(at) } })) == "Missing addr or bytes" && Err(write({ { "bytes", "00" } })) == "Missing addr or bytes");
    r = write({ { "addr", "0x[ply_base]" }, { "bytes", "00" } });
    check("MEM.07 an address that is none is named", Err(r).find("0x[ply_base]") != std::string::npos, r.dump());
    for (const char* bad : { "A", "0G", "AA BB" })
        check("MEM.08 bytes that are none are named, and nothing is written", Err(write({ { "addr", Hex(at) }, { "bytes", bad } })).rfind("Invalid bytes", 0) == 0
              && page[0] == 0xAA, bad);
    r = write({ { "addr", Hex(at) }, { "bytes", std::string(65537 * 2, '0') } });
    check("MEM.09 more than one request holds", !Ok(r) && Err(r).rfind("Request too long", 0) == 0 && page[0] == 0xAA, r.dump().substr(0, 200));
    DWORD old = 0;
    VirtualProtect(page + 0x1000, 0x1000, PAGE_READONLY, &old);
    VirtualProtect(page + 0x2000, 0x1000, PAGE_EXECUTE_READWRITE, &old);
    r = write({ { "addr", Hex(at + 0x1000) }, { "bytes", "11" } });
    check("MEM.10 a read-only page stays as it is", Get(r, "/code", 0) == Grimoire::WRITE_MEM_NOT_WRITABLE && Err(r).find("never changes page protection") != std::string::npos && page[0x1000] == 0, r.dump());
    r = write({ { "addr", Hex(at + 0xFFF) }, { "bytes", "1122" } });
    check("MEM.11 ...also when the write only ends in it", Get(r, "/code", 0) == Grimoire::WRITE_MEM_NOT_WRITABLE && page[0xFFF] == 0, r.dump());
    r = write({ { "addr", Hex(at + 0x2000) }, { "bytes", "11" } });
    check("MEM.12 code is never written", Get(r, "/code", 0) == Grimoire::WRITE_MEM_EXECUTABLE && page[0x2000] == 0, r.dump());
    r = write({ { "addr", "0x10" }, { "bytes", "11" } });
    check("MEM.13 nor what is no memory", Get(r, "/code", 0) == Grimoire::WRITE_MEM_NOT_WRITABLE && Err(r).find("not committed") != std::string::npos, r.dump());

    r = write({ { "addr", Hex(at + 2) }, { "bytes", "0405" }, { "expect", "0203" } });
    check("MEM.14 a write over what the caller saw", Ok(r) && page[2] == 4 && page[3] == 5, r.dump());
    r = write({ { "addr", Hex(at + 2) }, { "bytes", "0607" }, { "expect", "0203" } });
    check("MEM.15 ...never over what changed since, which is told", Get(r, "/code", 0) == Grimoire::WRITE_MEM_CHANGED && Str(r, "/current") == "0405" && page[2] == 4, r.dump());
    for (const json& e : { json("02"), json(5), json("zz11") })
        check("MEM.16 an expectation that cannot be compared refuses", Err(write({ { "addr", Hex(at + 2) }, { "bytes", "0607" }, { "expect", e } })).rfind("Invalid expect", 0) == 0
              && page[2] == 4, e.dump());
    static uint8_t own[2] = { 1, 2 };   // in this program's own image, as the DLL's state is in the DLL's
    r = write({ { "addr", Hex(reinterpret_cast<uintptr_t>(own)) }, { "bytes", "09" } });
    check("MEM.17 the user's client may write the dumper's own data", Ok(r) && own[0] == 9, r.dump());
    Client bg;
    r = bg.Ask("write_mem", { { "addr", Hex(at) }, { "bytes", "01" }, { "background", true } });
    check("MEM.18 a background client writes the game's", Ok(r) && page[0] == 1, r.dump());
    r = bg.Ask("write_mem", { { "addr", Hex(reinterpret_cast<uintptr_t>(own)) }, { "bytes", "07" }, { "background", true } });
    check("MEM.19 ...never the dumper's", Get(r, "/code", 0) == Grimoire::WRITE_MEM_OWN_IMAGE && own[0] == 9, r.dump());
    VirtualFree(page, 0, MEM_RELEASE);
    // The UI puts the command's name in front of what it shows, so the sentence itself leaves it out.
    check("MEM.20 no refusal names the command", refusals.size() >= 10 && refusals.find("write_mem") == std::string::npos, refusals);
    (void)g;
}

static void Instances() {
    blk("INST: an object's live values, one object or many, and where objects are");
    Game& g = Play();
    Client c;
    const std::string h0 = Hex(g["Hero0"]), h1 = Hex(g["Hero1"]), cls = Hex(g["BP_Hero_C"]);
    json r = c.Ask("walk_instance", { { "addr", h0 } });
    const json full = Body(r);
    check("INST.01 what it is", Str(r, "/name") == "Hero0" && Str(r, "/class") == "BP_Hero_C" && Str(r, "/class_addr") == cls && Str(r, "/outer") == Hex(g["PersistentLevel"])
          && Str(r, "/outer_name") == "PersistentLevel" && Str(r, "/outer_class") == "Level" && Get(r, "/props_size", 0) == 0x90 && Len(r, "fields") == 11
          && !Has(r, "is_definition") && !Has(r, "stale") && !Has(r, "unreadable") && !Has(r, "no_header") && !Has(r, "gap_fill_skipped"), full.dump());
    auto field = [&](const char* name) { return RowOf(full["fields"], "name", name); };
    check("INST.02 numbers, text and an enum's name", field("Health").value("value", "") == "100" && field("Health").value("hex", "") == "0000C842"
          && field("Gold").value("value", "") == "10" && field("Gems").value("value", "") == "4000000000" && field("Title").value("str_value", "") == "Knight"
          && field("Colour").value("enum_name", "") == "EColor::Green", full["fields"].dump());
    check("INST.03 a bool's bit", field("bHidden").value("bool_bit", -1) == 2 && field("bHidden").value("bool_mask", 0) == 4 && field("bHidden").value("bool_byte_offset", -1) == 0
          && !Has(field("bHidden"), "bool_native") && field("bHidden").value("value", "").rfind("false", 0) == 0, field("bHidden").dump());
    check("INST.04 what a pointer leads to", field("Mover").value("ptr", "") == Hex(g["Mover0"]) && field("Mover").value("ptr_name", "") == "Mover0"
          && field("Mover").value("ptr_class", "") == "ActorComponent" && field("Mover").value("ptr_class_addr", "") == Hex(g["ActorComponent"])
          && !Has(field("Owner"), "ptr"), field("Mover").dump());
    check("INST.05 a struct and an array", field("Stats").value("struct_type", "") == "StatSet" && field("Stats").value("struct_data_addr", "") == Hex(g["Hero0"] + 0x48)
          && field("Bag").value("count", 0) == 3 && field("Bag").value("array_inner_type", "") == "IntProperty" && field("Bag").value("array_elem_size", 0) == 4
          && Str(field("Bag"), "/elements/2/v") == "33" && Get(field("Bag"), "/elements/2/i", 0) == 2, field("Stats").dump() + field("Bag").dump());
    r = c.Ask("walk_instance", { { "addr", h0 }, { "array_limit", 2 } });
    check("INST.06 as many elements as were asked for", Len(RowOf(r["fields"], "name", "Bag"), "elements") == 2 && RowOf(r["fields"], "name", "Bag").value("count", 0) == 3, Body(r).dump());

    // [FIXED-ARRAY-PAST-FIRST-2026-12-23]
    const uintptr_t rowClass = Class("BP_Row_C", 0, Props({ { "IntProperty", "Stats", 0x40, 4 }, { "IntProperty", "Last", 0x50, 4 } }), 0x60);
    Put32(g_field["Stats"], DynOff::FPROPERTY_ELEMSIZE - 4, 3);
    {
        std::vector<uintptr_t> with = g.all;
        with.push_back(rowClass);
        g.objects.Fill(with);
        const auto found = [&](const char* query) { return c.Ask("search_properties", { { "query", query }, { "game_only", false } })["results"]; };
        const json rows = found("stats"), one = found("stats[2]"), last = found("last");
        const json second = RowOf(rows, "prop_name", "Stats[1]");
        check("PROP.17 a fixed array has a row for each value, and each says how many", second.value("prop_offset", 0) == 0x44 && second.value("array_dim", 0) == 3
              && second.value("prop_size", 0) == 4 && !RowOf(rows, "prop_name", "Stats[2]").empty() && one.size() == 1 && one[0].value("prop_offset", 0) == 0x48
              && last.size() == 1 && !Has(last[0], "array_dim"), rows.dump() + one.dump());
        const json batch = c.Ask("search_properties_batch", { { "queries", { "stats" } }, { "game_only", false } })["per_query"][0]["results"];
        check("PROP.18 the searches together name it once, with its count", RowOf(batch, "class_name", "BP_Row_C").value("prop_name", "") == "Stats" && RowOf(batch, "class_name", "BP_Row_C").value("array_dim", 0) == 3 && RowOf(batch, "prop_name", "Stats[1]").empty(), batch.dump());
        g.objects.Fill(g.all);
    }
    const uintptr_t shelf = Obj(rowClass, "Shelf", 0);
    for (int i = 0; i < 3; ++i) Put32(shelf, 0x40 + 4 * i, 10 * i + 10);
    r = c.Ask("walk_instance", { { "addr", Hex(shelf) } });
    const json stats = RowOf(r["fields"], "name", "Stats");
    check("INST.06a a fixed array says how many it has, and holds a row for each", Len(r, "fields") == 2 && stats.value("type", "") == "IntProperty" && stats.value("value", "") == "10"
          && stats.value("size", 0) == 4 && stats.value("fixed_count", 0) == 3 && Len(stats, "fixed_elements") == 3 && !Has(stats, "count")
          && stats["fixed_elements"][2] == json({ { "name", "Stats[2]" }, { "type", "IntProperty" }, { "offset", 0x48 }, { "size", 4 }, { "hex", "1E000000" }, { "value", "30" } })
          && !Has(RowOf(r["fields"], "name", "Last"), "fixed_count"), Body(r).dump());
    r = c.Ask("walk_instance", { { "addr", Hex(shelf) }, { "lean", true }, { "array_limit", 2 } });
    check("INST.06b in the short form too, as many as were asked for", RowOf(r["fields"], "name", "Stats").value("fixed_count", 0) == 3
          && RowOf(r["fields"], "name", "Stats")["fixed_elements"] == json::array({ { { "name", "Stats[0]" }, { "type", "IntProperty" }, { "offset", 0x40 }, { "size", 4 } }, { { "name", "Stats[1]" }, { "type", "IntProperty" }, { "offset", 0x44 }, { "size", 4 } } }), Body(r).dump());

    const json lean = Body(c.Ask("walk_instance", { { "addr", h0 }, { "lean", true } }));
    bool subset = Len(lean, "fields") == 11 && !Has(lean, "name") && !Has(lean, "props_size");
    std::string odd;
    for (size_t i = 0; subset && i < 11; ++i)
        for (const auto& [k, v] : lean["fields"][i].items()) {
            const json& was = full["fields"][i];
            if (!was.contains(k) || (k != "elements" && was[k] != v)) { subset = false; odd = k; }
        }
    check("INST.07 the short form is the long one with keys left out, and nothing else", subset && !Has(lean["fields"][3], "value") && !Has(lean["fields"][3], "hex")
          && !Has(RowOf(lean["fields"], "name", "Mover"), "ptr_name"), odd + lean.dump());

    r = c.Ask("walk_instance_batch", { { "items", { { { "addr", h0 } }, 5, { { "addr", "junk" } }, { { "addr", h1 }, { "lean", true } } } } });
    check("INST.08 several at once, by position, each as it is alone", Get(r, "/count", 0) == 4 && r["instances"][0] == [&] { json f = full; f.erase("ok"); return f; }()
          && r["instances"][1].empty() && r["instances"][2].empty() && Str(r, "/instances/3/addr") == h1 && !Has(r["instances"][3], "name") && !Has(r, "truncated"), Body(r).dump());
    r = c.Ask("walk_instance_batch", { { "items", { { { "addr", h0 }, { "class_addr", "junk" } } } } });
    check("INST.09 a class that is no address is refused there too, not walked as another", r["instances"][0].empty(), Body(r).dump());
    r = c.Ask("walk_instance_batch", { { "items", { { { "addr", h0 } } } }, { "lean", true }, { "array_limit", 1 } });
    check("INST.10 what the batch says holds for each", !Has(r["instances"][0], "name") && Len(RowOf(r["instances"][0]["fields"], "name", "Bag"), "elements") == 1, Body(r).dump());
    r = c.Ask("walk_instance_batch", { { "items", { { { "addr", 5 } }, { { "addr", h0 }, { "class_addr", 5 } }, { { "addr", h0 }, { "array_limit", "x" } },
                                                    { { "addr", h0 }, { "array_limit", 4294967296ll } }, { { "addr", h0 }, { "fill_gaps", "x" } }, { { "addr", h0 }, { "lean", 7 } }, { { "addr", h1 } } } } });
    bool others = Get(r, "/count", 0) == 7;
    for (int i = 0; others && i < 6; ++i) others = r["instances"][i].empty();
    check("INST.31 one whose words are of the wrong kind costs its own place, not the others'", others && Str(r, "/instances/6/addr") == h1, Body(r).dump().substr(0, 600));
    check("INST.11 no list", Err(c.Ask("walk_instance_batch", { { "items", 4 } })) == "Missing or non-array 'items'");
    check("INST.12 no address, or one that is none", Err(c.Ask("walk_instance")) == "Missing addr" && Err(c.Ask("walk_instance", { { "addr", "junk" } })) == "Invalid addr (not a hex number): junk"
          && Err(c.Ask("walk_instance", { { "addr", h0 }, { "class_addr", "junk" } })) == "Invalid class_addr (not a hex number): junk");
    r = c.Ask("walk_instance", { { "addr", cls } });
    check("INST.13 a class looked at as an object is a definition, the short form included", Get(r, "/is_definition", false)
          && Get(c.Ask("walk_instance", { { "addr", cls }, { "lean", true } }), "/is_definition", false), Body(r).dump().substr(0, 400));
    r = c.Ask("walk_instance", { { "addr", "0x10" } });
    check("INST.14 memory that cannot be read says so, the short form included", Get(r, "/unreadable", false)
          && Get(c.Ask("walk_instance", { { "addr", "0x10" }, { "lean", true } }), "/unreadable", false), Body(r).dump());

    json args = { { "addr", h0 }, { "field_offset", 0x58 }, { "inner_type", "IntProperty" }, { "elem_size", 4 }, { "inner_addr", Hex(g["Bag.Inner"]) } };
    r = c.Ask("read_array_elements", args);
    check("INST.15 an array's elements", Get(r, "/total", 0) == 3 && Get(r, "/read", 0) == 3 && Str(r, "/elements/0/v") == "11" && Str(r, "/elements/0/h") == "0B000000"
          && Str(r, "/inner_type") == "IntProperty" && Get(r, "/elem_size", 0) == 4, Body(r).dump());
    args["offset"] = 1; args["limit"] = 1;
    r = c.Ask("read_array_elements", args);
    check("INST.16 ...a page of them, under their own numbers", Get(r, "/total", 0) == 3 && Get(r, "/read", 0) == 1 && Get(r, "/elements/0/i", 0) == 1 && Str(r, "/elements/0/v") == "22", Body(r).dump());
    args["limit"] = kBig;
    r = c.Ask("read_array_elements", args);
    check("INST.17 ...to the end, whatever the limit", Get(r, "/read", 0) == 2, Body(r).dump());
    args["elem_size"] = 257;
    check("INST.18 a size no scalar has", Err(c.Ask("read_array_elements", args)) == "elem_size too large (max 256)");
    args["elem_size"] = 0;
    check("INST.19 no size, no type, no address", Err(c.Ask("read_array_elements", args)) == "missing inner_type or invalid elem_size"
          && Err(c.Ask("read_array_elements", { { "addr", h0 }, { "elem_size", 4 } })) == "missing inner_type or invalid elem_size" && Err(c.Ask("read_array_elements")) == "missing 'addr'");

    r = c.Ask("find_instances", { { "class_name", "BP_Hero_C" } });
    json row = RowOf(r["instances"], "name", "Hero1");
    check("INST.20 the instances of a class", Get(r, "/total", 0) == 4 && row.value("addr", "") == h1 && row.value("class", "") == "BP_Hero_C" && row.value("class_addr", "") == cls
          && row.value("outer", "") == Hex(g["PersistentLevel"]) && row.value("index", -1) == Ubel::GetIndex(g["Hero1"]) && !Get(r, "/truncated", true)
          && Get(r, "/class_distinct", 0) == 1 && Get(r, "/class_histogram/0/count", 0) == 4 && Get(r, "/scanned", 0) == static_cast<int>(g.all.size()), Body(r).dump());
    r = c.Ask("find_instances", { { "class_name", "BP_Hero_C" }, { "limit", 0 }, { "newest_first", true } });
    check("INST.21 one page, the newest first; the count is of them all", Len(r, "instances") == 1 && Str(r, "/instances/0/name") == "Hero2" && Get(r, "/truncated", false)
          && Get(r, "/class_histogram/0/count", 0) == 4, Body(r).dump());
    r = c.Ask("find_instances", { { "name_filter", "hero" }, { "exclude_classes", { "BP_Hero_C", 3 } } });
    check("INST.22 by name, without a class named as noise", RowOf(r["instances"], "class", "BP_Hero_C").empty() && Len(r, "instances") >= 1, Body(r).dump());
    // [INVOKE-PICKER-DERIVED] Which objects ARE of a class: the name test above answers another question.
    r = c.Ask("find_instances", { { "class_name", "Actor" }, { "derived", true } });
    row = RowOf(r["instances"], "name", "Hero1");
    check("INST.40 the live objects of a class and of what derives from it", Get(r, "/derived", false) && row.value("addr", "") == h1 && row.value("class", "") == "BP_Hero_C"
          && row.value("class_addr", "") == cls && RowOf(r["instances"], "name", "Default__BP_Hero_C").empty() && !Get(r, "/truncated", true) && !Get(r, "/aborted", true)
          && Get(r, "/total", 0) == static_cast<int>(Len(r, "instances")), Body(r).dump());
    const int every = Get(r, "/total", 0);
    r = c.Ask("find_instances", { { "class_name", "Actor" }, { "derived", true }, { "limit", every } });
    check("INST.41 as many as asked for is not too many", Get(r, "/total", 0) == every && !Get(r, "/truncated", true), Body(r).dump());
    r = c.Ask("find_instances", { { "class_name", "Actor" }, { "derived", true }, { "limit", 1 } });
    check("INST.42 one of them, and there are more", Len(r, "instances") == 1 && Get(r, "/truncated", false), Body(r).dump());
    check("INST.43 derived from no class", Err(c.Ask("find_instances", { { "name_filter", "hero" }, { "derived", true } })) == "Missing class_name");
    check("INST.44 a name test does not say derived", !Has(c.Ask("find_instances", { { "class_name", "Actor" } }), "derived"));
    check("INST.23 neither class nor name", Err(c.Ask("find_instances")) == "Missing class_name or name_filter");
    r = c.Ask("find_live_instance", { { "class_name", "Actor" } });
    check("INST.24 a live one of a class or of what derives from it", Str(r, "/pick") == "live" && Str(r, "/addr") == h0 && Str(r, "/name") == "Hero0" && Str(r, "/class") == "BP_Hero_C"
          && Str(r, "/class_addr") == cls, Body(r).dump());
    r = c.Ask("find_live_instance", { { "class_name", "BP_Boss_C" } });
    check("INST.27 a class default is not alive", Ok(r) && Str(r, "/pick") == "none" && !Has(r, "addr"), Body(r).dump());
    r = c.Ask("find_live_instance", { { "class_name", "StatSet" } });
    check("INST.25 none is an answer", Ok(r) && Str(r, "/pick") == "none" && !Has(r, "addr") && Has(r, "scanned") && Err(c.Ask("find_live_instance")) == "Missing class_name", Body(r).dump());
    // A look cut short is not "none". Only a shutdown cuts one whose client is still there to read the answer.
    {
        Tot::RequestShutdown();
        const json cut = c.Ask("find_live_instance", { { "class_name", "Actor" } });
        const json called = c.Ask("invoke_function", { { "class_name", "Actor" }, { "func_name", "Helper" } });
        Tot::ResetShutdown();
        check("INST.28 a look that was cut short is not 'none', and says nothing of a call", Err(cut) == Renge::LiveInstanceLookupCancelledText("Actor"), cut.dump());
        check("INST.29 ...nor is a call's 'no instance'", Err(called) == Renge::InstanceLookupCancelledText("Actor"), called.dump());
    }
    r = c.Ask("find_objects_with_outer", { { "addr", Hex(g["PersistentLevel"]) } });
    check("INST.26 what an object owns", Get(r, "/total", 0) == 3 && Str(r, "/objects/0/name") == "Hero0" && Err(c.Ask("find_objects_with_outer")) == "Missing or invalid addr", Body(r).dump());
}

static void Worlds() {
    blk("WORLD: the level and its actors");
    Game& g = Play();
    Client c;
    json r = c.Ask("walk_world");
    const json whole = Body(r);
    check("WORLD.01 the world, its level and its actors", Str(r, "/world_addr") == Hex(g["Map"]) && Str(r, "/world_name") == "Map" && Str(r, "/level_addr") == Hex(g["PersistentLevel"])
          && Str(r, "/level_name") == "PersistentLevel" && Get(r, "/level_offset", 0) == 0x30 && Get(r, "/actor_count", 0) == 3 && Get(r, "/actor_total", 0) == 3
          && !Get(r, "/truncated", true) && !Has(r, "error"), whole.dump());
    check("WORLD.02 an actor and what it is made of", Str(r, "/actors/0/addr") == Hex(g["Hero0"]) && Str(r, "/actors/0/class") == "BP_Hero_C"
          && Get(r, "/actors/0/index", -1) == Ubel::GetIndex(g["Hero0"]) && Len(r["actors"][0], "components") == 1 && Str(r, "/actors/0/components/0/name") == "Mover0"
          && Str(r, "/actors/0/components/0/class") == "ActorComponent" && Str(r, "/actors/0/components/0/addr") == Hex(g["Mover0"]) && Len(r["actors"][1], "components") == 0, whole.dump());
    r = c.Ask("walk_world", { { "limit", 2 } });
    check("WORLD.03 a page of them counts them all", Get(r, "/actor_count", 0) == 2 && Get(r, "/actor_total", 0) == 3 && Get(r, "/truncated", false), Body(r).dump());
    for (int none : { 0, -5 }) {
        r = c.Ask("walk_world", { { "limit", none } });
        check("WORLD.13 a limit below one is one: a level with actors is never counted as empty", Get(r, "/actor_count", 0) == 1 && Get(r, "/actor_total", 0) == 3
              && Get(r, "/truncated", false) && !Has(r, "error"), Body(r).dump());
    }
    r = c.Ask("walk_world", { { "addr", Hex(g["Map"]) } });
    check("WORLD.04 a world by its address", Body(r) == whole, Body(r).dump());
    r = c.Ask("walk_world", { { "addr", "0x[world]" } });
    check("WORLD.05 an address that is none is named, not looked past", Err(r).find("0x[world]") != std::string::npos, r.dump());
    const uintptr_t slot = g.worldSlot;
    g.worldSlot = 0;
    check("WORLD.06 a null GWorld: the world is found among the objects", Body(c.Ask("walk_world")) == whole);
    g.worldSlot = slot;
    g_cachedGWorld = 0;
    check("WORLD.07 ...as with no GWorld at all", Body(c.Ask("walk_world")) == whole);
    {
        Tot::RequestShutdown();
        const json cut = c.Ask("walk_world"), path = c.Ask("find_path_from_gworld", { { "target", Hex(g["Hero0"]) } });
        Tot::ResetShutdown();
        check("WORLD.14 a look for the world that was cut short is not 'no world'", Err(cut).find("cut short") != std::string::npos, cut.dump());
        check("WORLD.15 ...nor for a path from it", Str(path, "/status") == "cancelled" && !Get(path, "/found", true), path.dump());
    }
    g_cachedGWorld = reinterpret_cast<uintptr_t>(&g.worldSlot);
    {
        // An actor whose one component is in a list behind a longer list of other objects.
        const std::vector<uintptr_t> was = g.all;
        const uintptr_t cCrate = Class("BP_Crate_C", g["Actor"], Props({ { "ArrayProperty", "Stock", 0x40, 16 }, { "ArrayProperty", "Parts", 0x50, 16 } }), 0x60, g["/Game/Hero"]);
        for (const char* list : { "Stock", "Parts" }) PutP(g_field[list], DynOff::FARRAYPROP_INNER, Props({ { "ObjectProperty", "Item", 0, 8 } }));
        const uintptr_t crate = Obj(cCrate, "Crate", g["PersistentLevel"]), lid = Obj(g["ActorComponent"], "Lid", crate), stock = Blob(8 * 70), parts = Blob(8);
        for (int i = 0; i < 70; ++i) PutP(stock, i * 8, g["Hero0"]);
        PutP(crate, 0x40, stock); Put32(crate, 0x48, 70); Put32(crate, 0x4C, 70);
        PutP(parts, 0, lid);
        PutP(crate, 0x50, parts); Put32(crate, 0x58, 1); Put32(crate, 0x5C, 1);
        for (uintptr_t o : { cCrate, crate, lid }) g.all.push_back(o);
        g.objects.Fill(g.all);
        Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
        const json row = RowOf(c.Ask("walk_world")["actors"], "name", "Crate");
        g.all = was;
        g.objects.Fill(g.all);
        Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
        check("WORLD.16 a component behind many other pointers is still one", Len(row, "components") == 1 && Str(row, "/components/0/name") == "Lid", row.dump());
    }
    PutP(g["Map"], 0x30, 0);
    r = c.Ask("walk_world");
    check("WORLD.08 a world with no level yet says so", Ok(r) && Str(r, "/error").rfind("PersistentLevel is null", 0) == 0 && Str(r, "/world_name") == "Map" && !Has(r, "actors"), Body(r).dump());
    PutP(g["Map"], 0x30, g["PersistentLevel"]);
    r = c.Ask("walk_world", { { "addr", Hex(g["Hero0"]) } });
    check("WORLD.09 what is no world has no level", Ok(r) && Str(r, "/error").rfind("PersistentLevel field not found", 0) == 0, Body(r).dump());
    const uintptr_t empty = Obj(g["Level"], "PersistentLevel", g["Map"]);
    PutP(g["Map"], 0x30, empty);
    r = c.Ask("walk_world");
    check("WORLD.10 a level with no actor is not counted as an empty one", Get(r, "/actor_total", 0) == -1 && Get(r, "/actor_count", -1) == 0 && Has(r, "error"), Body(r).dump());
    PutP(g["Map"], 0x30, g["PersistentLevel"]);
    r = c.Ask("resolve_game_engine");
    check("WORLD.11 no engine object is an answer", Ok(r) && !Get(r, "/found", true) && !Has(r, "addr"), Body(r).dump());
    r = c.Ask("get_current_target");
    check("WORLD.12 no target", Ok(r) && !Get(r, "/resolved", true) && Len(r, "candidates") == 0 && Str(r, "/world") == "0x0", Body(r).dump());
}

static void Values() {
    blk("VAL: a value scan, its refines, and the view over it");
    Game& g = Play();
    Client c;
    json r = c.Ask("begin_value_scan", { { "data_type", "Int32" }, { "value", "11" } });
    uint64_t s = Get<uint64_t>(r, "/session_id", 0);
    json row = RowOf(r["candidates"], "field_name", "Gold");
    check("VAL.01 the fields that hold it", s != 0 && Get(r, "/total", 0) == 4 && Len(r, "candidates") == 4 && Str(r, "/data_type") == "Int32"
          && row.value("instance_name", "") == "Hero1" && row.value("instance_addr", "") == Hex(g["Hero1"]) && row.value("addr", "") == Hex(g["Hero1"] + 0x40)
          && row.value("field_offset", 0) == 0x40 && row.value("class_name", "") == "BP_Hero_C" && row.value("defining_class_name", "") == "BP_Hero_C"
          && row.value("field_type", "") == "IntProperty" && row.value("value", "") == "11" && row.value("instance_index", -1) == Ubel::GetIndex(g["Hero1"])
          && !Has(row, "is_native_c") && !Get(r, "/deadline_hit", true) && Get(r, "/class_distinct", 0) == 1 && Get(r, "/class_histogram/0/count", 0) == 4, Body(r).dump());

    json q = { { "session_id", s }, { "sort_key", "field" }, { "sort_desc", true } };
    r = c.Ask("query_candidates", q);
    check("VAL.02 the view, sorted", Get(r, "/total", 0) == 4 && Get(r, "/filtered_total", 0) == 4 && Get(r, "/count", 0) == 4 && Str(r, "/candidates/0/field_name") == "Gold"
          && Str(r, "/data_type") == "Int32", Body(r).dump());
    q["offset"] = 1; q["limit"] = 2;
    r = c.Ask("query_candidates", q);
    check("VAL.03 a page of it", Get(r, "/count", 0) == 2 && Get(r, "/offset", 0) == 1 && Str(r, "/candidates/0/field_name") == "Bag[0]", Body(r).dump());
    q["limit"] = kBig;
    r = c.Ask("query_candidates", q);
    check("VAL.04 ...to the end, whatever the limit", Get(r, "/count", 0) == 3, Body(r).dump());
    q["offset"] = -2; q["limit"] = -2;
    r = c.Ask("query_candidates", q);
    check("VAL.05 ...and below zero is zero", Ok(r) && Get(r, "/count", -1) == 0 && Get(r, "/offset", -1) == 0, Body(r).dump());
    r = c.Ask("query_candidates", { { "session_id", s }, { "filter", "GOLD" } });
    check("VAL.06 a filter counts what it left", Get(r, "/total", 0) == 4 && Get(r, "/filtered_total", 0) == 1 && Get(r, "/count", 0) == 1, Body(r).dump());
    r = c.Ask("query_candidates", { { "session_id", s }, { "exclude_classes", { "BP_Hero_C" } } });
    check("VAL.07 a class left out", Get(r, "/filtered_total", -1) == 0 && Get(r, "/total", 0) == 4, Body(r).dump());
    check("VAL.08 a sort nobody knows", Err(c.Ask("query_candidates", { { "session_id", s }, { "sort_key", "luck" } })) == "Unknown sort_key: luck");

    Put32(g["Hero1"], 0x40, 12);
    for (const auto& [args, want] : std::vector<std::pair<json, std::string>>{
             { { { "scan_type", "Exact" }, { "value", "x" } }, "Invalid 'value' or 'value2' for session's data_type" },
             { { { "scan_type", "Between" }, { "value", "1" } }, "Invalid 'value' or 'value2' for session's data_type" },
             { { { "scan_type", "Contains" }, { "value", "1" } }, "scan_type 'Contains' is not valid for session's data_type" },
             { { { "scan_type", "Guess" } }, "Unknown scan_type: Guess" } }) {
        json a = args;
        a["session_id"] = s;
        r = c.Ask("refine_value_scan", a);
        check("VAL.09 a refine that cannot be done is refused, and the session stays as it was", Err(r) == want && Get(c.Ask("query_candidates", { { "session_id", s } }), "/total", 0) == 4, r.dump());
    }
    r = c.Ask("refine_value_scan", { { "session_id", s }, { "scan_type", "Increased" }, { "page_size", 0 } });
    check("VAL.10 a refine keeps what rose; no page, still the count", Get(r, "/total", 0) == 1 && Len(r, "candidates") == 0 && Get(r, "/page_size", -1) == 0 && Str(r, "/scan_type") == "Increased", Body(r).dump());
    r = c.Ask("refine_value_scan", { { "session_id", s }, { "scan_type", "Between" }, { "value", "12" }, { "value2", "13" } });
    check("VAL.11 ...and what is between two values", Get(r, "/total", 0) == 1 && Str(r, "/candidates/0/value") == "12" && Get(r, "/class_histogram/0/count", 0) == 1, Body(r).dump());
    Put32(g["Hero1"], 0x40, 11);

    Client other;
    check("VAL.12 another connection does not see it", Err(other.Ask("query_candidates", { { "session_id", s } })) == "session_not_found"
          && !Get(other.Ask("end_value_scan", { { "session_id", s } }), "/ended", true));
    check("VAL.13 it ends once", Get(c.Ask("end_value_scan", { { "session_id", s } }), "/ended", false) && !Get(c.Ask("end_value_scan", { { "session_id", s } }), "/ended", true)
          && Err(c.Ask("query_candidates", { { "session_id", s } })) == "session_not_found" && Err(c.Ask("refine_value_scan", { { "session_id", s }, { "scan_type", "Changed" } })) == "session_not_found");
    for (const char* cmd : { "query_candidates", "refine_value_scan", "end_value_scan", "query_group_candidates", "refine_group_scan", "end_group_scan", "query_group_slot_leaves" })
        check("VAL.14 no session named", Err(c.Ask(cmd)) == "Missing or zero session_id", cmd);

    auto total = [&](const char* type, const char* value, const char* scan = "Exact", const char* v2 = "") {
        const json a = c.Ask("begin_value_scan", { { "data_type", type }, { "value", value }, { "scan_type", scan }, { "value2", v2 }, { "deadline_ms", 1 } });
        return Ok(a) ? Get(a, "/total", -1) : -1;
    };
    check("VAL.15 each kind of number", total("Float", "7.5") == 3 && total("UInt32", "4000000001") == 1 && total("UInt32", "0xEE6B2801") == 1 && total("Int32", "0xA") == 1
          && total("Int32", "10.6") == 4 && total("NumericNoByte", "11") == 4 && total("Double", "7.5") == 0);
    check("VAL.16 a range, and more or less", total("Int32", "10", "Between", "12") == 6 && total("Int32", "32", "Bigger") == 3 && total("Float", "1.5", "Smaller") >= 3
          && total("NumericNoByte", "10", "Between", "12") >= 6);
    check("VAL.17 a string, whole or in part", total("FString", "Knight") == 3 && total("FString", "nigh", "Contains") == 3 && total("FString", "zz", "Contains") == 0);
    check("VAL.18 three numbers at once", total("FVector", "1, 2, 4") == 1 && total("FVector", "1,2") == -1 && total("FVector", "1,2,3", "Between", "1,2,x") == -1
          && total("FVector", "1,2,3", "Between", "1,2,4") >= 2);
    check("VAL.19 a bool", total("Bool", "true") >= 1 && total("Bool", " TRUE\n") == total("Bool", "1") && total("Bool", "0") >= 1
          && total("Bool", "false") == total("Bool", "0") && total("Bool", "maybe") == -1 && total("Bool", "tr ue") == -1 && total("Bool", " ") == -1);
    // The same words mean the same number, whatever the width asked for.
    check("VAL.20 a leading zero is not another base", total("Int32", "011") == total("NumericNoByte", "011") && total("UInt32", "04000000001") == 1,
          std::to_string(total("Int32", "011")) + " " + std::to_string(total("UInt32", "04000000001")));
    for (const char* bad : { "11,000", "11 000", "11abc", "11-", "0x", "0xBZ" })
        for (const char* type : { "Int32", "UInt32", "Int64", "UInt64", "NumericNoByte" })
            check("VAL.21 what is no number is not searched for as the number it starts with", total(type, bad) == -1, std::string(type) + " " + bad);
    check("VAL.22 ...nor as a fraction or a triple", total("Float", "7.5f?") == -1 && total("Double", "7,5") == -1 && total("FVector", "1,2,4z") == -1);
    check("VAL.23 below zero is no unsigned number", total("UInt64", "-5") == -1 && total("UInt32", "-5") == -1 && total("UInt64", "-0") >= 0);
    check("VAL.24 too large for its width", total("Int32", "2147483648") == -1 && total("Int8", "128") == -1 && total("UInt8", "256") == -1 && total("Int16", "-32769") == -1
          && total("UInt16", "65536") == -1 && total("UInt32", "4294967296") == -1 && total("Int64", "9223372036854775808") == -1);
    check("VAL.28 a fraction no float can hold is not searched for as infinity or 0; a 0x number is its value", total("Float", "1e300") == -1 && total("Float", "1e-300") == -1
          && total("Double", "1e300") == 0 && total("Float", "0x10") == total("Float", "16") && total("Double", "0xFFFFFFFFFFFFFFFF") == 0 && total("Float", "-0") == total("Float", "0"));
    for (const auto& [args, want] : std::vector<std::pair<json, std::string>>{
             { json::object(), "Unknown data_type: " }, { { { "data_type", "Int32" }, { "scan_type", "Hm" } }, "Unknown scan_type: Hm" },
             { { { "data_type", "Int32" }, { "scan_type", "Changed" } }, "scan_type 'Changed' is only valid for refine (no prevValue on first scan)" },
             { { { "data_type", "Int32" }, { "scan_type", "Contains" }, { "value", "1" } }, "scan_type 'Contains' is not valid for data_type 'Int32'" },
             { { { "data_type", "Int32" } }, "Invalid 'value' for data_type Int32" },
             { { { "data_type", "Int32" }, { "value", "1" }, { "scan_type", "Between" } }, "Between requires 'value2' for data_type Int32" },
             { { { "data_type", "NumericAll" }, { "value", "" } }, "Invalid 'value' for data_type NumericAll (does not fit any numeric width)" },
             { { { "data_type", "NumericAll" }, { "value", "1" }, { "scan_type", "Between" } }, "Between requires a valid 'value2' for data_type NumericAll" } }) {
        r = c.Ask("begin_value_scan", args);
        check("VAL.25 a scan that cannot be done says why", Err(r) == want, r.dump());
    }
    r = c.Ask("begin_value_scan", { { "data_type", "Int32" }, { "value", "0" }, { "scan_type", "Bigger" }, { "page_size", 2 } });
    check("VAL.26 the first page only, and the whole count", Len(r, "candidates") == 2 && Get(r, "/total", 0) > 2 && Get(r, "/page_size", 0) == 2, Body(r).dump());
    r = c.Ask("begin_value_scan", { { "data_type", "Int32" }, { "value", "0" }, { "scan_type", "Bigger" }, { "max_results", 0 } });
    check("VAL.27 a cap below one is one", Ok(r) && Get(r, "/total", -1) == 1, Body(r).dump());

    // A string the game freed since the first scan is no empty string: nothing is known of it any more.
    const uintptr_t was = GetP(g["Hero2"], 0x70);
    void* page = VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    memcpy(page, L"Squire", 14);
    PutP(g["Hero2"], 0x70, reinterpret_cast<uintptr_t>(page));
    r = c.Ask("begin_value_scan", { { "data_type", "FString" }, { "value", "Squire" } });
    s = Get<uint64_t>(r, "/session_id", 0);
    const int first = Get(r, "/total", -1);
    VirtualFree(page, 0, MEM_RELEASE);
    r = c.Ask("refine_value_scan", { { "session_id", s }, { "scan_type", "Changed" } });
    check("VAL.29 a string that can no longer be read did not change to nothing", first == 1 && Get(r, "/total", -1) == 0, Body(r).dump());
    PutP(g["Hero2"], 0x70, was);
    r = c.Ask("begin_value_scan", { { "data_type", "FString" }, { "value", "Knight" } });
    s = Get<uint64_t>(r, "/session_id", 0);
    Put32(g["Hero2"], 0x78, 0);
    r = c.Ask("refine_value_scan", { { "session_id", s }, { "scan_type", "Changed" } });
    check("VAL.30 ...one that was emptied did", Get(r, "/total", -1) == 1 && Str(r, "/candidates/0/instance_name") == "Hero2" && Str(r, "/candidates/0/value") == "", Body(r).dump());
    Put32(g["Hero2"], 0x78, 7);
}

static void Groups() {
    blk("GRP: several values in one object");
    Game& g = Play();
    Client c;
    auto two = [](const char* a, const char* b) { return json{ { { "value", a } }, { { "value", b } } }; };
    json r = c.Ask("begin_group_scan", { { "values", two("10", "100") } });
    const uint64_t s = Get<uint64_t>(r, "/session_id", 0);
    check("GRP.01 the object that holds them all, and where", s != 0 && Get(r, "/total", 0) == 1 && Get(r, "/slot_count", 0) == 2 && Str(r, "/candidates/0/instance_name") == "Hero0"
          && Str(r, "/candidates/0/class_name") == "BP_Hero_C" && Str(r, "/candidates/0/slots/0/field_name") == "Gold" && Str(r, "/candidates/0/slots/1/field_name") == "Health"
          && Str(r, "/candidates/0/slots/0/value") == "10" && Str(r, "/candidates/0/slots/0/leaf_value") == "10" && Get(r, "/candidates/0/slots/0/locked", false)
          && Str(r, "/candidates/0/slots/0/addr") == Hex(g["Hero0"] + 0x40) && Str(r, "/candidates/0/slots/0/owner_addr") == Hex(g["Hero0"])
          && Get(r, "/per_slot_cap", 0) == Orden::kDefaultPerSlotCap && !Get(r, "/per_slot_cap_hit", true) && Get(r, "/class_histogram/0/count", 0) == 1, Body(r).dump());
    auto slots = [&] {
        const json v = c.Ask("query_group_candidates", { { "session_id", s } });
        return Str(v, "/candidates/0/slots/0/value") + " " + Str(v, "/candidates/0/slots/0/scan_type") + ", " + Str(v, "/candidates/0/slots/1/value") + " " + Str(v, "/candidates/0/slots/1/scan_type");
    };
    check("GRP.02 the view over it", slots() == "10 Exact, 100 Exact", slots());
    for (const auto& [values, want] : std::vector<std::pair<json, std::string>>{
             { two("20", "x"), "Invalid refine value (fits no numeric width)" },
             { { { { "value", "20" }, { "scan_type", "Bigger" } }, { { "value", "20" }, { "scan_type", "Hm" } } }, "group refine scan_type must be" },
             { { { { "value", "20" }, { "scan_type", "Changed" } }, { { "value", "1" }, { "value2", "x" }, { "scan_type", "Between" } } }, "Invalid refine value (fits no numeric width)" },
             { { { { "value", "20" } }, 7 }, "Internal error" },
             { { { { "value", "20" } } }, "refine value count must match the first scan" } }) {
        r = c.Ask("refine_group_scan", { { "session_id", s }, { "values", values } });
        check("GRP.03 a refine that is refused leaves the session as it was", Err(r).rfind(want, 0) == 0 && slots() == "10 Exact, 100 Exact", r.dump() + slots());
    }
    check("GRP.04 no values", Err(c.Ask("refine_group_scan", { { "session_id", s } })) == "refine_group_scan requires a 'values' array");
    Put32(g["Hero0"], 0x40, 15);
    r = c.Ask("refine_group_scan", { { "session_id", s }, { "values", { { { "value", "" }, { "scan_type", "Increased" } }, { { "value", "99" }, { "value2", "101" }, { "scan_type", "Between" } } } } });
    check("GRP.05 a refine: what rose, and what is between", Get(r, "/total", 0) == 1 && Str(r, "/candidates/0/slots/0/leaf_value") == "15" && Str(r, "/candidates/0/slots/1/value2") == "101"
          && slots() == " Increased, 99 Between" && Get(r, "/per_slot_cap", 0) == Orden::kDefaultPerSlotCap, Body(r).dump() + slots());
    Put32(g["Hero0"], 0x40, 10);
    r = c.Ask("refine_group_scan", { { "session_id", s }, { "values", two("10", "7") } });
    check("GRP.06 one value gone, the object gone", Get(r, "/total", -1) == 0 && Len(r, "candidates") == 0, Body(r).dump());

    r = c.Ask("begin_group_scan", { { "values", { { { "value", "0" }, { "scan_type", "Bigger" } }, { { "value", "0" }, { "scan_type", "Bigger" } } } }, { "page_size", 1 } });
    const uint64_t s2 = Get<uint64_t>(r, "/session_id", 0);
    check("GRP.07 the first page only, and the whole count", Len(r, "candidates") == 1 && Get(r, "/total", 0) == 3, Body(r).dump());
    r = c.Ask("query_group_candidates", { { "session_id", s2 }, { "offset", 1 }, { "limit", kBig } });
    check("GRP.08 a page to the end, whatever the limit", Get(r, "/count", 0) == 2 && Get(r, "/total", 0) == 3 && Get(r, "/filtered_total", 0) == 3 && Get(r, "/offset", 0) == 1, Body(r).dump());
    r = c.Ask("query_group_candidates", { { "session_id", s2 }, { "filter", "Hero2" } });
    check("GRP.09 a filter", Get(r, "/filtered_total", -1) == 1 && Str(r, "/candidates/0/instance_name") == "Hero2", Body(r).dump());
    r = c.Ask("query_group_candidates", { { "session_id", s2 }, { "filter", "Rank" } });
    check("GRP.10 a filter by field shows the field it found", Str(r, "/candidates/0/slots/0/field_name").find("Rank") != std::string::npos
          || Str(r, "/candidates/0/slots/1/field_name").find("Rank") != std::string::npos, Body(r).dump());
    check("GRP.11 a sort nobody knows", Err(c.Ask("query_group_candidates", { { "session_id", s2 }, { "sort_key", "luck" } })) == "Unknown sort_key: luck");

    json q = { { "session_id", s2 }, { "instance_addr", Hex(g["Hero1"]) }, { "slot_index", 0 } };
    r = c.Ask("query_group_slot_leaves", q);
    const int leaves = Get(r, "/total", 0);
    check("GRP.12 every field one value was found in", leaves >= 4 && Get(r, "/count", 0) == leaves && !RowOf(r["leaves"], "field_name", "Gold").empty()
          && !RowOf(r["leaves"], "field_name", "Health").empty() && Str(r, "/instance_addr") == Hex(g["Hero1"]) && Str(r, "/leaves/0/owner_class") == "BP_Hero_C", Body(r).dump());
    q["offset"] = kBig; q["limit"] = kBig;
    check("GRP.13 ...past the end is empty", Get(c.Ask("query_group_slot_leaves", q), "/count", -1) == 0);
    q["offset"] = 1; q["limit"] = 2;
    check("GRP.14 ...a page of them", Get(c.Ask("query_group_slot_leaves", q), "/count", -1) == 2);
    for (const auto& [key, value, want] : std::vector<std::tuple<const char*, json, std::string>>{
             { "slot_index", 5, "slot_index out of range" }, { "slot_index", -1, "Missing or negative slot_index" },
             { "instance_addr", "junk", "Missing or malformed instance_addr" }, { "instance_addr", Hex(g["Mover0"]), "candidate_not_found" },
             { "session_id", 999999, "session_not_found" } }) {
        json bad = q;
        bad[key] = value;
        check("GRP.15 a slot that is not there", Err(c.Ask("query_group_slot_leaves", bad)) == want, want);
    }
    check("GRP.16 it ends once", Get(c.Ask("end_group_scan", { { "session_id", s2 } }), "/ended", false) && !Get(c.Ask("end_group_scan", { { "session_id", s2 } }), "/ended", true)
          && Err(c.Ask("query_group_candidates", { { "session_id", s2 } })) == "session_not_found" && Err(c.Ask("refine_group_scan", { { "session_id", s2 }, { "values", two("1", "2") } })) == "session_not_found");
    for (const auto& [values, want] : std::vector<std::pair<json, std::string>>{
             { json(5), "begin_group_scan requires a 'values' array" }, { { { { "value", "1" } } }, "group scan requires 2..4 values" },
             { { { { "value", "1" }, { "data_type", "Zz" } }, { { "value", "1" } } }, "Unknown data_type in values: Zz" },
             { { { { "value", "1" }, { "data_type", "Int32" } }, { { "value", "1" } } }, "group slot data_type must be NumericNoByte or NumericAll: Int32" },
             { { { { "value", "1" }, { "scan_type", "Zz" } }, { { "value", "1" } } }, "Unknown scan_type in values: Zz" },
             { { { { "value", "1" }, { "scan_type", "Changed" } }, { { "value", "1" } } }, "group first-scan scan_type must be" },
             { two("1", "x"), "Invalid group value 'x' (fits no numeric width)" },
             { { { { "value", "1" }, { "scan_type", "Between" } }, { { "value", "1" } } }, "Invalid group Between upper value ''" } }) {
        r = c.Ask("begin_group_scan", { { "values", values } });
        check("GRP.17 a group scan that cannot be done says why", Err(r).rfind(want, 0) == 0, r.dump());
    }
    r = c.Ask("begin_group_scan", { { "values", two("10", "100") }, { "per_slot_cap", 1 } });
    check("GRP.18 a leaf cap too small to be useful is raised, and said", Get(r, "/per_slot_cap", 0) == 8, Body(r).dump());

    // Bytes no property covers are read at every width: one number there is a 16-bit and a 32-bit find, and still one.
    // A number no stray memory holds: a class object here has no size, so the look at one goes past its end.
    Put32(g["Hero0"], 0x6C, 31777);
    const json twice = { { "values", two("31777", "31777") }, { "native_c", true } };
    r = c.Ask("begin_group_scan", twice);
    check("GRP.19 one number is not two, however many ways it is read", Get(r, "/total", -1) == 0, Body(r).dump());
    Put32(g["Hero0"], 0x8C, 31777);
    r = c.Ask("begin_group_scan", twice);
    check("GRP.20 ...two are", Get(r, "/total", -1) == 1 && Str(r, "/candidates/0/instance_name") == "Hero0"
          && Str(r, "/candidates/0/slots/0/addr") != Str(r, "/candidates/0/slots/1/addr"), Body(r).dump());
    Put32(g["Hero0"], 0x6C, 0); Put32(g["Hero0"], 0x8C, 0);

    // More than the game's memory should hold: what was let go is said, by the scan and by all that reads it later.
    Radar::GroupSessionManager::Instance().SetLeafBudget(1);
    const json wide = { { { "value", "0" }, { "scan_type", "Bigger" } }, { { "value", "0" }, { "scan_type", "Bigger" } } };
    r = c.Ask("begin_group_scan", { { "values", wide } });
    Radar::GroupSessionManager::Instance().SetLeafBudget(Radar::kMaxGroupSessionLeaves);
    const uint64_t s3 = Get<uint64_t>(r, "/session_id", 0);
    check("GRP.21 objects dropped to save memory are counted", Get(r, "/total", -1) == 1 && Get(r, "/candidates_dropped", -1) == 2, Body(r).dump());
    r = c.Ask("query_group_candidates", { { "session_id", s3 } });
    check("GRP.22 ...in the view over it too", Get(r, "/candidates_dropped", -1) == 2, Body(r).dump());
    r = c.Ask("refine_group_scan", { { "session_id", s3 }, { "values", wide } });
    check("GRP.23 ...and by a refine", Get(r, "/candidates_dropped", -1) == 2, Body(r).dump());
    check("GRP.24 none dropped is said as well", Get(c.Ask("begin_group_scan", { { "values", wide } }), "/candidates_dropped", -1) == 0);
}

static void Lookups() {
    blk("LOOK: from an address to what it is, and to what points at it");
    Game& g = Play();
    Client c;
    const std::string h0 = Hex(g["Hero0"]);
    json r = c.Ask("find_by_address", { { "addr", Hex(g["Hero0"] + 0x44) } });
    check("LOOK.01 inside an object", Get(r, "/found", false) && Str(r, "/addr") == h0 && Str(r, "/match_kind") == "contains" && Str(r, "/match_type") == "contains"
          && Get(r, "/offset_from_base", 0) == 0x44 && Str(r, "/name") == "Hero0" && Str(r, "/class") == "BP_Hero_C" && Get(r, "/index", -1) == Ubel::GetIndex(g["Hero0"])
          && !Has(r, "container_scan"), Body(r).dump());
    check("LOOK.02 the object itself", Str(c.Ask("find_by_address", { { "addr", h0 } }), "/match_kind") == "exact");
    const uintptr_t bag = GetP(g["Hero0"], 0x58);
    r = c.Ask("find_by_address", { { "addr", Hex(bag + 4) }, { "scan_containers", true } });
    check("LOOK.03 inside an array: whose, which element", Str(r, "/container_matches/0/owner_name") == "Hero0" && Str(r, "/container_matches/0/field_name") == "Bag"
          && Get(r, "/container_matches/0/element_index", 0) == 1 && Str(r, "/container_matches/0/inner_type") == "IntProperty" && Get(r, "/container_matches/0/count", 0) == 3
          && Get(r, "/container_scan/objects_total", 0) == static_cast<int>(g.all.size()) && !Get(r, "/container_scan/deep_scan", true), Body(r).dump());
    r = c.Ask("find_by_address", { { "addr", "0x7" }, { "container_depth", 3 } });
    check("LOOK.04 nowhere: said, after looking in the containers too", Ok(r) && !Get(r, "/found", true) && Len(r, "container_matches") == 0 && Get(r, "/container_scan/deep_scan", false), Body(r).dump());

    r = c.Ask("find_refs_to_uobject", { { "addr", h0 } });
    check("LOOK.05 who points at it", Len(r, "references") == 1 && Str(r, "/references/0/owner_name") == "Hero1" && Str(r, "/references/0/field_name") == "Owner"
          && Get(r, "/references/0/field_offset", 0) == 0x38 && Str(r, "/references/0/owner_class") == "BP_Hero_C" && !Has(r["references"][0], "inner_type")
          && Get(r, "/scan/objects_scanned", 0) == static_cast<int>(g.all.size()) && Get(r, "/scan/sparse_unlocated", -1) == 0 && Has(r["scan"], "sparse_skipped"), Body(r).dump());
    r = c.Ask("get_related_objects", { { "addr", h0 } });
    json row = RowOf(r["related"], "name", "Mover0");
    check("LOOK.06 what it is made of", row.value("relation", "") == "Owned Component" && row.value("field_name", "") == "Mover" && row.value("field_offset", 0) == 0x50
          && row.value("depth", 0) == 1 && row.value("parent_addr", "") == h0 && row.value("addr", "") == Hex(g["Mover0"]) && !Get(r, "/stops/deadline_hit", true)
          && Get(r, "/stops/max_results", 0) == 128, Body(r).dump());
    check("LOOK.07 ...one, and that there was more", Get(c.Ask("get_related_objects", { { "addr", h0 }, { "max_results", 1 } }), "/stops/result_cap_hit", false));

    r = c.Ask("find_path_from_gworld", { { "target", Hex(g["Hero0"] + 0x44) }, { "object_addr", h0 } });
    check("LOOK.08 the way from the world to a field", Get(r, "/found", false) && Str(r, "/root_name") == "Map" && Str(r, "/root_kind") == "gworld" && Str(r, "/target_obj") == h0
          && Get(r, "/target_intra_offset", 0) == 0x44 && Str(r, "/target_class") == "BP_Hero_C" && Str(r, "/target_name") == "Hero0" && Len(r, "steps") == 2, Body(r).dump());
    const json known = r["steps"];
    r = c.Ask("find_path_from_gworld", { { "target", Hex(g["Hero0"] + 0x44) } });
    check("LOOK.09 ...the same without being told whose it is", r["steps"] == known && Get(r, "/target_intra_offset", 0) == 0x44, Body(r).dump());
    r = c.Ask("find_path_from_gworld", { { "target", Hex(bag) } });
    check("LOOK.10 ...and to an array's element, by its owner", Get(r, "/found", false) && Str(r, "/target_obj") == h0 && Get(r, "/target_intra_offset", -1) == 0, Body(r).dump());
    r = c.Ask("find_path_from_gworld", { { "target", "0x7" } });
    check("LOOK.11 no object there", Ok(r) && !Get(r, "/found", true) && Str(r, "/status") == "invalid_target", Body(r).dump());
    r = c.Ask("find_path_from_gworld", { { "target", h0 }, { "root_kind", "engine" } });
    check("LOOK.12 no engine to start from", Str(r, "/status") == "no_engine" && Str(r, "/root_kind") == "engine", Body(r).dump());
    const uintptr_t slot = g.worldSlot;
    g.worldSlot = 0;
    check("LOOK.13 a null GWorld: the world is found among the objects", c.Ask("find_path_from_gworld", { { "target", h0 } })["steps"] == known);
    g.worldSlot = slot;
    r = c.Ask("find_path_from_gworld", { { "target", h0 }, { "object_addr", "junk" } });
    check("LOOK.14 an owner that is no address is looked up instead", r["steps"] == known, Body(r).dump());

    r = c.Ask("find_functions_by_class", { { "class_addr", Hex(g["Actor"]) } });
    check("LOOK.15 the functions that take a class", Len(r, "xrefs") == 1 && Str(r, "/xrefs/0/func_name") == "GiveGold" && Str(r, "/xrefs/0/kind") == "param"
          && Str(r, "/xrefs/0/func_addr") == Hex(g["GiveGold"]) && Str(r, "/xrefs/0/owner_class") == "BP_Hero_C" && !Get(r, "/scan/cap_hit", true) && Get(r, "/scan/cap", 0) == 200, Body(r).dump());
    r = c.Ask("find_property_xrefs", { { "prop_addr", Hex(g["Hero.Gold"]) } });
    check("LOOK.16 no script names the field", Ok(r) && Len(r, "xrefs") == 0 && Get(r, "/scan/functions_with_script", -1) == 0 && Get(r, "/scan/functions_scanned", 0) == static_cast<int>(std::count_if(g.all.begin(), g.all.end(), [](uintptr_t o) { return Ubel::GetClass(o) == g_metaFunction; })), Body(r).dump());
    r = c.Ask("get_function_code_addr", { { "func_addr", Hex(g["GiveGold"]) } });
    check("LOOK.17 a function with no code to show", Ok(r) && Str(r, "/code_addr") == "" && Str(r, "/func_addr") == Hex(g["GiveGold"]), Body(r).dump());
    r = c.Ask("walk_function_props", { { "func_addr", Hex(g["GiveGold"]) } });
    check("LOOK.18 what a function touches, and how that was read", Ok(r) && Len(r, "props") == 0 && Str(r, "/method") != "?" && Get(r, "/script_bytes", -1) == 0, Body(r).dump());

    g_cachedGObjects = g.objects.Addr();
    r = c.Ask("get_ce_pointer_info", { { "addr", h0 }, { "field_offset", 0x40 } });
    const int idx = Ubel::GetIndex(g["Hero0"]);
    // CE reads offsets last to first: [[[base] + chunk] + item] + field.
    uintptr_t at = g_cachedGObjects + 0x10;
    for (size_t i = r.contains("ce_offsets") ? r["ce_offsets"].size() : 0; i-- > 0;) at = GetP(at, 0) + r["ce_offsets"][i].get<int>();
    check("LOOK.19 a pointer chain for Cheat Engine that leads to the field", at == g["Hero0"] + 0x40 && Get(r, "/internal_index", -1) == idx && Get(r, "/chunk_index", -1) == 0
          && Get(r, "/within_chunk", -1) == idx && Get(r, "/field_offset", 0) == 0x40 && !Get(r, "/packed_layout", true) && Str(r, "/ce_base").rfind("\"" + Self() + "\"+", 0) == 0
          && Str(r, "/module") + ".exe" == Self(), Body(r).dump());
    // A copy of an object says where the original is, not itself.
    const uintptr_t copy = Blob();
    memcpy(B(copy), B(g["Hero0"]), 0x90);
    r = c.Ask("get_ce_pointer_info", { { "addr", Hex(copy) } });
    check("LOOK.22 no pointer chain for what is not in the object array: it would lead to another object", !Ok(r) && !Err(r).empty(), Body(r).dump());

    // An address past the end of the nearest object is not in it.
    const uintptr_t bagWas = GetP(g["Hero2"], 0x58), heap = g["Hero1"] + 0x150;
    PutP(g["Hero2"], 0x58, heap);
    r = c.Ask("find_path_from_gworld", { { "target", Hex(heap + 4) } });
    check("LOOK.23 an array's element belongs to the array's owner, not to the object nearest in memory", Get(r, "/found", false) && Str(r, "/target_name") == "Hero2"
          && Get(r, "/target_intra_offset", -1) == 0, Body(r).dump());
    PutP(g["Hero2"], 0x58, bagWas);
    r = c.Ask("find_path_from_gworld", { { "target", Hex(heap + 4) } });
    check("LOOK.24 ...and what is in none has no path", Ok(r) && !Get(r, "/found", true) && Str(r, "/status") == "invalid_target", Body(r).dump());
    {
        Tot::RequestShutdown();
        r = c.Ask("find_path_from_gworld", { { "target", Hex(bag) } });
        Tot::ResetShutdown();
        check("LOOK.25 an owner not found because the look was cut short is not 'no such object'", Str(r, "/status") == "cancelled" && !Get(r, "/found", true), Body(r).dump());
    }
    PutP(g["Hero2"], 0x38, g["Hero0"]);
    r = c.Ask("find_refs_to_uobject", { { "addr", h0 }, { "max_results", 1 } });
    check("LOOK.26 one of two who point at it, and that there may be more", Len(r, "references") == 1 && Get(r, "/scan/cap_hit", false) && Get(r, "/scan/cap", 0) == 1, Body(r).dump());
    r = c.Ask("find_refs_to_uobject", { { "addr", h0 } });
    check("LOOK.27 both, and no more", Len(r, "references") == 2 && !Get(r, "/scan/cap_hit", true) && Get(r, "/scan/cap", 0) == 32, Body(r).dump());
    PutP(g["Hero2"], 0x38, 0);
    for (const char* cmd : { "find_by_address", "find_refs_to_uobject", "get_related_objects", "get_ce_pointer_info", "walk_datatable_rows" })
        check("LOOK.20 no address", Err(c.Ask(cmd)) == "Missing addr", cmd);
    check("LOOK.21 ...under any name", Err(c.Ask("find_path_from_gworld")) == "Missing target" && Err(c.Ask("find_property_xrefs")) == "Missing prop_addr"
          && Err(c.Ask("find_functions_by_class")) == "Missing class_addr" && Err(c.Ask("get_function_code_addr")) == "Missing func_addr" && Err(c.Ask("walk_function_props")) == "Missing func_addr"
          && Err(c.Ask("find_path_from_gworld", { { "target", "junk" } })) == "Invalid target address" && Err(c.Ask("get_related_objects", { { "addr", "junk" } })) == "Invalid addr");
}

static void Invokes() {
    blk("INV: a call: which object, which function, over which buffer");
    Game& g = Play();
    Client c;
    const std::string h1 = Hex(g["Hero1"]);
    std::vector<uint8_t> seen;
    g_onInvoke = [&](uint8_t* p, uint32_t n) { if (p) seen.assign(p, p + n); if (p && n == 20) { const int32_t v = 77; memcpy(p + 16, &v, 4); } };
    json r = c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "GiveGold" }, { "params_hex", "05000000" } });
    check("INV.01 a call on an object, its parameters and what came back", Ok(r) && Get(r, "/result", -9) == 0 && Str(r, "/message") == "ProcessEvent OK" && Called("queued GiveGold on Hero1") == 1
          && seen.size() == 20 && seen[0] == 5 && g_invokeSize == 20 && Get(r, "/parms_size", 0) == 20 && Str(r, "/result_hex") == "050000000000000000000000000000004D000000"
          && Str(r, "/instance_pick") == "address" && Str(r, "/instance_name") == "Hero1" && Str(r, "/instance_class_name") == "BP_Hero_C" && Str(r, "/instance_class_addr") == Hex(g["BP_Hero_C"])
          && Str(r, "/func_addr") == Hex(g["GiveGold"]) && Str(r, "/func_full") == "//Game/Hero/BP_Hero_C.GiveGold" && !Get(r, "/nonstatic_on_template", true) && !Has(r, "str_results"), Body(r).dump());
    r = c.Ask("invoke_function", { { "class_name", "Actor" }, { "func_name", "SetActorHiddenInGame" }, { "parms_size", 40 }, { "params_hex", "01" } });
    check("INV.02 on a class: a live object of it; more room is given when asked, never less", Str(r, "/instance_pick") == "live" && Str(r, "/instance_name") == "Hero0" && Get(r, "/parms_size", 0) == 40
          && Get(c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "GiveGold" }, { "parms_size", 4 } }), "/parms_size", 0) == 20, Body(r).dump());
    check("INV.25 its object parameters are made ready over the bytes that were sent, before the call", Joined().find("prepare GiveGold, first 5") < Joined().find("queued GiveGold"), Joined());
    r = c.Ask("invoke_function", { { "class_name", "BP_Boss_C" }, { "func_name", "SetActorHiddenInGame" } });
    check("INV.26 a class with nothing alive: its default object, warned of", Str(r, "/instance_name") == "Default__BP_Boss_C" && Str(r, "/instance_pick") == "class_default" && Get(r, "/nonstatic_on_template", false), Body(r).dump());
    {   // [INVOKE-CLASS-PATH-2027-01-01] Two loaded classes of one name, in two packages: only the path tells them apart.
        const uintptr_t boss = g["BP_Boss_C"];
        int32_t name = 0;
        memcpy(&name, B(boss) + Grimoire::OFF_UOBJECT_NAME, sizeof name);
        const std::string heroPath = Ubel::GetFullName(g["BP_Hero_C"]);
        Put32(boss, Grimoire::OFF_UOBJECT_NAME, FName("BP_Hero_C"));
        PutP(boss, DynOff::UOBJECT_OUTER, g["/Game/Map"]);
        const auto at = [&](const std::string& path) { return c.Ask("invoke_function", { { "class_name", "BP_Hero_C" }, { "class_path", path }, { "func_name", "SetActorHiddenInGame" } }); };
        const json other = at(Ubel::GetFullName(boss)), hero = at(heroPath), base = c.Ask("invoke_function", { { "class_name", "Actor" }, { "class_path", "/Script/Engine.Actor" }, { "func_name", "SetActorHiddenInGame" } });
        check("INV.38 the class at the path, not another of its name", Str(other, "/instance_name") == "Default__BP_Boss_C" && Str(other, "/instance_pick") == "class_default", Body(other).dump());
        check("INV.39 ...and the other one by its own path", Str(hero, "/instance_name") == "Hero0" && Str(hero, "/instance_pick") == "live", Body(hero).dump());
        check("INV.40 an object of a class below the one at the path", Str(base, "/instance_name") == "Hero0" && Str(base, "/instance_pick") == "live", Body(base).dump());
        Forget();
        const json gone = at("/Game/Gone.BP_Hero_C"), notClass = at("/Game/Map.Map");
        check("INV.41 no class at the path: nothing is called, and another of the name is not taken", Err(gone) == Renge::ClassPathNotFoundText("/Game/Gone.BP_Hero_C")
              && Err(notClass) == Renge::ClassPathNotFoundText("/Game/Map.Map") && Joined().find("queued") == std::string::npos, gone.dump() + notClass.dump() + Joined());
        Tot::RequestShutdown();
        const json cut = at(heroPath);
        Tot::ResetShutdown();
        check("INV.42 a look for the path that was cut short is not 'no class there'", Err(cut) == Renge::InstanceLookupCancelledText("BP_Hero_C"), cut.dump());
        Put32(boss, Grimoire::OFF_UOBJECT_NAME, name);
        PutP(boss, DynOff::UOBJECT_OUTER, g["/Game/Hero"]);
    }
    r = c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "Helper" }, { "direct_call", true } });
    check("INV.03 a call that needs no game thread, and no parameters", Ok(r) && Called("direct Helper on Hero1") == 1 && Get(r, "/parms_size", -1) == 0 && !Has(r, "result_hex"), Body(r).dump());

    Forget();
    for (const auto& [args, want] : std::vector<std::pair<json, std::string>>{
             { { { "instance_addr", h1 } }, "func_name is required" }, { { { "func_name", "Rename" } }, "Either instance_addr or class_name is required" },
             { { { "instance_addr", "junk" }, { "func_name", "Rename" } }, "Invalid instance_addr" }, { { { "class_name", "Nope" }, { "func_name", "Rename" } }, Renge::InstanceNotFoundText("Nope") },
             { { { "instance_addr", "0x10" }, { "func_name", "Rename" } }, "Failed to read class from instance 0x10" },
             { { { "instance_addr", h1 }, { "func_name", "Fly" } }, Renge::FunctionNotFoundText("Fly", "Hero1", "BP_Hero_C") },
             { { { "instance_addr", h1 }, { "func_name", "Rename" }, { "expect_class_addr", "junk" } }, "Invalid expect_class_addr" },
             { { { "instance_addr", h1 }, { "func_name", "Rename" }, { "expect_class_addr", Hex(g["Level"]) } }, Renge::InvokeTargetRefusalText(h1, "Level") },
             { { { "instance_addr", h1 }, { "func_name", "GiveGold" }, { "params_hex", "0" } }, "Invalid params hex (need an even-length hex string): 0" } }) {
        r = c.Ask("invoke_function", args);
        check("INV.04 a call that cannot be made says why, and is not made", Err(r) == want && Joined().find("queued") == std::string::npos, r.dump() + Joined());
    }
    check("INV.05 the class that was expected", Ok(c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "Helper" }, { "expect_class_addr", Hex(g["BP_Hero_C"]) } })));
    g_paramRefusal = "Giver is no actor";
    check("INV.06 an object parameter that cannot be passed", Err(c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "GiveGold" } })) == "Not invoked: Giver is no actor");
    g_paramRefusal.clear();

    // A string: the game reads what was written, and what it writes back comes as text.
    std::wstring wide;
    std::string narrow;
    bool readNarrow = false;
    int32_t num = 0, max = 0;
    static wchar_t old[] = L"Squire";
    const wchar_t* kept = nullptr;
    g_onInvoke = [&](uint8_t* p, uint32_t n) {
        if (!p || n < 32) return;
        uintptr_t d = 0;
        memcpy(&d, p, 8); memcpy(&num, p + 8, 4); memcpy(&max, p + 12, 4);
        kept = reinterpret_cast<const wchar_t*>(d);
        if (d && readNarrow) narrow = reinterpret_cast<const char*>(d);
        else if (d) wide = kept;
        const uintptr_t o = reinterpret_cast<uintptr_t>(old);
        const int32_t len = 7;
        memcpy(p + 16, &o, 8); memcpy(p + 24, &len, 4); memcpy(p + 28, &len, 4);
    };
    json call = { { "instance_addr", h1 }, { "func_name", "Rename" }, { "str_params", { { { "off", 0 }, { "text", "S\xC3\xAFr" } } } } };
    r = c.Ask("invoke_function", call);
    check("INV.07 a string goes in as the game's own kind and the one that comes out is read", wide == L"S\u00EFr" && num == 4 && max == 4 && Len(r, "str_results") == 1
          && Str(r, "/str_results/0/name") == "OldTitle" && Get(r, "/str_results/0/off", 0) == 16 && Str(r, "/str_results/0/text") == "Squire" && Get(r, "/str_results/0/read", false), Body(r).dump());
    call["str_params"] = { { { "off", 0 }, { "text", "Sir" }, { "wide", false } }, { { "off", 20 }, { "text", "past the end" } }, { { "off", -1 }, { "text", "before it" } } };
    readNarrow = true;
    r = c.Ask("invoke_function", call);
    readNarrow = false;
    check("INV.08 a narrow one; one that does not fit is left out", narrow == "Sir" && num == 4 && Ok(r) && Logged("out of range") == 2, Body(r).dump());
    call["str_params"] = { { { "off", 0 }, { "text", "Sir" } }, 9 };
    Forget();
    g_paramRefusal = "OldTitle is no object";
    check("INV.27 a refused parameter comes before any string is made", Err(c.Ask("invoke_function", call)) == "Not invoked: OldTitle is no object");
    g_paramRefusal.clear();
    check("INV.09 a string that is none refuses the call", Err(c.Ask("invoke_function", call)).rfind("Internal error", 0) == 0 && Joined().find("queued") == std::string::npos);
    call["str_params"] = { { { "off", 0 }, { "text", "Later" } } };
    g_invokeRc = -5;
    r = c.Ask("invoke_function", call);
    check("INV.10 a call the game has not made yet: its string stays, nothing is read back", Ok(r) && Get(r, "/result", 0) == -5 && Str(r, "/error").find("game-thread dispatch timeout") != std::string::npos
          && !Has(r, "message") && !Has(r, "str_results") && kept && std::wstring(kept) == L"Later", Body(r).dump());
    for (const auto& [rc, text] : std::vector<std::pair<int, const char*>>{ { -1, "invalid args" }, { -2, "vtable read failed" }, { -3, "rejected" }, { -4, "exception during call" },
                                                                            { -7, "never dispatched" }, { -8, "repeating worker invoke refused" }, { -99, "error code -99" } }) {
        g_invokeRc = rc;
        r = c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "Helper" } });
        check("INV.11 a call that failed says how", Ok(r) && Get(r, "/result", 0) == rc && Str(r, "/error").find(text) != std::string::npos && !Has(r, "message"), r.dump());
    }
    for (const int rc : { Stark::kInvokeHeldByOther, Stark::kInvokeNeedsGameThread, Stark::kInvokeDroppedOwnerLeft }) {
        g_invokeRc = rc;
        r = c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "Helper" } });
        check("INV.12 a call that never ran is no answer", Err(r).rfind("Not invoked", 0) == 0 && Get(r, "/code", 0) == (rc == Stark::kInvokeHeldByOther ? Grimoire::HOLD_HELD_BY_OTHER : rc), r.dump());
    }
    g_invokeRc = 0;
    g_ifFreeBlocker = 4242;
    Forget();
    r = c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "Helper" }, { "if_free", true } });
    check("INV.13 only if nobody else's is waiting", Get(r, "/code", 0) == Grimoire::HOLD_HELD_BY_OTHER && Str(r, "/hold") == Grimoire::HOLD_INVOKE_QUEUE && Has(r, "holder") && Joined().find("queued") == std::string::npos, r.dump());
    check("INV.14 ...and without that it does not ask", Ok(c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "Helper" } })));
    g_ifFreeBlocker = 0;

    const std::string cdo = Hex(g["Default__BP_Hero_C"]);
    r = c.Ask("invoke_function", { { "instance_addr", cdo }, { "func_name", "GiveGold" } });
    check("INV.15 a call on a class default that is not static runs, and is warned of", Ok(r) && Get(r, "/nonstatic_on_template", false) && Str(r, "/instance_template") == "class_default", Body(r).dump());
    r = c.Ask("invoke_function", { { "instance_addr", cdo }, { "func_name", "Helper" } });
    check("INV.16 ...a static one is what they are for", !Get(r, "/nonstatic_on_template", true) && Str(r, "/instance_template") == "class_default", Body(r).dump());

    Client bg;
    auto ask = [&](json a) { a["background"] = true; Forget(); return bg.Ask("invoke_function", a); };
    r = ask({ { "instance_addr", h1 }, { "func_name", "Helper" } });
    check("INV.17 a background client's plain call", Ok(r), r.dump());
    r = ask({ { "instance_addr", h1 }, { "func_name", "Helper" }, { "direct_call", true } });
    check("INV.18 ...never off the game thread", Get(r, "/code", 0) == Grimoire::INVOKE_REFUSED_FOR_BACKGROUND && Err(r).find("direct_call") != std::string::npos && Joined().find("direct") == std::string::npos, r.dump());
    Put32(g["Helper"], 0xB0, 0x04002401 | 0x40);
    r = ask({ { "instance_addr", h1 }, { "func_name", "Helper" } });
    check("INV.19 ...never a network call", Get(r, "/code", 0) == Grimoire::INVOKE_REFUSED_FOR_BACKGROUND && Err(r).find("network RPC") != std::string::npos && Joined().find("queued") == std::string::npos, r.dump());
    Put32(g["Helper"], 0xB0, 0x04002401);
    json grant = { { "instance_addr", h1 }, { "func_name", "Helper" }, { "grant", true }, { "expect_func_full", "//Game/Hero/BP_Hero_C.Helper" } };
    check("INV.20 under a grant: the function it names", Ok(ask(grant)));
    grant["expect_func_full"] = "//Game/Hero/BP_Hero_C.Rename";
    r = ask(grant);
    static_assert(Grimoire::INVOKE_REFUSED_UNDER_GRANT == -28, "the MCP server tells this refusal by its number");
    check("INV.21 ...and no other", Get(r, "/code", 0) == Grimoire::INVOKE_REFUSED_UNDER_GRANT && Str(r, "/func_full") == "//Game/Hero/BP_Hero_C.Helper" && Joined().find("queued") == std::string::npos, r.dump());
    grant = { { "instance_addr", h1 }, { "func_name", "GiveGold" }, { "grant", true }, { "expect_func_full", "//Game/Hero/BP_Hero_C.GiveGold" } };
    grant["instance_addr"] = cdo;
    r = ask(grant);
    check("INV.22 ...nor on a class default, unless it is static", Get(r, "/code", 0) == Grimoire::INVOKE_REFUSED_UNDER_GRANT && Err(r).find("class default") != std::string::npos, r.dump());
    grant["func_name"] = "Helper"; grant["expect_func_full"] = "//Game/Hero/BP_Hero_C.Helper";
    check("INV.23 ...a static one there is called", Ok(ask(grant)));
    const std::string mover = Hex(g["Mover0"]);
    r = ask({ { "instance_addr", mover }, { "func_name", "Delay" } });
    check("INV.28 a call that would have the engine call another later", Get(r, "/code", 0) == Grimoire::INVOKE_REFUSED_FOR_BACKGROUND && Err(r).find("is latent") != std::string::npos && Joined().empty(), r.dump() + Joined());
    r = ask({ { "instance_addr", mover }, { "func_name", "CallByName" } });
    check("INV.29 a call by name is the user's to allow each time", Ok(r), r.dump());
    r = ask({ { "instance_addr", mover }, { "func_name", "CallByName" }, { "grant", true }, { "expect_func_full", "//Script/Engine/ActorComponent.CallByName" } });
    check("INV.30 ...never a grant's", Get(r, "/code", 0) == Grimoire::INVOKE_REFUSED_UNDER_GRANT && Err(r).find("FunctionName") != std::string::npos && Joined().empty(), r.dump() + Joined());
    r = ask({ { "instance_addr", mover }, { "func_name", "EventGraph" }, { "grant", true }, { "expect_func_full", "//Script/Engine/ActorComponent.EventGraph" } });
    check("INV.31 ...nor an event graph, entered anywhere", Get(r, "/code", 0) == Grimoire::INVOKE_REFUSED_UNDER_GRANT && Err(r).find("event graph") != std::string::npos && Joined().empty(), r.dump() + Joined());
    for (const auto& [name, why] : std::vector<std::pair<const char*, const char*>>{ { "Opaque", "too deep to read whole" }, { "Broken", "implausible parameter 'Nothing'" } }) {
        r = ask({ { "instance_addr", mover }, { "func_name", name } });
        const bool plain = Ok(r);
        r = ask({ { "instance_addr", mover }, { "func_name", name }, { "grant", true }, { "expect_func_full", std::string("//Script/Engine/ActorComponent.") + name } });
        check("INV.32 parameters that cannot be read whole are not for a grant", plain && Get(r, "/code", 0) == Grimoire::INVOKE_REFUSED_UNDER_GRANT
              && Err(r).find(why) != std::string::npos && Joined().empty(), r.dump() + Joined());
    }
    // A function whose memory ends before its flags: whether it is a network call cannot be told.
    {
        auto* page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x2000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        DWORD old = 0;
        VirtualProtect(page + 0x1000, 0x1000, PAGE_NOACCESS, &old);
        const uintptr_t half = reinterpret_cast<uintptr_t>(page) + 0x1000 - 0xB0, cls = g["BP_Hero_C"], first = GetP(cls, DynOff::USTRUCT_CHILDREN);
        InitObj(half, g_metaFunction, "HalfGone", cls, 0);
        PutP(half, DynOff::UFIELD_NEXT, first);
        PutP(cls, DynOff::USTRUCT_CHILDREN, half);
        const json halfGone = { { "instance_addr", h1 }, { "func_name", "HalfGone" } };
        r = ask(halfGone);
        check("INV.34 a function whose flags do not read is not called for a background client", Get(r, "/code", 0) == Grimoire::INVOKE_REFUSED_FOR_BACKGROUND
              && Err(r).find("flags that could not be read") != std::string::npos && Joined().find("queued") == std::string::npos, r.dump() + Joined());
        check("INV.35 ...the user's own call is the user's", Ok(c.Ask("invoke_function", halfGone)));
        PutP(cls, DynOff::USTRUCT_CHILDREN, first);
        VirtualFree(page, 0, MEM_RELEASE);
    }
    // The camera's own function called as any other: what it turns on is the caller's. Another client that joined a
    // set_debug_camera earlier is told nothing of this call.
    {
        Client user(8001);
        const json toggle = { { "instance_addr", mover }, { "func_name", "ToggleDebugCamera" } };
        g_cameraJoinedBy = 8002;
        g_onInvoke = [&](uint8_t*, uint32_t) { g_camera = 1; };
        Forget();
        user.Ask("invoke_function", toggle);
        check("INV.33 a camera an ordinary call turned on is its caller's, whoever joined another ON",
              Get(HoldRow(c.Ask("get_holds"), "debug_camera"), "/holder/pid", 0u) == 8001 && g_cameraJoinedBy == 8002 && Joined().find("join asked") == std::string::npos, Joined());
        g_camera = 0;
        c.Ask("set_debug_camera", { { "enable", false } });
        g_onInvoke = nullptr;
        user.Ask("invoke_function", toggle);
        g_camera = 1;
        check("INV.34 ...also when the game turns it on only later", Get(HoldRow(c.Ask("get_holds"), "debug_camera"), "/holder/pid", 0u) == 8001);
        g_camera = 0;
        g_cameraJoinedBy = 0;
    }
    check("INV.24 a grant is nothing to the user's own client", Ok(c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "Helper" }, { "grant", true }, { "expect_func_full", "x" } })));
}

static void Tables() {
    blk("TABLE: a data table's rows");
    Game& g = Play();
    Client c;
    const std::string shop = Hex(g["Shop"]);
    json r = c.Ask("walk_datatable_rows", { { "addr", shop } });
    check("TABLE.01 its rows, their struct and where they are", Ok(r) && Get(r, "/row_count", 0) == 3 && Len(r, "rows") == 3 && Str(r, "/row_struct_name") == "ItemRow"
          && Str(r, "/row_struct_addr") == Hex(g["ItemRow"]) && Get(r, "/row_map_offset", 0) == 0x30 && Get(r, "/fname_size", 0) == 8 && Get(r, "/stride", 0) == 24
          && !Has(r, "enum_names_failed"), Body(r).dump());
    json row = RowOf(r["rows"], "row_name", "Sword");
    check("TABLE.02 a row's values, as an object's are", row.value("data_addr", "") == Hex(g["Sword"]) && row.value("sparse_index", -1) == 0 && Len(row, "fields") == 8
          && RowOf(row["fields"], "name", "Price").value("value", "") == "100" && RowOf(row["fields"], "name", "Label").value("str_value", "") == "Knight"
          && RowOf(row["fields"], "name", "Icon").value("ptr_name", "") == "Hero0" && RowOf(row["fields"], "name", "Tint").value("enum_name", "") == "EColor::Green", row.dump());
    check("TABLE.03 a removed row is not one, and the next keeps its own number", RowOf(r["rows"], "row_name", "Bow").value("sparse_index", -1) == 2);
    check("TABLE.04 a row without data says so", Str(r, "/rows/2/row_name") == "Key (null)" && Str(r, "/rows/2/data_addr") == "0x0" && Len(r["rows"][2], "fields") == 0, Body(r).dump());
    const json kind = RowOf(row["fields"], "name", "Kind");
    check("TABLE.09 an enum whose names are not known is still said to be one", kind.value("enum_addr", "") == Hex(g["EEmpty"]), row.dump());
    const json grade = RowOf(row["fields"], "name", "Grade");
    check("TABLE.10 an enum two bytes wide", grade.value("enum_name", "") == "EColor::Green" && grade.value("enum_value", -1) == 5, grade.dump());
    r = c.Ask("walk_datatable_rows", { { "addr", shop }, { "offset", 1 }, { "limit", 1 } });
    check("TABLE.05 a page of them; the count is of them all", Len(r, "rows") == 1 && Str(r, "/rows/0/row_name") == "Bow" && Get(r, "/row_count", 0) == 3, Body(r).dump());
    r = c.Ask("walk_datatable_rows", { { "addr", shop }, { "offset", 1 }, { "limit", kBig } });
    check("TABLE.06 ...to the end, whatever the limit", Len(r, "rows") == 2, Body(r).dump());
    check("TABLE.07 what is no table", Err(c.Ask("walk_datatable_rows", { { "addr", Hex(g["Hero0"]) } })) == "not a DataTable (class=BP_Hero_C)");
    PutP(g["Shop"], 0x28, 0);
    check("TABLE.08 a table with no row struct", Err(c.Ask("walk_datatable_rows", { { "addr", shop } })) == "RowStruct not found or null");
    PutP(g["Shop"], 0x28, g["ItemRow"]);
}

// A chest: an object with a field of every kind, made here so no other block has to count it.
static uintptr_t InnerOf(const char* type, const char* name, int32_t size, uintptr_t what = 0) {
    const uintptr_t p = Props({ { type, name, 0, size } });
    if (what) PutP(p, DynOff::FSTRUCTPROP_STRUCT, what);
    return p;
}
// { Data, Num, Max }.
static void PutArray(uintptr_t at, int off, uintptr_t data, int32_t num) { PutP(at, off, data); Put32(at, off + 8, num); Put32(at, off + 12, num); }
// A set or a map with three slots, the middle one free.
static void PutSparse(uintptr_t at, int off, uintptr_t data) {
    PutArray(at, off, data, 3);
    Put32(at, off + 0x10, 5); Put32(at, off + 0x28, 3); Put32(at, off + 0x2C, 128); Put32(at, off + 0x30, 1); Put32(at, off + 0x34, 1);
}
static void PutWeak(uintptr_t at, int off, uintptr_t obj, int32_t serial) { Put32(at, off, Ubel::GetIndex(obj)); Put32(at, off + 4, serial); }

static void Fields() {
    blk("FIELD: a field of every kind, long and short, and in a table's row");
    Game& g = Play();
    Client c;
    const uintptr_t h0 = g["Hero0"], h1 = g["Hero1"], game = g["/Game/Hero"], sStats = g["StatSet"], cActor = g["Actor"];
    constexpr int32_t kSerial = 7;
    Put32(reinterpret_cast<uintptr_t>(g.objects.items.get()), Ubel::GetIndex(h0) * 24 + 16, kSerial);

    const uintptr_t sLink = Obj(g_metaStruct, "ItemLink", game);
    PutP(sLink, DynOff::USTRUCT_CHILDPROPS, Props({ { "ObjectProperty", "To", 0, 8 }, { "IntProperty", "Weight", 8, 4 }, { "ByteProperty", "Hue", 12, 1 }, { "ByteProperty", "Dye", 13, 1 },
                                                    { "EnumProperty", "Sort", 14, 1 } }));
    PutP(g_field["To"], DynOff::FSTRUCTPROP_STRUCT, cActor);
    for (const char* hue : { "Hue", "Dye" }) PutP(g_field[hue], DynOff::FBYTEPROP_ENUM, g["EColor"]);
    PutP(g_field["Sort"], DynOff::FENUMPROP_ENUM, g["EEmpty"]);
    Put32(sLink, DynOff::USTRUCT_PROPSSIZE, 16);

    const uintptr_t cChest = Class("BP_Chest_C", g["Object"], Props({
        { "BoolProperty", "bOpen", 0x28, 1 }, { "BoolProperty", "bLocked", 0x29, 1 }, { "ByteProperty", "Tint", 0x2A, 1 },
        { "WeakObjectProperty", "Target", 0x30, 8 }, { "DelegateProperty", "OnOpen", 0x38, 24 },
        { "ArrayProperty", "Hooks", 0x60, 16 }, { "ArrayProperty", "Links", 0x70, 16 }, { "ArrayProperty", "Guests", 0x80, 16 },
        { "ArrayProperty", "Tints", 0x90, 16 }, { "ArrayProperty", "Assets", 0xA0, 16 }, { "MapProperty", "Prices", 0xB0, 0x50 },
        { "MapProperty", "Shares", 0x100, 0x50 }, { "SetProperty", "Keys", 0x150, 0x50 }, { "SetProperty", "Marks", 0x1A0, 0x50 },
        { "ArrayProperty", "Empty", 0x1F0, 16 }, { "OptionalProperty", "Maybe", 0x200, 12 }, { "MapProperty", "Bonds", 0x210, 0x50 },
        { "ArrayProperty", "Kinds", 0x260, 16 } }), 0x270, game);
    const uint8_t native[4] = { 1, 0, 1, 0xFF }, second[4] = { 1, 0, 2, 2 };
    memcpy(B(g_field["bOpen"]) + DynOff::FBOOLPROP_FIELDSIZE, native, 4);
    memcpy(B(g_field["bLocked"]) + DynOff::FBOOLPROP_FIELDSIZE, second, 4);
    PutP(g_field["Tint"], DynOff::FBYTEPROP_ENUM, g["EColor"]);
    PutP(g_field["Hooks"], DynOff::FARRAYPROP_INNER, InnerOf("DelegateProperty", "HooksItem", 24));
    PutP(g_field["Links"], DynOff::FARRAYPROP_INNER, InnerOf("StructProperty", "LinksItem", 16, sLink));
    PutP(g_field["Guests"], DynOff::FARRAYPROP_INNER, InnerOf("ObjectProperty", "GuestsItem", 8, cActor));
    PutP(g_field["Tints"], DynOff::FARRAYPROP_INNER, InnerOf("EnumProperty", "TintsItem", 1));
    PutP(g_field["TintsItem"], DynOff::FENUMPROP_ENUM, g["EColor"]);
    PutP(g_field["Kinds"], DynOff::FARRAYPROP_INNER, InnerOf("EnumProperty", "KindsItem", 1));
    PutP(g_field["KindsItem"], DynOff::FENUMPROP_ENUM, g["EEmpty"]);
    PutP(g_field["Assets"], DynOff::FARRAYPROP_INNER, InnerOf("SoftObjectProperty", "AssetsItem", 0x28, cActor));
    PutP(g_field["Prices"], DynOff::FSTRUCTPROP_STRUCT, InnerOf("NameProperty", "PricesKey", 8));
    PutP(g_field["Prices"], DynOff::FSTRUCTPROP_STRUCT + 8, InnerOf("IntProperty", "PricesValue", 4));
    PutP(g_field["Shares"], DynOff::FSTRUCTPROP_STRUCT, InnerOf("ObjectProperty", "SharesKey", 8, cActor));
    PutP(g_field["Shares"], DynOff::FSTRUCTPROP_STRUCT + 8, InnerOf("StructProperty", "SharesValue", 8, sStats));
    PutP(g_field["Bonds"], DynOff::FSTRUCTPROP_STRUCT, InnerOf("StructProperty", "BondsKey", 8, sStats));
    PutP(g_field["Bonds"], DynOff::FSTRUCTPROP_STRUCT + 8, InnerOf("ObjectProperty", "BondsValue", 8, cActor));
    PutP(g_field["Keys"], DynOff::FSTRUCTPROP_STRUCT, InnerOf("ObjectProperty", "KeysItem", 8, cActor));
    PutP(g_field["Marks"], DynOff::FSTRUCTPROP_STRUCT, InnerOf("StructProperty", "MarksItem", 8, sStats));
    PutP(g_field["Empty"], DynOff::FARRAYPROP_INNER, InnerOf("IntProperty", "EmptyItem", 4));
    PutP(g_field["Maybe"], DynOff::FSTRUCTPROP_STRUCT, InnerOf("WeakObjectProperty", "MaybeValue", 8, cActor));

    const uintptr_t chest = Blob(0x300);
    InitObj(chest, cChest, "Chest", game);
    g.Add("BP_Chest_C", cChest); g.Add("ItemLink", sLink); g.Add("Chest", chest);
    g.objects.Fill(g.all);
    Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
    Put32(reinterpret_cast<uintptr_t>(g.objects.items.get()), Ubel::GetIndex(h0) * 24 + 16, kSerial);

    B(chest)[0x28] = 1; B(chest)[0x29] = 0x04; B(chest)[0x2A] = 5;   // 0x04: another field's bit beside bLocked's
    PutWeak(chest, 0x30, h0, kSerial);
    PutWeak(chest, 0x40, h0, kSerial); Put32(chest, 0x48, FName("Opened"));   // after the 8-byte pad
    const uintptr_t hooks = Blob(48), links = Blob(32), guests = Blob(16), tints = Blob(8), assets = Blob(0x50);
    PutWeak(hooks, 8, h0, kSerial); Put32(hooks, 16, FName("Hooked"));
    PutArray(chest, 0x60, hooks, 2);
    PutP(links, 0, h1); Put32(links, 8, 30); Put32(links, 12, 5); Put32(links, 24, 40);
    PutArray(chest, 0x70, links, 2);
    PutP(guests, 0, h1);
    PutArray(chest, 0x80, guests, 2);
    B(tints)[0] = 5;
    PutArray(chest, 0x90, tints, 2);
    PutArray(chest, 0xA0, assets, 1);
    PutArray(chest, 0x260, tints, 1);
    const uintptr_t prices = Blob(24 * 3), shares = Blob(24 * 3), keys = Blob(16 * 3), marks = Blob(16 * 3), bonds = Blob(24 * 3);
    Put32(prices, 0, FName("Apple")); Put32(prices, 8, 3); Put32(prices, 40, FName("Pear")); Put32(prices, 48, 4);
    PutSparse(chest, 0xB0, prices);
    PutP(shares, 0, h0); PutF(shares, 8, 1.5f); Put32(shares, 12, 2);
    PutSparse(chest, 0x100, shares);
    PutP(keys, 0, h0);
    PutSparse(chest, 0x150, keys);
    PutF(marks, 0, 2.5f); Put32(marks, 4, 9);
    PutSparse(chest, 0x1A0, marks);
    PutWeak(chest, 0x200, h0, kSerial); B(chest)[0x208] = 1;
    PutF(bonds, 0, 1.0f); PutP(bonds, 8, h1);
    PutSparse(chest, 0x210, bonds);

    json r = c.Ask("search_properties", { { "query", "Prices" } });
    check("FIELD.00 a map with a removed entry counts what is in it", Str(r, "/results/0/preview") == "{Map: 2, Name\xe2\x86\x92Int}", Body(r).dump());
    r = c.Ask("search_properties", { { "query", "Keys" } });
    check("FIELD.00b ...and a set", Str(r, "/results/0/preview") == "{Set: 2}", Body(r).dump());
    r = c.Ask("walk_instance", { { "addr", Hex(chest) } });
    const json rows = r["fields"];
    auto field = [&](const char* name) { return RowOf(rows, "name", name); };
    // `want` is all of `got`, but for the keys every field has.
    auto is = [&](const char* label, const char* name, json want) {
        json got = field(name);
        for (const char* k : { "name", "type", "offset", "size", "hex" }) got.erase(k);
        check(label, got == want, got.dump() + "\n    want: " + want.dump());
    };
    const json hero = { { "ptr", Hex(h0) }, { "ptr_name", "Hero0" }, { "ptr_class", "BP_Hero_C" }, { "ptr_class_addr", Hex(g["BP_Hero_C"]) } };
    auto with = [](json a, const json& b) { a.update(b); return a; };
    const json colours = { { { "v", 0 }, { "n", "EColor::Red" } }, { { "v", 5 }, { "n", "EColor::Green" } } };
    is("FIELD.01 a whole-byte bool", "bOpen", { { "bool_native", true }, { "value", "true" } });
    is("FIELD.02 a packed one reads its own bit, not its neighbour's", "bLocked",
       { { "bool_bit", 1 }, { "bool_mask", 2 }, { "bool_byte_offset", 0 }, { "value", "false (bit 1, mask 0x02)" } });
    is("FIELD.03 a byte that is an enum", "Tint", { { "enum_addr", Hex(g["EColor"]) }, { "enum_entries", colours }, { "enum_name", "EColor::Green" },
                                                    { "enum_value", 5 }, { "value", "EColor::Green" } });
    is("FIELD.04 a weak pointer that leads somewhere", "Target", hero);
    is("FIELD.05 a delegate: what it calls, and how far in it starts", "OnOpen", with(hero, { { "delegate_pad", 8 }, { "value", "Hero0::Opened" } }));
    is("FIELD.06 an optional handle is one the exports must not follow as a pointer", "Maybe", with(hero, { { "ptr_via_handle", true }, { "value", "Hero0 (BP_Hero_C)" } }));

    auto array = [&](const char* name, const char* inner, int size, int count, uintptr_t data, json more) {
        json j = { { "count", count }, { "array_inner_type", inner }, { "array_elem_size", size }, { "array_inner_addr", Hex(g_field[std::string(name) + "Item"]) } };
        if (data) j["array_data_addr"] = Hex(data);
        j.update(more);
        return j;
    };
    is("FIELD.10 an array with nothing in it", "Empty", array("Empty", "IntProperty", 4, 0, 0, json::object()));
    is("FIELD.11 delegates: the pad is each element's, not the field's", "Hooks", array("Hooks", "DelegateProperty", 24, 2, hooks, { { "array_elem_delegate_pad", 8 }, { "elements", {
        { { "i", 0 }, { "v", "Hero0::Hooked" }, { "h", field("Hooks")["elements"][0]["h"] }, { "pa", Hex(h0) }, { "pn", "Hero0" }, { "pc", "BP_Hero_C" } },
        { { "i", 1 }, { "v", "(unbound)" }, { "h", field("Hooks")["elements"][1]["h"] } } } } }));
    // Each enum member says which enum it is; the names are sent once for the whole array, and not at all where unknown.
    auto hues = [&](const char* hue) { return json{ { { "n", "Hue" }, { "t", "ByteProperty" }, { "o", 12 }, { "s", 1 }, { "v", hue }, { "ea", Hex(g["EColor"]) } },
                                                    { { "n", "Dye" }, { "t", "ByteProperty" }, { "o", 13 }, { "s", 1 }, { "v", "EColor::Red" }, { "ea", Hex(g["EColor"]) } },
                                                    { { "n", "Sort" }, { "t", "EnumProperty" }, { "o", 14 }, { "s", 1 }, { "v", "0" }, { "ea", Hex(g["EEmpty"]) } } }; };
    auto plus = [](json a, const json& b) { for (const json& x : b) a.push_back(x); return a; };
    is("FIELD.12 structs: their members, and what a member leads to", "Links", array("Links", "StructProperty", 16, 2, links, { { "array_struct_type", "ItemLink" }, { "array_struct_class_addr", Hex(sLink) },
        { "member_enums", { { { "addr", Hex(g["EColor"]) }, { "entries", colours } } } }, { "elements", {
        { { "i", 0 }, { "v", "{To=Hero1, Weight=30, Hue=EColor::Green, Dye=EColor::Red, Sort=0}" }, { "h", field("Links")["elements"][0]["h"] }, { "sf", plus({
            { { "n", "To" }, { "t", "ObjectProperty" }, { "o", 0 }, { "s", 8 }, { "v", "Hero1" }, { "pa", Hex(h1) }, { "pn", "Hero1" }, { "pc", "BP_Hero_C" }, { "pca", Hex(g["BP_Hero_C"]) } },
            { { "n", "Weight" }, { "t", "IntProperty" }, { "o", 8 }, { "s", 4 }, { "v", "30" } } }, hues("EColor::Green")) } },
        { { "i", 1 }, { "v", "{To=null, Weight=40, Hue=EColor::Red, Dye=EColor::Red, Sort=0}" }, { "h", "00000000000000002800000000000000" }, { "sf", plus({
            { { "n", "To" }, { "t", "ObjectProperty" }, { "o", 0 }, { "s", 8 }, { "v", "null" } },
            { { "n", "Weight" }, { "t", "IntProperty" }, { "o", 8 }, { "s", 4 }, { "v", "40" } } }, hues("EColor::Red")) } } } } }));
    is("FIELD.13 objects, and none", "Guests", array("Guests", "ObjectProperty", 8, 2, guests, { { "elements", {
        { { "i", 0 }, { "v", "Hero1 (BP_Hero_C)" }, { "h", field("Guests")["elements"][0]["h"] }, { "pa", Hex(h1) }, { "pn", "Hero1" }, { "pc", "BP_Hero_C" } },
        { { "i", 1 }, { "v", "null" }, { "h", "0000000000000000" } } } } }));
    is("FIELD.14 enums: each one's name and number, a zero too, and all the names there are", "Tints", array("Tints", "EnumProperty", 1, 2, tints, { { "enum_addr", Hex(g["EColor"]) }, { "enum_entries", colours }, { "elements", {
        { { "i", 0 }, { "v", "EColor::Green" }, { "h", "05" }, { "en", "EColor::Green" }, { "rv", 5 } },
        { { "i", 1 }, { "v", "EColor::Red" }, { "h", "00" }, { "en", "EColor::Red" }, { "rv", 0 } } } } }));
    is("FIELD.15 asset paths: how an export finds the text in one", "Assets", array("Assets", "SoftObjectProperty", 40, 1, assets, { { "soft_fname_size", 8 }, { "soft_path_offset", 8 },
        { "soft_top_level_asset_path", true }, { "elements", { { { "i", 0 }, { "v", "(none)" }, { "h", std::string(32, '0') } } } } }));

    is("FIELD.16 an enum whose names are not known: the array still says it holds one", "Kinds", array("Kinds", "EnumProperty", 1, 1, tints, { { "enum_addr", Hex(g["EEmpty"]) },
        { "elements", { { { "i", 0 }, { "v", "5" }, { "h", "05" }, { "rv", 5 } } } } }));

    is("FIELD.20 a map: its pairs under their slots, a free one passed over", "Prices", { { "map_count", 2 }, { "map_key_type", "NameProperty" }, { "map_value_type", "IntProperty" }, { "map_key_size", 8 },
        { "map_value_size", 4 }, { "map_value_offset", 8 }, { "map_stride", 20 }, { "map_data_addr", Hex(prices) }, { "map_elements", {
        { { "i", 0 }, { "k", "Apple" }, { "kh", field("Prices")["map_elements"][0]["kh"] }, { "v", "3" }, { "vh", "03000000" } },
        { { "i", 2 }, { "k", "Pear" }, { "kh", field("Prices")["map_elements"][1]["kh"] }, { "v", "4" }, { "vh", "04000000" } } } } });
    const json objectBytes = field("Keys")["set_elements"][0]["kh"];
    const std::string none(16, '0');
    is("FIELD.21 from objects to structs", "Shares", { { "map_count", 2 }, { "map_key_type", "ObjectProperty" }, { "map_value_type", "StructProperty" }, { "map_key_size", 8 }, { "map_value_size", 8 },
        { "map_value_offset", 8 }, { "map_stride", 24 }, { "map_data_addr", Hex(shares) }, { "map_value_struct_addr", Hex(sStats) }, { "map_value_struct_type", "StatSet" }, { "map_elements", {
        { { "i", 0 }, { "k", "" }, { "kh", objectBytes }, { "kn", "Hero0" }, { "ka", Hex(h0) }, { "kc", "BP_Hero_C" }, { "v", "{Mana=1.5, Rank=2}" }, { "vh", "0000C03F02000000" } },
        { { "i", 2 }, { "k", "" }, { "kh", none }, { "v", "{Mana=0, Rank=0}" }, { "vh", none } } } } });
    is("FIELD.22 ...and from structs to objects", "Bonds", { { "map_count", 2 }, { "map_key_type", "StructProperty" }, { "map_value_type", "ObjectProperty" }, { "map_key_size", 8 }, { "map_value_size", 8 },
        { "map_value_offset", 8 }, { "map_stride", 24 }, { "map_data_addr", Hex(bonds) }, { "map_key_struct_addr", Hex(sStats) }, { "map_key_struct_type", "StatSet" }, { "map_elements", {
        { { "i", 0 }, { "k", "{Mana=1, Rank=0}" }, { "kh", "0000803F00000000" }, { "v", "" }, { "vh", field("Bonds")["map_elements"][0]["vh"] }, { "vn", "Hero1" }, { "va", Hex(h1) }, { "vc", "BP_Hero_C" } },
        { { "i", 2 }, { "k", "{Mana=0, Rank=0}" }, { "kh", none }, { "v", "" }, { "vh", none } } } } });
    is("FIELD.23 a set of objects", "Keys", { { "set_count", 2 }, { "set_elem_type", "ObjectProperty" }, { "set_elem_size", 8 }, { "set_stride", 16 }, { "set_data_addr", Hex(keys) }, { "set_elements", {
        { { "i", 0 }, { "k", "" }, { "kh", objectBytes }, { "kn", "Hero0" }, { "ka", Hex(h0) }, { "kc", "BP_Hero_C" } }, { { "i", 2 }, { "k", "" }, { "kh", none } } } } });
    is("FIELD.24 a set of structs", "Marks", { { "set_count", 2 }, { "set_elem_type", "StructProperty" }, { "set_elem_size", 8 }, { "set_stride", 16 }, { "set_data_addr", Hex(marks) },
        { "set_elem_struct_addr", Hex(sStats) }, { "set_elem_struct_type", "StatSet" }, { "set_elements", {
        { { "i", 0 }, { "k", "{Mana=2.5, Rank=9}" }, { "kh", "0000204009000000" } }, { { "i", 2 }, { "k", "{Mana=0, Rank=0}" }, { "kh", none } } } } });

    // The short form: the same, less what an export never reads.
    json want = rows;
    auto less = [](json& j, std::initializer_list<const char*> keys) { for (const char* k : keys) j.erase(k); };
    for (json& f : want) {
        less(f, { "hex", "value", "ptr_name", "bool_mask", "bool_byte_offset", "array_inner_addr", "enum_name", "enum_value", "str_value" });
        for (const char* k : { "elements", "map_elements", "set_elements" })
            if (f.contains(k)) for (json& e : f[k]) {
                less(e, { "h", "pn", "kh" });
                if (e.contains("sf")) for (json& s : e["sf"]) s.erase("v");
            }
    }
    const json lean = c.Ask("walk_instance", { { "addr", Hex(chest) }, { "lean", true } })["fields"];
    check("FIELD.30 the short form of each is the long one less what no export reads", lean == want, lean.dump() + "\n    want: " + want.dump());

    // The page that follows the first, element by element as the walk gave them.
    auto page = [&](const char* name, uintptr_t inner) {
        const json f = field(name);
        return c.Ask("read_array_elements", { { "addr", Hex(chest) }, { "field_offset", f["offset"] }, { "inner_type", f["array_inner_type"] }, { "elem_size", f["array_elem_size"] },
                                              { "inner_addr", Hex(inner) } });
    };
    r = page("Tints", g_field["TintsItem"]);
    check("FIELD.31 a page of enums, as the walk gave them", r["elements"] == field("Tints")["elements"] && Get(r, "/total", 0) == 2, Body(r).dump());

    // A table's row: a bit among others is that bit there too.
    r = c.Ask("walk_datatable_rows", { { "addr", Hex(g["Shop"]) } });
    const json sword = RowOf(r["rows"], "row_name", "Sword")["fields"], rare = RowOf(sword, "name", "bRare");
    check("FIELD.40 a packed bool in a table's row is its own bit", rare.value("value", "") == "false (bit 1, mask 0x02)" && rare.value("bool_bit", -1) == 1 && rare.value("bool_mask", 0) == 2
          && rare.value("hex", "") == "04", rare.dump());
    const json sold = RowOf(sword, "name", "bSold");
    check("FIELD.41 ...and a whole-byte one says it is", sold.value("value", "") == "true" && sold.value("bool_native", false), sold.dump());
}

static void Snapshots() {
    blk("SNAP: every number in the game, a page at a time");
    Game& g = Play();
    Client c;
    const int n = static_cast<int>(g.all.size());
    json r = c.Ask("begin_snapshot");
    check("SNAP.01 how many objects there are to read", Get(r, "/total", 0) == n, r.dump());
    r = c.Ask("snapshot_chunk", { { "limit", n } });
    json hero = RowOf(r["objects"], "name", "Hero1");
    check("SNAP.02 an object: what it is and its numbers", Get(r, "/total", 0) == n && Get(r, "/scanned", 0) == n && !Get(r, "/worker_faulted", true)
          && hero.value("index", -1) == Ubel::GetIndex(g["Hero1"]) && hero.value("addr", "") == Hex(g["Hero1"]) && hero.value("class", "") == "BP_Hero_C"
          && hero.value("outer_class", "") == "Level" && hero.value("path", "") == "//Game/Map/Map/PersistentLevel.Hero1", Body(r).dump());
    json f = RowOf(hero["fields"], "name", "Gold");
    check("SNAP.03 a number: where, its type, its bytes", f.value("off", 0) == 0x40 && f.value("type", "") == "IntProperty" && f.value("hex", "") == "0B000000"
          && !RowOf(hero["fields"], "name", "Health").empty() && RowOf(hero["fields"], "name", "Title").empty(), hero.dump());
    r = c.Ask("snapshot_chunk", { { "limit", n }, { "numeric_family", "FloatsOnly" } });
    hero = RowOf(r["objects"], "name", "Hero1");
    check("SNAP.04 one family of numbers", RowOf(hero["fields"], "name", "Gold").empty() && !RowOf(hero["fields"], "name", "Health").empty(), hero.dump());
    // What a page covers is what the next one starts after: together they cover everything once.
    std::map<int, int> seen;
    int at = 0, pages = 0;
    while (at < n && pages < 99) {
        r = c.Ask("snapshot_chunk", { { "offset", at }, { "limit", 7 } });
        for (const auto& o : r["objects"]) ++seen[o["index"].get<int>()];
        const int step = Get(r, "/scanned", 0);
        if (step <= 0) break;
        at += step;
        ++pages;
    }
    bool once = seen.count(Ubel::GetIndex(g["Hero0"])) && seen.count(Ubel::GetIndex(g["Hero2"]));
    for (const auto& [i, times] : seen) once = once && times == 1;
    check("SNAP.05 page after page, each object once", at == n && once, std::to_string(at) + " in " + std::to_string(pages));
    r = c.Ask("snapshot_chunk", { { "offset", 3 }, { "limit", kBig } });
    check("SNAP.06 ...to the end, whatever the limit", Get(r, "/scanned", 0) == n - 3 && !RowOf(r["objects"], "name", "Hero2").empty(), Body(r).dump().substr(0, 200));
    r = c.Ask("snapshot_chunk", { { "offset", n }, { "limit", 7 } });
    check("SNAP.07 past the end there is nothing", Ok(r) && Get(r, "/scanned", -1) == 0 && Len(r, "objects") == 0, Body(r).dump());
    {
        // More elements than one object's share of a capture.
        const std::vector<uintptr_t> was = g.all;
        const uintptr_t cVault = Class("BP_Vault_C", g["Actor"], Props({ { "ArrayProperty", "Coins", 0x40, 16 } }), 0x50, g["/Game/Hero"]);
        PutP(g_field["Coins"], DynOff::FARRAYPROP_INNER, Props({ { "IntProperty", "CoinsItem", 0, 4 } }));
        const uintptr_t vault = Obj(cVault, "Vault", g["PersistentLevel"]), coins = Blob(4 * 50001);
        PutP(vault, 0x40, coins);
        g.all.push_back(cVault); g.all.push_back(vault);
        g.objects.Fill(g.all);
        Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
        json got[2], capped;
        for (int over : { 0, 1 }) {
            Put32(vault, 0x48, 50000 + over); Put32(vault, 0x4C, 50000 + over);
            got[over] = c.Ask("snapshot_chunk", { { "limit", n + 2 }, { "array_cap", 60000 } }, 60000);
        }
        capped = c.Ask("snapshot_chunk", { { "limit", n + 2 }, { "array_cap", 3 } });
        g.all = was;
        g.objects.Fill(g.all);
        Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
        const json all = RowOf(got[0]["objects"], "name", "Vault"), cut = RowOf(got[1]["objects"], "name", "Vault");
        check("SNAP.09 an object with too many elements to read is marked, and counted", cut.value("arrays_cut", false) && Get(got[1], "/arrays_cut", 0) == 1
              && Len(cut["arrays"][0], "elements") == 50000, cut.dump().substr(0, 200) + " cut " + std::to_string(Get(got[1], "/arrays_cut", -1)));
        check("SNAP.10 ...and one that was read whole is not", !Has(all, "arrays_cut") && Get(got[0], "/arrays_cut", -1) == 0 && Len(all["arrays"][0], "elements") == 50000,
              all.dump().substr(0, 200) + " cut " + std::to_string(Get(got[0], "/arrays_cut", -1)));
        const json first = RowOf(capped["objects"], "name", "Vault");
        check("SNAP.10a one with an array longer than array_cap is marked, and counted", first.value("arrays_capped", false)
              && Get(capped, "/arrays_capped", 0) >= 1 && !Has(first, "arrays_cut") && Len(first["arrays"][0], "elements") == 3,
              first.dump().substr(0, 200) + " capped " + std::to_string(Get(capped, "/arrays_capped", -1)));
        check("SNAP.10b ...and one that fits is not", !Has(all, "arrays_capped") && Get(got[0], "/arrays_capped", -1) == 0,
              std::to_string(Get(got[0], "/arrays_capped", -1)));
    }
    {
        // Items: an array of { ItemID name, Count }, and one of plain { X, Y, Z }.
        const std::vector<uintptr_t> was = g.all;
        const uintptr_t sSlot = Obj(g_metaStruct, "BagSlot", g["/Game/Hero"]);
        PutP(sSlot, DynOff::USTRUCT_CHILDPROPS, Props({ { "NameProperty", "ItemID", 0, 8 }, { "IntProperty", "Count", 8, 4 } }));
        Put32(sSlot, DynOff::USTRUCT_PROPSSIZE, 12);
        const uintptr_t cBag = Class("BP_Chest_C", g["Actor"], Props({ { "ArrayProperty", "Slots", 0x40, 16 }, { "ArrayProperty", "Points", 0x50, 16 } }), 0x60, g["/Game/Hero"]);
        const uintptr_t slotItem = Props({ { "StructProperty", "SlotsItem", 0, 12 } }), pointItem = Props({ { "StructProperty", "PointsItem", 0, 12 } });
        PutP(slotItem, DynOff::FSTRUCTPROP_STRUCT, sSlot);
        PutP(pointItem, DynOff::FSTRUCTPROP_STRUCT, g["Vector"]);
        PutP(g_field["Slots"], DynOff::FARRAYPROP_INNER, slotItem);
        PutP(g_field["Points"], DynOff::FARRAYPROP_INNER, pointItem);
        const uintptr_t chest = Obj(cBag, "Chest", g["PersistentLevel"]), slots = Blob(24), points = Blob(12);
        const uintptr_t stone = Obj(Class("BP_Stone_C", g["Actor"], 0, 0x40, g["/Game/Hero"]), "Stone", g["PersistentLevel"]);
        Put32(slots, 0, FName("Potion")); Put32(slots, 8, 5); Put32(slots, 12, FName("Arrow")); Put32(slots, 20, 60);
        PutF(points, 0, 1.0f); PutF(points, 4, 2.0f); PutF(points, 8, 3.0f);
        PutP(chest, 0x40, slots); Put32(chest, 0x48, 2); Put32(chest, 0x4C, 2);
        PutP(chest, 0x50, points); Put32(chest, 0x58, 1); Put32(chest, 0x5C, 1);
        g.all.push_back(cBag); g.all.push_back(chest); g.all.push_back(stone);
        g.objects.Fill(g.all);
        Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
        c.Ask("begin_snapshot");
        r = c.Ask("snapshot_chunk", { { "limit", n + 3 } });
        Put32(chest, Grimoire::OFF_UOBJECT_NAME, FName("ChestB"));   // the address now holds another object
        c.Ask("begin_snapshot");
        const json again = c.Ask("snapshot_chunk", { { "limit", n + 2 } });
        g.all = was;
        g.objects.Fill(g.all);
        Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
        const json box = RowOf(r["objects"], "name", "Chest"), slotsRow = RowOf(box["arrays"], "field", "Slots"), pointsRow = RowOf(box["arrays"], "field", "Points");
        check("SNAP.11 the elements of an array of structs: which, by what key, with what numbers", Len(slotsRow, "elements") == 2
              && Get(slotsRow, "/elements/1/i", -1) == 1 && Str(slotsRow, "/elements/1/key_name") == "ItemID" && Str(slotsRow, "/elements/1/key_value") == "Arrow"
              && Str(slotsRow, "/elements/1/fields/0/name") == "Count" && Str(slotsRow, "/elements/1/fields/0/hex") == "3C000000", box.dump());
        check("SNAP.12 ...and one with no key says none", Len(pointsRow, "elements") == 1 && !Has(pointsRow["elements"][0], "key_name")
              && !Has(pointsRow["elements"][0], "key_value") && Str(pointsRow, "/elements/0/fields/2/name") == "Z", box.dump());
        check("SNAP.13 an object with no such array has no list", !Has(RowOf(r["objects"], "name", "Stone"), "arrays")
              && !RowOf(r["objects"], "name", "Stone").empty());
        check("SNAP.14 a new capture reads the names again", !RowOf(again["objects"], "name", "ChestB").empty() && RowOf(again["objects"], "name", "Chest").empty());
        check("SNAP.15 what it cost", Get(r, "/walk_ms", -1) >= 0 && Get(r, "/serialize_ms", -1) >= 0);
    }
    for (const char* cmd : { "begin_snapshot", "snapshot_chunk" })
        for (const char* bad : { "Int32", "Zz" })
            check("SNAP.08 a scope that is none", Err(c.Ask(cmd, { { "data_type", bad } })) == "snapshot data_type must be NumericNoByte or NumericAll", cmd);
}

// A call the game makes, as the ProcessEvent hook sees it: counted, traced on entry, then run, then traced on return.
__declspec(noinline) static void Fire(uintptr_t fn, uintptr_t obj, uint64_t ms, void* params = nullptr, const std::function<void()>& body = {}) {
    Linie::ArmHint hint;
    Linie::TraceToken tok;
    const uintptr_t sp = reinterpret_cast<uintptr_t>(_AddressOfReturnAddress()), p = reinterpret_cast<uintptr_t>(params);
    if (Linie::IsRecording()) Linie::RecordCall(fn, ms, &hint);
    if (Linie::IsTracing()) Linie::TraceEnter(fn, obj, sp, GetCurrentThreadId(), tok, p, hint);
    if (body) body();
    if (tok.traced) Linie::TraceReturn(tok, GetCurrentThreadId(), p);
}
static std::vector<uint8_t> Unbase64(const std::string& s) {
    std::vector<uint8_t> out;
    uint32_t acc = 0;
    int bits = 0;
    for (char ch : s) {
        const char* at = strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/", ch);
        if (ch == '=' || !at) break;
        acc = acc << 6 | static_cast<uint32_t>(at - "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/");
        if ((bits += 6) >= 8) out.push_back(static_cast<uint8_t>(acc >> (bits -= 8)));
    }
    return out;
}

static void Profiles() {
    blk("PROF: which functions the game called");
    Game& g = Play();
    Client c;
    json r = c.Ask("pe_profile_start");
    check("PROF.01 a recording starts, with the hook in", Get(r, "/recording", false) && Get(r, "/hook_active", false) && !Has(r, "hook_detail") && !Has(r, "trace")
          && Called("ensure hook") == 1, Body(r).dump());
    for (int i = 0; i < 20; ++i) Fire(g["SetActorHiddenInGame"], g["Hero0"], 1000 + 16 * i);
    Fire(g["GiveGold"], g["Hero1"], 1100);
    Fire(g["GiveGold"], g["Hero2"], 1900);
    Fire(g["Rename"], g["Hero2"], 1300);
    r = c.Ask("pe_profile_get");
    json row = r["functions"][0];
    check("PROF.02 the functions, the most called first", Get(r, "/recording", false) && Get(r, "/distinct_funcs", 0) == 3 && Get(r, "/total_calls", 0) == 23 && Len(r, "functions") == 3
          && row.value("func_name", "") == "SetActorHiddenInGame" && row.value("class_name", "") == "Actor" && row.value("func_addr", "") == Hex(g["SetActorHiddenInGame"])
          && row.value("count", 0) == 20 && row.value("num_parms", 0) == 1 && row.value("parms_size", 0) == 1 && row.value("function_flags", 0) == 0x401
          && row.value("mean_period_ms", 0.0) == 16.0 && row.value("gap_samples", 0) == 19 && row.value("cv", 1.0) == 0.0 && !row.value("is_widget", true)
          && Str(r, "/functions/1/func_name") == "GiveGold" && Get(r, "/unloaded_funcs", -1) == 0 && Get(r, "/unnamed_funcs", -1) == 0 && !Has(r, "per_frame_hidden"), Body(r).dump());
    const json give = RowOf(r["functions"], "func_name", "GiveGold");
    check("PROF.03 which was called first", Get(give, "/first_seq", 0) > Get(row, "/first_seq", 99) && give.value("count", 0) == 2, give.dump());
    r = c.Ask("pe_profile_get", { { "limit", 1 } });
    check("PROF.04 a page; the counts are of them all", Len(r, "functions") == 1 && Get(r, "/distinct_funcs", 0) == 3 && Get(r, "/total_calls", 0) == 23, Body(r).dump());

    // The class of one function is gone: its first call named it.
    const uintptr_t give0 = g["GiveGold"];
    const int32_t slot = Ubel::GetIndex(give0);
    memset(g.objects.items.get() + slot * 24, 0, 8);
    r = c.Ask("pe_profile_get");
    check("PROF.05 a function the game unloaded is counted, and not offered", Get(r, "/unloaded_funcs", 0) == 1 && Get(r, "/unloaded_calls", 0) == 2 && RowOf(r["functions"], "func_name", "GiveGold").empty(), Body(r).dump());
    r = c.Ask("pe_profile_get", { { "include_unloaded", true } });
    row = RowOf(r["functions"], "func_name", "GiveGold");
    check("PROF.06 ...unless asked for, and then marked", row.value("unloaded", false) && row.value("class_name", "") == "BP_Hero_C" && row.value("count", 0) == 2, Body(r).dump());
    memcpy(g.objects.items.get() + slot * 24, &give0, 8);

    r = c.Ask("pe_profile_stop");
    check("PROF.07 it stops, and its counts stay", !Get(r, "/recording", true) && !Has(r, "trace") && Get(c.Ask("pe_profile_get"), "/total_calls", 0) == 23
          && !Get(c.Ask("pe_profile_get"), "/recording", true), Body(r).dump());
    Fire(g["Rename"], g["Hero2"], 5000);
    check("PROF.08 what is called after it is not counted", Get(c.Ask("pe_profile_get"), "/total_calls", 0) == 23);
    r = c.Ask("pe_profile_start");
    check("PROF.09 a new one starts empty", Get(c.Ask("pe_profile_get"), "/distinct_funcs", -1) == 0);
    for (int i = 0; i < 20; ++i) Fire(g["SetActorHiddenInGame"], g["Hero0"], 1000 + 16 * i);
    Fire(g["GiveGold"], g["Hero1"], 1010);
    r = c.Ask("pe_profile_get", { { "skip_per_frame", true } });
    check("PROF.10 what runs every frame left out, and said", Get(r, "/per_frame_hidden", 0) == 1 && r["per_frame_funcs"] == json::array({ Hex(g["SetActorHiddenInGame"]) })
          && Len(r, "functions") == 1 && Str(r, "/functions/0/func_name") == "GiveGold" && Get(r, "/total_calls", 0) == 21, Body(r).dump());
    check("PROF.11 ...and marked when it is not", Get(c.Ask("pe_profile_get"), "/functions/0/per_frame", false));
    c.Ask("pe_profile_stop");

    g_hookActive = false; g_hookInstalls = false;
    for (const auto& [offset, says] : std::vector<std::pair<int, const char*>>{ { 0x260, "the hook is not installed" }, { Stark::kPeOffsetNotDetected, "detection is still ARMED" }, { Stark::kPeOffsetFailed, "detection FAILED" } }) {
        g_peOffset = offset;
        r = c.Ask("pe_profile_start");
        check("PROF.12 a hook that is not in, and why nothing will be counted", Get(r, "/recording", false) && !Get(r, "/hook_active", true) && Str(r, "/hook_detail").find(says) != std::string::npos, r.dump());
    }
    g_hookActive = true; g_hookInstalls = true; g_peOffset = 0x260;
    c.Ask("pe_profile_stop");
}

static void Traces() {
    blk("TRACE: the calls themselves, what they were given, and who made them");
    Game& g = Play();
    Client c;
    json r;
    auto start = [&](json trace) { return c.Ask("pe_profile_start", { { "trace", trace } }, 20000); };
    constexpr uint64_t kMB = 1ull << 20;
    for (uint64_t bad : { uint64_t(0), 16 * kMB, 33 * kMB, 1024 * kMB })
        check("TRACE.01 a buffer of a size that is none", Err(start({ { "bytes", bad } })) == "trace.bytes must be a power of two from 32 MB to 512 MB", std::to_string(bad));
    r = start({ { "bytes", 32 * kMB } });
    check("TRACE.02 a trace of every call", Get(r, "/trace/allocated", false) && Get(r, "/trace/tracing", false) && Get<uint64_t>(r, "/trace/bytes", 0) == 32 * kMB / 40 * 40
          && !Get(r, "/trace/scoped", true) && Get(r, "/trace/record_size", 0) == 40, Body(r).dump());
    const uint64_t gen = Get<uint64_t>(r, "/trace/gen", 0);
    r = c.Ask("pe_trace_get");
    check("TRACE.03 nothing is read from one still running", Get(r, "/count", -1) == 0 && Str(r, "/data").empty() && Get(r, "/tracing", false), Body(r).dump());
    Fire(g["GiveGold"], g["Hero1"], 1000, nullptr, [&] { Fire(g["Rename"], g["Hero2"], 1001); });
    r = c.Ask("pe_profile_stop");
    check("TRACE.04 stopped: each call in and out", Get(r, "/trace/written", 0) == 4 && !Get(r, "/trace/tracing", true) && Get(r, "/trace/quiesced", false), Body(r).dump());
    r = c.Ask("pe_trace_get");
    std::vector<uint8_t> raw = Unbase64(Str(r, "/data"));
    std::vector<Linie::TraceRecord> recs(raw.size() / sizeof(Linie::TraceRecord));
    memcpy(recs.data(), raw.data(), recs.size() * sizeof(Linie::TraceRecord));
    check("TRACE.05 its records, in order", Get(r, "/count", 0) == 4 && recs.size() == 4 && Get(r, "/next", 0) == 4 && recs[0].a == g["GiveGold"] && recs[0].b == g["Hero1"]
          && recs[1].a == g["Rename"] && recs[1].b == g["Hero2"], Body(r).dump());
    r = c.Ask("pe_trace_get", { { "from", 1 }, { "max", 2 } });
    check("TRACE.06 a page of them", Get(r, "/count", 0) == 2 && Get(r, "/next", 0) == 3 && Unbase64(Str(r, "/data")) == std::vector<uint8_t>(raw.begin() + 40, raw.begin() + 120), Body(r).dump());
    r = c.Ask("pe_trace_names");
    json row = RowOf(r["items"], "func_name", "GiveGold");
    check("TRACE.07 the functions it names", Get(r, "/total", 0) == 2 && Len(r, "items") == 2 && row.value("live", false) && row.value("class_name", "") == "BP_Hero_C"
          && row.value("addr", "") == Hex(g["GiveGold"]) && row.value("parms_size", 0) == 20 && Has(row, "code_addr") && !Has(row, "unloaded") && Get<uint64_t>(r, "/gen", 0) == gen, Body(r).dump());
    r = c.Ask("pe_trace_names", { { "kind", "objs" }, { "gen", gen } });
    row = RowOf(r["items"], "name", "Hero2");
    check("TRACE.08 ...and the objects", Get(r, "/total", 0) == 2 && row.value("live", false) && row.value("class_name", "") == "BP_Hero_C" && !Has(r, "stale"), Body(r).dump());
    r = c.Ask("pe_trace_names", { { "kind", "objs" }, { "offset", 1 }, { "limit", 9 } });
    check("TRACE.09 a page of them", Len(r, "items") == 1 && Get(r, "/total", 0) == 2 && Get(r, "/offset", 0) == 1, Body(r).dump());
    check("TRACE.10 another recording's names are not given as this one's", Get(c.Ask("pe_trace_names", { { "gen", gen + 1 } }), "/stale", false)
          && Err(c.Ask("pe_trace_names", { { "kind", "zz" } })) == "kind must be \"funcs\" or \"objs\"");
    r = c.Ask("pe_trace_release", { { "gen", gen + 1 } });
    check("TRACE.11 a release of another recording releases nothing", !Get(r, "/released", true) && Get(c.Ask("pe_trace_get"), "/count", 0) == 4);
    check("TRACE.12 ...of this one, its memory", Get(c.Ask("pe_trace_release", { { "gen", gen } }), "/released", false) && Get(c.Ask("pe_trace_get"), "/count", -1) == 0
          && !Get(c.Ask("pe_trace_get"), "/allocated", true) && Get(c.Ask("pe_trace_names"), "/total", -1) == 0);

    // Chosen by name: what one function was given, and who called it.
    auto key = [&](const char* fn, const char* cls) { return json::array({ json::array({ FName(fn), 0, FName(cls), 0 }) }); };
    const json give = { { "class", "BP_Hero_C" }, { "func", "GiveGold" }, { "keys", key("GiveGold", "BP_Hero_C") }, { "parms_size", 20 } };
    const json renamed = { { "class", "BP_Hero_C" }, { "func", "Rename" }, { "keys", key("Helper", "BP_Hero_C") } };
    check("TRACE.13 a snapshot buffer of a size that is none", Err(start({ { "bytes", 32 * kMB }, { "snapshots", { { "bytes", 3 * kMB }, { "funcs", { give } } } } }))
          == "trace.snapshots.bytes must be a power of two from 8 MB to 128 MB");
    r = start({ { "bytes", 32 * kMB }, { "ticked_names", { renamed } } });
    check("TRACE.14 a name no key stands for any more: no trace of every call instead", Err(r).rfind("None of the ticked functions", 0) == 0 && !Get(c.Ask("pe_trace_get"), "/allocated", true), r.dump());
    r = start({ { "bytes", 32 * kMB }, { "snapshots", { { "bytes", 8 * kMB }, { "funcs", { give, renamed } }, { "stacks", { { "depth", 4 }, { "funcs", { give } } } } } } });
    check("TRACE.15 the calls of one function, with what it is given and who calls", Get(r, "/trace/snap_only", false) && Get(r, "/trace/names/chosen", 0) == 1 && Get(r, "/trace/names/stacks", 0) == 1
          && Str(r, "/trace/names/refused/0/func") == "Rename" && Get(r, "/trace/snap/rings", 0) == 1 && Get(r, "/trace/stack/depth", 0) == 4, Body(r).dump());
    const uint64_t gen2 = Get<uint64_t>(r, "/trace/gen", 0);
    alignas(8) uint8_t params[20] = {};
    const int32_t amount = 5;
    const uintptr_t giver = g["Hero0"];
    memcpy(params, &amount, 4); memcpy(params + 8, &giver, 8);
    Fire(g["GiveGold"], g["Hero1"], 1000, params, [&] { const int32_t back = 77; memcpy(params + 16, &back, 4); });
    Fire(g["Rename"], g["Hero1"], 1001);
    r = c.Ask("pe_profile_stop", json::object(), 20000);
    check("TRACE.16 only those calls are in it", Get(r, "/trace/written", 0) == 2 && Get(r, "/trace/snap_rings/0/written", 0) == 2 && Len(r, "names") == 1, Body(r).dump());
    r = c.Ask("pe_snap_layouts", { { "gen", gen2 } });
    check("TRACE.17 what its parameters are", Get(r, "/total", 0) == 1 && Str(r, "/arms/0/func_name") == "GiveGold" && Str(r, "/arms/0/class_name") == "BP_Hero_C" && Get(r, "/arms/0/layout", -1) == 0 && Str(r, "/arms/0/state") == "read"
          && Str(r, "/layouts/0/params/1/name") == "Giver" && Str(r, "/layouts/0/params/2/kind") == "return" && Len(r, "layouts") == 1 && Get(r, "/next", 0) == 1, Body(r).dump());
    r = c.Ask("pe_snap_get", { { "ring", 0 }, { "gen", gen2 } });
    check("TRACE.18 what it was given, and what it gave back", Get(r, "/count", 0) == 2 && Str(r, "/items/0/phase") == "entry" && Str(r, "/items/1/phase") == "return" && Get(r, "/items/0/len", 0) == 20
          && Str(r, "/items/0/values/0/0") == "5" && Str(r, "/items/0/values/1/0") == "Hero0 (BP_Hero_C)" && Str(r, "/items/1/values/2/0") == "77"
          && Unbase64(Str(r, "/items/1/data")) == std::vector<uint8_t>(params, params + 20), Body(r).dump());
    r = c.Ask("pe_snap_get", { { "ring", 0 }, { "kind", "stack" }, { "gen", gen2 } }, 20000);
    check("TRACE.19 who called it", Str(r, "/kind") == "stack" && Get(r, "/count", 0) == 1 && Len(r["items"][0], "frames") >= 2 && Str(r, "/sites/0/module") == Self() && Get(r, "/sites/0/unwind", false)
          && Str(r, "/sites/0/fn") != "?" && Get(r, "/rings/0/depth", 0) == 4, Body(r).dump());
    for (const char* cmd : { "pe_snap_layouts", "pe_snap_get" }) {
        r = c.Ask(cmd, { { "gen", gen2 + 1 }, { "ring", 0 } });
        check("TRACE.20 another recording's are not given as this one's", Get(r, "/stale", false) && Get(r, "/count", -1) == 0, r.dump());
    }
    r = c.Ask("pe_snap_get", { { "ring", 0 }, { "from", 1 }, { "max", 1 } });
    check("TRACE.21 a page of them", Get(r, "/count", 0) == 1 && Get(r, "/next", 0) == 2 && Str(r, "/items/0/phase") == "return", Body(r).dump());
    check("TRACE.22 a ring that is not there", Get(c.Ask("pe_snap_get", { { "ring", 7 } }), "/count", -1) == 0 && Get(c.Ask("pe_snap_get"), "/count", -1) == 0);
    for (const char* kind : { "params", "stack" })
        check("TRACE.23 ...nor is one whose number does not fit", Get(c.Ask("pe_snap_get", { { "ring", 4294967296 }, { "kind", kind } }, 20000), "/count", -1) == 0, kind);
    c.Ask("pe_trace_release");

    // What refuses, or releases another recording, leaves this one whole: what its function takes is still read.
    const json chosen = { { "bytes", 32 * kMB }, { "snapshots", { { "bytes", 8 * kMB }, { "funcs", { give } } } } };
    const std::pair<const char*, std::function<json(uint64_t)>> others[] = {
        { "a release of another", [&](uint64_t gen) { return c.Ask("pe_trace_release", { { "gen", gen - 1 } }); } },
        { "a release of this one, still running", [&](uint64_t gen) { return c.Ask("pe_trace_release", { { "gen", gen } }); } },
        { "a Start with a size that is none", [&](uint64_t) { return start({ { "bytes", 1 } }); } },
        { "a Start with a size of another kind", [&](uint64_t) { return start({ { "bytes", "big" } }); } },
        { "a Start whose ticked functions are all gone", [&](uint64_t) { return start({ { "bytes", 32 * kMB }, { "ticked", { "0x10" } } }); } },
    };
    for (const auto& [what, other] : others) {
        r = start(chosen);
        const json said = other(Get<uint64_t>(r, "/trace/gen", 0));
        Fire(g["GiveGold"], g["Hero1"], 1000, params);
        r = c.Ask("pe_profile_stop", json::object(), 20000);
        const json layouts = c.Ask("pe_snap_layouts");
        check("TRACE.24 one that was refused, or is of another recording, leaves this one whole", !Get(said, "/released", false) && !Get(said, "/recording", false)
              && Get(r, "/trace/written", 0) == 2 && Str(layouts, "/arms/0/state") == "read" && Str(c.Ask("pe_snap_get", { { "ring", 0 } }), "/items/0/values/0/0") == "5",
              std::string(what) + ": " + said.dump() + Body(layouts).dump());
        c.Ask("pe_trace_release");
    }

    // Calls that outlived the trace's own ring, over several pages: each is counted on the page it is on.
    std::vector<uint8_t> large(2000);
    Put16(g["GiveGold"], 0xB6, 2000);
    json big = give;
    big["parms_size"] = 2000;
    const json tick = { { "class", "BP_Hero_C" }, { "func", "Rename" }, { "keys", key("Rename", "BP_Hero_C") } };
    const json many = { { "bytes", 8 * kMB }, { "per_ring_per_s", 1000000 }, { "total_per_s", 1000000 }, { "funcs", { big } } };
    r = start({ { "bytes", 32 * kMB }, { "ticked_names", { tick } }, { "snapshots", many } });
    Fire(g["GiveGold"], g["Hero1"], 1000, large.data(), [&] {
        for (int i = 0; i < 420000; ++i) Fire(g["Rename"], g["Hero2"], 1001);
        for (int i = 0; i < 600; ++i) Fire(g["GiveGold"], g["Hero2"], 1002, large.data());
    });
    c.Ask("pe_profile_stop", json::object(), 20000);
    int pages = 0, orphans = 0, got = 0;
    for (uint64_t from = 0; pages < 20; ++pages) {
        r = c.Ask("pe_snap_get", { { "ring", 0 }, { "from", from }, { "max", 4096 } }, 20000);
        orphans += Get(r, "/orphans", 0); got += Get(r, "/count", 0);
        const uint64_t next = Get<uint64_t>(r, "/next", 0);
        if (next <= from) break;
        from = next;
    }
    check("TRACE.25 a call the trace no longer has is counted once, whatever page it is on", pages >= 3 && got == 1200 && orphans == 2,
          std::to_string(pages) + " pages, " + std::to_string(got) + ", " + std::to_string(orphans) + Body(r).dump().substr(0, 600));
    Put16(g["GiveGold"], 0xB6, 20);
    c.Ask("pe_trace_release");
}

// ── whole replies ──────────────────────────────────────────────────────────────

// fern_pipe_replies.h holds what each of these requests answers, key by key: a key that goes missing, or a value that
// moves, is seen without a check of its own. An address is written as what is there ("@Hero0", "@Hero0+44"; "#1", "#2"
// for memory with no name, in the order met), and a time as "~". To write the file anew after a wanted change: run the
// block with FERN_PIPE_REPLIES=<path>, then read the difference -- it is the test's whole worth.
struct Named {
    std::map<uintptr_t, std::string> names;
    std::map<uintptr_t, int> met;
    explicit Named(const Game& g) {
        for (const auto& [n, a] : g_field) names[a] = "@field " + n;
        for (const auto& [n, a] : g.at) names[a] = "@" + n;
        names[reinterpret_cast<uintptr_t>(&g.worldSlot)] = "@GWorld";
        names[g.objects.Addr()] = "@GObjects";
    }
    static bool Mapped(uintptr_t a) {
        MEMORY_BASIC_INFORMATION m{};
        return a > 0xFFFF && VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof m) && m.State == MEM_COMMIT;
    }
    std::string Of(uintptr_t a) {
        auto it = names.upper_bound(a);
        if (it != names.begin()) {
            --it;
            if (it->first == a) return it->second;
            if (a - it->first < 0x90) { char b[24]; snprintf(b, sizeof b, "+%llX", (unsigned long long)(a - it->first)); return it->second + b; }
        }
        return "#" + std::to_string(met.emplace(a, static_cast<int>(met.size()) + 1).first->second);
    }
    void In(json& j, const std::string& key = {}) {
        if (j.is_object()) { for (auto& [k, v] : j.items()) In(v, k); return; }
        // A name's key: which numbers it has depends on what was named before it.
        if ((key == "key" || key == "fname_key") && j.is_array() && j.size() == 4) {
            j = Serie::GetString(j[2].get<int32_t>(), j[3].get<int32_t>()) + "::" + Serie::GetString(j[0].get<int32_t>(), j[1].get<int32_t>());
            return;
        }
        if (j.is_array()) { for (auto& v : j) In(v, key); return; }
        const bool time = key == "duration_ms" || key == "walk_ms" || key == "serialize_ms" || key == "total_ms" || key == "arm_ms" || key == "read_ms"
            || key == "spent_ticks" || key == "max_ticks" || key == "qpc_freq" || key == "gen";
        if ((j.is_number() && time) || key == "build_info" || key == "session_id") { j = "~"; return; }
        if (!j.is_string()) return;
        const std::string s = j.get<std::string>();
        uintptr_t a = 0;
        if (s.size() > 6 && s.compare(0, 2, "0x") == 0 && Renge::TryStrToAddr(s, a) && Mapped(a)) { j = Of(a); return; }
        // Bytes: eight that are an address, as they lie in memory or as a number is written.
        if (key == "h" || key == "hex" || key == "kh" || key == "vh") {
            std::string out;
            for (size_t i = 0; i < s.size();) {
                const std::string part = s.substr(i, 16);
                if (part.size() == 16 && part.find_first_not_of("0123456789ABCDEF") == std::string::npos) {
                    a = static_cast<uintptr_t>(strtoull(part.c_str(), nullptr, 16));
                    if (!Mapped(a)) a = _byteswap_uint64(a);
                    if (Mapped(a)) { out += "<" + Of(a) + ">"; i += 16; continue; }
                }
                const size_t next = std::min(s.size(), s[i] == ' ' ? i + 1 : std::min(s.find(' ', i), i + 16));
                out += s.substr(i, next - i);
                i = next;
            }
            j = out;
        }
    }
};
static std::map<std::string, std::string> g_wholeSeen;
static void whole(const char* label, const json& reply) {
    json got = Body(reply);
    Named(*g_game).In(got);
    g_wholeSeen[label] = got.dump(-1, ' ', false, json::error_handler_t::replace);
    json want;
    for (const auto& [name, text] : kWholeReplies) if (strcmp(name, label) == 0) want = json::parse(text, nullptr, false);
    if (got == want) { check(label, true); return; }
    std::string diff = want.is_null() ? "no such reply on file" : "";
    if (diff.empty()) for (const auto& d : json::diff(want, got)) diff += "\n    " + d.dump();
    check(label, false, diff);
}
static void WriteWhole() {
    char path[MAX_PATH] = {};
    size_t n = 0;
    if (getenv_s(&n, path, sizeof path, "FERN_PIPE_REPLIES") != 0 || !n) return;
    for (const auto& [name, text] : kWholeReplies) g_wholeSeen.emplace(name, text);   // a block that did not run keeps its own
    std::ofstream f(path, std::ios::binary);
    f << "#pragma once\n// Written by fern_pipe_test.cpp (whole replies: see `whole` there), read by eye. Not by hand.\n"
         "static constexpr std::pair<const char*, const char*> kWholeReplies[] = {\n";
    for (const auto& [name, text] : g_wholeSeen) {
        f << "    { \"" << name << "\",";
        // A string literal has a length limit; pieces side by side are one.
        for (size_t i = 0; i < text.size(); i += 8000) f << "\n      R\"~~(" << text.substr(i, 8000) << ")~~\"";
        f << " },\n";
    }
    f << "};\n";
}

static void Shapes() {
    blk("SHAPE: whole replies: classes, functions, arrays, instances, worlds");
    Game& g = Play();
    Client c;
    const std::vector<uintptr_t> was = g.all;
    const auto names = g.at;
    const uintptr_t game = g["/Game/Hero"], sStats = g["StatSet"], cActor = g["Actor"], cHero = g["BP_Hero_C"], eColor = g["EColor"], h1 = g["Hero1"];
    const uintptr_t sStrap = g.Add("Strap", Obj(g_metaStruct, "Strap", game));
    PutP(sStrap, DynOff::USTRUCT_CHILDPROPS, Props({ { "ObjectProperty", "Behind", 0, 8 }, { "IntProperty", "Buckles", 8, 4 } }));
    PutP(g_field["Behind"], DynOff::FSTRUCTPROP_STRUCT, cActor);
    Put32(sStrap, DynOff::USTRUCT_PROPSSIZE, 16);
    const uintptr_t cKit = g.Add("BP_Kit_C", Class("BP_Kit_C", cActor, Props({
        { "MapProperty", "Shades", 0x40, 0x50 }, { "MapProperty", "Shapes", 0x90, 0x50 }, { "MapProperty", "Bonds2", 0xE0, 0x50 }, { "MapProperty", "Casting", 0x130, 0x50 },
        { "SetProperty", "Hues", 0x180, 0x50 }, { "SetProperty", "Sheets", 0x1D0, 0x50 }, { "SetProperty", "Pals", 0x220, 0x50 }, { "SetProperty", "Roles", 0x270, 0x50 },
        { "ArrayProperty", "Paints", 0x2C0, 16 }, { "ArrayProperty", "Straps", 0x2D0, 16 }, { "ArrayProperty", "Crew", 0x2E0, 16 }, { "ArrayProperty", "Forms", 0x2F0, 16 },
        { "SoftClassProperty", "Form", 0x300, 0x28 }, { "IntProperty", "Rows", 0x328, 4 } }), 0x338, game));
    Put32(g_field["Rows"], DynOff::FPROPERTY_ELEMSIZE - 4, 4);
    auto inner = [](const char* type, const char* name, int32_t size, uintptr_t what, uintptr_t meta = 0) {
        const uintptr_t p = Props({ { type, name, 0, size } });
        PutP(p, strcmp(type, "EnumProperty") == 0 ? DynOff::FENUMPROP_ENUM : DynOff::FSTRUCTPROP_STRUCT, what);
        if (meta) PutP(p, DynOff::FSTRUCTPROP_STRUCT + 8, meta);
        return p;
    };
    auto pair = [](const char* map, uintptr_t key, uintptr_t value) {
        PutP(g_field[map], DynOff::FSTRUCTPROP_STRUCT, key);
        PutP(g_field[map], DynOff::FSTRUCTPROP_STRUCT + 8, value);
    };
    const uintptr_t cBoss = g["BP_Boss_C"];
    pair("Shades", inner("EnumProperty", "ShadesKey", 1, eColor), inner("EnumProperty", "ShadesValue", 1, g["EEmpty"]));
    pair("Shapes", inner("StructProperty", "ShapesKey", 8, sStats), inner("StructProperty", "ShapesValue", 16, sStrap));
    pair("Bonds2", inner("ObjectProperty", "Bonds2Key", 8, cActor), inner("ObjectProperty", "Bonds2Value", 8, cHero));
    pair("Casting", inner("ClassProperty", "CastingKey", 8, g_metaClass, cActor), inner("SoftClassProperty", "CastingValue", 0x28, g_metaClass, cHero));
    PutP(g_field["Hues"], DynOff::FSTRUCTPROP_STRUCT, inner("EnumProperty", "HuesItem", 1, eColor));
    PutP(g_field["Sheets"], DynOff::FSTRUCTPROP_STRUCT, inner("StructProperty", "SheetsItem", 8, sStats));
    PutP(g_field["Pals"], DynOff::FSTRUCTPROP_STRUCT, inner("ObjectProperty", "PalsItem", 8, cActor));
    PutP(g_field["Roles"], DynOff::FSTRUCTPROP_STRUCT, inner("ClassProperty", "RolesItem", 8, g_metaClass, cBoss));
    PutP(g_field["Paints"], DynOff::FARRAYPROP_INNER, inner("EnumProperty", "PaintsItem", 1, eColor));
    PutP(g_field["Straps"], DynOff::FARRAYPROP_INNER, inner("StructProperty", "StrapsItem", 16, sStrap));
    PutP(g_field["Crew"], DynOff::FARRAYPROP_INNER, inner("ObjectProperty", "CrewItem", 8, cActor));
    PutP(g_field["Forms"], DynOff::FARRAYPROP_INNER, inner("ClassProperty", "FormsItem", 8, g_metaClass, cHero));
    PutP(g_field["Form"], DynOff::FSTRUCTPROP_STRUCT, g_metaClass);
    PutP(g_field["Form"], DynOff::FSTRUCTPROP_STRUCT + 8, cActor);
    // A struct parameter, with a bool that is one bit of its byte.
    g.Add("Sell", Func("Sell", cKit, 0x04000401, Props({ { "StructProperty", "Item", 0, 0x28, 0x80 }, { "ObjectProperty", "Buyer", 0x28, 8, 0x80 }, { "IntProperty", "Left", 0x30, 4 } }), 2, 0x30));
    PutP(g_field["Item"], DynOff::FSTRUCTPROP_STRUCT, g["ItemRow"]);
    PutP(g_field["Buyer"], DynOff::FSTRUCTPROP_STRUCT, cActor);
    const uintptr_t kit = g.Add("Kit", Blob(0x400));
    InitObj(kit, cKit, "Kit", g["PersistentLevel"]);
    g.objects.Fill(g.all);
    Aura::InitWithExtendedLayout(g.objects.Addr(), 24);

    whole("SHAPE.01 a class with a field of every kind that names another type", c.Ask("walk_class", { { "addr", Hex(cKit) } }));
    whole("SHAPE.02 functions: a struct's members, a local that is no parameter", c.Ask("walk_functions", { { "addr", Hex(cKit) } }));
    whole("SHAPE.03 the enums", c.Ask("list_enums"));
    whole("SHAPE.04 an object", c.Ask("get_object", { { "addr", Hex(kit) } }));

    const uintptr_t crew = Blob(24), straps = Blob(32), paints = Blob(8);
    PutP(crew, 0, h1); PutP(crew, 16, g["Hero2"]);
    PutArray(kit, 0x2E0, crew, 3);
    PutP(straps, 0, h1); Put32(straps, 8, 30); Put32(straps, 24, 40);
    PutArray(kit, 0x2D0, straps, 2);
    B(paints)[0] = 5; B(paints)[2] = 9;
    PutArray(kit, 0x2C0, paints, 3);
    auto elems = [&](const char* name, int off, const char* type, int size, json more = json::object()) {
        json a = { { "addr", Hex(kit) }, { "field_offset", off }, { "inner_type", type }, { "elem_size", size }, { "inner_addr", Hex(g_field[name]) } };
        a.update(more);
        return c.Ask("read_array_elements", a);
    };
    whole("SHAPE.05 a page of objects", elems("CrewItem", 0x2E0, "ObjectProperty", 8));
    whole("SHAPE.06 ...its second", elems("CrewItem", 0x2E0, "ObjectProperty", 8, { { "offset", 2 }, { "limit", 5 } }));
    whole("SHAPE.07 a page of structs", elems("StrapsItem", 0x2D0, "StructProperty", 16));
    whole("SHAPE.08 a page of enums, one with no name", elems("PaintsItem", 0x2C0, "EnumProperty", 1));
    check("SHAPE.09 an element of 256 bytes is one, a longer is none", Err(elems("StrapsItem", 0x2D0, "StructProperty", 257)) == "elem_size too large (max 256)"
          && Ok(elems("StrapsItem", 0x2D0, "StructProperty", 256)));
    whole("SHAPE.10 an array that is not there", c.Ask("read_array_elements", { { "addr", "0x10" }, { "inner_type", "IntProperty" }, { "elem_size", 4 } }));

    whole("SHAPE.11 an object, all of it", c.Ask("walk_instance", { { "addr", Hex(h1) } }));
    whole("SHAPE.12 ...and what an export reads", c.Ask("walk_instance", { { "addr", Hex(h1) }, { "lean", true } }));
    whole("SHAPE.13 a class walked as a view of its fields", c.Ask("walk_instance", { { "addr", Hex(cActor) } }));
    whole("SHAPE.14 memory that is no object", c.Ask("walk_instance", { { "addr", Hex(Blob()) } }));
    whole("SHAPE.15 ...and none at all", c.Ask("walk_instance", { { "addr", "0x10" } }));
    // A class whose size cannot be: what the address holds now is not what it was.
    const uintptr_t cOdd = g.Add("Odd_C", Class("Odd_C", cActor, 0, 0x7FFFFFF0, game)), odd = g.Add("Odd", Obj(cOdd, "Odd", game));
    constexpr int32_t kHuge = Ubel::kMaxGapFillBytes + 8;
    const uintptr_t cHuge = g.Add("Huge_C", Class("Huge_C", cActor, 0, kHuge, game)), huge = g.Add("Huge", Blob(kHuge));
    InitObj(huge, cHuge, "Huge", game);
    whole("SHAPE.16 an object whose class cannot be", c.Ask("walk_instance", { { "addr", Hex(odd) } }));
    whole("SHAPE.17 one too large to look for what has no property", c.Ask("walk_instance", { { "addr", Hex(huge) }, { "fill_gaps", true } }));
    check("SHAPE.18 ...said only to who asked for that, and not in the short form", !Has(c.Ask("walk_instance", { { "addr", Hex(huge) } }), "gap_fill_skipped")
          && !Has(c.Ask("walk_instance", { { "addr", Hex(huge) }, { "fill_gaps", true }, { "lean", true } }), "gap_fill_skipped"));

    whole("SHAPE.20 the world", c.Ask("walk_world"));
    whole("SHAPE.21 ...a page of it", c.Ask("walk_world", { { "limit", 2 } }));
    whole("SHAPE.22 an object that is no world", c.Ask("walk_world", { { "addr", Hex(h1) } }));
    PutP(g["Map"], 0x30, 0);
    whole("SHAPE.23 a world with no level", c.Ask("walk_world"));
    PutP(g["Map"], 0x30, g["Level"]);
    whole("SHAPE.24 a level nothing is in", c.Ask("walk_world"));
    PutP(g["Map"], 0x30, g["PersistentLevel"]);
    {
        Tot::RequestShutdown();
        const json r = c.Ask("walk_world");
        Tot::ResetShutdown();
        whole("SHAPE.25 a look at the actors that was cut short", r);
    }
    whole("SHAPE.26 what is alive of a class", c.Ask("find_instances", { { "class_name", "BP_Hero_C" }, { "exact_match", true } }));
    whole("SHAPE.27 one, newest first", c.Ask("find_instances", { { "class_name", "Hero" }, { "limit", 1 }, { "newest_first", true } }));

    g.all = was;
    g.at = names;
    g.objects.Fill(g.all);
    Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
}

// Native code in the program's own image: rcx is the object. Eight writes and one more to +0x44, one to +0x40, which two
// flags share, a read of +0x48 and of nothing at +0x200.
#pragma section(".ftcode", read, execute)
// Outside ASan: a scan reads the whole section, and the bytes ASan would forbid after the array are in it.
__declspec(no_sanitize_address) __declspec(allocate(".ftcode")) static const uint8_t kNative[] = {
    0x89, 0x41, 0x44, 0x89, 0x41, 0x44, 0x89, 0x41, 0x44, 0x89, 0x41, 0x44, 0x89, 0x41, 0x44, 0x89, 0x41, 0x44, 0x89, 0x41, 0x44, 0x89, 0x41, 0x44,
    0x89, 0x41, 0x44, 0x88, 0x41, 0x40, 0x8B, 0x41, 0x48, 0x8B, 0x81, 0x00, 0x02, 0x00, 0x00, 0xC3 };

static void Links() {
    blk("LINK: whole replies: what holds an address, what refers to a field, where a pointer leads");
    Game& g = Play();
    Client c;
    const std::vector<uintptr_t> was = g.all;
    const auto names = g.at;
    const uintptr_t game = g["/Game/Hero"], cActor = g["Actor"], cObject = g["Object"], level = g["PersistentLevel"], h0 = g["Hero0"], h1 = g["Hero1"];

    // A nest: an array of boxes, each with an array and a map of its own.
    const uintptr_t sBox = g.Add("Box", Obj(g_metaStruct, "Box", game));
    PutP(sBox, DynOff::USTRUCT_CHILDPROPS, Props({ { "ArrayProperty", "Loads", 0, 16 }, { "MapProperty", "Tags", 0x10, 0x50 } }));
    Put32(sBox, DynOff::USTRUCT_PROPSSIZE, 0x60);
    PutP(g_field["Loads"], DynOff::FARRAYPROP_INNER, InnerOf("IntProperty", "LoadsItem", 4));
    PutP(g_field["Tags"], DynOff::FSTRUCTPROP_STRUCT, InnerOf("IntProperty", "TagsKey", 4));
    PutP(g_field["Tags"], DynOff::FSTRUCTPROP_STRUCT + 8, InnerOf("IntProperty", "TagsValue", 4));
    const uintptr_t cNest = g.Add("BP_Nest_C", Class("BP_Nest_C", cActor, Props({ { "ArrayProperty", "Boxes", 0x40, 16 }, { "ArrayProperty", "Guards", 0x50, 16 },
                                                                                  { "ArrayProperty", "Coins", 0x60, 16 } }), 0x70, game));
    PutP(g_field["Boxes"], DynOff::FARRAYPROP_INNER, InnerOf("StructProperty", "BoxesItem", 0x60, sBox));
    PutP(g_field["Guards"], DynOff::FARRAYPROP_INNER, InnerOf("ObjectProperty", "GuardsItem", 8, cActor));
    PutP(g_field["Coins"], DynOff::FARRAYPROP_INNER, InnerOf("IntProperty", "CoinsItem", 4));
    const uintptr_t nest = g.Add("Nest", Obj(cNest, "Nest", level));
    const uintptr_t boxes = g.at["Boxes data"] = Blob(0xC0), loads = g.at["Loads data"] = Blob(16), tags = g.at["Tags data"] = Blob(16 * 3),
                    guards = g.at["Guards data"] = Blob(16), coins = g.at["Coins data"] = Blob(16);
    PutArray(nest, 0x40, boxes, 2);
    PutArray(boxes, 0x60, loads, 3); Put32(boxes, 0x60 + 12, 4);
    PutSparse(boxes, 0x70, tags);
    PutP(guards, 8, h1);
    PutArray(nest, 0x50, guards, 2);
    PutArray(nest, 0x60, coins, 2); Put32(nest, 0x60 + 12, 4);

    // Gear: two flags in one byte, functions that name its fields in script, and one of native code.
    const uintptr_t cGear = g.Add("BP_Gear_C", Class("BP_Gear_C", cActor, Props({ { "BoolProperty", "bWorn", 0x40, 1 }, { "BoolProperty", "bBent", 0x40, 1 },
                                                                                  { "IntProperty", "Wear", 0x44, 4 }, { "IntProperty", "Tier", 0x48, 4 } }), 0x50, game));
    const uintptr_t wear = g_field["Wear"], tier = g_field["Tier"];
    auto script = [&](uintptr_t fn, std::vector<uint8_t> code) {
        const uintptr_t at = Blob(code.size() + 8);
        memcpy(B(at), code.data(), code.size());
        PutArray(fn, DynOff::USTRUCT_SCRIPT, at, static_cast<int32_t>(code.size()));
    };
    auto add = [](std::vector<uint8_t>& v, std::initializer_list<int> ops, uintptr_t p) {
        for (int op : ops) v.push_back(static_cast<uint8_t>(op));
        for (int i = 0; i < 8; ++i) v.push_back(static_cast<uint8_t>(p >> (i * 8)));
    };
    const uintptr_t fUse = g.Add("UseGear", Func("UseGear", cGear, 0x04000001)), fUber = g.Add("ExecuteUbergraph_Gear", Func("ExecuteUbergraph_Gear", cGear, 0x04000001)),
                    fHit = g.Add("OnHit", Func("OnHit", cGear, 0x04000001)), fNative = g.Add("Mend", Func("Mend", cGear, 0x04000401)), fEmpty = g.Add("Bare", Func("Bare", cGear, 0x04000001));
    const uintptr_t fEngine = g.Add("EngineUse", Func("EngineUse", cObject, 0x04000001));
    const uintptr_t fSet = g.Add("SetWear", Func("SetWear", cGear, 0x04000001)), fOther = g.Add("ReadOther", Func("ReadOther", cGear, 0x04000001));
    std::vector<uint8_t> code;
    add(code, { 0x0F }, wear); add(code, { 0x01 }, wear);        // Wear = ...
    add(code, { 0x01 }, wear); add(code, { 0x00 }, tier);        // ... Wear; and Tier as a local
    script(fUse, code);
    script(fEngine, code);
    code.clear();
    add(code, { 0x0F }, wear); add(code, { 0x01 }, wear);        // Wear = ..., and nothing else
    code.insert(code.end(), { 0x1D, 1, 0, 0, 0, 0x53 });
    script(fSet, code);
    code.clear();
    add(code, { 0x0B, 0x19, 0x00 }, tier);                       // a context: whose, how much to skip, the result's field, the field
    code.insert(code.end(), { 9, 0, 0 });
    add(code, { 0x00 }, wear); add(code, { 0x01 }, wear);
    script(fOther, code);
    code.assign(4, 0x0B);
    add(code, { 0x01 }, wear);
    script(fUber, code);
    code.clear();
    add(code, { 0x46 }, fUber);
    code.insert(code.end(), { 0x1D, 2, 0, 0, 0, 0x53 });
    script(fHit, code);
    const int funcWas = DynOff::UFUNCTION_FUNC;
    const bool detectedWas = DynOff::bUFunctionFuncDetected.load();
    DynOff::UFUNCTION_FUNC = 0xD8;
    DynOff::bUFunctionFuncDetected.store(true);
    PutP(fNative, 0xD8, reinterpret_cast<uintptr_t>(kNative));
    g.at["code"] = reinterpret_cast<uintptr_t>(kNative);

    // The engine, and what it holds.
    const uintptr_t cInstance = g.Add("GameInstance", Class("GameInstance", cObject, 0, 0x28, g["/Script/Engine"]));
    const uintptr_t cEngine = g.Add("GameEngine", Class("GameEngine", cObject, Props({ { "ObjectProperty", "GameViewport", 0x28, 8 }, { "ObjectProperty", "GameInstance", 0x30, 8 } }), 0x38, g["/Script/Engine"]));
    PutP(g_field["GameViewport"], DynOff::FSTRUCTPROP_STRUCT, cObject);
    PutP(g_field["GameInstance"], DynOff::FSTRUCTPROP_STRUCT, cInstance);
    const uintptr_t engine = g.Add("Engine0", Obj(cEngine, "Engine0", g["/Script/Engine"])), instance = g.Add("Instance0", Obj(cInstance, "Instance0", engine)),
                    viewport = g.Add("Viewport0", Obj(cObject, "Viewport0", engine));
    PutP(engine, 0x28, viewport);
    PutP(engine, 0x30, instance);
    auto pool = [&] { g.objects.Fill(g.all); Aura::InitWithExtendedLayout(g.objects.Addr(), 24); };
    pool();

    auto at = [&](uintptr_t a, json more = json::object()) { more["addr"] = Hex(a); return c.Ask("find_by_address", more); };
    // Of an address in a container alone: which object lies nearest before it is up to the heap.
    auto held = [&](uintptr_t a, json more) {
        const json r = Body(at(a, std::move(more)));
        return json{ { "ok", r["ok"] }, { "container_matches", r["container_matches"] }, { "container_scan", r["container_scan"] } };
    };
    whole("LINK.01 an address inside an object", at(h0 + 0x44));
    whole("LINK.02 past an object's end, the nearest is said to be that", at(nest + 0x100));
    whole("LINK.03 in an array", held(coins + 5, { { "scan_containers", true } }));
    whole("LINK.04 ...in the room it has left", held(coins + 12, { { "scan_containers", true } }));
    whole("LINK.05 in an array inside an array's struct", held(loads + 4, { { "scan_containers", true }, { "container_depth", 3 } }));
    check("LINK.37 ...how many the outer one holds", Get(at(loads + 4, { { "scan_containers", true }, { "container_depth", 3 } }), "/container_matches/0/count", 0) == 2);
    whole("LINK.06 ...in a map there, a value", held(tags + 32 + 4, { { "scan_containers", true }, { "container_depth", 3 } }));
    whole("LINK.07 ...in a slot that is free", held(tags + 16, { { "scan_containers", true }, { "container_depth", 3 } }));
    whole("LINK.08 ...and not looked for unless asked", held(loads + 4, { { "scan_containers", true } }));
    check("LINK.09 a depth of one is not a deep look", !Get(at(loads + 4, { { "scan_containers", true }, { "container_depth", 1 } }), "/container_scan/deep_scan", true));
    {
        Tot::RequestShutdown();
        const json r = at(loads + 4, { { "scan_containers", true }, { "container_depth", 3 } });
        Tot::ResetShutdown();
        check("LINK.10 a deep look that was cut short says so", Get(r, "/container_scan/deadline_hit", false) && Len(r, "container_matches") == 0, r.dump());
    }

    whole("LINK.11 who refers to an object: from an array, which element", c.Ask("find_refs_to_uobject", { { "addr", Hex(h1) } }));
    whole("LINK.12 what an object is made of", c.Ask("get_related_objects", { { "addr", Hex(h0) } }));
    whole("LINK.13 a field named in script", c.Ask("find_property_xrefs", { { "prop_addr", Hex(wear) } }));
    whole("LINK.14 ...the engine's functions too, one of them", c.Ask("find_property_xrefs", { { "prop_addr", Hex(wear) }, { "game_only", false }, { "max_results", 1 } }));
    whole("LINK.15 functions that take a class", c.Ask("find_functions_by_class", { { "class_addr", Hex(cActor) }, { "game_only", false } }));
    whole("LINK.16 what a script touches", c.Ask("walk_function_props", { { "func_addr", Hex(fUse) } }));
    // An assignment and a context name their field once more, ahead of the access; that is no access.
    json refs = c.Ask("find_property_xrefs", { { "prop_addr", Hex(wear) } });
    auto of = [](const json& r, const char* list, const char* key, const char* name) {
        for (const auto& e : Body(r).value(list, json::array())) if (e.value(key, "") == name) return e;
        return json();
    };
    json hit = of(refs, "xrefs", "func_name", "SetWear");
    check("LINK.34 a field that is only assigned is not read too", Get(hit, "/occurrences", 0) == 1 && Get(hit, "/write_count", 0) == 1 && Str(hit, "/kind") == "instance", hit.dump());
    hit = of(refs, "xrefs", "func_name", "ReadOther");
    check("LINK.35 another object's field is read once", Get(hit, "/occurrences", 0) == 1 && Get(hit, "/write_count", 1) == 0 && Str(hit, "/kind") == "instance", hit.dump());
    hit = of(c.Ask("walk_function_props", { { "func_addr", Hex(fOther) } }), "props", "name", "Wear");
    check("LINK.36 ...seen from the function too", Get(hit, "/occurrences", 0) == 1 && Str(hit, "/scope") == "instance", hit.dump());
    whole("LINK.17 what native code touches", c.Ask("walk_function_props", { { "func_addr", Hex(fNative) } }));
    {
        const json s = c.Ask("walk_function_script", { { "func_addr", Hex(fSet) } });
        check("LINK.38 a script as statements", Ok(s) && Str(s, "/method") == "bytecode" && Get(s, "/complete", false) && Get(s, "/total", 0) == 2 && Len(s, "lines") == 2
              && Str(s, "/lines/0/text") == "self.Wear = 1" && Str(s, "/lines/0/op") == "Let" && Get(s, "/lines/0/at", -1) == 0 && !Body(s)["lines"][0].contains("calls")
              && Str(s, "/func_name") == "SetWear" && Str(s, "/owner_class") == Ubel::GetName(cGear) && !Body(s).contains("stop"), Body(s).dump());
        const json w = c.Ask("walk_function_script", { { "func_addr", Hex(fSet) }, { "inline_temps", true } });
        check("LINK.41 ...and how many of them stand in another", !Body(s).contains("inlined") && Get(w, "/inlined", -1) == 0 && Get(w, "/total", 0) == 2, Body(w).dump());
        const json h = c.Ask("walk_function_script", { { "func_addr", Hex(fHit) }, { "limit", 1 } });
        check("LINK.39 ...one it does not know to the end, and where that was", Ok(h) && !Get(h, "/complete", true) && Get(h, "/stop_at", -1) > 0 && Str(h, "/stop") != "" && Len(h, "lines") == 0, Body(h).dump());
        check("LINK.40 a native function has none", Str(c.Ask("walk_function_script", { { "func_addr", Hex(fNative) } }), "/method") == "native" && Err(c.Ask("walk_function_script")) == "Missing func_addr");
    }
    whole("LINK.18 a Blueprint function with no script is not read as native", c.Ask("walk_function_props", { { "func_addr", Hex(fEmpty) } }));
    whole("LINK.19 where native code is", c.Ask("get_function_code_addr", { { "func_addr", Hex(fNative) } }));

    whole("LINK.20 the engine", c.Ask("resolve_game_engine"));
    whole("LINK.21 a path from it", c.Ask("find_path_from_gworld", { { "target", Hex(instance) }, { "root_kind", "engine" } }));
    PutP(engine, 0x28, 0);
    whole("LINK.22 no engine", c.Ask("resolve_game_engine"));
    whole("LINK.23 a path from the world", c.Ask("find_path_from_gworld", { { "target", Hex(h0 + 0x44) }, { "max_depth", 3 }, { "deep", true } }));
    whole("LINK.24 ...to an address deep in an object's containers", c.Ask("find_path_from_gworld", { { "target", Hex(loads + 4) }, { "container_depth", 3 } }));
    whole("LINK.25 ...not looked for unless asked", c.Ask("find_path_from_gworld", { { "target", Hex(loads + 4) } }));
    json path = c.Ask("find_path_from_gworld", { { "target", Hex(h0) }, { "object_addr", Hex(h1) } });
    path.erase("target_intra_offset");                           // how far apart the heap put them
    whole("LINK.26 an owner that does not hold the address is still the one asked for", path);
    const uintptr_t slot = g.worldSlot;
    g.worldSlot = 0;
    PutP(g["Map"], Grimoire::OFF_UOBJECT_CLASS, cObject);
    whole("LINK.27 no world", c.Ask("find_path_from_gworld", { { "target", Hex(h0) } }));
    whole("LINK.28 ...to walk either", c.Ask("walk_world"));
    {
        Tot::RequestShutdown();
        const json cut = c.Ask("find_path_from_gworld", { { "target", Hex(h0) } }), walk = c.Ask("walk_world");
        Tot::ResetShutdown();
        whole("LINK.29 a look for it that was cut short", cut);
        whole("LINK.30 ...before a walk", walk);
    }
    PutP(g["Map"], Grimoire::OFF_UOBJECT_CLASS, g["World"]);
    g.worldSlot = slot;

    g_target = {};
    g_target.resolved = true; g_target.world = g["Map"]; g_target.playerController = h1; g_target.playerPawn = g["Hero2"]; g_target.note = "picked";
    g_target.candidates.push_back({ h0, 38, "Hero0", "BP_Hero_C", 12, h1, "BP_Hero_C", "Owner", 0x38, "a name that says so" });
    whole("LINK.31 the target", c.Ask("get_current_target", { { "max_candidates", 5 } }));
    check("LINK.32 ...out of as many as asked for", Called("target 5") == 1);
    g_target = {};
    whole("LINK.33 no target", c.Ask("get_current_target"));

    whole("LINK.40 where the engine's fields are", c.Ask("get_offsets"));
    DynOff::bUseFProperty = false;
    whole("LINK.41 ...before there were FProperties", c.Ask("get_offsets"));
    DynOff::bUseFProperty = true;

    // Items that hold their object's address in two pieces.
    const Lineal::PackedConsts consts;
    for (size_t i = 0; i < g.all.size(); ++i) {
        uint64_t flags = 0;
        uint32_t low = 0;
        Lineal::Encode(g.all[i], consts, flags, low);
        memcpy(g.objects.items.get() + i * 24, &flags, 8);
        memcpy(g.objects.items.get() + i * 24 + 8, &low, 4);
    }
    whole("LINK.42 a packed item array: read when told how", c.Ask("set_packed_consts", { { "force", true }, { "align_bits", 3 }, { "ptr_mask_bits", "0x3FFF" }, { "serial_off", 12 } }));
    g_cachedGObjects = g.objects.Addr();
    auto chain = [&](uintptr_t a) { json r = c.Ask("get_ce_pointer_info", { { "addr", Hex(a) }, { "field_offset", 0x40 } }); r.erase("gobjects_rva"); r.erase("module"); return r; };
    whole("LINK.43 no pointer chain reaches a packed item's object", chain(h0));
    check("LINK.44 a mask given as a number", Ok(c.Ask("set_packed_consts", { { "ptr_mask_bits", 0x3FFF } })) && Str(c.Ask("set_packed_consts"), "/samples/0/name") == "Class");
    check("LINK.45 ...one that finds nothing", Str(c.Ask("set_packed_consts", { { "ptr_mask_bits", 0x4000 } }), "/samples/0/name") != "Class"
          && Str(c.Ask("set_packed_consts", { { "ptr_mask_bits", "0x3FFF" } }), "/samples/0/name") == "Class");
    check("LINK.46 ...and one that is none is refused", Err(c.Ask("set_packed_consts", { { "ptr_mask_bits", "wide" } })) == "Invalid ptr_mask_bits (need hex, optional 0x prefix): wide");
    for (const json& mask : { json(1.5), json(true), json(nullptr), json(-1), json::array({ 1 }) }) {
        const json no = c.Ask("set_packed_consts", { { "ptr_mask_bits", mask } });
        check("LINK.49 ...whatever it is that is no mask", Err(no) == "Invalid ptr_mask_bits (need hex, optional 0x prefix): " + mask.dump(), no.dump().substr(0, 200));
    }
    // The items themselves where a table of chunks would be.
    g.objects.Fill(g.all);
    const uintptr_t items = reinterpret_cast<uintptr_t>(g.objects.items.get()), table = reinterpret_cast<uintptr_t>(g.objects.table);
    memcpy(g.objects.header + 0x10, &items, 8);
    const int32_t many = Grimoire::OBJECTS_PER_CHUNK + 1;       // more than one chunk holds: a table would have a second
    memcpy(g.objects.header + 0x24, &many, 4);
    Aura::InitWithExtendedLayout(g.objects.Addr(), 0);
    check("LINK.47 setup: a flat array", Aura::IsFlat() && Aura::GetByIndex(1) == g.all[1], std::to_string(Aura::GetItemSize()));
    whole("LINK.48 no pointer chain through chunks for a flat array", chain(h0));
    memcpy(g.objects.header + 0x10, &table, 8);
    g_cachedGObjects = 0;

    DynOff::UFUNCTION_FUNC = funcWas;
    DynOff::bUFunctionFuncDetected.store(detectedWas);
    PutP(cObject, DynOff::USTRUCT_CHILDREN, GetP(fEngine, DynOff::UFIELD_NEXT));
    g.all = was;
    g.at = names;
    pool();
}

static void Hunts() {
    blk("HUNT: whole replies: value and group scans, their refines and views");
    Game& g = Play();
    Client c;
    auto scan = [&](json a) { return c.Ask("begin_value_scan", a); };
    auto sid = [](const json& r) { return Get<uint64_t>(r, "/session_id", 0); };
    auto refine = [&](uint64_t s, json a) { a["session_id"] = s; return c.Ask("refine_value_scan", a); };
    json r = scan({ { "data_type", "Int32" }, { "value", "11" }, { "page_size", 1 } });
    const uint64_t s = sid(r);
    whole("HUNT.01 a scan", r);
    whole("HUNT.02 ...its view", c.Ask("query_candidates", { { "session_id", s }, { "sort_key", "instance" }, { "filter", "hero1" } }));
    whole("HUNT.03 ...a refine", refine(s, { { "scan_type", "Unchanged" }, { "page_size", 1 } }));
    whole("HUNT.04 ...its end", c.Ask("end_value_scan", { { "session_id", s } }));
    check("HUNT.05 a page or a count below none is none", Len(scan({ { "data_type", "Int32" }, { "value", "11" }, { "page_size", -1 } }), "candidates") == 0);
    Put32(g["Hero0"], 0x6C, 31777);
    whole("HUNT.06 a number in bytes no property covers", scan({ { "data_type", "Int32" }, { "value", "31777" }, { "native_c", true } }));
    Put32(g["Hero0"], 0x6C, 0);

    r = scan({ { "data_type", "Int32" }, { "value", "11" } });
    const uint64_t s1 = sid(r);
    const json v = c.Ask("query_candidates", { { "session_id", s1 }, { "offset", -5 }, { "limit", -5 } });
    check("HUNT.07 a page before the first, of less than none", Ok(v) && Get(v, "/offset", -1) == 0 && Get(v, "/count", -1) == 0 && Get(v, "/total", 0) == 4, v.dump());
    r = refine(s1, { { "scan_type", "Exact" }, { "value", "11" }, { "page_size", -3 } });
    check("HUNT.08 ...of a refine", Get(r, "/total", 0) == 4 && Len(r, "candidates") == 0 && Get(r, "/page_size", -1) == 0, r.dump());
    check("HUNT.09 bounds the wrong way round hold nothing", Get(refine(s1, { { "scan_type", "Between" }, { "value", "12" }, { "value2", "x" } }), "/total", -1) == -1
          && Get(refine(s1, { { "scan_type", "Between" }, { "value", "11" }, { "value2", "11" } }), "/total", -1) == 4);

    // A number shown as another: how a game rounds decides which fields hold it.
    PutF(g["Hero0"], 0x30, 100.6f);
    auto rounds = [&](const char* mode, const char* value, const char* type = "Float") {
        return Get(scan({ { "data_type", type }, { "value", value }, { "rounding_mode", mode } }), "/total", -1);
    };
    check("HUNT.10 100.6 is 101, 100 or 101", rounds("Trunc", "100") == 1 + rounds("Round", "100") && rounds("Round", "101") == rounds("Ceil", "101") && rounds("Round", "101") == 1 + rounds("Trunc", "101")
          && rounds("Trunc", "100", "NumericNoByte") == 1 + rounds("Round", "100", "NumericNoByte"), std::to_string(rounds("Trunc", "100")) + " " + std::to_string(rounds("Round", "101")));
    for (const char* type : { "Float", "NumericNoByte" }) {
        const uint64_t f = sid(scan({ { "data_type", type }, { "value", "0" }, { "scan_type", "Bigger" } }));
        r = refine(f, { { "scan_type", "Exact" }, { "value", "100" }, { "rounding_mode", "Trunc" } });
        check("HUNT.11 ...of a refine", RowOf(r["candidates"], "instance_name", "Hero0").value("field_name", "") == "Health", std::string(type) + r.dump());
        r = refine(f, { { "scan_type", "Exact" }, { "value", "100" } });
        check("HUNT.12 ...round if it says nothing", Ok(r) && RowOf(r["candidates"], "instance_name", "Hero0").empty(), std::string(type) + r.dump());
    }
    PutF(g["Hero0"], 0x30, 100);

    // Each kind of value refined by a value, and by two.
    const uint64_t t = sid(scan({ { "data_type", "FString" }, { "value", "nigh" }, { "scan_type", "Contains" } }));
    whole("HUNT.13 text, by text", refine(t, { { "scan_type", "StartsWith" }, { "value", "knight" } }));
    check("HUNT.14 ...in its own case if asked", Get(refine(t, { { "scan_type", "Exact" }, { "value", "knight" }, { "case_sensitive", true } }), "/total", -1) == 0);
    const uint64_t vec = sid(scan({ { "data_type", "FVector" }, { "value", "1,2,3" }, { "value2", "1,2,6" }, { "scan_type", "Between" } }));
    r = refine(vec, { { "scan_type", "Between" }, { "value", "1,2,4" }, { "value2", "1,2,5" } });
    whole("HUNT.15 three numbers, by a range", r);
    whole("HUNT.16 ...by three", refine(vec, { { "scan_type", "Exact" }, { "value", "1,2,4" } }));
    check("HUNT.17 ...not by less", !Ok(refine(vec, { { "scan_type", "Exact" }, { "value", "1,2" } })) && !Ok(refine(vec, { { "scan_type", "Between" }, { "value", "1,2,4" }, { "value2", "1,2" } })));
    const uint64_t n = sid(scan({ { "data_type", "NumericNoByte" }, { "value", "0" }, { "scan_type", "Bigger" } }));
    whole("HUNT.18 a number of any width, by a range", refine(n, { { "scan_type", "Between" }, { "value", "10" }, { "value2", "12" } }));
    whole("HUNT.19 ...by a number", refine(n, { { "scan_type", "Exact" }, { "value", "11" } }));
    for (const auto& a : { json{ { "scan_type", "Exact" }, { "value", "x" } }, json{ { "scan_type", "Between" }, { "value", "1" }, { "value2", "x" } }, json{ { "scan_type", "Between" }, { "value", "1.2" }, { "value2", "" } } })
        check("HUNT.20 ...not by what is no number", Err(refine(n, a)) == "Invalid 'value' or 'value2' for session's data_type", a.dump());
    check("HUNT.21 a range is one either way round", Get(scan({ { "data_type", "NumericNoByte" }, { "scan_type", "Between" }, { "value", "12" }, { "value2", "10" } }), "/total", -1) == 6
          && Get(refine(n, { { "scan_type", "Between" }, { "value", "11" }, { "value2", "10" } }), "/total", -1) == 4);
    const uint64_t b = sid(scan({ { "data_type", "Bool" }, { "value", "1" } }));
    whole("HUNT.22 a bool", refine(b, { { "scan_type", "Unchanged" } }));

    auto group = [&](json values, json more = json::object()) { more["values"] = values; return c.Ask("begin_group_scan", more); };
    auto regroup = [&](uint64_t id, json values, int page = 1000) { return c.Ask("refine_group_scan", { { "session_id", id }, { "values", values }, { "page_size", page } }); };
    const json between = { { { "value", "9" }, { "value2", "11" }, { "scan_type", "Between" } }, { { "value", "99" }, { "scan_type", "Bigger" } } };
    r = group(between);
    const uint64_t gs = sid(r);
    whole("HUNT.30 a group scan", r);
    whole("HUNT.31 ...its view", c.Ask("query_group_candidates", { { "session_id", gs }, { "limit", 1 } }));
    whole("HUNT.32 ...what a slot found", c.Ask("query_group_slot_leaves", { { "session_id", gs }, { "instance_addr", Hex(g["Hero0"]) }, { "slot_index", 0 } }));
    whole("HUNT.33 ...a refine", regroup(gs, { { { "value", "10" }, { "value2", "10" }, { "scan_type", "Between" } }, { { "value", "" }, { "scan_type", "Unchanged" } } }));
    whole("HUNT.34 ...one with no range, after one that had", regroup(gs, { { { "value", "10" } }, { { "value", "100" } } }, 0));
    whole("HUNT.35 ...the view of that", c.Ask("query_group_candidates", { { "session_id", gs }, { "offset", -1 } }));
    check("HUNT.36 a page before the first, of less than none", Get(c.Ask("query_group_candidates", { { "session_id", gs }, { "offset", -1 }, { "limit", -1 } }), "/count", -1) == 0
          && Get(c.Ask("query_group_slot_leaves", { { "session_id", gs }, { "instance_addr", Hex(g["Hero0"]) }, { "slot_index", 0 }, { "offset", -1 }, { "limit", -1 } }), "/count", -1) == 0
          && Get(c.Ask("query_group_slot_leaves", { { "session_id", gs }, { "instance_addr", Hex(g["Hero0"]) }, { "slot_index", 0 }, { "offset", -1 } }), "/count", -1) == 1
          && Get(regroup(gs, { { { "value", "10" } }, { { "value", "100" } } }, -1), "/page_size", -1) == 0 && Get(group(between, { { "page_size", -1 } }), "/page_size", -1) == 0);
    for (const auto& bad : { json{ { { "value", "x" } }, { { "value", "1" } } }, json{ { { "value", "9" }, { "value2", "x" }, { "scan_type", "Between" } }, { { "value", "1" } } },
                             json{ { { "value", "9" }, { "scan_type", "Between" } }, { { "value", "1" } } } }) {
        check("HUNT.37 a slot's value that is none", !Ok(regroup(gs, bad)) && !Ok(group(bad)), bad.dump());
        check("HUNT.38 ...changes nothing", Get(c.Ask("query_group_candidates", { { "session_id", gs } }), "/total", -1) == 1);
    }
    check("HUNT.39 more than four values, and a part of a word", Err(group(json::array({ { { "value", "1" } }, { { "value", "2" } }, { { "value", "3" } }, { { "value", "4" } }, { { "value", "5" } } }))) == "group scan requires 2..4 values"
          && Ok(group(json::array({ { { "value", "1" } }, { { "value", "2" } }, { { "value", "3" } }, { { "value", "4" } } }))) && Err(c.Ask("begin_group_scan")) == "begin_group_scan requires a 'values' array"
          && !Ok(group({ { { "value", "1" }, { "scan_type", "Contains" } }, { { "value", "1" } } })) && !Ok(regroup(gs, { { { "value", "1" }, { "scan_type", "Contains" } }, { { "value", "1" } } })));
    PutF(g["Hero0"], 0x30, 100.6f);
    const auto of = [](const char* mode) { return json{ { { "value", "10" } }, { { "value", "100" }, { "rounding_mode", mode } } }; };
    check("HUNT.40 each slot rounds its own way", Get(group(of("Trunc")), "/total", -1) == 1 && Get(group(of("Round")), "/total", -1) == 0
          && Get(regroup(gs, of("Trunc")), "/total", -1) == 1 && Get(regroup(gs, of("Ceil")), "/total", -1) == 0);
    PutF(g["Hero0"], 0x30, 100);
    whole("HUNT.41 ...its end", c.Ask("end_group_scan", { { "session_id", gs } }));

    // One object, two of the same pair: each element of an array of structs is a find of its own.
    const std::vector<uintptr_t> was = g.all;
    const auto names = g.at;
    const uintptr_t cTroop = g.Add("BP_Troop_C", Class("BP_Troop_C", g["Actor"], Props({ { "ArrayProperty", "Ranks", 0x40, 16 } }), 0x50, g["/Game/Hero"]));
    PutP(g_field["Ranks"], DynOff::FARRAYPROP_INNER, InnerOf("StructProperty", "RanksItem", 8, g["StatSet"]));
    const uintptr_t troop = g.Add("Troop", Obj(cTroop, "Troop", g["PersistentLevel"])), ranks = g.at["Ranks data"] = Blob(24);
    for (int i = 0; i < 3; ++i) { PutF(ranks, i * 8, 321.5f + static_cast<float>(i)); Put32(ranks, i * 8 + 4, 4321); }
    PutArray(troop, 0x40, ranks, 3);
    g.objects.Fill(g.all);
    Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
    r = group({ { { "value", "320" }, { "scan_type", "Bigger" } }, { { "value", "4321" } } }, { { "deep", true } });
    const uint64_t ds = sid(r);
    whole("HUNT.50 a group in each element of an array", r);
    json q = { { "session_id", ds }, { "instance_addr", Hex(troop) }, { "slot_index", 1 }, { "leaf_addr", Hex(ranks + 12) } };
    whole("HUNT.51 the leaves of the element meant", c.Ask("query_group_slot_leaves", q));
    q["leaf_addr"] = Hex(ranks + 4);
    whole("HUNT.52 ...of another", c.Ask("query_group_slot_leaves", q));
    q["leaf_addr"] = Hex(ranks + 0x100);
    check("HUNT.53 ...of none of them is not guessed at", Err(c.Ask("query_group_slot_leaves", q)) == "stale_leaf_addr");
    q["leaf_addr"] = Hex(ranks + 12); q["slot_index"] = 2;
    check("HUNT.54 ...a slot past the last", !Ok(c.Ask("query_group_slot_leaves", q)));
    q.erase("leaf_addr"); q["slot_index"] = 1;
    check("HUNT.55 ...the first if none is named", Str(c.Ask("query_group_slot_leaves", q), "/leaves/0/addr") == Hex(ranks + 4));
    regroup(ds, { { { "value", "323" }, { "value2", "323" }, { "scan_type", "Between" } }, { { "value", "4321" } } });
    q["leaf_addr"] = Hex(ranks + 4);
    check("HUNT.56 ...the one left, when there is one", Str(c.Ask("query_group_slot_leaves", q), "/leaves/0/addr") == Hex(ranks + 12), c.Ask("query_group_slot_leaves", q).dump());
    g.all = was;
    g.at = names;
    g.objects.Fill(g.all);
    Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
}

static void Facts() {
    blk("FACT: whole replies: the engine's state, this process, enums, the world's own fields, searches");
    Game& g = Play();
    Client c;
    // Every value another: one in another's place shows.
    g_cachedGObjects = 0x1001; g_cachedGNames = 0x1002; g_cachedGEngine = 0x1003; g_cachedSparseDelegates = 0x1004;
    const uintptr_t world = g_cachedGWorld;
    g_cachedGWorld = 0x1005;
    g_cachedPublisherThumbprint = "AB12"; g_cachedVersionTooOld = true; g_cachedUObjectHeadShifted = true;
    const char** const text[] = { &g_cachedGObjectsMethod, &g_cachedGNamesMethod, &g_cachedGWorldMethod, &g_cachedGEngineMethod, &g_cachedSparseDelegatesMethod, &g_cachedGObjectsPatternId,
                                  &g_cachedGNamesPatternId, &g_cachedGWorldPatternId, &g_cachedGEnginePatternId, &g_cachedSparseDelegatesPatternId, &g_cachedGWorldAob, &g_cachedGWorldExport,
                                  &g_cachedGObjectsExport, &g_cachedGEngineAob, &g_cachedGEngineExport };
    static const char* const kText[] = { "m0", "m1", "m2", "m3", "m4", "p5", "p6", "p7", "p8", "p9", "a10", "e11", "e12", "a13", "e14" };
    const char* textWas[15];
    for (int i = 0; i < 15; ++i) { textWas[i] = *text[i]; *text[i] = kText[i]; }
    g_cachedGEngineAobPos = 21; g_cachedGEngineAobLen = 22;
    // This build's and this process's own are asked for by value.
    auto own = [&](json r) {
        for (const char* k : { "build_number", "build_git", "build_hash", "build_time", "module_base", "module_name", "pid", "process_creation_time", "load_mode" })
            if (r.contains(k)) r[k] = "own";
        return r;
    };
    const json p = c.Ask("get_pointers");
    whole("FACT.01 what the scan found", own(p));
    whole("FACT.02 ...to one that connects", own(c.Ask("init")));
    FILETIME born{}, x{}, y{}, z{};
    GetProcessTimes(GetCurrentProcess(), &born, &x, &y, &z);
    char hex[24];
    snprintf(hex, sizeof hex, "%llX", (static_cast<unsigned long long>(born.dwHighDateTime) << 32) | born.dwLowDateTime);
    check("FACT.03 which process, which start of it, and which build", Str(p, "/process_creation_time") == hex && Get(p, "/pid", 0u) == GetCurrentProcessId() && Str(p, "/module_name") == Self()
          && Str(p, "/module_base") == Hex(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))) && Get(p, "/build_number", -1) == BuildStamp::BuildNumber(), p.dump());
    for (int i = 0; i < 15; ++i) *text[i] = nullptr;
    g_cachedGObjectsMethod = g_cachedGNamesMethod = g_cachedGWorldMethod = g_cachedSparseDelegatesMethod = "aob";
    whole("FACT.04 what it did not find is said so, not left out", own(c.Ask("get_pointers")));
    for (int i = 0; i < 15; ++i) *text[i] = textWas[i];
    g_cachedGObjects = g_cachedGNames = g_cachedGEngine = g_cachedSparseDelegates = 0; g_cachedGWorld = world;
    g_cachedPublisherThumbprint = nullptr; g_cachedVersionTooOld = g_cachedUObjectHeadShifted = false; g_cachedGEngineAobPos = g_cachedGEngineAobLen = 0;
    for (const auto& [file, mode] : std::vector<std::pair<std::string, std::string>>{ { "version.dll", "proxy:version.dll" }, { "dinput8.dll", "proxy:dinput8.dll" },
             { "dxgi.dll", "proxy:dxgi.dll" }, { "winmm.dll", "proxy:winmm.dll" }, { "ue5dumper.dll", "injected" }, { "other.dll", "loaded:other.dll" }, { "", "unknown" } })
        check("FACT.05 how the dumper came into the game", LoadModeOf(file) == mode, LoadModeOf(file));

    // How busy it is.
    check("FACT.06 the figures start again", Ok(c.Ask("reset_diagnostics")) && Body(c.Ask("reset_diagnostics")).contains("ok"));
    c.Ask("get_object_count"); c.Ask("get_object_count"); c.Ask("walk_world");
    json d = c.Ask("get_diagnostics");
    json row = RowOf(d["commands"], "cmd", "get_object_count");
    const double avg = row.value("avg_ms", -1.0), most = row.value("max_ms", -1.0), sum = row.value("total_ms", -1.0), last = row.value("last_ms", -1.0);
    check("FACT.07 what each command took", row.value("count", 0) == 2 && sum > 0 && std::abs(avg * 2 - sum) < 1e-9 && most <= sum && most >= avg && last <= most && last > 0
          && std::abs((last + most) - sum) < 1e-9 + most, d.dump());
    double all = 0;
    for (const auto& e : d["commands"]) all += e.value("total_ms", 0.0);
    check("FACT.08 ...and all of them", Get(d, "/total_dispatches", 0) >= 4 && Get(d, "/total_busy_ms", 0.0) >= all - 1e-6 && Get(d, "/uptime_ms", 0) >= 0
          && (Get(d, "/uptime_ms", 0) == 0 || std::abs(Get(d, "/busy_percent", -1.0) - Get(d, "/total_busy_ms", 0.0) * 100 / Get(d, "/uptime_ms", 1)) < 1e-6), d.dump());
    PROCESS_MEMORY_COUNTERS_EX pm{};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pm), sizeof pm);
    DWORD handles = 0;
    GetProcessHandleCount(GetCurrentProcess(), &handles);
    auto around = [&](const char* k, double want) { const double v = Get(d, (std::string("/process/") + k).c_str(), -5.0); return v > want / 2 && v < want * 2; };
    check("FACT.09 what the process holds", around("private_bytes", static_cast<double>(pm.PrivateUsage)) && around("peak_working_set", static_cast<double>(pm.PeakWorkingSetSize)) && around("handle_count", handles)
          && around("working_set_bytes", static_cast<double>(pm.WorkingSetSize)) && Get(d, "/process/thread_count", 0) > 1 && Get(d, "/process/cpu_percent", -9.0) >= -1, d.dump());
    size_t entries = 0, fields = 0, bytes = 0, parked = 0, stopped = 0;
    Ubel::GetClassCacheStats(entries, fields, bytes);
    Ubel::GetParkedClassWalks(parked, stopped);
    check("FACT.10 the classes kept", entries > 0 && d["class_cache"] == json{ { "entries", entries }, { "max_entries", Ubel::kMaxWalkClassCacheEntries }, { "fields", fields }, { "approx_bytes", bytes },
          { "parked_walks", parked }, { "stopped_addresses", stopped } }, d["class_cache"].dump());
    check("FACT.11 how many commands are listed", Len(c.Ask("get_diagnostics", { { "limit", 1 } }), "commands") == 1 && Len(c.Ask("get_diagnostics", { { "limit", 0 } }), "commands") > 2
          && Len(c.Ask("get_diagnostics", { { "limit", -4 } }), "commands") > 2);
    whole("FACT.12 the game's thread", { { "ok", true }, { "game_thread", d["game_thread"] }, { "gobjects_count", d["gobjects_count"] } });
    g_sinceFire = 900; g_hookActive = false; Stark::g_live = Stark::GameThreadLiveness::Stalled;
    whole("FACT.13 ...stalled", { { "ok", true }, { "game_thread", c.Ask("get_diagnostics")["game_thread"] } });
    g_sinceFire = UINT64_MAX; Stark::g_live = Stark::GameThreadLiveness::Unknown;
    whole("FACT.14 ...never seen", { { "ok", true }, { "game_thread", c.Ask("get_diagnostics")["game_thread"] } });
    g_sinceFire = 10; g_hookActive = true; Stark::g_live = Stark::GameThreadLiveness::Responsive;

    whole("FACT.15 how many objects", c.Ask("get_object_count"));
    whole("FACT.16 the enums", c.Ask("list_enums"));
    {
        Tot::RequestShutdown();
        const json r = c.Ask("list_enums"), w = c.Ask("walk_world", { { "addr", Hex(g["Map"]) } });
        Tot::ResetShutdown();
        whole("FACT.17 ...cut short", r);
        whole("FACT.18 a level whose actors were not all looked for", w);
    }

    // A world whose fields were read wrong: what there is of it is written down for whoever looks into it.
    const std::vector<uintptr_t> was = g.all;
    const auto names = g.at;
    std::vector<Prop> many;
    static const char* const kMany[] = { "W0", "W1", "W2", "W3", "W4", "W5", "W6", "W7", "W8", "W9", "W10" };
    for (int i = 0; i < 11; ++i) many.push_back({ "IntProperty", kMany[i], 0x30 + i * 4, 4 });
    const uintptr_t cOdd = g.Add("OddWorld", Class("OddWorld", g["Object"], Props(many), 0x60, g["/Script/Engine"]));
    const uintptr_t odd = g.Add("Odd1", Obj(cOdd, "Odd1", g["/Game/Map"]));
    g.objects.Fill(g.all);
    Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
    { std::lock_guard<std::mutex> lk(g_mu); g_log.clear(); }
    whole("FACT.20 a world with no level field", c.Ask("walk_world", { { "addr", Hex(odd) } }));
    int fieldLines = 0, probes = 0;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        for (const auto& l : g_log) { fieldLines += l.find("  field[") != std::string::npos; probes += l.find("probe FField+0x28: compIdx=") != std::string::npos && l.find("'W0'") != std::string::npos; }
    }
    check("FACT.21 ...its first ten fields are logged, and where the first one's name was found", fieldLines == 10 && probes == 1, std::to_string(fieldLines) + " " + std::to_string(probes));
    PutP(odd, Grimoire::OFF_UOBJECT_CLASS, 0);
    check("FACT.22 ...nor a class", Err(c.Ask("walk_world", { { "addr", Hex(odd) } })) == "Cannot read UWorld class");
    PutP(odd, Grimoire::OFF_UOBJECT_CLASS, cOdd);

    // An actor with more components than are listed, one twice, one that is another's, one that is no component.
    const uintptr_t cMany = g.Add("BP_Many_C", Class("BP_Many_C", g["Actor"], Props({ { "ArrayProperty", "Parts", 0x40, 16 } }), 0x50, g["/Game/Hero"]));
    PutP(g_field["Parts"], DynOff::FARRAYPROP_INNER, InnerOf("ObjectProperty", "PartsItem", 8, g["Object"]));
    const uintptr_t actor = g.Add("Many", Obj(cMany, "Many", g["PersistentLevel"])), parts = Blob(8 * 72);
    int at = 0;
    PutP(parts, 8 * at++, g["Mover0"]);
    PutP(parts, 8 * at++, g.Add("Loose", Obj(g["Object"], "Loose", actor)));
    for (int i = 0; i < 65; ++i) {
        const uintptr_t part = g.Add(("Part" + std::to_string(i)).c_str(), Obj(g["ActorComponent"], "Part", actor));
        PutP(parts, 8 * at++, part);
        if (!i) PutP(parts, 8 * at++, part);
    }
    PutArray(actor, 0x40, parts, at);
    g.objects.Fill(g.all);
    Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
    const json w = c.Ask("walk_world", { { "addr", Hex(g["Map"]) } });
    row = RowOf(w["actors"], "name", "Many");
    check("FACT.23 an actor's own components, each once, sixty-four of them", row.contains("components") && row["components"].size() == 64 && row["components"][0].value("addr", "") == Hex(g["Part0"])
          && row["components"][1].value("addr", "") == Hex(g["Part1"]), row.dump().substr(0, 600));
    whole("FACT.24 a world's actors", c.Ask("walk_world", { { "addr", Hex(g["Map"]) }, { "limit", 2 } }));

    // A pool most of whose names cannot be read.
    auto lines = [&](const char* what) { std::lock_guard<std::mutex> lk(g_mu); int n = 0; for (const auto& l : g_log) n += l.find(what) != std::string::npos; return n; };
    auto poor = [&](int none, int32_t pad) {
        std::vector<uintptr_t> objs = g.all;
        const uintptr_t kind = Obj(g["Class"], "Object", 0), nameless = Obj(kind, "Object", 0);
        for (const uintptr_t o : { kind, nameless }) Put32(o, Grimoire::OFF_UOBJECT_NAME, 0x00FFFFFF);
        objs.insert(objs.end(), static_cast<size_t>(none), nameless);
        g.objects.Fill(objs, pad);
        Aura::InitWithExtendedLayout(g.objects.Addr(), 24);
        { std::lock_guard<std::mutex> lk(g_mu); g_log.clear(); }
        const json r = c.Ask("find_instances", { { "class_name", "BP_Hero_C" } });
        check("FACT.25 setup", Ok(r) && Get(r, "/non_null", 0) == none + pad + static_cast<int>(g.all.size()) && Get(r, "/named", -1) >= 0, r.dump().substr(0, 300));
        return lines("Low name resolution ratio");
    };
    const int objects = static_cast<int>(g.all.size());
    check("FACT.26 most names unread is looked into", poor(1001 - objects, 0) == 1);
    check("FACT.27 ...not in a pool too small to tell", poor(1000 - objects, 0) == 0);
    g.all = was;
    g.at = names;
    g.objects.Fill(g.all);
    Aura::InitWithExtendedLayout(g.objects.Addr(), 24);

    check("FACT.30 at least one instance, or property", Get(c.Ask("find_instances", { { "class_name", "BP_Hero_C" }, { "limit", 0 } }), "/total", 0) == 1
          && Get(c.Ask("search_properties", { { "query", "a" }, { "limit", 0 } }), "/total", 0) == 1 && Get(c.Ask("list_classes", { { "limit", 0 } }), "/total", 0) == 1);
    whole("FACT.31 properties by name and kind", c.Ask("search_properties", { { "query", "h" }, { "types", { "BoolProperty", "FloatProperty", 5 } }, { "game_only", false } }));
    whole("FACT.32 ...several names at once", c.Ask("search_properties_batch", { { "queries", { "hid", "gold", 7, "" } }, { "types", { "BoolProperty", "IntProperty", 5 } }, { "game_only", false } }));
    check("FACT.33 no list of names", Err(c.Ask("search_properties_batch")) == "Missing or empty 'queries' array" && Err(c.Ask("search_properties_batch", { { "queries", 5 } })) == "Missing or empty 'queries' array"
          && Err(c.Ask("walk_class_batch")) == "Missing or non-array 'addrs'" && !Ok(c.Ask("walk_instance_batch")));
    whole("FACT.34 the classes", c.Ask("list_classes", { { "limit", 3 } }));
    whole("FACT.35 the functions", c.Ask("list_all_functions", { { "limit", 2 } }));
    whole("FACT.36 classes that are noise", c.Ask("detect_noise_classes", { { "class_names", { "BP_Hero_C", 4, "PlayerCameraManager" } } }));
    check("FACT.37 a count that starts below none", Get(c.Ask("get_object_list", { { "offset", -1 }, { "limit", 1 }, { "include_index", true } }), "/objects/0/index", -1) == 0);
    for (int ms : { 99, 600001, -1 }) check("FACT.38 a wait too short or long", Err(c.Ask("set_invoke_timeout", { { "timeout_ms", ms } })).rfind("timeout_ms out of supported range", 0) == 0);
    for (int ms : { 100, 600000, 0 }) {
        const json r = c.Ask("set_invoke_timeout", { { "timeout_ms", ms }, { "persist", false } });
        check("FACT.39 the shortest wait, the longest, and the usual one", Ok(r) && Get(r, "/invoke_timeout_ms", 0) == (ms ? ms : Stark::kDefaultInvokeTimeoutMs) && !Get(r, "/persisted", true), r.dump());
    }
    whole("FACT.40 who holds what", c.Ask("get_holds"));
}

// Calls `body` from `depth` calls down.
#pragma optimize("", off)
__declspec(noinline) static int Down(int depth, const std::function<void()>& body) {
    int below = 1;
    if (depth > 0) below += Down(depth - 1, body);
    else body();
    return below;
}
// Each step of each family is a function of its own, so a stack of them is that many different places.
template <int N, int Family> __declspec(noinline) static int Rung(const std::function<void()>& body) {
    if constexpr (N == 0) { body(); return Family; }
    else return N + Rung<N - 1, Family>(body);
}
// The one place in the game that calls it, so who called is the same function each time.
__declspec(noinline) static void Dispatch(uintptr_t fn, uintptr_t obj, uint64_t ms, void* params) { Fire(fn, obj, ms, params); }
#pragma optimize("", on)

static void Rolls() {
    blk("ROLL: whole replies: recordings, their traces, and what was snapped");
    Game& g = Play();
    Client c;
    json r;
    const std::vector<uintptr_t> was = g.all;
    const auto names = g.at;
    const uintptr_t umg = g.Add("/Script/UMG", Obj(g_metaPackage, "/Script/UMG"));
    const uintptr_t cWidget = g.Add("UserWidget", Class("UserWidget", g["Object"], 0, 0x28, umg)), cMenu = g.Add("Menu_C", Class("Menu_C", cWidget, 0, 0x28, g["/Game/Hero"]));
    const uintptr_t onOpen = g.Add("OnOpen", Func("OnOpen", cMenu, 0x04000800)), onShut = g.Add("OnShut", Func("OnShut", cMenu, 0x04000800));
    auto renew = [&] { g.objects.Fill(g.all); Aura::InitWithExtendedLayout(g.objects.Addr(), 24); };
    renew();
    auto unload = [&](uintptr_t obj) { memset(g.objects.items.get() + Ubel::GetIndex(obj) * 24, 0, 8); };
    auto lines = [&](const char* what) { std::lock_guard<std::mutex> lk(g_mu); int n = 0; for (const auto& l : g_log) n += l.find(what) != std::string::npos; return n; };
    auto every = [&](uintptr_t fn, uint64_t from, uint64_t gap, int calls) { for (int i = 0; i < calls; ++i) Fire(fn, g["Hero0"], from + gap * i); };

    // What the table says of each function that fired.
    c.Ask("pe_profile_start");
    every(g["SetActorHiddenInGame"], 1000, 16, 60);
    every(g["Delay"], 1000, 500, 4);
    every(g["CallByName"], 1000, 40, 4);
    every(onOpen, 1100, 0, 1);
    every(onShut, 1101, 0, 2);
    every(g["GiveGold"], 1200, 7, 9);
    every(g["Rename"], 1210, 7, 8);
    every(g["Helper"], 1300, 5, 7);
    every(g["Opaque"], 1400, 5, 6);
    every(g["EColor"], 1450, 5, 5);   // an object the engine called as a function, of a class that is not Function itself
    for (int i = 0; i < 3; ++i) Fire(0x10, g["Hero0"], 1500);
    unload(g["GiveGold"]); unload(onShut);
    Put32(g["Rename"], Grimoire::OFF_UOBJECT_NAME, FName("Taken"));
    Put32(g["Helper"], Grimoire::OFF_UOBJECT_NAME, FName("Helper2"));
    every(g["Helper"], 1600, 5, 2);
    whole("ROLL.01 every function that fired", c.Ask("pe_profile_get", { { "include_unloaded", true } }));
    whole("ROLL.02 ...the ones of every frame left out, and those that are gone", c.Ask("pe_profile_get", { { "skip_per_frame", true }, { "limit", 3 } }));
    {
        Tot::RequestShutdown();
        r = c.Ask("pe_profile_get");
        Tot::ResetShutdown();
        check("ROLL.03 a table cut short says so", Get(r, "/truncated", false) && Len(r, "functions") == 0 && Get(r, "/distinct_funcs", 0) == 11, r.dump());
    }
    // What was ticked by address: only what is still what it was.
    auto start = [&](json trace) { return c.Ask("pe_profile_start", { { "trace", trace } }, 20000); };
    constexpr uint64_t kMB = 1ull << 20;
    whole("ROLL.04 a trace of ticked functions, without those of every frame", start({ { "bytes", 64 * kMB }, { "exclude_per_frame", true },
          { "ticked", { Hex(g["Delay"]), 5, "zz", "0x0", Hex(g["Rename"]), Hex(g["GiveGold"]) } } }));
    Put32(g["Rename"], Grimoire::OFF_UOBJECT_NAME, FName("Rename"));
    Put32(g["Helper"], Grimoire::OFF_UOBJECT_NAME, FName("Helper"));
    renew();
    Fire(g["Delay"], g["Hero0"], 1000, nullptr, [&] { Fire(g["Opaque"], g["Hero0"], 1001); Fire(g["SetActorHiddenInGame"], g["Hero0"], 1001); });
    every(g["Helper"], 1000, 1, 2);
    whole("ROLL.05 ...stopped", c.Ask("pe_profile_stop"));
    r = c.Ask("pe_trace_names");
    check("ROLL.06 ...holds them and what they call", Get(r, "/total", 0) == 2 && !RowOf(r["items"], "func_name", "Delay").empty() && !RowOf(r["items"], "func_name", "Opaque").empty(), Body(r).dump());
    r = start({ { "bytes", 512 * kMB }, { "ticked", 5 }, { "exclude_per_frame", false } });
    check("ROLL.07 the largest trace, of every call", Get<uint64_t>(r, "/trace/bytes", 0) == 512 * kMB / 40 * 40 && !Get(r, "/trace/scoped", true) && Get(r, "/trace/excluded", -1) == 0
          && !Has(r["trace"], "ticked_dropped") && !Has(r["trace"], "names"), Body(r).dump());
    c.Ask("pe_profile_start");
    check("ROLL.08 a recording without a trace leaves none behind", !Get(c.Ask("pe_trace_get"), "/allocated", true));
    r = start(5);
    check("ROLL.09 ...nor asks for one with what is no trace", Get(r, "/recording", false) && !Has(r, "trace"), r.dump());

    // What the log says of functions that look like timers: twelve by name, however many there are.
    std::vector<uintptr_t> timers;
    for (int i = 0; i < 14; ++i) timers.push_back(g.Add(("Timer" + std::to_string(i)).c_str(), Func(("Timer" + std::to_string(i)).c_str(), g["Actor"])));
    renew();
    for (uintptr_t t : timers) every(t, 1000, 30000, 4);
    every(g["Delay"], 1000, 30001, 4);
    every(g["CallByName"], 1000, 30000, 3);
    every(g["Helper"], 1000, 40, 4);
    { std::lock_guard<std::mutex> lk(g_mu); g_log.clear(); }
    c.Ask("pe_profile_get");
    {
        std::lock_guard<std::mutex> lk(g_mu);
        std::string line;
        int named = 0;
        for (const auto& l : g_log) if (l.find("periodic-looking") != std::string::npos) line = l;
        for (size_t at = line.find("~30000ms cv=0.00 x3"); at != std::string::npos; at = line.find("~30000ms cv=0.00 x3", at + 1)) ++named;
        check("ROLL.10 timers in the log", line.find("; 14 periodic-looking [") != std::string::npos && named == 12 && line.find("Actor::Timer") != std::string::npos, line);
    }

    // By name: what no key names, and what each limit was.
    auto keys = [&](const char* fn, const char* cls) { return json::array({ FName(fn), 0, FName(cls), 0 }); };
    auto item = [&](const char* fn, const char* cls, int size = 0) { return json{ { "class", cls }, { "func", fn }, { "keys", { keys(fn, cls) } }, { "parms_size", size } }; };
    const json junk[] = { 5, { { "class", "BP_Hero_C" } }, { { "class", "BP_Hero_C" }, { "func", "NoKeys" } }, { { "class", "BP_Hero_C" }, { "func", "Rename" }, { "keys", 5 } },
                          { { "class", "BP_Hero_C" }, { "func", "Rename" }, { "keys", { 5, { 1, 2, 3 }, { 1, 2, 3, "x" }, { FName("Rename"), 0, FName("BP_Hero_C"), 0, 0 }, keys("Helper", "BP_Hero_C") } } } };
    auto among = [&](json good) { json list = json::array(); for (const auto& j : junk) list.push_back(j); list.push_back(std::move(good)); return list; };
    json two = item("GiveGold", "BP_Hero_C", 20);
    two["keys"].push_back(5);
    whole("ROLL.20 followed by name", start({ { "bytes", 32 * kMB }, { "ticked_names", among(item("Delay", "ActorComponent")) }, { "ticked", { Hex(g["Helper"]) } } }));
    every(g["Helper"], 1000, 1, 2);
    whole("ROLL.21 ...and never called", c.Ask("pe_profile_stop"));
    check("ROLL.22 ...what is empty is given back", !Get(c.Ask("pe_trace_get"), "/allocated", true));
    whole("ROLL.23 chosen for what it is given, and for who calls it", start({ { "bytes", 32 * kMB }, { "snapshots", { { "bytes", 128 * kMB }, { "per_ring_per_s", 7 }, { "total_per_s", 9 },
          { "funcs", among(two) }, { "stacks", { { "depth", 100 }, { "per_ring_per_s", 3 }, { "total_per_s", 4 }, { "funcs", among(item("Rename", "BP_Hero_C")) } } } } } }));
    whole("ROLL.24 a limit that is no number is the usual one", start({ { "bytes", 32 * kMB }, { "ticked_names", { item("Helper", "BP_Hero_C") } }, { "snapshots", { { "bytes", 8 * kMB }, { "per_ring_per_s", "x" }, { "total_per_s", 0 },
          { "funcs", { item("GiveGold", "BP_Hero_C", 20) } }, { "stacks", { { "depth", 0 }, { "per_ring_per_s", 1.5 }, { "funcs", { item("Rename", "BP_Hero_C"), item("Helper", "BP_Hero_C") } } } } } } }));
    for (const json& s : { json{ { "bytes", 4 * kMB } }, json{ { "bytes", 256 * kMB } }, json{ { "bytes", 24 * kMB } }, json::object() })
        check("ROLL.25 a snapshot buffer of a size that is none, and the last trace is gone", Err(start({ { "bytes", 32 * kMB }, { "snapshots", s } })) == "trace.snapshots.bytes must be a power of two from 8 MB to 128 MB"
              && !Get(c.Ask("pe_trace_get"), "/allocated", true));
    for (const json& s : { json{ { "bytes", 8 * kMB } }, json{ { "bytes", 8 * kMB }, { "funcs", 5 }, { "stacks", 5 } }, json{ { "bytes", 8 * kMB }, { "stacks", { { "funcs", 5 } } } },
                           json{ { "bytes", 8 * kMB }, { "funcs", { junk[4] } } } })
        check("ROLL.26 nothing chosen is named", Err(start({ { "bytes", 32 * kMB }, { "snapshots", s } })).rfind("None of the chosen functions is known", 0) == 0, s.dump());
    check("ROLL.27 ticks that name nothing are not made good by a choice that does", Err(start({ { "bytes", 32 * kMB }, { "ticked_names", { junk[2] } },
          { "snapshots", { { "bytes", 8 * kMB }, { "funcs", { two } } } } })).rfind("None of the ticked functions is known", 0) == 0);
    json crowd = json::array();
    for (int i = 0; i < 600; ++i) crowd.push_back(item("GiveGold", "BP_Hero_C", 0xFFFF));
    r = start({ { "bytes", 32 * kMB }, { "snapshots", { { "bytes", 8 * kMB }, { "funcs", crowd }, { "stacks", { { "funcs", { two } } } } } } });
    check("ROLL.28 more than the buffer has room for", Err(r).rfind("The snapshot buffer of 8 MB cannot keep 8 calls in each of the 601 rings", 0) == 0, r.dump().substr(0, 400));

    // One recording of everything there is to snap.
    DynOff::bUFunctionFuncDetected.store(true);
    const int funcWas = DynOff::UFUNCTION_FUNC;
    DynOff::UFUNCTION_FUNC = 0xD8;
    json chosen = json::array(), callers = json::array({ item("Rename", "BP_Hero_C") });
    for (const auto& [fn, cls, size] : std::vector<std::tuple<const char*, const char*, int>>{ { "GiveGold", "BP_Hero_C", 20 }, { "Delay", "ActorComponent", 4 }, { "Broken", "ActorComponent", 4 },
             { "Opaque", "ActorComponent", 8 }, { "OnShut", "Menu_C", 0 }, { "Helper", "BP_Hero_C", 0 } })
        chosen.push_back(item(fn, cls, size));
    r = start({ { "bytes", 32 * kMB }, { "snapshots", { { "bytes", 8 * kMB }, { "funcs", chosen }, { "stacks", { { "depth", 62 }, { "funcs", callers } } } } } });
    const uint64_t gen = Get<uint64_t>(r, "/trace/gen", 0);
    check("ROLL.30 setup", gen != 0 && Get(r, "/trace/names/chosen", 0) == 6 && Get(r, "/trace/names/stacks", 0) == 1, r.dump());
    alignas(8) uint8_t params[24] = {};
    const int32_t amount = 5;
    const uintptr_t giver = g["Hero0"];
    memcpy(params, &amount, 4); memcpy(params + 8, &giver, 8);
    Fire(g["GiveGold"], g["Hero1"], 1000, params, [&] { const int32_t back = 77; memcpy(params + 16, &back, 4); });
    auto arm = [&](int i) { return waitFor([&] { return Get<std::string>(c.Ask("pe_snap_layouts"), ("/arms/" + std::to_string(i) + "/state").c_str(), "pending") != "pending"; }, 5000); };
    const bool first = arm(0);
    // Its class loaded again: another object with the same names. What it takes is the same.
    const uintptr_t twin = Obj(g_metaClass, "BP_Hero_C", g["/Game/Hero"]), hero = GetP(g["GiveGold"], DynOff::UOBJECT_OUTER);
    PutP(g["GiveGold"], DynOff::UOBJECT_OUTER, twin);
    Fire(g["GiveGold"], g["Hero1"], 1001, params);
    const bool again = arm(1);
    PutP(g["GiveGold"], DynOff::UOBJECT_OUTER, hero);
    for (const char* fn : { "Delay", "Broken", "Opaque" }) Fire(g[fn], g["Mover0"], 1002, params);
    unload(onShut);
    Fire(onShut, g["Hero2"], 1003);
    Down(70, [&] { Dispatch(g["Rename"], g["Hero2"], 1004, params); });
    check("ROLL.31 setup", first && again && arm(5));
    whole("ROLL.32 stopped", c.Ask("pe_profile_stop", json::object(), 20000));
    whole("ROLL.33 what each takes, as it was read", c.Ask("pe_snap_layouts", { { "gen", gen } }));
    whole("ROLL.34 ...some of them", c.Ask("pe_snap_layouts", { { "offset", 1 }, { "limit", 2 } }));
    whole("ROLL.35 ...none, past the last", c.Ask("pe_snap_layouts", { { "offset", 99 } }));
    whole("ROLL.36 ...at least one, from the first", c.Ask("pe_snap_layouts", { { "offset", -1 }, { "limit", 0 } }));
    whole("ROLL.37 ...of another recording", c.Ask("pe_snap_layouts", { { "gen", gen + 1 }, { "offset", 3 } }));
    // The bytes as the hex a reader can follow, the state of the trace left out: ROLL.43 and .46 hold it.
    auto snap = [&](json args) {
        const json all = c.Ask("pe_snap_get", std::move(args));
        json some = { { "ok", all["ok"] }, { "ring", all["ring"] }, { "count", all["count"] }, { "next", all["next"] }, { "orphans", all["orphans"] }, { "items", all["items"] } };
        for (auto& i : some["items"]) {
            std::string hex;
            for (uint8_t b : Unbase64(i.value("data", "?"))) { char two[3]; snprintf(two, sizeof two, "%02X", b); hex += two; }
            i["h"] = hex;
            i.erase("data");
        }
        return some;
    };
    whole("ROLL.40 what one was given, and gave back", snap({ { "ring", 0 }, { "gen", gen } }));
    json others = { { "ok", true } };
    for (int ring : { 1, 2, 3, 4, 5 }) others[std::to_string(ring)] = snap({ { "ring", ring } });
    whole("ROLL.41 what the others were given, where it could be told", others);
    whole("ROLL.42 at least one, from where it was asked", snap({ { "ring", 0 }, { "from", 2 }, { "max", 0 } }));
    whole("ROLL.43 no such ring", c.Ask("pe_snap_get", { { "ring", -1 }, { "from", 3 } }));
    whole("ROLL.44 ...of another recording", c.Ask("pe_snap_get", { { "ring", 0 }, { "gen", gen + 1 }, { "from", 3 }, { "kind", 5 } }));
    whole("ROLL.45 no such ring of callers", c.Ask("pe_snap_get", { { "ring", 1 }, { "kind", "stack" }, { "from", 3 } }));
    whole("ROLL.46 ...of another recording", c.Ask("pe_snap_get", { { "ring", 0 }, { "kind", "stack" }, { "gen", gen + 1 } }));
    // Listed in no order of their own: sorted here.
    auto sorted = [&](json args, const char* by) {
        json all = c.Ask("pe_trace_names", std::move(args));
        std::vector<json> items = all["items"].get<std::vector<json>>();
        std::sort(items.begin(), items.end(), [&](const json& a, const json& b) { return a.value(by, "") < b.value(by, ""); });
        all["items"] = items;
        return all;
    };
    whole("ROLL.47 the functions", sorted({}, "func_name"));
    whole("ROLL.48 the objects", sorted({ { "kind", "objs" }, { "offset", -1 } }, "name"));
    r = c.Ask("pe_trace_names", { { "kind", "objs" }, { "limit", 0 } });
    check("ROLL.52 at least one of them", Get(r, "/count", 0) == 1 && Get(r, "/total", 0) == 3 && Get(r, "/offset", -1) == 0, r.dump());
    whole("ROLL.49 ...of another recording", c.Ask("pe_trace_names", { { "kind", "objs" }, { "gen", gen + 1 }, { "offset", 2 } }));
    r = c.Ask("pe_trace_get", { { "max", 0 } });
    check("ROLL.50 at least one record, and where the next is", Get(r, "/count", 0) == 1 && Get(r, "/next", 0) == 1);
    {
        Tot::RequestShutdown();
        const json a = c.Ask("pe_snap_layouts"), n = c.Ask("pe_trace_names");
        Tot::ResetShutdown();
        check("ROLL.51 cut short, and said", Get(a, "/truncated", false) && Get(a, "/count", -1) == 0 && Get(a, "/total", -1) == 6 && Get(n, "/truncated", false) && Get(n, "/count", -1) == 0
              && Get(n, "/total", 0) == 6, a.dump() + n.dump());
    }

    // Who called: each place once, with the module and the function it is in.
    auto stack = [&] { return c.Ask("pe_snap_get", { { "ring", 0 }, { "kind", "stack" } }, 20000); };
    r = stack();
    bool placed = Len(r, "sites") >= 3;
    for (const auto& s : r["sites"]) {
        uintptr_t a = 0, base = 0, fn = 0;
        Renge::TryStrToAddr(s.value("addr", ""), a); Renge::TryStrToAddr(s.value("module_base", ""), base); Renge::TryStrToAddr(s.value("fn", ""), fn);
        const bool ours = s.value("module", "") == Self();
        placed = placed && a && base && fn && a == base + s.value("rva", 0ull) && fn == base + s.value("fn_rva", 0ull) && fn < a && s.value("own", false) == ours && s.value("unwind", false) && !s.contains("known") && !s.contains("ufunc");
    }
    const json call = r["items"][0];
    size_t repeated = 0;
    for (const auto& f : call["frames"]) repeated += f == call["frames"][8];   // past the calls that lead to the first of them
    check("ROLL.60 who called, sixty-two deep", placed && Get(r, "/count", 0) == 1 && Get(r, "/next", 0) == 1 && Get(r, "/orphans", -1) == 0 && call.value("index", -1) == 0 && call.value("len", 0) == 62 * 8
          && call["frames"].size() == 62 && call["frames"][0] == 0 && repeated > 40 && Len(r, "sites") < 25 && call.value("flags", 0) == Macht::kStackMore && call.value("ticks", 0) > 0
          && call.value("entry_seq", 0) == 12 && !Has(r, "stale"), Body(r).dump().substr(0, 3000));
    json rings = r;
    for (const char* k : { "items", "sites" }) rings.erase(k);
    whole("ROLL.61 ...and its ring", rings);
    // The function this one is in, as the engine's own ProcessEvent, then as what functions of the game run.
    uintptr_t here = 0;
    Renge::TryStrToAddr(Str(r, "/sites/0/fn"), here);
    Stark::g_hooked = here;
    r = stack();
    int known = 0;
    for (const auto& s : r["sites"]) known += s.value("known", "") == "process_event";
    check("ROLL.62 the engine's own dispatcher is told", known >= 1 && Str(r, "/sites/0/known") == "process_event" && known < static_cast<int>(r["sites"].size()), r["sites"].dump());
    Stark::g_hooked = 0;
    const auto native = [&](std::vector<const char*> fns) {
        for (const char* fn : { "GiveGold", "Helper", "Talk", "Rename" }) PutP(g[fn], 0xD8, 0);
        for (const char* fn : fns) PutP(g[fn], 0xD8, here);
        start({ { "bytes", 32 * kMB }, { "snapshots", { { "bytes", 8 * kMB }, { "stacks", { { "funcs", { item("Rename", "BP_Hero_C") } } } } } } });
        Down(3, [&] { Dispatch(g["Rename"], g["Hero2"], 1004, params); });
        c.Ask("pe_profile_stop", json::object(), 20000);
        return stack()["sites"][0];
    };
    json site = native({ "GiveGold" });
    check("ROLL.63 the game's function that runs there", site.value("ufunc", "") == Hex(g["GiveGold"]) && site.value("func", "") == "GiveGold" && site.value("class", "") == "BP_Hero_C" && !site.contains("shared")
          && !site.contains("script"), site.dump());
    site = native({ "GiveGold", "Talk" });
    check("ROLL.64 ...shared by two", site.value("shared", 0) == 2 && !site.contains("script"), site.dump());
    Put32(g["Talk"], 0xB0, 0x04000001);
    site = native({ "Talk" });
    check("ROLL.65 ...the interpreter's", site.value("func", "") == "Talk" && site.value("class", "") == "Talker" && site.value("script", false), site.dump());
    PutP(g["Talk"], 0xD8, 0);
    check("ROLL.66 ...looked for once a recording", stack()["sites"][0].value("func", "") == "Talk");
    Put32(g["Talk"], 0xB0, 0x04000401);
    DynOff::UFUNCTION_FUNC = funcWas;

    // Functions that were not, by the end, what they were when they were called.
    DynOff::UFUNCTION_FUNC = 0xD8;
    for (const char* fn : { "GiveGold", "Helper" }) PutP(g[fn], 0xD8, here);
    Put32(g["Helper"], 0xB0, 0x04000001);
    start({ { "bytes", 32 * kMB } });
    for (const char* fn : { "Rename", "Helper", "GiveGold", "EColor", "Delay" }) Fire(g[fn], g["Hero0"], 1000);
    Fire(0x10, 0x20, 1000);
    Put32(g["Rename"], Grimoire::OFF_UOBJECT_NAME, FName("Taken"));
    Put32(g["Delay"], Grimoire::OFF_UOBJECT_NAME, FName("Delay2"));
    Fire(g["Delay"], g["Hero0"], 1001);
    c.Ask("pe_profile_stop");
    r = sorted({}, "func_name");
    check("ROLL.53 where a native function's code is", Str(RowOf(r["items"], "func_name", "GiveGold"), "/code_addr") == Hex(here) && Str(RowOf(r["items"], "func_name", "Helper"), "/code_addr").empty(), r.dump());
    for (auto& i : r["items"]) i.erase("code_addr");
    whole("ROLL.54 functions that are not what they were", r);
    whole("ROLL.55 an object that is none", c.Ask("pe_trace_names", { { "kind", "objs" }, { "gen", r["gen"] } })["items"].size() == 2 ? sorted({ { "kind", "objs" } }, "name") : json::object());
    Put32(g["Rename"], Grimoire::OFF_UOBJECT_NAME, FName("Rename"));
    Put32(g["Delay"], Grimoire::OFF_UOBJECT_NAME, FName("Delay"));
    Put32(g["Helper"], 0xB0, 0x04002401);
    for (const char* fn : { "GiveGold", "Helper" }) PutP(g[fn], 0xD8, 0);
    DynOff::UFUNCTION_FUNC = funcWas;

    // Pages of callers, some of whose calls the trace no longer has.
    r = start({ { "bytes", 32 * kMB }, { "ticked_names", { item("Helper", "BP_Hero_C") } }, { "snapshots", { { "bytes", 16 * kMB }, { "stacks", { { "depth", 62 }, { "per_ring_per_s", 1000000 },
          { "total_per_s", 1000000 }, { "funcs", { item("Rename", "BP_Hero_C") } } } } } } });
    Down(70, [&] {
        for (int i = 0; i < 3; ++i) Fire(g["Rename"], g["Hero2"], 1000, params);
        for (int i = 0; i < 420000; ++i) Fire(g["Helper"], g["Hero2"], 1001);
        for (int i = 0; i < 5000; ++i) Fire(g["Rename"], g["Hero2"], 1002, params);
    });
    c.Ask("pe_profile_stop", json::object(), 20000);
    int got = 0, orphans = 0, pages = 0;
    std::string sizes;
    for (uint64_t from = 0; pages < 20; ++pages) {
        r = c.Ask("pe_snap_get", { { "ring", 0 }, { "kind", "stack" }, { "from", from }, { "max", 9999 } }, 20000);
        const uint64_t next = Get<uint64_t>(r, "/next", 0);
        got += Get(r, "/count", 0); orphans += Get(r, "/orphans", 0);
        sizes += " " + std::to_string(from) + "-" + std::to_string(next);
        if (next <= from) break;
        from = next;
    }
    check("ROLL.70 no page is larger than a megabyte or so, and none is lost between two", got == 5000 && orphans == 3 && pages >= 2, sizes + " " + std::to_string(got) + " " + std::to_string(orphans));
    r = c.Ask("pe_trace_get", { { "from", Get<uint64_t>(r, "/first_valid", 0) }, { "max", 300000 } }, 20000);
    check("ROLL.71 no more than a quarter of a million records at once", Get(r, "/count", 0) == 262144 && Get<uint64_t>(r, "/next", 0) == Get<uint64_t>(r, "/first_valid", 1) + 262144, std::to_string(Get(r, "/count", 0)) + " " + std::to_string(Get<uint64_t>(r, "/next", 0)));
    {
        Tot::RequestShutdown();
        r = c.Ask("pe_snap_get", { { "ring", 0 }, { "kind", "stack" }, { "from", 100 }, { "max", 1000 } }, 20000);
        Tot::ResetShutdown();
        check("ROLL.72 a page cut short ends where it was cut", Get(r, "/count", 0) == 256 && Get(r, "/next", 0) == 356, r.dump().substr(0, 300));
    }
    c.Ask("pe_trace_release");
    whole("ROLL.73 released: nothing", c.Ask("pe_trace_get", { { "from", 7 } }));
    whole("ROLL.74 ...no names", c.Ask("pe_trace_names", { { "offset", 7 } }));
    whole("ROLL.75 ...no snapshots", c.Ask("pe_snap_layouts", { { "offset", 7 } }));
    c.Ask("pe_profile_start");
    c.Ask("pe_profile_stop");
    for (const auto& [state, name] : std::vector<std::pair<Linie::ArmLayoutState, std::string>>{ { Linie::ArmLayoutState::Pending, "pending" }, { Linie::ArmLayoutState::Read, "read" },
             { Linie::ArmLayoutState::UnloadedBeforeRead, "unloaded_before_read" }, { Linie::ArmLayoutState::ReplacedBeforeRead, "replaced_before_read" }, { Linie::ArmLayoutState::Doubtful, "doubtful" },
             { Linie::ArmLayoutState::Failed, "failed" }, { Linie::ArmLayoutState::NotReadBeforeStop, "not_read_before_stop" } })
        check("ROLL.76 each state by its own name", ArmStateName(state) == name, name);
    g.all = was;
    g.at = names;
    renew();
}

static void Perks() {
    blk("PERK: whole replies: the gameplay commands, watches, and the scans' own");
    Play();
    Client a(8001);
    // Each command's reply under its own name, when it does what it was asked and when it cannot.
    struct Asked { const char* cmd; json args; };
    const std::vector<Asked> asked = {
        { "set_god_mode", { { "enable", true } } }, { "get_god_mode", {} }, { "get_protect_state", {} }, { "set_foreground_lock", { { "enable", true } } }, { "get_foreground_lock", {} },
        { "set_movement_multiplier", { { "knob", "gravity" }, { "multiplier", 2 } } }, { "get_movement_params", {} }, { "reset_movement", { { "knob", "gravity" } } },
        { "set_gravity_direction", { { "x", 1 }, { "y", 2 }, { "z", 3 } } }, { "reset_gravity_direction", {} },
        { "set_time_dilation", { { "target", "pawn" }, { "value", 0.25 } } }, { "get_time_state", {} }, { "reset_time_dilation", { { "target", "pawn" } } },
        { "force_field", { { "class_name", "C" }, { "field_name", "F" }, { "on", true } } }, { "get_forced_fields", {} }, { "reset_field", { { "class_name", "C" }, { "field_name", "F" } } }, { "reset_all_fields", {} },
        { "find_stealth_meter", {} }, { "fly_set", { { "enable", true } } }, { "fly_get_state", {} }, { "fly_set", { { "preset", 1 } } }, { "seethrough_set", { { "enable", true } } }, { "seethrough_get_state", {} },
        { "seethrough_set", { { "enable", false } } },
        { "teleport_get_pose", {} }, { "teleport_get_pov", {} }, { "teleport_save_marker", { { "slot", 1 } } }, { "teleport_recall_marker", { { "slot", 1 } } }, { "teleport_recall_marker", { { "x", 1 }, { "y", 2 }, { "z", 3 } } },
        { "teleport_to_cursor", {} }, { "teleport_get_markers", {} }, { "teleport_recall_last", {} }, { "teleport_clear_marker", { { "slot", 1 } } }, { "teleport_relative", { { "distance", 1 } } },
        { "set_mouse_cursor", { { "show", true } } }, { "get_mouse_cursor", {} }, { "get_trainer_offsets", {} },
        { "set_debug_camera", { { "enable", true } } }, { "get_debug_camera_state", {} }, { "get_holds", {} },
    };
    auto all = [&] {
        json out = { { "ok", true } };
        int i = 0;
        for (const Asked& q : asked) {
            char name[64];
            snprintf(name, sizeof name, "%02d %s", i++, q.cmd);
            out[name] = Body(a.Ask(q.cmd, q.args.is_null() ? json::object() : q.args));
        }
        return out;
    };
    g_marker.Valid = true;
    g_marker.P = { 1, 2, 3, 4, 5, 6 };
    snprintf(g_marker.MapName, sizeof g_marker.MapName, "MapC");
    g_marker.ParentRelative = false;
    whole("PERK.01 each command, done", all());
    g_rc = -3;
    whole("PERK.02 ...and not", all());
    g_rc = 0;
    g_parentRel = true; g_moves = g_resolved = g_hasPawn = g_landingKnown = false; g_marker.Valid = false; g_heldCount = 0;
    whole("PERK.03 ...with nothing found", all());
    g_parentRel = false; g_moves = g_resolved = g_hasPawn = g_landingKnown = true; g_heldCount = 3;

    // An Extra Scan, step by step.
    Play();
    Client b(8001);
    auto steps = [&](std::initializer_list<const char*> cmds) {
        json out = { { "ok", true } };
        int i = 0;
        for (const char* cmd : cmds) {
            json r = Body(b.Ask(cmd));
            if (strcmp(cmd, "rescan") == 0) waitFor([&] { return !Get(b.Ask("rescan_status"), "/running", true); }, 3000);
            for (const char* k : { "build_number", "build_git", "build_hash", "build_time", "module_base", "module_name", "pid", "process_creation_time", "load_mode" }) if (r.contains(k)) r[k] = "own";
            out[std::to_string(i++) + " " + cmd] = r;
        }
        return out;
    };
    whole("PERK.10 no Extra Scan yet", steps({ "rescan_status", "scan_status" }));
    g_cachedGObjects = 0; g_cachedGWorld = 0; g_cachedGNames = 0x99;
    g_sweepGObjects = 0xDD00;
    g_gengine = 0xEE00;
    whole("PERK.11 GObjects and GWorld sought", steps({ "rescan", "rescan_status", "apply_rescan", "rescan_status" }));
    Play();
    Client d(8001);
    auto ask = [&](const char* cmd) { json r = Body(d.Ask(cmd)); if (strcmp(cmd, "rescan") == 0) waitFor([&] { return !Get(d.Ask("rescan_status"), "/running", true); }, 3000); return r; };
    g_cachedGObjects = 0xBAD0; g_cachedGNames = 0x99;
    g_sweepMany = { 0xC1, 0xC2, 0xC3 };
    g_replace.outcome = Genau::ReplaceOutcome::Replaced;
    g_replace.scored = 2;
    json seen = { { "ok", true } };
    seen["1 rescan"] = ask("rescan"); seen["2 status"] = ask("rescan_status"); seen["3 apply"] = ask("apply_rescan");
    whole("PERK.12 a GObjects replaced", seen);
}

static void Rims() {
    blk("RIM: what is known only in part, and the last value each limit takes");
    Game& g = Play();
    Client c(8001);
    const std::vector<uintptr_t> was = g.all;
    const auto names = g.at;
    auto renew = [&] { g.objects.Fill(g.all); Aura::InitWithExtendedLayout(g.objects.Addr(), 24); };

    // A field's place is told whole or not at all; its first byte is a place.
    json all = { { "ok", true } };
    for (int half : { 1, 2, 3, 4 }) {
        g_half = half;
        for (const auto& [cmd, args] : std::vector<std::pair<const char*, json>>{
                 { "get_movement_params", json::object() }, { "set_movement_multiplier", { { "knob", "jump" }, { "multiplier", 2 } } }, { "set_gravity_direction", { { "x", 1 } } },
                 { "get_time_state", json::object() }, { "force_field", { { "class_name", "C" }, { "field_name", "F" }, { "on", true } } }, { "get_forced_fields", json::object() },
                 { "fly_get_state", json::object() }, { "teleport_get_pose", json::object() }, { "teleport_get_pov", json::object() } })
            all[std::to_string(half) + " " + cmd] = Body(c.Ask(cmd, args));
    }
    g_half = 0;
    whole("RIM.01 a place known only in part", all);

    // The player, reached from the world: the bits that keep the pawn from harm.
    {
        const uintptr_t engine = g["/Script/Engine"], object = g["Object"];
        const uintptr_t cController = g.Add("PlayerController", Class("PlayerController", g["Actor"], Props({ { "ObjectProperty", "Pawn", 0x40, 8 } }), 0x48, engine));
        const uintptr_t cPlayer = g.Add("LocalPlayer", Class("LocalPlayer", object, Props({ { "ObjectProperty", "PlayerController", 0x30, 8 } }), 0x38, engine));
        const uintptr_t cInstance = g.Add("GameInstance", Class("GameInstance", object, Props({ { "ArrayProperty", "LocalPlayers", 0x30, 16 } }), 0x40, engine));
        PutP(g_field["LocalPlayers"], DynOff::FARRAYPROP_INNER, Props({ { "ObjectProperty", "LocalPlayersItem", 0, 8 } }));
        const uintptr_t cStage = g.Add("StageWorld", Class("StageWorld", g["World"], Props({ { "ObjectProperty", "OwningGameInstance", 0x40, 8 } }), 0x48, engine));
        const uintptr_t cPawn = g.Add("BP_Pawn_C", Class("BP_Pawn_C", g["Actor"], Props({ { "BoolProperty", "bCanBeDamaged", 0x40, 1 }, { "BoolProperty", "bInvincible", 0x42, 1 },
                                                                                             { "BoolProperty", "bWet", 0x43, 1 }, { "IntProperty", "GodModeCount", 0x44, 4 } }), 0x48, g["/Game/Hero"]));
        const uint8_t damaged[4] = { 1, 1, 0x08, 0x08 }, native[4] = { 1, 0, 1, 0xFF };
        memcpy(B(g_field["bCanBeDamaged"]) + DynOff::FBOOLPROP_FIELDSIZE, damaged, 4);
        for (const char* f : { "bInvincible", "bWet" }) memcpy(B(g_field[f]) + DynOff::FBOOLPROP_FIELDSIZE, native, 4);
        const uintptr_t pawn = g.Add("Pawn0", Obj(cPawn, "Pawn0", g["PersistentLevel"])), pc = g.Add("PC0", Obj(cController, "PC0", g["PersistentLevel"]));
        const uintptr_t player = g.Add("LP0", Obj(cPlayer, "LP0")), inst = g.Add("GI0", Obj(cInstance, "GI0")), stage = g.Add("Stage", Obj(cStage, "Stage", g["/Game/Map"]));
        static uintptr_t players[1];
        players[0] = player;
        PutP(pc, 0x40, pawn); PutP(player, 0x30, pc); PutArray(inst, 0x30, reinterpret_cast<uintptr_t>(players), 1); PutP(stage, 0x40, inst);
        renew();
        static uintptr_t slot;
        slot = stage;
        const uintptr_t before = g_cachedGWorld;
        g_cachedGWorld = reinterpret_cast<uintptr_t>(&slot);
        whole("RIM.02 the bits that keep the pawn from harm, where a table can write them", { { "ok", true }, { "god_bits", c.Ask("get_trainer_offsets")["god_bits"] } });
        g_cachedGWorld = before;
        g.all = was; g.at = names;
        renew();
    }

    // Memory: 65536 bytes is the most one read gives.
    uint8_t* page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x11000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    const std::string at = Hex(reinterpret_cast<uintptr_t>(page));
    page[65535] = 0x7E;
    json r = c.Ask("read_mem", { { "addr", at }, { "size", 65536 } });
    check("RIM.03 the most one read gives", Str(r, "/bytes").size() == 131072 && Str(r, "/bytes").substr(131070) == "7E", r.dump().substr(0, 80));
    r = c.Ask("watch", { { "addr", at }, { "size", 65536 }, { "interval_ms", 51 } });
    check("RIM.04 ...and one watch, at the interval that was asked", Get(r, "/interval_ms", 0) == 51, r.dump());
    waitFor([&] { c.events.clear(); c.Ask("get_god_mode"); return c.events.size() == 1; }, 2000);
    check("RIM.05 what it sends says when", !c.events.empty() && Str(c.events[0], "/bytes").size() == 131072 && Get(c.events[0], "/timestamp", 0ll) > 1700000000000ll);
    c.Ask("unwatch", { { "addr", at } });
    // Memory that goes while it is watched: nothing is sent until it is back.
    c.Ask("watch", { { "addr", at }, { "size", 4 }, { "interval_ms", 50 } });
    DWORD old = 0;
    VirtualProtect(page, 0x1000, PAGE_NOACCESS, &old);
    Sleep(80);
    c.Ask("get_god_mode");
    c.events.clear();
    Sleep(160);
    c.Ask("get_god_mode");
    const size_t gone = c.events.size();
    VirtualProtect(page, 0x1000, PAGE_READWRITE, &old);
    check("RIM.06 memory that is gone sends nothing, and is watched again when it is back",
          gone == 0 && waitFor([&] { c.Ask("get_god_mode"); return !c.events.empty(); }, 2000), std::to_string(gone));
    c.Ask("unwatch", { { "addr", at } });
    VirtualFree(page, 0, MEM_RELEASE);
    r = c.Ask("write_mem", { { "addr", Hex(g["Hero0"] + 0x40) }, { "bytes", "0A" }, { "expect", "" } });
    whole("RIM.07 a write that expects nothing at all", Body(r));

    // A value scan's rounding and its other settings.
    auto scan = [&](json args) {
        const json b = c.Ask("begin_value_scan", args);
        if (Has(b, "session_id")) c.Ask("end_value_scan", { { "session_id", b["session_id"] } });
        return b;
    };
    PutF(g["Hero0"], 0x30, 41.6f);
    PutF(g["Hero1"], 0x30, 41.2f);
    for (const auto& [mode, n] : std::vector<std::pair<const char*, int>>{ { "Round", 1 }, { "Ceil", 2 }, { "Trunc", 0 }, { "Sideways", 1 } }) {
        r = scan({ { "data_type", "Float" }, { "value", "42" }, { "rounding_mode", mode } });
        check("RIM.08 41.6 and 41.2 looked for as 42, as the game may show them", Get(r, "/total", -1) == n, std::string(mode) + Body(r).dump());
    }
    PutF(g["Hero0"], 0x30, 100.0f);
    PutF(g["Hero1"], 0x30, 101.0f);
    for (int ms : { -5, 0, 999, 1000, 300000, 300001 })
        check("RIM.09 a time limit out of its range is brought into it", Ok(scan({ { "data_type", "Int32" }, { "value", "10" }, { "deadline_ms", ms } })), std::to_string(ms));
    json pages = { { "ok", true } };
    for (int size : { -1, 0, 1 }) pages[std::to_string(size)] = Body(scan({ { "data_type", "Int32" }, { "value", "9" }, { "scan_type", "Bigger" }, { "page_size", size } }));
    whole("RIM.10 a first page of so many", pages);

    // Calls.
    const std::string h1 = Hex(g["Hero1"]);
    g_ifFreeBlocker = 0; g_blocker = (8002ull << 1) | 0;
    g_invokeRc = Stark::kInvokeHeldByOther;
    whole("RIM.20 a call another client's is in front of", Body(c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "Helper" } })));
    g_invokeRc = 0; g_blocker = 0;
    whole("RIM.21 a call, whole", Body(c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "GiveGold" }, { "params_hex", "05" } })));
    Forget();
    c.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "Helper" } });
    const size_t quiet = Logged("is not static and the object is a");
    c.Ask("invoke_function", { { "instance_addr", Hex(g["Default__BP_Hero_C"]) }, { "func_name", "GiveGold" } });
    check("RIM.22 the log warns of a call on a class default, and of no other", quiet == 0 && Logged("is not static and the object is a class_default") == 1);
    {
        const uintptr_t part = g.Add("Part", Obj(g["ActorComponent"], "Part", g["Default__BP_Hero_C"]));
        renew();
        whole("RIM.23 a call on a part of a class default names whose", Body(c.Ask("invoke_function", { { "instance_addr", Hex(part) }, { "func_name", "EventGraph" } })));
        g.all = was; g.at = names;
        renew();
    }
    // The last place a string fits, and its text is never read back as a result.
    std::string narrow;
    int cut = 0;
    static wchar_t out[] = L"Out";
    g_onInvoke = [&](uint8_t* p, uint32_t n) {
        if (!p || n != 32) return;
        uintptr_t d = 0;
        memcpy(&d, p + 16, 8);
        narrow = d ? reinterpret_cast<const char*>(d) : "";
        if (narrow.size() != 3 && narrow.size() != 14) ++cut;
        const uintptr_t o = reinterpret_cast<uintptr_t>(out);
        const int32_t len = 4;
        memcpy(p, &o, 8); memcpy(p + 8, &len, 4); memcpy(p + 12, &len, 4);
    };
    json call = { { "instance_addr", h1 }, { "func_name", "Rename" }, { "str_params", { { { "off", 16 }, { "text", "Sir" }, { "wide", false } } } } };
    r = c.Ask("invoke_function", call);
    check("RIM.24 the last place a string fits; what was sent is not told back as a result", narrow == "Sir" && !Has(r, "str_results"), Body(r).dump());
    for (int i = 0; i < 40; ++i) {   // a block used before holds what was in it: each text ends itself
        call["str_params"][0]["text"] = i % 2 ? "Sir" : "Sir Lancelot.x";
        c.Ask("invoke_function", call);
    }
    check("RIM.25 a text ends where it ends", cut == 0, std::to_string(cut));
    call["str_params"][0]["text"] = "";
    r = c.Ask("invoke_function", call);
    check("RIM.26 an empty one is one", narrow.empty() && Ok(r));
    g_onInvoke = nullptr;
    {
        Client bg;
        const json grant = bg.Ask("invoke_function", { { "instance_addr", h1 }, { "func_name", "Helper" }, { "background", true }, { "grant", true } });
        check("RIM.27 a grant that names no function is for none", Get(grant, "/code", 0) == Grimoire::INVOKE_REFUSED_UNDER_GRANT, grant.dump());
    }

    // An Extra Scan for GWorld: the objects are there, the world is not.
    auto rescan = [&] { const json s = Body(c.Ask("rescan")); waitFor([&] { return !Get(c.Ask("rescan_status"), "/running", true); }, 3000); return s; };
    const uintptr_t world = g_cachedGWorld;
    g_cachedGObjects = g.objects.Addr(); g_cachedGNames = 0x99;
    json w = { { "ok", true } };
    w["1 nothing to look for"] = rescan();
    g_cachedGWorld = 0;
    w["2 not there"] = rescan();
    w["3 status"] = Body(c.Ask("rescan_status"));
    g_sweepGWorld = 0xAB00;
    json during;
    std::atomic<bool> hold{true};
    g_inSweep = [&] { while (hold && !Tot::Requested()) Sleep(1); };
    const json begun = Body(c.Ask("rescan"));
    waitFor([] { return Called("sweep gworld") >= 2; }, 2000);
    w["4 at work"] = Body(c.Ask("rescan_status"));
    hold = false;
    waitFor([&] { return !Get(c.Ask("rescan_status"), "/running", true); }, 3000);
    g_inSweep = nullptr;
    w["5 found"] = Body(c.Ask("rescan_status"));
    DynOff::bOffsetsProbeRan = true;
    g_gengine = 0xEE00;
    w["6 applied"] = Body(c.Ask("apply_rescan"));
    whole("RIM.30 a world looked for", w);
    check("RIM.31 the world and GEngine are the session's; the offsets were probed before", g_cachedGWorld == 0xAB00 && std::string(g_cachedGWorldMethod) == "instance_scan" && Called("validate 504") == 0
          && g_cachedGEngine == 0xEE00 && std::string(g_cachedGEngineMethod) == "found" && std::string(g_cachedGEnginePatternId) == "GENG_9" && g_cachedGEngineScanAddr == 0xA9
          && std::string(g_cachedGEngineAob) == "48 8B" && g_cachedGEngineAobPos == 5 && g_cachedGEngineAobLen == 9 && std::string(g_cachedGEngineExport) == "GEngine" && Called("gworld check apply_rescan") == 0, Joined());
    whole("RIM.32 applied again, there is nothing left", Body(c.Ask("apply_rescan")));
    g_cachedGEngine = 0;
    check("RIM.33 GEngine alone counts as something applied", Get(c.Ask("apply_rescan"), "/applied", false) && g_cachedGEngine == 0xEE00);
    g_cachedGWorld = 0; g_gengine = 0;
    g_inSweep = [] { throw std::runtime_error("sweep"); };
    rescan();
    g_inSweep = nullptr;
    whole("RIM.33 one that failed says so, and what it did not finish is unknown", Body(c.Ask("rescan_status")));
    // The list was empty and now is not: the world is checked, and the enum names are looked for again.
    g_cachedGWorld = world; g_cachedGObjects = 0; g_cachedGEngine = 0xEE00;
    g_sweepGObjects = g.objects.Addr();
    DynOff::bOffsetsProbeRan = false;
    g_validateOk = false;
    rescan();
    Forget();
    r = c.Ask("apply_rescan");
    check("RIM.34 GObjects found: the world is checked too", Str(r, "/gobjects_outcome") == "filled" && Get(r, "/gworld_recovered", false) == (Get(r, "/object_count", 0) > 0)
          && Called("validate 504") == 1 && Called("gengine") == 0 && !g_cachedIsLowConfidence && Logged("ValidateAndFixOffsets returned false") == 1, Body(r).dump() + Joined());
    check("RIM.35 ...and its objects are the ones there", Get(r, "/object_count", 0) == static_cast<int>(g.all.size()), std::to_string(Get(r, "/object_count", 0)));
    DynOff::bUEnumNamesDetected = true;
    renew();
    g_cachedGWorld = world;

    // A scan asked for by hand forgets the names read so far.
    const uintptr_t hero = g["Hero2"];
    c.Ask("get_object", { { "addr", Hex(hero) } });
    const int32_t name = FName("Hero2");
    char* text = reinterpret_cast<char*>(g_names[name] + 0x10);
    text[0] = 'Z';
    const std::string cached = Str(c.Ask("get_object", { { "addr", Hex(hero) } }), "/name");
    c.Ask("trigger_scan");
    waitFor([&] { return !Get(c.Ask("scan_status"), "/running", true); }, 3000);
    const std::string fresh = Str(c.Ask("get_object", { { "addr", Hex(hero) } }), "/name");
    text[0] = 'H';
    Ubel::ClearNameCache();
    check("RIM.36 a scan forgets the names that were read before it", fresh == "Zero2", cached + " " + fresh);
}

static void Rests() {
    blk("REST: bounds that must bite, names that change under a recording, and pages by size");
    Game& g = Play();
    Client c;
    auto sid = [](const json& r) { return Get<uint64_t>(r, "/session_id", 0); };
    auto scan = [&](json a) { return c.Ask("begin_value_scan", a); };
    auto refine = [&](uint64_t s, json a) { a["session_id"] = s; return c.Ask("refine_value_scan", a); };

    // Each refine keeps some and drops some, so a bound that was not passed on is seen.
    const uint64_t t = sid(scan({ { "data_type", "FString" }, { "value", "nigh" }, { "scan_type", "Contains" } }));
    json r = refine(t, { { "scan_type", "StartsWith" }, { "value", "zz" } });
    check("REST.01 text that no text starts with", Ok(r) && Get(r, "/total", -1) == 0, r.dump());
    const uint64_t vec = sid(scan({ { "data_type", "FVector" }, { "value", "1,1,1" }, { "value2", "9,9,9" }, { "scan_type", "Between" } }));
    r = refine(vec, { { "scan_type", "Between" }, { "value", "1,1,1" }, { "value2", "9,9,1" } });
    check("REST.02 the upper bound of three numbers", vec != 0 && Ok(r) && Get(r, "/total", -1) == 0, r.dump());

    // A slot that looks at bytes too still does in its refine.
    Put32(g["Hero0"], 0x40, 10);
    B(g["Hero0"])[0x68] = 5;
    const json bytes = { { { "value", "5" }, { "data_type", "NumericAll" } }, { { "value", "10" } } };
    r = c.Ask("begin_group_scan", { { "values", bytes } });
    const uint64_t gs = sid(r);
    check("REST.03 a group with a byte in it", Get(r, "/total", -1) >= 1 && Str(r, "/candidates/0/slots/0/field_name") == "Colour", Body(r).dump());
    r = c.Ask("refine_group_scan", { { "session_id", gs }, { "values", bytes } });
    check("REST.04 ...refined, it is still there", Get(r, "/total", -1) >= 1 && Str(r, "/candidates/0/slots/0/field_name") == "Colour", Body(r).dump());
    r = c.Ask("refine_group_scan", { { "session_id", gs }, { "values", { { { "value", "4" }, { "value2", "5" }, { "scan_type", "Between" } }, { { "value", "10" } } } } });
    check("REST.05 ...by a range", Get(r, "/total", -1) >= 1 && Str(r, "/candidates/0/slots/0/value2") == "5", Body(r).dump());
    // More fields than a slot keeps: said by the scan, by its refine and by its view.
    const std::vector<uintptr_t> was = g.all;
    const auto names = g.at;
    auto renew = [&] { g.objects.Fill(g.all); Aura::InitWithExtendedLayout(g.objects.Addr(), 24); };
    static std::vector<std::string> many;
    std::vector<Prop> defs;
    for (int i = 0; i < 12; ++i) many.push_back("Many" + std::to_string(i));
    for (int i = 0; i < 12; ++i) defs.push_back({ "IntProperty", many[i].c_str(), 0x40 + i * 4, 4 });
    const uintptr_t cMany = g.Add("BP_Many_C", Class("BP_Many_C", g["Actor"], Props(defs), 0x70, g["/Game/Hero"]));
    const uintptr_t lot = g.Add("Lot", Obj(cMany, "Lot", g["PersistentLevel"]));
    for (int i = 0; i < 12; ++i) Put32(lot, 0x40 + i * 4, 5150 + i);
    // A world's class default object, before the world itself.
    const uintptr_t cdo = Obj(GetP(g["Map"], Grimoire::OFF_UOBJECT_CLASS), "Default__World");
    g.all.insert(g.all.begin(), cdo);
    renew();
    const json lots = { { { "value", "5000" }, { "value2", "6000" }, { "scan_type", "Between" } }, { { "value", "5151" } } };
    r = c.Ask("begin_group_scan", { { "values", lots }, { "per_slot_cap", 8 } });
    const uint64_t ls = sid(r);
    check("REST.06 more fields than a slot keeps", Get(r, "/total", 0) == 1 && Get(r, "/per_slot_cap_hit", false), Body(r).dump());
    r = c.Ask("query_group_candidates", { { "session_id", ls } });
    check("REST.07 ...said by the view", Get(r, "/per_slot_cap_hit", false), Body(r).dump());
    r = c.Ask("refine_group_scan", { { "session_id", ls }, { "values", lots } });
    check("REST.08 ...and by the refine", Get(r, "/total", 0) == 1 && Get(r, "/per_slot_cap_hit", false), Body(r).dump());
    r = c.Ask("begin_group_scan", { { "values", lots }, { "per_slot_cap", 100000 } });
    check("REST.09 the most a slot may keep", Get(r, "/per_slot_cap", 0) == 4096 && !Get(r, "/per_slot_cap_hit", true), Body(r).dump());

    Tot::RequestShutdown();
    r = c.Ask("find_instances", { { "class_name", "Hero" } });
    Tot::ResetShutdown();
    check("REST.14 a search cut short says so", Get(r, "/aborted", false) && Get(r, "/total", -1) == 0 && !Get(c.Ask("find_instances", { { "class_name", "Hero" } }), "/aborted", true), Body(r).dump());

    const uintptr_t slot = g.worldSlot;
    g.worldSlot = 0;
    r = c.Ask("walk_world");
    const json path = c.Ask("find_path_from_gworld", { { "target", Hex(g["Hero0"]) } });
    g.worldSlot = slot;
    check("REST.13 ...nor does a path start at one", Get(path, "/found", false) && path["steps"] == c.Ask("find_path_from_gworld", { { "target", Hex(g["Hero0"]) } })["steps"], Body(path).dump());
    check("REST.10 a world looked for among the objects is no class default object", Str(r, "/world_addr") == Hex(g["Map"]) && Str(r, "/world_name") == "Map", Body(r).dump());

    // Each item of a batch by its own limits.
    auto walked = [](const json& w, const char* field) { return RowOf(w["fields"], "name", field); };
    r = c.Ask("walk_instance_batch", { { "preview_limit", 1 }, { "items", { { { "addr", Hex(g["Hero0"]) }, { "preview_limit", 2 } }, { { "addr", Hex(g["Hero0"]) } } } } });
    const json one = c.Ask("walk_instance", { { "addr", Hex(g["Hero0"]) }, { "preview_limit", 2 } });
    check("REST.11 an item's own preview limit", Len(r, "instances") == 2 && walked(r["instances"][0], "Stats") == walked(one, "Stats") && walked(r["instances"][0], "Stats") != walked(r["instances"][1], "Stats"),
          walked(r["instances"][0], "Stats").dump() + walked(r["instances"][1], "Stats").dump());
    check("REST.12 how many commands ran starts again", Ok(c.Ask("reset_diagnostics")) && RowOf(c.Ask("get_diagnostics", { { "limit", 0 } })["commands"], "cmd", "walk_world").empty());

    // The class of a function that is followed takes another name in its place: from then on it is not the one asked for.
    constexpr uint64_t kMB = 1ull << 20;
    auto item = [&](const char* fn, const char* cls, int size) { return json{ { "class", cls }, { "func", fn }, { "keys", { json::array({ FName(fn), 0, FName(cls), 0 }) } }, { "parms_size", size } }; };
    auto start = [&](json trace) { return c.Ask("pe_profile_start", { { "trace", trace } }, 20000); };
    std::vector<uint8_t> params(2048);
    r = start({ { "bytes", 32 * kMB }, { "snapshots", { { "bytes", 8 * kMB }, { "funcs", { item("GiveGold", "BP_Hero_C", 20) } } } } });
    check("REST.20 setup", Get(r, "/trace/names/chosen", 0) == 1, r.dump());
    Fire(g["GiveGold"], g["Hero0"], 1000, params.data());
    Put32(g["BP_Hero_C"], Grimoire::OFF_UOBJECT_NAME, FName("BP_Other_C"));
    Fire(g["GiveGold"], g["Hero0"], 1001, params.data());
    Put32(g["BP_Hero_C"], Grimoire::OFF_UOBJECT_NAME, FName("BP_Hero_C"));
    Fire(g["GiveGold"], g["Hero0"], 1002, params.data());
    r = c.Ask("pe_profile_stop", json::object(), 20000);
    const int kept = Get(r, "/trace/snap_rings/0/written", -1);
    check("REST.21 a call under another class's name is not snapped", kept == 4, Body(r).dump());
    check("REST.22 ...and its row says two were here", Get(RowOf(c.Ask("pe_profile_get")["functions"], "func_name", "GiveGold"), "/reused", false));

    // Pages end by size, and the next begins where the last one ended.
    const uint16_t sizeWas = *reinterpret_cast<uint16_t*>(B(g["GiveGold"]) + 0xB6);
    Put16(g["GiveGold"], 0xB6, 2048);
    r = start({ { "bytes", 32 * kMB }, { "snapshots", { { "bytes", 64 * kMB }, { "per_ring_per_s", 100000 }, { "total_per_s", 100000 }, { "funcs", { item("GiveGold", "BP_Hero_C", 2048) } },
              { "stacks", { { "depth", 62 }, { "per_ring_per_s", 100000 }, { "total_per_s", 100000 }, { "funcs", { item("Rename", "BP_Hero_C", 32) } } } } } } });
    check("REST.30 setup", Get(r, "/trace/names/chosen", 0) == 1 && Get(r, "/trace/names/stacks", 0) == 1, r.dump());
    for (int i = 0; i < 300; ++i) { memcpy(params.data(), &i, 4); Fire(g["GiveGold"], g["Hero0"], 1000 + i, params.data()); }
    int calls = 0;
    const auto called = [&](int n) { return [&, n] { for (int i = 0; i < n; ++i) Dispatch(g["Rename"], g["Hero0"], 2000 + calls++, params.data()); }; };
    Rung<64, 1>(called(1)); Rung<64, 2>(called(1)); Rung<64, 3>(called(3498));
    r = c.Ask("pe_profile_stop", json::object(), 20000);
    for (const char* kind : { "params", "stack" }) {
        uint64_t next = 0, orphans = 0;
        int pages = 0, rows = 0;
        size_t most = 0;
        bool inOrder = true;
        for (; pages < 40; ++pages) {
            const json p = c.Ask("pe_snap_get", { { "ring", 0 }, { "kind", kind }, { "from", next }, { "max", 4096 } }, 30000);
            const size_t n = Len(p, "items");
            if (!Ok(p) || n == 0) break;
            most = (std::max)(most, p.dump().size());
            for (const auto& i : p["items"]) inOrder = inOrder && i.value("index", ~0ull) == next + (&i - &p["items"][0]);
            rows += static_cast<int>(n);
            orphans += Get<uint64_t>(p, "/orphans", 99);
            next = Get<uint64_t>(p, "/next", 0);
        }
        const bool stack = std::string(kind) == "stack";
        check(stack ? "REST.32 who called, a page at a time" : "REST.31 what it was given, a page at a time", pages >= 2 && inOrder && orphans == 0 && rows == (stack ? 3500 : 600) && most < (2u << 20),
              std::to_string(pages) + " pages, " + std::to_string(rows) + " rows, " + std::to_string(most) + " bytes, orphans " + std::to_string(orphans) + (inOrder ? "" : ", out of order") + " " + r.dump().substr(0, 900));
    }
    Put16(g["GiveGold"], 0xB6, sizeWas);

    // Whoever started a recording takes it along; another client that leaves does not.
    {
        Client owner(8101), guest(8102);
        owner.Ask("pe_profile_start", { { "trace", { { "bytes", 32 * kMB } } } }, 20000);
        guest.Ask("pe_profile_get");
        guest.Close();
        Fire(g["Delay"], g["Mover0"], 1000);
        owner.Ask("pe_profile_stop");
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        check("REST.40 another client left: the recording stays", Get(c.Ask("pe_trace_get"), "/allocated", false) && Get(c.Ask("pe_profile_get"), "/distinct_funcs", 0) == 1);
        owner.Close();
        check("REST.41 its own left: it goes", waitFor([&] { return !Get(c.Ask("pe_trace_get"), "/allocated", true); }, 5000) && Get(c.Ask("pe_profile_get"), "/distinct_funcs", -1) == 0);
    }
    c.Ask("pe_profile_start", { { "trace", { { "bytes", 32 * kMB } } } }, 20000);
    Fire(g["Delay"], g["Mover0"], 1000);
    c.Ask("pe_profile_stop");
    check("REST.42 a release says it did", Get(c.Ask("pe_trace_release"), "/released", false) && !Get(c.Ask("pe_trace_get"), "/allocated", true));

    g.all = was;
    g.at = names;
    renew();
}

static void Gaps() {
    blk("GAP: an upper bound, bytes with no name, a target that is not where it was said, and one row among others");
    Game& g = Play();
    Client c(8001);
    auto sid = [](const json& r) { return Get<uint64_t>(r, "/session_id", 0); };

    json r = c.Ask("begin_value_scan", { { "data_type", "Int32" }, { "value", "11" } });
    const uint64_t s = sid(r);
    r = c.Ask("refine_value_scan", { { "session_id", s }, { "scan_type", "Between" }, { "value", "1" }, { "value2", "5" } });
    check("GAP.01 a number past the upper bound goes", s != 0 && Ok(r) && Get(r, "/total", -1) == 0, Body(r).dump());

    // Two numbers no property covers.
    Put32(g["Hero0"], 0x6C, 31777); Put32(g["Hero0"], 0x8C, 31777);
    const json two = { { { "value", "31777" } }, { { "value", "31777" } } };
    r = c.Ask("begin_group_scan", { { "values", two }, { "native_c", true } });
    check("GAP.02 a slot says its number has no property, and how wide it was read", Get(r, "/total", -1) == 1 && Get(r, "/candidates/0/slots/0/is_native_c", false)
          && !Str(r, "/candidates/0/slots/0/guessed_type").empty() && Get(r, "/candidates/0/slots/1/is_native_c", false), Body(r).dump());
    r = c.Ask("query_group_slot_leaves", { { "session_id", sid(r) }, { "instance_addr", Hex(g["Hero0"]) }, { "slot_index", 0 } });
    check("GAP.03 ...and so does each it could be", Len(r, "leaves") >= 2 && Get(r, "/leaves/1/is_native_c", false) && !Str(r, "/leaves/1/guessed_type").empty(), Body(r).dump());
    Put32(g["Hero0"], 0x6C, 0); Put32(g["Hero0"], 0x8C, 0);
    r = c.Ask("begin_group_scan", { { "values", { { { "value", "10" } }, { { "value", "100" } } } } });
    check("GAP.04 one with a property says neither", Get(r, "/total", -1) == 1 && !Has(r["candidates"][0]["slots"][0], "is_native_c") && !Has(r["candidates"][0]["slots"][0], "guessed_type"), Body(r).dump());

    // Where a path leads: the object it was told, wherever the address is.
    const uintptr_t h0 = g["Hero0"];
    auto path = [&](json q) { return Body(c.Ask("find_path_from_gworld", q)); };
    r = path({ { "target", Hex(h0 + 0x44) }, { "object_addr", Hex(h0) } });
    check("GAP.10 how far into its object the value is", Get(r, "/found", false) && Get(r, "/target_intra_offset", -1) == 0x44, r.dump());
    r = path({ { "target", Hex(h0 - 8) }, { "object_addr", Hex(h0) } });
    check("GAP.11 a value before it is in no part of it", Get(r, "/found", false) && Get(r, "/target_intra_offset", -1) == 0, r.dump());
    r = path({ { "target", Hex(h0 + 0x20000000) }, { "object_addr", Hex(h0) } });
    check("GAP.12 ...nor is one far past it", Get(r, "/found", false) && Get(r, "/target_intra_offset", -1) == 0, r.dump());
    r = path({ { "target", "0x7" }, { "container_depth", 3 } });
    check("GAP.13 a value nobody holds, however deep", !Get(r, "/found", true) && Str(r, "/status") == "invalid_target", r.dump());
    r = path({ { "target", Hex(h0) }, { "root_kind", "engine" } });
    check("GAP.14 no engine to start at: not found", Has(r, "found") && !Get(r, "/found", true) && Str(r, "/status") == "no_engine", r.dump());

    r = Body(c.Ask("get_ce_pointer_info", { { "addr", Hex(h0) } }));
    uintptr_t module = 0;
    Renge::TryStrToAddr(Str(r, "/module_base"), module);
    check("GAP.15 where the object array is, from the module", module != 0 && Str(r, "/gobjects_rva") == Hex(g_cachedGObjects - module) && Get(r, "/objects_offset", -1) == Aura::GetObjectsOffset(), r.dump());

    // A parameter says only what it has.
    Ubel::ParamField p;
    p.name = "Mode"; p.typeName = "ByteProperty";
    json j = ParamFieldToJson(p);
    bool none = true;
    for (const char* key : { "bool_mask", "bool_native", "enum", "opt_layout", "opt_inner_type", "opt_inner_size", "struct", "obj_class", "sub" }) none = none && !j.contains(key);
    check("GAP.20 a plain parameter", none && j["name"] == "Mode" && j["array_dim"] == 1, j.dump());
    p.boolMask = 4; p.boolNative = true; p.enumName = "EMode"; p.optLayout = 2; p.optInnerType = "IntProperty"; p.optInnerSize = 4;
    p.structType = "Kit"; p.objClass = "Hero";
    p.sub.push_back(Ubel::ParamField{});
    j = ParamFieldToJson(p);
    check("GAP.21 one with everything", j["bool_mask"] == 4 && j["bool_native"] == true && j["enum"] == "EMode" && j["opt_layout"] == 2 && j["opt_inner_type"] == "IntProperty"
          && j["opt_inner_size"] == 4 && j["struct"] == "Kit" && j["obj_class"] == "Hero" && j["sub"].size() == 1, j.dump());

    // The hold that was set, among others of its class and of its name.
    {
        std::lock_guard<std::mutex> lk(g_forceMu);
        g_forced.clear();
        for (const auto& [cls, field, templates] : { std::tuple{ "C", "G", 98 }, std::tuple{ "D", "F", 99 } }) {
            Solide::ForcedFieldInfo f;
            f.className = cls; f.fieldName = field; f.templatesSkipped = templates; f.poolTruncated = false;
            g_forced.push_back(f);
        }
    }
    r = c.Ask("force_field", { { "class_name", "C" }, { "field_name", "F" }, { "on", true } });
    check("GAP.30 a hold answers with its own numbers", Get(r, "/templates_skipped", 0) == 4 && Get(r, "/truncated", false), r.dump());
    { std::lock_guard<std::mutex> lk(g_forceMu); g_forced.clear(); }

    Forget();
    r = c.Ask("fly_set", { { "preset", 0 } });
    check("GAP.31 the first set of keys is one", Ok(r) && Called("fly preset 0") == 1, r.dump() + Joined());
    r = c.Ask("teleport_save_marker", { { "slot", 2 } });
    check("GAP.32 a marker that cannot be read back is saved without its place", Ok(r) && Get(r, "/code", -1) == 0 && !Has(r, "x") && !Has(r, "map"), r.dump());
    g_rc = Wirbel::TP_ERR_MAP_MISMATCH;
    r = c.Ask("teleport_recall_marker", { { "slot", 2 } });
    check("GAP.33 ...and another map's says which map this is", Get(r, "/code", 0) == Wirbel::TP_ERR_MAP_MISMATCH && !Has(r, "markerMap") && Str(r, "/map") == "MapB", r.dump());
    g_rc = 0;

    // What runs every frame is followed as any other, unless it is asked out.
    for (const bool out : { false, true }) {
        c.Ask("pe_profile_start", json::object(), 20000);
        for (int i = 0; i < 400; ++i) Fire(g["Delay"], g["Mover0"], 1000 + i * 16);
        c.Ask("pe_profile_stop", json::object(), 20000);
        const bool everyFrame = Get(c.Ask("pe_profile_get", { { "skip_per_frame", true } }), "/per_frame_hidden", 0) == 1;
        json q = { { "bytes", 32ull << 20 } };
        if (out) q["exclude_per_frame"] = true;
        c.Ask("pe_profile_start", { { "trace", q } }, 20000);
        Fire(g["Delay"], g["Mover0"], 9000);
        Fire(g["GiveGold"], g["Hero0"], 9001, std::vector<uint8_t>(2048).data());
        r = c.Ask("pe_profile_stop", json::object(), 20000);
        check(out ? "GAP.36 ...two records of the one that is left" : "GAP.35 two records of each of two calls", everyFrame && Get(r, "/trace/written", 0) == (out ? 2 : 4), std::to_string(everyFrame) + Body(r).dump());
    }
    c.Ask("pe_trace_release");

    // Two clients, each with a watch of its own.
    static volatile uint32_t mine = 0x01010101, its = 0x02020202;
    const std::string atMine = Renge::AddrToStr(reinterpret_cast<uintptr_t>(&mine)), atIts = Renge::AddrToStr(reinterpret_cast<uintptr_t>(&its));
    Client b(8002);
    c.Ask("watch", { { "addr", atMine }, { "size", 4 }, { "interval_ms", 50 } });
    b.Ask("watch", { { "addr", atIts }, { "size", 4 }, { "interval_ms", 50 } });
    Sleep(150);
    c.events.clear(); b.events.clear();
    b.Ask("get_god_mode");
    check("GAP.40 a client is sent its own watch and no other", b.events.size() == 1 && Str(b.events[0], "/addr") == atIts, std::to_string(b.events.size()));
    Forget();
    b.Close();
    waitFor([] { return Logged("Client disconnected") == 1; }, 3000);
    Sleep(80);
    c.events.clear();
    c.Ask("get_god_mode");
    c.events.clear();
    Sleep(150);
    c.Ask("get_god_mode");
    check("GAP.41 another client leaves: this one's watch goes on", c.events.size() == 1 && Str(c.events[0], "/addr") == atMine && Get(c.Ask("unwatch", { { "addr", atMine } }), "/stopped", false), std::to_string(c.events.size()));
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("fern_pipe_test — the pipe server over real pipes\n");
#ifdef __SANITIZE_ADDRESS__
    // The AddressSanitizer build only: the banner and negative control build_dll.py --asan --run needs (a deliberate heap
    // overflow that must be reported).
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
    const std::pair<const char*, void (*)()> blocks[] = {
        { "lines", Lines }, { "numbers", Numbers }, { "throws", Throws }, { "connections", Connections }, { "leaves", Leaves }, { "stops", Stops },
        { "owners", Owners }, { "camera", Camera }, { "watches", Watches }, { "scans", Scans }, { "version", Version },
        { "state", State }, { "features", Features },
        { "objects", Objects }, { "classes", Classes }, { "properties", Properties }, { "memory", Memory }, { "instances", Instances },
        { "worlds", Worlds }, { "values", Values }, { "groups", Groups }, { "lookups", Lookups }, { "shapes", Shapes }, { "links", Links }, { "hunts", Hunts }, { "facts", Facts }, { "rolls", Rolls }, { "perks", Perks }, { "rims", Rims }, { "rests", Rests }, { "gaps", Gaps }, { "invokes", Invokes }, { "profiles", Profiles }, { "tables", Tables }, { "snapshots", Snapshots }, { "traces", Traces }, { "fields", Fields },
    };
    for (const auto& [name, run] : blocks)
        if (argc < 2 || strcmp(argv[1], name) == 0) run();
    WriteWhole();
    if (g_server) { StopIt(*g_server); g_server.reset(); }
    printf("\n%d checks, %d failures\n", g_pass + g_fail, g_fail);
    fflush(stdout);
    ExitProcess(g_fail == 0 ? 0 : 1);   // the abandoned server of EXIT.01 still owns threads: no static destructors
}
