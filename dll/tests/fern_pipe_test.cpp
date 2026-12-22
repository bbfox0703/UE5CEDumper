// fern_pipe_test.cpp
// UE5CEDumper — the pipe server (Fern.cpp) over real named pipes: its connections, its stop, who owns what a client
// turned on, and the commands that only pass a request on.
//
// WHAT IT DRIVES
//   The framing of requests and replies; the instance limit and who holds the connections; a client that leaves in the
//   middle of a command; Stop, from every place a thread can be parked; a restart beside a connection the stop could not
//   end; the hold ledger's owners, an if_free refusal and what goes when a client leaves; the debug-camera release that
//   stays owed; the watches; the scan and rescan jobs; the version override; and each gameplay command's arguments and
//   reply.
//
// WHAT IS FAKED
//   * The client's process id (one seam): several clients of this test are then several processes.
//   * The gameplay modules, Stark and Frieren's half: each records what it was asked and answers what the block chose.
//   * Genau's sweeps, which would search this process, and Flamme's writes, which would reach the user's hint cache.
//   The pipes, the threads, the ledger (Voll), the watch slots (Kanne), Sense and Aura's side are the real ones.

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>   // getenv_s: the AddressSanitizer build's negative control
#include <atomic>
#include <chrono>
#include <cstring>
#include <deque>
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
extern "C" uintptr_t UE5_GetObjectClass(uintptr_t) { return 0; }
extern "C" uintptr_t UE5_FindFunctionByName(uintptr_t, const char*) { return 0; }
extern "C" int32_t UE5_CallProcessEventDirect(uintptr_t, uintptr_t, uintptr_t) { return 0; }
extern "C" int32_t UE5_CallProcessEvent(uintptr_t, uintptr_t, uintptr_t) { return 0; }
extern "C" int32_t UE5_CallProcessEventEx(uintptr_t, uintptr_t, uintptr_t, uint32_t) { return 0; }
static std::atomic<bool> g_hookActive{true}, g_hookInstalls{true};
extern "C" bool UE5_EnsureGameThreadHook() {
    Call("ensure hook");
    if (g_hookInstalls) g_hookActive = true;
    return g_hookActive;
}
extern "C" bool UE5_IsGameThreadHookActive() { return g_hookActive; }
extern "C" int UE5_GetProcessEventOffset() { return 0x260; }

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
namespace FrierenInvoke { bool PrepareObjectParams(uintptr_t, uint8_t*, size_t, bool, std::string&) { return true; } }

// ── the fakes: Stark ────────────────────────────────────────────────────────────────────────────────────────────

static std::atomic<bool> g_hasOriginal{true};
static std::atomic<uint64_t> g_sinceFire{10};
static std::atomic<int32_t> g_timeoutMs{5000};
static std::vector<std::pair<uint64_t, int32_t>> g_outstanding;
static int32_t g_dropped = 0;
static uint64_t g_blocker = 0;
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
uintptr_t HookedAddress() { return 0; }
uint64_t LastInvokeBlocker() { return g_blocker; }
uint64_t IfFreeBlocker(uint64_t) { return 0; }
std::vector<std::pair<uint64_t, int32_t>> OutstandingInvokes() { return g_outstanding; }
int32_t DropQueuedInvokesOf(uint64_t owner) { Call("drop invokes of %llu", (unsigned long long)owner); return g_dropped; }
InvokeOwnerScope::InvokeOwnerScope(uint64_t owner, bool ifFree) : m_prevOwner(t_owner), m_prevIfFree(t_ifFree) {
    t_owner = owner;
    t_ifFree = ifFree;
}
InvokeOwnerScope::~InvokeOwnerScope() { t_owner = m_prevOwner; t_ifFree = m_prevIfFree; }
}  // namespace Stark

// ── the fakes: the gameplay modules ─────────────────────────────────────────────────────────────────────────────

