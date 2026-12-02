// KAMRA — the Choir (mimics hotel sounds to lure you), the Drowned (flooded rooms), the Familiar (wears your shape),
// and the water volume that flooded rooms use.

#pragma once

#include "CoreMinimal.h"
#include "AI/KamraWaypointGraph.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "KamraCreatures2.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UAudioComponent;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKamraCreatureCaught2, AActor*, Victim);

/** Shared helpers for the newer creatures. */
struct KAMRA_API FKamraSense
{
	/** Is Point in the local player's view (cone + line of sight)? */
	static bool PlayerSees(const UObject* Context, const FVector& Point, float HalfAngleDeg, const AActor* Ignore = nullptr);
	static USoundBase* Sound(const TCHAR* Name);
};

/**
 * The Choir. Drifts through the rooms out of sight and, every so often, sounds like something else: a knock, the desk
 * bell, the music box, footsteps - always from somewhere you would want to look. If you come within reach it turns
 * (a sliding hum), and a moment later lunges. Back off out of its sight and it slips away to lure again.
 */
UCLASS()
class KAMRA_API AKamraChoir : public ACharacter
{
	GENERATED_BODY()

public:
	AKamraChoir();

	UPROPERTY(VisibleAnywhere, Category = "Choir") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Choir") TObjectPtr<UAudioComponent> Breath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choir") FKamraWaypointGraph Graph;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choir") bool bActive = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choir") FVector2D LureInterval = FVector2D(14.0f, 26.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choir") float RevealRange = 320.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choir") float LungeSpeed = 520.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choir") float TouchRange = 120.0f;

	UPROPERTY(BlueprintAssignable, Category = "Choir") FKamraCreatureCaught2 OnCaughtPlayer;

	/** Picks the mimic sound for lure number Index (cycles, never the same twice in a row). Exposed for tests. */
	static FName MimicName(int32 Index);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	enum class EState : uint8 { Drift, Turning, Lunge, Slip };
	EState State = EState::Drift;
	float Timer = 0.0f;
	float NextLure = 10.0f;
	int32 LureCount = 0;
	TArray<FVector> Path;
	int32 PathIndex = 0;
	FRandomStream Random;
	bool bCaught = false;
	void Lure(APawn* Pawn);
	void Wander();
};

/** A flooded room: inside it the player wades (slow, loud). The Drowned listens to it. */
UCLASS()
class KAMRA_API AKamraWaterVolume : public AActor
{
	GENERATED_BODY()

public:
	AKamraWaterVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Water") TObjectPtr<UBoxComponent> Box;

	/** Is the actor standing in any water volume? */
	static AKamraWaterVolume* FindWaterAt(const AActor* Actor);

protected:
	UFUNCTION() void HandleBegin(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 Body, bool bSweep, const FHitResult& Hit);
	UFUNCTION() void HandleEnd(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 Body);
};

/**
 * The Drowned. Waits under the water of the flooded rooms. Linger in the water, or run through it, and it surfaces
 * near you (you hear it break the surface and see a hand) - then grabs if you are still in the water a moment later.
 */
UCLASS()
class KAMRA_API AKamraDrowned : public AActor
{
	GENERATED_BODY()

public:
	AKamraDrowned();

	UPROPERTY(VisibleAnywhere, Category = "Drowned") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drowned") bool bActive = false;
	/** Seconds of wading (walking) before it comes; running counts triple. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drowned") float Patience = 6.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drowned") float GrabDelay = 1.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drowned") float GrabRange = 220.0f;
	UPROPERTY(BlueprintAssignable, Category = "Drowned") FKamraCreatureCaught2 OnCaughtPlayer;

	/** Disturbance added per second for a player moving at Speed in water. Exposed for tests. */
	static float Disturbance(float Speed);

	virtual void Tick(float DeltaSeconds) override;

private:
	float Disturbed = 0.0f;
	float SurfaceTimer = -1.0f;
	float Cooldown = 0.0f;
	bool bCaught = false;
	bool bWarned = false;
	void Submerge();
};

/** The Familiar: a figure in your coat, far down the rooms. Seen, it walks out of sight and is gone. */
UCLASS()
class KAMRA_API AKamraFamiliar : public AActor
{
	GENERATED_BODY()

public:
	AKamraFamiliar();

	UPROPERTY(VisibleAnywhere, Category = "Familiar") TObjectPtr<UStaticMeshComponent> Body;
	/** Where it walks to once seen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Familiar") FVector WalkTo = FVector::ZeroVector;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	bool bSeen = false;
	float Timer = 0.0f;
};
