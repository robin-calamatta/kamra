// Copyright Epic Games, Inc. All Rights Reserved.

#include "KamraGameMode.h"
#include "UI/KamraLoadingScreen.h"
#include "Gameplay/KamraFear.h"
#include "Gameplay/KamraNightmareFX.h"
#include "Gameplay/KamraStoryActors.h"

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
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Debug/KamraAutoplay.h"
#include "Debug/KamraPhotoTour.h"
#include "HAL/IConsoleManager.h"
#include "Title/KamraIntro.h"

#define LOCTEXT_NAMESPACE "Kamra"

AKamraGameMode::AKamraGameMode()
{
	// KAMRA canvas HUD: focus dot, interaction prompt, messages, inventory, pause menu
	HUDClass = AKamraHUD::StaticClass();
	DeathSting = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Death_Sting.SFX_Death_Sting")));
}

namespace KamraGameModeLocal
{
	TAutoConsoleVariable<int32> CVarEditorBoot(TEXT("Kamra.EditorBoot"), 1,
		TEXT("1: pressing Play in the editor on the hotel goes through the game's own start (credits, loading plate, title menu, intro). 0: straight into the hotel."));
}

bool AKamraGameMode::RedirectEditorStartToTitle()
{
	// Play in the editor on L_Hotel used to drop you straight into the hotel, skipping the credits, the title menu and the
	// backstory intro. A direct editor start now goes through the front door like the real game. Anything that came
	// through the game (OpenLevel marks the stay), automated runs, -KamraDirect and Kamra.EditorBoot 0 stay where they are.
	UWorld* World = GetWorld();
	UKamraRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UKamraRunSubsystem>() : nullptr;
	if (!World || !World->IsPlayInEditor() || !Run || Run->bStayChecked || KamraGameModeLocal::CVarEditorBoot.GetValueOnGameThread() == 0
		|| FParse::Param(FCommandLine::Get(), TEXT("KamraDirect")) || !UKamraIntro::ShouldPlay()
		|| !FPackageName::DoesPackageExist(TitleLevel.ToString()))
	{
		return false;
	}
	const FString Map = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	if (!Map.EndsWith(TEXT("/L_Hotel")))
	{
		return false;
	}
	UE_LOG(LogKamra, Display, TEXT("Editor start on the hotel: going through the title first (Kamra.EditorBoot 0 or -KamraDirect to skip)."));
	UKamraLoadingScreen::OpenLevel(this, TitleLevel);
	return true;
}

void AKamraGameMode::StartPlay()
{
	if (RedirectEditorStartToTitle())
	{
		return; // nothing in the hotel begins play; the loading plate covers it until the title is in
	}
	Super::StartPlay();
	GetWorld()->SpawnActor<AKamraFearDirector>(AKamraFearDirector::StaticClass(), FTransform::Identity);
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
	}
	if (AKamraHUD* HUD = PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->bGameplayUIHidden = true;
	}
	// Several creatures report the player they caught, not themselves: find what actually did it, the nearest of them.
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!Killer || Killer == Me)
	{
		static const TCHAR* Kinds[] = { TEXT("Stiltwalker"), TEXT("Shear"), TEXT("Choir"), TEXT("Drowned"), TEXT("Hollow"), TEXT("Familiar"), TEXT("Watcher"), TEXT("Creature") };
		float Best = 1500.0f;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (*It == Me || !Me) { continue; }
			const FString ClassName = It->GetClass()->GetName();
			bool bKind = false;
			for (const TCHAR* K : Kinds) { bKind |= ClassName.Contains(K); }
			const float D = bKind ? FVector::Dist(It->GetActorLocation(), Me->GetActorLocation()) : Best;
			if (D < Best) { Best = D; Killer = *It; }
		}
	}
	// You see its face: a low light on it, the only light there is.
	if (Killer && Killer != Me)
	{
		if (UPointLightComponent* Face = NewObject<UPointLightComponent>(Killer))
		{
			Face->SetupAttachment(Killer->GetRootComponent());
			Face->SetIntensityUnits(ELightUnits::Candelas);
			Face->SetIntensity(9.0f);
			Face->SetAttenuationRadius(260.0f);
			Face->SetLightColor(FLinearColor(1.0f, 0.62f, 0.45f));
			Face->SetCastShadows(true);
			Face->RegisterComponent();
			DeathFaceLight = Face;
		}
	}
	// The last two seconds: you turn towards it, it is on you, in your face, and the sounds you make.
	DeathKiller = Killer;
	DeathStartRotation = PC ? PC->GetControlRotation() : FRotator::ZeroRotator;
	DeathElapsed = 0.0f;
	DeathBeat = 0;
	auto Play = [this](const TCHAR* Name, float Volume)
	{
		if (USoundBase* Sound = FKamraNightmare::Sound(Name)) { UGameplayStatics::PlaySound2D(this, Sound, Volume, FMath::FRandRange(0.93f, 1.07f)); }
	};
	Play(*FString::Printf(TEXT("SFX_Player_Gasp_%02d"), FMath::RandRange(1, 3)), 1.0f);
	GetWorldTimerManager().SetTimer(DeathTimer, this, &AKamraGameMode::TickDeath, 0.016f, true);

	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->RecordDeath();
	}
	GetWorldTimerManager().SetTimer(FlowTimer, this, &AKamraGameMode::TravelAfterDeath, DeathCardSeconds + 1.8f, false);
}

