// KAMRA — the tower's second stairs, and things that come down the halls after you. See KamraHallStairs.h.

#include "Gameplay/KamraHallStairs.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/KamraFear.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Gameplay/KamraLiftCar.h"
#include "Gameplay/KamraNightmareFX.h"
#include "KamraGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UI/KamraHUD.h"
#include "UI/KamraMenu.h"

#define LOCTEXT_NAMESPACE "KamraHallStairs"

namespace KamraHallLocal
{
	AKamraHUD* HUD(const UObject* Context)
	{
		const APlayerController* PC = UGameplayStatics::GetPlayerController(Context, 0);
		return PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr;
	}

	void Play2D(const UObject* Context, const TCHAR* Name, float Volume, float Delay = 0.0f)
	{
		if (USoundBase* Sound = FKamraNightmare::Sound(Name))
		{
			if (Delay <= 0.0f) { UGameplayStatics::PlaySound2D(Context, Sound, Volume); return; }
			if (UWorld* World = Context ? Context->GetWorld() : nullptr)
			{
				TWeakObjectPtr<const UObject> Weak(Context);
				FTimerHandle H;
				World->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Weak, Sound, Volume]()
				{
					if (Weak.IsValid()) { UGameplayStatics::PlaySound2D(Weak.Get(), Sound, Volume); }
				}), Delay, false);
			}
		}
	}

	FText FloorWords(int32 Storey)
	{
		switch (Storey)
		{
		case 0: return LOCTEXT("F0", "the ground floor");
		case 1: return LOCTEXT("F1", "the first floor");
		case 2: return LOCTEXT("F2", "the second floor");
		default: return LOCTEXT("F3", "the third floor");
		}
	}

	bool IsGameWorld(const UWorld* World)
	{
		return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
	}
}

// ------------------------------------------------------------------ the stair door

AKamraFlightDoor::AKamraFlightDoor()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	Volume->SetBoxExtent(FVector(25.0f, 55.0f, 105.0f));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	SetRootComponent(Volume);
}

