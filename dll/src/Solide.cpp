// ============================================================
// Solide — ゾリーデ (剣士 — blindfold swordsman, "solid")
// ForceField / stealth-meter hold: hold a discovered reflected field
// (bool / ObjectProperty-null / numeric) at a value across all live instances of
// a class via a write-on-drift re-assert worker. Contract: Solide.h.
//
// The multi-instance sibling of Hemmung (absolute-value hold): same s_mutex +
// s_workerMutex two-lock split, same worker (write-on-drift, base capture), same
// "re-resolve the pool every tick" discipline. The objects a hold wrote are remembered for
// its release, each with its place (index, class) and name, checked before it is written.
// Self-contained (Path B): only public Solitar/Ubel/Aura/Macht + DynOff.
// ============================================================

#define LOG_CAT "WALK"
#include "Sein.h"
#include "Solide.h"
#include "Solitar.h"   // SetActorBool / GetActorBool / PR_ERR_WRITE (bool kind reuse)
#include "Grimoire.h"
#include "Macht.h"
#include "Aura.h"
#include "Tot.h"     // Tot::MarkBackgroundWorker — re-assert worker ignores per-command cancel
#include "Routine.h"   // Routine::ReassertLoop — shared sliced-sleep + guarded tick
#include "Ubel.h"

extern uint32_t g_cachedUEVersion;   // [VND583-DOC D7-04] a weak null's ObjectIndex (WeakNullObjectIndexFor)

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <unordered_map>

// &GWorld — deref once for UWorld* (defined in Frieren.cpp; same as Hemmung/Solitar).
extern uintptr_t g_cachedGWorld;

