// ============================================================
// Schlacht — シュラハト / Schlacht (「全知者」 — "The Omniscient")
// See-through occluders. Contract: Schlacht.h.
//
// Worker tick (SCHLACHT_TICK_MS): resolve local pawn + camera, trace from the
// camera along the view (LineTraceSingle, game thread via Stark), take the NEAREST hit;
// if it is NOT a Pawn/Character, hide it (SetActorHiddenInGame). The prior
// occluder is restored as the view changes; all hides are undone on disable.
// The nearest occluder by default, more under a pierce depth (SetPierceCount).
// Single-player only.
// ============================================================

#define LOG_CAT "SEETHRU"
#include "Sein.h"
#include "Schlacht.h"
#include "Grimoire.h"
#include "Macht.h"
#include "Aura.h"
#include "Tot.h"     // Tot::MarkBackgroundWorker — see-through worker ignores per-command cancel
#include "Routine.h"   // Routine::RunTickGuarded — a throw out of a thread proc is std::terminate
#include "Ubel.h"
#include "Solitar.h"    // GetActorBool: an actor's own bHidden
#include "Stark.h"      // IsGameThreadResponsive — gate the game-thread invokes

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <exception>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// &GWorld — deref once for UWorld* (defined in Frieren.cpp; same as Dunste/Laufen).
extern uintptr_t g_cachedGWorld;
// Game-thread ProcessEvent invoke (Stark) — LineTraceSingle reads the physics
// scene and SetActorHiddenInGame refreshes render state, both game-thread only.
extern "C" int32_t   UE5_CallProcessEventEx(uintptr_t instance, uintptr_t ufunc,
                                            uintptr_t params, uint32_t size);
// Force the game-thread ProcessEvent hook up (user-initiated, so it retries a
// transient MinHook failure) and report whether it is available.
extern "C" bool      UE5_EnsureGameThreadHook();

