// See SubsystemChainFixture.h for what this fixture is and why.
#include "SubsystemChainFixture.h"

#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"

void USCFLedger::SCF_OnPing(int32 Ping)
{
}

USCFStatusComponent::USCFStatusComponent()
{
	// The fixture only has to hold state; a ticking component would cost every host project a
	// tick it never asked for.
	PrimaryComponentTick.bCanEverTick = false;
	Marker = SCF_MARKER_STATUS;
	Current = 5;
	Max = 50;
}

ASCFHolder::ASCFHolder()
{
	PrimaryActorTick.bCanEverTick = false;
	Status = CreateDefaultSubobject<USCFStatusComponent>(TEXT("SCFStatus"));
}

void USCFWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Ledger = NewObject<USCFLedger>(this, TEXT("SCFWorldLedger"));
	Ledger->Marker = SCF_MARKER_WORLD_LEDGER;
	Ledger->Current = 6;
	Ledger->Max = 72;

	// The world's own BeginPlay delegate, not UWorldSubsystem::OnWorldBeginPlay: UE 4.27's
	// subsystem has no such hook, and this one source must build on 4.27 and 5.x alike.
	if (UWorld* World = GetWorld())
	{
		World->OnWorldBeginPlay.AddUObject(this, &USCFWorldSubsystem::SpawnHolder);
	}
}

void USCFWorldSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->OnWorldBeginPlay.RemoveAll(this);
	}
	Super::Deinitialize();
}

void USCFWorldSubsystem::SpawnHolder()
{
	UWorld* World = GetWorld();

	// Only a world that plays gets the holder: an editor or preview world creating actors would
	// leave the fixture's objects in places the rig does not look.
	if (World == nullptr || !World->IsGameWorld())
	{
		return;
	}

	// No fixed name: a world that begins play twice in one process must not collide with itself.
	// The GameState as Owner puts the holder in a reflected array the World reaches without the
	// subsystem (see the header's diagram).
	FActorSpawnParameters Params;
	Params.Owner = World->GetGameState();
	Holder = World->SpawnActor<ASCFHolder>(ASCFHolder::StaticClass(), FTransform::Identity, Params);
	if (Holder == nullptr || Holder->Status == nullptr)
	{
		return;
	}

	USCFStatusComponent* Status = Holder->Status;
	Status->DeepLedger = NewObject<USCFLedger>(Status, TEXT("SCFDeepLedger"));
	Status->DeepLedger->Marker = SCF_MARKER_DEEP_LEDGER;
	Status->DeepLedger->Current = 11;
	Status->DeepLedger->Max = 99;

	Status->OnStatusChanged.AddDynamic(this, &USCFWorldSubsystem::SCF_OnHolderStatusChanged);
	OnPing.AddDynamic(Status->DeepLedger, &USCFLedger::SCF_OnPing);
}

void USCFWorldSubsystem::SCF_OnHolderStatusChanged(int32 Current)
{
}

void USCFGameInstanceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Ledger = NewObject<USCFLedger>(this, TEXT("SCFGameInstanceLedger"));
	Ledger->Marker = SCF_MARKER_GI_LEDGER;
	Ledger->Current = 2;
	Ledger->Max = 31;
}
