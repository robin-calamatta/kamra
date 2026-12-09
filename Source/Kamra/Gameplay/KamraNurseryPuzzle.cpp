// KAMRA — Room 312 "The Nursery": return the toys, find the hollow wall, the second exit appears.

#include "Gameplay/KamraNurseryPuzzle.h"

#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Gameplay/KamraNoiseSubsystem.h"
#include "Interaction/KamraDoor.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UI/KamraHUD.h"

#define LOCTEXT_NAMESPACE "Kamra"

namespace
{
	void SetupClickVolume(UBoxComponent* Box)
	{
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	void SetActorPresent(AActor* Actor, bool bPresent)
	{
		if (Actor)
		{
			Actor->SetActorHiddenInGame(!bPresent);
			Actor->SetActorEnableCollision(bPresent);
		}
	}

	void ShowToLocalPlayer(const UObject* Context, const FText& Message, float Duration = 5.0f)
	{
		if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(Context, 0))
		{
			AKamraHUD::ShowMessageFor(Pawn, Message, Duration);
		}
	}
}

// ---------------------------------------------------------------- Toy socket

AKamraToySocket::AKamraToySocket()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(10.0f, 10.0f, 10.0f));
	SetupClickVolume(Volume);

	ToyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ToyMesh"));
	ToyMesh->SetupAttachment(Volume);
	ToyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ToyName = LOCTEXT("Toy", "toy");
}

void AKamraToySocket::BeginPlay()
{
	Super::BeginPlay();
	ToyMesh->SetVisibility(bFilled);
}

bool AKamraToySocket::HasToy(const AActor* Interactor) const
{
	const UKamraInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UKamraInventoryComponent>() : nullptr;
	return Inventory && RequiredTag.IsValid() && Inventory->HasItemWithTag(RequiredTag);
}

bool AKamraToySocket::CanInteract_Implementation(AActor* Interactor) const
{
	return !bFilled;
}

FText AKamraToySocket::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return HasToy(Interactor)
		? FText::Format(LOCTEXT("ReturnToy", "Put back the {0}"), ToyName)
		: LOCTEXT("ToyGap", "Look");
}

void AKamraToySocket::Interact_Implementation(AActor* Interactor)
{
	if (bFilled)
	{
		return;
	}
	if (!HasToy(Interactor))
	{
		AKamraHUD::ShowMessageFor(Interactor, FText::Format(LOCTEXT("ToyMissing", "A clean shape in the dust. A {0} used to stand here."), ToyName));
		return;
	}
	if (UKamraInventoryComponent* Inventory = Interactor->FindComponentByClass<UKamraInventoryComponent>())
	{
		Inventory->RemoveItemByTag(RequiredTag, 1);
	}
	Fill();
}

void AKamraToySocket::Fill()
{
	if (bFilled)
	{
		return;
	}
	bFilled = true;
	ToyMesh->SetVisibility(true);
	if (PlaceSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PlaceSound, GetActorLocation(), 0.6f);
	}
	OnFilled.Broadcast(this);
}

// ---------------------------------------------------------------- Knock panel

AKamraKnockPanel::AKamraKnockPanel()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(4.0f, 60.0f, 60.0f));
	SetupClickVolume(Volume);
}

FText AKamraKnockPanel::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return LOCTEXT("Knock", "Knock");
}

void AKamraKnockPanel::Interact_Implementation(AActor* Interactor)
{
	if (!bEnabled)
	{
		return;
	}
	if (USoundBase* Sound = bHollow ? HollowSound : SolidSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), 700.0f, Interactor, TEXT("Knock"));
	if (!bHollow)
	{
		AKamraHUD::ShowMessageFor(Interactor, LOCTEXT("Solid", "Solid. The scratching is somewhere else."), 3.0f);
	}
	OnKnocked.Broadcast(this, bHollow);
}

// ---------------------------------------------------------------- Puzzle

AKamraNurseryPuzzle::AKamraNurseryPuzzle()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKamraNurseryPuzzle::BeginPlay()
{
	Super::BeginPlay();
	for (AKamraToySocket* Socket : Sockets)
	{
		if (Socket)
		{
			Socket->OnFilled.AddUniqueDynamic(this, &AKamraNurseryPuzzle::HandleSocketFilled);
		}
	}
	for (AKamraKnockPanel* Panel : Panels)
	{
		if (Panel)
		{
			Panel->OnKnocked.AddUniqueDynamic(this, &AKamraNurseryPuzzle::HandleKnock);
		}
	}
	ApplyStage(/*bAnnounce*/ false);
}

int32 AKamraNurseryPuzzle::GetToysReturned() const
{
	int32 Count = 0;
	for (const AKamraToySocket* Socket : Sockets)
	{
		Count += (Socket && Socket->IsFilled()) ? 1 : 0;
	}
	return Count;
}

