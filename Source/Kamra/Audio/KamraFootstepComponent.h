// KAMRA — plays the owner's footsteps as it walks on the ground.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "KamraFootstepComponent.generated.h"

class USoundBase;

/**
 * Plays a random footstep each time the owning character covers StrideLength on the ground.
 * Sounds are soft references so a missing asset never breaks loading; they are resolved at BeginPlay.
 */
UCLASS(ClassGroup = (Kamra), meta = (BlueprintSpawnableComponent))
class UKamraFootstepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKamraFootstepComponent();

	/** Footstep variations; one is picked at random, never the same twice in a row. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TArray<TSoftObjectPtr<USoundBase>> FootstepSounds;

	/** Used instead on hard floors (material name contains one of HardFloorKeywords). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TArray<TSoftObjectPtr<USoundBase>> HardFloorSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TArray<FString> HardFloorKeywords = { TEXT("Marble"), TEXT("Wood"), TEXT("Paint") };

	/** Used while wading in flood water. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TArray<TSoftObjectPtr<USoundBase>> WaterSounds;

	/** Set by the character in water: water steps, and creatures hear them further. */
	UPROPERTY(BlueprintReadWrite, Category = "Footsteps")
	bool bWading = false;

	/** True if the surface under the owner is a hard floor. */
	bool IsOnHardFloor() const;

	/** Ground distance (cm) between two footsteps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = "10.0"))
	float StrideLength = 160.0f;

	/** Below this ground speed (cm/s) no footsteps play. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = "0.0"))
	float MinSpeed = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = "0.0"))
	float Volume = 0.55f;

	/** Random pitch range applied to each step (0.03 = +/-3%). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float PitchVariation = 0.03f;

	/** Noise radius (cm) creatures hear for a walking step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Noise")
	float WalkNoiseRadius = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Noise")
	float RunNoiseRadius = 1300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Noise")
	float CrouchNoiseRadius = 0.0f;

	/** Above this ground speed a step counts as running. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Noise")
	float LoudSpeed = 420.0f;

	/** Adds Delta to Accumulated; returns true (and wraps the accumulator) once a full stride is covered. */
	static bool AccumulateStride(float& Accumulated, float Delta, float Stride);

	/** Picks an index in [0, Count) that differs from Previous when Count > 1. */
	static int32 PickVariation(int32 Count, int32 Previous, FRandomStream& Stream);

	/** Number of footstep sounds that resolved at BeginPlay. */
	int32 GetLoadedSoundCount() const { return LoadedSounds.Num(); }

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void PlayStep();

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> LoadedSounds;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> LoadedHardSounds;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> LoadedWaterSounds;

	float DistanceSinceStep = 0.0f;
	int32 LastIndex = INDEX_NONE;
	FRandomStream Random;
};
