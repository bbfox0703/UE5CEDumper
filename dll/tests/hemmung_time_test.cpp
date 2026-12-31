// hemmung_time_test.cpp
// UE5CEDumper — Time Dilation (Hemmung.cpp) over a fake world.
//
// WHY A TEST EXECUTABLE OF ITS OWN
//   Hemmung.cpp keeps file-local copies of the pawn chain (DerefWorld, ResolveLocalPC, HopThroughDebugCamera,
//   ResolvePawn) that Solitar.cpp keeps too, so it cannot join dll_core_test's single translation unit. It is compiled
//   here as its own unit and linked against ue5_testcore, the same core files built as a library.
//
// WHAT IS FAKED
//   * The world: GWorld -> PersistentLevel -> WorldSettings for the world lever, and GWorld -> OwningGameInstance ->
//     LocalPlayers[0] -> PlayerController -> Pawn for the pawn lever, built from reflection data in this process.
//     Each lever's float is declared on a base class (AWorldSettings, AActor) and the owner is a subclass, as in a game.
//   * The object array the two fallbacks walk, with a class-default object and a class merely named after
//     WorldSettings ahead of the real settings.
//   * The game: the test thread writes the held float back to another value, as a slow-mo ability would.
//   * Hemmung makes no invoke and uses no game thread, so nothing of Stark's is called.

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
#include "Hemmung.h"
#include "Serie.h"
#include "Routine.h"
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
static void settle() { Sleep(2 * Grimoire::TIME_REASSERT_MS + 3 * Grimoire::WORKER_SLEEP_SLICE_MS); }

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

