#pragma once

// ============================================================
// Ubel — 尤蓓爾 (外科式暗殺者 — Surgical Assassin)
// UStructWalker: FField chain traversal and property reading
// ============================================================

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Grimoire.h"   // DynOff::TailCheck: OverrideTailCheck's verdict
#include "Linie.h"   // FuncIdentity: what the profiler's table read at a function's first call

struct FieldInfo {
    uintptr_t   Address;        // FField* address
    std::string Name;
    std::string TypeName;
    int32_t     Offset;
    int32_t     Size;           // ElementSize — ONE element (per-element stride)
    int32_t     ArrayDim = 1;   // Static C-array dimension (Type Foo[N]); 1 for scalars.
                                // Full field footprint = Size * ArrayDim. Read from
                                // FProperty::ArrayDim (== ElementSize - 4 on every UE
                                // layout). Used by Ubel::ComputeClassHoles so a static
                                // array isn't mistaken for a hole after its first element.
    uint64_t    PropertyFlags;

    // === Extended type metadata (populated by WalkClassEx) ===
    std::string structType;      // StructProperty -> UScriptStruct name
    std::string objClassName;    // Object-family property -> its PropertyClass. For a class-valued one
                                 // (ClassProperty and the soft class pointers) that is the class of the VALUE
                                 // (`Class`, or e.g. `BlueprintGeneratedClass`), never the class it holds a subclass of.
    // [SDK-METACLASS] A class-valued property's MetaClass: the UClass it holds a subclass of (TSubclassOf<X> /
    // TSoftClassPtr<X>, or 4.11-4.17's TAssetSubclassOf<X>). Empty when unread or when the read did not validate.
    std::string metaClassName;   // the field itself
    std::string innerMetaClass;  // ArrayProperty / OptionalProperty inner
    std::string keyMetaClass;    // MapProperty key
    std::string valueMetaClass;  // MapProperty value
    std::string elemMetaClass;   // SetProperty element
    std::string innerType;       // ArrayProperty -> inner FProperty type name
    std::string innerStructType; // ArrayProperty of struct -> inner struct name
    std::string innerObjClass;   // ArrayProperty / OptionalProperty of the object family -> inner class name
    // [SDK-CONTAINER-OBJCLASS] The same for a Map's key / value and a Set's element: the PropertyClass of an
    // object-family slot (for a Class / SoftClass slot, the validated one -- see ApplyClassValuedNames).
    std::string keyObjClass;
    std::string valueObjClass;
    std::string elemObjClass;
    std::string keyType;         // MapProperty -> key FProperty type name
    std::string keyStructType;   // MapProperty key struct name (if StructProperty)
    std::string valueType;       // MapProperty -> value FProperty type name
    std::string valueStructType; // MapProperty value struct name (if StructProperty)
    std::string elemType;        // SetProperty -> element FProperty type name
    std::string elemStructType;  // SetProperty element struct name (if StructProperty)
    std::string enumName;        // EnumProperty/ByteProperty -> UEnum name
    // [USMAP-ENUM-SIGNEDNESS] An EnumProperty's UnderlyingProp type (e.g. Int8Property): the signedness its size
    // cannot say. Empty when the Enum slot did not validate or the slot names no integer property.
    std::string enumUnderlyingType;
    // [A4-USMAP-CONTAINER-ENUM] A container inner's UEnum: a TEnumAsByte inner's FBYTEPROP_ENUM, or an EnumProperty
    // inner's FENUMPROP_ENUM. Each its OWN field -- enumName above is the field's own enum, never an inner's.
    std::string innerEnumName;   // ArrayProperty / OptionalProperty inner
    std::string elemEnumName;    // SetProperty element
    std::string keyEnumName;     // MapProperty key
    std::string valueEnumName;   // MapProperty value
    // [USMAP-NESTED-CONTAINER-2026-12-30] A container inner that is a container itself, or an enum wider than a byte, as a
    // field of its own (type, size and the metadata here; no name): what the flat names above cannot say. Null otherwise.
    std::shared_ptr<const FieldInfo> innerOf, elemOf, keyOf, valueOf;
    uint8_t     boolFieldMask = 0; // BoolProperty -> FieldMask byte (0 = not resolved)
    bool        boolNative = false; // BoolProperty -> native whole-byte layout (FieldMask 0xFF) [A3-BOOL-NATIVE-NOWRITE]
    // [WIDE-ENUM-LOW-BYTE] The integer an enum wider than a byte is stored as, as a WideEnumCode: the field's own, and a
    // container's sides. 0 for every other property. "EnumProperty" alone says no width, so a scan or a snapshot goes by
    // the *ValueType names below, which are the declared ones for all but such an enum.
    uint8_t     wideEnum = 0, innerWideEnum = 0, elemWideEnum = 0, keyWideEnum = 0, valueWideEnum = 0;
    const std::string& ValueType() const      { return StoredAs(TypeName, wideEnum); }
    const std::string& InnerValueType() const { return StoredAs(innerType, innerWideEnum); }
    const std::string& ElemValueType() const  { return StoredAs(elemType, elemWideEnum); }
    const std::string& KeyValueType() const   { return StoredAs(keyType, keyWideEnum); }
    const std::string& ValueValueType() const { return StoredAs(valueType, valueWideEnum); }

    struct WideType { std::string name; int32_t size; bool natural; };   // natural: what an enum that names none is
    static const std::vector<WideType>& WideTypes() {
        static const std::vector<WideType> kTypes = {
            { "", 0, false }, { "Int16Property", 2, true }, { "UInt16Property", 2, false }, { "IntProperty", 4, true },
            { "UInt32Property", 4, false }, { "Int64Property", 8, true }, { "UInt64Property", 8, false } };
        return kTypes;
    }
    static const std::string& StoredAs(const std::string& declared, uint8_t code) { return code ? WideTypes()[code].name : declared; }
    // An enum of `size` bytes whose UnderlyingProp is `underlying` ("" or one of another size: the signed integer of
    // that size, as ReadEnumRawValue reads it). 0 for a byte, and for a size no integer has.
    static uint8_t WideEnumCode(int32_t size, const std::string& underlying) {
        const auto& all = WideTypes();
        uint8_t natural = 0;
        for (size_t i = 1; i < all.size(); ++i) {
            if (all[i].size != size) continue;
            if (all[i].name == underlying) return static_cast<uint8_t>(i);
            if (all[i].natural) natural = static_cast<uint8_t>(i);
        }
        return natural;
    }
};

struct ClassInfo {
    std::string            Name;
    std::string            FullPath;
    uintptr_t              Address;       // UClass* address
    uintptr_t              SuperClass;    // Super UClass* address
    std::string            SuperName;
    int32_t                PropertiesSize;
    // The immediate super's PropertiesSize, i.e. where THIS class's own properties begin.
    // Fields carries the whole SuperStruct chain (they are prepended below), so a consumer
    // that must tell own from inherited -- the SDK header emitter -- cannot do it without
    // this number, and nothing else on the wire implies it.
    int32_t                SuperPropertiesSize = 0;
    // The LOWEST Offset among this class's OWN properties -- captured before the super
    // chain is prepended, because after that the two are indistinguishable.
    //
    // ⚠ It exists because SuperPropertiesSize is NOT a safe floor. UE sets a native
    // USTRUCT's PropertiesSize from CppStructOps->GetSize() (Class.cpp:947), so an EMPTY
    // USTRUCT reports 1, not 0 -- while C++ empty-base optimisation puts the derived
    // struct's first member at offset 0. `Offset >= SuperPropertiesSize` then drops it.
    // On MSVC an empty base (including one carrying only GENERATED_BODY-shaped
    // typedefs) gives sizeof 1 with the derived member at 0, while a NON-empty base never
    // has its trailing padding reused. So EBO is the only intruding shape -- and UE 5.8.2
    // ships 62 empty USTRUCTs that are inherited from, with 302 property-bearing children.
    //
    // -1 = not measured / this class declares no properties of its own. Consumers MUST
    // treat a negative as "no information" and fall back to SuperPropertiesSize: taking a
    // min() against 0 or -1 re-emits the entire inherited chain.
    int32_t                OwnPropertiesStart = -1;
    std::vector<FieldInfo> Fields;
    // [WALKCLASS-MEMO-REUSE] What the class looked like when it was walked, read from the address: its name (the
    // FName's 8 bytes) and Outer, its property chains' heads and its super. The caches are keyed by address, so a class
    // freed and another object allocated there would hit this entry; a hit whose witness no longer reads back is walked
    // again. The name and Outer are what tell apart two data-only siblings, whose chains are null and super shared.
    uint64_t               WitnessName       = 0;
    uintptr_t              WitnessOuter      = 0;
    uintptr_t              WitnessChildProps = 0;
    uintptr_t              WitnessChildren   = 0;
    uintptr_t              WitnessSuper      = 0;
};

struct FunctionParam {
    std::string name;
    std::string typeName;
    int32_t     size = 0;
    int32_t     offset = -1;  // Offset_Internal within param buffer (-1 = unknown)
    bool        isOut = false;
    bool        isReturn = false;
    // [EXTPR-539-540-2026-10-02] CPF_Parm: a parameter, the return included. A Blueprint function's chain
    // also holds its locals after the parameters (CallFunc_*_ReturnValue, K2Node_*, Temp_*), which are not.
    bool        isParm = false;
    std::string structType;     // UScriptStruct name for StructProperty params (empty otherwise)
    // For the Invoke param picker: target UClass name for pointer-flavoured
    // params (ObjectProperty / ClassProperty / Soft* / Weak* / Lazy* /
    // InterfaceProperty). Mirrors FieldInfo::objClassName. Empty for scalar,
    // struct, container, and bool params.
    std::string objClassName;

    // Sub-field layout for StructProperty params (dynamic discovery)
    struct StructSubField {
        std::string name;
        std::string typeName;
        int32_t     offset = 0;
        int32_t     size = 0;
        uint8_t     boolFieldMask = 0;  // packed bool's single-bit mask, 0 otherwise [A3-FIRE-STRUCT-BOOLMASK]
    };
    std::vector<StructSubField> structFields;
};

struct FunctionInfo {
    std::string name;
    std::string fullName;
    uintptr_t   address = 0;
    uint32_t    functionFlags = 0;
    bool        flagsRead = false;  // functionFlags is what the function holds; false: 0 stands for "not read"
    uint8_t     numParms = 0;       // UFunction::NumParms (includes return param)
    uint16_t    parmsSize = 0;      // UFunction::ParmsSize (total param buffer bytes)
    uint16_t    returnValueOffset = 0xFFFF; // UFunction::ReturnValueOffset (0xFFFF = void)
    std::vector<FunctionParam> params;
    std::string returnType;  // empty if void
    // [VND584-04] Set only in a list that includes interface functions: the interface class that declares this one,
    // which the object's class chain does not. 0 for a function of the class itself.
    uintptr_t   viaInterface = 0;
};

namespace Ubel {

// The exact inputs Ubel::GetName's decode consumes: the FName at UObject+0x18 is
// read as { int32 ComparisonIndex; int32 Number } and handed to Serie::GetString,
// so the resolved string is a pure function of these two int32s.
//
// That is what makes them a sound witness for the per-UObject name cache, which is
// keyed by a raw address the engine recycles. FNamePool entries are
// append-only for the life of the process — only ~FNameEntryAllocator frees them —
// so if these bytes still read the same, the cached string is still the correct
// answer, whoever owns the address now. It is also strictly cheaper than the FNamePool
// lookup it guards: two int32 reads against a pool walk.
//
// Deliberately NOT the (InternalIndex, SerialNumber) pair. UE zeroes SerialNumber in
// FreeUObjectIndex and allocates it lazily, essentially only on weak-pointer creation,
// so most objects carry 0 for life and a stale witness of (i, 0) matches a recycled
// (i, 0) — silent in exactly the case it exists to catch. It would also rest on
// Aura::GetSerialNumber, whose own comment marks the packed FUObjectItem layout
// *** UNVERIFIED ***.
//
// `number` is load-bearing: without it Slot_1 / Slot_2 / Slot_3 all render as "Slot".
// `displayIndex` is the spelling a case-preserving build shows, and stays 0 on any other.
struct NameWitness {
    int32_t comparisonIndex = 0;
    int32_t number = 0;
    int32_t displayIndex = 0;