namespace {

using namespace Schlacht;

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

// Read a 3-component FVector honouring the reflected struct width
// (12B = 3×float / 24B = 3×double under LWC).
void ReadVec3Buf(const uint8_t* p, int32_t structSize, double out[3]) {
    if (structSize >= 24) {
        for (int i = 0; i < 3; ++i) { double d; std::memcpy(&d, p + i * 8, 8); out[i] = d; }
    } else {
        for (int i = 0; i < 3; ++i) { float f; std::memcpy(&f, p + i * 4, 4); out[i] = static_cast<double>(f); }
    }
}

// Case-insensitive name compare (UFunction / param / field names).
bool IEq(const std::string& a, const char* b) {
    size_t n = std::strlen(b);
    if (a.size() != n) return false;
    for (size_t i = 0; i < n; ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) return false;
    return true;
}

// ---- reflection: find a UFunction / param, marshal a param buffer ----

// Sane upper bound on a UFunction's ParmsSize. Real signatures are tiny (a few
// hundred bytes even for LineTraceSingle's many out-params); 16 KB is far above
// anything legitimate. A freed/reused UFunction during game teardown can read a
// GARBAGE-huge parmsSize, and `std::vector<uint8_t> buf(parmsSize)` would then
// throw std::bad_alloc — which, from the worker thread with no handler, calls
// std::terminate and fail-fasts the whole game (0xC0000409). Rejecting an insane
// size here makes the per-tick invoke a clean no-op instead.
constexpr int32_t kMaxSaneParmsSize = 0x4000;

// Find a UFunction by name, walking class → Super (engine setters live on the
// AActor base, above the concrete pawn/actor class). Public Ubel only.
bool FindFuncByName(uintptr_t classAddr, const char* name, FunctionInfo& out) {
    uintptr_t cls = classAddr;
    for (int guard = 0; cls && guard < 64; ++guard) {
        for (const auto& f : Ubel::WalkFunctions(cls))
            if (IEq(f.name, name)) {
                out = f;
                // Refuse an out-of-range ParmsSize before any caller sizes a buffer
                // by it — a garbage UFunction read during teardown must not bad_alloc.
                if (out.parmsSize < 0 || out.parmsSize > kMaxSaneParmsSize) return false;
                return true;
            }
        uintptr_t super = 0;
        if (!Macht::ReadSafe(cls + static_cast<uintptr_t>(DynOff::USTRUCT_SUPER), super)
            || super == cls)
            break;
        cls = super;
    }
    return false;
}

const FunctionParam* FindParam(const FunctionInfo& fi, const char* name) {
    for (const auto& p : fi.params)
        if (IEq(p.name, name)) return &p;
    return nullptr;
}

const FunctionParam* FindReturnParam(const FunctionInfo& fi) {
    for (const auto& p : fi.params)
        if (p.isReturn) return &p;
    return nullptr;
}

bool ParamFits(const std::vector<uint8_t>& buf, const FunctionParam* p, int32_t need) {
    return p && p->offset >= 0 && p->offset + need <= static_cast<int32_t>(buf.size());
}

void WriteVecParam(std::vector<uint8_t>& buf, const FunctionInfo& fi, const char* name, const double v[3]) {
    const FunctionParam* p = FindParam(fi, name);
    int32_t need = (p && p->size >= 24) ? 24 : 12;
    if (!ParamFits(buf, p, need)) return;
    if (need == 24) { for (int i = 0; i < 3; ++i) { double d = v[i];               std::memcpy(buf.data() + p->offset + i * 8, &d, 8); } }
    else            { for (int i = 0; i < 3; ++i) { float f = static_cast<float>(v[i]); std::memcpy(buf.data() + p->offset + i * 4, &f, 4); } }
}

void WriteByteParam(std::vector<uint8_t>& buf, const FunctionInfo& fi, const char* name, uint8_t b) {
    const FunctionParam* p = FindParam(fi, name);
    if (ParamFits(buf, p, 1)) buf[p->offset] = b;
}

void WriteBoolParam(std::vector<uint8_t>& buf, const FunctionInfo& fi, const char* name, bool v) {
    WriteByteParam(buf, fi, name, v ? 1 : 0);
}

void WritePtrParam(std::vector<uint8_t>& buf, const FunctionInfo& fi, const char* name, uintptr_t ptr) {
    const FunctionParam* p = FindParam(fi, name);
    if (ParamFits(buf, p, static_cast<int32_t>(sizeof(uintptr_t))))
        std::memcpy(buf.data() + p->offset, &ptr, sizeof(uintptr_t));
}

[[nodiscard]] int32_t Invoke(uintptr_t instance, const FunctionInfo& fi, std::vector<uint8_t>& buf) {
    if (buf.empty()) buf.resize(1, 0);
    return UE5_CallProcessEventEx(instance, fi.address,
                                  reinterpret_cast<uintptr_t>(buf.data()),
                                  static_cast<uint32_t>(buf.size()));
}

// Generic no-arg FVector getter (GetCameraLocation) via ProcessEvent.
bool InvokeRetVec(uintptr_t instance, const char* fn, double out[3]) {
    if (!instance) return false;
    FunctionInfo fi;
    if (!FindFuncByName(Ubel::GetClass(instance), fn, fi) || Ubel::ParamBufferSize(fi) == 0) return false;
    const FunctionParam* rv = FindReturnParam(fi);
    if (!rv || rv->offset < 0) return false;
    std::vector<uint8_t> buf(Ubel::ParamBufferSize(fi), 0);
    if (Invoke(instance, fi, buf) != 0) return false;
    int32_t need = (rv->size >= 24) ? 24 : 12;
    if (rv->offset + need > static_cast<int32_t>(buf.size())) return false;
    ReadVec3Buf(buf.data() + rv->offset, rv->size, out);
    return true;
}

// ---- resolution chain (local pawn / PC / camera; same shape as Dunste) ----

uintptr_t ResolveLocalPC(uintptr_t world) {
    if (!world) return 0;
    uintptr_t worldClass = Ubel::GetClass(world);
    int32_t giOff = Ubel::FindFieldOffset(worldClass, "OwningGameInstance",
                                          "GameInstance", nullptr, "ObjectProperty");
    uintptr_t gi = ReadPtrAt(world, giOff);
    if (!gi) return 0;
    uintptr_t giClass = Ubel::GetClass(gi);
    int32_t lpOff = Ubel::FindFieldOffset(giClass, "LocalPlayers", "LocalPlayers",
                                          nullptr, "ArrayProperty");
    if (lpOff < 0) return 0;
    Macht::TArrayView arr;
    if (!Macht::ReadTArray(gi + static_cast<uintptr_t>(lpOff), arr) || arr.Count <= 0) return 0;
    uintptr_t lp = Macht::ReadTArrayElement(arr, 0);
    if (!lp) return 0;
    uintptr_t lpClass = Ubel::GetClass(lp);
    int32_t pcOff = Ubel::FindFieldOffset(lpClass, "PlayerController",
                                          "PlayerController", nullptr, "ObjectProperty");
    return ReadPtrAt(lp, pcOff);
}

// If the local PC is a DebugCameraController, hop to the original gameplay PC.
uintptr_t HopThroughDebugCamera(uintptr_t pc) {
    if (!pc) return pc;
    uintptr_t cls = Ubel::GetClass(pc);
    if (!Aura::ClassDerivesFromAny(cls, {Grimoire::AURA_DEBUGCAM_CLASS})) return pc;
    int32_t origOff = Ubel::FindFieldOffset(cls, "OriginalControllerRef",
                                            "OriginalControllerRef", nullptr, "ObjectProperty");
    uintptr_t orig = ReadPtrAt(pc, origOff);
    return orig ? orig : pc;
}

uintptr_t ResolvePawn(uintptr_t pc) {
    if (!pc) return 0;
    uintptr_t cls = Ubel::GetClass(pc);
    uintptr_t pawn = ReadPtrAt(pc, Ubel::FindFieldOffset(cls, "Pawn"));
    if (pawn) return pawn;
    return ReadPtrAt(pc, Ubel::FindFieldOffset(cls, "AcknowledgedPawn"));
}

// Camera world location + forward unit vector via APlayerCameraManager. We trace
// along the VIEW direction (not camera→pawn) so it works in first-person (camera
// sits at the pawn, so camera→pawn is degenerate) AND third-person.
bool ResolveCameraPose(uintptr_t pc, double outLoc[3], double outFwd[3]) {
    int32_t camOff = Ubel::FindFieldOffset(Ubel::GetClass(pc), "PlayerCameraManager",
                                           "PlayerCameraManager", nullptr, "ObjectProperty");
    uintptr_t cam = ReadPtrAt(pc, camOff);
    if (!cam) return false;
    if (!InvokeRetVec(cam, "GetCameraLocation", outLoc)) return false;
    double rot[3] = {};   // FRotator (Pitch, Yaw, Roll) in degrees
    if (!InvokeRetVec(cam, "GetCameraRotation", rot)) return false;
    const double d2r = 3.14159265358979323846 / 180.0;
    double p = rot[0] * d2r, y = rot[1] * d2r;
    outFwd[0] = std::cos(p) * std::cos(y);   // UE forward = X axis of the rotation
    outFwd[1] = std::cos(p) * std::sin(y);
    outFwd[2] = std::sin(p);
    return true;
}

// ---- hit-actor extraction (the fragile, per-game part — LIVE-VERIFY) ----

// Walk Outer until an AActor turns up. A trace hit is very often reported as the
// PRIMITIVE COMPONENT that was struck, and a component's Outer is the actor that
// owns it — which is what SetActorHiddenInGame needs. Bounded because Outer chains
// end at the package and a corrupt object must not spin the worker.
//
// Returns the input unchanged when it is already an actor, so this costs nothing when
// the read already names the actor.
uintptr_t ResolveToActor(uintptr_t obj) {
    for (int hop = 0; obj && hop < 4; ++hop) {
        uintptr_t cls = Ubel::GetClass(obj);
        if (cls && Aura::ClassDerivesFromAny(cls, {"Actor"})) return obj;
        obj = Ubel::GetOuter(obj);
    }
    return 0;
}

// Pull the hit AActor* out of a returned FHitResult buffer slice. UE4 stores it
// as `Actor` (TWeakObjectPtr — first int32 is the GObjects ObjectIndex, resolved
// via Aura::GetByIndex). UE5 replaced it with `HitObjectHandle`
// (FActorInstanceHandle) whose first member is a weak ref — best-effort read of
// the leading int32 as an ObjectIndex. Returns 0 when it can't be resolved.
uintptr_t ExtractHitActor(const std::vector<uint8_t>& buf, const FunctionParam& outHit) {
    if (outHit.offset < 0) return 0;
    // One-shot layout dump. Which member of FHitResult we read, and at what offset, is
    // the whole question behind [SEETHRUNOOP-2026-08-22]: on UE 5.4 this resolves to a
    // component. Guessing at the struct from the outside is how a fix deletes working
    // code, so the DLL prints what it actually sees, once.
    {
        static bool s_dumped = false;
        if (!s_dumped) {
            s_dumped = true;
            std::string names;
            for (const auto& sf : outHit.structFields) {
                names += sf.name;
                names += "@";
                names += std::to_string(sf.offset);
                names += " ";
            }
            LOG_INFO("SeeThrough: OutHit param off=%d size=%d, %zu struct field(s): %s",
                     outHit.offset, outHit.size, outHit.structFields.size(), names.c_str());
        }
    }
    auto readIndexAt = [&](int32_t sub) -> uintptr_t {
        int32_t at = outHit.offset + sub;
        if (at < 0 || at + 4 > static_cast<int32_t>(buf.size())) return 0;
        int32_t idx = 0;
        std::memcpy(&idx, buf.data() + at, 4);
        if (idx <= 0) return 0;                 // 0/negative = null weak ptr
        return Aura::GetByIndex(idx);
    };
    // Try each candidate member in order and take the first that RESOLVES TO AN
    // ACTOR. One member is not enough: on UE 5.4 the leading int32 of HitObjectHandle
    // resolves to the hit's UStaticMeshComponent, not its owner, which fails
    // InvokeSetHidden's Actor guard, and See-through would hide nothing while
    // reporting success. [SEETHRUNOOP-2026-08-22]
    //
    // `Component` is in the list because in UE 5.4's FHitResult it sits just after
    // HitObjectHandle and its Outer IS the owning actor (HitObjectHandle -> a
    // StaticMeshComponent, whose outer is its StaticMeshActor).
    //
    // ⭐ ResolveToActor is the IDENTITY at hop 0 for anything that is already an
    // AActor, and `Actor` / `HitObjectHandle` are tried first, so a hit whose first
    // member already names the actor resolves exactly as it would from that member.
    static const char* const kCandidates[] = { "Actor", "HitObjectHandle", "Component" };
    for (const char* want : kCandidates)
        for (const auto& sf : outHit.structFields)
            if (IEq(sf.name, want))
                if (uintptr_t a = ResolveToActor(readIndexAt(sf.offset)))
                    return a;
    return 0;
}

// Pull the impact POINT out of a returned FHitResult (ImpactPoint, else Location)
// so the pierce loop can advance the ray start just past this hit.
bool ExtractHitImpactPoint(const std::vector<uint8_t>& buf, const FunctionParam& outHit, double out[3]) {
    const FunctionParam::StructSubField* best = nullptr;
    for (const auto& sf : outHit.structFields) if (IEq(sf.name, "ImpactPoint")) { best = &sf; break; }
    if (!best) for (const auto& sf : outHit.structFields) if (IEq(sf.name, "Location")) { best = &sf; break; }
    if (!best || best->offset < 0 || outHit.offset < 0) return false;
    int32_t need = (best->size >= 24) ? 24 : 12;
    int32_t at = outHit.offset + best->offset;
    if (at + need > static_cast<int32_t>(buf.size())) return false;
    ReadVec3Buf(buf.data() + at, best->size, out);
    return true;
}

// Invoke AActor::SetActorHiddenInGame(hidden) on the game thread. Returns kHideNotAttempted when the setter is cooked
// out or the actor no longer looks like a live Actor, else the invoke's own result (0 = it ran).
[[nodiscard]] int32_t SetHiddenCode(uintptr_t actor, bool hidden) {
    if (!actor) return kHideNotAttempted;
    uintptr_t cls = Ubel::GetClass(actor);
    // Cheap liveness/sanity guard: a freed/garbage actor won't walk to AActor.
    if (!cls || !Aura::ClassDerivesFromAny(cls, {"Actor"})) {
        // ⚠ SAY WHAT WAS REJECTED. Where the object read out of FHitResult is a component
        // (a UStaticMeshComponent) rather than an AActor, this guard rejects EVERY hit and
        // See-through hides nothing at all; the tally then reads zero
        // ([SEETHRUTALLY-2026-08-22]) and this warning names the cause. One-shot: the
        // condition is per-build, not per-tick, and the worker runs at 10 Hz.
        // [SEETHRUNOOP-2026-08-22]
        static bool s_warnedNotActor = false;
        if (!s_warnedNotActor) {
            s_warnedNotActor = true;
            LOG_WARN("SeeThrough: the traced hit is NOT an AActor — class '%s' at 0x%llX. "
                     "Nothing can be hidden on this build; the FHitResult read needs fixing "
                     "[SEETHRUNOOP]. Owner hop: outer='%s'",
                     cls ? Ubel::GetName(cls).c_str() : "<null class>",
                     static_cast<unsigned long long>(actor),
                     Ubel::GetName(Ubel::GetOuter(actor)).c_str());
        }
        return kHideNotAttempted;
    }
    FunctionInfo fi;
    if (!FindFuncByName(cls, "SetActorHiddenInGame", fi)) {
        static bool s_warned = false;   // one-shot: persistent condition, don't spam
        if (!s_warned) { s_warned = true; LOG_WARN("SeeThrough: SetActorHiddenInGame NOT FOUND (cooked out?) — can't hide occluders"); }
        return kHideNotAttempted;
    }
    std::vector<uint8_t> buf((std::max<size_t>)(static_cast<size_t>(Ubel::ParamBufferSize(fi)), size_t{1}), 0);
    WriteBoolParam(buf, fi, "bNewHidden", hidden);
    return Invoke(actor, fi, buf);
}

// The hide path: true when a hide was attempted. One that timed out is still queued and runs later, so it is recorded
// like one that ran.
[[nodiscard]] bool InvokeSetHidden(uintptr_t actor, bool hidden) {
    return SetHiddenCode(actor, hidden) != kHideNotAttempted;
}

// Un-hides each, and returns those an un-hide may have left hidden: attempted but not run (UnhideLeftItHidden). The
// caller puts them back in the record so the next disable or enable un-hides them again. [SHUTDOWN-SEETHRU-WAIT]
std::unordered_set<uintptr_t> RestoreHidden(const std::unordered_set<uintptr_t>& actors) {
    std::unordered_set<uintptr_t> kept;
    for (uintptr_t a : actors)
        if (UnhideLeftItHidden(SetHiddenCode(a, false))) kept.insert(a);
    return kept;
}

// [P1-SEETHRU-NOPRODUCER] Can this build hide ANYTHING? Both producers must exist: KismetSystemLibrary::LineTraceSingle
// (with its OutHit) to find an occluder, and AActor::SetActorHiddenInGame to hide it. Asked at ENABLE, so a build that
// lacks either refuses with STR_ERR_REFLECTION through SetEnabled's return -- which reaches the pipe's state, the
// mailbox result and the CE script alike -- instead of running a worker that hides nothing while the card reads
// "Active -- nothing blocking the view". Two GObjects scans, once per enable, each stopping at its class.
//
// ⚠ Ask the CLASS, by full path -- never Ubel::GetClass() of an instance found by name. A class-name SUBSTRING match
// with a CDO fallback can land on Default__ActorChannel, a UChannel, so FindFuncByName finds nothing and See-through is
// refused as "cooked out" on a build that has SetActorHiddenInGame. [SEETHRU-PROBE-SUBSTRING]
bool ProbeProducers(const char** missing) {
    FunctionInfo fi;
    const uintptr_t kslCls = Aura::FindClassByPath(Grimoire::SCHLACHT_KSL_CLASS_PATH);
    if (!kslCls || !FindFuncByName(kslCls, "LineTraceSingle", fi) || Ubel::ParamBufferSize(fi) == 0
        || !FindParam(fi, "OutHit")) {
        *missing = "KismetSystemLibrary::LineTraceSingle";
        return false;
    }
    const uintptr_t actorCls = Aura::FindClassByPath(Grimoire::SCHLACHT_ACTOR_CLASS_PATH);
    if (!actorCls || !FindFuncByName(actorCls, "SetActorHiddenInGame", fi)) {
        *missing = "AActor::SetActorHiddenInGame";
        return false;
    }
    return true;
}

// Bumped by every SetEnabled(true). CollectOccluders keys its resolved-once
// KismetSystemLibrary cache off it, so a re-enable (or a game that reloaded its
// object pool between enables) re-resolves instead of trusting a stale CDO.
std::atomic<int> s_enableGen{0};

// Trace along the view direction and collect the first `pierceN` NON-Pawn
// occluders. Reuses LineTraceSingle iteratively: after each hit we advance the ray
// start just past the impact point (fwd·STEP) and trace again, so we pierce through
// one surface at a time — no LineTraceMulti / TArray<FHitResult> (which would leak
// the engine-allocated OutHits every tick). Pawns/Characters (and the pawn itself)
// are skipped: kept visible, passed through, and do NOT consume the pierce depth.
// So is an actor the GAME hides: hidden actors keep their collision, and un-hiding it
// later would show what the game meant to stay hidden. `ours` are the ones we hid.
// [SEETHRU-GAME-HIDDEN-2026-12-30]
// `dispatchFailed`: a trace did not run (timed out, cut by a shutdown, no hook). That says nothing about what occludes,
// so it must not read as a miss. [SHUTDOWN-SEETHRU-WAIT]
void CollectOccluders(uintptr_t pawn, const double start0[3], const double fwd[3],
                      const double end[3], int32_t pierceN,
                      const std::unordered_set<uintptr_t>& ours,
                      std::unordered_set<uintptr_t>& out, bool& dispatchFailed) {
    out.clear();
    dispatchFailed = false;

    // The KismetSystemLibrary CDO + LineTraceSingle signature are resolved ONCE
    // per enable, not per tick. `Aura::FindLiveOrDefaultOf` is a full GObjects scan
    // (it only stops early on a live hit, and a function library has none), so
    // resolving per trace would pay one whole-pool scan per trace, plus a class
    // walk each time. A native function-library
    // CDO is rooted for the process lifetime, so caching it is safe; the
    // generation counter re-resolves on the next enable anyway.
    // Only the worker thread reaches here, so the cache itself needs no lock.
    static uintptr_t   s_ksl = 0;
    static FunctionInfo s_lt;
    static int         s_cachedGen = -1;
    int gen = s_enableGen.load(std::memory_order_relaxed);
    if (s_cachedGen != gen) {
        s_ksl = 0;
        s_lt = FunctionInfo{};
        // Derivation-gated, like the probe's class-by-path: the CDO of KismetSystemLibrary ITSELF, never the first
        // object whose class name merely contains it. [SEETHRU-PROBE-SUBSTRING]
        uintptr_t ksl = Aura::FindLiveOrDefaultOf("KismetSystemLibrary");
        if (ksl && FindFuncByName(Ubel::GetClass(ksl), "LineTraceSingle", s_lt)
            && Ubel::ParamBufferSize(s_lt) > 0) {
            s_ksl = ksl;
        } else if (ksl) {
            LOG_WARN("SeeThrough: LineTraceSingle not found (cooked out?) — no occluder detection");
        }
        s_cachedGen = gen;   // cache the FAILURE too: don't rescan 10x/s on a game that lacks it
    }
    if (!s_ksl) return;
    const uintptr_t ksl = s_ksl;
    const FunctionInfo& lt = s_lt;
    const FunctionParam* hr = FindParam(lt, "OutHit");
    if (!hr) return;
    const FunctionParam* rv = FindReturnParam(lt);

    double curStart[3] = { start0[0], start0[1], start0[2] };
    const int32_t maxIters = pierceN + Grimoire::SCHLACHT_MAX_EXTRA_ITERS;
    for (int32_t iter = 0; iter < maxIters && static_cast<int32_t>(out.size()) < pierceN; ++iter) {
        std::vector<uint8_t> buf(Ubel::ParamBufferSize(lt), 0);
        WritePtrParam(buf, lt, "WorldContextObject", pawn);
        WriteVecParam(buf, lt, "Start", curStart);
        WriteVecParam(buf, lt, "End",   end);
        WriteByteParam(buf, lt, "TraceChannel", static_cast<uint8_t>(Grimoire::SCHLACHT_TRACE_CHANNEL));
        WriteBoolParam(buf, lt, "bTraceComplex", false);
        WriteBoolParam(buf, lt, "bIgnoreSelf",   true);
        int32_t r = Invoke(ksl, lt, buf);
        if (r != 0) { dispatchFailed = true; break; }
        bool hit = (r == 0) &&
                   (!rv || rv->offset < 0 || rv->offset >= static_cast<int32_t>(buf.size()) || buf[rv->offset] != 0);
        if (!hit) break;

        uintptr_t actor = ExtractHitActor(buf, *hr);
        double impact[3] = {};
        bool haveImpact = ExtractHitImpactPoint(buf, *hr, impact);
        if (!actor) {
            // Couldn't resolve the hit actor — dump the FHitResult layout ONCE so a
            // game where extraction fails (e.g. an unhandled UE5 HitObjectHandle) can
            // be diagnosed without per-tick spam.
            static bool s_dumped = false;
            if (!s_dumped) {
                s_dumped = true;
                LOG_WARN("SeeThrough: HIT but couldn't extract actor from FHitResult — sub-fields:");
                for (const auto& sf : hr->structFields)
                    LOG_INFO("  FHitResult.%s : %s  @+%d sz=%d", sf.name.c_str(), sf.typeName.c_str(), sf.offset, sf.size);
            }
        } else if (actor != pawn &&
                   !Aura::ClassDerivesFromAny(Ubel::GetClass(actor), {"Pawn", "Character"}) &&
                   (ours.count(actor) || Solitar::GetActorBool(actor, Ubel::GetClass(actor), "bHidden") != 1)) {
            out.insert(actor);   // occluder → hide (the rest skipped + pierced through)
        }
        if (!haveImpact) break;   // can't advance the ray → stop here
        for (int i = 0; i < 3; ++i) curStart[i] = impact[i] + fwd[i] * Grimoire::SCHLACHT_TRACE_STEP;
    }
}

// ---- state + worker ----

struct State {
    bool      active      = false;
    std::unordered_set<uintptr_t> hiddenActors;   // occluders currently hidden
    // [SHUTDOWN-SEETHRU-WAIT] Recorded actors whose last un-hide did not run: it may still, and the actor then shows
    // while recorded hidden. A tick that finds one still occluding hides it again.
    std::unordered_set<uintptr_t> unhideQueued;
    // [SEETHRU-FREED-ACTOR-2026-12-30] Which object each of them is: a level travel destroys them, and the engine gives
    // their memory to other actors. Kept in step by IdentifyRecordLocked, used by DropGoneLocked.
    std::unordered_map<uintptr_t, Routine::OwnerId> identities;
    int32_t   code        = 0;
    bool      hasTarget   = false;
    int32_t   hiddenCount = 0;
    int32_t   pierceCount = Grimoire::SCHLACHT_PIERCE_DEFAULT;  // nearest occluders to hide
    int32_t   state       = -1;  // last enable/disable result (1/0/neg); -1 = poll-only
    bool      restoreAbandoned = false;  // [P1-SEETHRU-GIVEUP] the deferred restore gave up, or none could wait (a shutdown); cleared by SetEnabled
    // Who holds it on ([PIPE-PER-PROCESS-2026-11-06]). Changed only with s_workerMutex AND s_mutex held, so
    // either lock is enough to read it.
    std::vector<uint64_t> owners;
};
State s_state;
std::mutex s_mutex;

// s_mutex held. After a change of the record: an identity for each actor that has none yet, and none for one no longer in it.
void IdentifyRecordLocked() {
    std::erase_if(s_state.identities, [](const auto& i) { return !s_state.hiddenActors.count(i.first); });
    for (uintptr_t a : s_state.hiddenActors)
        if (!s_state.identities.count(a)) s_state.identities.emplace(a, Routine::IdentifyOwner(a));
}

// s_mutex held. Before the record is used: drops an actor that was destroyed, with whatever has its address now. Nothing
// may be called on it, and what stands there is not ours to show.
void DropGoneLocked() {
    IdentifyRecordLocked();
    const size_t dropped = std::erase_if(s_state.hiddenActors, [](uintptr_t a) {
        return !Routine::StillExists(s_state.identities.at(a));
    });
    if (!dropped) return;
    std::erase_if(s_state.unhideQueued, [](uintptr_t a) { return !s_state.hiddenActors.count(a); });
    IdentifyRecordLocked();
    s_state.hiddenCount = static_cast<int32_t>(s_state.hiddenActors.size());
    LOG_INFO("SeeThrough: %zu hidden actor(s) no longer exist (a level change?) - dropped", dropped);
}

// s_mutex held. What a restore's un-hides left hidden (RestoreHidden) goes back in the record, marked as un-hides that
// may still run. [SHUTDOWN-SEETHRU-WAIT]
void RecordUnhideLeftoversLocked(const std::unordered_set<uintptr_t>& kept) {
    s_state.hiddenActors.insert(kept.begin(), kept.end());
    s_state.unhideQueued.insert(kept.begin(), kept.end());
    IdentifyRecordLocked();
    s_state.hiddenCount = static_cast<int32_t>(s_state.hiddenActors.size());
}

Routine::SafeThread       s_worker;   // detaches at process exit, never terminates
std::mutex        s_workerMutex;
std::atomic<bool> s_workerStop{false};

void SetCode(int32_t code, bool hasTarget) {
    std::lock_guard<std::mutex> lk(s_mutex);
    s_state.code = code;
    s_state.hasTarget = hasTarget;
    // Transient resolution failures leave the currently-hidden set as-is.
    s_state.hiddenCount = static_cast<int32_t>(s_state.hiddenActors.size());
}

// One resolution+trace+apply cycle. All game-thread invokes run here (the worker
// only calls Tick when active) — never under s_mutex (they block on the game
// thread up to the invoke timeout).
void Tick() {
    // Resolution failures (menu / loading / not-scanned) are normal and frequent —
    // record the code for the UI (GetStatus / hasTarget), no logging.
    if (!Stark::IsGameThreadResponsive()) { SetCode(STR_OK, false); return; }
    uintptr_t world = DerefWorld();
    if (!world) { SetCode(STR_ERR_NOT_INIT, false); return; }
    uintptr_t pc = ResolveLocalPC(world);
    if (!pc)    { SetCode(STR_ERR_NO_PAWN, false); return; }
    pc = HopThroughDebugCamera(pc);
    uintptr_t pawn = ResolvePawn(pc);
    if (!pawn)  { SetCode(STR_ERR_NO_PAWN, false); return; }
    double camLoc[3] = {}, fwd[3] = {};
    if (!ResolveCameraPose(pc, camLoc, fwd)) { SetCode(STR_ERR_NO_CAMERA, false); return; }
    const double D = Grimoire::SCHLACHT_TRACE_DIST;
    double end[3] = { camLoc[0] + fwd[0] * D, camLoc[1] + fwd[1] * D, camLoc[2] + fwd[2] * D };

    int32_t pierceN;
    std::unordered_set<uintptr_t> ours;
    { std::lock_guard<std::mutex> lk(s_mutex); DropGoneLocked(); pierceN = s_state.pierceCount; ours = s_state.hiddenActors; }

    std::unordered_set<uintptr_t> desired;
    bool dispatchFailed = false;
    CollectOccluders(pawn, camLoc, fwd, end, pierceN, ours, desired, dispatchFailed);
    // A trace that did not run, or a stop under way: leave the record as it is. The diff would un-hide and drop every
    // recorded actor, and the disabler decides what happens to them. [SHUTDOWN-SEETHRU-WAIT]
    if (!ShouldApplyOccluderDiff(dispatchFailed, s_workerStop.load())) { SetCode(STR_OK, false); return; }

    // Diff against the currently-hidden set: un-hide those no longer occluding, hide
    // the newly-occluding ones. Nothing to do (and nothing logged) when unchanged.
    //
    // ⚠ RECORD WHAT WAS APPLIED, NOT WHAT WAS INTENDED. `InvokeSetHidden` returns
    // false when the object is not an AActor (its own ClassDerivesFromAny guard) or
    // when SetActorHiddenInGame is cooked out. Recording `desired` wholesale would make
    // `hiddenActors`, `hiddenCount`, the pipe's `hidden_count`, the UI's "Active —
    // hiding the occluder in front of your character" and the log's "disabled (N
    // restored)" all report INTENT: a complete no-op that every channel says is working.
    // [SEETHRUTALLY-2026-08-22]; why a COMPONENT can arrive here at all is
    // [SEETHRUNOOP-2026-08-22].
    std::unordered_set<uintptr_t> old, mayStillUnhide;
    { std::lock_guard<std::mutex> lk(s_mutex); old = s_state.hiddenActors; mayStillUnhide = s_state.unhideQueued; }

    // Still occluding: kept, and we know it took -- unless its last un-hide did not run and may still, then it is hidden
    // again (RehideOnTick). No longer occluding: un-hidden, and dropped unless that un-hide did not run (RestoreHidden).
    // One never attempted drops too: the actor died or the setter went away.
    std::unordered_set<uintptr_t> applied, gone;
    for (uintptr_t a : old) {
        const bool occluding = desired.count(a) != 0;
        if (RehideOnTick(occluding, mayStillUnhide.count(a) != 0)) {
            if (InvokeSetHidden(a, true)) applied.insert(a);
        } else if (occluding) {
            applied.insert(a);
        } else {
            gone.insert(a);
        }
    }
    const std::unordered_set<uintptr_t> kept = RestoreHidden(gone);
    applied.insert(kept.begin(), kept.end());
    for (uintptr_t a : desired)
        if (!old.count(a) && InvokeSetHidden(a, true))
            applied.insert(a);

    std::lock_guard<std::mutex> lk(s_mutex);
    KeepAddedDuringTick(applied, s_state.hiddenActors, old);
    s_state.hiddenActors = std::move(applied);
    s_state.unhideQueued = kept;
    IdentifyRecordLocked();
    s_state.code = STR_OK;
    s_state.hasTarget = true;
    s_state.hiddenCount = static_cast<int32_t>(s_state.hiddenActors.size());
}

void WorkerLoop() {
    Tot::MarkBackgroundWorker();   // ignore per-command cancel; abort only on shutdown
    LOG_INFO("SeeThrough: worker started (%d ms tick)", Grimoire::SCHLACHT_TICK_MS);
    bool warnedThrow = false;
    while (!s_workerStop.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(Grimoire::SCHLACHT_TICK_MS));
        if (s_workerStop.load()) break;
        // [RESCAN-DECOY-REINIT] As Routine::ReassertLoop: no tick while an init or an apply_rescan settles the object
        // array and the offsets.
        if (g_initInProgress.load(std::memory_order_acquire)) continue;
        bool active;
        { std::lock_guard<std::mutex> lk(s_mutex); active = s_state.active; }
        if (!active) continue;
        // Safety net: a Tick reads live game state and dispatches game-thread invokes.
        // During the game's own shutdown that state churns/frees, so a read or an
        // allocation can throw. An exception escaping the thread entry is std::terminate
        // (0xC0000409) — the See-through-then-close-game crash. Swallow + skip the tick;
        // the next one re-resolves. (Note: an uncatchable __fastfail like a GS-cookie
        // failure would still bypass this, which is why parmsSize is bounded above.)
        try {
            Tick();
        } catch (const std::exception& e) {
            if (!warnedThrow) { warnedThrow = true; LOG_WARN("SeeThrough: tick threw (%s) — skipping (game tearing down?)", e.what()); }
        } catch (...) {
            if (!warnedThrow) { warnedThrow = true; LOG_WARN("SeeThrough: tick threw (unknown) — skipping (game tearing down?)"); }
        }
    }
    LOG_INFO("SeeThrough: worker stopped");
}

