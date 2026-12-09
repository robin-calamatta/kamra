// KAMRA — story actors: readable documents, the residents (who turn out to be the missing), and the hotel's voices.

#include "Gameplay/KamraStoryActors.h"
#include "Gameplay/KamraPuzzles.h"
#include "Gameplay/KamraFear.h"
#include "Kamra.h"
#include "Game/KamraAdventures.h"
#include "Components/LightComponent.h"
#include "Engine/PointLight.h"
#include "Gameplay/KamraNightmareFX.h"
#include "TimerManager.h"
#include "Engine/StaticMeshActor.h"

#include "AI/KamraCreatures2.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/KamraStory.h"
#include "Game/KamraRun.h"
#include "EngineUtils.h"
#include "Debug/KamraPhotoTour.h"
#include "Interaction/KamraDoor.h"
#include "GameFramework/PlayerController.h"
#include "KamraCameraManager.h"
#include "KamraGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Save/KamraProfile.h"
#include "Sound/SoundBase.h"
#include "UI/KamraHUD.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "KamraStory"

namespace KamraStoryLocal
{
	template <typename T>
	T* StoryLoad(const FString& Package)
	{
		if (!FPackageName::DoesPackageExist(Package))
		{
			return nullptr;
		}
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *FPackageName::GetShortName(Package)));
	}

	UStaticMesh* StoryMesh(const TCHAR* Name)
	{
		for (const TCHAR* Folder : { TEXT("Creatures3"), TEXT("Characters"), TEXT("Evidence"), TEXT("Hub"), TEXT("Props"), TEXT("Expedition"), TEXT("Creatures2") })
		{
			if (UStaticMesh* Mesh = StoryLoad<UStaticMesh>(FString::Printf(TEXT("/Game/Kamra/Meshes/%s/%s"), Folder, Name)))
			{
				return Mesh;
			}
		}
		return nullptr;
	}

	UMaterialInterface* StorySurface(const TCHAR* Name)
	{
		return StoryLoad<UMaterialInterface>(FString::Printf(TEXT("/Game/Kamra/Materials/Surfaces/%s"), Name));
	}

	AKamraHUD* StoryHUD(const UObject* Context)
	{
		const APlayerController* PC = UGameplayStatics::GetPlayerController(Context, 0);
		return PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr;
	}

	UBoxComponent* StoryVolume(AActor* Owner, const FVector& Extent)
	{
		UBoxComponent* Box = Owner->CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
		Box->SetBoxExtent(Extent);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		return Box;
	}

	void StoryPlayUI(const UObject* Context, const TCHAR* Name, float Volume = 0.8f)
	{
		if (USoundBase* Sound = FKamraSense::Sound(Name))
		{
			UGameplayStatics::PlaySound2D(Context, Sound, Volume);
		}
	}

	/** "Put it down" / "Leave": back to the page underneath, or close. */
	FKamraMenuItem StoryBackItem(const UObject* Context, const FText& Label)
	{
		FKamraMenuItem Item;
		Item.Label = Label;
		TWeakObjectPtr<const UObject> Weak(Context);
		Item.OnConfirm = [Weak]()
		{
			if (AKamraHUD* HUD = Weak.IsValid() ? StoryHUD(Weak.Get()) : nullptr)
			{
				if (HUD->Menu.Stack.Num() > 1) { HUD->Menu.Pop(); }
				else { HUD->CloseMenu(); }
			}
		};
		return Item;
	}

	void StoryShowPage(const UObject* Context, const FKamraMenuPage& Page)
	{
		if (AKamraHUD* HUD = StoryHUD(Context))
		{
			if (HUD->Menu.IsOpen()) { HUD->Menu.Push(Page); }
			else { HUD->OpenMenu(Page); }
		}
	}
}
using namespace KamraStoryLocal;

// ------------------------------------------------------------------ Documents and the notebook

void KamraReadDocument(const UObject* WorldContext, FName DocumentId)
{
	const FKamraDocument* Doc = FKamraStory::FindDocument(DocumentId);
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(WorldContext);
	if (!Doc || !Profile)
	{
		return;
	}
	const int32 Stage = FKamraStory::Stage(WorldContext);
	const FName Key = FKamraStory::DiscoveryName(DocumentId);
	const bool bNew = !Profile->HasDiscovery(FKamraStory::ReadName(DocumentId));
	Profile->RecordDiscovery(Key);
	Profile->RecordDiscovery(FKamraStory::ReadName(DocumentId)); // you have read it: now it is in the notebook

	FKamraMenuPage Page;
	Page.Title = Doc->Title;
	Page.Body = FKamraStory::DocumentText(*Doc, Stage);
	Page.Footer = bNew ? LOCTEXT("AddedToNotebook", "You copy it into your notebook.") : FText::GetEmpty();
	Page.Items.Add(StoryBackItem(WorldContext, LOCTEXT("PutDown", "Put it down")));
	StoryShowPage(WorldContext, Page);
	StoryPlayUI(WorldContext, TEXT("SFX_Pickup"), 0.5f);
	if (Stage >= 3 && !Doc->Late.IsEmpty())
	{
		FKamraFractureFX::Pulse(WorldContext, 0.8f); // it did not say this before
	}
}

void KamraOpenNotebook(const UObject* WorldContext)
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(WorldContext);
	if (!Profile)
	{
		return;
	}
	const int32 Stage = FKamraStory::Stage(WorldContext);
	FKamraMenuPage Page;
	Page.Title = LOCTEXT("NotebookTitle", "YOUR NOTEBOOK");
	Page.Body = FText::Format(LOCTEXT("NotebookHead", "Objective: {0}"), FKamraStory::Objective(Stage));

	FKamraMenuItem Card;
	Card.Label = FKamraStory::PostcardTitle();
	TWeakObjectPtr<const UObject> Weak(WorldContext);
	Card.OnConfirm = [Weak]()
	{
		if (!Weak.IsValid()) { return; }
		FKamraMenuPage Read;
		Read.Title = FKamraStory::PostcardTitle();
		Read.Body = FKamraStory::Postcard();
		Read.Items.Add(StoryBackItem(Weak.Get(), LOCTEXT("PutDown", "Put it down")));
		StoryShowPage(Weak.Get(), Read);
	};
	Page.Items.Add(Card);

	int32 Found = 0;
	for (const FKamraDocument& Doc : FKamraStory::Documents())
	{
		// Only what you have opened and read yourself (not what a QA shortcut or an earlier stay marked as found).
		if (!Profile->HasDiscovery(FKamraStory::ReadName(Doc.Id)))
		{
			continue;
		}
		++Found;
		FKamraMenuItem Line;
		Line.Label = Doc.Title;
		const FName Id = Doc.Id;
		Line.OnConfirm = [Weak, Id]() { if (Weak.IsValid()) { KamraReadDocument(Weak.Get(), Id); } };
		Page.Items.Add(Line);
	}
	Page.Footer = FText::Format(LOCTEXT("NotebookFoot", "{0} of {1} pages read. Some of them read differently, later."), Found, FKamraStory::Documents().Num());
	Page.Items.Add(StoryBackItem(WorldContext, LOCTEXT("Close", "Close the notebook")));
	StoryShowPage(WorldContext, Page);
}

AKamraDocumentPickup::AKamraDocumentPickup()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = StoryVolume(this, FVector(22.0f, 22.0f, 12.0f));
	SetRootComponent(Volume);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Paper = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Paper"));
	Paper->SetupAttachment(Volume);
	Paper->SetStaticMesh(Plane.Get());
	Paper->SetRelativeScale3D(FVector(0.21f, 0.28f, 0.004f));
	Paper->SetRelativeLocation(FVector(0, 0, -10.0f));
	Paper->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKamraDocumentPickup::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Page = StoryMesh(TEXT("SM_Evidence_LedgerPage")))
	{
		Paper->SetStaticMesh(Page);
		Paper->SetRelativeScale3D(FVector::OneVector);
		Paper->SetRelativeRotation(FRotator(0, FMath::FRandRange(-25.0f, 25.0f), 0));
	}
	else if (UMaterialInterface* Cream = StorySurface(TEXT("MI_Paper_Cream")))
	{
		Paper->SetMaterial(0, Cream);
	}
	// Pages that are written on things (glass, doors, a board, a card by the boiler) stay where they are.
	static const TCHAR* InPlace[] = { TEXT("Frost"), TEXT("EastWingNames"), TEXT("Directory"), TEXT("RoofChair"), TEXT("BoilerChart"), TEXT("SheetMusic"), TEXT("LabyrinthPlan") };
	for (const TCHAR* Id : InPlace)
	{
		bStoreInFurniture &= DocumentId != FName(Id);
	}
	if (bStoreInFurniture)
	{
		// Wait a moment: a generated room builds its furniture in the same frame.
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, this, &AKamraDocumentPickup::HideInFurniture, 0.2f, false);
	}
}

