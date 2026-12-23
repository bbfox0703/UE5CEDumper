// ============================================================
// Neu — 諾伊 ("New" / the scout who uncovers the disguised)
// EnumNames: parse UEnum::Names, telling apart the two on-disk layouts that
// occupy the SAME UEnum offset, and extract the (FName comparison-index, value)
// pairs of an enum's members.
//
//   Legacy (UE4.15 .. UE5.6; UE4.9-4.14 hold uint8 values, below):  Names is a TArray<TPair<FName,int64>>
//       +0x00  FName/int64 pairs Data*        (name + value INTERLEAVED)
//       +0x08  int32 ArrayNum
//       +0x0C  int32 ArrayMax
//     entry i @ Data + i*(Align(sizeof(FName),8)+8):  FName @ +0, int64 value @ +Align(sizeof(FName),8)
//       (the int64 makes the TPair 8-aligned, so a 0xC CasePreserving FName is PADDED to 0x10 here)
//     [VND583-04] UE 4.9-4.14 declare TArray<TPair<FName, uint8>> instead: ONE value byte right
//       after the FName, and the pair padded to alignof(FName) -- 16 bytes on a non-CPN 4.11-4.14,
//       whose FName is 8-aligned -- with padding bytes that the engine never writes.
//
//   FNameData57 (UE5.7+):     Names is a struct-of-arrays (UEnum::FNameData)
//       +0x00  UPTRINT TaggedNames    (tagged FName*  — mask &~1)   names array
//       +0x08  UPTRINT TaggedValues   (tagged int64*  — mask &~1)   values array
//       +0x10  int32   NumValues
//     name i  @ (TaggedNames &~1) + i*sizeof(FName)   (FName @ +0)
//     value i @ (TaggedValues&~1) + i*8
//
// The UE5.7+ container is "disguised" at the old offset: a single-format reader
// mis-reads TaggedValues (a pointer) as ArrayNum (a count) and fails, and stock
// UE5.7 enum names then do not resolve. The whole job here is to disambiguate
// the two and read the right one.
//
// Disambiguation: a real ArrayNum is a small int (< maxCount) and is NEVER a
// readable heap pointer; TaggedValues IS a readable heap pointer. So if the word
// at +0x08 masks to a readable pointer AND +0x10 holds a plausible count, it is
// the new container; otherwise low32(+0x08) is the legacy ArrayNum. Both
// hypotheses additionally require their data pointer(s) to be readable, which
// rejects the rare case where a legacy ArrayNum|ArrayMax word happens to fall in
// the pointer numeric range (the masked value then points at unmapped memory).
//
// Dependency-free (only <cstdint>) and memory access goes through an injected
// read functor, so format detection + extraction are unit-testable with
// synthetic buffers and WITHOUT a live process or FNamePool. FName -> string
// resolution stays in Serie/Ubel (needs the live pool); Neu only yields the raw
// FName comparison-index + int64 value.
// ============================================================

#pragma once

#include <cstdint>

