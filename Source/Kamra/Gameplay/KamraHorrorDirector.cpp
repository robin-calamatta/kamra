// KAMRA — the slice's horror director: authored beats, quiet-period pacing, dread, and the escape.

#include "Gameplay/KamraHorrorDirector.h"

#include "Game/KamraStory.h"
#include "Misc/CommandLine.h"
#include "KamraCharacter.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Gameplay/KamraEventActors.h"
#include "Gameplay/KamraFear.h"
#include "Gameplay/KamraHallwayEvents.h"
#include "Gameplay/KamraNightmareFX.h"
#include "Gameplay/KamraStoryActors.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Engine/PointLight.h"
#include "Components/LightComponent.h"
#include "Interaction/KamraDoor.h"
#include "Interaction/KamraPickup.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Kamra.h"
#include "KamraGameMode.h"
#include "KamraGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraProfile.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UI/KamraHUD.h"

#include "Title/KamraIntro.h"

#define LOCTEXT_NAMESPACE "Kamra"

namespace KamraDiscovery
{
	const FName Room312Unlocked(TEXT("Room312Unlocked"));
	const FName SecondExit(TEXT("SecondExit"));
}

AKamraHorrorDirector::AKamraHorrorDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

APawn* AKamraHorrorDirector::PlayerPawn() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

void AKamraHorrorDirector::BeginPlay()
{
	Super::BeginPlay();
	Random.GenerateNewSeed();

	for (AKamraEventTrigger* Trigger : Triggers)
	{
		if (Trigger)
		{
			Trigger->OnEvent.AddUniqueDynamic(this, &AKamraHorrorDirector::HandleEvent);
		}
	}
	if (Bell)
	{
		Bell->OnEvent.AddUniqueDynamic(this, &AKamraHorrorDirector::HandleEvent);
	}
	if (Room312Door)
	{
		Room312Door->OnUnlocked.AddUniqueDynamic(this, &AKamraHorrorDirector::HandleRoom312Unlocked);
	}
	if (Nursery)
	{
		Nursery->OnStageChanged.AddUniqueDynamic(this, &AKamraHorrorDirector::HandleNurseryStage);
	}
	if (PhotoPickup)
	{
		PhotoPickup->OnPickedUp.AddUniqueDynamic(this, &AKamraHorrorDirector::HandlePhotoTaken);
	}
	if (Creature)
	{
		Creature->OnCaughtPlayer.AddUniqueDynamic(this, &AKamraHorrorDirector::HandleCaught);
		Creature->OnStateChanged.AddUniqueDynamic(this, &AKamraHorrorDirector::HandleCreatureState);
	}
	if (DreadBed)
	{
		DreadAudio = UGameplayStatics::CreateSound2D(this, DreadBed, 1.0f, 1.0f, 0.0f, nullptr, false, false);
		if (DreadAudio)
		{
			DreadAudio->SetVolumeMultiplier(0.001f);
			DreadAudio->Play();
		}
	}
	if (Heartbeat)
	{
		HeartAudio = UGameplayStatics::CreateSound2D(this, Heartbeat, 1.0f, 1.0f, 0.0f, nullptr, false, false);
		if (HeartAudio)
		{
			HeartAudio->SetVolumeMultiplier(0.001f);
			HeartAudio->Play();
		}
	}
	if (HideBreath)
	{
		HideBreathAudio = UGameplayStatics::CreateSound2D(this, HideBreath, 1.0f, 1.0f, 0.0f, nullptr, false, false);
		if (HideBreathAudio)
		{
			HideBreathAudio->SetVolumeMultiplier(0.001f);
			HideBreathAudio->Play();
		}
	}
	for (APointLight* Light : FlickerLights)
	{
		BaseIntensities.Add(Light ? Light->GetLightComponent()->Intensity : 0.0f);
	}
	NextQuietKnock = Random.FRandRange(QuietKnockInterval.X * 0.5f, QuietKnockInterval.Y * 0.5f);
}

