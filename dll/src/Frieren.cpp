// ============================================================
// Frieren — 芙莉蓮, 葬送のフリーレン (主角 — Protagonist)
// ExportAPI: 66 C ABI exports for CE Lua bridge
// ============================================================

#include "Frieren.h"
#define LOG_CAT "INIT"
#include "Sein.h"
#include "BuildStamp.h"
#include "Grimoire.h"
#include "Macht.h"
#include "Genau.h"
#include "Flamme.h"
#include "Aura.h"
#include "Serie.h"
#include "Ubel.h"
#include "Fern.h"
#include "Stark.h"
#include "Mimic.h"
#include "Wirbel.h"
#include "Solitar.h"
#include "Laufen.h"
#include "Hemmung.h"
#include "Solide.h"
#include "Dunste.h"
#include "Schlacht.h"
#include "Grausam.h"  // Grausam::SetForegroundLock — soft-disable the foreground lock on shutdown
#include "Tot.h"     // Tot::RequestShutdown — enter the shutdown window before joining workers
#include "Routine.h" // Routine::SafeThread — the pipe-claim watcher
#include "Utf8Helpers.h"
#include "Voll.h"    // Voll::DecideStart — who owns the pipe at startup (RELAUNCHPIPE)
#include "Land.h"    // Land: a later copy of the dumper in this process takes over [DUMPER-SECOND-COPY-AUTOSTART]

#include <string>
#include <cstring>
#include <mutex>
#include <atomic>
#include <algorithm>
#include <thread>
#include <chrono>
#include <vector>

// Global cached state (also accessed by PipeServer)
uintptr_t   g_cachedGObjects        = 0;
uintptr_t   g_cachedGNames          = 0;
uintptr_t   g_cachedGWorld          = 0;
uintptr_t   g_cachedSparseDelegates = 0;  // FSparseDelegateStorage::SparseDelegates (UE 5.0+, optional)
uint32_t    g_cachedUEVersion = 0;
bool        g_cachedVersionDetected = true;  // false if UE version detection failed (PE + memory scan)
bool        g_cachedIsUserOverride  = false; // true = the version in force is the user's override (persisted, or cleared with Auto pending)
bool        g_cachedIsLowConfidence = false; // true = Tier 3 bare-pattern OR publisher-bias fallback
// [RESCAN-DECOY-REINIT] The version and its confidence before the structural ladder climbed them: what a GObjects
// replacement re-probes and climbs from, since the ladder only raises and may have raised from a decoy's item layout.
uint32_t    g_cachedPreLadderUEVersion    = 0;
bool        g_cachedPreLadderLowConfidence = false;
bool        g_cachedAutoPending     = false; // true = Auto chosen, nothing on record to hand back: the override's version holds until the next launch
bool        g_cachedVersionTooOld   = false; // true = engine predates 4.11 — scan skipped, see Genau.h
bool        g_cachedUObjectHeadShifted = false; // [VND13-B1] GObjects refused: a licensee-shifted UObjectBase, see Genau.h
const char* g_cachedPublisherThumbprint = nullptr;  // e.g. "SQUARE_ENIX" (nullptr if no match)
const char* g_cachedGObjectsMethod        = "not_found";  // "aob", "data_scan", "not_found"
const char* g_cachedGNamesMethod          = "not_found";  // "aob", "string_ref", "pointer_scan", "not_found"
const char* g_cachedGWorldMethod          = "not_found";  // "aob", "not_found"
const char* g_cachedSparseDelegatesMethod = "not_found";  // "aob", "not_found"

// AOB Usage Tracking: PE hash, winning pattern IDs, scan statistics
char        g_cachedPeHash[17] = {0};
const char* g_cachedGObjectsPatternId        = nullptr;
const char* g_cachedGObjectsExport           = nullptr;   // [AOBM-EXPORT-SYM-REST]
const char* g_cachedGNamesPatternId          = nullptr;
int         g_cachedGObjectsAdjustment       = 0;   // [AOBM-GWORLD-GENAOB]
int         g_cachedGNamesAdjustment         = 0;
const char* g_cachedGWorldPatternId          = nullptr;
const char* g_cachedSparseDelegatesPatternId = nullptr;
int         g_cachedGObjectsTried = 0, g_cachedGObjectsHit = 0;
int         g_cachedGNamesTried   = 0, g_cachedGNamesHit   = 0;
int         g_cachedGWorldTried   = 0, g_cachedGWorldHit   = 0;
uintptr_t   g_cachedGObjectsScanAddr        = 0;
uintptr_t   g_cachedGNamesScanAddr          = 0;
uintptr_t   g_cachedGWorldScanAddr          = 0;
uintptr_t   g_cachedSparseDelegatesScanAddr = 0;
const char* g_cachedGWorldAob    = nullptr;
int         g_cachedGWorldAobPos = 0;
int         g_cachedGWorldAobLen = 0;
const char* g_cachedGWorldExport = nullptr;   // [AOBM-EXPORT-GWORLD-AOB]
// &GEngine — the static slot. Same triple as GWorld so a GameEngine-rooted CE export
// can be AOB-wrapped instead of baking in a stale UEngine* snapshot.
uintptr_t   g_cachedGEngine          = 0;
const char* g_cachedGEngineMethod    = "not_found";
const char* g_cachedGEnginePatternId = nullptr;
uintptr_t   g_cachedGEngineScanAddr  = 0;
const char* g_cachedGEngineAob       = nullptr;
int         g_cachedGEngineAobPos    = 0;
int         g_cachedGEngineAobLen    = 0;
const char* g_cachedGEngineExport    = nullptr;   // [AOBM-EXPORT-GWORLD-AOB]

// The init latch is set only at the very END of UE5_Init, after a multi-second scan,
// so it can never serialize two callers on its own — and there IS a designed-in second
// caller: proxy mode (Heiter) starts the pipe WITHOUT scanning, so a UI "Scan"
// (Fern::RunScan -> UE5_Init) and a CE hotkey (Mimic::EnsureInitialized -> UE5_Init)
// can both find the latch clear and both run a full init. Both write DynOff::*, Aura's
// array descriptor, Serie's pool state, and FindGEngineSlot's report wholesale, and the
// probes read back what earlier probes latched — so an interleave latches a MIX and
// still prints validated=yes. Atomic for the unlocked fast path; s_initMutex guards the
// body so a second caller waits and returns the first caller's result.
static std::atomic<bool> s_initialized{false};
static std::mutex  s_initMutex;
// [A3-MIMIC-INIT-FASTPATH] True, under s_initMutex, for the whole body of an init that is actually scanning -- from before
// FindAll publishes g_cachedGObjects / GNames until UE5_Init returns. The CE mailbox's fast path reads it (Mimic.cpp):
// the globals alone read as "initialized" before Serie / Aura init and ValidateAndFixOffsets have run.
std::atomic<bool> g_initInProgress{false};
// [PIPE-WALK-DURING-INIT] Which run raised g_initInProgress: bumped just before each raise, so a reader that sees the flag
// up (acquire) reads that run's serial or a later one; the first run is 1. Fern's pipe loop logs what it read during a
// run once per command name (Voll::DuringInitNotes), and a new serial, not the flag's fall, starts a new list: two runs
// can follow each other with no command read between them.
std::atomic<uint32_t> g_initRun{0};

// [R7-C-05] apply_rescan is a SECOND producer of the init globals: it publishes g_cachedGObjects, then runs Aura::Init
// and (the first time) ValidateAndFixOffsets, the same tail g_initInProgress fences inside UE5_Init. It holds this
// for that span; UE5_Init's already-initialised return waits on the mutex while the flag is up, so a mailbox command's
// EnsureInitialized runs after the apply, not on a half-applied pool.
namespace FrierenInit {
// [R7-S9] The fence: the flag must be visible BEFORE the GObjects publish that follows in Fern.cpp. A release store
// orders what came before it, not what comes after, so a full fence keeps that publish from being hoisted above it.
void BeginApply() {
    s_initMutex.lock();
    g_initRun.fetch_add(1, std::memory_order_relaxed);
    g_initInProgress.store(true, std::memory_order_release);
    std::atomic_thread_fence(std::memory_order_seq_cst);
}
void EndApply()   { g_initInProgress.store(false, std::memory_order_release); s_initMutex.unlock(); }
}
static Fern  s_pipeServer;
static std::mutex  s_walkMutex;
static ClassInfo   s_walkCache;
// [DUMPER-SECOND-COPY-AUTOSTART] A walk begun in this copy finishes here even if a later copy takes over meanwhile:
// s_walkCache is this copy's, and the successor's is empty.
static std::atomic<bool> s_walkOpenHere{false};

// Global scan progress for UI polling (updated by UE5_Init, read by scan_status)
namespace ScanProgress {
    std::atomic<int>  phase{0};
    std::string       statusText;
    std::mutex        statusMutex;

    void Set(int p, const char* text) {
        phase.store(p, std::memory_order_release);
        std::lock_guard<std::mutex> lock(statusMutex);
        statusText = text;
    }
    std::string GetStatusText() {
        std::lock_guard<std::mutex> lock(statusMutex);
        return statusText;
    }
}

// Helper: copy string to buffer safely
static bool CopyToBuffer(const std::string& src, char* buf, int32_t bufLen) {
    if (!buf || bufLen <= 0) return false;
    Utf8Helpers::CopyUtf8(src, buf, static_cast<size_t>(bufLen));
    return true;
}

namespace FrierenInit {
// The live half of DynOff::ApplyVersionLadder: the probe's facts, the reads its rungs ask for and the log lines.
// Every path that settles the session's version after an offsets probe runs it, so each lands on the version the
// same evidence proves. `who` prefixes the log lines, which tools/verify/a4_raise_ladder.py greps for.
DynOff::StructuralVersion CorrectVersionStructurally(unsigned ueVersion, bool userOverride, const char* who) {
    DynOff::StructuralVersionFacts f;
    f.measured            = DynOff::bOffsetsProbeRan.load(std::memory_order_acquire);
    f.fproperty           = DynOff::bUseFProperty;
    f.flatObjectArray     = Aura::IsFlat();
    f.taggedFFieldVariant = DynOff::bTaggedFFieldVariant;
    f.userOverride        = userOverride;
    // The UE5.7 reordered FUObjectItem: the Object* moved to +0x08. Detected
    // during the GObjects scan, so reliable even in a menu. The item SIZE grows with the build configuration -- 24
    // Shipping, 32 Development (STATS=1 appends TStatId), 40 Test (UE 5.7's Build.h added
    // ENABLE_STATNAMEDEVENTS_UOBJECT, appending TStatId + StatIDStringStorage; see Lineal::kItemStrideCandidates) --
    // and pinning 24 alone would silently exclude every stripped 5.7+ Development or Test build. Avowed's custom
    // 20-byte packed layout (UE5.3, not a version signal) keeps its Object at +0x00 (docs/avowed-gobjects-fix.md), so
    // the offset test excludes it on its own and the size guard is belt-and-braces. The "unverified" packed
    // reconstruction (IsPacked, never seen in a real game) would also be 24 bytes at +0x00; the offset test stays
    // specific to the reorder.
    const int itemSz      = Aura::GetItemSize();
    f.reorderedItem57     = DynOff::IsReorderedFUObjectItem57(Aura::GetItemObjOffset(), itemSz);
    // UE 5.8 made ~FFieldClass() VIRTUAL (5.7.4 Field.h `COREUOBJECT_API ~FFieldClass();` -> 5.8.0/5.8.1/5.8.2
    // `COREUOBJECT_API virtual ~FFieldClass();`), unconditionally -- the `#if UE_WITH_CONSTINIT_UOBJECT` block begins
    // after it -- and FFieldClass has no base class with `FName Name` first, so the vfptr takes +0x00 and Name moves
    // to +0x08. Without it a string-stripped 5.8 title would badge as UE 5.7: the 507
    // predicate is satisfied by a 5.8 binary too, because FUObjectItem did not change between them. FFIELDCLASS_NAME
    // defaults to 0x00 and is latched ONLY on a successful PickFFieldClassNameOffset, so 0x08 is always a probe that
    // chose it against the stricter LooksLikeFieldClassName suffix test, never a leftover default.
    f.virtualDtor58       = DynOff::IsVirtualDtorFFieldClass58(DynOff::FFIELDCLASS_NAME);

    // CharacterMovementComponent markers [R7-X4]: the reflected UFUNCTION SetGravityDirection means UE5.4+, the
    // FVector GravityDirection PROPERTY only 5.3+ -- stock 5.3 already has it, so treating it as 5.4 would raise every
    // stock 5.3 title with a CMC to 504. The rule and its measurements are DynOff::CmcMarkerVersion. Best-effort and
    // bounded: one CMC answers it.
    bool cmcProp = false, cmcFunc = false;
    // [FINDINSTANCE-INTERNAL-SUBSTRING-FALLBACKS] The ENGINE class, by path: a marker of the engine's version must never
    // read a game subclass's own property, and guessing the class from the first object whose class name contains
    // the word is the [SEETHRU-PROBE-SUBSTRING] shape.
    auto probeCmc = [&](bool& prop, bool& func) -> bool {
        const uintptr_t cls = Aura::FindClassByPath(Grimoire::VERSION_CMC_CLASS_PATH);
        if (!cls) return false;
        prop = Ubel::FindFieldOffset(cls, "GravityDirection", "GravityDirection",
                                     nullptr, "StructProperty") >= 0;
        FunctionInfo fn;
        func = Ubel::ResolveFunctionInChain(
            cls, "SetGravityDirection",
            [](uintptr_t c) { return Ubel::WalkFunctions(c); },
            [](uintptr_t c, uintptr_t& super) {
                return Macht::ReadSafe(c + static_cast<uintptr_t>(DynOff::USTRUCT_SUPER), super);
            },
            fn);
        cmcProp = prop;
        cmcFunc = func;
        return true;
    };

    // [VER-MARKERS-PAST-504] The 5.5 and 5.6 rungs' probes, the classes they sample and how many are
    // DynOff::ProbeEnumPackages / ProbeStructStates; this hands them the object array. The search is by EXACT class
    // name: a substring match would let any object whose class merely contains "Class" vote.
    const auto findExact = [](const char* cls, int limit) {
        std::vector<uintptr_t> out;
        for (const auto& r : Aura::FindInstancesByClass(cls, /*exactMatch=*/true, limit).results)
            out.push_back(r.addr);
        return out;
    };
    const auto read = [](uintptr_t a, void* out, size_t n) { return Macht::ReadBytesSafe(a, out, n); };

    // [VER-MARKERS-PAST-504] UE5.5 moved UEnum::EnumPackage ahead of EnumDisplayNameFn; the layouts and the rule are
    // DynOff::SampleEnumPackage / EnumPackageProves55. Both slots sit behind the MEASURED Names, so the enum reader's
    // own detection runs first if no enum read has yet -- told not to latch a miss, since this may run before the
    // engine has registered the enums it looks for. When the probe reads at all is DynOff::EnumPackageProbeSkip; the
    // flags are loaded in order, because bEnumNamesNewContainer is published by the detection's release-store.
    DynOff::EnumPackageTally enumTally;
    auto probeEnumPackage = [&]() -> DynOff::EnumPackageTally {
        if (!DynOff::bUEnumNamesDetected.load(std::memory_order_acquire))
            Genau::DetectUEnumNames(/*latchFailure=*/false);
        const bool namesDetected = DynOff::bUEnumNamesDetected.load(std::memory_order_acquire);
        const bool namesFailed   = DynOff::bUEnumNamesFailed.load(std::memory_order_acquire);
        const DynOff::EnumProbeSkip skip =
            DynOff::EnumPackageProbeSkip(namesDetected, namesFailed, DynOff::bEnumNamesNewContainer);
        if (skip != DynOff::EnumProbeSkip::None) {
            LOG_INFO("%s: UEnum::EnumPackage probe skipped -- %s.", who,
                     skip == DynOff::EnumProbeSkip::NamesAreFNameData ? "UEnum::Names is the UE5.7+ FNameData"
                                                                     : "UEnum::Names not located");
            return enumTally;
        }
        enumTally = DynOff::ProbeEnumPackages(findExact, DynOff::UENUM_NAMES, DynOff::UOBJECT_OUTER, read);
        LOG_INFO("%s: UEnum::EnumPackage probe -- %d enum(s) sampled; the package name at Names+0x14 (UE5.5+) "
                 "on %d, at Names+0x20 (UE5.1-5.4) on %d.", who, enumTally.sampled, enumTally.at55, enumTally.at51);
        return enumTally;
    };

    // [VER-MARKERS-PAST-504] UE5.6 split UStruct::MinAlignment into int16 + StructStateFlags, which UStruct::Link sets;
    // the layouts and the rule are DynOff::SampleStructState / StructStateProves56, read behind the MEASURED
    // PropertiesSize.
    DynOff::StructStateTally structTally;
    auto probeStructState = [&]() -> DynOff::StructStateTally {
        structTally = DynOff::ProbeStructStates(findExact, DynOff::USTRUCT_PROPSSIZE, read);
        LOG_INFO("%s: UStruct::StructStateFlags probe -- %d struct(s) sampled; PropertyDataAvailable at "
                 "PropertiesSize+6 (UE5.6+) on %d.", who, structTally.sampled, structTally.linked);
        return structTally;
    };

    auto onRung = [&](DynOff::VersionRung rung, unsigned from, unsigned to) {
        switch (rung) {
        case DynOff::VersionRung::UPropertyMode:
            // UProperty mode definitively means UE4 pre-4.25. Structural detection beats user input here -- wrong
            // offsets break exports far worse than a wrong label -- so it overrides even a user override, and says
            // so loudly for the UI / log triage.
            if (userOverride)
                LOG_WARN("%s: User override = %u but UProperty mode detected — "
                         "structural correction wins, overriding to %u (flat=%s). "
                         "Update your UE Version override to UE4 if this game is misclassified.",
                         who, from, to, f.flatObjectArray ? "yes" : "no");
            else
                LOG_WARN("%s: UProperty mode detected (no FProperty) but version=%u (>= 500). "
                         "Overriding to %u (flat=%s)", who, from, to, f.flatObjectArray ? "yes" : "no");
            break;
        case DynOff::VersionRung::TaggedFieldVariant:
            // Heavily-stripped games lose every version string and fall back to 4.27,
            // yet are really UE5 -- the probes already proved it (tagged FFieldVariant = UE5.3+; FProperty mode).
            LOG_WARN("%s: structural marker (tagged FFieldVariant = UE5.3+) but "
                     "version=%u — raising floor to 503 (UE5).", who, from);
            break;
        case DynOff::VersionRung::CmcMarkers:
            LOG_WARN("%s: CMC markers (GravityDirection property=%s, SetGravityDirection "
                     "function=%s) -- raising version %u -> %u.", who, cmcProp ? "yes" : "no",
                     cmcFunc ? "yes" : "no", from, to);
            break;
        case DynOff::VersionRung::EnumPackage55:
            LOG_WARN("%s: structural marker (UEnum::EnumPackage at Names+0x14 on %d of %d sampled enums = UE5.5+) "
                     "but version=%u — raising to 505.", who, enumTally.at55, enumTally.sampled, from);
            break;
        case DynOff::VersionRung::StructStateFlags56:
            LOG_WARN("%s: structural marker (UStruct::StructStateFlags = PropertyDataAvailable on %d of %d sampled "
                     "structs = UE5.6+) but version=%u — raising to 506.", who, structTally.linked,
                     structTally.sampled, from);
            break;
        case DynOff::VersionRung::ReorderedItem:
            LOG_WARN("%s: structural marker (FUObjectItem Object@+0x08, %dB = UE5.7+) "
                     "but version=%u — raising floor to 507.", who, itemSz, from);
            break;
        case DynOff::VersionRung::VirtualFieldClassDtor:
            // ⚠ This badge is NOT independent corroboration of the probe: a wrong FFIELDCLASS_NAME latch has ALREADY
            // broken the property walk by the time we get here, so a 5.8 badge on a broken walk means the probe was
            // wrong, not that the game is 5.8. Say so in the line that will be read during triage.
            LOG_WARN("%s: structural marker (FFieldClass::Name@+0x08 = vfptr, UE5.8+) "
                     "but version=%u — raising floor to 508. NOTE: inherits the "
                     "FFieldClass::Name probe's confidence; if the property walk also looks "
                     "wrong, suspect the probe rather than trusting this badge.",
                     who, from);
            break;
        }
    };

    const DynOff::StructuralVersion climbed =
        DynOff::ApplyVersionLadder(ueVersion, f, probeCmc, probeEnumPackage, probeStructState, onRung);
    // [VER-MARKERS-PAST-504] The rung lines above read "version=N" whether N was detected or chosen; this says it was
    // chosen, so triage does not read an overruled override as a raised detection.
    if (climbed.overrideRaised)
        LOG_WARN("%s: User override = %u overruled -- the structural markers above raise it to %u; no override "
                 "holds a version below what the layout proves. If %u is wrong for this game, a marker misfired: "
                 "keep this log for the report.", who, ueVersion, climbed.version, climbed.version);
    return climbed;
}

// [RESCAN-DECOY-REINIT] The lock UE5_Init and an apply_rescan hold, taken only if free, for the pipe commands that read
// or write what they settle: a rescan's decision (Aura's count, which an apply moves candidate by candidate) and a
// version override (which a replacement's climb would overwrite). Never from a thread that may hold it already.
bool TryHoldInit()    { return s_initMutex.try_lock(); }
void ReleaseInitHold() { s_initMutex.unlock(); }

// --- GWorld recovery (Avowed / Obsidian UE5.3) ---
// GWorld's AOB can land on a decoy (like GObjects did). Validate that *GWorld is a
// UObject whose class is "World"; if not, recover in two stages: (1) find a live UWorld
// instance in GObjects and the static .data pointer to it (ExtraScanGWorld); (2) if no
// static slot exists, fall back to the engine object graph — GEngine->GameViewport->&World
// (RecoverGWorldViaEngine, a live engine-updated UWorld* field). Needs a working GObjects +
// offsets, so it runs after the GObjects recovery + offset validation. Gated on a real
// object array, so titles with a correct GWorld are unaffected. NOT gated on
// GWorld != 0: ValidateGWorldBasic REJECTS a decoy during the
// scan, so GWorld can legitimately be 0 here (no valid AOB) and still
// needs recovery — the guarded ReadSafe below leaves gworldOk=false → recovery runs.
// Run by UE5_Init, and by apply_rescan once it has replaced a GObjects that read no objects (the case this gate skipped
// at init). `who` prefixes the log lines. True when GWorld was recovered.
bool CheckAndRecoverGWorld(const char* who) {
    if (!(g_cachedGObjects && g_cachedGNames && Aura::GetCount() > 0)) return false;
    bool gworldOk = false;
    uintptr_t uworld = 0;
    if (g_cachedGWorld && Macht::ReadSafe(g_cachedGWorld, uworld) && uworld) {
        uintptr_t cls = 0;
        if (Macht::ReadSafe(uworld + Grimoire::OFF_UOBJECT_CLASS, cls) && cls) {
            uint32_t cn = 0;
            if (Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, cn) &&
                Serie::GetString(cn) == "World") {
                gworldOk = true;
            }
        }
    }

