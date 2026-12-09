// KAMRA — the tower's second stairs (one at the far end of every hall from the lift and the service stairs), and the
// things that come down the halls after you: slowly at first, so you can get a start on them, then fast.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Subsystems/WorldSubsystem.h"
#include "KamraHallStairs.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UAudioComponent;

/** A stair door at the end of a hall: through it, one flight up or down to the same door on the next floor. */
UCLASS(NotPlaceable)
class KAMRA_API AKamraFlightDoor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraFlightDoor();

	UPROPERTY(VisibleAnywhere, Category = "Stairs") TObjectPtr<UBoxComponent> Volume;

	/** Which floor of the tower (0 = G). */
	int32 Storey = 0;
	/** Where you come out on this floor, and facing which way. */
	FVector ExitPoint = FVector::ZeroVector;
	float ExitYaw = 0.0f;

	/** Puts a stair door at the far end of the hall the car opens onto (the tower's floors), if there is wall for one. */
	static void PlaceFor(AActor* LiftCar, int32 Storey);

	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return true; }
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

private:
	static AKamraFlightDoor* Find(const UObject* WorldContext, int32 Storey);
	void Climb(int32 ToStorey);
};

/** Something that comes down the hall after you: a walk, then faster and faster. Loses you if you hide or get away. */
UCLASS(NotPlaceable)
class KAMRA_API AKamraHallChaser : public AActor
{
	GENERATED_BODY()

public:
	AKamraHallChaser();

	UPROPERTY(VisibleAnywhere, Category = "Chase") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Chase") TObjectPtr<UAudioComponent> Breath;

	void Begin(FName FigureMesh);
	virtual void Tick(float DeltaSeconds) override;

	/** cm/s at the start, at full pelt, and how long it takes to get there. */
	float StartSpeed = 110.0f;
	float TopSpeed = 560.0f;
	float RampSeconds = 7.0f;

private:
	void GiveUp(bool bVanish);
	float Age = 0.0f;
	float LostFor = 0.0f;
	float BlockedFor = 0.0f;
	float NextStep = 0.0f;
	bool bDone = false;
};

/** Now and then, when you are in a long hall, something steps out behind you and comes. */
UCLASS()
class KAMRA_API UKamraHallChases : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UKamraHallChases, STATGROUP_Tickables); }

	/** Seconds between chances (random in this range), and the first one after a level starts. */
	FVector2D Interval = FVector2D(150.0f, 320.0f);

private:
	bool TryStart();
	float Wait = -1.0f;
	TWeakObjectPtr<AKamraHallChaser> Active;
};
