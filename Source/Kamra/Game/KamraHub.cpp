// KAMRA — the hotel as a hub: the Attendant at the night desk, the evidence board, the register, and the endings.

#include "Game/KamraHub.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/KamraRun.h"
#include "Game/KamraStory.h"
#include "Gameplay/KamraStoryActors.h"
#include "GameFramework/PlayerController.h"
#include "KamraGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Save/KamraProfile.h"
#include "Sound/SoundBase.h"
#include "UI/KamraHUD.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "Kamra"

namespace
{
	template <typename T>
	T* LoadIfExists(const TCHAR* Package)
	{
		if (!FPackageName::DoesPackageExist(Package))
		{
			return nullptr;
		}
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), Package, *FPackageName::GetShortName(Package)));
	}

	UBoxComponent* MakeVolume(AActor* Owner, const FVector& Extent)
	{
		UBoxComponent* Box = Owner->CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
		Box->SetBoxExtent(Extent);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		return Box;
	}

	AKamraHUD* LocalHUD(const UObject* Context)
	{
		const APlayerController* PC = UGameplayStatics::GetPlayerController(Context, 0);
		return PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr;
	}

	bool HasSecured(UKamraProfileSubsystem* Profile, const FGameplayTag& Tag)
	{
		return Profile && Profile->GetProfile()->SecuredEvidence.ContainsByPredicate([&Tag](const FKamraInventoryItem& Item) { return Item.ItemTag == Tag; });
	}
}

bool KamraAllEvidenceSecured(const UObject* WorldContext)
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(WorldContext);
	for (const FGameplayTag& Tag : UKamraRunSubsystem::StoryEvidenceTags())
	{
		if (!HasSecured(Profile, Tag))
		{
			return false;
		}
	}
	return Profile != nullptr;
}

// ------------------------------------------------------------------ Attendant

AKamraAttendant::AKamraAttendant()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = MakeVolume(this, FVector(40.0f, 40.0f, 100.0f));
	SetRootComponent(Volume);

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Figure = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Figure"));
	Figure->SetupAttachment(Volume);
	Figure->SetStaticMesh(Cylinder.Get());
	Figure->SetRelativeLocation(FVector(0, 0, 0));
	Figure->SetRelativeScale3D(FVector(0.45f, 0.35f, 2.0f)); // greybox: a tall dark column of a man
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Hum = CreateDefaultSubobject<UAudioComponent>(TEXT("Hum"));
	Hum->SetupAttachment(Volume);
	Hum->bAutoActivate = false;
	Hum->bOverrideAttenuation = true;
	Hum->AttenuationOverrides.bAttenuate = true;
	Hum->AttenuationOverrides.bSpatialize = true;
	Hum->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	Hum->AttenuationOverrides.AttenuationShapeExtents = FVector(100, 0, 0);
	Hum->AttenuationOverrides.FalloffDistance = 700.0f;
}

void AKamraAttendant::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Model = LoadIfExists<UStaticMesh>(TEXT("/Game/Kamra/Meshes/Characters/SM_Attendant")))
	{
		Figure->SetStaticMesh(Model);
		Figure->SetRelativeScale3D(FVector::OneVector);
		Figure->SetRelativeRotation(FRotator(0, -90, 0));
		Figure->SetRelativeLocation(FVector(0, 0, -100.0f));
	}
	else if (UMaterialInterface* Dark = LoadIfExists<UMaterialInterface>(TEXT("/Game/Kamra/Materials/Surfaces/MI_Velvet_Burgundy")))
	{
		Figure->SetMaterial(0, Dark);
	}
	if (USoundBase* Loop = LoadIfExists<USoundBase>(TEXT("/Game/Kamra/Audio/SFX/SFX_Attendant_Hum_Loop")))
	{
		Hum->SetSound(Loop);
	}
	if (!KeySound)
	{
		KeySound = LoadIfExists<USoundBase>(TEXT("/Game/Kamra/Audio/SFX/SFX_Key_Handover"));
	}
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	SetPresent(Profile && Profile->GetProfile()->bCompletedSlice);
}

void AKamraAttendant::SetPresent(bool bPresent)
{
	bIsPresent = bPresent;
	SetActorHiddenInGame(!bPresent);
	SetActorEnableCollision(bPresent);
	if (bPresent && Hum->Sound)
	{
		Hum->Play();
	}
	else
	{
		Hum->Stop();
	}
}