void AKamraNurseryPuzzle::HandleSocketFilled(AKamraToySocket* Socket)
{
	const int32 Returned = GetToysReturned();
	if (bRestoring)
	{
		return;
	}
	if (Stage == EKamraNurseryStage::ReturnToys && Returned >= Sockets.Num() && Sockets.Num() > 0)
	{
		SetStage(EKamraNurseryStage::ListenToWalls);
	}
	else if (Stage == EKamraNurseryStage::ReturnToys)
	{
		ShowToLocalPlayer(this, FText::Format(LOCTEXT("ToyBack", "{0} of {1}. The scratching pauses, then carries on."), Returned, Sockets.Num()), 3.5f);
	}
}

void AKamraNurseryPuzzle::HandleKnock(AKamraKnockPanel* Panel, bool bHollow)
{
	if (Stage == EKamraNurseryStage::ListenToWalls && bHollow)
	{
		SetStage(EKamraNurseryStage::SecondExit);
	}
}

void AKamraNurseryPuzzle::SetStage(EKamraNurseryStage NewStage)
{
	if (NewStage == Stage)
	{
		return;
	}
	Stage = NewStage;
	ApplyStage(/*bAnnounce*/ !bRestoring);
	OnStageChanged.Broadcast(Stage);
}

void AKamraNurseryPuzzle::ApplyStage(bool bAnnounce)
{
	const bool bRevealed = Stage >= EKamraNurseryStage::SecondExit;
	for (AKamraKnockPanel* Panel : Panels)
	{
		if (Panel)
		{
			Panel->bEnabled = Stage == EKamraNurseryStage::ListenToWalls;
		}
	}
	for (AActor* Actor : HideOnReveal)
	{
		SetActorPresent(Actor, !bRevealed);
	}
	for (AActor* Actor : ShowOnReveal)
	{
		SetActorPresent(Actor, bRevealed);
	}
	SetActorPresent(SecretDoor, bRevealed);
	if (bRevealed && SecretDoor)
	{
		// The second exit was built with its own greybox leaf, whose pivot is not on the hinge: it hung off the frame
		// and could not be opened. Hang a proper leaf on it, the same as the room's own door (same frame, same hinge).
		const AKamraDoor* Reference = nullptr;
		float Best = BIG_NUMBER;
		for (TActorIterator<AKamraDoor> It(GetWorld()); It; ++It)
		{
			if (*It == SecretDoor || !It->LeafMesh || !It->LeafMesh->GetStaticMesh() || It->LeafMesh->GetStaticMesh() == SecretDoor->LeafMesh->GetStaticMesh())
			{
				continue;
			}
			const float D = FVector::Dist(It->GetActorLocation(), SecretDoor->GetActorLocation());
			if (D < Best) { Best = D; Reference = *It; }
		}
		if (Reference && SecretDoor->LeafMesh)
		{
			SecretDoor->LeafMesh->SetStaticMesh(Reference->LeafMesh->GetStaticMesh());
			SecretDoor->LeafMesh->SetRelativeTransform(Reference->LeafMesh->GetRelativeTransform());
			for (int32 Slot = 0; Slot < Reference->LeafMesh->GetNumMaterials(); ++Slot)
			{
				SecretDoor->LeafMesh->SetMaterial(Slot, Reference->LeafMesh->GetMaterial(Slot));
			}
			SecretDoor->LeafMesh->SetCollisionProfileName(Reference->LeafMesh->GetCollisionProfileName());
			SecretDoor->bLocked = false;
		}
	}

	// The scratching follows the puzzle: walls -> hollow panel -> silence.
	if (ScratchSound)
	{
		if (Stage == EKamraNurseryStage::ListenToWalls)
		{
			for (const AKamraKnockPanel* Panel : Panels)
			{
				if (Panel && Panel->bHollow)
				{
					ScratchSound->SetActorLocation(Panel->GetActorLocation());
				}
			}
		}
		if (UAudioComponent* Audio = ScratchSound->FindComponentByClass<UAudioComponent>())
		{
			if (bRevealed)
			{
				Audio->FadeOut(1.5f, 0.0f);
			}
		}
	}

	if (!bAnnounce)
	{
		return;
	}
	switch (Stage)
	{
	case EKamraNurseryStage::ListenToWalls:
		if (ToysReturnedSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ToysReturnedSound, GetActorLocation());
		}
		ShowToLocalPlayer(this, LOCTEXT("AllToys", "Everything is back where it belongs. The scratching gathers in one wall."), 6.0f);
		break;
	case EKamraNurseryStage::SecondExit:
		if (RevealSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, RevealSound, SecretDoor ? SecretDoor->GetActorLocation() : GetActorLocation());
		}
		ShowToLocalPlayer(this, LOCTEXT("Reveal", "There is a door in the wall. There was no door in the wall."), 6.0f);
		break;
	default:
		break;
	}
}

#undef LOCTEXT_NAMESPACE