void AKamraGameMode::TickDeath()
{
	const float Dt = 0.016f;
	DeathElapsed += Dt;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AActor* Killer = DeathKiller.Get();
	auto Play = [this](const FString& Name, float Volume)
	{
		if (USoundBase* Sound = FKamraNightmare::Sound(*Name)) { UGameplayStatics::PlaySound2D(this, Sound, Volume, FMath::FRandRange(0.92f, 1.08f)); }
	};
	// Turn to face it (fast, as you would), then the shaking.
	if (PC)
	{
		FRotator Look = DeathStartRotation;
		if (Killer)
		{
			FVector Eye; FRotator View;
			if (FKamraNightmare::PlayerView(this, Eye, View))
			{
				// Look at its head: the top of it, whatever height it is (a crawler, a 2.7 m man).
				FVector Origin, Extent;
				Killer->GetActorBounds(true, Origin, Extent);
				const FVector Head = FVector(Killer->GetActorLocation().X, Killer->GetActorLocation().Y, Origin.Z + Extent.Z * 0.75f);
				Look = (Head - Eye).Rotation();
				if (UPointLightComponent* Face = DeathFaceLight.Get())
				{
					Face->SetWorldLocation(FMath::Lerp(Head, Eye, 0.45f) + FVector(0, 0, -15.0f));
				}
			}
		}
		const float T = FMath::Clamp(DeathElapsed / 0.55f, 0.0f, 1.0f);
		FRotator R = FMath::Lerp(DeathStartRotation, Look, FMath::InterpEaseOut(0.0f, 1.0f, T, 2.5f));
		R.Yaw = FMath::Lerp(DeathStartRotation.Yaw, DeathStartRotation.Yaw + FRotator::NormalizeAxis(Look.Yaw - DeathStartRotation.Yaw), FMath::InterpEaseOut(0.0f, 1.0f, T, 2.5f));
		const float Shake = DeathElapsed > 0.5f ? FMath::Min(1.0f, (DeathElapsed - 0.5f) * 2.0f) * 5.0f : 0.0f;
		R += FRotator(FMath::FRandRange(-Shake, Shake), FMath::FRandRange(-Shake, Shake), FMath::FRandRange(-Shake, Shake) * 2.0f);
		PC->SetControlRotation(R);
	}
	// It comes the last metres, turned to you, right into your face.
	if (Killer && DeathElapsed > 0.3f && DeathElapsed < 1.0f)
	{
		if (const APawn* Me = PC ? PC->GetPawn() : nullptr)
		{
			const FVector To = (Me->GetActorLocation() - Killer->GetActorLocation()) * FVector(1, 1, 0);
			Killer->SetActorRotation(FRotator(0.0f, To.Rotation().Yaw, 0.0f));
			if (To.Size() > 65.0f) { Killer->AddActorWorldOffset(To.GetSafeNormal() * FMath::Min(To.Size() - 65.0f, 1400.0f * Dt)); }
		}
	}
	// The world narrows to it.
	if (PC && PC->PlayerCameraManager && DeathElapsed > 0.45f)
	{
		PC->PlayerCameraManager->SetFOV(FMath::Lerp(PC->PlayerCameraManager->GetFOVAngle(), 58.0f, FMath::Min(1.0f, Dt * 6.0f)));
	}
	if (DeathBeat == 0 && DeathElapsed > 0.25f)
	{
		++DeathBeat;
		Play(FString::Printf(TEXT("SFX_Shriek_%02d"), FMath::RandRange(1, 4)), 1.0f);
	}
	if (DeathBeat == 1 && DeathElapsed > 0.6f)
	{
		++DeathBeat;
		Play(TEXT("SFX_Death_Scream"), 0.9f);
		FKamraFractureFX::Pulse(this, 1.0f);
	}
	if (DeathBeat == 2 && DeathElapsed > 1.75f)
	{
		++DeathBeat;
		Play(FString::Printf(TEXT("SFX_Blood_Gurgle_%02d"), FMath::RandRange(1, 2)), 1.0f);
		if (!DeathSting.IsNull() && FPackageName::DoesPackageExist(DeathSting.ToSoftObjectPath().GetLongPackageName()))
		{
			if (USoundBase* Sting = DeathSting.LoadSynchronous()) { UGameplayStatics::PlaySound2D(this, Sting, 0.8f); }
		}
		if (AKamraHUD* HUD = PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr)
		{
			HUD->FadeTo(1.0f, 1.0f);
		}
	}
	if (DeathBeat == 3 && DeathElapsed > 2.7f)
	{
		++DeathBeat;
		GetWorldTimerManager().ClearTimer(DeathTimer);
		if (AKamraHUD* HUD = PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr)
		{
			HUD->ShowCard(LOCTEXT("DeathTitle", "Checked out."), LOCTEXT("DeathSub", "What you carried stays here. What you secured goes with you."));
		}
	}
}

void AKamraGameMode::TravelAfterDeath()
{
	UKamraRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UKamraRunSubsystem>() : nullptr;
	if (!Run)
	{
		RestartExpedition();
		return;
	}
	UKamraLoadingScreen::OpenLevel(this, Run->AfterDeath());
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
		UKamraLoadingScreen::OpenLevel(this, UKamraRunSubsystem::HotelLevel);
	}), 9.0f, false);
}

void AKamraGameMode::RestartExpedition()
{
	GetWorldTimerManager().ClearTimer(FlowTimer);
	const FString Map = UGameplayStatics::GetCurrentLevelName(this, /*bRemovePrefixString*/ true);
	UKamraLoadingScreen::OpenLevel(this, FName(*Map));
}

void AKamraGameMode::ReturnToTitle()
{
	GetWorldTimerManager().ClearTimer(FlowTimer);
	if (FPackageName::DoesPackageExist(TitleLevel.ToString()))
	{
		UKamraLoadingScreen::OpenLevel(this, TitleLevel);
	}
	else
	{
		RestartExpedition();
	}
}

#undef LOCTEXT_NAMESPACE