    bool operator==(const NameWitness& other) const {
        return comparisonIndex == other.comparisonIndex && number == other.number && displayIndex == other.displayIndex;
    }
    bool operator!=(const NameWitness& other) const { return !(*this == other); }
};

// Walk a UClass/UStruct and enumerate all fields (including inherited)
ClassInfo WalkClass(uintptr_t uclassAddr);

// Walk a UClass/UStruct with extended type metadata per field.
// Calls WalkClass(), then enriches each FieldInfo with struct types,
// inner types, enum names, bool masks, etc. by reading FProperty chain.
//
// MEMOIZED, and returns a REFERENCE into that memo — bind it with `const auto&`
// unless you actually need a mutable copy. The entry is never freed for the process,
// so the reference stays valid: a hit whose class witness no longer reads back (another
// object at the address, [WALKCLASS-MEMO-REUSE]) is walked again, and the replaced entry
// is parked, not erased. Do not cast away the const: mutating the returned object would
// corrupt every later caller's view.
//
// Yields a reference to a shared EMPTY ClassInfo — never a cached one — for a null
// uclassAddr and for any address that fails ShouldPublishClassWalk (unmapped, or an
// implausible PropertiesSize). Callers must treat an empty Fields as "skip this
// address", which is what every existing call site already does; it is NOT a signal
// that the class genuinely declares nothing, because a field-less UCLASS is
// legitimate and IS memoized.
const ClassInfo& WalkClassEx(uintptr_t uclassAddr);

// ============================================================
// Class-walk cache bound
// ============================================================
//
// Eviction from the ENRICHED cache is illegal while WalkClassEx returns
// `const ClassInfo&`. Eviction from THIS one is legal: WalkClass returns BY
// VALUE, and all three s_walkClassCache touch points copy under the mutex — so
// bounding it needs zero call-site change.
//
// What is NOT done here, deliberately: the enriched WalkClassEx memo (its
// `const&` return is the real blocker), and Aura's s_classContainerCache, which
// is the same shape with the same blocker.

/// Rough heap cost of one cached ClassInfo, for the get_diagnostics counter.
/// Pure and approximate on purpose — it exists to turn "unbounded" into a
/// per-game number, not to be exact. Counts the two owned strings and the field
/// vector; std::string's SSO makes anything finer a lie about the allocator.
inline size_t EstimateClassInfoBytes(size_t nameLen, size_t pathLen,
                                     size_t superNameLen, size_t fieldCount,
                                     size_t bytesPerField) {
    return sizeof(ClassInfo)
         + nameLen + pathLen + superNameLen
         + fieldCount * bytesPerField;
}

/// Entries kept in the plain class-walk cache before the least-recently-used one
/// is evicted.
///
/// Sized against the working set, which is the classes touched in ONE scan pass
/// (thousands of distinct classes on a real game), never against the depth of a
/// super chain, which is the wrong denominator. 2048 entries is roughly 55K FieldInfo.
///
/// Tune it with the get_diagnostics `class_cache` counters, never with the
/// average walk time — that average is dominated by cache HITS, so it
/// says nothing about what an eviction costs.
constexpr size_t kMaxWalkClassCacheEntries = 2048;

/// Snapshot of the plain class-walk cache, for get_diagnostics. Turns
/// "unbounded" into a per-game number, which is the only thing that makes the
/// bound above tunable on evidence rather than on one game's log extrapolation.
void GetClassCacheStats(size_t& outEntries, size_t& outFields, size_t& outApproxBytes);

/// [WALKCLASS-MEMO-REUSE] How many WalkClassEx entries a re-walk replaced (parked, never freed), and how many addresses
/// stopped being checked because their class kept changing. For get_diagnostics.
void GetParkedClassWalks(size_t& outParked, size_t& outStoppedAddresses);

// --- Shared reflection field lookup ---
//
// Find a field by name within a class (inherited fields included).
// A case-insensitive exact match on `exact` wins; otherwise the first
// field whose name contains `contains` (and, when given, does NOT contain
// `excluding`) and whose TypeName equals `typeFilter` (when given) is
// returned. Returns true and fills `out` on success.
bool FindField(uintptr_t classAddr, const char* exact,
               const char* contains, const char* excluding,
               const char* typeFilter, FieldInfo& out);

// A property's ArrayDim, the int32 just before its ElementSize on every layout (see Genau Step 9), FProperty or UProperty.
// 1 where it cannot be read or is no count.
int32_t ReadArrayDim(uintptr_t propAddr);

// The place `name` names on a class, letter case ignored: a property, or one value of a fixed array by the name its row
// has (`Stats[2]`). `out` is the property, with Offset the value's own; `index` is -1 for a name without a place, which
// for an array means its first value.
bool FindValue(uintptr_t classAddr, const std::string& name, FieldInfo& out, int32_t& index);

// Offset-only convenience wrapper over FindField. Returns -1 when not found.
int32_t FindFieldOffset(uintptr_t classAddr, const char* exact,
                        const char* contains = nullptr,
                        const char* excluding = nullptr,
                        const char* typeFilter = nullptr);

// Resolve the per-element size of an ArrayProperty's Inner FProperty.
// Returns 0 if the size cannot be determined (rare: unknown inner type
// without a usable ElementSize or PropertiesSize).
// Used by container-aware Address Finder to compute element index.
int32_t GetArrayInnerElemSize(uintptr_t fieldAddr);

// Per-element stride within an FSetProperty's TSparseArray.Data buffer.
// Returns 0 when the inner element size is undetermined.
int32_t GetSetElementStride(uintptr_t fieldAddr);

// Resolve the inner-element UScriptStruct* of an ArrayProperty / SetProperty
// whose element type is StructProperty (both probe Inner at the same offset).
// Returns 0 when the element is not a struct or the address can't be resolved.
// Used by the recursive deep container scan to descend into struct elements.
uintptr_t GetContainerInnerStructAddr(uintptr_t fieldAddr);

// Per-pair stride within an FMapProperty's TSparseArray.Data buffer
// (TPair<K,V> aligned + TSetElement hash overhead).
// Returns 0 when key or value size is undetermined.
int32_t GetMapPairStride(uintptr_t fieldAddr);

// Full TMap pair layout — used by reverse-reference scan to extract the
// pointer side(s) of a TMap<K, V> when either is an Object/Class property.
struct MapPairLayout {
    int32_t keySize     = 0;
    int32_t valueSize   = 0;
    int32_t valueOffset = 0;  // ComputeMapValueOffset(keySize, valueSize)
    int32_t pairStride  = 0;  // ComputeSetElementStride(valueOffset + valueSize)
    // UScriptStruct* for the key / value when that side is a StructProperty
    // (0 otherwise). Lets the deep container scan descend into a TMap whose
    // value (or key) is a struct holding further nested containers.
    uintptr_t keyStructAddr   = 0;
    uintptr_t valueStructAddr = 0;
};
bool GetMapPairLayout(uintptr_t fieldAddr, MapPairLayout& out);

// Walk all UFunctions of a UClass.
// Iterates the function chain, resolving parameters and return type.
std::vector<FunctionInfo> WalkFunctions(uintptr_t uclassAddr);

// ── Resolving a UFunction BY NAME on a class, INCLUDING inherited ones ──────
// [INVOKEINHERIT-2026-08-20]
//
// WalkFunctions above walks one UClass's OWN UStruct::Children chain and stops there.
// That is right for LISTING — the UI attributes each function to its declaring class, and
// inheriting would repeat AActor's 140 entries under every actor class — but it is wrong
// for RESOLVING. A by-name resolver over it alone answers "Function not found" for
// `SetActorHiddenInGame` on a StaticMeshActor, a function the tool's own listing produced,
// while the same call on an instance whose class IS Actor works. AActor declares 140
// functions, APawn 33, ACharacter 48 — none of them would be reachable by name on a derived
// instance, K2_TeleportTo, SetActorLocation and Jump among them.
//
// The traversal lives here, in the header, ON PURPOSE: its two call sites are in Frieren.cpp
// and Mimic.cpp. Taking the per-class listing and the super read as callables lets a test
// drive a synthetic class chain and keeps this free of any memory access.
//
// ⚠ Both passes run over the WHOLE chain before the other begins. An exact match on a base
// class must beat a case-insensitive match on a derived one, so this cannot be written as
// "try both at each level on the way up".
template <class ListFuncs, class ReadSuper>
inline bool ResolveFunctionInChain(uintptr_t classAddr, const char* funcName,
                                   ListFuncs listFuncs, ReadSuper readSuper,
                                   FunctionInfo& out, int* levelsWalked = nullptr) {
    if (levelsWalked) *levelsWalked = 0;
    if (!classAddr || !funcName || !funcName[0]) return false;

    // Collect the chain first. A malformed/mid-teardown SuperStruct can point at itself or
    // form a cycle, so bound it the way Dunste::FindFuncByName already does.
    constexpr int kMaxSuperDepth = 64;
    std::vector<std::vector<FunctionInfo>> levels;
    uintptr_t cls = classAddr;
    for (int depth = 0; cls && depth < kMaxSuperDepth; ++depth) {
        levels.push_back(listFuncs(cls));
        uintptr_t super = 0;
        if (!readSuper(cls, super) || super == 0 || super == cls) break;
        cls = super;
    }
    if (levelsWalked) *levelsWalked = static_cast<int>(levels.size());

    // Pass 1: exact, most-derived first, so an override beats the base it overrides.
    for (const auto& level : levels)
        for (const auto& f : level)
            if (f.name == funcName) { out = f; return true; }

    // Pass 2: case-insensitive, same order. Kept as a separate sweep — see the note above.
    std::string want(funcName);
    std::transform(want.begin(), want.end(), want.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const auto& level : levels) {
        for (const auto& f : level) {
            std::string have = f.name;
            std::transform(have.begin(), have.end(), have.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (have == want) { out = f; return true; }
        }
    }
    return false;
}

// [VND584-04] UClass::Interfaces holds TArray<FImplementedInterface>: 16-byte elements { UClass* Class; int32
// PointerOffset; bool bImplementedByK2; } (4.18 .. 5.8). One entry, as Ubel reads it.
struct ImplementedInterface {
    uintptr_t cls = 0;
    int32_t   pointerOffset = 0;
    bool      byK2 = false;
};

// The entry through which `classAddr`'s chain implements `iface`, most-derived level first: an entry whose class is
// `iface` or derives from it (UClass::IsChildOf). `nativeOnly` skips entries a Blueprint implements, as
// UObject::GetInterfaceAddress does for a native interface. False when there is none.
template <class ReadSuper, class ListInterfaces>
inline bool FindImplementedInterface(uintptr_t classAddr, uintptr_t iface, bool nativeOnly, ReadSuper readSuper,
                                     ListInterfaces listInterfaces, ImplementedInterface& out) {
    if (!classAddr || !iface) return false;
    constexpr int kMaxSuperDepth = 64;
    auto isChildOf = [&](uintptr_t c) {
        for (int depth = 0; c && depth < kMaxSuperDepth; ++depth) {
            if (c == iface) return true;
            uintptr_t s = 0;
            if (!readSuper(c, s) || s == c) break;
            c = s;
        }
        return false;
    };
    uintptr_t cls = classAddr;
    for (int depth = 0; cls && depth < kMaxSuperDepth; ++depth) {
        for (const ImplementedInterface& ii : listInterfaces(cls)) {
            if (nativeOnly && ii.byK2) continue;
            if (isChildOf(ii.cls)) { out = ii; return true; }
        }
        uintptr_t super = 0;
        if (!readSuper(cls, super) || super == cls) break;
        cls = super;
    }
    return false;
}

// UObject::GetInterfaceAddress, for an invoke's InterfaceProperty parameter: a Blueprint (non-native) interface's
// address is the object itself; a native interface's is the object + the PointerOffset of the first entry implemented
// natively, and null when only a Blueprint implements it. False when the class does not implement `iface` at all.
template <class ReadSuper, class ListInterfaces>
inline bool InterfaceAddressFor(uintptr_t object, uintptr_t objectClass, uintptr_t iface, bool ifaceIsNative,
                                ReadSuper readSuper, ListInterfaces listInterfaces, uintptr_t& out) {
    out = 0;
    ImplementedInterface ii;
    if (!FindImplementedInterface(objectClass, iface, false, readSuper, listInterfaces, ii)) return false;
    if (!ifaceIsNative) { out = object; return true; }
    if (FindImplementedInterface(objectClass, iface, true, readSuper, listInterfaces, ii))
        out = object + static_cast<uintptr_t>(static_cast<intptr_t>(ii.pointerOffset));
    return true;
}

// UClass::FindFunctionByName's order: the class chain (ResolveFunctionInChain), then -- only when no level declares the
// name -- each level's implemented interfaces with their SuperStructs, most-derived level first. A function an
// implementer does not redeclare (a native implementor of a BlueprintCallable interface function) lives only on the
// interface class, so the chain alone answers "not found".
template <class ListFuncs, class ReadSuper, class ListInterfaces>
inline bool ResolveFunctionInChainOrInterfaces(uintptr_t classAddr, const char* funcName, ListFuncs listFuncs,
                                               ReadSuper readSuper, ListInterfaces listInterfaces, FunctionInfo& out,
                                               int* levelsWalked = nullptr) {
    if (ResolveFunctionInChain(classAddr, funcName, listFuncs, readSuper, out, levelsWalked)) return true;
    constexpr int kMaxSuperDepth = 64;
    uintptr_t cls = classAddr;
    for (int depth = 0; cls && depth < kMaxSuperDepth; ++depth) {
        for (const ImplementedInterface& ii : listInterfaces(cls))
            if (ii.cls && ResolveFunctionInChain(ii.cls, funcName, listFuncs, readSuper, out)) return true;
        uintptr_t super = 0;
        if (!readSuper(cls, super) || super == cls) break;
        cls = super;
    }
    return false;
}

// [VND584-04] The functions a class gets only through the interfaces its chain implements -- exactly the names an
// invoke by name reaches through ResolveFunctionInChainOrInterfaces' second pass, so a function LIST can offer them.
// A name any level of the class chain declares is left out (the chain answers it first), and so is everything from
// UInterface up, which no interface declares. Each is tagged with the interface level that declares it; a name met
// twice keeps the first, in the resolver's own order.
template <class ListFuncs, class ReadSuper, class ListInterfaces, class IsInterfaceBase>
inline std::vector<FunctionInfo> InterfaceFunctionsOf(uintptr_t classAddr, ListFuncs listFuncs, ReadSuper readSuper,
                                                     ListInterfaces listInterfaces, IsInterfaceBase isInterfaceBase) {
    std::vector<FunctionInfo> out;
    if (!classAddr) return out;
    constexpr int kMaxSuperDepth = 64;
    std::vector<uintptr_t> chain;
    std::unordered_set<std::string> seen;
    for (uintptr_t cls = classAddr; cls && chain.size() < kMaxSuperDepth;) {
        chain.push_back(cls);
        for (const FunctionInfo& f : listFuncs(cls)) seen.insert(f.name);
        uintptr_t super = 0;
        if (!readSuper(cls, super) || super == cls) break;
        cls = super;
    }
    for (uintptr_t cls : chain) {
        for (const ImplementedInterface& ii : listInterfaces(cls)) {
            int depth = 0;
            for (uintptr_t lvl = ii.cls; lvl && !isInterfaceBase(lvl) && depth < kMaxSuperDepth; ++depth) {
                for (FunctionInfo f : listFuncs(lvl)) {
                    if (!seen.insert(f.name).second) continue;
                    f.viaInterface = lvl;
                    out.push_back(std::move(f));
                }
                uintptr_t super = 0;
                if (!readSuper(lvl, super) || super == lvl) break;
                lvl = super;
            }
        }
    }
    return out;
}

// [VND584-06] Is `owner` -- a UFunction's Outer, the class that declares it -- `classAddr` or one of its SuperStructs?
// A CE invoke form resolves its UFunction* once and FIRE sends it back later; a Blueprint class reloaded meanwhile can
// leave that address holding another class's UFunction, which still passes the meta-class check, and ProcessEvent then
// runs it on an instance of the wrong class (Dumper-7 015c04b met the same hazard). Bounded like the resolver above.
template <class ReadSuper>
inline bool IsClassInChain(uintptr_t classAddr, uintptr_t owner, ReadSuper readSuper) {
    if (!classAddr || !owner) return false;
    constexpr int kMaxSuperDepth = 64;
    uintptr_t cls = classAddr;
    for (int depth = 0; cls && depth < kMaxSuperDepth; ++depth) {
        if (cls == owner) return true;
        uintptr_t super = 0;
        if (!readSuper(cls, super) || super == cls) break;
        cls = super;
    }
    return false;
}

// Resolve a SINGLE UFunction* to its (name, fullName, functionFlags, numParms,
// parmsSize) — no param-chain walk. Validates the meta-class name == "Function"
// first so a stale/recycled pointer (e.g. one recorded by the Live PE profiler
// before a GC/level-load reused its slot) fails safe. Returns false when funcAddr
// is not (or no longer) a UFunction. An address freed and taken by ANOTHER
// UFunction still passes, under the new function's name: the profiler's readers go
// through DescribeFunction, which compares the names (the function's and its
// class's) read at the first call.
bool ResolveFunctionInfo(uintptr_t funcAddr, FunctionInfo& out);

// [FUNCPARM-CONSUMERS] The return value's slot in the parameter buffer, from the function's own chain —
// the entry flagged CPF_ReturnParm (its Offset_Internal and ElementSize). ResolveFunctionInfo reads only the
// tail, which records where the return starts but not how long it is. False when the function has no return
// or the chain cannot be read.
bool ReadReturnSlot(uintptr_t funcAddr, int32_t& offset, int32_t& size);

// A function's arguments in the order a call gives them: its parameters without the return value. False when the chain
// cannot be read; `args` then holds what came before.
struct FunctionArg {
    uintptr_t prop  = 0;    // the FProperty* (UProperty* before 4.25)
    uint64_t  flags = 0;    // its EPropertyFlags
    bool IsConst() const     { return (flags & 0x2) != 0; }          // CPF_ConstParm
    bool IsOut() const       { return (flags & 0x100) != 0; }        // CPF_OutParm: a result or any reference, a constant one too
    bool IsReference() const { return (flags & 0x08000000) != 0; }   // CPF_ReferenceParm: what the caller passes comes in
};
bool ReadArguments(uintptr_t funcAddr, std::vector<FunctionArg>& args);
// Is this property an FRandomStream? Drawing from one moves it on, so a constant reference to it is no promise.
bool IsRandomStream(uintptr_t prop);
// The class an object or interface property's values are of, as it is declared; 0 for any other property.
uintptr_t DeclaredClassOf(uintptr_t prop);
// The property an array's elements are described by, 0 when that cannot be read.
uintptr_t ElementPropertyOf(uintptr_t arrayProp);
// The functions a class declares itself, not those it inherits: each one's name and address.
std::vector<std::pair<std::string, uintptr_t>> DeclaredFunctions(uintptr_t cls);

// Which of a function's arguments it may assign, one bit each (bit 0 is the first; the return value is not counted).
// `outs`: a result only, or a value it changes; a random stream is one, though it is declared const, since drawing from it
// moves it on. `constRefs`: declared const, which a few engine functions (Array_Add) are not true to. False when the chain cannot be read, or has more than the bits hold.
bool ReadAssignedArgs(uintptr_t funcAddr, uint64_t& outs, uint64_t& constRefs);

// [UE-OVERRIDE-411] How many bytes a ProcessEvent buffer for a function gets -- never fewer than its
// own parameter chain ends at, whatever ParmsSize the tail read gave (DynOff::ProcessEventBufferBytes says why).
// The first form uses the chain WalkFunctions read into fi.params; a FunctionInfo without it (ResolveFunctionInfo's)
// takes the second, which reads the chain at funcAddr.
uint32_t ParamBufferSize(const FunctionInfo& fi);
uint32_t ParamBufferSize(uintptr_t funcAddr, uint16_t parmsSize);

// [TRACE-UNLOADED-NAMES] A function the game unloads before Stop keeps the name it had when it fired.
//
// What CaptureFunctionIdentity reads beyond the FNames, decided on the pipe thread before a recording starts: the
// FunctionFlags offset (deciding it can run a GObjects vote, which must never happen on the game thread), where
// NumParms / ParmsSize sit after it, and UMG's widget classes, so "its class is a widget's" is a compare of
// addresses up the super chain. flagsOffset <= 0 reads no flags.
struct FunctionCaptureSetup {
    int flagsOffset = -1;
    int tailOffset  = 0;
    std::vector<uintptr_t> widgetBases;   // at most four are used
};
// Decides the setup (pipe thread). The widget classes are looked up once per process and kept.
FunctionCaptureSetup PrepareFunctionCapture();
// Installs it for CaptureFunctionIdentity. Call before Linie::StartRecording: the table's lock orders the two.
void SetFunctionCapture(const FunctionCaptureSetup& setup);
// Linie's identity reader, run on the hook under the table's lock while `func` is being dispatched: ReadSafe loads
// only -- no allocation, no lock, no string, never the flags vote. False when the function's own FName cannot be
// read; a class that cannot be read leaves the class fields 0.
bool CaptureFunctionIdentity(uintptr_t func, Linie::FuncIdentity& out);
// Linie's key check on every later call: the function's FName ints and its Outer, three loads. False when the FName
// cannot be read.
bool ReadFunctionKey(uintptr_t func, int32_t& nameIndex, int32_t& nameNumber, uint64_t& outer);

// What a recorded function address is at read time, against what the table read at its first call.
//   Live     -- still in its GUObjectArray slot, under the name it was read with, in the class it was read with
//               (or never read: named now)
//   Recycled -- still in a slot under ANOTHER name or class: freed, and another function took the address
//   Unloaded -- no longer in its slot; named from what was read
//   Unnamed  -- gone, and never read
enum class FuncState { Live, Unloaded, Recycled, Unnamed };
// The decision alone, for tests: `slotLive` is GetByIndex(GetIndex(func)) == func, `witnessRead` whether its FName
// could be read, `now` that FName, `nowClass` its Outer's ({0, 0} when it could not be read).
FuncState ClassifyFunctionState(bool slotLive, bool witnessRead, const NameWitness& now, const NameWitness& nowClass,
                                const Linie::FuncIdentity& ident);
FuncState ClassifyFunction(uintptr_t func, const Linie::FuncIdentity& ident);

// A recorded function as the pipe sends it. Live: what ResolveFunctionInfo reads now; a live function it refuses
// (a UFunction subclass that is not literally "Function") is named from the capture, or Unnamed without one. Unloaded
// and Recycled: the captured names, flags and parameters, and `widgetKnown` with the captured widget test -- a dead
// class cannot be asked. Unnamed: nothing.
struct FunctionDescription {
    FuncState   state = FuncState::Unnamed;
    std::string name;
    std::string className;
    uint32_t    functionFlags = 0;
    uint8_t     numParms      = 0;
    uint16_t    parmsSize     = 0;
    bool        widgetKnown   = false;
    bool        isWidget      = false;
};
FunctionDescription DescribeFunction(uintptr_t func, const Linie::FuncIdentity& ident);

// ============================================================
// [LIVEFUNCS-STEP2] Parameter snapshots (docs/live-funcs-timeline-plan.md, "Step 2 design"): what a chosen
// function's parameters are -- read once per arm while the function is alive -- and how a copy of its parameter
// block decodes after Stop.
// ============================================================

// Which way a parameter goes, from its property flags. A `const T&` carries CPF_OutParm as well as CPF_ConstParm and
// CPF_ReferenceParm (UHT's own flags), so "out" alone over-reports; the return value is CPF_ReturnParm | CPF_OutParm.
enum class ParamKind : uint8_t { In, ConstRef, Out, InOut, Return };
// A live function's name key: its FName ints and its class's (its Outer's). Loads only. False when the function's
// FName cannot be read; the class half is 0 when its Outer or the Outer's FName cannot be.
bool ReadNameKey(uintptr_t func, Linie::NameKey& out);
// Linie's ObjectNameReader: an object's FName ints. Loads only -- no lock, no string -- on the hook.
bool ReadObjectNameKey(uint64_t obj, int32_t& nameIndex, int32_t& nameNumber);
// Whether `key` still names what the UI showed: the function's and its class's names as Serie renders them, the
// Number included ("Fire_2"). The Start's check of every tick and choice by name.
bool NameKeyMatches(const Linie::NameKey& key, const std::string& className, const std::string& funcName);

// One parameter of a chosen function, by value: nothing in it points into the engine, so it stays true after the
// function unloads.
struct ParamField {
    std::string name;
    std::string typeName;
    int32_t     offset   = 0;
    int32_t     size     = 0;   // one element
    int32_t     arrayDim = 1;
    uint64_t    flags    = 0;
    ParamKind   kind     = ParamKind::In;
    uint8_t     boolMask   = 0;   // a packed bool's bit
    bool        boolNative = false;
    std::string structType;       // a StructProperty's UScriptStruct
    std::string objClass;         // an object-family property's PropertyClass
    // [VND584-04] An InterfaceProperty's InterfaceClass ADDRESS -- the one engine pointer here, for an invoke that
    // reads it at once, while the function is alive. A layout kept past an unload must not use it.
    uintptr_t   interfaceClass = 0;
    std::vector<ParamField> sub;  // a struct's members, its supers' first, kParamStructDepth deep at most
    std::string enumName;         // an EnumProperty's UEnum, or a ByteProperty's with one
    bool        enumUnsigned = false;   // an EnumProperty stored as an unsigned integer
    std::vector<std::pair<int64_t, std::string>> enumEntries;   // that enum's table, read fresh (never a cache's)
    uint8_t     optLayout    = 0; // an OptionalProperty's OptionalLayout (UE 5.4+), its wrapped type and size
    std::string optInnerType;
    int32_t     optInnerSize = 0;
};
inline constexpr int kParamStructDepth = 4;     // struct members nest this deep at most (a struct may hold itself)
inline constexpr int kParamLeaves      = 256;   // members captured per function at most
// A chosen function's parameters, read once per arm while it is alive.
struct ParamLayout {
    uintptr_t   func = 0;
    std::string funcName;
    std::string className;
    uint32_t    functionFlags = 0;
    uint16_t    parmsSize     = 0;
    uint8_t     numParms      = 0;
    uint32_t    layoutEnd     = 0;   // past the last parameter: its offset + size * arrayDim
    std::vector<ParamField> params;
    // kParamLeaves or kParamStructDepth stopped a struct's members short, so some member is not in `params`.
    bool        truncated     = false;
};
// The function's OWN chain -- never its SuperStruct's (an override's parent) -- in this engine's property model, kept
// to its CPF_Parm entries (a Blueprint function's locals follow them). False with `why` when `func` is not a
// UFunction, has no parameter, or reads as an implausible layout.
bool CaptureParamLayout(uintptr_t func, ParamLayout& out, std::string& why);

// [LIVEFUNCS-STEP2] The background read of the arms' layouts. The checks one arm goes through, injectable so a
// test needs no game memory: is it still the function that was armed, before and after its layout is read.
struct ArmCaptureOps {
    FuncState (*classify)(uintptr_t func, const Linie::FuncIdentity& ident) = nullptr;
    bool (*readKey)(uintptr_t func, Linie::NameKey& key, uint64_t& outer) = nullptr;   // the live name key and Outer
    bool (*capture)(uintptr_t func, ParamLayout& out, std::string& why) = nullptr;
    uint64_t (*nowMs)() = nullptr;   // the table's clock, which stamped each arm
    bool tailDecided = false;        // the flags offset is decided: NumParms / ParmsSize can be checked against it
};
ArmCaptureOps DefaultArmCaptureOps();
// A layout read once, by the full key that made it: the address, its Outer and the four name ints. Owned by the
// one worker that reads a recording's arms; never a cache keyed by address alone (the second design critic).
struct ArmLayoutMemo {
    struct Key {
        uintptr_t addr; uint64_t outer; Linie::NameKey name;
        bool operator<(const Key& o) const {
            if (addr != o.addr) return addr < o.addr;
            if (outer != o.outer) return outer < o.outer;
            return name < o.name;
        }
    };
    std::map<Key, std::shared_ptr<const ParamLayout>> layouts;
    size_t captures = 0;   // CaptureParamLayout runs, for the test of reuse
};
// One pass over the arms not yet taken, at most `maxArms`: each checked live, read, checked again and published --
// Read, UnloadedBeforeRead, ReplacedBeforeRead, Doubtful (it still decodes) or Failed -- with its arm-to-read wait.
// Returns how many arms it handled.
size_t RunArmCapturePass(Linie::ArmState& st, size_t maxArms, const ArmCaptureOps& ops, ArmLayoutMemo& memo);

// [LIVEFUNCS-STEP2] A parameter copy decoded after Stop, against its arm's layout. Each value says how far to trust it.
enum class SnapMark : uint8_t {
    Exact   = 0,   // decoded from the copy alone
    Now     = 1,   // names what is at that address now, which may not be what was there at the call
    Gone    = 2,   // an address that holds no live object now
    Missing = 3,   // not in this copy: past its end, or not a value this copy carries (an In after the call)
    Header  = 4,   // a string's or a container's header only; its data was not copied
    Raw     = 5,   // a type the decoder does not read: hex
};
struct SnapValue {
    std::string            text;
    SnapMark               mark = SnapMark::Exact;
    std::vector<SnapValue> sub;   // a struct's members, in its layout's order
};
// What decoding needs from the process, injectable so a test needs no game: FName text, and an object's liveness.
struct SnapDecodeCtx {
    std::string (*fname)(int32_t index, int32_t number) = nullptr;
    bool (*object)(uintptr_t ptr, std::string& name, std::string& className) = nullptr;
    uintptr_t (*weak)(int32_t objectIndex, int32_t serial) = nullptr;            // ResolveWeakObjectPtr
    const char* (*garbageTag)(uintptr_t target, int32_t objectIndex) = nullptr;  // WeakTargetGarbageTag
    // The soft and lazy pointers' shapes; -1 / 0 ask the engine (SoftPathOffset, SoftPathIsTopLevel, SizeofFName,
    // LazyGuidOffset), a test sets them.
    int softPathOffset = -1;
    int softTopLevel   = -1;
    int fnameSize      = 0;
    int lazyGuidOffset = -1;
};
// One value per parameter of `layout`, in order. `after`: the copy taken when the call returned, which carries the
// out parameters and the return value -- the rest read Missing; an entry copy reads the return value Missing.
std::vector<SnapValue> DecodeParamSnapshot(const ParamLayout& layout, const uint8_t* bytes, uint32_t len, bool after,
                                           const SnapDecodeCtx& ctx);
// [LIVEFUNCS-STEP2] One snapshot slot decoded with ITS arm's layout. Every load of a function is an arm of its own and
// a slot says which arm wrote it, so two loads of one name never share a layout. `layout` is that arm's; nullptr -- and
// no values -- when the arm has none (sealed before its read, unloaded or replaced first, refused, or not in `arms`),
// which leaves the slot raw for the reader, `state` and `why` saying why.
struct SlotDecode {
    const ParamLayout*     layout = nullptr;
    Linie::ArmLayoutState  state  = Linie::ArmLayoutState::Pending;
    std::string            why;
    std::vector<SnapValue> values;
};
SlotDecode DecodeSlot(const std::vector<Linie::ArmView>& arms, uint32_t arm, const uint8_t* bytes, uint32_t len,
                      bool after, const SnapDecodeCtx& ctx);

inline ParamKind ParamKindOf(uint64_t propertyFlags) {
    constexpr uint64_t kOut = 0x100, kReturn = 0x400, kConst = 0x2, kReference = 0x08000000;
    if (propertyFlags & kReturn) return ParamKind::Return;
    if (!(propertyFlags & kOut)) return ParamKind::In;
    if (propertyFlags & kConst) return ParamKind::ConstRef;
    return (propertyFlags & kReference) ? ParamKind::InOut : ParamKind::Out;
}

// [VND584-01] An invoke's object-pointer parameters. TWeakObjectPtr / TSoftObjectPtr / TSoftClassPtr begin with
// FWeakObjectPtr { int32 ObjectIndex, int32 SerialNumber } (UE 5.8 WeakObjectPtr.h, PersistentObjectPtr.h), yet the
// invoke paths write the address of the object the user picked there. The engine would read that address as the pair
// and resolve it to null, and ProcessEvent would still report success. So the DLL swaps a picked address for the
// engine's own value before ProcessEvent; this says which slots.
enum class ObjectParamAction : uint8_t { Leave, ConvertWeak, ConvertSoft, Refuse };
// The slots the rewrite looks at, and so the only ones probed for a live object: the probe reads value+0x0C, and every
// double / int64 / FName of a call would otherwise be a faulting read (1000.0 is a non-canonical address). The return
// value is the callee's. An Out slot is not: UHT gives a non-const `T&` CPF_OutParm alone (CPF_ReferenceParm only with
// const), so an in/out C++ reference reads as Out, and a callee that assigns it frees the engine-made path through
// FMemory, the allocator that made it.
inline bool IsObjectPointerSlot(const std::string& typeName, ParamKind kind) {
    return kind != ParamKind::Return
        && (typeName == "WeakObjectProperty" || typeName == "SoftObjectProperty" || typeName == "SoftClassProperty"
            || typeName == "LazyObjectProperty");
}
inline ObjectParamAction ClassifyObjectParam(const std::string& typeName, int32_t size, ParamKind kind,
                                             uint64_t leadingQword, bool leadsWithLiveObject) {
    const bool weak = typeName == "WeakObjectProperty";
    const bool lazy = typeName == "LazyObjectProperty";
    if (!IsObjectPointerSlot(typeName, kind)) return ObjectParamAction::Leave;
    // Zero is null in all three. A value that is not a live object's address is one the caller encoded itself, and it
    // goes through unchanged.
    if (leadingQword == 0 || !leadsWithLiveObject) return ObjectParamAction::Leave;
    // A lazy pointer resolves by a GUID nothing here can make (UHT refuses lazy UFunction parameters anyway), and a weak
    // pointer of any size but 8 is the remote-handle shape [VND583-15] this does not model.
    if (lazy || (weak && size != 8)) return ObjectParamAction::Refuse;
    return weak ? ObjectParamAction::ConvertWeak : ObjectParamAction::ConvertSoft;
}

// What PrepareObjectParams asks of the process, injectable so a test needs no game memory.
struct ObjectParamOps {
    bool (*isLiveObject)(uintptr_t addr) = nullptr;
    // [VND584-04] UObject::GetInterfaceAddress for an InterfaceProperty slot (InterfaceAddressFor): 1 with `out` set
    // (null is a legal answer -- a native interface only a Blueprint implements), 0 when the object does not implement
    // `iface` (`why` says so), -1 when it cannot be told on this build (UClass::Interfaces unmeasured).
    int (*interfaceAddress)(uintptr_t object, uintptr_t iface, void* ctx, uintptr_t& out, std::string& why) = nullptr;
    // The engine's TSoftObjectPtr for `object`, as bytes: KismetSystemLibrary::Conv_ObjectToSoftObjectReference, which
    // assigns the object's weak serial and builds its FSoftObjectPath (4.18 to 5.8). False with `why` when it cannot.
    bool (*makeSoftReference)(uintptr_t object, void* ctx, std::vector<uint8_t>& out, std::string& why) = nullptr;
    // UE's own weak resolve (ResolveWeakObjectPtr): the pair the engine made must lead back to the object.
    uintptr_t (*resolveWeak)(int32_t index, int32_t serial) = nullptr;
    void* ctx = nullptr;
};
// Rewrite every input slot of `layout` in `params` that holds a picked object's address into the engine's value for
// it. False with `why` when a slot holds an object that cannot be passed: the invoke is then refused, not sent with a
// null the caller did not ask for. `converted` counts the slots rewritten.
bool PrepareObjectParams(const ParamLayout& layout, uint8_t* params, size_t size, const ObjectParamOps& ops,
                         int& converted, std::string& why);

// [VND584-04] Where UClass::Interfaces sits in `cls`: the first 8-aligned offset in [from, to] holding a TArray
// { Data, Num, Max } of 16-byte FImplementedInterface entries that are all plausible and include `knownIface` --
// Dumper-7's FindImplementedInterfacesOffset, with ActorComponent and Interface_AssetUserData. -1 when none fits.
int FindClassInterfacesOffset(uintptr_t cls, uintptr_t knownIface, int from, int to);
// The interfaces `cls` itself implements (its own entries), read at the measured offset, measuring it on first use;
// empty while it is unmeasured. ClassInterfacesMeasured() says which.
std::vector<ImplementedInterface> ClassInterfaces(uintptr_t cls);
bool ClassInterfacesMeasured();
// [VND584-04] InterfaceFunctionsOf on the live class: the functions `cls` gets only through an implemented interface.
// Empty while UClass::Interfaces is unmeasured.
std::vector<FunctionInfo> WalkInterfaceFunctions(uintptr_t cls);
// [VND584-04] Does a meta class's name name a CLASS -- UClass ("Class") and its Blueprint kinds, all "...Class" -- as
// against a struct ("ScriptStruct", "UserDefinedStruct")? Only a class has UClass::Interfaces to read.
inline bool IsClassMetaName(const std::string& metaName) {
    constexpr char kSuffix[] = "Class";
    constexpr size_t n = sizeof kSuffix - 1;
    return metaName.size() >= n && metaName.compare(metaName.size() - n, n, kSuffix) == 0;
}
// A native (C++) class lives in a /Script/ package; a Blueprint one does not. UObject::GetInterfaceAddress branches on it.
bool IsNativeClass(uintptr_t cls);

// [VND583-01] UFunction::FunctionFlags' offset as decided by the one-shot vote
// (DynOff::UFUNCTION_FLAGS), running the vote on first use. 0 = undecided (the offsets probe
// has not run, or it could not measure) -- the caller then keeps its primary + sweep.
int FunctionFlagsOffset();

// [RESCAN-DECOY-REINIT] Forget the FunctionFlags vote and the tail it measured, under the vote's lock: the next
// FunctionFlagsOffset() votes again, once the offsets probe has run. For apply_rescan's replacement of a GObjects that
// read no objects, whose vote sampled an empty pool.
void ResetFunctionFlagsVote();

// [RESCAN-DECOY-REINIT] Forget the lazy layout probes that latch once the offsets are validated -- sizeof / alignof
// FName, FSoftObjectPath's shape -- so a replacement's pool measures them again.
void ResetValidatedLayoutProbes();

// [UE-OVERRIDE-411] Whether a UE version override fits the UFunction tail this game actually has. A version's
// layout puts NumParms / ParmsSize where its FunctionTailShiftFor says, and the sampled UFunctions say where they are.
// The readers follow the measurement whenever there is one (DynOff::FunctionTailReadBase), so set_ue_version_override
// refuses a version the measurement contradicts as a version wrong for this game, not to protect those reads. Runs the
// FunctionFlags vote first when nothing has asked for it yet, and measures again when that vote could not; a held
// measurement judges before a re-init's probe has run. Unmeasured when there is none to hold and no scan has run (there
// is nothing to sample), or the samples do not decide.
struct OverrideTailCheck {
    DynOff::TailCheck verdict = DynOff::TailCheck::Unmeasured;
    int versionBase  = -1;   // where the requested version's layout puts the tail
    int measuredBase = -1;   // where the sampled UFunctions put it
};
OverrideTailCheck CheckVersionOverrideTail(unsigned newVersion);

// [OVERRIDE-REVIEW2-LOWS] DynOff::OverrideContradictsTail for the version in force: judged as CheckVersionOverrideTail
// judges a new one, but from the held measurement alone -- get_pointers asks it on every refresh, so it never samples
// again. With an override in force it runs the one-time FunctionFlags vote first if nothing has asked for it yet (the
// vote the first function read would run, under the same version), so the panel's note is there the first time it
// looks; with none, it reads nothing.
bool OverrideInForceContradicted(unsigned versionInForce, bool userOverride);

// Get the UClass* of a UObject
uintptr_t GetClass(uintptr_t uobjectAddr);

// [STRUCTPROBE-ANY-NAME] What a property's subclass slot must hold before a reader accepts it: a UScriptStruct (or a
// subclass -- UserDefinedStruct, ...) for a StructProperty, a UClass (or a subclass) for an object property's
// PropertyClass. A printable name is not enough: on a shifted layout the slot probed first can hold ANOTHER named
// object -- a Blueprint-owned property's PostConstructLinkNext, a named UProperty.
bool IsScriptStructObject(uintptr_t obj);
bool IsClassObject(uintptr_t obj);
// [WALKCLASS-NOT-STRUCT] A UStruct of any kind -- a class, a script struct or a function, or a subclass of one: what
// walk_class can walk. A live object of any other kind (an actor at a freed class's address, an enum, an asset) is not.
bool IsStructKindObject(uintptr_t obj);
// [ENUMSLOT-ANY-NAME] The same for an enum slot: a UEnum or a subclass (UserDefinedEnum, ...). ReadPropertyEnum reads the
// slot the property TYPE has -- FByteProperty::Enum or FEnumProperty::Enum, one pointer apart -- and returns the UEnum*
// only if it is one, else 0 (also for any other type). Every enum-slot reader goes through it.
bool IsUEnumObject(uintptr_t obj);
uintptr_t ReadPropertyEnum(uintptr_t propAddr, const std::string& typeName);
// The object of the kind `isKind` tests in a property's subclass slot (DynOff::FSTRUCTPROP_STRUCT), else 0. Kept in
// Ubel, which a test target compiles. [FRIEREN-PROBE-OVERRUN] Once a real struct has been read out of the slot, the
// slot's own answer is final; before that, one pointer either side is tried as well -- never further, which reads into
// whatever follows the property.
uintptr_t ProbeSubclassSlot(uintptr_t fieldAddr, bool (*isKind)(uintptr_t));

// Get the Outer object of a UObject
uintptr_t GetOuter(uintptr_t uobjectAddr);

// Get the FName-based name of a UObject
std::string GetName(uintptr_t uobjectAddr);

// Release the per-UObject GetName cache: gives its memory back (GetName bounds it on its own) and covers a name table
// read again. Call at snapshot/re-scan start.
void ClearNameCache();

// Lazy UE5.5+ version marker: true once any class walk has encountered a reflected
// Utf8StrProperty or AnsiStrProperty (those FProperty types were added in UE5.5).
// Set cheaply during WalkClass (a string compare on data it already reads); the
// version badge refines off it (Frieren::UE5_GetVersion) without a dedicated scan.
bool SawUtf8OrAnsiStr();

// Get the full path name (e.g., /Game/BP_Player.BP_Player_C)
std::string GetFullName(uintptr_t uobjectAddr);

// Resolve an FProperty (UE4.25+/UE5) or UProperty (UE4 <4.25) address to its
// (name, type). Validates by requiring the type name to contain "Property"
// (e.g. "FloatProperty", "StructProperty"); returns false for anything that
// doesn't deref to a real property — used by the function->property xref scan
// to confirm a bytecode-embedded pointer really is a property descriptor.
bool ResolvePropertyNameType(uintptr_t fieldAddr, std::string& outName, std::string& outType);

// Get the internal index of a UObject
int32_t GetIndex(uintptr_t uobjectAddr);

// --- String-reading helpers (Value Search) ---
//
// Read an FString (TArray<TCHAR>) at instanceAddr + offset into UTF-8.
// Returns "" on failure or out-of-range length. Caps at kMaxFStringChars
// (8192) wide chars — the cap bounds the allocation against a garbage Count
// from freed memory, not string length, so long descriptions/dialogue lines
// resolve rather than reading as "(empty)".
std::string ReadFStringAt(uintptr_t instanceAddr, int32_t offset);

// [VND9-04] The three string properties share FString's { Data, Num, Max } template and differ only in character
// width: 2 for StrProperty, 1 for UE 5.5's Utf8StrProperty / AnsiStrProperty, 0 for any other type. A site that
// knows only "StrProperty" reads a narrow string as a pointer's bytes, or decodes it as UTF-16.
inline int StringPropertyWidth(const std::string& typeName) {
    return typeName == "StrProperty" ? 2
         : (typeName == "Utf8StrProperty" || typeName == "AnsiStrProperty") ? 1 : 0;
}
// A string property's text at instanceAddr + offset, decoded at its type's width, as UTF-8; "" for a type that is
// not a string, or for no text.
std::string ReadStringPropertyAt(const std::string& typeName, uintptr_t instanceAddr, int32_t offset);

// [VND9-03] A returned or out string's TEXT, read from a post-call parameter buffer. Its 16 bytes are a
// { Data, Num, Max } header whose Data points at the engine's allocation, which nothing outside the game process can
// follow -- so the pipe sent only the header, and FIRE showed 16 raw bytes where the CE route shows the text.
struct StringResult {
    int32_t     offset = -1;
    std::string name;
    std::string text;
    bool        read = false;   // false: the header names text that did not read (a bad Data pointer)
};
// Only a return or out parameter of a string type, and never a slot in `ownOffsets` -- the caller's own input
// buffers, freed by the time this runs. Leaves the engine's allocation alone: nothing here frees it.
std::vector<StringResult> ReadStringResults(const std::vector<FunctionParam>& params, const uint8_t* buf, size_t size,
                                            const std::vector<int32_t>& ownOffsets);
// The same for one UFunction, from its own parameter chain.
std::vector<StringResult> ReadStringResultsFor(uintptr_t func, const uint8_t* buf, size_t size,
                                               const std::vector<int32_t>& ownOffsets);

// Read an FName at instanceAddr + offset and resolve it to a string
// via Serie::GetString. Returns "" on failure or "None" for the
// canonical empty FName. Handles both 8-byte (Index+Number) and
// 12-byte (CasePreservingName) FName layouts.
std::string ReadFNameAt(uintptr_t instanceAddr, int32_t offset);

// Read an FText at instanceAddr + offset and return the embedded
// display string. Cooked builds vary; the implementation probes a
// handful of well-known offsets inside the ITextData payload looking
// for a valid FString header. Returns "" if nothing resolvable.
std::string ReadFTextStringAt(uintptr_t instanceAddr, int32_t offset);

// Whether the value a string reader above answered "" for is there to be read: false when the memory of the value, or
// of its text, is not, so that nothing is known of it; true for a value that is empty. For the three string types,
// NameProperty and TextProperty; false for any other.
bool StringValueReadable(const std::string& typeName, uintptr_t addr);

// --- Live Instance Walking ---

// A single field value read from a live instance
struct LiveFieldValue {
    std::string name;
    std::string typeName;
    int32_t     offset   = 0;
    int32_t     size     = 0;

    // Raw hex value (always populated for readable fields)
    std::string hexValue;

    // Human-readable typed value (for Float, Int, Bool, etc.)
    std::string typedValue;

    // For ObjectProperty: pointer to the referenced object
    uintptr_t   ptrValue     = 0;
    std::string ptrName;          // Name of the pointed-to object
    std::string ptrClassName;     // Class name of the pointed-to object
    uintptr_t   ptrClassAddr = 0; // UClass* of the pointed-to object (for CSX drilldown)
    // [CEXML-HANDLE-HOP] ptrValue was resolved from a handle (an FWeakObjectPtr) where the row's own type does not
    // say so: an OptionalProperty wrapping a weak / soft / lazy pointer. A row typed as a handle is known by its type.
    bool        ptrViaHandle = false;

    // [FIXED-ARRAY-PAST-FIRST-2026-12-23] A property of a fixed number of values: the row is its first value, `fixedCount`
    // says how many there are, and `fixedElements` holds a row for each of them up to the walk's array limit. They lie
    // inline: element i is at offset + i * size, and no pointer leads to them.
    int32_t     fixedIndex = -1;
    int32_t     fixedCount = 1;
    std::vector<LiveFieldValue> fixedElements;

    // For BoolProperty: bit field info
    int32_t     boolBitIndex = -1;  // Bit index (0-7) within the byte; -1 = not a bool
    uint8_t     boolFieldMask = 0;  // Raw FieldMask byte from FBoolProperty
    uint8_t     boolByteOffset = 0; // ByteOffset within the property offset
    bool        boolNative = false; // native whole-byte bool (FieldMask 0xFF) [A3-BOOL-NATIVE-NOWRITE]

    // For ArrayProperty: TArray header info
    int32_t     arrayCount = -1;  // -1 = not an array
    std::string arrayInnerType;        // Inner element type (e.g., "FloatProperty", "StructProperty")
    std::string arrayInnerStructType;  // For struct arrays: UScriptStruct name (e.g., "FVector")
    int32_t     arrayElemSize = 0;     // Element size in bytes
    uintptr_t   arrayInnerFFieldAddr = 0;  // Inner FProperty* (for read_array_elements command)
    uintptr_t   arrayInnerStructAddr = 0;  // UScriptStruct* for struct arrays
    // Layout metadata for TArray<TSoftObjectPtr/TSoftClassPtr>.
    // Lets the CE XML / CSX exporter emit per-element struct groups with
    // FName leaf(s) at the FSoftObjectPath sub-offset instead of
    // a single 8B WeakPtr-only hex. 0 means "not a soft array".
    //   FSoftObjectPtr layout per UE version — note the Tag is NOT always there:
    //     UE4 / UE5.0:  { FWeakObjectPtr(8) + Tag(4) + pad(4) + FName(8|0xC->pads to 0x10) + FString(16) }
    //     UE5.1 / 5.2:  { FWeakObjectPtr(8) + Tag(4) + pad(4) + FName x2     + FString(16) }
    //     UE5.3+:       { FWeakObjectPtr(8)                   + FName x2     + FString(16) }
    // UE 5.3 deleted TPersistentObjectPtr::TagAtLastTest, moving the path from
    // +0x10 to +0x08. Exporters MUST use softArrayPathOffset rather than baking
    // 0x10 — a CE table built with the wrong one reads AssetName as PackageName.
    int32_t     softArrayFNameSize = 0;          // sizeof(FName): 8 (normal) or 12 (CasePreservingName)
    bool        softArrayIsTopLevelAssetPath = false;  // true for UE >= 5.1 (FTopLevelAssetPath layout)
    int32_t     softArrayPathOffset = 0;         // FSoftObjectPath offset in the element (0x10 or 0x08)
    // ⛔ EXPORTERS MUST ADD THIS to a delegate field's own offset before emitting a deref.
    // UE 5.3+ puts an 8-byte access detector in front of every delegate payload in a CHECKED
    // build (Debug/Development/DebugGame); it is 0 in Shipping/Test and in every UE <= 5.2.
    // So `Offsets=[0]` applied at the field's raw offset derefs the DETECTOR, not
    // InvocationList::Data -- a CE record pointing at address 0. The full story and the
    // derivation are in Grimoire.h (kDelegateDetectorPad / DelegatePadFromElementSize).
    // ⚠ Sent from here rather than re-derived in C#/Lua ON PURPOSE: the DLL already computed
    // it from the engine's own ElementSize, and a second implementation of the same rule in
    // another language is a second thing to get wrong -- and a check against such a copy
    // verifies the copy, not the shipped rule.
    int32_t     delegatePad = 0;
    // [A4-DELEGATE-ARRAY-PAD] The SAME detector, per ELEMENT of a TArray<FScriptDelegate>: its elements are the
    // standalone unicast delegate, which carries the pad on a checked build. ⛔ Never folded into delegatePad above --
    // that one is added to the FIELD offset, and an array field's own bytes are its TArray header. 0 for every other
    // array, and always for a multicast (its invocation-list elements are the NotChecked variant, never padded).
    int32_t     arrayElemDelegatePad = 0;
    uintptr_t   arrayEnumAddr = 0;        // UEnum* for CE DropDownList sharing key
    struct EnumEntry { int64_t value; std::string name; };
    std::vector<EnumEntry> arrayEnumEntries;  // Full UEnum entries for CE DropDownList
    // Array of structs: each enum its elements' members hold, once, whose names could be read. The UEnum's address
    // (StructSubField::enumAddr) is the key.
    struct EnumTable { uintptr_t addr; std::vector<EnumEntry> entries; };
    std::vector<EnumTable> memberEnums;

    // For ArrayProperty: base address of TArray::Data (for computing element addresses)
    uintptr_t   arrayDataAddr = 0;

    // For ArrayProperty: inline element values (up to 64)
    struct ArrayElement {
        int32_t     index = 0;
        std::string value;      // Human-readable typed value
        std::string hex;        // Per-element hex string
        std::string enumName;   // Only for enum arrays
        int64_t     rawIntValue = 0;   // Raw integer for CE DropDownList (enum value or FName index)
        // Pointer array fields
        uintptr_t   ptrAddr = 0;       // UObject* value (0 = null)
        std::string ptrName;           // Object name
        std::string ptrClassName;      // Class name
        // Struct array sub-fields
        struct StructSubField {
            std::string name;
            std::string typeName;
            int32_t     offset = 0;   // relative to element start
            int32_t     size = 0;
            std::string value;        // formatted scalar value
            // Pointer resolution for ObjectProperty/ClassProperty sub-fields
            uintptr_t   ptrAddr = 0;      // UObject* value (0 = null or non-pointer)
            std::string ptrName;          // Object name
            std::string ptrClassName;     // Class name
            uintptr_t   ptrClassAddr = 0; // UClass* for CSX drilldown
            uintptr_t   enumAddr = 0;     // the member's UEnum*, 0 = not an enum
        };
        std::vector<StructSubField> structFields;
    };
    std::vector<ArrayElement> arrayElements;

    // For MapProperty: TMap header info
    int32_t     mapCount = -1;       // -1 = not a map; ≥0 = actual entry count
    std::string mapKeyType;          // Key FProperty type name (e.g. "StrProperty")
    std::string mapValueType;        // Value FProperty type name (e.g. "IntProperty")
    int32_t     mapKeySize = 0;      // Key element size in bytes
    int32_t     mapValueSize = 0;    // Value element size in bytes
    uintptr_t   mapDataAddr = 0;     // TSparseArray::Data base address
    uintptr_t   mapKeyStructAddr = 0;   // UScriptStruct* if key is StructProperty
    std::string mapKeyStructType;        // Struct name for key (e.g. "FVector")
    uintptr_t   mapValueStructAddr = 0; // UScriptStruct* if value is StructProperty
    std::string mapValueStructType;      // Struct name for value
    int32_t     mapValueOffset = 0;      // Aligned byte offset of value within TPair (may differ from mapKeySize)
    // The TSparseArray slot stride this walk ACTUALLY read the elements at.
    // Published on the wire so the UI never recomputes it: the stride needs
    // alignof(Key)/alignof(Value), which do not cross the wire, and a C#
    // re-implementation of the formula goes stale silently whenever
    // Macht::ComputeSetElementStride changes.
    int32_t     mapStride = 0;           // 0 = unknown (element data was not read)

    // For SetProperty: TSet header info
    int32_t     setCount = -1;       // -1 = not a set; ≥0 = actual entry count
    std::string setElemType;         // Element FProperty type name
    int32_t     setElemSize = 0;     // Element size in bytes
    int32_t     setStride = 0;       // As mapStride, for TSet. 0 = unknown
    uintptr_t   setDataAddr = 0;     // TSparseArray::Data base address
    uintptr_t   setElemStructAddr = 0;  // UScriptStruct* if element is StructProperty
    std::string setElemStructType;       // Struct name for element

    // For Map/Set: inline element preview (shared structure)
    struct ContainerElement {
        int32_t     index = 0;
        std::string key;           // Map: formatted key; Set: formatted element
        std::string value;         // Map: formatted value; Set: unused
        std::string keyHex;
        std::string valueHex;
        // For pointer keys/values: name, address, and class name
        std::string keyPtrName;
        uintptr_t   keyPtrAddr = 0;
        std::string keyPtrClassName;
        std::string valuePtrName;
        uintptr_t   valuePtrAddr = 0;
        std::string valuePtrClassName;
    };
    std::vector<ContainerElement> containerElements;

    // For StructProperty: inner struct info
    uintptr_t   structDataAddr  = 0;  // Absolute address of struct data (instanceAddr + offset)
    uintptr_t   structClassAddr = 0;  // UScriptStruct* for the struct type
    std::string structTypeName;       // e.g. "FGameplayAttributeData"

    // For EnumProperty / ByteProperty-with-enum
    int64_t     enumValue = 0;      // Raw enum integer value
    std::string enumName;            // Resolved enum name (e.g., "ROLE_Authority")
    uintptr_t   enumAddr  = 0;      // UEnum* address for CE DropDownList (non-array enums)
    std::vector<EnumEntry> enumEntries;  // Full UEnum entries for CE DropDownList (non-array enums)

    // For StrProperty: decoded FString value
    std::string strValue;            // UTF-8 string from FString (wchar→UTF-8)

    // Guess What: true if this field was heuristically guessed (not from UE reflection)
    bool guessed = false;

    // [LW-SUBSYSTEM-COLLECTION] A row no UPROPERTY declares but whose layout is known: an owner's subsystem map, found
    // by shape. Kept apart from `guessed` because the row is navigable and exportable as a raw offset, where a guessed
    // row is neither; an SDK or CSX exporter, which lists reflected members, leaves it out.
    bool synthetic = false;
};

// TWO different questions, each with its own constant: one shared answer would be
// wrong about both. (SANEPROPS-2026-08-26)
//
// (1) WORK cap - "how many bytes will we sweep BYTE-WISE for one object?"
//     1 MB. A recycled class pointer can read back hundreds of MB: one giant gap,
//     hundreds of millions of per-byte SEH-faulting reads in GuessGapTypes, and the
//     pipe worker wedged with the UI on it. This is also a WIRE bound: GuessGapTypes emits one field row per
//     4-byte stride in the common case, so an N-byte gap becomes ~N/4 rows that
//     Fern serialises with no cap of its own.
inline constexpr int32_t kMaxGapFillBytes = 1 * 1024 * 1024;  // 1 MB

// (2) PLAUSIBILITY ceiling - "is this class pointer real, or recycled?"
//     Admission control for caches that are NEVER erased: s_walkClassExCache
//     hands out `const ClassInfo&` and is unbounded BY DESIGN (see its note in
//     Ubel.cpp), and Aura's container / ref caches emplace permanently past
//     their refusal checks. A refused class also fails to RETURN - WalkClassEx
//     hands back an empty ClassInfo - so this must stay a bound, never `>= 0`.
//
//     WARNING: 64 MB is an ADMISSION BOUND, not a claim about UE.
//     UStruct::PropertiesSize is an int32 accumulated by UStruct::Link and the
//     engine imposes no cap. The number must sit far above every real class and
//     far below the garbage a recycled pointer reads; the samples it is derived from
//     are recorded under SANEPROPS-2026-08-26, so the next person can RE-DERIVE it
//     rather than re-guess it. If a real class is ever seen above this, RAISE it.
//
//     A real class refused here is not merely unpreviewed: WalkClassEx returns
//     EMPTY for it, so it is structurally invisible to everything built on the walk.
inline constexpr int32_t kMaxPlausiblePropertiesSize = 64 * 1024 * 1024;  // 64 MB

// True when `propertiesSize` is a plausible UStruct::PropertiesSize: non-negative
// and within kMaxPlausiblePropertiesSize. A 0 is allowed (a field-less UCLASS is
// legitimate); a negative or wildly-large value means the pointer is recycled.
// Pure - unit-tested in dll_helpers_test so the bound is locked at build time.
inline bool IsPlausiblePropertiesSize(int32_t propertiesSize) {
    return propertiesSize >= 0 && propertiesSize <= kMaxPlausiblePropertiesSize;
}

// True when a completed WalkClass result may be MEMOIZED. The class caches are
// keyed by a raw UClass* the engine recycles and are never erased (see the
// note at WalkClass's try_emplace), so a single bad walk is served for the rest
// of the process — WalkInstance already owns the identical predicate but applies
// it AFTER the walk has been published, i.e. the one code path that knows the
// address is garbage has already poisoned the cache. Gate on the identity read
// instead of on the result:
//   * NEVER gate on Fields.empty() — InjectIntrinsicStructFields exists precisely
//     because an empty field list is a legitimate outcome (FDateTime/FTimespan and
//     every UCLASS that declares no own UPROPERTYs).
//   * NEVER gate on Name.empty() — Serie::GetString returns "" for an unresolved
//     obfuscated-fork tag key, so a name gate would disable class caching outright
//     on MindsEye-class forks.
// `propsSizeReadOk` is Macht::ReadSafe's discarded return: on failure it zeroes its
// out-param, and 0 is a *sane* PropertiesSize, so the size test alone cannot see an
// unmapped address. Pure — unit-tested in dll_helpers_test.
inline bool ShouldPublishClassWalk(bool propsSizeReadOk, int32_t propertiesSize) {
    return propsSizeReadOk && IsPlausiblePropertiesSize(propertiesSize);
}

// True when a UEnum member table may be MEMOIZED into the (never-erased) enum cache.
// The two failure modes look alike and must NOT be treated alike:
//   * BuildLayout FAILED (buildLayoutOk == false) -> publish. That is a COMPLETE
//     answer, not a truncated one: Neu rejects count == 0 / num <= 0, so a
//     legitimately member-less UEnum and any address that is not a UEnum both land
//     here, and refusing to cache them would re-probe on every single lookup.
//   * The entry loop BROKE mid-table (readCount < intendedCount) -> do not publish.
//     Caching a half-read table permanently splits one UEnum: values below the break
//     point resolve, values above render as raw integers, everywhere, with no retry.
// Pure — unit-tested in dll_helpers_test.
inline bool ShouldPublishEnumTable(bool buildLayoutOk, int32_t intendedCount, size_t readCount) {
    if (!buildLayoutOk) return true;
    return intendedCount >= 0 && readCount == static_cast<size_t>(intendedCount);
}

// Result of walking a live instance
struct InstanceWalkResult {
    uintptr_t   addr      = 0;
    std::string name;
    std::string className;
    uintptr_t   classAddr = 0;
    uintptr_t   outerAddr = 0;    // OuterPrivate — parent UObject
    std::string outerName;         // Name of the outer object
    std::string outerClassName;    // Class name of the outer object
    bool        isDefinition = false;  // True when viewing a class/struct definition (not a live instance)
    bool        isStale = false;   // True when classAddr looks recycled/garbage (implausible PropertiesSize)
    // [P1-WALK-UNREADABLE] The instance's own header could not be read (freed?), so nothing was walked. Distinct from
    // isStale, which means a class pointer that read back implausible -- a narrower verdict.
    bool        unreadable = false;
    // [WALK-NULLCLASS-SILENT] A walk that resolved its own class found none: the header's ClassPrivate is null or
    // unmapped. Freed and re-committed (a zeroed page), or never an object -- the Go box takes any
    // address -- so neither isStale's "implausible PropertiesSize" nor a "freed" claim fits it.
    bool        noHeader = false;
    int32_t     propsSize = 0;     // UStruct::PropertiesSize — total struct/class size in bytes
    // The reflected walk RAN and its fields below are real; only the Guess-What
    // raw-byte pass was skipped, because PropertiesSize exceeds kMaxGapFillBytes.
    // NOT staleness — a live class past the gap-fill cap (a 3.6 MB USaveGame) is not
    // a freed one. (SANEPROPS-2026-08-26)
    bool        gapFillSkipped = false;
    std::vector<LiveFieldValue> fields;
};

// Walk a live instance: read class fields + live values from memory.
// If classAddr == 0, reads ClassPrivate from the instance itself.
// arrayLimit: max array element count for inline reading (default 64, max 16384).
// previewLimit: max sub-fields to show in StructProperty preview (0 = none, default 2, max 6).
InstanceWalkResult WalkInstance(uintptr_t instanceAddr, uintptr_t classAddr = 0, int32_t arrayLimit = 64, int32_t previewLimit = 2, bool fillGaps = false);

// ============================================================
// Unmanaged-region ("hole") computation — shared by the Guess-What gap pass
// (WalkInstance) and the Native-C value scan (see docs/native-c-value-scan-spec.md).
//
// A "hole" is a byte range inside an object's footprint that NO reflected
// property covers — where non-UPROPERTY native C++ members live. These are
// PURE helpers (no game-memory reads) so they are unit-testable without a
// process. Pure algorithm helpers in an existing namespace are exempt from the
// Frieren module-naming rule (same class as GraphPath.h under Aura::).
// ============================================================

// Half-open byte interval [start, end).
struct Interval { int32_t start; int32_t end; };

// Complement of `occupied` within the window [windowStart, windowEnd): the byte
// ranges no occupied interval covers. Each occupied interval is clamped to the
// window first (a field reaching below windowStart or above windowEnd is trimmed,
// not dropped — this is what lets the leading region [windowStart, firstField)
// survive as a hole), then sorted, merged, and the gaps between merged intervals
// (plus the trailing gap to windowEnd) are returned. Empty when fully covered or
// the window is empty. Pure.
inline std::vector<Interval> ComputeHoles(const std::vector<Interval>& occupied,
                                          int32_t windowStart, int32_t windowEnd) {
    std::vector<Interval> holes;
    if (windowStart >= windowEnd) return holes;

    std::vector<Interval> clamped;
    clamped.reserve(occupied.size());
    for (const auto& iv : occupied) {
        int32_t s = iv.start, e = iv.end;
        if (s < windowStart) s = windowStart;
        if (e > windowEnd)   e = windowEnd;
        if (s >= e) continue;                  // entirely outside the window
        clamped.push_back({s, e});
    }
    std::sort(clamped.begin(), clamped.end(),
        [](const Interval& a, const Interval& b) { return a.start < b.start; });

    std::vector<Interval> merged;
    for (const auto& iv : clamped) {
        if (!merged.empty() && iv.start <= merged.back().end)
            merged.back().end = (std::max)(merged.back().end, iv.end);
        else
            merged.push_back(iv);
    }

    int32_t cursor = windowStart;
    for (const auto& iv : merged) {
        if (iv.start > cursor) holes.push_back({cursor, iv.start});
        cursor = (std::max)(cursor, iv.end);
    }
    if (cursor < windowEnd) holes.push_back({cursor, windowEnd});
    return holes;
}

// [FIXED-ARRAY-PAST-FIRST-2026-12-23] A property of a fixed number of values (`int32 Stats[4]`) is ONE FieldInfo, and
// each of its values lies inline at Offset + i * Size. A place is one value: the property itself, or one of those.
constexpr int32_t kMaxFixedPlaces = 1024;    // of one such property; a longer one is a buffer rather than a list
constexpr int32_t kMaxPastFirst   = 4000;    // a class's places past its arrays' first values, over all it holds

// How many values the property holds inline: 1 where it is no array, or where its count does not fit the struct.
inline int32_t FixedCount(const FieldInfo& f, int32_t structSize) {
    if (f.ArrayDim <= 1 || f.Size <= 0 || f.Offset < 0) return 1;
    return static_cast<int64_t>(f.Offset) + static_cast<int64_t>(f.Size) * f.ArrayDim <= structSize ? f.ArrayDim : 1;
}

// `Stats[2]` split into the property's name and the value's place in it. False for a name that names no such value.
inline bool SplitValueName(const std::string& name, std::string& property, int32_t& index) {
    if (name.size() < 4 || name.back() != ']') return false;
    const size_t open = name.rfind('[');
    if (open == std::string::npos || open == 0) return false;
    const std::string digits = name.substr(open + 1, name.size() - open - 2);
    if (digits.empty() || digits.size() > 6 || (digits.size() > 1 && digits[0] == '0')) return false;
    index = 0;
    for (const char c : digits) {
        if (c < '0' || c > '9') return false;
        index = index * 10 + (c - '0');
    }
    property = name.substr(0, open);
    return true;
}

struct FieldPlace {
    const FieldInfo* field = nullptr;
    int32_t          index = -1;    // which of the array's values; -1 where the property is no array
    int32_t          count = 1;     // how many it has
    int32_t          offset = 0;    // of this value, in the struct
    // A caller with a limit counts these apart: they must not take the room of the properties after them.
    bool        Past() const { return index > 0; }
    std::string Name() const { return index < 0 ? field->Name : field->Name + "[" + std::to_string(index) + "]"; }
};

// Every place of a walked class, in the order of its fields: `for (const FieldPlace& pl : FieldPlaces(ci))`.
class FieldPlaces {
public:
    explicit FieldPlaces(const ClassInfo& ci, int32_t most = kMaxFixedPlaces) : m_ci(ci), m_most(most > 1 ? most : 1) {}
    class It {
    public:
        It(const FieldPlaces* of, size_t at) : m_of(of), m_at(at) { Enter(); }
        const FieldPlace& operator*() const { return m_place; }
        It& operator++() {
            if (m_place.index >= 0 && m_place.index + 1 < (std::min)(m_place.count, m_of->m_most)) {
                ++m_place.index;
                m_place.offset += m_place.field->Size;
            } else {
                ++m_at;
                Enter();
            }
            return *this;
        }
        bool operator!=(const It& o) const { return m_at != o.m_at; }
    private:
        void Enter() {
            if (m_at >= m_of->m_ci.Fields.size()) return;
            const FieldInfo& f = m_of->m_ci.Fields[m_at];
            const int32_t count = FixedCount(f, m_of->m_ci.PropertiesSize);
            m_place = { &f, count > 1 ? 0 : -1, count, f.Offset };
        }
        const FieldPlaces* m_of;
        size_t             m_at;
        FieldPlace         m_place;
    };
    It begin() const { return It(this, 0); }
    It end()   const { return It(this, m_ci.Fields.size()); }
private:
    const ClassInfo& m_ci;
    int32_t          m_most;
};

// Class-level convenience: build the occupied set from a walked class's reflected
// fields (footprint = Offset + Size * ArrayDim, so a static C-array Type Foo[N]
// occupies all N elements, not just the first) and return the holes within
// [windowStart, windowEnd). The caller derives the window (typically
// [UObject header end, class PropertiesSize)). Pure (ClassInfo is already walked).
inline std::vector<Interval> ComputeClassHoles(const ClassInfo& ci,
                                               int32_t windowStart, int32_t windowEnd) {
    std::vector<Interval> occupied;
    occupied.reserve(ci.Fields.size());
    for (const auto& f : ci.Fields) {
        int32_t elemSize = (f.Size > 0) ? f.Size : 1;
        int32_t dim      = (f.ArrayDim > 0) ? f.ArrayDim : 1;
        // Guard against a garbage-huge product overflowing int32.
        int64_t span = static_cast<int64_t>(elemSize) * dim;
        if (span > 0x7FFFFFF0) span = 0x7FFFFFF0;
        occupied.push_back({ f.Offset, static_cast<int32_t>(f.Offset + span) });
    }
    return ComputeHoles(occupied, windowStart, windowEnd);
}

// [LW-SUBSYSTEM-COLLECTION] As above, with `extraOccupied` -- bytes the walk knows the layout of although no reflected
// field covers them -- taken out of the holes as well, so Guess? never lays guessed rows over a known native member.
inline std::vector<Interval> ComputeClassHoles(const ClassInfo& ci, int32_t windowStart, int32_t windowEnd,
                                               const std::vector<Interval>& extraOccupied) {
    std::vector<Interval> holes;
    for (const Interval& hole : ComputeClassHoles(ci, windowStart, windowEnd)) {
        const auto rest = ComputeHoles(extraOccupied, hole.start, hole.end);
        holes.insert(holes.end(), rest.begin(), rest.end());
    }
    return holes;
}

// Normalize a "Guess What" type label (GuessGapTypes emits confidence-suffixed
// names like "Float?", and non-numeric "Padding"/"Pointer?") to the CANONICAL
// UE property-type string the rest of the stack requires — Radar::
// TryDataTypeFromPropertyTypeName (DLL) and SnapshotNumeric.TryFromHex (C#) both
// switch on EXACT "FloatProperty"/"IntProperty"/... strings with a default-reject.
// Returns "" for labels that have no gameplay-numeric meaning (Padding / Pointer),
// signalling the caller to DROP the row. The human-readable guessed label is
// carried separately (never in the property-type field). Pure.
// === Byte-blind struct preview ===
//
// LAST RESORT ONLY. When a caller cannot resolve the UScriptStruct* it can ask
// for a hint decoded from raw bytes. That is a guess by construction and the
// reflected-layout decoder (Ubel.cpp WalkInstance's `{Name=Value}` preview) is
// always preferable.
//
// Skipping 8 bytes whenever size > 8 assumes the struct begins with a vtable.
// That is true of FGameplayAttributeData (GAS declares a virtual destructor, so
// BaseValue / CurrentValue really do sit at +8/+0xC) and FALSE of nearly every
// other USTRUCT, where it is a SILENT DROP of leading members — worse than
// garbage, because it looks right:
//   * FVector3f, 12 B, 3 floats  -> ONE number, the LAST component
//   * FLinearColor, 16 B, 4 floats -> R and G vanish, only B and A print
//
// So the skip is gated on EVIDENCE rather than on size. `size > 8` is not
// evidence of anything; a pointer-shaped first 8 bytes is.
//
// ⚠ KNOWN REMAINING GAP, deliberately not papered over: a 24-byte struct is
// 3 doubles (UE5 LWC FVector) or 6 floats, and the bytes cannot say which —
// `Radar.h` states this repo rule outright ("the STRUCT NAME does not
// determine the width and neither does the engine version"). This function
// still reads 4-byte floats, so an LWC vector still decodes wrongly. Only the
// reflected layout can settle it. Swapping one guess for another would be the
// same defect with different numbers.
//
// Pure: bytes in, string out. Lives here so dll_helpers_test can pin it — no
// target compiles Ubel.cpp.

// === Reflected struct preview ===
//
// The byte-blind decoder below cannot tell 3 doubles from
// 6 floats — Radar.h states the rule: the struct name does not determine the
// width and neither does the engine version. The only thing that CAN settle it is
// the reflected field list, and every call site that matters already holds the
// UScriptStruct*. These two are the pure half of that decode, so the width
// handling — what tells an LWC vector from six floats — is unit-pinnable.

/// Format a number for a preview cell. `%g` flips to scientific past a few digits
/// (18328.64 -> "1.833e+04"), unreadable in a value column; `%f` with trailing
/// zeros trimmed reads correctly over the whole int32/int64-ish range, falling
/// back to `%g` only where a wall of digits would be worse.
inline std::string FormatPreviewNumber(double v) {
    if (v == 0.0) return "0";
    double a = (v < 0.0) ? -v : v;
    char buf[64];
    if (a >= 1e16 || a < 1e-6) {
        snprintf(buf, sizeof(buf), "%.6g", v);   // out of human range -> %g
        return buf;
    }
    snprintf(buf, sizeof(buf), "%.4f", v);
    std::string s(buf);
    size_t dot = s.find('.');
    if (dot != std::string::npos) {
        size_t last = s.find_last_not_of('0');
        if (last == dot) last--;                 // "2245." -> "2245"
        s.erase(last + 1);
    }
    return s;
}

/// Decode ONE reflected scalar at `p`, using the property's OWN declared width.
/// This is the whole point of the reflected preview: a DoubleProperty is read as 8 bytes and a
/// FloatProperty as 4, so an LWC FVector yields its three real components instead
/// of six float halves, with no guessing anywhere.
///
/// Returns "" for properties that need process state (Name / Object / Class) or
/// are not previewable — the caller supplies those, which is what keeps this pure.
inline std::string PreviewScalarValue(const std::string& typeName,
                                      const uint8_t* p, int32_t size,
                                      uint8_t boolMask = 0) {
    if (!p || size <= 0) return "";
    if (typeName == "FloatProperty"  && size == 4) { float  v; memcpy(&v, p, 4); return FormatPreviewNumber(v); }
    if (typeName == "DoubleProperty" && size == 8) { double v; memcpy(&v, p, 8); return FormatPreviewNumber(v); }
    if (typeName == "IntProperty"    && size == 4) { int32_t v; memcpy(&v, p, 4); return std::to_string(v); }
    if (typeName == "UInt32Property" && size == 4) { uint32_t v; memcpy(&v, p, 4); return std::to_string(v); }
    if (typeName == "Int64Property"  && size == 8) { int64_t v; memcpy(&v, p, 8); return std::to_string(v); }
    if (typeName == "UInt64Property" && size == 8) { uint64_t v; memcpy(&v, p, 8); return std::to_string(v); }
    if (typeName == "Int16Property"  && size == 2) { int16_t v; memcpy(&v, p, 2); return std::to_string(v); }
    if (typeName == "UInt16Property" && size == 2) { uint16_t v; memcpy(&v, p, 2); return std::to_string(v); }
    // [A2-STRUCT-PREVIEW-BOOLMASK] A PACKED bool owns one bit of a byte its siblings share
    // (AActor::ReplicatedMovement's bSimulatedPhysicSleep / bRepPhysics): read that bit. Mask 0
    // means UNRESOLVED (the probe missed, e.g. DQ XI S) — fall back to the whole byte rather than
    // read every bool as false. ⛔ Never a bare (p[0] & mask) != 0.
    if (typeName == "BoolProperty")
        return (boolMask != 0 ? (p[0] & boolMask) != 0 : p[0] != 0) ? "true" : "false";
    if (typeName == "ByteProperty") return std::to_string(p[0]);
    // [INT8-PREVIEW] int8 in every engine: the game holds -1 as 0xFF, which a uint8_t read shows as 255.
    if (typeName == "Int8Property") return std::to_string(static_cast<int8_t>(p[0]));
    return "";   // needs process state, or not previewable
}

// [UE4-ASSETPTR-PROPS] UE 4.11-4.17's soft pointers, before 4.18 renamed them Soft*. They hold an FAssetPtr =
// TPersistentObjectPtr<FStringAssetReference>: FWeakObjectPtr at +0, TagAtLastTest at +8, and FStringAssetReference --
// one FString, AssetLongPathname -- at +0x10, 0x20 in all (UE_4.10 PersistentObjectPtr.h / StringAssetReference.h;
// UE415_Flyinh's 4.15 PDB). 4.18's FSoftObjectPtr keeps that envelope and makes the path an FName and an FString
// sub-path, which the Soft* readers measure from ElementSize -- arithmetic that reads this 0x20 element as a 5.3+
// untagged pointer (0x20 less an FName path's 0x18 is 0x08) and latches it. So these are read here, at their own
// fixed offset, and never through that reader. The tag outlived their era (5.3 removed it), so +0x10 holds for all of it.
inline constexpr int ASSETPTR_PATH = 0x10;
inline constexpr int ASSETPTR_SIZE = ASSETPTR_PATH + 0x10;   // the FString closes it: one size, so an array's one stride
inline bool IsAssetPtrProperty(const std::string& typeName) {
    return typeName == "AssetObjectProperty" || typeName == "AssetClassProperty";
}

/// What an FBoolProperty / UBoolProperty's {FieldSize, ByteOffset, ByteMask, FieldMask} say.
/// [A3-BOOL-NATIVE-NOWRITE]
enum class BoolLayout { Unresolved, Packed, Native };

/// Classify a bool property's layout bytes. NATIVE is UE's own `bIsNativeBool` layout: every
/// engine's SetBoolSize (PropertyBool.cpp, 4.11 -> 5.8, and the UE4-era UBoolProperty) does
/// `ByteOffset = 0; if (bIsNativeBool) { ByteMask = true; FieldMask = 255; }`, so the bytes are
/// {FieldSize 1, ByteOffset 0, ByteMask 0x01, FieldMask 0xFF} — a whole-byte bool, the layout of
/// every Blueprint bool and container element, written 0x01 / 0x00. UE's own IsNativeBool() tests
/// FieldMask alone; ByteMask 0x01 is held as well, so an all-0xFF read (a probe landing on fill)
/// is not taken for one. ⚠ Never require ByteMask 0xFF: no engine writes it, so that test refuses
/// every native bool on a real game. PACKED is a bitfield bool that owns
/// exactly one bit. Anything else — including all-zero, which is what a missed probe reads — is
/// UNRESOLVED and must never be treated as either.
inline BoolLayout ClassifyBoolLayout(uint8_t fieldSize, uint8_t byteOffset,
                                     uint8_t byteMask, uint8_t fieldMask) {
    if (fieldSize != 1) return BoolLayout::Unresolved;
    if (fieldMask == 0xFF && byteMask == 0x01 && byteOffset == 0) return BoolLayout::Native;
    if (fieldMask != 0 && (fieldMask & (fieldMask - 1)) == 0) return BoolLayout::Packed;
    return BoolLayout::Unresolved;
}

/// Which of UE's two TOptional layouts an FOptionalProperty uses. [A2-TOPTIONAL-INTRUSIVE]
/// INTRUSIVE: the value property has an intrusive unset state, the optional is exactly sizeof(T),
/// and "unset" is a special value of T itself. TRAILING FLAG: `{ T value; bool bIsSet; }`, the flag
/// at +sizeof(T). UNKNOWN: the size matches neither, so the set state is refused, never guessed.
enum class OptionalLayout { Unknown, Intrusive, TrailingFlag };

/// UE's own CalcSize (UE 5.8 PropertyOptional.h, FOptionalPropertyLayout::CalcSize): intrusive ->
/// ValueProperty->GetSize(); otherwise Align(ValueProperty->GetSize() + 1, GetMinAlignment()).
/// Matched EXACTLY. ⛔ Never a loose "optionalSize > innerSize means a trailing flag": a garbage
/// innerSize would send an intrusive field back to reading its neighbour's first byte. And never a
/// version gate: from 5.5 intrusiveness is per type and per CPF_NonNullable, so only the size says.
inline OptionalLayout ClassifyOptionalLayout(int32_t optionalSize, int32_t innerSize,
                                             int32_t innerAlign) {
    if (optionalSize <= 0 || innerSize <= 0) return OptionalLayout::Unknown;
    if (optionalSize == innerSize) return OptionalLayout::Intrusive;
    if (innerAlign > 0 && (innerAlign & (innerAlign - 1)) == 0) {
        const int64_t want = ((static_cast<int64_t>(innerSize) + innerAlign) / innerAlign) * innerAlign;
        if (optionalSize == want) return OptionalLayout::TrailingFlag;
    }
    return OptionalLayout::Unknown;
}

/// An OptionalProperty's layout, resolved from the live property: the wrapped value property,
/// its type, size and alignment, and the verdict of ClassifyOptionalLayout. Shared by the walker
/// and Find Refs so the two cannot hold different beliefs again. [A2-TOPTIONAL-INTRUSIVE]
struct OptionalLayoutInfo {
    OptionalLayout layout = OptionalLayout::Unknown;
    uintptr_t      innerProp = 0;
    std::string    innerType;
    int32_t        innerSize = 0;
    int32_t        innerAlign = 0;
};
OptionalLayoutInfo ResolveOptionalLayout(uintptr_t optionalProp, int32_t optionalSize,
                                         const std::string& knownInnerType);

/// [A2-TOPTIONAL-VALUESCAN] How an INTRUSIVE optional's unset state is spelled in its value bytes, per wrapped type.
/// None = no known sentinel: Value Scan cannot read that optional's set state and skips it.
enum class OptionalUnsetSentinel : int8_t {
    None,
    FStringMaxNone,   // FString (TArray<TCHAR>): ArrayMax == INDEX_NONE (-1) at +12
    FNameIndexNone,   // FName: ComparisonIndex == ~0u at +0
    FTextNull,        // FText: the TextData pointer null at +0
};

inline uint32_t OptionalLoadLe32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

/// [A2-TOPTIONAL-VALUESCAN] Value Scan's decision for one TOptional<T> leaf, from its RESOLVED layout (never the
/// loose "bigger than T means a trailing flag" rule). TrailingFlag: gate on the byte at sizeof(T). Intrusive: gate on
/// the wrapped type's unset sentinel -- FString / FName / FText. Anything else -- Unknown, or an intrusive T with no
/// known sentinel -- has an unreadable set state, so its bytes are not a value: false = SKIP the field.
/// ⛔ Not "skip every intrusive optional": that would drop 5.5+ string optionals from every scan.
inline bool V1cOptionalGate(OptionalLayout layout, const std::string& innerType, int32_t innerSize,
                            int32_t& flagOffset, OptionalUnsetSentinel& sentinel) {
    flagOffset = -1;
    sentinel = OptionalUnsetSentinel::None;
    if (layout == OptionalLayout::TrailingFlag && innerSize > 0) { flagOffset = innerSize; return true; }
    if (layout == OptionalLayout::Intrusive) {
        // [VND9-04] The narrow strings share FString's template, so FString's sentinel.
        if (innerType == "StrProperty" || innerType == "Utf8StrProperty" || innerType == "AnsiStrProperty") {
            sentinel = OptionalUnsetSentinel::FStringMaxNone;
            return true;
        }
        if (innerType == "NameProperty") { sentinel = OptionalUnsetSentinel::FNameIndexNone; return true; }
        if (innerType == "TextProperty") { sentinel = OptionalUnsetSentinel::FTextNull;      return true; }
    }
    return false;   // Unknown, or intrusive with no sentinel: skip
}

/// [A2-SENTINEL-OVERREAD] How many bytes from the value start IntrusiveOptionalIsUnset actually reads for this
/// sentinel. An intrusive optional is exactly sizeof(T), so a fixed 16-byte read runs PAST an 8-byte
/// TOptional<FName> (12 under case-preserving names) -- and a read that crosses into an unmapped page fails, which
/// the caller cannot tell apart from "unset", so a SET optional is silently dropped. None = 0: nothing to read.
inline int32_t SentinelBytesNeeded(OptionalUnsetSentinel s) {
    switch (s) {
        case OptionalUnsetSentinel::FStringMaxNone: return 16;   // ArrayMax at +12
        case OptionalUnsetSentinel::FNameIndexNone: return 4;    // ComparisonIndex at +0
        case OptionalUnsetSentinel::FTextNull:      return 8;    // the TextData pointer at +0
        default: return 0;
    }
}

/// [A2-TOPTIONAL-VALUESCAN] True when an intrusive optional's value bytes spell "unset" for its sentinel. The
/// buffer must hold at least SentinelBytesNeeded(s) bytes from the value start -- 16 only for FString.
/// [A2-SENTINEL-OVERREAD] Little-endian loads spelled out, so no header is needed and no alignment assumed.
inline bool IntrusiveOptionalIsUnset(OptionalUnsetSentinel s, const uint8_t* value16) {
    switch (s) {
        case OptionalUnsetSentinel::FStringMaxNone: return OptionalLoadLe32(value16 + 12) == 0xFFFFFFFFu;
        case OptionalUnsetSentinel::FNameIndexNone: return OptionalLoadLe32(value16) == 0xFFFFFFFFu;
        case OptionalUnsetSentinel::FTextNull:
            return OptionalLoadLe32(value16) == 0 && OptionalLoadLe32(value16 + 4) == 0;
        default: return false;
    }
}

/// True when the first 8 bytes look like a real vtable pointer: non-null,
/// 8-byte aligned, and inside the x64 user-mode canonical range. A float pair
/// (0x400000003F800000), a double (0x40934A0000000000) and an FLinearColor's
/// first two components all fail it; a module address (0x00007FF6...) passes.
inline bool LooksLikeVtablePointer(const uint8_t* bytes, int32_t size) {
    if (!bytes || size < 8) return false;
    uint64_t v = 0;
    memcpy(&v, bytes, 8);
    if (v < 0x10000ULL) return false;                 // null / small integer
    if (v > 0x00007FFFFFFFFFFFULL) return false;      // above user-mode canonical
    return (v & 7ULL) == 0;                           // vtable pointers are aligned
}

/// Decode `size` bytes as consecutive 4-byte floats, skipping a leading vtable
/// pointer ONLY when one is actually present. Returns "" when nothing
/// meaningful decodes, so the caller falls back to hex.
inline std::string InterpretStructBytes(const uint8_t* bytes, int32_t size) {
    if (!bytes || size < 4) return "";
    const int floatStart = LooksLikeVtablePointer(bytes, size) ? 8 : 0;
    const int floatCount = (size - floatStart) / 4;
    if (floatCount <= 0 || floatCount > 16) return "";

    bool anyMeaningful = false;
    for (int i = 0; i < floatCount; ++i) {
        float v;
        memcpy(&v, bytes + floatStart + i * 4, 4);
        if (v != 0.0f && v == v && v > -1e12f && v < 1e12f) { anyMeaningful = true; break; }
    }
    if (!anyMeaningful) return "";

    std::string hint = "f:[";
    for (int i = 0; i < floatCount; ++i) {
        if (i > 0) hint += ", ";
        float v;
        memcpy(&v, bytes + floatStart + i * 4, 4);
        char buf[48];
        snprintf(buf, sizeof(buf), "%.4f", v);   // no scientific notation
        hint += buf;
    }
    hint += "]";
    return hint;
}

inline std::string NormalizeGuessedTypeToProperty(const std::string& guessedType) {
    if (guessedType == "Float"  || guessedType == "Float?")  return "FloatProperty";
    if (guessedType == "Double" || guessedType == "Double?") return "DoubleProperty";
    if (guessedType == "Int32"  || guessedType == "Int32?")  return "IntProperty";
    if (guessedType == "Int16"  || guessedType == "Int16?")  return "Int16Property";
    if (guessedType == "Byte"   || guessedType == "Byte?")   return "ByteProperty";
    if (guessedType == "Int64"  || guessedType == "Int64?")  return "Int64Property";
    return "";  // Padding / Pointer? / unknown -> drop
}

// === Enum raw-value read ===
//
// Read a UEnum member's raw integer value from `size` bytes at `p`. UE stores every
// enum member value as int64 in UEnum::Names, and the standard UHT-generated sentinel
// for `enum class : uint8` is `MAX = 255`. A byte-width enum (size 1) MUST therefore be
// read UNSIGNED: read through int8_t it sign-extends 255 -> -1 (and any enumerator
// >= 128 similarly), which never matches the table, so the member renders as a raw
// negative integer instead of its name. Wider underlying widths (2/4/8) keep their
// natural signedness, matching the array-enum sibling (Ubel.cpp ReadArrayElements) so
// both enum read paths agree. Pure — pinned in dll_helpers_test.
inline int64_t ReadEnumRawValue(const uint8_t* p, int32_t size) {
    if (!p) return 0;
    switch (size) {
        case 1: { uint8_t  v; std::memcpy(&v, p, 1); return v; }   // UNSIGNED
        case 2: { int16_t  v; std::memcpy(&v, p, 2); return v; }
        case 4: { int32_t  v; std::memcpy(&v, p, 4); return v; }
        case 8: { int64_t  v; std::memcpy(&v, p, 8); return v; }
        default: return 0;
    }
}

// The same value with the name its enum gives it. The width does not say an unsigned underlying type (`enum class :
// uint16`), whose upper half the read above makes negative: a negative that names nothing is looked up once more without
// its sign, and is that number when that names something, or when the caller knows the type is unsigned: a scan reads
// such a field as that number, and the two must agree. `nameOf`: a value's name, "" for none.
template <typename NameOf>
int64_t ReadEnumNamed(const uint8_t* p, int32_t size, NameOf&& nameOf, std::string& name, bool isUnsigned = false) {
    const int64_t raw = ReadEnumRawValue(p, size);
    name = nameOf(raw);
    if (raw >= 0 || !name.empty() || (size != 2 && size != 4)) return raw;
    const int64_t whole = size == 2 ? static_cast<int64_t>(static_cast<uint16_t>(raw)) : static_cast<int64_t>(static_cast<uint32_t>(raw));
    name = nameOf(whole);
    return name.empty() && !isUnsigned ? raw : whole;
}

// === FString / FUtf8String length cap ===
//
// The largest character count ReadFString / ReadFUtf8String will accept. The cap's
// real job is to bound the allocation against a GARBAGE Count read out of freed memory
// (a corrupt ~2^31 Count would otherwise try to allocate ~4 GB and throw). It is NOT a
// display-length limit: the buffer read is `Count * elemWidth` — the ACTUAL string
// length — so raising the cap costs nothing for the common short string and only lets a
// genuinely long one (a 400-char description) resolve.
// 8192 matches the FText path's own gate (TryDecodeFStringAt: num > 8192) so the two
// string decoders agree on "implausibly long". Pure — pinned in dll_helpers_test.
inline constexpr int32_t kMaxFStringChars = 8192;

// True when `count` is a plausible in-object FString/FUtf8String character count:
// strictly positive and within kMaxFStringChars. Rejects the 0/negative empty case and
// a garbage-huge Count in one predicate, so both readers share one rule.
inline bool IsPlausibleStringCount(int32_t count) {
    return count > 0 && count <= kMaxFStringChars;
}

// === FText display-string length consistency (the Text_Empty garbage) ===
//
// An FText initialised with FText::GetEmpty() keeps its real display FString at FTextData+0x28
// as the canonical EMPTY {nullptr, 0, 0}. TryDecodeFStringAt steps over it correctly (!data,
// num < 2), and ReadFTextString's layout-agnostic scan then reaches whatever lies nearby: 16
// bytes at FTextData+0x40 can parse as a header that clears every gate in Ubel.cpp
// `TryDecodeFStringAt` — num in [2, 8192]; max >= num; max <= 4*num+4096; data in the user-space
// range — over a zero-filled heap page.
//
// DecodeFStringBuffer's UTF-8 hypothesis fails on the interior null, so `utf8Ok` is false —
// which is exactly what SKIPS the Rule 3a interior-null tie-break. The UTF-16 hypothesis then
// finds its terminator trivially, EncodeUtf16 hits `if (ch == 0) break;` (Utf8Helpers.h) at
// unit index 1, and returns ONE character. LooksLikeDecodedText counts only '?' markers, sees
// none out of one, and accepts.
//
// So a header claiming thousands of characters delivers 1, and DecodedLengthMatchesFString
// below is what compares those two numbers.
//
// ⚠ NOT in Utf8Helpers. This is that file's own Rule 3a applied at 25% strength. Rule 3a is gated
// on utf8Ok DELIBERATELY, and `Test_Decode_TieBreakIsGatedOnUtf8Success`
// (dll/tests/utf8_helpers_test.cpp) exists to pin that gate. The WEAK form below keeps that
// row's answer (1 char decoded, num=4 -> 1*4+8 = 12 >= 3, accepted) and still rejects such
// garbage by orders of magnitude. ⛔ Do not strengthen it to "the first null unit must be at
// Num-1" without re-deciding that test.
//
// ⛔ Do NOT tighten the Max window instead. FString::Reserve sets ArrayMax with no relation to Num
// and nothing shrinks it afterwards, so a legitimate {num=100, max=400} display string would be
// refused at its REAL slot and the scan would walk past its own answer. Max is not the
// discriminator, and DecodeFStringBuffer alone is not one either.

// Decoded characters in a UTF-8 string: lead bytes only, so one multi-byte glyph counts once.
// Same counting rule as LooksLikeDecodedText, kept separate because that one answers "is this
// text?" and this one answers "how much of it is there?".
inline size_t CountUtf8Chars(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++n;
    return n;
}

// A decode must ACCOUNT FOR the length its own header claimed. An FString is a TArray<TCHAR>
// whose Num INCLUDES the terminator, so its Num-1 payload units are non-null by construction —
// which bounds BOTH of DecodeFStringBuffer's branches from below:
//   * UTF-16: EncodeUtf16 emits one output char per unit, or one per surrogate PAIR, and
//     Sanitize is 1:1 on its always-valid output          => chars >= (Num-1)/2.
//   * UTF-8 : Num-1 bytes that IsWellFormedUtf8 already validated, Sanitize byte-for-byte,
//     longest sequence 4 bytes                            => chars >= (Num-1)/4.
// So chars*4 >= Num-1 holds for EVERY genuine FString — 2x spare on the UTF-16 branch, exact
// equality on an all-supplementary-plane UTF-8 one. The +8 is margin for that equality case and
// for a build whose Num excludes the terminator; it is not a tuned threshold.
//
// The only way to fail is a payload null before ~75% of the claimed length, which is what
// EncodeUtf16's early break produces when the header is a lie. An ASCII string passes 4x over;
// the garbage above (1 char against thousands claimed) fails by orders of magnitude.
inline bool DecodedLengthMatchesFString(const std::string& decoded, int32_t num) {
    if (decoded.empty() || num < 2) return false;
    const size_t claimed = static_cast<size_t>(num) - 1;   // Num includes the null
    return CountUtf8Chars(decoded) * 4 + 8 >= claimed;
}

// Heuristically guess field types for a raw byte gap [gapStart, gapEnd) of the
// object at baseAddr, appending one LiveFieldValue per guessed slot (each with
// .guessed = true). Reads memory (SEH-safe via Macht). The "Guess What" engine;
// promoted from a file-local static so the Native-C scan can reuse it. Emits
// confidence-suffixed labels (Float / Float? / Int32? / Padding / Pointer? / ...);
// callers feeding Snapshot / Value Search pass each .typeName through
// NormalizeGuessedTypeToProperty.
void GuessGapTypes(uintptr_t baseAddr, int32_t gapStart, int32_t gapEnd,
                   std::vector<LiveFieldValue>& outFields);

// --- DataTable Row Browsing ---

// A single row from a DataTable's RowMap
struct DataTableRow {
    int32_t     sparseIndex  = 0;   // TSparseArray element index
    std::string rowName;             // FName key resolved to string
    uintptr_t   rowDataAddr  = 0;   // Dereferenced uint8* (row data buffer)
    std::vector<LiveFieldValue> fields;  // Row fields using RowStruct layout
};

// Result of walking DataTable rows
struct DataTableWalkResult {
    bool        ok           = false;
    std::string error;
    int32_t     rowCount     = 0;   // Total rows in RowMap
    int32_t     rowMapOffset = 0;   // Detected RowMap offset within DataTable
    uintptr_t   rowStructAddr = 0;  // UScriptStruct* for row layout
    std::string rowStructName;       // Name of the row struct type
    int32_t     fnameSize    = 0;   // FName size (8 or 16) for pointer chain
    int32_t     stride       = 0;   // TMap element stride for pointer chain
    std::vector<DataTableRow> rows;
};

// Walk DataTable rows: probe for RowMap, iterate entries, read row field values.
// offset: starting row index (for pagination), limit: max rows to return.
DataTableWalkResult WalkDataTableRows(uintptr_t dataTableAddr, int32_t offset = 0, int32_t limit = 64);

// Interpret raw bytes as a typed value string based on the field type name
// Decode a struct through its REFLECTED layout — the correct answer, and the one
// every caller holding a UScriptStruct* should use. Emits "{Name=Value, ...}".
// Returns "" when nothing is previewable (or, for InterpretStructAt, when the
// layout cannot be resolved) so the caller can fall back to hex.
std::string InterpretStructByLayout(const uint8_t* buf, int32_t size,
                                    const ClassInfo& si, int previewLimit);
std::string InterpretStructAt(const uint8_t* buf, int32_t size,
                              uintptr_t structClassAddr, int previewLimit);

std::string InterpretValue(const std::string& typeName, const void* data, int32_t size);

// --- Array Element Reading ---

// Result of reading array elements
struct ReadArrayResult {
    bool        ok = false;
    std::string error;
    int32_t     totalCount = 0;
    int32_t     readCount  = 0;
    uintptr_t   enumAddr = 0;  // UEnum* address (for CE DropDownList sharing)
    std::vector<LiveFieldValue::EnumTable> memberEnums;   // structs: LiveFieldValue::memberEnums
    std::vector<LiveFieldValue::ArrayElement> elements;
};

// Check if an inner type name is a scalar type whose elements can be read inline
bool IsScalarArrayType(const std::string& innerTypeName);

// Read scalar elements from a TArray.
// instanceAddr: base address of the UObject instance
// fieldOffset:  byte offset of the TArray field within the instance
// innerFFieldAddr: Inner FProperty* (needed for enum resolution)
// innerTypeName: e.g. "FloatProperty", "EnumProperty"
// elemSize: bytes per element
// offset/limit: pagination (element index range)
ReadArrayResult ReadArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    uintptr_t innerFFieldAddr, const std::string& innerTypeName,
    int32_t elemSize, int32_t offset = 0, int32_t limit = 64);

// Check if inner type is a pointer type (ObjectProperty, ClassProperty)
bool IsPointerArrayType(const std::string& innerTypeName);

// Read pointer elements from a TArray of UObject pointers.
// For each element, reads the pointer, then resolves name + class name.
ReadArrayResult ReadPointerArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset = 0, int32_t limit = 64);