void AKamraDocumentPickup::HideInFurniture()
{
	struct FPlace { const TCHAR* Word; FText Where; const TCHAR* Sound; };
	static const FPlace Places[] = {
		{ TEXT("Nightstand"), LOCTEXT("InNightstand", "the nightstand drawer"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("ManagerDesk"), LOCTEXT("InManagerDesk", "the desk drawers"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("ReceptionDesk"), LOCTEXT("InReception", "the pigeonholes behind the desk"), TEXT("SFX_Pickup") },
		{ TEXT("Desk"), LOCTEXT("InDesk", "the desk drawers"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("FilingCabinet"), LOCTEXT("InFiling", "the filing cabinet"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("Locker"), LOCTEXT("InLocker", "the staff locker"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("Bookshelf"), LOCTEXT("InBooks", "the bookshelf"), TEXT("SFX_Pickup") },
		{ TEXT("LinenShelf"), LOCTEXT("InLinen", "the folded linen"), TEXT("SFX_Pickup") },
		{ TEXT("LinenCart"), LOCTEXT("InLinenCart", "the laundry cart"), TEXT("SFX_Pickup") },
		{ TEXT("Suitcase"), LOCTEXT("InSuitcase", "the old suitcase"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("SideTable"), LOCTEXT("InSideTable", "under the side table's cloth"), TEXT("SFX_Pickup") },
		{ TEXT("ToyShelf"), LOCTEXT("InToys", "the toy shelf"), TEXT("SFX_Pickup") },
		{ TEXT("Crib"), LOCTEXT("InCrib", "the cot's blanket"), TEXT("SFX_Pickup") },
		{ TEXT("ServiceCart"), LOCTEXT("InCart", "under the room-service cloche"), TEXT("SFX_Pickup") },
		{ TEXT("PianoUpright"), LOCTEXT("InPiano", "the piano stool"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("KitchenCounter"), LOCTEXT("InKitchen", "the kitchen drawers"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("BarCounter"), LOCTEXT("InBar", "behind the bar"), TEXT("SFX_Pickup") },
		{ TEXT("BarBackShelf"), LOCTEXT("InBarShelf", "the bottles on the back bar"), TEXT("SFX_Pickup") },
		{ TEXT("CardTable"), LOCTEXT("InCards", "the card table drawer"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("Fireplace"), LOCTEXT("InFire", "the cold grate"), TEXT("SFX_Pickup") },
		{ TEXT("Typewriter"), LOCTEXT("InTypewriter", "the typewriter"), TEXT("SFX_Typewriter_Key") },
		{ TEXT("WashingMachine"), LOCTEXT("InWasher", "the washing machine drum"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("GuestRegister"), LOCTEXT("InRegister", "the guest register"), TEXT("SFX_Pickup") },
		{ TEXT("Boiler"), LOCTEXT("InBoiler", "the gap behind the boiler"), TEXT("SFX_Pickup") },
		{ TEXT("Bathtub"), LOCTEXT("InBath", "the bath"), TEXT("SFX_Water_Wade_01") },
		{ TEXT("Sink"), LOCTEXT("InSink", "the cabinet under the basin"), TEXT("SFX_Hide_Wardrobe") },
		{ TEXT("ReadingChair"), LOCTEXT("InChair", "down the side of the armchair"), TEXT("SFX_Pickup") },
		{ TEXT("Armchair"), LOCTEXT("InArmchair", "down the side of the armchair"), TEXT("SFX_Pickup") },
	};
	const FVector Here = GetActorLocation();
	// Never take over furniture something else already uses (a safe, an altar, a hiding place, a person).
	TArray<FBox> Taken;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->GetClass()->ImplementsInterface(UInteractable::StaticClass()) && !It->IsA<AKamraDoor>())
		{
			const FBox Box = It->GetComponentsBoundingBox(true);
			if (Box.IsValid && FVector::Dist(Box.GetCenter(), Here) < 800.0f) { Taken.Add(Box); }
		}
	}
	AStaticMeshActor* Best = nullptr;
	const FPlace* BestPlace = nullptr;
	float BestDistance = 280.0f;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
		if (!Mesh || !Mesh->GetStaticMesh() || It->Tags.Contains(TEXT("KamraHoldsPage")))
		{
			continue;
		}
		const FString Name = Mesh->GetStaticMesh()->GetName();
		const FPlace* Match = nullptr;
		for (const FPlace& Place : Places)
		{
			if (Name.Contains(Place.Word)) { Match = &Place; break; }
		}
		if (!Match)
		{
			continue;
		}
		const FBox Box = It->GetComponentsBoundingBox();
		const float Distance = FVector::Dist(Box.GetClosestPointTo(Here), Here);
		bool bInUse = false;
		for (const FBox& Other : Taken) { bInUse |= Other.Intersect(Box.ExpandBy(-2.0f)); }
		if (!bInUse && Distance < BestDistance && FMath::Abs(Box.GetCenter().Z - Here.Z) < 260.0f)
		{
			// Only furniture in the same room: nothing (a wall) may stand between the page and it.
			const FVector Eye = Here + FVector(0, 0, 60.0f);
			const FVector Target = Box.GetClosestPointTo(Eye);
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(KamraPageRoom), false, this);
			if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target + (Target - Eye).GetSafeNormal() * 5.0f, ECC_Visibility, Q) && Hit.GetActor() != *It)
			{
				continue;
			}
			BestDistance = Distance;
			Best = *It;
			BestPlace = Match;
		}
	}
	if (Best)
	{
		Best->Tags.Add(TEXT("KamraHoldsPage"));
		const FBox Box = Best->GetComponentsBoundingBox();
		SetActorLocation(Box.GetCenter());
		Volume->SetBoxExtent(Box.GetExtent() + FVector(4.0f));
		HidingPlace = BestPlace->Where;
		SearchSound = BestPlace->Sound;
	}
	else
	{
		// Nothing to hide it in: it is in a little wooden writing box, left where the page was.
		HidingPlace = LOCTEXT("InBox", "the little wooden writing box");
		SearchSound = TEXT("SFX_Hide_Wardrobe");
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMeshComponent* BoxMesh = NewObject<UStaticMeshComponent>(this);
		BoxMesh->SetupAttachment(Volume);
		BoxMesh->SetStaticMesh(Cube);
		BoxMesh->SetRelativeLocation(FVector(0, 0, -6.0f));
		BoxMesh->SetRelativeScale3D(FVector(0.34f, 0.24f, 0.12f));
		BoxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (UMaterialInterface* Wood = StorySurface(TEXT("MI_Wood_Walnut"))) { BoxMesh->SetMaterial(0, Wood); }
		BoxMesh->RegisterComponent();
		AddInstanceComponent(BoxMesh);
		Lid = NewObject<UStaticMeshComponent>(this);
		Lid->SetupAttachment(Volume);
		Lid->SetStaticMesh(Cube);
		Lid->SetRelativeLocation(FVector(0, 0, 0.8f));
		Lid->SetRelativeScale3D(FVector(0.35f, 0.25f, 0.015f));
		Lid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (UMaterialInterface* Brass = StorySurface(TEXT("MI_Brass"))) { Lid->SetMaterial(0, Brass); }
		Lid->RegisterComponent();
		AddInstanceComponent(Lid);
	}
	Paper->SetVisibility(false);
}

FText AKamraDocumentPickup::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	const FKamraDocument* Doc = FKamraStory::FindDocument(DocumentId);
	if (!HidingPlace.IsEmpty())
	{
		return bSearched && Doc ? FText::Format(LOCTEXT("ReadAgain", "Read again: {0}"), Doc->Title) : FText::Format(LOCTEXT("SearchIn", "Search {0}"), HidingPlace);
	}
	return Doc ? FText::Format(LOCTEXT("ReadDoc", "Read: {0}"), Doc->Title) : LOCTEXT("ReadPaper", "Read");
}

void AKamraDocumentPickup::Interact_Implementation(AActor* Interactor)
{
	if (!HidingPlace.IsEmpty() && !bSearched)
	{
		bSearched = true;
		StoryPlayUI(this, *SearchSound.ToString(), 0.6f);
		if (Lid)
		{
			Lid->SetRelativeLocationAndRotation(FVector(-14.0f, 0, 8.0f), FRotator(70.0f, 0, 0)); // the lid stays open
		}
	}
	KamraReadDocument(this, DocumentId);
}

// ------------------------------------------------------------------ Residents

AKamraResident::AKamraResident()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	Volume = StoryVolume(this, FVector(40.0f, 40.0f, 95.0f));
	SetRootComponent(Volume);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Figure = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Figure"));
	Figure->SetupAttachment(Volume);
	Figure->SetStaticMesh(Cylinder.Get());
	Figure->SetRelativeScale3D(FVector(0.4f, 0.3f, 1.8f));
	Figure->SetRelativeLocation(FVector(0, 0, -5.0f));
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Rim = CreateDefaultSubobject<UPointLightComponent>(TEXT("Rim"));
	Rim->SetupAttachment(Volume);
	Rim->SetRelativeLocation(FVector(-60.0f, 30.0f, 60.0f)); // behind and above the shoulder
	Rim->SetIntensityUnits(ELightUnits::Candelas);
	Rim->SetIntensity(2.0f);
	Rim->SetLightColor(FLinearColor(1.0f, 0.62f, 0.38f));
	Rim->SetAttenuationRadius(170.0f);
	Rim->SetCastShadows(false);
}

void AKamraResident::BeginPlay()
{
	Super::BeginPlay();
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	// They are only here once the first night (Room 312) is over and the hotel opens up.
	bPresent = StageOverride >= 0 || (Profile && Profile->GetProfile()->bCompletedSlice);
	Stage = StageOverride >= 0 ? StageOverride : FKamraStory::Stage(this);
	bGhost = Stage >= FKamraStory::MaxStage;
	if (bGhost && !GhostLocation.IsZero())
	{
		SetActorLocationAndRotation(GhostLocation, FRotator(0, GhostYaw, 0));
	}
	SetActorHiddenInGame(!bPresent);
	SetActorEnableCollision(bPresent);
	Rim->SetVisibility(bPresent && !bGhost);
	ApplyLook();
}

void AKamraResident::ApplyLook()
{
	const EKamraResident Who = static_cast<EKamraResident>(FMath::Clamp(Resident, 0, 2));
	// Each of them has their own body now; the hollow guests are only the fallback.
	const TCHAR* OwnName = Who == EKamraResident::Evelyn ? TEXT("SM_Res_Evelyn") : Who == EKamraResident::Harrow ? TEXT("SM_Res_Harrow") : TEXT("SM_Res_Arthur");
	const TCHAR* MeshName = StoryMesh(OwnName) ? OwnName : (Who == EKamraResident::Evelyn ? TEXT("SM_HollowGuest_B") : TEXT("SM_HollowGuest_A"));
	if (UStaticMesh* Model = StoryMesh(MeshName))
	{
		Figure->SetStaticMesh(Model);
		Figure->SetRelativeScale3D(FVector::OneVector * (Who == EKamraResident::Evelyn ? 0.92f : (Who == EKamraResident::Harrow ? 0.96f : 1.0f)));
		Figure->SetRelativeRotation(FRotator(0, -90, 0)); // the kit faces -Y; the actor faces +X
		Figure->SetRelativeLocation(FVector(0, 0, -95.0f));
	}
	// Alive, the faces and hands are in shadow. At the end, the porcelain shows.
	if (UMaterialInterface* Skin = StorySurface(bGhost ? TEXT("MI_Porcelain") : TEXT("MI_Skin_Human")))
	{
		Figure->SetMaterialByName(TEXT("M_Porcelain"), Skin);
	}
	// Evelyn wears white (a nurse's dress, though you see a summer dress); Arthur a work coat.
	if (Who == EKamraResident::Evelyn)
	{
		if (UMaterialInterface* White = StorySurface(bGhost ? TEXT("MI_Porcelain") : TEXT("MI_Linen_Ivory")))
		{
			Figure->SetMaterialByName(TEXT("M_Fabric_ForestGreen"), White);
		}
	}
	else if (Who == EKamraResident::Arthur)
	{
		if (UMaterialInterface* Work = StorySurface(bGhost ? TEXT("MI_Linen_Ivory") : TEXT("MI_Paint_Olive")))
		{
			Figure->SetMaterialByName(TEXT("M_Fabric_Black"), Work); // at the end: an orderly's white jacket
		}
	}
	if (bGhost && Who == EKamraResident::Harrow)
	{
		if (UMaterialInterface* Dust = StorySurface(TEXT("MI_Stone_Grey")))
		{
			Figure->SetMaterialByName(TEXT("M_Fabric_Black"), Dust);
		}
	}
}

void AKamraResident::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bPresent || bGhost || Stage < 3)
	{
		return;
	}
	// Stage 3: when you look away, they turn to watch you.
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return;
	}
	const FVector Head = GetActorLocation() + FVector(0, 0, 70.0f);
	if (FKamraSense::PlayerSees(this, Head, 50.0f, this))
	{
		Unseen = 0.0f;
		return;
	}
	Unseen += DeltaSeconds;
	if (Unseen > 2.5f)
	{
		const FVector To = Pawn->GetActorLocation() - GetActorLocation();
		SetActorRotation(FRotator(0, To.Rotation().Yaw, 0));
	}
}

