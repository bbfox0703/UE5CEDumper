#pragma once

// ============================================================
// Macht — 黃金鄉馬哈特 (萬物成金魔法 — Seven Sages, Transmutation)
// Memory: AOB scanning, SEH-protected reads, RIP-relative resolution
// ============================================================

#include <Windows.h>
#include <cstdint>
#include <string>
#include <vector>
#if defined(__SANITIZE_ADDRESS__)
#include <type_traits>  // ReadSafe's trivially-copyable check, in the AddressSanitizer test build only
#endif
#include "Grimoire.h"   // SANITY_MAX_CONTAINER_NUM -- the container-header plausibility ceiling
#include "Lager.h"      // WriteTarget: what write_mem may write

namespace Macht {

// Direct memory read (DLL is in-process)
template<typename T>
inline T Read(uintptr_t addr) {
    return *reinterpret_cast<T*>(addr);
}

// Get typed pointer
template<typename T>
inline T* Ptr(uintptr_t addr) {
    return reinterpret_cast<T*>(addr);
}

#if defined(__SANITIZE_ADDRESS__)
// [CPP-HARDENING-2026-11-14] The AddressSanitizer test build only (build_asan\; the shipped DLL never defines
// __SANITIZE_ADDRESS__, so none of this exists there). The probes below read memory this DLL does not own -- the
// game's, or a test fixture standing in for it -- past objects, into freed ones and across sections, under SEH: that
// is their job, and ASan, left to check those reads, flags them in ReadSafe and ReadBytesSafe. So the foreign side
// of a probe's copy goes through CopyUnchecked, which ASan does not check, while
// this DLL's own side still goes through an instrumented touch, so a destination too small is still reported.
namespace AsanProbe {
// Byte by byte through volatile: a memcpy here would be ASan's run-time interceptor, which checks both ranges whatever
// the attribute says (no_sanitize_address "disables compiler behavior, not runtime behavior"). noinline because the
// attribute is not documented to survive inlining into an instrumented caller.
__declspec(no_sanitize_address) __declspec(noinline)
inline void CopyUnchecked(void* dst, const void* src, size_t n) {
    volatile unsigned char* d = static_cast<volatile unsigned char*>(dst);
    const volatile unsigned char* s = static_cast<const volatile unsigned char*>(src);
    for (size_t i = 0; i < n; ++i) d[i] = s[i];
}
// Instrumented on purpose: ASan checks this DLL's buffer here, the half of the copy it owns.
__declspec(noinline) inline void TouchOwnedWrite(void* p, size_t n) {
    volatile unsigned char* b = static_cast<volatile unsigned char*>(p);
    for (size_t i = 0; i < n; ++i) b[i] = 0;
}
__declspec(noinline) inline void TouchOwnedRead(const void* p, size_t n) {
    const volatile unsigned char* b = static_cast<const volatile unsigned char*>(p);
    unsigned char sink = 0;
    for (size_t i = 0; i < n; ++i) sink = static_cast<unsigned char>(sink ^ b[i]);
    static_cast<void>(sink);
}
}  // namespace AsanProbe
#endif

// Safe read with SEH protection, returns true on success
template<typename T>
inline bool ReadSafe(uintptr_t addr, T& out) {
#if defined(__SANITIZE_ADDRESS__)
    // The caller's `out`, checked (a read touch: it leaves `out` as it is, should addr ever alias it); the foreign
    // source below is not. Without it the unchecked copy would also hide a dangling `out`.
    AsanProbe::TouchOwnedRead(&out, sizeof(T));
#endif
    __try {
#if defined(__SANITIZE_ADDRESS__)
        static_assert(std::is_trivially_copyable_v<T>, "ReadSafe copies T as bytes in the ASan build");
        AsanProbe::CopyUnchecked(&out, reinterpret_cast<const void*>(addr), sizeof(T));
#else
        out = *reinterpret_cast<T*>(addr);
#endif
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        out = T{};
        return false;
    }
}

// Safe memory copy with SEH protection. [[nodiscard]]: false means the read faulted and `buf` holds zeros, which a
// caller that does not look reads as real data. [CPP-HARDENING-2026-11-14]
[[nodiscard]] bool ReadBytesSafe(uintptr_t addr, void* buf, size_t size);

// Check if an address is in committed, readable memory via VirtualQuery.
// Useful as a cheap pre-flight before walking potentially freed objects —
// ReadSafe catches AVs but cannot protect walk loops from garbage-induced
// infinite traversal when memory has been reused for valid-looking data.
bool IsAddrReadable(uintptr_t addr, size_t size = sizeof(uintptr_t));

// Write bytes to memory. Makes the pages READWRITE for the write, so it writes code and read-only data too: only the
// DLL's own writers use it, on addresses they found themselves. A caller's address goes through the two below.
// [[nodiscard]]: a dropped result lets a caller log success over a write that never happened.
[[nodiscard]] bool WriteBytes(uintptr_t addr, const void* buf, size_t size);

// [D2-3-WRITEMEM] The worst page in [addr, addr + size) for a data write (Lager::ClassifyWriteRegion): Writable only
// when every page is committed, writable as it stands and not executable.
Lager::WriteTarget ClassifyWriteRange(uintptr_t addr, size_t size);

// Write data without touching page protection: an SEH-guarded copy that fails, and changes nothing, on a page that is
// not writable.
[[nodiscard]] bool WriteDataBytes(uintptr_t addr, const void* buf, size_t size);

// [WRITEMEM-OWN-IMAGE] True when [addr, addr + size) overlaps the image holding this code (UE5Dumper.dll or a proxy;
// the test exe in dll_core_test): its globals include the CE mailbox. write_mem asks RangeInAnyDumperImage, which
// covers this image too.
[[nodiscard]] bool RangeInOwnImage(uintptr_t addr, size_t size);

// [WRITEMEM-ANY-COPY] True when [addr, addr + size) overlaps this image or an image region of another copy of the
// dumper (Lager::RangeTouchesDumperImage, region by region): write_mem refuses a background client there.
[[nodiscard]] bool RangeInAnyDumperImage(uintptr_t addr, size_t size);

// Get base address of a loaded module (nullptr = main module)
uintptr_t GetModuleBase(const wchar_t* moduleName = nullptr);

// Get module size
size_t GetModuleSize(const wchar_t* moduleName = nullptr);

// True when `addr` points into a committed, executable page of a mapped module
// image (MEM_IMAGE + PAGE_EXECUTE*). UFunction::Func candidates are validated with
// it during Path-2 offset detection — a native exec thunk lives in a module's
// .text, so the correct Func offset holds such a pointer for every native func.
bool LooksLikeCodePointer(uintptr_t addr);

// True when `addr` points into a committed page of ANY mapped module image (MEM_IMAGE), executable or not -- where a
// C++ vtable lives (.rdata). [R7-X3] A modular build keeps its UObject vtables in the engine DLLs, not the main exe.
bool LooksLikeImagePointer(uintptr_t addr);

// Exact [begin, end) of the x64 function containing `addr`, from the PE exception
// directory. Returns false for a genuine LEAF function (no unwind data) and for a
// binary whose exception directory is absent or stripped — the two are not
// distinguishable, so callers must treat false as "unknown extent", not "no code".
//
// Uses RtlLookupFunctionEntry rather than parsing .pdata by hand, for two measured
// reasons. It is MODULE-AWARE: its ImageBase out-param maps an arbitrary address
// back to its own module, which matters because a symbol-export lookup can land in
// a DLL other than the main image, and every other NT-header walk in this codebase
// is hardcoded to the main module. And it does not depend on SECTION NAMES: DQ7R
// ships no `.pdata` and no `.text` at all (its exception directory sits in
// `.srdata`, its code in `.debug`), and Elliot / Stellar Blade / Hogwarts are each
// named differently again — yet all expose a working IMAGE_DIRECTORY_ENTRY_EXCEPTION.
//
// NOTE `addr` may be MID-function (across the corpus, a sizeable share of call targets
// land where the covering entry's BeginAddress != addr), so clamp a scan with
// `end - addr`, NEVER with `end - begin`.
bool GetFunctionExtent(uintptr_t addr, uintptr_t& begin, uintptr_t& end);

// --- AOB pattern scanning ---

// Parsed pattern: pre-processed bytes/mask for efficient SIMD scanning.
struct ParsedPattern {
    std::vector<uint8_t> bytes;   // pre-masked expected value: (mem[j] & mask[j]) == bytes[j]
    std::vector<uint8_t> mask;    // per-byte AND-mask: 0x00 wildcard, 0x0F/0xF0 nibble, 0xFF literal
    uint8_t  firstByte    = 0;
    bool     firstIsFixed = false; // true when bytes[0] is a full literal (mask 0xFF)
    int      anchorOffset = -1;   // first FULL-literal byte index (SIMD anchor; nibbles can't anchor)
    uint8_t  anchorByte   = 0;    // value at anchorOffset
};

// Where may a pattern of `patLen` bytes START inside a region of `regionSize`?
//
// Returns false when it may not start anywhere — the caller must then scan NOTHING
// for that pattern. `maxStartOut` is only written on true.
//
// This exists as ONE predicate because the bare arithmetic is a `size_t`
// subtraction that UNDERFLOWS: `regionSize - patLen` for a pattern longer than the
// region is ~1.8e19, and a `for (pos = 0; pos <= maxStart; ++pos)` loop then walks
// the address space. A batch must apply it per pattern: `ScanRegionBatch`'s own
// early-out compares the region against only its SHORTEST pattern, so a batch mixing
// a 60-byte and a 200-byte pattern clears a 100-byte region and would then underflow
// on the second — in a function with no SEH.
//
// patLen == 0 is refused rather than treated as "matches everywhere": the bare
// arithmetic gives `maxStart = regionSize`, which reports a match at one-past-the-end
// of the region. ParsePattern cannot currently produce an empty pattern, so this is
// belt-and-braces — but it is the branch a future caller would get wrong.
//
// Inline and pure so the leaf unit test can exercise the real rule rather than a copy.
inline bool PatternScanRange(size_t regionSize, size_t patLen, size_t& maxStartOut) {
    if (patLen == 0 || patLen > regionSize) return false;
    maxStartOut = regionSize - patLen;
    return true;
}

// Parse an AOB pattern string into a ParsedPattern.
// Pattern format: "48 8B 05 ?? ?? ?? ??" where ?? is a full-byte wildcard.
// Nibble wildcards are supported: "4?" fixes the high nibble (matches 40-4F),
// "?5" fixes the low nibble. A token needs at least one fixed nibble to constrain.
// Inline (pure — no Win32) so the leaf unit test can exercise the real parser.
inline bool ParsePattern(const char* patStr, ParsedPattern& out) {
    out.bytes.clear();
    out.mask.clear();

    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };

