// solide_force_test.cpp
// UE5CEDumper — Force field and the stealth-meter finder (Solide.cpp) over a fake world.
//
// WHY A TEST EXECUTABLE OF ITS OWN
//   Solide.cpp keeps file-local copies of the pawn chain (DerefWorld, ResolveLocalPC, HopThroughDebugCamera,
//   ResolvePawn) that Solitar.cpp keeps too, so it cannot join dll_core_test's single translation unit. It is compiled
//   here as its own unit and linked against ue5_testcore, the same core files built as a library.
//
// WHAT IS FAKED
//   * The class tree and its instances, built from reflection data in this process: enemies of a class and of its
//     subclass, an actor that is only named like one, a class default object and one of its subobjects.
//   * The object array every tick walks; a block adds, removes and moves objects in it while a hold runs.
//   * The player's chain, GWorld -> OwningGameInstance -> LocalPlayers[0] -> PlayerController -> Pawn -> components,
//     for the meter finder.
//   * The game: the test thread writes a held field back to another value, as gameplay code would.
//   * Solide makes no invoke and uses no game thread, so nothing of Stark's is called.

#include <windows.h>
#include <tlhelp32.h>   // the worker thread's lifetime, read from the process's thread list
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>   // getenv_s: the AddressSanitizer build's negative control
#include <algorithm>
#include <cfloat>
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
#include "Macht.h"
#include "Serie.h"
#include "Solide.h"
#include "Tot.h"
#include "Ubel.h"

// ── the externals ue5_testcore and Solide.cpp leave to the test ────────────────────────────────────────────────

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
static void settle() { Sleep(2 * Grimoire::SOLIDE_REASSERT_MS + 3 * Grimoire::WORKER_SLEEP_SLICE_MS); }

