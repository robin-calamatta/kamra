// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "KamraPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
struct FInputKeyEventArgs;
class UKamraMenuInputComponent;

/**
 *  Simple first person Player Controller
 *  Manages the input mapping context.
 *  Overrides the Player Camera Manager class.
 */
UCLASS(abstract, config="Game")
class KAMRA_API AKamraPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	AKamraPlayerController();

protected:

	/** Menu navigation and pause (runtime Enhanced Input actions) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UKamraMenuInputComponent> MenuInput;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

	/** Tracks whether the last key came from a gamepad, so prompts show the right glyph */
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

public:

	/** Console: save a checkpoint now (QA / debugging) */
	UFUNCTION(Exec)
	void KamraSave();

	/** Console: load the last checkpoint (QA / debugging) */
	UFUNCTION(Exec)
	void KamraLoad();

	/** Console: visual QA. Visits fixed viewpoints and saves screenshots to Saved/Screenshots/KamraTour. Pass 1 to quit afterwards. */
	UFUNCTION(Exec)
	void KamraPhotoTour(int32 QuitWhenDone = 0);

	/** Console: QA autoplay of the slice in the real level. Mode: "" (full run) or "death". Quit: 1 to quit afterwards. */
	UFUNCTION(Exec)
	void KamraAutoplay(const FString& Mode, int32 QuitWhenDone = 0);

	/** QA: jump the story to a night (0..4; 5 = night 5 with every document found), reload the hotel, optionally photo-tour it. */
	UFUNCTION(Exec)
	void KamraSetStage(int32 Stage, int32 PhotoTour = 0);

	/** QA: ride the lift from the ground floor to the third, then take the stairs back down; logs PASS/FAIL for each. */
	UFUNCTION(Exec)
	void KamraTestTravel(int32 QuitWhenDone = 0);
};
