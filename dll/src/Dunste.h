#pragma once

// ============================================================
// Dunste — ドゥンスト / Dünste (「蒸氣」 — vapors; Edel's teammate mage)
// Fly: no-gravity free 3D flight of the local pawn, driven by the keyboard.
// Vapors rise and drift weightlessly through the air, unbound by gravity —
// the module lifts the pawn off the ground and steers it in 3 dimensions.
//
// Mechanism: put the pawn's UCharacterMovementComponent into MOVE_Flying (raw
// enum-byte write, held against per-tick game overwrites by a re-assert worker —
// same write-on-drift pattern as Laufen/Solitar) so the engine suppresses
// gravity. A fast (~60 Hz) worker then samples the keyboard directly
// (GetAsyncKeyState — the DLL lives inside the game process, so no per-frame IPC).
//
// Control is VIEW-RELATIVE: movement is computed from the camera (ControlRotation)
// yaw — W flies where you look (ground plane), A/D strafe, Z/C move world-vertical.
// Turning is the mouse (we only READ the camera yaw; never write rotation). Two
// motion modes:
//   • Collision (default): drive the CMC Velocity FVector — the engine sweeps
//     world geometry (you can't pass through walls).
//   • Noclip: SAME velocity-drive, plus AActor::SetActorEnableCollision(false) so
//     the flying sweep passes through walls. No gravity in either mode. (FF7Rebirth
//     zeroes Velocity every frame → neither mode moves it.)
// All writes are pure reflected Macht (SEH) memory writes — NO UFunction invoke,
// NO game thread (Path B, like Laufen). All offsets resolved by FName (DynOff) →
// UE4/UE5-agnostic. No cached instance pointers: the pawn/CMC is re-resolved
// every worker tick (stale-pointer crash class).
//
// Input is captured only while the GAME window is foreground; the mouse is
// never touched (the game's own look input keeps working). Single-player only
// — same anti-cheat/desync caveat as Laufen/Wirbel.
// ============================================================

#include <cstdint>

