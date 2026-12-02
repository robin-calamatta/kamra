// KAMRA — QA autoplay: drives the real L_Hotel through the slice and reports each step (PASS/FAIL) to the log.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KamraAutoplay.generated.h"

/**
 * Console: `KamraAutoplay` (full run to the escape) or `KamraAutoplay death` (let the Stiltwalker catch you).
 * Steps run one per second using the same interactions a player would (Interact on the real actors, walking into
 * the real trigger volumes). Writes "KamraAutoplay: PASS" or "KamraAutoplay: FAIL (<step>)" and can quit.
 */
UCLASS(NotPlaceable)
class AKamraAutoplay : public AActor
{
	GENERATED_BODY()

public:
	AKamraAutoplay();

	UPROPERTY()
	FString Mode;

	UPROPERTY()
	bool bQuitWhenDone = false;

	virtual void Tick(float DeltaSeconds) override;

private:
	bool RunStep(int32 Index, FString& OutName);
	void Finish(bool bPassed, const FString& Detail);

	int32 Step = 0;
	float Timer = 0.0f;
	bool bDone = false;
	int32 Failures = 0;
	FString FirstFailure;
};
