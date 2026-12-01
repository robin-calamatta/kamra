// Copyright Epic Games, Inc. All Rights Reserved.

#include "KamraGameMode.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Kamra.h"
#include "KamraCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Save/KamraProfile.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UI/KamraHUD.h"

#define LOCTEXT_NAMESPACE "Kamra"

AKamraGameMode::AKamraGameMode()
{
	// KAMRA canvas HUD: focus dot, interaction prompt, messages, inventory, pause menu
	HUDClass = AKamraHUD::StaticClass();
	DeathSting = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Death_Sting.SFX_Death_Sting")));
}

void AKamraGameMode::StartPlay()
{
	Super::StartPlay();
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->ApplySettings();
	}
}

void AKamraGameMode::HandlePlayerCaught(AActor* Killer)
{
	if (bPlayerDead || bEnding)
	{
		return;
	}
	bPlayerDead = true;
	UE_LOG(LogKamra, Display, TEXT("Player caught by %s."), *GetNameSafe(Killer));

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (AKamraCharacter* Character = PC ? Cast<AKamraCharacter>(PC->GetPawn()) : nullptr)
	{
		Character->SetControlLocked(true);
		if (Killer)
		{
			// Look at what caught you, briefly.
			const FVector Eye = Character->GetActorLocation() + FVector(0, 0, Character->BaseEyeHeight);
			PC->SetControlRotation((Killer->GetActorLocation() + FVector(0, 0, 120.0f) - Eye).Rotation());
		}
	}
	if (!DeathSting.IsNull() && FPackageName::DoesPackageExist(DeathSting.ToSoftObjectPath().GetLongPackageName()))
	{
		if (USoundBase* Sting = DeathSting.LoadSynchronous())
		{
			UGameplayStatics::PlaySound2D(this, Sting);
		}
	}
	if (AKamraHUD* HUD = PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->bGameplayUIHidden = true;
		HUD->FadeTo(1.0f, 1.2f);
		HUD->ShowCard(LOCTEXT("DeathTitle", "Checked out."), LOCTEXT("DeathSub", "What you carried stays here. What you secured goes with you."));
	}

	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->RecordDeath();
	}
	GetWorldTimerManager().SetTimer(FlowTimer, this, &AKamraGameMode::RestartExpedition, DeathCardSeconds, false);
}

void AKamraGameMode::HandleSliceComplete()
{
	if (bPlayerDead || bEnding)
	{
		return;
	}
	bEnding = true;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (AKamraCharacter* Character = PC ? Cast<AKamraCharacter>(PC->GetPawn()) : nullptr)
	{
		Character->SetControlLocked(true);
		if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
		{
			Profile->SecureEvidence(Character->GetInventoryComponent());
			Profile->RecordSliceComplete();
		}
	}
	if (AKamraHUD* HUD = PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->bGameplayUIHidden = true;
		HUD->FadeTo(1.0f, 3.0f);
		HUD->ShowCard(LOCTEXT("EndTitle", "ARRIVAL: 1974.   DEPARTURE: ________"), LOCTEXT("EndSub", "The front desk will keep your room ready."));
	}
	GetWorldTimerManager().SetTimer(FlowTimer, this, &AKamraGameMode::ReturnToTitle, 10.0f, false);
}

void AKamraGameMode::RestartExpedition()
{
	GetWorldTimerManager().ClearTimer(FlowTimer);
	const FString Map = UGameplayStatics::GetCurrentLevelName(this, /*bRemovePrefixString*/ true);
	UGameplayStatics::OpenLevel(this, FName(*Map));
}

void AKamraGameMode::ReturnToTitle()
{
	GetWorldTimerManager().ClearTimer(FlowTimer);
	if (FPackageName::DoesPackageExist(TitleLevel.ToString()))
	{
		UGameplayStatics::OpenLevel(this, TitleLevel);
	}
	else
	{
		RestartExpedition();
	}
}

#undef LOCTEXT_NAMESPACE
