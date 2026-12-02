// KAMRA — the hotel's puzzles (see header).

#include "Gameplay/KamraPuzzles.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Gameplay/KamraStoryActors.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Save/KamraProfile.h"
#include "Sound/SoundBase.h"
#include "UI/KamraHUD.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "KamraPuzzle"

namespace KamraPuzzleLocal
{
	AKamraHUD* PuzzleHUD(const UObject* Context)
	{
		const APlayerController* PC = UGameplayStatics::GetPlayerController(Context, 0);
		return PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr;
	}

	UBoxComponent* PuzzleVolume(AActor* Owner, const FVector& Extent)
	{
		UBoxComponent* Box = Owner->CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
		Box->SetBoxExtent(Extent);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		return Box;
	}

	const TCHAR* NoteName(int32 Index)
	{
		static const TCHAR* Names[] = { TEXT("C"), TEXT("D"), TEXT("E"), TEXT("F"), TEXT("G"), TEXT("A"), TEXT("B") };
		return Names[FMath::Clamp(Index, 0, 6)];
	}
}
using namespace KamraPuzzleLocal;

// ------------------------------------------------------------------ Puzzle

AKamraPuzzle::AKamraPuzzle()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = PuzzleVolume(this, FVector(30.0f, 30.0f, 40.0f));
	SetRootComponent(Volume);
}

void AKamraPuzzle::BeginPlay()
{
	Super::BeginPlay();
	Dials.Init(0, FMath::Max(DialMax.Num(), Kind == EKamraPuzzleKind::Telephone ? 3 : 0));
	if (Kind == EKamraPuzzleKind::Telephone && DialMax.Num() == 0)
	{
		DialMax = { 9, 9, 9 };
	}
}

bool AKamraPuzzle::IsPuzzleSolved(const UObject* WorldContext, FName Id)
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(WorldContext);
	return Profile && Profile->HasDiscovery(DiscoveryKey(Id));
}

bool AKamraPuzzle::IsSolved() const
{
	return bSolvedHere || (bRecordDiscovery && IsPuzzleSolved(this, PuzzleId));
}

void AKamraPuzzle::Sound(FName Name, float Vol) const
{
	if (Name.IsNone())
	{
		return;
	}
	const FString Package = FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s"), *Name.ToString());
	if (FPackageName::DoesPackageExist(Package))
	{
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Name.ToString())))
		{
			UGameplayStatics::PlaySoundAtLocation(this, S, GetActorLocation(), Vol);
		}
	}
}

FText AKamraPuzzle::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return Prompt.IsEmpty() ? LOCTEXT("Examine", "Examine") : Prompt;
}

void AKamraPuzzle::Interact_Implementation(AActor* Interactor)
{
	switch (Kind)
	{
	case EKamraPuzzleKind::Melody: OpenMelody(); break;
	case EKamraPuzzleKind::Telephone: OpenTelephone(); break;
	case EKamraPuzzleKind::FuseBox: OpenFuseBox(); break;
	default: OpenDials(); break;
	}
}

void AKamraPuzzle::Refresh()
{
	// Menu items read their values live; nothing to rebuild.
}

bool AKamraPuzzle::TryAnswer(const TArray<int32>& Answer)
{
	if (Answer == Solution)
	{
		Solve();
		return true;
	}
	return false;
}

void AKamraPuzzle::Solve()
{
	bSolvedHere = true;
	if (UKamraProfileSubsystem* Profile = bRecordDiscovery ? UKamraProfileSubsystem::Get(this) : nullptr)
	{
		Profile->RecordDiscovery(DiscoveryKey(PuzzleId));
	}
	Sound(SolvedSound, 0.9f);
	FKamraFractureFX::Pulse(this, 0.4f);
	if (AKamraHUD* HUD = PuzzleHUD(this))
	{
		if (FKamraMenuPage* Top = HUD->Menu.Top())
		{
			Top->Body = SolvedText;
		}
		else
		{
			HUD->ShowMessage(SolvedText, 6.0f);
		}
	}
	for (const FName& Doc : RewardDocuments)
	{
		KamraReadDocument(this, Doc); // opens on top of the puzzle page; you read it, put it down, and it is in your notebook
	}
	if (OnSolvedHook)
	{
		TFunction<void()> Hook = MoveTemp(OnSolvedHook);
		OnSolvedHook = nullptr;
		Hook();
	}
}