namespace Laufen {
static KnobInfo Knob(int32_t k) {
    KnobInfo i;
    i.resolved = true; i.current = 600 + k; i.base = 300 + k; i.multiplier = 2; i.active = On("knob" + std::to_string(k));
    i.ownerAddr = 0x1000 + k; i.fieldOffset = 0x20 + k; i.fieldName = "Knob" + std::to_string(k);
    return i;
}
static GravDirInfo Dir() {
    GravDirInfo g;
    g.resolved = true; g.x = 1; g.y = 2; g.z = 3; g.active = On("gravdir");
    g.ownerAddr = 0x1010; g.fieldOffset = 0x30; g.fieldName = "GravityDirection";
    return g;
}
int32_t GetSnapshot(Snapshot& out) {
    out.hasCmc = true; out.cmcAddr = 0xCC;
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
    return d;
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
    ForcedFieldInfo f;
    f.className = cls; f.fieldName = field; f.kind = kind; f.value = value; f.held = g_heldCount;
    f.poolTruncated = true; f.templatesSkipped = 4; f.sampleOwner = 0x3000; f.sampleOffset = 0x50;
    std::lock_guard<std::mutex> lk(g_forceMu);
    for (auto& was : g_forced)
        if (was.className == f.className && was.fieldName == f.fieldName) { was = f; return g_heldCount; }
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
    s.code = g_rc; s.active = On("fly"); s.noclip = On("noclip"); s.hasCmc = true; s.cmcAddr = 0xCC; s.preset = g_flyPreset;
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
namespace Edel { CurrentTargetResult DetectCurrentTarget(int32_t) { return {}; } }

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
    if (g_gengine) { e.GEngine = g_gengine; e.gengineMethod = "aob"; e.gengineAobPos = 5; e.gengineAobLen = 9; }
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
    g_hookActive = true; g_hookInstalls = true; g_hasOriginal = true; g_sinceFire = 10; g_outstanding.clear(); g_dropped = 0;
    g_heldCount = 3; g_forceState = 0; g_throwText.clear(); g_throwOdd = false; g_parentRel = false; g_landingKnown = true;
    g_moves = true; g_resolved = true; g_hasPawn = true; g_marker = {}; g_initHeld = false; g_climb = {}; g_replace = {};
    g_sweepGObjects = 0; g_sweepGWorld = 0; g_sweepMany.clear(); g_validateOk = true; g_gengine = 0; g_hints = {};
    g_saveOk = true; g_scanOk = true; g_pidUnreadable = false; g_blocker = 0;
    g_cachedGObjects = g_cachedGNames = g_cachedGWorld = g_cachedGEngine = 0;
    g_cachedGObjectsMethod = g_cachedGWorldMethod = "aob"; g_cachedGEngineMethod = nullptr; g_cachedVersionTooOld = false;
    g_cachedUEVersion = g_cachedPreLadderUEVersion = 504; g_cachedIsUserOverride = false; g_cachedIsLowConfidence = false;
    g_cachedVersionDetected = true; g_cachedAutoPending = false; g_cachedPreLadderLowConfidence = false;
    g_cachedPublisherThumbprint = nullptr;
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
    leaves.Close();
    check("LEAVE.03 the command of the one that left is cut", waitFor([&] { return slow.cut.load(); }, 1500));
    check("LEAVE.04 ...and the other client's goes on", !other.cut && other.inside == 1);
    check("LEAVE.05 a thread no client owns was asked too, until that client is gone",
          waitFor([] { return !Tot::g_perCommand.load(); }, 1500) && Logged("client gone mid-command") == 1
          && Logged("per-command cancel cleared") == 1);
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
}

static void Version() {
    blk("VERSION: the user's word on the engine's version");
    Serve();
    Client a(8001);
    json r = a.Ask("init");
    check("VERSION.01 what is known", Get(r, "/ue_version", 0) == 504 && Get(r, "/version_detected", false) && !Get(r, "/is_user_override", true)
          && Get(r, "/build_number", -1) == BuildStamp::BuildNumber() && Str(r, "/build_git") == BuildStamp::GitShort()
          && Str(r, "/publisher_thumbprint").empty(), r.dump());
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
    g_cachedIsLowConfidence = true;
    r = a.Ask("set_ue_version_override", { { "version", 502 } });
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
    r = a.Ask("set_invoke_timeout", { { "timeout_ms", 0 }, { "persist", false } });
    check("VERSION.15 0 is the default again", Get(r, "/invoke_timeout_ms", 0) == 5000 && !Get(r, "/persisted", true), r.dump());
}

static void State() {
    blk("STATE: the pointers, and the DLL's own health");
    Serve();
    Client a(8001);
    g_cachedGObjects = 0x1234;
    g_cachedGWorldAob = "48 8B";
    g_cachedGEngineScanAddr = 0xA4;   // an applied rescan of an earlier block looked GEngine up again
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
        { "lines", Lines }, { "throws", Throws }, { "connections", Connections }, { "leaves", Leaves }, { "stops", Stops },
        { "owners", Owners }, { "camera", Camera }, { "watches", Watches }, { "scans", Scans }, { "version", Version },
        { "state", State }, { "features", Features },
    };
    for (const auto& [name, run] : blocks)
        if (argc < 2 || strcmp(argv[1], name) == 0) run();
    if (g_server) { StopIt(*g_server); g_server.reset(); }
    printf("\n%d checks, %d failures\n", g_pass + g_fail, g_fail);
    fflush(stdout);
    ExitProcess(g_fail == 0 ? 0 : 1);   // the abandoned server of EXIT.01 still owns threads: no static destructors
}
