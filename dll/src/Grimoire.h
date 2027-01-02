#pragma once

// ============================================================
// Grimoire — 魔導書 (Book of Spells)
// Constants, magic strings, DynOff namespace
// ============================================================

#include <vector>
#include <atomic>
#include <mutex>     // DynOff::g_familyWriteMutex: every writer of the sizeof(FProperty) family holds it
#include <string>    // DynOff::LooksLikeFieldClassName / PickFFieldClassNameOffset
#include <cwchar>    // _wcsnicmp / _wcsicmp — IsCheatEngineExeName
#include <string_view>  // EngineBuildStringCode: a VERSIONINFO string is parsed without copying it
#include <thread>       // DynOff::SettledOffsetValidations yields while a retire is half done

namespace Grimoire {

// --- Logging ---
constexpr const wchar_t* LOG_FOLDER_NAME  = L"UE5CEDumper";
constexpr const wchar_t* LOG_SUBFOLDER    = L"Logs";
// Retention is AGE-based, not generation-based. A fixed generation shuffle
// (-0 -> -1 -> ... -> -4, oldest deleted) cannot express an age at all: it runs on
// every process start, so four launches of the same game in one afternoon would discard
// everything earlier regardless of date. See the retention block in Sein.cpp.
constexpr int            LOG_RETENTION_DAYS = 21;     // archived runs older than this are deleted
constexpr size_t         LOG_MAX_SIZE_MB  = 8;
constexpr size_t         LOG_MAX_SIZE     = LOG_MAX_SIZE_MB * 1024 * 1024;

// The engine's functions that change an argument they declare constant, and which one it is. The flags of such an
// argument are those of one that is only read (Array_Add's array and its new item look alike), so they are named here.
// From 5.7 the array functions declare it as it is.
struct ConstArgumentWriter {
    std::string_view ownerClass;
    std::string_view function;
    int              argument;
};
constexpr ConstArgumentWriter CONST_ARGUMENT_WRITERS[] = {
    { "KismetArrayLibrary", "Array_Add", 0 },
    { "KismetArrayLibrary", "Array_AddUnique", 0 },
    { "KismetArrayLibrary", "Array_Append", 0 },
    { "KismetArrayLibrary", "Array_Clear", 0 },
    { "KismetArrayLibrary", "Array_Insert", 0 },
    { "KismetArrayLibrary", "Array_Remove", 0 },
    { "KismetArrayLibrary", "Array_RemoveItem", 0 },
    { "KismetArrayLibrary", "Array_Resize", 0 },
    { "KismetArrayLibrary", "Array_Reverse", 0 },
    { "KismetArrayLibrary", "Array_Set", 0 },
    { "KismetArrayLibrary", "Array_Shuffle", 0 },
    { "KismetArrayLibrary", "Array_ShuffleFromStream", 0 },
    { "KismetArrayLibrary", "Array_Swap", 0 },
    { "BlueprintSetLibrary", "Set_Add", 0 },
    { "BlueprintSetLibrary", "Set_AddItems", 0 },
    { "BlueprintSetLibrary", "Set_Clear", 0 },
    { "BlueprintSetLibrary", "Set_Remove", 0 },
    { "BlueprintSetLibrary", "Set_RemoveItems", 0 },
    { "BlueprintMapLibrary", "Map_Add", 0 },
    { "BlueprintMapLibrary", "Map_Clear", 0 },
    { "BlueprintMapLibrary", "Map_Remove", 0 },
    { "FieldNotificationLibrary", "SetPropertyValueAndBroadcast", 1 },
    { "FieldNotificationLibrary", "SetPropertyValueAndBroadcastFields", 1 },
    { "MVVMViewModelBase", "K2_SetPropertyValue", 0 },
    { "KismetRenderingLibrary", "EndDrawCanvasToRenderTarget", 1 },
    { "KismetSystemLibrary", "AddFloatHistorySample", 1 },
};

// Drawing from a random stream moves it on although it is declared constant; this function of the math library takes one
// and leaves it alone.
constexpr std::string_view RANDOM_STREAM_READER_CLASS = "KismetMathLibrary";
constexpr std::string_view RANDOM_STREAM_READER       = "BreakRandomStream";

// --- Hint Cache ---
constexpr const wchar_t* HINT_CACHE_PREFIX = L"UE5CEDumper";  // File: UE5CEDumper.{COMPUTERNAME}.json

// --- Dumper identity ---
// [AOB-SKIP-OWN-DLL] The exported symbol every current build of the dumper carries, UE5Dumper.dll and each proxy
// alike: the mailbox contract (defined in Mimic.cpp), whose magic (Mimic::MAILBOX_CONTRACT_MAGIC) tells a build of
// ours from a module that merely exports the same name. It is how one copy recognises another mapped in the same
// process -- unless a later copy zeroed that magic because it could not serve the copy's mailbox ([DUMPER-SECOND-COPY-
// AUTOSTART], Land::TakeMailbox); such a copy is recognised by the legacy export below.
constexpr const char*    DUMPER_IDENTITY_EXPORT = "g_mailboxContract";
// A build older than the contract -- a stale proxy left in a game folder -- is recognised by the C ABI's init entry
// instead, which every build exports and the CE scripts look for by name. It carries no magic to check; no engine
// module exports that name, so a module that does is not one the walk needs.
constexpr const char*    DUMPER_LEGACY_IDENTITY_EXPORT = "UE5_Init";
// [DUMPER-SECOND-COPY-AUTOSTART] What a later copy calls or reads on an earlier copy in the same process (Land): its
// mailbox, the hand-off a newer build carries (an older one lacks it), and the shutdown every build carries.
constexpr const char*    DUMPER_MAILBOX_EXPORT  = "g_invokeMailbox";
constexpr const char*    DUMPER_YIELD_EXPORT    = "UE5_YieldToLaterCopy";
constexpr const char*    DUMPER_SHUTDOWN_EXPORT = "UE5_Shutdown";
// [SEETHRU-HANDOFF-LEFTOVER] Asked of a copy that handed over: the actors its See-through left hidden.
constexpr const char*    DUMPER_HAND_OVER_HIDDEN_EXPORT = "UE5_HandOverHiddenActors";
// How many actors the later copy takes per call: See-through hides a handful at a time, so one call is the usual case.
constexpr int32_t        LAND_HIDDEN_BATCH = 256;
// How long a later copy asks an earlier copy that is still handing over (to a copy it took over) for that record, and
// how often: a hand-off's shutdown can take many seconds on a busy game, and it may run past the pass's own wait.
constexpr int32_t        LAND_HIDDEN_WAIT_MS = 120000;
constexpr int32_t        LAND_HIDDEN_POLL_MS = 100;
// One take-over pass at a time across every copy in a process, %lu = the pid: the copies share no memory, and two
// passes at once could each hand the other's mailbox over while it is still served.
constexpr const wchar_t* LAND_PASS_MUTEX_FORMAT = L"Local\\UE5CEDumper_Land_%lu";

// --- Named Pipe ---
// [PIPE-PER-PROCESS-2026-11-06] Each game process serves \\.\pipe\UE5DumpBfx_<its pid>; Voll::PipeNameForPid builds
// the name. The unsuffixed name, \\.\pipe\UE5DumpBfx, is not served, so a UI that finds it knows a game runs an old
// DLL and can refuse it with an explanation.
constexpr const wchar_t* PIPE_NAME_PREFIX = L"\\\\.\\pipe\\UE5DumpBfx_";
constexpr unsigned long  PIPE_BUF_SIZE    = 65536;
// [PIPE-PER-PROCESS-2026-11-06] The pipe log's at-capacity line and the holders it carries, which a client that
// cannot connect reads: the UI's Constants.cs and tools/verify/pipe_client.py match these words, and
// PipePerProcessSourceTests pins the three copies equal. The line reads
//   all <n> pipe instances in use, waiting for a free slot -- <pipe> holders=[...] more=<k>
// (k: how many of the n are not in the list, and absent when none)
// and the recovery line names the pipe after "slot freed".
constexpr const char*    PIPE_AT_CAPACITY_TEXT   = "pipe instances in use";
constexpr const char*    PIPE_HOLDERS_TOKEN      = " holders=";
constexpr const char*    PIPE_HOLDERS_MORE_TOKEN = " more=";
constexpr const char*    PIPE_SLOT_FREED_TEXT    = "slot freed";
// [PIPE-PER-PROCESS-2026-11-06] The names of the holds whose owner the DLL records (Voll::HoldLedger),
// as get_holds reports them and an if_free refusal names them. A movement knob, a time lane and a force-field job add
// their own name after the prefix ("movement:walk_speed", "time:global", "force_field:<class>::<field>").
constexpr const char*    HOLD_GOD_MODE           = "god_mode";
constexpr const char*    HOLD_FOREGROUND_LOCK    = "foreground_lock";
constexpr const char*    HOLD_GRAVITY_DIRECTION  = "gravity_direction";
constexpr const char*    HOLD_FLY                = "fly";
constexpr const char*    HOLD_DEBUG_CAMERA       = "debug_camera";
constexpr const char*    HOLD_MOVEMENT_PREFIX    = "movement:";
constexpr const char*    HOLD_TIME_PREFIX        = "time:";
constexpr const char*    HOLD_FORCE_FIELD_PREFIX = "force_field:";
// The code an if_free request answers with when someone else holds what it would change.
constexpr int32_t        HOLD_HELD_BY_OTHER      = -20;
// [D2-3-WRITEMEM] write_mem's refusals, each an ok:false reply with this code: nothing was written.
constexpr int32_t        WRITE_MEM_EXECUTABLE    = -21;   // the range touches code
constexpr int32_t        WRITE_MEM_NOT_WRITABLE  = -22;   // a read-only, guard, no-access or uncommitted page
constexpr int32_t        WRITE_MEM_CHANGED       = -23;   // `expect` no longer matches what is there
constexpr int32_t        WRITE_MEM_OWN_IMAGE     = -25;   // [WRITEMEM-OWN-IMAGE] a background client, inside the DLL's image
// [D2-3-INVOKE] invoke_function's refusal of a background client's call the deny list names (Voll); and the
// name an if_free invoke's conflict carries, beside the holds, when another client's invoke is outstanding.
constexpr int32_t        INVOKE_REFUSED_FOR_BACKGROUND = -24;
// [MCP-WRITE-GRANTS-2026-11-14] invoke_function's refusal of a background client's call under a grant
// (`grant`) that its checks do not allow: another function than the grant names, a parameter that reaches functions or
// properties by name, one it cannot read, or a non-static function on a template.
constexpr int32_t        INVOKE_REFUSED_UNDER_GRANT    = -28;
constexpr const char*    HOLD_INVOKE_QUEUE       = "invoke_queue";

// `watch` ([PIPE-PER-PROCESS-2026-11-06]). The floor keeps a watch from spinning its thread. Each watch is a
// thread in the game, outside the GObjects walk's worker budget, so the count is capped: per connection, so one client
// cannot take every watch, and in all.
constexpr int            PIPE_WATCH_INTERVAL_MIN_MS    = 50;
constexpr int            PIPE_WATCH_MAX_PER_CONNECTION = 32;
constexpr int            PIPE_WATCH_MAX_TOTAL          = 64;

// How long a hint-cache writer waits for another to finish before it gives up on its write (logged, the previous
// cache kept). A write is a few milliseconds; the wait covers an AV scanner holding the file.
constexpr unsigned long  HINTCACHE_LOCK_WAIT_MS        = 2000;
// The cache lock's name: this prefix + the cache file's name, so a test on a temp file never contends with a game.
constexpr const wchar_t* HINTCACHE_LOCK_PREFIX         = L"Local\\UE5CEDumper.HintCache.";
// A scan cache that does not read is moved aside as `<file><infix><UTC stamp>`, and this many are kept. The UI's
// AtomicFileHygiene holds the same two values.
constexpr const wchar_t* HINTCACHE_CORRUPT_INFIX       = L".corrupt-";
constexpr size_t         HINTCACHE_MAX_CORRUPT_COPIES  = 5;

// --- Userspace pointer plausibility ---
// A candidate x64 pointer is "plausible userspace" iff it sits in the canonical
// low-half range [0x10000, 0x00007FFFFFFFFFFF]: above the first 64KB (never a valid
// heap/module address) and below the x64 user/kernel split. Used pervasively across
// the DLL as a pre-deref garbage/kernel-address guard.
// NOTE: 0x10000 also appears STANDALONE elsewhere with unrelated meanings (min module
// size in AOB scan, PropertiesSize / element-size sanity caps) — those are NOT pointer
// checks; only the paired [MIN, MAX] range test is.
constexpr uintptr_t PTR_USERSPACE_MIN = 0x10000;
constexpr uintptr_t PTR_USERSPACE_MAX = 0x00007FFFFFFFFFFF;
inline bool IsUserspacePointer(uintptr_t p) {
    return p >= PTR_USERSPACE_MIN && p <= PTR_USERSPACE_MAX;
}

// One past the last entry of a page over `count` entries: from `begin` (already 0 or more), at most `limit`. Never
// `begin + limit`: both come off the wire, and a sum past INT_MAX is undefined -- it read memory past the array's end.
// A limit of 0 or less, or a begin past the end, is an empty page: `begin` itself. [CPP-TEST-TARGET-GAP-2026-11-23]
constexpr int32_t PageEnd(int32_t begin, int32_t limit, int32_t count) {
    if (limit <= 0 || begin >= count) return begin;
    return limit < count - begin ? begin + limit : count;
}

// --- Plausibility ceilings for values read out of the game ---
//
// Each guards a value just read from ANOTHER process before it is used as a loop bound or
// an address multiplier. They are SANITY ceilings, not statements about what the engine may
// legitimately contain: crossing one means "this is not the structure I think it is", and
// the caller rejects the candidate rather than clamping it.
//
// ⛔ THEY ARE ALL 0x100000 TODAY AND THAT IS A COINCIDENCE OF MAGNITUDE, NOT A SHARED
// MEANING -- which is the whole reason they are separate names. Each site is classified by
// its value's PRODUCING read and CONSUMING arithmetic.
//
// ⭐ ONE NAME FOR +0x08, ANOTHER FOR +0x0C. The int32 at +0x08 reads soundly both as a live
// element COUNT (UE's own `TSparseArray::GetMaxIndex() { return Data.Num(); }`, vendor
// SparseArray.h:460) and as a slot EXTENT including freed entries (this codebase spells the
// live count `MaxIndex - NumFreeIndices`, and ReadTMapHeader reads NumFreeIndices yet never
// subtracts it). Count-vs-index is NOT a distinction this code sustains, so it gets ONE
// name. What IS real is the field
// split -- +0x08 (num/extent) and +0x0C (capacity) are different members, and Max >= Num
// always, so capacity can want the looser ceiling. That is where the line is drawn.
//
// ⚠ 0x100000 also appears STANDALONE elsewhere with unrelated meanings; only the sites
// named below are these ceilings. Same warning as PTR_USERSPACE_MIN's 0x10000 above.

/// UStruct::PropertiesSize -- a BYTE budget for one struct/class instance.
/// Aura.cpp x2 (class-field walks), Genau.cpp x1 (class-candidate probe).
constexpr int32_t SANITY_MAX_STRUCT_BYTES = 0x100000;      // 1 MiB of instance data

/// A container's OCCUPIED extent: the int32 at +0x08 of a TArray header -- TArray::ArrayNum,
/// TSparseArray::MaxIndex, a TMap's slot count. Dimensionless entries, never bytes.
/// Macht.h x2, Aura.cpp x1 (ReadTMapHeader), Genau.cpp x1 (SparseDelegates probe).
constexpr int32_t SANITY_MAX_CONTAINER_NUM = 0x100000;     // 1M entries/slots

/// A container's ALLOCATED capacity: the int32 at +0x0C -- TArray::ArrayMax,
/// TSparseArray::MaxCapacity. Always >= the num above, hence its own ceiling.
/// Aura.cpp x8, Genau.cpp x1.
constexpr int32_t SANITY_MAX_CONTAINER_CAPACITY = 0x100000;

/// A TSparseArray allocator's BITMAP WIDTH in bits -- not entries, not bytes. Grows by
/// doubling from 0x80, so it tracks the slot count rather than equalling it. Genau.cpp x1.
constexpr int32_t SANITY_MAX_SPARSE_BITS = 0x100000;

/// GObjects population -- the number of UObjects in the whole process. Separate magnitude
/// AND separate meaning. A real title's population can reach 0x800000 (8,388,608).
/// ⚠ Aura.cpp `FindByAddress` bounds an InternalIndex rather than a count; an index lives in the same
/// space as the population and must rise with it, so it belongs here -- but do NOT merge this
/// with kMaxElementsCeiling (0x2000000), a separate ceiling.
constexpr int32_t SANITY_MAX_UOBJECTS = 0x800000;

// The engine's debug camera controller (ADebugCameraController : APlayerController). Tested by derivation: a game's
// subclass may be named without the word, and UDebugCameraControllerSettings has it without being one.
constexpr const char* AURA_DEBUGCAM_CLASS = "DebugCameraController";

// --- User-facing "an instance of class X" (Aura::ResolveUserInstance) --- [FINDINSTANCE-SUBSTRING-USERFACING]
// A Debug Camera controller owns objects of the classes users ask for -- its own CheatManager (AddCheats forces one
// in non-Shipping builds), that CheatManager's extensions -- and is itself a PlayerController. A user's invoke on
// "CheatManager" means the player's, so such an object is taken only when no other live one exists.
constexpr const char* AURA_USERPICK_DCC_CLASS = AURA_DEBUGCAM_CLASS;
// How far up an object's outer chain the Debug Camera test looks. Real chains are a handful of hops (extension ->
// CheatManager -> controller -> level -> world -> package); a longer one is a corrupt or cyclic chain, not ownership.
constexpr int AURA_USERPICK_MAX_OUTER_HOPS = 16;
// [LOG-NOISE-CDO-POLL] 2026-12-11 How many (caller, question) answers the instance lookups remember to tell a repeated
// answer from a new one. The questions are a fixed set of class names in code plus what users type; past the bound the
// memory is dropped, which costs one WARN per question again, never a missed one.
constexpr size_t AURA_PICK_ANSWER_MEMO_MAX = 256;

// --- Internal local-PlayerController scan (Aura::ScanForLocalPlayerController) --- [FINDINSTANCE-INTERNAL-SUBSTRING-FALLBACKS]
// The base every candidate derives from, the APlayerController member that names its UPlayer (matched exactly), the
// class a local one derives from, and the walk's cap.
constexpr const char* AURA_LOCALPC_BASE_CLASS         = "PlayerController";
constexpr const char* AURA_LOCALPC_PLAYER_PROPERTY    = "Player";
constexpr const char* AURA_LOCALPC_LOCAL_PLAYER_CLASS = "LocalPlayer";
constexpr int         AURA_LOCALPC_SCAN_MAX           = 100;
// The reflected AActor::Owner (an ObjectProperty). An actor the Debug Camera controller spawns -- its HUD, its
// PlayerCameraManager, its spectator pawn -- has the level as its outer and the controller as this. The same hop bound
// applies to the owner chain.
constexpr const char* AURA_USERPICK_OWNER_PROPERTY = "Owner";

// --- Subsystem collections (Aura::FindSubsystemMapOffset) --- [LW-SUBSYSTEM-COLLECTION]
// FSubsystemCollection keeps an owner's subsystems in a C++ TMap<UClass*, USubsystem*> that no UPROPERTY describes, so
// reflection sees no edge from the owner to them. The map is found by its shape instead: every value a live subsystem
// whose class is its key and whose Outer is the owner.
constexpr const char* SUBSYSTEM_BASE_CLASS = "Subsystem";
// The path step's field name, and the Live Walker row's: a crumb built from the step finds the row by it. The
// parentheses keep it apart from every reflected name, which is an identifier.
constexpr const char* SUBSYSTEM_MAP_FIELD = "(SubsystemCollection)";
// The engine classes that embed a subsystem collection. A Live Walker walk of one of these (or a subclass) scans for
// the map itself; any other class waits for a Locate to find its map, so a walk never scans an arbitrary object.
constexpr const char* SUBSYSTEM_OWNER_BASES[] = { "World", "GameInstance", "LocalPlayer", "Engine" };
// How many live subsystems one Locate indexes by owner. A game holds tens to a few hundred.
constexpr int SUBSYSTEM_INDEX_MAX = 4096;
// A candidate map with more slots than this is not a subsystem collection: a game registers far fewer subsystem classes.
constexpr int32_t SUBSYSTEM_MAP_MAX_SLOTS = 1024;
// The largest owner object the shape scan reads. The engine's owners are a few KB; a PropertiesSize far past that is
// a misread class, and its bytes are not worth a scan.
constexpr int32_t SUBSYSTEM_OWNER_SCAN_MAX_BYTES = 64 * 1024;

// UObject::ObjectFlags (at OFF_UOBJECT_FLAGS) bits a TEMPLATE carries, rather than a world object: the same values from
// UE 4.12 to 5.8 (RE-UE4SS Flags412 / Flags415; UE 5.8 ObjectMacros.h). RF_ArchetypeObject propagates to a class-default
// object's default subobjects (RF_PropagateToSubObjects), and a Blueprint's component templates carry it too, while a
// live component carries neither bit. A component-class lookup can land on such a subobject. [INVOKE-NONSTATIC-ON-CDO]
constexpr uint32_t RF_CLASS_DEFAULT_OBJECT = 0x10;
constexpr uint32_t RF_ARCHETYPE_OBJECT     = 0x20;

// --- Live walk diagnostics ---
// [LOG-NOISE-ALLSCALAR-STRUCT] 2026-12-11 Property types that hold no object, struct or container to drill into. A walk
// whose fields all classify as scalar is a broken FFieldClass::Name only when their type names are NOT these: a struct
// such as CollisionResponseContainer (enum bytes) or RichCurveKey is all-scalar for real, with every name resolved.
constexpr const char* WALK_RECOGNISED_SCALAR_TYPES[] = {
    "BoolProperty", "ByteProperty", "Int8Property", "Int16Property", "IntProperty", "Int64Property",
    "UInt16Property", "UInt32Property", "UInt64Property", "FloatProperty", "DoubleProperty", "EnumProperty",
    "NameProperty", "StrProperty", "TextProperty", "Utf8StrProperty", "AnsiStrProperty", "FieldPathProperty",
    "DelegateProperty", "MulticastDelegateProperty", "MulticastInlineDelegateProperty",
    "MulticastSparseDelegateProperty", "OptionalProperty",
};

// --- UObject offsets ---
// UObjectBase layout: VTable(8) + Flags(4) + Index(4) + Class*(8) + FName(?) + Outer*(8)
// Most offsets are stable, but Outer shifts when CasePreservingName is active (the
// Name->Outer SLOT becomes 0x10; sizeof(FName) is 0xC -- see bCasePreservingName below):
//   Standard (UE4.25-UE5.4, UE5.5+ non-CPN): Outer = 0x20
//   CasePreservingName (UE4.27-CPN):          Outer = 0x28
// NamePrivate at 0x18 reads ComparisonIndex (first 4 bytes), stable regardless of FName size.
constexpr int OFF_UOBJECT_VTABLE       = 0x00;
constexpr int OFF_UOBJECT_FLAGS        = 0x08;
constexpr int OFF_UOBJECT_INDEX        = 0x0C;
constexpr int OFF_UOBJECT_CLASS        = 0x10;
constexpr int OFF_UOBJECT_NAME         = 0x18;

// --- UStruct / FField / FProperty offsets (runtime-detected) ---
// ValidateAndFixOffsets() dynamically detects all offsets below.
// Defaults match the UE 4.25-5.2 layout (FFieldVariant=0x10 bytes).
// UE 5.3+ uses FFieldVariant=0x08 bytes, shifting FField::Next/Name/etc by -8. [VND583-DOC UEP-D1]
// (RE-UE4SS's 5_00/5_01/5_02 templates all put Offset_Internal at 0x4C and 5_03 at 0x44, as
// Field.h does; DynOff::UsesSmallFFieldVariantDefault.)
//
// Version differences (from RE-UE4SS MemberVarLayoutTemplates):
//   UE5.0-5.2:   FFieldVariant=0x10 → Next=0x20, Name=0x28, Offset_Internal=0x4C
//   UE5.3-5.8:   FFieldVariant=0x08 → Next=0x18, Name=0x20, Offset_Internal=0x44
// UStruct offsets (Super, Children, ChildProperties) are 0x40/0x48/0x50 on a stock engine; a build without
// FStructBaseChain (Silent Hill f) has them 0x10 lower, so Genau measures them. [VND13-A2]
//
// UE4 differences:
//   UE4 <4.25:   No FField/FProperty, properties are UProperty (UObject-derived) in Children chain
//   UE4.25-4.27: FField/FProperty exists, layout similar to UE5.0-5.2 (FFieldVariant=0x10)
//   UE4.27-CPN:  sizeof(FName)=0xC (DisplayIndex added; 0x10 is the UObject Name->Outer SLOT, not
//                 the size). So FField::Flags moves +4 (0x30 -> 0x34) and FField stays 0x38;
//                 FProperty's head (ArrayDim .. Offset_Internal) does NOT move, and only
//                 RepNotifyFunc's tail moves +8 (PropertyFamilyFor's +0x34); FFieldClass members
//                 after Name +8; UObject::Outer 0x20 -> 0x28 (the slot). RE-UE4SS
//                 4_27_CasePreserving vs 4_27 templates. [VND583-DOC UEP-D2]

} // namespace Grimoire