void AKamraPuzzle::OpenDials()
{
	AKamraHUD* HUD = PuzzleHUD(this);
	if (!HUD)
	{
		return;
	}
	FKamraMenuPage Page;
	Page.Title = Title;
	Page.Body = IsSolved() ? SolvedText : Intro;
	Page.Footer = IsSolved() ? FText::GetEmpty() : LOCTEXT("DialFooter", "Left / right (or confirm) to turn a dial.");
	TWeakObjectPtr<AKamraPuzzle> Weak(this);
	if (!IsSolved())
	{
		for (int32 Index = 0; Index < DialMax.Num(); ++Index)
		{
			FKamraMenuItem Dial;
			Dial.Label = DialLabels.IsValidIndex(Index) ? DialLabels[Index] : FText::AsNumber(Index + 1);
			Dial.Value = [Weak, Index]() { return Weak.IsValid() && Weak->Dials.IsValidIndex(Index) ? FText::AsNumber(Weak->Dials[Index]) : FText::GetEmpty(); };
			Dial.OnAdjust = [Weak, Index](int32 Step)
			{
				if (!Weak.IsValid() || !Weak->Dials.IsValidIndex(Index)) { return; }
				const int32 Range = Weak->DialMax[Index] + 1;
				Weak->Dials[Index] = ((Weak->Dials[Index] + Step) % Range + Range) % Range;
				Weak->Sound(Weak->TickSound, 0.5f);
			};
			Dial.OnConfirm = [Dial]() { Dial.OnAdjust(1); };
			Page.Items.Add(Dial);
		}
		FKamraMenuItem Try;
		Try.Label = ActionLabel.IsEmpty() ? LOCTEXT("TryIt", "Try it") : ActionLabel;
		Try.OnConfirm = [Weak]()
		{
			if (!Weak.IsValid()) { return; }
			if (!Weak->TryAnswer(Weak->Dials))
			{
				Weak->Sound(Weak->WrongSound, 0.9f);
				if (AKamraHUD* H = PuzzleHUD(Weak.Get())) { if (FKamraMenuPage* Top = H->Menu.Top()) { Top->Body = Weak->WrongText; } }
			}
		};
		Page.Items.Add(Try);
	}
	FKamraMenuItem Leave;
	Leave.Label = LOCTEXT("StepAway", "Step away");
	Leave.OnConfirm = [Weak]() { if (Weak.IsValid()) { if (AKamraHUD* H = PuzzleHUD(Weak.Get())) { H->CloseMenu(); } } };
	Page.Items.Add(Leave);
	HUD->OpenMenu(Page);
}

void AKamraPuzzle::OpenMelody()
{
	AKamraHUD* HUD = PuzzleHUD(this);
	if (!HUD)
	{
		return;
	}
	Played.Reset();
	FKamraMenuPage Page;
	Page.Title = Title;
	Page.Body = IsSolved() ? SolvedText : Intro;
	TWeakObjectPtr<AKamraPuzzle> Weak(this);
	for (int32 Note = 0; Note < 7; ++Note)
	{
		FKamraMenuItem Key;
		Key.Label = FText::FromString(FString::Printf(TEXT("%s"), NoteName(Note)));
		Key.OnConfirm = [Weak, Note]()
		{
			if (!Weak.IsValid()) { return; }
			Weak->Sound(FName(*FString::Printf(TEXT("SFX_Piano_Note_%s"), NoteName(Note))), 0.9f);
			Weak->Played.Add(Note);
			if (Weak->Played.Num() > Weak->Solution.Num()) { Weak->Played.RemoveAt(0); }
			FString Line;
			for (const int32 P : Weak->Played) { Line += FString(NoteName(P)) + TEXT("  "); }
			if (!Weak->IsSolved() && Weak->Played == Weak->Solution)
			{
				Weak->Solve();
				return;
			}
			if (AKamraHUD* H = PuzzleHUD(Weak.Get())) { if (FKamraMenuPage* Top = H->Menu.Top()) { Top->Body = FText::Format(LOCTEXT("Playing", "{0}\n\n{1}"), Weak->IsSolved() ? Weak->SolvedText : Weak->Intro, FText::FromString(Line)); } }
		};
		Page.Items.Add(Key);
	}
	FKamraMenuItem Leave;
	Leave.Label = LOCTEXT("CloseLid", "Close the lid");
	Leave.OnConfirm = [Weak]() { if (Weak.IsValid()) { if (AKamraHUD* H = PuzzleHUD(Weak.Get())) { H->CloseMenu(); } } };
	Page.Items.Add(Leave);
	HUD->OpenMenu(Page);
}