void AKamraHorrorDirector::TickFlicker(float DeltaSeconds)
{
	FlickerSoundCooldown -= DeltaSeconds;
	const bool bCreatureOut = Creature && Creature->GetState() != EKamraCreatureState::Dormant;
	for (int32 Index = 0; Index < FlickerLights.Num(); ++Index)
	{
		APointLight* Light = FlickerLights[Index];
		if (!Light || !BaseIntensities.IsValidIndex(Index) || BaseIntensities[Index] <= 0.0f)
		{
			continue;
		}
		const float Distance = bCreatureOut ? FVector::Dist(Light->GetActorLocation(), Creature->GetActorLocation()) : BIG_NUMBER;
		const float Nearness = FMath::Clamp(1.0f - Distance / FlickerRadius, 0.0f, 1.0f);
		// Near the creature the bulb browns out and stutters. Otherwise old wiring: a constant faint waver, and every
		// so often a short burst of blinks (a bulb in a burst stays unsteady for a second or two).
		if (!FlickerBurst.IsValidIndex(Index))
		{
			FlickerBurst.SetNumZeroed(FlickerLights.Num());
		}
		float& Burst = FlickerBurst[Index];
		Burst = FMath::Max(0.0f, Burst - DeltaSeconds);
		if (Burst <= 0.0f && Random.FRand() < IdleFlickerChance)
		{
			Burst = Random.FRandRange(0.4f, 1.8f);
		}
		const bool bStutter = Nearness > 0.0f ? Random.FRand() < 0.35f + Nearness * 0.5f : (Burst > 0.0f && Random.FRand() < 0.55f);
		const float Waver = 1.0f - Random.FRandRange(0.0f, 0.12f);
		const float Scale = bStutter ? Random.FRandRange(0.0f, 0.45f) : Waver * (1.0f - Nearness * 0.4f);
		Light->GetLightComponent()->SetIntensity(BaseIntensities[Index] * Scale);
		if (bStutter && FlickerSound && FlickerSoundCooldown <= 0.0f)
		{
			UGameplayStatics::PlaySoundAtLocation(this, FlickerSound, Light->GetActorLocation(), 0.6f);
			FlickerSoundCooldown = 2.5f;
		}
	}
}

