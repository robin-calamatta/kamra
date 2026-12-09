// KAMRA — a real lift (see header).

#include "Gameplay/KamraLiftCar.h"
#include "Gameplay/KamraHallStairs.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Game/KamraStory.h"
#include "Gameplay/KamraStoryActors.h"
#include "Gameplay/KamraPuzzles.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UI/KamraHUD.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "KamraLift"

namespace KamraLiftLocal
{
	template <typename T>
	T* LiftLoad(const FString& Package)
	{
		if (!FPackageName::DoesPackageExist(Package))
		{
			return nullptr;
		}
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *FPackageName::GetShortName(Package)));
	}

	UMaterialInterface* LiftMat(const TCHAR* Name)
	{
		return LiftLoad<UMaterialInterface>(FString::Printf(TEXT("/Game/Kamra/Materials/Surfaces/%s"), Name));
	}

	void LiftSound(const UObject* Context, const TCHAR* Name, const FVector& At, float Volume = 0.8f)
	{
		if (USoundBase* Sound = LiftLoad<USoundBase>(FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s"), Name)))
		{
			UGameplayStatics::PlaySoundAtLocation(Context, Sound, At, Volume);
		}
	}
}
using namespace KamraLiftLocal;

AKamraLiftCar::AKamraLiftCar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto MakeShell = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Root);
		C->SetStaticMesh(Cube.Get());
		C->SetCollisionProfileName(TEXT("BlockAll"));
		Shell.Add(C);
		return C;
	};
	MakeShell(TEXT("Floor"));
	MakeShell(TEXT("Ceiling"));
	MakeShell(TEXT("Back"));
	MakeShell(TEXT("SideL"));
	MakeShell(TEXT("SideR"));
	MakeShell(TEXT("Rail"));
	MakeShell(TEXT("JambL"));
	MakeShell(TEXT("JambR"));
	MakeShell(TEXT("Header"));

	DoorLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorLeft"));
	DoorLeft->SetupAttachment(Root);
	DoorLeft->SetStaticMesh(Cube.Get());
	DoorLeft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DoorRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorRight"));
	DoorRight->SetupAttachment(Root);
	DoorRight->SetStaticMesh(Cube.Get());
	DoorRight->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// The doors' collision: one solid slab across the opening while they are shut (stops pawns and sight).
	DoorBlocker = CreateDefaultSubobject<UBoxComponent>(TEXT("DoorBlocker"));
	DoorBlocker->SetupAttachment(Root);
	DoorBlocker->SetCollisionProfileName(TEXT("BlockAll"));

	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	Panel->SetupAttachment(Root);
	Panel->SetStaticMesh(Cube.Get());
	Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// One interaction volume straddling the doorway: from outside it calls the lift, from inside it is the panel.
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	Volume->SetupAttachment(Root);
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	CarLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CarLight"));
	CarLight->SetupAttachment(Root);
	CarLight->SetIntensityUnits(ELightUnits::Candelas);
	CarLight->SetIntensity(5.0f);
	CarLight->SetLightColor(FLinearColor(1.0f, 0.78f, 0.55f));
	CarLight->SetAttenuationRadius(320.0f);
	CarLight->SetCastShadows(false);

	LayOut();
}

void AKamraLiftCar::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LayOut();
	SetDoors(false, true);
}

