// KAMRA — minimal canvas HUD: focus dot, interaction prompt, messages, inventory list.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "KamraHUD.generated.h"

class UFont;

/**
 * Drawn with the canvas so it works without any widget assets.
 * A UMG version can replace it later; the data comes from the player's components.
 */
UCLASS(Blueprintable)
class KAMRA_API AKamraHUD : public AHUD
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

private:
	struct FTimedMessage
	{
		FText Text;
		double ExpireTime = 0.0;
		double Duration = 0.0;
	};

	void DrawFocusAndPrompt();
	void DrawMessages();
	void DrawInventory();
	void DrawShadowedText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale = 1.0f);
	UFont* GetHUDFont() const;

	TArray<FTimedMessage> Messages;
	bool bInventoryOpen = false;
	bool bUsingGamepad = false;
};