void StartWorkerLocked() {
    if (Tot::ShutdownRequested()) return;   // don't (re)spawn during the shutdown window
    if (s_worker.joinable()) return;
    s_workerStop.store(false);
    s_worker = std::thread(WorkerLoop);
}
void StopWorkerLocked() {
    if (!s_worker.joinable()) return;
    s_workerStop.store(true);
    s_worker.join();   // s_mutex must NOT be held here (the worker locks it per tick)
}

// ---- deferred restore (leftover hidden actors) ----
//
// A disable while the game thread is paused CANNOT un-hide, and that is the
// COMMON case, not an edge one: IsGameThreadResponsive is driven by ProcessEvent
// fire times and UE throttles a backgrounded window — so clicking in the UI to
// switch See-through off (or to disconnect) is itself what pauses the thread.
// Left alone, a disconnect leaves an actor invisible with the user's only
// recovery being "reconnect and toggle the feature twice".
//
// So instead of leaving the record for a hypothetical later enable, poll for the
// game thread to come back and restore the moment it does — which is the instant
// the user clicks back into the game, i.e. exactly when they would notice.
Routine::SafeThread       s_pendingWorker;   // detaches at process exit, never terminates
std::atomic<bool> s_pendingStop{false};
std::atomic<bool> s_pendingRunning{false};

