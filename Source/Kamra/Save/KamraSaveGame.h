// KAMRA — checkpoint save data.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Inventory/KamraInventoryComponent.h"
#include "KamraSaveGame.generated.h"

/** Persisted state of one door, keyed by its actor name in the level. */
USTRUCT(BlueprintType)
struct KAMRA_API FKamraDoorSaveState
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	FName DoorName;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	bool bOpen = false;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	bool bLocked = false;
};

/**
 * Foundation for checkpoints. Keeps physical world state (doors, taken pickups)
 * separate from player state (transform, carried items), as the brief asks.
 */
UCLASS()
class KAMRA_API UKamraSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** Bump when the layout changes; loading refuses newer versions. */
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	int32 Version = CurrentVersion;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	FString LevelName;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	FDateTime Timestamp;

	// --- Player ---

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save|Player")
	FTransform PlayerTransform;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save|Player")
	FRotator ControlRotation = FRotator::ZeroRotator;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save|Player")
	TArray<FKamraInventoryItem> Items;

	// --- World ---

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save|World")
	TArray<FKamraDoorSaveState> Doors;

	/** Names of pickup actors already taken. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save|World")
	TArray<FName> TakenPickups;
};
