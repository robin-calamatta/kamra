// KAMRA — the Shear and the Hollow Guests.

#pragma once

#include "CoreMinimal.h"
#include "AI/KamraStiltwalker.h"
#include "AI/KamraWaypointGraph.h"
#include "GameFramework/Character.h"
#include "KamraCreatures.generated.h"

class UStaticMeshComponent;
class UAudioComponent;
class USoundBase;

/**
 * The Shear: smaller and lower than the Stiltwalker, blade-limbed. Searches slowly and thoroughly, then attacks in
 * fast lunges with pauses between (it stops to listen - that is your chance to break line of sight).
 */
UCLASS()
class AKamraShear : public AKamraStiltwalker
{
	GENERATED_BODY()

public:
	AKamraShear();
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKamraHollowCaughtSignature, AActor*, Victim);

/**
 * A Hollow Guest: a former guest who only moves when nobody is looking. While on screen (in the view cone with line
 * of sight) it is perfectly still. Off screen it walks the waypoint graph towards the player. Touch = death.
 * You hear porcelain grind when one has moved since you last saw it, and a faint ringing when one is close.
 */
UCLASS()
class AKamraHollowGuest : public ACharacter
{
	GENERATED_BODY()

public:
	AKamraHollowGuest();

	UPROPERTY(VisibleAnywhere, Category = "Hollow")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Hollow")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere, Category = "Hollow")
	TObjectPtr<UAudioComponent> NearAudio;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hollow")
	float MoveSpeed = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hollow")
	float TouchRange = 110.0f;

	/** Half-angle of the player's view treated as "watching" (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hollow")
	float WatchedHalfAngle = 48.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hollow")
	bool bActive = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hollow")
	FKamraWaypointGraph Graph;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hollow")
	TArray<TSoftObjectPtr<USoundBase>> MoveSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hollow")
	TSoftObjectPtr<USoundBase> NearLoop;

	/** Mesh variant to use ("SM_HollowGuest_A" / "_B"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hollow")
	FName Variant = TEXT("SM_HollowGuest_A");

	UPROPERTY(BlueprintAssignable, Category = "Hollow")
	FKamraHollowCaughtSignature OnCaughtPlayer;

	/** True if the local player's camera is looking at this guest right now. */
	bool IsWatched() const;

	/** Pure test helper: is Point inside a view cone from Eye along Forward with HalfAngle (ignores occlusion)? */
	static bool InViewCone(const FVector& Eye, const FVector& Forward, const FVector& Point, float HalfAngleDeg);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	TArray<FVector> Path;
	int32 PathIndex = 0;
	float RepathTimer = 0.0f;
	float MovedWhileUnseen = 0.0f;
	bool bWasWatched = true;
	bool bCaught = false;
	FRandomStream Random;
};