FText AKamraPuzzle::TelephoneAnswer(int32 Number)
{
	switch (Number)
	{
	case 0: return LOCTEXT("PhoneOperator", "\"Operator.\" A woman's voice, very bored, very far away. \"The manager's safe? Mister Voss always set it to the night it happened. The day, then the month. Will there be anything else?\"");
	case 312: return LOCTEXT("PhoneCharlotte", "It rings once. A child picks up and breathes. \"It's cold, Danny. Are you coming up?\" Then the line is only wind.");
	case 319: return LOCTEXT("PhoneEvelyn", "\"Room three-nineteen.\" Evelyn, whispering. \"You shouldn't have brought him here. ... You know exactly who I am.\"");
	case 14: return LOCTEXT("PhoneVoss", "\"Ward C, nurses' station.\" A calm man. \"Patient zero-one-four, is that you? You should be in your room, Daniel. We've been expecting your call.\"");
	case 309: return LOCTEXT("PhoneHarrow", "A party, very far down the line: glasses, a band, laughter. A man says \"Harrow? Harrow's still at the piano,\" and everyone laughs.");
	default: return LOCTEXT("PhoneNobody", "The number rings and rings. Somebody picks up, breathes, and puts it down.");
	}
}

void AKamraPuzzle::OpenTelephone()
{
	AKamraHUD* HUD = PuzzleHUD(this);
	if (!HUD)
	{
		return;
	}
	FKamraMenuPage Page;
	Page.Title = Title;
	Page.Body = Intro;
	Page.Footer = LOCTEXT("PhoneFooter", "Turn the dial for each digit, then dial. 0-0-0 is the operator.");
	TWeakObjectPtr<AKamraPuzzle> Weak(this);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FKamraMenuItem Digit;
		Digit.Label = FText::Format(LOCTEXT("Digit", "Digit {0}"), Index + 1);
		Digit.Value = [Weak, Index]() { return Weak.IsValid() && Weak->Dials.IsValidIndex(Index) ? FText::AsNumber(Weak->Dials[Index]) : FText::GetEmpty(); };
		Digit.OnAdjust = [Weak, Index](int32 Step)
		{
			if (!Weak.IsValid() || !Weak->Dials.IsValidIndex(Index)) { return; }
			Weak->Dials[Index] = ((Weak->Dials[Index] + Step) % 10 + 10) % 10;
			Weak->Sound(Weak->TickSound, 0.4f);
		};
		Digit.OnConfirm = [Digit]() { Digit.OnAdjust(1); };
		Page.Items.Add(Digit);
	}
	FKamraMenuItem Call;
	Call.Label = LOCTEXT("Dial", "Dial");
	Call.OnConfirm = [Weak]()
	{
		if (!Weak.IsValid() || Weak->Dials.Num() < 3) { return; }
		const int32 Number = Weak->Dials[0] * 100 + Weak->Dials[1] * 10 + Weak->Dials[2];
		const FText Answer = TelephoneAnswer(Number);
		if (AKamraHUD* H = PuzzleHUD(Weak.Get())) { if (FKamraMenuPage* Top = H->Menu.Top()) { Top->Body = Answer; } }
		if (Number == 0)
		{
			if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(Weak.Get())) { Profile->RecordDiscovery(DiscoveryKey(Weak->PuzzleId)); }
		}
		if (Number == 14 || Number == 312)
		{
			FKamraFractureFX::Pulse(Weak.Get(), 0.7f);
		}
	};
	Page.Items.Add(Call);
	FKamraMenuItem Hang;
	Hang.Label = LOCTEXT("HangUp", "Hang up");
	Hang.OnConfirm = [Weak]() { if (Weak.IsValid()) { if (AKamraHUD* H = PuzzleHUD(Weak.Get())) { H->CloseMenu(); } } };
	Page.Items.Add(Hang);
	HUD->OpenMenu(Page);
}

