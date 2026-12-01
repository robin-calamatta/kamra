// KAMRA — a place the player can hide (wardrobe, under a bed).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "KamraHidingSpot.generated.h"

class UBoxComponent;
class USoundBase;
class ACharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKamraOnHidingChanged, AKamraHidingSpot*, Spot, bool, bOccupied);

/**
 * Interact to hide: the character is moved so its camera sits at ViewPoint, movement and collision are disabled,
 * and it is invisible to creatures unless the spot is compromised (a creature saw the player get in).
 * Interact again (from anywhere, see AKamraCharacter::DoInteract) to leave at ExitPoint.
 */
UCLASS()
class AKamraHidingSpot : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraHidingSpot();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hiding")
	TObjectPtr<USceneComponent> Root;

	/** Clickable volume in front of the furniture. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hiding")
	TObjectPtr<UBoxComponent> Volume;

	/** Where the camera sits while hidden; its rotation is the hidden view direction. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hiding")
	TObjectPtr<USceneComponent> ViewPoint;

	/** Where the player stands after leaving (also where a creature stands to check the spot). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hiding")
	TObjectPtr<USceneComponent> ExitPoint;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding")
	FText HidePrompt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding")
	FName SpotKind = TEXT("Wardrobe");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding")
	TObjectPtr<USoundBase> EnterSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding")
	TObjectPtr<USoundBase> ExitSound;

	/** Noise radius made when getting in or out (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding")
	float NoiseRadius = 450.0f;

	UPROPERTY(BlueprintAssignable, Category = "Hiding")
	FKamraOnHidingChanged OnHidingChanged;

	UFUNCTION(BlueprintCallable, Category = "Hiding")
	bool Enter(ACharacter* Character);

	UFUNCTION(BlueprintCallable, Category = "Hiding")
	void Leave();

	UFUNCTION(BlueprintPure, Category = "Hiding")
	ACharacter* GetOccupant() const { return Occupant.Get(); }

	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsOccupied() const { return Occupant.IsValid(); }

	/** A creature watched the player get in: it will find them here. Cleared when the player leaves. */
	UPROPERTY(BlueprintReadWrite, Category = "Hiding")
	bool bCompromised = false;

	/** Finds the spot that Character is hiding in, if any. */
	static AKamraHidingSpot* FindSpotOf(const AActor* Character);

	// IInteractable
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	TWeakObjectPtr<ACharacter> Occupant;
	FRotator SavedControlRotation;
};
