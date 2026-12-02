// KAMRA — title screen "Night Desk": registration-card menu, slow drift, and one quiet wrongness per visit.

#include "Title/KamraTitle.h"

#include "Camera/CameraActor.h"
#include "Components/LightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Light.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "Kamra.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "Save/KamraProfile.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UI/KamraMenuInputComponent.h"
#include "Debug/KamraPhotoTour.h"
#include "Game/KamraRun.h"

#define LOCTEXT_NAMESPACE "Kamra"

namespace KamraTitle
{
	AActor* FindTagged(UWorld* World, FName Tag)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(Tag))
			{
				return *It;
			}
		}
		return nullptr;
	}

	const FLinearColor Paper(0.86f, 0.80f, 0.66f, 0.97f);
	const FLinearColor Ink(0.13f, 0.10f, 0.08f, 1.0f);
	const FLinearColor Oxblood(0.36f, 0.06f, 0.07f, 1.0f);
}

// ------------------------------------------------------------------ Game mode

AKamraTitleGameMode::AKamraTitleGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AKamraTitlePlayerController::StaticClass();
	HUDClass = AKamraTitleHUD::StaticClass();
}

int32 AKamraTitleGameMode::ChooseVariation(int32 TitleVisits, int32 Deaths)
{
	// Never on first launch; afterwards one detail per visit, cycling, never two at once.
	if (TitleVisits <= 1)
	{
		return 0;
	}
	constexpr int32 Count = 4;
	return 1 + (TitleVisits + Deaths) % Count;
}

void AKamraTitleGameMode::StartPlay()
{
	Super::StartPlay();
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		UKamraProfileSave* Save = Profile->GetProfile();
		++Save->TitleVisits;
		Variation = ChooseVariation(Save->TitleVisits, Save->Deaths);
		if (Save->Deaths > 0 && FPackageName::DoesPackageExist(TEXT("/Game/Kamra/Audio/SFX/MUS_Piano_Motif")))
		{
			if (USoundBase* Piano = LoadObject<USoundBase>(nullptr, TEXT("/Game/Kamra/Audio/SFX/MUS_Piano_Motif.MUS_Piano_Motif")))
			{
				UGameplayStatics::PlaySound2D(this, Piano, 0.55f); // no music on a first launch; only after you have died
			}
		}
		Profile->Save();
		Profile->ApplySettings();
	}
	ApplyVariation();
}

void AKamraTitleGameMode::ApplyVariation()
{
	UWorld* World = GetWorld();
	if (AActor* Key = KamraTitle::FindTagged(World, TEXT("TitleKey312")))
	{
		Key->SetActorHiddenInGame(Variation != 2);
	}
	switch (Variation)
	{
	case 1: // the service bell has moved a few centimetres
		if (AActor* Bell = KamraTitle::FindTagged(World, TEXT("TitleBell")))
		{
			Bell->AddActorWorldOffset(FVector(-4.0f, 7.0f, 0.0f));
		}
		break;
	case 3: // the phone has been turned towards you
		if (AActor* Phone = KamraTitle::FindTagged(World, TEXT("TitlePhone")))
		{
			Phone->AddActorWorldRotation(FRotator(0.0f, 28.0f, 0.0f));
		}
		break;
	case 4: // the lamp burns lower
		if (ALight* Lamp = Cast<ALight>(KamraTitle::FindTagged(World, TEXT("TitleLamp"))))
		{
			Lamp->GetLightComponent()->SetIntensity(Lamp->GetLightComponent()->Intensity * 0.55f);
		}
		break;
	default:
		break;
	}
	UE_LOG(LogKamra, Display, TEXT("Title variation %d"), Variation);
}

// ------------------------------------------------------------------ Controller

AKamraTitlePlayerController::AKamraTitlePlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	MenuInput = CreateDefaultSubobject<UKamraMenuInputComponent>(TEXT("MenuInput"));
}

void AKamraTitlePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (IsLocalPlayerController() && MenuInput)
	{
		MenuInput->Setup(Cast<UEnhancedInputComponent>(InputComponent));
		MenuInput->SetMenuMode(true);
	}
}

void AKamraTitlePlayerController::BeginPlay()
{
	Super::BeginPlay();
	TitleCamera = Cast<ACameraActor>(KamraTitle::FindTagged(GetWorld(), TEXT("TitleCamera")));
	if (TitleCamera)
	{
		CameraStart = TitleCamera->GetActorLocation();
		SetViewTarget(TitleCamera);
	}
	if (AKamraTitleHUD* TitleHUD = Cast<AKamraTitleHUD>(GetHUD()))
	{
		TitleHUD->OpenCard();
	}
	if (MenuInput)
	{
		MenuInput->SetMenuMode(true);
	}
}

void AKamraTitlePlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!TitleCamera)
	{
		return;
	}
	const UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	const bool bReduceMotion = Profile && const_cast<UKamraProfileSubsystem*>(Profile)->GetSettings().bReduceMotion;
	if (bReduceMotion)
	{
		TitleCamera->SetActorLocation(CameraStart);
		return;
	}
	// About 1 cm/s towards the desk, capped so it never arrives.
	DriftTime = FMath::Min(DriftTime + DeltaSeconds, 90.0f);
	TitleCamera->SetActorLocation(CameraStart + TitleCamera->GetActorForwardVector() * DriftTime);
}

void AKamraTitlePlayerController::KamraPhotoTour(int32 QuitWhenDone)
{
	FActorSpawnParameters Params;
	Params.bDeferConstruction = true;
	if (AKamraPhotoTour* Tour = GetWorld()->SpawnActor<AKamraPhotoTour>(AKamraPhotoTour::StaticClass(), FTransform::Identity, Params))
	{
		Tour->bQuitWhenDone = QuitWhenDone != 0;
		Tour->FinishSpawning(FTransform::Identity);
	}
}

// ------------------------------------------------------------------ HUD

AKamraTitleHUD::AKamraTitleHUD()
{
	KeySound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Typewriter_Key.SFX_Typewriter_Key")));
	BellSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Desk_Bell.SFX_Desk_Bell")));
}

void AKamraTitleHUD::PlaySoft(const TSoftObjectPtr<USoundBase>& Sound, float Volume)
{
	if (Sound.IsNull() || !FPackageName::DoesPackageExist(Sound.ToSoftObjectPath().GetLongPackageName()))
	{
		return;
	}
	if (USoundBase* Loaded = Sound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(this, Loaded, Volume);
	}
}

void AKamraTitleHUD::OpenCard()
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	const UKamraProfileSave* Save = Profile ? Profile->GetProfile() : nullptr;
	const bool bCanReturn = Save && (Save->bExpeditionInProgress || Save->LastRoomNumber > 0 || Save->Deaths > 0);
	const int32 Room = Save && Save->LastRoomNumber > 0 ? Save->LastRoomNumber : 312;
	const bool bDied = Save && Save->Deaths > 0;
	TWeakObjectPtr<AKamraTitleHUD> WeakThis(this);

	FKamraMenuPage Page;
	Page.Title = LOCTEXT("Register", "THE BELLWETHER  -  GUEST REGISTRATION");
	Page.Footer = LOCTEXT("CardFooter", "ARRIVAL: 14 / 12 / 1978     DEPARTURE: ________     GUESTS: 1");
	Page.bRootCanClose = false;

	FKamraMenuItem CheckInItem;
	CheckInItem.Label = LOCTEXT("CheckIn", "Check In");
	CheckInItem.OnConfirm = [WeakThis]() { if (WeakThis.IsValid()) { WeakThis->Begin(0); } };
	Page.Items.Add(CheckInItem);

	FKamraMenuItem Return;
	// After a death, the line is already ticked - in handwriting.
	Return.Label = bDied
		? FText::Format(LOCTEXT("ReturnTicked", "Return to Room {0}          (ticked in pencil)"), Room)
		: FText::Format(LOCTEXT("Return", "Return to Room {0}"), Room);
	Return.OnConfirm = [WeakThis]() { if (WeakThis.IsValid()) { WeakThis->Begin(1); } };
	Return.IsVisible = [bCanReturn]() { return bCanReturn; };
	Page.Items.Add(Return);

	FKamraMenuItem NightShift;
	NightShift.Label = LOCTEXT("NightShift", "Night Shift  (one room, any room)");
	NightShift.OnConfirm = [WeakThis]() { if (WeakThis.IsValid()) { WeakThis->Begin(2); } };
	Page.Items.Add(NightShift);

	FKamraMenuItem Endless;
	const int32 Best = Save ? Save->BestEndless : 0;
	Endless.Label = Best > 0 ? FText::Format(LOCTEXT("EndlessBest", "Endless Stay  (longest stay: {0} rooms)"), Best) : LOCTEXT("Endless", "Endless Stay");
	Endless.OnConfirm = [WeakThis]() { if (WeakThis.IsValid()) { WeakThis->Begin(3); } };
	Page.Items.Add(Endless);

	FKamraMenuItem Services;
	Services.Label = LOCTEXT("GuestServicesTitle", "Guest Services");
	Services.OnConfirm = [WeakThis, Profile]()
	{
		if (WeakThis.IsValid())
		{
			FKamraMenuPage Settings = FKamraMenu::MakeSettingsPage(Profile);
			WeakThis->Menu.Push(Settings);
		}
	};
	Page.Items.Add(Services);

	FKamraMenuItem Depart;
	Depart.Label = LOCTEXT("Depart", "Depart");
	Depart.OnConfirm = [WeakThis]()
	{
		if (!WeakThis.IsValid())
		{
			return;
		}
		FKamraMenuPage Confirm;
		Confirm.Title = LOCTEXT("DepartQ", "The roads are closed tonight. Depart anyway?");
		FKamraMenuItem Stay;
		Stay.Label = LOCTEXT("Stay", "Stay");
		Stay.OnConfirm = [WeakThis]() { if (WeakThis.IsValid()) { WeakThis->Menu.Pop(); } };
		FKamraMenuItem Leave;
		Leave.Label = LOCTEXT("Leave", "Depart");
		Leave.OnConfirm = [WeakThis]()
		{
			if (WeakThis.IsValid())
			{
				UKismetSystemLibrary::QuitGame(WeakThis.Get(), WeakThis->GetOwningPlayerController(), EQuitPreference::Quit, false);
			}
		};
		Confirm.Items = { Stay, Leave };
		WeakThis->Menu.Push(Confirm);
	};
	Page.Items.Add(Depart);

	Page.Selected = (bDied && bCanReturn) ? 1 : 0;
	Menu.Close();
	Menu.Push(Page);
	SyncOpenState();
}

