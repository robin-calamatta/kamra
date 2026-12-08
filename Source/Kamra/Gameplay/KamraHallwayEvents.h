// KAMRA — things that happen in the corridors while you walk them (Robin: "lights flicker in hallways and you see a
// creature or character sprint from one room to another... doors slam shut in the distance... figures appear under a
// light and then when the light goes off it disappears... children laughing").
//
// Every 35-75 s, when the player is in a corridor (a long clear view ahead, walls close on both sides) one of:
//   Sprint     - a figure bursts out of a door ahead and runs across into the room opposite; the doors bang shut.
//   UnderLight - someone is standing under a ceiling light ahead, facing you. Once you have seen them the light
//                stutters out; when it comes back on there is nobody there.
//   DoorSlam   - a door slams somewhere far off (and an open one out of sight really does close).
//   Laughter   - children laughing, somewhere behind a wall.
//   Bats       - a few bats burst out of the dark ahead and flutter past just over your head.
// Never inside a guest-room nightmare, never in the first minute, never while the player is hiding.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "KamraHallwayEvents.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class AKamraDoor;

/** A figure placed by a hallway event: a placeholder the figure subsystem dresses as a realistic person. */
UCLASS(NotPlaceable)
class KAMRA_API AKamraHallwayFigure : public AActor
{
	GENERATED_BODY()

public:
	AKamraHallwayFigure();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hallway") TObjectPtr<UStaticMeshComponent> Body;

	/** Run from Start to End at Speed, then vanish. */
	void Run(const FVector& Start, const FVector& End, float Speed);

	virtual void Tick(float DeltaSeconds) override;

	/** Fly instead of run: no gravity, a little bobbing (bats). */
	bool bFly = false;

private:
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	float RunSpeed = 0.0f;
	float Travelled = -1.0f;
};

UENUM()
enum class EKamraHallwayEvent : uint8 { Sprint, UnderLight, DoorSlam, Laughter, Bats };

UCLASS()
class KAMRA_API UKamraHallwayEvents : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bActive; }

	/** Debug / tests: run one event now if the place allows it. */
	bool Trigger(EKamraHallwayEvent Event);

	/** The placeholder meshes a hallway figure can be (each maps to a realistic figure in DA_FigureVisuals). */
	static TArray<FName> FigureMeshes();

private:
	bool InCorridor(FVector& Eye, FVector& Ahead) const;
	bool DoSprint(const FVector& Eye, const FVector& Ahead);
	bool DoUnderLight(const FVector& Eye, const FVector& Ahead);
	bool DoDoorSlam(const FVector& Eye);
	bool DoLaughter(const FVector& Eye);
	bool DoBats(const FVector& Eye, const FVector& Ahead);
	void TickUnderLight(float DeltaSeconds);
	AKamraHallwayFigure* SpawnFigure(const FVector& At, float Yaw);

	bool bActive = false;
	float Timer = 60.0f;
	FRandomStream Random;

	// The light trick in progress.
	TWeakObjectPtr<AKamraHallwayFigure> LightFigure;
	TWeakObjectPtr<UPointLightComponent> LightComponent;
	float LightSeen = 0.0f;
	float LightClock = 0.0f;
	int32 LightStage = 0; // 0 none, 1 waiting to be seen, 2 dark, 3 back on
};