void PendingRestoreLoop() {
    Tot::MarkBackgroundWorker();   // shutdown-only cancel, like every re-assert worker
    LOG_INFO("SeeThrough: waiting for the game thread to resume so the leftover "
             "hidden actor(s) can be restored");
    int waited = 0;
    bool warnedThrow = false;
    bool done = false;
    while (!done) {
        std::this_thread::sleep_for(
            std::chrono::milliseconds(Grimoire::PENDING_RESTORE_TICK_MS));
        waited += Grimoire::PENDING_RESTORE_TICK_MS;
        if (s_pendingStop.load() || Tot::ShutdownRequested()) break;

        // This loop can run for up to 5 minutes and it walks reflection + dispatches
        // game-thread invokes the whole time, so it outlives a game the user simply
        // closes — Tot::ShutdownRequested() is NOT set on a plain game exit. A throw
        // escaping a thread entry is std::terminate (0xC0000409).
        Routine::RunTickGuarded("SeeThrough", warnedThrow, [&] {
            // Re-enabled, or someone else already restored: nothing left to do.
            // The exit is decided from the record under s_mutex, and the running flag cleared in the same section: an
            // adoption (AdoptLeftovers) lands before it, and a pass takes it, or after it, and starts a restore of its
            // own.
            bool nothingToDo;
            { std::lock_guard<std::mutex> lk(s_mutex);
              if (!s_state.active) DropGoneLocked();
              nothingToDo = s_state.active || s_state.hiddenActors.empty();
              if (nothingToDo) s_pendingRunning.store(false); }
            if (nothingToDo) { done = true; return; }

            if (!Stark::IsGameThreadResponsive()) {
                if (waited >= Grimoire::PENDING_RESTORE_MAX_MS) {
                    LOG_WARN("SeeThrough: gave up waiting for the game thread (%d s) — any "
                             "leftover hidden actor(s) stay hidden until See-through is "
                             "enabled and disabled again with the game running",
                             Grimoire::PENDING_RESTORE_MAX_MS / 1000);
                    // [P1-SEETHRU-GIVEUP] ...and say so on the status, not only in the log: the card still promised
                    // "click back into the game and they reappear".
                    { std::lock_guard<std::mutex> lk(s_mutex); s_state.restoreAbandoned = true;
                      s_pendingRunning.store(false); }
                    done = true;
                }
                return;
            }

            std::unordered_set<uintptr_t> restore;
            { std::lock_guard<std::mutex> lk(s_mutex);
              restore = std::move(s_state.hiddenActors);
              s_state.hiddenActors.clear(); s_state.unhideQueued.clear();
              s_state.hiddenCount = 0; }
            // An un-hide that did not run (the game thread stalled again) goes back in the record, and this loop
            // waits for the game thread once more. [SHUTDOWN-SEETHRU-WAIT]
            const std::unordered_set<uintptr_t> kept = RestoreHidden(restore);
            size_t left = 0;
            {
                std::lock_guard<std::mutex> lk(s_mutex);
                RecordUnhideLeftoversLocked(kept);
                // From the record, not from this pass: actors adopted while it ran are in it now.
                done = s_state.active || s_state.hiddenActors.empty();
                left = s_state.hiddenActors.size();
                if (done) s_pendingRunning.store(false);
            }
            LOG_INFO("SeeThrough: game thread resumed after %d ms — restored %zu "
                     "leftover hidden actor(s), %zu still hidden", waited, restore.size() - kept.size(), left);
            // A responsive game whose un-hide keeps failing. Only this pass's own failures count: actors adopted while it
            // ran were never tried, and the next tick tries them.
            if (!done && !kept.empty() && waited >= Grimoire::PENDING_RESTORE_MAX_MS) {
                LOG_WARN("SeeThrough: gave up restoring %zu hidden actor(s) after %d s — they stay hidden until "
                         "See-through is enabled and disabled again", kept.size(), Grimoire::PENDING_RESTORE_MAX_MS / 1000);
                { std::lock_guard<std::mutex> lk(s_mutex); s_state.restoreAbandoned = true;
                  s_pendingRunning.store(false); }
                done = true;
            }
        });
    }
    // A shutdown ended the wait with actors still hidden. The teardown's own OFF re-decides, but only once it gets
    // here: until then, say that no restore is waiting. A stop from ApplyLocked re-decides itself.
    // [SHUTDOWN-SEETHRU-WAIT]
    if (!s_pendingStop.load() && Tot::ShutdownRequested()) {
        size_t left;
        { std::lock_guard<std::mutex> lk(s_mutex);
          left = s_state.hiddenActors.size();
          if (left && !s_state.active) s_state.restoreAbandoned = true; }
        if (left) LOG_WARN("SeeThrough: a shutdown ended the deferred restore with %zu actor(s) still hidden — the next "
                           "See-through ON restores them", left);
    }
    s_pendingRunning.store(false);
}

