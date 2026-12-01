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
		{ TEXT("Lobby_FromEntrance"),  FVector(0, -470, 170),    FVector(0, 300, 150) },
		{ TEXT("Lobby_Reception"),     FVector(-120, -200, 165), FVector(-420, 20, 110) },
		{ TEXT("Reception_DeskTop"),   FVector(-230, 60, 150),   FVector(-310, 0, 110) },
		{ TEXT("Lobby_Chandelier"),    FVector(220, -380, 130),  FVector(0, 0, 330) },
		{ TEXT("Lobby_Lounge"),        FVector(200, 120, 165),   FVector(470, 260, 60) },
		{ TEXT("Lobby_LookBack"),      FVector(0, 420, 170),     FVector(-200, -500, 120) },
		{ TEXT("Corridor"),            FVector(0, 540, 165),     FVector(0, 2500, 140) },
		{ TEXT("Corridor_Door312"),    FVector(80, 2080, 165),   FVector(-150, 2230, 120) },
		{ TEXT("Room310"),             FVector(-200, 880, 175),  FVector(-520, 1100, 50) },
		{ TEXT("Room311"),             FVector(200, 1460, 175),  FVector(540, 1620, 90) },
		{ TEXT("Room312_Nursery"),     FVector(-190, 2050, 175), FVector(-480, 2300, 50) },
	};
}

void AKamraPhotoTour::BeginPlay()
{
	Super::BeginPlay();

	if (Views.Num() == 0)
	{
		Views = DevMapViews();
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
		FScreenshotRequest::RequestScreenshot(File, /*bShowUI*/ false, /*bAddFilenameSuffix*/ false);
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
	if (Camera && Views.IsValidIndex(Index))
	{
		const FKamraPhotoView& View = Views[Index];
		Camera->SetActorLocationAndRotation(View.Location, UKismetMathLibrary::FindLookAtRotation(View.Location, View.LookAt));
	}
}

void AKamraPhotoTour::Finish()
{
	UE_LOG(LogKamra, Display, TEXT("Photo tour: done."));
	SetActorTickEnabled(false);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (APawn* Pawn = PC->GetPawn())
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
