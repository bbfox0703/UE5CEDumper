// laufen_movement_test.cpp
// UE5CEDumper — Movement Tuning (Laufen.cpp) over a fake world.
//
// WHY A TEST EXECUTABLE OF ITS OWN
//   Laufen.cpp keeps file-local copies of the pawn chain (DerefWorld, ResolveLocalPC, HopThroughDebugCamera,
//   ResolvePawn) that Solitar.cpp keeps too, so it cannot join dll_core_test's single translation unit. It is compiled
//   here as its own unit and linked against ue5_testcore, the same core files built as a library.
//
// WHAT IS FAKED
//   * The world: GWorld -> OwningGameInstance -> LocalPlayers[0] -> PlayerController -> Pawn -> CharacterMovement,
//     built from reflection data in this process. The knobs are declared on the engine's movement component and the
//     component is a game's subclass, as in a game.
//   * The object array the controller fallback walks, with a class-default controller ahead of the live one.
//   * The game: the test thread writes a held field back to another value, as a sprint or an ability would.
//   * Laufen makes no invoke and uses no game thread, so nothing of Stark's is called.

#include <windows.h>
#include <tlhelp32.h>   // the worker thread's lifetime, read from the process's thread list
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>   // getenv_s: the AddressSanitizer build's negative control
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "Aura.h"
#include "Grimoire.h"
#include "Laufen.h"
#include "Serie.h"
#include "Tot.h"
#include "Ubel.h"

// ── the externals ue5_testcore and Hemmung.cpp leave to the test ────────────────────────────────────────────────

static std::mutex g_logMu;
static std::vector<std::string> g_warns;
static void Record(const char* fmt, va_list ap) {
    char buf[1024];
    vsnprintf(buf, sizeof buf, fmt, ap);
    std::lock_guard<std::mutex> lk(g_logMu);
    g_warns.emplace_back(buf);
}
namespace Sein {
void Info(const char*, const char*, ...) {}
void Error(const char*, const char*, ...) {}
void Warn(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Record(fmt, ap); va_end(ap); }
void Debug(const char*, const char*, ...) {}
void Summary(const char*, ...) {}
}  // namespace Sein

namespace Stark {
void SetInvokeTimeoutMs(int32_t) {}
bool IsGameThreadResponsive(int32_t) { return true; }
}  // namespace Stark

uint32_t g_cachedUEVersion = 0;
uintptr_t g_cachedGWorld = 0;
std::atomic<bool> g_initInProgress{false};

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
        Sleep(5);
    }
    return cond();
}
// Two whole re-assert periods and a slice: a tick that was going to write has written by then.
static void settle() { Sleep(2 * Grimoire::MOVE_REASSERT_MS + 3 * Grimoire::WORKER_SLEEP_SLICE_MS); }

// This process's thread ids. A worker is the thread a Set adds; whether it ended is asked of that thread itself.
static std::vector<DWORD> threadIds() {
    std::vector<DWORD> ids;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return ids;
    THREADENTRY32 te{};
    te.dwSize = sizeof te;
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te))
        if (te.th32OwnerProcessID == GetCurrentProcessId()) ids.push_back(te.th32ThreadID);
    CloseHandle(snap);
    return ids;
}
static std::vector<DWORD> newThreads(const std::vector<DWORD>& before) {
    std::vector<DWORD> out;
    for (DWORD id : threadIds())
        if (std::find(before.begin(), before.end(), id) == before.end()) out.push_back(id);
    return out;
}
// True when every thread in ids has ended (a thread that cannot be opened is gone).
static bool threadsEnded(const std::vector<DWORD>& ids) {
    for (DWORD id : ids) {
        HANDLE h = OpenThread(SYNCHRONIZE, FALSE, id);
        if (!h) continue;
        const DWORD w = WaitForSingleObject(h, 0);
        CloseHandle(h);
        if (w != WAIT_OBJECT_0) return false;
    }
    return true;
}

static size_t warnCount() { std::lock_guard<std::mutex> lk(g_logMu); return g_warns.size(); }
static size_t warnsSince(size_t from, const char* needle) {
    std::lock_guard<std::mutex> lk(g_logMu);
    size_t n = 0;
    for (size_t i = from; i < g_warns.size(); ++i)
        if (g_warns[i].find(needle) != std::string::npos) ++n;
    return n;
}

// ── the fixture: names ──────────────────────────────────────────────────────────────────────────────────────────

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

// ── the fixture: memory ─────────────────────────────────────────────────────────────────────────────────────────

static std::vector<std::unique_ptr<uint8_t[]>> g_arena;
static uintptr_t Blob(size_t n = 0x100) {
    g_arena.emplace_back(new uint8_t[n]());
    return reinterpret_cast<uintptr_t>(g_arena.back().get());
}
static uint8_t* B(uintptr_t a) { return reinterpret_cast<uint8_t*>(a); }
static void PutP(uintptr_t at, int off, uintptr_t v) { memcpy(B(at) + off, &v, sizeof v); }
static void Put32(uintptr_t at, int off, int32_t v) { memcpy(B(at) + off, &v, sizeof v); }
static void PutF(uintptr_t at, int off, float v) { memcpy(B(at) + off, &v, sizeof v); }
static void PutD(uintptr_t at, int off, double v) { memcpy(B(at) + off, &v, sizeof v); }
static float GetF(uintptr_t at, int off) { float v = 0; memcpy(&v, B(at) + off, sizeof v); return v; }
static double GetD(uintptr_t at, int off) { double v = 0; memcpy(&v, B(at) + off, sizeof v); return v; }
static uint32_t Get32(uintptr_t at, int off) { uint32_t v = 0; memcpy(&v, B(at) + off, sizeof v); return v; }

// FProperty chain (UE 4.25+): one FFieldClass per type name, then the properties.
static std::map<std::string, uintptr_t> g_fieldClass;
static uintptr_t FieldClass(const char* type) {
    auto it = g_fieldClass.find(type);
    if (it != g_fieldClass.end()) return it->second;
    const uintptr_t fc = Blob(0x40);
    Put32(fc, DynOff::FFIELDCLASS_NAME, FName(type));
    g_fieldClass.emplace(type, fc);
    return fc;
}
struct Prop { const char* type; const char* name; int32_t off; int32_t size; };
static uintptr_t Props(std::initializer_list<Prop> list) {
    uintptr_t first = 0, prev = 0;
    for (const Prop& p : list) {
        const uintptr_t f = Blob();
        PutP(f, DynOff::FFIELD_CLASS, FieldClass(p.type));
        Put32(f, DynOff::FFIELD_NAME, FName(p.name));
        Put32(f, DynOff::FPROPERTY_OFFSET, p.off);
        Put32(f, DynOff::FPROPERTY_ELEMSIZE, p.size);
        Put32(f, DynOff::FPROPERTY_ELEMSIZE - 4, 1);   // ArrayDim
        if (prev) PutP(prev, DynOff::FFIELD_NEXT, f); else first = f;
        prev = f;
    }
    return first;
}
static uintptr_t Class(const char* name, uintptr_t super, uintptr_t props, int32_t size) {
    const uintptr_t c = Blob();
    Put32(c, Grimoire::OFF_UOBJECT_NAME, FName(name));
    PutP(c, DynOff::USTRUCT_SUPER, super);
    PutP(c, DynOff::USTRUCT_CHILDPROPS, props);
    Put32(c, DynOff::USTRUCT_PROPSSIZE, size);
    return c;
}
static void InitObj(uintptr_t o, uintptr_t cls, const char* name, uint32_t flags = 0) {
    PutP(o, Grimoire::OFF_UOBJECT_CLASS, cls);
    Put32(o, Grimoire::OFF_UOBJECT_NAME, FName(name));
    Put32(o, Grimoire::OFF_UOBJECT_FLAGS, static_cast<int32_t>(flags));
}
static uintptr_t Obj(uintptr_t cls, const char* name, uint32_t flags = 0) {
    const uintptr_t o = Blob();
    InitObj(o, cls, name, flags);
    return o;
}

// ── the fixture: the object array (the UE5 chunked FUObjectArray, one chunk) ────────────────────────────────────

constexpr int kItemSize = 24;
constexpr int kItemIndexAt = 12;
constexpr int kGObjObjects = 0x10, kGObjMaxElements = 0x20, kGObjNumElements = 0x24, kGObjMaxChunks = 0x28,
              kGObjNumChunks = 0x2C, kGObjBytes = 0x40;
static uint8_t g_poolItems[Grimoire::OBJECTS_PER_CHUNK * kItemSize];
static uintptr_t g_poolChunkTable[1];
alignas(16) static uint8_t g_poolHeader[kGObjBytes];

static void Pool(const std::vector<uintptr_t>& objs) {
    memset(g_poolItems, 0, sizeof g_poolItems);
    for (int32_t i = 0; i < static_cast<int32_t>(objs.size()); ++i) {
        uint8_t* item = g_poolItems + static_cast<size_t>(i) * kItemSize;
        memcpy(item, &objs[i], sizeof objs[i]);
        memcpy(item + kItemIndexAt, &i, sizeof i);
        if (objs[i]) Put32(objs[i], Grimoire::OFF_UOBJECT_INDEX, i);
    }
    g_poolChunkTable[0] = reinterpret_cast<uintptr_t>(g_poolItems);
    const uintptr_t table = reinterpret_cast<uintptr_t>(g_poolChunkTable);
    const int32_t count = static_cast<int32_t>(objs.size()), chunks = 1;
    memcpy(g_poolHeader + kGObjObjects, &table, sizeof table);
    memcpy(g_poolHeader + kGObjMaxElements, &count, sizeof count);
    memcpy(g_poolHeader + kGObjNumElements, &count, sizeof count);
    memcpy(g_poolHeader + kGObjMaxChunks, &chunks, sizeof chunks);
    memcpy(g_poolHeader + kGObjNumChunks, &chunks, sizeof chunks);
    Aura::InitWithExtendedLayout(reinterpret_cast<uintptr_t>(g_poolHeader), kItemSize);
}