    const char* p = patStr;
    while (*p) {
        while (*p == ' ' || *p == '\t') ++p;
        if (!p[0] || !p[1]) break; // Need at least 2 chars for a byte/nibble token

        // Each token is 2 chars: ?? (full wildcard), ?X / X? (nibble), or XX (literal).
        const char hiC = p[0], loC = p[1];
        const bool hiW = (hiC == '?'), loW = (loC == '?');
        uint8_t mask = 0, val = 0;
        if (!hiW) {
            int h = nib(hiC);
            if (h < 0) return false;                 // malformed token
            mask |= 0xF0; val |= static_cast<uint8_t>(h << 4);
        }
        if (!loW) {
            int l = nib(loC);
            if (l < 0) return false;
            mask |= 0x0F; val |= static_cast<uint8_t>(l);
        }
        out.mask.push_back(mask);          // 0x00 ?? / 0x0F ?X / 0xF0 X? / 0xFF XX
        out.bytes.push_back(val & mask);   // pre-masked so (mem & mask) == bytes compares cleanly
        p += 2;
    }

    if (out.bytes.empty()) return false;
    out.firstByte    = out.bytes[0];
    out.firstIsFixed = (out.mask[0] == 0xFF);

    // Find anchor: first FULL-literal byte (mask 0xFF) for AVX2 SIMD acceleration.
    // Unlike memchr (always byte 0), the anchor can be at any position, enabling
    // fast-skip for wildcard-prefixed patterns like "?? ?? 48 8B". Nibble-masked
    // bytes can't be broadcast-compared so they never anchor; a pattern with no
    // full literal (anchorOffset stays -1) falls through to the scalar path.
    out.anchorOffset = -1;
    for (size_t i = 0; i < out.mask.size(); ++i) {
        if (out.mask[i] == 0xFF) {
            out.anchorOffset = static_cast<int>(i);
            out.anchorByte   = out.bytes[i];
            break;
        }
    }
    return true;
}

