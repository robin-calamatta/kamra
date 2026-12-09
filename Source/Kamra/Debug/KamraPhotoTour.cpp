// KAMRA — visual QA: flies a camera through fixed viewpoints and saves a screenshot at each.

#include "Debug/KamraPhotoTour.h"

#include "AI/KamraCreatures.h"
#include "Game/KamraHub.h"
#include "Camera/CameraActor.h"
#include "Components/SpotLightComponent.h"
#include "GameFramework/HUD.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kamra.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "AI/KamraStiltwalker.h"
#include "Game/KamraExpedition.h"
#include "Gameplay/KamraAdventure.h"
#include "Gameplay/KamraNightmareFX.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

AKamraPhotoTour::AKamraPhotoTour()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

TArray<FKamraPhotoView> AKamraPhotoTour::DevMapViews()
{
	return {
		{ TEXT("Exterior_Arrival"),    FVector(0, -1150, 170),   FVector(0, -500, 200) },
		{ TEXT("Lobby_FromEntrance"),  FVector(0, -420, 170),    FVector(0, 300, 150) },
		{ TEXT("Lobby_Reception"),     FVector(-120, -200, 165), FVector(-420, 20, 110) },
		{ TEXT("Lobby_LookBack"),      FVector(0, 420, 170),     FVector(0, -500, 120) },
		{ TEXT("Corridor"),            FVector(0, 540, 165),     FVector(0, 2500, 140) },
		{ TEXT("Corridor_Door312"),    FVector(80, 2080, 165),   FVector(-150, 2230, 120) },
		{ TEXT("Stiltwalker"),         FVector(60, 1250, 150),   FVector(0, 1750, 150) },
		{ TEXT("Corridor_End"),        FVector(0, 2000, 160),    FVector(70, 2430, 10) },
		{ TEXT("Room310"),             FVector(-200, 880, 175),  FVector(-520, 1100, 50) },
		{ TEXT("Room311"),             FVector(200, 1460, 175),  FVector(540, 1620, 90) },
		{ TEXT("Room312_Nursery"),     FVector(-190, 2050, 175), FVector(-480, 2300, 50) },
		{ TEXT("Room312_Shelf"),       FVector(-330, 2063, 150), FVector(-530, 2063, 100) },
		{ TEXT("Impossible_Room"),     FVector(-620, 2200, 165), FVector(-1100, 2200, 100) },
		{ TEXT("GrandHall"),           FVector(650, -400, 170),  FVector(1500, 300, 150) },
		{ TEXT("Ballroom"),            FVector(1600, -900, 220), FVector(3400, 500, 150) },
		{ TEXT("AlpineBar"),           FVector(1600, 1100, 165), FVector(2300, 1700, 120) },
		{ TEXT("DiningRoom"),          FVector(1600, -1700, 170), FVector(2800, -1200, 80) },
		{ TEXT("Kitchen"),             FVector(3000, -1100, 170), FVector(3800, -1700, 80) },
		{ TEXT("BoilerRoom"),          FVector(4400, 900, 170),  FVector(4900, 450, 100) },
		{ TEXT("Library"),             FVector(-1600, 200, 220), FVector(-2800, -700, 100) },
		{ TEXT("Study"),               FVector(-700, 0, 165),    FVector(-1300, 450, 90) },
		{ TEXT("GuestCorridor_Long"),  FVector(-100, 2650, 165), FVector(4000, 2650, 140) },
		{ TEXT("Suite316"),            FVector(1150, 2850, 175), FVector(1800, 3500, 60) },
		{ TEXT("GlassWalk"),           FVector(1050, -600, 170), FVector(1050, -2000, 150) },
		{ TEXT("WinterGarden"),        FVector(1050, -2100, 200), FVector(1300, -3300, 250) },
		{ TEXT("WinterGarden_Fountain"), FVector(1700, -2300, 260), FVector(1200, -2800, 100) },
		{ TEXT("WardC_ThroughTheLift"), FVector(0, 11760, 170), FVector(40, 12300, 140) },
		{ TEXT("DiningRoom_Dinner"),   FVector(1600, -1100, 170), FVector(2300, -1450, 100) },
		{ TEXT("EastWing"),            FVector(5420, 500, 170), FVector(7300, 500, 120) },
		{ TEXT("Ballroom_Stair"),      FVector(2000, 150, 170), FVector(3150, 840, 250) },
		{ TEXT("Ballroom_Piano"),      FVector(2650, -350, 170), FVector(2650, -985, 90) },
		{ TEXT("GrandHall_Lift"),      FVector(1000, -100, 170), FVector(1350, 480, 120) },
		{ TEXT("ThirdFloor_Lift"),     FVector(3450, 2650, 170), FVector(3980, 2650, 120) },
		{ TEXT("Roof"),                FVector(-6700, 5600, 180), FVector(-5100, 6900, 140) },
		{ TEXT("Lift_Inside"),         FVector(1350, -660, 165), FVector(1350, -300, 140) },
		{ TEXT("Resident_Evelyn"),     FVector(-2350, -500, 165), FVector(-2650, -500, 150) },
		{ TEXT("Resident_Arthur"),     FVector(4300, 300, 165), FVector(4600, 300, 150) },
		{ TEXT("GuestRoom_313"),       FVector(500, 2840, 165), FVector(500, 3180, 60) },
		{ TEXT("Musicians_Gallery"),   FVector(3325, 1040, 470), FVector(3325, 1480, 340) },
		{ TEXT("Puzzle_FuseBox"),      FVector(4050, -300, 165), FVector(4290, -300, 150) },
		{ TEXT("Puzzle_Safe"),         FVector(-900, 250, 165), FVector(-900, 490, 120) },
		{ TEXT("Puzzle_Clock"),        FVector(1250, -350, 200), FVector(1480, -350, 210) },
		{ TEXT("GuestRoom_Bathroom"),  FVector(430, 2980, 165), FVector(690, 3090, 110) },
		{ TEXT("Stairs_GrandHall"),    FVector(1350, 120, 165), FVector(1350, 480, 110) },
		{ TEXT("Corridor_Lamps"),      FVector(200, 2650, 165), FVector(3800, 2650, 140) },
		{ TEXT("Grounds_Drive"),       FVector(-400, -1500, 180), FVector(-400, -5000, 120) },
		{ TEXT("Grounds_Facade"),      FVector(-1800, -3200, 200), FVector(300, -500, 500) },
		{ TEXT("Grounds_Fountain"),    FVector(-1500, -2000, 220), FVector(-2300, -2700, 80) },
		{ TEXT("Grounds_Graveyard"),   FVector(-3000, 2100, 180), FVector(-3000, 3200, 60) },
		{ TEXT("Grounds_Gazebo"),      FVector(5800, 1700, 180), FVector(6600, 2600, 200) },
		{ TEXT("Grounds_Pond"),        FVector(-2400, -3700, 190), FVector(-3200, -4500, 0) },
		{ TEXT("Grounds_Hedge_Gates"), FVector(-400, -4600, 200), FVector(-400, -5600, 250) },
		{ TEXT("Grounds_Labyrinth"),   FVector(2200, 3700, 180), FVector(2200, 4700, 150) },
		{ TEXT("Grounds_ServiceYard"), FVector(6000, -3500, 200), FVector(6800, -2600, 120) },
		{ TEXT("Grounds_East"),        FVector(8400, -4800, 250), FVector(6000, 0, 300) },
		{ TEXT("Stairwell_Up"),        FVector(-8900, -2780, 1240), FVector(-8500, -2780, 1700) },
		{ TEXT("Stairwell_Landing"),   FVector(-8600, -2680, 1260), FVector(-9000, -2780, 1240) },
	};
}