void AKamraHorrorDirector::StartExpedition()
{
	bStarted = true;
	APawn* Pawn = PlayerPawn();
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	if (!Profile)
	{
		return;
	}
	Profile->BeginExpedition(Pawn ? Pawn->FindComponentByClass<UKamraInventoryComponent>() : nullptr);

	// Fade in from black over a short card: the first arrival, or a quieter line after a death.
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AKamraHUD* HUD = Cast<AKamraHUD>(PC->GetHUD()))
		{
			const int32 Deaths = Profile->GetProfile()->Deaths;
			// The very first arrival opens with the drive up the pass, in the dark (Docs/STORY.md, "Opening").
			const bool bOpening = ArrivalTitle.IsEmpty() && !Profile->GetProfile()->bCompletedSlice && Deaths == 0
				&& !FString(FCommandLine::Get()).Contains(TEXT("KamraAutoplay")) && !FString(FCommandLine::Get()).Contains(TEXT("KamraPhotoTour"));
			const float OpeningSeconds = bOpening ? 16.0f : 0.0f;
			HUD->FadeTo(1.0f, 0.0f);
			if (bOpening)
			{
				PlayOpening(HUD, OpeningSeconds);
			}
			else
			{
				HUD->FadeTo(0.0f, 5.0f);
			}
			if (!ArrivalTitle.IsEmpty())
			{
				HUD->ShowCard(ArrivalTitle, ArrivalSubtitle);
			}
			else if (Profile->GetProfile()->bCompletedSlice)
			{
				const int32 Stage = FKamraStory::Stage(this);
				// The first time each later night begins, a short cutscene says what happened and what tonight asks (Docs/INTRO.md).
				const FName Seen(*FString::Printf(TEXT("NightCut_%d"), Stage));
				const TArray<FKamraIntroPlate> Plates = UKamraIntro::NightPlates(Stage);
				if (Plates.Num() > 0 && UKamraIntro::ShouldPlay() && !Profile->HasDiscovery(Seen))
				{
					Profile->RecordDiscovery(Seen);
					Profile->Save();
					if (AKamraCharacter* Character = Cast<AKamraCharacter>(Pawn)) { Character->SetControlLocked(true); }
					TWeakObjectPtr<AKamraHUD> WeakNight(HUD);
					TWeakObjectPtr<AKamraHorrorDirector> WeakThis(this);
					HUD->PlayCutscene(Plates, [WeakNight, WeakThis, Stage]()
					{
						if (WeakThis.IsValid())
						{
							if (AKamraCharacter* Character = Cast<AKamraCharacter>(WeakThis->PlayerPawn())) { Character->SetControlLocked(false); }
						}
						if (!WeakNight.IsValid()) { return; }
						WeakNight->FadeTo(1.0f, 0.0f);
						WeakNight->FadeTo(0.0f, 4.0f);
						WeakNight->ShowCard(FKamraStory::NightTitle(Stage), FKamraStory::NightSubtitle(Stage));
						FTimerHandle Clear;
						WeakNight->GetWorldTimerManager().SetTimer(Clear, FTimerDelegate::CreateWeakLambda(WeakNight.Get(), [WeakNight]()
						{
							if (WeakNight.IsValid()) { WeakNight->ShowCard(FText::GetEmpty(), FText::GetEmpty()); }
						}), 6.0f, false);
					});
				}
				else
				{
					HUD->ShowCard(FKamraStory::NightTitle(Stage), FKamraStory::NightSubtitle(Stage));
				}
			}
			else
			{
				if (!bOpening)
				{
					HUD->ShowCard(FKamraStory::NightTitle(0),
						Deaths == 0 ? FKamraStory::NightSubtitle(0)
						            : LOCTEXT("ReturnSub", "You wake in your room. The paperwork on the dresser says it is still the first night."));
				}
				if (Deaths == 0)
				{
					// Why you are here (the whole folder is in the notebook, from the pause menu).
					TWeakObjectPtr<AKamraHUD> WeakFolder(HUD);
					FTimerHandle FolderTimer;
					GetWorldTimerManager().SetTimer(FolderTimer, FTimerDelegate::CreateWeakLambda(this, [WeakFolder]()
					{
						if (WeakFolder.IsValid())
						{
							WeakFolder->ShowMessage(LOCTEXT("FolderNote", "Your folder from the desk: five nights, restore the heating, inspect the rooms. 'Do not enter the east wing.' Clipped to the front, in blue ink: 'Welcome back, Mr Mercer.'   (Pause: your notebook)"), 10.0f);
						}
					}), 7.0f + OpeningSeconds, false);
					// Once, a little later: the keys, in one quiet line (the guide says what to do; this says how).
					FTimerHandle KeysTimer;
					GetWorldTimerManager().SetTimer(KeysTimer, FTimerDelegate::CreateWeakLambda(this, [WeakFolder]()
					{
						if (WeakFolder.IsValid())
						{
							WeakFolder->ShowControlsHint(18.0f); // a panel of the keys that fades away (all of them: Pause > Guest Services > Controls)
						}
					}), 2.0f + OpeningSeconds, false);
				}
			}
			TWeakObjectPtr<AKamraHUD> WeakHUD(HUD);
			FTimerHandle CardTimer;
			GetWorldTimerManager().SetTimer(CardTimer, FTimerDelegate::CreateWeakLambda(this, [WeakHUD]()
			{
				if (WeakHUD.IsValid())
				{
					WeakHUD->ShowCard(FText::GetEmpty(), FText::GetEmpty());
				}
			}), 6.0f + OpeningSeconds, false);
		}
	}

	// After the first night the hotel is a hub: you arrive inside, the doors are shut, the creature sleeps.
	bHubMode = Profile->GetProfile()->bCompletedSlice && Room312Door != nullptr;
	if (bHubMode)
	{
		for (AKamraDoor* Door : EntranceDoors)
		{
			if (Door)
			{
				Door->SetOpen(false, nullptr, true);
				Door->Lock();
				Door->LockedMessage = LOCTEXT("HubLocked", "The doors won't open. Not until the bill is settled.");
			}
		}
		if (Pawn)
		{
			Pawn->SetActorLocation(FVector(0, -150, 100), false, nullptr, ETeleportType::TeleportPhysics);
		}
		Profile->RecordDiscovery(KamraDiscovery::Room312Unlocked);
		Profile->RecordDiscovery(KamraDiscovery::SecondExit);
		if (PhotoPickup)
		{
			PhotoPickup->Destroy(); // it is on the board now
			PhotoPickup = nullptr;
		}
	}

	// Permanent discoveries carry over between expeditions.
	if (Profile->HasDiscovery(KamraDiscovery::Room312Unlocked) && Room312Door)
	{
		Room312Door->bLocked = false;
		if (Creature)
		{
			Creature->OpenZones.Add(1);
		}
		if (KeyPickup)
		{
			KeyPickup->Destroy();
		}
		if (!bHubMode)
		{
			GetWorldTimerManager().SetTimer(WakeTimer, this, &AKamraHorrorDirector::WakeCreature, CreatureWakeDelay * 1.6f, false);
		}
	}
	if (Profile->HasDiscovery(KamraDiscovery::SecondExit) && Nursery)
	{
		Nursery->bRestoring = true; // a saved state, not a discovery: no messages
		for (AKamraToySocket* Socket : Nursery->Sockets)
		{
			if (Socket)
			{
				Socket->Fill();
			}
		}
		for (AKamraPickup* Toy : ToyPickups)
		{
			if (Toy)
			{
				Toy->Destroy();
			}
		}
		Nursery->SetStage(EKamraNurseryStage::SecondExit);
		Nursery->bRestoring = false;
	}
}