// ── Why this module carries NO Tot::Requested() poll ────────────────────────
//
// It is not that the `__try`/`__except` blocks are cancellation — there is no
// `__try` in any scan core at all. The SEH sites are the guarded reads and writes,
// the .pdata lookup and the stack walk,
// none of them a scan core; the scan cores dereference the image with no guard
// of any kind.
//
// Cancellation lives one level up, at the PATTERN boundary in
// Genau::ScanForTarget (its batch loop and its multi-module Pass 2). That is
// where it belongs because the largest indivisible unit below this line is one
// AOBScanBatch or one AOBScanOtherModules, and both finish well inside CE's 5000 ms
// call ceiling on the largest images and module counts in the corpus, so a poll here
// would buy no measurable responsiveness while costing a relaxed atomic load
// per 32-byte AVX2 stride.
//
// ⚠ If a poll is ever added here anyway, it MUST discard the partial result —
// return 0 / an EMPTY vector, never what was found so far. Two callers read these
// lists as complete: Genau::ResolveNameKeyTable tests `hits.size() != 1` as a
// UNIQUENESS check (a truncated list reads as "unique"), and Pass 2 anchor-sorts
// the full match set. Returning partials there is silently wrong, not merely
// incomplete.
//
// AOB (Array of Bytes) pattern scan in module memory: ALL match addresses for the pattern, in
// address order, over the executable sections of a specific module (moduleBase=0 → main module).
// There is deliberately no "first match" form: a caller needs the match that VALIDATES, and a
// pattern can have hundreds of hits with the real site nowhere near the front (GNAM_V1: 166).
std::vector<uintptr_t> AOBScanAll(const char* pattern, uintptr_t moduleBase = 0);

