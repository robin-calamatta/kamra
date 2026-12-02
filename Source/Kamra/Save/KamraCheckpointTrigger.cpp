// KAMRA — saves a checkpoint when the player walks through.

#include "Save/KamraCheckpointTrigger.h"

#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "Save/KamraCheckpointSubsystem.h"
#include "UI/KamraHUD.h"

AKamraCheckpointTrigger::AKamraCheckpointTrigger()
{
	PrimaryActorTick.bCanEverTick = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	Box->SetBoxExtent(FVector(100.0f, 100.0f, 100.0f));
	Box->SetCollisionProfileName(UCollisionProfile::DefaultProjectile_ProfileName);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Box->SetGenerateOverlapEvents(true);
	Box->OnComponentBeginOverlap.AddDynamic(this, &AKamraCheckpointTrigger::HandleOverlap);
}

void AKamraCheckpointTrigger::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled() || (bTriggerOnce && bTriggered))
	{
		return;
	}

	const UGameInstance* GameInstance = GetGameInstance();
	UKamraCheckpointSubsystem* Checkpoints = GameInstance ? GameInstance->GetSubsystem<UKamraCheckpointSubsystem>() : nullptr;
	if (Checkpoints && Checkpoints->SaveCheckpoint(Pawn))
	{
		bTriggered = true;
		if (bShowMessage)
		{
			AKamraHUD::ShowMessageFor(Pawn, NSLOCTEXT("Kamra", "CheckpointReached", "Checkpoint."));
		}
	}
}