FText AKamraResident::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	if (bGhost)
	{
		return LOCTEXT("TouchFigure", "Look closer");
	}
	switch (static_cast<EKamraResident>(FMath::Clamp(Resident, 0, 2)))
	{
	case EKamraResident::Harrow: return LOCTEXT("TalkHarrow", "Talk to the man at the piano");
	case EKamraResident::Arthur: return LOCTEXT("TalkArthur", "Talk to the caretaker");
	default: return Stage >= 1 ? LOCTEXT("TalkEvelyn2", "Talk to the woman by the fire") : LOCTEXT("TalkEvelyn", "Talk to Evelyn");
	}
}

void AKamraResident::Interact_Implementation(AActor* Interactor)
{
	const EKamraResident Who = static_cast<EKamraResident>(FMath::Clamp(Resident, 0, 2));
	FKamraMenuPage Page;
	Page.Title = FKamraStory::ResidentName(Who, Stage);
	if (bGhost)
	{
		Page.Body = FKamraStory::ResidentGhostText(Who);
		Page.Items.Add(StoryBackItem(this, LOCTEXT("StepBack", "Step back")));
		StoryShowPage(this, Page);
		FKamraFractureFX::Pulse(this, 0.6f);
		return;
	}
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->RecordDiscovery(FName(*FString::Printf(TEXT("Talked_%d_%d"), Resident, Stage)));
	}
	Page.Body = FKamraStory::ResidentLine(Who, Stage, 1);
	TWeakObjectPtr<AKamraResident> Weak(this);
	FKamraMenuItem AskMara;
	AskMara.Label = Who == EKamraResident::Evelyn ? LOCTEXT("AskEvelyn", "\"Evelyn, it's me.\"") : LOCTEXT("AskThem", "Ask who they are");
	AskMara.OnConfirm = [Weak, Who]()
	{
		if (!Weak.IsValid()) { return; }
		if (AKamraHUD* HUD = StoryHUD(Weak.Get()))
		{
			if (FKamraMenuPage* Top = HUD->Menu.Top()) { Top->Body = FKamraStory::ResidentLine(Who, Weak->Stage, 0); }
		}
		if (Weak->Stage >= 2) { FKamraFractureFX::Pulse(Weak.Get(), 0.4f); }
	};
	Page.Items.Add(AskMara);
	FKamraMenuItem AskHotel;
	AskHotel.Label = LOCTEXT("AskHotel", "Ask about the hotel");
	AskHotel.OnConfirm = [Weak, Who]()
	{
		if (!Weak.IsValid()) { return; }
		if (AKamraHUD* HUD = StoryHUD(Weak.Get()))
		{
			if (FKamraMenuPage* Top = HUD->Menu.Top()) { Top->Body = FKamraStory::ResidentLine(Who, Weak->Stage, 1); }
		}
	};
	Page.Items.Add(AskHotel);
	Page.Items.Add(StoryBackItem(this, LOCTEXT("LeaveThem", "Leave them be")));
	StoryShowPage(this, Page);
}

// ------------------------------------------------------------------ The hotel's voices

AKamraHubVoices::AKamraHubVoices()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
}

void AKamraHubVoices::BeginPlay()
{
	Super::BeginPlay();
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	Stage = FKamraStory::Stage(this);
	bActive = Profile && Profile->GetProfile()->bCompletedSlice && Stage >= 1;
	Next = FMath::FRandRange(35.0f, 70.0f);
}

void AKamraHubVoices::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive)
	{
		return;
	}
	Next -= DeltaSeconds;
	if (Next > 0.0f)
	{
		return;
	}
	const bool bPhone = Count % 3 == 0;
	StoryPlayUI(this, bPhone ? TEXT("SFX_Desk_Bell") : TEXT("SFX_Knock_Distant_02"), 0.45f);
	AKamraHUD::ShowCaptionFor(this, FKamraStory::HubWhisper(Stage, Count + FMath::RandRange(0, 3)));
	FKamraFractureFX::Pulse(this, Stage >= 2 ? 0.7f : 0.35f);
	++Count;
	Next = Stage >= 2 ? FMath::FRandRange(40.0f, 80.0f) : FMath::FRandRange(70.0f, 130.0f);
}