    // TEST HOOK — the recovery path is otherwise only reachable on a game whose GWorld
    // AOB genuinely fails. Set UE5DUMP_FORCE_GWORLD_RECOVERY in the GAME process env to
    // exercise it on demand:
    //   =1       force the full recovery chain (ExtraScanGWorld, then engine path)
    //   =engine  also skip ExtraScanGWorld -> go straight to RecoverGWorldViaEngine
    // Non-destructive: if recovery fails the valid AOB GWorld is left untouched.
    char forceEnv[32] = {0};
    DWORD forceLen = GetEnvironmentVariableA("UE5DUMP_FORCE_GWORLD_RECOVERY", forceEnv, sizeof(forceEnv));
    bool forceRecovery   = (forceLen > 0 && forceLen < sizeof(forceEnv));
    bool forceEngineOnly = forceRecovery && _stricmp(forceEnv, "engine") == 0;
    if (forceRecovery && gworldOk) {
        LOG_WARN("%s: TEST HOOK UE5DUMP_FORCE_GWORLD_RECOVERY=%s — forcing recovery (AOB GWorld was valid)",
                 who, forceEnv);
        gworldOk = false;
    }

    if (gworldOk) return false;
    LOG_WARN("%s: GWorld=0x%llX does not deref to a UWorld — recovering...",
             who, static_cast<unsigned long long>(g_cachedGWorld));
    uintptr_t   rec    = 0;
    const char* method = nullptr;
    if (!forceEngineOnly) {
        rec = Genau::ExtraScanGWorld();          // primary: static .data slot
        if (rec) method = "instance_scan_recovery";
    }
    if (!rec) {
        rec = Genau::RecoverGWorldViaEngine();    // gap-fill: live GameViewport->World slot
        if (rec) method = "engine_recovery";
    }
    if (!rec) {
        LOG_WARN("%s: GWorld recovery failed (no static slot, no engine/viewport path)", who);
        return false;
    }
    g_cachedGWorld = rec;
    g_cachedGWorldMethod = method;
    g_cachedGWorldPatternId = nullptr;       // the GWLD_* AOB found a decoy — drop its stale label
    // The AOB symbol/scan fields would otherwise still describe the (decoy) AOB
    // match, leaving the UI's GWorld "AOB" symbol toggle wrongly enabled (it keys
    // on a non-empty gworld_aob via IsAobSymbolAvailable) and the Pointers panel
    // still showing the decoy's "AOB: <scan addr>" line. Recovery slots are not
    // static module symbols, so AOB-symbol export / disasm do not apply. Clearing
    // these makes the toggle auto-uncheck + gray out and the scan-addr line hide,
    // re-evaluated on the next connect; the UI shows the recovery method instead.
    g_cachedGWorldAob      = nullptr;
    g_cachedGWorldAobPos   = 0;
    g_cachedGWorldAobLen   = 0;
    g_cachedGWorldExport   = nullptr;   // a recovered slot is not the export either
    g_cachedGWorldScanAddr = 0;
    LOG_INFO("%s: GWorld recovered via %s -> 0x%llX",
             who, method, static_cast<unsigned long long>(rec));
    return true;
}

// [RESCAN-DECOY-REINIT] apply_rescan's replacement of a published GObjects that reads no objects, under its init fence:
// Genau::ReplaceGObjectsAndReprobe chooses and re-runs the session in UE5_Init's order; this supplies what Frieren
// owns -- the published globals (cleared as UE5_Init's Count == 0 recoveries clear them), the GEngine second pass and
// the version ladder, climbed from the version init recorded before its own climb.
Genau::ReplaceResult ReplaceDecoyGObjects(uintptr_t published, const std::vector<uintptr_t>& candidates) {
    Genau::ReplaceInput in;
    in.published = published;
    in.candidates = candidates;
    in.preLadderVersion = g_cachedPreLadderUEVersion;
    Genau::ReplaceHooks hooks;
    hooks.publish = [](uintptr_t winner, bool inPlace) {
        g_cachedIsLowConfidence = g_cachedPreLadderLowConfidence;
        if (inPlace) return;   // the published pointer was right: its AOB and its labels stand
        g_cachedGObjects = winner;
        g_cachedGObjectsMethod = "data_heuristic";
        g_cachedGObjectsPatternId = nullptr;
        g_cachedGObjectsExport = nullptr;
        g_cachedGObjectsAdjustment = 0;
        g_cachedGObjectsScanAddr = 0;   // the decoy's code site: the Asm / SYM buttons would point at it
    };
    hooks.resolveGEngine = [] {
        if (g_cachedGEngine != 0) return;   // validated through the reflected GameViewport: it stands
        Genau::EnginePointers eng;   // scratch -- carries the AOB metadata triple
        if (!Genau::ResolveGEngineDeferred(eng)) return;
        g_cachedGEngine          = eng.GEngine;
        g_cachedGEngineMethod    = eng.gengineMethod;
        g_cachedGEnginePatternId = eng.genginePatternId;
        g_cachedGEngineScanAddr  = eng.gengineScanAddr;
        g_cachedGEngineAob       = eng.gengineAob;
        g_cachedGEngineAobPos    = eng.gengineAobPos;
        g_cachedGEngineAobLen    = eng.gengineAobLen;
        g_cachedGEngineExport    = eng.gengineExport;
        LOG_INFO("apply_rescan: Applied GEngine=0x%llX (%s)", (unsigned long long)g_cachedGEngine, g_cachedGEngineMethod);
    };
    hooks.climbVersion = [] {
        const DynOff::StructuralVersion climbed =
            CorrectVersionStructurally(g_cachedPreLadderUEVersion, g_cachedIsUserOverride, "apply_rescan");
        g_cachedUEVersion = climbed.version;
        if (climbed.loweredToUE4)
            g_cachedIsLowConfidence = true;
    };
    const Genau::ReplaceResult r = Genau::ReplaceGObjectsAndReprobe(in, hooks);
    if (r.outcome == Genau::ReplaceOutcome::Replaced || r.outcome == Genau::ReplaceOutcome::ReinitInPlace) {
        const char* reason = DynOff::g_offsetsFallbackReason;
        LOG_INFO("apply_rescan: GObjects=0x%llX (%s) Objects=%d, UE%u, offsets %s%s%s",
                 (unsigned long long)g_cachedGObjects, g_cachedGObjectsMethod, Aura::GetCount(), g_cachedUEVersion,
                 DynOff::bOffsetsValidated.load(std::memory_order_acquire) ? "measured" : "NOT measured",
                 reason && *reason ? " -- " : "", reason ? reason : "");
    }
    return r;
}
} // namespace FrierenInit

extern "C" {

bool UE5_Init() {
    LAND_FORWARD(UE5_Init);
    if (s_initialized.load(std::memory_order_acquire)) {
        // [R7-C-05] An apply_rescan is re-publishing GObjects and probing the offsets (FrierenInit::BeginApply): wait it
        // out. The mailbox's EnsureInitialized lands here exactly when the flag failed its fast path.
        if (g_initInProgress.load(std::memory_order_acquire)) { std::lock_guard<std::mutex> wait(s_initMutex); }
        LOG_WARN("UE5_Init: Already initialized");
        return true;
    }

    // Serialize the body. try_lock first so the WAIT is visible in the log: a queued
    // caller is this guard doing its job, and it is the only externally observable
    // proof that the interleave was possible at all (see the log-derivable check in
    // todo.md). Then re-test the latch under the lock — the first caller may have
    // completed while we blocked, and re-scanning would be the very corruption
    // this guard exists to prevent.
    std::unique_lock<std::mutex> initLock(s_initMutex, std::try_to_lock);
    if (!initLock.owns_lock()) {
        // [RESCAN-DECOY-REINIT] The lock's holder need not be an init: an apply_rescan holds it, and so, briefly, do the
        // pipe commands that read or write what init settles (a rescan's decision, a version override).
        LOG_WARN("UE5_Init: the init lock is held (init already in progress on another thread, "
                 "or an apply_rescan or a pipe command) — tid=%lu is waiting (guard working, not an error)",
                 GetCurrentThreadId());
        initLock.lock();
        LOG_INFO("UE5_Init: tid=%lu resumed after waiting (%s)",
                 GetCurrentThreadId(),
                 s_initialized.load(std::memory_order_acquire)
                     ? "the engine is initialised — returning that result, no second scan"
                     : "the engine is not initialised — this thread will scan");
    }
    if (s_initialized.load(std::memory_order_acquire)) {
        LOG_WARN("UE5_Init: Already initialized");
        return true;
    }
    // [DUMPER-SECOND-COPY-AUTOSTART] Asked under the lock, last before the scan, so a caller that waited here while a
    // later copy took over does not scan either.
    if (Land::RefusesStart(Land::State())) {
        LOG_WARN("UE5_Init: this copy handed the process to a later copy of the dumper -- not scanning");
        return false;
    }

    // [A3-MIMIC-INIT-FASTPATH] From here to every return below, this thread is SCANNING under s_initMutex. The flag
    // clears on every exit (RAII) -- before initLock releases, because it is declared after it.
    struct InitInProgressScope {
        InitInProgressScope()  {
            g_initRun.fetch_add(1, std::memory_order_relaxed);
            g_initInProgress.store(true, std::memory_order_release);
        }
        // An exit that latched nothing (a cancel, a throw) withdraws what this run published: the mailbox and the UI take
        // a GObjects address for a finished scan, and would never scan again.
        ~InitInProgressScope() {
            if (!s_initialized.load(std::memory_order_acquire)) {
                g_cachedGObjects = g_cachedGNames = g_cachedGWorld = g_cachedGEngine = g_cachedSparseDelegates = 0;
                g_cachedGObjectsMethod = g_cachedGNamesMethod = g_cachedGWorldMethod = g_cachedGEngineMethod =
                    g_cachedSparseDelegatesMethod = "not_found";
            }
            g_initInProgress.store(false, std::memory_order_release);
        }
    } initInProgress;

    LOG_INFO("UE5_Init: Starting initialization...");

    Genau::EnginePointers ptrs;
    Genau::FindAll(ptrs, [](int phase, const char* text) {
        ScanProgress::Set(phase, text);
    });

    g_cachedGObjects        = ptrs.GObjects;
    g_cachedGNames          = ptrs.GNames;
    g_cachedGWorld          = ptrs.GWorld;
    g_cachedSparseDelegates = ptrs.SparseDelegates;
    g_cachedUEVersion = ptrs.UEVersion;
    g_cachedVersionDetected = ptrs.bVersionDetected;
    g_cachedIsUserOverride  = ptrs.bUserOverride;
    g_cachedIsLowConfidence = ptrs.bLowConfidence;
    g_cachedPreLadderUEVersion = ptrs.UEVersion;
    g_cachedPreLadderLowConfidence = ptrs.bLowConfidence;
    g_cachedAutoPending     = false;   // a fresh scan read the cache, so a cleared override is already gone
    g_cachedVersionTooOld   = ptrs.bVersionTooOld;
    g_cachedUObjectHeadShifted = ptrs.bUObjectHeadShifted;
    g_cachedPublisherThumbprint = ptrs.publisherThumbprint;
    g_cachedGObjectsMethod        = ptrs.gobjectsMethod;
    g_cachedGNamesMethod          = ptrs.gnamesMethod;
    g_cachedGWorldMethod          = ptrs.gworldMethod;
    g_cachedSparseDelegatesMethod = ptrs.sparseDelegatesMethod;

    // AOB Usage Tracking
    memcpy(g_cachedPeHash, ptrs.peHash, sizeof(g_cachedPeHash));
    g_cachedGObjectsPatternId        = ptrs.gobjectsPatternId;
    g_cachedGObjectsExport           = ptrs.gobjectsExport;
    g_cachedGNamesPatternId          = ptrs.gnamesPatternId;
    g_cachedGObjectsAdjustment       = ptrs.gobjectsAdjustment;
    g_cachedGNamesAdjustment         = ptrs.gnamesAdjustment;
    g_cachedGWorldPatternId          = ptrs.gworldPatternId;
    g_cachedSparseDelegatesPatternId = ptrs.sparseDelegatesPatternId;
    g_cachedGObjectsTried = ptrs.gobjectsPatternsTried;
    g_cachedGObjectsHit   = ptrs.gobjectsPatternsHit;
    g_cachedGNamesTried   = ptrs.gnamesPatternsTried;
    g_cachedGNamesHit     = ptrs.gnamesPatternsHit;
    g_cachedGWorldTried   = ptrs.gworldPatternsTried;
    g_cachedGWorldHit     = ptrs.gworldPatternsHit;
    g_cachedGObjectsScanAddr        = ptrs.gobjectsScanAddr;
    g_cachedGNamesScanAddr          = ptrs.gnamesScanAddr;
    g_cachedGWorldScanAddr          = ptrs.gworldScanAddr;
    g_cachedSparseDelegatesScanAddr = ptrs.sparseDelegatesScanAddr;
    g_cachedGWorldAob    = ptrs.gworldAob;
    g_cachedGWorldAobPos = ptrs.gworldAobPos;
    g_cachedGWorldAobLen = ptrs.gworldAobLen;
    g_cachedGWorldExport = ptrs.gworldExport;
    g_cachedGEngine          = ptrs.GEngine;
    g_cachedGEngineMethod    = ptrs.gengineMethod;
    g_cachedGEnginePatternId = ptrs.genginePatternId;
    g_cachedGEngineScanAddr  = ptrs.gengineScanAddr;
    g_cachedGEngineAob       = ptrs.gengineAob;
    g_cachedGEngineAobPos    = ptrs.gengineAobPos;
    g_cachedGEngineAobLen    = ptrs.gengineAobLen;
    g_cachedGEngineExport    = ptrs.gengineExport;

    // Initialize subsystems — only when their pointer was found
    ScanProgress::Set(5, "Initializing subsystems...");
    if (ptrs.GNames) {
        if (ptrs.bUE4NameArray) {
            Serie::InitUE4(ptrs.GNames, ptrs.ue4StringOffset);
        } else if (ptrs.namePayloadGap > 0) {
            // Obfuscated licensee fork — only ever set when the experimental gate is
            // on AND Genau proved the format by decoding entry 0 to "None".
            Serie::InitObfuscated(ptrs.GNames, ptrs.nameChunksOffset, ptrs.namePayloadGap,
                                  ptrs.nameKeyTableCtx);
        } else {
            Serie::Init(ptrs.GNames, ptrs.fnameEntryHeaderOffset);
        }
    }
    if (ptrs.GObjects) {
        Aura::Init(ptrs.GObjects);
    }

    // Sanity check + dynamic offset detection — only when BOTH are available
    ScanProgress::Set(6, "Validating offsets...");
    if (ptrs.GObjects && ptrs.GNames) {
        // Quick sanity check: verify name resolution works for a few objects
        int verified = 0;
        {
            int tested = 0;
            for (int32_t i = 0; i < Aura::GetCount() && tested < 10; ++i) {
                uintptr_t obj = Aura::GetByIndex(i);
                if (!obj) continue;
                ++tested;
                uint32_t nameIdx = 0;
                if (Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, nameIdx)) {
                    std::string name = Serie::GetString(nameIdx);
                    if (!name.empty() && name != "None") {
                        ++verified;
                        if (verified <= 3) {
                            LOG_INFO("UE5_Init: Sanity obj[%d] name='%s' (idx=%u)", i, name.c_str(), nameIdx);
                        }
                    }
                }
            }
            LOG_INFO("UE5_Init: Name sanity: %d/%d objects resolved", verified, tested);
            if (verified == 0 && tested >= 5) {
                LOG_WARN("UE5_Init: WARNING — No objects resolved names! Check FUObjectItem size or FNamePool.");
            }
        }

        // --- Decoy recovery (Avowed / Obsidian UE5.x) ---
        // A relaxed structural match can validate a .data structure that passes
        // ValidateGObjects yet yields 0 usable objects (when the real
        // FUObjectArray lives on the heap and is only reachable via the
        // data-section scan, which the AOB winner pre-empts). When the chosen
        // GObjects produced no objects, re-resolve from the data-scan candidate
        // set. The data scan surfaces MULTIPLE validatable candidates — several
        // small real-ish object lists plus the one true master array — so we must
        // not accept the first that resolves a name (that picks a small partial
        // list, e.g. Count~1.4K). Instead score every candidate by a spread name-
        // resolution sample and pick the qualifying one with the LARGEST object
        // count: the master GObjects (~millions) dwarfs partial lists (~thousands).
        // STRICTLY ADDITIVE: runs only when no object was read, so titles that already
        // resolve objects are never affected. See docs/avowed-gobjects-fix.md.
        // [DECOY-WITH-A-COUNT-2026-12-30] A decoy can hold a number that passes for a count. It is one when no item
        // layout fits what it points at and nothing in it has a name; names alone do not say so, since with a wrong
        // GNames a real array has none either.
        bool noObjects = Aura::GetCount() == 0
                         || (verified == 0 && std::strcmp(Aura::GetItemDetect(), "undetected") == 0);
        // [RESCAN-DECOY-REINIT] Both recoveries move Aura from candidate to candidate (Aura::PoolInFlux); raised only
        // when they run.
        Aura::PoolInFluxScope recovering(noObjects);
        if (noObjects) {
            LOG_WARN("UE5_Init: GObjects=0x%llX produced 0 objects (Count=%d) — likely a decoy match; "
                     "attempting recovery...",
                     static_cast<unsigned long long>(ptrs.GObjects), Aura::GetCount());

            // Primary recovery: a STATIC FUObjectArray in the module's .data/BSS that
            // no AOB matches (Avowed / Obsidian UE5.3 — even patternsleuth fails). The
            // base is content-validated (first objects resolve to clean names), so the
            // layout is known: Aura reads it by the geometry that matched.
            int staticStride = 0, staticObjOff = 0;
            bool staticCancelled = false;   // [P1-GENAU-ABORT]
            bool staticUE58 = false, staticLicensee = false;
            uintptr_t staticBase = Genau::FindGObjectsStaticStruct(&staticStride, &staticCancelled,
                                                                   &staticObjOff, &staticUE58, &staticLicensee);
            if (staticCancelled) ptrs.bScanCancelled = true;   // partial: the latch guard below must refuse
            if (staticBase) {
                Aura::InitRecoveredStaticArray(staticBase, staticStride, staticObjOff, staticUE58, staticLicensee);
                if (Aura::GetCount() > 0) {
                    noObjects = false;
                    LOG_INFO("UE5_Init: Recovery SUCCESS (static struct scan) — GObjects 0x%llX -> 0x%llX (Count=%d, stride=%d)",
                             static_cast<unsigned long long>(ptrs.GObjects),
                             static_cast<unsigned long long>(staticBase), Aura::GetCount(), staticStride);
                    ptrs.GObjects = staticBase;
                    g_cachedGObjects = staticBase;
                    g_cachedGObjectsMethod = "static_struct_recovery";
                    g_cachedGObjectsPatternId = nullptr;
                    g_cachedGObjectsExport    = nullptr;   // a recovered array is not the export either
                    g_cachedGObjectsAdjustment = 0;      // ...nor the signature's
                    g_cachedGObjectsScanAddr = 0;        // ...nor its code site: Asm / SYM would point at the decoy's
                    Flamme::UpdateGObjectsMethod(g_cachedPeHash, "static_struct_recovery");
                }
            }
        }

        // Fallback recovery: GObjects genuinely HEAP-allocated (the .data slot holds a
        // pointer to it). Evaluate the data-scan candidates and pick the largest array
        // whose first slots resolve to names — a small partial list must not win.
        if (noObjects) {
            std::vector<uintptr_t> candidates;
            bool heapCancelled = false;   // [P1-GENAU-ABORT]
            Genau::CollectGObjectsCandidates(candidates, ptrs.GObjects, 16, &heapCancelled);
            if (heapCancelled) ptrs.bScanCancelled = true;   // partial: the latch guard below must refuse
            LOG_INFO("UE5_Init: Recovery (heap fallback) — evaluating %zu candidate(s)", candidates.size());

            uintptr_t best = 0;
            int bestCnt = 0, bestResolved = 0, bestScanned = 0;
            for (uintptr_t cand : candidates) {
                Aura::Init(cand);
                int cnt = Aura::GetCount();
                if (cnt <= 0) continue;
                // Scan the FIRST slots and count resolvable names. These hold the
                // master array's permanent core objects (CoreUObject classes/packages)
                // — densely named, so a real object array resolves several names here.
                // DO NOT spread the sample across the whole array: the true master is
                // huge and SPARSE (live named objects are a tiny fraction of capacity),
                // so a spread sample resolves almost nothing and wrongly rejects it,
                // leaving a small dense partial-list to win. Early-out once we have
                // enough confirmations so the dense core is cheap to verify.
                int limit = cnt < 65536 ? cnt : 65536;
                int scanned = 0, resolved = 0;
                for (int i = 0; i < limit && resolved < 8; ++i) {
                    uintptr_t obj = Aura::GetByIndex(i);
                    if (!obj) continue;
                    ++scanned;
                    uint32_t nameIdx = 0;
                    if (Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, nameIdx)) {
                        std::string nm = Serie::GetString(nameIdx);
                        if (!nm.empty() && nm != "None") ++resolved;
                    }
                }
                LOG_INFO("UE5_Init: Recovery — candidate 0x%llX Count=%d, names %d resolved (scanned %d of first %d)",
                         static_cast<unsigned long long>(cand), cnt, resolved, scanned, limit);
                if (resolved < 2) continue;                 // not a real object array
                if (cnt > bestCnt) {                         // among real arrays, the master has the largest count
                    best = cand; bestCnt = cnt; bestResolved = resolved; bestScanned = scanned;
                }
            }

            if (best) {
                LOG_INFO("UE5_Init: Recovery SUCCESS — GObjects 0x%llX -> 0x%llX "
                         "(Count=%d, %d names resolved in first %d slots)",
                         static_cast<unsigned long long>(ptrs.GObjects),
                         static_cast<unsigned long long>(best), bestCnt, bestResolved, bestScanned);
                Aura::Init(best);                           // re-init Aura on the chosen master array
                ptrs.GObjects = best;
                g_cachedGObjects = best;
                g_cachedGObjectsMethod = "data_scan_recovery";
                // FindAll already wrote the hint cache with the decoy's "aob" method +
                // winning patternId (before this recovery ran), and the UI re-saves the
                // record from these globals over the pipe. Correct both: rewrite the
                // method and CLEAR the now-misleading patternId so neither the DLL hint
                // cache nor the UI's re-save prioritises the decoy-only AOB pattern.
                g_cachedGObjectsPatternId = nullptr;
                g_cachedGObjectsExport    = nullptr;
                g_cachedGObjectsAdjustment = 0;
                g_cachedGObjectsScanAddr = 0;
                Flamme::UpdateGObjectsMethod(g_cachedPeHash, "data_scan_recovery");
            } else {
                LOG_WARN("UE5_Init: Recovery failed — no candidate qualified as an object array; "
                         "restoring original GObjects");
                Aura::Init(ptrs.GObjects);  // keep state consistent
            }
        }
        recovering.End();

        // Dynamically detect FField/FProperty/UStruct offsets
        // Must be called AFTER FNamePool + ObjectArray are initialized
        if (!Genau::ValidateAndFixOffsets(ptrs.UEVersion)) {
            LOG_WARN("UE5_Init: Offset validation failed — using default offsets (may be wrong for this UE version)");
        }

        // &GEngine, second pass. FindAll runs BEFORE the FNamePool and the DynOff offsets exist,
        // and ValidateGEngineSlot needs both to resolve the reflected "GameViewport" property —
        // so the slot can only be validated here. Skip this step and the System tab reports
        // "&GEngine — AOB not found" on every title even while the patterns land on the right
        // address.
        Genau::ResolveGEngineDeferred(ptrs);
        g_cachedGEngine          = ptrs.GEngine;
        g_cachedGEngineMethod    = ptrs.gengineMethod;
        g_cachedGEnginePatternId = ptrs.genginePatternId;
        g_cachedGEngineScanAddr  = ptrs.gengineScanAddr;
        g_cachedGEngineAob       = ptrs.gengineAob;
        g_cachedGEngineAobPos    = ptrs.gengineAobPos;
        g_cachedGEngineAobLen    = ptrs.gengineAobLen;
        g_cachedGEngineExport    = ptrs.gengineExport;

        // Post-DynOff version correction: UProperty mode down to UE4, then the structural markers
        // up to the UE5 minor the layout proves, so version-gated behaviour (the >=500 branches in
        // Aura/Ubel) and the UI badge are honest. Runtime-only: the cached RAW detection is left
        // as-is and re-corrected here on every init, so no cache delete is ever needed. The rungs
        // and their order are DynOff::ApplyVersionLadder; the reads and the log lines are
        // FrierenInit::CorrectVersionStructurally.
        const DynOff::StructuralVersion corrected =
            FrierenInit::CorrectVersionStructurally(ptrs.UEVersion, ptrs.bUserOverride, "UE5_Init");
        ptrs.UEVersion    = corrected.version;
        g_cachedUEVersion = corrected.version;
        if (corrected.loweredToUE4)
            g_cachedIsLowConfidence = true;   // post-correction, the user shouldn't blindly trust the label
    } else {
        LOG_WARN("UE5_Init: Partial init — GObjects=%s GNames=%s — skipping offset validation",
                 ptrs.GObjects ? "OK" : "MISSING", ptrs.GNames ? "OK" : "MISSING");
    }

    // --- GWorld recovery (Avowed / Obsidian UE5.3) --- FrierenInit::CheckAndRecoverGWorld says when and how.
    FrierenInit::CheckAndRecoverGWorld("UE5_Init");
    ptrs.GWorld = g_cachedGWorld;

    // A CE Disable that landed while this scan was running has already cleared the
    // latch (UE5_Shutdown) and torn the server down, and every cancellable loop above
    // bailed early on Tot::Requested() — so these results are partial by construction.
    // Latching true now would make the next enable's UE5_Init short-circuit and run the
    // whole session on them. Refuse the latch instead; the next enable re-scans. Safe
    // against a false positive: UE5_AutoStart calls Tot::ResetShutdown() before this.
    //
    // `ptrs.bScanCancelled` covers a stop that is over: the next start may have cleared g_shutdown while the scan it
    // cut short was still unwinding.
    // ⚠ Do NOT "simplify" `ptrs.bScanCancelled` to Tot::Requested(): it says "THIS run actually aborted", which is the
    // predicate the guard needs. A cancel raised after the last poll cut nothing, and would refuse a complete scan.
    if (Tot::ShutdownRequested() || ptrs.bScanCancelled) {
        LOG_WARN("UE5_Init: scan was cancelled (%s) — results are partial, "
                 "NOT latching initialized so the next enable re-scans",
                 Tot::ShutdownRequested() ? "shutdown" : "a shutdown that is over");
        Sein::SetChannel(LogChannel::Pipe);
        return false;
    }

    s_initialized.store(true, std::memory_order_release);
    LOG_INFO("UE5_Init: Complete (UE%u, GObjects=0x%llX, GNames=0x%llX, Objects=%d)",
             ptrs.UEVersion,
             static_cast<unsigned long long>(ptrs.GObjects),
             static_cast<unsigned long long>(ptrs.GNames),
             Aura::GetCount());

    // Condensed summary for quick scan-log triage
    LOG_SUMMARY("build=%s config=%s UE=%u",
                BuildStamp::GitShort(), BuildStamp::Config(), ptrs.UEVersion);
    LOG_SUMMARY("GObjects=0x%llX GNames=0x%llX GWorld=0x%llX Objects=%d",
                static_cast<unsigned long long>(ptrs.GObjects),
                static_cast<unsigned long long>(ptrs.GNames),
                static_cast<unsigned long long>(ptrs.GWorld),
                Aura::GetCount());
    // validated= is yes only for measured offsets, never on a give-up path. When it is no,
    // say WHY, because the offsets below are then unmeasured defaults rather than probe
    // results.
    const bool offValidated = DynOff::bOffsetsValidated.load(std::memory_order_acquire);
    LOG_SUMMARY("DynOff: CPN=%s FProp=%s TagFFV=%s Outer=+0x%02X validated=%s%s%s",
                DynOff::bCasePreservingName ? "yes" : "no",
                DynOff::bUseFProperty ? "yes" : "no",
                DynOff::bTaggedFFieldVariant ? "yes" : "no",
                DynOff::UOBJECT_OUTER,
                offValidated ? "yes" : "NO (DEFAULTS)",
                offValidated ? "" : " reason=",
                offValidated ? "" : DynOff::g_offsetsFallbackReason);
    LOG_SUMMARY("  UStruct: Super=+0x%02X Children=+0x%02X ChildProps=+0x%02X PropsSize=+0x%02X",
                DynOff::USTRUCT_SUPER, DynOff::USTRUCT_CHILDREN,
                DynOff::USTRUCT_CHILDPROPS, DynOff::USTRUCT_PROPSSIZE);
    if (DynOff::bUseFProperty) {
        // FCName is printed too, so a wrong one shows in the summary rather than only as a
        // failed drill-down.
        LOG_SUMMARY("  FField: Next=+0x%02X Name=+0x%02X | FProp: Offset=+0x%02X ElemSize=+0x%02X StructProp=+0x%02X | FCName=+0x%02X",
                    DynOff::FFIELD_NEXT, DynOff::FFIELD_NAME,
                    DynOff::FPROPERTY_OFFSET, DynOff::FPROPERTY_ELEMSIZE,
                    static_cast<int>(DynOff::FSTRUCTPROP_STRUCT), DynOff::FFIELDCLASS_NAME);
    } else {
        // The subclass slot is printed here too, so the slot the struct reads use shows beside Offset
        // [UPROP-SUBCLASS-SLOT].
        LOG_SUMMARY("  UProperty: Next=+0x%02X Offset=+0x%02X ElemSize=+0x%02X SubclassStart=+0x%02X",
                    DynOff::UFIELD_NEXT, DynOff::UPROPERTY_OFFSET, DynOff::UPROPERTY_ELEMSIZE,
                    static_cast<int>(DynOff::FSTRUCTPROP_STRUCT));
    }

    ScanProgress::Set(7, "Complete");

    // Switch to Pipe channel — all subsequent runtime logging goes to pipe file
    Sein::SetChannel(LogChannel::Pipe);

    return true;
}