void AKamraFlightDoor::PlaceFor(AActor* LiftCar, int32 Storey)
{
	UWorld* World = LiftCar ? LiftCar->GetWorld() : nullptr;
	if (!KamraHallLocal::IsGameWorld(World) || Find(LiftCar, Storey))
	{
		return;
	}
	// The tower is laid out from its lift (KamraTower: the lift at 4000, 2650; the spine hall runs north from 0, 500).
	const FVector Car = LiftCar->GetActorLocation();
	const FVector Origin(Car.X - 4000.0f, Car.Y - 2650.0f, Car.Z);
	TArray<AActor*> Doors;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetClass()->GetName().Contains(TEXT("Door")) && FMath::Abs(It->GetActorLocation().Z - Car.Z) < 300.0f)
		{
			Doors.Add(*It);
		}
	}
	FCollisionQueryParams Params(TEXT("KamraFlightDoor"), false);
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(LiftCar, 0)) { Params.AddIgnoredActor(Pawn); }
	// Along the spine's walls, from its far (south) end: the first stretch of bare wall with no door near it.
	for (float Along = 600.0f; Along <= 1400.0f; Along += 40.0f)
	{
		for (const float Side : { -1.0f, 1.0f })
		{
			const FVector Centre = Origin + FVector(0.0f, Along, 120.0f);
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, Centre, Centre + FVector(Side * 260.0f, 0, 0), ECC_Visibility, Params)
				|| Hit.Distance < 110.0f || Hit.Distance > 190.0f)
			{
				continue; // no wall where the hall's wall should be (or something in the way)
			}
			const FVector Wall(Hit.ImpactPoint.X, Hit.ImpactPoint.Y, Car.Z);
			bool bClear = true;
			for (const AActor* D : Doors)
			{
				if (FVector::Dist2D(D->GetActorLocation(), Wall) < 150.0f) { bClear = false; break; }
			}
			if (!bClear)
			{
				continue;
			}
			const float Yaw = Side < 0.0f ? 0.0f : 180.0f; // facing back into the hall
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AKamraFlightDoor* Door = World->SpawnActor<AKamraFlightDoor>(Wall + FVector(0, 0, 105.0f), FRotator(0, Yaw, 0), Spawn);
			if (!Door)
			{
				return;
			}
			Door->Storey = Storey;
			const FVector In = FRotator(0, Yaw, 0).Vector();
			Door->ExitPoint = Wall + In * 95.0f + FVector(0, 0, 100.0f);
			Door->ExitYaw = Yaw;
			// The door itself: a dark panelled leaf, a brass handle, and a lit sign over it.
			using N = FKamraNightmare;
			UStaticMesh* Cube = N::Shape(TEXT("Cube"));
			UStaticMesh* Sphere = N::Shape(TEXT("Sphere"));
			USceneComponent* Root = Door->GetRootComponent();
			UMaterialInterface* Wood = N::Mat(TEXT("MI_Wood_WalnutDark")) ? N::Mat(TEXT("MI_Wood_WalnutDark")) : N::Mat(TEXT("MI_Canvas_Dark"));
			N::Part(Door, Root, Cube, Wood, FVector(2.0f, 0, 0), FVector(0.04f, 0.98f, 2.08f));
			N::Part(Door, Root, Cube, N::Mat(TEXT("MI_Gilt")) ? N::Mat(TEXT("MI_Gilt")) : N::Mat(TEXT("MI_Brass")), FVector(3.0f, 0, 0), FVector(0.02f, 1.06f, 2.14f)); // the frame
			N::Part(Door, Root, Cube, Wood, FVector(4.5f, 0, 0), FVector(0.04f, 0.98f, 2.08f));
			N::Part(Door, Root, Sphere, N::Mat(TEXT("MI_Brass")), FVector(8.0f, 38.0f, -8.0f), FVector(0.06f));
			N::Part(Door, Root, Cube, N::Mat(TEXT("MI_Emissive_Bulb")), FVector(4.0f, 0, 133.0f), FVector(0.03f, 0.5f, 0.14f));
			UTextRenderComponent* Sign = NewObject<UTextRenderComponent>(Door);
			Sign->SetupAttachment(Root);
			Sign->SetRelativeLocation(FVector(6.5f, 0, 127.0f));
			Sign->SetHorizontalAlignment(EHTA_Center);
			Sign->SetVerticalAlignment(EVRTA_TextCenter);
			Sign->SetWorldSize(9.0f);
			Sign->SetTextRenderColor(FColor(40, 12, 8));
			Sign->SetText(LOCTEXT("StairsSign", "STAIRS"));
			Sign->RegisterComponent();
			Door->AddInstanceComponent(Sign);
			UE_LOG(LogTemp, Log, TEXT("KamraFlightDoor: storey %d at %s"), Storey, *Wall.ToString());
			return;
		}
	}
	UE_LOG(LogTemp, Warning, TEXT("KamraFlightDoor: no bare wall for the stairs on storey %d"), Storey);
}

AKamraFlightDoor* AKamraFlightDoor::Find(const UObject* WorldContext, int32 InStorey)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) { return nullptr; }
	for (TActorIterator<AKamraFlightDoor> It(World); It; ++It)
	{
		if (It->Storey == InStorey) { return *It; }
	}
	return nullptr;
}

FText AKamraFlightDoor::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return LOCTEXT("TakeStairs", "Take the stairs");
}

