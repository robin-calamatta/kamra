// KAMRA — test-only interactable used by automation tests. Not placeable.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "KamraTestInteractable.generated.h"

class UBoxComponent;
class AKamraDoor;

/** Counts dynamic-delegate broadcasts for automation tests. */
UCLASS(Transient)
class KAMRA_API UKamraTestListener : public UObject
{
	GENERATED_BODY()

public:
	int32 FocusEvents = 0;
	TWeakObjectPtr<AActor> LastFocus;
	int32 InventoryEvents = 0;
	int32 DoorStateEvents = 0;
	int32 LockedAttempts = 0;

	UFUNCTION()
	void HandleFocus(AActor* Actor, FText Prompt) { ++FocusEvents; LastFocus = Actor; }

	UFUNCTION()
	void HandleInventory() { ++InventoryEvents; }

	UFUNCTION()
	void HandleDoorState(AKamraDoor* Door, bool bOpen) { ++DoorStateEvents; }

	UFUNCTION()
	void HandleLockedAttempt(AKamraDoor* Door, AActor* Interactor) { ++LockedAttempts; }

	int32 ActorEvents = 0;
	int32 NamedEvents = 0;

	UFUNCTION()
	void HandleActor(AActor* Actor) { ++ActorEvents; }

	UFUNCTION()
	void HandleEvent(FName EventName, AActor* Source) { ++NamedEvents; }
};

UCLASS(NotPlaceable, Hidden, Transient)
class KAMRA_API AKamraTestInteractable : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraTestInteractable();

	UPROPERTY()
	TObjectPtr<UBoxComponent> Box;

	bool bCanInteract = true;
	int32 InteractCount = 0;
	int32 FocusCount = 0;
	FText Prompt = NSLOCTEXT("KamraTest", "Open", "Open");

	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return bCanInteract; }
	virtual void Interact_Implementation(AActor* Interactor) override { ++InteractCount; }
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override { return Prompt; }
	virtual void SetInteractionFocus_Implementation(bool bFocused) override { FocusCount += bFocused ? 1 : 0; }
};