void AKamraLiftCar::LayOut()
{
	// The cube is 100 cm: scale = size / 100. Local X into the car, Y across, Z up; the doorway is at X = 0.
	auto Place = [](UStaticMeshComponent* C, const FVector& Centre, const FVector& Size)
	{
		if (C)
		{
			C->SetRelativeLocation(Centre);
			C->SetRelativeScale3D(Size / 100.0f);
		}
	};
	const float W = Width, D = Depth, H = Height, T = 10.0f;
	if (Shell.Num() >= 9)
	{
		Place(Shell[0], FVector(D * 0.5f, 0, -T * 0.5f), FVector(D + 20.0f, W + 20.0f, T));            // floor
		Place(Shell[1], FVector(D * 0.5f, 0, H + T * 0.5f), FVector(D + 20.0f, W + 20.0f, T));        // ceiling
		Place(Shell[2], FVector(D + T * 0.5f, 0, H * 0.5f), FVector(T, W + 20.0f, H));                // back wall
		Place(Shell[3], FVector(D * 0.5f, -W * 0.5f - T * 0.5f, H * 0.5f), FVector(D, T, H));         // sides
		Place(Shell[4], FVector(D * 0.5f, W * 0.5f + T * 0.5f, H * 0.5f), FVector(D, T, H));
		Place(Shell[5], FVector(D - 6.0f, 0, 95.0f), FVector(6, W - 20.0f, 6));                      // brass handrail
		Place(Shell[6], FVector(4.0f, -W * 0.5f + 20.0f, H * 0.5f), FVector(8, 40, H));                // front jambs either side of the 120 cm opening
		Place(Shell[7], FVector(4.0f, W * 0.5f - 20.0f, H * 0.5f), FVector(8, 40, H));
		Place(Shell[8], FVector(4.0f, 0, 230.0f + (H - 230.0f) * 0.5f), FVector(8, W, FMath::Max(H - 230.0f, 2.0f)));
		Shell[5]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Place(Panel, FVector(30.0f, W * 0.5f - 3.0f, 120.0f), FVector(18, 4, 40));
	DoorBlocker->SetRelativeLocation(FVector(2.0f, 0, 115.0f));
	DoorBlocker->SetBoxExtent(FVector(4.0f, 60.0f, 115.0f));
	Volume->SetRelativeLocation(FVector(0.0f, 0, 120.0f));
	Volume->SetBoxExtent(FVector(45.0f, 70.0f, 110.0f));
	CarLight->SetRelativeLocation(FVector(D * 0.5f, 0, H - 20.0f));
}

void AKamraLiftCar::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInterface* Wood = LiftMat(TEXT("MI_Wood_WalnutDark"));
	UMaterialInterface* Brass = LiftMat(TEXT("MI_Brass"));
	UMaterialInterface* Carpet = LiftMat(TEXT("MI_Carpet_Plain"));
	for (int32 Index = 0; Index < Shell.Num(); ++Index)
	{
		UMaterialInterface* M = Index == 0 ? Carpet : (Index >= 5 ? Brass : Wood);
		if (Shell[Index] && M) { Shell[Index]->SetMaterial(0, M); }
	}
	if (Brass)
	{
		DoorLeft->SetMaterial(0, Brass);
		DoorRight->SetMaterial(0, Brass);
		Panel->SetMaterial(0, Brass);
	}
	// The car waits, open, on the ground floor - once there is power (the fuse box in the service corridor).
	SetPowered(HasPower(this));
	// Every tower floor (and the third) also gets stairs at the far end of its hall from the lift.
	if (IsTowerFloor(Floor))
	{
		AKamraFlightDoor::PlaceFor(this, Storey(Floor));
	}
}

bool AKamraLiftCar::HasPower(const UObject* WorldContext)
{
	return AKamraPuzzle::IsPuzzleSolved(WorldContext, TEXT("Power"));
}

void AKamraLiftCar::SetPowered(bool bOn)
{
	if (CarLight)
	{
		if (CarLightOn < 0.0f) { CarLightOn = CarLight->Intensity; }
		CarLight->SetIntensity(bOn ? CarLightOn : 0.0f);
	}
	SetDoors(bOn && (Floor == EKamraFloor::Ground || Floor == EKamraFloor::TowerG), true);
}

void AKamraLiftCar::PowerRestored(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) { return; }
	for (TActorIterator<AKamraLiftCar> It(World); It; ++It)
	{
		AKamraLiftCar* Car = *It;
		if (Car->CarLight)
		{
			if (Car->CarLightOn < 0.0f) { Car->CarLightOn = Car->CarLight->Intensity; }
			Car->CarLight->SetIntensity(Car->CarLightOn);
		}
		if (Car->Floor == EKamraFloor::Ground || Car->Floor == EKamraFloor::TowerG)
		{
			// Across the building, a bell, and the doors rumble open on their own.
			TWeakObjectPtr<AKamraLiftCar> Weak(Car);
			FTimerHandle Open;
			World->GetTimerManager().SetTimer(Open, FTimerDelegate::CreateWeakLambda(Car, [Weak]()
			{
				if (!Weak.IsValid()) { return; }
				LiftSound(Weak.Get(), TEXT("SFX_Elevator_Ding"), Weak->GetActorLocation() + FVector(0, 0, 220), 0.9f);
				LiftSound(Weak.Get(), TEXT("SFX_Elevator_Doors"), Weak->GetActorLocation() + FVector(0, 0, 120), 0.9f);
				Weak->SetDoors(true);
			}), 3.5f, false);
		}
	}
}