// Resolve FWeakObjectPtr { int32 ObjectIndex, int32 SerialNumber }
// Returns the UObject* if valid (serial matches), or 0 if stale/invalid.
uintptr_t ResolveWeakObjectPtr(int32_t objectIndex, int32_t serialNumber);

// [VND583-08] The label for a weak pointer that did NOT resolve. UE calls a pointer explicitly null
// when its SerialNumber is 0 (FWeakObjectPtr::Internal_GetObjectItem), whatever the index says, so only
// a pointer that WAS set (serial != 0, index >= 0) and no longer resolves is "null (stale)" -- a dead
// reference. Every weak reader that labels uses this one rule.
inline const char* UnresolvedWeakLabel(int32_t objIdx, int32_t serial) {
    return (serial != 0 && objIdx >= 0) ? "null (stale)" : "null";
}

// [VND583-06] " [garbage]" when UE's FWeakObjectPtr::Get() would refuse this RESOLVED target -- Garbage
// (UE5; PendingKill on 5.0-5.3's default config) / PendingKill (UE4) or Unreachable, per
// DynOff::IsWeakTargetGarbage -- else "". Such an object
// stays resolvable until the next GC (~61 s by default); the readers keep resolving it, because the object
// is really there, and append this tag to the text they DISPLAY. Never to ptrName, which navigation uses.
const char* WeakTargetGarbageTag(uintptr_t target, int32_t objectIndex);

