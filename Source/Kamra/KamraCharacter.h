// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "GameplayTagContainer.h"
#include "KamraCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UKamraInteractionComponent;
class UKamraInventoryComponent;
class UKamraFootstepComponent;
class USpotLightComponent;
class USoundBase;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AKamraCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

	/** Finds and uses interactables in front of the camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UKamraInteractionComponent> InteractionComponent;

	/** Carried items */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UKamraInventoryComponent> InventoryComponent;

	/** Plays footsteps while walking */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UKamraFootstepComponent> FootstepComponent;

	/** Hand torch: lights the way, but light carries. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpotLightComponent> Flashlight;

public:
	// ---- Movement tuning (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra|Movement")
	float KamraWalkSpeed = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra|Movement")
	float KamraSprintSpeed = 560.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra|Movement")
	float KamraCrouchSpeed = 140.0f;

	/** Seconds of sprinting from full breath. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra|Movement")
	float StaminaSeconds = 4.5f;

	/** Seconds to recover full breath. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra|Movement")
	float StaminaRecoverySeconds = 7.0f;

	/** Throw speed for bottles (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra|Tools")
	float ThrowSpeed = 1300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra|Tools")
	TSoftObjectPtr<USoundBase> ThrowSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra|Tools")
	TSoftObjectPtr<USoundBase> FlashlightSound;

	UFUNCTION(BlueprintPure, Category = "Kamra|Movement")
	float GetStamina01() const { return Stamina; }

	UFUNCTION(BlueprintPure, Category = "Kamra|Movement")
	bool IsSprinting() const { return bSprinting; }

	UFUNCTION(BlueprintPure, Category = "Kamra|Tools")
	bool IsFlashlightOn() const;

	/** Throws a bottle from the inventory, if carried. Returns true if thrown. */
	UFUNCTION(BlueprintCallable, Category = "Kamra|Tools")
	bool ThrowBottle();

	UFUNCTION(BlueprintCallable, Category = "Kamra|Tools")
	void ToggleFlashlight();

	/** True while in a hiding spot. */
	UFUNCTION(BlueprintPure, Category = "Kamra")
	bool IsHiding() const;

	/** In flood water: slower, louder steps (set by water volumes). */
	UFUNCTION(BlueprintCallable, Category = "Kamra")
	void SetWading(bool bInWater);

	UFUNCTION(BlueprintPure, Category = "Kamra")
	bool IsWading() const { return bWading; }

	/** Freeze/unfreeze all player control (death, cutaways). */
	UFUNCTION(BlueprintCallable, Category = "Kamra")
	void SetControlLocked(bool bLocked) { bControlLocked = bLocked; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	void DoSprintStart();
	void DoSprintEnd();
	void DoCrouchToggle();
	void DoThrow();
	void DoFlashlight();
	void DoNextItem();
	void DoPrevItem();
	/** Put away whatever is in your hand (H / gamepad Y). */
	void DoHolster();
	/** Shows what you are holding (the selected inventory item) in your hand; keeps the selection valid. */
	void UpdateHeldItem();

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RuntimeNextItemAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RuntimePrevItemAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RuntimeHolsterAction;

	/** The item in your hand, drawn in the first-person view. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HeldMesh;

	/** Your body as mirrors see it (never drawn in your own view, casts no shadow). */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ReflectionBody;

	/** Daniel's head, on the animated body (so the reflection walks, and its arms swing, as you do). */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ReflectionHead;
	bool bAnimatedReflection = false;

	/** Your own arms, in your own clothes: a wool overcoat, leather gloves, the torch in your left hand. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ArmTorch;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ArmHand;

	/** Crouching lowers your view (the camera rides the arms, which the capsule does not move). */
	float CrouchDrop = 0.0f;
	FVector ArmsBase = FVector::ZeroVector;
	bool bArmsBaseKnown = false;

	/** What is in your hand, by its tag (empty: nothing). The index follows the tag as the inventory changes. */
	FGameplayTag HeldTag;
	/** The tag the hand mesh was last built for. */
	FGameplayTag ShownTag;
	/** Tells you what you are holding (or that your hands are empty). */
	void AnnounceHeld() const;
	float HeldRefresh = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RuntimeSprintAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RuntimeCrouchAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RuntimeThrowAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RuntimeFlashlightAction;

	float Stamina = 1.0f;
	bool bSprintHeld = false;
	bool bSprinting = false;
	bool bControlLocked = false;
	bool bWading = false;

protected:

	/** Interact Input Action. If empty, a runtime action bound to E / gamepad face-left is created. */
	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> InteractAction;

	/** Toggle Inventory Input Action. If empty, a runtime action bound to Tab / gamepad d-pad up is created. */
	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputAction> InventoryAction;

	/** Mapping context for the interaction actions. If empty, a runtime context is created with the defaults above. */
	UPROPERTY(EditAnywhere, Category ="Input")
	TObjectPtr<UInputMappingContext> InteractionMappingContext;

	/** Priority of InteractionMappingContext */
	UPROPERTY(EditAnywhere, Category ="Input")
	int32 InteractionMappingPriority = 1;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;
	
public:
	AKamraCharacter();

protected:

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	/** Handles interact inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoInteract();

	/** Handles inventory toggle inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoToggleInventory();

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

	/** Creates default interaction input objects if none were assigned */
	void EnsureInteractionInput();

	/** Adds the interaction mapping context for the local player */
	void AddInteractionMappingContext();

	/** Runtime-created input objects (used only when no assets are assigned) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RuntimeInteractAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RuntimeInventoryAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> RuntimeMappingContext;


public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

	/** Returns the interaction component **/
	UKamraInteractionComponent* GetInteractionComponent() const { return InteractionComponent; }

	/** Returns the inventory component **/
	UKamraInventoryComponent* GetInventoryComponent() const { return InventoryComponent; }

	/** Index of the item in your hand (into the inventory's items), or INDEX_NONE when your hands are empty. */
	int32 GetHeldIndex() const;
	/** Hold the item at Index (INDEX_NONE: put everything away). */
	void SelectItem(int32 Index);

};

