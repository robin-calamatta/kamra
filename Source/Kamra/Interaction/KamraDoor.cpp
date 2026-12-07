// KAMRA — hinged door that can be locked with a key item.

#include "Interaction/KamraDoor.h"
#include "Gameplay/KamraFear.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UI/KamraHUD.h"
#include "Gameplay/KamraNoiseSubsystem.h"
#include "UObject/ConstructorHelpers.h"

AKamraDoor::AKamraDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	FrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrameMesh"));
	FrameMesh->SetupAttachment(Root);

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Root);

	LeafMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeafMesh"));
	LeafMesh->SetupAttachment(Hinge);
	LeafMesh->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);

	// Greybox default: a 100 x 5 x 220 cm slab whose left edge sits on the hinge.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		LeafMesh->SetStaticMesh(CubeMesh.Object);
		LeafMesh->SetRelativeLocation(FVector(50.0f, 0.0f, 110.0f));
		LeafMesh->SetRelativeScale3D(FVector(1.0f, 0.05f, 2.2f));
	}
}

void AKamraDoor::BeginPlay()
{
	Super::BeginPlay();

	if (bStartOpen)
	{
		SetOpen(true, nullptr, /*bInstant*/ true);
	}
}

void AKamraDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float NewAngle = FMath::FInterpConstantTo(CurrentAngle, TargetAngle, DeltaSeconds, OpenSpeed);
	ApplyAngle(NewAngle);

	if (!IsMoving())
	{
		SetActorTickEnabled(false);
	}
}

void AKamraDoor::ApplyAngle(float Angle)
{
	CurrentAngle = Angle;
	if (Hinge)
	{
		Hinge->SetRelativeRotation(FRotator(0.0f, CurrentAngle, 0.0f));
	}
}

float AKamraDoor::ComputeOpenSign(const AActor* Opener) const
{
	if (!bOpenAwayFromInteractor || !Opener)
	{
		return 1.0f;
	}

	// The leaf spans the door's local X axis; its faces point along local Y.
	// Positive yaw swings the leaf towards +Y, so swing away from the side the instigator stands on.
	const FVector ToInstigator = Opener->GetActorLocation() - GetActorLocation();
	const float Side = FVector::DotProduct(ToInstigator, GetActorRightVector());
	return Side >= 0.0f ? -1.0f : 1.0f;
}

void AKamraDoor::SetOpen(bool bOpen, AActor* Opener, bool bInstant)
{
	if (bOpen == bIsOpen && !bInstant)
	{
		return;
	}

	bIsOpen = bOpen;
	TargetAngle = bOpen ? OpenAngle * ComputeOpenSign(Opener) : 0.0f;
	if (bOpen && !bInstant)
	{
		AKamraFearDirector::DoorOpened(this, Opener);
	}

	if (bInstant)
	{
		ApplyAngle(TargetAngle);
		SetActorTickEnabled(false);
	}
	else
	{
		SetActorTickEnabled(true);
		PlayDoorSound(bOpen ? OpenSound : CloseSound);
		UKamraNoiseSubsystem::Report(this, GetActorLocation(), DoorNoiseRadius, Opener, TEXT("Door"));
	}

	OnDoorStateChanged.Broadcast(this, bIsOpen);
}

void AKamraDoor::Unlock(AActor* Opener)
{
	if (!bLocked)
	{
		return;
	}
	bLocked = false;
	PlayDoorSound(UnlockSound);
	OnUnlocked.Broadcast(this, Opener);
}

void AKamraDoor::Lock()
{
	bLocked = true;
}

bool AKamraDoor::HasKey(const AActor* Interactor) const
{
	if (!Interactor || !RequiredKeyTag.IsValid())
	{
		return false;
	}
	const UKamraInventoryComponent* Inventory = Interactor->FindComponentByClass<UKamraInventoryComponent>();
	return Inventory && Inventory->HasItemWithTag(RequiredKeyTag);
}

bool AKamraDoor::CanInteract_Implementation(AActor* Interactor) const
{
	return true;
}

void AKamraDoor::Interact_Implementation(AActor* Interactor)
{
	if (bLocked)
	{
		if (HasKey(Interactor))
		{
			if (bConsumeKey)
			{
				if (UKamraInventoryComponent* Inventory = Interactor->FindComponentByClass<UKamraInventoryComponent>())
				{
					Inventory->RemoveItemByTag(RequiredKeyTag, 1);
				}
			}
			Unlock(Interactor);
			SetOpen(true, Interactor);
		}
		else
		{
			PlayDoorSound(LockedSound);
			AKamraHUD::ShowMessageFor(Interactor, LockedMessage);
			OnLockedAttempt.Broadcast(this, Interactor);
		}
		return;
	}

	SetOpen(!bIsOpen, Interactor);
}

FText AKamraDoor::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	if (bLocked)
	{
		return HasKey(Interactor) ? UnlockPrompt : LockedPrompt;
	}
	return bIsOpen ? ClosePrompt : OpenPrompt;
}

void AKamraDoor::SetInteractionFocus_Implementation(bool bFocused)
{
	if (LeafMesh)
	{
		LeafMesh->SetRenderCustomDepth(bFocused);
	}
}

void AKamraDoor::PlayDoorSound(USoundBase* Sound) const
{
	if (Sound && GetWorld() && LeafMesh)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, LeafMesh->GetComponentLocation());
	}
}
