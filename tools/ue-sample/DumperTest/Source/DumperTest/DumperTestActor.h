// ============================================================
// DumperTestActor — the property zoo UE5CEDumper is verified against.
//
// WHY THIS EXISTS. Half of docs/verification-register.md is
// blocked not on effort but on FINDING A GAME that happens to contain the right
// UPROPERTY. `TSet`/`TMap` scanning has been ⬜ since build 927, `TOptional`
// since 942, the NumericAll byte family since 796 — every one of them reads
// "needs a live game with such UPROPERTYs". This actor IS that game, and unlike
// a commercial title it is free, repeatable, and its expected values are written
// down.
//
// EVERY CJK LITERAL IS A \uXXXX ESCAPE, ON PURPOSE. A .cpp saved without a
// UTF-8 BOM is re-interpreted by MSVC through the system code page, which would
// silently corrupt exactly the strings B28 is about — the test would then be
// measuring the compiler, not the dumper. Escapes are encoding-proof. The glyphs
// are in the trailing comment so the file still reads.
//
// B28's trigger, restated so the literals below are checkable: an FText whose
// character count is EVEN and which contains a character whose LOW byte is 0x00
// (一 U+4E00, 最 U+6700, 言 U+8A00, 退 U+9000). In UTF-16LE such a character is
// stored `00 4E` — a NUL at an even byte offset, which is what a UTF-8/ASCII
// reader trips over.
// ============================================================
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"   // UDumperTestStealthComponent (L58)
// Soft/lazy object pointers are NOT in CoreMinimal — include them explicitly rather than
// relying on a transitive path, which is exactly the kind of thing an engine upgrade removes.
#include "UObject/SoftObjectPtr.h"
#include "UObject/LazyObjectPtr.h"
#include "Engine/StaticMesh.h"      // the soft-pointer target type
#include "DumperTestTypes.h"
#include "DumperTestActor.generated.h"

/// A plain UObject (not an Actor) owned by ADumperTestActor.
///
/// Three jobs: (1) give Related Objects a genuine owned sub-object edge to
/// follow, (2) give "Locate in GWorld" a target that is only reachable THROUGH
/// an object pointer rather than through the level's actor list, and (3) give
/// Solide's force-ObjectProperty-to-null a strong pointer it is allowed to null
/// (weak/soft/lazy are refused by design).
/// D3's element type. A `TArray` of THIS produces an `ArrayProperty` whose inner is a
/// `MulticastInlineDelegateProperty`, which is the one array shape this whole fixture was
/// missing -- `Ubel::ReadMulticastDelegateArrayElements` had no host, so its unread arm
/// could only be reached by a synthetic in-process TArray.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDumperTestPingSignature, int32, Ping);

/// D4b's unicast half. A UPROPERTY of THIS type is a `DelegateProperty`, whose storage is a
/// STANDALONE `FScriptDelegate` -- `TScriptDelegate<FNotThreadSafeDelegateMode>`, which DOES
/// carry UE 5.3+'s 8-byte access detector in a checked build. That makes it a different
/// layout from a multicast's invocation-list elements, which are the never-padded
/// `...NotChecked...` variant despite both being called "FScriptDelegate" in our comments.
/// Added 2026-09-09 because the whole fixture had no `DelegateProperty` at all, so Ubel's
/// single-delegate reader had never been exercised against a padded build.
DECLARE_DYNAMIC_DELEGATE_OneParam(FDumperTestUnicastSignature, int32, Value);

UCLASS()
class DUMPERTEST_API UDumperTestPayload : public UObject
{
	GENERATED_BODY()

public:
	/// 統一言語 — even (4), contains U+4E00 and U+8A00. The B28 trigger, on a
	/// non-Actor UObject, because ReadFTextString does not care what owns it.
	UPROPERTY() FText   PayloadText;
	UPROPERTY() FString PayloadString;
	UPROPERTY() int32   PayloadValue = 0;

	void Populate();
};

/// ---------------------------------------------------------------------------
/// THE SPAWNER FAMILY — objects that appear and disappear ON DEMAND.
///
/// Everything already in this file MUTATES A FIELD on an object that exists for
/// the life of the level. Several verification rows need the other thing: objects
/// being CREATED and DESTROYED while the dumper watches. There is no way to ask a
/// commercial game to do that on cue, which is why those rows sat unrunnable.
///
/// The three classes below are a DISCRIMINATING SET, not three samples:
///   Holder  is the base.
///   Child   DERIVES from Holder and its name does NOT start with "Holder".
///   Decoy   does NOT derive from Holder but its NAME CONTAINS "DumperTestHolder".
/// A feature that claims to act on "a class and its subclasses" must hold Child and
/// must NOT hold Decoy. A substring match on the class name gets that exactly
/// backwards, and until now nothing in the tree could tell the two apart — which is
/// why Solide's derivation test has never actually been falsifiable here.
/// ---------------------------------------------------------------------------

/// Spawned in bulk by ADumperTestActor::Spawn_Holders.
UCLASS()
class DUMPERTEST_API ADumperTestHolder : public AActor
{
	GENERATED_BODY()

public:
	/// ⚠ DISTINCT PER INSTANCE (1000 + index), never a shared constant. A
	/// force-a-field-across-every-instance feature has to restore each instance's
	/// OWN prior value; if every instance started at the same number, restoring the
	/// wrong one to all of them is invisible. That defect shape is Solide L4.
	UPROPERTY() float HolderValue = 0.f;

	/// The bool lane of the same test (Solide reuses Solitar's bit writer for these).
	UPROPERTY() bool  bHolderFlag = false;

	/// Its own index, so a walker's report can be checked against ground truth
	/// instead of against another reading from the same walker.
	UPROPERTY() int32 HolderIndex = 0;

	/// ⭐ The Class Pivot GROUPING subject, and the reason it is a nested struct rather than a
	/// float: ADumperTestActor has only 2 instances, so pivoting on it can only ever produce 1 or
	/// 2 groups — enough to prove a key is APPLIED, not enough to prove grouping is USEFUL.
	/// Spawn_Holders makes 300 of these and seeds CurrentValue into a small number of BUCKETS
	/// (see the seeding in Spawn_Holders), so a pivot has many instances landing in few groups —
	/// which is the shape "Suggest Targets" is supposed to surface.
	UPROPERTY() FDumperTestAttribute HolderHealth;
};

/// DERIVES from the base. A "holds subclasses too" claim MUST include this.
/// Deliberately not named `...HolderChild` first-token-wise — the point is that it
/// is reachable by DERIVATION and not by any string test on the base's name.
UCLASS()
class DUMPERTEST_API ADumperTestDerivedHolder : public ADumperTestHolder
{
	GENERATED_BODY()
};

/// Does NOT derive from ADumperTestHolder, but its class name CONTAINS
/// "DumperTestHolder" as a substring. A "holds subclasses too" claim MUST EXCLUDE
/// this. This is the negative half of the pair and the reason the pair exists.
UCLASS()
class DUMPERTEST_API ADumperTestHolderDecoy : public AActor
{
	GENERATED_BODY()

public:
	/// Same field NAME as the base's, so a match on the field rather than on the
	/// class cannot pass by accident either.
	UPROPERTY() float HolderValue = 0.f;
};

/// A UObject class with ZERO live instances until Spawn_LateInstance is called,
/// and no subclasses at all. That combination is the fixture AA12/AA13 step 3 needs:
/// "a legitimately empty result must NOT be reported as success". The previous
/// attempt picked NiagaraComponent, which turned out to have two live instances, so
/// the empty case was never actually exercised.
UCLASS()
class DUMPERTEST_API UDumperTestLateSpawn : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 LateValue = 0;
};

/// A second payload shape, allocated in alternation with UDumperTestPayload by
/// Spawn_RecycleChurn so a freed GObjects slot gets refilled by a DIFFERENT class.
/// ⚠ Same-class reuse does not test the identity guard at all: the stale pointer
/// still resolves to the same class and reads plausibly. Foreign-class slot reuse
/// is the whole defect.
UCLASS()
class DUMPERTEST_API UDumperTestPayloadB : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 BValue  = 0;
	UPROPERTY() float BScalar = 0.f;
};