void AKamraFlightDoor::Interact_Implementation(AActor* Interactor)
{
	AKamraHUD* HUD = KamraHallLocal::HUD(this);
	if (!HUD) { return; }
	FKamraMenuPage Page;
	Page.Title = LOCTEXT("StairsTitle", "THE STAIRS");
	Page.Body = LOCTEXT("StairsBody", "A narrow stairwell, cold, with a bare bulb on each landing. The handrail is sticky.");
	TWeakObjectPtr<AKamraFlightDoor> Weak(this);
	for (const int32 To : { Storey + 1, Storey - 1 })
	{
		if (!Find(this, To)) { continue; }
		FKamraMenuItem Item;
		Item.Label = FText::Format(To > Storey ? LOCTEXT("Up", "Up to {0}") : LOCTEXT("Down", "Down to {0}"), KamraHallLocal::FloorWords(To));
		Item.OnConfirm = [Weak, To]()
		{
			if (!Weak.IsValid()) { return; }
			if (AKamraHUD* H = KamraHallLocal::HUD(Weak.Get())) { H->CloseMenu(); }
			Weak->Climb(To);
		};
		Page.Items.Add(Item);
	}
	FKamraMenuItem Back;
	Back.Label = LOCTEXT("StayHere", "Stay on this floor");
	Back.OnConfirm = [Weak]() { if (Weak.IsValid()) { if (AKamraHUD* H = KamraHallLocal::HUD(Weak.Get())) { H->CloseMenu(); } } };
	Page.Items.Add(Back);
	HUD->OpenMenu(Page);
}

void AKamraFlightDoor::Climb(int32 ToStorey)
{
	AKamraFlightDoor* Dest = Find(this, ToStorey);
	if (!Dest) { return; }
	KamraHallLocal::Play2D(this, TEXT("SFX_Door_Open"), 0.8f);
	for (int32 Step = 0; Step < 6; ++Step)
	{
		const TCHAR* Steps[] = { TEXT("SFX_Footstep_Wood_01"), TEXT("SFX_Footstep_Wood_02"), TEXT("SFX_Footstep_Wood_03"), TEXT("SFX_Footstep_Wood_04") };
		KamraHallLocal::Play2D(this, Steps[Step % 4], 0.55f, 0.45f + Step * 0.32f);
	}
	KamraHallLocal::Play2D(this, TEXT("SFX_Door_Close"), 0.7f, 2.5f);
	if (AKamraHUD* H = KamraHallLocal::HUD(this)) { H->FadeTo(1.0f, 0.35f); }
	TWeakObjectPtr<AKamraFlightDoor> WeakDest(Dest);
	const bool bUp = ToStorey > Storey;
	FTimerHandle Through;
	GetWorldTimerManager().SetTimer(Through, FTimerDelegate::CreateWeakLambda(this, [this, WeakDest, bUp, ToStorey]()
	{
		APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
		if (!P || !WeakDest.IsValid()) { return; }
		P->SetActorLocation(WeakDest->ExitPoint, false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* C = P->GetController()) { C->SetControlRotation(FRotator(0, WeakDest->ExitYaw, 0)); }
		AKamraHUD::ShowCaptionFor(this, FText::Format(bUp ? LOCTEXT("ClimbedUp", "One flight up: {0}.") : LOCTEXT("ClimbedDown", "One flight down: {0}."), KamraHallLocal::FloorWords(ToStorey)));
	}), 0.45f, false);
	FTimerHandle Light;
	GetWorldTimerManager().SetTimer(Light, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (AKamraHUD* H = KamraHallLocal::HUD(this)) { H->FadeTo(0.0f, 0.6f); }
	}), 2.6f, false);
}

// ------------------------------------------------------------------ the chaser

AKamraHallChaser::AKamraHallChaser()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetRootComponent());
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Breath = CreateDefaultSubobject<UAudioComponent>(TEXT("Breath"));
	Breath->SetupAttachment(GetRootComponent());
	Breath->SetRelativeLocation(FVector(0, 0, 160.0f));
	Breath->bAutoActivate = false;
	Tags.Add(TEXT("KamraHunter")); // the figure system gives it a body before anything else
}

void AKamraHallChaser::Begin(FName FigureMesh)
{
	if (UStaticMesh* Mesh = FKamraNightmare::KitMesh(*FigureMesh.ToString()))
	{
		Body->SetStaticMesh(Mesh);
	}
	if (USoundBase* Loop = FKamraNightmare::Sound(TEXT("SFX_Creature_Breath_Loop")))
	{
		Breath->SetSound(Loop);
		Breath->SetVolumeMultiplier(0.8f);
		Breath->Play();
	}
}

