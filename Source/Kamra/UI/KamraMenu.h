// KAMRA — tiny canvas menu model shared by the pause menu and the title screen (keyboard + controller).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "KamraMenu.generated.h"

class UKamraProfileSubsystem;

UENUM(BlueprintType)
enum class EKamraMenuInput : uint8
{
	Up,
	Down,
	Left,
	Right,
	Confirm,
	Back
};

struct KAMRA_API FKamraMenuItem
{
	FText Label;
	/** Optional value shown after the label (sliders, toggles). */
	TFunction<FText()> Value;
	TFunction<void()> OnConfirm;
	/** Optional left/right adjustment (-1 / +1). */
	TFunction<void(int32)> OnAdjust;
	TFunction<bool()> IsVisible;
	/** Lift panels: what is engraved on the button ("G", "2", the doors sign); empty: drawn as a line under the panel. */
	FText Button;

	bool Visible() const { return !IsVisible || IsVisible(); }
};

struct KAMRA_API FKamraMenuPage
{
	FText Title;
	/** Optional long text (documents, dialogue), word-wrapped above the items. */
	FText Body;
	FText Footer;
	TArray<FKamraMenuItem> Items;
	int32 Selected = 0;
	/** Called on Back; if unset, Back pops the page (unless it is the root and bRootCanClose is false). */
	TFunction<void()> OnBack;
	bool bRootCanClose = true;
	/** Drawn as a lift car's brass panel (round buttons, a floor dial) instead of a list. */
	bool bLiftPanel = false;
	/** Lift panels: which storey the dial's needle points at (0 = G). */
	int32 DialStorey = 0;
	int32 DialStoreys = 4;
};

/** Stack of pages with a selection. Pure data + input; drawing is done by AKamraMenuHUD. */
struct KAMRA_API FKamraMenu
{
	TArray<FKamraMenuPage> Stack;

	bool IsOpen() const { return Stack.Num() > 0; }
	void Push(FKamraMenuPage Page);
	void Pop();
	void Close() { Stack.Reset(); }
	FKamraMenuPage* Top() { return Stack.Num() ? &Stack.Last() : nullptr; }

	/** Returns true if the input was used. Fires callbacks. */
	bool HandleInput(EKamraMenuInput Input);

	/** Moves the selection to the next visible item in Direction. */
	static void MoveSelection(FKamraMenuPage& Page, int32 Direction);

	/** Builds the shared "Guest Services" settings page. */
	static FKamraMenuPage MakeSettingsPage(UKamraProfileSubsystem* Profile, FKamraMenu* Owner = nullptr);

	/** The controls, keyboard and mouse beside controller (read-only). */
	static FKamraMenuPage MakeControlsPage(FKamraMenu* Owner);
};

/** HUD base that owns a menu and draws it; the title and in-game HUDs style it differently. */
UCLASS()
class KAMRA_API AKamraMenuHUD : public AHUD
{
	GENERATED_BODY()

public:
	FKamraMenu Menu;

	/** Multiplies the menu's text and panel size (the in-game HUD reads bigger than the title card). */
	float MenuTextScale = 1.0f;

	/** Routed from the player controller's menu input. Returns true if consumed. */
	virtual bool HandleMenuInput(EKamraMenuInput Input);

	/** Pause / Escape pressed. Default: Back if open. */
	virtual void HandlePauseInput();

	/** Called when the menu opens or closes so the controller can switch input modes. */
	virtual void OnMenuOpenChanged(bool bOpen);

	UFUNCTION(BlueprintPure, Category = "Menu")
	bool IsMenuOpen() const { return Menu.IsOpen(); }

protected:
	/** Draws the top page as a panel. */
	void DrawMenuPanel(float X, float Y, float Width, const FLinearColor& Paper, const FLinearColor& Ink, const FLinearColor& Accent, bool bCardStyle);

	UPROPERTY(Transient)
	TObjectPtr<UFont> MenuFont;

	UPROPERTY(Transient)
	TObjectPtr<UFont> MenuTitleFont;

	void EnsureFonts();
	bool bWasOpen = false;
	void SyncOpenState();
};