// [INVOKE-PICK-GARBAGE] Is this object destroyed (DynOff::IsDestroyedObject), for a walk that PICKS one -- not the
// display tag above, which also names a target that a collection in progress has marked Unreachable.
bool IsDestroyedPick(uintptr_t target, int32_t objectIndex);

// [R7-B-04] A delegate binding's display text: DescribeScriptDelegate + WeakTargetGarbageTag. Every reader that renders
// a binding goes through this one function.
std::string DescribeDelegateBinding(uintptr_t target, const std::string& targetName,
                                    int32_t objIdx, int32_t serial, const std::string& funcName,
                                    const char* (*garbageTag)(uintptr_t, int32_t) = &WeakTargetGarbageTag);

// Check if inner type is a weak-pointer type
bool IsWeakPointerArrayType(const std::string& innerTypeName);

// Read weak object pointer elements from a TArray of FWeakObjectPtr.
ReadArrayResult ReadWeakObjectArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset = 0, int32_t limit = 64);

// Get all cached enum entries for a UEnum address (for CE DropDownList).
// Triggers cache population if not yet cached.
std::vector<LiveFieldValue::EnumEntry> GetEnumEntries(uintptr_t enumAddr);

// Check if inner type is a struct type
bool IsStructArrayType(const std::string& innerTypeName);