// True when a deferred restore is waiting, already or now. False under a shutdown, which starts no thread nothing would
// join: the caller then says no restore is waiting.
bool StartPendingLocked() {   // s_workerMutex held
    if (s_pendingRunning.load()) return true;                // already waiting
    if (s_pendingWorker.joinable()) s_pendingWorker.join();  // reap a finished one
    if (Tot::ShutdownRequested()) return false;              // no spawn in the shutdown window
    // A restore waits now, for the whole record: an earlier "gave up" no longer holds.
    { std::lock_guard<std::mutex> lk(s_mutex); s_state.restoreAbandoned = false; }
    s_pendingStop.store(false);
    s_pendingRunning.store(true);
    s_pendingWorker = std::thread(PendingRestoreLoop);
    return true;
}
void StopPendingLocked() {    // s_workerMutex held; never called FROM the worker
    if (!s_pendingWorker.joinable()) return;
    s_pendingStop.store(true);
    s_pendingWorker.join();
}

} // anonymous namespace

namespace Schlacht {

// The switch itself, s_workerMutex held. SetEnabled and Release decide whether to flip it and who holds it.
static int32_t ApplyLocked(bool enable) {
    // Either direction supersedes a deferred restore: enable recovers the leftover
    // itself, and a fresh disable re-decides. Joined here so only one path ever
    // owns hiddenActors.
    StopPendingLocked();
    { std::lock_guard<std::mutex> lk(s_mutex); s_state.restoreAbandoned = false; }   // either direction re-decides
    if (enable) {
        // Recover any actors left hidden by a prior stalled disable. Only pull the
        // leftover OUT of hiddenActors when we can actually un-hide it now (game thread
        // responsive); if it's still unresponsive, LEAVE the set intact so the worker
        // inherits it and its first live tick's diff un-hides anything no longer
        // occluding — moving+clearing it here without un-hiding would orphan those
        // actors (they'd stay SetActorHiddenInGame with nothing tracking them).
        // The worker's whole job is invoking LineTraceSingle ~10x/s. Those invokes
        // are refused when the game-thread hook is down (the direct-call fallback
        // off the game thread is the historic crash shape), so a worker started
        // now would tick uselessly. Force one hook attempt — this is a
        // user-initiated enable, so a transient MinHook failure gets retried — and
        // decline loudly if it still isn't up, rather than pretending to work.
        if (!UE5_EnsureGameThreadHook()) {
            std::lock_guard<std::mutex> lk(s_mutex);
            s_state.code  = STR_ERR_NO_HOOK;
            s_state.state = STR_ERR_NO_HOOK;
            LOG_WARN("SeeThrough: refusing to enable — game-thread hook unavailable "
                     "(the tracing invokes would have to run off the game thread)");
            return STR_ERR_NO_HOOK;
        }

        // [P1-SEETHRU-NOPRODUCER] Refuse a build that cannot hide anything, BEFORE a worker starts. The per-hit case (a
        // hit that resolves to no actor) is per-tick and stays with its one-shot warning in CollectOccluders.
        {
            std::lock_guard<std::mutex> lk(s_mutex);
            if (s_state.active) return 1;   // already on: nothing to probe
        }
        const char* missing = "";
        if (!ProbeProducers(&missing)) {
            std::lock_guard<std::mutex> lk(s_mutex);
            s_state.code  = STR_ERR_REFLECTION;
            s_state.state = STR_ERR_REFLECTION;
            LOG_WARN("SeeThrough: refusing to enable — %s not found (cooked out?), so nothing could be hidden",
                     missing);
            return STR_ERR_REFLECTION;
        }

        bool responsive = Stark::IsGameThreadResponsive();
        std::unordered_set<uintptr_t> leftover;
        {
            std::lock_guard<std::mutex> lk(s_mutex);
            if (s_state.active) return 1;   // already on
            if (responsive) {
                DropGoneLocked();
                leftover = std::move(s_state.hiddenActors);
                s_state.hiddenActors.clear(); s_state.unhideQueued.clear();
            }
        }
        // One whose un-hide did not run stays recorded: the worker inherits it, as it inherits an unresponsive leftover.
        const std::unordered_set<uintptr_t> stillHidden = RestoreHidden(leftover);
        int32_t n;
        {
            std::lock_guard<std::mutex> lk(s_mutex);
            RecordUnhideLeftoversLocked(stillHidden);
            n = s_state.pierceCount;
            s_state.active = true;
            s_state.hiddenCount = static_cast<int32_t>(s_state.hiddenActors.size());
            s_state.code = STR_OK;
            s_state.state = 1;
        }
        // Invalidate CollectOccluders' resolved-once KismetSystemLibrary cache
        // before the worker's first tick reads it.
        s_enableGen.fetch_add(1, std::memory_order_relaxed);
        StartWorkerLocked();   // s_workerMutex held, s_mutex released
        LOG_INFO("SeeThrough: enabled (pierce=%d)", n);
        return 1;
    }
    // Disable. Early-out when there is genuinely nothing to undo (not running, nothing
    // hidden) so blind disconnect/shutdown callers don't spam or probe.
    {
        std::lock_guard<std::mutex> lk(s_mutex);
        if (!s_state.active && s_state.hiddenActors.empty()) return 0;
        s_state.active = false;
        s_state.state = 0;
        s_state.hasTarget = false;
    }
    // Quiesce the worker BEFORE snapshotting the hidden set — otherwise an in-flight
    // Tick could repopulate hiddenActors AFTER we restore it, orphaning those actors
    // on the next enable. Join first, THEN restore.
    StopWorkerLocked();        // join with s_mutex released
    if (Stark::IsGameThreadResponsive()) {
        std::unordered_set<uintptr_t> restore;
        {
            std::lock_guard<std::mutex> lk(s_mutex);
            DropGoneLocked();
            restore = std::move(s_state.hiddenActors);
            s_state.hiddenActors.clear(); s_state.unhideQueued.clear();
            s_state.hiddenCount = 0;
        }
        // An un-hide that did not run (a hitch, or a shutdown cutting its wait) keeps its actor: the record survives, and
        // a deferred restore retries it. [SHUTDOWN-SEETHRU-WAIT]
        const std::unordered_set<uintptr_t> kept = RestoreHidden(restore);
        { std::lock_guard<std::mutex> lk(s_mutex); RecordUnhideLeftoversLocked(kept); }
        if (kept.empty()) {
            LOG_INFO("SeeThrough: disabled (%zu restored)", restore.size());
        } else if (StartPendingLocked()) {
            LOG_WARN("SeeThrough: disabled (%zu restored); %zu un-hide(s) did not run — waiting for the game thread to "
                     "restore them", restore.size() - kept.size(), kept.size());
        } else {
            { std::lock_guard<std::mutex> lk(s_mutex); s_state.restoreAbandoned = true; }
            LOG_WARN("SeeThrough: disabled (%zu restored); %zu un-hide(s) did not run and a shutdown is under way, so "
                     "no restore waits — the next See-through ON restores them", restore.size() - kept.size(),
                     kept.size());
        }
    } else {
        // Game thread unresponsive (paused / backgrounded) → we can't un-hide now.
        // KEEP the record so the next enable (when responsive) restores them, rather
        // than discarding it and leaving the actors hidden with nothing tracking.
        size_t kept;
        {
            std::lock_guard<std::mutex> lk(s_mutex);
            kept = s_state.hiddenActors.size();
            s_state.hiddenCount = static_cast<int32_t>(kept);
        }
        // A shutdown starts no deferred restore: say so, rather than promise one that is not waiting.
        if (kept == 0) {
            LOG_INFO("SeeThrough: disabled (nothing hidden)");
        } else if (StartPendingLocked()) {
            LOG_WARN("SeeThrough: disabled but %zu actor(s) remain hidden (game thread unresponsive) "
                     "— waiting for it to resume to restore them", kept);
        } else {
            { std::lock_guard<std::mutex> lk(s_mutex); s_state.restoreAbandoned = true; }
            LOG_WARN("SeeThrough: disabled but %zu actor(s) remain hidden (game thread unresponsive) and a shutdown is "
                     "under way, so no restore waits — the next See-through ON restores them", kept);
        }
    }
    return 0;
}

int32_t TakeLeftovers(uint64_t* out, int32_t cap) {
    if (!out || cap <= 0) return 0;
    std::lock_guard<std::mutex> lk(s_mutex);
    if (s_state.active) return 0;
    DropGoneLocked();
    const int32_t n = TakeHiddenRecord(s_state.hiddenActors, s_state.unhideQueued, out, cap);
    s_state.hiddenCount = static_cast<int32_t>(s_state.hiddenActors.size());
    if (s_state.hiddenActors.empty()) s_state.restoreAbandoned = false;
    return n;
}

void AdoptLeftovers(const uint64_t* actors, int32_t n) {
    if (!actors || n <= 0) return;
    // s_workerMutex before s_mutex, as SetEnabled takes them: the deferred restore is started under the first.
    std::lock_guard<std::mutex> wk(s_workerMutex);
    bool active;
    {
        std::lock_guard<std::mutex> lk(s_mutex);
        for (int32_t i = 0; i < n; ++i)
            if (actors[i]) s_state.hiddenActors.insert(static_cast<uintptr_t>(actors[i]));
        IdentifyRecordLocked();
        s_state.hiddenCount = static_cast<int32_t>(s_state.hiddenActors.size());
        active = s_state.active;
    }
    // Off: this copy's deferred restore un-hides them once the game thread answers, as after an OFF that could not
    // finish, so the card's texts are true for them too. "Gave up" only when no restore can wait -- a shutdown. On:
    // the worker's next tick un-hides those no longer in the way.
    if (!active && !StartPendingLocked()) {
        std::lock_guard<std::mutex> lk(s_mutex);
        s_state.restoreAbandoned = true;
    }
}

int32_t SetEnabled(bool enable, uint64_t owner) {
    // lock order: s_workerMutex (outer) → s_mutex (inner).
    std::lock_guard<std::mutex> wlk(s_workerMutex);
    // No worker starts during a shutdown: an ON would be listed, hide nothing, and answer "already on" to every ON after
    // a restart. [REENABLE-HOLDS-NO-WORKER-2026-12-22]
    if (enable && Routine::RefusedByShutdown("SeeThrough")) return STR_ERR_NOT_INIT;
    if (!enable) {
        std::lock_guard<std::mutex> lk(s_mutex);
        s_state.owners.clear();   // an explicit OFF means off, whoever else had turned it on
    }
    const int32_t rc = ApplyLocked(enable);
    if (enable && rc == 1) {
        std::lock_guard<std::mutex> lk(s_mutex);
        ClaimOwner(s_state.owners, owner);
    }
    return rc;
}

OwnerRelease Release(uint64_t owner, const std::function<bool(uint64_t)>& stillLive) {
    // Claims change only under s_workerMutex, so what is read below holds until this returns.
    std::lock_guard<std::mutex> wlk(s_workerMutex);
    {
        std::lock_guard<std::mutex> lk(s_mutex);
        if (std::find(s_state.owners.begin(), s_state.owners.end(), owner) == s_state.owners.end())
            return OwnerRelease::NotHeld;
    }
    // Asked outside s_mutex: the pipe's answer takes its registry lock, and the worker's ticks wait on s_mutex.
    const bool live = stillLive && stillLive(owner);
    OwnerRelease r;
    size_t left;
    {
        std::lock_guard<std::mutex> lk(s_mutex);
        r = ReleaseOwner(s_state.owners, owner, live);
        left = s_state.owners.size();
    }
    if (r == OwnerRelease::TurnOff) {
        LOG_INFO("SeeThrough: its last holder left -- turning it off");
        ApplyLocked(false);
    } else if (!live) {
        LOG_INFO("SeeThrough: a holder left; %zu still hold it on", left);
    }
    return r;
}

void SetPierceCount(int32_t count) {
    if (count < 1) count = 1;
    if (count > Grimoire::SCHLACHT_PIERCE_MAX) count = Grimoire::SCHLACHT_PIERCE_MAX;
    std::lock_guard<std::mutex> lk(s_mutex);
    s_state.pierceCount = count;
}

int32_t GetStatus(SeeThroughStatus& out, uint64_t caller) {
    std::lock_guard<std::mutex> lk(s_mutex);
    out.code        = s_state.code;
    out.active      = s_state.active;
    out.hasTarget   = s_state.hasTarget;
    out.hiddenCount = s_state.hiddenCount;
    out.pierceCount = s_state.pierceCount;
    out.state       = s_state.state;
    out.restorePending   = s_pendingRunning.load();   // [P1-SEETHRU-GIVEUP]
    out.restoreAbandoned = s_state.restoreAbandoned;
    out.claims    = static_cast<int32_t>(s_state.owners.size());
    out.ceClaimed = std::find(s_state.owners.begin(), s_state.owners.end(), kOwnerCe) != s_state.owners.end();
    out.callerClaimed = HasOwner(s_state.owners, caller);
    // Under the same lock as hiddenCount, so a caller can never see a count that
    // disagrees with the list it came with.
    out.hiddenActors.assign(s_state.hiddenActors.begin(), s_state.hiddenActors.end());
    return s_state.code;
}

bool IsActive() {
    std::lock_guard<std::mutex> lk(s_mutex);
    return s_state.active;
}

void StopWorker() {
    std::lock_guard<std::mutex> lk(s_workerMutex);
    StopPendingLocked();
    StopWorkerLocked();
}

} // namespace Schlacht