// Field offsets. Each lever's float sits between two sentinels, so a write of the wrong width shows.
constexpr int kOgi = 0x30, kLevel = 0x38;                 // World
constexpr int kWsPtr = 0x30;                              // Level
constexpr int kMatinee = 0x30, kTimeDil = 0x34, kAfterTd = 0x38;   // WorldSettings (floats)
constexpr int kMatineeD = 0x40, kTimeDilD = 0x48, kAfterTdD = 0x50; // WorldSettingsLWC (doubles)
constexpr int kLocalPlayers = 0x30;                       // GameInstance
constexpr int kPcPtr = 0x30;                              // LocalPlayer
constexpr int kPawnPtr = 0x30, kAckPawn = 0x38, kPlayer = 0x40, kOrigPc = 0x48;   // controllers
constexpr int kCustomTd = 0x60, kAfterCtd = 0x64;         // Actor

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("hemmung_time_test — Time Dilation over a fake world\n");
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

    const uintptr_t cWorld = Class("World", 0, Props({ { "ObjectProperty", "OwningGameInstance", kOgi, 8 },
                                                       { "ObjectProperty", "PersistentLevel", kLevel, 8 } }), 0x40);
    const uintptr_t cLevel = Class("Level", 0, Props({ { "ObjectProperty", "WorldSettings", kWsPtr, 8 } }), 0x38);
    const uintptr_t cActor = Class("Actor", 0, Props({ { "FloatProperty", "CustomTimeDilation", kCustomTd, 4 } }), 0x68);
    // MatineeTimeDilation comes first: the exact name must win over a field that merely contains it.
    const uintptr_t cWs = Class("WorldSettings", cActor,
                                Props({ { "FloatProperty", "MatineeTimeDilation", kMatinee, 4 },
                                        { "FloatProperty", "TimeDilation", kTimeDil, 4 } }), 0x70);
    const uintptr_t cWsGame = Class("BP_GameRules_C", cWs, 0, 0x78);   // a game's subclass, named without the word
    // A large-world-coordinates build: the same two fields as doubles, on a class of their own.
    const uintptr_t cWsLwc = Class("WorldSettingsLWC", 0,
                                   Props({ { "DoubleProperty", "MatineeTimeDilation", kMatineeD, 8 },
                                           { "DoubleProperty", "TimeDilation", kTimeDilD, 8 } }), 0x58);
    const uintptr_t cWsNoField = Class("WorldSettingsBare", 0, Props({ { "FloatProperty", "KillZ", 0x30, 4 } }), 0x38);
    // Named with the word, derived from nothing that is AWorldSettings, and holding a TimeDilation of its own.
    const uintptr_t cPcgDecoy = Class("PCGWorldSettings", 0,
                                      Props({ { "FloatProperty", "TimeDilation", kTimeDil, 4 } }), 0x38);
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
    const uintptr_t cPawnBase = Class("Pawn", cActor, 0, 0x68);
    const uintptr_t cHero = Class("BP_Hero_C", cPawnBase, 0, 0x70);
    const uintptr_t cActorLwc = Class("ActorLWC", 0, Props({ { "DoubleProperty", "CustomTimeDilation", kTimeDilD, 8 } }),
                                      0x58);
    const uintptr_t cPawnBare = Class("PawnBare", 0, Props({ { "FloatProperty", "BaseEyeHeight", 0x30, 4 } }), 0x38);
    // A reflected offset that points before the object, and a field whose name contains the lever's but is no float.
    const uintptr_t cWsNegOff = Class("WorldSettingsNegOff", 0, Props({ { "FloatProperty", "TimeDilation", -8, 4 } }), 0x38);
    const uintptr_t cWsCurve = Class("WorldSettingsCurve", 0,
                                     Props({ { "ObjectProperty", "TimeDilationCurve", 0x30, 8 } }), 0x38);
    // Classes whose only candidate is not the lever's own float: a field that merely contains the name, and the
    // exact name reflected as something that is no float or double.
    const uintptr_t cWsMatOnly = Class("WorldSettingsMatineeOnly", 0,
                                       Props({ { "FloatProperty", "MatineeTimeDilation", kMatinee, 4 } }), 0x38);
    const uintptr_t cWsIntTd = Class("WorldSettingsIntTd", 0, Props({ { "IntProperty", "TimeDilation", kTimeDil, 4 } }), 0x38);
    const uintptr_t cWsByteTd = Class("WorldSettingsByteTd", 0, Props({ { "ByteProperty", "TimeDilation", kTimeDil, 1 } }), 0x38);
    const uintptr_t cWsOddSize = Class("WorldSettingsOddSize", 0, Props({ { "FloatProperty", "TimeDilation", kTimeDil, 2 } }), 0x38);
    const uintptr_t cPawnNear = Class("PawnNearName", 0,
                                      Props({ { "FloatProperty", "CustomTimeDilationScale", kCustomTd, 4 } }), 0x68);
    // A controller whose class has a Pawn and no AcknowledgedPawn.
    const uintptr_t cPcNoAck = Class("PlayerControllerNoAck", 0, Props({ { "ObjectProperty", "Pawn", kPawnPtr, 8 },
                                                                     { "ObjectProperty", "Player", kPlayer, 8 } }), 0x48);

    // ── the world ───────────────────────────────────────────────────────────────────────────────────────────────
    const uintptr_t world = Obj(cWorld, "World_0");
    const uintptr_t level = Obj(cLevel, "PersistentLevel");
    const uintptr_t ws = Obj(cWs, "WorldSettings_0");
    const uintptr_t gi = Obj(cGi, "GameInstance_0");
    const uintptr_t lp = Obj(cLp, "LocalPlayer_0");
    const uintptr_t pc = Obj(cPc, "PlayerController_0");
    const uintptr_t hero = Obj(cHero, "BP_Hero_C_0");
    const uintptr_t lpArray = Blob(0x10);
    PutP(world, kOgi, gi);
    PutP(world, kLevel, level);
    PutP(level, kWsPtr, ws);
    PutP(lpArray, 0, lp);
    PutP(gi, kLocalPlayers, lpArray); Put32(gi, kLocalPlayers + 8, 1); Put32(gi, kLocalPlayers + 12, 1);
    PutP(lp, kPcPtr, pc);
    PutP(pc, kPawnPtr, hero);
    PutP(pc, kPlayer, lp);
    auto resetWs = [&](uintptr_t o, float td) {
        PutF(o, kMatinee, 1.0f); PutF(o, kTimeDil, td); Put32(o, kAfterTd, 0x5A5A5A5A);
    };
    auto resetPawn = [&](uintptr_t o, float td) { PutF(o, kCustomTd, td); Put32(o, kAfterCtd, 0x5A5A5A5A); };
    resetWs(ws, 1.0f);
    resetPawn(hero, 1.0f);
    static uintptr_t gworldSlot = 0;
    gworldSlot = world;

    // The object array: templates and a look-alike class ahead of everything a fallback should take.
    const uintptr_t wsCdo = Obj(cWs, "Default__WorldSettings", Grimoire::RF_CLASS_DEFAULT_OBJECT);
    const uintptr_t pcgDecoy = Obj(cPcgDecoy, "PCGWorldSettings_0");
    const uintptr_t wsScanned = Obj(cWsGame, "BP_GameRules_C_0");
    const uintptr_t pcCdo = Obj(cPc, "Default__PlayerController", Grimoire::RF_CLASS_DEFAULT_OBJECT);
    const uintptr_t pcScanned = Obj(cPc, "PlayerController_7");
    const uintptr_t heroScanned = Obj(cHero, "BP_Hero_C_7");
    resetWs(wsCdo, 1.0f); resetWs(pcgDecoy, 1.0f); resetWs(wsScanned, 1.0f);
    PutP(pcCdo, kPlayer, lp);   // a template holding a LocalPlayer: the scan must still pass over it
    PutP(pcCdo, kPawnPtr, hero);
    PutP(pcScanned, kPlayer, lp);
    PutP(pcScanned, kPawnPtr, heroScanned);
    resetPawn(heroScanned, 1.0f);
    const std::vector<uintptr_t> fullPool = { wsCdo, pcgDecoy, wsScanned, pcCdo, pcScanned };
    Pool(fullPool);

    using namespace Hemmung;
    constexpr int G = DIL_GLOBAL, P = DIL_PAWN;
    auto reset = [](int t) { const int32_t rc = ResetDilation(t); check("(cleanup) Reset answers TR_OK", rc == TR_OK, num(rc)); };

    {   blk("INIT - no GWorld: every entry point refuses, and nothing is held");
        g_cachedGWorld = 0;
        DilationInfo d;
        check("INIT: Get without GWorld -- TR_ERR_NOT_INIT", GetDilation(G, d) == TR_ERR_NOT_INIT);
        check("INIT: ...and the reply says unresolved", !d.resolved);
        check("INIT: Set without GWorld -- TR_ERR_NOT_INIT", SetDilation(G, 0.5) == TR_ERR_NOT_INIT);
        Snapshot s;
        check("INIT: a snapshot without GWorld carries TR_ERR_NOT_INIT", GetSnapshot(s) == TR_ERR_NOT_INIT && s.code == TR_ERR_NOT_INIT);
        check("INIT: ...and nothing became active", !s.dils[G].active && !s.dils[P].active);
        g_cachedGWorld = reinterpret_cast<uintptr_t>(&gworldSlot);
        check("INIT: the refused Set wrote nothing", GetF(ws, kTimeDil) == 1.0f);
    }

    {   blk("ARGS - a target outside the two levers is refused by every entry point");
        DilationInfo d;
        for (int t : { -1, static_cast<int>(DIL_COUNT), 7 }) {
            const std::string tn = num(t);
            check(("ARGS: Get(" + tn + ") -- TR_ERR_REFLECT").c_str(), GetDilation(t, d) == TR_ERR_REFLECT);
            check(("ARGS: Set(" + tn + ") -- TR_ERR_REFLECT").c_str(), SetDilation(t, 0.5) == TR_ERR_REFLECT);
            check(("ARGS: Reset(" + tn + ") -- TR_ERR_REFLECT").c_str(), ResetDilation(t) == TR_ERR_REFLECT);
        }
        check("ARGS: nothing was written", GetF(ws, kTimeDil) == 1.0f && GetF(hero, kCustomTd) == 1.0f);
    }

    {   blk("CHAIN - each lever resolves its owner and its own float by reflection");
        DilationInfo d;
        int32_t rc = GetDilation(G, d);
        check("CHAIN: world lever -- TR_OK", rc == TR_OK, num(rc));
        check("CHAIN: ...the owner is the persistent level's WorldSettings", d.ownerAddr == ws, hex(d.ownerAddr));
        check("CHAIN ⭐: ...the field is TimeDilation, not MatineeTimeDilation declared ahead of it",
              d.fieldName == "TimeDilation" && d.fieldOffset == kTimeDil, d.fieldName + " @" + num(d.fieldOffset));
        check("CHAIN: ...resolved, reading the live value", d.resolved && d.current == 1.0, num(d.current));
        check("CHAIN: ...not held: value 1, base 1, inactive", !d.active && d.value == 1.0 && d.base == 1.0);
        PutF(ws, kTimeDil, 0.75f);
        rc = GetDilation(G, d);
        check("CHAIN: the reading is the live memory", rc == TR_OK && d.current == 0.75, num(d.current));
        PutF(ws, kTimeDil, 1.0f);

        rc = GetDilation(P, d);
        check("CHAIN: pawn lever -- TR_OK", rc == TR_OK, num(rc));
        check("CHAIN: ...the owner is LocalPlayers[0]'s controller's Pawn", d.ownerAddr == hero, hex(d.ownerAddr));
        check("CHAIN ⭐: ...CustomTimeDilation, inherited from AActor through the pawn's classes",
              d.fieldName == "CustomTimeDilation" && d.fieldOffset == kCustomTd, d.fieldName + " @" + num(d.fieldOffset));
    }

    {   blk("PAWN - AcknowledgedPawn when Pawn is empty; a debug camera is hopped back to the player's controller");
        const uintptr_t ackHero = Obj(cHero, "BP_Hero_C_Ack");
        resetPawn(ackHero, 1.0f);
        PutP(pc, kPawnPtr, 0);
        PutP(pc, kAckPawn, ackHero);
        DilationInfo d;
        int32_t rc = GetDilation(P, d);
        check("PAWN: Pawn empty -- AcknowledgedPawn is the owner", rc == TR_OK && d.ownerAddr == ackHero, hex(d.ownerAddr));
        PutP(pc, kPawnPtr, hero);
        rc = GetDilation(P, d);
        check("PAWN: Pawn set -- Pawn wins over AcknowledgedPawn", rc == TR_OK && d.ownerAddr == hero, hex(d.ownerAddr));
        PutP(pc, kAckPawn, 0);

        const uintptr_t camPawn = Obj(cHero, "SpectatorPawn_0");
        resetPawn(camPawn, 1.0f);
        const uintptr_t dcc = Obj(cDcc, "BP_FreeCam_C_0");
        PutP(dcc, kPawnPtr, camPawn);
        PutP(dcc, kOrigPc, pc);
        PutP(lp, kPcPtr, dcc);
        rc = GetDilation(P, d);
        check("PAWN ⭐: a debug camera (a subclass named without the word) hops to the original controller's pawn",
              rc == TR_OK && d.ownerAddr == hero, hex(d.ownerAddr));
        PutP(dcc, kOrigPc, 0);
        rc = GetDilation(P, d);
        check("PAWN: a debug camera with no original controller keeps its own pawn",
              rc == TR_OK && d.ownerAddr == camPawn, hex(d.ownerAddr));
        // A controller that is no debug camera but has a field of the same name is not hopped.
        const uintptr_t helper = Obj(cPcWithRef, "BP_PossessHelper_C_0");
        PutP(helper, kPawnPtr, camPawn);
        PutP(helper, kOrigPc, pc);
        PutP(lp, kPcPtr, helper);
        rc = GetDilation(P, d);
        check("PAWN: a controller that only has a field named OriginalControllerRef is no debug camera -- its own pawn",
              rc == TR_OK && d.ownerAddr == camPawn, hex(d.ownerAddr));
        PutP(lp, kPcPtr, pc);

        PutP(pc, kPawnPtr, 0);
        rc = GetDilation(P, d);
        check("PAWN: no Pawn and no AcknowledgedPawn -- TR_ERR_NO_TARGET", rc == TR_ERR_NO_TARGET, num(rc));
        check("PAWN: ...and a Set is refused the same way", SetDilation(P, 2.0) == TR_ERR_NO_TARGET);
        PutP(pc, kPawnPtr, hero);
    }

    {   blk("REFLECT - an owner whose class has no such float is refused, and nothing is written");
        const uintptr_t bare = Obj(cWsNoField, "WorldSettingsBare_0");
        PutF(bare, 0x30, -2000.0f);
        PutP(level, kWsPtr, bare);
        DilationInfo d;
        check("REFLECT: world lever on a class without TimeDilation -- TR_ERR_REFLECT", GetDilation(G, d) == TR_ERR_REFLECT);
        check("REFLECT: ...a Set too", SetDilation(G, 0.5) == TR_ERR_REFLECT);
        check("REFLECT: ...and its other float is untouched", GetF(bare, 0x30) == -2000.0f);
        PutP(level, kWsPtr, ws);

        const uintptr_t barePawn = Obj(cPawnBare, "PawnBare_0");
        PutP(pc, kPawnPtr, barePawn);
        check("REFLECT: pawn lever on a class without CustomTimeDilation -- TR_ERR_REFLECT", SetDilation(P, 2.0) == TR_ERR_REFLECT);
        PutP(pc, kPawnPtr, hero);
        Snapshot s;
        GetSnapshot(s);
        check("REFLECT: no refused Set left a lever active", !s.dils[G].active && !s.dils[P].active);

        const uintptr_t negBlob = Blob();
        const uintptr_t neg = negBlob + 0x20;
        InitObj(neg, cWsNegOff, "WorldSettingsNegOff_0");
        Put32(neg, -8, 0x5A5A5A5A);
        PutP(level, kWsPtr, neg);
        DilationInfo d2;
        check("REFLECT ⭐: a reflected offset before the object -- TR_ERR_REFLECT", GetDilation(G, d2) == TR_ERR_REFLECT);
        check("REFLECT: ...a Set too, and the bytes before the object are untouched",
              SetDilation(G, 0.5) == TR_ERR_REFLECT && Get32(neg, -8) == 0x5A5A5A5A);

        const uintptr_t curve = Obj(cWsCurve, "WorldSettingsCurve_0");
        PutP(curve, 0x30, 0x1234);
        PutP(level, kWsPtr, curve);
        check("REFLECT ⭐: a field that only contains the name and is no float (TimeDilationCurve) -- TR_ERR_REFLECT",
              SetDilation(G, 0.5) == TR_ERR_REFLECT && *reinterpret_cast<uintptr_t*>(B(curve) + 0x30) == 0x1234);

        // The object's header on a readable page, its TimeDilation on the next, which cannot be read.
        uint8_t* pages = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x2000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        DWORD oldProt = 0;
        const bool pagesOk = pages && VirtualProtect(pages + 0x1000, 0x1000, PAGE_NOACCESS, &oldProt);
        check("REFLECT: the fixture's readable page and the unreadable one after it", pagesOk);
        if (pagesOk) {
            const uintptr_t edge = reinterpret_cast<uintptr_t>(pages) + 0x1000 - 0x30;
            InitObj(edge, cWs, "WorldSettings_Edge");
            PutP(level, kWsPtr, edge);
            const int32_t rc = SetDilation(G, 0.5);
            Snapshot s2;
            GetSnapshot(s2);
            check("REFLECT ⭐: a float that cannot be read is refused (TR_ERR_REFLECT), not held with a made-up base",
                  rc == TR_ERR_REFLECT && !s2.dils[G].active, num(rc));
        }
        if (pages) VirtualFree(pages, 0, MEM_RELEASE);
        PutP(level, kWsPtr, ws);

        // A byte just before the controller that a read at offset -1 would take as a pointer.
        const uintptr_t noAckBlob = Blob();
        const uintptr_t noAck = noAckBlob + 0x10;
        InitObj(noAck, cPcNoAck, "PlayerControllerNoAck_0");
        B(noAck)[-1] = 0xFF;
        PutP(noAck, kPlayer, lp);
        PutP(lp, kPcPtr, noAck);
        const int32_t rcNoAck = GetDilation(P, d2);
        check("REFLECT: no Pawn, and a class with no AcknowledgedPawn -- TR_ERR_NO_TARGET, not a pointer read before the object",
              rcNoAck == TR_ERR_NO_TARGET, num(rcNoAck));
        PutP(lp, kPcPtr, pc);
    }

    {   blk("SCAN - a broken chain falls back to the object array, by derivation and never a template");
        PutP(level, kWsPtr, 0);
        DilationInfo d;
        int32_t rc = GetDilation(G, d);
        check("SCAN ⭐: no WorldSettings on the level -- the first live AWorldSettings, a subclass named without the word",
              rc == TR_OK && d.ownerAddr == wsScanned, hex(d.ownerAddr));
        check("SCAN: ...not the class-default object met first", d.ownerAddr != wsCdo);
        check("SCAN: ...not the class merely named after WorldSettings", d.ownerAddr != pcgDecoy);
        rc = SetDilation(G, 0.5);
        check("SCAN: a Set holds the scanned settings", rc == 1 && GetF(wsScanned, kTimeDil) == 0.5f, num(GetF(wsScanned, kTimeDil)));
        check("SCAN ⭐: ...and never writes the template every later level's settings are built from",
              GetF(wsCdo, kTimeDil) == 1.0f && GetF(pcgDecoy, kTimeDil) == 1.0f);
        reset(G);
        check("SCAN: the reset restores the scanned settings", GetF(wsScanned, kTimeDil) == 1.0f);

        PutP(level, kWsPtr, ws);
        PutP(world, kLevel, 0);
        rc = GetDilation(G, d);
        check("SCAN: no PersistentLevel -- the same fallback", rc == TR_OK && d.ownerAddr == wsScanned, hex(d.ownerAddr));
        Pool({ wsCdo, pcgDecoy, pcCdo, pcScanned });
        rc = GetDilation(G, d);
        check("SCAN: nothing live derives from WorldSettings -- TR_ERR_NO_TARGET", rc == TR_ERR_NO_TARGET, num(rc));
        Pool(fullPool);
        PutP(world, kLevel, level);
        rc = GetDilation(G, d);
        check("SCAN: the chain, once whole again, wins over the scan", rc == TR_OK && d.ownerAddr == ws, hex(d.ownerAddr));

        PutP(world, kOgi, 0);
        rc = GetDilation(P, d);
        check("SCAN ⭐: no game instance -- the scanned local controller's pawn (the template holding a LocalPlayer passed over)",
              rc == TR_OK && d.ownerAddr == heroScanned, hex(d.ownerAddr));
        PutP(world, kOgi, gi);
        Put32(gi, kLocalPlayers + 8, 0);
        rc = GetDilation(P, d);
        check("SCAN: an empty LocalPlayers array -- the same fallback", rc == TR_OK && d.ownerAddr == heroScanned, hex(d.ownerAddr));
        Put32(gi, kLocalPlayers + 8, 1);
        PutP(lp, kPcPtr, 0);
        rc = GetDilation(P, d);
        check("SCAN: a local player with no controller -- the same fallback", rc == TR_OK && d.ownerAddr == heroScanned, hex(d.ownerAddr));
        PutP(lp, kPcPtr, pc);
    }

    {   blk("SET - a held value is clamped, written at once, and the natural value is kept to restore");
        PutF(ws, kTimeDil, 0.8f);
        int32_t rc = SetDilation(G, 0.5);
        check("SET: answers 1 (held)", rc == 1, num(rc));
        check("SET: the float holds the value at once", GetF(ws, kTimeDil) == 0.5f, num(GetF(ws, kTimeDil)));
        check("SET: its neighbours are untouched", GetF(ws, kMatinee) == 1.0f && Get32(ws, kAfterTd) == 0x5A5A5A5A);
        DilationInfo d;
        GetDilation(G, d);
        check("SET: active, value 0.5", d.active && d.value == 0.5, num(d.value));
        check("SET: the base is the natural value read before the write", std::fabs(d.base - 0.8) < 1e-6, num(d.base));
        rc = SetDilation(G, 0.25);
        GetDilation(G, d);
        check("SET ⭐: a new value on the same held owner keeps the natural base, not the held 0.5",
              rc == 1 && std::fabs(d.base - 0.8) < 1e-6 && d.value == 0.25, num(d.base));
        check("SET: ...and is written", GetF(ws, kTimeDil) == 0.25f);
        rc = SetDilation(G, 1000.0);
        check("SET: above the ceiling -- held at TIME_DILATION_MAX", rc == 1 && GetF(ws, kTimeDil) == static_cast<float>(Grimoire::TIME_DILATION_MAX),
              num(GetF(ws, kTimeDil)));
        rc = SetDilation(G, -3.0);
        check("SET: below the floor -- held at TIME_DILATION_MIN", rc == 1 && GetF(ws, kTimeDil) == static_cast<float>(Grimoire::TIME_DILATION_MIN),
              num(GetF(ws, kTimeDil)));
        rc = SetDilation(G, 1.0);
        GetDilation(G, d);
        check("SET: 1.0 is a held state, not a reset", rc == 1 && d.active && d.value == 1.0);
        reset(G);
        GetDilation(G, d);
        check("SET ⭐: the reset restores the natural 0.8", std::fabs(GetF(ws, kTimeDil) - 0.8f) < 1e-6f, num(GetF(ws, kTimeDil)));
        check("SET: ...and clears the hold: inactive, value 1, base 1", !d.active && d.value == 1.0 && d.base == 1.0);
        PutF(ws, kTimeDil, 1.0f);
    }

    {   blk("BASE - a natural value Reset could not restore is replaced by the engine default 1.0");
        const float bad[] = { 0.0f, -0.5f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() };
        const char* badName[] = { "0", "-0.5", "NaN", "+inf" };
        for (int i = 0; i < 4; ++i) {
            PutF(ws, kTimeDil, bad[i]);
            const size_t w0 = warnCount();
            const int32_t rc = SetDilation(G, 0.5);
            DilationInfo d;
            GetDilation(G, d);
            const std::string label = std::string("BASE: natural ") + badName[i] + " -- base 1.0";
            check(label.c_str(), rc == 1 && d.base == 1.0, num(d.base));
            check((std::string("BASE: natural ") + badName[i] + " -- the log says Reset will restore 1.0").c_str(),
                  warnsSince(w0, "not a usable base") == 1);
            reset(G);
            check((std::string("BASE ⭐: natural ") + badName[i] + " -- the reset leaves the world running at 1.0").c_str(),
                  GetF(ws, kTimeDil) == 1.0f, num(GetF(ws, kTimeDil)));
        }
    }

    {   blk("WORKER - the held value is re-asserted when the game moves it, and only then");
        PutF(ws, kTimeDil, 1.0f);
        int32_t rc = SetDilation(G, 0.5);
        check("WORKER: held", rc == 1);
        size_t w0 = warnCount();
        PutF(ws, kTimeDil, 1.0f);   // the game's slow-mo ability ends and writes its own value
        check("WORKER ⭐: the worker writes the held 0.5 back", waitFor([&] { return GetF(ws, kTimeDil) == 0.5f; }, 3000),
              num(GetF(ws, kTimeDil)));
        check("WORKER: ...and logs the drift", waitFor([&] { return warnsSince(w0, "re-asserted dilation (drift #") >= 1; }, 1000));
        w0 = warnCount();
        settle();
        check("WORKER: a held value the game leaves alone is not re-written (no drift logged)",
              warnsSince(w0, "re-asserted dilation") == 0);
        PutF(ws, kTimeDil, 0.50004f);   // within the 1e-4 tolerance a float round trip needs
        settle();
        check("WORKER: a difference inside the tolerance is not a drift", GetF(ws, kTimeDil) == 0.50004f && warnsSince(w0, "re-asserted dilation") == 0,
              num(GetF(ws, kTimeDil)));
        PutF(ws, kTimeDil, 0.5003f);   // just outside it
        check("WORKER: a difference past the tolerance is", waitFor([&] { return GetF(ws, kTimeDil) == 0.5f; }, 3000),
              num(GetF(ws, kTimeDil)));
        check("WORKER: held at 50", SetDilation(G, 50.0) == 1 && GetF(ws, kTimeDil) == 50.0f);
        PutF(ws, kTimeDil, 50.002f);   // 2e-3 off: past the tolerance at 50 (5e-4), inside ten times it
        check("WORKER: at 50 the tolerance scales with the value, not tenfold",
              waitFor([&] { return GetF(ws, kTimeDil) == 50.0f; }, 3000), num(GetF(ws, kTimeDil)));
        check("WORKER: back to 0.5", SetDilation(G, 0.5) == 1 && GetF(ws, kTimeDil) == 0.5f);

        g_initInProgress.store(true);
        settle();
        PutF(ws, kTimeDil, 0.9f);
        settle();
        check("WORKER: no tick while an init or a rescan moves the object array", GetF(ws, kTimeDil) == 0.9f, num(GetF(ws, kTimeDil)));
        g_initInProgress.store(false);
        check("WORKER: ...and the ticks resume after it", waitFor([&] { return GetF(ws, kTimeDil) == 0.5f; }, 3000));

        reset(G);
        check("WORKER: the reset restores 1.0", GetF(ws, kTimeDil) == 1.0f);
        PutF(ws, kTimeDil, 0.3f);
        settle();
        check("WORKER ⭐: with no lever held, nothing re-asserts (the worker stopped)", GetF(ws, kTimeDil) == 0.3f, num(GetF(ws, kTimeDil)));
        rc = ResetDilation(G);
        check("WORKER: a reset of a lever not held answers TR_OK...", rc == TR_OK);
        check("WORKER: ...and writes nothing", GetF(ws, kTimeDil) == 0.3f, num(GetF(ws, kTimeDil)));
        PutF(ws, kTimeDil, 1.0f);
    }

    {   blk("DRIFTLOG - the first five drifts of a hold are logged, numbered from 1 each time a worker starts");
        PutF(ws, kTimeDil, 1.0f);
        check("DRIFTLOG: held", SetDilation(G, 0.5) == 1);
        size_t w0 = warnCount();
        bool landed = true;
        for (int i = 0; i < 7; ++i) {
            PutF(ws, kTimeDil, 1.0f);
            landed = landed && waitFor([&] { return GetF(ws, kTimeDil) == 0.5f; }, 3000);
        }
        Sleep(50);
        check("DRIFTLOG: seven drifts, each re-asserted", landed);
        check("DRIFTLOG ⭐: ...five of them logged", warnsSince(w0, "re-asserted dilation") == 5,
              num(static_cast<double>(warnsSince(w0, "re-asserted dilation"))));
        check("DRIFTLOG: ...numbered #1 to #5", warnsSince(w0, "(drift #1)") == 1 && warnsSince(w0, "(drift #5)") == 1
                                              && warnsSince(w0, "(drift #6)") == 0);
        reset(G);
        check("DRIFTLOG: held again, a new worker", SetDilation(G, 0.5) == 1);
        w0 = warnCount();
        PutF(ws, kTimeDil, 1.0f);
        check("DRIFTLOG: its first drift re-asserted", waitFor([&] { return GetF(ws, kTimeDil) == 0.5f; }, 3000));
        Sleep(50);
        check("DRIFTLOG ⭐: ...and logged as #1 again", warnsSince(w0, "(drift #1)") == 1);
        reset(G);
    }

    {   blk("OWNER - a new WorldSettings (a level load) or a respawned pawn is held too, and its own value restored");
        PutF(ws, kTimeDil, 0.8f);
        int32_t rc = SetDilation(G, 0.5);
        check("OWNER: held on the first settings", rc == 1);
        const uintptr_t ws2 = Obj(cWs, "WorldSettings_1");
        resetWs(ws2, 0.6f);
        PutP(level, kWsPtr, ws2);
        check("OWNER ⭐: the worker holds the new settings", waitFor([&] { return GetF(ws2, kTimeDil) == 0.5f; }, 3000),
              num(GetF(ws2, kTimeDil)));
        DilationInfo d;
        GetDilation(G, d);
        check("OWNER ⭐: ...with ITS natural 0.6 as the base", std::fabs(d.base - 0.6) < 1e-6, num(d.base));
        rc = SetDilation(G, 0.25);
        GetDilation(G, d);
        check("OWNER: a new value on the re-captured owner keeps that base", rc == 1 && std::fabs(d.base - 0.6) < 1e-6, num(d.base));
        reset(G);
        check("OWNER: the reset restores the new settings' 0.6", std::fabs(GetF(ws2, kTimeDil) - 0.6f) < 1e-6f, num(GetF(ws2, kTimeDil)));

        // The worker paused (an init in progress), so the Set is the first to meet the new owner.
        PutF(ws, kTimeDil, 0.8f);
        PutP(level, kWsPtr, ws);
        check("OWNER: held on the first settings again", SetDilation(G, 0.5) == 1);
        g_initInProgress.store(true);
        settle();
        resetWs(ws2, 0.6f);
        PutP(level, kWsPtr, ws2);
        rc = SetDilation(G, 0.25);
        GetDilation(G, d);
        check("OWNER ⭐: a Set that meets a new owner first captures ITS base, not the old owner's",
              rc == 1 && std::fabs(d.base - 0.6) < 1e-6, num(d.base));
        g_initInProgress.store(false);
        reset(G);
        check("OWNER: ...and the reset restores 0.6", std::fabs(GetF(ws2, kTimeDil) - 0.6f) < 1e-6f, num(GetF(ws2, kTimeDil)));

        PutF(ws, kTimeDil, 0.7f);
        PutP(level, kWsPtr, ws);
        rc = SetDilation(G, 0.5);
        resetWs(ws2, 0.0f);   // a level whose settings start frozen
        PutP(level, kWsPtr, ws2);
        check("OWNER: held on settings that read 0", waitFor([&] { return GetF(ws2, kTimeDil) == 0.5f; }, 3000));
        reset(G);
        check("OWNER ⭐: their unusable 0 was not kept as the base -- the reset restores 1.0", GetF(ws2, kTimeDil) == 1.0f,
              num(GetF(ws2, kTimeDil)));
        PutP(level, kWsPtr, ws);
        PutF(ws, kTimeDil, 1.0f);

        PutF(hero, kCustomTd, 1.0f);
        rc = SetDilation(P, 2.0);
        check("OWNER: pawn held", rc == 1 && GetF(hero, kCustomTd) == 2.0f);
        const uintptr_t hero2 = Obj(cHero, "BP_Hero_C_1");
        resetPawn(hero2, 1.5f);
        PutP(pc, kPawnPtr, hero2);
        check("OWNER: a respawned pawn is held", waitFor([&] { return GetF(hero2, kCustomTd) == 2.0f; }, 3000),
              num(GetF(hero2, kCustomTd)));
        reset(P);
        check("OWNER: ...and its own 1.5 restored", GetF(hero2, kCustomTd) == 1.5f, num(GetF(hero2, kCustomTd)));

        // There and back: the first pawn still holds our 2.0 when the player returns to it.
        PutP(pc, kPawnPtr, hero);
        PutF(hero, kCustomTd, 1.0f);
        check("OWNER: held again on the first pawn", SetDilation(P, 2.0) == 1);
        PutP(pc, kPawnPtr, hero2);
        check("OWNER: the other pawn is held", waitFor([&] { return GetF(hero2, kCustomTd) == 2.0f; }, 3000));
        PutP(pc, kPawnPtr, hero);
        DilationInfo back;
        check("OWNER: ...the worker meets the first pawn again",
              waitFor([&] { GetDilation(P, back); return back.base != 1.5; }, 3000), num(back.base));
        check("OWNER ⭐: its base is its own 1.0, not the value we left on it", back.base == 1.0, num(back.base));
        reset(P);
        check("OWNER ⭐: ...and the reset restores it", GetF(hero, kCustomTd) == 1.0f, num(GetF(hero, kCustomTd)));

        // The game may change a pawn left behind: what it then holds is the game's again.
        g_initInProgress.store(true);
        settle();
        const auto meet = [&](uintptr_t pawn, double v) { PutP(pc, kPawnPtr, pawn); return SetDilation(P, v); };
        check("OWNER: held, then the other pawn", meet(hero, 2.0) == 1 && meet(hero2, 2.0) == 1);
        PutF(hero, kCustomTd, 0.8f);
        PutP(pc, kPawnPtr, hero);
        reset(P);
        check("OWNER ⭐: a reset leaves the game's own 0.8 alone", GetF(hero, kCustomTd) == 0.8f, num(GetF(hero, kCustomTd)));

        check("OWNER: held, then the other pawn again", meet(hero, 2.0) == 1 && meet(hero2, 2.0) == 1);
        PutF(hero, kCustomTd, 0.6f);
        check("OWNER: back by a Set", meet(hero, 2.0) == 1);
        reset(P);
        check("OWNER ⭐: ...and the reset restores the game's 0.6", std::fabs(GetF(hero, kCustomTd) - 0.6f) < 1e-6f,
              num(GetF(hero, kCustomTd)));

        PutF(hero, kCustomTd, 1.0f);
        check("OWNER: held, and the value changed while away", meet(hero, 2.0) == 1 && meet(hero2, 3.0) == 1);
        PutP(pc, kPawnPtr, hero);
        g_initInProgress.store(false);
        check("OWNER: the worker holds it at the new 3.0", waitFor([&] { return GetF(hero, kCustomTd) == 3.0f; }, 3000));
        reset(P);
        check("OWNER ⭐: our old 2.0 was still known as ours -- 1.0 is restored", GetF(hero, kCustomTd) == 1.0f,
              num(GetF(hero, kCustomTd)));

        g_initInProgress.store(true);
        settle();
        check("OWNER: held, then away once more", meet(hero, 2.0) == 1 && meet(hero2, 2.0) == 1);
        PutF(hero, kCustomTd, 0.5f);
        PutP(pc, kPawnPtr, hero);
        g_initInProgress.store(false);
        check("OWNER: the worker meets it", waitFor([&] { return GetF(hero, kCustomTd) == 2.0f; }, 3000));
        reset(P);
        check("OWNER ⭐: ...and its base was the game's 0.5", GetF(hero, kCustomTd) == 0.5f, num(GetF(hero, kCustomTd)));

        // The next pawn can be given the address of the one held, with no other pawn met in between.
        const int32_t heroIndex = Get32(hero, Grimoire::OFF_UOBJECT_INDEX);
        const auto replaceHero = [&](float v) {
            Put32(hero, Grimoire::OFF_UOBJECT_INDEX, Get32(hero, Grimoire::OFF_UOBJECT_INDEX) + 1000);
            PutF(hero, kCustomTd, v);
        };
        g_initInProgress.store(true);
        settle();
        PutF(hero, kCustomTd, 1.0f);
        check("SAMEADDR: held", SetDilation(P, 2.0) == 1);
        replaceHero(0.5f);
        check("SAMEADDR: a Set meets the new pawn", SetDilation(P, 2.0) == 1);
        reset(P);
        check("SAMEADDR ⭐: the reset restores its own 0.5", GetF(hero, kCustomTd) == 0.5f, num(GetF(hero, kCustomTd)));
        check("SAMEADDR: held again", SetDilation(P, 2.0) == 1);
        replaceHero(0.25f);
        g_initInProgress.store(false);
        check("SAMEADDR: the worker meets the next one", waitFor([&] { return GetF(hero, kCustomTd) == 2.0f; }, 3000));
        g_initInProgress.store(true);
        settle();
        reset(P);
        check("SAMEADDR ⭐: ...and its own 0.25 is restored", GetF(hero, kCustomTd) == 0.25f, num(GetF(hero, kCustomTd)));
        check("SAMEADDR: held once more", SetDilation(P, 2.0) == 1);
        replaceHero(0.75f);
        reset(P);
        check("SAMEADDR ⭐: a reset leaves a pawn that was never written alone", GetF(hero, kCustomTd) == 0.75f,
              num(GetF(hero, kCustomTd)));
        g_initInProgress.store(false);
        Put32(hero, Grimoire::OFF_UOBJECT_INDEX, heroIndex);
        PutF(hero, kCustomTd, 1.0f);
        PutP(pc, kPawnPtr, hero);
    }

    {   blk("TWO - the levers are held apart; the worker stops only when neither is held");
        PutF(ws, kTimeDil, 1.0f);
        PutF(hero, kCustomTd, 1.0f);
        const std::vector<DWORD> before = threadIds();
        check("TWO: world held", SetDilation(G, 0.5) == 1);
        check("TWO: pawn held", SetDilation(P, 3.0) == 1);
        const std::vector<DWORD> worker = newThreads(before);
        check("TWO: one worker thread for both levers", worker.size() == 1, num(static_cast<double>(worker.size())));
        check("TWO: each on its own float", GetF(ws, kTimeDil) == 0.5f && GetF(hero, kCustomTd) == 3.0f);
        reset(G);
        check("TWO: resetting the world restores only the world", GetF(ws, kTimeDil) == 1.0f && GetF(hero, kCustomTd) == 3.0f);
        check("TWO: ...and the worker runs on for the pawn", !worker.empty() && !threadsEnded(worker));
        PutF(hero, kCustomTd, 1.0f);
        check("TWO ⭐: the pawn is still re-asserted after the world's reset",
              waitFor([&] { return GetF(hero, kCustomTd) == 3.0f; }, 3000), num(GetF(hero, kCustomTd)));
        PutF(ws, kTimeDil, 0.9f);
        settle();
        check("TWO: ...while the world, no longer held, is left alone", GetF(ws, kTimeDil) == 0.9f);
        reset(P);
        check("TWO ⭐: the last reset ends the worker thread before it returns", !worker.empty() && threadsEnded(worker));
        PutF(hero, kCustomTd, 0.4f);
        settle();
        check("TWO: both reset -- nothing re-asserts", GetF(hero, kCustomTd) == 0.4f);
        PutF(ws, kTimeDil, 1.0f);
        PutF(hero, kCustomTd, 1.0f);
    }

    {   blk("SNAPSHOT - each lever is read on its own; the code is the world lever's");
        PutP(pc, kPawnPtr, 0);
        Snapshot s;
        int32_t rc = GetSnapshot(s);
        check("SNAPSHOT: no pawn -- the code is still TR_OK (the world resolved)", rc == TR_OK && s.code == TR_OK, num(rc));
        check("SNAPSHOT: ...the world is read", s.dils[G].resolved && s.dils[G].ownerAddr == ws);
        check("SNAPSHOT: ...the pawn is not", !s.dils[P].resolved && s.dils[P].ownerAddr == 0);
        PutP(pc, kPawnPtr, hero);
        PutF(hero, kCustomTd, 1.5f);
        check("SNAPSHOT: pawn held", SetDilation(P, 2.0) == 1);
        PutP(pc, kPawnPtr, 0);
        rc = GetSnapshot(s);
        check("SNAPSHOT ⭐: a held lever whose owner is gone this instant still reads as held",
              s.dils[P].active && s.dils[P].value == 2.0 && !s.dils[P].resolved);
        check("SNAPSHOT: ...with the base it will restore", s.dils[P].base == 1.5, num(s.dils[P].base));
        DilationInfo d;
        GetDilation(G, d);   // the same reply object, filled by a lever that resolves
        rc = GetDilation(P, d);
        check("SNAPSHOT: Get answers why (TR_ERR_NO_TARGET) and still says held", rc == TR_ERR_NO_TARGET && d.active && d.value == 2.0,
              num(rc));
        check("SNAPSHOT: ...with the base", d.base == 1.5, num(d.base));
        check("SNAPSHOT: ...and nothing left over from the reply's last use", !d.resolved && d.ownerAddr == 0 && d.fieldOffset == -1,
              hex(d.ownerAddr));
        rc = ResetDilation(P);
        GetDilation(P, d);
        check("SNAPSHOT ⭐: a reset while the owner is gone (a menu, a load) still releases the hold",
              rc == TR_OK && !d.active && d.value == 1.0 && d.base == 1.0, num(rc));
        PutP(pc, kPawnPtr, hero);
        PutF(hero, kCustomTd, 1.0f);
        settle();
        check("SNAPSHOT: ...and the pawn, back, is not re-asserted", GetF(hero, kCustomTd) == 1.0f, num(GetF(hero, kCustomTd)));

        PutP(level, kWsPtr, 0);
        Pool({ pcCdo, pcScanned });
        rc = GetSnapshot(s);
        check("SNAPSHOT: no world settings anywhere -- the code is TR_ERR_NO_TARGET", rc == TR_ERR_NO_TARGET && s.code == TR_ERR_NO_TARGET,
              num(rc));
        check("SNAPSHOT: ...and the pawn is still read", s.dils[P].resolved && s.dils[P].ownerAddr == hero);
        check("SNAPSHOT: ...nothing of the world left over from the snapshot's last use",
              !s.dils[G].resolved && s.dils[G].ownerAddr == 0, hex(s.dils[G].ownerAddr));
        Pool(fullPool);
        PutP(level, kWsPtr, ws);
        rc = GetSnapshot(s);
        check("SNAPSHOT: both read: owners, offsets, names, live values",
              rc == TR_OK && s.dils[G].fieldOffset == kTimeDil && s.dils[P].fieldOffset == kCustomTd
              && s.dils[G].fieldName == "TimeDilation" && s.dils[P].fieldName == "CustomTimeDilation"
              && s.dils[G].current == 1.0 && s.dils[P].current == 1.0);
    }

    {   blk("LWC - a double field is read and written as 8 bytes");
        const uintptr_t wsD = Obj(cWsLwc, "WorldSettingsLWC_0");
        PutD(wsD, kMatineeD, 1.0); PutD(wsD, kTimeDilD, 0.8); Put32(wsD, kAfterTdD, 0x5A5A5A5A); Put32(wsD, kAfterTdD + 4, 0x5A5A5A5A);
        PutP(level, kWsPtr, wsD);
        DilationInfo d;
        int32_t rc = GetDilation(G, d);
        check("LWC: the double reads 0.8", rc == TR_OK && d.current == 0.8, num(d.current));
        rc = SetDilation(G, 0.3);
        check("LWC ⭐: Set writes the double 0.3", rc == 1 && GetD(wsD, kTimeDilD) == 0.3, num(GetD(wsD, kTimeDilD)));
        check("LWC: ...and nothing around it", GetD(wsD, kMatineeD) == 1.0 && Get32(wsD, kAfterTdD) == 0x5A5A5A5A
                                             && Get32(wsD, kAfterTdD + 4) == 0x5A5A5A5A);
        GetDilation(G, d);
        check("LWC: the base is the double's 0.8, to full precision", d.base == 0.8, num(d.base));
        PutD(wsD, kTimeDilD, 1.0);
        check("LWC: the worker re-asserts the double", waitFor([&] { return GetD(wsD, kTimeDilD) == 0.3; }, 3000));
        reset(G);
        check("LWC: the reset restores 0.8 as a double", GetD(wsD, kTimeDilD) == 0.8, num(GetD(wsD, kTimeDilD)));
        PutP(level, kWsPtr, ws);

        const uintptr_t heroD = Obj(cActorLwc, "ActorLWC_0");
        PutD(heroD, kTimeDilD, 1.0); Put32(heroD, kAfterTdD, 0x5A5A5A5A);
        PutP(pc, kPawnPtr, heroD);
        rc = SetDilation(P, 4.0);
        check("LWC: the pawn's double is written too", rc == 1 && GetD(heroD, kTimeDilD) == 4.0 && Get32(heroD, kAfterTdD) == 0x5A5A5A5A,
              num(GetD(heroD, kTimeDilD)));
        reset(P);
        check("LWC: ...and restored", GetD(heroD, kTimeDilD) == 1.0);
        PutP(pc, kPawnPtr, hero);
    }

    {   blk("WRITEFAIL - a write that fails keeps the hold and says so; the worker lands it once it can");
        constexpr size_t kBytes = 0x10000;
        HANDLE sec = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, static_cast<DWORD>(kBytes), nullptr);
        const uintptr_t rw = sec ? reinterpret_cast<uintptr_t>(MapViewOfFile(sec, FILE_MAP_WRITE, 0, 0, kBytes)) : 0;
        const uintptr_t ro = sec ? reinterpret_cast<uintptr_t>(MapViewOfFile(sec, FILE_MAP_READ, 0, 0, kBytes)) : 0;
        check("WRITEFAIL: the fixture's two views of one section", rw && ro);
        if (rw && ro) {
            InitObj(rw, cWs, "WorldSettings_RO");
            resetWs(rw, 0.8f);
            PutP(level, kWsPtr, ro);
            const size_t wf0 = warnCount();
            int32_t rc = SetDilation(G, 0.5);
            check("WRITEFAIL ⭐: a write that fails answers TR_ERR_WRITE", rc == TR_ERR_WRITE, num(rc));
            DilationInfo d;
            GetDilation(G, d);
            check("WRITEFAIL ⭐: ...and the lever stays held, for the worker to retry", d.active && d.value == 0.5);
            check("WRITEFAIL: ...with the natural base read", std::fabs(d.base - 0.8) < 1e-6, num(d.base));
            settle();
            check("WRITEFAIL: a re-assert that cannot land is not logged as re-asserted",
                  warnsSince(wf0, "re-asserted dilation") == 0);
            PutP(level, kWsPtr, rw);   // the same object, now through a view that takes the write
            check("WRITEFAIL ⭐: the worker's retry lands", waitFor([&] { return GetF(rw, kTimeDil) == 0.5f; }, 3000),
                  num(GetF(rw, kTimeDil)));
            PutP(level, kWsPtr, ro);   // another address: another owner, which the worker takes over on its next tick
            settle();
            const size_t w0 = warnCount();
            rc = ResetDilation(G);
            check("WRITEFAIL ⭐: a reset whose restore fails still answers TR_OK (the hold is over)", rc == TR_OK, num(rc));
            GetDilation(G, d);
            check("WRITEFAIL: ...the lever is released", !d.active && d.value == 1.0 && d.base == 1.0);
            check("WRITEFAIL: ...and the log says the restore did not land", warnsSince(w0, "restore write of") == 1);
            PutF(rw, kTimeDil, 0.2f);
            settle();
            check("WRITEFAIL: nothing re-asserts after it", GetF(rw, kTimeDil) == 0.2f);
            PutP(level, kWsPtr, ws);
        }
        if (ro) UnmapViewOfFile(reinterpret_cast<void*>(ro));
        if (rw) UnmapViewOfFile(reinterpret_cast<void*>(rw));
        if (sec) CloseHandle(sec);
    }

    {   blk("FIELD - only the lever's own field, reflected as a float or a double, is held");
        struct Case { uintptr_t cls; const char* name; };
        const Case worldCases[] = { { cWsMatOnly, "WorldSettingsMatineeOnly_0" }, { cWsIntTd, "WorldSettingsIntTd_0" },
                                    { cWsByteTd, "WorldSettingsByteTd_0" }, { cWsOddSize, "WorldSettingsOddSize_0" } };
        for (const Case& c : worldCases) {
            const uintptr_t o = Obj(c.cls, c.name);
            resetWs(o, 0.8f);
            PutP(level, kWsPtr, o);
            const int32_t rc = SetDilation(G, 0.5);
            check((std::string("FIELD ⭐: ") + c.name + " -- TR_ERR_REFLECT, and nothing written").c_str(),
                  rc == TR_ERR_REFLECT && GetF(o, kMatinee) == 1.0f && GetF(o, kTimeDil) == 0.8f
                  && Get32(o, kAfterTd) == 0x5A5A5A5A, num(rc));
        }
        PutP(level, kWsPtr, ws);
        const uintptr_t nearPawn = Obj(cPawnNear, "PawnNearName_0");
        resetPawn(nearPawn, 0.8f);
        PutP(pc, kPawnPtr, nearPawn);
        const int32_t rcNear = SetDilation(P, 2.0);
        check("FIELD ⭐: a pawn whose only float merely contains CustomTimeDilation -- TR_ERR_REFLECT, and nothing written",
              rcNear == TR_ERR_REFLECT && GetF(nearPawn, kCustomTd) == 0.8f, num(rcNear));
        PutP(pc, kPawnPtr, hero);
        Snapshot s;
        GetSnapshot(s);
        check("FIELD: no lever was left held", !s.dils[G].active && !s.dils[P].active);
    }

    {   blk("VALUE - a request that is not a finite number is refused, and a hold already made is kept");
        PutF(ws, kTimeDil, 1.0f);
        const double bad[] = { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
                               -std::numeric_limits<double>::infinity() };
        const char* badName[] = { "NaN", "+inf", "-inf" };
        DilationInfo d;
        for (int i = 0; i < 3; ++i) {
            const int32_t rc = SetDilation(G, bad[i]);
            GetDilation(G, d);
            check((std::string("VALUE ⭐: ") + badName[i] + " -- TR_ERR_REFLECT, nothing written, nothing held").c_str(),
                  rc == TR_ERR_REFLECT && GetF(ws, kTimeDil) == 1.0f && !d.active, num(rc) + " / " + num(GetF(ws, kTimeDil)));
        }
        check("VALUE: held at 0.5", SetDilation(G, 0.5) == 1);
        const int32_t rcNan = SetDilation(G, std::numeric_limits<double>::quiet_NaN());
        GetDilation(G, d);
        check("VALUE ⭐: a NaN on a held lever is refused and the hold is unchanged",
              rcNan == TR_ERR_REFLECT && d.active && d.value == 0.5 && GetF(ws, kTimeDil) == 0.5f, num(rcNan));
        reset(G);
    }

    {   blk("OWNERGAP - a reset before the worker has met a new owner leaves that owner as the game set it");
        PutF(ws, kTimeDil, 0.8f);
        check("OWNERGAP: held", SetDilation(G, 0.5) == 1);
        g_initInProgress.store(true);   // the worker does not tick: the reset is the first to meet the new owner
        settle();
        const uintptr_t ws3 = Obj(cWs, "WorldSettings_3");
        resetWs(ws3, 0.6f);
        PutP(level, kWsPtr, ws3);
        const int32_t rc = ResetDilation(G);
        DilationInfo d;
        GetDilation(G, d);
        check("OWNERGAP ⭐: the new settings keep their own 0.6, not the old settings' base 0.8",
              rc == TR_OK && GetF(ws3, kTimeDil) == 0.6f, num(GetF(ws3, kTimeDil)));
        check("OWNERGAP: ...and the hold is released", !d.active && d.value == 1.0 && d.base == 1.0);
        g_initInProgress.store(false);
        PutP(level, kWsPtr, ws);
        PutF(ws, kTimeDil, 1.0f);
    }

    {   blk("SHUTDOWN - no worker is started once teardown has begun; StopWorker is safe to repeat");
        PutF(ws, kTimeDil, 1.0f);
        Tot::RequestShutdown();
        int32_t rc = SetDilation(G, 0.5);
        DilationInfo d;
        GetDilation(G, d);
        check("SHUTDOWN ⭐: a Set is refused, writes nothing and holds nothing -- nothing would re-assert it",
              rc == TR_ERR_NOT_INIT && GetF(ws, kTimeDil) == 1.0f && !d.active, num(rc) + " / " + num(GetF(ws, kTimeDil)));
        Tot::ResetShutdown();
        const std::vector<DWORD> before = threadIds();
        check("SHUTDOWN: the shutdown called off, the same hold set again", SetDilation(G, 0.5) == 1);
        check("SHUTDOWN ⭐: ...starts the worker the shutdown kept from starting",
              newThreads(before).size() == 1);
        PutF(ws, kTimeDil, 1.0f);
        check("SHUTDOWN: ...which holds it", waitFor([&] { return GetF(ws, kTimeDil) == 0.5f; }, 3000));
        reset(G);

        check("SHUTDOWN: held again", SetDilation(G, 0.5) == 1);
        StopWorker();
        StopWorker();
        PutF(ws, kTimeDil, 1.0f);
        settle();
        check("SHUTDOWN: StopWorker stops the re-assert, and a second call is harmless", GetF(ws, kTimeDil) == 1.0f);
        reset(G);
    }

    // [REENABLE-HOLDS-NO-WORKER-2026-12-22]
    {   blk("RELEASE - a shutdown puts both levers back and leaves nothing listed; a restart holds again");
        PutF(ws, kTimeDil, 0.8f);
        PutF(hero, kCustomTd, 1.5f);
        check("setup: both levers held", SetDilation(G, 0.25) == 1 && SetDilation(P, 3.0) == 1);
        Tot::RequestShutdown();
        Shutdown();
        check("RELEASE ⭐: each lever's own natural value is back",
              GetF(ws, kTimeDil) == 0.8f && GetF(hero, kCustomTd) == 1.5f, num(GetF(ws, kTimeDil)) + " / " + num(GetF(hero, kCustomTd)));
        Snapshot s;
        GetSnapshot(s);
        check("RELEASE ⭐: nothing is listed as held", !s.dils[G].active && !s.dils[P].active && s.dils[G].value == 1.0);
        Shutdown();
        check("RELEASE: a second call is harmless", GetF(ws, kTimeDil) == 0.8f);
        Sleep(3 * Grimoire::TIME_REASSERT_MS);   // long enough for a worker nobody joined to end by itself
        Tot::ResetShutdown();
        check("RELEASE ⭐: after a restart a Set takes the natural value as its base, not the forced one",
              SetDilation(G, 0.25) == 1 && (GetSnapshot(s), std::fabs(s.dils[G].base - 0.8) < 1e-6), num(s.dils[G].base));
        PutF(ws, kTimeDil, 0.8f);
        check("RELEASE ⭐: ...and is re-asserted", waitFor([&] { return GetF(ws, kTimeDil) == 0.25f; }, 3000));
        reset(G);
        PutF(ws, kTimeDil, 1.0f);
        PutF(hero, kCustomTd, 1.0f);

        PutP(level, kWsPtr, 0);
        PutP(world, kOgi, 0);
        check("setup: both levers held on owners only the object array gives", SetDilation(G, 0.25) == 1 && SetDilation(P, 3.0) == 1
              && GetF(wsScanned, kTimeDil) == 0.25f && GetF(heroScanned, kCustomTd) == 3.0f);
        Tot::RequestShutdown();
        Shutdown();
        check("RELEASE ⭐: the shutdown flag does not cut the walk that finds them",
              GetF(wsScanned, kTimeDil) == 1.0f && GetF(heroScanned, kCustomTd) == 1.0f,
              num(GetF(wsScanned, kTimeDil)) + " / " + num(GetF(heroScanned, kCustomTd)));
        Tot::ResetShutdown();
        check("setup: held again", SetDilation(G, 0.25) == 1);
        Tot::RequestShutdown();
        check("RELEASE ⭐: a Reset that lands during a shutdown puts it back too",
              ResetDilation(G) == TR_OK && GetF(wsScanned, kTimeDil) == 1.0f, num(GetF(wsScanned, kTimeDil)));
        Tot::ResetShutdown();
        PutP(level, kWsPtr, ws);
        PutP(world, kOgi, gi);

        // An init or an apply_rescan is moving the object array and the offsets: a write then could land anywhere.
        check("setup: held", SetDilation(G, 0.25) == 1);
        g_initInProgress.store(true);
        Tot::RequestShutdown();
        std::thread ends([] { Sleep(200); g_initInProgress.store(false); });
        Shutdown();
        ends.join();
        check("RELEASE ⭐: a scan that ends in time is waited for, then the value is put back", GetF(ws, kTimeDil) == 1.0f,
              num(GetF(ws, kTimeDil)));
        Tot::ResetShutdown();
        check("setup: held", SetDilation(G, 0.25) == 1);
        g_initInProgress.store(true);
        Tot::RequestShutdown();
        const size_t w0 = warnCount();
        const auto t0 = std::chrono::steady_clock::now();
        Shutdown();
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        const size_t warned = warnsSince(w0, "not restored");
        const auto t1 = std::chrono::steady_clock::now();
        const bool may = Routine::MayRestoreAtShutdown("Second");
        const auto ms2 = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t1).count();
        check("RELEASE ⭐: the wait is the shutdown's, not each module's: the next one is answered at once", !may && ms2 < 200,
              num(static_cast<double>(ms2)));
        g_initInProgress.store(false);
        GetSnapshot(s);
        check("RELEASE ⭐: one that does not end is not waited for long; nothing is written, the hold ends, and the log says so",
              GetF(ws, kTimeDil) == 0.25f && !s.dils[G].active && warned == 1 && ms < 3000, num(static_cast<double>(ms)));
        Tot::ResetShutdown();
        PutF(ws, kTimeDil, 1.0f);
    }

    {   blk("CLEAN - a reset that works warns of nothing");
        const size_t before = warnCount();
        check("setup: held", SetDilation(G, 0.25) == 1);
        const int32_t rc = ResetDilation(G);
        check("CLEAN ⭐: put back, with no warning that it was not", rc == TR_OK && GetF(ws, kTimeDil) == 1.0f && warnCount() == before,
              num(static_cast<double>(warnCount() - before)));
    }

    StopWorker();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
