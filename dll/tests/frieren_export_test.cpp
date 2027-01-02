// frieren_export_test.cpp
// UE5CEDumper — the C ABI and the session's life (Frieren.cpp) over a fake world, a fake scan and fake modules.
//
// WHAT IT DRIVES
//   UE5_Init and what each end of a scan leaves behind; the two GObjects recoveries, the GWorld recovery and the version
//   ladder's live half; UE5_AutoStart, UE5_Shutdown and the hand-off to a later copy; the pipe's start, deferral and
//   stop, against real named pipes; the ProcessEvent slot search over vtables and function bodies built here, its
//   budgets, the post-install verdict and every route a call can take; the debug camera's Set; and each export: its
//   forwarding, its refusal and its out-parameters.
//
// WHAT IS FAKED
//   * Genau's scans and probes, which would search this process: each is a function the block arms (Fx...).
//   * Stark (the hook and the queue), Fern (the server), Mimic's poller, Land's routing and every feature module: each
//     records what it was asked and answers what the block chose.
//   * The game: classes, objects, vtables and functions in this process's own memory. Aura, Ubel, Serie and Macht, which
//     read them, are the real ones (ue5_testcore).
//
// WHY IT #includes THE .cpp
//   The init latch, the ProcessEvent state and the camera's queued toggle are file statics, and a block must be able to
//   start from none of them set.

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>   // getenv_s: the AddressSanitizer build's negative control
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <vector>

#include "Aura.h"
#include "Fern.h"
#include "Flamme.h"
#include "Genau.h"
#include "Grausam.h"
#include "Grimoire.h"
#include "Land.h"
#include "Macht.h"
#include "Mimic.h"
#include "Serie.h"
#include "Stark.h"
#include "Tot.h"
#include "Ubel.h"

// ── what the fakes record. Declared before Frieren.cpp, whose static server is destroyed first ──────────────────

static std::mutex g_mu;
static std::vector<std::string> g_log;     // every line logged, formatted
static std::vector<std::string> g_calls;   // what the modules were asked, in order
static void Line(std::vector<std::string>& into, const char* fmt, va_list ap) {
    char b[1024];
    vsnprintf(b, sizeof b, fmt, ap);
    std::lock_guard<std::mutex> lk(g_mu);
    into.emplace_back(b);
}
static void Call(const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(g_calls, fmt, ap); va_end(ap); }
namespace Sein {
void Info(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(g_log, fmt, ap); va_end(ap); }
void Warn(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(g_log, fmt, ap); va_end(ap); }
void Error(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(g_log, fmt, ap); va_end(ap); }
void Debug(const char*, const char*, ...) {}
void Summary(const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(g_log, fmt, ap); va_end(ap); }
void SetChannel(LogChannel) {}
}  // namespace Sein

// ── the seams into the scan: Genau searches the process, and Flamme writes the user's hint cache ────────────────

namespace Genau {
bool FxFindAll(EnginePointers& out, ScanProgressFn progress);
bool FxValidate(uint32_t ueVersion);
uintptr_t FxGEngine(EnginePointers& out);
uintptr_t FxStatic(int* stride, bool* cancelled, int* objOff, bool* ue58, bool* licensee);
size_t FxCandidates(std::vector<uintptr_t>& out, uintptr_t avoid, size_t max, bool* cancelled);
uintptr_t FxExtraGWorld();
uintptr_t FxEngineGWorld();
}  // namespace Genau
namespace Flamme { void FxMethod(const char* peHash, const char* method); }

// The process a start finds itself in, and whether it gets a thread.
static const wchar_t* g_hostExe = nullptr;
static bool g_noThread = false;
static DWORD WINAPI FxHostName(HMODULE m, wchar_t* out, DWORD cap) {
    if (!g_hostExe) return GetModuleFileNameW(m, out, cap);
    wcscpy_s(out, cap, g_hostExe);
    return static_cast<DWORD>(wcslen(g_hostExe));
}
static HANDLE WINAPI FxThread(LPSECURITY_ATTRIBUTES sa, SIZE_T stack, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD flags, LPDWORD id) {
    return g_noThread ? nullptr : CreateThread(sa, stack, fn, arg, flags, id);
}

#define FindAll FxFindAll
#define ValidateAndFixOffsets FxValidate
#define ResolveGEngineDeferred FxGEngine
#define FindGObjectsStaticStruct FxStatic
#define CollectGObjectsCandidates FxCandidates
#define ExtraScanGWorld FxExtraGWorld
#define RecoverGWorldViaEngine FxEngineGWorld
#define UpdateGObjectsMethod FxMethod
#define GetModuleFileNameW FxHostName
#define CreateThread FxThread
#undef LOG_CAT   // Routine.h brought Sein.h's empty default in; Frieren.cpp names its own
#include "../src/Frieren.cpp"  // NOLINT -- see "WHY IT #includes THE .cpp" above
#undef FindAll
#undef ValidateAndFixOffsets
#undef ResolveGEngineDeferred
#undef FindGObjectsStaticStruct
#undef CollectGObjectsCandidates
#undef ExtraScanGWorld
#undef RecoverGWorldViaEngine
#undef UpdateGObjectsMethod
#undef GetModuleFileNameW
#undef CreateThread

// ── harness ─────────────────────────────────────────────────────────────────────────────────────────────────────

static int g_pass = 0, g_fail = 0;
static void check(const char* label, bool cond, const std::string& got = {}) {
    if (cond) { ++g_pass; return; }
    ++g_fail;
    printf("  FAIL  %s%s%s\n", label, got.empty() ? "" : "   got: ", got.c_str());
}
static void blk(const char* name) { printf("- %s\n", name); }
static std::string num(double v) { char b[64]; snprintf(b, sizeof b, "%.9g", v); return b; }
static std::string hex(uintptr_t v) { char b[32]; snprintf(b, sizeof b, "0x%llX", (unsigned long long)v); return b; }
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
static std::vector<std::string> Calls() { std::lock_guard<std::mutex> lk(g_mu); return g_calls; }
static size_t Called(const char* what) {
    size_t n = 0;
    for (const auto& c : Calls()) n += c == what;
    return n;
}
static std::string Joined() {
    std::string s;
    for (const auto& c : Calls()) s += (s.empty() ? "" : " | ") + c;
    return s;
}
static void Forget() { std::lock_guard<std::mutex> lk(g_mu); g_log.clear(); g_calls.clear(); }

// ── the fakes: the scan ─────────────────────────────────────────────────────────────────────────────────────────

static Genau::EnginePointers g_found;                 // what the scan finds
static std::function<void()> g_onScan, g_onValidate;  // what happens during it, and during the offsets probe
static bool g_validateOk = true;
static uintptr_t g_static = 0, g_extraGWorld = 0, g_engineGWorld = 0, g_gengine = 0;
static bool g_staticCancelled = false, g_candidatesCancelled = false;
static std::vector<uintptr_t> g_candidates;
static uint32_t g_validatedFor = 0;
namespace Genau {
bool FxFindAll(EnginePointers& out, ScanProgressFn progress) {
    Call("scan");
    if (progress) progress(3, "scanning");
    out = g_found;
    if (g_onScan) g_onScan();
    return true;
}
bool FxValidate(uint32_t v) { Call("validate"); g_validatedFor = v; if (g_onValidate) g_onValidate(); return g_validateOk; }
uintptr_t FxGEngine(EnginePointers& out) {
    Call("gengine");
    if (g_gengine) {
        out.GEngine = g_gengine; out.gengineMethod = "aob"; out.gengineAobPos = 3; out.gengineAobLen = 7;
        out.genginePatternId = "GENG_X"; out.gengineScanAddr = 0x77; out.gengineAob = "48 8D"; out.gengineExport = "?GEngine";
    }
    return g_gengine;
}
uintptr_t FxStatic(int* stride, bool* cancelled, int* objOff, bool* ue58, bool* licensee) {
    Call("static struct");
    *stride = 24; *objOff = 0; *ue58 = false; *licensee = false; *cancelled = g_staticCancelled;
    return g_static;
}
size_t FxCandidates(std::vector<uintptr_t>& out, uintptr_t avoid, size_t, bool* cancelled) {
    Call("candidates avoiding %llX", (unsigned long long)avoid);
    out = g_candidates;
    *cancelled = g_candidatesCancelled;
    return out.size();
}
uintptr_t FxExtraGWorld() { Call("extra gworld"); return g_extraGWorld; }
uintptr_t FxEngineGWorld() { Call("engine gworld"); return g_engineGWorld; }
}  // namespace Genau
namespace Flamme { void FxMethod(const char*, const char* method) { Call("hint cache %s", method); } }

// ── the fakes: Stark ────────────────────────────────────────────────────────────────────────────────────────────

static std::atomic<bool> g_hookActive{false};
static bool g_installOk = true, g_hasOriginal = false, g_refusalStands = false;
static uintptr_t g_hookedAt = 0;
static std::atomic<uint64_t> g_fires{0};
static uint64_t g_owner = 0;
static bool g_ifFree = false;
static uint64_t g_lastQueuedId = 0;
struct Enqueued { uintptr_t inst, func, params; size_t size; bool drop; };
static std::vector<Enqueued> g_enqueued;
static std::function<int32_t(const Enqueued&, std::shared_future<int32_t>*)> g_onEnqueue;
namespace Stark {
bool InstallHook(uintptr_t at) {
    Call("install %llX", (unsigned long long)at);
    if (!g_installOk) return false;
    g_hookedAt = at;
    g_hookActive = true;
    return true;
}
bool RefusalStands(uintptr_t) { return g_refusalStands; }
void RemoveHook() { Call("remove hook"); g_hookActive = false; }
void Shutdown() { Call("stark shutdown"); g_hookActive = false; }
bool IsHookActive() { return g_hookActive; }
void SetInvokeTimeoutMs(int32_t) {}
bool CurrentInvokeIfFree() { return g_ifFree; }
uint64_t CurrentInvokeOwner() { return g_owner; }
uint64_t LastEnqueuedId() { return g_lastQueuedId; }
bool RetagQueued(uint64_t id, uint64_t owner) { Call("retag %llu -> %llu", (unsigned long long)id, (unsigned long long)owner); return true; }
uint64_t GetHookFireCount() { return g_fires; }
uint64_t GetGameThreadFireCount() { return g_fires; }
uint64_t GetOtherThreadFireCount() { return 0; }
void ApplyGameThreadValidation(uint64_t game, uint64_t other) { Call("game thread %llu/%llu", (unsigned long long)game, (unsigned long long)other); }
uintptr_t HookedAddress() { return g_hookedAt; }
bool HasOriginal() { return g_hasOriginal; }
int32_t CallOriginalSEH(uintptr_t i, uintptr_t f, uintptr_t p) {
    Call("trampoline %d", static_cast<int>(i != 0 && f != 0 && p == 0x77));
    return 0;
}
static int32_t g_ownRc = 0;
static std::function<void(uint8_t*)> g_onOwn;   // what the function called directly does with its parameters
int32_t CallAddressAsOwnSEH(uintptr_t pe, uintptr_t i, uintptr_t f, uintptr_t p) {
    Call("own call %llX %d", (unsigned long long)pe, static_cast<int>(i != 0 && f != 0 && p == 0x77));
    if (g_onOwn) g_onOwn(reinterpret_cast<uint8_t*>(p));
    return g_ownRc;
}
int32_t EnqueueInvoke(uintptr_t i, uintptr_t f, uintptr_t p, size_t n, bool drop, std::shared_future<int32_t>* queued) {
    g_enqueued.push_back({ i, f, p, n, drop });
    return g_onEnqueue ? g_onEnqueue(g_enqueued.back(), queued) : 0;
}
}  // namespace Stark

// ── the fakes: the pipe server, the mailbox and the later copy ──────────────────────────────────────────────────

static bool g_serverStarts = true, g_stopLeavesStraggler = false;
static std::function<void()> g_onServerStop;   // what a connection does while the server stops
bool Fern::Start() {
    Call("server start");
    if (!g_serverStarts) return false;
    m_running = true;
    Tot::ResetShutdown();
    return true;
}
void Fern::Stop(bool) {
    Call("server stop");
    if (g_onServerStop) g_onServerStop();
    m_running = false;
    m_conns.clear();
    if (g_stopLeavesStraggler) m_conns.push_back(std::make_shared<Connection>());
}

extern "C" __declspec(dllexport) Mimic::MailboxData g_invokeMailbox{};
static std::function<void()> g_onPollerStart;
static bool g_stoppedWithoutFlag = false;   // something was told to stop before the shutdown flag was up
static void SeenStopping() { if (!Tot::ShutdownRequested()) g_stoppedWithoutFlag = true; }
namespace Mimic {
void StartThread() { Call("poller start"); if (g_onPollerStart) g_onPollerStart(); }
void StopThread(bool clearMailbox) { SeenStopping(); Call("poller stop %d", clearMailbox ? 1 : 0); }
uintptr_t GetAddress() { return reinterpret_cast<uintptr_t>(&g_invokeMailbox); }
}  // namespace Mimic

static std::atomic<Land::YieldState> g_yield{Land::YieldState::None};
static std::mutex g_startMu;
static bool g_retireInFlight = false;
static std::function<void()> g_onRetire;
static Land::YieldReply g_beginYield = Land::YIELD_DONE;
static Land::Routing g_route{};
static std::string g_routed;   // the export RouteExport was asked for last
static bool g_routing = false;
namespace Land {
YieldState State() { return g_yield; }
void RetireEarlierCopies() { Call("retire earlier copies"); if (g_onRetire) g_onRetire(); }
bool RetireInFlight() { return g_retireInFlight; }
YieldReply BeginYield(HMODULE) {
    if (g_beginYield == YIELD_DONE) g_yield = YieldState::Yielding;
    return g_beginYield;
}
void FinishYield() { Call("yield finished"); g_yield = YieldState::Yielded; }
std::unique_lock<std::mutex> LockStart() { return std::unique_lock<std::mutex>(g_startMu); }
Routing RouteExport(const char* name) {
    if (!g_routing) return {};
    g_routed = name;
    return g_route;
}
HopScope::HopScope() {}
HopScope::~HopScope() {}
}  // namespace Land

// ── the fakes: the features. Each answers what it was asked, so an argument lost on the way shows ───────────────

static const char* g_throwIn = "";
static void Ask(const char* what) {
    SeenStopping();
    Call("%s", what);
    if (strcmp(g_throwIn, what) == 0) throw std::runtime_error(what);
}
static int32_t g_rc = 0;
static Wirbel::Pose g_pose{};
static Wirbel::Marker g_marker{};
static Wirbel::Pov g_pov{};
static bool g_parentRel = false, g_landingKnown = true, g_cursor = false;
namespace Wirbel {
int32_t GetPose(Pose& out, char* map, int32_t cap, uint8_t*, bool* rel) {
    Call("GetPose");
    out = g_pose;
    if (map && cap > 0) snprintf(map, static_cast<size_t>(cap), "%s", g_marker.MapName);
    if (rel) *rel = g_parentRel;
    return g_rc;
}
int32_t GetPov(Pov& out) { out = g_pov; return g_rc; }
int32_t SaveMarker(int32_t slot) { Call("SaveMarker %d", slot); return g_rc; }
int32_t RecallMarker(int32_t slot, bool force, uint8_t*) { Call("RecallMarker %d %d", slot, force ? 1 : 0); return g_rc; }
int32_t RecallExplicit(const Pose& p, bool rot, uint8_t*, bool keep) {
    Call("RecallExplicit %g %g %g %g %g %g %d %d", p.X, p.Y, p.Z, p.Pitch, p.Yaw, p.Roll, rot ? 1 : 0, keep ? 1 : 0);
    return g_rc;
}
int32_t TeleportToCursor(double z, int32_t channel, bool center, Pose*, uint8_t*, bool*) {
    Call("TeleportToCursor %g %d %d", z, channel, center ? 1 : 0);
    return g_rc;
}
int32_t GetMarker(int32_t slot, Marker& out) { Call("GetMarker %d", slot); out = g_marker; return g_rc; }
int32_t ClearMarker(int32_t slot) { Call("ClearMarker %d", slot); return g_rc; }
int32_t RecallLast(uint8_t*) { Call("RecallLast"); return g_rc; }
int32_t GetLast(Marker& out) { Call("GetLast"); out = g_marker; return g_rc; }
int32_t TeleportRelative(double d, bool horizontal, Pose& out, uint8_t*, bool* known) {
    Call("TeleportRelative %g %d", d, horizontal ? 1 : 0);
    if (g_landingKnown) out = g_pose;
    if (known) *known = g_landingKnown;
    return g_rc;
}
int32_t SetMouseCursor(bool show, bool* state) { Call("SetMouseCursor %d", show ? 1 : 0); *state = g_cursor; return g_rc; }
int32_t GetMouseCursor(bool* state) { *state = g_cursor; return g_rc; }
}  // namespace Wirbel
namespace Solitar {
int32_t SetGodMode(bool on) { Call("SetGodMode %d", on ? 1 : 0); return g_rc; }
int32_t GetGodMode() { return g_rc; }
int32_t GetState(State& out) { out.want = 1; out.live = -1; out.resolvable = g_cursor; return g_rc; }
void Shutdown() { Ask("god mode ends"); }
}  // namespace Solitar
namespace Laufen {
int32_t SetKnobPercent(int32_t knob, double pct) { Call("SetKnobPercent %d %g", knob, pct); return g_rc; }
int32_t SetGravityDirection(double x, double y, double z) { Call("SetGravityDirection %g %g %g", x, y, z); return g_rc; }
void Shutdown() { Ask("movement ends"); }
}  // namespace Laufen
namespace Hemmung {
int32_t SetDilation(int32_t target, double v) { Call("SetDilation %d %g", target, v); return g_rc; }
int32_t ResetDilation(int32_t target) { Call("ResetDilation %d", target); return g_rc; }
void Shutdown() { Ask("time ends"); }
}  // namespace Hemmung
namespace Solide { void Shutdown() { Ask("force ends"); } }
namespace Dunste {
int32_t SetEnabled(bool on) { Call("SetFly %d", on ? 1 : 0); return g_rc; }
int32_t SetSpeed(double v) { Call("SetFlySpeed %g", v); return g_rc; }
int32_t SetPreset(int32_t p) { Call("SetFlyPreset %d", p); return g_rc; }
int32_t SetNoclip(bool on) { Call("SetFlyNoclip %d", on ? 1 : 0); return g_rc; }
void Shutdown() { Ask("fly ends"); }
}  // namespace Dunste
namespace Schlacht {
int32_t SetEnabled(bool on, uint64_t owner) { Call("see-through %d owner %llu", on ? 1 : 0, (unsigned long long)owner); return 0; }
int32_t TakeLeftovers(uint64_t* out, int32_t cap) { if (out && cap > 0) out[0] = 0xABC; return 1; }
}  // namespace Schlacht
namespace Grausam { int SetForegroundLock(bool on) { Call("foreground lock %d", on ? 1 : 0); return 0; } }

// ── the fixture: names, memory and reflection ───────────────────────────────────────────────────────────────────

