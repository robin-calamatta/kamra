// KAMRA — a place the player can hide (wardrobe, under a bed).

#include "Gameplay/KamraHidingSpot.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Gameplay/KamraNoiseSubsystem.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "Kamra"

AKamraHidingSpot::AKamraHidingSpot()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	Volume->SetupAttachment(Root);
	Volume->SetBoxExtent(FVector(40.0f, 40.0f, 60.0f));
	Volume->SetCollisionProfileName(TEXT("NoCollision"));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	ViewPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ViewPoint"));
	ViewPoint->SetupAttachment(Root);

	ExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ExitPoint"));
	ExitPoint->SetupAttachment(Root);

	HidePrompt = LOCTEXT("Hide", "Hide");
}

AKamraHidingSpot* AKamraHidingSpot::FindSpotOf(const AActor* Character)
{
	if (!Character || !Character->GetWorld())
	{
		return nullptr;
	}
	for (TActorIterator<AKamraHidingSpot> It(Character->GetWorld()); It; ++It)
	{
		if (It->GetOccupant() == Character)
		{
			return *It;
		}
	}
	return nullptr;
}

bool AKamraHidingSpot::CanInteract_Implementation(AActor* Interactor) const
{
	return !IsOccupied() && Cast<ACharacter>(Interactor) != nullptr && !FindSpotOf(Interactor);
}

void AKamraHidingSpot::Interact_Implementation(AActor* Interactor)
{
	Enter(Cast<ACharacter>(Interactor));
}

FText AKamraHidingSpot::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return HidePrompt;
}

bool AKamraHidingSpot::Enter(ACharacter* Character)
{
	if (!Character || IsOccupied() || FindSpotOf(Character))
	{
		return false;
	}
	Occupant = Character;
	bCompromised = false;

	if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}
	Character->SetActorEnableCollision(false);

	// Put the camera at the view point.
	FVector CameraOffset(0.0f, 0.0f, Character->BaseEyeHeight);
	if (const UCameraComponent* Camera = Character->FindComponentByClass<UCameraComponent>())
	{
		CameraOffset = Camera->GetComponentLocation() - Character->GetActorLocation();
	}
	Character->SetActorLocation(ViewPoint->GetComponentLocation() - CameraOffset, false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* Controller = Character->GetController())
	{
		SavedControlRotation = Controller->GetControlRotation();
		Controller->SetControlRotation(ViewPoint->GetComponentRotation());
	}

	if (EnterSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, EnterSound, GetActorLocation());
	}
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), NoiseRadius, Character, TEXT("Hide"));
	OnHidingChanged.Broadcast(this, true);
	return true;
}

void AKamraHidingSpot::Leave()
{
	ACharacter* Character = Occupant.Get();
	Occupant.Reset();
	bCompromised = false;
	if (!Character)
	{
		return;
	}

	const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
	Character->SetActorLocation(ExitPoint->GetComponentLocation() + FVector(0.0f, 0.0f, HalfHeight), false, nullptr, ETeleportType::TeleportPhysics);
	Character->SetActorEnableCollision(true);
	if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}
	if (AController* Controller = Character->GetController())
	{
		Controller->SetControlRotation(FRotator(0.0f, ExitPoint->GetComponentRotation().Yaw, 0.0f));
	}

	if (ExitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ExitSound, GetActorLocation());
	}
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), NoiseRadius, Character, TEXT("Hide"));
	OnHidingChanged.Broadcast(this, false);
}

void AKamraHidingSpot::EndPlay(const EEndPlayReason::Type Reason)
{
	if (IsOccupied() && Reason == EEndPlayReason::Destroyed)
	{
		Leave();
	}
	Super::EndPlay(Reason);
}

#undef LOCTEXT_NAMESPACE