// Ends every hold that needs a worker and puts back what each wrote: none can go on without its worker, and one left
// listed would read as held after a restart, with the forced value as the next hold's base. Tot's shutdown flag must be
// up, so that no new one starts behind this. Each on its own: a throw while one resolves must not keep the next.
// [REENABLE-HOLDS-NO-WORKER-2026-12-22]
static void ReleaseWorkerHolds() {
    Routine::RunThreadGuarded("Shutdown: god mode",      [] { Solitar::Shutdown(); });
    Routine::RunThreadGuarded("Shutdown: movement",      [] { Laufen::Shutdown(); });
    Routine::RunThreadGuarded("Shutdown: time dilation", [] { Hemmung::Shutdown(); });
    Routine::RunThreadGuarded("Shutdown: force field",   [] { Solide::Shutdown(); });
    Routine::RunThreadGuarded("Shutdown: fly",           [] { Dunste::Shutdown(); });
}

// Hook-install RETRY policy.
//
// `MH_CreateHook` can fail with MH_ERROR_MEMORY_ALLOC — MinHook could not place a
// trampoline within reach of ProcessEvent, which depends on the process's VM
// layout at that instant, so the same address can hook fine later in the same
// game. A one-shot latch would let one unlucky allocation force every later
// invoke in the process onto the unsafe direct call.
//
// So: bounded, rate-limited retries instead of a permanent latch. Cheap enough to
// sit on the lazy invoke path (a 10 Hz worker adds at most one attempt per
// cooldown), and bounded so a genuinely unhookable game stops trying.
static constexpr int      kMaxHookAttempts    = 8;
static constexpr uint64_t kHookRetryCooldownMs = 5000;
static std::atomic<int>      s_hookAttempts{0};
static std::atomic<uint64_t> s_lastHookAttemptMs{0};
// Did the PREVIOUS install attempt fail? Set on any failed attempt, cleared on success -- the one signal that a
// success is a RECOVERY. The automatic counter cannot stand in: a forced attempt does not spend it and a
// recovery that skips the cooldown's automatic attempt leaves it at 1, so gating RECOVERED on `attempts > 1` drops
// the case where two Starts fail and the third succeeds. ([MH-PRERESERVE-PROXY])
static std::atomic<bool>     s_lastInstallFailed{false};

// One auto-start at a time. Both entry points funnel through here, and they DO overlap in the ordinary CE-plugin flow:
// LoadLibrary spawns DllMain's auto-start thread, and CE's stub then calls the export a moment later. A re-tick that
// lands while an unticked start still unwinds runs after it.
static Routine::OneStart s_autoStart;

// handingOver: a later copy of the dumper is taking over (UE5_YieldToLaterCopy). The mailbox is then left whole, since
// that copy serves it next and a command a script wrote meanwhile must reach it intact, and says SKIPPED -- "another copy
// serves this process" -- until that copy's state replaces it, rather than IDLE, which a CE inject script reads as parked.
static void ShutdownBody(bool handingOver) {
    LOG_INFO("UE5_Shutdown: Cleaning up...");
    // Enter the shutdown window up-front: (a) in-flight scans bail so the worker
    // joins below complete fast, and (b) every module refuses a new hold and a new
    // worker, so a pipe/mailbox command landing between the joins and the pipe
    // stop can't revive a just-joined worker that nothing would join again. Cleared
    // by Fern::Start (ResetShutdown) on re-enable in the same process.
    Tot::RequestShutdown();
    s_autoStart.DropRestart();
    Mimic::StopThread(!handingOver);
    ReleaseWorkerHolds();   // before Stark::Shutdown: Fly gives the pawn its collision back through the game thread
    // Both OFFs below return 0 by contract (only an enable can fail), and See-through reports what it could not
    // un-hide itself (its log line and restoreAbandoned), so their results carry nothing to act on here.
    std::ignore = Schlacht::SetEnabled(false, Schlacht::kOwnerNone);  // un-hide occluders (contract) THEN join the worker; runs before Stark::Shutdown so the un-hide invokes can still dispatch. On a stalled game thread nothing can dispatch: the record is kept for the next ON -- in a hand-off, for the later copy to take ([SEETHRU-HANDOFF-LEFTOVER]) -- and the shutdown flag set above cuts the waits that would hold this call ([SHUTDOWN-SEETHRU-WAIT])
    std::ignore = Grausam::SetForegroundLock(false);  // soft-disable: g_enabled=false so the GFW/WndProc hooks pass through + release the masked cursor clip — otherwise the game believes it's foreground forever after a CE-Lua Disable
    // Teardown: soft RemoveHook + drain the pending invoke queue (MinHook stays
    // initialised -- see Stark::Shutdown). Pipe server is stopped after Shutdown() so any in-flight pipe thread
    // blocked on EnqueueInvoke receives its -7 result and unwinds cleanly.
    Stark::Shutdown();
    s_pipeServer.Stop();
    // [SHUTDOWN-HOOK-REARM] Stopping the server releases what a background client held, and its debug camera goes off
    // through an invoke, which hooks again. Left to: without the hook that call would run on the connection's own
    // thread, beside the game's. The hook goes once nobody is left to need it.
    if (Stark::IsHookActive()) Stark::Shutdown();
    // The next start begins with every attempt and no cooldown, which that release may have used up: declined, a user's
    // call would go to the game from this DLL's own thread.
    s_hookAttempts.store(0, std::memory_order_relaxed);
    s_lastHookAttemptMs.store(0, std::memory_order_relaxed);
    // Deliberately NOT under s_initMutex: taking it here would make a Disable block for
    // the full remaining scan, a wedged teardown.
    // Tot::RequestShutdown() above is the interlock — a scan still running past this
    // point sees it and refuses to latch (see UE5_Init).
    s_initialized.store(false, std::memory_order_release);
    // [W5-OFFSETS-UNMEASURED] ...and forget the offsets verdict: the next init re-derives it, and until then nothing
    // may read this run's "validated".
    DynOff::ResetOffsetsVerdict();
    // The pipe is gone, so stop advertising READY — a CE Lua re-enable after a
    // Disable must wait for the fresh auto-start rather than read a stale flag.
    g_invokeMailbox.initState = handingOver ? Mimic::INIT_SKIPPED : Mimic::INIT_IDLE;
}

void UE5_Shutdown() {
    // [DUMPER-SECOND-COPY-AUTOSTART] Not forwarded. A copy that is handing over, or has handed over, is shut down by
    // the hand-off itself; a CE untick that reaches it must not stop the copy that took over, which this record never
    // started. A second shutdown during the hand-off's own would also race it.
    if (Land::RefusesStart(Land::State())) {
        LOG_INFO("UE5_Shutdown: this copy handed the process to a later copy of the dumper -- nothing to stop here");
        return;
    }
    ShutdownBody(false);
}

// [DUMPER-SECOND-COPY-AUTOSTART] A later copy of the dumper in this process is taking over (Land::RetireEarlierCopies,
// on the later copy's thread). This copy refuses to start anything from here on, shuts down, and then passes its C ABI
// calls to the later copy -- all but UE5_Shutdown and UE5_StopPipeServer, which do nothing here, and the class walk's
// GetField / End while a walk begun here is open. Its own teardown runs here: it calls some of those exports.
int32_t UE5_HandOverHiddenActors(uint64_t* out, int32_t cap) {
    // Not forwarded: the record is this copy's, and the copy asking is the one it would be forwarded to.
    if (Land::State() != Land::YieldState::Yielded) return -1;
    return Schlacht::TakeLeftovers(out, cap);
}

int32_t UE5_YieldToLaterCopy(HMODULE successor) {
    const Land::YieldReply reply = Land::BeginYield(successor);
    if (reply == Land::YIELD_NOT_LATER) {
        LOG_WARN("UE5_YieldToLaterCopy: refused -- the asking copy is not loaded after this one");
        return reply;
    }
    if (reply == Land::YIELD_ALREADY) {
        LOG_INFO("UE5_YieldToLaterCopy: this copy is already handing over -- nothing to do");
        return reply;
    }
    LOG_WARN("UE5_YieldToLaterCopy: a later copy of the dumper is taking over this process -- shutting this copy down");
    ShutdownBody(true);
    Land::FinishYield();
    return reply;
}

uint32_t UE5_GetVersion() {
    LAND_FORWARD(UE5_GetVersion);
    // Lazy UE5.5 / 5.7 refines off markers discovered during walks / enum access (the
    // structural ladder ran at init; these two can surface later):
    //   • a reflected Utf8StrProperty / AnsiStrProperty (Ubel flag) ⇒ UE5.5+
    //   • the FNameData struct-of-arrays UEnum::Names container (DynOff flag, set by
    //     DetectUEnumNames, which may first run at the first enum read) ⇒ UE5.7+ (the
    //     layout the Neu reader handles). [VND583-12] DynOff::RefineVersionFromLazyMarkers
    //     holds the rule and its citations.
    // Cheap reads; the UI polls this for the badge, so the version self-corrects as the
    // user browses.
    const uint32_t current = g_cachedUEVersion;
    const uint32_t refined = DynOff::RefineVersionFromLazyMarkers(
        current, Ubel::SawUtf8OrAnsiStr(), DynOff::bEnumNamesNewContainer);
    if (refined != current) {
        // [RESCAN-DECOY-REINIT] Written under the init lock, and only over the value it was refined from: an apply_rescan
        // settling the version holds the lock, and a write from a read taken before it would bring back what it replaced.
        std::unique_lock<std::mutex> lk(s_initMutex, std::try_to_lock);
        if (lk.owns_lock() && g_cachedUEVersion == current) {
            LOG_INFO("UE5_GetVersion: marker refine %u -> %u (UE5.5 string-property / UE5.7 enum marker).",
                     current, refined);
            g_cachedUEVersion = refined;
        }
    }
    return refined;
}

int32_t UE5_GetOffsetsVerdict(char* reasonBuf, int32_t bufLen) {
    LAND_FORWARD(UE5_GetOffsetsVerdict, reasonBuf, bufLen);
    // [W5-OFFSETS-UNMEASURED] get_offsets' verdict, for CE: ue5_dissect.lua builds CE structures from these very
    // offsets. 1 = MEASURED; 0 = not, and reasonBuf says why.
    const bool ran       = DynOff::bOffsetsProbeRan.load(std::memory_order_acquire);
    const bool validated = DynOff::bOffsetsValidated.load(std::memory_order_acquire);
    CopyToBuffer(DynOff::OffsetsVerdictReason(ran, validated, DynOff::g_offsetsFallbackReason), reasonBuf, bufLen);
    return (ran && validated) ? 1 : 0;
}

uintptr_t UE5_GetGObjectsAddr() {
    LAND_FORWARD(UE5_GetGObjectsAddr);
    return g_cachedGObjects;
}

uintptr_t UE5_GetGNamesAddr() {
    LAND_FORWARD(UE5_GetGNamesAddr);
    return g_cachedGNames;
}

void UE5_SetObjectDecryption(uintptr_t (*decryptFunc)(uintptr_t)) {
    LAND_FORWARD(UE5_SetObjectDecryption, decryptFunc);
    Aura::SetDecryptFunc(decryptFunc);
    LOG_INFO("UE5_SetObjectDecryption: %s",
             decryptFunc ? "Custom decryption set" : "Decryption cleared");
}

int32_t UE5_GetObjectCount() {
    LAND_FORWARD(UE5_GetObjectCount);
    return Aura::GetCount();
}

uintptr_t UE5_GetObjectByIndex(int32_t index) {
    LAND_FORWARD(UE5_GetObjectByIndex, index);
    return Aura::GetByIndex(index);
}

bool UE5_GetObjectName(uintptr_t obj, char* buf, int32_t bufLen) {
    LAND_FORWARD(UE5_GetObjectName, obj, buf, bufLen);
    std::string name = Ubel::GetName(obj);
    return CopyToBuffer(name, buf, bufLen);
}

bool UE5_GetObjectFullName(uintptr_t obj, char* buf, int32_t bufLen) {
    LAND_FORWARD(UE5_GetObjectFullName, obj, buf, bufLen);
    std::string name = Ubel::GetFullName(obj);
    return CopyToBuffer(name, buf, bufLen);
}

uintptr_t UE5_GetObjectClass(uintptr_t obj) {
    LAND_FORWARD(UE5_GetObjectClass, obj);
    return Ubel::GetClass(obj);
}

uintptr_t UE5_GetObjectOuter(uintptr_t obj) {
    LAND_FORWARD(UE5_GetObjectOuter, obj);
    return Ubel::GetOuter(obj);
}

uintptr_t UE5_FindObject(const char* fullPath) {
    LAND_FORWARD(UE5_FindObject, fullPath);
    if (!fullPath) return 0;
    // A path, not only a bare FName: `ue5_dissect.lua`'s createFromPath sends one
    // ("/Script/Engine.Actor"), which a bare-name match would answer with 0.
    return Aura::FindByNameOrPath(fullPath);
}

uintptr_t UE5_FindClass(const char* className) {
    LAND_FORWARD(UE5_FindClass, className);
    if (!className) return 0;

    uintptr_t result = 0;
    Aura::ForEach([&](int32_t /*idx*/, uintptr_t obj) -> bool {
        uintptr_t cls = Ubel::GetClass(obj);
        if (!cls) return true;

        std::string clsName = Ubel::GetName(cls);
        if (clsName == "Class") {
            std::string objName = Ubel::GetName(obj);
            if (objName == className) {
                result = obj;
                return false;
            }
        }
        return true;
    });
    return result;
}

int32_t UE5_WalkClassBegin(uintptr_t uclassAddr) {
    // [DUMPER-SECOND-COPY-AUTOSTART] A new walk in a copy that handed over runs in its successor: close any walk left
    // open here first, or GetField would keep answering from this copy's old class.
    if (Land::Forwards(Land::State())) {
        std::lock_guard<std::mutex> lock(s_walkMutex);
        s_walkCache = ClassInfo{};
        s_walkOpenHere.store(false, std::memory_order_release);
    }
    LAND_FORWARD(UE5_WalkClassBegin, uclassAddr);
    std::lock_guard<std::mutex> lock(s_walkMutex);
    s_walkCache = Ubel::WalkClass(uclassAddr);
    s_walkOpenHere.store(true, std::memory_order_release);
    return static_cast<int32_t>(s_walkCache.Fields.size());
}

bool UE5_WalkClassGetField(int32_t index,
                           uintptr_t* outAddr,
                           char* nameOut, int32_t nameBufLen,
                           char* typeOut, int32_t typeBufLen,
                           int32_t* offsetOut,
                           int32_t* sizeOut)
{
    LAND_FORWARD_UNLESS(s_walkOpenHere.load(std::memory_order_acquire), UE5_WalkClassGetField, index, outAddr, nameOut,
                        nameBufLen, typeOut, typeBufLen, offsetOut, sizeOut);
    std::lock_guard<std::mutex> lock(s_walkMutex);
    if (index < 0 || index >= static_cast<int32_t>(s_walkCache.Fields.size())) return false;

    const auto& field = s_walkCache.Fields[index];
    if (outAddr)   *outAddr   = field.Address;
    if (offsetOut) *offsetOut = field.Offset;
    if (sizeOut)   *sizeOut   = field.Size;

    CopyToBuffer(field.Name, nameOut, nameBufLen);
    CopyToBuffer(field.TypeName, typeOut, typeBufLen);

    return true;
}