static uint8_t g_names[256][0x60];
static uintptr_t g_nameChunk[256];
static uintptr_t g_nameChunks[2];
static std::map<std::string, int32_t> g_nameIdx;
static int32_t FName(const char* s) {
    auto it = g_nameIdx.find(s);
    if (it != g_nameIdx.end()) return it->second;
    const int32_t i = static_cast<int32_t>(g_nameIdx.size()) + 1;   // index 0 is None
    if (i >= 256 || strlen(s) + 1 > sizeof g_names[0] - 0x10) { printf("fixture: name table full\n"); exit(2); }
    memcpy(g_names[i] + 0x10, s, strlen(s) + 1);
    g_nameChunk[i] = reinterpret_cast<uintptr_t>(g_names[i]);
    g_nameIdx.emplace(s, i);
    return i;
}
static std::vector<std::unique_ptr<uint8_t[]>> g_arena;
static uintptr_t Blob(size_t n = 0x200) {
    g_arena.emplace_back(new uint8_t[n]());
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
static uintptr_t Props(std::initializer_list<Prop> list) {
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

// ── the fixture: object arrays (the UE5 chunked FUObjectArray, 24-byte items) ───────────────────────────────────

struct ArrayFx {
    std::unique_ptr<uint8_t[]> items{ new uint8_t[Grimoire::OBJECTS_PER_CHUNK * 24]() };
    // One chunk, and zeros for as far as a probe that takes the table for a flat item array reads (Aura's deep pass):
    // what follows a bare pointer would be the stack, which holds other things on every run.
    std::unique_ptr<uintptr_t[]> table{ new uintptr_t[0x2000]() };
    alignas(16) uint8_t header[0x80] = {};
    ArrayFx() {
        table[0] = reinterpret_cast<uintptr_t>(items.get());
        const uintptr_t t = reinterpret_cast<uintptr_t>(table.get());
        const int32_t maxElements = Grimoire::OBJECTS_PER_CHUNK, one = 1;
        memcpy(header + 0x10, &t, sizeof t);
        memcpy(header + 0x20, &maxElements, 4);
        memcpy(header + 0x28, &one, 4);
        memcpy(header + 0x2C, &one, 4);
    }
    uintptr_t Addr() const { return reinterpret_cast<uintptr_t>(header); }
    // What a decoy match is: a readable structure that is no object array at any layout's offsets.
    void Blank() { memset(header, 0, sizeof header); }
    // The objects, then `pad` more slots repeating the last one: a longer array of the same content.
    void Fill(const std::vector<uintptr_t>& objs, int32_t pad = 0, bool own = true) {
        const int32_t n = static_cast<int32_t>(objs.size()) + pad;
        for (int32_t i = 0; i < n; ++i) {
            const uintptr_t o = objs.empty() ? 0 : objs[std::min<size_t>(static_cast<size_t>(i), objs.size() - 1)];
            memcpy(items.get() + static_cast<size_t>(i) * 24, &o, sizeof o);
            memcpy(items.get() + static_cast<size_t>(i) * 24 + 12, &i, 4);
            if (own && i < static_cast<int32_t>(objs.size()) && o) Put32(o, Grimoire::OFF_UOBJECT_INDEX, i);
        }
        memcpy(header + 0x24, &n, 4);
    }
};

// An object whose memory nobody can write: the address given is a read-only view of what `at` builds through another.
static uintptr_t ReadOnlyObj(const std::function<void(uintptr_t)>& build) {
    const HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 0x1000, nullptr);
    void* rw = section ? MapViewOfFile(section, FILE_MAP_WRITE, 0, 0, 0) : nullptr;
    void* ro = section ? MapViewOfFile(section, FILE_MAP_READ, 0, 0, 0) : nullptr;
    if (!rw || !ro) { printf("fixture: no read-only view\n"); exit(2); }
    build(reinterpret_cast<uintptr_t>(rw));
    UnmapViewOfFile(rw);
    return reinterpret_cast<uintptr_t>(ro);
}

// ── the fixture: code. A function is 0x3000 bytes, so a body read of 0x2000 never meets the next one's bytes ────

static void* g_peInst = nullptr;
static void* g_peFunc = nullptr;
static void* g_peParams = nullptr;
static int g_peCalls = 0;
static bool g_peFaults = false;
static void PeBody(void* i, void* f, void* p) {
    ++g_peCalls;
    g_peInst = i; g_peFunc = f; g_peParams = p;
    if (g_peFaults) *reinterpret_cast<volatile int*>(static_cast<uintptr_t>(8)) = 1;
}
static uintptr_t Code(std::vector<uint8_t> early, std::vector<uint8_t> late = {}) {
    static uint8_t* mem = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x3000 * 40, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    static int used = 0;
    if (!mem || used >= 39) { printf("fixture: no code memory\n"); exit(2); }
    uint8_t* f = mem + 0x3000 * used++;
    memset(f, 0xCC, 0x3000);
    size_t n = 0;
    f[n++] = 0xEB; f[n++] = static_cast<uint8_t>(early.size());   // jmp over the bytes the search reads
    memcpy(f + n, early.data(), early.size());
    n += early.size();
    const uintptr_t target = reinterpret_cast<uintptr_t>(&PeBody);
    f[n++] = 0x48; f[n++] = 0xB8; memcpy(f + n, &target, 8); n += 8;   // mov rax, PeBody
    f[n++] = 0xFF; f[n++] = 0xE0;                                      // jmp rax
    if (!late.empty()) memcpy(f + 0x1000, late.data(), late.size());   // far into the body, past the first test's window
    return reinterpret_cast<uintptr_t>(f);
}
static const std::vector<uint8_t> kNativeTest = { 0xF7, 0x82, 0xB0, 0, 0, 0, 0x00, 0x04, 0x00, 0x00 };       // [rdx+B0h], FUNC_Native
static const std::vector<uint8_t> kOutTest    = { 0xF7, 0x82, 0xB0, 0, 0, 0, 0x00, 0x00, 0x40, 0x00 };       // FUNC_HasOutParms
static const std::vector<uint8_t> kNativeSib  = { 0xF7, 0x84, 0x24, 0xB0, 0, 0, 0, 0x00, 0x04, 0x00, 0x00 }; // [r12+B0h]
static const std::vector<uint8_t> kOutSib     = { 0xF7, 0x84, 0x24, 0xB0, 0, 0, 0, 0x00, 0x00, 0x40, 0x00 };
static uintptr_t g_plainFn = 0, g_peFn = 0, g_actorFn = 0;
static uintptr_t VTable(std::map<int, uintptr_t> slots) {
    const uintptr_t vt = Blob(0x400);
    for (int off = 0; off < 0x400; off += 8) PutP(vt, off, g_plainFn);
    for (const auto& s : slots) PutP(vt, s.first, s.second);
    return vt;
}

// ── the exports' two other ways: forwarded to a later copy, or refused ──────────────────────────────────────────

template <class F> struct Later;
template <class R, class... A> struct Later<R (*)(A...)> {
    static inline std::tuple<std::decay_t<A>...> seen{};
    static inline int calls = 0;
    static R Fn(A... a) {
        ++calls;
        seen = std::make_tuple(a...);
        if constexpr (!std::is_void_v<R>) return static_cast<R>(41);
    }
};
template <class F, class... A> static void Forwarded(const char* name, F fn, A... args) {
    g_yield = Land::YieldState::Yielded;
    g_routing = true;
    g_route = {};
    g_route.target = reinterpret_cast<FARPROC>(&Later<F>::Fn);
    Later<F>::calls = 0;
    Forget();
    using R = decltype(fn(args...));
    bool ok = false;
    if constexpr (std::is_void_v<R>) { fn(args...); ok = true; }
    else ok = fn(args...) == static_cast<R>(41);
    const decltype(Later<F>::seen) given(args...);
    check((std::string("FWD ") + name + ": passed on under its own name, with its arguments, and its answer comes back").c_str(),
          ok && g_routed == name && Later<F>::calls == 1 && Later<F>::seen == given, g_routed);
    g_route = {};
    g_route.refuse = true;
    ok = true;
    if constexpr (std::is_void_v<R>) fn(args...);
    else ok = fn(args...) == Land::RefusalValue<R>();
    check((std::string("FWD ") + name + ": refused when no later copy can take it, and nothing here was asked").c_str(),
          ok && Later<F>::calls == 1 && Calls().empty(), Joined());
    g_routing = false;
    g_route = {};
    g_yield = Land::YieldState::None;
}
#define FORWARDED(fn, ...) Forwarded(#fn, &fn, ##__VA_ARGS__)

// ── starting a block from nothing ───────────────────────────────────────────────────────────────────────────────

static void FreshSession() {
    s_initialized = false;
    g_initInProgress = false;
    g_cachedGObjects = g_cachedGNames = g_cachedGWorld = g_cachedGEngine = g_cachedSparseDelegates = 0;
    g_cachedUEVersion = 0;
    g_cachedIsLowConfidence = false;
    g_cachedGWorldMethod = "not_found";
    g_onScan = g_onValidate = nullptr;
    g_validateOk = true;
    g_static = g_extraGWorld = g_engineGWorld = g_gengine = 0;
    g_staticCancelled = g_candidatesCancelled = false;
    g_candidates.clear();
    g_yield = Land::YieldState::None;
    g_invokeMailbox.initState = Mimic::INIT_IDLE;
    DynOff::ResetOffsetsVerdict();
    Tot::ResetShutdown();
    Tot::ResetPerCommand();
    Forget();
}
static void FreshPe() {
    s_processEventOffset = Stark::kPeOffsetNotDetected;
    s_peOffsetFromVersionTable = false;
    s_hookAttempts = 0; s_lastHookAttemptMs = 0; s_lastInstallFailed = false;
    s_peDetectAttempts = 0; s_lastPeDetectMs = 0; s_peValidationFailures = 0; s_peOffsetDistrusted = false;
    s_reportedHookState = -1; s_unsafeCallsSinceDown = 0;
    g_hookActive = false; g_installOk = true; g_hasOriginal = false; g_refusalStands = false; g_hookedAt = 0;
    g_owner = 0; g_ifFree = false;
    g_enqueued.clear();
    g_onEnqueue = nullptr;
    g_peCalls = 0; g_peFaults = false;
    Forget();
}

// Whether the start lock is held at the moment g_invokeMailbox.initState is first written, seen by the processor: a
// write breakpoint on the field, set on the calling thread, and another thread that asks the lock.
namespace WriteWatch {
static std::atomic<int> s_state{0};      // 0 none seen, 1 seen
static std::atomic<int> s_held{-1};      // -1 not asked, 0 the lock was free, 1 it was held
static int32_t s_value = -1;
static LONG CALLBACK OnException(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP || !(e->ContextRecord->Dr6 & 1)) return EXCEPTION_CONTINUE_SEARCH;
    e->ContextRecord->Dr6 = 0;
    e->ContextRecord->Dr7 = 0;   // once
    s_value = g_invokeMailbox.initState;
    s_state = 1;
    while (s_held.load() < 0) YieldProcessor();
    return EXCEPTION_CONTINUE_EXECUTION;
}
static bool Arm(HANDLE thread, bool on) {
    std::thread([&] {
        SuspendThread(thread);
        CONTEXT c{};
        c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
        if (GetThreadContext(thread, &c)) {
            c.Dr0 = reinterpret_cast<DWORD64>(&g_invokeMailbox.initState);
            c.Dr6 = 0;
            c.Dr7 = on ? (1ull | (1ull << 16) | (3ull << 18)) : 0;   // enabled, on a write, 4 bytes
            SetThreadContext(thread, &c);
        }
        ResumeThread(thread);
    }).join();
    return true;
}
}  // namespace WriteWatch

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("frieren_export_test — the C ABI and the session's life over a fake world\n");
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

    // ── the world ───────────────────────────────────────────────────────────────────────────────────────────────
    g_nameChunks[0] = reinterpret_cast<uintptr_t>(g_nameChunk);
    const uintptr_t gnames = reinterpret_cast<uintptr_t>(g_nameChunks);
    Serie::InitUE4(gnames, 0x10);
    DynOff::bUseFProperty = true;
    DynOff::bCasePreservingName = false;
    DynOff::UFUNCTION_FLAGS = 0xB0;
    DynOff::UFUNCTION_TAIL_EXTRA = 0;
    DynOff::UFUNCTION_TAIL_MEASURED.store(-1);
    DynOff::bUFunctionFlagsDetected.store(true);
    DynOff::UCLASS_INTERFACES.store(0xC0);
    DynOff::bUEnumNamesDetected.store(true);

    g_metaClass = Blob();
    InitObj(g_metaClass, g_metaClass, "Class");
    g_metaFunction = Obj(g_metaClass, "Function");
    g_metaPackage = Obj(g_metaClass, "Package");
    g_metaStruct = Obj(g_metaClass, "ScriptStruct");
    const uintptr_t pkgEngine = Obj(g_metaPackage, "/Script/Engine");
    const uintptr_t cObject = Class("Object", 0, 0, 0x28, pkgEngine);
    const uintptr_t sHealth = Obj(g_metaStruct, "HealthSet", pkgEngine);
    const uintptr_t cActor = Class("Actor", cObject, Props({ { "FloatProperty", "Health", 0x30, 4 },
                                                             { "StructProperty", "Stats", 0x38, 8 },
                                                             { "ObjectProperty", "Owner", 0x40, 8 },
                                                             { "BoolProperty", "bHidden", 0x48, 1 } }), 0x50, pkgEngine);
    PutP(g_field["Stats"], DynOff::FSTRUCTPROP_STRUCT, sHealth);
    PutP(g_field["Owner"], DynOff::FSTRUCTPROP_STRUCT, cActor);
    const uint8_t boolLayout[4] = { 1, 0, 0x04, 0x04 };
    memcpy(B(g_field["bHidden"]) + DynOff::FBOOLPROP_FIELDSIZE, boolLayout, 4);
    const uintptr_t fnHide = Func("SetActorHiddenInGame", cActor);
    const uintptr_t cHero = Class("BP_Hero_C", cActor, 0, 0x60);
    const uintptr_t fnJump = Func("Jump", cHero);
    const uintptr_t cWorld = Class("World", cObject, 0, 0x40, pkgEngine);
    const uintptr_t world = Obj(cWorld, "Level01");
    const uintptr_t hero = Obj(cHero, "BP_Hero_C_0", world);
    const uintptr_t heroCdo = Obj(cHero, "Default__BP_Hero_C", 0, Grimoire::RF_CLASS_DEFAULT_OBJECT);

    // The debug camera's world: the player's controller and local player, the CheatManager, and the camera's own.
    constexpr int kRef = 0x30, kRefClass = 0x38, kPlayer = 0x30, kOrigPc = 0x40, kOrigPl = 0x48, kLpPc = 0x30;
    const uintptr_t cCheat = Class("CheatManager", cObject, Props({ { "ClassProperty", "DebugCameraControllerClass", kRefClass, 8 },
                                                                    { "ObjectProperty", "DebugCameraControllerRef", kRef, 8 } }), 0x40);
    const uintptr_t fnToggle = Func("ToggleDebugCamera", cCheat);
    const uintptr_t cPc = Class("PlayerController", cObject, Props({ { "ObjectProperty", "Player", kPlayer, 8 } }), 0x40);
    const uintptr_t cDcc = Class("DebugCameraController", cPc, Props({ { "ObjectProperty", "OriginalControllerRef", kOrigPc, 8 },
                                                                       { "ObjectProperty", "OriginalPlayer", kOrigPl, 8 } }), 0x50);
    const uintptr_t cLp = Class("LocalPlayer", cObject, Props({ { "ObjectProperty", "PlayerController", kLpPc, 8 } }), 0x38);
    const uintptr_t pc = Obj(cPc, "PlayerController_0"), lp = Obj(cLp, "LocalPlayer_0"), dcc = Obj(cDcc, "DebugCameraController_0");
    const uintptr_t cheat = Obj(cCheat, "CheatManager_0", pc);
    const uintptr_t cheatCdo = Obj(cCheat, "Default__CheatManager", 0, Grimoire::RF_CLASS_DEFAULT_OBJECT);

    const std::vector<uintptr_t> all = { g_metaClass, g_metaFunction, g_metaPackage, g_metaStruct, pkgEngine, cObject, sHealth,
                                         cActor, fnHide, cHero, fnJump, cWorld, heroCdo, world, hero, cCheat, fnToggle, cPc,
                                         cDcc, cLp, cheatCdo, pc, lp, cheat, dcc };
    ArrayFx main_;
    main_.Fill(all);
    const uintptr_t gobjects = main_.Addr();
    static uintptr_t worldSlot = 0;
    worldSlot = world;
    const uintptr_t gworld = reinterpret_cast<uintptr_t>(&worldSlot);

    auto findsAll = [&] {
        g_found = {};
        g_found.GObjects = gobjects; g_found.GNames = gnames; g_found.GWorld = gworld;
        g_found.bUE4NameArray = true; g_found.ue4StringOffset = 0x10;
        g_found.UEVersion = 505;
        g_found.gobjectsMethod = g_found.gnamesMethod = g_found.gworldMethod = "aob";
        g_found.gobjectsPatternId = "GOBJ_X"; g_found.gobjectsAdjustment = -16; g_found.gobjectsScanAddr = 0x1234;
        g_found.gworldAob = "48 8B"; g_found.gworldAobPos = 3; g_found.gworldAobLen = 7; g_found.gworldScanAddr = 0x99;
        g_found.gworldPatternId = "GWLD_X"; g_found.gworldExport = "?GWorld";
        snprintf(g_found.peHash, sizeof g_found.peHash, "%s", "0123456789ABCDEF");
        g_onValidate = [] { DynOff::bOffsetsProbeRan = true; DynOff::bOffsetsValidated = true; };
    };

    // ══ the scan ═══════════════════════════════════════════════════════════════════════════════════════════════════

    {   blk("INIT - a scan that finds everything");
        FreshSession(); findsAll();
        bool flagInScan = false, flagInProbe = false;
        const uint32_t run = g_initRun;
        g_onScan = [&] { flagInScan = g_initInProgress; };
        g_onValidate = [&] { flagInProbe = g_initInProgress && g_cachedGObjects == gobjects;
                             DynOff::bOffsetsProbeRan = true; DynOff::bOffsetsValidated = true; };
        g_gengine = 0x5550;
        const bool ok = UE5_Init();
        check("INIT.01 it answers true and publishes what the scan found", ok && UE5_GetGObjectsAddr() == gobjects
              && UE5_GetGNamesAddr() == gnames && g_cachedGWorld == gworld && UE5_GetVersion() == 505, num(UE5_GetVersion()));
        check("INIT.02 the objects are read", UE5_GetObjectCount() == static_cast<int32_t>(all.size())
              && UE5_GetObjectByIndex(14) == hero, num(UE5_GetObjectCount()));
        check("INIT.03 the in-progress flag is up through the scan and the probe, and down after", flagInScan && flagInProbe
              && !g_initInProgress && g_initRun == run + 1);
        check("INIT.04 a readable GWorld is left as the scan found it", std::string(g_cachedGWorldMethod) == "aob"
              && std::string(g_cachedGWorldAob) == "48 8B" && !Called("extra gworld"));
        check("INIT.05 &GEngine comes from the pass after the probe", g_cachedGEngine == 0x5550 && g_cachedGEngineAobLen == 7
              && Joined() == "scan | validate | gengine", Joined());
        check("INIT.06 the pattern's data reach the globals", std::string(g_cachedGObjectsPatternId) == "GOBJ_X"
              && g_cachedGObjectsAdjustment == -16 && g_cachedGObjectsScanAddr == 0x1234 && std::string(g_cachedPeHash) == "0123456789ABCDEF");
        check("INIT.07 the progress ends at phase 7", ScanProgress::phase == 7 && ScanProgress::GetStatusText() == "Complete");
        check("INIT.08 a second call scans nothing and answers true", UE5_Init() && Called("scan") == 1);
        char why[64] = "x";
        check("INIT.09 the offsets verdict is 'measured'", UE5_GetOffsetsVerdict(why, sizeof why) == 1, why);
        DynOff::bOffsetsValidated = false;
        const bool ranOnly = UE5_GetOffsetsVerdict(why, sizeof why) == 0;
        DynOff::bOffsetsValidated = true; DynOff::bOffsetsProbeRan = false;
        check("INIT.10 ...which takes a probe that ran and one that measured", ranOnly && UE5_GetOffsetsVerdict(why, sizeof why) == 0, why);
        FreshSession(); findsAll();
        g_cachedAutoPending = true;
        UE5_Init();
        check("INIT.11 the version is this scan's: no Auto waits for the next launch", !g_cachedAutoPending);
        FreshSession(); findsAll();
        g_gengine = 0x5550;
        UE5_Init();
        const auto same = [](const char* a, const char* b) { return a && std::string(a) == b; };
        check("INIT.12 what found &GEngine is published with it", same(g_cachedGEngineMethod, "aob") && same(g_cachedGEnginePatternId, "GENG_X")
              && g_cachedGEngineScanAddr == 0x77 && same(g_cachedGEngineAob, "48 8D") && g_cachedGEngineAobPos == 3
              && same(g_cachedGEngineExport, "?GEngine"));
        // Neither pointer found, so nothing after the scan touches a fact: each is what the scan said, under its own name.
        FreshSession();
        g_found = {};
        g_found.GWorld = gworld; g_found.GEngine = 0x5551; g_found.SparseDelegates = 0x5552; g_found.UEVersion = 427;
        g_found.bVersionDetected = false; g_found.bUserOverride = g_found.bLowConfidence = g_found.bVersionTooOld = g_found.bUObjectHeadShifted = true;
        g_found.publisherThumbprint = "PUB";
        g_found.gobjectsMethod = "m1"; g_found.gnamesMethod = "m2"; g_found.gworldMethod = "m3"; g_found.sparseDelegatesMethod = "m4"; g_found.gengineMethod = "m5";
        g_found.gobjectsPatternId = "p1"; g_found.gnamesPatternId = "p2"; g_found.gworldPatternId = "p3"; g_found.sparseDelegatesPatternId = "p4"; g_found.genginePatternId = "p5";
        g_found.gobjectsExport = "e1"; g_found.gworldExport = "e3"; g_found.gengineExport = "e5";
        g_found.gobjectsAdjustment = 21; g_found.gnamesAdjustment = 22;
        g_found.gobjectsScanAddr = 31; g_found.gnamesScanAddr = 32; g_found.gworldScanAddr = 33; g_found.sparseDelegatesScanAddr = 34; g_found.gengineScanAddr = 35;
        g_found.gobjectsPatternsTried = 41; g_found.gobjectsPatternsHit = 42; g_found.gnamesPatternsTried = 43; g_found.gnamesPatternsHit = 44;
        g_found.gworldPatternsTried = 45; g_found.gworldPatternsHit = 46;
        g_found.gworldAob = "a3"; g_found.gworldAobPos = 51; g_found.gworldAobLen = 52;
        g_found.gengineAob = "a5"; g_found.gengineAobPos = 53; g_found.gengineAobLen = 54;
        UE5_Init();
        std::string wrong;
        const auto is = [&](const char* what, bool good_) { if (!good_) wrong += std::string(" ") + what; };
        is("GObjects", !g_cachedGObjects); is("GNames", !g_cachedGNames); is("GWorld", g_cachedGWorld == gworld);
        is("GEngine", g_cachedGEngine == 0x5551); is("Sparse", g_cachedSparseDelegates == 0x5552); is("Version", g_cachedUEVersion == 427);
        is("detected", !g_cachedVersionDetected); is("override", g_cachedIsUserOverride); is("low", g_cachedIsLowConfidence);
        is("pre version", g_cachedPreLadderUEVersion == 427); is("pre low", g_cachedPreLadderLowConfidence); is("old", g_cachedVersionTooOld);
        is("shifted", g_cachedUObjectHeadShifted); is("publisher", same(g_cachedPublisherThumbprint, "PUB"));
        is("methods", same(g_cachedGObjectsMethod, "m1") && same(g_cachedGNamesMethod, "m2") && same(g_cachedGWorldMethod, "m3")
           && same(g_cachedSparseDelegatesMethod, "m4") && same(g_cachedGEngineMethod, "m5"));
        is("patterns", same(g_cachedGObjectsPatternId, "p1") && same(g_cachedGNamesPatternId, "p2") && same(g_cachedGWorldPatternId, "p3")
           && same(g_cachedSparseDelegatesPatternId, "p4") && same(g_cachedGEnginePatternId, "p5"));
        is("exports", same(g_cachedGObjectsExport, "e1") && same(g_cachedGWorldExport, "e3") && same(g_cachedGEngineExport, "e5"));
        is("adjustments", g_cachedGObjectsAdjustment == 21 && g_cachedGNamesAdjustment == 22);
        is("sites", g_cachedGObjectsScanAddr == 31 && g_cachedGNamesScanAddr == 32 && g_cachedGWorldScanAddr == 33
           && g_cachedSparseDelegatesScanAddr == 34 && g_cachedGEngineScanAddr == 35);
        is("counts", g_cachedGObjectsTried == 41 && g_cachedGObjectsHit == 42 && g_cachedGNamesTried == 43 && g_cachedGNamesHit == 44
           && g_cachedGWorldTried == 45 && g_cachedGWorldHit == 46);
        is("GWorld AOB", same(g_cachedGWorldAob, "a3") && g_cachedGWorldAobPos == 51 && g_cachedGWorldAobLen == 52);
        is("GEngine AOB", same(g_cachedGEngineAob, "a5") && g_cachedGEngineAobPos == 53 && g_cachedGEngineAobLen == 54);
        check("INIT.13 every fact of the scan is published under its own name", wrong.empty(), wrong);
        // The two ways names are kept: UE4's array, and the pool, whose entries may have a header further in.
        static uint8_t block0[0x20000] = {};
        static uintptr_t pool[0x40] = {};
        const auto entry = [&](size_t at, const char* s) {
            const uint16_t head = static_cast<uint16_t>(strlen(s) << 6);
            memcpy(block0 + at + 4, &head, 2);
            memcpy(block0 + at + 6, s, strlen(s));
        };
        entry(0, "None"); entry(12, "ByteProperty"); entry(32, "HeroName");
        pool[2] = reinterpret_cast<uintptr_t>(block0);
        FreshSession(); findsAll();
        g_found.GObjects = 0; g_found.GNames = reinterpret_cast<uintptr_t>(pool);
        g_found.bUE4NameArray = false; g_found.fnameEntryHeaderOffset = 4;
        UE5_Init();
        check("INIT.14 names from the pool, by the header offset the scan measured", !Serie::IsUE4Mode() && Serie::GetString(8) == "HeroName", Serie::GetString(8));
        FreshSession(); findsAll();
        UE5_Init();
        check("INIT.15 names from UE4's array", Serie::IsUE4Mode() && UE5_GetObjectCount() > 0 && Ubel::GetName(hero) == "BP_Hero_C_0", Ubel::GetName(hero));
    }

    // What a scan cut short must leave: nothing a reader takes for a finished one.
    auto nothingLeft = [&](const char* who) {
        check((std::string(who) + " ⭐: no pointer stays published for the mailbox and the UI to take as scanned").c_str(),
              g_cachedGObjects == 0 && g_cachedGNames == 0 && g_cachedGWorld == 0 && g_cachedGEngine == 0
              && std::string(g_cachedGObjectsMethod) == "not_found", hex(g_cachedGObjects) + " " + g_cachedGObjectsMethod);
        check((std::string(who) + ": the flag is down").c_str(), !g_initInProgress);
        g_onScan = nullptr;
        findsAll();
        check((std::string(who) + ": the next start scans again, whole").c_str(), UE5_Init() && Called("scan") == 2
              && g_cachedGObjects == gobjects, num(static_cast<double>(Called("scan"))));
    };
    {   blk("CUT - a scan that a leaving client or a shutdown cut short is not a finished one");
        FreshSession(); findsAll(); g_gengine = 0x5550;
        g_found.bScanCancelled = true;
        check("CUT.01 a client left: UE5_Init answers false", !UE5_Init());
        nothingLeft("CUT.01");
        FreshSession(); findsAll();
        g_onScan = [] { Tot::RequestShutdown(); };
        check("CUT.02 a shutdown during the scan: UE5_Init answers false", !UE5_Init());
        Tot::ResetShutdown();
        nothingLeft("CUT.02");
        FreshSession(); findsAll();
        ArrayFx empty;
        empty.Blank();
        g_found.GObjects = empty.Addr(); g_staticCancelled = true;
        check("CUT.03 the static recovery was cut: false", !UE5_Init());
        g_staticCancelled = false;
        nothingLeft("CUT.03");
        FreshSession(); findsAll();
        g_found.GObjects = empty.Addr(); g_candidatesCancelled = true;
        check("CUT.04 the heap recovery was cut: false", !UE5_Init());
        g_candidatesCancelled = false;
        nothingLeft("CUT.04");
        FreshSession(); findsAll();
        g_onValidate = [] { throw std::runtime_error("the probe threw"); };
        bool threw = false;
        try { UE5_Init(); } catch (const std::exception&) { threw = true; }
        check("CUT.05 a throw in the probe leaves UE5_Init", threw);
        nothingLeft("CUT.05");
    }

    {   blk("TWO - a second caller waits for the first and does not scan");
        FreshSession(); findsAll();
        std::atomic<bool> inScan{false}, go{false};
        g_onScan = [&] { inScan = true; while (!go) Sleep(1); };
        bool a = false, b = false;
        std::thread first([&] { a = UE5_Init(); });
        waitFor([&] { return inScan.load(); }, 5000);
        std::thread second([&] { b = UE5_Init(); });
        check("TWO.01 (fixture) the second is waiting", waitFor([] { return Logged("is waiting (guard working") == 1; }, 5000));
        go = true;
        first.join(); second.join();
        check("TWO.02 both answer true from one scan", a && b && Called("scan") == 1);
        // An apply_rescan holds the lock with the flag up: a caller of a session already initialised waits it out.
        FrierenInit::BeginApply();
        std::atomic<bool> done{false};
        std::thread third([&] { b = UE5_Init(); done = true; });
        Sleep(60);
        const bool waited = !done;
        FrierenInit::EndApply();
        third.join();
        check("TWO.03 a caller during an apply waits for its end", waited && b && !g_initInProgress);
        check("TWO.04 the lock is there to try", FrierenInit::TryHoldInit());
        bool got = true;
        std::thread([&] { got = FrierenInit::TryHoldInit(); }).join();
        check("TWO.05 ...and refused while held", !got);
        FrierenInit::ReleaseInitHold();
    }

    {   blk("PARTIAL - no GNames: the offsets are not probed, and the session is what it could be");
        FreshSession(); findsAll();
        g_found.GNames = 0;
        check("PARTIAL.01 UE5_Init answers true without a probe", UE5_Init() && !Called("validate") && g_cachedGObjects == gobjects);
        check("PARTIAL.02 a copy that handed over does not scan", [&] {
            FreshSession(); findsAll();
            g_yield = Land::YieldState::Yielding;
            const bool r = UE5_Init();
            g_yield = Land::YieldState::None;
            return !r && !Called("scan"); }());
    }

    {   blk("DECOY - a GObjects that reads no objects is replaced by the array that does");
        ArrayFx decoy, small, unnamed, real;
        decoy.Blank();
        small.Fill({ hero, world, heroCdo }, 0, false);
        // Objects in all but the name: with no class either, no item layout fits them and the probes go on past the array.
        const uintptr_t nameless = Blob();
        PutP(nameless, Grimoire::OFF_UOBJECT_CLASS, cActor);
        unnamed.Fill(std::vector<uintptr_t>(200, nameless), 0, false);
        real.Fill(all, 40, false);
        FreshSession(); findsAll();
        g_found.GObjects = decoy.Addr();
        g_found.gobjectsExport = "?Decoy";
        g_static = real.Addr();
        const bool tookStatic = UE5_Init();
        check("DECOY.01 the static array is taken", tookStatic && g_cachedGObjects == real.Addr()
              && UE5_GetObjectCount() == static_cast<int32_t>(all.size()) + 40, num(UE5_GetObjectCount()));
        check("DECOY.02 ...with nothing left of the decoy's pattern", std::string(g_cachedGObjectsMethod) == "static_struct_recovery"
              && !g_cachedGObjectsPatternId && !g_cachedGObjectsExport && g_cachedGObjectsAdjustment == 0 && g_cachedGObjectsScanAddr == 0
              && Called("hint cache static_struct_recovery") == 1 && !Aura::PoolInFlux());
        FreshSession(); findsAll();
        g_found.GObjects = decoy.Addr();
        g_candidates = { small.Addr(), real.Addr(), small.Addr(), unnamed.Addr() };
        g_found.gobjectsExport = "?Decoy";
        const bool tookHeap = UE5_Init();
        check("DECOY.03 of the heap's candidates, the largest whose objects have names", tookHeap && g_cachedGObjects == real.Addr()
              && std::string(g_cachedGObjectsMethod) == "data_scan_recovery" && Called("hint cache data_scan_recovery") == 1,
              std::string(g_cachedGObjectsMethod) + " " + num(UE5_GetObjectCount()));
        check("DECOY.04 ...and it is the array that is read", UE5_GetObjectByIndex(14) == hero && !Aura::PoolInFlux());
        check("DECOY.06 ...with nothing left of the decoy's pattern", !g_cachedGObjectsPatternId && !g_cachedGObjectsExport
              && g_cachedGObjectsAdjustment == 0 && g_cachedGObjectsScanAddr == 0);
        FreshSession(); findsAll();
        g_found.GObjects = decoy.Addr();
        g_candidates = { unnamed.Addr() };
        check("DECOY.05 none qualifies: the decoy stays, and reads none", UE5_Init() && g_cachedGObjects == decoy.Addr()
              && UE5_GetObjectCount() == 0 && std::string(g_cachedGObjectsMethod) == "aob");
        // [DECOY-WITH-A-COUNT-2026-12-30] A structure with a count of its own, and nothing in it that is an object.
        ArrayFx counted;
        counted.Fill(std::vector<uintptr_t>(200, Blob()), 0, false);
        FreshSession(); findsAll();
        g_found.GObjects = counted.Addr();
        g_static = real.Addr();
        const bool tookOver = UE5_Init();
        check("DECOY.07 a decoy that has a count is replaced by the static array", tookOver && g_cachedGObjects == real.Addr()
              && std::string(g_cachedGObjectsMethod) == "static_struct_recovery" && UE5_GetObjectByIndex(14) == hero && !Aura::PoolInFlux(),
              std::string(g_cachedGObjectsMethod) + " " + num(UE5_GetObjectCount()) + " " + Aura::GetItemDetect());
        FreshSession(); findsAll();
        g_found.GObjects = counted.Addr();
        g_candidates = { small.Addr(), real.Addr() };
        const bool tookOverHeap = UE5_Init();
        check("DECOY.08 ...and by the heap's", tookOverHeap && g_cachedGObjects == real.Addr()
              && std::string(g_cachedGObjectsMethod) == "data_scan_recovery", std::string(g_cachedGObjectsMethod));
        FreshSession(); findsAll();
        g_found.GObjects = counted.Addr();
        const bool stayed = UE5_Init();
        check("DECOY.09 with nothing to take its place it stays, count and all", stayed && g_cachedGObjects == counted.Addr()
              && UE5_GetObjectCount() == 200 && std::string(g_cachedGObjectsMethod) == "aob", num(UE5_GetObjectCount()));
        // Objects whose names do not read are objects: the names are what is wrong, and another array would not help.
        ArrayFx mute;
        const uintptr_t nobody = Obj(cActor, "None");
        Put32(nobody, Grimoire::OFF_UOBJECT_NAME, 0);
        mute.Fill(std::vector<uintptr_t>(200, nobody), 0, false);
        FreshSession(); findsAll();
        g_found.GObjects = mute.Addr();
        g_static = real.Addr();
        const bool readMute = UE5_Init();
        check("DECOY.10 an array of objects with no readable name is not a decoy", readMute && g_cachedGObjects == mute.Addr()
              && std::string(g_cachedGObjectsMethod) == "aob", std::string(g_cachedGObjectsMethod) + " " + Aura::GetItemDetect());
    }

    {   blk("GWORLD - a slot that holds no World is recovered, and its pattern's data go with it");
        static uintptr_t notAWorld = 0, good = 0;
        notAWorld = hero; good = world;
        FreshSession(); findsAll();
        g_found.GWorld = reinterpret_cast<uintptr_t>(&notAWorld);
        g_extraGWorld = reinterpret_cast<uintptr_t>(&good);
        UE5_Init();
        check("GWORLD.01 the static slot", g_cachedGWorld == reinterpret_cast<uintptr_t>(&good)
              && std::string(g_cachedGWorldMethod) == "instance_scan_recovery" && !Called("engine gworld"));
        check("GWORLD.02 no pattern data is left to point at the decoy", !g_cachedGWorldAob && !g_cachedGWorldAobPos && !g_cachedGWorldAobLen
              && !g_cachedGWorldPatternId && !g_cachedGWorldExport && !g_cachedGWorldScanAddr);
        FreshSession(); findsAll();
        g_found.GWorld = 0;
        g_engineGWorld = reinterpret_cast<uintptr_t>(&good);
        UE5_Init();
        check("GWORLD.03 no slot at all: the engine's own field", g_cachedGWorld == reinterpret_cast<uintptr_t>(&good)
              && std::string(g_cachedGWorldMethod) == "engine_recovery");
        FreshSession(); findsAll();
        g_found.GWorld = reinterpret_cast<uintptr_t>(&notAWorld);
        UE5_Init();
        check("GWORLD.04 neither: what the scan found stays", g_cachedGWorld == reinterpret_cast<uintptr_t>(&notAWorld)
              && std::string(g_cachedGWorldMethod) == "aob" && Logged("GWorld recovery failed") == 1);
        SetEnvironmentVariableA("UE5DUMP_FORCE_GWORLD_RECOVERY", "engine");
        FreshSession(); findsAll();
        g_extraGWorld = 0x10; g_engineGWorld = reinterpret_cast<uintptr_t>(&good);
        UE5_Init();
        SetEnvironmentVariableA("UE5DUMP_FORCE_GWORLD_RECOVERY", nullptr);
        check("GWORLD.05 the test hook sends a good one down the engine's path", !Called("extra gworld")
              && std::string(g_cachedGWorldMethod) == "engine_recovery");
    }

    {   blk("LADDER - the layout overrules the version the scan read");
        auto init = [&](uint32_t v, bool user = false) {
            findsAll();
            g_found.UEVersion = v; g_found.bUserOverride = user;
            UE5_Init();
            return g_cachedUEVersion;
        };
        FreshSession();
        DynOff::bUseFProperty = false;
        uint32_t v = init(505);
        DynOff::bUseFProperty = true;
        check("LADDER.01 UProperty mode: 4.24, and low confidence", v == 424 && g_cachedIsLowConfidence
              && g_cachedPreLadderUEVersion == 505 && !g_cachedPreLadderLowConfidence, num(v));
        FreshSession();
        DynOff::bTaggedFFieldVariant = true;
        v = init(427);
        DynOff::bTaggedFFieldVariant = false;
        check("LADDER.02 a tagged FFieldVariant: 5.3", v == 503 && !g_cachedIsLowConfidence, num(v));
        const uintptr_t cCmc = Class("CharacterMovementComponent", cObject, Props({ { "StructProperty", "GravityDirection", 0x60, 24 } }), 0x80, pkgEngine);
        std::vector<uintptr_t> with = all;
        with.push_back(cCmc);
        main_.Fill(with);
        FreshSession();
        v = init(500);
        check("LADDER.03 the movement component's GravityDirection: 5.3", v == 503, num(v));
        Func("SetGravityDirection", cCmc);
        Ubel::ClearNameCache();
        FreshSession();
        v = init(503, true);
        check("LADDER.04 ...and SetGravityDirection: 5.4, over the user's own 5.3, which the log names", v == 504
              && Logged("User override = 503 overruled") == 1, num(v));
        const uintptr_t cOwnCmc = Class("CharacterMovementComponent", cObject, Props({ { "StructProperty", "GravityDirection", 0x60, 24 } }),
                                        0x80, Obj(g_metaPackage, "/Script/Game"));
        with = all;
        with.push_back(cOwnCmc);
        main_.Fill(with);
        FreshSession();
        v = init(500);
        check("LADDER.08 a game's own class of that name says nothing", v == 500, num(v));
        main_.Fill(all);
        FreshSession();
        g_onValidate = nullptr;
        findsAll();
        g_onValidate = nullptr;   // the probe did not run
        DynOff::bUseFProperty = false;
        UE5_Init();
        DynOff::bUseFProperty = true;
        check("LADDER.05 nothing measured: the version stands", g_cachedUEVersion == 505, num(g_cachedUEVersion));
        FreshSession(); findsAll(); g_found.UEVersion = 505;
        UE5_Init();
        DynOff::bEnumNamesNewContainer = true;
        check("LADDER.06 the 5.7 enum container, met later, raises the version it answers and keeps", UE5_GetVersion() == 507
              && g_cachedUEVersion == 507, num(g_cachedUEVersion));
        g_cachedUEVersion = 505;
        FrierenInit::BeginApply();
        uint32_t seen = 0;
        std::thread([&] { seen = UE5_GetVersion(); }).join();
        const uint32_t kept = g_cachedUEVersion;
        FrierenInit::EndApply();
        DynOff::bEnumNamesNewContainer = false;
        check("LADDER.07 ...but writes nothing while an apply settles it", seen == 507 && kept == 505, num(kept));
    }

    // ══ the start and the stop ═════════════════════════════════════════════════════════════════════════════════════

    auto state = [] { return static_cast<int>(g_invokeMailbox.initState); };
    {   blk("START - UE5_AutoStart scans, serves and says so");
        FreshSession(); findsAll();
        int during = -1;
        g_onScan = [&] { during = state(); };
        Tot::RequestShutdown();   // left by the last stop
        check("START.01 the caller gets its answer at once", UE5_AutoStart());
        check("START.02 READY once the pipe is up", waitFor([&] { return state() == Mimic::INIT_READY; }, 5000)
              && s_pipeServer.IsRunning() && during == Mimic::INIT_RUNNING, num(state()));
        check("START.03 the flag of the last stop is down before the scan", !Tot::ShutdownRequested() && !Tot::Requested());
        check("START.04 the poller, the scan, the earlier copies, the pipe", Joined().find("poller start | scan | ") == 0
              && Joined().find("retire earlier copies | server start") != std::string::npos, Joined());
        Forget();
        g_stoppedWithoutFlag = false;
        UE5_Shutdown();
        check("STOP.04 the shutdown flag is up before anything is told to stop", !g_stoppedWithoutFlag);
        check("STOP.01 every hold ends before the hook goes, and the pipe last", Joined() == "poller stop 1 | god mode ends | "
              "movement ends | time ends | force ends | fly ends | see-through 0 owner 0 | foreground lock 0 | stark shutdown | "
              "server stop", Joined());
        check("STOP.02 IDLE, the verdict forgotten, the shutdown flag up", state() == Mimic::INIT_IDLE && !DynOff::bOffsetsProbeRan
              && Tot::ShutdownRequested() && !s_initialized);
        Forget();
        g_throwIn = "movement ends";
        UE5_Shutdown();
        g_throwIn = "";
        check("STOP.03 one hold that throws does not keep the others", Called("fly ends") == 1 && Called("server stop") == 1, Joined());
        // [SHUTDOWN-HOOK-REARM] A background client's camera is released as its connection goes: an invoke, which hooks.
        Forget();
        g_onServerStop = [] { std::ignore = Stark::InstallHook(0x7700); };
        UE5_Shutdown();
        g_onServerStop = nullptr;
        check("STOP.05 a release that hooked again leaves no hook behind", Called("install 7700") == 1 && !g_hookActive, Joined());
        s_hookAttempts = 5;
        s_lastHookAttemptMs = GetTickCount64();
        UE5_Shutdown();
        check("STOP.06 the next start tries the hook at once, with every attempt", s_hookAttempts == 0 && s_lastHookAttemptMs == 0);
    }

    {   blk("CUTSTART - a start that did not finish");
        FreshSession(); findsAll();
        g_onScan = [] { Tot::RequestShutdown(); };
        check("CUTSTART.01 shut down during its scan: FAILED, no pipe, nobody taken over", !UE5_AutoStartBlocking()
              && state() == Mimic::INIT_FAILED && !s_pipeServer.IsRunning() && !Called("retire earlier copies"), Joined());
        check("CUTSTART.02 ...and its poller is not raised again", Called("poller start") == 1);
        FreshSession(); findsAll();
        g_found.bScanCancelled = true;
        check("CUTSTART.03 a client left during it: the pipe is up, FAILED, and the poller is there", !UE5_AutoStartBlocking()
              && state() == Mimic::INIT_FAILED && s_pipeServer.IsRunning() && Called("poller start") == 2, Joined());
        s_pipeServer.Stop();
        FreshSession(); findsAll();
        g_serverStarts = false;
        check("CUTSTART.04 the pipe did not start: FAILED", !UE5_AutoStartBlocking() && state() == Mimic::INIT_FAILED);
        g_serverStarts = true;
        FreshSession(); findsAll();
        g_onScan = [] { throw std::runtime_error("the scan threw"); };
        const bool startedAfterThrow = UE5_AutoStartBlocking();
        check("CUTSTART.05 ⭐ a throw in the scan: FAILED, not RUNNING for good", !startedAfterThrow && state() == Mimic::INIT_FAILED,
              num(state()));
        FreshSession(); findsAll();
        g_onScan = [] { g_yield = Land::YieldState::Yielding; g_invokeMailbox.initState = Mimic::INIT_SKIPPED; };
        check("CUTSTART.06 taken over during its scan: it publishes nothing and serves nothing", !UE5_AutoStartBlocking()
              && state() == Mimic::INIT_SKIPPED && !s_pipeServer.IsRunning());
        FreshSession(); findsAll();
        g_onRetire = [] { g_yield = Land::YieldState::Yielding; g_invokeMailbox.initState = Mimic::INIT_SKIPPED; };
        check("CUTSTART.07 ...or while its pipe starts", !UE5_AutoStartBlocking() && state() == Mimic::INIT_SKIPPED
              && !s_pipeServer.IsRunning());
        g_onRetire = nullptr;
        FreshSession(); findsAll();
        g_yield = Land::YieldState::Yielded;
        check("CUTSTART.08 a copy that handed over starts nothing", !UE5_AutoStartBlocking() && Calls().empty());
        FreshSession(); findsAll();
        // A re-tick while the unticked start still unwinds: one more scan after it, and that one's end is published.
        g_onScan = [] {
            if (Called("scan") > 1) return;
            Tot::RequestShutdown();
            std::thread([] { UE5_AutoStartBlocking(); }).join();
        };
        const bool restarted = UE5_AutoStartBlocking();
        check("CUTSTART.09 asked again meanwhile: it runs once more and is READY", restarted && Called("scan") == 2
              && state() == Mimic::INIT_READY, num(static_cast<double>(Called("scan"))));
        s_pipeServer.Stop();
    }

    {   blk("RUNNING - the start says RUNNING before a later copy can take the process over");
        FreshSession(); findsAll();
        g_yield = Land::YieldState::None;
        HANDLE me = nullptr;
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &me, 0, FALSE, DUPLICATE_SAME_ACCESS);
        void* veh = AddVectoredExceptionHandler(1, &WriteWatch::OnException);
        std::atomic<bool> quit{false};
        std::thread asker([&] {
            while (!WriteWatch::s_state && !quit) YieldProcessor();
            if (quit) return;
            const bool free = g_startMu.try_lock();
            if (free) g_startMu.unlock();
            WriteWatch::s_held = free ? 0 : 1;
        });
        g_onPollerStart = [&] { WriteWatch::Arm(me, true); };   // from here the next write of initState is the start's own
        UE5_AutoStartBlocking();
        g_onPollerStart = nullptr;
        WriteWatch::Arm(me, false);
        quit = true;
        asker.join();
        RemoveVectoredExceptionHandler(veh);
        CloseHandle(me);
        check("RUNNING.01 (fixture) the first write was seen, and it is RUNNING", WriteWatch::s_state == 1
              && WriteWatch::s_value == Mimic::INIT_RUNNING, num(WriteWatch::s_value));
        check("RUNNING.02 ⭐ the start lock is held at that write", WriteWatch::s_held == 1, num(WriteWatch::s_held));
        s_pipeServer.Stop();
    }

    {   blk("YIELD - handing the process over");
        FreshSession(); findsAll(); UE5_AutoStartBlocking(); Forget();
        g_beginYield = Land::YIELD_NOT_LATER;
        check("YIELD.01 to a copy that is not later: refused, and nothing stops", UE5_YieldToLaterCopy(nullptr) == Land::YIELD_NOT_LATER
              && Calls().empty() && state() == Mimic::INIT_READY);
        g_beginYield = Land::YIELD_ALREADY;
        check("YIELD.02 twice: nothing to do", UE5_YieldToLaterCopy(nullptr) == Land::YIELD_ALREADY && Calls().empty());
        g_beginYield = Land::YIELD_DONE;
        uint64_t hidden[2] = {};
        check("YIELD.03 a copy that still serves has no leftovers to give", UE5_HandOverHiddenActors(hidden, 2) == -1);
        check("YIELD.04 to a later one: shut down, the mailbox kept, SKIPPED", UE5_YieldToLaterCopy(nullptr) == Land::YIELD_DONE
              && Called("poller stop 0") == 1 && Called("server stop") == 1 && state() == Mimic::INIT_SKIPPED, Joined());
        check("YIELD.05 its hidden actors can be taken now", UE5_HandOverHiddenActors(hidden, 2) == 1 && hidden[0] == 0xABC);
        Forget();
        UE5_Shutdown(); UE5_StopPipeServer();
        check("YIELD.06 an untick that reaches it stops nothing", Calls().empty() && state() == Mimic::INIT_SKIPPED, Joined());
        check("YIELD.07 it serves nothing", !UE5_StartPipeServer() && !Called("server start"));
        g_yield = Land::YieldState::None;
    }

    // ══ the pipe ═══════════════════════════════════════════════════════════════════════════════════════════════════

    auto pipeInstance = [](DWORD max) {
        return CreateNamedPipeW(Voll::OwnPipeName().c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE, max, 256, 256, 0, nullptr);
    };
    auto client = [] { return CreateFileW(Voll::OwnPipeName().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr); };
    {   blk("PIPE - who holds the pipe decides what a start does");
        FreshSession();
        check("PIPE.01 nobody: it serves", UE5_StartPipeServer() && s_pipeServer.IsRunning() && Called("server start") == 1);
        check("PIPE.02 again: nothing to do", UE5_StartPipeServer() && Called("server start") == 1 && Called("retire earlier copies") == 1);
        g_stoppedWithoutFlag = false;
        UE5_StopPipeServer();
        check("PIPE.08 the shutdown flag is up before any hold ends", !g_stoppedWithoutFlag);
        check("PIPE.03 a stop ends the holds first, then the server", Joined().find("god mode ends") < Joined().find("server stop")
              && Called("see-through 0 owner 0") == 1 && Tot::ShutdownRequested() && !s_pipeServer.IsRunning(), Joined());
        Forget();
        UE5_StopPipeServer();
        check("PIPE.04 a stop with no server ends no hold", !Called("god mode ends"));
        FreshSession();
        HANDLE other = pipeInstance(1);
        check("PIPE.05 another copy here listens: no second server", UE5_StartPipeServer() && !Called("server start")
              && Logged("already serves the pipe") == 1);
        CloseHandle(other);
        FreshSession();
        g_onRetire = [] { Tot::RequestShutdown(); };
        check("PIPE.06 shut down while the earlier copies retired: it does not serve", !UE5_StartPipeServer() && !Called("server start"));
        FreshSession();
        Tot::RequestShutdown();
        g_onRetire = nullptr;
        check("PIPE.07 a flag left by the last stop does not refuse a restart", UE5_StartPipeServer() && !Tot::ShutdownRequested());
        s_pipeServer.Stop();
    }
    {   blk("WAIT - every instance busy: the start waits for the pipe, and a stop ends the wait");
        FreshSession();
        HANDLE srv = pipeInstance(1), cli = client();
        check("WAIT.01 (fixture) the pipe is busy", cli != INVALID_HANDLE_VALUE && client() == INVALID_HANDLE_VALUE
              && GetLastError() == ERROR_PIPE_BUSY);
        check("WAIT.02 it answers true and waits", UE5_StartPipeServer() && s_claimWatcherStarted && !Called("server start"));
        check("WAIT.03 a second start adds no second wait", UE5_StartPipeServer() && s_claimWatcherStarted);
        CloseHandle(cli); CloseHandle(srv);
        check("WAIT.04 the pipe is freed: it serves", waitFor([] { return Called("server start") == 1 && !s_claimWatcherStarted; }, 5000)
              && s_pipeServer.IsRunning());
        s_pipeServer.Stop();
        for (int how = 0; how < 2; ++how) {
            FreshSession();
            srv = pipeInstance(1); cli = client();
            UE5_StartPipeServer();
            if (how == 0) UE5_Shutdown(); else UE5_StopPipeServer();
            CloseHandle(cli); CloseHandle(srv);
            waitFor([] { return !s_claimWatcherStarted.load(); }, 5000);
            check(how == 0 ? "WAIT.05 a shutdown ends the wait: the freed pipe is not served"
                           : "WAIT.06 ⭐ a stop ends the wait too: the freed pipe is not served",
                  !Called("server start") && !s_pipeServer.IsRunning(), Joined());
            s_pipeServer.Stop();
        }
        FreshSession();
        Tot::RequestShutdown();   // what the last stop left up
        srv = pipeInstance(1); cli = client();
        UE5_StartPipeServer();
        Sleep(1200);              // past two looks of the wait
        CloseHandle(cli); CloseHandle(srv);
        check("WAIT.10 ⭐ a start after a stop waits too: that stop's flag does not end it",
              waitFor([] { return Called("server start") == 1; }, 3000), Joined());
        waitFor([] { return !s_claimWatcherStarted.load(); }, 5000);
        s_pipeServer.Stop();
        FreshSession();
        srv = pipeInstance(1); cli = client();
        g_stopLeavesStraggler = true;
        s_pipeServer.Stop();
        g_stopLeavesStraggler = false;
        check("WAIT.07 busy with this copy's own last clients: it serves beside them", UE5_StartPipeServer() && Called("server start") == 1);
        CloseHandle(cli); CloseHandle(srv);
        s_pipeServer.Stop();
        FreshSession();
        srv = pipeInstance(1);
        g_retireInFlight = true;
        check("WAIT.08 the copy being taken over still listens: it waits for that one", UE5_StartPipeServer() && s_claimWatcherStarted);
        g_retireInFlight = false;
        CloseHandle(srv);
        check("WAIT.09 ...and serves when it lets go", waitFor([] { return Called("server start") == 1 && !s_claimWatcherStarted; }, 5000));
        s_pipeServer.Stop();
    }

    // ══ ProcessEvent ═══════════════════════════════════════════════════════════════════════════════════════════════

    g_plainFn = Code({ 0x90 });
    g_peFn = Code(kNativeTest, kOutTest);
    g_actorFn = Code(kNativeTest);   // an override: the first test, not the second
    const uintptr_t sibFn = Code(kNativeSib, kOutSib);
    const uintptr_t lateNative = Code({ 0x90 }, kNativeTest);
    const uintptr_t vtBase = VTable({ { 0x268, g_peFn } }), vtActor = VTable({ { 0x268, g_actorFn } });
    auto vtables = [&](uintptr_t first, uintptr_t rest) {
        for (size_t i = 0; i < all.size(); ++i) PutP(all[i], 0, i == 0 ? first : rest);
    };
    FreshSession(); findsAll(); UE5_Init();

    {   blk("SLOT - the slot is found by what the function tests, not by its version");
        ArrayFx none;
        none.Blank();
        Aura::Init(none.Addr());
        FreshPe();
        RunPeDetection(true);
        check("SLOT.01 no object yet: not known, and nothing spent", UE5_GetProcessEventOffset() == Stark::kPeOffsetNotDetected
              && s_peDetectAttempts == 0);
        RunPeDetection(true);
        check("SLOT.02 ...said once", Logged("no UObject vtable available yet") == 1);
        Aura::InitWithExtendedLayout(gobjects, 24);
        vtables(vtBase, vtBase);
        RunPeDetection(true);
        check("SLOT.03 the two tests, the second far into the body", UE5_GetProcessEventOffset() == 0x268 && !s_peOffsetFromVersionTable,
              hex(static_cast<uintptr_t>(UE5_GetProcessEventOffset())));
        FreshPe();
        vtables(vtActor, vtBase);
        RunPeDetection(true);
        check("SLOT.04 a class that overrides it does not hide it", UE5_GetProcessEventOffset() == 0x268);
        FreshPe();
        const uintptr_t vtSib = VTable({ { 0x1F8, sibFn } });
        vtables(vtSib, vtSib);
        RunPeDetection(true);
        check("SLOT.05 the tests through an extended register", UE5_GetProcessEventOffset() == 0x1F8);
        FreshPe();
        const uintptr_t vtLate = VTable({ { 0x1F8, lateNative } });
        vtables(vtLate, vtLate);
        g_cachedUEVersion = 505;
        RunPeDetection(true);
        check("SLOT.06 the first test only counts early: the version's own slot, marked as a guess",
              UE5_GetProcessEventOffset() == 0x278 && s_peOffsetFromVersionTable, hex(static_cast<uintptr_t>(UE5_GetProcessEventOffset())));
        FreshPe();
        g_cachedUEVersion = 599;
        RunPeDetection(true);
        check("SLOT.07 a version nobody measured: the newest one's slot, said to be extrapolated", UE5_GetProcessEventOffset() == 0x250
              && Logged("EXTRAPOLATED") == 1);
        FreshPe();
        g_cachedUEVersion = 505;
        uint8_t* stub = B(Code({ 0x90 }));
        stub[0] = 0xC3;
        const uintptr_t vtStub = VTable({ { 0x278, reinterpret_cast<uintptr_t>(stub) } });
        vtables(vtStub, vtStub);
        RunPeDetection(true);
        check("SLOT.08 an empty virtual there is refused, for good", UE5_GetProcessEventOffset() == Stark::kPeOffsetFailed
              && Logged("detection FAILED") == 1);
        vtables(vtBase, vtBase);
        RunPeDetection(true);
        check("SLOT.09 ...and not looked for again", UE5_GetProcessEventOffset() == Stark::kPeOffsetFailed);
        FreshPe();
        {
            Aura::PoolInFluxScope moving(true);
            RunPeDetection(true);
            TryInstallGameThreadHook(true);
            check("SLOT.10 not while a recovery moves the array", UE5_GetProcessEventOffset() == Stark::kPeOffsetNotDetected
                  && s_lastPeDetectMs == 0 && !g_hookActive && s_lastHookAttemptMs == 0);
        }
    }

    {   blk("HOOK - installing it, and trying again");
        FreshPe();
        vtables(vtBase, vtBase);
        RunPeDetection(true);
        g_installOk = false;
        TryInstallGameThreadHook();
        check("HOOK.01 it hooks the function the slot holds", Called(("install " + hex(g_peFn).substr(2)).c_str()) == 1, Joined());
        TryInstallGameThreadHook();
        check("HOOK.02 a failure waits its cooldown", s_hookAttempts == 1 && Calls().size() == 1);
        TryInstallGameThreadHook(true);
        check("HOOK.03 a user's own attempt does not wait, and spends none of the budget", s_hookAttempts == 1 && Calls().size() == 2);
        for (int i = 0; i < 20; ++i) { s_lastHookAttemptMs = 0; TryInstallGameThreadHook(); }
        check("HOOK.04 the automatic ones end at the cap", s_hookAttempts == kMaxHookAttempts && Calls().size() == 1 + kMaxHookAttempts,
              num(static_cast<double>(Calls().size())));
        g_installOk = true;
        g_fires = 0;
        TryInstallGameThreadHook(true);
        check("HOOK.05 the success after them is reported as a recovery", g_hookActive && Logged("hook RECOVERED") == 1);
        Sleep(300);   // the validator reads its starting count first
        g_fires = 12;
        check("HOOK.06 fired within the window: validated, and the game thread's share passed on",
              waitFor([] { return Called("game thread 12/0") == 1 && Logged("validation OK") == 1; }, 4000), Joined());
        // Code the pre-flight refused is the same code at the next look: asking again answers the same, and says it again.
        FreshPe();
        RunPeDetection(true);
        g_installOk = false; g_refusalStands = true;
        TryInstallGameThreadHook();
        const int first = s_hookAttempts;
        for (int i = 0; i < 20; ++i) { s_lastHookAttemptMs = 0; TryInstallGameThreadHook(); }
        check("HOOK.08 ⭐ refused by the pre-flight: not tried again by itself, and no budget spent on it", Calls().size() <= 1
              && s_hookAttempts == first && Logged("will retry") == 0, Joined());
        const size_t before = Calls().size();
        TryInstallGameThreadHook(true);
        check("HOOK.09 ...a user's own attempt still asks", Calls().size() == before + 1);
        g_installOk = true; g_refusalStands = false; g_fires = 0;
        s_hookAttempts = 1; s_lastHookAttemptMs = 0;
        TryInstallGameThreadHook();
        check("HOOK.10 ...and other code there is tried", g_hookActive && waitFor([] { return Logged("The hook is KEPT") == 1; }, 4000));
        // A pattern's slot whose hook never fires is kept: an idle game reads the same.
        FreshPe();
        g_fires = 0;
        RunPeDetection(true);
        TryInstallGameThreadHook(true);
        check("HOOK.07 silent, found by pattern: kept", waitFor([] { return Logged("The hook is KEPT") == 1; }, 4000)
              && g_hookActive && !s_peOffsetDistrusted);
    }

    {   blk("GUESS - a table's slot whose hook never fires is not ProcessEvent");
        FreshPe();
        g_fires = 0;
        const uintptr_t vtNone = VTable({});
        vtables(vtNone, vtNone);
        RunPeDetection(true);
        TryInstallGameThreadHook(true);
        check("GUESS.01 the hook goes, the slot is looked for again", waitFor([] { return Called("remove hook") == 1; }, 4000)
              && UE5_GetProcessEventOffset() == Stark::kPeOffsetNotDetected && s_peOffsetDistrusted && s_peValidationFailures == 1);
        g_installOk = false;
        s_lastHookAttemptMs = 0;
        RunPeDetection(true);
        check("GUESS.02 meanwhile neither route calls the slot", UE5_CallProcessEventEx(hero, fnJump, 0, 0) == -3
              && UE5_CallProcessEventDirect(hero, fnJump, 0) == -3 && g_peCalls == 0 && Stark::PeOffsetUsable(UE5_GetProcessEventOffset()));
        g_installOk = true;
        TryInstallGameThreadHook(true);
        Sleep(300);
        g_fires = 5;
        check("GUESS.03 it fires after all: trusted again, the count forgotten", waitFor([] { return Logged("TRUSTED again") == 1; }, 4000)
              && !s_peOffsetDistrusted && s_peValidationFailures == 0);
        FreshPe();
        g_fires = 0;
        s_peValidationFailures = Stark::kMaxPeValidationFailures - 1;
        RunPeDetection(true);
        TryInstallGameThreadHook(true);
        check("GUESS.04 the last failure in a row ends it for the process", waitFor([] { return Called("remove hook") == 1; }, 4000)
              && UE5_GetProcessEventOffset() == Stark::kPeOffsetFailed);
        FreshPe();
        RunPeDetection(true);
        TryInstallGameThreadHook(true);
        s_processEventOffset = 0x268;   // a newer search replaced it
        check("GUESS.05 a verdict on a slot already replaced touches nothing", waitFor([] { return Logged("already been replaced") == 1; }, 4000)
              && g_hookActive && s_processEventOffset == 0x268 && !s_peOffsetDistrusted);
    }

    {   blk("CALL - the way a ProcessEvent call takes");
        FreshPe();
        vtables(vtBase, vtBase);
        check("CALL.01 nothing to call", UE5_CallProcessEventEx(0, fnJump, 0, 0) == -1 && UE5_CallProcessEventEx(hero, 0, 0, 0) == -1
              && UE5_CallProcessEventDirect(0, fnJump, 0) == -1 && UE5_CallProcessEventDirect(hero, 0, 0) == -1);
        g_fires = 1;
        check("CALL.02 the first call finds the slot and hooks it, then queues", UE5_CallProcessEventEx(hero, fnJump, 0x77, 16) == 0
              && g_enqueued.size() == 1 && g_enqueued[0].inst == hero && g_enqueued[0].func == fnJump && g_enqueued[0].params == 0x77
              && g_enqueued[0].size == 16 && !g_enqueued[0].drop && UE5_IsGameThreadHookActive(), num(static_cast<double>(g_enqueued.size())));
        check("CALL.02 the one for a caller that reports a timeout as nothing done asks for a request that never runs late",
              UE5_CallProcessEventOrDrop(hero, fnJump, 0x77, 16) == 0 && g_enqueued.size() == 2 && g_enqueued[1].drop
              && g_enqueued[1].inst == hero && g_enqueued[1].size == 16);
        check("CALL.03 the queue's answer comes back; the 3-argument export copies nothing", [&] {
            g_onEnqueue = [](const Enqueued&, std::shared_future<int32_t>*) { return -5; };
            const bool r = UE5_CallProcessEvent(hero, fnJump, 0x77) == -5 && g_enqueued.back().size == 0;
            g_onEnqueue = nullptr;
            return r; }());
        // With the hook down the call is made here, on this thread.
        g_hookActive = false; g_installOk = false;
        s_hookAttempts = kMaxHookAttempts;
        g_peCalls = 0;
        check("CALL.04 no hook: called here, with its arguments", UE5_CallProcessEventEx(hero, fnJump, 0x77, 16) == 0 && g_peCalls == 1
              && g_peInst == reinterpret_cast<void*>(hero) && g_peFunc == reinterpret_cast<void*>(fnJump)
              && g_peParams == reinterpret_cast<void*>(0x77));
        UE5_CallProcessEventEx(hero, fnJump, 0, 0);
        check("CALL.05 ...said once per change", Logged("game-thread hook NOT active") == 1);
        g_ifFree = true;
        check("CALL.06 an if_free caller is refused", UE5_CallProcessEventEx(hero, fnJump, 0, 0) == Stark::kInvokeNeedsGameThread && g_peCalls == 2);
        g_ifFree = false;
        int32_t rc = 0;
        std::thread([&] { Tot::MarkBackgroundWorker(); rc = UE5_CallProcessEventEx(hero, fnJump, 0, 0); }).join();
        check("CALL.07 a worker is refused", rc == -8 && g_peCalls == 2, num(rc));
        const uintptr_t broken = Blob();
        check("CALL.08 an instance with no vtable", UE5_CallProcessEventEx(broken, fnJump, 0, 0) == -2);
        PutP(broken, 0, Blob(0x400));
        check("CALL.09 an empty slot", UE5_CallProcessEventEx(broken, fnJump, 0, 0) == -3 && UE5_CallProcessEventDirect(broken, fnJump, 0) == -3);
        g_peFaults = true;
        check("CALL.10 a fault inside it is answered", UE5_CallProcessEventEx(hero, fnJump, 0, 0) == -4);
        g_peFaults = false;
        g_hookActive = true;
        UE5_CallProcessEventEx(hero, fnJump, 0, 0);
        check("CALL.11 back up: said once, with how many went around it", Logged("ACTIVE again") == 1 && Logged("(7 invoke(s)") == 1);
        Forget();
        g_hookedAt = g_peFn; g_hasOriginal = true;
        check("CALL.12 direct, at the hooked function: through the trampoline", UE5_CallProcessEventDirect(hero, fnJump, 0x77) == 0
              && Joined() == "trampoline 1", Joined());
        Forget();
        const uintptr_t actor = Obj(cHero, "Overrides");
        PutP(actor, 0, vtActor);
        Stark::g_ownRc = -4;
        check("CALL.13 direct, on a class that overrides it: the override, marked as our own call",
              UE5_CallProcessEventDirect(actor, fnJump, 0x77) == -4 && Joined() == "own call " + hex(g_actorFn).substr(2) + " 1", Joined());
        Stark::g_ownRc = 0;
        FreshPe();
        check("CALL.14 the hook on request", UE5_EnsureGameThreadHook() && g_hookActive && s_hookAttempts == 1);
        FreshPe();
        s_processEventOffset = Stark::kPeOffsetFailed;
        check("CALL.15 ...refused where the slot is unknown for good", !UE5_EnsureGameThreadHook() && !Called("install"));
    }

    // ══ the debug camera ═══════════════════════════════════════════════════════════════════════════════════════════

    // What the engine's ToggleDebugCamera does, run by the fake queue.
    auto camOn = [&] { return GetP(dcc, kOrigPc) != 0; };
    bool canDisable = true;
    auto toggle = [&] {
        if (!camOn()) {
            PutP(dcc, kOrigPc, pc); PutP(dcc, kOrigPl, lp); PutP(dcc, kPlayer, lp); PutP(pc, kPlayer, 0); PutP(lp, kLpPc, dcc);
            PutP(cheat, kRef, dcc);
        } else if (canDisable) {
            PutP(dcc, kOrigPc, 0); PutP(dcc, kOrigPl, 0); PutP(dcc, kPlayer, 0); PutP(pc, kPlayer, lp); PutP(lp, kLpPc, pc);
        }
    };
    int toggles = 0;
    auto freshCam = [&] {
        FreshPe();
        vtables(vtBase, vtBase);
        s_processEventOffset = 0x268;
        g_hookActive = true;
        canDisable = true;
        toggles = 0;
        s_dbgCamInFlight = -1; s_dbgCamOwner = s_dbgCamSentBy = s_dbgCamJoinedBy = s_dbgCamQueuedId = 0;
        s_dbgCamQueued = Stark::QueuedInvoke();
        for (int o : { kOrigPc, kOrigPl, kPlayer }) PutP(dcc, o, 0);
        PutP(cheat, kRef, 0); PutP(cheat, kRefClass, cDcc); PutP(pc, kPlayer, lp); PutP(lp, kLpPc, pc);
        main_.Fill(all);
        g_onEnqueue = [&](const Enqueued& e, std::shared_future<int32_t>*) {
            if (e.inst == cheat && e.func == fnToggle) { ++toggles; toggle(); }
            return 0;
        };
    };
    {   blk("CAM - the debug camera is set, not toggled");
        freshCam();
        check("CAM.01 off", UE5_GetDebugCameraState() == 0);
        check("CAM.02 on", UE5_SetDebugCamera(1) == 1 && toggles == 1 && GetP(lp, kLpPc) == dcc && UE5_GetDebugCameraState() == 1);
        check("CAM.03 on again sends nothing", UE5_SetDebugCamera(5) == 1 && toggles == 1);
        check("CAM.04 off", UE5_SetDebugCamera(0) == 0 && toggles == 2 && GetP(lp, kLpPc) == pc);
        check("CAM.05 off again sends nothing", UE5_SetDebugCamera(0) == 0 && toggles == 2);
        UE5_SetDebugCamera(1);
        PutP(cheat, kRef, 0);
        check("CAM.06 the CheatManager does not name the camera: found among the objects", UE5_GetDebugCameraState() == 1);
        canDisable = false;
        check("CAM.07 a toggle that cannot turn it off: the view is given back by hand", UE5_SetDebugCamera(0) == 0
              && GetP(lp, kLpPc) == pc && GetP(pc, kPlayer) == lp && GetP(dcc, kPlayer) == 0 && GetP(dcc, kOrigPl) == 0);
        // [DBGCAM-58-REENABLE] The camera's controller has a CheatManager of its own, and here it comes first.
        freshCam();
        std::vector<uintptr_t> with = all;
        with.insert(with.begin(), Obj(cCheat, "CheatManager_1", dcc));
        main_.Fill(with);
        check("CAM.08 the player's CheatManager is asked, not the camera's own", UE5_SetDebugCamera(1) == 1 && toggles == 1
              && g_enqueued.size() == 1, num(static_cast<double>(g_enqueued.size())));
        main_.Fill(all);
    }
    {   blk("CAMNO - no live CheatManager");
        freshCam();
        std::vector<uintptr_t> without;
        for (uintptr_t o : all) if (o != cheat) without.push_back(o);
        main_.Fill(without);
        check("CAMNO.01 on: refused, nothing is sent to the class default object",
              UE5_SetDebugCamera(1) == Mimic::DBGCAM_ERR_NO_LIVE_CHEATMANAGER && g_enqueued.empty());
        toggle();
        check("CAMNO.02 off: given back by hand", UE5_SetDebugCamera(0) == 0 && g_enqueued.empty() && GetP(lp, kLpPc) == pc);
        without.clear();
        for (uintptr_t o : all) if (o != cheat && o != cheatCdo && o != dcc) without.push_back(o);
        main_.Fill(without);
        check("CAMNO.03 neither a CheatManager nor a camera: unknown", UE5_GetDebugCameraState() == -1 && UE5_SetDebugCamera(1) == -1
              && UE5_SetDebugCamera(0) == -1);
        freshCam();
        PutP(cCheat, DynOff::USTRUCT_CHILDREN, 0);
        const int32_t rc = UE5_SetDebugCamera(1);
        PutP(cCheat, DynOff::USTRUCT_CHILDREN, fnToggle);
        check("CAMNO.04 no toggle function: -1, and the next Set is not blocked", rc == -1 && UE5_SetDebugCamera(1) == 1, num(rc));
    }
    {   blk("CAMQ - a toggle that has not run yet");
        freshCam();
        std::promise<int32_t> ran;
        g_lastQueuedId = 77;
        g_owner = 3;
        g_onEnqueue = [&](const Enqueued&, std::shared_future<int32_t>* q) { *q = ran.get_future().share(); return -5; };
        uint64_t who = 9;
        check("CAMQ.01 the wait timed out: -5, and it is still to run", UE5_SetDebugCamera(1) == -5
              && FrierenDebugCamera::ToggleOutstanding() && FrierenDebugCamera::PendingOn(who) && who == 3, num(static_cast<double>(who)));
        check("CAMQ.02 off meanwhile: refused, nothing sent", UE5_SetDebugCamera(0) == Stark::kToggleBlockedByQueued && g_enqueued.size() == 1);
        uint64_t joined = 0;
        check("CAMQ.03 nobody joined yet", !FrierenDebugCamera::ConsumeJoin(3, joined));
        g_owner = 8; g_ifFree = true;
        check("CAMQ.04 an if_free caller does not join it", UE5_SetDebugCamera(1) == -5 && s_dbgCamOwner == 3);
        g_ifFree = false;
        Forget();
        check("CAMQ.05 another client asks for the same: it is that client's now", UE5_SetDebugCamera(1) == -5
              && FrierenDebugCamera::PendingOn(who) && who == 8 && Joined() == "retag 77 -> 8" && g_enqueued.size() == 1, Joined());
        toggle();
        ran.set_value(0);
        check("CAMQ.06 it ran: nothing is outstanding, and the camera is on", !FrierenDebugCamera::ToggleOutstanding()
              && !FrierenDebugCamera::PendingOn(who) && who == 0 && UE5_GetDebugCameraState() == 1);
        check("CAMQ.07 the sender is told once who joined", !FrierenDebugCamera::ConsumeJoin(4, joined)
              && FrierenDebugCamera::ConsumeJoin(3, joined) && joined == 8 && !FrierenDebugCamera::ConsumeJoin(3, joined));
        // During the dispatch itself.
        freshCam();
        g_owner = 3;
        int32_t same = 0, opposite = 0;
        bool pending = false;
        std::promise<int32_t> later;
        g_onEnqueue = [&](const Enqueued&, std::shared_future<int32_t>* q) {
            std::thread([&] {
                opposite = UE5_SetDebugCamera(0);
                g_owner = 8;
                same = UE5_SetDebugCamera(1);
                pending = FrierenDebugCamera::PendingOn(who) && FrierenDebugCamera::ToggleOutstanding();
            }).join();
            *q = later.get_future().share();
            return -5;
        };
        Forget();
        UE5_SetDebugCamera(1);
        check("CAMQ.08 while it is dispatched: the same direction joins, the other is refused", same == -5
              && opposite == Stark::kToggleBlockedByQueued && pending && who == 8, num(same) + " " + num(opposite));
        check("CAMQ.09 ...and what is left queued is the joiner's", Called("retag 77 -> 8") == 1, Joined());
        later.set_value(-7);
        freshCam();
        g_onEnqueue = [&](const Enqueued&, std::shared_future<int32_t>*) { return -4; };
        check("CAMQ.10 a toggle that faulted: -1", UE5_SetDebugCamera(1) == -1 && !FrierenDebugCamera::ToggleOutstanding());
        g_onEnqueue = [&](const Enqueued&, std::shared_future<int32_t>*) { return Stark::kInvokeHeldByOther; };
        check("CAMQ.11 a refusal passes through", UE5_SetDebugCamera(1) == Stark::kInvokeHeldByOther);
        freshCam();
        g_owner = 3;
        s_dbgCamSentBy = 3; s_dbgCamJoinedBy = 8;   // what an earlier toggle left: a join nobody asked about
        joined = 9;
        check("CAMQ.12 a new toggle has no joiner yet", UE5_SetDebugCamera(1) == 1 && !FrierenDebugCamera::ConsumeJoin(3, joined) && joined == 0);
        g_owner = 0;
    }
    {   blk("CAMBACK - the view given back by hand, when something in the way cannot be written");
        const auto on = [&](uintptr_t player, uintptr_t original, uintptr_t camera) {   // an active camera, and no CheatManager
            freshCam();
            std::vector<uintptr_t> objs;
            for (uintptr_t o : all) if (o != cheat && o != dcc) objs.push_back(o);
            objs.push_back(camera);
            main_.Fill(objs, 0, false);
            if (camera == dcc) { PutP(dcc, kOrigPc, original); PutP(dcc, kOrigPl, player); PutP(dcc, kPlayer, player); }
        };
        const uintptr_t lpRo = ReadOnlyObj([&](uintptr_t o) { InitObj(o, cLp, "LocalPlayer_1"); PutP(o, kLpPc, dcc); });
        on(lpRo, pc, dcc);
        check("CAMBACK.01 the view cannot be moved: nothing else is, and the camera still reads on", UE5_SetDebugCamera(0) == 1
              && GetP(dcc, kOrigPc) == pc && GetP(dcc, kPlayer) == lpRo && Logged("the view write FAILED") == 1);
        const uintptr_t pcRo = ReadOnlyObj([&](uintptr_t o) { InitObj(o, cPc, "PlayerController_1"); });
        on(lp, pcRo, dcc);
        check("CAMBACK.02 the player's own controller cannot be written: the rest is, and it is said", UE5_SetDebugCamera(0) == 0
              && GetP(lp, kLpPc) == pcRo && GetP(dcc, kOrigPc) == 0 && GetP(dcc, kPlayer) == 0 && GetP(dcc, kOrigPl) == 0
              && Logged("FAILED (mask 0x1:") == 1);
        const uintptr_t dccRo = ReadOnlyObj([&](uintptr_t o) {
            InitObj(o, cDcc, "DebugCameraController_1"); PutP(o, kOrigPc, pc); PutP(o, kOrigPl, lp); PutP(o, kPlayer, lp); });
        on(lp, pc, dccRo);
        PutP(pc, kPlayer, 0);
        check("CAMBACK.03 the camera's cannot: the view is back, and it is said", UE5_SetDebugCamera(0) == 1 && GetP(lp, kLpPc) == pc
              && GetP(pc, kPlayer) == lp && Logged("FAILED (mask 0xE:") == 1);
        on(0, pc, dcc);
        PutP(lp, kLpPc, dcc);
        check("CAMBACK.04 a camera with no player gives nothing back", UE5_SetDebugCamera(0) == 1 && GetP(lp, kLpPc) == dcc && GetP(dcc, kOrigPc) == pc);
        main_.Fill(all);
        freshCam();
    }
    {   blk("OBJ - a picked object handed to a weak, soft or interface parameter");
        FreshPe();
        s_processEventOffset = 0x268;
        g_hookActive = true;
        constexpr uint64_t kParm = 0x80, kRet = 0x580;
        const uintptr_t cKsl = Class("KismetSystemLibrary", cObject, 0, 0x28, pkgEngine);
        const uintptr_t ksl = Obj(cKsl, "Default__KismetSystemLibrary", 0, Grimoire::RF_CLASS_DEFAULT_OBJECT);
        PutP(ksl, 0, vtBase);
        const uintptr_t cUsable = Class("Usable", cObject, 0, 0x28, pkgEngine), cOther = Class("Other", cObject, 0, 0x28, pkgEngine);
        const uintptr_t fnTake = Func("Take", cHero, 0x401, Props({ { "WeakObjectProperty", "Weak", 0, 8, kParm }, { "SoftObjectProperty", "Soft", 8, 0x28, kParm } }), 2, 0x30);
        const uintptr_t fnUse = Func("Use", cHero, 0x401, Props({ { "InterfaceProperty", "What", 0, 16, kParm } }), 1, 16);
        PutP(g_field["What"], DynOff::FSTRUCTPROP_STRUCT, cUsable);
        const uintptr_t fnUseOther = Func("UseOther", cHero, 0x401, Props({ { "InterfaceProperty", "Else", 0, 16, kParm } }), 1, 16);
        PutP(g_field["Else"], DynOff::FSTRUCTPROP_STRUCT, cOther);
        std::vector<uintptr_t> objs = all;
        main_.Fill(objs);
        std::string why;
        uint8_t a[0x30] = {};
        const auto pick = [&] { memset(a, 0, sizeof a); memcpy(a, &hero, 8); memcpy(a + 8, &hero, 8); why.clear(); };
        const auto ask = [&](uintptr_t fn, bool direct = false) { return FrierenInvoke::PrepareObjectParams(fn, a, sizeof a, direct, why); };
        pick();
        check("OBJ.01 no library to make the pointer: refused, and said", !ask(fnTake) && why.find("KismetSystemLibrary not found") != std::string::npos
              && Logged("Take refused") == 1, why);
        objs.push_back(ksl);
        main_.Fill(objs);
        pick();
        check("OBJ.02 nor its function", !ask(fnTake) && why.find("Conv_ObjectToSoftObjectReference not found") != std::string::npos, why);
        uintptr_t fnConv = Func("Conv_ObjectToSoftObjectReference", cKsl, 0x2401);
        pick();
        check("OBJ.03 one with no parameters is not it", !ask(fnTake) && why.find("'s parameters: no parameters") != std::string::npos, why);
        const auto shape = [&](std::initializer_list<Prop> list) { PutP(fnConv, DynOff::USTRUCT_CHILDPROPS, Props(list)); };
        bool odd = true;
        for (int i = 0; i < 4; ++i) {
            if (i == 0) shape({ { "NameProperty", "Object", 0, 8, kParm }, { "SoftObjectProperty", "ReturnValue", 8, 0x28, kRet } });
            if (i == 1) shape({ { "ObjectProperty", "Object", 0, 8, kParm } });
            if (i == 2) shape({ { "ObjectProperty", "Object", 0, 8, kParm }, { "SoftObjectProperty", "ReturnValue", 8, 4, kRet } });
            if (i == 3) shape({ { "ObjectProperty", "Object", 0, 4, kParm }, { "SoftObjectProperty", "ReturnValue", 8, 0x28, kRet } });
            pick();
            odd = !ask(fnTake) && why.find("reads as an unexpected shape") != std::string::npos && odd;
        }
        check("OBJ.04 nor one that takes or gives something else", odd && g_enqueued.empty(), why);
        shape({ { "ObjectProperty", "Object", 0, 8, kParm }, { "SoftObjectProperty", "ReturnValue", 8, 0x28, kRet } });
        const int32_t heroAt = Ubel::GetIndex(hero), serial = 5;
        memcpy(main_.items.get() + static_cast<size_t>(heroAt) * 24 + 16, &serial, 4);
        const auto convert = [&](uint8_t* p) {   // what the engine's function writes: the weak pair, then the path
            uintptr_t given = 0;
            memcpy(&given, p, 8);
            const int32_t at = given ? Ubel::GetIndex(given) : -1;
            memcpy(p + 8, &at, 4); memcpy(p + 12, &serial, 4); memset(p + 16, 0x5A, 0x20);
        };
        int32_t rc = 0;
        g_onEnqueue = [&](const Enqueued& e, std::shared_future<int32_t>*) { if (rc == 0) convert(B(e.params)); return rc; };
        pick();
        int32_t weak[2] = {}, soft[2] = {};
        const bool sent = ask(fnTake);
        memcpy(weak, a, 8); memcpy(soft, a + 8, 8);
        check("OBJ.05 each becomes the engine's own pointer to it", sent && weak[0] == heroAt && weak[1] == 5 && soft[0] == heroAt && soft[1] == 5
              && a[16] == 0x5A && a[0x2F] == 0x5A && Logged("Take passes 2 picked object(s)") == 1, why);
        check("OBJ.06 made on the game thread, and dropped if nobody waits for it any more", g_enqueued.size() == 2 && g_enqueued[0].inst == ksl
              && g_enqueued[0].func == fnConv && g_enqueued[0].size == 0x30 && g_enqueued[0].drop, num(static_cast<double>(g_enqueued.size())));
        g_enqueued.clear();
        Forget();
        Stark::g_onOwn = convert;
        pick();
        const bool here = ask(fnTake, true);
        Stark::g_onOwn = nullptr;
        memcpy(weak, a, 8);
        check("OBJ.07 a direct call makes them directly too", here && weak[0] == heroAt && g_enqueued.empty()
              && Called(("own call " + hex(g_peFn).substr(2) + " 0").c_str()) == 2, why);
        rc = -5;
        pick();
        check("OBJ.08 one that did not run: refused, with its code", !ask(fnTake) && why.find("ProcessEvent returned -5") != std::string::npos, why);
        rc = 0;
        // The library went and another came: the address kept now names something else.
        const uintptr_t old = fnConv;
        Put32(old, Grimoire::OFF_UOBJECT_NAME, FName("Gone"));
        Ubel::ClearNameCache();
        fnConv = Func("Conv_ObjectToSoftObjectReference", cKsl, 0x2401, GetP(old, DynOff::USTRUCT_CHILDPROPS), 2, 0x30, 8);
        g_enqueued.clear();
        pick();
        check("OBJ.09 a function that is no longer there is looked up again", ask(fnTake) && !g_enqueued.empty() && g_enqueued[0].func == fnConv, why);
        memset(a, 0, sizeof a);
        const uint64_t number = 0x1122334455667788ull;
        memcpy(a, &number, 8);
        g_enqueued.clear();
        Forget();
        check("OBJ.10 what is no object goes as written", ask(fnTake) && memcmp(a, &number, 8) == 0 && g_enqueued.empty() && !Logged("passes"), why);
        check("OBJ.11 nothing to look at: nothing to refuse", FrierenInvoke::PrepareObjectParams(0, a, sizeof a, false, why)
              && FrierenInvoke::PrepareObjectParams(fnTake, nullptr, 0, false, why));
        Forget();
        check("OBJ.12 no parameters: not worth a word", ask(fnJump) && !Logged("were not read"));
        const uintptr_t fnOdd = Func("Odd", cHero, 0x401, Props({ { "WeakObjectProperty", "Far", 0x20000, 8, kParm } }), 1, 8);
        check("OBJ.13 parameters that cannot be read: sent, and said", ask(fnOdd) && Logged("were not read (implausible parameter 'Far')") == 1);
        const uintptr_t fnPart = Func("Part", cHero, 0x401, Props({ { "StructProperty", "Blind", 0, 8, kParm } }), 1, 8);
        check("OBJ.14 ...or only in part", ask(fnPart) && Logged("Part's struct parameters were read only in part") == 1);
        // Interfaces: { class, offset of its part in the object, by a Blueprint }, on the class.
        static uint8_t implemented[16] = {};
        const int32_t part = 0x40, one = 1;
        memcpy(implemented, &cUsable, 8); memcpy(implemented + 8, &part, 4);
        PutP(cHero, 0xC0, reinterpret_cast<uintptr_t>(implemented)); Put32(cHero, 0xC8, one); Put32(cHero, 0xCC, one);
        pick(); memset(a + 8, 0, 8);
        uintptr_t half = 0;
        const bool used = ask(fnUse);
        memcpy(&half, a + 8, 8);
        check("OBJ.15 an interface gets the object's own part of it", used && half == hero + 0x40, hex(half));
        pick(); memset(a + 8, 0, 8);
        check("OBJ.16 one its class does not have: refused by name", !ask(fnUseOther) && why.find("its class implements no Other") != std::string::npos, why);
        DynOff::UCLASS_INTERFACES.store(-1);
        pick(); memset(a + 8, 0, 8);
        const bool blind = ask(fnUseOther);
        DynOff::UCLASS_INTERFACES.store(0xC0);
        memcpy(&half, a + 8, 8);
        check("OBJ.17 where interfaces cannot be read it goes as written", blind && half == 0, why);
        PutP(cHero, 0xC0, 0); Put32(cHero, 0xC8, 0);
        main_.Fill(all);
        FreshPe();
    }

    // ══ the exports ════════════════════════════════════════════════════════════════════════════════════════════════

    FreshSession(); findsAll(); UE5_Init(); FreshPe();
    char buf[64];
    {   blk("READ - objects, classes and fields");
        check("READ.01 a name", UE5_GetObjectName(hero, buf, sizeof buf) && std::string(buf) == "BP_Hero_C_0", buf);
        check("READ.02 a full name", UE5_GetObjectFullName(hero, buf, sizeof buf) && std::string(buf).find("Level01") != std::string::npos
              && std::string(buf).find("BP_Hero_C_0") != std::string::npos, buf);
        check("READ.03 class and outer", UE5_GetObjectClass(hero) == cHero && UE5_GetObjectOuter(hero) == world);
        check("READ.04 no buffer: false", !UE5_GetObjectName(hero, nullptr, 9) && !UE5_GetObjectName(hero, buf, 0));
        memset(buf, 'x', sizeof buf);
        check("READ.05 a short buffer is cut and ended", UE5_GetObjectName(hero, buf, 5) && !memcmp(buf, "BP_H\0x", 6), std::string(buf, 6));
        check("READ.06 by name, by path, by nothing", UE5_FindObject("Level01") == world && UE5_FindObject("/Script/Engine.Actor") == cActor
              && UE5_FindObject(nullptr) == 0 && UE5_FindObject("Nobody") == 0);
        check("READ.07 a class, never an object of that name", UE5_FindClass("Actor") == cActor && UE5_FindClass("BP_Hero_C_0") == 0
              && UE5_FindClass(nullptr) == 0);
        check("READ.08 an instance, never the class default object", UE5_FindInstanceOfClass("Actor") == hero
              && UE5_FindInstanceOfClass("") == 0 && UE5_FindInstanceOfClass(nullptr) == 0);
        const uintptr_t cChannel = Class("ActorChannel", cObject, 0, 0x40, pkgEngine);
        std::vector<uintptr_t> with = all;
        with.insert(with.begin(), { cChannel, Obj(cChannel, "Default__ActorChannel", 0, Grimoire::RF_CLASS_DEFAULT_OBJECT), Obj(cChannel, "ActorChannel_0") });
        main_.Fill(with);
        check("READ.17 ...nor one whose class name merely contains it", UE5_FindInstanceOfClass("Actor") == hero);
        main_.Fill(all);
        check("READ.09 a function, its own and its base's", UE5_FindFunctionByName(cHero, "Jump") == fnJump
              && UE5_FindFunctionByName(cHero, "SetActorHiddenInGame") == fnHide && UE5_FindFunctionByName(cActor, "Jump") == 0
              && UE5_FindFunctionByName(0, "Jump") == 0 && UE5_FindFunctionByName(cHero, "") == 0);
        check("READ.10 an FName, with its number", UE5_ResolveFName(static_cast<uint64_t>(FName("Level01")), buf, sizeof buf)
              && std::string(buf) == "Level01" && UE5_ResolveFName(static_cast<uint64_t>(FName("Level01")) | (3ull << 32), buf, sizeof buf)
              && std::string(buf) == "Level01_2", buf);
        const int numberAt = DynOff::FNAME_NUMBER;
        DynOff::FNAME_NUMBER = 8;
        check("READ.11 ...and without it where the second half is no number", UE5_ResolveFName(static_cast<uint64_t>(FName("Level01")) | (3ull << 32), buf, sizeof buf)
              && std::string(buf) == "Level01", buf);
        DynOff::FNAME_NUMBER = numberAt;
        check("READ.12 a class's size", UE5_GetClassPropsSize(cActor) == 0x50 && UE5_GetClassPropsSize(0) == 0);
        check("READ.13 a bool's bit, and none for a float", UE5_GetFieldBoolMask(g_field["bHidden"]) == 4
              && UE5_GetFieldBoolMask(g_field["Health"]) == 0 && UE5_GetFieldBoolMask(0) == 0);
        {   // [FIXED-ARRAY-REST-2026-12-23]
            const auto dimOf = [&](int32_t dim) {
                const uintptr_t f = Blob();
                Put32(f, DynOff::FPROPERTY_ELEMSIZE - 4, dim);
                return UE5_GetFieldArrayDim(f);
            };
            check("READ.13a how many values a field holds", UE5_GetFieldArrayDim(g_field["Health"]) == 1 && dimOf(3) == 3 && dimOf(0x10000) == 0x10000);
            check("READ.13b one where the count is no count", dimOf(0) == 1 && dimOf(-1) == 1 && dimOf(0x10001) == 1 && UE5_GetFieldArrayDim(0) == 1 && UE5_GetFieldArrayDim(0x10) == 1);
            DynOff::bUseFProperty = false;
            const uintptr_t old = Blob();
            Put32(old, DynOff::UPROPERTY_ELEMSIZE - 4, 5);
            const int32_t was = UE5_GetFieldArrayDim(old);
            DynOff::bUseFProperty = true;
            check("READ.13c UProperty's own place", was == 5, num(was));
        }
        check("READ.14 a field's struct and a field's class", UE5_GetFieldStructClass(g_field["Stats"]) == sHealth
              && UE5_GetFieldPropertyClass(g_field["Owner"]) == cActor && UE5_GetFieldPropertyClass(g_field["Stats"]) == 0);
        check("READ.15 the mailbox's address", UE5_GetMailboxAddr() == reinterpret_cast<uintptr_t>(&g_invokeMailbox)
              && !UE5_IsPipeConnected());
        UE5_SetObjectDecryption([](uintptr_t p) { return p ? p ^ 0 : p; });
        check("READ.16 a decryptor set and cleared", Logged("Custom decryption set") == 1 && [] { UE5_SetObjectDecryption(nullptr);
              return Logged("Decryption cleared") == 1; }());
    }
    {   blk("WALK - a class's fields, one by one");
        const int32_t n = UE5_WalkClassBegin(cActor);
        check("WALK.01 how many", n == 4, num(n));
        uintptr_t at = 0;
        char type[32];
        int32_t off = 0, size = 0;
        check("WALK.02 the first", UE5_WalkClassGetField(0, &at, buf, sizeof buf, type, sizeof type, &off, &size) && at == g_field["Health"]
              && std::string(buf) == "Health" && std::string(type) == "FloatProperty" && off == 0x30 && size == 4, buf);
        check("WALK.03 every output may be left out", UE5_WalkClassGetField(1, nullptr, nullptr, 0, nullptr, 0, nullptr, nullptr));
        check("WALK.04 none past the end", !UE5_WalkClassGetField(4, &at, buf, 9, type, 9, &off, &size)
              && !UE5_WalkClassGetField(-1, &at, buf, 9, type, 9, &off, &size));
        g_yield = Land::YieldState::Yielded;
        g_routing = true;
        g_route.refuse = true;
        check("WALK.05 a walk begun here is read and ended here after a hand-over", UE5_WalkClassGetField(3, &at, buf, sizeof buf, type, sizeof type, &off, &size)
              && std::string(buf) == "bHidden");
        UE5_WalkClassEnd();
        check("WALK.06 ...and after its end it is the later copy's", !UE5_WalkClassGetField(0, &at, buf, 9, type, 9, &off, &size)
              && g_routed == "UE5_WalkClassGetField");
        s_walkOpenHere = true;
        check("WALK.07 a new walk there closes the one open here", UE5_WalkClassBegin(cActor) == -1 && !s_walkOpenHere);
        g_routing = false; g_route = {}; g_yield = Land::YieldState::None;
        UE5_WalkClassBegin(cActor); UE5_WalkClassEnd();
        check("WALK.08 ended: no fields", !UE5_WalkClassGetField(0, &at, buf, 9, type, 9, &off, &size));
    }
    {   blk("TP - teleport's outputs");
        g_pose = { 1, 2, 3, 4, 5, 6 };
        g_marker = {};
        g_marker.P = { 7, 8, 9, 10, 11, 12 };
        snprintf(g_marker.MapName, sizeof g_marker.MapName, "%s", "\xE8\xA7\x92\xE8\x89\xB2\xE5\xBA\xA7");   // three characters, 9 bytes
        double p[6] = {};
        int32_t rel = 7;
        g_parentRel = true;
        check("TP.01 the pose, and that it is relative", UE5_TeleportGetPoseEx(p, buf, sizeof buf, &rel) == 0 && p[0] == 1 && p[5] == 6 && rel == 1);
        check("TP.02 the short form", UE5_TeleportGetPose(p, buf, sizeof buf) == 0 && p[3] == 4);
        check("TP.03 a marker", UE5_TeleportGetMarker(2, p, buf, sizeof buf) == 0 && p[0] == 7 && p[1] == 8 && p[2] == 9 && p[3] == 10
              && p[4] == 11 && p[5] == 12 && std::string(buf) == g_marker.MapName && Called("GetMarker 2") == 1);
        memset(buf, 'x', sizeof buf);
        UE5_TeleportGetMarker(2, p, buf, 9);
        check("TP.04 ⭐ a name cut to the buffer ends at a whole character", std::string(buf) == "\xE8\xA7\x92\xE8\x89\xB2",
              num(static_cast<double>(strlen(buf))));
        g_marker.ParentRelative = true;
        check("TP.05 its flag, and the last pose's", UE5_TeleportGetMarkerEx(1, p, buf, sizeof buf, &rel) == 0 && rel == 1
              && (rel = 0, UE5_TeleportGetLastEx(p, buf, sizeof buf, &rel)) == 0 && rel == 1);
        check("TP.06 the last pose", (p[0] = 0, UE5_TeleportGetLast(p, nullptr, 0)) == 0 && p[0] == 7);
        const auto whole = [&](auto&& ask) {
            double q[6] = {};
            char map[64] = "x";
            return ask(q, map, 64) == 0 && q[0] == 7 && q[1] == 8 && q[2] == 9 && q[3] == 10 && q[4] == 11 && q[5] == 12
                && std::string(map) == g_marker.MapName && ask(q, nullptr, 64) == 0 && (map[0] = 'x', ask(q, map, 0)) == 0 && map[0] == 'x';
        };
        check("TP.14 each marker reader fills the pose and the map, or neither where none is asked for",
              whole([](double* q, char* m, int32_t n) { return UE5_TeleportGetMarker(1, q, m, n); })
              && whole([](double* q, char* m, int32_t n) { return UE5_TeleportGetLast(q, m, n); })
              && whole([](double* q, char* m, int32_t n) { return UE5_TeleportGetMarkerEx(1, q, m, n, nullptr); })
              && whole([](double* q, char* m, int32_t n) { return UE5_TeleportGetLastEx(q, m, n, nullptr); }));
        g_rc = -3;
        p[0] = 99; rel = 7;
        check("TP.07 a failure leaves the pose and says 0", UE5_TeleportGetPoseEx(p, nullptr, 0, &rel) == -3 && p[0] == 99 && rel == 0
              && (rel = 7, UE5_TeleportGetMarkerEx(0, p, nullptr, 0, &rel)) == -3 && rel == 0
              && (rel = 7, UE5_TeleportGetLastEx(p, nullptr, 0, &rel)) == -3 && rel == 0 && p[0] == 99
              && UE5_TeleportGetMarker(0, p, buf, 9) == -3 && UE5_TeleportGetLast(p, buf, 9) == -3 && p[0] == 99);
        check("TP.08 no output asked for", UE5_TeleportGetPoseEx(nullptr, nullptr, 0, nullptr) == -3 && UE5_TeleportGetPov(nullptr) == -3);
        g_rc = 0;
        g_pov = {};
        g_pov.Cam = { 1, 2, 3, 4, 5, 6 }; g_pov.Fov = 90; g_pov.Pawn = { 7, 8, 9 }; g_pov.HasPawn = true;
        double v[11] = {};
        bool order = UE5_TeleportGetPov(v) == 0;
        const double want[11] = { 1, 2, 3, 4, 5, 6, 90, 7, 8, 9, 1 };
        for (int i = 0; i < 11; ++i) order = order && v[i] == want[i];
        check("TP.09 the camera's view, in order", order);
        check("TP.10 a relative move", UE5_TeleportRelative(500, 1, p) == 0 && p[0] == 1 && p[5] == 6 && Called("TeleportRelative 500 1") == 1);
        g_landingKnown = false;
        check("TP.11 ...whose landing nobody read: no number", UE5_TeleportRelative(500, 0, p) == 0 && std::isnan(p[0]) && std::isnan(p[5]));
        g_landingKnown = true;
        Forget();
        UE5_TeleportSaveMarker(1); UE5_TeleportRecallMarker(2, 9); UE5_TeleportClearMarker(0); UE5_TeleportRecallLast();
        UE5_TeleportToCursor(50.5, 3, 1); UE5_TeleportRecallExplicit(1, 2, 3, 4, 5, 6, 2);
        check("TP.12 the arguments arrive", Joined() == "SaveMarker 1 | RecallMarker 2 1 | ClearMarker 0 | RecallLast | "
              "TeleportToCursor 50.5 3 1 | RecallExplicit 1 2 3 4 5 6 1 0", Joined());
        int32_t s = 5;
        g_cursor = true;
        check("TP.13 the mouse cursor", UE5_SetMouseCursor(1, &s) == 0 && s == 1 && UE5_GetMouseCursor(&s) == 0 && s == 1
              && UE5_SetMouseCursor(0, nullptr) == 0 && UE5_GetMouseCursor(nullptr) == 0);
    }
    {   blk("FEAT - the features' setters");
        Forget();
        g_rc = 4;
        int32_t w = 0, l = 0, r = 0;
        const bool rc = UE5_SetGodMode(2) == 4 && UE5_SetMovementPercent(3, 150) == 4 && UE5_SetGravityDirection(1, 2, 3) == 4
                        && UE5_SetTimeDilation(1, 0.5) == 4 && UE5_ResetTimeDilation(2) == 4 && UE5_SetFly(1) == 4 && UE5_SetFlySpeed(900) == 4
                        && UE5_SetFlyPreset(2) == 4 && UE5_SetFlyNoclip(1) == 4 && UE5_GetGodMode() == 4;
        check("FEAT.01 the arguments arrive and the answers come back", rc && Joined() == "SetGodMode 1 | SetKnobPercent 3 150 | "
              "SetGravityDirection 1 2 3 | SetDilation 1 0.5 | ResetDilation 2 | SetFly 1 | SetFlySpeed 900 | SetFlyPreset 2 | SetFlyNoclip 1", Joined());
        check("FEAT.02 the protection's state", UE5_GetProtectState(&w, &l, &r) == 4 && w == 1 && l == -1 && r == 1
              && UE5_GetProtectState(nullptr, nullptr, nullptr) == 4);
        g_rc = 0;
    }

    // Last of those that read objects: the probe it runs is the real one, and what that decides here stays decided.
    {   blk("REPLACE - apply_rescan puts another array in a decoy's place");
        ArrayFx decoy, real;
        decoy.Blank();
        real.Fill(all, 40, false);
        auto onDecoy = [&](uint32_t before, uint32_t now) {
            FreshSession(); findsAll();
            g_found.GObjects = decoy.Addr();
            UE5_Init();
            g_cachedPreLadderUEVersion = before; g_cachedPreLadderLowConfidence = true;
            g_cachedUEVersion = now; g_cachedIsLowConfidence = false;
            Forget();
        };
        onDecoy(427, 507);
        g_cachedGObjectsExport = "?GUObjectArray";
        g_cachedGEngine = 0; g_gengine = 0x7770;
        Genau::ReplaceResult r = FrierenInit::ReplaceDecoyGObjects(decoy.Addr(), { real.Addr() });
        check("REPLACE.01 the array that reads objects is published", r.outcome == Genau::ReplaceOutcome::Replaced
              && g_cachedGObjects == real.Addr() && UE5_GetObjectByIndex(14) == hero, Genau::ReplaceOutcomeName(r.outcome));
        check("REPLACE.02 ...with nothing left of the decoy's pattern", std::string(g_cachedGObjectsMethod) == "data_heuristic"
              && !g_cachedGObjectsPatternId && !g_cachedGObjectsExport && g_cachedGObjectsAdjustment == 0 && g_cachedGObjectsScanAddr == 0);
        check("REPLACE.03 the version climbs from the one read before the decoy raised it, and its doubt comes back",
              g_cachedUEVersion == 427 && g_cachedIsLowConfidence, num(g_cachedUEVersion));
        check("REPLACE.04 &GEngine is looked for where none was known", g_cachedGEngine == 0x7770 && g_cachedGEngineAobLen == 7);
        onDecoy(505, 505);
        g_cachedGEngine = 0x1110; g_gengine = 0x7770;
        FrierenInit::ReplaceDecoyGObjects(decoy.Addr(), { real.Addr() });
        check("REPLACE.05 ...and a known one stands", g_cachedGEngine == 0x1110 && !Called("gengine"));
        onDecoy(505, 507);
        r = FrierenInit::ReplaceDecoyGObjects(decoy.Addr(), {});
        check("REPLACE.06 none qualifies: everything stays", r.outcome == Genau::ReplaceOutcome::NoneQualified
              && g_cachedGObjects == decoy.Addr() && std::string(g_cachedGObjectsPatternId) == "GOBJ_X" && g_cachedUEVersion == 507
              && !g_cachedIsLowConfidence);
        FreshSession(); findsAll();
        UE5_Init();
        g_cachedPreLadderLowConfidence = true;
        r = FrierenInit::ReplaceDecoyGObjects(gobjects, {});
        check("REPLACE.07 the published one reads objects now: its pattern stands", r.outcome == Genau::ReplaceOutcome::ReinitInPlace
              && g_cachedGObjects == gobjects && std::string(g_cachedGObjectsPatternId) == "GOBJ_X" && g_cachedGObjectsScanAddr == 0x1234
              && g_cachedIsLowConfidence, Genau::ReplaceOutcomeName(r.outcome));
    }

    // ══ what a scan says and what it chooses among ════════════════════════════════════════════════════════════════

    // An apply_rescan's probe is the real one, and leaves what it read of this small world behind.
    auto asBefore = [&] {
        DynOff::bUseFProperty = true;
        DynOff::bTaggedFFieldVariant = false;
        DynOff::UCLASS_INTERFACES.store(0xC0);
        DynOff::bUEnumNamesDetected.store(true);
        main_.Fill(all);
        Aura::InitWithExtendedLayout(gobjects, 24);
        Ubel::ClearNameCache();
    };
    asBefore();

    {   blk("SAID - the scan's own report, and the ways its parts are read");
        FreshSession(); findsAll();
        int scanAt = -1, probeAt = -1;
        std::string scanText;
        g_onScan = [&] { scanAt = ScanProgress::phase; scanText = ScanProgress::GetStatusText(); };
        g_onValidate = [&] { probeAt = ScanProgress::phase; DynOff::bOffsetsProbeRan = true; DynOff::bOffsetsValidated = true; };
        UE5_Init();
        check("SAID.01 the progress is the scan's own words, then the probe's", scanAt == 3 && scanText == "scanning" && probeAt == 6,
              num(scanAt) + " " + scanText + " " + num(probeAt));
        check("SAID.02 ten objects are asked for their names, three are quoted", Logged("Name sanity: 10/10 objects resolved") == 1
              && Logged("Sanity obj[") == 3 && Logged("Sanity obj[0] name='Class'") == 1 && !Logged("No objects resolved names"));
        check("SAID.03 the summary shows the fields' own layout", Logged("  FField: Next=") == 1 && !Logged("  UProperty: Next=")
              && Logged("validated=yes") == 1 && !Logged("Offset validation failed"));
        FreshSession(); findsAll();
        g_validateOk = false;
        g_onValidate = [] { DynOff::bOffsetsProbeRan = true; };
        DynOff::bUseFProperty = false;
        UE5_Init();
        DynOff::bUseFProperty = true;
        check("SAID.04 ...or UProperty's, and that nothing was measured", Logged("  UProperty: Next=") == 1 && !Logged("  FField: Next=")
              && Logged("validated=NO (DEFAULTS) reason=") == 1 && Logged("Offset validation failed") == 1);
        const auto nameless = [&](size_t n) {   // the last ones have names, past the ten that are asked
            std::vector<uintptr_t> v(n, Obj(cActor, "None"));
            for (size_t i = 0; i < n; ++i) Put32(v[i], Grimoire::OFF_UOBJECT_NAME, 0);
            ArrayFx a;
            a.Fill(v, 0, false);
            FreshSession(); findsAll();
            g_found.GObjects = a.Addr();
            UE5_Init();
            return Logged("No objects resolved names");
        };
        check("SAID.05 five objects without a name are a warning, four are too few to tell", nameless(5) == 1 && nameless(4) == 0);
        {
            std::vector<uintptr_t> gaps(6, 0);
            gaps.insert(gaps.end(), all.begin(), all.begin() + 3);
            ArrayFx a;
            a.Fill(gaps);
            FreshSession(); findsAll();
            g_found.GObjects = a.Addr();
            UE5_Init();
            check("SAID.06 an empty slot is not an object without a name", Logged("Name sanity: 3/3 objects resolved") == 1);
        }
        // A licensee's pool whose characters stand behind an extra field: what Genau proved is taken as it is.
        static uint8_t block0[0x20000] = {};
        static uintptr_t pool[0x40] = {};
        pool[2] = reinterpret_cast<uintptr_t>(block0);
        FreshSession(); findsAll();
        g_found.GObjects = 0; g_found.GNames = reinterpret_cast<uintptr_t>(pool);
        g_found.bUE4NameArray = false; g_found.namePayloadGap = 2; g_found.nameChunksOffset = 0x10; g_found.nameKeyTableCtx = 0x1000;
        UE5_Init();
        check("SAID.07 names kept behind a key", Logged("Initialized OBFUSCATED") == 1 && !Serie::IsUE4Mode());
        FreshSession(); findsAll();
        UE5_Init();
        main_.Fill(all);
    }

    {   blk("CHOICE - which array a recovery takes");
        ArrayFx decoy, blank, one, two, first, second;
        decoy.Blank(); blank.Blank();
        const uintptr_t nobody = Obj(cActor, "None");
        Put32(nobody, Grimoire::OFF_UOBJECT_NAME, 0);
        const auto some = [&](int named, int total) {
            std::vector<uintptr_t> v(static_cast<size_t>(total), nobody);
            for (int i = 0; i < named; ++i) v[static_cast<size_t>(i)] = all[static_cast<size_t>(i)];
            return v;
        };
        one.Fill(some(1, 60), 0, false);
        two.Fill(some(2, 30), 0, false);
        first.Fill(all, 5, false);
        second.Fill(all, 5, false);
        const auto recover = [&](uintptr_t still, std::vector<uintptr_t> candidates) {
            FreshSession(); findsAll();
            g_found.GObjects = decoy.Addr();
            g_static = still;
            g_candidates = std::move(candidates);
            UE5_Init();
            return g_cachedGObjects;
        };
        check("CHOICE.01 a static array that reads nothing is passed over for the heap's", recover(blank.Addr(), { first.Addr() }) == first.Addr()
              && std::string(g_cachedGObjectsMethod) == "data_scan_recovery" && !Called("hint cache static_struct_recovery"), g_cachedGObjectsMethod);
        check("CHOICE.02 one name is a coincidence, two are an array", recover(0, { one.Addr() }) == decoy.Addr() && recover(0, { two.Addr() }) == two.Addr());
        check("CHOICE.03 of two alike, the first", recover(0, { first.Addr(), second.Addr() }) == first.Addr());
        check("CHOICE.04 a count alone does not win", recover(0, { one.Addr(), two.Addr(), blank.Addr() }) == two.Addr());
        const uint32_t run = g_initRun;
        FrierenInit::BeginApply();
        FrierenInit::EndApply();
        check("CHOICE.05 an apply is a run of its own", g_initRun == run + 1);
        // The decoy's place taken by apply_rescan: the version climbs again, and what found &GEngine is published with it.
        FreshSession(); findsAll();
        g_found.GObjects = decoy.Addr();
        UE5_Init();
        g_cachedPreLadderUEVersion = 505; g_cachedPreLadderLowConfidence = false; g_cachedGEngine = 0; g_gengine = 0x7770;
        const std::vector<uintptr_t> linked = { cObject, cActor, cHero, cWorld, cPc, cDcc };
        for (uintptr_t c : linked) { Put16(c, DynOff::USTRUCT_PROPSSIZE + 4, 8); Put16(c, DynOff::USTRUCT_PROPSSIZE + 6, 1); }
        Forget();
        const Genau::ReplaceResult r = FrierenInit::ReplaceDecoyGObjects(decoy.Addr(), { first.Addr() });
        for (uintptr_t c : linked) { Put16(c, DynOff::USTRUCT_PROPSSIZE + 4, 0); Put16(c, DynOff::USTRUCT_PROPSSIZE + 6, 0); }
        const auto same = [](const char* a, const char* b) { return a && std::string(a) == b; };
        check("CHOICE.06 a replacement climbs the versions again: 5.6 by its structs", r.outcome == Genau::ReplaceOutcome::Replaced
              && g_cachedUEVersion == 506 && !g_cachedIsLowConfidence && Logged("apply_rescan: structural marker (UStruct::StructStateFlags") == 1,
              num(g_cachedUEVersion));
        check("CHOICE.07 ...and says what it is now", Logged("apply_rescan: GObjects=0x") == 1 && Logged("(data_heuristic)") == 1);
        check("CHOICE.08 every fact of &GEngine comes with it", same(g_cachedGEngineMethod, "aob") && same(g_cachedGEnginePatternId, "GENG_X")
              && g_cachedGEngineScanAddr == 0x77 && same(g_cachedGEngineAob, "48 8D") && g_cachedGEngineAobPos == 3
              && same(g_cachedGEngineExport, "?GEngine"));
        g_cachedGEngine = 0; g_gengine = 0;
        Forget();
        FrierenInit::ReplaceDecoyGObjects(decoy.Addr(), {});
        check("CHOICE.09 nothing replaced, nothing reported", !Logged("apply_rescan: GObjects=0x") && !Logged("Applied GEngine"));
        asBefore();
        FreshSession(); findsAll();
        UE5_Init();
        main_.Fill(all);
    }

    {   blk("RUNGS - each proof of a later version, alone");
        const auto climb = [&](uint32_t from, bool user = false) {
            Forget();
            DynOff::bOffsetsProbeRan = true;
            return FrierenInit::CorrectVersionStructurally(from, user, "TEST");
        };
        Ubel::ClearNameCache();
        Aura::InitWithExtendedLayout(gobjects, 24);
        check("RUNGS.01 (control) nothing in this world is later than 5.0", climb(500).version == 500);
        check("RUNGS.02 ...and what was looked at is said", Logged("EnumPackage probe -- 0 enum(s) sampled") == 1
              && Logged("StructStateFlags probe -- 0 struct(s) sampled") == 1);
        DynOff::bUseFProperty = false;
        const DynOff::StructuralVersion low = climb(505, true);
        check("RUNGS.03 UProperty over the user's own version: 4.24, said as an override that lost", low.version == 424 && low.loweredToUE4
              && !low.overrideRaised && Logged("User override = 505 but UProperty mode") == 1 && !Logged("overruled"));
        climb(505);
        check("RUNGS.04 ...and over a detection, as a detection", Logged("UProperty mode detected (no FProperty) but version=505") == 1
              && !Logged("User override"));
        DynOff::bUseFProperty = true;
        // An item whose object stands behind its flags.
        std::vector<uint8_t> moved(Grimoire::OBJECTS_PER_CHUNK * 24);
        const uint64_t flagsAndRefs = 0x4000000000000001ull, serials = 0x0000000700000003ull;
        for (size_t i = 0; i < all.size(); ++i) {
            memcpy(moved.data() + i * 24, &flagsAndRefs, 8);
            memcpy(moved.data() + i * 24 + 8, &all[i], 8);
            memcpy(moved.data() + i * 24 + 16, &serials, 8);
        }
        ArrayFx later;
        const uintptr_t items = reinterpret_cast<uintptr_t>(moved.data());
        const int32_t n = static_cast<int32_t>(all.size());
        later.table[0] = items;
        memcpy(later.header + 0x24, &n, 4);
        Aura::InitRecoveredStaticArray(later.Addr(), 24, 8, false, false);
        check("RUNGS.05 the object behind its flags: 5.7", UE5_GetObjectByIndex(14) == hero && climb(500).version == 507
              && Logged("Object@+0x08, 24B") == 1, num(climb(500).version));
        Aura::InitWithExtendedLayout(gobjects, 24);
        const int nameAt = DynOff::FFIELDCLASS_NAME;
        DynOff::FFIELDCLASS_NAME = 8;
        const unsigned v58 = climb(500).version;
        DynOff::FFIELDCLASS_NAME = nameAt;
        check("RUNGS.06 a field class with a virtual destructor: 5.8", v58 == 508 && Logged("raising floor to 508") == 1, num(v58));
        const uintptr_t cCmc = Class("CharacterMovementComponent", cObject, Props({ { "StructProperty", "GravityDirection", 0x60, 24 } }), 0x80, pkgEngine);
        std::vector<uintptr_t> with = all;
        with.push_back(cCmc);
        main_.Fill(with);
        Aura::InitWithExtendedLayout(gobjects, 24);
        climb(500);
        check("RUNGS.07 which of the movement component's marks was seen", Logged("property=yes, SetGravityDirection function=no) -- raising version 500 -> 503") == 1);
        // Enums: the package's name behind Names, at 5.5's place on six and at 5.1's on one.
        const uintptr_t metaEnum = Obj(g_metaClass, "Enum");
        with = all;
        with.push_back(metaEnum);
        const int32_t engineName = FName("/Script/Engine"), oneName = 1;
        for (int i = 0; i < 7; ++i) {
            const uintptr_t e = Obj(metaEnum, "EKind", pkgEngine);
            memcpy(B(e) + DynOff::UENUM_NAMES + 8, &oneName, 4);
            memcpy(B(e) + DynOff::UENUM_NAMES + (i < 6 ? 0x14 : 0x20), &engineName, 4);
            with.push_back(e);
        }
        main_.Fill(with);
        Aura::InitWithExtendedLayout(gobjects, 24);
        const unsigned v55 = climb(500).version;
        check("RUNGS.08 the enums' package ahead of their display names: 5.5", v55 == 505 && Logged("7 enum(s) sampled; the package name at Names+0x14 (UE5.5+) on 6, at Names+0x20 (UE5.1-5.4) on 1") == 1
              && Logged("on 6 of 7 sampled enums") == 1, num(v55));
        DynOff::bEnumNamesNewContainer = true;
        climb(500);
        DynOff::bEnumNamesNewContainer = false;
        check("RUNGS.09 not asked where names are kept in 5.7's container", Logged("probe skipped -- UEnum::Names is the UE5.7+ FNameData") == 1);
        const bool wasFailed = DynOff::bUEnumNamesFailed;
        DynOff::bUEnumNamesFailed = true;
        const unsigned vBlind = climb(500).version;
        DynOff::bUEnumNamesFailed = wasFailed;
        check("RUNGS.10 ...nor where they were never found", vBlind == 500 && Logged("probe skipped -- UEnum::Names not located") == 1, num(vBlind));
        // Structs: the state beside the alignment, on classes.
        const std::vector<uintptr_t> linked = { cObject, cActor, cHero, cWorld, cPc, cDcc };
        for (uintptr_t c : linked) { Put16(c, DynOff::USTRUCT_PROPSSIZE + 4, 8); Put16(c, DynOff::USTRUCT_PROPSSIZE + 6, 1); }
        main_.Fill(all);
        Aura::InitWithExtendedLayout(gobjects, 24);
        const unsigned v56 = climb(500, true).version;
        check("RUNGS.11 structs that say their data is there: 5.6, over the user's own 5.0", v56 == 506
              && Logged("StructStateFlags probe -- 6 struct(s) sampled; PropertyDataAvailable at PropertiesSize+6 (UE5.6+) on 6") == 1
              && Logged("User override = 500 overruled") == 1, num(v56));
        climb(500);
        check("RUNGS.12 a detection raised is not an override overruled", !Logged("overruled"));
        for (uintptr_t c : linked) { Put16(c, DynOff::USTRUCT_PROPSSIZE + 4, 0); Put16(c, DynOff::USTRUCT_PROPSSIZE + 6, 0); }
        Ubel::ClearNameCache();
    }

    {   blk("PASSES - the three searches for the slot, in their order");
        const auto found = [&](std::initializer_list<uintptr_t> tables) {
            FreshPe();
            g_cachedUEVersion = 505;
            std::vector<uintptr_t> v(tables);
            vtables(v.front(), v.back());
            RunPeDetection(true);
            return UE5_GetProcessEventOffset();
        };
        const std::vector<uint8_t> narrowNative = { 0xF6, 0x82, 0xB1, 0, 0, 0, 0x04 }, narrowOut = { 0xF6, 0x82, 0xB2, 0, 0, 0, 0x40 };
        const std::vector<uint8_t> wideNative = { 0xF7, 0x82, 0x00, 0x01, 0, 0, 0x00, 0x04, 0x00, 0x00 };
        const std::vector<uint8_t> wideOut = { 0xF7, 0x82, 0x00, 0x01, 0, 0, 0x00, 0x00, 0x40, 0x00 };
        const uintptr_t narrowFn = Code(narrowNative, narrowOut), wideFn = Code(wideNative, wideOut);
        const uintptr_t onlyOut = Code({ 0x90 }, kOutTest), sibThenPlain = Code(kNativeSib, kOutTest), plainThenSib = Code(kNativeTest, kOutSib);
        const auto unreadable = reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr, 0x3000, MEM_RESERVE, PAGE_NOACCESS));
        check("PASSES.01 dword tests before byte tests, wherever each stands", found({ VTable({ { 0x110, narrowFn }, { 0x2A0, g_peFn } }) }) == 0x2A0
              && !Logged("byte tests"));
        check("PASSES.02 byte tests alone", found({ VTable({ { 0x110, narrowFn } }) }) == 0x110 && Logged("byte tests): match at vtable+0x110") == 1
              && Logged("(FunctionFlags +0xB0)") == 1 && !s_peOffsetFromVersionTable);
        check("PASSES.03 flags past the first page of them: only when nothing else is there", found({ VTable({ { 0x110, wideFn }, { 0x2A0, narrowFn } }) }) == 0x2A0);
        check("PASSES.04 ...and then they are taken", found({ VTable({ { 0x110, wideFn } }) }) == 0x110 && Logged("past +0xFF): match") == 1
              && Logged("(FunctionFlags +0x100)") == 1 && !s_peOffsetFromVersionTable);
        for (const uintptr_t fn : { g_peFn, narrowFn, wideFn }) {
            check("PASSES.05 the first and the last slot of the window count", found({ VTable({ { 0x100, fn } }) }) == 0x100 && found({ VTable({ { 0x300, fn } }) }) == 0x300);
            check("PASSES.06 ...and the ones beside it do not", found({ VTable({ { 0xF8, fn }, { 0x308, fn } }) }) == 0x278 && s_peOffsetFromVersionTable);
            check("PASSES.07 an empty slot and one nobody can read are passed over", found({ VTable({ { 0x100, 0 }, { 0x108, unreadable }, { 0x1F0, fn } }) }) == 0x1F0);
        }
        check("PASSES.08 one test without the other is not ProcessEvent", found({ VTable({ { 0x110, onlyOut }, { 0x118, g_actorFn }, { 0x1F0, g_peFn } }) }) == 0x1F0);
        check("PASSES.09 the two tests may name different registers", found({ VTable({ { 0x110, sibThenPlain } }) }) == 0x110
              && found({ VTable({ { 0x118, plainThenSib } }) }) == 0x118);
        found({ VTable({}), VTable({ { 0x1F0, g_peFn } }) });
        check("PASSES.10 which table named it is said, when it was not the first", UE5_GetProcessEventOffset() == 0x1F0 && Logged("candidate vtable #1") == 1);
        found({ VTable({ { 0x1F0, g_peFn } }) });
        check("PASSES.11 ...and not when it was", Logged("pattern matched on candidate") == 0 && Logged("via the pattern scan") == 1);
        found({ VTable({}) });
        check("PASSES.12 a guess is called one, with the slots around it", Logged("version TABLE (a guess") == 1 && Logged("  vtable+0x") == 5
              && Logged("  <-- primary") == 1);
        if (unreadable) VirtualFree(reinterpret_cast<void*>(unreadable), 0, MEM_RELEASE);
    }

    {   blk("AGAIN - what is said, and spent, when nothing is wrong");
        FreshPe();
        vtables(vtBase, vtBase);
        RunPeDetection(true);
        g_fires = 0;
        TryInstallGameThreadHook();
        check("AGAIN.01 a first install is no recovery", g_hookActive && !Logged("RECOVERED") && s_hookAttempts == 1);
        g_hookActive = false; g_installOk = false;
        s_lastHookAttemptMs = 0;
        TryInstallGameThreadHook();
        check("AGAIN.02 the second automatic attempt is called the second", Logged(Stark::DescribeHookAttempt(false, 2, kMaxHookAttempts).c_str()) == 1);
        g_installOk = true;
        FreshPe();
        RunPeDetection(true);
        g_fires = 0;
        TryInstallGameThreadHook();
        Sleep(300);
        g_fires = 3;
        check("AGAIN.03 validated with nothing behind it: trust was never lost", waitFor([] { return Logged("validation OK") >= 1; }, 4000)
              && !Logged("TRUSTED again"));
        FreshPe();
        RunPeDetection(true);
        g_fires = 0;
        s_peValidationFailures = 1;
        TryInstallGameThreadHook();
        Sleep(200);
        g_fires = 4;
        check("AGAIN.04 a failure before it is forgotten, and said", waitFor([] { return Logged("TRUSTED again") == 1; }, 4000) && s_peValidationFailures == 0);
        FreshPe();
        s_processEventOffset = Stark::kPeOffsetFailed;
        check("AGAIN.05 where the slot is unknown for good no call tries to hook it", UE5_CallProcessEventEx(hero, fnJump, 0, 0) == -3
              && s_hookAttempts == 0 && !Logged("cannot resolve ProcessEvent"));
        check("AGAIN.06 a call long after the first is no race", !Logged("concurrent first-invoke"));
        // The array lost its objects between the search and the hook.
        FreshPe();
        s_processEventOffset = 0x268;
        ArrayFx none;
        none.Blank();
        Aura::Init(none.Addr());
        TryInstallGameThreadHook();
        check("AGAIN.07 nothing to read the function from: said, and nothing hooked", Logged("cannot resolve ProcessEvent") == 1 && !Called("install"));
        std::vector<uintptr_t> hollow = { 0, 0, Blob(), hero };
        main_.Fill(hollow, 0, false);
        Aura::InitWithExtendedLayout(gobjects, 24);
        check("AGAIN.08 an object without a vtable names no function", ResolveProcessEventAddr() == 0);
        main_.Fill(all);
        Aura::InitWithExtendedLayout(gobjects, 24);
        FreshPe();
    }

    {   blk("BOOL - where a bool keeps its bit");
        const auto at = [&](int off, uint8_t size, uint8_t mask) {
            const uintptr_t f = Blob();
            const uint8_t b[4] = { size, 0, 1, mask };
            memcpy(B(f) + off, b, 4);
            return UE5_GetFieldBoolMask(f);
        };
        const int base = DynOff::FBOOLPROP_FIELDSIZE;
        check("BOOL.01 at its place, or four or eight bytes beside it", at(base, 1, 0x10) == 0x10 && at(base - 4, 1, 0x20) == 0x20 && at(base + 4, 1, 0x40) == 0x40
              && at(base + 8, 1, 0x80) == 0x80 && at(base - 8, 1, 2) == 2);
        check("BOOL.02 not two bits, not none, not a field of two bytes", at(base, 1, 6) == 0 && at(base, 1, 0) == 0 && at(base, 2, 4) == 0);
        DynOff::bUseFProperty = false;
        const int32_t old = at(DynOff::UBOOLPROP_FIELDSIZE, 1, 8);
        DynOff::bUseFProperty = true;
        check("BOOL.03 UProperty's own place", old == 8, num(old));
    }

    {   blk("HOST - a start on its own thread, and in Cheat Engine on the caller's");
        const auto stop = [&] { UE5_Shutdown(); Tot::ResetShutdown(); };
        FreshSession(); findsAll();
        std::atomic<bool> go{ false }, slow{ false };
        std::atomic<DWORD> scanner{ 0 };
        g_onScan = [&] { scanner = GetCurrentThreadId(); slow = !waitFor([&] { return go.load(); }, 3000); };
        const bool answered = UE5_AutoStart();
        go = true;
        check("HOST.01 the caller does not wait for the scan", answered && waitFor([&] { return state() == Mimic::INIT_READY; }, 5000)
              && !slow && scanner != GetCurrentThreadId());
        stop();
        g_hostExe = L"C:\\Tools\\cheatengine-x86_64-SSE4-AVX2.exe";
        FreshSession(); findsAll();
        g_onScan = [&] { scanner = GetCurrentThreadId(); };
        check("HOST.02 in Cheat Engine it does, and no thread is left in it", UE5_AutoStart() && scanner == GetCurrentThreadId()
              && state() == Mimic::INIT_READY && Logged("host is Cheat Engine") == 1);
        g_hostExe = nullptr;
        stop();
        g_noThread = true;
        FreshSession(); findsAll();
        g_onScan = [&] { scanner = GetCurrentThreadId(); };
        check("HOST.03 no thread to be had: here rather than not at all", UE5_AutoStart() && scanner == GetCurrentThreadId()
              && state() == Mimic::INIT_READY && Logged("CreateThread failed") == 1);
        g_noThread = false;
        stop();
        // Neither a start nor the pipe's probe keeps a handle.
        FreshSession(); findsAll();
        UE5_AutoStartBlocking();
        DWORD before = 0, after = 0;
        GetProcessHandleCount(GetCurrentProcess(), &before);
        for (int i = 0; i < 30; ++i) {
            UE5_AutoStart();
            waitFor([&] { return Logged("initState=") >= static_cast<size_t>(i + 2); }, 5000);
        }
        Sleep(50);
        GetProcessHandleCount(GetCurrentProcess(), &after);
        check("HOST.04 thirty starts leave no handle behind", after < before + 20, num(before) + " " + num(after));
        stop();
        FreshSession(); findsAll(); UE5_Init(); FreshPe();
    }

    {   blk("FWD - every export of a copy that handed over");
        double* dp = reinterpret_cast<double*>(0x1000);
        char* cp = reinterpret_cast<char*>(0x2000);
        int32_t* ip = reinterpret_cast<int32_t*>(0x3000);
        const char* name = "x";
        const uintptr_t a1 = 0x4000, a2 = 0x5000, a3 = 0x6000;
        FORWARDED(UE5_Init);
        FORWARDED(UE5_GetVersion);
        FORWARDED(UE5_GetOffsetsVerdict, cp, 5);
        FORWARDED(UE5_GetGObjectsAddr);
        FORWARDED(UE5_GetGNamesAddr);
        FORWARDED(UE5_GetObjectCount);
        FORWARDED(UE5_GetObjectByIndex, 12);
        FORWARDED(UE5_GetObjectName, a1, cp, 5);
        FORWARDED(UE5_GetObjectFullName, a1, cp, 5);
        FORWARDED(UE5_GetObjectClass, a1);
        FORWARDED(UE5_GetObjectOuter, a1);
        FORWARDED(UE5_FindObject, name);
        FORWARDED(UE5_FindClass, name);
        FORWARDED(UE5_WalkClassBegin, a1);
        FORWARDED(UE5_WalkClassGetField, 3, reinterpret_cast<uintptr_t*>(a1), cp, 5, cp + 9, 6, ip, ip + 1);
        FORWARDED(UE5_WalkClassEnd);
        FORWARDED(UE5_ResolveFName, 77ull, cp, 5);
        FORWARDED(UE5_AutoStart);
        FORWARDED(UE5_GetFieldBoolMask, a1);
        FORWARDED(UE5_GetFieldArrayDim, a1);
        FORWARDED(UE5_GetFieldStructClass, a1);
        FORWARDED(UE5_GetFieldPropertyClass, a1);
        FORWARDED(UE5_GetClassPropsSize, a1);
        FORWARDED(UE5_FindInstanceOfClass, name);
        FORWARDED(UE5_FindFunctionByName, a1, name);
        FORWARDED(UE5_GetDebugCameraState);
        FORWARDED(UE5_SetDebugCamera, 1);
        FORWARDED(UE5_TeleportGetPose, dp, cp, 5);
        FORWARDED(UE5_TeleportSaveMarker, 2);
        FORWARDED(UE5_TeleportRecallMarker, 2, 1);
        FORWARDED(UE5_TeleportToCursor, 1.5, 3, 1);
        FORWARDED(UE5_TeleportGetMarker, 2, dp, cp, 5);
        FORWARDED(UE5_TeleportClearMarker, 2);
        FORWARDED(UE5_TeleportRecallLast);
        FORWARDED(UE5_TeleportGetLast, dp, cp, 5);
        FORWARDED(UE5_TeleportGetPoseEx, dp, cp, 5, ip);
        FORWARDED(UE5_TeleportGetMarkerEx, 2, dp, cp, 5, ip);
        FORWARDED(UE5_TeleportGetLastEx, dp, cp, 5, ip);
        FORWARDED(UE5_TeleportGetPov, dp);
        FORWARDED(UE5_TeleportRelative, 1.5, 1, dp);
        FORWARDED(UE5_TeleportRecallExplicit, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 1);
        FORWARDED(UE5_SetMouseCursor, 1, ip);
        FORWARDED(UE5_GetMouseCursor, ip);
        FORWARDED(UE5_SetGodMode, 1);
        FORWARDED(UE5_GetGodMode);
        FORWARDED(UE5_GetProtectState, ip, ip + 1, ip + 2);
        FORWARDED(UE5_SetMovementPercent, 2, 1.5);
        FORWARDED(UE5_SetGravityDirection, 1.0, 2.0, 3.0);
        FORWARDED(UE5_SetTimeDilation, 2, 1.5);
        FORWARDED(UE5_ResetTimeDilation, 2);
        FORWARDED(UE5_SetFly, 1);
        FORWARDED(UE5_SetFlySpeed, 1.5);
        FORWARDED(UE5_SetFlyPreset, 2);
        FORWARDED(UE5_SetFlyNoclip, 1);
        FORWARDED(UE5_CallProcessEvent, a1, a2, a3);
        FORWARDED(UE5_CallProcessEventDirect, a1, a2, a3);
        FORWARDED(UE5_EnsureGameThreadHook);
        FORWARDED(UE5_GetProcessEventOffset);
        FORWARDED(UE5_GetMailboxAddr);
        FORWARDED(UE5_StartPipeServer);
        FORWARDED(UE5_IsPipeConnected);
        FORWARDED(UE5_SetObjectDecryption, reinterpret_cast<uintptr_t (*)(uintptr_t)>(a1));
    }

    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