bool AKamraTitleHUD::HandleMenuInput(EKamraMenuInput Input)
{
	if (bLeaving)
	{
		return true;
	}
	const bool bUsed = Super::HandleMenuInput(Input);
	if (bUsed && (Input == EKamraMenuInput::Up || Input == EKamraMenuInput::Down || Input == EKamraMenuInput::Left || Input == EKamraMenuInput::Right))
	{
		PlaySoft(KeySound, 0.5f);
	}
	if (!Menu.IsOpen() && !bLeaving)
	{
		OpenCard(); // the card never goes away
	}
	return bUsed;
}

void AKamraTitleHUD::HandlePauseInput()
{
	HandleMenuInput(EKamraMenuInput::Back);
}

void AKamraTitleHUD::Begin(int32 Mode)
{
	const bool bNewGame = Mode == 0;
	bLeaving = true;
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	if (Profile && bNewGame)
	{
		// A new stay: evidence and discoveries reset; the hotel remembers your visits.
		UKamraProfileSave* Save = Profile->GetProfile();
		Save->SecuredEvidence.Reset();
		Save->Discoveries.Reset();
		Save->bExpeditionInProgress = false;
		Save->LastRoomNumber = 0;
		Save->bCompletedSlice = false;
		Profile->Save();
	}
	PlaySoft(BellSound, 1.0f);
	FadeTarget = 1.0f;

	FName Level = TEXT("/Game/Kamra/Maps/L_Hotel");
	if (const AKamraTitleGameMode* GameMode = Cast<AKamraTitleGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		Level = GameMode->HotelLevel;
	}
	FTimerHandle Handle;
	TWeakObjectPtr<AKamraTitleHUD> WeakThis(this);
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [WeakThis, Level, Mode]()
	{
		if (!WeakThis.IsValid())
		{
			return;
		}
		UKamraRunSubsystem* Run = WeakThis->GetGameInstance()->GetSubsystem<UKamraRunSubsystem>();
		if (!Run)
		{
			UGameplayStatics::OpenLevel(WeakThis.Get(), Level);
		}
		else if (Mode == 2)
		{
			Run->StartNightmare();
		}
		else if (Mode == 3)
		{
			Run->StartEndless();
		}
		else
		{
			Run->StartStory();
		}
	}), 2.5f, false);
}

void AKamraTitleHUD::DrawFade()
{
	const float Delta = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	FadeAlpha = FMath::FInterpConstantTo(FadeAlpha, FadeTarget, Delta, bLeaving ? 0.6f : 0.35f);
	if (FadeAlpha > 0.001f)
	{
		DrawRect(FLinearColor(0, 0, 0, FadeAlpha), 0, 0, Canvas->ClipX, Canvas->ClipY);
	}
}

void AKamraTitleHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	const float UIScale = FMath::Max(0.75f, Canvas->ClipY / 1080.0f);
	if (Menu.IsOpen() && !bLeaving)
	{
		const float Width = 760.0f * UIScale;
		const float X = Canvas->ClipX - Width - 90.0f * UIScale;
		const float Y = Canvas->ClipY * 0.52f;
		DrawMenuPanel(X, Y, Width, KamraTitle::Paper, KamraTitle::Ink, KamraTitle::Oxblood, /*bCardStyle*/ true);
	}
	DrawFade();
}

#undef LOCTEXT_NAMESPACE
