#pragma once

// ============================================================
// Frieren — 芙莉蓮, 葬送のフリーレン (主角 — Protagonist) ◅(´⌯⩊⌯`)▻
// ExportAPI: 66 C ABI exports for CE Lua bridge
//
// ⚠ That number is DERIVED, not maintained by hand: it is a count of this file's own
// export declarations, asserted by `tools/check_derived_counts.py` (CI-gated). Add an
// export and the check fails, printing the number to paste in here.
//
// ⚠ Do NOT spell the export macro in prose anywhere in this file: the deriver counts every
// LINE that contains the full declaration token, a comment line included.
// ============================================================

#include <cstdint>
#include <Windows.h>

extern "C" {

// === Initialization ===
__declspec(dllexport) bool     UE5_Init();
// Ends every hold first, putting back what the DLL was holding in the game, then stops the workers and the pipe server.
__declspec(dllexport) void     UE5_Shutdown();
// [DUMPER-SECOND-COPY-AUTOSTART] Called by a later copy of the dumper in the same process as it takes over (Land): this
// copy shuts down, starts nothing again, and from then on passes its export calls to `successor` -- all but UE5_Shutdown
// and UE5_StopPipeServer, which do nothing in it, and UE5_HandOverHiddenActors. Returns Land::YieldReply: 1 handed over
// now, 0 a hand-off had already begun, -1 refused because `successor` is not loaded after this copy.
__declspec(dllexport) int32_t  UE5_YieldToLaterCopy(HMODULE successor);
// [SEETHRU-HANDOFF-LEFTOVER] Called by the later copy once this copy has handed over: moves the actors this copy's
// See-through left hidden (its shutdown could not un-hide them) into `out`, at most `cap`, and returns how many; -1 in
// a copy that has not handed over, whose record is its own still. Answered here, never forwarded.
__declspec(dllexport) int32_t  UE5_HandOverHiddenActors(uint64_t* out, int32_t cap);
__declspec(dllexport) uint32_t UE5_GetVersion();

// [W5-OFFSETS-UNMEASURED] Were the UE property offsets MEASURED? 1 = yes; 0 = no, and reasonBuf (nullable) says why --
// "probe-not-run" before detection, else the give-up / unmeasured reason (the pipe's get_offsets fallback_reason).
// Everything built from the offsets (a CE structure dissect first of all) trusts them only as far as this says.
// int32_t, not bool: executeCodeEx reads the whole of RAX, and a bool return defines only AL.
__declspec(dllexport) int32_t  UE5_GetOffsetsVerdict(char* reasonBuf, int32_t bufLen);

// Combined init + pipe server start — called by CEPlugin's InjectDLL
// so that a single entry point activates everything in the game process.
//
// ASYNCHRONOUS: it SPAWNS the work and returns
// immediately, because one of its callers is Cheat Engine's injection stub, which
// frees the remote page after a hard 10 s (or 1 s on the APC path) whether we
// finished or not — and the `ret` onto that freed page crashes the GAME.
// The return value therefore means "an auto-start is running or was launched",
// NOT "init finished". Poll `Mimic::InitState` in the mailbox for readiness;
// every emitted script already does (CeReadinessLua::AppendPollLoop).
__declspec(dllexport) bool     UE5_AutoStart();

// Same work, run on the CALLING thread. Not exported — for callers that already
// own a dedicated thread and must not spawn another (DllMain's auto-start
// thread). Shares the one-at-a-time latch with UE5_AutoStart.
bool UE5_AutoStartBlocking();

// === Global Pointers ===
__declspec(dllexport) uintptr_t UE5_GetGObjectsAddr();
__declspec(dllexport) uintptr_t UE5_GetGNamesAddr();

// === Object Queries ===
__declspec(dllexport) int32_t   UE5_GetObjectCount();
__declspec(dllexport) uintptr_t UE5_GetObjectByIndex(int32_t index);
__declspec(dllexport) bool      UE5_GetObjectName(uintptr_t obj, char* buf, int32_t bufLen);
__declspec(dllexport) bool      UE5_GetObjectFullName(uintptr_t obj, char* buf, int32_t bufLen);
__declspec(dllexport) uintptr_t UE5_GetObjectClass(uintptr_t obj);
__declspec(dllexport) uintptr_t UE5_GetObjectOuter(uintptr_t obj);

// === Search ===
__declspec(dllexport) uintptr_t UE5_FindObject(const char* fullPath);
__declspec(dllexport) uintptr_t UE5_FindClass(const char* className);

// === WalkClass (batch mode) ===
__declspec(dllexport) int32_t   UE5_WalkClassBegin(uintptr_t uclassAddr);
__declspec(dllexport) bool      UE5_WalkClassGetField(int32_t index,
                                    uintptr_t* outAddr,
                                    char* nameOut, int32_t nameBufLen,
                                    char* typeOut, int32_t typeBufLen,
                                    int32_t* offsetOut,
                                    int32_t* sizeOut);
__declspec(dllexport) void      UE5_WalkClassEnd();

// === FName Resolution ===
__declspec(dllexport) bool      UE5_ResolveFName(uint64_t fname, char* buf, int32_t bufLen);

// === Object Decryption (GAP #1) ===
// Set a custom decryption function for encrypted GObjects pointers.
// Pass NULL to clear (revert to identity/no decryption).
// Must be called BEFORE UE5_Init() — decryption is needed during scanning.
// UE5_AutoStart() does NOT support decryption (use manual Lua flow).
__declspec(dllexport) void      UE5_SetObjectDecryption(uintptr_t (*decryptFunc)(uintptr_t));

// === Property Detail Queries (for CE Lua dissect) ===
// Returns the FieldMask byte for a BoolProperty field (0 if not a bool).
// fieldAddr: FProperty* address from UE5_WalkClassGetField.
__declspec(dllexport) int32_t   UE5_GetFieldBoolMask(uintptr_t fieldAddr);

// How many values the field holds: 4 for `int32 Stats[4]`, whose values lie side by side from the field's offset, each of
// the size UE5_WalkClassGetField gives; 1 for any other field, and where no count can be read.
// fieldAddr: FProperty* address from UE5_WalkClassGetField.
__declspec(dllexport) int32_t   UE5_GetFieldArrayDim(uintptr_t fieldAddr);

// Returns the UScriptStruct* for a StructProperty (0 if not a struct).
// fieldAddr: FProperty* address from UE5_WalkClassGetField.
__declspec(dllexport) uintptr_t UE5_GetFieldStructClass(uintptr_t fieldAddr);

// Returns the PropertyClass (UClass*) for an ObjectProperty (0 if not an object prop).
// fieldAddr: FProperty* address from UE5_WalkClassGetField.
// Same offset as StructProperty::Struct — separate export for semantic clarity.
__declspec(dllexport) uintptr_t UE5_GetFieldPropertyClass(uintptr_t fieldAddr);

// Returns the PropertiesSize of a UClass/UStruct (total struct byte size).
__declspec(dllexport) int32_t   UE5_GetClassPropsSize(uintptr_t classAddr);

// === UFunction Invocation ===
// An object of the class named `className`: the first live one of it or a subclass (one a Debug Camera controller is
// or owns only when no other is live), else that class's own default object; a name no class has is matched as part
// of a class name. Returns the UObject* address, or 0 when nothing is usable or the lookup was cut short.
__declspec(dllexport) uintptr_t UE5_FindInstanceOfClass(const char* className);

// Find a UFunction by name on a UClass. Returns UFunction* address or 0.
__declspec(dllexport) uintptr_t UE5_FindFunctionByName(uintptr_t classAddr, const char* funcName);

// Call UObject::ProcessEvent(ufunc, params). Returns 0 on success, negative on error.
// params must reach the end of the function's own parameter chain (the furthest CPF_Parm entry's
// Offset_Internal + ElementSize, the return value included; Ubel::ParamBufferSize). UFunction::ParmsSize
// read under a wrong UE version is another field, not that size.
//
// Error codes (the FULL set — verified against Frieren.cpp's UE5_CallProcessEventEx and
// Stark::EnqueueInvoke; there is no -6):
//   -1  bad args — instance or ufunc is null
//   -2  vtable read failed (direct-fallback path)
//   -3  ProcessEvent vtable offset unusable: never detected, terminally failed, or
//       currently DISTRUSTED after a mis-detection
//   -4  SEH exception inside the call
//   -5  ⚠ game-thread invoke TIMED OUT — and the request IS STILL QUEUED.
//   -7  the game-thread hook was not active when the request was enqueued
//   -8  refused: the caller is a background worker thread, which must not take the
//       unsafe off-thread fallback (a re-assert worker calling it ~10x/s off the game
//       thread is a crash shape)
//
// ⛔ -5 IS NOT A FAILURE YOU CAN CLEAN UP AFTER. The timeout abandons the RESULT, not the
// request: the game thread may still drain and execute it at any later point. This 3-arg
// export forwards paramsSize = 0, so the queued request holds your RAW POINTER rather than
// a copy — freeing or reusing `params` after -5 is a use-after-free the game thread
// commits, on its own schedule, with no further call from you. On -5 the buffer must stay
// allocated AND unmodified for the life of the process.
// Callers that cannot promise that must use UE5_CallProcessEventEx with a non-zero
// paramsSize, which makes the request own a copy; -5 is then merely a lost result.
__declspec(dllexport) int32_t   UE5_CallProcessEvent(uintptr_t instance, uintptr_t ufunc, uintptr_t params);

// Direct ProcessEvent call from the calling thread, bypassing
// GameThreadDispatch. Safe for pure native helpers (FUNC_Native|FUNC_Static
// — KismetMathLibrary, KismetStringLibrary, BFLs without game-state side
// effects). NOT safe for instance methods that read/write actor state from
// off-thread; use UE5_CallProcessEvent for those.
// Error codes are a SUBSET of UE5_CallProcessEvent's: -1=bad args, -2=vtable,
// -3=PE vtable offset unresolved, -4=SEH exception. It never enqueues, so -5/-7/-8
// cannot occur here — and in particular there is no "still queued" state to worry
// about: this call is synchronous, so on ANY error the params buffer is yours again.
__declspec(dllexport) int32_t   UE5_CallProcessEventDirect(uintptr_t instance, uintptr_t ufunc, uintptr_t params);

// Force the game-thread ProcessEvent hook to install immediately (race-safe /
// idempotent). Returns true if the hook is active afterward. The Live PE
// profiler (Linie) calls this at pe_profile_start so it can count the game's
// own PE calls without first issuing an invoke.
__declspec(dllexport) bool      UE5_EnsureGameThreadHook();

// ProcessEvent vtable offset once detected (>=0), else one of two NEGATIVE
// sentinels that are not interchangeable (Stark.h owns them):
//   -2 Stark::kPeOffsetNotDetected — not known YET and still ARMED. In proxy mode
//      the DLL starts the pipe server only, so there is no UObject to read a
//      vtable from until a scan runs; detection re-runs by itself afterwards.
//   -1 Stark::kPeOffsetFailed      — terminal for this process (candidates existed
//      and no slot could be named, or a slot was named and repeatedly failed
//      post-install validation).
// Lets the profiler tell those apart from "found it, but the hook couldn't
// install", which is a third cause with a third remedy.
__declspec(dllexport) int       UE5_GetProcessEventOffset();

// === Debug Camera (robust force on/off; shared by UI pipe + CE Lua) ===
// Read the live Debug Camera state. 1 = ON (a DebugCameraController is
// possessing the player), 0 = OFF, -1 = unknown (the reflection read failed).
// Two-hop reflection read of DebugCameraController.OriginalControllerRef.
// With no live CheatManager (the Debug Camera's own never counts) the read lands on
// its class default object and answers 0 or 1, never -1: OFF, unless a Debug Camera
// controller is already active, which reads ON.
__declspec(dllexport) int32_t   UE5_GetDebugCameraState();

// Force Debug Camera ON (enable!=0) or OFF (enable==0). Idempotent — no-op if
// already in the desired state. Fires ToggleDebugCamera only when needed; if a
// disable can't take (Shipping builds that strip DisableDebugCamera), switches
// the local player's controller back to the original PlayerController by hand.
// Returns the resulting state (1/0) or -1 when the state did not read or the toggle
// failed. All offsets resolved live from reflection (UE4/UE5 version-agnostic).
// -17 = an ON NOT SENT: no CheatManager is live (UE 5 compiles it out of Shipping by
// default), and ToggleDebugCamera does nothing on its class default object (4.20+;
// undefined behaviour on 4.18/4.19). An OFF
// there sends no toggle either; it switches the controller back by hand.
// [DEBUGCAM-FORCEON-CDO]
// -5 = the toggle TIMED OUT on the game thread and stays QUEUED. A queued ON will still
// run, so it is not re-sent. A queued OFF drains on the original controller's
// CheatManager, which on stock UE 4.18-5.7 leaves the camera on, so the OFF is sent
// again once the game responds. [W3-DEBUGCAM-QUEUED] [DEBUGCAM-QUEUED-OFF-NOESCALATE]
// While an earlier toggle is queued or being dispatched, a Set sends nothing -- the state
// it would read is from before that toggle: -5 for the same direction (the caller's
// toggle, already queued -- or another client's, which a foreground caller then JOINS:
// it becomes the caller's, in the queue and for the hold [D2-3-INVOKE]), -6 for the
// opposite one (send again once the game responds). [DBGCAM-OFF-OVER-QUEUED-ON]
// -25 / -27 reach only an if_free caller (the MCP server, through the pipe): another
// client's game-thread call is outstanding, or the hook is down. [D2-3-INVOKE]
__declspec(dllexport) int32_t   UE5_SetDebugCamera(int32_t enable);

// === Teleport (Wirbel: marker save/recall + cursor teleport) ===
// All return Wirbel result codes (0 = OK, negatives per docs/teleport-spec.md
// §8). Pose arrays are X,Y,Z,Pitch,Yaw,Roll as doubles regardless of the
// engine's FVector width (UE4 floats are widened at the boundary).
// NOTE for CE: executeCodeEx returns RAX, and an int32_t defines only its low 32 bits: take those and sign-extend
// them (0xFFFFFFFA is -6). CE Lua uses the Mimic mailbox (CMD_TELEPORT=8), which also works where a game blocks
// remote threads.
__declspec(dllexport) int32_t   UE5_TeleportGetPose(double* outPose6,
                                    char* outMapName, int32_t mapNameCap);
__declspec(dllexport) int32_t   UE5_TeleportSaveMarker(int32_t slot);
__declspec(dllexport) int32_t   UE5_TeleportRecallMarker(int32_t slot, int32_t force);
__declspec(dllexport) int32_t   UE5_TeleportToCursor(double zOffset,
                                    int32_t traceChannel, int32_t fallbackToCenter);
__declspec(dllexport) int32_t   UE5_TeleportGetMarker(int32_t slot, double* outPose6,
                                    char* outMapName, int32_t mapNameCap);
__declspec(dllexport) int32_t   UE5_TeleportClearMarker(int32_t slot);
// Recall the system "last" pose (auto-saved before a jump; a pose that is not
// world coordinates leaves the previous one) — one-way restore so a bad teleport
// can be undone.
__declspec(dllexport) int32_t   UE5_TeleportRecallLast();
__declspec(dllexport) int32_t   UE5_TeleportGetLast(double* outPose6,
                                    char* outMapName, int32_t mapNameCap);
// [A2-CABI-TELEPORT-PARENTREL] The three pose getters above cannot say a pose is PARENT-RELATIVE: an attached pawn
// (vehicle / mount / moving platform) whose world read failed returns rc 0 and RelativeLocation numbers that read
// exactly like world coordinates. These are the same getters plus that flag -- *outParentRelative = 1 / 0, nullable.
// NEW exports, never a changed signature: CE scripts call the originals by position.
__declspec(dllexport) int32_t   UE5_TeleportGetPoseEx(double* outPose6,
                                    char* outMapName, int32_t mapNameCap, int32_t* outParentRelative);
__declspec(dllexport) int32_t   UE5_TeleportGetMarkerEx(int32_t slot, double* outPose6,
                                    char* outMapName, int32_t mapNameCap, int32_t* outParentRelative);
__declspec(dllexport) int32_t   UE5_TeleportGetLastEx(double* outPose6,
                                    char* outMapName, int32_t mapNameCap, int32_t* outParentRelative);
// Read the camera POV (read-only). outPov11 receives 11 doubles:
//   [0..5] camera X,Y,Z,Pitch,Yaw,Roll  [6] FOV
//   [7..9] pawn X,Y,Z (for the camera-vs-pawn delta)  [10] hasPawn (1/0)
__declspec(dllexport) int32_t   UE5_TeleportGetPov(double* outPov11);
// Teleport along the pawn's facing by `distance` uu (negative = backward).
// horizontalOnly!=0 keeps Z (ground-plane move); 0 uses the full 3D forward.
// outNewPose6 (nullable) receives the resulting X,Y,Z,Pitch,Yaw,Roll -- all NaN when the move
// succeeded but its landing could not be re-read (never zeros: a landing at the origin). [W2-TPREL-TRANSPORTS]
__declspec(dllexport) int32_t   UE5_TeleportRelative(double distance,
                                    int32_t horizontalOnly, double* outNewPose6);
// Teleport to explicit world coordinates (force — no map check). hasRot!=0 also
// restores Pitch/Yaw/Roll.
__declspec(dllexport) int32_t   UE5_TeleportRecallExplicit(double x, double y, double z,
                                    double pitch, double yaw, double roll, int32_t hasRot);
// Force the mouse cursor on (show!=0) / off — writes bShowMouseCursor on the
// local PlayerController. Returns a Wirbel code; *outState (nullable) = result.
__declspec(dllexport) int32_t   UE5_SetMouseCursor(int32_t show, int32_t* outState);
// Read the current bShowMouseCursor state. *outState (nullable) = 1/0.
__declspec(dllexport) int32_t   UE5_GetMouseCursor(int32_t* outState);

// === GodMode (Solitar: force AActor::bCanBeDamaged) ===
// Stateful toggle. GodMode ON ⇒ the local pawn's bCanBeDamaged is forced FALSE
// and re-asserted on a timer (survives respawns). Pure memory write — no invoke.
// Returns the OBSERVED live state (1 = immune, 0 = can be damaged) or a negative
// Solitar::ProtectResult (docs/godmode-spec.md §6.3). CE Lua uses the Mimic
// mailbox (CMD_PROTECT=9); through executeCodeEx, see the Teleport NOTE for CE.
__declspec(dllexport) int32_t   UE5_SetGodMode(int32_t enable);
__declspec(dllexport) int32_t   UE5_GetGodMode();
// Combined state for the UI badge: *outWant = desired toggle (1/0, survives
// reconnect), *outLive = observed state (1/0, -1 if no pawn), *outResolvable =
// could the live pawn be read (1/0). All params nullable. Returns 0.
//
// The UI badge reads it through the `get_protect_state` pipe command, because the
// collapsed UE5_GetGodMode tri-state cannot tell "never enabled" from "enabled and
// waiting for a pawn" or from "engaged and drifted this instant".
// The wire name for *outLive is `godmode`, not `live` — see Fern.cpp.
__declspec(dllexport) int32_t   UE5_GetProtectState(int32_t* outWant,
                                    int32_t* outLive, int32_t* outResolvable);

// === Movement tuning (Laufen) ===
// Single-call "set percent" for the local pawn's CharacterMovement float knobs.
// knobId: 0 = MaxWalkSpeed, 1 = GravityScale, 2 = JumpZVelocity. `percent` is the
// user-facing slider value — 100 (±0.5) means OFF (restore base). For knobId 2
// (jump) `percent` is jump HEIGHT % (applied JumpZVelocity multiplier = sqrt).
// Returns 1 (active) / 0 (off) / negative Laufen::MoveResult. CE Lua uses the
// Mimic mailbox (CMD_MOVEMENT=10); through executeCodeEx, see the Teleport NOTE for CE.
__declspec(dllexport) int32_t   UE5_SetMovementPercent(int32_t knobId, double percent);

// Set the pawn's UCharacterMovementComponent::GravityDirection (UE5.3+) to the
// (x,y,z) vector (normalized DLL-side). Sentinel (0,0,0) = OFF (restore the
// captured default). Returns 1 (active) / 0 (off) / negative Laufen::MoveResult
// (MR_ERR_REFLECT when the field isn't reflected — pre-5.4). CE Lua uses the
// Mimic mailbox (CMD_MOVEMENT=10, knobId=3, paramsData = 3 doubles x/y/z).
__declspec(dllexport) int32_t   UE5_SetGravityDirection(double x, double y, double z);

// === Time dilation (Hemmung: global slow-mo / freeze / speed-up) ===
// Hold a reflected dilation float at an ABSOLUTE value against per-tick game
// overwrites. `target` = 0 (global AWorldSettings::TimeDilation, whole-world) /
// 1 (local pawn AActor::CustomTimeDilation, per-actor). `value` = dilation
// (1.0 = normal, 0.5 = half, 0 = frozen, 2.0 = double), clamped DLL-side to
// [TIME_DILATION_MIN, TIME_DILATION_MAX]. Returns 1 (active) or a negative
// Hemmung::TimeResult. CE Lua uses the Mimic mailbox (CMD_TIME=15); through executeCodeEx,
// see the Teleport NOTE for CE. Reset via UE5_ResetTimeDilation.
__declspec(dllexport) int32_t   UE5_SetTimeDilation(int32_t target, double value);

// Restore `target` to its captured natural value and stop holding it. Returns
// Hemmung::TimeResult (0 = ok / negative error).
__declspec(dllexport) int32_t   UE5_ResetTimeDilation(int32_t target);

// === Fly (Dunste) — no-gravity keyboard-driven 3D flight ===
// Toggle engine-flying (MOVE_Flying, collision preserved) on the local pawn,
// held by a re-assert worker that also samples the keyboard and drives the CMC
// Velocity each ~60 Hz tick. enable!=0 = on, 0 = off. Returns 1 (active) /
// 0 (off) / negative Dunste::FlyResult. Input is read DLL-side (no per-frame
// IPC); the UI/mailbox only toggle + set speed/preset. CE Lua uses the Mimic
// mailbox (CMD_FLY=11).
__declspec(dllexport) int32_t   UE5_SetFly(int32_t enable);
// Flight speed in uu/s (clamped to [FLY_SPEED_MIN, FLY_SPEED_MAX]). Returns FR_OK.
__declspec(dllexport) int32_t   UE5_SetFlySpeed(double uuPerSec);
// Keyboard preset: 0 = WASD, 1 = numpad, 2 = arrows (movement + up/down; turn is
// the mouse). Returns FR_OK, or negative Dunste::FlyResult for out-of-range.
__declspec(dllexport) int32_t   UE5_SetFlyPreset(int32_t preset);
// Noclip: enable!=0 = position-drive (fly through walls, works even where the
// game overwrites Velocity); 0 = velocity-drive (collision preserved). FR_OK.
__declspec(dllexport) int32_t   UE5_SetFlyNoclip(int32_t enable);

// === Mailbox (CE Lua shared memory interface) ===
// Returns the address of the g_invokeMailbox buffer.
// CE Lua can also use getAddress("g_invokeMailbox") directly.
__declspec(dllexport) uintptr_t UE5_GetMailboxAddr();

// === Pipe Server ===
__declspec(dllexport) bool      UE5_StartPipeServer();
__declspec(dllexport) void      UE5_StopPipeServer();   // ends every hold that needs a worker first, as UE5_Shutdown does
__declspec(dllexport) bool      UE5_IsPipeConnected();

} // extern "C"