namespace {

using namespace Solide;

// Which object an address stood for. An address alone does not say: the block, and the GObjects index with it, goes to
// another object once this one is destroyed.
struct Place {
    int32_t   index = -1;
    uintptr_t cls   = 0;
    bool operator==(const Place&) const = default;
};

// ---- active hold-jobs (survive UI reconnect; end with a release or the DLL's shutdown) ----
struct Job {
    std::string className;
    std::string fieldName;
    int32_t     kind  = K_BOOL;
    double      value = 0.0;      // desired (bool: 1/0; numeric: absolute)
    std::string fieldKey;          // fieldName lower-cased: Ubel::FindField ignores case, so two spellings are one field
    // The objects this job holds. Their original values, which the release puts back, are s_originals'. An object-null
    // hold has none: the old pointer may be stale by then.
    struct Owner {
        Place place;
        bool  reached = false;   // written or found right on the last tick; false once the pool's cap leaves it out
    };
    std::unordered_map<uintptr_t, Owner> owners;
    // Why an instance that has the field was not held on the last tick (0 = none was refused): a wrong type, a pointer
    // ObjectNullShapeFor refuses, a value the field cannot hold, a failed write.
    int32_t     lastRefusal = 0;
    // Last-tick stats (for the UI badge + Locate handoff).
    int32_t     held         = 0;
    uintptr_t   sampleOwner  = 0;
    int32_t     sampleOffset = -1;
    // Last tick's pool hit the cap → `held` is a floor.
    bool        poolTruncated = false;
    int32_t     templatesSkipped = 0;   // ForcedFieldInfo::templatesSkipped
};
std::vector<Job> s_jobs;

// What a field held before any job forced it, by field (Job::fieldKey) and object. One per field of an object, not one
// per job: two holds can cover the same field ("Enemy" and "BP_Enemy_C"), either can meet a new spawn first, and the
// second to do so would take the first one's forced value for the original.
struct Original {
    Place    place;
    uint64_t name    = 0;   // FName, raw. A new object of the same class in the same place has another; so has a renamed one
    uint64_t raw     = 0;   // a bool's value (1 / 0), or a numeric field's own BYTES: an int64 past 2^53 does not survive a double
    uint64_t written = 0;   // what a job last left in the field, in the same form
};
std::unordered_map<std::string, std::unordered_map<uintptr_t, Original>> s_originals;

std::mutex        s_mutex;        // serializes ops (pipe thread + worker)
Routine::SafeThread       s_worker;   // detaches at process exit, never terminates
// Guards worker start/stop join. Lock order: s_workerMutex outer, s_mutex inner --
// never take s_workerMutex while holding s_mutex, and release s_mutex before a stop:
// the join waits on a worker tick that takes s_mutex.
std::mutex        s_workerMutex;
std::atomic<bool> s_workerStop{false};

// ---- low-level reads (copied from Hemmung; public APIs only) ----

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

std::string ToLower(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

// ---- numeric type classification (MVP: float/double + int32/int64/byte) ----

bool IsFloatType(const std::string& t) {
    return t == "FloatProperty" || t == "DoubleProperty";
}
// IsIntType lives in Solide.h, derived from IntWidthOf so the gate and the
// width/sign table cannot drift apart.

// How many bytes a held numeric field takes; 0 = not one we hold. By the property's TYPE alone: FFloatProperty is a
// float and FDoubleProperty a double in every engine version.
int32_t NumericWidthOf(const std::string& t) {
    if (IsFloatType(t)) return t == "DoubleProperty" ? 8 : 4;
    return IntWidthOf(t).bytes;
}

// The bytes the field holds once `value` is in it. False when the field cannot represent the value: an int8 asked to
// hold 200 would hold something else, and a float asked to hold 1e300 would hold infinity.
// The hold compares these bytes, never the numbers: a tolerance calls a field held that was never written (0.00005
// over 0), and a NaN is within or beyond none.
bool EncodeNumeric(const std::string& t, double value, uint64_t& raw) {
    raw = 0;
    if (t == "DoubleProperty") { std::memcpy(&raw, &value, 8); return true; }
    if (IsFloatType(t)) {
        if (std::fabs(value) > FLT_MAX) return false;
        const float f = static_cast<float>(value);
        std::memcpy(&raw, &f, 4);
        return true;
    }
    const IntWidth w = IntWidthOf(t);
    double lo = 0.0, hi = 0.0;
    IntRangeOf(w, lo, hi);
    if (w.bytes == 0 || !(value >= lo && value <= hi)) return false;
    const int64_t r = std::llround(value);
    std::memcpy(&raw, &r, static_cast<size_t>(w.bytes));   // little-endian: the low bytes are the narrower integer
    return true;
}

// ---- originals (caller holds s_mutex) ----

uint64_t RawNameOf(uintptr_t obj) {
    uint32_t comparison = 0, number = 0;
    (void)Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, comparison);
    (void)Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME + DynOff::FNAME_NUMBER, number);
    return (static_cast<uint64_t>(number) << 32) | comparison;
}

bool StillThere(uintptr_t obj, const Place& place) {
    return Aura::GetByIndex(place.index) == obj && Ubel::GetClass(obj) == place.cls;
}

// Is `o` this object's, whose field reads `cur`? With the place the same, another name is another object -- unless the
// field still reads what a job wrote. That is the held object renamed, or a new one whose own value is the forced one,
// and nothing here tells them apart. Taken for the first: taking `cur` for a renamed object's original would keep it
// forced for good.
bool IsOriginalOf(const Original& o, uintptr_t obj, const Place& place, uint64_t cur) {
    return o.place == place && (o.name == RawNameOf(obj) || o.written == cur);
}

// The field reads `cur` and not what a job left there: the game wrote it. A first write is no such thing, nor is the
// value of another hold on the same field.
bool GameWroteLocked(const Job& job, uintptr_t obj, const Place& place, uint64_t cur) {
    const auto field = s_originals.find(job.fieldKey);
    if (field == s_originals.end()) return false;
    const auto o = field->second.find(obj);
    return o != field->second.end() && IsOriginalOf(o->second, obj, place, cur) && o->second.written != cur;
}