void UE5_WalkClassEnd() {
    LAND_FORWARD_UNLESS(s_walkOpenHere.load(std::memory_order_acquire), UE5_WalkClassEnd);
    std::lock_guard<std::mutex> lock(s_walkMutex);
    s_walkCache = ClassInfo{};
    s_walkOpenHere.store(false, std::memory_order_release);
}

bool UE5_ResolveFName(uint64_t fname, char* buf, int32_t bufLen) {
    LAND_FORWARD(UE5_ResolveFName, fname, buf, bufLen);
    int32_t compIndex = static_cast<int32_t>(fname & 0xFFFFFFFF);
    int32_t number    = static_cast<int32_t>((fname >> 32) & 0xFFFFFFFF);
    // [VND583-07] The caller hands the FName's first 8 bytes. On a case-preserving UE4 / 5.0 build the
    // high dword is the DisplayIndex (Number is at +8, which this signature cannot carry), so a
    // suffix decoded from it would be a wrong one; the base name is the honest answer there.
    if (DynOff::FNAME_NUMBER != 4) {
        if (DynOff::FNameDisplayOffset() == 4) compIndex = Serie::TextIndex(compIndex, number);
        number = 0;
    }

    std::string name = Serie::GetString(compIndex, number);
    return CopyToBuffer(name, buf, bufLen);
}

// ── Auto-start: the WORK, and the two ways to reach it ──────────────────────
//
// The work is a multi-second job (DllMain + Sein::Init + a 2-8 s AOB scan + pipe
// start), and one caller of the exported UE5_AutoStart is Cheat Engine's remote
// injection stub — which does not wait that long:
//
//   CEFuncProc.pas:1346-1360   createremotethread, then a wait loop of
//                              `counter := 10000 div 10` × 10 ms = a HARD,
//                              unconfigurable 10 s ceiling.
//   CEFuncProc.pas:1332-1343   with Settings' `cbInjectDLLWithAPC` ticked there
//                              is no wait at all — CreateRemoteAPC then a flat
//                              `sleep(1000)`.
//   CEFuncProc.pas:1379-1387   `finally ... virtualfreeex(processhandle,
//                              injectionlocation, 0, MEM_RELEASE)` — UNCONDITIONAL
//                              on both paths.
//
// So a stub that ran the work to completion would have its page released while our
// function is still running on it, and the eventual `ret` would land on freed memory.
// **The victim is the GAME process**, not CE — and our module pin does not help: that
// protects our image in our address space, whereas this is CE's own VirtualAllocEx
// page in the game.
//
// The same shape reaches us a second way: generated CE Lua calls
// `callDLL('UE5_AutoStart')`, which goes through executeCodeEx — a
// WaitForSingleObject on the calling thread with no message pump, and its
// timeout path sets `dontfree := true` and leaks the stub permanently
// (docs/ce-plugin-sdk-notes.md §13).
//
// So the exported entry point SPAWNS AND RETURNS, and the remote thread is long
// gone before either deadline. Readiness is published through Mimic::InitState and
// the emitted scripts poll it (CeReadinessLua::AppendPollLoop), so no caller loses
// information — the Lua inject path passes no function name to injectDLL and relies
// on that poll.
static bool AutoStartWork() {
    LOG_INFO("UE5_AutoStart: entry");

    // Re-arm after a CE Disable. UE5_Shutdown latches Tot::RequestShutdown() and
    // joins the mailbox poller, and Mimic::StartThread's only other caller is
    // DllMain — which never runs twice — so without these two lines a re-enable
    // would come back with no mailbox at all, unrecoverable without restarting the
    // game.
    //
    // Both must happen HERE, not later. Tot::ResetShutdown is otherwise only
    // reached from Fern::Start, which runs *after* UE5_Init below: a re-enable
    // would rescan with g_shutdown still latched (cancellable loops bail early)
    // and every module's StartWorker* would refuse to spawn, since that gate reads
    // the same flag. Both calls are no-ops on a first start.
    //
    // [DUMPER-SECOND-COPY-AUTOSTART] Under the start lock, which Land::BeginYield also takes: a later copy's take-over
    // cannot fall between the check and these restarts, which would undo its shutdown.
    std::unique_lock<std::mutex> startLock = Land::LockStart();
    if (Land::RefusesStart(Land::State())) {
        LOG_WARN("UE5_AutoStart: this copy handed the process to a later copy of the dumper -- not starting");
        return false;
    }
    Tot::ResetShutdown();
    Mimic::StartThread();   // early-returns when the poller is already running
    // Publish progress into the mailbox so a CE Lua poller can stop sleeping a
    // fixed budget and react the moment we are actually ready (Mimic::InitState).
    // Under the lock: a take-over right after it publishes SKIPPED, which this must not replace.
    g_invokeMailbox.initState = Mimic::INIT_RUNNING;
    startLock.unlock();
    // UE5_Init CAN fail: a shutdown landing during the multi-second scan bails with
    // NOTHING latched.
    const bool inited = UE5_Init();
    if (!inited) {
        LOG_WARN("UE5_AutoStart: UE5_Init ABORTED (shutdown landed mid-scan) — "
                 "pointers are partial and nothing was latched");
        // That same shutdown ran Mimic::StopThread(), which memsets the mailbox and
        // joins the poller — and StartThread's only other caller is DllMain, which
        // never runs twice. A CE .CT row would then write commands nobody collects,
        // leaving status = 0, which the generated CE scripts' timeout message
        // (CeLuaHygiene.AppendTimeoutReason, UI side) blames on a "stale
        // g_invokeMailbox address" — a confidently WRONG diagnosis.
        //
        // Re-arm only if the shutdown is no longer latched. Reviving the poller
        // while it IS still latched would fight the user's own untick, and
        // Tot::RequestShutdown is deliberately sticky. So this covers the transient
        // case and deliberately does NOT resurrect against a live shutdown.
        const auto restartLock = Land::LockStart();
        if (!Tot::ShutdownRequested() && !Land::RefusesStart(Land::State())) Mimic::StartThread();
    }
    // [DUMPER-SECOND-COPY-AUTOSTART] A later copy took over during this copy's scan: its mailbox and pipe are that
    // copy's now, so publish nothing here.
    if (Land::RefusesStart(Land::State())) {
        LOG_WARN("UE5_AutoStart: a later copy of the dumper took over during this copy's scan -- not starting the pipe");
        return false;
    }
    // This copy was shut down during its scan (a CE untick): the pipe start would take a serving earlier copy over and
    // clear the flag.
    const bool cutShort = Tot::ShutdownRequested();
    if (cutShort) LOG_WARN("UE5_AutoStart: this copy was shut down during its scan -- not starting the pipe");
    const bool ok = !cutShort && UE5_StartPipeServer();
    // [DUMPER-SECOND-COPY-AUTOSTART] A later copy took over while the pipe started: its hand-off already published this
    // mailbox's state (SKIPPED, then that copy's), and nothing here may replace it. Under the start lock, so the
    // take-over cannot fall between this check and the write.
    std::unique_lock<std::mutex> publishLock = Land::LockStart();
    if (Land::RefusesStart(Land::State())) {
        LOG_WARN("UE5_AutoStart: a later copy of the dumper took over while this copy's pipe started -- publishing "
                 "nothing");
        return false;
    }
    // Publish only AFTER StartPipeServer returns — a poller that sees READY must
    // be able to connect immediately. READY also requires init to have COMPLETED:
    // the enum defines it as "init finished AND the pipe server is up", and READY
    // over an aborted scan would tell every CE feature row it was safe to proceed.
    // A script waiting on a start that was cut short learns it at once (FAILED) -- unless a restart was asked for
    // meanwhile, which publishes its own.
    if (!(ok && inited) && s_autoStart.RestartPending()) {
        LOG_INFO("UE5_AutoStart: cut short, and asked to start again meanwhile");
        return false;
    }
    g_invokeMailbox.initState = (ok && inited) ? Mimic::INIT_READY : Mimic::INIT_FAILED;
    LOG_INFO("UE5_AutoStart: pipe server %s, init %s -> initState=%d",
             ok ? "started" : "FAILED to start",
             inited ? "complete" : "ABORTED",
             static_cast<int>(g_invokeMailbox.initState));
    return ok && inited;
}

bool UE5_AutoStartBlocking() {
    // Not an export (UE5_AutoStart is, and forwards once this copy has yielded); Heiter's watcher reaches it directly.
    if (Land::RefusesStart(Land::State())) {
        LOG_WARN("UE5_AutoStart: this copy handed the process to a later copy of the dumper -- not starting");
        return false;
    }
    // Joining a start in flight answers true: "an auto-start is happening", which is what the caller wanted.
    return s_autoStart.Run("UE5_AutoStart", Tot::ShutdownRequested(), [] {
        try {
            return AutoStartWork();
        } catch (...) {
            // Run logs it. A script waits on this state, and RUNNING would hold it for its whole budget.
            const auto publishLock = Land::LockStart();
            if (!Land::RefusesStart(Land::State()) && !s_autoStart.RestartPending())
                g_invokeMailbox.initState = Mimic::INIT_FAILED;
            throw;
        }
    });
}

bool UE5_AutoStart() {
    LAND_FORWARD(UE5_AutoStart);
    // Cheat Engine hosting us is the one case where a background thread is the
    // wrong answer: CE FreeLibrary's plugin DLLs, and a thread left running in an
    // unmapped image crashes CE. There is also no remote stub to
    // outrun there — an in-process call has no deadline — so run inline.
    wchar_t hostPath[MAX_PATH] = {};
    const bool mayThread = (GetModuleFileNameW(nullptr, hostPath, MAX_PATH) == 0)
                           || HostAllowsBackgroundThreads(hostPath);
    if (!mayThread) {
        LOG_INFO("UE5_AutoStart: host is Cheat Engine — running inline, no thread");
        return UE5_AutoStartBlocking();
    }

    HANDLE h = CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
        // A throw out of a raw thread proc is std::terminate.
        Routine::RunThreadGuarded("UE5_AutoStart", [] { UE5_AutoStartBlocking(); });
        return 0;
    }, nullptr, 0, nullptr);

    if (!h) {
        // Falling back to inline is strictly better than not starting at all: the
        // caller may well be CE's stub, but a scan that finishes late beats a game
        // that never gets one, and the 10 s ceiling is a crash risk rather than a
        // certainty.
        LOG_ERROR("UE5_AutoStart: CreateThread failed (error=%lu) — running inline "
                  "(a caller with a deadline may see this as a timeout)", GetLastError());
        return UE5_AutoStartBlocking();
    }
    // Not joined anywhere: cancellation is Tot's job (UE5_Shutdown latches
    // Tot::RequestShutdown and the scan loops bail), and a joinable handle nobody
    // joins is just a leak.
    CloseHandle(h);

    LOG_INFO("UE5_AutoStart: launched on a background thread — returning immediately "
             "(poll Mimic::InitState in the mailbox for readiness)");
    return true;
}

// === Property Detail Queries (for CE Lua dissect) ===

int32_t UE5_GetFieldBoolMask(uintptr_t fieldAddr) {
    LAND_FORWARD(UE5_GetFieldBoolMask, fieldAddr);
    if (!fieldAddr) return 0;
    // FBoolProperty/UBoolProperty: { FieldSize(1), ByteOffset(1), ByteMask(1), FieldMask(1) }
    // FProperty (UE4.25+/UE5): at FBOOLPROP_FIELDSIZE (~0x78)
    // UProperty (UE4 <4.25):   at UBOOLPROP_FIELDSIZE (~0x70)
    int baseOff = DynOff::bUseFProperty ? DynOff::FBOOLPROP_FIELDSIZE : DynOff::UBOOLPROP_FIELDSIZE;
    for (int tryOff : { baseOff, baseOff - 4, baseOff + 4, baseOff + 8, baseOff - 8 }) {
        if (tryOff < 0) continue;
        uint8_t boolBytes[4] = {};
        if (Macht::ReadBytesSafe(fieldAddr + tryOff, boolBytes, 4)) {
            uint8_t fieldSize = boolBytes[0];
            uint8_t fieldMask = boolBytes[3];
            // fieldSize == 1, matching the other six copies of this probe (see Ubel).
            if (fieldSize == 1 && fieldMask != 0 && (fieldMask & (fieldMask - 1)) == 0) {
                return static_cast<int32_t>(fieldMask);
            }
        }
    }
    return 0;
}

int32_t UE5_GetFieldArrayDim(uintptr_t fieldAddr) {
    LAND_FORWARD(UE5_GetFieldArrayDim, fieldAddr);
    return Ubel::ReadArrayDim(fieldAddr);
}

uintptr_t UE5_GetFieldStructClass(uintptr_t fieldAddr) {
    LAND_FORWARD(UE5_GetFieldStructClass, fieldAddr);
    // FStructProperty stores UScriptStruct* at DynOff::FSTRUCTPROP_STRUCT.
    return Ubel::ProbeSubclassSlot(fieldAddr, Ubel::IsScriptStructObject);
}

uintptr_t UE5_GetFieldPropertyClass(uintptr_t fieldAddr) {
    LAND_FORWARD(UE5_GetFieldPropertyClass, fieldAddr);
    // FObjectPropertyBase::PropertyClass sits at the same offset as
    // FStructProperty::Struct (DynOff::FSTRUCTPROP_STRUCT), and holds a UClass.
    return Ubel::ProbeSubclassSlot(fieldAddr, Ubel::IsClassObject);
}

int32_t UE5_GetClassPropsSize(uintptr_t classAddr) {
    LAND_FORWARD(UE5_GetClassPropsSize, classAddr);
    if (!classAddr) return 0;
    int32_t propsSize = 0;
    Macht::ReadSafe(classAddr + DynOff::USTRUCT_PROPSSIZE, propsSize);
    return propsSize;
}

// === UFunction Invocation ===

// The user-facing "an instance of class X": Aura::ResolveUserInstance, the resolver every user-facing class lookup
// shares (its rule is in Aura.h; it logs the pick under PIPE:find). It used
// to match a class-name SUBSTRING and take the first non-CDO match, else the first match, so "CheatManager" landed on a
// cheat extension or the Debug Camera's own CheatManager. [FINDINSTANCE-SUBSTRING-USERFACING] Internal callers keep
// Aura::FindLiveOrDefaultOf or Aura::FindClassByPath: a state read must never take the Debug Camera's object at all.
uintptr_t UE5_FindInstanceOfClass(const char* className) {
    LAND_FORWARD(UE5_FindInstanceOfClass, className);
    if (!className || !className[0]) return 0;
    return Aura::ResolveUserInstance(className).obj;   // 0 = nothing usable, or a lookup cut short
}

// Adapters for Ubel::ResolveFunctionInChain — the live-memory half the header's
// traversal deliberately does not contain. [INVOKEINHERIT-2026-08-20]
//
// ⚠ `extern "C++"` is REQUIRED here, and the reason is easy to miss: this file wraps
// the UE5_* exports in one big `extern "C" {`, so a helper declared in the middle of
// it inherits **C language linkage** even though it is `static`. Returning
// `std::vector<FunctionInfo>` from a C-linkage function is MSVC warning C4190 ("has
// C-linkage specified, but returns UDT which is incompatible with C") — emitted on
// every clean build, and invisible on an incremental one because Frieren.cpp only
// recompiles when it is touched.
//
// The twin of this function in Mimic.cpp `ChainListFuncs` is the same and does NOT
// warn, because Mimic uses per-declaration `extern "C"` and never opens a block.
//
// These are `static`, used only as function pointers inside this translation unit,
// never called from C. But language linkage is part of a function's TYPE in C++, so
// leaving it wrong is the kind of thing that breaks on a compiler upgrade or under
// /permissive-, not the kind that stays cosmetic.
extern "C++" {
static inline std::vector<FunctionInfo> ChainListFuncs(uintptr_t cls) {
    return Ubel::WalkFunctions(cls);
}
static inline bool ChainReadSuper(uintptr_t cls, uintptr_t& super) {
    return Macht::ReadSafe(cls + static_cast<uintptr_t>(DynOff::USTRUCT_SUPER), super);
}
// [VND584-04] A class's own implemented interfaces (empty while UClass::Interfaces is unmeasured).
static inline std::vector<Ubel::ImplementedInterface> ChainListInterfaces(uintptr_t cls) {
    return Ubel::ClassInterfaces(cls);
}
}  // extern "C++"

// Resolve a UFunction by name on a class OR ANY OF ITS BASES. [INVOKEINHERIT-2026-08-20]
//
// ⚠ The class's OWN declared functions are not enough: every function a base declares
// (`SetActorHiddenInGame` on a StaticMeshActor, say) must resolve too. Ubel::WalkFunctions
// is per-class — that is correct for LISTING, which attributes each function to its
// declaring class — so the climb belongs here, in the resolver, and NOT in the walker.
uintptr_t UE5_FindFunctionByName(uintptr_t classAddr, const char* funcName) {
    LAND_FORWARD(UE5_FindFunctionByName, classAddr, funcName);
    if (!classAddr || !funcName || !funcName[0]) return 0;

    FunctionInfo hit;
    int levels = 0;
    // [VND584-04] The chain first, then its implemented interfaces, as UClass::FindFunctionByName does.
    if (Ubel::ResolveFunctionInChainOrInterfaces(classAddr, funcName, ChainListFuncs, ChainReadSuper,
                                                 ChainListInterfaces, hit, &levels)) {
        LOG_INFO("UE5_FindFunctionByName: '%s' -> 0x%llX (%d class level(s) searched)",
                 funcName, (unsigned long long)hit.address, levels);
        return hit.address;
    }

    LOG_WARN("UE5_FindFunctionByName: '%s' not found (%d class level(s) searched, "
             "own class + supers%s)", funcName, levels,
             Ubel::ClassInterfacesMeasured() ? " + their interfaces" : "; interfaces not read on this build");
    return 0;
}

// ============================================================================
// Debug Camera robust enable/disable (shared by UI pipe + CE Lua)
//
// ToggleDebugCamera is a stateful toggle whose direction depends on internal
// CheatManager / DebugCameraController state. Some Shipping builds (e.g. Geri,
// UE4.27) strip DisableDebugCamera's cleanup, so the toggle can enable but
// never disable — the camera gets stuck in free-fly. These two exports give
// the UI (via the set_debug_camera pipe cmd) and CE Lua (via a direct export
// call from an AA [ENABLE]/[DISABLE] block) ONE shared, version-agnostic
// "force ON / force OFF": read the real active state, toggle only if needed,
// and when the toggle can't disable, hand-roll UPlayer::SwitchController to
// switch the local player's controller back to the original PlayerController.
//
// All field offsets are resolved live from reflection (Ubel::WalkClassEx) —
// nothing hardcoded, so this is UE4/UE5 version-agnostic.
// ============================================================================

// Resolve an ObjectProperty field offset by name within a class (inherited
// fields included). Thin wrapper over the shared Ubel::FindFieldOffset —
// the fuzzy branch stays ObjectProperty-only so DebugCameraControllerRef never matches the
// always-non-null DebugCameraControllerClass TSubclassOf slot.
// Returns -1 if not found.
static int DbgCam_FieldOffset(uintptr_t classAddr, const char* exact,
                              const char* contains, const char* excluding) {
    return Ubel::FindFieldOffset(classAddr, exact, contains, excluding, "ObjectProperty");
}

static uintptr_t DbgCam_ReadPtr(uintptr_t obj, int off) {
    if (!obj || off < 0) return 0;
    uintptr_t v = 0;
    Macht::ReadSafe(obj + (uintptr_t)off, v);
    return v;
}

[[nodiscard]] static bool DbgCam_WritePtr(uintptr_t obj, int off, uintptr_t val) {
    if (!obj || off < 0) return false;
    return Macht::WriteBytes(obj + (uintptr_t)off, &val, sizeof(val));
}

// Two-hop active-state read matching what ToggleDebugCamera branches on:
//   Hop 1: CheatManager.DebugCameraControllerRef — a DCC exists? (this member
//          PERSISTS after disable in modern UE, so it is NOT the active flag).
//   Hop 2: DebugCameraController.OriginalControllerRef — the real active flag
//          (set on activate, nulled on deactivate).
// Returns 1=ON, 0=OFF, -1=unknown. Outputs the CheatManager + DCC for reuse.
static int DbgCam_ReadState(uintptr_t& outCm, uintptr_t& outDcc) {
    outCm = 0; outDcc = 0;
    // Derivation-gated, never a class-name substring: the stock engine has UCheatManagerExtension (4.27+) and GAS's
    // UAbilitySystemCheatManagerExtension, which contain "CheatManager" and are no UCheatManager -- a live extension at
    // a lower GObjects index, or the extension's CDO when no CheatManager is live, would be taken over the real one.
    // FindLiveOrDefaultOf, not the user-facing ResolveUserInstance: a STATE read must never take the Debug Camera's
    // own CheatManager, where an invoke takes it when nothing else is live. Same for UDebugCameraControllerSettings (4.23+) in the DCC fallback
    // below: when its CDO sits first, it has no OriginalControllerRef, so the state would read -1 and a Force ON
    // refuse. [SEETHRU-PROBE-SUBSTRING]
    // [DBGCAM-58-REENABLE] Never the Debug Camera's own: its DCC carries a CheatManager too (AddCheats forces one in
    // non-Shipping builds), and on UE 5.8 a toggle there never enables the camera -- once slot reuse puts that
    // CheatManager below the player's, a second Force ON is a no-op. The player's toggles in both directions on 5.8,
    // and on older engines its OFF is the no-op the swap-back below already finishes.
    uintptr_t cm = Aura::FindLiveOrDefaultOf("CheatManager", "DebugCameraController");
    outCm = cm;   // may be 0 (some titles spawn it lazily)

    // Hop 1: CheatManager.DebugCameraControllerRef.
    uintptr_t dcc = 0;
    if (cm) {
        uintptr_t cmClass = UE5_GetObjectClass(cm);
        int refOff = DbgCam_FieldOffset(cmClass, "DebugCameraControllerRef",
                                        "DebugCamera", "Class");
        if (refOff >= 0) dcc = DbgCam_ReadPtr(cm, refOff);
    }
    // Fallback: DebugCameraControllerRef can be null even with the camera live —
    // some titles don't populate it, or there are several
    // CheatManagers and the one above is not the one that spawned it. Find the DCC by
    // instance scan; its OriginalControllerRef is the authoritative active flag.
    if (!dcc) {
        dcc = Aura::FindLiveOrDefaultOf("DebugCameraController");
        if (dcc)
            LOG_INFO("DbgCam_ReadState: DCC 0x%llX via instance scan "
                     "(CheatManager ref empty)", (unsigned long long)dcc);
    }
    if (!dcc) return cm ? 0 : -1;   // none ⇒ OFF (or unknown if no CheatManager)
    outDcc = dcc;
    uintptr_t dccClass = UE5_GetObjectClass(dcc);
    int origOff = DbgCam_FieldOffset(dccClass, "OriginalControllerRef",
                                     "OriginalController", nullptr);
    if (origOff < 0) return -1;
    return DbgCam_ReadPtr(dcc, origOff) ? 1 : 0;
}

