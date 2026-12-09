// KAMRA — the hotel's puzzles (see header).

#include "Gameplay/KamraPuzzles.h"

#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Gameplay/KamraLiftCar.h"
#include "Gameplay/KamraNoiseSubsystem.h"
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
	if (Kind == EKamraPuzzleKind::FuseBox)
	{
		DressFuseBox();
	}
}

void AKamraPuzzle::DressFuseBox()
{
	// The box stands on a wall; the corridor is towards -X of this actor (its front). Everything is added at run time,
	// so the hotel map does not need rebuilding.
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	auto Mat = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Kamra/Materials/Surfaces/%s.%s"), Name, Name)); };
	auto Part = [this](UStaticMesh* Mesh, const FVector& At, const FVector& SizeCm, UMaterialInterface* Material, const FRotator& Rot = FRotator::ZeroRotator) -> UStaticMeshComponent*
	{
		if (!Mesh) { return nullptr; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(GetRootComponent());
		C->SetStaticMesh(Mesh);
		C->SetRelativeLocationAndRotation(At, Rot);
		C->SetRelativeScale3D(SizeCm / 100.0f);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Material) { C->SetMaterial(0, Material); }
		C->RegisterComponent();
		return C;
	};
	// Hazard-yellow frame, a steel door, a black lever.
	Part(Cube, FVector(14.0f, 0, 0), FVector(4.0f, 104.0f, 134.0f), Mat(TEXT("MI_Paint_Ochre")));
	Part(Cube, FVector(11.0f, 0, -4.0f), FVector(3.0f, 86.0f, 106.0f), Mat(TEXT("MI_Steel_Brushed")));
	Part(Cube, FVector(11.0f, 0, -60.0f), FVector(3.5f, 104.0f, 8.0f), Mat(TEXT("MI_Rubber_Black")));
	Part(Cube, FVector(5.0f, 34.0f, 0.0f), FVector(6.0f, 6.0f, 40.0f), Mat(TEXT("MI_Rubber_Black")));
	Part(Cylinder, FVector(3.0f, 34.0f, -22.0f), FVector(8.0f, 8.0f, 12.0f), Mat(TEXT("MI_Bakelite_Oxblood")), FRotator(0, 0, 90.0f));
	// Three fuse windows: dark and empty, brass once you have found that fuse.
	FuseWindows.Reset();
	for (int32 I = 0; I < 3; ++I)
	{
		FuseWindows.Add(Part(Cylinder, FVector(8.0f, -30.0f + 22.0f * I, 22.0f), FVector(9.0f, 9.0f, 4.0f), Mat(TEXT("MI_Plastic_Black")), FRotator(90.0f, 0, 0)));
	}
	// The lamp: red while the power is off.
	FuseBulb = Part(Sphere, FVector(7.0f, 0, 58.0f), FVector(7.0f, 7.0f, 7.0f), Mat(TEXT("MI_Emissive_Red")));
	FuseLamp = NewObject<UPointLightComponent>(this);
	FuseLamp->SetupAttachment(GetRootComponent());
	FuseLamp->SetRelativeLocation(FVector(-14.0f, 0, 58.0f));
	FuseLamp->SetIntensityUnits(ELightUnits::Candelas);
	FuseLamp->SetIntensity(4.0f);
	FuseLamp->SetAttenuationRadius(260.0f);
	FuseLamp->SetLightColor(FLinearColor(1.0f, 0.08f, 0.04f));
	FuseLamp->SetCastShadows(false);
	FuseLamp->RegisterComponent();
	// A caged work light above it, so it is found in the dark (a small pool, not a bright room).
	Part(Sphere, FVector(-6.0f, 0, 96.0f), FVector(9.0f, 9.0f, 9.0f), Mat(TEXT("MI_Emissive_Bulb")));
	if (UPointLightComponent* Work = NewObject<UPointLightComponent>(this))
	{
		Work->SetupAttachment(GetRootComponent());
		Work->SetRelativeLocation(FVector(-30.0f, 0, 92.0f));
		Work->SetIntensityUnits(ELightUnits::Candelas);
		Work->SetIntensity(9.0f);
		Work->SetAttenuationRadius(420.0f);
		Work->SetLightColor(FLinearColor(1.0f, 0.72f, 0.42f));
		Work->RegisterComponent();
	}
	// Stencilled lettering on the door.
	auto Letters = [this](const FText& Text, float Z, float Size, const FColor& Colour)
	{
		UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
		T->SetupAttachment(GetRootComponent());
		T->SetRelativeLocationAndRotation(FVector(9.0f, 0, Z), FRotator(0, 180.0f, 0)); // reads from the corridor
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetWorldSize(Size);
		T->SetTextRenderColor(Colour);
		T->SetText(Text);
		T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		T->RegisterComponent();
	};
	Letters(LOCTEXT("FuseSign", "MAIN FUSES"), 40.0f, 11.0f, FColor(210, 160, 50));
	Letters(LOCTEXT("FuseSign2", "DANGER - 440 V"), -42.0f, 7.0f, FColor(170, 30, 25));
	// Nothing may stand in front of it: a staff locker built in the old spot is moved along the wall (maps built before the fix).
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
		const FString Name = (Mesh && Mesh->GetStaticMesh()) ? Mesh->GetStaticMesh()->GetName() : FString();
		const UMaterialInterface* Paint = Mesh ? Mesh->GetMaterial(0) : nullptr;
		const bool bLocker = Name.Contains(TEXT("Locker")) || (Paint && Paint->GetName().Contains(TEXT("Paint_Teal")));
		const FVector At = It->GetActorLocation();
		if (bLocker && FMath::Abs(At.X - GetActorLocation().X) < 90.0f && FMath::Abs(At.Y - GetActorLocation().Y) < 95.0f)
		{
			Mesh->SetMobility(EComponentMobility::Movable);
			It->SetActorLocation(FVector(At.X, GetActorLocation().Y + 680.0f, At.Z)); // past the other lockers, short of the boiler door
		}
	}
	Volume->SetBoxExtent(FVector(30.0f, 55.0f, 70.0f)); // the whole panel is the thing you use
	RefreshFuseBox();

	// The first night: a plain note on the front desk says what to do and where (Docs/ONBOARDING.md).
	if (PuzzleId == FName(TEXT("Power")) && !IsSolved() && GetWorld())
	{
		const FVector Desk(-330.0f, 70.0f, 0.0f);
		FHitResult Hit;
		FCollisionQueryParams Params(TEXT("PowerNote"), false, this);
		const bool bTop = GetWorld()->LineTraceSingleByChannel(Hit, Desk + FVector(0, 0, 260.0f), Desk - FVector(0, 0, 20.0f), ECC_Visibility, Params);
		const FVector At = (bTop ? Hit.ImpactPoint : Desk + FVector(0, 0, 105.0f)) + FVector(0, 0, 12.0f);
		FActorSpawnParameters Spawn;
		Spawn.bDeferConstruction = true;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AKamraDocumentPickup* Note = GetWorld()->SpawnActor<AKamraDocumentPickup>(AKamraDocumentPickup::StaticClass(), FTransform(At), Spawn))
		{
			Note->DocumentId = TEXT("PowerNote");
			Note->bStoreInFurniture = false;
			Note->FinishSpawning(FTransform(At));
			// A stub of candle beside it, so the paper is seen in the dark lobby.
			UPointLightComponent* Glow = NewObject<UPointLightComponent>(Note);
			Glow->SetupAttachment(Note->GetRootComponent());
			Glow->SetRelativeLocation(FVector(0, 0, 30.0f));
			Glow->SetIntensityUnits(ELightUnits::Candelas);
			Glow->SetIntensity(2.5f);
			Glow->SetAttenuationRadius(170.0f);
			Glow->SetLightColor(FLinearColor(1.0f, 0.62f, 0.3f));
			Glow->SetCastShadows(false);
			Glow->RegisterComponent();
		}
	}
}

