// KAMRA — the slice's horror director: authored beats, quiet-period pacing, dread, and the escape.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gameplay/KamraNurseryPuzzle.h"
#include "AI/KamraStiltwalker.h"
#include "KamraHorrorDirector.generated.h"

class AKamraDoor;
class AKamraPickup;
class AKamraInteractProp;
class AKamraEventTrigger;
class UAudioComponent;
class USoundBase;

/**
 * Story beats for the vertical slice:
 *  arrival -> lobby doors shut behind you -> ring the bell, a knock answers from 311 (the key) -> Room 312 opens and the
 *  Stiltwalker wakes -> toys, the hollow wall, the second exit -> the 1974 photograph -> the front doors unlatch: run.
 * Between beats it keeps long quiet stretches, with the odd distant knock, and raises a dread bed as the creature nears.
 * Also applies the persistent profile on start (secured evidence, permanent discoveries).
 */
UCLASS()
class AKamraHorrorDirector : public AActor
{
	GENERATED_BODY()

public:
	AKamraHorrorDirector();

	// ---- Cast (set by the level builder)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	TObjectPtr<AKamraStiltwalker> Creature;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	FVector CreatureSpawn = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	TObjectPtr<AKamraNurseryPuzzle> Nursery;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	TObjectPtr<AKamraDoor> Room312Door;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	TArray<TObjectPtr<AKamraDoor>> EntranceDoors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	TObjectPtr<AKamraPickup> KeyPickup;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	TObjectPtr<AKamraPickup> PhotoPickup;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	TArray<TObjectPtr<AKamraPickup>> ToyPickups;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	TObjectPtr<AKamraInteractProp> Bell;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	TArray<TObjectPtr<AKamraEventTrigger>> Triggers;

	/** Where the answering knock comes from when the bell is rung (Room 311). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	FVector BellAnswerLocation = FVector::ZeroVector;

	/** Far-off places distant knocks come from. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	TArray<FVector> KnockLocations;

	// ---- Sound
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Audio")
	TArray<TObjectPtr<USoundBase>> KnockSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Audio")
	TObjectPtr<USoundBase> DreadBed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Audio")
	TObjectPtr<USoundBase> ScareSting;

	/** 2D heartbeat that rises with tension (above half). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Audio")
	TObjectPtr<USoundBase> Heartbeat;

	/** Lights that stutter when the creature is near (and very rarely on their own). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Lights")
	TArray<TObjectPtr<class APointLight>> FlickerLights;

	/** Within this distance of the creature a light stutters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Lights")
	float FlickerRadius = 700.0f;

	/** Chance per light per director tick (4 a second) that it starts a short burst of blinks on its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Lights", meta = (ClampMin = "0", ClampMax = "1"))
	float IdleFlickerChance = 0.015f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Audio")
	TObjectPtr<USoundBase> FlickerSound;

	/** 2D held breath while the player hides. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Audio")
	TObjectPtr<USoundBase> HideBreath;

	// ---- Pacing
	/** Seconds after Room 312 opens before the Stiltwalker appears. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Pacing")
	float CreatureWakeDelay = 25.0f;

	/** Arrival card override (expeditions set these). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	FText ArrivalTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director")
	FText ArrivalSubtitle;

	/** The hotel after the first night: doors stay shut, the Attendant waits, the Stiltwalker sleeps. */
	UFUNCTION(BlueprintPure, Category = "Director")
	bool IsHubMode() const { return bHubMode; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Director|Pacing")
	FVector2D QuietKnockInterval = FVector2D(70.0f, 140.0f);

	/** Current tension 0..1 (creature distance and state). */
	UFUNCTION(BlueprintPure, Category = "Director")
	float GetIntensity() const { return Intensity; }

	UFUNCTION(BlueprintPure, Category = "Director")
	bool IsFinale() const { return bFinale; }

	/** Raise a named beat (also used by tests). */
	UFUNCTION(BlueprintCallable, Category = "Director")
	void HandleEvent(FName EventName, AActor* Source);

	UFUNCTION()
	void HandleRoom312Unlocked(AKamraDoor* Door, AActor* Opener);

	UFUNCTION()
	void HandleNurseryStage(EKamraNurseryStage Stage);

	UFUNCTION()
	void HandlePhotoTaken(AKamraPickup* Pickup, AActor* Collector);

	UFUNCTION()
	void HandleCaught(AActor* Victim);

	UFUNCTION()
	void HandleCreatureState(EKamraCreatureState OldState, EKamraCreatureState NewState);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void StartExpedition();
	void WakeCreature();
	void StartFinale();
	void PlayKnock(const FVector& Location, const FText& Caption);
	APawn* PlayerPawn() const;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> DreadAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> HeartAudio;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> HideBreathAudio;

	void TickFlicker(float DeltaSeconds);
	TArray<float> BaseIntensities;
	TArray<float> FlickerBurst;
	float FlickerSoundCooldown = 0.0f;

	float Intensity = 0.0f;
	float NextQuietKnock = 0.0f;
	int32 LastKnockIndex = INDEX_NONE;
	bool bStarted = false;
	bool bCreatureWoken = false;
	bool bFinale = false;
	bool bBellAnswered = false;
	int32 BellRings = 0;
	bool bBellBurst = false;
	/** Rung once too often: something comes out of the lobby's far corner, flat out, straight at you. */
	void BellBurst();
	bool bHubMode = false;
	FTimerHandle WakeTimer;
	FTimerHandle BeatTimer;
	FRandomStream Random;

private:
	/** The drive up the pass, over black (first arrival only). */
	void PlayOpening(class AKamraHUD* HUD, float Seconds);

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> OpeningWind;
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> OpeningCar;
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> OpeningWipers;
};