void FKamraFractureFX::Pulse(const UObject* WorldContext, float Strength)
{
	AKamraFearDirector::Startle(WorldContext, Strength * 0.3f);
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0))
	{
		if (AKamraCameraManager* Camera = Cast<AKamraCameraManager>(PC->PlayerCameraManager))
		{
			Camera->FracturePulse = FMath::Max(Camera->FracturePulse, Strength);
		}
	}
}

// ------------------------------------------------------------------ Night 5: endings and Charlotte

AKamraEndingSpot::AKamraEndingSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = StoryVolume(this, FVector(80.0f, 80.0f, 100.0f));
	SetRootComponent(Volume);
}

bool AKamraEndingSpot::CanInteract_Implementation(AActor* Interactor) const
{
	return FKamraStory::Stage(this) >= FKamraStory::MaxStage;
}

FText AKamraEndingSpot::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return Ending == TEXT("Fire") ? LOCTEXT("PromptFire", "Open every valve. Burn it down.") : LOCTEXT("PromptAccept", "Go out to her");
}

void AKamraEndingSpot::Interact_Implementation(AActor* Interactor)
{
	if (AKamraGameMode* GM = Cast<AKamraGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GM->HandleEnding(Ending);
	}
}

AKamraCharlotte::AKamraCharlotte()
{
	PrimaryActorTick.bCanEverTick = false;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Figure = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Figure"));
	SetRootComponent(Figure);
	Figure->SetStaticMesh(Cylinder.Get());
	Figure->SetRelativeScale3D(FVector(0.25f, 0.2f, 1.1f));
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKamraCharlotte::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Own = StoryMesh(TEXT("SM_Charlotte")))
	{
		Figure->SetStaticMesh(Own); // the red hooded coat; the face is never seen
		Figure->SetRelativeScale3D(FVector::OneVector);
	}
	else if (UStaticMesh* Model = StoryMesh(TEXT("SM_HollowGuest_B")))
	{
		Figure->SetStaticMesh(Model);
		Figure->SetRelativeScale3D(FVector(0.56f)); // a child of six
		if (UMaterialInterface* Shadow = StorySurface(TEXT("MI_Skin_Human"))) { Figure->SetMaterialByName(TEXT("M_Porcelain"), Shadow); }
		if (UMaterialInterface* Red = StorySurface(TEXT("MI_Velvet_Burgundy"))) { Figure->SetMaterialByName(TEXT("M_Fabric_ForestGreen"), Red); }
	}
	SetActorHiddenInGame(FKamraStory::Stage(this) < FKamraStory::MaxStage);
}

// ------------------------------------------------------------------ The dinner

AKamraDinnerScene::AKamraDinnerScene()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKamraDinnerScene::BeginPlay()
{
	Super::BeginPlay();
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	const bool bSeen = Profile && Profile->HasDiscovery(TEXT("DinnerSeen"));
	if (!bForce && (FKamraStory::Stage(this) < 3 || bSeen || !(Profile && Profile->GetProfile()->bCompletedSlice)))
	{
		return;
	}
	UStaticMesh* Suit = StoryMesh(TEXT("SM_HollowGuest_A"));
	UStaticMesh* Gown = StoryMesh(TEXT("SM_HollowGuest_B"));
	UMaterialInterface* Shadow = StorySurface(TEXT("MI_Skin_Human"));
	if (!Suit || !Gown)
	{
		return;
	}
	// Behind the chairs of the two long tables (Docs/STORY.md: fourteen people, nobody speaks).
	int32 Count = 0;
	for (const float TableX : { 1900.0f, 2500.0f })
	{
		for (int32 Seat = 0; Seat < 4; ++Seat)
		{
			for (const bool bSouth : { true, false })
			{
				if (Count >= 14 || (TableX == 2500.0f && Seat == 3 && !bSouth))
				{
					continue;
				}
				UStaticMeshComponent* Guest = NewObject<UStaticMeshComponent>(this);
				Guest->SetupAttachment(GetRootComponent());
				Guest->RegisterComponent();
				Guest->SetStaticMesh(Count % 2 == 0 ? Suit : Gown);
				if (Shadow) { Guest->SetMaterialByName(TEXT("M_Porcelain"), Shadow); }
				Guest->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				const float X = TableX - 150.0f + Seat * 100.0f;
				const float Y = bSouth ? -1565.0f : -1235.0f;
				Guest->SetWorldLocation(FVector(X, Y, 0.0f));
				// Facing the table (the kit faces -Y): south row looks north, north row looks south.
				Guest->SetWorldRotation(FRotator(0, bSouth ? 180.0f : 0.0f, 0));
				Guests.Add(Guest);
				++Count;
			}
		}
	}
	State = EState::Waiting;
}

void AKamraDinnerScene::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == EState::Off || State == EState::Done)
	{
		return;
	}
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return;
	}
	Timer += DeltaSeconds;
	const bool bInside = Room.IsInsideOrOn(Pawn->GetActorLocation());
	switch (State)
	{
	case EState::Waiting:
	{
		if (!bInside)
		{
			Timer = 0.0f;
			AwayTimer = 0.0f;
			return;
		}
		// Let them be seen first; then wait for the player to look away from the tables.
		const bool bLooking = FKamraSense::PlayerSees(this, FVector(2200, -1400, 120), 40.0f, this);
		AwayTimer = bLooking ? 0.0f : AwayTimer + DeltaSeconds;
		if (Timer > 4.0f && AwayTimer > 1.2f)
		{
			for (UStaticMeshComponent* Guest : Guests)
			{
				const FVector To = Pawn->GetActorLocation() - Guest->GetComponentLocation();
				Guest->SetWorldRotation(FRotator(0, To.Rotation().Yaw + 90.0f, 0)); // the kit faces -Y
			}
			State = EState::Watching;
			Timer = 0.0f;
		}
		break;
	}
	case EState::Watching:
		// Every one of them is staring at you. Nobody moves. Then, together:
		if (Timer > 2.2f)
		{
			StoryPlayUI(this, TEXT("SFX_Scare_Sting_01"), 0.9f);
			AKamraHUD::ShowCaptionFor(this, LOCTEXT("Dinner", "(fourteen voices, all at once) \"You left her outside.\""));
			FKamraFractureFX::Pulse(this, 1.0f);
			if (AKamraHUD* HUD = StoryHUD(this)) { HUD->FadeTo(1.0f, 0.15f); }
			State = EState::Dark;
			Timer = 0.0f;
		}
		break;
	case EState::Dark:
		if (Timer > 1.6f)
		{
			for (UStaticMeshComponent* Guest : Guests)
			{
				Guest->SetVisibility(false);
			}
			if (AKamraHUD* HUD = StoryHUD(this)) { HUD->FadeTo(0.0f, 0.8f); }
			if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this)) { Profile->RecordDiscovery(TEXT("DinnerSeen")); }
			State = EState::Done;
		}
		break;
	default:
		break;
	}
}

// ------------------------------------------------------------------ The Bellman

AKamraBellman::AKamraBellman()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Figure = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Figure"));
	SetRootComponent(Figure);
	Figure->SetStaticMesh(Cylinder.Get());
	Figure->SetRelativeScale3D(FVector(0.4f, 0.3f, 2.6f));
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKamraBellman::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Own = StoryMesh(TEXT("SM_Bellman")))
	{
		Figure->SetStaticMesh(Own); // 2.5 m, arms too long, neck bent wrong, a bell in his hand
		Figure->SetRelativeScale3D(FVector::OneVector);
	}
	else if (UStaticMesh* Model = StoryMesh(TEXT("SM_Attendant")))
	{
		Figure->SetStaticMesh(Model);
		Figure->SetRelativeScale3D(FVector(0.82f, 0.82f, 1.32f)); // too tall, too narrow: proportions that are wrong
	}
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	Stage = FKamraStory::Stage(this);
	bActive = bForce || (Profile && Profile->GetProfile()->bCompletedSlice && Stage >= 1 && Stage < FKamraStory::MaxStage);
	if (const UKamraRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UKamraRunSubsystem>() : nullptr)
	{
		bActive = bActive && !Run->bQAStoryAutoplay; // QA autoplay walks a fixed route; he would only send it back to the desk
	}
	Timer = bForce ? 3.0f : FMath::FRandRange(Interval.X * 0.5f, Interval.Y * 0.6f);
	SetActorHiddenInGame(true);
}

void AKamraBellman::Place(const FVector& Floor, const APawn* Pawn)
{
	const FVector To = Pawn->GetActorLocation() - Floor;
	SetActorLocationAndRotation(Floor, FRotator(0, To.Rotation().Yaw + 90.0f, 0)); // the kit faces -Y
	SetActorHiddenInGame(false);
	bPresent = true;
	Unseen = 0.0f;
}