// Hand-roll UCheatManager::DisableDebugCamera when the game's toggle won't:
// switch the local player's active controller back to the original PC.
// Returns true if it wrote (camera should restore), false if it bailed without
// writing (any required field/pointer missing → never write a partial state).
static bool DbgCam_SwapControllerBack(uintptr_t dcc) {
    if (!dcc) return false;
    uintptr_t dccClass = UE5_GetObjectClass(dcc);
    int origOff   = DbgCam_FieldOffset(dccClass, "OriginalControllerRef",
                                       "OriginalController", nullptr);
    int playerOff = DbgCam_FieldOffset(dccClass, "Player", "Player", "Controller");
    int origPlOff = DbgCam_FieldOffset(dccClass, "OriginalPlayer",
                                       "OriginalPlayer", nullptr);
    if (origOff < 0 || playerOff < 0) return false;

    uintptr_t origPc      = DbgCam_ReadPtr(dcc, origOff);
    uintptr_t localPlayer = DbgCam_ReadPtr(dcc, playerOff);
    if (!origPc || !localPlayer) return false;   // not actually possessing

    uintptr_t lpClass = UE5_GetObjectClass(localPlayer);
    int pcOff = DbgCam_FieldOffset(lpClass, "PlayerController", "PlayerController", nullptr);
    if (pcOff < 0) return false;

    // Mirror UPlayer::SwitchController(origPC) + OnDeactivate cleanup.
    // Write 1 is the one that moves the view. If it fails, nothing has changed yet, so stop there: writing 4a alone
    // would make the state read "off" while the view is still the debug camera's.
    if (!DbgCam_WritePtr(localPlayer, pcOff, origPc)) {   // 1. view follows origPC (critical)
        LOG_WARN("DbgCam_SwapControllerBack: the view write FAILED (LP=0x%llX + 0x%X) -- nothing was changed",
                 (unsigned long long)localPlayer, pcOff);
        return false;
    }
    // Once the view has moved, finish the rest even if one fails: a half-cleared controller pair is worse than a
    // fully cleared one. Each failure is named, and the caller re-reads the state afterwards.
    unsigned failed = 0;
    if (!DbgCam_WritePtr(origPc, playerOff, localPlayer)) failed |= 1u;   // 2. origPC.Player = LP
    if (!DbgCam_WritePtr(dcc,    playerOff, 0))           failed |= 2u;   // 3. DCC.Player = null
    if (!DbgCam_WritePtr(dcc,    origOff,   0))           failed |= 4u;   // 4a. clear active flag
    if (origPlOff >= 0 && !DbgCam_WritePtr(dcc, origPlOff, 0))
        failed |= 8u;                                                     // 4b. clear OriginalPlayer
    if (failed)
        LOG_WARN("DbgCam_SwapControllerBack: the view moved back, but follow-up writes FAILED (mask 0x%X: "
                 "1 origPC.Player, 2 DCC.Player, 4 the active flag, 8 OriginalPlayer)", failed);

    LOG_INFO("DbgCam_SwapControllerBack: LP=0x%llX PC<-0x%llX "
             "(DCC=0x%llX pcOff=0x%X playerOff=0x%X)",
             (unsigned long long)localPlayer, (unsigned long long)origPc,
             (unsigned long long)dcc, pcOff, playerOff);
    return true;
}

int32_t UE5_GetDebugCameraState() {
    LAND_FORWARD(UE5_GetDebugCameraState);
    uintptr_t cm = 0, dcc = 0;
    return DbgCam_ReadState(cm, dcc);
}

static int32_t CallProcessEventRouted(uintptr_t instance, uintptr_t ufunc, uintptr_t params, uint32_t paramsSize,
                                      bool dropIfAbandoned, std::shared_future<int32_t>* queuedOut = nullptr);

// [DBGCAM-OFF-OVER-QUEUED-ON] The toggle a Set left queued, until it has run, and the one a Set is dispatching now.
// A toggle not yet run flips whatever the state reads, so no answer read before it runs is true: an OFF that read
// "already OFF" would report a clean OFF that a queued ON then undoes. Both directions: a queued OFF changes nothing
// on stock UE 4.18-5.7 but does turn the camera off on 5.8. The pipe and the mailbox both call Set; everything a Set
// does runs under the lock except a game-thread wait (the invoke), which a CE untick behind another Set would
// otherwise sit through past its own deadline.
static std::mutex s_dbgCamMutex;
static Stark::QueuedInvoke s_dbgCamQueued;
static bool s_dbgCamQueuedWant = false;
static int s_dbgCamInFlight = -1;   // -1 none, else the direction (0 OFF / 1 ON) being dispatched

// [D2-3-INVOKE] Whose toggle is being dispatched or still queued: the invoke owner of the Set that SENT it
// (Stark::CurrentInvokeOwner) -- or of a foreground client (the UI, CE) that JOINED it: one that asks for the same
// direction is answered -5, "your toggle is queued", so it becomes so (JoinPendingToggle). An if_free Set (the MCP
// server) never joins: it was refused before it got here if the toggle was someone else's.
static uint64_t s_dbgCamOwner = 0;
static uint64_t s_dbgCamSentBy = 0;     // the client whose dispatch sent the current toggle
static uint64_t s_dbgCamJoinedBy = 0;   // a client that joined it (0: none); cleared when a new toggle is sent
static uint64_t s_dbgCamQueuedId = 0;   // the queued toggle's request (Stark::RetagQueued)

// Under s_dbgCamMutex: `answer` is what this Set is told about the toggle already pending.
static void JoinPendingToggle(int32_t answer, bool queued) {
    const uint64_t me = Stark::CurrentInvokeOwner();
    if (answer != Stark::kInvokeTimedOutStillQueued || Stark::CurrentInvokeIfFree() || me == s_dbgCamOwner) return;
    // Queued: it is the joiner's in the queue now, so the sender's session end does not drop it (false when the drain
    // already took it: it runs now, and is the joiner's for the hold all the same). Still being dispatched: the sender
    // retags it when its dispatch returns.
    if (queued) Stark::RetagQueued(s_dbgCamQueuedId, me);
    s_dbgCamOwner = me;
    s_dbgCamJoinedBy = me;
}

// [D2-3-INVOKE] Fern's hold recorder and if_free check: an ON still queued or being dispatched turns the camera on when
// it runs, so the client that sent it holds the camera from now -- and nobody else does. Recording nobody would let
// the camera come on ownerless (its sender could not turn it off with if_free, and an AI session's end would not
// release it); recording whoever called last would let an AI's no-op Set take over the user's queued ON. C++ linkage
// inside this file's extern "C" block, as FrierenInvoke below: Fern declares it as a C++ function.
extern "C++" {
namespace FrierenDebugCamera {
bool PendingOn(uint64_t& owner) {
    std::lock_guard<std::mutex> lk(s_dbgCamMutex);
    const bool on = s_dbgCamInFlight >= 0 ? s_dbgCamInFlight == 1
                                          : (s_dbgCamQueued.StillQueued() && s_dbgCamQueuedWant);
    owner = on ? s_dbgCamOwner : 0;
    return on;
}

// The sender's own recorder, once its toggle has run: when a client joined it, the camera is that client's, and the
// join is used up (a later command finds none).
bool ConsumeJoin(uint64_t caller, uint64_t& joinedBy) {
    std::lock_guard<std::mutex> lk(s_dbgCamMutex);
    joinedBy = 0;
    if (s_dbgCamJoinedBy == 0 || s_dbgCamSentBy != caller || s_dbgCamJoinedBy == caller) return false;
    joinedBy = s_dbgCamJoinedBy;
    s_dbgCamJoinedBy = 0;
    return true;
}

// [DBGCAM-RELEASE-STALLED] Whether a toggle of either direction has yet to run: one being dispatched, or one a
// dispatch left queued. Fern's owed release waits for it, since a toggle still queued flips whatever state is read now.
bool ToggleOutstanding() {
    std::lock_guard<std::mutex> lk(s_dbgCamMutex);
    return s_dbgCamInFlight >= 0 || s_dbgCamQueued.StillQueued();
}
}  // namespace FrierenDebugCamera
}  // extern "C++"

int32_t UE5_SetDebugCamera(int32_t enable) {
    LAND_FORWARD(UE5_SetDebugCamera, enable);
    const bool want = (enable != 0);
    uintptr_t cm = 0, dcc = 0;
    int state = -1;
    {
        std::lock_guard<std::mutex> lk(s_dbgCamMutex);
        if (s_dbgCamInFlight >= 0) {
            LOG_WARN("UE5_SetDebugCamera(%d): a toggle is being dispatched -- nothing sent", enable);
            const int32_t answer = Stark::QueuedToggleAnswer(s_dbgCamInFlight == 1, want);
            JoinPendingToggle(answer, false);
            return answer;
        }
        if (s_dbgCamQueued.StillQueued()) {
            LOG_WARN("UE5_SetDebugCamera(%d): an earlier %s is still queued -- nothing sent", enable,
                     s_dbgCamQueuedWant ? "ON" : "OFF");
            const int32_t answer = Stark::QueuedToggleAnswer(s_dbgCamQueuedWant, want);
            JoinPendingToggle(answer, true);
            return answer;
        }
        state = DbgCam_ReadState(cm, dcc);
        if (state < 0) {
            LOG_WARN("UE5_SetDebugCamera: no readable CheatManager/DebugCamera state");
            return -1;
        }
        if ((state == 1) == want) {
            LOG_INFO("UE5_SetDebugCamera: already %s — no-op", want ? "ON" : "OFF");
            return state;
        }
        // [DEBUGCAM-FORCEON-CDO] A template here is the class default object (FindLiveOrDefaultOf's only fallback), and
        // 0 is no CheatManager at all: either way none is live, and ToggleDebugCamera does nothing on the default
        // object (4.18/4.19: worse). Decided before the marking, so no toggle on a template is ever dispatched or left
        // queued.
        const bool noLiveCheatManager = !cm || Aura::TemplateOf(cm).kind != Aura::TemplateKind::None;
        const auto step = Mimic::DebugCameraForceStep(want, noLiveCheatManager);
        if (step == Mimic::DbgCamForceStep::RefuseNoLiveCheatManager) {
            LOG_WARN("UE5_SetDebugCamera(1): no live CheatManager -- ToggleDebugCamera does nothing on its class "
                     "default object 0x%llX; not sent", (unsigned long long)cm);
            return Mimic::DBGCAM_ERR_NO_LIVE_CHEATMANAGER;
        }
        if (step == Mimic::DbgCamForceStep::SwapBackOnly) {
            // The camera reads ON ("already OFF" answered above), its CheatManager is gone: switch back by hand, the
            // end a no-op toggle reached through the escalation below. No game-thread call, so under the lock.
            if (dcc && DbgCam_SwapControllerBack(dcc))
                state = DbgCam_ReadState(cm, dcc);
            LOG_INFO("UE5_SetDebugCamera(0): no live CheatManager -- swap-back only -> state=%d", state);
            return state;
        }
        s_dbgCamInFlight = want ? 1 : 0;
        s_dbgCamOwner = Stark::CurrentInvokeOwner();   // [D2-3-INVOKE] this Set sends it
        s_dbgCamSentBy = s_dbgCamOwner;
        s_dbgCamJoinedBy = 0;
    }
    // Every exit from here clears the in-flight mark, and keeps a toggle the dispatch left queued.
    struct InFlight {
        bool want;
        std::shared_future<int32_t> queued;
        uint64_t queuedId = 0;
        ~InFlight() {
            std::lock_guard<std::mutex> lk(s_dbgCamMutex);
            s_dbgCamInFlight = -1;
            if (queued.valid()) {
                s_dbgCamQueued.Record(queued);
                s_dbgCamQueuedWant = want;
                s_dbgCamQueuedId = queuedId;
                // [D2-3-INVOKE] A client joined while the dispatch waited: the queued toggle is its.
                if (s_dbgCamJoinedBy != 0) Stark::RetagQueued(queuedId, s_dbgCamJoinedBy);
            }
        }
    } inFlight{ want, {}, 0 };

    // Known state, opposite of desired → fire ToggleDebugCamera once.
    uintptr_t cmClass = UE5_GetObjectClass(cm);
    uintptr_t ufunc = UE5_FindFunctionByName(cmClass, "ToggleDebugCamera");
    if (!ufunc) {
        LOG_WARN("UE5_SetDebugCamera: ToggleDebugCamera UFunction not found");
        return -1;
    }
    int32_t r = CallProcessEventRouted(cm, ufunc, 0, 0, false, &inFlight.queued);
    if (inFlight.queued.valid()) inFlight.queuedId = Stark::LastEnqueuedId();   // this thread's toggle, just queued
    if (r != 0) {
        LOG_WARN("UE5_SetDebugCamera: ToggleDebugCamera ProcessEvent r=%d", r);
        // [W3-DEBUGCAM-QUEUED] A TIMED-OUT toggle (-5) stays queued and still runs: pass it through, so no caller reads
        // "nothing happened" and sends a second toggle that drains after it. [D2-3-INVOKE] -25 / -27 (an if_free
        // caller only) pass through too, to be named. Every other failure answers -1: -4 entered the toggle and faulted
        // inside it, the rest ran nothing.
        return Stark::StatefulToggleFailure(r);
    }

    state = DbgCam_ReadState(cm, dcc);

    // Escalation: the toggle fired OK but couldn't disable (stripped
    // DisableDebugCamera) → switch the controller back by hand.
    if (!want && state == 1 && dcc) {
        if (DbgCam_SwapControllerBack(dcc))
            state = DbgCam_ReadState(cm, dcc);
    }
    LOG_INFO("UE5_SetDebugCamera(%d) -> state=%d", enable, state);
    return state;
}

// ============================================================================
// Teleport (Wirbel) — thin export wrappers. All logic lives in Wirbel.cpp;
// the pipe (Fern) and the CE mailbox (Mimic CMD_TELEPORT=8) share these.
// docs/teleport-spec.md is the design contract.
// ============================================================================

static void Teleport_CopyPose(const Wirbel::Pose& p, double* out6) {
    if (!out6) return;
    out6[0] = p.X;     out6[1] = p.Y;   out6[2] = p.Z;
    out6[3] = p.Pitch; out6[4] = p.Yaw; out6[5] = p.Roll;
}

int32_t UE5_TeleportGetPose(double* outPose6, char* outMapName, int32_t mapNameCap) {
    LAND_FORWARD(UE5_TeleportGetPose, outPose6, outMapName, mapNameCap);
    Wirbel::Pose p{};
    int32_t rc = Wirbel::GetPose(p, outMapName, mapNameCap, nullptr);
    if (rc == 0) Teleport_CopyPose(p, outPose6);
    return rc;
}

int32_t UE5_TeleportSaveMarker(int32_t slot) {
    LAND_FORWARD(UE5_TeleportSaveMarker, slot);
    return Wirbel::SaveMarker(slot);
}

int32_t UE5_TeleportRecallMarker(int32_t slot, int32_t force) {
    LAND_FORWARD(UE5_TeleportRecallMarker, slot, force);
    return Wirbel::RecallMarker(slot, force != 0, nullptr);
}

int32_t UE5_TeleportToCursor(double zOffset, int32_t traceChannel,
                             int32_t fallbackToCenter) {
    LAND_FORWARD(UE5_TeleportToCursor, zOffset, traceChannel, fallbackToCenter);
    return Wirbel::TeleportToCursor(zOffset, traceChannel, fallbackToCenter != 0,
                                    nullptr, nullptr, nullptr);
}

int32_t UE5_TeleportGetMarker(int32_t slot, double* outPose6,
                              char* outMapName, int32_t mapNameCap) {
    LAND_FORWARD(UE5_TeleportGetMarker, slot, outPose6, outMapName, mapNameCap);
    Wirbel::Marker m{};
    int32_t rc = Wirbel::GetMarker(slot, m);
    if (rc == 0) {
        Teleport_CopyPose(m.P, outPose6);
        if (outMapName && mapNameCap > 0)
            CopyToBuffer(m.MapName, outMapName, mapNameCap);
    }
    return rc;
}

int32_t UE5_TeleportClearMarker(int32_t slot) {
    LAND_FORWARD(UE5_TeleportClearMarker, slot);
    return Wirbel::ClearMarker(slot);
}

int32_t UE5_TeleportRecallLast() {
    LAND_FORWARD(UE5_TeleportRecallLast);
    return Wirbel::RecallLast(nullptr);
}

int32_t UE5_TeleportGetLast(double* outPose6, char* outMapName, int32_t mapNameCap) {
    LAND_FORWARD(UE5_TeleportGetLast, outPose6, outMapName, mapNameCap);
    Wirbel::Marker m{};
    int32_t rc = Wirbel::GetLast(m);
    if (rc == 0) {
        Teleport_CopyPose(m.P, outPose6);
        if (outMapName && mapNameCap > 0)
            CopyToBuffer(m.MapName, outMapName, mapNameCap);
    }
    return rc;
}

// [A2-CABI-TELEPORT-PARENTREL] The getters above plus the parent-relative flag they cannot carry. The pose read
// passes the flag GetPose already computes; the marker reads copy the one the Marker already stores.
int32_t UE5_TeleportGetPoseEx(double* outPose6, char* outMapName, int32_t mapNameCap,
                              int32_t* outParentRelative) {
    LAND_FORWARD(UE5_TeleportGetPoseEx, outPose6, outMapName, mapNameCap, outParentRelative);
    Wirbel::Pose p{};
    bool parentRel = false;
    int32_t rc = Wirbel::GetPose(p, outMapName, mapNameCap, nullptr, &parentRel);
    if (rc == 0) Teleport_CopyPose(p, outPose6);
    if (outParentRelative) *outParentRelative = (rc == 0 && parentRel) ? 1 : 0;
    return rc;
}

int32_t UE5_TeleportGetMarkerEx(int32_t slot, double* outPose6, char* outMapName, int32_t mapNameCap,
                                int32_t* outParentRelative) {
    LAND_FORWARD(UE5_TeleportGetMarkerEx, slot, outPose6, outMapName, mapNameCap, outParentRelative);
    Wirbel::Marker m{};
    int32_t rc = Wirbel::GetMarker(slot, m);
    if (rc == 0) {
        Teleport_CopyPose(m.P, outPose6);
        if (outMapName && mapNameCap > 0)
            CopyToBuffer(m.MapName, outMapName, mapNameCap);
    }
    if (outParentRelative) *outParentRelative = (rc == 0 && m.ParentRelative) ? 1 : 0;   // the marker's flag
    return rc;
}

int32_t UE5_TeleportGetLastEx(double* outPose6, char* outMapName, int32_t mapNameCap,
                              int32_t* outParentRelative) {
    LAND_FORWARD(UE5_TeleportGetLastEx, outPose6, outMapName, mapNameCap, outParentRelative);
    Wirbel::Marker m{};
    int32_t rc = Wirbel::GetLast(m);
    if (rc == 0) {
        Teleport_CopyPose(m.P, outPose6);
        if (outMapName && mapNameCap > 0)
            CopyToBuffer(m.MapName, outMapName, mapNameCap);
    }
    if (outParentRelative) *outParentRelative = (rc == 0 && m.ParentRelative) ? 1 : 0;   // the last pose's flag
    return rc;
}

int32_t UE5_TeleportGetPov(double* outPov11) {
    LAND_FORWARD(UE5_TeleportGetPov, outPov11);
    Wirbel::Pov pov{};
    int32_t rc = Wirbel::GetPov(pov);
    if (rc == 0 && outPov11) {
        outPov11[0] = pov.Cam.X;     outPov11[1] = pov.Cam.Y;   outPov11[2] = pov.Cam.Z;
        outPov11[3] = pov.Cam.Pitch; outPov11[4] = pov.Cam.Yaw; outPov11[5] = pov.Cam.Roll;
        outPov11[6] = pov.Fov;
        outPov11[7] = pov.Pawn.X;    outPov11[8] = pov.Pawn.Y;  outPov11[9] = pov.Pawn.Z;
        outPov11[10] = pov.HasPawn ? 1.0 : 0.0;
    }
    return rc;
}

int32_t UE5_TeleportRelative(double distance, int32_t horizontalOnly,
                             double* outNewPose6) {
    LAND_FORWARD(UE5_TeleportRelative, distance, horizontalOnly, outNewPose6);
    Wirbel::Pose p{};
    bool landingKnown = true;   // [W2-TPREL-TRANSPORTS]
    int32_t rc = Wirbel::TeleportRelative(distance, horizontalOnly != 0, p, nullptr, &landingKnown);
    if (rc == 0 && !landingKnown) {
        // The move succeeded, its re-read did not: NaN (nobody measured it), never zeros -- which read as a
        // landing at the world origin. [TPREL-ZEROPOSE-2026-09-10]
        const uint64_t nanBits = 0x7FF8000000000000ull;
        double nan = 0;
        memcpy(&nan, &nanBits, sizeof(nan));
        p.X = p.Y = p.Z = p.Pitch = p.Yaw = p.Roll = nan;
    }
    if (rc == 0) Teleport_CopyPose(p, outNewPose6);
    return rc;
}

int32_t UE5_TeleportRecallExplicit(double x, double y, double z,
                                   double pitch, double yaw, double roll,
                                   int32_t hasRot) {
    LAND_FORWARD(UE5_TeleportRecallExplicit, x, y, z, pitch, yaw, roll, hasRot);
    Wirbel::Pose p{};
    p.X = x; p.Y = y; p.Z = z;
    p.Pitch = pitch; p.Yaw = yaw; p.Roll = roll;
    return Wirbel::RecallExplicit(p, hasRot != 0, nullptr);
}

int32_t UE5_SetMouseCursor(int32_t show, int32_t* outState) {
    LAND_FORWARD(UE5_SetMouseCursor, show, outState);
    bool state = false;
    int32_t rc = Wirbel::SetMouseCursor(show != 0, &state);
    if (outState) *outState = state ? 1 : 0;
    return rc;
}

int32_t UE5_GetMouseCursor(int32_t* outState) {
    LAND_FORWARD(UE5_GetMouseCursor, outState);
    bool state = false;
    int32_t rc = Wirbel::GetMouseCursor(&state);
    if (outState) *outState = state ? 1 : 0;
    return rc;
}

// === GodMode (Solitar) ===