FText AKamraLiftCar::FloorName(EKamraFloor InFloor)
{
	switch (InFloor)
	{
	case EKamraFloor::Ground: return LOCTEXT("FloorG", "L - Lobby and grand hall");
	case EKamraFloor::Third: return LOCTEXT("Floor3", "3 - Guest rooms");
	case EKamraFloor::Roof: return LOCTEXT("FloorR", "R - Roof");
	case EKamraFloor::WardC: return LOCTEXT("FloorW", "4 -");
	case EKamraFloor::TowerG: return LOCTEXT("FloorTG", "G - Ground floor: salons and studios");
	case EKamraFloor::TowerFirst: return LOCTEXT("FloorT1", "1 - Guest rooms 101-124");
	case EKamraFloor::TowerSecond: return LOCTEXT("FloorT2", "2 - Guest rooms 201-224");
	default: return LOCTEXT("Floor4", "4 -");
	}
}

FText AKamraLiftCar::ButtonGlyph(EKamraFloor InFloor)
{
	switch (InFloor)
	{
	case EKamraFloor::Ground: return LOCTEXT("GlyphL", "L");
	case EKamraFloor::TowerG: return LOCTEXT("GlyphG", "G");
	case EKamraFloor::TowerFirst: return LOCTEXT("Glyph1", "1");
	case EKamraFloor::TowerSecond: return LOCTEXT("Glyph2", "2");
	case EKamraFloor::Third: return LOCTEXT("Glyph3", "3");
	case EKamraFloor::Roof: return LOCTEXT("GlyphR", "R");
	default: return LOCTEXT("Glyph4", "4");
	}
}

int32 AKamraLiftCar::Storey(EKamraFloor InFloor)
{
	switch (InFloor)
	{
	case EKamraFloor::Ground: case EKamraFloor::TowerG: return 0;
	case EKamraFloor::TowerFirst: return 1;
	case EKamraFloor::TowerSecond: return 2;
	case EKamraFloor::Third: return 3;
	case EKamraFloor::Roof: return 4;
	default: return -2; // Ward C
	}
}

EKamraFloor AKamraLiftCar::Destination(EKamraFloor From)
{
	switch (From)
	{
	case EKamraFloor::Ground: return EKamraFloor::Third;
	case EKamraFloor::Third: return EKamraFloor::Ground;
	case EKamraFloor::Roof: return EKamraFloor::Third;
	default: return EKamraFloor::Ground;   // Ward C: back up to the grand hall
	}
}

TArray<EKamraFloor> AKamraLiftCar::FloorsAvailable(const UObject* WorldContext)
{
	TArray<EKamraFloor> Out = { EKamraFloor::Ground, EKamraFloor::Third };
	if (AKamraPuzzle::IsPuzzleSolved(WorldContext, TEXT("Power")))
	{
		Out.Add(EKamraFloor::Roof); // the roof motor only runs once the fuses are in
	}
	if (FKamraStory::Stage(WorldContext) >= 2 && FindCar(WorldContext, EKamraFloor::WardC))
	{
		Out.Add(EKamraFloor::WardC); // a button that was not there before
	}
	return Out;
}

AKamraLiftCar* AKamraLiftCar::FindCar(const UObject* WorldContext, EKamraFloor InFloor)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AKamraLiftCar> It(World); It; ++It)
	{
		if (It->Floor == InFloor)
		{
			return *It;
		}
	}
	return nullptr;
}

bool AKamraLiftCar::IsInside(const AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(Actor->GetActorLocation());
	return Local.X > 8.0f && Local.X < Depth && FMath::Abs(Local.Y) < Width * 0.5f;
}

void AKamraLiftCar::SetDoors(bool bOpen, bool bInstant)
{
	bOpenTarget = bOpen;
	if (bInstant)
	{
		DoorAlpha = bOpen ? 1.0f : 0.0f;
	}
	// Collision follows the intent at once: a closing door is already a wall (the leaves animate over it).
	DoorBlocker->SetCollisionEnabled(bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	Tick(0.0f);
}

void AKamraLiftCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Target = bOpenTarget ? 1.0f : 0.0f;
	if (DeltaSeconds > 0.0f)
	{
		DoorAlpha = FMath::FInterpConstantTo(DoorAlpha, Target, DeltaSeconds, 1.0f / FMath::Max(0.1f, DoorSeconds));
	}
	// Two leaves, 60 cm each, meet in the middle when shut and slide behind the jambs when open.
	const float Slide = FMath::InterpEaseInOut(0.0f, 1.0f, DoorAlpha, 2.0f) * 58.0f;
	// Brass slabs, 4 cm thick, 230 cm tall.
	DoorLeft->SetRelativeScale3D(FVector(0.04f, 0.6f, 2.3f));
	DoorRight->SetRelativeScale3D(FVector(0.04f, 0.6f, 2.3f));
	DoorLeft->SetRelativeLocation(FVector(0.0f, -30.0f - Slide, 115.0f));
	DoorRight->SetRelativeLocation(FVector(0.0f, 30.0f + Slide, 115.0f));
}

