// KAMRA — fear. A meter (0..1) that rises with what is happening to you (something near, something hunting you, the
// dark with the torch off, running, being startled) and falls when you are safe, lit and still, or hidden.
// High fear makes the place worse: your heart and breath, heavier bleeding, faster creatures, warped music, and the
// lights going out for a moment with something standing where there was nothing.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KamraFear.generated.h"

class UAudioComponent;
class APointLight;
class AKamraDoor;

UCLASS()
class KAMRA_API AKamraFearDirector : public AActor
{
	GENERATED_BODY()

public:
	AKamraFearDirector();

	/** 0 (calm) .. 1 (terrified). 0 when there is no director. */
	static float Level(const UObject* WorldContext);
	/** A fright: adds to the meter at once (it settles back over time). */
	static void Startle(const UObject* WorldContext, float Amount);
	static AKamraFearDirector* Get(const UObject* WorldContext);

	/** A door has just been opened by the player: if something is waiting behind it, it screams and reaches for you. */
	static void DoorOpened(AKamraDoor* Door, AActor* Opener);

	/** QA: force a blackout scare now. */
	void BlinkNow();

	float GetFear() const { return Fear; }
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	float Fear = 0.0f;
	float Spike = 0.0f;
	float Sample = 0.0f;
	float Target = 0.0f;
	float NextBlink = 45.0f;
	float BlinkLeft = 0.0f;
	bool bWarped = false;

	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Heart;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Breath;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Dread;
	UPROPERTY(Transient) TObjectPtr<AActor> Apparition;

	struct FDimmed { TWeakObjectPtr<APointLight> Light; float Intensity; };
	TArray<FDimmed> Dimmed;
	TMap<TWeakObjectPtr<AActor>, FVector> BaseSpeeds;

	float ComputeTarget() const;
	void ApplyToCreatures();
	void StartBlink();
	void EndBlink();
};