void AKamraHorrorDirector::HandleEvent(FName EventName, AActor* Source)
{
	UE_LOG(LogKamra, Display, TEXT("Director event: %s"), *EventName.ToString());
	if (EventName == TEXT("EnteredLobby"))
	{
		for (AKamraDoor* Door : EntranceDoors)
		{
			if (Door)
			{
				Door->SetOpen(false, nullptr);
				Door->Lock();
				Door->LockedMessage = LOCTEXT("EntranceLocked", "The doors won't give. The storm leans on them from outside.");
			}
		}
		AKamraHUD::ShowMessageFor(Source, LOCTEXT("DoorsClose", "The doors swing shut behind you. The wind stops, as if a lid came down."), 5.0f);
	}
	else if (EventName == TEXT("EnteredCorridor"))
	{
		if (KnockLocations.Num() > 0)
		{
			FTimerDelegate Knock = FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				PlayKnock(KnockLocations[0], LOCTEXT("KnockFar", "knocking, somewhere down the hall"));
			});
			GetWorldTimerManager().SetTimer(BeatTimer, Knock, 4.0f, false);
		}
	}
	else if (EventName == TEXT("BellRung"))
	{
		++BellRings;
		if (BellRings > 3 && !bBellBurst)
		{
			bBellBurst = true;
			FTimerHandle Burst;
			GetWorldTimerManager().SetTimer(Burst, FTimerDelegate::CreateWeakLambda(this, [this]() { BellBurst(); }), 1.4f, false);
		}
		if (!bBellAnswered)
		{
			bBellAnswered = true;
			FTimerDelegate Answer = FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				PlayKnock(BellAnswerLocation, LOCTEXT("KnockAnswer", "three slow knocks, from Room 311"));
			});
			GetWorldTimerManager().SetTimer(BeatTimer, Answer, 2.5f, false);
		}
	}
	else if (EventName == TEXT("SecureEvidence"))
	{
		APawn* Pawn = PlayerPawn();
		UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
		if (Pawn && Profile && Profile->SecureEvidence(Pawn->FindComponentByClass<UKamraInventoryComponent>()) > 0)
		{
			AKamraHUD::ShowMessageFor(Pawn, LOCTEXT("Secured", "Evidence secured. Whatever happens now, you will remember this."), 4.0f);
		}
	}
	else if (EventName == TEXT("ExitHotel"))
	{
		if (bFinale)
		{
			if (AKamraGameMode* GameMode = Cast<AKamraGameMode>(UGameplayStatics::GetGameMode(this)))
			{
				GameMode->HandleSliceComplete();
			}
		}
	}
}