FText AKamraLiftCar::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	if (IsInside(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		return LOCTEXT("UsePanel", "Use the lift panel");
	}
	return bOpenTarget ? LOCTEXT("CloseFromHall", "Close the lift doors") : LOCTEXT("CallLift", "Call the lift");
}

void AKamraLiftCar::Interact_Implementation(AActor* Interactor)
{
	if (IsInside(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		OpenPanel();
		return;
	}
	// No power: nothing at all.
	if (!HasPower(this))
	{
		LiftSound(this, TEXT("SFX_Door_Locked_Rattle"), GetActorLocation() + FVector(0, 0, 120), 0.6f);
		AKamraHUD::ShowMessageFor(Interactor, FKamraStory::Stage(this) == 0 && AKamraFuse::FusesFound(this) == 0
			? LOCTEXT("LiftDead0", "You press the call button. Nothing: not a click, not a light. Through the crack between the doors the shaft breathes cold air at you. The lifts are on the mains, and the mains are dead. The fuse box is in the service corridor, behind the kitchens.")
			: FText::Format(LOCTEXT("LiftDead", "Dead. The button does not even go in. No power: the fuse box in the service corridor wants three fuses, and you have {0}."), AKamraFuse::FusesFound(this)), 7.0f);
		return;
	}
	// From the hall: the bell, and the doors.
	LiftSound(this, TEXT("SFX_Elevator_Ding"), GetActorLocation() + FVector(0, 0, 220), 0.7f);
	LiftSound(this, TEXT("SFX_Elevator_Doors"), GetActorLocation() + FVector(0, 0, 120), 0.8f);
	SetDoors(!bOpenTarget);
}

void AKamraLiftCar::OpenPanel()
{
	AKamraHUD* HUD = nullptr;
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		HUD = Cast<AKamraHUD>(PC->GetHUD());
	}
	if (!HUD)
	{
		return;
	}
	FKamraMenuPage Page;
	Page.Title = LOCTEXT("PanelTitle", "THE LIFT");
	Page.Body = IsTowerFloor(Floor)
		? LOCTEXT("PanelBodyT", "A brass panel with a button for every floor of the guest tower. Some of the numbers have been rubbed almost smooth.")
		: Floor == EKamraFloor::WardC
		? LOCTEXT("PanelBody4", "A walnut panel with a single brass lever. Above it, a dial whose needle points at a 4. There is no 4 on any panel upstairs.")
		: LOCTEXT("PanelBody", "A walnut panel with a single brass lever and a dial: this car only ever goes between two floors.");
	TWeakObjectPtr<AKamraLiftCar> Weak(this);
	Page.bLiftPanel = true;
	Page.DialStorey = Floor == EKamraFloor::WardC ? 4 : FMath::Max(0, Storey(Floor));
	Page.DialStoreys = 5;
	FKamraMenuItem Doors;
	Doors.Label = bOpenTarget ? LOCTEXT("CloseDoors", "Close the doors") : LOCTEXT("OpenDoors", "Open the doors");
	Doors.Button = bOpenTarget ? LOCTEXT("CloseDoorsB", "><") : LOCTEXT("OpenDoorsB", "<>");
	Doors.OnConfirm = [Weak]()
	{
		if (!Weak.IsValid()) { return; }
		LiftSound(Weak.Get(), TEXT("SFX_Elevator_Doors"), Weak->GetActorLocation() + FVector(0, 0, 120), 0.9f);
		Weak->SetDoors(!Weak->IsOpen());
		if (AKamraHUD* H = Cast<AKamraHUD>(UGameplayStatics::GetPlayerController(Weak.Get(), 0)->GetHUD())) { H->CloseMenu(); }
	};
	Page.Items.Add(Doors);
	// Like any hotel lift: one panel, the same in every car. L the lobby (the grand hall), G the tower's ground floor
	// (salons and studios), 1-3 the guest floors, R the roof once the motor has power, and on the later nights a 4.
	TArray<EKamraFloor> Stops = { EKamraFloor::Ground, EKamraFloor::TowerG, EKamraFloor::TowerFirst, EKamraFloor::TowerSecond, EKamraFloor::Third };
	const TArray<EKamraFloor> Extra = FloorsAvailable(this);
	if (Extra.Contains(EKamraFloor::Roof)) { Stops.Add(EKamraFloor::Roof); }
	if (Extra.Contains(EKamraFloor::WardC)) { Stops.Add(EKamraFloor::WardC); }
	for (const EKamraFloor Dest : Stops)
	{
		if (Dest == Floor || !FindCar(this, Dest)) { continue; }
		FKamraMenuItem Button;
		Button.Label = FloorName(Dest);
		Button.Button = ButtonGlyph(Dest);
		Button.OnConfirm = [Weak, Dest]()
		{
			if (!Weak.IsValid()) { return; }
			if (AKamraHUD* H = Cast<AKamraHUD>(UGameplayStatics::GetPlayerController(Weak.Get(), 0)->GetHUD())) { H->CloseMenu(); }
			Weak->Ride(Dest);
		};
		Page.Items.Add(Button);
	}
	FKamraMenuItem Leave;
	Leave.Label = LOCTEXT("StepBack", "Step back");
	Leave.OnConfirm = [Weak]() { if (Weak.IsValid()) { if (AKamraHUD* H = Cast<AKamraHUD>(UGameplayStatics::GetPlayerController(Weak.Get(), 0)->GetHUD())) { H->CloseMenu(); } } };
	Page.Items.Add(Leave);
	HUD->OpenMenu(Page);
}