// --- Batched AOB scanning (multi-anchor AVX2) ---

// Per-pattern result from a batched scan.
struct BatchScanResult {
    int                     patternIndex;  // Caller-provided index for correlation
    std::vector<uintptr_t>  matches;       // All match addresses for this pattern
};

// Batch scan: scan executable sections ONCE for N patterns simultaneously.
// Each pattern's anchor byte gets its own AVX2 comparison per 32-byte window,
// sharing the single memory pass across all patterns in the batch.
// Returns per-pattern match lists. moduleBase=0 → main module.
std::vector<BatchScanResult> AOBScanBatch(
    const char* const* patterns,   // Array of N pattern strings
    const int*         indices,    // Caller-provided indices for correlation
    int                count,      // Number of patterns in this batch
    uintptr_t          moduleBase = 0);

// Loaded module info
struct ModuleInfo {
    HMODULE   hModule = nullptr;
    uintptr_t base    = 0;
    size_t    size    = 0;
    wchar_t   name[MAX_PATH] = {};
};

// Get all loaded modules in the current process
std::vector<ModuleInfo> GetLoadedModules();

// [AOB-SKIP-OWN-DLL] What AOBScanOtherModules does with one module of its walk, and why.
enum class ModuleScanVerdict : uint8_t {
    Scan,
    SkipMainExe,       // the caller scans it, before it asks for a walk
    SkipOwnModule,     // the image holding this code
    SkipOtherDumper,   // another build of the dumper mapped in the same process
    SkipTiny,          // below kMinScannedModuleSize
};

// Smaller images are not worth a scan: no engine global lives in a stub.
inline constexpr size_t kMinScannedModuleSize = 0x10000;

// [AOB-SKIP-OWN-DLL] The walk's decision for one module, pure so dll_helpers_test pins it. `ownBase` is the image
// holding this code; `isDumper` answers "is this module a build of the dumper", and is asked last, only of a module
// every other arm let through, because answering it reads the module's export table.
//
// Why the dumper's images are left out: they hold the dumper's code, and that code touches the same engine structures
// the patterns describe, so a pattern can match it (in IS Defense, GOBJ_V1 matches inside our version.dll proxy). No
// engine global ever lives in one of them, so leaving them out loses no real candidate.
// A second build can be mapped beside this one -- two proxies in one game folder (the first-loaded-wins mutex idles
// the second, its image stays), or UE5Dumper.dll injected beside a proxy by a tool that does not check -- which is
// why the question is "a build of the dumper", not only "this image".
template <class IsDumperFn>
constexpr ModuleScanVerdict ClassifyModuleForScan(uintptr_t base, size_t size, uintptr_t mainBase,
                                                  uintptr_t ownBase, IsDumperFn&& isDumper) {
    // The exe comes first: where the dumper's code IS the exe (dll_core_test), it is still the exe.
    if (base == mainBase) return ModuleScanVerdict::SkipMainExe;
    if (base == ownBase) return ModuleScanVerdict::SkipOwnModule;
    if (size < kMinScannedModuleSize) return ModuleScanVerdict::SkipTiny;
    if (isDumper()) return ModuleScanVerdict::SkipOtherDumper;
    return ModuleScanVerdict::Scan;
}

// [AOB-SKIP-OWN-DLL] True when `h` is a build of the dumper: UE5Dumper.dll or any proxy flavour, whatever its file is
// called, and a build from before the mailbox contract too (Grimoire::DUMPER_LEGACY_IDENTITY_EXPORT). Asks the
// module's export table, so the caller must hold a module that is still loaded or accept a false.
bool IsDumperModule(HMODULE h);