void AKamraHorrorDirector::HandleRoom312Unlocked(AKamraDoor* Door, AActor* Opener)
{
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->RecordDiscovery(KamraDiscovery::Room312Unlocked);
		Profile->GetProfile()->LastRoomNumber = 312;
		Profile->Save();
	}
	if (Creature)
	{
		Creature->OpenZones.Add(1); // the nursery is open now
	}
	AKamraHUD::ShowCaptionFor(this, LOCTEXT("Shift", "something heavy shifts, far away"));
	GetWorldTimerManager().SetTimer(WakeTimer, this, &AKamraHorrorDirector::WakeCreature, CreatureWakeDelay, false);
}

void AKamraHorrorDirector::HandleNurseryStage(EKamraNurseryStage Stage)
{
	if (Stage == EKamraNurseryStage::SecondExit)
	{
		if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
		{
			Profile->RecordDiscovery(KamraDiscovery::SecondExit);
		}
		if (Creature)
		{
			Creature->OpenZones.Add(2); // and so is what lies behind it
		}
		// It heard the wall open.
		if (Creature && Creature->GetState() != EKamraCreatureState::Dormant && Nursery)
		{
			Creature->Investigate(Nursery->GetActorLocation());
		}
	}
}

void AKamraHorrorDirector::HandlePhotoTaken(AKamraPickup* Pickup, AActor* Collector)
{
	// A replay after securing it: keep a single copy.
	if (UKamraInventoryComponent* Inventory = Collector ? Collector->FindComponentByClass<UKamraInventoryComponent>() : nullptr)
	{
		int32 Copies = 0;
		for (const FKamraInventoryItem& Item : Inventory->GetItems())
		{
			Copies += Item.ItemTag == KamraTags::Item_Evidence_Photograph1974 ? 1 : 0;
		}
		if (Copies > 1)
		{
			Inventory->RemoveItemByTag(KamraTags::Item_Evidence_Photograph1974, 1);
		}
	}
	StartFinale();
}

void AKamraHorrorDirector::WakeCreature()
{
	if (bCreatureWoken || !Creature)
	{
		return;
	}
	bCreatureWoken = true;
	Creature->Activate(CreatureSpawn);
	AKamraHUD::ShowCaptionFor(this, LOCTEXT("Clicking", "dry clicking, somewhere in the hotel"));
}

void AKamraHorrorDirector::StartFinale()
{
	if (bFinale)
	{
		return;
	}
	bFinale = true;
	for (AKamraDoor* Door : EntranceDoors)
	{
		if (Door)
		{
			Door->bLocked = false;
		}
	}
	AKamraHUD::ShowMessageFor(PlayerPawn(), LOCTEXT("Unlatch", "Far below, the front doors unlatch. Go. Now."), 6.0f);
	if (ScareSting)
	{
		UGameplayStatics::PlaySound2D(this, ScareSting, 0.9f);
	}
	if (Creature)
	{
		if (!bCreatureWoken)
		{
			bCreatureWoken = true;
			Creature->Activate(CreatureSpawn);
		}
		FTimerDelegate Hunt = FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (Creature)
			{
				Creature->Hunt();
			}
		});
		GetWorldTimerManager().SetTimer(BeatTimer, Hunt, 3.0f, false);
	}
}

void AKamraHorrorDirector::HandleCaught(AActor* Victim)
{
	if (AKamraGameMode* GameMode = Cast<AKamraGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->HandlePlayerCaught(Creature);
	}
}

void AKamraHorrorDirector::HandleCreatureState(EKamraCreatureState OldState, EKamraCreatureState NewState)
{
	if (NewState == EKamraCreatureState::Chase)
	{
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("Screech", "a rising, rattling hiss: it has seen you"));
	}
	else if (OldState == EKamraCreatureState::Chase && NewState == EKamraCreatureState::Search)
	{
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("Searching", "the clicking slows. It is looking for you"));
	}
}