void AKamraHallChaser::GiveUp(bool bVanish)
{
	if (bDone) { return; }
	bDone = true;
	if (Breath) { Breath->FadeOut(1.5f, 0.0f); }
	SetActorHiddenInGame(true);
	SetLifeSpan(bVanish ? 2.0f : 4.0f);
}

void AKamraHallChaser::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDone) { return; }
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn) { return; }
	Age += DeltaSeconds;
	const FVector At = GetActorLocation();
	const FVector Target = Pawn->GetActorLocation();
	const FVector ToPlayer(Target.X - At.X, Target.Y - At.Y, 0.0f);
	const float Dist = ToPlayer.Size();

	// Gone up or down a floor, hidden, out of sight for a while, or simply outrun: it gives up.
	const bool bInHiding = AKamraHidingSpot::FindSpotOf(Pawn) != nullptr;
	FCollisionQueryParams Params(TEXT("KamraHallChaser"), false);
	Params.AddIgnoredActor(this);
	Params.AddIgnoredActor(Pawn);
	const bool bSees = !GetWorld()->LineTraceTestByChannel(At + FVector(0, 0, 150), Target + FVector(0, 0, 40), ECC_Visibility, Params);
	LostFor = (bInHiding || !bSees) ? LostFor + DeltaSeconds : 0.0f;
	if (FMath::Abs(Target.Z - 90.0f - At.Z) > 220.0f || LostFor > 4.0f || Age > 45.0f || Dist > 4000.0f)
	{
		GiveUp(true);
		return;
	}

	// Caught.
	if (Dist < 85.0f && !bInHiding)
	{
		bDone = true;
		if (Breath) { Breath->Stop(); }
		if (AKamraGameMode* Mode = Cast<AKamraGameMode>(UGameplayStatics::GetGameMode(this)))
		{
			Mode->HandlePlayerCaught(this);
		}
		return;
	}

	// A walk for the first moments (time to run), then faster and faster.
	const float Ramp = FMath::SmoothStep(0.0f, 1.0f, (Age - 1.5f) / RampSeconds);
	const float Speed = FMath::Lerp(StartSpeed, TopSpeed, Ramp);
	const FVector Dir = ToPlayer.GetSafeNormal();
	FVector Step = Dir * FMath::Min(Speed * DeltaSeconds, Dist);
	FHitResult Hit;
	const FCollisionShape Shape = FCollisionShape::MakeSphere(32.0f);
	const FVector Chest(0, 0, 100.0f);
	if (GetWorld()->SweepSingleByChannel(Hit, At + Chest, At + Step + Chest, FQuat::Identity, ECC_WorldStatic, Shape, Params))
	{
		// Slide along whatever it met (a corner, a trolley).
		const FVector Slide = FVector::VectorPlaneProject(Step, Hit.ImpactNormal.GetSafeNormal2D());
		FHitResult Again;
		Step = GetWorld()->SweepSingleByChannel(Again, At + Chest, At + Slide + Chest, FQuat::Identity, ECC_WorldStatic, Shape, Params) ? FVector::ZeroVector : Slide;
		BlockedFor = Step.IsNearlyZero() ? BlockedFor + DeltaSeconds : 0.0f;
		if (BlockedFor > 2.5f)
		{
			GiveUp(true);
			return;
		}
	}
	SetActorLocationAndRotation(At + Step, FRotator(0, Dir.Rotation().Yaw, 0));

	// Footsteps that quicken with it.
	NextStep -= DeltaSeconds;
	if (NextStep <= 0.0f && !Step.IsNearlyZero())
	{
		static const TCHAR* Steps[] = { TEXT("SFX_Creature_Step_01"), TEXT("SFX_Creature_Step_02"), TEXT("SFX_Creature_Step_03") };
		if (USoundBase* S = FKamraNightmare::Sound(Steps[FMath::RandRange(0, 2)]))
		{
			UGameplayStatics::PlaySoundAtLocation(this, S, At, 0.5f + 0.5f * Ramp);
		}
		NextStep = FMath::Lerp(0.62f, 0.26f, Ramp);
	}
}

