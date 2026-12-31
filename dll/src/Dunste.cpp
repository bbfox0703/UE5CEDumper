// ============================================================
// Dunste — ドゥンスト / Dünste (「蒸氣」 — vapors)
// Fly: no-gravity free 3D flight of the local pawn, keyboard-driven. Contract:
// Dunste.h.
//
// Force the CMC into MOVE_Flying via a raw enum-byte write held by a re-assert
// worker (write-on-drift, like Laufen), then drive the CMC Velocity FVector each
// ~60 Hz tick from the keyboard — the engine moves the WHOLE character with a
// proper transform refresh, so this is clean across games.
//
// VIEW-relative control: movement follows the camera (ControlRotation) yaw
// (read-only — the mouse owns the view). W flies where you look (ground plane),
// A/D strafe, Z/C move world-vertical.
//
// Two modes, IDENTICAL motion (velocity-drive); they differ only in collision:
//   • Collision (default): the CMC's flying sweep keeps world geometry — no
//     passing through walls. Pure raw Macht writes, no game thread (Path B).
//   • Noclip: additionally invoke AActor::SetActorEnableCollision(false) once (game
//     thread, Stark) so the sweep passes through walls; restored on off/disable.
//     (A per-tick teleport noclip jitters / desyncs the mesh / breaks input
//     across games — velocity + collision-off is clean.) FF7Rebirth zeroes
//     Velocity every frame → neither mode moves it (authoritative movement system).
//
// Offsets resolved by FName (DynOff), UE4/UE5-agnostic; pawn re-resolved every tick.
// ============================================================

#define LOG_CAT "FLY"
#include "Sein.h"
#include "Dunste.h"
#include "Grimoire.h"
#include "Macht.h"
#include "Aura.h"
#include "Tot.h"     // Tot::MarkBackgroundWorker — fly worker ignores per-command cancel
#include "Routine.h"   // Routine::RunTickGuarded — a throw out of a thread proc is std::terminate
#include "Ubel.h"
#include "Stark.h"      // IsGameThreadResponsive — gate the Noclip teleport invoke
#include "Solitar.h"    // GetActorBool: the pawn's collision as it reads, for the status [FLY-REPORTS-WISH]

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <exception>
#include <mutex>
#include <thread>
#include <tuple>    // std::ignore: a [[nodiscard]] result this file deliberately does not act on
#include <vector>

#include <windows.h>   // GetAsyncKeyState / GetForegroundWindow (foreground gate)
                       // (WIN32_LEAN_AND_MEAN / NOMINMAX come from the CMake defs)

// &GWorld — deref once for UWorld* (defined in Frieren.cpp; same as Laufen).
extern uintptr_t g_cachedGWorld;
// Game-thread ProcessEvent invoke (Stark). Only the Noclip path uses it — it must
// run on the game thread so UpdateComponentToWorld refreshes the render/physics
// transform (a raw RelativeLocation write does not → the pawn desyncs).
extern "C" int32_t UE5_CallProcessEventEx(uintptr_t instance, uintptr_t ufunc,
                                          uintptr_t params, uint32_t size);

