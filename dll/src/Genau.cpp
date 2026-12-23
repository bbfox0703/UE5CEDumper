// ============================================================
// Genau — 葛納烏 (一級魔法使篩選考官 — First-Class Mage Examiner)
// OffsetFinder: AOB pattern scanning for GObjects, GNames, GWorld
// ============================================================

#include "Genau.h"
#include "Utf8Helpers.h"
#include "Flamme.h"
#include "Macht.h"
#include "Stark.h"
#define LOG_CAT "SCAN"
#include "Sein.h"
#include "Grimoire.h"
#include "Himmel.h"
#include "Aura.h"
#include "Serie.h"
#include "Ubel.h"    // the FunctionFlags vote and the validated layout probes a GObjects replacement resets
#include "Neu.h"     // UEnum::Names layout parse (legacy TArray vs UE5.7+ FNameData)
#include "Tot.h"     // Tot::Requested — Extra Scan must bail so Fern::Stop's join is bounded
#include "VersionNeedleScan.h"  // gated needle sweep + HasUEAnchorNearby

#include <string>
#include <cstring>
#include <unordered_set>
#include <vector>
#include <algorithm>  // std::sort
#include <atomic>     // FindSparseDelegateStorage cache
#include <mutex>      // FindSparseDelegateStorage slow-path serialisation
#include <unordered_map>  // RecoverGWorldViaEngine per-class offset cache
#include <chrono>     // AOBScanBatch timing
#include <Winver.h>   // GetFileVersionInfoW / VerQueryValueW
#include <Psapi.h>    // EnumProcessModules

extern uint32_t g_cachedUEVersion;   // [VND583-04] DetectUEnumNames: the legacy value width's source rule

namespace Genau {

// ============================================================
// ComputePEHash — Unique game build identifier
//
// Reads PE TimeDateStamp + SizeOfImage from the main module's
// in-memory NT headers. Format: "%08X%08X" (16 hex chars).
// This is the same identity key used by Microsoft symbol servers.
// ============================================================
static bool ComputePEHash(char* out, size_t bufSize) {
    if (!out || bufSize < 17) return false;
    out[0] = '\0';

    uintptr_t base = Macht::GetModuleBase(nullptr);
    if (!base) return false;

    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;

    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(
        base + static_cast<LONG>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    snprintf(out, bufSize, "%08X%08X",
             nt->FileHeader.TimeDateStamp,
             nt->OptionalHeader.SizeOfImage);
    return true;
}

// [SCAN-LINKER-LOG-2026-11-19] The main module's linker verdict, read once by FindAll. The AOB sets are mined from MSVC
// builds, so a target whose every pattern missed says so in its warning when the game is an lld (clang) build.
static Macht::LinkerVerdict s_mainLinker;

// The tail of a "patterns failed" warning: what the linker verdict adds, "" for any build but lld.
static const char* LinkerNote() {
    const bool lld = s_mainLinker.kind == Macht::LinkerKind::Lld || s_mainLinker.kind == Macht::LinkerKind::LldNoDebug;
    return lld ? " (this game is an lld / clang build; the patterns come from MSVC builds)" : "";
}

// The Wine version when the game runs under Wine (Proton included): Wine's ntdll exports wine_get_version, and
// Windows' does not. `host` receives "<sysname> <release>" when wine_get_host_version is exported too. "" on Windows.
static std::string WineVersion(std::string& host) {
    host.clear();
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return {};
    using GetVersionFn = const char*(__cdecl*)();
    using GetHostFn = void(__cdecl*)(const char**, const char**);
    const auto getVersion = reinterpret_cast<GetVersionFn>(GetProcAddress(ntdll, "wine_get_version"));
    if (!getVersion) return {};
    if (const auto getHost = reinterpret_cast<GetHostFn>(GetProcAddress(ntdll, "wine_get_host_version"))) {
        const char* sysname = nullptr;
        const char* release = nullptr;
        getHost(&sysname, &release);
        if (sysname) host = std::string(sysname) + (release ? std::string(" ") + release : std::string());
    }
    const char* version = getVersion();
    return version ? version : "?";
}

// UE4 TNameEntryArray detection state (set by ValidateGNamesUE4, read by FindAll)
static bool g_isUE4NameArray = false;
static int  g_ue4NameStringOffset = 0x10;

// FNameEntry hash prefix size: some UE4 builds (e.g. UE4.26 / FF7Re) prepend a 4-byte
// ComparisonId/hash before the standard 2-byte header.  Layout:
//   Standard UE5:       [2B header] [string]        → headerOffset = 0
//   UE4.26 w/ hash:     [4B hash] [2B header] [string]  → headerOffset = 4
// Set by ValidateGNames when it detects the hash prefix.
static int g_fnameEntryHeaderOffset = 0;

// Validation debug log throttle — prevents scan.log rotation from massive
// false-positive output (e.g. 20K+ matches each producing 14+ debug lines).
// Reset per-pattern in ScanForTarget; validators check before logging.
static int  g_validationDbgCount = 0;
static constexpr int kMaxValidationDbgLogs = 10;

// ValidateGNames' 128-byte pool dump gets its own scan-wide budget so the per-offset
// probe lines can never starve it (see ValidateGNames). Not reset per-pattern: a handful
// of dumps across the whole scan is all we ever need to diagnose a pool layout.
static int  g_gnamesDumpCount = 0;
static constexpr int kMaxGNamesDumps = 8;

// ─────────────────────────────────────────────────────────────────────────────
// Symbol Export Fallback (RE-UE4SS technique)
// Many retail UE games export MSVC-mangled symbols. GetProcAddress resolves
// them in O(1), far faster than AOB scanning.
// ─────────────────────────────────────────────────────────────────────────────

// Try to resolve a symbol from loaded modules' export tables.
// Since the DLL is injected into the game process, GetModuleHandle(nullptr)
// returns the game executable's HMODULE.
static uintptr_t TrySymbolExport(const char* mangledName) {
    // Try main module first (most common case for monolithic builds)
    HMODULE hGame = GetModuleHandleW(nullptr);
    if (hGame) {
        FARPROC addr = GetProcAddress(hGame, mangledName);
        if (addr) {
            LOG_INFO("TrySymbolExport: Found '%s' in main module at 0x%llX",
                     mangledName, (unsigned long long)(uintptr_t)addr);
            return reinterpret_cast<uintptr_t>(addr);
        }
    }

    // Try other loaded modules (UE modular builds may split into separate DLLs)
    HMODULE modules[1024];
    DWORD cbNeeded = 0;
    if (EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &cbNeeded)) {
        DWORD count = static_cast<DWORD>((std::min)(static_cast<size_t>(cbNeeded / sizeof(HMODULE)), _countof(modules)));
        for (DWORD i = 0; i < count; ++i) {
            if (modules[i] == hGame) continue;
            FARPROC addr = GetProcAddress(modules[i], mangledName);
            if (addr) {
                wchar_t modName[MAX_PATH] = {};
                GetModuleFileNameW(modules[i], modName, MAX_PATH);
                // ⚠ CONVERT FIRST; NEVER `%ls`. [NONASCIILS-2026-08-24] — Sein formats with
                // a narrow vsnprintf, so a wide path with any character > 0xFF silently
                // empties the WHOLE record. See Methode.cpp for the full note.
                const std::string modU8 = Utf8Helpers::EncodeUtf16(modName, MAX_PATH);
                LOG_INFO("TrySymbolExport: Found '%s' in module '%s' at 0x%llX",
                         mangledName, modU8.c_str(), (unsigned long long)(uintptr_t)addr);
                return reinterpret_cast<uintptr_t>(addr);
            }
        }
    }

    return 0;
}

// Validate a candidate GObjects address (basic: check NumElements range)
// Helper: check if a pointer looks like a valid heap/data pointer (not code/null/low).
// Used by ValidateGObjects to reject false positives.
static bool LooksLikeDataPtr(uintptr_t ptr) {
    if (!Grimoire::IsUserspacePointer(ptr)) return false;
    // Reject pointers inside the game module's loaded range (code/rdata/data all contiguous)
    uintptr_t modBase = Macht::GetModuleBase(nullptr);
    uintptr_t modSize = Macht::GetModuleSize(nullptr);
    if (modBase && modSize && ptr >= modBase && ptr < modBase + modSize) return false;
    return true;
}

// [VND13-B1] Where a licensee-shifted UObjectBase keeps ClassPrivate (Kingdom Hearts 3: an 8-byte slot at +0x10).
constexpr int kShiftedUObjectClassOffset = 0x18;

// [VND13-B1] The array ValidateGObjects refused only because ClassPrivate is not at +0x10; 0 when none was seen.
static std::atomic<uintptr_t> g_shiftedUObjectHeadAt{0};
uintptr_t ShiftedUObjectHeadSeenAt() { return g_shiftedUObjectHeadAt.load(std::memory_order_relaxed); }
void ResetShiftedUObjectHead() { g_shiftedUObjectHeadAt.store(0, std::memory_order_relaxed); }

// Cyclic class pointer validation:
// Reads UObject pointers from chunk[0] and follows the obj->Class chain, with ClassPrivate at `classOff`.
// Valid UObjects have a chain that terminates at UClass (Class == itself).
// Returns true if >= 2 objects pass with any common FUObjectItem stride.
static bool ValidateCyclicClassChainAt(uintptr_t chunk0, int classOff) {
    if (!chunk0) return false;

    static const int kStrides[] = { 16, 24, 20 };   // UE5 (16), UE4 (24), alt (20) item sizes
    static const int kScanRange = 20;                // Scan up to 20 slots (early slots may be null)
    static const int kMinTried = 2;                  // Need at least 2 non-null objects to judge
    static const int kMinPass = 2;                   // Minimum passing objects
    static const int kMaxHops = 16;                  // Max class chain depth

    for (int stride : kStrides) {
        int passed = 0;
        int tried  = 0;

        for (int i = 0; i < kScanRange; i++) {
            uintptr_t objPtr = 0;
            if (!Macht::ReadSafe(chunk0 + i * stride, objPtr) || !objPtr) continue;
            if (!Grimoire::IsUserspacePointer(objPtr)) continue;
            tried++;

            // Follow Class chain: obj->Class->Class->... looking for self-referential UClass
            uintptr_t current = objPtr;
            bool valid = false;
            for (int hop = 0; hop < kMaxHops; hop++) {
                uintptr_t cls = 0;
                if (!Macht::ReadSafe(current + classOff, cls)) break;
                if (!Grimoire::IsUserspacePointer(cls)) break;

                // UClass terminates: its ClassPrivate points to itself
                uintptr_t clsCls = 0;
                if (!Macht::ReadSafe(cls + classOff, clsCls)) break;
                if (clsCls == cls) { valid = true; break; }

                current = cls;
            }
            if (valid) passed++;

            // Early exit: already have enough passing objects
            if (passed >= kMinPass) break;
        }

        if (tried >= kMinTried && passed >= kMinPass) return true;
    }
    return false;
}

static bool ValidateCyclicClassChain(uintptr_t chunk0) {
    return ValidateCyclicClassChainAt(chunk0, Grimoire::OFF_UOBJECT_CLASS);
}

// [VND13-B1] The class chain at the stock ClassPrivate is what decides; this only explains a refusal. An array that
// passed its preset's count and chunk checks and whose objects chain at +0x18 instead is a licensee-shifted head. On a
// stock head +0x18 is NamePrivate, which never forms a self-referencing chain, so a stock refusal records nothing.
static bool StockOrNoteShiftedHead(uintptr_t addr, uintptr_t base) {
    if (ValidateCyclicClassChain(base)) return true;
    if (ValidateCyclicClassChainAt(base, kShiftedUObjectClassOffset)) {
        uintptr_t none = 0;
        if (g_shiftedUObjectHeadAt.compare_exchange_strong(none, addr, std::memory_order_relaxed))
            Sein::Warn("SCAN:GObj", "ValidateGObjects: 0x%llX holds an object array whose objects keep ClassPrivate at "
                       "+0x%X, not +0x%X -- a licensee-shifted UObjectBase this DLL cannot read; refused",
                       static_cast<unsigned long long>(addr), kShiftedUObjectClassOffset, Grimoire::OFF_UOBJECT_CLASS);
    }
    return false;
}

// Upper bound on MaxElements for the strict (Tier 1) presets. MaxElements is
// MaxChunks * 64K, so it tracks the title's gc.MaxObjectsInGame, NOT its live object
// count -- a game that preallocates generously is normal, not corrupt (MaxChunks=161 ->
// MaxElements = 161 * 65536 = 10,551,296). A cap that rejects the CORRECT preset drops
// Tier 1 to the relaxed tier, which can pick a row that reads NumElements out of the
// frozen ObjLastNonGCIndex -- then only the startup CDOs are enumerated and every runtime
// object is invisible to every scan. 33.5M is still an order of magnitude below the
// values produced when the slot actually holds half of a pointer (hundreds of millions),
// which is what this bound exists to reject.
static constexpr uint32_t kStrictMaxCeiling  = 0x2000000;  // 33,554,432
// Looser bound for the relaxed (Tier 2) fallback, deliberately weaker than Tier 1's.
static constexpr uint32_t kRelaxedMaxCeiling = 0x4000000;  // 67,108,864

static bool ValidateGObjects(uintptr_t addr) {
    if (!addr) return false;

    // --- Tier 1: Try all known presets with full validation ---
    // Includes chunk consistency checks and decryption support.
    // maxCOff/numCOff = -1 means "flat" layout (no chunk indirection).
    // Flat arrays: Objects* points directly to FUObjectItem[], not FUObjectItem*[].
    // `wholeChunks`: the row also needs MaxElements == MaxChunks * 64K and NumChunks == NumElements / 64K + 1, the shape
    // FUObjectArray::AllocateObjectPool leaves; a licensee row carries it because it is weaker evidence than a stock one.
    struct { int objOff; int maxOff; int numOff; int maxCOff; int numCOff; const char* name; bool wholeChunks = false; }
        presets[] = {
        { 0x00, 0x10, 0x14, 0x18, 0x1C, "Default" },
        { 0x10, 0x00, 0x04, 0x08, 0x0C, "Back4Blood" },
        { 0x18, 0x10, 0x00, 0x14, 0x20, "Multiversus" },
        { 0x18, 0x00, 0x14, 0x10, 0x04, "MindsEye" },
        // Flat-Base — a FLAT FFixedUObjectArray presented at the FUObjectArray BASE rather than
        // at its ObjObjects sub-struct. Same obj/max/num as "UE4-Extended" but with no chunk
        // fields, so it is that row's flat twin.
        //
        // Why it has to exist: the "Flat" row below is written ObjObjects-RELATIVE
        // ({0x00,0x08,0x0C}), which silently assumes a flat array is only ever handed to us at
        // ObjObjects. That holds where a GObjects pattern carrying adjustment = -0x10 (GOBJ_V10 /
        // AV1 / AV2 / RE2 / V12) hits, because each offers ObjObjects as a second candidate. On
        // UE 4.11 and 4.13 those all MISS, every pattern that does hit resolves the BASE, and the
        // ObjObjects-relative row then reads NumElements out of the OpenForDisregardForGC *bool*
        // at +0x0C, so without this row such a title finds no winner at all — a preset gap, not
        // a pattern gap.
        //
        // Ordered BEFORE UE4-Extended deliberately: otherwise whether a flat title is read as
        // flat depends on whether the FCriticalSection dwords at +0x20/+0x24 happen to look like
        // sane chunk counts. It cannot steal a chunked title — applied to one, objPtr is the
        // chunk TABLE, so Item[0].Object is a chunk pointer and ValidateCyclicClassChain reads
        // its +0x10 (which is Item[0].ClusterRootIndex/SerialNumber, small ints) as ClassPrivate;
        // the self-referential-UClass terminator never appears and the row rejects.
        { 0x10, 0x18, 0x1C,   -1,   -1, "Flat-Base" },
        { 0x10, 0x18, 0x1C, 0x20, 0x24, "UE4-Extended" },
        { 0x10, 0x20, 0x24, 0x28, 0x2C, "UE5-Extended" },  // GC prefix + PreAllocatedObjects ptr
        { 0x00, 0x0C, 0x08, 0x14, 0x10, "UE5.8" },          // 5.8 dev: cache-locality reorder, PreAllocatedObjects @+0x18
        { 0x00, 0x08, 0x0C,   -1,   -1, "Flat" },           // FFixedUObjectArray: no chunks (OT / early UE4)
        // MindsEye (Build A Rocket Boy, UE 5.4.4 licensee fork). The AOB resolves the
        // FUObjectArray base, not ObjObjects, so the "MindsEye" row above — which is
        // written relative to FChunkedFixedUObjectArray — has to be shifted by +0x10.
        // This is exactly the Default -> UE5-Extended relationship already in this table.
        // Recovered by disassembling FUObjectArray::AllocateObjectPool (RVA 0x019B17B0):
        //   MaxElements +0x10, NumChunks +0x14, MaxChunks +0x20, NumElements +0x24, Objects +0x28.
        // Appended LAST: any address matching an earlier preset never reaches it.
        { 0x28, 0x10, 0x24, 0x20, 0x14, "MindsEye-Extended" },
        // [VND584-03] Dumper-7's UE 5.7 "Mistfall Hunter" variant (a508058): MaxChunks +0x04, NumChunks +0x08,
        // Objects +0x10, MaxElements +0x20, NumElements +0x24, from the FUObjectArray base. Aura carries the same row.
        { 0x10, 0x20, 0x24, 0x04, 0x08, "UE5.7-Mistfall" },
        // [VND10-A1] Phantom Blade Zero (UE 5.7.4, RE-UE4SS's MemberVariableLayout.ini): ObjObjects reordered to
        // MaxChunks, NumChunks, Objects, NumElements, MaxElements, PreAllocatedObjects; at ObjObjects, then at the base.
        // Appended last, so an address an earlier row takes never reaches them, and held to whole chunks, which pointer
        // halves and GC counters do not form (dll_core_test's VND10-A1-01 controls).
        { 0x08, 0x14, 0x10, 0x00, 0x04, "PBZ",      true },
        { 0x18, 0x24, 0x20, 0x10, 0x14, "PBZ-Base", true },
    };

    for (auto& P : presets) {
        int32_t num = 0, max = 0;
        if (!Macht::ReadSafe(addr + P.numOff, num)) continue;
        if (!Macht::ReadSafe(addr + P.maxOff, max)) continue;
        if (num < 0x1000 || num > 0x400000) continue;
        if (max < num || static_cast<uint32_t>(max) > kStrictMaxCeiling) continue;

        // Chunk consistency (if chunk offset fields are valid)
        if (P.maxCOff >= 0 && P.numCOff >= 0) {
            int32_t numC = 0, maxC = 0;
            if (!Macht::ReadSafe(addr + P.numCOff, numC)) continue;
            if (!Macht::ReadSafe(addr + P.maxCOff, maxC)) continue;
            if (numC < 1 || maxC < 1 || numC > maxC) continue;
            if (P.wholeChunks
                && (static_cast<int64_t>(max) != static_cast<int64_t>(maxC) * Grimoire::OBJECTS_PER_CHUNK
                    || numC != num / Grimoire::OBJECTS_PER_CHUNK + 1))
                continue;
        }

        uintptr_t objPtr = 0;
        if (!Macht::ReadSafe(addr + P.objOff, objPtr)) continue;
        objPtr = Aura::DecryptObjectPtr(objPtr);

        bool isFlat = (P.maxCOff < 0 && P.numCOff < 0);

        if (isFlat) {
            // Flat array: objPtr points directly to FUObjectItem[] data (no chunk indirection).
            // Dereferencing objPtr would give a UObject* (first item), not a chunk pointer.
            if (!LooksLikeDataPtr(objPtr)) continue;
            if (!StockOrNoteShiftedHead(addr, objPtr)) continue;
        } else {
            // Chunked array: objPtr is FUObjectItem** (array of chunk pointers)
            uintptr_t chunk0 = 0;
            if (!Macht::ReadSafe(objPtr, chunk0)) continue;

            if (chunk0 == 0) {
                if (!LooksLikeDataPtr(objPtr)) continue;
            } else {
                if (!LooksLikeDataPtr(chunk0)) continue;
            }

            // Cyclic class chain validation: verify actual UObject instances
            uintptr_t validateBase = chunk0 ? chunk0 : objPtr;
            if (!StockOrNoteShiftedHead(addr, validateBase)) continue;
        }

        Sein::Info("SCAN:GObj", "ValidateGObjects: Valid at 0x%llX (preset %s, Num=%d, Max=%d, Objects=0x%llX%s)",
                 static_cast<unsigned long long>(addr), P.name, num, max,
                 static_cast<unsigned long long>(objPtr), isFlat ? " [flat]" : "");
        return true;
    }

    // --- Tier 2: Relaxed fallback for an address no Tier 1 preset validates ---
    // Only check NumElements range + Objects pointer validity.
    // isFlat: objPtr is FUObjectItem[] directly (no chunk indirection).
    // maxOff/maxCOff/numCOff mirror the corresponding Tier 1 preset above (A/C<-Default,
    // B<-Back4Blood, D<-UE4-Extended, E<-UE5-Extended, F<-UE5.8, Flat<-Flat). maxOff feeds
    // an upper-bound sanity check (see kRelaxedMaxCeiling below) and the `ue58Early` guard.
    //
    // ue58Early: [UE58-ADJ10-WRONG-ANCHOR] 2026-11-19. Read 0x10 below a UE 5.8 FUObjectArray, D's slots hold
    // that array's ObjObjects with each count pair swapped: Objects at +0x10, NumElements / MaxElements at +0x18 /
    // +0x1C, NumChunks / MaxChunks at +0x20 / +0x24. That is the address a GObjects row with adjustment -0x10
    // offers first on 5.8. Its tell is a count above its max that is exactly the +0x24 dword's whole chunks, as
    // FUObjectArray::AllocateObjectPool leaves MaxElements. A genuine D array never has its count above its max, so
    // the guard refuses none; and it asks for the whole chunks, not only the order, because D also reads the halves
    // of a pre-5.8 PreAllocatedObjects above 16 TB in these slots, and validates that base when no other row does.
    struct { int numOff; int maxOff; int objOff; int maxCOff; int numCOff; bool isFlat; const char* name;
             bool ue58Early = false; } relaxed[] = {
        { 0x14, 0x10, 0x00, 0x18, 0x1C, false, "A/C" },
        { 0x04, 0x00, 0x10, 0x08, 0x0C, false, "B"   },
        { 0x1C, 0x18, 0x10,   -1,   -1, true,  "D-Flat" },  // flat twin of D — see "Flat-Base" above
        { 0x1C, 0x18, 0x10, 0x20, 0x24, false, "D", true },
        { 0x24, 0x20, 0x10, 0x28, 0x2C, false, "E"   },    // UE5-Extended: GC prefix + PreAllocatedObjects
        { 0x08, 0x0C, 0x00, 0x14, 0x10, false, "F"   },    // UE5.8: cache-locality reorder
        { 0x0C, 0x08, 0x00,   -1,   -1, true,  "Flat" },   // FFixedUObjectArray: no chunks (OT / early UE4)
    };

    // TWO relaxed passes, and the order between them is the point. Several rows read their
    // Objects pointer from the SAME offset (B, D and E all use +0x10), so the pointer +
    // cyclic-class-chain checks below cannot tell them apart — whichever row is listed first
    // and has a plausible-looking count slot wins. On a UE5-Extended layout that is B, whose
    // numOff (+0x04) lands on ObjLastNonGCIndex: a real, in-range, but FROZEN count of the
    // startup disregard-for-GC set. The array is then enumerated only up to the CDOs and
    // every runtime object is silently missing.
    //
    // Pass 1 requires the row's CHUNK fields to be self-consistent — the same numC/maxC check
    // Tier 1 applies, which is exactly what makes B reject on such a layout (its numCOff
    // +0x0C is OpenForDisregardForGC, a bool that reads 0). Pass 2 drops that requirement, so
    // the two passes accept exactly the addresses a single pass without it would: Pass 1
    // only decides WHICH row wins when more than one would.
    for (int pass = 0; pass < 2; ++pass) {
        const bool requireChunks = (pass == 0);
        for (auto& L : relaxed) {
            int32_t numElements = 0;
            if (!Macht::ReadSafe(addr + L.numOff, numElements)) continue;
            if (numElements < 0x1000 || numElements > 0x400000) continue;

            // Upper-bound sanity check on the MaxElements slot. A heap blob whose "num" slot
            // happens to fall in range is still betrayed by its "max" slot: in an ICU-like
            // locale blob, for one, that dword can be the low half of a module pointer and read
            // in the hundreds of millions. Deliberately WEAKER than Tier 1 (which also
            // rejects `max < num`): a loose ceiling, plus `ue58Early` where a row carries it, and
            // no check at all if the read fails. A title that raises gc.MaxObjectsInGame past our
            // strict cap — or whose max field is not where this row assumes — therefore still
            // reaches the relaxed accept path.
            int32_t maxElements = 0;
            const bool maxRead = Macht::ReadSafe(addr + L.maxOff, maxElements);
            if (maxRead && static_cast<uint32_t>(maxElements) > kRelaxedMaxCeiling) continue;

            // ue58Early (see the table): a count above its max that is the +0x24 dword's whole chunks is a UE 5.8
            // ObjObjects read 0x10 early, so this address is not the array's.
            if (L.ue58Early && maxRead && numElements > maxElements) {
                int32_t maxChunks58 = 0;
                if (Macht::ReadSafe(addr + 0x24, maxChunks58)
                    && static_cast<int64_t>(numElements)
                           == static_cast<int64_t>(maxChunks58) * Grimoire::OBJECTS_PER_CHUNK)
                    continue;
            }

            // Pass 1 only: chunk consistency, mirroring Tier 1. A row whose chunk slots are
            // unreadable or structurally impossible (no chunks, or more live than allocated)
            // is not describing this candidate's layout.
            if (requireChunks && L.maxCOff >= 0 && L.numCOff >= 0) {
                int32_t numC = 0, maxC = 0;
                if (!Macht::ReadSafe(addr + L.numCOff, numC)) continue;
                if (!Macht::ReadSafe(addr + L.maxCOff, maxC)) continue;
                if (numC < 1 || maxC < 1 || numC > maxC) continue;
            }

            uintptr_t objPtr = 0;
            if (!Macht::ReadSafe(addr + L.objOff, objPtr)) continue;
            objPtr = Aura::DecryptObjectPtr(objPtr);

            if (L.isFlat) {
                // Flat array: objPtr is FUObjectItem[] directly
                if (!LooksLikeDataPtr(objPtr)) continue;
                if (!ValidateCyclicClassChain(objPtr)) continue;
            } else {
                uintptr_t chunk0 = 0;
                if (!Macht::ReadSafe(objPtr, chunk0)) continue;

                if (chunk0 == 0) {
                    if (!LooksLikeDataPtr(objPtr)) continue;
                } else {
                    if (!LooksLikeDataPtr(chunk0)) continue;
                }

                // Cyclic class chain validation: verify actual UObject instances
                uintptr_t validateBase = chunk0 ? chunk0 : objPtr;
                if (!ValidateCyclicClassChain(validateBase)) continue;
            }

            Sein::Info("SCAN:GObj", "ValidateGObjects: Valid at 0x%llX (relaxed %s%s, Num=%d, Objects=0x%llX%s)",
                     static_cast<unsigned long long>(addr), L.name,
                     requireChunks ? "" : " no-chunk-check", numElements,
                     static_cast<unsigned long long>(objPtr), L.isFlat ? " [flat]" : "");
            return true;
        }
    }

    // Log failure with diagnostic info (throttled — data scan can produce 20K+ failures)
    if (g_validationDbgCount < kMaxValidationDbgLogs) {
        int32_t numA = 0, numB = 0, numD = 0;
        Macht::ReadSafe(addr + 0x14, numA);
        Macht::ReadSafe(addr + 0x04, numB);
        Macht::ReadSafe(addr + 0x1C, numD);
        Sein::Warn("SCAN:GObj", "ValidateGObjects: Failed at 0x%llX (Num@+14=%d, Num@+04=%d, Num@+1C=%d)",
                 static_cast<unsigned long long>(addr), numA, numB, numD);
    }
    return false;
}

// Forward declarations for validators used across sections
static bool CorroborateFNameChunk(uintptr_t chunkAddr);
static bool ValidateGNamesUE4(uintptr_t addr, int& outStringOffset);
static bool ValidateGNamesAny(uintptr_t addr);

// ─────────────────────────────────────────────────────────────────────────────
// Structural validation for GNames (FNamePool):
//   1. FRWLock at +0x00 should be 0 (unlocked)
//   2. CurrentBlock at +0x08 should be a small int
//   3. Blocks[CurrentBlock+1] should be NULL (no block after last used)
//   4. Blocks[0] starts with "None" FNameEntry (exact header format match)
//   5. Blocks[0] corroborated with UE type name markers
// ─────────────────────────────────────────────────────────────────────────────
static bool ValidateGNamesStructural(uintptr_t addr) {
    if (!addr) return false;

    // FRWLock at +0x00 should be 0 when not locked
    uint64_t rwLock = 0;
    if (!Macht::ReadSafe(addr, rwLock)) return false;
    if (rwLock != 0) {
        if (g_validationDbgCount++ < kMaxValidationDbgLogs)
            Sein::Debug("SCAN:GNam", "ValidateGNamesStructural: FRWLock=0x%llX (non-zero) at 0x%llX",
                      (unsigned long long)rwLock, (unsigned long long)addr);
        return false;
    }

    // CurrentBlock at +0x08
    int32_t currentBlock = 0;
    if (!Macht::ReadSafe(addr + 0x08, currentBlock)) return false;
    if (currentBlock < 0 || currentBlock > 8192) {
        if (g_validationDbgCount++ < kMaxValidationDbgLogs)
            Sein::Debug("SCAN:GNam", "ValidateGNamesStructural: CurrentBlock=%d out of range at 0x%llX",
                      currentBlock, (unsigned long long)addr);
        return false;
    }

    // Blocks[CurrentBlock+1] should be NULL (end sentinel)
    uintptr_t nextBlock = 0;
    if (!Macht::ReadSafe(addr + 0x10 + ((currentBlock + 1) * 8), nextBlock)) return false;
    if (nextBlock != 0) {
        if (g_validationDbgCount++ < kMaxValidationDbgLogs)
            Sein::Debug("SCAN:GNam", "ValidateGNamesStructural: Blocks[%d+1] = 0x%llX (non-null) at 0x%llX",
                      currentBlock, (unsigned long long)nextBlock, (unsigned long long)addr);
        return false;
    }

    // Blocks[0] should point to "None" FNameEntry
    uintptr_t block0 = 0;
    if (!Macht::ReadSafe(addr + 0x10, block0) || block0 == 0) return false;

    // Validate block0 as a "None" FNameEntry using exact header format matching.
    // Try both standard (header at +0, string at +2) and hash-prefixed (header at +4, string at +6).
    // For each, try Format A (header >> 6 = 4) and Format B ((header >> 1) & 0x7FF = 4).
    auto checkNoneAtOffset = [&](int hdrOff) -> bool {
        uint16_t header = 0;
        if (!Macht::ReadSafe(block0 + hdrOff, header)) return false;

        auto tryFormat = [&](int shift, int mask) -> bool {
            int len = (header >> shift) & mask;
            if (len != 4) return false;
            char name[5] = {};
            if (!Macht::ReadBytesSafe(block0 + hdrOff + 2, name, 4)) return false;
            return strcmp(name, "None") == 0;
        };

        return tryFormat(6, 0x3FF) || tryFormat(1, 0x7FF);
    };

    bool noneFound = checkNoneAtOffset(0);
    if (!noneFound) noneFound = checkNoneAtOffset(4);  // Hash-prefixed UE4.26 layout

    if (noneFound && g_fnameEntryHeaderOffset == 0) {
        // If standard check failed but hash-prefixed succeeded, record it
        if (!checkNoneAtOffset(0)) g_fnameEntryHeaderOffset = 4;
    }

    if (!noneFound) {
        if (g_validationDbgCount++ < kMaxValidationDbgLogs) {
            uint16_t h0 = 0, h4 = 0;
            Macht::ReadSafe(block0, h0);
            Macht::ReadSafe(block0 + 4, h4);
            Sein::Debug("SCAN:GNam", "ValidateGNamesStructural: Blocks[0] headers=0x%04X/0x%04X don't decode to 'None' at 0x%llX",
                      h0, h4, (unsigned long long)addr);
        }
        return false;
    }

    // Corroborate: the first chunk must also contain common UE type names
    // (ByteProperty, Object, Class, etc.) — random heap data won't have these.
    if (!CorroborateFNameChunk(block0)) {
        if (g_validationDbgCount++ < kMaxValidationDbgLogs)
            Sein::Debug("SCAN:GNam", "ValidateGNamesStructural: Blocks[0] corroboration failed at 0x%llX",
                      (unsigned long long)addr);
        return false;
    }

    Sein::Info("SCAN:GNam", "ValidateGNamesStructural: Valid FNamePool at 0x%llX (CurrentBlock=%d, corroborated)",
             (unsigned long long)addr, currentBlock);
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// DataScanGObjectsCandidates — core of the data-section GObjects scan.
// Collects RIP-relative static pointer references from .text that resolve into
// the data section, validates each as a GObjects/FUObjectArray, and appends up
// to `maxWanted` UNIQUE validated candidate addresses to `out` (skipping `avoid`).
//
// Shared by:
//   - FindGObjectsByDataScan       (maxWanted=1: original "first validated" fallback)
//   - Genau::CollectGObjectsCandidates (maxWanted>1: post-init decoy recovery)
// ─────────────────────────────────────────────────────────────────────────────
static void DataScanGObjectsCandidates(std::vector<uintptr_t>& out, uintptr_t avoid, size_t maxWanted,
                                       bool* outCancelled = nullptr) {
    Sein::Info("SCAN:GObj", "DataScanGObjectsCandidates: Collecting static pointer references...");

    uintptr_t base = Macht::GetModuleBase(nullptr);
    if (!base) return;
    size_t modSize = Macht::GetModuleSize(nullptr);
    if (!modSize) return;

    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + static_cast<DWORD>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;

    // Find code and data section ranges
    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    uintptr_t codeStart = 0, codeEnd = 0;
    uintptr_t dataStart = 0, dataEnd = 0;

    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (!section->Misc.VirtualSize || !section->VirtualAddress) continue;
        uintptr_t secBase = base + section->VirtualAddress;
        uintptr_t secEnd  = secBase + section->Misc.VirtualSize;

        if (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) {
            if (!codeStart || secBase < codeStart) codeStart = secBase;
            if (secEnd > codeEnd) codeEnd = secEnd;
        } else if (section->Characteristics & IMAGE_SCN_MEM_WRITE) {
            // First writable, non-exec section is the data section
            if (!dataStart) { dataStart = secBase; dataEnd = secEnd; }
        }
    }

    if (!codeStart || !dataStart) {
        Sein::Warn("SCAN:GObj", "DataScanGObjectsCandidates: Could not identify code/data sections");
        return;
    }

    Sein::Debug("SCAN:GObj", "DataScanGObjectsCandidates: code=[0x%llX-0x%llX], data=[0x%llX-0x%llX]",
              (unsigned long long)codeStart, (unsigned long long)codeEnd,
              (unsigned long long)dataStart, (unsigned long long)dataEnd);

    // Scan the code section for MOV reg,[rip+disp32] instructions (48 8B 0D / 48 8B 05 / 4C 8B 0D / etc.)
    // that resolve to addresses within the data section.
    // Opcodes: 48 8B {05,0D,15,1D,25,2D,35,3D} and 4C 8B {05,0D,15,1D,25,2D,35,3D}
    struct StaticPtr {
        uintptr_t instrAddr;    // address of the instruction
        uintptr_t targetAddr;   // resolved data-section address
    };
    std::vector<StaticPtr> bag;

    for (uintptr_t scan = codeStart; scan + 7 < codeEnd; ++scan) {
        // Whole-.text walk. RECOVERY path (reached only when the normal GObjects
        // resolve came back empty), so an abort means "recovery did not run" and the user
        // sees an unexplained empty object list — which is why the log line is not
        // decoration. void: the caller reads the (partial) bag and reports no winner.
        if ((scan & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("SCAN:GObj", "DataScanGObjectsCandidates: aborted (client gone / shutdown)");
            // [P1-GENAU-ABORT] Recorded AT THE BAIL, never re-derived later: Fern clears the per-command
            // flag once no connection that raised it is registered (ReevaluatePerCommandCancel), so a
            // later Tot::Requested() may no longer see this abort.
            if (outCancelled) *outCancelled = true;
            return;
        }
        uint8_t b0 = 0, b1 = 0, b2 = 0;
        if (!Macht::ReadSafe(scan, b0)) continue;
        if (b0 != 0x48 && b0 != 0x4C) continue;
        if (!Macht::ReadSafe(scan + 1, b1)) continue;
        if (b1 != 0x8B && b1 != 0x8D) continue;  // MOV or LEA
        if (!Macht::ReadSafe(scan + 2, b2)) continue;
        // ModR/M must be the RIP-relative form — mod=00 AND r/m=101. Testing r/m alone
        // also accepts mov rcx,[rbp-8] / mov rax,rbp; see Macht::IsRipRelativeModRM.
        if (!Macht::IsRipRelativeModRM(b2)) continue;

        // Inline RIP resolution (avoids Macht::ResolveRIP's per-call DEBUG logging
        // which produces ~98K lines and causes log rotation overflow)
        int32_t rel32 = 0;
        if (!Macht::ReadSafe<int32_t>(scan + 3, rel32)) continue;
        uintptr_t target = scan + 7 + rel32;
        if (!target) continue;

        // For MOV instructions (8B), the target is a pointer — dereference it
        uintptr_t value = target;
        if (b1 == 0x8B) {
            if (!Macht::ReadSafe(target, value) || !value) continue;
        }

        // Check if resolved address is in the data section range
        if (target >= dataStart && target < dataEnd) {
            bag.push_back({ scan, target });
        }
    }

    Sein::Info("SCAN:GObj", "DataScanGObjectsCandidates: Found %zu static pointers in data section", bag.size());

    // Try each candidate with GObjects validation
    // Throttle validation failure logging: data scan can produce 20K+ candidates,
    // each logging a WARN line on failure — causing log rotation overflow.
    int dataScanFailCount = 0;
    constexpr int kMaxDataScanFailLogs = 20;
    g_validationDbgCount = 0;  // Reset throttle for validators
    for (auto& sp : bag) {
        if (out.size() >= maxWanted) break;
        uintptr_t candidate = 0;
        if (!Macht::ReadSafe(sp.targetAddr, candidate) || !candidate) continue;
        if (avoid && candidate == avoid) continue;          // skip known-bad (decoy)
        bool dup = false;                                    // skip duplicates already collected
        for (uintptr_t c : out) { if (c == candidate) { dup = true; break; } }
        if (dup) continue;
        if (ValidateGObjects(candidate)) {
            Sein::Info("SCAN:GObj", "DataScanGObjectsCandidates: GObjects validated at 0x%llX (via instr@0x%llX)",
                     (unsigned long long)candidate, (unsigned long long)sp.instrAddr);
            out.push_back(candidate);
            continue;
        }
        dataScanFailCount++;
        if (dataScanFailCount == kMaxDataScanFailLogs) {
            Sein::Info("SCAN:GObj", "DataScanGObjectsCandidates: Throttling validation failure logs (showed first %d)",
                     kMaxDataScanFailLogs);
            g_validationDbgCount = kMaxValidationDbgLogs;  // Suppress further validator debug output
        }
    }
    if (dataScanFailCount > kMaxDataScanFailLogs) {
        Sein::Info("SCAN:GObj", "DataScanGObjectsCandidates: (%d validation failures were suppressed)",
                 dataScanFailCount - kMaxDataScanFailLogs);
    }
    if (out.empty()) {
        Sein::Warn("SCAN:GObj", "DataScanGObjectsCandidates: No valid GObjects found among %zu candidates", bag.size());
    }
}

// FindGObjectsByDataScan — fallback: first validated GObjects from the data scan.
static uintptr_t FindGObjectsByDataScan(bool* outCancelled = nullptr) {
    std::vector<uintptr_t> v;
    DataScanGObjectsCandidates(v, /*avoid=*/0, /*maxWanted=*/1, outCancelled);
    return v.empty() ? 0 : v[0];
}

// ─────────────────────────────────────────────────────────────────────────────
// Static-struct GObjects resolution (Avowed / Obsidian UE5.3 and similar).
//
// Some games place GUObjectArray as a STATIC FUObjectArray in the module's
// zero-init .data/BSS, and NO AOB pattern — not even RE-UE4SS/patternsleuth's —
// matches the code that references it. The struct is still referenced by
// `lea/mov reg,[rip+disp]` (e.g. inside FUObjectArray::AllocateUObjectIndex).
// Our regular data scan DEREFERENCES those .data slots (correct for heap-allocated
// GObjects), so it never tries the slot itself as the struct base and lands on
// decoys. This resolver probes a small window around each referenced .data slot
// as a standard UE5 chunked FUObjectArray and validates by CONTENT — the first
// objects must resolve to clean printable-ASCII names.
// ─────────────────────────────────────────────────────────────────────────────

// A real UObject name is short printable ASCII (e.g. "Class", "/Script/CoreUObject").
// A wrong base/stride decodes FName indices to garbage — non-ASCII (CJK) or control
// bytes — so an ASCII+alnum gate cleanly separates the true array from decoys.
static bool IsCleanAsciiName(const std::string& s) {
    if (s.empty() || s.size() > 128 || s == "None") return false;
    bool hasAlnum = false;
    for (unsigned char c : s) {
        if (c < 0x20 || c > 0x7E) return false;
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
            hasAlnum = true;
    }
    return hasAlnum;
}

// Score `base` as a chunked FUObjectArray: returns the count of clean-named objects among
// the first slots, or 0 if `base` is not a valid, name-resolving object array. The
// FUObjectItem stride is NOT fixed — Obsidian's UE5.3 packs it to 20 bytes (0x14) instead
// of the standard 24 (0x18) — so we try several and report the one that decodes cleanly via
// outStride (the winning stride, fed to Aura::InitWithExtendedLayout).
//
// [VND583-10] Nor are the array's geometry and the item's shape fixed.
// UE 5.8 moved ObjObjects to the FRONT of FUObjectArray and reordered FChunkedFixedUObjectArray
// (UObjectArray.h @5.8.3-release: Objects, NumElements, MaxElements, NumChunks, MaxChunks,
// PreAllocatedObjects), so its Objects is at +0x00 and NumElements at +0x08, not +0x10 / +0x24.
// And UE 5.7+ put FlagsAndRefCount first in the item, so the UObject* is at +0x08: read at +0x00,
// a 24-byte item still "passes" at stride 16, whose every third read lands on an object -- and
// the pool then loses two objects in three. Every geometry x object offset x stride is scored and
// the densest wins; outObjOff / outUE58 say which.
// ⭐ And a geometry must be SELF-CONSISTENT, not merely point at a real chunk table: a probe 0x10
// below a 5.8 array, read through the 5.0-5.7 geometry, finds the real Objects pointer at +0x10
// and the 5.8 MaxChunks at +0x24 as "NumElements" -- as many clean names as there are chunks, and
// a pool that holds only that many objects. So Num <= Max, 1 <= NumChunks <= MaxChunks,
// and Num <= NumChunks * OBJECTS_PER_CHUNK, as a real array's counts always are.
// [VND10-A1] `licensee`: a game's own geometry, which Aura::Init reads by detection (its row is in Aura's presets). It is
// listed last, held to whole chunks (MaxElements == MaxChunks * 64K, NumChunks == NumElements / 64K + 1), and loses a
// tie to a stock geometry, so a stock array scores as it did.
struct StaticArrayGeometry {
    int objectsOff; int numOff; int maxOff; int numChunksOff; int maxChunksOff; bool ue58; bool licensee = false;
};
static const StaticArrayGeometry kStaticGeometries[] = {
    { 0x10, 0x24, 0x20, 0x2C, 0x28, false },   // UE 5.0-5.7: four GC int32s, then {Objects, PreAllocated, Max, Num, MaxChunks, NumChunks}
    { 0x00, 0x08, 0x0C, 0x10, 0x14, true  },   // UE 5.8: ObjObjects FIRST; {Objects, Num, Max, NumChunks, MaxChunks, PreAllocated}
    { 0x18, 0x20, 0x24, 0x14, 0x10, false, true },   // Phantom Blade Zero: four GC int32s, then {MaxChunks, NumChunks, Objects, Num, Max, PreAllocated}
};
// 20 (Obsidian-packed), 24 (std), 16, 32, and 40 -- a UE 5.7+ Test build's item with its StatID
// pair.
static const int kStaticStrides[] = { 0x14, 0x18, 0x10, 0x20, 0x28 };
// The UObject* inside the item: +0x00 classic, +0x08 on UE 5.7+'s reordered item (FlagsAndRefCount first).
static const int kStaticObjOffs[]  = { 0x00, 0x08 };

static int ScoreGObjectsStaticBase(uintptr_t base, int* outStride, int* outObjOff = nullptr, bool* outUE58 = nullptr,
                                   bool* outLicensee = nullptr) {
    const int kProbe = 64;
    int bestClean = 0, bestStride = 0, bestObjOff = 0;
    bool bestUE58 = false, bestLicensee = false;
    for (const StaticArrayGeometry& g : kStaticGeometries) {
        uintptr_t chunkTable = 0;
        if (!Macht::ReadSafe(base + g.objectsOff, chunkTable)) continue;     // ObjObjects.Objects
        chunkTable = Aura::DecryptObjectPtr(chunkTable);
        if (!LooksLikeDataPtr(chunkTable)) continue;
        int32_t num = 0, maxE = 0, numC = 0, maxC = 0;
        if (!Macht::ReadSafe(base + g.numOff, num)) continue;               // NumElements
        if (num < 16 || num > Grimoire::SANITY_MAX_UOBJECTS) continue;
        if (!Macht::ReadSafe(base + g.maxOff, maxE) || !Macht::ReadSafe(base + g.numChunksOff, numC)
            || !Macht::ReadSafe(base + g.maxChunksOff, maxC)) continue;
        if (num > maxE || numC < 1 || numC > maxC
            || static_cast<int64_t>(num) > static_cast<int64_t>(numC) * Grimoire::OBJECTS_PER_CHUNK) continue;
        if (g.licensee && (static_cast<int64_t>(maxE) != static_cast<int64_t>(maxC) * Grimoire::OBJECTS_PER_CHUNK
                           || numC != num / Grimoire::OBJECTS_PER_CHUNK + 1)) continue;
        uintptr_t chunk0 = 0;
        if (!Macht::ReadSafe(chunkTable, chunk0) || !LooksLikeDataPtr(chunk0)) continue;

        // The first chunk is a contiguous FUObjectItem[]; the first entries are the
        // permanent core objects (Class / Package / etc.), all named.
        for (int objOff : kStaticObjOffs) {
            for (int stride : kStaticStrides) {
                if (objOff + 8 > stride) continue;
                int scanned = 0, clean = 0;
                for (int i = 0; i < kProbe && i < num; ++i) {
                    uintptr_t obj = 0;
                    if (!Macht::ReadSafe(chunk0 + static_cast<uintptr_t>(i) * stride + objOff, obj)) continue;
                    if (!LooksLikeDataPtr(obj)) continue;
                    ++scanned;
                    uint32_t nameIdx = 0;
                    if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, nameIdx)) continue;
                    if (IsCleanAsciiName(Serie::GetString(nameIdx))) ++clean;
                }
                // Require a clear majority of clean names plus an absolute floor.
                if (scanned >= 8 && clean >= 6 && clean * 2 >= scanned && clean > bestClean) {
                    bestClean = clean;
                    bestStride = stride;
                    bestObjOff = objOff;
                    bestUE58 = g.ue58;
                    bestLicensee = g.licensee;
                }
            }
        }
    }
    if (outStride) *outStride = bestStride;
    if (outObjOff) *outObjOff = bestObjOff;
    if (outUE58) *outUE58 = bestUE58;
    if (outLicensee) *outLicensee = bestLicensee;
    return bestClean;
}

uintptr_t FindGObjectsStaticStruct(int* outItemStride, bool* outCancelled, int* outItemObjOffset, bool* outUE58Array,
                                   bool* outLicenseeArray) {
    if (outItemStride) *outItemStride = 0;
    if (outItemObjOffset) *outItemObjOffset = 0;
    if (outUE58Array) *outUE58Array = false;
    if (outLicenseeArray) *outLicenseeArray = false;
    Sein::Info("SCAN:GObj", "FindGObjectsStaticStruct: scanning for a static FUObjectArray...");

    uintptr_t modBase = Macht::GetModuleBase(nullptr);
    if (!modBase) return 0;
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(modBase);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(modBase + static_cast<DWORD>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;

    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    uintptr_t codeStart = 0, codeEnd = 0, dataStart = 0, dataEnd = 0;
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (!section->Misc.VirtualSize || !section->VirtualAddress) continue;
        uintptr_t s0 = modBase + section->VirtualAddress;
        uintptr_t s1 = s0 + section->Misc.VirtualSize;
        if (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) {
            if (!codeStart || s0 < codeStart) codeStart = s0;
            if (s1 > codeEnd) codeEnd = s1;
        } else if (section->Characteristics & IMAGE_SCN_MEM_WRITE) {
            if (!dataStart || s0 < dataStart) dataStart = s0;
            if (s1 > dataEnd) dataEnd = s1;   // cover the zero-init (BSS) tail too
        }
    }
    if (!codeStart || !dataStart) return 0;

    // Collect every unique writable-.data slot referenced by lea/mov reg,[rip+disp].
    std::vector<uintptr_t> targets;
    targets.reserve(1u << 16);
    for (uintptr_t scan = codeStart; scan + 7 < codeEnd; ++scan) {
        // Whole-.text walk, and the sibling of DataScanGObjectsCandidates' above.
        // Also a RECOVERY path; returning 0 makes Frieren fall through to the heap
        // fallback, and Flamme::UpdateGObjectsMethod is inside the success branch only,
        // so an aborted run memoizes nothing.
        if ((scan & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("SCAN:GObj", "FindGObjectsStaticStruct: aborted (client gone / shutdown)");
            if (outCancelled) *outCancelled = true;   // [P1-GENAU-ABORT] recorded AT THE BAIL
            return 0;
        }
        uint8_t b0 = 0, b1 = 0, b2 = 0;
        if (!Macht::ReadSafe(scan, b0)) continue;
        if (b0 != 0x48 && b0 != 0x4C) continue;
        if (!Macht::ReadSafe(scan + 1, b1)) continue;
        if (b1 != 0x8B && b1 != 0x8D) continue;        // MOV / LEA
        if (!Macht::ReadSafe(scan + 2, b2)) continue;
        if (!Macht::IsRipRelativeModRM(b2)) continue;   // mod=00 AND r/m=101
        int32_t rel = 0;
        if (!Macht::ReadSafe<int32_t>(scan + 3, rel)) continue;
        uintptr_t tgt = scan + 7 + rel;
        if (tgt >= dataStart && tgt < dataEnd) targets.push_back(tgt);
    }
    std::sort(targets.begin(), targets.end());
    targets.erase(std::unique(targets.begin(), targets.end()), targets.end());
    Sein::Info("SCAN:GObj", "FindGObjectsStaticStruct: probing %zu unique .data refs", targets.size());

    // Probe a small window around each referenced slot — a code ref may point at any
    // member of the struct, so step back up to ObjAvailableList (+0x58) to find the base.
    uintptr_t bestBase = 0;
    int bestScore = 0, bestStride = 0, bestObjOff = 0;
    bool bestUE58 = false, bestLicensee = false;
    auto publish = [&]() {
        if (outItemStride) *outItemStride = bestStride;
        if (outItemObjOffset) *outItemObjOffset = bestObjOff;
        if (outUE58Array) *outUE58Array = bestUE58;
        if (outLicenseeArray) *outLicenseeArray = bestLicensee;
        Sein::Info("SCAN:GObj", "FindGObjectsStaticStruct: static GObjects at 0x%llX (clean=%d, stride=%d, "
                   "item object @+0x%02X, %s array)", static_cast<unsigned long long>(bestBase), bestScore,
                   bestStride, bestObjOff, bestLicensee ? "licensee" : bestUE58 ? "UE5.8" : "UE5.0-5.7");
    };
    for (uintptr_t tgt : targets) {
        for (int off = -0x58; off <= 0x10; off += 8) {
            int stride = 0, objOff = 0;
            bool ue58 = false, licensee = false;
            int score = ScoreGObjectsStaticBase(tgt + off, &stride, &objOff, &ue58, &licensee);
            // [VND10-A1] A stock geometry also takes a tie from a licensee one, so where both read the same objects
            // the stock reading stands.
            if (score > bestScore || (score > 0 && score == bestScore && bestLicensee && !licensee)) {
                bestScore = score;
                bestBase = tgt + off;
                bestStride = stride;
                bestObjOff = objOff;
                bestUE58 = ue58;
                bestLicensee = licensee;
            }
        }
        // [VND583-10] Unambiguous: a dense run of clean core objects -- but decided only once this
        // target's WHOLE window is scored. Deciding inside it would let a base 0x10 too low, just at
        // the bar, return before the true one was ever read.
        if (bestScore >= 32) {
            publish();
            return bestBase;
        }
    }
    if (bestBase) {
        publish();
    } else {
        Sein::Warn("SCAN:GObj", "FindGObjectsStaticStruct: no static FUObjectArray found");
    }
    return bestBase;
}

// ============================================================
// ScanForTarget — Unified AOB scanning engine
//
// Iterates all AobSignature entries for a target in priority order.
// For each pattern: AOBScanAll to find ALL matches, resolve RIP,
// apply adjustment, validate, and select the best result.
// Returns the winning address or 0 on failure.
// ============================================================

using ValidatorFn = bool(*)(uintptr_t);

struct PatternScanResult {
    const char* id       = nullptr;
    int         hitCount = 0;
    uintptr_t   selected = 0;
    bool        validated = false;
};

struct ScanReport {
    const char*                    targetName = "";
    std::vector<PatternScanResult> results;
    uintptr_t                      finalAddress = 0;
    uintptr_t                      scanAddr     = 0;  // AOB match address (instruction that references the pointer)
    const char*                    winningId    = nullptr;
    const AobSignature*            winningSig   = nullptr;  // Winning pattern (for AOB metadata)
    bool                           hintUsed     = false;    // true if winner came from hint cache
    // We stopped before every pattern had been tried, so `finalAddress == 0` says NOTHING
    // about whether the target exists in this image. Everything that persists or latches a
    // scan verdict must consult this first — a cancelled scan that is written
    // to the hint cache as method="not_found" destroys a good "aob" hint permanently, which
    // is strictly worse than the freeze the cancellation exists to prevent.
    //
    // Recorded AT THE BAIL, deliberately, and never re-derived later by calling
    // Tot::Requested() again: Fern clears the per-command flag as soon as no connection that
    // raised it is registered (ReevaluatePerCommandCancel), which can happen while this scan
    // is still unwinding, and the run would then silently look complete.
    bool                           cancelled    = false;
};

// The `*_method` label for a successful scan, from the winner's resolve kind: a symbol-export or
// CallFollow winner labelled "aob" would sit next to a pattern_id of "GWLD_EXP" and an empty AOB
// triple, three fields in the same payload contradicting each other.
//
// winningSig is null only if a winner was recorded without its signature; "aob" is the answer
// there, since a guess that changes behaviour is worse than a guess that preserves it.
static const char* ScanMethodFor(const ScanReport& report) {
    return report.winningSig ? ScanMethodName(report.winningSig->resolve) : "aob";
}

// Try to resolve a symbol export from any loaded module.
// Reuses the existing TrySymbolExport helper.
static uintptr_t ResolveSymbolExport(const AobSignature& sig, ValidatorFn validate) {
    uintptr_t addr = TrySymbolExport(sig.pattern);
    if (!addr) return 0;

    // Direct validation
    if (validate(addr)) return addr;

    // Deref and validate
    uintptr_t derefed = 0;
    if (Macht::ReadSafe(addr, derefed) && derefed && validate(derefed))
        return derefed;

    return 0;
}

// Scan the first N bytes of a function body for RIP-relative LEA/MOV
// instructions and validate each resolved target.
// Shared by CallFollow and SymbolCallFollow.
static uintptr_t ScanFunctionBodyForRipRef(
    uintptr_t funcAddr, const char* sigId, ValidatorFn validate, int scanBytes = 256)
{
    // BOUND THE SCAN TO THE REAL CALLEE. Without this the loop runs a flat 256 bytes
    // and its only stop condition is an unreadable page, which never fires inside a
    // module's .text — so on a short callee it reads straight into the next function
    // and can "succeed" on a reference that has nothing to do with the one we
    // followed -- even the right answer for the wrong reason, from a neighbouring
    // function's prologue. Most callees in the corpus are shorter than 256 bytes.
    //
    // Clamp with (end - funcAddr), NOT the entry length: funcAddr is frequently
    // mid-entry (6.8%-39.8% of call targets across the corpus), so the entry's own
    // length would over-run by exactly the part already behind us.
    //
    // A false return means LEAF or no exception directory — indistinguishable, and
    // both keep the flat 256 window. It is also the only path that can still
    // overrun; leaves are 12-17% of call targets across the corpus.
    int limit = scanBytes;
    uintptr_t fnBegin = 0, fnEnd = 0;
    const bool bounded = Macht::GetFunctionExtent(funcAddr, fnBegin, fnEnd)
                      && fnEnd > funcAddr
                      && static_cast<uintptr_t>(limit) > (fnEnd - funcAddr);
    if (bounded) limit = static_cast<int>(fnEnd - funcAddr);

    for (int off = 0; off + 7 <= limit; ++off) {
        uint8_t b0 = 0, b1 = 0, b2 = 0;
        if (!Macht::ReadSafe(funcAddr + off, b0)) break;
        if (b0 != 0x48 && b0 != 0x4C) continue;
        if (!Macht::ReadSafe(funcAddr + off + 1, b1)) break;
        if (b1 != 0x8B && b1 != 0x8D) continue;
        if (!Macht::ReadSafe(funcAddr + off + 2, b2)) break;
        if (!Macht::IsRipRelativeModRM(b2)) continue; // mod=00 AND r/m=101

        uintptr_t target = Macht::ResolveRIP(funcAddr + off, 3, 7);
        if (!target) continue;

        uintptr_t candidate = target;
        if (b1 == 0x8B) { // MOV — need deref
            if (!Macht::ReadSafe(target, candidate) || !candidate) continue;
        }

        if (validate(candidate)) {
            // Log WHICH limit applied. If a future engine shifts the site, an
            // "unbounded" hit near the 256 mark is the tell that we are reading past
            // the callee again — the failure this bound exists to make visible.
            LOG_INFO("FuncBodyScan [%s]: Found at 0x%llX (func+0x%X of %d, %s, %s)",
                     sigId, (unsigned long long)candidate, off, limit,
                     b1 == 0x8D ? "LEA" : "MOV",
                     bounded ? "bounded by .pdata" : "UNBOUNDED (leaf/no-xdata)");
            return candidate;
        }
    }
    return 0;
}

// [VND583-07] The body scan, then ONE call deeper. On a modular EDITOR build the exported FName::ToString
// holds no NamePoolData reference of its own: it `call`s a resolver whose body holds the
// `lea rdi,[rip+..]` = NamePoolData (after a `cmp [bNamePoolInitialized],0`). Without that step GNAM_EXP_*
// finds nothing, and the multi-module AOB fallback can take another module's own, NON-case-preserving name
// pool instead. Up to four calls in the exported body are followed; the validator decides.
// True when `addr` is in a committed, executable page (image OR private -- the unit test's code is
// VirtualAlloc'd). A call target that is not is a false E8 decode inside some other instruction.
static bool IsExecutablePage(uintptr_t addr) {
    if (addr < 0x10000) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD)) return false;
    return (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

static uintptr_t ScanFunctionAndCalleesForRipRef(uintptr_t funcAddr, const char* sigId, ValidatorFn validate) {
    if (uintptr_t hit = ScanFunctionBodyForRipRef(funcAddr, sigId, validate)) return hit;

    // The same bound as the body scan: the callee's own extent when .pdata has it, else 256 bytes.
    int limit = 256;
    uintptr_t fnBegin = 0, fnEnd = 0;
    if (Macht::GetFunctionExtent(funcAddr, fnBegin, fnEnd) && fnEnd > funcAddr
        && static_cast<uintptr_t>(limit) > (fnEnd - funcAddr))
        limit = static_cast<int>(fnEnd - funcAddr);

    int followed = 0;
    for (int off = 0; off + 5 <= limit && followed < 4; ++off) {
        uint8_t op = 0;
        if (!Macht::ReadSafe(funcAddr + off, op)) break;
        if (op != 0xE8) continue;
        int32_t rel = 0;
        if (!Macht::ReadSafe(funcAddr + off + 1, rel)) break;
        const uintptr_t callee = funcAddr + off + 5 + static_cast<intptr_t>(rel);
        if (!IsExecutablePage(callee)) continue;
        // With .pdata a real call lands on a function START; a mid-instruction E8 does not.
        uintptr_t cBegin = 0, cEnd = 0;
        if (Macht::GetFunctionExtent(callee, cBegin, cEnd) && cBegin != callee) continue;
        ++followed;
        if (uintptr_t hit = ScanFunctionBodyForRipRef(callee, sigId, validate)) {
            LOG_INFO("FuncBodyScan [%s]: ...reached through the call at func+0x%X (callee 0x%llX)",
                     sigId, off, (unsigned long long)callee);
            return hit;
        }
    }
    return 0;
}

// Follow a CALL instruction at callOffset within the matched pattern,
// then scan the called function's body for RIP-relative references.
// Used for GNames V7_FNAME_CTOR pattern.
//
// Every match is tried, first to last: any function called with such arguments matches, and the one
// wanted need not be called first. `lookedInto` holds the functions already scanned for this
// signature -- many matches call the same one.
static uintptr_t ResolveCallFollow(uintptr_t matchAddr, const AobSignature& sig, ValidatorFn validate,
                                   std::unordered_set<uintptr_t>& lookedInto) {
    uintptr_t callInstr = matchAddr + sig.callOffset;
    uint8_t opcode = 0;
    Macht::ReadSafe(callInstr, opcode);
    if (opcode != 0xE8) return 0;

    int32_t rel32 = 0;
    if (!Macht::ReadSafe(callInstr + 1, rel32)) return 0;
    uintptr_t funcAddr = callInstr + 5 + rel32;
    if (!lookedInto.insert(funcAddr).second) return 0;

    LOG_DEBUG("CallFollow [%s]: Following CALL to function at 0x%llX",
              sig.id, (unsigned long long)funcAddr);

    return ScanFunctionBodyForRipRef(funcAddr, sig.id, validate);
}

// Resolve a MSVC symbol export as a function address, then scan
// the function body for RIP-relative references to the target global.
// Used for GNames: FName::ToString/FName::FName export → FNamePool ref.
static uintptr_t ResolveSymbolCallFollow(const AobSignature& sig, ValidatorFn validate) {
    uintptr_t funcAddr = TrySymbolExport(sig.pattern);
    if (!funcAddr) return 0;

    LOG_DEBUG("SymbolCallFollow [%s]: Scanning function body at 0x%llX",
              sig.id, (unsigned long long)funcAddr);

    return ScanFunctionAndCalleesForRipRef(funcAddr, sig.id, validate);   // [VND583-07]
}

// Try resolving a single match address according to the signature's resolve strategy.
// Returns validated address or 0.
static uintptr_t TryResolveMatch(uintptr_t matchAddr, const AobSignature& sig, ValidatorFn validate) {
    uintptr_t instrAddr = matchAddr + sig.instrOffset;
    uintptr_t target = Macht::ResolveRIP(instrAddr, sig.opcodeLen, sig.totalLen);
    if (!target) return 0;

    // Try with adjustment first (e.g. -0x10), then without
    auto tryValidate = [&](uintptr_t addr) -> uintptr_t {
        if (!addr) return 0;
        // For GWorld write-patterns: check if pointer value is accessible
        if (sig.target == AobTarget::GWorld) {
            uintptr_t world = 0;
            if (!Macht::ReadSafe(addr, world)) return 0;
            if (!sig.gworldAllowNull && world == 0) return 0;
            // Basic pointer sanity for non-null values
            if (world != 0 && (!Grimoire::IsUserspacePointer(world)))
                return 0;
        }
        if (validate(addr)) return addr;
        return 0;
    };

    // RipDirect or first pass of RipBoth
    if (sig.resolve == AobResolve::RipDirect || sig.resolve == AobResolve::RipBoth) {
        if (sig.adjustment != 0) {
            uintptr_t adjusted = tryValidate(target + sig.adjustment);
            if (adjusted) return adjusted;
        }
        uintptr_t direct = tryValidate(target);
        if (direct) return direct;
    }

    // RipDeref or second pass of RipBoth
    if (sig.resolve == AobResolve::RipDeref || sig.resolve == AobResolve::RipBoth) {
        uintptr_t value = 0;
        if (Macht::ReadSafe(target, value) && value) {
            if (sig.adjustment != 0) {
                uintptr_t adjusted = tryValidate(value + sig.adjustment);
                if (adjusted) return adjusted;
            }
            uintptr_t derefed = tryValidate(value);
            if (derefed) return derefed;
        }
    }

    return 0;
}

// Batch size for multi-anchor AOBScanBatch. 8 patterns per batch means
// at most 8 AVX2 cmpeq operations per 32-byte window — negligible overhead
// compared to the massive memory bandwidth savings from scanning .text once
// per batch instead of once per pattern.
static constexpr int kBatchSize = 8;

// ── Module anchor for the multi-module fallback ──────────────────────────────
//
// GObjects resolves FIRST, so by the time GNames/GWorld/GEngine scan we know which
// module the engine's globals actually live in. That fact is worth more than any list.
//
// The hazard: when every in-executable GNames pattern misses, the multi-module fallback
// can match a data pattern inside a bundled SDK DLL (`EOSSDK-Win64-Shipping.dll`) whose
// pointer happens to reach a plausible name pool. ValidateGNames accepts it, and GObjects
// and GNames end up in different modules on a MONOLITHIC build, which cannot be right.
// Everything downstream fails from that one address — offsets fall back to defaults wrong
// for the build, GWorld does not deref — while the scan reports success throughout.
//
// The rule is structural, NOT a denylist of SDK names: a denylist covers only the modules
// someone listed. "The engine globals are all in one module unless the build is modular"
// needs no maintenance and cannot go stale.
//
// Multi-module support itself stays: a genuinely modular build puts GNames in
// CoreUObject.dll, which is what a pattern such as GNAM_SAT425 (Satisfactory 4.25) is
// for. When the anchor is a DLL we only REORDER; we refuse nothing.
static uintptr_t s_moduleAnchor = 0;

using Macht::ModuleOfAddress;

// A module's name for a log line or a refusal: Macht's leaf, or "(unknown)" when it cannot be read.
static std::string ModuleNameOf(HMODULE h) {
    std::string n = Macht::ModuleLeafUtf8(h);
    return n.empty() ? std::string("(unknown)") : n;
}

/// Classify where the anchor lives. `AnchorState::None` covers BOTH "GObjects has not
/// run yet" and "GObjects ran and failed" — from a scan-admission point of view those
/// are the same fact: nothing has confirmed this process is the UE process.
static Genau::AnchorState CurrentAnchorState() {
    // [A2-HEAP-ANCHOR-TEXT] The mapping is Genau::ClassifyAnchor, pinned by dll_helpers_test; only the questions to
    // Windows are asked here. An anchor in NO module (the data-scan fallback's heap FUObjectArray) is Heap, not None.
    const HMODULE anchorMod = s_moduleAnchor ? ModuleOfAddress(s_moduleAnchor) : nullptr;
    return Genau::ClassifyAnchor(s_moduleAnchor != 0, anchorMod != nullptr,
                                 anchorMod != nullptr && anchorMod == GetModuleHandleW(nullptr));
}

/// May the multi-module candidate at `resolved` be published? Delegates the RULE to the
/// pure predicate in Genau.h (which dll_helpers_test pins as a truth table) and does only
/// the impure part — asking Windows which module each address belongs to — here.
///
/// Does NOT log: a pattern with N matches all resolving to the same foreign pointer would
/// print N identical lines. The caller accumulates and prints one line per pattern.
static Genau::ModuleAdmission AdmitCandidate(uintptr_t resolved, bool producesAnchor,
                                             std::string* outModule) {
    if (!resolved) return Genau::ModuleAdmission::Accept;
    const HMODULE mainExe = GetModuleHandleW(nullptr);
    const HMODULE candMod = ModuleOfAddress(resolved);

    const auto verdict = Genau::AdmitMultiModuleCandidate(
        CurrentAnchorState(), /*candIsMainExe=*/ candMod == mainExe, producesAnchor);

    if (verdict != Genau::ModuleAdmission::Accept && outModule && outModule->empty())
        *outModule = ModuleNameOf(candMod);
    return verdict;
}

void SetModuleAnchor(uintptr_t gobjects) { s_moduleAnchor = gobjects; }

/// @param producesAnchor  true ONLY for FindGObjects. Deliberately has NO default: a
///        target added later must state whether it is the anchor producer, and the
///        compiler — not a reviewer — is what enforces that.
static uintptr_t ScanForTarget(
    const AobSignature* patterns, size_t count,
    ValidatorFn validate, ScanReport& report,
    bool tryMultiModule, bool producesAnchor,
    const char* hintPatternId = nullptr)
{
    // Sort entries by priority (patterns array is constexpr, so copy pointers)
    std::vector<const AobSignature*> sorted;
    sorted.reserve(count);
    for (size_t i = 0; i < count; ++i) sorted.push_back(&patterns[i]);
    std::sort(sorted.begin(), sorted.end(),
              [](const AobSignature* a, const AobSignature* b) { return a->priority < b->priority; });

    // ── Hint phase: try cached winning pattern first ─────────────────
    // If a previous scan recorded a winning AOB pattern for this PE hash,
    // try it first as a single-pattern scan before the normal phases.
    // On hit: immediate return (massive speedup for repeat scans).
    // On miss: remove from list (avoid re-scanning) and fall through.
    if (hintPatternId && hintPatternId[0]) {
        auto it = std::find_if(sorted.begin(), sorted.end(),
            [&](const AobSignature* s) { return strcmp(s->id, hintPatternId) == 0; });

        if (it != sorted.end()) {
            const AobSignature* hintSig = *it;

            // Only use hint for AOB-type patterns (not exports/callfollow)
            if (hintSig->resolve != AobResolve::SymbolExport &&
                hintSig->resolve != AobResolve::SymbolCallFollow &&
                hintSig->resolve != AobResolve::CallFollow) {

                LOG_INFO("[%s] Hint: trying cached pattern '%s' first...",
                         report.targetName, hintPatternId);

                g_validationDbgCount = 0;

                // ⚠ Every match, not the first. The hint fast path MUST NOT be weaker than the
                // full scan that produced the hint: the batch path this shortcuts hands Pass 1
                // EVERY match and walks them until one validates. On the first match alone, a pattern whose
                // first match fails validation would be logged as a MISS and then ERASED from
                // the pattern set below — hiding it from the very path that would find the
                // later, valid match — and the false "not found" would PERSIST over a good hint,
                // so the failure would oscillate: fail -> hint destroyed -> cold scan succeeds ->
                // hint saved -> fail again.
                auto hintT0 = std::chrono::high_resolution_clock::now();
                std::vector<uintptr_t> hintHits = Macht::AOBScanAll(hintSig->pattern);
                auto hintT1 = std::chrono::high_resolution_clock::now();
                auto hintUs = std::chrono::duration_cast<std::chrono::microseconds>(hintT1 - hintT0).count();

                PatternScanResult pr;
                pr.id = hintSig->id;
                // The REPORTED count is the real one, every match, never `matchAddr ? 1 : 0`: the
                // report and the reality must not be computed by different code paths.
                pr.hitCount = static_cast<int>(hintHits.size());   // hitCount is int (see PatternScanResult)

                // Same cap and the same "first validated match wins" rule as Pass 1, so the
                // two paths cannot disagree about what this pattern resolves to.
                constexpr size_t kMaxValidateHint = 4096;
                uintptr_t matchAddr = 0;
                uintptr_t resolved   = 0;
                size_t    hintTried  = 0;
                for (uintptr_t cand : hintHits) {
                    if (++hintTried > kMaxValidateHint) {
                        LOG_WARN("[%s] %s: %zu matches — hint validation capped at %zu",
                                 report.targetName, hintSig->id, hintHits.size(), kMaxValidateHint);
                        break;
                    }
                    uintptr_t r2 = TryResolveMatch(cand, *hintSig, validate);
                    if (r2) { matchAddr = cand; resolved = r2; break; }
                }

                if (!hintHits.empty()) {
                    pr.selected = resolved;
                    pr.validated = (resolved != 0);
                    // Only record the hint's own attempt when it WON. On a miss the
                    // pattern stays in `sorted` and the batch passes below scan it
                    // again, so pushing here would put the same pattern in report.results
                    // twice — inflating "N patterns tried" and listing it twice in the
                    // per-pattern dump. The batch pass is the one that
                    // reports, because it is the one whose verdict is final.
                    if (resolved) {
                        report.results.push_back(pr);
                        LOG_INFO("[%s] Hint HIT: '%s' -> 0x%llX (scan %lld us, skipping remaining patterns)",
                                 report.targetName, hintPatternId,
                                 static_cast<unsigned long long>(resolved),
                                 static_cast<long long>(hintUs));
                        report.finalAddress = resolved;
                        report.scanAddr = matchAddr;
                        report.winningId = hintSig->id;
                        report.winningSig = hintSig;
                        report.hintUsed = true;
                        return resolved;
                    }
                }

                LOG_INFO("[%s] Hint MISS: '%s' (%zu matches, none validated; scan %lld us) — "
                         "falling back to full scan",
                         report.targetName, hintPatternId, hintHits.size(),
                         static_cast<long long>(hintUs));

                // NOTHING is erased: the hint path must never be weaker than the scan that
                // produced the hint. Macht::AOBScanAll with no moduleBase answers "no
                // match in the MAIN module" (it defaults to GetModuleBase(nullptr)), while
                // Pass 2 below exists precisely for patterns with zero main-module hits and
                // re-scans them across every loaded module. Erasing on an empty result would
                // remove the pattern before the only pass that could still find it — a target
                // living in another module would be unresolvable on any run that had a hint,
                // and resolvable on the cold run that had none.
            } else {
                LOG_INFO("[%s] Hint: pattern '%s' is non-AOB type (%d), skipping hint",
                         report.targetName, hintPatternId, static_cast<int>(hintSig->resolve));
            }
        } else {
            LOG_INFO("[%s] Hint: cached pattern '%s' not found in current pattern set",
                     report.targetName, hintPatternId);
        }
    }

    // ── Phase 1: Handle non-AOB patterns sequentially ────
    // Symbol exports, CallFollow, etc. are rare (priority 0-5) and don't
    // benefit from batching. Process them first with immediate early exit.
    std::vector<const AobSignature*> aobPatterns;
    aobPatterns.reserve(sorted.size());

    for (const AobSignature* sig : sorted) {
        g_validationDbgCount = 0;

        PatternScanResult pr;
        pr.id = sig->id;

        // ── Symbol Export (variable) ─────────────────────────
        if (sig->resolve == AobResolve::SymbolExport) {
            uintptr_t result = ResolveSymbolExport(*sig, validate);
            pr.hitCount = result ? 1 : 0;
            pr.selected = result;
            pr.validated = (result != 0);
            report.results.push_back(pr);
            if (result) {
                LOG_INFO("[%s] %s: Symbol export -> 0x%llX",
                         report.targetName, sig->id, (unsigned long long)result);
                report.finalAddress = result;
                report.winningId = sig->id;
                report.winningSig = sig;
                return result;
            }
            continue;
        }

        // ── Symbol Call Follow (function → scan body) ────────
        if (sig->resolve == AobResolve::SymbolCallFollow) {
            uintptr_t result = ResolveSymbolCallFollow(*sig, validate);
            pr.hitCount = result ? 1 : 0;
            pr.selected = result;
            pr.validated = (result != 0);
            report.results.push_back(pr);
            if (result) {
                LOG_INFO("[%s] %s: SymbolCallFollow -> 0x%llX",
                         report.targetName, sig->id, (unsigned long long)result);
                report.finalAddress = result;
                report.winningId = sig->id;
                report.winningSig = sig;
                return result;
            }
            continue;
        }

        // ── CallFollow ───────────────────────────────────────
        if (sig->resolve == AobResolve::CallFollow) {
            const std::vector<uintptr_t> hits = Macht::AOBScanAll(sig->pattern);
            pr.hitCount = static_cast<int>(hits.size());
            uintptr_t matchAddr = 0;
            std::unordered_set<uintptr_t> lookedInto;
            for (uintptr_t hit : hits) {
                pr.selected = ResolveCallFollow(hit, *sig, validate, lookedInto);
                pr.validated = pr.selected != 0;
                if (pr.validated) { matchAddr = hit; break; }
            }
            report.results.push_back(pr);
            if (pr.validated) {
                LOG_INFO("[%s] %s: CallFollow -> 0x%llX",
                         report.targetName, sig->id, (unsigned long long)pr.selected);
                report.finalAddress = pr.selected;
                report.scanAddr = matchAddr;
                report.winningId = sig->id;
                report.winningSig = sig;
                return pr.selected;
            }
            continue;
        }

        // Collect AOB patterns for batched scanning
        aobPatterns.push_back(sig);
    }

    // ── Phase 2: Batched AOB scanning ────────────────────────────────
    // Process AOB patterns in batches of kBatchSize. Each batch scans
    // .text ONCE for all patterns in the batch (multi-anchor AVX2).
    const int totalAob = static_cast<int>(aobPatterns.size());
    const int totalBatches = (totalAob + kBatchSize - 1) / kBatchSize;

    auto batchT0 = std::chrono::high_resolution_clock::now();

    for (int batchIdx = 0; batchIdx < totalBatches; ++batchIdx) {
        // Cancellation lives HERE, at the pattern boundary, and deliberately not
        // inside Macht: the largest indivisible unit below this line is one AOBScanBatch,
        // short against CE's 5000 ms ceiling. Polling
        // inside Macht's AVX2 strides would cost a relaxed atomic load per 32 bytes, for
        // no measurable gain in responsiveness.
        if (Tot::Requested()) {
            report.cancelled = true;
            LOG_WARN("[%s] AOB scan CANCELLED after %d/%d batches (client gone / shutdown) — "
                     "results are partial and MUST NOT be published",
                     report.targetName, batchIdx, totalBatches);
            return 0;
        }
        const int batchStart = batchIdx * kBatchSize;
        const int batchEnd   = (std::min)(batchStart + kBatchSize, totalAob);
        const int batchCount = batchEnd - batchStart;

        // Build pattern string array + index mapping for AOBScanBatch
        std::vector<const char*> patStrings(batchCount);
        std::vector<int>         patIndices(batchCount);
        for (int j = 0; j < batchCount; ++j) {
            patStrings[j] = aobPatterns[batchStart + j]->pattern;
            patIndices[j] = j;
        }

        auto t0 = std::chrono::high_resolution_clock::now();
        auto batchResults = Macht::AOBScanBatch(
            patStrings.data(), patIndices.data(), batchCount);
        auto t1 = std::chrono::high_resolution_clock::now();
        auto batchUs = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

        LOG_INFO("[%s] Batch %d/%d (%d patterns): scanned in %lld us",
                 report.targetName, batchIdx + 1, totalBatches, batchCount,
                 static_cast<long long>(batchUs));

        // ── Two-pass validation within each batch ──────────────────────
        // Pass 1: Validate patterns that got batch hits (no extra I/O).
        //         If a winner is found here, multi-module fallback for
        //         zero-hit patterns is skipped entirely.
        // Pass 2: Multi-module fallback for zero-hit patterns (expensive,
        //         only runs when pass 1 finds no winner).

        // Pass 1: batch-hit patterns in priority order
        for (int j = 0; j < batchCount; ++j) {
            if (batchResults[j].matches.empty()) continue;

            const AobSignature* sig = aobPatterns[batchStart + j];
            g_validationDbgCount = 0;

            PatternScanResult pr;
            pr.id = sig->id;
            pr.hitCount = static_cast<int>(batchResults[j].matches.size());

            // Try to validate each match.
            //
            // Bounded. Validation is not free — every candidate costs several SEH-guarded
            // reads — and an over-generic pattern (`lea rcx,[rip]; call`, three literal
            // bytes) can produce five- and six-figure match counts, ALL of which would be
            // validated before the scan could reach the patterns that actually work. The
            // cap keeps that failure mode bounded for any pattern: if the correct site is not within the
            // first kMaxValidatePerPattern matches, the pattern was not selective enough to
            // be trusted anyway. Logged loudly so it is visible rather than silent.
            constexpr size_t kMaxValidatePerPattern = 4096;
            uintptr_t bestResult = 0;
            uintptr_t bestMatchAddr = 0;
            size_t tried = 0;
            for (uintptr_t matchAddr : batchResults[j].matches) {
                if (++tried > kMaxValidatePerPattern) {
                    LOG_WARN("[%s] %s: %zu matches — validation capped at %zu. This pattern is "
                             "too generic; consider tightening or removing it.",
                             report.targetName, sig->id,
                             batchResults[j].matches.size(), kMaxValidatePerPattern);
                    break;
                }
                uintptr_t resolved = TryResolveMatch(matchAddr, *sig, validate);
                if (resolved) {
                    bestResult = resolved;
                    bestMatchAddr = matchAddr;
                    break; // Take first validated match
                }
            }

            if (g_validationDbgCount > kMaxValidationDbgLogs) {
                LOG_INFO("[%s] %s: Validation debug output throttled (%d entries, showed first %d)",
                         report.targetName, sig->id, g_validationDbgCount, kMaxValidationDbgLogs);
            }

            pr.selected = bestResult;
            pr.validated = (bestResult != 0);
            report.results.push_back(pr);

            if (bestResult) {
                if (pr.hitCount > 1) {
                    LOG_INFO("[%s] %s: %d matches, validated -> 0x%llX",
                             report.targetName, sig->id, pr.hitCount,
                             (unsigned long long)bestResult);
                } else {
                    LOG_INFO("[%s] %s: Unique match -> 0x%llX",
                             report.targetName, sig->id,
                             (unsigned long long)bestResult);
                }

                auto totalUs = std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::high_resolution_clock::now() - batchT0).count();
                LOG_INFO("[%s] AOB scan total: %lld us (%d batches, winner in batch %d)",
                         report.targetName, static_cast<long long>(totalUs),
                         batchIdx + 1, batchIdx + 1);

                report.finalAddress = bestResult;
                report.scanAddr = bestMatchAddr;
                report.winningId = sig->id;
                report.winningSig = sig;
                return bestResult;
            }

            LOG_INFO("[%s] %s: %d match(es), none validated",
                     report.targetName, sig->id, pr.hitCount);
        }

        // Pass 2: multi-module fallback for zero-hit patterns
        if (tryMultiModule) {
            for (int j = 0; j < batchCount; ++j) {
                if (!batchResults[j].matches.empty()) continue; // processed in pass 1

                // The expensive half. One AOBScanAllModules re-enumerates every loaded
                // module and scans each one it admits — seconds on a title with hundreds of modules, where it
                // is nearly all of the SparseDelegates phase.
                if (Tot::Requested()) {
                    report.cancelled = true;
                    LOG_WARN("[%s] multi-module fallback CANCELLED (client gone / shutdown) — "
                             "results are partial and MUST NOT be published", report.targetName);
                    return 0;
                }

                const AobSignature* sig = aobPatterns[batchStart + j];
                g_validationDbgCount = 0;

                auto multiMatches = Macht::AOBScanAllModules(sig->pattern);

                PatternScanResult pr;
                pr.id = sig->id;
                pr.hitCount = static_cast<int>(multiMatches.size());

                if (multiMatches.empty()) {
                    report.results.push_back(pr);
                    continue;
                }

                // Try candidates in the ANCHOR's module first. On a monolithic build a
                // match anywhere else is then refused outright rather than merely
                // deprioritised — see the s_moduleAnchor block above for the EOSSDK
                // misresolution this prevents.
                if (s_moduleAnchor) {
                    const HMODULE anchorMod = ModuleOfAddress(s_moduleAnchor);
                    std::stable_sort(multiMatches.begin(), multiMatches.end(),
                        [&](uintptr_t a, uintptr_t b) {
                            const bool aIn = ModuleOfAddress(a) == anchorMod;
                            const bool bIn = ModuleOfAddress(b) == anchorMod;
                            return aIn && !bIn;   // same-module first, order otherwise kept
                        });
                }

                uintptr_t bestResult = 0;
                uintptr_t bestMatchAddr = 0;
                int         refusedCount = 0;
                uintptr_t   refusedAddr  = 0;
                std::string refusedModule;
                auto        refusedWhy   = Genau::ModuleAdmission::Accept;
                for (uintptr_t matchAddr : multiMatches) {
                    uintptr_t resolved = TryResolveMatch(matchAddr, *sig, validate);
                    // Gate on the RESOLVED address, not the match site: the match is only
                    // where the instruction sits, while `resolved` is the pointer we are
                    // about to hand the whole dumper.
                    const auto admission = AdmitCandidate(resolved, producesAnchor, &refusedModule);
                    if (resolved && admission != Genau::ModuleAdmission::Accept) {
                        ++refusedCount;
                        refusedAddr = resolved;
                        refusedWhy  = admission;
                        continue;
                    }
                    if (resolved) {
                        bestResult = resolved;
                        bestMatchAddr = matchAddr;
                        break;
                    }
                }
                if (refusedCount) {
                    // Three refusal reasons, three messages. The monolithic one ASSERTS a fact
                    // about the build that the unanchored one has not established — reporting
                    // the unanchored case with the monolithic text is a claim we cannot back.
                    if (refusedWhy == Genau::ModuleAdmission::RefuseUnanchored) {
                        Sein::Warn("SCAN", "[%s] %s: REFUSED %d match(es) resolving to 0x%llX in '%s' "
                                   "— GObjects never validated this run, so nothing has confirmed "
                                   "this process is the UE process; a match in an arbitrary loaded "
                                   "module is not admissible",
                                   report.targetName, sig->id, refusedCount,
                                   (unsigned long long)refusedAddr, refusedModule.c_str());
                    } else if (refusedWhy == Genau::ModuleAdmission::RefuseHeapAnchored) {
                        // [A2-HEAP-ANCHOR-TEXT] GObjects DID validate -- on the heap, where the data-scan fallback's
                        // FUObjectArray lives. The unanchored text above says it never validated.
                        Sein::Warn("SCAN", "[%s] %s: REFUSED %d match(es) resolving to 0x%llX in '%s' "
                                   "— GObjects validated on the HEAP (a data-scan FUObjectArray lives in no module), "
                                   "so no module anchors this build; a match in a foreign module is not admissible",
                                   report.targetName, sig->id, refusedCount,
                                   (unsigned long long)refusedAddr, refusedModule.c_str());
                    } else {
                        Sein::Warn("SCAN", "[%s] %s: REFUSED %d match(es) resolving to 0x%llX in '%s' "
                                   "— GObjects resolved inside the main executable, so this build is "
                                   "monolithic and the engine globals cannot live in another module",
                                   report.targetName, sig->id, refusedCount,
                                   (unsigned long long)refusedAddr, refusedModule.c_str());
                    }
                }

                if (g_validationDbgCount > kMaxValidationDbgLogs) {
                    LOG_INFO("[%s] %s: Validation debug output throttled (%d entries, showed first %d)",
                             report.targetName, sig->id, g_validationDbgCount, kMaxValidationDbgLogs);
                }

                pr.selected = bestResult;
                pr.validated = (bestResult != 0);
                report.results.push_back(pr);

                if (bestResult) {
                    if (pr.hitCount > 1) {
                        LOG_INFO("[%s] %s: %d matches (multi-module), validated -> 0x%llX",
                                 report.targetName, sig->id, pr.hitCount,
                                 (unsigned long long)bestResult);
                    } else {
                        LOG_INFO("[%s] %s: Unique match (multi-module) -> 0x%llX",
                                 report.targetName, sig->id,
                                 (unsigned long long)bestResult);
                    }

                    auto totalUs = std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::high_resolution_clock::now() - batchT0).count();
                    LOG_INFO("[%s] AOB scan total: %lld us (%d batches, winner in batch %d, multi-module)",
                             report.targetName, static_cast<long long>(totalUs),
                             batchIdx + 1, batchIdx + 1);

                    report.finalAddress = bestResult;
                    report.scanAddr = bestMatchAddr;
                    report.winningId = sig->id;
                    report.winningSig = sig;
                    return bestResult;
                }

                LOG_INFO("[%s] %s: %d match(es) (multi-module), none validated",
                         report.targetName, sig->id, pr.hitCount);
            }
        } else {
            // Record zero-hit patterns for report (no multi-module)
            for (int j = 0; j < batchCount; ++j) {
                if (!batchResults[j].matches.empty()) continue;
                PatternScanResult pr;
                pr.id = aobPatterns[batchStart + j]->id;
                report.results.push_back(pr);
            }
        }
    }

    auto totalUs = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::high_resolution_clock::now() - batchT0).count();
    LOG_INFO("[%s] AOB scan exhausted: %lld us (%d patterns in %d batches, no winner)",
             report.targetName, static_cast<long long>(totalUs), totalAob, totalBatches);

    return 0;
}

// Log the scan report summary and per-pattern details for analysis.
// Output goes to scan.log for post-mortem diagnosis.
// Extract summary stats from a ScanReport for EnginePointers propagation.
static void ExtractScanStats(const ScanReport& report, int& triedCount, int& hitCount) {
    triedCount = static_cast<int>(report.results.size());
    hitCount = 0;
    for (const auto& r : report.results) {
        if (r.hitCount > 0) ++hitCount;
    }
}

static void LogScanReport(const ScanReport& report) {
    int totalPatterns = static_cast<int>(report.results.size());
    int patternsWithHits = 0;
    int patternsValidated = 0;
    for (auto& r : report.results) {
        if (r.hitCount > 0) ++patternsWithHits;
        if (r.validated) ++patternsValidated;
    }

    // Summary line
    if (report.finalAddress) {
        Sein::Info("SCAN", "=== %s: %d patterns tried, %d with hits, winner: %s -> 0x%llX%s ===",
                 report.targetName, totalPatterns, patternsWithHits,
                 report.winningId ? report.winningId : "?",
                 (unsigned long long)report.finalAddress,
                 report.hintUsed ? " (hint)" : "");
    } else {
        Sein::Warn("SCAN", "=== %s: %d patterns tried, %d with hits, NONE validated ===",
                 report.targetName, totalPatterns, patternsWithHits);
    }

    // Per-pattern detail: list all patterns with hits (INFO) and 0-hit (DEBUG)
    for (auto& r : report.results) {
        if (r.validated) {
            Sein::Info("SCAN", "  [%s] %-16s hits=%-4d -> 0x%llX  [WINNER]",
                     report.targetName, r.id, r.hitCount,
                     (unsigned long long)r.selected);
        } else if (r.hitCount > 0) {
            Sein::Info("SCAN", "  [%s] %-16s hits=%-4d  (not validated)",
                     report.targetName, r.id, r.hitCount);
        } else {
            Sein::Debug("SCAN", "  [%s] %-16s hits=0",
                      report.targetName, r.id);
        }
    }
}

// ============================================================
// Scan method tracking — set by each Find function, read by FindAll()
// ============================================================
static const char* s_gobjectsMethod        = "not_found";
static const char* s_gnamesMethod           = "not_found";
static const char* s_gworldMethod           = "not_found";
static const char* s_sparseDelegatesMethod  = "not_found";

// File-scope ScanReports, so FindAll() can read winningId + stats
static ScanReport s_gobjectsReport;
static ScanReport s_gnamesReport;
static ScanReport s_gworldReport;
static ScanReport s_sparseReport;

// ============================================================
// FindGObjects — unified scan + data-section fallback
// ============================================================

uintptr_t FindGObjects(const char* hintPatternId) {
    s_gobjectsMethod = "not_found";
    Sein::Info("SCAN:GObj", "FindGObjects: Scanning for GObjects...");

    s_gobjectsReport = ScanReport{};
    ScanReport& report = s_gobjectsReport;
    report.targetName = "GObjects";

    uintptr_t result = ScanForTarget(
        Sig::GOBJECTS_PATTERNS, std::size(Sig::GOBJECTS_PATTERNS),
        ValidateGObjects, report, /*tryMultiModule=*/true,
        /*producesAnchor=*/true,    // GObjects IS the anchor; it cannot require one
        hintPatternId);

    LogScanReport(report);

    if (result) {
        s_gobjectsMethod = ScanMethodFor(report);
    } else {
        // Fallback: exhaustive data-section pointer scan
        Sein::Warn("SCAN:GObj", "FindGObjects: All patterns failed%s, trying data-section scan fallback...",
                   LinkerNote());
        result = FindGObjectsByDataScan(&s_gobjectsReport.cancelled);   // [P1-GENAU-ABORT]
        if (result) s_gobjectsMethod = "data_scan";
    }

    // Anchor every LATER target's multi-module fallback to whichever module GObjects
    // came from. This is the only place that knows it, and it must be set however
    // GObjects was found. [A2-HEAP-ANCHOR-TEXT] The data-scan fallback anchors too -- but to the HEAP: its
    // FUObjectArray lives in no module (AnchorState::Heap), and later foreign matches are refused with that text.
    if (result) {
        SetModuleAnchor(result);
        if (const HMODULE anchorMod = ModuleOfAddress(result)) {
            Sein::Info("SCAN:GObj", "Module anchor set to '%s' — later targets must resolve there "
                       "unless this build is modular",
                       ModuleNameOf(anchorMod).c_str());
        } else {
            Sein::Info("SCAN:GObj", "Module anchor set on the HEAP (GObjects lives in no module) — a later "
                       "target resolving into a foreign module will be refused");
        }
    }

    if (!result) {
        Sein::Error("SCAN:GObj", "FindGObjects: All patterns and fallback scan failed");
    }
    return result;
}

// Validate GNames by checking that FName[0] == "None".
//
// The AOB pattern resolves to the FNamePool object address. The Blocks[]
// chunk pointer array lives INSIDE FNamePool at a variable offset:
//
//   Standard UE5 layout (FNameEntryAllocator):
//     [+0x00] FRWLock (SRWLOCK, 8 bytes)   ← reading this as chunk0 gives bad pointer
//     [+0x08] CurrentBlock  (uint32)
//     [+0x0C] CurrentByteCursor (uint32)
//     [+0x10] Blocks[0]  ← first actual chunk pointer
//
// ─────────────────────────────────────────────────────────────────────────────
// Obfuscated FNameEntry payloads (licensee forks) — EXPERIMENTAL-GATED
//
// Some forks keep the stock 2-byte header but insert a field after it and XOR the
// characters. MindsEye (Build A Rocket Boy, UE 5.4.4):
//     [+0x00] u16 header  (stock: bIsWide:1 | LowercaseProbeHash:5 | Len:10)
//     [+0x02] u16 tag     (non-stock — selects this block's XOR key)
//     [+0x04] chars[len]  (XOR-obfuscated)
//
// The key is recovered LOCALLY from the ciphertext — no game code is called. The
// game's own routine takes a lock before its key lookup, so a fault inside it would
// unwind out of game frames with that lock still held and permanently wedge every
// later FName::ToString; recovering the key ourselves has no such failure mode.
//
// Acceptance is the SAME standard as the stock path — entry 0 must decode to exactly
// "None" — plus a chain-walk corroboration, so this cannot accept a pool the stock
// path would have rejected for being the wrong address.
static int       g_nameChunksOffset = 0;   // pool -> Blocks[] offset proved by the accept
static int       g_namePayloadGap   = 0;   // 0 = stock; >0 = obfuscated fork
static uintptr_t g_nameKeyTableCtx  = 0;   // fork's tag -> key hash map (obfuscated forks only)

// Locate the fork's tag->key table WITHOUT calling any game code.
//
// The fork's own name-decrypt routine has a distinctive, semantically anchored
// prologue (read header / point at entry+4 / len = header >> 6 / take the u16 tag at
// entry+2). From its match we follow two purely static links:
//     match+0x2F  E8 rel32          -> the table-context getter
//     getter      48 8D 05 rip+d    -> the static context object
// The context is an ordinary open-hash map we can read directly, which is exact —
// no heuristics, and no control ever transfers into game code (the game's own lookup
// takes an SRW lock before probing, so a fault inside it would unwind out of game
// frames with that lock held and wedge every later FName::ToString).
static uintptr_t ResolveNameKeyTable() {
    auto hits = Macht::AOBScanAll(Sig::AOB_NAMEDECRYPT_ME1);
    if (hits.size() != 1) {
        Sein::Warn("SCAN:GNam", "ObfuscatedNames: decrypt-routine pattern matched %zu time(s), need exactly 1",
                   hits.size());
        return 0;
    }
    uintptr_t fn = hits[0];

    // The second call in the match is the key-table ctx getter (rel32 at +1).
    constexpr int kCall = Sig::AOB_NAMEDECRYPT_ME1_CTX_CALL_OFF;
    int32_t rel = 0;
    if (!Macht::ReadSafe(fn + kCall + 1, rel)) return 0;
    uintptr_t getter = fn + kCall + 5 + static_cast<intptr_t>(rel);

    // First `lea rax, [rip+disp32]` inside the getter is the context object.
    unsigned char code[0x60] = {};
    if (!Macht::ReadBytesSafe(getter, code, sizeof(code))) return 0;
    for (size_t i = 0; i + 7 <= sizeof(code); ++i) {
        if (code[i] == 0x48 && code[i + 1] == 0x8D && code[i + 2] == 0x05) {
            int32_t d = 0;
            memcpy(&d, code + i + 3, 4);
            uintptr_t ctx = getter + i + 7 + static_cast<intptr_t>(d);
            Sein::Info("SCAN:GNam", "ObfuscatedNames: decrypt fn=0x%llX getter=0x%llX keyTable=0x%llX",
                       static_cast<unsigned long long>(fn),
                       static_cast<unsigned long long>(getter),
                       static_cast<unsigned long long>(ctx));
            return ctx;
        }
    }
    Sein::Warn("SCAN:GNam", "ObfuscatedNames: no rip-relative LEA in the ctx getter at 0x%llX",
               static_cast<unsigned long long>(getter));
    return 0;
}

static bool ObfChainOk(uintptr_t blockBase, uint8_t key, int gap, int minEntries) {
    int  entries = 0;
    int  pos     = 0;
    char buf[256];
    while (entries < 16) {
        uint16_t header = 0;
        if (!Macht::ReadSafe(blockBase + pos, header)) break;
        if (header & 1) break;                      // wide entry — stop, do not judge
        int len = header >> 6;
        if (len == 0 || len > 255) return false;
        int strStart = pos + 2 + gap;
        if (!Macht::ReadBytesSafe(blockBase + strStart, buf, len)) break;
        for (int i = 0; i < len; ++i) {
            uint8_t c = static_cast<uint8_t>(buf[i]) ^ key;
            bool ident = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                         (c >= '0' && c <= '9') || c == '_';
            if (!ident) return false;
        }
        ++entries;
        pos = strStart + len;
        if (pos & 1) ++pos;                         // 2-byte entry alignment
    }
    return entries >= minEntries;
}

static bool TryObfuscatedPool(uintptr_t addr, int off, uintptr_t chunk0) {
    if (!Flamme::IsExperimentalEnabled()) return false;

    constexpr int GAP = 2;   // the only forked geometry seen so far
    uint16_t header = 0;
    if (!Macht::ReadSafe(chunk0, header)) return false;
    if (header & 1) return false;                   // entry 0 ("None") is never wide
    if ((header >> 6) != 4) return false;           // len must be 4

    uint8_t enc[4] = {};
    if (!Macht::ReadBytesSafe(chunk0 + 2 + GAP, enc, 4)) return false;

    static const uint8_t kNone[4] = { 'N', 'o', 'n', 'e' };
    // A single-byte XOR that maps these 4 bytes onto "None" exists only if the three
    // inter-byte deltas already match, so this costs one compare, not 256.
    if ((enc[0] ^ enc[1]) != (kNone[0] ^ kNone[1])) return false;
    if ((enc[1] ^ enc[2]) != (kNone[1] ^ kNone[2])) return false;
    if ((enc[2] ^ enc[3]) != (kNone[2] ^ kNone[3])) return false;
    uint8_t key = static_cast<uint8_t>(enc[0] ^ kNone[0]);

    // Corroborate: the rest of block 0 must chain-decode as identifiers under the
    // same key. Random memory that happens to satisfy "None" dies here.
    if (!ObfChainOk(chunk0, key, GAP, 6)) return false;

    // The key table is what makes the OTHER blocks decodable — each carries its own
    // key, and a block whose tag is absent from the table is stored in plain text
    // (the fork's lookup returns NULL and it XORs with 0). Resolve it only now, once
    // the pool has already proved itself, so an ordinary title never runs this scan.
    // Refuse the pool without it: decoding block 0 alone is not name resolution.
    static uintptr_t s_ctxCache = 0;
    static bool      s_ctxTried = false;
    if (!s_ctxTried) { s_ctxTried = true; s_ctxCache = ResolveNameKeyTable(); }
    if (!s_ctxCache) {
        Sein::Warn("SCAN:GNam", "ValidateGNames: obfuscated pool at 0x%llX rejected — key table not resolved",
                   static_cast<unsigned long long>(addr));
        return false;
    }

    g_fnameEntryHeaderOffset = 0;
    g_nameChunksOffset       = off;
    g_namePayloadGap         = GAP;
    g_nameKeyTableCtx        = s_ctxCache;
    Sein::Info("SCAN:GNam",
             "ValidateGNames: Valid at 0x%llX (chunks@+0x%02X, OBFUSCATED payload gap=%d, block0 key=0x%02X, 'None')",
             static_cast<unsigned long long>(addr), off, GAP, key);
    return true;
}

// We try multiple offsets so the validator works across engine variants.
static bool ValidateGNames(uintptr_t addr) {
    if (!addr) return false;

    // Offsets to try for the start of the Blocks[] array within FNamePool.
    // 0x10 is the standard UE5 offset; 0x00 covers builds where the AOB
    // resolves directly to the chunk array rather than the pool object.
    for (int off : Serie::kBlockTableOffsets) {
        uintptr_t chunk0 = 0;
        if (!Macht::ReadSafe(addr + off, chunk0) || chunk0 == 0) continue;

        // Dump the head of the block itself. The per-offset probes below only see the
        // first entry; several consecutive entries are what actually distinguishes a
        // stock pool from a forked entry stride, and — where the payload is obfuscated —
        // whether the transform is a constant, positional, or streaming one.
        if (g_gnamesDumpCount < kMaxGNamesDumps) {
            ++g_gnamesDumpCount;
            unsigned char blk[96] = {};
            if (Macht::ReadBytesSafe(chunk0, blk, sizeof(blk))) {
                char hex[sizeof(blk) * 3 + 1] = {};
                char prn[sizeof(blk) + 1] = {};
                for (size_t b = 0; b < sizeof(blk); ++b) {
                    snprintf(hex + b * 3, 4, "%02X ", blk[b]);
                    prn[b] = (blk[b] >= 0x20 && blk[b] <= 0x7E) ? static_cast<char>(blk[b]) : '.';
                }
                Sein::Debug("SCAN:GNam", "ValidateGNames: block@0x%llX (base=0x%llX blocks+0x%02X): %s | %s",
                          static_cast<unsigned long long>(chunk0),
                          static_cast<unsigned long long>(addr), off, hex, prn);
            }
        }

        // Try two header layouts:
        //   (A) Standard: 2-byte header at chunk0+0, string at chunk0+2
        //   (B) Hash-prefixed (UE4.26): 4-byte hash at chunk0+0, 2-byte header at chunk0+4, string at chunk0+6
        // For each layout, try both Format A (len = header >> 6) and Format B (len = (header >> 1) & 0x7FF)

        auto tryHeaderAt = [&](int hdrOff) -> bool {
            uint16_t header = 0;
            if (!Macht::ReadSafe(chunk0 + hdrOff, header)) return false;

            char name[5] = {};
            int lenA = header >> 6;
            if (lenA == 4 && Macht::ReadBytesSafe(chunk0 + hdrOff + 2, name, 4) && strcmp(name, "None") == 0) {
                g_fnameEntryHeaderOffset = hdrOff;
                Sein::Info("SCAN:GNam", "ValidateGNames: Valid at 0x%llX (chunks@+0x%02X, hdrOff=%d, FmtA, 'None')",
                         static_cast<unsigned long long>(addr), off, hdrOff);
                return true;
            }
            memset(name, 0, sizeof(name));
            int lenB = (header >> 1) & 0x7FF;
            if (lenB == 4 && Macht::ReadBytesSafe(chunk0 + hdrOff + 2, name, 4) && strcmp(name, "None") == 0) {
                g_fnameEntryHeaderOffset = hdrOff;
                Sein::Info("SCAN:GNam", "ValidateGNames: Valid at 0x%llX (chunks@+0x%02X, hdrOff=%d, FmtB, 'None')",
                         static_cast<unsigned long long>(addr), off, hdrOff);
                return true;
            }

            // Log the RAW bytes at the header position, not `name`: `name` is only ever
            // filled when a length check already matched, and is memset back to 0 above,
            // so an empty name here is a logging artifact — not evidence about the game.
            // The candidate POOL BASE is logged too; without it a chunk0 value cannot be
            // attributed to the candidate that produced it.
            if (g_validationDbgCount++ < kMaxValidationDbgLogs) {
                unsigned char raw[8] = {};
                char hex[32] = {}, prn[9] = {};
                bool okRaw = Macht::ReadBytesSafe(chunk0 + hdrOff, raw, sizeof(raw));
                for (int b = 0; b < 8; ++b) {
                    snprintf(hex + b * 3, 4, "%02X ", raw[b]);
                    prn[b] = (raw[b] >= 0x20 && raw[b] <= 0x7E) ? static_cast<char>(raw[b]) : '.';
                }
                Sein::Debug("SCAN:GNam", "ValidateGNames: base=0x%llX blocks+0x%02X hdrOff=%d chunk0=0x%llX "
                                         "header=0x%04X lenA=%d lenB=%d raw=[%s] '%s'%s",
                          static_cast<unsigned long long>(addr), off, hdrOff,
                          static_cast<unsigned long long>(chunk0), header, lenA, lenB,
                          hex, prn, okRaw ? "" : " (READ FAILED)");
            }
            return false;
        };

        // Standard layout: header at +0
        if (tryHeaderAt(0)) return true;
        // Hash-prefixed layout: 4-byte ComparisonId then 2-byte header at +4
        if (tryHeaderAt(4)) return true;
        // Obfuscated licensee fork — LAST, and only after both stock layouts have
        // been rejected for this candidate, so every stock title reaches its accept
        // through exactly the same code as before.
        if (TryObfuscatedPool(addr, off, chunk0)) return true;
    }

    // Dump the first 128 bytes so we can diagnose the layout manually.
    // Own budget: a single candidate burns up to 14 per-offset lines above (7 block
    // offsets x 2 header offsets), which would exhaust a shared throttle before the
    // most diagnostic line in the whole GNames path could ever print.
    if (g_gnamesDumpCount++ < kMaxGNamesDumps) {
        char hexbuf[256];
        int pos = 0;
        for (int i = 0; i < 128 && pos < 200; i += 8) {
            uintptr_t v = 0;
            if (Macht::ReadSafe(addr + i, v))
                pos += snprintf(hexbuf + pos, sizeof(hexbuf) - pos,
                                " +%02X:%016llX", i, (unsigned long long)v);
            else
                pos += snprintf(hexbuf + pos, sizeof(hexbuf) - pos, " +%02X:[??]", i);
        }
        Sein::Debug("SCAN:GNam", "ValidateGNames: dump@0x%llX:%s",
                  (unsigned long long)addr, hexbuf);
    }
    if (g_validationDbgCount <= kMaxValidationDbgLogs)
        Sein::Warn("SCAN:GNam", "ValidateGNames: Validation failed at 0x%llX", static_cast<unsigned long long>(addr));
    return false;
}

// ─────────────────────────────────────────────────────────────────────────────
// FindGNamesByPointerScan — fallback when all AOB patterns fail
//
// Strategy:
//   The FNamePool object lives in the game's .data / .bss section and contains
//   an internal Blocks[] array (at a variable offset, typically +0x10).
//   Blocks[0] is a pointer to a heap-allocated chunk whose very first bytes
//   are the "None" FNameEntry (the #0 name in FNamePool).
//
//   By scanning the game module's writable, non-exec sections for any 8-byte-
//   aligned pointer that dereferences to a "None" FNameEntry, we can locate
//   Blocks[0] and work backwards to the FNamePool base address.
// ─────────────────────────────────────────────────────────────────────────────

// Corroborate a FNamePool chunk by checking for common UE type name strings.
// Real FNamePool Blocks[0] always contains fundamental type names ("ByteProperty",
// "IntProperty", "Object", "Class", etc.) within the first 2048 bytes.
// Random heap data containing "None" won't also have these UE-specific strings.
static bool CorroborateFNameChunk(uintptr_t chunkAddr) {
    // Read first 2048 bytes of the chunk
    constexpr int kScanSize = 2048;
    uint8_t buf[kScanSize];
    if (!Macht::ReadBytesSafe(chunkAddr, buf, kScanSize)) return false;

    // Look for at least 2 of these UE type names within the chunk
    const char* markers[] = { "Property", "Object", "Struct", "Class", "Package", "Function" };
    int found = 0;
    for (const char* marker : markers) {
        size_t mlen = strlen(marker);
        for (int i = 0; i + (int)mlen <= kScanSize; ++i) {
            if (memcmp(buf + i, marker, mlen) == 0) {
                ++found;
                break;  // Only count each marker once
            }
        }
        if (found >= 2) return true;  // Early exit
    }
    return false;
}

// ─────────────────────────────────────────────────────────────────────────────
// UE4 TNameEntryArray validation
//
// UE4 <4.23 uses TNameEntryArray instead of FNamePool:
//   TNameEntryArray = array of chunk pointers
//   Each chunk = array of FNameEntry* pointers (up to 0x4000 entries per chunk)
//   FNameEntry has a null-terminated string at a fixed offset (+0x10 for UE4.14-4.22, +0x06 for older)
//
// Double-dereference: arrayBase[0] → chunkPtr → entry0Ptr → FNameEntry with "None"
// ─────────────────────────────────────────────────────────────────────────────
static bool ValidateGNamesUE4(uintptr_t addr, int& outStringOffset) {
    if (!addr) return false;

    // Read first chunk pointer: TNameEntryArray[0]
    uintptr_t chunk0Ptr = 0;
    if (!Macht::ReadSafe(addr, chunk0Ptr) || !chunk0Ptr) return false;
    if (!Grimoire::IsUserspacePointer(chunk0Ptr)) return false;

    // chunk0Ptr points to an array of FNameEntry* pointers
    // Read chunk0[0] = first FNameEntry*
    uintptr_t entry0 = 0;
    if (!Macht::ReadSafe(chunk0Ptr, entry0) || !entry0) return false;
    if (!Grimoire::IsUserspacePointer(entry0)) return false;

    // Try reading "None" at common UE4 FNameEntry string offsets
    int offsets[] = { 0x10, 0x06, 0x0C, 0x08 };
    for (int strOff : offsets) {
        char name[5] = {};
        if (!Macht::ReadBytesSafe(entry0 + strOff, name, 4)) continue;
        if (strcmp(name, "None") != 0) continue;

        // Corroborate: entry at index 1 should also be a valid pointer with ASCII string
        uintptr_t entry1 = 0;
        if (!Macht::ReadSafe(chunk0Ptr + 8, entry1) || entry1 < 0x10000) continue;

        char name1[8] = {};
        if (!Macht::ReadBytesSafe(entry1 + strOff, name1, 7)) continue;

        bool valid = true;
        for (int i = 0; i < 7 && name1[i]; ++i) {
            auto c = static_cast<unsigned char>(name1[i]);
            if (c < 0x20 || c >= 0x7F) { valid = false; break; }
        }
        if (!valid) continue;

        // Extra corroboration: entry at index 2 should also be valid
        uintptr_t entry2 = 0;
        if (Macht::ReadSafe(chunk0Ptr + 16, entry2) && entry2 > 0x10000) {
            char name2[8] = {};
            if (Macht::ReadBytesSafe(entry2 + strOff, name2, 7)) {
                bool valid2 = true;
                for (int i = 0; i < 7 && name2[i]; ++i) {
                    auto c = static_cast<unsigned char>(name2[i]);
                    if (c < 0x20 || c >= 0x7F) { valid2 = false; break; }
                }
                if (!valid2) continue;
            }
        }

        outStringOffset = strOff;
        Sein::Info("SCAN:GNam", "ValidateGNamesUE4: Valid TNameEntryArray at 0x%llX "
                 "(strOff=0x%X, entry[0]='None', entry[1]='%.7s')",
                 (unsigned long long)addr, strOff, name1);
        return true;
    }

    return false;
}

// Return true if the memory at `addr` starts with a "None" FNameEntry.
// The FNameEntry header is 2 bytes (all known UE5 versions), followed by the
// name string.  Instead of checking specific header values (which vary across
// UE versions), we just look for ASCII "None" at offset +2.
// Also checks offset +4 in case a future build uses a 4-byte header.
static bool LooksLikeNoneEntry(uintptr_t addr) {
    // Read enough bytes to check all known header layouts:
    //   +2: standard 2-byte header
    //   +4: potential 4-byte header variant
    //   +6: UE4.26 hash-prefixed (4-byte hash + 2-byte header)
    uint8_t buf[10] = {};
    if (!Macht::ReadBytesSafe(addr, buf, 10)) return false;

    // Standard 2-byte header: "None" at offset +2
    if (buf[2] == 'N' && buf[3] == 'o' && buf[4] == 'n' && buf[5] == 'e')
        return true;

    // Potential 4-byte header variant: "None" at offset +4
    if (buf[4] == 'N' && buf[5] == 'o' && buf[6] == 'n' && buf[7] == 'e')
        return true;

    // UE4.26 hash-prefixed: 4-byte ComparisonId + 2-byte header, "None" at offset +6
    if (buf[6] == 'N' && buf[7] == 'o' && buf[8] == 'n' && buf[9] == 'e')
        return true;

    return false;
}

static uintptr_t FindGNamesByPointerScan() {
    Sein::Info("SCAN:GNam", "FindGNamesByPointerScan: Scanning .data for pointer-to-'None' FNameEntry...");

    uintptr_t base = Macht::GetModuleBase(nullptr);
    if (!base) return 0;

    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;

    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(
        base + static_cast<DWORD>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;

    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    size_t modSize = Macht::GetModuleSize(nullptr);

    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        // Target: writable, non-executable sections (.data / .bss).
        // FNamePool is a static global — its Blocks[] array lives here.
        constexpr DWORD kWrite = IMAGE_SCN_MEM_WRITE;
        constexpr DWORD kExec  = IMAGE_SCN_MEM_EXECUTE;
        if (!(section->Characteristics & kWrite)) continue;
        if (  section->Characteristics & kExec ) continue;
        if (!section->Misc.VirtualSize || !section->VirtualAddress) continue;

        uintptr_t secBase = base + section->VirtualAddress;
        size_t    secSize = section->Misc.VirtualSize;

        char secName[9] = {};
        memcpy(secName, section->Name, 8);
        Sein::Debug("SCAN:GNam", "FindGNamesByPointerScan: Scanning section [%s] at 0x%llX (%zu bytes)",
                  secName, (unsigned long long)secBase, secSize);

        // Walk every 8-byte-aligned slot and treat it as a potential pointer.
        int diagCount = 0;  // Limit diagnostic dumps to first few candidates
        for (size_t off = 0; off + 8 <= secSize; off += 8) {
            uintptr_t ptr = 0;
            // Cooperative cancel. UE5_Shutdown runs on the CE Lua caller's thread and
            // joins the accept thread, so an unbounded sweep here freezes CE's UI for its
            // whole duration. Aura's idiom: poll cheaply every 4096 slots.
            if ((off & 0xFFF) == 0 && Tot::Requested()) {
                // [A2-GNAMES-PTRSCAN-ABORT] The bail leaves a log line and a flag, or UE5_Init could latch with
                // GNames missing. Recorded AT THE BAIL, in [P1-GENAU-ABORT]'s shape.
                s_gnamesReport.cancelled = true;
                Sein::Warn("SCAN:GNam", "FindGNamesByPointerScan: aborted (client gone / shutdown)");
                return 0;
            }
            if (!Macht::ReadSafe(secBase + off, ptr)) continue;

            // Plausible user-space 64-bit address (exclude null, low, kernel)
            if (!Grimoire::IsUserspacePointer(ptr)) continue;

            // Skip if ptr lives inside the game module itself (not a heap chunk)
            if (ptr >= base && ptr < base + modSize) continue;

            // Check if ptr dereferences to a "None" FNameEntry
            if (!LooksLikeNoneEntry(ptr)) {
                // Near-miss diagnostic: check if "None" appears anywhere in first 16 bytes
                // This catches unknown header formats we didn't account for
                if (diagCount < 10) {
                    uint8_t peek[16] = {};
                    if (Macht::ReadBytesSafe(ptr, peek, 16)) {
                        for (int p = 0; p + 4 <= 16; ++p) {
                            if (peek[p] == 'N' && peek[p+1] == 'o' && peek[p+2] == 'n' && peek[p+3] == 'e') {
                                Sein::Warn("SCAN:GNam", "FindGNamesByPointerScan: NEAR-MISS 'None' at ptr=0x%llX offset=%d "
                                         "header=%02X%02X%02X%02X bytes=%02X %02X %02X %02X %02X %02X %02X %02X "
                                         "%02X %02X %02X %02X %02X %02X %02X %02X (.data+0x%zX)",
                                         (unsigned long long)ptr, p,
                                         peek[0], peek[1], peek[2], peek[3],
                                         peek[0], peek[1], peek[2], peek[3], peek[4], peek[5], peek[6], peek[7],
                                         peek[8], peek[9], peek[10], peek[11], peek[12], peek[13], peek[14], peek[15],
                                         off);
                                ++diagCount;
                                break;
                            }
                        }
                    }
                }
                continue;
            }

            // Found: ptr = chunk0 = FNamePool.Blocks[0]
            // pAddr  = secBase + off  = &FNamePool.Blocks[0] (in .data)
            // FNamePool base = pAddr − (offset of Blocks[0] within FNamePool)
            uintptr_t pAddr = secBase + off;

            Sein::Info("SCAN:GNam", "FindGNamesByPointerScan: chunk0=0x%llX @ 0x%llX — corroborating...",
                     (unsigned long long)ptr, (unsigned long long)pAddr);

            // Corroborate: real FNamePool chunks contain UE type names
            if (!CorroborateFNameChunk(ptr)) {
                Sein::Debug("SCAN:GNam", "FindGNamesByPointerScan: Corroboration failed — skipping");
                continue;
            }

            // Dump what the candidate actually points to for diagnostics
            if (diagCount < 5) {
                char hexbuf[64] = {};
                uint8_t peek[16] = {};
                if (Macht::ReadBytesSafe(ptr, peek, 16)) {
                    snprintf(hexbuf, sizeof(hexbuf),
                             "%02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X",
                             peek[0], peek[1], peek[2], peek[3], peek[4], peek[5], peek[6], peek[7],
                             peek[8], peek[9], peek[10], peek[11], peek[12], peek[13], peek[14], peek[15]);
                }
                Sein::Debug("SCAN:GNam", "FindGNamesByPointerScan: candidate chunk0 bytes: %s", hexbuf);
                ++diagCount;
            }

            // Try common offsets of Blocks[0] within FNamePool:
            //   0x10 = standard UE5 (FRWLock[8] + CurrentBlock[4] + Cursor[4])
            //   0x00, 0x08, 0x18, 0x20, 0x28 = observed variants
            for (int blkOff : { 0x10, 0x00, 0x08, 0x18, 0x20, 0x28 }) {
                if ((size_t)blkOff > pAddr) continue; // underflow guard
                uintptr_t pool = pAddr - static_cast<uintptr_t>(blkOff);
                if (ValidateGNames(pool) || ValidateGNamesStructural(pool)) {
                    Sein::Info("SCAN:GNam", "FindGNamesByPointerScan: Valid pool at 0x%llX (Blocks[0]@+0x%02X)",
                             (unsigned long long)pool, blkOff);
                    return pool;
                }
            }
        }
    }

    Sein::Warn("SCAN:GNam", "FindGNamesByPointerScan: No valid FNamePool found in .data");
    return 0;
}

// Unified GNames validation: tries FNamePool validators first, then UE4 TNameEntryArray.
// Sets g_isUE4NameArray and g_ue4NameStringOffset if UE4 mode is detected.
static bool ValidateGNamesAny(uintptr_t addr) {
    if (ValidateGNames(addr)) return true;
    if (ValidateGNamesStructural(addr)) return true;
    int strOff = 0;
    if (ValidateGNamesUE4(addr, strOff)) {
        g_isUE4NameArray = true;
        g_ue4NameStringOffset = strOff;
        return true;
    }
    return false;
}

// ─────────────────────────────────────────────────────────────────────────────
// FindGNamesByStringRef — fallback: search .rdata for a known UE string
// literal, find XREF in .text (LEA pointing to it), then scan nearby code
// for LEA reg,[rip+disp] instructions that load FNamePool address.
//
// Strategy: The FName constructor is called with string literals like
// "ForwardShadingQuality_" or "bInitializedSerializeFromMismatchedTag".
// The call site typically has:
//   LEA rcx, [rip+FNamePool]    ; load FNamePool address
//   LEA rdx, [rip+StringLit]    ; load the string literal
//   CALL FName::Init / FName::FName
//
// We find the string literal XREF, then scan ±0x60 bytes around it for
// another LEA that resolves to a valid FNamePool in the .data section.
//
// Source: Dumper-7 UnrealTypes.cpp:69-204 (adapted approach)
// ─────────────────────────────────────────────────────────────────────────────
static uintptr_t FindGNamesByStringRef() {
    Sein::Info("SCAN:GNam", "FindGNamesByStringRef: Searching for string-ref to FNamePool...");

    uintptr_t base = Macht::GetModuleBase(nullptr);
    if (!base) return 0;
    size_t modSize = Macht::GetModuleSize(nullptr);
    if (!modSize) return 0;

    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(
        base + static_cast<DWORD>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;

    // Locate .text (code), .rdata (read-only), and .data (writable) sections
    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    uintptr_t codeStart = 0, codeEnd = 0;
    uintptr_t rdataStart = 0, rdataEnd = 0;
    uintptr_t dataStart = 0, dataEnd = 0;

    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (!section->Misc.VirtualSize || !section->VirtualAddress) continue;
        uintptr_t secBase = base + section->VirtualAddress;
        uintptr_t secEnd  = secBase + section->Misc.VirtualSize;

        if (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) {
            if (!codeStart || secBase < codeStart) codeStart = secBase;
            if (secEnd > codeEnd) codeEnd = secEnd;
        } else if (!(section->Characteristics & IMAGE_SCN_MEM_WRITE) &&
                   !(section->Characteristics & IMAGE_SCN_MEM_EXECUTE)) {
            // Read-only, non-executable = .rdata
            if (!rdataStart || secBase < rdataStart) rdataStart = secBase;
            if (secEnd > rdataEnd) rdataEnd = secEnd;
        } else if ((section->Characteristics & IMAGE_SCN_MEM_WRITE) &&
                   !(section->Characteristics & IMAGE_SCN_MEM_EXECUTE)) {
            // Writable, non-exec = .data (where FNamePool lives)
            if (!dataStart) { dataStart = secBase; dataEnd = secEnd; }
        }
    }

    if (!codeStart || !rdataStart || !dataStart) {
        Sein::Debug("SCAN:GNam", "FindGNamesByStringRef: Could not identify required sections");
        return 0;
    }

    Sein::Debug("SCAN:GNam", "FindGNamesByStringRef: code=[0x%llX-0x%llX], rdata=[0x%llX-0x%llX], data=[0x%llX-0x%llX]",
              (unsigned long long)codeStart, (unsigned long long)codeEnd,
              (unsigned long long)rdataStart, (unsigned long long)rdataEnd,
              (unsigned long long)dataStart, (unsigned long long)dataEnd);

    // Known UE string literals used near FName construction sites.
    // We search for each in .rdata, then find XREFs from .text.
    const char* markerStrings[] = {
        "ForwardShadingQuality_",
        "bInitializedSerializeFromMismatchedTag",
        "NameProperty",
    };

    for (const char* marker : markerStrings) {
        size_t markerLen = strlen(marker);

        // Search .rdata for the ASCII string.
        // The heaviest byte-walk in this file: it calls the OUT-OF-LINE SEH-guarded
        // ReadBytesSafe once per offset, not the inline ReadSafe the sibling walks use,
        // and its break fires only when a marker is FOUND — an absent marker walks the
        // whole section. Bailing here is benign: FindGNames falls through to the next
        // strategy and nothing memoizes a not-found result.
        for (uintptr_t scan = rdataStart; scan + markerLen < rdataEnd; ++scan) {
            if ((scan & 0xFFF) == 0 && Tot::Requested()) {
                Sein::Warn("SCAN:GNam", "FindGNamesByStringRef: aborted (client gone / shutdown)");
                s_gnamesReport.cancelled = true;   // [P1-GENAU-ABORT] recorded AT THE BAIL
                return 0;
            }
            char buf[64] = {};
            size_t readLen = (markerLen < 63) ? markerLen + 1 : 63;
            if (!Macht::ReadBytesSafe(scan, buf, readLen)) continue;
            if (memcmp(buf, marker, markerLen) != 0) continue;

            // Verify null-termination (exact match, not substring)
            if (readLen > markerLen && buf[markerLen] != '\0') { scan += markerLen; continue; }

            Sein::Debug("SCAN:GNam", "FindGNamesByStringRef: Found '%s' at 0x%llX",
                      marker, (unsigned long long)scan);

            // Scan .text for LEA reg,[rip+disp32] that resolve to 'scan'.
            // LEA opcodes: {48,4C} 8D {05,0D,15,1D,25,2D,35,3D} disp32
            int xrefCount = 0;
            for (uintptr_t cs = codeStart; cs + 7 < codeEnd && xrefCount < 8; ++cs) {
                uint8_t b0 = 0, b1 = 0, b2 = 0;
                if (!Macht::ReadSafe(cs, b0)) continue;
                if (b0 != 0x48 && b0 != 0x4C) continue;
                if (!Macht::ReadSafe(cs + 1, b1)) continue;
                if (b1 != 0x8D) continue;
                if (!Macht::ReadSafe(cs + 2, b2)) continue;
                if (!Macht::IsRipRelativeModRM(b2)) continue;  // RIP-relative

                int32_t disp = 0;
                if (!Macht::ReadSafe(cs + 3, disp)) continue;
                uintptr_t resolved = cs + 7 + static_cast<int64_t>(disp);
                if (resolved != scan) continue;

                // Found XREF at 'cs'. Scan ±0x60 bytes around it for
                // another LEA that resolves to a .data address (FNamePool candidate).
                ++xrefCount;
                Sein::Debug("SCAN:GNam", "FindGNamesByStringRef: XREF #%d at 0x%llX",
                          xrefCount, (unsigned long long)cs);

                uintptr_t searchStart = (cs > codeStart + 0x60) ? cs - 0x60 : codeStart;
                uintptr_t searchEnd   = (cs + 0x60 < codeEnd)   ? cs + 0x60 : codeEnd;

                for (uintptr_t ns = searchStart; ns + 7 < searchEnd; ++ns) {
                    if (ns == cs) continue;  // Skip the string XREF itself

                    uint8_t n0 = 0, n1 = 0, n2 = 0;
                    if (!Macht::ReadSafe(ns, n0)) continue;
                    if (n0 != 0x48 && n0 != 0x4C) continue;
                    if (!Macht::ReadSafe(ns + 1, n1)) continue;
                    if (n1 != 0x8D) continue;
                    if (!Macht::ReadSafe(ns + 2, n2)) continue;
                    if (!Macht::IsRipRelativeModRM(n2)) continue;

                    int32_t ndisp = 0;
                    if (!Macht::ReadSafe(ns + 3, ndisp)) continue;
                    uintptr_t candidate = ns + 7 + static_cast<int64_t>(ndisp);

                    // Must resolve to the data section
                    if (candidate < dataStart || candidate >= dataEnd) continue;

                    // Validate as FNamePool
                    if (ValidateGNamesAny(candidate)) {
                        Sein::Info("SCAN:GNam", "FindGNamesByStringRef: Valid FNamePool at 0x%llX "
                                 "(via '%s' XREF at 0x%llX, LEA at 0x%llX)",
                                 (unsigned long long)candidate, marker,
                                 (unsigned long long)cs, (unsigned long long)ns);
                        return candidate;
                    }
                }
            }

            // Only check first occurrence of each marker string
            break;
        }
    }

    Sein::Debug("SCAN:GNam", "FindGNamesByStringRef: No FNamePool found via string references");
    return 0;
}

uintptr_t FindGNames(const char* hintPatternId) {
    s_gnamesMethod = "not_found";
    // Reset detection state for each scan attempt
    g_isUE4NameArray = false;
    g_ue4NameStringOffset = 0x10;
    g_fnameEntryHeaderOffset = 0;
    g_nameChunksOffset = 0;
    g_namePayloadGap = 0;
    g_nameKeyTableCtx = 0;

    Sein::Info("SCAN:GNam", "FindGNames: Scanning for GNames (FNamePool / TNameEntryArray)...");

    s_gnamesReport = ScanReport{};
    ScanReport& report = s_gnamesReport;
    report.targetName = "GNames";

    uintptr_t result = ScanForTarget(
        Sig::GNAMES_PATTERNS, std::size(Sig::GNAMES_PATTERNS),
        ValidateGNamesAny, report, /*tryMultiModule=*/true,
        /*producesAnchor=*/false, hintPatternId);

    LogScanReport(report);

    if (result) {
        s_gnamesMethod = ScanMethodFor(report);
    } else {
        // Tier 2: string-reference fallback — find FNamePool via code that uses FName
        Sein::Warn("SCAN:GNam", "FindGNames: All patterns failed%s, trying string-ref fallback...", LinkerNote());
        result = FindGNamesByStringRef();
        if (result) {
            s_gnamesMethod = "string_ref";
        } else {
            // Tier 3: data-pointer scan — brute-force .data for "None" chunk pointers
            Sein::Warn("SCAN:GNam", "FindGNames: String-ref failed, trying pointer scan fallback...");
            result = FindGNamesByPointerScan();
            if (result) s_gnamesMethod = "pointer_scan";
        }
    }

    if (!result) {
        Sein::Error("SCAN:GNam", "FindGNames: All patterns and fallbacks failed");
    }
    return result;
}

// Basic GWorld validator for use with ScanForTarget.
// GWorld validation is simpler than GObjects/GNames — we just check that the
// address is readable and, if the pointer is non-null, it looks like a valid
// heap pointer.  The gworldAllowNull flag in AobSignature controls whether
// null UWorld* values are accepted (handled in TryResolveMatch).
static bool ValidateGWorldBasic(uintptr_t addr) {
    if (!addr) return false;
    uintptr_t world = 0;
    if (!Macht::ReadSafe(addr, world)) return false;
    // A null world is acceptable (write-patterns at startup) — the null
    // filtering is already handled by TryResolveMatch via gworldAllowNull.
    if (world == 0) return true;
    if (!LooksLikeDataPtr(world)) return false;     // must be an off-module heap pointer

    // Decoy guard (offset-independent). GWorld's generic short patterns can land on a
    // .data global that merely holds a data-shaped pointer (the Solarpunk UE5.7 / Avowed
    // GWorld decoy — 0xA8B0 below the real GWorld on Solarpunk). A real UWorld is a C++
    // object: [world] is a vtable pointer and [[world]] is its first virtual method — a
    // code pointer in a module image. The decoy's double-deref is not executable code, so
    // it fails here and the scan continues to the real GWorld. This checks only the vtable
    // at +0, so it is safe to run before DynOff validates any UObject field offset. A
    // rejection that leaves GWorld unfound falls through to UE5_Init instance-scan recovery.
    uintptr_t vtbl = 0;
    if (!Macht::ReadSafe(world, vtbl) || !Grimoire::IsUserspacePointer(vtbl)) return false;
    uintptr_t firstVirtual = 0;
    if (!Macht::ReadSafe(vtbl, firstVirtual) || !Macht::LooksLikeCodePointer(firstVirtual))
        return false;
    return true;
}

uintptr_t FindGWorld(const char* hintPatternId) {
    s_gworldMethod = "not_found";
    Sein::Info("SCAN:GWld", "FindGWorld: Scanning for GWorld...");

    s_gworldReport = ScanReport{};
    ScanReport& report = s_gworldReport;
    report.targetName = "GWorld";

    uintptr_t result = ScanForTarget(
        Sig::GWORLD_PATTERNS, std::size(Sig::GWORLD_PATTERNS),
        ValidateGWorldBasic, report, /*tryMultiModule=*/true,
        /*producesAnchor=*/false, hintPatternId);

    LogScanReport(report);

    if (result) {
        s_gworldMethod = ScanMethodFor(report);
    } else {
        Sein::Warn("SCAN:GWld", "FindGWorld: All patterns failed (non-critical)%s", LinkerNote());
    }
    return result;
}

// ============================================================
// FindSparseDelegateStorage — lazy resolver for FSparseDelegateStorage::SparseDelegates
//
// Called on-demand by Aura::WalkSparseDelegateBindings when the user drills
// into a MulticastSparseDelegateProperty. NOT part of FindAll boot — most
// sessions never touch a sparse delegate so the AOB scan would be wasted.
//
// Caches the result in a process-local atomic; thread-safe via double-checked
// locking. Returns 0 if AOB scan fails (caller falls back to bIsBound flag).
//
// Validator: TMap header sanity. The static is a default-constructed TMap
// whose initial state has FirstFreeIndex == -1 and AllocationFlags.MaxBits
// == 0x80 (TInlineAllocator<4> initial). After live use either may change,
// so the validator only checks pointer-shape sanity (readable + low bytes
// don't look like code/heap garbage).
// ============================================================
static bool ValidateSparseDelegates(uintptr_t addr) {
    if (!addr) return false;
    // The TMap object lives in writable .data / .bss. Read the first 0x40
    // bytes; reject if the read fails. All-zero is acceptable (storage may
    // be empty if no sparse delegate is bound yet at scan time).
    uintptr_t firstWord = 0;
    if (!Macht::ReadSafe(addr, firstWord)) return false;
    int32_t arrayMax = 0;
    if (!Macht::ReadSafe(addr + 0x0C, arrayMax)) return false;
    int32_t allocMaxBits = 0;
    if (!Macht::ReadSafe(addr + 0x2C, allocMaxBits)) return false;
    // Sanity: ArrayMax shouldn't be negative or absurdly large. MaxBits
    // is a power of 2; default 0x80, grows by doubling.
    if (arrayMax < 0 || arrayMax > Grimoire::SANITY_MAX_CONTAINER_CAPACITY) return false;
    if (allocMaxBits < 0 || allocMaxBits > Grimoire::SANITY_MAX_SPARSE_BITS) return false;

    // ── Content check ───────────────────────────────────────────────────
    // Everything above is shape-only: it accepts ANY .data TMap-looking blob, so a
    // sparse pattern's decoys can resolve to unrelated 0x60-stride TSets. When the
    // map is NON-EMPTY we can do far better,
    // because we know exactly what a live key is: SparseDelegates is
    //   TMap<UObjectBase const*, TMap<FName, TSharedPtr<FMulticastScriptDelegate>>>
    // so the first 8 bytes of an occupied element are a real UObject pointer, and
    // *that* pointer's first qword is a vtable inside a loaded module. A TMap keyed
    // by FName/int/FString cannot satisfy both.
    // [R7-X3] ANY loaded module, not the main one: a modular build (the UE 4.27 editor) keeps every UObject
    // vtable in a UE4Editor-*.dll, where a main-module test would refuse the real storage.
    //
    // Deliberately NOT applied when the map is empty: FindAll can legitimately run
    // before anything binds a sparse delegate, and rejecting there would lose the
    // address entirely. Empty stays accepted on shape alone.
    uintptr_t elemData = 0;
    int32_t   elemNum  = 0;
    if (!Macht::ReadSafe(addr + 0x00, elemData)) return false;
    if (!Macht::ReadSafe(addr + 0x08, elemNum))  return false;
    if (elemNum <= 0 || !elemData) return true;          // empty / not yet allocated
    if (elemNum > Grimoire::SANITY_MAX_CONTAINER_NUM) return false;

    constexpr int32_t kOuterStride = 0x60;               // TSetElement<TTuple<ptr, TMap>>
    constexpr int32_t kProbeSlots  = 32;                 // enough to skip freed slots
    int32_t probe = (elemNum < kProbeSlots) ? elemNum : kProbeSlots;
    for (int32_t i = 0; i < probe; ++i) {
        uintptr_t key = 0;
        if (!Macht::ReadSafe(elemData + static_cast<uintptr_t>(i) * kOuterStride, key))
            continue;
        if (!Grimoire::IsUserspacePointer(key)) continue;   // freed slot / not a pointer
        uintptr_t vt = 0;
        if (!Macht::ReadSafe(key, vt)) continue;
        if (!Grimoire::IsUserspacePointer(vt)) continue;
        // A UObject's vtable lives in a module image; a heap/garbage value does not.
        if (Macht::LooksLikeImagePointer(vt)) {
            Sein::Info("SCAN:Sparse",
                       "ValidateSparseDelegates: 0x%llX num=%d — slot %d key=0x%llX has a "
                       "module vtable, accepted", (unsigned long long)addr, elemNum, i,
                       (unsigned long long)key);
            return true;
        }
    }
    Sein::Debug("SCAN:Sparse",
                "ValidateSparseDelegates: 0x%llX rejected — %d live element(s) but none has a "
                "UObject-shaped key", (unsigned long long)addr, elemNum);
    return false;
}

static std::atomic<uintptr_t> s_sparseDelegatesCache{0};
static std::atomic<bool>      s_sparseDelegatesScanned{false};
// Serialises the SLOW path only. Unlike the other three scans, this one is reachable from
// PIPE COMMAND threads -- Aura::FindReferencesToUObject (Aura.cpp) and
// WalkSparseDelegateBindings (Aura.cpp) -- so two clients can enter it at once before
// the latch is set. Both would then run `s_sparseReport = ScanReport{}` and write the same
// file-static ScanReport, which owns a std::vector: a plain data race, i.e. UB, not merely a
// confused verdict. The `cancelled` flag is consumed locally by the no-latch branch below.
// ⛔ NOT std::call_once: the branch below deliberately does NOT latch a cancelled scan so
// the next call retries, and call_once would burn the one-shot on that cancelled attempt.
static std::mutex             s_sparseScanMutex;

uintptr_t FindSparseDelegateStorage() {
    // Fast path: already resolved (or already failed).
    if (s_sparseDelegatesScanned.load(std::memory_order_acquire))
        return s_sparseDelegatesCache.load(std::memory_order_relaxed);

    std::lock_guard<std::mutex> scanLock(s_sparseScanMutex);
    // Re-check under the lock: a racing caller may have finished and latched while we waited,
    // and re-running a 2.34 s multi-module scan to reach the same answer helps nobody.
    if (s_sparseDelegatesScanned.load(std::memory_order_acquire))
        return s_sparseDelegatesCache.load(std::memory_order_relaxed);

    Sein::Info("SCAN:Sparse", "FindSparseDelegateStorage: Scanning for FSparseDelegateStorage::SparseDelegates...");

    s_sparseReport = ScanReport{};
    s_sparseReport.targetName = "SparseDelegates";
    s_sparseDelegatesMethod = "not_found";

    uintptr_t result = ScanForTarget(
        Sig::SPARSE_PATTERNS, std::size(Sig::SPARSE_PATTERNS),
        ValidateSparseDelegates, s_sparseReport, /*tryMultiModule=*/true,
        /*producesAnchor=*/false, /*hintPatternId=*/nullptr);

    LogScanReport(s_sparseReport);

    if (result) {
        s_sparseDelegatesMethod = ScanMethodFor(s_sparseReport);
        Sein::Info("SCAN:Sparse", "FindSparseDelegateStorage: Found at 0x%llX",
                   static_cast<unsigned long long>(result));
    } else {
        Sein::Warn("SCAN:Sparse", "FindSparseDelegateStorage: All patterns failed (non-critical, sparse drill-down disabled)");
    }

    // The latch means "we looked, and this build has none" — which a CANCELLED run has
    // not established. Nothing in dll/src ever resets s_sparseDelegatesScanned (declaration,
    // the fast-path read, and this store are its only three references), so latching a
    // cancelled scan would permanently disable MulticastSparseDelegateProperty drill-down for
    // the whole game process, surviving even a CE Disable/Enable. Return the (zero) result
    // without latching so the next run re-scans.
    if (s_sparseReport.cancelled) {
        Sein::Warn("SCAN:Sparse", "FindSparseDelegateStorage: CANCELLED — not latching, "
                                  "the next scan will retry");
        return result;
    }

    s_sparseDelegatesCache.store(result, std::memory_order_relaxed);
    s_sparseDelegatesScanned.store(true, std::memory_order_release);
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// Publisher thumbprint table — read from PE VERSIONINFO StringFileInfo
//
// SquareEnix is the only publisher we recognise here (FF7 Remake/Rebirth and
// DQ I&II HD-2D are all UE4 forks that lie about their version: they ship
// stripped UE++Release strings AND embed unrelated 5.x.y SDK strings that
// fool Tier 3 of the memory scan into reporting UE 5.0+).
//
// Adding more publishers casually is risky — wrong bias overrides correct
// detection. Add only when there is a documented misdetection on multiple
// titles from the same publisher.
// ─────────────────────────────────────────────────────────────────────────────
struct PublisherEntry {
    const char* needle;        // case-insensitive substring (LegalCopyright or CompanyName)
    const char* thumbprint;    // canonical key exposed to UI / HintCache
    uint32_t    biasFallback;  // UE version to use when memory scan fails
};

// NOTE: changing a biasFallback VALUE here affects the version a cached game resolves to →
// bump Genau::kVersionDetectLogicRev so already-cached games re-detect under the new bias.
// (Adding/removing a publisher does NOT need a bump for the low-confidence BADGE — FindAll's
// reuse branch re-applies publisher low-confidence LIVE from the per-launch DetectPublisherFromPE.)
static const PublisherEntry kPublishers[] = {
    // FF7 Remake (4.18), FF7 Rebirth (4.26 fork), DQ I&II HD-2D (4.27).
    // 427 is the most-common case — Rebirth/Remake structural detection
    // (bUE4NameArray / fnameEntryHeaderOffset) overrides downward to 422/426
    // automatically post-FNamePool init.
    { "SQUARE ENIX", "SQUARE_ENIX", 427 },
};

// Read a StringFileInfo string (LegalCopyright / CompanyName / etc.) from a
// VERSIONINFO buffer. Walks every (lang, codepage) pair declared in
// VarFileInfo\Translation and returns the first non-empty value.
static std::string ReadVersionInfoString(uint8_t* buf, const wchar_t* keyName) {
    struct LangCodepage { WORD wLanguage; WORD wCodePage; };
    LangCodepage* langs = nullptr;
    UINT langsLen = 0;
    if (!VerQueryValueW(buf, L"\\VarFileInfo\\Translation",
                        reinterpret_cast<LPVOID*>(&langs), &langsLen) || !langs)
        return {};

    int langCount = static_cast<int>(langsLen / sizeof(LangCodepage));
    for (int i = 0; i < langCount; ++i) {
        wchar_t subBlock[256];
        swprintf_s(subBlock, L"\\StringFileInfo\\%04x%04x\\%ls",
                   langs[i].wLanguage, langs[i].wCodePage, keyName);
        wchar_t* str = nullptr;
        UINT strLen = 0;
        if (VerQueryValueW(buf, subBlock,
                           reinterpret_cast<LPVOID*>(&str), &strLen) && str && strLen > 0) {
            int sz = WideCharToMultiByte(CP_UTF8, 0, str, -1,
                                         nullptr, 0, nullptr, nullptr);
            if (sz <= 1) continue;
            std::string out(static_cast<size_t>(sz - 1), '\0');
            WideCharToMultiByte(CP_UTF8, 0, str, -1,
                                out.data(), sz, nullptr, nullptr);
            return out;
        }
    }
    return {};
}

static std::string AsciiUpper(std::string s) {
    for (char& c : s) {
        unsigned char u = static_cast<unsigned char>(c);
        if (u >= 'a' && u <= 'z') c = static_cast<char>(u - ('a' - 'A'));
    }
    return s;
}

// Match a publisher from PE VERSIONINFO LegalCopyright / CompanyName.
// Returns the matched PublisherEntry pointer (with string-literal-lifetime
// thumbprint), or nullptr if no entry matched.
static const PublisherEntry* DetectPublisherFromPE() {
    wchar_t exePath[MAX_PATH] = {};
    if (!GetModuleFileNameW(nullptr, exePath, MAX_PATH)) return nullptr;

    DWORD handle = 0;
    DWORD infoSize = GetFileVersionInfoSizeW(exePath, &handle);
    if (!infoSize) return nullptr;

    std::vector<uint8_t> buf(infoSize);
    if (!GetFileVersionInfoW(exePath, handle, infoSize, buf.data())) return nullptr;

    std::string copyright = ReadVersionInfoString(buf.data(), L"LegalCopyright");
    std::string company   = ReadVersionInfoString(buf.data(), L"CompanyName");

    std::string upC = AsciiUpper(copyright);
    std::string upN = AsciiUpper(company);

    for (const auto& p : kPublishers) {
        if ((!upC.empty() && upC.find(p.needle) != std::string::npos) ||
            (!upN.empty() && upN.find(p.needle) != std::string::npos)) {
            Sein::Info("SCAN:Ver",
                       "DetectPublisher: matched '%s' (Copyright='%s', Company='%s')",
                       p.thumbprint,
                       copyright.empty() ? "-" : copyright.c_str(),
                       company.empty()   ? "-" : company.c_str());
            return &p;
        }
    }

    if (!copyright.empty() || !company.empty()) {
        Sein::Info("SCAN:Ver",
                   "DetectPublisher: no thumbprint match (Copyright='%s', Company='%s')",
                   copyright.empty() ? "-" : copyright.c_str(),
                   company.empty()   ? "-" : company.c_str());
    }
    return nullptr;
}

// Fast O(1) version detection via PE VERSIONINFO resource.
// UE games embed the engine version in their VS_FIXEDFILEINFO.dwProductVersion:
//   HIWORD(dwProductVersionMS) = major (5 for UE5)
//   LOWORD(dwProductVersionMS) = minor (0-4 for UE 5.0-5.4)
// Log a resource-derived version in the EXACT wording each branch has always used. Both strings
// are consumed outside this file — tools/verify/sweep_title.py greps "PE VERSIONINFO", and a
// committed evidence README quotes the UE5 line verbatim — so the two formats are preserved
// rather than unified.
static void LogResourceVersion(const char* label, uint32_t major, uint32_t minor, uint32_t code) {
    if (major == 5)
        Sein::Info("SCAN:Ver", "DetectVersion: %s -> UE %u.%u -> %u", label, major, minor, code);
    else
        Sein::Info("SCAN:Ver", "DetectVersion: %s -> UE4.%u (treated as 400+minor)", label, minor);
}

// Read a UE version out of ONE file's VERSIONINFO resource.
//
// Its own function so CrashReportClient.exe is read by the SAME code as the game exe. The
// alternative — a second reader with its own copy of the parse and its own bounds — is the
// defect shape working-lessons.md 1.12 catalogues.
//
// What a file's VERSIONINFO said besides the code: a reading below the floor needs a second signal --
// from the same exe's resource, or an agreeing CrashReportClient -- before it may refuse the scan, and
// that signal has to be independent of the reading itself. [VER-410-GATE]
struct ResourceReading {
    std::string productVersion;          // StringFileInfo ProductVersion, empty when absent
    bool        fromFixedField = false;  // the code came from VS_FIXEDFILEINFO, not from a string
    // The fixed fields' code when the file's own engine build string named another version and was taken instead;
    // 0 when nothing was overruled. [VER-410-FIXED-VS-STRING]
    uint32_t    overruledFixedCode = 0;
};

// The line logged when a file's fixed fields and its own engine build string name different versions and the string
// is taken. Pure, so dll_core_test pins its wording. [VER-410-FIXED-VS-STRING]
static std::string FixedFieldOverruledNote(const char* fixedLabel, uint32_t fixedCode, const char* stringKey,
                                           const std::string& buildString, uint32_t buildCode) {
    char line[512];
    snprintf(line, sizeof(line), "DetectVersion: SOURCES DISAGREE — the fixed field (%s) says UE %u, the same file's "
             "%s string '%s' is the engine's build string and says UE %u. Taking %u: UBT stamps that string from the "
             "engine, while the fixed fields can carry the game's own version.",
             fixedLabel, fixedCode, stringKey, buildString.c_str(), buildCode, buildCode);
    return line;
}

static uint32_t ReadUeVersionFromFile(const wchar_t* path,
                                      const char* productLabel, const char* fileLabel,
                                      ResourceReading* reading = nullptr) {
    DWORD handle = 0;
    DWORD infoSize = GetFileVersionInfoSizeW(path, &handle);
    if (!infoSize) return 0;

    std::vector<uint8_t> buf(infoSize);
    if (!GetFileVersionInfoW(path, handle, infoSize, buf.data())) return 0;

    // Read once: the string fallback below wants them, and so do the fixed fields' check against the engine's build
    // string and the corroboration of a reading below the floor, which need them whatever the fixed fields say.
    const std::string productVersion = ReadVersionInfoString(buf.data(), L"ProductVersion");
    const std::string fileVersion    = ReadVersionInfoString(buf.data(), L"FileVersion");
    if (reading) reading->productVersion = productVersion;

    VS_FIXEDFILEINFO* fi = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(buf.data(), L"\\",
                        reinterpret_cast<LPVOID*>(&fi), &len)) return 0;
    if (!fi || len < sizeof(VS_FIXEDFILEINFO)) return 0;

    // [VER-410-FIXED-VS-STRING] The fixed fields are the game's to set, and a game version can land inside 4.0-4.27 /
    // 5.0-5.9 (a game at 4.5 on engine 4.15 reads 405 and would be scanned with 4.05's UFunction tail; at 5.1 it reads 501
    // at tier 1). The engine's build string is stamped by UBT from Version.h whatever the fixed fields say, and
    // EngineBuildStringCode only answers for a UE<M> branch that agrees with its version half, so where the two name
    // different versions the string's is taken -- as a STRING reading (fromFixedField false): below the floor it
    // cannot corroborate itself, and refuses only beside an agreeing CrashReportClient. ProductVersion's string first,
    // as the fallback below reads them.
    const char* buildKey = "ProductVersion";
    const std::string* buildString = &productVersion;
    uint32_t buildCode = Grimoire::EngineBuildStringCode(productVersion);
    if (!buildCode) {
        buildKey = "FileVersion";
        buildString = &fileVersion;
        buildCode = Grimoire::EngineBuildStringCode(fileVersion);
    }
    auto takeFixed = [&](const char* label, uint32_t fmaj, uint32_t fmin, uint32_t code) -> uint32_t {
        LogResourceVersion(label, fmaj, fmin, code);
        if (buildCode && buildCode != code) {
            Sein::Warn("SCAN:Ver", "%s",
                       FixedFieldOverruledNote(label, code, buildKey, *buildString, buildCode).c_str());
            if (reading) { reading->fromFixedField = false; reading->overruledFixedCode = code; }
            return buildCode;
        }
        if (reading) reading->fromFixedField = true;
        return code;
    };

    uint32_t major = HIWORD(fi->dwProductVersionMS);
    uint32_t minor = LOWORD(fi->dwProductVersionMS);
    if (uint32_t code = Grimoire::UeVersionCode(major, minor))
        return takeFixed(productLabel, major, minor, code);

    // Some shippers put the UE version in FileVersion instead of ProductVersion.
    uint32_t fmajor = HIWORD(fi->dwFileVersionMS);
    uint32_t fminor = LOWORD(fi->dwFileVersionMS);
    if (uint32_t code = Grimoire::UeVersionCode(fmajor, fminor))
        return takeFixed(fileLabel, fmajor, fminor, code);

    // Last resort inside the resource: the StringFileInfo *strings*. Some games leave
    // VS_FIXEDFILEINFO generic (1.0.0.0) but paste the real engine tag into
    // ProductVersion / FileVersion. DropIn 4.27.2's ProductVersion string is literally
    // "++UE4+Release-4.27-CL-18319896" — the exact Tier-1 needle the memory scan hunts
    // for, available here as an O(1) resource lookup. ReadVersionInfoString already walks
    // every (lang, codepage) pair, which matters: .NET's FileVersionInfo returns empty
    // for this file because the strings are not under the default translation.
    const wchar_t* const kStringKeys[] = { L"ProductVersion", L"FileVersion" };
    for (const wchar_t* key : kStringKeys) {
        const std::string& s = key == kStringKeys[0] ? productVersion : fileVersion;
        if (s.empty()) continue;
        for (const char* prefix : { "++UE5+Release-", "++UE4+Release-" }) {
            size_t p = s.find(prefix);
            if (p == std::string::npos) continue;
            p += strlen(prefix);
            // expect "<major>.<minor>" right after the tag
            unsigned maj = 0, min = 0;
            if (sscanf_s(s.c_str() + p, "%u.%u", &maj, &min) == 2) {
                if (uint32_t code = Grimoire::UeVersionCode(maj, min)) {
                    // [A2-CRC-PATH-LS] convert first: Sein formats narrow.
                    Sein::Info("SCAN:Ver", "DetectVersion: VERSIONINFO string '%s' = '%s' -> %u",
                               Utf8Helpers::EncodeUtf16(key, wcslen(key)).c_str(), s.c_str(), code);
                    return code;
                }
            }
        }
        // The engine's own build string, version first (`4.10.2-0+++depot+UE4-Releases+4.10`, `4.11.0-0+UE4`), in the
        // shapes the prefixes above miss: UBT stamps it from Version.h whatever the game put in the fixed fields, and
        // without it an exe carrying a game version reads nothing unless its string holds a `++UE<n>+Release-` branch.
        // EngineBuildStringCode demands a UE<M> branch that agrees with the leading M.m, so a game's own version
        // string does not read as one -- an agreement the prefix path above does not check (it takes the M.m after
        // the prefix, wherever the prefix sits). `fromFixedField` stays false: a code read out of this string cannot
        // corroborate itself below the floor; only an agreeing CrashReportClient can. [VER-410-GATE] rev 9
        if (uint32_t code = Grimoire::EngineBuildStringCode(s)) {
            Sein::Info("SCAN:Ver", "DetectVersion: VERSIONINFO string '%s' = '%s' is the engine's build string -> %u",
                       Utf8Helpers::EncodeUtf16(key, wcslen(key)).c_str(), s.c_str(), code);
            return code;
        }
    }

    Sein::Warn("SCAN:Ver", "DetectVersion: %s Product=%u.%u File=%u.%u — unrecognised",
             productLabel, major, minor, fmajor, fminor);
    return 0;
}

static uint32_t DetectVersionFromPEResource(const wchar_t* exePath, ResourceReading* reading = nullptr) {
    return ReadUeVersionFromFile(exePath, "PE VERSIONINFO", "PE FileVersion", reading);
}

// ─────────────────────────────────────────────────────────────────────────────
// CrashReportClient.exe — a SECOND, INDEPENDENT opinion about the engine version.
//
// ⭐ Why it is worth a file probe: CrashReportClient ships WITH THE ENGINE and is not authored by
// the game team, so unlike the game exe its version can never be the GAME's version. Its value is
// not the hit rate but WHERE it hits — a licensee fork whose other signals land across the UE4/UE5
// boundary.
//
// ⚠ It is a build-provenance signal, so it ranks with the static detectors and NOT above the
// runtime ladder in Frieren.cpp, which keeps the last word; the ladder's 5.4 marker keys on the
// 5.4-only SetGravityDirection UFUNCTION [R7-X4], since stock 5.3 already reflects the
// GravityDirection property.
//
// ⚠ Absence is the COMMON case, not an error: most game folders ship no CrashReportClient.
static uint32_t DetectVersionFromCrashReportClient(const wchar_t* exePath) {
    for (const std::wstring& cand : Grimoire::CrashReportCandidates(exePath)) {
        if (GetFileAttributesW(cand.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        uint32_t v = ReadUeVersionFromFile(cand.c_str(),
                                           "CrashReportClient ProductVersion",
                                           "CrashReportClient FileVersion");
        // [A2-CRC-PATH-LS] CONVERT FIRST, as this file's own note says: Sein formats narrow, and a wide install path
        // with any character above 0xFF emptied the whole record. Byte-identical for an ASCII path.
        const std::string candU8 = Utf8Helpers::EncodeUtf16(cand.c_str(), cand.size());
        if (v) {
            Sein::Info("SCAN:Ver", "DetectVersion: CrashReportClient at '%s' -> %u",
                       candU8.c_str(), v);
            return v;
        }
        Sein::Warn("SCAN:Ver", "DetectVersion: CrashReportClient at '%s' carries no usable "
                   "version — ignoring it", candU8.c_str());
    }
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// Pre-UE4 (Unreal Engine 3) positive identification
//
// The too-old gate can only be reached by a version NUMBER below 4.11, and the only path
// that produces one is a VERSIONINFO reading's major==4 branch — so a UE3 title, whose
// PE resource carries a game version like 1.0.x, slipped straight through it and consumed a
// full 150-pattern AOB sweep to arrive at "no winner" plus a misleading "set an override"
// nudge. These markers give the DLL a way to say "this is not Unreal 4/5 at all".
//
// DESIGN RULE — POSITIVE markers only. The ABSENCE of a UE4/UE5 branch tag must NEVER be
// sufficient on its own: that is exactly the state of the SUPPORTED stripped-tag titles
// (The Adventures of Elliot detects as version 0 by the identical route), so gating on
// absence would refuse working games. Absence is a necessary conjunct, never a sufficient one.
//
// FALSE-POSITIVE MEASUREMENTS behind this marker set:
//   * 30 reference builds spanning UE 4.10-5.8 (Shipping / Development / DebugGame):
//     "UnrealEngine3" 0 hits, "SeqAct_" 0 hits, "PhysXLoader64" 0 hits. Zero false positives.
//   * 35 locally installed UE games: exactly ONE (the UE3 title) matches "Epic Games" in
//     LegalCopyright AND carries a year. Manor Lords (UE 5.5) matches "Epic Games" but ships
//     NO year, which is why HasPreUE4EpicCopyright requires an explicit one.
//   * REJECTED as a marker: the bare token "UE3". It occurs 3-85 times in every one of the 30
//     supported reference binaries — using it would refuse the entire corpus. (Consistent with
//     HasUEAnchorNearby already treating short "UE4"/"UE5" tokens as generic noise.)
//   * REJECTED as a marker: the unusual ".nep" section name. Nonstandard section names are not
//     a discriminator — 27 of the 30 supported binaries carry one (.uedbg, .lpp_pre, .msvcjmc,
//     .detourc, ...). Kept as a log breadcrumb only.
//
// "SeqAct_" is the strongest of the four: it is UE3's Kismet native-registration table
// (neighbouring bytes read USeqAct_Latent / execAbortFor / USeqAct_Delay), i.e. the object
// model itself rather than a version string a publisher can strip or fake. UE4 deleted Kismet
// outright in favour of Blueprints, which is why it measures 0 across every supported build.
// ─────────────────────────────────────────────────────────────────────────────

// UE4.0 went public in March 2014, so 2013 is the last year an Epic copyright notice can
// carry and still be pre-UE4.
constexpr int      kLastPreUE4CopyrightYear = 2013;
constexpr int      kPreUE4MarkerCount       = 4;
// 2-of-4. The threshold is conservative on purpose: a UE3 title that strips its markers falls
// through to the full scan (no winner), which is the right direction to fail in.
constexpr int      kPreUE4MarkerThreshold   = 2;

// Internal: does the PE VERSIONINFO carry an Epic Games copyright whose NEWEST year predates
// UE4? Epic bumps the engine copyright year every release, and the year tracks the ENGINE
// SNAPSHOT rather than the game's ship date — a UE3 title can ship years after 2012 and still
// read "Copyright 1998-2012 Epic Games, Inc.", because 2012 is the snapshot it licensed.
// That makes it a better engine-age proxy than a release date.
//
// The inference is ONE-DIRECTIONAL: year <= 2013 implies not-UE4/UE5, but year >= 2014 implies
// nothing (late UE3 games shipped well past 2014). Only the first direction is used here.
static bool HasPreUE4EpicCopyright(const wchar_t* exePath) {
    DWORD handle = 0;
    DWORD infoSize = GetFileVersionInfoSizeW(exePath, &handle);
    if (!infoSize) return false;

    std::vector<uint8_t> buf(infoSize);
    if (!GetFileVersionInfoW(exePath, handle, infoSize, buf.data())) return false;

    std::string copyright = ReadVersionInfoString(buf.data(), L"LegalCopyright");
    if (copyright.empty()) return false;
    if (AsciiUpper(copyright).find("EPIC GAMES") == std::string::npos) return false;

    // Newest 19xx/20xx year in the string. An Epic notice with NO year proves nothing — that
    // is Manor Lords (UE 5.5, supported) — so a missing year must NOT count as "old".
    int newest = 0;
    for (size_t i = 0; i + 4 <= copyright.size(); ++i) {
        const char* p = copyright.c_str() + i;
        if (!((p[0] == '1' && p[1] == '9') || (p[0] == '2' && p[1] == '0'))) continue;
        if (p[2] < '0' || p[2] > '9' || p[3] < '0' || p[3] > '9') continue;
        int year = (p[0] - '0') * 1000 + (p[1] - '0') * 100 + (p[2] - '0') * 10 + (p[3] - '0');
        if (year > newest) newest = year;
        i += 3;
    }
    if (newest == 0) {
        Sein::Info("SCAN:Ver", "PreUE4: Epic copyright with no year — not counted ('%s')",
                   copyright.c_str());
        return false;
    }

    bool isOld = (newest <= kLastPreUE4CopyrightYear);
    Sein::Info("SCAN:Ver", "PreUE4: Epic copyright newest year %d (%s) — '%s'",
               newest, isOld ? "PRE-UE4" : "UE4-era or later", copyright.c_str());
    return isOld;
}

// Internal: count how many independent pre-UE4 markers a game carries (0..4): its exe's resource, and its image
// [`base`, `base` + `size`).
//
// The three string markers are found in ONE pass over the image, not one pass each. That
// matters because this runs on the version==0 path, which is shared with stripped-tag but
// fully SUPPORTED titles — an image can run to hundreds of MB, and six full naive sweeps over
// it would visibly slow a game that must keep working.
static int CountPreUE4Markers(const wchar_t* exePath, uintptr_t base, size_t size) {
    static const char* kMarkerNames[kPreUE4MarkerCount] = {
        "UnrealEngine3", "SeqAct_ (UE3 Kismet)", "PhysXLoader64 (PhysX 2.8)",
        "Epic copyright <= 2013",
    };
    bool found[kPreUE4MarkerCount] = {};

    found[3] = HasPreUE4EpicCopyright(exePath);

    if (base && size) {
        // Narrow AND UTF-16LE for the two text markers — the same two-encoding rule Tier 1
        // uses, because some builds keep a literal only as a wide string.
        struct Pat { std::vector<uint8_t> bytes; int marker; };
        std::vector<Pat> pats;
        auto add = [&pats](const char* s, bool wide, int marker) {
            std::vector<uint8_t> b;
            for (const char* p = s; *p; ++p) {
                b.push_back(static_cast<uint8_t>(*p));
                if (wide) b.push_back(0);
            }
            pats.push_back({ std::move(b), marker });
        };
        add("UnrealEngine3", false, 0);
        add("UnrealEngine3", true,  0);
        add("SeqAct_",       false, 1);
        add("SeqAct_",       true,  1);
        add("PhysXLoader64", false, 2);   // an IMPORT name; never appears UTF-16

        const uint8_t* scan = reinterpret_cast<const uint8_t*>(base);
        for (size_t off = 0; off < size; ++off) {
            // Cheap first-byte reject: every pattern starts 'U', 'S' or 'P'.
            uint8_t c = scan[off];
            if (c != 'U' && c != 'S' && c != 'P') continue;
            for (const auto& p : pats) {
                if (found[p.marker] || p.bytes[0] != c) continue;
                if (off + p.bytes.size() > size) continue;
                if (memcmp(scan + off, p.bytes.data(), p.bytes.size()) == 0) {
                    found[p.marker] = true;
                    Sein::Info("SCAN:Ver", "PreUE4: marker '%s' hit at 0x%zX",
                               kMarkerNames[p.marker], off);
                }
            }
            if (found[0] && found[1] && found[2]) break;   // all three string markers in
        }
    }

    int score = 0;
    for (bool f : found) if (f) ++score;
    return score;
}

// Internal: scan a window of memory for any of a set of UE-related anchor
// substrings. Used by Tier 3 to require contextual evidence ("Engine",
// "Unreal", "UE4", "UE5", "++UE") near a bare version pattern, so that
// stray SDK strings like "PhysX 5.5.0" / "DirectX 12.5" cannot
// fool the bare-pattern path.
// HasUEAnchorNearby lives in VersionNeedleScan.h so it can be unit-tested
// and so the gated Tier 2/3 pass can share it. Its first-byte reject inside the window
// matters because the fused pass does not return the instant it sees a Tier 2 hit and
// so reaches more anchor calls.

// Detection result. tier:
//   1 = Tier 1 exact "++UE?+Release-X.Y" → highest confidence
//   2 = Tier 2 "Release" within 16 bytes → high confidence
//   3 = Tier 3 bare "X.Y.D" + UE anchor in 256-byte window → low confidence
//   0 = no detection
struct VersionScanResult {
    uint32_t version = 0;
    int      tier    = 0;
    // true = `version` is Grimoire::PRE_UE4_SENTINEL_VERSION, set by the marker check in the
    // terminal branch. File-local struct, so adding a field has no ABI impact.
    bool     preUE4  = false;
};

// Which file a resource reading came from: the game exe, or its CrashReportClient.
enum class VersionSource { None, Exe, Crc };

// What the two resource readings decide on their own, before any memory scan. [VER-410-GATE]
//   tier 1 = take `version` and stop; tier 3 = a reading below the floor that nothing in the resources
//   corroborates, so the memory scan gets its say; tier 0 = no reading at all.
// Pure, so dll_core_test pins it: the refusal it can arm is the most destructive verdict detection reaches.
struct ResourceVersionVerdict {
    uint32_t version       = 0;
    int      tier          = 0;
    bool     byBuildString = false;  // corroborated by the exe's own engine build string
    bool     byCrc         = false;  // corroborated by a CrashReportClient agreeing with the exe
    // Whose reading `version` is: the game exe's own (a CrashReportClient may agree with it), or a
    // CrashReportClient's standing against an exe that read nothing usable or another version.
    VersionSource source   = VersionSource::None;
};

static ResourceVersionVerdict DecideResourceVersion(uint32_t exeVer, bool exeFromFixedField,
                                                    std::string_view exeProductVersion, uint32_t crcVer) {
    ResourceVersionVerdict v;
    v.version = crcVer ? crcVer : exeVer;   // engine-shipped beats game-authored
    if (!v.version) return v;
    v.source = v.version == exeVer ? VersionSource::Exe : VersionSource::Crc;
    if (v.version >= Grimoire::MIN_SUPPORTED_UE_VERSION) { v.tier = 1; return v; }
    // Below the floor only the exe's own reading can be corroborated: a CrashReportClient that
    // overrode a different exe reading, or stands alone, is one signal however it was read.
    if (v.version == exeVer) {
        v.byBuildString = exeFromFixedField
                       && Grimoire::SubFloorReadingCorroborated(exeVer, exeProductVersion, 0);
        v.byCrc         = Grimoire::SubFloorReadingCorroborated(exeVer, {}, crcVer);
    }
    v.tier = (v.byBuildString || v.byCrc) ? 1 : 3;
    return v;
}

// The resource half of DetectVersionDetailed: the game exe's VERSIONINFO and a CrashReportClient's, and what they
// decide before any memory scan. `done` = the verdict stands at tier 1; otherwise `result` carries a sub-floor
// reading at tier 3 (or nothing) for the memory scan to decide.
// It takes the paths, rather than asking the process for its own, so dll_core_test runs it -- the readings and the
// decision -- on resource-only DLLs built from dll/tests/res, so a refactor that dropped the glue between the pinned
// helpers would fail a test rather than turn a refused sub-floor title back into "scanned" [VER-410-GATE]. The
// short-circuit itself is DetectVersionDetailed's return on `done`, which takes the exe path and the image for the
// same reason.
// `crcPath`: the CrashReportClient to read; nullptr looks above `exePath` the way the DLL does (dll/CMakeLists.txt lays
// the fixtures out as an install so that lookup is run too), "" reads none.
struct ResourcePhase {
    VersionScanResult      result;
    ResourceVersionVerdict verdict;
    ResourceReading        exeReading;
    uint32_t               exeVersion = 0;   // the game exe's own reading, whatever the verdict took
    bool                   done = false;
};

static ResourcePhase DetectVersionFromResources(const wchar_t* exePath, const wchar_t* crcPath) {
    ResourcePhase p;
    VersionScanResult& r = p.result;

    // Fast path: two INDEPENDENT resource reads (both treated as Tier 1 — high confidence).
    //
    // ⭐ They are read BEFORE either is used, so they can be compared. Two detectors that agree is
    // the strongest evidence this file can produce (working-lessons.md 1.4), and where they
    // disagree the disagreement is itself the finding: a hint-cache entry poisoned by a persisted
    // runtime version raise shows up here wherever CrashReportClient reports the unraised version.
    const uint32_t crcVer = !crcPath ? DetectVersionFromCrashReportClient(exePath)
                          : *crcPath ? ReadUeVersionFromFile(crcPath, "CrashReportClient ProductVersion",
                                                             "CrashReportClient FileVersion")
                                     : 0;
    ResourceReading& exeReading = p.exeReading;
    const uint32_t ver = DetectVersionFromPEResource(exePath, &exeReading);
    p.exeVersion = ver;

    if (crcVer && ver && crcVer != ver) {
        // CrashReportClient wins: it is shipped BY the engine, while the game exe's VERSIONINFO is
        // frequently the GAME's version. Say so loudly rather than silently picking one.
        Sein::Warn("SCAN:Ver", "DetectVersion: SOURCES DISAGREE — CrashReportClient says %u, the "
                   "game exe's own VERSIONINFO says %u. Taking %u (engine-shipped beats "
                   "game-authored). If the property walk also looks wrong, set a UE version "
                   "override for this title.", crcVer, ver, crcVer);
    } else if (crcVer && ver) {
        Sein::Info("SCAN:Ver", "DetectVersion: CrashReportClient and the game exe AGREE on %u",
                   ver);
    }
    p.verdict = DecideResourceVersion(ver, exeReading.fromFixedField, exeReading.productVersion, crcVer);
    const ResourceVersionVerdict& rv = p.verdict;

    if (rv.version) {
        // ...with ONE exception: a result BELOW the support floor arms a total scan refusal, and
        // that is the most destructive verdict this detector can reach. A single VS_FIXEDFILEINFO
        // field is not enough evidence for it, because a game's own version can read as 4.x.
        // So a sub-4.11 reading short-circuits as tier 1 only when the resources
        // corroborate it with a second, independent signal: the exe's ProductVersion is the
        // engine's own build string naming the same version (a licensee can edit that string's
        // branch, which is why Grimoire::EngineBuildStringCode is strict about it), or a
        // CrashReportClient agrees with the exe. The memory scan cannot do that job -- its needle table floors at "4.18.", so a
        // genuine 4.0-4.10 title would never be corroborated, would stay tier 3 and be scanned instead of
        // refused [VER-410-GATE]. An uncorroborated reading
        // still falls through to the memory scan; if that cannot agree, the terminal branch keeps
        // the value at tier 3, which sets bLowConfidence, which the refusal gate requires to be
        // false. The cost of being wrong that way is a wasted sweep (short, behind the needle sweep's first-byte gate);
        // the cost of being wrong the other way is refusing to scan a game that works.
        if (rv.tier == 1) {
            if (rv.version < Grimoire::MIN_SUPPORTED_UE_VERSION) {
                std::string by;
                if (rv.byBuildString)
                    by = "the exe's own engine build string '" + exeReading.productVersion + "'";
                if (rv.byCrc)
                    by += std::string(by.empty() ? "" : " and ")
                        + "a CrashReportClient agreeing with the exe";
                Sein::Info("SCAN:Ver", "DetectVersion: PE VERSIONINFO says UE %u, below the %u "
                           "floor, CORROBORATED by %s — accepting it at tier 1, so the scan will be "
                           "refused as too old.",
                           rv.version, Grimoire::MIN_SUPPORTED_UE_VERSION, by.c_str());
            }
            r.version = rv.version; r.tier = 1; p.done = true; return p;
        }
        // The exe's own reading keeps its line word for word (b25_marker_exes.py judges it); a CrashReportClient's
        // says so, rather than putting its number in the exe's mouth. Both still name "PE VERSIONINFO", which is
        // what sweep_title.py collects version evidence by.
        if (rv.source == VersionSource::Crc)
            Sein::Warn("SCAN:Ver", "DetectVersion: CrashReportClient says UE %u, below the %u floor, and the "
                       "game exe's own PE VERSIONINFO %s — NOT accepting that on its own (it would refuse the "
                       "whole scan). Corroborating against the memory string scan.",
                       rv.version, Grimoire::MIN_SUPPORTED_UE_VERSION,
                       ver ? ("says UE " + std::to_string(ver)).c_str() : "read nothing usable");
        else
            Sein::Warn("SCAN:Ver", "DetectVersion: PE VERSIONINFO says UE %u, below the %u floor — "
                       "NOT accepting that on its own (it would refuse the whole scan). "
                       "Corroborating against the memory string scan.",
                       rv.version, Grimoire::MIN_SUPPORTED_UE_VERSION);
        r.version = rv.version;
        r.tier    = 3;   // downgraded unless the memory scan below agrees
    }
    return p;
}

// The line under "PE resource failed" when the resources read a version below the floor that they could not
// corroborate: whose reading it was, and why it stands alone. None of it may carry a sweep_title.py keyword -- its
// fallback window ends at the next line it collects -- nor judge_d's case-sensitive must-not. Pure, so dll_core_test
// pins each source's wording.
static std::string Tier3ResourceNote(const ResourcePhase& rp) {
    char buf[384];
    if (rp.verdict.source == VersionSource::Crc)
        snprintf(buf, sizeof(buf), "DetectVersion: (the game exe's resource %s; CrashReportClient says UE %u, below "
                 "the %u floor, which alone does not corroborate a reading below it — the memory scan decides)",
                 rp.exeVersion ? ("says UE " + std::to_string(rp.exeVersion)).c_str() : "read nothing usable",
                 rp.result.version, Grimoire::MIN_SUPPORTED_UE_VERSION);
    else if (!rp.exeReading.fromFixedField)
        // Read out of the exe's own engine build string (rev 9): the string is the reading, so it cannot also be the
        // second signal -- only an agreeing CrashReportClient could have been.
        snprintf(buf, sizeof(buf), "DetectVersion: (the PE resource did not fail: it read UE %u out of the exe's own "
                 "engine build string, below the %u floor; that string cannot corroborate its own reading, and no "
                 "CrashReportClient agreed — the memory scan decides)",
                 rp.result.version, Grimoire::MIN_SUPPORTED_UE_VERSION);
    else
        snprintf(buf, sizeof(buf), "DetectVersion: (the PE resource did not fail: it read UE %u, below the "
                 "%u floor, and neither an engine build string nor an agreeing CrashReportClient "
                 "corroborates it — the memory scan decides)",
                 rp.result.version, Grimoire::MIN_SUPPORTED_UE_VERSION);
    return buf;
}

// `exePath` and the image [`base`, `base` + `size`) are the process's own in production (the overload below); a test
// hands a fixture install's exe and a buffer of its own, so a decided resource verdict's return before the memory scan
// is run, not only the readings that decide it. [VER-410-GATE]
static VersionScanResult DetectVersionDetailed(const wchar_t* exePath, uintptr_t base, size_t size) {
    Sein::Info("SCAN:Ver", "DetectVersion: Attempting to detect UE version...");

    const ResourcePhase rp = DetectVersionFromResources(exePath, nullptr);
    if (rp.done) return rp.result;
    VersionScanResult r = rp.result;

    Sein::Warn("SCAN:Ver", "DetectVersion: PE resource failed, falling back to memory string scan");
    // The line above is kept word for word (sweep_title.py times the fallback from it), but below the
    // floor it is misleading: a resource was read, and only its corroboration is missing.
    if (r.tier == 3)
        Sein::Info("SCAN:Ver", "%s", Tier3ResourceNote(rp).c_str());

    if (!base || !size) {
        Sein::Warn("SCAN:Ver", "DetectVersion: Cannot get module base");
        return r;
    }

    const uint8_t* scan = reinterpret_cast<const uint8_t*>(base);

    // === Tier 1 + Tier 2/3 — see VersionNeedleScan.h ==========================
    // Each sweep is gated on the first needle byte: a naive whole-image memcmp pass per
    // needle is tens of seconds of uninterruptible work on a large image.
    //
    // The needle table, the tier rules and the anchor helper live in the header so
    // dll_helpers_test can compile them against a naive reference.
    //
    // Log lines below are deliberately kept byte-stable: scan-0.log is the only
    // instrument that can verify this function on a real game.
    //
    // ⚠ VERSION DETECTION IS DELIBERATELY NOT CANCELLABLE. Do not paste the
    // `if ((off & 0xFFF) == 0 && Tot::Requested()) return 0;` idiom in here.
    // Three reasons, in order of severity:
    //   1. The verdict is PERSISTED. Flamme writes ueVersion / versionDetected /
    //      lowConfidence into UE5CEDumper.{Machine}.json keyed by PE hash, and FindAll
    //      skips detection entirely on every later launch ("skipped DetectVersion"). A
    //      cancelled sweep returning "nothing found" would therefore be memoized as the
    //      fallback guess FOREVER for that game — a never-invalidated cache.
    //   2. CountPreUE4Markers below feeds the PRE-UE4 REFUSAL. A truncated marker count is
    //      not a smaller answer, it is a WRONG one, and in the direction that can refuse to
    //      scan a supported game.
    //   3. With the first-byte gate the whole stretch is short; there is nothing worth
    //      interrupting.
    // If it ever must become cancellable, the shape is: a `cancelled` flag on
    // VersionScanResult, plumbed through EnginePointers into Flamme::SaveResults so the
    // four version fields are SKIPPED rather than written, plus a distinguishable (not
    // merely truncated) return from CountPreUE4Markers — all in the SAME commit.

    // === Tier 1: Exact UE build strings "++UE5+Release-5.X" / "++UE4+Release-4.XX" ===
    // Run TWICE: once narrow, once UTF-16LE. Some builds keep the engine tag only as a wide
    // literal — DropIn 4.27.2 has four UTF-16 copies in .rdata/.rsrc and ZERO ASCII ones, so
    // a narrow-only scan is blind to it (and Tier 2/3 miss too: the ASCII "4.27" strings
    // in that image are build paths like "4.27\Engine\Source\...", with no trailing dot).
    {
        static const char* kPrefixNames[] = { "++UE5+Release-", "++UE4+Release-" };
        NeedleScanResult t1 = ScanVersionTier1(scan, size);
        if (t1.found()) {
            std::string bare = kVersionNeedles[t1.index].needle;
            if (!bare.empty() && bare.back() == '.') bare.pop_back();
            Sein::Info("SCAN:Ver", "DetectVersion: Tier 1 (%s) '%s%s' -> %u at 0x%zX",
                     t1.wide ? "utf16" : "ascii", kPrefixNames[t1.prefixIndex], bare.c_str(),
                     kVersionNeedles[t1.index].value, t1.offset);
            r.version = kVersionNeedles[t1.index].value; r.tier = 1; return r;
        }
    }

    // === Tier 1, a licensee's own branch name: "++ue4+ue4_main+4.27" ([GWT-BRANCH]) ===
    // After Epic's tag, never before: its grammar admits that tag too (see ScanVersionBranchName).
    {
        NeedleScanResult tb = ScanVersionBranchName(scan, size);
        if (tb.found()) {
            Sein::Info("SCAN:Ver", "DetectVersion: Tier 1 (%s) '%s' -> %u at 0x%zX (the engine's own branch name, "
                       "not Epic's Release tag)", tb.wide ? "utf16" : "ascii", tb.branch,
                       kVersionNeedles[tb.index].value, tb.offset);
            r.version = kVersionNeedles[tb.index].value; r.tier = 1; return r;
        }
    }

    // === Tier 2 + 3: needle scan with context checks ===
    // Tier 3 hardening: defer first hit and prefer Tier 2 hits across all
    // patterns. If no Tier 2 hit exists, the deferred Tier 3 hit is returned (low
    // confidence). This stops a stray "5.5.0" SDK string near the start of the
    // module from out-racing a real "Release-4.27" string later in the module.
    VersionScanResult bestTier3{};
    {
        NeedleScanResult t23 = ScanVersionTier23(scan, size);
        if (t23.tier == 2) {
            Sein::Info("SCAN:Ver", "DetectVersion: Tier 2 Release prefix -> %u at 0x%zX",
                     kVersionNeedles[t23.index].value, t23.offset);
            r.version = kVersionNeedles[t23.index].value; r.tier = 2; return r;
        }
        if (t23.tier == 3) {
            Sein::Info("SCAN:Ver", "DetectVersion: Tier 3 candidate (deferred) -> %u at 0x%zX",
                     kVersionNeedles[t23.index].value, t23.offset);
            bestTier3.version = kVersionNeedles[t23.index].value;
            bestTier3.tier    = 3;
        }
    }

    if (bestTier3.tier == 3) {
        Sein::Warn("SCAN:Ver", "DetectVersion: Tier 3 (low confidence) -> %u",
                   bestTier3.version);
        return bestTier3;
    }

    // Nothing in the UE4/UE5 vocabulary matched. Before giving up — and letting FindAll fall
    // back to guessing 5.4 — ask the OPPOSITE question: is this positively a pre-UE4 engine?
    //
    // Placing the check HERE, rather than at the top of this function, IS the false-positive
    // defence. Reaching this line already proves the PE resource, Tier 1 (ASCII + UTF-16LE),
    // Tier 2 and Tier 3 all found nothing, so "no UE4/UE5 evidence" is a STRUCTURAL property of
    // the control flow rather than a separate test that could be written wrong. Any binary
    // carrying a table-recognised engine tag returned long before this point and can never be
    // gated here.
    //
    // RESIDUAL EXPOSURE, stated so it is not forgotten: the needle table floors at "4.18.", so
    // a genuine UE 4.11-4.17 title whose PE resource is also unusable reaches this same line
    // (Fantasynth carries "++UE4+Release-4.13" and Tier 1 still misses it — its PE resource is
    // what saves it). That is precisely why the bar is 2 markers and why every marker is
    // UE3-exclusive rather than merely "old-looking".
    int markers = CountPreUE4Markers(exePath, base, size);
    if (markers >= kPreUE4MarkerThreshold) {
        Sein::Warn("SCAN:Ver",
                   "DetectVersion: PRE-UE4 engine POSITIVELY identified (%d/%d markers, %d needed)"
                   " -> sentinel %u. The AOB scan will be skipped, not attempted.",
                   markers, kPreUE4MarkerCount, kPreUE4MarkerThreshold,
                   Grimoire::PRE_UE4_SENTINEL_VERSION);
        r.version = Grimoire::PRE_UE4_SENTINEL_VERSION;
        // Tier 1: this is a positive identification, not a fragile guess. It must NOT read as
        // low confidence — FindAll's too-old gate requires !bLowConfidence.
        r.tier    = 1;
        r.preUE4  = true;
        return r;
    }

    Sein::Warn("SCAN:Ver", "DetectVersion: Could not detect UE version from PE or memory "
               "(pre-UE4 markers %d/%d, below the %d needed)",
               markers, kPreUE4MarkerCount, kPreUE4MarkerThreshold);
    return r;
}

static VersionScanResult DetectVersionDetailed() {
    // An empty path (GetModuleFileNameW failed) reads nothing from either source.
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    return DetectVersionDetailed(exePath, Macht::GetModuleBase(nullptr), Macht::GetModuleSize(nullptr));
}

uint32_t DetectVersion() {
    return DetectVersionDetailed().version;
}

// ─────────────────────────────────────────────────────────────────────────────
// ValidateAndFixOffsets — Runtime FField/FProperty offset detection
//
// Strategy:
//   1. Find well-known UScriptStruct "Guid" (has 4 int32 fields: A,B,C,D
//      at offsets 0,4,8,12 respectively, all ElementSize=4)
//   2. Walk from UStruct base to find ChildProperties pointer
//   3. From first FField, probe for Name offset (where FName resolves to "A"/"D")
//   4. Probe for Next pointer (leads to another FField with known name)
//   5. Probe for FProperty::Offset_Internal (should be 0 for field "A", 4 for "B")
//   6. Probe for FProperty::ElementSize (should be 4 for all Guid fields)
// ─────────────────────────────────────────────────────────────────────────────

// Helper: find a UScriptStruct by name via GObjects scan
static uintptr_t FindStructByName(const char* structName) {
    int32_t count = Aura::GetCount();
    for (int32_t i = 0; i < count; ++i) {
        uintptr_t obj = Aura::GetByIndex(i);
        if (!obj) continue;

        // Check class name == "ScriptStruct"
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        uint32_t clsNameIdx = 0;
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;
        std::string clsName = Serie::GetString(clsNameIdx);
        if (clsName != "ScriptStruct") continue;

        // Check object name matches
        uint32_t nameIdx = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, nameIdx)) continue;
        std::string name = Serie::GetString(nameIdx);
        if (name == structName) {
            Sein::Info("DYNO", "FindStructByName: Found '%s' at 0x%llX (index=%d)",
                     structName, (unsigned long long)obj, i);
            return obj;
        }
    }
    return 0;
}

// [VND583-02] Measure UField::Next in FProperty mode rather than leave it at its default.
// Walks the UFunction chain (UStruct::Children, derived from the measured ChildProperties)
// of a stock engine class at each candidate offset, default first, and returns the one whose
// >= 2 consecutive Function hops stay most in the class's own functions
// (DynOff::PickUFieldNextOffsetOwned). -1 = no class had a chain to measure on.
static int ProbeUFieldNextFProperty() {
    static const char* kClasses[] = { "KismetSystemLibrary", "KismetMathLibrary", "Actor", "Object" };
    const int def = DynOff::bCasePreservingName ? 0x30 : 0x28;
    int offs[8];
    int n = 0;
    for (int c : { def, 0x28, 0x30, 0x20, 0x38, 0x40, 0x48 }) {
        bool dup = false;
        for (int i = 0; i < n; ++i) dup = dup || offs[i] == c;
        if (!dup) offs[n++] = c;
    }
    auto classNameOf = [](uintptr_t obj) -> std::string {
        uintptr_t cls = 0;
        uint32_t idx = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) return {};
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, idx)) return {};
        return Serie::GetString(idx);
    };
    const int32_t count = Aura::GetCount();
    for (const char* want : kClasses) {
        for (int32_t i = 0; i < count; ++i) {
            uintptr_t obj = Aura::GetByIndex(i);
            if (!obj || classNameOf(obj) != "Class") continue;
            uint32_t nameIdx = 0;
            if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, nameIdx) || Serie::GetString(nameIdx) != want) continue;
            uintptr_t first = 0;
            if (!Macht::ReadSafe(obj + DynOff::USTRUCT_CHILDREN, first) || !first
                || !Grimoire::IsUserspacePointer(first) || classNameOf(first) != "Function")
                break;   // this class has no function chain here -- try the next name
            int hops[8] = {}, owned[8] = {};
            for (int k = 0; k < n; ++k) {
                uintptr_t cur = first;
                for (int h = 0; h < 4; ++h) {
                    uintptr_t nxt = 0;
                    if (!Macht::ReadSafe(cur + offs[k], nxt) || !nxt || !Grimoire::IsUserspacePointer(nxt)) break;
                    if (classNameOf(nxt) != "Function") break;
                    ++hops[k];
                    uintptr_t outer = 0;
                    if (Macht::ReadSafe(nxt + DynOff::UOBJECT_OUTER, outer) && outer == obj) ++owned[k];
                    cur = nxt;
                }
            }
            const int picked = DynOff::PickUFieldNextOffsetOwned(offs, hops, owned, n);
            if (picked > 0) {
                Sein::Info("DYNO", "ValidateAndFixOffsets: UField::Next at +0x%02X (FProperty mode, probed on %s's "
                           "function chain)", picked, want);
                return picked;
            }
            break;
        }
    }
    return -1;
}

// [UE4-USTRUCT-GIVEUP-STATS] Measure UField::Next in UProperty mode on the property UObjects themselves, with no UStruct
// offset in hand: the give-up's UStruct head is DERIVED from Next (DynOff::UPropertyUStructHeadFor), so Next cannot be
// found through Children as the FProperty probe does. DetectUPropertyMode only guesses it from the FName width, and a
// STATS build (Development / DebugGame) carries a TStatId after OuterPrivate that moves it 8 further on. Each sampled
// property's chain is followed at every candidate, the guess first, and the first that steps >= 2 UField UObjects in a
// row wins (DynOff::PickUFieldNextOffset). A TStatId is null or points at stat data, never at a UField. OuterPrivate is
// NOT safe to try: an Inner property's Outer chain (the Inner, its container property, the Function declaring that) is
// two UField hops, and a case-preserving 0x28 is a candidate -- so only offsets past the measured OuterPrivate are, as
// UField::Next always follows it. -1 = no property chained; the caller keeps the guess.
static int ProbeUFieldNextUProperty() {
    const int guess = DynOff::UFIELD_NEXT;
    int offs[8];
    int n = 0;
    for (int c : { guess, 0x28, 0x30, 0x38, 0x40, 0x48 }) {
        bool dup = c <= DynOff::UOBJECT_OUTER;   // at or before OuterPrivate: never Next
        for (int i = 0; i < n; ++i) dup = dup || offs[i] == c;
        if (!dup) offs[n++] = c;
    }
    auto classNameOf = [](uintptr_t obj) -> std::string {
        uintptr_t cls = 0;
        uint32_t idx = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls
            || !Grimoire::IsUserspacePointer(cls)) return {};
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, idx)) return {};
        return Serie::GetString(idx);
    };
    auto isUField = [](const std::string& cn) {
        return cn == "Function" || (cn.size() > 8 && cn.compare(cn.size() - 8, 8, "Property") == 0);
    };
    const int32_t count = Aura::GetCount();
    int sampled = 0;
    for (int32_t i = 0; i < count && sampled < 64; ++i) {
        const uintptr_t obj = Aura::GetByIndex(i);
        if (!obj) continue;
        const std::string cn = classNameOf(obj);
        if (cn == "Function" || !isUField(cn)) continue;   // a property instance starts the chain
        ++sampled;
        int hops[8] = {};
        for (int k = 0; k < n; ++k) {
            uintptr_t cur = obj;
            for (int h = 0; h < 4; ++h) {
                uintptr_t nxt = 0;
                if (!Macht::ReadSafe(cur + offs[k], nxt) || !nxt || nxt == cur
                    || !Grimoire::IsUserspacePointer(nxt) || !isUField(classNameOf(nxt))) break;
                ++hops[k];
                cur = nxt;
            }
        }
        const int picked = DynOff::PickUFieldNextOffset(offs, hops, n);
        if (picked > 0) {
            Sein::Info("DYNO", "ValidateAndFixOffsets: UField::Next at +0x%02X (UProperty mode, probed on a property "
                       "chain; the guess was +0x%02X)", picked, guess);
            return picked;
        }
    }
    return -1;
}

// ─────────────────────────────────────────────────────────────────────────────
// DetectCasePreservingName — Measure FName size from UObject layout.
//
// Strategy (from Dumper-7 InitFNameSettings):
//   Pick any UObject* from GObjects. Read the pointer at +0x20 (candidate Outer).
//   If it's a valid pointer, FName is 8 bytes (standard), Outer=0x20.
//   If not, try +0x28. If THAT is a valid pointer (or null for Package),
//   the Name->Outer SLOT is 0x10 (CasePreservingName), Outer=0x28. sizeof(FName) is 0xC;
//   the extra 4 bytes are the 8-alignment padding in front of OuterPrivate, not part of FName.
//
// Also checks: if the int32 at UObject::Name (+0x18) repeats at +0x1C (UE4 / 5.0) or at +0x20
// (5.1+, where DisplayIndex follows Number), it's likely ComparisonIndex == DisplayIndex,
// confirming CPN. The same repeat then says where FName::Number sits (DynOff::FNAME_NUMBER).
// ─────────────────────────────────────────────────────────────────────────────
static void DetectCasePreservingName() {
    Sein::Info("DYNO", "DetectCasePreservingName: Probing UObject layout...");

    // Collect a few UObjects to test consensus
    int voteStandard = 0, voteCPN = 0;
    int tested = 0;

    int32_t count = Aura::GetCount();
    for (int32_t i = 1; i < count && tested < 20; ++i) {
        uintptr_t obj = Aura::GetByIndex(i);
        if (!obj) continue;

        // Read Class at +0x10 to confirm this is a valid UObject
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;
        if (!Grimoire::IsUserspacePointer(cls)) continue;

        // Read candidate Outer at standard offset 0x20
        uintptr_t outerAt20 = 0;
        Macht::ReadSafe(obj + 0x20, outerAt20);

        // Read candidate Outer at CPN offset 0x28
        uintptr_t outerAt28 = 0;
        Macht::ReadSafe(obj + 0x28, outerAt28);

        // A valid Outer is either null (Package-level objects) or a plausible user-space pointer.
        // Also: Outer must be a UObject, so its Class at +0x10 should be a valid pointer too.
        auto isValidOuter = [](uintptr_t val) -> bool {
            if (val == 0) return true; // null = root package
            if (!Grimoire::IsUserspacePointer(val)) return false;
            uintptr_t outerCls = 0;
            if (!Macht::ReadSafe(val + Grimoire::OFF_UOBJECT_CLASS, outerCls)) return false;
            return outerCls > Grimoire::PTR_USERSPACE_MIN && outerCls < Grimoire::PTR_USERSPACE_MAX;
        };

        bool at20valid = isValidOuter(outerAt20);
        bool at28valid = isValidOuter(outerAt28);

        // If +0x20 is valid and +0x28 is NOT a valid UObject pointer → standard
        // If +0x20 is NOT valid and +0x28 IS valid → CPN
        // If both valid, check ComparisonIndex vs DisplayIndex
        if (at20valid && !at28valid) {
            ++voteStandard;
        } else if (!at20valid && at28valid) {
            ++voteCPN;
        } else if (at20valid && at28valid) {
            // Ambiguous — check if CompIdx == DispIdx (CPN signature)
            // [VND583-07] The DisplayIndex is at +0x1C on UE4 / 5.0 but at +0x20 on 5.1+, where it
            // follows Number; checking +0x1C alone voted a 5.1+ case-preserving object "standard".
            uint32_t compIdx = 0, dispAt1C = 0, dispAt20 = 0;
            Macht::ReadSafe(obj + 0x18, compIdx);
            Macht::ReadSafe(obj + 0x1C, dispAt1C);
            Macht::ReadSafe(obj + 0x20, dispAt20);
            if ((compIdx == dispAt1C || compIdx == dispAt20) && compIdx > 0 && compIdx < 0x00FFFFFF) {
                ++voteCPN;
            } else {
                ++voteStandard;
            }
        }
        ++tested;
    }

    Sein::Info("DYNO", "DetectCasePreservingName: votes standard=%d, CPN=%d (tested %d objects)",
             voteStandard, voteCPN, tested);

    if (voteCPN > voteStandard) {
        DynOff::bCasePreservingName = true;
        DynOff::UOBJECT_OUTER = 0x28;
        Sein::Info("DYNO", "DetectCasePreservingName: CPN ACTIVE — UObject::Outer = +0x28");
    } else {
        DynOff::bCasePreservingName = false;
        DynOff::UOBJECT_OUTER = 0x20;
        Sein::Info("DYNO", "DetectCasePreservingName: Standard FName — UObject::Outer = +0x20");
    }

    // [VND583-07] Where FName::Number sits -- see DynOff::FNAME_NUMBER. Only a case-preserving
    // build has a DisplayIndex to find; a standard one resets to +4 (a re-detection must not keep a stale +8).
    int displayAt4 = 0, displayAt8 = 0;
    if (DynOff::bCasePreservingName) {
        for (int32_t i = 1, seen = 0; i < count && seen < 200; ++i) {
            uintptr_t obj = Aura::GetByIndex(i);
            if (!obj) continue;
            uint32_t n0 = 0, n4 = 0, n8 = 0;
            if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, n0) || n0 == 0) continue;
            if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME + 4, n4)
                || !Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME + 8, n8)) continue;
            ++seen;
            if (n4 == n0 && n8 != n0)      ++displayAt4;
            else if (n8 == n0 && n4 != n0) ++displayAt8;
        }
    }
    DynOff::FNAME_NUMBER = DynOff::PickFNameNumberOffset(DynOff::bCasePreservingName, displayAt4, displayAt8);
    if (DynOff::bCasePreservingName)
        Sein::Info("DYNO", "DetectCasePreservingName: DisplayIndex at NamePrivate+4 on %d object(s), +8 on %d "
                   "-> FName::Number at +%d (%s)", displayAt4, displayAt8, DynOff::FNAME_NUMBER,
                   DynOff::FNAME_NUMBER == 8 ? "UE4 / 5.0 order" : "UE 5.1+ order");
}

// ─────────────────────────────────────────────────────────────────────────────
// DetectUPropertyMode — Determine if this is a UE4 <4.25 game using UProperty
// (UObject-derived properties in Children chain) vs FProperty (FField-based).
//
// Primary: Use the detected UE version number (>= 425 means FProperty).
// Fallback (version unknown): Search for actual UProperty *instances* in GObjects.
//   In UE4 <4.25, property instances (e.g., "Owner" with class "ObjectProperty")
//   are UObject-derived and registered in GObjects.
//   In UE4.25+/UE5, property instances are FField-based and NOT in GObjects
//   (even though the UClass "ObjectProperty" still exists for reflection).
// ─────────────────────────────────────────────────────────────────────────────
static void DetectUPropertyMode(uint32_t ueVersion) {
    Sein::Info("DYNO", "DetectUPropertyMode: Checking for UProperty vs FProperty (UE version=%u)...", ueVersion);

    // Primary: version-based detection (most reliable)
    if (ueVersion >= 425) {
        // UE4.25 introduced FProperty/FField; all UE5 versions use it
        DynOff::bUseFProperty = true;
        Sein::Info("DYNO", "DetectUPropertyMode: FProperty mode (UE version %u >= 425)", ueVersion);
        return;
    }

    if (ueVersion > 0 && ueVersion < 425) {
        // Confirmed UE4 <4.25 — uses UProperty
        DynOff::bUseFProperty = false;
        DynOff::UFIELD_NEXT = DynOff::bCasePreservingName ? 0x30 : 0x28;
        Sein::Info("DYNO", "DetectUPropertyMode: UProperty mode (UE version %u < 425), UField::Next = +0x%02X",
                 ueVersion, DynOff::UFIELD_NEXT);
        return;
    }

    // Fallback: UE version unknown (0) — heuristic detection via GObjects.
    // Search for actual property *instances* whose class name ends with "Property".
    // In UE4 <4.25: objects like "Owner" (class=ObjectProperty) exist in GObjects.
    // In UE5: only the UClass definition "ObjectProperty" exists (class=Class), not instances.
    Sein::Info("DYNO", "DetectUPropertyMode: Version unknown — using heuristic GObjects scan");

    bool foundPropertyInstance = false;
    int32_t count = Aura::GetCount();

    for (int32_t i = 0; i < count && i < 50000; ++i) {
        uintptr_t obj = Aura::GetByIndex(i);
        if (!obj) continue;

        // Read this object's class
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        // Get the class name
        uint32_t clsNameIdx = 0;
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;
        std::string clsName = Serie::GetString(clsNameIdx);

        // Skip "Class" — we don't want the UClass definition, we want instances
        if (clsName == "Class" || clsName == "ScriptStruct" || clsName == "Package" ||
            clsName == "Function" || clsName == "Enum") continue;

        // Check if class name ends with "Property" (e.g., "ObjectProperty", "IntProperty")
        if (clsName.size() > 8 && clsName.substr(clsName.size() - 8) == "Property") {
            // This is a UProperty instance — confirms UE4 <4.25 mode
            uint32_t objNameIdx = 0;
            Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, objNameIdx);
            std::string objName = Serie::GetString(objNameIdx);
            foundPropertyInstance = true;
            Sein::Info("DYNO", "DetectUPropertyMode: Found UProperty instance '%s' (class=%s) at 0x%llX",
                     objName.c_str(), clsName.c_str(), (unsigned long long)obj);
            break;
        }
    }

    if (foundPropertyInstance) {
        DynOff::bUseFProperty = false;
        DynOff::UFIELD_NEXT = DynOff::bCasePreservingName ? 0x30 : 0x28;
        Sein::Info("DYNO", "DetectUPropertyMode: UProperty mode (heuristic), UField::Next = +0x%02X",
                 DynOff::UFIELD_NEXT);
    } else {
        DynOff::bUseFProperty = true;
        Sein::Info("DYNO", "DetectUPropertyMode: FProperty mode (no UProperty instances found in GObjects)");
    }
}

// A give-up: DynOff is SETTLED (probeRan, which the &GEngine gates key on) but NOT measured, and says why.
// [W5-OFFSETS-UNMEASURED] validated=false is stored EXPLICITLY, never left to the flag's initial false: a re-init that
// gives up after a validated run would otherwise keep the old TRUE beside this very reason.
static bool PublishOffsetsGiveUp(const char* reason) {
    DynOff::g_offsetsFallbackReason = reason;
    DynOff::bOffsetsValidated.store(false, std::memory_order_release);
    DynOff::bOffsetsProbeRan.store(true, std::memory_order_release);
    return false;
}

bool ValidateAndFixOffsets(uint32_t ueVersion) {
    // [DYNOFF-LATCH-STALE] On the way out, a give-up included: what was cached while this ran was read through offsets
    // it was still deriving (DynOff::RetireFamilyEpoch says why a family that did not move needs it too).
    struct RetireOnExit { ~RetireOnExit() { DynOff::RetireFamilyEpoch(); } } retireOnExit;
    Sein::Info("DYNO", "ValidateAndFixOffsets: Starting dynamic offset detection...");

    // Step 1: Detect CasePreservingName by probing UObject layout
    DetectCasePreservingName();

    // Step 2: Detect UE4 UProperty vs FProperty mode
    DetectUPropertyMode(ueVersion);

    // Step 2.5: Set version-based defaults BEFORE probing (so if probing fails, we have sane values)
    // These serve as the fallback if Guid/Vector structs can't be found.
    DynOff::UPROPERTY_SUBCLASS_START = 0;   // none derived yet: a re-run must not keep the last run's
    DynOff::bPropsSizeLicensee = false;     // likewise: only this run's PropertiesSize measurement may set it
    if (DynOff::bUseFProperty) {
        if (ueVersion >= 501 || ueVersion == 0) {
            // [VND583-09] UE 5.3+ uses FFieldVariant=0x08 (smaller): Next=0x18, Name=0x20, Offset=0x44.
            // Also applied for an unknown version, since most modern UE5 games are 5.3+.
            // UE 5.0-5.2 use FFieldVariant=0x10 (union + bool bIsUObject): Next=0x20, Name=0x28,
            // Offset=0x4C -- Grimoire's defaults, so they are left alone. The shrink is 5.3.0, not
            // 5.1.1 (DynOff::UsesSmallFFieldVariantDefault has the source citations); probing corrects either.
            if (DynOff::UsesSmallFFieldVariantDefault(ueVersion)) {
                DynOff::FFIELD_NEXT        = 0x18;
                DynOff::FFIELD_NAME        = 0x20;
                DynOff::FPROPERTY_ELEMSIZE = 0x34;
                DynOff::FPROPERTY_FLAGS    = 0x38;
                DynOff::FPROPERTY_OFFSET   = 0x44;
                // All FIVE members of the sizeof(FProperty) family, never a subset: setting
                // only some leaves a SPLIT family that any "keeping defaults" exit path then
                // ships for the whole session.
                DynOff::ApplyPropertyFamily(DynOff::PropertyFamilyFor(DynOff::FPROPERTY_OFFSET,
                                                                      DynOff::bCasePreservingName));   // [VND583-11]
                Sein::Info("DYNO", "ValidateAndFixOffsets: Set UE5.3+ defaults (FFieldVariant=0x08)");
                // UE5.3+ uses tagged FFieldVariant: LSB=1 means UObject, LSB=0 means FField
                if (ueVersion >= 503) {
                    DynOff::bTaggedFFieldVariant = true;
                    Sein::Info("DYNO", "ValidateAndFixOffsets: UE5.3+ tagged FFieldVariant enabled");
                }
            }
            // UE 5.0-5.2 keep the larger layout's defaults; probing measures the real one.
        }
    } else if (DynOff::UPropertyHasDefaultFamily(ueVersion)) {
        // [UPROP-SUBCLASS-SLOT] A UProperty engine's default family, so a give-up exit below ships the UProperty
        // subclass start rather than the FProperty default (DynOff::UPropertyDefaultFamily says which versions).
        DynOff::ApplyPropertyFamily(DynOff::UPropertyDefaultFamily(ueVersion, DynOff::bCasePreservingName));
        DynOff::UPROPERTY_SUBCLASS_START = DynOff::FSTRUCTPROP_STRUCT;
    } else {
        // Below 4.18 (4.11-4.17 in the supported range): no default family, because the untouched one IS their stock
        // start (UPropertyHasDefaultFamily).
        // Record it all the same, or a give-up leaves the readers outside the family on the version formula over the
        // 4.18+ Offset_Internal default -- 0x6C against this 0x78.
        DynOff::UPROPERTY_SUBCLASS_START = DynOff::FSTRUCTPROP_STRUCT;
    }
    if (!DynOff::bUseFProperty) {
        // [UE4-USTRUCT-GIVEUP-STATS] The head follows UField::Next, so measure Next first: DetectUPropertyMode's guess
        // cannot see a STATS build's TStatId. A failed probe keeps the guess, as before.
        const int probedNext = ProbeUFieldNextUProperty();
        if (probedNext > 0) DynOff::UFIELD_NEXT = probedNext;
        // [UE4-USTRUCT-GIVEUP] The UStruct head of THIS version, so a give-up exit below ships it rather than 4.25's
        // (DynOff::UPropertyUStructHeadFor has the measurements). A Children found below re-derives all four.
        DynOff::ApplyUStructHead(DynOff::UPropertyUStructHeadFor(DynOff::UFIELD_NEXT, ueVersion));
    }

    // Step 3: Find "Guid" or "Vector" struct for probing
    uintptr_t guidStruct = FindStructByName("Guid");
    uintptr_t vectorStruct = FindStructByName("Vector");

    if (!guidStruct && !vectorStruct) {
        Sein::Warn("DYNO", "ValidateAndFixOffsets: Cannot find Guid or Vector struct — trying heuristic fallback");

        // ═══════════════════════════════════════════════════════════════════
        // Heuristic fallback (no Guid/Vector struct to probe against)
        //
        // Two-phase approach:
        //   Phase A: Probe USTRUCT_CHILDPROPS — the default (0x50) may be wrong
        //            for newer UE versions (e.g. UE 5.7 may have shifted UStruct layout).
        //            Scans multiple candidate offsets on GObjects classes to find which
        //            one leads to valid FField chains with resolvable "Property" type names.
        //   Phase B: Probe FPROPERTY_OFFSET — find Offset_Internal within FProperty
        //            by checking for strictly increasing sequences bounded by PropertiesSize.
        // ═══════════════════════════════════════════════════════════════════
        if (DynOff::bUseFProperty) {

            // ── Phase A: Detect USTRUCT_CHILDPROPS ──────────────────────────
            // For each candidate offset (0x48 to 0x68, step 8), check if reading
            // a pointer from GObjects UClass/UStruct objects leads to valid FField
            // chains whose FFieldClass resolves to a name containing "Property".
            Sein::Info("DYNO", "Phase A: Probing USTRUCT_CHILDPROPS...");

            int bestChildPropsOff = -1;
            int bestChildPropsScore = 0;

            for (int cpOff = 0x40; cpOff <= 0x70; cpOff += 8) {
                int score = 0;
                int tested = 0;
                int objLimit = (std::min)(Aura::GetCount(), 80000);
                for (int32_t i = 0; i < objLimit && tested < 30; ++i) {
                    uintptr_t obj = Aura::GetByIndex(i);
                    if (!obj) continue;

                    uintptr_t cp = 0;
                    if (!Macht::ReadSafe(obj + cpOff, cp) || !cp) continue;
                    cp = DynOff::StripFFieldTag(cp);
                    if (!Grimoire::IsUserspacePointer(cp)) continue;

                    // Check FFieldClass* at first FField
                    uintptr_t fc = 0;
                    if (!Macht::ReadSafe(cp + DynOff::FFIELD_CLASS, fc) || !fc) continue;
                    if (!Grimoire::IsUserspacePointer(fc)) continue;

                    // Resolve FFieldClass name — must contain "Property"
                    uint32_t fcNameIdx = 0;
                    if (!Macht::ReadSafe(fc + DynOff::FFIELDCLASS_NAME, fcNameIdx)) continue;
                    std::string fcName = Serie::GetString(fcNameIdx);
                    if (fcName.find("Property") == std::string::npos) continue;

                    // Validate chain has 2+ entries with valid Next pointers
                    uintptr_t next = 0;
                    if (!Macht::ReadSafe(cp + DynOff::FFIELD_NEXT, next)) continue;
                    next = DynOff::StripFFieldTag(next);
                    if (next && next > Grimoire::PTR_USERSPACE_MIN && next < Grimoire::PTR_USERSPACE_MAX) {
                        // Second entry also has valid FFieldClass with "Property"?
                        uintptr_t fc2 = 0;
                        if (Macht::ReadSafe(next + DynOff::FFIELD_CLASS, fc2) && fc2 > 0x10000) {
                            uint32_t fc2Idx = 0;
                            if (Macht::ReadSafe(fc2 + DynOff::FFIELDCLASS_NAME, fc2Idx)) {
                                std::string fc2Name = Serie::GetString(fc2Idx);
                                if (fc2Name.find("Property") != std::string::npos) {
                                    score += 2; // Strong match: 2-entry chain with Property types
                                }
                            }
                        }
                    }
                    ++score;
                    ++tested;
                }

                Sein::Info("DYNO", "  CHILDPROPS probe +0x%02X: score=%d (tested %d objects)", cpOff, score, tested);

                if (score > bestChildPropsScore) {
                    bestChildPropsScore = score;
                    bestChildPropsOff = cpOff;
                }
            }

            if (bestChildPropsOff >= 0 && bestChildPropsOff != DynOff::USTRUCT_CHILDPROPS) {
                int oldCP = DynOff::USTRUCT_CHILDPROPS;
                DynOff::USTRUCT_CHILDPROPS = bestChildPropsOff;
                // Derive related UStruct offsets (relative positions are stable across UE versions)
                DynOff::USTRUCT_CHILDREN  = bestChildPropsOff - 0x08;
                DynOff::USTRUCT_SUPER     = bestChildPropsOff - 0x10;
                DynOff::USTRUCT_PROPSSIZE = bestChildPropsOff + 0x08;
                Sein::Info("DYNO", "Phase A: USTRUCT_CHILDPROPS changed 0x%02X -> 0x%02X "
                    "(score=%d, Super=0x%02X, PropsSize=0x%02X)",
                    oldCP, bestChildPropsOff, bestChildPropsScore,
                    DynOff::USTRUCT_SUPER, DynOff::USTRUCT_PROPSSIZE);
            } else if (bestChildPropsOff >= 0) {
                Sein::Info("DYNO", "Phase A: USTRUCT_CHILDPROPS confirmed at 0x%02X (score=%d)",
                    DynOff::USTRUCT_CHILDPROPS, bestChildPropsScore);
            } else {
                Sein::Warn("DYNO", "Phase A: No valid CHILDPROPS offset found, keeping default 0x%02X",
                    DynOff::USTRUCT_CHILDPROPS);
            }

            // ── Phase B: Detect FPROPERTY_OFFSET ────────────────────────────
            // Now that USTRUCT_CHILDPROPS is (hopefully) correct, collect FField
            // chain addresses from multiple classes and probe for Offset_Internal.
            Sein::Info("DYNO", "Phase B: Probing FPROPERTY_OFFSET...");

            // Helper: infer natural alignment from FFieldClass type name.
            // Pointers/containers = 8, int/float = 4, short = 2, bool/byte = 1.
            // Returns 0 for unknown types (no alignment penalty applied).
            auto GetNaturalAlignment = [](uintptr_t ffieldAddr) -> int {
                uintptr_t fc = 0;
                if (!Macht::ReadSafe(ffieldAddr + DynOff::FFIELD_CLASS, fc) || !fc) return 0;
                if (!Grimoire::IsUserspacePointer(fc)) return 0;
                uint32_t nameIdx = 0;
                if (!Macht::ReadSafe(fc + DynOff::FFIELDCLASS_NAME, nameIdx)) return 0;
                std::string tn = Serie::GetString(nameIdx);
                if (tn.empty()) return 0;

                // 8-byte: all pointer/container/64-bit types
                if (tn.find("ObjectProperty") != std::string::npos ||
                    tn.find("ClassProperty")  != std::string::npos ||
                    tn == "ArrayProperty" || tn == "MapProperty" || tn == "SetProperty" ||
                    tn == "NameProperty"  || tn == "StrProperty"  || tn == "TextProperty" ||
                    tn == "Utf8StrProperty" || tn == "AnsiStrProperty" ||   // [VND9-04] FString's template
                    tn == "Int64Property" || tn == "UInt64Property" || tn == "DoubleProperty" ||
                    tn == "DelegateProperty" || tn == "MulticastDelegateProperty" ||
                    tn == "MulticastInlineDelegateProperty" || tn == "MulticastSparseDelegateProperty" ||
                    tn == "WeakObjectProperty"  || tn == "LazyObjectProperty" ||
                    tn == "SoftObjectProperty"  || tn == "SoftClassProperty" ||
                    tn == "InterfaceProperty" ||
                    // [UE51-CLASSPTRPROP] UE 5.0 / 5.1's TObjectPtr<UClass> property. This probe reads the raw
                    // FFieldClass name, not Ubel::GetFieldTypeName's alias, and "ClassPtrProperty" does not contain
                    // "ClassProperty".
                    tn == "ClassPtrProperty")
                    return 8;
                // 4-byte: int/uint32/float/enum
                if (tn == "IntProperty" || tn == "UInt32Property" || tn == "FloatProperty" ||
                    tn == "EnumProperty")
                    return 4;
                // 2-byte: short
                if (tn == "UInt16Property" || tn == "Int16Property")
                    return 2;
                // 1-byte: bool/byte
                if (tn == "BoolProperty" || tn == "ByteProperty" || tn == "Int8Property")
                    return 1;
                return 0;
            };

            // [VND13-B2] The ElementSize a property's type fixes, for reading the ElementSize slot back; 0 when the type
            // does not fix one. Unlike the alignment above: a container is 8-aligned but larger, an enum property takes
            // its underlying type's size, and a bool's is its field's.
            auto ScalarElementSize = [](uintptr_t ffieldAddr) -> int {
                uintptr_t fc = 0;
                if (!Macht::ReadSafe(ffieldAddr + DynOff::FFIELD_CLASS, fc) || !Grimoire::IsUserspacePointer(fc))
                    return 0;
                uint32_t nameIdx = 0;
                if (!Macht::ReadSafe(fc + DynOff::FFIELDCLASS_NAME, nameIdx)) return 0;
                const std::string tn = Serie::GetString(nameIdx);
                if (tn == "Int64Property" || tn == "UInt64Property" || tn == "DoubleProperty") return 8;
                if (tn == "IntProperty" || tn == "UInt32Property" || tn == "FloatProperty") return 4;
                if (tn == "Int16Property" || tn == "UInt16Property") return 2;
                if (tn == "Int8Property" || tn == "ByteProperty") return 1;
                return 0;
            };

            struct FallbackCandidate {
                uintptr_t classAddr;
                uintptr_t fAddrs[8];
                int       nFields;
                int32_t   propsSize;
            };
            FallbackCandidate candidates[5] = {};
            int nCandidates = 0;

            int limit = (std::min)(Aura::GetCount(), 100000);
            for (int32_t i = 0; i < limit && nCandidates < 5; ++i) {
                uintptr_t obj = Aura::GetByIndex(i);
                if (!obj) continue;

                uintptr_t cp = 0;
                if (!Macht::ReadSafe(obj + DynOff::USTRUCT_CHILDPROPS, cp) || !cp) continue;
                cp = DynOff::StripFFieldTag(cp);
                if (!Grimoire::IsUserspacePointer(cp)) continue;

                uintptr_t fc = 0;
                if (!Macht::ReadSafe(cp + DynOff::FFIELD_CLASS, fc) || !fc) continue;
                if (!Grimoire::IsUserspacePointer(fc)) continue;

                auto& c = candidates[nCandidates];
                c.classAddr = obj;
                c.nFields = 0;

                uintptr_t cur = cp;
                while (cur && c.nFields < 8) {
                    c.fAddrs[c.nFields++] = cur;
                    uintptr_t next = 0;
                    if (!Macht::ReadSafe(cur + DynOff::FFIELD_NEXT, next)) break;
                    cur = DynOff::StripFFieldTag(next);
                }
                if (c.nFields < 4) continue;

                int32_t ps = 0;
                Macht::ReadSafe(obj + DynOff::USTRUCT_PROPSSIZE, ps);
                if (ps <= 0 || ps > Grimoire::SANITY_MAX_STRUCT_BYTES) continue;
                c.propsSize = ps;

                uint32_t nameIdx = 0;
                std::string className;
                if (Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, nameIdx))
                    className = Serie::GetString(nameIdx);
                Sein::Info("DYNO", "  Phase B candidate[%d]: '%s' at 0x%llX, fields=%d, propsSize=%d",
                    nCandidates, className.c_str(), (unsigned long long)obj, c.nFields, ps);

                ++nCandidates;
            }

            if (nCandidates > 0) {
                int bestProbe = -1;
                int bestScore = 0;

                for (int probe = 0x30; probe <= 0x78; probe += 4) {
                    int totalScore = 0;
                    int classesValid = 0;

                    for (int ci = 0; ci < nCandidates; ++ci) {
                        auto& c = candidates[ci];
                        int score = 0;
                        int32_t prevOff = -1;
                        int32_t firstOff = -1;
                        bool valid = true;
                        bool hasStrictIncrease = false;

                        for (int i = 0; i < c.nFields && valid; ++i) {
                            int32_t off = -1;
                            if (!Macht::ReadSafe(c.fAddrs[i] + probe, off)) { valid = false; break; }
                            if (off < 0 || off >= c.propsSize)            { valid = false; break; }
                            if (prevOff >= 0 && off < prevOff)            { valid = false; break; }
                            if (i == 0) firstOff = off;
                            if (off > prevOff) hasStrictIncrease = true;
                            if (off >= prevOff) ++score;
                            prevOff = off;

                            // Alignment bonus/penalty: reward correctly aligned offsets
                            int align = GetNaturalAlignment(c.fAddrs[i]);
                            if (align > 0 && (off % align) == 0)         score += 2;
                            else if (align >= 4 && (off % align) != 0)   score -= 1;
                        }

                        // Validation: require strict increase AND first offset >= 0x20
                        // (real FProperty::Offset_Internal is always >= UObject header size)
                        if (valid && hasStrictIncrease && firstOff >= 0x20) {
                            totalScore += score;
                            ++classesValid;
                        }
                    }

                    if (classesValid > 0) {
                        Sein::Debug("DYNO", "  probe +0x%02X: validClasses=%d, totalScore=%d",
                            probe, classesValid, totalScore);
                    }

                    if (classesValid > 0 && totalScore > bestScore) {
                        bestScore = totalScore;
                        bestProbe = probe;
                    }
                }

                if (bestProbe >= 0 && bestProbe != DynOff::FPROPERTY_OFFSET) {
                    Sein::Info("DYNO", "Phase B: FPROPERTY_OFFSET changed 0x%02X -> 0x%02X (score=%d)",
                        DynOff::FPROPERTY_OFFSET, bestProbe, bestScore);
                    DynOff::FPROPERTY_OFFSET = bestProbe;
                    // [VND13-B2] PropertyFlags always follows ElementSize, but Offset_Internal is not always 0x10 past
                    // it: a licensee can insert after the flags (Titan Quest 2). Read the two readings back on the
                    // fields whose type fixes their size, ArrayDim 1 before it; the stock one stands unless the other
                    // is seen on more fields, which also covers a run with no such field.
                    auto elemVotes = [&](int elemOff) {
                        int votes = 0;
                        for (int ci = 0; ci < nCandidates; ++ci) {
                            for (int i = 0; i < candidates[ci].nFields; ++i) {
                                const uintptr_t f = candidates[ci].fAddrs[i];
                                const int size = ScalarElementSize(f);
                                if (!size) continue;
                                int32_t dim = 0, elem = 0;
                                if (Macht::ReadSafe(f + elemOff - 4, dim) && Macht::ReadSafe(f + elemOff, elem)
                                    && dim == 1 && elem == size)
                                    ++votes;
                            }
                        }
                        return votes;
                    };
                    const int stockVotes = elemVotes(bestProbe - 0x10);
                    const int insertVotes = elemVotes(bestProbe - 0x14);
                    const int elemOff = (insertVotes >= 2 && insertVotes > stockVotes) ? bestProbe - 0x14
                                                                                       : bestProbe - 0x10;
                    Sein::Info("DYNO", "Phase B: ElementSize at 0x%02X (read back on %d field(s) at 0x%02X, %d at 0x%02X)",
                        elemOff, stockVotes, bestProbe - 0x10, insertVotes, bestProbe - 0x14);
                    DynOff::FPROPERTY_ELEMSIZE = elemOff;
                    DynOff::FPROPERTY_FLAGS    = elemOff + 4;
                    // Another writer of the same family: one expression, so it and Step 2.5 cannot
                    // drift apart.
                    DynOff::ApplyPropertyFamily(DynOff::PropertyFamilyFor(bestProbe, DynOff::bCasePreservingName));   // [VND583-11]
                } else if (bestProbe >= 0) {
                    Sein::Info("DYNO", "Phase B: Confirmed default FPROPERTY_OFFSET=0x%02X", DynOff::FPROPERTY_OFFSET);
                } else {
                    Sein::Warn("DYNO", "Phase B: No valid FPROPERTY_OFFSET found — dumping raw probe data");
                    if (nCandidates > 0) {
                        auto& c = candidates[0];
                        for (int probe = 0x30; probe <= 0x78; probe += 4) {
                            char buf[256];
                            int pos = snprintf(buf, sizeof(buf), "  raw +0x%02X:", probe);
                            for (int i = 0; i < c.nFields && i < 6; ++i) {
                                int32_t val = 0;
                                Macht::ReadSafe(c.fAddrs[i] + probe, val);
                                pos += snprintf(buf + pos, sizeof(buf) - pos, " %d", val);
                            }
                            Sein::Debug("DYNO", "%s", buf);
                        }
                    }
                }
            } else {
                Sein::Warn("DYNO", "Phase B: No class with 4+ fields found for FPROPERTY_OFFSET probing");
            }

            // [VND13-B3] What the main path derives from the head, derived here too: a head Phase A moved takes Script
            // and UField::Next with it, and the give-up below returns before the main path would set them.
            DynOff::USTRUCT_SCRIPT = DynOff::USTRUCT_PROPSSIZE + 0x08;
            const int ufieldNext = ProbeUFieldNextFProperty();
            if (ufieldNext > 0) {
                DynOff::UFIELD_NEXT = ufieldNext;
            } else {
                Sein::Warn("DYNO", "Heuristic fallback: UField::Next could not be measured -- keeping +0x%02X",
                           DynOff::UFIELD_NEXT);
            }
        }

        // Log final offset state
        Sein::Info("DYNO", "Heuristic final: USTRUCT_SUPER=0x%02X CHILDPROPS=0x%02X PROPSSIZE=0x%02X SCRIPT=0x%02X "
            "UFIELD_NEXT=0x%02X FFIELD_NEXT=0x%02X FFIELD_NAME=0x%02X FPROPERTY_OFFSET=0x%02X",
            DynOff::USTRUCT_SUPER, DynOff::USTRUCT_CHILDPROPS, DynOff::USTRUCT_PROPSSIZE, DynOff::USTRUCT_SCRIPT,
            DynOff::UFIELD_NEXT, DynOff::FFIELD_NEXT, DynOff::FFIELD_NAME, DynOff::FPROPERTY_OFFSET);

        // The probe RAN but gave up — DynOff holds unmeasured defaults. Say so, so the
        // summary cannot claim validated=yes.
        return PublishOffsetsGiveUp("no-guid-or-vector-struct");
    }

    uintptr_t testStruct = guidStruct ? guidStruct : vectorStruct;
    const char* testName = guidStruct ? "Guid" : "Vector";

    // Expected field names for each struct
    // Guid:   A, B, C, D  (offsets: 0, 4, 8, 12)
    // Vector: X, Y, Z     (offsets: 0, 4, 8) — but may be float/double
    const char* expectedFirst  = guidStruct ? "A" : "X";
    const char* expectedSecond = guidStruct ? "B" : "Y";
    int expectedElemSize     = 4;

    Sein::Info("DYNO", "ValidateAndFixOffsets: Using struct '%s' at 0x%llX", testName, (unsigned long long)testStruct);

    // Step 4: Find ChildProperties (or Children for UE4 UProperty mode)
    uintptr_t childProps = 0;
    int childPropsOff = -1;

    // For UE4 UProperty mode, the chain is in UStruct::Children and items are UObject-derived.
    // For FProperty mode, the chain is in UStruct::ChildProperties and items are FField-based.

    // Probe offsets 0x38..0x80 in 8-byte steps for a valid chain head pointer
    for (int off = 0x38; off <= 0x80; off += 8) {
        uintptr_t ptr = 0;
        if (!Macht::ReadSafe(testStruct + off, ptr) || !ptr) continue;

        // Basic pointer validity: must be in user space
        if (!Grimoire::IsUserspacePointer(ptr)) continue;

        if (DynOff::bUseFProperty) {
            // FProperty mode: check if this pointer has an FFieldClass* at +0x08
            uintptr_t fieldClass = 0;
            if (!Macht::ReadSafe(ptr + DynOff::FFIELD_CLASS, fieldClass) || !fieldClass) continue;
            if (!Grimoire::IsUserspacePointer(fieldClass)) continue;

            // The FFieldClass should have an FName that resolves to a *Property type name.
            //
            // This read is ALSO where FFIELDCLASS_NAME gets decided, and it has to be:
            // UE 5.8 made ~FFieldClass() virtual, putting a vfptr at +0x00 and moving Name
            // to +0x08 (see the DynOff::FFIELDCLASS_NAME comment). Since this very loop is
            // what discovers ChildProperties, a later phase cannot fix it — a wrong name
            // offset here means NO candidate matches at ANY probed struct offset, the whole
            // validation gives up on defaults, and the walker then types every property as
            // Scalar. Hence the joint probe.
            const int fcNameOff = DynOff::PickFFieldClassNameOffset(
                [&](int o) -> std::string {
                    uint32_t idx = 0;
                    if (!Macht::ReadSafe(fieldClass + o, idx)) return std::string();
                    return Serie::GetString(idx);
                });
            if (fcNameOff >= 0) {
                uint32_t fcNameIdx = 0;
                Macht::ReadSafe(fieldClass + fcNameOff, fcNameIdx);
                const std::string fcName = Serie::GetString(fcNameIdx);

                DynOff::FFIELDCLASS_NAME = fcNameOff;   // latch for every downstream reader
                childProps = ptr;
                childPropsOff = off;
                Sein::Info("DYNO", "ValidateAndFixOffsets: ChildProperties found at struct+0x%02X → 0x%llX (FFieldClass='%s', FFieldClass::Name=+0x%02X)",
                         off, (unsigned long long)ptr, fcName.c_str(), fcNameOff);
                break;
            }
        } else {
            // UProperty mode: items are UObjects. Check if Class at +0x10 resolves to a *Property class.
            uintptr_t cls = 0;
            if (!Macht::ReadSafe(ptr + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;
            if (!Grimoire::IsUserspacePointer(cls)) continue;

            uint32_t clsNameIdx = 0;
            if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;
            std::string clsName = Serie::GetString(clsNameIdx);
            if (clsName.find("Property") != std::string::npos) {
                childProps = ptr;
                childPropsOff = off;
                Sein::Info("DYNO", "ValidateAndFixOffsets: Children (UProperty) found at struct+0x%02X → 0x%llX (Class='%s')",
                         off, (unsigned long long)ptr, clsName.c_str());
                break;
            }
        }
    }

    if (!childProps && DynOff::bUseFProperty) {
        // FProperty scan failed. This could mean the game is actually UE4 pre-4.25
        // using UProperty (UObject-derived properties). Common when version is misdetected
        // (e.g., FF7R detected as UE5.04 but is actually UE4.18).
        // Retry with UProperty mode: look for UObject-derived properties in the chain.
        Sein::Warn("DYNO", "ValidateAndFixOffsets: FProperty scan failed on '%s', retrying as UProperty...", testName);

        // Expand probe range to include UE4 offsets (UStruct may start at +0x30)
        for (int off = 0x28; off <= 0x80; off += 8) {
            uintptr_t ptr = 0;
            if (!Macht::ReadSafe(testStruct + off, ptr) || !ptr) continue;
            if (!Grimoire::IsUserspacePointer(ptr)) continue;

            // UProperty mode: items are UObjects. Check if Class at +0x10 resolves to a *Property class.
            uintptr_t cls = 0;
            if (!Macht::ReadSafe(ptr + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;
            if (!Grimoire::IsUserspacePointer(cls)) continue;

            uint32_t clsNameIdx = 0;
            if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;
            std::string clsName = Serie::GetString(clsNameIdx);
            if (clsName.find("Property") != std::string::npos) {
                childProps = ptr;
                childPropsOff = off;
                DynOff::bUseFProperty = false;
                DynOff::bTaggedFFieldVariant = false;  // UE4 has no tagged FFieldVariant
                DynOff::UFIELD_NEXT = DynOff::bCasePreservingName ? 0x30 : 0x28;
                Sein::Info("DYNO", "ValidateAndFixOffsets: FALLBACK — UProperty mode detected. "
                         "Children at struct+0x%02X → 0x%llX (Class='%s')",
                         off, (unsigned long long)ptr, clsName.c_str());
                break;
            }
        }
    }

    if (!childProps && DynOff::bUseFProperty) {
        // [VND10-A1] A licensee FFieldClass layout, read only where every stock reading above found nothing, so a stock
        // engine never gets here with an answer to lose. A licensee offset is weaker evidence than a stock one, so a
        // second field of the chain must read as a *Property at the same offset: Next is untagged at whichever slot
        // holds it, and a tagged Owner (LSB set) is skipped.
        auto licenseeNameOff = [](uintptr_t field) -> int {
            uintptr_t fc = 0;
            if (!Macht::ReadSafe(field + DynOff::FFIELD_CLASS, fc) || !fc || !Grimoire::IsUserspacePointer(fc)) return -1;
            return DynOff::PickFFieldClassNameOffsetLicensee([&](int o) -> std::string {
                uint32_t idx = 0;
                if (!Macht::ReadSafe(fc + o, idx)) return std::string();
                return Serie::GetString(idx);
            });
        };
        for (int off = 0x38; off <= 0x80 && !childProps; off += 8) {
            uintptr_t ptr = 0;
            if (!Macht::ReadSafe(testStruct + off, ptr) || !ptr || !Grimoire::IsUserspacePointer(ptr)) continue;
            const int fcNameOff = licenseeNameOff(ptr);
            if (fcNameOff < 0) continue;
            int agreeingNext = -1;
            for (int nextOff : { 0x10, 0x18, 0x20 }) {
                uintptr_t second = 0;
                if (!Macht::ReadSafe(ptr + nextOff, second) || !second || (second & 1)) continue;
                if (!Grimoire::IsUserspacePointer(second) || second == ptr) continue;
                if (licenseeNameOff(second) == fcNameOff) { agreeingNext = nextOff; break; }
            }
            if (agreeingNext < 0) continue;
            DynOff::FFIELDCLASS_NAME = fcNameOff;
            childProps = ptr;
            childPropsOff = off;
            Sein::Info("DYNO", "ValidateAndFixOffsets: ChildProperties found at struct+0x%02X -> 0x%llX with a licensee "
                     "FFieldClass::Name at +0x%02X (a second field at FField+0x%02X agrees)",
                     off, (unsigned long long)ptr, fcNameOff, agreeingNext);
        }
    }

    if (!childProps) {
        Sein::Warn("DYNO", "ValidateAndFixOffsets: Cannot find ChildProperties in '%s', keeping defaults", testName);
        return PublishOffsetsGiveUp("childprops-probe-failed");
    }

    // Which probes below GAVE UP and kept an unmeasured default.
    //
    // Every "keeping default" branch from here on falls THROUGH to the success tail, so the
    // tail cannot store bOffsetsValidated = true unconditionally. Per Grimoire.h's contract
    // that flag means "the values were actually MEASURED": a run that could not find
    // FField::Next must not report validated=yes over a version guess — and Ubel.cpp
    // `WalkInstance` documents what a blind FPROPERTY_ELEMSIZE then costs downstream.
    //
    // A bitmask rather than a bool because the reason string has to name WHICH probe fell
    // back: a maintainer reading `validated=NO (DEFAULTS) reason=` needs to know where to look.
    enum : uint32_t {
        UNMEASURED_FFIELD_NAME    = 1u << 0,
        UNMEASURED_FFIELD_NEXT    = 1u << 1,
        UNMEASURED_PROP_OFFSET    = 1u << 2,
        UNMEASURED_PROP_ELEMSIZE  = 1u << 3,
    };
    uint32_t unmeasured = 0;

    // Update ChildProperties offset
    if (DynOff::bUseFProperty) {
        DynOff::USTRUCT_CHILDPROPS = childPropsOff;
    } else {
        // In UE4 UProperty mode, the chain is in Children
        DynOff::USTRUCT_CHILDREN = childPropsOff;
    }

    // Step 5: Find Name offset on the first chain item
    int nameOff = -1;

    if (DynOff::bUseFProperty) {
        // FProperty: Probe 4-byte aligned offsets from 0x18 to 0x48 on the first FField
        for (int off = 0x18; off <= 0x48; off += 4) {
            uint32_t nameIdx = 0;
            if (!Macht::ReadSafe(childProps + off, nameIdx)) continue;
            if (nameIdx == 0 || nameIdx > 0x00FFFFFF) continue;

            std::string name = Serie::GetString(nameIdx);
            if (ProbeNameIs(name, expectedFirst) || ProbeNameIs(name, expectedSecond)) {
                nameOff = off;
                Sein::Info("DYNO", "ValidateAndFixOffsets: FField::Name at FField+0x%02X (resolved='%s')",
                         off, name.c_str());
                break;
            }
        }

        if (nameOff < 0) {
            Sein::Warn("DYNO", "ValidateAndFixOffsets: Cannot find FField::Name, keeping default 0x%02X",
                     DynOff::FFIELD_NAME);
            unmeasured |= UNMEASURED_FFIELD_NAME;
        } else {
            DynOff::FFIELD_NAME = nameOff;
        }
    } else {
        // UProperty (UObject-derived): Name is at UObject::Name = 0x18 (always stable)
        nameOff = Grimoire::OFF_UOBJECT_NAME;
        Sein::Info("DYNO", "ValidateAndFixOffsets: UProperty::Name at UObject+0x%02X (standard)", nameOff);
    }

    // Step 6: Find Next offset on the chain
    int nextOff = -1;

    if (DynOff::bUseFProperty) {
        // FField::Next: Probe 8-byte aligned offsets 0x10..0x38
        for (int off = 0x10; off <= 0x38; off += 8) {
            if (off == DynOff::FFIELD_CLASS) continue; // Skip the Class pointer

            uintptr_t nextPtr = 0;
            if (!Macht::ReadSafe(childProps + off, nextPtr) || !nextPtr) continue;

            // UE5.3+: offset 0x10 is FFieldVariant Owner (tagged pointer).
            // If LSB is set, this is a UObject owner reference — skip it as Next candidate.
            if (DynOff::IsFFieldVariantUObject(nextPtr)) continue;
            nextPtr = DynOff::StripFFieldTag(nextPtr);

            if (!Grimoire::IsUserspacePointer(nextPtr)) continue;

            // Verify it looks like an FField: check FFieldClass at +0x08
            uintptr_t nextFieldClass = 0;
            if (!Macht::ReadSafe(nextPtr + DynOff::FFIELD_CLASS, nextFieldClass) || !nextFieldClass) continue;

            uint32_t fcNameIdx2 = 0;
            // Latched by the ChildProperties probe above (Step 4 runs before this) — a bare
            // +0 read here would break on UE 5.8, where FFieldClass::Name is at +0x08.
            if (!Macht::ReadSafe(nextFieldClass + DynOff::FFIELDCLASS_NAME, fcNameIdx2)) continue;
            std::string fcName2 = Serie::GetString(fcNameIdx2);
            if (fcName2.find("Property") == std::string::npos) continue;

            // Double-check: read FName at the detected Name offset on the next field
            if (nameOff >= 0) {
                uint32_t nextNameIdx = 0;
                if (Macht::ReadSafe(nextPtr + nameOff, nextNameIdx) && nextNameIdx > 0) {
                    std::string nextName = Serie::GetString(nextNameIdx);
                    if (!nextName.empty() && nextName.length() <= 64) {
                        nextOff = off;
                        Sein::Info("DYNO", "ValidateAndFixOffsets: FField::Next at FField+0x%02X (next='%s')",
                                 off, nextName.c_str());
                        break;
                    }
                }
            } else {
                nextOff = off;
                Sein::Info("DYNO", "ValidateAndFixOffsets: FField::Next at FField+0x%02X (unverified name)", off);
                break;
            }
        }

        if (nextOff < 0) {
            Sein::Warn("DYNO", "ValidateAndFixOffsets: Cannot find FField::Next, keeping default 0x%02X",
                     DynOff::FFIELD_NEXT);
            unmeasured |= UNMEASURED_FFIELD_NEXT;
        } else {
            DynOff::FFIELD_NEXT = nextOff;
        }

        // Step 6.5: Infer FFieldVariant size from detected Next offset.
        // If UE5.3+ defaults were set (Next=0x18) but probing found Next=0x20,
        // the game uses FFieldVariant=0x10 (the UE 5.0-5.2 layout) despite its version number.
        // Common in Square Enix forks (DQ HD-2D series reports UE505 but uses UE5.0 FField layout).
        // Fix: set Name = Next + 8, disable tagged FFieldVariant.
        // FProperty offsets will be re-probed correctly in Step 8 with fixed field names.
        if (nextOff == 0x20 && nameOff < 0) {
            DynOff::FFIELD_NAME = 0x28;  // FName follows Next in FField layout
            nameOff = 0x28;
            // Derived from a MEASURED Next, not a version guess — the same class of
            // derivation as Step 9's, which nobody counts as unmeasured. Clear the bit the
            // Step-5 give-up set, or the run reports a fallback it has already recovered from.
            unmeasured &= ~UNMEASURED_FFIELD_NAME;
            Sein::Info("DYNO", "ValidateAndFixOffsets: Inferred FField::Name=0x28 from Next=0x20 (FFieldVariant=0x10)");

            if (DynOff::bTaggedFFieldVariant) {
                DynOff::bTaggedFFieldVariant = false;
                Sein::Info("DYNO", "ValidateAndFixOffsets: Disabled tagged FFieldVariant (FFieldVariant=0x10 layout)");
            }
        }
    } else {
        // UProperty (UObject-derived): Probe for UField::Next
        // Standard UE4: Next at +0x28 (or +0x30 for CPN), but some games have extra
        // UObject/UField members that push Next further (e.g., DQ XI S has Next at +0x38).
        // Probe candidate offsets and validate by checking the next item is a *Property UObject.
        int defaultNext = DynOff::UFIELD_NEXT;  // 0x28 or 0x30

        for (int off = 0x20; off <= 0x48; off += 8) {
            uintptr_t nextPtr = 0;
            if (!Macht::ReadSafe(childProps + off, nextPtr) || !nextPtr) continue;
            if (!Grimoire::IsUserspacePointer(nextPtr)) continue;

            // Verify: target must be a UObject whose Class name contains "Property"
            uintptr_t nextCls = 0;
            if (!Macht::ReadSafe(nextPtr + Grimoire::OFF_UOBJECT_CLASS, nextCls) || !nextCls) continue;
            if (!Grimoire::IsUserspacePointer(nextCls)) continue;

            uint32_t nextClsNameIdx = 0;
            if (!Macht::ReadSafe(nextCls + Grimoire::OFF_UOBJECT_NAME, nextClsNameIdx)) continue;
            std::string nextClsName = Serie::GetString(nextClsNameIdx);
            if (nextClsName.find("Property") == std::string::npos) continue;

            // Double-check: read the FName on the next field — must be a valid short name
            uint32_t nextNameIdx = 0;
            if (Macht::ReadSafe(nextPtr + nameOff, nextNameIdx) && nextNameIdx > 0) {
                std::string nextName = Serie::GetString(nextNameIdx);
                if (!nextName.empty() && nextName.length() <= 64) {
                    nextOff = off;
                    Sein::Info("DYNO", "ValidateAndFixOffsets: UField::Next at UObject+0x%02X "
                             "(probed, next='%s', class='%s')", off, nextName.c_str(), nextClsName.c_str());
                    break;
                }
            }
        }

        if (nextOff < 0) {
            // Fallback: use the default (may fail downstream but at least log it)
            nextOff = defaultNext;
            Sein::Warn("DYNO", "ValidateAndFixOffsets: UField::Next probe failed, falling back to +0x%02X", nextOff);
            // Same give-up as the FProperty arm above, in the UE4 UProperty arm.
            unmeasured |= UNMEASURED_FFIELD_NEXT;
        }

        // Update the global offset if probing found a non-default value
        if (nextOff != DynOff::UFIELD_NEXT) {
            DynOff::UFIELD_NEXT = nextOff;
            Sein::Info("DYNO", "ValidateAndFixOffsets: Updated UFIELD_NEXT to +0x%02X (was +0x%02X)",
                     nextOff, defaultNext);
        }
    }

    // Step 7: Collect fields from the chain for offset probing
    struct { uintptr_t addr; std::string name; int expectedOffset; } fields[4] = {};
    int fieldCount = 0;

    uintptr_t curField = childProps;
    for (int i = 0; i < 4 && curField && fieldCount < 4; ++i) {
        fields[fieldCount].addr = curField;
        if (nameOff >= 0) {
            uint32_t ni = 0;
            Macht::ReadSafe(curField + nameOff, ni);
            fields[fieldCount].name = Serie::GetString(ni);
        }

        fields[fieldCount].expectedOffset = ProbeFieldExpectedOffset(fields[fieldCount].name);

        ++fieldCount;

        if (nextOff >= 0) {
            uintptr_t next = 0;
            Macht::ReadSafe(curField + nextOff, next);
            curField = next;
        } else {
            break;
        }
    }

    Sein::Info("DYNO", "ValidateAndFixOffsets: Collected %d fields from '%s' chain", fieldCount, testName);
    for (int i = 0; i < fieldCount; ++i) {
        Sein::Debug("DYNO", "  Field[%d]: '%s' at 0x%llX, expectedOff=%d",
                  i, fields[i].name.c_str(), (unsigned long long)fields[i].addr, fields[i].expectedOffset);
    }

    // Step 8: Probe for Offset_Internal: scan 4-byte aligned offsets
    // Range depends on mode: FProperty starts after FField header (~0x30-0x68),
    // UProperty starts after UField header (~0x28-0x70).
    // UProperty range extended to 0x70 for games with expanded UObject/UField
    // (e.g., DQ XI S has +0x10 extra bytes, shifting all UProperty fields).
    int probeStart = DynOff::bUseFProperty ? 0x30 : 0x28;
    int probeEnd   = DynOff::bUseFProperty ? 0x68 : 0x70;
    int propOffsetOff = -1;
    int propElemSizeOff = -1;

    for (int probe = probeStart; probe <= probeEnd; probe += 4) {
        int matches = 0;
        int sizeMatches = 0;

        for (int i = 0; i < fieldCount; ++i) {
            if (fields[i].expectedOffset < 0) continue;

            int32_t val = -1;
            if (Macht::ReadSafe(fields[i].addr + probe, val) && val == fields[i].expectedOffset) {
                ++matches;
            }

            int32_t sz = -1;
            if (Macht::ReadSafe(fields[i].addr + probe, sz) && sz == expectedElemSize) {
                ++sizeMatches;
            }
        }

        if (matches >= 2 && propOffsetOff < 0) {
            propOffsetOff = probe;
            Sein::Info("DYNO", "ValidateAndFixOffsets: Offset_Internal at +0x%02X (%d matches)", probe, matches);
        }

        if (sizeMatches >= 2 && propElemSizeOff < 0 && probe != propOffsetOff) {
            propElemSizeOff = probe;
            Sein::Info("DYNO", "ValidateAndFixOffsets: ElementSize at +0x%02X (%d matches)", probe, sizeMatches);
        }
    }

    if (propOffsetOff >= 0) {
        if (DynOff::bUseFProperty) {
            DynOff::FPROPERTY_OFFSET = propOffsetOff;
        } else {
            DynOff::UPROPERTY_OFFSET = propOffsetOff;
        }
    } else {
        Sein::Warn("DYNO", "ValidateAndFixOffsets: Cannot find Offset_Internal, keeping defaults");
        unmeasured |= UNMEASURED_PROP_OFFSET;
    }

    if (propElemSizeOff < 0 && propOffsetOff > 0) {
        // Heuristic: ElementSize sits 0x10 bytes before Offset_Internal.
        // Holds in BOTH known layouts — UE4.25-4.27 / UE5.0-5.2 (0x3C vs 0x4C) and
        // UE5.3+ (0x34 vs 0x44); 0x14 would land on ArrayDim in both.
        // [VND583-DOC UEP-D3] Not on UE 4.11-4.17 (UProperty), where the delta is 0x1C: there the
        // guess fails the read-back below, and the kept default of 0x34 is the right value.
        int guess = propOffsetOff - 0x10;
        if (guess >= probeStart) {
            int32_t val = 0;
            if (Macht::ReadSafe(childProps + guess, val) && val == expectedElemSize) {
                propElemSizeOff = guess;
                Sein::Info("DYNO", "ValidateAndFixOffsets: ElementSize (heuristic) at +0x%02X", guess);
            }
        }
    }

    if (propElemSizeOff >= 0) {
        if (DynOff::bUseFProperty) {
            DynOff::FPROPERTY_ELEMSIZE = propElemSizeOff;
        } else {
            DynOff::UPROPERTY_ELEMSIZE = propElemSizeOff;
        }
    } else {
        // Checked AFTER the heuristic above, because that heuristic READS BACK the guessed
        // slot and requires it to equal expectedElemSize — a recovery that qualifies as a
        // measurement. Only a still-negative offset means the version guess survives.
        // This is the one that matters most: an ELEMSIZE landing on PropertyFlags is what
        // Ubel.cpp `WalkInstance` documents as a ~1 GiB per-element allocation.
        Sein::Warn("DYNO", "ValidateAndFixOffsets: Cannot find ElementSize, keeping default 0x%02X",
                 DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE);
        unmeasured |= UNMEASURED_PROP_ELEMSIZE;
    }

    // Step 9: Derive remaining offsets
    //
    // PropertyFlags follows ElementSize directly (no padding). UE source
    // layout (CoreUObject/Public/UObject/UnrealType.h on UE 4.25+):
    //
    //   class FProperty : public FField {
    //       int32 ArrayDim;        // +0x30
    //       int32 ElementSize;     // +0x34   <- propElemSizeOff
    //       EPropertyFlags Flags;  // +0x38   <- propElemSizeOff + 4
    //       uint16 RepIndex;       // +0x40
    //       int32 Offset_Internal; // +0x44
    //   };
    //
    // ArrayDim is BEFORE ElementSize, not between ElementSize and Flags --
    // a "+8" formula assumes the wrong order and reads the high 32 bits of
    // the 64-bit Flags instead of the low. CPF_ReturnParm (0x400),
    // CPF_OutParm (0x100), and other parm flags all live in the low 32
    // bits, so that would make IsReturn / IsOut / IsParm detection silently
    // return false for every UFunction param, and baked AA Scripts emit
    // ReturnValue as an INPUT param and the verify-mode print as "(void return)".
    if (DynOff::bUseFProperty) {
        if (propElemSizeOff >= 0) {
            DynOff::FPROPERTY_FLAGS = propElemSizeOff + 4;
        }
    } else {
        if (propElemSizeOff >= 0) {
            DynOff::UPROPERTY_FLAGS = propElemSizeOff + 4;
        }
    }

    // UStruct offsets derived from ChildProperties position
    if (DynOff::bUseFProperty) {
        // [VND10-A1] PropertiesSize is found on Guid, whose size and alignment are fixed; Vector's vary with LWC, so a
        // Vector-only run keeps ChildProperties + 8.
        DynOff::USTRUCT_PROPSSIZE = guidStruct
            ? DynOff::PickPropertiesSizeOffset(guidStruct, childProps, childPropsOff,
                                               [](uintptr_t a, void* d, size_t n) { return Macht::ReadBytesSafe(a, d, n); })
            : childPropsOff + 8;
        DynOff::bPropsSizeLicensee = DynOff::USTRUCT_PROPSSIZE != childPropsOff + 8;
        if (DynOff::bPropsSizeLicensee)
            Sein::Info("DYNO", "ValidateAndFixOffsets: UStruct::PropertiesSize at +0x%02X, past ChildProperties + 8 "
                       "(a licensee insert of 0x%02X bytes)", DynOff::USTRUCT_PROPSSIZE,
                       DynOff::USTRUCT_PROPSSIZE - (childPropsOff + 8));
        DynOff::USTRUCT_CHILDREN  = childPropsOff - 8;
        DynOff::USTRUCT_SUPER     = childPropsOff - 0x10;
        // [VND583-02] UField::Next is only used by function walks here, and the steps above
        // measure FField::Next, not it. A failed probe keeps the default WITHOUT flipping validated:
        // property walks do not use it, so the run's other offsets are still measured.
        const int ufieldNext = ProbeUFieldNextFProperty();
        if (ufieldNext > 0) {
            DynOff::UFIELD_NEXT = ufieldNext;
        } else {
            Sein::Warn("DYNO", "ValidateAndFixOffsets: UField::Next could not be measured in FProperty mode -- keeping "
                       "+0x%02X; function lists may be wrong on a shifted UObject", DynOff::UFIELD_NEXT);
        }
    } else {
        // UE4 UProperty mode: Children is the chain itself
        DynOff::USTRUCT_SUPER     = childPropsOff - 8;
        DynOff::USTRUCT_PROPSSIZE = childPropsOff + 8;
    }

    Sein::Info("DYNO", "ValidateAndFixOffsets: UStruct::SuperStruct at +0x%02X", DynOff::USTRUCT_SUPER);

    // FStructProperty::Struct = Offset_Internal + 0x2C, rounded up to 8
    if (DynOff::bUseFProperty && propOffsetOff >= 0) {
        // One expression for all five — see DynOff::PropertyFamilyFor. Routing it through
        // the helper is what stops it and Step 2.5's default block from drifting apart.
        DynOff::ApplyPropertyFamily(DynOff::PropertyFamilyFor(propOffsetOff, DynOff::bCasePreservingName));   // [VND583-11]
    } else if (propOffsetOff >= 0) {
        // UProperty mode derives UBOOLPROP_FIELDSIZE too: on a shifted UE4 <4.25 game the true
        // value can lie beyond Ubel's ±4/+8/-8 spread around the 0x70 default, so no probe would
        // reach it, boolFieldMask would stay 0, and the reader would fall back to `byteVal != 0` --
        // which reports a native bitfield bool as TRUE whenever any sibling in its byte is set.
        //
        // The `>= 0` guard mirrors the FProperty arm: an unmeasured probe must leave the
        // default alone rather than derive from -1.
        //
        // [UPROP-SUBCLASS-SLOT] The start comes from the measured layout (DynOff::UPropertySubclassStartFromLayout:
        // the Offset_Internal - ElementSize gap tells the tail order), the version only when ElementSize was not
        // measured -- and the whole family goes there with the bool slot.
        const int start = DynOff::UPropertySubclassStartFromLayout(propOffsetOff, propElemSizeOff, ueVersion,
                                                                   DynOff::bCasePreservingName);
        DynOff::UBOOLPROP_FIELDSIZE = start;
        DynOff::UPROPERTY_SUBCLASS_START = start;   // the readers outside the family take THIS start
        Sein::Info("DYNO", "ValidateAndFixOffsets: UBoolProperty::FieldSize derived at "
                   "+0x%02X (Offset_Internal +0x%02X, ElementSize +0x%02X, UE=%u%s)",
                   DynOff::UBOOLPROP_FIELDSIZE, propOffsetOff, propElemSizeOff, ueVersion,
                   DynOff::bCasePreservingName ? ", CPN" : "");
        DynOff::ApplyPropertyFamily(DynOff::PropertyFamilyAtBase(start));
    } else if (!DynOff::bUseFProperty && DynOff::UPropertyHasDefaultFamily(ueVersion)) {
        // A run that entered UProperty mode AFTER Step 2.5 (the ChildProperties fallback flips it) and then failed the
        // Offset_Internal probe would otherwise ship the FProperty default -- give it the UProperty one.
        DynOff::ApplyPropertyFamily(DynOff::UPropertyDefaultFamily(ueVersion, DynOff::bCasePreservingName));
        DynOff::UPROPERTY_SUBCLASS_START = DynOff::FSTRUCTPROP_STRUCT;
    }

    // Infer tagged FFieldVariant from probed offsets:
    // FFieldVariant=0x08 (Next at 0x18) is the UE 5.3+ layout, which uses the tag-bit encoding.
    // If the version is unknown but the layout matches, enable tag-bit masking -- the
    // StripFFieldTag is a no-op when the bit is 0. [VND583-09] Only on a MEASURED Next: an
    // unmeasured 0x18 is the version default chosen above, and proves nothing.
    if (DynOff::InferTaggedFFieldVariant(DynOff::bUseFProperty, DynOff::FFIELD_NEXT, DynOff::bTaggedFFieldVariant,
                                         (unmeasured & UNMEASURED_FFIELD_NEXT) == 0)) {
        DynOff::bTaggedFFieldVariant = true;
        Sein::Info("DYNO", "ValidateAndFixOffsets: Inferred tagged FFieldVariant from FField::Next=0x18");
    }

    // A give-up recorded above means at least one DynOff value is a version GUESS, not a
    // measurement — so bOffsetsValidated must be false even though we reached the success
    // tail. Grimoire.h `PickFFieldClassNameOffset` is the contract; bOffsetsProbeRan stays true either
    // way, which is what FindGEngineSlot / ResolveGEngineDeferred actually gate on.
    //
    // The table is indexed by the bitmask so the reason can name EVERY probe that fell back,
    // not just the worst one. All 16 entries are string literals — g_offsetsFallbackReason is
    // a bare const char* read from other threads and must never point at a heap string.
    static const char* const kUnmeasuredReason[16] = {
        /* 0000 */ "",
        /* 0001 */ "unmeasured:ffield-name",
        /* 0010 */ "unmeasured:ffield-next",
        /* 0011 */ "unmeasured:ffield-name+ffield-next",
        /* 0100 */ "unmeasured:offset-internal",
        /* 0101 */ "unmeasured:ffield-name+offset-internal",
        /* 0110 */ "unmeasured:ffield-next+offset-internal",
        /* 0111 */ "unmeasured:ffield-name+ffield-next+offset-internal",
        /* 1000 */ "unmeasured:elemsize",
        /* 1001 */ "unmeasured:ffield-name+elemsize",
        /* 1010 */ "unmeasured:ffield-next+elemsize",
        /* 1011 */ "unmeasured:ffield-name+ffield-next+elemsize",
        /* 1100 */ "unmeasured:offset-internal+elemsize",
        /* 1101 */ "unmeasured:ffield-name+offset-internal+elemsize",
        /* 1110 */ "unmeasured:ffield-next+offset-internal+elemsize",
        /* 1111 */ "unmeasured:ffield-name+ffield-next+offset-internal+elemsize",
    };
    const bool allMeasured = (unmeasured == 0);
    DynOff::g_offsetsFallbackReason = kUnmeasuredReason[unmeasured & 0x0F];
    DynOff::bOffsetsProbeRan.store(true, std::memory_order_release);

    // Publish the validated verdict on EVERY run and flag a state CHANGE. The
    // one-time UE5_Init "DynOff: ... validated=..." scan-log summary goes stale the moment
    // apply_rescan (Fern) re-runs this and flips NO->YES, so a reader following
    // log-verification-checklist would read validated=NO while get_offsets on the live process
    // returns validated=true. Re-emitting here — the single writer
    // of bOffsetsValidated, reached by BOTH the init and apply_rescan call sites — keeps
    // the log's last DynOff record honest.
    static int s_lastPublishedValidated = -1;   // -1 = never published, 0 = NO, 1 = YES
    const int nowValidated = allMeasured ? 1 : 0;
    DynOff::bOffsetsValidated.store(allMeasured, std::memory_order_release);
    if (s_lastPublishedValidated != -1 && s_lastPublishedValidated != nowValidated) {
        Sein::Info("DYNO", "ValidateAndFixOffsets: validation state CHANGED %s -> %s (re-run)",
                   s_lastPublishedValidated ? "validated=YES" : "validated=NO",
                   allMeasured ? "validated=YES" : "validated=NO");
    }
    s_lastPublishedValidated = nowValidated;

    if (!allMeasured) {
        Sein::Warn("DYNO", "ValidateAndFixOffsets: PARTIAL — %s (validated=NO, offsets below "
                           "mix probed values with version defaults)",
                 DynOff::g_offsetsFallbackReason);
    }

    // Summary log — the header states the CURRENT verdict so every run's summary is
    // self-describing: a later successful re-run leaves validated=YES in the log.
    Sein::Info("DYNO", "=== Dynamic Offset Summary (validated=%s%s%s) ===",
               allMeasured ? "YES" : "NO",
               allMeasured ? "" : " reason=",
               allMeasured ? "" : DynOff::g_offsetsFallbackReason);
    // Derived: UStruct::Script (Kismet bytecode TArray) is always PROPSSIZE + 8
    // (MinAlignment int32 sits between them). Inherits PROPSSIZE's calibration,
    // so shifted-layout games (Atomic Heart / Silent Hill F / Outer Worlds) are
    // handled with no extra probe. Used by Aura::FindPropertyXrefs.
    DynOff::USTRUCT_SCRIPT = DynOff::USTRUCT_PROPSSIZE + 0x08;

    Sein::Info("DYNO", "  CasePreservingName: %s", DynOff::bCasePreservingName ? "YES" : "no");
    Sein::Info("DYNO", "  TaggedFFieldVariant:%s", DynOff::bTaggedFFieldVariant ? " YES (UE5.3+)" : " no");
    Sein::Info("DYNO", "  UseFProperty:       %s", DynOff::bUseFProperty ? "yes (UE4.25+/UE5)" : "NO (UE4 UProperty)");
    Sein::Info("DYNO", "  UObject::Outer      = +0x%02X", DynOff::UOBJECT_OUTER);
    Sein::Info("DYNO", "  UStruct::Super      = +0x%02X", DynOff::USTRUCT_SUPER);
    Sein::Info("DYNO", "  UStruct::Children   = +0x%02X", DynOff::USTRUCT_CHILDREN);
    Sein::Info("DYNO", "  UStruct::ChildProps = +0x%02X", DynOff::USTRUCT_CHILDPROPS);
    Sein::Info("DYNO", "  UStruct::PropsSize  = +0x%02X", DynOff::USTRUCT_PROPSSIZE);
    Sein::Info("DYNO", "  UStruct::Script     = +0x%02X", DynOff::USTRUCT_SCRIPT);
    if (DynOff::bUseFProperty) {
        Sein::Info("DYNO", "  FField::Class       = +0x%02X", DynOff::FFIELD_CLASS);
        Sein::Info("DYNO", "  FField::Next        = +0x%02X", DynOff::FFIELD_NEXT);
        Sein::Info("DYNO", "  FField::Name        = +0x%02X", DynOff::FFIELD_NAME);
        Sein::Info("DYNO", "  FProperty::ElemSize = +0x%02X", DynOff::FPROPERTY_ELEMSIZE);
        Sein::Info("DYNO", "  FProperty::Flags    = +0x%02X", DynOff::FPROPERTY_FLAGS);
        Sein::Info("DYNO", "  FProperty::Offset   = +0x%02X", DynOff::FPROPERTY_OFFSET);
        Sein::Info("DYNO", "  FStructProp::Struct = +0x%02X", static_cast<int>(DynOff::FSTRUCTPROP_STRUCT));
        Sein::Info("DYNO", "  UField::Next        = +0x%02X (function chains)", DynOff::UFIELD_NEXT);
    } else {
        Sein::Info("DYNO", "  UField::Next        = +0x%02X", DynOff::UFIELD_NEXT);
        Sein::Info("DYNO", "  UProperty::ElemSize = +0x%02X", DynOff::UPROPERTY_ELEMSIZE);
        Sein::Info("DYNO", "  UProperty::Flags    = +0x%02X", DynOff::UPROPERTY_FLAGS);
        Sein::Info("DYNO", "  UProperty::Offset   = +0x%02X", DynOff::UPROPERTY_OFFSET);
        Sein::Info("DYNO", "  UProp subclass      = +0x%02X (Struct / PropertyClass / Inner; UEnumProperty::Enum +0x%02X)",
                   static_cast<int>(DynOff::FSTRUCTPROP_STRUCT), static_cast<int>(DynOff::FENUMPROP_ENUM));
    }
    Sein::Info("DYNO", "==============================");

    return true;
}

// ============================================================
// CollectGObjectsCandidates — gather multiple validated GObjects candidates
// for the post-init decoy-recovery path (see Frieren::UE5_Init).  Reuses the
// proven data-section RIP-relative scan; the caller re-validates each via
// Aura::Init + name resolution to reject count-only decoys that pass the
// structural validator but contain no usable objects.
// ============================================================
size_t CollectGObjectsCandidates(std::vector<uintptr_t>& out, uintptr_t avoid, size_t maxCandidates,
                                 bool* outCancelled) {
    size_t before = out.size();
    DataScanGObjectsCandidates(out, avoid, before + maxCandidates, outCancelled);
    return out.size() - before;
}

// ============================================================
// ExtraScanGObjects — Dumper-7-style .data heuristic
//
// Scan the .data section directly at 4-byte granularity and validate
// each location as a potential FUObjectArray base.  This complements
// FindGObjectsByDataScan (which follows code RIP-relative refs) by
// probing addresses that may not be referenced by any code instruction.
//
// Two modes per candidate address:
//   1. Inline:  the FUObjectArray struct lives at &addr itself
//   2. Pointer: addr holds a pointer to the FUObjectArray struct on the heap
//
// Reads game memory only; the one shared state it touches is the validators' log throttle (g_validationDbgCount).
// ============================================================

// The module's writable, non-executable sections (.data, .bss, ...): what the sweep searches. Empty when the module
// headers do not read.
static std::vector<ScanRange> WritableDataSections() {
    std::vector<ScanRange> dataSections;
    uintptr_t base = Macht::GetModuleBase(nullptr);
    if (!base) return dataSections;

    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return dataSections;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + static_cast<DWORD>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return dataSections;

    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (!section->Misc.VirtualSize || !section->VirtualAddress) continue;
        bool writable = (section->Characteristics & IMAGE_SCN_MEM_WRITE) != 0;
        bool exec     = (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
        if (writable && !exec) {
            dataSections.push_back({ base + section->VirtualAddress,
                                     base + section->VirtualAddress + section->Misc.VirtualSize });
        }
    }
    return dataSections;
}

size_t CollectExtraScanCandidates(const std::vector<ScanRange>& ranges, uintptr_t avoid, size_t max,
                                  std::vector<uintptr_t>& out, bool* outCancelled) {
    if (outCancelled) *outCancelled = false;
    const size_t before = out.size();
    if (max == 0) return 0;
    int candidatesTested = 0;
    g_validationDbgCount = 0;  // Reset throttle for validators

    // A hit already collected (several .data slots can point at one struct) is not offered or logged twice.
    auto seen = [&](uintptr_t a) {
        return std::find(out.begin() + static_cast<std::ptrdiff_t>(before), out.end(), a) != out.end();
    };
    // Collect a new hit; true once `max` are collected.
    auto take = [&](uintptr_t a) {
        out.push_back(a);
        return out.size() - before >= max;
    };
    auto collected = [&] { return out.size() - before; };

    for (const ScanRange& sec : ranges) {
        Sein::Debug("SCAN:GObj", "ExtraScanGObjects: Scanning [0x%llX-0x%llX] (%zu bytes)",
                  (unsigned long long)sec.start, (unsigned long long)sec.end,
                  (size_t)(sec.end - sec.start));

        for (uintptr_t addr = sec.start; addr + 0x20 < sec.end; addr += 4) {
            if ((addr & 0xFFF) == 0 && Tot::Requested()) {
                Sein::Warn("SCAN:GObj", "ExtraScanGObjects: cancelled (%d candidates tested)",
                           candidatesTested);
                if (outCancelled) *outCancelled = true;
                return collected();
            }
            // Mode 1: Inline — the FUObjectArray struct starts at addr
            if (addr != avoid && !seen(addr) && ValidateGObjects(addr)) {
                Sein::Info("SCAN:GObj", "ExtraScanGObjects: Found inline FUObjectArray at 0x%llX (%d candidates tested)",
                         (unsigned long long)addr, candidatesTested);
                if (take(addr)) {
                    if (max > 1)
                        Sein::Info("SCAN:GObj", "ExtraScanGObjects: collected the cap of %zu candidate(s) -- the rest of "
                                   ".data is not searched (%d candidates tested)", max, candidatesTested);
                    return collected();
                }
            }

            // Mode 2: Pointer — addr holds a pointer to FUObjectArray
            uintptr_t ptrVal = 0;
            if (Macht::ReadSafe(addr, ptrVal) && ptrVal && ptrVal != avoid && !seen(ptrVal) && LooksLikeDataPtr(ptrVal)) {
                if (ValidateGObjects(ptrVal)) {
                    Sein::Info("SCAN:GObj", "ExtraScanGObjects: Found pointed FUObjectArray at 0x%llX (ptr@0x%llX, %d candidates tested)",
                             (unsigned long long)ptrVal, (unsigned long long)addr, candidatesTested);
                    if (take(ptrVal)) {
                        if (max > 1)
                            Sein::Info("SCAN:GObj", "ExtraScanGObjects: collected the cap of %zu candidate(s) -- the "
                                       "rest of .data is not searched (%d candidates tested)", max, candidatesTested);
                        return collected();
                    }
                }
            }

            candidatesTested++;
            // Suppress excessive debug logging after first 50 failures
            if (candidatesTested == 50)
                g_validationDbgCount = kMaxValidationDbgLogs;
        }
    }

    if (collected() == 0)
        Sein::Warn("SCAN:GObj", "ExtraScanGObjects: No valid FUObjectArray found (%d candidates tested)", candidatesTested);
    else
        Sein::Info("SCAN:GObj", "ExtraScanGObjects: collected %zu candidate(s) (%d candidates tested)", collected(),
                   candidatesTested);
    return collected();
}

size_t ExtraScanGObjectsCandidates(uintptr_t avoid, size_t max, std::vector<uintptr_t>& out, bool* outCancelled) {
    if (outCancelled) *outCancelled = false;
    Sein::Info("SCAN:GObj", "ExtraScanGObjects: Starting .data heuristic scan (collecting up to %zu, avoiding 0x%llX)...",
               max, (unsigned long long)avoid);
    const std::vector<ScanRange> dataSections = WritableDataSections();
    if (dataSections.empty()) {
        Sein::Warn("SCAN:GObj", "ExtraScanGObjects: No writable sections found");
        return 0;
    }
    return CollectExtraScanCandidates(dataSections, avoid, max, out, outCancelled);
}

uintptr_t ExtraScanGObjects() {
    Sein::Info("SCAN:GObj", "ExtraScanGObjects: Starting .data heuristic scan...");

    const std::vector<ScanRange> dataSections = WritableDataSections();
    if (dataSections.empty()) {
        Sein::Warn("SCAN:GObj", "ExtraScanGObjects: No writable sections found");
        return 0;
    }
    std::vector<uintptr_t> found;
    CollectExtraScanCandidates(dataSections, 0, 1, found);
    return found.empty() ? 0 : found.front();
}

// ============================================================
// [RESCAN-DECOY-REINIT] Choosing among Extra Scan's candidates, and the re-init a replacement needs
// ============================================================

GObjectsCandidateScore ScoreGObjectsCandidate(uintptr_t addr, int maxSlots) {
    GObjectsCandidateScore s;
    s.addr = addr;
    Aura::Init(addr);
    s.count = Aura::GetCount();
    if (s.count <= 0) return s;
    // The head: a real array's permanent core objects (CoreUObject classes and packages), densely named. A sample spread
    // over the whole array would miss them on a huge, sparse master and let a small dense list win.
    const int limit = s.count < maxSlots ? s.count : maxSlots;
    for (int i = 0; i < limit && s.resolved < 8; ++i) {
        const uintptr_t obj = Aura::GetByIndex(i);
        if (!obj) continue;
        ++s.scanned;
        uint32_t nameIdx = 0;
        if (Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, nameIdx)) {
            const std::string nm = Serie::GetString(nameIdx);
            if (!nm.empty() && nm != "None") ++s.resolved;
        }
    }
    return s;
}

GObjectsCandidateScore ChooseGObjectsCandidate(uintptr_t published, const std::vector<uintptr_t>& candidates,
                                               int nameSampleSlots, size_t* outSampled, bool* outAborted) {
    if (outSampled) *outSampled = 0;
    if (outAborted) *outAborted = false;
    std::vector<uintptr_t> cands;
    if (published) cands.push_back(published);
    for (uintptr_t c : candidates)
        if (c && std::find(cands.begin(), cands.end(), c) == cands.end()) cands.push_back(c);
    auto abort = [&] {
        Aura::Init(published);
        if (outAborted) *outAborted = true;
        return GObjectsCandidateScore{};
    };

    // What Aura reads from each: its layout and item size, no object reads past their probes.
    std::vector<int32_t> counts(cands.size(), 0);
    for (size_t i = 0; i < cands.size(); ++i) {
        if (Tot::Requested()) return abort();
        Aura::Init(cands[i]);
        counts[i] = Aura::GetCount();
    }
    // Names, largest first: the first that qualifies is PickLargestNamedCandidate's answer.
    for (size_t i : NameSampleOrder(counts.data(), counts.size())) {
        if (Tot::Requested()) return abort();
        const GObjectsCandidateScore s = ScoreGObjectsCandidate(cands[i], nameSampleSlots);
        if (outSampled) ++*outSampled;
        Sein::Info("SCAN:GObj", "Rescan: candidate 0x%llX%s Count=%d, names %d resolved (scanned %d of the first %d)",
                   (unsigned long long)s.addr, s.addr == published ? " (published)" : "", s.count, s.resolved,
                   s.scanned, s.count < nameSampleSlots ? s.count : nameSampleSlots);
        if (QualifiesAsObjectArray(s)) return s;   // Aura is on it
    }
    Aura::Init(published);
    return {};
}

ReplaceResult ReplaceGObjectsAndReprobe(const ReplaceInput& in, const ReplaceHooks& hooks) {
    // Begun, it finishes: a caller whose connection drops must not leave a replaced GObjects over a probe its walks cut
    // short. Shutdown still aborts.
    const Tot::CancelContextScope immune{Tot::CancelContext{nullptr, true}};
    auto step = [&](ReplaceStep s) { if (hooks.onStep) hooks.onStep(s); };
    ReplaceResult r;
    bool aborted = false;
    // Until Aura sits on the winner it reads one candidate after another (Aura::PoolInFlux).
    Aura::PoolInFluxScope choosing(true);
    r.winner = ChooseGObjectsCandidate(in.published, in.candidates, in.nameSampleSlots, &r.scored, &aborted);
    if (aborted) {
        r.outcome = ReplaceOutcome::Aborted;
        Sein::Warn("SCAN:GObj", "Rescan: the choice was cut short by shutdown -- GObjects stays 0x%llX",
                   (unsigned long long)in.published);
        return r;
    }
    if (!r.winner.addr) {
        r.outcome = ReplaceOutcome::NoneQualified;
        Sein::Warn("SCAN:GObj", "Rescan: none of %zu candidate(s) reads objects whose head resolves names -- GObjects "
                   "stays 0x%llX", in.candidates.size(), (unsigned long long)in.published);
        return r;
    }
    const bool inPlace = r.winner.addr == in.published;
    Sein::Info("SCAN:GObj", "Rescan: GObjects 0x%llX -> 0x%llX%s (Count=%d, %d names resolved in the first %d slots)",
               (unsigned long long)in.published, (unsigned long long)r.winner.addr, inPlace ? " (in place)" : "",
               r.winner.count, r.winner.resolved, r.winner.scanned);
    step(ReplaceStep::Chosen);

    // The decoy's verdict says the probe ran, so what waits on it (the FunctionFlags vote, the GEngine second pass, an
    // override's tail check) would act on unmeasured offsets. The vote goes with it, to be taken again where UE5_Init
    // takes it: after this probe, under the pre-ladder version.
    DynOff::ResetOffsetsVerdict();
    Ubel::ResetFunctionFlagsVote();
    step(ReplaceStep::VerdictReset);

    Aura::Init(r.winner.addr);
    SetModuleAnchor(r.winner.addr);
    choosing.End();
    step(ReplaceStep::AuraOnWinner);

    // The probe and everything after it read the session's version; the decoy's ladder may have raised it from the
    // decoy's item layout, and the ladder only raises.
    g_cachedUEVersion = in.preLadderVersion;
    if (hooks.publish) hooks.publish(r.winner.addr, inPlace);
    step(ReplaceStep::Published);

    // Offset-independent, or gated on the validated verdict just reset: safe before the probe.
    Aura::ResetUFunctionFuncDetection();
    Ubel::ResetValidatedLayoutProbes();
    step(ReplaceStep::LatchesReset);

    ValidateAndFixOffsets(in.preLadderVersion);
    step(ReplaceStep::Probed);
    if (hooks.resolveGEngine) hooks.resolveGEngine();
    step(ReplaceStep::GEngine);
    // After the probe re-measured the FName width DetectUEnumNames reads, before the ladder's EnumPackage rung asks it.
    ResetUEnumNamesDetection();
    step(ReplaceStep::UEnumReset);
    if (hooks.climbVersion) hooks.climbVersion();
    step(ReplaceStep::Climbed);

    // The version may have moved, and what walks cached between the probe's own retire and the climb took the old one.
    // The envelopes are version-derived (set_ue_version_override drops them for the same reason); compact sets and the
    // Interfaces search latch from walks under the offsets the probe has just replaced.
    DynOff::RetireFamilyEpoch();
    DynOff::bCompactSets.store(false, std::memory_order_release);
    DynOff::SOFTPTR_PATH = -1;
    DynOff::LAZYPTR_GUID = -1;
    DynOff::UCLASS_INTERFACES.store(0, std::memory_order_release);
    step(ReplaceStep::WalkLatchesReset);

    r.outcome = inPlace ? ReplaceOutcome::ReinitInPlace : ReplaceOutcome::Replaced;
    return r;
}

// One lock for DetectUEnumNames and its reset, so a reset never interleaves with a latch.
static std::mutex s_enumNamesMutex;

void ResetUEnumNamesDetection() {
    std::lock_guard<std::mutex> lk(s_enumNamesMutex);
    DynOff::bUEnumNamesDetected.store(false, std::memory_order_release);
    DynOff::bUEnumNamesFailed.store(false, std::memory_order_release);
    DynOff::UENUM_NAMES = 0x40;
    DynOff::UENUM_VALUE_SIZE = 8;
    DynOff::UENUM_PAIR_STRIDE = 0;
    DynOff::bEnumNamesNewContainer = false;
    // After the layout, so a reader that sees the new generation also sees the defaults it replaced.
    DynOff::UENUM_DETECT_GEN.fetch_add(1, std::memory_order_acq_rel);
}

// ============================================================
// ExtraScanGWorld — Dumper-7-style instance scan
//
// 1. Iterate GObjects to find a UWorld instance (by class name)
// 2. Scan .data sections for a static pointer holding that instance address
//
// Requires ObjectArray + FNamePool to be initialized.
// Thread-safe: reads game memory and existing ObjectArray/FNamePool statics
// (immutable after init), no global state mutation.
// ============================================================
// Find the byte offset of a reflected property by NAME within a UStruct (walks the
// FField property chain + super-struct chain). Uses the runtime-calibrated DynOff
// offsets, so it is version-independent (the NAMES — e.g. "OwningGameInstance" — are
// stable UE members; only their offsets vary). Returns -1 if not found.
// Walks the reflected property chain of a UStruct (and its supers) for a named property.
//
// TWO CHAINS, because UE4.25 moved properties off UObject:
//   FField era (4.25+)  — UStruct::ChildProperties -> FField::Next, name is FField::NamePrivate,
//                         offset is FProperty::Offset_Internal.
//   UProperty era (<4.25) — UStruct::Children -> UField::Next. A UProperty IS a UObject, so its
//                         name is UObjectBase::NamePrivate and the offset is
//                         UProperty::Offset_Internal.
//
// Grimoire.h says it outright: USTRUCT_CHILDPROPS is "absent in UE4 <4.25". Walking only that one
// would read a non-existent member on every pre-4.25 title and return -1 — which would quietly
// disable EVERY caller (ValidateGEngineSlot among them, so no GEngine AOB could ever validate).
static int FindPropertyOffsetByName(uintptr_t structPtr, const char* propName) {
    const bool useFField = DynOff::bUseFProperty;
    const int  chainHead = useFField ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN;
    const int  nextOff   = useFField ? DynOff::FFIELD_NEXT        : DynOff::UFIELD_NEXT;
    const int  nameOff   = useFField ? DynOff::FFIELD_NAME        : Grimoire::OFF_UOBJECT_NAME;
    const int  valueOff  = useFField ? DynOff::FPROPERTY_OFFSET   : DynOff::UPROPERTY_OFFSET;

    int superGuard = 0;
    for (uintptr_t s = structPtr; s && superGuard++ < 64; ) {
        uintptr_t field = 0;
        if (Macht::ReadSafe(s + chainHead, field)) {
            int fieldGuard = 0;
            while (field && fieldGuard++ < 8192) {
                uint32_t nameIdx = 0;
                if (Macht::ReadSafe(field + nameOff, nameIdx) &&
                    Serie::GetString(nameIdx) == propName) {
                    int32_t off = 0;
                    return Macht::ReadSafe(field + valueOff, off) ? off : -1;
                }
                if (!Macht::ReadSafe(field + nextOff, field)) break;
            }
        }
        uintptr_t super = 0;
        if (!Macht::ReadSafe(s + DynOff::USTRUCT_SUPER, super) || super == s) break;
        s = super;
    }
    return -1;
}

uintptr_t ExtraScanGWorld() {
    Sein::Info("SCAN:GWld", "ExtraScanGWorld: Starting instance scan...");

    // Step 1: Find a UWorld instance in GObjects
    int32_t count = Aura::GetCount();
    if (count <= 0) {
        Sein::Warn("SCAN:GWld", "ExtraScanGWorld: ObjectArray not initialized (count=%d)", count);
        return 0;
    }

    // Step 1: collect ALL non-CDO UWorld instances (addr + GObjects index). Games like
    // Avowed have many UWorlds (UI "stage" worlds + the active map); the FIRST one is
    // usually a stage that no global points to. So instead of "pick a world then look for
    // a pointer to it", we scan .data for any slot that POINTS to one of these — that slot
    // IS a UWorld* global (the real GWorld; the decoy points to non-world garbage and is
    // skipped) — and prefer the highest-index world (most recently created = the active map).
    std::vector<std::pair<uintptr_t, int32_t>> worlds;   // (instance addr, index), sorted by addr
    for (int32_t i = 0; i < count; ++i) {
        if ((i & 0xFFF) == 0 && Tot::Requested()) return 0;
        uintptr_t obj = Aura::GetByIndex(i);
        if (!obj) continue;
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;
        uint32_t clsNameIdx = 0;
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;
        if (Serie::GetString(clsNameIdx) != "World") continue;
        uint32_t nameIdx = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, nameIdx)) continue;
        std::string name = Serie::GetString(nameIdx);
        if (name.empty() || name.find("Default__") != std::string::npos) continue;
        worlds.emplace_back(obj, i);
    }
    if (worlds.empty()) {
        Sein::Warn("SCAN:GWld", "ExtraScanGWorld: No UWorld instance found in GObjects (scanned %d objects)", count);
        return 0;
    }
    std::sort(worlds.begin(), worlds.end());   // by addr, for binary search
    Sein::Info("SCAN:GWld", "ExtraScanGWorld: %zu non-CDO UWorld instance(s) — scanning .data for a static pointer",
             worlds.size());

    // Step 2: scan writable .data for an 8-byte slot whose value is one of those worlds.
    uintptr_t base = Macht::GetModuleBase(nullptr);
    if (!base) return 0;
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + static_cast<DWORD>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;

    struct Match { int32_t idx; uintptr_t slot; uintptr_t world; };
    std::vector<Match> matches;
    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (!section->Misc.VirtualSize || !section->VirtualAddress) continue;
        bool writable = (section->Characteristics & IMAGE_SCN_MEM_WRITE) != 0;
        bool exec     = (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
        if (!writable || exec) continue;

        uintptr_t secBase = base + section->VirtualAddress;
        size_t    secSize = section->Misc.VirtualSize;
        for (size_t off = 0; off + sizeof(uintptr_t) <= secSize; off += sizeof(uintptr_t)) {
            uintptr_t val = 0;
            if ((off & 0xFFF) == 0 && Tot::Requested()) return 0;
            if (!Macht::ReadSafe(secBase + off, val) || val < 0x10000) continue;
            auto it = std::lower_bound(worlds.begin(), worlds.end(), std::make_pair(val, 0));
            if (it != worlds.end() && it->first == val) {
                matches.push_back({ it->second, secBase + off, val });
            }
        }
    }

    if (matches.empty()) {
        Sein::Warn("SCAN:GWld", "ExtraScanGWorld: No static pointer to any UWorld instance found in .data sections");
        return 0;
    }

    // Pick the .data-referenced world that is the ACTIVE game world. World-Partition games
    // (Avowed) spawn many transient "_Generated_" sub-worlds — higher GObjects index, but
    // OwningGameInstance == 0. Only the real game world has a non-null OwningGameInstance.
    // So: by index DESCENDING, take the first match whose OwningGameInstance is non-null;
    // if that property can't be located or none qualifies, fall back to the highest index.
    std::sort(matches.begin(), matches.end(),
              [](const Match& a, const Match& b) { return a.idx > b.idx; });

    int ogiOff = -1;
    {
        uintptr_t cls = 0;
        if (Macht::ReadSafe(matches[0].world + Grimoire::OFF_UOBJECT_CLASS, cls) && cls)
            ogiOff = FindPropertyOffsetByName(cls, "OwningGameInstance");
    }

    const Match* chosen = nullptr;
    const char* how = "highest-index";
    if (ogiOff >= 0) {
        for (const Match& m : matches) {
            uintptr_t ogi = 0;
            if (Macht::ReadSafe(m.world + ogiOff, ogi) && ogi >= 0x10000) {
                chosen = &m;
                how = "active (OwningGameInstance set)";
                break;
            }
        }
    }
    if (!chosen) chosen = &matches[0];   // fallback: highest index

    Sein::Info("SCAN:GWld", "ExtraScanGWorld: GWorld at 0x%llX -> UWorld 0x%llX (index=%d, %zu candidate(s), %s)",
             (unsigned long long)chosen->slot, (unsigned long long)chosen->world,
             chosen->idx, matches.size(), how);
    return chosen->slot;
}

// ============================================================
// RecoverGWorldViaEngine — gap-fill when ExtraScanGWorld finds no static slot.
//
// Some titles keep no static .data pointer to the live UWorld in the main module
// (the world pointer lives only behind the engine's runtime objects, or in a
// separately-loaded engine DLL). ExtraScanGWorld then returns 0. Instead of a
// static module slot we return the address of the engine's LIVE "current world"
// pointer field: GEngine -> GameViewport -> &World. UGameViewportClient::World is
// updated by the engine on level transitions, so a single deref of this slot
// always yields the current UWorld — exactly how every GWorld consumer reads it
// (DerefWorld() / ReadSafe(GWorld, uworld)).
//
// GEngine is identified by a reflected member, not a class name: the (sole) live
// non-CDO object whose class exposes a "GameViewport" object property with a
// non-null value. Class names vary (UGameEngine or a game subclass), but the
// member name is a stable UE member; FindPropertyOffsetByName makes the offset
// version-independent.
// ============================================================
// Find the live GEngine object: the (sole) non-CDO whose class exposes a
// "GameViewport" object property with a non-null value. Class names vary
// (UGameEngine or a game subclass), but the member is a stable UE member, so
// FindPropertyOffsetByName makes the offset version-independent. Walks GObjects
// once, resolving the GameViewport offset PER DISTINCT CLASS (cached) so
// non-engine classes are walked at most once (cached -1 = skip).
// Optionally outputs the GameViewport pointer + its offset. Returns 0 if none.
// Shared by RecoverGWorldViaEngine (GWorld recovery) and FindGameEngine
// (Live Walker "Start from GameEngine").
// &GEngine as resolved by FindGEngineSlot during FindAll. 0 = not resolved.
// Declared here (rather than next to FindGEngineSlot) because BOTH engine consumers
// below it — FindLiveGameEngine and, through it, RecoverGWorldViaEngine — take the
// fast path off it.
static uintptr_t s_gengineSlot = 0;

static uintptr_t FindLiveGameEngine(uintptr_t* outViewport, int* outGvOff) {
    if (outViewport) *outViewport = 0;
    if (outGvOff) *outGvOff = -1;

    // Fast path: &GEngine came from an AOB, so the live engine is one deref away and we
    // can skip walking the whole object pool. The slot is restart-stable but its VALUE is
    // not, so re-read and re-check the reflected member every call rather than caching it.
    if (s_gengineSlot) {
        uintptr_t engine = 0;
        if (Macht::ReadSafe(s_gengineSlot, engine) && Grimoire::IsUserspacePointer(engine)) {
            uintptr_t cls = 0;
            if (Macht::ReadSafe(engine + Grimoire::OFF_UOBJECT_CLASS, cls) && cls) {
                int off = FindPropertyOffsetByName(cls, "GameViewport");
                if (off >= 0) {
                    uintptr_t vp = 0;
                    Macht::ReadSafe(engine + static_cast<uintptr_t>(off), vp);
                    if (vp) {
                        if (outViewport) *outViewport = vp;
                        if (outGvOff) *outGvOff = off;
                        return engine;
                    }
                }
            }
        }
        // Slot present but the engine is not live yet (early boot / between maps) —
        // fall through to the pool walk rather than reporting "no engine".
    }

    int32_t count = Aura::GetCount();
    if (count <= 0) return 0;

    std::unordered_map<uintptr_t, int> gvOffByClass;
    for (int32_t i = 0; i < count; ++i) {
        uintptr_t obj = Aura::GetByIndex(i);
        if (!obj) continue;
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        int off;
        auto it = gvOffByClass.find(cls);
        if (it != gvOffByClass.end()) {
            off = it->second;
        } else {
            off = FindPropertyOffsetByName(cls, "GameViewport");
            gvOffByClass.emplace(cls, off);
        }
        if (off < 0) continue;                       // not a UEngine-derived class

        // Skip CDOs (Default__GameEngine has the property too but a null viewport).
        uint32_t nameIdx = 0;
        if (Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, nameIdx)) {
            std::string nm = Serie::GetString(nameIdx);
            if (nm.find("Default__") != std::string::npos) continue;
        }

        uintptr_t vp = 0;
        if (Macht::ReadSafe(obj + off, vp) && vp >= 0x10000) {
            if (outViewport) *outViewport = vp;
            if (outGvOff) *outGvOff = off;
            return obj;                               // first live engine wins
        }
    }
    return 0;
}

uintptr_t RecoverGWorldViaEngine() {
    Sein::Info("SCAN:GWld", "RecoverGWorldViaEngine: no static slot — trying GEngine->GameViewport->World...");

    int32_t count = Aura::GetCount();
    if (count <= 0) {
        Sein::Warn("SCAN:GWld", "RecoverGWorldViaEngine: ObjectArray not initialized (count=%d)", count);
        return 0;
    }

    // Step 1: find the live GEngine + its GameViewport (shared helper).
    uintptr_t viewport = 0;
    int gvOff = -1;
    uintptr_t engine = FindLiveGameEngine(&viewport, &gvOff);
    if (!engine || !viewport) {
        Sein::Warn("SCAN:GWld", "RecoverGWorldViaEngine: no live GEngine with a non-null GameViewport found");
        return 0;
    }
    Sein::Info("SCAN:GWld", "RecoverGWorldViaEngine: GEngine=0x%llX GameViewport=0x%llX (GameViewport off=0x%X)",
               (unsigned long long)engine, (unsigned long long)viewport, gvOff);

    // Helper: does *slot deref to a UObject whose class FName is "World"?
    auto derefsToWorld = [](uintptr_t slot) -> bool {
        uintptr_t w = 0;
        if (!Macht::ReadSafe(slot, w) || w < 0x10000) return false;
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(w + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) return false;
        uint32_t cn = 0;
        return Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, cn) && Serie::GetString(cn) == "World";
    };

    uintptr_t vpCls = 0;
    if (!Macht::ReadSafe(viewport + Grimoire::OFF_UOBJECT_CLASS, vpCls) || !vpCls) {
        Sein::Warn("SCAN:GWld", "RecoverGWorldViaEngine: GameViewport has no readable class");
        return 0;
    }

    // Step 2: prefer the reflected "World" property on the viewport.
    int worldOff = FindPropertyOffsetByName(vpCls, "World");
    if (worldOff >= 0 && derefsToWorld(viewport + (uintptr_t)worldOff)) {
        uintptr_t slot = viewport + (uintptr_t)worldOff;
        Sein::Info("SCAN:GWld", "RecoverGWorldViaEngine: World reflected at off=0x%X -> slot=0x%llX",
                   worldOff, (unsigned long long)slot);
        return slot;
    }

    // Step 2b: UGameViewportClient::World is a private member in many builds (not reflected).
    // Probe the viewport object's pointer-aligned fields for one that points at a class-"World"
    // object. Bound the scan to the class PropertiesSize (fallback cap if unreadable).
    int32_t vpSize = 0;
    Macht::ReadSafe(vpCls + DynOff::USTRUCT_PROPSSIZE, vpSize);
    if (vpSize <= 0 || vpSize > 0x4000) vpSize = 0x800;
    for (int32_t off = 0; off + (int32_t)sizeof(uintptr_t) <= vpSize; off += (int32_t)sizeof(uintptr_t)) {
        if (derefsToWorld(viewport + (uintptr_t)off)) {
            uintptr_t slot = viewport + (uintptr_t)off;
            Sein::Info("SCAN:GWld", "RecoverGWorldViaEngine: World probed at off=0x%X -> slot=0x%llX",
                       off, (unsigned long long)slot);
            return slot;
        }
    }

    Sein::Warn("SCAN:GWld", "RecoverGWorldViaEngine: GameViewport has no UWorld* field (size=0x%X)", vpSize);
    return 0;
}

// ============================================================
// FindGEngineSlot — resolve &GEngine (the static slot) by AOB.
//
// Ordering contract: this MUST run after GObjects + GNames + offset validation,
// because ValidateGEngineSlot derefs the candidate and asks the reflected class for a
// "GameViewport" property. That is deliberate — it is the same version-independent test
// FindLiveGameEngine uses, and it is what stops a decoy .data global from being accepted
// (unlike the SparseDelegates validator, which on an EMPTY map can only range-check two ints —
// its UObject-key content check needs a live element).
//
// Why the SLOT and not just the object: FindLiveGameEngine walks the entire GObjects pool
// resolving a property offset per class. With the slot that becomes one deref. More
// importantly a slot is restart-stable, so a CE symbol registered against it auto-follows
// engine recreation — the same property that makes the GWorld AOB worth having.
// ============================================================
static ScanReport  s_gengineReport;
static const char* s_gengineMethod = "not_found";

static bool ValidateGEngineSlot(uintptr_t slotAddr) {
    if (!slotAddr) return false;

    uintptr_t engine = 0;
    if (!Macht::ReadSafe(slotAddr, engine)) return false;
    if (!Grimoire::IsUserspacePointer(engine)) return false;

    // A live UEngine is a heap UObject: its vtable must point into a loaded module.
    uintptr_t vt = 0;
    if (!Macht::ReadSafe(engine, vt) || !Grimoire::IsUserspacePointer(vt)) return false;

    uintptr_t cls = 0;
    if (!Macht::ReadSafe(engine + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) return false;
    if (!Grimoire::IsUserspacePointer(cls)) return false;

    // The discriminator: only UEngine and its subclasses expose a "GameViewport"
    // object property. Class NAMES vary (UGameEngine or a game subclass), the member
    // does not.
    int gvOff = FindPropertyOffsetByName(cls, "GameViewport");
    if (gvOff < 0) return false;

    // A non-null viewport additionally proves this is the ACTIVE engine rather than a
    // CDO. Do not require it: FindAll can legitimately run before the viewport exists.
    uintptr_t viewport = 0;
    Macht::ReadSafe(engine + static_cast<uintptr_t>(gvOff), viewport);

    Sein::Info("SCAN:Eng", "ValidateGEngineSlot: slot=0x%llX -> engine=0x%llX gvOff=0x%X viewport=0x%llX",
               static_cast<unsigned long long>(slotAddr),
               static_cast<unsigned long long>(engine), gvOff,
               static_cast<unsigned long long>(viewport));
    return true;
}

// Would a CE script replaying the published triple land on the address we actually
// resolved?
//
// This asks the question DIRECTLY rather than inferring it from the resolve enum, because
// the enum structurally cannot answer it. `IsCeReplayableAob` is a necessary condition —
// `pattern` has to be bytes and the triple has to be meaningful — but it is a compile-time
// property of the FORM, and two runtime facts sit underneath it:
//
//   * RipBoth has two arms. The direct arm resolves to the RIP target, which is exactly
//     what CE recomputes; the deref arm resolves one load FURTHER, which the triple has no
//     way to express. Every GWorld entry in the table is RipBoth, so this is the live case,
//     not a hypothetical.
//   * `adjustment` is applied before validation and does not appear in the triple at all,
//     so a winner that only validated at `target + adjustment` publishes a triple pointing
//     at `target`. No GWorld/GEngine entry carries one today; that is a fact about the
//     table this month, not an invariant, and nothing enforces it.
//
// Replaying is cheap (one SEH-guarded 4-byte read of memory we just scanned) and it fails
// CLOSED: if the read fails, ResolveRIP returns 0, 0 never equals a validated address, and
// the triple is withheld — the same outcome as a symbol-export winner.
// [AOBM-GWORLD-GENAOB] The `adjustment` a CE symbol script must add after decoding the winner's RIP target -- 0
// for any signature that is not RIP-decoded (exports, call-follow), where the field means nothing.
static int SignatureAdjustment(const ScanReport& rep) {
    const AobSignature* s = rep.winningSig;
    if (!s || !rep.finalAddress) return 0;
    return (s->resolve == AobResolve::RipDirect || s->resolve == AobResolve::RipBoth) ? s->adjustment : 0;
}

static bool CeReplayMatchesResolved(const ScanReport& rep) {
    const AobSignature* s = rep.winningSig;
    if (!s || !rep.finalAddress || !rep.scanAddr) return false;
    if (!IsCeReplayableAob(s->resolve)) return false;
    const uintptr_t replay =
        Macht::ResolveRIP(rep.scanAddr + s->instrOffset, s->opcodeLen, s->totalLen);
    return replay != 0 && replay == rep.finalAddress;
}

// Copy the GEngine scan metadata out of s_gengineReport. Shared by FindAll and
// ResolveGEngineDeferred so the deferred re-run publishes exactly what the eager path would —
// otherwise a deferred win would resolve the address but leave the CE-export AOB triple empty.
static void PublishGEngineMetadata(EnginePointers& out) {
    out.gengineMethod    = s_gengineMethod;
    out.genginePatternId = s_gengineReport.winningId;
    out.gengineScanAddr  = s_gengineReport.scanAddr;
    out.gengineAob    = nullptr;
    out.gengineAobPos = 0;
    out.gengineAobLen = 0;
    // [AOBM-EXPORT-GWORLD-AOB] A symbol-export winner has no triple, but its export name is a symbol CE can use.
    out.gengineExport = (s_gengineReport.winningSig &&
                         s_gengineReport.winningSig->resolve == AobResolve::SymbolExport)
                        ? s_gengineReport.winningSig->pattern : nullptr;
    // Same replayability gate as the GWorld triple above — a symbol/call-follow winner
    // is a perfectly good way for US to find &GEngine, and a useless thing to hand CE.
    if (auto* es = s_gengineReport.winningSig; es && CeReplayMatchesResolved(s_gengineReport)) {
        out.gengineAob    = es->pattern;
        out.gengineAobPos = es->instrOffset + es->opcodeLen;
        out.gengineAobLen = es->instrOffset + es->totalLen;
    } else if (s_gengineReport.winningSig && IsCeReplayableAob(s_gengineReport.winningSig->resolve)) {
        LOG_WARN("[GEngine] %s resolved 0x%llX but replaying its published AOB triple does not "
                 "reproduce it — withholding the triple rather than exporting one CE cannot honour",
                 s_gengineReport.winningId,
                 static_cast<unsigned long long>(s_gengineReport.finalAddress));
    }
}

uintptr_t FindGEngineSlot() {
    s_gengineReport = ScanReport{};
    s_gengineReport.targetName = "GEngine";
    s_gengineMethod = "not_found";

    // ValidateGEngineSlot asks the reflected class for a "GameViewport" property. That needs
    // BOTH the dynamic FField/UStruct offsets (DynOff) and a live FNamePool (Serie::GetString),
    // and neither exists yet while FindAll is running — ValidateAndFixOffsets and the FNamePool
    // init both happen AFTER it. So every candidate would be rejected and the ~0.2-0.7 s AVX2 pass
    // would be pure waste -- and "&GEngine — AOB not found" would be the answer on every game while
    // the patterns themselves are fine, their correct candidates all thrown away here. Bail out
    // cheaply instead, and let ResolveGEngineDeferred re-run the scan once the offsets land.
    // Gate on PROBE-RAN, not on VALIDATED: this exists only to order us after offset
    // detection. Using the strict flag would lose &GEngine on every build where
    // detection gives up on defaults.
    if (!DynOff::bOffsetsProbeRan.load(std::memory_order_acquire)) {
        s_gengineMethod = "deferred";
        Sein::Info("SCAN:Eng", "FindGEngineSlot: deferred — dynamic offsets not validated yet "
                               "(re-runs after ValidateAndFixOffsets)");
        return 0;
    }

    uintptr_t result = ScanForTarget(
        Sig::GENGINE_PATTERNS, std::size(Sig::GENGINE_PATTERNS),
        ValidateGEngineSlot, s_gengineReport, /*tryMultiModule=*/true,
        /*producesAnchor=*/false, /*hintPatternId=*/nullptr);

    LogScanReport(s_gengineReport);

    if (result) {
        s_gengineMethod = ScanMethodFor(s_gengineReport);
        Sein::Info("SCAN:Eng", "FindGEngineSlot: &GEngine = 0x%llX",
                   static_cast<unsigned long long>(result));
    } else {
        Sein::Warn("SCAN:Eng", "FindGEngineSlot: no pattern validated "
                               "(non-critical — FindGameEngine falls back to the GObjects walk)");
    }
    return result;
}

uintptr_t ResolveGEngineDeferred(EnginePointers& out) {
    if (out.GEngine) return out.GEngine;   // already resolved eagerly — nothing to redo

    // Offset detection can itself fail (ValidateAndFixOffsets returned false). Say so rather
    // than emitting FindGEngineSlot's "re-runs after ValidateAndFixOffsets" a second time,
    // which would point at a step that has already been and gone.
    if (!DynOff::bOffsetsProbeRan.load(std::memory_order_acquire)) {
        s_gengineMethod = "not_found";
        Sein::Warn("SCAN:Eng", "ResolveGEngineDeferred: offsets never validated — cannot "
                               "reflect 'GameViewport', so &GEngine stays unresolved");
        PublishGEngineMetadata(out);
        return 0;
    }

    uintptr_t slot = FindGEngineSlot();
    s_gengineSlot = slot;
    out.GEngine   = slot;
    PublishGEngineMetadata(out);
    return slot;
}

// Resolve the live GEngine object for the Live Walker "Start from GameEngine"
// root + validate its standard pointer members. Detection is by reflected
// member (GameViewport), NOT by class name, so it works across UE versions and
// game-specific UGameEngine subclasses. A meaningful (non-null) GameInstance is
// the extra "this is the active engine" signal the UI surfaces.
GameEngineInfo FindGameEngine() {
    GameEngineInfo info;

    uintptr_t viewport = 0;
    // FindLiveGameEngine already takes the &GEngine fast path when the AOB resolved it.
    uintptr_t engine = FindLiveGameEngine(&viewport, nullptr);
    if (!engine) {
        Sein::Warn("SCAN:Eng", "FindGameEngine: no live GEngine with a non-null GameViewport found");
        return info;
    }
    info.engineAddr     = engine;
    info.gameViewportOk = (viewport != 0);

    uintptr_t cls = 0;
    if (Macht::ReadSafe(engine + Grimoire::OFF_UOBJECT_CLASS, cls) && cls) {
        info.classAddr = cls;
        uint32_t cn = 0;
        if (Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, cn))
            info.className = Serie::GetString(cn);

        // Validate a meaningful GameInstance pointer (reflected member, non-null).
        int giOff = FindPropertyOffsetByName(cls, "GameInstance");
        if (giOff >= 0) {
            uintptr_t gi = 0;
            if (Macht::ReadSafe(engine + static_cast<uintptr_t>(giOff), gi) && gi >= 0x10000)
                info.gameInstanceOk = true;
        }
    }

    Sein::Info("SCAN:Eng", "FindGameEngine: GEngine=0x%llX class='%s' viewportOk=%d instanceOk=%d",
               (unsigned long long)engine, info.className.c_str(),
               info.gameViewportOk ? 1 : 0, info.gameInstanceOk ? 1 : 0);
    return info;
}

// What a fresh detection settles: the version, or a guess where it found none, and how far either is to be trusted.
static void SettleDetectedVersion(EnginePointers& out, const VersionScanResult& dr, const PublisherEntry* publisher) {
    out.UEVersion        = dr.version;
    out.bVersionDetected = (dr.version != 0);
    out.bUserOverride    = false;
    // Tier 3 hits are not zero — they are real string matches — but the bare-pattern
    // path is far more fragile than Tier 1/2, so flag them as low-confidence.
    out.bLowConfidence   = (dr.tier == 3);

    if (out.UEVersion == 0) {
        // Detection failed completely. Bias the fallback by publisher when possible.
        if (publisher) {
            out.UEVersion = publisher->biasFallback;
            out.bLowConfidence = true;
            LOG_WARN("FindAll: UE detection failed — using publisher (%s) bias fallback %u",
                     publisher->thumbprint, out.UEVersion);
        } else {
            out.UEVersion = 504;
            out.bLowConfidence = true;
            LOG_WARN("FindAll: UE version detection failed — using default %u",
                     out.UEVersion);
        }
    }

    // Final pass: a publisher thumbprint match unconditionally flags low confidence.
    // We have direct evidence the publisher ships unreliable version strings (SquareEnix),
    // so the badge must always nudge the user toward setting an override — even when
    // detection produced a clean Tier 1 / Tier 2 hit, since those strings can come from
    // bundled SDKs (PhysX, etc.) rather than the actual engine.
    //
    // Scoped to versions at or above the support floor. Below it the version is not a
    // fragile guess to be second-guessed, it is a refusal — and because the too-old gate
    // requires !bLowConfidence, an unconditional rule here would let a thumbprinted
    // publisher's pre-UE4 title defeat the gate. No behavioural change for any supported
    // game: the needle table floors at 4.18 and the PE-resource path at 400+minor, so the
    // only ways to land below 411 are the 4.0-4.10 resource branch and the UE3 sentinel.
    if (publisher && out.UEVersion >= Grimoire::MIN_SUPPORTED_UE_VERSION) {
        out.bLowConfidence = true;
    }

    LOG_INFO("FindAll: UE Version = %u (tier=%d, detected=%s, lowConfidence=%s, publisher=%s)",
             out.UEVersion, dr.tier,
             out.bVersionDetected ? "yes" : "no",
             out.bLowConfidence   ? "yes" : "no",
             publisher ? publisher->thumbprint : "-");
}

bool FindAll(EnginePointers& out, ScanProgressFn progress) {
    LOG_INFO("FindAll: Starting global pointer scan...");

    // Compute PE hash early — needed for hint cache lookup
    ComputePEHash(out.peHash, sizeof(out.peHash));
    LOG_INFO("FindAll: PE hash = %s", out.peHash);

    // [SCAN-LINKER-LOG-2026-11-19] What built the game and what hosts it: the first questions when the AOBs miss.
    s_mainLinker = Macht::ClassifyMainModuleLinker();
    LOG_INFO("FindAll: main module linker = %s (Rich header %s, linker %u.%02u, %u debug entries%s)",
             Macht::LinkerKindName(s_mainLinker.kind), s_mainLinker.rich ? "yes" : "no",
             static_cast<unsigned>(s_mainLinker.linkerMajor), static_cast<unsigned>(s_mainLinker.linkerMinor),
             s_mainLinker.debugEntries, s_mainLinker.msvcDebugEntry ? ", VC_FEATURE / POGO among them" : "");
    std::string wineHost;
    const std::string wine = WineVersion(wineHost);
    if (!wine.empty()) {
        LOG_INFO("FindAll: running under Wine %s%s%s", wine.c_str(), wineHost.empty() ? "" : " on ", wineHost.c_str());
    }

    // Load hint cache: previously-winning pattern IDs for this game version
    auto hints = Flamme::LoadHints(out.peHash);

    // UE version detection — priority order:
    //   1. User-set persistent override (from HintCache, set via UI) — always wins.
    //   2. Cached detection from a previous scan whose logic rev matches the current DLL.
    //   3. Fresh detection (PE VERSIONINFO + Tier 1/2 string scan + Tier 3 anchored fallback).
    //   4. Hard fallback (504 by default, or publisher-biased if we can identify the shipper).
    //
    // DetectVersion() is cheap behind its needle gate, so this cache is a convenience, not
    // load-bearing. The version is NOT used during
    // AOB scanning (completely version-agnostic), only post-scan for DynOff offset selection.
    // Structural findings (UE4 TNameEntryArray, hash-prefixed headers) override the version
    // later anyway, so a cached value is safe.
    //
    // Cache-reuse policy: trust the cached version for ANY same-peHash game —
    // including publisher-stripped ones (SquareEnix) and inferred/low-confidence results —
    // as long as it was stamped by the current detection-logic rev (kVersionDetectLogicRev).
    // DetectVersionDetailed scans the module's STATIC image, so the same binary always yields
    // the same answer; re-running it every launch only burns time. The cached versionDetected /
    // lowConfidence flags are restored verbatim, so the UI badge (and the "set an override"
    // nudge for stripped/forked engines) stays exactly as honest as a fresh detection. A logic
    // change → bump kVersionDetectLogicRev → every cache re-detects once and re-stamps.
    if (progress) progress(1, "Detecting UE version...");

    // Probe publisher (cheap, just PE info) regardless of cached state — useful for UI display
    // and as a tiebreaker when detection runs.
    const PublisherEntry* publisher = DetectPublisherFromPE();
    out.publisherThumbprint = publisher ? publisher->thumbprint : nullptr;

    // Apply per-game GameThreadDispatch invoke-timeout override (if user set one).
    // Done early so any UFunction call placed before scan completion uses the right
    // timeout. Default (Stark::kDefaultInvokeTimeoutMs) was already in effect; this
    // bumps it if the JSON cache has a value.
    if (hints.hasInvokeTimeoutOverride && hints.invokeTimeoutMs > 0) {
        Stark::SetInvokeTimeoutMs(hints.invokeTimeoutMs);
        LOG_INFO("FindAll: Applied invoke timeout override: %dms", hints.invokeTimeoutMs);
    }

    if (hints.hasUserOverride && hints.userOverrideVersion != 0) {
        out.UEVersion = hints.userOverrideVersion;
        out.bVersionDetected = true;     // user is the source of truth — surface as confident
        out.bUserOverride    = true;
        out.bLowConfidence   = false;
        LOG_INFO("FindAll: UE Version = %u (USER OVERRIDE — persistent for this game)",
                 out.UEVersion);
    } else if (Flamme::CachedDetectionTrusted(hints, kVersionDetectLogicRev)) {
        // Reuse the cached version (skip the slow memory string scan) whenever it was stamped
        // by the current detection-logic rev — regardless of publisher or confidence. The same
        // binary produces the same detection deterministically, so a re-scan only wastes time.
        // Restore the cached confidence so the UI badge / override nudge survive (versionDetected
        // verbatim; lowConfidence cached OR live-publisher, see below).
        out.UEVersion        = hints.ueVersion;
        out.bVersionDetected = hints.versionDetected;
        out.bUserOverride    = false;
        // Restore the cached low-confidence flag, but ALSO force it live whenever a publisher
        // thumbprint matched — DetectPublisherFromPE ran above (cheap, PE-only) and a publisher
        // match means unreliable version strings, so the badge must always nudge toward an override.
        // Applying it live (not just from cache) keeps the badge honest even if the publisher table
        // gains a new shipper after this game was already cached.
        //
        // The >= MIN_SUPPORTED guard (inside Flamme::CachedLowConfidence) mirrors the identical
        // rule in the fresh-detection branch below, and it MUST be here too: this is the branch
        // that runs on every launch after the first, so guarding only the fresh path would gate a
        // pre-UE4 game correctly once and then silently un-gate it from launch 2 onward. Publisher
        // bias exists to flag an UNRELIABLE version STRING; it has nothing to say about a version
        // we refused outright.
        out.bLowConfidence   = Flamme::CachedLowConfidence(hints, publisher != nullptr);
        LOG_INFO("FindAll: UE Version = %u (cached, rev=%u, detected=%s, lowConf=%s) — skipped DetectVersion",
                 out.UEVersion, hints.versionDetectRev,
                 out.bVersionDetected ? "yes" : "no",
                 out.bLowConfidence   ? "yes" : "no");
    } else {
        if (hints.hasVersionHint && hints.ueVersion != 0
            && hints.versionDetectRev != kVersionDetectLogicRev) {
            LOG_INFO("FindAll: Cached version %u was stamped by logic rev %u (current %u) — "
                     "re-detecting once and re-stamping.",
                     hints.ueVersion, hints.versionDetectRev, kVersionDetectLogicRev);
        }

        SettleDetectedVersion(out, DetectVersionDetailed(), publisher);
    }

    // ── Too-old gate ────────────────────────────────────────────────────────
    // Two distinct refusals share this one exit, distinguished by the version number alone:
    //
    //  (a) UE 4.0-4.10 — the right engine family, a version too old. Pre-4.11 predates
    //      FUObjectItem entirely, but in TWO different shapes and for two different reasons:
    //      4.8-4.10 put ObjObjects in a TStaticIndirectArrayThreadSafeRead of raw UObjectBase*
    //      (stride 8) with an INLINE chunk table, which ArrayLayout cannot express at all;
    //      <=4.7 used a plain flat TArray<UObjectBase*> at FUObjectArray+0x10, which ArrayLayout
    //      CAN express (Flat-Base with Num/Max transposed) and which is blocked instead by the
    //      stride-8 element — 8 is not one of our stride candidates, and every candidate that
    //      IS in the list would alias onto it. Nothing at or below 4.7 has ever been run: no
    //      oracle, no pattern, so that half is reasoned, not measured. Verified against Epic's
    //      source: 4.7 is the flat TArray, 4.8 introduces the indirect array;
    //      4.10.2 has no FUObjectItem; 4.11.0 introduces
    //      it (16 bytes, ClusterAndFlags packed). Reachable ONLY through a VERSIONINFO reading —
    //      the memory needle table floors at "4.18." and can never go below it — and it is rare:
    //      IS Defense (4.10.2, 2016) is a title that reports a 4.0-4.10 version.
    //      The other 4.10 evidence is the two reference builds in the AOB corpus, see Himmel.h's
    //      provenance block.
    //
    //  (b) UEVersion == PRE_UE4_SENTINEL_VERSION — positively identified as pre-UE4 (UE3) by
    //      CountPreUE4Markers. A different object model, not an older version of this one: no
    //      FUObjectArray, no FNamePool, and UObject::Class/Name nowhere near the offsets the
    //      validators hardcode. Without this case such a game falls through the gate entirely
    //      (its PE version is a GAME version like 1.0.x, so detection returns 0 and the
    //      fallback guesses 5.4 — above the floor), and pays a full pattern sweep to reach
    //      "no winner" plus a "set an override" nudge that can never help.
    //
    // Deliberately gated on a CONFIDENT detection only. A low-confidence or publisher-biased
    // version is a guess, and a user override is the user's call — misreading a working game as
    // "too old" and refusing to scan it is a far worse failure than wasting four seconds.
    //
    // That gate is only as good as what counts as confident. A single uncorroborated
    // VS_FIXEDFILEINFO field is not, and the memory scan cannot corroborate a version under
    // 4.18; reaching here with case (a) means the resources corroborated the reading — the
    // exe's ProductVersion is the engine's own build string naming the same version, or a
    // CrashReportClient agrees with the exe — see DetectVersionDetailed [VER-410-GATE].
    // Case (b): the pre-UE4 sentinel is a POSITIVE 2-of-4 marker identification and is
    // deliberately tier 1.
    if (Grimoire::RefusedAsTooOld(out.UEVersion, out.bVersionDetected, out.bLowConfidence, out.bUserOverride)) {
        out.bVersionTooOld = true;
        if (out.UEVersion == Grimoire::PRE_UE4_SENTINEL_VERSION) {
            LOG_WARN("FindAll: PRE-UE4 engine (Unreal Engine 3) — SKIPPING the scan. There is no "
                     "FUObjectArray, no FUObjectItem and no FNamePool in this binary, and its "
                     "UObject layout puts Class/Name nowhere near the offsets the validators "
                     "require, so no pattern, preset, override or Extra Scan can resolve "
                     "GObjects. This is a refusal by design, not a scan failure.");
        } else {
            LOG_WARN("FindAll: UE %u is older than the minimum supported %u — SKIPPING the scan. "
                     "Pre-4.11 has no FUObjectItem: 4.8-4.10 use a raw UObjectBase* array with an "
                     "inline chunk table, and 4.7 or older a flat TArray<UObjectBase*> of stride-8 "
                     "raw pointers. Neither is supported, and no pattern or preset can resolve "
                     "GObjects. Set a UE version override if this detection is wrong.",
                     out.UEVersion, Grimoire::MIN_SUPPORTED_UE_VERSION);
        }
        return true;   // not a failure — a clean, explained no-op
    }

    if (progress) progress(2, "Scanning GObjects...");
    ResetShiftedUObjectHead();
    out.GObjects = FindGObjects(hints.gobjectsPatternId.empty() ? nullptr
                                : hints.gobjectsPatternId.c_str());
    if (!out.GObjects && ShiftedUObjectHeadSeenAt()) {
        // [VND13-B1] Extra Scan validates through the same class chain, so it cannot recover this either.
        out.bUObjectHeadShifted = true;
        LOG_WARN("FindAll: GObjects REFUSED, not missing: the object array at 0x%llX was found, but its objects keep "
                 "ClassPrivate at +0x%X instead of +0x%X. This game's engine moved UObjectBase itself, which this DLL "
                 "does not support; no pattern, preset or Extra Scan can change that.",
                 static_cast<unsigned long long>(ShiftedUObjectHeadSeenAt()), kShiftedUObjectClassOffset,
                 Grimoire::OFF_UOBJECT_CLASS);
    } else if (!out.GObjects) {
        LOG_WARN("FindAll: Failed to find GObjects (will continue — Extra Scan may recover)");
    }

    if (progress) progress(3, "Scanning GNames...");
    out.GNames = FindGNames(hints.gnamesPatternId.empty() ? nullptr
                            : hints.gnamesPatternId.c_str());
    if (!out.GNames) {
        LOG_WARN("FindAll: Failed to find GNames (will continue — Extra Scan may recover)");
    }

    // Propagate UE4 TNameEntryArray detection state
    out.bUE4NameArray = g_isUE4NameArray;
    out.ue4StringOffset = g_ue4NameStringOffset;
    out.fnameEntryHeaderOffset = g_fnameEntryHeaderOffset;
    out.nameChunksOffset       = g_nameChunksOffset;
    out.namePayloadGap         = g_namePayloadGap;
    out.nameKeyTableCtx        = g_nameKeyTableCtx;

    // Propagate scan method info (how each pointer was found)
    out.gobjectsMethod = s_gobjectsMethod;
    out.gnamesMethod   = s_gnamesMethod;

    // --- Version inference from detection flags ---
    // Only apply if GNames was actually found (these flags are set during GNames scan)
    if (out.GNames) {
        if (out.bUE4NameArray && out.UEVersion >= 500) {
            LOG_WARN("FindAll: UE4 TNameEntryArray detected but version=%u (>= 500). "
                     "Overriding to 422 (UE4 pre-4.23)", out.UEVersion);
            out.UEVersion = 422;
        } else if (out.fnameEntryHeaderOffset == 4 && out.UEVersion >= 500) {
            LOG_WARN("FindAll: Hash-prefixed FNameEntry (hdrOff=4) suggests UE4.26 fork, "
                     "but version=%u. Overriding to 426", out.UEVersion);
            out.UEVersion = 426;
        }
    }

    // &GEngine — resolved BEFORE GWorld on purpose. It needs GObjects/GNames/offsets
    // (its validator asks the reflected class for "GameViewport"), and having it lets
    // GWorld's recovery path deref the engine instead of walking the whole object pool.
    if (progress) progress(4, "Scanning GEngine...");
    out.GEngine   = FindGEngineSlot();
    s_gengineSlot = out.GEngine;
    out.gengineMethod = s_gengineMethod;

    if (progress) progress(4, "Scanning GWorld...");
    out.GWorld = FindGWorld(hints.gworldPatternId.empty() ? nullptr
                            : hints.gworldPatternId.c_str());
    out.gworldMethod = s_gworldMethod;
    // GWorld is non-critical, just log

    // FSparseDelegateStorage::SparseDelegates — UE 4.23+ (sparse delegates were
    // introduced in 4.23). Was gated at >= 500 on the mistaken belief that 4.23-4.27 keyed
    // the outer map by FObjectKey; the DropIn 4.27.2 PDB shows a raw UObjectBase* key, and
    // SPARSE_ES2_1 resolves correctly on that build. Aura's walker now probes the live key
    // shape, so a genuinely FObjectKey-keyed build declines to walk instead of misreading.
    // Eagerly scanned here (instead of lazy-on-first-drill-down) so the Pointer panel can
    // display it. Cache is the same one used by Aura::WalkSparseDelegateBindings,
    // so first drill-down is O(1).
    if (out.UEVersion >= 423) {
        if (progress) progress(4, "Scanning FSparseDelegateStorage...");
        out.SparseDelegates = FindSparseDelegateStorage();
        out.sparseDelegatesMethod = s_sparseDelegatesMethod;
    }

    // --- AOB Usage Tracking: propagate scan stats ---
    out.gobjectsPatternId        = s_gobjectsReport.winningId;
    out.gnamesPatternId          = s_gnamesReport.winningId;
    out.gworldPatternId          = s_gworldReport.winningId;
    out.sparseDelegatesPatternId = s_sparseReport.winningId;
    out.gobjectsScanAddr         = s_gobjectsReport.scanAddr;
    out.gnamesScanAddr           = s_gnamesReport.scanAddr;
    out.gworldScanAddr           = s_gworldReport.scanAddr;
    out.sparseDelegatesScanAddr  = s_sparseReport.scanAddr;
    // [AOBM-EXPORT-SYM-REST] A symbol-export GObjects winner: its export is the CE symbol GenerateAob cannot make.
    out.gobjectsAdjustment = SignatureAdjustment(s_gobjectsReport);   // [AOBM-GWORLD-GENAOB]
    out.gnamesAdjustment   = SignatureAdjustment(s_gnamesReport);
    out.gobjectsExport = (s_gobjectsReport.winningSig &&
                          s_gobjectsReport.winningSig->resolve == AobResolve::SymbolExport)
                         ? s_gobjectsReport.winningSig->pattern : nullptr;

    // Aggregate the cancel verdict in ONE place, in the same block that already reads
    // all four reports, rather than at the four call sites — C++ has no `required`, and a
    // missed target would reintroduce hint destruction for that target only: quiet, per-game,
    // and invisible until someone notices a warm launch got slow. s_gengineReport is
    // deliberately absent: GEngine resolves outside FindAll and is not written to the cache.
    out.bScanCancelled = s_gobjectsReport.cancelled || s_gnamesReport.cancelled
                      || s_gworldReport.cancelled   || s_sparseReport.cancelled;

    ExtractScanStats(s_gobjectsReport, out.gobjectsPatternsTried, out.gobjectsPatternsHit);
    ExtractScanStats(s_gnamesReport,   out.gnamesPatternsTried,   out.gnamesPatternsHit);
    ExtractScanStats(s_gworldReport,   out.gworldPatternsTried,   out.gworldPatternsHit);

    // GWorld winning pattern AOB metadata (for CE symbol registration via CreateSymbolScript).
    // Published ONLY when the winner is a form CE can actually replay — see
    // IsCeReplayableAob. A SymbolExport winner (e.g. Satisfactory, which resolves
    // GWorld through ?GWorld@@3VUWorldProxy@@A) stores a mangled NAME here, and shipping it
    // as if it were a byte pattern makes the UI's "AOB available" checkbox light up for an
    // export in which every address then resolves to `??`.
    if (auto* ws = s_gworldReport.winningSig; ws && CeReplayMatchesResolved(s_gworldReport)) {
        out.gworldAob    = ws->pattern;
        out.gworldAobPos = ws->instrOffset + ws->opcodeLen;
        out.gworldAobLen = ws->instrOffset + ws->totalLen;
    } else if (s_gworldReport.winningSig &&
               IsCeReplayableAob(s_gworldReport.winningSig->resolve)) {
        // Every GWorld entry is RipBoth, so this is the deref arm (or a future adjustment)
        // winning — a real result for us, and a triple CE would resolve to the wrong address.
        LOG_WARN("[GWorld] %s resolved 0x%llX but replaying its published AOB triple does not "
                 "reproduce it (deref arm or adjustment) — withholding the triple rather than "
                 "exporting one CE cannot honour",
                 s_gworldReport.winningId,
                 static_cast<unsigned long long>(s_gworldReport.finalAddress));
    }
    // [AOBM-EXPORT-GWORLD-AOB] A symbol-export winner (Satisfactory's ?GWorld@@3VUWorldProxy@@A) gets no triple
    // above, but its export name is itself a restart-stable CE symbol, so publish that instead.
    out.gworldExport = (s_gworldReport.winningSig &&
                        s_gworldReport.winningSig->resolve == AobResolve::SymbolExport)
                       ? s_gworldReport.winningSig->pattern : nullptr;
    // Same triple for GEngine, so a GameEngine-rooted CE export can be AOB-wrapped
    // exactly like a GWorld-rooted one instead of baking in a stale UEngine* snapshot.
    // Shared with ResolveGEngineDeferred — GEngine is normally resolved THERE, not here,
    // because its validator needs offsets that do not exist yet at this point.
    PublishGEngineMetadata(out);

    LOG_INFO("FindAll: Complete — GObjects=0x%llX (%s), GNames=0x%llX (%s), GWorld=0x%llX (%s), Sparse=0x%llX (%s), GEngine=0x%llX (%s), UE=%u, UE4Names=%s, hdrOff=%d",
             static_cast<unsigned long long>(out.GObjects), out.gobjectsMethod,
             static_cast<unsigned long long>(out.GNames), out.gnamesMethod,
             static_cast<unsigned long long>(out.GWorld), out.gworldMethod,
             static_cast<unsigned long long>(out.SparseDelegates), out.sparseDelegatesMethod,
             static_cast<unsigned long long>(out.GEngine), out.gengineMethod,
             out.UEVersion,
             out.bUE4NameArray ? "yes" : "no",
             out.fnameEntryHeaderOffset);

    // Save scan results to hint cache for future acceleration
    {
        wchar_t exePathW[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exePathW, MAX_PATH);
        // Extract just the filename
        const wchar_t* slash = wcsrchr(exePathW, L'\\');
        const wchar_t* nameW = slash ? slash + 1 : exePathW;
        // Convert to UTF-8
        int sz = WideCharToMultiByte(CP_UTF8, 0, nameW, -1, nullptr, 0, nullptr, nullptr);
        std::string processName(sz > 0 ? sz - 1 : 0, '\0');
        if (sz > 0)
            WideCharToMultiByte(CP_UTF8, 0, nameW, -1, processName.data(), sz, nullptr, nullptr);
        // A cancelled scan must never reach the hint cache. Flamme::SaveResults writes
        // rec["gObjects"/"gNames"/"gWorld"] unconditionally from ptrs.*Method, and those stay
        // at their "not_found" reset value when the scan bailed early — while ExtractHint
        // refuses to load anything whose method is not "aob". So one impatient untick during a
        // cold scan would overwrite a good hint with a permanent "not_found" and cost every
        // later launch a full cold scan. That is strictly worse than the freeze the
        // cancellation exists to prevent, which is why these two ship together.
        //
        // Skipping the WHOLE save is deliberate rather than skipping the three scan fields:
        // version detection runs before the AOB phase and is uncancellable (see
        // DetectVersionDetailed), so it self-heals on the next launch at ~0.35 s.
        if (out.bScanCancelled) {
            LOG_WARN("FindAll: scan was CANCELLED — NOT writing the hint cache "
                     "(a partial run would overwrite good 'aob' hints with 'not_found')");
        } else {
            Flamme::SaveResults(out.peHash, out, processName.c_str());
        }
    }

    return true;
}

// ============================================================
// DetectUEnumNames — detect the UEnum::Names TArray offset, on first use or by the version ladder at init
//
// Strategy: Find a well-known UEnum object (ENetRole or EObjectFlags)
// in GObjects, then probe offsets 0x30..0x120 for a TArray header
// whose entries resolve to known enum value names.
// ============================================================

// Read the FName ComparisonIndex at addr and resolve to string (local helper)
static std::string ReadFNameStr(uintptr_t addr) {
    int32_t idx = 0;
    if (!Macht::ReadSafe(addr, idx)) return "";
    return Serie::GetString(idx);
}

// Read UObject::ClassPrivate name (compact helper, avoids UStructWalker dep)
static std::string GetObjectClassName(uintptr_t obj) {
    if (!obj) return "";
    uintptr_t cls = 0;
    Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls);
    if (!cls) return "";
    return ReadFNameStr(cls + Grimoire::OFF_UOBJECT_NAME);
}

// Read UObject::NamePrivate as string
static std::string GetObjectName(uintptr_t obj) {
    if (!obj) return "";
    return ReadFNameStr(obj + Grimoire::OFF_UOBJECT_NAME);
}

bool DetectUEnumNames(bool latchFailure) {
    // Already detected?
    if (DynOff::bUEnumNamesDetected.load(std::memory_order_acquire))
        return true;
    // [RESCAN-DECOY-REINIT] One search at a time, and never across ResetUEnumNamesDetection: a search that began on the
    // pool a GObjects replacement retired latches before the reset clears it, or starts after on the new pool.
    std::lock_guard<std::mutex> enumLock(s_enumNamesMutex);
    if (DynOff::bUEnumNamesDetected.load(std::memory_order_acquire))
        return true;

    Sein::Info("DYNO:Enum", "DetectUEnumNames: Searching for known enums in GObjects...");

    // Candidate enum names to search for, with expected value count ranges
    // and a verification substring that should appear in the first few entry names.
    struct EnumCandidate {
        const char* name;           // UEnum object name
        int         minCount;       // Expected min TArray count
        int         maxCount;       // Expected max TArray count
        const char* verifySubstr;   // Substring to find in entry FNames
    };
    static const EnumCandidate candidates[] = {
        { "ENetRole",       4, 10, "ROLE_" },
        { "EObjectFlags",   5, 50, "RF_" },
        { "EPropertyFlags", 5, 80, "CPF_" },
    };

    // Search GObjects for each candidate
    // [P1-ENUMNAMES] A search a cancel cut short proves nothing, so it must not latch FAILED below.
    bool searchAborted = false;
    for (const auto& cand : candidates) {
        uintptr_t enumAddr = 0;

        const bool walked = Aura::ForEach([&](int32_t /*idx*/, uintptr_t obj) -> bool {
            std::string clsName = GetObjectClassName(obj);
            if (clsName != "Enum" && clsName != "UserDefinedEnum")
                return true; // continue

            std::string objName = GetObjectName(obj);
            if (objName == cand.name) {
                enumAddr = obj;
                return false; // stop
            }
            return true; // continue
        });
        if (!walked) searchAborted = true;

        if (!enumAddr) {
            Sein::Debug("DYNO:Enum", "  '%s' not found in GObjects", cand.name);
            continue;
        }

        Sein::Info("DYNO:Enum", "  Found '%s' at 0x%llX, probing for Names offset...",
            cand.name, static_cast<unsigned long long>(enumAddr));

        // Probe offsets 0x30..0x120 (step 8). At each, try BOTH the legacy
        // TArray<TPair<FName,int64>> layout AND the UE5.7+ FNameData
        // struct-of-arrays (Neu disambiguates which one parses) — version-number
        // gating alone is unreliable on forked engines, so we validate by reading
        // the actual member FNames (same as before, format-agnostic now).
        auto readMem = [](uintptr_t a, void* o, size_t n) -> bool {
            return Macht::ReadBytesSafe(a, o, n);
        };
        const int fnameSize = DynOff::SizeofFName();
        // [VND583-04] The legacy pair's geometry. UE 4.9-4.14 declare TPair<FName, uint8>, 4.15+
        // TPair<FName, int64>: the version's own width is tried first, then the other, and a
        // width's stride follows alignof(FName) (measured when Ubel has measured it).
        const unsigned ver = g_cachedUEVersion;
        const int measuredAlign = DynOff::FNAME_ALIGN_MEASURED.load(std::memory_order_acquire);
        const int fnameAlign = measuredAlign > 0 ? measuredAlign
                                                 : DynOff::FNameAlignFor(ver, DynOff::bCasePreservingName);
        const int ruleWidth = Neu::PickLegacyValueSize(false, false, ver);
        const int widths[2] = { ruleWidth, ruleWidth == 1 ? 8 : 1 };

        // Read the first few members and count the FNames that resolve to the expected substring.
        auto verifyNames = [&](const Neu::EnumNamesLayout& layout) -> int {
            int verified = 0;
            const int32_t toCheck = (std::min)(layout.count, 5);
            for (int32_t i = 0; i < toCheck; ++i) {
                int32_t nameIdx = 0;
                int64_t val = 0;
                if (!Neu::ReadEntry(readMem, layout, i, nameIdx, val)) break;

                std::string entryName = Serie::GetString(nameIdx);
                if (entryName.empty()) continue;

                // Check for printable ASCII (basic sanity)
                bool allAscii = true;
                for (char c : entryName) {
                    if (c < 0x20 || c > 0x7E) { allAscii = false; break; }
                }
                if (!allAscii) continue;

                // Check for verification substring
                if (entryName.find(cand.verifySubstr) != std::string::npos) {
                    ++verified;
                }
            }
            return verified;
        };

        for (int off = 0x30; off <= 0x120; off += 8) {
            Neu::EnumNamesLayout layout;
            if (!Neu::DetectLayout(readMem, enumAddr + off, fnameSize, 16384, layout))
                continue;

            // Validate count range
            if (layout.count < cand.minCount || layout.count > cand.maxCount) continue;

            const bool legacy = layout.format == Neu::EnumNamesFormat::Legacy;
            int verified = 0;
            for (int w = 0; w < (legacy ? 2 : 1) && verified < 2; ++w) {
                if (legacy) {
                    layout.valueSize    = widths[w];
                    layout.legacyStride = static_cast<int>(Neu::LegacyStrideFor(fnameSize, widths[w], fnameAlign));
                }
                verified = verifyNames(layout);
            }

            if (verified >= 2) {
                // [VND583-04] ENetRole's values are 0..n-1, so its value column is MEASURED: garbage
                // above sequential low bytes proves a uint8 column whatever the version says.
                if (legacy && std::strcmp(cand.name, "ENetRole") == 0) {
                    const bool seq8 = Neu::LegacyValuesSequential(readMem, layout, 8);
                    const bool seq1 = Neu::LegacyValuesSequential(readMem, layout, 1);
                    layout.valueSize = Neu::PickLegacyValueSize(seq8, seq1, ver);
                    Sein::Info("DYNO:Enum", "  UEnum::Names value column: int64 reads %s, low bytes %s -> "
                        "%d-byte values (UE %u)", seq8 ? "0..n-1" : "NOT 0..n-1",
                        seq1 ? "0..n-1" : "NOT 0..n-1", layout.valueSize, ver);
                }
                DynOff::UENUM_NAMES = off;
                DynOff::bEnumNamesNewContainer = !legacy;
                DynOff::UENUM_VALUE_SIZE  = legacy ? layout.valueSize : 8;
                DynOff::UENUM_PAIR_STRIDE = legacy ? layout.legacyStride : 0;
                DynOff::bUEnumNamesFailed.store(false, std::memory_order_release);
                DynOff::bUEnumNamesDetected.store(true, std::memory_order_release);

                Sein::Info("DYNO:Enum", "  UEnum::Names detected at UEnum+0x%02X "
                    "(%s, verified with '%s', count=%d, %d name matches, value %d B, pair stride %d)",
                    off, DynOff::bEnumNamesNewContainer ? "UE5.7+ FNameData"
                                                        : "legacy TArray",
                    cand.name, layout.count, verified, static_cast<int>(DynOff::UENUM_VALUE_SIZE),
                    static_cast<int>(DynOff::UENUM_PAIR_STRIDE));
                return true;
            }
        }

        Sein::Debug("DYNO:Enum", "  '%s' found but no valid Names offset detected", cand.name);
    }

    // [P1-ENUMNAMES] A CANCELLED search found nothing because it did not look -- latching FAILED on it would disable
    // enum names for the whole process. Leave both flags alone so the next call retries.
    if (searchAborted) {
        Sein::Warn("DYNO:Enum", "DetectUEnumNames: search cancelled (client gone / shutdown) -- "
            "not latching FAILED; the next enum lookup retries");
        return false;
    }

    // [VER-MARKERS-PAST-504] The version ladder's early call: a miss there may only mean the engine has not
    // registered the enums yet, so it is reported and not remembered.
    if (!latchFailure) {
        Sein::Info("DYNO:Enum", "DetectUEnumNames: no known enum found yet -- not latching FAILED for an "
            "early caller; the next enum lookup retries");
        return false;
    }

    // Mark as failed to prevent retry storm.
    // Without this, every EnumProperty/ByteProperty field triggers a full GObjects scan
    // (~0.85s each), causing 25-45 second delays for classes with many enum fields.
    DynOff::bUEnumNamesFailed.store(true, std::memory_order_release);
    DynOff::bUEnumNamesDetected.store(true, std::memory_order_release);

    Sein::Warn("DYNO:Enum", "DetectUEnumNames: FAILED — no known enums found or validated "
        "(will not retry; enum names will show as raw values)");
    return false;
}

} // namespace Genau