void AKamraHorrorDirector::PlayKnock(const FVector& Location, const FText& Caption)
{
	if (KnockSounds.Num() == 0)
	{
		return;
	}
	int32 Index = Random.RandRange(0, KnockSounds.Num() - 1);
	if (KnockSounds.Num() > 1 && Index == LastKnockIndex)
	{
		Index = (Index + 1) % KnockSounds.Num(); // never the same knock twice in a row
	}
	LastKnockIndex = Index;
	if (KnockSounds[Index])
	{
		UGameplayStatics::PlaySoundAtLocation(this, KnockSounds[Index], Location, 1.0f);
	}
	AKamraHUD::ShowCaptionFor(this, Caption);
}

void AKamraHorrorDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bStarted)
	{
		if (PlayerPawn())
		{
			StartExpedition();
		}
		return;
	}

	// Tension from the creature: distance and what it is doing.
	float Target = 0.0f;
	const APawn* Pawn = PlayerPawn();
	if (Creature && Pawn && Creature->GetState() != EKamraCreatureState::Dormant)
	{
		const float Distance = FVector::Dist(Creature->GetActorLocation(), Pawn->GetActorLocation());
		Target = FMath::Clamp(1.0f - Distance / 2600.0f, 0.0f, 1.0f) * 0.7f;
		if (Creature->GetState() == EKamraCreatureState::Chase)
		{
			Target = 1.0f;
		}
		else if (Creature->GetState() == EKamraCreatureState::Search || Creature->GetState() == EKamraCreatureState::Investigate)
		{
			Target = FMath::Max(Target, 0.45f);
		}
	}
	Intensity = FMath::FInterpTo(Intensity, Target, DeltaSeconds, Target > Intensity ? 2.0f : 0.35f);
	if (DreadAudio)
	{
		DreadAudio->SetVolumeMultiplier(FMath::Max(0.001f, Intensity * 0.9f));
	}
	if (HeartAudio)
	{
		HeartAudio->SetVolumeMultiplier(FMath::Max(0.001f, (Intensity - 0.45f) * 1.6f));
	}
	if (HideBreathAudio)
	{
		const bool bHiding = Pawn && AKamraHidingSpot::FindSpotOf(Pawn) != nullptr;
		HideBreathAudio->SetVolumeMultiplier(bHiding ? 0.5f + Intensity * 0.5f : 0.001f);
	}

	TickFlicker(DeltaSeconds);

	// Long quiet stretches, broken now and then by something far away.
	NextQuietKnock -= DeltaSeconds;
	if (NextQuietKnock <= 0.0f)
	{
		NextQuietKnock = Random.FRandRange(QuietKnockInterval.X, QuietKnockInterval.Y);
		if (Intensity < 0.3f && !bFinale && KnockLocations.Num() > 0 && Pawn)
		{
			// Pick the knock point furthest from the player.
			FVector Far = KnockLocations[0];
			for (const FVector& Point : KnockLocations)
			{
				if (FVector::DistSquared(Point, Pawn->GetActorLocation()) > FVector::DistSquared(Far, Pawn->GetActorLocation()))
				{
					Far = Point;
				}
			}
			PlayKnock(Far, LOCTEXT("KnockQuiet", "a knock, far away"));
		}
	}
}