// AOBScanBatch over every loaded module EXCEPT the main exe and the dumper's own images (ClassifyModuleForScan): one
// walk for all the patterns, since reading the modules is the cost and the number of patterns is not. The exe is left
// out because the caller comes here with the patterns the exe has just been scanned for.
// One match list per pattern, in the order given.
std::vector<std::vector<uintptr_t>> AOBScanOtherModules(const std::vector<const char*>& patterns);

// Resolve RIP-relative address
// instrAddr: address of the instruction start
// opcodeLen: length of the opcode before the rel32 displacement
// totalLen:  total instruction length (for RIP base calculation)
uintptr_t ResolveRIP(uintptr_t instrAddr, int opcodeLen = 3, int totalLen = 7);

// Is this ModR/M byte the x64 RIP-relative form, i.e. `[rip+disp32]`?
//
// BOTH halves must be tested and three of Genau's five hand-rolled decode loops tested only
// one of them for years. mod is bits 7:6 and r/m is bits 2:0; ONLY mod=00 makes r/m=101 mean
// RIP-relative. With r/m=101 the other three mods are ordinary RBP/R13 forms:
//
//   mod=01   48 8B 4D F8   mov rcx,[rbp-8]        (disp8, not disp32)
//   mod=10   48 8B 8D ..   mov rcx,[rbp+disp32]   (base register, not RIP)
//   mod=11   48 8B C5      mov rax,rbp            (register direct — no memory operand)
//
// A caller that accepts those and then reads an int32 at instr+3 is reading a disp8 plus the
// next instruction's bytes (mod=01), or a register operand (mod=11), and calling the result a
// RIP target. `[rsp+X]` is r/m=100 (SIB) so it never passed the r/m test either way — only
// RBP/R13-as-r/m misfired, which is why this went unnoticed.
//
// Named, single-definition and pure so it can be unit-tested (dll_helpers_test) instead of
// living as five copies of a two-line idiom inside scan loops.
constexpr bool IsRipRelativeModRM(uint8_t modrm) {
    return (modrm & 0x07) == 0x05     // r/m = 101
        && (modrm & 0xC0) == 0x00;    // mod = 00
}

// --- TArray<T> reading utilities ---
// UE5 TArray layout: { T* Data +0x00, int32 Count +0x08, int32 Max +0x0C }
struct TArrayView {
    uintptr_t Data  = 0;
    int32_t   Count = 0;
    int32_t   Max   = 0;
};

// Read a TArray header from the given address. Returns true if valid.
inline bool ReadTArray(uintptr_t addr, TArrayView& out) {
    out = {};
    if (!addr) return false;
    if (!ReadSafe(addr + 0x00, out.Data)) return false;
    if (!ReadSafe(addr + 0x08, out.Count)) return false;
    if (!ReadSafe(addr + 0x0C, out.Max)) return false;
    // Sanity checks
    if (out.Count < 0 || out.Count > Grimoire::SANITY_MAX_CONTAINER_NUM) { out = {}; return false; }
    if (out.Max < out.Count) { out = {}; return false; }
    return true;
}

// Read a pointer element at index i from a TArray of pointers
inline uintptr_t ReadTArrayElement(const TArrayView& arr, int32_t i) {
    uintptr_t elem = 0;
    if (i >= 0 && i < arr.Count && arr.Data)
        ReadSafe(arr.Data + i * sizeof(uintptr_t), elem);
    return elem;
}

// --- TSparseArray reading utilities (for TSet/TMap) ---
// UE TSparseArray layout within TSet/TMap (0x40 bytes):
//   +0x00  TArray<ElementOrFreeListLink>  (Data*, Count, Max)
//   +0x10  TBitArray AllocationFlags
//          +0x10  InlineData[4] (uint32 x4 = 128 bits inline)
//          +0x20  SecondaryData* (heap ptr for >128 bits)
//          +0x28  NumBits (int32)
//          +0x2C  MaxBits (int32)
//   +0x30  FirstFreeIndex (int32)
//   +0x34  NumFreeIndices (int32)
// Total size 0x38. Verified against the Everspace 2 UE 5.4 PDB — see the
// layout reference in Aura.cpp (FSparseDelegateStorage::SparseDelegates).
struct TSparseArrayView {
    uintptr_t Data         = 0;     // Element data pointer
    int32_t   MaxIndex     = 0;     // Total slots (allocated + free)
    int32_t   MaxCapacity  = 0;     // TArray::Max
    int32_t   NumFreeIndices = 0;   // Free slot count
    // Allocation flags
    uint32_t  inlineBits[4] = {};   // First 128 bits inline
    uintptr_t secondaryData = 0;    // Heap pointer for >128 bits
    int32_t   numBits      = 0;     // Total bit count
};