// The field read `cur` and now reads `written`: this job holds the object.
void RememberLocked(Job& job, uintptr_t obj, const Place& place, uint64_t cur, uint64_t written) {
    const auto [it, isNew] = s_originals[job.fieldKey].try_emplace(obj);
    Original& o = it->second;
    if (isNew || !IsOriginalOf(o, obj, place, cur)) { o.place = place; o.raw = cur; }
    o.name = RawNameOf(obj);
    o.written = written;
    job.owners[obj] = Job::Owner{ place, true };
}

// Another job writes this object's field on every tick. One whose pool no longer reaches it does not count: nothing
// would ever put that job's value in place of the one being released.
bool HeldByAnotherLocked(const Job& job, uintptr_t obj, const Place& place) {
    return std::any_of(s_jobs.begin(), s_jobs.end(), [&](const Job& j) {
        if (&j == &job || j.fieldKey != job.fieldKey) return false;
        const auto o = j.owners.find(obj);
        return o != j.owners.end() && o->second.reached && o->second.place == place;
    });
}

// Drops the objects that are gone, and those another release already put back, so that no original is written into
// whatever takes the address next.
void ForgetGoneLocked(Job& job) {
    auto& originals = s_originals[job.fieldKey];
    for (auto it = job.owners.begin(); it != job.owners.end(); ) {
        const auto o = originals.find(it->first);
        const bool known = o != originals.end();
        if ((known || job.kind == K_OBJECT_NULL) && StillThere(it->first, it->second.place)) { ++it; continue; }
        if (known && !StillThere(it->first, o->second.place)) originals.erase(o);
        it = job.owners.erase(it);
    }
}

// ---- local-pawn resolution (for FindStealthMeter; copied from Hemmung) ----