// Read struct array elements, expanding each element's scalar fields.
// innerStructAddr: UScriptStruct* for the inner element type.
ReadArrayResult ReadStructArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    uintptr_t innerStructAddr, int32_t elemSize,
    int32_t offset = 0, int32_t limit = 64);

// TSoftObjectPtr / TSoftClassPtr arrays — resolves FSoftObjectPath
// asset name and embedded FWeakObjectPtr (when loaded) per element. `assetPtr`
// reads 4.11-4.17's TAssetPtr elements instead (IsAssetPtrProperty).
bool IsSoftObjectArrayType(const std::string& innerTypeName);
ReadArrayResult ReadSoftObjectArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset = 0, int32_t limit = 64, bool assetPtr = false);

// TLazyObjectPtr arrays — resolves FGuid + embedded FWeakObjectPtr.
bool IsLazyObjectArrayType(const std::string& innerTypeName);
ReadArrayResult ReadLazyObjectArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset = 0, int32_t limit = 64);

// TScriptInterface arrays — exposes underlying UObject* + iface ptr.
bool IsInterfaceArrayType(const std::string& innerTypeName);
ReadArrayResult ReadInterfaceArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset = 0, int32_t limit = 64);

// FString-family arrays (TArray<FString> / <FUtf8String> / <FAnsiString>). Each element is an
// inline string header { Data*, int32 Num, int32 Max } -- 16 bytes -- decoded to UTF-8. An element whose
// header cannot be read is "???", never "". [W5-STRARRAY-ELEMENTS]
bool IsStringArrayType(const std::string& innerTypeName);
ReadArrayResult ReadStringArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset, const std::string& innerTypeName,
    int32_t elemSize, int32_t offset = 0, int32_t limit = 64);

