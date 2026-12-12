// Portable subsystem-chain fixture: a game's state hung off its own subsystems, the shape
// `[LW-SUBSYSTEM-COLLECTION]` was built for, in a project this repo controls.
//
// WHY IT EXISTS. The shape was first met in a commercial game, where every reflected reference
// to the game's subsystem was a delegate HANDLE and the game state hung off that subsystem.
// Only the engine's FSubsystemCollection held the subsystem by a raw pointer, and that map is
// not reflected. A check that needs that game cannot run in CI or on another PC, and the game
// can be patched away. These classes rebuild the shape:
//
//   World ->(collection) USCFWorldSubsystem --Ledger-->  USCFLedger        (only this raw ref)
//                                          --Holder-->  ASCFHolder --Status--> USCFStatusComponent
//                                                                              --DeepLedger--> USCFLedger
//                                          ~~OnPing~~>  DeepLedger         (a handle, shorter)
//   World --GameState--> AGameStateBase --Children[k]--> ASCFHolder        (the holder's Owner)
//   USCFStatusComponent ~~OnStatusChanged~~> USCFWorldSubsystem            (a handle back)
//   GameInstance ->(collection) USCFGameInstanceSubsystem --Ledger--> USCFLedger
//
// `~~>` is a dynamic delegate binding: the invocation list holds its target as a weak handle.
// Without the collection edge, the world subsystem is reachable only through the handle back, by
// way of the GameState that owns the holder: the commercial game's shape. DeepLedger is reachable
// by a handle in 2 steps and by raw pointers in 4, which is the input
// `[LOCATE-PREFER-RAW-PATH]` decides on.
//
// ⭐ EVERY OBJECT CARRIES A MARKER AND TWO KNOWN VALUES, set once and never changed, so a rig can
// follow an exported chain and prove it landed on the right object: a wrong offset reads some
// other int, and a chain through the wrong element reads another ledger's marker. The constants
// are the SCF_* values below; tools/verify/subsystem_chain_fixture.py holds the same numbers.
//
// ⚠ DELIBERATELY NO MODULE API MACRO and no project-specific include: this pair is copied
// verbatim into whichever `Source/<Module>/` install.py targets, on UE 4.27 and UE 5.x alike. Raw
// `UObject*` UPROPERTYs are used for the same reason (UE 4.27 has no TObjectPtr).
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SubsystemChainFixture.generated.h"

// The rig asserts these exact numbers. Change both sides together.
#define SCF_MARKER_WORLD_LEDGER   0x5CF10001
#define SCF_MARKER_DEEP_LEDGER    0x5CF10002
#define SCF_MARKER_GI_LEDGER      0x5CF10003
#define SCF_MARKER_STATUS         0x5CF10004

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSCFStatusChanged, int32, Current);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSCFPing, int32, Ping);

/// A plain UObject (not an actor, so it is never in a level's actor list): whatever holds it by a
/// raw UPROPERTY is the only raw way to it.
UCLASS()
class USCFLedger : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 Marker = 0;
	UPROPERTY() int32 Current = 0;
	UPROPERTY() int32 Max = 0;

	/// The target of the subsystem's OnPing binding. ⚠ Deliberately empty: nothing broadcasts
	/// OnPing, and a handler that did anything would make this fixture change its host project.
	UFUNCTION()
	void SCF_OnPing(int32 Ping);
};

/// The game-state component of the holder actor, the way a character carries its stats.
UCLASS()
class USCFStatusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USCFStatusComponent();

	UPROPERTY() int32 Marker = 0;
	UPROPERTY() int32 Current = 0;
	UPROPERTY() int32 Max = 0;

	/// Bound by the world subsystem, so the component holds a HANDLE to it.
	UPROPERTY(BlueprintAssignable) FSCFStatusChanged OnStatusChanged;

	/// Owned through the component and reachable from the subsystem by raw pointers only in
	/// four steps; the subsystem's OnPing reaches it by a handle in two.
	UPROPERTY() USCFLedger* DeepLedger = nullptr;
};

/// Spawned by the world subsystem at BeginPlay, never placed in a level, so the fixture changes
/// no map of its host project. Its Owner is the GameState, so the World reaches it by reflected
/// pointers (AActor::Children) as well as through the subsystem.
UCLASS()
class ASCFHolder : public AActor
{
	GENERATED_BODY()

public:
	ASCFHolder();

	UPROPERTY() USCFStatusComponent* Status = nullptr;
};

UCLASS()
class USCFWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UPROPERTY() USCFLedger* Ledger = nullptr;
	UPROPERTY() ASCFHolder* Holder = nullptr;

	/// Bound to the holder's DeepLedger: the short handle path.
	UPROPERTY(BlueprintAssignable) FSCFPing OnPing;

	/// The target of the status component's binding. ⚠ Deliberately empty, as SCF_OnPing.
	UFUNCTION()
	void SCF_OnHolderStatusChanged(int32 Current);

private:
	void SpawnHolder();
};

UCLASS()
class USCFGameInstanceSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UPROPERTY() USCFLedger* Ledger = nullptr;
};