namespace Dunste {

// Result codes (mirrors Laufen::MoveResult conventions). Non-negative returns
// from Set are the observed state (1 = flying active, 0 = inactive); negatives
// are errors.
enum FlyResult : int32_t {
    FR_OK           = 0,
    FR_ERR_NOT_INIT = -1,   // DLL not initialized / GWorld unavailable, or an ON during the DLL's shutdown
    FR_ERR_NO_PAWN  = -3,   // local pawn null (menu / cutscene / spectator)
    FR_ERR_REFLECT  = -4,   // MovementMode / Velocity not resolved on the CMC
    FR_ERR_NO_CMC   = -5,   // pawn has no CharacterMovement (vehicle / custom framework)
    FR_ERR_WRITE    = -10,  // raw write failed
};

// What actually happened to ONE SetActorEnableCollision request.
//
// ⛔ `Absent` and `Refused` are NOT the same failure and must never be collapsed into
// a bool: "the setter was FOUND" is not "collision CHANGED".
//   Absent  — the pawn's class has no SetActorEnableCollision (cooked out of a stripped
//             Shipping build). PERMANENT: retrying cannot conjure a setter, so the caller
//             COMMITS and stops re-emitting.
//   Refused — the dispatcher did not run it and never will: -8 (an off-game-thread worker
//             while the PE hook is down, Frieren.cpp), -7 (shutdown), -3 (no usable PE offset),
//             -2/-4. TRANSIENT: the caller must NOT commit, and must retry.
//   Queued  — -5: the game thread did not drain within the timeout (or a shutdown cut the wait),
//             but the request STAYS QUEUED and runs when it does -- unless Stark::Shutdown answers
//             it first, unrun, which is why a restore Queued during a shutdown keeps its record
//             (the three-argument ShouldCommitCollision). Otherwise (Frieren.h, Stark.cpp) the caller COMMITS, so
//             the next opposite toggle emits the undo. [W3-DUNSTE-QUEUED]
enum class CollisionApply : int32_t {
    Applied = 0,   // the dispatcher ran it and returned 0
    Absent  = 1,   // no setter on this pawn class
    Refused = 2,   // the dispatcher refused or failed
    Queued  = 3,   // -5: not run YET, but it will be -- commit (see above)
};

/// May the caller commit its collision record from this outcome? Pure, so
/// `dll_helpers_test` can pin the rule without linking Dunste.cpp.
inline bool ShouldCommitCollision(CollisionApply a) {
    return a != CollisionApply::Refused;      // Applied, Absent AND Queued all commit
}

/// The same rule at a commit site, with the direction and whether a shutdown is under way. A Queued request runs when
/// the game thread drains -- unless Stark::Shutdown answers it first, without running it. So a RESTORE that comes back
/// Queued during a shutdown keeps its record: the restore is sent again later, and restoring twice is harmless, while a
/// lost record leaves the pawn ghosted. [SHUTDOWN-SEETHRU-WAIT]
inline bool ShouldCommitCollision(CollisionApply a, bool restoring, bool shutdownRequested) {
    if (a == CollisionApply::Queued && restoring && shutdownRequested) return false;
    return ShouldCommitCollision(a);
}

/// The dispatcher's return code, as an outcome. Pure, so `dll_helpers_test` pins it without Dunste.cpp.
/// [W3-DUNSTE-QUEUED] -5 is Queued, never Refused: it is the one non-zero code whose request still runs.
inline CollisionApply CollisionApplyFromRc(int32_t rc) {
    if (rc == 0)  return CollisionApply::Applied;
    if (rc == -5) return CollisionApply::Queued;
    return CollisionApply::Refused;
}

// Keyboard preset — which physical keys drive movement (forward/back, strafe
// L/R, up/down). Turning is view-relative (the mouse), so the yaw keys are no
// longer used. Wire value shared with the pipe/mailbox.
enum Preset : int32_t {
    PRESET_WASD   = 0,   // WASD move + Z/C up/down
    PRESET_NUMPAD = 1,   // Num 8/2/4/6 move + 1/3 up/down
    PRESET_ARROWS = 2,   // Arrows move + PgUp/PgDn up/down
    PRESET_COUNT
};

// Live snapshot for the UI badge / pipe readout.
struct FlyStatus {
    int32_t   code           = 0;      // FlyResult: FR_OK or a negative error
    bool      active         = false;  // fly override engaged (worker holding it)
    bool      noclip         = false;  // fly through walls (collision disabled) vs kept
    bool      hasCmc         = false;  // a CharacterMovement resolved on the pawn
    int32_t   preset         = PRESET_WASD;
    double    speed          = 0.0;    // uu/s
    bool      modeResolved   = false;  // MovementMode field found this instant
    int32_t   currentMode    = -1;     // live MovementMode enum byte (-1 = unknown)
    uintptr_t cmcAddr        = 0;
    // [FLY-REPORTS-WISH] The pawn's bActorEnableCollision as read now: 1 on, 0 off, -1 not read. `noclip` above is
    // what was asked for; this is what happened.
    int32_t   collision      = -1;
};

// Enable/disable fly. On enable: capture the pawn's current MovementMode (to
// restore later), force MOVE_Flying, start the worker. On disable: restore the
// captured MovementMode, zero velocity, stop the worker. Returns 1 (active),
// 0 (off), or a negative FlyResult.
[[nodiscard]] int32_t SetEnabled(bool enable);

// Set the flight speed (uu/s), clamped to [FLY_SPEED_MIN, FLY_SPEED_MAX].
// Takes effect on the next worker tick. Returns FR_OK: it cannot fail, so it is not [[nodiscard]].
int32_t SetSpeed(double uuPerSec);

// Select the active keyboard preset (0 WASD / 1 numpad / 2 arrows). Returns
// FR_OK, or FR_ERR_REFLECT for an out-of-range value.
[[nodiscard]] int32_t SetPreset(int32_t preset);

// Toggle Noclip: true = disable the actor's collision so flight passes through
// walls (velocity-drive is unchanged); false = keep collision. Takes effect on the
// next worker tick (a one-shot SetActorEnableCollision invoke). Returns FR_OK: it only records the wish, so it is not
// [[nodiscard]].
int32_t SetNoclip(bool enable);

// Read the live fly state (+ CMC owner for Locate-in-GWorld). Always fills
// FlyStatus; code carries why a read failed.
int32_t GetStatus(FlyStatus& out);

// True when fly is currently engaged (cheap, for the UI badge).
bool IsActive();

// Stop and join the fly worker and a waiting collision restore; Fly stays active, un-asserted. Idempotent.
void StopWorker();

// The DLL is shutting down, or its pipe server is: ends Fly as its own OFF would, puts back what it wrote, and joins
// the worker. A pawn whose collision cannot come back is left hovering rather than dropped through the level, and the
// next OFF lands it. Call it with Tot's shutdown flag up, so that no new ON is taken after it.
void Shutdown();

// This copy of the dumper took over from another, which may have left the pawn hovering (Shutdown) with a record only
// that copy has. The next ON or OFF takes such a pawn as its own; without this call one is taken for the game's.
void ExpectLeftover();

} // namespace Dunste
