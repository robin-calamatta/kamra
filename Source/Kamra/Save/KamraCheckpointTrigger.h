// KAMRA — saves a checkpoint when the player walks through.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KamraCheckpointTrigger.generated.h"

class UBoxComponent;

UCLASS(Blueprintable)
class KAMRA_API AKamraCheckpointTrigger : public AActor
{
	GENERATED_BODY()

public:
	AKamraCheckpointTrigger();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> Box;

	/** Only save the first time the player enters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	bool bTriggerOnce = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	bool bShowMessage = true;

protected:
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	bool bTriggered = false;
};