void AKamraPuzzle::OpenFuseBox()
{
	if (IsSolved())
	{
		AKamraHUD::ShowMessageFor(this, SolvedText, 4.0f);
		return;
	}
	const int32 Found = AKamraFuse::FusesFound(this);
	if (Found >= 3)
	{
		AKamraHUD* HUD = PuzzleHUD(this);
		if (HUD)
		{
			FKamraMenuPage Page;
			Page.Title = Title;
			Page.Body = LOCTEXT("FusesIn", "You press the three fuses home, one after another, and throw the big lever.");
			FKamraMenuItem Ok;
			Ok.Label = LOCTEXT("StepBackBox", "Step back");
			TWeakObjectPtr<AKamraPuzzle> Weak(this);
			Ok.OnConfirm = [Weak]() { if (Weak.IsValid()) { if (AKamraHUD* H = PuzzleHUD(Weak.Get())) { H->CloseMenu(); } } };
			Page.Items.Add(Ok);
			HUD->OpenMenu(Page);
		}
		Solve();
		return;
	}
	Sound(WrongSound, 0.6f);
	AKamraHUD::ShowMessageFor(this, FText::Format(LOCTEXT("FusesMissing", "{0} Three fuse holders, {1} of them filled. The rest of the fuses must be somewhere in the building."), Intro, Found), 6.0f);
}

// ------------------------------------------------------------------ Fuses

AKamraFuse::AKamraFuse()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = PuzzleVolume(this, FVector(14.0f, 14.0f, 10.0f));
	SetRootComponent(Volume);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Fuse = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fuse"));
	Fuse->SetupAttachment(Volume);
	Fuse->SetStaticMesh(Cylinder.Get());
	Fuse->SetRelativeRotation(FRotator(90, 0, 0));
	Fuse->SetRelativeScale3D(FVector(0.05f, 0.05f, 0.1f));
	Fuse->SetRelativeLocation(FVector(0, 0, -6.0f));
	Fuse->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKamraFuse::BeginPlay()
{
	Super::BeginPlay();
	const FString Package = TEXT("/Game/Kamra/Materials/Surfaces/MI_Brass");
	if (FPackageName::DoesPackageExist(Package))
	{
		Fuse->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kamra/Materials/Surfaces/MI_Brass.MI_Brass")));
	}
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	if (Profile && Profile->HasDiscovery(DiscoveryKey(Index)))
	{
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
	}
}

int32 AKamraFuse::FusesFound(const UObject* WorldContext)
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(WorldContext);
	int32 Count = 0;
	for (int32 I = 1; I <= 3; ++I)
	{
		Count += (Profile && Profile->HasDiscovery(DiscoveryKey(I))) ? 1 : 0;
	}
	return Count;
}

FText AKamraFuse::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return LOCTEXT("TakeFuse", "Take the fuse");
}

void AKamraFuse::Interact_Implementation(AActor* Interactor)
{
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->RecordDiscovery(DiscoveryKey(Index));
	}
	UGameplayStatics::PlaySoundAtLocation(this, LoadObject<USoundBase>(nullptr, TEXT("/Game/Kamra/Audio/SFX/SFX_Pickup.SFX_Pickup")), GetActorLocation(), 0.7f);
	AKamraHUD::ShowMessageFor(this, FText::Format(LOCTEXT("GotFuse", "A heavy ceramic fuse, brass caps. ({0} of 3.) The fuse box is in the service corridor."), FusesFound(this)), 5.0f);
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

#undef LOCTEXT_NAMESPACE