uintptr_t ResolveLocalPC(uintptr_t world) {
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

    // [FINDINSTANCE-INTERNAL-SUBSTRING-FALLBACKS] By derivation, the local player's controller first.
    return Aura::ScanForLocalPlayerController().pc;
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

// ---- per-instance apply ----

// What two holds on one field share: its name, letter case ignored. A fixed array's first value goes by two names, the
// property's own and `Stats[0]`, and is one field.
std::string PlainNameOf(const std::string& fieldName) {
    std::string property;
    int32_t index = -1;
    return Ubel::SplitValueName(fieldName, property, index) && index == 0 ? property : fieldName;
}
std::string FieldKeyOf(const char* fieldName) { return PlainNameOf(ToLower(fieldName)); }

// Solitar finds a bool by its property's name and adds that property's offset to the object. For a later value of a
// fixed array the address it adds to is that many values on.
uintptr_t BoolBase(uintptr_t obj, const FieldInfo& fi, int32_t index) {
    return index > 0 ? obj + static_cast<uintptr_t>(index) * static_cast<uintptr_t>(fi.Size) : obj;
}

// Apply one job on one live object. Returns true when the field
// resolved on this object and every write it needed succeeded (counts toward
// "N held"); fills sample owner/offset. `refusal` says why a field that IS there is not held.
// The original is remembered only then: a field this job never wrote is the game's, and goes on changing.
bool ApplyToInstance(Job& job, uintptr_t obj, const Place& place,
                     bool* drifted, uintptr_t& sampleOwner, int32_t& sampleOffset,
                     int32_t& refusal) {
    sampleOwner = 0; sampleOffset = -1; refusal = 0;
    const uintptr_t cls = place.cls;

    // Exact field name only — the forced name comes from Property Search / the stealth
    // finder as an exact leaf name, so the fuzzy "contains" fallback (which could hit a
    // same-prefix field like HealthRegenRate) is refused.
    FieldInfo fi{};
    int32_t index = -1;
    if (!Ubel::FindValue(cls, job.fieldName, fi, index) || fi.Offset < 0) return false;
    uintptr_t addr = obj + static_cast<uintptr_t>(fi.Offset);

    if (job.kind == K_BOOL) {
        // Solitar's own lookup falls back to a name that merely contains this one, and does not ask an exact match for
        // its type: both are settled here, before it is called.
        if (fi.TypeName != "BoolProperty") { refusal = FR_ERR_REFLECT; return false; }
        const uintptr_t base = BoolBase(obj, fi, index);
        int32_t cur = Solitar::GetActorBool(base, cls, fi.Name.c_str());
        if (cur < 0) {
            // A readable byte whose bit cannot be told is a refusal; an unreadable one is an instance going away.
            uint8_t probe = 0;
            if (Macht::ReadSafe(addr, probe)) refusal = FR_ERR_REFLECT;
            return false;
        }
        bool desired = job.value != 0.0;
        // Report drift (the game re-wrote the bit off our target) for telemetry
        // parity with the numeric/object-null branches — the "game keeps
        // re-writing it" LOG_WARN is the in-field "this lever is a no-op" signal.
        const bool gameWrote = GameWroteLocked(job, obj, place, static_cast<uint64_t>(cur));
        if (((cur != 0) != desired) && gameWrote && drifted) *drifted = true;
        int32_t rc = Solitar::SetActorBool(base, cls, fi.Name.c_str(), desired);
        if (rc < 0) {
            if (rc == Solitar::PR_ERR_WRITE) refusal = FR_ERR_WRITE;
            return false;
        }
        RememberLocked(job, obj, place, static_cast<uint64_t>(cur), static_cast<uint64_t>(desired));
        sampleOwner = obj; sampleOffset = fi.Offset;
        return true;
    }

    if (job.kind == K_OBJECT_NULL) {
        // A strong ObjectProperty, or -- [VND583-DOC D7-04] -- a WeakObjectProperty: in every version a weak
        // pointer with SerialNumber 0 is UE's explicit null, not a reference to the GObjects[0] slot. Soft /
        // Lazy stay refused (Solide::ObjectNullShapeFor says why).
        const ObjectNullShape shape = ObjectNullShapeFor(fi.TypeName, fi.Size);
        if (shape == ObjectNullShape::Refused) { refusal = FR_ERR_WEAK_PTR; return false; }
        sampleOwner = obj; sampleOffset = fi.Offset;
        const auto owner = job.owners.find(obj);
        const bool wasNull = owner != job.owners.end() && owner->second.place == place;   // a first write is no drift
        if (shape == ObjectNullShape::Weak) {
            int32_t idx = 0, serial = 0;
            if (!Macht::ReadSafe(addr, idx) || !Macht::ReadSafe(addr + 4, serial)) return false;
            if (serial != 0) {   // not null yet: write the value FWeakObjectPtr::Reset() writes
                const int32_t nul[2] = { WeakNullObjectIndexFor(g_cachedUEVersion), 0 };
                if (!Macht::WriteBytes(addr, nul, sizeof(nul))) {   // [SOLIDEHELD-2026-08-21]
                    refusal = FR_ERR_WRITE;
                    return false;
                }
                if (drifted && wasNull) *drifted = true;
            }
            job.owners[obj] = Job::Owner{ place, true };
            return true;
        }
        uintptr_t cur = 0;
        if (!Macht::ReadSafe(addr, cur)) return false;
        if (cur != 0) {
            uintptr_t z = 0;
            // A FAILED write must not count as held, or an unwritable instance is reported
            // as one of "N held". [SOLIDEHELD-2026-08-21]
            if (!Macht::WriteBytes(addr, &z, sizeof(uintptr_t))) {
                refusal = FR_ERR_WRITE;
                return false;
            }
            if (drifted && wasNull) *drifted = true;
        }
        job.owners[obj] = Job::Owner{ place, true };
        return true;
    }

    // K_NUMERIC
    const int32_t width = NumericWidthOf(fi.TypeName);
    if (width == 0) { refusal = FR_ERR_REFLECT; return false; }
    uint64_t cur = 0;
    if (!Macht::ReadBytesSafe(addr, &cur, static_cast<size_t>(width))) return false;
    uint64_t target = 0;
    // The write RESULT decides whether this instance is held: a value the field cannot represent is written nowhere,
    // so counting the instance would report "held on N instances" over an unchanged field. [SOLIDEHELD-2026-08-21]
    if (!EncodeNumeric(fi.TypeName, job.value, target)) { refusal = FR_ERR_WRITE; return false; }
    if (cur != target) {
        if (!Macht::WriteBytes(addr, &target, static_cast<size_t>(width))) { refusal = FR_ERR_WRITE; return false; }
        if (drifted && GameWroteLocked(job, obj, place, cur)) *drifted = true;
    }
    RememberLocked(job, obj, place, cur, target);
    sampleOwner = obj; sampleOffset = fi.Offset;
    return true;
}

// Puts one object's original back. By the field's own type, not the job's kind. False = the write failed.
bool RestoreInstance(const Job& job, uintptr_t obj, const Original& o) {
    const uintptr_t cls = o.place.cls;
    FieldInfo fi{};
    int32_t index = -1;
    if (!Ubel::FindValue(cls, job.fieldName, fi, index) || fi.Offset < 0) return true;
    if (fi.TypeName == "BoolProperty") {
        const uintptr_t base = BoolBase(obj, fi, index);
        const int32_t cur = Solitar::GetActorBool(base, cls, fi.Name.c_str());
        if (cur < 0 || !IsOriginalOf(o, obj, o.place, static_cast<uint64_t>(cur))) return true;
        return Solitar::SetActorBool(base, cls, fi.Name.c_str(), o.raw != 0) != Solitar::PR_ERR_WRITE;
    }
    const size_t width = static_cast<size_t>(NumericWidthOf(fi.TypeName));
    const uintptr_t addr = obj + static_cast<uintptr_t>(fi.Offset);
    uint64_t cur = 0;
    if (width == 0 || !Macht::ReadBytesSafe(addr, &cur, width) || cur == o.raw || !IsOriginalOf(o, obj, o.place, cur)) return true;
    return Macht::WriteBytes(addr, &o.raw, width);
}

// Ends one job's hold: every live object it holds gets its original back, unless another job goes on writing that
// field of it -- then the last of them to end does it. By the job's own list, not a pool walk: spawns that took lower
// GObjects indices since can have pushed an object it held out of the pool's first N, and one missed here keeps the
// forced value for good. The caller removes the job.
// `restore` false writes nothing, and forgets the originals all the same.
void ReleaseJobLocked(Job& job, bool restore = true) {
    auto& originals = s_originals[job.fieldKey];
    int32_t failed = 0;
    for (const auto& [obj, owner] : job.owners) {
        const auto o = originals.find(obj);
        if (o == originals.end() || !(o->second.place == owner.place) || HeldByAnotherLocked(job, obj, owner.place)) continue;
        if (restore && StillThere(obj, owner.place) && !RestoreInstance(job, obj, o->second)) ++failed;
        originals.erase(o);
    }
    job.owners.clear();
    if (originals.empty()) s_originals.erase(job.fieldKey);
    if (failed > 0)
        LOG_WARN("Solide: %s::%s released, but %d instance(s) could not be restored (the write failed) and keep the "
                 "forced value", job.className.c_str(), job.fieldName.c_str(), failed);
}

// Apply one job across the live instance pool (caller holds s_mutex).
void ApplyJobLocked(Job& job, bool* drifted) {
    int32_t held = 0, refusal = 0;
    uintptr_t sampleOwner = 0; int32_t sampleOffset = -1;
    for (auto& owner : job.owners) owner.second.reached = false;
    // The class AND every subclass of it. A Property Search row for an
    // INHERITED field is keyed to the class that DECLARES it — `Aura` sets
    // match.className = definingName so the row can say "inherited by 4822"
    // instead of listing 4822 near-identical rows — so an exact-name pool for
    // e.g. "Actor" would resolve essentially nothing and the hold would silently
    // hold nothing. Subclass semantics are what the row already claims.
    //
    // NOT exactMatch=false: that is a case-insensitive SUBSTRING match on the
    // class NAME, so "Enemy" would capture "EnemyProjectile". FindInstancesDerivedFrom walks
    // the super chain, so "EnemyProjectile" is captured only if it genuinely
    // derives from "Enemy", which is when it SHOULD be.
    //
    // The client that asked for it does not cut the walk short by leaving: a hold is judged by the instances it met,
    // and an empty pool would let a value every one of them refuses through as "armed".
    const Tot::CancelContextScope immune(Tot::CancelContext{ nullptr, true });
    auto rset = Aura::FindInstancesDerivedFrom(job.className, Grimoire::SOLIDE_MAX_INSTANCES);
    Aura::TemplateOuterMemo outerMemo;
    for (const auto& r : rset.results) {
        // Aura already drops templates (it has to, before its cap). Kept as the
        // local invariant: ApplyToInstance must never write a template, whose value every
        // later spawn copies. [LISTINSTANCES-KEEPS-TEMPLATES]
        if (!r.addr || Aura::TemplateOf(r.addr, outerMemo).kind != Aura::TemplateKind::None) continue;
        const Place place{ r.index, Ubel::GetClass(r.addr) };
        if (!place.cls) continue;
        uintptr_t so = 0; int32_t soff = -1, ref = 0;
        if (ApplyToInstance(job, r.addr, place, drifted, so, soff, ref)) {
            ++held;
            if (!sampleOwner && so) { sampleOwner = so; sampleOffset = soff; }
        } else if (ref != 0) {
            refusal = ref;   // the field is there, and refused or not writable on this instance
        }
    }
    job.held = held;
    job.sampleOwner = sampleOwner;
    job.sampleOffset = sampleOffset;
    job.lastRefusal = refusal;
    // Without it, "held: 0" and "held: 256 of who-knows-how-many" are
    // indistinguishable.
    job.poolTruncated = rset.truncated;
    job.templatesSkipped = rset.templatesSkipped;
    ForgetGoneLocked(job);
}

bool AnyJobLocked() { return !s_jobs.empty(); }

void ReleaseEveryJobLocked(bool restore) {
    while (!s_jobs.empty()) {
        ReleaseJobLocked(s_jobs.back(), restore);
        s_jobs.pop_back();
    }
}

// By either name of an array's first value: two jobs on it would write it in turn.
std::vector<Job>::iterator FindJobLocked(const std::string& cls, const std::string& field) {
    const std::string plain = PlainNameOf(field);
    return std::find_if(s_jobs.begin(), s_jobs.end(), [&](const Job& j) {
        return j.className == cls && PlainNameOf(j.fieldName) == plain;
    });
}

// ---- re-assert worker (identical discipline to Hemmung) ----

void WorkerLoop() {
    // The loop's discipline lives in Routine::ReassertLoop. Only the tick is ours.
    int driftCount = 0;
    Routine::ReassertLoop("Solide", Grimoire::SOLIDE_REASSERT_MS, s_workerStop, [&] {
        std::lock_guard<std::mutex> lk(s_mutex);
        if (!AnyJobLocked()) return;
        bool drifted = false;
        for (auto& job : s_jobs) {
            const int32_t refusedBefore = job.lastRefusal;
            ApplyJobLocked(job, &drifted);
            // A Set with no instance to refuse it was answered "armed": this is the first that is known of it.
            if (job.held == 0 && job.lastRefusal != 0 && refusedBefore == 0)
                LOG_WARN("Solide: %s::%s is held on no instance: every one there refuses it (code %d)",
                         job.className.c_str(), job.fieldName.c_str(), job.lastRefusal);
        }
        if (drifted) {
            ++driftCount;
            if (driftCount <= 5 || driftCount % 100 == 0)
                LOG_WARN("Solide: re-asserted forced field(s) (drift #%d) — the game keeps "
                         "re-writing them; the hold is being maintained against it.", driftCount);
        }
    });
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
    s_worker.join();
}

} // namespace