FText AKamraAttendant::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return FKamraStory::Stage(this) >= 3 ? LOCTEXT("SpeakVoss", "Speak to the man at the desk") : LOCTEXT("SpeakClerk", "Speak to the night manager");
}

void AKamraAttendant::Interact_Implementation(AActor* Interactor)
{
	AKamraHUD* HUD = LocalHUD(this);
	UKamraRunSubsystem* Run = GetGameInstance()->GetSubsystem<UKamraRunSubsystem>();
	if (!HUD || !Run)
	{
		return;
	}
	TWeakObjectPtr<AKamraAttendant> WeakThis(this);
	auto Handover = [WeakThis](TFunction<void(UKamraRunSubsystem*)> Go)
	{
		AKamraAttendant* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		if (Self->KeySound)
		{
			UGameplayStatics::PlaySound2D(Self, Self->KeySound);
		}
		if (AKamraHUD* H = LocalHUD(Self))
		{
			H->Menu.Close();
			H->FadeTo(1.0f, 1.8f);
		}
		FTimerHandle Handle;
		TWeakObjectPtr<AKamraAttendant> Weak2 = WeakThis;
		Self->GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Self, [Weak2, Go]()
		{
			if (Weak2.IsValid())
			{
				Go(Weak2->GetGameInstance()->GetSubsystem<UKamraRunSubsystem>());
			}
		}), 2.0f, false);
	};

	FKamraMenuPage Page;
	const int32 Stage = FKamraStory::Stage(this);
	Page.Title = Stage >= 3 ? LOCTEXT("NurseStation", "NURSES' STATION - WARD C") : LOCTEXT("NightDesk", "THE FRONT DESK");
	Page.Body = FKamraStory::AttendantGreeting(Stage);
	if (Stage >= 1) { FKamraFractureFX::Pulse(this, 0.25f * Stage); }
	const int32 Next = Run->NextChapter();
	if (UKamraRunSubsystem::Chapters().IsValidIndex(Next))
	{
		const FKamraChapter& Chapter = UKamraRunSubsystem::Chapters()[Next];
		Page.Footer = Chapter.AttendantLine;
		FKamraMenuItem Room;
		Room.Label = FText::Format(LOCTEXT("TakeKey", "Take the key to {0}"), Chapter.Title);
		Room.OnConfirm = [Handover, Next]() { Handover([Next](UKamraRunSubsystem* R) { R->EnterChapter(Next); }); };
		Page.Items.Add(Room);
	}
	else
	{
		Page.Footer = LOCTEXT("AllDone", "Every key is back on its hook but one. The register is open on the desk. Outside the front doors, someone small is standing in the snow.");
	}
	FKamraMenuItem Random;
	Random.Label = LOCTEXT("AnyRoom", "Any room. Surprise me.");
	Random.OnConfirm = [Handover]() { Handover([](UKamraRunSubsystem* R) { R->EnterRandomRoom(); }); };
	Page.Items.Add(Random);

	if (Stage >= 1)
	{
		// "You've never once asked what you did."
		FKamraMenuItem Ask;
		Ask.Label = Stage >= 3 ? LOCTEXT("AskVoss", "\"Dr. Voss.\"") : LOCTEXT("AskWhat", "\"What happened here?\"");
		Ask.OnConfirm = [WeakThis, Stage]()
		{
			if (!WeakThis.IsValid()) { return; }
			if (AKamraHUD* H = LocalHUD(WeakThis.Get()))
			{
				if (FKamraMenuPage* Top = H->Menu.Top())
				{
					Top->Body = Stage >= 3
						? LOCTEXT("VossAnswer", "\"I am the only person who ever understood you, Daniel, and I am the reason you are still here. Both of those are true. Decide which one you can live with.\"")
						: LOCTEXT("WhatAnswer", "\"You keep asking what happened here. You've never once asked what you did.\"");
				}
			}
			FKamraFractureFX::Pulse(WeakThis.Get(), 0.6f);
		};
		Page.Items.Add(Ask);
	}
	FKamraMenuItem Leave;
	Leave.Label = LOCTEXT("NotTonight", "Not tonight");
	Leave.OnConfirm = [WeakThis]() { if (WeakThis.IsValid()) { if (AKamraHUD* H = LocalHUD(WeakThis.Get())) { H->CloseMenu(); } } };
	Page.Items.Add(Leave);
	HUD->OpenMenu(Page);
}

