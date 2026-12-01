// KAMRA — small authored-event actors: an interactable prop and a one-shot trigger volume.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "KamraEventActors.generated.h"

class UBoxComponent;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKamraEventSignature, FName, EventName, AActor*, Source);

/**
 * Something on the set the player can use: a desk bell, a phone. Plays a sound, makes a noise,
 * shows the next line of text, and raises EventName for the director.
 */
UCLASS()
class AKamraInteractProp : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraInteractProp();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Prop")
	TObjectPtr<UBoxComponent> Volume;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop")
	FText Prompt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop")
	TObjectPtr<USoundBase> UseSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop")
	float NoiseRadius = 800.0f;

	/** Shown in order on each use; the last one repeats. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop")
	TArray<FText> Lines;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop")
	FName EventName;

	UPROPERTY(BlueprintAssignable, Category = "Prop")
	FKamraEventSignature OnEvent;

	UFUNCTION(BlueprintPure, Category = "Prop")
	int32 GetUseCount() const { return UseCount; }

	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override { return Prompt; }

private:
	int32 UseCount = 0;
};

/** Raises EventName the first time the player pawn walks in. */
UCLASS()
class AKamraEventTrigger : public AActor
{
	GENERATED_BODY()

public:
	AKamraEventTrigger();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Trigger")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
	FName EventName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trigger")
	bool bOnce = true;

	UPROPERTY(BlueprintAssignable, Category = "Trigger")
	FKamraEventSignature OnEvent;

	UFUNCTION(BlueprintPure, Category = "Trigger")
	bool HasFired() const { return bFired; }

	/** Fires as if Pawn walked in (also used by tests). */
	UFUNCTION(BlueprintCallable, Category = "Trigger")
	void Fire(AActor* Pawn);

protected:
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	bool bFired = false;
};