void AKamraHorrorDirector::PlayOpening(AKamraHUD* HUD, float Seconds)
{
	// Engine, wind, wipers. A radio that keeps losing the station. A woman by the road. "Danny".
	APawn* Pawn = PlayerPawn();
	if (AKamraCharacter* Character = Cast<AKamraCharacter>(Pawn))
	{
		Character->SetControlLocked(true);
	}
	// You hear the drive (real sounds, not captions describing them): engine, wipers, the storm outside, the radio dying.
	auto Loop2D = [this](const TCHAR* Name, float Volume) -> UAudioComponent*
	{
		USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s.%s"), Name, Name));
		UAudioComponent* Audio = Sound ? UGameplayStatics::SpawnSound2D(this, Sound, Volume) : nullptr;
		if (Audio) { Audio->FadeIn(2.0f, Volume); }
		return Audio;
	};
	OpeningWind = Loop2D(TEXT("SFX_Blizzard_Exterior_Loop"), 0.45f);
	OpeningCar = Loop2D(TEXT("SFX_Car_Interior_Loop"), 0.8f);
	OpeningWipers = Loop2D(TEXT("SFX_Wipers_Loop"), 0.7f);
	TWeakObjectPtr<AKamraHUD> WeakHUD(HUD);
	FTimerHandle Radio;
	GetWorldTimerManager().SetTimer(Radio, FTimerDelegate::CreateWeakLambda(this, [this, WeakHUD]()
	{
		if (USoundBase* Static = LoadObject<USoundBase>(nullptr, TEXT("/Game/Kamra/Audio/SFX/SFX_Radio_Static.SFX_Radio_Static")))
		{
			UGameplayStatics::PlaySound2D(this, Static, 0.8f);
		}
		// A caption for the hard of hearing only: never read aloud.
		UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
		if (WeakHUD.IsValid() && (!Profile || Profile->GetSettings().bSoundCaptions))
		{
			WeakHUD->ShowMessage(LOCTEXT("Open1", "[radio] \"...emergency broadcast... the pass road... until further...\""), 4.0f);
		}
	}), 3.0f, false);
	// The two things that matter, as titles over the dark (and voiced).
	struct FLine { float At; float Until; FText Text; };
	const TArray<FLine> Lines = {
		{ 7.0f, 11.0f, LOCTEXT("Open2", "A woman is standing beside the road in the snow, in a white dress. She looks straight at you. You don't stop.") },
		{ 11.5f, 15.5f, LOCTEXT("Open3", "Your paperwork, on the passenger seat. DANNY MERCER. You cross it out and write Daniel.") },
	};
	for (const FLine& Line : Lines)
	{
		FTimerHandle Show, Hide;
		const FText Text = Line.Text;
		GetWorldTimerManager().SetTimer(Show, FTimerDelegate::CreateWeakLambda(this, [WeakHUD, Text]()
		{
			if (WeakHUD.IsValid()) { WeakHUD->ShowCard(FText::GetEmpty(), Text); AKamraHUD::SpeakFor(WeakHUD.Get(), Text); }
		}), Line.At, false);
		GetWorldTimerManager().SetTimer(Hide, FTimerDelegate::CreateWeakLambda(this, [WeakHUD]()
		{
			if (WeakHUD.IsValid()) { WeakHUD->ShowCard(FText::GetEmpty(), FText::GetEmpty()); }
		}), Line.Until, false);
	}
	FTimerHandle Arrive;
	GetWorldTimerManager().SetTimer(Arrive, FTimerDelegate::CreateWeakLambda(this, [this, WeakHUD]()
	{
		if (OpeningWind) { OpeningWind->FadeOut(4.0f, 0.0f); }
		if (OpeningCar) { OpeningCar->FadeOut(1.5f, 0.0f); }
		if (OpeningWipers) { OpeningWipers->FadeOut(0.8f, 0.0f); }
		if (AKamraCharacter* Character = Cast<AKamraCharacter>(PlayerPawn())) { Character->SetControlLocked(false); }
		if (WeakHUD.IsValid())
		{
			WeakHUD->FadeTo(0.0f, 5.0f);
			WeakHUD->ShowCard(FKamraStory::NightTitle(0), FKamraStory::NightSubtitle(0));
		}
	}), Seconds, false);
	// You ring the bell; nobody comes. Then, from behind you:
	FTimerHandle Behind;
	GetWorldTimerManager().SetTimer(Behind, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("Expecting", "(a voice, from somewhere behind you) \"We've been expecting you.\""));
	}), Seconds + 26.0f, false);
}