namespace DynOff {

// [CPP-HARDENING-2026-11-14] A calibrated offset that one thread may correct while others read it. The
// sizeof(FProperty) family below is corrected lazily, on purpose, by whichever walk first meets the proof (Ubel's
// CorrectSubclassOffsets, WalkInstance's struct and array probes), while the parallel scan workers and the other pipe
// connections are already reading it; as plain ints that would be a data race, undefined behaviour however benign on
// x64.
// Relaxed loads and stores are enough: each reader decides on ONE member at a time, and the readers that need the
// family coherent take FamilyCacheKey's acquire of the epoch first, which ApplyPropertyFamily bumps after its stores.
// The other offsets measured the same way -- the persistent-pointer envelopes latched from an ElementSize, UEnum::Names'
// layout, UFunction's Func and flags -- are RuntimeOffset for the same reason.
// It converts to int implicitly, so a read site uses it as an int; a variadic log argument needs an explicit int.
class RuntimeOffset {
public:
    // explicit: an implicit int -> RuntimeOffset next to the implicit RuntimeOffset -> int would make every
    // `cond ? DynOff::X : 0` ambiguous (C2445).
    constexpr explicit RuntimeOffset(int v) noexcept : v_(v) {}
    RuntimeOffset(const RuntimeOffset&) = delete;
    RuntimeOffset& operator=(const RuntimeOffset&) = delete;
    operator int() const noexcept { return v_.load(std::memory_order_relaxed); }
    RuntimeOffset& operator=(int v) noexcept { v_.store(v, std::memory_order_relaxed); return *this; }
private:
    std::atomic<int> v_;
};

// === UObject — runtime-detected ===
// Most are stable, but Outer shifts when CasePreservingName enlarges FName.
inline int UOBJECT_OUTER      = 0x20;  // OuterPrivate: 0x20 (standard), 0x28 (CPN)

// === UStruct — stock 0x40/0x48/0x50/0x58 from UE4.25 through 5.8 (RE-UE4SS 4_25..5_08) [VND583-DOC UEP-D3];
//     defaults only: Genau measures them (a licensee head moves, [VND13-A2]) ===
inline int USTRUCT_SUPER      = 0x40;
inline int USTRUCT_CHILDREN   = 0x48;  // UField* chain (functions; in UE4 <4.25: all properties here)
inline int USTRUCT_CHILDPROPS = 0x50;  // FField* chain (properties; absent in UE4 <4.25)
inline int USTRUCT_PROPSSIZE  = 0x58;
// UStruct::Script — TArray<uint8> Kismet bytecode. Always sits immediately
// after PropertiesSize(int32) + MinAlignment(int32), so == PROPSSIZE + 0x08 for
// every RE-UE4SS template 4.07-5.8, CPN included, and every shifted custom-game layout (verified vs
// RE-UE4SS MemberVariableLayout templates). Set in Genau from the calibrated
// PROPSSIZE; default mirrors the UE4.25+/UE5 standard (0x58 + 8 = 0x60).
inline int USTRUCT_SCRIPT     = 0x60;

// [UE4-USTRUCT-GIVEUP] The head above is 4.25's. A UProperty engine (UE < 4.25) has no ChildProperties, and its
// SuperStruct sits right behind UField::Next -- unless the build carries FStructBaseChain, a 16-byte private base that
// 4.22-4.24 put between UField and SuperStruct in every non-editor build (ObjectMacros.h picks the struct-array IsChildOf
// outside UE_EDITOR). UE_4.18 Class.h gives 0x30/0x38/0x40/0x48 for Super/Children/PropertiesSize/Script; UE_4.23
// Class.h gives 0x40/0x48/0x50/0x58 (a Development build, whose UObject carries a StatID, has the same head 8 further
// on, as UField::Next is). Where between 4.21 and 4.22 the base arrived is RE-UE4SS's MemberVariableLayout templates'
// answer.
// Genau measures Children and derives the rest from it, so this is only what a run that cannot measure ships. An unknown
// version gets the 4.22-4.24 head: Super and Children where 4.25's default already put them, so it is never further off
// than that default.
// ⚠ The head follows the UField::Next it is GIVEN. DetectUPropertyMode only guesses Next from the FName width (0x30 for
// case-preserving names, 0x28 otherwise), and a STATS build's TStatId (Development, DebugGame) moves it 8 further on --
// a give-up on the guess would ship this head 8 short on such a build. So
// Genau measures Next on the property UObjects' own chains before applying the head ([UE4-USTRUCT-GIVEUP-STATS],
// ProbeUFieldNextUProperty); only when no property chains does a give-up still ship the guess's head.
struct UStructHead {
    int super;
    int children;
    int propsSize;   // MinAlignment follows at +4
    int script;
};
inline constexpr UStructHead UPropertyUStructHeadFor(int ufieldNext, unsigned ueVersion) {
    const bool baseChain = ueVersion == 0 || ueVersion >= 422;
    const int super = ufieldNext + 8 + (baseChain ? 0x10 : 0);
    return UStructHead{ super, super + 8, super + 0x10, super + 0x18 };
}
inline void ApplyUStructHead(const UStructHead& h) {
    USTRUCT_SUPER = h.super;
    USTRUCT_CHILDREN = h.children;
    USTRUCT_PROPSSIZE = h.propsSize;
    USTRUCT_SCRIPT = h.script;
}

// === UFunction::Func — native exec-thunk pointer (Path 2 disassembly) ===
// FNativeFuncPtr at the tail of UFunction. For native functions it points at
// the execXxx thunk in .text (what Denken disassembles); for script functions
// it points at UObject::ProcessInternal. Position trails FunctionFlags + the
// RPC ids + FirstPropertyToInit and is version-dependent, so it is detected
// lazily on first Path-2 use (Aura::DetectUFunctionFuncOffset) by finding the
// offset that holds an in-module code pointer across several sampled native
// UFunctions. 0 = not found → Path 2 native analysis disabled (the Path 1
// bytecode path is unaffected).
inline RuntimeOffset UFUNCTION_FUNC     {0};
// Latched once detection has run (success or failure), to avoid re-sampling.
inline std::atomic<bool> bUFunctionFuncDetected{false};

// === FField — defaults for UE5.0-5.2 (FFieldVariant=0x10) ===   [R7-A-03]
// UE5.3+ shifts these: Next=0x18, Name=0x20
inline int FFIELD_CLASS       = 0x08;  // FFieldClass* — stable
inline int FFIELD_OWNER       = 0x10;  // FFieldVariant Owner, variable size; a licensee layout swaps it with Next
inline int FFIELD_NEXT        = 0x20;  // FField* next in chain
inline int FFIELD_NAME        = 0x28;  // FName

// === FProperty (inherits from FField) — defaults for UE5.0-5.2 AND UE4.25-4.27 ===
// (both have FFieldVariant = 0x10, so FField is 0x38 and FProperty's own fields follow it)
// UE5.3+ shifts these: ElemSize=0x34, Flags=0x38, Offset=0x44
//
// ElementSize is 0x3C, NOT 0x38 — 0x38 is ArrayDim. UE 4.27.2:
// ArrayDim@0x38, ElementSize@0x3C, PropertyFlags@0x40, Offset_Internal@0x4C. 0x38 here
// would be inconsistent with FPROPERTY_FLAGS (0x38 + 4 != 0x40) and, whenever the
// dynamic offset validation fails and these defaults are used, would read ArrayDim as the
// element size.
inline int FPROPERTY_ELEMSIZE = 0x3C;
inline int FPROPERTY_FLAGS    = 0x40;  // uint64 PropertyFlags
inline int FPROPERTY_OFFSET   = 0x4C;  // int32 Offset_Internal

// === FFieldClass — PROBED, not stable ===
// `FName Name` IS the first declared member, but UE 5.8 made ~FFieldClass() virtual
// (Field.h:101 @5.8.0-release; non-virtual at 5.7.4-release:100). FFieldClass has no
// base class, so the vfptr lands at +0x00 and EVERY member shifts +8 — Name is +0x00
// up to UE 5.7 and +0x08 from UE 5.8. A licensee layout can put it elsewhere
// (kFFieldClassNameLicenseeProbes). Name is the one FFieldClass member DynOff has an offset for, so a licensee that
// moves the others around a stock Name (Borderlands 4) is read as stock.
//
// When it is wrong the damage is total but silent: the ChildProperties probe identifies a candidate by
// resolving this name, so it matches nothing at ANY offset (-> "keeping defaults"),
// and the walker types every property as unknown -> Scalar (-> no drill-down).
// Latched by the JOINT (ChildProperties, FFieldClass::Name) probe in
// Genau::ValidateAndFixOffsets — it must be decided inside that loop, because that
// loop is what discovers ChildProperties in the first place. No later phase can set it.
inline int FFIELDCLASS_NAME   = 0x00;  // pre-probe default = the <=5.7 layout

// Candidate order is LOAD-BEARING. 0x00 is tried first, so a game on the <=5.7 layout
// latches exactly what a probe of 0x00 alone would.
inline constexpr int kFFieldClassNameProbes[] = { 0x00, 0x08 };

// True iff `s` is a plausible FFieldClass type name. Every FFieldClass name in the
// engine ends in "Property" (IntProperty, ObjectProperty, ...), so a SUFFIX test is
// strictly stronger than a substring find and is what makes the 0x08 candidate
// safe — at +0x08 on a <=5.7 build sits a uint64 Id (<=5.6) or EClassFlags (5.7 only
// [VND583-DOC UEP-D3]), and a substring test on garbage
// is far likelier to false-positive than a suffix test.
inline bool LooksLikeFieldClassName(const std::string& s) {
    return s.size() > 8 && s.size() <= 64 &&
           s.compare(s.size() - 8, 8, "Property") == 0;
}

// Pure decision core, reader-templated so it is unit-testable without a live process.
// `resolve(off)` returns the string the FName at fieldClass+off decodes to.
// Returns the winning offset, or -1 if neither candidate looks like a type name.
template <class Resolve>
inline int PickFFieldClassNameOffset(Resolve&& resolve) {
    for (int off : kFFieldClassNameProbes) {
        const std::string n = resolve(off);
        // 0x00 keeps the substring test; 0x08 requires the stricter suffix.
        if (off == 0x00) { if (n.find("Property") != std::string::npos) return off; }
        else             { if (LooksLikeFieldClassName(n))              return off; }
    }
    return -1;
}

// [VND10-A1] Licensee FFieldClass layouts: Phantom Blade Zero keeps ConstructFn at +0x00, ClassFlags at +0x08 and Name at
// +0x30. A separate list with its own picker, not a third stock candidate: Genau consults it only after every stock
// reading and the UProperty retry found no ChildProperties, so a stock engine those readings measure never reads these
// offsets. Suffix test only, the stronger one.
inline constexpr int kFFieldClassNameLicenseeProbes[] = { 0x30 };

template <class Resolve>
inline int PickFFieldClassNameOffsetLicensee(Resolve&& resolve) {
    for (int off : kFFieldClassNameLicenseeProbes)
        if (LooksLikeFieldClassName(resolve(off))) return off;
    return -1;
}


// Every writer of the family holds this, so two corrections cannot interleave into a split family. Genau's writers
// take it while they hold the init mutex, so it must never be held while taking that one.
inline std::mutex g_familyWriteMutex;

// Proof that the caller holds g_familyWriteMutex: the writers that assume the lock is held take one of these as a
// parameter, so a call that does not hold the lock does not compile.
class FamilyWriteLock {
public:
    FamilyWriteLock() : lk_(g_familyWriteMutex) {}
private:
    std::lock_guard<std::mutex> lk_;
};

// === FStructProperty (subclass of FProperty) ===
// UScriptStruct* — first field after FProperty base layout.
// Derived from FPROPERTY_OFFSET + 0x2C, rounded up to 8 (UE 4.25-5.2: 0x78, UE 5.3+: 0x70; +0x34 under CPN --
// PropertyFamilyFor).
inline RuntimeOffset FSTRUCTPROP_STRUCT{0x78};

// === FArrayProperty (subclass of FProperty) ===
// FProperty* Inner — element type descriptor. The value here is only the STARTING guess.
// Inner is the first subclass field on UE4.25-5.2, which declare `FProperty* Inner` before
// `EArrayPropertyFlags ArrayFlags`; UE5.3 swapped the two AND narrowed the flags to uint8,
// so on UE5.3+ ArrayFlags occupies the family base (1 byte + 7 padding) and Inner sits at
// base + 8. Verified against vendor/UnrealEngine UnrealType.h at 5.2.1 vs 5.3.0, unchanged
// through 5.8.2. Ubel's ProbeInnerProperty recovers the +8 at walk time and writes it back
// here (SetArrayInner) — this is the one family member that may legitimately leave the shared base.
inline RuntimeOffset FARRAYPROP_INNER{0x78};

// === FBoolProperty layout (subclass of FProperty) ===
//   uint8 FieldSize, ByteOffset, ByteMask, FieldMask
// These 4 bytes are consecutive, located after the standard FProperty fields.
// Same offset as FSTRUCTPROP_STRUCT for most builds.
inline RuntimeOffset FBOOLPROP_FIELDSIZE{0x78};

// === UE4 UBoolProperty layout (subclass of UProperty) ===
// Same 4 bytes: FieldSize, ByteOffset, ByteMask, FieldMask
// Offset from UBoolProperty base differs from FBoolProperty because
// UProperty (UObject-derived) has a larger base than FProperty (FField-derived).
// Typical UE4.22: 0x70, may vary ±0x08 by version.
inline int UBOOLPROP_FIELDSIZE = 0x70;

// === TPersistentObjectPtr envelope — where the payload sits inside a soft/lazy ptr ===
//
//   TSoftObjectPtr = TPersistentObjectPtr<FSoftObjectPath>
//   TLazyObjectPtr = TPersistentObjectPtr<FUniqueObjectGuid>   (FUniqueObjectGuid = { FGuid })
//
// UE ≤ 5.2 — and every UE4 (verified at 4.18, 4.27-plus, 5.2.1-release:243):
//     +0x00  FWeakObjectPtr WeakPtr      (2×int32, so 8 bytes at alignof 4)
//     +0x08  mutable int32 TagAtLastTest
//     +0x0C  payload, at the payload's OWN alignment
// UE ≥ 5.3 deleted TagAtLastTest (absent at 5.3.2-release:228, and at 5.4/5.6/5.8),
// so the payload moves up — by 8 for an 8-aligned payload, by only 4 for a 4-aligned one:
//
//   payload             align   ≤5.2    ≥5.3     sizeof ≤5.2 / ≥5.3
//   FSoftObjectPath       8     0x10    0x08     0x30 (5.1-5.2) or 0x28 (≤5.0) / 0x28
//   FUniqueObjectGuid     4     0x0C    0x08     0x1C              / 0x18
//
// ⚠ 0x10 is right for soft ONLY up to 5.2, and is right for lazy in NO era: a hardcoded
// 0x10 reads the soft path one field late on every UE 5.3+ title, and the lazy GUID 4
// bytes into it on every title.
//
// MEASURED, not version-gated: the property's own ElementSize already reaches us, and a
// misdetected version is precisely the case where a hardcoded offset does the most harm.
// -1 = not yet measured; Ubel falls back to a version-derived value until a real
// property is seen. See PersistentObjectPtrEnvelope() in Ubel.cpp.
inline RuntimeOffset SOFTPTR_PATH  {-1};   // FSoftObjectPath offset inside TSoftObjectPtr
inline RuntimeOffset LAZYPTR_GUID  {-1};   // FGuid           offset inside TLazyObjectPtr

// The pure-arithmetic half of that decision, in the header so the test target can
// pin it — the tests link headers, not Ubel.cpp, so a rule left in the .cpp is a
// rule nothing measures. Ubel owns the latching and the log line; this owns the
// numbers. `latched` < 0 means "nothing measured yet".
//
// ⚠ elemSize is deliberately NOT matched against a table of whole sizes: 0x28 is
// both a UE ≤ 5.0 tagged soft pointer (0x10 envelope + 0x18 FName/FString path)
// and a UE ≥ 5.3 untagged one (0x08 + 0x20 FTopLevelAssetPath path). Subtracting
// the payload size — which the caller knows from the FTopLevelAssetPath form —
// is what makes the answer unique.
// sizeof(FSoftObjectPath) — the payload half of the envelope calculation above.
//
//   UE <= 5.0 : { FName AssetPathName;  FString SubPathString; }
//   UE >= 5.1 : { FTopLevelAssetPath { FName PackageName; FName AssetName; };
//                 FString/FUtf8String SubPathString; }
//
// ⚠ The FName block PADS UP to 8 before the trailing FString, which is 8-aligned. Under
// CasePreservingName that makes the two arms disagree about which constant is right:
//   two 0xC FNames = 0x18, already 8-aligned  -> 0x18 + 0x10 = 0x28
//   one 0xC FName  = 0xC,  NOT 8-aligned      -> 0x10 + 0x10 = 0x20
// So neither a bare 0x10 (gives 0x30 for the >=5.1 arm) nor a bare 0xC (gives 0x1C for the
// <=5.0 arm) is correct for both. Only the AlignUp is.
//
// Getting the >=5.1 arm wrong is not just a bad number. With payload 0x30 against a real
// CPN 5.1 tagged ElementSize of 0x38, PersistentPtrEnvelopeFor would see 0x38-0x30 = 0x08 --
// which it ACCEPTS as a legal measurement and the caller LATCHES, so a bogus value would then
// outrank the version fallback. That is precisely the failure that function exists to stop.
constexpr int FSoftObjectPathSizeFor(int fnameSize, bool isTopLevelAssetPath) {
    const int names = isTopLevelAssetPath ? (2 * fnameSize) : fnameSize;
    return ((names + 7) & ~7) + 0x10;   // + FString/FUtf8String { Data, Num, Max }
}

constexpr int PersistentPtrEnvelopeFor(int elemSize, int payloadSize,
                                       int taggedEnvelope, int latched,
                                       unsigned ueVersion) {
    if (elemSize > payloadSize) {
        const int candidate = elemSize - payloadSize;
        // Only the two shapes the engine can produce. Any other difference means
        // payloadSize is wrong for this build, and a bogus "measurement" is worse
        // than the default.
        if (candidate == taggedEnvelope || candidate == 0x08) return candidate;
    }
    if (latched >= 0) return latched;
    return (ueVersion >= 503) ? 0x08 : taggedEnvelope;
}

// === UObject::ProcessEvent vtable slot, per engine version ===
//
// Only ever a FALLBACK: Frieren's pattern scan over [0x100,0x300) stays primary, and a
// hook installed off this table is still cross-checked by the post-install fire count.
//
// ⛔ One slot per VERSION, never one for all of UE5: a single 0x220 is off by 0x38 (5.0) to
// 0x58 (5.5). A threshold such as `>= 550` is unreachable — versions are encoded
// major*100+minor and capped at 509 (UeVersionCode's UE_MAX_UE5_MINOR, and
// UeVersionOverrideAccepted's UE_VERSION_OVERRIDE_MAX for the pipe's override).
//
// Derived from `vendor/RE-UE4SS/assets/VTableLayoutTemplates/` — UVTD's per-version
// PDB dumps, one .ini per engine version. Slot = count of entries from `[UObjectBase]`
// to `ProcessEvent`, counting the per-section `__vecDelDtor` once (it is the shared
// destructor slot, relisted under each class). That dedup rule is exact here: only
// `[UObjectBase]`, `[UObjectBaseUtility]` and `[UObject]` precede ProcessEvent — one
// single-inheritance vtable — and `__vecDelDtor` is the ONLY name repeated among them.
//
// ⚠ The table is NOT monotonic — 4.20 0x208 then 4.21 0x200, and 5.5 0x278 then 5.6
// 0x260 — so it must stay an exact lookup. A `>=` ladder would silently give some
// versions the wrong slot. (5.6 drops 3 non-editor virtuals and adds 2;
// 5.8 deletes PostInterpChange and IsDestructionThreadSafe, both declared before
// ProcessEvent, hence 0x260 - 0x10.)
//
// ⚠ These are NON-EDITOR dumps, and that is a property of the dump, NOT of where the
// editor virtuals sit. UE 5.8's Object.h declares 33 WITH_EDITOR virtuals BEFORE
// ProcessEvent (Object.h:250..1490); the templates simply contain none of them
// (`PostEditChangeProperty`, `PreEditChange`, `CanEditChange`, … all absent, while
// every non-editor virtual is present). An editor build shifts ProcessEvent far later
// and this table does not describe it. Games are non-editor builds, so this is right
// for our target — but do not "extend" it to an editor process.
//
// Returns 0 for a version we have no measurement for (4.07-4.10 sit below the 4.11
// floor). The caller decides what to do with that.
//
// ⭐ MACHINE-CHECKED — `tools/check_processevent_slots.py`, in `check_all`, re-derives every
// row from `vendor/RE-UE4SS/assets/VTableLayoutTemplates/`:
//
//     slot = index_of("ProcessEvent") * 8
//     over [UObjectBase] + [UObjectBaseUtility] + [UObject] concatenated,
//     with the repeated `__vecDelDtor` dropped after the first
//
// ⚠ That dedupe is load-bearing: the templates restate the destructor at the head of every
// class section, but a single-inheritance vtable has ONE destructor slot for the whole chain.
// Skip it and every row is wrong by a constant 0x10.
//
// A PDB gives one game's build; the templates give the version.
constexpr int ProcessEventVTableSlotFor(unsigned ueVersion) {
    switch (ueVersion) {
        case 411: case 412: case 413:            return 0x1A8;
        case 414:                                return 0x1C8;
        case 415:                                return 0x1D0;
        case 416:                                return 0x1F0;
        case 417: case 418: case 419:            return 0x1F8;
        case 420:                                return 0x208;
        case 421: case 422:                      return 0x200;
        case 423: case 424: case 425:            return 0x210;
        case 426:                                return 0x218;
        case 427:                                return 0x220;  // CasePreserving is 0x220 too
        case 500:                                return 0x258;
        case 501:                                return 0x260;
        case 502: case 503: case 504:            return 0x268;
        case 505:                                return 0x278;
        case 506: case 507:                      return 0x260;
        case 508: case 509:                      return 0x250;
        default:                                 return 0;
    }
}

// === Raise-only version markers (the structural half) ===
//
// UE5_Init runs a raise-only ladder every init: 503 (tagged FFieldVariant) -> 504
// (CMC::SetGravityDirection UFUNCTION; the property alone only floors at 503 -- [R7-X4]) -> 505 (UEnum::EnumPackage
// ahead of EnumDisplayNameFn) -> 506 (UStruct::StructStateFlags behind an int16 MinAlignment; both
// [VER-MARKERS-PAST-504]) -> 507 (reordered FUObjectItem) -> 508 (virtual ~FFieldClass).
// It exists because heavily-stripped titles lose every version string and fall back to
// 4.27 while the structural probes have already proved otherwise. The PURE predicates,
// the per-object samplers and the probes over the object array live in this header so the
// tests can pin them, and so does the ladder's order (DynOff::ApplyVersionLadder); the live
// reads that feed them stay in Frieren.cpp.
//
// ⚠ Every rung is RAISE-ONLY, and whether it is also guarded on `ver >= 500` is decided
// PER RUNG in DynOff::ApplyVersionLadder: a rung whose probe could misfire on a UE4 title must
// carry the guard, while one keyed on a layout no UE4 build has may go without — lifting a
// 4.27-fallback title is the 503 rung's whole job. The guard is not cosmetic: a false
// positive on a UE4 title would cross the >=500 / >=501 gates in Aura and Ubel,
// turning a harmless badge fix into a breaking layout change.

// UE 5.7 moved FUObjectItem's Object* to +0x08. The SIZE varies with build configuration
// (24 Shipping, 32 Development with STATS, 40 Test with ENABLE_STATNAMEDEVENTS_UOBJECT --
// see Lineal::kItemStrideCandidates), so the offset is the version signal and the size is
// only a sanity bound. Avowed's custom 20-byte packed layout keeps Object at +0x00, so the
// offset test already excludes it on its own.
constexpr bool IsReorderedFUObjectItem57(int objOffset, int itemSize) {
    return objOffset == 0x08 && (itemSize == 24 || itemSize == 32 || itemSize == 40);
}

// UE 5.8 made ~FFieldClass() virtual -- unconditionally, outside any #if -- and
// FFieldClass has no base class with `FName Name` first, so the vfptr takes +0x00 and
// Name moves to +0x08. FFIELDCLASS_NAME defaults to 0x00 and is latched only on a
// successful probe, so 0x08 is never a leftover default.
constexpr bool IsVirtualDtorFFieldClass58(int ffieldClassNameOffset) {
    return ffieldClassNameOffset == 0x08;
}

// === UFunction::FunctionFlags offset, per engine version ===
//
// ⛔ No version maps to 0xC0. At UE 5.8, offset 0xC0 is `FirstPropertyToInit`, an
// `FProperty*` (MemberVariableLayout_5_08_Template.ini), which is non-zero for most
// functions. The readers (Ubel::ReadFuncFlagsAndParams, Aura::ReadFunctionFlags) accept on
// `!= 0`, so a `>= 505 -> 0xC0` band would latch a pointer's low dword AS FunctionFlags —
// and then read NumParms / ParmsSize / ReturnValueOffset from 0xC4 / 0xC6 / 0xC8, i.e. the
// rest of that pointer.
//
// From all 31 UVTD templates (vendor/RE-UE4SS/assets/MemberVarLayoutTemplates/,
// `[UFunction] FunctionFlags`). It is FLAT for nine consecutive versions:
//   4.07        0x90
//   4.08-4.21   0x88     <- 4.21 included: it is 0x88, not 0x98
//   4.22-4.24   0x98
//   4.25-5.08   0xB0     <- every version from 4.25 to 5.8 inclusive
//
// WITH_CASE_PRESERVING_NAME adds a uniform +8: UFunction derives from UStruct -> UField ->
// UObject, and a case-preserving FName widens UObject's Name slot by 8, shifting everything
// after it: MemberVariableLayout_4_27_CasePreserving_Template.ini has
// FunctionFlags = 0xB8 against 4_27's 0xB0.
constexpr int FunctionFlagsOffsetFor(unsigned ueVersion, bool casePreservingName) {
    int base;
    if      (ueVersion >= 425) base = 0xB0;
    else if (ueVersion >= 422) base = 0x98;
    else if (ueVersion >= 408) base = 0x88;
    else                       base = 0x90;   // 4.07, below our 4.11 floor
    return base + (casePreservingName ? 8 : 0);
}

// Fallback sweep, most-likely first. Exactly the six values the templates can produce at or
// above our 4.11 floor — each base and its +8 case-preserving twin:
//   0xB0/0xB8 (4.25+), 0x98/0xA0 (4.22-4.24), 0x88/0x90 (4.11-4.21).
// ⚠ 0xC0 is NOT here (it is FirstPropertyToInit, see above) and neither is 0xA8, which
// matches no version of anything.
inline constexpr int FUNCTIONFLAGS_SWEEP[] = { 0xB0, 0xB8, 0x98, 0xA0, 0x88, 0x90 };

// === [VND583-01] FunctionFlags is MEASURED, the version table above is only a fallback ===
//
// A reader that accepts the first non-zero dword at the table's offset latches whatever sits
// there, and on a layout whose UObject is shifted the
// table lands inside UStruct::ScriptObjectReferences: DQ XI S (4.18, PropertiesSize
// 0x50, a +0x10 shift) has FunctionFlags at 0x98 where the table says 0x88 -- the low dword of
// ScriptObjectReferences.Data, non-zero for almost every Blueprint UFunction -- and FF7R's
// 4.18 fork has it at 0x90 (RE-UE4SS FF7R MemberVariableLayout.ini, and every
// `test [reg+0x90]` of FUNC_Native / FUNC_HasOutParms in ff7remake_.exe).
//
// FunctionFlags - PropertiesSize is CONSTANT per property mode in all 31 UEPseudo tables and
// the RE-UE4SS MemberVarLayout templates: 0x48 in UProperty mode (4.08-4.24) and 0x58 in
// FProperty mode (4.25-5.08, case-preserving included, because the CPN +8 already sits inside
// the measured PropertiesSize). From the templates:
//   4.18/4.21 0x40->0x88   4.22/4.24 0x50->0x98   4.25/4.27/5.01/5.08 0x58->0xB0   4.27 CPN 0x60->0xB8
// so on every STOCK layout the relation reproduces the table, and it can only change the
// answer where the layout is not stock -- which is exactly where the table is wrong.
constexpr int FunctionFlagsFromPropsSize(int propsSizeOff, bool fproperty) {
    return propsSizeOff + (fproperty ? 0x58 : 0x48);
}

// [VND10-A1] How far past ChildProperties + 8 a licensee's UStruct insert is looked for, and the highest PropertiesSize
// the FunctionFlags relation is trusted for when that search found it (Phantom Blade Zero: 0x50 inserted, PropertiesSize
// 0xA8, FunctionFlags 0x100).
inline constexpr int kPropsSizeLicenseeSpan    = 0xB0;
inline constexpr int kPropsSizeLicenseeCeiling = 0x100;

// True when PickPropertiesSizeOffset found PropertiesSize past ChildProperties + 8, i.e. on a licensee layout. A stock
// engine never sets it, so whatever it gates is unreachable there.
inline bool bPropsSizeLicensee = false;

// The primary a reader starts from before -- or without -- the vote in Ubel: the measured
// relation when the offsets probe VALIDATED and the value is plausible, else the version table.
// `measured` is DynOff::bOffsetsValidated; `licensee` is bPropsSizeLicensee, which alone lets a
// PropertiesSize above the stock window through.
constexpr int FunctionFlagsPrimaryFor(unsigned ueVersion, bool casePreservingName, int propsSizeOff,
                                      bool measured, bool fproperty, bool licensee = false) {
    const int ceiling = licensee ? kPropsSizeLicenseeCeiling : 0x80;
    if (measured && propsSizeOff >= 0x30 && propsSizeOff <= ceiling)
        return FunctionFlagsFromPropsSize(propsSizeOff, fproperty);
    return FunctionFlagsOffsetFor(ueVersion, casePreservingName);
}

// [VND10-A1] UStruct::PropertiesSize, found on Guid in FProperty mode. A Guid reads PropertiesSize 16 (sizeof FGuid),
// MinAlignment 4 (compared as int16: 5.6+ keeps StructStateFlags right after it), and PropertyLink 0x18 later, which for
// a struct with no super heads the same chain as ChildProperties. ChildProperties + 8 is tried first and, when it fits,
// answers, so a stock engine keeps its stock offset; only when it does not fit is the span behind it searched. When
// nothing fits the answer is ChildProperties + 8 all the same. `read(addr, dst, n)` returns false on a fault.
template <class ReadMem>
inline int PickPropertiesSizeOffset(uintptr_t guid, uintptr_t childPropsHead, int childPropsOff, ReadMem&& read) {
    auto fits = [&](int off) {
        int32_t size = 0;
        int16_t align = 0;
        uintptr_t link = 0;
        return read(guid + off, &size, sizeof size) && size == 16
            && read(guid + off + 4, &align, sizeof align) && align == 4
            && read(guid + off + 0x18, &link, sizeof link) && link == childPropsHead;
    };
    const int stock = childPropsOff + 8;
    if (fits(stock)) return stock;
    for (int off = stock + 8; off <= stock + kPropsSizeLicenseeSpan; off += 8)
        if (fits(off)) return off;
    return stock;
}

// The vote's per-sample rule (Ubel::EnsureFunctionFlagsOffset). At the right offset, NumParms
// equals the function's own CPF_Parm count and ParmsSize covers the end of its last parameter,
// rounded up by at most 16. A function with no parameters cannot tell offsets apart, and a
// ParmsSize this large is a pointer's low bytes, not a parameter block.
constexpr bool FunctionTailMatches(int numParms, int parmsSize, int paramCount, int paramsEnd) {
    return paramCount > 0 && numParms == paramCount && parmsSize >= paramsEnd
        && parmsSize <= paramsEnd + 16;
}

// Latched once by Ubel::EnsureFunctionFlagsOffset (a vote over sampled UFunctions, run after
// the offsets probe). UFUNCTION_FLAGS 0 = undecided -> the readers keep the primary + sweep.
// UFUNCTION_TAIL_EXTRA is any gap between FunctionFlags and NumParms beyond the version's own
// FunctionTailShiftFor -- upstream puts Split Fiction's tail +4 later (RE-UE4SS config).
inline RuntimeOffset UFUNCTION_FLAGS      {0};
inline RuntimeOffset UFUNCTION_TAIL_EXTRA {0};
// The extras a game's tail can carry: none, or Split Fiction's +4. The vote weighs exactly these, and a version is
// judged against them (CheckTailForVersion), so the two cannot disagree about what a tail may look like.
inline constexpr int UFUNCTION_TAIL_EXTRAS[] = { 0, 4 };
inline std::atomic<bool> bUFunctionFlagsDetected{false};
// [UE-OVERRIDE-411] Where the sampled UFunctions themselves keep NumParms / ParmsSize, as the base those two
// sit +4 / +6 behind -- measured against every candidate, whatever the version says. -1 = not measured.
inline std::atomic<int> UFUNCTION_TAIL_MEASURED{-1};

// [VND583-03] alignof(FName), per engine version. On stock UE 4.x up to 4.21, in a NON
// case-preserving build (every packaged game), FName sits in a union with
// `uint64 CompositeComparisonValue` (NameTypes.h, removed in 4.22), so alignof(FName) == 8 and
// the engine lays out a TMap<FName, int32> pair as 16 bytes, not 12. Source: the union is in
// NameTypes.h on origin/4.11 through origin/4.21 and absent on 4.10 and 4.22 (vendor/UnrealEngine);
// the RE-UE4SS PDB templates agree (4.11-4.17 put UProperty::RepNotifyFunc at 0x48 after a uint16
// RepIndex at 0x40; 4.10 at 0x44). A case-preserving build has no such union (4), and 4.22+
// dropped it (4). Below our 4.11 floor, or with an unknown version, the answer stays 4 -- the value
// Scharf::RequiredAlignment gives. Ubel::ResolveElementAlignment applies this for
// NameProperty and for a delegate, which holds a name -- AFTER a measurement (below), which wins when it exists; Scharf stays
// version-agnostic.
constexpr int FNameAlignFor(unsigned ueVersion, bool casePreservingName) {
    return (!casePreservingName && ueVersion >= 411 && ueVersion < 422) ? 8 : 4;
}

// [VND583-03] The measurement: UScriptStruct::MinAlignment of a stock struct whose ONLY member is
// one FName. Accepted when that struct's PropertiesSize equals FName's own size (8, or 12 when
// case-preserving) and the alignment is 4 or 8; 0 = no measurement, the version rule answers.
// FNAME_ALIGN_MEASURED holds the answer; bFNameAlignProbed latches the one-shot search either way.
constexpr int PickFNameAlign(int minAlign, int propsSize, int fnameSize) {
    return (propsSize == fnameSize && (minAlign == 4 || minAlign == 8)) ? minAlign : 0;
}
inline std::atomic<int>  FNAME_ALIGN_MEASURED{0};
inline std::atomic<bool> bFNameAlignProbed{false};

// [VND583-07] Where FName::Number sits. It is +4 on every non-case-preserving build and on
// case-preserving UE 5.1+ ({ComparisonIndex, Number, DisplayIndex}). It is +8 on case-preserving UE4 and
// 5.0 ({ComparisonIndex, DisplayIndex, Number}) -- NameTypes.h at origin/4.27 and 5.0.3-release vs
// 5.1.0-release and 5.4.0-release. MEASURED, not version-gated: on a case-preserving
// build DetectCasePreservingName votes on which of UObject::NamePrivate +4 / +8 repeats the
// ComparisonIndex -- that one is the DisplayIndex, equal to it for every name whose case was never
// re-spelled.
inline int FNAME_NUMBER = 4;
constexpr int PickFNameNumberOffset(bool casePreserving, int displayAt4, int displayAt8) {
    if (!casePreserving) return 4;
    return displayAt4 > displayAt8 ? 8 : 4;
}

// [VND583-07] sizeof(FName), MEASURED: the modal ElementSize of the NameProperty fields a walk
// meets (Ubel::ProbeFNameSize) -- UE sets ElementSize from sizeof(FName) itself. Only a size this build's
// family can have is taken: 4 or 8 on a standard build, 8 or 12 on a case-preserving one (the smaller of
// each pair is UE_FNAME_OUTLINE_NUMBER, which moves Number out of FName), and only when at least
// kFNameSizeMinAgree samples agree on three quarters of them. 0 = no measurement, and SizeofFName() then
// answers from bCasePreservingName.
constexpr int kFNameSizeMinAgree = 5;
constexpr bool IsFNameSizeFor(int size, bool casePreserving) {
    return casePreserving ? (size == 8 || size == 12) : (size == 4 || size == 8);
}
constexpr int PickFNameSize(bool casePreserving, int modalSize, int modalCount, int sampled) {
    return (IsFNameSizeFor(modalSize, casePreserving) && modalCount >= kFNameSizeMinAgree
            && modalCount * 4 >= sampled * 3) ? modalSize : 0;
}
inline std::atomic<int>  FNAME_SIZE_MEASURED{0};
inline std::atomic<bool> bFNameSizeProbed{false};

// [VND583-14] FSoftObjectPath's shape: UE 4.x / 5.0 hold `FName AssetPathName`; 5.1+ hold
// `FTopLevelAssetPath AssetPath` (two FNames). A `ueVersion >= 501` rule gets a title misdetected across
// 5.0/5.1 wrong -- and a fork that reports 505 over a 5.0 core is exactly that -- so the shape is
// MEASURED from the reflected ScriptStruct `SoftObjectPath` itself: a field called `AssetPath`
// means 1 (top-level), `AssetPathName` 0. SOFTPATH_TOPLEVEL_MEASURED = -1 until measured, and then the
// version rule answers.
constexpr bool SoftPathIsTopLevelFor(int measured, unsigned ueVersion) {
    return measured >= 0 ? measured == 1 : ueVersion >= 501;
}
inline std::atomic<int>  SOFTPATH_TOPLEVEL_MEASURED{-1};
inline std::atomic<bool> bSoftPathProbed{false};
// [VND584-08] ...and its SIZE, measured the same way: the ScriptStruct's PropertiesSize (0 = unmeasured). The rule from
// sizeof(FName) needs the FName probe to have run, and the soft readers do not ask for it: on a 5.1 / 5.2 build with an
// outlined FName (4 bytes) the rule's 0x20 against a real 0x18 would turn a tagged 0x28 soft pointer's +0x10 into an
// accepted, latched +0x08. Taken only when it is a size this path shape can have, so a misread PropertiesSize falls
// back to the rule instead of steering the envelope.
inline std::atomic<int>  SOFTPATH_SIZE_MEASURED{0};
// [VND9-01] ...and its SubPathString, measured the same way: the offset in FSoftObjectPath (-1 = unmeasured) and the
// character width -- 2 for an FString (through 5.5), 1 for an FUtf8String / FAnsiString (5.6+), 0 for a type no reader
// here decodes, -1 unmeasured.
inline std::atomic<int>  SOFTPATH_SUBPATH_OFFSET{-1};
inline std::atomic<int>  SOFTPATH_SUBPATH_WIDTH{-1};
// The sub-path's character width: the measurement when there is one; unmeasured, 2 (FString) only where an FString is
// all there can be -- UProperty mode (UE4 <= 4.24) or a title below 5.6 -- and 0, read nothing, on 5.6+ or an unknown
// version, where a wide guess would read UTF-8 bytes as UTF-16.
constexpr int SoftPathSubPathWidthFor(int measured, bool fpropertyMode, unsigned ueVersion) {
    return measured >= 0 ? measured
         : !fpropertyMode ? 2
         : (ueVersion != 0 && ueVersion < 506) ? 2 : 0;
}
// Where SubPathString sits in FSoftObjectPath: measured, else past the FName block padded to 8 -- the rule
// FSoftObjectPathSizeFor sizes the struct by.
constexpr int SoftPathSubPathOffsetFor(int measured, int fnameStride, bool isTopLevelAssetPath) {
    return measured > 0 ? measured : (((isTopLevelAssetPath ? 2 * fnameStride : fnameStride) + 7) & ~7);
}
// [VND584-04] UClass::Interfaces' offset, MEASURED by Ubel's probe (FindClassInterfacesOffset on ActorComponent): 0 = not
// yet, -1 = both classes found and no offset fit, so nothing here reads a class's interfaces.
inline std::atomic<int>  UCLASS_INTERFACES{0};
constexpr int SoftObjectPathPayloadFor(int measuredSize, int fnameSize, bool isTopLevelAssetPath) {
    return (measuredSize == FSoftObjectPathSizeFor(4, isTopLevelAssetPath)
            || measuredSize == FSoftObjectPathSizeFor(8, isTopLevelAssetPath)
            || measuredSize == FSoftObjectPathSizeFor(12, isTopLevelAssetPath))
        ? measuredSize : FSoftObjectPathSizeFor(fnameSize, isTopLevelAssetPath);
}
// How far a top-level path's AssetName sits after its PackageName: the FName size its measured size implies, else
// `fallback`. (A one-FName path has no second FName to find.)
constexpr int SoftPathFNameStrideFor(int measuredSize, bool isTopLevelAssetPath, int fallback) {
    return !isTopLevelAssetPath ? fallback
         : measuredSize == FSoftObjectPathSizeFor(4, true)  ? 4
         : measuredSize == FSoftObjectPathSizeFor(8, true)  ? 8
         : measuredSize == FSoftObjectPathSizeFor(12, true) ? 12 : fallback;
}

// [VND583-13] Compact TSet / TMap. UE 5.7+ has an opt-in, UE_USE_COMPACT_SET_AS_DEFAULT (0 in the stock
// engine, ContainerAllocationPolicies.h), that makes every reflected TSet / TMap a TCompactSet:
// { Elements*, int32 NumElements, int32 MaxElements } = 16 bytes (CompactSetBase.h @5.8.3), not the sparse
// 0x50 (TSparseArray 0x38 + the hash). Nothing here decodes one, and reading one as a TSparseArray runs
// past its 16 bytes into the next property. The define is engine-wide, so ONE Set/Map property of
// ElementSize 0x10 on 5.7+ (or an unknown version -- no earlier engine has a 16-byte set) latches
// bCompactSets for the process: Macht::ReadTSparseArray then refuses, and the walker publishes the
// header only (NumElements @ +0x08). The global sparse-delegate storage is a TMap too, and its two readers
// (Aura's Find References pass and WalkSparseDelegateBindings) do not go through ReadTSparseArray, so each
// tests this flag itself [R7-A-01]. GUARD, do not decode.
constexpr int SPARSE_SET_ELEMENT_SIZE = 0x50;
constexpr bool IsCompactSetLayout(int32_t elementSize, unsigned ueVersion) {
    return elementSize == 0x10 && (ueVersion == 0 || ueVersion >= 507);
}
inline std::atomic<bool> bCompactSets{false};

// [VND583-12] UE5_GetVersion's lazy refine, from two markers that can surface after init.
// A reflected Utf8StrProperty / AnsiStrProperty => 5.5+ (AnsiStrProperty.h first ships in 5.5.0-release).
// The UEnum::FNameData struct-of-arrays => **5.7+**: Class.h at 5.6.0-release still declares
// `TArray<TPair<FName, int64>> Names;`, and 5.7.0-release declares `class FNameData`. Monotonic and UE5-only: it
// never lowers a version, and never touches a UE4 label.
constexpr uint32_t RefineVersionFromLazyMarkers(uint32_t ver, bool sawUtf8OrAnsiStr, bool fnameDataEnums) {
    if (ver < 500 || ver >= 507) return ver;
    uint32_t floor = ver;
    if (sawUtf8OrAnsiStr && floor < 505) floor = 505;
    if (fnameDataEnums && floor < 507) floor = 507;
    return floor;
}

// [VND583-09] The FField layout a version starts from BEFORE probing. FFieldVariant shrank from 16 bytes
// (`union Container` + `bool bIsUObject`) to 8 (a pointer tagged by UObjectMask) in **5.3.0**:
// Field.h at 5.1.1-release and 5.2.1-release still declares bIsUObject, 5.3.0-release declares
// UObjectMask. So 4.25-5.2 keep the
// defaults above (Next 0x20, Name 0x28, Offset_Internal 0x4C), and only 5.3+ -- or an unknown version,
// most of which are modern -- start from Next 0x18 / Name 0x20 / Offset_Internal 0x44.
// And the tag bit may be INFERRED from FField::Next == 0x18 only when that 0x18 was MEASURED; an
// unmeasured 0x18 is the default this function just chose, not evidence.
constexpr bool UsesSmallFFieldVariantDefault(unsigned ueVersion) { return ueVersion >= 503 || ueVersion == 0; }
constexpr bool InferTaggedFFieldVariant(bool fproperty, int ffieldNext, bool alreadyTagged, bool nextMeasured) {
    return fproperty && ffieldNext == 0x18 && !alreadyTagged && nextMeasured;
}

// [R7-X4] The CharacterMovementComponent version markers, by the reflected names each stock build carries: the
// FVector GravityDirection PROPERTY is already in stock 5.3 (Release-5.3-CL-29314046; absent from 5.1), and what 5.4
// added is the reflected UFUNCTIONs SetGravityDirection / GetGravityDirection (in 5.4.4, 5.6, 5.7 and 5.8, not in
// 5.3). Read as a 5.4 marker, the property would raise a stock 5.3 title to 504, which also switches off the 5.0-5.3
// PendingKill tag (IsWeakTargetGarbage, [R7-B-01]). So the function means 5.4+, and the property alone only 5.3+ (a
// floor for a stripped build detected lower).
constexpr unsigned CmcMarkerVersion(unsigned ueVersion, bool fproperty, bool hasGravityDirectionProperty,
                                    bool hasSetGravityDirectionFunction) {
    if (!fproperty || ueVersion < 500 || ueVersion >= 504) return ueVersion;
    if (hasSetGravityDirectionFunction) return 504;
    if (hasGravityDirectionProperty && ueVersion < 503) return 503;
    return ueVersion;
}

// === [VER-MARKERS-PAST-504] Rungs past 5.4, from layouts every loaded enum and struct carries ===
//
// Without them, a title whose PE version is stripped and whose exe holds no build string climbs no further than the
// CMC rung's 504. Such a title has no version string left to read, so these rungs read reflection objects.
//
// A rung fires on a clear majority of what it sampled: at least kLadderProbeMinAgree agreeing samples, and three
// quarters of all. One stray object (a class default, a half-built enum) must not decide a version, and neither may a
// handful.
constexpr int kLadderProbeMinAgree = 5;
constexpr bool LadderProbeMajority(int agree, int sampled) {
    return agree >= kLadderProbeMinAgree && agree * 4 >= sampled * 3;
}

// UE 5.5: UEnum's CppForm shrank to uint8 and EnumPackage moved ahead of EnumDisplayNameFn. Shipping layouts
// (UEnum, relative to Names):
//   5.1  CppForm int32 +0x10, EnumFlags int32 +0x14, EnumDisplayNameFn +0x18, EnumPackage +0x20
//   5.4  CppForm int32 +0x10, EnumFlags uint8 +0x14, EnumDisplayNameFn +0x18, EnumPackage +0x20
//   5.6  CppForm uint8 +0x10, EnumFlags uint8 +0x11, EnumPackage +0x14,       EnumDisplayNameFn +0x20
// and RE-UE4SS's 5_05 template is 5_06's. (5.7 replaced Names itself with FNameData, which DetectUEnumNames tells
// apart and the lazy refine already reads as 507.) EnumPackage is the enum's package's own FName: Enum.cpp sets it
// from GetPackage()->GetFName() wherever an enum's names are registered, constructed (SetEnums) or loaded
// (Serialize). So on an enum with names, the slot that repeats the package's ComparisonIndex says which layout this
// is. Names is an 8-aligned TArray, and every member after it keeps its place relative to Names on a
// case-preserving build (a 12-byte FName ends where the 8-byte one's padding did), so the slots are read relative
// to the MEASURED DynOff::UENUM_NAMES. Before 5.5 the +0x14 slot holds EnumFlags (EEnumFlags: 0 to 3), never a
// package name.
constexpr int kEnumPackageAfterNames55 = 0x14;
constexpr int kEnumPackageAfterNames51 = 0x20;   // 5.1-5.4; counted for the log, not needed by the verdict
constexpr int kLadderMaxOuterDepth = 16;

struct EnumPackageTally {
    int sampled = 0;   // enums with names whose package has a name to compare
    int at55    = 0;   // ...whose package name sits at Names + 0x14 (5.5+)
    int at51    = 0;   // ...at Names + 0x20 (5.1-5.4)
};
constexpr bool EnumPackageProves55(const EnumPackageTally& t) { return LadderProbeMajority(t.at55, t.sampled); }

// One enum's sample; false when it is not one. `read(addr, out, size)` is a guarded read. The package is the
// outermost object (GetPackage()), reached through OuterPrivate at `outerOff`; `nameOff` is UObject::NamePrivate.
template <class ReadMem>
bool SampleEnumPackage(EnumPackageTally& t, uintptr_t enumAddr, int namesOff, int outerOff, int nameOff,
                       ReadMem&& read) {
    // The class default object never ran SetEnums: no names, and no EnumPackage either.
    int32_t numNames = 0;
    if (!read(enumAddr + namesOff + 8, &numNames, sizeof numNames) || numNames <= 0 || numNames > 0x10000)
        return false;
    uintptr_t pkg = enumAddr;
    bool top = false;
    for (int depth = 0; depth < kLadderMaxOuterDepth && !top; ++depth) {
        uintptr_t outer = 0;
        if (!read(pkg + outerOff, &outer, sizeof outer)) return false;
        if (outer) pkg = outer;
        else       top = true;
    }
    if (!top || pkg == enumAddr) return false;
    int32_t pkgName = 0, slot55 = 0, slot51 = 0;
    if (!read(pkg + nameOff, &pkgName, sizeof pkgName) || pkgName == 0) return false;
    if (!read(enumAddr + namesOff + kEnumPackageAfterNames55, &slot55, sizeof slot55)) return false;
    if (!read(enumAddr + namesOff + kEnumPackageAfterNames51, &slot51, sizeof slot51)) return false;
    ++t.sampled;
    if (slot55 == pkgName) ++t.at55;
    if (slot51 == pkgName) ++t.at51;
    return true;
}

// UE 5.6: UStruct::MinAlignment shrank to int16, and `std::atomic<uint16> StructStateFlags` took the other half of
// the word. Shipping layouts (UStruct, relative to PropertiesSize):
//   5.1, 5.4     MinAlignment int32 +4                        (RE-UE4SS 5_05: the same)
//   5.6, 5.8     MinAlignment int16 +4, StructStateFlags +6   (RE-UE4SS 5_06-5_08: the same)
// UStruct::Link ends with StructStateFlags.fetch_or(PropertyDataAvailable) in Class.cpp of 5.6, 5.7 and 5.8, the only
// flag any of them defines, so a linked class, script struct or function reads exactly 1 there; through 5.5 the
// same two bytes are MinAlignment's high half, 0 for any alignment a struct can have. The word sits at the same
// distance from the MEASURED DynOff::USTRUCT_PROPSSIZE on a case-preserving build, whose UObject only moves the
// whole block.
constexpr int kStructStateAfterPropsSize = 6;
constexpr uint16_t kStructPropertyDataAvailable = 1;

struct StructStateTally {
    int sampled = 0;   // structs whose MinAlignment reads as one
    int linked  = 0;   // ...whose next 16 bits read PropertyDataAvailable (5.6+)
};
constexpr bool StructStateProves56(const StructStateTally& t) { return LadderProbeMajority(t.linked, t.sampled); }

// One struct's sample; false when it is not one. A MinAlignment that is not a power of two up to 256 is not a linked
// UStruct's -- the class default object's is 0 -- so it is not counted at all.
template <class ReadMem>
bool SampleStructState(StructStateTally& t, uintptr_t structAddr, int propsSizeOff, ReadMem&& read) {
    int16_t minAlign = 0;
    if (!read(structAddr + propsSizeOff + 4, &minAlign, sizeof minAlign)) return false;
    if (minAlign <= 0 || minAlign > 256 || (minAlign & (minAlign - 1)) != 0) return false;
    uint16_t state = 0;
    if (!read(structAddr + propsSizeOff + kStructStateAfterPropsSize, &state, sizeof state)) return false;
    ++t.sampled;
    if (state == kStructPropertyDataAvailable) ++t.linked;
    return true;
}

// The two probes those rungs ask, over the object array. `findExact(className, limit)` returns the addresses of the
// first `limit` objects whose class is exactly `className`; native reflection objects sit at the front of the array,
// so a first-N search ends early. Each sample must be able to reach kLadderProbeMinAgree by itself, or its rung could
// never fire.
constexpr int kLadderEnumSample   = 32;   // enums
constexpr int kLadderStructSample = 16;   // structs of each kind
static_assert(kLadderEnumSample >= kLadderProbeMinAgree && kLadderStructSample >= kLadderProbeMinAgree,
              "a ladder sample smaller than kLadderProbeMinAgree can never reach a verdict");
// Every kind of linked UStruct carries StructStateFlags, so classes, script structs and functions all vote.
inline constexpr const char* kLadderStructKinds[] = { "Class", "ScriptStruct", "Function" };

// Why the enum probe reads nothing. Its slots sit behind the MEASURED Names, so it waits for a detection that found
// them -- a latched FAILED leaves only the default offset -- and the 5.7+ FNameData container has no EnumPackage
// slot behind it at all (the lazy refine reads that container as 5.7).
enum class EnumProbeSkip { None, NamesNotLocated, NamesAreFNameData };
constexpr EnumProbeSkip EnumPackageProbeSkip(bool namesDetected, bool namesFailed, bool fnameDataContainer) {
    if (!namesDetected || namesFailed) return EnumProbeSkip::NamesNotLocated;
    return fnameDataContainer ? EnumProbeSkip::NamesAreFNameData : EnumProbeSkip::None;
}

// The 5.5 rung's probe. The package's name is its UObject::NamePrivate; the way to the package is the measured
// OuterPrivate at `outerOff`.
template <class FindExact, class ReadMem>
EnumPackageTally ProbeEnumPackages(FindExact&& findExact, int namesOff, int outerOff, ReadMem&& read) {
    EnumPackageTally t;
    for (const uintptr_t e : findExact("Enum", kLadderEnumSample))
        SampleEnumPackage(t, e, namesOff, outerOff, Grimoire::OFF_UOBJECT_NAME, read);
    return t;
}

// The 5.6 rung's probe.
template <class FindExact, class ReadMem>
StructStateTally ProbeStructStates(FindExact&& findExact, int propsSizeOff, ReadMem&& read) {
    StructStateTally t;
    for (const char* kind : kLadderStructKinds)
        for (const uintptr_t s : findExact(kind, kLadderStructSample))
            SampleStructState(t, s, propsSizeOff, read);
    return t;
}

// === The init version ladder, in one place [UE-OVERRIDE-HINT-AUTO] ===
//
// After the offsets probe, init corrects the scan's version from what the probe measured: UProperty mode is UE4
// before 4.25 whatever the label says, and the raise-only rungs above lift a stripped title to the UE5 minor its
// layout proves. The DLL caches its detection before this ladder runs, so anything else that settles the session's
// version -- handing a cached detection back (Auto chosen over an override), or running the first offsets probe
// after an init that had none to run -- has to climb the same ladder, or a UE5 title whose strings were stripped
// lands on its 4.27 fallback. One function, so they cannot drift. Climbing twice changes nothing
// (every rung is a floor or a window it leaves), so a cached value that already climbed -- the UI records the
// version it was shown -- lands in the same place.
//
// The facts are the probe's. None of them is a fact until it has run (`measured`): a default FFIELDCLASS_NAME or
// bUseFProperty would pass for a measurement, so the ladder then leaves the version alone.
//
// A user override climbs too: Genau hands a persisted override in as the label, and no rung asks where the label
// came from, so an override cannot hold a title below what its layout proves -- the rule the UProperty rung states
// for the other direction. [VER-MARKERS-PAST-504] `userOverride` changes no rung; it lets the result say that the
// version a raise rung moved was the user's (`overrideRaised`), which the rung's own line cannot.
struct StructuralVersionFacts {
    bool measured            = false;  // DynOff::bOffsetsProbeRan
    bool fproperty           = false;  // DynOff::bUseFProperty
    bool flatObjectArray     = false;  // the flat FUObjectArray (4.18-era), which picks the UE4 version the UProperty rung lands on
    bool taggedFFieldVariant = false;  // DynOff::bTaggedFFieldVariant
    bool reorderedItem57     = false;  // IsReorderedFUObjectItem57 over the measured item layout
    bool virtualDtor58       = false;  // IsVirtualDtorFFieldClass58(FFIELDCLASS_NAME)
    bool userOverride        = false;  // the label is the user's override, not a detection
};

enum class VersionRung { UPropertyMode, TaggedFieldVariant, CmcMarkers, EnumPackage55, StructStateFlags56,
                         ReorderedItem, VirtualFieldClassDtor };

struct StructuralVersion {
    unsigned version        = 0;
    bool     loweredToUE4   = false;   // the UProperty rung fired: the label was wrong, so it is not trusted as detected
    bool     overrideRaised = false;   // a raise rung lifted the user's override (the UProperty rung says so itself)
};

// `probeCmc(bool& hasGravityDirectionProperty, bool& hasSetGravityDirectionFunction)` reads one loaded
// CharacterMovementComponent class and returns false when there is none. It is asked only inside the CMC rung's
// window (FProperty mode, 5.0-5.3), because it walks the object array and a UE4 label must never pay for that.
// `probeEnumPackage()` returns an EnumPackageTally over sampled enums, and `probeStructState()` a StructStateTally
// over sampled structs; each is asked only inside its own rung's window (FProperty mode, 5.0-5.4 and 5.0-5.5) for the
// same reason. The windows go by the LABEL, not the engine: a UE4 title that carries a 5.x label -- Genau's flat 504
// default when detection fails, as on Persona 3 Reload, a UE4.27 fork on UE5-style structures -- sits inside the 5.5
// and 5.6 windows, pays both walks at every init, and keeps its label only because both probes read negative there:
// stock 4.27 keeps EnumFlags at Names+0x14 and MinAlignment's high half at PropertiesSize+6.
// `onRung(rung, from, to)` hears each rung that changed the version, so the caller's log names the evidence.
template <class ProbeCmc, class ProbeEnumPackage, class ProbeStructState, class OnRung>
StructuralVersion ApplyVersionLadder(unsigned ueVersion, const StructuralVersionFacts& f, ProbeCmc&& probeCmc,
                                     ProbeEnumPackage&& probeEnumPackage, ProbeStructState&& probeStructState,
                                     OnRung&& onRung) {
    StructuralVersion r{ueVersion, false};
    if (!f.measured) return r;
    auto step = [&](VersionRung rung, unsigned to) {
        if (to == r.version) return;
        onRung(rung, r.version, to);
        r.version = to;
    };
    if (!f.fproperty && r.version >= 500) {
        step(VersionRung::UPropertyMode, f.flatObjectArray ? 418u : 424u);
        r.loweredToUE4 = true;
    }
    if (f.fproperty && f.taggedFFieldVariant && r.version < 503)
        step(VersionRung::TaggedFieldVariant, 503u);
    if (f.fproperty && r.version >= 500 && r.version < 504) {
        bool prop = false, func = false;
        if (probeCmc(prop, func))
            step(VersionRung::CmcMarkers, CmcMarkerVersion(r.version, true, prop, func));
    }
    if (f.fproperty && r.version >= 500 && r.version < 505 && EnumPackageProves55(probeEnumPackage()))
        step(VersionRung::EnumPackage55, 505u);
    if (f.fproperty && r.version >= 500 && r.version < 506 && StructStateProves56(probeStructState()))
        step(VersionRung::StructStateFlags56, 506u);
    if (f.fproperty && r.version < 507 && f.reorderedItem57)
        step(VersionRung::ReorderedItem, 507u);
    // The >= 500 guard is the rung's, not cosmetic: a false 0x08 on a UE4 title would raise 427 to 508 and cross the
    // >= 500 / >= 501 layout gates in Aura and Ubel.
    if (f.fproperty && r.version >= 500 && r.version < 508 && f.virtualDtor58)
        step(VersionRung::VirtualFieldClassDtor, 508u);
    r.overrideRaised = f.userOverride && r.version > ueVersion;
    return r;
}

// [VND583-06] Would UE's FWeakObjectPtr::Get() refuse this resolved target? Get() checks the index,
// the live slot and the serial -- which Ubel::ResolveWeakObjectPtr does -- AND the object's GC state,
// which this decides; without it a Garbage object stays resolvable until the next GC. UE5 mirrors
// EInternalObjectFlags::Garbage (1<<21) into UObject::ObjectFlags as RF_MirroredGarbage (0x40000000;
// RF_Garbage in 5.0-5.3). UE4 keeps PendingKill (1<<29) ONLY in FUObjectItem::Flags (its RF_AllFlags is
// 0x1FFFFFFF, so 0x40000000 means nothing there). Unreachable (1<<28) is refused in both. objectFlags is
// UObject+0x08; itemFlags reads only on the classic item layout (itemFlagsOk). An unknown version (0)
// trusts the object flag alone, since the item bits mean different things in UE4 and UE5.
// [R7-B-01] UE 5.0-5.3 ship gc.PendingKillEnabled=True (BaseEngine.ini), so MarkAsGarbage takes
// MarkPendingKillOnlyInternal: RF_PendingKill (0x20000000) in ObjectFlags plus item PendingKill (1<<29), and
// NEITHER Garbage bit -- and FUObjectArray::IsValid refuses PendingKill. Both bits changed meaning in 5.4
// (0x20000000 = RF_HasPlaceholderType, later RF_MigratingAsset; item bit 29 unused, later RefCounted),
// so this is 500-503 only, and the two must agree when the item flags read: a 5.4+ title whose version
// was under-detected would otherwise tag its placeholder or ref-counted objects.
// [INVOKE-PICK-GARBAGE] Split in two: IsDestroyedObject is the destroyed bits alone, for a walk that PICKS an
// object. A collection on UE4 and 5.0-5.3 first marks every non-root object Unreachable (item 1<<28) and clears it
// from the reachable ones, so a pick that counted Unreachable could pass over every live object while one runs;
// only the bits that stay set until the object is gone may refuse a pick.
constexpr bool IsDestroyedObject(unsigned ueVersion, uint32_t objectFlags, bool itemFlagsOk, uint32_t itemFlags) {
    if ((ueVersion == 0 || ueVersion >= 500) && (objectFlags & 0x40000000u)) return true;
    if (ueVersion >= 500 && ueVersion <= 503 && (objectFlags & 0x20000000u)
        && (!itemFlagsOk || (itemFlags & (1u << 29)))) return true;
    if (!itemFlagsOk || ueVersion == 0) return false;
    const uint32_t destroyed = ueVersion >= 500 ? (1u << 21)    // Garbage
                                                : (1u << 29);   // PendingKill
    return (itemFlags & destroyed) != 0;
}

constexpr bool IsWeakTargetGarbage(unsigned ueVersion, uint32_t objectFlags, bool itemFlagsOk, uint32_t itemFlags) {
    return IsDestroyedObject(ueVersion, objectFlags, itemFlagsOk, itemFlags)
        || (itemFlagsOk && ueVersion != 0 && (itemFlags & (1u << 28)) != 0);   // Unreachable
}

// [VND583-02] UField::Next in FProperty mode (4.25+). Probed, not left at its 0x28 default: on a
// title whose UObject carries an extra 8-byte tail (a 4.25-layout fork: UField Next 0x30,
// SuperStruct 0x48 -- RE-UE4SS config) the default steps every function list through the wrong
// member while the run still says validated. Genau walks a UClass's
// Children chain at each candidate (the default first) and counts consecutive Function hops.
// This picks the FIRST candidate with >= 2 hops: one hop can be a coincidental pointer, two in
// a row cannot. -1 = nothing chained; the caller keeps the default and says so.
inline int PickUFieldNextOffset(const int* offs, const int* hops, int n) {
    for (int i = 0; i < n; ++i)
        if (hops[i] >= 2) return offs[i];
    return -1;
}

// [VND13-B4] The FProperty-mode pick. A candidate slot can hold a link that chains through Function objects which are
// not the class's (a licensee member pointing into another class's list), and coming first would win it the rule above.
// `owned[i]` counts the hops of `hops[i]` whose function's Outer is the class walked: among the candidates that chain,
// the most owned hops win, the earlier on a tie. With no owned hop anywhere -- an Outer that does not read as the class
// -- the rule above decides.
inline int PickUFieldNextOffsetOwned(const int* offs, const int* hops, const int* owned, int n) {
    int best = -1, bestOwned = 0;
    for (int i = 0; i < n; ++i) {
        if (hops[i] >= 2 && owned[i] > bestOwned) {
            best = offs[i];
            bestOwned = owned[i];
        }
    }
    return best >= 0 ? best : PickUFieldNextOffset(offs, hops, n);
}

// === UFunction's tail behind FunctionFlags: NumParms (u8) / ParmsSize (u16) / ReturnValueOffset ===
//
// [A2-UFUNC-TAIL-4X] These three do NOT sit at a flat +4/+6/+8 on every version: RE-UE4SS's
// MemberVariableLayout templates put a `uint16 RepOffset` FIRST on every version from 4.11 to 4.17
// (4.11: FunctionFlags 0x88, RepOffset 0x8C, NumParms 0x8E) and drop it at 4.18 (NumParms 0x8C).
// A flat read on 4.11-4.17 lands one field late: `parmsSize` is then really NumParms, and every
// invoke buffer sized from it is undersized INSIDE the game.
// Returns the bytes to add to +4/+6/+8.
// ⛔ Keyed on the VERSION, never on `funcFlagsOff == 0x88`: 0x88 is also 4.18-4.21, which have no
// RepOffset (OCTOPATH, DQ XI S). An unknown version (0) gets no shift.
constexpr int FunctionTailShiftFor(unsigned ueVersion) {
    return (ueVersion >= 411 && ueVersion < 418) ? 2 : 0;
}

// === The bytes a ProcessEvent parameter buffer gets [UE-OVERRIDE-411] ===
//
// `parmsSize` is UFunction::ParmsSize as read from the tail; `chainEnd` is where the function's own
// parameter chain ends (the furthest Offset_Internal + ElementSize of a CPF_Parm entry, the return
// value included), 0 when the chain was not read.
//
// ParmsSize alone cannot size a buffer the game writes into, because where it is read depends on the
// version (the shift above): a wrong version reads the field next door. A 4.18 layout read with 4.11-4.17's
// +2 -- an override of 4.17 on a 4.18 title -- takes ReturnValueOffset for ParmsSize, so the buffer ends
// exactly where the return value starts and ProcessEvent writes it past the end, in the game's heap; the
// reverse misread takes NumParms. The chain does not depend on the tail: every entry records its own
// offset and size, and the engine computes ParmsSize from the same entries. So the buffer is never smaller
// than the chain's end. An end above 0xFFFF is no parameter block (ParmsSize is a uint16), so it is ignored
// rather than trusted with an allocation.
constexpr uint32_t ProcessEventBufferBytes(uint32_t parmsSize, int64_t chainEnd) {
    return (chainEnd > static_cast<int64_t>(parmsSize) && chainEnd <= 0xFFFF)
        ? static_cast<uint32_t>(chainEnd) : parmsSize;
}

// === Does a UE version fit the UFunction tail the game actually has? [UE-OVERRIDE-411] ===
//
// The override reaches 4.11-4.17, so one pick puts a version's tail 2 off the game's in
// either direction: 4.17 on a 4.18 title, or 4.18 on a 4.15 one. The FunctionFlags vote cannot catch a wrong one --
// it adds only that version's shift. The sampled UFunctions can: at the right base NumParms and ParmsSize match each
// function's own parameter chain (FunctionTailMatches). The readers follow that measurement (FunctionTailReadBase
// below), so a wrong version does not misread the tail; set_ue_version_override still refuses a version whose base
// the measurement contradicts, because the version keys more than the tail, and that one is not this game's.
// The base a version's layout puts the tail at: NumParms / ParmsSize / ReturnValueOffset sit +4 / +6 / +8 behind it.
constexpr int FunctionTailBaseFor(unsigned ueVersion, int flagsOff, int tailExtra) {
    return flagsOff + FunctionTailShiftFor(ueVersion) + tailExtra;
}

// [UE-OVERRIDE-411] Where the readers put the tail -- the measurement (UFUNCTION_TAIL_MEASURED), whenever
// there is one, else the version's base. The measurement does not depend on the version, so a version from the wrong
// side of 4.18 -- a persisted override, a pick made before any scan, a misdetection -- does not move NumParms /
// ParmsSize / ReturnValueOffset by 2. On a title whose version is right the two agree: the vote's winning base is one
// of the bases the measurement weighs, under the same per-sample rule.
constexpr int FunctionTailReadBase(unsigned ueVersion, int flagsOff, int tailExtra, int measuredBase) {
    return measuredBase >= 0 ? measuredBase : FunctionTailBaseFor(ueVersion, flagsOff, tailExtra);
}

enum class TailCheck { Agrees, Contradicts, Unmeasured };

// `flagsOff` is the FunctionFlags offset the vote latched, or `ueVersion`'s own primary when it decided nothing;
// `measuredBase` is UFUNCTION_TAIL_MEASURED. A version fits when the measurement sits at its own shift plus an extra
// a game's tail can carry (UFUNCTION_TAIL_EXTRAS) -- the extra the MEASUREMENT implies, never the one the vote latched
// ([OVERRIDE-REVIEW2-LOWS]). The extra is the game's, not the version's, and a vote run under a version from
// the wrong side of 4.18 decides nothing and latches 0: judged with that 0, the version that fits a +4 tail would be
// refused for the rest of the session. Whatever the extra, the two sides of 4.18 differ by a shift of 2, so 0 or 4
// explains a measurement for one side only. Nothing measured (no scan yet, or samples that do not decide) is never a
// refusal: the too-old refusal sends the user to the override precisely when no scan has run.
constexpr TailCheck CheckTailForVersion(unsigned ueVersion, int flagsOff, int measuredBase) {
    if (measuredBase < 0 || flagsOff <= 0) return TailCheck::Unmeasured;
    const int extra = measuredBase - FunctionTailBaseFor(ueVersion, flagsOff, 0);
    for (int e : UFUNCTION_TAIL_EXTRAS)
        if (extra == e) return TailCheck::Agrees;
    return TailCheck::Contradicts;
}

// [OVERRIDE-REVIEW2-LOWS] Whether the version in force is a user override this game's UFunctions contradict -- what
// get_pointers publishes, so the Pointers panel can say so beside the override badge. set_ue_version_override refuses
// such a version only while a measurement exists ([UE-OVERRIDE-411]), so a persisted one, or one chosen before any
// scan, is still handed in ahead of the scan at every launch, and the vote that then measures the contradiction would
// otherwise say so in the log alone. The verdict is the refusal's own over the same inputs, so the note and the refusal
// cannot disagree.
// Nothing measured is never a contradiction, and a detected version is not one the user can take back.
constexpr bool OverrideContradictsTail(bool userOverride, unsigned ueVersion, int flagsOff, int measuredBase) {
    return userOverride && CheckTailForVersion(ueVersion, flagsOff, measuredBase) == TailCheck::Contradicts;
}

// The measurement's winner among candidate tail bases, given each one's hits over `samples` sampled
// UFunctions; -1 when none wins. The vote's own bar (Ubel::EnsureFunctionFlagsOffset): at least 8 samples
// and 60% of them. Two bases tied at the top cannot both be the tail, so a tie decides nothing.
inline int PickMeasuredTailBase(const int* bases, const int* hits, int n, int samples) {
    if (samples < 8) return -1;
    const int sixty = (samples * 6 + 9) / 10;
    const int need = sixty > 6 ? sixty : 6;
    int best = -1, bestHits = -1;
    bool tied = false;
    for (int i = 0; i < n; ++i) {
        if (hits[i] > bestHits)       { best = bases[i]; bestHits = hits[i]; tied = false; }
        else if (hits[i] == bestHits) { tied = true; }
    }
    return (!tied && bestHits >= need) ? best : -1;
}

// === UBoolProperty::FieldSize, derived from the probed Offset_Internal ===
//
// The four bytes { FieldSize, ByteOffset, ByteMask, FieldMask } sit at the property base's
// TOTAL SIZE, so the delta from Offset_Internal is whatever the tail after it measures.
// Read from the UVTD templates ([FProperty]/[UProperty] Offset_Internal vs
// [FBoolProperty] FieldSize), it is NOT a single +0x2C:
//
//   4.07-4.10   Offset_Internal 0x4C -> FieldSize 0x70   delta 0x24   (below our 4.11 floor)
//   4.11-4.17   Offset_Internal 0x50 -> FieldSize 0x78   delta 0x28
//   4.18-4.24   Offset_Internal 0x44 -> FieldSize 0x70   delta 0x2C
//   4.25-5.02   Offset_Internal 0x4C -> FieldSize 0x78   delta 0x2C   <-- SAME delta, other base
//   5.03-5.08   Offset_Internal 0x44 -> FieldSize 0x70   delta 0x2C
//   4.27 CPN    Offset_Internal 0x4C -> FieldSize 0x80   delta 0x34  (= 0x2C + 8)
//
// ⚠ THE MIDDLE ROW IS WHY THIS TABLE IS SPLIT: 4.25-5.02 measure 0x4C -> 0x78, the same
// delta on another base. The code reads only the DELTA, which is 0x2C across all three UE4.18+
// rows, so a UE 5.0 or 5.1 game reading 0x4C/0x78 does not mean the table is broken. Re-derive with:
//   grep -h "^Offset_Internal" vendor/RE-UE4SS/assets/MemberVarLayoutTemplates/*.ini
// A whole-layout +0x10 shift (UProperty mode) derives 0x54 -> 0x80 -- the same 0x2C off a
// shifted base, which is the case no template can supply.
//
// The 4.17/4.18 step is not a curve fit: Offset_Internal and RepNotifyFunc SWAPPED order.
// Up to 4.17 the tail is RepNotifyFunc(FName) + Offset_Internal + 4 pointers; from 4.18
// Offset_Internal moves ahead of RepNotifyFunc, shortening the tail by 4. 4.11-4.17 is
// SEVEN versions inside our supported range, so a flat +0x2C is wrong there.
// The CPN +8 is the usual padded-FName SLOT delta (RepNotifyFunc is an FName followed by
// 8-aligned pointers) -- see bCasePreservingName -- and it exists from 4.18 only. Before 4.18 the
// 12-byte FName sits BEFORE Offset_Internal and moves Offset_Internal itself (0x50 -> 0x58), so the
// tail stays 0x28: case-preserving 4.15 starts at 0x80, not 0x88.
//
// ⚠ KEEP Ubel's { base, ±4, +8, -8 } probe spread. It is what makes a misdetected version
// survivable: the two live deltas differ by exactly 4 and the CPN case by 8, so both are
// inside the spread. Narrowing it because the base is derived would remove the net.
constexpr int UBoolPropFieldSizeFor(int offsetInternal, unsigned ueVersion,
                                    bool casePreservingName) {
    const int delta = (ueVersion >= 418) ? 0x2C
                    : (ueVersion >= 411) ? 0x28
                    : 0x24;                       // 4.07-4.10, below the floor
    return offsetInternal + delta + (casePreservingName && ueVersion >= 418 ? 8 : 0);
}

// The FIRST field of a UProperty subclass -- UStructProperty::Struct, UObjectPropertyBase::
// PropertyClass, UBoolProperty::FieldSize: every one sits right behind the UProperty base, so the
// measured delta above applies to all of them; a flat +0x2C is wrong on 4.11-4.17.
// [A2-UFUNC-TAIL-4X] For a KNOWN version this IS UBoolPropFieldSizeFor; an unknown version (0)
// takes +0x2C (plus the CPN slot), never the below-floor 0x24.
constexpr int UPropertySubclassStartFor(int offsetInternal, unsigned ueVersion,
                                        bool casePreservingName) {
    return ueVersion >= 411 ? UBoolPropFieldSizeFor(offsetInternal, ueVersion, casePreservingName)
                            : offsetInternal + 0x2C + (casePreservingName ? 8 : 0);
}

// [UPROP-SUBCLASS-SLOT] The subclass start from the MEASURED layout, the version only as a fallback. Which of the two
// UProperty tail orders a build has is readable from the two offsets Genau measures: Offset_Internal - ElementSize is
// 0x10 when Offset_Internal comes first (4.18+: Offset_Internal, RepNotifyFunc, four pointers) and 0x1C when
// RepNotifyFunc does (4.11-4.17: RepNotifyFunc, Offset_Internal, four pointers). Reading the order from the version
// breaks on a misdetected one: a 4.11-4.17 title whose detection fails is relabelled 422 and would get the 4.18+ tail,
// a misaligned 0x7C where its start is 0x78. The pointers are 8-aligned either way, which
// also makes a case-preserving FName (12 bytes, alignof 4) come out right in both orders.
constexpr int UPropertySubclassStartFromLayout(int offsetInternal, int elemSizeOff, unsigned ueVersion,
                                               bool casePreservingName) {
    const int gap = elemSizeOff >= 0 ? offsetInternal - elemSizeOff : -1;
    if (gap == 0x10)   // 4.18+ order: Offset_Internal, then RepNotifyFunc
        return ((offsetInternal + 4 + (casePreservingName ? 12 : 8) + 7) & ~7) + 4 * 8;
    if (gap == 0x1C)   // 4.11-4.17 order: RepNotifyFunc already behind Offset_Internal
        return ((offsetInternal + 4 + 7) & ~7) + 4 * 8;
    return UPropertySubclassStartFor(offsetInternal, ueVersion, casePreservingName);
}

// === UE4 UProperty offsets (UProperty inherits UObject → UField → UProperty) ===
// Used when bUseFProperty == false (UE4 <4.25).
// UField::Next is at UObject_TotalSize: 0x28; 0x30 for CPN and on pre-4.25 STATS builds; 0x38
// on a build that shifts the whole layout. This is only the default -- it is probed. [VND583-DOC UEP-D3]
inline int UFIELD_NEXT        = 0x28;  // UField::Next (standard): 0x28
inline int UPROPERTY_OFFSET   = 0x44;  // UProperty::Offset_Internal
inline int UPROPERTY_ELEMSIZE = 0x34;  // UProperty::ElementSize
inline int UPROPERTY_FLAGS    = 0x38;  // UProperty::PropertyFlags (uint64)
// [UPROP-SUBCLASS-SLOT] The UProperty subclass start Genau derived for THIS run -- from the measured layout, or the
// family it ships on a give-up -- set on every UProperty-mode run; 0 before Genau has run and in FProperty mode. Read it
// through UPropertySubclassStart (below).
inline int UPROPERTY_SUBCLASS_START = 0;

// === FEnumProperty / FByteProperty subclass fields ===
// NOT at the same offset: FByteProperty's UEnum* is the first subclass field, FEnumProperty's one
// pointer later -- read either through Ubel::ReadPropertyEnum, which picks the type's own slot
// ([ENUMSLOT-ANY-NAME]).
// Derived from FSTRUCTPROP_STRUCT (same subclass extension offset).
inline RuntimeOffset FBYTEPROP_ENUM{0x78};  // FByteProperty::Enum (UEnum*) — first subclass field (== sizeof(FProperty))
// FEnumProperty has FNumericProperty* UnderlyingProp BEFORE its UEnum* Enum, so Enum sits
// 8 bytes after the FByteProperty position. Verified vs UE5.7.4 EnumProperty.h:143-144.
// (Detection keeps this = FBYTEPROP_ENUM + 8; default mirrors that.)
inline RuntimeOffset FENUMPROP_ENUM{0x80};  // FEnumProperty::Enum (UEnum*) = FBYTEPROP_ENUM + 8

// ── The sizeof(FProperty) subclass-extension FAMILY ───────────
//
// FSTRUCTPROP_STRUCT / FARRAYPROP_INNER / FBOOLPROP_FIELDSIZE / FBYTEPROP_ENUM all name
// the SAME slot — the first subclass field, i.e. sizeof(FProperty) — and FENUMPROP_ENUM
// sits 8 bytes later because FEnumProperty declares FNumericProperty* UnderlyingProp
// before its UEnum* (UE5.7.4 EnumProperty.h). They are five names for one measurement and
// must move together.
//
// ⚠ WHY THIS HELPER EXISTS. Set one at a time, they drift apart: a writer that sets only some
// of them ships a SPLIT family for the whole session -- TArray element descriptors and every
// enum-name read 8 bytes off, while struct reads are correct. Deterministic, first run, no
// concurrency needed. Every writer goes through ApplyPropertyFamily, and
// `tools/check_property_family.py` counts them mechanically.
// ⛔ ONE deliberate exception: `Ubel.cpp`'s ArrayProperty probe sets FARRAYPROP_INNER on its own,
// through SetArrayInner (below, under the family write lock), because UE5.3+ puts
// EArrayPropertyFlags before Inner so that member legitimately diverges from the shared base after
// calibration. It re-probes per field per walk, so a family write that resets it to the base is
// corrected on the next array.
// `tools/check_property_family.py` pins all of this; never count the writers by hand.
//
// Pure and constexpr, so dll_helpers_test can pin the invariant without Genau.cpp's scan
// machinery.
struct PropertyFamily {
    int structProp;     // FStructProperty::Struct
    int arrayInner;     // FArrayProperty::Inner
    int boolFieldSize;  // FBoolProperty::FieldSize
    int byteEnum;       // FByteProperty::Enum
    int enumEnum;       // FEnumProperty::Enum  (== byteEnum + 8)
};

inline constexpr PropertyFamily PropertyFamilyAtBase(int base) {
    return PropertyFamily{ base, base, base, base, base + 8 };
}

// `propOffsetOff` is FProperty::Offset_Internal's offset; the subclass extension begins
// 0x2C past it on every UE4.25-5.8 layout measured -- in a NON case-preserving build.
// [VND583-11] Offset_Internal is followed by `FName RepNotifyFunc`, which is 12 bytes under
// WITH_CASE_PRESERVING_NAME, not 8, so the pointer run after it and the subclass extension start
// 8 bytes later: +0x34. RE-UE4SS's 4.27 templates: Offset_Internal 0x4C -> FStructProperty::Struct
// 0x78, and in the CasePreserving one 0x80. Genau passes DynOff::bCasePreservingName at all three sites.
// [FPROP-FAMILY-ALIGN] The +0x2C / +0x34 hold only while Offset_Internal sits on an 8-byte boundary minus 4. A UE
// 5.7 build with WITH_EDITORONLY_DATA / WITH_METADATA puts an int32 before Offset_Internal (UE_5.7 UnrealType.h) and
// moves it to 0x48, where a flat +0x2C gives 0x74 while the struct is at 0x78. So the sum is rounded UP to 8, and the
// rounding is at the END on purpose: from UE 5.3 RepNotifyFunc FOLLOWS the four link pointers (UE_5.4 / 5.8
// UnrealType.h), so on an 8-aligned Offset_Internal -- which only a 5.3+ editor-data build has; 4.25-5.2 keep it at 4
// mod 8 -- the pointers start at the next boundary and the FName ends the object, which sizeof rounds up.
// Case-preserving 0x48 is 0x80 and a 5.5+ editor's 0x50 is 0x88; the 4.25-5.2 order (FName, then align) would give
// 0x78 / 0x80 there. At the 4-mod-8 values every build uses, both orders give the same start.
inline constexpr PropertyFamily PropertyFamilyFor(int propOffsetOff, bool casePreservingName = false) {
    return PropertyFamilyAtBase((propOffsetOff + (casePreservingName ? 0x34 : 0x2C) + 7) & ~7);
}

// [UPROP-SUBCLASS-SLOT] The same five slots on a UProperty engine (UE < 4.25), at the version's
// subclass start -- UStructProperty::Struct, UObjectPropertyBase::PropertyClass, UArrayProperty::Inner,
// UByteProperty::Enum and UBoolProperty::FieldSize all sit right behind the UProperty base, and
// UEnumProperty::Enum 8 later behind UnderlyingProp (UE_4.18 / 4.23 UnrealType.h, EnumProperty.h).
// The FProperty default 0x78 is wrong there: on stock 4.18-4.24 (start 0x70) it is past the end
// of a UStructProperty and ON a UClassProperty's MetaClass.
inline constexpr PropertyFamily UPropertyFamilyFor(int offsetInternal, unsigned ueVersion,
                                                   bool casePreservingName) {
    return PropertyFamilyAtBase(UPropertySubclassStartFor(offsetInternal, ueVersion, casePreservingName));
}

// [GIVEUP-UPROPERTY-MEMBERS-2026-12-23] What a UProperty engine ships before, or without, a measurement of its members.
// UProperty begins right behind UField::Next, which is measured without Guid, so a stats build, a case-preserving one and
// a build with more in every object are all told by it: ArrayDim, ElementSize, PropertyFlags (8), RepIndex (2), then
// Offset_Internal -- behind RepNotifyFunc, which 4.11 to 4.17 align to 8, and before it from 4.18 on (UnrealType.h). An
// unknown version gets the later order.
struct UPropertyLayout {
    int elemSize;
    int flags;
    int offsetInternal;
    int subclassStart;
};
inline constexpr UPropertyLayout UPropertyLayoutFor(int ufieldNext, unsigned ueVersion, bool casePreservingName) {
    const int elem = ufieldNext + 0x0C;
    const int off = elem + (ueVersion >= 411 && ueVersion < 418 ? 0x1C : 0x10);
    return UPropertyLayout{ elem, elem + 4, off, UPropertySubclassStartFromLayout(off, elem, ueVersion, casePreservingName) };
}
inline void ApplyUPropertyLayout(const UPropertyLayout& l) {
    UPROPERTY_ELEMSIZE = l.elemSize;
    UPROPERTY_FLAGS = l.flags;
    UPROPERTY_OFFSET = l.offsetInternal;
    UPROPERTY_SUBCLASS_START = l.subclassStart;
    UBOOLPROP_FIELDSIZE = l.subclassStart;
}

// [FAMILY-EPOCH] Bumped each time ApplyPropertyFamily MOVES the family's base, and once when an offset validation ends
// (RetireFamilyEpoch, below). Every memo cache whose content was read
// through the family keys its entries by FamilyCacheKey -- (epoch, address) -- so a class walked before a late
// correction is walked again after it instead of serving the old slot's answer for the rest of the session. A cache
// that hands out references erases nothing: an entry of an older epoch stays put, so a `const&` already handed out
// stays valid (a cache that returns copies may evict, oldest first), and the bumps are few (one per move of the
// family's base, and one retire per offset validation). The trade: a re-init (CE Disable, then Enable)
// leaves the previous run's entries resident in the reference-handing caches beside the fresh set it builds -- one set
// per re-init, never freed. Reusing them across runs would not be sound: a garbage collection between them can hand a
// class's address to another class. The base alone decides "moved":
// FARRAYPROP_INNER legitimately diverges after calibration (see above), and resetting it is not a move.
inline std::atomic<uint32_t> g_propertyFamilyEpoch{0};

// User-space addresses stay below 2^47, so the epoch in the top 16 bits cannot collide with an address.
// ⚠ It reads the epoch afresh on every call, so a builder takes its key ONCE, before its first read through the family,
// and publishes under THAT key. A key taken at publish time would file an answer that a concurrent move had overtaken
// under the NEW epoch, where it would be served for the rest of the session; taken first, the same race files it under
// a dead epoch, and the class is simply built again.
inline uintptr_t FamilyCacheKey(uintptr_t addr) {
    return (static_cast<uintptr_t>(g_propertyFamilyEpoch.load(std::memory_order_acquire)) << 48) ^ addr;
}

// Publish all five together. Never assign a member of this family directly. The relaxed stores are published by the
// epoch's acq_rel bump: a reader that took FamilyCacheKey after the bump sees all five.
inline void ApplyPropertyFamily(const PropertyFamily& f, const FamilyWriteLock&) {
    const bool moved = FSTRUCTPROP_STRUCT != f.structProp;
    FSTRUCTPROP_STRUCT  = f.structProp;
    FARRAYPROP_INNER    = f.arrayInner;
    FBOOLPROP_FIELDSIZE = f.boolFieldSize;
    FBYTEPROP_ENUM      = f.byteEnum;
    FENUMPROP_ENUM      = f.enumEnum;
    if (moved) g_propertyFamilyEpoch.fetch_add(1, std::memory_order_acq_rel);
}
// For a writer that does not already hold the lock.
inline void ApplyPropertyFamily(const PropertyFamily& f) {
    const FamilyWriteLock lk;
    ApplyPropertyFamily(f, lk);
}

// [DYNOFF-LATCH-STALE] Retire the epoch without moving the family: every entry cached under it is built again, and Ubel's
// slot proof and calibration latch are withdrawn, so the next walk checks the slot afresh. For the end of an offset
// validation: an init re-derives offsets outside the family too (FPROPERTY_OFFSET, the FField layout), which the
// family-keyed caches read, and a base that ends where it started -- or where a walk during the run had already
// corrected it to -- is no move, so ApplyPropertyFamily alone would leave what was cached mid-run in place for the
// session. Under the write lock, so a latch stored under it records a current epoch.
// g_offsetValidations counts these retires apart from the family's moves: a builder that reads offsets before it takes
// its key -- WalkClassEx, whose key follows CorrectSubclassOffsets' deliberate move -- compares it across the two and
// walks again, since a move it made itself is fine and a validation that ended in between is not. Seqlock-shaped: odd
// while a retire is between its two bumps, even again only after the epoch moved. A reader takes an EVEN count before
// its reads (SettledOffsetValidations): having seen the count a retire finished with, it sees that retire's epoch too,
// so its plain walk cannot be keyed under the old epoch and served what was cached mid-validation, as a count bumped
// once, before the epoch, would let through. Any change by the time it compares -- odd included -- means its walk is
// not published and the call starts over. One that starts over while the retire is still half done can be served what
// the old epoch already holds: an answer from inside the validation, as any caller during it gets, never filed under
// the new epoch.
inline std::atomic<uint32_t> g_offsetValidations{0};
inline void RetireFamilyEpoch() {
    const FamilyWriteLock lk;
    g_offsetValidations.fetch_add(1, std::memory_order_acq_rel);   // odd: the retire is under way
    g_propertyFamilyEpoch.fetch_add(1, std::memory_order_acq_rel);
    g_offsetValidations.fetch_add(1, std::memory_order_release);   // even, after the epoch
}
// The count with no retire half done. The two bumps are adjacent, so the wait is short unless the retiring thread is
// preempted between them; it yields rather than takes the family write lock, so a caller already holding that lock
// cannot deadlock here.
inline uint32_t SettledOffsetValidations() {
    uint32_t v = g_offsetValidations.load(std::memory_order_acquire);
    while (v & 1u) {
        std::this_thread::yield();
        v = g_offsetValidations.load(std::memory_order_acquire);
    }
    return v;
}

// The one member allowed to leave the family on its own: UE5.3+ puts EArrayPropertyFlags before Inner, so a walker
// that finds Inner off the shared base corrects it here. Under the family lock, so it cannot interleave with a
// family write; a later family write resetting it to the base is intended, and the probe re-corrects per walk.
inline void SetArrayInner(int off) {
    const FamilyWriteLock lk;
    FARRAYPROP_INNER = off;
}

// === UEnum — detected by DetectUEnumNames(), on first use or by the version ladder at init ===
inline RuntimeOffset UENUM_NAMES          {0x40};  // UEnum::Names (Neu::EnumNamesLayout region offset)
// [VND583-04] The legacy pair's value width (8 = int64; 1 = uint8 on UE 4.9-4.14) and stride
// (0 = the int64 pair's own), decided by DetectUEnumNames and applied by the enum reader (Ubel).
// Written before the bUEnumNamesDetected release-store, like bEnumNamesNewContainer.
inline RuntimeOffset UENUM_VALUE_SIZE     {8};
inline RuntimeOffset UENUM_PAIR_STRIDE    {0};
// UE5.7+ replaced the interleaved TArray<TPair<FName,int64>> at UENUM_NAMES with the
// FNameData struct-of-arrays {tagged FName*, tagged int64*, int32 NumValues}. Set by
// DetectUEnumNames (try-both); the enum reader (Ubel) branches on it. Written before the
// bUEnumNamesDetected release-store, so plain bool (same pattern as bCasePreservingName).
inline bool bEnumNamesNewContainer = false;
// bUEnumNamesDetected uses release/acquire like bOffsetsValidated.
inline std::atomic<bool> bUEnumNamesDetected{false};
// Set when detection was attempted but FAILED — prevents retry storm and
// skips enum resolution entirely (raw int values shown instead).
inline std::atomic<bool> bUEnumNamesFailed{false};
// [RESCAN-DECOY-REINIT] Bumped by Genau::ResetUEnumNamesDetection after it rewrites the layout above. An enum table
// parsed across a reset may have read the reset's defaults, so the reader caches it only when this did not move.
inline std::atomic<uint32_t> UENUM_DETECT_GEN{0};

// === Detection state ===
// ⛔ sizeof(FName) under CasePreservingName is 0xC, NOT 0x10: three int32
// (ComparisonIndex, Number, DisplayIndex), alignof 4, and `class FName` carries no
// alignas -- there is NO trailing pad inside FName. 0x10 is the UObject NamePrivate->Outer
// SLOT, which is wide only because OuterPrivate is an 8-aligned pointer.
//   SLOT (0x10)   : UOBJECT_OUTER, UFIELD_NEXT, a TPair<FName, 8-aligned-T> value offset.
//   sizeof (0xC)  : packed FName[] strides, stepping to an adjacent FName, FScriptDelegate,
//                   and anything compared against an engine-reported ElementSize.
// ⚠ Member ORDER also moves and is a separate axis: Number is at +4 from UE 5.1, but at +8
// on a CasePreserving build of UE <= 5.0 / UE4 (DisplayIndex comes second there).
inline bool bCasePreservingName  = false;

// [UPROP-SUBCLASS-SLOT] The start for a reader that does not go through the family: the one Genau derived, else the
// version's. The version formula on its own is wrong on a layout whose version is misdetected: a 4.11-4.17 title
// relabelled 422 would read 0x7C where Genau puts the family at the layout's 0x78, and a class-valued member would
// lose its MetaClass, a UFunction parameter its struct / class.
inline int UPropertySubclassStart(unsigned ueVersion) {
    return UPROPERTY_SUBCLASS_START > 0
        ? UPROPERTY_SUBCLASS_START
        : UPropertySubclassStartFor(UPROPERTY_OFFSET, ueVersion, bCasePreservingName);
}

// ⭐ ASK THE QUESTION BY NAME. Both answers are spelled `bCasePreservingName ? … : 0x08`, and a
// reader cannot tell from the expression which question it is answering, so a copied ternary
// easily answers the wrong one. Prefer these over the literal, always.
//
// ⚠ A wrong answer stays invisible on any title that is not case-preserving:
// `bCasePreservingName` is set by `DetectCasePreservingName` (Genau.cpp, inside a live 20-object
// vote), and no config/preset/UI can force it true.
inline int SizeofFName() {          // packed FName[] strides, stepping to an adjacent FName,
    // [VND583-07] The engine's own size when Ubel has measured it (FNAME_SIZE_MEASURED), and
    // only while it still fits this build's family -- a re-detection that flips bCasePreservingName
    // must not keep a size measured under the other answer.
    const int measured = FNAME_SIZE_MEASURED.load(std::memory_order_acquire);
    if (measured && IsFNameSizeFor(measured, bCasePreservingName)) return measured;
    return bCasePreservingName      // FScriptDelegate, anything vs an engine ElementSize.
        ? 0x0C : 0x08;              // three int32, alignof 4, NO trailing pad.
}
// [VND583-07] Where an FName's DisplayIndex sits: the entry with the name's own capitals, which is what the engine's
// ToString prints. -1 on a build without one. A 4-byte Number moved out of the FName leaves the two indices side by side.
constexpr int FNameDisplayOffsetFor(bool casePreserving, int fnameSize, int numberOffset) {
    if (!casePreserving) return -1;
    return fnameSize == 8 || numberOffset == 8 ? 4 : 8;
}
inline int FNameDisplayOffset() { return FNameDisplayOffsetFor(bCasePreservingName, SizeofFName(), FNAME_NUMBER); }
inline int FNameSlotIn8Aligned() {  // UOBJECT_OUTER, UFIELD_NEXT, a TPair<FName, 8-aligned-T>
    return bCasePreservingName      // value offset -- the FName is PADDED by what follows it.
        ? 0x10 : 0x08;
}

// ⛔ UE 5.3+ MOVED EVERY DELEGATE PAYLOAD, AND ONLY IN A CHECKED BUILD.
// `TScriptDelegate` / `TMulticastScriptDelegate` gained a base class,
// `TDelegateAccessHandlerBase<ThreadSafetyMode>` (Delegates/DelegateAccessHandler.h). With
// DO_CHECK on -- Debug, Development, DebugGame -- that base holds one
// `FMRSWRecursiveAccessDetector`, whose only member is a `std::atomic<uint64>`, so the payload
// starts EIGHT BYTES LATE. With DO_CHECK off (Test/Shipping) the base is the empty
// `FNotThreadSafeNotCheckedDelegateMode` specialization and EBO applies.
//
//   Shipping / Test / UE <= 5.2 : FMulticastScriptDelegate { TArray InvocationList  @ +0x00 }
//   Development / Debug (5.3+)  : FMulticastScriptDelegate { atomic State           @ +0x00,
//                                                            TArray InvocationList  @ +0x08 }
//
// Read at the pad-free offsets, a padded multicast shows `Data=0` and a Num that is the LOW
// HALF OF DATA, which is the fingerprint to recognise this by. 4.27 has no base class at all,
// so the pre-5.3 constants hold there.
//
// ⚠ TWO TYPES, ONE SPELLING. A multicast's invocation-list ELEMENTS are
// `TScriptDelegate<FNotThreadSafeNotCheckedDelegateMode>` -- that base specialization is empty
// in EVERY configuration, so list elements are NEVER padded and `8 + SizeofFName()` stays
// right. A STANDALONE `FScriptDelegate` (what a `DelegateProperty` stores) is
// `TScriptDelegate<FNotThreadSafeDelegateMode>` and IS padded. Our comments call both
// "FScriptDelegate"; ask which one before reusing a stride.
//
// ⚠ Same shape as bCasePreservingName above: a real title is usually **Shipping**, the pad-free
// side, so a padded-side defect shows only on a Development / Debug build, such as our own fixture.
constexpr int32_t kDelegateDetectorPad = 0x08;

/// The pad implied by the ENGINE's own ElementSize for a delegate-family property.
///
/// `baseSize` is what the payload measures without the detector: 0x10 for
/// `FMulticastScriptDelegate` (a bare TArray header, independent of FName width), or
/// `8 + SizeofFName()` for a standalone `FScriptDelegate`.
///
/// ⭐ Authoritative, and it needs no version or configuration test: UE sets ElementSize from
/// `sizeof(TCppType)` (`UnrealType.h`, `TProperty::SetElementSize`), so the number already
/// answers "how big is this in THIS build". `FDelegateProperty` is
/// `TProperty<FScriptDelegate, FProperty>` and `FMulticastInlineDelegateProperty` is
/// `TProperty_MulticastDelegate<FMulticastScriptDelegate>`.
///
/// Returns **-1** when the size matches neither candidate. Callers must then report that they
/// could not read the field -- picking one would be a claim without evidence.
///
/// ⚠ The padded size is NOT `baseSize + 8` for every base: the detector is a
/// `std::atomic<uint64>`, so a padded delegate is 8-aligned and its size rounds up. With a
/// 12-byte (case-preserving) FName a standalone FScriptDelegate is 8 + 8 + 12 -> **32**, not 28
/// -- a UE 5.4 editor build's `TScriptDelegate<FNotThreadSafeDelegateMode>` is 0x20 --
/// and with a 4-byte FName 8 + 8 + 4 -> 24. The unpadded struct is alignof 4, so it stays
/// `baseSize`. An array of these steps by the engine's ElementSize, never by base + pad.
constexpr int32_t DelegatePaddedSize(int32_t baseSize) {
    return (baseSize + kDelegateDetectorPad + 7) & ~7;
}
inline int32_t DelegatePadFromElementSize(int32_t elementSize, int32_t baseSize) {
    if (baseSize <= 0) return -1;
    if (elementSize == baseSize) return 0;
    if (elementSize == DelegatePaddedSize(baseSize)) return kDelegateDetectorPad;
    return -1;
}
/// [D4B-DELEGATEPAD-2026-09-09] The hex a delegate value's row shows: all `size` bytes from the address the row names,
/// with a space where a checked build's access detector ends. A payload-only hex would leave the row's address and size
/// describing bytes its hex does not hold, and never show the detector -- the first thing to look at when a delegate
/// reads oddly. Shipping (pad 0) is the bare dump. `bytes == nullptr` is an unread value: the same
/// shape in '?'.
inline std::string DelegateHex(const uint8_t* bytes, int32_t size, int32_t pad) {
    static constexpr char kDigits[] = "0123456789ABCDEF";
    std::string hex;
    if (size <= 0) return hex;
    hex.reserve(static_cast<size_t>(size) * 2 + 1);
    for (int32_t i = 0; i < size; ++i) {
        if (i == pad && pad > 0) hex += ' ';
        if (bytes) { hex += kDigits[bytes[i] >> 4]; hex += kDigits[bytes[i] & 0x0F]; }
        else       hex += "??";
    }
    return hex;
}
inline bool bUseFProperty        = true;   // true = FField/FProperty (UE4.25+), false = UProperty (UE4 <4.25)
inline bool bTaggedFFieldVariant = false;  // UE5.3+: FFieldVariant is 0x08 tagged ptr (LSB=1 → UObject)
// TWO flags, deliberately: a run that logs "Offset validation failed — using default
// offsets" must not also report "validated=yes", or a user reading the honest-looking
// summary has no way to know the walker is about to be useless.
//
//   bOffsetsProbeRan   — "detection executed and DynOff is settled" (success OR give-up)
//   bOffsetsValidated  — "the values were actually MEASURED and are trustworthy"
//
// The split is mandatory, not cosmetic: FindGEngineSlot / ResolveGEngineDeferred gate on
// the flag purely to order themselves AFTER offset detection, and &GEngine can resolve on a
// run whose offset probe gave up. Those gates therefore take bOffsetsProbeRan — the strict
// flag would silently lose &GEngine on exactly the builds this split exists to expose.
//
// Both are atomic with release/acquire ordering: the release-store after writing all
// DynOff values fences the preceding non-atomic writes, so any thread that acquire-loads
// either flag and sees 'true' also sees the values.
inline std::atomic<bool> bOffsetsProbeRan{false};
inline std::atomic<bool> bOffsetsValidated{false};

// Why the probe fell back to defaults, for the summary and the pipe. String literals
// only — never a heap string, so there is no lifetime question across threads.
inline const char* g_offsetsFallbackReason = "";

// [W5-OFFSETS-UNMEASURED] UE5_Shutdown forgets the verdict: a later init re-derives it, and until then nothing may read
// a PREVIOUS run's "validated".
inline void ResetOffsetsVerdict() {
    bOffsetsValidated.store(false, std::memory_order_release);
    bOffsetsProbeRan.store(false, std::memory_order_release);
    g_offsetsFallbackReason = "";
}

// [W5-OFFSETS-UNMEASURED] The reason UE5_GetOffsetsVerdict reports: "" when the offsets were MEASURED, else why not --
// "probe-not-run" before any detection (even beside a stale reason), else the give-up / unmeasured reason, and never ""
// for an unmeasured run. String literals only, like g_offsetsFallbackReason. Pure, so dll_core_test pins it.
inline const char* OffsetsVerdictReason(bool probeRan, bool validated, const char* reason) {
    if (!probeRan) return "probe-not-run";
    if (validated) return "";
    return (reason && *reason) ? reason : "unmeasured";
}

// Strip the FFieldVariant tag bit (LSB) from a pointer if we're on UE 5.3+.
// On UE 5.3+, FFieldVariant stores type info in the LSB:
//   bit 0 = 0 → FField*, bit 0 = 1 → UObject*
// Applied defensively to FField-related pointer reads to prevent misreads
// if an offset probe lands on a tagged Owner field.
inline uintptr_t StripFFieldTag(uintptr_t ptr) {
    return bTaggedFFieldVariant ? (ptr & ~static_cast<uintptr_t>(1)) : ptr;
}

// Check if a tagged FFieldVariant pointer is a UObject (LSB set).
inline bool IsFFieldVariantUObject(uintptr_t ptr) {
    return bTaggedFFieldVariant && (ptr & 1) != 0;
}

} // namespace DynOff