int32_t UE5_SetGodMode(int32_t enable) {
    LAND_FORWARD(UE5_SetGodMode, enable);
    return Solitar::SetGodMode(enable != 0);
}

int32_t UE5_GetGodMode() {
    LAND_FORWARD(UE5_GetGodMode);
    return Solitar::GetGodMode();
}

int32_t UE5_GetProtectState(int32_t* outWant, int32_t* outLive, int32_t* outResolvable) {
    LAND_FORWARD(UE5_GetProtectState, outWant, outLive, outResolvable);
    Solitar::State st{};
    int32_t rc = Solitar::GetState(st);
    if (outWant)       *outWant = st.want;
    if (outLive)       *outLive = st.live;
    if (outResolvable) *outResolvable = st.resolvable ? 1 : 0;
    return rc;
}

// === Movement tuning (Laufen) ===

int32_t UE5_SetMovementPercent(int32_t knobId, double percent) {
    LAND_FORWARD(UE5_SetMovementPercent, knobId, percent);
    return Laufen::SetKnobPercent(knobId, percent);
}

int32_t UE5_SetGravityDirection(double x, double y, double z) {
    LAND_FORWARD(UE5_SetGravityDirection, x, y, z);
    return Laufen::SetGravityDirection(x, y, z);   // (0,0,0) = reset
}

// === Time dilation (Hemmung) ===

int32_t UE5_SetTimeDilation(int32_t target, double value) {
    LAND_FORWARD(UE5_SetTimeDilation, target, value);
    return Hemmung::SetDilation(target, value);
}

int32_t UE5_ResetTimeDilation(int32_t target) {
    LAND_FORWARD(UE5_ResetTimeDilation, target);
    return Hemmung::ResetDilation(target);
}

// === Fly (Dunste) — no-gravity keyboard-driven 3D flight ===

int32_t UE5_SetFly(int32_t enable) {
    LAND_FORWARD(UE5_SetFly, enable);
    return Dunste::SetEnabled(enable != 0);
}

int32_t UE5_SetFlySpeed(double uuPerSec) {
    LAND_FORWARD(UE5_SetFlySpeed, uuPerSec);
    return Dunste::SetSpeed(uuPerSec);
}

int32_t UE5_SetFlyPreset(int32_t preset) {
    LAND_FORWARD(UE5_SetFlyPreset, preset);
    return Dunste::SetPreset(preset);
}

int32_t UE5_SetFlyNoclip(int32_t enable) {
    LAND_FORWARD(UE5_SetFlyNoclip, enable);
    return Dunste::SetNoclip(enable != 0);
}

// ============================================================================
// ProcessEvent vtable detection
//
// Why not a UE-version table alone: reading 1 byte to confirm a table slot
// points to *some* code validates nothing, since every UObject virtual passes
// that check. A wrong slot silently hooks an adjacent virtual — the invoke
// queue never drains and KismetMathLibrary returns sit at 0.
//
// Approach (cribbed from Dumper-7 vendor/Dumper-7/Dumper/Engine/Private/
// OffsetFinder/Offsets.cpp:15-74): iterate the UObject vtable slot-by-slot,
// fetch each candidate function's body, and look for two `TEST [reg+disp32],
// imm32` instructions that ProcessEvent uniquely checks against:
//   1) imm32 = 0x00000400  (FUNC_Native)         — within first 0x400 bytes
//   2) imm32 = 0x00400000  (FUNC_HasOutParms /
//                           FUNC_NetServer mask) — within kBodySize bytes
// Both `disp32` operands point at UFunction::FunctionFlags (~0x88..0xC0 across
// UE versions). We don't need to know the exact FunctionFlags offset — just
// that *some* `TEST DWORD PTR [reg+disp32], imm32` pair exists with the right
// immediates. Function-fingerprinting beats slot-fingerprinting because slot
// indexes drift with UObject virtual additions across versions (and across
// publisher forks), but the FUNC_Native test inside ProcessEvent is stable.
//
// Fallback: if no slot matches the pattern (e.g. heavily-optimised LTO build
// that rewrote the test sequence), fall back to the legacy version-based
// table so we degrade gracefully instead of bricking the whole invoke path.
// ============================================================================

// 10-byte signatures for `F7 /0 disp32, imm32` (TEST [reg+disp32], imm32):
//   [F7] [ModRM] [disp32 low byte = FF_off] [disp32 high 3 bytes = 0] [imm32]
// ModRM and the FF_off byte are wildcarded — FF_off varies by UE version
// (0x88..0xC0 on every stock layout, < 0x100 so the high 3 bytes of disp32 are 0; a
// licensee FunctionFlags past it is DetectProcessEventVTableOffsetByWideFlagTests').
// The remaining 7 bytes pin the instruction shape and the literal imm32.
namespace {
    constexpr uint8_t kPePat1Bytes[10] = { 0xF7, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00 };
    constexpr char    kPePat1Mask[11] =   "x??xxxxxxx";   // 10 chars + NUL
    constexpr uint8_t kPePat2Bytes[10] = { 0xF7, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00 };
    constexpr char    kPePat2Mask[11] =   "x??xxxxxxx";

    // SIB-BYTE VARIANTS. ([PEHOOK-2026-08-17])
    //
    // The two masks above budget exactly two wildcards — ModRM, then the low byte
    // of disp32 — before their three fixed 00s. That is only correct while the
    // UFunction* lives in a LOW register. When the compiler parks it in an
    // EXTENDED one (r8-r15), ModRM's rm field becomes 100, which on x64 makes a
    // SIB byte MANDATORY: the instruction grows by one byte, the fixed 00s land
    // one position early, and the pattern misses a ProcessEvent that is otherwise
    // textbook.
    //
    // For example:
    //     41 F7 84 24 B0 00 00 00 00 04 00 00
    //     REX.B  F7  ModRM=84  SIB=24  disp32=0xB0  imm32=0x400
    //   = test dword ptr [r12+0xB0], 0x400        (r12 holds the UFunction*)
    // versus the same test with the UFunction* in a low register:
    //     F7 82 B0 00 00 00 00 04 00 00
    //   = test dword ptr [rdx+0xB0], 0x400        (matched by kPePat1 as-is)
    // Same flag, same field (+0xB0 = UFunction::FunctionFlags), same structure —
    // only the register allocation differs.
    //
    // Pattern 2 gets the same variant: nothing pins the register either test uses.
    //
    // A relaxed pattern can only regress by matching an EARLIER slot on a binary
    // the strict one already answers.
    //
    // Deliberately NOT covered: a disp8 form (structurally impossible while
    // FunctionFlags sits at +0xB0 > 0x7F), and the register forms A9 / F7 C0.
    constexpr uint8_t kPePat1SibBytes[11] = { 0xF7, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00 };
    constexpr char    kPePat1SibMask[12] =   "x???xxxxxxx";   // 11 chars + NUL
    constexpr uint8_t kPePat2SibBytes[11] = { 0xF7, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00 };
    constexpr char    kPePat2SibMask[12] =   "x???xxxxxxx";

    // Linear pattern search with 'x' = exact / '?' = wildcard mask.
    // Returns true if found within haystack[0..size).
    bool ContainsPattern(const uint8_t* haystack, size_t haystackSize,
                         const uint8_t* pattern, const char* mask, size_t patternSize) {
        if (haystackSize < patternSize) return false;
        for (size_t i = 0; i <= haystackSize - patternSize; ++i) {
            bool ok = true;
            for (size_t j = 0; j < patternSize; ++j) {
                if (mask[j] == 'x' && haystack[i + j] != pattern[j]) { ok = false; break; }
            }
            if (ok) return true;
        }
        return false;
    }

    // Sample-many-objects vtable extractor. Most slots only need one valid
    // UObject*, but a few pathological GObjects entries near the head can be
    // garbage CDOs with NULL or torn vtable pointers — walk a window of 200.
    //
    // Returns DISTINCT vtables rather than the first one, because the pattern scan is not
    // guaranteed to work on an arbitrary class:
    // AActor::ProcessEvent is a thin override that contains the FUNC_Native test but NOT
    // the high-flag test, so the two-pattern scan returns -1 for any Actor vtable and we
    // would drop to the version table. Sampling several classes makes that a non-event.
    void CollectCandidateVTables(std::vector<uintptr_t>& out, size_t maxDistinct) {
        for (int i = 0; i < Aura::GetCount() && i < 400; ++i) {
            uintptr_t obj = Aura::GetByIndex(i);
            if (!obj) continue;
            uintptr_t vt = 0;
            if (!Macht::ReadSafe(obj, vt) || !vt) continue;
            if (std::find(out.begin(), out.end(), vt) != out.end()) continue;
            out.push_back(vt);
            if (out.size() >= maxDistinct) return;
        }
    }
}  // namespace

// Pattern-based detection: scan a window of vtable slots, return the byte
// offset whose function body contains both Dumper-7 TEST patterns. -1 = miss.
static int DetectProcessEventVTableOffsetByPattern(uintptr_t vtable) {
    // Vtable window: every UE version we support places PE between 0x100 and
    // 0x300. Step 8 = pointer stride. ~64 slots × a kBodySize read is fast.
    constexpr int kMinOffset   = 0x100;
    constexpr int kMaxOffset   = 0x300;
    // 0x2000: UObject::ProcessEvent runs to several KB (UE 4.27.2: 5182 bytes, pattern 2
    // at byte 3537). A window that ends close behind the high-flag test loses it on any
    // build that inlines a little more ahead of it, and drops us onto the version table.
    constexpr size_t kBodySize = 0x2000;

    uint8_t body[kBodySize];

    for (int off = kMinOffset; off <= kMaxOffset; off += 8) {
        uintptr_t funcAddr = 0;
        if (!Macht::ReadSafe(vtable + off, funcAddr) || !funcAddr) continue;

        // Read function body; failure means this slot points somewhere
        // unreadable (broken vtable entry) — skip without logging spam.
        if (!Macht::ReadBytesSafe(funcAddr, body, kBodySize)) continue;

        // Pattern 1 (FUNC_Native test) must be within first 0x400 bytes —
        // ProcessEvent's prologue does this very early. Either encoding counts:
        // the SIB form is the same instruction with the UFunction* in an extended
        // register (see the byte-level note above).
        if (!ContainsPattern(body, 0x400, kPePat1Bytes, kPePat1Mask, sizeof(kPePat1Bytes)) &&
            !ContainsPattern(body, 0x400, kPePat1SibBytes, kPePat1SibMask, sizeof(kPePat1SibBytes)))
            continue;

        // Pattern 2 (high-flag test) can live deeper into the function body.
        if (!ContainsPattern(body, kBodySize, kPePat2Bytes, kPePat2Mask, sizeof(kPePat2Bytes)) &&
            !ContainsPattern(body, kBodySize, kPePat2SibBytes, kPePat2SibMask, sizeof(kPePat2SibBytes)))
            continue;

        LOG_INFO("DetectProcessEvent (pattern): match at vtable+0x%X -> 0x%llX",
                 off, (unsigned long long)funcAddr);
        return off;
    }

    // [VND584-05] A clang build narrows both tests to byte tests (Stark::NarrowedFlagTestsFunctionFlags), so the pass
    // above never matches it, and the version table is right only where the slot is stock -- not on a licensee vtable
    // (RE-UE4SS's configs: TOW2 +0x278, Conan +0x268, Dune +0x2A8). A SECOND pass, run only when the
    // first found nothing, so no binary the first pass answers can get a different answer.
    for (int off = kMinOffset; off <= kMaxOffset; off += 8) {
        uintptr_t funcAddr = 0;
        if (!Macht::ReadSafe(vtable + off, funcAddr) || !funcAddr) continue;
        if (!Macht::ReadBytesSafe(funcAddr, body, kBodySize)) continue;
        const int flagsOff = Stark::NarrowedFlagTestsFunctionFlags(body, kBodySize, 0x400);
        if (flagsOff < 0) continue;
        LOG_INFO("DetectProcessEvent (pattern, byte tests): match at vtable+0x%X -> 0x%llX "
                 "(FunctionFlags +0x%X)", off, (unsigned long long)funcAddr, flagsOff);
        return off;
    }
    return -1;
}

// [VND10-A1] FunctionFlags at or past +0x100 (Stark::WideFlagTestsFunctionFlags). Stark::PickProcessEventSlot runs it
// only after DetectProcessEventVTableOffsetByPattern found nothing on EVERY candidate vtable, so a binary any earlier
// pass answers keeps that answer, whichever vtable gave it.
static int DetectProcessEventVTableOffsetByWideFlagTests(uintptr_t vtable) {
    constexpr int kMinOffset = 0x100;
    constexpr int kMaxOffset = 0x300;
    constexpr size_t kBodySize = 0x2000;
    uint8_t body[kBodySize];
    for (int off = kMinOffset; off <= kMaxOffset; off += 8) {
        uintptr_t funcAddr = 0;
        if (!Macht::ReadSafe(vtable + off, funcAddr) || !funcAddr) continue;
        if (!Macht::ReadBytesSafe(funcAddr, body, kBodySize)) continue;
        const int flagsOff = Stark::WideFlagTestsFunctionFlags(body, kBodySize, 0x400);
        if (flagsOff < 0) continue;
        LOG_INFO("DetectProcessEvent (pattern, FunctionFlags past +0xFF): match at vtable+0x%X -> 0x%llX "
                 "(FunctionFlags +0x%X)", off, (unsigned long long)funcAddr, flagsOff);
        return off;
    }
    return -1;
}

// Legacy version-based detection — kept as a fallback for cases where the
// pattern scanner whiffs (unusual compiler output, heavily-optimised LTO,
// custom publisher fork). Not authoritative: a "success" return here is
// cross-checked by post-install hook-fire-count validation in
// TryInstallGameThreadHook below. That count cannot tell ProcessEvent from an
// empty virtual folded into a stub every empty virtual calls through, so the slot is
// refused before install when its body is one (Stark::CheckedVersionTableSlot).
static int DetectProcessEventVTableOffsetByVersion(uintptr_t vtable) {
    // The per-version slot table, and the evidence for it, live on
    // Grimoire's DynOff::ProcessEventVTableSlotFor — in the header so the test target
    // can pin every row (the tests link headers, not this .cpp).
    //
    // 4.27 = 0x220, corroborated by the PDB oracle. 0x218 is slot 67,
    // UObject::OverridePerObjectConfigSection, one slot BEFORE ProcessEvent: hooking it
    // makes invokes time out and the static fast path return 0.
    int primary = DynOff::ProcessEventVTableSlotFor(g_cachedUEVersion);
    bool extrapolated = false;
    if (primary == 0) {
        // No measurement for this version: below the 4.11 floor, or past the newest measured engine.
        // Take the nearest measured neighbour rather than a blanket constant, and say
        // out loud that it is a guess.
        primary = (g_cachedUEVersion >= 500) ? DynOff::ProcessEventVTableSlotFor(509)
                                             : DynOff::ProcessEventVTableSlotFor(411);
        extrapolated = true;
    }

    LOG_WARN("DetectProcessEvent (fallback): pattern scan missed, "
             "falling back to UE=%u version-table primary=0x%X%s",
             g_cachedUEVersion, primary,
             extrapolated ? "  <-- EXTRAPOLATED, no measurement for this version"
                          : "  (measured)");
    for (int delta = -16; delta <= 16; delta += 8) {
        int off = primary + delta;
        if (off < 0) continue;
        uintptr_t addr = 0;
        Macht::ReadSafe(vtable + off, addr);
        LOG_INFO("  vtable+0x%03X = 0x%llX%s",
                 off, (unsigned long long)addr,
                 delta == 0 ? "  <-- primary" : "");
    }

    // [VND13-A1] Readable is not enough: an empty virtual at the table's slot is a hook the fire-count validator trusts.
    bool stub = false;
    const int off = Stark::CheckedVersionTableSlot(
        primary,
        [vtable](int o) -> uintptr_t {
            uintptr_t a = 0;
            return Macht::ReadSafe(vtable + o, a) ? a : 0;
        },
        [](uintptr_t addr, uint8_t* buf, size_t n) { return Macht::ReadBytesSafe(addr, buf, n); },
        &stub);
    if (stub)
        LOG_WARN("DetectProcessEvent (fallback): vtable+0x%X is a stub (an empty virtual), not ProcessEvent -- this "
                 "build's vtable does not match the UE=%u table; refusing the guess", primary, g_cachedUEVersion);
    return off;
}

// Top-level resolver. Pattern-based first, version-table second. Caller is
// expected to additionally validate by post-install hook-fire-count check.
//
// Returns a byte offset (>0), Stark::kPeOffsetNotDetected (-2) when there was
// nothing to look at yet, or Stark::kPeOffsetFailed (-1) when candidates existed
// and no slot could be named. Those two negatives are NOT interchangeable — see
// the three failure classes in Stark.h. Collapsing them is [PEHOOKONCE].
//
// @param fromVersionTable  set to true when the answer came from the version
//        TABLE guess rather than the pattern scan. The validator needs to know:
//        a zero fire count means something different per detector.
static int DetectProcessEventVTableOffset(bool* fromVersionTable) {
    if (fromVersionTable) *fromVersionTable = false;

    std::vector<uintptr_t> vtables;
    CollectCandidateVTables(vtables, 12);
    if (vtables.empty()) {
        // NOT an error, and not terminal. Proxy mode starts the pipe server only
        // ("proxy DLL mode — starting pipe server only (no scan)"), so GObjects is
        // unset until a scan runs and there is simply no UObject to read a vtable
        // from yet. Logged ONCE: detection is re-armed on the ordinary invoke path,
        // so logging every time would write one line per invoke, forever.
        static std::atomic<bool> s_loggedNoVtable{false};
        if (!s_loggedNoVtable.exchange(true, std::memory_order_relaxed)) {
            LOG_INFO("DetectProcessEvent: no UObject vtable available yet (GObjects is "
                     "not populated — normal before the first scan in proxy mode). "
                     "Detection stays ARMED and re-runs once objects exist; logged once.");
        }
        return Stark::kPeOffsetNotDetected;
    }

    // Try the pattern scan across several distinct classes before giving up on it.
    // A class that overrides ProcessEvent (any AActor) hides the high-flag test in the
    // base implementation, so one sample is not enough to conclude "pattern scan failed".
    size_t matchedOn = 0;
    const int byPattern = Stark::PickProcessEventSlot(vtables, DetectProcessEventVTableOffsetByPattern,
                                                      DetectProcessEventVTableOffsetByWideFlagTests, &matchedOn);
    if (byPattern > 0) {
        if (matchedOn > 0)
            LOG_INFO("DetectProcessEvent: pattern matched on candidate vtable #%zu "
                     "(earlier ones override ProcessEvent)", matchedOn);
        return byPattern;
    }

    int off = DetectProcessEventVTableOffsetByVersion(vtables[0]);
    if (off > 0) {
        if (fromVersionTable) *fromVersionTable = true;
        return off;
    }

    LOG_ERROR("DetectProcessEvent: both pattern scan and version fallback failed");
    return Stark::kPeOffsetFailed;
}

// Detected offset, or one of Stark's two negative sentinels. ATOMIC because the
// detached validator thread writes it (a VALIDATION FAILED verdict re-arms or
// condemns it) while invoke threads read it.
static std::atomic<int>  s_processEventOffset{Stark::kPeOffsetNotDetected};
// True when the current offset came from the version TABLE rather than the
// pattern scan. Only meaningful while s_processEventOffset >= 0.
static std::atomic<bool> s_peOffsetFromVersionTable{false};

/// Resolve the actual ProcessEvent function address from any valid UObject's vtable.
/// The game-thread hook installs on this address. Direct calls do not use it: they read
/// the slot from the TARGET instance's own vtable, which stays right even for a class
/// that overrides ProcessEvent.
///
/// Pure resolver: it does NOT detect. Detection has exactly one entry point
/// (RunPeDetection), which owns the lock and the retry budget, so two threads
/// cannot run the scan concurrently and race the store.
static uintptr_t ResolveProcessEventAddr() {
    const int peOffset = s_processEventOffset.load(std::memory_order_relaxed);
    if (!Stark::PeOffsetUsable(peOffset)) return 0;

    // Find any valid UObject to read its vtable. Use GetByIndex (not GetItem->Object)
    // so the UE5.7+ within-item object-ptr offset is applied — on a reordered item the
    // raw FUObjectItem::Object field at +0x00 is the int64 FlagsAndRefCount, not a ptr.
    uintptr_t testObj = 0;
    for (int idx = 1; idx < 100; idx++) {
        uintptr_t obj = Aura::GetByIndex(idx);
        if (obj) { testObj = obj; break; }
    }
    if (!testObj) return 0;

    uintptr_t vtable = 0;
    if (!Macht::ReadSafe(testObj, vtable) || !vtable) return 0;

    uintptr_t peAddr = 0;
    if (!Macht::ReadSafe(vtable + peOffset, peAddr) || !peAddr) return 0;

    return peAddr;
}

/// Try to install the game-thread ProcessEvent hook.
/// Called lazily on first UE5_CallProcessEvent invocation.
///
/// After a successful MinHook install, spawns a detached validator thread
/// that waits 1500ms and confirms Stark::GetHookFireCount() is
/// non-zero. UObject::ProcessEvent fires many times per second under normal
/// gameplay (every tick, every input dispatch, every anim notify), so a zero
/// reading after 1.5s is strong evidence we hooked an adjacent virtual
/// rather than PE itself. Logs ERROR loudly when that happens — a vtable
/// misdetection must never be silent.
// ---------------------------------------------------------------------------
// DETECTION retry state — deliberately its OWN budget, separate from the
// install-retry counters above. An install failure means "MinHook could not
// place a trampoline"; a detection failure means "we do not know where
// ProcessEvent is". Same word, different remedy, and sharing one counter would
// let a burst of one silence the other. ([PEHOOKONCE-2026-08-18])
// ---------------------------------------------------------------------------
static std::mutex            s_peDetectMutex;
static std::atomic<int>      s_peDetectAttempts{0};    // REAL runs only (see Stark.h)
static std::atomic<uint64_t> s_lastPeDetectMs{0};
// CONSECUTIVE validation failures, not a lifetime tally — reset by the next
// validation that passes. A lifetime tally would let three UNRELATED idle windows
// across a long session terminally condemn an offset that was right every time.
static std::atomic<int>      s_peValidationFailures{0};
// Is the CURRENT offset known not to be ProcessEvent? Set when the validator
// condemns, cleared the moment a validation passes. This is deliberately a STATE,
// not a history: the off-thread direct call must be refused while a condemned
// offset is live, and must come back the instant the hook re-validates.
static std::atomic<bool>     s_peOffsetDistrusted{false};