// Field offsets. Each knob sits between neighbours and a sentinel, so a write of the wrong width or place shows.
constexpr int kOgi = 0x30;                                // World
constexpr int kLocalPlayers = 0x30;                       // GameInstance
constexpr int kPcPtr = 0x30;                              // LocalPlayer
constexpr int kPawnPtr = 0x30, kAckPawn = 0x38, kPlayer = 0x40, kOrigPc = 0x48;   // controllers
constexpr int kCmcPtr = 0x30;                             // Character
constexpr int kCrouched = 0x30, kWalk = 0x34, kGrav = 0x38, kJump = 0x3C, kAfterKnobs = 0x40;   // the component
constexpr int kGravDir = 0x48, kAfterDir = 0x54;          // FVector of floats
constexpr int kWalkD = 0x30, kGravDirD = 0x48, kAfterDirD = 0x60;   // the LWC component: a double knob, a double vector

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("laufen_movement_test — Movement Tuning over a fake world\n");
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

    // ── names and reflection ────────────────────────────────────────────────────────────────────────────────────
    g_nameChunks[0] = reinterpret_cast<uintptr_t>(g_nameChunk);
    Serie::InitUE4(reinterpret_cast<uintptr_t>(g_nameChunks), 0x10);
    DynOff::bUseFProperty = true;

    const uintptr_t cWorld = Class("World", 0, Props({ { "ObjectProperty", "OwningGameInstance", kOgi, 8 } }), 0x38);
    const uintptr_t cGi = Class("GameInstance", 0, Props({ { "ArrayProperty", "LocalPlayers", kLocalPlayers, 16 } }), 0x40);
    const uintptr_t cLp = Class("LocalPlayer", 0, Props({ { "ObjectProperty", "PlayerController", kPcPtr, 8 } }), 0x38);
    const uintptr_t cPc = Class("PlayerController", 0, Props({ { "ObjectProperty", "Pawn", kPawnPtr, 8 },
                                                               { "ObjectProperty", "AcknowledgedPawn", kAckPawn, 8 },
                                                               { "ObjectProperty", "Player", kPlayer, 8 } }), 0x48);
    const uintptr_t cDccBase = Class("DebugCameraController", cPc,
                                     Props({ { "ObjectProperty", "OriginalControllerRef", kOrigPc, 8 } }), 0x50);
    const uintptr_t cDcc = Class("BP_FreeCam_C", cDccBase, 0, 0x50);   // a game's debug camera, named without the word
    const uintptr_t cPcWithRef = Class("BP_PossessHelper_C", cPc,
                                       Props({ { "ObjectProperty", "OriginalControllerRef", kOrigPc, 8 } }), 0x50);

    const uintptr_t cPawn = Class("Pawn", 0, 0, 0x30);
    const uintptr_t cChar = Class("Character", cPawn, Props({ { "ObjectProperty", "CharacterMovement", kCmcPtr, 8 } }), 0x38);
    const uintptr_t cHero = Class("BP_Hero_C", cChar, 0, 0x40);
    const uintptr_t cVehicle = Class("WheeledVehiclePawn", cPawn, 0, 0x40);   // no CharacterMovement at all

    // MaxWalkSpeedCrouched comes first: the exact name must win over a field that merely contains WalkSpeed.
    const uintptr_t cCmcBase = Class("CharacterMovementComponent", 0,
                                     Props({ { "FloatProperty", "MaxWalkSpeedCrouched", kCrouched, 4 },
                                             { "FloatProperty", "MaxWalkSpeed", kWalk, 4 },
                                             { "FloatProperty", "GravityScale", kGrav, 4 },
                                             { "FloatProperty", "JumpZVelocity", kJump, 4 },
                                             { "StructProperty", "GravityDirection", kGravDir, 12 } }), 0x58);
    const uintptr_t cCmc = Class("BP_HeroMovement_C", cCmcBase, 0, 0x60);   // a game's subclass
    // Before 5.3: the knobs and no GravityDirection.
    const uintptr_t cCmcPre53 = Class("CharacterMovementComponentPre53", 0,
                                      Props({ { "FloatProperty", "MaxWalkSpeed", kWalk, 4 },
                                              { "FloatProperty", "GravityScale", kGrav, 4 },
                                              { "FloatProperty", "JumpZVelocity", kJump, 4 } }), 0x48);
    // A GravityDirection that is no vector of a width a vector has.
    const uintptr_t cCmcOddDir = Class("OddDirMovementComponent", 0,
                                       Props({ { "StructProperty", "GravityDirection", kGravDir, 16 } }), 0x58);
    const uintptr_t cCmcPtrDir = Class("PtrDirMovementComponent", 0,
                                       Props({ { "ObjectProperty", "GravityDirection", kGravDir, 8 } }), 0x58);
    // A large-world-coordinates build where the knob and the vector are doubles.
    const uintptr_t cCmcLwc = Class("CharacterMovementComponentLWC", 0,
                                    Props({ { "DoubleProperty", "MaxWalkSpeed", kWalkD, 8 },
                                            { "FloatProperty", "GravityScale", kGrav, 4 },
                                            { "FloatProperty", "JumpZVelocity", kJump, 4 },
                                            { "StructProperty", "GravityDirection", kGravDirD, 24 } }), 0x68);
    // A custom component whose walk speed is named otherwise: the near-name fallback takes it.
    const uintptr_t cCmcCustom = Class("CustomMovementComponent", 0,
                                       Props({ { "FloatProperty", "BaseWalkSpeed", kWalk, 4 },
                                               { "FloatProperty", "GravityScale", kGrav, 4 } }), 0x48);
    // Candidates that are not the knob's float: a near name that is no float, the exact name as an integer, the
    // exact name with a width no float has.
    const uintptr_t cCmcCurve = Class("CurveMovementComponent", 0,
                                      Props({ { "ObjectProperty", "WalkSpeedCurve", kCrouched, 8 } }), 0x48);
    // A near-name object field ahead of a near-name float: the float is the knob.
    const uintptr_t cCmcCurveFloat = Class("CurveFloatMovementComponent", 0,
                                           Props({ { "ObjectProperty", "WalkSpeedCurve", kCrouched, 8 },
                                                   { "FloatProperty", "BaseWalkSpeed", kGrav, 4 } }), 0x48);
    const uintptr_t cCmcIntWalk = Class("IntWalkMovementComponent", 0,
                                        Props({ { "IntProperty", "MaxWalkSpeed", kWalk, 4 } }), 0x48);
    const uintptr_t cCmcOddWalk = Class("OddWalkMovementComponent", 0,
                                        Props({ { "FloatProperty", "MaxWalkSpeed", kWalk, 2 } }), 0x48);

    // ── the world ───────────────────────────────────────────────────────────────────────────────────────────────
    auto resetCmc = [&](uintptr_t o, float walk, float grav, float jump) {
        PutF(o, kCrouched, 300.0f); PutF(o, kWalk, walk); PutF(o, kGrav, grav); PutF(o, kJump, jump);
        Put32(o, kAfterKnobs, 0x5A5A5A5A);
        PutF(o, kGravDir, 0.0f); PutF(o, kGravDir + 4, 0.0f); PutF(o, kGravDir + 8, -1.0f);
        Put32(o, kAfterDir, 0x5A5A5A5A);
    };
    auto setDir = [&](uintptr_t o, float x, float y, float z) {
        PutF(o, kGravDir, x); PutF(o, kGravDir + 4, y); PutF(o, kGravDir + 8, z);
    };
    auto dirIs = [&](uintptr_t o, float x, float y, float z) {
        return std::fabs(GetF(o, kGravDir) - x) < 1e-5f && std::fabs(GetF(o, kGravDir + 4) - y) < 1e-5f
            && std::fabs(GetF(o, kGravDir + 8) - z) < 1e-5f;
    };
    auto dirStr = [&](uintptr_t o) {
        return num(GetF(o, kGravDir)) + "," + num(GetF(o, kGravDir + 4)) + "," + num(GetF(o, kGravDir + 8));
    };
    auto mkHero = [&](const char* name, const char* cmcName, uintptr_t cmcCls, float walk) {
        const uintptr_t h = Obj(cHero, name);
        const uintptr_t m = Obj(cmcCls, cmcName);
        resetCmc(m, walk, 1.0f, 420.0f);
        PutP(h, kCmcPtr, m);
        return std::make_pair(h, m);
    };

    const uintptr_t world = Obj(cWorld, "World_0");
    const uintptr_t gi = Obj(cGi, "GameInstance_0");
    const uintptr_t lp = Obj(cLp, "LocalPlayer_0");
    const uintptr_t pc = Obj(cPc, "PlayerController_0");
    const auto [hero, cmc] = mkHero("BP_Hero_C_0", "CharMoveComp", cCmc, 600.0f);
    const uintptr_t lpArray = Blob(0x10);
    PutP(world, kOgi, gi);
    PutP(lpArray, 0, lp);
    PutP(gi, kLocalPlayers, lpArray); Put32(gi, kLocalPlayers + 8, 1); Put32(gi, kLocalPlayers + 12, 1);
    PutP(lp, kPcPtr, pc);
    PutP(pc, kPawnPtr, hero);
    PutP(pc, kPlayer, lp);
    static uintptr_t gworldSlot = 0;
    gworldSlot = world;

    // The object array: a class-default controller holding the local player ahead of the live one.
    const uintptr_t pcCdo = Obj(cPc, "Default__PlayerController", Grimoire::RF_CLASS_DEFAULT_OBJECT);
    const uintptr_t pcScanned = Obj(cPc, "PlayerController_7");
    const auto [heroScanned, cmcScanned] = mkHero("BP_Hero_C_7", "CharMoveComp_7", cCmc, 700.0f);
    PutP(pcCdo, kPlayer, lp);
    PutP(pcCdo, kPawnPtr, hero);
    PutP(pcScanned, kPlayer, lp);
    PutP(pcScanned, kPawnPtr, heroScanned);
    Pool({ pcCdo, pcScanned });

    using namespace Laufen;
    constexpr int W = KNOB_WALK_SPEED, GR = KNOB_GRAVITY, J = KNOB_JUMP;
    auto reset = [](int k) { const int32_t rc = ResetKnob(k); check("(cleanup) ResetKnob answers MR_OK", rc == MR_OK, num(rc)); };
    auto resetDir = [] { const int32_t rc = ResetGravityDirection(); check("(cleanup) ResetGravityDirection answers MR_OK", rc == MR_OK, num(rc)); };
    const double kNaN = std::numeric_limits<double>::quiet_NaN(), kInf = std::numeric_limits<double>::infinity();

    {   blk("INIT - no GWorld: every entry point refuses, and nothing is held");
        g_cachedGWorld = 0;
        KnobInfo k;
        check("INIT: GetKnob -- MR_ERR_NOT_INIT", GetKnob(W, k) == MR_ERR_NOT_INIT);
        check("INIT: SetMultiplier -- MR_ERR_NOT_INIT", SetMultiplier(W, 2.0) == MR_ERR_NOT_INIT);
        check("INIT: SetKnobPercent -- MR_ERR_NOT_INIT", SetKnobPercent(W, 200.0) == MR_ERR_NOT_INIT);
        check("INIT: SetGravityDirection -- MR_ERR_NOT_INIT", SetGravityDirection(1, 0, 0) == MR_ERR_NOT_INIT);
        GravDirInfo gd;
        check("INIT: GetGravityDirection -- MR_ERR_NOT_INIT", GetGravityDirection(gd) == MR_ERR_NOT_INIT && !gd.resolved);
        Snapshot s;
        check("INIT: a snapshot carries MR_ERR_NOT_INIT and no component",
              GetSnapshot(s) == MR_ERR_NOT_INIT && s.code == MR_ERR_NOT_INIT && !s.hasCmc && s.cmcAddr == 0);
        check("INIT: ...and nothing became active", !s.knobs[W].active && !s.gravDir.active);
        g_cachedGWorld = reinterpret_cast<uintptr_t>(&gworldSlot);
        check("INIT: nothing was written", GetF(cmc, kWalk) == 600.0f && dirIs(cmc, 0, 0, -1));
    }

    {   blk("ARGS - a knob outside the three is refused by every entry point");
        KnobInfo k;
        for (int id : { -1, static_cast<int>(KNOB_COUNT), 9 }) {
            const std::string n = num(id);
            check(("ARGS: GetKnob(" + n + ") -- MR_ERR_REFLECT").c_str(), GetKnob(id, k) == MR_ERR_REFLECT);
            check(("ARGS: SetMultiplier(" + n + ") -- MR_ERR_REFLECT").c_str(), SetMultiplier(id, 2.0) == MR_ERR_REFLECT);
            check(("ARGS: ResetKnob(" + n + ") -- MR_ERR_REFLECT").c_str(), ResetKnob(id) == MR_ERR_REFLECT);
            check(("ARGS: SetKnobPercent(" + n + ") -- MR_ERR_REFLECT").c_str(), SetKnobPercent(id, 200.0) == MR_ERR_REFLECT);
            check(("ARGS: SetKnobPercent(" + n + ", 100) -- MR_ERR_REFLECT, not an off").c_str(),
                  SetKnobPercent(id, 100.0) == MR_ERR_REFLECT);
        }
        check("ARGS: nothing was written", GetF(cmc, kWalk) == 600.0f && GetF(cmc, kJump) == 420.0f);
    }

    {   blk("CHAIN - the local pawn's movement component and each knob's own field, by reflection");
        Snapshot s;
        int32_t rc = GetSnapshot(s);
        check("CHAIN: MR_OK, with the component", rc == MR_OK && s.code == MR_OK && s.hasCmc && s.cmcAddr == cmc, hex(s.cmcAddr));
        check("CHAIN ⭐: walk speed is MaxWalkSpeed, not MaxWalkSpeedCrouched declared ahead of it",
              s.knobs[W].fieldName == "MaxWalkSpeed" && s.knobs[W].fieldOffset == kWalk,
              s.knobs[W].fieldName + " @" + num(s.knobs[W].fieldOffset));
        check("CHAIN: gravity scale and jump velocity, inherited from the engine component",
              s.knobs[GR].fieldOffset == kGrav && s.knobs[J].fieldOffset == kJump
              && s.knobs[GR].fieldName == "GravityScale" && s.knobs[J].fieldName == "JumpZVelocity");
        check("CHAIN: each knob resolved, reading live, owned by the component",
              s.knobs[W].resolved && s.knobs[W].current == 600.0 && s.knobs[J].current == 420.0 && s.knobs[GR].current == 1.0
              && s.knobs[W].ownerAddr == cmc && s.knobs[J].ownerAddr == cmc);
        check("CHAIN: ...not held: multiplier 1, inactive", !s.knobs[W].active && s.knobs[W].multiplier == 1.0);
        check("CHAIN: the gravity direction, read as three floats",
              s.gravDir.resolved && s.gravDir.x == 0.0 && s.gravDir.y == 0.0 && s.gravDir.z == -1.0
              && s.gravDir.fieldOffset == kGravDir && s.gravDir.fieldName == "GravityDirection" && s.gravDir.ownerAddr == cmc);
        PutF(cmc, kWalk, 450.0f);
        KnobInfo k;
        rc = GetKnob(W, k);
        check("CHAIN: GetKnob reads the live value", rc == MR_OK && k.current == 450.0, num(k.current));
        PutF(cmc, kWalk, 600.0f);
    }

    {   blk("PAWN - AcknowledgedPawn, the debug-camera hop, and the refusals");
        const auto [ackHero, ackCmc] = mkHero("BP_Hero_C_Ack", "CharMoveComp_Ack", cCmc, 610.0f);
        PutP(pc, kPawnPtr, 0);
        PutP(pc, kAckPawn, ackHero);
        Snapshot s;
        GetSnapshot(s);
        check("PAWN: Pawn empty -- AcknowledgedPawn's component", s.code == MR_OK && s.cmcAddr == ackCmc, hex(s.cmcAddr));
        PutP(pc, kPawnPtr, hero);
        GetSnapshot(s);
        check("PAWN: Pawn set -- Pawn wins", s.cmcAddr == cmc, hex(s.cmcAddr));
        PutP(pc, kAckPawn, 0);

        const auto [camPawn, camCmc] = mkHero("SpectatorPawn_0", "CharMoveComp_Cam", cCmc, 1200.0f);
        const uintptr_t dcc = Obj(cDcc, "BP_FreeCam_C_0");
        PutP(dcc, kPawnPtr, camPawn);
        PutP(dcc, kOrigPc, pc);
        PutP(lp, kPcPtr, dcc);
        GetSnapshot(s);
        check("PAWN ⭐: a debug camera (a subclass named without the word) hops to the player's pawn", s.cmcAddr == cmc, hex(s.cmcAddr));
        PutP(dcc, kOrigPc, 0);
        GetSnapshot(s);
        check("PAWN: a debug camera with no original controller keeps its own pawn", s.cmcAddr == camCmc, hex(s.cmcAddr));
        const uintptr_t helper = Obj(cPcWithRef, "BP_PossessHelper_C_0");
        PutP(helper, kPawnPtr, camPawn);
        PutP(helper, kOrigPc, pc);
        PutP(lp, kPcPtr, helper);
        GetSnapshot(s);
        check("PAWN: a controller that only has a field named OriginalControllerRef is not hopped", s.cmcAddr == camCmc, hex(s.cmcAddr));
        PutP(lp, kPcPtr, pc);

        PutP(pc, kPawnPtr, 0);
        check("PAWN: no pawn -- MR_ERR_NO_PAWN", GetSnapshot(s) == MR_ERR_NO_PAWN && !s.hasCmc);
        check("PAWN: ...a Set too", SetMultiplier(W, 2.0) == MR_ERR_NO_PAWN);
        const uintptr_t car = Obj(cVehicle, "WheeledVehiclePawn_0");
        PutP(pc, kPawnPtr, car);
        check("PAWN: a pawn with no CharacterMovement (a vehicle) -- MR_ERR_NO_CMC", SetMultiplier(W, 2.0) == MR_ERR_NO_CMC);
        const uintptr_t bare = Obj(cHero, "BP_Hero_C_NoCmc");
        PutP(pc, kPawnPtr, bare);
        check("PAWN: a character whose component is not there -- MR_ERR_NO_CMC", SetMultiplier(W, 2.0) == MR_ERR_NO_CMC);
        PutP(pc, kPawnPtr, hero);
        check("PAWN: no refused Set left a knob active", GetSnapshot(s) == MR_OK && !s.knobs[W].active);
    }

    {   blk("SCAN - no game instance: the local controller by derivation, never a template");
        PutP(world, kOgi, 0);
        Snapshot s;
        GetSnapshot(s);
        check("SCAN ⭐: the live controller holding the local player, not the template ahead of it",
              s.code == MR_OK && s.cmcAddr == cmcScanned, hex(s.cmcAddr));
        PutP(world, kOgi, gi);
        Put32(gi, kLocalPlayers + 8, 0);
        GetSnapshot(s);
        check("SCAN: an empty LocalPlayers array -- the same fallback", s.cmcAddr == cmcScanned, hex(s.cmcAddr));
        Put32(gi, kLocalPlayers + 8, 1);
        PutP(lp, kPcPtr, 0);
        Pool({ pcCdo });
        check("SCAN: no controller anywhere -- MR_ERR_NO_PAWN", GetSnapshot(s) == MR_ERR_NO_PAWN);
        Pool({ pcCdo, pcScanned });
        PutP(lp, kPcPtr, pc);
        GetSnapshot(s);
        check("SCAN: the chain, whole again, wins", s.cmcAddr == cmc, hex(s.cmcAddr));
    }

    {   blk("SET - a multiplier of the captured base, clamped, written at once");
        int32_t rc = SetMultiplier(W, 2.0);
        check("SET: answers 1 (held)", rc == 1, num(rc));
        check("SET: 600 x2 is written at once", GetF(cmc, kWalk) == 1200.0f, num(GetF(cmc, kWalk)));
        check("SET: its neighbours are untouched", GetF(cmc, kCrouched) == 300.0f && GetF(cmc, kGrav) == 1.0f
                                                   && Get32(cmc, kAfterKnobs) == 0x5A5A5A5A);
        KnobInfo k;
        GetKnob(W, k);
        check("SET: active, multiplier 2, base 600", k.active && k.multiplier == 2.0 && k.base == 600.0, num(k.base));
        rc = SetMultiplier(W, 3.0);
        GetKnob(W, k);
        check("SET ⭐: a new multiplier on the same pawn scales the captured 600, not the held 1200",
              rc == 1 && GetF(cmc, kWalk) == 1800.0f && k.base == 600.0, num(GetF(cmc, kWalk)));
        rc = SetMultiplier(W, 1000.0);
        check("SET: above the ceiling -- held at MOVE_MULT_MAX", rc == 1 && GetF(cmc, kWalk) == static_cast<float>(600.0 * Grimoire::MOVE_MULT_MAX),
              num(GetF(cmc, kWalk)));
        rc = SetMultiplier(W, 0.001);
        check("SET: below the floor -- held at MOVE_MULT_MIN", rc == 1 && GetF(cmc, kWalk) == static_cast<float>(600.0 * Grimoire::MOVE_MULT_MIN),
              num(GetF(cmc, kWalk)));
        rc = SetMultiplier(W, 1.0);
        GetKnob(W, k);
        check("SET: x1 is a held state, not a reset", rc == 1 && k.active && GetF(cmc, kWalk) == 600.0f);
        reset(W);
        GetKnob(W, k);
        check("SET ⭐: the reset restores 600 and clears the hold", GetF(cmc, kWalk) == 600.0f && !k.active && k.multiplier == 1.0);
        PutF(cmc, kWalk, 0.3f);
        rc = ResetKnob(W);
        check("SET: a reset of a knob not held answers MR_OK and writes nothing", rc == MR_OK && GetF(cmc, kWalk) == 0.3f);
        PutF(cmc, kWalk, 600.0f);
    }

    {   blk("BASE - a natural value that cannot be scaled refuses the hold, and nothing is written");
        const float bad[] = { 0.0f, -5.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() };
        const char* badName[] = { "0", "-5", "NaN", "+inf" };
        for (int i = 0; i < 4; ++i) {
            PutF(cmc, kJump, bad[i]);
            const size_t w0 = warnCount();
            const int32_t rc = SetMultiplier(J, 2.0);
            KnobInfo k;
            GetKnob(J, k);
            const std::string tag = std::string("BASE: natural ") + badName[i];
            check((tag + " -- MR_ERR_REFLECT, not held").c_str(), rc == MR_ERR_REFLECT && !k.active, num(rc));
            check((tag + " -- nothing written").c_str(), std::memcmp(B(cmc) + kJump, &bad[i], 4) == 0);
            check((tag + " -- the log says why").c_str(), warnsSince(w0, "not a usable base") == 1);
        }
        KnobInfo kj;
        GetKnob(J, kj);
        check("BASE: the refused Sets stored no multiplier", kj.multiplier == 1.0, num(kj.multiplier));
        PutF(cmc, kJump, 420.0f);
    }

    {   blk("PERCENT - the one-call entry point: 100 is off, jump is a height, the rest a multiplier");
        int32_t rc = SetKnobPercent(W, 150.0);
        check("PERCENT: walk 150% -- x1.5", rc == 1 && GetF(cmc, kWalk) == 900.0f, num(GetF(cmc, kWalk)));
        rc = SetKnobPercent(J, 400.0);
        check("PERCENT ⭐: jump 400% height -- velocity x2 (height goes with its square)", rc == 1 && GetF(cmc, kJump) == 840.0f,
              num(GetF(cmc, kJump)));
        rc = SetKnobPercent(GR, 50.0);
        check("PERCENT: gravity 50% -- x0.5", rc == 1 && GetF(cmc, kGrav) == 0.5f, num(GetF(cmc, kGrav)));
        rc = SetKnobPercent(W, 100.4);
        KnobInfo k;
        GetKnob(W, k);
        check("PERCENT ⭐: 100% (within half a point) is off -- answers 0 and restores", rc == 0 && !k.active && GetF(cmc, kWalk) == 600.0f,
              num(rc));
        rc = SetKnobPercent(W, 99.4);
        check("PERCENT: 99.4% is a hold", rc == 1 && std::fabs(GetF(cmc, kWalk) - 596.4f) < 1e-3f, num(GetF(cmc, kWalk)));
        rc = SetKnobPercent(W, 100.5);
        check("PERCENT: 100.5% is a hold (the off window is open at its edge)", rc == 1 && GetF(cmc, kWalk) == 603.0f, num(GetF(cmc, kWalk)));
        rc = SetKnobPercent(W, 99.5);
        check("PERCENT: 99.5% is a hold", rc == 1 && GetF(cmc, kWalk) == 597.0f, num(GetF(cmc, kWalk)));
        rc = SetKnobPercent(W, 100.0);
        check("PERCENT: 100% again -- off", rc == 0 && GetF(cmc, kWalk) == 600.0f);
        rc = SetKnobPercent(W, 100.0);
        check("PERCENT: 100% on a knob not held -- 0, nothing written", rc == 0 && GetF(cmc, kWalk) == 600.0f);
        rc = SetKnobPercent(J, -50.0);
        check("PERCENT ⭐: a negative jump height is held at the floor, like the other knobs, not at the ceiling",
              rc == 1 && std::fabs(GetF(cmc, kJump) - static_cast<float>(420.0 * Grimoire::MOVE_MULT_MIN)) < 1e-3f, num(GetF(cmc, kJump)));
        rc = SetKnobPercent(W, -50.0);
        check("PERCENT: a negative walk percent -- the floor", rc == 1 && std::fabs(GetF(cmc, kWalk) - 60.0f) < 1e-3f, num(GetF(cmc, kWalk)));
        reset(W); reset(J); reset(GR);
        check("PERCENT: every reset restores", GetF(cmc, kWalk) == 600.0f && GetF(cmc, kJump) == 420.0f && GetF(cmc, kGrav) == 1.0f);
    }

    {   blk("VALUE - a multiplier or a percent that is not a finite number is refused, and a hold already made is kept");
        const double bad[] = { kNaN, kInf, -kInf };
        const char* badName[] = { "NaN", "+inf", "-inf" };
        KnobInfo k;
        for (int i = 0; i < 3; ++i) {
            int32_t rc = SetMultiplier(W, bad[i]);
            GetKnob(W, k);
            check((std::string("VALUE ⭐: multiplier ") + badName[i] + " -- MR_ERR_REFLECT, nothing written or held").c_str(),
                  rc == MR_ERR_REFLECT && GetF(cmc, kWalk) == 600.0f && !k.active, num(rc) + " / " + num(GetF(cmc, kWalk)));
            rc = SetKnobPercent(J, bad[i]);
            GetKnob(J, k);
            check((std::string("VALUE ⭐: jump percent ") + badName[i] + " -- MR_ERR_REFLECT, nothing written or held").c_str(),
                  rc == MR_ERR_REFLECT && GetF(cmc, kJump) == 420.0f && !k.active, num(rc) + " / " + num(GetF(cmc, kJump)));
        }
        check("VALUE: held at x2", SetMultiplier(W, 2.0) == 1);
        const int32_t rc = SetMultiplier(W, kNaN);
        GetKnob(W, k);
        check("VALUE ⭐: a NaN on a held knob is refused and the hold is unchanged",
              rc == MR_ERR_REFLECT && k.active && k.multiplier == 2.0 && GetF(cmc, kWalk) == 1200.0f, num(rc));
        reset(W);
    }

    {   blk("FIELD - the exact name as a float or a double; a renamed walk speed by its near name; nothing else");
        auto swapCmc = [&](uintptr_t cls, const char* name) {
            const uintptr_t m = Obj(cls, name);
            resetCmc(m, 600.0f, 1.0f, 420.0f);
            PutP(hero, kCmcPtr, m);
            return m;
        };
        uintptr_t m = swapCmc(cCmcCustom, "CustomMovementComponent_0");
        int32_t rc = SetMultiplier(W, 2.0);
        check("FIELD: a component whose walk speed is BaseWalkSpeed -- held by the near name", rc == 1 && GetF(m, kWalk) == 1200.0f,
              num(rc));
        reset(W);
        check("FIELD: ...a knob it lacks (jump) -- MR_ERR_REFLECT", SetMultiplier(J, 2.0) == MR_ERR_REFLECT);
        m = swapCmc(cCmcCurve, "CurveMovementComponent_0");
        PutP(m, kCrouched, 0x1234);
        rc = SetMultiplier(W, 2.0);
        check("FIELD: a near name that is no float (WalkSpeedCurve) -- MR_ERR_REFLECT, nothing written",
              rc == MR_ERR_REFLECT && *reinterpret_cast<uintptr_t*>(B(m) + kCrouched) == 0x1234, num(rc));
        m = swapCmc(cCmcCurveFloat, "CurveFloatMovementComponent_0");
        PutP(m, kCrouched, 0x1234);
        PutF(m, kGrav, 500.0f);
        rc = SetMultiplier(W, 2.0);
        check("FIELD: the near name passes over a non-float (WalkSpeedCurve) to the float (BaseWalkSpeed)",
              rc == 1 && GetF(m, kGrav) == 1000.0f && *reinterpret_cast<uintptr_t*>(B(m) + kCrouched) == 0x1234,
              num(rc) + " / " + num(GetF(m, kGrav)));
        reset(W);
        check("FIELD: ...and restored", GetF(m, kGrav) == 500.0f);
        m = swapCmc(cCmcIntWalk, "IntWalkMovementComponent_0");
        Put32(m, kWalk, 600);
        rc = SetMultiplier(W, 2.0);
        check("FIELD ⭐: MaxWalkSpeed reflected as an integer -- MR_ERR_REFLECT, nothing written",
              rc == MR_ERR_REFLECT && Get32(m, kWalk) == 600u, num(rc));
        m = swapCmc(cCmcOddWalk, "OddWalkMovementComponent_0");
        rc = SetMultiplier(W, 2.0);
        check("FIELD ⭐: MaxWalkSpeed reflected two bytes wide -- MR_ERR_REFLECT, nothing written",
              rc == MR_ERR_REFLECT && GetF(m, kWalk) == 600.0f, num(rc));
        PutP(hero, kCmcPtr, cmc);
        Snapshot s;
        GetSnapshot(s);
        check("FIELD: no refused Set left a knob held", !s.knobs[W].active && !s.knobs[J].active);
    }

    {   blk("WORKER - the held value is re-asserted when the game moves it, and only then");
        check("WORKER: held x2", SetMultiplier(W, 2.0) == 1);
        size_t w0 = warnCount();
        PutF(cmc, kWalk, 600.0f);   // the game's sprint ends and writes its own value
        check("WORKER ⭐: the worker writes 1200 back", waitFor([&] { return GetF(cmc, kWalk) == 1200.0f; }, 3000), num(GetF(cmc, kWalk)));
        check("WORKER: ...and logs the drift", waitFor([&] { return warnsSince(w0, "re-asserted knob(s) (drift #") >= 1; }, 1000));
        w0 = warnCount();
        settle();
        check("WORKER: a held value the game leaves alone is not re-written", warnsSince(w0, "re-asserted knob(s)") == 0);
        PutF(cmc, kWalk, 1200.008f);   // inside the tolerance at 1200 (0.012)
        settle();
        check("WORKER: inside the tolerance -- not a drift", GetF(cmc, kWalk) == 1200.008f, num(GetF(cmc, kWalk)));
        PutF(cmc, kWalk, 1200.05f);
        check("WORKER: past it -- re-asserted", waitFor([&] { return GetF(cmc, kWalk) == 1200.0f; }, 3000), num(GetF(cmc, kWalk)));
        check("WORKER: held x10 (6000)", SetMultiplier(W, 10.0) == 1 && GetF(cmc, kWalk) == 6000.0f);
        PutF(cmc, kWalk, 6000.04f);   // 0.04 off: inside the tolerance at 6000 (0.06), past the 1e-3 floor
        settle();
        check("WORKER ⭐: the tolerance scales with the value", GetF(cmc, kWalk) == 6000.04f, num(GetF(cmc, kWalk)));
        PutF(cmc, kWalk, 6000.2f);
        check("WORKER: ...and past it, re-asserted", waitFor([&] { return GetF(cmc, kWalk) == 6000.0f; }, 3000), num(GetF(cmc, kWalk)));
        check("WORKER: back to x2", SetMultiplier(W, 2.0) == 1 && GetF(cmc, kWalk) == 1200.0f);

        g_initInProgress.store(true);
        settle();
        PutF(cmc, kWalk, 600.0f);
        settle();
        check("WORKER: no tick while an init or a rescan moves the object array", GetF(cmc, kWalk) == 600.0f);
        g_initInProgress.store(false);
        check("WORKER: ...and the ticks resume after it", waitFor([&] { return GetF(cmc, kWalk) == 1200.0f; }, 3000));

        PutP(pc, kPawnPtr, 0);
        PutF(cmc, kWalk, 600.0f);
        settle();
        PutP(pc, kPawnPtr, hero);
        check("WORKER: a menu (no pawn) skips the tick, and the pawn back is held again",
              waitFor([&] { return GetF(cmc, kWalk) == 1200.0f; }, 3000));
        reset(W);
        PutF(cmc, kWalk, 300.0f);
        settle();
        check("WORKER ⭐: with nothing held, nothing re-asserts (the worker stopped)", GetF(cmc, kWalk) == 300.0f);
        PutF(cmc, kWalk, 600.0f);
    }

    {   blk("DRIFTLOG - the first five drifts of a hold are logged, numbered from 1 each time a worker starts");
        check("DRIFTLOG: held", SetMultiplier(W, 2.0) == 1);
        size_t w0 = warnCount();
        bool landed = true;
        for (int i = 0; i < 7; ++i) {
            PutF(cmc, kWalk, 600.0f);
            landed = landed && waitFor([&] { return GetF(cmc, kWalk) == 1200.0f; }, 3000);
        }
        Sleep(50);
        check("DRIFTLOG: seven drifts, each re-asserted", landed);
        check("DRIFTLOG ⭐: ...five of them logged", warnsSince(w0, "re-asserted knob(s)") == 5,
              num(static_cast<double>(warnsSince(w0, "re-asserted knob(s)"))));
        check("DRIFTLOG: ...numbered #1 to #5", warnsSince(w0, "(drift #1)") == 1 && warnsSince(w0, "(drift #5)") == 1
                                              && warnsSince(w0, "(drift #6)") == 0);
        reset(W);
        check("DRIFTLOG: held again, a new worker", SetMultiplier(W, 2.0) == 1);
        w0 = warnCount();
        PutF(cmc, kWalk, 600.0f);
        check("DRIFTLOG: its first drift re-asserted", waitFor([&] { return GetF(cmc, kWalk) == 1200.0f; }, 3000));
        Sleep(50);
        check("DRIFTLOG ⭐: ...and logged as #1 again", warnsSince(w0, "(drift #1)") == 1);
        reset(W);
    }

    {   blk("RESPAWN - a new pawn is held from its own base; one that reads 0 keeps the old base");
        check("RESPAWN: held x2", SetMultiplier(W, 2.0) == 1);
        const auto [hero2, cmc2] = mkHero("BP_Hero_C_1", "CharMoveComp_1", cCmc, 500.0f);
        PutP(pc, kPawnPtr, hero2);
        check("RESPAWN ⭐: the new pawn is held at ITS base x2", waitFor([&] { return GetF(cmc2, kWalk) == 1000.0f; }, 3000),
              num(GetF(cmc2, kWalk)));
        KnobInfo k;
        GetKnob(W, k);
        check("RESPAWN: ...base 500", k.base == 500.0, num(k.base));
        reset(W);
        check("RESPAWN: the reset restores its 500", GetF(cmc2, kWalk) == 500.0f, num(GetF(cmc2, kWalk)));

        PutP(pc, kPawnPtr, hero);
        PutF(cmc, kWalk, 600.0f);   // the first pawn was left at 1200: a pawn no longer held is never written back
        check("RESPAWN: held x2 on the first pawn", SetMultiplier(W, 2.0) == 1);
        const auto [hero3, cmc3] = mkHero("BP_Hero_C_2", "CharMoveComp_2", cCmc, 0.0f);   // a respawn mid-cutscene
        PutP(pc, kPawnPtr, hero3);
        check("RESPAWN ⭐: a new pawn that reads 0 is held from the old base (600 x2), not pinned at 0",
              waitFor([&] { return GetF(cmc3, kWalk) == 1200.0f; }, 3000), num(GetF(cmc3, kWalk)));
        PutF(cmc3, kWalk, 700.0f);
        check("RESPAWN: ...and adopted: a later value is re-asserted, not taken as a new base",
              waitFor([&] { return GetF(cmc3, kWalk) == 1200.0f; }, 3000), num(GetF(cmc3, kWalk)));
        reset(W);
        check("RESPAWN: the reset restores the base it holds (600)", GetF(cmc3, kWalk) == 600.0f, num(GetF(cmc3, kWalk)));

        // The worker paused, so the Set is the first to meet the new pawn.
        PutP(pc, kPawnPtr, hero);
        PutF(cmc, kWalk, 600.0f);
        check("RESPAWN: held x2 again", SetMultiplier(W, 2.0) == 1);
        g_initInProgress.store(true);
        settle();
        resetCmc(cmc2, 500.0f, 1.0f, 420.0f);
        PutP(pc, kPawnPtr, hero2);
        const int32_t rc = SetMultiplier(W, 3.0);
        GetKnob(W, k);
        check("RESPAWN ⭐: a Set that meets a new pawn first scales ITS base", rc == 1 && k.base == 500.0 && GetF(cmc2, kWalk) == 1500.0f,
              num(k.base));
        g_initInProgress.store(false);
        reset(W);
        check("RESPAWN: ...and the reset restores 500", GetF(cmc2, kWalk) == 500.0f);
        PutP(pc, kPawnPtr, hero);
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
    }

    {   blk("RETURN - a pawn the player comes back to is held from the base it was first met with, not from our own write");
        const auto [other, cmcB] = mkHero("BP_Horse_C_0", "CharMoveComp_H", cCmc, 500.0f);
        setDir(cmcB, 0, 1, 0);
        check("RETURN: held x2, and a direction", SetMultiplier(W, 2.0) == 1 && SetGravityDirection(1, 0, 0) == 1
                                                      && GetF(cmc, kWalk) == 1200.0f);
        PutP(pc, kPawnPtr, other);
        check("RETURN: the other pawn is held x2 from its own 500",
              waitFor([&] { return GetF(cmcB, kWalk) == 1000.0f && dirIs(cmcB, 1, 0, 0); }, 3000), num(GetF(cmcB, kWalk)));
        PutP(pc, kPawnPtr, hero);   // back, the first pawn still as we left it: 1200 and (1,0,0)
        KnobInfo k;
        check("RETURN: ...the worker meets the first pawn again",
              waitFor([&] { GetKnob(W, k); return k.base != 500.0; }, 3000), num(k.base));
        settle();
        GetKnob(W, k);
        check("RETURN ⭐: it stays at 1200 from base 600 -- not doubled again", GetF(cmc, kWalk) == 1200.0f && k.base == 600.0,
              num(GetF(cmc, kWalk)) + " base " + num(k.base));

        // The same, met by a Set and by a reset before the worker.
        g_initInProgress.store(true);
        settle();
        PutP(pc, kPawnPtr, other);
        check("RETURN: a Set that meets a pawn again scales its first base", SetMultiplier(W, 3.0) == 1);
        GetKnob(W, k);
        check("RETURN ⭐: ...500 x3", k.base == 500.0 && GetF(cmcB, kWalk) == 1500.0f, num(GetF(cmcB, kWalk)));
        PutP(pc, kPawnPtr, hero);
        reset(W);
        check("RETURN ⭐: a reset that meets a pawn again restores its first base", GetF(cmc, kWalk) == 600.0f,
              num(GetF(cmc, kWalk)));
        resetDir();
        check("RETURN ⭐: ...and its first direction", dirIs(cmc, 0, 0, -1), dirStr(cmc));
        g_initInProgress.store(false);

        // A pawn object another one replaced at the same address is met as new.
        PutF(cmc, kWalk, 600.0f);
        check("RETURN: held x2 again", SetMultiplier(W, 2.0) == 1);
        PutP(pc, kPawnPtr, other);
        PutF(cmcB, kWalk, 500.0f);
        check("RETURN: the other pawn is held", waitFor([&] { return GetF(cmcB, kWalk) == 1000.0f; }, 3000));
        const int32_t oldIndex = Get32(hero, Grimoire::OFF_UOBJECT_INDEX);
        Put32(hero, Grimoire::OFF_UOBJECT_INDEX, oldIndex + 1000);
        PutF(cmc, kWalk, 700.0f);
        PutP(pc, kPawnPtr, hero);
        check("RETURN ⭐: another object at a known address is held from its own 700",
              waitFor([&] { return GetF(cmc, kWalk) == 1400.0f; }, 3000), num(GetF(cmc, kWalk)));
        reset(W);
        Put32(hero, Grimoire::OFF_UOBJECT_INDEX, oldIndex);
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
        setDir(cmc, 0, 0, -1);
        resetCmc(cmcB, 500.0f, 1.0f, 420.0f);

        // The game may change a pawn left behind: what it then holds is the game's again.
        const auto meet = [&](uintptr_t pawn, double mult) { PutP(pc, kPawnPtr, pawn); return SetMultiplier(W, mult); };
        g_initInProgress.store(true);
        settle();
        check("LEFT: held x2, then the other pawn", meet(hero, 2.0) == 1 && meet(other, 2.0) == 1 && GetF(cmc, kWalk) == 1200.0f);
        PutF(cmc, kWalk, 800.0f);
        check("LEFT: back by a Set", meet(hero, 2.0) == 1);
        GetKnob(W, k);
        check("LEFT ⭐: the game's own 800 is the base, not the 600 it was first met with",
              k.base == 800.0 && GetF(cmc, kWalk) == 1600.0f, num(GetF(cmc, kWalk)) + " base " + num(k.base));

        check("LEFT: the multiplier is changed while away", meet(other, 3.0) == 1);
        PutP(pc, kPawnPtr, hero);
        g_initInProgress.store(false);
        check("LEFT ⭐: back by the worker, our old write is still known as ours -- 800 x3",
              waitFor([&] { return GetF(cmc, kWalk) != 1600.0f; }, 3000) && GetF(cmc, kWalk) == 2400.0f, num(GetF(cmc, kWalk)));

        g_initInProgress.store(true);
        settle();
        check("LEFT: away again", meet(other, 3.0) == 1);
        PutF(cmc, kWalk, 700.0f);
        PutP(pc, kPawnPtr, hero);
        g_initInProgress.store(false);
        check("LEFT ⭐: back by the worker, from the game's 700",
              waitFor([&] { return GetF(cmc, kWalk) != 700.0f; }, 3000) && GetF(cmc, kWalk) == 2100.0f, num(GetF(cmc, kWalk)));

        g_initInProgress.store(true);
        settle();
        check("LEFT: away again", meet(other, 3.0) == 1);
        PutF(cmc, kWalk, 0.0f);
        PutP(pc, kPawnPtr, hero);
        g_initInProgress.store(false);
        check("LEFT: a 0 on the way back is no base -- the one it was met with stands",
              waitFor([&] { return GetF(cmc, kWalk) != 0.0f; }, 3000) && GetF(cmc, kWalk) == 2100.0f, num(GetF(cmc, kWalk)));

        g_initInProgress.store(true);
        settle();
        check("LEFT: a direction too, then away", SetGravityDirection(1, 0, 0) == 1 && meet(other, 3.0) == 1
                                                     && SetGravityDirection(1, 0, 0) == 1);
        PutF(cmc, kWalk, 650.0f);
        setDir(cmc, 0, 1, 0);
        PutP(pc, kPawnPtr, hero);
        reset(W);
        resetDir();
        check("LEFT ⭐: a reset leaves the game's own speed alone", GetF(cmc, kWalk) == 650.0f, num(GetF(cmc, kWalk)));
        check("LEFT ⭐: ...and its own direction", dirIs(cmc, 0, 1, 0), dirStr(cmc));

        setDir(cmc, 0, 0, -1);
        check("LEFT: a direction, then away", SetGravityDirection(1, 0, 0) == 1);
        PutP(pc, kPawnPtr, other);
        check("LEFT: ...on the other pawn", SetGravityDirection(1, 0, 0) == 1);
        setDir(cmc, 0, 1, 0);
        PutP(pc, kPawnPtr, hero);
        check("LEFT: back by a Set", SetGravityDirection(1, 0, 0) == 1);
        resetDir();
        check("LEFT ⭐: the reset restores the direction the game gave it meanwhile", dirIs(cmc, 0, 1, 0), dirStr(cmc));

        // The next pawn can be given the address of the one held, with no other pawn met in between.
        const auto replaceHero = [&](float walk, float dx, float dy) {
            Put32(hero, Grimoire::OFF_UOBJECT_INDEX, Get32(hero, Grimoire::OFF_UOBJECT_INDEX) + 1000);
            PutF(cmc, kWalk, walk);
            setDir(cmc, dx, dy, 0);
        };
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
        setDir(cmc, 0, 0, -1);
        check("SAMEADDR: held", SetMultiplier(W, 2.0) == 1 && SetGravityDirection(1, 0, 0) == 1);
        replaceHero(500.0f, 0, 1);
        check("SAMEADDR: a Set meets the new pawn", SetMultiplier(W, 2.0) == 1 && SetGravityDirection(1, 0, 0) == 1);
        GetKnob(W, k);
        check("SAMEADDR ⭐: it is held from its own 500", k.base == 500.0 && GetF(cmc, kWalk) == 1000.0f, num(k.base));
        replaceHero(400.0f, 0, -1);
        g_initInProgress.store(false);
        check("SAMEADDR ⭐: the worker meets the next one, from its own 400",
              waitFor([&] { return GetF(cmc, kWalk) != 400.0f && dirIs(cmc, 1, 0, 0); }, 3000) && GetF(cmc, kWalk) == 800.0f);
        g_initInProgress.store(true);
        settle();
        resetDir();
        check("SAMEADDR ⭐: ...and the reset restores its own direction", dirIs(cmc, 0, -1, 0), dirStr(cmc));
        check("SAMEADDR: a direction again", SetGravityDirection(1, 0, 0) == 1);
        replaceHero(300.0f, 0, 1);
        reset(W);
        resetDir();
        check("SAMEADDR ⭐: a reset leaves a pawn that was never written alone",
              GetF(cmc, kWalk) == 300.0f && dirIs(cmc, 0, 1, 0), num(GetF(cmc, kWalk)) + " " + dirStr(cmc));
        Put32(hero, Grimoire::OFF_UOBJECT_INDEX, oldIndex);
        setDir(cmc, 0, 0, -1);

        // A long session meets more pawns than a hold remembers.
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
        bool ok = meet(hero, 2.0) == 1;
        for (int i = 0; i < 70; ++i) {
            const uintptr_t mount = mkHero("BP_Mount_C_0", "CharMoveComp_M", cCmc, 500.0f).first;
            ok = ok && meet(mount, 2.0) == 1 && meet(hero, 2.0) == 1;
        }
        GetKnob(W, k);
        check("MANY ⭐: the pawn the player keeps coming back to is not the one forgotten",
              ok && k.base == 600.0 && GetF(cmc, kWalk) == 1200.0f, num(GetF(cmc, kWalk)) + " base " + num(k.base));
        reset(W);
        g_initInProgress.store(false);
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
    }

    {   blk("OWNERGAP - a reset before the worker has met a new pawn leaves that pawn as the game set it");
        check("OWNERGAP: walk held x2", SetMultiplier(W, 2.0) == 1);
        check("OWNERGAP: direction held", SetGravityDirection(1, 0, 0) == 1);
        g_initInProgress.store(true);
        settle();
        const auto [hero4, cmc4] = mkHero("BP_Hero_C_4", "CharMoveComp_4", cCmc, 500.0f);
        setDir(cmc4, 0.0f, 1.0f, 0.0f);
        PutP(pc, kPawnPtr, hero4);
        int32_t rc = ResetKnob(W);
        check("OWNERGAP ⭐: the new pawn keeps its own 500, not the old pawn's base 600", rc == MR_OK && GetF(cmc4, kWalk) == 500.0f,
              num(GetF(cmc4, kWalk)));
        rc = ResetGravityDirection();
        check("OWNERGAP ⭐: ...and its own direction, not the old pawn's default", rc == MR_OK && dirIs(cmc4, 0, 1, 0), dirStr(cmc4));
        Snapshot s;
        GetSnapshot(s);
        check("OWNERGAP: both holds released", !s.knobs[W].active && !s.gravDir.active);
        g_initInProgress.store(false);
        PutP(pc, kPawnPtr, hero);
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
    }

    {   blk("GRAVDIR - the direction is normalized, held, and restored; (0,0,0) is off");
        int32_t rc = SetGravityDirection(3, 4, 0);
        check("GRAVDIR: answers 1 (held)", rc == 1, num(rc));
        check("GRAVDIR ⭐: (3,4,0) is written as the unit vector (0.6,0.8,0)", dirIs(cmc, 0.6f, 0.8f, 0.0f), dirStr(cmc));
        check("GRAVDIR: the knobs and the field after it are untouched",
              Get32(cmc, kAfterDir) == 0x5A5A5A5A && GetF(cmc, kJump) == 420.0f && Get32(cmc, kAfterKnobs) == 0x5A5A5A5A);
        GravDirInfo gd;
        rc = GetGravityDirection(gd);
        check("GRAVDIR: GetGravityDirection reads it, held", rc == MR_OK && gd.resolved && gd.active
              && std::fabs(gd.x - 0.6) < 1e-6 && gd.fieldOffset == kGravDir && gd.ownerAddr == cmc);
        setDir(cmc, 0, 0, -1);   // the game writes its own
        check("GRAVDIR: the worker re-asserts it", waitFor([&] { return dirIs(cmc, 0.6f, 0.8f, 0.0f); }, 3000), dirStr(cmc));
        rc = SetGravityDirection(0, 0, 1);
        check("GRAVDIR: a new direction on the same pawn", rc == 1 && dirIs(cmc, 0, 0, 1));
        rc = SetGravityDirection(0, 0, 0);
        check("GRAVDIR ⭐: (0,0,0) is off -- answers 0 and restores the captured (0,0,-1), not the held one",
              rc == 0 && dirIs(cmc, 0, 0, -1), num(rc) + " / " + dirStr(cmc));
        GetGravityDirection(gd);
        check("GRAVDIR: ...released", !gd.active);
        setDir(cmc, 0, 1, 0);
        rc = SetGravityDirection(0, 0, 0);
        check("GRAVDIR: off when nothing is held -- 0, nothing written", rc == 0 && dirIs(cmc, 0, 1, 0));
        setDir(cmc, 0, 0, -1);
        rc = SetGravityDirection(1e-7, 0, 0);
        check("GRAVDIR: a direction too short to normalize is taken as straight down", rc == 1 && dirIs(cmc, 0, 0, -1), dirStr(cmc));
        resetDir();

        const double bad[] = { kNaN, kInf, -kInf };
        const char* badName[] = { "NaN", "+inf", "-inf" };
        for (int i = 0; i < 3; ++i) {
            rc = SetGravityDirection(1, bad[i], 0);
            GetGravityDirection(gd);
            check((std::string("GRAVDIR ⭐: a component ") + badName[i] + " -- MR_ERR_REFLECT, nothing written or held").c_str(),
                  rc == MR_ERR_REFLECT && dirIs(cmc, 0, 0, -1) && !gd.active, num(rc) + " / " + dirStr(cmc));
        }
        check("GRAVDIR: held again", SetGravityDirection(1, 0, 0) == 1);
        rc = SetGravityDirection(kNaN, 0, 0);
        GetGravityDirection(gd);
        check("GRAVDIR ⭐: a NaN on a held direction is refused and the hold is unchanged",
              rc == MR_ERR_REFLECT && gd.active && dirIs(cmc, 1, 0, 0), num(rc) + " / " + dirStr(cmc));
        resetDir();
        check("GRAVDIR: the reset restores (0,0,-1)", dirIs(cmc, 0, 0, -1), dirStr(cmc));

        const auto [hero5, cmc5] = mkHero("BP_Hero_C_5", "CharMoveComp_5", cCmc, 600.0f);
        setDir(cmc5, 0, 1, 0);
        check("GRAVDIR: held (1,0,0)", SetGravityDirection(1, 0, 0) == 1);
        PutP(pc, kPawnPtr, hero5);
        check("GRAVDIR: a respawned pawn is held", waitFor([&] { return dirIs(cmc5, 1, 0, 0); }, 3000), dirStr(cmc5));
        resetDir();
        check("GRAVDIR ⭐: ...and its own (0,1,0) restored", dirIs(cmc5, 0, 1, 0), dirStr(cmc5));
        PutP(pc, kPawnPtr, hero);

        const uintptr_t old = Obj(cCmcPre53, "CharacterMovementComponentPre53_0");
        resetCmc(old, 600.0f, 1.0f, 420.0f);
        PutP(hero, kCmcPtr, old);
        rc = SetGravityDirection(1, 0, 0);
        check("GRAVDIR: before 5.3 (no GravityDirection) -- MR_ERR_REFLECT, nothing written", rc == MR_ERR_REFLECT
              && dirIs(old, 0, 0, -1), num(rc));
        Snapshot s;
        GetSnapshot(s);
        check("GRAVDIR: ...the snapshot has the knobs and no direction", s.code == MR_OK && s.knobs[W].resolved && !s.gravDir.resolved);

        // [LAUFEN-GRAVDIR-TYPE] The exact name is taken whatever its type, and the width of the write follows the size.
        for (const uintptr_t cls : { cCmcOddDir, cCmcPtrDir }) {
            const uintptr_t odd = Obj(cls, cls == cCmcOddDir ? "OddDirMovementComponent_0" : "PtrDirMovementComponent_0");
            resetCmc(odd, 600.0f, 1.0f, 420.0f);
            PutP(hero, kCmcPtr, odd);
            rc = SetGravityDirection(1, 0, 0);
            GetGravityDirection(gd);
            check(cls == cCmcOddDir ? "GRAVDIR: a GravityDirection of four parts is none -- MR_ERR_REFLECT, nothing written"
                                    : "GRAVDIR: a GravityDirection that is a pointer is none -- MR_ERR_REFLECT, nothing written",
                  rc == MR_ERR_REFLECT && !gd.active && dirIs(odd, 0, 0, -1), num(rc) + " / " + dirStr(odd));
            resetDir();
        }
        PutP(hero, kCmcPtr, cmc);
    }

    {   blk("LWC - a double knob and a double vector are read and written at their width");
        const uintptr_t m = Obj(cCmcLwc, "CharacterMovementComponentLWC_0");
        PutD(m, kWalkD, 600.0); PutF(m, kGrav, 1.0f); PutF(m, kJump, 420.0f);
        PutD(m, kGravDirD, 0.0); PutD(m, kGravDirD + 8, 0.0); PutD(m, kGravDirD + 16, -1.0); Put32(m, kAfterDirD, 0x5A5A5A5A);
        PutP(hero, kCmcPtr, m);
        int32_t rc = SetMultiplier(W, 1.5);
        check("LWC ⭐: the double walk speed is written x1.5 as a double", rc == 1 && GetD(m, kWalkD) == 900.0 && GetF(m, kGrav) == 1.0f,
              num(GetD(m, kWalkD)));
        rc = SetGravityDirection(0, 3, 4);
        check("LWC ⭐: the direction is written as three doubles", rc == 1 && GetD(m, kGravDirD) == 0.0
              && std::fabs(GetD(m, kGravDirD + 8) - 0.6) < 1e-12 && std::fabs(GetD(m, kGravDirD + 16) - 0.8) < 1e-12
              && Get32(m, kAfterDirD) == 0x5A5A5A5A, num(GetD(m, kGravDirD + 8)));
        GravDirInfo gd;
        GetGravityDirection(gd);
        check("LWC: ...and read as doubles", gd.resolved && std::fabs(gd.z - 0.8) < 1e-12);
        reset(W);
        resetDir();
        check("LWC: both restored", GetD(m, kWalkD) == 600.0 && GetD(m, kGravDirD + 16) == -1.0);
        PutP(hero, kCmcPtr, cmc);
    }

    {   blk("SNAPSHOT - a held override still reads as held while the pawn is gone");
        check("SNAPSHOT: walk held", SetMultiplier(W, 2.0) == 1);
        check("SNAPSHOT: direction held", SetGravityDirection(1, 0, 0) == 1);
        check("SNAPSHOT: jump held", SetMultiplier(J, 2.0) == 1);
        PutP(pc, kPawnPtr, 0);
        Snapshot s;
        GetSnapshot(s);   // the same reply object, filled again below while nothing resolves
        PutP(pc, kPawnPtr, hero);
        GetSnapshot(s);
        PutP(pc, kPawnPtr, 0);
        int32_t rc = GetSnapshot(s);
        check("SNAPSHOT: no pawn -- MR_ERR_NO_PAWN and no component", rc == MR_ERR_NO_PAWN && s.code == MR_ERR_NO_PAWN && !s.hasCmc
              && s.cmcAddr == 0, num(rc));
        check("SNAPSHOT: the knob still reads as held, with its multiplier and base",
              s.knobs[W].active && s.knobs[W].multiplier == 2.0 && s.knobs[W].base == 600.0 && !s.knobs[W].resolved);
        check("SNAPSHOT ⭐: ...and so does the direction", s.gravDir.active && !s.gravDir.resolved);
        check("SNAPSHOT: ...and every other held knob", s.knobs[J].active && s.knobs[J].multiplier == 2.0 && s.knobs[J].base == 420.0);
        KnobInfo k;
        GetKnob(GR, k);
        rc = GetKnob(W, k);
        check("SNAPSHOT: GetKnob answers why and still says held", rc == MR_ERR_NO_PAWN && k.active && k.multiplier == 2.0 && k.base == 600.0 && !k.resolved
              && k.ownerAddr == 0, num(rc));
        GravDirInfo gd;
        rc = GetGravityDirection(gd);
        check("SNAPSHOT: GetGravityDirection too", rc == MR_ERR_NO_PAWN && gd.active && !gd.resolved);
        PutP(pc, kPawnPtr, hero);
        reset(W);
        reset(J);
        resetDir();
    }

    {   blk("INACTIVE - while one override is held, the knobs and the direction not held are the game's");
        check("INACTIVE: walk held", SetMultiplier(W, 2.0) == 1);
        const size_t w0 = warnCount();
        PutF(cmc, kJump, 500.0f);
        PutF(cmc, kGrav, 0.5f);
        setDir(cmc, 0, 1, 0);
        settle();
        check("INACTIVE ⭐: the game's jump, gravity scale and direction are left alone",
              GetF(cmc, kJump) == 500.0f && GetF(cmc, kGrav) == 0.5f && dirIs(cmc, 0, 1, 0) && warnsSince(w0, "re-asserted knob(s)") == 0,
              num(GetF(cmc, kJump)) + " / " + num(GetF(cmc, kGrav)) + " / " + dirStr(cmc));
        PutF(cmc, kJump, 450.0f);   // a second change, after the worker has seen the first
        PutF(cmc, kGrav, 0.75f);
        settle();
        check("INACTIVE ⭐: ...and a second change too -- nothing holds the first one",
              GetF(cmc, kJump) == 450.0f && GetF(cmc, kGrav) == 0.75f && warnsSince(w0, "re-asserted knob(s)") == 0,
              num(GetF(cmc, kJump)) + " / " + num(GetF(cmc, kGrav)));
        reset(W);
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
    }

    {   blk("EACH - every knob is re-asserted, and keeps the worker alive on its own");
        check("EACH: jump held x2", SetMultiplier(J, 2.0) == 1 && GetF(cmc, kJump) == 840.0f);
        check("EACH: gravity scale held x0.5", SetMultiplier(GR, 0.5) == 1 && GetF(cmc, kGrav) == 0.5f);
        PutF(cmc, kJump, 420.0f);
        PutF(cmc, kGrav, 1.0f);
        check("EACH ⭐: the jump velocity is re-asserted", waitFor([&] { return GetF(cmc, kJump) == 840.0f; }, 3000), num(GetF(cmc, kJump)));
        check("EACH ⭐: the gravity scale is re-asserted", waitFor([&] { return GetF(cmc, kGrav) == 0.5f; }, 3000), num(GetF(cmc, kGrav)));
        check("EACH: walk held beside them", SetMultiplier(W, 2.0) == 1);
        reset(W);
        PutF(cmc, kJump, 420.0f);
        check("EACH ⭐: resetting the walk speed leaves the worker to the jump", waitFor([&] { return GetF(cmc, kJump) == 840.0f; }, 3000),
              num(GetF(cmc, kJump)));
        reset(J);
        reset(GR);
        check("EACH: both restored", GetF(cmc, kJump) == 420.0f && GetF(cmc, kGrav) == 1.0f);
    }

    {   blk("PAWNGONE - a reset while the pawn is gone (a menu, a load) still releases the hold");
        check("PAWNGONE: walk held", SetMultiplier(W, 2.0) == 1);
        check("PAWNGONE: direction held", SetGravityDirection(1, 0, 0) == 1);
        PutP(pc, kPawnPtr, 0);
        int32_t rc = ResetKnob(W);
        KnobInfo k;
        GetKnob(W, k);
        check("PAWNGONE ⭐: ResetKnob answers MR_OK and the knob is released", rc == MR_OK && !k.active && k.multiplier == 1.0, num(rc));
        rc = ResetGravityDirection();
        GravDirInfo gd;
        GetGravityDirection(gd);
        check("PAWNGONE ⭐: ResetGravityDirection too", rc == MR_OK && !gd.active, num(rc));
        PutP(pc, kPawnPtr, hero);
        PutF(cmc, kWalk, 600.0f);
        setDir(cmc, 0, 0, -1);
        settle();
        check("PAWNGONE: the pawn back is not held again", GetF(cmc, kWalk) == 600.0f && dirIs(cmc, 0, 0, -1));
    }

    {   blk("REFUSED - a Set refused on a held knob changes nothing of the hold");
        check("REFUSED: walk held x2", SetMultiplier(W, 2.0) == 1);
        g_initInProgress.store(true);   // the worker does not tick
        settle();
        PutF(cmc, kWalk, 0.0f);         // a cutscene parks it at 0
        const int32_t rc = SetMultiplier(W, 3.0);
        KnobInfo k;
        GetKnob(W, k);
        check("REFUSED ⭐: refused (the field reads 0), and the hold stays x2 of 600",
              rc == MR_ERR_REFLECT && k.active && k.multiplier == 2.0 && k.base == 600.0 && GetF(cmc, kWalk) == 0.0f,
              num(rc) + " / x" + num(k.multiplier));
        g_initInProgress.store(false);
        check("REFUSED: the worker holds 1200 again", waitFor([&] { return GetF(cmc, kWalk) == 1200.0f; }, 3000), num(GetF(cmc, kWalk)));
        reset(W);
    }

    {   blk("DIRGAP - a direction Set that meets a new pawn first takes ITS default");
        check("DIRGAP: held (1,0,0)", SetGravityDirection(1, 0, 0) == 1);
        g_initInProgress.store(true);
        settle();
        const auto [hero6, cmc6] = mkHero("BP_Hero_C_6", "CharMoveComp_6", cCmc, 600.0f);
        setDir(cmc6, 0, 1, 0);
        PutP(pc, kPawnPtr, hero6);
        check("DIRGAP: set (0,0,1) on the new pawn", SetGravityDirection(0, 0, 1) == 1 && dirIs(cmc6, 0, 0, 1));
        resetDir();
        check("DIRGAP ⭐: the reset restores the new pawn's own (0,1,0)", dirIs(cmc6, 0, 1, 0), dirStr(cmc6));
        g_initInProgress.store(false);
        PutP(pc, kPawnPtr, hero);
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
    }

    {   blk("DIRTOL - a direction is re-asserted past a small tolerance, and not rewritten inside it");
        check("DIRTOL: held (0,1,0)", SetGravityDirection(0, 1, 0) == 1);
        setDir(cmc, 0.0f, 0.94f, -0.34f);   // about 20 degrees off
        check("DIRTOL ⭐: a 20-degree turn is re-asserted", waitFor([&] { return dirIs(cmc, 0, 1, 0); }, 3000), dirStr(cmc));
        settle();   // the tick logs its drift after the write the wait above saw land
        const size_t w0 = warnCount();
        settle();
        check("DIRTOL: a held direction the game leaves alone is not rewritten", warnsSince(w0, "re-asserted knob(s)") == 0);
        setDir(cmc, 0.0005f, 1.0f, 0.0f);   // squared distance 2.5e-7, inside 1e-6
        settle();
        check("DIRTOL: inside the tolerance -- left alone", GetF(cmc, kGravDir) == 0.0005f && warnsSince(w0, "re-asserted knob(s)") == 0,
              dirStr(cmc));
        resetDir();
        check("DIRTOL: restored", dirIs(cmc, 0, 0, -1), dirStr(cmc));
    }

    {   blk("RESPAWNBAD - a respawned pawn that reads negative or infinite keeps the old base");
        const float badBase[] = { -5.0f, std::numeric_limits<float>::infinity() };
        const char* badName[] = { "-5", "+inf" };
        for (int i = 0; i < 2; ++i) {
            PutP(pc, kPawnPtr, hero);
            PutF(cmc, kWalk, 600.0f);
            check("RESPAWNBAD: held x2", SetMultiplier(W, 2.0) == 1);
            const auto [h, m] = mkHero(i == 0 ? "BP_Hero_C_Neg" : "BP_Hero_C_Inf", i == 0 ? "CharMoveComp_Neg" : "CharMoveComp_Inf", cCmc, 600.0f);
            PutF(m, kWalk, badBase[i]);
            PutP(pc, kPawnPtr, h);
            check((std::string("RESPAWNBAD ⭐: a pawn reading ") + badName[i] + " is held at the old base x2 (1200)").c_str(),
                  waitFor([&] { return GetF(m, kWalk) == 1200.0f; }, 3000), num(GetF(m, kWalk)));
            reset(W);
            check((std::string("RESPAWNBAD: ...and restored to 600, a base it can use") ).c_str(), GetF(m, kWalk) == 600.0f, num(GetF(m, kWalk)));
        }
        PutP(pc, kPawnPtr, hero);
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
    }

    {   blk("DIRBASE - a captured direction that is no direction is replaced by straight down");
        const float nanF = std::numeric_limits<float>::quiet_NaN();
        const float infF = std::numeric_limits<float>::infinity();
        const float badDir[][3] = { { 0, 0, 0 }, { nanF, 0, -1 }, { infF, 0, -1 } };
        const char* badName[] = { "(0,0,0)", "(NaN,0,-1)", "(inf,0,-1)" };
        for (int i = 0; i < 3; ++i) {
            setDir(cmc, badDir[i][0], badDir[i][1], badDir[i][2]);
            const size_t w0 = warnCount();
            check((std::string("DIRBASE: held over ") + badName[i]).c_str(), SetGravityDirection(1, 0, 0) == 1 && dirIs(cmc, 1, 0, 0));
            check((std::string("DIRBASE: ...the log says ") + badName[i] + " is not a usable default").c_str(),
                  warnsSince(w0, "not a usable default") == 1);
            resetDir();
            check((std::string("DIRBASE ⭐: the reset over ") + badName[i] + " restores (0,0,-1)").c_str(), dirIs(cmc, 0, 0, -1), dirStr(cmc));
        }
        check("DIRBASE: held (1,0,0) over (0,0,-1)", SetGravityDirection(1, 0, 0) == 1);
        const auto [h, m] = mkHero("BP_Hero_C_ZeroDir", "CharMoveComp_ZeroDir", cCmc, 600.0f);
        setDir(m, 0, 0, 0);
        PutP(pc, kPawnPtr, h);
        check("DIRBASE: a respawned pawn reading (0,0,0) is held", waitFor([&] { return dirIs(m, 1, 0, 0); }, 3000), dirStr(m));
        resetDir();
        check("DIRBASE ⭐: ...and its reset restores the old default (0,0,-1), not (0,0,0)", dirIs(m, 0, 0, -1), dirStr(m));
        PutP(pc, kPawnPtr, hero);
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
    }

    {   blk("LIFETIME - one worker for every override; the last reset ends it");
        const std::vector<DWORD> before = threadIds();
        check("LIFETIME: walk held", SetMultiplier(W, 2.0) == 1);
        check("LIFETIME: direction held", SetGravityDirection(0, 1, 0) == 1);
        check("LIFETIME: jump held", SetMultiplier(J, 2.0) == 1);
        const std::vector<DWORD> worker = newThreads(before);
        check("LIFETIME: one worker thread", worker.size() == 1, num(static_cast<double>(worker.size())));
        reset(W);
        reset(J);
        check("LIFETIME: ...still running for the direction", !worker.empty() && !threadsEnded(worker));
        setDir(cmc, 0, 0, -1);
        check("LIFETIME: ...which it still holds", waitFor([&] { return dirIs(cmc, 0, 1, 0); }, 3000));
        resetDir();
        check("LIFETIME ⭐: the last reset ends the worker before it returns", !worker.empty() && threadsEnded(worker));
        const std::vector<DWORD> before2 = threadIds();
        check("LIFETIME: direction held alone", SetGravityDirection(0, 1, 0) == 1);
        const std::vector<DWORD> worker2 = newThreads(before2);
        check("LIFETIME: walk held beside it", SetMultiplier(W, 2.0) == 1);
        resetDir();
        check("LIFETIME: the direction's reset leaves the worker to the walk speed", !worker2.empty() && !threadsEnded(worker2));
        reset(W);
        check("LIFETIME: ...whose reset ends it", !worker2.empty() && threadsEnded(worker2));
    }

    {   blk("WRITEFAIL - a write that fails keeps the hold and says so; the worker lands it once it can");
        constexpr size_t kBytes = 0x10000;
        HANDLE sec = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, static_cast<DWORD>(kBytes), nullptr);
        const uintptr_t rw = sec ? reinterpret_cast<uintptr_t>(MapViewOfFile(sec, FILE_MAP_WRITE, 0, 0, kBytes)) : 0;
        const uintptr_t ro = sec ? reinterpret_cast<uintptr_t>(MapViewOfFile(sec, FILE_MAP_READ, 0, 0, kBytes)) : 0;
        check("WRITEFAIL: the fixture's two views of one section", rw && ro);
        if (rw && ro) {
            InitObj(rw, cCmc, "CharMoveComp_RO");
            resetCmc(rw, 600.0f, 1.0f, 420.0f);
            PutP(hero, kCmcPtr, ro);
            const size_t wf0 = warnCount();
            int32_t rc = SetMultiplier(W, 2.0);
            check("WRITEFAIL ⭐: a knob write that fails answers MR_ERR_WRITE", rc == MR_ERR_WRITE, num(rc));
            KnobInfo k;
            GetKnob(W, k);
            check("WRITEFAIL ⭐: ...and the knob stays held, for the worker to retry", k.active && k.multiplier == 2.0 && k.base == 600.0);
            rc = SetGravityDirection(1, 0, 0);
            check("WRITEFAIL: a direction write that fails answers MR_ERR_WRITE and stays held", rc == MR_ERR_WRITE);
            settle();
            check("WRITEFAIL: a re-assert that cannot land is not logged as re-asserted", warnsSince(wf0, "re-asserted knob(s)") == 0);
            PutP(hero, kCmcPtr, rw);   // the same component through a view that takes the write; the pawn is the same
            check("WRITEFAIL ⭐: the worker's retry lands", waitFor([&] { return GetF(rw, kWalk) == 1200.0f && dirIs(rw, 1, 0, 0); }, 3000),
                  num(GetF(rw, kWalk)));
            PutP(hero, kCmcPtr, ro);
            const size_t w0 = warnCount();
            rc = ResetKnob(W);
            check("WRITEFAIL ⭐: a reset whose restore fails still answers MR_OK", rc == MR_OK, num(rc));
            GetKnob(W, k);
            check("WRITEFAIL: ...the knob is released", !k.active && k.multiplier == 1.0);
            check("WRITEFAIL: ...and the log says the restore did not land", warnsSince(w0, "restore write of base") == 1);
            rc = ResetGravityDirection();
            check("WRITEFAIL: the direction's failed restore -- MR_OK, and said", rc == MR_OK && warnsSince(w0, "gravity dir reset -- the restore write FAILED") == 1);
            PutF(rw, kWalk, 200.0f);
            settle();
            check("WRITEFAIL: nothing re-asserts after it", GetF(rw, kWalk) == 200.0f);
            PutP(hero, kCmcPtr, cmc);
        }
        if (ro) UnmapViewOfFile(reinterpret_cast<void*>(ro));
        if (rw) UnmapViewOfFile(reinterpret_cast<void*>(rw));
        if (sec) CloseHandle(sec);
    }

    {   blk("SHUTDOWN - no worker is started once teardown has begun; StopWorker is safe to repeat");
        Tot::RequestShutdown();
        int32_t rc = SetMultiplier(W, 2.0);
        const int32_t rcDir = SetGravityDirection(1, 0, 0);
        Snapshot s;
        GetSnapshot(s);
        check("SHUTDOWN ⭐: a Set is refused, writes nothing and holds nothing -- nothing would re-assert it",
              rc == MR_ERR_NOT_INIT && GetF(cmc, kWalk) == 600.0f && !s.knobs[W].active, num(rc) + " / " + num(GetF(cmc, kWalk)));
        check("SHUTDOWN ⭐: ...the gravity direction too",
              rcDir == MR_ERR_NOT_INIT && dirIs(cmc, 0, 0, -1) && !s.gravDir.active, num(rcDir) + " / " + dirStr(cmc));
        Tot::ResetShutdown();
        const std::vector<DWORD> before = threadIds();
        check("SHUTDOWN: the shutdown called off, the same hold set again", SetMultiplier(W, 2.0) == 1);
        check("SHUTDOWN ⭐: ...starts the worker the shutdown kept from starting", newThreads(before).size() == 1);
        PutF(cmc, kWalk, 600.0f);
        check("SHUTDOWN: ...which holds it", waitFor([&] { return GetF(cmc, kWalk) == 1200.0f; }, 3000));
        reset(W);

        check("SHUTDOWN: held again", SetMultiplier(W, 2.0) == 1);
        StopWorker();
        StopWorker();
        PutF(cmc, kWalk, 600.0f);
        settle();
        check("SHUTDOWN: StopWorker stops the re-assert, and a second call is harmless", GetF(cmc, kWalk) == 600.0f);
        reset(W);
    }

    // [REENABLE-HOLDS-NO-WORKER-2026-12-22]
    {   blk("RELEASE - a shutdown puts every override back and leaves nothing listed; a restart holds again");
        resetCmc(cmc, 600.0f, 1.0f, 420.0f);
        check("setup: every override held", SetMultiplier(W, 2.0) == 1 && SetMultiplier(GR, 0.5) == 1 && SetMultiplier(J, 3.0) == 1
              && SetGravityDirection(1, 0, 0) == 1);
        Tot::RequestShutdown();
        Shutdown();
        check("RELEASE ⭐: every value the pawn had is back",
              GetF(cmc, kWalk) == 600.0f && GetF(cmc, kGrav) == 1.0f && GetF(cmc, kJump) == 420.0f && dirIs(cmc, 0, 0, -1),
              num(GetF(cmc, kWalk)) + " / " + num(GetF(cmc, kGrav)) + " / " + num(GetF(cmc, kJump)) + " / " + dirStr(cmc));
        Snapshot s;
        GetSnapshot(s);
        check("RELEASE ⭐: nothing is listed as held",
              !s.knobs[W].active && !s.knobs[GR].active && !s.knobs[J].active && !s.gravDir.active && s.knobs[W].multiplier == 1.0);
        Shutdown();
        check("RELEASE: a second call is harmless", GetF(cmc, kWalk) == 600.0f);
        Sleep(3 * Grimoire::MOVE_REASSERT_MS);   // long enough for a worker nobody joined to end by itself
        Tot::ResetShutdown();
        check("RELEASE ⭐: after a restart 2x is twice the natural speed, not twice the forced one",
              SetMultiplier(W, 2.0) == 1 && GetF(cmc, kWalk) == 1200.0f, num(GetF(cmc, kWalk)));
        PutF(cmc, kWalk, 600.0f);
        check("RELEASE ⭐: ...and is re-asserted", waitFor([&] { return GetF(cmc, kWalk) == 1200.0f; }, 3000));
        reset(W);

        PutP(world, kOgi, 0);
        check("setup: held on a pawn only the object array gives", SetMultiplier(W, 2.0) == 1 && GetF(cmcScanned, kWalk) == 1400.0f);
        Tot::RequestShutdown();
        Shutdown();
        check("RELEASE ⭐: the shutdown flag does not cut the walk that finds it", GetF(cmcScanned, kWalk) == 700.0f,
              num(GetF(cmcScanned, kWalk)));
        Tot::ResetShutdown();
        check("setup: held again", SetMultiplier(W, 2.0) == 1 && SetGravityDirection(1, 0, 0) == 1);
        Tot::RequestShutdown();
        check("RELEASE ⭐: a Reset that lands during a shutdown puts it back too",
              ResetKnob(W) == MR_OK && GetF(cmcScanned, kWalk) == 700.0f, num(GetF(cmcScanned, kWalk)));
        check("RELEASE ⭐: ...the gravity direction as well", ResetGravityDirection() == MR_OK && dirIs(cmcScanned, 0, 0, -1),
              dirStr(cmcScanned));
        Tot::ResetShutdown();
        PutP(world, kOgi, gi);

        check("setup: held", SetMultiplier(W, 2.0) == 1);
        g_initInProgress.store(true);
        Tot::RequestShutdown();
        Shutdown();
        g_initInProgress.store(false);
        GetSnapshot(s);
        check("RELEASE ⭐: while a scan moves the offsets nothing is written, and the hold ends all the same",
              GetF(cmc, kWalk) == 1200.0f && !s.knobs[W].active, num(GetF(cmc, kWalk)));
        Tot::ResetShutdown();
        PutF(cmc, kWalk, 600.0f);
    }

    {   blk("CLEAN - a reset that works warns of nothing, and an answer is filled whole");
        { std::lock_guard<std::mutex> lk(g_logMu); g_warns.clear(); }
        check("setup: held", SetMultiplier(W, 2.0) == 1 && SetGravityDirection(1, 0, 0) == 1);
        reset(W); resetDir();
        size_t warned;
        { std::lock_guard<std::mutex> lk(g_logMu); warned = g_warns.size(); }
        check("CLEAN ⭐: put back, with no warning that it was not", GetF(cmc, kWalk) == 600.0f && dirIs(cmc, 0, 0, -1) && warned == 0,
              num(static_cast<double>(warned)));
        g_cachedGWorld = 0;
        Snapshot s;
        s.hasCmc = true; s.cmcAddr = 7; s.knobs[W].resolved = true; s.gravDir.resolved = true;
        check("CLEAN: a snapshot keeps nothing of what the caller had in it", GetSnapshot(s) == MR_ERR_NOT_INIT && !s.hasCmc && s.cmcAddr == 0
              && !s.knobs[W].resolved && !s.gravDir.resolved);
        GravDirInfo d;
        d.resolved = true; d.ownerAddr = 7;
        check("CLEAN: nor does the direction", GetGravityDirection(d) == MR_ERR_NOT_INIT && !d.resolved && d.ownerAddr == 0);
        KnobInfo k;
        k.resolved = true; k.ownerAddr = 7;
        check("CLEAN: nor a knob", GetKnob(W, k) == MR_ERR_NOT_INIT && !k.resolved && k.ownerAddr == 0);
        g_cachedGWorld = reinterpret_cast<uintptr_t>(&gworldSlot);
    }

    StopWorker();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