namespace Neu {

enum class EnumNamesFormat : uint8_t {
    Legacy,        // TArray<TPair<FName,int64>>  (UE4.15 .. UE5.6; uint8 values on 4.9-4.14)
    FNameData57,   // UEnum::FNameData struct-of-arrays  (UE5.7+; 5.6.0 still has the TArray)
};

// Parsed header of the UEnum::Names region (the words at enumAddr + namesOffset).
struct EnumNamesLayout {
    EnumNamesFormat format      = EnumNamesFormat::Legacy;
    uintptr_t       namesPtr    = 0;   // FName[] base, tag bit already masked off
    uintptr_t       valuesPtr   = 0;   // int64[] base (FNameData57 only; 0 for Legacy)
    int32_t         count       = 0;   // number of enum members
    int             fnameSize   = 8;   // sizeof(FName) for this game (8 normal / 0xC CasePreserving)
    // [VND583-04] Legacy only: the value's width (8 = int64; 1 = uint8 on UE 4.9-4.14) and the
    // pair's stride (0 = the int64 pair's own). DetectUEnumNames decides both, once per game.
    int             valueSize    = 8;
    int             legacyStride = 0;
};

// [VND583-04] Legacy pair geometry. The value follows the FName directly when it is one byte,
// and at the next 8-byte boundary when it is an int64; the pair is padded to its own alignment,
// max(alignof(FName), alignof(value)). alignof(FName) is 8 on non-CPN 4.11-4.21 and 4 elsewhere
// (DynOff::FNameAlignFor), so a 4.11-4.14 uint8 pair strides 16 and a 4.10 one 12.
constexpr uintptr_t LegacyValueOffset(int fnameSize, int valueSize) {
    return valueSize >= 8 ? ((static_cast<uintptr_t>(fnameSize) + 7u) & ~static_cast<uintptr_t>(7u))
                          : static_cast<uintptr_t>(fnameSize);
}
constexpr uintptr_t LegacyStrideFor(int fnameSize, int valueSize, int fnameAlign) {
    const int fa = fnameAlign > 0 ? fnameAlign : 4;
    const int a  = valueSize >= 8 ? (fa > 8 ? fa : 8) : fa;   // alignof(TPair) = max(alignof(FName), alignof(value))
    const uintptr_t end = LegacyValueOffset(fnameSize, valueSize) + static_cast<uintptr_t>(valueSize >= 8 ? 8 : 1);
    return (end + static_cast<uintptr_t>(a) - 1u) & ~(static_cast<uintptr_t>(a) - 1u);
}

// [VND583-04] The legacy value width, from an enum whose values are 0..n-1 (ENetRole). The uint8
// era leaves the bytes after each value unwritten, so an int64 read there carries heap garbage:
// low bytes sequential while the int64 is not PROVES a 1-byte value. Anything else defers to the
// engine source -- 4.9-4.14 declare uint8, 4.15+ int64 -- and when the padding happens to be zero
// both reads agree, so the source's width is right either way. An unknown version (0) keeps 8.
constexpr int PickLegacyValueSize(bool int64Sequential, bool lowByteSequential, unsigned ueVersion) {
    if (lowByteSequential && !int64Sequential) return 1;
    return (ueVersion >= 409 && ueVersion < 415) ? 1 : 8;
}

// Tag bit on the FNameData pointers: 1 = dynamically allocated FName array (the
// live/runtime state). 0 = still the compiled-in static UTF8 string table, which
// is a transient construction-time state we never expect to observe in a running
// shipping game (and cannot resolve as FNames). Mask is ~1 either way.
inline constexpr uint64_t kTagBit = 0x1ull;

// x64 user-space heap-pointer plausibility (non-null, below the canonical split).
inline bool LooksLikePtr(uint64_t p) noexcept {
    return p >= 0x10000ull && p <= 0x7FFFFFFFFFFFull;
}

// Parse the UEnum::Names region at `regionAddr` assuming a KNOWN `format` (the
// per-game format established once by DetectLayout). This is what the live enum
// reader uses — no guessing, so it can't mis-pick a format on an arbitrary enum.
//   read(addr, out, n) -> bool : copy n bytes from game memory; false on fault.
//   fnameSize                  : sizeof(FName) for this game (8, or 0xC CasePreserving). NOT the
//                                Legacy pair stride — ReadEntry derives that padding itself.
//   maxCount                   : upper bound on a plausible enum member count (e.g. 16384).
// Returns true + fills `out` when the region parses sanely under `format`.
template <typename ReadFn>
inline bool BuildLayout(ReadFn&& read, uintptr_t regionAddr, EnumNamesFormat format,
                        int fnameSize, int32_t maxCount, EnumNamesLayout& out) noexcept {
    uint64_t w0 = 0, w1 = 0;
    if (!read(regionAddr + 0x00, &w0, sizeof(w0))) return false;
    if (!read(regionAddr + 0x08, &w1, sizeof(w1))) return false;

    if (format == EnumNamesFormat::FNameData57) {
        // +0x00 tagged FName*, +0x08 tagged int64*, +0x10 int32 NumValues.
        const uintptr_t nPtr = static_cast<uintptr_t>(w0 & ~kTagBit);
        const uintptr_t vPtr = static_cast<uintptr_t>(w1 & ~kTagBit);
        if (!LooksLikePtr(nPtr) || !LooksLikePtr(vPtr)) return false;
        uint32_t numNew = 0;
        int32_t  probeName = 0;
        int64_t  probeVal  = 0;
        if (!read(regionAddr + 0x10, &numNew, sizeof(numNew))) return false;
        // Range-check BEFORE the narrowing cast, in a type that can hold every input.
        // `static_cast<int32_t>(numNew) > maxCount` would let the whole upper half of the
        // uint32 range through: 0x80000000 casts to -2147483648, which is not greater
        // than maxCount, so the guard would pass and `out.count` below would go NEGATIVE.
        // The Legacy branch's `num <= 0` test catches the wrapped value; a bare `== 0`
        // test here would not.
        if (numNew == 0 || static_cast<int64_t>(numNew) > static_cast<int64_t>(maxCount))
            return false;
        // Both arrays must be readable (rejects a Legacy Num|Max word that merely
        // looks pointer-shaped — its masked value points at unmapped memory).
        if (!read(nPtr, &probeName, sizeof(probeName))) return false;
        if (!read(vPtr, &probeVal,  sizeof(probeVal)))  return false;
        out.format      = EnumNamesFormat::FNameData57;
        out.namesPtr    = nPtr;
        out.valuesPtr   = vPtr;
        out.count       = static_cast<int32_t>(numNew);
        out.fnameSize   = fnameSize;
        return true;
    }

    // Legacy TArray<TPair<FName,int64>>: +0x00 = Data*, low32(+0x08) = Num.
    const int32_t num = static_cast<int32_t>(w1 & 0xFFFFFFFFull);
    if (!LooksLikePtr(w0) || num <= 0 || num > maxCount) return false;
    int32_t probeName = 0;
    if (!read(static_cast<uintptr_t>(w0), &probeName, sizeof(probeName))) return false;
    out.format      = EnumNamesFormat::Legacy;
    out.namesPtr    = static_cast<uintptr_t>(w0);
    out.valuesPtr   = 0;
    out.count       = num;
    out.fnameSize   = fnameSize;
    return true;
}

// Decide the layout of the UEnum::Names region at `regionAddr` by trying both
// formats. New-container hypothesis is tried first because its signature (a
// readable pointer where Legacy keeps a small count) is unambiguous once
// dereferenced. Used at DETECTION time on known enums; the caller still confirms
// by resolving member FName strings. Returns the winning format in `out.format`.
template <typename ReadFn>
inline bool DetectLayout(ReadFn&& read, uintptr_t regionAddr, int fnameSize,
                         int32_t maxCount, EnumNamesLayout& out) noexcept {
    if (BuildLayout(read, regionAddr, EnumNamesFormat::FNameData57, fnameSize, maxCount, out))
        return true;
    if (BuildLayout(read, regionAddr, EnumNamesFormat::Legacy, fnameSize, maxCount, out))
        return true;
    return false;
}

// Where the i-th member's FName is. FNameData57 packs the names -- UEnum::FNameData allocates
// FMemory::Malloc(sizeof(FName)*N) and indexes TmpNames[i] -- so the stride IS sizeof(FName), 0xC under CPN, not 0x10.
constexpr uintptr_t EntryNameAddr(const EnumNamesLayout& L, int32_t i) {
    const uintptr_t stride = L.format == EnumNamesFormat::FNameData57 ? static_cast<uintptr_t>(L.fnameSize)
                           : L.legacyStride > 0                       ? static_cast<uintptr_t>(L.legacyStride)
                                                                      : LegacyStrideFor(L.fnameSize, 8, 8);
    return L.namesPtr + static_cast<uintptr_t>(i) * stride;
}

// [NAME-NUMBER-DROPPED-2026-12-23] The i-th member's FName::Number: 0 for a name without one, and for an FName too small
// to hold it. The engine makes the FName out of the enumerator's text, so Tier_1 and Tier_2 share one comparison index
// and differ in this alone. `numberOffset` is where Number sits in an FName (DynOff::FNAME_NUMBER).
template <typename ReadFn>
inline int32_t ReadEntryNumber(ReadFn&& read, const EnumNamesLayout& L, int32_t i, int numberOffset) noexcept {
    int32_t number = 0;
    if (i < 0 || i >= L.count || numberOffset + 4 > L.fnameSize) return 0;
    if (!read(EntryNameAddr(L, i) + static_cast<uintptr_t>(numberOffset), &number, sizeof(number))) return 0;
    return number;
}

// Read the i-th (FName comparison-index, enum value) pair for a parsed layout.
// Returns false on a bad index or a memory fault.
template <typename ReadFn>
inline bool ReadEntry(ReadFn&& read, const EnumNamesLayout& L, int32_t i,
                      int32_t& nameIndex, int64_t& value) noexcept {
    if (i < 0 || i >= L.count) return false;
    if (L.format == EnumNamesFormat::FNameData57) {
        const uintptr_t valAddr  = L.valuesPtr + static_cast<uintptr_t>(i) * 8u;
        if (!read(EntryNameAddr(L, i), &nameIndex, sizeof(nameIndex))) return false;
        if (!read(valAddr,  &value,     sizeof(value)))     return false;
        return true;
    }
    // Legacy: interleaved TPair<FName,int64>. The int64 makes the pair 8-aligned, so a
    // 0xC CasePreserving FName is PADDED to 0x10 inside the pair -- the value sits at
    // Align(sizeof(FName),8) and the stride is that + 8. Do NOT use fnameSize raw here:
    // it is sizeof(FName), never the pair's stride.
    // [VND583-04] UE 4.9-4.14's TPair<FName, uint8> puts ONE byte right after the FName and
    // leaves the rest of the pair unwritten; L.valueSize / L.legacyStride carry that shape
    // (LegacyValueOffset / LegacyStrideFor), and the byte is read alone, never as an int64.
    const uintptr_t valueOffset = LegacyValueOffset(L.fnameSize, L.valueSize);
    const uintptr_t entryAddr   = EntryNameAddr(L, i);
    if (!read(entryAddr, &nameIndex, sizeof(nameIndex))) return false;
    if (L.valueSize == 1) {
        uint8_t b = 0;
        if (!read(entryAddr + valueOffset, &b, sizeof(b))) return false;
        value = b;
        return true;
    }
    if (!read(entryAddr + valueOffset, &value, sizeof(value))) return false;
    return true;
}

// [VND583-04] Does the legacy value column read 0..n-1 at `valueSize` bytes? Asked of ENetRole,
// whose values ARE 0..n-1, to tell a uint8 column from an int64 one (PickLegacyValueSize).
template <typename ReadFn>
inline bool LegacyValuesSequential(ReadFn&& read, const EnumNamesLayout& L, int valueSize) noexcept {
    if (L.format != EnumNamesFormat::Legacy || L.count <= 0) return false;
    EnumNamesLayout M = L;
    M.valueSize = valueSize;
    for (int32_t i = 0; i < L.count; ++i) {
        int32_t n = 0;
        int64_t v = 0;
        if (!ReadEntry(read, M, i, n, v) || v != i) return false;
    }
    return true;
}

} // namespace Neu
