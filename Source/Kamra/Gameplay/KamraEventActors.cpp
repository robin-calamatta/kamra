// KAMRA — small authored-event actors: an interactable prop and a one-shot trigger volume.

#include "Gameplay/KamraEventActors.h"

#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/KamraNoiseSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "UI/KamraHUD.h"

#define LOCTEXT_NAMESPACE "Kamra"

AKamraInteractProp::AKamraInteractProp()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(10.0f));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Prompt = LOCTEXT("Use", "Use");
}

void AKamraInteractProp::Interact_Implementation(AActor* Interactor)
{
	if (UseSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, UseSound, GetActorLocation());
	}
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), NoiseRadius, Interactor, EventName);
	if (Lines.Num() > 0)
	{
		AKamraHUD::ShowMessageFor(Interactor, Lines[FMath::Min(UseCount, Lines.Num() - 1)], 4.5f);
	}
	++UseCount;
	OnEvent.Broadcast(EventName, Interactor);
}

AKamraEventTrigger::AKamraEventTrigger()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	Box->SetBoxExtent(FVector(100.0f));
	Box->SetCollisionProfileName(TEXT("Trigger"));
	Box->SetGenerateOverlapEvents(true);
	Box->OnComponentBeginOverlap.AddDynamic(this, &AKamraEventTrigger::HandleOverlap);
	SetActorHiddenInGame(true);
}

void AKamraEventTrigger::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (Pawn && Pawn->IsPlayerControlled())
	{
		Fire(OtherActor);
	}
}

void AKamraEventTrigger::Fire(AActor* Pawn)
{
	if (bOnce && bFired)
	{
		return;
	}
	bFired = true;
	OnEvent.Broadcast(EventName, Pawn);
}

#undef LOCTEXT_NAMESPACE