// ------------------------------------------------------------------ Evidence board

AKamraEvidenceBoard::AKamraEvidenceBoard()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = MakeVolume(this, FVector(10.0f, 90.0f, 60.0f));
	SetRootComponent(Volume);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Board = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Board"));
	Board->SetupAttachment(Volume);
	Board->SetStaticMesh(Cube.Get());
	Board->SetRelativeScale3D(FVector(0.04f, 1.8f, 1.2f));
	Board->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKamraEvidenceBoard::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Model = LoadIfExists<UStaticMesh>(TEXT("/Game/Kamra/Meshes/Hub/SM_EvidenceBoard")))
	{
		Board->SetStaticMesh(Model);
		Board->SetRelativeScale3D(FVector::OneVector);
		Board->SetRelativeRotation(FRotator(0, -90, 0));
	}
	else if (UMaterialInterface* Cork = LoadIfExists<UMaterialInterface>(TEXT("/Game/Kamra/Materials/Surfaces/MI_Paint_Ochre")))
	{
		Board->SetMaterial(0, Cork);
	}
	// Pin a card for each secured piece.
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	UStaticMesh* Card = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Paper = LoadIfExists<UMaterialInterface>(TEXT("/Game/Kamra/Materials/Surfaces/MI_Paper_Cream"));
	int32 Slot = 0;
	for (const FGameplayTag& Tag : UKamraRunSubsystem::StoryEvidenceTags())
	{
		if (HasSecured(Profile, Tag))
		{
			UStaticMeshComponent* Pin = NewObject<UStaticMeshComponent>(this);
			Pin->SetupAttachment(Board);
			Pin->RegisterComponent();
			Pin->SetStaticMesh(Card);
			Pin->SetMaterial(0, Paper);
			Pin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			const float Y = -60.0f + (Slot % 4) * 40.0f;
			const float Z = 25.0f - (Slot / 4) * 45.0f;
			Pin->SetWorldLocation(GetActorLocation() + GetActorRotation().RotateVector(FVector(6.0f, Y, Z)));
			Pin->SetWorldRotation(GetActorRotation() + FRotator(0, 0, (Slot % 3 - 1) * 4.0f));
			Pin->SetWorldScale3D(FVector(0.005f, 0.28f, 0.2f));
		}
		++Slot;
	}
}

FText AKamraEvidenceBoard::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return LOCTEXT("ReadBoard", "Read the board");
}

void AKamraEvidenceBoard::Interact_Implementation(AActor* Interactor)
{
	AKamraHUD* HUD = LocalHUD(this);
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	if (!HUD || !Profile)
	{
		return;
	}
	FKamraMenuPage Page;
	const UKamraRunSubsystem* Run = GetGameInstance()->GetSubsystem<UKamraRunSubsystem>();
	Page.Title = FText::Format(LOCTEXT("BoardTitle", "EVIDENCE  {0} / 7"), Run ? Run->SecuredStoryEvidence() : 0);
	for (const FGameplayTag& Tag : UKamraRunSubsystem::StoryEvidenceTags())
	{
		const FKamraInventoryItem* Item = Profile->GetProfile()->SecuredEvidence.FindByPredicate([&Tag](const FKamraInventoryItem& I) { return I.ItemTag == Tag; });
		FKamraMenuItem Line;
		Line.Label = Item ? Item->DisplayName : LOCTEXT("Missing", "( a pin with nothing on it )");
		FText Description = Item ? Item->Description : FText::GetEmpty();
		if (Item && FKamraStory::Stage(this) >= 3)
		{
			// Read it again. It does not say what it said.
			Description = FText::Format(LOCTEXT("SecondReading", "{0}\n\nYou read it again. {1}"), Description, FKamraStory::EvidenceSecondReading(Tag));
		}
		TWeakObjectPtr<AKamraEvidenceBoard> Weak(this);
		Line.OnConfirm = [Weak, Description]()
		{
			if (Weak.IsValid() && !Description.IsEmpty())
			{
				if (AKamraHUD* H = LocalHUD(Weak.Get()))
				{
					FKamraMenuPage Read;
					Read.Body = Description;
					FKamraMenuItem Back;
					Back.Label = LOCTEXT("BackToBoard", "Back to the board");
					Back.OnConfirm = [Weak]() { if (Weak.IsValid()) { if (AKamraHUD* H2 = LocalHUD(Weak.Get())) { H2->Menu.Pop(); } } };
					Read.Items.Add(Back);
					H->Menu.Push(Read);
				}
			}
		};
		Page.Items.Add(Line);
	}
	Page.Footer = LOCTEXT("BoardFooter", "Confirm to read a card. Back to step away.");
	HUD->OpenMenu(Page);
}

