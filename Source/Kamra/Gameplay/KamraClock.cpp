// KAMRA — a wall clock whose hands move. Its second-hand tick can, rarely, go backwards.

#include "Gameplay/KamraClock.h"

#include "Components/StaticMeshComponent.h"

AKamraClock::AKamraClock()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.0f; // a clock moves once a second

	Face = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Face"));
	SetRootComponent(Face);
	HourHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HourHand"));
	HourHand->SetupAttachment(Face);
	HourHand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MinuteHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MinuteHand"));
	MinuteHand->SetupAttachment(Face);
	MinuteHand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKamraClock::HandAngles(float Hours, float& OutHourDeg, float& OutMinuteDeg)
{
	const float Wrapped = FMath::Fmod(FMath::Fmod(Hours, 12.0f) + 12.0f, 12.0f);
	OutHourDeg = Wrapped * 30.0f;
	OutMinuteDeg = FMath::Fmod(Wrapped * 360.0f, 360.0f);
}

void AKamraClock::ApplyTime(float Hours)
{
	float HourDeg = 0.0f;
	float MinuteDeg = 0.0f;
	HandAngles(Hours, HourDeg, MinuteDeg);
	// The face looks along local +Y; hands point up (+Z) at 12 and turn clockwise as seen from the front.
	HourHand->SetRelativeRotation(FRotator(HourDeg, 0.0f, 0.0f));
	MinuteHand->SetRelativeRotation(FRotator(MinuteDeg, 0.0f, 0.0f));
}

void AKamraClock::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds * TimeScale;
	if (bSometimesBackwards)
	{
		NextGlitch -= DeltaSeconds;
		if (NextGlitch <= 0.0f)
		{
			GlitchOffset -= 2.0f / 3600.0f; // two seconds back, once
			NextGlitch = FMath::FRandRange(60.0f, 120.0f);
		}
	}
	ApplyTime(StartHour + Elapsed / 3600.0f + GlitchOffset);
}
