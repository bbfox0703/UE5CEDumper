// dunste_fly_test.cpp
// UE5CEDumper — Fly / Noclip (Dunste.cpp) over a fake world, with a fake game-thread dispatcher.
//
// WHY A TEST EXECUTABLE OF ITS OWN
//   Dunste.cpp keeps file-local copies of the pawn chain (DerefWorld, ResolvePawn, ...) that Solitar.cpp keeps too, so
//   it cannot join dll_core_test's single translation unit. It is #included here, for the keyboard and the window it
//   asks and for a tick without its worker, and linked against ue5_testcore, the same core files built as a library.
//
// WHAT IS FAKED
//   * The world: GWorld -> OwningGameInstance -> LocalPlayers[0] -> PlayerController -> Pawn -> CharacterMovement,
//     built from reflection data in this process, as dll_core_test's GODMODE builds it.
//   * The game thread: Stark::IsGameThreadResponsive answers what the test says, and UE5_CallProcessEventEx records
//     each call and returns the code the test chose. On 0 it does what SetActorEnableCollision does in a game: it
//     sets the pawn's bActorEnableCollision to the call's argument, so the plugin's own read sees the result.
//   * The keyboard and the foreground window: no key and somebody else's window until a block says otherwise, so a
//     tick writes a hover.

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>   // getenv_s: the AddressSanitizer build's negative control
#include <atomic>
#include <chrono>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>      // std::ignore
#include <vector>

#include "Aura.h"
#include "Dunste.h"
#include "Grimoire.h"
#include "Serie.h"
#include "Tot.h"
#include "Ubel.h"

// ── the externals ue5_testcore and Dunste.cpp leave to the test ─────────────────────────────────────────────────

static std::mutex g_logMu;
static std::vector<std::string> g_log;
static void Line(const char* fmt, va_list ap) {
    char b[1024];
    vsnprintf(b, sizeof b, fmt, ap);
    std::lock_guard<std::mutex> lk(g_logMu);
    g_log.emplace_back(b);
}
static size_t Logged(const std::string& needle) {
    std::lock_guard<std::mutex> lk(g_logMu);
    size_t n = 0;
    for (const auto& l : g_log) n += l.find(needle) != std::string::npos;
    return n;
}
static void ForgetLog() { std::lock_guard<std::mutex> lk(g_logMu); g_log.clear(); }
namespace Sein {
void Info(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(fmt, ap); va_end(ap); }
void Error(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(fmt, ap); va_end(ap); }
void Warn(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Line(fmt, ap); va_end(ap); }
void Debug(const char*, const char*, ...) {}
void Summary(const char*, ...) {}
}  // namespace Sein

static std::atomic<bool> g_responsive{true};
namespace Stark {
void SetInvokeTimeoutMs(int32_t) {}
bool IsGameThreadResponsive(int32_t) { return g_responsive.load(); }
}  // namespace Stark

uint32_t g_cachedUEVersion = 0;
uintptr_t g_cachedGWorld = 0;
std::atomic<bool> g_initInProgress{false};

struct Invoke { uintptr_t instance; uintptr_t ufunc; std::vector<uint8_t> params; };
static std::mutex g_invokesMu;
static std::vector<Invoke> g_invokes;
static std::atomic<int32_t> g_invokeRc{0};
static std::atomic<uintptr_t> g_refuseFor{0};  // calls on this one are refused
static std::atomic<bool> g_gameRuns{false};    // a call that ran writes the pawn's bActorEnableCollision byte
static constexpr uint8_t kCollisionBit = 0x02;
static std::atomic<bool> g_askedByWorker{false};   // whether the last call came from a thread marked as a worker

extern "C" int32_t UE5_CallProcessEventEx(uintptr_t instance, uintptr_t ufunc, uintptr_t params, uint32_t size) {
    std::lock_guard<std::mutex> lk(g_invokesMu);
    Invoke rec{ instance, ufunc, {} };
    if (params && size) rec.params.assign(reinterpret_cast<const uint8_t*>(params),
                                          reinterpret_cast<const uint8_t*>(params) + size);
    g_invokes.push_back(rec);
    g_askedByWorker = Tot::IsBackgroundWorker();
    const int32_t rc = instance == g_refuseFor ? -8 : g_invokeRc.load();
    if (rc == 0 && g_gameRuns && !rec.params.empty()) {   // the game runs SetActorEnableCollision
        uint8_t* byte = reinterpret_cast<uint8_t*>(instance) + 0x40;
        *byte = static_cast<uint8_t>(rec.params[0] ? (*byte | kCollisionBit) : (*byte & ~kCollisionBit));
    }
    return rc;
}

// The keyboard, the window in front, and how long a restore is waited for.
static SHORT g_keys[256] = {};
static HWND g_front = nullptr;
static DWORD g_frontPid = 0;
static SHORT FxKey(int vk) { return g_keys[vk & 0xFF]; }
static HWND FxFront() { return g_front; }
static DWORD FxOwner(HWND, LPDWORD pid) { *pid = g_frontPid; return 1; }
namespace Grimoire { static std::atomic<int> FxPendingMax{PENDING_RESTORE_MAX_MS}; }
#define GetAsyncKeyState FxKey
#define GetForegroundWindow FxFront
#define GetWindowThreadProcessId FxOwner
#define PENDING_RESTORE_MAX_MS FxPendingMax
#undef LOG_CAT
#include "../src/Dunste.cpp"  // NOLINT -- see "WHY A TEST EXECUTABLE OF ITS OWN" above
#undef GetAsyncKeyState
#undef GetForegroundWindow
#undef GetWindowThreadProcessId
#undef PENDING_RESTORE_MAX_MS

// ── harness ─────────────────────────────────────────────────────────────────────────────────────────────────────

static int g_pass = 0, g_fail = 0;
static void check(const char* label, bool cond, const char* got = nullptr) {
    if (cond) { ++g_pass; }
    else { ++g_fail; printf("  FAIL  %s%s%s\n", label, got ? "   got: " : "", got ? got : ""); }
}
static void blk(const char* name) { printf("- %s\n", name); }