/// The one and only detection entry point. Serialized, bounded and rate-limited.
/// No-op (and cheap) when the offset is already usable or terminally failed, and a no-op that spends nothing while a
/// recovery moves Aura from candidate to candidate (Aura::PoolInFlux).
static void RunPeDetection(bool force) {
    // HOT-PATH FAST OUT. Every ordinary invoke walks this, so once the offset is
    // known (or terminally unknown) the whole function must cost one relaxed load
    // — not a clock read, and never the mutex. Only a re-armed sentinel goes on.
    if (!Stark::PeOffsetRetryable(s_processEventOffset.load(std::memory_order_relaxed))) return;

    // Cheap pre-check outside the lock.
    if (!Stark::ShouldRetryPeDetection(s_processEventOffset.load(std::memory_order_relaxed),
                                       s_peDetectAttempts.load(std::memory_order_relaxed),
                                       GetTickCount64(),
                                       s_lastPeDetectMs.load(std::memory_order_relaxed),
                                       force)) {
        return;
    }

    std::lock_guard<std::mutex> lock(s_peDetectMutex);
    // Re-test under the lock: another thread may have detected while we waited.
    if (!Stark::ShouldRetryPeDetection(s_processEventOffset.load(std::memory_order_relaxed),
                                       s_peDetectAttempts.load(std::memory_order_relaxed),
                                       GetTickCount64(),
                                       s_lastPeDetectMs.load(std::memory_order_relaxed),
                                       force)) {
        return;
    }
    // [RESCAN-DECOY-REINIT] Not while a recovery moves Aura from candidate to candidate: a candidate's slots read as
    // vtables could name no slot, and that failure is terminal. Nothing is spent or stamped; the next call detects.
    if (Aura::PoolInFlux()) return;
    s_lastPeDetectMs.store(GetTickCount64(), std::memory_order_relaxed);

    bool fromTable = false;
    const int off = DetectProcessEventVTableOffset(&fromTable);

    // "Nothing to look at yet" spends no budget and leaves the sentinel armed —
    // the whole point of separating it from a hard failure.
    if (Stark::PeOffsetRetryable(off)) return;

    // Only the AUTOMATIC path spends the budget — the same rule TryInstallGameThreadHook
    // uses, and for the same reason: a forced attempt already skips the cap, so
    // counting it there burns the automatic retries on the user's behalf.
    const int spent = force ? s_peDetectAttempts.load(std::memory_order_relaxed)
                            : s_peDetectAttempts.fetch_add(1, std::memory_order_relaxed) + 1;
    // Provenance FIRST, then the offset with RELEASE. The validator reads the pair
    // without this mutex, and it must never see a new offset paired with the
    // previous run's provenance — that pairing is what decides whether a zero fire
    // count is acted on. Release/acquire is free on x64 and does not rely on TSO.
    s_peOffsetFromVersionTable.store(fromTable, std::memory_order_relaxed);
    s_processEventOffset.store(off, std::memory_order_release);
    if (Stark::PeOffsetUsable(off)) {
        LOG_INFO("ProcessEvent: offset resolved to vtable+0x%X via the %s (detection run %d/%d)",
                 off, fromTable ? "version TABLE (a guess — the post-install validator "
                                  "decides whether it is right)"
                                : "pattern scan",
                 spent, Stark::kMaxPeDetectAttempts);
    } else {
        LOG_ERROR("ProcessEvent: detection FAILED on this game — candidate vtables exist but "
                  "no slot could be named. This is terminal for this process; re-deploying "
                  "the DLL will not change it. Restart the game and re-inject.");
    }
}

// `force` = a user-initiated attempt (a feature being switched on). It skips the
// cooldown and the attempt cap, because the user is standing there waiting and a
// retry is cheap; the automatic lazy path stays bounded.
static void TryInstallGameThreadHook(bool force = false) {
    if (Stark::IsHookActive()) return;
    // [RESCAN-DECOY-REINIT] ResolveProcessEventAddr reads Aura's objects, which a recovery moves from candidate to
    // candidate. Nothing is spent or stamped; the next call installs.
    if (Aura::PoolInFlux()) return;

    int attempts = s_hookAttempts.load(std::memory_order_relaxed);
    if (!force && attempts >= kMaxHookAttempts) return;
    if (!force && attempts > 0) {
        uint64_t now  = GetTickCount64();
        uint64_t last = s_lastHookAttemptMs.load(std::memory_order_relaxed);
        if (now - last < kHookRetryCooldownMs) return;   // too soon — stay quiet
    }
    const uintptr_t peAddr = ResolveProcessEventAddr();
    // The pre-flight refused this very code, and said so then. A user's own attempt still asks, and hears it again.
    if (!force && Stark::RefusalStands(peAddr)) return;
    // Only the AUTOMATIC path spends the budget. A forced attempt already skips the
    // cap and the cooldown, so counting it there would burn the automatic retries on
    // the user's behalf: two clicks of a feature that forces a hook would exhaust
    // kMaxHookAttempts and silence the lazy retry for the rest of the session. The
    // timestamp IS still stamped for both — a forced attempt is a real attempt, and
    // the cooldown should measure from it.
    if (!force) {
        s_hookAttempts.fetch_add(1, std::memory_order_relaxed);
        attempts += 1;
    }
    s_lastHookAttemptMs.store(GetTickCount64(), std::memory_order_relaxed);

    if (!peAddr) {
        LOG_WARN("GameThreadDispatch: cannot resolve ProcessEvent address for hooking");
        return;
    }

    // A forced attempt names itself: the counter beside it is the automatic budget, which it did not spend.
    const std::string attemptLabel = Stark::DescribeHookAttempt(force, attempts, kMaxHookAttempts);
    if (!Stark::InstallHook(peAddr)) {
        s_lastInstallFailed.store(true, std::memory_order_relaxed);
        LOG_WARN("GameThreadDispatch: hook install failed (%s), invoke will "
                 "use direct call (unsafe)%s",
                 attemptLabel.c_str(),
                 Stark::RefusalStands(peAddr) ? " — not retried by itself while that code is there"
                 : attempts < kMaxHookAttempts ? " — will retry" : " — giving up");
        return;
    }
    // A success that follows a failed attempt is a recovery, whichever path reached it (forced, or an automatic
    // attempt after the cooldown). Clear the flag as we read it so the line fires once.
    if (s_lastInstallFailed.exchange(false, std::memory_order_relaxed)) {
        LOG_INFO("GameThreadDispatch: hook RECOVERED on %s — game-thread "
                 "dispatch is available again", attemptLabel.c_str());
    }
    LOG_INFO("GameThreadDispatch: hook installed at 0x%llX, validator armed (1500ms)",
             (unsigned long long)peAddr);

    // Detached validator: don't block the caller — UE5_Init must keep running.
    //
    // It ACTS on the verdict: a game whose slot was mis-detected must not go on as
    // if the hook were fine — every invoke timing out, the panel reporting "PE hook
    // off · never fired", and the UI advising a re-deploy that cannot help.
    // ([PEHOOK-2026-08-17])
    //
    // It acts only on the version-TABLE path — see
    // Stark::ShouldActOnValidationFailure for why a zero means something
    // different per detector. "Acting" never means MH_RemoveHook: unhooking while
    // a game thread may be inside the trampoline is a guaranteed crash (see
    // Stark::RemoveHook), so this is Stark's SOFT disable plus a re-armed
    // sentinel. The physical patch stays, and a later re-install fast-paths back
    // on at the same address.
    // ACQUIRE pairs with RunPeDetection's release store, so this offset and the
    // provenance flag below are guaranteed to come from the SAME detection run.
    const int  validatedOffset = s_processEventOffset.load(std::memory_order_acquire);
    const bool fromTable       = s_peOffsetFromVersionTable.load(std::memory_order_relaxed);
    std::thread([peAddr, validatedOffset, fromTable]() {
        uint64_t before = Stark::GetHookFireCount();
        const uint64_t gameBefore  = Stark::GetGameThreadFireCount();
        const uint64_t otherBefore = Stark::GetOtherThreadFireCount();
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
        uint64_t after  = Stark::GetHookFireCount();
        uint64_t delta  = after - before;
        // [STARK-DRAIN-OFF-GAME-THREAD] The same window checks the game-thread pick: a main-thread guess that stayed
        // silent while other threads fired is given up before its gate times out a single invoke more.
        Stark::ApplyGameThreadValidation(Stark::GetGameThreadFireCount() - gameBefore,
                                         Stark::GetOtherThreadFireCount() - otherBefore);
        if (delta != 0) {
            // A pass CLEARS both pieces of failure state. Without this the idle-game
            // false positive recovers its detection and its hook but never its
            // off-thread direct call, and its failure count keeps creeping toward
            // the terminal verdict — a transient making a capability permanently
            // unavailable, i.e. exactly [PEHOOKONCE] rebuilt one layer down.
            const int hadFailures = s_peValidationFailures.exchange(0, std::memory_order_relaxed);
            const bool wasDistrusted = s_peOffsetDistrusted.exchange(false, std::memory_order_relaxed);
            LOG_INFO("GameThreadDispatch: validation OK — hook fired %llu times "
                     "in 1500ms (hook=0x%llX)",
                     (unsigned long long)delta, (unsigned long long)peAddr);
            if (wasDistrusted || hadFailures > 0) {
                LOG_INFO("GameThreadDispatch: this offset is TRUSTED again — the earlier "
                         "zero-fire reading (%d consecutive) was an idle game thread, not a "
                         "mis-detected slot. Off-thread direct calls are re-enabled and the "
                         "failure count is reset.", hadFailures);
            }
            return;
        }

        if (!Stark::ShouldActOnValidationFailure(fromTable)) {
            // Pattern-scan offset: the trusted detector. A zero here reads as an
            // idle game thread, and disabling a correct hook over that is worse
            // than the mis-detection it would guard against. Report, keep the hook.
            LOG_WARN("GameThreadDispatch: hook at 0x%llX (vtable+0x%X) fired 0 times in "
                     "1500ms, but the offset came from the PATTERN scan — the detector "
                     "that fingerprints ProcessEvent's own body. Most likely the game "
                     "thread was idle (paused / loading / minimised). The hook is KEPT. "
                     "If invokes also time out, collect logs.",
                     (unsigned long long)peAddr, validatedOffset);
            return;
        }

        // Everything from here is under the detection lock, so the counter, the
        // verdict and the two actions are one indivisible story. Taking it FIRST
        // (rather than acting and then CAS-ing) is what stops a stale validator
        // from disabling a hook it never validated: if the offset has already been
        // replaced, a newer detection owns the state and this verdict is history.
        std::lock_guard<std::mutex> lock(s_peDetectMutex);
        if (s_processEventOffset.load(std::memory_order_relaxed) != validatedOffset) {
            LOG_WARN("GameThreadDispatch: hook at 0x%llX (vtable+0x%X) fired 0 times in 1500ms, "
                     "but the detected offset has already been replaced since this hook was "
                     "installed. A newer detection owns the state, so this verdict is reported "
                     "and NOT acted on.", (unsigned long long)peAddr, validatedOffset);
            return;
        }

        const int failures = s_peValidationFailures.fetch_add(1, std::memory_order_relaxed) + 1;
        const int next = Stark::PeOffsetAfterValidationFailure(fromTable, validatedOffset, failures);
        LOG_ERROR("GameThreadDispatch: VALIDATION FAILED — hook at 0x%llX (vtable+0x%X) fired "
                  "0 times in 1500ms, and that offset came from the version TABLE guess, not "
                  "the pattern scan. Reading this as a MIS-DETECTED vtable slot (failure "
                  "%d/%d): disabling the hook, refusing the off-thread direct call for the "
                  "rest of this process (it would call a known-wrong virtual), and %s. "
                  "Re-deploying the DLL will NOT help — the binary is fine, the slot guess is "
                  "wrong. (If the game was merely idle, the next invoke re-detects and "
                  "re-installs by itself, and a queued invoke will simply time out again.)",
                  (unsigned long long)peAddr, validatedOffset,
                  failures, Stark::kMaxPeValidationFailures,
                  Stark::PeOffsetRetryable(next)
                      ? "re-arming detection"
                      : "giving up on ProcessEvent for this process");

        // Re-arm (or condemn) the sentinel, distrust the offset so the off-thread
        // direct call is refused while it is live, then soft-disable so EnqueueInvoke
        // starts returning -7. All under the lock, so a re-detection cannot
        // interleave. The distrust lifts again as soon as a validation passes.
        s_peOffsetDistrusted.store(true, std::memory_order_relaxed);
        s_processEventOffset.store(next, std::memory_order_release);
        Stark::RemoveHook();
    }).detach();
}

// First-time ProcessEvent bring-up (vtable-offset detection + game-thread hook
// install) MUST run exactly once even when the Mimic mailbox polling thread and
// one or more Fern pipe-lane threads issue their FIRST invoke at the same moment.
// Two threads that both detect and both reach Stark::InstallHook would make a
// double MH_CreateHook on the same address, which can corrupt MinHook's state (and
// races the s_originalPE write the game thread reads), risking a crash.
// std::call_once serializes the pair; late arrivals
// block until it finishes, then observe the fully-written offset via call_once's
// happens-before. Diagnostic: the arrival counter surfaces whether the race
// window was actually contended in this game.
static std::once_flag s_peInitOnce;
static std::atomic<int> s_peInitArrivals{0};
// Arrival ordinal at the moment init FINISHED. Anything numbered above it turned
// up after the once was already satisfied and contended nothing. `arrivals > 1`
// alone is true for EVERY invoke the process ever makes (a See-Through session
// invokes every ~100 ms tick), and a diagnostic that always fires is worthless.
static std::atomic<int> s_peArrivalsAtInitEnd{0};
static void EnsureProcessEventReady() {
    int arrivals = s_peInitArrivals.fetch_add(1, std::memory_order_relaxed) + 1;
    std::call_once(s_peInitOnce, [arrivals]() {
        LOG_INFO("ProcessEvent: first-time init on thread %lu (offset detection + "
                 "game-thread hook install), serialized via call_once — %d "
                 "caller(s) arrived before init began",
                 (unsigned long)GetCurrentThreadId(), arrivals);
        RunPeDetection(/*force=*/true);
        TryInstallGameThreadHook();
        // Publish the high-water mark INSIDE the once, so it is visible to every
        // waiter call_once releases (and to later callers, via that same
        // happens-before) before any of them evaluates the test below.
        s_peArrivalsAtInitEnd.store(s_peInitArrivals.load(std::memory_order_relaxed),
                                    std::memory_order_relaxed);
        LOG_INFO("ProcessEvent: first-time init complete — offset=%d, hook_active=%d",
                 s_processEventOffset.load(std::memory_order_relaxed),
                 Stark::IsHookActive() ? 1 : 0);
    });
    // call_once cannot re-run, so BOTH retries live out here on the ordinary path.
    //
    // (1) DETECTION. The offset is re-armable when the first attempt had no UObject
    //     to read (proxy mode before a scan) or when the validator condemned a
    //     version-table guess. Without this the very first attempt would decide the
    //     process's fate forever: `pe_profile_start` before a scan would leave -1,
    //     and no later scan/click/invoke could install the hook.
    //     ([PEHOOKONCE-2026-08-18])
    RunPeDetection(/*force=*/false);
    // (2) INSTALL — bounded, rate-limited retry of a FAILED install (its own policy,
    //     see the note above; a transient MinHook alloc failure is not a detection
    //     failure and the two must not share a budget).
    if (Stark::PeOffsetUsable(s_processEventOffset.load(std::memory_order_relaxed)) &&
        !Stark::IsHookActive()) {
        TryInstallGameThreadHook();
    }

    // Warn ONLY for arrivals that were genuinely in flight while init ran — that
    // is the double-install crash window, and it is what this line claims to be
    // evidence of.
    if (arrivals > 1 &&
        arrivals <= s_peArrivalsAtInitEnd.load(std::memory_order_relaxed)) {
        LOG_WARN("ProcessEvent: concurrent first-invoke #%d serialized behind the "
                 "one-time init (audit #3 race window observed but guarded)",
                 arrivals);
    }
}

// (b) One line per hook-state TRANSITION, not per invoke. Starts "unknown" so the
// first observation of either state is reported once; the count of suppressed
// unsafe calls rides the recovery line so nothing is silently lost.
static std::atomic<int>      s_reportedHookState{-1};   // -1 unknown, 0 down, 1 up
static std::atomic<uint64_t> s_unsafeCallsSinceDown{0};
static void ReportHookState(bool active) {
    if (!active) s_unsafeCallsSinceDown.fetch_add(1, std::memory_order_relaxed);
    int want = active ? 1 : 0;
    int prev = s_reportedHookState.exchange(want, std::memory_order_relaxed);
    if (prev == want) return;
    if (active) {
        uint64_t n = s_unsafeCallsSinceDown.exchange(0, std::memory_order_relaxed);
        if (prev < 0) return;   // first-ever observation, and it is the healthy one
        LOG_INFO("UE5_CallProcessEvent: game-thread hook is ACTIVE again — invokes are "
                 "dispatched to the game thread (%llu invoke(s) took the fallback while "
                 "it was down)", (unsigned long long)n);
    } else {
        LOG_WARN("UE5_CallProcessEvent: game-thread hook NOT active — invokes fall back to "
                 "a direct call off the game thread (unsafe). Logged once per transition; "
                 "repeating WORKER invokes are refused outright.");
    }
}

// Internal size-aware entry. paramsSize > 0 makes the queued GameThreadDispatch
// request OWN a copy of the param bytes, so a timed-out-but-still-queued invoke
// can't dereference a freed caller buffer (use-after-free). Out-params are copied
// back on success. The direct fallback is synchronous (buffer stays alive), so
// size is irrelevant there. Declared extern "C" so Fern links to it directly.
// The body of UE5_CallProcessEventEx. dropIfAbandoned: Stark::ClaimRequest -- a queued request whose waiter times out
// never runs later. [VND584-01]
static int32_t CallProcessEventRouted(uintptr_t instance, uintptr_t ufunc, uintptr_t params, uint32_t paramsSize,
                                      bool dropIfAbandoned, std::shared_future<int32_t>* queuedOut) {
    if (!instance || !ufunc) return -1;

    // Lazy, race-safe one-time detection + (retryable) hook install.
    EnsureProcessEventReady();
    const int peOffset = s_processEventOffset.load(std::memory_order_relaxed);
    if (!Stark::PeOffsetUsable(peOffset)) return -3;

    // Prefer game-thread dispatch via hook
    if (Stark::IsHookActive()) {
        ReportHookState(true);
        LOG_INFO("UE5_CallProcessEvent: dispatching to game thread inst=0x%llX func=0x%llX",
                 (unsigned long long)instance, (unsigned long long)ufunc);
        return Stark::EnqueueInvoke(instance, ufunc, params, paramsSize, dropIfAbandoned, queuedOut);
    }

    // Hook is down. Log the fallback ONCE per state transition, not once per
    // invoke: a line per invoke buries everything else in the log.
    ReportHookState(false);

    // A MIS-DETECTED offset must never reach the direct call. ([PEHOOK-2026-08-17])
    //
    // The direct fallback calls whatever `vtable[offset]` holds with ProcessEvent's
    // argument list. That is an acceptable gamble while the offset is merely
    // UNPROVEN — it is the pre-hook state every game passes through. It is NOT
    // acceptable once the post-install validator has already reported that this
    // offset does not receive the game's own traffic, because then we have positive
    // evidence it is some other UObject virtual.
    //
    // The window is real: a condemned offset is re-armed and re-detected on the very
    // next invoke, but the INSTALL retry has a 5 s cooldown, so for those 5 s the
    // offset is usable while the hook is down — exactly the shape that reaches the
    // code below.
    //
    // It is a STATE, not a history: a lifetime "have we ever failed" tally would
    // refuse this path forever after one idle-game false positive, even once the
    // hook was re-installed and validating fine.
    if (s_peOffsetDistrusted.load(std::memory_order_relaxed)) return -3;

    // (c) A REPEATING worker invoke must not take the unsafe path. A user's
    // one-shot invoke accepting that risk is their call; a re-assert / feature
    // worker calling ProcessEvent off the game thread ~10x/s for minutes is not a
    // trade anyone opted into — and it is the shape that crashes. Refuse, and
    // let the feature surface "unavailable" instead of quietly gambling.
    if (Tot::IsBackgroundWorker()) return -8;

    // [D2-3-INVOKE] An if_free request (the MCP server's) is refused rather than called here, on the caller's thread,
    // beside the game thread: off the queue, no owner rule could apply to it either.
    if (Stark::CurrentInvokeIfFree()) return Stark::kInvokeNeedsGameThread;

    // Fallback: direct call from current thread (unsafe for state-changing functions)
    // Read vtable from the target instance
    uintptr_t vtable = 0;
    if (!Macht::ReadSafe(instance, vtable) || !vtable) return -2;

    uintptr_t peAddr = 0;
    if (!Macht::ReadSafe(vtable + peOffset, peAddr) || !peAddr) return -3;

    typedef void (__fastcall *FnProcessEvent)(void*, void*, void*);
    auto pProcessEvent = reinterpret_cast<FnProcessEvent>(peAddr);

    __try {
        pProcessEvent(reinterpret_cast<void*>(instance),
                      reinterpret_cast<void*>(ufunc),
                      reinterpret_cast<void*>(params));
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        // An exception is per-call news, so this one stays unconditional.
        LOG_ERROR("UE5_CallProcessEvent: EXCEPTION during direct ProcessEvent call! "
                  "inst=0x%llX func=0x%llX pe=0x%llX",
                  (unsigned long long)instance, (unsigned long long)ufunc,
                  (unsigned long long)peAddr);
        return -4;
    }
    return 0;
}

extern "C" int32_t UE5_CallProcessEventEx(uintptr_t instance, uintptr_t ufunc,
                                          uintptr_t params, uint32_t paramsSize) {
    return CallProcessEventRouted(instance, ufunc, params, paramsSize, false);
}

// The same call for a caller that reports a -5 as "nothing happened": the request never runs once its wait is over.
extern "C" int32_t UE5_CallProcessEventOrDrop(uintptr_t instance, uintptr_t ufunc,
                                              uintptr_t params, uint32_t paramsSize) {
    return CallProcessEventRouted(instance, ufunc, params, paramsSize, /*dropIfAbandoned=*/true, nullptr);
}

extern "C" bool UE5_IsGameThreadHookActive() { return Stark::IsHookActive(); }

int32_t UE5_CallProcessEvent(uintptr_t instance, uintptr_t ufunc, uintptr_t params) {
    LAND_FORWARD(UE5_CallProcessEvent, instance, ufunc, params);
    // Legacy 3-arg export (CE Lua + Mimic's mailbox). Size 0 = no owned copy:
    // callers here pass persistent buffers that outlive the queued request.
    return UE5_CallProcessEventEx(instance, ufunc, params, 0);
}

