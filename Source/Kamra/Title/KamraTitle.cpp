// KAMRA — title screen "Night Desk": registration-card menu, slow drift, and one quiet wrongness per visit.

#include "Title/KamraTitle.h"
#include "Title/KamraIntro.h"
#include "UI/KamraType.h"
#include "UI/KamraLoadingScreen.h"
#include "Components/AudioComponent.h"
#include "CanvasItem.h"
#include "Engine/Texture2D.h"
#include "Gameplay/KamraNightmareFX.h"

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

namespace KamraTitleLocal
{
	bool GCreditsShown = false;
}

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
			FKamraMenuPage Settings = FKamraMenu::MakeSettingsPage(Profile, &WeakThis->Menu);
			WeakThis->Menu.Push(Settings);
		}
	};
	Page.Items.Add(Services);

	// Credits, including the third-party assets whose licences (CC-BY) require attribution (Docs/CREDITS.md).
	FKamraMenuItem Credits;
	Credits.Label = LOCTEXT("Credits", "Credits");
	Credits.OnConfirm = [WeakThis]()
	{
		if (!WeakThis.IsValid()) { return; }
		FKamraMenuPage CreditsPage;
		CreditsPage.Title = LOCTEXT("CreditsTitle", "Credits");
		CreditsPage.Body = LOCTEXT("CreditsBody", "A game by Robin Calamatta.\n\nClown monster by Dima3dartist (CC BY). Bat by matisosanimation (CC BY). Dress Rose by Pocolov (CC BY). Formal Dress by Paradoox (CC BY). Soft punk sweater by Kurmanin Tailor (CC BY). Bra and panties by Leo3DCG (CC BY).\n\nWhisper by Leks. Zombie Female: Nurse by RamsterZ. Zombie Animation Pack by QuokkaVoid. MC Sample Animation Pack by MoCap Central. MetaHuman and MetaHuman clothing by Epic Games. Clothing by 3DKam, WhiteBoxx, QuingKhaos, polycornStudio, Paradoox, canerhalavurt, Sousinho Games and myjpal.\n\nVoices: Kokoro-82M by hexgrad (Apache-2.0). Made with Unreal Engine.");
		FKamraMenuItem Back;
		Back.Label = LOCTEXT("CreditsBack", "Back");
		Back.OnConfirm = [WeakThis]() { if (WeakThis.IsValid()) { WeakThis->Menu.Pop(); } };
		CreditsPage.Items.Add(Back);
		WeakThis->Menu.Push(CreditsPage);
	};
	Page.Items.Add(Credits);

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
	if (!KamraTitleLocal::GCreditsShown)
	{
		KamraTitleLocal::GCreditsShown = true;
		UKamraLoadingScreen::ShowPlate(this, 2.5f);
		return true;
	}
	if (UKamraLoadingScreen::IsShowing(this) && !(Intro && Intro->IsRunning()))
	{
		return true; // the plate is up: the menu waits for it
	}
	if (Intro && Intro->IsRunning())
	{
		if (Input == EKamraMenuInput::Back)
		{
			Intro->Skip(); // Esc / B skips at once; E / A must be held (KamraIntro.cpp)
		}
		return true;
	}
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

	FTimerHandle Handle;
	TWeakObjectPtr<AKamraTitleHUD> WeakThis(this);
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [WeakThis, Mode]()
	{
		if (!WeakThis.IsValid())
		{
			return;
		}
		// A new story opens with what the Bellwether was, and the letter (Docs/INTRO.md). The drive up the pass follows in the hotel.
		if (Mode == 0 && UKamraIntro::ShouldPlay())
		{
			if (WeakThis->Drone) { WeakThis->Drone->FadeOut(2.5f, 0.0f); }
			WeakThis->Intro = NewObject<UKamraIntro>(WeakThis.Get());
			WeakThis->Intro->Start(WeakThis->GetOwningPlayerController());
			return;
		}
		WeakThis->Launch(Mode);
	}), 2.5f, false);
}