namespace {

using namespace Dunste;  // FlyResult / Preset codes

// ---- desired state (guarded by s_mutex) ----
// Ticks to skip before re-attempting a REFUSED collision invoke. The worker ticks at
// ~60 Hz and a refusal is deterministic while the PE hook is down, so retrying every tick
// only re-walks the pawn's class chain to be refused again. ~1 s at 60 Hz.
constexpr int kCollRefusedBackoffTicks = 60;

struct FlyState {
    bool      active       = false;
    bool      noclip       = false;  // fly through walls: velocity-drive + the actor's
                                     //   collision disabled (vs collision kept)
    double    speed        = Grimoire::FLY_SPEED_DEFAULT;
    int32_t   preset       = PRESET_WASD;
    uint8_t   baseMode     = 1;      // captured MovementMode to restore (default MOVE_Walking)
    bool      baseCaptured = false;
    uintptr_t capturedPawn = 0;      // pawn the base mode was captured from (respawn re-capture)
    // The pawns WE took the collision from (noclip) and have not given it back to. More than one while the player
    // switches characters: the engine does not give a pawn its collision back when it is possessed.
    // [FLY-NOCLIP-SWITCH-2026-12-30]
    std::vector<Routine::OwnerId> ghosts;
    bool      landingOwed = false;   // a shutdown left capturedPawn hovering: the next OFF lands it on baseMode
    bool      collisionStale = false; // `ghosts` is from before this ON: a restore queued since may have undone it
    uint64_t  tick         = 0;      // worker tick counter (sampled diagnostics)
    int       driftCount   = 0;      // times we re-asserted MOVE_Flying (game fought us)
};
FlyState s_state;

// Forgets the ghosts that are gone: a destroyed pawn is owed nothing, and its address can be another object's.
// s_mutex held, as for the two below.
void DropGoneGhostsLocked() {
    std::erase_if(s_state.ghosts, [](const Routine::OwnerId& g) {
        return !Routine::StillExists(g);
    });
}

bool IsGhostLocked(uintptr_t pawn) {
    return std::any_of(s_state.ghosts.begin(), s_state.ghosts.end(),
                       [&](const Routine::OwnerId& g) { return g.addr == pawn; });
}

void RecordCollisionLocked(uintptr_t pawn, bool off) {
    std::erase_if(s_state.ghosts, [&](const Routine::OwnerId& g) { return g.addr == pawn; });
    if (off) s_state.ghosts.push_back(Routine::IdentifyOwner(pawn));
}

// The mode an OFF gives back for a pawn found in `live`. Not Flying, which this Fly or an earlier one wrote, and not
// None: only the game moves a pawn out of that, and it may have done so while Fly held the mode, or seen Flying and
// left it. [FLY-MODE-NONE-2026-12-30]
uint8_t ModeToGiveBack(uint8_t live) {
    return live == Grimoire::MOVE_FLYING || live == Grimoire::MOVE_NONE ? Grimoire::MOVE_WALKING : live;
}

// Serializes whole operations: reachable from the Fern pipe thread, the Mimic
// mailbox thread, AND the fly worker.
std::mutex s_mutex;

// Fly worker — separate control mutex so StopWorker()'s join() never runs while
// s_mutex is held (the worker locks s_mutex per tick → would deadlock).
Routine::SafeThread       s_worker;   // detaches at process exit, never terminates
std::mutex        s_workerMutex;
std::atomic<bool> s_workerStop{false};

// ---- key preset table: [preset][logical action] = Win32 virtual-key ----
enum Act { A_FWD, A_BACK, A_LEFT, A_RIGHT, A_YAW_L, A_YAW_R, A_UP, A_DOWN, A_COUNT };
const uint8_t kPresetKeys[PRESET_COUNT][A_COUNT] = {
    // FWD    BACK   LEFT   RIGHT  YAW_L  YAW_R  UP     DOWN
    { 'W',   'S',   'A',   'D',   'Q',   'E',   'Z',   'C'    },              // PRESET_WASD
    { VK_NUMPAD8, VK_NUMPAD2, VK_NUMPAD4, VK_NUMPAD6,
      VK_NUMPAD7, VK_NUMPAD9, VK_NUMPAD1, VK_NUMPAD3 },                       // PRESET_NUMPAD
    { VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT,
      VK_INSERT, VK_DELETE, VK_PRIOR, VK_NEXT },                             // PRESET_ARROWS (PgUp/PgDn)
};

// ---- low-level reads (public Macht APIs only) ----

uintptr_t DerefWorld() {
    if (!g_cachedGWorld) return 0;
    uintptr_t w = 0;
    if (!Macht::ReadSafe(g_cachedGWorld, w)) return 0;
    return w;
}

uintptr_t ReadPtrAt(uintptr_t obj, int32_t off) {
    if (!obj || off < 0) return 0;
    uintptr_t v = 0;
    Macht::ReadSafe(obj + static_cast<uintptr_t>(off), v);
    return v;
}

// Read/write a 3-component FVector/FRotator honoring the reflected struct width
// (12B = 3×float / 24B = 3×double under LWC).
bool ReadVec3At(uintptr_t addr, int32_t structSize, double out[3]) {
    int cw = (structSize >= 24) ? 8 : 4;
    for (int i = 0; i < 3; ++i) {
        if (cw == 8) {
            double d = 0;
            if (!Macht::ReadSafe(addr + static_cast<uintptr_t>(i * 8), d)) return false;
            out[i] = d;
        } else {
            float f = 0;
            if (!Macht::ReadSafe(addr + static_cast<uintptr_t>(i * 4), f)) return false;
            out[i] = static_cast<double>(f);
        }
    }
    return true;
}

[[nodiscard]] bool WriteVec3At(uintptr_t addr, int32_t structSize, const double v[3]) {
    int cw = (structSize >= 24) ? 8 : 4;
    for (int i = 0; i < 3; ++i) {
        if (cw == 8) {
            double d = v[i];
            if (!Macht::WriteBytes(addr + static_cast<uintptr_t>(i * 8), &d, 8)) return false;
        } else {
            float f = static_cast<float>(v[i]);
            if (!Macht::WriteBytes(addr + static_cast<uintptr_t>(i * 4), &f, 4)) return false;
        }
    }
    return true;
}

// ---- minimal game-thread UFunction invoke (Noclip teleport only) ----

// Case-insensitive name compare (UFunction / param names).
bool IEq(const std::string& a, const char* b) {
    size_t n = std::strlen(b);
    if (a.size() != n) return false;
    for (size_t i = 0; i < n; ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) return false;
    return true;
}

// Sane upper bound on a UFunction's ParmsSize — see Schlacht.cpp's note. A freed/
// reused UFunction during game teardown can read a garbage-huge parmsSize; sizing a
// std::vector by it then throws bad_alloc → from the worker thread, std::terminate
// (0xC0000409). Reject it here so InvokeSetCollision is a clean no-op instead.
constexpr int32_t kMaxSaneParmsSize = 0x4000;

// Find a UFunction by name, walking class → Super (engine setters live on base classes
// above the concrete pawn).
//
// The climb is Ubel::ResolveFunctionInChain, so there is one copy of it
// ([INVOKEINHERIT-2026-08-20]). It prefers an EXACT name match anywhere in the chain over a
// case-insensitive one, which differs from the first case-insensitive hit only when two
// functions in one chain have names differing purely in case. The parmsSize sanity gate
// stays here — it is this caller's, not the resolver's.
bool FindFuncByName(uintptr_t classAddr, const char* name, FunctionInfo& out) {
    FunctionInfo hit;
    if (!Ubel::ResolveFunctionInChain(
            classAddr, name,
            [](uintptr_t cls) { return Ubel::WalkFunctions(cls); },
            [](uintptr_t cls, uintptr_t& super) {
                return Macht::ReadSafe(cls + static_cast<uintptr_t>(DynOff::USTRUCT_SUPER), super);
            },
            hit))
        return false;

    // A freed/reused UFunction during teardown can read a garbage-huge parmsSize; sizing a
    // std::vector by it then throws bad_alloc → from the worker thread, std::terminate.
    if (hit.parmsSize > kMaxSaneParmsSize) return false;
    out = hit;
    return true;
}

// Invoke AActor::SetActorEnableCollision(enable) on the game thread (Stark). Noclip
// = disable the actor's collision so the CMC's flying sweep passes through walls,
// while the (unchanged) velocity-drive moves the WHOLE character with a proper
// transform refresh — unlike a per-tick teleport, which only moved the root and
// jittered / desynced the mesh across games.
//
// Returns what ACTUALLY happened, from the dispatcher's int32_t — never merely "the setter
// was found", which a caller reads as "collision changed": a refusal must not commit the
// record and log "invoked".
[[nodiscard]] CollisionApply InvokeSetCollision(uintptr_t pawn, bool enable) {
    // A null pawn is TRANSIENT — it re-resolves on the next tick — so it is Refused,
    // not Absent. Committing here would record a disable that never happened.
    if (!pawn) return CollisionApply::Refused;
    FunctionInfo fi;
    if (!FindFuncByName(Ubel::GetClass(pawn), "SetActorEnableCollision", fi)) {
        // The setter is cooked out (heavily-stripped Shipping builds, e.g. TQ2) →
        // noclip can't disable collision here. Flight still works; it just can't
        // pass through walls. Surface it so a "noclip 無效" report is explained.
        LOG_WARN("Fly: SetActorEnableCollision NOT FOUND on pawn class — Noclip can't "
                 "disable collision on this game (flight still works, walls still block)");
        return CollisionApply::Absent;
    }
    std::vector<uint8_t> buf((std::max<size_t>)(static_cast<size_t>(Ubel::ParamBufferSize(fi)), size_t{1}), 0);
    for (const auto& p : fi.params)
        if (IEq(p.name, "bNewActorEnableCollision") && p.offset >= 0 && p.offset < (int)buf.size())
            buf[p.offset] = enable ? 1 : 0;
    const int32_t rc = UE5_CallProcessEventEx(pawn, fi.address,
                                              reinterpret_cast<uintptr_t>(buf.data()),
                                              static_cast<uint32_t>(buf.size()));
    const CollisionApply outcome = CollisionApplyFromRc(rc);
    if (outcome == CollisionApply::Queued) {
        // [W3-DUNSTE-QUEUED] -5 is NOT a refusal: the game thread did not drain within the
        // timeout, but the request stays QUEUED and WILL run when it does. Reporting it as
        // "unchanged" would let a queued disable land after the record says collision is ON.
        LOG_WARN("Fly: SetActorEnableCollision(%d) QUEUED (rc=-5, the game thread is busy) -- "
                 "it will run when the thread drains; the record is committed so the next "
                 "toggle undoes it", enable ? 1 : 0);
        return outcome;
    }
    if (outcome == CollisionApply::Refused) {
        // The dispatcher REFUSED or failed — nothing reached the game. Reachable on the
        // worker thread: it is Tot::MarkBackgroundWorker'd, so with the PE hook down
        // Frieren returns -8 every time, while IsGameThreadResponsive() answers TRUE
        // because Unknown maps to responsive by documented contract (Stark.h).
        LOG_WARN("Fly: SetActorEnableCollision(%d) NOT applied — dispatcher rc=%d "
                 "(-8 off-game-thread refusal / -3 no usable PE offset / -7 shutdown); "
                 "collision unchanged, will retry", enable ? 1 : 0, rc);
        return outcome;
    }
    LOG_INFO("Fly: SetActorEnableCollision(%d) applied (rc=0)", enable ? 1 : 0);
    return CollisionApply::Applied;
}

// ---- resolution chain (local pawn → CMC → PC; same shape as Laufen) ----
// allowScan gates the expensive instance-scan fallback: a one-shot
// path passes true; the ~60 Hz worker passes false (the pointer walk is
// cheap and the fallback would be a per-tick full-pool scan).

// [FLY-SCANNED-PAWN-2026-12-23] The controller the last scan found. Where the pointer walk fails, the worker, the
// status and the OFF have only this to reach the pawn by: without it Fly holds nothing and its OFF leaves the pawn
// flying. s_mutex held.
struct ScannedPc { uintptr_t addr = 0, cls = 0; int32_t index = -1; };
ScannedPc s_scannedPc;

// Still the object the scan found: in its slot, of its class, not destroyed.
uintptr_t RememberedPc() {
    const ScannedPc& s = s_scannedPc;
    if (!s.addr || Aura::GetByIndex(s.index) != s.addr || Ubel::GetClass(s.addr) != s.cls
        || Ubel::IsDestroyedPick(s.addr, s.index)) return 0;
    return s.addr;
}

uintptr_t ResolveLocalPC(uintptr_t world, bool allowScan) {
    do {
        if (!world) break;
        uintptr_t worldClass = Ubel::GetClass(world);
        int32_t giOff = Ubel::FindFieldOffset(worldClass, "OwningGameInstance",
                                              "GameInstance", nullptr, "ObjectProperty");
        uintptr_t gi = ReadPtrAt(world, giOff);
        if (!gi) break;
        uintptr_t giClass = Ubel::GetClass(gi);
        int32_t lpOff = Ubel::FindFieldOffset(giClass, "LocalPlayers", "LocalPlayers",
                                              nullptr, "ArrayProperty");
        if (lpOff < 0) break;
        Macht::TArrayView arr;
        if (!Macht::ReadTArray(gi + static_cast<uintptr_t>(lpOff), arr) || arr.Count <= 0)
            break;
        uintptr_t lp = Macht::ReadTArrayElement(arr, 0);
        if (!lp) break;
        uintptr_t lpClass = Ubel::GetClass(lp);
        int32_t pcOff = Ubel::FindFieldOffset(lpClass, "PlayerController",
                                              "PlayerController", nullptr, "ObjectProperty");
        uintptr_t pc = ReadPtrAt(lp, pcOff);
        if (pc) return pc;
    } while (false);

    if (!allowScan) return RememberedPc();
    // [FINDINSTANCE-INTERNAL-SUBSTRING-FALLBACKS] By derivation, the local player's controller first.
    const uintptr_t pc = Aura::ScanForLocalPlayerController().pc;
    s_scannedPc = pc ? ScannedPc{ pc, Ubel::GetClass(pc), Ubel::GetIndex(pc) } : ScannedPc{};
    return pc;
}

uintptr_t HopThroughDebugCamera(uintptr_t pc) {
    if (!pc) return pc;
    uintptr_t cls = Ubel::GetClass(pc);
    // [FINDINSTANCE-INTERNAL-SUBSTRING-FALLBACKS] Derivation: a game's debug camera may be named without the word.
    if (!Aura::ClassDerivesFromAny(cls, {Grimoire::AURA_DEBUGCAM_CLASS})) return pc;
    int32_t origOff = Ubel::FindFieldOffset(cls, "OriginalControllerRef",
                                            "OriginalController", nullptr, "ObjectProperty");
    uintptr_t orig = ReadPtrAt(pc, origOff);
    return orig ? orig : pc;
}

uintptr_t ResolvePawn(uintptr_t pc) {
    uintptr_t cls = Ubel::GetClass(pc);
    uintptr_t pawn = ReadPtrAt(pc, Ubel::FindFieldOffset(cls, "Pawn"));
    if (pawn) return pawn;
    return ReadPtrAt(pc, Ubel::FindFieldOffset(cls, "AcknowledgedPawn"));
}

// Resolved local pawn + CharacterMovement + the field locations the fly tick reads/writes. Re-resolved every tick (no
// cached pointers).
struct Ctx {
    uintptr_t world = 0, pc = 0, pawn = 0, cmc = 0, cmcClass = 0;
    int32_t   modeOff = -1;                 // CMC.MovementMode (1 byte)
    uintptr_t velAddr  = 0; int32_t velSize = 12;   // CMC.Velocity FVector
    uintptr_t ctrlRotAddr = 0; int32_t ctrlRotSize = 12; // Controller.ControlRotation (camera-yaw basis)
};

int32_t ResolveCtx(Ctx& c, bool allowScan) {
    c = Ctx{};
    c.world = DerefWorld();
    if (!c.world) return FR_ERR_NOT_INIT;
    c.pc = ResolveLocalPC(c.world, allowScan);
    if (!c.pc) return FR_ERR_NO_PAWN;
    c.pc = HopThroughDebugCamera(c.pc);
    c.pawn = ResolvePawn(c.pc);
    if (!c.pawn) return FR_ERR_NO_PAWN;
    uintptr_t pawnClass = Ubel::GetClass(c.pawn);
    if (!pawnClass) return FR_ERR_REFLECT;
    int32_t cmOff = Ubel::FindFieldOffset(pawnClass, "CharacterMovement",
                                          "CharacterMovement", nullptr, "ObjectProperty");
    c.cmc = ReadPtrAt(c.pawn, cmOff);
    if (!c.cmc) return FR_ERR_NO_CMC;
    c.cmcClass = Ubel::GetClass(c.cmc);
    if (!c.cmcClass) return FR_ERR_REFLECT;

    // MovementMode: TEnumAsByte<EMovementMode> (FByteProperty). Match by name
    // (any type) — the enum byte lives at the property offset.
    c.modeOff = Ubel::FindFieldOffset(c.cmcClass, "MovementMode",
                                      "MovementMode", "Custom", nullptr);
    // Velocity FVector on UMovementComponent (base of the CMC).
    FieldInfo fi{};
    if (Ubel::FindField(c.cmcClass, "Velocity", "Velocity", nullptr, "StructProperty", fi)
        && fi.Offset >= 0) {
        c.velAddr = c.cmc + static_cast<uintptr_t>(fi.Offset);
        c.velSize = fi.Size;
    }
    // ControlRotation FRotator on the Controller — the camera aim; its yaw is the
    // basis for view-relative movement (we only READ it; the mouse owns the view).
    FieldInfo cr{};
    if (Ubel::FindField(Ubel::GetClass(c.pc), "ControlRotation", nullptr, nullptr, nullptr, cr)
        && cr.Offset >= 0) {
        c.ctrlRotAddr = c.pc + static_cast<uintptr_t>(cr.Offset);
        c.ctrlRotSize = cr.Size;
    }
    if (c.modeOff < 0 || !c.velAddr) return FR_ERR_REFLECT;
    return FR_OK;
}

// True when the GAME window (any top-level window owned by this process) is
// foreground — so fly keys never fire while the user is tabbed to the dumper UI
// or another app.
bool GameIsForeground() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

bool KeyDown(uint8_t vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

// Horizontal forward + right basis from the CAMERA yaw (degrees). View-relative:
// W flies where the camera looks (on the ground plane), Z/C are world vertical.
// UE convention: forward = (cosY, sinY, 0); right = (-sinY, cosY, 0).
void CameraBasis(double yawDeg, double fwd[3], double right[3]) {
    constexpr double kDeg2Rad = 3.14159265358979323846 / 180.0;
    double yaw = yawDeg * kDeg2Rad;
    double cy = std::cos(yaw), sy = std::sin(yaw);
    fwd[0]   = cy;  fwd[1]   = sy;  fwd[2]   = 0.0;
    right[0] = -sy; right[1] = cy;  right[2] = 0.0;
}

// ---- one fly tick (caller holds s_mutex; c already resolved MR_OK) ----
// When the actor's collision must change (noclip on/off, or a new pawn after
// respawn), sets outCollPawn + outCollEnable; the worker invokes
// SetActorEnableCollision OUTSIDE the lock (game thread).
void FlyTickLocked(const Ctx& c, uintptr_t& outCollPawn, int& outCollEnable) {
    outCollPawn = 0;
    ++s_state.tick;
    // Read the game's LIVE mode + velocity at the top of the tick — i.e. the state
    // the game left after processing our PREVIOUS write. If velNow stays ~0 while
    // we keep writing a big velocity, the game is overwriting us (FF7R class — its
    // movement is authoritative, so neither mode moves it).
    uint8_t liveMode = 0;
    bool haveMode = (c.modeOff >= 0) &&
                    Macht::ReadSafe(c.cmc + static_cast<uintptr_t>(c.modeOff), liveMode);
    double velNow[3] = {0, 0, 0};
    if (c.velAddr) ReadVec3At(c.velAddr, c.velSize, velNow);
    // Re-capture base MovementMode on pawn change (respawn).
    if (c.pawn != s_state.capturedPawn) {
        if (haveMode)
            s_state.baseMode = ModeToGiveBack(liveMode);
        s_state.baseCaptured = haveMode;
        s_state.capturedPawn = c.pawn;
    }
    // Hold MOVE_Flying against the game re-asserting its own mode (write-on-drift).
    // What it asserts is what it wants when Fly is over, a cutscene that ended in flight included.
    if (haveMode && liveMode != Grimoire::MOVE_FLYING) {
        if (liveMode != Grimoire::MOVE_NONE) s_state.baseMode = liveMode;
        uint8_t fly = Grimoire::MOVE_FLYING;
        if (Macht::WriteBytes(c.cmc + static_cast<uintptr_t>(c.modeOff), &fly, 1))
            ++s_state.driftCount;
    }

    // View-relative basis from the camera (ControlRotation) yaw. The mouse owns
    // the view; we only READ it. Falls back to world axes if unresolved.
    double cr[3] = {0, 0, 0};
    double camYaw = (c.ctrlRotAddr && ReadVec3At(c.ctrlRotAddr, c.ctrlRotSize, cr)) ? cr[1] : 0.0;
    double fwd[3], right[3];
    CameraBasis(camYaw, fwd, right);

    // Sample keys only while the game is foreground; otherwise hover (no move).
    uint32_t keymask = 0;
    double move[3] = {0, 0, 0};
    if (GameIsForeground()) {
        const uint8_t* k = kPresetKeys[s_state.preset];
        auto held = [&](int a) {
            bool d = KeyDown(k[a]);
            if (d) keymask |= (1u << a);
            return d;
        };
        auto add = [&](const double v[3], double s) {
            move[0] += v[0] * s; move[1] += v[1] * s; move[2] += v[2] * s;
        };
        if (held(A_FWD))   add(fwd, 1.0);
        if (held(A_BACK))  add(fwd, -1.0);
        if (held(A_RIGHT)) add(right, 1.0);
        if (held(A_LEFT))  add(right, -1.0);
        if (held(A_UP))    move[2] += 1.0;   // world up
        if (held(A_DOWN))  move[2] -= 1.0;
        // Turn is the mouse (view-relative) — the yaw keys are intentionally unused.
    }

    // Normalize the combined direction so diagonals aren't faster.
    double len = std::sqrt(move[0]*move[0] + move[1]*move[1] + move[2]*move[2]);
    double dir[3] = {0, 0, 0};
    if (len > 1e-6) { dir[0] = move[0]/len; dir[1] = move[1]/len; dir[2] = move[2]/len; }

    // Motion is IDENTICAL in both modes: drive the CMC Velocity (the engine moves
    // the WHOLE character with a proper transform refresh — the reason velocity mode
    // is clean everywhere). No keys → zero velocity (hover, no gravity). Noclip only
    // additionally turns OFF the actor's collision (below) so the flying sweep passes
    // through walls.
    double vel[3] = { dir[0]*s_state.speed, dir[1]*s_state.speed, dir[2]*s_state.speed };
    // Not acted on: the next tick writes the velocity again, and a log line per failed tick would flood. A game that
    // never takes the write shows as a pawn that does not move.
    std::ignore = WriteVec3At(c.velAddr, c.velSize, vel);

    // Collision should be OFF on this pawn iff noclip is on, and ON everywhere else. Emit one invoke request a tick:
    // the disable for a pawn that has it (a fresh one after a respawn, a character switched to) or once when the
    // record is from before this ON; otherwise the restore for a ghost that should be none.
    DropGoneGhostsLocked();
    const bool wantOff = s_state.noclip;
    if (wantOff && (!IsGhostLocked(c.pawn) || s_state.collisionStale)) {
        outCollPawn   = c.pawn;
        outCollEnable = 0;
    } else {
        for (const auto& g : s_state.ghosts)
            if (!wantOff || g.addr != c.pawn) { outCollPawn = g.addr; outCollEnable = 1; break; }
    }
    if (outCollPawn) {
        // The state is committed by the WORKER, from the invoke's actual result — not
        // here. Committing optimistically would make the record say "collision is off"
        // even when the invoke never ran, and the re-emit condition above reads that same
        // record, so nothing would retry. Leaving it unchanged means a skipped or
        // failed invoke simply re-emits on the next tick.
    }

    // Sampled diagnostics: first tick after enable, then ~every 2s.
    if (s_state.tick == 1 || s_state.tick % 120 == 0) {
        LOG_INFO("Fly tick %llu: noclip=%d collOff=%d mode=%d(want 5) keys=0x%03X camYaw=%.0f "
                 "drift=%d velGameLeft=(%.0f,%.0f,%.0f) velWeSet=(%.0f,%.0f,%.0f)",
                 (unsigned long long)s_state.tick, s_state.noclip ? 1 : 0,
                 s_state.ghosts.empty() ? 0 : 1, haveMode ? liveMode : -1, keymask, camYaw,
                 s_state.driftCount, velNow[0], velNow[1], velNow[2], vel[0], vel[1], vel[2]);
    }
}

// ---- fly worker ----
void WorkerLoop() {
    Tot::MarkBackgroundWorker();   // ignore per-command cancel; abort only on shutdown
    LOG_INFO("Fly: worker started (%d ms tick)", Grimoire::FLY_TICK_MS);
    bool warnedThrow = false;
    bool warnedCollDefer = false;   // rate-limit the "game thread not responding" line
    bool warnedCollRefused = false; // rate-limit the "dispatcher refused" line
    int  collRetrySkip = 0;         // ticks left to skip after a REFUSED invoke
    while (!s_workerStop.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(Grimoire::FLY_TICK_MS));
        if (s_workerStop.load()) break;
        // [RESCAN-DECOY-REINIT] As Routine::ReassertLoop: no tick while an init or an apply_rescan settles the object
        // array and the offsets.
        if (g_initInProgress.load(std::memory_order_acquire)) continue;
        // Safety net (see Schlacht): a tick reads live game state + dispatches a
        // game-thread invoke; during the game's own shutdown that churns/frees, so a
        // read or allocation can throw. An exception escaping the thread entry is
        // std::terminate (0xC0000409) — the feature-on-then-close-game crash.
        try {
            Ctx c;
            uintptr_t collPawn = 0;
            int collEnable = 0;
            {
                std::lock_guard<std::mutex> lk(s_mutex);
                if (!s_state.active) continue;             // disabled between ticks
                if (ResolveCtx(c, false) != FR_OK) continue;  // pawn/CMC gone (menu) — retry
                FlyTickLocked(c, collPawn, collEnable);
            }
            // The SetActorEnableCollision invoke (noclip on/off, or respawn re-apply)
            // runs OUTSIDE s_mutex (it blocks on the game thread) and only when the game
            // thread is live — else it would stall the worker for the full timeout on a
            // paused game.
            //
            // Commit the record from what ACTUALLY happened. A skipped invoke (paused /
            // backgrounded game thread) or a game with no SetActorEnableCollision leaves
            // the record alone, so the next tick re-emits — the retry an optimistic
            // commit would silently remove. The "not found" case can never succeed, so it is
            // logged once by InvokeSetCollision and then rate-limited here rather than
            // re-invoked ~60x/s.
            if (collPawn) {
                const bool wantOff = (collEnable == 0);
                if (!Stark::IsGameThreadResponsive()) {
                    if (!warnedCollDefer) {
                        warnedCollDefer = true;
                        LOG_WARN("Fly: collision %s deferred — game thread not responding; "
                                 "retrying every tick until it does",
                                 wantOff ? "disable" : "restore");
                    }
                } else if (collRetrySkip > 0) {
                    --collRetrySkip;                 // backing off from a refusal
                } else {
                    const CollisionApply r = InvokeSetCollision(collPawn, !wantOff);
                    if (!ShouldCommitCollision(r, /*restoring*/ !wantOff, Tot::ShutdownRequested())) {
                        // REFUSED — the dispatcher never ran it, so this is the same
                        // "must retry" class as the deferred branch above and the record
                        // must NOT move. Back off: while the PE hook is down the refusal
                        // is DETERMINISTIC, and re-walking the pawn's class chain every
                        // tick to be refused again buys nothing.
                        collRetrySkip = kCollRefusedBackoffTicks;
                        // A restore kept because a shutdown cut its wait was not refused: the worker is about to stop.
                        if (!warnedCollRefused && r != CollisionApply::Queued) {
                            warnedCollRefused = true;
                            LOG_WARN("Fly: collision %s REFUSED by the dispatcher — "
                                     "retrying every %d ticks (the record is left alone; "
                                     "the pawn is unchanged)",
                                     wantOff ? "disable" : "restore",
                                     kCollRefusedBackoffTicks);
                        }
                    } else {
                        // Applied, or Absent — and no amount of retrying fixes absent
                        // (InvokeSetCollision says so once). Commit in both so the tick
                        // stops re-emitting. That is deliberate.
                        // Or Queued: it WILL land, so the record must say so, or the next
                        // opposite toggle emits no undo. [W3-DUNSTE-QUEUED]
                        warnedCollDefer = false;
                        warnedCollRefused = false;
                        collRetrySkip = 0;
                        std::lock_guard<std::mutex> lk(s_mutex);
                        RecordCollisionLocked(collPawn, wantOff);
                        if (wantOff) s_state.collisionStale = false;
                    }
                }
            }
        } catch (const std::exception& e) {
            if (!warnedThrow) { warnedThrow = true; LOG_WARN("Fly: tick threw (%s) — skipping (game tearing down?)", e.what()); }
        } catch (...) {
            if (!warnedThrow) { warnedThrow = true; LOG_WARN("Fly: tick threw (unknown) — skipping (game tearing down?)"); }
        }
    }
    LOG_INFO("Fly: worker stopped");
}

// Worker start/stop split (same discipline as Laufen): the join in
// StopWorkerLocked runs with s_mutex RELEASED (WorkerLoop takes s_mutex every
// tick → joining under it deadlocks); s_workerMutex serializes start vs stop.
void StartWorkerLocked() {
    if (Tot::ShutdownRequested()) return;   // don't (re)spawn during the shutdown window
    if (s_worker.joinable()) return;
    s_workerStop.store(false);
    s_worker = std::thread(WorkerLoop);
}

void StopWorkerLocked() {
    if (!s_worker.joinable()) return;
    s_workerStop.store(true);
    s_worker.join();
}

// ---- deferred collision restore ----
//
// Disabling Fly while the game thread is paused cannot re-enable the pawn's collision,
// and on an idle-when-unfocused title that is the COMMON case, not an edge one: the
// click that turns Fly off is in OUR window, which is what backgrounds the game and
// stops ProcessEvent — so IsGameThreadResponsive is false at exactly the moment we need
// it. A ghosted pawn then falls through the world with nothing tracking it. Poll for the
// thread to come back and restore the moment it does, i.e. the instant the user clicks
// back into the game. Same shape as Schlacht::PendingRestoreLoop.
Routine::SafeThread       s_pendingWorker;   // detaches at process exit, never terminates
std::atomic<bool> s_pendingStop{false};
std::atomic<bool> s_pendingRunning{false};

// The next pawn owed its collision, 0 = none. s_mutex held.
uintptr_t OwedCollisionLocked() {
    DropGoneGhostsLocked();
    return s_state.ghosts.empty() ? 0 : s_state.ghosts.front().addr;
}

void PendingRestoreLoop() {
    Tot::MarkBackgroundWorker();   // shutdown-only cancel, like every re-assert worker
    LOG_INFO("Fly: waiting for the game thread to resume so the pawn's collision can be "
             "restored");
    int waited = 0;
    bool warnedThrow = false;
    bool done = false;
    while (!done) {
        std::this_thread::sleep_for(
            std::chrono::milliseconds(Grimoire::PENDING_RESTORE_TICK_MS));
        waited += Grimoire::PENDING_RESTORE_TICK_MS;
        if (s_pendingStop.load() || Tot::ShutdownRequested()) break;

        // Guarded for the same reason as Schlacht's twin: this can poll for 5 minutes
        // against a game the user simply closed (Tot::ShutdownRequested() is not set on
        // a plain exit), and a throw out of a thread entry is std::terminate.
        Routine::RunTickGuarded("Fly", warnedThrow, [&] {
            // Re-enabled, or someone else already restored: nothing left to do.
            uintptr_t pawn = 0;
            {
                std::lock_guard<std::mutex> lk(s_mutex);
                if (!s_state.active) pawn = OwedCollisionLocked();
            }
            if (!pawn) { done = true; return; }

            if (!Stark::IsGameThreadResponsive()) {
                if (waited >= Grimoire::PENDING_RESTORE_MAX_MS) {
                    LOG_WARN("Fly: gave up waiting for the game thread (%d s) — the pawn's "
                             "collision stays OFF until Fly is enabled and disabled again "
                             "with the game running",
                             Grimoire::PENDING_RESTORE_MAX_MS / 1000);
                    done = true;
                }
                return;
            }

            // As many as are owed, in this one round.
            bool refused = false;
            while (pawn && !refused) {
                refused = !ShouldCommitCollision(InvokeSetCollision(pawn, true), /*restoring*/ true, Tot::ShutdownRequested());
                if (refused) break;
                std::lock_guard<std::mutex> lk(s_mutex);
                RecordCollisionLocked(pawn, false);
                pawn = OwedCollisionLocked();
            }
            if (refused) {
                // The thread ANSWERS but the invoke was refused, so nothing was restored.
                // Clearing the record here would leave a ghosted pawn nothing tracks — keep
                // it and keep polling. Bounded by the same deadline the unresponsive branch
                // uses, or a thread that stays responsive while every invoke is refused
                // would poll forever.
                if (waited >= Grimoire::PENDING_RESTORE_MAX_MS) {
                    LOG_WARN("Fly: gave up after %d s — the game thread answers but every "
                             "collision restore is REFUSED; the pawn's collision stays OFF",
                             Grimoire::PENDING_RESTORE_MAX_MS / 1000);
                    done = true;
                }
                return;
            }
            LOG_INFO("Fly: game thread resumed after %d ms — pawn collision restored", waited);
            done = true;
        });
    }
    s_pendingRunning.store(false);
}

void StartPendingLocked() {   // s_workerMutex held
    if (s_pendingRunning.load()) return;                     // already waiting
    if (s_pendingWorker.joinable()) s_pendingWorker.join();  // reap a finished one
    if (Tot::ShutdownRequested()) return;                    // no spawn in the shutdown window
    s_pendingStop.store(false);
    s_pendingRunning.store(true);
    s_pendingWorker = std::thread(PendingRestoreLoop);
}

void StopPendingLocked() {    // s_workerMutex held; never called FROM the worker
    if (!s_pendingWorker.joinable()) return;
    s_pendingStop.store(true);
    s_pendingWorker.join();
}

// Set by a take-over: an earlier copy may have left the pawn hovering, with a record only it has. Good for one ON or OFF.
bool s_expectLeftover = false;   // guarded by s_mutex

// After a take-over, a pawn found flying with no collision and no record is what the earlier copy could not put back
// (Shutdown): owe it the landing and the collision here. Without one it is the game's own -- a ghost cheat, a spectator
// -- and is left alone. s_mutex held.
void AdoptLeftoverLocked(const Ctx& c) {
    if (!s_expectLeftover) return;
    s_expectLeftover = false;
    uint8_t mode = 0;
    if (!s_state.ghosts.empty() || c.modeOff < 0
        || !Macht::ReadSafe(c.cmc + static_cast<uintptr_t>(c.modeOff), mode) || mode != Grimoire::MOVE_FLYING
        || Solitar::GetActorBool(c.pawn, Ubel::GetClass(c.pawn), "bActorEnableCollision") != 0) return;
    LOG_INFO("Fly: the pawn was left hovering by the copy of the dumper this one took over from -- it is put back here");
    RecordCollisionLocked(c.pawn, true);
    s_state.landingOwed   = true;
    s_state.baseMode      = Grimoire::MOVE_WALKING;   // the earlier copy's captured mode is not known: walking, as for any pawn found flying
    s_state.baseCaptured  = true;
    s_state.capturedPawn  = c.pawn;
}

// Puts the pawn back on its captured MovementMode and stops it. False: the mode write failed, so the pawn may still be
// flying -- the feature reported off over a pawn nothing tracks, unless the caller says so. s_mutex held.
bool LandPawnLocked(bool restoreMode) {
    Ctx c;
    if (ResolveCtx(c, false) != FR_OK) return true;
    if (!s_state.active) {
        // Owed since a shutdown: another pawn, or one the game has put on another mode since, is the game's.
        uint8_t mode = 0;
        if (c.pawn != s_state.capturedPawn || c.modeOff < 0
            || !Macht::ReadSafe(c.cmc + static_cast<uintptr_t>(c.modeOff), mode) || mode != Grimoire::MOVE_FLYING)
            return true;
    }
    bool landed = true;
    if (restoreMode && c.modeOff >= 0 && s_state.baseCaptured) {
        const uintptr_t at = c.cmc + static_cast<uintptr_t>(c.modeOff);
        if (!Macht::WriteBytes(at, &s_state.baseMode, 1)) {
            landed = false;
            LOG_WARN("Fly: the MovementMode restore write FAILED at 0x%llX -- the worker is stopped but the pawn may "
                     "still be in MOVE_Flying", (unsigned long long)at);
        }
    }
    double zero[3] = {0, 0, 0};
    if (c.velAddr && !WriteVec3At(c.velAddr, c.velSize, zero))
        LOG_WARN("Fly: zeroing the velocity at disable FAILED at 0x%llX -- the pawn keeps its last "
                 "flight velocity until the engine changes it", (unsigned long long)c.velAddr);
    return landed;
}

// Gives the collision back to every pawn it was turned off on: a pawn re-resolved here can be a different
// (respawned) one, and the original would stay ghosted. True when nothing is owed any more; false keeps the record,
// and `why` names the cause. s_mutex free: the call waits on the game thread.
bool RestoreCollision(const char*& why) {
    for (;;) {
        uintptr_t pawn;
        { std::lock_guard<std::mutex> lk(s_mutex); pawn = OwedCollisionLocked(); }
        if (!pawn) return true;
        if (!Stark::IsGameThreadResponsive()) { why = "game thread unresponsive"; return false; }
        if (!ShouldCommitCollision(InvokeSetCollision(pawn, true), /*restoring*/ true, Tot::ShutdownRequested())) {
            why = "the dispatcher REFUSED the restore";
            return false;
        }
        std::lock_guard<std::mutex> lk(s_mutex);
        RecordCollisionLocked(pawn, false);
    }
}

// The hold is over. The collision record is not the hold's: it stays until the collision is back. s_mutex held.
void ForgetHoldLocked() {
    s_state.active = false;
    s_state.landingOwed = false;
    s_state.baseCaptured = false;
    s_state.capturedPawn = 0;
}

// The hold is over with the pawn still flying: what it takes to land it is kept for the next OFF. s_mutex held.
void OweLandingLocked() {
    s_state.landingOwed = s_state.active || s_state.landingOwed;
    s_state.active = false;
}

// SetEnabled(true) stops the deferred collision restore before it knows the enable will work. A refused enable never
// took the pawn over, so the restore is still owed: re-arm it, or a pawn a stalled disable left non-colliding stays
// that way with nothing polling for it. Spawning under s_mutex is safe: the loop sleeps a tick before it locks.
// [DBGCAM-ENABLE-BLOCKED-UNTICK-REENTERS-DISABLE]
int32_t RefusedEnable(int32_t rc) {   // s_workerMutex and s_mutex held
    if (!s_state.ghosts.empty()) StartPendingLocked();
    return rc;
}

} // namespace