/// ⭐ L58 step 1's host (`[A4-STEALTH-PRIME]`): a STEALTH METER the dumper can auto-find.
///
/// `Solide::FindStealthMeter` looks only at the LOCAL PAWN and its related objects
/// (`Aura::GetRelatedObjects`: owned components and sub-objects), and only at reflected
/// floats whose name `MatchStealthField` scores above zero (stealth / detect / visib / ...,
/// minus max / min / time / rate / ...). The stock Third-Person pawn has none, so on this
/// fixture "Detect" could only ever answer *Not found* -- and the row's Detect → Hold @0 →
/// restart-the-UI arm was unreachable (survey 2026-09-22).
///
/// The pawn class is template code this mirror deliberately does not carry, so the meter
/// arrives as a COMPONENT: `ADumperTestActor::Tick` attaches one to the player pawn the first
/// frame a pawn exists, and registers it as an instance component so it is reachable through
/// the pawn's reflected `InstanceComponents`.
UCLASS()
class DUMPERTEST_API UDumperTestStealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDumperTestStealthComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

	/// The meter. The GAME rewrites it every frame -- it climbs from 0 to 1 over ten seconds
	/// and wraps -- so a Hold @0 is a real contest with a live writer, not a write to a field
	/// nothing else touches. The name carries two scorer keywords (stealth, detect) and none
	/// of the excluded ones.
	UPROPERTY(VisibleAnywhere, Category = "DumperTest|Stealth")
	float StealthDetection = 0.0f;

	/// Frames on which the game wrote the meter. Proves the writer is alive while a Hold runs:
	/// a frozen count would mean the hold is winning only because nobody else writes.
	UPROPERTY(VisibleAnywhere, Category = "DumperTest|Stealth")
	int32 StealthWrites = 0;
};

/// ⭐ L48 step 1's host (`[P1-SPARSEDELEGATE-REFS]`): an object bound ONLY through a sparse
/// delegate of ANOTHER object.
///
/// The fixture's only sparse binding used to be D4's, which binds `OnActorHit` to the actor
/// ITSELF -- and Find References suppresses exactly that case (owner == target), so the
/// row's "the binding is listed" half could not be observed on any available host.
///
/// ⚠ Three choices that each matter:
///  * a plain UObject in the TRANSIENT PACKAGE, not an actor: an actor is also held by its
///    level's Actors array, and then "bound only through a sparse delegate" is false;
///  * kept alive by AddToRoot, NOT by a UPROPERTY on the fixture: a reflected pointer would
///    be a second reference and Find Refs would list it first;
///  * bound to `OnActorBeginOverlap`, NOT `OnActorHit`: D4's `OnActorHit` row reads
///    "(1 sparse binding)" in records other rows already made, and a second binding there
///    would silently change them.
UCLASS()
class DUMPERTEST_API UDumperTestSparseListener : public UObject
{
	GENERATED_BODY()

public:
	/// ⚠ Deliberately EMPTY, for D4_OnActorHitProbe's reason: it exists to be BOUND.
	UFUNCTION()
	void OnPeerBeginOverlap(AActor* OverlappedActor, AActor* OtherActor);
};

/// [R7-S11] A container NESTED in a struct field: the Instance Finder's CE XML export resolves it at the Array
/// Limit through the struct, and its truncation / clipping notice must see it. Filled by S11_SetNestedBag.
USTRUCT()
struct FDumperTestNestedBag
{
	GENERATED_BODY()

	UPROPERTY() TMap<int32, int32> PairsA;
	UPROPERTY() TMap<int32, int32> PairsB;
};

/// [VND584-01] A struct parameter holding a soft member: the invoke dialog writes a struct's sub-fields through the
/// same 8-byte arm as a top-level parameter, so the picked object's ADDRESS landed in Icon. See Vnd584_EchoSoftSpec.
USTRUCT()
struct FDumperTestSoftSpec
{
	GENERATED_BODY()

	UPROPERTY() int32 Count = 0;
	UPROPERTY() TSoftObjectPtr<UObject> Icon;
};

/// [VND584-04] A native interface with a BlueprintCallable function. ADumperTestIfaceActor implements it in C++ and
/// does NOT redeclare the function as a UFUNCTION, so it lives only on UDumperTestIface: a by-name lookup has to read
/// the class's implemented interfaces (UClass::Interfaces) to find it, as UClass::FindFunctionByName does.
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UDumperTestIface : public UInterface
{
	GENERATED_BODY()
};

class IDumperTestIface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "DumperTest|VND584")
	virtual int32 Vnd584_IfaceMagic() const { return 0; }
};

/// [VND584-04] Implements IDumperTestIface natively, so its FImplementedInterface has a non-zero PointerOffset and a
/// TScriptInterface to it needs that offset in its InterfacePointer. A separate class, so ADumperTestActor's own field
/// offsets do not move. Spawned by ADumperTestActor::BeginPlay.
UCLASS()
class DUMPERTEST_API ADumperTestIfaceActor : public AActor, public IDumperTestIface
{
	GENERATED_BODY()

public:
	virtual int32 Vnd584_IfaceMagic() const override { return 584; }
};

UCLASS()
class DUMPERTEST_API ADumperTestActor : public AActor
{
	GENERATED_BODY()

public:
	ADumperTestActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ========================================================
	// B28 — FText. The whole reason this project exists.
	// Expected: every one of these renders as CJK in Live Walker / Property
	// Search. FAIL is short ASCII punctuation soup (`,{1`, `-N?e`).
	// ========================================================

	/// 統一 — 2 chars (EVEN), one U+xx00 (一). Primary trigger.
	UPROPERTY() FText Text_Even2_OneNull;

	/// 一言 — 2 chars (EVEN), BOTH chars are U+xx00. Strongest trigger: the
	/// UTF-16LE bytes are `00 4E 00 8A`, i.e. NUL at offsets 0 and 2.
	UPROPERTY() FText Text_Even2_TwoNull;

	/// 統一言語 — 4 chars (EVEN), two U+xx00. Longer even case.
	UPROPERTY() FText Text_Even4_TwoNull;

	/// 走一步 — 3 chars (ODD), exactly one U+xx00 (一). CONTROL: odd length must render
	/// correctly both before and after the fix; if only this one works, the
	/// length parity is still being used as an encoding signal.
	UPROPERTY() FText Text_Odd3_OneNull;

	/// 日本語テスト — 6 chars (EVEN), NO U+xx00 anywhere. CONTROL: even length
	/// alone must not trigger anything.
	UPROPERTY() FText Text_Even6_NoNull;

	/// Pure ASCII. CONTROL for the other direction — a fix that swings to
	/// "always UTF-16" breaks this one.
	UPROPERTY() FText Text_Ascii;

	/// NSLOCTEXT, so this FText carries a DIFFERENT FTextHistory than the
	/// FromString ones above. Same glyphs as Text_Even4_TwoNull: if the two
	/// disagree, the bug is in history traversal, not in decoding.
	UPROPERTY() FText Text_Localized;

	/// Empty FText — the null/empty display-string path.
	UPROPERTY() FText Text_Empty;

	// ========================================================
	// FString mirrors of the same strings. These went through the UTF-16-only
	// reader and NEVER had B28, so they are the control group: if an FString
	// here is wrong too, the problem is not B28 and the FText result means
	// nothing.
	// ========================================================
	UPROPERTY() FString Str_Even2_OneNull;
	UPROPERTY() FString Str_Even4_TwoNull;
	UPROPERTY() FString Str_Odd3_OneNull;
	UPROPERTY() FString Str_Even6_NoNull;

	/// FName holding CJK — the FNamePool path (Serie), which is neither of the
	/// two above.
	UPROPERTY() FName Name_Cjk;

	// ========================================================
	// Value Search containers — ⬜ since builds 796 / 927 / 942 purely for want
	// of a game containing them.
	// ========================================================

	/// V1a. Expect rows rendered as `Set[idx]`. Scan 4242.
	UPROPERTY() TSet<int32> Set_Int;

	/// V1a. Expect `Map.Key[idx]` / `Map.Value[idx]`. Scan 222.
	UPROPERTY() TMap<FName, int32> Map_NameToInt;

	/// V1a, non-FName key so the key type is not the only shape tested.
	UPROPERTY() TMap<int32, float> Map_IntToFloat;

	UPROPERTY() TArray<int32> Arr_Int;

	/// The struct-element container the opt-in deep descent walks.
	UPROPERTY() TArray<FDumperTestStat> Arr_Struct;

	// ========================================================
	// Audit #5 cluster ① — container GEOMETRY witnesses (2026-08-14).
	//
	// EVERY container above is blind to the stride/offset defects M1/M2/M3/A2:
	// Map_NameToInt and Map_IntToFloat both have 4-aligned pairs (stride 20 and 16
	// before AND after the fix), TSet is unaffected by design, and TArray is not a
	// sparse container at all. That is the same blind spot dll_helpers_test had —
	// everything happened to land on a multiple of 8, so nothing discriminated.
	// Each property below is chosen for the specific arithmetic it exposes.
	// ========================================================

	/// M1. pairAlign 8, unpadded pair 12 → stride **24**; the broken build strides
	/// **20**, so every element after index 0 reads from its predecessor's tail.
	/// int64 key rather than UObject* so no GC/lifetime variable enters the test.
	UPROPERTY() TMap<int64, int32> Map_I64ToI32;

	/// M1, second witness with DIFFERENT arithmetic: unpadded pair 20 → stride
	/// **32** (broken: **28**). One wrong assumption cannot satisfy both this and
	/// Map_I64ToI32, which is the point of having two.
	UPROPERTY() TMap<FString, int32> Map_StrToInt;

