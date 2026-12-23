// dunste_fly_test.cpp
// UE5CEDumper — Fly / Noclip (Dunste.cpp) over a fake world, with a fake game-thread dispatcher.
//
// WHY A TEST EXECUTABLE OF ITS OWN
//   Dunste.cpp keeps file-local copies of the pawn chain (DerefWorld, ResolvePawn, ...) that Solitar.cpp keeps too, so
//   it cannot join dll_core_test's single translation unit. It is compiled here as its own unit and linked against
//   ue5_testcore, the same core files built as a library.
//
// WHAT IS FAKED
//   * The world: GWorld -> OwningGameInstance -> LocalPlayers[0] -> PlayerController -> Pawn -> CharacterMovement,
//     built from reflection data in this process, as dll_core_test's GODMODE builds it.
//   * The game thread: Stark::IsGameThreadResponsive answers what the test says, and UE5_CallProcessEventEx records
//     each call and returns the code the test chose. On 0 it does what SetActorEnableCollision does in a game: it
//     sets the pawn's bActorEnableCollision to the call's argument, so the plugin's own read sees the result.
//   * No keys: the test process owns no window, so Fly never samples the keyboard and every tick writes a hover.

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

namespace Sein {
void Info(const char*, const char*, ...) {}
void Error(const char*, const char*, ...) {}
void Warn(const char*, const char*, ...) {}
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
static uint8_t* g_collisionByte = nullptr;   // the pawn's bActorEnableCollision byte
static constexpr uint8_t kCollisionBit = 0x02;

extern "C" int32_t UE5_CallProcessEventEx(uintptr_t instance, uintptr_t ufunc, uintptr_t params, uint32_t size) {
    std::lock_guard<std::mutex> lk(g_invokesMu);
    Invoke rec{ instance, ufunc, {} };
    if (params && size) rec.params.assign(reinterpret_cast<const uint8_t*>(params),
                                          reinterpret_cast<const uint8_t*>(params) + size);
    g_invokes.push_back(rec);
    const int32_t rc = g_invokeRc.load();
    if (rc == 0 && g_collisionByte && !rec.params.empty())   // the game runs SetActorEnableCollision
        *g_collisionByte = static_cast<uint8_t>(rec.params[0] ? (*g_collisionByte | kCollisionBit)
                                                              : (*g_collisionByte & ~kCollisionBit));
    return rc;
}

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
    constexpr int kNames = 32;
    static uint8_t names[kNames][0x40] = {};
    const char* text[kNames] = { "", "ObjectProperty", "ArrayProperty", "BoolProperty", "ByteProperty", "StructProperty",
                             "OwningGameInstance", "LocalPlayers", "PlayerController", "Pawn", "CharacterMovement",
                             "MovementMode", "Velocity", "bActorEnableCollision", "FlyWorld", "FlyGameInstance",
                             "FlyLocalPlayer", "FlyPlayerController", "FlyPawn", "FlyMovement", "Function",
                             "SetActorEnableCollision", "bNewActorEnableCollision", "Player", "LocalPlayer", "HeroInput",
                             "DebugCameraController", "OriginalControllerRef", "FreeCam_C", "PlayerControllerPanel",
                             "OwningPlayer", "AcknowledgedPawn" };
    static uintptr_t chunk[kNames + 1] = {};
    for (int i = 1; i < kNames; ++i) {
        memcpy(names[i] + 0x10, text[i], strlen(text[i]) + 1);
        chunk[i] = reinterpret_cast<uintptr_t>(names[i]);
    }
    static uintptr_t chunks[2] = { reinterpret_cast<uintptr_t>(chunk), 0 };
    Serie::InitUE4(reinterpret_cast<uintptr_t>(chunks), 0x10);
    DynOff::bUseFProperty = true;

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
    prop(pPawn, 1, 9, 0x30, 8, nullptr);     cls(cPc, 17, pPawn, 0x38);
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
    g_collisionByte = &pawn[0x40];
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
        uint8_t* pool[] = { panel, bot, hero };
        for (int32_t i = 0; i < 3; ++i) {
            const uintptr_t at = A(pool[i]);
            memcpy(items + i * 24, &at, sizeof at);
            memcpy(items + i * 24 + 12, &i, sizeof i);
            put32(pool[i], Grimoire::OFF_UOBJECT_INDEX, i);
        }
        table[0] = A(items);
        putP(header, 0x10, A(table));
        put32(header, 0x20, 3); put32(header, 0x24, 3); put32(header, 0x28, 1); put32(header, 0x2C, 1);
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
