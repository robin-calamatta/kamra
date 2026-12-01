// KAMRA — saves and restores checkpoints.

#include "Save/KamraCheckpointSubsystem.h"

#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Interaction/KamraDoor.h"
#include "Interaction/KamraPickup.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Kamra.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraSaveGame.h"

void UKamraCheckpointSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PostWorldInitHandle = FWorldDelegates::OnPostWorldInitialization.AddUObject(this, &UKamraCheckpointSubsystem::HandlePostWorldInit);
}

void UKamraCheckpointSubsystem::Deinitialize()
{
	FWorldDelegates::OnPostWorldInitialization.Remove(PostWorldInitHandle);
	Super::Deinitialize();
}

void UKamraCheckpointSubsystem::HandlePostWorldInit(UWorld* World, const UWorld::InitializationValues IVS)
{
	// A freshly loaded level starts with every pickup in place.
	if (World && World->IsGameWorld())
	{
		TakenPickups.Reset();
	}
}

UKamraSaveGame* UKamraCheckpointSubsystem::CaptureState(APawn* Player) const
{
	UKamraSaveGame* Save = Cast<UKamraSaveGame>(UGameplayStatics::CreateSaveGameObject(UKamraSaveGame::StaticClass()));
	if (!Save)
	{
		return nullptr;
	}

	Save->Timestamp = FDateTime::UtcNow();

	UWorld* World = Player ? Player->GetWorld() : GetWorld();
	if (World)
	{
		Save->LevelName = UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString*/ true);

		for (TActorIterator<AKamraDoor> It(World); It; ++It)
		{
			FKamraDoorSaveState& State = Save->Doors.AddDefaulted_GetRef();
			State.DoorName = It->GetFName();
			State.bOpen = It->IsOpen();
			State.bLocked = It->IsLocked();
		}
	}

	Save->TakenPickups = TakenPickups.Array();

	if (Player)
	{
		Save->PlayerTransform = Player->GetActorTransform();
		if (const AController* Controller = Player->GetController())
		{
			Save->ControlRotation = Controller->GetControlRotation();
		}
		if (const UKamraInventoryComponent* Inventory = Player->FindComponentByClass<UKamraInventoryComponent>())
		{
			Save->Items = Inventory->GetItems();
		}
	}

	return Save;
}

bool UKamraCheckpointSubsystem::ApplyState(const UKamraSaveGame* Save, APawn* Player)
{
	if (!Save || Save->Version > UKamraSaveGame::CurrentVersion)
	{
		return false;
	}

	UWorld* World = Player ? Player->GetWorld() : GetWorld();
	if (World)
	{
		for (TActorIterator<AKamraDoor> It(World); It; ++It)
		{
			const FKamraDoorSaveState* State = Save->Doors.FindByPredicate([&It](const FKamraDoorSaveState& S) { return S.DoorName == It->GetFName(); });
			if (State)
			{
				State->bLocked ? It->Lock() : It->Unlock();
				It->SetOpen(State->bOpen, nullptr, /*bInstant*/ true);
			}
		}

		TakenPickups = TSet<FName>(Save->TakenPickups);
		for (TActorIterator<AKamraPickup> It(World); It; ++It)
		{
			if (TakenPickups.Contains(It->GetFName()))
			{
				It->Destroy();
			}
		}
	}

	if (Player)
	{
		Player->SetActorTransform(Save->PlayerTransform, /*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* Controller = Player->GetController())
		{
			Controller->SetControlRotation(Save->ControlRotation);
		}
		if (UKamraInventoryComponent* Inventory = Player->FindComponentByClass<UKamraInventoryComponent>())
		{
			Inventory->SetItems(Save->Items);
		}
	}

	OnCheckpointLoaded.Broadcast(Save);
	return true;
}

bool UKamraCheckpointSubsystem::SaveCheckpoint(APawn* Player)
{
	UKamraSaveGame* Save = CaptureState(Player);
	if (!Save || !UGameplayStatics::SaveGameToSlot(Save, SlotName, 0))
	{
		UE_LOG(LogKamra, Warning, TEXT("Checkpoint save to slot '%s' failed."), *SlotName);
		return false;
	}
	OnCheckpointSaved.Broadcast(Save);
	return true;
}

bool UKamraCheckpointSubsystem::LoadCheckpoint(APawn* Player)
{
	if (!HasCheckpoint())
	{
		return false;
	}
	const UKamraSaveGame* Save = Cast<UKamraSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	return ApplyState(Save, Player);
}

bool UKamraCheckpointSubsystem::HasCheckpoint() const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, 0);
}

void UKamraCheckpointSubsystem::DeleteCheckpoint()
{
	UGameplayStatics::DeleteGameInSlot(SlotName, 0);
}