void AKamraTitleHUD::Launch(int32 Mode)
{
	FName Level = TEXT("/Game/Kamra/Maps/L_Hotel");
	if (const AKamraTitleGameMode* GameMode = Cast<AKamraTitleGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		Level = GameMode->HotelLevel;
	}
	UKamraRunSubsystem* Run = GetGameInstance()->GetSubsystem<UKamraRunSubsystem>();
	if (!Run)
	{
		UKamraLoadingScreen::OpenLevel(this, Level);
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

float AKamraTitleHUD::DrawBloodText(const FString& Text, float CentreX, float Y, float LetterH, float Jitter)
{
	if (!BloodFont)
	{
		BloodFont = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Kamra/Textures/T_BloodFont_2K.T_BloodFont_2K"));
	}
	const float Advance = LetterH * 0.74f;
	const float Width = Advance * Text.Len();
	float X = CentreX - Width * 0.5f;
	FRandomStream R(GetTypeHash(Text));
	const float T = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0f;
	for (int32 I = 0; I < Text.Len(); ++I, X += Advance)
	{
		const int32 Glyph = AKamraBloodWriting::GlyphIndex(Text[I]);
		if (Glyph == INDEX_NONE || !BloodFont)
		{
			continue;
		}
		const float U = (Glyph % 8) / 8.0f, V = (Glyph / 8) / 8.0f;
		const float DX = Jitter * (FMath::Sin(T * 13.0f + I * 1.7f) * 0.6f + R.FRandRange(-1.0f, 1.0f)) * (FMath::FRand() < 0.03f ? 4.0f : 1.0f);
		const float DY = Jitter * FMath::Cos(T * 11.0f + I) * 0.6f;
		FCanvasTileItem Tile(FVector2D(X + DX, Y + DY), BloodFont->GetResource(), FVector2D(LetterH * 1.25f, LetterH * 1.25f), FVector2D(U, V), FVector2D(U + 0.125f, V + 0.125f), FLinearColor::White);
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
	}
	return Width;
}

void AKamraTitleHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	const float UIScale = FMath::Max(0.75f, Canvas->ClipY / 1080.0f);
	const float W = Canvas->ClipX, H = Canvas->ClipY;

	// ---- The opening credits (once per launch, any key skips)
	if (!KamraTitleLocal::GCreditsShown && !FString(FCommandLine::Get()).Contains(TEXT("KamraPhotoTour")))
	{
		CreditsTime += Dt;
		DrawRect(FLinearColor::Black, 0, 0, W, H);
		auto Line = [&](const FString& Text, float Y, float Scale, float Start, float End, const FLinearColor& C)
		{
			const float A = FMath::Clamp(FMath::Min(CreditsTime - Start, End - CreditsTime) / 0.8f, 0.0f, 1.0f);
			if (A <= 0.0f) { return; }
			KamraType::DrawCentred(Canvas, Text, W * 0.5f, Y, FLinearColor(C.R, C.G, C.B, A), Scale * 1.9f * UIScale, KamraType::Light, 420, false);
		};
		const FLinearColor Bone(0.85f, 0.82f, 0.74f);
		Line(TEXT("ROBIN CALAMATTA"), H * 0.44f, 2.0f, 0.5f, 4.2f, Bone);
		Line(TEXT("presents"), H * 0.52f, 1.0f, 1.2f, 4.2f, FLinearColor(0.6f, 0.58f, 0.52f));
		Line(TEXT("A GAME BY ROBIN CALAMATTA"), H * 0.47f, 1.4f, 4.8f, 8.4f, Bone);
		if (CreditsTime > 8.8f)
		{
			KamraTitleLocal::GCreditsShown = true;
			FadeAlpha = 1.0f;
			// The boot: credits, a loading plate while the night desk settles, then the menu.
			UKamraLoadingScreen::ShowPlate(this, 3.5f);
		}
		return;
	}

	// ---- The intro, after Check In: it draws the whole screen; once it ends the screen stays black until the hotel loads.
	if (Intro)
	{
		if (!Intro->Draw(Canvas, Dt))
		{
			Intro = nullptr;
			FadeAlpha = 1.0f;
			FadeTarget = 1.0f;
			DrawRect(FLinearColor::Black, 0, 0, W, H);
			Launch(0);
		}
		return;
	}
	// ---- The title: the dark, the drone, KAMRA in blood, a flash of lightning now and then
	TitleTime += Dt;
	if (!Drone)
	{
		if (USoundBase* Bed = LoadObject<USoundBase>(nullptr, TEXT("/Game/Kamra/Audio/SFX/SFX_Dread_Bed_Loop.SFX_Dread_Bed_Loop")))
		{
			Drone = UGameplayStatics::SpawnSound2D(this, Bed, 0.6f);
		}
	}
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.62f), 0, 0, W, H);            // the room behind, almost lost
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f), 0, 0, W, H * 0.12f);
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f), 0, H * 0.88f, W, H * 0.12f);
	NextFlash -= Dt;
	if (NextFlash <= 0.0f)
	{
		NextFlash = FMath::FRandRange(7.0f, 16.0f);
		Flash = 0.35f;
		if (USoundBase* Thunder = LoadObject<USoundBase>(nullptr, TEXT("/Game/Kamra/Audio/SFX/SFX_Blink_Scare.SFX_Blink_Scare")))
		{
			UGameplayStatics::PlaySound2D(this, Thunder, 0.5f);
		}
	}
	if (Flash > 0.0f)
	{
		Flash -= Dt;
		const float A = (FMath::FRand() < 0.5f ? 0.35f : 0.12f) * FMath::Clamp(Flash / 0.35f, 0.0f, 1.0f);
		DrawRect(FLinearColor(0.75f, 0.8f, 0.9f, A), 0, 0, W, H);
	}
	const float Appear = FMath::Clamp(TitleTime / 2.5f, 0.0f, 1.0f);
	// The wordmark: thin, widely spaced capitals in bone, a red rule drawn out beneath, the tagline under it.
	// Lightning lifts it for a moment; otherwise it sits very still.
	{
		const float Lift = Flash > 0.0f ? 0.25f * FMath::Clamp(Flash / 0.35f, 0.0f, 1.0f) : 0.0f;
		const FLinearColor Bone(0.86f + Lift, 0.83f + Lift, 0.76f + Lift, Appear);
		const FVector2D Mark = KamraType::DrawCentred(Canvas, TEXT("KAMRA"), W * 0.5f, H * 0.15f, Bone, 12.0f * UIScale, KamraType::Light, 420, true);
		const float Rule = Mark.X * 0.62f * FMath::Clamp((TitleTime - 0.6f) / 1.8f, 0.0f, 1.0f);
		DrawRect(FLinearColor(0.55f, 0.03f, 0.03f, 0.85f * Appear), (W - Rule) * 0.5f, H * 0.15f + Mark.Y + 6.0f * UIScale, Rule, FMath::Max(1.0f, 2.0f * UIScale));
		if (Appear > 0.5f)
		{
			const float SubA = (Appear - 0.5f) * 2.0f;
			KamraType::DrawCentred(Canvas, TEXT("EVERY GUEST IS EXPECTED"), W * 0.5f, H * 0.15f + Mark.Y + 24.0f * UIScale,
				FLinearColor(0.68f, 0.64f, 0.57f, SubA), 1.15f * UIScale, KamraType::Light, 520, false);
			KamraType::DrawCentred(Canvas, TEXT("© 2026 ROBIN CALAMATTA"), W * 0.5f, H - 46.0f * UIScale,
				FLinearColor(0.45f, 0.42f, 0.38f, 0.7f * SubA), 0.9f * UIScale, KamraType::Light, 300, false);
		}
	}
	if (Menu.IsOpen() && !bLeaving)
	{
		const float Width = 620.0f * UIScale;
		DrawMenuPanel((W - Width) * 0.5f, H * 0.52f, Width, FLinearColor(0.02f, 0.01f, 0.01f, 0.55f), FLinearColor(0.86f, 0.82f, 0.74f, 1.0f),
			FLinearColor(0.62f, 0.04f, 0.04f, 1.0f), /*bCardStyle*/ false);
	}
	DrawFade();
}

#undef LOCTEXT_NAMESPACE
