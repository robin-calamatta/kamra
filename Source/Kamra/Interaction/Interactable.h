// KAMRA — anything the player can look at and use.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Interactable.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implement on actors the player can interact with (doors, pickups, switches).
 * All functions are BlueprintNativeEvents, so Blueprints can implement the interface too.
 * Call them through IInteractable::Execute_<Function>(Object, ...).
 */
class KAMRA_API IInteractable
{
	GENERATED_BODY()

public:
	/** Whether Interactor may use this right now. A false result hides the prompt. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	bool CanInteract(AActor* Interactor) const;

	/** Perform the interaction. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	void Interact(AActor* Interactor);

	/** Short verb phrase shown in the prompt, e.g. "Open door". */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FText GetInteractionPrompt(AActor* Interactor) const;

	/** Called when the player starts or stops looking at this. Use for highlights. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	void SetInteractionFocus(bool bFocused);

protected:
	virtual bool CanInteract_Implementation(AActor* Interactor) const { return true; }
	virtual void Interact_Implementation(AActor* Interactor) {}
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const { return NSLOCTEXT("Kamra", "Use", "Use"); }
	virtual void SetInteractionFocus_Implementation(bool bFocused) {}
};