// TFieldPath arrays (`TArray<TFieldPath<FProperty>>`). [WALK-FIELDPATH-ARRAY-NOELEMS]
//
// ⭐ THE STRIDE IS THE ENGINE'S `ElementSize`, NOT A CONSTANT, and `Path` is found from it rather
// than at a fixed offset. `FFieldPath` is
//     { FField* ResolvedField; [FFieldClass* InitialFieldClass; int32 SerialNumber;] TWeakObjectPtr
//       ResolvedOwner; TArray<FName> Path; }
// and the two bracketed members are `WITH_EDITORONLY_DATA` (UE 5.4 `FieldPath.h:56-63`), so a game
// build is **32 bytes** and an editor build **48**. `Path` is the LAST member in both shapes, so its
// offset is `elemSize - 16` — which is why this reader takes the size instead of pinning one.
bool IsFieldPathArrayType(const std::string& innerTypeName);
ReadArrayResult ReadFieldPathArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset = 0, int32_t limit = 64);

/// Render ONE FScriptDelegate binding, from the four things any reader can observe.
///
/// ⛔ "(stale)" IS AN AFFIRMATIVE CLAIM — it says a target WAS bound and has since been
/// collected. An UNTOUCHED `FScriptDelegate` must not make it: it is `Object = {0, 0}` with
/// `FunctionName = NAME_None`, and `Ubel::ReadFName` resolves index 0 to the **string `"None"`**
/// — which is not empty, so a `!funcName.empty()` test calls an untouched slot stale.
///
/// ⚠ ONE DEFINITION ON PURPOSE: a site that renders an FScriptDelegate binding calls this rather
/// than writing the four-branch ladder out again, so a repair cannot reach only some of them.
///
/// `hasTarget` is kept separate from `targetName` because a resolved object with an unreadable
/// name is NOT stale — it renders `?::Func`.
///
/// Pure and header-inline so `dll_helpers_test` can pin it without a live object pool.
inline std::string DescribeScriptDelegate(bool hasTarget, const std::string& targetName,
                                          int32_t objIdx, int32_t serial,
                                          const std::string& funcName) {
    // NAME_None reads back as the STRING "None", not as an empty string.
    const bool named = !funcName.empty() && funcName != "None";
    // [R7-B-02] [VND583-08] Serial 0 is UE's null whatever the index: UE4 / 5.0 Reset() writes {INDEX_NONE, 0},
    // and TScriptDelegate() / Unbind() go through it, so {-1, 0} is every never-bound C++ delegate there.
    (void)objIdx;
    if (!named && serial == 0) return "(unbound)";
    if (named && hasTarget)
        return (targetName.empty() ? std::string("?") : targetName) + "::" + funcName;
    if (named) return "(stale)::" + funcName;
    return "(stale)";     // a live-looking weak pointer with no function name
}