void AKamraBellman::Vanish()
{
	SetActorHiddenInGame(true);
	bPresent = false;
	const float Scale = Stage >= 3 ? 0.6f : 1.0f;
	Timer = FMath::FRandRange(Interval.X, Interval.Y) * Scale;
}

bool AKamraBellman::TryAppear(APawn* Pawn)
{
	for (TActorIterator<AKamraPhotoTour> It(GetWorld()); It; ++It)
	{
		return false; // not while the QA camera is touring the building
	}
	// At the far end of where you are looking: a corridor end, the other side of a hall.
	const FVector Eye = Pawn->GetActorLocation() + FVector(0, 0, 60.0f);
	const float BaseYaw = Pawn->GetControlRotation().Yaw;
	FCollisionQueryParams Query(TEXT("Bellman"), false, Pawn);
	Query.AddIgnoredActor(this);
	for (int32 Attempt = 0; Attempt < 8; ++Attempt)
	{
		const FVector Dir = FRotator(0, BaseYaw + FMath::FRandRange(-35.0f, 35.0f), 0).Vector();
		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 1800.0f, ECC_Visibility, Query);
		const float Distance = bHit ? Hit.Distance : 1800.0f;
		if (Distance < 750.0f)
		{
			continue;
		}
		const FVector Spot = Eye + Dir * (Distance - 90.0f);
		FHitResult Down;
		if (GetWorld()->LineTraceSingleByChannel(Down, Spot, Spot - FVector(0, 0, 400.0f), ECC_Visibility, Query))
		{
			Place(Down.ImpactPoint, Pawn);
			StoryPlayUI(this, TEXT("SFX_Desk_Bell"), 0.35f); // one small ring, far away
			AKamraHUD::ShowCaptionFor(this, LOCTEXT("BellmanBell", "(a small service bell, at the far end of the room)"));
			return true;
		}
	}
	return false;
}

void AKamraBellman::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!bActive || !Pawn)
	{
		return;
	}
	if (!bPresent)
	{
		Timer -= DeltaSeconds;
		if (Timer <= 0.0f && !TryAppear(Pawn))
		{
			Timer = 5.0f; // nowhere to stand yet; try again soon
		}
		return;
	}
	const FVector Head = GetActorLocation() + FVector(0, 0, 210.0f);
	const float Distance = FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation());
	if (Distance > 2600.0f)
	{
		Vanish();
		return;
	}
	if (FKamraSense::PlayerSees(this, Head, 50.0f, this))
	{
		Unseen = 0.0f; // he does not move while you watch
		return;
	}
	Unseen += DeltaSeconds;
	if (Unseen < 1.4f)
	{
		return;
	}
	FHitResult Wall;
	FCollisionQueryParams Sight(TEXT("BellmanSight"), false, this);
	Sight.AddIgnoredActor(Pawn);
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Wall, Head, Pawn->GetActorLocation() + FVector(0, 0, 50.0f), ECC_Visibility, Sight);
	if (Distance < 260.0f && !bBlocked)
	{
		// He has you. Back to the desk, like a guest out after quiet hours.
		StoryPlayUI(this, TEXT("SFX_Desk_Bell"), 1.0f);
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("BellmanTook", "(the bell, right at your ear) - and then you are standing at the front desk, and you do not remember the walk"));
		FKamraFractureFX::Pulse(this, 1.0f);
		if (AKamraHUD* HUD = StoryHUD(this)) { HUD->FadeTo(1.0f, 0.05f); HUD->FadeTo(0.0f, 2.5f); }
		Pawn->SetActorLocation(ReturnTo, false, nullptr, ETeleportType::TeleportPhysics);
		Vanish();
		return;
	}
	if (FMath::FRand() < 0.25f)
	{
		Vanish(); // sometimes he is simply gone
		return;
	}
	// Closer: halfway (or most of the way), along the line between you, if nothing is in the way.
	const FVector From = GetActorLocation() + FVector(0, 0, 60.0f);
	const FVector Target = FMath::Lerp(GetActorLocation(), Pawn->GetActorLocation(), Distance < 700.0f ? 0.75f : 0.5f);
	FCollisionQueryParams Query(TEXT("BellmanStep"), false, Pawn);
	Query.AddIgnoredActor(this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, FVector(Target.X, Target.Y, From.Z), ECC_Visibility, Query))
	{
		Vanish();
		return;
	}
	FHitResult Down;
	if (GetWorld()->LineTraceSingleByChannel(Down, FVector(Target.X, Target.Y, From.Z + 100.0f), FVector(Target.X, Target.Y, From.Z - 400.0f), ECC_Visibility, Query))
	{
		Place(Down.ImpactPoint, Pawn);
		StoryPlayUI(this, TEXT("SFX_Hollow_Move_02"), 0.5f);
	}
	else
	{
		Vanish();
	}
}

// ------------------------------------------------------------------ The lift

AKamraLift::AKamraLift()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = StoryVolume(this, FVector(15.0f, 70.0f, 110.0f));
	SetRootComponent(Volume);
}

FText AKamraLift::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return bGoingDown ? LOCTEXT("LiftDown", "Call the lift (ground floor)") : LOCTEXT("LiftUp", "Call the lift (third floor)");
}

void AKamraLift::Interact_Implementation(AActor* Interactor)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return;
	}
	// A real lift: doors, the ride, the other floor. From Night 3 it stops somewhere first.
	bRiding = true;
	StoryPlayUI(this, TEXT("SFX_Elevator_Ding"), 0.7f);
	StoryPlayUI(this, TEXT("SFX_Elevator_Doors"), 0.8f);
	if (AKamraHUD* HUD = StoryHUD(this)) { HUD->FadeTo(1.0f, 0.6f); }
	const bool bWard = FKamraStory::Stage(this) >= 2;
	TWeakObjectPtr<AKamraLift> Weak(this);
	auto Arrive = [Weak]()
	{
		AKamraLift* Me = Weak.Get();
		APawn* P = Me ? UGameplayStatics::GetPlayerPawn(Me, 0) : nullptr;
		if (!P) { return; }
		P->SetActorLocation(Me->ReturnSpot, false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* C = P->GetController()) { C->SetControlRotation(FRotator(0, Me->ReturnYaw, 0)); }
		StoryPlayUI(Me, TEXT("SFX_Elevator_Ding"), 0.8f);
		if (AKamraHUD* HUD = StoryHUD(Me)) { HUD->FadeTo(0.0f, 1.0f); }
		Me->bRiding = false;
	};
	if (!bWard)
	{
		StoryPlayUI(this, TEXT("SFX_Elevator_Travel_Loop"), 0.5f);
		AKamraHUD::ShowCaptionFor(this, bGoingDown ? LOCTEXT("RideDown", "The lift sinks, slowly. The needle passes 2, then 1, then G.")
		                                            : LOCTEXT("RideUp", "The lift climbs. The needle passes 1, then 2, then 3, and wavers a moment past it."));
		FTimerHandle Ride;
		GetWorldTimerManager().SetTimer(Ride, FTimerDelegate::CreateWeakLambda(this, Arrive), 2.6f, false);
		return;
	}
	// The doors open onto the floor that was painted over.
	FTimerHandle Open;
	GetWorldTimerManager().SetTimer(Open, FTimerDelegate::CreateWeakLambda(this, [Weak]()
	{
		AKamraLift* Self = Weak.Get();
		APawn* P = Self ? UGameplayStatics::GetPlayerPawn(Self, 0) : nullptr;
		if (!P) { return; }
		P->SetActorLocation(Self->WardSpot, false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* C = P->GetController()) { C->SetControlRotation(FRotator(0, Self->WardYaw, 0)); }
		if (AKamraHUD* HUD = StoryHUD(Self)) { HUD->FadeTo(0.0f, 1.2f); }
		AKamraHUD::ShowCaptionFor(Self, LOCTEXT("WardDoors", "The doors open on white tile and cold light. The indicator above them says 4. There is no fourth floor."));
		FKamraFractureFX::Pulse(Self, 0.9f);
	}), 0.7f, false);
	FTimerHandle Close;
	GetWorldTimerManager().SetTimer(Close, FTimerDelegate::CreateWeakLambda(this, [Weak, Arrive]()
	{
		AKamraLift* Self = Weak.Get();
		if (!Self) { return; }
		StoryPlayUI(Self, TEXT("SFX_Elevator_Ding"), 0.8f);
		if (AKamraHUD* HUD = StoryHUD(Self)) { HUD->FadeTo(1.0f, 0.4f); }
		FTimerHandle Back;
		Self->GetWorldTimerManager().SetTimer(Back, FTimerDelegate::CreateWeakLambda(Self, [Weak, Arrive]()
		{
			Arrive();
			if (Weak.IsValid())
			{
				AKamraHUD::ShowCaptionFor(Weak.Get(), LOCTEXT("WardClose", "The doors close, and open again on the floor you asked for. Your shoes are wet."));
			}
		}), 0.5f, false);
	}), 0.7f + SecondsOnTheWard, false);
}