// ------------------------------------------------------------------ Register

AKamraRegister::AKamraRegister()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = MakeVolume(this, FVector(25.0f, 20.0f, 10.0f));
	SetRootComponent(Volume);
}

FText AKamraRegister::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return KamraAllEvidenceSecured(this) ? LOCTEXT("FindEntry", "Find your entry in the register") : LOCTEXT("ReadRegister", "Read the register");
}

void AKamraRegister::Interact_Implementation(AActor* Interactor)
{
	const int32 Stage = FKamraStory::Stage(this);
	if (!KamraAllEvidenceSecured(this))
	{
		// Names change every time you come back. Eventually, every entry is yours.
		static const TCHAR* Early[] = {
			TEXT("Winter season, 1955. Politicians, film people, a bishop. Every line has a departure date but nine."),
			TEXT("The last entry is yours, today's date: December 14, 1978. You don't remember signing it."),
			TEXT("A guest called Harrow, 1955. No departure date. Somebody has pencilled beside it: 'still waiting'."),
		};
		static const TCHAR* Late[] = {
			TEXT("Every entry on the page is in your handwriting now. Every one says DANIEL MERCER."),
			TEXT("The columns have changed. NAME. WARD. ROOM. RESTRAINTS (Y/N)."),
			TEXT("December 14, 1999, over and over, down the whole page, in the same blue ink."),
		};
		AKamraHUD::ShowMessageFor(Interactor, FText::FromString((Stage >= 2 ? Late : Early)[FMath::RandRange(0, 2)]), 6.0f);
		if (Stage >= 2) { FKamraFractureFX::Pulse(this, 0.5f); }
		return;
	}
	AKamraHUD* HUD = LocalHUD(this);
	if (!HUD)
	{
		return;
	}
	const bool bSecret = FKamraStory::AllDocumentsFound(this);
	FKamraMenuPage Page;
	Page.Title = LOCTEXT("RegisterTitle", "THE REGISTER");
	Page.Body = FKamraStory::RegisterLastPage(bSecret);
	TWeakObjectPtr<AKamraRegister> Weak(this);
	auto Ending = [Weak](FName Name)
	{
		return [Weak, Name]()
		{
			if (!Weak.IsValid()) { return; }
			if (AKamraHUD* H = LocalHUD(Weak.Get())) { H->Menu.Close(); }
			if (AKamraGameMode* GM = Cast<AKamraGameMode>(UGameplayStatics::GetGameMode(Weak.Get()))) { GM->HandleEnding(Name); }
		};
	};
	if (bSecret)
	{
		FKamraMenuItem Turn;
		Turn.Label = LOCTEXT("TurnAround", "Turn around");
		Turn.OnConfirm = Ending(TEXT("MissingPatient"));
		Page.Items.Add(Turn);
	}
	FKamraMenuItem Sign;
	Sign.Label = LOCTEXT("SignIt", "Refuse it. Sign in as a guest and go to your room.");
	Sign.OnConfirm = Ending(TEXT("Bellwether"));
	Page.Items.Add(Sign);
	FKamraMenuItem Close;
	Close.Label = LOCTEXT("CloseRegister", "Close the register");
	Close.OnConfirm = [Weak]() { if (Weak.IsValid()) { if (AKamraHUD* H = LocalHUD(Weak.Get())) { H->CloseMenu(); } } };
	Page.Items.Add(Close);
	HUD->OpenMenu(Page);
	FKamraFractureFX::Pulse(this, 1.0f);
}

#undef LOCTEXT_NAMESPACE