namespace Grimoire {

// --- Object Array ---
// Oldest engine this dumper can read. UE 4.11 is where FUObjectItem appears (16 bytes:
// Object / ClusterAndFlags / SerialNumber). 4.10 and earlier store raw UObjectBase* at stride 8
// in a TStaticIndirectArrayThreadSafeRead whose chunk table is INLINE — a shape ArrayLayout
// cannot express. Read off Epic's source at tags 4.10.2-release / 4.11.0-release.
constexpr uint32_t MIN_SUPPORTED_UE_VERSION = 411;

// Sentinel UEVersion meaning "POSITIVELY IDENTIFIED as pre-UE4" (Unreal Engine 3 or older),
// as distinct from "detection found nothing, so we are guessing". Fits the existing
// major*100+minor convention so it reads as UE 3.0 and sorts below MIN_SUPPORTED_UE_VERSION —
// which is the whole point: the existing too-old gate fires on it with no new flag to plumb,
// and the value survives the HintCache round-trip for free (a bool computed inside detection
// would be absent on launch 2, because a cache hit skips detection entirely).
//
// A pre-UE4 engine is not "a version we are behind on", it is a DIFFERENT OBJECT MODEL: no
// FUObjectArray, no FUObjectItem, no FNamePool, and UObject::Class / UObject::Name are not at
// the offsets every scan validator hardcodes (a UE3 shipping binary has Outer @+0x40,
// Class @+0x50, vs OFF_UOBJECT_CLASS = 0x10 here). So ValidateCyclicClassChain rejects even a
// CORRECT UE3 GObjects address, and neither a UE-version override nor an Extra Scan can bridge
// it. Skipping the scan and saying so is the only honest answer.
constexpr uint32_t PRE_UE4_SENTINEL_VERSION = 300;

/// The too-old refusal's verdict: a version below the support floor refuses the scan only when it was detected with
/// confidence. A guess, or a user's override, is never refused -- misreading a working game as too old and skipping
/// its scan is far worse than four wasted seconds. Shared so Auto, chosen over an override, cannot hand back a
/// detection the next launch would refuse. [UE-OVERRIDE-HINT-AUTO]
constexpr bool RefusedAsTooOld(uint32_t ueVersion, bool versionDetected, bool lowConfidence, bool userOverride) {
    return ueVersion < MIN_SUPPORTED_UE_VERSION && versionDetected && !lowConfidence && !userOverride;
}

// ─────────────────────────────────────────────────────────────────────────────
// UE version code arithmetic, and where to find a second opinion about it.
//
// ⭐ ONE COPY OF THE ARITHMETIC. `major.minor` -> `major*100 + minor` has more than one reader
// (DetectVersionFromPEResource's fields, CrashReportClient.exe). Two readers of one field, each
// carrying its own copy of the mapping and its own bounds, is the exact shape working-lessons.md
// 1.12 is about — so the mapping and the bounds live here, once.
//
// The bounds are load-bearing, not cosmetic: they are what stops a game's OWN version being read
// as an engine version. A game exe's ProductVersion is often the GAME's (OCTOPATH 1.0, DQ7R 1.1,
// Elliot 1.2, Titan Quest II 63339.64744); every such one outside 4.0-4.27 / 5.0-5.9 is rejected
// here rather than at each call site.
constexpr uint32_t UE_MAX_UE4_MINOR = 27;
constexpr uint32_t UE_MAX_UE5_MINOR = 9;

/// (major, minor) -> our version code, or 0 when the pair cannot be a UE engine version.
inline uint32_t UeVersionCode(uint32_t major, uint32_t minor) {
    if (major == 5 && minor <= UE_MAX_UE5_MINOR) return 500u + minor;
    if (major == 4 && minor <= UE_MAX_UE4_MINOR) return 400u + minor;
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// The engine's own build string, as a second opinion on a reading below the floor [VER-410-GATE]
//
// A reading below MIN_SUPPORTED_UE_VERSION refuses the whole scan, so one VS_FIXEDFILEINFO field is
// not enough evidence for it: a game's own version can read as 4.x. The same
// VERSIONINFO carries a second signal. UBT stamps the ProductVersion STRING as
// `Major.Minor.Patch-Changelist+Branch`, the branch either full, naming the release a second time
// (`++depot+UE4-Releases+4.10`, later `++UE4+Release-4.18`), or simplified (`UE4`); by 4.15 a game
// exe's string can also be branch first, `++UE4+Release-4.15-CL-0`, with no version half at all.
// ⚠ The string is NOT unwritable, so the parser's strictness is what makes it a second signal. The
// version half comes from the engine's Version.h, but the branch is Build.version's BranchName, which a
// licensee edits, and a branch-first string's M.m is the branch's own. Licensee examples:
//     Satisfactory       ++FactoryGame+rel-main-anniversary-2026-CL-502094  (exe and CrashReportClient)
//     Titan Quest II     ++TQ2S+tq2-beta-no-binaries-CL-137244              (its CrashReportClient)
//     Dolls Nest         ++UE4+4.27-Nitro-CL-0                              (exe and CrashReportClient)
// So EngineBuildStringCode demands a `UE<M>` branch AND an M.m that agrees: the version half with a
// full or simplified branch, or a branch-first string's major with its release. A licensee branch reads
// 0, which costs a corroboration, never causes a refusal; loosening the parser to accept one would let
// a single game-authored resource arm the refusal.
// Engine build string examples:
//     IS Defense         4.10.2-0+++depot+UE4-Releases+4.10          (fixed version 4.10.2.0)
//     launcher 4.10.4    4.10.4-2872498+++depot+UE4-Releases+4.10    (UE4Game and CrashReportClient)
//     NEKOPALIVE         4.11.0-0+UE4                                (its CrashReportClient says the same)
//     Extinction         ++UE4+Release-4.15-CL-0
//     launcher 4.18.3    ++UE4+Release-4.18-CL-3832480               (UE4Game)
//                        4.18.3-3832480+++UE4+Release-4.18           (its CrashReportClient)
// The memory needle table cannot stand in for this: it floors at 4.18, so it cannot corroborate a
// genuine 4.0-4.10 title.

namespace BuildStringParse {
// A greedy run of decimal digits, so a number ends at the first non-digit: that boundary is what keeps
// a branch's `+4.1` from reading as 4.10, and lets `4.100` read as 100 for UeVersionCode to reject.
inline bool ReadDecimal(std::string_view s, size_t& pos, uint32_t& out) {
    const size_t start = pos;
    uint64_t v = 0;
    while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') {
        v = v * 10 + static_cast<uint64_t>(s[pos] - '0');
        if (v > 0xFFFFFFFFull) return false;
        ++pos;
    }
    if (pos == start) return false;
    out = static_cast<uint32_t>(v);
    return true;
}
inline bool Consume(std::string_view s, size_t& pos, std::string_view lit) {
    if (pos > s.size() || s.substr(pos, lit.size()) != lit) return false;
    pos += lit.size();
    return true;
}
// `<major>.<minor>` ending exactly at the end of `s`.
inline bool ReadMajorMinorToEnd(std::string_view s, size_t pos, uint32_t& major, uint32_t& minor) {
    return ReadDecimal(s, pos, major) && Consume(s, pos, ".") && ReadDecimal(s, pos, minor)
        && pos == s.size();
}
}  // namespace BuildStringParse

/// The engine version a UBT build string names, as our version code; 0 when the string has none of
/// the shapes above, its branch names another engine major, or a full branch repeats a different
/// major.minor. A bare `4.10.3`, a four-part `4.10.2.0` or a game's `1.0.10897.0` is 0 by design.
inline uint32_t EngineBuildStringCode(std::string_view s) {
    using namespace BuildStringParse;
    size_t pos = 0;
    uint32_t major = 0, minor = 0, branchMajor = 0, unused = 0;

    // Branch first: ++UE<M>+Release-<M>.<m>-CL-<changelist>
    if (Consume(s, pos, "++UE")) {
        if (!ReadDecimal(s, pos, branchMajor) || !Consume(s, pos, "+Release-")
            || !ReadDecimal(s, pos, major) || !Consume(s, pos, ".") || !ReadDecimal(s, pos, minor)
            || !Consume(s, pos, "-CL-") || !ReadDecimal(s, pos, unused) || pos != s.size()
            || branchMajor != major)
            return 0;
        return UeVersionCode(major, minor);
    }

    // Version first: <M>.<m>.<patch>-<changelist>+<branch>
    if (!ReadDecimal(s, pos, major) || !Consume(s, pos, ".") || !ReadDecimal(s, pos, minor)
        || !Consume(s, pos, ".") || !ReadDecimal(s, pos, unused) || !Consume(s, pos, "-")
        || !ReadDecimal(s, pos, unused) || !Consume(s, pos, "+"))
        return 0;
    const uint32_t code = UeVersionCode(major, minor);
    if (!code) return 0;
    const size_t branch = pos;

    // Simplified branch: UE<M>
    if (Consume(s, pos, "UE") && ReadDecimal(s, pos, branchMajor) && pos == s.size())
        return branchMajor == major ? code : 0;

    // Full branch, which names the release again: ++depot+UE<M>-Releases+<M>.<m> or ++UE<M>+Release-<M>.<m>
    for (const auto& [head, tail] : { std::pair<std::string_view, std::string_view>{ "++depot+UE", "-Releases+" },
                                      std::pair<std::string_view, std::string_view>{ "++UE", "+Release-" } }) {
        pos = branch;
        uint32_t relMajor = 0, relMinor = 0;
        if (Consume(s, pos, head) && ReadDecimal(s, pos, branchMajor) && Consume(s, pos, tail)
            && ReadMajorMinorToEnd(s, pos, relMajor, relMinor))
            return branchMajor == major && relMajor == major && relMinor == minor ? code : 0;
    }
    return 0;
}

/// Whether a reading below the support floor is corroborated enough to refuse the scan.
/// `code` is the GAME EXE's reading. `productVersion` is that exe's ProductVersion string, passed
/// only when `code` came from a fixed field -- a code read out of that string cannot corroborate
/// itself. `crcCode` is CrashReportClient's reading: it counts as agreement with the exe, never on
/// its own, so a CrashReportClient beside an exe carrying a game version decides nothing here.
/// At or above the floor the answer is false: nothing there needs corroborating.
inline bool SubFloorReadingCorroborated(uint32_t code, std::string_view productVersion,
                                        uint32_t crcCode) {
    if (code == 0 || code >= MIN_SUPPORTED_UE_VERSION) return false;
    return EngineBuildStringCode(productVersion) == code || crcCode == code;
}

// ─────────────────────────────────────────────────────────────────────────────
// What set_ue_version_override may set [UE-OVERRIDE-411]
//
// The too-old refusal names the override as the way out of a wrong detection, so the override has to
// reach every version this dumper reads: its floor is the support floor. Below it, an override would
// force a scan of an object model nothing here can read (an override is never refused as too old);
// above 5.9 there is no version-code band.

constexpr int UE_VERSION_OVERRIDE_MIN = static_cast<int>(MIN_SUPPORTED_UE_VERSION);
constexpr int UE_VERSION_OVERRIDE_MAX = 500 + static_cast<int>(UE_MAX_UE5_MINOR);

/// Whether set_ue_version_override accepts `version`; 0 clears an override and is always accepted.
inline bool UeVersionOverrideAccepted(int version) {
    return version == 0 || (version >= UE_VERSION_OVERRIDE_MIN && version <= UE_VERSION_OVERRIDE_MAX);
}

// ─────────────────────────────────────────────────────────────────────────────
// CrashReportClient.exe as a version source
//
// ⭐ WHY IT IS WORTH READING: it ships WITH THE ENGINE and is not written by the game team, so
// unlike the game exe its version can never be the GAME's version. A developer has no reason to
// pair game engine A with a crash reporter from engine B.
//
// ⭐ AND IT IS DECISIVE WHERE OUR OWN DETECTION IS WEAKEST, which matters more than the raw hit
// rate: licensee forks (SquareEnix's HD-2D fork, 4.27 forks), where the memory-string tiers
// struggle -- even across the UE4/UE5 boundary -- while the crash reporter names the engine.
//
// ⚠ Many titles ship none, so "absent -> skip" must be a first-class path, not an error.
//
// ⛔ NEVER gate on a FILE HASH against known-official binaries: CrashReportClient is rebuilt as
// part of each game's engine build, so the version string is stock while the bytes are not, and
// such a gate accepts nothing. The oracle at tools/ue-crc-oracle.json is therefore a check on the
// ProductVersion -> code ARITHMETIC (real Epic binaries, 4.11-5.8), never an allow-list.
//
// LAYOUT. A packaged title puts the game exe at <root>/<Project>/Binaries/Win64/Game.exe and the
// engine's own binaries at <root>/Engine/Binaries/Win64/. Rather than assume a fixed depth — which
// breaks on launcher-shim layouts — walk UP from the exe
// and test each ancestor. Win32 is included because older titles ship a 32-bit one (EVERSPACE).
constexpr int CRC_MAX_ANCESTORS = 6;

/// Candidate CrashReportClient.exe paths for a game exe, nearest ancestor first.
/// Pure string work, no filesystem access, so it is unit-testable.
inline std::vector<std::wstring> CrashReportCandidates(const std::wstring& exePath) {
    std::vector<std::wstring> out;
    const std::wstring seps = L"\\/";
    size_t cut = exePath.find_last_of(seps);
    if (cut == std::wstring::npos) return out;
    std::wstring dir = exePath.substr(0, cut);
    for (int i = 0; i < CRC_MAX_ANCESTORS; ++i) {
        if (dir.size() <= 2) break;                 // "D:" or shorter is a drive root, not a tree
        out.push_back(dir + L"\\Engine\\Binaries\\Win64\\CrashReportClient.exe");
        out.push_back(dir + L"\\Engine\\Binaries\\Win32\\CrashReportClient.exe");
        size_t up = dir.find_last_of(seps);
        if (up == std::wstring::npos) break;
        dir = dir.substr(0, up);
    }
    return out;
}

constexpr int OBJECTS_PER_CHUNK        = 64 * 1024;

// Whether an object array of `num` objects can have `chunks` chunks of `perChunk`. The engine adds a chunk for the first
// object that needs it (FChunkedFixedUObjectArray::ExpandChunksToIndex), so 0x10000 objects fill one chunk, and between
// its adding the chunk and counting the object there are two.
constexpr bool ChunksMatchCount(int32_t num, int32_t chunks, int32_t perChunk) {
    return chunks == num / perChunk + 1 || (num > 0 && chunks == (num - 1) / perChunk + 1);
}

// --- FNamePool ---
constexpr int FNAME_CHUNK_SIZE         = 0x20000;  // 128 KB per chunk
constexpr int FNAME_STRIDE             = 2;         // Alignment stride

// --- Teleport (Wirbel) — docs/teleport-spec.md ---
constexpr int    TELEPORT_SLOTS           = 3;       // marker slots
constexpr double TELEPORT_DEFAULT_ZOFFSET = 100.0;   // ≈ capsule half height + margin
constexpr double TELEPORT_TRACE_DIST      = 100000.0;// screen-center ray length (1 km)
constexpr int    TELEPORT_MAPNAME_CAP     = 128;     // marker map-name buffer size

// --- GodMode (Solitar) — docs/godmode-spec.md ---
constexpr int    PROTECT_REASSERT_MS      = 300;     // re-assert worker tick (write-on-drift)

// --- Movement tuning (Laufen) — Super Jump / Gravity / Move Speed ---
constexpr int    MOVE_REASSERT_MS         = 250;     // re-assert worker tick (write-on-drift)
constexpr double MOVE_MULT_MIN            = 0.1;     // 10%  — UI slider floor
constexpr double MOVE_MULT_MAX            = 10.0;    // 1000% — UI slider ceiling

// --- Time dilation (Hemmung) — global slow-mo / freeze-time / speed-up ---
constexpr int    TIME_REASSERT_MS         = 250;     // re-assert worker tick (write-on-drift)
// [FINDINSTANCE-INTERNAL-SUBSTRING-FALLBACKS] The world-dilation fallback's AWorldSettings walk: base class and cap.
constexpr const char* TIME_WORLDSETTINGS_CLASS    = "WorldSettings";
constexpr int         TIME_WORLDSETTINGS_SCAN_MAX = 64;
constexpr double TIME_DILATION_MIN        = 0.0;     // 0 = frozen (near-freeze if the game NaNs on exact 0)
constexpr double TIME_DILATION_MAX        = 100.0;   // 100x — DLL safety clamp (UI ceilings are lower: world 3x, pawn 10x)

// --- Force-field hold (Solide) — Property Search "Force" + stealth-meter zero ---
constexpr int    SOLIDE_REASSERT_MS       = 300;     // re-assert worker tick (write-on-drift)
constexpr int    SOLIDE_MAX_INSTANCES     = 256;     // per-job pool cap (bounded FindInstancesByClass)

// --- Fly (Dunste) — no-gravity 3D flight ---
constexpr int     FLY_TICK_MS            = 16;       // fly worker tick (~60 Hz)
constexpr double  FLY_SPEED_MIN          = 50.0;     // uu/s — UI slider floor
constexpr double  FLY_SPEED_MAX          = 20000.0;  // uu/s — UI slider ceiling
constexpr double  FLY_SPEED_DEFAULT      = 1200.0;   // uu/s (~2× default walk speed)
constexpr double  FLY_TURN_DEG_PER_S     = 120.0;    // yaw rate for the turn keys (deg/s)
constexpr uint8_t MOVE_NONE              = 0;        // EMovementMode::MOVE_None: DisableMovement, no physics at all
constexpr uint8_t MOVE_WALKING           = 1;        // EMovementMode::MOVE_Walking; the engine makes it Falling in the air
constexpr uint8_t MOVE_FLYING            = 5;        // EMovementMode::MOVE_Flying (UE4/UE5 stable)

// --- See-through occluders (Schlacht) ---
constexpr int     SCHLACHT_TICK_MS       = 100;      // occluder worker tick (~10 Hz — hiding actors doesn't need 60 Hz)
constexpr uint8_t SCHLACHT_TRACE_CHANNEL = 0;        // ETraceTypeQuery index (0 = TraceTypeQuery1 == Visibility on stock projects)
constexpr double  SCHLACHT_TRACE_DIST    = 100000.0; // uu — camera-forward ray length (LineTraceSingle returns the NEAREST hit)
constexpr double  SCHLACHT_TRACE_STEP    = 2.0;      // uu — advance the ray start just past each hit surface (pierce loop)
constexpr int     SCHLACHT_PIERCE_DEFAULT = 1;       // hide this many nearest occluders by default
constexpr int     SCHLACHT_PIERCE_MAX     = 10;      // UI/clamp ceiling for the pierce depth
constexpr int     SCHLACHT_MAX_EXTRA_ITERS = 16;     // extra trace iterations beyond pierceN (skipped Pawns / dupes)
// The producer probe asks these CLASSES, found by full path -- never a class guessed from an instance: a class-name
// substring can answer "Actor" with Default__ActorChannel. [SEETHRU-PROBE-SUBSTRING]
constexpr const char* SCHLACHT_ACTOR_CLASS_PATH = "/Script/Engine.Actor";                // declares SetActorHiddenInGame
constexpr const char* SCHLACHT_KSL_CLASS_PATH   = "/Script/Engine.KismetSystemLibrary";  // declares LineTraceSingle
// [FINDINSTANCE-INTERNAL-SUBSTRING-FALLBACKS] The version ladder's CharacterMovementComponent rung reads the engine class.
constexpr const char* VERSION_CMC_CLASS_PATH    = "/Script/Engine.CharacterMovementComponent";
} // namespace Grimoire