void AKamraPuzzle::RefreshFuseBox()
{
	if (Kind != EKamraPuzzleKind::FuseBox)
	{
		return;
	}
	const bool bOn = IsSolved();
	const int32 Found = bOn ? 3 : AKamraFuse::FusesFound(this);
	UMaterialInterface* Brass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kamra/Materials/Surfaces/MI_Brass.MI_Brass"));
	for (int32 I = 0; I < FuseWindows.Num(); ++I)
	{
		if (FuseWindows[I] && I < Found && Brass) { FuseWindows[I]->SetMaterial(0, Brass); }
	}
	if (bOn)
	{
		if (FuseLamp) { FuseLamp->SetLightColor(FLinearColor(1.0f, 0.75f, 0.45f)); }
		if (FuseBulb)
		{
			if (UMaterialInterface* Warm = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kamra/Materials/Surfaces/MI_Emissive_Bulb.MI_Emissive_Bulb"))) { FuseBulb->SetMaterial(0, Warm); }
		}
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
	case 0: return LOCTEXT("PhoneOperator", "\"Operator. The manager's safe? Mister Voss always set it to the night it happened. Day, then month. Anything else?\"");
	case 312: return LOCTEXT("PhoneCharlotte", "It rings once. A child picks up and breathes. \"It's cold, Danny. Are you coming up?\" Then the line is only wind.");
	case 319: return LOCTEXT("PhoneEvelyn", "\"Room three-nineteen.\" Evelyn, whispering. \"You shouldn't have brought him here. ... You know exactly who I am.\"");
	case 14: return LOCTEXT("PhoneVoss", "\"Ward C, nurses' station. Fourteen, is that you? You should be in your room, Daniel. We've been expecting your call.\"");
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
		RefreshFuseBox();
		AKamraLiftCar::PowerRestored(this);
		return;
	}
	RefreshFuseBox();
	Sound(WrongSound, 0.6f);
	// The maintenance man's note, taped inside the lid: where he put the spares.
	AKamraHUD::ShowMessageFor(this, FText::Format(LOCTEXT("FusesMissing", "{0} Three fuse holders, {1} of them filled. Taped inside the lid, in pencil: \"SPARES - one sent up on the dumbwaiter (kitchen). One in No. 3 machine (laundry). One in the book nobody reads (library). Don't touch the main. - W.\""), Intro, Found), 10.0f);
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
	// Hidden until you have got at it (and never there at all in a wrong place).
	Fuse->SetVisibility(!bDecoy && StepTexts.Num() == 0);
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	if (!bDecoy && Profile && Profile->HasDiscovery(DiscoveryKey(Index)))
	{
		bTaken = true;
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
	if (bDecoy)
	{
		return StepPrompts.IsValidIndex(0) ? StepPrompts[0] : LOCTEXT("LookHere", "Look");
	}
	if (Step < StepTexts.Num())
	{
		return StepPrompts.IsValidIndex(Step) ? StepPrompts[Step] : LOCTEXT("KeepGoing", "Keep going");
	}
	return LOCTEXT("TakeFuse", "Take the fuse");
}

void AKamraFuse::PlayStep(int32 StepIndex, AActor* Interactor)
{
	if (StepSounds.IsValidIndex(StepIndex) && !StepSounds[StepIndex].IsNone())
	{
		const FString Path = FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s.%s"), *StepSounds[StepIndex].ToString(), *StepSounds[StepIndex].ToString());
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Path))
		{
			UGameplayStatics::PlaySoundAtLocation(this, S, GetActorLocation(), 0.9f);
		}
	}
	if (StepNoise.IsValidIndex(StepIndex) && StepNoise[StepIndex] > 0.0f)
	{
		UKamraNoiseSubsystem::Report(this, GetActorLocation(), StepNoise[StepIndex], Interactor, TEXT("FuseHunt"));
	}
	if (StepTexts.IsValidIndex(StepIndex))
	{
		AKamraHUD::ShowMessageFor(this, StepTexts[StepIndex], 8.0f);
	}
}

void AKamraFuse::Interact_Implementation(AActor* Interactor)
{
	if (bTaken)
	{
		return;
	}
	if (bDecoy)
	{
		PlayStep(0, Interactor);
		return;
	}
	if (Step < StepTexts.Num())
	{
		PlayStep(Step, Interactor);
		++Step;
		if (Step == StepTexts.Num())
		{
			Fuse->SetVisibility(true);
		}
		return;
	}
	bTaken = true;
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->RecordDiscovery(DiscoveryKey(Index));
	}
	UGameplayStatics::PlaySoundAtLocation(this, LoadObject<USoundBase>(nullptr, TEXT("/Game/Kamra/Audio/SFX/SFX_Pickup.SFX_Pickup")), GetActorLocation(), 0.7f);
	const int32 Found = FusesFound(this);
	AKamraHUD::ShowMessageFor(this, Found >= 3
		? LOCTEXT("GotFuse3", "A heavy ceramic fuse, brass caps. That is three. The fuse box is in the service corridor, behind the kitchens.")
		: FText::Format(LOCTEXT("GotFuse", "A heavy ceramic fuse, brass caps. ({0} of 3.)"), Found), 5.0f);
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

#undef LOCTEXT_NAMESPACE