/// True when `DescribeScriptDelegate` produced a NAMED binding (`Target::Func` or
/// `(stale)::Func`) rather than `(unbound)` / `(stale)`. The preview builder skips the
/// nameless ones, and this keeps that test on the same definition of "named".
inline bool IsNamedDelegateBinding(const std::string& described) {
    return described.find("::") != std::string::npos;
}

/// Render what a field publishes when the walker could NOT read the memory its value would have
/// come from. `what` names the kind ("interface", "enum", "optional"); `offset` is the field's
/// own offset in the instance.
///
/// ⛔ THE REFUSAL EXISTS BECAUSE THE ALTERNATIVE IS AN AFFIRMATIVE CLAIM. On a faulted
/// `Macht::ReadSafe` the out-param keeps its initialised 0, and 0 is not "unknown" to anything
/// downstream — it is `0000000000000000` in the hex column, `(unset)` on a TOptional, and the
/// NAME of enumerator 0 on an enum. Each of those says something about memory nobody could read.
/// `BoolProperty`'s handler has the right shape: it builds hex and typedValue INSIDE
/// `if (Macht::ReadSafe(...))`.
///
/// ⚠ snprintf("%X"), NOT std::to_string — and this is why the formatting is centralised rather
/// than repeated. `"+0x" + std::to_string(offset)` puts DECIMAL digits behind a hex prefix, so
/// offset 0xFF8 would render as "+0x4088": a refusal written to stop an unbacked claim about an
/// address would then state the wrong address.
///
/// Pure and header-inline so `dll_helpers_test` can pin it without a live object pool.
inline std::string DescribeUnreadableField(const char* what, int32_t offset) {
    char offHex[24];
    snprintf(offHex, sizeof(offHex), "%X", offset);
    return std::string("(") + what + " — unreadable at +0x" + offHex + ", not read)";
}