// ------------------------------------------------------------------ Footprints

AKamraFootprints::AKamraFootprints()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKamraFootprints::BeginPlay()
{
	Super::BeginPlay();
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	bActive = bForce || (Profile && Profile->GetProfile()->bCompletedSlice && FKamraStory::Stage(this) >= 1);
	if (const UKamraRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UKamraRunSubsystem>() : nullptr)
	{
		bActive = bActive && !Run->bQAStoryAutoplay;
	}
	Next = bForce ? 8.0f : FMath::FRandRange(70.0f, 140.0f);
}

void AKamraFootprints::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive)
	{
		return;
	}
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return;
	}
	if (Clear >= 0.0f)
	{
		Clear -= DeltaSeconds;
		if (Clear < 0.0f)
		{
			for (UStaticMeshComponent* Print : Prints) { if (Print) { Print->DestroyComponent(); } }
			Prints.Reset();
		}
	}
	// Remember where you have walked.
	Sample -= DeltaSeconds;
	if (Sample <= 0.0f && Pawn->GetVelocity().Size2D() > 60.0f)
	{
		Sample = 0.45f;
		Path.Add(Pawn->GetActorLocation());
		if (Path.Num() > 30) { Path.RemoveAt(0); }
	}
	Next -= DeltaSeconds;
	if (Next <= 0.0f && Path.Num() >= 14 && Prints.Num() == 0)
	{
		LayTrail();
		Next = FMath::FRandRange(90.0f, 170.0f);
	}
}

void AKamraFootprints::LayTrail()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Wet = StorySurface(TEXT("MI_Wet_Dark"));
	if (!Cube)
	{
		return;
	}
	FCollisionQueryParams Query(TEXT("Footprints"), false, UGameplayStatics::GetPlayerPawn(this, 0));
	// The steps you took a few seconds ago - and someone else's, in them.
	for (int32 Index = Path.Num() - 14; Index < Path.Num() - 3; ++Index)
	{
		const FVector A = Path[Index];
		const FVector B = Path[Index + 1];
		const FVector Dir = (B - A).GetSafeNormal2D();
		const FVector Side = FVector(-Dir.Y, Dir.X, 0) * ((Index % 2 == 0) ? 11.0f : -11.0f);
		FHitResult Down;
		if (!GetWorld()->LineTraceSingleByChannel(Down, A + Side, A + Side - FVector(0, 0, 300.0f), ECC_Visibility, Query))
		{
			continue;
		}
		UStaticMeshComponent* Print = NewObject<UStaticMeshComponent>(this);
		Print->SetupAttachment(GetRootComponent());
		Print->RegisterComponent();
		Print->SetStaticMesh(Cube);
		if (Wet) { Print->SetMaterial(0, Wet); }
		Print->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Print->SetWorldLocation(Down.ImpactPoint + FVector(0, 0, 0.6f));
		Print->SetWorldRotation(FRotator(0, Dir.Rotation().Yaw, 0));
		Print->SetWorldScale3D(FVector(0.29f, 0.11f, 0.006f)); // a man's shoe, size eleven
		Prints.Add(Print);
	}
	if (Prints.Num() > 0 && !bCaptioned)
	{
		bCaptioned = true;
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("Prints", "Wet footprints on the floor behind you, following your path. Men's, size eleven. Your size."));
	}
	Clear = 45.0f;
}

// ------------------------------------------------------------------ Room 312, Night 4

AKamraRoom312Night::AKamraRoom312Night()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKamraRoom312Night::BeginPlay()
{
	Super::BeginPlay();
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	bActive = bForce || (Profile && Profile->GetProfile()->bCompletedSlice && FKamraStory::Stage(this) >= 3 && !Profile->HasDiscovery(TEXT("Room312Smoke")));
	if (!bActive)
	{
		return;
	}
	// The cot is soaked: dark water under it and over the mattress.
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		UMaterialInterface* Wet = StorySurface(TEXT("MI_Wet_Dark"));
		for (const FVector& At : { Cot + FVector(0, 0, 0.8f), Cot + FVector(40, -60, 0.8f) })
		{
			UStaticMeshComponent* Pool = NewObject<UStaticMeshComponent>(this);
			Pool->SetupAttachment(GetRootComponent());
			Pool->RegisterComponent();
			Pool->SetStaticMesh(Cube);
			if (Wet) { Pool->SetMaterial(0, Wet); }
			Pool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Pool->SetWorldLocation(At);
			Pool->SetWorldScale3D(FVector(1.3f, 0.9f, 0.01f));
		}
	}
	// Firelight under the door, from the corridor (it is not on fire).
	Glow = NewObject<UPointLightComponent>(this);
	Glow->SetupAttachment(GetRootComponent());
	Glow->RegisterComponent();
	Glow->SetWorldLocation(Door);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.0f);
	Glow->SetLightColor(FLinearColor(1.0f, 0.42f, 0.12f));
	Glow->SetAttenuationRadius(320.0f);
	Glow->SetCastShadows(false);
}

void AKamraRoom312Night::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive)
	{
		return;
	}
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return;
	}
	if (Glow && Beat >= 1)
	{
		Glow->SetIntensity(6.0f + 5.0f * FMath::PerlinNoise1D(GetWorld()->GetTimeSeconds() * 3.0f));
	}
	if (Beat < 0)
	{
		if (Room.IsInsideOrOn(Pawn->GetActorLocation()))
		{
			Beat = 0;
			Timer = 0.0f;
			AKamraHUD::ShowCaptionFor(this, LOCTEXT("Smoke", "The room smells strongly of smoke. The wallpaper is peeling in long curls. The cot is soaked through."));
			FKamraFractureFX::Pulse(this, 0.7f);
		}
		return;
	}
	Timer += DeltaSeconds;
	if (Beat == 0 && Timer > 4.0f)
	{
		Beat = 1; // light under the door
		StoryPlayUI(this, TEXT("SFX_Wall_Knock_Hollow"), 0.6f);
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("Glow", "Orange light flickers under the door, the way firelight does."));
	}
	else if (Beat == 1 && Timer > 9.0f)
	{
		Beat = 2;
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("Promise", "Somewhere far below you, a woman is screaming. It is coming from the east wing."));
		FKamraFractureFX::Pulse(this, 1.0f);
	}
	else if (Beat == 2 && Timer > 15.0f)
	{
		Beat = 3;
		if (Glow) { Glow->SetIntensity(0.0f); }
		bActive = false;
		if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this)) { Profile->RecordDiscovery(TEXT("Room312Smoke")); }
	}
}

// ------------------------------------------------------------------ The east wing

void AKamraStoryLock::BeginPlay()
{
	Super::BeginPlay();
	if (Door)
	{
		if (FKamraStory::Stage(this) >= OpensAtStage)
		{
			Door->Unlock();
		}
		else
		{
			Door->Lock();
			Door->LockedMessage = LOCTEXT("EastLocked", "EAST WING - CLOSED BY ORDER OF THE DIRECTOR. The paint on the door is blistered, as if from heat.");
		}
	}
}

AKamraEastWingEnd::AKamraEastWingEnd()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Figure = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Figure"));
	SetRootComponent(Figure);
	Figure->SetStaticMesh(Cylinder.Get());
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fire = CreateDefaultSubobject<UPointLightComponent>(TEXT("Fire"));
	Fire->SetupAttachment(Figure);
	Fire->SetRelativeLocation(FVector(0, 0, 120.0f));
	Fire->SetIntensityUnits(ELightUnits::Candelas);
	Fire->SetIntensity(0.0f);
	Fire->SetLightColor(FLinearColor(1.0f, 0.38f, 0.1f));
	Fire->SetAttenuationRadius(1400.0f);
}

void AKamraEastWingEnd::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Model = StoryMesh(TEXT("SM_HollowGuest_B")))
	{
		Figure->SetStaticMesh(Model);
		Figure->SetRelativeScale3D(FVector(0.92f));
		if (UMaterialInterface* Shadow = StorySurface(TEXT("MI_Skin_Human"))) { Figure->SetMaterialByName(TEXT("M_Porcelain"), Shadow); }
		if (UMaterialInterface* White = StorySurface(TEXT("MI_Linen_Ivory"))) { Figure->SetMaterialByName(TEXT("M_Fabric_ForestGreen"), White); }
	}
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	const bool bReady = bForce || (Profile && FKamraStory::Stage(this) >= 3 && !Profile->HasDiscovery(TEXT("EastWingSeen")));
	SetActorHiddenInGame(!bReady);
	Beat = bReady ? 0 : -1;
}