void AKamraHorrorDirector::BellBurst()
{
	APawn* Pawn = PlayerPawn();
	UWorld* World = GetWorld();
	if (!Pawn || !World)
	{
		return;
	}
	FVector Eye; FRotator View;
	if (!FKamraNightmare::PlayerView(this, Eye, View))
	{
		return;
	}
	// The far corner you can see: of the rays across the room in front of you, the longest one that ends on a wall.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(KamraBellBurst), false, Pawn);
	FVector Best = FVector::ZeroVector;
	float BestDistance = 0.0f;
	for (float Yaw = -55.0f; Yaw <= 55.0f; Yaw += 11.0f)
	{
		const FVector Dir = FRotator(0.0f, View.Yaw + Yaw, 0.0f).Vector();
		const FVector Start = FVector(Eye.X, Eye.Y, Pawn->GetActorLocation().Z);
		FHitResult Hit;
		const FVector End = Start + Dir * 2200.0f;
		const bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query);
		const float Distance = bHit ? Hit.Distance : 0.0f;
		if (bHit && Distance > BestDistance && Distance > 450.0f)
		{
			BestDistance = Distance;
			Best = Hit.ImpactPoint - Dir * 70.0f;
		}
	}
	if (BestDistance <= 0.0f)
	{
		Best = Pawn->GetActorLocation() + FRotator(0.0f, View.Yaw, 0.0f).Vector() * 700.0f;
		BestDistance = 700.0f;
	}
	static const TCHAR* Who[] = { TEXT("SM_HollowGuest_A"), TEXT("SM_HollowGuest_B"), TEXT("SM_Clown"), TEXT("SM_Nurse") };
	UStaticMesh* Mesh = FKamraNightmare::KitMesh(Who[FMath::RandRange(0, UE_ARRAY_COUNT(Who) - 1)]);
	if (!Mesh) { Mesh = FKamraNightmare::KitMesh(TEXT("SM_Bellman")); }
	FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Floor(Best.X, Best.Y, Pawn->GetActorLocation().Z - 90.0f);
	AKamraHallwayFigure* Runner = World->SpawnActor<AKamraHallwayFigure>(Floor, FRotator::ZeroRotator, Params);
	if (!Runner || !Mesh)
	{
		return;
	}
	Runner->Tags.Remove(TEXT("KamraFigurePlain")); // this one is wrong
	Runner->Body->SetStaticMesh(Mesh);
	Runner->SetLifeSpan(12.0f);
	// Just enough light on it to see what it is.
	UPointLightComponent* Glow = NewObject<UPointLightComponent>(Runner);
	Glow->SetupAttachment(Runner->GetRootComponent());
	Glow->SetRelativeLocation(FVector(60.0f, 0.0f, 170.0f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(4.0f);
	Glow->SetAttenuationRadius(320.0f);
	Glow->SetLightColor(FLinearColor(0.9f, 0.55f, 0.45f));
	Glow->SetCastShadows(false);
	Glow->RegisterComponent();
	// Flat out, straight at you, and through you.
	const FVector Target(Pawn->GetActorLocation().X, Pawn->GetActorLocation().Y, Floor.Z);
	const FVector Through = Target + (Target - Floor).GetSafeNormal2D() * 60.0f;
	const float Speed = 820.0f;
	Runner->Run(Floor, Through, Speed);
	if (USoundBase* Shriek = FKamraNightmare::Sound(TEXT("SFX_Creature_Screech")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Shriek, Floor + FVector(0, 0, 150.0f), 1.0f);
	}
	AKamraFearDirector::Startle(this, 0.35f);
	// The moment it reaches you.
	const float Arrive = FVector::Dist2D(Floor, Target) / Speed + 0.25f;
	TWeakObjectPtr<AKamraHallwayFigure> WeakRunner(Runner);
	FTimerHandle Hit;
	GetWorldTimerManager().SetTimer(Hit, FTimerDelegate::CreateWeakLambda(this, [this, WeakRunner]()
	{
		if (AKamraHallwayFigure* R = WeakRunner.Get()) { R->Destroy(); }
		if (USoundBase* Sting = FKamraNightmare::Sound(TEXT("SFX_Blink_Scare"))) { UGameplayStatics::PlaySound2D(this, Sting, 1.0f); }
		AKamraFearDirector::Startle(this, 1.0f);
		FKamraFractureFX::Pulse(this, 1.0f);
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("BellBurst", "(the bell, still trembling on the desk)"));
	}), Arrive, false);
	UE_LOG(LogKamra, Display, TEXT("Bell rung %d times: something comes from %.0f cm away."), BellRings, BestDistance);
}

#undef LOCTEXT_NAMESPACE