// [VND584-01] The live half of Ubel::PrepareObjectParams, for an invoke that carries a caller's parameter bytes. The
// engine's own value for a picked object comes from
// KismetSystemLibrary::Conv_ObjectToSoftObjectReference (4.18 to 5.8): building its TSoftObjectPtr assigns the
// object's weak serial -- most objects carry 0 until something holds a weak pointer to them -- and its path. The soft
// pointer's sub-path string (an FString through 5.5, an FUtf8String from 5.6), when it has one, is the engine's allocation and is never freed: ProcessEvent byte-copies
// parameters and never destroys the caller's block, so leaking it is the only way nothing frees it twice.
// extern "C++": this sits inside the file's extern "C" block, and Fern / Mimic link to it by its C++ name.
extern "C++" {
namespace FrierenInvoke {
namespace {
// A function library's CDO and UFunction live as long as the process; resolved once, re-resolved if the cached
// address stops naming the function. A failure is not kept, so a library that loads later is still found.
std::mutex s_convMutex;
uintptr_t  s_ksl = 0, s_conv = 0;
int32_t    s_objOff = -1, s_retOff = -1, s_retSize = 0;
uint32_t   s_convBytes = 0;

bool ResolveConv(std::string& why) {
    if (s_conv) {
        FunctionInfo fi{};
        if (Ubel::ResolveFunctionInfo(s_conv, fi) && fi.name == "Conv_ObjectToSoftObjectReference") return true;
        s_conv = 0;
    }
    const uintptr_t ksl = Aura::FindLiveOrDefaultOf("KismetSystemLibrary");
    if (!ksl) { why = "KismetSystemLibrary not found"; return false; }
    const uintptr_t conv = UE5_FindFunctionByName(Ubel::GetClass(ksl), "Conv_ObjectToSoftObjectReference");
    if (!conv) { why = "KismetSystemLibrary::Conv_ObjectToSoftObjectReference not found"; return false; }
    Ubel::ParamLayout layout;
    std::string capWhy;
    if (!Ubel::CaptureParamLayout(conv, layout, capWhy)) {
        why = "Conv_ObjectToSoftObjectReference's parameters: " + capWhy;
        return false;
    }
    int32_t objOff = -1, retOff = -1, retSize = 0;
    for (const Ubel::ParamField& p : layout.params) {
        if (p.kind == Ubel::ParamKind::Return) { retOff = p.offset; retSize = p.size; }
        else if (p.typeName == "ObjectProperty" && p.size == 8) objOff = p.offset;
    }
    FunctionInfo fi{};
    const bool resolved = Ubel::ResolveFunctionInfo(conv, fi);
    const uint32_t bytes = Ubel::ParamBufferSize(conv, resolved ? fi.parmsSize : 0);
    if (objOff < 0 || retOff < 0 || retSize < 8 || static_cast<uint32_t>(objOff) + 8 > bytes
        || static_cast<uint32_t>(retOff) + static_cast<uint32_t>(retSize) > bytes) {
        why = "Conv_ObjectToSoftObjectReference reads as an unexpected shape";
        return false;
    }
    s_ksl = ksl; s_conv = conv; s_objOff = objOff; s_retOff = retOff; s_retSize = retSize; s_convBytes = bytes;
    return true;
}

bool IsLiveObject(uintptr_t addr) {
    const int32_t idx = Ubel::GetIndex(addr);
    return idx >= 0 && Aura::GetByIndex(idx) == addr;
}

// [VND584-04] ObjectParamOps.interfaceAddress: UObject::GetInterfaceAddress through the measured UClass::Interfaces.
int InterfaceAddress(uintptr_t object, uintptr_t iface, void*, uintptr_t& out, std::string& why) {
    if (!Ubel::ClassInterfacesMeasured()) return -1;
    const bool implemented = Ubel::InterfaceAddressFor(object, Ubel::GetClass(object), iface, Ubel::IsNativeClass(iface),
                                                       ChainReadSuper, ChainListInterfaces, out);
    if (!implemented) why = "its class implements no " + Ubel::GetName(iface);
    return implemented ? 1 : 0;
}

// ctx: the route the invoke itself takes. A static-native target runs off the game thread, so the conversion does
// too (Conv_ObjectToSoftObjectReference is Native|Static, the same class of call); anything else queues both. A queued
// conversion is dropped if it times out: it dereferences the picked object, which may be freed by the time a late
// drain would run it, and its result has no consumer once the invoke was refused.
bool MakeSoftReference(uintptr_t object, void* ctx, std::vector<uint8_t>& out, std::string& why) {
    const bool direct = ctx && *static_cast<const bool*>(ctx);
    uintptr_t ksl = 0, conv = 0;
    int32_t objOff = -1, retOff = -1, retSize = 0;
    uint32_t bytes = 0;
    {
        std::lock_guard<std::mutex> lock(s_convMutex);
        if (!ResolveConv(why)) return false;
        ksl = s_ksl; conv = s_conv; objOff = s_objOff; retOff = s_retOff; retSize = s_retSize; bytes = s_convBytes;
    }
    std::vector<uint8_t> buf(bytes, 0);
    memcpy(buf.data() + objOff, &object, sizeof(object));
    const int32_t rc = direct
        ? UE5_CallProcessEventDirect(ksl, conv, reinterpret_cast<uintptr_t>(buf.data()))
        : CallProcessEventRouted(ksl, conv, reinterpret_cast<uintptr_t>(buf.data()),
                                 static_cast<uint32_t>(buf.size()), /*dropIfAbandoned=*/true);
    if (rc != 0) {
        why = "Conv_ObjectToSoftObjectReference: ProcessEvent returned " + std::to_string(rc);
        return false;
    }
    out.assign(buf.begin() + retOff, buf.begin() + retOff + retSize);
    return true;
}
}  // namespace

// True when the invoke may go ahead; false with `why` when a slot holds an object it cannot pass. A function whose
// parameters cannot be read is sent exactly as before.
bool PrepareObjectParams(uintptr_t ufunc, uint8_t* params, size_t size, bool direct, std::string& why) {
    Ubel::ParamLayout layout;
    std::string capWhy;
    if (!ufunc || !params) return true;
    // Neither case refuses -- nothing says the unread part holds an object -- but both say so, because a picked object
    // there reaches the engine as written, which it reads as a null weak pointer.
    if (!Ubel::CaptureParamLayout(ufunc, layout, capWhy)) {
        if (capWhy != "no parameters")
            LOG_WARN("invoke: the parameters of 0x%llX were not read (%s) -- a weak / soft one goes as written",
                     (unsigned long long)ufunc, capWhy.c_str());
        return true;
    }
    if (layout.truncated)
        LOG_WARN("invoke: %s's struct parameters were read only in part -- a weak / soft member past that goes as "
                 "written", layout.funcName.c_str());
    bool route = direct;
    Ubel::ObjectParamOps ops;
    ops.isLiveObject      = &IsLiveObject;
    ops.makeSoftReference = &MakeSoftReference;
    ops.resolveWeak       = &Ubel::ResolveWeakObjectPtr;
    ops.ctx               = &route;
    ops.interfaceAddress  = &InterfaceAddress;
    int converted = 0;
    const bool ok = Ubel::PrepareObjectParams(layout, params, size, ops, converted, why);
    if (converted > 0)
        LOG_INFO("invoke: %s passes %d picked object(s) as the engine's weak / soft pointer", layout.funcName.c_str(),
                 converted);
    if (!ok) LOG_WARN("invoke: %s refused -- %s", layout.funcName.c_str(), why.c_str());
    return ok;
}
}  // namespace FrierenInvoke
}  // extern "C++"

// Force the game-thread ProcessEvent hook to install NOW (reuses EnsureProcessEventReady's
// call_once, so it is race-safe and idempotent). Normally the hook installs
// lazily on the first invoke; the Live PE profiler (Linie) needs it up before
// any invoke so it can record the game's own PE calls. Returns whether the hook
// is active afterward (false ⇒ vtable-offset detection failed on this game;
// the profiler will record nothing and the UI warns).
extern "C" bool UE5_EnsureGameThreadHook() {
    LAND_FORWARD(UE5_EnsureGameThreadHook);
    EnsureProcessEventReady();          // one-time offset detection + first install attempt
    if (Stark::IsHookActive()) return true;

    // This call is always user-initiated (a feature switching on), so BOTH retries
    // below run forced — the user is standing there waiting and the automatic
    // path's cooldown would read as "the button did nothing".

    // Detection first: the offset can be re-armable because the process had no
    // UObject yet (proxy mode before a scan). Forcing a fresh attempt here is what
    // makes "run a scan, then press Start again" real advice. ([PEHOOKONCE-2026-08-18])
    RunPeDetection(/*force=*/true);
    if (!Stark::PeOffsetUsable(s_processEventOffset.load(std::memory_order_relaxed))) {
        return false;   // still unknown, or terminally failed — nothing to install
    }

    // Then the install. It can fail transiently — e.g. MH_ERROR_MEMORY_ALLOC, when
    // MinHook finds no free block start within its ±1 GB of ProcessEvent this session
    // (MAX_MEMORY_RANGE; Stark logs the window's map when it happens, [MH-PRERESERVE-PROXY]).
    // Retry through the ONE install path. Stark::InstallHook is idempotent +
    // mutex-guarded, so repeated clicks safely re-attempt.
    TryInstallGameThreadHook(/*force=*/true);
    return Stark::IsHookActive();
}

// ProcessEvent vtable offset once detected (>=0), or one of Stark's two negative
// sentinels: kPeOffsetNotDetected (-2) = not known YET, re-armed, a scan may fix
// it; kPeOffsetFailed (-1) = terminal for this process. Lets the UI advise the
// right remedy instead of collapsing three different causes into one message.
extern "C" int UE5_GetProcessEventOffset() {
    LAND_FORWARD(UE5_GetProcessEventOffset);
    return s_processEventOffset.load(std::memory_order_relaxed);
}

// Direct call entry point — bypasses the game-thread QUEUE for callers (e.g.
// Mimic::HandleInvoke) that have independently verified the function is safe to
// call off-thread.
//
// It never drains GameThreadDispatch's queue. MinHook patches ProcessEvent's
// prologue, so calling the address read out of the vtable would land in
// HookedProcessEvent — on a pipe lane or the Mimic polling thread — and its drain
// would execute requests that were queued precisely because they are NOT safe
// off-thread. So on BOTH branches below the patched address goes through the
// trampoline, and an override's fail-open call runs under Stark::CallAddressAsOwnSEH's own-PE-call
// mark -- so when AActor::ProcessEvent calls Super::ProcessEvent, which IS the
// patched address, the detour sees InOwnPeCall() and does not drain
// ([A3-ST1-SUPER-DRAIN]). The SEH frame and that mark live in Stark's helper pair
// (CallAddressSEH / CallAddressAsOwnSEH).
int32_t UE5_CallProcessEventDirect(uintptr_t instance, uintptr_t ufunc, uintptr_t params) {
    LAND_FORWARD(UE5_CallProcessEventDirect, instance, ufunc, params);
    if (!instance || !ufunc) return -1;

    // Lazy, race-safe one-time detection + hook install.
    EnsureProcessEventReady();
    const int peOffset = s_processEventOffset.load(std::memory_order_relaxed);
    if (!Stark::PeOffsetUsable(peOffset)) return -3;

    // Same refusal as the queued path: while the validator's verdict stands, this
    // offset receives none of the game's own ProcessEvent traffic, so calling it is
    // calling a known-wrong virtual. This entry point has no queue to fall back to,
    // so it is the one that would actually make the call. Lifted by the next
    // validation that passes. ([PEHOOK-2026-08-17])
    if (s_peOffsetDistrusted.load(std::memory_order_relaxed)) return -3;

    uintptr_t vtable = 0;
    if (!Macht::ReadSafe(instance, vtable) || !vtable) return -2;

    uintptr_t peAddr = 0;
    if (!Macht::ReadSafe(vtable + peOffset, peAddr) || !peAddr) return -3;

    // If this instance's ProcessEvent is the very address MinHook patched, call
    // the trampoline instead — otherwise we re-enter our own detour off the game
    // thread and its drain runs the queue. When the addresses DIFFER the class
    // overrides ProcessEvent, that slot was never patched, and the trampoline
    // would silently run the base implementation instead of the override — so we
    // fail open to the resolved address, which is the correct one.
    if (Stark::ShouldUseTrampoline(peAddr, Stark::HookedAddress(), Stark::HasOriginal())) {
        LOG_INFO("UE5_CallProcessEventDirect: inst=0x%llX func=0x%llX pe=0x%llX "
                 "(via trampoline — not re-entering our hook)",
                 (unsigned long long)instance, (unsigned long long)ufunc,
                 (unsigned long long)peAddr);
        return Stark::CallOriginalSEH(instance, ufunc, params);
    }

    LOG_INFO("UE5_CallProcessEventDirect: inst=0x%llX func=0x%llX pe=0x%llX (caller-asserted safe)",
             (unsigned long long)instance, (unsigned long long)ufunc,
             (unsigned long long)peAddr);

    // [A3-ST1-SUPER-DRAIN] Failing open to the override is right -- but the override is not the end of
    // the call. AActor::ProcessEvent (every actor) calls Super::ProcessEvent, which IS the address
    // MinHook patched, so an unmarked call re-enters our detour here, on the mailbox thread, with
    // InOwnPeCall() false -- and its drain runs every queued request off the game thread: the crash
    // class the trampoline branch above avoids, one frame down. The helper holds the same "our own
    // PE call" mark CallOriginalSEH does.
    // ⛔ Not the trampoline (it skips AActor's world, GC and delegate checks), and not a queue (it
    // brings back the idle-menu timeouts): the recorded harmful fixes.
    const int32_t rc = Stark::CallAddressAsOwnSEH(peAddr, instance, ufunc, params);
    if (rc == -4)
        LOG_ERROR("UE5_CallProcessEventDirect: EXCEPTION during direct ProcessEvent call!");
    return rc;
}

// === Mailbox ===

uintptr_t UE5_GetMailboxAddr() {
    LAND_FORWARD(UE5_GetMailboxAddr);
    return Mimic::GetAddress();
}

// === Pipe Server ===

// [DUMPER-SECOND-COPY-AUTOSTART] This copy's server, unless a later copy has taken over -- under the start lock
// Land::BeginYield takes too, so a take-over cannot fall between the check and the start.
// `unlessStopped`: refuse once a stop raised the shutdown flag, which the server's start would clear.
static bool StartServerUnlessHandedOver(const char* who, bool unlessStopped = false) {
    const auto startLock = Land::LockStart();
    if (Land::RefusesStart(Land::State())) {
        LOG_INFO("%s: this copy handed the process to a later copy of the dumper -- not serving", who);
        return false;
    }
    if (unlessStopped && Tot::ShutdownRequested()) {
        LOG_INFO("%s: this copy was stopped -- not serving", who);
        return false;
    }
    return s_pipeServer.Start();
}

// One watcher at a time. Re-entering UE5_StartPipeServer (CE Lua can call it by hand)
// must not stack threads that all race to Start() the same server; a start that defers after the
// watcher ended needs one of its own.
static std::atomic<bool> s_claimWatcherStarted{false};

// Detach-on-destroy per Routine's contract: at process exit Windows has already stopped
// every other thread, so there is nothing to join, only a handle to release.
static Routine::SafeThread s_claimWatcher;

// Wait for whoever holds the pipe to let go, then take it. A wait already under way is joined.
static void WatchForPipeAndClaim(DWORD holderPid, bool downBefore) {
    // Left up by the stop before this start, the flag would end the wait at its first look.
    if (downBefore) Tot::ResetShutdown();
    bool expected = false;
    if (!s_claimWatcherStarted.compare_exchange_strong(expected, true)) return;
    s_claimWatcher = std::thread([holderPid]() {
        Routine::RunThreadGuarded("PipeClaimWatcher", [holderPid] {
            int waitedMs = 0;
            switch (Voll::WatchPipe(waitedMs)) {
                case Voll::WatchEnd::ShutDown:
                    LOG_INFO("PipeClaimWatcher: shutdown requested — stopping without claiming");
                    break;
                case Voll::WatchEnd::Freed: {
                    const bool ok = StartServerUnlessHandedOver("PipeClaimWatcher", /*unlessStopped=*/true);
                    if (!ok && (Land::RefusesStart(Land::State()) || Tot::ShutdownRequested())) break;
                    LOG_WARN("PipeClaimWatcher: pipe freed by PID %lu after %d ms — claimed it: %s",
                             static_cast<unsigned long>(holderPid), waitedMs,
                             ok ? "server started" : "Start() FAILED");
                    break;
                }
                case Voll::WatchEnd::GaveUp:
                    LOG_WARN("PipeClaimWatcher: PID %lu still holds the pipe after %d s — giving up. "
                             "This process has NO pipe server; nothing can connect to it.",
                             static_cast<unsigned long>(holderPid), waitedMs / 1000);
                    break;
            }
        });
        s_claimWatcherStarted.store(false);
    });
}

bool UE5_StartPipeServer() {
    LAND_FORWARD(UE5_StartPipeServer);
    // This copy already serves (CE Lua can call the export by hand after auto-start ran). Asked
    // first because the probe below cannot tell this server from another copy's when every
    // instance is busy. [PIPE-PER-PROCESS-2026-11-06]
    if (s_pipeServer.IsRunning()) {
        LOG_INFO("UE5_StartPipeServer: this copy already serves the pipe — nothing to do");
        return true;
    }
    if (Land::RefusesStart(Land::State())) {
        LOG_WARN("UE5_StartPipeServer: this copy handed the process to a later copy of the dumper -- not serving");
        return false;
    }
    // [DUMPER-SECOND-COPY-AUTOSTART] An earlier copy of the dumper here gives way before the probe below asks who holds
    // the pipe: the later copy always takes over. Here rather than before the scan, so the
    // earlier copy keeps serving while this one scans; its mailbox is then served by this copy (Land).
    const bool downBefore = Tot::ShutdownRequested();   // left up by an earlier stop; the server's start clears it
    Land::RetireEarlierCopies();
    if (Land::RefusesStart(Land::State())) {
        LOG_WARN("UE5_StartPipeServer: a later copy of the dumper took over from this one during its take-over pass "
                 "-- not serving");
        return false;
    }

    // Who, if anyone, already owns the pipe? Not merely whether it EXISTS: skipping for good on
    // a yes would, on a self-relaunching title, defer to the process that is in the middle of
    // dying and never serve again. [RELAUNCHPIPE-2026-08-19]
    // The name is this process's own, so a holder is a second copy of the DLL here, or a
    // process that created this process's name.
    HANDLE testPipe = CreateFileW(
        Voll::OwnPipeName().c_str(),
        GENERIC_READ, 0, nullptr,
        OPEN_EXISTING, 0, nullptr);

    const bool opened = (testPipe != INVALID_HANDLE_VALUE);
    const DWORD probeErr = opened ? 0 : GetLastError();
    // ERROR_PIPE_BUSY is a server with every instance taken, not "no pipe": the holder stays
    // unknown (0), and an unknown holder defers.
    const bool exists = Voll::ProbeFoundServer(opened, probeErr);
    DWORD holderPid = 0;
    if (opened) {
        ULONG pid = 0;
        if (GetNamedPipeServerProcessId(testPipe, &pid)) holderPid = static_cast<DWORD>(pid);
        CloseHandle(testPipe);
    }

    // Shut down since this start began (the pass can wait a minute): the server's start would clear that.
    if (!downBefore && Tot::ShutdownRequested()) {
        LOG_WARN("UE5_StartPipeServer: this copy was shut down while it started -- not serving");
        return false;
    }

    // A restart after a Stop whose drain timed out (CE untick, then re-tick): this copy's own
    // connections still hold their instances, so the probe reads busy. Deferring would defer to
    // ourselves and publish READY with nobody listening. Fern serves the name again beside them,
    // and its first-instance check logs the shared name.
    if (!opened && probeErr == ERROR_PIPE_BUSY && s_pipeServer.HasStragglerConnections()) {
        LOG_WARN("UE5_StartPipeServer: every instance is busy with this copy's connections from "
                 "before its last stop — restarting the server beside them");
        return StartServerUnlessHandedOver("UE5_StartPipeServer");
    }

    switch (Voll::DecideStart(exists, holderPid, GetCurrentProcessId())) {
        case Voll::StartAction::StartNow:
            return StartServerUnlessHandedOver("UE5_StartPipeServer");

        case Voll::StartAction::AlreadyOurs:
            // [DUMPER-SECOND-COPY-AUTOSTART] The holder is the earlier copy this copy is still taking over from, whose
            // shutdown has not reached its pipe yet: claim the pipe when it lets go rather than serve nothing.
            if (Land::RetireInFlight()) {
                LOG_WARN("UE5_StartPipeServer: the copy being taken over still serves the pipe -- watching for it to "
                         "free");
                WatchForPipeAndClaim(holderPid, downBefore);
                return true;
            }
            LOG_INFO("UE5_StartPipeServer: another copy of UE5Dumper in this process already serves "
                     "the pipe — nothing to do");
            return true;

        case Voll::StartAction::DeferAndWatch:
        default:
            // ⚠ Still returns TRUE, deliberately. Both callers map this straight onto
            // g_invokeMailbox.initState, so a false here would publish INIT_FAILED while a pipe
            // server IS up in this process (another copy's). The deferral is not permanent:
            // the watcher claims the pipe as soon as the holder lets go.
            LOG_WARN("UE5_StartPipeServer: pipe is held by PID %lu (0: every instance busy, holder "
                     "unknown) — deferring, and watching for it to free (this copy has no server "
                     "until then)",
                     static_cast<unsigned long>(holderPid));
            WatchForPipeAndClaim(holderPid, downBefore);
            return true;
    }
}

void UE5_StopPipeServer() {
    // [DUMPER-SECOND-COPY-AUTOSTART] Not forwarded, for UE5_Shutdown's reason: this copy's server stopped with its
    // hand-off, and the copy that took over is not this caller's to stop.
    if (Land::RefusesStart(Land::State())) {
        LOG_INFO("UE5_StopPipeServer: this copy handed the process to a later copy of the dumper -- nothing to stop");
        return;
    }
    // The server's stop raises the shutdown flag, which ends every hold's worker: end the holds with them. Only when
    // there is a server to stop, or a start still waiting for the pipe -- the flag comes down again when one starts.
    bool stopping = false;
    {
        // The start lock, so a waiting start either has its server up here or sees the flag and starts none.
        const auto startLock = Land::LockStart();
        stopping = s_pipeServer.IsRunning() || s_claimWatcherStarted.load();
        if (stopping) Tot::RequestShutdown();
    }
    if (stopping) {
        ReleaseWorkerHolds();
        std::ignore = Schlacht::SetEnabled(false, Schlacht::kOwnerNone);   // 0 by contract; it logs what it left hidden
    }
    s_pipeServer.Stop();
}

bool UE5_IsPipeConnected() {
    LAND_FORWARD(UE5_IsPipeConnected);
    return s_pipeServer.IsClientConnected();
}

} // extern "C"