	/// M3. FDumperTestVec3f is 4-aligned, so the value sits at **+4** and the pair
	/// is 16 → stride **24**. The broken size guess puts the value at **+8** with a
	/// stride of 28, so even ELEMENT 0 reads wrong — the only container here that
	/// fails at index 0. Doubles as A4's target: a scalar leaf inside a map's
	/// struct side, which the Deep pass must reach.
	UPROPERTY() TMap<int32, FDumperTestVec3f> Map_IntToVec3f;

	/// A2 + M2. 200 entries forces the TBitArray past its 128-bit inline buffer
	/// onto the heap; removing a LOW index (9005, index 5) then proves the walker
	/// reads the heap copy rather than the inline words frozen at spill time. The
	/// broken build still lists the removed element. M2: the header count must
	/// equal the number of rows rendered (NumFreeIndices read 0 before the fix).
	UPROPERTY() TSet<int32> Set_Big;

	/// A4, set side — a struct element whose scalar leaf Deep must reach.
	UPROPERTY() TSet<FDumperTestVec3f> Set_Struct;

	// ========================================================
	// V1c — TOptional. Verified available in UE 5.4: FOptionalProperty exists
	// (PropertyOptional.h) and UHT resolves it (UhtOptionalProperty.cs); the
	// only inner-type rule is CanBeContainerValue, which int32/float/FString
	// all satisfy. The engine itself ships TOptional<FBox> / TOptional<uint32>
	// UPROPERTYs.
	// ========================================================
	UPROPERTY() TOptional<int32>   Opt_Int_Set;
	UPROPERTY() TOptional<float>   Opt_Float_Set;
	UPROPERTY() TOptional<FString> Opt_Str_Set;

	/// Deliberately LEFT UNSET. The acceptance criterion is negative: a scan for
	/// 0 must NOT surface this (the bIsSet gate). An unset optional that shows
	/// up as a zero is the bug.
	UPROPERTY() TOptional<int32> Opt_Int_Unset;

	// ========================================================
	// NumericAll / byte families. -5 and 255 are the exact boundary cases
	// BuildNumericTargets' range gating is unit-tested against (300 → no
	// Int8/UInt8; -5 → Int8 yes / UInt8 no), so a live scan here is directly
	// comparable to the offline expectation.
	// ========================================================
	UPROPERTY() int8   I8_Neg;
	UPROPERTY() uint8  U8_Small;
	UPROPERTY() uint8  U8_Max;
	UPROPERTY() int16  I16;
	UPROPERTY() uint16 U16;
	UPROPERTY() int32  I32;
	UPROPERTY() int64  I64;

	/// 513.36f is the repo's own worked example for the Round/Trunc/Ceil switch
	/// (it renders as 513.36 / 513.4 / 513 depending on mode).
	UPROPERTY() float  F32;
	UPROPERTY() double F64;

	// ========================================================
	// RAW, NON-UPROPERTY members — invisible to reflection, so they become the
	// holes "Guess What" (Ubel::GuessGapTypes) and the Native-C value scan are
	// supposed to find. Deliberately sited HERE, in the middle of the reflected
	// fields, so the gap is INTERIOR: a trailing raw block would still be inside
	// PropertiesSize but is the easy case, and interior holes are what a real
	// game's native HP/MP look like.
	// ========================================================
	int32  RawInt;
	float  RawFloat;
	double RawDouble;

	// ---- bool masks: three bitfields sharing one byte, plus a full bool ----
	UPROPERTY() uint8 bFlagA : 1;
	UPROPERTY() uint8 bFlagB : 1;
	UPROPERTY() uint8 bFlagC : 1;
	UPROPERTY() bool  bPlainBool;

	UPROPERTY() EDumperTestGrade Grade;

	/// ArrayDim > 1 — a C array UPROPERTY, which is a different property shape
	/// from TArray and is easy to get wrong in an exporter.
	UPROPERTY() int32 FixedArr[8];

	/// Nested StructProperty, GAS-attribute shaped.
	UPROPERTY() FDumperTestAttribute Health;

	/// Strong object pointer to the owned payload.
	UPROPERTY() TObjectPtr<UDumperTestPayload> Payload;

	// ========================================================
	// Group Scan / Snapshot Mode B (temporal). The documented hard case is
	// "Current HP went DOWN while Max HP stayed UNCHANGED" — groups need
	// Unchanged. Health.CurrentValue falls 1/sec and wraps 1 → 100 (so both
	// Decreased and Increased occur); Health.BaseValue never moves. TickCount
	// rises monotonically; FrozenInt is the never-touched control.
	// ========================================================
	UPROPERTY() int32 TickCount;
	UPROPERTY() int32 FrozenInt;

	// ========================================================
	// TICKING float / double. The F32 / F64 above are STATIC on purpose -- F32 is the
	// repo's Round/Trunc/Ceil worked example (513.36) and moving it would break that --
	// so until now a Changed / Increased / Decreased scan had no float or double target
	// anywhere in the sample. These two move every second, one down and one up, so each
	// prev-value predicate has a guaranteed hit at each width.
	//
	// Appended at the END of the class, not slotted next to their static twins, so that
	// every offset the docs quote (TickCount +0x6A8, FrozenInt +0x6AC, Opt_Int_Set
	// +0x608, Set_Int +0x368) still points at the same field.
	// ========================================================

	/// Falls 10.25/sec from 1000.5, wraps after ~96 s -- Decreased every second, and the
	/// wrap makes Increased reachable INSIDE a normal session (a 0.5 step would have taken
	/// 33 minutes, so that half would never have been observed).
	UPROPERTY() float  F32_Ticking;

	/// Rises 0.25/sec from 20000.125 -- Increased, always, never wraps.
	UPROPERTY() double F64_Ticking;

	// ========================================================
	// TICKING RAW members -- NOT UPROPERTY, so the ordinary scan cannot see them and
	// only the opt-in "Native-C (raw)" scan can. The static RawInt / RawFloat / RawDouble
	// above are the INTERIOR-hole case; these are trailing, which is the easier case for
	// hole detection but still inside PropertiesSize, and it is the price of not shifting
	// every documented offset. What they add is the half the static ones cannot test:
	// they MOVE, so a Native-C first scan can be refined with Changed / Increased /
	// Decreased instead of dying at the first prev-value pass.
	//
	// They are also on the HUD, so the value to search for can be read off the screen --
	// which for a raw member is the only way to know it, there being no reflection to ask.
	// ========================================================

	/// Rises 7/sec from 700000.
	int32  RawInt_Ticking;

	/// Falls 3.25/sec from 300.25, wraps after ~91 s.
	float  RawFloat_Ticking;

	/// Rises 0.5/sec from 50000.5.
	double RawDouble_Ticking;

	/// Frames since BeginPlay, for the on-screen readout (ADumperTestHUD).
	/// An accessor, NOT a UPROPERTY -- see the member below.
	int32 GetFrameCount() const { return FrameCount; }

	// ========================================================
	// MG2 / V8 / V1a / AD4 — the four rows that were blocked on "find a game
	// that happens to contain this". Same premise as the rest of this actor,
	// extended to the four samples it did not yet have.
	//
	// ⛔ NOT driven by a UCheatManager, and that is not a style choice.
	// CheatManagerDefines.h: `#define UE_WITH_CHEAT_MANAGER (1 && !UE_BUILD_SHIPPING)`
	// and APlayerController::AddCheats wraps its whole body in it
	// (PlayerController.cpp:1107-1110) — so a cheat manager compiles to NOTHING in
	// the Shipping package that actually gets tested. These are plain
	// BlueprintCallable UFUNCTIONs instead, invoked through the dumper's own
	// `invoke_function` pipe command, which works in Shipping and is scriptable
	// with no keyboard in the loop. (Fourth wrong-Shipping-gate near-miss in this
	// file; this one was checked by opening the header, not by inferring.)
	// ========================================================

	/// MG2 step 2 — `TSet<FName>`. The engine itself ships this shape as a
	/// UPROPERTY (`TSet<FName> MetaDataTagsForAssetRegistry`), so it is legal.
	UPROPERTY() TSet<FName> Set_Name;

	/// MG2 step 2 — `TSet<UObject*>`. Engine precedent:
	/// `TSet<TObjectPtr<UObject>> TemporarilyReferencedObjects`.
	/// Populated with this actor's own Payload plus a few fresh UObjects, so the
	/// set has real, resolvable pointers rather than nulls.
	UPROPERTY() TSet<TObjectPtr<UObject>> Set_Object;

	/// MG2 step 2 — a `UDataTable` small enough to read whole (8 rows).
	UPROPERTY() TObjectPtr<UDataTable> Table_Small;

	/// V8 — a `UDataTable` with MORE THAN 64 rows, which is the entire fixture
	/// that row has been waiting for. 100 rows: comfortably past the 64 cap, and
	/// the "showing 64 of 100" string has two distinct numbers so a wrong one is
	/// visible rather than plausible.
	UPROPERTY() TObjectPtr<UDataTable> Table_Big;