// This process's thread ids. A worker is the thread a hold adds; whether it ended is asked of that thread itself.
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
static void Put64(uintptr_t at, int off, int64_t v) { memcpy(B(at) + off, &v, sizeof v); }
static int64_t Get64(uintptr_t at, int off) { int64_t v = 0; memcpy(&v, B(at) + off, sizeof v); return v; }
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
// `layout` is what the engine keeps past a bool property's common part: FieldSize, ByteOffset, ByteMask, FieldMask.
struct Prop { const char* type; const char* name; int32_t off; int32_t size; uint8_t layout[4]; int32_t dim = 1; };
static uintptr_t Props(std::initializer_list<Prop> list) {
    uintptr_t first = 0, prev = 0;
    for (const Prop& p : list) {
        const uintptr_t f = Blob();
        PutP(f, DynOff::FFIELD_CLASS, FieldClass(p.type));
        Put32(f, DynOff::FFIELD_NAME, FName(p.name));
        Put32(f, DynOff::FPROPERTY_OFFSET, p.off);
        Put32(f, DynOff::FPROPERTY_ELEMSIZE, p.size);
        Put32(f, DynOff::FPROPERTY_ELEMSIZE - 4, p.dim);   // ArrayDim
        memcpy(B(f) + DynOff::FBOOLPROP_FIELDSIZE, p.layout, sizeof p.layout);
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

// ── the fixture: the object array ───────────────────────────────────────────────────────────────────────────────

// The object array (the UE5 chunked FUObjectArray, one chunk). A hold's worker walks it while a block changes it, so a
// slot is changed on its own, and the count only after the slots it covers.
constexpr int kItemSize = 24;
constexpr int kItemIndexAt = 12;
constexpr int kGObjObjects = 0x10, kGObjMaxElements = 0x20, kGObjNumElements = 0x24, kGObjMaxChunks = 0x28,
              kGObjNumChunks = 0x2C, kGObjBytes = 0x40;
static uint8_t g_poolItems[Grimoire::OBJECTS_PER_CHUNK * kItemSize];
static uintptr_t g_poolChunkTable[1];
alignas(16) static uint8_t g_poolHeader[kGObjBytes];

static void Slot(int32_t i, uintptr_t obj) {
    uint8_t* item = g_poolItems + static_cast<size_t>(i) * kItemSize;
    memcpy(item + kItemIndexAt, &i, sizeof i);
    if (obj) (void)Macht::WriteBytes(obj + Grimoire::OFF_UOBJECT_INDEX, &i, sizeof i);   // a read-only view refuses it
    InterlockedExchange64(reinterpret_cast<volatile LONG64*>(item), static_cast<LONG64>(obj));
}
static void Count(int32_t n) { InterlockedExchange(reinterpret_cast<volatile LONG*>(g_poolHeader + kGObjNumElements), n); }
static void Pool(const std::vector<uintptr_t>& objs) {
    const int32_t n = static_cast<int32_t>(objs.size());
    for (int32_t i = 0; i < n; ++i) Slot(i, objs[i]);
    Count(n);
}
static void InitPool() {
    g_poolChunkTable[0] = reinterpret_cast<uintptr_t>(g_poolItems);
    const uintptr_t table = reinterpret_cast<uintptr_t>(g_poolChunkTable);
    const int32_t maxElements = Grimoire::OBJECTS_PER_CHUNK, chunks = 1;
    memcpy(g_poolHeader + kGObjObjects, &table, sizeof table);
    memcpy(g_poolHeader + kGObjMaxElements, &maxElements, sizeof maxElements);
    memcpy(g_poolHeader + kGObjMaxChunks, &chunks, sizeof chunks);
    memcpy(g_poolHeader + kGObjNumChunks, &chunks, sizeof chunks);
    Aura::InitWithExtendedLayout(reinterpret_cast<uintptr_t>(g_poolHeader), kItemSize);
}

// Field offsets of the enemy. Each held field sits between others, so a write of the wrong width or place shows.
constexpr int kHidden = 0x30;                                   // Actor: a packed bool byte (bHidden is bit 2)
constexpr int kRegen = 0x34, kHealth = 0x38, kShield = 0x3C;    // floats
constexpr int kPower = 0x40;                                    // double
constexpr int kLevel = 0x48, kMood = 0x4C, kRank = 0x4D, kShort = 0x4E;   // int32, int8, uint8, int16
constexpr int kTicks = 0x50, kAfterTicks = 0x58;                // int64, and a neighbour
constexpr int kTarget = 0x60, kWeak = 0x68, kRemoteWeak = 0x70, kSoft = 0x80;   // pointers
constexpr int kSee = 0xA8, kNative = 0xA9, kNoLayout = 0xAA, kFlags = 0xAB;     // bools, and a byte that is none
constexpr int kAmmo = 0xB0, kSlots = 0xBC, kLinks = 0xC0;       // int32[3], bool[2], a pointer[2]
constexpr int kEnemySize = 0xD0;
constexpr uint8_t kSeeBit = 0x08, kHiddenBit = 0x04;

// The player's chain and the meters on it.
constexpr int kOgi = 0x30, kLocalPlayers = 0x30, kPcPtr = 0x30;
constexpr int kPawnPtr = 0x30, kAckPawn = 0x38, kPlayer = 0x40, kOrigPc = 0x48;
constexpr int kNoise = 0x38, kMaxNoise = 0x3C, kSpeed = 0x40, kDetected = 0x44, kStealthComp = 0x48, kStealthComp2 = 0x50,
              kAlertLevel = 0x58;                               // the hero
constexpr int kVisibility = 0x38, kSuspicion = 0x40;            // the component: a double, a float

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("solide_force_test — Force field and the stealth-meter finder over a fake world\n");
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
    InitPool();
    g_cachedUEVersion = 505;

    const uintptr_t cActor = Class("Actor", 0, Props({ { "BoolProperty", "bHidden", kHidden, 1, { 1, 0, kHiddenBit, kHiddenBit } } }), 0x34);
    // HealthRegenRate is declared ahead of Health, and bCanSeePlayer has no exact sibling bCanSee.
    const uintptr_t cEnemy = Class("Enemy", cActor, Props({
        { "FloatProperty", "HealthRegenRate", kRegen, 4 },
        { "FloatProperty", "Health", kHealth, 4 },
        { "FloatProperty", "Shield", kShield, 4 },
        { "DoubleProperty", "Power", kPower, 8 },
        { "IntProperty", "Level", kLevel, 4 },
        { "Int8Property", "Mood", kMood, 1 },
        { "ByteProperty", "Rank", kRank, 1 },
        { "Int16Property", "Short", kShort, 2 },
        { "Int64Property", "Ticks", kTicks, 8 },
        { "ObjectProperty", "TargetActor", kTarget, 8 },
        { "WeakObjectProperty", "WeakTarget", kWeak, 8 },
        { "WeakObjectProperty", "RemoteTarget", kRemoteWeak, 16 },
        { "SoftObjectProperty", "SoftTarget", kSoft, 0x28 },
        { "BoolProperty", "bCanSeePlayer", kSee, 1, { 1, 0, kSeeBit, kSeeBit } },
        { "BoolProperty", "bNative", kNative, 1, { 1, 0, 0x01, 0xFF } },
        { "BoolProperty", "bNoLayout", kNoLayout, 1 },
        // A byte property whose memory past the property's own end reads as a bool's layout.
        { "ByteProperty", "Flags", kFlags, 1, { 1, 0, 0x01, 0xFF } },
        { "IntProperty", "Ammo", kAmmo, 4, {}, 3 },
        { "BoolProperty", "bSlots", kSlots, 1, { 1, 0, 0x01, 0xFF }, 2 },
        { "ObjectProperty", "Links", kLinks, 8, {}, 2 } }), kEnemySize);
    const uintptr_t cBpEnemy = Class("BP_Enemy_C", cEnemy, 0, kEnemySize);
    // Named like an enemy, derived from the actor alone, with the same field.
    const uintptr_t cProjectile = Class("EnemyProjectile", cActor, Props({ { "FloatProperty", "Health", kHealth, 4 } }), 0x40);

    auto mkEnemy = [&](const char* name, float health, uintptr_t cls, uint32_t flags = 0) {
        const uintptr_t e = Obj(cls, name, flags);
        B(e)[kHidden] = 0xA1;   // bHidden clear, its neighbours mixed
        PutF(e, kRegen, 1.5f); PutF(e, kHealth, health); PutF(e, kShield, 7.0f);
        PutD(e, kPower, 2.5);
        Put32(e, kLevel, 12); B(e)[kMood] = 3; B(e)[kRank] = 4; B(e)[kShort] = 0x11; B(e)[kShort + 1] = 0x22;
        Put64(e, kTicks, 5000); Put64(e, kAfterTicks, 0x5A5A5A5A5A5A5A5All);
        PutP(e, kTarget, 0xABCDEF00ull);
        Put32(e, kWeak, 77); Put32(e, kWeak + 4, 1234);
        Put32(e, kRemoteWeak, 78); Put32(e, kRemoteWeak + 4, 1235);
        PutP(e, kSoft, 0x1122334455667788ull);
        B(e)[kSee] = 0x52;   // bCanSeePlayer clear, its neighbours mixed
        B(e)[kNative] = 0; B(e)[kNoLayout] = 0; B(e)[kFlags] = 0;
        for (int i = 0; i < 3; ++i) Put32(e, kAmmo + 4 * i, 10 * (i + 1));
        B(e)[kSlots] = 0; B(e)[kSlots + 1] = 0; B(e)[kSlots + 2] = 0x5A;
        PutP(e, kLinks, 0xAAAA0000ull); PutP(e, kLinks + 8, 0xBBBB0000ull);
        return e;
    };
    const uintptr_t e1 = mkEnemy("BP_Enemy_C_1", 100.0f, cBpEnemy);
    const uintptr_t e2 = mkEnemy("BP_Enemy_C_2", 80.0f, cBpEnemy);
    const uintptr_t base = mkEnemy("Enemy_3", 60.0f, cEnemy);
    const uintptr_t shot = mkEnemy("EnemyProjectile_4", 5.0f, cProjectile);
    const uintptr_t cdo = mkEnemy("Default__BP_Enemy_C", 100.0f, cBpEnemy, Grimoire::RF_CLASS_DEFAULT_OBJECT);
    const uintptr_t sub = mkEnemy("EnemyTemplate", 100.0f, cBpEnemy);   // a class default object's subobject
    PutP(sub, DynOff::UOBJECT_OUTER, cdo);
    const std::vector<uintptr_t> all = { cdo, sub, e1, shot, e2, base };
    const std::vector<uintptr_t> held3 = { e1, e2, base };
    Pool(all);
    // Every enemy back to the values above, between blocks.
    auto fresh = [&] {
        const float h[] = { 100.0f, 80.0f, 60.0f };
        for (int i = 0; i < 3; ++i) {
            const uintptr_t t = mkEnemy("scratch", h[i], cBpEnemy);
            memcpy(B(held3[i]) + kHidden, B(t) + kHidden, kEnemySize - kHidden);
        }
        Pool(all);
    };

    static uintptr_t gworldSlot = 0;
    const uintptr_t cWorld = Class("World", 0, Props({ { "ObjectProperty", "OwningGameInstance", kOgi, 8 } }), 0x38);
    const uintptr_t world = Obj(cWorld, "World_0");
    gworldSlot = world;

    using namespace Solide;
    auto state = [](const char* cls, const char* field, ForcedFieldInfo& out) {
        std::vector<ForcedFieldInfo> v;
        GetState(v);
        for (const auto& f : v) if (f.className == cls && f.fieldName == field) { out = f; return true; }
        return false;
    };
    auto jobs = [] { std::vector<ForcedFieldInfo> v; GetState(v); return static_cast<int>(v.size()); };
    auto release = [](const char* cls, const char* field) {
        const int32_t rc = RemoveForce(cls, field);
        check("(cleanup) RemoveForce answers FR_OK", rc == FR_OK, num(rc));
    };
    auto clear = [] { const int32_t rc = ClearAll(); check("(cleanup) ClearAll answers FR_OK", rc == FR_OK, num(rc)); };
    const double kNaN = std::numeric_limits<double>::quiet_NaN(), kInf = std::numeric_limits<double>::infinity();
    // One hold over the three enemies: its answer, then every enemy's field, then its release and every field again.
    auto roundTrip = [&](const char* what, const char* field, int32_t kind, double value,
                         const std::function<bool(uintptr_t)>& forced) {
        std::vector<std::vector<uint8_t>> before;
        for (uintptr_t e : held3) before.emplace_back(B(e) + kHidden, B(e) + kEnemySize);
        const int32_t rc = AddForce("Enemy", field, kind, value);
        check((std::string(what) + ": held on the three").c_str(), rc == 3, num(rc));
        bool ok = true;
        for (uintptr_t e : held3) ok = ok && forced(e);
        check((std::string(what) + ": the value is in every field").c_str(), ok);
        release("Enemy", field);
        ok = true;
        for (size_t i = 0; i < held3.size(); ++i)
            ok = ok && std::equal(before[i].begin(), before[i].end(), B(held3[i]) + kHidden);
        check((std::string(what) + ": the release puts back every byte").c_str(), ok);
    };

    {   blk("INIT - no GWorld: a hold is refused and nothing is kept");
        g_cachedGWorld = 0;
        int32_t rc = AddForce("Enemy", "Health", K_NUMERIC, 9);
        check("INIT: AddForce -- FR_ERR_NOT_INIT", rc == FR_ERR_NOT_INIT, num(rc));
        std::vector<StealthCandidate> c(1);
        rc = FindStealthMeter(c);
        check("INIT: FindStealthMeter -- FR_ERR_NOT_INIT, and the list is emptied", rc == FR_ERR_NOT_INIT && c.empty(), num(rc));
        check("INIT: nothing was written or kept", GetF(e1, kHealth) == 100.0f && jobs() == 0);
        g_cachedGWorld = reinterpret_cast<uintptr_t>(&gworldSlot);
    }

    {   blk("ARGS - a missing name or an unknown kind is refused");
        check("ARGS: AddForce without a class", AddForce(nullptr, "Health", K_NUMERIC, 9) == FR_ERR_BAD_ARGS
              && AddForce("", "Health", K_NUMERIC, 9) == FR_ERR_BAD_ARGS);
        check("ARGS: AddForce without a field", AddForce("Enemy", nullptr, K_NUMERIC, 9) == FR_ERR_BAD_ARGS
              && AddForce("Enemy", "", K_NUMERIC, 9) == FR_ERR_BAD_ARGS);
        check("ARGS: a kind below and above the three", AddForce("Enemy", "Health", -1, 9) == FR_ERR_BAD_KIND
              && AddForce("Enemy", "Health", 3, 9) == FR_ERR_BAD_KIND);
        check("ARGS: RemoveForce without a name", RemoveForce(nullptr, "Health") == FR_ERR_BAD_ARGS
              && RemoveForce("Enemy", nullptr) == FR_ERR_BAD_ARGS);
        check("ARGS: RemoveForce of a hold that is not there -- FR_OK", RemoveForce("Enemy", "Health") == FR_OK);
        check("ARGS: nothing was written or kept", GetF(e1, kHealth) == 100.0f && jobs() == 0);
    }

    {   blk("ARRAY - one value of a property that has a fixed number of them");   // [FIXED-ARRAY-REST-2026-12-23]
        const auto ammo = [](uintptr_t e) {
            std::string s;
            for (int i = 0; i < 3; ++i) s += num(Get32(e, kAmmo + 4 * i)) + " ";
            return s;
        };
        roundTrip("ARRAY a number's third value", "Ammo[2]", K_NUMERIC, 99, [&](uintptr_t e) { return ammo(e) == "10 20 99 "; });
        roundTrip("ARRAY ...in any case", "aMMO[1]", K_NUMERIC, 99, [&](uintptr_t e) { return ammo(e) == "10 99 30 "; });
        roundTrip("ARRAY the property's name alone is its first value", "Ammo", K_NUMERIC, 99, [&](uintptr_t e) { return ammo(e) == "99 20 30 "; });
        roundTrip("ARRAY a bool's second value", "bSlots[1]", K_BOOL, 1,
                  [&](uintptr_t e) { return B(e)[kSlots] == 0 && B(e)[kSlots + 1] == 1 && B(e)[kSlots + 2] == 0x5A; });
        fresh();
        check("ARRAY a pointer's second value: held on the three", AddForce("Enemy", "Links[1]", K_OBJECT_NULL, 0) == 3);
        check("ARRAY ...and it alone is null", static_cast<uint64_t>(Get64(e1, kLinks)) == 0xAAAA0000ull && Get64(e1, kLinks + 8) == 0);
        clear(); fresh();
        for (const char* none : { "Ammo[3]", "Ammo[-1]", "Ammo[]", "Ammo[x]", "Ammo[1", "Ammo[01]", "Ammo[4294967297]", "Health[0]", "[0]" }) {
            const int32_t rc = AddForce("Enemy", none, K_NUMERIC, 99);
            check((std::string("ARRAY no such value: ") + none).c_str(), rc == 0 && ammo(e1) == "10 20 30 " && GetF(e1, kHealth) == 100.0f, num(rc) + " " + ammo(e1));
            clear(); fresh();
        }
        ForcedFieldInfo st;
        check("ARRAY a hold names its value and where it is", AddForce("Enemy", "Ammo[2]", K_NUMERIC, 5) == 3 && state("Enemy", "Ammo[2]", st) && st.sampleOffset == kAmmo + 8, num(st.sampleOffset));
        check("ARRAY two values are two fields", AddForce("Enemy", "Ammo[1]", K_NUMERIC, 6) == 3 && ammo(e1) == "10 6 5 ", ammo(e1));
        release("Enemy", "Ammo[2]");
        check("ARRAY ...and one's release leaves the other", ammo(e1) == "10 6 30 ", ammo(e1));
        clear(); fresh();
        // The first value has two names, and is one field: one hold, whichever of them it is asked for and released by.
        for (const bool plainFirst : { true, false }) {
            const char* const one = plainFirst ? "Ammo" : "Ammo[0]";
            const char* const two = plainFirst ? "Ammo[0]" : "Ammo";
            check("ARRAY both names hold", AddForce("Enemy", one, K_NUMERIC, 7) == 3 && AddForce("Enemy", two, K_NUMERIC, 8) == 3);
            std::vector<ForcedFieldInfo> all;
            check("ARRAY ...one hold, by the property's own name", GetState(all) == FR_OK && all.size() == 1 && all[0].fieldName == "Ammo" && all[0].value == 8, num(static_cast<int64_t>(all.size())));
            check("ARRAY ...at the later value", ammo(e1) == "8 20 30 ", ammo(e1));
            release("Enemy", one);
            check("ARRAY ...and either name ends it", ammo(e1) == "10 20 30 " && GetState(all) == FR_OK && all.empty(), ammo(e1));
            clear(); fresh();
        }
    }

    {   blk("NUMERIC - every numeric type is written at its own width and put back");
        roundTrip("NUMERIC float", "Health", K_NUMERIC, 9.5, [&](uintptr_t e) { return GetF(e, kHealth) == 9.5f; });
        roundTrip("NUMERIC double", "Power", K_NUMERIC, 1e200, [&](uintptr_t e) { return GetD(e, kPower) == 1e200; });
        roundTrip("NUMERIC int32", "Level", K_NUMERIC, -2147483648.0, [&](uintptr_t e) { return static_cast<int32_t>(Get32(e, kLevel)) == INT32_MIN; });
        roundTrip("NUMERIC int32 max", "Level", K_NUMERIC, 2147483647.0, [&](uintptr_t e) { return static_cast<int32_t>(Get32(e, kLevel)) == INT32_MAX; });
        roundTrip("NUMERIC int8", "Mood", K_NUMERIC, -5, [&](uintptr_t e) { return B(e)[kMood] == 0xFB && B(e)[kRank] == 4; });
        roundTrip("NUMERIC byte", "Rank", K_NUMERIC, 255, [&](uintptr_t e) { return B(e)[kRank] == 255 && B(e)[kShort] == 0x11; });
        roundTrip("NUMERIC int64", "Ticks", K_NUMERIC, 9007199254740992.0, [&](uintptr_t e) { return Get64(e, kTicks) == 9007199254740992ll; });
        roundTrip("NUMERIC int64 low", "Ticks", K_NUMERIC, -9007199254740992.0, [&](uintptr_t e) { return Get64(e, kTicks) == -9007199254740992ll; });
        roundTrip("NUMERIC a fraction into an integer rounds", "Level", K_NUMERIC, 2.6, [&](uintptr_t e) { return Get32(e, kLevel) == 3; });
        for (uintptr_t e : held3) Put32(e, kLevel, 2);
        roundTrip("NUMERIC a negative half, away from zero", "Level", K_NUMERIC, -2.5, [&](uintptr_t e) { return static_cast<int32_t>(Get32(e, kLevel)) == -3; });
        roundTrip("NUMERIC a half next to the present value rounds up all the same", "Level", K_NUMERIC, 2.5, [&](uintptr_t e) { return Get32(e, kLevel) == 3; });
        fresh();
    }

    {   blk("RANGE - a value the field cannot hold is refused and never written");
        struct { const char* field; double value; } bad[] = {
            { "Mood", 128 }, { "Mood", -129 }, { "Rank", 256 }, { "Rank", -1 }, { "Level", 2147483648.0 },
            { "Level", -2147483649.0 }, { "Ticks", 9007199254740994.0 }, { "Ticks", -9007199254740994.0 },
            { "Health", 1e300 }, { "Health", -1e300 } };
        for (const auto& b : bad) {
            const int32_t rc = AddForce("Enemy", b.field, K_NUMERIC, b.value);
            check((std::string("RANGE ⭐: ") + b.field + " = " + num(b.value) + " -- FR_ERR_WRITE, not kept").c_str(),
                  rc == FR_ERR_WRITE && jobs() == 0, num(rc));
            if (jobs()) clear();
        }
        check("RANGE: a float's own largest value fits it", AddForce("Enemy", "Shield", K_NUMERIC, FLT_MAX) == 3 && GetF(e1, kShield) == FLT_MAX);
        clear();
        check("RANGE: nothing was written", GetF(e1, kHealth) == 100.0f && B(e1)[kMood] == 3 && B(e1)[kRank] == 4
              && Get32(e1, kLevel) == 12 && Get64(e1, kTicks) == 5000, num(GetF(e1, kHealth)));
        fresh();
        for (double v : { kNaN, kInf, -kInf }) {
            for (const char* f : { "Health", "Power", "Level" }) {
                const int32_t rc = AddForce("Enemy", f, K_NUMERIC, v);
                check((std::string("RANGE ⭐: ") + f + " = " + num(v) + " -- FR_ERR_BAD_ARGS, not kept").c_str(),
                      rc == FR_ERR_BAD_ARGS && jobs() == 0, num(rc));
                if (jobs()) clear();
            }
        }
        check("RANGE: a value that is no number is refused before any instance exists",
              AddForce("NoSuchClass", "Health", K_NUMERIC, kNaN) == FR_ERR_BAD_ARGS && jobs() == 0);
        if (jobs()) clear();
        check("RANGE: nothing was written by them", GetF(e1, kHealth) == 100.0f && GetD(e1, kPower) == 2.5 && Get32(e1, kLevel) == 12);
        fresh();
    }

    {   blk("SMALL - a held field reads the value asked for, however close to it the field was");
        for (uintptr_t e : held3) PutF(e, kHealth, 0.0f);
        int32_t rc = AddForce("Enemy", "Health", K_NUMERIC, 0.00005);
        check("SMALL ⭐: 0.00005 over 0 is written", rc == 3 && GetF(e1, kHealth) == 0.00005f, num(GetF(e1, kHealth)));
        clear();
        check("SMALL: ...and the release puts 0 back", GetF(e1, kHealth) == 0.0f, num(GetF(e1, kHealth)));
        for (uintptr_t e : held3) PutF(e, kHealth, std::numeric_limits<float>::quiet_NaN());
        rc = AddForce("Enemy", "Health", K_NUMERIC, 50);
        check("SMALL ⭐: a field that reads NaN is written", rc == 3 && GetF(e1, kHealth) == 50.0f, num(GetF(e1, kHealth)));
        clear();
        check("SMALL ⭐: ...and gets its NaN back", std::isnan(GetF(e1, kHealth)), num(GetF(e1, kHealth)));
        fresh();
        // 0.1 is no float and no double exactly: a hold compared against the number, not the stored bytes, never settles.
        const size_t w0 = warnCount();
        check("SMALL: 0.1 in a float", AddForce("Enemy", "Health", K_NUMERIC, 0.1) == 3 && GetF(e1, kHealth) == 0.1f);
        settle();
        check("SMALL: ...settles: no re-write is logged", warnsSince(w0, "re-asserted") == 0);
        clear();
        fresh();
    }

    {   blk("INT64 - an original value a double cannot carry is put back bit for bit");
        const int64_t ticks = 638000000000000001ll;   // FDateTime's scale
        for (uintptr_t e : held3) Put64(e, kTicks, ticks);
        check("INT64: held at 0", AddForce("Enemy", "Ticks", K_NUMERIC, 0) == 3 && Get64(e1, kTicks) == 0);
        release("Enemy", "Ticks");
        check("INT64 ⭐: released to 638000000000000001", Get64(e1, kTicks) == ticks && Get64(e2, kTicks) == ticks,
              std::to_string(Get64(e1, kTicks)));
        check("INT64: the neighbour is untouched", Get64(e1, kAfterTicks) == 0x5A5A5A5A5A5A5A5All);
        // 2^53 and 2^53 + 1 are one double: the field one off the target is still not the target.
        for (uintptr_t e : held3) Put64(e, kTicks, 9007199254740993ll);
        check("INT64 ⭐: 2^53 over 2^53 + 1 is written", AddForce("Enemy", "Ticks", K_NUMERIC, 9007199254740992.0) == 3
              && Get64(e1, kTicks) == 9007199254740992ll, std::to_string(Get64(e1, kTicks)));
        clear();
        fresh();
    }

    {   blk("BOOL - a packed bit, a native byte; ON and OFF, each instance's own value back");
        roundTrip("BOOL packed ON", "bCanSeePlayer", K_BOOL, 1, [&](uintptr_t e) { return B(e)[kSee] == (0x52 | kSeeBit); });
        roundTrip("BOOL packed ON, declared by the ancestor", "bHidden", K_BOOL, 1, [&](uintptr_t e) { return B(e)[kHidden] == (0xA1 | kHiddenBit); });
        roundTrip("BOOL native ON", "bNative", K_BOOL, 1, [&](uintptr_t e) { return B(e)[kNative] == 1; });
        B(e1)[kSee] |= kSeeBit;   // the first sees the player, the others do not
        roundTrip("BOOL packed OFF, over a mix", "bCanSeePlayer", K_BOOL, 0, [&](uintptr_t e) { return B(e)[kSee] == 0x52; });
        ForcedFieldInfo f;
        check("BOOL: held", AddForce("Enemy", "bCanSeePlayer", K_BOOL, 1) == 3 && state("Enemy", "bCanSeePlayer", f));
        check("BOOL: the sample names the first enemy and the bool's byte", f.sampleOwner == e1 && f.sampleOffset == kSee,
              hex(f.sampleOwner) + " @" + num(f.sampleOffset));
        clear();
        fresh();
    }

    {   blk("EXACT - a hold takes the field of that very name and type, or nothing");
        check("EXACT: Health, not HealthRegenRate declared ahead of it", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3
              && GetF(e1, kHealth) == 9.0f && GetF(e1, kRegen) == 1.5f);
        clear();
        int32_t rc = AddForce("Enemy", "Heal", K_NUMERIC, 9);
        check("EXACT: a part of a numeric name holds nothing", rc == 0 && GetF(e1, kHealth) == 100.0f && GetF(e1, kRegen) == 1.5f, num(rc));
        clear();
        rc = AddForce("Enemy", "Target", K_OBJECT_NULL, 0);
        check("EXACT: a part of a pointer's name holds nothing", rc == 0 && Get64(e1, kTarget) == 0xABCDEF00ll, num(rc));
        clear();
        rc = AddForce("Enemy", "bCanSee", K_BOOL, 1);
        check("EXACT ⭐: a part of a bool's name holds nothing", rc == 0 && B(e1)[kSee] == 0x52, num(rc) + " " + num(B(e1)[kSee]));
        clear();
        fresh();
        rc = AddForce("Enemy", "Flags", K_BOOL, 1);
        check("EXACT ⭐: kind bool on a byte property -- FR_ERR_REFLECT, not kept, not written",
              rc == FR_ERR_REFLECT && jobs() == 0 && B(e1)[kFlags] == 0, num(rc) + " " + num(B(e1)[kFlags]));
        if (jobs()) clear();
        rc = AddForce("Enemy", "Health", K_BOOL, 1);
        check("EXACT ⭐: kind bool on a float -- FR_ERR_REFLECT, not kept", rc == FR_ERR_REFLECT && jobs() == 0 && GetF(e1, kHealth) == 100.0f, num(rc));
        if (jobs()) clear();
        rc = AddForce("Enemy", "bNoLayout", K_BOOL, 1);
        check("EXACT ⭐: a bool whose bit cannot be told -- FR_ERR_REFLECT, not kept",
              rc == FR_ERR_REFLECT && jobs() == 0 && B(e1)[kNoLayout] == 0, num(rc));
        if (jobs()) clear();
        for (const char* f : { "TargetActor", "bCanSeePlayer", "Short", "SoftTarget" }) {
            rc = AddForce("Enemy", f, K_NUMERIC, 1);
            check((std::string("EXACT: kind numeric on ") + f + " -- FR_ERR_REFLECT, not kept").c_str(), rc == FR_ERR_REFLECT && jobs() == 0, num(rc));
        }
        fresh();
    }

    {   blk("NULL - a strong pointer to 0, a stock weak pointer to the engine's own null, the rest refused");
        check("NULL: a strong pointer", AddForce("Enemy", "TargetActor", K_OBJECT_NULL, 5) == 3 && Get64(e1, kTarget) == 0 && Get64(base, kTarget) == 0);
        size_t w1 = warnCount();
        settle();
        check("NULL: ...left alone while it is null", warnsSince(w1, "re-asserted") == 0);
        PutP(e1, kTarget, 0xBEEF0000ull);
        check("NULL: ...held against the game", waitFor([&] { return Get64(e1, kTarget) == 0; }, 3000));
        check("NULL: ...and the drift is logged", waitFor([&] { return warnsSince(w1, "re-asserted") == 1; }, 1000));
        StopWorker();
        Slot(2, 0); Slot(6, e1); Count(7);   // e1 is dead; a new enemy has its address, under another index
        PutP(e1, kTarget, 0xBEEF0000ull);
        w1 = warnCount();
        check("NULL: (another hold starts the worker)", AddForce("Enemy", "Shield", K_NUMERIC, 30) == 3);
        check("NULL: the new enemy's pointer is cleared", waitFor([&] { return Get64(e1, kTarget) == 0; }, 3000));
        settle();
        check("NULL: ...a first write, not the game's doing", warnsSince(w1, "re-asserted") == 0);
        release("Enemy", "Shield");
        StopWorker();
        Slot(6, 0);
        Pool(all);
        PutP(e2, kTarget, 0xBEEF0000ull);
        release("Enemy", "TargetActor");
        check("NULL: ...not given back on release, and nothing more is written", Get64(e1, kTarget) == 0 && Get64(e2, kTarget) == 0xBEEF0000ll);
        check("NULL ⭐: a weak pointer on 5.5 -- index 0, serial 0", AddForce("Enemy", "WeakTarget", K_OBJECT_NULL, 0) == 3
              && Get32(e1, kWeak) == 0 && Get32(e1, kWeak + 4) == 0 && Get32(e1, kRemoteWeak) == 78);
        ForcedFieldInfo f;
        check("NULL: the sample is the pointer", state("Enemy", "WeakTarget", f) && f.sampleOwner == e1 && f.sampleOffset == kWeak);
        size_t w0 = warnCount();
        settle();
        check("NULL: a pointer already null is not re-written", warnsSince(w0, "re-asserted") == 0);
        Put32(e1, kWeak + 4, 4321);
        check("NULL: a weak pointer the game sets again is cleared, and logged", waitFor([&] { return Get32(e1, kWeak + 4) == 0; }, 3000)
              && waitFor([&] { return warnsSince(w0, "re-asserted") == 1; }, 1000));
        clear();
        fresh();
        g_cachedUEVersion = 427;
        Put32(e2, kWeak + 4, 0);   // already null, with an index of its own
        check("NULL ⭐: a weak pointer on 4.27 -- index -1, serial 0", AddForce("Enemy", "WeakTarget", K_OBJECT_NULL, 0) == 3
              && Get32(e1, kWeak) == 0xFFFFFFFFu && Get32(e1, kWeak + 4) == 0);
        check("NULL: ...and one with serial 0 is null as it stands", Get32(e2, kWeak) == 77);
        clear();
        g_cachedUEVersion = 505;
        fresh();
        for (const char* n : { "RemoteTarget", "SoftTarget", "Health" }) {
            const int32_t rc = AddForce("Enemy", n, K_OBJECT_NULL, 0);
            check((std::string("NULL ⭐: ") + n + " -- FR_ERR_WEAK_PTR, not kept").c_str(), rc == FR_ERR_WEAK_PTR && jobs() == 0, num(rc));
        }
        check("NULL: nothing of theirs was written", Get32(e1, kRemoteWeak) == 78 && Get64(e1, kSoft) == 0x1122334455667788ll && GetF(e1, kHealth) == 100.0f);
        fresh();
    }

    {   blk("POOL - the class and what derives from it; never a template, never a class that is only named alike");
        ForcedFieldInfo f;
        int32_t rc = AddForce("Enemy", "Health", K_NUMERIC, 9);
        check("POOL ⭐: the subclass's instances and the class's own", rc == 3 && GetF(e1, kHealth) == 9.0f && GetF(e2, kHealth) == 9.0f && GetF(base, kHealth) == 9.0f, num(rc));
        check("POOL ⭐: a class default object and its subobject are not written", GetF(cdo, kHealth) == 100.0f && GetF(sub, kHealth) == 100.0f);
        check("POOL ⭐: EnemyProjectile, no enemy, is not written", GetF(shot, kHealth) == 5.0f);
        check("POOL: the state says 3 held, 2 templates passed over, not capped", state("Enemy", "Health", f) && f.held == 3
              && f.templatesSkipped == 2 && !f.poolTruncated && f.kind == K_NUMERIC && f.value == 9.0, num(f.held) + " " + num(f.templatesSkipped));
        check("POOL: ...sampled at the first enemy", f.sampleOwner == e1 && f.sampleOffset == kHealth, hex(f.sampleOwner));
        clear();
        check("POOL: each gets its own value back", GetF(e1, kHealth) == 100.0f && GetF(e2, kHealth) == 80.0f && GetF(base, kHealth) == 60.0f);
        rc = AddForce("BP_Enemy_C", "Health", K_NUMERIC, 9);
        check("POOL: the subclass alone leaves the base class's instance", rc == 2 && GetF(base, kHealth) == 60.0f, num(rc));
        clear();
        Pool({ cdo, sub });
        rc = AddForce("Enemy", "Health", K_NUMERIC, 9);
        check("POOL: only templates -- armed on nothing, and it says so", rc == 0 && state("Enemy", "Health", f) && f.held == 0
              && f.templatesSkipped == 2 && f.sampleOwner == 0 && f.sampleOffset == -1);
        clear();
        fresh();
    }

    {   blk("WORKER - the hold is kept against the game, takes a new spawn, and is quiet otherwise");
        size_t w0 = warnCount();
        check("WORKER: held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        settle();
        check("WORKER: a value the game leaves alone is not re-written", warnsSince(w0, "re-asserted") == 0);
        PutF(e2, kHealth, 70.0f);
        check("WORKER ⭐: a value the game writes is put back", waitFor([&] { return GetF(e2, kHealth) == 9.0f; }, 3000), num(GetF(e2, kHealth)));
        check("WORKER: ...and logged as drift 1", waitFor([&] { return warnsSince(w0, "(drift #1)") == 1; }, 1000));
        const uintptr_t late = mkEnemy("BP_Enemy_C_9", 45.0f, cBpEnemy);
        Slot(6, late); Count(7);
        check("WORKER ⭐: a new spawn is held", waitFor([&] { return GetF(late, kHealth) == 9.0f; }, 3000), num(GetF(late, kHealth)));
        ForcedFieldInfo f;
        check("WORKER: ...and counted", waitFor([&] { return state("Enemy", "Health", f) && f.held == 4; }, 3000), num(f.held));
        g_initInProgress.store(true);
        settle();
        PutF(e2, kHealth, 70.0f);
        settle();
        check("WORKER: no tick while an init moves the object array", GetF(e2, kHealth) == 70.0f);
        g_initInProgress.store(false);
        check("WORKER: ...and the ticks resume", waitFor([&] { return GetF(e2, kHealth) == 9.0f; }, 3000));
        release("Enemy", "Health");
        check("WORKER ⭐: the release gives the new spawn its own value", GetF(late, kHealth) == 45.0f, num(GetF(late, kHealth)));
        PutF(e2, kHealth, 33.0f);
        settle();
        check("WORKER: nothing re-asserts after the release", GetF(e2, kHealth) == 33.0f && jobs() == 0);

        fresh();
        w0 = warnCount();
        check("WORKER: a bool held ON", AddForce("Enemy", "bCanSeePlayer", K_BOOL, 1) == 3);
        settle();
        check("WORKER: ...quiet while it stays", warnsSince(w0, "re-asserted") == 0);
        B(e1)[kSee] = 0x52;
        check("WORKER: a bit the game clears is set again", waitFor([&] { return B(e1)[kSee] == (0x52 | kSeeBit); }, 3000));
        check("WORKER: ...and logged", waitFor([&] { return warnsSince(w0, "re-asserted") >= 1; }, 1000));
        clear();
        fresh();
    }

    {   blk("ARMED - a hold on a class with no instance waits, and applies when one spawns");
        Pool({});
        const size_t armed = warnCount();
        const int32_t rc = AddForce("Enemy", "Health", K_NUMERIC, 9);
        check("ARMED: 0 held, kept", rc == 0 && jobs() == 1, num(rc));
        Pool(all);
        check("ARMED ⭐: held once they spawn", waitFor([&] { return GetF(e1, kHealth) == 9.0f && GetF(base, kHealth) == 9.0f; }, 3000));
        settle();
        check("ARMED: ...a first write, not the game's doing", warnsSince(armed, "re-asserted") == 0);
        clear();
        check("ARMED: ...and released to their own values", GetF(e1, kHealth) == 100.0f && GetF(base, kHealth) == 60.0f);
        for (int i = 0; i < 8; ++i) Slot(i, 0);
        Pool({});
        fresh();
        Pool({});
        size_t w0 = warnCount();
        check("ARMED: a value the field will not take, no enemy there to say so", AddForce("Enemy", "Mood", K_NUMERIC, 200) == 0 && jobs() == 1);
        settle();
        check("ARMED: nothing to say while there is none", warnCount() == w0);
        Pool(all);
        check("ARMED ⭐: once they spawn the log says it is refused", waitFor([&] { return warnsSince(w0, "Enemy::Mood is held on no instance") == 1; }, 3000));
        settle();
        check("ARMED: ...once", warnsSince(w0, "held on no instance") == 1 && B(e1)[kMood] == 3);
        clear();
        fresh();
    }

    {   blk("REUSE - an address the pool dropped starts afresh when an object takes it again");
        check("REUSE: held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        Slot(4, 0);   // e2 destroyed
        ForcedFieldInfo f;
        check("REUSE: two held", waitFor([&] { return state("Enemy", "Health", f) && f.held == 2; }, 3000));
        PutF(e2, kHealth, 55.0f);   // a new enemy at the same address
        Slot(4, e2);
        check("REUSE: the new one is held", waitFor([&] { return GetF(e2, kHealth) == 9.0f; }, 3000));
        clear();
        check("REUSE ⭐: ...and gets its own 55 back, not the old 80", GetF(e2, kHealth) == 55.0f, num(GetF(e2, kHealth)));
        fresh();
        check("REUSE: held again", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        StopWorker();
        const uintptr_t stranger = mkEnemy("BP_Enemy_C_7", 44.0f, cBpEnemy);
        Slot(5, stranger);
        clear();
        check("REUSE: a release writes nothing into an enemy it never held", GetF(stranger, kHealth) == 44.0f);
        fresh();
        check("REUSE: held, renamed, met, then written by the game", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        StopWorker();
        Put32(e2, Grimoire::OFF_UOBJECT_NAME + DynOff::FNAME_NUMBER, 8);
        check("REUSE: (met)", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        StopWorker();
        PutF(e2, kHealth, 70.0f);
        check("REUSE: (put back)", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        clear();
        check("REUSE ⭐: what the game writes after a rename is no original", GetF(e2, kHealth) == 80.0f, num(GetF(e2, kHealth)));
        Put32(e2, Grimoire::OFF_UOBJECT_NAME + DynOff::FNAME_NUMBER, 0);
        fresh();
        check("REUSE: held, then hit by the game right before the release", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        StopWorker();
        PutF(e1, kHealth, 4.0f);
        clear();
        check("REUSE ⭐: ...the original comes back, not the hit", GetF(e1, kHealth) == 100.0f, num(GetF(e1, kHealth)));
        fresh();
        check("REUSE: held, and a new enemy in a dead one's place", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        StopWorker();
        Put32(e2, Grimoire::OFF_UOBJECT_NAME + DynOff::FNAME_NUMBER, 8);
        PutF(e2, kHealth, 55.0f);
        const size_t w0 = warnCount();
        check("REUSE: (another hold starts the worker)", AddForce("Enemy", "Shield", K_NUMERIC, 30) == 3);
        check("REUSE: the worker holds it", waitFor([&] { return GetF(e2, kHealth) == 9.0f; }, 3000));
        settle();
        check("REUSE: ...which is no re-write by the game", warnsSince(w0, "re-asserted") == 0);
        clear();
        Put32(e2, Grimoire::OFF_UOBJECT_NAME + DynOff::FNAME_NUMBER, 0);
        fresh();
        // The engine hands out the last freed index first, so a new object can take the dead one's address AND index
        // between two ticks. `tick`: does the hold meet it before the release?
        const auto numberAt = Grimoire::OFF_UOBJECT_NAME + DynOff::FNAME_NUMBER;
        for (int tick = 0; tick < 2; ++tick) {
            const std::string when = tick ? ", met by a tick" : ", released before a tick";
            check("REUSE: held once more", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
            StopWorker();
            Put32(e2, numberAt, 8);          // BP_Enemy_C_2 is dead; this is BP_Enemy_C_7, in its place
            PutF(e2, kHealth, 55.0f);
            if (tick) check("REUSE: the new enemy is held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3 && GetF(e2, kHealth) == 9.0f);
            clear();
            check(("REUSE ⭐: a new enemy in a dead one's place and index gets its own value" + when).c_str(), GetF(e2, kHealth) == 55.0f, num(GetF(e2, kHealth)));
            Put32(e2, numberAt, 0);
            fresh();
            check("REUSE: held, another base name", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
            StopWorker();
            const int32_t e2Name = static_cast<int32_t>(Get32(e2, Grimoire::OFF_UOBJECT_NAME));
            Put32(e2, Grimoire::OFF_UOBJECT_NAME, FName("BP_Enemy_Placed"));
            PutF(e2, kHealth, 55.0f);
            if (tick) check("REUSE: that one is held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
            clear();
            check(("REUSE ⭐: a new enemy told apart by its base name alone" + when).c_str(), GetF(e2, kHealth) == 55.0f, num(GetF(e2, kHealth)));
            Put32(e2, Grimoire::OFF_UOBJECT_NAME, e2Name);
            fresh();
            B(e2)[kSee] = 0x52 | kSeeBit;
            check("REUSE: a bool held ON over an enemy that has it ON", AddForce("Enemy", "bCanSeePlayer", K_BOOL, 1) == 3);
            StopWorker();
            Put32(e2, numberAt, 8);
            B(e2)[kSee] = 0x52;
            if (tick) check("REUSE: the new enemy's bit is held", AddForce("Enemy", "bCanSeePlayer", K_BOOL, 1) == 3);
            clear();
            check(("REUSE ⭐: ...and the new enemy's OFF is what it gets back" + when).c_str(), B(e2)[kSee] == 0x52, num(B(e2)[kSee]));
            Put32(e2, numberAt, 0);
            fresh();
            check("REUSE: and held again", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
            StopWorker();
            PutP(e2, Grimoire::OFF_UOBJECT_CLASS, cProjectile);   // the same, but no enemy at all
            PutF(e2, kHealth, 5.0f);
            if (tick) check("REUSE: it is not held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 2);
            clear();
            check(("REUSE ⭐: an object of another class there is left alone" + when).c_str(), GetF(e2, kHealth) == 5.0f, num(GetF(e2, kHealth)));
            PutP(e2, Grimoire::OFF_UOBJECT_CLASS, cBpEnemy);
            fresh();
            check("REUSE: held, then renamed", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
            StopWorker();
            Put32(e2, numberAt, 8);
            if (tick) check("REUSE: still held under its new name", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
            clear();
            check(("REUSE ⭐: a held enemy that was only renamed gets its value back" + when).c_str(), GetF(e2, kHealth) == 80.0f, num(GetF(e2, kHealth)));
            Put32(e2, numberAt, 0);
            fresh();
        }
    }

    {   blk("REARM - a second Set replaces the value and keeps the first original");
        check("REARM: held at 9", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        check("REARM: held at 20, still one hold", AddForce("Enemy", "Health", K_NUMERIC, 20) == 3 && GetF(e1, kHealth) == 20.0f && jobs() == 1);
        release("Enemy", "Health");
        check("REARM ⭐: released to 100, not to 9", GetF(e1, kHealth) == 100.0f, num(GetF(e1, kHealth)));
        fresh();
    }

    {   blk("REFUSED - a Set refused on a hold already there says so and changes nothing of it");
        ForcedFieldInfo f;
        check("REFUSED: Mood held at 5", AddForce("Enemy", "Mood", K_NUMERIC, 5) == 3);
        int32_t rc = AddForce("Enemy", "Mood", K_NUMERIC, 200);
        check("REFUSED: 200 in an int8 -- FR_ERR_WRITE, the hold kept", rc == FR_ERR_WRITE && jobs() == 1, num(rc));
        check("REFUSED ⭐: the hold still asks for 5", state("Enemy", "Mood", f) && f.value == 5.0 && f.kind == K_NUMERIC, num(f.value));
        B(e1)[kMood] = 9;
        check("REFUSED ⭐: ...and still keeps it", waitFor([&] { return B(e1)[kMood] == 5; }, 3000), num(B(e1)[kMood]));
        rc = AddForce("Enemy", "Mood", K_NUMERIC, kNaN);
        check("REFUSED: a value that is no number -- FR_ERR_BAD_ARGS, still 5", rc == FR_ERR_BAD_ARGS && state("Enemy", "Mood", f) && f.value == 5.0, num(rc));
        rc = AddForce("Enemy", "Mood", K_BOOL, 1);
        check("REFUSED ⭐: another kind -- refused, still a numeric 5", rc == FR_ERR_REFLECT && state("Enemy", "Mood", f) && f.kind == K_NUMERIC && f.value == 5.0,
              num(rc) + " kind " + num(f.kind));
        clear();
        check("REFUSED ⭐: ...and the release still puts 3 back", B(e1)[kMood] == 3 && B(base)[kMood] == 3, num(B(e1)[kMood]));
        fresh();
        check("REFUSED: Mood held at 5 again", AddForce("Enemy", "Mood", K_NUMERIC, 5) == 3);
        rc = AddForce("Enemy", "Mood", K_NUMERIC, 200);
        check("REFUSED ⭐: right after a refused Set the state still counts what is held, and where", rc == FR_ERR_WRITE
              && state("Enemy", "Mood", f) && f.held == 3 && f.sampleOwner == e1 && f.sampleOffset == kMood, num(f.held) + " " + hex(f.sampleOwner));
        clear();
        fresh();
        // Armed while no instance exists, so only the second Set can be refused.
        Pool({});
        check("REFUSED: a hold armed on nothing", AddForce("Enemy", "SoftTarget", K_OBJECT_NULL, 0) == 0);
        Pool(all);
        rc = AddForce("Enemy", "SoftTarget", K_OBJECT_NULL, 0);
        check("REFUSED ⭐: its second Set, now refused by every instance, says so", rc == FR_ERR_WEAK_PTR && jobs() == 1, num(rc));
        clear();
        fresh();
    }

    {   blk("CAP - past the cap the count is a floor, and a release still reaches every enemy that was held");
        constexpr int kCap = Grimoire::SOLIDE_MAX_INSTANCES, kLow = 60, kOld = 200, kNew = kLow;
        std::vector<uintptr_t> olds, news;
        for (int i = 0; i < kOld; ++i) olds.push_back(mkEnemy("BP_Enemy_C_old", 1000.0f + i, cBpEnemy));
        for (int i = 0; i < kNew; ++i) news.push_back(mkEnemy("BP_Enemy_C_new", 3000.0f + i, cBpEnemy));
        for (int i = 0; i < kLow; ++i) Slot(i, 0);   // freed indices below the first enemies
        for (int i = 0; i < kOld; ++i) Slot(kLow + i, olds[i]);
        Count(kLow + kOld);
        ForcedFieldInfo f;
        check("CAP: 200 held, not capped", AddForce("Enemy", "Health", K_NUMERIC, 9) == kOld && state("Enemy", "Health", f) && !f.poolTruncated);
        for (int i = 0; i < kNew; ++i) Slot(i, news[i]);   // new spawns take the lower indices: 260 enemies, the last 4 past the cap
        check("CAP: at the cap, and it says so", waitFor([&] { return state("Enemy", "Health", f) && f.held == kCap && f.poolTruncated; }, 3000),
              num(f.held));
        settle();
        clear();
        int stuck = 0, wrong = 0;
        for (int i = 0; i < kOld; ++i) { const float v = GetF(olds[i], kHealth); if (v == 9.0f) ++stuck; else if (v != 1000.0f + i) ++wrong; }
        for (int i = 0; i < kNew; ++i) { const float v = GetF(news[i], kHealth); if (v == 9.0f) ++stuck; else if (v != 3000.0f + i) ++wrong; }
        check("CAP ⭐: no enemy keeps the forced value, the ones pushed past the cap included", stuck == 0 && wrong == 0,
              num(stuck) + " forced, " + num(wrong) + " wrong");
        // An enemy held under the cap dies while the pool is over it, and a new one takes its address.
        for (int i = 0; i < kLow; ++i) Slot(i, 0);
        check("CAP: 200 held again", AddForce("Enemy", "Health", K_NUMERIC, 9) == kOld);
        for (int i = 0; i < kNew; ++i) Slot(i, news[i]);
        check("CAP: over the cap again", waitFor([&] { return state("Enemy", "Health", f) && f.poolTruncated; }, 3000));
        const uintptr_t last = olds[kOld - 1];
        Slot(kLow + kOld - 1, 0);
        settle();
        PutF(last, kHealth, 55.0f);
        Slot(kLow + kOld, last); Count(kLow + kOld + 1);
        settle();
        clear();
        check("CAP ⭐: a new enemy at a dead one's address, never held, is not given the dead one's value", GetF(last, kHealth) == 55.0f, num(GetF(last, kHealth)));
        check("CAP: ...while the held ones past the cap still get theirs", GetF(olds[kOld - 2], kHealth) == 1000.0f + kOld - 2, num(GetF(olds[kOld - 2], kHealth)));
        for (int i = 0; i <= kLow + kOld; ++i) Slot(i, 0);
        fresh();
    }

    {   blk("CANCEL - a client that leaves mid-command cuts no hold's originals and no release short");
        check("CANCEL: held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        StopWorker();
        Tot::RequestPerCommand();
        const int32_t rc = AddForce("Enemy", "Health", K_NUMERIC, 20);
        check("CANCEL: a Set whose walk was cut answers no refusal", rc >= 0, num(rc));
        Tot::ResetPerCommand();
        check("CANCEL: ...and the hold takes the new value", waitFor([&] { return GetF(e1, kHealth) == 20.0f; }, 3000), num(GetF(e1, kHealth)));
        clear();
        check("CANCEL ⭐: ...and still knows the originals", GetF(e1, kHealth) == 100.0f && GetF(e2, kHealth) == 80.0f, num(GetF(e1, kHealth)));
        fresh();
        check("CANCEL: held again", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        Tot::RequestPerCommand();
        release("Enemy", "Health");
        Tot::ResetPerCommand();
        check("CANCEL ⭐: a release by a client that leaves still restores", GetF(e1, kHealth) == 100.0f, num(GetF(e1, kHealth)));
        fresh();
        check("CANCEL: held once more", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        Tot::RequestPerCommand();
        clear();
        check("CANCEL: ...and so does a release of everything", GetF(e1, kHealth) == 100.0f, num(GetF(e1, kHealth)));
        check("CANCEL: the cancel is the thread's own again afterwards", Tot::Requested());
        Tot::ResetPerCommand();
        fresh();
        check("CANCEL: Mood held at 5", AddForce("Enemy", "Mood", K_NUMERIC, 5) == 3);
        Tot::RequestPerCommand();
        const int32_t rc2 = AddForce("Enemy", "Mood", K_NUMERIC, 200), rc3 = AddForce("Enemy", "Mood", K_BOOL, 1);
        check("CANCEL ⭐: a Set the field refuses is refused though its client left", rc2 == FR_ERR_WRITE && rc3 == FR_ERR_REFLECT, num(rc2) + " " + num(rc3));
        B(e1)[kMood] = 9;
        check("CANCEL ⭐: ...and the worker holds on under the latched cancel", waitFor([&] { return B(e1)[kMood] == 5; }, 3000), num(B(e1)[kMood]));
        clear();
        check("CANCEL: ...to the original", B(e1)[kMood] == 3, num(B(e1)[kMood]));
        Tot::ResetPerCommand();
        fresh();
    }

    {   blk("OVERLAP - two holds on one field: in whatever order they go, the original comes back");
        auto two = [&](const char* second, const char* field) {
            check("OVERLAP: the first held at 10", AddForce("Enemy", "Health", K_NUMERIC, 10) == 3);
            check("OVERLAP: the second held at 20", AddForce(second, field, K_NUMERIC, 20) >= 2 && jobs() == 2);
        };
        for (int second = 0; second < 4; ++second) {   // with the worker stopped, what the release itself leaves
            two("BP_Enemy_C", "Health");
            if (second >= 2) settle();                 // also after ticks of both
            StopWorker();
            release(second % 2 ? "BP_Enemy_C" : "Enemy", "Health");
            check("OVERLAP ⭐: a release never uncovers an enemy the other hold is on", GetF(e1, kHealth) == 20.0f, num(GetF(e1, kHealth)));
            clear();
            check("OVERLAP: ...until that one goes", GetF(e1, kHealth) == 100.0f, num(GetF(e1, kHealth)));
            fresh();
        }
        two("BP_Enemy_C", "Health");
        release("BP_Enemy_C", "Health");
        check("OVERLAP: the second gone, the first still holds", waitFor([&] { return GetF(e1, kHealth) == 10.0f; }, 3000));
        release("Enemy", "Health");
        check("OVERLAP: last in, first out", GetF(e1, kHealth) == 100.0f, num(GetF(e1, kHealth)));
        fresh();
        two("BP_Enemy_C", "Health");
        release("Enemy", "Health");
        check("OVERLAP: the first gone, the second still holds", waitFor([&] { return GetF(e1, kHealth) == 20.0f; }, 3000));
        check("OVERLAP: ...and the enemy it never covered is free", GetF(base, kHealth) == 60.0f);
        release("BP_Enemy_C", "Health");
        check("OVERLAP ⭐: first in, first out", GetF(e1, kHealth) == 100.0f && GetF(e2, kHealth) == 80.0f, num(GetF(e1, kHealth)));
        fresh();
        two("Actor", "health");   // the field's name in another case, on the class above
        release("Enemy", "Health");
        release("Actor", "health");
        check("OVERLAP ⭐: ...the same field written in another case", GetF(e1, kHealth) == 100.0f && GetF(shot, kHealth) == 5.0f, num(GetF(e1, kHealth)));
        fresh();
        two("BP_Enemy_C", "Health");
        clear();
        check("OVERLAP ⭐: all at once", GetF(e1, kHealth) == 100.0f && GetF(e2, kHealth) == 80.0f && jobs() == 0, num(GetF(e1, kHealth)));
        fresh();
        two("BP_Enemy_C", "Health");
        settle();
        StopWorker();
        check("OVERLAP: while both are armed the later one's value stands", GetF(e1, kHealth) == 20.0f && GetF(base, kHealth) == 10.0f, num(GetF(e1, kHealth)));
        clear();
        fresh();
        // A spawn the second hold meets first: its Set comes before the first hold's next tick.
        for (int order = 0; order < 3; ++order) {
            const uintptr_t late = mkEnemy("BP_Enemy_C_late", 100.0f, cBpEnemy);
            check("OVERLAP: the first held", AddForce("Enemy", "Health", K_NUMERIC, 10) == 3);
            StopWorker();
            Slot(6, late); Count(7);
            check("OVERLAP: the second meets the spawn first", AddForce("BP_Enemy_C", "Health", K_NUMERIC, 20) == 3 && GetF(late, kHealth) == 20.0f);
            settle();
            if (order == 0) { release("Enemy", "Health"); release("BP_Enemy_C", "Health"); }
            else if (order == 1) { release("BP_Enemy_C", "Health"); release("Enemy", "Health"); }
            else clear();
            check((std::string("OVERLAP ⭐: ...and the spawn gets its own value back, ") + (order == 0 ? "first in first out" : order == 1 ? "last in first out" : "all at once")).c_str(),
                  GetF(late, kHealth) == 100.0f && GetF(e1, kHealth) == 100.0f, num(GetF(late, kHealth)));
            fresh();
        }
        // Three on one field, the middle one not covering every enemy, and one on another field between them.
        const uintptr_t cBoss = Class("BP_Boss_C", cEnemy, 0, kEnemySize);
        const uintptr_t boss = mkEnemy("BP_Boss_C_1", 500.0f, cBoss);
        const char* three[] = { "Enemy", "BP_Boss_C", "BP_Enemy_C" };
        for (int first = 0; first < 3; ++first) {
            Slot(6, boss); Count(7);
            check("OVERLAP: three holds and a fourth on another field", AddForce("Enemy", "Health", K_NUMERIC, 10) == 4
                  && AddForce("Enemy", "Shield", K_NUMERIC, 30) == 4 && AddForce("BP_Boss_C", "Health", K_NUMERIC, 20) == 1
                  && AddForce("BP_Enemy_C", "Health", K_NUMERIC, 40) == 2);
            for (int i = 0; i < 3; ++i) release(three[(first + i) % 3], "Health");
            check((std::string("OVERLAP ⭐: released from ") + three[first] + " on, each enemy is back").c_str(), GetF(e1, kHealth) == 100.0f
                  && GetF(base, kHealth) == 60.0f && GetF(boss, kHealth) == 500.0f, num(GetF(e1, kHealth)) + " " + num(GetF(boss, kHealth)));
            check("OVERLAP: ...and the other field is still held", GetF(e1, kShield) == 30.0f);
            clear();
            check("OVERLAP: ...until its own release", GetF(e1, kShield) == 7.0f && GetF(boss, kShield) == 7.0f);
            PutF(boss, kHealth, 500.0f);
            fresh();
        }
        // An enemy both hold dies, and one that only the first covers takes its address.
        for (int pass = 0; pass < 8; ++pass) {
            const bool sameIndex = pass % 2 != 0;
            two("BP_Enemy_C", "Health");
            StopWorker();
            if (!sameIndex) { Slot(2, 0); Slot(6, e1); Count(7); }
            PutP(e1, Grimoire::OFF_UOBJECT_CLASS, cEnemy);
            PutF(e1, kHealth, 55.0f);
            check("OVERLAP: the first meets it", AddForce("Enemy", "Health", K_NUMERIC, 10) == 3 && GetF(e1, kHealth) == 10.0f);
            const bool secondFirst = pass >= 4;
            if (pass % 4 < 2) settle(); else StopWorker();   // the second hold's tick, or the release before it
            if (secondFirst) {
                release("BP_Enemy_C", "Health");
                check("OVERLAP: (the first goes on)", AddForce("Enemy", "Health", K_NUMERIC, 10) == 3);
            }
            release("Enemy", "Health");
            check((std::string("OVERLAP ⭐: the hold that never covered the new enemy does not keep it forced, ") + (sameIndex ? "same index" : "another index")).c_str(),
                  GetF(e1, kHealth) == 55.0f, num(GetF(e1, kHealth)));
            clear();
            PutP(e1, Grimoire::OFF_UOBJECT_CLASS, cBpEnemy);
            fresh();
        }
        {   // The first hold's pool no longer reaches the boss: it cannot take over when the second goes.
            constexpr int kMore = Grimoire::SOLIDE_MAX_INSTANCES;
            for (int i = 0; i < 7; ++i) Slot(i, 0);
            Slot(kMore, boss); Count(kMore + 1);
            check("OVERLAP: the boss under both", AddForce("Enemy", "Health", K_NUMERIC, 10) == 1 && AddForce("BP_Boss_C", "Health", K_NUMERIC, 20) == 1);
            for (int i = 0; i < kMore; ++i) Slot(i, mkEnemy("BP_Enemy_C_more", 1.0f, cBpEnemy));
            ForcedFieldInfo f;
            check("OVERLAP: the first is full without it", waitFor([&] { return state("Enemy", "Health", f) && f.held == kMore; }, 3000));
            settle();
            release("BP_Boss_C", "Health");
            check("OVERLAP ⭐: the boss gets its value back though the first hold once had it", GetF(boss, kHealth) == 500.0f, num(GetF(boss, kHealth)));
            PutF(boss, kHealth, 480.0f);
            settle();
            release("Enemy", "Health");
            check("OVERLAP: ...once: the first hold's release leaves what the game did since", GetF(boss, kHealth) == 480.0f, num(GetF(boss, kHealth)));
            for (int i = 0; i <= kMore; ++i) Slot(i, 0);
            fresh();
        }
        check("OVERLAP: two fields of one class", AddForce("Enemy", "Health", K_NUMERIC, 10) == 3 && AddForce("Enemy", "Shield", K_NUMERIC, 20) == 3);
        release("Enemy", "Health");
        release("Enemy", "Shield");
        check("OVERLAP: ...keep to their own originals", GetF(e1, kHealth) == 100.0f && GetF(e1, kShield) == 7.0f, num(GetF(e1, kShield)));
        fresh();
    }

    {   blk("DRIFTLOG - the first five drifts of a worker are logged, the next are not");
        const size_t w0 = warnCount();
        check("DRIFTLOG: held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        for (int i = 1; i <= 7; ++i) {
            PutF(e1, kHealth, 50.0f);
            check(("DRIFTLOG: put back, " + num(i)).c_str(), waitFor([&] { return GetF(e1, kHealth) == 9.0f; }, 3000));
        }
        Sleep(50);
        check("DRIFTLOG: 1 and 5 logged, 6 and 7 not", warnsSince(w0, "(drift #1)") == 1 && warnsSince(w0, "(drift #5)") == 1
              && warnsSince(w0, "re-asserted") == 5, num(static_cast<double>(warnsSince(w0, "re-asserted"))));
        clear();
        fresh();
        // The line says the GAME re-writes the field: neither a first write nor another hold's value is that.
        for (int kind : { K_NUMERIC, K_BOOL, K_OBJECT_NULL }) {
            const char* field = kind == K_NUMERIC ? "Health" : kind == K_BOOL ? "bCanSeePlayer" : "TargetActor";
            const size_t w1 = warnCount();
            check("DRIFTLOG: two holds that disagree", AddForce("Enemy", field, kind, 1) == 3 && AddForce("BP_Enemy_C", field, kind, 0) == 2);
            const uintptr_t late = mkEnemy("BP_Enemy_C_late", 45.0f, cBpEnemy);
            Slot(6, late); Count(7);
            ForcedFieldInfo f;
            check("DRIFTLOG: ...and a spawn", waitFor([&] { return state("BP_Enemy_C", field, f) && f.held == 3; }, 3000));
            settle();
            check("DRIFTLOG ⭐: are not the game", warnsSince(w1, "re-asserted") == 0, num(static_cast<double>(warnsSince(w1, "re-asserted"))));
            if (kind == K_NUMERIC) PutF(base, kHealth, 50.0f); else if (kind == K_BOOL) B(base)[kSee] = 0x52; else PutP(base, kTarget, 0xBEEF0000ull);
            check("DRIFTLOG: ...what the game writes still is", waitFor([&] { return warnsSince(w1, "re-asserted") == 1; }, 3000));
            clear();
            fresh();
        }
    }

    {   blk("LIFETIME - one worker for every hold; the last release ends it");
        const std::vector<DWORD> before = threadIds();
        check("LIFETIME: two holds", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3 && AddForce("Enemy", "bNative", K_BOOL, 1) == 3);
        const std::vector<DWORD> worker = newThreads(before);
        check("LIFETIME: one worker thread", worker.size() == 1, num(static_cast<double>(worker.size())));
        release("Enemy", "Health");
        check("LIFETIME: ...still running for the second", !worker.empty() && !threadsEnded(worker));
        B(e1)[kNative] = 0;
        check("LIFETIME: ...which it still holds", waitFor([&] { return B(e1)[kNative] == 1; }, 3000));
        release("Enemy", "bNative");
        check("LIFETIME ⭐: the last release ends it before it returns", !worker.empty() && threadsEnded(worker));
        const std::vector<DWORD> before2 = threadIds();
        check("LIFETIME: a refused first hold starts none", AddForce("Enemy", "SoftTarget", K_OBJECT_NULL, 0) == FR_ERR_WEAK_PTR && newThreads(before2).empty());
        check("LIFETIME: held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        const std::vector<DWORD> worker2 = newThreads(before2);
        clear();
        check("LIFETIME: releasing everything ends it too", worker2.size() == 1 && threadsEnded(worker2));
        fresh();
    }

    {   blk("WRITEFAIL - an enemy whose memory cannot be written is not counted as held");
        constexpr DWORD kBytes = 0x1000;
        const HANDLE sec = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, kBytes, nullptr);
        const uintptr_t rw = sec ? reinterpret_cast<uintptr_t>(MapViewOfFile(sec, FILE_MAP_WRITE, 0, 0, kBytes)) : 0;
        const uintptr_t ro = sec ? reinterpret_cast<uintptr_t>(MapViewOfFile(sec, FILE_MAP_READ, 0, 0, kBytes)) : 0;
        check("WRITEFAIL: (fixture) a read-only view of an enemy", rw && ro);
        if (rw && ro) {
            memcpy(B(rw), B(e1), kEnemySize);
            const int32_t at = 1;
            memcpy(B(rw) + Grimoire::OFF_UOBJECT_INDEX, &at, sizeof at);
            Pool({ cdo, ro });
            struct { const char* field; int32_t kind; double value; } tries[] = {
                { "Health", K_NUMERIC, 9 }, { "TargetActor", K_OBJECT_NULL, 0 }, { "WeakTarget", K_OBJECT_NULL, 0 }, { "bCanSeePlayer", K_BOOL, 1 } };
            for (const auto& t : tries) {
                const int32_t rc = AddForce("Enemy", t.field, t.kind, t.value);
                check((std::string("WRITEFAIL ⭐: ") + t.field + " -- FR_ERR_WRITE, not kept").c_str(), rc == FR_ERR_WRITE && jobs() == 0, num(rc));
                if (jobs()) clear();
            }
            check("WRITEFAIL: a value it already has needs no write, so it is held", AddForce("Enemy", "Health", K_NUMERIC, 100) == 1);
            const size_t w2 = warnCount();
            clear();
            check("WRITEFAIL: ...nor does its release", warnsSince(w2, "could not be restored") == 0);
            Pool({ cdo, ro, e2 });
            ForcedFieldInfo f;
            int32_t rc = AddForce("Enemy", "Health", K_NUMERIC, 9);
            check("WRITEFAIL: beside one that can be written, 1 held", rc == 1 && GetF(e2, kHealth) == 9.0f && state("Enemy", "Health", f)
                  && f.sampleOwner == e2, num(rc));
            const size_t w1 = warnCount();
            settle();
            check("WRITEFAIL: ...a hold still running does not speak of a restore", warnsSince(w1, "could not be restored") == 0);
            clear();
            check("WRITEFAIL: ...and that one is restored", GetF(e2, kHealth) == 80.0f);
            Pool({ cdo, e2 });
            const size_t w4 = warnCount();
            check("WRITEFAIL: one held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 1);
            Slot(2, ro); Count(3);
            settle();
            check("WRITEFAIL: a spawn that refuses beside it does not make it a hold on none", warnsSince(w4, "held on no instance") == 0);
            clear();

            // Held while writable, then read-only: the restore cannot be written, and the log says so.
            PutF(rw, kHealth, 100.0f);
            Pool({ cdo, rw });
            check("WRITEFAIL: held through the writable view", AddForce("Enemy", "Health", K_NUMERIC, 9) == 1 && GetF(rw, kHealth) == 9.0f
                  && AddForce("Enemy", "bCanSeePlayer", K_BOOL, 1) == 1);
            StopWorker();
            check("WRITEFAIL: (fixture) the page made read-only",
                  UnmapViewOfFile(reinterpret_cast<void*>(rw)) && MapViewOfFileEx(sec, FILE_MAP_READ, 0, 0, kBytes, reinterpret_cast<void*>(rw)) == reinterpret_cast<void*>(rw));
            const size_t w0 = warnCount();
            rc = RemoveForce("Enemy", "Health");
            check("WRITEFAIL ⭐: a restore that fails -- FR_OK, and said", rc == FR_OK && jobs() == 1 && warnsSince(w0, "could not be restored") == 1,
                  num(static_cast<double>(warnsSince(w0, "could not be restored"))));
            clear();
            check("WRITEFAIL: ...a bool's too", warnsSince(w0, "bCanSeePlayer released, but 1 ") == 1);
            // Beside others: whatever the order of the list, theirs are written.
            auto writable = [&](bool yes) {
                return UnmapViewOfFile(reinterpret_cast<void*>(rw)) && MapViewOfFileEx(sec, yes ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, kBytes,
                                                                                       reinterpret_cast<void*>(rw)) == reinterpret_cast<void*>(rw);
            };
            std::vector<uintptr_t> many = { cdo };
            for (int i = 0; i < 40; ++i) many.push_back(mkEnemy("BP_Enemy_C_many", 200.0f + i, cBpEnemy));
            many.insert(many.begin() + 20, rw);
            check("WRITEFAIL: (fixture) writable again", writable(true));
            PutF(rw, kHealth, 100.0f);
            Pool(many);
            check("WRITEFAIL: 41 held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 41);
            StopWorker();
            check("WRITEFAIL: (fixture) read-only again", writable(false));
            const size_t w3 = warnCount();
            clear();
            int back = 0;
            for (uintptr_t e : many) if (e != cdo && e != rw && GetF(e, kHealth) >= 200.0f) ++back;
            check("WRITEFAIL ⭐: one restore that fails costs the others nothing", back == 40 && warnsSince(w3, "but 1 instance(s) could not be restored") == 1, num(back));
            for (size_t i = 0; i < many.size(); ++i) Slot(static_cast<int32_t>(i), 0);
        }
        Pool({});
        if (ro) UnmapViewOfFile(reinterpret_cast<void*>(ro));
        if (rw) UnmapViewOfFile(reinterpret_cast<void*>(rw));
        if (sec) CloseHandle(sec);
        for (int i = 0; i < 8; ++i) Slot(i, 0);
        fresh();
    }

    {   blk("UNREADABLE - an enemy whose fields cannot be read is passed over, not refused");
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        const uintptr_t two = reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr, 2 * si.dwPageSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        const uintptr_t gone = two + si.dwPageSize - kHidden;   // the header on the first page, every field on the second
        DWORD old = 0;
        if (two) InitObj(gone, cBpEnemy, "BP_Enemy_C_gone");
        check("UNREADABLE: (fixture)", two && VirtualProtect(reinterpret_cast<void*>(two + si.dwPageSize), si.dwPageSize, PAGE_NOACCESS, &old));
        if (two) {
            Slot(0, 0);
            Pool({ gone });
            for (int i = 1; i < 8; ++i) Slot(i, 0);
            struct { const char* field; int32_t kind; } tries[] = { { "Health", K_NUMERIC }, { "bCanSeePlayer", K_BOOL }, { "TargetActor", K_OBJECT_NULL }, { "WeakTarget", K_OBJECT_NULL } };
            for (const auto& t : tries) {
                const int32_t rc = AddForce("Enemy", t.field, t.kind, 1);
                check((std::string("UNREADABLE: ") + t.field + " -- 0 held, armed").c_str(), rc == 0 && jobs() == 1, num(rc));
                clear();
            }
        }
        Pool({});
        Slot(0, 0);
        if (two) VirtualFree(reinterpret_cast<void*>(two), 0, MEM_RELEASE);
        fresh();
    }

    {   blk("SHUTDOWN - no worker is started once teardown has begun; StopWorker is safe to repeat");
        StopWorker();
        check("SHUTDOWN: held", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        StopWorker();
        StopWorker();
        PutF(e1, kHealth, 50.0f);
        settle();
        check("SHUTDOWN: StopWorker stops the re-assert and keeps the hold", GetF(e1, kHealth) == 50.0f && jobs() == 1);
        Tot::RequestShutdown();
        const std::vector<DWORD> before = threadIds();
        const int32_t rc = AddForce("Enemy", "Health", K_NUMERIC, 9);
        check("SHUTDOWN ⭐: a Set during teardown is refused and starts no worker", rc == FR_ERR_NOT_INIT && newThreads(before).empty(), num(rc));
        check("SHUTDOWN: ...a new one too, and is not listed", AddForce("Enemy", "Armor", K_NUMERIC, 9) == FR_ERR_NOT_INIT && jobs() == 1);
        Tot::ResetShutdown();
        check("SHUTDOWN: the same Set after it does", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3 && newThreads(before).size() == 1);
        clear();
        check("SHUTDOWN ⭐: ...and the original is still known", GetF(e1, kHealth) == 100.0f, num(GetF(e1, kHealth)));
        fresh();
    }

    // [REENABLE-HOLDS-NO-WORKER-2026-12-22]
    {   blk("RELEASE - a shutdown puts every original back and leaves nothing listed; a restart holds again");
        check("setup: two holds", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3 && AddForce("BP_Enemy_C", "Health", K_NUMERIC, 7) > 0);
        Tot::RequestShutdown();
        Shutdown();
        check("RELEASE ⭐: every original is back", GetF(e1, kHealth) == 100.0f && GetF(e2, kHealth) == 80.0f && GetF(base, kHealth) == 60.0f,
              num(GetF(e1, kHealth)) + " / " + num(GetF(e2, kHealth)) + " / " + num(GetF(base, kHealth)));
        check("RELEASE ⭐: nothing is listed as held", jobs() == 0, num(jobs()));
        Shutdown();
        Tot::ResetShutdown();
        check("RELEASE: after a restart the same Set holds", AddForce("Enemy", "Health", K_NUMERIC, 9) == 3);
        PutF(e1, kHealth, 50.0f);
        settle();
        check("RELEASE ⭐: ...and is re-asserted", GetF(e1, kHealth) == 9.0f, num(GetF(e1, kHealth)));
        g_initInProgress.store(true);
        Tot::RequestShutdown();
        Shutdown();
        g_initInProgress.store(false);
        check("RELEASE ⭐: while a scan moves the offsets nothing is written, and the holds end all the same",
              GetF(e1, kHealth) == 9.0f && jobs() == 0, num(GetF(e1, kHealth)));
        Tot::ResetShutdown();
        fresh();
        check("RELEASE ⭐: ...and what they found is forgotten with them: a later hold takes its own originals",
              AddForce("Enemy", "Health", K_NUMERIC, 9) == 3 && (clear(), GetF(e1, kHealth) == 100.0f), num(GetF(e1, kHealth)));
        fresh();
    }

    // ── the player: the stealth-meter finder ────────────────────────────────────────────────────────────────────
    const uintptr_t cGi = Class("GameInstance", 0, Props({ { "ArrayProperty", "LocalPlayers", kLocalPlayers, 16 } }), 0x40);
    const uintptr_t cLp = Class("LocalPlayer", 0, Props({ { "ObjectProperty", "PlayerController", kPcPtr, 8 } }), 0x38);
    const uintptr_t cPc = Class("PlayerController", cActor, Props({ { "ObjectProperty", "Pawn", kPawnPtr + 8, 8 },
                                                                    { "ObjectProperty", "AcknowledgedPawn", kAckPawn + 8, 8 },
                                                                    { "ObjectProperty", "Player", kPlayer + 8, 8 } }), 0x50);
    const uintptr_t cDccBase = Class("DebugCameraController", cPc, Props({ { "ObjectProperty", "OriginalControllerRef", kOrigPc + 8, 8 } }), 0x58);
    const uintptr_t cDcc = Class("BP_FreeCam_C", cDccBase, 0, 0x58);   // a game's debug camera, named without the word
    const uintptr_t cPcWithRef = Class("BP_PossessHelper_C", cPc, Props({ { "ObjectProperty", "OriginalControllerRef", kOrigPc + 8, 8 } }), 0x58);
    const uintptr_t cComp = Class("BP_StealthComponent_C", 0, Props({ { "DoubleProperty", "Visibility", kVisibility, 8 },
                                                                      { "FloatProperty", "SuspicionMeter", kSuspicion, 4 } }), 0x48);
    const uintptr_t cHero = Class("BP_Hero_C", cActor, Props({ { "FloatProperty", "AlertLevel", kAlertLevel, 4 },
                                                               { "FloatProperty", "NoiseLevel", kNoise, 4 },
                                                               { "FloatProperty", "MaxNoiseLevel", kMaxNoise, 4 },
                                                               { "FloatProperty", "WalkSpeed", kSpeed, 4 },
                                                               { "IntProperty", "DetectionCount", kAlertLevel + 4, 4 },
                                                               { "BoolProperty", "bIsDetected", kDetected, 1, { 1, 0, 1, 1 } },
                                                               { "ObjectProperty", "StealthComp", kStealthComp, 8 },
                                                               { "ObjectProperty", "StealthComp2", kStealthComp2, 8 } }), 0x60);
    auto mkHero = [&](const char* name, float noise) {
        const uintptr_t h = Obj(cHero, name);
        PutF(h, kNoise, noise); PutF(h, kMaxNoise, 1.0f); PutF(h, kSpeed, 600.0f); PutF(h, kAlertLevel, 0.125f);
        const uintptr_t c1 = Obj(cComp, "StealthComp"), c2 = Obj(cComp, "StealthComp2");
        PutP(c1, DynOff::UOBJECT_OUTER, h); PutP(c2, DynOff::UOBJECT_OUTER, h);
        PutD(c1, kVisibility, 0.75); PutD(c2, kVisibility, 0.5); PutF(c1, kSuspicion, 0.25f);
        PutP(h, kStealthComp, c1); PutP(h, kStealthComp2, c2);
        return h;
    };
    const uintptr_t gi = Obj(cGi, "GameInstance_0"), lp = Obj(cLp, "LocalPlayer_0"), pc = Obj(cPc, "PlayerController_0");
    const uintptr_t hero = mkHero("BP_Hero_C_0", 0.5f);
    const uintptr_t lpArray = Blob(0x10);
    const uintptr_t comp1 = static_cast<uintptr_t>(Get64(hero, kStealthComp));
    PutP(world, kOgi, gi);
    PutP(lpArray, 0, lp);
    PutP(gi, kLocalPlayers, lpArray); Put32(gi, kLocalPlayers + 8, 1); Put32(gi, kLocalPlayers + 12, 1);
    PutP(lp, kPcPtr, pc);
    PutP(pc, kPawnPtr + 8, hero);
    PutP(pc, kPlayer + 8, lp);
    Pool({ gi, lp, pc, hero, comp1, static_cast<uintptr_t>(Get64(hero, kStealthComp2)) });
    auto names = [](const std::vector<StealthCandidate>& c) { std::string s; for (const auto& x : c) s += x.fieldName + ":" + num(x.score) + " "; return s; };

    {   blk("STEALTH - the pawn's and its components' meters, best first, read live");
        std::vector<StealthCandidate> c;
        Aura::RelatedObjectsStats st;
        const int32_t rc = FindStealthMeter(c, 8, &st);
        check("STEALTH ⭐: visibility, noise, suspicion, alert, then the noise limit",
              rc == FR_OK && names(c) == "Visibility:9 NoiseLevel:8 SuspicionMeter:7 AlertLevel:5 MaxNoiseLevel:2 ", num(rc) + " " + names(c));
        check("STEALTH: one component's meter, listed once for the class, with where and what it is", c.size() == 5
              && c[0].className == "BP_StealthComponent_C" && c[0].classAddr == cComp && c[0].typeName == "DoubleProperty"
              && Get64(c[0].ownerAddr, kVisibility) == Get64(c[0].ownerAddr == comp1 ? comp1 : static_cast<uintptr_t>(Get64(hero, kStealthComp2)), kVisibility)
              && (c[0].current == 0.75 || c[0].current == 0.5) && c[0].current == GetD(c[0].ownerAddr, kVisibility));
        check("STEALTH: the pawn's own, a float", c.size() == 5 && c[1].className == "BP_Hero_C" && c[1].ownerAddr == hero
              && c[1].typeName == "FloatProperty" && c[1].current == 0.5);
        check("STEALTH: the walk's bounds reach the caller", st.maxResults == 128 && !st.resultCapHit, num(st.maxResults));
        check("STEALTH: at most what was asked for, the best", FindStealthMeter(c, 2) == FR_OK && names(c) == "Visibility:9 NoiseLevel:8 ", names(c));
        check("STEALTH: 0 asks for all", FindStealthMeter(c, 0) == FR_OK && c.size() == 5);
        const uintptr_t comp2 = static_cast<uintptr_t>(Get64(hero, kStealthComp2));
        PutP(comp2, Grimoire::OFF_UOBJECT_CLASS, Class("BP_NoiseComponent_C", 0, Props({ { "FloatProperty", "NoiseLevel", kSuspicion, 4 } }), 0x60));
        check("STEALTH: a meter of the same name on another class is one more", FindStealthMeter(c, 0) == FR_OK
              && names(c) == "Visibility:9 NoiseLevel:8 NoiseLevel:8 SuspicionMeter:7 AlertLevel:5 MaxNoiseLevel:2 " && c[1].className != c[2].className, names(c));
        PutP(comp2, Grimoire::OFF_UOBJECT_CLASS, cComp);
        const uintptr_t level = Obj(Class("Level", 0, Props({ { "FloatProperty", "NoiseLevel", kNoise, 4 } }), 0x200), "PersistentLevel");
        PutP(hero, DynOff::UOBJECT_OUTER, level);
        check("STEALTH: the level the pawn is in is no meter's owner", FindStealthMeter(c, 0) == FR_OK && c.size() == 5, names(c));
        PutP(hero, DynOff::UOBJECT_OUTER, 0);
        // The field found is the field held.
        check("STEALTH: the found field can be held", AddForce(c[1].className.c_str(), c[1].fieldName.c_str(), K_NUMERIC, 0) == 1 && GetF(hero, kNoise) == 0.0f);
        clear();
        check("STEALTH: ...and released", GetF(hero, kNoise) == 0.5f);
    }

    {   blk("CHAIN - which pawn: the controller's, the debug camera's original, or a refusal");
        std::vector<StealthCandidate> c;
        const uintptr_t hero2 = mkHero("BP_Hero_C_2", 0.625f);
        PutP(pc, kPawnPtr + 8, 0); PutP(pc, kAckPawn + 8, hero2);
        check("CHAIN: AcknowledgedPawn when Pawn is empty", FindStealthMeter(c) == FR_OK && c.size() == 5 && c[1].ownerAddr == hero2);
        PutP(pc, kAckPawn + 8, 0);
        check("CHAIN: no pawn -- FR_ERR_NO_TARGET, nothing listed", FindStealthMeter(c) == FR_ERR_NO_TARGET && c.empty());
        PutP(pc, kPawnPtr + 8, hero);
        const uintptr_t cam = Obj(cDcc, "BP_FreeCam_C_0");
        PutP(cam, kOrigPc + 8, pc);
        PutP(lp, kPcPtr, cam);
        check("CHAIN ⭐: a debug camera hands over to the controller it came from", FindStealthMeter(c) == FR_OK && c.size() == 5 && c[1].ownerAddr == hero);
        const uintptr_t helper = Obj(cPcWithRef, "BP_PossessHelper_C_0");
        PutP(helper, kOrigPc + 8, pc);
        PutP(helper, kPawnPtr + 8, hero2);
        PutP(lp, kPcPtr, helper);
        check("CHAIN: a controller that is no debug camera keeps its own pawn", FindStealthMeter(c) == FR_OK && c.size() == 5 && c[1].ownerAddr == hero2);
        PutP(lp, kPcPtr, pc);
        gworldSlot = 0;
        check("CHAIN: no world -- FR_ERR_NOT_INIT", FindStealthMeter(c) == FR_ERR_NOT_INIT && c.empty());
        gworldSlot = world;

        blk("SCAN - no game instance: the local controller by derivation, never a template");
        const uintptr_t pcCdo = Obj(cPc, "Default__PlayerController", Grimoire::RF_CLASS_DEFAULT_OBJECT);
        const uintptr_t heroScanned = mkHero("BP_Hero_C_7", 0.875f), pcScanned = Obj(cPc, "PlayerController_7");
        PutP(pcCdo, kPlayer + 8, lp); PutP(pcCdo, kPawnPtr + 8, hero);
        PutP(pcScanned, kPlayer + 8, lp); PutP(pcScanned, kPawnPtr + 8, heroScanned);
        for (int i = 0; i < 8; ++i) Slot(i, 0);
        Pool({ pcCdo, pcScanned });
        PutP(lp, kPcPtr, 0);
        check("SCAN: ...also when the local player has no controller yet", FindStealthMeter(c) == FR_OK && c.size() == 5 && c[1].ownerAddr == heroScanned);
        PutP(lp, kPcPtr, pc);
        PutP(world, kOgi, 0);
        check("SCAN ⭐: the live controller's pawn, not the class default's", FindStealthMeter(c) == FR_OK && c.size() == 5 && c[1].ownerAddr == heroScanned);
        const uintptr_t camScanned = Obj(cDcc, "BP_FreeCam_C_7");
        PutP(camScanned, kPlayer + 8, lp); PutP(camScanned, kOrigPc + 8, pcScanned);
        PutP(pcScanned, kPlayer + 8, 0);
        Pool({ pcCdo, camScanned });
        check("SCAN ⭐: ...through a debug camera the scan returns", FindStealthMeter(c) == FR_OK && c.size() == 5 && c[1].ownerAddr == heroScanned);
        Pool({ pcCdo }); Count(1);
        check("SCAN: no live controller -- FR_ERR_NO_TARGET", FindStealthMeter(c) == FR_ERR_NO_TARGET && c.empty());
        PutP(world, kOgi, gi);
    }

    StopWorker();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