// ============================================================
// Host-process identification
// ============================================================

/// True when `exeLeafName` is a Cheat Engine executable. Cheat Engine is NEVER a scan
/// target: if our DLL is loaded into it (as a not-yet-enabled plugin, or injected by
/// hand) the auto-start path must refuse rather than AOB-scan CE and open the game pipe
/// inside it.
///
/// **A PREFIX test on purpose.** CE ships several CPU-feature variants of its executable
/// (e.g. **`cheatengine-x86_64-SSE4-AVX2.exe`**, which an exact-name list of
/// `cheatengine-x86_64.exe` / `cheatengine-i386.exe` misses) and can add more; what is
/// stable is the stem. Matching the stem also covers `cheatengine-i386.exe`,
/// `cheatengine-x86_64.exe` and any future `-AVX512`-style suffix without another edit.
///
/// Case-insensitive (Windows filenames are). Deliberately NOT a substring search: a game
/// legitimately called e.g. `MyCheatEngineClone.exe` must not be refused, so the match is
/// anchored at the start.
inline bool IsCheatEngineExeName(const wchar_t* exeLeafName) {
    if (!exeLeafName || !*exeLeafName) return false;
    // "cheatengine-*.exe" — every shipped variant of the main executable.
    if (_wcsnicmp(exeLeafName, L"cheatengine", 11) == 0) return true;
    // The installer's launcher shim, which has a space and no suffix.
    if (_wcsicmp(exeLeafName, L"Cheat Engine.exe") == 0) return true;
    return false;
}

