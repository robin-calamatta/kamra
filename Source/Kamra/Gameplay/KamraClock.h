// KAMRA — a wall clock whose hands move. Its second-hand tick can, rarely, go backwards.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KamraClock.generated.h"

class UStaticMeshComponent;

/**
 * Face and two hands share one pivot (the clock centre); the hands turn about the clock's local Y (its front axis).
 * Time is game time from StartHour, at TimeScale (1 = real time). With bSometimesBackwards the minute hand
 * occasionally jumps back by one step - never announced (title-screen wrongness).
 */
UCLASS()
class AKamraClock : public AActor
{
	GENERATED_BODY()

public:
	AKamraClock();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clock")
	TObjectPtr<UStaticMeshComponent> Face;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clock")
	TObjectPtr<UStaticMeshComponent> HourHand;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Clock")
	TObjectPtr<UStaticMeshComponent> MinuteHand;

	/** Hours past midnight when play starts (fractional). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clock")
	float StartHour = 23.95f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clock")
	float TimeScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clock")
	bool bSometimesBackwards = false;

	/** Hand angles (degrees clockwise from 12) for a time in hours. Exposed for tests. */
	static void HandAngles(float Hours, float& OutHourDeg, float& OutMinuteDeg);

	virtual void Tick(float DeltaSeconds) override;

private:
	void ApplyTime(float Hours);
	float Elapsed = 0.0f;
	float NextGlitch = 40.0f;
	float GlitchOffset = 0.0f;
};