// Read a TSparseArray header from memory. Returns true if valid.
inline bool ReadTSparseArray(uintptr_t addr, TSparseArrayView& out) {
    out = {};
    if (!addr) return false;
    // [VND583-13] A compact-set build has no TSparseArray to read (see DynOff::IsCompactSetLayout).
    if (DynOff::bCompactSets.load(std::memory_order_relaxed)) return false;
    // TArray header at +0x00
    if (!ReadSafe(addr + 0x00, out.Data)) return false;
    if (!ReadSafe(addr + 0x08, out.MaxIndex)) return false;
    if (!ReadSafe(addr + 0x0C, out.MaxCapacity)) return false;
    // Sanity: MaxIndex should be reasonable
    if (out.MaxIndex < 0 || out.MaxIndex > Grimoire::SANITY_MAX_CONTAINER_NUM) { out = {}; return false; }
    if (out.MaxCapacity < out.MaxIndex) { out = {}; return false; }
    // Allocation flags inline data (4 x uint32 at +0x10)
    // Every read below counts: a header whose bits or free count did not read says "no element" or "none removed".
    bool whole = true;
    for (int i = 0; i < 4; ++i)
        whole &= ReadSafe(addr + 0x10 + i * 4, out.inlineBits[i]);
    // Secondary data pointer at +0x20
    whole &= ReadSafe(addr + 0x20, out.secondaryData);
    // NumBits at +0x28
    whole &= ReadSafe(addr + 0x28, out.numBits);
    // NumFreeIndices at +0x34. It sits immediately after FirstFreeIndex (+0x30),
    // which ends the 0x38-byte TSparseArray. Reading it at +0x3C lands past the
    // end — in the enclosing TSet's Hash allocator padding, which is zeroed with
    // the UObject and never written — so it would always read 0 and every caller
    // computing `MaxIndex - NumFreeIndices` would OVER-report the element count of
    // any container that had ever had an entry removed.
    whole &= ReadSafe(addr + 0x34, out.NumFreeIndices);
    if (!whole) out = {};
    return whole;
}

// Check if a sparse array index is allocated (bit set in AllocationFlags).
inline bool IsSparseIndexAllocated(const TSparseArrayView& sa, int32_t index) {
    if (index < 0 || index >= sa.numBits) return false;
    int wordIdx = index / 32;
    int bitIdx  = index % 32;
    uint32_t word = 0;
    // The heap allocation WINS whenever it exists. A TBitArray that has grown past
    // 128 bits COPIES the inline words to the heap and then keeps updating only the
    // heap copy — the inline buffer is left frozen at its spill-time contents. So
    // checking `wordIdx < 4` first would, once a TSet/TMap had ever exceeded 128
    // slots, judge indices 0..127 from STALE bits: a slot freed after the spill
    // would still read as allocated, and callers would walk a dead element (a phantom
    // Find-Refs hit, a dead value admitted by ScanForValue).
    //
    // Aura::ResolveTMapBitArrayBase applies the same rule
    // ("Inline if MaxBits <= 128; heap (secondaryPtr) otherwise").
    if (sa.secondaryData) {
        if (!ReadSafe(sa.secondaryData + wordIdx * 4, word)) return false;
    } else if (wordIdx < 4) {
        word = sa.inlineBits[wordIdx];
    } else {
        return false;
    }
    return (word & (1u << bitIdx)) != 0;
}

// Sanitize an alignment that came from game memory (UScriptStruct::MinAlignment)
// or from a caller. Returns 0 — "unknown, use the default" — for anything that is
// not a power of two in [1, 32].
inline int32_t SanitizeAlign(int32_t align) noexcept {
    if (align <= 0 || align > 32) return 0;
    if ((align & (align - 1)) != 0) return 0;
    return align;
}

