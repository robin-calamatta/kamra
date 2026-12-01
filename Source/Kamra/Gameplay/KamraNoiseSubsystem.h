// KAMRA — world-wide noise events that creatures can hear.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KamraNoiseSubsystem.generated.h"

USTRUCT(BlueprintType)
struct FKamraNoiseEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Noise")
	FVector Location = FVector::ZeroVector;

	/** Distance (cm) at which a listener with normal hearing notices it. */
	UPROPERTY(BlueprintReadOnly, Category = "Noise")
	float Radius = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Noise")
	TObjectPtr<AActor> Source = nullptr;

	/** What made it: Footstep, Door, Glass, Voice... */
	UPROPERTY(BlueprintReadOnly, Category = "Noise")
	FName Kind;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKamraOnNoise, const FKamraNoiseEvent&, Noise);

/** Collects gameplay noises (footsteps, doors, thrown bottles) and broadcasts them to listeners. */
UCLASS()
class UKamraNoiseSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Noise")
	FKamraOnNoise OnNoise;

	UFUNCTION(BlueprintCallable, Category = "Noise")
	void ReportNoise(FVector Location, float Radius, AActor* Source, FName Kind);

	/** Convenience: report through the world of WorldContext. Safe if there is no world. */
	static void Report(const UObject* WorldContext, const FVector& Location, float Radius, AActor* Source, FName Kind);

	/** True when Listener at ListenerLocation can hear Noise (inside its radius, scaled by sensitivity). */
	static bool CanHear(const FKamraNoiseEvent& Noise, const FVector& ListenerLocation, float Sensitivity = 1.0f);

	/** Most recent noise, for debugging and tests. */
	const FKamraNoiseEvent& GetLastNoise() const { return LastNoise; }
	int32 GetNoiseCount() const { return NoiseCount; }

private:
	FKamraNoiseEvent LastNoise;
	int32 NoiseCount = 0;
};