namespace Dunste {

int32_t SetEnabled(bool enable) {
    // Hold s_workerMutex across the whole mutate + start/stop decision. Lock
    // order: s_workerMutex (outer) → s_mutex (inner).
    std::lock_guard<std::mutex> wlk(s_workerMutex);
    if (enable && Routine::RefusedByShutdown("Fly")) return FR_ERR_NOT_INIT;
    // Either direction supersedes a deferred collision restore: enable takes the pawn
    // over itself, and a fresh disable re-decides. Joined here so exactly one path ever
    // owns the collision record (Schlacht's shape).
    StopPendingLocked();
    if (enable) {
        int32_t rc;
        {
            std::lock_guard<std::mutex> lk(s_mutex);
            Ctx c;
            rc = ResolveCtx(c, true);   // one-shot: allow the scan fallback
            if (rc != FR_OK) return RefusedEnable(rc);
            AdoptLeftoverLocked(c);
            uint8_t liveMode = 0;
            if (c.modeOff >= 0 &&
                Macht::ReadSafe(c.cmc + static_cast<uintptr_t>(c.modeOff), liveMode)) {
                // Still flying from a hold a shutdown ended: the mode captured then is the pawn's own.
                const bool keepBase = s_state.landingOwed && s_state.baseCaptured && c.pawn == s_state.capturedPawn;
                if (liveMode != Grimoire::MOVE_FLYING || !keepBase) s_state.baseMode = ModeToGiveBack(liveMode);
                s_state.baseCaptured = true;
            }
            s_state.capturedPawn = c.pawn;
            s_state.active = true;
            s_state.tick = 0;
            s_state.driftCount = 0;
            uint8_t fly = Grimoire::MOVE_FLYING;
            // ⛔ THIS WRITE *IS* THE EFFECT. Everything above it -- active, baseCaptured,
            // capturedPawn -- is BOOKKEEPING; the pawn only flies because this byte changed.
            // Macht::WriteBytes returns false when VirtualProtect refuses (a freed or unmapped
            // page: a pawn destroyed between ResolveCtx and here) or the memcpy faults, and
            // dropping that would make SetEnabled return 1, log "Fly: ENABLED" and start the
            // worker over a pawn that never left its old MovementMode -- a claim made from the
            // ATTEMPT. The worker's drift correction checks the same byte's write the same way
            // (`if (Macht::WriteBytes(...)) ++s_state.driftCount;`).
            if (c.modeOff >= 0
                && !Macht::WriteBytes(c.cmc + static_cast<uintptr_t>(c.modeOff), &fly, 1)) {
                s_state.active       = false;
                s_state.baseCaptured = false;
                s_state.capturedPawn = 0;
                LOG_WARN("Fly: NOT enabled -- the MovementMode write failed at 0x%llX",
                         (unsigned long long)(c.cmc + static_cast<uintptr_t>(c.modeOff)));
                return RefusedEnable(FR_ERR_WRITE);   // before StartWorkerLocked(): no fly worker is armed
            }
            s_state.landingOwed = false;   // this Fly's OFF lands it
            s_state.collisionStale = !s_state.ghosts.empty();
            LOG_INFO("Fly: ENABLED (baseMode=%u, speed=%.0f, preset=%d)",
                     s_state.baseMode, s_state.speed, s_state.preset);
        }
        StartWorkerLocked();   // s_workerMutex held, s_mutex released
        return 1;
    }

    // Disable: restore the captured MovementMode + zero velocity, stop worker.
    // If we disabled the actor's collision (noclip), restore it — do the invoke
    // OUTSIDE s_mutex (game thread).
    //
    // Clear `active` FIRST, then join, THEN decide about collision. The worker's tick
    // early-outs on !active, so after the join nothing can re-disable collision behind
    // the restore below. The order decide → restore → join would let an in-flight tick
    // turn collision back off after we had just turned it on.
    bool modeRestoreFailed = false;
    {
        std::lock_guard<std::mutex> lk(s_mutex);
        Ctx c;
        if (s_expectLeftover && ResolveCtx(c, true) == FR_OK) AdoptLeftoverLocked(c);
        if (s_state.active || s_state.landingOwed) modeRestoreFailed = !LandPawnLocked(/*restoreMode=*/true);
        ForgetHoldLocked();
    }
    StopWorkerLocked();   // join with s_mutex released — no tick can race the restore
    const char* why = "";
    if (!RestoreCollision(why)) {
        // ⛔ A REFUSED restore falls into the SAME branch as an unresponsive thread.
        // The pawn is non-colliding and we cannot fix that right now. Wiping the
        // record here would leave the pawn ghosted with NOTHING tracking it: it falls
        // through the world, and re-enabling Fly without Noclip never restores it
        // either. KEEP the record and poll for the game thread — the restore then
        // lands the instant the user clicks back into the game, as Schlacht's
        // PendingRestoreLoop does.
        LOG_WARN("Fly: DISABLED but the pawn's collision is still OFF (%s) - keeping "
                 "the record and polling to restore it", why);
        StartPendingLocked();
        return 0;
    }
    if (modeRestoreFailed) {
        // The worker IS stopped and input IS released, so this is not a failure to disable --
        // it is a disable whose RESTORE did not land, and the two must not read alike. The
        // code reaches the UI as FlyStatus.State, which the wire has always carried.
        LOG_WARN("Fly: DISABLED, but the captured MovementMode was NOT restored");
        return FR_ERR_WRITE;
    }
    LOG_INFO("Fly: DISABLED");
    return 0;
}

int32_t SetSpeed(double uuPerSec) {
    std::lock_guard<std::mutex> lk(s_mutex);
    s_state.speed = (std::max)(Grimoire::FLY_SPEED_MIN,
                               (std::min)(Grimoire::FLY_SPEED_MAX, uuPerSec));
    return FR_OK;
}

int32_t SetPreset(int32_t preset) {
    if (preset < 0 || preset >= PRESET_COUNT) return FR_ERR_REFLECT;
    std::lock_guard<std::mutex> lk(s_mutex);
    s_state.preset = preset;
    return FR_OK;
}

int32_t SetNoclip(bool enable) {
    std::lock_guard<std::mutex> lk(s_mutex);
    s_state.noclip = enable;
    LOG_INFO("Fly: noclip = %d", enable ? 1 : 0);
    return FR_OK;
}

int32_t GetStatus(FlyStatus& out) {
    out = FlyStatus{};
    std::lock_guard<std::mutex> lk(s_mutex);
    out.active = s_state.active;
    out.noclip = s_state.noclip;
    out.preset = s_state.preset;
    out.speed  = s_state.speed;
    Ctx c;
    int32_t rc = ResolveCtx(c, false);
    out.code = rc;
    // [FLY-REPORTS-WISH] Collision as it IS on the pawn, read now, as Solitar reads bCanBeDamaged for GodMode. A pawn
    // class without SetActorEnableCollision, or a call the game thread never ran, leaves it colliding under a noclip
    // request. Read whenever a pawn resolved, a pawn without a CharacterMovement included.
    if (c.pawn) {
        const int32_t live = Solitar::GetActorBool(c.pawn, Ubel::GetClass(c.pawn), "bActorEnableCollision");
        out.collision = live < 0 ? -1 : live;
    }
    if (rc != FR_OK) return rc;
    out.hasCmc  = true;
    out.cmcAddr = c.cmc;
    uint8_t liveMode = 0;
    if (c.modeOff >= 0 &&
        Macht::ReadSafe(c.cmc + static_cast<uintptr_t>(c.modeOff), liveMode)) {
        out.modeResolved = true;
        out.currentMode  = liveMode;
    }
    return FR_OK;
}

bool IsActive() {
    std::lock_guard<std::mutex> lk(s_mutex);
    return s_state.active;
}

void StopWorker() {
    std::lock_guard<std::mutex> lk(s_workerMutex);
    StopWorkerLocked();
    StopPendingLocked();
}

void ExpectLeftover() {
    std::lock_guard<std::mutex> lk(s_mutex);
    s_expectLeftover = true;
}

void Shutdown() {
    std::lock_guard<std::mutex> wlk(s_workerMutex);
    StopPendingLocked();
    StopWorkerLocked();
    bool flying;
    {
        std::lock_guard<std::mutex> lk(s_mutex);
        flying = s_state.active || s_state.landingOwed;
        if (!flying && s_state.ghosts.empty()) return;
    }
    if (!Routine::MayRestoreAtShutdown("Fly")) {
        std::lock_guard<std::mutex> lk(s_mutex);
        OweLandingLocked();
        return;
    }
    // The collision first, unlike an OFF: nothing polls for the game thread after this, and a pawn put back on its feet
    // without collision falls out of the level. One whose collision cannot come back is left hovering where it is; the
    // next OFF puts both back, a later copy's too (ExpectLeftover).
    const char* why = "";
    const bool collides = RestoreCollision(why);
    if (!collides)
        LOG_WARN("Fly: a shutdown could not give the pawn its collision back (%s)%s; the next Fly OFF puts it back",
                 why, flying ? " -- it is left hovering" : "");
    std::lock_guard<std::mutex> lk(s_mutex);
    if (flying) std::ignore = LandPawnLocked(/*restoreMode=*/collides);   // its failure is in the log
    if (collides) ForgetHoldLocked();
    else          OweLandingLocked();
    LOG_INFO("Fly: OFF for the shutdown");
}

} // namespace Dunste