void AKamraPhotoTour::BeginPlay()
{
	Super::BeginPlay();

	if (Views.Num() == 0)
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(TEXT("TitleCamera")))
			{
				bTitleMode = true;
			}
		}
		AKamraExpedition* Expedition = nullptr;
		for (TActorIterator<AKamraExpedition> It(GetWorld()); It; ++It) { Expedition = *It; }
		if (Expedition)
		{
			// One shot per generated room (up to eight), looking across it from a corner.
			for (int32 Index = 0; Index < FMath::Min(8, Expedition->Layout.Cells.Num()); ++Index)
			{
				const FVector C = AKamraExpedition::CellCentre(Expedition->Layout.Cells[Index]);
				Views.Add({ FString::Printf(TEXT("Expedition_Room%02d_%d"), Index, (int32)Expedition->Layout.Themes[Index]), C + FVector(-260, -260, 175), C + FVector(200, 200, 70) });
			}
			// The nightmare's things, close up.
			auto Front = [this](AActor* A, const TCHAR* Name, float Dist, float Up)
			{
				if (A)
				{
					const FVector P = A->GetActorLocation();
					const FVector F = A->GetActorForwardVector();
					Views.Add({ Name, P + F * Dist + FVector(0, 0, Up) + A->GetActorRightVector() * 30.0f, P + FVector(0, 0, Up * 0.3f) });
				}
			};
			for (TActorIterator<AKamraWatchingPortrait> It(GetWorld()); It; ++It) { Front(*It, It->bClosedEyes ? TEXT("Nightmare_Portrait_Shut") : TEXT("Nightmare_Portrait"), 140.0f, 0.0f); if (It->bClosedEyes) { break; } }
			for (TActorIterator<AKamraMirror> It(GetWorld()); It; ++It) { Front(*It, TEXT("Nightmare_Mirror"), 160.0f, 10.0f); break; }
			for (TActorIterator<AKamraBleedingWall> It(GetWorld()); It; ++It) { Front(*It, TEXT("Nightmare_BleedingWall"), 260.0f, 160.0f); break; }
			for (TActorIterator<AKamraSealPiece> It(GetWorld()); It; ++It) { if (It->Role == EKamraSealPieceRole::Candle) { Views.Add({ TEXT("Nightmare_Candle"), It->GetActorLocation() + FVector(-140, -140, 110), It->GetActorLocation() }); break; } }
			for (TActorIterator<AKamraWatcher> It(GetWorld()); It; ++It) { Views.Add({ TEXT("Nightmare_Watcher"), It->GetActorLocation() + It->GetActorForwardVector() * 260.0f + FVector(0, 0, 160), It->GetActorLocation() + FVector(0, 0, 120) }); break; }
			for (TActorIterator<AKamraBloodWriting> It(GetWorld()); It; ++It) { if (!It->bAppearsUnseen) { Front(*It, TEXT("Nightmare_Clue"), 220.0f, 0.0f); break; } }
		}
		else if (!bTitleMode)
		{
			Views = DevMapViews();
			// Each chalk outline, as the police photographer saw it: from a few metres off, looking down.
			int32 N = 0;
			for (TActorIterator<AKamraChalkOutline> It(GetWorld()); It; ++It)
			{
				// Stand where there is room: of eight bearings, the one with the longest clear sight line to the outline.
				const FVector C = It->GetActorLocation();
				FCollisionQueryParams Q(TEXT("ChalkShot"), false, *It);
				FVector Best = C + FVector(0, 0, 300.0f);
				float BestLen = -1.0f;
				for (int32 K = 0; K < 8; ++K)
				{
					const FVector Want = C + FRotator(0, 35.0f + 45.0f * K, 0).Vector() * 330.0f + FVector(0, 0, 190.0f);
					const FVector Eye = C + FVector(0, 0, 40.0f);
					FHitResult Hit;
					const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Want, ECC_Visibility, Q);
					const FVector Got = bHit ? Eye + (Hit.Location - Eye) * 0.85f : Want;
					const float Len = FVector::Dist(Eye, Got);
					if (Len > BestLen) { BestLen = Len; Best = Got; }
				}
				Views.Add({ FString::Printf(TEXT("Chalk_%d"), ++N), Best, C });
			}
		}
		if (!bTitleMode)
		{
			// The people: up to eight figures (watchers, guests, staff) and the night manager, from a few metres in front.
			int32 F = 0;
			// The creatures first (they are what most needs checking), then the people.
			for (TActorIterator<AKamraStiltwalker> C(GetWorld()); C; ++C)
			{
				const FVector P = C->GetActorLocation();
				Views.Add({ FString::Printf(TEXT("Creature_%s"), *C->GetClass()->GetName()), P + C->GetActorForwardVector() * 380.0f + FVector(0, 0, 60.0f), P + FVector(0, 0, 30.0f) });
			}
			for (TActorIterator<AActor> It(GetWorld()); It && F < 10; ++It)
			{
				const bool bFigure = It->IsA<AKamraWatcher>() || It->IsA<AKamraAttendant>() || It->IsA<AKamraHollowGuest>() || It->IsA<AKamraStiltwalker>();
				if (!bFigure || It->IsHidden()) { continue; }
				// Stand where there is room: of eight bearings (front first), the longest clear line from its head.
				const FVector Head = It->GetActorLocation() + FVector(0, 0, 140.0f);
				FCollisionQueryParams Q(TEXT("FigureShot"), false, *It);
				FVector Best = Head + It->GetActorForwardVector() * 200.0f;
				float BestLen = -1.0f;
				for (int32 K = 0; K < 8; ++K)
				{
					const FVector Dir = It->GetActorForwardVector().RotateAngleAxis(45.0f * K, FVector::UpVector);
					const FVector Want = Head + Dir * 320.0f + FVector(0, 0, 15.0f);
					FHitResult Hit;
					const FVector Got = GetWorld()->LineTraceSingleByChannel(Hit, Head, Want, ECC_Visibility, Q) ? Head + (Hit.Location - Head) * 0.85f : Want;
					const float Len = FVector::Dist(Head, Got) - K * 5.0f; // prefer the front when it is nearly as good
					if (Len > BestLen) { BestLen = Len; Best = Got; }
				}
				Views.Add({ FString::Printf(TEXT("Figure_%d_%s"), ++F, *It->GetClass()->GetName()), Best, Head - FVector(0, 0, 30.0f) });
			}
		}
		if (!bTitleMode)
		{
			// What you see while hiding: one wardrobe and one bed, from their real viewpoints.
			bool bWardrobe = false, bBed = false;
			for (TActorIterator<AKamraHidingSpot> It(GetWorld()); It; ++It)
			{
				const bool bIsWardrobe = It->SpotKind == TEXT("Wardrobe");
				if ((bIsWardrobe && bWardrobe) || (!bIsWardrobe && bBed))
				{
					continue;
				}
				(bIsWardrobe ? bWardrobe : bBed) = true;
				const FVector Eye = It->ViewPoint->GetComponentLocation();
				Views.Add({ bIsWardrobe ? FString(TEXT("Hiding_Wardrobe")) : FString(TEXT("Hiding_Bed")), Eye, Eye + It->ViewPoint->GetForwardVector() * 300.0f });
			}
		}
	}
	if (bTitleMode)
	{
		Views = { { TEXT("Title_NightDesk"), FVector::ZeroVector, FVector::ForwardVector } };
		SettleSeconds = 6.0f;
		return;
	}

	FActorSpawnParameters Params;
	Params.Owner = this;
	Camera = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Camera)
	{
		Camera->GetCameraComponent()->SetFieldOfView(80.0f);
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	}

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->SetActorHiddenInGame(true);
		}
		PC->SetViewTarget(Camera);
		if (FParse::Param(FCommandLine::Get(), TEXT("KamraCleanShots")) && PC->GetHUD())
		{
			PC->GetHUD()->bShowHUD = false;
		}
	}
	UE_LOG(LogKamra, Display, TEXT("Photo tour: %d views."), Views.Num());
}

