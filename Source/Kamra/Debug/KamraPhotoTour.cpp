// KAMRA — visual QA: flies a camera through fixed viewpoints and saves a screenshot at each.

#include "Debug/KamraPhotoTour.h"

#include "Camera/CameraActor.h"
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
		{ TEXT("Room312_Shelf"),       FVector(-330, 2120, 150), FVector(-530, 2120, 100) },
		{ TEXT("Impossible_Room"),     FVector(-620, 2200, 165), FVector(-1100, 2200, 100) },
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
		if (!bTitleMode)
		{
			Views = DevMapViews();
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
	}
	UE_LOG(LogKamra, Display, TEXT("Photo tour: %d views."), Views.Num());
}

void AKamraPhotoTour::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if WITH_EDITOR
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		return; // wait until materials are real, not the default fallback
	}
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
