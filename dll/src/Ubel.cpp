// ============================================================
// Ubel — 尤蓓爾 (外科式暗殺者 — Surgical Assassin)
// UStructWalker: FField chain traversal and property reading
// ============================================================

#include "Ubel.h"
#include "Macht.h"
#define LOG_CAT "WALK"
#include "Sein.h"
#include "Grimoire.h"
#include "Serie.h"
#include "Aura.h"
#include "Genau.h"
#include "Utf8Helpers.h"
#include "Scharf.h"
#include "Neu.h"     // UEnum::Names layout (legacy TArray vs UE5.7+ FNameData)
#include "Tot.h"     // cooperative cancellation for the unbounded gap-fill loop

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstring>
#include <mutex>
#include <list>
#include <unordered_map>
#include <unordered_set>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

// Defined in ExportAPI.cpp — cached UE version for layout branching
extern uint32_t g_cachedUEVersion;

namespace Ubel {

// Hard cap on container/array elements read per request across every
// Read*ArrayElements phase — clamps (end - offset) so one malformed Num can't
// make the reader walk unbounded memory. Shared by all array-reader functions.
static constexpr int32_t kArrayElementsPerRequestCap = 4096;

// Lazy UE5.5+ version marker — set true the first time a class walk encounters a
// reflected Utf8StrProperty / AnsiStrProperty (added in UE5.5). Atomic so the
// parallel GObjects walks can set it without a lock. Read via SawUtf8OrAnsiStr().
static std::atomic<bool> s_sawUtf8OrAnsiStr{false};

// File-scope enum cache: keyed by UEnum* → vector of (value, name) pairs.
// Shared between ResolveEnumValue (lookup) and GetEnumEntries (full list export).
static std::unordered_map<uintptr_t, std::vector<std::pair<int64_t, std::string>>> s_enumCache;

// File-scope GetName cache: keyed by UObject* → (witness, resolved name string).
// Dramatically reduces FNamePool lookups for ObjectProperty fields that
// reference the same UClass repeatedly (e.g., many fields pointing to the same class).
//
// The key is an address the engine RECYCLES, so every hit is revalidated against the
// FName bytes the string was decoded from (Ubel::NameWitness — see its comment in
// Ubel.h for why those bytes, and not an (InternalIndex, SerialNumber) pair). Without
// that, after a level change every name-bearing response would serve the DESTROYED
// object's name for the rest of the process, while the class is read fresh — so the two
// would disagree with no error anywhere.
struct NameCacheEntry {
    Ubel::NameWitness witness;
    std::string       name;
};
static std::unordered_map<uintptr_t, NameCacheEntry> s_nameCache;
static constexpr size_t kMaxNameCacheEntries = 1'000'000;   // some 100 MB

// ── Cache mutexes (thread-safety for parallel GObjects walks) ──────────────
// Aura's value/reference/container scans walk the whole GObjects array across
// N worker threads, all of which call WalkClass(Ex) / GetName / ResolveEnumValue
// / GetCachedStructFields. Those memoize into the file-scope maps above + below,
// so concurrent first-touches would race. Each cache gets its own mutex; the
// expensive walk/read happens WITHOUT the lock (only the find/insert is guarded),
// and every cache-returning function hands back either a value copy or a
// reference into a node-based unordered_map (whose element references stay valid
// across other threads' inserts), so callers can read lock-free after lookup.
// These touches are per-class / per-match (NOT per-object), so contention is low.
// All locks are leaf-level (no function holds one while acquiring another), so
// there is no lock-ordering / deadlock concern. CorrectSubclassOffsets' double-checked
// calibration and WalkInstance's struct-slot correction hold DynOff's family write lock
// (DynOff::FamilyWriteLock), the one every writer of the sizeof(FProperty) family holds.
static std::mutex s_enumCacheMutex;
static std::mutex s_nameCacheMutex;
static std::mutex s_walkClassCacheMutex;
static std::mutex s_structFieldCacheMutex;

// [DYNOFF-LATCH-STALE] CorrectSubclassOffsets' latch: the family epoch at which it last found a struct in the slot,
// tagged with bit 32 so "never" (0) cannot equal epoch 0. Keyed on the epoch, not latched once per process, so a family
// published after it (a later UE5_Init, a re-run init) is checked again and a derivation one pointer off cannot stand
// for the session. A move bumps the epoch and so re-arms this, and so does the end of an offset validation
// (DynOff::RetireFamilyEpoch); publishing the same base again is not a move and leaves it set. Stored under
// DynOff::FamilyWriteLock, which ApplyPropertyFamily's signature demands of a move and RetireFamilyEpoch takes itself,
// so the epoch it records cannot be overtaken before the store.
// At namespace scope so dll_core_test, which compiles this file into its own translation unit, can re-arm it.
static std::atomic<uint64_t> s_subclassCalibratedAt{0};
static void LatchSubclassCalibration(uint32_t epoch) {
    s_subclassCalibratedAt.store((uint64_t{1} << 32) | epoch, std::memory_order_release);
}
static bool IsSubclassCalibrated() {
    const uint64_t v = s_subclassCalibratedAt.load(std::memory_order_acquire);
    return (v >> 32) != 0
        && static_cast<uint32_t>(v) == DynOff::g_propertyFamilyEpoch.load(std::memory_order_acquire);
}
// [FRIEREN-PROBE-OVERRUN] The newest family epoch at which a real UScriptStruct was read out of the slot: proof that
// DynOff::FSTRUCTPROP_STRUCT is right, which a MEASURED layout is not (a derivation from measured offsets can land one
// pointer off the struct). Tagged with bit 32 so "never" (0) cannot equal epoch 0; a later family move changes the
// epoch and so withdraws the proof. The epoch passed is the one loaded BEFORE the slot was read -- ApplyPropertyFamily
// writes the family before it bumps the epoch, so evidence a move overtook is filed under a dead epoch, never under
// the new one -- and a proof never goes back to an older epoch.
static std::atomic<uint64_t> s_subclassSlotConfirmed{0};
static void MarkSubclassSlotConfirmed(uint32_t epoch) {
    const uint64_t tag = (uint64_t{1} << 32) | epoch;
    uint64_t cur = s_subclassSlotConfirmed.load(std::memory_order_acquire);
    while ((cur >> 32) == 0 || static_cast<uint32_t>(cur) < epoch) {
        if (s_subclassSlotConfirmed.compare_exchange_weak(cur, tag, std::memory_order_acq_rel,
                                                          std::memory_order_acquire))
            break;
    }
}
static bool IsSubclassSlotConfirmed() {
    const uint64_t v = s_subclassSlotConfirmed.load(std::memory_order_acquire);
    return (v >> 32) != 0
        && static_cast<uint32_t>(v) == DynOff::g_propertyFamilyEpoch.load(std::memory_order_acquire);
}

// [VND583-07] Number is at +8 on a case-preserving UE4 / 5.0. A 4-byte FName (UE_FNAME_OUTLINE_NUMBER) has none: what
// follows it is another field, or padding.
static bool FNameHasNumber() { return DynOff::SizeofFName() >= DynOff::FNAME_NUMBER + 4; }

// [VND583-07] The index whose text the FName at an address shows, given its ComparisonIndex: another one only on a
// case-preserving build.
static int32_t ShownIndex(uintptr_t fnameAddr, int32_t comparisonIndex) {
    const int at = DynOff::FNameDisplayOffset();
    int32_t display = 0;
    if (at < 0 || !Macht::ReadSafe(fnameAddr + at, display)) return comparisonIndex;
    return Serie::TextIndex(comparisonIndex, display);
}
static int32_t ShownIndexIn(const uint8_t* bytes, int32_t size, int32_t comparisonIndex) {
    const int at = DynOff::FNameDisplayOffset();
    int32_t display = 0;
    if (at < 0 || size < at + 4) return comparisonIndex;
    memcpy(&display, bytes + at, 4);
    return Serie::TextIndex(comparisonIndex, display);
}

// An FName as the two integers it is named and told apart by: the index whose text it shows, and its Number. Loads only,
// for a thread of the game's, so the index is taken as it stands.
static bool ReadNameInts(uintptr_t fnameAddr, int32_t& index, int32_t& number) {
    if (!Macht::ReadSafe(fnameAddr, index)) return false;
    if (const int at = DynOff::FNameDisplayOffset(); at >= 0) {
        int32_t display = 0;
        if (Macht::ReadSafe(fnameAddr + at, display) && display > 0) index = display;
    }
    number = 0;
    Macht::ReadSafe(fnameAddr + DynOff::FNAME_NUMBER, number);   // may fail and stay 0, as GetName allows
    return true;
}

// Read FName from an address and resolve to string
static std::string ReadFName(uintptr_t fnameAddr) {
    // FName is typically: int32 ComparisonIndex, int32 Number
    int32_t compIndex = 0;
    int32_t number = 0;

    if (!Macht::ReadSafe(fnameAddr, compIndex)) return "";
    if (FNameHasNumber()) Macht::ReadSafe(fnameAddr + DynOff::FNAME_NUMBER, number);

    return Serie::GetString(ShownIndex(fnameAddr, compIndex), number);
}

// The same decode, from BYTES already in hand rather than from a live address.
//
// Use it rather than open-coding `memcpy(&idx, p, 4); Serie::GetString(idx)`, which drops
// FName::Number: Slot_1 / Slot_2 / Slot_3 would all render as "Slot" while ReadFNameAt,
// reading the same 8 bytes through the function above, returns the suffix.
//
// Number sits at DynOff::FNAME_NUMBER: +4, except on a case-preserving UE4 / 5.0 build, whose
// FName is {ComparisonIndex, DisplayIndex, Number} and puts it at +8. [VND583-07] From 5.1 the
// DisplayIndex sits at the tail (NameTypes.h: origin/4.27 and 5.0.3 vs 5.1.0 and 5.4.0). `size`
// gates the Number read, because a caller holding only 4 bytes has no Number to decode: it
// gets the ComparisonIndex alone.
static std::string DecodeFNameBytes(const uint8_t* bytes, int32_t size) {
    if (!bytes || size < 4) return "";
    int32_t compIndex = 0, number = 0;
    memcpy(&compIndex, bytes, 4);
    if (size >= DynOff::FNAME_NUMBER + 4) memcpy(&number, bytes + DynOff::FNAME_NUMBER, 4);
    return Serie::GetString(ShownIndexIn(bytes, size, compIndex), number);
}

// ============================================================
// ParseEnumTable — read a UEnum's Names from game memory, no cache involved. The container is either the legacy
// TArray<TPair<FName,int64>> or the UE5.7+ FNameData struct-of-arrays; the format is a per-game constant established
// by DetectUEnumNames, so the layout is built for that KNOWN format (Neu::BuildLayout -- no per-enum guessing). The
// caller has checked that detection succeeded. False only when a mid-table read broke the loop (a truncated table).
// ============================================================
static bool ParseEnumTable(uintptr_t enumAddr, std::vector<std::pair<int64_t, std::string>>& entries) {
    entries.clear();
    auto readMem = [](uintptr_t a, void* o, size_t n) -> bool {
        return Macht::ReadBytesSafe(a, o, n);
    };
    const Neu::EnumNamesFormat fmt = DynOff::bEnumNamesNewContainer
        ? Neu::EnumNamesFormat::FNameData57
        : Neu::EnumNamesFormat::Legacy;
    const int fnameSize = DynOff::SizeofFName();

    Neu::EnumNamesLayout layout;
    // False ONLY when a mid-table read broke the loop below. BuildLayout returning
    // false is a COMPLETE answer, not a truncated one: Neu rejects count == 0 /
    // num <= 0 (Neu.h), so a legitimately member-less UEnum — and any address that
    // is not a UEnum — lands there, and caching "" for it is correct and must stay
    // cached, or every lookup re-probes. A half-read table is the opposite case.
    bool tableComplete = true;
    if (Neu::BuildLayout(readMem, enumAddr + DynOff::UENUM_NAMES, fmt, fnameSize, 16384, layout)) {
        if (fmt == Neu::EnumNamesFormat::Legacy) {   // [VND583-04] uint8 values on 4.9-4.14
            layout.valueSize    = DynOff::UENUM_VALUE_SIZE;
            layout.legacyStride = DynOff::UENUM_PAIR_STRIDE;
        }
        entries.reserve(layout.count);
        for (int32_t i = 0; i < layout.count; ++i) {
            int32_t nameIdx = 0;
            int64_t val = 0;
            if (!Neu::ReadEntry(readMem, layout, i, nameIdx, val)) break;
            std::string name = Serie::GetString(ShownIndex(Neu::EntryNameAddr(layout, i), nameIdx),
                                                Neu::ReadEntryNumber(readMem, layout, i, DynOff::FNAME_NUMBER));
            entries.push_back({val, std::move(name)});
        }
        tableComplete = ShouldPublishEnumTable(true, layout.count, entries.size());
        // Report what was STORED, not what was intended: a truncated table must not log
        // as a full one, or the report and the reality are computed by different code paths.
        LOG_DEBUG("ParseEnumTable: UEnum 0x%llX — read %zu of %d entries (%s)%s",
            static_cast<unsigned long long>(enumAddr), entries.size(), layout.count,
            fmt == Neu::EnumNamesFormat::FNameData57 ? "FNameData" : "legacy",
            tableComplete ? "" : " — TRUNCATED");
    }
    return tableComplete;
}

// ============================================================
// ResolveEnumValue — resolve an enum integer value to its name string.
// Uses a per-UEnum cache (static unordered_map) for performance.
// Triggers lazy DetectUEnumNames() on first call.
// ============================================================
static std::string ResolveEnumValue(uintptr_t enumAddr, int64_t value) {
    if (!enumAddr) return "";
    // [RESCAN-DECOY-REINIT] Taken before the layout is read: a reset during the parse moves it (see the publish below).
    const uint32_t gen = DynOff::UENUM_DETECT_GEN.load(std::memory_order_acquire);

    // Lazy init: trigger DetectUEnumNames on first call.
    // bUEnumNamesFailed prevents a retry storm.
    if (!DynOff::bUEnumNamesDetected.load(std::memory_order_acquire))
        Genau::DetectUEnumNames();
    if (DynOff::bUEnumNamesFailed.load(std::memory_order_acquire))
        return "";  // Detection failed — show raw int values instead
    // [P1-ENUMNAMES] A CANCELLED detection sets neither flag. The Names offset and format are then still the
    // DEFAULTS, and reading with them -- then caching the answer below, which nothing ever erases -- would poison this
    // enum for the whole process. Read nothing, cache nothing: the next lookup retries the detection.
    if (!DynOff::bUEnumNamesDetected.load(std::memory_order_acquire))
        return "";

    // Fast path: already cached. Hold the lock only for the lookup; the
    // returned name is copied out so we read lock-free thereafter.
    {
        std::lock_guard<std::mutex> lk(s_enumCacheMutex);
        auto it = s_enumCache.find(enumAddr);
        if (it != s_enumCache.end()) {
            for (const auto& [v, n] : it->second)
                if (v == value) return n;
            return "";  // Value not in this (cached) enum
        }
    }

    // Slow path: parse UEnum::Names WITHOUT the lock (game-memory reads are the
    // expensive part), then insert.
    std::vector<std::pair<int64_t, std::string>> entries;
    const bool tableComplete = ParseEnumTable(enumAddr, entries);

    // Insert (another thread may have built the same enum meanwhile — emplace
    // is a no-op then, and we read the existing entry while holding the lock).
    {
        std::lock_guard<std::mutex> lk(s_enumCacheMutex);
        auto it = s_enumCache.find(enumAddr);
        if (it != s_enumCache.end()) {
            for (const auto& [v, n] : it->second)
                if (v == value) return n;
            return "";  // Value not in this (cached) enum
        }

        // A TRUNCATED table is answered from but never published. Nothing in dll/src
        // erases s_enumCache, so caching a half-read table permanently splits one
        // UEnum: values below the break point resolve, values above it render as raw
        // integers — in the Live Walker, the Property Grid and every CE export, for
        // the rest of the process, with no retry. Leaving it uncached costs a re-read
        // per lookup and lets the next one recover.
        // [RESCAN-DECOY-REINIT] So is a table parsed across Genau::ResetUEnumNamesDetection, which may have read the
        // reset's default layout halfway through.
        if (!tableComplete || DynOff::UENUM_DETECT_GEN.load(std::memory_order_acquire) != gen) {
            for (const auto& [v, n] : entries)
                if (v == value) return n;
            return "";
        }

        it = s_enumCache.emplace(enumAddr, std::move(entries)).first;
        for (const auto& [v, n] : it->second)
            if (v == value) return n;
        return "";  // Value not in enum
    }
}

/// The lookup ReadEnumNamed asks: the name of a value of this enum, "" for none.
static auto NamesOf(uintptr_t enumAddr) {
    return [enumAddr](int64_t value) { return ResolveEnumValue(enumAddr, value); };
}

// ============================================================
// GetEnumEntries — return all cached entries for a UEnum address.
// Triggers cache population if not yet cached.
// Used by PipeServer to send full enum lists for CE DropDownList.
// ============================================================
std::vector<LiveFieldValue::EnumEntry> GetEnumEntries(uintptr_t enumAddr) {
    if (!enumAddr) return {};

    // Trigger cache population (value -999999 won't match any real enum entry)
    ResolveEnumValue(enumAddr, -999999);

    std::lock_guard<std::mutex> lk(s_enumCacheMutex);
    auto it = s_enumCache.find(enumAddr);
    if (it == s_enumCache.end()) {
        // [P1-ENUMNAMES] Not a truncated read: UEnum::Names was never located on this build, and list_enums publishes
        // that. The "retry pending" warning below would be false here, once per enum field per walk.
        if (DynOff::bUEnumNamesFailed.load(std::memory_order_acquire))
            return {};
        // [P1-ENUMNAMES] Nor after a CANCELLED detection -- ResolveEnumValue read nothing, and the next call
        // retries it. Not a truncated table either.
        if (!DynOff::bUEnumNamesDetected.load(std::memory_order_acquire))
            return {};
        // ResolveEnumValue above ran and still published nothing, which means
        // exactly one thing: a mid-table read failed (a truncated table is never
        // cached), so there is no trustworthy full list to hand CE. Say so — an
        // empty DropDownList is otherwise indistinguishable from a member-less
        // UEnum — and the next call retries.
        Sein::Warn("WALK:safe",
            "GetEnumEntries: UEnum 0x%llx has no cached table — truncated read, retry pending",
            (unsigned long long)enumAddr);
        return {};
    }

    std::vector<LiveFieldValue::EnumEntry> result;
    result.reserve(it->second.size());
    for (const auto& [v, n] : it->second)
        result.push_back({v, n});
    return result;
}

// ============================================================
// ReadFString — read an FString (TArray<wchar_t>) from a live
// instance and convert UTF-16 → UTF-8.
// Returns empty string on failure or if string is empty/too long.
// Output passes through Utf8Helpers::Sanitize so JSON serialization
// downstream can never trip on game-memory corruption.
// ============================================================
static std::string ReadFString(uintptr_t instanceAddr, int32_t offset) {
    // FString = TArray<wchar_t> = { wchar_t* Data (8B), int32 Count (4B), int32 Max (4B) }
    // Read Data+Count in ONE shot: two separate reads can pair a fresh Data
    // pointer with a stale Count if the string reallocs between them, giving an
    // out-of-bounds buffer read. 12 bytes cover {Data, Count}.
    uint8_t hdr[12];
    if (!Macht::ReadBytesSafe(instanceAddr + offset, hdr, sizeof(hdr))) return "";
    uintptr_t data = 0;
    int32_t count = 0;
    std::memcpy(&data, hdr, sizeof(data));
    std::memcpy(&count, hdr + 8, sizeof(count));

    if (!data || !IsPlausibleStringCount(count)) return "";  // the cap bounds a garbage Count, not string length

    // Read wchar_t buffer (count includes null terminator in most UE builds)
    std::vector<wchar_t> wbuf(count, 0);
    if (!Macht::ReadBytesSafe(data, wbuf.data(), count * sizeof(wchar_t)))
        return "";

    // Ensure null termination
    wbuf.back() = 0;

    // UTF-16 → UTF-8 via Utf8Helpers::EncodeUtf16. The helper is the same
    // surrogate-aware logic the FName wide path uses (Serie::GetString) —
    // shared so a single test target covers both. Result is then routed
    // through Sanitize for belt-and-braces against any future regression.
    size_t actualLen = 0;
    while (actualLen < wbuf.size() && wbuf[actualLen] != 0) ++actualLen;
    std::string utf8 = Utf8Helpers::EncodeUtf16(wbuf.data(), actualLen);
    return Utf8Helpers::Sanitize(utf8);
}

// ============================================================
// ReadFUtf8String — read a UE5.5+ FUtf8String / FAnsiString
// (TArray<char>, 1-byte elements) from a live instance.
// Shares FString's { Data ptr (8B), int32 Count (4B), int32 Max (4B) }
// header, differing only in element size (1 byte vs wchar_t's 2).
// FUtf8String holds UTF-8 bytes directly; FAnsiString holds ANSI
// (codepage) bytes — for ASCII the two are identical, and non-ASCII
// ANSI is best-effort (any invalid sequence is scrubbed by Sanitize so
// downstream JSON can never trip). Returns empty on failure / empty /
// over-long string. Used for both new UE5.5+ string property variants.
// ============================================================
static std::string ReadFUtf8String(uintptr_t instanceAddr, int32_t offset) {
    // Single-shot {Data, Count} read — same torn-read guard as ReadFString.
    uint8_t hdr[12];
    if (!Macht::ReadBytesSafe(instanceAddr + offset, hdr, sizeof(hdr))) return "";
    uintptr_t data = 0;
    int32_t count = 0;
    std::memcpy(&data, hdr, sizeof(data));
    std::memcpy(&count, hdr + 8, sizeof(count));

    if (!data || !IsPlausibleStringCount(count)) return "";  // the cap bounds a garbage Count, not string length

    // count includes the null terminator in most UE builds.
    std::vector<char> bytes(count, 0);
    if (!Macht::ReadBytesSafe(data, bytes.data(), static_cast<size_t>(count)))
        return "";
    bytes.back() = 0;

    size_t actualLen = 0;
    while (actualLen < bytes.size() && bytes[actualLen] != 0) ++actualLen;
    return Utf8Helpers::Sanitize(std::string(bytes.data(), actualLen));
}

// ============================================================
// ReadSoftObjectPath — resolve FSoftObjectPath at the given
// address to a human-readable asset path string.
//
// UE4 / UE5.0: FSoftObjectPath = { FName AssetPathName; FString SubPathString; }
// UE5.1+:      FSoftObjectPath = { FTopLevelAssetPath { FName PackageName; FName AssetName; }; FString SubPathString; }
// [VND9-DOC] SubPathString is an FString through 5.5 and an FUtf8String from 5.6 (SoftObjectPath.h). The
// 16-byte { Data, Num, Max } header is the same, so offsets and sizes hold, but decoding its TEXT as wide on
// 5.6+ reads UTF-8 bytes as UTF-16: take the width from the reflected type, never from this comment.
// ============================================================
// [VND583-14] Measure FSoftObjectPath's shape once, from the reflected ScriptStruct `SoftObjectPath`:
// its first field is `AssetPath` (a FTopLevelAssetPath, 5.1+) or `AssetPathName` (an FName, 4.x / 5.0).
// FProperty mode only -- UProperty mode is UE4, where the answer is always AssetPathName and the version
// rule gives it. Needs validated offsets; a cancelled walk latches nothing.
static std::string GetFieldTypeName(uintptr_t ffieldAddr);   // defined with the FField walk below

static void ProbeSoftPathShape() {
    static std::mutex s_mutex;
    std::lock_guard<std::mutex> lk(s_mutex);
    if (DynOff::bSoftPathProbed.load(std::memory_order_relaxed)) return;
    int measured = -1;
    int32_t size = 0;   // [VND584-08] its PropertiesSize, beside its shape
    int subOffset = -1, subWidth = -1;   // [VND9-01] SubPathString's place and character width
    std::string subType;
    const bool complete = Aura::ForEach([&](int32_t, uintptr_t obj) -> bool {
        if (ReadFName(obj + Grimoire::OFF_UOBJECT_NAME) != "SoftObjectPath") return true;
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) return true;
        if (ReadFName(cls + Grimoire::OFF_UOBJECT_NAME) != "ScriptStruct") return true;
        Macht::ReadSafe(obj + DynOff::USTRUCT_PROPSSIZE, size);
        uintptr_t field = 0;
        Macht::ReadSafe(obj + DynOff::USTRUCT_CHILDPROPS, field);
        for (int i = 0; i < 8 && field && Grimoire::IsUserspacePointer(field); ++i) {
            const std::string name = ReadFName(field + DynOff::FFIELD_NAME);
            if (name == "AssetPath")          measured = 1;
            else if (name == "AssetPathName") measured = 0;
            else if (name == "SubPathString") {
                // An FString through 5.5, an FUtf8String from 5.6: the reflected type says which, on any build.
                subType = GetFieldTypeName(field);
                subWidth = StringPropertyWidth(subType);
                int32_t off = 0;
                if (Macht::ReadSafe(field + DynOff::FPROPERTY_OFFSET, off) && off > 0 && off <= 0x30
                    && (size <= 0 || off + 0x10 <= size))
                    subOffset = off;   // otherwise the FName-block rule places it
            }
            if (measured >= 0 && subWidth >= 0) break;
            uintptr_t next = 0;
            if (!Macht::ReadSafe(field + DynOff::FFIELD_NEXT, next)) break;
            field = DynOff::StripFFieldTag(next);
        }
        return false;   // the first ScriptStruct of that name decides
    });
    if (!complete) return;
    char sub[96];
    if (subWidth >= 0)
        snprintf(sub, sizeof(sub), "SubPathString %s at +0x%X", subType.c_str(), subOffset > 0 ? subOffset : 0);
    else
        snprintf(sub, sizeof(sub), "no SubPathString (the version rule decides its width)");
    if (measured >= 0) {
        LOG_INFO("DetectSoftPath: FSoftObjectPath holds %s, %d bytes, %s (measured on ScriptStruct SoftObjectPath; "
                 "version rule says %s)", measured ? "FTopLevelAssetPath AssetPath" : "FName AssetPathName", size, sub,
                 g_cachedUEVersion >= 501 ? "AssetPath" : "AssetPathName");
        DynOff::SOFTPATH_SIZE_MEASURED.store(size, std::memory_order_release);
    } else {
        LOG_WARN("DetectSoftPath: ScriptStruct SoftObjectPath not measured -- the version rule answers (%s); %s",
                 g_cachedUEVersion >= 501 ? "AssetPath" : "AssetPathName", sub);
    }
    DynOff::SOFTPATH_SUBPATH_OFFSET.store(subOffset, std::memory_order_release);
    DynOff::SOFTPATH_SUBPATH_WIDTH.store(subWidth, std::memory_order_release);
    DynOff::SOFTPATH_TOPLEVEL_MEASURED.store(measured, std::memory_order_release);
    DynOff::bSoftPathProbed.store(true, std::memory_order_release);
}

static bool SoftPathIsTopLevel() {
    if (!DynOff::bSoftPathProbed.load(std::memory_order_acquire) && DynOff::bUseFProperty
        && DynOff::bOffsetsValidated.load(std::memory_order_acquire))
        ProbeSoftPathShape();
    return DynOff::SoftPathIsTopLevelFor(DynOff::SOFTPATH_TOPLEVEL_MEASURED.load(std::memory_order_acquire),
                                         g_cachedUEVersion);
}

// [VND9-01] The sub-path names an object INSIDE the asset -- an actor in a level reads
// "/Game/Map.Map:PersistentLevel.BP_Door_C_3" -- so without it a soft reference to the actor read as one to the map.
// The width is the reflected SubPathString's when measured; unmeasured, the FString rule only where an FString is all
// there can be, and nothing otherwise: 5.6+'s UTF-8 read as UTF-16 would put garbage where an omission is honest.
static std::string ReadSoftPathSubPath(uintptr_t pathAddr, bool isTopLevelAssetPath, int fnameSize) {
    const int width = DynOff::SoftPathSubPathWidthFor(DynOff::SOFTPATH_SUBPATH_WIDTH.load(std::memory_order_acquire),
                                                      DynOff::bUseFProperty, g_cachedUEVersion);
    if (width == 0) return "";
    const int off = DynOff::SoftPathSubPathOffsetFor(DynOff::SOFTPATH_SUBPATH_OFFSET.load(std::memory_order_acquire),
                                                     fnameSize, isTopLevelAssetPath);
    const std::string text = width == 2 ? ReadFString(pathAddr, off) : ReadFUtf8String(pathAddr, off);
    return text.empty() ? std::string() : ":" + text;
}

static std::string ReadSoftObjectPath(uintptr_t addr) {
    if (!addr) return "";

    bool isTopLevelAssetPath = SoftPathIsTopLevel();   // [VND583-14] measured; the version rule is the fallback
    // [VND584-08] The AssetName's place from the struct's measured size; sizeof(FName) only when there is none.
    const int fnameSize = DynOff::SoftPathFNameStrideFor(DynOff::SOFTPATH_SIZE_MEASURED.load(std::memory_order_acquire),
                                                         isTopLevelAssetPath, DynOff::SizeofFName());

    if (isTopLevelAssetPath) {
        // UE5.1+: FTopLevelAssetPath = { FName PackageName, FName AssetName }
        std::string packageName = ReadFName(addr);
        std::string assetName   = ReadFName(addr + fnameSize);

        if (packageName.empty() || packageName == "None") return "";
        const std::string assetPath = (assetName.empty() || assetName == "None") ? packageName
                                                                                 : packageName + "." + assetName;
        return assetPath + ReadSoftPathSubPath(addr, isTopLevelAssetPath, fnameSize);
    } else {
        // UE4 / UE5.0: FName AssetPathName
        std::string assetPathName = ReadFName(addr);
        if (!assetPathName.empty() && assetPathName != "None")
            return assetPathName + ReadSoftPathSubPath(addr, isTopLevelAssetPath, fnameSize);
        return "";
    }
}

// ============================================================
// PersistentObjectPtrEnvelope — offset of the payload inside a
// TPersistentObjectPtr (i.e. a soft or lazy object pointer).
//
// UE ≤ 5.2 carries `mutable int32 TagAtLastTest` between the FWeakObjectPtr and
// the payload; UE ≥ 5.3 deleted it. The full layout table and the version
// evidence live on DynOff::SOFTPTR_PATH in Grimoire.h.
//
// We derive the envelope by SUBTRACTION rather than by a version gate:
//
//     envelope = ElementSize − sizeof(payload)
//
// ⚠ ElementSize alone is ambiguous and must not be matched on its own — 0x28 is
// both a ≤5.0 tagged soft pointer (0x10 + FName/FString path) and a ≥5.3
// untagged one (0x08 + FTopLevelAssetPath). Subtracting the payload size, which
// the FTopLevelAssetPath discriminator already tells us, makes it unique.
//
// Returns the measured envelope and latches it, or the version-derived default
// when `elemSize` is not one of the shapes we can account for (0 for a caller
// that has no size to offer, a static C-array whose stride we were handed, a
// packed licensee fork). Latching matters because the fallback is the case we
// are trying to stop trusting.
// ============================================================
static int PersistentObjectPtrEnvelope(int32_t elemSize, int32_t payloadSize,
                                       int taggedEnvelope, DynOff::RuntimeOffset& latched,
                                       const char* what) {
    const int envelope = DynOff::PersistentPtrEnvelopeFor(
        elemSize, payloadSize, taggedEnvelope, latched, g_cachedUEVersion);

    // Latch only a real measurement. The header's fallback arms return either the
    // existing latch or a version-derived guess, and re-latching a guess would turn
    // one unmeasured call into a permanent "measured" answer.
    const bool measured = (elemSize > payloadSize) && (elemSize - payloadSize == envelope);
    if (measured && latched != envelope) {
        // "DYNO" routes to offsets.log (Sein.cpp's category table), which is where a
        // measured offset belongs.
        Sein::Info("DYNO:PersistPtr",
                   "%s payload envelope measured: +0x%02X "
                   "(ElementSize 0x%X - payload 0x%X, UEver=%u)%s",
                   what, envelope, elemSize, payloadSize, g_cachedUEVersion,
                   latched < 0 ? "" : "  <-- CHANGED, a previous measurement disagreed");
        latched = envelope;
    }
    return envelope;
}

// FSoftObjectPath payload size: FTopLevelAssetPath (2 FNames) or FName, + FString header.
static int32_t SoftObjectPathPayloadSize() {
    // [VND583-14] the shape, then [VND584-08] the size the same probe measured. sizeof(FName) -- NOT the UObject
    // Name->Outer slot, see DynOff::bCasePreservingName -- answers only when that size was not measured; the AlignUp
    // and why it is load-bearing live on DynOff::FSoftObjectPathSizeFor, in the header so the test target can pin it.
    const bool topLevel = SoftPathIsTopLevel();
    return static_cast<int32_t>(DynOff::SoftObjectPathPayloadFor(
        DynOff::SOFTPATH_SIZE_MEASURED.load(std::memory_order_acquire), DynOff::SizeofFName(), topLevel));
}

// Offset of FSoftObjectPath inside a TSoftObjectPtr. `elemSize` is the property's
// own ElementSize; pass 0 when the caller has none.
static int SoftPathOffset(int32_t elemSize) {
    return PersistentObjectPtrEnvelope(elemSize, SoftObjectPathPayloadSize(), 0x10,
                                       DynOff::SOFTPTR_PATH, "TSoftObjectPtr");
}

// Offset of the FGuid inside a TLazyObjectPtr. FUniqueObjectGuid is a bare FGuid
// (4×uint32, alignof 4), so the tagged envelope is 0x0C — NOT 0x10. There is no
// era in which 0x10 is correct here.
static int LazyGuidOffset(int32_t elemSize) {
    return PersistentObjectPtrEnvelope(elemSize, 0x10, 0x0C,
                                       DynOff::LAZYPTR_GUID, "TLazyObjectPtr");
}

// A table of functions in a module: a pointer into one whose first word points into one too. An empty string constant and
// a function's code, which a pointer into a module may also be at, do not start like that.
static bool IsVtable(uintptr_t p) {
    uintptr_t first = 0;
    return Grimoire::IsUserspacePointer(p) && Macht::LooksLikeImagePointer(p) && Macht::ReadSafe(p, first) &&
           Grimoire::IsUserspacePointer(first) && Macht::LooksLikeImagePointer(first);
}

// ============================================================
// TryDecodeFStringAt — read a { Data(8B), Num(4B), Max(4B) } FString header at
// `addr`, read its buffer, and decode it as UTF-16 OR UTF-8 (element width
// auto-detected by Utf8Helpers::DecodeFStringBuffer). Used by the FText reader,
// where it carries a matching length ceiling (num > 8192) plus a Max-window and
// heap-pointer gate the by-offset ReadFString cannot use (it has no header sibling
// to corroborate). ReadFString shares the same 8192-char bound
// (Ubel::kMaxFStringChars) so a long StrProperty resolves too.
// Returns "" if `addr` does not hold a plausible, decodable FString.
// ============================================================
static std::string TryDecodeFStringAt(uintptr_t addr) {
    if (!addr) return "";

    // Single-shot 16-byte header read: {Data(8), Num(4), Max(4)}.
    uint8_t hdr[16];
    if (!Macht::ReadBytesSafe(addr, hdr, sizeof(hdr))) return "";
    uintptr_t data = 0;
    int32_t num = 0, cap = 0;
    std::memcpy(&data, hdr, sizeof(data));
    std::memcpy(&num, hdr + 8, sizeof(num));
    std::memcpy(&cap, hdr + 12, sizeof(cap));

    // Plausibility gate for a real FString header (steps the probe over
    // garbage): non-null Data, Num in [2, 8192] (includes the trailing null
    // unit), Max in [Num, 4*Num+4096]. The Max window is generous: FString::Reserve
    // sets Max with no relation to Num, and FText::Format reserves room for all of its
    // arguments, so a one-line result can hold hundreds of spare characters. Max is
    // deliberately NOT the discriminator.
    // Data must also look like a user-space heap pointer, which rejects most
    // non-FString 16-byte regions cheaply.
    //
    // ⚠ The null-terminator position and the content check inside DecodeFStringBuffer do
    // not discriminate either: a zero-filled heap page clears both — the terminator is
    // found trivially and the content check counts only '?' markers. See
    // DecodedLengthMatchesFString in Ubel.h for what does discriminate, and why it lives
    // there and not in Utf8Helpers.
    if (!data || num < 2 || num > 8192) return "";
    if (cap < num || cap > num * 4 + 4096) return "";
    if (data < 0x10000 || data >= 0x7FFFFFFFFFFFull) return "";
    if (Macht::LooksLikeImagePointer(data)) return "";   // a string's characters are on the heap: this is an object's vtable

    // Read up to Num*2 bytes so the UTF-16 hypothesis can be tested; fall back
    // to Num bytes when the buffer sits near the end of a committed page.
    const size_t wantWide = static_cast<size_t>(num) * 2;
    std::vector<uint8_t> buf(wantWide, 0);
    size_t got = 0;
    if (Macht::ReadBytesSafe(data, buf.data(), wantWide)) {
        got = wantWide;
    } else if (Macht::ReadBytesSafe(data, buf.data(), static_cast<size_t>(num))) {
        got = static_cast<size_t>(num);
    } else {
        return "";
    }
    // [FTEXT-NEIGHBOR-GARBAGE] A buffer that starts with a pointer into a module is an object (its vtable) or a table of
    // functions, not text. A wide string of three characters can look like one ("..\u7FF6"), so there the thing pointed at
    // must be a vtable too.
    if (got >= sizeof(uintptr_t)) {
        uintptr_t first = 0;
        std::memcpy(&first, buf.data(), sizeof(first));
        if (num == 4 ? IsVtable(first) : Grimoire::IsUserspacePointer(first) && Macht::LooksLikeImagePointer(first)) return "";
    }
    std::string decoded = Utf8Helpers::DecodeFStringBuffer(buf.data(), got, num);

    // A decode that recovered under a quarter of the length its OWN header claimed is
    // not this string — it is a 16-byte window that happened to parse, and the decode
    // stopped at the first null it met in unrelated memory.
    //
    // Rejecting HERE, rather than inside DecodeFStringBuffer, keeps that shared decoder
    // and its 25+ pinned rows (the B28 CJK and AD5 ASCII blocks in utf8_helpers_test.cpp)
    // byte-identical. Rejecting is also the SAFE verdict in this caller: ReadFTextString
    // treats "" as "keep scanning", so this can never turn a readable text into an empty
    // one by itself — the worst it can do is let a scan that was already returning noise
    // continue past one more slot.
    if (!DecodedLengthMatchesFString(decoded, num)) return "";
    return decoded;
}

// ============================================================
// ReadFTextString — read the display string from an FText.
//
// FText = { ITextData* TextData (8B); ... } -- only that leading pointer is read
// here, and it is at +0x00 in every version. The TAIL changed at UE 5.4:
// UE4.18-5.3 is TSharedRef<ITextData,ThreadSafe> {obj ptr; ref-controller ptr}
// + uint32 Flags@+0x10 (sizeof 0x18); UE5.4-5.8 is TRefCountPtr<ITextData>
// {obj ptr} + uint32 Flags@+0x08 (sizeof 0x10), the refcount having moved into
// ITextData itself (it now derives from IRefCountedObject). Neither tail is read.
//
// [FTEXT-DISPLAYED-2026-12-23] What the engine DISPLAYS is the translation when there is one, and the source string
// otherwise (FTextHistory_Base::GetDisplayString); both are in the object, so the order decides. The object is one of
// three shapes, told apart by where a second vtable sits:
//   * UE5 (none): the source, or a generated text's string, is inline at +0x10 to +0x30, and a translation is behind the
//     pointer right after the source. Before the source is the text's id: two pointers to characters up to 5.4 (an empty
//     one points into the module, at an empty string), two numbers from 5.5. A string table entry has neither, only a
//     pointer to its reference data.
//   * UE4 TTextData (+0x18, the history held by value): the translation is behind the pointer at +0x08, the source is at
//     +0x28, and a generated text's string comes after the whole history.
//   * UE4 TIndirectTextData (+0x08): a string table entry.
// An object none of those answers for (a licensee fork) falls to a scan of what follows its vtable.
//
// A string behind a pointer is in a shared block: TSharedPtr<FString> (UE<=5.3) has it at +0x00,
// FRefCountedDisplayString {atomic refcount; FString} (UE5.4+) at +0x08.
// Each candidate FString is decoded width-agnostically (UTF-16 OR UTF-8 — some
// cooked builds, e.g. stock UE5.6, store the display string as UTF-8).
// ============================================================

static uintptr_t PtrAt(uintptr_t addr) {
    uintptr_t p = 0;
    return Macht::ReadSafe(addr, p) && Grimoire::IsUserspacePointer(p) ? p : 0;
}

static bool HoldsVtable(uintptr_t addr) { return IsVtable(PtrAt(addr)); }

// The string of the shared block at `block`, "" when it is not one.
static std::string TextOfDisplayBlock(uintptr_t block) {
    if (!block) return "";
    std::string s = TryDecodeFStringAt(block);
    if (!s.empty()) return s;
    int32_t refs = 0;
    if (!Macht::ReadSafe(block, refs) || refs <= 0 || refs > 0xFFFFFF) return "";
    return TryDecodeFStringAt(block + 0x08);
}

// An FStringTableEntry: its owner (a weak pointer), the source string and, on UE4, the translation.
static std::string TextOfTableEntry(uintptr_t entry) {
    if (!entry) return "";
    std::string s = TextOfDisplayBlock(PtrAt(entry + 0x20));
    return s.empty() ? TryDecodeFStringAt(entry + 0x10) : s;
}

// The reference data a string table text shares: UE5 keeps the translation in it once the text has been shown, and every
// version keeps the entry. The pointer to the translation comes after the one to the entry, so all are tried for the first.
static std::string TextOfTableReference(uintptr_t ref) {
    if (!ref) return "";
    constexpr int kFirst = 0x20, kLast = 0x40;
    constexpr int kEntryFrom58 = 0x18;   // one pointer earlier from 5.8 on, where the object's weak link to itself is one
    for (int off = kFirst; off <= kLast; off += 8) {
        std::string s = TextOfDisplayBlock(PtrAt(ref + off));
        if (!s.empty()) return s;
    }
    for (int off = kFirst; off <= kLast; off += 8) {
        const uintptr_t entry = PtrAt(ref + off);
        if (HoldsVtable(entry)) continue;   // the count of who holds the entry, not an entry
        std::string s = TextOfTableEntry(entry);
        if (!s.empty()) return s;
    }
    return TextOfTableEntry(PtrAt(ref + kEntryFrom58));
}

// UE4's TTextData<history> at `data`.
static std::string TextOfValueHistory(uintptr_t data) {
    std::string s = TextOfDisplayBlock(PtrAt(data + 0x08));
    if (!s.empty()) return s;
    s = TryDecodeFStringAt(data + 0x28);
    if (!s.empty()) return s;
    // A generated text's own string is the one a CRITICAL_SECTION follows ({debug info, LockCount -1, RecursionCount 0}
    // when nobody holds it): a date's time zone and a price's currency code come earlier in the object.
    std::string first;
    for (int off = 0x30; off <= 0x98; off += 8) {
        if (HoldsVtable(data + off)) break;
        s = TryDecodeFStringAt(data + off);
        if (s.empty()) continue;
        int32_t lock[2] = {};
        if (Macht::ReadBytesSafe(data + off + 0x18, lock, sizeof(lock)) && lock[0] == -1 && lock[1] == 0) return s;
        if (first.empty()) first = s;
    }
    return first;
}

static std::string ReadFTextString(uintptr_t ftextAddr) {
    if (!ftextAddr) return "";

    // Read ITextData* (first 8 bytes of FText)
    uintptr_t textDataPtr = 0;
    if (!Macht::ReadSafe(ftextAddr, textDataPtr) || !textDataPtr) return "";

    // No history is smaller than this, so what is before it is this text's own, whatever it looks like: 5.6 leaves the
    // bytes beside its revision number as they were, and those can be an old pointer.
    constexpr int kSmallest = 0x20;

    const bool indirect = HoldsVtable(textDataPtr + 0x08);
    const bool byValue  = !indirect && HoldsVtable(textDataPtr + 0x18);
    if (indirect) {
        // 4.22 on shares the reference data; before it the entry is in the history itself, after the key.
        std::string s = TextOfTableReference(PtrAt(textDataPtr + 0x18));
        for (int off = 0x30; s.empty() && off <= 0x38; off += 8) s = TextOfTableEntry(PtrAt(textDataPtr + off));
        return s;   // the key is not the text
    }
    if (byValue) {
        std::string s = TextOfValueHistory(textDataPtr);
        if (!s.empty()) return s;
    } else {
        for (int off = 0x10; off <= 0x30; off += 8) {
            if (off >= kSmallest && HoldsVtable(textDataPtr + off)) break;   // the next object
            std::string s = TryDecodeFStringAt(textDataPtr + off);
            if (s.empty()) continue;
            std::string translated = TextOfDisplayBlock(PtrAt(textDataPtr + off + 0x10));
            return translated.empty() ? s : translated;
        }
        for (int off = 0x10; off <= 0x18; off += 8) {
            const uintptr_t ref = PtrAt(textDataPtr + off);
            if (Macht::LooksLikeImagePointer(ref)) continue;   // an empty key, or an old pointer: shared data is on the heap
            std::string s = TextOfTableReference(ref);
            if (!s.empty()) return s;
        }
    }

    // Bounded, layout-agnostic scan, for the forks. It ends where the next heap object's vtable is.
    const int kScanBegin = 0x08;   // skip the vtable at +0x00
    int       scanEnd    = 0x90;
    for (int off = kSmallest; off <= scanEnd; off += 8)
        if (HoldsVtable(textDataPtr + off)) scanEnd = off - 8;

    // Pass 1: FString stored INLINE at FTextData+offset. Ascending order → the earliest real header wins.
    for (int off = kScanBegin; off <= scanEnd; off += 8) {
        std::string s = TryDecodeFStringAt(textDataPtr + off);
        if (!s.empty()) return s;
    }

    // Pass 2: pointer INDIRECTION (UE<=5.3 TSharedPtr<FString> at inner +0x00;
    // UE5.4+ FRefCountedDisplayString {atomic refcount; FString} at inner +0x08).
    // Only reached when no inline FString resolved. A pointer with a count and a room for more after it is an array: the
    // arguments of a formatted text whose result is empty, where the first string is an argument's name.
    for (int off = kScanBegin; off <= scanEnd; off += 8) {
        uintptr_t inner = 0;
        if (!Macht::ReadSafe(textDataPtr + off, inner) || !inner) continue;
        int32_t count[2] = {};
        if (Macht::ReadBytesSafe(textDataPtr + off + 8, count, sizeof(count)) && count[0] > 0 && count[1] >= count[0] && count[1] <= 0x1000) continue;
        for (int io = 0x00; io <= 0x18; io += 8) {
            std::string s = TryDecodeFStringAt(inner + io);
            if (!s.empty()) return s;
        }
    }

    return "";
}

uintptr_t GetClass(uintptr_t uobjectAddr) {
    if (!uobjectAddr) return 0;
    uintptr_t cls = 0;
    Macht::ReadSafe(uobjectAddr + Grimoire::OFF_UOBJECT_CLASS, cls);
    return cls;
}

uintptr_t GetOuter(uintptr_t uobjectAddr) {
    if (!uobjectAddr) return 0;
    uintptr_t outer = 0;
    Macht::ReadSafe(uobjectAddr + DynOff::UOBJECT_OUTER, outer);
    return outer;
}

std::string GetName(uintptr_t uobjectAddr) {
    if (!uobjectAddr) return "";

    // Read the FName bytes FIRST — they are both the cache's witness and the decode's
    // input, so this replaces ReadFName rather than adding a read. Same tolerance
    // ReadFName has and for the same reason: ComparisonIndex must read, Number may
    // fail and default to 0. Kept as two reads, not one 8-byte load, so an unaligned
    // or half-mapped address keeps that tolerance: a failed Number read does not lose
    // the ComparisonIndex.
    const uintptr_t fnameAddr = uobjectAddr + Grimoire::OFF_UOBJECT_NAME;
    NameWitness live{};
    if (!Macht::ReadSafe(fnameAddr, live.comparisonIndex)) return "";
    if (FNameHasNumber()) Macht::ReadSafe(fnameAddr + DynOff::FNAME_NUMBER, live.number);
    if (const int at = DynOff::FNameDisplayOffset(); at >= 0) Macht::ReadSafe(fnameAddr + at, live.displayIndex);

    // Check name cache first — avoids repeated FNamePool lookups. The key is an
    // address the engine recycles, so a hit is only served when the bytes it was
    // decoded from still read the same; otherwise fall through and re-decode.
    {
        std::lock_guard<std::mutex> lk(s_nameCacheMutex);
        auto it = s_nameCache.find(uobjectAddr);
        if (it != s_nameCache.end() && it->second.witness == live)
            return it->second.name;
    }

    std::string name = Serie::GetString(DynOff::FNameDisplayOffset() < 0 ? live.comparisonIndex
        : Serie::TextIndex(live.comparisonIndex, live.displayIndex), live.number);

    // Only cache non-empty names (empty could be transient read failure).
    // Assign, not try_emplace: a stale entry MUST be replaced, and that is safe here
    // precisely because this cache hands out copies — the hit above returns by value
    // with the copy made under the lock, so no reference into this map ever escapes.
    // (The two class caches do hand out references, which is why they cannot do this.)
    if (!name.empty()) {
        std::unordered_map<uintptr_t, NameCacheEntry> full;   // freed after the lock: other threads need not wait for it
        std::lock_guard<std::mutex> lk(s_nameCacheMutex);
        // Bounded here and not only by ClearNameCache: a client that stays connected (the MCP server) keeps the last
        // disconnect from coming. All of it goes at once -- a name let go is only decoded again.
        if (s_nameCache.size() >= kMaxNameCacheEntries && !s_nameCache.count(uobjectAddr)) full.swap(s_nameCache);
        s_nameCache[uobjectAddr] = NameCacheEntry{live, name};
    }

    return name;
}

void ClearNameCache() {
    // Release the per-UObject name cache. Called at the start of each snapshot
    // capture / engine re-scan, and from Fern's last-connection teardown / Fern::Stop.
    // swap()-with-empty frees the bucket array too, not just the strings.
    //
    // Two reasons to purge, and STALENESS IS NOT ONE OF THEM: every hit is
    // witnessed against the FName bytes it was decoded from, so a recycled address
    // cannot return a destroyed object's name even between purges.
    // The reasons are (a) giving the memory back — GetName itself bounds it, at kMaxNameCacheEntries — and (b) covering a
    // Serie::Init re-run, the one event that can remap a ComparisonIndex and so make
    // an unchanged witness decode to a different string.
    //
    // The class/struct/enum layout caches are intentionally kept: they are per-class
    // (small, layout-stable) and expensive to rebuild. Note they are NOT witnessed,
    // so a name baked into ClassInfo::Name/FullPath/SuperName by WalkClass can still
    // be stale after a recycle — that is a separate open finding, not an oversight.
    std::lock_guard<std::mutex> lk(s_nameCacheMutex);
    std::unordered_map<uintptr_t, NameCacheEntry>().swap(s_nameCache);
}

bool SawUtf8OrAnsiStr() {
    return s_sawUtf8OrAnsiStr.load(std::memory_order_relaxed);
}

int32_t GetIndex(uintptr_t uobjectAddr) {
    if (!uobjectAddr) return -1;
    int32_t index = 0;
    return Macht::ReadSafe(uobjectAddr + Grimoire::OFF_UOBJECT_INDEX, index) ? index : -1;
}

// Public thin wrappers around the file-static ReadFString / ReadFName /
// ReadFTextString helpers so cross-TU consumers (Aura Radar path)
// don't need to duplicate the FString header decode + UTF-16 sanitize
// logic. Keeping the static helpers in place avoids touching the
// thousand-plus existing call sites in this TU.
std::string ReadFStringAt(uintptr_t instanceAddr, int32_t offset) {
    if (!instanceAddr) return "";
    return ReadFString(instanceAddr, offset);
}

std::string ReadStringPropertyAt(const std::string& typeName, uintptr_t instanceAddr, int32_t offset) {
    if (!instanceAddr) return "";
    switch (StringPropertyWidth(typeName)) {
        case 2:  return ReadFString(instanceAddr, offset);
        case 1:  return ReadFUtf8String(instanceAddr, offset);
        default: return "";
    }
}

bool StringValueReadable(const std::string& typeName, uintptr_t addr) {
    if (!addr) return false;
    if (const int width = StringPropertyWidth(typeName)) {
        uint8_t hdr[12];
        if (!Macht::ReadBytesSafe(addr, hdr, sizeof(hdr))) return false;
        uintptr_t data = 0;
        int32_t num = 0;
        std::memcpy(&data, hdr, sizeof(data));
        std::memcpy(&num, hdr + 8, sizeof(num));
        if (num == 0) return true;
        if (!data || !IsPlausibleStringCount(num)) return false;
        std::vector<uint8_t> text(static_cast<size_t>(num) * width);
        return Macht::ReadBytesSafe(data, text.data(), text.size());
    }
    if (typeName == "NameProperty") {
        int32_t index = 0;
        return Macht::ReadSafe(addr, index);
    }
    if (typeName == "TextProperty") {
        uintptr_t data = 0, vtable = 0;
        return Macht::ReadSafe(addr, data) && (!data || Macht::ReadSafe(data, vtable));
    }
    return false;
}

std::vector<StringResult> ReadStringResults(const std::vector<FunctionParam>& params, const uint8_t* buf, size_t size,
                                            const std::vector<int32_t>& ownOffsets) {
    std::vector<StringResult> out;
    if (!buf) return out;
    const uintptr_t base = reinterpret_cast<uintptr_t>(buf);
    for (const auto& p : params) {
        if (!p.isReturn && !p.isOut) continue;
        if (!StringPropertyWidth(p.typeName) || p.offset < 0 || static_cast<size_t>(p.offset) + 16 > size) continue;
        if (std::find(ownOffsets.begin(), ownOffsets.end(), p.offset) != ownOffsets.end()) continue;
        int32_t num = 0;
        std::memcpy(&num, buf + p.offset + 8, sizeof(num));
        StringResult r;
        r.offset = p.offset;
        r.name = p.name;
        if (num <= 0) {
            r.read = true;   // no characters: an empty string
        } else {
            r.text = ReadStringPropertyAt(p.typeName, base, p.offset);
            r.read = !r.text.empty() || num == 1;   // Num 1 is the terminator alone
        }
        out.push_back(std::move(r));
    }
    return out;
}

std::string ReadFNameAt(uintptr_t instanceAddr, int32_t offset) {
    if (!instanceAddr) return "";
    return ReadFName(instanceAddr + offset);
}

std::string ReadFTextStringAt(uintptr_t instanceAddr, int32_t offset) {
    if (!instanceAddr) return "";
    return ReadFTextString(instanceAddr + offset);
}

std::string GetFullName(uintptr_t uobjectAddr) {
    if (!uobjectAddr) return "";

    // Build path by walking Outer chain
    std::vector<std::string> parts;
    uintptr_t current = uobjectAddr;

    // Safety limit to prevent infinite loops
    for (int i = 0; i < 64 && current != 0; ++i) {
        std::string name = GetName(current);
        if (name.empty()) break;
        parts.push_back(name);
        current = GetOuter(current);
    }

    // Reverse to get outermost first
    std::reverse(parts.begin(), parts.end());

    // Join with '/' for packages, '.' for subobjects
    // Convention: Package/SubPackage.ObjectName:SubObject
    std::string result;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i == 0) {
            result = "/" + parts[i];
        } else if (i == parts.size() - 1 && parts.size() > 2) {
            result += "." + parts[i];
        } else {
            result += "/" + parts[i];
        }
    }

    return result;
}

// Read the type name from an FFieldClass* (FProperty mode)
static std::string GetFieldTypeName(uintptr_t ffieldAddr) {
    // FField::ClassPrivate at offset 0x08 -> FFieldClass*
    uintptr_t fieldClass = 0;
    if (!Macht::ReadSafe(ffieldAddr + DynOff::FFIELD_CLASS, fieldClass) || !fieldClass) {
        return "Unknown";
    }

    // FFieldClass::Name, at the offset Genau's joint probe latched
    std::string name = ReadFName(fieldClass + DynOff::FFIELDCLASS_NAME);
    // [UE51-CLASSPTRPROP] UE 5.0 / 5.1 build an FClassPtrProperty for every `TObjectPtr<UClass-derived>` UPROPERTY:
    // an FClassProperty subclass with no data of its own (UE_5.1 UnrealType.h) that serializes the same object
    // reference, and which 5.4 folded back into ClassProperty. Under its own name the SDK export would write such
    // members as raw bytes and the .usmap a slot of type Unknown, which an unversioned reader cannot size. The runtime
    // readers of an FProperty's type name come through here and see the ClassProperty it is; Genau's discovery-time
    // alignment probe reads the raw name before this module is set up, and lists ClassPtrProperty itself.
    if (name == "ClassPtrProperty") return "ClassProperty";
    return name;
}

// Read the type name from a UProperty* (UObject subclass, UE4 UProperty mode).
// UProperty inherits UObject, so its Class at +0x10 is a UClass whose Name is the type.
static std::string GetUPropertyTypeName(uintptr_t upropAddr) {
    uintptr_t cls = 0;
    if (!Macht::ReadSafe(upropAddr + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) return "";
    if (!Grimoire::IsUserspacePointer(cls)) return "";

    uint32_t nameIdx = 0;
    if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, nameIdx)) return "";
    return Serie::GetString(nameIdx);
}

// [UPROP-INNER-TYPENAME] A property's type name in the running mode: an FField's FFieldClass name, or -- on a
// UProperty engine, where a property IS a UObject -- its UClass name. The FField read on a UProperty lands on
// ObjectFlags | InternalIndex at +0x8 and names nothing, so a container inner probed with it goes untyped on such an
// engine.
static std::string GetPropertyTypeNameForMode(uintptr_t propAddr) {
    return DynOff::bUseFProperty ? GetFieldTypeName(propAddr) : GetUPropertyTypeName(propAddr);
}

// Walk the FField chain starting from the first field (UE4.25+ / UE5)
// [A2-STRUCT-PREVIEW-BOOLMASK] [A3-BOOL-NATIVE-NOWRITE] Probe an FBoolProperty's layout bytes on
// the plain UE5 FField walk, not only in WalkClassEx's enrichment: whatever walks a struct with plain
// WalkClass would otherwise see mask 0 and treat every packed bool as its whole byte.
static void ProbeBoolLayout(uintptr_t prop, FieldInfo& fi) {
    uint8_t boolBytes[4] = {};
    int baseOff = DynOff::bUseFProperty ? DynOff::FBOOLPROP_FIELDSIZE : DynOff::UBOOLPROP_FIELDSIZE;
    for (int tryOff : { baseOff, baseOff - 4, baseOff + 4, baseOff + 8, baseOff - 8 }) {
        if (tryOff < 0) continue;
        if (!Macht::ReadBytesSafe(prop + tryOff, boolBytes, 4)) continue;
        auto layout = ClassifyBoolLayout(boolBytes[0], boolBytes[1], boolBytes[2], boolBytes[3]);
        if (layout == BoolLayout::Packed) { fi.boolFieldMask = boolBytes[3]; return; }
        if (layout == BoolLayout::Native) { fi.boolNative = true; return; }
    }
}

// A bool property's { FieldSize, ByteOffset, ByteMask, FieldMask } into the field: a packed one's bit, or that it is a
// whole byte. Neither is set when the layout is not recognised. A row of a table and an object's field both read it here.
static void ReadBoolLayout(uintptr_t prop, LiveFieldValue& fv) {
    const int baseOff = DynOff::bUseFProperty ? DynOff::FBOOLPROP_FIELDSIZE : DynOff::UBOOLPROP_FIELDSIZE;
    for (int tryOff : { baseOff, baseOff - 4, baseOff + 4, baseOff + 8, baseOff - 8 }) {
        uint8_t b[4] = {};
        if (tryOff < 0 || !Macht::ReadBytesSafe(prop + tryOff, b, 4)) continue;
        const uint8_t fieldSize = b[0], byteOff = b[1], byteMask = b[2], fieldMask = b[3];
        auto oneBit = [](uint8_t m) { return m != 0 && (m & (m - 1)) == 0; };
        if (fieldSize == 1 && oneBit(fieldMask) && byteOff <= 7 && oneBit(byteMask)) {
            fv.boolFieldMask  = fieldMask;
            fv.boolByteOffset = byteOff;
            fv.boolBitIndex   = 0;
            for (uint8_t m = fieldMask; m > 1; m >>= 1) ++fv.boolBitIndex;
            return;
        }
        // [A3-BOOL-NATIVE-NOWRITE] Said explicitly: unsaid, it is indistinguishable from a missed probe, so the UI
        // sees mask 0 and its write is a no-op. Fern publishes `bool_native`.
        if (ClassifyBoolLayout(fieldSize, byteOff, byteMask, fieldMask) == BoolLayout::Native) {
            fv.boolNative = true;
            return;
        }
    }
}

// The value of the bool whose layout ReadBoolLayout read, from its byte.
static void PutBoolValue(uint8_t raw, LiveFieldValue& fv) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%02X", raw);
    fv.hexValue = buf;
    if (fv.boolBitIndex < 0) { fv.typedValue = raw ? "true" : "false"; return; }
    snprintf(buf, sizeof(buf), "%s (bit %d, mask 0x%02X)", (raw & fv.boolFieldMask) ? "true" : "false",
             fv.boolBitIndex, fv.boolFieldMask);
    fv.typedValue = buf;
}

static void WalkFFieldChain(uintptr_t firstField, std::vector<FieldInfo>& fields) {
    // UE5.3+: ChildProperties may come from an FFieldVariant read — strip tag bit defensively
    uintptr_t current = DynOff::StripFFieldTag(firstField);
    int safetyLimit = 4096;
    // Cycle detection: a destroyed class with recycled memory can form a chain
    // that loops back on itself. The counter alone would still iterate 4096x
    // reading garbage; the seen-set short-circuits the moment we revisit a node.
    std::unordered_set<uintptr_t> seen;
    seen.reserve(64);

    while (current != 0 && safetyLimit-- > 0) {
        if (!seen.insert(current).second) {
            Sein::Warn("WALK:safe", "WalkFFieldChain: cycle detected at 0x%llx, aborting",
                (unsigned long long)current);
            break;
        }
        // UE5.3+: if tag bit indicates UObject rather than FField, skip this entry
        if (DynOff::IsFFieldVariantUObject(current)) break;

        FieldInfo fi{};
        fi.Address = current;

        // Read field name
        fi.Name = ReadFName(current + DynOff::FFIELD_NAME);

        // Read type name from FFieldClass
        fi.TypeName = GetFieldTypeName(current);

        // Lazy UE5.5+ version marker (see Ubel::SawUtf8OrAnsiStr): a reflected
        // Utf8StrProperty / AnsiStrProperty proves the engine is >= UE5.5. Cheap
        // — a string compare on a name we already read.
        if (!s_sawUtf8OrAnsiStr.load(std::memory_order_relaxed)
            && (fi.TypeName == "Utf8StrProperty" || fi.TypeName == "AnsiStrProperty"))
            s_sawUtf8OrAnsiStr.store(true, std::memory_order_relaxed);

        // Read offset and size (FProperty fields, may not be valid for non-property FFields)
        Macht::ReadSafe<int32_t>(current + DynOff::FPROPERTY_OFFSET, fi.Offset);
        Macht::ReadSafe<int32_t>(current + DynOff::FPROPERTY_ELEMSIZE, fi.Size);

        // [VND583-13] A Set / Map property's size says whether this build's TSet is sparse (0x50) or
        // compact (0x10, UE_USE_COMPACT_SET_AS_DEFAULT). Compact latches DynOff::bCompactSets; any other
        // size is only logged -- no engine is known to produce one.
        if (fi.Size != DynOff::SPARSE_SET_ELEMENT_SIZE && (fi.TypeName == "SetProperty" || fi.TypeName == "MapProperty")) {
            if (DynOff::IsCompactSetLayout(fi.Size, g_cachedUEVersion)) {
                if (!DynOff::bCompactSets.exchange(true))
                    Sein::Warn("WALK", "%s '%s' is 16 bytes: this build uses COMPACT sets (UE_USE_COMPACT_SET_AS_DEFAULT). "
                               "TSet/TMap contents are not decoded; only their counts are shown", fi.TypeName.c_str(),
                               fi.Name.c_str());
            } else {
                static std::atomic<bool> s_loggedOddSetSize{false};
                if (!s_loggedOddSetSize.exchange(true))
                    Sein::Warn("WALK", "%s '%s' has ElementSize 0x%X, not the sparse 0x50 -- its contents are still "
                               "read as a TSparseArray", fi.TypeName.c_str(), fi.Name.c_str(), fi.Size);
            }
        }
        // It lets a static C-array UPROPERTY (Type Foo[N]) report its full Size*ArrayDim footprint, so the
        // Native-C hole scan doesn't treat its tail as unmanaged.
        fi.ArrayDim = ReadArrayDim(current);
        Macht::ReadSafe<uint64_t>(current + DynOff::FPROPERTY_FLAGS, fi.PropertyFlags);

        // Alignment sanity warning. See Scharf.h for the per-type rules — uses
        // the engine-reported ElemSize for variable-width types (EnumProperty), and respects
        // CasePreservingName mode for FName layout. An inline check assuming every
        // EnumProperty is 4-byte and every NameProperty 8-byte aligned would raise dozens
        // of false positives per game on UE 5.x AActor-derived BPs.
        if (fi.Offset > 0 && !fi.TypeName.empty()
            && Scharf::IsAlignmentSuspicious(
                   fi.TypeName, fi.Offset, fi.Size, DynOff::bCasePreservingName)) {
            Sein::Warn("WALK", "Misaligned field '%s' (%s, size=%d) at offset 0x%X — possible wrong FPROPERTY_OFFSET",
                fi.Name.c_str(), fi.TypeName.c_str(), fi.Size, fi.Offset);
        }

        if (fi.TypeName == "BoolProperty")
            ProbeBoolLayout(current, fi);

        if (!fi.Name.empty()) {
            fields.push_back(fi);
        }

        // Move to next FField (strip tag bit for UE5.3+ safety)
        uintptr_t next = 0;
        if (!Macht::ReadSafe(current + DynOff::FFIELD_NEXT, next)) break;
        current = DynOff::StripFFieldTag(next);
    }
}

// Walk the UProperty chain (UE4 <4.25) — properties are UObject-derived (UField chain)
static void WalkUPropertyChain(uintptr_t firstField, std::vector<FieldInfo>& fields) {
    uintptr_t current = firstField;
    int safetyLimit = 4096;
    // Cycle detection — see WalkFFieldChain rationale.
    std::unordered_set<uintptr_t> seen;
    seen.reserve(64);

    while (current != 0 && safetyLimit-- > 0) {
        if (!seen.insert(current).second) {
            Sein::Warn("WALK:safe", "WalkUPropertyChain: cycle detected at 0x%llx, aborting",
                (unsigned long long)current);
            break;
        }
        FieldInfo fi{};
        fi.Address = current;

        // UProperty is UObject-derived, so Name is at UObject::Name
        fi.Name = ReadFName(current + Grimoire::OFF_UOBJECT_NAME);

        // Type name: UProperty's class name (e.g., "IntProperty", "FloatProperty")
        uintptr_t cls = 0;
        if (Macht::ReadSafe(current + Grimoire::OFF_UOBJECT_CLASS, cls) && cls) {
            fi.TypeName = ReadFName(cls + Grimoire::OFF_UOBJECT_NAME);
        } else {
            fi.TypeName = "Unknown";
        }

        // UE4 Children chain includes non-property UField types (UFunction, UEnum, etc.).
        // Skip them — they don't have UProperty layout (Offset/Size/Flags are garbage).
        if (fi.TypeName.find("Property") == std::string::npos) {
            uintptr_t next = 0;
            if (!Macht::ReadSafe(current + DynOff::UFIELD_NEXT, next)) break;
            current = next;
            continue;
        }

        // Read UProperty-specific fields
        Macht::ReadSafe<int32_t>(current + DynOff::UPROPERTY_OFFSET, fi.Offset);
        Macht::ReadSafe<int32_t>(current + DynOff::UPROPERTY_ELEMSIZE, fi.Size);
        fi.ArrayDim = ReadArrayDim(current);
        Macht::ReadSafe<uint64_t>(current + DynOff::UPROPERTY_FLAGS, fi.PropertyFlags);

        // UE4 UBoolProperty -> FieldMask byte
        if (fi.TypeName == "BoolProperty") {
            uint8_t boolBytes[4] = {};
            for (int tryOff : { DynOff::UBOOLPROP_FIELDSIZE, DynOff::UBOOLPROP_FIELDSIZE - 4,
                                DynOff::UBOOLPROP_FIELDSIZE + 4, DynOff::UBOOLPROP_FIELDSIZE + 8,
                                DynOff::UBOOLPROP_FIELDSIZE - 8 }) {
                if (tryOff < 0) continue;
                if (!Macht::ReadBytesSafe(current + tryOff, boolBytes, 4)) continue;
                auto layout = ClassifyBoolLayout(boolBytes[0], boolBytes[1], boolBytes[2], boolBytes[3]);
                if (layout == BoolLayout::Packed) { fi.boolFieldMask = boolBytes[3]; break; }
                if (layout == BoolLayout::Native) { fi.boolNative = true; break; }   // [A3-BOOL-NATIVE-NOWRITE]
            }
        }

        if (!fi.Name.empty()) {
            fields.push_back(fi);
        }

        // Move to next UField via UField::Next
        uintptr_t next = 0;
        if (!Macht::ReadSafe(current + DynOff::UFIELD_NEXT, next)) break;
        current = next;
    }
}

namespace {
// [WALKCLASS-MEMO-REUSE] Read from the address, not from the walk: the object's name (the FName's 8 bytes) and Outer,
// the heads of the two property chains, and the super. A memo entry whose witness no longer reads back describes a
// class that is gone. The name and Outer carry the identity: a data-only Blueprint adds no property and no function, so
// two siblings have null chains and one super, and only their names differ. Unreadable reads stay 0.
struct ClassWitness { uint64_t name = 0; uintptr_t outer = 0, childProps = 0, children = 0, super = 0; };
ClassWitness ReadClassWitness(uintptr_t cls) {
    ClassWitness w;
    if (!Macht::ReadBytesSafe(cls + Grimoire::OFF_UOBJECT_NAME, &w.name, sizeof(w.name))) w.name = 0;
    if (!Macht::ReadBytesSafe(cls + DynOff::UOBJECT_OUTER, &w.outer, sizeof(w.outer))) w.outer = 0;
    if (DynOff::bUseFProperty && !Macht::ReadBytesSafe(cls + DynOff::USTRUCT_CHILDPROPS, &w.childProps, sizeof(w.childProps)))
        w.childProps = 0;
    if (!Macht::ReadBytesSafe(cls + DynOff::USTRUCT_CHILDREN, &w.children, sizeof(w.children))) w.children = 0;
    if (!Macht::ReadBytesSafe(cls + DynOff::USTRUCT_SUPER, &w.super, sizeof(w.super))) w.super = 0;
    return w;
}
bool WitnessMatches(const ClassInfo& ci, const ClassWitness& w) {
    return ci.WitnessName == w.name && ci.WitnessOuter == w.outer && ci.WitnessChildProps == w.childProps &&
           ci.WitnessChildren == w.children && ci.WitnessSuper == w.super;
}
void StampWitness(ClassInfo& ci, const ClassWitness& w) {
    ci.WitnessName = w.name; ci.WitnessOuter = w.outer;
    ci.WitnessChildProps = w.childProps; ci.WitnessChildren = w.children; ci.WitnessSuper = w.super;
}
}  // namespace

// Cache for WalkClass results — class/struct field metadata doesn't change at
// runtime, so we cache by class address (within the property family's epoch,
// DynOff::FamilyCacheKey [FAMILY-EPOCH]) to avoid re-reading the FField chain
// on every WalkInstance call. This dramatically speeds up repeated drilldown/
// back navigation for large classes (e.g., 182 fields → 0ms vs re-walking).
// A class can be freed and another object allocated at its address, though; each
// entry's witness catches that and the class is walked again ([WALKCLASS-MEMO-REUSE]).
static std::unordered_map<uintptr_t, ClassInfo> s_walkClassCache;

// [FAMILY-EPOCH] Test seam: called by each epoch-keyed memo builder after its reads through the property family and
// before its publish, with the cache's name. Null in the product. dll_core_test, which #includes this file, sets it
// to move the family at exactly that point -- the one way to prove a build that a concurrent move overtook is not
// filed under the new epoch. Not declared in the header, so nothing outside this translation unit can set it.
static void (*g_beforeFamilyCachePublishForTest)(const char* cache) = nullptr;

// --- LRU bound for the cache above ---
//
// Legal here and ONLY here: WalkClass returns ClassInfo BY VALUE and every
// s_walkClassCache touch copies under s_walkClassCacheMutex, so evicting an entry
// cannot invalidate anything a caller is holding. The ENRICHED cache below hands
// out `const ClassInfo&` and is NOT bounded for exactly that reason.
//
// Recency is a list of addresses, newest at the front; the map from address to
// its list position makes touch-on-hit O(1). Both are guarded by the SAME mutex
// as the cache, so they cannot drift from it.
static std::list<uintptr_t> s_walkLru;
static std::unordered_map<uintptr_t, std::list<uintptr_t>::iterator> s_walkLruPos;

// Move `key` to the front. Caller MUST hold s_walkClassCacheMutex. The map and the LRU both hold
// DynOff::FamilyCacheKey(addr), never the bare address: a plain walk reads the bool layout through the
// property family, so its answer belongs to the family it was read under. [FAMILY-EPOCH]
static void TouchWalkLru(uintptr_t key) {
    auto it = s_walkLruPos.find(key);
    if (it == s_walkLruPos.end()) return;
    s_walkLru.splice(s_walkLru.begin(), s_walkLru, it->second);
}

// [WALKCLASS-MEMO-REUSE] Drop `key` (an entry whose class witness no longer reads back), LRU included. Legal for the
// same reason eviction is: this cache hands out copies. Caller MUST hold s_walkClassCacheMutex.
static void ForgetWalkClass(uintptr_t key) {
    auto pos = s_walkLruPos.find(key);
    if (pos != s_walkLruPos.end()) { s_walkLru.erase(pos->second); s_walkLruPos.erase(pos); }
    s_walkClassCache.erase(key);
}

// Insert-or-refresh `key`, evicting the least recently used entries until the
// cache is within its bound. Caller MUST hold s_walkClassCacheMutex.
static void PublishWalkClass(uintptr_t key, const ClassInfo& info) {
    auto [entry, inserted] = s_walkClassCache.try_emplace(key, info);
    if (!inserted) { TouchWalkLru(key); return; }

    s_walkLru.push_front(key);
    s_walkLruPos[key] = s_walkLru.begin();

    while (s_walkLru.size() > Ubel::kMaxWalkClassCacheEntries) {
        uintptr_t victim = s_walkLru.back();
        s_walkLru.pop_back();
        s_walkLruPos.erase(victim);
        s_walkClassCache.erase(victim);
    }
}

// Synthesize the native field layout for intrinsic UE core structs that carry no
// reflected child UPROPERTYs. FDateTime / FTimespan serialize a single `int64 Ticks`
// via custom serialization, not reflection, so their FField chain is empty and the
// UI can neither expand nor edit them. Injecting the known layout (one int64 Ticks at
// offset 0) lets the Live Walker drill in and in-place edit the raw ticks. Display-only
// formatting (readable date / duration) lives in the UI; the raw int64 is what gets
// read, edited, and exported. Keep this list small and exact — only structs whose
// native layout is stable and that genuinely lack reflected members.
static void InjectIntrinsicStructFields(const std::string& structName,
                                        std::vector<FieldInfo>& fields) {
    if (structName == "DateTime" || structName == "Timespan") {
        FieldInfo ticks{};
        ticks.Address  = 0;            // synthetic — no backing FProperty
        ticks.Name     = "Ticks";
        ticks.TypeName = "Int64Property";
        ticks.Offset   = 0;
        ticks.Size     = 8;
        fields.push_back(ticks);
    }
}

void GetClassCacheStats(size_t& outEntries, size_t& outFields, size_t& outApproxBytes) {
    std::lock_guard<std::mutex> lk(s_walkClassCacheMutex);
    outEntries = s_walkClassCache.size();
    outFields = 0;
    outApproxBytes = 0;
    for (const auto& kv : s_walkClassCache) {
        const ClassInfo& ci = kv.second;
        outFields += ci.Fields.size();
        outApproxBytes += EstimateClassInfoBytes(ci.Name.size(), ci.FullPath.size(),
                                                 ci.SuperName.size(), ci.Fields.size(),
                                                 sizeof(FieldInfo));
    }
}

// [A2-WALKCLASSEX-UNMAPPED] Once per address. An unreadable class is not memoized by WalkClassEx, so every later
// caller re-walks it -- Aura's scans do so once per OBJECT of that class -- and a warning per
// walk would flood walk-0.log. Bounded: past kMax distinct addresses it stays quiet, having said so once.
static std::mutex                    s_unreadableClassWarnMutex;
static std::unordered_set<uintptr_t> s_unreadableClassWarned;
static bool FirstUnreadableClassWarn(uintptr_t addr) {
    constexpr size_t kMax = 4096;
    std::lock_guard<std::mutex> lk(s_unreadableClassWarnMutex);
    if (s_unreadableClassWarned.size() >= kMax) return false;
    const bool first = s_unreadableClassWarned.insert(addr).second;
    if (first && s_unreadableClassWarned.size() == kMax)
        Sein::Warn("WALK:safe", "WalkClass: %zu unreadable class addresses reported -- further ones are not logged",
                   kMax);
    return first;
}

static ClassInfo WalkClassImpl(uintptr_t uclassAddr, bool& readOk);

ClassInfo WalkClass(uintptr_t uclassAddr) {
    bool readOk = true;
    return WalkClassImpl(uclassAddr, readOk);
}

// [A2-WALKCLASSEX-UNMAPPED] WalkClass, plus its read-fault VERDICT. Its fault exit returns {Address, PropertiesSize 0},
// which ShouldPublishClassWalk's value test ACCEPTS -- so a memo that gates on the value alone pins a transient fault
// forever. `readOk` is false exactly when that exit was taken; a cache hit was readable when it was cached.
static ClassInfo WalkClassImpl(uintptr_t uclassAddr, bool& readOk) {
    readOk = true;
    ClassInfo info{};
    if (!uclassAddr) return info;

    // Check cache first. Return a copy so callers read lock-free; node-based
    // unordered_map keeps the entry alive regardless of later inserts.
    const uintptr_t key = DynOff::FamilyCacheKey(uclassAddr);   // [FAMILY-EPOCH] taken once: the publish uses it too
    const ClassWitness witness = ReadClassWitness(uclassAddr);  // [WALKCLASS-MEMO-REUSE]
    {
        std::lock_guard<std::mutex> lk(s_walkClassCacheMutex);
        auto cacheIt = s_walkClassCache.find(key);
        if (cacheIt != s_walkClassCache.end()) {
            if (WitnessMatches(cacheIt->second, witness)) {
                TouchWalkLru(key);   // the lock is exclusive, so mutating on read is fine
                return cacheIt->second;
            }
            ForgetWalkClass(key);   // another object at this address since: walk what is there now
        }
    }

    info.Address = uclassAddr;
    StampWitness(info, witness);
    info.Name = GetName(uclassAddr);
    info.FullPath = GetFullName(uclassAddr);

    // Read SuperStruct
    Macht::ReadSafe(uclassAddr + DynOff::USTRUCT_SUPER, info.SuperClass);
    if (info.SuperClass) {
        info.SuperName = GetName(info.SuperClass);
        // Where this class's OWN properties start -- see the field's comment in Ubel.h.
        Macht::ReadSafe(info.SuperClass + DynOff::USTRUCT_PROPSSIZE, info.SuperPropertiesSize);
    }

    // Read PropertiesSize. The return is NOT discarded: it is half of the
    // memoization gate below (ReadSafe zeroes its out-param on failure, and 0 is a
    // legitimate PropertiesSize, so the value alone cannot distinguish "this class
    // declares nothing" from "this address is not mapped").
    const bool propsSizeReadOk =
        Macht::ReadSafe(uclassAddr + DynOff::USTRUCT_PROPSSIZE, info.PropertiesSize);

    // A FAULT here means uclassAddr is not mapped at all, which is a different fact
    // from "the value looks wrong": USTRUCT_PROPSSIZE is a small in-object offset
    // (Genau measures it at or past ChildProperties + 8), so even a mis-derived one still
    // lands inside a mapped object. Only an unmapped page faults — and that verdict is offset-independent,
    // which is why bailing on it is safe on a forked layout where the value test
    // would not be. Skips 4096 bounded-but-real FNamePool lookups down a garbage
    // FField chain. Falls through to the same un-memoized exit as the value gate.
    if (!propsSizeReadOk) {
        readOk = false;   // [A2-WALKCLASSEX-UNMAPPED] the verdict the memo gates need
        if (FirstUnreadableClassWarn(uclassAddr))
            Sein::Warn("WALK:safe",
                "WalkClass: 0x%llx is not readable at +0x%X — not a UStruct, or freed memory",
                (unsigned long long)uclassAddr, DynOff::USTRUCT_PROPSSIZE);
        return info;
    }

    LOG_DEBUG("WalkClass: %s (super=%s, size=%d) at 0x%llX",
              info.Name.c_str(), info.SuperName.c_str(), info.PropertiesSize,
              static_cast<unsigned long long>(uclassAddr));

    // Walk the property chain — dispatch based on UProperty vs FProperty mode
    if (DynOff::bUseFProperty) {
        // UE4.25+ / UE5: FField chain via ChildProperties
        // Tag-bit stripping is handled inside WalkFFieldChain for UE5.3+ safety
        uintptr_t childProps = 0;
        if (Macht::ReadSafe(uclassAddr + DynOff::USTRUCT_CHILDPROPS, childProps) && childProps) {
            WalkFFieldChain(childProps, info.Fields);
        }
    } else {
        // UE4 <4.25: UProperty chain via Children (UField chain includes properties)
        uintptr_t children = 0;
        if (Macht::ReadSafe(uclassAddr + DynOff::USTRUCT_CHILDREN, children) && children) {
            WalkUPropertyChain(children, info.Fields);
        }
    }

    // Capture the own-properties floor HERE -- after the own chain walk and BEFORE the
    // super chain is prepended below, which is the only point where info.Fields holds
    // exactly this class's own properties. See ClassInfo::OwnPropertiesStart.
    for (const auto& f : info.Fields) {
        if (info.OwnPropertiesStart < 0 || f.Offset < info.OwnPropertiesStart)
            info.OwnPropertiesStart = f.Offset;
    }

    // Walk inherited fields from SuperStruct chain.
    // Optimization: if a super class is already cached, reuse its fields
    // (which already include ITS super chain) instead of re-walking.
    uintptr_t super = info.SuperClass;
    int depth = 0;
    while (super != 0 && depth < 32) {
        // Check if super is already in cache — if so, use its full field list
        // (which includes its own supers) and stop walking further. Copy the
        // cached super's fields out while holding the lock.
        {
            std::lock_guard<std::mutex> lk(s_walkClassCacheMutex);
            const uintptr_t superKey = DynOff::FamilyCacheKey(super);
            auto superCacheIt = s_walkClassCache.find(superKey);
            // [WALKCLASS-MEMO-REUSE] A super freed and replaced at its address is walked below, not reused.
            if (superCacheIt != s_walkClassCache.end() && !WitnessMatches(superCacheIt->second, ReadClassWitness(super))) {
                ForgetWalkClass(superKey);
                superCacheIt = s_walkClassCache.end();
            }
            if (superCacheIt != s_walkClassCache.end()) {
                // A base class is reused by every subclass, so it is exactly what must
                // not be evicted for being "old" — the chain walk is a use.
                TouchWalkLru(superKey);
                const auto& superFields = superCacheIt->second.Fields;
                info.Fields.insert(info.Fields.begin(), superFields.begin(), superFields.end());
                break;  // cached super already includes its entire inheritance chain
            }
        }

        if (DynOff::bUseFProperty) {
            uintptr_t superChildProps = 0;
            if (Macht::ReadSafe(super + DynOff::USTRUCT_CHILDPROPS, superChildProps) && superChildProps) {
                std::vector<FieldInfo> inherited;
                WalkFFieldChain(superChildProps, inherited);
                info.Fields.insert(info.Fields.begin(), inherited.begin(), inherited.end());
            }
        } else {
            uintptr_t superChildren = 0;
            if (Macht::ReadSafe(super + DynOff::USTRUCT_CHILDREN, superChildren) && superChildren) {
                std::vector<FieldInfo> inherited;
                WalkUPropertyChain(superChildren, inherited);
                info.Fields.insert(info.Fields.begin(), inherited.begin(), inherited.end());
            }
        }

        uintptr_t nextSuper = 0;
        Macht::ReadSafe(super + DynOff::USTRUCT_SUPER, nextSuper);
        super = nextSuper;
        ++depth;
    }

    // Intrinsic core structs (FDateTime / FTimespan) reflect no child UPROPERTYs, so
    // the chain above yields nothing. Synthesize their native layout so the UI can
    // expand and edit the raw ticks. Only fires when no real fields were found, so any
    // engine build that *does* reflect them is left untouched.
    if (info.Fields.empty()) {
        InjectIntrinsicStructFields(info.Name, info.Fields);
    }

    // Sort by offset for clean display
    std::sort(info.Fields.begin(), info.Fields.end(),
              [](const FieldInfo& a, const FieldInfo& b) { return a.Offset < b.Offset; });

    LOG_INFO("WalkClass: %s — %zu fields", info.Name.c_str(), info.Fields.size());

    // Cache the result for subsequent WalkInstance calls. Concurrent builders of the
    // same class produce an equal ClassInfo (idempotent), so first-writer wins just as
    // harmlessly as last-writer — but try_emplace is NOT interchangeable with
    // `cache[addr] = info` here, because an assign-over-existing destroys the entry's
    // Fields vector. No reference into THIS map escapes (the hit at the top of this
    // function and the super-chain reuse below both COPY under s_walkClassCacheMutex);
    // it is s_walkClassExCache that hands out `const ClassInfo&`, and both maps follow
    // the same rule so the two cannot drift. This by-value map erases (LRU eviction,
    // ForgetWalkClass); the enriched memo never frees an entry, it parks a replaced one
    // ([WALKCLASS-MEMO-REUSE]), so a reference into it never dangles.
    //
    // The publish is GATED: ungated, any caller handing in a non-UStruct address would
    // poison the cache permanently — and callers do exactly that: WalkInstance walks the
    // class FIRST and only then applies IsPlausiblePropertiesSize to decide the address is
    // recycled, and UE5_WalkClassBegin (Frieren) is used by ue5_dissect.lua as its
    // is-this-an-instance probe, so it feeds raw INSTANCE addresses in by design. Deliberately gating the
    // PUBLISH and not the walk: DynOff::USTRUCT_PROPSSIZE is checked against Guid alone and
    // derived as ChildProperties + 8 when only Vector is found, so on a forked layout a
    // pre-walk bail would turn "fields fine, size wrong" into "no fields at all". Refusing to memoize only
    // costs a re-walk.
    if (ShouldPublishClassWalk(propsSizeReadOk, info.PropertiesSize)) {
        if (g_beforeFamilyCachePublishForTest) g_beforeFamilyCachePublishForTest("WalkClass");
        std::lock_guard<std::mutex> lk(s_walkClassCacheMutex);
        PublishWalkClass(key, info);
    } else {
        // Name the term that actually fired, and claim nothing beyond it: the walk may
        // well have parsed this class's fields. (SANEPROPS-2026-08-26)
        Sein::Warn("WALK:safe",
            "WalkClass: refusing to cache 0x%llx — PropertiesSize=%d is %s (read %s); "
            "the class pointer looks recycled",
            (unsigned long long)uclassAddr, info.PropertiesSize,
            info.PropertiesSize < 0 ? "negative" : "beyond the plausibility ceiling",
            propsSizeReadOk ? "ok" : "FAILED");
    }

    return info;
}

// --- WalkClassEx: enriched field type metadata ---

// Helper: read an FProperty* from a field address at a given offset, validate it returns
// a known property type name.  Returns the inner FProperty* address and its type name,
// or (0, "") if not found.
static std::pair<uintptr_t, std::string> ProbeInnerProperty(uintptr_t fieldAddr, int baseOffset) {
    static const int kProbeDeltas[] = { 0, 8, 4, 0xC, -4, -8, 0x10, -0x10 };
    for (int delta : kProbeDeltas) {
        int off = baseOffset + delta;
        if (off < 0) continue;
        uintptr_t inner = 0;
        if (!Macht::ReadSafe(fieldAddr + off, inner) || !inner) continue;
        std::string tn = GetPropertyTypeNameForMode(inner);
        if (!tn.empty() && tn != "Unknown" && tn.find("Property") != std::string::npos)
            return { inner, tn };
    }
    return { 0, "" };
}

// Public: resolve an FProperty/UProperty address to (name, type), validating
// that it is a real property (type name contains "Property"). Reuses
// GetFieldTypeName (FProperty) / the UProperty UClass-name path (UE4).
bool ResolvePropertyNameType(uintptr_t fieldAddr, std::string& outName, std::string& outType) {
    outName.clear();
    outType.clear();
    if (!fieldAddr) return false;

    if (DynOff::bUseFProperty) {
        outType = GetFieldTypeName(fieldAddr);                 // FFieldClass name
        if (outType.empty() || outType == "Unknown"
            || outType.find("Property") == std::string::npos)
            return false;
        outName = ReadFName(fieldAddr + DynOff::FFIELD_NAME);
    } else {
        // UE4 UProperty is a UObject: its UClass name (e.g. "FloatProperty") is the type.
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(fieldAddr + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls)
            return false;
        outType = GetName(cls);
        if (outType.empty() || outType.find("Property") == std::string::npos)
            return false;
        outName = GetName(fieldAddr);                          // UProperty name (OFF_UOBJECT_NAME)
    }

    // Reject an empty name or one that does not open like a name (a failed deref landing on garbage).
    if (!Utf8Helpers::IsPlausibleNameStart(outName))
        return false;
    return true;
}

// The name of the object in a property's subclass slot -- a StructProperty's UScriptStruct, an object property's
// PropertyClass -- or "" when the slot does not hold that kind of object. [STRUCTPROBE-ANY-NAME] A printable name
// alone is not the test: a named object of any other kind would type the member by ITS name.
static std::string ReadSlotObjectName(uintptr_t propAddr, bool (*isKind)(uintptr_t)) {
    uintptr_t ptr = 0;
    if (!Macht::ReadSafe(propAddr + DynOff::FSTRUCTPROP_STRUCT, ptr) || !ptr || !isKind(ptr)) return "";
    std::string name = GetName(ptr);
    if (!Utf8Helpers::IsPlausibleNameStart(name)) return "";
    return name;
}
static std::string ReadStructTypeName(uintptr_t propAddr)    { return ReadSlotObjectName(propAddr, IsScriptStructObject); }
static std::string ReadPropertyClassName(uintptr_t propAddr) { return ReadSlotObjectName(propAddr, IsClassObject); }

// [SDK-METACLASS] True when `cls` or one of its supers is named `name`. A class of classes -- UClass and its
// subclasses (BlueprintGeneratedClass, VerseClass, ...) -- is exactly a class whose chain reaches `Class`.
static bool ClassChainHasName(uintptr_t cls, const char* name) {
    for (int depth = 0; cls != 0 && depth < 16; ++depth) {
        if (GetName(cls) == name) return true;
        uintptr_t super = 0;
        if (!Macht::ReadSafe(cls + DynOff::USTRUCT_SUPER, super)) return false;
        cls = super;
    }
    return false;
}

// The engine's own metaclasses are recognised by NAME first, the SuperStruct chain walked only for any other subclass:
// a give-up session never measures USTRUCT_SUPER (its default is wrong on 4.11-4.21), and there the chain alone would
// drop every UserDefinedStruct, Blueprint class and UserDefinedEnum.
static bool MetaclassIsKind(uintptr_t obj, const char* root, bool (*knownMetaName)(const std::string&)) {
    if (!obj || !Grimoire::IsUserspacePointer(obj)) return false;
    const uintptr_t meta = GetClass(obj);
    if (!meta) return false;
    return knownMetaName(GetName(meta)) || ClassChainHasName(meta, root);
}

static bool IsEngineStructMetaName(const std::string& n) { return n == "ScriptStruct" || n == "UserDefinedStruct"; }

bool IsScriptStructObject(uintptr_t obj) {
    return MetaclassIsKind(obj, "ScriptStruct", IsEngineStructMetaName);
}

bool IsClassObject(uintptr_t obj) {
    return MetaclassIsKind(obj, "Class", Aura::IsClassLikeMeta);
}

// The engine's own UStruct metaclasses: the class family, the struct family and the function family.
static bool IsEngineStructKindMetaName(const std::string& n) {
    return Aura::IsClassLikeMeta(n) || IsEngineStructMetaName(n) || n == "Function" || n == "DelegateFunction" ||
           n == "SparseDelegateFunction" || n == "Struct";
}

bool IsStructKindObject(uintptr_t obj) {
    return MetaclassIsKind(obj, "Struct", IsEngineStructKindMetaName);
}

// A ByteProperty's Enum slot is null for a plain byte, and on a mis-derived family an enum slot holds whatever sits
// there, so a reader checks the pointer with this before taking a name through it; a printable name alone proves
// nothing. [STRUCTCACHE-ENUM-UNCHECKED] [ENUMSLOT-ANY-NAME] Like the struct and class checks it walks the metaclass
// chain, so an enum whose class is a UEnum subclass passes.
bool IsUEnumObject(uintptr_t obj) {
    return MetaclassIsKind(obj, "Enum", Aura::IsListedEnumClass);
}

// The named object in the subclass slot at `fieldAddr` that `isKind` accepts, or 0. [STRUCTPROBE-ANY-NAME] An object
// that merely has a name other than "None" is not enough: on a shifted layout the first slot's named neighbour would
// win. [FRIEREN-PROBE-OVERRUN] A proven slot answers alone; an unproven one is tried one aligned pointer either side
// and no wider, because a wide probe that ignores what the slot holds can answer a StructProperty's "PropertyClass"
// (or a null one) with a class from the NEXT heap block. The family start is 8-aligned [FPROP-FAMILY-ALIGN], so a +-4
// read can only land inside a pointer.
uintptr_t ProbeSubclassSlot(uintptr_t fieldAddr, bool (*isKind)(uintptr_t)) {
    if (!fieldAddr) return 0;
    const bool proven = IsSubclassSlotConfirmed();
    constexpr int kDeltas[] = { 0, -8, 8 };
    for (int delta : kDeltas) {
        if (proven && delta != 0) break;
        int tryOff = DynOff::FSTRUCTPROP_STRUCT + delta;
        if (tryOff < 0) continue;
        uintptr_t ptr = 0;
        if (Macht::ReadSafe(fieldAddr + tryOff, ptr) && ptr && isKind(ptr)) {
            std::string name = GetName(ptr);
            if (!name.empty() && name != "None") return ptr;
        }
    }
    return 0;
}

uintptr_t ReadPropertyEnum(uintptr_t propAddr, const std::string& typeName) {
    const int slot = typeName == "ByteProperty" ? DynOff::FBYTEPROP_ENUM
                   : typeName == "EnumProperty" ? DynOff::FENUMPROP_ENUM : -1;
    uintptr_t e = 0;
    if (slot < 0 || !propAddr || !Macht::ReadSafe(propAddr + slot, e) || !IsUEnumObject(e)) return 0;
    return e;
}

// [USMAP-ENUM-SIGNEDNESS] An EnumProperty's UnderlyingProp type -- the signedness its size cannot say, which both
// canonical .usmap writers take from here. FEnumProperty (and UE4's UEnumProperty) declares FNumericProperty*
// UnderlyingProp right before its UEnum* Enum, so it is read one pointer before the Enum slot. Call it only after
// that Enum slot validated: that is what proves the family is right here. Only an integer property is accepted, since
// no enum has any other underlying type; anything else is "" and the export falls back to the size.
static std::string ReadEnumUnderlyingType(uintptr_t enumPropAddr) {
    uintptr_t under = 0;
    if (!Macht::ReadSafe(enumPropAddr + DynOff::FENUMPROP_ENUM - 8, under) || !under) return std::string();
    std::string tn = GetPropertyTypeNameForMode(under);
    static const char* const kIntegerTypes[] = { "ByteProperty", "Int8Property", "Int16Property", "UInt16Property",
                                                 "IntProperty", "UInt32Property", "Int64Property", "UInt64Property" };
    for (const char* t : kIntegerTypes)
        if (tn == t) return tn;
    return std::string();
}

/// Whether this property is an enum stored as an unsigned integer. Asked only once its UEnum validated, as above.
static bool IsUnsignedEnum(uintptr_t prop, const std::string& typeName) {
    return typeName == "EnumProperty" && prop && ReadEnumUnderlyingType(prop).rfind("UInt", 0) == 0;
}

static bool IsPrintableName(const std::string& n) {
    return Utf8Helpers::IsPlausibleNameStart(n);
}

// [SDK-METACLASS] A class-valued property's two classes: PropertyClass, the class of the VALUE
// (`Class`, or a UClass subclass such as BlueprintGeneratedClass), and MetaClass, the UClass it holds a
// subclass of. MetaClass is the pointer right after PropertyClass in every supported layout, added as the class
// property's only member: 4.18..5.8 UnrealType.h, the RE-UE4SS layout templates and Dumper-7's Offsets.cpp agree
// for the hard and soft class properties, and 4.11-4.17's UAssetClassProperty does the same (UE_4.10 UnrealType.h;
// UE415_Flyinh's 4.15 PDB, PropertyClass +0x80 and MetaClass +0x88) -- so it is derived, never stored as a DynOff.
// The slot is the MODE's own subclass start. On a UProperty engine an underived FSTRUCTPROP_STRUCT sits one pointer
// past PropertyClass -- ON the MetaClass ([UPROP-SUBCLASS-SLOT]) -- and a family move after init can still leave
// it off for a while ([FAMILY-EPOCH]). That is why the PropertyClass read and validated here, not the plain
// FSTRUCTPROP_STRUCT read, becomes a class-valued property's obj_class.
// Validated before anything is published, because a wrong offset here reads a real UClass either way:
// PropertyClass must be a class of classes (which also proves the slot), and the pointer after it a UClass.
// Both empty when the anchor fails; metaClass alone empty when only the MetaClass fails -- the export then
// falls back to UClass*.
struct ClassValuedNames { std::string propertyClass; std::string metaClass; };

static ClassValuedNames ReadClassValuedNames(uintptr_t propAddr) {
    const int slot = DynOff::bUseFProperty
        ? DynOff::FSTRUCTPROP_STRUCT
        : DynOff::UPropertySubclassStart(g_cachedUEVersion);
    uintptr_t propertyClass = 0, meta = 0;
    if (!Macht::ReadSafe(propAddr + slot, propertyClass) || !propertyClass) return {};
    if (!ClassChainHasName(propertyClass, "Class")) {
        static std::atomic<bool> s_warned{false};
        if (!s_warned.exchange(true))
            Sein::Warn("WALK", "MetaClass: PropertyClass at +0x%X is not a class of classes -- MetaClass not read "
                       "(reported once)", slot);
        return {};
    }
    ClassValuedNames out;
    out.propertyClass = GetName(propertyClass);
    if (!IsPrintableName(out.propertyClass)) return {};
    if (!Macht::ReadSafe(propAddr + slot + 8, meta) || !meta) return out;
    if (!ClassChainHasName(GetClass(meta), "Class")) return out;
    std::string name = GetName(meta);
    if (!IsPrintableName(name)) return out;
    static std::atomic<bool> s_reported{false};
    if (!s_reported.exchange(true))
        Sein::Info("WALK", "MetaClass at +0x%X (PropertyClass +0x%X) validated -> '%s' (reported once)",
                   slot + 8, slot, name.c_str());
    out.metaClass = std::move(name);
    return out;
}

// The validated PropertyClass wins over a plain slot read, and an unvalidated read is left as it was.
static void ApplyClassValuedNames(uintptr_t propAddr, std::string& objClass, std::string& metaClass) {
    ClassValuedNames cv = ReadClassValuedNames(propAddr);
    if (!cv.propertyClass.empty()) objClass = std::move(cv.propertyClass);
    metaClass = std::move(cv.metaClass);
}

static bool IsClassValuedProperty(const std::string& tn) {
    // [UE4-ASSETPTR-PROPS] UAssetClassProperty adds its MetaClass after PropertyClass the same way (UE415_Flyinh's PDB).
    return tn == "ClassProperty" || tn == "SoftClassProperty" || tn == "AssetClassProperty";
}

// [SDK-CONTAINER-OBJCLASS] Every property type whose first subclass member is a class pointer:
// UObjectPropertyBase::PropertyClass for each of its flavours, and UInterfaceProperty::InterfaceClass at the same slot.
static bool IsObjectFamilyProperty(const std::string& tn) {
    return tn == "ObjectProperty" || tn == "ClassProperty" || tn == "WeakObjectProperty"
        || tn == "SoftObjectProperty" || tn == "SoftClassProperty" || tn == "InterfaceProperty"
        || tn == "LazyObjectProperty" || IsAssetPtrProperty(tn);   // [UE4-ASSETPTR-PROPS] soft, before 4.18
}

// One slot's class names, the field's own or a container's: the plain slot read for the object family, overridden
// by the validated PropertyClass -- and joined by the MetaClass -- for a class-valued one. A Map key / value and a Set
// element need them too, or the SDK export writes `class UObject*` for them. [SDK-CONTAINER-OBJCLASS]
static void ReadSlotClassNames(uintptr_t prop, const std::string& tn, std::string& objClass, std::string& metaClass) {
    if (IsObjectFamilyProperty(tn)) objClass = ReadPropertyClassName(prop);
    if (IsClassValuedProperty(tn)) ApplyClassValuedNames(prop, objClass, metaClass);   // [SDK-METACLASS]
}

// Forward declaration -- the definition lives further down this file.
// WalkClassEx calls it at the top to ensure FSTRUCTPROP_STRUCT is calibrated
// before any caller reads FProperty subclass extension fields.
static void CorrectSubclassOffsets(const std::vector<FieldInfo>& fields);

// Memo for the ENRICHED walk. Separate from s_walkClassCache because the two hold
// different things: that one holds WalkClass's plain fields, this one holds the same
// fields plus the type metadata read on top of them. Memoizing this walk matters:
// WalkClass's Fields is the FLATTENED inheritance chain, so an Actor subclass carries
// 100-300 FieldInfo of a few dozen std::string each, deep-copied on every call, and
// snapshot capture / group scan reach this per struct-array ELEMENT from every
// ParallelGObjectsScan worker at once.
static std::unordered_map<uintptr_t, ClassInfo> s_walkClassExCache;
static std::mutex s_walkClassExCacheMutex;
// [WALKCLASS-MEMO-REUSE] Entries a re-walk replaced. Extracted node handles keep their element where it was, so a
// reference a caller got before the re-walk stays readable; they are never freed, like the memo. One per address reuse.
static std::vector<std::unordered_map<uintptr_t, ClassInfo>::node_type> s_walkClassExParked;
// The bounds on that, since a parked entry is never freed.
//  * PER ADDRESS (the address alone, not the memo's epoch key: a re-init's epoch bump must not un-stop an address or
//    count it twice [WALKCLASS-STOP-EPOCH]): an address whose witness keeps changing -- an engine whose witness offsets read something
//    volatile, which would otherwise park and re-walk on every call -- stops being checked after kMaxRewalksPerAddress
//    re-walks and is answered from the memo without the witness, said in the log. The stop is STICKY: a match against the
//    stopped entry, every other turn of an alternation, must not clear it.
//  * Genuine reuse re-walks once and then HOLDS STILL: kHoldHitsToForgive matching hits in a row forgive an address
//    that has not stopped, so many level changes at one address never reach the bound. The count is per address: one
//    count for the whole process would switch the check off everywhere.
//  * PROCESS-WIDE, by estimated bytes: past kMaxParkedBytes no entry is parked any more (the memo answers without the
//    witness, said once) -- the last word on memory, whatever pattern the witnesses follow.
static constexpr uint32_t kMaxRewalksPerAddress = 8;
static constexpr uint32_t kHoldHitsToForgive    = 3;
static constexpr size_t   kMaxParkedBytes       = size_t(256) << 20;
// `offsets`: the witness offsets the count was taken under; when a re-init changes them the stop and the count are lifted
// ([WALKCLASS-STOP-OFFSETS]: a stop reached on wrong offsets must not outlive their correction). `counted`: the address
// is in s_walkClassExStopped already, so a later stop does not count it twice.
struct RewalkState { uint32_t rewalks = 0; uint32_t held = 0; bool stopped = false; bool counted = false; uint64_t offsets = 0; };
static uint64_t WitnessOffsetsKey() {
    auto u16 = [](int v) { return static_cast<uint64_t>(static_cast<uint16_t>(v)); };
    // Each offset is far below 0x8000, so 15 bits hold it; the top bit says whether the FField chain is read at all.
    return u16(DynOff::UOBJECT_OUTER) | (u16(DynOff::USTRUCT_CHILDPROPS) << 16) | (u16(DynOff::USTRUCT_CHILDREN) << 32) |
           ((u16(DynOff::USTRUCT_SUPER) & 0x7FFF) << 48) | (static_cast<uint64_t>(DynOff::bUseFProperty) << 63);
}
static std::unordered_map<uintptr_t, RewalkState> s_walkClassExRewalks;
static size_t s_walkClassExStopped     = 0;   // distinct addresses, whatever the epoch
static size_t s_walkClassExParkedBytes = 0;

void GetParkedClassWalks(size_t& outParked, size_t& outStoppedAddresses) {
    std::lock_guard<std::mutex> lk(s_walkClassExCacheMutex);
    outParked = s_walkClassExParked.size();
    outStoppedAddresses = s_walkClassExStopped;
}


// [USMAP-NESTED-CONTAINER-2026-12-30] How deep a container's inner is described. Unreal nests three at most (a list of
// optional lists); an inner that is no property at all can lead back to itself.
static constexpr int kMaxInnerDepth = 4;
static void EnrichField(FieldInfo& fi, int depth = 0);

// The inner property of one side of a container, described as a field of its own: what a type name, a struct, a class
// and an enum cannot say, which is what a container holds and how wide an enum is. Null when those say it all.
static std::shared_ptr<const FieldInfo> DescribeInner(uintptr_t prop, const std::string& type, int depth) {
    const bool container = type == "ArrayProperty" || type == "SetProperty" || type == "MapProperty" || type == "OptionalProperty";
    if (!prop || depth >= kMaxInnerDepth || (!container && type != "EnumProperty")) return nullptr;
    auto inner = std::make_shared<FieldInfo>();
    inner->Address = prop;
    inner->TypeName = type;
    inner->Offset = 0;
    inner->Size = 0;
    inner->PropertyFlags = 0;
    Macht::ReadSafe(prop + (DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE), inner->Size);
    if (!container && !FieldInfo::WideEnumCode(inner->Size, std::string())) return nullptr;
    EnrichField(*inner, depth + 1);
    return inner;
}

// A property's extended type metadata.
static void EnrichField(FieldInfo& fi, int depth) {
    if (!fi.Address) return;

    const auto& tn = fi.TypeName;

    // [A4-USMAP-CONTAINER-ENUM] A container inner's UEnum: a TEnumAsByte inner carries it at FBYTEPROP_ENUM, an
    // EnumProperty inner at FENUMPROP_ENUM. Read and validated exactly like the field's own enumName below.
    auto innerEnumOf = [](uintptr_t prop, const std::string& ptn) -> std::string {
        const uintptr_t e = ReadPropertyEnum(prop, ptn);   // [ENUMSLOT-ANY-NAME]
        if (!e) return std::string();
        std::string n = GetName(e);
        return (Utf8Helpers::IsPlausibleNameStart(n)) ? n : std::string();
    };
    // [WIDE-ENUM-LOW-BYTE]
    auto wideEnumOf = [](uintptr_t prop, const std::string& ptn) -> uint8_t {
        int32_t size = 0;
        if (ptn != "EnumProperty") return 0;
        Macht::ReadSafe(prop + (DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE), size);
        if (!FieldInfo::WideEnumCode(size, std::string())) return 0;
        return FieldInfo::WideEnumCode(size, ReadPropertyEnum(prop, ptn) ? ReadEnumUnderlyingType(prop) : std::string());
    };

    // StructProperty -> UScriptStruct name
    if (tn == "StructProperty") {
        fi.structType = ReadStructTypeName(fi.Address);
    }

    // The object family -> target UClass name. FObjectPropertyBase::PropertyClass is at the same offset as
    // FStructProperty::Struct; a container slot reads the same way through the same helper.
    else if (IsObjectFamilyProperty(tn)) {
        ReadSlotClassNames(fi.Address, tn, fi.objClassName, fi.metaClassName);
    }

    // ArrayProperty -> inner type
    else if (tn == "ArrayProperty") {
        auto [innerProp, innerTn] = ProbeInnerProperty(fi.Address, DynOff::FARRAYPROP_INNER);
        if (innerProp) {
            fi.innerType = innerTn;
            if (innerTn == "StructProperty")
                fi.innerStructType = ReadStructTypeName(innerProp);
            ReadSlotClassNames(innerProp, innerTn, fi.innerObjClass, fi.innerMetaClass);
            fi.innerEnumName = innerEnumOf(innerProp, innerTn);   // [A4-USMAP-CONTAINER-ENUM]
            fi.innerWideEnum = wideEnumOf(innerProp, innerTn);
            fi.innerOf = DescribeInner(innerProp, innerTn, depth);
        }
    }

    // OptionalProperty (UE 5.2+) -> wrapped value type.
    // FOptionalProperty is FProperty + FProperty* ValueProperty — same
    // shape as FArrayProperty, so reuse the same Inner offset probe.
    else if (tn == "OptionalProperty") {
        auto [innerProp, innerTn] = ProbeInnerProperty(fi.Address, DynOff::FARRAYPROP_INNER);
        if (innerProp) {
            fi.innerType = innerTn;
            if (innerTn == "StructProperty")
                fi.innerStructType = ReadStructTypeName(innerProp);
            ReadSlotClassNames(innerProp, innerTn, fi.innerObjClass, fi.innerMetaClass);
            fi.innerEnumName = innerEnumOf(innerProp, innerTn);   // [A4-USMAP-CONTAINER-ENUM]
            fi.innerWideEnum = wideEnumOf(innerProp, innerTn);
            fi.innerOf = DescribeInner(innerProp, innerTn, depth);
        }
    }

    // MapProperty -> key type + value type
    // FMapProperty layout: KeyProp at ext+0, ValueProp at ext+8 (same probe as WalkInstance)
    else if (tn == "MapProperty") {
        static const int kProbeDeltas[] = { 0, 8, 4, 0xC, -4, -8, 0x10, -0x10 };
        for (int delta : kProbeDeltas) {
            int tryOff = DynOff::FSTRUCTPROP_STRUCT + delta;
            if (tryOff < 0) continue;
            uintptr_t keyProp = 0;
            if (!Macht::ReadSafe(fi.Address + tryOff, keyProp) || !keyProp) continue;
            std::string keyTn = GetPropertyTypeNameForMode(keyProp);
            if (keyTn.empty() || keyTn == "Unknown" || keyTn.find("Property") == std::string::npos)
                continue;
            // Found KeyProp — ValueProp is at +8
            uintptr_t valueProp = 0;
            Macht::ReadSafe(fi.Address + tryOff + 8, valueProp);
            std::string valTn = valueProp ? GetPropertyTypeNameForMode(valueProp) : "";
            if (valTn.empty() || valTn.find("Property") == std::string::npos) continue;

            fi.keyType = keyTn;
            fi.valueType = valTn;
            if (keyTn == "StructProperty")   fi.keyStructType = ReadStructTypeName(keyProp);
            if (valTn == "StructProperty")   fi.valueStructType = ReadStructTypeName(valueProp);
            fi.keyEnumName   = innerEnumOf(keyProp, keyTn);     // [A4-USMAP-CONTAINER-ENUM]
            fi.valueEnumName = innerEnumOf(valueProp, valTn);
            fi.keyWideEnum   = wideEnumOf(keyProp, keyTn);
            fi.valueWideEnum = wideEnumOf(valueProp, valTn);
            fi.keyOf   = DescribeInner(keyProp, keyTn, depth);
            fi.valueOf = DescribeInner(valueProp, valTn, depth);
            ReadSlotClassNames(keyProp, keyTn, fi.keyObjClass, fi.keyMetaClass);
            ReadSlotClassNames(valueProp, valTn, fi.valueObjClass, fi.valueMetaClass);
            break;
        }
    }

    // SetProperty -> element type
    else if (tn == "SetProperty") {
        auto [elemProp, elemTn] = ProbeInnerProperty(fi.Address, DynOff::FARRAYPROP_INNER);
        if (elemProp) {
            fi.elemType = elemTn;
            if (elemTn == "StructProperty")
                fi.elemStructType = ReadStructTypeName(elemProp);
            ReadSlotClassNames(elemProp, elemTn, fi.elemObjClass, fi.elemMetaClass);
            fi.elemEnumName = innerEnumOf(elemProp, elemTn);   // [A4-USMAP-CONTAINER-ENUM]
            fi.elemWideEnum = wideEnumOf(elemProp, elemTn);
            fi.elemOf = DescribeInner(elemProp, elemTn, depth);
        }
    }

    // EnumProperty -> UEnum name
    else if (tn == "EnumProperty") {
        fi.wideEnum = wideEnumOf(fi.Address, tn);
        if (const uintptr_t enumPtr = ReadPropertyEnum(fi.Address, tn)) {   // [ENUMSLOT-ANY-NAME]
            std::string ename = GetName(enumPtr);
            if (Utf8Helpers::IsPlausibleNameStart(ename))
                fi.enumName = ename;
            fi.enumUnderlyingType = ReadEnumUnderlyingType(fi.Address);   // [USMAP-ENUM-SIGNEDNESS]
        }
    }

    // ByteProperty -> check if it has an associated UEnum
    else if (tn == "ByteProperty") {
        if (const uintptr_t enumPtr = ReadPropertyEnum(fi.Address, tn)) {   // [ENUMSLOT-ANY-NAME]
            std::string ename = GetName(enumPtr);
            if (Utf8Helpers::IsPlausibleNameStart(ename))
                fi.enumName = ename;
        }
    }

    // BoolProperty -> FieldMask byte
    else if (tn == "BoolProperty") {
        uint8_t boolBytes[4] = {};
        int baseOff = DynOff::bUseFProperty ? DynOff::FBOOLPROP_FIELDSIZE : DynOff::UBOOLPROP_FIELDSIZE;
        for (int tryOff : { baseOff, baseOff - 4, baseOff + 4, baseOff + 8, baseOff - 8 }) {
            if (tryOff < 0) continue;
            if (!Macht::ReadBytesSafe(fi.Address + tryOff, boolBytes, 4)) continue;
            auto layout = ClassifyBoolLayout(boolBytes[0], boolBytes[1], boolBytes[2], boolBytes[3]);
            if (layout == BoolLayout::Packed) { fi.boolFieldMask = boolBytes[3]; break; }
            if (layout == BoolLayout::Native) { fi.boolNative = true; break; }   // [A3-BOOL-NATIVE-NOWRITE]
        }
    }
}

const ClassInfo& WalkClassEx(uintptr_t uclassAddr) {
    // Reference-return needs a stable object for the failure case too.
    static const ClassInfo s_emptyClassInfo{};
    if (!uclassAddr) return s_emptyClassInfo;

    const ClassWitness witness = ReadClassWitness(uclassAddr);   // [WALKCLASS-MEMO-REUSE]
    {
        std::lock_guard<std::mutex> lk(s_walkClassExCacheMutex);
        const uintptr_t hitKey = DynOff::FamilyCacheKey(uclassAddr);   // [FAMILY-EPOCH]
        auto it = s_walkClassExCache.find(hitKey);
        if (it != s_walkClassExCache.end()) {
            auto rs = s_walkClassExRewalks.empty() ? s_walkClassExRewalks.end() : s_walkClassExRewalks.find(uclassAddr);
            if (WitnessMatches(it->second, witness)) {
                // Holding still: enough matching hits in a row forgive an address that has not stopped.
                if (rs != s_walkClassExRewalks.end() && !rs->second.stopped && ++rs->second.held >= kHoldHitsToForgive) {
                    if (rs->second.counted) { rs->second.rewalks = 0; rs->second.held = 0; }   // keep: counted once
                    else s_walkClassExRewalks.erase(rs);
                }
                return it->second;
            }
            RewalkState& st = (rs != s_walkClassExRewalks.end()) ? rs->second : s_walkClassExRewalks[uclassAddr];
            const uint64_t offsets = WitnessOffsetsKey();
            if (st.offsets != offsets) { st.offsets = offsets; st.stopped = false; st.rewalks = 0; st.held = 0; }
            if (st.stopped) return it->second;
            if (st.rewalks >= kMaxRewalksPerAddress) {
                st.stopped = true;
                if (st.counted) return it->second;   // stopped before, under other offsets: counted once
                st.counted = true;
                if (++s_walkClassExStopped <= 16)
                    Sein::Warn("WALK:safe", "WalkClassEx: 0x%llx changed class %u times running -- no longer re-walked; "
                               "its last walk is answered", (unsigned long long)uclassAddr, kMaxRewalksPerAddress);
                return it->second;
            }
            if (s_walkClassExParkedBytes >= kMaxParkedBytes) {
                static bool s_saidFull = false;
                if (!s_saidFull) {
                    s_saidFull = true;
                    Sein::Warn("WALK:safe", "WalkClassEx: %zu replaced class walks kept (~%zu MB) -- no more are kept; a "
                               "class at a reused address is answered with the old walk from here on",
                               s_walkClassExParked.size(), s_walkClassExParkedBytes >> 20);
                }
                return it->second;
            }
            ++st.rewalks;
            st.held = 0;
            const ClassInfo& old = it->second;
            s_walkClassExParkedBytes += EstimateClassInfoBytes(old.Name.size(), old.FullPath.size(),
                                                               old.SuperName.size(), old.Fields.size(), sizeof(FieldInfo));
            // Another object at this address since the walk: park the old entry (callers hold references into it)
            // and walk what is there now.
            s_walkClassExParked.push_back(s_walkClassExCache.extract(it));
        }
    }

    // [DYNOFF-LATCH-STALE] Read before the plain walk, checked after the key below (DynOff::g_offsetValidations).
    const uint32_t validations = DynOff::SettledOffsetValidations();
    bool readOk = true;
    ClassInfo info = WalkClassImpl(uclassAddr, readOk);

    // Same memoization gate WalkClass applies, for the same reason — this cache is the
    // more widely consulted of the two (Property/Value Search, snapshot capture, CE
    // export, Solitar, Solide). [A2-WALKCLASSEX-UNMAPPED] The read verdict is
    // WalkClassImpl's own, never a constant `true`: WalkClass's fault exit returns
    // {Address, PropertiesSize 0}, which the value test ACCEPTS, so a transient fault
    // would be memoized forever and Aura's refusal gates (`Address != cls`) would pass with it.
    // Refusing to memoize means refusing to RETURN too — the signature is a
    // reference into this map — so a rejected class reads as empty rather than as
    // garbage fields. That trade is bounded: WalkInstance already hard-fails on this
    // exact predicate, so an engine fork that mis-derives USTRUCT_PROPSSIZE is broken
    // before reaching here; this widens an existing failure rather than creating one.
    // Placed BEFORE CorrectSubclassOffsets so a garbage class cannot calibrate the
    // process-wide FSTRUCTPROP_STRUCT offset off its own bogus fields.
    if (!ShouldPublishClassWalk(readOk, info.PropertiesSize)) {
        // Logged, because this refusal is INVISIBLE otherwise and it is not a cache
        // miss: the signature returns a reference into the map, so a refused class
        // reads as a class with NO FIELDS to every external caller (Aura's
        // container / ref caches treat `Address != cls` as the refusal signal), and
        // drops out of every search and export without a word. WalkClass has already
        // warned for this same address on this same path, so this adds one line per
        // refused class, not a flood. (SANEPROPS-2026-08-26)
        // [A2-WALKCLASSEX-UNMAPPED] An UNREADABLE class is refused without this line: WalkClass has
        // already said so, once per address, and this refusal is not memoized, so a line per call
        // WOULD be the flood. The next call re-walks it, and a page that came back walks normally.
        if (readOk) {
            Sein::Warn("WALK:safe",
                "WalkClassEx: 0x%llx REFUSED (PropertiesSize=%d) — returning an EMPTY "
                "ClassInfo, so every caller will see this class as having no fields",
                (unsigned long long)uclassAddr, info.PropertiesSize);
        }
        return s_emptyClassInfo;
    }

    // Calibrate FSTRUCTPROP_STRUCT (and the FProperty subclass extension
    // offsets that share its slot) BEFORE reading them -- here, not only in
    // WalkInstance: a caller that reaches WalkClassEx without a prior
    // WalkInstance (a value search's GObjects walk, for one) would otherwise
    // read uncalibrated: ReadStructTypeName returns "" for every
    // StructProperty, the nested-struct recursion in Aura::ScanForValue
    // bails, and a GAS / FGameplayAttributeData scan finds 0 candidates.
    //
    // CorrectSubclassOffsets returns at once while its latch names the
    // current family epoch (the latch alone: a slot proof does not stop
    // it), so calling it on every WalkClassEx costs a few atomic loads. It
    // probes again under the family write lock after a family move or the
    // end of an offset validation (DynOff::RetireFamilyEpoch), until one
    // call latches. The cost of a probe is bounded: at most 7 probe-delta
    // reads per StructProperty until one validates.
    CorrectSubclassOffsets(info.Fields);

    // [FAMILY-EPOCH] The key is taken HERE -- after the calibration above, which may move the family on purpose, and
    // before the first enrichment read through it -- and the publish below uses it. The plain walk's one family read,
    // the bool layout, is probed again below but overwritten only on a HIT: a classification the new base cannot
    // confirm keeps the plain walk's. Bounded -- every measured move keeps the true slot inside both probes' spreads,
    // and the classifier is strict (FieldSize 1, one mask bit) -- not "nothing predates this key".
    const uintptr_t key = DynOff::FamilyCacheKey(uclassAddr);
    // [DYNOFF-LATCH-STALE] An offset validation ended, or is ending, between the plain walk and this key: the walk read
    // field offsets it was still deriving, and this key may be the epoch its retire starts, so it is not published and
    // the call starts over -- under the settled offsets once the retire has finished (DynOff::g_offsetValidations says
    // what a restart during the retire itself can be served). A validation ends once per init, so this repeats only
    // when one ends mid-walk.
    if (DynOff::g_offsetValidations.load(std::memory_order_acquire) != validations) return WalkClassEx(uclassAddr);

    for (auto& fi : info.Fields) EnrichField(fi);

    // try_emplace, never assign: a concurrent builder of the same class may already
    // have published an entry whose reference another thread is reading. The two
    // results are equal (the enrichment is a pure function of the same reads), so
    // keeping the existing one costs nothing and keeps every handed-out reference
    // valid. Node-based map, and the only removal parks the node rather than freeing
    // it ([WALKCLASS-MEMO-REUSE]) ⇒ entries never move.
    // Only reachable for a class that passed the memoization gate above.
    StampWitness(info, witness);
    if (g_beforeFamilyCachePublishForTest) g_beforeFamilyCachePublishForTest("WalkClassEx");
    std::lock_guard<std::mutex> lk(s_walkClassExCacheMutex);
    return s_walkClassExCache.try_emplace(key, std::move(info)).first->second;
}

// ============================================================
// Shared reflection field lookup — see Ubel.h.
// Case-insensitive exact match first, then the first contains/excluding
// fuzzy match restricted to `typeFilter` (when given).
// ============================================================

static bool FieldNameIEquals(const std::string& a, const char* b) {
    size_t bl = std::strlen(b);
    if (a.size() != bl) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i]))
            != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

static bool FieldNameIContains(const std::string& hay, const char* needle) {
    std::string h = hay, n = needle;
    std::transform(h.begin(), h.end(), h.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(n.begin(), n.end(), n.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return h.find(n) != std::string::npos;
}

bool FindField(uintptr_t classAddr, const char* exact,
               const char* contains, const char* excluding,
               const char* typeFilter, FieldInfo& out) {
    if (!classAddr || !exact) return false;
    ClassInfo ci = WalkClass(classAddr);
    const FieldInfo* fuzzy = nullptr;
    for (const auto& f : ci.Fields) {
        if (FieldNameIEquals(f.Name, exact)) { out = f; return true; }
        if (!fuzzy && contains && FieldNameIContains(f.Name, contains)
            && (!excluding || !FieldNameIContains(f.Name, excluding))
            && (!typeFilter || f.TypeName == typeFilter))
            fuzzy = &f;
    }
    if (fuzzy) { out = *fuzzy; return true; }
    return false;
}

int32_t ReadArrayDim(uintptr_t propAddr) {
    const int32_t sizeAt = DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE;
    int32_t dim = 1;
    return propAddr && Macht::ReadSafe<int32_t>(propAddr + sizeAt - 4, dim) && dim >= 1 && dim <= 0x10000 ? dim : 1;
}

bool FindValue(uintptr_t classAddr, const std::string& name, FieldInfo& out, int32_t& index) {
    index = -1;
    if (FindField(classAddr, name.c_str(), nullptr, nullptr, nullptr, out)) return true;
    std::string property;
    int32_t place = 0;
    if (!SplitValueName(name, property, place)) return false;
    const ClassInfo ci = WalkClass(classAddr);
    for (const auto& f : ci.Fields) {
        if (!FieldNameIEquals(f.Name, property.c_str())) continue;
        const int32_t count = FixedCount(f, ci.PropertiesSize);
        if (count <= 1 || place >= count) return false;
        out = f;
        out.Offset += place * f.Size;
        index = place;
        return true;
    }
    return false;
}

int32_t FindFieldOffset(uintptr_t classAddr, const char* exact,
                        const char* contains, const char* excluding,
                        const char* typeFilter) {
    FieldInfo fi{};
    return FindField(classAddr, exact, contains, excluding, typeFilter, fi)
        ? fi.Offset : -1;
}

// [VND583-01] The function's own parameter shape: how many CPF_Parm properties it has and
// where the last one ends. This is what UFunction::NumParms / ParmsSize record, so it is the
// ground truth the FunctionFlags vote scores candidate offsets against. Reads the same chain
// WalkFunctions does (ChildProperties/FField::Next, or Children/UField::Next before 4.25).
static bool ReadParamShape(uintptr_t func, int& count, int& end) {
    constexpr uint64_t CPF_Parm = 0x0080;
    count = 0; end = 0;
    const bool fprop = DynOff::bUseFProperty;
    uintptr_t cur = 0;
    if (!Macht::ReadSafe(func + (fprop ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN), cur))
        return false;
    if (fprop) cur = DynOff::StripFFieldTag(cur);
    for (int limit = 256; cur != 0 && limit-- > 0; ) {
        if (fprop && DynOff::IsFFieldVariantUObject(cur)) break;
        uint64_t flags = 0;
        int32_t off = 0, size = 0;
        if (!Macht::ReadSafe<uint64_t>(cur + (fprop ? DynOff::FPROPERTY_FLAGS : DynOff::UPROPERTY_FLAGS), flags)) break;
        Macht::ReadSafe<int32_t>(cur + (fprop ? DynOff::FPROPERTY_OFFSET : DynOff::UPROPERTY_OFFSET), off);
        Macht::ReadSafe<int32_t>(cur + (fprop ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE), size);
        if (flags & CPF_Parm) {
            if (off < 0 || size <= 0 || off > 0x10000 || size > 0x10000) return false;   // not a real chain
            ++count;
            end = std::max(end, off + size);
        }
        uintptr_t next = 0;
        if (!Macht::ReadSafe(cur + (fprop ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT), next)) break;
        cur = fprop ? DynOff::StripFFieldTag(next) : next;
    }
    return count > 0;
}

namespace {
// One lock for the vote and for CheckVersionOverrideTail's later measurement, so the two never sample at once.
std::mutex s_funcFlagsMutex;

struct ParamShapeSample { uintptr_t f; int count; int end; };

// The first `want` UFunctions in GObjects order whose own parameter chain reads (ReadParamShape).
std::vector<ParamShapeSample> SampleParamShapes(int want) {
    std::vector<ParamShapeSample> samples;
    const int32_t total = Aura::GetCount();
    for (int32_t i = 0; i < total && static_cast<int>(samples.size()) < want; ++i) {
        uintptr_t obj = Aura::GetByIndex(i);
        if (!obj) continue;
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;
        if (ReadFName(cls + Grimoire::OFF_UOBJECT_NAME) != "Function") continue;
        ParamShapeSample s{ obj, 0, 0 };
        if (ReadParamShape(obj, s.count, s.end)) samples.push_back(s);
    }
    return samples;
}

// The FunctionFlags offsets the vote weighs under `ver`, in its order (ties keep the earlier): the measured
// primary, the version table, then the sweep.
std::vector<int> FunctionFlagsCandidates(unsigned ver) {
    const bool measured = DynOff::bOffsetsValidated.load(std::memory_order_acquire);
    std::vector<int> cands{ DynOff::FunctionFlagsPrimaryFor(ver, DynOff::bCasePreservingName,
                                                            DynOff::USTRUCT_PROPSSIZE, measured,
                                                            DynOff::bUseFProperty, DynOff::bPropsSizeLicensee) };
    auto addCand = [&](int c) { if (std::find(cands.begin(), cands.end(), c) == cands.end()) cands.push_back(c); };
    addCand(DynOff::FunctionFlagsOffsetFor(ver, DynOff::bCasePreservingName));
    for (int c : DynOff::FUNCTIONFLAGS_SWEEP) addCand(c);
    return cands;
}

// [UE-OVERRIDE-411] Where the samples themselves keep NumParms / ParmsSize, whatever the version says. Every
// base a reader can produce is weighed -- each candidate FunctionFlags offset plus a version shift of 0 or 2 and an
// extra of 0 or 4 -- with the vote's own per-sample rule, so a wrong version cannot hide the right base the way it
// hides it from the vote (which adds only its own version's shift). -1 when no base wins.
int MeasureTailBase(const std::vector<ParamShapeSample>& samples, const std::vector<int>& flagCands) {
    std::vector<int> bases;
    for (int c : flagCands)
        for (int gap : { 0, 2, 4, 6 })
            if (std::find(bases.begin(), bases.end(), c + gap) == bases.end()) bases.push_back(c + gap);
    std::vector<int> hits(bases.size(), 0);
    for (size_t b = 0; b < bases.size(); ++b) {
        for (const ParamShapeSample& s : samples) {
            uint8_t numParms = 0;
            uint16_t parmsSize = 0;
            const uintptr_t tail = s.f + bases[b];
            if (Macht::ReadSafe<uint8_t>(tail + 0x04, numParms)
                && Macht::ReadSafe<uint16_t>(tail + 0x06, parmsSize)
                && DynOff::FunctionTailMatches(numParms, parmsSize, s.count, s.end))
                ++hits[b];
        }
    }
    return DynOff::PickMeasuredTailBase(bases.data(), hits.data(), static_cast<int>(bases.size()),
                                        static_cast<int>(samples.size()));
}
}  // namespace

// [VND583-01] Decide UFunction::FunctionFlags' offset ONCE, by measurement. Candidates: the
// measured primary (PropertiesSize + 0x48/0x58), the version table, and the six template
// values; each with the version's own tail shift and an extra 0 or +4 (Split Fiction). A
// candidate scores a sample when NumParms / ParmsSize read at it match the sampled function's
// own parameter chain (DynOff::FunctionTailMatches). The winner needs >= 60% of at least 8
// samples; otherwise the measured primary is latched when there is one, and 0 (undecided)
// when there is not. Runs only after the offsets probe, because it walks property chains.
// The same samples then measure the tail base with no version in it (MeasureTailBase), which
// an override is held to: a new one before it is applied, and the one in force when it is published.
static void EnsureFunctionFlagsOffset() {
    if (DynOff::bUFunctionFlagsDetected.load(std::memory_order_acquire)) return;
    if (!DynOff::bOffsetsProbeRan.load(std::memory_order_acquire)) return;
    std::lock_guard<std::mutex> lk(s_funcFlagsMutex);
    if (DynOff::bUFunctionFlagsDetected.load(std::memory_order_relaxed)) return;
    // [RESCAN-DECOY-REINIT] Again under the lock: a GObjects replacement resets the verdict, then this vote under the same
    // lock, and a caller that passed the check above before the reset must not vote over the new pool's unmeasured offsets.
    if (!DynOff::bOffsetsProbeRan.load(std::memory_order_acquire)) return;

    const unsigned ver = g_cachedUEVersion;
    const bool measured = DynOff::bOffsetsValidated.load(std::memory_order_acquire);
    const std::vector<int> cands = FunctionFlagsCandidates(ver);
    const int primary = cands.front();
    const int table = DynOff::FunctionFlagsOffsetFor(ver, DynOff::bCasePreservingName);

    using Sample = ParamShapeSample;
    const std::vector<Sample> samples = SampleParamShapes(64);

    const int shift = DynOff::FunctionTailShiftFor(ver);
    int bestOff = 0, bestExtra = 0, bestHits = -1;
    for (int c : cands) {
        for (int extra : DynOff::UFUNCTION_TAIL_EXTRAS) {
            int hits = 0;
            for (const Sample& s : samples) {
                uint8_t numParms = 0;
                uint16_t parmsSize = 0;
                const uintptr_t tail = s.f + c + shift + extra;
                if (Macht::ReadSafe<uint8_t>(tail + 0x04, numParms)
                    && Macht::ReadSafe<uint16_t>(tail + 0x06, parmsSize)
                    && DynOff::FunctionTailMatches(numParms, parmsSize, s.count, s.end))
                    ++hits;
            }
            if (hits > bestHits) { bestHits = hits; bestOff = c; bestExtra = extra; }   // ties keep the earlier
        }
    }

    const int n = static_cast<int>(samples.size());
    const int need = std::max(6, (n * 6 + 9) / 10);
    if (n >= 8 && bestHits >= need) {
        DynOff::UFUNCTION_FLAGS = bestOff;
        DynOff::UFUNCTION_TAIL_EXTRA = bestExtra;
        LOG_INFO("DetectFunctionFlags: %d UFunction samples -> FunctionFlags=+0x%X tailExtra=+%d "
                 "(%d/%d votes; measured primary +0x%X, version table +0x%X)",
                 n, bestOff, bestExtra, bestHits, n, primary, table);
    } else {
        DynOff::UFUNCTION_FLAGS = measured ? primary : 0;
        DynOff::UFUNCTION_TAIL_EXTRA = 0;
        LOG_WARN("DetectFunctionFlags: inconclusive (%d samples, best +0x%X with %d votes, need %d) -- %s",
                 n, bestOff, bestHits < 0 ? 0 : bestHits, need,
                 measured ? "keeping the measured primary" : "undecided, readers keep the table + sweep");
    }

    // [UE-OVERRIDE-411] The vote adds only this version's shift, so under a version from the wrong side of
    // 4.18 -- a persisted override, set before any scan could check it -- it cannot find the tail. The measurement
    // can, and the readers follow it (DynOff::FunctionTailReadBase); the version is still wrong for this game in
    // whatever else it keys, so say so.
    const int tailBase = MeasureTailBase(samples, cands);
    DynOff::UFUNCTION_TAIL_MEASURED.store(tailBase, std::memory_order_relaxed);
    if (tailBase >= 0 && DynOff::UFUNCTION_FLAGS > 0) {
        const int layout = DynOff::FunctionTailBaseFor(ver, DynOff::UFUNCTION_FLAGS, DynOff::UFUNCTION_TAIL_EXTRA);
        if (layout != tailBase)
            LOG_WARN("DetectFunctionFlags: the sampled UFunctions keep NumParms / ParmsSize behind +0x%X, but UE %u's "
                     "layout puts them behind +0x%X -- that version does not fit this game's UFunctions (a wrong UE "
                     "version override?). The tail is read at the measured base; correct the version.",
                     tailBase, ver, layout);
    }
    DynOff::bUFunctionFlagsDetected.store(true, std::memory_order_release);
}

int FunctionFlagsOffset() {
    EnsureFunctionFlagsOffset();
    return DynOff::UFUNCTION_FLAGS;
}

void ResetFunctionFlagsVote() {
    std::lock_guard<std::mutex> lk(s_funcFlagsMutex);
    DynOff::UFUNCTION_FLAGS = 0;
    DynOff::UFUNCTION_TAIL_EXTRA = 0;
    DynOff::UFUNCTION_TAIL_MEASURED.store(-1, std::memory_order_relaxed);
    DynOff::bUFunctionFlagsDetected.store(false, std::memory_order_release);
}

void ResetValidatedLayoutProbes() {
    DynOff::FNAME_SIZE_MEASURED.store(0, std::memory_order_release);
    DynOff::bFNameSizeProbed.store(false, std::memory_order_release);
    DynOff::FNAME_ALIGN_MEASURED.store(0, std::memory_order_release);
    DynOff::bFNameAlignProbed.store(false, std::memory_order_release);
    DynOff::SOFTPATH_TOPLEVEL_MEASURED.store(-1, std::memory_order_release);
    DynOff::SOFTPATH_SIZE_MEASURED.store(0, std::memory_order_release);
    DynOff::SOFTPATH_SUBPATH_OFFSET.store(-1, std::memory_order_release);
    DynOff::SOFTPATH_SUBPATH_WIDTH.store(-1, std::memory_order_release);
    DynOff::bSoftPathProbed.store(false, std::memory_order_release);
}

// Where FunctionFlags sits when `ver` is judged: a decided offset stays latched across an override; undecided, it starts
// from `ver`'s own primary (ReadFuncFlagsAndParams). One rule for the override's refusal and for the published
// contradiction, so they cannot judge the same version differently.
static int TailFlagsOffFor(unsigned ver, int decided) {
    return decided > 0 ? decided
        : DynOff::FunctionFlagsPrimaryFor(ver, DynOff::bCasePreservingName, DynOff::USTRUCT_PROPSSIZE,
                                          DynOff::bOffsetsValidated.load(std::memory_order_acquire),
                                          DynOff::bUseFProperty, DynOff::bPropsSizeLicensee);
}

OverrideTailCheck CheckVersionOverrideTail(unsigned newVersion) {
    OverrideTailCheck r;
    // Asked before the override is applied, so a vote that runs here runs under the version the scan detected; the
    // measurement does not depend on the version either way.
    const int decided = FunctionFlagsOffset();
    int measured = DynOff::UFUNCTION_TAIL_MEASURED.load(std::memory_order_relaxed);
    // A re-init clears the probe flag and keeps the measurement, which the same game's UFunctions still fit, so a
    // held one judges until the new probe runs. With neither there is nothing to sample: property chains are read
    // only after the probe.
    const bool probeRan = DynOff::bOffsetsProbeRan.load(std::memory_order_acquire);
    if (!probeRan && measured < 0) return r;
    if (measured < 0) {
        // The vote's samples decided nothing -- typically too few UFunctions loaded when it ran. Sample again now,
        // over both versions' candidates.
        std::lock_guard<std::mutex> lk(s_funcFlagsMutex);
        std::vector<int> cands = FunctionFlagsCandidates(g_cachedUEVersion);
        for (int c : FunctionFlagsCandidates(newVersion))
            if (std::find(cands.begin(), cands.end(), c) == cands.end()) cands.push_back(c);
        if (decided > 0 && std::find(cands.begin(), cands.end(), decided) == cands.end()) cands.push_back(decided);
        measured = MeasureTailBase(SampleParamShapes(64), cands);
        if (measured >= 0) DynOff::UFUNCTION_TAIL_MEASURED.store(measured, std::memory_order_relaxed);
    }
    const int flagsOff = TailFlagsOffFor(newVersion, decided);
    // The base a refusal names: the version's layout with the extra the vote latched. Only the message reads it; the
    // verdict takes the extra the measurement implies (DynOff::CheckTailForVersion says why).
    r.versionBase  = DynOff::FunctionTailBaseFor(newVersion, flagsOff, decided > 0 ? DynOff::UFUNCTION_TAIL_EXTRA : 0);
    r.measuredBase = measured;
    r.verdict      = DynOff::CheckTailForVersion(newVersion, flagsOff, measured);
    return r;
}

bool OverrideInForceContradicted(unsigned versionInForce, bool userOverride) {
    if (!userOverride) return false;
    const int decided = FunctionFlagsOffset();
    return DynOff::OverrideContradictsTail(userOverride, versionInForce, TailFlagsOffFor(versionInForce, decided),
                                           DynOff::UFUNCTION_TAIL_MEASURED.load(std::memory_order_relaxed));
}

// Read UFunction::FunctionFlags (+ the NumParms/ParmsSize/ReturnValueOffset that
// sit at fixed offsets past it) into `fi`. Shared by WalkFunctions and
// ResolveFunctionInfo. `funcAddr` must already be a validated UFunction*; all
// reads are SEH-safe via Macht::ReadSafe.
static void ReadFuncFlagsAndParams(uintptr_t funcAddr, FunctionInfo& fi) {
    // [VND583-01] The offset is DECIDED by the vote above when it can be; then a zero read is
    // a zero, never a reason to sweep. Otherwise the primary (the measured PropertiesSize
    // relation, else the version table) and the sweep. The table, the measurements
    // behind it, and why 0xC0 must never appear here live on DynOff::FunctionFlagsOffsetFor.
    uint32_t funcFlags = 0;
    int funcFlagsOff = -1;
    const int decided = FunctionFlagsOffset();
    const int primary = decided > 0 ? decided
        : DynOff::FunctionFlagsPrimaryFor(g_cachedUEVersion, DynOff::bCasePreservingName,
                                          DynOff::USTRUCT_PROPSSIZE,
                                          DynOff::bOffsetsValidated.load(std::memory_order_acquire),
                                          DynOff::bUseFProperty, DynOff::bPropsSizeLicensee);

    if (decided > 0) {
        fi.flagsRead = Macht::ReadSafe<uint32_t>(funcAddr + decided, funcFlags);
        funcFlagsOff = decided;
    } else if (Macht::ReadSafe<uint32_t>(funcAddr + primary, funcFlags) && funcFlags != 0) {
        fi.flagsRead = true;
        funcFlagsOff = primary;
    } else {
        // Fallback: try all known offsets (skip primary, already tried).
        for (int tryOff : DynOff::FUNCTIONFLAGS_SWEEP) {
            if (tryOff == primary) continue;
            if (Macht::ReadSafe<uint32_t>(funcAddr + tryOff, funcFlags) && funcFlags != 0) {
                fi.flagsRead = true;
                funcFlagsOff = tryOff;
                break;
            }
        }
    }
    fi.functionFlags = funcFlags;

    // NumParms/ParmsSize/ReturnValueOffset follow FunctionFlags at +0x04 (uint8) / +0x06
    // (uint16) / +0x08 (uint16) -- EXCEPT on 4.11-4.17, where a uint16 RepOffset sits first and
    // shifts all three by 2; read at the flat offsets there, NumParms would be taken as ParmsSize and
    // every invoke buffer inside the game undersized. [A2-UFUNC-TAIL-4X] -- the table, and why it is keyed on the
    // version, live on DynOff::FunctionTailShiftFor. Once the sampled UFunctions have measured the
    // tail, that measurement decides instead, so a wrong version cannot move it [UE-OVERRIDE-411].
    if (funcFlagsOff >= 0) {
        const int tail = DynOff::FunctionTailReadBase(g_cachedUEVersion, funcFlagsOff,
                                                      decided > 0 ? DynOff::UFUNCTION_TAIL_EXTRA : 0,   // [VND583-01]
                                                      DynOff::UFUNCTION_TAIL_MEASURED.load(std::memory_order_relaxed));
        Macht::ReadSafe<uint8_t> (funcAddr + tail + 0x04, fi.numParms);
        Macht::ReadSafe<uint16_t>(funcAddr + tail + 0x06, fi.parmsSize);
        Macht::ReadSafe<uint16_t>(funcAddr + tail + 0x08, fi.returnValueOffset);
    }
}

static uintptr_t ParamSlotObject(uintptr_t prop, const std::string& typeName);   // defined with the parameter names below

static std::string PropertyTypeName(uintptr_t prop) {
    return DynOff::bUseFProperty ? GetFieldTypeName(prop) : GetUPropertyTypeName(prop);
}

// Can this parameter be a random stream? Yes as well for a struct that cannot be named.
static bool MayBeRandomStream(uintptr_t prop) {
    const std::string type = PropertyTypeName(prop);
    return type == "StructProperty" && (!ParamSlotObject(prop, type) || IsRandomStream(prop));
}

bool IsRandomStream(uintptr_t prop) {
    const std::string type = PropertyTypeName(prop);
    const uintptr_t layout = type == "StructProperty" ? ParamSlotObject(prop, type) : 0;
    return layout && GetName(layout) == "RandomStream";
}

uintptr_t DeclaredClassOf(uintptr_t prop) {
    const std::string type = prop ? PropertyTypeName(prop) : std::string();
    return type == "StructProperty" ? 0 : ParamSlotObject(prop, type);
}

uintptr_t ElementPropertyOf(uintptr_t arrayProp) {
    if (!arrayProp || PropertyTypeName(arrayProp) != "ArrayProperty") return 0;
    return ProbeInnerProperty(arrayProp, DynOff::FARRAYPROP_INNER).first;
}

std::vector<std::pair<std::string, uintptr_t>> DeclaredFunctions(uintptr_t cls) {
    std::vector<std::pair<std::string, uintptr_t>> out;
    uintptr_t at = 0;
    if (!cls || !Macht::ReadSafe(cls + DynOff::USTRUCT_CHILDREN, at)) return out;
    constexpr int kMaxChildren = 4096;   // as WalkFunctions: a chain that is a ring ends here
    for (int i = 0; at && i < kMaxChildren; ++i) {
        uintptr_t meta = 0, next = 0;
        if (Macht::ReadSafe(at + Grimoire::OFF_UOBJECT_CLASS, meta) && meta && GetName(meta) == "Function")
            out.emplace_back(GetName(at), at);
        if (!Macht::ReadSafe(at + DynOff::UFIELD_NEXT, next)) break;
        at = next;
    }
    return out;
}

bool ReadArguments(uintptr_t funcAddr, std::vector<FunctionArg>& args) {
    constexpr uint64_t CPF_Parm = 0x0080, CPF_ReturnParm = 0x0400;
    args.clear();
    const bool fprop = DynOff::bUseFProperty;
    uintptr_t cur = 0;
    if (!funcAddr || !Macht::ReadSafe(funcAddr + (fprop ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN), cur))
        return false;
    if (fprop) cur = DynOff::StripFFieldTag(cur);
    for (int seen = 0; cur != 0; ++seen) {
        uint64_t flags = 0;
        uintptr_t next = 0;
        if (seen >= 256 || (fprop && DynOff::IsFFieldVariantUObject(cur))
            || !Macht::ReadSafe<uint64_t>(cur + (fprop ? DynOff::FPROPERTY_FLAGS : DynOff::UPROPERTY_FLAGS), flags))
            return false;
        if (!(flags & CPF_Parm)) break;            // a Blueprint function's locals follow its parameters
        if (!(flags & CPF_ReturnParm)) args.push_back({ cur, flags });
        if (!Macht::ReadSafe(cur + (fprop ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT), next)) return false;
        cur = fprop ? DynOff::StripFFieldTag(next) : next;
    }
    return true;
}

bool ReadAssignedArgs(uintptr_t funcAddr, uint64_t& outs, uint64_t& constRefs) {
    outs = constRefs = 0;
    std::vector<FunctionArg> args;
    if (!ReadArguments(funcAddr, args) || args.size() > 64) return false;
    for (size_t i = 0; i < args.size(); ++i)
        if (args[i].IsOut()) (args[i].IsConst() && !MayBeRandomStream(args[i].prop) ? constRefs : outs) |= 1ull << i;
    return true;
}

// Resolve a single UFunction* to its (name, fullName, flags, numParms, parmsSize).
// Validates the meta-class name == "Function" first — this guards against stale/
// recycled pointers (e.g. a UFunction* recorded by the Live PE profiler whose slot
// was reused after a GC / level-load): a recycled object won't deref to a class
// named "Function". All reads are SEH-safe via Macht::ReadSafe, so a dead pointer
// fails safe. Returns false when funcAddr is not (or no longer) a UFunction.
bool ReadReturnSlot(uintptr_t funcAddr, int32_t& offset, int32_t& size) {
    constexpr uint64_t CPF_ReturnParm = 0x0400;
    if (!funcAddr) return false;
    // The same chain WalkFunctions reads (ChildProperties/FField::Next, or Children/UField::Next before 4.25).
    const bool fprop = DynOff::bUseFProperty;
    uintptr_t cur = 0;
    if (!Macht::ReadSafe(funcAddr + (fprop ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN), cur))
        return false;
    if (fprop) cur = DynOff::StripFFieldTag(cur);
    for (int limit = 256; cur != 0 && limit-- > 0; ) {
        if (fprop && DynOff::IsFFieldVariantUObject(cur)) break;
        uint64_t flags = 0;
        if (!Macht::ReadSafe<uint64_t>(cur + (fprop ? DynOff::FPROPERTY_FLAGS : DynOff::UPROPERTY_FLAGS), flags))
            break;
        if (flags & CPF_ReturnParm) {
            int32_t off = -1, sz = 0;
            if (!Macht::ReadSafe<int32_t>(cur + (fprop ? DynOff::FPROPERTY_OFFSET : DynOff::UPROPERTY_OFFSET), off)
                || !Macht::ReadSafe<int32_t>(cur + (fprop ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE), sz)
                || off < 0 || sz <= 0)
                return false;
            offset = off;
            size = sz;
            return true;
        }
        uintptr_t next = 0;
        if (!Macht::ReadSafe(cur + (fprop ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT), next)) break;
        cur = fprop ? DynOff::StripFFieldTag(next) : next;
    }
    return false;
}

uint32_t ParamBufferSize(const FunctionInfo& fi) {
    int64_t end = 0;
    for (const FunctionParam& p : fi.params)
        if ((p.isParm || p.isReturn) && p.offset >= 0 && p.size > 0)
            end = (std::max)(end, static_cast<int64_t>(p.offset) + p.size);
    return DynOff::ProcessEventBufferBytes(fi.parmsSize, end);
}

uint32_t ParamBufferSize(uintptr_t funcAddr, uint16_t parmsSize) {
    int64_t end = 0;
    int count = 0, shapeEnd = 0;
    if (ReadParamShape(funcAddr, count, shapeEnd)) end = shapeEnd;
    // The return value carries CPF_Parm as well, but ReadParamShape gives up on the whole chain at one implausible
    // entry; the return's own end still counts then, because ProcessEvent writes it.
    int32_t retOff = -1, retSize = 0;
    if (ReadReturnSlot(funcAddr, retOff, retSize))
        end = (std::max)(end, static_cast<int64_t>(retOff) + retSize);
    return DynOff::ProcessEventBufferBytes(parmsSize, end);
}

bool ResolveFunctionInfo(uintptr_t funcAddr, FunctionInfo& out) {
    if (!funcAddr) return false;
    uintptr_t metaClass = 0;
    if (!Macht::ReadSafe(funcAddr + Grimoire::OFF_UOBJECT_CLASS, metaClass) || !metaClass)
        return false;
    if (ReadFName(metaClass + Grimoire::OFF_UOBJECT_NAME) != "Function")
        return false;
    out = FunctionInfo{};
    out.address  = funcAddr;
    out.name     = GetName(funcAddr);
    out.fullName = GetFullName(funcAddr);
    ReadFuncFlagsAndParams(funcAddr, out);
    return true;
}

// ---- [TRACE-UNLOADED-NAMES] a function's identity, read at its first call ----
//
// The setup lives in atomics: SetFunctionCapture runs on the pipe thread, the reader on the hook. The table's lock
// orders a Set before StartRecording against every read of that recording; the atomics keep a Set during a
// recording (a second Start) from being a data race.
namespace {
constexpr size_t kMaxWidgetBases = 4;
std::atomic<int>       s_capFlagsOff{ -1 };
std::atomic<int>       s_capTailOff{ 0 };
std::atomic<uintptr_t> s_capWidget[kMaxWidgetBases] = {};
std::mutex             s_widgetBasesMutex;
std::vector<uintptr_t> s_widgetBases;   // UMG's classes, looked up once per process (native classes never unload)
}

FunctionCaptureSetup PrepareFunctionCapture() {
    FunctionCaptureSetup s;
    // The same choice ReadFuncFlagsAndParams makes, minus its sweep: a decided offset, else the version's primary.
    // FunctionFlagsOffset() runs the one-time vote here, on the pipe thread.
    const int decided = FunctionFlagsOffset();
    const int primary = decided > 0 ? decided
        : DynOff::FunctionFlagsPrimaryFor(g_cachedUEVersion, DynOff::bCasePreservingName, DynOff::USTRUCT_PROPSSIZE,
                                          DynOff::bOffsetsValidated.load(std::memory_order_acquire),
                                          DynOff::bUseFProperty, DynOff::bPropsSizeLicensee);
    if (primary > 0) {
        s.flagsOffset = primary;
        s.tailOffset  = DynOff::FunctionTailReadBase(g_cachedUEVersion, primary,
                                                     decided > 0 ? DynOff::UFUNCTION_TAIL_EXTRA : 0,
                                                     DynOff::UFUNCTION_TAIL_MEASURED.load(std::memory_order_relaxed));
    }
    // pe_profile_get's is_widget tests the class chain for these two names; the capture tests for these classes.
    std::lock_guard<std::mutex> lk(s_widgetBasesMutex);
    if (s_widgetBases.empty()) {
        for (const char* path : { "/Script/UMG.UserWidget", "/Script/UMG.Widget" }) {
            if (const uintptr_t c = Aura::FindClassByPath(path)) s_widgetBases.push_back(c);
        }
    }
    s.widgetBases = s_widgetBases;
    return s;
}

void SetFunctionCapture(const FunctionCaptureSetup& setup) {
    s_capFlagsOff.store(setup.flagsOffset, std::memory_order_relaxed);
    s_capTailOff.store(setup.tailOffset, std::memory_order_relaxed);
    for (size_t i = 0; i < kMaxWidgetBases; ++i)
        s_capWidget[i].store(i < setup.widgetBases.size() ? setup.widgetBases[i] : 0, std::memory_order_relaxed);
}

bool CaptureFunctionIdentity(uintptr_t func, Linie::FuncIdentity& out) {
    if (!func) return false;
    if (!ReadNameInts(func + Grimoire::OFF_UOBJECT_NAME, out.nameIndex, out.nameNumber)) return false;

    uintptr_t cls = 0;
    if (Macht::ReadSafe(func + DynOff::UOBJECT_OUTER, cls) && cls) {   // a UFunction's Outer is its UClass
        out.outer = cls;
        ReadNameInts(cls + Grimoire::OFF_UOBJECT_NAME, out.classIndex, out.classNumber);
        uintptr_t bases[kMaxWidgetBases];
        size_t nb = 0;
        for (size_t i = 0; i < kMaxWidgetBases; ++i)
            if (const uintptr_t b = s_capWidget[i].load(std::memory_order_relaxed)) bases[nb++] = b;
        // The class itself, then up its super chain -- bounded like ClassDerivesFromAny, and ended by a chain that
        // points at itself.
        uintptr_t c = cls;
        for (int guard = 0; nb && c && guard < 64; ++guard) {
            for (size_t i = 0; i < nb; ++i) if (c == bases[i]) out.isWidget = true;
            if (out.isWidget) break;
            uintptr_t super = 0;
            if (!Macht::ReadSafe(c + static_cast<uintptr_t>(DynOff::USTRUCT_SUPER), super) || !super || super == c)
                break;
            c = super;
        }
    }

    const int fo = s_capFlagsOff.load(std::memory_order_relaxed);
    if (fo > 0) {
        const int tail = s_capTailOff.load(std::memory_order_relaxed);
        Macht::ReadSafe<uint32_t>(func + fo, out.functionFlags);
        Macht::ReadSafe<uint8_t>(func + tail + 0x04, out.numParms);
        Macht::ReadSafe<uint16_t>(func + tail + 0x06, out.parmsSize);
        Macht::ReadSafe<uint16_t>(func + tail + 0x08, out.returnValueOffset);   // [LIVEFUNCS-STEP2] the after copy's
    }
    return true;
}

bool ReadFunctionKey(uintptr_t func, int32_t& nameIndex, int32_t& nameNumber, uint64_t& outer) {
    if (!func) return false;
    if (!ReadNameInts(func + Grimoire::OFF_UOBJECT_NAME, nameIndex, nameNumber)) return false;
    uintptr_t cls = 0;
    outer = Macht::ReadSafe(func + DynOff::UOBJECT_OUTER, cls) ? cls : 0;
    return true;
}

// [LIVEFUNCS-STEP2] The struct a StructProperty parameter holds, or the class an object-family one points at, read in
// this engine's property model: an FField's at FSTRUCTPROP_STRUCT; a UProperty's at the measured subclass start
// (UPropertySubclassStart), as WalkFunctions reads it -- FSTRUCTPROP_STRUCT is an FField offset, and on a UProperty
// engine it can land on another field. The slot is taken only when it holds that kind of object.
static uintptr_t ParamSlotObject(uintptr_t prop, const std::string& typeName) {
    const bool isStruct = typeName == "StructProperty";
    const bool isObject = IsObjectFamilyProperty(typeName);
    if (!isStruct && !isObject) return 0;
    const int slot = DynOff::bUseFProperty ? DynOff::FSTRUCTPROP_STRUCT : DynOff::UPropertySubclassStart(g_cachedUEVersion);
    uintptr_t ptr = 0;
    if (!Macht::ReadSafe(prop + slot, ptr) || !ptr) return 0;
    if (isStruct ? !IsScriptStructObject(ptr) : !IsClassObject(ptr)) return 0;
    return ptr;
}

static void ReadParamSlotNames(uintptr_t prop, ParamField& p) {
    const uintptr_t ptr = ParamSlotObject(prop, p.typeName);
    if (!ptr) return;
    if (p.typeName == "InterfaceProperty") p.interfaceClass = ptr;   // [VND584-04]
    std::string name = GetName(ptr);
    if (!Utf8Helpers::IsPlausibleNameStart(name)) return;
    (p.typeName == "StructProperty" ? p.structType : p.objClass) = std::move(name);
}

// The UEnum of an EnumProperty or a ByteProperty, in this engine's property model: FField mode at FBYTEPROP_ENUM /
// FENUMPROP_ENUM (ReadPropertyEnum); UProperty mode at the measured subclass start, an EnumProperty's one pointer later
// (its UnderlyingProp comes first) -- the FField slots name another field there.
static uintptr_t ParamEnumObject(uintptr_t prop, const std::string& typeName) {
    if (DynOff::bUseFProperty) return ReadPropertyEnum(prop, typeName);
    const int start = DynOff::UPropertySubclassStart(g_cachedUEVersion);
    const int slot = typeName == "ByteProperty" ? start : typeName == "EnumProperty" ? start + 8 : -1;
    uintptr_t e = 0;
    if (slot < 0 || !prop || !Macht::ReadSafe(prop + slot, e) || !IsUEnumObject(e)) return 0;
    return e;
}

static std::vector<ParamField> CaptureStructMembers(uintptr_t structAddr, int depth, int& leaves);

static ParamField ParamFieldOf(const FieldInfo& f) {
    ParamField p;
    p.name       = f.Name;
    p.typeName   = f.TypeName;
    p.offset     = f.Offset;
    p.size       = f.Size;
    p.arrayDim   = f.ArrayDim;
    p.flags      = f.PropertyFlags;
    p.kind       = ParamKindOf(f.PropertyFlags);
    p.boolMask   = f.boolFieldMask;
    p.boolNative = f.boolNative;
    return p;
}

// What a parameter's decode needs beyond its own entry, read now -- the function is alive -- and kept by value. No
// cache is consulted: s_enumCache is keyed by address and never erased, and under widget reload churn a freed struct's
// or enum's address can hold another (the second design critic); WalkClassEx's memo now re-walks a class whose witness
// changed ([WALKCLASS-MEMO-REUSE]), but a capture is taken at the call and stays independent of it.
static void EnrichParam(uintptr_t prop, ParamField& p, int depth, int& leaves) {
    ReadParamSlotNames(prop, p);
    if (p.typeName == "StructProperty") {
        if (depth < kParamStructDepth)
            if (const uintptr_t s = ParamSlotObject(prop, p.typeName)) p.sub = CaptureStructMembers(s, depth + 1, leaves);
    } else if (p.typeName == "EnumProperty" || p.typeName == "ByteProperty") {
        if (const uintptr_t e = ParamEnumObject(prop, p.typeName)) {
            p.enumName = GetName(e);
            p.enumUnsigned = IsUnsignedEnum(prop, p.typeName);
            if (DynOff::bUEnumNamesDetected.load(std::memory_order_acquire) &&
                !DynOff::bUEnumNamesFailed.load(std::memory_order_acquire))
                ParseEnumTable(e, p.enumEntries);
        }
    } else if (p.typeName == "OptionalProperty") {
        const OptionalLayoutInfo ol = ResolveOptionalLayout(prop, p.size, "");
        p.optLayout    = static_cast<uint8_t>(ol.layout);
        p.optInnerType = ol.innerType;
        p.optInnerSize = ol.innerSize;
    }
}

// A struct's members by value: its supers' first (a struct inherits its parent struct's members), each enriched in
// turn; at most kParamLeaves for the whole function.
static std::vector<ParamField> CaptureStructMembers(uintptr_t structAddr, int depth, int& leaves) {
    std::vector<uintptr_t> chain;
    for (uintptr_t cur = structAddr; cur && chain.size() < 8 && IsScriptStructObject(cur);) {
        chain.push_back(cur);
        uintptr_t super = 0;
        if (!Macht::ReadSafe(cur + DynOff::USTRUCT_SUPER, super) || super == cur) break;
        cur = super;
    }
    std::vector<ParamField> out;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        std::vector<FieldInfo> fields;
        uintptr_t first = 0;
        if (DynOff::bUseFProperty) {
            if (Macht::ReadSafe(*it + DynOff::USTRUCT_CHILDPROPS, first) && first) WalkFFieldChain(first, fields);
        } else {
            if (Macht::ReadSafe(*it + DynOff::USTRUCT_CHILDREN, first) && first) WalkUPropertyChain(first, fields);
        }
        for (const FieldInfo& f : fields) {
            if (leaves >= kParamLeaves) return out;
            ++leaves;
            ParamField m = ParamFieldOf(f);
            EnrichParam(f.Address, m, depth, leaves);
            out.push_back(std::move(m));
        }
    }
    return out;
}

// A struct whose members were not captured: kParamStructDepth reached, or its UScriptStruct unreadable.
static bool HasUnexpandedStruct(const std::vector<ParamField>& fields) {
    for (const ParamField& f : fields) {
        if (f.typeName == "StructProperty" && f.size > 0 && f.sub.empty()) return true;
        if (HasUnexpandedStruct(f.sub)) return true;
    }
    return false;
}

// [VND9-03] ReadStringResults for one UFunction: its own parameter chain, read here because ResolveFunctionInfo reads
// only the function's tail (flags and sizes), never its parameters.
std::vector<StringResult> ReadStringResultsFor(uintptr_t func, const uint8_t* buf, size_t size,
                                               const std::vector<int32_t>& ownOffsets) {
    std::vector<FieldInfo> fields;
    uintptr_t first = 0;
    if (DynOff::bUseFProperty) {
        if (Macht::ReadSafe(func + DynOff::USTRUCT_CHILDPROPS, first) && first) WalkFFieldChain(first, fields);
    } else {
        if (Macht::ReadSafe(func + DynOff::USTRUCT_CHILDREN, first) && first) WalkUPropertyChain(first, fields);
    }
    constexpr uint64_t kCpfParm = 0x80, kCpfOut = 0x100, kCpfReturn = 0x400;
    std::vector<FunctionParam> params;
    for (const FieldInfo& f : fields) {
        if (!(f.PropertyFlags & kCpfParm)) continue;   // a Blueprint function's locals follow its parameters
        FunctionParam p;
        p.name     = f.Name;
        p.typeName = f.TypeName;
        p.size     = f.Size;
        p.offset   = f.Offset;
        p.isParm   = true;
        p.isOut    = (f.PropertyFlags & kCpfOut) != 0;
        p.isReturn = (f.PropertyFlags & kCpfReturn) != 0;
        params.push_back(std::move(p));
    }
    return ReadStringResults(params, buf, size, ownOffsets);
}

bool CaptureParamLayout(uintptr_t func, ParamLayout& out, std::string& why) {
    out = ParamLayout{};
    why.clear();
    FunctionInfo fi;
    if (!ResolveFunctionInfo(func, fi)) { why = "not a UFunction"; return false; }
    out.func          = func;
    out.funcName      = fi.name;
    out.functionFlags = fi.functionFlags;
    out.parmsSize     = fi.parmsSize;
    out.numParms      = fi.numParms;
    uintptr_t outer = 0;
    if (Macht::ReadSafe(func + DynOff::UOBJECT_OUTER, outer) && outer) out.className = GetName(outer);

    // Its own chain only: WalkClass would prepend the SuperStruct's -- an override's parent function -- and keeps an
    // address-keyed memo a layout read by value must not lean on.
    std::vector<FieldInfo> fields;
    uintptr_t first = 0;
    if (DynOff::bUseFProperty) {
        if (Macht::ReadSafe(func + DynOff::USTRUCT_CHILDPROPS, first) && first) WalkFFieldChain(first, fields);
    } else {
        if (Macht::ReadSafe(func + DynOff::USTRUCT_CHILDREN, first) && first) WalkUPropertyChain(first, fields);
    }
    constexpr uint64_t kCpfParm = 0x80;
    int leaves = 0;
    for (const FieldInfo& f : fields) {
        if (!(f.PropertyFlags & kCpfParm)) continue;   // a Blueprint function's locals follow its parameters
        if (f.Offset < 0 || f.Offset > 0x10000 || f.Size <= 0 || f.Size > 0x10000) {
            why = "implausible parameter '" + f.Name + "'";
            out.params.clear();
            return false;
        }
        ParamField p = ParamFieldOf(f);
        EnrichParam(f.Address, p, 0, leaves);
        const uint64_t end = static_cast<uint64_t>(p.offset) + static_cast<uint64_t>(p.size) * p.arrayDim;
        if (end > out.layoutEnd) out.layoutEnd = static_cast<uint32_t>(end);
        out.params.push_back(std::move(p));
    }
    if (out.params.empty()) { why = "no parameters"; return false; }
    out.truncated = leaves >= kParamLeaves || HasUnexpandedStruct(out.params);
    return true;
}

static bool ReadLiveKey(uintptr_t func, Linie::NameKey& key, uint64_t& outer) {
    if (!ReadNameKey(func, key)) return false;
    uintptr_t o = 0;
    outer = Macht::ReadSafe(func + DynOff::UOBJECT_OUTER, o) ? o : 0;
    return true;
}
static uint64_t SteadyNowMs() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

ArmCaptureOps DefaultArmCaptureOps() {
    ArmCaptureOps ops;
    ops.classify    = &ClassifyFunction;
    ops.readKey     = &ReadLiveKey;
    ops.capture     = &CaptureParamLayout;
    ops.nowMs       = &SteadyNowMs;
    ops.tailDecided = DynOff::UFUNCTION_FLAGS != 0;
    return ops;
}

size_t RunArmCapturePass(Linie::ArmState& st, size_t maxArms, const ArmCaptureOps& ops, ArmLayoutMemo& memo) {
    using LS = Linie::ArmLayoutState;
    const std::vector<Linie::PendingArm> arms = Linie::TakePendingArms(st, maxArms);
    for (const Linie::PendingArm& pa : arms) {
        if (!Linie::ArmIsPending(st, pa.index)) continue;   // sealed: Stop has passed
        const Linie::FuncIdentity& id = pa.rec.ident;
        const Linie::NameKey armKey{ id.nameIndex, id.nameNumber, id.classIndex, id.classNumber };
        const uint64_t waited = ops.nowMs() > pa.rec.armMs ? ops.nowMs() - pa.rec.armMs : 0;
        // The same five numbers -- the address, its Outer and the names -- are the same function: its layout, read
        // once, holds for every arm of it, even after it unloaded again.
        const ArmLayoutMemo::Key key{ pa.rec.addr, id.outer, armKey };
        if (const auto it = memo.layouts.find(key); it != memo.layouts.end()) {
            Linie::PublishArmLayout(st, pa.index, LS::Read, it->second, {}, waited);
            continue;
        }
        // Still the function that was armed: in its slot, under its names and its class.
        auto stillItself = [&] {
            Linie::NameKey live{};
            uint64_t outer = 0;
            return ops.readKey(pa.rec.addr, live, outer) && live == armKey && outer == id.outer;
        };
        const FuncState state = ops.classify(pa.rec.addr, id);
        if (state == FuncState::Unloaded || state == FuncState::Unnamed) {
            Linie::PublishArmLayout(st, pa.index, LS::UnloadedBeforeRead, nullptr, {}, waited);
            continue;
        }
        if (state == FuncState::Recycled || !stillItself()) {
            Linie::PublishArmLayout(st, pa.index, LS::ReplacedBeforeRead, nullptr, {}, waited);
            continue;
        }
        auto layout = std::make_shared<ParamLayout>();
        std::string why;
        ++memo.captures;
        if (!ops.capture(pa.rec.addr, *layout, why)) {
            Linie::PublishArmLayout(st, pa.index, LS::Failed, nullptr, why, waited);
            continue;
        }
        if (!stillItself()) {   // another function took the address while it was read: the read is not its
            Linie::PublishArmLayout(st, pa.index, LS::ReplacedBeforeRead, nullptr, {}, waited);
            continue;
        }
        // The vote's own rule, against the arm's own NumParms / ParmsSize, when the flags offset says where they are.
        // A mismatch is published as Doubtful: its calls still decode, marked.
        const bool doubtful = ops.tailDecided && id.numParms != 0 && id.parmsSize != 0 &&
            !DynOff::FunctionTailMatches(layout->numParms ? layout->numParms : id.numParms, id.parmsSize,
                                           static_cast<int>(layout->params.size()), static_cast<int>(layout->layoutEnd));
        std::shared_ptr<const ParamLayout> published = std::move(layout);
        memo.layouts.emplace(key, published);
        Linie::PublishArmLayout(st, pa.index, doubtful ? LS::Doubtful : LS::Read, published, {}, waited);
    }
    return arms.size();
}

// [VND584-01] ClassifyObjectParam (Ubel.h) says why. Each element of a static array is a slot of its own, and so is
// each member of a struct the caller passes in: the dialog writes a struct's sub-fields through the same 8-byte arm.
// A member carries no CPF_Parm, so its direction is its parameter's; its offset is its struct's own.
static bool PrepareObjectSlots(const std::vector<ParamField>& fields, int64_t base, const ParamKind* outerKind,
                               const std::string& prefix, uint8_t* params, size_t size, const ObjectParamOps& ops,
                               int& converted, std::string& why) {
    for (const ParamField& p : fields) {
        const ParamKind kind = outerKind ? *outerKind : p.kind;
        const int32_t dim = p.arrayDim > 0 ? p.arrayDim : 1;
        for (int32_t e = 0; e < dim; ++e) {
            const int64_t off = base + static_cast<int64_t>(p.offset) + static_cast<int64_t>(e) * p.size;
            if (p.offset < 0 || p.size <= 0 || off < 0 || off + p.size > static_cast<int64_t>(size)) break;
            if (p.typeName == "StructProperty") {
                if (!PrepareObjectSlots(p.sub, off, &kind, prefix + p.name + ".", params, size, ops, converted, why))
                    return false;
                continue;
            }
            // [VND584-04] An FScriptInterface { UObject* ObjectPointer; void* InterfacePointer }: the invoke paths write
            // the picked object into the first half only, so a native callee testing or calling through the interface
            // saw null. The second half is the engine's GetInterfaceAddress for it -- unless the caller filled it.
            if (p.typeName == "InterfaceProperty") {
                if (kind == ParamKind::Return || p.size < 16 || !ops.interfaceAddress || !p.interfaceClass) break;
                uint8_t* slot = params + off;
                uint64_t object = 0, half = 0;
                memcpy(&object, slot, 8);
                memcpy(&half, slot + 8, 8);
                if (object == 0 || half != 0 || !ops.isLiveObject(static_cast<uintptr_t>(object))) continue;
                uintptr_t addr = 0;
                std::string err;
                const int answer = ops.interfaceAddress(static_cast<uintptr_t>(object), p.interfaceClass, ops.ctx,
                                                        addr, err);
                if (answer < 0) continue;   // not measured here: sent unchanged
                if (answer == 0) {
                    char a[32];
                    snprintf(a, sizeof(a), "0x%llX", static_cast<unsigned long long>(object));
                    why = "'" + prefix + p.name + "' (InterfaceProperty): the object at " + a +
                          " does not implement the parameter's interface (" + err + ") -- not sent";
                    return false;
                }
                memcpy(slot + 8, &addr, 8);
                ++converted;
                continue;
            }
            if (p.size < 8 || !IsObjectPointerSlot(p.typeName, kind)) break;
            uint8_t* slot = params + off;
            uint64_t lead = 0;
            memcpy(&lead, slot, sizeof(lead));
            const ObjectParamAction act = ClassifyObjectParam(
                p.typeName, p.size, kind, lead, lead != 0 && ops.isLiveObject(static_cast<uintptr_t>(lead)));
            if (act == ObjectParamAction::Leave) continue;

            char addr[32];
            snprintf(addr, sizeof(addr), "0x%llX", static_cast<unsigned long long>(lead));
            const std::string what = "'" + prefix + p.name + "' (" + p.typeName + ")";
            if (act == ObjectParamAction::Refuse) {
                why = what + (p.typeName == "LazyObjectProperty"
                    ? " holds the object at " + std::string(addr) + ", but a lazy pointer is found by a GUID this "
                      "cannot make -- pass 0 (null)"
                    : " is " + std::to_string(p.size) + " bytes, a remote-handle weak pointer this does not model -- "
                      "pass 0 (null)");
                return false;
            }
            std::vector<uint8_t> made;
            std::string err;
            if (!ops.makeSoftReference || !ops.makeSoftReference(static_cast<uintptr_t>(lead), ops.ctx, made, err)) {
                why = what + ": the engine could not make a reference to " + addr + " (" + err + ") -- not sent";
                return false;
            }
            int32_t idx = -1, serial = 0;
            if (made.size() >= 8) {
                memcpy(&idx, made.data(), 4);
                memcpy(&serial, made.data() + 4, 4);
            }
            // The engine's own resolve of the pair it made must give the object back; anything else means the bytes
            // were read from the wrong place, and sending them would pass some other object or a null.
            if (made.size() < 8 || !ops.resolveWeak || ops.resolveWeak(idx, serial) != static_cast<uintptr_t>(lead)) {
                why = what + ": the engine's weak pointer for " + addr + " does not lead back to it -- not sent";
                return false;
            }
            if (act == ObjectParamAction::ConvertWeak) {
                memcpy(slot, made.data(), 8);
            } else {
                if (made.size() != static_cast<size_t>(p.size)) {
                    why = what + ": the engine's soft pointer is " + std::to_string(made.size()) + " bytes, the "
                          "parameter " + std::to_string(p.size) + " -- not sent";
                    return false;
                }
                memcpy(slot, made.data(), made.size());
            }
            ++converted;
        }
    }
    return true;
}

// [VND584-04] FImplementedInterface is 16 bytes: { UClass* Class; int32 PointerOffset; bool bImplementedByK2; }.
static constexpr int kImplementedInterfaceStride = 0x10;
static constexpr int32_t kMaxClassInterfaces = 64;

static bool ReadImplementedInterface(uintptr_t entry, ImplementedInterface& out) {
    uintptr_t cls = 0;
    int32_t off = 0;
    uint8_t k2 = 0;
    if (!Macht::ReadSafe(entry, cls) || !Macht::ReadSafe(entry + 8, off) || !Macht::ReadSafe(entry + 12, k2)) return false;
    // A class pointer, a PointerOffset inside an object, a bool: anything else is not this array.
    if (!cls || !Grimoire::IsUserspacePointer(cls) || off < 0 || off > 0x10000 || k2 > 1) return false;
    out = { cls, off, k2 != 0 };
    return true;
}

int FindClassInterfacesOffset(uintptr_t cls, uintptr_t knownIface, int from, int to) {
    if (!cls || !knownIface) return -1;
    for (int off = (from + 7) & ~7; off <= to; off += 8) {
        uintptr_t data = 0;
        int32_t num = 0, max = 0;
        if (!Macht::ReadSafe(cls + off, data) || !Macht::ReadSafe(cls + off + 8, num)
            || !Macht::ReadSafe(cls + off + 12, max))
            continue;
        if (!data || !Grimoire::IsUserspacePointer(data) || num < 1 || num > kMaxClassInterfaces || max < num
            || max > kMaxClassInterfaces)
            continue;
        bool sane = true, found = false;
        for (int32_t i = 0; i < num && sane; ++i) {
            ImplementedInterface ii;
            sane = ReadImplementedInterface(data + static_cast<uintptr_t>(i) * kImplementedInterfaceStride, ii);
            found = found || (sane && ii.cls == knownIface);
        }
        if (sane && found) return off;
    }
    return -1;
}

// Once per process, like ProbeSoftPathShape. ActorComponent implements Interface_AssetUserData on every version we
// support; until both classes are loaded nothing is latched, so a probe that ran too early runs again.
static void ProbeClassInterfaces() {
    static std::mutex s_mutex;
    std::lock_guard<std::mutex> lk(s_mutex);
    if (DynOff::UCLASS_INTERFACES.load(std::memory_order_acquire) != 0) return;
    const uintptr_t comp  = Aura::FindClassByPath("/Script/Engine.ActorComponent");
    const uintptr_t iface = Aura::FindClassByPath("/Script/Engine.Interface_AssetUserData");
    if (!comp || !iface) return;
    const int off = FindClassInterfacesOffset(comp, iface, DynOff::USTRUCT_PROPSSIZE, 0x400);
    if (off > 0) LOG_INFO("DetectClassInterfaces: UClass::Interfaces at +0x%X (measured on ActorComponent)", off);
    else         LOG_WARN("DetectClassInterfaces: UClass::Interfaces not found on ActorComponent -- interfaces are not read");
    DynOff::UCLASS_INTERFACES.store(off > 0 ? off : -1, std::memory_order_release);
}

bool ClassInterfacesMeasured() {
    if (DynOff::UCLASS_INTERFACES.load(std::memory_order_acquire) == 0) ProbeClassInterfaces();
    return DynOff::UCLASS_INTERFACES.load(std::memory_order_acquire) > 0;
}

std::vector<ImplementedInterface> ClassInterfaces(uintptr_t cls) {
    std::vector<ImplementedInterface> out;
    if (!cls || !ClassInterfacesMeasured()) return out;
    const int off = DynOff::UCLASS_INTERFACES.load(std::memory_order_acquire);
    uintptr_t data = 0;
    int32_t num = 0;
    if (!Macht::ReadSafe(cls + off, data) || !Macht::ReadSafe(cls + off + 8, num) || !data || num <= 0
        || num > kMaxClassInterfaces)
        return out;
    for (int32_t i = 0; i < num; ++i) {
        ImplementedInterface ii;
        if (ReadImplementedInterface(data + static_cast<uintptr_t>(i) * kImplementedInterfaceStride, ii))
            out.push_back(ii);
    }
    return out;
}

std::vector<FunctionInfo> WalkInterfaceFunctions(uintptr_t cls) {
    // A struct view hands its UScriptStruct here: it has no Interfaces array to read.
    if (!cls || !IsClassMetaName(GetName(GetClass(cls))) || !ClassInterfacesMeasured()) return {};
    auto readSuper = [](uintptr_t c, uintptr_t& s) { return Macht::ReadSafe(c + DynOff::USTRUCT_SUPER, s); };
    // UInterface -- CoreUObject's "Interface" class -- is where every interface's chain meets UObject's own functions.
    auto isInterfaceBase = [](uintptr_t c) { return GetName(c) == "Interface"; };
    return InterfaceFunctionsOf(cls, [](uintptr_t c) { return WalkFunctions(c); }, readSuper,
                                [](uintptr_t c) { return ClassInterfaces(c); }, isInterfaceBase);
}

bool IsNativeClass(uintptr_t cls) {
    const uintptr_t pkg = cls ? GetOuter(cls) : 0;
    return pkg && GetName(pkg).rfind("/Script/", 0) == 0;
}

bool PrepareObjectParams(const ParamLayout& layout, uint8_t* params, size_t size, const ObjectParamOps& ops,
                         int& converted, std::string& why) {
    converted = 0;
    why.clear();
    if (!params || !ops.isLiveObject) return true;
    return PrepareObjectSlots(layout.params, 0, nullptr, "", params, size, ops, converted, why);
}

// [LIVEFUNCS-STEP2] The decoder. Pure: the copy's bytes, the arm's layout, and what the ctx answers; nothing here reads
// the game, so it runs after Stop, on the pipe thread, from a layout read while the function was alive.
static std::string SnapHex(const uint8_t* p, size_t n) {
    static const char kHex[] = "0123456789ABCDEF";
    std::string s;
    const size_t shown = n < 32 ? n : 32;
    for (size_t i = 0; i < shown; ++i) {
        if (i) s += ' ';
        s += kHex[p[i] >> 4];
        s += kHex[p[i] & 15];
    }
    if (shown < n) s += " ...";
    return s;
}

static SnapValue DecodeSnapField(const ParamField& f, const uint8_t* p, uint32_t avail, const SnapDecodeCtx& ctx);

static SnapValue DecodeSnapElement(const ParamField& f, const uint8_t* p, uint32_t avail, const SnapDecodeCtx& ctx) {
    SnapValue v;
    if (f.size <= 0 || avail < static_cast<uint32_t>(f.size)) { v.mark = SnapMark::Missing; return v; }
    const std::string& t = f.typeName;
    if (t == "BoolProperty") {
        if (f.boolMask) v.text = (p[0] & f.boolMask) ? "true" : "false";
        else if (f.boolNative) v.text = p[0] ? "true" : "false";
        else v.text = std::string(p[0] ? "true" : "false") + " (layout unresolved)";
        return v;
    }
    if ((t == "EnumProperty" || t == "ByteProperty") && !f.enumName.empty()) {
        std::string name;
        const int64_t raw = ReadEnumNamed(p, f.size, [&](int64_t want) {
            for (const auto& [value, text] : f.enumEntries) if (value == want) return text;
            return std::string();
        }, name, f.enumUnsigned);
        v.text = std::to_string(raw);
        v.text = name.empty() ? v.text + " (not in " + f.enumName + ")" : name + " (" + v.text + ")";
        return v;
    }
    if (t == "NameProperty") {
        int32_t idx = 0, num = 0;
        memcpy(&idx, p, 4);
        if (f.size >= DynOff::FNAME_NUMBER + 4) memcpy(&num, p + DynOff::FNAME_NUMBER, 4);
        v.text = ctx.fname ? ctx.fname(ShownIndexIn(p, f.size, idx), num) : std::to_string(idx) + "_" + std::to_string(num);
        return v;
    }
    if (t == "StructProperty" && !f.sub.empty()) {
        std::string text = "{";
        for (const ParamField& m : f.sub) {
            SnapValue mv = (m.offset >= 0 && static_cast<uint32_t>(m.offset) < avail)
                ? DecodeSnapField(m, p + m.offset, avail - static_cast<uint32_t>(m.offset), ctx)
                : SnapValue{ "", SnapMark::Missing, {} };
            if (text.size() > 1) text += ", ";
            text += m.name + "=" + (mv.text.empty() ? "?" : mv.text);
            v.sub.push_back(std::move(mv));
        }
        v.text = text + "}";
        return v;
    }
    // The pointer family names what is at the address NOW: the object at the call may have gone since (Now / Gone).
    auto objectAt = [&](uintptr_t ptr, SnapValue& out) {
        if (!ptr) { out.text = "null"; out.mark = SnapMark::Exact; return; }
        std::string name, cls;
        if (ctx.object && ctx.object(ptr, name, cls)) { out.text = name + " (" + cls + ")"; out.mark = SnapMark::Now; return; }
        char buf[40];
        snprintf(buf, sizeof buf, "0x%llX", static_cast<unsigned long long>(ptr));
        out.text = std::string(buf) + " (no longer a live object)";
        out.mark = SnapMark::Gone;
    };
    auto load32 = [&](int off) { int32_t x = 0; if (off >= 0 && off + 4 <= f.size) memcpy(&x, p + off, 4); return x; };
    auto load64 = [&](int off) { uint64_t x = 0; if (off >= 0 && off + 8 <= f.size) memcpy(&x, p + off, 8); return x; };
    auto fnameAt = [&](int off, int fsz) {
        const int32_t idx = load32(off);
        const int32_t num = fsz >= DynOff::FNAME_NUMBER + 4 ? load32(off + DynOff::FNAME_NUMBER) : 0;
        return ctx.fname ? ctx.fname(off >= 0 && off + fsz <= f.size ? ShownIndexIn(p + off, fsz, idx) : idx, num) : std::to_string(idx);
    };
    auto header = [&](int64_t num, uint64_t data) {
        char buf[64];
        snprintf(buf, sizeof buf, "Num=%lld (Data 0x%llX)", static_cast<long long>(num), static_cast<unsigned long long>(data));
        v.text = buf;
        v.mark = SnapMark::Header;
    };
    const int fsz = ctx.fnameSize > 0 ? ctx.fnameSize : DynOff::SizeofFName();
    if (t == "ObjectProperty" || t == "ClassProperty" || t == "InterfaceProperty") {   // an interface: its object half
        objectAt(static_cast<uintptr_t>(load64(0)), v);
        return v;
    }
    if (t == "WeakObjectProperty") {
        const int32_t idx = load32(0), serial = load32(4);
        const uintptr_t target = ctx.weak ? ctx.weak(idx, serial) : 0;
        if (target) { objectAt(target, v); return v; }
        v.text = UnresolvedWeakLabel(idx, serial);
        v.mark = v.text == "null" ? SnapMark::Exact : SnapMark::Gone;
        return v;
    }
    if (t == "SoftObjectProperty" || t == "SoftClassProperty") {   // the path: FNames, stable for the process
        const int off = ctx.softPathOffset >= 0 ? ctx.softPathOffset : SoftPathOffset(f.size);
        const bool top = ctx.softTopLevel >= 0 ? ctx.softTopLevel == 1 : SoftPathIsTopLevel();
        const std::string pkg = fnameAt(off, fsz);
        const std::string asset = top ? fnameAt(off + fsz, fsz) : std::string();
        v.text = (pkg.empty() || pkg == "None") ? "null" : (asset.empty() || asset == "None") ? pkg : pkg + "." + asset;
        // The sub-path (an actor in a level: ":PersistentLevel.<actor>") is a string after the FNames -- an FString
        // through 5.5, an FUtf8String from 5.6, the same 16-byte header -- whose text is on the heap, not in the
        // copy. Said, never dropped: without it an actor's pointer reads as its level's. Num counts code units
        // (UTF-8 bytes on 5.6+), the same as characters for the ASCII paths a level gives its actors.
        const int subOff = (off + (top ? 2 : 1) * fsz + 7) & ~7;
        const int32_t subNum = subOff + 16 <= f.size ? load32(subOff + 8) : 0;
        if (subNum > 1 && v.text != "null") {
            v.text += ":<sub-path, " + std::to_string(subNum - 1) + " chars, not copied>";
            v.mark = SnapMark::Header;
        }
        return v;
    }
    if (IsAssetPtrProperty(t)) {   // [UE4-ASSETPTR-PROPS] the path is one FString: its text is on the heap, not in the copy
        const int32_t num = load32(ASSETPTR_PATH + 8);
        if (num <= 1 || load64(ASSETPTR_PATH) == 0) { v.text = "null"; return v; }
        v.text = "<asset path, " + std::to_string(num - 1) + " chars, not copied>";
        v.mark = SnapMark::Header;
        return v;
    }
    if (t == "LazyObjectProperty") {
        const int off = ctx.lazyGuidOffset >= 0 ? ctx.lazyGuidOffset : LazyGuidOffset(f.size);
        char buf[48];
        snprintf(buf, sizeof buf, "{%08X-%08X-%08X-%08X}", static_cast<uint32_t>(load32(off)), static_cast<uint32_t>(load32(off + 4)),
                 static_cast<uint32_t>(load32(off + 8)), static_cast<uint32_t>(load32(off + 12)));
        v.text = buf;
        return v;
    }
    if (t == "StrProperty" || t == "Utf8StrProperty" || t == "AnsiStrProperty" || t == "ArrayProperty") {
        header(load32(8), load64(0));   // a TArray header {Data, Num, Max}; the data was not copied
        return v;
    }
    if (t == "MulticastInlineDelegateProperty" || t == "MulticastDelegateProperty") {   // UE4 < 4.23 has no "Inline"
        // Its invocation list's TArray header, after any pad: the same detector as a DelegateProperty's sits in front
        // of the header (16 bytes, FName-independent) on a UE 5.3+ checked build. Read
        // at +0, Data is the detector and Num Data's low half. A size that is neither shape is not read, as the walk
        // refuses it.
        const int32_t pad = DynOff::DelegatePadFromElementSize(f.size, 16);
        if (pad < 0) {
            v.text = "(multicast \xE2\x80\x94 unexpected ElementSize " + std::to_string(f.size) + ", not read) " +
                     SnapHex(p, static_cast<size_t>(f.size));
            v.mark = SnapMark::Raw;
            return v;
        }
        header(load32(pad + 8), load64(pad));
        return v;
    }
    if (t == "SetProperty" || t == "MapProperty") {
        // Compact (5.7+ opt-in): {Elements, NumElements, MaxElements}. Sparse: a TSparseArray -- its TArray of slots,
        // the allocation bits (32 bytes), FirstFreeIndex and NumFreeIndices at +0x34 -- so the count is slots - free.
        header(DynOff::bCompactSets ? load32(8) : static_cast<int64_t>(load32(8)) - load32(0x34), load64(0));
        return v;
    }
    if (t == "TextProperty") {
        const uint64_t data = load64(0);
        char buf[48];
        snprintf(buf, sizeof buf, "TextData 0x%llX", static_cast<unsigned long long>(data));
        v.text = data ? buf : "(empty)";
        v.mark = SnapMark::Header;
        return v;
    }
    if (t == "DelegateProperty") {   // FScriptDelegate: a weak object, then the function's FName, both after any pad
        // A UE 5.3+ checked build's access detector sits in front of the WHOLE payload (DynOff::kDelegateDetectorPad):
        // read at +0, the pair is the detector's. A size that is neither shape is not read, as the walk refuses it.
        const int32_t pad = DynOff::DelegatePadFromElementSize(f.size, 8 + fsz);
        if (pad < 0) {
            v.text = "(delegate \xE2\x80\x94 unexpected ElementSize " + std::to_string(f.size) + ", not read) " +
                     SnapHex(p, static_cast<size_t>(f.size));
            v.mark = SnapMark::Raw;
            return v;
        }
        const int32_t idx = load32(pad), serial = load32(pad + 4);
        const std::string fn = fnameAt(pad + 8, fsz);
        const uintptr_t target = ctx.weak ? ctx.weak(idx, serial) : 0;
        std::string name, cls;
        const bool live = target && ctx.object && ctx.object(target, name, cls);
        v.text = DescribeDelegateBinding(live ? target : 0, name, idx, serial, fn, ctx.garbageTag);   // [R7-B-04]
        v.mark = live ? SnapMark::Now : (serial == 0 ? SnapMark::Exact : SnapMark::Gone);
        return v;
    }
    if (t == "MulticastSparseDelegateProperty") {
        v.text = "sparse (" + std::to_string(p[0]) + ")";
        return v;
    }
    if (t == "OptionalProperty") {
        int32_t flagOff = -1;
        OptionalUnsetSentinel sentinel = OptionalUnsetSentinel::None;
        if (V1cOptionalGate(static_cast<OptionalLayout>(f.optLayout), f.optInnerType, f.optInnerSize, flagOff, sentinel)) {
            bool unset = false;
            if (flagOff >= 0) unset = flagOff < f.size && p[flagOff] == 0;
            else if (sentinel == OptionalUnsetSentinel::FStringMaxNone) unset = load32(12) == -1;
            else if (sentinel == OptionalUnsetSentinel::FNameIndexNone) unset = static_cast<uint32_t>(load32(0)) == ~0u;
            else if (sentinel == OptionalUnsetSentinel::FTextNull) unset = load64(0) == 0;
            if (unset) { v.text = "unset"; return v; }
            ParamField inner;
            inner.typeName = f.optInnerType;
            inner.size = f.optInnerSize;
            return DecodeSnapElement(inner, p, avail, ctx);
        }
    }
    std::string s = PreviewScalarValue(t, p, f.size, f.boolMask);
    if (!s.empty()) { v.text = std::move(s); return v; }
    v.text = SnapHex(p, static_cast<size_t>(f.size));
    v.mark = SnapMark::Raw;
    return v;
}

static SnapValue DecodeSnapField(const ParamField& f, const uint8_t* p, uint32_t avail, const SnapDecodeCtx& ctx) {
    if (f.arrayDim <= 1) return DecodeSnapElement(f, p, avail, ctx);
    const uint64_t whole = static_cast<uint64_t>(f.size) * static_cast<uint64_t>(f.arrayDim);
    if (f.size <= 0 || whole > avail) return SnapValue{ "", SnapMark::Missing, {} };
    SnapValue v;
    v.text = "[";
    const int shown = f.arrayDim < 8 ? f.arrayDim : 8;
    for (int i = 0; i < shown; ++i) {
        SnapValue e = DecodeSnapElement(f, p + static_cast<size_t>(i) * f.size, avail - static_cast<uint32_t>(i * f.size), ctx);
        if (i) v.text += ", ";
        v.text += e.text;
        v.sub.push_back(std::move(e));
    }
    if (shown < f.arrayDim) v.text += ", ...";
    v.text += "]";
    return v;
}

SlotDecode DecodeSlot(const std::vector<Linie::ArmView>& arms, uint32_t arm, const uint8_t* bytes, uint32_t len,
                      bool after, const SnapDecodeCtx& ctx) {
    SlotDecode d;
    const Linie::ArmView* v = nullptr;
    if (arm < arms.size() && arms[arm].index == arm) {
        v = &arms[arm];   // CopyArms hands them over in log order
    } else {
        for (const auto& a : arms) if (a.index == arm) { v = &a; break; }
    }
    if (!v) {
        d.why = "no such arm";
        return d;
    }
    d.state = v->state;
    d.why   = v->why;
    // Only a Read or Doubtful arm is ever published with a layout (RunArmCapturePass), so the layout is the test.
    if (v->layout) {
        d.layout = static_cast<const ParamLayout*>(v->layout.get());   // RunArmCapturePass publishes ParamLayouts
        d.values = DecodeParamSnapshot(*d.layout, bytes, len, after, ctx);
    }
    return d;
}

std::vector<SnapValue> DecodeParamSnapshot(const ParamLayout& layout, const uint8_t* bytes, uint32_t len, bool after,
                                           const SnapDecodeCtx& ctx) {
    std::vector<SnapValue> out;
    out.reserve(layout.params.size());
    for (const ParamField& f : layout.params) {
        const bool carriedAfter = f.kind == ParamKind::Out || f.kind == ParamKind::InOut || f.kind == ParamKind::Return;
        if (after && !carriedAfter) { out.push_back({ "", SnapMark::Missing, {} }); continue; }
        if (!after && f.kind == ParamKind::Return) { out.push_back({ "\xE2\x80\x94", SnapMark::Missing, {} }); continue; }
        // It must start inside the copy; one that runs past its end is Missing one level down (an element, an array).
        if (!bytes || f.offset < 0 || static_cast<uint32_t>(f.offset) >= len) { out.push_back({ "", SnapMark::Missing, {} }); continue; }
        out.push_back(DecodeSnapField(f, bytes + f.offset, len - static_cast<uint32_t>(f.offset), ctx));
    }
    return out;
}

// [LIVEFUNCS-STEP2] The FName at an object's NamePrivate, wherever this header keeps its Number (DynOff::FNAME_NUMBER:
// +4 standard, +4 or +8 case-preserving). Loads only.
bool ReadObjectNameKey(uint64_t obj, int32_t& nameIndex, int32_t& nameNumber) {
    return obj && ReadNameInts(static_cast<uintptr_t>(obj) + Grimoire::OFF_UOBJECT_NAME, nameIndex, nameNumber);
}

bool ReadNameKey(uintptr_t func, Linie::NameKey& out) {
    out = Linie::NameKey{};
    if (!ReadObjectNameKey(func, out.fnIdx, out.fnNum)) return false;
    uintptr_t cls = 0;
    if (Macht::ReadSafe(func + DynOff::UOBJECT_OUTER, cls) && cls && !ReadObjectNameKey(cls, out.clsIdx, out.clsNum)) {
        out.clsIdx = out.clsNum = 0;
    }
    return true;
}

bool NameKeyMatches(const Linie::NameKey& key, const std::string& className, const std::string& funcName) {
    return Serie::GetString(key.fnIdx, key.fnNum) == funcName && Serie::GetString(key.clsIdx, key.clsNum) == className;
}

FuncState ClassifyFunctionState(bool slotLive, bool witnessRead, const NameWitness& now, const NameWitness& nowClass,
                                const Linie::FuncIdentity& ident) {
    if (slotLive && witnessRead) {
        if (!ident.captured) return FuncState::Live;
        if (now.comparisonIndex != ident.nameIndex || now.number != ident.nameNumber) return FuncState::Recycled;
        // The function's own name is not enough: every Blueprint class has its own Construct,
        // ReceiveBeginPlay..., all one FName. Compared only when both reads have a class -- index 0 is "None",
        // which no class is called.
        if (ident.classIndex != 0 && nowClass.comparisonIndex != 0
            && (nowClass.comparisonIndex != ident.classIndex || nowClass.number != ident.classNumber))
            return FuncState::Recycled;
        return FuncState::Live;
    }
    return ident.captured ? FuncState::Unloaded : FuncState::Unnamed;
}

FuncState ClassifyFunction(uintptr_t func, const Linie::FuncIdentity& ident) {
    // A live UObject sits in its own GUObjectArray slot; a freed one's InternalIndex reads garbage or names a slot
    // that holds something else now. The same test pe_trace_names applies to objects.
    const int32_t idx = func ? GetIndex(func) : -1;
    const bool slotLive = idx >= 0 && Aura::GetByIndex(idx) == func;
    NameWitness now{}, nowClass{};
    const bool read = slotLive && ReadNameInts(func + Grimoire::OFF_UOBJECT_NAME, now.comparisonIndex, now.number);
    if (read) {
        const uintptr_t cls = GetOuter(func);
        if (cls && !ReadNameInts(cls + Grimoire::OFF_UOBJECT_NAME, nowClass.comparisonIndex, nowClass.number)) nowClass = {};
    }
    return ClassifyFunctionState(slotLive, read, now, nowClass, ident);
}

FunctionDescription DescribeFunction(uintptr_t func, const Linie::FuncIdentity& ident) {
    FunctionDescription d;
    d.state = ClassifyFunction(func, ident);
    auto fromCapture = [&] {
        d.name          = Serie::GetString(ident.nameIndex, ident.nameNumber);
        d.className     = Serie::GetString(ident.classIndex, ident.classNumber);
        d.functionFlags = ident.functionFlags;
        d.numParms      = ident.numParms;
        d.parmsSize     = ident.parmsSize;
        d.widgetKnown   = true;
        d.isWidget      = ident.isWidget;
    };
    switch (d.state) {
    case FuncState::Live: {
        FunctionInfo fi{};
        if (ResolveFunctionInfo(func, fi)) {
            d.name          = fi.name;
            d.className     = GetName(GetOuter(func));
            d.functionFlags = fi.functionFlags;
            d.numParms      = fi.numParms;
            d.parmsSize     = fi.parmsSize;
        } else if (ident.captured) {
            fromCapture();   // in its slot under the name it was read with, but not literally a "Function"
        } else {
            d.state = FuncState::Unnamed;   // nothing to say what it is: the meta-class guard keeps it out, as before
        }
        break;
    }
    case FuncState::Unloaded:
    case FuncState::Recycled:
        fromCapture();
        break;
    case FuncState::Unnamed:
        break;
    }
    return d;
}

// --- WalkFunctions: enumerate UFunctions of a UClass ---

std::vector<FunctionInfo> WalkFunctions(uintptr_t uclassAddr) {
    std::vector<FunctionInfo> funcs;
    if (!uclassAddr) return funcs;

    constexpr uint64_t CPF_Parm       = 0x0080;
    constexpr uint64_t CPF_ReturnParm = 0x0400;
    constexpr uint64_t CPF_OutParm    = 0x0100;

    // Walk the UField::Children chain (UStruct::Children at 0x48)
    // This chain contains UFunctions (and possibly other UField types)
    uintptr_t child = 0;
    if (!Macht::ReadSafe(uclassAddr + DynOff::USTRUCT_CHILDREN, child) || !child)
        return funcs;

    int safetyLimit = 4096;
    std::unordered_set<uintptr_t> seenChildren;
    seenChildren.reserve(64);
    while (child != 0 && safetyLimit-- > 0) {
        if (!seenChildren.insert(child).second) {
            Sein::Warn("WALK:safe", "WalkFunctions: Children cycle at 0x%llx, aborting",
                (unsigned long long)child);
            break;
        }
        // Check if this child is a UFunction by reading its class name
        uintptr_t childClass = 0;
        if (Macht::ReadSafe(child + Grimoire::OFF_UOBJECT_CLASS, childClass) && childClass) {
            std::string clsName = ReadFName(childClass + Grimoire::OFF_UOBJECT_NAME);

            if (clsName == "Function") {
                FunctionInfo fi{};
                fi.name = GetName(child);
                fi.fullName = GetFullName(child);
                fi.address = child;

                // FunctionFlags + NumParms/ParmsSize/ReturnValueOffset — version-aware
                // probe shared with ResolveFunctionInfo (the Live PE profiler path).
                ReadFuncFlagsAndParams(child, fi);

                // Walk the UFunction's whole property chain: its parameters, then on a Blueprint function
                // its locals; isParm (CPF_Parm) tells them apart. UFunction inherits UStruct, so
                // ChildProperties is at USTRUCT_CHILDPROPS.
                if (DynOff::bUseFProperty) {
                    uintptr_t paramChain = 0;
                    if (Macht::ReadSafe(child + DynOff::USTRUCT_CHILDPROPS, paramChain) && paramChain) {
                        uintptr_t cur = DynOff::StripFFieldTag(paramChain);
                        int paramLimit = 256;
                        std::unordered_set<uintptr_t> seenParams;
                        while (cur != 0 && paramLimit-- > 0) {
                            if (!seenParams.insert(cur).second) {
                                Sein::Warn("WALK:safe", "WalkFunctions: param FField cycle at 0x%llx", (unsigned long long)cur);
                                break;
                            }
                            if (DynOff::IsFFieldVariantUObject(cur)) break;

                            FunctionParam param{};
                            param.name = ReadFName(cur + DynOff::FFIELD_NAME);
                            param.typeName = GetFieldTypeName(cur);
                            Macht::ReadSafe<int32_t>(cur + DynOff::FPROPERTY_ELEMSIZE, param.size);
                            Macht::ReadSafe<int32_t>(cur + DynOff::FPROPERTY_OFFSET, param.offset);

                            uint64_t propFlags = 0;
                            Macht::ReadSafe<uint64_t>(cur + DynOff::FPROPERTY_FLAGS, propFlags);

                            param.isReturn = (propFlags & CPF_ReturnParm) != 0;
                            param.isOut = (propFlags & CPF_OutParm) != 0;
                            param.isParm = (propFlags & CPF_Parm) != 0;

                            // StructProperty -> read UScriptStruct name + sub-field layout
                            if (param.typeName == "StructProperty") {
                                param.structType = ReadStructTypeName(cur);
                                // Walk the UScriptStruct to discover sub-fields -- only a struct
                                // ([STRUCTPROBE-ANY-NAME]: the slot on a mis-derived family holds something else)
                                uintptr_t structPtr = 0;
                                if (Macht::ReadSafe(cur + DynOff::FSTRUCTPROP_STRUCT, structPtr)
                                    && IsScriptStructObject(structPtr)) {
                                    ClassInfo structInfo = WalkClass(structPtr);
                                    for (const auto& sf : structInfo.Fields)
                                        param.structFields.push_back({sf.Name, sf.TypeName, sf.Offset, sf.Size, sf.boolFieldMask});
                                }
                            }
                            // Object/Class/Soft/Weak/Lazy/Interface params
                            // expose their target UClass name (FObjectPropertyBase::
                            // PropertyClass lives at the same FProperty subclass
                            // extension slot as FStructProperty::Struct — mirrors
                            // the WalkClassEx field-side enrichment, ReadSlotClassNames).
                            else if (IsObjectFamilyProperty(param.typeName)) {
                                param.objClassName = ReadPropertyClassName(cur);
                            }

                            if (param.isReturn)
                                fi.returnType = param.typeName;

                            if (!param.name.empty())
                                fi.params.push_back(param);

                            uintptr_t next = 0;
                            if (!Macht::ReadSafe(cur + DynOff::FFIELD_NEXT, next)) break;
                            cur = DynOff::StripFFieldTag(next);
                        }
                    }
                } else {
                    // UE4 <4.25: UProperty chain via Children
                    uintptr_t paramChain = 0;
                    if (Macht::ReadSafe(child + DynOff::USTRUCT_CHILDREN, paramChain) && paramChain) {
                        uintptr_t cur = paramChain;
                        // [A2-UFUNC-TAIL-4X]'s lead: the first subclass field (Struct /
                        // PropertyClass) sits at the MEASURED start, not a flat +0x2C (+0x28 on
                        // 4.11-4.17). See DynOff::UPropertySubclassStart.
                        const int subclassStart = DynOff::UPropertySubclassStart(g_cachedUEVersion);
                        int paramLimit = 256;
                        std::unordered_set<uintptr_t> seenParams;
                        while (cur != 0 && paramLimit-- > 0) {
                            if (!seenParams.insert(cur).second) {
                                Sein::Warn("WALK:safe", "WalkFunctions: param UProperty cycle at 0x%llx", (unsigned long long)cur);
                                break;
                            }
                            FunctionParam param{};
                            param.name = ReadFName(cur + Grimoire::OFF_UOBJECT_NAME);

                            uintptr_t paramCls = 0;
                            if (Macht::ReadSafe(cur + Grimoire::OFF_UOBJECT_CLASS, paramCls) && paramCls)
                                param.typeName = ReadFName(paramCls + Grimoire::OFF_UOBJECT_NAME);

                            Macht::ReadSafe<int32_t>(cur + DynOff::UPROPERTY_ELEMSIZE, param.size);
                            Macht::ReadSafe<int32_t>(cur + DynOff::UPROPERTY_OFFSET, param.offset);

                            uint64_t propFlags = 0;
                            Macht::ReadSafe<uint64_t>(cur + DynOff::UPROPERTY_FLAGS, propFlags);

                            param.isReturn = (propFlags & CPF_ReturnParm) != 0;
                            param.isOut = (propFlags & CPF_OutParm) != 0;
                            param.isParm = (propFlags & CPF_Parm) != 0;

                            // UE4 StructProperty -> read UScriptStruct name + sub-field layout
                            if (param.typeName == "StructProperty") {
                                uintptr_t structPtr = 0;
                                // UStructProperty::Struct is at UPROPERTY subclass extension offset -- a struct
                                // only ([STRUCTPROBE-ANY-NAME]: this path named and WALKED any named object)
                                if (Macht::ReadSafe(cur + subclassStart, structPtr) && IsScriptStructObject(structPtr)) {
                                    std::string sn = GetName(structPtr);
                                    if (Utf8Helpers::IsPlausibleNameStart(sn))
                                        param.structType = sn;
                                    // Walk the UScriptStruct to discover sub-fields
                                    ClassInfo structInfo = WalkClass(structPtr);
                                    for (const auto& sf : structInfo.Fields)
                                        param.structFields.push_back({sf.Name, sf.TypeName, sf.Offset, sf.Size, sf.boolFieldMask});
                                }
                            }
                            // The UE4 <4.25 path: the same UProperty subclass
                            // extension slot as UStructProperty::Struct holds
                            // UObjectPropertyBase::PropertyClass — both are the
                            // first derived field after the UProperty base.
                            else if (IsObjectFamilyProperty(param.typeName)) {
                                uintptr_t classPtr = 0;
                                if (Macht::ReadSafe(cur + subclassStart, classPtr) && IsClassObject(classPtr)) {
                                    std::string cn = GetName(classPtr);
                                    if (Utf8Helpers::IsPlausibleNameStart(cn))
                                        param.objClassName = cn;
                                }
                            }

                            if (param.isReturn) fi.returnType = param.typeName;
                            if (!param.name.empty()) fi.params.push_back(param);

                            uintptr_t next = 0;
                            if (!Macht::ReadSafe(cur + DynOff::UFIELD_NEXT, next)) break;
                            cur = next;
                        }
                    }
                }

                funcs.push_back(std::move(fi));
            }
        }

        // Move to next UField via UField::Next
        uintptr_t next = 0;
        if (!Macht::ReadSafe(child + DynOff::UFIELD_NEXT, next)) break;
        child = next;
    }

    LOG_INFO("WalkFunctions: %zu functions found at 0x%llX",
             funcs.size(), static_cast<unsigned long long>(uclassAddr));
    return funcs;
}

// [VND583-07] sizeof(FName), MEASURED once -- see DynOff::PickFNameSize. The modal ElementSize
// over the first 64 NameProperty fields met: FField mode walks each UClass / UScriptStruct's own
// ChildProperties, UProperty mode (UE4 < 4.25) reads the NameProperty objects in GObjects. Needs validated
// offsets (FNameSize asks); a cancelled walk latches nothing, so the next ask retries. Raw reads only --
// never the walker, whose InferScalarSize asks FNameSize and would re-enter this lock.
static void ProbeFNameSize() {
    static std::mutex s_mutex;
    std::lock_guard<std::mutex> lk(s_mutex);
    if (DynOff::bFNameSizeProbed.load(std::memory_order_relaxed)) return;
    constexpr size_t kSamples = 64;
    std::vector<int32_t> sizes;
    sizes.reserve(kSamples);
    const bool fprop = DynOff::bUseFProperty;
    const bool complete = Aura::ForEach([&](int32_t, uintptr_t obj) -> bool {
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) return true;
        const std::string clsName = ReadFName(cls + Grimoire::OFF_UOBJECT_NAME);
        if (!fprop) {
            int32_t es = 0;
            if (clsName == "NameProperty" && Macht::ReadSafe(obj + DynOff::UPROPERTY_ELEMSIZE, es))
                sizes.push_back(es);
            return sizes.size() < kSamples;
        }
        if (clsName != "Class" && clsName != "ScriptStruct") return true;
        uintptr_t f = 0;
        if (!Macht::ReadSafe(obj + DynOff::USTRUCT_CHILDPROPS, f)) return true;
        f = DynOff::StripFFieldTag(f);
        for (int n = 0; f && n < 512 && sizes.size() < kSamples; ++n) {
            if (DynOff::IsFFieldVariantUObject(f)) break;
            int32_t es = 0;
            if (GetFieldTypeName(f) == "NameProperty" && Macht::ReadSafe(f + DynOff::FPROPERTY_ELEMSIZE, es))
                sizes.push_back(es);
            if (!Macht::ReadSafe(f + DynOff::FFIELD_NEXT, f)) break;
        }
        return sizes.size() < kSamples;
    });
    if (!complete) return;   // cancelled: try again on the next ask
    int modal = 0, modalCount = 0;
    for (const int32_t s : sizes) {
        const int c = static_cast<int>(std::count(sizes.begin(), sizes.end(), s));
        if (c > modalCount) { modal = s; modalCount = c; }
    }
    const int picked = DynOff::PickFNameSize(DynOff::bCasePreservingName, modal, modalCount,
                                             static_cast<int>(sizes.size()));
    const int rule = DynOff::bCasePreservingName ? 0x0C : 0x08;
    if (picked) {
        LOG_INFO("DetectFNameSize: sizeof(FName) = %d, the ElementSize of %d of %zu NameProperty field(s) "
                 "(the case-preserving rule says %d)", picked, modalCount, sizes.size(), rule);
    } else {
        LOG_WARN("DetectFNameSize: no agreed NameProperty ElementSize (%zu sampled, modal %d on %d) -- "
                 "the case-preserving rule answers %d", sizes.size(), modal, modalCount, rule);
    }
    DynOff::FNAME_SIZE_MEASURED.store(picked, std::memory_order_release);
    DynOff::bFNameSizeProbed.store(true, std::memory_order_release);
}

static int FNameSize() {
    if (!DynOff::bFNameSizeProbed.load(std::memory_order_acquire)
        && DynOff::bOffsetsValidated.load(std::memory_order_acquire))
        ProbeFNameSize();
    return DynOff::SizeofFName();
}

// --- Live Instance Walking ---

/// Infer the expected element size from a well-known property type name; 0 when the
/// name does not fix the size. ⚠ Not merely a fallback for a 0/garbage FPROPERTY_ELEMSIZE:
/// callers may override a mismatching engine size with it, and ResolveInnerSize returns it
/// (for every inner type but LazyObjectProperty) before the engine is read at all, so a
/// wrong entry here is actively substituted for a right one. Override-on-mismatch versus
/// backstop-only-when-implausible is decided per caller.
static int32_t InferScalarSize(const std::string& typeName) {
    // Numeric scalars
    if (typeName == "FloatProperty")  return 4;
    if (typeName == "IntProperty")    return 4;
    if (typeName == "UInt32Property") return 4;
    if (typeName == "DoubleProperty") return 8;
    if (typeName == "Int64Property")  return 8;
    if (typeName == "UInt64Property") return 8;
    if (typeName == "Int16Property")  return 2;
    if (typeName == "UInt16Property") return 2;
    if (typeName == "Int8Property")   return 1;
    if (typeName == "ByteProperty")   return 1;
    if (typeName == "BoolProperty")   return 1;
    // Engine types with known fixed sizes
    // sizeof(FName): { ComparisonIndex(4) + Number(4) } = 8, and 0xC -- NOT 0x10 -- under
    // WITH_CASE_PRESERVING_NAME (+ DisplayIndex(4), alignof 4, no trailing padding).
    // 0x10 is the UObject NamePrivate->Outer SLOT, which is a different question: that
    // gap exists because OuterPrivate is an 8-aligned pointer, not because FName is 16.
    // This MUST be dynamic, and it is MEASURED when it can be (FNameSize, [VND583-07]):
    // ResolveInnerSize returns this before it asks the engine, so a wrong value here is
    // actively substituted for a right one. ValidateArrayElemSize does not let it override a
    // plausible engine ElementSize.
    // Feeds TArray<FName> stride, ComputeSetElementStride, and the TMap key size handed to
    // ComputeMapValueOffset -- which applies the pair padding ITSELF, so its input must be
    // the UNPADDED sizeof.
    if (typeName == "NameProperty")   return FNameSize();
    if (typeName == "ObjectProperty") return 8;  // UObject* on x64
    if (typeName == "ClassProperty")  return 8;  // UClass* (inherits ObjectProperty)
    if (typeName == "WeakObjectProperty")  return 8;  // FWeakObjectPtr = { int32 + int32 }
    // sizeof(TLazyObjectPtr) = FWeakObjectPtr(8) + the persistent-ptr envelope + FGuid(16).
    // ⛔ NOT a fixed 0x20. FUniqueObjectGuid is a bare FGuid (4×uint32, alignof 4), so there is
    // no pad after the tag: 0x1C up to 5.2, and 0x18 from 5.3 where TagAtLastTest was deleted.
    // 0x20, the FWeakObjectPtr+Tag+pad+FGuid model, is wrong in EVERY era. A caller
    // that overrides the engine's size with this entry substitutes it for a right one, so it is
    // the envelope LazyGuidOffset answers (latched, else the version default) + sizeof(FGuid).
    if (typeName == "LazyObjectProperty")  return LazyGuidOffset(0) + 0x10;
    // FScriptInterface = { UObject* + void* } — fixed 16
    if (typeName == "InterfaceProperty")   return 16;
    // NOTE: FScriptDelegate ({ FWeakObjectPtr(8) + FName }) is 12, 16 or 20 with the FName's width, and 24 or 32
    // behind a checked build's access detector (DynOff::DelegatePaddedSize). TSoftObjectPtr / TSoftClassPtr also
    // vary by UE version. Do NOT override these here — let readSize prevail; the array readers step by it.
    return 0;
}

/// Validate an element size read from FPROPERTY_ELEMSIZE for ArrayProperty Inner.
/// The Inner FProperty's ELEMSIZE offset often returns garbage because the inner
/// property has different metadata layout than top-level FField chain members.
/// Returns the validated size (overridden for known types, capped for unknown).
///
/// Logging: both branches log at Debug level. A layout that trips this on
/// many arrays per session is recovery noise, not a fault —
/// the override / zero-fallback path is well-tested and the next-line
/// "FArrayProperty::Inner found ... elemSize=N" Info entry already shows the
/// resolved size. Keep at Debug for developer diagnosis without polluting
/// user logs.
static int32_t ValidateArrayElemSize(int32_t readSize, const std::string& typeName) {
    // [A2-LAZY-LATCH-GUESS] LazyObjectProperty ONLY: derive the size from the engine's RAW ElementSize. Its
    // InferScalarSize entry is a version guess, and overriding the engine with it -- then feeding that into the
    // envelope latch -- would write a false "measured" line on a version mis-resolved across 5.2/5.3. LazyGuidOffset
    // accepts only the two real envelopes (0x0C / 0x08) and otherwise falls back as that entry does (the latch, else
    // the version default). The entry itself stays: without it the generic arm below would pass any garbage size from
    // 1 to 65536.
    if (typeName == "LazyObjectProperty")
        return LazyGuidOffset(readSize) + 0x10;
    // [VND583-07] NameProperty: our RULE does not override the engine. sizeof(FName) is one
    // number per process, so a MEASURED size (FNameSize) still beats a single read that disagrees with it --
    // that read is the misread. Unmeasured, a size this build's family can have is the engine's and is kept,
    // but only on validated offsets (a default FPROPERTY_ELEMSIZE can read anything). A plausible
    // disagreement is a Warn: it is a layout question, not the recovery noise of the Debug line below.
    if (typeName == "NameProperty") {
        const int32_t sz = FNameSize();
        if (readSize == sz) return readSize;
        if (DynOff::IsFNameSizeFor(readSize, DynOff::bCasePreservingName)) {
            const bool measured = DynOff::FNAME_SIZE_MEASURED.load(std::memory_order_acquire) != 0;
            const int32_t use = (!measured && DynOff::bOffsetsValidated.load(std::memory_order_acquire))
                ? readSize : sz;
            static std::atomic<int> s_warned{0};
            if (s_warned.fetch_add(1, std::memory_order_relaxed) < 3)
                Sein::Warn("WALK:ArrayP", "NameProperty ElementSize %d disagrees with the %s sizeof(FName) %d -- using %d",
                           readSize, measured ? "measured" : "unmeasured", sz, use);
            return use;
        }
        Sein::Debug("WALK:ArrayP", "elemSize=%d is invalid for 'NameProperty' (expected=%d), overriding", readSize, sz);
        return sz;
    }
    int32_t expected = InferScalarSize(typeName);
    if (expected > 0) {
        // For known types, we know the exact size — override if it doesn't match
        if (readSize != expected) {
            Sein::Debug("WALK:ArrayP", "elemSize=%d is invalid for '%s' (expected=%d), overriding",
                readSize, typeName.c_str(), expected);
            return expected;
        }
        return readSize;
    }

    // For complex types (StructProperty, MapProperty, etc.), sanity-cap.
    // Legitimate struct sizes can be a few hundred bytes; anything > 65536 is garbage.
    if (readSize <= 0) {
        return 0;  // Caller handles zero-size case
    }
    if (readSize > 65536) {
        Sein::Debug("WALK:ArrayP", "elemSize=%d is unreasonably large for '%s', zeroing",
            readSize, typeName.c_str());
        return 0;
    }

    return readSize;
}

// ============================================================
// ResolveInnerSize — internal helper. Given an inner FProperty* + its
// type name, returns the authoritative per-element size:
//   1. Fixed sizes via InferScalarSize
//   2. The property's ElementSize (either property model) validated by ValidateArrayElemSize
//   3. For StructProperty: UScriptStruct::PropertiesSize
// Returns 0 when undetermined.
// ============================================================
static int32_t ResolveInnerSize(uintptr_t innerProp, const std::string& innerTn) {
    // [A2-LAZY-LATCH-GUESS] Not for a lazy inner: its "scalar size" is a version guess, and asking it first would leave
    // the engine's own ElementSize unread. ValidateArrayElemSize below derives lazy from the raw value.
    int32_t es = innerTn == "LazyObjectProperty" ? 0 : InferScalarSize(innerTn);
    if (es > 0) return es;

    int32_t rawElemSize = 0;
    Macht::ReadSafe<int32_t>(innerProp + (DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE),
                             rawElemSize);
    es = ValidateArrayElemSize(rawElemSize, innerTn);
    if (es > 0) return es;

    if (innerTn == "StructProperty") {
        uintptr_t innerStruct = 0;
        if (Macht::ReadSafe(innerProp + DynOff::FSTRUCTPROP_STRUCT, innerStruct) && innerStruct) {
            int32_t ps = 0;
            if (Macht::ReadSafe(innerStruct + DynOff::USTRUCT_PROPSSIZE, ps)
                && ps > 0 && ps <= 65536)
                return ps;
        }
    }
    return 0;
}

// ============================================================
// GetArrayInnerElemSize — public helper used by container-aware
// Address Finder (Aura::FindInContainers).
//
// Probes the FArrayProperty's Inner FProperty at FARRAYPROP_INNER + delta
// (matching WalkInstance's probe list), validates the inner type, then
// resolves an authoritative element size.
// Returns 0 when the size cannot be determined.
// ============================================================
int32_t GetArrayInnerElemSize(uintptr_t fieldAddr) {
    if (!fieldAddr) return 0;

    auto [inner, innerTn] = ProbeInnerProperty(fieldAddr, DynOff::FARRAYPROP_INNER);
    if (!inner) return 0;

    return ResolveInnerSize(inner, innerTn);
}

// ============================================================
// GetSetElementStride — per-element stride within an FSetProperty's
// TSparseArray.Data buffer (used by container-aware Address Finder).
// stride = ComputeSetElementStride(elemSize, its alignment)
// Returns 0 when the inner element size cannot be determined.
// ============================================================
static int32_t ResolveElementAlignment(const std::string& typeName, int32_t size, uintptr_t structAddr);

int32_t GetSetElementStride(uintptr_t fieldAddr) {
    if (!fieldAddr) return 0;

    auto [inner, innerTn] = ProbeInnerProperty(fieldAddr, DynOff::FARRAYPROP_INNER);
    if (!inner) return 0;

    int32_t es = ResolveInnerSize(inner, innerTn);
    if (es <= 0) return 0;
    uintptr_t structAddr = 0;
    if (innerTn == "StructProperty"
        && (!Macht::ReadSafe(inner + DynOff::FSTRUCTPROP_STRUCT, structAddr) || !structAddr))
        return 0;   // no alignment to stride by [SET-STRIDE-ALIGN16-2026-12-23]
    return Macht::ComputeSetElementStride(es, ResolveElementAlignment(innerTn, es, structAddr));
}

// ============================================================
// GetStructAlignment — read UScriptStruct::MinAlignment.
//
// UStruct lays out `int32 PropertiesSize;` immediately followed by MinAlignment,
// so it sits at USTRUCT_PROPSSIZE + 4 (which is also why USTRUCT_SCRIPT is
// PROPSSIZE + 8). MinAlignment is int16 since UE 5.6 (Class.h: int32 at 5.5.0-release, int16 at
// 5.6.0-release [VND583-12]) — StructStateFlags takes the other half of that word — and int32 in
// UE4 / UE 5.0-5.5. Reading the LOW 16 BITS
// is correct for BOTH on little-endian x64 because alignments are small; reading
// it as int32 would pick up StructStateFlags on newer engines.
//
// Returns 0 when it cannot be read or is not a sane power of two, which every
// caller treats as "unknown".
//
// Exists because Scharf::RequiredAlignment deliberately returns 0 for
// StructProperty ("variable-layout ... skip validation") — it is a VALIDATION
// helper, and used as a LAYOUT ORACLE it would leave every struct-valued TMap to
// ComputeMapValueOffset's size guess. That guess says "8 bytes or more =>
// align 8", so TMap<int32, FVector> would put the value at +8 when FVector is
// 4-aligned and really sits at +4 — wrong for element 0, and wrong again in the stride.
// ============================================================
static int32_t GetStructAlignment(uintptr_t scriptStruct) {
    if (!scriptStruct || !Grimoire::IsUserspacePointer(scriptStruct)) return 0;
    int16_t minAlign = 0;
    if (!Macht::ReadSafe(scriptStruct + DynOff::USTRUCT_PROPSSIZE + 4, minAlign)) return 0;
    return Macht::SanitizeAlign(minAlign);
}

// [VND583-03] alignof(FName), MEASURED once: UScriptStruct::MinAlignment of a stock struct whose
// only member is one FName -- CollisionProfileName (Engine, every 4.x/5.x), PrimaryAssetType
// (CoreUObject, 4.16+), GameplayTag -- first found in that order wins (DynOff::PickFNameAlign
// checks its size and value). The CLASS check matters: in UProperty mode FBodyInstance's
// NameProperty is ALSO an object called "CollisionProfileName". Needs validated offsets
// (PropertiesSize must be measured, not a default); a cancelled walk latches nothing.
static void ProbeFNameAlignment() {
    static std::mutex s_mutex;
    std::lock_guard<std::mutex> lk(s_mutex);
    if (DynOff::bFNameAlignProbed.load(std::memory_order_relaxed)) return;
    static const char* kStructs[] = { "CollisionProfileName", "PrimaryAssetType", "GameplayTag" };
    constexpr int kN = static_cast<int>(sizeof(kStructs) / sizeof(kStructs[0]));
    const int fnameSize = DynOff::bCasePreservingName ? 12 : 8;
    int found[kN] = {};       // the PickFNameAlign answer per name, 0 = none
    bool seen[kN] = {};       // a ScriptStruct of that name was met (the first one decides)
    const bool complete = Aura::ForEach([&](int32_t, uintptr_t obj) -> bool {
        const std::string name = ReadFName(obj + Grimoire::OFF_UOBJECT_NAME);
        int k = 0;
        while (k < kN && name != kStructs[k]) ++k;
        if (k == kN || seen[k]) return true;
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) return true;
        if (ReadFName(cls + Grimoire::OFF_UOBJECT_NAME) != "ScriptStruct") return true;
        int32_t propsSize = 0;
        if (!Macht::ReadSafe(obj + DynOff::USTRUCT_PROPSSIZE, propsSize)) return true;
        seen[k] = true;
        found[k] = DynOff::PickFNameAlign(GetStructAlignment(obj), propsSize, fnameSize);
        return !(k == 0 && found[0]);   // the first-priority struct measured: nothing can beat it
    });
    if (!complete) return;   // cancelled: try again on the next ask
    int picked = 0, from = -1;
    for (int k = 0; k < kN && !picked; ++k)
        if (found[k]) { picked = found[k]; from = k; }
    const int rule = DynOff::FNameAlignFor(g_cachedUEVersion, DynOff::bCasePreservingName);
    if (picked) {
        LOG_INFO("DetectFNameAlign: alignof(FName) = %d, measured on ScriptStruct %s (version rule says %d)",
                 picked, kStructs[from], rule);
    } else {
        LOG_WARN("DetectFNameAlign: no single-FName ScriptStruct measured -- the version rule answers %d", rule);
    }
    DynOff::FNAME_ALIGN_MEASURED.store(picked, std::memory_order_release);
    DynOff::bFNameAlignProbed.store(true, std::memory_order_release);
}

static int FNameAlignment() {
    if (!DynOff::bFNameAlignProbed.load(std::memory_order_acquire)
        && DynOff::bOffsetsValidated.load(std::memory_order_acquire))
        ProbeFNameAlignment();
    const int measured = DynOff::FNAME_ALIGN_MEASURED.load(std::memory_order_acquire);
    return measured ? measured : DynOff::FNameAlignFor(g_cachedUEVersion, DynOff::bCasePreservingName);
}

// ============================================================
// ResolveElementAlignment — the real alignment of a TMap key/value or a
// container element. Uses the per-type rule for everything Scharf can answer,
// and UScriptStruct::MinAlignment for StructProperty (which Scharf cannot).
// Returns 0 when still unknown.
// ============================================================
static int32_t ResolveElementAlignment(const std::string& typeName, int32_t size,
                                       uintptr_t structAddr) {
    if (typeName == "StructProperty")
        return GetStructAlignment(structAddr);
    if (typeName == "NameProperty")   // [VND583-03] measured; else 8 on non-CPN 4.11-4.21, 4 elsewhere
        return FNameAlignment();
    const int32_t align = Scharf::RequiredAlignment(typeName, size, DynOff::bCasePreservingName);
    // A delegate holds a name, and is aligned as it is.
    return typeName == "DelegateProperty" ? (std::max)(align, static_cast<int32_t>(FNameAlignment())) : align;
}

// [A2-TOPTIONAL-INTRUSIVE] See OptionalLayoutInfo (Ubel.h). The wrapped value property sits where
// FArrayProperty::Inner does (both are FProperty + FProperty*); its alignment is the same answer
// the TMap geometry uses -- UScriptStruct::MinAlignment for a struct, Scharf's rule otherwise --
// and an unknown alignment leaves the layout Unknown, which the callers refuse.
OptionalLayoutInfo ResolveOptionalLayout(uintptr_t optionalProp, int32_t optionalSize,
                                         const std::string& knownInnerType) {
    OptionalLayoutInfo out;
    if (!optionalProp) return out;
    auto [innerProp, probedTn] = ProbeInnerProperty(optionalProp, DynOff::FARRAYPROP_INNER);
    out.innerProp = innerProp;
    out.innerType = !knownInnerType.empty() ? knownInnerType : probedTn;
    if (!innerProp) return out;
    out.innerSize = ResolveInnerSize(innerProp, out.innerType);

    uintptr_t structAddr = 0;
    if (out.innerType == "StructProperty") {
        static const int kDeltas[] = { 0, 4, -4, 8, -8, 0x10, -0x10 };
        for (int d : kDeltas) {
            const int off = DynOff::FSTRUCTPROP_STRUCT + d;
            if (off < 0) continue;
            uintptr_t c = 0;
            if (!Macht::ReadSafe(innerProp + off, c) || !Grimoire::IsUserspacePointer(c)) continue;
            // [OPTSTRUCT-ANY-NAME] A struct, not the first named object: its MinAlignment decides the layout.
            if (!IsScriptStructObject(c)) continue;
            const std::string n = GetName(c);
            if (!Utf8Helpers::IsPlausibleNameStart(n)) continue;
            structAddr = c;
            break;
        }
    }
    out.innerAlign = ResolveElementAlignment(out.innerType, out.innerSize, structAddr);
    out.layout = ClassifyOptionalLayout(optionalSize, out.innerSize, out.innerAlign);
    return out;
}

// ============================================================
// GetContainerInnerStructAddr — resolve the inner-element UScriptStruct* of
// an ArrayProperty / SetProperty whose element is a StructProperty. Both probe
// Inner at FARRAYPROP_INNER (same offset). Returns 0 when the element is not a
// struct or the address can't be resolved. Used by the recursive deep
// container scan to descend into struct elements (separate nested allocations).
// ============================================================
uintptr_t GetContainerInnerStructAddr(uintptr_t fieldAddr) {
    if (!fieldAddr) return 0;
    auto [inner, innerTn] = ProbeInnerProperty(fieldAddr, DynOff::FARRAYPROP_INNER);
    if (!inner || innerTn != "StructProperty") return 0;
    uintptr_t innerStruct = 0;
    if (Macht::ReadSafe(inner + DynOff::FSTRUCTPROP_STRUCT, innerStruct) && innerStruct)
        return innerStruct;
    return 0;
}

// ============================================================
// GetMapPairStride — per-pair stride within an FMapProperty's
// TSparseArray.Data buffer (used by container-aware Address Finder).
// pair_size = ComputeMapValueOffset(keySize, valueSize) + valueSize
// stride    = ComputeSetElementStride(pair_size)
// Returns 0 when key or value size cannot be determined.
// ============================================================
bool GetMapPairLayout(uintptr_t fieldAddr, MapPairLayout& out) {
    out = {};
    if (!fieldAddr) return false;

    // Probe KeyProp (same offset as ArrayProperty Inner) — mirrors WalkInstance.
    static const int kProbeDeltas[] = { 0, 8, 4, 0xC, -4, -8, 0x10, -0x10 };
    for (int delta : kProbeDeltas) {
        int tryOff = DynOff::FSTRUCTPROP_STRUCT + delta;
        if (tryOff < 0) continue;
        uintptr_t keyProp = 0;
        if (!Macht::ReadSafe(fieldAddr + tryOff, keyProp) || !keyProp) continue;
        if (!Grimoire::IsUserspacePointer(keyProp)) continue;

        std::string keyTn = GetPropertyTypeNameForMode(keyProp);
        if (keyTn.empty() || keyTn.find("Property") == std::string::npos) continue;

        // ValueProp follows at +8 within the FMapProperty's tail.
        uintptr_t valueProp = 0;
        if (!Macht::ReadSafe(fieldAddr + tryOff + 8, valueProp) || !valueProp) continue;
        std::string valTn = GetPropertyTypeNameForMode(valueProp);
        if (valTn.empty() || valTn.find("Property") == std::string::npos) continue;

        int32_t keySize = ResolveInnerSize(keyProp, keyTn);
        int32_t valSize = ResolveInnerSize(valueProp, valTn);
        if (keySize <= 0 || valSize <= 0) return false;

        // Use the value property's REAL alignment (not a size guess) so the
        // pair stride + value offset match WalkInstance exactly — the deep
        // container scan indexes map slots by the same stride the UI shows
        // (and FName/FWeakObjectPtr values are 8 bytes but 4-aligned, so a
        // size guess would mis-stride the whole buffer). See ComputeMapValueOffset.
        // Resolve key / value UScriptStruct* FIRST — the alignments below need them.
        // (Also used by the deep container scan, so a TMap<K, FStruct> (or
        // <FStruct, V>) can be descended into.)
        // ⛔ BOTH RETURNS ARE LOAD-BEARING.
        // On a faulted read the addr stays 0, ResolveElementAlignment two lines below is asked
        // to align a struct it cannot see, and the alignment it guesses flows into pairAlign ->
        // pairStride. The comment right under this block states the consequence out loud:
        // "the stride must be a multiple of it, or every element after index 0 lands at a wrong
        // address." A silent 0 therefore mis-strides the WHOLE TMap -- the mis-stride a hardcoded
        // element size causes, reached through alignment instead.
        bool structAddrsOk = true;
        if (keyTn == "StructProperty")
            structAddrsOk &= Macht::ReadSafe(keyProp + DynOff::FSTRUCTPROP_STRUCT,
                                             out.keyStructAddr);
        if (valTn == "StructProperty")
            structAddrsOk &= Macht::ReadSafe(valueProp + DynOff::FSTRUCTPROP_STRUCT,
                                             out.valueStructAddr);
        if (!structAddrsOk) {
            // Refuse the geometry rather than publish one derived from an unread struct
            // pointer. The caller treats false as "this TMap could not be laid out", which is
            // true, instead of walking it at a stride nobody computed.
            Sein::Warn("WALK", "TMap geometry: FStructProperty::Struct faulted (key=%s val=%s) "
                               "-- refusing to derive a pair stride from an unread struct",
                       keyTn.c_str(), valTn.c_str());
            return false;
        }

        int32_t keyAlign  = ResolveElementAlignment(keyTn, keySize, out.keyStructAddr);
        int32_t valAlign  = ResolveElementAlignment(valTn, valSize, out.valueStructAddr);
        // alignof(TPair<K,V>) == max(alignof(K), alignof(V)); the stride must be a
        // multiple of it, or every element after index 0 lands at a wrong address.
        int32_t pairAlign = (keyAlign > valAlign) ? keyAlign : valAlign;

        int32_t valOffset = Macht::ComputeMapValueOffset(keySize, valSize, valAlign);
        int32_t pairSize  = valOffset + valSize;
        out.keySize     = keySize;
        out.valueSize   = valSize;
        out.valueOffset = valOffset;
        out.pairStride  = Macht::ComputeSetElementStride(pairSize, pairAlign);
        return true;
    }
    return false;
}

int32_t GetMapPairStride(uintptr_t fieldAddr) {
    MapPairLayout layout;
    return GetMapPairLayout(fieldAddr, layout) ? layout.pairStride : 0;
}

// === Reflected struct preview ===
//
// THE decoder for "what is inside this struct". It reads each member at its own
// offset with its OWN declared width, so a UE5 LWC FVector (3 doubles) yields three
// real components instead of six float halves, and a vtable needs no special case
// at all — there is no member at +0, so nothing prints from there.
//
// A surface that holds the UScriptStruct* decodes through here rather than through
// the byte-blind InterpretValue("StructProperty", ...). Shared rather than copied on
// purpose: a second copy is how the report and the reality end up computed by
// different code paths.
//
// The width handling is pure and lives in Ubel.h (PreviewScalarValue), so it is
// unit-pinned; only NameProperty and Object/ClassProperty need process state and
// they are handled here.
std::string InterpretStructByLayout(const uint8_t* buf, int32_t size,
                                    const ClassInfo& si, int previewLimit) {
    if (!buf || size <= 0 || previewLimit <= 0) return "";

    std::string preview;
    int shown = 0;
    const int kMaxScanFields = 20;
    for (size_t idx = 0; idx < si.Fields.size() && static_cast<int>(idx) < kMaxScanFields; ++idx) {
        const auto& sf = si.Fields[idx];
        if (shown >= previewLimit) { preview += ", ..."; break; }

        int32_t sfSize = sf.Size;
        int32_t expected = InferScalarSize(sf.TypeName);
        if (expected > 0 && sfSize != expected) sfSize = expected;
        if (sf.Offset < 0 || sf.Offset + sfSize > size) continue;   // beyond the buffer

        const uint8_t* p = buf + sf.Offset;
        std::string val = PreviewScalarValue(sf.TypeName, p, sfSize, sf.boolFieldMask);
        if (val.empty()) {
            if (sf.TypeName == "NameProperty" && sfSize >= 4) {
                val = DecodeFNameBytes(p, sfSize);   // Number included
                if (val.empty()) val = "None";
            } else if ((sf.TypeName == "ObjectProperty" || sf.TypeName == "ClassProperty")
                       && sfSize >= 8) {
                uintptr_t ptr; memcpy(&ptr, p, 8);
                val = ptr ? GetName(ptr) : "null";   // GetName uses the name cache
            } else {
                continue;   // not previewable
            }
        }
        if (!preview.empty()) preview += ", ";
        preview += sf.Name + "=" + val;
        ++shown;
    }
    return preview.empty() ? "" : "{" + preview + "}";
}

// Resolve a UScriptStruct* and decode `buf` through its reflected layout.
// Returns "" when the layout cannot be resolved, so the caller can fall back.
std::string InterpretStructAt(const uint8_t* buf, int32_t size,
                              uintptr_t structClassAddr, int previewLimit) {
    if (!structClassAddr) return "";
    const ClassInfo& si = WalkClassEx(structClassAddr);   // memoized
    if (si.Fields.empty()) return "";
    return InterpretStructByLayout(buf, size, si, previewLimit);
}

std::string InterpretValue(const std::string& typeName, const void* data, int32_t size) {
    if (!data || size <= 0) return "";

    auto bytes = static_cast<const uint8_t*>(data);

    if (typeName == "FloatProperty" && size >= 4) {
        float v;
        memcpy(&v, bytes, 4);
        // 10 decimal places; if fractional part is all zeros, show as integer
        char buf[64];
        snprintf(buf, sizeof(buf), "%.10f", v);
        std::string s(buf);
        auto dot = s.find('.');
        if (dot != std::string::npos) {
            bool allZero = true;
            for (size_t i = dot + 1; i < s.size(); ++i) {
                if (s[i] != '0') { allZero = false; break; }
            }
            if (allZero) s.erase(dot);
        }
        return s;
    }
    if (typeName == "DoubleProperty" && size >= 8) {
        double v;
        memcpy(&v, bytes, 8);
        // 15 decimal places; if fractional part is all zeros, show as integer
        char buf[80];
        snprintf(buf, sizeof(buf), "%.15f", v);
        std::string s(buf);
        auto dot = s.find('.');
        if (dot != std::string::npos) {
            bool allZero = true;
            for (size_t i = dot + 1; i < s.size(); ++i) {
                if (s[i] != '0') { allZero = false; break; }
            }
            if (allZero) s.erase(dot);
        }
        return s;
    }
    if (typeName == "IntProperty" && size >= 4) {
        int32_t v;
        memcpy(&v, bytes, 4);
        return std::to_string(v);
    }
    if (typeName == "UInt32Property" && size >= 4) {
        uint32_t v;
        memcpy(&v, bytes, 4);
        return std::to_string(v);
    }
    if (typeName == "Int64Property" && size >= 8) {
        int64_t v;
        memcpy(&v, bytes, 8);
        // std::to_string never uses scientific notation for integers
        return std::to_string(v);
    }
    if (typeName == "UInt64Property" && size >= 8) {
        uint64_t v;
        memcpy(&v, bytes, 8);
        return std::to_string(v);
    }
    if (typeName == "Int16Property" && size >= 2) {
        int16_t v;
        memcpy(&v, bytes, 2);
        return std::to_string(v);
    }
    if (typeName == "UInt16Property" && size >= 2) {
        uint16_t v;
        memcpy(&v, bytes, 2);
        return std::to_string(v);
    }
    if (typeName == "ByteProperty" && size >= 1) {
        return std::to_string(bytes[0]);
    }
    if (typeName == "Int8Property" && size >= 1) {
        return std::to_string(static_cast<int8_t>(bytes[0]));
    }
    if (typeName == "BoolProperty") {
        // Note: for bitfield bools, the caller should pass the correct byte
        // and use FieldMask to determine the bit value. This fallback handles
        // the simple case where the raw byte is passed.
        return bytes[0] ? "true" : "false";
    }
    if (typeName == "NameProperty" && size >= 4) {
        // FName — resolve via FNamePool, Number included
        return DecodeFNameBytes(bytes, size);
    }

    // StructProperty: byte-blind float hint, LAST RESORT ONLY.
    // The whole decode — including the vtable-skip decision — lives in
    // Ubel.h::InterpretStructBytes so it is pure and unit-pinned in
    // `dll_helpers_test`. Callers that can
    // resolve the UScriptStruct* must prefer the reflected-layout preview
    // (WalkInstance's "{Name=Value}"), which is width-correct and labelled.
    if (typeName == "StructProperty" && size >= 4) {
        return InterpretStructBytes(bytes, size);
    }

    return ""; // Unknown type — caller shows hex
}

// Prefer the reflected layout, fall back to the byte-blind hint. A struct-typed value
// decodes as "{X=1.5, Y=-2, Z=90}" with each member read at its own declared width;
// everything else goes to InterpretValue.
static std::string PreferLayout(const uint8_t* buf, int32_t size,
                                uintptr_t structAddr, const std::string& typeName) {
    if (typeName == "StructProperty" && structAddr) {
        std::string byLayout = InterpretStructAt(buf, size, structAddr, /*previewLimit=*/8);
        if (!byLayout.empty()) return byLayout;
    }
    return InterpretValue(typeName, buf, size);
}

// What an element of a map or a set shows, or an optional's value: `prop` declares it and `addr` is where it lies. A
// string's or a text's own bytes are only a header, so it is read at `addr`; an enum shows its name, or its number when
// the value has none. [CONTAINER-ELEMENT-TEXT-2026-12-31]
static std::string ElementText(uintptr_t prop, const std::string& typeName, const uint8_t* buf, int32_t size,
                               uintptr_t structAddr, uintptr_t addr) {
    if (StringPropertyWidth(typeName)) return ReadStringPropertyAt(typeName, addr, 0);
    if (typeName == "TextProperty") return ReadFTextString(addr);
    if (const uintptr_t e = ReadPropertyEnum(prop, typeName)) {
        std::string name;
        const int64_t raw = ReadEnumNamed(buf, size, NamesOf(e), name, IsUnsignedEnum(prop, typeName));
        return name.empty() ? std::to_string(raw) : name;
    }
    return PreferLayout(buf, size, structAddr, typeName);
}

// ============================================================
// IsScalarArrayType — check if an inner type name supports inline
// element reading. Returns true for numeric, bool, enum,
// and name types. StructProperty, ObjectProperty, MapProperty, etc.
// are NOT scalar and are not read here.
// ============================================================
bool IsScalarArrayType(const std::string& innerTypeName) {
    return innerTypeName == "FloatProperty"
        || innerTypeName == "DoubleProperty"
        || innerTypeName == "IntProperty"
        || innerTypeName == "UInt32Property"
        || innerTypeName == "Int64Property"
        || innerTypeName == "UInt64Property"
        || innerTypeName == "Int16Property"
        || innerTypeName == "UInt16Property"
        || innerTypeName == "ByteProperty"
        || innerTypeName == "Int8Property"
        || innerTypeName == "BoolProperty"
        || innerTypeName == "NameProperty"
        || innerTypeName == "EnumProperty";
}

// ============================================================
// FString-family arrays -- TArray<FString> / <FUtf8String> / <FAnsiString>.
// [W5-STRARRAY-ELEMENTS] Reads the elements of a string array, which IsScalarArrayType admits no
// type of and no other reader reads; without it the walk sends such an array with its count and NO
// elements. Not by widening IsScalarArrayType: its reader decodes RAW element bytes, and a string's
// bytes are a header, not its text.
// ============================================================
// The stride of every string-array element: the 16-byte FString / FUtf8String / FAnsiString header
// { Data*, Num, Max }. Pinned -- never the inner's ELEMSIZE, which can read as garbage -- by the reader AND by
// what the walk publishes, because the UI lays element rows out by the published size (Offset = i * size)
// and hands it back to read_array_elements.
constexpr int32_t kStringArrayStride = 16;

bool IsStringArrayType(const std::string& innerTypeName) {
    return innerTypeName == "StrProperty"
        || innerTypeName == "Utf8StrProperty"
        || innerTypeName == "AnsiStrProperty";
}

ReadArrayResult ReadStringArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset, const std::string& innerTypeName,
    int32_t elemSize, int32_t offset, int32_t limit)
{
    ReadArrayResult result;
    result.ok = false;

    // Every member of the family is FString's { Data*, int32 Num, int32 Max } header: 16 bytes on x64.
    // A different elemSize is a garbage FPROPERTY_ELEMSIZE read, so the stride is pinned -- as
    // ReadPointerArrayElements pins 8 for a pointer -- rather than trusted into an address walk.
    (void)elemSize;
    constexpr int32_t kHeader = kStringArrayStride;

    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "TArray read failed";
        return result;
    }
    result.totalCount = arr.Count;
    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }

    if (offset < 0) offset = 0;
    if (offset >= arr.Count) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }
    int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);
    if (end - offset > kArrayElementsPerRequestCap) end = offset + kArrayElementsPerRequestCap;

    const bool wide = (innerTypeName == "StrProperty");
    result.elements.reserve(end - offset);
    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;
        const uintptr_t elemAddr = arr.Data + static_cast<int64_t>(i) * kHeader;

        // An unreadable HEADER is unread, never "": the same rule delegates and lazy pointers
        // follow. (A readable header whose text does not read comes back "" from the shared decoders,
        // exactly as a scalar FString field does.)
        uint8_t hdr[kHeader];
        if (!Macht::ReadBytesSafe(elemAddr, hdr, sizeof(hdr))) {
            elem.value = "???";
            result.elements.push_back(std::move(elem));
            continue;
        }
        char hex[2 * kHeader + 1];
        for (int b = 0; b < kHeader; ++b) snprintf(hex + 2 * b, 3, "%02X", hdr[b]);
        elem.hex = hex;
        elem.value = wide ? ReadFString(elemAddr, 0) : ReadFUtf8String(elemAddr, 0);
        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// TFieldPath arrays -- [WALK-FIELDPATH-ARRAY-NOELEMS]. See the header for the layout.
// ============================================================
bool IsFieldPathArrayType(const std::string& innerTypeName) {
    return innerTypeName == "FieldPathProperty";
}

ReadArrayResult ReadFieldPathArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset, int32_t elemSize, int32_t offset, int32_t limit)
{
    ReadArrayResult result;
    result.ok = false;

    // ⛔ REFUSE rather than walk a stride we cannot justify. The smallest legal FFieldPath is
    // 8 (ResolvedField) + 8 (ResolvedOwner) + 16 (Path) = 32; anything under 24 could not even hold
    // the trailing TArray, so it is a garbage FPROPERTY_ELEMSIZE read and stepping by it would land
    // every element after [0] on an address that means nothing.
    constexpr int32_t kPathTailBytes = 16;   // sizeof(TArray<FName>) on x64
    if (elemSize < 24) {
        result.error = "FieldPath ElementSize " + std::to_string(elemSize) + " is too small to hold a path";
        Sein::Warn("WALK", "ReadFieldPathArrayElements: ElementSize=%d cannot hold FFieldPath's "
                           "trailing TArray -- refusing rather than guessing a stride", elemSize);
        return result;
    }
    const int32_t pathOffset = elemSize - kPathTailBytes;

    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "TArray read failed";
        return result;
    }
    result.totalCount = arr.Count;
    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }

    if (offset < 0) offset = 0;
    if (offset >= arr.Count) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }
    int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);
    if (end - offset > kArrayElementsPerRequestCap) end = offset + kArrayElementsPerRequestCap;

    const int32_t nameSize = DynOff::SizeofFName();
    // A path is a field's chain to its outermost owner; more than a handful of hops is a garbage
    // read, and printing hundreds would drown the row either way.
    constexpr int32_t kMaxHops = 8;

    result.elements.reserve(end - offset);
    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;
        const uintptr_t elemAddr = arr.Data + static_cast<int64_t>(i) * elemSize;

        // The element itself unread is "???", never an affirmative "(unset)" -- the rule
        // delegates and lazy pointers follow.
        std::vector<uint8_t> raw(static_cast<size_t>(elemSize), 0);
        if (!Macht::ReadBytesSafe(elemAddr, raw.data(), elemSize)) {
            elem.value = "???";
            result.elements.push_back(std::move(elem));
            continue;
        }
        std::string hex;
        hex.reserve(static_cast<size_t>(elemSize) * 2);
        for (int32_t b = 0; b < elemSize; ++b) {
            char two[3];
            snprintf(two, sizeof(two), "%02X", raw[static_cast<size_t>(b)]);
            hex += two;
        }
        elem.hex = hex;

        Macht::TArrayView path;
        if (!Macht::ReadTArray(elemAddr + pathOffset, path)) {
            elem.value = "???";
            result.elements.push_back(std::move(elem));
            continue;
        }
        if (path.Count <= 0 || !path.Data) {
            // An EMPTY path is a genuine state: the field path was never set, or was reset.
            elem.value = "(unset)";
            result.elements.push_back(std::move(elem));
            continue;
        }

        // The path runs innermost FField first, outermost owner last (UE's own comment on
        // FFieldPath::Path), so hop 0 is the property's own name -- what a reader wants first.
        int32_t hops = path.Count < kMaxHops ? path.Count : kMaxHops;
        std::string rendered;
        bool anyUnread = false;
        for (int32_t h = 0; h < hops; ++h) {
            std::vector<uint8_t> nameBytes(static_cast<size_t>(nameSize), 0);
            if (!Macht::ReadBytesSafe(path.Data + static_cast<int64_t>(h) * nameSize,
                                      nameBytes.data(), nameSize)) {
                anyUnread = true;
                break;
            }
            if (!rendered.empty()) rendered += ".";
            rendered += DecodeFNameBytes(nameBytes.data(), nameSize);
        }
        if (rendered.empty()) {
            elem.value = "???";
        } else {
            if (anyUnread) rendered += ".???";
            else if (path.Count > hops) rendered += " (+" + std::to_string(path.Count - hops) + " more)";
            elem.value = rendered;
        }
        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// ReadArrayElements — read scalar elements from a TArray.
//
// Reads up to `limit` elements starting at index `offset`.
// For EnumProperty / ByteProperty-with-enum, resolves enum names
// via the UEnum* stored in the Inner FProperty.
// ============================================================
ReadArrayResult ReadArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    uintptr_t innerFFieldAddr, const std::string& innerTypeName,
    int32_t elemSize, int32_t offset, int32_t limit)
{
    ReadArrayResult result;
    result.ok = false;

    if (elemSize <= 0 || elemSize > 256) {
        result.error = "Invalid element size";
        return result;
    }

    // Read TArray header
    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "TArray read failed";
        return result;
    }
    result.totalCount = arr.Count;

    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }

    // Clamp offset/limit
    if (offset < 0) offset = 0;
    if (offset >= arr.Count) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }
    int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);
    if (end - offset > kArrayElementsPerRequestCap) end = offset + kArrayElementsPerRequestCap;  // hard cap per request

    // For enum arrays: read UEnum* once from Inner FProperty
    const uintptr_t enumPtr = ReadPropertyEnum(innerFFieldAddr, innerTypeName);   // [ENUMSLOT-ANY-NAME]
    result.enumAddr = enumPtr;  // Expose for CE DropDownList sharing
    const bool enumUnsigned = enumPtr && IsUnsignedEnum(innerFFieldAddr, innerTypeName);

    // Read elements
    std::vector<uint8_t> buf(elemSize, 0);
    result.elements.reserve(end - offset);

    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;

        uintptr_t elemAddr = arr.Data + static_cast<int64_t>(i) * elemSize;
        if (!Macht::ReadBytesSafe(elemAddr, buf.data(), elemSize)) {
            elem.value = "???";
            elem.hex = "??";
            result.elements.push_back(std::move(elem));
            continue;
        }

        // Build per-element hex string
        std::string hex;
        hex.reserve(elemSize * 2);
        for (int b = 0; b < elemSize; ++b) {
            char hx[3];
            snprintf(hx, sizeof(hx), "%02X", buf[b]);
            hex += hx;
        }
        elem.hex = std::move(hex);

        // Interpret value
        if (enumPtr) {
            // Enum element: read raw integer value and resolve name. Same byte-enum-
            // unsigned rule as the struct-field path via ReadEnumRawValue; this path
            // reads size 1 unsigned either way, so routing it here only shares the rule
            // so the two enum readers cannot drift.
            int64_t rawVal = ReadEnumNamed(buf.data(), elemSize, NamesOf(enumPtr), elem.enumName, enumUnsigned);
            elem.rawIntValue = rawVal;
            elem.value = elem.enumName.empty() ? std::to_string(rawVal) : elem.enumName;
        } else {
            elem.value = InterpretValue(innerTypeName, buf.data(), elemSize);
            // Store FName ComparisonIndex for NameProperty CE DropDownList
            if (innerTypeName == "NameProperty" && elemSize >= 4) {
                int32_t nameIdx = 0;
                memcpy(&nameIdx, buf.data(), 4);
                elem.rawIntValue = nameIdx;
            }
        }

        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// IsPointerArrayType — check if an inner type name is a pointer
// type whose elements are raw UObject* pointers.
// ObjectProperty and ClassProperty store UObject* (8 bytes).
// WeakObjectProperty has its own reader (ReadWeakObjectArrayElements).
// SoftObjectProperty, LazyObjectProperty, InterfaceProperty have
// different internal layouts — handled inline by WalkInstance.
// ============================================================
bool IsPointerArrayType(const std::string& innerTypeName) {
    return innerTypeName == "ObjectProperty"
        || innerTypeName == "ClassProperty";
}

// ============================================================
// ReadPointerArrayElements — read pointer elements from a TArray
// of UObject pointers.
//
// For each element, reads the 8-byte pointer, then resolves the
// object name and class name via GetName/GetClass.
// ============================================================
ReadArrayResult ReadPointerArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset, int32_t limit)
{
    ReadArrayResult result;
    result.ok = false;

    // ObjectProperty elements are always 8 bytes (UObject pointer on x64).
    // Force to 8 regardless of what was passed — garbage elemSize values
    // (e.g., 524808 from bad FPROPERTY_ELEMSIZE reads) cause massive
    // address offsets and SEH faults, destroying performance.
    elemSize = 8;

    // Read TArray header
    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "TArray read failed";
        return result;
    }
    result.totalCount = arr.Count;

    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }

    // Clamp offset/limit
    if (offset < 0) offset = 0;
    if (offset >= arr.Count) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }
    int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);
    if (end - offset > kArrayElementsPerRequestCap) end = offset + kArrayElementsPerRequestCap;  // hard cap per request

    result.elements.reserve(end - offset);

    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;

        uintptr_t ptr = 0;
        uintptr_t elemAddr = arr.Data + static_cast<int64_t>(i) * elemSize;
        if (!Macht::ReadSafe(elemAddr, ptr)) {
            elem.value = "???";
            elem.hex = "????????????????";
            result.elements.push_back(std::move(elem));
            continue;
        }

        // Hex of the pointer value
        char hexBuf[20];
        snprintf(hexBuf, sizeof(hexBuf), "%016llX", static_cast<unsigned long long>(ptr));
        elem.hex = hexBuf;
        elem.ptrAddr = ptr;

        if (ptr) {
            elem.ptrName = GetName(ptr);
            uintptr_t cls = GetClass(ptr);
            if (cls) {
                elem.ptrClassName = GetName(cls);
            }

            // Display value: "Name (ClassName)" or just hex address if name fails
            if (!elem.ptrName.empty()) {
                elem.value = elem.ptrName;
                if (!elem.ptrClassName.empty())
                    elem.value += " (" + elem.ptrClassName + ")";
            } else {
                elem.value = hexBuf;  // Fallback to hex address
            }
        } else {
            elem.value = "null";
        }

        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// ResolveWeakObjectPtr — resolve FWeakObjectPtr to UObject*.
//
// FWeakObjectPtr = { int32 ObjectIndex, int32 SerialNumber }.
// ObjectIndex is a GObjects index. The SerialNumber must match the
// FUObjectItem's serial to confirm the object is still alive.
// Returns the UObject* or 0 if stale/invalid.
// ============================================================
uintptr_t ResolveWeakObjectPtr(int32_t objectIndex, int32_t serialNumber) {
    // [VND583-08] UE's FWeakObjectPtr::Internal_GetObjectItem, in its order: SerialNumber == 0 is an
    // EXPLICITLY null pointer whatever the index says (without this, a {N, 0} pair would "resolve" to
    // any object whose serial had never been assigned -- serials are handed out lazily, so most read 0
    // -- and Find References would list it); a negative index is null; and index 0 is a real slot.
    if (serialNumber == 0 || objectIndex < 0) return 0;
    uintptr_t obj = Aura::GetByIndex(objectIndex);
    if (!obj) return 0;
    int32_t actualSerial = Aura::GetSerialNumber(objectIndex);
    if (actualSerial != serialNumber) return 0;  // stale reference
    return obj;
}

// [VND583-13] A TCompactSet's element count: { Elements*, int32 NumElements @ +0x08, int32 MaxElements }. False when
// there is no count to state: an unreadable or implausible one is not an empty set.
static bool ReadCompactSetCount(uintptr_t addr, int32_t& count) {
    count = 0;
    int32_t num = 0, maxE = 0;
    if (!Macht::ReadSafe(addr + 0x08, num) || !Macht::ReadSafe(addr + 0x0C, maxE)) return false;
    if (num < 0 || num > maxE || num > Grimoire::SANITY_MAX_CONTAINER_NUM) return false;
    count = num;
    return true;
}

static constexpr int32_t kSparseArrayBytes = 0x38;   // TSparseArray, up to and with NumFreeIndices

static bool SpanReadable(uintptr_t addr, int32_t bytes) {
    if (!addr || bytes <= 0) return false;
    std::vector<uint8_t> buf(static_cast<size_t>(bytes));
    return Macht::ReadBytesSafe(addr, buf.data(), buf.size());
}

// Why a container's header was refused. Without it the row shows a count of 0: the claim that the container is empty,
// made over memory nobody could read or a count nobody believes. [WALK-UNREAD-SAID-EMPTY-2026-12-23]
static std::string DescribeRefusedHeader(const char* what, uintptr_t addr, int32_t headerBytes, int32_t offset) {
    if (!SpanReadable(addr, headerBytes)) return DescribeUnreadableField(what, offset);
    return std::string("(") + what + " — implausible header, not read)";
}

const char* WeakTargetGarbageTag(uintptr_t target, int32_t objectIndex) {
    if (!target) return "";
    uint32_t objectFlags = 0;
    Macht::ReadSafe(target + Grimoire::OFF_UOBJECT_FLAGS, objectFlags);
    uint32_t itemFlags = 0;
    const bool itemOk = Aura::GetItemFlags(objectIndex, itemFlags);
    return DynOff::IsWeakTargetGarbage(g_cachedUEVersion, objectFlags, itemOk, itemFlags) ? " [garbage]" : "";
}

bool IsDestroyedPick(uintptr_t target, int32_t objectIndex) {
    if (!target) return false;
    uint32_t objectFlags = 0;
    Macht::ReadSafe(target + Grimoire::OFF_UOBJECT_FLAGS, objectFlags);
    uint32_t itemFlags = 0;
    const bool itemOk = Aura::GetItemFlags(objectIndex, itemFlags);
    return DynOff::IsDestroyedObject(g_cachedUEVersion, objectFlags, itemOk, itemFlags);
}

// [R7-B-04] The one delegate-binding label: DescribeScriptDelegate's ladder plus the [garbage] tag. Every reader that
// renders a binding calls this, so none can add the tag by hand and drift from the others.
// `garbageTag` is the engine's WeakTargetGarbageTag everywhere but the snapshot decoder, whose tests inject theirs.
std::string DescribeDelegateBinding(uintptr_t target, const std::string& targetName,
                                    int32_t objIdx, int32_t serial, const std::string& funcName,
                                    const char* (*garbageTag)(uintptr_t, int32_t)) {
    return DescribeScriptDelegate(target != 0, targetName, objIdx, serial, funcName)
         + (garbageTag ? garbageTag(target, objIdx) : "");   // [VND583-06]
}

// ============================================================
// IsWeakPointerArrayType — check if inner type is a weak-pointer type.
// Currently only WeakObjectProperty.
// ============================================================
bool IsWeakPointerArrayType(const std::string& innerTypeName) {
    return innerTypeName == "WeakObjectProperty";
}

// ============================================================
// ReadWeakObjectArrayElements — read FWeakObjectPtr elements from a
// TArray. Each element is { int32 ObjectIndex, int32 Serial }.
// Resolves each to a UObject* via GObjects + serial verification.
// ============================================================
ReadArrayResult ReadWeakObjectArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset, int32_t limit)
{
    ReadArrayResult result;
    result.ok = false;

    // FWeakObjectPtr is always 8 bytes { int32 ObjectIndex, int32 SerialNumber }.
    // Force to 8 to avoid garbage elemSize from FPROPERTY_ELEMSIZE.
    elemSize = 8;

    // Read TArray header
    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "TArray read failed";
        return result;
    }
    result.totalCount = arr.Count;

    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }

    // Clamp offset/limit
    if (offset < 0) offset = 0;
    if (offset >= arr.Count) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }
    int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);
    if (end - offset > kArrayElementsPerRequestCap) end = offset + kArrayElementsPerRequestCap;

    result.elements.reserve(end - offset);

    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;

        uintptr_t elemAddr = arr.Data + static_cast<int64_t>(i) * elemSize;

        // Read FWeakObjectPtr { int32 ObjectIndex, int32 SerialNumber }
        int32_t objIdx = 0, serial = 0;
        if (!Macht::ReadSafe(elemAddr, objIdx) || !Macht::ReadSafe(elemAddr + 4, serial)) {
            elem.value = "???";
            elem.hex = "????????????????";
            result.elements.push_back(std::move(elem));
            continue;
        }

        // Hex: ObjectIndex + SerialNumber
        char hexBuf[20];
        snprintf(hexBuf, sizeof(hexBuf), "%08X%08X", objIdx, serial);
        elem.hex = hexBuf;

        // Resolve via GObjects
        uintptr_t ptr = ResolveWeakObjectPtr(objIdx, serial);
        elem.ptrAddr = ptr;

        if (ptr) {
            elem.ptrName = GetName(ptr);
            uintptr_t cls = GetClass(ptr);
            if (cls) {
                elem.ptrClassName = GetName(cls);
            }

            if (!elem.ptrName.empty()) {
                elem.value = elem.ptrName;
                if (!elem.ptrClassName.empty())
                    elem.value += " (" + elem.ptrClassName + ")";
            } else {
                elem.value = hexBuf;
            }
            elem.value += WeakTargetGarbageTag(ptr, objIdx);   // [VND583-06]
        } else {
            elem.value = UnresolvedWeakLabel(objIdx, serial);   // [VND583-08]
        }

        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// IsStructArrayType
// ============================================================
bool IsStructArrayType(const std::string& innerTypeName) {
    return innerTypeName == "StructProperty";
}

// ============================================================
// Cached struct field layout for struct array expansion
// ============================================================
struct CachedStructField {
    std::string name;
    std::string typeName;
    int32_t     offset = 0;
    int32_t     size = 0;
    uint8_t     boolFieldMask = 0;   // BoolProperty: FieldMask byte
    uintptr_t   enumAddr = 0;        // EnumProperty / ByteProperty-with-enum: UEnum*
    std::string nestedTypeName;      // StructProperty: struct type name
    bool        enumUnsigned = false; // EnumProperty: stored as an unsigned integer
};

static constexpr int32_t kMaxFixedSubFields = 64;   // of one fixed array, in the sub-fields each element of a list repeats, or a table's row
static std::unordered_map<uintptr_t, std::vector<CachedStructField>> s_structFieldCache;

static const std::vector<CachedStructField>& GetCachedStructFields(uintptr_t structAddr) {
    const uintptr_t key = DynOff::FamilyCacheKey(structAddr);   // [FAMILY-EPOCH] taken once: the publish uses it too
    {
        std::lock_guard<std::mutex> lk(s_structFieldCacheMutex);
        auto it = s_structFieldCache.find(key);
        if (it != s_structFieldCache.end())
            return it->second;   // ref stays valid after unlock (node stability)
    }

    // Walk the struct to get field layout (no lock held — WalkClass/GetName
    // take their own leaf locks).
    bool readOk = true;
    ClassInfo ci = WalkClassImpl(structAddr, readOk);
    // [A2-WALKCLASSEX-UNMAPPED] the twin: an UNREADABLE struct is served empty and NOT memoized. The publish below is
    // permanent, so memoizing one transient fault would pin "no fields" for the process. The next call re-walks it.
    if (!readOk) {
        static const std::vector<CachedStructField> s_emptyStructFields;
        return s_emptyStructFields;
    }
    std::vector<CachedStructField> cached;
    cached.reserve(ci.Fields.size());

    for (const FieldPlace& pl : FieldPlaces(ci, kMaxFixedSubFields)) {
        const FieldInfo& fi = *pl.field;
        CachedStructField cf;
        cf.name     = pl.Name();
        cf.typeName = fi.TypeName;
        cf.offset   = pl.offset;

        // fi.Size is FPROPERTY_ELEMSIZE read RAW, which this file
        // documents (ValidateArrayElemSize, ReadPointerArrayElements,
        // ReadWeakObjectArrayElements, ReadLazyObjectArrayElements) as returning
        // garbage for members of certain UScriptStruct layouts. A garbage size makes
        // ReadStructArrayElements' bounds guard either drop the sub-field silently
        // (too large) or mis-size it (too small), before any type branch can run.
        //
        // The fallback fires ONLY when the engine's own number is implausible — the
        // hardcoded table is a garbage-ELEMSIZE backstop, NOT an authority over the
        // engine. Overriding on a mere mismatch is deliberately not done here: a
        // table width larger than the engine's pushes cf.offset + cf.size past the
        // element buffer, silently DROPPING a sub-field the engine had sized correctly.
        //
        // The plausibility bound matches the one WalkInstance already uses for the
        // same judgement on a field size.
        cf.size     = fi.Size;
        if (cf.size <= 0 || cf.size > 256) {
            if (int32_t expected = InferScalarSize(fi.TypeName); expected > 0)
                cf.size = expected;
        }

        // BoolProperty: read FieldMask from FBoolProperty/UBoolProperty
        if (fi.TypeName == "BoolProperty" && fi.Address) {
            uint8_t boolBytes[4] = {};
            int baseOff = DynOff::bUseFProperty ? DynOff::FBOOLPROP_FIELDSIZE : DynOff::UBOOLPROP_FIELDSIZE;
            for (int tryOff : { baseOff, baseOff - 4, baseOff + 4, baseOff + 8, baseOff - 8 }) {
                if (tryOff < 0) continue;
                if (!Macht::ReadBytesSafe(fi.Address + tryOff, boolBytes, 4)) continue;
                uint8_t fieldSize = boolBytes[0];
                uint8_t fieldMask = boolBytes[3];
                // fieldSize == 1, not `>= 1 && <= 8`, as the other copies of this probe
                // require. FieldSize is the bitfield CONTAINER size and UHT only ever
                // emits a 1-byte one, so the loose form buys nothing and accepts 8 --
                // which is exactly the low byte an 8-aligned pointer can present when
                // the probe lands off-field.
                if (fieldSize == 1 && fieldMask != 0 && (fieldMask & (fieldMask - 1)) == 0) {
                    cf.boolFieldMask = fieldMask;
                    break;
                }
            }
        }

        // EnumProperty / ByteProperty-with-enum: the UEnum*, kept only if it IS one (ReadPropertyEnum)
        if (fi.TypeName == "EnumProperty" || fi.TypeName == "ByteProperty")
            cf.enumAddr = ReadPropertyEnum(fi.Address, fi.TypeName);
        cf.enumUnsigned = cf.enumAddr && IsUnsignedEnum(fi.Address, fi.TypeName);

        // StructProperty: read nested struct type name -- only a struct's ([OPTSTRUCT-ANY-NAME])
        if (fi.TypeName == "StructProperty" && fi.Address)
            cf.nestedTypeName = ReadStructTypeName(fi.Address);

        cached.push_back(std::move(cf));
    }

    Sein::Debug("WALK:ArrayF", "Cached struct fields for 0x%llX: %d fields",
        static_cast<unsigned long long>(structAddr), static_cast<int>(cached.size()));

    if (g_beforeFamilyCachePublishForTest) g_beforeFamilyCachePublishForTest("StructFields");
    std::lock_guard<std::mutex> lk(s_structFieldCacheMutex);
    auto [ins, _] = s_structFieldCache.emplace(key, std::move(cached));
    return ins->second;
}

// ============================================================
// ReadStructArrayElements
// ============================================================
ReadArrayResult ReadStructArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    uintptr_t innerStructAddr, int32_t elemSize,
    int32_t offset, int32_t limit)
{
    ReadArrayResult result;

    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "Failed to read TArray header";
        return result;
    }
    result.totalCount = arr.Count;
    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        return result;
    }

    if (offset < 0) offset = 0;
    if (offset >= arr.Count) { result.ok = true; return result; }
    const int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);

    // Reject garbage elemSize early — prevents massive address strides
    if (elemSize <= 0 || elemSize > 65536) {
        result.error = "Invalid struct element size";
        return result;
    }

    // Get cached field layout
    const auto& cachedFields = GetCachedStructFields(innerStructAddr);
    if (cachedFields.empty()) {
        result.ok = true;  // Struct has no fields — return empty elements
        return result;
    }

    for (const auto& cf : cachedFields) {
        if (!cf.enumAddr || std::any_of(result.memberEnums.begin(), result.memberEnums.end(),
                                        [&](const auto& t) { return t.addr == cf.enumAddr; })) continue;
        if (auto names = GetEnumEntries(cf.enumAddr); !names.empty())
            result.memberEnums.push_back({ cf.enumAddr, std::move(names) });
    }

    // The whole element: a member past the buffer would go missing from the row with nothing said.
    const int32_t readSize = elemSize;

    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;

        uintptr_t elemAddr = arr.Data + static_cast<uintptr_t>(i) * elemSize;

        // Bulk read element bytes
        std::vector<uint8_t> buf(readSize, 0);
        if (!Macht::ReadBytesSafe(elemAddr, buf.data(), readSize)) {
            elem.value = "???";
            result.elements.push_back(std::move(elem));
            continue;
        }

        // Hex of first 16 bytes (or less)
        int hexLen = (std::min)(readSize, 16);
        std::string hexStr;
        hexStr.reserve(hexLen * 2);
        for (int h = 0; h < hexLen; ++h) {
            char hx[3];
            snprintf(hx, sizeof(hx), "%02X", buf[h]);
            hexStr += hx;
        }
        elem.hex = hexStr;

        // Build compact value string and sub-fields
        std::string compact = "{";
        bool first = true;

        for (const auto& cf : cachedFields) {
            // Skip fields that extend beyond our read buffer
            if (cf.offset < 0 || cf.offset + cf.size > readSize) continue;

            LiveFieldValue::ArrayElement::StructSubField sf;
            sf.name     = cf.name;
            sf.typeName = cf.typeName;
            sf.offset   = cf.offset;
            sf.size     = cf.size;
            sf.enumAddr = cf.enumAddr;

            // Interpret based on type
            if (cf.typeName == "BoolProperty") {
                uint8_t byteVal = buf[cf.offset];
                bool boolVal = (cf.boolFieldMask != 0)
                    ? (byteVal & cf.boolFieldMask) != 0
                    : byteVal != 0;
                sf.value = boolVal ? "true" : "false";
            } else if ((cf.typeName == "EnumProperty" || cf.typeName == "ByteProperty") && cf.enumAddr) {
                // A byte enum must be read UNSIGNED — reading through int8_t would
                // sign-extend the UHT MAX=255 sentinel (and any enumerator >= 128) to a
                // negative int that never matches the UEnum table. ReadEnumRawValue keeps
                // size 1 unsigned and 2/4/8 signed, matching the array-enum sibling below.
                int64_t rawVal = ReadEnumNamed(buf.data() + cf.offset, cf.size, NamesOf(cf.enumAddr), sf.value, cf.enumUnsigned);
                if (sf.value.empty()) sf.value = std::to_string(rawVal);
            } else if (cf.typeName == "StructProperty") {
                sf.value = cf.nestedTypeName.empty() ? "{Struct}" : "{" + cf.nestedTypeName + "}";
            } else if (cf.typeName == "WeakObjectProperty") {
                // FWeakObjectPtr is { int32 ObjectIndex; int32 SerialNumber } — two
                // ints, NOT an address. The raw-pointer arm below would publish
                // Serial<<32|Index as sf.ptrAddr, and report a STALE ref — live index,
                // serial no longer matching — as a live one. Resolve it the way the
                // rest of this file does; the bytes are already in buf.
                //
                // Bounds are checked HERE against the 8 bytes actually read, not
                // inherited from cf.size: the loop's guard uses the engine's declared
                // width, which this file documents as sometimes garbage, so a
                // garbage-SMALL width would let the guard pass and this memcpy overrun.
                int32_t objIdx = 0, serial = 0;
                if (cf.offset + 8 <= readSize) {
                    memcpy(&objIdx, buf.data() + cf.offset,     4);
                    memcpy(&serial, buf.data() + cf.offset + 4, 4);
                }
                uintptr_t ptr = ResolveWeakObjectPtr(objIdx, serial);
                sf.ptrAddr = ptr;
                if (ptr) {
                    sf.ptrName = GetName(ptr);
                    uintptr_t cls = GetClass(ptr);
                    if (cls) {
                        sf.ptrClassName = GetName(cls);
                        sf.ptrClassAddr = cls;
                    }
                    sf.value = (!sf.ptrName.empty() ? sf.ptrName : std::string("ptr"))
                             + WeakTargetGarbageTag(ptr, objIdx);   // [VND583-06]
                } else {
                    // Same wording as ReadWeakObjectArrayElements: a live index whose
                    // serial no longer matches is a DEAD reference, not a null one.
                    sf.value = UnresolvedWeakLabel(objIdx, serial);   // [VND583-08]
                }
            } else if (cf.typeName == "ObjectProperty" || cf.typeName == "ClassProperty"
                    || cf.typeName == "InterfaceProperty") {
                // Raw UObject* at field+0. InterfaceProperty belongs here (and only
                // here): FScriptInterface is { UObject* +0x00; void* +0x08 } = 16 bytes,
                // so a `cf.size == 8` gate would match neither arm and report every
                // BOUND interface as "null". The declared width is 16,
                // the pointer is still 8 bytes at offset 0.
                //
                // The gate is BOUNDS, not width: all three hold a UObject* at
                // field+0, so the only question is whether those 8 bytes are inside the
                // element buffer. That also keeps it independent of cf.size, which the
                // engine sometimes reports as garbage. There is no 4-byte arm: x64 has
                // no 32-bit pointer case, and such an arm would fire only on a garbage width.
                uintptr_t ptr = 0;
                if (cf.offset + 8 <= readSize) {
                    memcpy(&ptr, buf.data() + cf.offset, 8);
                }
                sf.ptrAddr = ptr;
                if (ptr) {
                    sf.ptrName = GetName(ptr);
                    uintptr_t cls = GetClass(ptr);
                    if (cls) {
                        sf.ptrClassName = GetName(cls);
                        sf.ptrClassAddr = cls;
                    }
                    sf.value = !sf.ptrName.empty() ? sf.ptrName : "ptr";
                } else {
                    sf.value = "null";
                }
            } else if (cf.typeName == "SoftObjectProperty" || cf.typeName == "SoftClassProperty") {
                sf.value = ReadSoftObjectPath(elemAddr + cf.offset + SoftPathOffset(cf.size));
                if (sf.value.empty()) sf.value = "(none)";
            } else if (IsAssetPtrProperty(cf.typeName)) {   // [UE4-ASSETPTR-PROPS]
                sf.value = ReadFString(elemAddr + cf.offset, ASSETPTR_PATH);
                if (sf.value.empty()) sf.value = "(none)";
            } else if (cf.typeName == "LazyObjectProperty") {
                uintptr_t gAddr = elemAddr + cf.offset + LazyGuidOffset(cf.size);
                uint32_t ga = 0, gb = 0, gc = 0, gd = 0;
                Macht::ReadSafe(gAddr, ga); Macht::ReadSafe(gAddr + 4, gb);
                Macht::ReadSafe(gAddr + 8, gc); Macht::ReadSafe(gAddr + 12, gd);
                char gs[48]; snprintf(gs, sizeof(gs), "{%08X-%08X-%08X-%08X}", ga, gb, gc, gd);
                sf.value = gs;
            } else if (cf.typeName == "TextProperty") {
                sf.value = ReadFTextString(elemAddr + cf.offset);
                if (sf.value.empty()) sf.value = StringValueReadable(cf.typeName, elemAddr + cf.offset) ? "(empty)" : "???";
            } else if (StringPropertyWidth(cf.typeName)) {
                // [VND9-04] The text, as a top-level string field shows it -- never "(str)" or the hex of the Data
                // pointer, UE 5.5's narrow strings included.
                sf.value = ReadStringPropertyAt(cf.typeName, elemAddr, cf.offset);
                if (sf.value.empty()) sf.value = StringValueReadable(cf.typeName, elemAddr + cf.offset) ? "(empty)" : "???";
            } else if (cf.typeName == "ArrayProperty") {
                sf.value = "(Array)";
            } else if (cf.typeName == "MapProperty") {
                sf.value = "(Map)";
            } else if (cf.typeName == "SetProperty") {
                sf.value = "(Set)";
            } else {
                // Scalar: use InterpretValue
                sf.value = InterpretValue(cf.typeName, buf.data() + cf.offset, cf.size);
                if (sf.value.empty()) {
                    // Fallback: hex of the field bytes
                    std::string fhex;
                    int flen = (std::min)(cf.size, 8);
                    for (int h = 0; h < flen; ++h) {
                        char hx[3];
                        snprintf(hx, sizeof(hx), "%02X", buf[cf.offset + h]);
                        fhex += hx;
                    }
                    sf.value = fhex;
                }
            }

            // Append to compact string
            if (!first) compact += ", ";
            first = false;
            compact += cf.name + "=" + sf.value;

            elem.structFields.push_back(std::move(sf));
        }
        compact += "}";
        elem.value = compact;

        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// IsSoftObjectArrayType — TSoftObjectPtr / TSoftClassPtr arrays.
// Element layout: FWeakObjectPtr(8B) [+ Tag(4B) + pad(4B), UE <= 5.2 only] + FSoftObjectPath
// Stride varies by UE version; when elemSize is invalid the reader falls back to the
// measured (else version) envelope + the path's size. Per-element data resolves to the asset path string and (when
// loaded) the live UObject* via the embedded FWeakObjectPtr.
// ============================================================
bool IsSoftObjectArrayType(const std::string& innerTypeName) {
    return innerTypeName == "SoftObjectProperty"
        || innerTypeName == "SoftClassProperty";
}

// ============================================================
// ReadSoftObjectArrayElements — read TSoftObjectPtr elements.
// For each element resolves the FSoftObjectPath asset name (UI display)
// and the embedded FWeakObjectPtr to a live UObject* when the asset is
// currently loaded (so CE / Address Finder can navigate to it).
// [UE4-ASSETPTR-PROPS] `assetPtr`: the elements are 4.11-4.17's FAssetPtr, whose path is an FString at
// ASSETPTR_PATH -- read as that, with no FName index for the CE DropDownList (there is no FName to list).
// ============================================================
ReadArrayResult ReadSoftObjectArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset, int32_t limit, bool assetPtr)
{
    ReadArrayResult result;
    result.ok = false;

    // Validate stride. TSoftObjectPtr layout:
    //   FWeakObjectPtr(8) [+ Tag(4) + pad(4), UE ≤ 5.2 only] + FSoftObjectPath
    // FSoftObjectPath spans (DynOff::FSoftObjectPathSizeFor: the FNames AlignUp'd to 8, + the FString's 16;
    // sizeof(FName) is 4 outlined, 8 stock, 0xC case-preserving):
    //   UE4 / UE5.0: FName + FString          → 0x18, or 0x20 case-preserving
    //   UE5.1+:      FName x2 + FString       → 0x18 outlined, 0x20 stock, 0x28 case-preserving
    // The envelope is 0x10 up to 5.2 and 0x08 from 5.3, which deleted TagAtLastTest (see
    // DynOff::SOFTPTR_PATH), so an element runs 0x20 (5.3+, outlined) .. 0x38 (5.1-5.2, case-preserving).
    // When FPROPERTY_ELEMSIZE returned garbage, derive a plausible fallback.
    if (assetPtr && elemSize != ASSETPTR_SIZE) {
        Sein::Warn("WALK:ArrayG", "Invalid AssetPtr elemSize=%d, using 0x%X", elemSize, ASSETPTR_SIZE);
        elemSize = ASSETPTR_SIZE;   // FAssetPtr has one size: the envelope and one FString
    } else if (!assetPtr && (elemSize < 0x18 || elemSize > 0x80)) {
        int pathSize = SoftObjectPathPayloadSize();
        // Pass 0: there is no trustworthy ElementSize here by definition, so take
        // whatever has already been measured, or the version-derived default.
        int derived = SoftPathOffset(0) + pathSize;
        Sein::Warn("WALK:ArrayG", "Invalid SoftObject elemSize=%d, defaulting to 0x%X",
            elemSize, derived);
        elemSize = derived;
    }

    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "TArray read failed";
        return result;
    }
    result.totalCount = arr.Count;

    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }

    if (offset < 0) offset = 0;
    if (offset >= arr.Count) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }
    int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);
    if (end - offset > kArrayElementsPerRequestCap) end = offset + kArrayElementsPerRequestCap;

    result.elements.reserve(end - offset);

    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;

        uintptr_t elemAddr = arr.Data + static_cast<int64_t>(i) * elemSize;
        if (!SpanReadable(elemAddr, elemSize)) {
            elem.value = "???";
            result.elements.push_back(std::move(elem));
            continue;
        }

        // Asset path string (display value)
        const int softPathOff = assetPtr ? ASSETPTR_PATH : SoftPathOffset(static_cast<int32_t>(elemSize));
        std::string assetPath = assetPtr ? ReadFString(elemAddr, ASSETPTR_PATH)
                                         : ReadSoftObjectPath(elemAddr + softPathOff);

        // Surface the AssetPathName / PackageName ComparisonIndex so the CE XML
        // exporter can build a shared DropDownList for the FName leaf; the
        // exporter takes softPathOff off the wire.
        // 0 maps to "None" — leave rawIntValue=0 for those so the DropDown
        // dedup naturally drops them.
        // ⚠ MUST be softPathOff, not a literal 0x10. These keys are attached to the CE
        // leaf the exporter emits AT softPathOff, so reading them from anywhere else
        // mismatches every entry in the DropDownList -- in the CE table, the artifact
        // that ships.
        uint32_t pathFNameIdx = 0;
        if (!assetPtr && Macht::ReadSafe(elemAddr + softPathOff, pathFNameIdx) && pathFNameIdx != 0
            && pathFNameIdx != 0xFFFFFFFFu) {
            elem.rawIntValue = static_cast<int64_t>(pathFNameIdx);
        }

        // Hex of the first 16 bytes: the weak pair, then the tag (<= 5.2) or the path's head (5.3+)
        uint8_t headerBuf[16] = {};
        if (Macht::ReadBytesSafe(elemAddr, headerBuf, 16)) {
            std::string hex;
            hex.reserve(32);
            for (int b = 0; b < 16; ++b) {
                char hx[3];
                snprintf(hx, sizeof(hx), "%02X", headerBuf[b]);
                hex += hx;
            }
            elem.hex = std::move(hex);
        }

        // Try resolving the embedded FWeakObjectPtr to a live UObject*.
        // TPersistentObjectPtr stores a FWeakObjectPtr at +0x00.
        int32_t objIdx = 0, serial = 0;
        if (Macht::ReadSafe(elemAddr, objIdx) && Macht::ReadSafe(elemAddr + 4, serial)) {
            uintptr_t resolved = ResolveWeakObjectPtr(objIdx, serial);
            if (resolved) {
                elem.ptrAddr = resolved;
                elem.ptrName = GetName(resolved);
                uintptr_t cls = GetClass(resolved);
                if (cls) elem.ptrClassName = GetName(cls);
            }
        }

        // Display: prefer asset path; fall back to "(unloaded)" / "(none)"
        if (!assetPath.empty()) {
            elem.value = assetPath;
        } else if (elem.ptrAddr) {
            elem.value = !elem.ptrName.empty()
                ? (elem.ptrClassName.empty() ? elem.ptrName
                                              : elem.ptrName + " (" + elem.ptrClassName + ")")
                : "(loaded)";
            elem.value += WeakTargetGarbageTag(elem.ptrAddr, objIdx);   // [VND583-06]
        } else {
            elem.value = "(none)";
        }

        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// IsLazyObjectArrayType — TLazyObjectPtr arrays.
// Element layout: FWeakObjectPtr(8B) + envelope + FGuid(16B) = 0x1C (≤5.2) or 0x18 (≥5.3).
// ⚠ NOT 0x20. FUniqueObjectGuid is a bare FGuid (alignof 4) so there is no pad after the tag,
// and 5.3 deleted the tag outright.
// ============================================================
bool IsLazyObjectArrayType(const std::string& innerTypeName) {
    return innerTypeName == "LazyObjectProperty";
}

// ============================================================
// ReadLazyObjectArrayElements — read TLazyObjectPtr elements.
// Display value is the formatted FGuid; when the lazy ptr is currently
// resolved, the embedded FWeakObjectPtr yields a live UObject*.
// ============================================================
ReadArrayResult ReadLazyObjectArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset, int32_t limit)
{
    ReadArrayResult result;
    result.ok = false;

    // ⛔ DO NOT force a constant here. A forced 0x20 — the FWeakObjectPtr(8)+Tag(4)+pad(4)+FGuid(16)
    // model — reads element 0 correctly while every index ≥1 drifts 4 bytes (≤5.2) or 8
    // (≥5.3), and LazyGuidOffset(0x20) computes 0x10, which PersistentPtrEnvelopeFor REJECTS, so
    // the `TLazyObjectPtr payload envelope measured` line cannot come from THIS path. Use the
    // envelope arithmetic the scalar path uses: it takes the envelope from a real ElementSize and
    // falls back to the version default on garbage.
    //
    // [A2-LAZY-LATCH-GUESS] ...but do not re-measure HERE. The callers hand in a size ValidateArrayElemSize already
    // derived from the engine's RAW ElementSize, measuring and latching it when it was real. Re-measuring the handed
    // size would latch a FALLBACK as "measured" whenever the raw value was garbage. Same arithmetic, no latch.
    const int lazyGuidOff = DynOff::PersistentPtrEnvelopeFor(elemSize, 0x10, 0x0C, DynOff::LAZYPTR_GUID,
                                                             g_cachedUEVersion);
    elemSize = lazyGuidOff + 0x10;   // envelope + sizeof(FGuid)

    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "TArray read failed";
        return result;
    }
    result.totalCount = arr.Count;

    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }

    if (offset < 0) offset = 0;
    if (offset >= arr.Count) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }
    int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);
    if (end - offset > kArrayElementsPerRequestCap) end = offset + kArrayElementsPerRequestCap;

    result.elements.reserve(end - offset);

    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;

        uintptr_t elemAddr = arr.Data + static_cast<int64_t>(i) * elemSize;

        // FGuid inside the TLazyObjectPtr (4 x uint32). NOT +0x10 — FUniqueObjectGuid
        // is a bare FGuid at alignof 4, so it sits at +0x0C on UE ≤ 5.2 and +0x08
        // from 5.3. See DynOff::LAZYPTR_GUID.
        const int guidOff = lazyGuidOff;
        // ONE guarded read of the whole FGuid, not four unchecked ones. An all-zero FGuid
        // is the LEGITIMATE value of an unset TLazyObjectPtr, so "print zeros
        // differently" is not available -- a faulted read and a genuinely-unset pointer
        // would produce the identical {00000000-...} string, and the fabricated one would
        // also count in readCount. The read's own answer is the only discriminator.
        // The four contiguous uint32s are the same bytes in the same order, so the
        // formatted output is unchanged on the success path.
        uint32_t guid[4] = {};
        const bool okGuid = Macht::ReadBytesSafe(elemAddr + guidOff, guid, sizeof(guid));
        if (!okGuid) {
            elem.value = "???";
            elem.hex = "????????????????????????????????";
            result.elements.push_back(std::move(elem));
            continue;
        }
        const uint32_t a = guid[0], b = guid[1], c = guid[2], d = guid[3];

        char guidStr[48];
        snprintf(guidStr, sizeof(guidStr), "{%08X-%08X-%08X-%08X}", a, b, c, d);

        // Hex: full 0x20 element bytes (cap header at 16)
        uint8_t headerBuf[16] = {};
        if (Macht::ReadBytesSafe(elemAddr, headerBuf, 16)) {
            std::string hex;
            hex.reserve(32);
            for (int bi = 0; bi < 16; ++bi) {
                char hx[3];
                snprintf(hx, sizeof(hx), "%02X", headerBuf[bi]);
                hex += hx;
            }
            elem.hex = std::move(hex);
        }

        // Resolve FWeakObjectPtr to UObject* if loaded
        int32_t objIdx = 0, serial = 0;
        if (Macht::ReadSafe(elemAddr, objIdx) && Macht::ReadSafe(elemAddr + 4, serial)) {
            uintptr_t resolved = ResolveWeakObjectPtr(objIdx, serial);
            if (resolved) {
                elem.ptrAddr = resolved;
                elem.ptrName = GetName(resolved);
                uintptr_t cls = GetClass(resolved);
                if (cls) elem.ptrClassName = GetName(cls);
            }
        }

        // Display: GUID + resolved name when loaded
        if (elem.ptrAddr && !elem.ptrName.empty()) {
            elem.value = std::string(guidStr) + " " + elem.ptrName;
            if (!elem.ptrClassName.empty())
                elem.value += " (" + elem.ptrClassName + ")";
            elem.value += WeakTargetGarbageTag(elem.ptrAddr, objIdx);   // [VND583-06]
        } else {
            elem.value = guidStr;
        }

        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// IsInterfaceArrayType — TScriptInterface arrays.
// Element layout: FScriptInterface = { UObject* +0x00, void* +0x08 } = 16
// ============================================================
bool IsInterfaceArrayType(const std::string& innerTypeName) {
    return innerTypeName == "InterfaceProperty";
}

// ============================================================
// ReadInterfaceArrayElements — read TScriptInterface elements.
// Each element exposes the underlying UObject* directly — same display
// shape as ReadPointerArrayElements so CE XML / CSX export can treat it identically.
// ============================================================
ReadArrayResult ReadInterfaceArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset, int32_t limit)
{
    ReadArrayResult result;
    result.ok = false;

    // FScriptInterface is fixed 16 bytes
    elemSize = 16;

    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "TArray read failed";
        return result;
    }
    result.totalCount = arr.Count;

    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }

    if (offset < 0) offset = 0;
    if (offset >= arr.Count) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }
    int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);
    if (end - offset > kArrayElementsPerRequestCap) end = offset + kArrayElementsPerRequestCap;

    result.elements.reserve(end - offset);

    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;

        uintptr_t elemAddr = arr.Data + static_cast<int64_t>(i) * elemSize;

        uintptr_t objPtr = 0;
        uintptr_t ifacePtr = 0;
        bool okObj = Macht::ReadSafe(elemAddr,     objPtr);
        bool okIfc = Macht::ReadSafe(elemAddr + 8, ifacePtr);
        if (!okObj || !okIfc) {
            elem.value = "???";
            elem.hex = "????????????????????????????????";
            result.elements.push_back(std::move(elem));
            continue;
        }

        char hexBuf[40];
        snprintf(hexBuf, sizeof(hexBuf), "%016llX%016llX",
            static_cast<unsigned long long>(objPtr),
            static_cast<unsigned long long>(ifacePtr));
        elem.hex = hexBuf;
        elem.ptrAddr = objPtr;

        if (objPtr) {
            elem.ptrName = GetName(objPtr);
            uintptr_t cls = GetClass(objPtr);
            if (cls) {
                elem.ptrClassName = GetName(cls);
            }

            if (!elem.ptrName.empty()) {
                elem.value = elem.ptrName;
                if (!elem.ptrClassName.empty())
                    elem.value += " (" + elem.ptrClassName + ")";
            } else {
                char ptrHex[20];
                snprintf(ptrHex, sizeof(ptrHex), "%016llX",
                    static_cast<unsigned long long>(objPtr));
                elem.value = ptrHex;
            }
        } else {
            elem.value = "null";
        }

        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// IsDelegateArrayType — TArray<FScriptDelegate>.
// Element layout: { FWeakObjectPtr(8B) + FName(8B|16B) } = 16 or 24
// ============================================================
bool IsDelegateArrayType(const std::string& innerTypeName) {
    return innerTypeName == "DelegateProperty";
}

int32_t DelegateArrayElemPad(int32_t elemSize) {
    // The element is the STANDALONE unicast type, TScriptDelegate<FNotThreadSafeDelegateMode> -- padded on a checked
    // build, unlike a multicast's invocation-list elements (Grimoire.h: two types, one spelling). The same rule
    // ReadDelegateArrayElements accepts a size by, so the published pad and the elements the reader read cannot
    // disagree. A size that matches neither (-1) publishes 0: the reader refused those elements, and the field's value
    // says so.
    const int32_t pad = DynOff::DelegatePadFromElementSize(elemSize, 8 + DynOff::SizeofFName());
    return pad < 0 ? 0 : pad;
}

// ============================================================
// ReadDelegateArrayElements — read FScriptDelegate elements.
// Each element exposes the bound UObject* + FName (function), and the
// ptrAddr is set so CE XML / Live Walker can drill into the target.
// ============================================================
ReadArrayResult ReadDelegateArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset, int32_t limit)
{
    ReadArrayResult result;
    result.ok = false;

    // ⛔ A [D4B-DELEGATEPAD] site too.
    // A TArray<FScriptDelegate>'s elements are the STANDALONE unicast type,
    // `TScriptDelegate<FNotThreadSafeDelegateMode>`, which DOES carry UE 5.3+'s 8-byte access
    // detector on a checked build -- unlike a multicast's invocation-list elements, which are
    // the `...NotChecked...` variant and never do. Our comments call both "FScriptDelegate";
    // Grimoire.h carries the ⚠ about it, and this function is what that ⚠ was written for.
    //
    // ⚠ The stride comes from `elemSize`, the engine's own answer, never from the local
    // `8 + fnameSize`: that is the unpadded size, so on a checked build element [0] would read
    // correctly and every index >= 1 drift 8 bytes further.
    int fnameSize = DynOff::SizeofFName();
    const int32_t kSdBase = 8 + fnameSize;      // FWeakObjectPtr + FName, no detector
    const int32_t pad = DynOff::DelegatePadFromElementSize(elemSize, kSdBase);
    if (pad < 0) {
        // Refuse rather than fall back. A wrong stride does not fail loudly -- it publishes
        // confident "Target::Function" strings read from the middle of the previous element.
        result.error = "unexpected FScriptDelegate element size " + std::to_string(elemSize);
        Sein::Warn("WALK", "ReadDelegateArrayElements: ElementSize=%d is neither %d nor %d "
                           "(+detector) -- refusing to guess a stride", elemSize, kSdBase,
                   DynOff::DelegatePaddedSize(kSdBase));
        return result;
    }
    // The engine's own size, now that the rule recognised it: kSdBase + pad is 28 with a 12-byte FName, where the
    // element is 32 (the detector's alignment), and every index >= 1 would drift.
    const int32_t stride = elemSize;

    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "TArray read failed";
        return result;
    }
    result.totalCount = arr.Count;

    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }

    if (offset < 0) offset = 0;
    if (offset >= arr.Count) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }
    int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);
    if (end - offset > kArrayElementsPerRequestCap) end = offset + kArrayElementsPerRequestCap;

    result.elements.reserve(end - offset);

    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;

        // The payload starts behind the access detector on a checked build.
        const uintptr_t elemStart = arr.Data + static_cast<int64_t>(i) * stride;
        uintptr_t elemAddr = elemStart + pad;

        // Hex of the whole element the row names, detector and alignment tail included, with a space where the
        // detector ends.
        std::vector<uint8_t> rawBuf(static_cast<size_t>(stride), 0);
        if (Macht::ReadBytesSafe(elemStart, rawBuf.data(), stride))
            elem.hex = DynOff::DelegateHex(rawBuf.data(), stride, pad);

        // Resolve target via FWeakObjectPtr. ⛔ BOTH RETURNS ARE LOAD-BEARING: on a faulted
        // read objIdx/serial stay 0, the weak pointer resolves to null, and the element is
        // published as the affirmative "(unbound)" over memory nobody could read.
        int32_t objIdx = 0, serial = 0;
        const bool okIdx    = Macht::ReadSafe(elemAddr,     objIdx);
        const bool okSerial = Macht::ReadSafe(elemAddr + 4, serial);
        if (!okIdx || !okSerial) {
            elem.value = "???";
            result.elements.push_back(std::move(elem));
            continue;
        }
        uintptr_t target = ResolveWeakObjectPtr(objIdx, serial);

        std::string funcName = ReadFName(elemAddr + 8);

        if (target) {
            elem.ptrAddr = target;
            elem.ptrName = GetName(target);
            uintptr_t cls = GetClass(target);
            if (cls) elem.ptrClassName = GetName(cls);
        }

        // Display: "TargetName::FunctionName"
        //
        // ⛔ "(stale)" IS AN AFFIRMATIVE CLAIM -- it says a target WAS bound and has since been
        // collected. An element that was never bound must not make it: an untouched
        // `FScriptDelegate` has `Object = {0, 0}` and `FunctionName = NAME_None`, and
        // `ReadFName` resolves index 0 to the STRING "None" -- which is not empty, so a bare
        // `!funcName.empty()` test would claim `(stale)::None` for a slot nothing had ever
        // touched.
        elem.value = DescribeDelegateBinding(target, elem.ptrName, objIdx, serial, funcName);   // [R7-B-04]

        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// IsMulticastDelegateArrayType — TArray<FMulticastScriptDelegate>.
// Each element is itself a TArray<FScriptDelegate> header (16 bytes).
// We can show binding count + a short preview of target::function names,
// but cannot drill further (each element would need its own container view).
// ============================================================
bool IsMulticastDelegateArrayType(const std::string& innerTypeName) {
    return innerTypeName == "MulticastDelegateProperty"
        || innerTypeName == "MulticastInlineDelegateProperty";
}

ReadArrayResult ReadMulticastDelegateArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset, int32_t limit)
{
    ReadArrayResult result;
    result.ok = false;

    // Each element is one FMulticastScriptDelegate. Its payload is a bare
    // TArray<FScriptDelegate> header -- but in a CHECKED build (Development/Debug/DebugGame,
    // UE 5.3+) an 8-byte access detector sits in FRONT of it, so the element is 24 bytes and
    // the header starts at +8. DynOff::kDelegateDetectorPad carries the full story.
    //
    // ⛔ `elemSize` is the engine's own ElementSize and it is authoritative -- never a
    // hard-coded 16. At the wrong stride element [0] still reads correctly and every
    // index >= 1 drifts; an array whose elements are all empty cannot show it, since a
    // right-stride and a wrong-stride read of zeros produce the same "(0 bindings)".
    constexpr int32_t kMcdBaseSize = 16;   // TArray<FScriptDelegate> header, FName-independent
    const int32_t pad = DynOff::DelegatePadFromElementSize(elemSize, kMcdBaseSize);
    if (pad < 0) {
        // Refuse rather than fall back to 16. A wrong stride does not fail loudly -- it
        // publishes confident "(N bindings)" strings read from the middle of the previous
        // element. Leaving `elements` empty costs the inline preview; the field still
        // reports its real count and size.
        result.error = "unexpected multicast element size " + std::to_string(elemSize);
        Sein::Warn("WALK", "ReadMulticastDelegateArrayElements: ElementSize=%d is neither %d "
                           "nor %d (+detector) -- refusing to guess a stride",
                   elemSize, kMcdBaseSize, DynOff::DelegatePaddedSize(kMcdBaseSize));
        return result;
    }
    const int32_t stride = elemSize;   // the engine's own size, as ReadDelegateArrayElements steps
    int fnameSize = DynOff::SizeofFName();
    // The invocation list's ELEMENTS are the never-padded unicast type -- see the ⚠ in
    // Grimoire.h. This one must NOT gain `pad`.
    int32_t innerStride = 8 + fnameSize;

    Macht::TArrayView arr;
    if (!Macht::ReadTArray(instanceAddr + fieldOffset, arr)) {
        result.error = "TArray read failed";
        return result;
    }
    result.totalCount = arr.Count;

    if (arr.Count <= 0 || !arr.Data) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }

    if (offset < 0) offset = 0;
    if (offset >= arr.Count) {
        result.ok = true;
        result.readCount = 0;
        return result;
    }
    int32_t end = Grimoire::PageEnd(offset, limit, arr.Count);
    if (end - offset > kArrayElementsPerRequestCap) end = offset + kArrayElementsPerRequestCap;

    result.elements.reserve(end - offset);

    for (int32_t i = offset; i < end; ++i) {
        LiveFieldValue::ArrayElement elem;
        elem.index = i;

        uintptr_t elemAddr = arr.Data + static_cast<int64_t>(i) * stride;
        // The TArray header sits behind the access detector in a checked build.
        uintptr_t listAddr = elemAddr + pad;

        // Read inner TArray<FScriptDelegate> header { Data*, Count, Max }
        uintptr_t innerData = 0;
        int32_t   innerCount = 0;
        const bool okData  = Macht::ReadSafe(listAddr,     innerData);
        const bool okCount = Macht::ReadSafe(listAddr + 8, innerCount);
        if (!okData || !okCount) {
            // UNREAD is not "(0 bindings)". Both reads fail together when the TArray's
            // Data buffer has been freed -- and Macht::ReadTArray (Macht.h)
            // validates only Count and Max, never probing Data, so a garbage pointer
            // reaches this loop intact. Publishing the affirmative "(0 bindings)" for it
            // would tell the UI and the CE exporters that a delegate provably HAS no
            // subscribers, over memory nobody could read. "???" is this file's unread
            // value sentinel, as in ReadInterfaceArrayElements; the hex sentinel takes the
            // element's own shape (DelegateHex), detector included, like a read element's.
            elem.value = "???";
            elem.hex = DynOff::DelegateHex(nullptr, stride, pad);
            result.elements.push_back(std::move(elem));
            continue;
        }
        // ⛔ Never clamp an implausible Num to zero. It does not mean "no subscribers"; it
        // means THIS IS NOT THE STRUCTURE I THINK IT IS, and clamping it to zero
        // republishes that as the affirmative "(0 bindings)". ⚠ A Num read at the wrong
        // offset lands far above the ceiling, so a clamp here would swallow that symptom
        // and print "(0 bindings)" over a bound delegate.
        if (innerCount < 0 || innerCount > Aura::kMaxPlausibleInvocationListNum) {
            Sein::Warn("WALK", "ReadMulticastDelegateArrayElements: implausible inner Num=%d "
                               "at 0x%llX — reporting UNREADABLE, not zero bindings",
                       innerCount, static_cast<unsigned long long>(listAddr));
            elem.value = "???";
            elem.hex = DynOff::DelegateHex(nullptr, stride, pad);
            result.elements.push_back(std::move(elem));
            continue;
        }

        // Hex: the whole element the row names (its address, its size), the detector set off by a space so the
        // TArray header the value came from still reads as one unit. The unread sentinels above share its shape.
        std::vector<uint8_t> elemBuf(static_cast<size_t>(stride), 0);
        if (Macht::ReadBytesSafe(elemAddr, elemBuf.data(), stride))
            elem.hex = DynOff::DelegateHex(elemBuf.data(), stride, pad);

        // Build display: "(N bindings) [Target1::Fn1, Target2::Fn2, ...]"
        std::string display;
        if (innerCount == 0 || !innerData) {
            display = "(0 bindings)";
        } else {
            display = "(" + std::to_string(innerCount)
                + " binding" + (innerCount > 1 ? "s" : "") + ")";

            int previewCount = (std::min)(innerCount, 4);
            std::vector<std::string> bindings;
            bindings.reserve(previewCount);
            for (int j = 0; j < previewCount; ++j) {
                uintptr_t bindAddr = innerData + static_cast<int64_t>(j) * innerStride;
                int32_t bobjIdx = 0, bserial = 0;
                if (!Macht::ReadSafe(bindAddr,     bobjIdx)) continue;
                if (!Macht::ReadSafe(bindAddr + 4, bserial)) continue;
                uintptr_t btarget = ResolveWeakObjectPtr(bobjIdx, bserial);
                std::string bfunc = ReadFName(bindAddr + 8);

                // ⚠ Only NAMED bindings go into the preview, and "named" is the shared
                // test, so an untouched slot (FunctionName == NAME_None, which reads back
                // as "None") is skipped instead of listed as "(stale)::None".
                std::string bdesc = DescribeDelegateBinding(
                    btarget, btarget ? GetName(btarget) : std::string(),
                    bobjIdx, bserial, bfunc);   // [R7-B-04]
                if (IsNamedDelegateBinding(bdesc)) bindings.push_back(std::move(bdesc));
            }

            if (!bindings.empty()) {
                display += " [";
                for (size_t k = 0; k < bindings.size(); ++k) {
                    if (k > 0) display += ", ";
                    display += bindings[k];
                }
                if (innerCount > previewCount) display += ", ...";
                display += "]";
            }
        }

        elem.value = std::move(display);

        result.elements.push_back(std::move(elem));
    }

    result.ok = true;
    result.readCount = static_cast<int32_t>(result.elements.size());
    return result;
}

// ============================================================
// CorrectSubclassOffsets — calibration of FSTRUCTPROP_STRUCT and
// related subclass extension offsets, once per family epoch.
//
// The derivation formula (Offset_Internal + 0x2C) may be wrong for
// newer UE versions (e.g., UE5.7 uses +0x30). We calibrate by probing
// a known StructProperty FField for the UScriptStruct* pointer.
// If a non-zero delta is found, all subclass offsets are updated.
// ============================================================
static void CorrectSubclassOffsets(const std::vector<FieldInfo>& fields) {
    // Fast path: calibrated for the current family. [DYNOFF-LATCH-STALE] The latch alone, not the slot proof as well:
    // this function files the proof at the same epoch as the latch, so a fast path that also took the proof would make
    // the latch decide nothing. After WalkInstance's own correction the latch is stale and this probes once more: on one
    // engine the struct is then IN the new slot, so it latches there without moving anything.
    if (IsSubclassCalibrated()) return;

    // Slow path: serialize calibration so the parallel GObjects walkers can't
    // race on the DynOff:: writes below. Double-checked under the lock.
    const DynOff::FamilyWriteLock lk;
    if (IsSubclassCalibrated()) return;
    // [FRIEREN-PROBE-OVERRUN] A UProperty family is derived from the measured layout ([UPROP-SUBCLASS-SLOT]) and is
    // never moved here -- but it is CHECKED, never latched without looking, so a UE4 session can be proven too. Until
    // a struct is found in the slot the latch stays open, as it does for FProperty.
    const bool uprop = !DynOff::bUseFProperty;
    const uint32_t epoch = DynOff::g_propertyFamilyEpoch.load(std::memory_order_acquire);

    static const int kProbeDeltas[] = { 0, 4, -4, 8, -8, 0xC, -0xC };
    for (const auto& fi : fields) {
        if (fi.TypeName != "StructProperty") continue;

        for (int delta : kProbeDeltas) {
            if (uprop && delta != 0) break;
            int tryOff = DynOff::FSTRUCTPROP_STRUCT + delta;
            if (tryOff < 0) continue;
            uintptr_t candidate = 0;
            if (!Macht::ReadSafe(fi.Address + tryOff, candidate) || !candidate) continue;
            // Validate: must be a UScriptStruct with a readable ASCII name. [STRUCTPROBE-ANY-NAME] The name alone
            // accepts any named object -- and at delta 0 it would LATCH the wrong family for the session.
            if (!IsScriptStructObject(candidate)) continue;
            std::string sname = GetName(candidate);
            if (!Utf8Helpers::IsPlausibleNameStart(sname)) continue;

            if (delta != 0) {
                int corrected = DynOff::FSTRUCTPROP_STRUCT + delta;
                Sein::Info("WALK", "CorrectSubclassOffsets: delta=%d, FSTRUCTPROP 0x%X -> 0x%X (validated with '%s' -> '%s')",
                    delta, static_cast<int>(DynOff::FSTRUCTPROP_STRUCT), corrected, fi.Name.c_str(), sname.c_str());
                // A writer of the sizeof(FProperty) family too — one expression, so it
                // cannot drift from Genau's. Note FARRAYPROP_INNER may legitimately
                // differ later (UE5.3+ puts EArrayPropertyFlags before Inner); the helper only
                // sets the shared STARTING point, and the ArrayProperty probe further down
                // this file re-probes it with delta=8. That probe deliberately writes that one
                // member alone, through DynOff::SetArrayInner, for exactly that reason.
                DynOff::ApplyPropertyFamily(DynOff::PropertyFamilyAtBase(corrected), lk);
                // The corrected family's epoch, read after the move.
                const uint32_t moved = DynOff::g_propertyFamilyEpoch.load(std::memory_order_acquire);
                MarkSubclassSlotConfirmed(moved);
                LatchSubclassCalibration(moved);
            } else {
                MarkSubclassSlotConfirmed(epoch);
                LatchSubclassCalibration(epoch);
            }
            return;
        }
        // This StructProperty probe failed — try next one
    }
    // No StructProperty found in this class; will retry on next WalkInstance call
}

// ============================================================
// Guess What — Gap detection + heuristic type guessing
// ============================================================

// Format name for guessed fields: "?0xCC_ptr", "?0xD0_float", etc.
static std::string FormatGuessedName(int32_t offset, const char* hint) {
    char buf[32];
    snprintf(buf, sizeof(buf), "?0x%X_%s", offset, hint);
    return buf;
}

// Pointer validation: address in userspace range AND target is readable
static bool IsLikelyPointer(uint64_t val) {
    if (!Grimoire::IsUserspacePointer(val)) return false;
    uint8_t probe = 0;
    return Macht::ReadSafe(static_cast<uintptr_t>(val), probe);
}

// "Clean" float: fractional part is exactly .0 or .5 (common in game data)
static bool IsCleanFloat(float fVal) {
    float absVal = fVal < 0 ? -fVal : fVal;
    if (absVal > 1e8f) return false; // avoid int overflow in cast
    float frac = absVal - static_cast<float>(static_cast<int>(absVal));
    return frac == 0.0f || frac == 0.5f;
}

// Float validation: improved IEEE 754 check.
// Key improvement over CE: prefer int32 over float for small integer values.
// Returns 0 = not float, 1 = normal confidence (Float?), 2 = high confidence (Float)
static int IsLikelyFloat(float fVal, int32_t iVal) {
    if (fVal == 0.0f) return 0;

    uint32_t bits = 0;
    memcpy(&bits, &fVal, 4);
    uint32_t exponent = (bits >> 23) & 0xFF;

    // Exponent 0 = denormalized, 255 = Inf/NaN — reject
    if (exponent == 0 || exponent == 255) return 0;

    // Exponent range [100, 170] covers ~1e-8 to ~1e13
    if (exponent < 100 || exponent > 170) return 0;

    float absVal = fVal < 0 ? -fVal : fVal;

    // High confidence: clean float (.0 or .5) in reasonable game range
    if (IsCleanFloat(fVal) && absVal <= 1000.0f) return 2;

    // If int interpretation is "human readable", prefer int
    bool humanInt = (iVal >= -10000 && iVal <= 10000) || (iVal != 0 && iVal % 100 == 0);
    if (humanInt) return 0;

    // Normal confidence: magnitude in [0.001, 1e6]
    if (absVal >= 0.001f && absVal <= 1e6f) return 1;

    return 0;
}

// Double validation: similar to float but for 8-byte values.
// Returns 0 = not double, 1 = normal (Double?), 2 = high confidence (Double)
static int IsLikelyDouble(double dVal) {
    if (dVal == 0.0) return 0;

    uint64_t bits = 0;
    memcpy(&bits, &dVal, 8);
    uint64_t exponent = (bits >> 52) & 0x7FF;

    if (exponent == 0 || exponent == 2047) return 0;

    // Bias 1023. Range [950, 1100] covers ~1e-22 to ~1e23
    if (exponent < 950 || exponent > 1100) return 0;

    double absVal = dVal < 0 ? -dVal : dVal;

    // High confidence: clean (.0 or .5) in reasonable range
    if (absVal <= 1e8 && absVal <= 1000.0) {
        double frac = absVal - static_cast<double>(static_cast<int64_t>(absVal));
        if (frac == 0.0 || frac == 0.5) return 2;
    }

    // Check if same bytes as int64 are small — prefer int
    int64_t iVal = 0;
    memcpy(&iVal, &dVal, 8);
    if (iVal >= -10000 && iVal <= 10000) return 0;

    // Normal-confidence magnitude band. Kept WIDER than float's [0.001, 1e6]
    // because doubles exist precisely to hold values beyond float precision
    // (e.g. UE5 LWC large world coordinates), but capped at 1e9: random 8-byte
    // patterns that land above it as a double would be flagged "Double?" as
    // noise. 1e9 keeps realistic large-world doubles while cutting that garbage tail.
    if (absVal >= 0.001 && absVal <= 1e9) return 1;

    return 0;
}

// Guess types for a gap region and append results to outFields.
// Declared in Ubel.h (non-static) so the Native-C value scan can reuse it.
void GuessGapTypes(uintptr_t baseAddr, int32_t gapStart, int32_t gapEnd,
                   std::vector<LiveFieldValue>& outFields)
{
    // Perf: read the WHOLE gap once into a reused buffer, then guess in-buffer,
    // instead of one SEH read per position PLUS a per-BYTE SEH read in the
    // zero-run probe — this runs over every hole of every object during a Native-C
    // snapshot, which can be hundreds of thousands of objects. On a faulting bulk
    // read (e.g. a gap straddling an unmapped tail) or an over-large gap, `gb`
    // stays null and the helpers fall back to the per-read SEH path, which yields
    // the same guesses: only the source of the bytes differs.
    const int32_t gapLen = gapEnd - gapStart;
    if (gapLen <= 0) return;
    // Hard safety bound, independent of any caller: a single object's gap can
    // never legitimately exceed the gap-fill work cap.
    // A larger gapLen means the caller fed a garbage size — refuse it rather
    // than walk it one byte at a time (each faulting read is a costly SEH). This
    // guards EVERY caller (WalkInstance gap-fill + Aura Native-C scan).
    if (gapLen > kMaxGapFillBytes) {
        Sein::Warn("WALK:guess",
            "GuessGapTypes: gap [0x%X,0x%X) len=%d exceeds sane bound, refusing",
            (unsigned)gapStart, (unsigned)gapEnd, gapLen);
        return;
    }
    static thread_local std::vector<uint8_t> s_gapBuf;
    const uint8_t* gb = nullptr;
    if (gapLen <= 0x10000) {
        s_gapBuf.resize(static_cast<size_t>(gapLen));
        if (Macht::ReadBytesSafe(baseAddr + gapStart, s_gapBuf.data(),
                                 static_cast<size_t>(gapLen)))
            gb = s_gapBuf.data();
    }
    auto readChunk = [&](int32_t at, uint8_t* dst, int32_t len) -> bool {
        if (gb) { std::memcpy(dst, gb + (at - gapStart), static_cast<size_t>(len)); return true; }
        return Macht::ReadBytesSafe(baseAddr + at, dst, len);
    };
    auto byteAt = [&](int32_t at, uint8_t& b) -> bool {
        if (gb) { b = gb[at - gapStart]; return true; }
        return Macht::ReadSafe<uint8_t>(baseAddr + at, b);
    };

    int32_t pos = gapStart;

    // Cancellation throttle: the slow path advances 1 byte per faulting SEH
    // read, so a wide gap over unmapped memory must stay abortable. Poll the
    // cooperative cancel flag (set by Fern's disconnect monitor / shutdown)
    // every ~1KB of progress and bail with partial guesses.
    uint32_t iterCount = 0;
    while (pos < gapEnd) {
        if ((++iterCount & 0x3FF) == 0 && Tot::Requested())
            return;
        int32_t remaining = gapEnd - pos;

        // Read up to 8 bytes for analysis (from the bulk buffer, or direct on fallback)
        uint8_t buf[8] = {};
        int32_t readLen = std::min(remaining, static_cast<int32_t>(8));
        if (!readChunk(pos, buf, readLen)) {
            pos++;
            continue;
        }

        // --- Priority 1: All-zeros check (padding) ---
        if (remaining >= 4 && (pos % 4) == 0) {
            bool allZero = true;
            for (int i = 0; i < readLen; i++) {
                if (buf[i] != 0) { allZero = false; break; }
            }
            if (allZero) {
                // Count consecutive zero bytes from pos, aligned to 4
                int32_t zeroRun = 0;
                for (int32_t probe = pos; probe < gapEnd && zeroRun < 256; probe++) {
                    uint8_t b = 0;
                    if (!byteAt(probe, b) || b != 0) break;
                    zeroRun++;
                }
                if (zeroRun >= 4) {
                    zeroRun = zeroRun & ~3; // align to 4-byte
                    // [GUESS-ZERO-RUN-2026-12-23] A round double's low half is zero (1.0, 88.0), so the zeros before
                    // one run into it, and what is left reads as a float nobody stored (1.875, 3.34375). When the
                    // slot the run ends in is such a double, the slot is left whole. A half that is a round number
                    // as a float (1, 2.5) stays one: there a real float is what is nearly always found.
                    const int32_t end = pos + zeroRun, slot = end & ~7;
                    if (slot < end && slot > pos && slot + 8 <= gapEnd) {
                        double d = 0;
                        float  f = 0;
                        int32_t i = 0;
                        if (readChunk(slot, reinterpret_cast<uint8_t*>(&d), 8)) {
                            memcpy(&f, reinterpret_cast<const uint8_t*>(&d) + 4, 4);
                            memcpy(&i, &f, 4);
                            if (IsLikelyDouble(d) == 2 && IsLikelyFloat(f, i) != 2) zeroRun = slot - pos;
                        }
                    }
                    LiveFieldValue fv;
                    fv.name = FormatGuessedName(pos, "padding");
                    fv.typeName = "Padding";
                    fv.offset = pos;
                    fv.size = zeroRun;
                    fv.hexValue = std::string(std::min(zeroRun * 2, 32), '0');
                    if (zeroRun > 16) fv.hexValue += "...";
                    fv.guessed = true;
                    outFields.push_back(std::move(fv));
                    pos += zeroRun;
                    continue;
                }
            }
        }

        // --- Priority 2: Pointer (8 bytes, 8-byte aligned) ---
        if (remaining >= 8 && (pos % 8) == 0) {
            uint64_t val = 0;
            memcpy(&val, buf, 8);
            if (val != 0 && IsLikelyPointer(val)) {
                LiveFieldValue fv;
                fv.name = FormatGuessedName(pos, "ptr");
                fv.typeName = "Pointer?";
                fv.offset = pos;
                fv.size = 8;
                char hexBuf[20];
                snprintf(hexBuf, sizeof(hexBuf), "%016llX",
                    static_cast<unsigned long long>(val));
                fv.hexValue = hexBuf;
                char addrBuf[24];
                snprintf(addrBuf, sizeof(addrBuf), "0x%llX",
                    static_cast<unsigned long long>(val));
                fv.typedValue = addrBuf;
                fv.guessed = true;
                outFields.push_back(std::move(fv));
                pos += 8;
                continue;
            }
        }

        // --- Priority 3: Float (4 bytes, 4-byte aligned) ---
        if (remaining >= 4 && (pos % 4) == 0) {
            float fVal = 0;
            int32_t iVal = 0;
            memcpy(&fVal, buf, 4);
            memcpy(&iVal, buf, 4);

            int floatConf = IsLikelyFloat(fVal, iVal);
            if (floatConf > 0) {
                LiveFieldValue fv;
                fv.name = FormatGuessedName(pos, "float");
                fv.typeName = (floatConf == 2) ? "Float" : "Float?";
                fv.offset = pos;
                fv.size = 4;
                char hexBuf[12];
                snprintf(hexBuf, sizeof(hexBuf), "%02X%02X%02X%02X",
                    buf[0], buf[1], buf[2], buf[3]);
                fv.hexValue = hexBuf;
                char valBuf[64];
                snprintf(valBuf, sizeof(valBuf), "%.6g", fVal);
                fv.typedValue = valBuf;
                fv.guessed = true;
                outFields.push_back(std::move(fv));
                pos += 4;
                continue;
            }
        }

        // --- Priority 4: Double (8 bytes, 8-byte aligned, only if not pointer) ---
        if (remaining >= 8 && (pos % 8) == 0) {
            double dVal = 0;
            memcpy(&dVal, buf, 8);
            int dblConf = IsLikelyDouble(dVal);

            // Float/double aliasing guard ("prefer the integer reading first").
            // An 8-aligned slot whose LOW 4 bytes are exactly zero is
            // byte-identical to [int32 0 / padding][float at +4]. A real double
            // almost never has its low 32 mantissa bits all zero UNLESS it is a
            // deliberately clean whole/.5 value (100.0, 12.5, …). So when the low
            // half is zero AND the double is NOT such a clean value (e.g. 0.875,
            // 0.25), drop the double: the int32 0 IS the "integer" reading, so we
            // let Int32(+0) emit it and the next position surface the real float
            // — instead of swallowing all 8 bytes as a noisy "Double?". (UE
            // gameplay data is float-dominated; standalone doubles are rare
            // outside UE5 LWC large coords, which have nonzero low bytes anyway.)
            // High-confidence clean doubles (dblConf==2) are never touched.
            if (dblConf == 1) {
                bool lowHalfZero =
                    (buf[0] == 0 && buf[1] == 0 && buf[2] == 0 && buf[3] == 0);
                // dVal is bounded by IsLikelyDouble's accepted band here, so the
                // int64 cast for the fractional test cannot overflow.
                double da = dVal < 0 ? -dVal : dVal;
                double dfrac = da - static_cast<double>(static_cast<int64_t>(da));
                bool cleanValue = (dfrac == 0.0 || dfrac == 0.5);
                if (lowHalfZero && !cleanValue)
                    dblConf = 0;   // fall through to Int32(+0), then Float(+4)
            }

            if (dblConf > 0) {
                LiveFieldValue fv;
                fv.name = FormatGuessedName(pos, "double");
                fv.typeName = (dblConf == 2) ? "Double" : "Double?";
                fv.offset = pos;
                fv.size = 8;
                char hexBuf[20];
                for (int i = 0; i < 8; i++)
                    snprintf(hexBuf + i * 2, 3, "%02X", buf[i]);
                fv.hexValue = hexBuf;
                char valBuf[80];
                snprintf(valBuf, sizeof(valBuf), "%.10g", dVal);
                fv.typedValue = valBuf;
                fv.guessed = true;
                outFields.push_back(std::move(fv));
                pos += 8;
                continue;
            }
        }

        // --- Priority 5: Int32 (4 bytes, 4-byte aligned) ---
        if (remaining >= 4 && (pos % 4) == 0) {
            int32_t val = 0;
            memcpy(&val, buf, 4);
            LiveFieldValue fv;
            fv.name = FormatGuessedName(pos, "i32");
            fv.typeName = "Int32?";
            fv.offset = pos;
            fv.size = 4;
            char hexBuf[12];
            snprintf(hexBuf, sizeof(hexBuf), "%02X%02X%02X%02X",
                buf[0], buf[1], buf[2], buf[3]);
            fv.hexValue = hexBuf;
            fv.typedValue = std::to_string(val);
            fv.guessed = true;
            outFields.push_back(std::move(fv));
            pos += 4;
            continue;
        }

        // --- Priority 6: Int16 (2 bytes, 2-byte aligned) ---
        if (remaining >= 2 && (pos % 2) == 0) {
            int16_t val = 0;
            memcpy(&val, buf, 2);
            LiveFieldValue fv;
            fv.name = FormatGuessedName(pos, "i16");
            fv.typeName = "Int16?";
            fv.offset = pos;
            fv.size = 2;
            char hexBuf[6];
            snprintf(hexBuf, sizeof(hexBuf), "%02X%02X", buf[0], buf[1]);
            fv.hexValue = hexBuf;
            fv.typedValue = std::to_string(val);
            fv.guessed = true;
            outFields.push_back(std::move(fv));
            pos += 2;
            continue;
        }

        // --- Priority 7: Byte (1 byte, fallback) ---
        {
            LiveFieldValue fv;
            fv.name = FormatGuessedName(pos, "byte");
            fv.typeName = "Byte?";
            fv.offset = pos;
            fv.size = 1;
            char hexBuf[4];
            snprintf(hexBuf, sizeof(hexBuf), "%02X", buf[0]);
            fv.hexValue = hexBuf;
            fv.typedValue = std::to_string(buf[0]);
            fv.guessed = true;
            outFields.push_back(std::move(fv));
            pos += 1;
        }
    }
}

// [LW-SUBSYSTEM-COLLECTION] The subsystem map of `instanceAddr` as a synthetic MapProperty row, laid out as the
// reflected TMap arm lays one out, inserted in offset order; its offset, or -1 when the instance has none. The row's
// name is the Locate step's field name without ".Value", which is what lets a crumb built from the step find it.
static int32_t AppendSubsystemMapRow(uintptr_t instanceAddr, uintptr_t classAddr, int32_t arrayLimit,
                                     std::vector<LiveFieldValue>& fields) {
    const int32_t off = Aura::SubsystemMapOffsetFor(instanceAddr, classAddr);
    if (off < 0) return -1;
    Macht::TSparseArrayView sa;
    std::vector<Aura::SubsystemSlot> slots;
    if (!Aura::ReadSubsystemMapSlots(instanceAddr, off, sa, slots)) return -1;

    static const std::string kKeyType = "ClassProperty";
    static const std::string kValueType = "ObjectProperty";
    constexpr int32_t kPtr = static_cast<int32_t>(sizeof(uintptr_t));
    LiveFieldValue fv;
    fv.name = Grimoire::SUBSYSTEM_MAP_FIELD;
    fv.typeName = "MapProperty";
    fv.offset = off;
    fv.size = DynOff::SPARSE_SET_ELEMENT_SIZE;
    fv.synthetic = true;
    fv.mapCount = (std::max)(0, sa.MaxIndex - sa.NumFreeIndices);
    fv.mapDataAddr = sa.Data;
    fv.mapKeyType = kKeyType;
    fv.mapValueType = kValueType;
    fv.mapKeySize = kPtr;
    fv.mapValueSize = kPtr;
    fv.mapValueOffset = Aura::SubsystemMapValueOffset();
    fv.mapStride = Aura::SubsystemMapPairStride();
    char header[48];
    snprintf(header, sizeof(header), "%016llX %08X %08X", static_cast<unsigned long long>(sa.Data), sa.MaxIndex,
             sa.NumFreeIndices);
    fv.hexValue = header;

    // In memory order, as the reflected arm prints a key's or value's bytes.
    const auto pointerHex = [](uintptr_t p) {
        uint8_t bytes[sizeof p];
        memcpy(bytes, &p, sizeof p);
        std::string hex;
        for (const uint8_t b : bytes) {
            char hx[3];
            snprintf(hx, sizeof(hx), "%02X", b);
            hex += hx;
        }
        return hex;
    };
    for (const Aura::SubsystemSlot& s : slots) {
        if (static_cast<int32_t>(fv.containerElements.size()) >= arrayLimit) break;
        LiveFieldValue::ContainerElement ce;
        ce.index = s.index;
        ce.key = PreferLayout(reinterpret_cast<const uint8_t*>(&s.key), kPtr, 0, kKeyType);
        ce.value = PreferLayout(reinterpret_cast<const uint8_t*>(&s.value), kPtr, 0, kValueType);
        ce.keyHex = pointerHex(s.key);
        ce.valueHex = pointerHex(s.value);
        ce.keyPtrAddr = s.key;
        ce.keyPtrName = GetName(s.key);
        if (const uintptr_t keyCls = GetClass(s.key)) ce.keyPtrClassName = GetName(keyCls);
        ce.valuePtrAddr = s.value;
        ce.valuePtrName = GetName(s.value);
        if (const uintptr_t valueCls = GetClass(s.value)) ce.valuePtrClassName = GetName(valueCls);
        fv.containerElements.push_back(std::move(ce));
    }

    const auto after = std::find_if(fields.begin(), fields.end(),
                                    [off](const LiveFieldValue& f) { return f.offset > off; });
    fields.insert(after, std::move(fv));
    return off;
}

// Struct-preview scalars (float/double) are formatted WITHOUT scientific notation
// for human-range magnitudes by FormatPreviewNumber (Ubel.h; pure, unit-pinned),
// shared with the reflected-struct preview so the two cannot drift apart.
// `%g` flips to scientific past a few digits (e.g. 18328.64 -> "1.833e+04"), which
// is unreadable in the Value column preview; the leaf drilldown uses %f. So: %f for
// the broad int32/int64-ish range with trailing zeros trimmed (2245.0000 -> "2245",
// 129.7000 -> "129.7"), falling back to %g only for truly huge/tiny values
// where a wall of digits would be worse.

// The rows of one fixed array's values become its one row, which is its first value and holds them all, "[0]" onwards.
static void FoldFixedArrays(std::vector<LiveFieldValue>& rows) {
    if (std::none_of(rows.begin(), rows.end(), [](const LiveFieldValue& r) { return r.fixedIndex >= 0; })) return;
    std::vector<LiveFieldValue> folded;
    folded.reserve(rows.size());
    for (LiveFieldValue& row : rows) {
        if (row.fixedIndex < 0) { folded.push_back(std::move(row)); continue; }
        if (row.fixedIndex == 0) folded.push_back(row);
        LiveFieldValue& array = folded.back();
        row.name += "[" + std::to_string(row.fixedIndex) + "]";
        row.fixedCount = 1;
        array.fixedElements.push_back(std::move(row));
    }
    rows = std::move(folded);
}

InstanceWalkResult WalkInstance(uintptr_t instanceAddr, uintptr_t classAddr, int32_t arrayLimit, int32_t previewLimit, bool fillGaps) {
    // Clamp arrayLimit to sane range [1, 16384]
    if (arrayLimit < 1) arrayLimit = 1;
    if (arrayLimit > 16384) arrayLimit = 16384;
    // Clamp previewLimit to sane range [0, 6]
    if (previewLimit < 0) previewLimit = 0;
    if (previewLimit > 6) previewLimit = 6;
    InstanceWalkResult result;
    result.addr = instanceAddr;

    if (!instanceAddr) return result;

    // Guard against already-freed objects: if the instance memory is no longer
    // committed/readable, bail out immediately. Without this, a walk on an
    // object that has since been destroyed (e.g. UMG Text widget refreshed
    // after removal) can follow recycled memory into garbage FField/FName
    // chains — ReadSafe catches AVs but infinite loops on valid-looking trash
    // still hang the pipe worker and the UI with it.
    if (!Macht::IsAddrReadable(instanceAddr, Grimoire::OFF_UOBJECT_CLASS + sizeof(uintptr_t))) {
        Sein::Warn("WALK:safe",
            "WalkInstance: instance 0x%llx not readable (freed?), skipping",
            (unsigned long long)instanceAddr);
        result.unreadable = true;   // [P1-WALK-UNREADABLE] say so on the wire, not only in the log
        return result;
    }

    const bool classPassed = classAddr != 0;
    if (!classAddr)
        classAddr = GetClass(instanceAddr);

    // [WALK-NULLCLASS-SILENT] A live UObject never has a null ClassPrivate. Said apart from isStale, whose wording claims
    // an implausible PropertiesSize, and from a "freed" claim: the Go box takes any address.
    if (!classPassed && !classAddr) {
        Sein::Warn("WALK:safe", "WalkInstance: 0x%llx has no UObject header (ClassPrivate is null) -- freed, or not an "
                                "object; nothing walked", (unsigned long long)instanceAddr);
        result.noHeader = true;
        return result;
    }

    result.classAddr = classAddr;
    result.className = classAddr ? GetName(classAddr) : "";

    // Detect whether instanceAddr is a real UObject or raw struct data
    // (e.g., struct element inside Map/Array/Set container).
    // A real UObject has a ClassPrivate at OFF_UOBJECT_CLASS that points to
    // a valid UClass with a resolvable FName. Raw struct data has arbitrary
    // bytes at that offset — reading GetName/GetOuter produces garbage.
    bool isRawStruct = false;
    if (classAddr) {
        uintptr_t testClass = 0;
        Macht::ReadSafe(instanceAddr + Grimoire::OFF_UOBJECT_CLASS, testClass);
        if (!testClass || !Grimoire::IsUserspacePointer(testClass)) {
            isRawStruct = true;
        } else {
            std::string testName = GetName(testClass);
            isRawStruct = testName.empty();
        }
    }

    if (isRawStruct) {
        // Raw struct data — use class name as display name, skip outer
        result.name = result.className;
    } else {
        result.name = GetName(instanceAddr);

        // Read OuterPrivate (only valid for real UObjects)
        uintptr_t outerAddr = GetOuter(instanceAddr);
        result.outerAddr = outerAddr;
        if (outerAddr) {
            result.outerName      = GetName(outerAddr);
            uintptr_t outerClass  = GetClass(outerAddr);
            result.outerClassName = outerClass ? GetName(outerClass) : "";
        }
    }

    // Detect class/struct definition objects — show their field definitions
    // instead of trying to read live instance data from the metaclass layout.
    // E.g., DataTable RowStruct (ObjectProperty) points to a UScriptStruct definition;
    // GetClass() returns the "ScriptStruct" metaclass, whose fields are empty/useless.
    // Instead, treat instanceAddr as the class definition and walk its own FField chain.
    if (IsEngineStructMetaName(result.className) || Aura::IsClassLikeMeta(result.className)) {
        result.isDefinition = true;
        const ClassInfo& ci = WalkClassEx(instanceAddr);
        if (!ci.Name.empty()) result.name = ci.Name;

        for (const auto& fi : ci.Fields) {
            LiveFieldValue fv;
            fv.name     = fi.Name;
            fv.typeName = fi.TypeName;
            fv.offset   = fi.Offset;
            fv.size     = fi.Size;

            // Definition view: show field metadata only — do NOT read values
            // from the definition object's memory.  The field offsets describe
            // the data layout for *instances* of this struct, not the
            // UScriptStruct/UClass C++ object itself (which has a completely
            // different memory layout).

            // Show extended type info for compound types
            if (!fi.structType.empty())
                fv.typedValue = fi.structType;
            else if (!fi.objClassName.empty())
                fv.typedValue = "\xE2\x86\x92 " + fi.objClassName;  // "→ ClassName"
            else if (!fi.enumName.empty())
                fv.typedValue = fi.enumName;

            result.fields.push_back(fv);
        }
        return result;
    }

    // Walk the class to get field layout (cached after first call)
    auto walkClassStart = std::chrono::steady_clock::now();
    bool classReadOk = true;
    ClassInfo ci = WalkClassImpl(classAddr, classReadOk);   // WalkClass, keeping the read-fault verdict
    auto walkClassEnd = std::chrono::steady_clock::now();

    // [WALK-NULLCLASS-SILENT] The sibling shape: a non-null but unmapped ClassPrivate. WalkClass's fault exit returns
    // PropertiesSize 0, which the gate below accepts, so it read as an empty class. Only a walk that resolved its own
    // class is judged: a raw-struct walk passes one, and its bytes were never a UObject header.
    if (!classPassed && !classReadOk) {
        Sein::Warn("WALK:safe", "WalkInstance: 0x%llx has no UObject header (ClassPrivate 0x%llx is unreadable) -- "
                                "freed, or not an object; nothing walked",
                   (unsigned long long)instanceAddr, (unsigned long long)classAddr);
        result.noHeader  = true;
        result.propsSize = 0;
        return result;
    }
    if (!classReadOk) {   // the class it was given: no layout to read the bytes by
        Sein::Warn("WALK:safe", "WalkInstance: the class 0x%llx given for 0x%llx is unreadable (stale?); nothing walked",
                   (unsigned long long)classAddr, (unsigned long long)instanceAddr);
        result.isStale = true;
        return result;
    }
    auto walkClassMs = std::chrono::duration_cast<std::chrono::milliseconds>(walkClassEnd - walkClassStart).count();

    result.propsSize = ci.PropertiesSize;

    // Stale/garbage gate: a real UStruct::PropertiesSize is bounded (see
    // kMaxPlausiblePropertiesSize). An implausible value means classAddr points at
    // recycled memory — the instance was freed and its slot reused while the
    // user was elsewhere (e.g. a long Snapshot/Class-Pivot pass), then Live
    // Walker re-walks the stale address on return. Bail BEFORE the gap-fill:
    // otherwise a bogus PropertiesSize becomes one giant gap to guess over on
    // the single-threaded pipe worker (and the UI waits on it). propsSize is zeroed so the UI's
    // "0 fields + propsSize>0" fill_gaps auto-retry never fires.
    if (!IsPlausiblePropertiesSize(ci.PropertiesSize)) {
        Sein::Warn("WALK:safe",
            "WalkInstance: instance 0x%llx class 0x%llx has implausible PropertiesSize=%d "
            "(stale/recycled object?), skipping field/gap walk",
            (unsigned long long)instanceAddr, (unsigned long long)classAddr, ci.PropertiesSize);
        result.isStale   = true;
        result.propsSize = 0;
        return result;
    }

    // Pre-pass: calibrate subclass extension offsets using StructProperty probe.
    // Must run BEFORE the main loop so ArrayProperty fields use corrected offsets.
    CorrectSubclassOffsets(ci.Fields);

    // Timing: track per-category time for performance diagnostics
    int64_t tObj = 0, tStruct = 0, tArray = 0, tScalar = 0;
    int nObj = 0, nStruct = 0, nArray = 0, nScalar = 0;
    auto loopStart = std::chrono::steady_clock::now();

    // Each value of a fixed array is read as a property of its own; FoldFixedArrays makes one row of them again.
    for (const FieldPlace& pl : FieldPlaces(ci, arrayLimit)) {
        FieldInfo moved;
        if (pl.Past()) { moved = *pl.field; moved.Offset = pl.offset; }
        const FieldInfo& fi = pl.Past() ? moved : *pl.field;
        auto fieldStart = std::chrono::steady_clock::now();

        // RAII timer guard: fires on scope exit (including `continue`)
        // so ALL field handlers are timed, not just the scalar fallthrough.
        struct FieldTimerGuard {
            const std::chrono::steady_clock::time_point& start;
            const FieldInfo& fi;
            int64_t& tObj; int64_t& tStruct; int64_t& tArray; int64_t& tScalar;
            int& nObj; int& nStruct; int& nArray; int& nScalar;
            const int one;   // 0 for a fixed array's value past its first: the counts are of properties
            ~FieldTimerGuard() {
                auto end = std::chrono::steady_clock::now();
                auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
                const auto& tn = fi.TypeName;
                if (tn == "ObjectProperty" || tn == "ClassProperty" || tn == "WeakObjectProperty" ||
                    tn == "SoftObjectProperty" || tn == "SoftClassProperty" ||
                    tn == "LazyObjectProperty" || tn == "InterfaceProperty")
                    { tObj += ms; nObj += one; }
                else if (tn == "StructProperty") { tStruct += ms; nStruct += one; }
                else if (tn == "ArrayProperty" || tn == "MapProperty" || tn == "SetProperty")
                    { tArray += ms; nArray += one; }
                else { tScalar += ms; nScalar += one; }
                if (ms > 500) {
                    Sein::Warn("WALK:perf", "Slow field '%s' (%s) took %lldms",
                        fi.Name.c_str(), tn.c_str(), static_cast<long long>(ms));
                }
            }
        } _fieldTimer{fieldStart, fi, tObj, tStruct, tArray, tScalar, nObj, nStruct, nArray, nScalar,
                      pl.Past() ? 0 : 1};

        LiveFieldValue fv;
        fv.name     = fi.Name;
        fv.typeName = fi.TypeName;
        fv.offset   = fi.Offset;
        fv.size     = fi.Size;
        fv.fixedIndex = pl.index;
        fv.fixedCount = pl.count;

        // Handle WeakObjectProperty: FWeakObjectPtr { int32 ObjectIndex, int32 SerialNumber }
        if (fi.TypeName == "WeakObjectProperty") {
            int32_t objIdx = 0, serial = 0;
            // [VND583-05] Both reads are load-bearing, as in the InterfaceProperty reader below: a
            // faulted read leaves 0, and {0, 0} would then be published -- and labelled -- as null.
            const bool okIdx    = Macht::ReadSafe(instanceAddr + fi.Offset, objIdx);
            const bool okSerial = Macht::ReadSafe(instanceAddr + fi.Offset + 4, serial);
            if (!okIdx || !okSerial) {
                fv.typedValue = DescribeUnreadableField("FWeakObjectPtr", fi.Offset);
                result.fields.push_back(std::move(fv));
                continue;
            }
            uintptr_t ptr = ResolveWeakObjectPtr(objIdx, serial);
            if (ptr) {
                fv.ptrValue = ptr;
                fv.ptrName = GetName(ptr);
                uintptr_t cls = GetClass(ptr);
                if (cls) {
                    fv.ptrClassName = GetName(cls);
                    fv.ptrClassAddr = cls;
                }
                // [VND583-06] A Garbage / PendingKill target still resolves: say so in the Value
                // column, which otherwise shows "Name (Class)" from ptrName.
                if (const char* tag = WeakTargetGarbageTag(ptr, objIdx); *tag)
                    fv.typedValue = fv.ptrName + (fv.ptrClassName.empty() ? std::string()
                                                                         : " (" + fv.ptrClassName + ")") + tag;
            } else {
                // [VND583-05] The same words as the three sibling weak readers (struct member,
                // array element, search preview): a live index whose serial no longer matches is a
                // DEAD reference, not a null one. Unlabelled, the Value column would show the raw
                // index+serial hex.
                fv.typedValue = UnresolvedWeakLabel(objIdx, serial);   // [VND583-08]
            }
            char buf[20];
            snprintf(buf, sizeof(buf), "%08X%08X", objIdx, serial);
            fv.hexValue = buf;
            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle ObjectProperty / ClassProperty: read pointer, resolve name/class
        // Always 8 bytes (pointer) — don't gate on fi.Size which can be garbage.
        if (fi.TypeName == "ObjectProperty" || fi.TypeName == "ClassProperty") {
            uintptr_t ptr = 0;
            fv.size = 8;
            // [WALK-UNREAD-SAID-EMPTY-2026-12-23] Here and in the arms below: a failed read leaves the zero the variable
            // started with, and that zero must not be published as null, "(none)", "(empty)" or a zero GUID.
            if (!Macht::ReadSafe(instanceAddr + fi.Offset, ptr)) {
                fv.typedValue = DescribeUnreadableField("object pointer", fi.Offset);
                result.fields.push_back(std::move(fv));
                continue;
            }
            if (ptr) {
                fv.ptrValue = ptr;
                fv.ptrName = GetName(ptr);
                fv.ptrClassName = "";
                uintptr_t ptrCls = GetClass(ptr);
                if (ptrCls) {
                    fv.ptrClassName = GetName(ptrCls);
                    fv.ptrClassAddr = ptrCls;
                }
            }
            // Hex of the pointer
            char buf[20];
            snprintf(buf, sizeof(buf), "%016llX", static_cast<unsigned long long>(ptr));
            fv.hexValue = buf;
            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle SoftObjectProperty / SoftClassProperty: read FSoftObjectPath asset path.
        // TSoftObjectPtr layout: +0x00 FWeakObjectPtr(8B), then the path — at +0x10 on
        // UE ≤ 5.2 (Tag(4B) + pad(4B) in between) and at +0x08 from 5.3, which deleted
        // the tag. Measured from ElementSize; see DynOff::SOFTPTR_PATH.
        // When the asset is currently loaded the embedded FWeakObjectPtr resolves
        // to the live UObject*; expose it via ptrValue so the UI can drill in
        // and the Address Finder can route through soft references.
        // [UE4-ASSETPTR-PROPS] 4.11-4.17's AssetObject / AssetClass properties share this envelope, but their path is one
        // FString at ASSETPTR_PATH, read as that.
        const bool assetPtr = IsAssetPtrProperty(fi.TypeName);
        if (fi.TypeName == "SoftObjectProperty" || fi.TypeName == "SoftClassProperty" || assetPtr) {
            uintptr_t fieldAddr = instanceAddr + fi.Offset;
            const int32_t softBytes = (fi.Size >= 0x18 && fi.Size <= 0x80)
                ? fi.Size
                : assetPtr ? ASSETPTR_SIZE : SoftPathOffset(fi.Size) + SoftObjectPathPayloadSize();
            if (!SpanReadable(fieldAddr, softBytes)) {
                fv.typedValue = DescribeUnreadableField("soft reference", fi.Offset);
                result.fields.push_back(std::move(fv));
                continue;
            }
            std::string assetPath = assetPtr ? ReadFString(fieldAddr, ASSETPTR_PATH)
                                             : ReadSoftObjectPath(fieldAddr + SoftPathOffset(fi.Size));
            fv.strValue = assetPath;

            // Resolve embedded FWeakObjectPtr at +0x00 → live UObject* (when loaded)
            int32_t objIdx = 0, serial = 0;
            Macht::ReadSafe(fieldAddr,     objIdx);
            Macht::ReadSafe(fieldAddr + 4, serial);
            uintptr_t target = ResolveWeakObjectPtr(objIdx, serial);
            if (target) {
                fv.ptrValue = target;
                fv.ptrName = GetName(target);
                uintptr_t cls = GetClass(target);
                if (cls) {
                    fv.ptrClassName = GetName(cls);
                    fv.ptrClassAddr = cls;
                }
            }

            // Display: prefer asset path; fall back to resolved name when loaded
            if (!assetPath.empty()) {
                fv.typedValue = assetPath;
            } else if (target && !fv.ptrName.empty()) {
                fv.typedValue = fv.ptrClassName.empty()
                    ? fv.ptrName
                    : fv.ptrName + " (" + fv.ptrClassName + ")";
                fv.typedValue += WeakTargetGarbageTag(target, objIdx);   // [VND583-06]
            } else {
                fv.typedValue = "(none)";
            }

            // Hex from raw bytes (cap at 32 bytes)
            int showBytes = (fi.Size > 0 && fi.Size <= 64) ? (std::min)(fi.Size, (int32_t)32) : 0;
            if (showBytes > 0) {
                std::vector<uint8_t> rawBuf(showBytes, 0);
                if (Macht::ReadBytesSafe(fieldAddr, rawBuf.data(), showBytes)) {
                    std::string hex;
                    hex.reserve(showBytes * 2);
                    for (int i = 0; i < showBytes; ++i) {
                        char hx[3];
                        snprintf(hx, sizeof(hx), "%02X", rawBuf[i]);
                        hex += hx;
                    }
                    if (fi.Size > 32) hex += "...";
                    fv.hexValue = hex;
                }
            }
            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle LazyObjectProperty: read FUniqueObjectGuid (FGuid = 4 x uint32).
        // TLazyObjectPtr layout: +0x00 FWeakObjectPtr(8B) [+ Tag(4B) on UE <= 5.2] + FGuid.
        // ⚠ NOT +0x10, in any era: FUniqueObjectGuid is a bare FGuid at alignof 4, so there
        // is no pad after the tag -- the GUID is at +0x0C up to 5.2 and +0x08 from 5.3.
        // See DynOff::LAZYPTR_GUID.
        // Mirror Soft path: resolve embedded FWeakObjectPtr when the lazy ptr
        // is currently bound to a live UObject.
        if (fi.TypeName == "LazyObjectProperty") {
            uintptr_t fieldAddr = instanceAddr + fi.Offset;
            uintptr_t guidAddr = fieldAddr + LazyGuidOffset(fi.Size);
            if (!SpanReadable(fieldAddr, LazyGuidOffset(fi.Size) + 16)) {
                fv.typedValue = DescribeUnreadableField("lazy reference", fi.Offset);
                result.fields.push_back(std::move(fv));
                continue;
            }
            uint32_t a = 0, b = 0, c = 0, d = 0;
            Macht::ReadSafe(guidAddr + 0, a);
            Macht::ReadSafe(guidAddr + 4, b);
            Macht::ReadSafe(guidAddr + 8, c);
            Macht::ReadSafe(guidAddr + 12, d);

            char guidStr[48];
            snprintf(guidStr, sizeof(guidStr), "{%08X-%08X-%08X-%08X}", a, b, c, d);
            fv.strValue = guidStr;

            // Resolve embedded FWeakObjectPtr at +0x00 → live UObject* (when loaded)
            int32_t objIdx = 0, serial = 0;
            Macht::ReadSafe(fieldAddr,     objIdx);
            Macht::ReadSafe(fieldAddr + 4, serial);
            uintptr_t target = ResolveWeakObjectPtr(objIdx, serial);
            if (target) {
                fv.ptrValue = target;
                fv.ptrName = GetName(target);
                uintptr_t cls = GetClass(target);
                if (cls) {
                    fv.ptrClassName = GetName(cls);
                    fv.ptrClassAddr = cls;
                }
            }

            // Display: GUID + resolved name when loaded
            if (target && !fv.ptrName.empty()) {
                fv.typedValue = std::string(guidStr) + " " + fv.ptrName;
                if (!fv.ptrClassName.empty())
                    fv.typedValue += " (" + fv.ptrClassName + ")";
                fv.typedValue += WeakTargetGarbageTag(target, objIdx);   // [VND583-06]
            } else {
                fv.typedValue = guidStr;
            }

            // Hex from raw bytes
            int showBytes = (fi.Size > 0 && fi.Size <= 64) ? (std::min)(fi.Size, (int32_t)32) : 0;
            if (showBytes > 0) {
                std::vector<uint8_t> rawBuf(showBytes, 0);
                if (Macht::ReadBytesSafe(fieldAddr, rawBuf.data(), showBytes)) {
                    std::string hex;
                    hex.reserve(showBytes * 2);
                    for (int i = 0; i < showBytes; ++i) {
                        char hx[3];
                        snprintf(hx, sizeof(hx), "%02X", rawBuf[i]);
                        hex += hx;
                    }
                    if (fi.Size > 32) hex += "...";
                    fv.hexValue = hex;
                }
            }
            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle InterfaceProperty: FScriptInterface = { UObject* ObjectPointer(8B); void* InterfacePointer(8B) }
        if (fi.TypeName == "InterfaceProperty") {
            uintptr_t objPtr = 0;
            uintptr_t ifacePtr = 0;
            // ⛔ BOTH RETURNS ARE LOAD-BEARING, and this is the same shape as the delegate
            // readers below: on a faulted read the out-params keep their initialised 0, and 0
            // is then published as though it had been READ. The hex column would render
            // "0000000000000000 0000000000000000", which is indistinguishable from a genuinely
            // null interface -- an affirmative claim about memory nobody could read.
            // The correct shape is already in this file: ReadDelegateArrayElements builds its
            // hex INSIDE `if (Macht::ReadBytesSafe(...))` and leaves it empty otherwise.
            const bool okObj   = Macht::ReadSafe(instanceAddr + fi.Offset, objPtr);
            const bool okIface = Macht::ReadSafe(instanceAddr + fi.Offset + 8, ifacePtr);

            if (okObj && objPtr) {
                fv.ptrValue = objPtr;
                fv.ptrName = GetName(objPtr);
                uintptr_t cls = GetClass(objPtr);
                if (cls) {
                    fv.ptrClassName = GetName(cls);
                    fv.ptrClassAddr = cls;
                }
            }

            if (okObj && okIface) {
                char buf[48];
                snprintf(buf, sizeof(buf), "%016llX %016llX",
                    static_cast<unsigned long long>(objPtr),
                    static_cast<unsigned long long>(ifacePtr));
                fv.hexValue = buf;
            } else {
                // Say which half could not be read rather than printing zeros for it.
                // The wording lives ONCE, on DescribeUnreadableField in Ubel.h, which
                // other handlers below share.
                fv.typedValue = DescribeUnreadableField("interface", fi.Offset);
            }
            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle ArrayProperty: read TArray header + Inner element type
        if (fi.TypeName == "ArrayProperty") {
            Macht::TArrayView arr;
            if (Macht::ReadTArray(instanceAddr + fi.Offset, arr)) {
                fv.arrayCount = arr.Count;
                fv.arrayDataAddr = arr.Data;
                // Hex of the TArray header (Data ptr + Count + Max)
                char buf[48];
                snprintf(buf, sizeof(buf), "%016llX %08X %08X",
                    static_cast<unsigned long long>(arr.Data), arr.Count, arr.Max);
                fv.hexValue = buf;
            } else {
                fv.arrayCount = 0;
                fv.typedValue = DescribeRefusedHeader("TArray", instanceAddr + fi.Offset, 16, fi.Offset);
            }

            // Read FArrayProperty::Inner (FProperty*) to get element type info.
            // Note: on UE5.3+, FArrayProperty stores EArrayPropertyFlags (a uint8, so 1B + 7B
            // pad) BEFORE Inner, so Inner can be at FARRAYPROP_INNER + 8. The probe list
            // includes delta=8 to handle this.  Delta=0xC covers the case where the base
            // offset hasn't been corrected yet (0x74 + 0xC = 0x80 for TQ2).
            if (DynOff::bUseFProperty) {
                static const int kInnerProbeOffsets[] = { 0, 8, 4, 0xC, -4, -8, 0x10, -0x10 };
                bool innerFound = false;
                for (int delta : kInnerProbeOffsets) {
                    int tryOff = DynOff::FARRAYPROP_INNER + delta;
                    if (tryOff < 0) continue;
                    uintptr_t inner = 0;
                    if (!Macht::ReadSafe(fi.Address + tryOff, inner) || !inner) continue;
                    // Skip obvious garbage addresses to avoid SEH faults
                    if (!Grimoire::IsUserspacePointer(inner)) continue;

                    // Validate: Inner must be an FField with a readable FFieldClass name
                    std::string innerTypeName = GetFieldTypeName(inner);

                    if (!innerTypeName.empty() && innerTypeName != "Unknown"
                        && innerTypeName.find("Property") != std::string::npos) {
                        fv.arrayInnerType = innerTypeName;

                        // Read element size from Inner FProperty and validate.
                        // Inner FProperty's ELEMSIZE offset often returns garbage because
                        // the inner property metadata layout differs from top-level FFields.
                        int32_t rawElemSize = 0;
                        Macht::ReadSafe<int32_t>(inner + DynOff::FPROPERTY_ELEMSIZE, rawElemSize);
                        fv.arrayElemSize = ValidateArrayElemSize(rawElemSize, innerTypeName);

                        // If inner is StructProperty, also read the UScriptStruct name
                        if (innerTypeName == "StructProperty") {
                            uintptr_t innerStruct = 0;
                            if (Macht::ReadSafe(inner + DynOff::FSTRUCTPROP_STRUCT, innerStruct) && innerStruct) {
                                fv.arrayInnerStructType = GetName(innerStruct);
                                fv.arrayInnerStructAddr = innerStruct;  // store for struct array expansion
                                // Fallback: FProperty::ElementSize often reads 0 for StructProperty inners.
                                // Use UScriptStruct::PropertiesSize as the actual element size.
                                if (fv.arrayElemSize <= 0) {
                                    int32_t propsSize = 0;
                                    if (Macht::ReadSafe(innerStruct + DynOff::USTRUCT_PROPSSIZE, propsSize) && propsSize > 0 && propsSize <= 65536) {
                                        fv.arrayElemSize = propsSize;
                                        Sein::Info("WALK:ArrayP", "Fallback: used PropertiesSize=%d for '%s' struct '%s'",
                                            propsSize, fi.Name.c_str(), fv.arrayInnerStructType.c_str());
                                    }
                                }
                            }
                        }

                        Sein::Info("WALK:ArrayP", "FArrayProperty::Inner found at FField+0x%X (delta=%d) for '%s' -> '%s' elemSize=%d",
                            tryOff, delta, fi.Name.c_str(), innerTypeName.c_str(), fv.arrayElemSize);
                        // Persist corrected FARRAYPROP_INNER if delta != 0
                        if (delta != 0) {
                            Sein::Info("WALK:ArrayP", "Correcting FARRAYPROP_INNER: 0x%X -> 0x%X",
                                static_cast<int>(DynOff::FARRAYPROP_INNER), tryOff);
                            DynOff::SetArrayInner(tryOff);
                        }
                        fv.arrayInnerFFieldAddr = inner;
                        innerFound = true;
                        break;
                    }
                }

                // Read inline scalar element values (up to arrayLimit)
                if (innerFound && IsScalarArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0
                    && fv.arrayElemSize > 0) {
                    auto elemResult = ReadArrayElements(
                        instanceAddr, fi.Offset,
                        fv.arrayInnerFFieldAddr, fv.arrayInnerType,
                        fv.arrayElemSize, 0, arrayLimit);
                    if (elemResult.ok && !elemResult.elements.empty()) {
                        fv.arrayElements = std::move(elemResult.elements);
                        Sein::Debug("WALK:ArrayP", "Inline elements: %d read for '%s'",
                            static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                    }
                    // Populate full enum entries for CE DropDownList
                    if (elemResult.enumAddr) {
                        fv.arrayEnumAddr = elemResult.enumAddr;
                        fv.arrayEnumEntries = GetEnumEntries(elemResult.enumAddr);
                    }
                }

                // Read pointer array element names (up to arrayLimit)
                if (innerFound && IsPointerArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0
                    && fv.arrayElemSize > 0) {
                    auto ptrResult = ReadPointerArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (ptrResult.ok && !ptrResult.elements.empty()) {
                        fv.arrayElements = std::move(ptrResult.elements);
                        Sein::Debug("WALK:ArrayP", "Ptr elements: %d read for '%s'",
                            static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                    }
                }

                // Read weak object pointer array element names (up to arrayLimit)
                if (innerFound && IsWeakPointerArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0
                    && fv.arrayElemSize > 0) {
                    auto weakResult = ReadWeakObjectArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (weakResult.ok && !weakResult.elements.empty()) {
                        fv.arrayElements = std::move(weakResult.elements);
                        Sein::Debug("WALK:ArrayP", "Weak ptr elements: %d read for '%s'",
                            static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                    }
                }

                // Read struct array element fields (up to arrayLimit)
                if (innerFound && IsStructArrayType(fv.arrayInnerType)
                    && fv.arrayInnerStructAddr != 0
                    && arr.Data && fv.arrayCount > 0
                    && fv.arrayElemSize > 0) {
                    auto structResult = ReadStructArrayElements(
                        instanceAddr, fi.Offset,
                        fv.arrayInnerStructAddr, fv.arrayElemSize, 0, arrayLimit);
                    if (structResult.ok && !structResult.elements.empty()) {
                        fv.arrayElements = std::move(structResult.elements);
                        fv.memberEnums = std::move(structResult.memberEnums);
                        Sein::Debug("WALK:ArrayP", "Struct elements: %d read for '%s'",
                            static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                    }
                }

                // TSoftObjectPtr / TSoftClassPtr arrays
                if (innerFound && IsSoftObjectArrayType(fv.arrayInnerType)) {
                    // Stamp soft-array layout metadata even when arr is empty
                    // — the CE XML / CSX exporter needs it to lay out the
                    // per-element FName leaf(s) at pathOffset / pathOffset+fnameSize.
                    fv.softArrayFNameSize = DynOff::SizeofFName();
                    fv.softArrayIsTopLevelAssetPath = SoftPathIsTopLevel();   // [VND583-14]
                    fv.softArrayPathOffset = SoftPathOffset(fv.arrayElemSize);

                    if (arr.Data && fv.arrayCount > 0) {
                        auto softResult = ReadSoftObjectArrayElements(
                            instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                        if (softResult.ok && !softResult.elements.empty()) {
                            fv.arrayElements = std::move(softResult.elements);
                            Sein::Debug("WALK:ArrayP", "Soft elements: %d read for '%s'",
                                static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                        }
                    }
                }

                // TLazyObjectPtr arrays
                if (innerFound && IsLazyObjectArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0) {
                    auto lazyResult = ReadLazyObjectArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (lazyResult.ok && !lazyResult.elements.empty()) {
                        fv.arrayElements = std::move(lazyResult.elements);
                        Sein::Debug("WALK:ArrayP", "Lazy elements: %d read for '%s'",
                            static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                    }
                }

                // TScriptInterface arrays
                if (innerFound && IsInterfaceArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0) {
                    auto ifaceResult = ReadInterfaceArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (ifaceResult.ok && !ifaceResult.elements.empty()) {
                        fv.arrayElements = std::move(ifaceResult.elements);
                        Sein::Debug("WALK:ArrayP", "Interface elements: %d read for '%s'",
                            static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                    }
                }

                // [A4-DELEGATE-ARRAY-PAD] Publish the per-ELEMENT pad whether or not the elements are read: it is a
                // fact of the element type. Never into fv.delegatePad: see Ubel.h.
                if (innerFound && IsDelegateArrayType(fv.arrayInnerType))
                    fv.arrayElemDelegatePad = DelegateArrayElemPad(fv.arrayElemSize);
                // TArray<FScriptDelegate>
                if (innerFound && IsDelegateArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0) {
                    auto delResult = ReadDelegateArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (delResult.ok && !delResult.elements.empty()) {
                        fv.arrayElements = std::move(delResult.elements);
                        Sein::Debug("WALK:ArrayP", "Delegate elements: %d read for '%s'",
                            static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                    } else if (!delResult.ok && !delResult.error.empty()) {
                        // ⛔ Render the refusal. The reader refuses an unrecognised stride rather
                        // than publishing elements read at a stride nobody validated -- and an
                        // ArrayProperty never sets typedValue otherwise, so a dropped `error`
                        // renders as a bare header: a delegate array that simply has no
                        // elements, indistinguishable from an empty one. The scalar arms
                        // render their refusal the same way.
                        fv.typedValue = "(delegate array — " + delResult.error + ", not read)";
                    }
                }

                // TArray<FMulticastScriptDelegate>
                if (innerFound && IsMulticastDelegateArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0) {
                    auto mcastResult = ReadMulticastDelegateArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (mcastResult.ok && !mcastResult.elements.empty()) {
                        fv.arrayElements = std::move(mcastResult.elements);
                        Sein::Debug("WALK:ArrayP", "Multicast elements: %d read for '%s'",
                            static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                    } else if (!mcastResult.ok && !mcastResult.error.empty()) {
                        // Rendered for the same reason as the unicast arm just above.
                        fv.typedValue = "(multicast array — " + mcastResult.error + ", not read)";
                    }
                }

                // TArray<FString> / <FUtf8String> / <FAnsiString> [W5-STRARRAY-ELEMENTS]
                // Publish the stride the reader uses, not the raw inner ELEMSIZE.
                if (innerFound && IsStringArrayType(fv.arrayInnerType))
                    fv.arrayElemSize = kStringArrayStride;
                if (innerFound && IsStringArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0) {
                    auto strResult = ReadStringArrayElements(
                        instanceAddr, fi.Offset, fv.arrayInnerType, fv.arrayElemSize, 0, arrayLimit);
                    if (strResult.ok && !strResult.elements.empty()) {
                        fv.arrayElements = std::move(strResult.elements);
                        Sein::Debug("WALK:ArrayP", "String elements: %d read for '%s'",
                            static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                    }
                }

                // TArray<TFieldPath<...>> [WALK-FIELDPATH-ARRAY-NOELEMS]
                // ⛔ The stride stays the ENGINE's ElementSize -- unlike a string array's, this one is not a
                // fixed header: the same FFieldPath is 32 bytes in a game build and 48 in an editor
                // build (WITH_EDITORONLY_DATA members), and the reader derives Path from it.
                if (innerFound && IsFieldPathArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0 && fv.arrayElemSize > 0) {
                    auto fpResult = ReadFieldPathArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (fpResult.ok && !fpResult.elements.empty()) {
                        fv.arrayElements = std::move(fpResult.elements);
                        Sein::Debug("WALK:ArrayP", "FieldPath elements: %d read for '%s'",
                            static_cast<int>(fv.arrayElements.size()), fi.Name.c_str());
                    } else if (!fpResult.ok && !fpResult.error.empty()) {
                        // A refused stride is SAID, not silently dropped -- the arm the delegate
                        // readers learned to add ([A4-DELEGATE-ARRAY-PAD]).
                        fv.typedValue = "(field-path array — " + fpResult.error + ", not read)";
                    }
                }

                if (!innerFound) {
                    // Diagnostic: hex dump around FARRAYPROP_INNER to help identify correct offset
                    uint8_t dumpBuf[64] = {};
                    int dumpStart = DynOff::FARRAYPROP_INNER - 16;
                    if (dumpStart < 0) dumpStart = 0;
                    // A failed read leaves zeros, which must not read as the property's real bytes.
                    const bool dumpReadable = Macht::ReadBytesSafe(fi.Address + dumpStart, dumpBuf, 64);
                    char hexDump[200] = {};
                    for (int i = 0; i < 64 && i < (int)sizeof(hexDump)/3; i++)
                        snprintf(hexDump + i*3, 4, "%02X ", dumpBuf[i]);
                    Sein::Info("WALK:ArrayP", "Inner NOT found for '%s' (FField=0x%llX, FARRAYPROP_INNER=0x%X, FSTRUCTPROP_STRUCT=0x%X)",
                        fi.Name.c_str(), static_cast<unsigned long long>(fi.Address),
                        static_cast<int>(DynOff::FARRAYPROP_INNER), static_cast<int>(DynOff::FSTRUCTPROP_STRUCT));
                    Sein::Info("WALK:ArrayP", "  hex @+0x%X..+0x%X: %s%s", dumpStart, dumpStart+64, hexDump,
                               dumpReadable ? "" : " (UNREADABLE: the zeros are a failed read)");
                }
            } else {
                // UProperty mode (UE4 <4.25): UArrayProperty::Inner is a UProperty* (UObject subclass), the first
                // subclass member. [UPROP-CONTAINER-FLAT-2C] The base is the property family, derived per version
                // ([UPROP-SUBCLASS-SLOT]): a flat UPROPERTY_OFFSET + 0x2C is right on stock 4.18-4.24 only (4.11-4.17 are
                // + 0x28, case-preserving + 0x34), and the inner's Struct below is read at it UNPROBED.
                int baseOff = DynOff::FSTRUCTPROP_STRUCT;
                static const int kUPropProbeOffsets[] = { 0, 8, -8, 0x10, -0x10, 4, -4 };
                bool innerFound = false;
                for (int delta : kUPropProbeOffsets) {
                    int tryOff = baseOff + delta;
                    if (tryOff < 0) continue;
                    uintptr_t inner = 0;
                    if (!Macht::ReadSafe(fi.Address + tryOff, inner) || !inner) continue;
                    if (!Grimoire::IsUserspacePointer(inner)) continue;

                    std::string innerTypeName = GetUPropertyTypeName(inner);
                    if (!innerTypeName.empty() && innerTypeName.find("Property") != std::string::npos) {
                        fv.arrayInnerType = innerTypeName;
                        // Read element size and validate (same garbage-guard as FProperty mode)
                        int32_t rawElemSize = 0;
                        Macht::ReadSafe<int32_t>(inner + DynOff::UPROPERTY_ELEMSIZE, rawElemSize);
                        fv.arrayElemSize = ValidateArrayElemSize(rawElemSize, innerTypeName);

                        if (innerTypeName == "StructProperty") {
                            // UStructProperty::Struct at same base offset
                            uintptr_t innerStruct = 0;
                            if (Macht::ReadSafe(inner + baseOff, innerStruct) && innerStruct) {
                                fv.arrayInnerStructType = GetName(innerStruct);
                                fv.arrayInnerStructAddr = innerStruct;
                                // Fallback: use UScriptStruct::PropertiesSize when ElementSize is 0
                                if (fv.arrayElemSize <= 0) {
                                    int32_t propsSize = 0;
                                    if (Macht::ReadSafe(innerStruct + DynOff::USTRUCT_PROPSSIZE, propsSize) && propsSize > 0 && propsSize <= 65536) {
                                        fv.arrayElemSize = propsSize;
                                        Sein::Info("WALK:ArrayP", "Fallback: used PropertiesSize=%d for '%s' struct '%s'",
                                            propsSize, fi.Name.c_str(), fv.arrayInnerStructType.c_str());
                                    }
                                }
                            }
                        }

                        Sein::Info("WALK:ArrayP", "UArrayProperty::Inner at UProperty+0x%X (delta=%d) for '%s' -> '%s' elemSize=%d",
                            tryOff, delta, fi.Name.c_str(), innerTypeName.c_str(), fv.arrayElemSize);
                        fv.arrayInnerFFieldAddr = inner;  // reuse field for UProperty* too
                        innerFound = true;
                        break;
                    }
                }

                // Same inline element reading as FProperty mode
                if (innerFound && IsScalarArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0 && fv.arrayElemSize > 0) {
                    auto elemResult = ReadArrayElements(
                        instanceAddr, fi.Offset,
                        fv.arrayInnerFFieldAddr, fv.arrayInnerType,
                        fv.arrayElemSize, 0, arrayLimit);
                    if (elemResult.ok && !elemResult.elements.empty()) {
                        fv.arrayElements = std::move(elemResult.elements);
                    }
                    if (elemResult.enumAddr) {   // the CE DropDownList's names, as in FProperty mode
                        fv.arrayEnumAddr = elemResult.enumAddr;
                        fv.arrayEnumEntries = GetEnumEntries(elemResult.enumAddr);
                    }
                }
                if (innerFound && IsPointerArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0 && fv.arrayElemSize > 0) {
                    auto ptrResult = ReadPointerArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (ptrResult.ok && !ptrResult.elements.empty()) {
                        fv.arrayElements = std::move(ptrResult.elements);
                    }
                }
                if (innerFound && IsWeakPointerArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0 && fv.arrayElemSize > 0) {
                    auto weakResult = ReadWeakObjectArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (weakResult.ok && !weakResult.elements.empty()) {
                        fv.arrayElements = std::move(weakResult.elements);
                    }
                }
                if (innerFound && IsStructArrayType(fv.arrayInnerType)
                    && fv.arrayInnerStructAddr != 0
                    && arr.Data && fv.arrayCount > 0 && fv.arrayElemSize > 0) {
                    auto structResult = ReadStructArrayElements(
                        instanceAddr, fi.Offset,
                        fv.arrayInnerStructAddr, fv.arrayElemSize, 0, arrayLimit);
                    if (structResult.ok && !structResult.elements.empty()) {
                        fv.arrayElements = std::move(structResult.elements);
                        fv.memberEnums = std::move(structResult.memberEnums);
                    }
                }
                // Soft object arrays (UProperty mode)
                if (innerFound && IsSoftObjectArrayType(fv.arrayInnerType)) {
                    fv.softArrayFNameSize = DynOff::SizeofFName();
                    fv.softArrayIsTopLevelAssetPath = SoftPathIsTopLevel();   // [VND583-14]
                    fv.softArrayPathOffset = SoftPathOffset(fv.arrayElemSize);
                    if (arr.Data && fv.arrayCount > 0) {
                        auto softResult = ReadSoftObjectArrayElements(
                            instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                        if (softResult.ok && !softResult.elements.empty()) {
                            fv.arrayElements = std::move(softResult.elements);
                        }
                    }
                }
                // [UE4-ASSETPTR-PROPS] 4.11-4.17's TAssetPtr arrays: the same per-element read in their own layout. No
                // soft-array metadata is stamped -- it describes an FName path, which the CE export would lay out here.
                if (innerFound && IsAssetPtrProperty(fv.arrayInnerType)) {
                    if (arr.Data && fv.arrayCount > 0) {
                        auto assetResult = ReadSoftObjectArrayElements(
                            instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit, /*assetPtr=*/true);
                        if (assetResult.ok && !assetResult.elements.empty())
                            fv.arrayElements = std::move(assetResult.elements);
                    }
                    // The reader takes FAssetPtr's one size whatever the inner's ElementSize said, so the row publishes
                    // that stride too: the UI lays the elements out by it.
                    fv.arrayElemSize = ASSETPTR_SIZE;
                }
                // Lazy object arrays (UProperty mode)
                if (innerFound && IsLazyObjectArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0) {
                    auto lazyResult = ReadLazyObjectArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (lazyResult.ok && !lazyResult.elements.empty()) {
                        fv.arrayElements = std::move(lazyResult.elements);
                    }
                }
                // Interface arrays (UProperty mode)
                if (innerFound && IsInterfaceArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0) {
                    auto ifaceResult = ReadInterfaceArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (ifaceResult.ok && !ifaceResult.elements.empty()) {
                        fv.arrayElements = std::move(ifaceResult.elements);
                    }
                }
                // [A4-DELEGATE-ARRAY-PAD] as the FProperty path: the per-element pad, read or not
                if (innerFound && IsDelegateArrayType(fv.arrayInnerType))
                    fv.arrayElemDelegatePad = DelegateArrayElemPad(fv.arrayElemSize);
                // Delegate arrays (UProperty mode)
                if (innerFound && IsDelegateArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0) {
                    auto delResult = ReadDelegateArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (delResult.ok && !delResult.elements.empty()) {
                        fv.arrayElements = std::move(delResult.elements);
                    } else if (!delResult.ok && !delResult.error.empty()) {
                        // [P1-UPROP-DELEGATE] The FProperty twin's fix (e16d2052), copied: a refused stride reached
                        // the UI as NOTHING -- a bare header, indistinguishable from an empty array.
                        fv.typedValue = "(delegate array — " + delResult.error + ", not read)";
                    }
                }
                // Multicast delegate arrays (UProperty mode)
                if (innerFound && IsMulticastDelegateArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0) {
                    auto mcastResult = ReadMulticastDelegateArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (mcastResult.ok && !mcastResult.elements.empty()) {
                        fv.arrayElements = std::move(mcastResult.elements);
                    } else if (!mcastResult.ok && !mcastResult.error.empty()) {
                        // [P1-UPROP-DELEGATE] Same silent-refusal defect as the unicast arm just above.
                        fv.typedValue = "(multicast array — " + mcastResult.error + ", not read)";
                    }
                }
                // String arrays (UProperty mode) [W5-STRARRAY-ELEMENTS]
                // Publish the stride the reader uses, not the raw inner ELEMSIZE.
                if (innerFound && IsStringArrayType(fv.arrayInnerType))
                    fv.arrayElemSize = kStringArrayStride;
                if (innerFound && IsStringArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0) {
                    auto strResult = ReadStringArrayElements(
                        instanceAddr, fi.Offset, fv.arrayInnerType, fv.arrayElemSize, 0, arrayLimit);
                    if (strResult.ok && !strResult.elements.empty()) {
                        fv.arrayElements = std::move(strResult.elements);
                    }
                }

                // TArray<TFieldPath<...>> (UProperty mode) [WALK-FIELDPATH-ARRAY-NOELEMS]
                if (innerFound && IsFieldPathArrayType(fv.arrayInnerType)
                    && arr.Data && fv.arrayCount > 0 && fv.arrayElemSize > 0) {
                    auto fpResult = ReadFieldPathArrayElements(
                        instanceAddr, fi.Offset, fv.arrayElemSize, 0, arrayLimit);
                    if (fpResult.ok && !fpResult.elements.empty()) {
                        fv.arrayElements = std::move(fpResult.elements);
                    } else if (!fpResult.ok && !fpResult.error.empty()) {
                        fv.typedValue = "(field-path array — " + fpResult.error + ", not read)";
                    }
                }

                if (!innerFound) {
                    Sein::Info("WALK:ArrayP", "UArrayProperty::Inner NOT found for '%s' (UProperty=0x%llX, baseOff=0x%X)",
                        fi.Name.c_str(), static_cast<unsigned long long>(fi.Address), baseOff);
                }
            }

            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle MapProperty: read TMap (wraps TSet<TPair<Key,Value>>)
        if (fi.TypeName == "MapProperty") {
            Macht::TSparseArrayView sa;
            if (Macht::ReadTSparseArray(instanceAddr + fi.Offset, sa)) {
                fv.mapCount = sa.MaxIndex - sa.NumFreeIndices;
                if (fv.mapCount < 0) fv.mapCount = 0;
                fv.mapDataAddr = sa.Data;
                // Hex header: Data + MaxIndex + NumFree
                char buf[48];
                snprintf(buf, sizeof(buf), "%016llX %08X %08X",
                    static_cast<unsigned long long>(sa.Data), sa.MaxIndex, sa.NumFreeIndices);
                fv.hexValue = buf;
            } else if (DynOff::bCompactSets.load(std::memory_order_relaxed)) {
                if (ReadCompactSetCount(instanceAddr + fi.Offset, fv.mapCount))   // [VND583-13] header only
                    fv.typedValue = "(compact TMap: " + std::to_string(fv.mapCount) + " pair(s), not decoded)";
                else
                    fv.typedValue = DescribeRefusedHeader("compact TMap", instanceAddr + fi.Offset, 16, fi.Offset);
            } else {
                fv.mapCount = 0;
                fv.typedValue = DescribeRefusedHeader("TMap", instanceAddr + fi.Offset, kSparseArrayBytes, fi.Offset);
            }

            // Probe for KeyProp and ValueProp FProperty*
            if (DynOff::bUseFProperty) {
                static const int kProbeOffsets[] = { 0, 8, 4, 0xC, -4, -8, 0x10, -0x10 };
                for (int delta : kProbeOffsets) {
                    int tryOff = DynOff::FSTRUCTPROP_STRUCT + delta;
                    if (tryOff < 0) continue;
                    uintptr_t keyProp = 0;
                    if (!Macht::ReadSafe(fi.Address + tryOff, keyProp) || !keyProp) continue;
                    if (!Grimoire::IsUserspacePointer(keyProp)) continue;

                    std::string keyTypeName = GetFieldTypeName(keyProp);
                    if (keyTypeName.empty() || keyTypeName == "Unknown"
                        || keyTypeName.find("Property") == std::string::npos) continue;

                    // Found KeyProp — ValueProp is at +8 from KeyProp
                    uintptr_t valueProp = 0;
                    Macht::ReadSafe(fi.Address + tryOff + 8, valueProp);
                    std::string valueTypeName = valueProp ? GetFieldTypeName(valueProp) : "";

                    if (!valueTypeName.empty() && valueTypeName.find("Property") != std::string::npos) {
                        fv.mapKeyType = keyTypeName;
                        fv.mapValueType = valueTypeName;
                        // Route through the SAME validator every ArrayProperty path uses.
                        // This read can return garbage: 1073742336 is 0x40000200, the low
                        // dword of EPropertyFlags — i.e. exactly what you get when
                        // DynOff::FPROPERTY_ELEMSIZE lands on PropertyFlags, as it can on a
                        // licensee FProperty whose ElementSize no probe could read back
                        // (the offsets are then unmeasured defaults). Unvalidated it would become a
                        // per-element std::vector size: a ~1 GiB commit + zero-fill on every
                        // iteration, plus a ~1 GiB stride that makes every element wild.
                        int32_t rawKeySize = 0, rawValSize = 0;
                        Macht::ReadSafe<int32_t>(keyProp + DynOff::FPROPERTY_ELEMSIZE, rawKeySize);
                        Macht::ReadSafe<int32_t>(valueProp + DynOff::FPROPERTY_ELEMSIZE, rawValSize);
                        fv.mapKeySize   = ValidateArrayElemSize(rawKeySize, keyTypeName);
                        fv.mapValueSize = ValidateArrayElemSize(rawValSize, valueTypeName);
                        Sein::Info("WALK:MapP", "FMapProperty KeyProp='%s'(%d) ValueProp='%s'(%d) at delta=%d for '%s'",
                            keyTypeName.c_str(), fv.mapKeySize, valueTypeName.c_str(), fv.mapValueSize,
                            delta, fi.Name.c_str());

                        // If key/value is StructProperty, read UScriptStruct* for navigation
                        // ⛔ BOTH READS ARE LOAD-BEARING. This block is the TWIN of
                        // `GetMapPairLayout` (`[TMAPGEOM-2026-09-09]`), which REFUSES the whole
                        // layout when either read fails, because a 0 addr makes
                        // `ResolveElementAlignment` guess and the guess flows into pairAlign ->
                        // pairStride, mis-striding the whole map. `WalkInstance` never calls
                        // GetMapPairLayout -- it uses this inlined copy -- so the twins must agree
                        // on the same input, or this one guesses SILENTLY.
                        //
                        // ⭐ `[TMAPGEOM-TWIN-2026-09-09]`: the twins agree on REFUSING. Guessing on
                        // the grounds that a slightly-wrong map beats a blank one in a UI fails here
                        // -- a wrong stride does not render "slightly wrong", it renders CONFIDENT
                        // values read from the middle of the previous pair, and nothing on screen
                        // says so. Publishing nothing and naming the reason is the same call
                        // `ReadDelegateArrayElements` makes for an unrecognised stride.
                        // The HEADER is kept either way -- name, type and element count still show;
                        // only the element VALUES are withheld.
                        //
                        // ⚠ This fires only when the engine's own FStructProperty::Struct pointer
                        // cannot be READ -- a faulted read, not a normal state. TWO copies of this
                        // block exist (FProperty and UProperty) and both behave this way.
                        bool mapStructAddrsOk = true;
                        if (keyTypeName == "StructProperty") {
                            uintptr_t kStruct = 0;
                            if (Macht::ReadSafe(keyProp + DynOff::FSTRUCTPROP_STRUCT, kStruct) && kStruct) {
                                fv.mapKeyStructAddr = kStruct;
                                fv.mapKeyStructType = GetName(kStruct);
                            } else {
                                mapStructAddrsOk = false;
                                Sein::Warn("WALK", "TMap '%s': FStructProperty::Struct unread on "
                                                   "the KEY -- refusing to read the pairs rather "
                                                   "than stride them at a guessed alignment",
                                           fi.Name.c_str());
                            }
                        }
                        if (valueTypeName == "StructProperty") {
                            uintptr_t vStruct = 0;
                            if (Macht::ReadSafe(valueProp + DynOff::FSTRUCTPROP_STRUCT, vStruct) && vStruct) {
                                fv.mapValueStructAddr = vStruct;
                                fv.mapValueStructType = GetName(vStruct);
                            } else {
                                mapStructAddrsOk = false;
                                Sein::Warn("WALK", "TMap '%s': FStructProperty::Struct unread on "
                                                   "the VALUE -- refusing to read the pairs rather "
                                                   "than stride them at a guessed alignment",
                                           fi.Name.c_str());
                            }
                        }

                        // Read inline element values if count is manageable
                        // ⛔ Only if the struct pointers above actually read -- see the block
                        // comment there. A guessed alignment mis-strides every pair after the
                        // first, and nothing on screen would say so.
                        if (!mapStructAddrsOk) {
                            fv.typedValue = "(TMap - FStructProperty::Struct unread, pairs not read)";
                        } else if (fv.mapCount > 0
                            && sa.Data && fv.mapKeySize > 0 && fv.mapValueSize > 0) {
                            // Key/value alignment from the real per-type rule (NOT a size
                            // guess) — FName/FWeakObjectPtr are 8 bytes but 4-aligned, so a
                            // Map<Enum, Name> puts the value at +4 (FName is 8-aligned on non-CPN
                            // 4.11-4.21 -- [VND583-03]). Wrong align => wrong
                            // offset AND stride => every element reads garbage. For a
                            // StructProperty this reads UScriptStruct::MinAlignment, which
                            // Scharf deliberately will not answer (it is a validation helper,
                            // not a layout oracle) — without it every struct-valued TMap would
                            // fall through to the size guess.
                            int32_t keyAlign = ResolveElementAlignment(
                                keyTypeName, fv.mapKeySize, fv.mapKeyStructAddr);
                            int32_t valAlign = ResolveElementAlignment(
                                valueTypeName, fv.mapValueSize, fv.mapValueStructAddr);
                            // alignof(TPair<K,V>) == max(alignof(K), alignof(V)); the stride
                            // must be a multiple of it or the TPair's trailing padding is
                            // dropped and every element past index 0 reads at a wrong address.
                            int32_t pairAlign = (keyAlign > valAlign) ? keyAlign : valAlign;
                            int32_t valOffset = Macht::ComputeMapValueOffset(
                                fv.mapKeySize, fv.mapValueSize, valAlign);
                            int32_t pairSize = valOffset + fv.mapValueSize;
                            int32_t stride = Macht::ComputeSetElementStride(pairSize, pairAlign);
                            fv.mapValueOffset = valOffset;
                            fv.mapStride = stride;   // publish the stride actually used
                            Sein::Debug("WALK:MapP", "Reading %d map entries for '%s': Data=0x%llX KeySz=%d ValSz=%d ValOff=%d Stride=%d MaxIdx=%d NumBits=%d",
                                fv.mapCount, fi.Name.c_str(), (unsigned long long)sa.Data,
                                fv.mapKeySize, fv.mapValueSize, valOffset, stride, sa.MaxIndex, sa.numBits);
                            int read = 0;
                            int skipped = 0;
                            for (int32_t idx = 0; idx < sa.MaxIndex && read < fv.mapCount && read < arrayLimit; ++idx) {
                                if (!Macht::IsSparseIndexAllocated(sa, idx)) { skipped++; continue; }
                                uintptr_t elemAddr = sa.Data + static_cast<uintptr_t>(idx) * stride;
                                LiveFieldValue::ContainerElement ce;
                                ce.index = idx;
                                // Read key bytes
                                std::vector<uint8_t> keyBuf(fv.mapKeySize);
                                if (Macht::ReadBytesSafe(elemAddr, keyBuf.data(), fv.mapKeySize)) {
                                    ce.key = ElementText(keyProp, keyTypeName, keyBuf.data(), fv.mapKeySize,
                                                         fv.mapKeyStructAddr, elemAddr);
                                    // Hex
                                    std::string kh;
                                    int klen = (std::min)(fv.mapKeySize, 16);
                                    for (int h = 0; h < klen; ++h) {
                                        char hx[3]; snprintf(hx, sizeof(hx), "%02X", keyBuf[h]);
                                        kh += hx;
                                    }
                                    ce.keyHex = kh;
                                    // Pointer key: resolve name, addr, class
                                    if (keyTypeName == "ObjectProperty" || keyTypeName == "ClassProperty") {
                                        uintptr_t ptr = 0;
                                        memcpy(&ptr, keyBuf.data(), (std::min)(fv.mapKeySize, (int32_t)sizeof(ptr)));
                                        if (ptr) {
                                            ce.keyPtrAddr = ptr;
                                            ce.keyPtrName = GetName(ptr);
                                            uintptr_t cls = GetClass(ptr);
                                            if (cls) ce.keyPtrClassName = GetName(cls);
                                        }
                                    }
                                    // FName key: resolve name
                                    if (keyTypeName == "NameProperty" && ce.key.empty()) {
                                        ce.key = ce.keyHex;  // fallback
                                    }
                                } else {
                                    ce.key = "???";
                                }
                                // Read value bytes (at aligned offset within pair)
                                std::vector<uint8_t> valBuf(fv.mapValueSize);
                                if (Macht::ReadBytesSafe(elemAddr + valOffset, valBuf.data(), fv.mapValueSize)) {
                                    ce.value = ElementText(valueProp, valueTypeName, valBuf.data(), fv.mapValueSize,
                                                           fv.mapValueStructAddr, elemAddr + valOffset);
                                    std::string vh;
                                    int vlen = (std::min)(fv.mapValueSize, 16);
                                    for (int h = 0; h < vlen; ++h) {
                                        char hx[3]; snprintf(hx, sizeof(hx), "%02X", valBuf[h]);
                                        vh += hx;
                                    }
                                    ce.valueHex = vh;
                                    if (valueTypeName == "ObjectProperty" || valueTypeName == "ClassProperty") {
                                        uintptr_t ptr = 0;
                                        memcpy(&ptr, valBuf.data(), (std::min)(fv.mapValueSize, (int32_t)sizeof(ptr)));
                                        if (ptr) {
                                            ce.valuePtrAddr = ptr;
                                            ce.valuePtrName = GetName(ptr);
                                            uintptr_t cls = GetClass(ptr);
                                            if (cls) ce.valuePtrClassName = GetName(cls);
                                        }
                                    }
                                } else {
                                    ce.value = "???";
                                }
                                fv.containerElements.push_back(std::move(ce));
                                ++read;
                            }
                            Sein::Debug("WALK:MapP", "Read %d/%d map entries for '%s' (skipped %d unallocated)", read, fv.mapCount, fi.Name.c_str(), skipped);
                        } else if (fv.mapCount > 0) {
                            // Only warn when the map *should* have been readable. An empty
                            // TMap (count=0, Data=null) is a normal default-initialised state,
                            // not a walker failure — silencing those drowned out real cases.
                            // [LOG-NOISE-EMPTY-MAP-SLACK] 2026-12-11 So is count=0 with Data set: a
                            // map emptied by Reset() or Empty(slack) keeps its allocation.
                            Sein::Warn("WALK:MapP", "Cannot read map elements for '%s': count=%d Data=0x%llX KeySz=%d ValSz=%d",
                                fi.Name.c_str(), fv.mapCount, (unsigned long long)sa.Data, fv.mapKeySize, fv.mapValueSize);
                        }
                        break;
                    }
                }
            } else {
                // UProperty mode (UE4 <4.25): UMapProperty has KeyProp + ValueProp as UProperty*. The family base, as
                // in the TArray arm above -- the key's / value's Struct is read at it unprobed. [UPROP-CONTAINER-FLAT-2C]
                int baseOff = DynOff::FSTRUCTPROP_STRUCT;
                static const int kUPropProbeOffsets[] = { 0, 8, -8, 0x10, -0x10, 4, -4 };
                for (int delta : kUPropProbeOffsets) {
                    int tryOff = baseOff + delta;
                    if (tryOff < 0) continue;
                    uintptr_t keyProp = 0;
                    if (!Macht::ReadSafe(fi.Address + tryOff, keyProp) || !keyProp) continue;
                    if (!Grimoire::IsUserspacePointer(keyProp)) continue;

                    std::string keyTypeName = GetUPropertyTypeName(keyProp);
                    if (keyTypeName.empty() || keyTypeName.find("Property") == std::string::npos) continue;

                    uintptr_t valueProp = 0;
                    Macht::ReadSafe(fi.Address + tryOff + 8, valueProp);
                    std::string valueTypeName = (valueProp && valueProp > Grimoire::PTR_USERSPACE_MIN
                        && valueProp < Grimoire::PTR_USERSPACE_MAX) ? GetUPropertyTypeName(valueProp) : "";

                    if (!valueTypeName.empty() && valueTypeName.find("Property") != std::string::npos) {
                        fv.mapKeyType = keyTypeName;
                        fv.mapValueType = valueTypeName;
                        // Same validation as the FProperty twin above — see the comment there.
                        int32_t rawKeySize = 0, rawValSize = 0;
                        Macht::ReadSafe<int32_t>(keyProp + DynOff::UPROPERTY_ELEMSIZE, rawKeySize);
                        Macht::ReadSafe<int32_t>(valueProp + DynOff::UPROPERTY_ELEMSIZE, rawValSize);
                        fv.mapKeySize   = ValidateArrayElemSize(rawKeySize, keyTypeName);
                        fv.mapValueSize = ValidateArrayElemSize(rawValSize, valueTypeName);
                        Sein::Info("WALK:MapP", "UMapProperty KeyProp='%s'(%d) ValueProp='%s'(%d) at delta=%d for '%s'",
                            keyTypeName.c_str(), fv.mapKeySize, valueTypeName.c_str(), fv.mapValueSize,
                            delta, fi.Name.c_str());

                        // ⛔ BOTH READS ARE LOAD-BEARING. This block is the TWIN of
                        // `GetMapPairLayout` (`[TMAPGEOM-2026-09-09]`), which REFUSES the whole
                        // layout when either read fails, because a 0 addr makes
                        // `ResolveElementAlignment` guess and the guess flows into pairAlign ->
                        // pairStride, mis-striding the whole map. `WalkInstance` never calls
                        // GetMapPairLayout -- it uses this inlined copy -- so the twins must agree
                        // on the same input, or this one guesses SILENTLY.
                        //
                        // ⭐ `[TMAPGEOM-TWIN-2026-09-09]`: the twins agree on REFUSING. Guessing on
                        // the grounds that a slightly-wrong map beats a blank one in a UI fails here
                        // -- a wrong stride does not render "slightly wrong", it renders CONFIDENT
                        // values read from the middle of the previous pair, and nothing on screen
                        // says so. Publishing nothing and naming the reason is the same call
                        // `ReadDelegateArrayElements` makes for an unrecognised stride.
                        // The HEADER is kept either way -- name, type and element count still show;
                        // only the element VALUES are withheld.
                        //
                        // ⚠ This fires only when the engine's own FStructProperty::Struct pointer
                        // cannot be READ -- a faulted read, not a normal state. TWO copies of this
                        // block exist (FProperty and UProperty) and both behave this way.
                        bool mapStructAddrsOk = true;
                        if (keyTypeName == "StructProperty") {
                            uintptr_t kStruct = 0;
                            if (Macht::ReadSafe(keyProp + baseOff, kStruct) && kStruct) {
                                fv.mapKeyStructAddr = kStruct;
                                fv.mapKeyStructType = GetName(kStruct);
                            } else {
                                mapStructAddrsOk = false;
                                Sein::Warn("WALK", "TMap '%s': FStructProperty::Struct unread on "
                                                   "the KEY -- refusing to read the pairs rather "
                                                   "than stride them at a guessed alignment",
                                           fi.Name.c_str());
                            }
                        }
                        if (valueTypeName == "StructProperty") {
                            uintptr_t vStruct = 0;
                            if (Macht::ReadSafe(valueProp + baseOff, vStruct) && vStruct) {
                                fv.mapValueStructAddr = vStruct;
                                fv.mapValueStructType = GetName(vStruct);
                            } else {
                                mapStructAddrsOk = false;
                                Sein::Warn("WALK", "TMap '%s': FStructProperty::Struct unread on "
                                                   "the VALUE -- refusing to read the pairs rather "
                                                   "than stride them at a guessed alignment",
                                           fi.Name.c_str());
                            }
                        }

                        // Read inline element values
                        // ⛔ Only if the struct pointers above actually read -- see the block
                        // comment there. A guessed alignment mis-strides every pair after the
                        // first, and nothing on screen would say so.
                        if (!mapStructAddrsOk) {
                            fv.typedValue = "(TMap - FStructProperty::Struct unread, pairs not read)";
                        } else if (fv.mapCount > 0 && sa.Data && fv.mapKeySize > 0 && fv.mapValueSize > 0) {
                            // Key/value alignment from the real per-type rule (NOT a size
                            // guess) — FName/FWeakObjectPtr are 8 bytes but 4-aligned, so a
                            // Map<Enum, Name> puts the value at +4 (FName is 8-aligned on non-CPN
                            // 4.11-4.21 -- [VND583-03]). Wrong align => wrong
                            // offset AND stride => every element reads garbage. For a
                            // StructProperty this reads UScriptStruct::MinAlignment, which
                            // Scharf deliberately will not answer (it is a validation helper,
                            // not a layout oracle) — without it every struct-valued TMap would
                            // fall through to the size guess.
                            int32_t keyAlign = ResolveElementAlignment(
                                keyTypeName, fv.mapKeySize, fv.mapKeyStructAddr);
                            int32_t valAlign = ResolveElementAlignment(
                                valueTypeName, fv.mapValueSize, fv.mapValueStructAddr);
                            // alignof(TPair<K,V>) == max(alignof(K), alignof(V)); the stride
                            // must be a multiple of it or the TPair's trailing padding is
                            // dropped and every element past index 0 reads at a wrong address.
                            int32_t pairAlign = (keyAlign > valAlign) ? keyAlign : valAlign;
                            int32_t valOffset = Macht::ComputeMapValueOffset(
                                fv.mapKeySize, fv.mapValueSize, valAlign);
                            int32_t pairSize = valOffset + fv.mapValueSize;
                            int32_t stride = Macht::ComputeSetElementStride(pairSize, pairAlign);
                            fv.mapValueOffset = valOffset;
                            fv.mapStride = stride;   // publish the stride actually used
                            int read = 0;
                            for (int32_t idx = 0; idx < sa.MaxIndex && read < fv.mapCount && read < arrayLimit; ++idx) {
                                if (!Macht::IsSparseIndexAllocated(sa, idx)) continue;
                                uintptr_t elemAddr = sa.Data + static_cast<uintptr_t>(idx) * stride;
                                LiveFieldValue::ContainerElement ce;
                                ce.index = idx;
                                std::vector<uint8_t> keyBuf(fv.mapKeySize);
                                if (Macht::ReadBytesSafe(elemAddr, keyBuf.data(), fv.mapKeySize)) {
                                    ce.key = ElementText(keyProp, keyTypeName, keyBuf.data(), fv.mapKeySize,
                                                         fv.mapKeyStructAddr, elemAddr);
                                    std::string kh;
                                    int klen = (std::min)(fv.mapKeySize, 16);
                                    for (int h = 0; h < klen; ++h) {
                                        char hx[3]; snprintf(hx, sizeof(hx), "%02X", keyBuf[h]);
                                        kh += hx;
                                    }
                                    ce.keyHex = kh;
                                    if (keyTypeName == "ObjectProperty" || keyTypeName == "ClassProperty") {
                                        uintptr_t ptr = 0;
                                        memcpy(&ptr, keyBuf.data(), (std::min)(fv.mapKeySize, (int32_t)sizeof(ptr)));
                                        if (ptr) {
                                            ce.keyPtrAddr = ptr;
                                            ce.keyPtrName = GetName(ptr);
                                            uintptr_t cls = GetClass(ptr);
                                            if (cls) ce.keyPtrClassName = GetName(cls);
                                        }
                                    }
                                    if (keyTypeName == "NameProperty" && ce.key.empty()) {
                                        ce.key = ce.keyHex;
                                    }
                                } else {
                                    ce.key = "???";
                                }
                                std::vector<uint8_t> valBuf(fv.mapValueSize);
                                if (Macht::ReadBytesSafe(elemAddr + valOffset, valBuf.data(), fv.mapValueSize)) {
                                    ce.value = ElementText(valueProp, valueTypeName, valBuf.data(), fv.mapValueSize,
                                                           fv.mapValueStructAddr, elemAddr + valOffset);
                                    std::string vh;
                                    int vlen = (std::min)(fv.mapValueSize, 16);
                                    for (int h = 0; h < vlen; ++h) {
                                        char hx[3]; snprintf(hx, sizeof(hx), "%02X", valBuf[h]);
                                        vh += hx;
                                    }
                                    ce.valueHex = vh;
                                    if (valueTypeName == "ObjectProperty" || valueTypeName == "ClassProperty") {
                                        uintptr_t ptr = 0;
                                        memcpy(&ptr, valBuf.data(), (std::min)(fv.mapValueSize, (int32_t)sizeof(ptr)));
                                        if (ptr) {
                                            ce.valuePtrAddr = ptr;
                                            ce.valuePtrName = GetName(ptr);
                                            uintptr_t cls = GetClass(ptr);
                                            if (cls) ce.valuePtrClassName = GetName(cls);
                                        }
                                    }
                                } else {
                                    ce.value = "???";
                                }
                                fv.containerElements.push_back(std::move(ce));
                                ++read;
                            }
                            Sein::Debug("WALK:MapP", "Read %d/%d map entries for '%s'", read, fv.mapCount, fi.Name.c_str());
                        }
                        break;
                    }
                }
            }

            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle SetProperty: read TSet (TSparseArray of elements)
        if (fi.TypeName == "SetProperty") {
            Macht::TSparseArrayView sa;
            if (Macht::ReadTSparseArray(instanceAddr + fi.Offset, sa)) {
                fv.setCount = sa.MaxIndex - sa.NumFreeIndices;
                if (fv.setCount < 0) fv.setCount = 0;
                fv.setDataAddr = sa.Data;
                char buf[48];
                snprintf(buf, sizeof(buf), "%016llX %08X %08X",
                    static_cast<unsigned long long>(sa.Data), sa.MaxIndex, sa.NumFreeIndices);
                fv.hexValue = buf;
            } else if (DynOff::bCompactSets.load(std::memory_order_relaxed)) {
                if (ReadCompactSetCount(instanceAddr + fi.Offset, fv.setCount))   // [VND583-13] header only
                    fv.typedValue = "(compact TSet: " + std::to_string(fv.setCount) + " element(s), not decoded)";
                else
                    fv.typedValue = DescribeRefusedHeader("compact TSet", instanceAddr + fi.Offset, 16, fi.Offset);
            } else {
                fv.setCount = 0;
                fv.typedValue = DescribeRefusedHeader("TSet", instanceAddr + fi.Offset, kSparseArrayBytes, fi.Offset);
            }

            // Probe for ElementProp FProperty*
            if (DynOff::bUseFProperty) {
                static const int kProbeOffsets[] = { 0, 8, 4, 0xC, -4, -8, 0x10, -0x10 };
                for (int delta : kProbeOffsets) {
                    int tryOff = DynOff::FSTRUCTPROP_STRUCT + delta;
                    if (tryOff < 0) continue;
                    uintptr_t elemProp = 0;
                    if (!Macht::ReadSafe(fi.Address + tryOff, elemProp) || !elemProp) continue;
                    if (!Grimoire::IsUserspacePointer(elemProp)) continue;

                    std::string elemTypeName = GetFieldTypeName(elemProp);
                    if (elemTypeName.empty() || elemTypeName == "Unknown"
                        || elemTypeName.find("Property") == std::string::npos) continue;

                    fv.setElemType = elemTypeName;
                    // Validated like the Map twins and every ArrayProperty path — an
                    // unvalidated ELEMSIZE became a per-element std::vector size.
                    int32_t rawElemSize = 0;
                    Macht::ReadSafe<int32_t>(elemProp + DynOff::FPROPERTY_ELEMSIZE, rawElemSize);
                    fv.setElemSize = ValidateArrayElemSize(rawElemSize, elemTypeName);
                    Sein::Info("WALK:SetP", "FSetProperty ElementProp='%s'(%d) at delta=%d for '%s'",
                        elemTypeName.c_str(), fv.setElemSize, delta, fi.Name.c_str());

                    // If element is StructProperty, read UScriptStruct* for navigation
                    if (elemTypeName == "StructProperty") {
                        uintptr_t eStruct = 0;
                        if (Macht::ReadSafe(elemProp + DynOff::FSTRUCTPROP_STRUCT, eStruct) && eStruct) {
                            fv.setElemStructAddr = eStruct;
                            fv.setElemStructType = GetName(eStruct);
                            // Fallback: use UScriptStruct::PropertiesSize when ElementSize is 0
                            if (fv.setElemSize <= 0) {
                                int32_t propsSize = 0;
                                if (Macht::ReadSafe(eStruct + DynOff::USTRUCT_PROPSSIZE, propsSize) && propsSize > 0 && propsSize <= 65536) {
                                    fv.setElemSize = propsSize;
                                    Sein::Info("WALK:SetP", "Fallback: used PropertiesSize=%d for '%s' struct '%s'",
                                        propsSize, fi.Name.c_str(), fv.setElemStructType.c_str());
                                }
                            }
                        }
                    }

                    // Read inline element values if count is manageable
                    // [SET-STRIDE-ALIGN16-2026-12-23] A struct aligned to 16 pads its slot out further than its size
                    // says, and without the struct there is no alignment to ask: refused, as the TMap arm refuses.
                    if (elemTypeName == "StructProperty" && !fv.setElemStructAddr) {
                        if (fv.setCount > 0) fv.typedValue = "(TSet - FStructProperty::Struct unread, elements not read)";
                    } else if (fv.setCount > 0
                        && sa.Data && fv.setElemSize > 0) {
                        int32_t stride = Macht::ComputeSetElementStride(fv.setElemSize,
                            ResolveElementAlignment(elemTypeName, fv.setElemSize, fv.setElemStructAddr));
                        fv.setStride = stride;   // publish the stride actually used
                        int read = 0;
                        for (int32_t idx = 0; idx < sa.MaxIndex && read < fv.setCount && read < arrayLimit; ++idx) {
                            if (!Macht::IsSparseIndexAllocated(sa, idx)) continue;
                            uintptr_t elemAddr = sa.Data + static_cast<uintptr_t>(idx) * stride;
                            LiveFieldValue::ContainerElement ce;
                            ce.index = idx;
                            std::vector<uint8_t> elemBuf(fv.setElemSize);
                            if (Macht::ReadBytesSafe(elemAddr, elemBuf.data(), fv.setElemSize)) {
                                ce.key = ElementText(elemProp, elemTypeName, elemBuf.data(), fv.setElemSize,
                                                     fv.setElemStructAddr, elemAddr);
                                std::string eh;
                                int elen = (std::min)(fv.setElemSize, 16);
                                for (int h = 0; h < elen; ++h) {
                                    char hx[3]; snprintf(hx, sizeof(hx), "%02X", elemBuf[h]);
                                    eh += hx;
                                }
                                ce.keyHex = eh;
                                if (elemTypeName == "ObjectProperty" || elemTypeName == "ClassProperty") {
                                    uintptr_t ptr = 0;
                                    memcpy(&ptr, elemBuf.data(), (std::min)(fv.setElemSize, (int32_t)sizeof(ptr)));
                                    if (ptr) {
                                        ce.keyPtrAddr = ptr;
                                        ce.keyPtrName = GetName(ptr);
                                        uintptr_t cls = GetClass(ptr);
                                        if (cls) ce.keyPtrClassName = GetName(cls);
                                    }
                                }
                            } else {
                                ce.key = "???";
                            }
                            fv.containerElements.push_back(std::move(ce));
                            ++read;
                        }
                        Sein::Debug("WALK:SetP", "Read %d/%d set entries for '%s'", read, fv.setCount, fi.Name.c_str());
                    }
                    break;
                }
            } else {
                // UProperty mode (UE4 <4.25): USetProperty::ElementProp is a UProperty*. The family base, as in the
                // TArray arm above -- the element's Struct is read at it unprobed. [UPROP-CONTAINER-FLAT-2C]
                int baseOff = DynOff::FSTRUCTPROP_STRUCT;
                static const int kUPropProbeOffsets[] = { 0, 8, -8, 0x10, -0x10, 4, -4 };
                for (int delta : kUPropProbeOffsets) {
                    int tryOff = baseOff + delta;
                    if (tryOff < 0) continue;
                    uintptr_t elemProp = 0;
                    if (!Macht::ReadSafe(fi.Address + tryOff, elemProp) || !elemProp) continue;
                    if (!Grimoire::IsUserspacePointer(elemProp)) continue;

                    std::string elemTypeName = GetUPropertyTypeName(elemProp);
                    if (elemTypeName.empty() || elemTypeName.find("Property") == std::string::npos) continue;

                    fv.setElemType = elemTypeName;
                    // Validated like the Map twins and every ArrayProperty path — an
                    // unvalidated ELEMSIZE became a per-element std::vector size.
                    int32_t rawElemSize = 0;
                    Macht::ReadSafe<int32_t>(elemProp + DynOff::UPROPERTY_ELEMSIZE, rawElemSize);
                    fv.setElemSize = ValidateArrayElemSize(rawElemSize, elemTypeName);
                    Sein::Info("WALK:SetP", "USetProperty ElementProp='%s'(%d) at delta=%d for '%s'",
                        elemTypeName.c_str(), fv.setElemSize, delta, fi.Name.c_str());

                    if (elemTypeName == "StructProperty") {
                        uintptr_t eStruct = 0;
                        if (Macht::ReadSafe(elemProp + baseOff, eStruct) && eStruct) {
                            fv.setElemStructAddr = eStruct;
                            fv.setElemStructType = GetName(eStruct);
                            // Fallback: use UScriptStruct::PropertiesSize when ElementSize is 0
                            if (fv.setElemSize <= 0) {
                                int32_t propsSize = 0;
                                if (Macht::ReadSafe(eStruct + DynOff::USTRUCT_PROPSSIZE, propsSize) && propsSize > 0 && propsSize <= 65536) {
                                    fv.setElemSize = propsSize;
                                    Sein::Info("WALK:SetP", "Fallback: used PropertiesSize=%d for '%s' struct '%s'",
                                        propsSize, fi.Name.c_str(), fv.setElemStructType.c_str());
                                }
                            }
                        }
                    }

                    // [SET-STRIDE-ALIGN16-2026-12-23] as the FProperty arm above
                    if (elemTypeName == "StructProperty" && !fv.setElemStructAddr) {
                        if (fv.setCount > 0) fv.typedValue = "(TSet - FStructProperty::Struct unread, elements not read)";
                    } else if (fv.setCount > 0 && sa.Data && fv.setElemSize > 0) {
                        int32_t stride = Macht::ComputeSetElementStride(fv.setElemSize,
                            ResolveElementAlignment(elemTypeName, fv.setElemSize, fv.setElemStructAddr));
                        fv.setStride = stride;   // publish the stride actually used
                        int read = 0;
                        for (int32_t idx = 0; idx < sa.MaxIndex && read < fv.setCount && read < arrayLimit; ++idx) {
                            if (!Macht::IsSparseIndexAllocated(sa, idx)) continue;
                            uintptr_t elemAddr = sa.Data + static_cast<uintptr_t>(idx) * stride;
                            LiveFieldValue::ContainerElement ce;
                            ce.index = idx;
                            std::vector<uint8_t> elemBuf(fv.setElemSize);
                            if (Macht::ReadBytesSafe(elemAddr, elemBuf.data(), fv.setElemSize)) {
                                ce.key = ElementText(elemProp, elemTypeName, elemBuf.data(), fv.setElemSize,
                                                     fv.setElemStructAddr, elemAddr);
                                std::string eh;
                                int elen = (std::min)(fv.setElemSize, 16);
                                for (int h = 0; h < elen; ++h) {
                                    char hx[3]; snprintf(hx, sizeof(hx), "%02X", elemBuf[h]);
                                    eh += hx;
                                }
                                ce.keyHex = eh;
                                if (elemTypeName == "ObjectProperty" || elemTypeName == "ClassProperty") {
                                    uintptr_t ptr = 0;
                                    memcpy(&ptr, elemBuf.data(), (std::min)(fv.setElemSize, (int32_t)sizeof(ptr)));
                                    if (ptr) {
                                        ce.keyPtrAddr = ptr;
                                        ce.keyPtrName = GetName(ptr);
                                        uintptr_t cls = GetClass(ptr);
                                        if (cls) ce.keyPtrClassName = GetName(cls);
                                    }
                                }
                            } else {
                                ce.key = "???";
                            }
                            fv.containerElements.push_back(std::move(ce));
                            ++read;
                        }
                        Sein::Debug("WALK:SetP", "Read %d/%d set entries for '%s'", read, fv.setCount, fi.Name.c_str());
                    }
                    break;
                }
            }

            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle StructProperty: extract inner UScriptStruct* for navigation
        if (fi.TypeName == "StructProperty") {
            // Try the derived offset first, then probe nearby offsets
            static const int kStructPtrProbeOffsets[] = { 0, 4, -4, 8, -8, 0x10, -0x10 };
            bool found = false;
            const uint32_t probeEpoch = DynOff::g_propertyFamilyEpoch.load(std::memory_order_acquire);
            for (int delta : kStructPtrProbeOffsets) {
                int tryOffset = DynOff::FSTRUCTPROP_STRUCT + delta;
                if (tryOffset < 0) continue;
                uintptr_t candidate = 0;
                if (!Macht::ReadSafe(fi.Address + tryOffset, candidate) || !candidate) continue;
                // Skip obvious garbage addresses to avoid SEH faults
                if (!Grimoire::IsUserspacePointer(candidate)) continue;
                // Validate: must be a UScriptStruct, with an ASCII name. [STRUCTPROBE-ANY-NAME] The name alone
                // would stop this probe at delta 0 on any named object, before the struct beyond it.
                if (!IsScriptStructObject(candidate)) continue;
                std::string sname = GetName(candidate);
                if (Utf8Helpers::IsPlausibleNameStart(sname)) {
                    fv.structClassAddr = candidate;
                    fv.structTypeName  = sname;
                    fv.structDataAddr  = instanceAddr + fi.Offset;
                    if (delta != 0) {
                        Sein::Info("WALK:StructP", "FStructProperty::Struct at FField+0x%X (base=0x%X, delta=%d) for '%s' -> '%s'",
                            tryOffset, static_cast<int>(DynOff::FSTRUCTPROP_STRUCT), delta, fi.Name.c_str(),
                            sname.c_str());
                        // Persist the correction. This writer is NOT redundant with
                        // CorrectSubclassOffsets: that one probes {0,±4,±8,±0xC} and gives up on a
                        // class with no StructProperty, while this probes {0,±4,±8,±0x10} — so it
                        // is the only path that can land a ±0x10 layout.
                        //
                        // ⛔ Never write `DynOff::FSTRUCTPROP_STRUCT = tryOffset;` directly, which
                        // Grimoire.h forbids in as many words ("Never assign a member of this
                        // family directly"): it splits the family, so TArray element descriptors
                        // and every enum-name read 8 bytes off while struct reads look correct.
                        // Route it through the helper, under the same mutex CorrectSubclassOffsets
                        // uses, so the five names move together and the write is not a data race
                        // against the parallel walkers.
                        //
                        // Resetting FARRAYPROP_INNER to the base is intended and matches what
                        // CorrectSubclassOffsets already does: the ArrayProperty probe above is
                        // per-field and per-walk, not latched, so it re-corrects on the next array
                        // it meets.
                        {
                            const DynOff::FamilyWriteLock lk;
                            DynOff::ApplyPropertyFamily(DynOff::PropertyFamilyAtBase(tryOffset), lk);
                            MarkSubclassSlotConfirmed(DynOff::g_propertyFamilyEpoch.load(std::memory_order_acquire));
                        }
                    } else {
                        // [FRIEREN-PROBE-OVERRUN] A struct IN the slot is the same proof: on a family derived right --
                        // the usual case -- nothing is ever corrected, and without this the slot would stay unproven.
                        MarkSubclassSlotConfirmed(probeEpoch);
                    }
                    found = true;
                    break;
                }
            }
            if (!found) {
                Sein::Debug("WALK:StructP", "FStructProperty::Struct not found for '%s' (FField=0x%llX, probed 0x%X +/- 16)",
                    fi.Name.c_str(), static_cast<unsigned long long>(fi.Address),
                    static_cast<int>(DynOff::FSTRUCTPROP_STRUCT));
            }

            // Generate field-based preview using cached WalkClass data.
            // Much more accurate than InterpretValue's "interpret all bytes as floats".
            // previewLimit controls how many sub-fields to show (0 = skip preview entirely).
            if (found && fv.structClassAddr && previewLimit > 0) {
                // Memoized, but NOT free: WalkClass returns ClassInfo BY VALUE, so a
                // cache HIT is a hash lookup plus a deep copy of the flattened super
                // chain (Fields carries the whole inheritance chain — 100-300 FieldInfo
                // x 14 std::string on an ordinary Actor subclass). This sits in a
                // per-field loop, so the copy is paid once per struct field.
                // Not switched to WalkClassEx's by-reference form: the enclosing block
                // is itself calibrating DynOff::FSTRUCTPROP_STRUCT, and WalkClassEx runs
                // CorrectSubclassOffsets, which writes that same global.
                ClassInfo si = WalkClass(fv.structClassAddr);
                uintptr_t structBase = instanceAddr + fi.Offset;

                // Bulk read struct bytes — single cross-process read for both
                // preview AND hex display.
                int32_t readSize = fi.Size;
                if (readSize <= 0 || readSize > 1024) {
                    readSize = si.PropertiesSize;
                    if (readSize <= 0 || readSize > 1024) readSize = 0;
                }
                std::vector<uint8_t> structBuf;
                bool hasBuf = false;
                if (readSize > 0) {
                    structBuf.resize(readSize, 0);
                    hasBuf = Macht::ReadBytesSafe(structBase, structBuf.data(), readSize);
                    if (!hasBuf) fv.typedValue = DescribeUnreadableField("struct", fi.Offset);
                }

                // Preview: one shared decoder, so this path and every container /
                // preview / DataTable path cannot drift apart.
                if (hasBuf) {
                    std::string preview = InterpretStructByLayout(
                        structBuf.data(), readSize, si, previewLimit);
                    if (!preview.empty()) fv.typedValue = preview;
                }

                // Hex display: reuse bulk-read buffer (no second ReadBytesSafe)
                int32_t hexSize = (readSize <= 256) ? readSize : 0;
                if (hexSize > 0 && hasBuf) {
                    fv.size = hexSize;
                    std::string hex;
                    hex.reserve(hexSize * 2);
                    for (int i = 0; i < hexSize; ++i) {
                        char hx[3]; snprintf(hx, sizeof(hx), "%02X", structBuf[i]);
                        hex += hx;
                    }
                    fv.hexValue = hex;
                }
                result.fields.push_back(std::move(fv));
                continue;
            }
            // Fall through to generic scalar handler if struct not resolved
        }

        // BoolProperty: extract FieldMask/ByteOffset for bitfield display
        if (fi.TypeName == "BoolProperty") {
            ReadBoolLayout(fi.Address, fv);
            uint8_t rawByte = 0;
            if (Macht::ReadSafe(instanceAddr + fi.Offset + fv.boolByteOffset, rawByte)) PutBoolValue(rawByte, fv);
            else fv.typedValue = DescribeUnreadableField("bool", fi.Offset + fv.boolByteOffset);

            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle EnumProperty: read underlying int, resolve via UEnum
        if (fi.TypeName == "EnumProperty") {
            const uintptr_t enumPtr = ReadPropertyEnum(fi.Address, fi.TypeName);   // [ENUMSLOT-ANY-NAME]

            // Validate enum size: FPROPERTY_ELEMSIZE can be garbage for fields in
            // UScriptStruct layouts. Default to 1 (uint8, most common for BP enums).
            int32_t enumSize = fi.Size;
            if (enumSize != 1 && enumSize != 2 && enumSize != 4 && enumSize != 8)
                enumSize = 1;

            // Read raw value based on validated size.
            // ⛔ THE RETURN IS LOAD-BEARING, and 0 is the WORST possible default here. On a
            // faulted read rawVal stays 0, and 0 is not "unknown" to anything downstream:
            // `ResolveEnumValue(enumPtr, 0)` answers with the NAME of enumerator 0 — for a BP
            // enum usually "None" or the first entry — and the hex below would render "00". Both
            // are affirmative claims about memory nobody could read, and both are
            // indistinguishable from a field that genuinely holds 0. The same hazard as the
            // InterfaceProperty handler above; `BoolProperty` three blocks up builds hex and
            // typedValue INSIDE `if (Macht::ReadSafe(...))`.
            uint8_t valueBytes[8] = {};
            const bool okVal = Macht::ReadBytesSafe(instanceAddr + fi.Offset, valueBytes, enumSize);

            fv.size = enumSize;
            // ⭐ REFUSE THE VALUE, KEEP THE METADATA. The UEnum* was read from the FIELD
            // (fi.Address), not from the instance, so the CE DropDownList metadata is still
            // sound when the instance byte is not — `enum_addr` / `enum_entries` cross the wire
            // on their own gate. `enum_name` / `enum_value` are gated on enumName, so leaving it
            // empty is what stops the un-set 0 being published as a value.
            if (enumPtr) {
                fv.enumAddr = enumPtr;
                fv.enumEntries = GetEnumEntries(enumPtr);
            }
            if (!okVal) {
                fv.typedValue = DescribeUnreadableField("enum", fi.Offset);
                result.fields.push_back(std::move(fv));
                continue;
            }

            const int64_t rawVal = ReadEnumNamed(valueBytes, enumSize, NamesOf(enumPtr), fv.enumName,
                                                 enumPtr && IsUnsignedEnum(fi.Address, fi.TypeName));
            fv.enumValue = rawVal;
            fv.typedValue = fv.enumName.empty() ? std::to_string(rawVal) : fv.enumName;

            // Populate hex — INSIDE the read's own success test, the shape
            // `ReadDelegateArrayElements` and `BoolProperty` both use. It reads the SAME
            // enumSize bytes at the SAME address the value read just cleared, so `okVal` already
            // implies it: the gate is here so the two cannot drift apart, not because a case is
            // known where they disagree. Cheap, and the alternative is the defect above.
            uint8_t buf[8] = {};
            if (Macht::ReadBytesSafe(instanceAddr + fi.Offset, buf, enumSize)) {
                std::string hex;
                hex.reserve(enumSize * 2);
                for (int i = 0; i < enumSize; ++i) { char hx[3]; snprintf(hx, sizeof(hx), "%02X", buf[i]); hex += hx; }
                fv.hexValue = hex;
            }
            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle ByteProperty: check if it has a UEnum* (byte-sized enum)
        if (fi.TypeName == "ByteProperty") {
            const uintptr_t enumPtr = ReadPropertyEnum(fi.Address, fi.TypeName);   // a UEnum, or 0
            if (enumPtr) {
                {
                    // Same gate, same reason, as the EnumProperty handler above: a faulted read
                    // leaves rawVal at 0, which this block would publish as the NAME of
                    // enumerator 0 plus a hex column reading "00". The UEnum* metadata came from
                    // the FField and survives; only the value is refused.
                    uint8_t rawVal = 0;
                    const bool okVal = Macht::ReadSafe(instanceAddr + fi.Offset, rawVal);
                    fv.enumAddr = enumPtr;
                    fv.enumEntries = GetEnumEntries(enumPtr);
                    if (!okVal) {
                        fv.typedValue = DescribeUnreadableField("byte enum", fi.Offset);
                        result.fields.push_back(std::move(fv));
                        continue;
                    }
                    fv.enumValue = rawVal;
                    fv.enumName = ResolveEnumValue(enumPtr, rawVal);
                    fv.typedValue = fv.enumName.empty() ? std::to_string(rawVal) : fv.enumName;
                    char hx[3];
                    snprintf(hx, sizeof(hx), "%02X", rawVal);
                    fv.hexValue = hx;
                    result.fields.push_back(std::move(fv));
                    continue;
                }
            }
            // Fall through to generic scalar handling below
        }

        // Handle StrProperty / FUtf8StrProperty / FAnsiStrProperty: read the
        // string container → UTF-8. UE5.5+ added the 1-byte Utf8/Ansi variants
        // (FFieldClass names "Utf8StrProperty" / "AnsiStrProperty"); they share
        // FString's header but use ReadFUtf8String for the 1-byte payload.
        {
            const bool isWideStr = (fi.TypeName == "StrProperty");
            const bool isByteStr = (fi.TypeName == "Utf8StrProperty" ||
                                    fi.TypeName == "AnsiStrProperty");
            if (isWideStr || isByteStr) {
                fv.strValue = isWideStr ? ReadFString(instanceAddr, fi.Offset)
                                        : ReadFUtf8String(instanceAddr, fi.Offset);
                fv.typedValue = !fv.strValue.empty() ? fv.strValue
                    : StringValueReadable(fi.TypeName, instanceAddr + fi.Offset)
                        ? "(empty)" : DescribeUnreadableField("string", fi.Offset);
                // Hex of the TArray header (Data ptr + Count)
                uintptr_t strData = 0;
                int32_t strCount = 0;
                if (Macht::ReadSafe(instanceAddr + fi.Offset, strData)
                    && Macht::ReadSafe(instanceAddr + fi.Offset + 8, strCount)) {
                    char buf[48];
                    snprintf(buf, sizeof(buf), "%016llX %08X",
                        static_cast<unsigned long long>(strData), strCount);
                    fv.hexValue = buf;
                }
                result.fields.push_back(std::move(fv));
                continue;
            }
        }

        // Verse property types (UEFN / Verse-authored content). WHICH names appear is a
        // build-flag question, and the DEFAULT is not the Verse VM: UBT's
        // TargetRules.bUseVerseBPVM defaults to TRUE, which yields WITH_VERSE_BPVM=1 and
        // WITH_VERSE_VM=0. VValue/VRestValue/VCell are compiled ONLY under
        // WITH_VERSE_VM=1 (and of those three only VRestValueProperty is ever emitted --
        // nothing in the engine constructs an FVValueProperty). In a default BPVM build
        // the same UPROPERTY comes out as "VerseDynamicProperty" instead, and the
        // VerseCell codegen case does not exist. Only VerseStringProperty -- which wraps
        // Verse::FNativeString -- is unconditional. None of these is a plain
        // FString/scalar, so label them and show the raw pointer rather than
        // mis-decoding. (Recognized-but-not-decoded; safe.)
        // Deliberately NOT matched here: "VerseDynamicProperty" and "VerseClassProperty"
        // (an FClassProperty subclass, also unguarded). Both fall through to the generic
        // hex path, which is safe, and no injectable Verse title exists to verify a
        // decoder against.
        if (fi.TypeName == "VValueProperty"  || fi.TypeName == "VRestValueProperty" ||
            fi.TypeName == "VCellProperty"   || fi.TypeName == "VerseStringProperty") {
            fv.typedValue = "(Verse: " + fi.TypeName + ")";
            uintptr_t vptr = 0;
            if (Macht::ReadSafe(instanceAddr + fi.Offset, vptr)) {
                char buf[20];
                snprintf(buf, sizeof(buf), "%016llX", static_cast<unsigned long long>(vptr));
                fv.hexValue = buf;
            } else {
                fv.typedValue = DescribeUnreadableField(fi.TypeName.c_str(), fi.Offset);
            }
            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle TextProperty: FText = { ITextData* Data; ... } -- Data sits at +0x00 in
        // every version; only the tail after it changed at UE 5.4 (see ReadFTextString).
        // Dereference Data pointer, then probe for FString at common offsets within ITextData.
        if (fi.TypeName == "TextProperty") {
            fv.strValue = ReadFTextString(instanceAddr + fi.Offset);
            fv.typedValue = !fv.strValue.empty() ? fv.strValue
                : StringValueReadable(fi.TypeName, instanceAddr + fi.Offset)
                    ? "(empty)" : DescribeUnreadableField("text", fi.Offset);

            // Hex: show the ITextData pointer
            uintptr_t textDataPtr = 0;
            if (Macht::ReadSafe(instanceAddr + fi.Offset, textDataPtr)) {
                char buf[20];
                snprintf(buf, sizeof(buf), "%016llX", static_cast<unsigned long long>(textDataPtr));
                fv.hexValue = buf;
            }
            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle DelegateProperty: single FScriptDelegate = { FWeakObjectPtr(8B), FName(4/8/12B) }
        if (fi.TypeName == "DelegateProperty") {
            int fnameSize = DynOff::SizeofFName();
            uintptr_t fieldAddr = instanceAddr + fi.Offset;

            // ⚠ A STANDALONE FScriptDelegate is the PADDED unicast type
            // (`TScriptDelegate<FNotThreadSafeDelegateMode>`), unlike the elements of a
            // multicast's invocation list. fi.Size is the engine's own sizeof for it.
            const int32_t dPad =
                DynOff::DelegatePadFromElementSize(fi.Size, 8 + fnameSize);
            if (dPad < 0) {
                // ⛔ Log the refusal with the WALK warning naming the size, as the array arms
                // do: without it a refusal here leaves no trace in any log at all.
                Sein::Warn("WALK", "DelegateProperty '%s': ElementSize=%d is neither %d nor %d "
                                   "(+detector) -- refusing to read the delegate",
                           fi.Name.c_str(), fi.Size, 8 + fnameSize,
                           DynOff::DelegatePaddedSize(8 + fnameSize));
                fv.typedValue = "(delegate — unexpected ElementSize "
                              + std::to_string(fi.Size) + ", not read)";
                result.fields.push_back(std::move(fv));
                continue;
            }
            fv.delegatePad = dPad;    // exporters must add this before reading the leaf
            fieldAddr += dPad;

            // ⛔ BOTH RETURNS ARE LOAD-BEARING. On a faulted read objIdx/serial stay 0, the
            // weak pointer resolves to null, funcName comes back empty, and the field would
            // publish the AFFIRMATIVE "(unbound)" — a claim that this delegate provably has no
            // target, made over memory nobody could read.
            int32_t objIdx = 0, serial = 0;
            const bool okIdx    = Macht::ReadSafe(fieldAddr,     objIdx);
            const bool okSerial = Macht::ReadSafe(fieldAddr + 4, serial);
            if (!okIdx || !okSerial || !SpanReadable(fieldAddr + 8, fnameSize)) {
                fv.typedValue = "(delegate — unreadable)";
                result.fields.push_back(std::move(fv));
                continue;
            }
            uintptr_t target = ResolveWeakObjectPtr(objIdx, serial);
            std::string funcName = ReadFName(fieldAddr + 8);

            std::string targetName;
            if (target) {
                targetName = GetName(target);
                fv.ptrValue = target;
                fv.ptrName = targetName;
                uintptr_t cls = GetClass(target);
                if (cls) {
                    fv.ptrClassName = GetName(cls);
                    fv.ptrClassAddr = cls;
                }
            }
            fv.typedValue = DescribeDelegateBinding(target, targetName, objIdx, serial, funcName);   // [R7-B-04]

            // Hex: all fi.Size bytes from the field's own offset -- the detector, then the FWeakObjectPtr + FName.
            std::vector<uint8_t> buf(static_cast<size_t>(fi.Size), 0);
            if (Macht::ReadBytesSafe(fieldAddr - dPad, buf.data(), fi.Size))
                fv.hexValue = DynOff::DelegateHex(buf.data(), fi.Size, dPad);
            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle OptionalProperty (UE 5.3+): TOptional<T>. [A2-TOPTIONAL-INTRUSIVE]
        // UE's own rule (UE 5.8 PropertyOptional.h, FOptionalPropertyLayout::CalcSize): when the
        // value property has an intrusive unset state the optional IS sizeof(T); otherwise it is
        // Align(sizeof(T) + 1, alignof(T)) with the bIsSet byte at +sizeof(T). WHICH types are
        // intrusive varies by version and by flag (containers and FString/FName/FText from 5.5,
        // objects only under CPF_NonNullable), so it is read from the SIZE -- see
        // Ubel::ClassifyOptionalLayout -- and never assumed from the inner type's name. The
        // name-based belief published a reset TOptional<AActor*>'s stale pointer, showed one set
        // to null as (unset), and read a container optional's flag from the NEXT property's byte.
        if (fi.TypeName == "OptionalProperty") {
            uintptr_t fieldAddr = instanceAddr + fi.Offset;
            // The wrapped value property, its size and alignment, and the layout they imply.
            const OptionalLayoutInfo ol = ResolveOptionalLayout(fi.Address, fi.Size, fi.innerType);
            const uintptr_t   innerProp = ol.innerProp;
            const std::string innerTn   = ol.innerType;
            const int32_t     innerSize = ol.innerSize;

            const bool isObjectLike = innerTn == "ObjectProperty"
                                   || innerTn == "ClassProperty"
                                   || innerTn == "InterfaceProperty";
            const bool isWeakLike   = innerTn == "WeakObjectProperty"
                                   || innerTn == "SoftObjectProperty"
                                   || innerTn == "SoftClassProperty"
                                   || innerTn == "LazyObjectProperty";
            // Heap-backed types whose UE definitions specialize TOptional via
            // FIntrusiveUnsetOptionalState (see Misc/Optional.h ::IsSet) — the
            // "set" flag is stored *inside* T's normal fields rather than as a
            // trailing byte. Reading bIsSet at field+sizeof(T) lands on the
            // next UPROPERTY's memory and produces both false positives (e.g.
            // OptionalText hex all zeros yet flagged set) and false negatives
            // depending on neighbour layout.
            //
            //   FString  : Data backing TArray uses Max == -1 as sentinel
            //              (UnrealString.h.inl line ~212). Layout
            //              { TCHAR* Data(8B), int32 Num(4B), int32 Max(4B) }
            //              → check int32 at field+12.
            //   FName    : ComparisonIndex == 0xFFFFFFFF when unset
            //              (NameTypes.h line ~76). Layout
            //              { uint32 ComparisonIndex(4B), uint32 Number(4B) }
            //              → check uint32 at field+0.
            //   FText    : TextData (TSharedPtr-shaped pointer) == nullptr
            //              when unset (Internationalization/Text.h line ~837).
            //              Layout starts with the pointer → check uintptr at
            //              field+0.
            // [VND9-04] Any of the three string properties: one { Data, Num, Max } template, one unset state.
            const bool isStrInner   = StringPropertyWidth(innerTn) != 0;
            const bool isNameInner  = (innerTn == "NameProperty");
            const bool isTextInner  = (innerTn == "TextProperty");

            bool isSet = false;
            // ⛔ EVERY DISCRIMINATOR READ BELOW IS LOAD-BEARING, and the two directions are both
            // wrong. `(unset)` is an AFFIRMATIVE claim that this TOptional provably holds no
            // value — the same claim `(unbound)` makes for a delegate — and on a faulted
            // read the object/weak/text/flag arms all fall into it. The FString and FName arms
            // fail the OTHER way: their sentinels are -1 and 0xFFFFFFFF, so a faulted read's 0
            // reads as SET, and the field then publishes `""` or `(set)` for memory nobody
            // could read. The hex block at the end of this handler gates on its own
            // ReadBytesSafe, so an ungated read here shows as the value column and the hex
            // column disagreeing — the same tell as in the InterfaceProperty handler above.
            bool okProbe = true;

            // [A2-TOPTIONAL-INTRUSIVE] The discriminator is the LAYOUT's:
            //   * TRAILING FLAG -- bIsSet at +sizeof(T). A reset optional keeps its old value bytes,
            //     so the value is decoded below ONLY when the flag is set.
            //   * INTRUSIVE -- T's own unset state: TArray / FString ArrayMax == -1 at +12, FName
            //     ComparisonIndex == ~0u, FText TextData == null, a non-nullable object == null.
            //     Any other intrusive type (TSet / TMap, whose unset state differs between UE 5.8's
            //     sparse and compact sets; a struct; ...) is REFUSED, never guessed.
            //   * a size that fits neither -- REFUSED.
            std::string refusal;
            if (ol.layout == OptionalLayout::Unknown) {
                char why[112];
                snprintf(why, sizeof(why), "(optional layout not recognised: size %d, value %d)",
                         fi.Size, innerSize);
                refusal = why;
            } else if (ol.layout == OptionalLayout::TrailingFlag) {
                uint8_t bIsSet = 0;
                okProbe = Macht::ReadSafe(fieldAddr + innerSize, bIsSet);
                isSet = (bIsSet != 0);
            } else if (isStrInner || innerTn == "ArrayProperty") {
                int32_t arrayMax = 0;
                // ⚠ THE DANGEROUS DIRECTION: the sentinel is -1, so a faulted read's 0 means SET.
                okProbe = Macht::ReadSafe(fieldAddr + 12, arrayMax);
                isSet = (arrayMax != -1);
            } else if (isNameInner) {
                uint32_t compIdx = 0;
                // ⚠ Same dangerous direction: the sentinel is 0xFFFFFFFF, so 0 = SET.
                okProbe = Macht::ReadSafe(fieldAddr, compIdx);
                isSet = (compIdx != 0xFFFFFFFFu);
            } else if (isTextInner) {
                uintptr_t textData = 0;
                okProbe = Macht::ReadSafe(fieldAddr, textData);
                isSet = (textData != 0);
            } else if (innerTn == "ObjectProperty" || innerTn == "ClassProperty") {
                // Intrusive only under CPF_NonNullable, where null IS the unset state.
                uintptr_t ptr = 0;
                okProbe = Macht::ReadSafe(fieldAddr, ptr);
                isSet = (ptr != 0);
            } else {
                refusal = "(optional: the unset state of an intrusive " + innerTn + " is not decoded)";
            }

            // [R7-B-02] The weak value's raw pair, kept for the null / null (stale) label below.
            int32_t optWeakIdx = 0, optWeakSerial = 0;
            bool optWeakRead = false;
            // [R7-B-04] ...and its [garbage] tag, which the display builder below appends (it overwrites typedValue
            // for every resolved target, so typedValue is not the place for it).
            const char* optWeakTag = "";

            // Decode the value only for a SET optional whose discriminator was read -- never a
            // reset optional's leftover bytes.
            if (refusal.empty() && okProbe && isSet) {
                auto fillPtr = [&](uintptr_t p) {
                    fv.ptrValue = p;
                    fv.ptrName  = GetName(p);
                    uintptr_t cls = GetClass(p);
                    if (cls) {
                        fv.ptrClassName = GetName(cls);
                        fv.ptrClassAddr = cls;
                    }
                };
                if (isObjectLike) {
                    uintptr_t ptr = 0;
                    if (Macht::ReadSafe(fieldAddr, ptr) && ptr) fillPtr(ptr);
                } else if (isWeakLike) {
                    // Embedded FWeakObjectPtr at field+0.
                    int32_t& objIdx = optWeakIdx;
                    int32_t& serial = optWeakSerial;
                    if (Macht::ReadSafe(fieldAddr, objIdx) && Macht::ReadSafe(fieldAddr + 4, serial)) {
                        optWeakRead = true;
                        if (uintptr_t resolved = ResolveWeakObjectPtr(objIdx, serial)) {
                            fillPtr(resolved);
                            fv.ptrViaHandle = true;   // [CEXML-HANDLE-HOP] "OptionalProperty" alone hides it
                            optWeakTag = WeakTargetGarbageTag(resolved, objIdx);   // [VND583-06] [R7-B-04]
                        }
                    }
                } else if (isStrInner) {
                    std::string s = ReadStringPropertyAt(innerTn, fieldAddr, 0);   // at the inner type's width
                    if (!s.empty()) fv.strValue = std::move(s);
                } else if (isNameInner) {
                    std::string n = ReadFName(fieldAddr);
                    if (!n.empty()) fv.strValue = std::move(n);
                } else if (isTextInner) {
                    // FText display: ReadFTextString follows the ITextData* at
                    // FText+0 -- the SAME decoder the plain TextProperty path uses.
                    std::string s = ReadFTextString(fieldAddr);
                    if (!s.empty()) fv.strValue = std::move(s);
                }
            }

            // Inner-struct surfacing: when the wrapped T is a StructProperty
            // and the value is set, expose the same {structClassAddr,
            // structDataAddr, structTypeName} triple that single-value
            // StructProperty fields produce. This drives Live Walker
            // drill-down and CE XML / CSX export through the standard
            // struct path — no additional field on LiveFieldValue required.
            //
            // Layout reminder: the value lives at fieldAddr+0 in BOTH layouts
            // (same as the bare struct case). An intrusive struct optional is
            // refused above, so only a set trailing-flag one reaches here.
            //
            // Address Finder + Find Refs descend through OptionalProperty
            // mirroring StructProperty (see Aura.cpp::CollectContainersRecursive
            // and CollectRefMetaRecursive), so a UObject pointer buried
            // inside an Optional<Struct> still surfaces in the reverse scan.
            const bool isStructInner = (innerTn == "StructProperty");
            bool gotStructPreview = false;
            if (isStructInner && isSet && innerProp) {
                // Probe FStructProperty::Struct (UScriptStruct*) on the inner
                // FProperty. Mirrors the single-StructProperty handler's
                // probe so we self-correct mis-detected DynOff offsets.
                static const int kStructPtrProbeOffsets[] = {
                    0, 4, -4, 8, -8, 0x10, -0x10
                };
                for (int delta : kStructPtrProbeOffsets) {
                    int tryOff = DynOff::FSTRUCTPROP_STRUCT + delta;
                    if (tryOff < 0) continue;
                    uintptr_t candidate = 0;
                    if (!Macht::ReadSafe(innerProp + tryOff, candidate)
                        || !candidate) continue;
                    if (!IsScriptStructObject(candidate)) continue;   // [OPTSTRUCT-ANY-NAME] as ResolveOptionalLayout
                    std::string sname = GetName(candidate);
                    if (!Utf8Helpers::IsPlausibleNameStart(sname))
                        continue;
                    fv.structClassAddr = candidate;
                    fv.structTypeName  = sname;
                    fv.structDataAddr  = fieldAddr;
                    break;
                }

                // Inline preview from cached WalkClass (matches single-value
                // StructProperty path: bulk-read the struct, format the first
                // `previewLimit` scalar sub-fields).
                if (fv.structClassAddr && previewLimit > 0) {
                    // Memoized, and a HIT still deep-copies the flattened super chain —
                    // WalkClass returns by value. Sibling of the array-element preview
                    // above; same per-element loop, same cost.
                    ClassInfo si = WalkClass(fv.structClassAddr);
                    int32_t readSize = innerSize;
                    if (readSize <= 0 || readSize > 1024) {
                        readSize = si.PropertiesSize;
                        if (readSize <= 0 || readSize > 1024) readSize = 0;
                    }
                    std::vector<uint8_t> structBuf;
                    bool hasBuf = false;
                    if (readSize > 0) {
                        structBuf.resize(readSize, 0);
                        hasBuf = Macht::ReadBytesSafe(fieldAddr,
                                                     structBuf.data(),
                                                     readSize);
                    }

                    // [A2-STRUCT-PREVIEW-BOOLMASK] THE shared decoder, not a hand copy: a copy
                    // drifts, reading a packed bool as its whole byte or knowing fewer scalar
                    // widths than InterpretStructByLayout.
                    std::string preview = hasBuf
                        ? InterpretStructByLayout(structBuf.data(), readSize, si, previewLimit)
                        : std::string();
                    if (!preview.empty()) {
                        fv.typedValue = preview;   // already "{...}"
                        gotStructPreview = true;
                    }
                }
            }

            // Build display string.
            // ⛔ THE REFUSAL COMES FIRST, BEFORE BOTH "(unset)" AND "(set)". Whichever way
            // the sentinel test happened to fall, a discriminator we could not read decides
            // nothing -- see the block comment on okProbe above.
            if (!refusal.empty()) {
                fv.typedValue = refusal;   // the set state could not be decided; say why
            } else if (!okProbe) {
                fv.typedValue = DescribeUnreadableField("optional", fi.Offset);
            } else if (!isSet) {
                fv.typedValue = "(unset)";
            } else if (isObjectLike || isWeakLike) {
                if (!fv.ptrName.empty()) {
                    fv.typedValue = (fv.ptrClassName.empty()
                        ? fv.ptrName
                        : fv.ptrName + " (" + fv.ptrClassName + ")") + optWeakTag;   // [R7-B-04]
                } else if (isWeakLike && fv.ptrValue) {
                    // [R7-B-04] Resolved, but the name did not read: set, and still tagged -- not "null".
                    fv.typedValue = std::string("(set)") + optWeakTag;
                } else if (innerTn == "SoftObjectProperty" || innerTn == "SoftClassProperty") {
                    // [R7-S1] A soft pointer's value is its PATH. The embedded weak pair is only a cache that
                    // TPersistentObjectPtr fills on Get(), so {0, 0} means "not loaded", not "null" -- the same
                    // path-first display the top-level soft reader uses.
                    const std::string path = ReadSoftObjectPath(fieldAddr + SoftPathOffset(innerSize));
                    fv.typedValue = path.empty() ? "(none)" : path;
                } else if (innerTn == "LazyObjectProperty") {
                    // [R7-S1] Likewise a lazy pointer's value is its GUID.
                    const uintptr_t g = fieldAddr + LazyGuidOffset(innerSize);
                    uint32_t ga = 0, gb = 0, gc = 0, gd = 0;
                    if (Macht::ReadSafe(g, ga) && Macht::ReadSafe(g + 4, gb) && Macht::ReadSafe(g + 8, gc)
                        && Macht::ReadSafe(g + 12, gd)) {
                        char gs[48];
                        snprintf(gs, sizeof(gs), "{%08X-%08X-%08X-%08X}", ga, gb, gc, gd);
                        fv.typedValue = gs;
                    } else {
                        fv.typedValue = DescribeUnreadableField("optional", fi.Offset);
                    }
                } else if (isWeakLike) {
                    // [R7-B-02] A WEAK pointer (soft / lazy took their own arms above): the rule every weak
                    // reader uses -- serial 0 is null, a dead serial is null (stale). It said "(stale)" for both,
                    // including a pointer explicitly set to null.
                    fv.typedValue = optWeakRead ? UnresolvedWeakLabel(optWeakIdx, optWeakSerial)
                                                : DescribeUnreadableField("optional", fi.Offset);
                } else {
                    // A TOptional<UObject*> can be SET to null; that is not "(unset)".
                    fv.typedValue = fv.ptrValue ? "(set)" : "(set: null)";
                }
            } else if (gotStructPreview) {
                // Struct preview already populated fv.typedValue above.
            } else if (isStructInner) {
                // Struct inner but no scalar sub-fields previewable — at
                // least confirm the wrapper type rather than rendering
                // garbage via InterpretValue("StructProperty", ...).
                fv.typedValue = fv.structTypeName.empty()
                    ? "(set)"
                    : "{" + fv.structTypeName + "}";
            } else if (isStrInner || isTextInner) {
                // FString / FText: surface the resolved contents in quotes,
                // matching the bare StrProperty / TextProperty single-value
                // display. Empty contents stay quoted as "" so the user sees
                // "set but empty" rather than mis-reading as "(set)".
                fv.typedValue = "\"" + fv.strValue + "\"";
            } else if (isNameInner) {
                fv.typedValue = fv.strValue.empty() ? "(set)" : fv.strValue;
            } else if (innerSize > 0) {
                std::vector<uint8_t> buf(innerSize, 0);
                if (Macht::ReadBytesSafe(fieldAddr, buf.data(), innerSize)) {
                    std::string interp = ElementText(innerProp, innerTn, buf.data(), innerSize, 0, fieldAddr);
                    fv.typedValue = interp.empty() ? "(set)" : interp;
                } else {
                    fv.typedValue = "(set)";
                }
            } else {
                fv.typedValue = "(set)";
            }

            // Hex over reported size (defensive cap; struct inners may push
            // sizeof(TOptional<T>) above the 64B scalar cap, so allow up to
            // 256B when we know the inner is a sized struct).
            int32_t hexCap = isStructInner ? 256 : 64;
            int32_t showBytes = (fi.Size > 0 && fi.Size <= hexCap) ? fi.Size : 0;
            if (showBytes > 0) {
                std::vector<uint8_t> rawBuf(showBytes, 0);
                if (Macht::ReadBytesSafe(fieldAddr, rawBuf.data(), showBytes)) {
                    std::string hex;
                    hex.reserve(showBytes * 2);
                    for (auto b : rawBuf) {
                        char hx[3];
                        snprintf(hx, sizeof(hx), "%02X", b);
                        hex += hx;
                    }
                    fv.hexValue = hex;
                }
            }

            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle MulticastSparseDelegateProperty:
        // Field stores only `FSparseDelegate { uint8 bIsBound; }` — actual
        // FScriptDelegate bindings live in CoreUObject's static
        //   FSparseDelegateStorage::SparseDelegates :
        //     TMap<UObjectBase*, TMap<FName, TSharedPtr<FMulticastScriptDelegate>>>
        //
        // When the AOB resolver finds the static (Genau::FindSparseDelegateStorage),
        // we walk it via Aura::WalkSparseDelegateBindings and surface the
        // bindings using the same implicit-DelegateProperty-array layout as
        // MulticastInline/MulticastDelegate so drill-down + CE XML / CSX export
        // work uniformly. Falls back to the bound-flag-only string when:
        //   - bIsBound = 0 (nothing to look up)
        //   - AOB scan failed (older / unsupported builds)
        //   - the live outer key does not look like a raw pointer (the walker's
        //     runtime shape probe; guards a hypothetical FObjectKey-keyed build)
        if (fi.TypeName == "MulticastSparseDelegateProperty") {
            uintptr_t fieldAddr = instanceAddr + fi.Offset;
            uint8_t bIsBound = 0;
            if (!Macht::ReadSafe(fieldAddr, bIsBound)) {
                fv.typedValue = DescribeUnreadableField("sparse delegate", fi.Offset);
                result.fields.push_back(std::move(fv));
                continue;
            }

            // Hex over the property's reported size (typically 1, sometimes
            // padded to 4 or 8). Cap defensively so a garbage size doesn't
            // make us read megabytes.
            int32_t showBytes = (fi.Size > 0 && fi.Size <= 16) ? fi.Size : 1;
            std::vector<uint8_t> rawBuf(showBytes, 0);
            if (Macht::ReadBytesSafe(fieldAddr, rawBuf.data(), showBytes)) {
                std::string hex;
                hex.reserve(showBytes * 2);
                for (auto b : rawBuf) {
                    char hx[3];
                    snprintf(hx, sizeof(hx), "%02X", b);
                    hex += hx;
                }
                fv.hexValue = hex;
            }

            if (!bIsBound) {
                fv.typedValue = "(sparse, unbound)";
                result.fields.push_back(std::move(fv));
                continue;
            }

            // Try to walk the storage. arrayLimit caps how many bindings we
            // load inline; the implicit array stays drillable past that limit
            // via the standard read_array_elements pipe path.
            Aura::SparseDelegateResult sr = Aura::WalkSparseDelegateBindings(
                instanceAddr, fi.Name, arrayLimit);

            if (!sr.resolved || !sr.supported || !sr.ownerFound || !sr.nameFound) {
                // Couldn't resolve — surface the original bound-flag string so
                // the user still knows the field is bound, just opaque.
                if (!sr.supported) {
                    // A key shape we cannot read (a fork that does not key it by raw pointer), or a compact-set
                    // build [R7-A-01]: either way the storage is not decoded here.
                    fv.typedValue = "(sparse, bound — storage layout not decoded on this build)";
                } else if (!sr.resolved) {
                    fv.typedValue = "(sparse, bound — FSparseDelegateStorage AOB not found)";
                } else if (!sr.ownerFound) {
                    fv.typedValue = "(sparse, bound — owner not in storage)";
                } else {
                    fv.typedValue = "(sparse, bound — function name not in storage)";
                }
                result.fields.push_back(std::move(fv));
                continue;
            }

            // Walker succeeded. Expose as implicit DelegateProperty array.
            int fnameSize = DynOff::SizeofFName();
            int32_t delegateElemSize = 8 + fnameSize;
            // [SPARSE-COUNT-IS-THE-LIMIT-2026-12-23] The list's own count: `bindings` stops at the array limit.
            const int32_t bindingCount = sr.listNum;

            fv.arrayCount = bindingCount;
            fv.arrayInnerType = "DelegateProperty";
            fv.arrayElemSize = delegateElemSize;
            // arrayDataAddr left at 0: bindings live in a TArray inside
            // FMulticastScriptDelegate inside a TSharedPtr inside the inner
            // TMap value — not a simple field offset, so read_array_elements
            // can't re-fetch them. Inline arrayElements is the source of truth.

            std::vector<std::string> previewNames;
            for (const auto& b : sr.bindings) {
                LiveFieldValue::ArrayElement elem;
                elem.index = static_cast<int32_t>(fv.arrayElements.size());
                if (!b.read) {
                    elem.value = "???";
                    fv.arrayElements.push_back(std::move(elem));
                    continue;
                }
                if (b.targetObj) {
                    elem.ptrAddr      = b.targetObj;
                    elem.ptrName      = b.targetName;
                    elem.ptrClassName = b.targetClassName;
                }
                // [R7-B-04] Through the one label, so a Garbage target is tagged here as in the other
                // readers.
                elem.value = DescribeDelegateBinding(b.targetObj, b.targetName,
                                                     b.objectIndex, b.serialNumber,
                                                     b.functionName);
                if (IsNamedDelegateBinding(elem.value) && previewNames.size() < 8)
                    previewNames.push_back(elem.value);
                fv.arrayElements.push_back(std::move(elem));
            }

            std::string display;
            // "0 bindings" is claimed only when the list was actually READ. An
            // unreadable or implausible header says so instead of asserting emptiness
            // over a delegate whose bIsBound byte read 1.
            std::string state = Aura::DescribeSparseDelegateState(sr, fv.arrayElements.size());
            if (!state.empty()) {
                display = std::move(state);
            } else {
                display = "(" + std::to_string(bindingCount)
                    + " sparse binding" + (bindingCount > 1 ? "s" : "") + ")";
                if (!previewNames.empty()) {
                    display += " [";
                    for (size_t i = 0; i < previewNames.size(); ++i) {
                        if (i > 0) display += ", ";
                        display += previewNames[i];
                    }
                    if (bindingCount > static_cast<int32_t>(previewNames.size())) display += ", ...";
                    display += "]";
                }
            }
            fv.typedValue = display;

            result.fields.push_back(std::move(fv));
            continue;
        }

        // Handle MulticastInlineDelegateProperty / MulticastDelegateProperty:
        // FMulticastScriptDelegate = { TArray<FScriptDelegate> InvocationList (16B) }
        // FScriptDelegate = { FWeakObjectPtr(8B), FName(4/8/12B) }
        //
        // Exposes the multicast as an implicit DelegateProperty array so the UI
        // can drill in and CE XML / CSX can emit the bindings. Layout matches
        // a TArray<FScriptDelegate> — Offsets=[0] derefs InvocationList.
        if (fi.TypeName == "MulticastInlineDelegateProperty" ||
            fi.TypeName == "MulticastDelegateProperty") {
            int fnameSize = DynOff::SizeofFName();
            // The invocation list's ELEMENTS are the never-padded unicast type; only the
            // FMulticastScriptDelegate CONTAINER carries the access detector. See the ⚠ in
            // Grimoire.h -- the two are both spelled "FScriptDelegate" in our comments.
            int32_t delegateElemSize = 8 + fnameSize;  // FWeakObjectPtr + FName
            uintptr_t fieldAddr = instanceAddr + fi.Offset;

            // fi.Size is the engine's own sizeof(FMulticastScriptDelegate) -- 16, or 24 in a
            // checked build where an 8-byte access detector precedes the TArray header.
            const int32_t mcPad = DynOff::DelegatePadFromElementSize(fi.Size, 16);
            if (mcPad < 0) {
                // Same silent-refusal gap as the DelegateProperty arm above: all four stride
                // refusals now warn, so "the WALK warning naming the size" is satisfiable on
                // every arm rather than on the two array ones only.
                Sein::Warn("WALK", "MulticastDelegateProperty '%s': ElementSize=%d is neither "
                                   "16 nor %d (+detector) -- refusing to read the delegate",
                           fi.Name.c_str(), fi.Size, DynOff::DelegatePaddedSize(16));
                fv.typedValue = "(multicast — unexpected ElementSize "
                              + std::to_string(fi.Size) + ", not read)";
                result.fields.push_back(std::move(fv));
                continue;
            }

            fv.delegatePad = mcPad;   // exporters must add this before any Offsets=[0]

            // Read TArray<FScriptDelegate> header. ⛔ Both returns are load-bearing: on a
            // faulted read `data`/`count` stay 0 and the field would publish the AFFIRMATIVE
            // "(0 bindings)" over memory nobody could see.
            uintptr_t data = 0;
            int32_t count = 0;
            const bool okData  = Macht::ReadSafe(fieldAddr + mcPad,     data);
            const bool okCount = Macht::ReadSafe(fieldAddr + mcPad + 8, count);
            if (!okData || !okCount) {
                fv.typedValue = "(multicast — unreadable)";
                result.fields.push_back(std::move(fv));
                continue;
            }

            // ⛔ Never clamp an implausible Num to zero — see the long note in
            // ReadMulticastDelegateArrayElements. `count = 0` here would render the
            // affirmative "(0 bindings)" for a header that is not a TArray at all.
            if (count < 0 || count > Aura::kMaxPlausibleInvocationListNum) {
                Sein::Warn("WALK", "MulticastInlineDelegateProperty '%s': implausible "
                                   "InvocationList Num=%d at 0x%llX — reporting UNREADABLE, "
                                   "not zero bindings",
                           fi.Name.c_str(), count,
                           static_cast<unsigned long long>(fieldAddr + mcPad));
                fv.typedValue = "(multicast — implausible InvocationList Num, not read)";
                result.fields.push_back(std::move(fv));
                continue;
            }

            // Expose as implicit DelegateProperty array — drives drill-down,
            // CE XML / CSX export, and IsContainerNavigable in the UI.
            fv.arrayCount = count;
            fv.arrayInnerType = "DelegateProperty";
            fv.arrayElemSize = delegateElemSize;
            fv.arrayDataAddr = data;

            // Read every binding (up to arrayLimit) into ArrayElements.
            // Each element: ptrAddr/ptrName/ptrClassName + display "Target::Func".
            int32_t readMax = (std::min)(count, arrayLimit);
            std::vector<std::string> previewNames;
            for (int32_t i = 0; data && i < readMax; ++i) {
                uintptr_t elemAddr = data + static_cast<int64_t>(i) * delegateElemSize;

                LiveFieldValue::ArrayElement elem;
                elem.index = i;

                // Hex of full FScriptDelegate
                std::vector<uint8_t> rawBuf(delegateElemSize, 0);
                if (Macht::ReadBytesSafe(elemAddr, rawBuf.data(), delegateElemSize)) {
                    std::string hex;
                    hex.reserve(delegateElemSize * 2);
                    for (auto b : rawBuf) {
                        char hx[3];
                        snprintf(hx, sizeof(hx), "%02X", b);
                        hex += hx;
                    }
                    elem.hex = std::move(hex);
                }

                // The third copy of the dropped pair, and the one that reaches a LIST: an
                // unread binding here falls through to the final `else` and is published as
                // "(unbound)" — an entry the invocation list says EXISTS, rendered as though
                // it provably points nowhere.
                int32_t objIdx = 0, serial = 0;
                const bool okIdx    = Macht::ReadSafe(elemAddr,     objIdx);
                const bool okSerial = Macht::ReadSafe(elemAddr + 4, serial);
                if (!okIdx || !okSerial) {
                    elem.value = "???";
                    fv.arrayElements.push_back(std::move(elem));
                    continue;
                }
                uintptr_t target = ResolveWeakObjectPtr(objIdx, serial);
                std::string funcName = ReadFName(elemAddr + 8);

                if (target) {
                    elem.ptrAddr = target;
                    elem.ptrName = GetName(target);
                    uintptr_t cls = GetClass(target);
                    if (cls) elem.ptrClassName = GetName(cls);
                }

                elem.value = DescribeDelegateBinding(target, elem.ptrName, objIdx, serial, funcName);   // [R7-B-04]
                if (IsNamedDelegateBinding(elem.value) && previewNames.size() < 8)
                    previewNames.push_back(elem.value);

                fv.arrayElements.push_back(std::move(elem));
            }

            // Build summary string from preview names
            std::string display;
            if (count == 0) {
                display = "(0 bindings)";
            } else {
                display = "(" + std::to_string(count)
                    + " binding" + (count > 1 ? "s" : "") + ")";
                if (!previewNames.empty()) {
                    display += " [";
                    for (size_t i = 0; i < previewNames.size(); ++i) {
                        if (i > 0) display += ", ";
                        display += previewNames[i];
                    }
                    if (count > static_cast<int32_t>(previewNames.size())) display += ", ...";
                    display += "]";
                }
            }

            fv.typedValue = display;

            // Hex: TArray header (Data ptr + Count)
            char buf[48];
            snprintf(buf, sizeof(buf), "%016llX %08X",
                static_cast<unsigned long long>(data), count);
            fv.hexValue = buf;

            result.fields.push_back(std::move(fv));
            continue;
        }

        // Scalar or struct: read raw bytes and interpret.
        // Validate fi.Size against known type sizes: FPROPERTY_ELEMSIZE often returns
        // garbage (e.g., 1073742336) for fields inside certain UScriptStruct layouts.
        int32_t readSize = fi.Size;
        int32_t expectedSize = InferScalarSize(fi.TypeName);
        if (expectedSize > 0) {
            if (readSize != expectedSize) {
                readSize = expectedSize;
                fv.size = readSize;
            }
        } else if (readSize <= 0 || readSize > 256) {
            // Unknown type with zero/garbage size — skip
            readSize = 0;
        }
        if (readSize > 0 && readSize <= 256) {
            std::vector<uint8_t> buf(readSize, 0);
            if (Macht::ReadBytesSafe(instanceAddr + fi.Offset, buf.data(), readSize)) {
                // Build hex string
                std::string hex;
                hex.reserve(readSize * 2);
                for (auto b : buf) {
                    char hx[3];
                    snprintf(hx, sizeof(hx), "%02X", b);
                    hex += hx;
                }
                fv.hexValue = hex;
                fv.typedValue = InterpretValue(fi.TypeName, buf.data(), readSize);
            } else {
                fv.typedValue = DescribeUnreadableField(fi.TypeName.c_str(), fi.Offset);
            }
        }

        result.fields.push_back(std::move(fv));
    }
    FoldFixedArrays(result.fields);

    // [LW-SUBSYSTEM-COLLECTION] An owner's subsystem map, which no property declares: a Locate path through it builds
    // a container crumb that must find this row. Its bytes are known, so Guess? must not read them as guesses.
    std::vector<Ubel::Interval> knownNative;
    if (!isRawStruct) {
        const int32_t mapAt = AppendSubsystemMapRow(instanceAddr, classAddr, arrayLimit, result.fields);
        if (mapAt >= 0) knownNative.push_back({ mapAt, mapAt + DynOff::SPARSE_SET_ELEMENT_SIZE });
    }

    // --- Guess What: fill gaps between known fields ---
    // Note: works with 0-field classes too — the entire [headerEnd, propsSize] becomes one gap.
    // The gap pass is bounded SEPARATELY from the plausibility gate above: a class
    // can be entirely real and still be too large to sweep byte-wise, and conflating
    // the two would report a large live object (a multi-MB USaveGame) as recycled. Say the skip
    // out loud rather than silently returning no guessed rows. (SANEPROPS-2026-08-26)
    //
    // Gated on `fillGaps` as well, so a default walk (fill_gaps defaults to false)
    // never claims to have skipped a pass nobody asked for.
    if (fillGaps && !result.isDefinition && ci.PropertiesSize > kMaxGapFillBytes) {
        result.gapFillSkipped = true;
        Sein::Warn("WALK:guess",
            "WalkInstance: gap-fill SKIPPED for 0x%llx — PropertiesSize=%d exceeds the "
            "%d-byte gap-fill work cap; the reflected fields ARE complete",
            (unsigned long long)instanceAddr, ci.PropertiesSize, kMaxGapFillBytes);
    }
    if (fillGaps && !result.isDefinition &&
        ci.PropertiesSize > 0 && ci.PropertiesSize <= kMaxGapFillBytes) {
        // Determine scan boundaries
        int32_t headerEnd = isRawStruct ? 0 : (DynOff::UOBJECT_OUTER + 8);
        int32_t scanEnd = ci.PropertiesSize;

        // Collect known field intervals from the reflected fields (ci.Fields) and
        // compute the complement within [headerEnd, scanEnd) via the shared
        // Ubel::ComputeHoles helper. ComputeHoles clamps each interval to the
        // window before merging — clamping the START to headerEnd is what makes
        // the leading region [headerEnd, firstField) survive as a gap, and
        // everything below headerEnd (vtable/flags/class/name/outer) stays
        // excluded so the well-known UObject header is never turned into guessed
        // rows. Clamping the END to scanEnd guards a field with a garbage-huge
        // size from eating trailing gaps.
        //
        // ⛔ THIS USES ComputeClassHoles, NOT A LOCAL LOOP OVER result.fields.
        // A static C-array `UPROPERTY Type Foo[N]` renders as ONE LiveFieldValue
        // whose size is ONE ELEMENT's, so intervals built from the rendered sizes leave elements 1..N-1 unclaimed and Guess?
        // invents a phantom row over each, on top of a real, reflected array. The
        // helper counts Offset + Size * ArrayDim; one implementation of the idea,
        // not two.
        // ci.Fields is the authoritative reflected set; if anything there failed to
        // RENDER, occupancy only grows, which suppresses guessed rows rather than
        // inventing them. Wrong in the safe direction.
        // `knownNative` adds the unreflected members this walk already shows as rows of their own.
        std::vector<Ubel::Interval> gaps = Ubel::ComputeClassHoles(ci, headerEnd, scanEnd, knownNative);

        // Diagnostic (Guess?-only): dump the reflected field footprints + the
        // computed raw gaps so a user comparing against a CE Structure Dissect can
        // see EXACTLY which property covers a given region. A TMap/TSet's inline
        // allocator bytes (data-ptr / num / max / hash) show as raw ints in CE but
        // are correctly "occupied" here by the single Map/Set property, so no
        // guessed rows are emitted there. One compact line per walk; only when
        // gap-filling is on (the Live Walker "Guess?" toggle). Sorted by offset,
        // field count capped to bound the line length.
        {
            std::vector<const LiveFieldValue*> sorted;
            sorted.reserve(result.fields.size());
            for (const auto& f : result.fields)
                if (!f.guessed) sorted.push_back(&f);
            std::sort(sorted.begin(), sorted.end(),
                [](const LiveFieldValue* a, const LiveFieldValue* b) { return a->offset < b->offset; });
            std::string fieldStr;
            fieldStr.reserve(sorted.size() * 24 + 64);
            char lb[128];
            size_t emitted = 0;
            for (const auto* f : sorted) {
                if (emitted++ >= 800) { fieldStr += "...(truncated) "; break; }
                snprintf(lb, sizeof(lb), "0x%X=%d(%s) ",
                         static_cast<unsigned>(f->offset), f->size, f->typeName.c_str());
                fieldStr += lb;
            }
            std::string gapStr;
            for (const auto& g : gaps) {
                snprintf(lb, sizeof(lb), "[0x%X,0x%X) ",
                         static_cast<unsigned>(g.start), static_cast<unsigned>(g.end));
                gapStr += lb;
            }
            Sein::Info("WALK:guess",
                "GuessGaps '%s' (%s) header=0x%X end=0x%X fields=%zu gaps=%zu | FIELDS: %s| GAPS: %s",
                result.name.c_str(), result.className.c_str(),
                static_cast<unsigned>(headerEnd), static_cast<unsigned>(scanEnd),
                sorted.size(), gaps.size(), fieldStr.c_str(), gapStr.c_str());
        }

        // Fill each gap with guessed types
        size_t beforeCount = result.fields.size();
        for (const auto& gap : gaps) {
            GuessGapTypes(instanceAddr, gap.start, gap.end, result.fields);
        }

        // Sort all fields by offset
        if (result.fields.size() > beforeCount) {
            std::sort(result.fields.begin(), result.fields.end(),
                [](const LiveFieldValue& a, const LiveFieldValue& b) {
                    return a.offset < b.offset;
                });
        }
    }

    auto loopEnd = std::chrono::steady_clock::now();
    auto totalMs = std::chrono::duration_cast<std::chrono::milliseconds>(loopEnd - loopStart).count();

    Sein::Info("WALK:perf", "WalkInstance '%s' (%s): %zu fields in %lldms (WalkClass=%lldms) "
        "| Obj:%d/%lldms Struct:%d/%lldms Array:%d/%lldms Scalar:%d/%lldms",
        result.name.c_str(), result.className.c_str(), result.fields.size(), totalMs, walkClassMs,
        nObj, tObj, nStruct, tStruct, nArray, tArray, nScalar, tScalar);

    // A class with many fields and ZERO object/struct/array properties does not exist in a
    // real UE build — a UGameEngine alone has hundreds. When this fires, property TYPE
    // resolution is broken (FFieldClass::Name at the wrong offset), every field falls into
    // the classifier's catch-all Scalar branch, and the Live Walker shows no drill-down.
    // Loud beats silent — the failure is otherwise invisible except as "the tree looks wrong".
    // [LOG-NOISE-ALLSCALAR-STRUCT] 2026-12-11 Broken resolution leaves names that are no property type; a struct whose
    // fields mostly carry recognised scalar types (enum bytes, bit-field bools, floats) is all-scalar for real.
    size_t recognisedScalar = 0;
    for (const auto& f : result.fields)
        for (const char* t : Grimoire::WALK_RECOGNISED_SCALAR_TYPES)
            if (f.typeName == t) { ++recognisedScalar; break; }
    if (nObj == 0 && nStruct == 0 && nArray == 0 &&
        static_cast<size_t>(nScalar) == result.fields.size() && result.fields.size() > 8 &&
        recognisedScalar * 2 < result.fields.size()) {
        Sein::Warn("WALK:perf",
            "All %zu fields of '%s' typed Scalar with no Obj/Struct/Array — property type "
            "resolution is probably broken (FFieldClass::Name=+0x%02X). Expect no drill-down.",
            result.fields.size(), result.className.c_str(), DynOff::FFIELDCLASS_NAME);
    }

    return result;
}

// ============================================================
// ResolvePropertyPreviews — fill PropertyMatch.preview with
// live values from representative instances (Phase 2 of search).
// ============================================================
// How many entries the set or map at `addr` holds, or -1 when that cannot be read. A sparse one keeps its removed
// entries' slots, so they are taken off; a compact one has none.
static int32_t LiveSetCount(uintptr_t addr) {
    if (DynOff::bCompactSets.load(std::memory_order_relaxed)) {
        int32_t num = -1;
        return Macht::ReadSafe(addr + 8, num) && num <= Grimoire::SANITY_MAX_CONTAINER_NUM ? num : -1;
    }
    Macht::TSparseArrayView sa;
    return Macht::ReadTSparseArray(addr, sa) ? sa.MaxIndex - sa.NumFreeIndices : -1;
}

// The struct a StructProperty holds, or 0 when its slot names none.
static uintptr_t PropertyStruct(uintptr_t prop) {
    uintptr_t s = 0;
    return prop && Macht::ReadSafe(prop + DynOff::FSTRUCTPROP_STRUCT, s) && IsScriptStructObject(s) ? s : 0;
}

// A value that cannot be read leaves its preview empty: "null", "(empty)" and 0 are values.
void ResolvePropertyPreviews(
    std::vector<Aura::PropertyMatch>& matches,
    const std::unordered_map<uintptr_t, uintptr_t>& instanceMap)
{
    for (auto& m : matches) {
        // [A4-CDOSCOPE-NESTED-PREVIEW] A nested (deep) row is NEVER previewed -- Aura.h's promise. It is keyed by its
        // root field's defining class and its offset is informational only, so once a direct match put that class in
        // the map, this read inst + the leaf offset: a UObject header word, sometimes with a source suffix.
        if (m.isNested) continue;
        auto it = instanceMap.find(m.classAddr);
        if (it == instanceMap.end()) continue;

        uintptr_t inst = it->second;
        if (!inst) continue;

        const std::string& t = m.propType;
        int32_t off = m.propOffset;
        int32_t sz  = m.propSize;

        // --- Scalar primitives: read bytes + InterpretValue ---
        if (t == "FloatProperty" || t == "DoubleProperty" ||
            t == "IntProperty" || t == "UInt32Property" ||
            t == "Int64Property" || t == "UInt64Property" ||
            t == "Int16Property" || t == "UInt16Property" ||
            t == "ByteProperty" || t == "Int8Property" ||
            t == "NameProperty")
        {
            if (sz > 0 && sz <= 64) {
                uint8_t buf[64] = {};
                if (Macht::ReadBytesSafe(inst + off, buf, sz)) {
                    m.preview = InterpretValue(t, buf, sz);
                }
            }
            continue;
        }

        // --- BoolProperty: bitfield-aware ---
        if (t == "BoolProperty") {
            uint8_t rawByte = 0;
            int readOff = off + m.boolByteOffset;
            if (Macht::ReadSafe(inst + readOff, rawByte)) {
                if (m.boolFieldMask != 0) {
                    m.preview = (rawByte & m.boolFieldMask) ? "true" : "false";
                } else {
                    m.preview = rawByte ? "true" : "false";
                }
            }
            continue;
        }

        // --- StrProperty / Utf8StrProperty / AnsiStrProperty: read string ---
        if (t == "StrProperty" || t == "Utf8StrProperty" || t == "AnsiStrProperty") {
            if (!StringValueReadable(t, inst + off)) continue;
            std::string s = (t == "StrProperty") ? ReadFString(inst, off)
                                                 : ReadFUtf8String(inst, off);
            if (s.empty()) {
                m.preview = "(empty)";
            } else {
                // Truncate long strings — on a CHARACTER boundary. A byte cut like
                // `s.resize(50)` splits multi-byte sequences, and nlohmann's strict dump()
                // then throws on the invalid UTF-8, turning the entire search_properties
                // response into {"error":...} — zero rows for a search that matched.
                m.preview = "\"" + Utf8Helpers::TruncateUtf8(s, 50) + "\"";
            }
            continue;
        }

        // --- Verse VM property types: not a readable scalar/string ---
        if (t == "VValueProperty" || t == "VRestValueProperty" ||
            t == "VCellProperty"  || t == "VerseStringProperty") {
            m.preview = "(Verse)";
            continue;
        }

        // --- EnumProperty: read raw int + resolve enum name ---
        if (t == "EnumProperty") {
            uint8_t raw[8] = {};
            if ((sz != 1 && sz != 2 && sz != 4 && sz != 8) || !Macht::ReadBytesSafe(inst + off, raw, sz)) continue;
            const int64_t rawVal = ReadEnumNamed(raw, sz, NamesOf(m.enumAddr), m.preview,
                                                 m.enumAddr && IsUnsignedEnum(m.fieldAddr, t));
            if (m.preview.empty()) m.preview = std::to_string(rawVal);
            continue;
        }

        // --- WeakObjectProperty / LazyObjectProperty: FWeakObjectPtr at +0x00 ---
        // An FWeakObjectPtr { int32 ObjectIndex; int32 SerialNumber } is not a UObject*:
        // the raw-pointer branch below would publish it as the address Serial<<32|Index
        // and print a plausible-looking "0x…". TLazyObjectPtr begins with the same
        // FWeakObjectPtr (then the envelope: +0x08 Tag and the FGuid at +0x0C up to 5.2,
        // the FGuid straight at +0x08 from 5.3 — NOT a fixed +0x10), so it resolves
        // identically; its FGuid is the honest fallback when nothing is loaded, which
        // is what ReadLazyObjectArrayElements displays.
        if (t == "WeakObjectProperty" || t == "LazyObjectProperty") {
            int32_t objIdx = 0, serial = 0;
            if (!Macht::ReadSafe(inst + off, objIdx) || !Macht::ReadSafe(inst + off + 4, serial)) continue;
            uintptr_t resolved = ResolveWeakObjectPtr(objIdx, serial);
            if (resolved) {
                std::string name = GetName(resolved);
                m.preview = (name.empty() ? std::string("(loaded)") : name)
                          + WeakTargetGarbageTag(resolved, objIdx);   // [VND583-06]
            } else if (t == "LazyObjectProperty") {
                const int gOff = LazyGuidOffset(sz);
                uint32_t g[4] = {};
                if (!Macht::ReadBytesSafe(inst + off + gOff, g, sizeof(g))) continue;
                char gs[48];
                snprintf(gs, sizeof(gs), "{%08X-%08X-%08X-%08X}", g[0], g[1], g[2], g[3]);
                m.preview = gs;
            } else {
                // Same wording as ReadWeakObjectArrayElements: a live index whose
                // serial no longer matches is a DEAD reference, not a null one.
                m.preview = UnresolvedWeakLabel(objIdx, serial);   // [VND583-08]
            }
            continue;
        }

        // --- SoftObjectProperty / SoftClassProperty: FSoftObjectPath asset path ---
        // TSoftObjectPtr = FWeakObjectPtr(8) [+ Tag(4) + pad(4) on UE ≤ 5.2] +
        // FSoftObjectPath, so the readable value is the asset path at the measured
        // envelope (+0x10 up to 5.2, +0x08 from 5.3), never a pointer, for
        // SoftClassProperty too. Display
        // order matches WalkInstance's own soft-pointer handler: path, then the
        // resolved target when the asset happens to be loaded, then "(none)".
        if (t == "SoftObjectProperty" || t == "SoftClassProperty" || IsAssetPtrProperty(t)) {
            // [UE4-ASSETPTR-PROPS] 4.11-4.17's asset pointers: the same envelope, the path one FString.
            std::string assetPath = IsAssetPtrProperty(t) ? ReadFString(inst + off, ASSETPTR_PATH)
                                                          : ReadSoftObjectPath(inst + off + SoftPathOffset(sz));
            if (!assetPath.empty()) {
                m.preview = assetPath;
                continue;
            }
            int32_t objIdx = 0, serial = 0;
            if (!Macht::ReadSafe(inst + off, objIdx) || !Macht::ReadSafe(inst + off + 4, serial)) continue;
            uintptr_t target = ResolveWeakObjectPtr(objIdx, serial);
            std::string name = target ? GetName(target) : std::string();
            // [R7-B-04] Tagged like WalkInstance's soft reader and the weak preview above it.
            m.preview = name.empty() ? "(none)" : name + WeakTargetGarbageTag(target, objIdx);
            continue;
        }

        // --- ObjectProperty / ClassProperty / InterfaceProperty: raw UObject* at +0 ---
        // InterfaceProperty gets a preview here too. FScriptInterface is
        // { UObject* +0x00; void* +0x08 }, so its first 8 bytes ARE a genuine object pointer — the same
        // reason CeXmlExportService.IsRawObjectPtrSlot includes it and the weak-like
        // types above it does not.
        if (t == "ObjectProperty" || t == "ClassProperty" || t == "InterfaceProperty") {
            uintptr_t ptr = 0;
            if (!Macht::ReadSafe(inst + off, ptr)) continue;
            if (!ptr) {
                m.preview = "null";
            } else {
                std::string name = GetName(ptr);
                if (!name.empty()) {
                    m.preview = name;
                } else {
                    char buf[24];
                    snprintf(buf, sizeof(buf), "0x%llX", static_cast<unsigned long long>(ptr));
                    m.preview = buf;
                }
            }
            continue;
        }

        // --- StructProperty: its own members, then a float hint, then the type name ---
        if (t == "StructProperty") {
            if (sz > 0 && sz <= 256) {
                std::vector<uint8_t> buf(sz, 0);
                if (Macht::ReadBytesSafe(inst + off, buf.data(), sz)) {
                    std::string hint = PreferLayout(buf.data(), sz, PropertyStruct(m.fieldAddr), t);
                    if (!hint.empty()) {
                        m.preview = hint;
                        continue;
                    }
                }
            }
            // Fallback: show struct type name
            if (!m.structType.empty()) {
                m.preview = "{" + m.structType + "}";
            }
            continue;
        }

        // --- ArrayProperty: read TArray count ---
        if (t == "ArrayProperty") {
            Macht::TArrayView arr;
            if (Macht::ReadTArray(inst + off, arr) && arr.Count >= 0) {
                m.preview = "[" + std::to_string(arr.Count) + " x " +
                            (m.innerType.empty() ? "?" : m.innerType) + "]";
            }
            continue;
        }

        // --- MapProperty: read FScriptMap count ---
        if (t == "MapProperty") {
            const int32_t count = LiveSetCount(inst + off);
            if (count >= 0) {
                std::string keyStr = m.keyType.empty() ? "?" : m.keyType;
                std::string valStr = m.valueType.empty() ? "?" : m.valueType;
                // Shorten type names: remove "Property" suffix
                auto shorten = [](const std::string& s) -> std::string {
                    const std::string suffix = "Property";
                    if (s.size() > suffix.size() &&
                        s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0)
                        return s.substr(0, s.size() - suffix.size());
                    return s;
                };
                m.preview = "{Map: " + std::to_string(count) + ", " +
                            shorten(keyStr) + "\xe2\x86\x92" + shorten(valStr) + "}";
            }
            continue;
        }

        // --- SetProperty: read count ---
        if (t == "SetProperty") {
            const int32_t count = LiveSetCount(inst + off);
            if (count >= 0) {
                m.preview = "{Set: " + std::to_string(count) + "}";
            }
            continue;
        }

        // --- TextProperty: just show type ---
        if (t == "TextProperty") {
            m.preview = "(FText)";
            continue;
        }
    }
}

// ============================================================
// DataTable Row Browsing
// ============================================================

// Probe for RowMap offset within a DataTable instance.
// RowMap (TMap<FName, uint8*>) is NOT reflected — must scan memory.
// Returns the byte offset of the TSparseArray within the DataTable, or -1 if not found.
static int32_t ProbeRowMapOffset(uintptr_t dataTableAddr, const ClassInfo& ci) {
    // The scan is bounded BY THE OBJECT, and it covers the whole of it
    // [DTROWMAP-2026-08-23]. A scan that starts past RowMap and runs on past the
    // object reports a NEIGHBOURING table's rows as this table's:
    //
    //  (1) It cannot start at the end of the reflected fields. RowMap is declared
    //      immediately after RowStruct, so in a COOKED build -- where the
    //      WITH_EDITORONLY_DATA members between them are stripped -- it lands in
    //      the hole between RowStruct and the bools, BEHIND the end of the
    //      reflected fields, where no forward range can reach it.
    //
    //  (2) It never reads past PropertiesSize. DataTables get allocated near each
    //      other, so an overrun lands in another UDataTable and validates on a real
    //      RowMap: real FName row names, real row pointers, a plausible count. Not
    //      an error -- a confident wrong answer.
    //
    // So: walk every 8-aligned offset of THIS class's own storage and never past
    // PropertiesSize. Offsets a reflected field already claims are tried LAST --
    // RowMap is by definition not one of them, but preferring the holes keeps a
    // reflected TMap/TSet on some other class from being mistaken for it, and the
    // fallback means a wrong Size on a reflected field cannot hide the real thing.
    // The validation below is what keeps a whole-object scan honest.
    constexpr int32_t kSparseArrayBytes = 0x38;   // Macht::ReadTSparseArray reads +0x00..+0x37

    int32_t scanBegin = (ci.SuperPropertiesSize > 0 ? ci.SuperPropertiesSize : 0);
    scanBegin = (scanBegin + 7) & ~7;
    // Bounded by the gap-fill work cap as well as by the object. Raising the
    // plausibility ceiling to 64 MB makes a mis-derived USTRUCT_PROPSSIZE reach this
    // double loop, which is O(PropertiesSize/8 x fields) with a TSparseArray read per
    // step. A real UDataTable's PropertiesSize is ~176 bytes, so 1 MB is ~6000x
    // headroom and this clamp is unobservable on any real table. (SANEPROPS-2026-08-26)
    const int32_t propsCap = (ci.PropertiesSize < kMaxGapFillBytes)
                                 ? ci.PropertiesSize : kMaxGapFillBytes;
    const int32_t scanEnd = propsCap - kSparseArrayBytes;
    if (scanEnd < scanBegin) {
        Sein::Warn("WALK", "ProbeRowMapOffset: no room to scan (propsSize=%d, "
                   "superPropsSize=%d) — a UDataTable smaller than a TSparseArray "
                   "means the class layout is not what we think it is",
                   ci.PropertiesSize, ci.SuperPropertiesSize);
        return -1;
    }

    // True when a reflected field already owns this byte. Size 0 still claims one
    // byte: a bitfield bool reports Size 1, but a defensive 0 must not make the
    // range empty and silently mark the offset free.
    auto claimedByReflected = [&ci](int32_t off) {
        for (const auto& fi : ci.Fields) {
            const int32_t sz = fi.Size > 0 ? fi.Size * FixedCount(fi, ci.PropertiesSize) : 1;
            if (off >= fi.Offset && off < fi.Offset + sz) return true;
        }
        return false;
    };

    int fnameSize = DynOff::FNameSlotIn8Aligned();
    int pairSize  = fnameSize + 8;  // FName + uint8*
    // alignof(TPair<FName, uint8*>) == 8 (the pointer). Both CPN states already
    // give an 8-aligned pair here, so this changes no value today — it is passed
    // so the site cannot silently drift if fnameSize or the value type changes.
    int stride    = Macht::ComputeSetElementStride(pairSize, 8);

    // Pass 0 = the holes between reflected fields (where a non-reflected member
    // must live); pass 1 = everything else still inside the object, as a fallback
    // so a wrong reflected Size cannot hide the real RowMap. Neither pass ever
    // leaves [scanBegin, scanEnd] — that bound is the whole point.
    for (int pass = 0; pass < 2; ++pass) {
    for (int32_t candidate = scanBegin; candidate <= scanEnd; candidate += 8) {
        const bool claimed = claimedByReflected(candidate);
        if ((pass == 0) == claimed)
            continue;                       // pass 0 wants holes, pass 1 wants the rest
        Macht::TSparseArrayView sa;
        if (!Macht::ReadTSparseArray(dataTableAddr + candidate, sa))
            continue;

        // Basic sanity
        if (sa.Data == 0 || sa.MaxIndex <= 0)
            continue;
        if (sa.NumFreeIndices < 0 || sa.NumFreeIndices > sa.MaxIndex)
            continue;
        int32_t count = sa.MaxIndex - sa.NumFreeIndices;
        if (count <= 0)
            continue;

        // Validate Data pointer range
        if (!Grimoire::IsUserspacePointer(sa.Data))
            continue;

        // Extra validation: read first allocated element
        bool validated = false;
        for (int32_t idx = 0; idx < sa.MaxIndex && idx < 32; ++idx) {
            if (!Macht::IsSparseIndexAllocated(sa, idx))
                continue;

            uintptr_t elemAddr = sa.Data + (idx * stride);

            // Read FName key
            int32_t compIndex = 0;
            if (!Macht::ReadSafe(elemAddr, compIndex))
                break;
            std::string keyName = Serie::GetString(compIndex);
            if (keyName.empty() || keyName == "None")
                break;  // Legit RowMap entries have non-None row names

            // Read uint8* value pointer
            uintptr_t rowPtr = 0;
            if (!Macht::ReadSafe(elemAddr + fnameSize, rowPtr))
                break;
            if (!Grimoire::IsUserspacePointer(rowPtr))
                break;

            validated = true;
            break;
        }

        if (validated) {
            Sein::Info("WALK", "ProbeRowMapOffset: found RowMap at DataTable+0x%X "
                         "(count=%d, stride=%d, pass=%s, scanned 0x%X..0x%X of a "
                         "0x%X-byte object)", candidate, count, stride,
                         pass == 0 ? "hole" : "claimed",
                         scanBegin, scanEnd, ci.PropertiesSize);
            return candidate;
        }
    }
    }

    Sein::Warn("WALK", "ProbeRowMapOffset: could not find RowMap in 0x%X..0x%X "
                 "(propsSize=0x%X). NOT widening the scan past the object: doing so "
                 "is how a NEIGHBOURING UDataTable's RowMap used to be served as this "
                 "one's [DTROWMAP-2026-08-23].",
                 scanBegin, scanEnd, ci.PropertiesSize);
    return -1;
}

// The bytes a checked build's access detector takes before a delegate's own, for a field of any type. A size that is
// neither shape gives 0: its record stays where the field is.
static int32_t DetectorPad(const FieldInfo& fi) {
    int32_t base = 0;
    if (fi.TypeName == "DelegateProperty") base = 8 + DynOff::SizeofFName();
    else if (fi.TypeName == "MulticastInlineDelegateProperty" || fi.TypeName == "MulticastDelegateProperty") base = 16;
    return (std::max)(0, DynOff::DelegatePadFromElementSize(fi.Size, base));
}

DataTableWalkResult WalkDataTableRows(uintptr_t dataTableAddr, int32_t offset, int32_t limit) {
    DataTableWalkResult result;
    if (!dataTableAddr) {
        result.error = "null address";
        return result;
    }

    // Verify this is a DataTable
    uintptr_t classAddr = GetClass(dataTableAddr);
    std::string className = classAddr ? GetName(classAddr) : "";
    // [DATATABLE-SUBCLASS-2026-12-23] A class derived from UDataTable (UCompositeDataTable, UMirrorDataTable) keeps its
    // rows in the part it inherits. That part is what is searched: the derived class's own maps lie behind it.
    uintptr_t tableClass = classAddr;
    for (int guard = 0; tableClass && guard < 64 && GetName(tableClass) != "DataTable"; ++guard) {
        uintptr_t super = 0;
        Macht::ReadSafe(tableClass + DynOff::USTRUCT_SUPER, super);
        tableClass = super == tableClass ? 0 : super;
    }
    if (!tableClass || GetName(tableClass) != "DataTable") {
        result.error = "not a DataTable (class=" + className + ")";
        return result;
    }

    // Walk the DataTable's class to find RowStruct field
    const ClassInfo& ci = WalkClassEx(tableClass);
    if (ci.Fields.empty()) {
        result.error = "DataTable class has no reflected fields";
        return result;
    }

    // Find RowStruct ObjectProperty and read its pointer value
    uintptr_t rowStructAddr = 0;
    for (const auto& fi : ci.Fields) {
        if (fi.Name == "RowStruct" && (fi.TypeName == "ObjectProperty" || fi.TypeName == "ClassProperty")) {
            Macht::ReadSafe(dataTableAddr + fi.Offset, rowStructAddr);
            break;
        }
    }
    if (!rowStructAddr) {
        result.error = "RowStruct not found or null";
        return result;
    }

    result.rowStructAddr = rowStructAddr;
    result.rowStructName = GetName(rowStructAddr);

    // Get field layout from RowStruct
    const ClassInfo& rowCI = WalkClassEx(rowStructAddr);
    if (rowCI.Fields.empty()) {
        result.error = "RowStruct has no fields (name=" + result.rowStructName + ")";
        return result;
    }

    // Probe for RowMap offset
    int32_t rowMapOffset = ProbeRowMapOffset(dataTableAddr, ci);
    if (rowMapOffset < 0) {
        result.error = "RowMap not found by probing";
        return result;
    }
    result.rowMapOffset = rowMapOffset;

    // Read TSparseArray
    Macht::TSparseArrayView sa;
    if (!Macht::ReadTSparseArray(dataTableAddr + rowMapOffset, sa)) {
        result.error = "Failed to read TSparseArray at RowMap offset";
        return result;
    }

    int fnameSize = DynOff::FNameSlotIn8Aligned();
    int pairSize  = fnameSize + 8;
    // alignof(TPair<FName, uint8*>) == 8 (the pointer). Both CPN states already
    // give an 8-aligned pair here, so this changes no value today — it is passed
    // so the site cannot silently drift if fnameSize or the value type changes.
    int stride    = Macht::ComputeSetElementStride(pairSize, 8);

    result.fnameSize = fnameSize;
    result.stride    = stride;
    result.rowCount  = sa.MaxIndex - sa.NumFreeIndices;

    // Iterate rows
    int32_t read = 0;
    int32_t skipped = 0;
    for (int32_t idx = 0; idx < sa.MaxIndex && read < limit; ++idx) {
        if (!Macht::IsSparseIndexAllocated(sa, idx))
            continue;
        // Skip entries before 'offset'
        if (skipped < offset) { ++skipped; continue; }

        uintptr_t elemAddr = sa.Data + (idx * stride);

        DataTableRow row;
        row.sparseIndex = idx;

        // Read FName key
        row.rowName = ReadFName(elemAddr);
        if (row.rowName.empty()) row.rowName = "(unnamed)";

        // Read uint8* value pointer (row data address)
        uintptr_t rowPtr = 0;
        if (!Macht::ReadSafe(elemAddr + fnameSize, rowPtr) || !rowPtr) {
            row.rowName += " (null)";
            result.rows.push_back(std::move(row));
            ++read;
            continue;
        }
        row.rowDataAddr = rowPtr;

        // The row in one read. A struct with no usable size says nothing about how far a row goes, so 256 bytes are tried.
        int32_t rowSize = rowCI.PropertiesSize;
        if (rowSize <= 0 || rowSize > kMaxGapFillBytes) rowSize = 256;
        std::vector<uint8_t> rowBuf(rowSize, 0);
        const bool rowBufOk = Macht::ReadBytesSafe(rowPtr, rowBuf.data(), rowSize);

        // Read fields using RowStruct layout
        for (const FieldPlace& pl : FieldPlaces(rowCI, kMaxFixedSubFields)) {
            FieldInfo moved;
            if (pl.Past()) { moved = *pl.field; moved.Offset = pl.offset; }
            const FieldInfo& fi = pl.Past() ? moved : *pl.field;
            LiveFieldValue fv;
            fv.name     = fi.Name;
            fv.typeName = fi.TypeName;
            fv.offset   = fi.Offset;
            fv.size     = fi.Size;
            fv.fixedIndex = pl.index;
            fv.fixedCount = pl.count;
            fv.delegatePad = DetectorPad(fi);

            // Extended type info
            if (!fi.structType.empty())
                fv.structTypeName = fi.structType;

            int32_t readSize = fi.Size;
            int32_t expectedSize = InferScalarSize(fi.TypeName);
            if (expectedSize > 0) readSize = expectedSize;

            // Read from bulk buffer for scalar fields
            const bool inRow = fi.Offset >= 0 && readSize >= 0 && fi.Offset <= rowSize - readSize;
            if (!rowBufOk) {
                fv.typedValue = DescribeUnreadableField("row", fi.Offset);
            } else if (inRow) {
                const uint8_t* p = rowBuf.data() + fi.Offset;

                // Hex value
                std::string hex;
                hex.reserve(readSize * 2);
                for (int i = 0; i < readSize; ++i) {
                    char hx[3];
                    snprintf(hx, sizeof(hx), "%02X", p[i]);
                    hex += hx;
                }
                fv.hexValue = hex;

                // Typed value
                const uintptr_t structAddr = fi.TypeName == "StructProperty" ? PropertyStruct(fi.Address) : 0;
                fv.typedValue = PreferLayout(p, readSize, structAddr, fi.TypeName);

                // A packed bool shares its byte with others: its own bit, not the byte.
                if (fi.TypeName == "BoolProperty") {
                    ReadBoolLayout(fi.Address, fv);
                    if (fi.Offset + fv.boolByteOffset < rowSize) PutBoolValue(p[fv.boolByteOffset], fv);
                }

                // ObjectProperty: resolve pointer name
                if ((fi.TypeName == "ObjectProperty" || fi.TypeName == "ClassProperty") && readSize >= 8) {
                    uintptr_t ptr = 0;
                    memcpy(&ptr, p, 8);
                    if (ptr) {
                        fv.ptrValue = ptr;
                        fv.ptrName = GetName(ptr);
                        uintptr_t cls = GetClass(ptr);
                        if (cls) {
                            fv.ptrClassName = GetName(cls);
                            fv.ptrClassAddr = cls;
                        }
                    }
                }

                // StructProperty: set struct metadata for navigation
                if (fi.TypeName == "StructProperty" && !fi.structType.empty()) {
                    fv.structDataAddr = rowPtr + fi.Offset;
                    fv.structClassAddr = structAddr;
                }

                // StrProperty / Utf8StrProperty / AnsiStrProperty: decode value
                if (fi.TypeName == "StrProperty") {
                    fv.strValue = ReadFString(rowPtr, fi.Offset);
                } else if (fi.TypeName == "Utf8StrProperty" ||
                           fi.TypeName == "AnsiStrProperty") {
                    fv.strValue = ReadFUtf8String(rowPtr, fi.Offset);
                } else if (fi.TypeName == "TextProperty") {
                    // Mirrors WalkInstance's TextProperty branch on
                    // purpose, including the "(empty)" typedValue: the two readers
                    // must agree. [DTTEXT-2026-08-23]
                    //
                    // Without this branch an FText column of a DataTable would come
                    // back with NO value and NO str_value while the row still listed
                    // the field with its type and raw hex, so the column would look
                    // present and merely blank -- "this row has no caption" rather
                    // than "we cannot decode FText here".
                    fv.strValue = ReadFTextString(rowPtr + fi.Offset);
                    fv.typedValue = fv.strValue.empty() ? "(empty)" : fv.strValue;
                }
                // Text that is not there to be read is not an empty one.
                if ((StringPropertyWidth(fi.TypeName) || fi.TypeName == "TextProperty") && fv.strValue.empty()
                    && !StringValueReadable(fi.TypeName, rowPtr + fi.Offset))
                    fv.typedValue = DescribeUnreadableField(fi.TypeName == "TextProperty" ? "text" : "string", fi.Offset);

                // EnumProperty: resolve enum name
                if (fi.TypeName == "EnumProperty" || (fi.TypeName == "ByteProperty" && !fi.enumName.empty())) {
                    // Resolve enum address and name
                    // [ENUMSLOT-ANY-NAME] The TYPE's slot: a TEnumAsByte column is never read at FENUMPROP_ENUM,
                    // one pointer past the end of an FByteProperty.
                    const uintptr_t enumAddr = ReadPropertyEnum(fi.Address, fi.TypeName);
                    if (enumAddr) fv.enumAddr = enumAddr;
                    fv.enumValue = ReadEnumNamed(p, readSize, NamesOf(enumAddr), fv.enumName,
                                                 enumAddr && IsUnsignedEnum(fi.Address, fi.TypeName));
                }
            }

            row.fields.push_back(std::move(fv));
        }
        FoldFixedArrays(row.fields);

        result.rows.push_back(std::move(row));
        ++read;
    }

    result.ok = true;
    Sein::Info("WALK", "WalkDataTableRows: %s — %d rows read (total=%d, offset=%d, stride=%d, RowMap=+0x%X)",
                 result.rowStructName.c_str(), read, result.rowCount, offset, stride, rowMapOffset);
    return result;
}

} // namespace Ubel