// TArray<FScriptDelegate> — resolves bound UObject* + FName.
// Stride derives from CasePreservingName: 16 (8B FName) or 20 (12B FName; alignof 4, no pad).
bool IsDelegateArrayType(const std::string& innerTypeName);
// [A4-DELEGATE-ARRAY-PAD] The access-detector pad of ONE element of a TArray<FScriptDelegate>, from the inner's own
// ElementSize: 8 on a checked UE 5.3+ build, else 0 -- and 0, never negative, for a size that matches neither.
int32_t DelegateArrayElemPad(int32_t elemSize);
ReadArrayResult ReadDelegateArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset = 0, int32_t limit = 64);

// TArray<FMulticastScriptDelegate> — preview only (each element is
// a TArray<FScriptDelegate>; no per-binding drill-down at this depth).
bool IsMulticastDelegateArrayType(const std::string& innerTypeName);
ReadArrayResult ReadMulticastDelegateArrayElements(
    uintptr_t instanceAddr, int32_t fieldOffset,
    int32_t elemSize, int32_t offset = 0, int32_t limit = 64);

} // namespace Ubel

// --- Property Search Preview Resolution ---
// (Outside UStructWalker namespace because PropertyMatch is in ObjectArray namespace)

namespace Aura { struct PropertyMatch; }

namespace Ubel {

// Resolve inline value previews for property search results.
// For each PropertyMatch, reads the property value from a representative
// instance of its class and stores the preview string in match.preview.
// instanceMap: classAddr -> instanceAddr (one representative instance per class)
void ResolvePropertyPreviews(
    std::vector<Aura::PropertyMatch>& matches,
    const std::unordered_map<uintptr_t, uintptr_t>& instanceMap);

} // namespace Ubel
