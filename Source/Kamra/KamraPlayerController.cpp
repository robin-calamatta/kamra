// Copyright Epic Games, Inc. All Rights Reserved.


#include "KamraPlayerController.h"
#include "UI/KamraLoadingScreen.h"
#include "Game/KamraStory.h"
#include "TimerManager.h"
#include "Gameplay/KamraStoryActors.h"
#include "Gameplay/KamraLiftCar.h"
#include "Kismet/GameplayStatics.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "KamraCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "Kamra.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Engine/GameInstance.h"
#include "InputKeyEventArgs.h"
#include "Save/KamraCheckpointSubsystem.h"
#include "UI/KamraHUD.h"
#include "Debug/KamraPhotoTour.h"
#include "Debug/KamraAutoplay.h"
#include "Game/KamraRun.h"
#include "KamraGameplayTags.h"
#include "Save/KamraProfile.h"
#include "EnhancedInputComponent.h"
#include "UI/KamraMenuInputComponent.h"

AKamraPlayerController::AKamraPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AKamraCameraManager::StaticClass();

	// Pause menu / menu navigation (keyboard + controller)
	MenuInput = CreateDefaultSubobject<UKamraMenuInputComponent>(TEXT("MenuInput"));
}

void AKamraPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// Play-In-Editor straight into a gameplay level is a fresh stay: the diary only lists what this stay has found.
	// (The title's New Game does the same; KamraSetStage still fills the diary for QA.)
	UGameInstance* GI = GetGameInstance();
	UKamraRunSubsystem* Run = GI ? GI->GetSubsystem<UKamraRunSubsystem>() : nullptr;
	if (Run && !Run->bStayChecked && IsLocalPlayerController())
	{
		Run->bStayChecked = true;
		UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
		if (Profile && GetWorld() && GetWorld()->IsPlayInEditor())
		{
			int32 Cleared = 0;
			for (const FKamraDocument& Doc : FKamraStory::Documents())
			{
				Cleared += Profile->GetProfile()->Discoveries.Remove(FKamraStory::DiscoveryName(Doc.Id));
				Cleared += Profile->GetProfile()->Discoveries.Remove(FKamraStory::ReadName(Doc.Id));
			}
			if (Cleared > 0)
			{
				Profile->Save();
				UE_LOG(LogKamra, Log, TEXT("Fresh editor stay: %d diary pages put back to be found."), Cleared);
			}
		}
	}

	
	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogKamra, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AKamraPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (IsLocalPlayerController() && MenuInput)
	{
		MenuInput->Setup(Cast<UEnhancedInputComponent>(InputComponent));
	}

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
	
}

bool AKamraPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	// Ignore analogue noise from idle sticks; only real presses switch the glyphs
	if (Params.Event == IE_Pressed)
	{
		if (AKamraHUD* KamraHUD = Cast<AKamraHUD>(GetHUD()))
		{
			KamraHUD->SetUsingGamepad(Params.IsGamepad());
		}
	}
	return Super::InputKey(Params);
}

void AKamraPlayerController::KamraSave()
{
	if (UKamraCheckpointSubsystem* Checkpoints = UGameInstance::GetSubsystem<UKamraCheckpointSubsystem>(GetGameInstance()))
	{
		const bool bSaved = Checkpoints->SaveCheckpoint(GetPawn());
		AKamraHUD::ShowMessageFor(this, bSaved ? NSLOCTEXT("Kamra", "Saved", "Checkpoint saved.") : NSLOCTEXT("Kamra", "SaveFailed", "Couldn't save."));
	}
}

void AKamraPlayerController::KamraLoad()
{
	if (UKamraCheckpointSubsystem* Checkpoints = UGameInstance::GetSubsystem<UKamraCheckpointSubsystem>(GetGameInstance()))
	{
		const bool bLoaded = Checkpoints->LoadCheckpoint(GetPawn());
		AKamraHUD::ShowMessageFor(this, bLoaded ? NSLOCTEXT("Kamra", "Loaded", "Checkpoint loaded.") : NSLOCTEXT("Kamra", "NoCheckpoint", "No checkpoint."));
	}
}

void AKamraPlayerController::KamraPhotoTour(int32 QuitWhenDone)
{
	FActorSpawnParameters Params;
	Params.bDeferConstruction = true;
	if (AKamraPhotoTour* Tour = GetWorld()->SpawnActor<AKamraPhotoTour>(AKamraPhotoTour::StaticClass(), FTransform::Identity, Params))
	{
		Tour->bQuitWhenDone = QuitWhenDone != 0;
		Tour->FinishSpawning(FTransform::Identity);
	}
}

void AKamraPlayerController::KamraAutoplay(const FString& Mode, int32 QuitWhenDone)
{
	if (Mode == TEXT("story"))
	{
		UKamraRunSubsystem* Run = GetGameInstance()->GetSubsystem<UKamraRunSubsystem>();
		UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
		if (Run && Profile)
		{
			// Start as if the first night (Room 312) had been survived: photograph secured, hub open.
			Profile->ResetProfile(true);
			FKamraInventoryItem Photo;
			Photo.ItemTag = KamraTags::Item_Evidence_Photograph1974;
			Photo.DisplayName = NSLOCTEXT("Kamra", "QAPhoto", "Photograph, 1999");
			Photo.bIsEvidence = true;
			Profile->GetProfile()->SecuredEvidence.Add(Photo);
			Profile->RecordSliceComplete();
			Run->bQAStoryAutoplay = true;
			Run->bQAQuitWhenDone = QuitWhenDone != 0;
			Run->StartStory();
		}
		return;
	}
	FActorSpawnParameters Params;
	Params.bDeferConstruction = true;
	if (AKamraAutoplay* Autoplay = GetWorld()->SpawnActor<AKamraAutoplay>(AKamraAutoplay::StaticClass(), FTransform::Identity, Params))
	{
		Autoplay->Mode = Mode == TEXT("full") ? FString() : Mode;
		Autoplay->bQuitWhenDone = QuitWhenDone != 0;
		Autoplay->FinishSpawning(FTransform::Identity);
	}
}

