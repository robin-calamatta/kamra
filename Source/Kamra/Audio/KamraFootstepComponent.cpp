// KAMRA — plays the owner's footsteps as it walks on the ground.

#include "Audio/KamraFootstepComponent.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Gameplay/KamraNoiseSubsystem.h"

UKamraFootstepComponent::UKamraFootstepComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.0f;
}

bool UKamraFootstepComponent::AccumulateStride(float& Accumulated, float Delta, float Stride)
{
	Accumulated += FMath::Max(0.0f, Delta);
	if (Stride > 0.0f && Accumulated >= Stride)
	{
		Accumulated = FMath::Fmod(Accumulated, Stride);
		return true;
	}
	return false;
}

int32 UKamraFootstepComponent::PickVariation(int32 Count, int32 Previous, FRandomStream& Stream)
{
	if (Count <= 0)
	{
		return INDEX_NONE;
	}
	if (Count == 1)
	{
		return 0;
	}
	int32 Index = Stream.RandRange(0, Count - 2);
	if (Previous >= 0 && Index >= Previous)
	{
		++Index; // skip the previous variation
	}
	return Index;
}

void UKamraFootstepComponent::BeginPlay()
{
	Super::BeginPlay();

	Random.GenerateNewSeed();
	LoadedSounds.Reset();
	for (const TSoftObjectPtr<USoundBase>& Soft : FootstepSounds)
	{
		if (USoundBase* Sound = Soft.LoadSynchronous())
		{
			LoadedSounds.Add(Sound);
		}
	}

	// Footsteps only matter for the locally controlled player.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	SetComponentTickEnabled(LoadedSounds.Num() > 0 && (!Pawn || Pawn->IsLocallyControlled() || !Pawn->GetController()));
}

void UKamraFootstepComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement || !Movement->IsMovingOnGround())
	{
		return;
	}

	const float Speed = Movement->Velocity.Size2D();
	if (Speed < MinSpeed)
	{
		// Standing still: the next step plays half a stride after moving again.
		DistanceSinceStep = FMath::Min(DistanceSinceStep, StrideLength * 0.5f);
		return;
	}

	if (AccumulateStride(DistanceSinceStep, Speed * DeltaTime, StrideLength))
	{
		PlayStep();
	}
}

void UKamraFootstepComponent::PlayStep()
{
	LastIndex = PickVariation(LoadedSounds.Num(), LastIndex, Random);
	if (!LoadedSounds.IsValidIndex(LastIndex))
	{
		return;
	}
	const AActor* Owner = GetOwner();
	const FVector Feet = Owner->GetActorLocation() - FVector(0.0f, 0.0f, 80.0f);
	const float Pitch = 1.0f + Random.FRandRange(-PitchVariation, PitchVariation);
	const ACharacter* Character = Cast<ACharacter>(Owner);
	const bool bCrouched = Character && Character->bIsCrouched;
	const float Speed = Owner->GetVelocity().Size2D();
	const float StepVolume = bCrouched ? Volume * 0.35f : (Speed > LoudSpeed ? Volume * 1.3f : Volume);
	UGameplayStatics::PlaySoundAtLocation(this, LoadedSounds[LastIndex], Feet, StepVolume, Pitch);

	// Creatures hear footsteps: quiet when crouched, loud when running.
	const float Radius = bCrouched ? CrouchNoiseRadius : (Speed > LoudSpeed ? RunNoiseRadius : WalkNoiseRadius);
	UKamraNoiseSubsystem::Report(this, Feet, Radius, GetOwner(), TEXT("Footstep"));
}
