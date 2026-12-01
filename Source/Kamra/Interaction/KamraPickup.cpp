// KAMRA — an item lying in the world that the player can take.

#include "Interaction/KamraPickup.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Inventory/KamraItemData.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraCheckpointSubsystem.h"
#include "UI/KamraHUD.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "Kamra"

AKamraPickup::AKamraPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Mesh->SetGenerateOverlapEvents(false);

	// Greybox default: a small 15 cm cube.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
		Mesh->SetRelativeScale3D(FVector(0.15f));
	}
}

void AKamraPickup::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (ItemData && ItemData->PickupMesh && Mesh)
	{
		Mesh->SetStaticMesh(ItemData->PickupMesh);
	}
}

FKamraInventoryItem AKamraPickup::GetItem() const
{
	return ItemData ? FKamraInventoryItem::FromData(ItemData) : Item;
}

bool AKamraPickup::CanInteract_Implementation(AActor* Interactor) const
{
	return GetItem().IsValid() && !IsActorBeingDestroyed();
}

void AKamraPickup::Interact_Implementation(AActor* Interactor)
{
	UKamraInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UKamraInventoryComponent>() : nullptr;
	const FKamraInventoryItem Given = GetItem();
	if (!Inventory || !Inventory->AddItem(Given))
	{
		AKamraHUD::ShowMessageFor(Interactor, LOCTEXT("PickupFull", "You can't carry any more."));
		return;
	}

	USoundBase* Sound = PickupSound ? PickupSound.Get() : (ItemData ? ItemData->PickupSound.Get() : nullptr);
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}

	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (UKamraCheckpointSubsystem* Checkpoints = GameInstance->GetSubsystem<UKamraCheckpointSubsystem>())
		{
			Checkpoints->NotePickupTaken(GetFName());
		}
	}

	AKamraHUD::ShowMessageFor(Interactor, FText::Format(LOCTEXT("PickedUp", "Picked up: {0}"), Given.DisplayName));
	OnPickedUp.Broadcast(this, Interactor);
	Destroy();
}

FText AKamraPickup::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return FText::Format(LOCTEXT("PickupPrompt", "{0} {1}"), PromptVerb, GetItem().DisplayName);
}

void AKamraPickup::SetInteractionFocus_Implementation(bool bFocused)
{
	if (Mesh)
	{
		Mesh->SetRenderCustomDepth(bFocused);
	}
}

#undef LOCTEXT_NAMESPACE