// Compute TSetElement stride: { T value; int32 HashNextId; int32 HashIndex; }
//
// The real slot is TSparseArray<TSetElement<T>>'s, whose size is
//     Align(Align(sizeof(T), alignof(T)) + 8, alignof(T))
// The two int32 hash fields are 4-aligned, so alignof(TSetElement<T>) is
// max(alignof(T), 4) and the element must ALSO be padded at the tail so the
// next element starts aligned.
//
// elemAlign: pass alignof(T). For a TMap that is max(alignof(Key), alignof(Value)).
// Omitting it drops the TPair's TRAILING padding and every element after index 0
// is read at a wrong address — TMap<AActor*,float> has an unpadded pair of 12, so
// a one-argument call returns 20 where the engine strides 24 (and
// TMap<FString,int32> 28 vs 32, TMap<UObject*,uint8> 20 vs 24).
//
// TSet<T> needs it for one case: an elemSize that is a multiple of 16 or more is
// followed by 8 bytes of hash fields, and only alignof(T) says whether the slot
// is then padded out to the next 16 (TSet<FVector4>).
inline int32_t ComputeSetElementStride(int32_t elemSize, int32_t elemAlign = 0) {
    int32_t a = SanitizeAlign(elemAlign);
    if (a < 4) a = 4;                                  // hash fields are int32-aligned
    int32_t hashStart = (elemSize + a - 1) & ~(a - 1);  // pad T to its own alignment
    return (hashStart + 8 + a - 1) & ~(a - 1);          // then pad the whole slot
}

// Compute the aligned byte offset of Value within a TMap TPair<Key, Value>.
// UE aligns Value to its natural alignment within the pair struct.
// E.g., TPair<uint8, FStruct80> → value starts at offset 8 (not 1).
//
// valueAlign: pass the value property's REAL alignment (Scharf::RequiredAlignment)
// when known. Guessing alignment from size is WRONG for FName / FWeakObjectPtr —
// both are 8 bytes but 4-byte aligned (2× int32), so TPair<uint8 enum, FName>
// puts the FName at +4, not +8. Reading at +8 (and the inflated stride that
// follows) corrupts every element. valueAlign <= 0 falls back to the size guess.
inline int32_t ComputeMapValueOffset(int32_t keySize, int32_t valueSize, int32_t valueAlign = 0) {
    int32_t valAlign = valueAlign;
    if (valAlign <= 0) {
        valAlign = 1;
        if (valueSize >= 8) valAlign = 8;
        else if (valueSize >= 4) valAlign = 4;
        else if (valueSize >= 2) valAlign = 2;
    }
    return (keySize + valAlign - 1) & ~(valAlign - 1);
}

// ============================================================
// [LIVEFUNCS-STEP3] The native stack above a hooked call (docs/live-funcs-step3-design.md, section 2.4; ledger
// S3-M1). Taken on the GAME's thread inside ProcessEvent's hook, so it must never fault, never run the stack out, and
// never take a lock: the bounds are checked first, the walk runs under __try, and our own frames are cut at the
// game's return address (the anchor), which no inlining can move.
// ============================================================

// Stack-slot flags: bits 0-14 are Macht's; bit 15 is left free for the slot's owner.
inline constexpr uint16_t kStackPartial  = 1;    // the anchor was not among the walked frames: only the caller is known
inline constexpr uint16_t kStackFault    = 2;    // the walk faulted: nothing kept
inline constexpr uint16_t kStackMore     = 4;    // the stack is deeper than what was kept
inline constexpr uint16_t kStackBadSp    = 8;    // the return slot is not on this thread's stack: nothing read
inline constexpr uint16_t kStackLowStack = 16;   // too little stack left to walk safely: nothing read
inline constexpr uint32_t kStackOwnSlack  = 12;          // our frames above the anchor, at most (Release about 5)
inline constexpr uint32_t kStackMaxFrames = 62;          // the most frames one capture keeps
inline constexpr uint32_t kStackRawFrames = kStackOwnSlack + kStackMaxFrames + 1;
inline constexpr uintptr_t kStackHeadroom = 32 * 1024;  // the walk's CONTEXT and buffers, with margin

// The first i below min(n, window) with raw[i] == ret; n when there is none. Pure.
inline uint32_t AnchorIndex(void* const* raw, uint32_t n, uintptr_t ret, uint32_t window) {
    const uint32_t lim = n < window ? n : window;
    for (uint32_t i = 0; i < lim; ++i)
        if (reinterpret_cast<uintptr_t>(raw[i]) == ret) return i;
    return n;
}

// RtlCaptureStackBackTrace's shape, so a test can hand in a walker that misbehaves.
using StackWalker = WORD (NTAPI*)(DWORD framesToSkip, DWORD framesToCapture, PVOID* backTrace, PDWORD hash);

// The return addresses above the hooked call, the game's caller first: `retSlot` is the hook's own return-address slot
// (_AddressOfReturnAddress in the hook). At most `max` (clamped to kStackMaxFrames) go to `out`; `flags` says what
// happened. `headroom` and `walk` are parameters for the tests; the hook goes through CaptureCallerStack.
// The cost is per walked frame -- a .pdata search and an unwind in each frame's image -- and the walk always takes our
// own frames too (the cost figures: docs/live-funcs-step3-items.md, "8.0 Results").
uint32_t CaptureCallerStackEx(uintptr_t retSlot, uint64_t* out, uint32_t max, uint16_t& flags, uintptr_t headroom,
                              StackWalker walk);