/// May this DLL create BACKGROUND THREADS in the given host process?
///
/// Takes the full host-executable path (what `GetModuleFileNameW(nullptr, …)` returns) and
/// answers the one question `DllMain` has to settle *before* any thread exists, taking
/// exactly the value Windows hands us.
///
/// **False for Cheat Engine, and only for Cheat Engine.** CE loads a plugin DLL and then
/// unloads it — `Settings → Plugins → Add` does LoadLibrary → `CEPlugin_GetVersion` →
/// FreeLibrary, and every CE exit unloads every plugin before writing its settings. A
/// thread of ours still running in that image executes unmapped memory and takes CE down.
/// `DLL_PROCESS_DETACH` cannot save us. It *can* tell the two cases apart — `lpReserved`
/// is NULL for a FreeLibrary unload and non-NULL for process exit — but that changes
/// nothing: DETACH runs under the loader lock, so joining our threads there deadlocks,
/// and returning without joining leaves them in an image about to be unmapped.
///
/// **Fails OPEN.** An empty or unreadable host path returns `true`, treating it as a
/// non-CE host rather than silently disabling the DLL on a path we failed to read.
inline bool HostAllowsBackgroundThreads(const wchar_t* hostExePath) {
    if (!hostExePath || !*hostExePath) return true;
    // Take the last separator of EITHER kind — a path can arrive with '/' on Windows.
    const wchar_t* back = wcsrchr(hostExePath, L'\\');
    const wchar_t* fwd  = wcsrchr(hostExePath, L'/');
    const wchar_t* sep  = (fwd && (!back || fwd > back)) ? fwd : back;
    const wchar_t* leaf = sep ? sep + 1 : hostExePath;
    return !IsCheatEngineExeName(leaf);
}

