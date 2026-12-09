// KAMRA — title screen "Night Desk": registration-card menu, slow drift, and one quiet wrongness per visit.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "UI/KamraMenu.h"
#include "KamraTitle.generated.h"

class UKamraMenuInputComponent;
class USoundBase;
class ACameraActor;

/** Title HUD: the menu drawn as a cream registration card. */
UCLASS()
class KAMRA_API AKamraTitleHUD : public AKamraMenuHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	/** Draws text in the blood alphabet (T_BloodFont_2K), centred on X. Returns the width drawn. */
	float DrawBloodText(const FString& Text, float CentreX, float Y, float LetterH, float Jitter);
	virtual bool HandleMenuInput(EKamraMenuInput Input) override;
	virtual void HandlePauseInput() override;

	/** Builds the root card. */
	void OpenCard();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title")
	TSoftObjectPtr<USoundBase> KeySound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title")
	TSoftObjectPtr<USoundBase> BellSound;

	AKamraTitleHUD();

private:
	void PlaySoft(const TSoftObjectPtr<USoundBase>& Sound, float Volume = 1.0f);
	/** 0 = new story, 1 = continue story, 2 = Night Shift (one random room), 3 = Endless Stay. */
	void Begin(int32 Mode);
	/** Leaves the title for the chosen mode (after the intro, for a new story). */
	void Launch(int32 Mode);
	void DrawFade();

	/** The backstory intro, after Check In (Title/KamraIntro.h). */
	UPROPERTY(Transient) TObjectPtr<class UKamraIntro> Intro;

	float FadeAlpha = 1.0f;
	/** The opening credits, once per launch: seconds into them (negative = done). */
	float CreditsTime = 0.0f;
	float TitleTime = 0.0f;
	float NextFlash = 6.0f;
	float Flash = 0.0f;
	UPROPERTY(Transient) TObjectPtr<class UTexture2D> BloodFont;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> Drone;
	float FadeTarget = 0.0f;
	bool bLeaving = false;
};

/** Title controller: menu input only, view through the title camera. */
UCLASS()
class KAMRA_API AKamraTitlePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AKamraTitlePlayerController();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UKamraMenuInputComponent> MenuInput;

	virtual void Tick(float DeltaSeconds) override;

	/** Console: visual QA screenshot of the title screen (with the card). Pass 1 to quit afterwards. */
	UFUNCTION(Exec)
	void KamraPhotoTour(int32 QuitWhenDone = 0);

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> TitleCamera;

	FVector CameraStart = FVector::ZeroVector;
	float DriftTime = 0.0f;
};

/**
 * Title game mode: no pawn. Counts title visits and applies at most one changed detail per visit
 * (never on the first launch). Scene actors are found by tag: TitleCamera, TitleBell, TitleKey312, TitlePhone, TitleLamp.
 */
UCLASS()
class KAMRA_API AKamraTitleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AKamraTitleGameMode();

	/** The hotel level opened by Check In / Return to Room. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title")
	FName HotelLevel = TEXT("/Game/Kamra/Maps/L_Hotel");

	/** Which variation (0 = none) this visit shows; exposed for tests. */
	static int32 ChooseVariation(int32 TitleVisits, int32 Deaths);

	UFUNCTION(BlueprintPure, Category = "Title")
	int32 GetVariation() const { return Variation; }

protected:
	virtual void StartPlay() override;

private:
	void ApplyVariation();
	int32 Variation = 0;
};
