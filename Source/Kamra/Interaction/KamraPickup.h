// KAMRA — an item lying in the world that the player can take.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Inventory/KamraInventoryComponent.h"
#include "KamraPickup.generated.h"

class UKamraItemData;
class UStaticMeshComponent;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKamraPickedUpSignature, AKamraPickup*, Pickup, AActor*, Collector);

/**
 * Takes its item from ItemData if set, otherwise from the inline Item fields.
 * The inline form lets greybox levels work before data assets exist.
 */
UCLASS(Blueprintable)
class KAMRA_API AKamraPickup : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraPickup();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Preferred: the item definition asset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup")
	TObjectPtr<UKamraItemData> ItemData;

	/** Used when ItemData is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup", meta = (EditCondition = "ItemData == nullptr"))
	FKamraInventoryItem Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup")
	FText PromptVerb = NSLOCTEXT("Kamra", "PickupVerb", "Take");

	/** Overrides the item's pickup sound. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pickup")
	TObjectPtr<USoundBase> PickupSound;

	UPROPERTY(BlueprintAssignable, Category = "Pickup")
	FKamraPickedUpSignature OnPickedUp;

	/** The item this pickup gives. */
	UFUNCTION(BlueprintPure, Category = "Pickup")
	FKamraInventoryItem GetItem() const;

	// IInteractable
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual void SetInteractionFocus_Implementation(bool bFocused) override;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
};