	/// MG2 step 1 / V1a step 1 — a map deliberately kept UNDER the 128 array
	/// limit, so the header count and the rendered row count must agree exactly.
	/// Mutated by MG2_RemoveOneMapEntry / V1a_GrowMap, which is what makes the
	/// "remove one and re-read" check runnable without a commercial game.
	UPROPERTY() TMap<int32, int32> Map_Churn;

	/// V1a step 1 — the reallocating container. Growing a TArray past its slack
	/// MOVES its data, which is the event that must invalidate a Next Scan
	/// candidate instead of reporting a stale address.
	UPROPERTY() TArray<int32> Arr_Churn;

	/// AD4 step 4 — when true, Tick re-asserts `bCanBeDamaged = true` on the
	/// player pawn every frame, i.e. the game FIGHTS a God Mode hold. That is
	/// exactly the state the badge calls `ON (contested)`
	/// (Want=1, Live=0, Resolvable=true). Off by default so the same fixture
	/// gives the negative control: contention off -> plain green `ON`.
	/// Not a UPROPERTY: it is a test knob, not a scan target.
	bool bContestDamage = false;

	/// AD4 — how many times the contention writer has actually written. Lets a
	/// run prove the contest was live rather than assuming it, the same way
	/// FrameCount separates "no timer" from "no actor".
	int32 ContestWrites = 0;

	/// Bumped by every BuildTable call so each UDataTable gets a UNIQUE object
	/// name. Not cosmetic: NewObject with an explicit name that already exists
	/// under this Outer tears the OLD object down while Table_Big still points
	/// at it. The suffix also makes a rebuild visible in the object list.
	int32 TableSerial = 0;

	// -------- mutators, invoked via the dumper's invoke_function --------

	/// MG2 step 1 — remove ONE entry from Map_Churn. Re-read the map afterwards:
	/// the header count and the row count must both drop by one and still agree.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|MG2")
	void MG2_RemoveOneMapEntry();

	/// MG2 step 1, set flavour — remove one element from Set_Name.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|MG2")
	void MG2_RemoveOneSetEntry();

	/// V1a step 1 — force a REALLOCATION by appending Count elements to
	/// Arr_Churn and adding the same number to Map_Churn. Call this between a
	/// First Scan and a Next Scan.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|V1a")
	void V1a_GrowContainers(int32 Count = 64);

	/// V1a step 1 — the other direction: empty both containers so the candidate
	/// addresses become unreadable rather than merely moved.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|V1a")
	void V1a_ShrinkContainers();

	/// V8 / MG2 step 2 — rebuild Table_Big with Rows rows. Default 100 is the V8
	/// fixture; pass 8 to check the un-capped case renders no warning at all.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|V8")
	void V8_RebuildBigTable(int32 Rows = 100);

	/// V8 — remove one row, so the ">64" banner's N is seen to change rather
	/// than being a constant that could be hard-coded.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|V8")
	void V8_RemoveOneTableRow();

	/// AD4 step 4 — turn the God Mode contention on or off. With it ON, Solide's
	/// hold and this writer fight every frame and the badge should reach
	/// `ON (contested)`; with it OFF the same session must settle to plain `ON`,
	/// which is the control that makes the amber reading mean something.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|AD4")
	void AD4_SetDamageContention(bool bEnabled);

	/// AD4 — read back how many contention writes have happened, so a run can
	/// show the writer was actually firing during the observation window.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|AD4")
	int32 AD4_GetContestWrites() const;

	// ======== the spawner (see the class comments above) =====================
	//
	// ⚠ EVERY ONE OF THESE IS DECLARED HERE, ON ADumperTestActor, and none is
	// inherited. Two prior attempts at rows like these died at `0 functions walked`
	// because they targeted INHERITED functions ([INVOKEINHERIT-2026-08-20]).
	// Declaring them here is not a style choice.

	/// GC roots. Without them the spawned objects are collected at an arbitrary
	/// moment and every count below becomes a race rather than a measurement.
	UPROPERTY() TArray<TObjectPtr<AActor>>  SpawnedHolders;
	UPROPERTY() TArray<TObjectPtr<UObject>> LateSpawns;

	/// GC roots for the three actors Arr_LazyPtr points at. A TLazyObjectPtr does NOT keep its
	/// target alive, so without these the referents are collected and the row measures a
	/// dangling-pointer read instead of the stride it is about.
	UPROPERTY() TArray<TObjectPtr<AActor>>  LazyAnchors;

	// ========================================================
	// APPENDED-AT-END FIXTURES (U7 / U11 / U3-U17 / Y15).
	//
	// Deliberately NOT slotted beside their topical siblings. README.md's own rule:
	// new members go at the END so every offset the docs quote (TickCount +0x6A8,
	// FrozenInt +0x6AC, Opt_Int_Set +0x608, Set_Int +0x368) still points at the
	// same field. Slotting Str_Even22_TwoNull into the Str_* block would move all four.
	// ========================================================

	/// U7 -- 22 CJK chars = 66 UTF-8 bytes. Property Search cuts previews at
	/// 50 BYTES (Ubel.cpp `ResolvePropertyPreviews`), and this is the ONLY field here where that cut
	/// lands mid-sequence: the four Str_* above are 18 bytes at most, so they can
	/// never reach it.
	UPROPERTY() FString Str_Even22_TwoNull;

	/// U11 -- the only TOptional<FText>. Opt_Str_Set takes the string-inner arm and
	/// the Text_* family takes the plain TextProperty arm, so neither exercises the
	/// text-inner arm this one is for.
	UPROPERTY() TOptional<FText> Opt_Text_Set;

	/// Deliberately LEFT UNSET -- the FText sibling of Opt_Int_Unset.
	/// WEAK half, and labelled as such: on zeroed UObject memory a sentinel and the
	/// true bIsSet byte agree, so this passes on a correct build AND on a
	/// sentinel-based one. Opt_Text_Set alone carries U11.
	UPROPERTY() TOptional<FText> Opt_Text_Unset;

	/// U3/U17 step 3, map side -- a 24-byte 3x DOUBLE (LWC) FVector as a container
	/// element. Map_IntToVec3f is FDumperTestVec3f, three 4-byte FLOATS, and
	/// structurally cannot reach the 24-byte case.
	UPROPERTY() TMap<int32, FVector> Map_IntToVecLwc;

	/// U3/U17 step 3, set side -- its own stride/alignment path. Set_Struct is
	/// 12-byte and 4-aligned; this is the first 24-byte 8-ALIGNED set element here.
	UPROPERTY() TSet<FVector> Set_VecLwc;

	/// Y15 step 6 -- the 4-byte EnumProperty WRITE target. Engine enums of this
	/// width live on CDO-only classes, and CDOs are dropped before the instance cap,
	/// so a freeze on one resolves 0 instances and no byte is ever written.
	/// ADumperTestActor has live non-CDO instances.
	UPROPERTY() EDumperTestWideGrade WideGrade;

	/// The OVER-wide-write guard ONLY. It cannot detect a SHORT write: a 1-byte
	/// write leaves bytes +1..+3 of WideGrade itself stale and never reaches here.
	/// The short-write discriminator is Wide_Base and Wide_Target sharing a low byte.
	UPROPERTY() int32 WideGuard = 0;

	/// ⭐ A7 fixture — the only reachable instance of the empty-base pair. Without a
	/// UPROPERTY of this type nothing loads FDumperTestBracketPayload, and an
	/// unloaded struct is invisible to a whole-pool walk (see export-formats.md's
	/// Coverage section). See FDumperTestEmptyBase in DumperTestTypes.h for what
	/// the pair proves and why no shipping title could supply it.
	///
	/// ⚠ MOVED HERE 2026-09-06. It was added between `Health` and `Payload` by commit
	/// 7ef46f16, 183 lines above the banner that forbids exactly that — and it shifted
	/// every later offset by sizeof(FDumperTestBracketPayload) = 0x10, which is why
	/// TickCount measured +0x6B8 against the +0x6A8 the README documents. Appending it
	/// instead leaves every field before it where the docs say it is.
	UPROPERTY() FDumperTestBracketPayload EmptyBasePayload;

	// ========================================================
	// A1 — the soft/lazy pointer family. ZERO coverage before 2026-09-06: `TSoftObjectPtr`,
	// `TLazyObjectPtr` and `FSoftObjectPath` got no hits anywhere in this sample, while audit A1
	// had just rewritten the envelope sizes and the `ReadLazyObjectArrayElements` stride fix
	// (build 3374) had no live subject at all. Three declarations cover the DLL, UI and CE legs.
	// ========================================================

	/// Single soft pointer. The UI leg: its value must render as a PATH beginning with '/'.
	/// ⚠ A ctor-time soft reference is NOT a cook dependency, so do not write an acceptance
	/// criterion claiming the asset was cooked in — only that the PATH reads back.
	UPROPERTY() TSoftObjectPtr<UStaticMesh> Soft_Mesh;