// ------------------------------------------------------------------ when it happens

bool UKamraHallChases::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && KamraHallLocal::IsGameWorld(World);
}

void UKamraHallChases::Tick(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!KamraHallLocal::IsGameWorld(World) || !Cast<AKamraGameMode>(World->GetAuthGameMode()))
	{
		return;
	}
	if (Wait < 0.0f)
	{
		Wait = FMath::FRandRange(Interval.X, Interval.Y) * 0.5f; // the first one comes sooner
	}
	Wait -= DeltaSeconds;
	if (Wait > 0.0f || Active.IsValid())
	{
		return;
	}
	Wait = TryStart() ? FMath::FRandRange(Interval.X, Interval.Y) : 20.0f;
}

bool UKamraHallChases::TryStart()
{
	UWorld* World = GetWorld();
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
	if (!Player || AKamraHidingSpot::FindSpotOf(Player))
	{
		return false;
	}
	// Only in the hotel's halls (where there is a lift), and not while something else already hunts you up close.
	if (!TActorIterator<AKamraLiftCar>(World))
	{
		return false;
	}
	if (const AKamraHUD* H = KamraHallLocal::HUD(Player)) { if (H->Menu.IsOpen()) { return false; } }
	// A long hall behind you: something steps out of it, far enough back to give you a start.
	const FVector Eye = Player->GetActorLocation() + FVector(0, 0, 60.0f);
	const FVector Back = -FRotator(0, Player->GetControlRotation().Yaw, 0).Vector();
	FCollisionQueryParams Params(TEXT("KamraHallChaseStart"), false);
	Params.AddIgnoredActor(Player);
	FHitResult Hit;
	const float Reach = World->LineTraceSingleByChannel(Hit, Eye, Eye + Back * 2600.0f, ECC_Visibility, Params) ? Hit.Distance : 2600.0f;
	if (Reach < 1000.0f)
	{
		return false;
	}
	const float Out = FMath::Min(Reach - 120.0f, 1500.0f);
	FVector Spot = Eye + Back * Out;
	FHitResult Floor;
	if (!World->LineTraceSingleByChannel(Floor, Spot, Spot - FVector(0, 0, 400.0f), ECC_Visibility, Params))
	{
		return false;
	}
	Spot = Floor.ImpactPoint;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKamraHallChaser* Chaser = World->SpawnActor<AKamraHallChaser>(Spot, FRotator(0, (-Back).Rotation().Yaw, 0), Spawn);
	if (!Chaser)
	{
		return false;
	}
	static const TCHAR* Who[] = { TEXT("SM_HollowGuest_A"), TEXT("SM_HollowGuest_B"), TEXT("SM_BathGhost"), TEXT("SM_Clown"), TEXT("SM_Nurse") };
	Chaser->Begin(Who[FMath::RandRange(0, UE_ARRAY_COUNT(Who) - 1)]);
	Active = Chaser;
	if (USoundBase* Cue = FKamraNightmare::Sound(TEXT("SFX_Creature_Screech")))
	{
		UGameplayStatics::PlaySoundAtLocation(World, Cue, Spot + FVector(0, 0, 150.0f), 0.55f);
	}
	AKamraFearDirector::Startle(World, 0.3f);
	AKamraHUD::ShowCaptionFor(World, LOCTEXT("ChaseStart", "Behind you, down the hall, a door. Footsteps. Slow ones."));
	UE_LOG(LogTemp, Log, TEXT("KamraHallChases: a chaser %.0f cm behind the player"), Out);
	return true;
}

#undef LOCTEXT_NAMESPACE
