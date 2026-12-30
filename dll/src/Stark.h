// ============================================================
// Stark — 修塔爾克 (勇者戰士 — Brave Warrior)
// GameThreadDispatch: MinHook ProcessEvent hook + game-thread queue
//
// Architecture:
//   Pipe thread calls EnqueueInvoke() → pushes request to queue
//   Game thread's ProcessEvent hook drains queue → executes requests
//   Result returned via std::future (blocks pipe thread until done)
//
// This ensures ProcessEvent is always called from the game thread,
// which UE expects for state-changing operations (UI, rendering,
// spawning actors, etc.).
// ============================================================
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <future>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace Stark {

/// Install the ProcessEvent hook at the given address.
/// @param processEventAddr  Absolute address of UObject::ProcessEvent
/// @return true if hook installed successfully
[[nodiscard]] bool InstallHook(uintptr_t processEventAddr);

/// Whether the last answer InstallHook had for this address was the trampoline pre-flight's refusal, and the code there
/// is still what it refused: asking again would get the same answer. False once the code changed.
bool RefusalStands(uintptr_t processEventAddr);

/// [MH-PRERESERVE-PROXY] Take a MinHook trampoline block next to the main image now, and keep it for the process
/// lifetime. MinHook reuses a block that serves a new target before it allocates one, so the ProcessEvent hook later
/// lands in this block instead of needing a free block start within +-1 GB of ProcessEvent at install time -- which
/// a heap grown through that window can deny on an image without ASLR (FINAL FANTASY RESONANCE DEMO). The block is
/// held by a hook created on the image's entry point (else an executable section's start) and never enabled, so no
/// code of the game is written. Call from a thread, never from DllMain (MinHook under the loader lock). Once per
/// process; what was held and where is logged, and a failure is logged and changes nothing else.
void HoldTrampolineBlock();

/// Soft-disable the hook: clear the active flag and leave MinHook's patch and trampoline in place, because unhooking
/// under a game thread inside the trampoline crashes. Safe to call even if not installed.
void RemoveHook();

/// Teardown (UE5_Shutdown): RemoveHook, then answer every queued invoke with -7. MinHook is deliberately left
/// initialised: MH_Uninitialize would unpatch and free every trampoline under an in-flight call, and the held block
/// with them. InstallHook still works afterwards.
void Shutdown();

/// @return true if the ProcessEvent hook is active
bool IsHookActive();

/// Enqueue a ProcessEvent invocation for game-thread execution.
/// Blocks until the game thread executes it, or the invoke timeout passes, or a shutdown meets a game thread stalled
/// past kInvokeShutdownStallMs ([SHUTDOWN-SEETHRU-WAIT]): those two answer -5 and leave the request queued. The cut does
/// not reach a drop-if-abandoned request the game thread has already started: that one is waited out.
///
/// @param instance    UObject instance pointer
/// @param ufunc       UFunction pointer
/// @param params      Parameter buffer pointer (already allocated/written by caller)
/// @param paramsSize  Bytes to COPY into the request so it owns its buffer. Pass
///                    the buffer's own size (Ubel::ParamBufferSize, never less than
///                    the UFunction's ParmsSize) when the caller's buffer is
///                    transient (the common case — prevents a use-after-free if
///                    the invoke times out but is later drained by the game
///                    thread). Pass 0 only when `params` outlives the request AND
///                    nothing rewrites it meanwhile: Mimic's mailbox does not
///                    qualify, because CE rewrites it with its next command.
/// @param dropIfAbandoned  [VND584-01] see ClaimRequest: on a timeout the request never runs later.
/// @param queuedOut  [DBGCAM-OFF-OVER-QUEUED-ON] on a timeout that leaves the request queued, receives its completion,
///                   for a caller that must know when it has run (QueuedInvoke). Untouched otherwise.
/// @return 0 on success, -4 if SEH exception, -5 if timeout, -7 if hook not active
[[nodiscard]] int32_t EnqueueInvoke(uintptr_t instance, uintptr_t ufunc, uintptr_t params, size_t paramsSize,
                      bool dropIfAbandoned = false, std::shared_future<int32_t>* queuedOut = nullptr);

/// [W3-DEBUGCAM-QUEUED] EnqueueInvoke's -5: the wait for the game-thread dispatch ended -- it TIMED OUT, or a shutdown
/// cut it short on a stalled game thread -- and the request STAYS QUEUED: it still runs when the game thread next
/// drains, unless Stark::Shutdown answers it first. Mirrored UI-side as Constants.InvokeDispatchTimeoutResult.
constexpr int32_t kInvokeTimedOutStillQueued = -5;
/// [W3-DEBUGCAM-QUEUED] What a STATEFUL toggle export returns when its queued call did not return 0. A timed-out call
/// passes through as kInvokeTimedOutStillQueued: the toggle stays queued and runs when the game thread next drains, so
/// the caller reports it as queued, never as a failure that ran nothing. What that means for the user is the toggle's
/// own (UE5_SetDebugCamera's doc in Frieren.h). Every other failure answers -1: -4 entered the call and faulted inside
/// it, the rest ran nothing. Defined below the owner rule's codes, which also pass through.

// ============================================================
// [D2-3-INVOKE] Who queued an invoke
// ============================================================
// The queue is one FIFO for the UI, CE, the MCP server and the DLL's own workers, and a -5 request stays in it, unseen,
// until it runs. An AI invoke must report a conflict with the user's rather than slip in beside it, and must not run
// after its session ends, so each request records its owner: a pipe client's key (Voll), CE (Voll::kHoldOwnerCe), or 0.

/// Sets who the current thread's invokes belong to, for one command: the C ABI chain to EnqueueInvoke
/// (UE5_CallProcessEventEx, CallProcessEventRouted) carries no owner. With `ifFree`, an enqueue is refused while another
/// owner's invoke is outstanding, and nothing is called off the game thread. Owner 0 (no scope) is the DLL's own
/// workers and C ABI callers.
class InvokeOwnerScope {
public:
    InvokeOwnerScope(uint64_t owner, bool ifFree);
    ~InvokeOwnerScope();
    InvokeOwnerScope(const InvokeOwnerScope&) = delete;
    InvokeOwnerScope& operator=(const InvokeOwnerScope&) = delete;
private:
    uint64_t m_prevOwner;
    bool m_prevIfFree;
};
bool CurrentInvokeIfFree();

/// EnqueueInvoke's answer to an if_free enqueue while another owner's invoke is outstanding: nothing was queued.
/// LastInvokeBlocker() names that owner, for this thread. Apart from ProcessEvent's -1..-8 and the mailbox's codes.
constexpr int32_t kInvokeHeldByOther = -25;
/// A queued request dropped because its client left before it ran: it never ran.
constexpr int32_t kInvokeDroppedOwnerLeft = -26;
/// An if_free invoke while the game-thread hook is down: refused rather than called on the caller's thread.
constexpr int32_t kInvokeNeedsGameThread = -27;
uint64_t LastInvokeBlocker();
/// The owner this thread's invokes are queued for now (0 outside a scope): a toggle that keeps its own record of a
/// queued call (the debug camera) records whose it is.
uint64_t CurrentInvokeOwner();
/// The id of the last request this thread queued (0 before any), and moving a still-queued request to another owner:
/// a client that JOINS a queued toggle -- told it is its own -- takes it over, so the first sender's session end does
/// not drop it. False when the drain has already taken it (it runs now) or it was answered.
uint64_t LastEnqueuedId();
bool RetagQueued(uint64_t id, uint64_t owner);

/// [W3-DEBUGCAM-QUEUED] (documented above, with kInvokeTimedOutStillQueued) -- and [D2-3-INVOKE]: the owner rule's
/// refusals (-25, -27) pass through too, so the pipe can name the holder instead of reporting an unreadable state. Only
/// an if_free caller meets them.
constexpr int32_t StatefulToggleFailure(int32_t callResult) {
    return (callResult == kInvokeTimedOutStillQueued || callResult == kInvokeHeldByOther
            || callResult == kInvokeNeedsGameThread) ? callResult : -1;
}

/// Pure: whether `other`'s outstanding requests refuse an if_free enqueue by `caller`. The DLL's own workers (owner 0)
/// never do: See-through, fly and teleport queue all the time, and an AI could then invoke nothing.
inline bool InvokeBlocks(uint64_t other, int32_t outstanding, uint64_t caller) {
    return outstanding > 0 && other != 0 && other != caller;
}

/// The owner whose outstanding invoke would refuse an if_free enqueue by `caller` now, or 0: a check made before work
/// that itself queues (an object parameter's conversion). EnqueueInvoke still decides under its lock.
uint64_t IfFreeBlocker(uint64_t caller);

/// Requests each owner has queued or running (owner 0 included), for get_holds.
std::vector<std::pair<uint64_t, int32_t>> OutstandingInvokes();
/// Drops the requests `owner` still has queued (the drain has not taken them): each answers kInvokeDroppedOwnerLeft and
/// never runs. Returns how many.
int32_t DropQueuedInvokesOf(uint64_t owner);

/// Default invoke timeout (compile-time baseline, used when no override is set).
constexpr int32_t kDefaultInvokeTimeoutMs = 5000;
/// Clamp band for a user-supplied invoke timeout (100ms .. 10min). Enforced by
/// SetInvokeTimeoutMs and mirrored by Fern's set_invoke_timeout pipe validation.
constexpr int32_t kMinInvokeTimeoutMs = 100;
constexpr int32_t kMaxInvokeTimeoutMs = 600000;

/// Override the EnqueueInvoke timeout in milliseconds. Set to 0 to revert to
/// kDefaultInvokeTimeoutMs. Clamped to [100, 600000] (100ms .. 10min). Thread-safe.
void SetInvokeTimeoutMs(int32_t timeoutMs);

/// Read the current invoke timeout in milliseconds (post-clamping).
int32_t GetInvokeTimeoutMs();

/// Total number of times HookedProcessEvent has fired since this process
/// started. Used by post-install validation to confirm the
/// hook was actually placed on UObject::ProcessEvent and not on an
/// adjacent UObject virtual: a real PE hook fires many times per second
/// during normal gameplay, a wrong hook fires 0 times. Thread-safe.
uint64_t GetHookFireCount();

/// Gap (ms) beyond which — once the PE hook has fired at least once — the game
/// thread is considered "stalled": not ticking ProcessEvent (paused / suspended
/// / alt-tab-throttled). A live game fires PE hundreds of times per frame, so
/// even a few-FPS game stays far under this; only a genuine stop crosses it.
constexpr int32_t kStallThresholdMs = 500;

/// Milliseconds since HookedProcessEvent last fired, or UINT64_MAX when it has
/// never fired (hook not installed yet, or installed but the game thread has
/// not reached it — liveness unknown). Thread-safe.
uint64_t MsSinceLastHookFire();

/// @return true if the game thread appears to be ticking (draining our PE
/// hook): either no fire has been observed yet (unknown → give a fresh hook a
/// chance) or the last fire was within thresholdMs. False ONLY once the hook
/// has fired and then gone quiet past the threshold — i.e. the game is
/// paused/suspended. Callers use this to skip game-thread invokes that would
/// otherwise block for the full invoke timeout on a thread that will not run,
/// and to surface a "game paused" hint. thresholdMs<=0 uses kStallThresholdMs.
/// Thread-safe.
bool IsGameThreadResponsive(int32_t thresholdMs = kStallThresholdMs);

// ---- Three states, because "responsive" and "cannot tell" are different facts ----
//
// IsGameThreadResponsive above answers a GATE question ("should I attempt a
// game-thread invoke?") and deliberately maps the unknown case to true, because
// "no hook yet" means "try -- the attempt is what installs the hook". That is
// correct for the eight in-DLL gates and MUST NOT change.
//
// It is wrong as a REPORT: a bare `game_thread_stalled: false` on every response
// envelope would assert a healthy game thread that nobody has measured -- the
// normal state of a fresh connection, because the hook installs lazily on the
// first invoke. Hence the third state. (STALLDEFAULT-2026-08-26)
enum class GameThreadLiveness : uint8_t { Unknown, Responsive, Stalled };

/// Pure classifier -- state comes in as parameters so a header-only test target can
/// drive every branch; Stark.cpp supplies the atomics. All times are Stark's
/// steady-clock milliseconds; 0 means "never".
inline GameThreadLiveness ClassifyGameThreadLiveness(
        bool hookActive, uint64_t lastFireMs, uint64_t installedMs,
        uint64_t nowMs, uint64_t thresholdMs) {
    if (!hookActive) return GameThreadLiveness::Unknown;
    if (lastFireMs != 0)
        return ((nowMs > lastFireMs ? nowMs - lastFireMs : 0) <= thresholdMs)
                   ? GameThreadLiveness::Responsive : GameThreadLiveness::Stalled;
    // Hook active but never fired. Inside the grace window we still cannot tell;
    // past it, the game thread was already paused when we hooked.
    if (installedMs == 0) return GameThreadLiveness::Unknown;   // active, no install stamp
    return ((nowMs > installedMs ? nowMs - installedMs : 0) <= thresholdMs)
               ? GameThreadLiveness::Unknown
               : GameThreadLiveness::Stalled;
}

/// Unknown counts as RESPONSIVE. This is the gate contract, preserved exactly:
/// Dunste (noclip), Schlacht (see-through) and Wirbel all ask "should I try?", and
/// mapping Unknown to false would mean See-through never traces, the Noclip pawn
/// stays ghosted, and POV silently degrades -- forever, on a game whose hook has
/// not installed yet. DO NOT change this to `== Responsive`.
inline bool IsResponsiveFromLiveness(GameThreadLiveness l) {
    return l != GameThreadLiveness::Stalled;
}

/// The measured verdict, for REPORTS. thresholdMs<=0 uses kStallThresholdMs.
/// Thread-safe.
GameThreadLiveness GetGameThreadLiveness(int32_t thresholdMs = kStallThresholdMs);

// ============================================================
// Calling ProcessEvent OURSELVES without re-entering our own detour
// ============================================================
//
// MinHook patches the PROLOGUE of UObject::ProcessEvent. So any caller of ours
// that resolves the address out of the vtable and calls it lands in
// HookedProcessEvent -- on whatever thread it happened to be running, a pipe lane
// or the Mimic polling thread included. The requests the drain runs are precisely
// the ones a caller judged UNSAFE off the game thread; that is why they were
// queued instead of called directly.
//
// The reachability is not a tight race. An invoke that times out stays queued
// with its own owned parameter copy, deliberately, expecting a later drain -- so
// after one timeout the window is open indefinitely, and a self-issued direct call
// that drained would execute that abandoned stateful UFunction on the wrong thread.
//
// So OUR calls go through the TRAMPOLINE we are holding, as Grausam does for its
// own hooks: a call through it never enters the detour. A fail-open call to an
// OVERRIDE does (its Super::ProcessEvent is the patched address), so it runs under
// the own-PE-call mark instead: CallAddressAsOwnSEH ([A3-ST1-SUPER-DRAIN]).
//
// The ENGINE's worker threads call ProcessEvent too, and no trampoline covers
// them: a drain there would run a queued UFunction (a ToggleDebugCamera, say) into an
// IsInGameThread check [STARK-DRAIN-OFF-GAME-THREAD]. That needs the game thread's
// identity. A guessed identity is a risk of its own -- a gate on the wrong thread
// never drains, which times out every invoke -- so the identity is not a guess
// where UE states it (the thread it names "GameThread"), and where it is a guess
// (the main thread) the install validator gives the gate up when that thread stays
// silent while other threads fire (PickGameThread / KeepGameThreadGate below).

/// Address MinHook actually patched, or 0 if no hook is installed.
uintptr_t HookedAddress();

/// @return true when the original-function trampoline is available to call.
bool HasOriginal();

/// Call the ORIGINAL ProcessEvent through MinHook's trampoline, bypassing our
/// detour entirely, with the same SEH protection the queued path uses.
/// Returns 0 on success, -3 if no trampoline, -4 on an SEH exception.
///
/// Marks the calling thread as "inside our own PE call" for its duration, so a
/// nested dispatch that DOES re-enter the detour is recognised as ours.
[[nodiscard]] int32_t CallOriginalSEH(uintptr_t instance, uintptr_t ufunc, uintptr_t params);

/// True while this thread is inside CallOriginalSEH or CallAddressAsOwnSEH.
bool InOwnPeCall();

/// [A3-ST1-SUPER-DRAIN] Call a resolved ProcessEvent address that is NOT the hooked one -- a class's own
/// override -- with the same SEH protection and the same "inside our own PE call" mark as CallOriginalSEH.
/// An override (every AActor's) calls Super::ProcessEvent, which IS the patched address, so an unmarked
/// call re-entered our detour off the game thread and drained the invoke queue there.
/// Returns 0 on success, -3 on a null address, -4 on an SEH exception.
[[nodiscard]] int32_t CallAddressAsOwnSEH(uintptr_t peAddr, uintptr_t instance, uintptr_t ufunc, uintptr_t params);

/// Should a caller that resolved `resolvedPeAddr` out of an instance's vtable
/// route through the trampoline instead of calling that address directly?
///
/// The `resolvedPeAddr == hookedAddr` term is load-bearing, not belt-and-braces:
/// a class that genuinely OVERRIDES ProcessEvent has a different slot, that slot
/// was never patched, and calling the trampoline for it would silently run the
/// BASE implementation instead of the override. When the two differ we fail open
/// to the caller's own address, which is the correct one.
inline bool ShouldUseTrampoline(uintptr_t resolvedPeAddr,
                                uintptr_t hookedAddr,
                                bool haveOriginal) {
    return haveOriginal && hookedAddr != 0 && resolvedPeAddr == hookedAddr;
}

/// Should HookedProcessEvent drain the queue on this entry?
///
/// `entryIsOurs` is true when this thread is inside our own CallOriginalSEH or
/// CallAddressAsOwnSEH --
/// i.e. the detour was re-entered by a nested dispatch underneath a call WE
/// issued, which is not a game-thread tick and must not drain. This is the
/// shipped gate, not a mirror of it: HookedProcessEventBody calls exactly this.
inline bool ShouldDrainQueue(size_t queueDepth, bool entryIsOurs) {
    return queueDepth != 0 && !entryIsOurs;
}

// ---- [STARK-DRAIN-OFF-GAME-THREAD] Which thread is the game thread ----

/// How the game thread was identified.
enum class GameThreadIdSource : uint8_t { Unknown, Description, MainThread };

/// One of the process's threads, as the identification sees it.
struct ThreadInfo {
    uint32_t tid;
    bool     namedGameThread;   // its OS thread description is "GameThread"
    uint64_t creationTime;      // FILETIME as a 64-bit count; earlier is smaller
};

struct GameThreadPick {
    uint32_t           tid;
    GameThreadIdSource source;
};

/// The game thread among `threads`: the one UE named "GameThread" -- FPlatformProcess::SetupGameThread names the
/// thread FEngineLoop::PreInit has just stored as GGameThreadId -- and failing a name (an engine or a Windows that
/// does not set thread descriptions), the earliest-created thread: GuardedMain's, the main thread PreInit records.
/// Among several named ones (not expected), the earliest-created of them.
inline GameThreadPick PickGameThread(const ThreadInfo* threads, size_t n) {
    GameThreadPick named{ 0, GameThreadIdSource::Unknown }, first{ 0, GameThreadIdSource::Unknown };
    uint64_t namedTime = 0, firstTime = 0;
    for (size_t i = 0; i < n; ++i) {
        const ThreadInfo& t = threads[i];
        if (t.namedGameThread && (named.tid == 0 || t.creationTime < namedTime)) {
            named = { t.tid, GameThreadIdSource::Description };
            namedTime = t.creationTime;
        }
        if (first.tid == 0 || t.creationTime < firstTime) {
            first = { t.tid, GameThreadIdSource::MainThread };
            firstTime = t.creationTime;
        }
    }
    return named.tid != 0 ? named : first;
}

/// Is a hook entry on thread `tid` a game-thread entry, given the identified `gameThreadId`? 0 -- nothing identified,
/// or the gate given up -- counts every entry, as if there were no gate.
inline bool IsGameThreadEntry(uint32_t tid, uint32_t gameThreadId) {
    return gameThreadId == 0 || tid == gameThreadId;
}

/// Should HookedProcessEvent drain the queue on this entry? An engine worker thread calls ProcessEvent too, and a
/// request queued for the game thread must not run there: it leaves the work for the next game-thread entry.
inline bool ShouldDrainQueue(size_t queueDepth, bool entryIsOurs, bool onGameThread) {
    return onGameThread && ShouldDrainQueue(queueDepth, entryIsOurs);
}

/// Does a hook entry count as another thread firing, the install validator's evidence against a main-thread guess?
/// Not an entry under our own call: the window opens inside the invoke that installed the hook, a direct call
/// re-enters the detour on our own thread, and a game thread can make no ProcessEvent call for the whole window.
/// Counted, our own call alone would then give a correct guess up.
inline bool CountsAgainstGameThreadGuess(bool onGameThread, bool entryIsOurs) {
    return !onGameThread && !entryIsOurs;
}

/// After the install validation window: keep the game-thread gate, or give it up? A NAMED game thread is the engine's
/// own GGameThreadId and is kept even when silent -- a paused game thread, where invokes wait as on any paused game.
/// The main-thread GUESS is given up when it stayed silent while other threads fired (CountsAgainstGameThreadGuess):
/// a gate on the wrong thread never drains and times out every invoke, which is worse than the defect it fixes.
/// Nothing fired elsewhere is an idle game, not evidence against the guess.
inline bool KeepGameThreadGate(GameThreadIdSource source, uint64_t gameThreadFires, uint64_t otherThreadFires) {
    switch (source) {
        case GameThreadIdSource::Description: return true;
        case GameThreadIdSource::MainThread:  return gameThreadFires > 0 || otherThreadFires == 0;
        default:                              return false;
    }
}

/// The identified game thread's id; 0 when none is, or the gate was given up. Thread-safe.
uint32_t GameThreadId();

/// How the game thread was identified (Unknown when it is not). Thread-safe.
GameThreadIdSource GameThreadSource();

/// Hook fires on the identified game thread only (GetHookFireCount counts every thread). Thread-safe.
uint64_t GetGameThreadFireCount();

/// Hook fires that count against the game-thread pick, as CountsAgainstGameThreadGuess says. Thread-safe.
uint64_t GetOtherThreadFireCount();

/// The install validator's verdict for the window it just measured: gives the gate up as KeepGameThreadGate says.
void ApplyGameThreadValidation(uint64_t gameThreadFires, uint64_t otherThreadFires);

/// [VND584-01] A queued request its waiter may abandon. A timed-out request normally stays queued and runs later from
/// its own copy of the parameters; for a helper call made from a value that may not outlive the wait -- the object an
/// invoke's caller picked, which the engine call dereferences -- a late run could touch a freed object. Such a request
/// either is already running when its waiter gives up (the waiter then waits it out and takes its result) or never
/// runs. The drain and the waiter race on one compare-exchange out of Queued; whichever moves it first decides.
/// [VND584-05] clang narrows `test dword ptr [reg+disp32], imm32` whose immediate has a single set byte to
/// `test byte ptr [reg+disp32+k], imm8`. Avowed (clang, no Rich header) tests FUNC_Native as `F6 82 B1 00 00 00 04`
/// and the 0x400000 flag as `F6 83 B2 00 00 00 40` -- FunctionFlags at +0xB0 both times -- so the dword patterns
/// never match and every run fell back to the stock version table. The FunctionFlags offset such a body tests, when
/// a FUNC_Native byte test (imm8 0x04 at FunctionFlags+1, within `p1Limit`) and a 0x400000 byte test (imm8 0x40 at
/// FunctionFlags+2, anywhere) both imply the SAME offset; -1 otherwise. One lone `test byte [reg+disp],4` is too
/// common to mean anything; two agreeing on one field are the fingerprint.
inline int NarrowedFlagTestsFunctionFlags(const uint8_t* body, size_t size, size_t p1Limit) {
    // One `test byte ptr [reg+disp32], imm8` ending by `limit`: F6, ModRM mod=10 reg=000 (/0 is TEST), a SIB byte when
    // rm=100, a disp32 whose upper three bytes are 0 (FunctionFlags sits below +0x100), then the imm8. Its disp's low
    // byte, or -1.
    auto testAt = [&](size_t i, uint8_t imm, size_t limit) -> int {
        if (i + 7 > limit || body[i] != 0xF6) return -1;
        const uint8_t modrm = body[i + 1];
        if ((modrm & 0xF8) != 0x80) return -1;
        const size_t d = ((modrm & 7) == 4) ? i + 3 : i + 2;
        if (d + 5 > limit) return -1;
        if (body[d + 1] != 0 || body[d + 2] != 0 || body[d + 3] != 0 || body[d + 4] != imm) return -1;
        return body[d];
    };
    bool highTest[256] = {};
    bool anyHigh = false;
    for (size_t j = 0; j < size; ++j) {
        const int d2 = testAt(j, 0x40, size);
        if (d2 >= 2) { highTest[d2 - 2] = true; anyHigh = true; }
    }
    if (!anyHigh) return -1;
    const size_t lim1 = p1Limit < size ? p1Limit : size;
    for (size_t i = 0; i < lim1; ++i) {
        const int d1 = testAt(i, 0x04, lim1);
        if (d1 >= 1 && highTest[d1 - 1]) return d1 - 1;
    }
    return -1;
}

/// [VND10-A1] The dword tests with FunctionFlags at or past +0x100: Phantom Blade Zero inserts 0x50 bytes into UStruct,
/// so its FUNC_Native test is `test dword ptr [reg+0x100], 0x400`, a disp32 with a non-zero second byte that both dword
/// patterns pin to 0. The FunctionFlags offset when a FUNC_Native test (imm32 0x400, within `p1Limit`) and a 0x400000
/// test (anywhere) name the SAME disp below 0x10000; -1 otherwise. Requiring them to agree makes this stricter than the
/// first pass, whose two patterns may sit on different fields; Frieren runs it only after the first two passes found
/// nothing on any candidate vtable.
inline int WideFlagTestsFunctionFlags(const uint8_t* body, size_t size, size_t p1Limit) {
    // One `test dword ptr [reg+disp32], imm32` ending by `limit`: F7, ModRM mod=10 reg=000 (/0 is TEST), a SIB byte when
    // rm=100, a disp32 below 0x10000, then the imm32. Its disp, or -1.
    auto testAt = [&](size_t i, uint32_t imm, size_t limit) -> int {
        if (i + 10 > limit || body[i] != 0xF7) return -1;
        const uint8_t modrm = body[i + 1];
        if ((modrm & 0xF8) != 0x80) return -1;
        const size_t d = ((modrm & 7) == 4) ? i + 3 : i + 2;
        if (d + 8 > limit) return -1;
        if (body[d + 2] != 0 || body[d + 3] != 0) return -1;
        const uint32_t v = static_cast<uint32_t>(body[d + 4]) | (static_cast<uint32_t>(body[d + 5]) << 8)
                         | (static_cast<uint32_t>(body[d + 6]) << 16) | (static_cast<uint32_t>(body[d + 7]) << 24);
        if (v != imm) return -1;
        return body[d] | (body[d + 1] << 8);
    };
    constexpr int kMaxHigh = 16;
    int high[kMaxHigh];
    int nHigh = 0;
    for (size_t j = 0; j < size && nHigh < kMaxHigh; ++j) {
        const int d = testAt(j, 0x00400000u, size);
        if (d < 0) continue;
        bool seen = false;
        for (int k = 0; k < nHigh; ++k) seen = seen || high[k] == d;
        if (!seen) high[nHigh++] = d;
    }
    if (nHigh == 0) return -1;
    const size_t lim1 = p1Limit < size ? p1Limit : size;
    for (size_t i = 0; i < lim1; ++i) {
        const int d = testAt(i, 0x00000400u, lim1);
        if (d < 0) continue;
        for (int k = 0; k < nHigh; ++k)
            if (high[k] == d) return d;
    }
    return -1;
}

/// [VND10-A1] The ProcessEvent vtable slot from the candidate vtables, in pass order: `firstPasses(vtable)` (the dword
/// patterns, then the byte-narrowed tests) over EVERY vtable first, and only when all of them miss, `widePass(vtable)`
/// (WideFlagTestsFunctionFlags) over every vtable. A binary the first passes answer on any vtable keeps that answer,
/// whatever the wide pass would find on an earlier one. Each returns a slot offset or a value <= 0 for a miss. -1 when
/// both miss everywhere; `outIndex` / `outWide` say which vtable and which pass answered.
template <class FirstPasses, class WidePass>
inline int PickProcessEventSlot(const std::vector<uintptr_t>& vtables, FirstPasses&& firstPasses, WidePass&& widePass,
                                size_t* outIndex = nullptr, bool* outWide = nullptr) {
    if (outIndex) *outIndex = 0;
    if (outWide) *outWide = false;
    for (size_t i = 0; i < vtables.size(); ++i) {
        const int off = firstPasses(vtables[i]);
        if (off > 0) { if (outIndex) *outIndex = i; return off; }
    }
    for (size_t i = 0; i < vtables.size(); ++i) {
        const int off = widePass(vtables[i]);
        if (off > 0) { if (outIndex) *outIndex = i; if (outWide) *outWide = true; return off; }
    }
    return -1;
}

/// [VND13-A1] Is this function body only a return -- `ret`, `rep ret`, `ret imm16`, or one register load, xor or or
/// followed by one -- or no code at all (int3 padding, ud2)? ProcessEvent never is. An empty UObject virtual is: a
/// licensee vtable that inserts or drops virtuals puts one where the version table expects ProcessEvent, and Shipping's
/// identical-COMDAT folding makes every empty virtual one shared stub. A hook on that stub fires constantly, so the
/// install validator's fire count trusts it and every invoke "succeeds" through a `ret`. A body cut short of its
/// `ret` by `size` is not called a stub.
inline bool IsStubFunctionBody(const uint8_t* body, size_t size) {
    if (size == 0) return false;
    auto is = [&](std::initializer_list<int> bytes) {
        if (bytes.size() > size) return false;
        size_t i = 0;
        for (int b : bytes) {
            if (b >= 0 && body[i] != static_cast<uint8_t>(b)) return false;   // -1: any byte (an immediate)
            ++i;
        }
        return true;
    };
    return is({ 0xC3 }) || is({ 0xCC }) || is({ 0xF3, 0xC3 }) || is({ 0xC2, -1, -1 }) || is({ 0x0F, 0x0B })
        || is({ 0x33, 0xC0, 0xC3 }) || is({ 0x31, 0xC0, 0xC3 })        // xor eax,eax
        || is({ 0x32, 0xC0, 0xC3 }) || is({ 0x30, 0xC0, 0xC3 })        // xor al,al
        || is({ 0xB0, -1, 0xC3 })                                      // mov al,imm8
        || is({ 0xB8, -1, -1, -1, -1, 0xC3 })                          // mov eax,imm32
        || is({ 0x83, 0xC8, 0xFF, 0xC3 })                              // or eax,-1
        || is({ 0x48, 0x8B, 0xC1, 0xC3 }) || is({ 0x48, 0x89, 0xC8, 0xC3 })   // mov rax,rcx
        || is({ 0x0F, 0x57, 0xC0, 0xC3 });                             // xorps xmm0,xmm0
}

/// [VND13-A1] The version table's ProcessEvent slot, when the pattern passes found none. `targetAt(off)` is the
/// function address at vtable+off (0 when unreadable); `readAt(addr, buf, n)` reads n bytes there, false when it
/// cannot. The primary when its target is readable and not a stub (IsStubFunctionBody, behind one `jmp rel32` thunk);
/// -1 when it IS a stub, with `outStub` set: the table is wrong for this vtable, and a neighbour would be a blind guess.
/// Only an unreadable primary falls to the first readable non-stub of +8, -8, +16, -16. -1 when nothing qualifies.
template <class TargetAt, class ReadAt>
inline int CheckedVersionTableSlot(int primary, TargetAt&& targetAt, ReadAt&& readAt, bool* outStub = nullptr) {
    if (outStub) *outStub = false;
    enum class Slot { Unreadable, Stub, Usable };
    auto inspect = [&](int off) {
        if (off < 0) return Slot::Unreadable;
        uintptr_t addr = targetAt(off);
        if (!addr) return Slot::Unreadable;
        constexpr size_t kLook = 16;
        uint8_t b[kLook] = {};
        size_t n = readAt(addr, b, kLook) ? kLook : (readAt(addr, b, 1) ? 1 : 0);
        if (n == 0) return Slot::Unreadable;
        if (n == kLook && b[0] == 0xE9) {   // an incremental-link thunk: judge what it jumps to
            int32_t rel = 0;
            memcpy(&rel, b + 1, sizeof(rel));
            addr = addr + 5 + static_cast<intptr_t>(rel);
            uint8_t t[kLook] = {};
            const size_t tn = readAt(addr, t, kLook) ? kLook : (readAt(addr, t, 1) ? 1 : 0);
            if (tn == 0) return Slot::Usable;   // the thunk itself is code; its target unreadable to us
            memcpy(b, t, kLook);
            n = tn;
        }
        return IsStubFunctionBody(b, n) ? Slot::Stub : Slot::Usable;
    };
    const Slot p = inspect(primary);
    if (p == Slot::Usable) return primary;
    if (p == Slot::Stub) { if (outStub) *outStub = true; return -1; }
    for (int d : { 8, -8, 16, -16 })
        if (inspect(primary + d) == Slot::Usable) return primary + d;
    return -1;
}

/// [DBGCAM-OFF-OVER-QUEUED-ON] A request EnqueueInvoke stopped waiting on and left queued, kept by a caller that must
/// know whether it has run since: a STATEFUL toggle reads its state before it fires, and a toggle still queued will
/// flip whatever that read said. Answered from the request's own promise: the drain fulfils it when it runs the
/// request, and Shutdown answers it -7 without running it -- either way nothing is left to flip the state.
/// Not thread-safe: the caller holds its own lock.
class QueuedInvoke {
public:
    void Record(std::shared_future<int32_t> done) { m_done = std::move(done); }
    /// True while a recorded request has not completed. Once it has -- run with any result, or answered without
    /// running -- the record clears itself.
    bool StillQueued() {
        if (!m_done.valid()) return false;
        if (m_done.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return true;
        m_done = {};
        return false;
    }
    /// Whether a request is recorded at all (a completed one is cleared by the next StillQueued).
    bool HasRecord() const { return m_done.valid(); }
private:
    std::shared_future<int32_t> m_done;
};

/// [DBGCAM-OFF-OVER-QUEUED-ON] What a stateful toggle Set answers, sending nothing, while an earlier toggle is still
/// queued or being dispatched. The same direction IS the caller's toggle, already queued: -5, do not re-send. The
/// opposite direction was not sent, and the state it would read predates the queued toggle: -6, send it again once the
/// game responds. A code of its own, so no caller describes it as a queued toggle of its own direction.
constexpr int32_t kToggleBlockedByQueued = -6;
inline int32_t QueuedToggleAnswer(bool queuedWant, bool want) {
    return queuedWant == want ? kInvokeTimedOutStillQueued : kToggleBlockedByQueued;
}

constexpr int32_t kRequestQueued = 0, kRequestRunning = 1, kRequestAbandoned = 2;
inline bool ClaimRequest(std::atomic<int32_t>& state, int32_t to) {
    int32_t expected = kRequestQueued;
    return state.compare_exchange_strong(expected, to, std::memory_order_acq_rel);
}

// ============================================================
// [SHUTDOWN-SEETHRU-WAIT] A queued invoke's wait, cut by a shutdown on a stalled game thread
// ============================================================
// On a stalled game thread only Stark::Shutdown answers a waiter's future -- which UE5_Shutdown reaches after joining
// the workers parked in such waits, so a waiter that watched only its future would hold a CE untick for the rest of
// the invoke timeout before the pipe server even began to stop. The waiter asks between slices whether a shutdown
// makes the rest of its wait pointless. Decisions only, header-inline, so dll_helpers_test drives every branch;
// stark_dispatch_test drives the wait that calls them.

// How often a waiter asks. Short against CE's 5 s executeCodeEx and Fern::Stop's 5 s drain.
constexpr int32_t kInvokeWaitSliceMs = 50;
// How long the game thread must have been quiet before a shutdown cuts a wait: past the liveness threshold, so a short
// hitch does not cost UE5_Shutdown's See-through un-hide, and well inside CE's 5 s.
constexpr int32_t kInvokeShutdownStallMs = 1000;
static_assert(kInvokeShutdownStallMs > kStallThresholdMs, "a shutdown must not cut a wait over a mere liveness hitch");

enum class InvokeWaitEnd : uint8_t { Ready, TimedOut, CutByShutdown };

// Cut only when a shutdown is under way AND the game thread is measured stalled. A live game thread drains within a
// frame, and UE5_Shutdown's See-through OFF needs its un-hides to run; Unknown counts as live, as the gate contract
// says. A stall with no shutdown keeps its full timeout: a caller told -5 may rely on the request running later.
inline bool CutInvokeWait(bool shutdownRequested, GameThreadLiveness l) {
    return shutdownRequested && l == GameThreadLiveness::Stalled;
}

// The waiter's loop. The wait, the clock and the cut check come in as callables so a test drives them with a fake
// clock. An answer that arrived wins over a cut.
template <class WaitSlice, class NowMs, class ShouldCut>
InvokeWaitEnd WaitQueuedInvoke(int32_t timeoutMs, WaitSlice&& waitSlice, NowMs&& nowMs, ShouldCut&& shouldCut) {
    const uint64_t deadline = nowMs() + static_cast<uint64_t>(timeoutMs > 0 ? timeoutMs : 0);
    for (;;) {
        const uint64_t now = nowMs();
        const uint64_t left = deadline > now ? deadline - now : 0;
        const int32_t slice = left < static_cast<uint64_t>(kInvokeWaitSliceMs) ? static_cast<int32_t>(left)
                                                                               : kInvokeWaitSliceMs;
        if (waitSlice(slice)) return InvokeWaitEnd::Ready;
        if (nowMs() >= deadline) return InvokeWaitEnd::TimedOut;
        if (shouldCut()) return InvokeWaitEnd::CutByShutdown;
    }
}

// ============================================================
// ProcessEvent DETECTION lifecycle — pure decision rules
// ([PEHOOKONCE-2026-08-18] / [PEHOOK-2026-08-17])
// ============================================================
//
// The detector itself lives in Frieren.cpp (it needs Aura + Macht). Only the
// DECISIONS live here, header-inline, so dll_helpers_test can ask each one alone.
// Moving a rule into a header is how this repo pins one (working-lessons §2.2).
//
// THREE failure classes, deliberately NOT merged — each has a different remedy:
//
//   1. NOT READY  — no UObject vtable exists to read yet. In proxy mode the DLL
//      starts the pipe server only, so GObjects is unset until a scan runs. This
//      is an EXPECTED state, not an error, and a later scan fixes it by itself.
//      It must therefore leave detection ARMED: stored as the hard failure's -1,
//      it would close every retry path, and one early `pe_profile_start` would
//      poison the hook for the whole process life.
//   2. DETECTION FAILED — candidate vtables existed and neither the pattern scan
//      nor the version table could name a slot. Terminal: retrying reads the same
//      bytes and reaches the same answer.
//   3. INSTALL FAILED — the offset is known and MinHook could not place a
//      trampoline (MH_ERROR_MEMORY_ALLOC). Already retryable on its OWN budget in
//      Frieren (kMaxHookAttempts / kHookRetryCooldownMs) and forced past by
//      UE5_EnsureGameThreadHook. Nothing here touches it.

/// How TryInstallGameThreadHook names an install attempt in its log lines ([MH-PRERESERVE-PROXY]). A forced attempt
/// (a feature being switched on) is not counted against the automatic budget, so printing the automatic counter
/// beside it as "attempt N/M" would read as a second attempt with the same number.
inline std::string DescribeHookAttempt(bool forced, int automaticAttempts, int maxAttempts) {
    const std::string budget = std::to_string(automaticAttempts) + "/" + std::to_string(maxAttempts);
    return forced ? "forced attempt, not counted -- " + budget + " automatic attempt(s) used"
                  : "attempt " + budget;
}

/// Detected ProcessEvent vtable offset sentinels. >=0 is a real byte offset.
/// Exported to the UI through UE5_GetProcessEventOffset, so the two negatives
/// are a wire contract, not private state.
constexpr int kPeOffsetNotDetected = -2;   ///< class 1 — re-armable, retry after a scan
constexpr int kPeOffsetFailed      = -1;   ///< class 2 — terminal for this process

inline bool PeOffsetUsable(int offset)     { return offset >= 0; }
inline bool PeOffsetRetryable(int offset)  { return offset == kPeOffsetNotDetected; }

/// Bound on REAL detection runs (ones that had candidate vtables to look at).
/// A run that found no candidates costs an Aura::GetCount() and returns, so it
/// deliberately spends no budget — otherwise a user who pokes an unscanned
/// process a dozen times would exhaust the budget and re-create the very
/// permanent-failure bug this replaces.
///
/// ⚠ THE COOLDOWN IS WHAT ACTUALLY THROTTLES; this cap is a backstop and is not
/// reachable by today's wiring. Worth stating plainly, because the obvious
/// reading — "without the cap a never-detectable game re-scans forever" — is
/// FALSE: the only outcome that leaves the sentinel re-armed is "no candidate
/// vtables", and that path returns before scanning anything. Every path that does
/// run the expensive scan ends at a usable offset or at kPeOffsetFailed, and both
/// fast-out. So the counter only advances on a validation re-arm, which is itself
/// capped at kMaxPeValidationFailures. Keep the cap anyway: it costs one compare
/// and it is the guard that holds if a future outcome ever leaves the sentinel
/// armed after a scan.
constexpr int      kMaxPeDetectAttempts = 8;
constexpr uint64_t kPeDetectCooldownMs  = 1000;

/// Should a re-detection run right now?
///
/// This is the anti-storm rule. Detection is re-armed on the ordinary invoke
/// path, which a 10 Hz feature worker walks, so without the cooldown an
/// undetectable game would re-probe on every single invoke, forever.
///
/// @param force  a user-initiated attempt (a feature being switched on). Skips
///               the cap and the cooldown for the same reason
///               TryInstallGameThreadHook's `force` does: the user is waiting,
///               and when the offset is already usable this returns false long
///               before any work happens.
inline bool ShouldRetryPeDetection(int currentOffset,
                                   int attemptsSpent,
                                   uint64_t nowMs,
                                   uint64_t lastAttemptMs,
                                   bool force,
                                   int maxAttempts = kMaxPeDetectAttempts,
                                   uint64_t cooldownMs = kPeDetectCooldownMs) {
    if (!PeOffsetRetryable(currentOffset)) return false;   // usable, or terminally failed
    if (force) return true;
    if (attemptsSpent >= maxAttempts) return false;
    if (lastAttemptMs != 0 && nowMs - lastAttemptMs < cooldownMs) return false;
    return true;
}

/// How many post-install validation failures (hook fired 0 times) are absorbed
/// before the offset is declared terminally wrong.
constexpr int kMaxPeValidationFailures = 3;

/// Act on a VALIDATION FAILED verdict, or only report it?
///
/// Only the version-TABLE guess is acted on. That asymmetry is the whole point:
///
///  * A zero fire count has two causes — a mis-detected slot, or a game thread
///    that genuinely did not tick during the window (paused, loading screen,
///    minimised with t.IdleWhenNotForeground). The count alone cannot separate
///    them, so acting on every zero would disable a CORRECT hook on an idle game.
///  * The two causes are not equally likely per detector. The pattern scan
///    fingerprints ProcessEvent's own body, so its slot is evidence from the
///    binary. The version table is a per-version GUESS with no evidence from
///    the binary at all, so a zero there is the likelier sign of a wrong slot.
///
/// So a zero on the pattern path reads as "the game was idle" and the hook is
/// kept; a zero on the table path reads as "the guess was wrong" and is acted on.
inline bool ShouldActOnValidationFailure(bool offsetFromVersionTable) {
    return offsetFromVersionTable;
}

/// What the stored offset must become after a validation failure.
///
/// Re-arming (rather than failing outright) is what lets the idle-game false
/// positive recover by itself: the next invoke re-detects, re-installs — MinHook
/// fast-paths a re-enable at the same address — and re-arms the validator, which
/// passes as soon as the game is ticking. A genuinely wrong slot fails that same
/// loop, which is why the loop is counted and terminal at kMaxPeValidationFailures.
///
/// @param failureCount 1-based count of validation failures seen so far.
/// @return kPeOffsetNotDetected (re-arm), kPeOffsetFailed (give up), or
///         currentOffset unchanged (verdict reported but not acted on).
inline int PeOffsetAfterValidationFailure(bool offsetFromVersionTable,
                                          int currentOffset,
                                          int failureCount,
                                          int maxFailures = kMaxPeValidationFailures) {
    if (!ShouldActOnValidationFailure(offsetFromVersionTable)) return currentOffset;
    if (failureCount >= maxFailures) return kPeOffsetFailed;
    return kPeOffsetNotDetected;
}

} // namespace Stark