	/// ⭐ THE CE LEG LIVES HERE, NOT ON THE SINGLE POINTER. `soft_path_offset` is only emitted by
	/// the ARRAY block on the wire, and the CE XML exporter only recognises an
	/// `ArrayInnerType == SoftObjectProperty` — so the Copy-CE-XML check must come from an
	/// instance walk of THIS field, with the PackageName leaf landing at `<Address>+8</Address>`.
	/// Element [3] is deliberately left default so `(none)` has a control.
	UPROPERTY() TArray<TSoftObjectPtr<UStaticMesh>> Arr_SoftMesh;

	/// ⛔ NO SINGLE `Lazy_Single` COMPANION, deliberately. The lazy row's own log line is circular
	/// — the ElementSize it prints is re-derived from the same version guess being tested — so the
	/// acceptance must read ELEMENT VALUES: [0]/[1]/[2] must be three DIFFERENT valid GUIDs.
	/// The old-stride failure fingerprint is the repeated {C0000001-D0000001-FFFFFFFF-FFFFFFFF}.
	UPROPERTY() TArray<TLazyObjectPtr<AActor>> Arr_LazyPtr;

	/// ⭐ D3 — the ONLY `TArray<multicast delegate>` in this fixture, added 2026-09-08.
	/// `ReadMulticastDelegateArrayElements` used to publish the AFFIRMATIVE "(0 bindings)"
	/// for an element whose inner `TArray<FScriptDelegate>` header could not be READ, and
	/// counted it in `readCount` -- an assertion that a delegate provably has no
	/// subscribers, made over memory nobody could see.
	///
	/// Sized to 2 in BeginPlay and left UNBOUND on purpose: the row under test is the
	/// element HEADER read, not the binding walk, and two entries make an element index
	/// meaningful. The acceptance is a three-state one -- healthy elements read
	/// "(0 bindings)", the same elements read "???" once their Data is pointed at unmapped
	/// memory, and the baseline returns when it is put back. See
	/// tools/verify/d5_lazyguid_unread.py for the same technique on the lazy-ptr row.
	UPROPERTY() TArray<FDumperTestPingSignature> Arr_MulticastDelegates;

	/// ⭐ The ONLY `TArray<FScriptDelegate>` here, added 2026-09-09 for the SIXTH D4b site.
	/// `Ubel::ReadDelegateArrayElements` had no host at all: it ignored the ElementSize its
	/// callers passed, computed `8 + sizeof(FName)` locally, and dropped both
	/// `Macht::ReadSafe` returns. ⚠ An array's inner FDelegateProperty stores the STANDALONE
	/// `TScriptDelegate<FNotThreadSafeDelegateMode>`, which DOES carry UE 5.3+'s access
	/// detector -- unlike a multicast's invocation-list elements. So on a checked build the
	/// element stride is 24, not 16, and [0] read correctly while every later index drifted.
	///
	/// Element [1] is bound and [0] left empty, for the reason `Arr_MulticastDelegates`
	/// documents: with both elements identical a right stride and a wrong one print the same
	/// string, and the row cannot fail.
	UPROPERTY() TArray<FDumperTestUnicastSignature> Arr_Delegates;

	/// ⭐ D4b — the ONLY non-array `MulticastInlineDelegateProperty` here, and the only
	/// `DelegateProperty`. Added 2026-09-09; before them Ubel's two single-field delegate
	/// readers had no host on this fixture at all, so neither had ever met a build whose
	/// delegate payload starts 8 bytes late (UE 5.3+ with DO_CHECK on). BOTH are bound in
	/// BeginPlay, because an unbound one reads the same "(0 bindings)" / "(unbound)" at
	/// either offset and would prove nothing.
	UPROPERTY() FDumperTestPingSignature   Multicast_Inline;
	UPROPERTY() FDumperTestUnicastSignature Del_Unicast;

	/// A9 — three nested levels, filled by A9_BuildDeepContainers. Empty until then, so it costs
	/// nothing on a normal session. See FDumperTestDeepMid for why flat 500x500 cannot work.
	UPROPERTY() TArray<FDumperTestDeepMid> Deep_Buckets;

	/// The multi-`[N]` drill subject: 3 blocks x 5 ints, value 7000 + block*100 + element.
	UPROPERTY() TArray<FDumperTestTuneBlock> Arr_TuneBlocks;

	/// ⭐ Linie needs a frame count the PIPE can read. `GetFrameCount()` is an accessor and not a
	/// UFUNCTION, and `FrameCount` is deliberately not a UPROPERTY, so neither is reachable over
	/// the wire — which left the Linie cadence rows with no denominator. Mirrored every Tick.
	UPROPERTY() int32 FrameCountReflected = 0;

	/// Three NAMED FNames, so any future FName-stride question has a subject with known values
	/// rather than needing a game. Deliberately distinct lengths.
	UPROPERTY() TArray<FName> Arr_Name;

	// ========================================================
	// InvokeGate — hosts for the invoke paths' unwritable-param gate:
	// [P3-INVOKE-Y11-CEFORM] and [P3-INVOKE-STRUCT-FSTRING], FIX PASS live check L10.
	//
	// Nothing on this fixture took a TArray, a delegate, an FText, or a struct with an FString
	// member, so the gate had no host short of borrowing an engine library function -- whose
	// effect cannot be read back. These RECORD what they received, two independent ways, so a
	// check never has to infer a call from the absence of a crash:
	//   * the reflected counters and last-seen values below, readable over the pipe; and
	//   * one line per call appended to InvokeGate_LogPath with FFileHelper.
	//     ⚠ Not UE_LOG: that compiles to nothing in Shipping (see the note at the end of BeginPlay).
	//
	// ⭐ An ABSENCE claim ("the refused FIRE sent nothing") needs a counter that DID move on an
	// accepted FIRE in the same session. Every function bumps its counter FIRST, before it looks
	// at any argument, so a call that misbehaves afterwards is still counted.
	//
	// ⚠ BY-VALUE and CONST-REF both exist for the array and the struct, and that is deliberate.
	// Through ProcessEvent a by-value param is COPIED out of the params buffer (P_GET_TARRAY /
	// P_GET_STRUCT), and copying a TArray or FString whose Num is 0 never reads Data -- so the
	// callee sees a clean null even when the buffer held garbage. The const-ref variant
	// (P_GET_*_REF) aliases the buffer itself, so ITS recorded Data pointer is what the dumper
	// actually wrote. Check whether the running game flags the const-ref params as `out` before
	// choosing one: UHT's CPF_OutParm on a const reference changes how the invoke dialog treats it.
	//
	// ⚠ InvokeGate_TakeText never reads its argument. A zeroed FText has no TextData and every
	// accessor dereferences it, so the function only counts.
	// ========================================================

	/// Where the per-call lines go, as an absolute path. Filled in BeginPlay so a harness READS it
	/// rather than guessing where a Shipping package puts Saved\.
	UPROPERTY() FString InvokeGate_LogPath;

	/// Every counter starts at 0 and every last-seen value at -1, so "never called" can never be
	/// mistaken for "called with an empty argument" (Num 0, Data 0).
	UPROPERTY() int32 InvokeGate_ArrayCalls = 0;
	UPROPERTY() int32 InvokeGate_LastArrayNum = -1;
	UPROPERTY() int64 InvokeGate_LastArrayData = -1;

	UPROPERTY() int32 InvokeGate_DelegateCalls = 0;
	UPROPERTY() int32 InvokeGate_LastDelegateBound = -1;

	UPROPERTY() int32 InvokeGate_MulticastCalls = 0;
	UPROPERTY() int32 InvokeGate_LastMulticastBound = -1;

	UPROPERTY() int32 InvokeGate_TextCalls = 0;

	UPROPERTY() int32 InvokeGate_StructCalls = 0;
	UPROPERTY() int32 InvokeGate_LastHead = -1;
	UPROPERTY() int32 InvokeGate_LastTail = -1;
	UPROPERTY() int32 InvokeGate_LastLabelNum = -1;
	UPROPERTY() int64 InvokeGate_LastLabelData = -1;

	// ========================================================
	// L12 / L29 / L44 hosts, added 2026-09-16. Three live checks had no subject here:
	//
	//  * `[A2-TOPTIONAL-INTRUSIVE]` (L12) needs a NON-INTRUSIVE optional whose state the walker has
	//    to read from the trailing flag rather than from the value bytes. On 5.3/5.4 object AND
	//    string optionals are non-intrusive (containers become intrusive only at 5.5), so the
	//    object optional below is the 5.4 subject and `Opt_Str_Unset` closes the gap the row names
	//    outright ("add Opt_Str_Unset if it is still missing").
	//    ⭐ The discriminating states are the ones a WRONG walker gets wrong:
	//    Reset() writes no bytes, so a value-derived reader still publishes the stale pointer; and a
	//    set-to-null optional is "set", which a value-derived reader calls unset. Both are reachable
	//    through the mutators below, never at construction only.
	//  * `[W5-STRARRAY-ELEMENTS]` (L29) needs a `TArray<FString>`; there was none.
	//  * `[P3-SDK-INNERS]` (L44) needs container inners of the four types the SDK header used to
	//    declare as `uint8_t`. `Arr_LazyPtr` and `Arr_Delegates` already cover two; a soft CLASS
	//    pointer and a field path did not exist here at all.
	// ========================================================