uint32_t CaptureCallerStack(uintptr_t retSlot, uint64_t* out, uint32_t max, uint16_t& flags);

// The module holding `addr`, no reference taken; nullptr outside any module (heap, JIT, unloaded).
HMODULE ModuleOfAddress(uintptr_t addr);
// A module's file name without its folder, as exact UTF-8, read in full whatever the path's length; "" when it cannot
// be read.
std::string ModuleLeafUtf8(HMODULE h);

// [LIVEFUNCS-STEP3] What a captured return address is (docs/live-funcs-step3-design.md, section 2.5; ledger
// S3-M2). It asks the loader, so it runs on the pipe thread over addresses already copied out of a ring, never in the
// hook.
struct CodeSite {
    uintptr_t moduleBase = 0;   // 0 when the address is in no module
    std::string moduleUtf8;     // the module file's leaf name; "" when in no module
    uintptr_t fnBegin = 0;      // the start of the function holding ret-1, from .pdata; 0 without unwind data
    bool unwind = false;        // .pdata covers ret-1
    bool own = false;           // the module is this one: by base address, never by name (the proxies are renamed)
};
// False, with `out` reset, when the address is in no module.
bool DescribeCode(uintptr_t retAddr, CodeSite& out);

// [LIVEFUNCS-STEP3] The primary function of a .pdata entry that may be a chained fragment (shrink-wrapped or
// hot/cold code): follows UNW_FLAG_CHAININFO, and an entry whose UnwindData has bit 0 set (an indirect entry), to the
// entry whose unwind info chains no further, and returns its BeginAddress (an RVA). Pure over memory the caller
// knows is readable; at most kChainMaxHops links, so a corrupt chain still ends.
inline constexpr uint32_t kChainMaxHops = 32;
uint32_t FollowChain(uintptr_t imageBase, uint32_t beginRva, uint32_t unwindData);

// The start of the primary function holding `addr`, whichever of its pieces that is in. 0 = not known: a leaf function,
// or code with no unwind data.
uintptr_t FunctionStart(uintptr_t addr);

// [SCAN-LINKER-LOG-2026-11-19] Which linker built an image, from the PE alone. MSVC's link.exe writes a Rich header,
// its own toolset minor (14.29, 14.38, ...) and VC_FEATURE / POGO debug entries; LLVM's lld-link (a clang build)
// writes no Rich header, always says 14.00 and writes neither entry. A protector may strip the Rich header and Shipping
// builds usually drop the debug directory, so the verdict weighs all three; tools/verify/linker_survey.py reads the same
// three signals from a file on disk. The AOB sets are mined from MSVC builds, which is why a scan wants to know.
enum class LinkerKind : uint8_t {
    Unknown,      // not a 64-bit PE, or no MSVC mark and a linker version other than 14.xx
    Msvc,         // a Rich header, an MSVC debug entry, or a 14.xx linker version other than 14.00
    Lld,          // 14.00 and a debug directory with no MSVC entry
    LldNoDebug,   // 14.00, no Rich header, no debug directory: lld, or VS 2015's link.exe with both marks stripped
};
struct LinkerVerdict {
    LinkerKind kind = LinkerKind::Unknown;
    bool     rich = false;
    uint8_t  linkerMajor = 0;
    uint8_t  linkerMinor = 0;
    uint32_t debugEntries = 0;
    bool     msvcDebugEntry = false;   // VC_FEATURE or POGO
};
// The debug directory's RVA and byte size, from the optional header in `headers` (the first bytes of a mapped image).
// False when `headers` is not a 64-bit PE or names no debug directory.
bool DebugDirectoryOf(const uint8_t* headers, size_t headerBytes, uint32_t& rva, uint32_t& bytes);
// The verdict from an image's headers and its debug directory's entries (`debugDir`; null / 0 when it has none).
LinkerVerdict ClassifyLinker(const uint8_t* headers, size_t headerBytes, const uint8_t* debugDir, size_t debugBytes);
// "msvc", "lld", "lld*" (LldNoDebug) or "unknown".
const char* LinkerKindName(LinkerKind kind);
// The verdict for this process's main module, read through ReadBytesSafe.
LinkerVerdict ClassifyMainModuleLinker();

} // namespace Macht