void AKamraPhotoTour::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if WITH_EDITOR
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling() && ShaderWait < 60.0f)
	{
		ShaderWait += DeltaSeconds;
		return; // wait until materials are real, not the default fallback (but never forever)
	}
	if (!(GShaderCompilingManager && GShaderCompilingManager->IsCompiling())) { ShaderWait = 0.0f; }
#endif

	if (Current == INDEX_NONE)
	{
		ShowView(0);
		return;
	}

	Timer += DeltaSeconds;
	if (!bCaptured && Timer >= SettleSeconds)
	{
		const FString File = FPaths::ProjectSavedDir() / TEXT("Screenshots/KamraTour") / FString::Printf(TEXT("%02d_%s.png"), Current + 1, *Views[Current].Name);
		FScreenshotRequest::RequestScreenshot(File, /*bShowUI*/ bTitleMode, /*bAddFilenameSuffix*/ false);
		bCaptured = true;
		UE_LOG(LogKamra, Display, TEXT("Photo tour: captured %s"), *File);
	}
	else if (bCaptured && Timer >= SettleSeconds + 0.5f)
	{
		if (Views.IsValidIndex(Current + 1))
		{
			ShowView(Current + 1);
		}
		else
		{
			Finish();
		}
	}
}

void AKamraPhotoTour::ShowView(int32 Index)
{
	Current = Index;
	Timer = 0.0f;
	bCaptured = false;
	if (!bTitleMode && Camera && Views.IsValidIndex(Index))
	{
		const FKamraPhotoView& View = Views[Index];
		// Bring the creature out for its portrait (QA only), then put it away again.
		for (TActorIterator<AKamraStiltwalker> It(GetWorld()); It; ++It)
		{
			if (View.Name == TEXT("Stiltwalker"))
			{
				It->Activate(FVector(0, 1750, 0));
				It->PatrolSpeed = 0.0f;
				It->SetActorRotation(FRotator(0, -90, 0));
			}
			else if (It->GetState() != EKamraCreatureState::Dormant)
			{
				It->Deactivate();
			}
		}
		Camera->SetActorLocationAndRotation(View.Location, UKismetMathLibrary::FindLookAtRotation(View.Location, View.LookAt));
		// Close-ups of the nightmare's things are taken by torchlight, as you would see them.
		if (!TourTorch)
		{
			TourTorch = NewObject<USpotLightComponent>(Camera);
			TourTorch->SetupAttachment(Camera->GetRootComponent());
			TourTorch->SetIntensityUnits(ELightUnits::Candelas);
			TourTorch->SetOuterConeAngle(28.0f);
			TourTorch->SetAttenuationRadius(1600.0f);
			TourTorch->SetLightColor(FLinearColor(1.0f, 0.9f, 0.75f));
			TourTorch->RegisterComponent();
		}
		TourTorch->SetIntensity(View.Name.StartsWith(TEXT("Nightmare_")) ? 70.0f : 0.0f);
		// The reflection shot: you stand in front of the mirror; the camera looks over your shoulder at it.
		if (APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const bool bReflection = View.Name == TEXT("Nightmare_Mirror");
			Me->SetActorHiddenInGame(!bReflection);
			if (bReflection)
			{
				const FVector Glass = View.LookAt;
				const FVector Out = (View.Location - Glass).GetSafeNormal2D();
				Me->SetActorLocation(FVector(Glass.X, Glass.Y, Me->GetActorLocation().Z) + Out * 120.0f + FVector(0, 0, 0), false, nullptr, ETeleportType::TeleportPhysics);
				Me->SetActorRotation(FRotator(0, (-Out).Rotation().Yaw, 0));
				Camera->SetActorLocationAndRotation(FVector(Glass.X, Glass.Y, Glass.Z) + Out * 260.0f + FRotator(0, (-Out).Rotation().Yaw + 90.0f, 0).Vector() * 45.0f + FVector(0, 0, 15.0f),
					UKismetMathLibrary::FindLookAtRotation(FVector(Glass.X, Glass.Y, Glass.Z) + Out * 260.0f, Glass));
			}
		}
	}
}

void AKamraPhotoTour::Finish()
{
	UE_LOG(LogKamra, Display, TEXT("Photo tour: done."));
	SetActorTickEnabled(false);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (APawn* Pawn = PC->GetPawn(); Pawn && !bTitleMode)
		{
			Pawn->SetActorHiddenInGame(false);
			PC->SetViewTarget(Pawn);
		}
		if (bQuitWhenDone)
		{
			PC->ConsoleCommand(TEXT("quit"));
		}
	}
	Destroy();
}