	/// L12 step 3, the 5.4 half. Deliberately LEFT UNSET: on 5.4 a string optional is non-intrusive,
	/// so a reader that trusts the build-530 sentinel arms reads this as a SET empty string.
	UPROPERTY() TOptional<FString> Opt_Str_Unset;

	/// L12 step 1. Seeded in BeginPlay to the first `LazyAnchors` holder, and moved between the
	/// three states by the mutators below. ⚠ An object optional is non-intrusive unless the property
	/// is `CPF_NonNullable`, which this is not.
	UPROPERTY() TOptional<TObjectPtr<AActor>> Opt_Obj;

	// ⛔ NO CONTAINER OPTIONAL HERE, and not by choice: UE 5.4's UHT REFUSES one outright —
	// `TOptional<TArray<int32>>` fails with *"The type 'TArray<int32>' can not be used as a value
	// in a TOptional"* (measured 2026-09-16, DumperTestActor.h `GetFrameCount`). So L12 step 2 is not merely
	// behaviourally 5.5+, it is UNDECLARABLE on 5.4, and that host has to come from the 5.8 port.

	/// L29. Three deliberately DIFFERENT texts, so an element read at the wrong stride cannot
	/// pass by looking plausible, plus one empty element as the `""`-is-not-unset control.
	UPROPERTY() TArray<FString> Arr_Str;

	/// L28, the fourth entrance of `[W5-CEXML-FSTRING]`: a struct-ARRAY element with a string MEMBER,
	/// which the broken exporter wrote as an empty placeholder folder. Two elements, so an element
	/// read at the wrong stride shows the wrong text rather than the right one twice.
	UPROPERTY() TArray<FDumperTestStrRow> Arr_StrRows;

	/// L44 step 2. The two container inners the SDK header declared as `uint8_t` and that no other
	/// field here supplies (`Arr_LazyPtr` and `Arr_Delegates` cover the other two).
	UPROPERTY() TArray<TSoftClassPtr<AActor>> Arr_SoftClass;
	UPROPERTY() TArray<TFieldPath<FProperty>> Arr_FieldPath;

	// ========================================================
	// L30 + L39 -- THE COOKED-WITNESS PROBE.
	//
	// Both rows need the same thing and neither could get it: a COOKED .uasset whose
	// object carries a non-1-byte enum (L30) and a TArray<TEnumAsByte<E>> (L39). Every
	// such property this fixture already had is unreachable from an asset -- ADumperTestActor
	// is SPAWNED at runtime (DumperTestSubsystem.cpp), never placed, so nothing it owns is
	// ever written into a package. These four exist to be overridden on the CDO of a
	// Blueprint SUBCLASS, which IS cooked (Content/UsmapProbe/BP_UsmapProbe).
	//
	// ⛔ EditAnywhere is not decoration -- it is the whole mechanism. A specifier-less
	//   UPROPERTY cannot be set on a Blueprint's Class Defaults, nor by Python's
	//   set_editor_property, so the probe would cook with the native defaults and write
	//   NOTHING. (And do not spell that empty macro out in a comment here: 
	//   check_ue_sample_values.py's UPROPERTY regex is [^;]+ and swallowed the next 12
	//   lines, reporting a field called 'rows' from the prose below.)
	//
	// ⛔⛔ THE DEFAULTS BELOW ARE THE BORING HALF ON PURPOSE. Unversioned property
	//   serialization writes only what DIFFERS from the archetype, so a probe left at its
	//   CDO value is ABSENT from the cooked stream entirely -- and two mappings then
	//   "agree" on an empty stream, which is the false pass this whole exercise exists to
	//   avoid. The asset must set all four to the loud values in README.md.
	//
	// ⛔ WideGrade / WideGuard are deliberately NOT reused. Their flags and values are
	//   pinned by README.md and by Y15's live rows; a probe must not move a documented one.
	// ========================================================

	/// L30 -- the 4-byte enum a cooked asset can carry. `Wide_High` (0x007F0000) is the
	/// loud value because BYTE 2 is set: a 1-byte misread AND a 2-byte one both lose it,
	/// where Wide_Base/Wide_Target were designed to share a low byte and would not.
	UPROPERTY(EditAnywhere, Category = "DumperTest|UsmapProbe")
	EDumperTestWideGrade Probe_WideEnum = EDumperTestWideGrade::Wide_Zero;

	/// L30's ALIGNMENT witness, and the reason the row is not vacuous. It is declared
	/// IMMEDIATELY after the enum, so a consumer that reads the enum at the wrong width
	/// starts this read at the wrong offset and cannot return 0x11223344.
	UPROPERTY(EditAnywhere, Category = "DumperTest|UsmapProbe")
	int32 Probe_AfterWideEnum = 0;

	/// L39 -- the `TArray<TEnumAsByte<E>>` itself. Three elements, unsorted and distinct,
	/// so a wrong-stride read cannot produce the right sequence by luck.
	UPROPERTY(EditAnywhere, Category = "DumperTest|UsmapProbe")
	TArray<TEnumAsByte<EDumperTestLane>> Probe_Lanes;

	/// L39's ALIGNMENT witness, for Probe_AfterWideEnum's reason. A different constant
	/// from that one on purpose: if a misread shifted one guard onto the other's bytes,
	/// equal guards would hide it.
	UPROPERTY(EditAnywhere, Category = "DumperTest|UsmapProbe")
	int32 Probe_AfterLanes = 0;

	/// ⭐ L39 step 3's CONTROL -- *"a plain TArray<uint8> stays a byte array"* -- and it
	/// deliberately holds the SAME three byte values as Probe_Lanes. Identical bytes,
	/// different declared inner type, one object: a consumer that renders one as
	/// enumerator NAMES and the other as NUMBERS is reading the descriptor and nothing
	/// else. Without the co-location, "the elements show names" is also what a consumer
	/// that name-renders EVERY byte array would print.
	///
	/// ⚠ The two do not occupy the same number of bytes in a cooked package and must not
	/// be expected to: `CanBulkSerialize()` is FALSE for a ByteProperty carrying an Enum,
	/// so the lanes go through SerializeItem one FName at a time while these three are
	/// bulk-written raw. That asymmetry IS the misalignment the row is about.
	UPROPERTY(EditAnywhere, Category = "DumperTest|UsmapProbe")
	TArray<uint8> Probe_RawBytes;

	/// The control's own alignment witness, for Probe_AfterWideEnum's reason.
	UPROPERTY(EditAnywhere, Category = "DumperTest|UsmapProbe")
	int32 Probe_AfterRawBytes = 0;

	/// L12 step 1 — set the object optional to `LazyAnchors[0]`, the state the row starts from.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Opt")
	void Opt_SetObject();

	/// L12 step 1 — `Reset()`. ⭐ Writes NO bytes, so a walker that derives "set" from the value
	/// still sees the old pointer; that is the defect this state exists to expose.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Opt")
	void Opt_ResetObject();

	/// L12 step 1 — set-but-NULL, which must read `(set: null)` and not `(unset)`.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Opt")
	void Opt_SetObjectNull();

	/// The TArray host, by value. @return the array call count after this call.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|InvokeGate")
	int32 InvokeGate_TakeIntArray(TArray<int32> Values);

	/// The TArray host, by const reference -- records the buffer's own Data pointer.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|InvokeGate")
	int32 InvokeGate_TakeIntArrayRef(const TArray<int32>& Values);

	/// The delegate host. Records IsBound() as 0/1 -- safe on a zeroed FScriptDelegate, whose
	/// weak object pointer has serial 0 and resolves to null without a dereference.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|InvokeGate")
	int32 InvokeGate_TakeDelegate(FDumperTestUnicastSignature Callback);

	/// The multicast host ([CT-MULTICAST-PARAM-PAD]): Call Trace's decode of a multicast parameter had no
	/// subject. Records IsBound() as 0/1. ⚠ NOT BlueprintCallable, and it cannot be: UHT drops Blueprint
	/// support for a multicast parameter (UhtMulticastDelegateProperty clears IsParameterSupportedByBlueprint),
	/// so a native UFUNCTION is the only shape that takes one.
	UFUNCTION()
	int32 InvokeGate_TakeMulticast(FDumperTestPingSignature Handlers);

	/// The FText host. Counts, and never touches InText -- see the banner above.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|InvokeGate")
	int32 InvokeGate_TakeText(FText InText);

	/// The struct-with-an-FString-member host, by value.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|InvokeGate")
	int32 InvokeGate_TakeStruct(FDumperTestInvokeProbe Probe);

	/// The same, by const reference -- records Label's Data pointer as the buffer held it.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|InvokeGate")
	int32 InvokeGate_TakeStructRef(const FDumperTestInvokeProbe& Probe);