namespace Grimoire {

// Every re-assert worker sleeps its period in slices of this, so StopWorker()'s join
// waits at most one slice rather than a whole period. Keep it well under the
// shortest period (PROTECT/MOVE/TIME/SOLIDE) —
// a slice longer than a period would turn the sliced sleep into a single long one.
constexpr int     WORKER_SLEEP_SLICE_MS = 25;
// How long after it began a shutdown still waits for a running init or apply_rescan, which moves the object array and the offsets
// a restore resolves with. Most of their loops end early under the shutdown flag; one that does not must not hold a
// Cheat Engine Disable up.
constexpr int     SHUTDOWN_SETTLE_WAIT_MS = 1000;

// Deferred-restore poll: a disable while the game thread is paused cannot undo what
// the feature did, so a short-lived worker waits for the thread to come back and
// restores then. The tick is slow (this is a "has the user clicked back into the game
// yet" poll, not a trace loop); the bound stops a thread outliving everything if they
// never return — realistically the game is closed by then, which makes the leftover
// moot anyway. Shared by Schlacht (un-hide occluders) and Dunste (re-enable the pawn's
// collision) — same poll, same reason, so deliberately NOT per-module constants.
constexpr int     PENDING_RESTORE_TICK_MS = 250;
constexpr int     PENDING_RESTORE_MAX_MS  = 5 * 60 * 1000;   // 5 minutes

} // namespace Grimoire
