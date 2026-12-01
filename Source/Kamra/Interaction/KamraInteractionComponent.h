// KAMRA — finds the interactable the player is looking at and uses it.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "KamraInteractionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKamraFocusChangedSignature, AActor*, FocusedActor, FText, Prompt);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKamraInteractedSignature, AActor*, Target);

/**
 * Traces from the owner's view point every frame and tracks the closest IInteractable.
 * Lives on the player character; the HUD reads GetFocusedActor()/GetFocusedPrompt().
 */
UCLASS(ClassGroup = (Kamra), meta = (BlueprintSpawnableComponent))
class KAMRA_API UKamraInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKamraInteractionComponent();

	/** How far the player can reach. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = 50, Units = "cm"))
	float InteractionRange = 220.0f;

	/** Sphere radius of the look trace. A little forgiving so small props are easy to target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = 0, Units = "cm"))
	float TraceRadius = 8.0f;

	/** Collision channel used for the look trace. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	/** Draw the trace for debugging. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|Debug")
	bool bDrawDebug = false;

	/** Fires when the focused actor or its prompt changes. FocusedActor is null when nothing is focused. */
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FKamraFocusChangedSignature OnFocusChanged;

	/** Fires after a successful interaction. */
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FKamraInteractedSignature OnInteracted;

	/** Interact with the focused actor. Returns true if something was used. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	bool TryInteract();

	UFUNCTION(BlueprintPure, Category = "Interaction")
	AActor* GetFocusedActor() const { return FocusedActor.Get(); }

	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText GetFocusedPrompt() const { return FocusedPrompt; }

	/** Re-run the look trace now (normally done every tick). */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void UpdateFocus();

	/** Force a focus target, bypassing the trace. Used by tests and scripted sequences. */
	void SetFocusedActor(AActor* NewFocus);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const;
	AActor* FindInteractable() const;

	TWeakObjectPtr<AActor> FocusedActor;
	FText FocusedPrompt;
};