	/// Bumped on every spawn/destroy round so a harness can prove churn ACTUALLY
	/// HAPPENED rather than assuming its invoke landed. A changed count with a flat
	/// generation means something other than these functions moved the numbers.
	int32 SpawnGeneration = 0;

	/// Address of the most recent allocation in a recycle round, handed out rather
	/// than left for the harness to guess. Not a UPROPERTY: a test knob.
	uint64 LastRecycledAddr = 0;

	/// Spawn `Count` holders at this actor's location. `bDerived` spawns
	/// ADumperTestDerivedHolder instead, so one call builds the positive half of the
	/// derivation pair. HolderValue is seeded 1000 + index — DISTINCT, see the class
	/// comment. Default 300 is deliberately above Solide's 256 cap so the capped
	/// badge has a local, deterministic trigger.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Spawn")
	void Spawn_Holders(int32 Count = 300, bool bDerived = false);

	/// Spawn `Count` decoys — the class that must NOT be held.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Spawn")
	void Spawn_Decoys(int32 Count = 8);

	/// Destroy every spawned actor, empty the root array, and FORCE A GC so the
	/// GObjects slots are really freed rather than merely unreferenced.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Spawn")
	void Spawn_DestroyHolders();

	/// How many are alive right now, counted from the game side.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Spawn")
	int32 Spawn_CountHolders() const;

	/// The churn counter described above.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Spawn")
	int32 Spawn_Generation() const;

	/// Create ONE UDumperTestLateSpawn. Before the first call that class has zero
	/// live instances, which is the state AA12/AA13 step 3 needs to observe.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Spawn")
	void Spawn_LateInstance();

	/// Alternate UDumperTestPayload / UDumperTestPayloadB allocations with a GC
	/// between rounds, so a freed slot is refilled by a DIFFERENT class.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Spawn")
	void Spawn_RecycleChurn(int32 Rounds = 32);

	/// The last address handed out by Spawn_RecycleChurn, as an integer the pipe can
	/// carry. int64 not uint64: BlueprintCallable has no unsigned 64-bit type.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Spawn")
	int64 Spawn_LastRecycledAddr() const;

	/// Attach `Count` bare UActorComponents to this actor, pushing the live
	/// ActorComponent-derived pool past 256 (and past 1024) without needing a
	/// commercial title that happens to have a big pool.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Spawn")
	void Spawn_ManyComponents(int32 Count = 1500);

	// ========================================================
	// A9 — fill Deep_Buckets to a chosen depth profile.
	//
	// Positive case (300,300,300): unclamped visits ~= 256 + 256^2 + 256^3 ~= 16.8M against the
	// 50,000-element budget, a ~335x ratio that shows up on a wall clock.
	// NEGATIVE CONTROL (30,30,30): 27,930 visits, UNDER budget, so every leaf must be reached.
	//
	// ⚠ The acceptance CANNOT be "scanned_objects differs" — on a one-object fixture that number
	// has no discriminating power. Compare deep-on against deep-off TIME.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|A9")
	void A9_BuildDeepContainers(int32 Outer = 300, int32 Mid = 300, int32 Inner = 300);

	// ========================================================
	// Linie — ProcessEvent call counting.
	//
	// ⭐ Linie_Marker is the SUBJECT and Linie_Burst is the DRIVER, and they must be different
	// functions because they are counted differently: a queued invoke is drained from inside the
	// already-installed MinHook trampoline, so the DRIVER never re-enters the detour and its own
	// count stays 0 while the marker's reaches exactly Times.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Linie")
	void Linie_Marker();

	/// Dispatch Linie_Marker `Times` times THROUGH REFLECTION (ProcessEvent), which is the only
	/// path Linie can observe. A direct C++ call would not go through ProcessEvent at all.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Linie")
	void Linie_Burst(int32 Times = 250);

	/// Periodic marker for the cadence arm. ⚠ Do NOT lower this toward 1 ms as a stress test:
	/// a UE timer fires at most once per frame, and this harness runs at t.MaxFPS 15.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|Linie")
	void Linie_StartPeriodic(float PeriodSeconds = 0.325f);

	UFUNCTION(BlueprintCallable, Category = "DumperTest|Linie")
	void Linie_StopPeriodic();

	// ========================================================
	// MinHook trampoline-VM starvation — the RECOVERY half.
	//
	// ⛔ THE STARVE HALF IS A COMMAND-LINE SWITCH, NOT A UFUNCTION, and that is not a style
	// choice: an invoke is drained from INSIDE the installed detour, so by the time any UFUNCTION
	// of ours can run, the hook it is supposed to starve has already been installed successfully.
	// The switch is `-DumperTestStarveVM`, handled in UDumperTestSubsystem::OnWorldBeginPlay.
	//
	// This function releases the reservation so the bounded retry can be observed SUCCEEDING.
	// ⚠ It must be called within ~40 s of launch (8 attempts x 5 s cooldown) or the retry ladder
	// is already exhausted and `hook RECOVERED on attempt N` can never appear.
	/// @return the number of reserved regions actually freed.
	/// Reserve address space around this module so MinHook finds no room for a trampoline (it
	/// searches only +-1 GB, MAX_MEMORY_RANGE in vendor/minhook/src/buffer.c; the sweep covers +-2 GB), so
	/// MH_CreateHook fails with MH_ERROR_MEMORY_ALLOC. Driven by -DumperTestStarveVM, which is a
	/// COMMAND-LINE switch and not a UFUNCTION -- see Hook_ReleaseTrampolineVM for why.
	/// @return how many blocks were actually reserved.
	int32 ReserveTrampolineVm();
	UFUNCTION(BlueprintCallable, Category = "DumperTest|MinHook")
	int32 Hook_ReleaseTrampolineVM();

private:

	/// Free everything ReserveTrampolineVm took. Called by Hook_ReleaseTrampolineVM and
	/// UNCONDITIONALLY from EndPlay, so an aborted run cannot leave the address space starved.
	int32 ReleaseReservedVm();

	/// Build a UDataTable at runtime with `Rows` rows. No cooked asset involved.
	UDataTable* BuildTable(const TCHAR* Name, int32 Rows);

	/// InvokeGate's shared recorders, so the by-value and const-ref variants cannot drift apart.
	/// Each takes the argument by reference: for the const-ref UFUNCTION that is the params buffer,
	/// for the by-value one it is the thunk's copy.
	int32 InvokeGateRecordArray(const TArray<int32>& Values, const TCHAR* Which);
	int32 InvokeGateRecordStruct(const FDumperTestInvokeProbe& Probe, const TCHAR* Which);

	/// Append one line to InvokeGate_LogPath. No-op until BeginPlay has set the path.
	void InvokeGateLog(const FString& Line) const;

private:
	void OnSecondTick();

	/// Install ADumperTestHUD on the local PlayerController if it is not already there.
	///
	/// Called from **Tick**, not BeginPlay and NEVER from the 1 Hz timer, and written as a
	/// re-assert rather than a one-shot. BeginPlay is too early -- this actor is spawned by
	/// a UWorldSubsystem and routinely beats the PlayerController into existence -- and a
	/// travel replaces the controller underneath us later.
	///
	/// The timer is ruled out for a stronger reason: it is the thing the readout EXISTS TO
	/// MEASURE. Install from there and a dead timer shows as a blank screen, which is
	/// indistinguishable from "the sample never spawned" -- the exact confusion the
	/// split-clock design was built to end. From Tick, a dead timer shows as a frozen
	/// TickCount beside a climbing `frames`, which is the diagnosis.
	///
	/// NOTE: APlayerController::ClientSetHUD DESTROYS the current HUD (PlayerController.cpp:1332).
	/// The Third Person template ships no custom HUD so nothing is lost, but a project
	/// that has one would lose it -- hence -DumperTestNoHud to opt out entirely.
	void EnsureHeartbeatHud();

	/// L58: the meter component this actor attached to the player pawn, or null until a pawn
	/// exists. A handle for sessions and README checks; the pawn's own InstanceComponents is
	/// what keeps it alive and what the dumper's related-object walk follows.
	UPROPERTY(VisibleAnywhere, Category = "DumperTest|Stealth")
	TObjectPtr<UDumperTestStealthComponent> StealthComp;

	/// [VND583-06] A weak pointer whose target is GARBAGE. With -DumperTestWeakGarbage, Tick spawns a
	/// plain AActor every 5 s, points this at it and Destroy()s it. UWorld::DestroyActor marks it
	/// garbage at once (UObjectBaseUtility::MarkAsGarbage: RF_MirroredGarbage in ObjectFlags plus the
	/// item's Garbage bit), and it stays until the next GC purge (~61 s). So, but for up to 5 s per GC
	/// cycle, this RESOLVES -- index, slot and serial all match -- to an object UE's Get() refuses,
	/// and the dumper must show it "Name (Class) [garbage]". Without the switch it stays null.
	UPROPERTY(VisibleAnywhere, Category = "DumperTest|Weak")
	TWeakObjectPtr<AActor> WeakToGarbage;