void AKamraEastWingEnd::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Beat < 0 || !Pawn)
	{
		return;
	}
	const float Distance = FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation());
	Timer += DeltaSeconds;
	switch (Beat)
	{
	case 0:
		if (Distance < 650.0f)
		{
			// She turns.
			const FVector To = Pawn->GetActorLocation() - GetActorLocation();
			SetActorRotation(FRotator(0, To.Rotation().Yaw + 90.0f, 0)); // the kit faces -Y
			StoryPlayUI(this, TEXT("SFX_Scare_Sting_01"), 0.8f);
			AKamraHUD::ShowCaptionFor(this, LOCTEXT("EastTurn", "She turns. It is Evelyn. \"You promised you wouldn't leave me here.\""));
			FKamraFractureFX::Pulse(this, 1.0f);
			Beat = 1;
			Timer = 0.0f;
		}
		break;
	case 1:
		// The building shakes. The walls begin to burn.
		Fire->SetIntensity(FMath::Min(60.0f, Timer * 22.0f) * (0.75f + 0.25f * FMath::PerlinNoise1D(GetWorld()->GetTimeSeconds() * 6.0f)));
		if (FMath::Fmod(Timer, 0.6f) < DeltaSeconds) { FKamraFractureFX::Pulse(this, 0.8f); }
		if (Timer > 3.2f)
		{
			if (AKamraHUD* HUD = StoryHUD(this)) { HUD->FadeTo(1.0f, 0.4f); }
			Beat = 2;
			Timer = 0.0f;
		}
		break;
	case 2:
		if (Timer > 1.4f)
		{
			// You wake in your room. The paperwork says 1978. The reflection is smiling.
			Pawn->SetActorLocation(WakeSpot, false, nullptr, ETeleportType::TeleportPhysics);
			if (AController* C = Pawn->GetController()) { C->SetControlRotation(FRotator(0, WakeYaw, 0)); }
			Fire->SetIntensity(0.0f);
			SetActorHiddenInGame(true);
			if (AKamraHUD* HUD = StoryHUD(this)) { HUD->FadeTo(0.0f, 3.0f); }
			AKamraHUD::ShowCaptionFor(this, LOCTEXT("EastWake", "You wake in Room 312. The paperwork on the dresser says December 14, 1978. In the mirror, your reflection is smiling. You are not."));
			if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this)) { Profile->RecordDiscovery(TEXT("EastWingSeen")); }
			Beat = -1;
		}
		break;
	default:
		break;
	}
}

// ------------------------------------------------------------------ Music in the building

AKamraHotelMusic::AKamraHotelMusic()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
	Player = CreateDefaultSubobject<UAudioComponent>(TEXT("Player"));
	SetRootComponent(Player);
	Player->bAutoActivate = false;
	Player->bOverrideAttenuation = true;
	Player->AttenuationOverrides.bAttenuate = true;
	Player->AttenuationOverrides.bSpatialize = true;
	Player->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
}

void AKamraHotelMusic::BeginPlay()
{
	Super::BeginPlay();
	Stage = FKamraStory::Stage(this);
	Player->AttenuationOverrides.AttenuationShapeExtents = FVector(Radius * 0.35f, 0, 0);
	Player->AttenuationOverrides.FalloffDistance = Radius;
	const FName Track = Stage >= 2 ? WarpedTrack : CleanTrack;
	if (USoundBase* Sound = StoryLoad<USoundBase>(FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s"), *Track.ToString())))
	{
		Player->SetSound(Sound);
		Player->SetVolumeMultiplier(Volume);
		Player->Play(FMath::FRandRange(0.0f, 30.0f)); // somewhere in the middle of the record
	}
	Next = FMath::FRandRange(40.0f, 90.0f);
}

void AKamraHotelMusic::SetFearful(bool bFearful)
{
	// Fear warps the record; when it passes, the record is itself again (unless the night has already warped it).
	const FName Track = (bFearful || Stage >= 2) ? WarpedTrack : CleanTrack;
	if (USoundBase* Sound = StoryLoad<USoundBase>(FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s"), *Track.ToString())))
	{
		if (Player->Sound != Sound)
		{
			Player->SetSound(Sound);
			Player->FadeIn(1.5f, Volume, FMath::FRandRange(0.0f, 30.0f));
		}
	}
}

void AKamraHotelMusic::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Stage < 3 || !Player->Sound)
	{
		return;
	}
	// From Night 4 the music is not to be relied on: it stops, mid-phrase, and later it is playing again.
	Next -= DeltaSeconds;
	if (Next > 0.0f)
	{
		return;
	}
	if (bSilent)
	{
		Player->FadeIn(3.0f, Volume, FMath::FRandRange(0.0f, 40.0f));
		Next = FMath::FRandRange(35.0f, 80.0f);
	}
	else
	{
		Player->FadeOut(0.4f, 0.0f);
		Next = FMath::FRandRange(12.0f, 30.0f);
	}
	bSilent = !bSilent;
}

// ------------------------------------------------------------------ Guest-room adventures and the stairs

AKamraRoomPassage::AKamraRoomPassage()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(160.0f, 140.0f, 130.0f));
	Volume->SetCollisionProfileName(TEXT("Trigger"));
	Volume->SetGenerateOverlapEvents(true);
}

void AKamraRoomPassage::BeginPlay()
{
	Super::BeginPlay();
	Volume->OnComponentBeginOverlap.AddDynamic(this, &AKamraRoomPassage::OnOverlap);
}

bool AKamraRoomPassage::IsCleared() const
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	return Profile && Profile->HasDiscovery(UKamraRunSubsystem::AdventureKey(Room));
}

void AKamraRoomPassage::OnOverlap(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 Index, bool bSweep, const FHitResult& Hit)
{
	const APawn* Pawn = Cast<APawn>(Other);
	if (bBegun || !Pawn || !Pawn->IsPlayerControlled() || IsCleared())
	{
		return;
	}
	// QA walks and photo tours pass through rooms; they must not fall into them.
	for (TActorIterator<AKamraPhotoTour> It(GetWorld()); It; ++It) { return; }
	if (UKamraRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UKamraRunSubsystem>() : nullptr)
	{
		if (Run->bQAStoryAutoplay) { return; }
	}
	Begin();
}

void AKamraRoomPassage::Begin()
{
	if (bBegun)
	{
		return;
	}
	bBegun = true;
	Elapsed = 0.0f;
	Phase = 0;
	SetActorTickEnabled(true);
	UE_LOG(LogKamra, Display, TEXT("Room %d: the door shuts behind you."), Room);

	// The door slams and locks.
	if (Door)
	{
		Door->SetOpen(false, nullptr, false);
		Door->Lock();
		Door->LockedMessage = LOCTEXT("RoomShut", "The handle will not move. On this side, there is no keyhole at all.");
		UGameplayStatics::PlaySoundAtLocation(this, FKamraNightmare::Sound(TEXT("SFX_Door_Close")), Door->GetActorLocation(), 1.0f, 0.8f);
	}
	FKamraFractureFX::Pulse(this, 0.7f);

	// What is in here with you.
	const FBox Inside = Volume->Bounds.GetBox().ExpandBy(FVector(60.0f, 60.0f, 200.0f));
	for (TActorIterator<APointLight> It(GetWorld()); It; ++It)
	{
		if (Inside.IsInside(It->GetActorLocation())) { Lamps.Add(*It); }
	}
	FRandomStream R(Room * 31);
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
		const FString Name = Mesh && Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->GetName() : FString();
		if (!Name.StartsWith(TEXT("SM_")) || Name.Contains(TEXT("Door")) || Name.Contains(TEXT("Wall")) || Name.Contains(TEXT("Frame")) || Name.Contains(TEXT("Plaque")))
		{
			continue;
		}
		if (Inside.IsInside(It->GetComponentsBoundingBox().GetCenter()))
		{
			It->SetActorEnableCollision(false);
			Floating.Add({ *It, It->GetActorLocation(), FRotator(R.FRandRange(-25, 25), R.FRandRange(-60, 60), R.FRandRange(-30, 30)), static_cast<float>(R.FRandRange(0.0f, 0.8f)) });
		}
	}
}