void AKamraPlayerController::KamraSetStage(int32 Stage, int32 PhotoTour)
{
	UKamraRunSubsystem* Run = GetGameInstance()->GetSubsystem<UKamraRunSubsystem>();
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	if (!Run || !Profile)
	{
		return;
	}
	Profile->ResetProfile(true);
	const int32 Pieces[] = { 1, 2, 4, 6, 7, 7 };
	const TArray<FGameplayTag> StoryTags = UKamraRunSubsystem::StoryEvidenceTags();
	for (int32 Index = 0; Index < Pieces[FMath::Clamp(Stage, 0, 5)] && Index < StoryTags.Num(); ++Index)
	{
		FKamraInventoryItem Item;
		Item.ItemTag = StoryTags[Index];
		Item.DisplayName = FText::FromString(StoryTags[Index].ToString());
		Item.bIsEvidence = true;
		Profile->GetProfile()->SecuredEvidence.Add(Item);
	}
	if (Stage >= 5)
	{
		for (const FKamraDocument& Doc : FKamraStory::Documents())
		{
			Profile->GetProfile()->Discoveries.Add(FKamraStory::DiscoveryName(Doc.Id));
		}
	}
	Profile->RecordSliceComplete();
	Profile->GetProfile()->SeenStoryStage = FMath::Min(Stage, FKamraStory::MaxStage);
	Profile->Save();
	Run->bQAPhotoTourOnLoad = PhotoTour != 0;
	UKamraLoadingScreen::OpenLevel(this, UKamraRunSubsystem::HotelLevel);
}

void AKamraPlayerController::KamraTestTravel(int32 QuitWhenDone)
{
	AKamraLiftCar* Ground = AKamraLiftCar::FindCar(this, EKamraFloor::Ground);
	AKamraLiftCar* Third = AKamraLiftCar::FindCar(this, EKamraFloor::Third);
	APawn* MyPawn = GetPawn();
	if (!Ground || !Third || !MyPawn)
	{
		UE_LOG(LogKamra, Error, TEXT("KamraTravelTest: FAIL (no lifts or no pawn)"));
		return;
	}
	// Into the ground-floor car, and up.
	MyPawn->SetActorLocation(Ground->GetActorTransform().TransformPosition(FVector(110, 0, 100)), false, nullptr, ETeleportType::TeleportPhysics);
	Ground->Ride(EKamraFloor::Third);
	TWeakObjectPtr<AKamraPlayerController> Weak(this);
	FTimerHandle CheckLift;
	GetWorldTimerManager().SetTimer(CheckLift, FTimerDelegate::CreateWeakLambda(this, [Weak, QuitWhenDone]()
	{
		if (!Weak.IsValid()) { return; }
		AKamraLiftCar* T = AKamraLiftCar::FindCar(Weak.Get(), EKamraFloor::Third);
		APawn* P = Weak->GetPawn();
		const bool bLift = T && P && T->IsInside(P);
		UE_LOG(LogKamra, Display, TEXT("KamraTravelTest: lift G->3 %s"), bLift ? TEXT("PASS") : TEXT("FAIL"));
		// Then the stairs, from the third floor down to the ground.
		AKamraStairDoor* Up = AKamraStairDoor::FindLevel(Weak.Get(), 1);
		AKamraStairDoor* Down = AKamraStairDoor::FindLevel(Weak.Get(), 0);
		if (!Up || !Down)
		{
			UE_LOG(LogKamra, Display, TEXT("KamraTravelTest: stairs FAIL (missing stair doors)"));
			if (QuitWhenDone) { Weak->ConsoleCommand(TEXT("quit")); }
			return;
		}
		Up->Climb(0);
		FTimerHandle CheckStairs;
		Weak->GetWorldTimerManager().SetTimer(CheckStairs, FTimerDelegate::CreateWeakLambda(Weak.Get(), [Weak, QuitWhenDone, bLift]()
		{
			if (!Weak.IsValid()) { return; }
			AKamraStairDoor* D = AKamraStairDoor::FindLevel(Weak.Get(), 0);
			APawn* P2 = Weak->GetPawn();
			const bool bStairs = D && P2 && FVector::Dist2D(P2->GetActorLocation(), D->ExitPoint) < 150.0f;
			UE_LOG(LogKamra, Display, TEXT("KamraTravelTest: stairs 3->G %s"), bStairs ? TEXT("PASS") : TEXT("FAIL"));
			UE_LOG(LogKamra, Display, TEXT("KamraTravelTest: %s"), (bLift && bStairs) ? TEXT("PASS") : TEXT("FAIL"));
			if (QuitWhenDone) { Weak->ConsoleCommand(TEXT("quit")); }
		}), 4.0f, false);
	}), 6.5f, false);
}

bool AKamraPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}
