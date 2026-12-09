// KAMRA — minimal canvas HUD: focus dot, interaction prompt, messages, inventory list.

#pragma once

#include "CoreMinimal.h"
#include "UI/KamraMenu.h"
#include "KamraHUD.generated.h"

class UFont;

/**
 * Drawn with the canvas so it works without any widget assets.
 * A UMG version can replace it later; the data comes from the player's components.
 */
UCLASS(Blueprintable)
class KAMRA_API AKamraHUD : public AKamraMenuHUD
{
	GENERATED_BODY()

public:
	AKamraHUD();

	/** Aged cream, from the brief's palette. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	FLinearColor TextColor = FLinearColor(0.93f, 0.88f, 0.76f, 1.0f);

	/** Antique gold, used for key glyphs and headings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	FLinearColor AccentColor = FLinearColor(0.80f, 0.62f, 0.25f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	bool bShowFocusDot = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD", meta = (ClampMin = 0.5, Units = "s"))
	float DefaultMessageDuration = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	TObjectPtr<UFont> Font;

	/** Show a short line of text near the bottom of the screen. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ShowMessage(const FText& Message, float Duration = -1.0f);

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ToggleInventory() { bInventoryOpen = !bInventoryOpen; }

	UFUNCTION(BlueprintPure, Category = "HUD")
	bool IsInventoryOpen() const { return bInventoryOpen; }

	/** Show a message on the HUD of whoever controls Actor, if it's a local player. */
	static void ShowMessageFor(const AActor* Actor, const FText& Message, float Duration = -1.0f);

	/** True if the last button pressed came from a gamepad (switches prompt glyphs). */
	void SetUsingGamepad(bool bGamepad) { bUsingGamepad = bGamepad; }

	virtual void DrawHUD() override;

	// ---- Accessibility captions ("[knocking, far away]"); shown only if the setting is on.
	static void ShowCaptionFor(const UObject* WorldContext, const FText& Caption);

	/** Plays the recorded line for this text, if there is one (VO_<namespace>_<key>), and returns true if it did. */
	static bool SpeakFor(const UObject* WorldContext, const FText& Line);

	/** All in-game text is drawn this much larger (captions, notes, prompts, cards, the objective, menus). */
	static constexpr float TextScale = 1.75f;

	// ---- Full-screen cards and fades (death, ending, transitions)
	/** Fade the screen to Alpha (0 clear, 1 black) over Seconds. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void FadeTo(float Alpha, float Seconds);

	/** Big centred text over the fade (empty texts clear it). */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ShowCard(const FText& Title, const FText& Subtitle);

	UFUNCTION(BlueprintPure, Category = "HUD")
	float GetFadeAlpha() const { return FadeAlpha; }

	// ---- Pause menu
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void OpenPauseMenu();

	/** "What you carry": everything in your pockets, as a menu page (pause menu). */
	void OpenCarriedPage();

	/** The controls, as a quiet panel that fades away after Seconds (the start of a stay). */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ShowControlsHint(float Seconds = 16.0f);

	/** Plays captioned story plates over everything (the night cutscenes); OnDone runs when they end or are skipped. */
	void PlayCutscene(const TArray<struct FKamraIntroPlate>& Plates, TFunction<void()> OnDone);

	bool IsCutscenePlaying() const { return Cutscene != nullptr; }

	/** Lines describing what you carry (items, then fuses for the box), for the inventory views. */
	TArray<FString> CarriedLines() const;

	/** Opens a menu page (pauses the game, takes menu input). */
	void OpenMenu(const FKamraMenuPage& Page);

	void CloseMenu();

	virtual void HandlePauseInput() override;
	virtual void OnMenuOpenChanged(bool bOpen) override;

	/** Hide gameplay UI (cards, cutaways). */
	UPROPERTY(BlueprintReadWrite, Category = "HUD")
	bool bGameplayUIHidden = false;

private:
	void DrawHidingOverlay();
	void DrawFadeAndCard();
	void DrawStamina();
	void DrawFear();
	float FearPhase = 0.0f;

	float FadeAlpha = 0.0f;
	float FadeFrom = 0.0f;
	float FadeTarget = 0.0f;
	double FadeStart = 0.0;
	float FadeDuration = 0.0f;
	FText CardTitle;
	FText CardSubtitle;
	double CardStart = 0.0;

	struct FTimedMessage
	{
		FText Text;
		double ExpireTime = 0.0;
		double Duration = 0.0;
	};

	void DrawFocusAndPrompt();
	void DrawMessages();
	void DrawInventory();
	void DrawControlsHint();
	UPROPERTY(Transient) TObjectPtr<class UKamraIntro> Cutscene;
	TFunction<void()> CutsceneDone;
	double ControlsHintStart = -1.0;
	float ControlsHintSeconds = 0.0f;
	void DrawShadowedText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale = 1.0f);

	/** The note in your pocket (top left), and noticing when it has rewritten itself. */
	void DrawObjective();
	/** The lift's brass panel (FKamraMenuPage::bLiftPanel). */
	void DrawLiftPanel();
	float ObjectiveTimer = 0.0f;
	int32 ObjectiveStage = -1;
	float ObjectiveFlash = 0.0f;
	/** 0..1: how visible the fear trace is (it fades in only when frightened). */
	float FearShown = 0.0f;

	/** The next concrete step (UI/KamraGuide), under the note, and a faint marker towards it when it is new or you are lost. */
	void DrawGuide(float X, float Y, float Scale);
	void DrawGuideMarker(const FVector& Target, float Alpha);
	float GuideTimer = 0.0f;
	FName GuideId;
	FText GuideText;
	FVector GuideTarget = FVector::ZeroVector;
	bool bGuideHasTarget = false;
	bool bGuideSearch = false;
	/** Seconds the marker still shows; time since the player last got noticeably closer; the closest they have been. */
	float GuideMarkerTime = 0.0f;
	float GuideLostTime = 0.0f;
	float GuideBestDistance = BIG_NUMBER;
	UFont* GetHUDFont() const;

	TArray<FTimedMessage> Messages;
	bool bInventoryOpen = false;
	bool bUsingGamepad = false;

	/** The line being spoken (one at a time). */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> CurrentVoice;

	/** Which dialogue body was last voiced (so a page is spoken once, when it changes). */
	FString LastSpokenBody;
};
