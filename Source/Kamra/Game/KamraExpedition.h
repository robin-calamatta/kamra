// KAMRA — procedural "nightmare expeditions": handcrafted room modules assembled from a seed, validated, then built.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game/KamraRun.h"
#include "Interaction/Interactable.h"
#include "KamraExpedition.generated.h"

class UBoxComponent;
class USoundBase;

UENUM(BlueprintType)
enum class EKamraRoomTheme : uint8
{
	Vestibule,
	GuestRoom,
	Bathroom,
	Linen,
	Ballroom,
	Boiler,
	Library,
	Dining,
	Corridor,
	Flooded
};

/** The abstract layout: a set of grid cells, their connections, and where things go. Pure data, unit-testable. */
USTRUCT(BlueprintType)
struct FKamraExpeditionLayout
{
	GENERATED_BODY()

	UPROPERTY() TArray<FIntPoint> Cells;
	UPROPERTY() TArray<EKamraRoomTheme> Themes;
	/** Pairs of cell indices. */
	UPROPERTY() TArray<FIntPoint> Edges;
	/** Per edge: door (true) or open archway. */
	UPROPERTY() TArray<bool> EdgeHasDoor;
	/** Per edge: locked with the expedition key. */
	UPROPERTY() TArray<bool> EdgeLocked;
	UPROPERTY() int32 Start = 0;
	UPROPERTY() int32 Exit = INDEX_NONE;
	UPROPERTY() int32 KeyRoom = INDEX_NONE;
	UPROPERTY() int32 EvidenceRoom = INDEX_NONE;
	UPROPERTY() int32 CreatureRoom = INDEX_NONE;
	UPROPERTY() TArray<int32> HideRooms;
	UPROPERTY() TArray<int32> BottleRooms;
	UPROPERTY() TArray<int32> DarkRooms;

	int32 FindCell(const FIntPoint& Cell) const { return Cells.IndexOfByKey(Cell); }
	/** Distances from From in steps (INDEX_NONE = unreachable). bUseLocked: can pass locked edges. */
	TArray<int32> Distances(int32 From, bool bUseLocked) const;
	TArray<int32> Neighbours(int32 Cell, bool bUseLocked) const;
};

/**
 * Placed once in L_Expedition. On BeginPlay it reads the run's spec (seed, size, creature, chapter), generates and
 * validates a layout (retrying with the next seed if needed), and builds it around the PlayerStart (cell 0,0).
 */
UCLASS()
class KAMRA_API AKamraExpedition : public AActor
{
	GENERATED_BODY()

public:
	AKamraExpedition();

	/** Room size on the grid (cm). */
	static constexpr float CellSize = 700.0f;
	static constexpr float RoomHeight = 320.0f;

	static FKamraExpeditionLayout Generate(const FKamraExpeditionSpec& Spec);
	/** Checks the layout can be finished: key reachable before the lock, exit reachable with it, evidence reachable,
	 *  creature not next to the start, at least two hiding rooms. */
	static bool Validate(const FKamraExpeditionLayout& Layout, FString& OutWhy);

	UPROPERTY(BlueprintReadOnly, Category = "Expedition")
	FKamraExpeditionLayout Layout;

	UPROPERTY(BlueprintReadOnly, Category = "Expedition")
	FKamraExpeditionSpec Spec;

	/** Seconds before the creature starts moving. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expedition")
	float CreatureDelay = 18.0f;

	static FVector CellCentre(const FIntPoint& Cell) { return FVector(Cell.X * CellSize, Cell.Y * CellSize, 0.0f); }

protected:
	virtual void BeginPlay() override;

private:
	void Build();
	void WakeCreatures();

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> Creatures;
};

/** The door back to the hotel at the far end of an expedition. Using it secures what you carry. */
UCLASS()
class KAMRA_API AKamraExpeditionExit : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraExpeditionExit();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Exit")
	TObjectPtr<UBoxComponent> Volume;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exit")
	TObjectPtr<USoundBase> UseSound;

	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

private:
	bool bUsed = false;
};