void AKamraLiftCar::Ride(EKamraFloor Destination)
{
	AKamraLiftCar* Dest = FindCar(this, Destination);
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Dest || !Pawn || bRiding)
	{
		return;
	}
	bRiding = true;
	// The doors shut first (and stay shut: nothing follows you in).
	LiftSound(this, TEXT("SFX_Elevator_Doors"), GetActorLocation() + FVector(0, 0, 120), 0.9f);
	SetDoors(false);
	const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
	const float LocalYaw = Pawn->GetControlRotation().Yaw - GetActorRotation().Yaw;
	TWeakObjectPtr<AKamraLiftCar> Weak(this);
	TWeakObjectPtr<AKamraLiftCar> WeakDest(Dest);
	const bool bDown = Storey(Destination) < Storey(Floor);
	FTimerHandle Go;
	GetWorldTimerManager().SetTimer(Go, FTimerDelegate::CreateWeakLambda(this, [Weak, WeakDest, Destination, bDown]()
	{
		if (!Weak.IsValid()) { return; }
		LiftSound(Weak.Get(), TEXT("SFX_Elevator_Travel_Loop"), Weak->GetActorLocation() + FVector(0, 0, 150), 0.6f);
		const FText Ride = Destination == EKamraFloor::WardC
			? LOCTEXT("Ride4", "The car goes down, and down, further than the building is deep. The needle swings past G to a number the dial does not have.")
			: (bDown ? LOCTEXT("RideDown", "The car sinks. The needle swings slowly round.") : LOCTEXT("RideUp", "The car climbs. The cables tick overhead."));
		AKamraHUD::ShowCaptionFor(Weak.Get(), Ride);
		if (Destination == EKamraFloor::WardC) { FKamraFractureFX::Pulse(Weak.Get(), 0.8f); }
	}), DoorSeconds + 0.1f, false);
	FTimerHandle There;
	GetWorldTimerManager().SetTimer(There, FTimerDelegate::CreateWeakLambda(this, [Weak, WeakDest, Local, LocalYaw]()
	{
		if (!Weak.IsValid() || !WeakDest.IsValid()) { return; }
		Weak->bRiding = false;
		WeakDest->Arrive(Local, LocalYaw);
	}), DoorSeconds + 3.2f, false);
}

void AKamraLiftCar::Arrive(const FVector& LocalOffset, float LocalYaw)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return;
	}
	SetDoors(false, true);
	const FVector Clamped(FMath::Clamp(LocalOffset.X, 40.0f, Depth - 40.0f), FMath::Clamp(LocalOffset.Y, -Width * 0.5f + 40.0f, Width * 0.5f - 40.0f), LocalOffset.Z);
	Pawn->SetActorLocation(GetActorTransform().TransformPosition(Clamped), false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* C = Pawn->GetController())
	{
		C->SetControlRotation(FRotator(0, GetActorRotation().Yaw + LocalYaw, 0));
	}
	LiftSound(this, TEXT("SFX_Elevator_Ding"), GetActorLocation() + FVector(0, 0, 220), 0.8f);
	AKamraHUD::ShowCaptionFor(this, FloorName(Floor));
	TWeakObjectPtr<AKamraLiftCar> Weak(this);
	FTimerHandle Open;
	GetWorldTimerManager().SetTimer(Open, FTimerDelegate::CreateWeakLambda(this, [Weak]()
	{
		if (!Weak.IsValid()) { return; }
		LiftSound(Weak.Get(), TEXT("SFX_Elevator_Doors"), Weak->GetActorLocation() + FVector(0, 0, 120), 0.8f);
		Weak->SetDoors(true);
	}), 0.9f, false);
}

#undef LOCTEXT_NAMESPACE
