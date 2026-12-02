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
#include "Debug/KamraPhotoTour.h"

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
		if (Run->bQAPhotoTourOnLoad)
		{
			Run->bQAPhotoTourOnLoad = false;
			FActorSpawnParameters TourParams;
			TourParams.bDeferConstruction = true;
			if (AKamraPhotoTour* Tour = GetWorld()->SpawnActor<AKamraPhotoTour>(AKamraPhotoTour::StaticClass(), FTransform::Identity, TourParams))
			{
				Tour->bQuitWhenDone = true;
				Tour->FinishSpawning(FTransform::Identity);
			}
		}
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
	// Four endings (Docs/STORY.md). None of them says what was real.
	const bool bAcceptance = Ending == TEXT("Acceptance") || Ending == TEXT("Departure");
	const bool bFire = Ending == TEXT("Fire");
	const bool bSecret = Ending == TEXT("MissingPatient");
	const TCHAR* Music = bAcceptance ? TEXT("/Game/Kamra/Audio/SFX/MUS_Ending_Departure")
		: (bSecret ? TEXT("/Game/Kamra/Audio/SFX/MUS_Piano_Motif") : TEXT("/Game/Kamra/Audio/SFX/MUS_Ending_Residency"));
	if (FPackageName::DoesPackageExist(Music))
	{
		if (USoundBase* Track = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s.%s"), Music, *FPackageName::GetShortName(Music))))
		{
			UGameplayStatics::PlaySound2D(this, Track);
		}
	}
	auto Sky = [this](float Intensity, const FLinearColor& Color)
	{
		for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
		{
			It->GetLightComponent()->SetIntensity(Intensity);
			It->GetLightComponent()->SetLightColor(Color);
		}
	};
	if (AKamraHUD* HUD = PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->bGameplayUIHidden = true;
		HUD->FadeTo(1.0f, 4.0f);
		TWeakObjectPtr<AKamraHUD> WeakHUD(HUD);
		auto FadeOutLater = [this, WeakHUD](float Delay, float Seconds)
		{
			FTimerHandle Fade;
			GetWorldTimerManager().SetTimer(Fade, FTimerDelegate::CreateWeakLambda(this, [WeakHUD, Seconds]() { if (WeakHUD.IsValid()) { WeakHUD->FadeTo(1.0f, Seconds); } }), Delay, false);
		};
		if (bAcceptance)
		{
			// A: out into the snow, to Charlotte. "I'm sorry. I should have come back."
			if (USoundBase* Doors = LoadObject<USoundBase>(nullptr, TEXT("/Game/Kamra/Audio/SFX/SFX_Ending_DoorsOpen_Dawn.SFX_Ending_DoorsOpen_Dawn")))
			{
				UGameplayStatics::PlaySound2D(this, Doors);
			}
			if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
			{
				Pawn->SetActorLocation(FVector(0, -900, 100), false, nullptr, ETeleportType::TeleportPhysics);
				PC->SetControlRotation(FRotator(-8, -90, 0));
			}
			Sky(1.2f, FLinearColor(0.85f, 0.88f, 1.0f));
			HUD->FadeTo(0.0f, 0.1f);
			FadeOutLater(7.0f, 6.0f);
			// The closing shot: a small room, tea, Evelyn. "I remember now." And in the glass...
			FTimerHandle Closing;
			GetWorldTimerManager().SetTimer(Closing, FTimerDelegate::CreateWeakLambda(this, [WeakHUD]()
			{
				if (WeakHUD.IsValid())
				{
					WeakHUD->ShowCard(LOCTEXT("ClosingTitle", "\"I remember now.\""),
						LOCTEXT("ClosingSub", "A small room. Snow at the window. Evelyn puts down a cup of tea and takes your hand.\nIn the glass, far off, the lights of a great hotel come on, one window at a time. It is not outside. It is the reflection of the room.\nBehind your reflection, very tall, someone is standing in a bell captain's cap."));
				}
			}), 13.0f, false);
			HUD->ShowCard(LOCTEXT("AcceptTitle", "\"I'm sorry. I should have come back.\""),
				LOCTEXT("AcceptSub", "Her hand is cold, and real enough. The snow falls gently. Behind you, one by one, the hotel's lights go out.\n\nPATIENT 014 HAS AGREED TO TREATMENT."));
		}
		else if (bFire)
		{
			// C: he burns it down. It is still standing.
			Sky(3.0f, FLinearColor(1.0f, 0.35f, 0.12f));
			HUD->FadeTo(0.0f, 0.2f);
			FadeOutLater(4.0f, 2.0f);
			HUD->ShowCard(LOCTEXT("FireTitle", "THE FIRE"),
				LOCTEXT("FireSub", "Evelyn, Voss and Charlotte in the corridors, each telling you something different. You get out. You fall in the snow.\n\nThe hotel is still standing. There is no fire. Somewhere close, a heart monitor. Then silence."));
		}
		else if (bSecret)
		{
			// D: the second entry.
			HUD->ShowCard(LOCTEXT("SecretTitle", "\"You finally found me.\""),
				LOCTEXT("SecretSub", "PATIENT 015 - EVELYN MERCER. She is standing behind you, close enough to touch, and you cannot remember which of you was looking after the other."));
		}
		else
		{
			// B: refuse it all, go to your room. The telephone rings. The game begins again.
			HUD->ShowCard(LOCTEXT("LoopTitle", "\"Welcome back, Mr Mercer.\""),
				LOCTEXT("LoopSub", "You lie down on the bed in Room 312. The telephone rings. You know the voice. You always know the voice. Somewhere a car is driving up the pass road in the snow."));
		}
	}
	GetWorldTimerManager().SetTimer(FlowTimer, this, &AKamraGameMode::ReturnToTitle, bAcceptance ? 27.0f : 16.0f, false);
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
		HUD->ShowCard(LOCTEXT("EndTitle", "ARRIVAL: 14.12.1999.   DEPARTURE: ________"), LOCTEXT("EndSub", "The end of the first night. The power is back. Someone is waiting at the front desk who was not there before."));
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