void AKamraRoomPassage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;
	const FBox Box = Volume->Bounds.GetBox();
	const FVector Centre = Box.GetCenter();
	const FVector Extent = Box.GetExtent();

	// The lamps fail.
	for (const TWeakObjectPtr<APointLight>& Lamp : Lamps)
	{
		if (Lamp.IsValid() && Lamp->GetLightComponent())
		{
			const float Fade = FMath::Clamp(1.0f - Elapsed / 2.6f, 0.0f, 1.0f);
			Lamp->GetLightComponent()->SetIntensity(FMath::FRand() < 0.35f ? 0.0f : 4.0f * Fade * FMath::FRandRange(0.3f, 1.2f));
		}
	}
	// The furniture lets go of the floor.
	if (Elapsed > 1.4f)
	{
		for (const FFloating& F : Floating)
		{
			if (AActor* A = F.Actor.Get())
			{
				const float T = FMath::Max(0.0f, Elapsed - 1.4f - F.Delay);
				A->SetActorLocation(F.Start + FVector(0, 0, FMath::Min(T * 45.0f, 140.0f) + FMath::Sin(T * 3.0f) * 4.0f));
				A->AddActorWorldRotation(F.Spin * DeltaSeconds * FMath::Min(T, 1.0f) * 0.4f);
			}
		}
	}
	if (Phase == 0 && Elapsed > 0.6f)
	{
		Phase = 1;
		if (const FKamraAdventureDef* Def = FKamraAdventures::Find(Room))
		{
			AKamraHUD::SpeakFor(this, Def->Intro);
		}
		if (const FKamraStory::FRoomAdventure* Adventure = FKamraStory::FindRoomAdventure(Room))
		{
			if (AKamraHUD* HUD = StoryHUD(this)) { HUD->ShowMessage(Adventure->Teaser, 6.0f); }
		}
	}
	if (Phase == 1 && Elapsed > 1.0f)
	{
		Phase = 2;
		// The back wall starts to bleed.
		const FVector Back = Centre + Inward * Extent.Y + FVector(0, 0, -Extent.Z - 10.0f);
		const FVector BackWall(Centre.X, Back.Y + Inward.Y * 15.0f, 0.0f);
		if (AKamraBleedingWall* Blood = GetWorld()->SpawnActor<AKamraBleedingWall>(BackWall, (-Inward).Rotation()))
		{
			Blood->Width = Extent.X * 1.6f;
			Blood->Height = 280.0f;
			Blood->Runs = 16;
			Blood->Seed = Room;
			Blood->SpeedScale = 12.0f;
		}
		UGameplayStatics::PlaySound2D(this, FKamraNightmare::Sound(TEXT("SFX_Whispers_Loop")), 0.8f);
	}
	if (Phase == 2 && Elapsed > 2.2f)
	{
		Phase = 3;
		// A side wall draws breath.
		const FVector Side(Centre.X - Extent.X - 20.0f, Centre.Y, 0.0f);
		if (AKamraBreathingWall* Breath = GetWorld()->SpawnActor<AKamraBreathingWall>(Side, FRotator::ZeroRotator))
		{
			Breath->Width = Extent.Y * 1.6f;
			Breath->Height = 260.0f;
		}
		UGameplayStatics::PlaySound2D(this, FKamraNightmare::Sound(TEXT("SFX_Scare_Sting_01")), 0.5f);
		FKamraFractureFX::Pulse(this, 1.0f);
	}
	if (Phase == 3 && Elapsed > 3.4f)
	{
		Phase = 4;
		if (AKamraHUD* HUD = StoryHUD(this)) { HUD->FadeTo(1.0f, 1.4f); }
	}
	if (Phase == 4 && Elapsed > 5.0f)
	{
		Phase = 5;
		SetActorTickEnabled(false);
		if (UKamraRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UKamraRunSubsystem>() : nullptr)
		{
			Run->EnterRoomAdventure(Room);
		}
	}
}

AKamraStairDoor::AKamraStairDoor()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = StoryVolume(this, FVector(25.0f, 60.0f, 110.0f));
	SetRootComponent(Volume);
}

AKamraStairDoor* AKamraStairDoor::FindLevel(const UObject* WorldContext, int32 InLevel)
{
	if (!WorldContext || !WorldContext->GetWorld()) { return nullptr; }
	for (TActorIterator<AKamraStairDoor> It(WorldContext->GetWorld()); It; ++It)
	{
		if (It->Level == InLevel && !It->bInStairwell) { return *It; }
	}
	return nullptr;
}

AKamraStairDoor* AKamraStairDoor::FindWell(const UObject* WorldContext, int32 InLevel)
{
	if (!WorldContext || !WorldContext->GetWorld()) { return nullptr; }
	for (TActorIterator<AKamraStairDoor> It(WorldContext->GetWorld()); It; ++It)
	{
		if (It->Level == InLevel && It->bInStairwell) { return *It; }
	}
	return nullptr;
}

FText AKamraStairDoor::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	static const FText Out[] = { LOCTEXT("OutG", "Out to the ground floor"), LOCTEXT("Out3", "Out to the third floor"), LOCTEXT("OutR", "Out onto the roof"), LOCTEXT("OutB", "Into Ward C"),
		LOCTEXT("Out1", "Out to the first floor"), LOCTEXT("Out2", "Out to the second floor") };
	return bInStairwell ? Out[FMath::Clamp(Level, 0, 5)] : LOCTEXT("IntoStairs", "Into the service stairs");
}

void AKamraStairDoor::Interact_Implementation(AActor* Interactor)
{
	if (bNeedsPower && !AKamraPuzzle::IsPuzzleSolved(this, TEXT("Power")))
	{
		AKamraHUD::ShowMessageFor(Interactor, LOCTEXT("StairShutter", "The door opens a hand's width onto a steel fire shutter, down to the floor. It came down when the power failed and it will not lift by hand. Stencilled on it: RESETS WHEN MAINS POWER IS RESTORED."), 7.0f);
		StoryPlayUI(this, TEXT("SFX_Door_Locked_Rattle"), 0.8f);
		return;
	}
	if (FKamraStory::Stage(this) < OpensAtStage)
	{
		AKamraHUD::ShowMessageFor(Interactor, Level == 3
			? LOCTEXT("WardChained", "Chained, and padlocked. A sign on the door: WARD C - STAFF ONLY. The chain is new. Through the gap, a corridor lit blue, and something breathing in it.")
			: LOCTEXT("StairChained", "The door will not open."), 5.0f);
		StoryPlayUI(this, TEXT("SFX_Door_Locked_Rattle"), 0.8f);
		return;
	}
	GoThrough();
}

void AKamraStairDoor::GoThrough()
{
	AKamraStairDoor* Dest = bInStairwell ? FindLevel(this, Level) : FindWell(this, Level);
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Dest || !Pawn) { return; }
	StoryPlayUI(this, TEXT("SFX_Door_Open"), 0.8f);
	if (AKamraHUD* H = StoryHUD(this)) { H->FadeTo(1.0f, 0.35f); }
	TWeakObjectPtr<AKamraStairDoor> WeakDest(Dest);
	FTimerHandle Through;
	GetWorldTimerManager().SetTimer(Through, FTimerDelegate::CreateWeakLambda(this, [this, WeakDest]()
	{
		APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
		if (!P || !WeakDest.IsValid()) { return; }
		P->SetActorLocation(WeakDest->ExitPoint, false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* C = P->GetController()) { C->SetControlRotation(FRotator(0, WeakDest->ExitYaw, 0)); }
		StoryPlayUI(this, TEXT("SFX_Door_Close"), 0.7f);
		if (AKamraHUD* H = StoryHUD(this)) { H->FadeTo(0.0f, 0.5f); }
	}), 0.4f, false);
}

void AKamraStairDoor::Climb(int32 ToLevel)
{
	AKamraStairDoor* Dest = FindLevel(this, ToLevel);
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Dest || !Pawn) { return; }
	StoryPlayUI(this, TEXT("SFX_Door_Open"), 0.8f);
	if (AKamraHUD* H = StoryHUD(this)) { H->FadeTo(1.0f, 0.5f); }
	// The climb: footsteps on concrete, in the dark (and one set too many).
	for (int32 Step = 0; Step < 6; ++Step)
	{
		FTimerHandle T;
		GetWorldTimerManager().SetTimer(T, FTimerDelegate::CreateWeakLambda(this, [this, Step]()
		{
			StoryPlayUI(this, Step == 4 ? TEXT("SFX_Familiar_Footsteps") : TEXT("SFX_Footstep_Wood_02"), 0.5f);
		}), 0.6f + Step * 0.35f, false);
	}
	AKamraHUD::ShowCaptionFor(this, ToLevel > Level ? LOCTEXT("ClimbUp", "Up, flight after flight. Somebody is climbing a flight above you.") : LOCTEXT("ClimbDown", "Down, flight after flight. Somebody is coming down a flight behind you."));
	TWeakObjectPtr<AKamraStairDoor> WeakDest(Dest);
	FTimerHandle Arrive;
	GetWorldTimerManager().SetTimer(Arrive, FTimerDelegate::CreateWeakLambda(this, [this, WeakDest]()
	{
		APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
		if (!P || !WeakDest.IsValid()) { return; }
		P->SetActorLocation(WeakDest->ExitPoint, false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* C = P->GetController()) { C->SetControlRotation(FRotator(0, WeakDest->ExitYaw, 0)); }
		StoryPlayUI(this, TEXT("SFX_Door_Close"), 0.8f);
		if (AKamraHUD* H = StoryHUD(this)) { H->FadeTo(0.0f, 0.8f); }
	}), 2.9f, false);
}

#undef LOCTEXT_NAMESPACE