namespace Solide {

int32_t AddForce(const char* className, const char* fieldName, int32_t kind, double value) {
    if (!className || !*className || !fieldName || !*fieldName) return FR_ERR_BAD_ARGS;
    if (kind < K_BOOL || kind > K_NUMERIC) return FR_ERR_BAD_KIND;
    if (kind == K_NUMERIC && !std::isfinite(value)) return FR_ERR_BAD_ARGS;   // no field is held at a NaN or an infinity
    if (!g_cachedGWorld) return FR_ERR_NOT_INIT;

    std::lock_guard<std::mutex> wlk(s_workerMutex);   // outer: s_mutex nests inside, released before the worker starts
    if (Routine::RefusedByShutdown("Solide")) return FR_ERR_NOT_INIT;
    int32_t held = 0;
    int32_t refusal = 0;      // non-zero: resolved instances, refused on every one
    bool    keepArmed = true; // false only when a NEW job is dropped again below
    {
        std::lock_guard<std::mutex> lk(s_mutex);
        auto it = FindJobLocked(className, fieldName);
        bool newlyAdded = false;
        Job before;                // a hold already there, as it was: a refused Set puts it back
        if (it == s_jobs.end()) {
            Job j;
            j.className = className;
            j.fieldName = fieldName;
            j.fieldKey = FieldKeyOf(fieldName);
            j.kind = kind;
            j.value = value;
            s_jobs.push_back(std::move(j));
            it = s_jobs.end() - 1;
            newlyAdded = true;
        } else {
            // Re-arm an existing hold with a new value/kind; the originals stay as first captured.
            before = *it;
            it->fieldName = PlainNameOf(fieldName);   // the name that finds the field whether it is an array or not
            it->kind = kind;
            it->value = value;
        }
        bool drifted = false;
        ApplyJobLocked(*it, &drifted);
        held = it->held;
        // Field resolved on >=1 instance but was refused everywhere (a soft/lazy ptr,
        // a wrong type, a value it cannot hold, a failed write) → a futile hold. Don't persist a
        // newly-added job or start the worker; surface the reason instead of a silent
        // held=0 (Fern maps a negative return to `code`).
        // ⛔ REPORT THE REFUSAL ON A RE-ARM TOO. `newlyAdded` decides whether the job
        // is DROPPED -- it must not also decide whether the caller is TOLD. Re-arming
        // an already-armed class::field that resolves instances and is refused on
        // every one would otherwise return plain held=0, which PropertySearch renders
        // as the positively false "no live instance of {Class} or any subclass exists
        // right now ... will apply as soon as one spawns" -- when instances exist and
        // the field was refused. [SOLIDE-REFUSAL]
        if (held == 0 && it->lastRefusal != 0) {
            refusal = it->lastRefusal;
            // A job that was never persisted is dropped; a PRE-EXISTING hold is left
            // alone -- the caller asked to re-arm it, not to remove it: its value, its kind and what it reports.
            if (newlyAdded) { s_jobs.erase(it); keepArmed = false; }
            else *it = std::move(before);
        }
    }
    // The worker still runs for a hold we kept; only a dropped new job skips it.
    if (keepArmed) StartWorkerLocked();   // s_workerMutex held, s_mutex released
    if (refusal != 0) return refusal;
    return held;           // >= 0 : live "N held" count (0 = matched nothing)
}

int32_t RemoveForce(const char* className, const char* fieldName) {
    if (!className || !fieldName) return FR_ERR_BAD_ARGS;
    std::lock_guard<std::mutex> wlk(s_workerMutex);
    bool anyLeft;
    {
        std::lock_guard<std::mutex> lk(s_mutex);
        auto it = FindJobLocked(className, fieldName);
        if (it == s_jobs.end()) return FR_OK;   // already gone
        ReleaseJobLocked(*it);
        s_jobs.erase(it);
        anyLeft = AnyJobLocked();
    }
    if (!anyLeft) StopWorkerLocked();
    return FR_OK;
}

int32_t ClearAll() {
    std::lock_guard<std::mutex> wlk(s_workerMutex);
    {
        std::lock_guard<std::mutex> lk(s_mutex);
        ReleaseEveryJobLocked(/*restore=*/true);
    }
    StopWorkerLocked();
    return FR_OK;
}

int32_t GetState(std::vector<ForcedFieldInfo>& out) {
    out.clear();
    std::lock_guard<std::mutex> lk(s_mutex);
    out.reserve(s_jobs.size());
    for (const auto& j : s_jobs) {
        ForcedFieldInfo fi;
        fi.className   = j.className;
        fi.fieldName   = j.fieldName;
        fi.kind        = j.kind;
        fi.value       = j.value;
        fi.held        = j.held;
        fi.sampleOwner = j.sampleOwner;
        fi.sampleOffset= j.sampleOffset;
        fi.poolTruncated = j.poolTruncated;
        fi.templatesSkipped = j.templatesSkipped;
        out.push_back(std::move(fi));
    }
    return FR_OK;
}

int32_t FindStealthMeter(std::vector<StealthCandidate>& out, int32_t maxResults, Aura::RelatedObjectsStats* stats) {
    out.clear();
    uintptr_t world = DerefWorld();
    if (!world) return FR_ERR_NOT_INIT;
    uintptr_t pc = ResolveLocalPC(world);
    if (!pc) return FR_ERR_NO_TARGET;
    pc = HopThroughDebugCamera(pc);
    uintptr_t pawn = ResolvePawn(pc);
    if (!pawn) return FR_ERR_NO_TARGET;

    // Scan the pawn + its owned components/counterparts for numeric stealth fields.
    std::vector<Aura::RelatedObject> related = Aura::GetRelatedObjects(pawn, 128, stats);
    std::vector<StealthCandidate> cands;
    std::vector<std::pair<std::string, std::string>> seen; // (className, fieldName) dedupe
    for (const auto& ro : related) {
        if (!ro.addr) continue;
        if (ro.relation == "Class" || ro.relation == "Outer") continue; // UClass / level — no meter
        uintptr_t cls = Ubel::GetClass(ro.addr);
        if (!cls) continue;
        std::string clsName = Ubel::GetName(cls);
        const ClassInfo& ci = Ubel::WalkClassEx(cls);
        for (const auto& f : ci.Fields) {
            if (!IsFloatType(f.TypeName)) continue;   // meters are floats
            int32_t score = MatchStealthField(ToLower(f.Name));
            if (score <= 0) continue;
            auto key = std::make_pair(clsName, f.Name);
            if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue;
            seen.push_back(key);
            StealthCandidate c;
            c.className = clsName;
            c.classAddr = cls;
            c.fieldName = f.Name;
            c.typeName  = f.TypeName;
            c.ownerAddr = ro.addr;
            c.score     = score;
            const uintptr_t at = ro.addr + static_cast<uintptr_t>(f.Offset);
            double d = 0; float s = 0;
            if (f.TypeName == "DoubleProperty") { if (Macht::ReadSafe(at, d)) c.current = d; }
            else if (Macht::ReadSafe(at, s)) c.current = static_cast<double>(s);
            cands.push_back(std::move(c));
        }
    }
    std::stable_sort(cands.begin(), cands.end(), [](const StealthCandidate& a, const StealthCandidate& b) {
        return a.score > b.score;
    });
    if (maxResults > 0 && static_cast<int32_t>(cands.size()) > maxResults)
        cands.resize(maxResults);
    out = std::move(cands);
    return FR_OK;
}

void StopWorker() {
    std::lock_guard<std::mutex> lk(s_workerMutex);
    StopWorkerLocked();
}

void Shutdown() {
    std::lock_guard<std::mutex> wlk(s_workerMutex);
    StopWorkerLocked();
    std::lock_guard<std::mutex> lk(s_mutex);
    if (!AnyJobLocked()) return;
    ReleaseEveryJobLocked(Routine::MayRestoreAtShutdown("Solide"));
    LOG_INFO("Solide: every hold ended for the shutdown");
}

} // namespace Solide
