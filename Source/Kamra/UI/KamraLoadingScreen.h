// KAMRA — loading screens: black-and-white noir police plates of the Bellwether (the chalk outlines live here, never
// on the hotel floors), and while you wait, red blood splatters across the photograph one after another.
//
// Every level change goes through UKamraLoadingScreen::OpenLevel: the plate fades in over the game, the level opens
// under it, and it stays a moment in the new level before fading away. That works in the editor (Play) as well as in
// a packaged game, where the movie player also shows it during the load itself.
// Plates: T_Loading_01..12, splatters: T_BloodSplat_01..06 (Tools/Textures/make_loading_noir.py).

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Styling/SlateBrush.h"
#include "KamraLoadingScreen.generated.h"

class UTexture2D;
class SKamraLoadingWidget;

UCLASS()
class KAMRA_API UKamraLoadingScreen : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Opens a level behind a loading plate. Use this instead of UGameplayStatics::OpenLevel. */
	static void OpenLevel(const UObject* WorldContext, FName Level, const FString& Options = FString());

	/** Shows a plate for Seconds without changing level (the boot: credits, a plate while the title settles, the menu). */
	static void ShowPlate(const UObject* WorldContext, float Seconds);

	/** True while a plate is on screen (or a level is on its way). */
	static bool IsShowing(const UObject* WorldContext);

	/** Seconds the plate shows before the level opens, and after it has loaded. */
	static constexpr float LeadIn = 1.4f;
	static constexpr float Linger = 2.2f;

private:
	void Begin(FName Level, const FString& Options);
	void BeginLoad(const FString& MapName);
	void EndLoad(UWorld* World);
	bool TickOverlay(float DeltaSeconds);
	void AttachOverlay(UWorld* World);
	void DetachOverlay();

	UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Photos;
	UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Splats;
	TSharedPtr<FSlateBrush> PhotoBrush;
	TArray<TSharedPtr<FSlateBrush>> SplatBrushes;
	TSharedPtr<SKamraLoadingWidget> Overlay;
	TWeakObjectPtr<class UGameViewportClient> OverlayViewport;
	FTSTicker::FDelegateHandle TickHandle;
	FName PendingLevel;
	FString PendingOptions;
	double ShowTime = 0.0;
	double OpenAt = 0.0;
	double HideAt = 0.0;
	bool bWaitingForMap = false;
	int32 Next = 0;
};