	/// How many garbage targets WeakToGarbage has been given (0 without the switch).
	UPROPERTY(VisibleAnywhere, Category = "DumperTest|Weak")
	int32 WeakToGarbageCount = 0;

	/// Seconds until the next garbage target. Not a UPROPERTY: it must not become a scan target.
	float WeakToGarbageTimer = 0.f;

	/// L48: the cross-object sparse listener. ⛔ NOT a UPROPERTY, on purpose -- see
	/// UDumperTestSparseListener. Rooted in BeginPlay, unrooted in EndPlay.
	UDumperTestSparseListener* SparseListener = nullptr;

	/// Frames since BeginPlay. Driven by Tick, so it advances even if the 1 Hz timer
	/// never fires -- which is the entire point: a blank screen and a dead timer used
	/// to look identical, because the heartbeat was drawn BY the thing it was meant to
	/// be testing. Not a UPROPERTY: it must not become another scan target.
	int32 FrameCount = 0;

	/// ⭐ D4 — bound to this actor's own `OnActorHit` in BeginPlay, purely so ONE
	/// `MulticastSparseDelegateProperty` on this fixture reads bIsBound == 1 with a real
	/// entry in `FSparseDelegateStorage`. Until 2026-09-08 all 16 sparse delegates here
	/// read "(sparse, unbound)", so `Aura::WalkSparseDelegateBindings` was never called and
	/// the state it gets wrong -- located, but its InvocationList unreadable, which used to
	/// render as the affirmative "(0 bindings, sparse)" -- was unreachable on any host.
	///
	/// ⚠ It must never DO anything: an actor that reacts to being hit would change the
	/// behaviour of every other row that touches this fixture.
	UFUNCTION()
	void D4_OnActorHitProbe(AActor* SelfActor, AActor* OtherActor,
	                        FVector NormalImpulse, const FHitResult& Hit);

	/// ⭐ D4b's handler, shared by `Multicast_Inline`, `Del_Unicast` and — the one that
	/// matters most — `Arr_MulticastDelegates[1]` ONLY. Binding element [1] and leaving
	/// element [0] empty is what makes the array's element STRIDE observable: a reader using
	/// the unpadded 16 lands inside element [0] and reports "(0 bindings)" for both, while
	/// the correct 24 reports [0] empty and [1] bound. Until 2026-09-09 both elements were
	/// empty, so a right-stride and a wrong-stride read of zeros were indistinguishable and
	/// D3b could not be falsified at all.
	///
	/// ⚠ Also deliberately EMPTY, for D4_OnActorHitProbe's reason.
	UFUNCTION()
	void D4b_OnPingProbe(int32 Ping);

	FTimerHandle TickHandle;

	/// Linie's periodic marker. Separate from TickHandle so starting/stopping the cadence arm
	/// cannot disturb the 1 Hz heartbeat that every other row's liveness check depends on.
	FTimerHandle LiniePeriodicHandle;

	/// Regions reserved by -DumperTestStarveVM, freed by Hook_ReleaseTrampolineVM (and
	/// unconditionally in EndPlay, so a crashed run cannot leave the address space starved).
	TArray<void*> ReservedVmBlocks;

public:
	// ========================================================
	// Review 7 live hosts (2026-09-25) -- APPENDED, so no existing field moves.
	// docs/archive/review7-live-plan.md: R7-B-02 / R7-B-04 / R7-S1 (the TOptional weak / soft / lazy
	// arms) and R7-S11 (a container nested in a struct).
	// ========================================================

	/// [R7-B-02] A SET optional whose weak pointer is null: {0, 0} on 5.1+. Reads "null".
	UPROPERTY() TOptional<TWeakObjectPtr<AActor>> Opt_Weak_Null;
	/// Control: a set optional pointing at this live actor. Reads "Name (Class)", untagged.
	UPROPERTY() TOptional<TWeakObjectPtr<AActor>> Opt_Weak_Live;
	/// [R7-B-04] Re-pointed with WeakToGarbage under -DumperTestWeakGarbage: resolves to a GARBAGE
	/// actor, so it reads "Name (Class) [garbage]" like WeakToGarbage. Unset without the switch.
	UPROPERTY() TOptional<TWeakObjectPtr<AActor>> Opt_Weak_Garbage;
	/// [R7-B-02] Set ONCE, to the first garbage target, never re-pointed: after the next GC purge
	/// its serial is dead, so it reads "null (stale)". Unset without the switch.
	UPROPERTY() TOptional<TWeakObjectPtr<AActor>> Opt_Weak_Stale;
	/// [R7-S1] A soft pointer's value is its PATH; its embedded weak cache stays {0, 0} because
	/// nothing ever calls Get() on it (and the asset is not cooked). Reads the path, never "null".
	UPROPERTY() TOptional<TSoftObjectPtr<UStaticMesh>> Opt_Soft;
	/// [R7-S1] The soft-CLASS twin, pointing at a loaded engine class.
	UPROPERTY() TOptional<TSoftClassPtr<AActor>> Opt_SoftClass;
	/// [R7-S1] A lazy pointer's value is its GUID: a fixed, recognisable one.
	UPROPERTY() TOptional<TLazyObjectPtr<AActor>> Opt_Lazy;
	/// Control: left unset. Reads "(unset)".
	UPROPERTY() TOptional<TSoftObjectPtr<UStaticMesh>> Opt_Soft_Unset;

	/// [R7-S11] See FDumperTestNestedBag.
	UPROPERTY() FDumperTestNestedBag NestedBag;

	/// [R7-S11] SET semantics: empty both maps, then fill each to Count pairs. Unclamped on purpose
	/// (20000 pairs push a CE XML export past its 60,000-entry cap). Count 0 empties them.
	UFUNCTION(BlueprintCallable, Category = "DumperTest|R7")
	void S11_SetNestedBag(int32 Count);

	// [VND584-01] An invoke's weak / soft parameters. Every invoke path wrote the picked object's ADDRESS there, which
	// the engine reads as FWeakObjectPtr { ObjectIndex, SerialNumber } and resolved to null while ProcessEvent reported
	// success. Each returns what the ENGINE resolved, so an invoke can compare it with the object it passed. Engine
	// libraries take soft pointers (KismetSystemLibrary::Conv_SoftObjectReferenceToObject); none takes a weak one or a
	// struct holding a soft one, hence these two.
	UFUNCTION()
	AActor* Vnd584_EchoWeak(TWeakObjectPtr<AActor> Target) const { return Target.Get(); }
	// ⚠ Before UE 5.8 the BY-VALUE form above returns null whatever the caller passes: its generated thunk declares a
	// TWeakObjectPtr local, and the frame copies the parameter in through FWeakObjectProperty::
	// CopyCompleteValueToScriptVM, which stores a raw UObject* there, so Get() reads the pointer's halves as
	// { ObjectIndex, SerialNumber }. UE 5.8 fixed the macro (399f2949c408: the local became ElementType*). A const
	// reference is CPF_OutParm, so the thunk refers to the caller's own parameter block instead -- the shape that shows
	// on 5.4 whether the weak pair an invoke sends is right.
	UFUNCTION()
	AActor* Vnd584_EchoWeakRef(const TWeakObjectPtr<AActor>& Target) const { return Target.Get(); }
	/// [VND584-04] Spawned in BeginPlay; see ADumperTestIfaceActor.
	UPROPERTY() TObjectPtr<ADumperTestIfaceActor> Vnd584_IfaceActor;
	/// [VND584-04] What a native callee does with an interface parameter: test it, then call through it. The invoke
	/// paths filled only its object half, so `Target` read as null here and this returned -1.
	UFUNCTION()
	int32 Vnd584_CallIface(const TScriptInterface<IDumperTestIface>& Target) const
	{
		return Target ? Target->Vnd584_IfaceMagic() : -1;
	}
	UFUNCTION()
	UObject* Vnd584_EchoSoftSpec(const FDumperTestSoftSpec& Spec) const { return Spec.Icon.Get(); }

	// ⚠ AFTER every other member, so no earlier field moves.
	/// [INT8-PREVIEW] previews as Low -7, High 250, After 4177.
	UPROPERTY() FDumperTestInt8Box Int8Box;
	UPROPERTY() TArray<FDumperTestInt8Box> Arr_Int8Box;
	/// [DATATABLE-SUBCLASS-2026-12-23] A UDataTable subclass whose rows are those of Table_Small, its parent table.
	UPROPERTY() TObjectPtr<UDataTable> Table_Composite;
	/// The Blueprint-made classes of Content/BpFields (make_blueprint_fields.py), one actor each: two siblings with a
	/// variable of one name, a bool that is a whole byte, and names that start with a Chinese character. Empty when the
	/// package was cooked without them.
	UPROPERTY() TArray<TObjectPtr<AActor>> BpFieldActors;
	/// [FTEXT-DISPLAYED-2026-12-23] A text from a string table ("From the table 54"), and one that is not ("Not from a
	/// table 54"): the two keep their string in different places.
	UPROPERTY() FText Text_Table;
	UPROPERTY() FText Text_Plain;
};
