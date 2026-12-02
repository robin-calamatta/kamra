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
#include "Game/KamraRun.h"
#include "Components/SkyLightComponent.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "Debug/KamraAutoplay.h"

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
	if (UKamraRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UKamraRunSubsystem>() : nullptr)
	{
		if (Run->bQAStoryAutoplay)
		{
			FActorSpawnParameters Params;
			Params.bDeferConstruction = true;
			if (AKamraAutoplay* Autoplay = GetWorld()->SpawnActor<AKamraAutoplay>(AKamraAutoplay::StaticClass(), FTransform::Identity, Params))
			{
				Autoplay->Mode = TEXT("story");
				Autoplay->bQuitWhenDone = Run->bQAQuitWhenDone;
				Autoplay->FinishSpawning(FTransform::Identity);
			}
		}
	}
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
	GetWorldTimerManager().SetTimer(FlowTimer, this, &AKamraGameMode::TravelAfterDeath, DeathCardSeconds, false);
}

void AKamraGameMode::TravelAfterDeath()
{
	UKamraRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UKamraRunSubsystem>() : nullptr;
	if (!Run)
	{
		RestartExpedition();
		return;
	}
	UGameplayStatics::OpenLevel(this, Run->AfterDeath());
}

void AKamraGameMode::HandleEnding(FName Ending)
{
	if (bEnding)
	{
		return;
	}
	bEnding = true;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (AKamraCharacter* Character = PC ? Cast<AKamraCharacter>(PC->GetPawn()) : nullptr)
	{
		Character->SetControlLocked(true);
	}
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->GetProfile()->Endings.Add(Ending);
		Profile->Save();
	}
	const bool bDeparture = Ending == TEXT("Departure");
	const TCHAR* Music = bDeparture ? TEXT("/Game/Kamra/Audio/SFX/MUS_Ending_Departure") : TEXT("/Game/Kamra/Audio/SFX/MUS_Ending_Residency");
	if (FPackageName::DoesPackageExist(Music))
	{
		if (USoundBase* Track = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s.%s"), Music, *FPackageName::GetShortName(Music))))
		{
			UGameplayStatics::PlaySound2D(this, Track);
		}
	}
	if (AKamraHUD* HUD = PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->bGameplayUIHidden = true;
		HUD->FadeTo(1.0f, 4.0f);
		if (bDeparture)
		{
			if (USoundBase* Doors = LoadObject<USoundBase>(nullptr, TEXT("/Game/Kamra/Audio/SFX/SFX_Ending_DoorsOpen_Dawn.SFX_Ending_DoorsOpen_Dawn")))
			{
				UGameplayStatics::PlaySound2D(this, Doors);
			}
			// Step out onto the porch, facing the road, as the sky warms.
			if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
			{
				Pawn->SetActorLocation(FVector(0, -900, 100), false, nullptr, ETeleportType::TeleportPhysics);
				PC->SetControlRotation(FRotator(5, -90, 0));
			}
			for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
			{
				It->GetLightComponent()->SetIntensity(1.6f);
				It->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.78f, 0.7f));
			}
			HUD->FadeTo(0.0f, 0.1f);
			FTimerHandle Fade;
			TWeakObjectPtr<AKamraHUD> WeakHUD(HUD);
			GetWorldTimerManager().SetTimer(Fade, FTimerDelegate::CreateWeakLambda(this, [WeakHUD]() { if (WeakHUD.IsValid()) { WeakHUD->FadeTo(1.0f, 6.0f); } }), 6.0f, false);
			HUD->ShowCard(LOCTEXT("DepartTitle", "DEPARTURE: this morning."),
				LOCTEXT("DepartSub", "The doors open onto snow and a clear road. In the mirror, every window of the hotel is lit, and someone is waving."));
		}
		else
		{
			HUD->ShowCard(LOCTEXT("ResideTitle", "GUESTS: 1.  STAFF: 1."),
				LOCTEXT("ResideSub", "The pen is warm. Behind the desk hangs a uniform in your size. The bell rings, and you know exactly who it is for."));
		}
	}
	GetWorldTimerManager().SetTimer(FlowTimer, this, &AKamraGameMode::ReturnToTitle, 16.0f, false);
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
		HUD->ShowCard(LOCTEXT("EndTitle", "ARRIVAL: 1974.   DEPARTURE: ________"), LOCTEXT("EndSub", "The doors open onto the lobby. Someone is waiting at the front desk."));
	}
	// The first night is over; the hotel becomes the hub (the Attendant is at the desk).
	FTimerHandle Hub;
	GetWorldTimerManager().SetTimer(FlowTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		UGameplayStatics::OpenLevel(this, UKamraRunSubsystem::HotelLevel);
	}), 9.0f, false);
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
