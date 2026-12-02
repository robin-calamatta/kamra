// KAMRA — hinged door that can be locked with a key item.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interaction/Interactable.h"
#include "KamraDoor.generated.h"

class UStaticMeshComponent;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKamraDoorStateSignature, AKamraDoor*, Door, bool, bOpen);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKamraDoorActorSignature, AKamraDoor*, Door, AActor*, Interactor);

/**
 * Swinging door. The leaf is attached to a hinge component that rotates around Z.
 * Default meshes are engine cubes sized to a 100 x 5 x 220 cm leaf, so it works before art exists.
 */
UCLASS(Blueprintable)
class KAMRA_API AKamraDoor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraDoor();

	// --- Components ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	/** Optional frame mesh. Stays still. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> FrameMesh;

	/** Rotates to open the door. Place it on the hinge edge. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> LeafMesh;

	// --- Tuning ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door", meta = (ClampMin = 10, ClampMax = 180, Units = "deg"))
	float OpenAngle = 95.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door", meta = (ClampMin = 1, Units = "deg/s"))
	float OpenSpeed = 120.0f;

	/** Swing away from whoever opens it (feels natural; avoids hitting the player). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	bool bOpenAwayFromInteractor = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	bool bStartOpen = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Lock")
	bool bLocked = false;

	/** Item that unlocks this door. Leave empty for a door that can't be unlocked by the player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Lock", meta = (Categories = "Item"))
	FGameplayTag RequiredKeyTag;

	/** Remove the key from the inventory when it's used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Lock")
	bool bConsumeKey = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Text")
	FText OpenPrompt = NSLOCTEXT("Kamra", "DoorOpen", "Open");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Text")
	FText ClosePrompt = NSLOCTEXT("Kamra", "DoorClose", "Close");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Text")
	FText LockedPrompt = NSLOCTEXT("Kamra", "DoorTry", "Try door");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Text")
	FText UnlockPrompt = NSLOCTEXT("Kamra", "DoorUnlock", "Unlock");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Text")
	FText LockedMessage = NSLOCTEXT("Kamra", "DoorLockedMsg", "It's locked.");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Audio")
	TObjectPtr<USoundBase> OpenSound;

	/** How far creatures hear this door open or close (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Sound")
	float DoorNoiseRadius = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Audio")
	TObjectPtr<USoundBase> CloseSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Audio")
	TObjectPtr<USoundBase> LockedSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Audio")
	TObjectPtr<USoundBase> UnlockSound;

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Door")
	FKamraDoorStateSignature OnDoorStateChanged;

	/** Someone tried the door while it was locked (hook scares and audio cues here). */
	UPROPERTY(BlueprintAssignable, Category = "Door")
	FKamraDoorActorSignature OnLockedAttempt;

	UPROPERTY(BlueprintAssignable, Category = "Door")
	FKamraDoorActorSignature OnUnlocked;

	// --- API ---

	UFUNCTION(BlueprintCallable, Category = "Door")
	void SetOpen(bool bOpen, AActor* Opener = nullptr, bool bInstant = false);

	UFUNCTION(BlueprintCallable, Category = "Door")
	void Unlock(AActor* Opener = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Door")
	void Lock();

	UFUNCTION(BlueprintPure, Category = "Door")
	bool IsOpen() const { return bIsOpen; }

	UFUNCTION(BlueprintPure, Category = "Door")
	bool IsLocked() const { return bLocked; }

	UFUNCTION(BlueprintPure, Category = "Door")
	bool IsMoving() const { return !FMath::IsNearlyEqual(CurrentAngle, TargetAngle); }

	UFUNCTION(BlueprintPure, Category = "Door")
	float GetCurrentAngle() const { return CurrentAngle; }

	UFUNCTION(BlueprintPure, Category = "Door")
	float GetTargetAngle() const { return TargetAngle; }

	/** True if Interactor carries the key for this door. */
	UFUNCTION(BlueprintPure, Category = "Door")
	bool HasKey(const AActor* Interactor) const;

	// IInteractable
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual void SetInteractionFocus_Implementation(bool bFocused) override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void ApplyAngle(float Angle);
	float ComputeOpenSign(const AActor* Opener) const;
	void PlayDoorSound(USoundBase* Sound) const;

	bool bIsOpen = false;
	float CurrentAngle = 0.0f;
	float TargetAngle = 0.0f;
};