// Poll a condition for up to `ms`: the worker ticks every FLY_TICK_MS and a sleep on Windows is coarse.
static bool waitFor(const std::function<bool()>& cond, int ms) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end) {
        if (cond()) return true;
        Sleep(5);
    }
    return cond();
}
static size_t invokeCount() { std::lock_guard<std::mutex> lk(g_invokesMu); return g_invokes.size(); }
static Invoke lastInvoke() { std::lock_guard<std::mutex> lk(g_invokesMu); return g_invokes.empty() ? Invoke{} : g_invokes.back(); }

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("dunste_fly_test — Fly / Noclip over a fake world and a fake game thread\n");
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

    // ── the fake world ──────────────────────────────────────────────────────────────────────────────────────────
    constexpr int kNames = 36;
    static uint8_t names[kNames][0x40] = {};
    const char* text[kNames] = { "", "ObjectProperty", "ArrayProperty", "BoolProperty", "ByteProperty", "StructProperty",
                             "OwningGameInstance", "LocalPlayers", "PlayerController", "Pawn", "CharacterMovement",
                             "MovementMode", "Velocity", "bActorEnableCollision", "FlyWorld", "FlyGameInstance",
                             "FlyLocalPlayer", "FlyPlayerController", "FlyPawn", "FlyMovement", "Function",
                             "SetActorEnableCollision", "bNewActorEnableCollision", "Player", "LocalPlayer", "HeroInput",
                             "DebugCameraController", "OriginalControllerRef", "FreeCam_C", "PlayerControllerPanel",
                             "OwningPlayer", "AcknowledgedPawn", "ControlRotation", "FlyMovementLWC", "FlyMovementBare",
                             "setactorenablecollision" };
    static uintptr_t chunk[kNames + 1] = {};
    for (int i = 1; i < kNames; ++i) {
        memcpy(names[i] + 0x10, text[i], strlen(text[i]) + 1);
        chunk[i] = reinterpret_cast<uintptr_t>(names[i]);
    }
    static uintptr_t chunks[2] = { reinterpret_cast<uintptr_t>(chunk), 0 };
    Serie::InitUE4(reinterpret_cast<uintptr_t>(chunks), 0x10);
    DynOff::bUseFProperty = true;
    DynOff::UFUNCTION_FLAGS = 0xB0;
    DynOff::UFUNCTION_TAIL_EXTRA = 0;
    DynOff::UFUNCTION_TAIL_MEASURED.store(-1);
    DynOff::bUFunctionFlagsDetected.store(true);

    auto A     = [](const void* p) { return reinterpret_cast<uintptr_t>(p); };
    auto putP  = [](uint8_t* b, int off, uintptr_t v) { memcpy(b + off, &v, sizeof(v)); };
    auto put32 = [](uint8_t* b, int off, int32_t v)   { memcpy(b + off, &v, sizeof(v)); };
    auto put64 = [](uint8_t* b, int off, uint64_t v)  { memcpy(b + off, &v, sizeof(v)); };
    static uint8_t fc[6][0x20] = {};
    auto fclass = [&](int nameIdx) { put32(fc[nameIdx], DynOff::FFIELDCLASS_NAME, nameIdx); return A(fc[nameIdx]); };
    auto prop = [&](uint8_t* p, int fcIdx, int nameIdx, int32_t off, int32_t size, uint8_t* next) {
        putP(p, DynOff::FFIELD_CLASS, fclass(fcIdx));
        put32(p, DynOff::FFIELD_NAME, nameIdx);
        put32(p, DynOff::FPROPERTY_OFFSET, off);
        put32(p, DynOff::FPROPERTY_ELEMSIZE, size);
        put32(p, DynOff::FPROPERTY_ELEMSIZE - 4, 1);
        putP(p, DynOff::FFIELD_NEXT, A(next));
    };
    auto boolLayout = [](uint8_t* p, uint8_t byteMask, uint8_t fieldMask) {
        const int at = DynOff::FBOOLPROP_FIELDSIZE;
        p[at] = 1; p[at + 1] = 0; p[at + 2] = byteMask; p[at + 3] = fieldMask;
    };
    auto cls = [&](uint8_t* c, int nameIdx, uint8_t* firstProp, int32_t size) {
        put32(c, Grimoire::OFF_UOBJECT_NAME, nameIdx);
        put32(c, DynOff::USTRUCT_PROPSSIZE, size);
        putP(c, DynOff::USTRUCT_CHILDPROPS, A(firstProp));
    };

    static uint8_t pOgi[0x100] = {}, pLps[0x100] = {}, pPc[0x100] = {}, pPawn[0x100] = {};
    static uint8_t pCmc[0x100] = {}, pColl[0x100] = {}, pMode[0x100] = {}, pVel[0x100] = {};
    static uint8_t cWorld[0x100] = {}, cGi[0x100] = {}, cLp[0x100] = {}, cPc[0x100] = {}, cPawn[0x100] = {};
    static uint8_t cCmc[0x100] = {};
    prop(pOgi, 1, 6, 0x30, 8, nullptr);      cls(cWorld, 14, pOgi, 0x38);
    prop(pLps, 2, 7, 0x30, 16, nullptr);     cls(cGi, 15, pLps, 0x40);
    prop(pPc, 1, 8, 0x30, 8, nullptr);       cls(cLp, 16, pPc, 0x38);
    static uint8_t pRot[0x100] = {};
    prop(pPawn, 1, 9, 0x30, 8, pRot);
    prop(pRot, 5, 32, 0x40, 12, nullptr);    cls(cPc, 17, pPawn, 0x4C);
    prop(pCmc, 1, 10, 0x30, 8, pColl);
    prop(pColl, 3, 13, 0x40, 1, nullptr);    boolLayout(pColl, kCollisionBit, kCollisionBit);
    cls(cPawn, 18, pCmc, 0x48);
    prop(pMode, 4, 11, 0x30, 1, pVel);
    prop(pVel, 5, 12, 0x40, 12, nullptr);    cls(cCmc, 19, pMode, 0x4C);

    // AActor::SetActorEnableCollision(bool bNewActorEnableCollision), in the pawn class's function list.
    static uint8_t fnClass[0x40] = {}, fn[0x100] = {}, fnParam[0x100] = {};
    put32(fnClass, Grimoire::OFF_UOBJECT_NAME, 20);                     // "Function"
    putP(fn, Grimoire::OFF_UOBJECT_CLASS, A(fnClass));
    put32(fn, Grimoire::OFF_UOBJECT_NAME, 21);
    putP(fn, DynOff::USTRUCT_CHILDPROPS, A(fnParam));
    prop(fnParam, 3, 22, 0, 1, nullptr);     boolLayout(fnParam, 0x01, 0xFF);
    put64(fnParam, DynOff::FPROPERTY_FLAGS, 0x0080ull | 0x0008001040000200ull);   // CPF_Parm, plain data
    putP(cPawn, DynOff::USTRUCT_CHILDREN, A(fn));
    put32(fn, 0xB0, 0x401);                                             // FUNC_Native, FUNC_Final

    static uint8_t world[0x60] = {}, gi[0x60] = {}, lp[0x60] = {}, pc[0x60] = {}, pawn[0x60] = {}, cmc[0x60] = {};
    static uintptr_t localPlayers[1] = {};
    putP(world, Grimoire::OFF_UOBJECT_CLASS, A(cWorld));
    putP(gi,    Grimoire::OFF_UOBJECT_CLASS, A(cGi));
    putP(lp,    Grimoire::OFF_UOBJECT_CLASS, A(cLp));
    putP(pc,    Grimoire::OFF_UOBJECT_CLASS, A(cPc));
    putP(pawn,  Grimoire::OFF_UOBJECT_CLASS, A(cPawn));
    putP(cmc,   Grimoire::OFF_UOBJECT_CLASS, A(cCmc));
    putP(world, 0x30, A(gi));
    localPlayers[0] = A(lp);
    putP(gi, 0x30, A(localPlayers)); put32(gi, 0x38, 1); put32(gi, 0x3C, 1);   // TArray {Data, Num, Max}
    putP(lp, 0x30, A(pc));
    putP(pc, 0x30, A(pawn));
    pawn[0x40] = 0xFF;                       // eight packed bools, bActorEnableCollision (0x02) among them: on
    g_gameRuns = true;
    // A second character of the same class, and the object array both are in.
    static uint8_t pawnB[0x60] = {}, cmcB[0x60] = {};
    putP(pawnB, Grimoire::OFF_UOBJECT_CLASS, A(cPawn));
    putP(cmcB,  Grimoire::OFF_UOBJECT_CLASS, A(cCmc));
    putP(pawnB, 0x30, A(cmcB));
    pawnB[0x40] = 0xFF;
    static uint8_t pawnItems[Grimoire::OBJECTS_PER_CHUNK * 24] = {}, pawnHeader[0x40] = {};
    static uintptr_t pawnTable[1] = { A(pawnItems) };
    auto inArray = [&](int32_t i, uint8_t* obj) {
        const uintptr_t at = A(obj);
        memcpy(pawnItems + i * 24, &at, sizeof at);
        memcpy(pawnItems + i * 24 + 12, &i, sizeof i);
        if (obj) put32(obj, Grimoire::OFF_UOBJECT_INDEX, i);
    };
    inArray(0, pawn); inArray(1, pawnB);
    putP(pawnHeader, 0x10, A(pawnTable));
    put32(pawnHeader, 0x20, 2); put32(pawnHeader, 0x24, 2); put32(pawnHeader, 0x28, 1); put32(pawnHeader, 0x2C, 1);
    Aura::InitWithExtendedLayout(A(pawnHeader), 24);
    static uintptr_t gworldSlot = 0;
    gworldSlot = A(world);

    auto mode = [&]() { return cmc[0x30]; };
    auto velocity = [&](int i) { float f = 0; memcpy(&f, cmc + 0x40 + i * 4, 4); return f; };
    auto setVelocity = [&](float x, float y, float z) { const float v[3] = { x, y, z }; memcpy(cmc + 0x40, v, 12); };
    auto collisionOn = [&]() { return (pawn[0x40] & kCollisionBit) != 0; };
    char got[96];
    auto num = [&](long long v) { snprintf(got, sizeof got, "%lld", v); return got; };
    const int tick = Grimoire::FLY_TICK_MS, pendingTick = Grimoire::PENDING_RESTORE_TICK_MS;

    {   blk("REFUSE - no world, no CharacterMovement: Fly refuses and starts nothing");
        g_cachedGWorld = 0;
        int32_t rc = Dunste::SetEnabled(true);
        check("REFUSE: with no world, the DLL is not ready", rc == Dunste::FR_ERR_NOT_INIT, num(rc));
        check("REFUSE: ...and Fly is not active", !Dunste::IsActive());
        g_cachedGWorld = A(&gworldSlot);
        rc = Dunste::SetEnabled(true);
        check("REFUSE: a pawn with no CharacterMovement is refused", rc == Dunste::FR_ERR_NO_CMC, num(rc));
        check("REFUSE: ...and Fly is not active", !Dunste::IsActive());
        putP(pawn, 0x30, A(cmc));
    }

    {   blk("ENABLE - the pawn flies, the mode is held, and with no key held it hovers");
        cmc[0x30] = 1;                       // MOVE_Walking
        setVelocity(50.0f, 60.0f, 70.0f);
        const int32_t rc = Dunste::SetEnabled(true);
        check("ENABLE: returns 1", rc == 1, num(rc));
        check("ENABLE ⭐: MovementMode is MOVE_Flying", mode() == Grimoire::MOVE_FLYING, num(mode()));
        check("ENABLE: Fly is active", Dunste::IsActive());
        check("ENABLE ⭐: with no key held the worker writes a hover -- zero velocity",
              waitFor([&] { return velocity(0) == 0 && velocity(1) == 0 && velocity(2) == 0; }, 40 * tick));
        cmc[0x30] = 1;                       // the game puts the pawn back on its feet
        check("ENABLE ⭐: the worker flies it again", waitFor([&] { return mode() == Grimoire::MOVE_FLYING; }, 40 * tick),
              num(mode()));
        Dunste::FlyStatus st;
        check("ENABLE: the status resolves", Dunste::GetStatus(st) == Dunste::FR_OK);
        check("ENABLE: ...active, with a CharacterMovement, flying", st.active && st.hasCmc && st.currentMode == 5);
        check("ENABLE: ...and the pawn's collision is read as it is: on", st.collision == 1, num(st.collision));
    }

    {   blk("NOCLIP - collision goes off through SetActorEnableCollision on the game thread, once");
        g_invokeRc.store(0);
        Dunste::SetNoclip(true);
        check("NOCLIP: the worker asks the game thread", waitFor([&] { return invokeCount() >= 1; }, 40 * tick));
        const Invoke inv = lastInvoke();
        check("NOCLIP ⭐: SetActorEnableCollision(false) on the pawn",
              inv.instance == A(pawn) && inv.ufunc == A(fn) && !inv.params.empty() && inv.params[0] == 0);
        check("NOCLIP: the pawn's collision is off", !collisionOn());
        Dunste::FlyStatus st;
        std::ignore = Dunste::GetStatus(st);
        check("NOCLIP ⭐: the status reports what happened -- collision off", st.noclip && st.collision == 0,
              num(st.collision));
        const size_t n = invokeCount();
        Sleep(static_cast<DWORD>(20 * tick));
        check("NOCLIP: an applied change is recorded, not asked again every tick", invokeCount() == n,
              num(static_cast<long long>(invokeCount() - n)));
    }

    {   blk("DISABLE - the captured mode comes back, the velocity is zeroed, collision is restored");
        setVelocity(5.0f, 5.0f, 5.0f);
        const int32_t rc = Dunste::SetEnabled(false);
        check("DISABLE: returns 0", rc == 0, num(rc));
        check("DISABLE ⭐: MovementMode is the captured MOVE_Walking again", mode() == 1, num(mode()));
        check("DISABLE: the velocity is zeroed", velocity(0) == 0 && velocity(1) == 0 && velocity(2) == 0);
        const Invoke inv = lastInvoke();
        check("DISABLE ⭐: SetActorEnableCollision(true) on the pawn the collision was turned off on",
              inv.instance == A(pawn) && !inv.params.empty() && inv.params[0] == 1);
        check("DISABLE: the pawn collides again", collisionOn());
        check("DISABLE: Fly is not active", !Dunste::IsActive());
    }

    {   blk("DEFERRED - a disable while the game thread is stalled keeps the record and restores when it answers");
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("setup: collision off", waitFor([&] { return !collisionOn(); }, 40 * tick));
        g_responsive.store(false);
        const size_t n = invokeCount();
        const int32_t rc = Dunste::SetEnabled(false);
        check("DEFERRED: the disable returns 0", rc == 0, num(rc));
        check("DEFERRED: nothing is sent to a stalled game thread", invokeCount() == n);
        Sleep(static_cast<DWORD>(3 * pendingTick));
        check("DEFERRED ⭐: the pawn is still non-colliding -- and the record is kept", !collisionOn() && invokeCount() == n);
        g_responsive.store(true);
        check("DEFERRED ⭐: once the game thread answers, the collision is restored",
              waitFor([&] { return collisionOn(); }, 8 * pendingTick));
    }

    // [FLY-SEETHRU-FAILED-ENABLE-KILLS-PENDING-RESTORE] SetEnabled stops a deferred restore before it knows the enable
    // will work; a refused enable never took the pawn over, so the restore is still owed and must be armed again.
    {   blk("REARM - an enable that is refused re-arms the restore it superseded");
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("setup: collision off", waitFor([&] { return !collisionOn(); }, 40 * tick));
        g_responsive.store(false);
        check("setup: the disable defers its restore", Dunste::SetEnabled(false) == 0 && !collisionOn());
        putP(pawn, 0x30, 0);                 // the CharacterMovement is gone: the next enable is refused
        const int32_t rc = Dunste::SetEnabled(true);
        check("REARM: the enable is refused", rc == Dunste::FR_ERR_NO_CMC, num(rc));
        g_responsive.store(true);
        check("REARM ⭐: the restore it stopped is armed again and lands once the game thread answers",
              waitFor([&] { return collisionOn(); }, 8 * pendingTick));
        putP(pawn, 0x30, A(cmc));
    }

    {   blk("QUEUED - a call the game thread queued is recorded, so the next toggle undoes it");
        g_invokeRc.store(-5);
        const size_t n = invokeCount();
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("QUEUED: the disable is sent", waitFor([&] { return invokeCount() > n; }, 40 * tick));
        const size_t sent = invokeCount();
        Sleep(static_cast<DWORD>(20 * tick));
        check("QUEUED ⭐: a queued call is not sent again -- it will run", invokeCount() == sent,
              num(static_cast<long long>(invokeCount() - sent)));
        g_invokeRc.store(0);
        pawn[0x40] = static_cast<uint8_t>(pawn[0x40] & ~kCollisionBit);   // the queued call ran
        check("QUEUED: the disable returns 0", Dunste::SetEnabled(false) == 0);
        const Invoke inv = lastInvoke();
        check("QUEUED ⭐: the disable undoes it -- SetActorEnableCollision(true)", !inv.params.empty() && inv.params[0] == 1);
        check("QUEUED: the pawn collides again", collisionOn());
    }

    {   blk("REFUSED - a refused call changes nothing and is retried, backing off");
        g_invokeRc.store(-8);
        const size_t n = invokeCount();
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("REFUSED: the disable is sent", waitFor([&] { return invokeCount() > n; }, 40 * tick));
        const size_t first = invokeCount();
        Sleep(static_cast<DWORD>(20 * tick));
        check("REFUSED ⭐: it backs off -- not asked again every tick", invokeCount() == first,
              num(static_cast<long long>(invokeCount() - first)));
        check("REFUSED: the pawn still collides", collisionOn());
        g_invokeRc.store(0);
        check("REFUSED ⭐: after the back-off it is asked again, and lands",
              waitFor([&] { return !collisionOn(); }, 200 * tick));
        check("REFUSED: the disable returns 0", Dunste::SetEnabled(false) == 0);
        check("REFUSED: the pawn collides again", collisionOn());
    }

    // [FLY-NOCLIP-SWITCH-2026-12-30] The engine does not give a pawn its collision back when it is possessed.
    {   blk("SWITCH - every pawn whose collision Noclip took gets it back, not only the last one");
        auto collides = [&](const uint8_t* p) { return (p[0x40] & kCollisionBit) != 0; };
        auto callsOn = [&](const uint8_t* p, size_t from) {
            std::lock_guard<std::mutex> lk(g_invokesMu);
            size_t n = 0;
            for (size_t i = from; i < g_invokes.size(); ++i) n += g_invokes[i].instance == A(p);
            return n;
        };
        cmc[0x30] = cmcB[0x30] = 1;
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1 && waitFor([&] { return !collides(pawn); }, 40 * tick));
        putP(pc, 0x30, A(pawnB));
        check("SWITCH: the new pawn passes through walls", waitFor([&] { return !collides(pawnB); }, 40 * tick));
        check("SWITCH ⭐: the one left behind collides again while Fly goes on",
              waitFor([&] { return collides(pawn); }, 40 * tick) && Dunste::IsActive() && !collides(pawnB));
        putP(pc, 0x30, A(pawn));
        check("SWITCH ⭐: ...and back again, the same the other way",
              waitFor([&] { return !collides(pawn) && collides(pawnB); }, 80 * tick));
        // An OFF with two owed at once: the first one's restore was refused, and then the game thread stalls.
        g_refuseFor = A(pawn);
        putP(pc, 0x30, A(pawnB));
        check("setup: neither collides", waitFor([&] { return !collides(pawnB); }, 40 * tick) && !collides(pawn));
        g_responsive.store(false);
        std::ignore = Dunste::SetEnabled(false);
        g_refuseFor = 0;
        g_responsive.store(true);
        check("SWITCH ⭐: the deferred restore gives both their collision",
              waitFor([&] { return collides(pawn) && collides(pawnB); }, 8 * pendingTick) && waitFor([&] { return !s_pendingRunning; }, 40 * tick));

        // An OFF before the worker saw the switch.
        putP(pc, 0x30, A(pawn));
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1 && waitFor([&] { return !collides(pawn); }, 40 * tick));
        g_responsive.store(false);
        putP(pc, 0x30, A(pawnB));
        Sleep(static_cast<DWORD>(5 * tick));
        std::ignore = Dunste::SetEnabled(false);
        g_responsive.store(true);
        check("SWITCH ⭐: an OFF right after the switch gives it back to the one it was taken from",
              waitFor([&] { return collides(pawn); }, 8 * pendingTick) && collides(pawnB));

        // A pawn that is gone is owed nothing: its memory belongs to somebody else.
        putP(pc, 0x30, A(pawn));
        std::ignore = Dunste::SetEnabled(false);
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1 && waitFor([&] { return !collides(pawn); }, 40 * tick));
        g_responsive.store(false);
        putP(pc, 0x30, A(pawnB));
        inArray(0, nullptr);
        // A tick picks its pawn before it asks whether the game thread answers: one that picked this pawn while it still
        // existed has to end before the thread answers again.
        Sleep(static_cast<DWORD>(5 * tick));
        size_t n = invokeCount();
        g_responsive.store(true);
        check("SWITCH: the new pawn is taken", waitFor([&] { return !collides(pawnB); }, 40 * tick));
        Sleep(static_cast<DWORD>(10 * tick));
        std::ignore = Dunste::SetEnabled(false);
        check("SWITCH ⭐: a destroyed pawn is not called", callsOn(pawn, n) == 0 && collides(pawnB), num(static_cast<long long>(callsOn(pawn, n))));
        // The respawn comes at the same address, with its own collision on.
        pawn[0x40] = 0xFF;
        inArray(0, pawn);
        putP(pc, 0x30, A(pawn));
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1 && waitFor([&] { return !collides(pawn); }, 40 * tick));
        { const int32_t number = 7; memcpy(pawn + Grimoire::OFF_UOBJECT_NAME + 4, &number, 4); }
        pawn[0x40] = 0xFF;
        check("SWITCH ⭐: a new pawn at the old one's address is asked for as well", waitFor([&] { return !collides(pawn); }, 40 * tick));
        std::ignore = Dunste::SetEnabled(false);
        put32(pawn, Grimoire::OFF_UOBJECT_NAME + 4, 0);
        check("SWITCH: off, and it collides", collides(pawn) && collides(pawnB));
    }

    // [FLY-MODE-NONE-2026-12-30] MOVE_None is the engine's DisableMovement: nothing moves a pawn out of it but the game.
    {   blk("MODE - what an OFF gives back is a mode the pawn can move in");
        auto comesBackAs = [&](uint8_t at, int game) {
            cmc[0x30] = at;
            std::ignore = Dunste::SetEnabled(true);
            if (game >= 0) {
                cmc[0x30] = static_cast<uint8_t>(game);
                std::ignore = waitFor([&] { return mode() == Grimoire::MOVE_FLYING; }, 40 * tick);
            }
            std::ignore = Dunste::SetEnabled(false);
            return mode();
        };
        Dunste::SetNoclip(false);
        int m = comesBackAs(0, 1);
        check("MODE ⭐: turned on in a cutscene that ended meanwhile, the pawn walks", m == 1, num(m));
        m = comesBackAs(0, -1);
        check("MODE ⭐: ...and when the game never said so", m == 1, num(m));
        m = comesBackAs(1, 4);
        check("MODE ⭐: the mode the game last asked for is the one to give back", m == 4, num(m));
        m = comesBackAs(3, 0);
        check("MODE: ...but not that nothing may move", m == 3, num(m));
        cmc[0x30] = 1;
        Dunste::SetNoclip(true);
    }

    // The MovementMode write IS the effect, so a write that fails must not read as a pawn flying, nor a restore that
    // fails as a clean disable. Macht::WriteBytes makes a page writable for its write, so a read-only page is no
    // obstacle; a read-only VIEW of a section is -- its protection cannot be raised past the view's. The same object
    // is reached through two views: one the test writes through, one the pawn points at.
    {   blk("WRITEFAIL - a MovementMode write that fails is reported, never a pawn claimed flying or landed");
        HANDLE sec = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 0x1000, nullptr);
        uint8_t* rw = sec ? static_cast<uint8_t*>(MapViewOfFile(sec, FILE_MAP_WRITE, 0, 0, 0x1000)) : nullptr;
        uint8_t* ro = sec ? static_cast<uint8_t*>(MapViewOfFile(sec, FILE_MAP_READ, 0, 0, 0x1000)) : nullptr;
        check("setup: a section with a writable and a read-only view", rw && ro);
        if (rw && ro) {
            memcpy(rw, cmc, sizeof(cmc));            // the same object: its class, mode and velocity
            rw[0x30] = 1;
            putP(pawn, 0x30, A(ro));
            int32_t rc = Dunste::SetEnabled(true);
            check("WRITEFAIL ⭐: an enable whose MovementMode write fails returns FR_ERR_WRITE", rc == Dunste::FR_ERR_WRITE,
                  num(rc));
            check("WRITEFAIL: ...and Fly is not active", !Dunste::IsActive());
            putP(pawn, 0x30, A(rw));
            rc = Dunste::SetEnabled(true);
            check("WRITEFAIL control: the same object through the writable view -- enabled", rc == 1, num(rc));
            putP(pawn, 0x30, A(ro));
            rc = Dunste::SetEnabled(false);
            check("WRITEFAIL ⭐: a disable whose restore fails says so -- FR_ERR_WRITE, not 0", rc == Dunste::FR_ERR_WRITE,
                  num(rc));
            check("WRITEFAIL: ...and the worker is stopped all the same", !Dunste::IsActive());
            putP(pawn, 0x30, A(cmc));
        }
        if (ro) UnmapViewOfFile(ro);
        if (rw) UnmapViewOfFile(rw);
        if (sec) CloseHandle(sec);
    }

    {   blk("KNOBS - speed is clamped to the slider's range, a preset must exist");
        std::ignore = Dunste::SetSpeed(1.0);
        Dunste::FlyStatus st;
        std::ignore = Dunste::GetStatus(st);
        check("KNOBS: a speed below the floor is the floor", st.speed == Grimoire::FLY_SPEED_MIN);
        std::ignore = Dunste::SetSpeed(1.0e9);
        std::ignore = Dunste::GetStatus(st);
        check("KNOBS: a speed above the ceiling is the ceiling", st.speed == Grimoire::FLY_SPEED_MAX);
        check("KNOBS: a preset that does not exist is refused", Dunste::SetPreset(99) == Dunste::FR_ERR_REFLECT);
        check("KNOBS: an existing one is taken", Dunste::SetPreset(Dunste::PRESET_NUMPAD) == Dunste::FR_OK);
    }

    // ── one tick at a time, with no worker ──────────────────────────────────────────────────────────────────────

    const double speed = 1000.0;
    auto fresh = [&] {   // an ON just made on a walking pawn, without its worker
        Dunste::StopWorker();
        s_state = FlyState{};
        s_state.active = true;
        s_state.speed = speed;
        s_state.capturedPawn = A(pawn);
        s_state.baseCaptured = true;
        memset(g_keys, 0, sizeof g_keys);
        g_front = reinterpret_cast<HWND>(1);
        g_frontPid = GetCurrentProcessId();
        cmc[0x30] = Grimoire::MOVE_FLYING;
        const float still[3] = { 0, 0, 0 };
        memcpy(pc + 0x40, still, 12);
        ForgetLog();
    };
    uintptr_t askPawn = 0;
    int askOn = -1;
    auto once = [&] {
        Ctx c;
        const int32_t rc = ResolveCtx(c, false);
        askPawn = 0xDEAD; askOn = -1;
        FlyTickLocked(c, askPawn, askOn);
        return rc;
    };
    auto moves = [&](double x, double y, double z) {
        return std::fabs(velocity(0) - x) < 0.01 && std::fabs(velocity(1) - y) < 0.01 && std::fabs(velocity(2) - z) < 0.01;
    };
    char where[96];
    auto vel = [&]() { snprintf(where, sizeof where, "%.2f %.2f %.2f", velocity(0), velocity(1), velocity(2)); return where; };

    {   blk("KEYS - which way each key flies");
        fresh();
        struct { const char* what; int act; double x, y, z; } const each[] = {
            { "forward", A_FWD, 1, 0, 0 }, { "back", A_BACK, -1, 0, 0 }, { "left", A_LEFT, 0, -1, 0 }, { "right", A_RIGHT, 0, 1, 0 },
            { "up", A_UP, 0, 0, 1 }, { "down", A_DOWN, 0, 0, -1 }, { "turn left", A_YAW_L, 0, 0, 0 }, { "turn right", A_YAW_R, 0, 0, 0 } };
        const uint8_t keys[3][8] = { { 'W', 'S', 'A', 'D', 'Q', 'E', 'Z', 'C' },
                                     { VK_NUMPAD8, VK_NUMPAD2, VK_NUMPAD4, VK_NUMPAD6, VK_NUMPAD7, VK_NUMPAD9, VK_NUMPAD1, VK_NUMPAD3 },
                                     { VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_INSERT, VK_DELETE, VK_PRIOR, VK_NEXT } };
        for (int32_t p = 0; p < 3; ++p) {
            std::ignore = Dunste::SetPreset(p);
            Dunste::FlyStatus st;
            std::ignore = Dunste::GetStatus(st);
            for (const auto& e : each) {
                memset(g_keys, 0, sizeof g_keys);
                g_keys[keys[p][e.act]] = static_cast<SHORT>(0x8000);
                once();
                snprintf(got, sizeof got, "KEYS: preset %d, %s", p, e.what);
                check(got, st.preset == p && moves(e.x * speed, e.y * speed, e.z * speed), vel());
            }
        }
        std::ignore = Dunste::SetPreset(Dunste::PRESET_WASD);
        check("KEYS: neither -1 nor one past the last is a preset", Dunste::SetPreset(-1) == Dunste::FR_ERR_REFLECT
              && Dunste::SetPreset(Dunste::PRESET_COUNT) == Dunste::FR_ERR_REFLECT && s_state.preset == Dunste::PRESET_WASD);
        const float yaw90[3] = { 10, 90, 20 };   // pitch, yaw, roll: only the yaw turns the way forward
        memcpy(pc + 0x40, yaw90, 12);
        memset(g_keys, 0, sizeof g_keys);
        g_keys['W'] = static_cast<SHORT>(0x8000);
        once();
        check("KEYS ⭐: forward is where the camera looks", moves(0, speed, 0), vel());
        g_keys['W'] = 0; g_keys['D'] = static_cast<SHORT>(0x8000);
        once();
        check("KEYS ⭐: ...and right is to its right", moves(-speed, 0, 0), vel());
        g_keys['W'] = g_keys['Z'] = static_cast<SHORT>(0x8000);
        once();
        const double third = speed / std::sqrt(3.0);
        check("KEYS ⭐: three keys at once are no faster than one", moves(-third, third, third), vel());
        g_keys['D'] = g_keys['Z'] = 0; g_keys['S'] = static_cast<SHORT>(0x8000);
        once();
        check("KEYS: two that oppose hover", moves(0, 0, 0), vel());
        g_keys['S'] = 0; g_keys['W'] = 1;   // pressed since the last look, not held now
        once();
        check("KEYS: a key let go again does not fly", moves(0, 0, 0), vel());
        g_keys['W'] = static_cast<SHORT>(0x8000);
        g_frontPid = GetCurrentProcessId() + 4;
        once();
        check("KEYS ⭐: keys typed into another window do not fly the pawn", moves(0, 0, 0), vel());
        g_frontPid = GetCurrentProcessId(); g_front = nullptr;
        once();
        check("KEYS: nor with no window in front", moves(0, 0, 0), vel());
        g_front = reinterpret_cast<HWND>(1);
        once();
        check("KEYS control: the same key, the game in front again", moves(0, speed, 0), vel());
        // UE5's double vectors.
        static uint8_t dMode[0x100] = {}, dVel[0x100] = {}, cBig[0x100] = {}, dPawn[0x100] = {}, dRot[0x100] = {}, cBigPc[0x100] = {};
        static uint8_t big[0x60] = {}, bigPc[0x60] = {};
        prop(dMode, 4, 11, 0x30, 1, dVel);   prop(dVel, 5, 12, 0x40, 24, nullptr);  cls(cBig, 33, dMode, 0x58);
        prop(dPawn, 1, 9, 0x30, 8, dRot);    prop(dRot, 5, 32, 0x40, 24, nullptr);  cls(cBigPc, 17, dPawn, 0x58);
        putP(big, Grimoire::OFF_UOBJECT_CLASS, A(cBig));    big[0x30] = Grimoire::MOVE_FLYING;
        putP(bigPc, Grimoire::OFF_UOBJECT_CLASS, A(cBigPc)); putP(bigPc, 0x30, A(pawn));
        const double look[3] = { 0, 180, 0 };
        memcpy(bigPc + 0x40, look, 24);
        putP(lp, 0x30, A(bigPc)); putP(pawn, 0x30, A(big));
        once();
        double v[3];
        memcpy(v, big + 0x40, 24);
        snprintf(where, sizeof where, "%.2f %.2f %.2f", v[0], v[1], v[2]);
        check("KEYS ⭐: vectors of doubles are read and written as doubles", std::fabs(v[0] + speed) < 0.01 && std::fabs(v[1]) < 0.01 && v[2] == 0, where);
        putP(lp, 0x30, A(pc)); putP(pawn, 0x30, A(cmc));
        memset(g_keys, 0, sizeof g_keys);
    }

    {   blk("TICK - what a tick keeps, asks for and says");
        fresh();
        setVelocity(5, 6, 7);
        check("TICK: a pawn that resolves", once() == Dunste::FR_OK && s_state.tick == 1);
        check("TICK ⭐: the first says what the game left and what was set",
              Logged("Fly tick 1: noclip=0 collOff=0 mode=5(want 5) keys=0x000 camYaw=0 drift=0 velGameLeft=(5,6,7) velWeSet=(0,0,0)") == 1);
        for (int i = 2; i <= 121; ++i) once();
        check("TICK: ...then one in 120", Logged("Fly tick ") == 2 && Logged("Fly tick 120:") == 1, num(static_cast<long long>(Logged("Fly tick "))));
        cmc[0x30] = 3;
        once(); once();
        check("TICK: a mode the game put back is counted once", mode() == Grimoire::MOVE_FLYING && s_state.driftCount == 1, num(s_state.driftCount));
        check("TICK: collision as it should be asks for nothing", askPawn == 0);
        s_state.noclip = true;
        once();
        check("TICK ⭐: Noclip asks for it to go off", askPawn == A(pawn) && askOn == 0);
        RecordCollisionLocked(A(pawn), true);
        once();
        check("TICK: ...and off it is asked for no more", askPawn == 0);
        s_state.ghosts.clear(); RecordCollisionLocked(A(pawnB), true);
        once();
        check("TICK ⭐: a new pawn is asked for again", askPawn == A(pawn) && askOn == 0);
        RecordCollisionLocked(A(pawn), true);
        once();
        check("TICK ⭐: ...and then the old one's is asked back", askPawn == A(pawnB) && askOn == 1);
        RecordCollisionLocked(A(pawnB), false);
        s_state.noclip = false;
        once();
        check("TICK ⭐: Noclip off asks for it back", askPawn == A(pawn) && askOn == 1);
        // The pawn that respawns brings its own mode.
        s_state.ghosts.clear();
        s_state.capturedPawn = A(cmc); s_state.baseMode = 9; s_state.baseCaptured = false;
        cmc[0x30] = 3;
        once();
        check("TICK ⭐: a new pawn's own mode is the one to give back", s_state.capturedPawn == A(pawn) && s_state.baseCaptured && s_state.baseMode == 3,
              num(s_state.baseMode));
        s_state.capturedPawn = A(gi);
        once();
        check("TICK: ...and walking for one that comes flying", s_state.baseMode == 1, num(s_state.baseMode));
        // A CharacterMovement whose fields are not those: nothing to fly.
        static uint8_t bVel[0x100] = {}, cBare[0x100] = {}, bare[0x60] = {};
        prop(bVel, 5, 12, 0x40, 12, nullptr);  cls(cBare, 34, bVel, 0x4C);
        putP(bare, Grimoire::OFF_UOBJECT_CLASS, A(cBare));
        putP(pawn, 0x30, A(bare));
        s_state = FlyState{};
        check("TICK: a movement component without a mode is refused", Dunste::SetEnabled(true) == Dunste::FR_ERR_REFLECT && !Dunste::IsActive());
        Dunste::FlyStatus st;
        check("TICK: ...and the status says why, with the collision it can still read", Dunste::GetStatus(st) == Dunste::FR_ERR_REFLECT
              && st.code == Dunste::FR_ERR_REFLECT && !st.hasCmc && !st.modeResolved && st.collision == 1);
        putP(pawn, 0x30, A(cmc));
        st.hasCmc = false; st.cmcAddr = 7; st.code = 9;
        check("TICK: a status is filled whole", Dunste::GetStatus(st) == Dunste::FR_OK && st.code == 0 && st.hasCmc && st.cmcAddr == A(cmc)
              && st.modeResolved && st.currentMode == mode() && !st.active && !st.noclip);
        s_state = FlyState{};
    }

    {   blk("WORKER - what the worker asks for, and what it says of it");
        fresh();
        s_state = FlyState{};
        g_responsive.store(true); g_invokeRc.store(0);
        cmc[0x30] = 1;
        Dunste::SetNoclip(true);
        std::ignore = Dunste::SetEnabled(true);
        check("WORKER ⭐: the call is made as a worker's, which a missing hook refuses", waitFor([&] { return !collisionOn(); }, 40 * tick) && g_askedByWorker);
        ForgetLog();
        g_initInProgress = true;
        Sleep(static_cast<DWORD>(3 * tick));
        cmc[0x30] = 1;
        Sleep(static_cast<DWORD>(15 * tick));
        check("WORKER ⭐: no tick while the object array is being settled", mode() == 1, num(mode()));
        g_initInProgress = false;
        check("WORKER: ...and again after", waitFor([&] { return mode() == Grimoire::MOVE_FLYING; }, 40 * tick));
        // Noclip off while the game thread is away.
        g_responsive.store(false);
        Dunste::SetNoclip(false);
        check("WORKER: a change that cannot be asked for is said once", waitFor([&] { return Logged("collision restore deferred") == 1; }, 40 * tick));
        Sleep(static_cast<DWORD>(10 * tick));
        check("WORKER: ...not every tick", Logged("deferred") == 1 && !collisionOn());
        g_invokeRc.store(-8);
        g_responsive.store(true);
        check("WORKER: refused, it says so and when it asks again", waitFor([&] { return Logged("collision restore REFUSED by the dispatcher") == 1; }, 40 * tick));
        g_invokeRc.store(0);
        check("WORKER ⭐: ...and it is given back while still flying", waitFor([&] { return collisionOn(); }, 200 * tick) && mode() == Grimoire::MOVE_FLYING
              && waitFor([&] { std::lock_guard<std::mutex> lk(s_mutex); return s_state.ghosts.empty(); }, 40 * tick));
        // Every success starts the count of refusals and deferrals anew.
        g_invokeRc.store(-8);
        ForgetLog();
        Dunste::SetNoclip(true);
        check("WORKER: the next refusal is said again, and asked for at once", waitFor([&] { return Logged("collision disable REFUSED by the dispatcher") == 1; }, 40 * tick));
        g_invokeRc.store(-5);
        const size_t n = invokeCount();
        check("WORKER: a queued one is no refusal", waitFor([&] { return invokeCount() > n; }, 200 * tick) && Logged("QUEUED (rc=-5") == 1
              && !Logged("SetActorEnableCollision(0) applied"));
        g_invokeRc.store(0);
        ForgetLog();
        check("WORKER: off", Dunste::SetEnabled(false) == 0 && Logged("Fly: worker stopped") == 1 && Logged("Fly: DISABLED") == 1);
        check("WORKER control: that call was the caller's own", !g_askedByWorker);
    }

    {   blk("SETTER - which function takes the collision away");
        s_state = FlyState{};
        g_invokeRc.store(0);
        uint16_t size = 0x4001, before = 0;
        const int sizeAt = DynOff::UFUNCTION_FLAGS + 6;
        memcpy(&before, fn + sizeAt, 2);
        memcpy(fn + sizeAt, &size, 2);
        Ubel::ClearNameCache();
        size_t n = invokeCount();
        ForgetLog();
        check("SETTER ⭐: one whose parameters are absurdly large is none", InvokeSetCollision(A(pawn), false) == CollisionApply::Absent && invokeCount() == n
              && Logged("SetActorEnableCollision NOT FOUND") == 1);
        size = 0x4000;
        memcpy(fn + sizeAt, &size, 2);
        check("SETTER: at the limit it is called, with all of its parameters", InvokeSetCollision(A(pawn), false) == CollisionApply::Applied
              && lastInvoke().params.size() == 0x4000 && lastInvoke().params[0] == 0 && Logged("SetActorEnableCollision(0) applied") == 1,
              num(static_cast<long long>(lastInvoke().params.size())));
        memcpy(fn + sizeAt, &before, 2);
        check("SETTER: on again", InvokeSetCollision(A(pawn), true) == CollisionApply::Applied && lastInvoke().params[0] == 1 && collisionOn());
        put32(fnParam, DynOff::FFIELD_NAME, 23);   // "Player": not the parameter that is meant
        Ubel::ClearNameCache();
        check("SETTER: a parameter of another name is left alone", InvokeSetCollision(A(pawn), true) == CollisionApply::Applied && lastInvoke().params[0] == 0);
        put32(fnParam, DynOff::FFIELD_NAME, 22);
        put32(fn, Grimoire::OFF_UOBJECT_NAME, 35);   // a build that kept the name in lower case
        Ubel::ClearNameCache();
        check("SETTER: the name in another case is the same function", InvokeSetCollision(A(pawn), true) == CollisionApply::Applied && lastInvoke().params[0] == 1);
        put32(fn, Grimoire::OFF_UOBJECT_NAME, 21);
        Ubel::ClearNameCache();
        n = invokeCount();
        check("SETTER: no pawn yet is no answer", InvokeSetCollision(0, false) == CollisionApply::Refused && invokeCount() == n);
        // A game without the function flies all the same, and is told once.
        putP(cPawn, DynOff::USTRUCT_CHILDREN, 0);
        Ubel::ClearNameCache();
        ForgetLog();
        cmc[0x30] = 1;
        Dunste::SetNoclip(true);
        std::ignore = Dunste::SetEnabled(true);
        Sleep(static_cast<DWORD>(20 * tick));
        check("SETTER ⭐: a game without it is asked once, not every tick", Logged("NOT FOUND") == 1 && mode() == Grimoire::MOVE_FLYING && collisionOn(),
              num(static_cast<long long>(Logged("NOT FOUND"))));
        check("SETTER: ...and its OFF waits for nothing", Dunste::SetEnabled(false) == 0 && !s_pendingRunning && mode() == 1);
        putP(cPawn, DynOff::USTRUCT_CHILDREN, A(fn));
        Ubel::ClearNameCache();
    }

    {   blk("GIVEUP - a restore nobody can make is not waited for for ever");
        auto ghosted = [&] {
            g_responsive.store(true); g_invokeRc.store(0);
            Dunste::SetNoclip(true);
            std::ignore = Dunste::SetEnabled(true);
            return waitFor([&] { return !collisionOn(); }, 40 * tick);
        };
        Grimoire::FxPendingMax = 2 * pendingTick;
        check("setup: no collision", ghosted());
        g_responsive.store(false);
        ForgetLog();
        std::ignore = Dunste::SetEnabled(false);
        check("GIVEUP: why it is still off is said", Logged("(game thread unresponsive)") == 1);
        check("GIVEUP ⭐: the game thread never comes back: said, and the wait ends", waitFor([&] { return Logged("gave up waiting for the game thread") == 1; }, 8 * pendingTick)
              && waitFor([&] { return !s_pendingRunning; }, 40 * tick) && !collisionOn());
        g_responsive.store(true);
        check("GIVEUP: the next OFF gives it back, for the record was kept", Dunste::SetEnabled(false) == 0 && collisionOn());
        check("setup: no collision", ghosted());
        g_invokeRc.store(-8);
        ForgetLog();
        std::ignore = Dunste::SetEnabled(false);
        check("GIVEUP: a refusal is the other reason", Logged("(the dispatcher REFUSED the restore)") == 1);
        check("GIVEUP ⭐: it answers and refuses: said, and the wait ends", waitFor([&] { return Logged("every collision restore is REFUSED") == 1; }, 8 * pendingTick)
              && waitFor([&] { return !s_pendingRunning; }, 40 * tick) && !collisionOn());
        Grimoire::FxPendingMax = Grimoire::PENDING_RESTORE_MAX_MS;
        ForgetLog();
        std::ignore = Dunste::SetEnabled(false);
        Sleep(static_cast<DWORD>(2 * pendingTick + 50));
        check("GIVEUP: while it is waited for each round asks again", s_pendingRunning && Logged("NOT applied") >= 2);
        const size_t n = invokeCount();
        g_invokeRc.store(0);
        check("GIVEUP ⭐: ...and once it lands the record goes and the wait ends", waitFor([&] { return Logged("pawn collision restored") == 1; }, 8 * pendingTick)
              && waitFor([&] { return !s_pendingRunning; }, 40 * tick) && collisionOn() && s_state.ghosts.empty() && g_askedByWorker
              && invokeCount() == n + 1);
        // One wait at a time, and none for a pawn somebody put back meanwhile.
        check("setup: no collision", ghosted());
        g_responsive.store(false);
        std::ignore = Dunste::SetEnabled(false);
        ForgetLog();
        { std::lock_guard<std::mutex> lk(s_mutex); s_state.ghosts.clear(); }
        check("GIVEUP: nothing left to put back: the wait ends without a call", waitFor([&] { return !s_pendingRunning; }, 8 * pendingTick)
              && !Logged("gave up") && !Logged("collision restored"));
        s_state = FlyState{};
        pawn[0x40] = 0xFF;
        g_responsive.store(true);
        g_invokeRc.store(0);
        // Another ON is another Fly: its counts start over, and what the last one owed is not owed twice.
        Dunste::SetNoclip(false);
        cmc[0x30] = 1;
        s_state.tick = 50; s_state.driftCount = 9;
        std::ignore = Dunste::SetEnabled(true);
        check("AFTER: a new ON counts from the start", waitFor([&] { return s_state.tick > 0; }, 40 * tick) && s_state.tick < 40 && s_state.driftCount == 0,
              num(s_state.driftCount));
        g_initInProgress = true;                 // a shutdown under a scan leaves the pawn hovering, its landing owed
        Tot::RequestShutdown();
        Dunste::Shutdown();
        Tot::ResetShutdown();
        g_initInProgress = false;
        check("setup: left hovering", mode() == Grimoire::MOVE_FLYING && s_state.landingOwed);
        std::ignore = Dunste::SetEnabled(false);
        check("AFTER: OFF lands it", mode() == 1 && !s_state.landingOwed, num(mode()));
        cmc[0x30] = Grimoire::MOVE_FLYING;       // the game's own flight
        std::ignore = Dunste::SetEnabled(false);
        check("AFTER ⭐: ...once: a flight the game starts later is the game's", mode() == Grimoire::MOVE_FLYING, num(mode()));
        cmc[0x30] = 1;
        Dunste::FlyStatus dirty;
        dirty.hasCmc = true; dirty.cmcAddr = 7; dirty.modeResolved = true;
        g_cachedGWorld = 0;
        check("AFTER: a status with no world keeps nothing of the caller's", Dunste::GetStatus(dirty) == Dunste::FR_ERR_NOT_INIT && !dirty.hasCmc
              && dirty.cmcAddr == 0 && !dirty.modeResolved && dirty.collision == -1, num(dirty.collision));
        g_cachedGWorld = A(&gworldSlot);
        std::ignore = Dunste::SetPreset(Dunste::PRESET_NUMPAD);
        Dunste::SetNoclip(true);
        g_front = nullptr;
        memset(g_keys, 0, sizeof g_keys);
    }

    // [REENABLE-HOLDS-NO-WORKER-2026-12-22]
    {   blk("SHUTDOWN - a shutdown lands the pawn, and an ON during it is refused; a restart flies again");
        g_responsive.store(true);
        g_invokeRc.store(0);
        cmc[0x30] = 1;
        setVelocity(5.0f, 5.0f, 5.0f);
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("setup: collision off", waitFor([&] { return !collisionOn(); }, 40 * tick));
        Tot::RequestShutdown();
        Dunste::Shutdown();
        check("SHUTDOWN ⭐: the pawn walks, stands still and collides again",
              mode() == 1 && velocity(0) == 0 && collisionOn(), num(mode()));
        check("SHUTDOWN ⭐: ...and Fly is not active", !Dunste::IsActive());
        const int32_t rc = Dunste::SetEnabled(true);
        check("SHUTDOWN ⭐: an ON during it is refused and writes nothing",
              rc == Dunste::FR_ERR_NOT_INIT && mode() == 1 && !Dunste::IsActive(), num(rc));
        cmc[0x30] = 3;                       // MOVE_Falling: the game's, with Fly off
        Dunste::Shutdown();
        check("SHUTDOWN: with Fly off a shutdown writes nothing", mode() == 3, num(mode()));
        cmc[0x30] = 1;
        Tot::ResetShutdown();
        check("SHUTDOWN: after a restart Fly goes on", Dunste::SetEnabled(true) == 1);
        cmc[0x30] = 1;
        check("SHUTDOWN ⭐: ...and is re-asserted", waitFor([&] { return mode() == Grimoire::MOVE_FLYING; }, 40 * tick), num(mode()));
        check("setup: off", Dunste::SetEnabled(false) == 0 && collisionOn());
    }

    {   blk("SHUTSTALL - the collision cannot come back during a shutdown: the pawn is left hovering, not dropped");
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("setup: collision off", waitFor([&] { return !collisionOn(); }, 40 * tick));
        g_responsive.store(false);
        Tot::RequestShutdown();
        Dunste::Shutdown();
        check("SHUTSTALL ⭐: with no collision and nothing left to restore it, a walking pawn would fall out of the level",
              mode() == Grimoire::MOVE_FLYING && !collisionOn() && velocity(2) == 0, num(mode()));
        check("SHUTSTALL: Fly is not active", !Dunste::IsActive());
        Tot::ResetShutdown();
        g_responsive.store(true);
        Dunste::SetNoclip(false);
        check("SHUTSTALL ⭐: after a restart, Fly ON gives the collision back", Dunste::SetEnabled(true) == 1
              && waitFor([&] { return collisionOn(); }, 40 * tick));
        check("SHUTSTALL ⭐: ...and OFF lands the pawn", Dunste::SetEnabled(false) == 0 && mode() == 1 && collisionOn(), num(mode()));
        Dunste::SetNoclip(true);
    }

    {   blk("SHUTINIT - a scan is moving the offsets: nothing is written, and Fly ends all the same");
        check("setup: Fly on", Dunste::SetEnabled(true) == 1);
        check("setup: collision off", waitFor([&] { return !collisionOn(); }, 40 * tick));
        g_initInProgress.store(true);
        Tot::RequestShutdown();
        const size_t n = invokeCount();
        Dunste::Shutdown();
        g_initInProgress.store(false);
        check("SHUTINIT ⭐: no mode write, no call", mode() == Grimoire::MOVE_FLYING && invokeCount() == n, num(mode()));
        check("SHUTINIT ⭐: Fly is not active", !Dunste::IsActive());
        Tot::ResetShutdown();
        check("SHUTINIT: the next ON and OFF put the pawn back", Dunste::SetEnabled(true) == 1 && Dunste::SetEnabled(false) == 0
              && mode() == 1 && collisionOn(), num(mode()));
    }

    {   blk("SHUTOWED - an earlier OFF still owes the pawn its collision when the shutdown comes");
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("setup: collision off", waitFor([&] { return !collisionOn(); }, 40 * tick));
        g_responsive.store(false);
        check("setup: the disable defers its restore", Dunste::SetEnabled(false) == 0 && !collisionOn());
        cmc[0x30] = 3;
        Tot::RequestShutdown();              // up first, so the waiting restore ends instead of landing by itself
        Sleep(static_cast<DWORD>(3 * pendingTick));
        g_responsive.store(true);
        Dunste::Shutdown();
        check("SHUTOWED ⭐: the shutdown gives it back, and leaves the game's own mode", collisionOn() && mode() == 3, num(mode()));
        Tot::ResetShutdown();
        cmc[0x30] = 1;

        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("setup: collision off", waitFor([&] { return !collisionOn(); }, 40 * tick));
        g_responsive.store(false);
        check("setup: the disable defers its restore", Dunste::SetEnabled(false) == 0 && !collisionOn());
        Tot::RequestShutdown();
        Dunste::Shutdown();                  // at once: the waiting restore has not seen the flag
        Tot::ResetShutdown();
        g_responsive.store(true);
        const size_t n = invokeCount();
        Sleep(static_cast<DWORD>(4 * pendingTick));
        check("SHUTOWED ⭐: the waiting restore is joined, not left running past the shutdown", invokeCount() == n && !collisionOn());
        check("SHUTOWED: the next OFF gives the collision back", Dunste::SetEnabled(false) == 0 && collisionOn());
    }

    // A queued restore stays queued when only the pipe server stops: it runs later, under a record that still says off.
    {   blk("STALEREC - a record kept from a cut restore does not stop Noclip from taking the collision again");
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("setup: collision off", waitFor([&] { return !collisionOn(); }, 40 * tick));
        g_invokeRc.store(-5);                // queued: the wait was cut
        Tot::RequestShutdown();
        Dunste::Shutdown();
        check("setup: left hovering, the restore queued", mode() == Grimoire::MOVE_FLYING && !collisionOn());
        g_invokeRc.store(0);
        Tot::ResetShutdown();
        pawn[0x40] = static_cast<uint8_t>(pawn[0x40] | kCollisionBit);   // the queued restore ran
        check("setup: Fly on again, still Noclip", Dunste::SetEnabled(true) == 1);
        check("STALEREC ⭐: the pawn passes through walls again", waitFor([&] { return !collisionOn(); }, 40 * tick));
        const size_t n = invokeCount();
        Sleep(static_cast<DWORD>(20 * tick));
        check("STALEREC: ...asked for once", invokeCount() == n, num(static_cast<long long>(invokeCount() - n)));
        check("STALEREC: OFF puts it back", Dunste::SetEnabled(false) == 0 && collisionOn() && mode() == 1);
    }

    {   blk("HOVEROFF - a pawn a shutdown left hovering is landed by the next OFF alone, on the mode it had");
        cmc[0x30] = 3;                       // MOVE_Falling: a base of its own, not the walking one a new ON assumes
        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("setup: collision off", waitFor([&] { return !collisionOn(); }, 40 * tick));
        g_responsive.store(false);
        Tot::RequestShutdown();
        Dunste::Shutdown();
        check("setup: left hovering", mode() == Grimoire::MOVE_FLYING && !collisionOn() && !Dunste::IsActive());
        Tot::ResetShutdown();
        g_responsive.store(true);
        int32_t rc = Dunste::SetEnabled(false);
        check("HOVEROFF ⭐: OFF lands it and gives the collision back", rc == 0 && mode() == 3 && collisionOn(), num(mode()));

        check("setup: Fly on with Noclip", Dunste::SetEnabled(true) == 1);
        check("setup: collision off", waitFor([&] { return !collisionOn(); }, 40 * tick));
        g_responsive.store(false);
        Tot::RequestShutdown();
        Dunste::Shutdown();
        g_responsive.store(true);
        Dunste::Shutdown();
        check("HOVEROFF ⭐: a second shutdown that finds the game thread back lands it itself", mode() == 3 && collisionOn(), num(mode()));
        Tot::ResetShutdown();

        Dunste::SetNoclip(false);
        check("setup: Fly on, Noclip off", Dunste::SetEnabled(true) == 1);
        g_initInProgress.store(true);
        Tot::RequestShutdown();
        Dunste::Shutdown();
        g_initInProgress.store(false);
        Tot::ResetShutdown();
        check("setup: left flying by a shutdown under a scan", mode() == Grimoire::MOVE_FLYING);
        check("HOVEROFF ⭐: OFF lands that one too", Dunste::SetEnabled(false) == 0 && mode() == 3, num(mode()));

        check("setup: Fly on", Dunste::SetEnabled(true) == 1);
        g_initInProgress.store(true);
        Tot::RequestShutdown();
        Dunste::Shutdown();
        g_initInProgress.store(false);
        Tot::ResetShutdown();
        check("HOVEROFF ⭐: ON and OFF over it land it on the mode it had, not on walking",
              Dunste::SetEnabled(true) == 1 && Dunste::SetEnabled(false) == 0 && mode() == 3, num(mode()));

        check("setup: Fly on", Dunste::SetEnabled(true) == 1);
        g_initInProgress.store(true);
        Tot::RequestShutdown();
        Dunste::Shutdown();
        g_initInProgress.store(false);
        Tot::ResetShutdown();
        cmc[0x30] = 1;                       // the game put it down meanwhile
        check("HOVEROFF ⭐: one that no longer flies is the game's: OFF writes no mode", Dunste::SetEnabled(false) == 0 && mode() == 1,
              num(mode()));
        Dunste::SetNoclip(true);
    }

    // What a hand-off leaves when the collision could not come back: the later copy finds the pawn hovering, and has no
    // record of it.
    {   blk("TAKEOVER - after a take-over, a pawn found flying with no collision is the earlier copy's: it gets both back");
        auto leftover = [&] {
            cmc[0x30] = Grimoire::MOVE_FLYING;
            pawn[0x40] = static_cast<uint8_t>(pawn[0x40] & ~kCollisionBit);
        };
        Dunste::SetNoclip(false);
        leftover();
        Dunste::ExpectLeftover();
        check("TAKEOVER ⭐: OFF alone lands it", Dunste::SetEnabled(false) == 0 && mode() == 1 && collisionOn(), num(mode()));
        leftover();
        Dunste::ExpectLeftover();
        check("setup: Fly on, Noclip off", Dunste::SetEnabled(true) == 1);
        check("TAKEOVER ⭐: ON with Noclip off gives the collision back", waitFor([&] { return collisionOn(); }, 40 * tick));
        check("TAKEOVER: ...and OFF lands it", Dunste::SetEnabled(false) == 0 && mode() == 1 && collisionOn(), num(mode()));

        // Without a take-over it is the game's own: a ghost cheat, a spectator pawn. The one above was taken once.
        leftover();
        size_t n = invokeCount();
        check("TAKEOVER control: Fly on over it", Dunste::SetEnabled(true) == 1);
        Sleep(static_cast<DWORD>(20 * tick));
        check("TAKEOVER control ⭐: ...leaves its collision as the game had it", !collisionOn() && invokeCount() == n);
        check("TAKEOVER control: off", Dunste::SetEnabled(false) == 0 && !collisionOn());
        cmc[0x30] = Grimoire::MOVE_FLYING;   // flying with its collision: a bird
        pawn[0x40] = 0xFF;
        Dunste::ExpectLeftover();
        check("TAKEOVER control ⭐: a pawn that flies and collides is left flying", Dunste::SetEnabled(false) == 0
              && mode() == Grimoire::MOVE_FLYING, num(mode()));
        pawn[0x40] = static_cast<uint8_t>(pawn[0x40] & ~kCollisionBit);
        cmc[0x30] = 1;                       // walking, and without collision by the game's own doing
        Dunste::ExpectLeftover();
        check("TAKEOVER control: Fly on over a walking one, twice", Dunste::SetEnabled(true) == 1 && Dunste::SetEnabled(true) == 1);
        Sleep(static_cast<DWORD>(20 * tick));
        check("TAKEOVER control ⭐: ...leaves its collision as the game had it", Dunste::SetEnabled(false) == 0 && !collisionOn()
              && invokeCount() == n && mode() == 1, num(mode()));
        pawn[0x40] = 0xFF;
        Dunste::SetNoclip(true);
    }

    // [FINDINSTANCE-INTERNAL-SUBSTRING-FALLBACKS]
    {   blk("CHAIN - which pawn flies: through a debug camera, by the object array when the chain is broken");
        static uint8_t cBase[0x100] = {}, cHero[0x100] = {}, cLocal[0x100] = {}, cDcc[0x100] = {}, cFree[0x100] = {}, cPanel[0x100] = {};
        static uint8_t qPlayer[0x100] = {}, qPawn[0x100] = {}, qAck[0x100] = {}, qOrig[0x100] = {}, qOwning[0x100] = {}, qPanelPawn[0x100] = {};
        prop(qPlayer, 1, 23, 0x40, 8, qPawn);
        prop(qPawn, 1, 9, 0x30, 8, qAck);
        prop(qAck, 1, 31, 0x38, 8, nullptr);        cls(cBase, 8, qPlayer, 0x48);        // PlayerController
        cls(cHero, 25, nullptr, 0x48);              putP(cHero, DynOff::USTRUCT_SUPER, A(cBase));
        cls(cLocal, 24, nullptr, 0x38);             // LocalPlayer
        prop(qOrig, 1, 27, 0x48, 8, nullptr);       cls(cDcc, 26, qOrig, 0x50);
        putP(cDcc, DynOff::USTRUCT_SUPER, A(cBase));
        cls(cFree, 28, nullptr, 0x50);              putP(cFree, DynOff::USTRUCT_SUPER, A(cDcc));
        prop(qOwning, 1, 30, 0x40, 8, qPanelPawn);  // a widget merely named after the controller
        prop(qPanelPawn, 1, 9, 0x30, 8, nullptr);   cls(cPanel, 29, qOwning, 0x48);

        static uint8_t player[0x60] = {}, hero[0x60] = {}, bot[0x60] = {}, panel[0x60] = {}, freeCam[0x60] = {};
        static uint8_t otherPawn[0x60] = {}, otherCmc[0x60] = {};
        putP(player, Grimoire::OFF_UOBJECT_CLASS, A(cLocal));
        putP(hero, Grimoire::OFF_UOBJECT_CLASS, A(cHero));
        putP(bot, Grimoire::OFF_UOBJECT_CLASS, A(cHero));
        putP(panel, Grimoire::OFF_UOBJECT_CLASS, A(cPanel));
        putP(freeCam, Grimoire::OFF_UOBJECT_CLASS, A(cFree));
        putP(otherPawn, Grimoire::OFF_UOBJECT_CLASS, A(cPawn));
        putP(otherCmc, Grimoire::OFF_UOBJECT_CLASS, A(cCmc));
        putP(otherPawn, 0x30, A(otherCmc));         otherPawn[0x40] = 0xFF;
        putP(hero, 0x40, A(player));                putP(hero, 0x30, A(pawn));
        putP(bot, 0x30, A(otherPawn));              // no Player: not the local one
        putP(panel, 0x40, A(player));               putP(panel, 0x30, A(otherPawn));
        putP(freeCam, 0x48, A(hero));               // the debug camera has no pawn of its own
        auto otherMode = [&] { return otherCmc[0x30]; };
        auto flies = [&](const char* what) {
            cmc[0x30] = 1; otherCmc[0x30] = 1;
            const int32_t on = Dunste::SetEnabled(true);
            check(what, on == 1 && mode() == Grimoire::MOVE_FLYING && otherMode() == 1, num(on));
            check("CHAIN: ...and OFF lands it", Dunste::SetEnabled(false) == 0 && mode() == 1 && otherMode() == 1, num(mode()));
        };
        Dunste::SetNoclip(false);

        // The object array: a widget and another controller before the local player's.
        static uint8_t items[Grimoire::OBJECTS_PER_CHUNK * 24] = {}, header[0x40] = {};
        static uintptr_t table[1] = {};
        uint8_t* pool[] = { panel, bot, hero, pawn, otherPawn };
        for (int32_t i = 0; i < 5; ++i) {
            const uintptr_t at = A(pool[i]);
            memcpy(items + i * 24, &at, sizeof at);
            memcpy(items + i * 24 + 12, &i, sizeof i);
            put32(pool[i], Grimoire::OFF_UOBJECT_INDEX, i);
        }
        table[0] = A(items);
        putP(header, 0x10, A(table));
        put32(header, 0x20, 5); put32(header, 0x24, 5); put32(header, 0x28, 1); put32(header, 0x2C, 1);
        Aura::InitWithExtendedLayout(A(header), 24);

        putP(world, 0x30, 0);
        flies("CHAIN ⭐: with no game instance, the local player's controller by derivation and by its Player");
        cmc[0x30] = 1;
        check("CHAIN setup: Fly on over the scanned pawn", Dunste::SetEnabled(true) == 1 && mode() == Grimoire::MOVE_FLYING);
        cmc[0x30] = 1;                       // the game puts it down
        check("CHAIN ⭐: the worker holds the pawn the scan found", waitFor([&] { return mode() == Grimoire::MOVE_FLYING; }, 40 * tick),
              num(mode()));
        Dunste::FlyStatus st;
        check("CHAIN: ...and the status reads it", Dunste::GetStatus(st) == Dunste::FR_OK && st.active && st.cmcAddr == A(cmc));
        auto holds = [&] { cmc[0x30] = 1; Sleep(static_cast<DWORD>(20 * tick)); return mode() == Grimoire::MOVE_FLYING; };
        const uintptr_t heroAt = A(hero), gone = 0, twin = A(bot);
        putP(bot, 0x40, A(player)); putP(bot, 0x30, A(pawn));   // a walk would find this one now
        memcpy(items + 2 * 24, &gone, sizeof gone);
        check("CHAIN ⭐: once its controller is gone, a tick does not walk the object array for another", !holds());
        memcpy(items + 2 * 24, &twin, sizeof twin);
        check("CHAIN: ...nor takes what now has its place", !holds());
        memcpy(items + 2 * 24, &heroAt, sizeof heroAt);
        put32(hero, Grimoire::OFF_UOBJECT_FLAGS, 0x40000000);   // RF_Garbage
        check("CHAIN ⭐: ...nor follows a destroyed one", !holds());
        put32(hero, Grimoire::OFF_UOBJECT_FLAGS, 0);
        putP(hero, Grimoire::OFF_UOBJECT_CLASS, A(cPanel));
        check("CHAIN: ...nor an object of another class made at its address", !holds());
        putP(hero, Grimoire::OFF_UOBJECT_CLASS, A(cHero));
        check("CHAIN control: the same one is followed again", holds());
        putP(bot, 0x40, 0); putP(bot, 0x30, A(otherPawn));
        putP(world, 0x30, A(gi));
        cmc[0x30] = 1;
        check("CHAIN: ...and holds the pawn again once the chain is whole",
              waitFor([&] { return mode() == Grimoire::MOVE_FLYING; }, 40 * tick), num(mode()));
        check("CHAIN: off", Dunste::SetEnabled(false) == 0 && mode() == 1, num(mode()));
        put32(gi, 0x38, 0);
        flies("CHAIN: with no local player in the array, the same");
        put32(gi, 0x38, 1);
        putP(lp, 0x30, 0);
        flies("CHAIN: with a local player that has no controller, the same");

        putP(lp, 0x30, A(freeCam));
        flies("CHAIN ⭐: a debug camera, of a class named without the word, is passed through to the player's controller");
        putP(freeCam, 0x48, 0);
        check("CHAIN: one with nothing behind it has no pawn", Dunste::SetEnabled(true) == Dunste::FR_ERR_NO_PAWN && !Dunste::IsActive());
        putP(freeCam, 0x48, A(hero));
        putP(hero, 0x30, 0); putP(hero, 0x38, A(pawn));
        flies("CHAIN: AcknowledgedPawn when Pawn is empty");
        putP(lp, 0x30, A(pc));
        putP(world, 0x30, 0);
        cmc[0x30] = Grimoire::MOVE_FLYING;
        pawn[0x40] = static_cast<uint8_t>(pawn[0x40] & ~kCollisionBit);
        Dunste::ExpectLeftover();
        check("CHAIN: a pawn an earlier copy left hovering is looked for there too",
              Dunste::SetEnabled(false) == 0 && mode() == 1 && collisionOn(), num(mode()));
        putP(world, 0x30, A(gi));
        Dunste::SetNoclip(true);
    }

    Dunste::StopWorker();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
