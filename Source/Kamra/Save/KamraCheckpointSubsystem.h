// KAMRA — saves and restores checkpoints.

#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KamraCheckpointSubsystem.generated.h"

class APawn;
class UKamraSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKamraCheckpointSignature, const UKamraSaveGame*, SaveGame);

/**
 * Checkpoint foundation: one slot, player transform + inventory, door states and taken pickups.
 * Expeditions, secured evidence and death rules build on this in later milestones.
 */
UCLASS()
class KAMRA_API UKamraCheckpointSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Save slot name. Tests use their own slot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FString SlotName = TEXT("KamraCheckpoint");

	UPROPERTY(BlueprintAssignable, Category = "Checkpoint")
	FKamraCheckpointSignature OnCheckpointSaved;

	UPROPERTY(BlueprintAssignable, Category = "Checkpoint")
	FKamraCheckpointSignature OnCheckpointLoaded;

	/** Capture player and world state into a new save object (not written to disk). */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	UKamraSaveGame* CaptureState(APawn* Player) const;

	/** Apply a save object to the current world and player. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool ApplyState(const UKamraSaveGame* SaveGame, APawn* Player);

	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool SaveCheckpoint(APawn* Player);

	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool LoadCheckpoint(APawn* Player);

	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	bool HasCheckpoint() const;

	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	void DeleteCheckpoint();

	/** Pickups call this when taken, so checkpoints remember them. */
	void NotePickupTaken(FName PickupName) { TakenPickups.Add(PickupName); }

	const TSet<FName>& GetTakenPickups() const { return TakenPickups; }

private:
	void HandlePostWorldInit(UWorld* World, const UWorld::InitializationValues IVS);

	/** Pickups taken in the current level session. */
	TSet<FName> TakenPickups;
	FDelegateHandle PostWorldInitHandle;
};
