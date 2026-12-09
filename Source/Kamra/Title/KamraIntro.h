// KAMRA — the intro: what the Bellwether was, and the letter that brings you back to it (Docs/INTRO.md).
//
// Plays on the title screen after Check In, before the hotel loads (where the drive up the pass takes over).
// Captioned plates over the dark lobby, with the storm, a far-off waltz that stops, a clock, and the letter typed out
// and read aloud. Hold E / gamepad A to skip, or press Esc.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "KamraIntro.generated.h"

class UCanvas;
class UAudioComponent;
class USoundBase;
class APlayerController;

/** One plate of the intro. */
struct FKamraIntroPlate
{
	/** Small spaced capitals above the text (a place, a date). May be empty. */
	FText Dateline;
	/** The text. Letter plates are typed out and read aloud (VO_KamraIntro_<key>). */
	FText Body;
	/** Optional quieter line that fades in halfway through. */
	FText Afterthought;
	/** Typed on a dark sheet, left-aligned, and voiced. */
	bool bLetter = false;
	/** Seconds fully on screen (stretched to fit the voice, if there is one). */
	float Hold = 7.0f;
	/** Audio cue when the plate starts: None, Waltz (far off, fades in), Cut (the waltz stops; the clock), Quiet. */
	FName Cue;
};

UCLASS()
class KAMRA_API UKamraIntro : public UObject
{
	GENERATED_BODY()

public:
	/** The plates, in order. */
	static TArray<FKamraIntroPlate> Plates();

	/** False for automated runs (autoplay, photo tour, -NoIntro, -unattended). */
	static bool ShouldPlay();

	/** Nominal running time in seconds (before voice stretching). */
	static float NominalSeconds();

	/** The short cutscene that opens a later night (Stage 1..4: Nights 2..5): what has happened, and why you are still here. */
	static TArray<FKamraIntroPlate> NightPlates(int32 Stage);

	void Start(APlayerController* InPlayer);

	/** Plays any list of plates (the night cutscenes, in the hotel). */
	void StartPlates(APlayerController* InPlayer, const TArray<FKamraIntroPlate>& InPlates);

	/** Advances by Dt and draws over the whole canvas. Returns false once finished (the screen is left black). */
	bool Draw(UCanvas* Canvas, float Dt);

	/** Ends it now (audio fades, a short black hold). */
	void Skip();

	bool IsRunning() const { return bRunning; }

private:
	void BeginPlate(int32 Index);
	UAudioComponent* PlayLoop(const TCHAR* Name, float Volume, float FadeIn);
	USoundBase* LoadSound(const FString& Name) const;
	void DrawPlate(UCanvas* Canvas, float UIScale);
	void DrawSkipHint(UCanvas* Canvas, float UIScale);

	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Wind;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Waltz;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Clock;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Voice;

	TWeakObjectPtr<APlayerController> Player;
	TArray<FKamraIntroPlate> List;
	int32 Current = -1;
	float PlateTime = 0.0f;
	float PlateHold = 0.0f;
	float NextKey = 0.0f;
	int32 LastTyped = 0;
	float HoldToSkip = 0.0f;
	float Flicker = 0.0f;
	/** Seconds into the closing black (negative = not closing yet). */
	float Outro = -1.0f;
	float Elapsed = 0.0f;
	/** Seconds into the plate (after its fade-in) when the afterthought appears and is spoken; negative = the old timing. */
	float AfterAt = -1.0f;
	UPROPERTY(Transient) TObjectPtr<USoundBase> AfterLine;
	bool bAfterSpoken = false;
	/** The recorded line for a plate's text (VO_<namespace>_<key>), or null. */
	USoundBase* LineFor(const FText& Text) const;
	bool bRunning = false;
};
