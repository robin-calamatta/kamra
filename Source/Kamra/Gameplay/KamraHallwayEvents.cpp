// KAMRA — corridor events (see the header).

#include "Gameplay/KamraHallwayEvents.h"

#include "Components/PointLightComponent.h"
#include "Animation/AnimationAsset.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Gameplay/KamraAdventure.h"
#include "Gameplay/KamraFear.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Gameplay/KamraHorrorDirector.h"
#include "Gameplay/KamraNightmareFX.h"
#include "Interaction/KamraDoor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogKamraHallway, Log, All);

// ------------------------------------------------------------------ the figure

AKamraHallwayFigure::AKamraHallwayFigure()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetRootComponent());
	Body->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f)); // the kit faces +Y; the actor faces +X
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Tags.Add(TEXT("KamraFigurePlain")); // runs and stands like a person: no freezing or staring tricks
}

void AKamraHallwayFigure::Run(const FVector& Start, const FVector& End, float Speed)
{
	From = Start;
	To = End;
	RunSpeed = Speed;
	Travelled = 0.0f;
	SetActorLocationAndRotation(Start, FRotator(0.0f, (End - Start).Rotation().Yaw, 0.0f));
}

void AKamraHallwayFigure::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Travelled < 0.0f)
	{
		return;
	}
	const float Length = FVector::Dist(From, To);
	// A stumbling first step, then flat out.
	Travelled += DeltaSeconds * RunSpeed * FMath::Clamp(0.35f + Travelled / 120.0f, 0.35f, 1.0f);
	if (Travelled >= Length)
	{
		Destroy();
		return;
	}
	FVector At = FMath::Lerp(From, To, Travelled / FMath::Max(Length, 1.0f));
	if (bFly)
	{
		At.Z += FMath::Sin(Travelled * 0.05f + GetUniqueID()) * 18.0f; // a bat never flies straight
	}
	SetActorLocation(At);
}

// ------------------------------------------------------------------ the subsystem

namespace KamraHallway
{
	const FCollisionQueryParams& Query()
	{
		static FCollisionQueryParams Params(SCENE_QUERY_STAT(KamraHallway), false);
		return Params;
	}

	float Clear(UWorld* World, const FVector& From, const FVector& Dir, float Max, const AActor* Ignore)
	{
		FCollisionQueryParams Params = Query();
		Params.AddIgnoredActor(Ignore);
		FHitResult Hit;
		return World->LineTraceSingleByChannel(Hit, From, From + Dir * Max, ECC_Visibility, Params) ? Hit.Distance : Max;
	}
}

TArray<FName> UKamraHallwayEvents::FigureMeshes()
{
	// People who would be running through a hotel at night that is not a hotel any more.
	return { TEXT("SM_HollowGuest_A"), TEXT("SM_HollowGuest_B"), TEXT("SM_Waitress"), TEXT("SM_Bellman"), TEXT("SM_Charlotte"),
		TEXT("SM_Clown"), TEXT("SM_Nurse") };
}

bool UKamraHallwayEvents::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE) && Super::ShouldCreateSubsystem(Outer);
}

void UKamraHallwayEvents::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Only where the horror director runs (the hotel, the expeditions); never in a guest room's nightmare or on the title.
	bool bDirector = false;
	for (TActorIterator<AKamraHorrorDirector> It(&InWorld); It; ++It) { bDirector = true; break; }
	bActive = bDirector && !FString(FCommandLine::Get()).Contains(TEXT("KamraPhotoTour"));
	Random.GenerateNewSeed();
	Timer = 60.0f; // let the player find their feet
}

TStatId UKamraHallwayEvents::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UKamraHallwayEvents, STATGROUP_Tickables);
}

bool UKamraHallwayEvents::InCorridor(FVector& Eye, FVector& Ahead) const
{
	FRotator View;
	if (!FKamraNightmare::PlayerView(this, Eye, View))
	{
		return false;
	}
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn || AKamraHidingSpot::FindSpotOf(Pawn))
	{
		return false;
	}
	Ahead = FRotator(0.0f, View.Yaw, 0.0f).Vector();
	const FVector Side(-Ahead.Y, Ahead.X, 0.0f);
	UWorld* World = GetWorld();
	const float Forward = KamraHallway::Clear(World, Eye, Ahead, 3000.0f, Pawn);
	const float Left = KamraHallway::Clear(World, Eye, -Side, 600.0f, Pawn);
	const float Right = KamraHallway::Clear(World, Eye, Side, 600.0f, Pawn);
	return Forward > 1100.0f && Left + Right < 520.0f;
}

AKamraHallwayFigure* UKamraHallwayEvents::SpawnFigure(const FVector& At, float Yaw)
{
	const TArray<FName> Meshes = FigureMeshes();
	for (int32 Try = 0; Try < 6; ++Try)
	{
		if (UStaticMesh* Mesh = FKamraNightmare::KitMesh(*Meshes[Random.RandHelper(Meshes.Num())].ToString()))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AKamraHallwayFigure* Figure = GetWorld()->SpawnActor<AKamraHallwayFigure>(At, FRotator(0.0f, Yaw, 0.0f), Params);
			if (Figure)
			{
				Figure->Body->SetStaticMesh(Mesh);
				Figure->SetLifeSpan(20.0f); // whatever happens, it is gone soon
			}
			return Figure;
		}
	}
	return nullptr;
}

bool UKamraHallwayEvents::DoSprint(const FVector& Eye, const FVector& Ahead)
{
	// Two doors facing each other across the corridor, 6-16 m ahead: out of one, into the other.
	TArray<AKamraDoor*> Ahead2;
	for (TActorIterator<AKamraDoor> It(GetWorld()); It; ++It)
	{
		const FVector To = It->GetActorLocation() - Eye;
		const float Along = FVector::DotProduct(FVector(To.X, To.Y, 0.0f), Ahead);
		const float Across = FVector::CrossProduct(Ahead, FVector(To.X, To.Y, 0.0f)).Z;
		if (Along > 600.0f && Along < 1600.0f && FMath::Abs(Across) < 400.0f && FMath::Abs(To.Z) < 250.0f && !It->IsLocked())
		{
			Ahead2.Add(*It);
		}
	}
	for (AKamraDoor* A : Ahead2)
	{
		for (AKamraDoor* B : Ahead2)
		{
			if (A == B) { continue; }
			const FVector AB = B->GetActorLocation() - A->GetActorLocation();
			const float Along = FMath::Abs(FVector::DotProduct(FVector(AB.X, AB.Y, 0.0f), Ahead));
			if (Along < 120.0f && AB.Size2D() > 150.0f && AB.Size2D() < 600.0f)
			{
				const FVector Dir = FVector(AB.X, AB.Y, 0.0f).GetSafeNormal();
				const float FloorZ = Eye.Z - 165.0f;
				const FVector Start = FVector(A->GetActorLocation().X, A->GetActorLocation().Y, FloorZ) - Dir * 90.0f;
				const FVector End = FVector(B->GetActorLocation().X, B->GetActorLocation().Y, FloorZ) + Dir * 140.0f;
				A->SetOpen(true, nullptr, true);
				B->SetOpen(true, nullptr, true);
				if (AKamraHallwayFigure* Figure = SpawnFigure(Start, Dir.Rotation().Yaw))
				{
					Figure->Run(Start, End, 720.0f);
					// Bang, bang: both doors shut behind it.
					TWeakObjectPtr<AKamraDoor> WA(A), WB(B);
					FTimerHandle Shut;
					GetWorld()->GetTimerManager().SetTimer(Shut, FTimerDelegate::CreateWeakLambda(this, [WA, WB]()
					{
						if (WB.IsValid()) { WB->SetOpen(false, nullptr, false); }
						if (WA.IsValid()) { WA->SetOpen(false, nullptr, false); }
					}), 1.4f, false);
					AKamraFearDirector::Startle(this, 0.35f);
					UE_LOG(LogKamraHallway, Log, TEXT("Hallway: a figure runs across, door to door."));
					return true;
				}
			}
		}
	}
	return false;
}

bool UKamraHallwayEvents::DoUnderLight(const FVector& Eye, const FVector& Ahead)
{
	// A ceiling light ahead, in view, with floor under it: someone is standing there.
	for (TActorIterator<APointLight> It(GetWorld()); It; ++It)
	{
		UPointLightComponent* Light = Cast<UPointLightComponent>(It->GetLightComponent());
		if (!Light || !Light->IsVisible() || Light->Intensity <= 0.0f)
		{
			continue;
		}
		const FVector P = It->GetActorLocation();
		const FVector To = P - Eye;
		const float Along = FVector::DotProduct(FVector(To.X, To.Y, 0.0f), Ahead);
		const float Across = FMath::Abs(FVector::CrossProduct(Ahead, FVector(To.X, To.Y, 0.0f)).Z);
		if (Along < 700.0f || Along > 1800.0f || Across > 180.0f || To.Z < 0.0f || To.Z > 250.0f)
		{
			continue;
		}
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByChannel(Floor, P, P - FVector(0, 0, 500.0f), ECC_Visibility, KamraHallway::Query()))
		{
			continue;
		}
		const FVector Stand = Floor.ImpactPoint;
		if (!FKamraNightmare::PlayerSees(*It, Stand + FVector(0, 0, 120.0f), 0.8f, 2200.0f))
		{
			continue;
		}
		if (AKamraHallwayFigure* Figure = SpawnFigure(Stand, (Eye - Stand).Rotation().Yaw))
		{
			LightFigure = Figure;
			LightComponent = Light;
			LightStage = 1;
			LightSeen = 0.0f;
			LightClock = 0.0f;
			UE_LOG(LogKamraHallway, Log, TEXT("Hallway: someone under a light."));
			return true;
		}
	}
	return false;
}

void UKamraHallwayEvents::TickUnderLight(float DeltaSeconds)
{
	AKamraHallwayFigure* Figure = LightFigure.Get();
	UPointLightComponent* Light = LightComponent.Get();
	if (!Light || (LightStage == 1 && !Figure))
	{
		if (Light) { Light->SetVisibility(true); }
		LightStage = 0;
		return;
	}
	LightClock += DeltaSeconds;
	if (LightStage == 1)
	{
		// Wait until it has properly been seen, then the light fails.
		if (FKamraNightmare::PlayerSees(Figure, Figure->GetActorLocation() + FVector(0, 0, 120.0f), 0.85f, 2500.0f))
		{
			LightSeen += DeltaSeconds;
		}
		if (LightSeen > 1.3f || LightClock > 10.0f)
		{
			LightStage = 2;
			LightClock = 0.0f;
			Light->SetVisibility(false);
			if (USoundBase* Buzz = FKamraNightmare::Sound(TEXT("SFX_Light_Flicker")))
			{
				UGameplayStatics::PlaySoundAtLocation(this, Buzz, Light->GetComponentLocation(), 1.0f);
			}
			Figure->Destroy(); // gone in the dark
		}
	}
	else if (LightStage == 2)
	{
		// A stutter: on for a blink, off again, then back for good - and there is nobody.
		const bool bOn = (LightClock > 0.35f && LightClock < 0.45f) || LightClock > 0.9f;
		Light->SetVisibility(bOn);
		if (LightClock > 0.9f)
		{
			LightStage = 0;
			AKamraFearDirector::Startle(this, 0.25f);
		}
	}
}

bool UKamraHallwayEvents::DoDoorSlam(const FVector& Eye)
{
	TArray<AKamraDoor*> Far;
	for (TActorIterator<AKamraDoor> It(GetWorld()); It; ++It)
	{
		const float D = FVector::Dist(It->GetActorLocation(), Eye);
		if (D > 1400.0f && D < 4000.0f && !FKamraNightmare::PlayerSees(*It, It->GetActorLocation(), 0.5f, 5000.0f))
		{
			Far.Add(*It);
		}
	}
	if (Far.Num() == 0)
	{
		return false;
	}
	AKamraDoor* Door = Far[Random.RandHelper(Far.Num())];
	if (Door->IsOpen())
	{
		Door->SetOpen(false, nullptr, true);
	}
	if (USoundBase* Slam = FKamraNightmare::Sound(TEXT("SFX_Door_Slam_Distant")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Slam, Door->GetActorLocation(), 1.0f);
	}
	AKamraFearDirector::Startle(this, 0.2f);
	UE_LOG(LogKamraHallway, Log, TEXT("Hallway: a door slams far off."));
	return true;
}

bool UKamraHallwayEvents::DoLaughter(const FVector& Eye)
{
	// Behind a wall, off to one side, a room or two away.
	const float Yaw = Random.FRandRange(0.0f, 360.0f);
	const FVector At = Eye + FRotator(0.0f, Yaw, 0.0f).Vector() * Random.FRandRange(900.0f, 1800.0f);
	USoundBase* Laugh = FKamraNightmare::Sound(*FString::Printf(TEXT("SFX_Children_Laugh_%02d"), Random.RandRange(1, 3)));
	if (!Laugh)
	{
		return false;
	}
	UGameplayStatics::PlaySoundAtLocation(this, Laugh, At, 1.0f);
	UE_LOG(LogKamraHallway, Log, TEXT("Hallway: children laughing."));
	return true;
}

bool UKamraHallwayEvents::DoBats(const FVector& Eye, const FVector& Ahead)
{
	USkeletalMesh* BatMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Kamra/Meshes/Creatures4/SK_Bat.SK_Bat"));
	UAnimationAsset* Flap = LoadObject<UAnimationAsset>(nullptr, TEXT("/Game/Kamra/Meshes/Creatures4/SK_Bat_Anim.SK_Bat_Anim"));
	if (!BatMesh)
	{
		return false;
	}
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const float Room = KamraHallway::Clear(GetWorld(), Eye, Ahead, 1800.0f, Pawn);
	const float Ceiling = KamraHallway::Clear(GetWorld(), Eye, FVector::UpVector, 300.0f, Pawn);
	if (Room < 900.0f)
	{
		return false;
	}
	const FVector Side(-Ahead.Y, Ahead.X, 0.0f);
	const int32 Count = Random.RandRange(4, 7);
	for (int32 I = 0; I < Count; ++I)
	{
		const float Height = FMath::Min(Ceiling - 25.0f, Random.FRandRange(25.0f, 70.0f));
		const FVector Start = Eye + Ahead * (Room - 80.0f) + Side * Random.FRandRange(-90.0f, 90.0f) + FVector(0, 0, Height);
		const FVector End = Eye - Ahead * 700.0f + Side * Random.FRandRange(-120.0f, 120.0f) + FVector(0, 0, Height + Random.FRandRange(-10.0f, 30.0f));
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AKamraHallwayFigure* Carrier = GetWorld()->SpawnActor<AKamraHallwayFigure>(Start, FRotator::ZeroRotator, Params);
		if (!Carrier)
		{
			continue;
		}
		Carrier->Tags.Remove(TEXT("KamraFigurePlain"));
		Carrier->bFly = true;
		USkeletalMeshComponent* Bat = NewObject<USkeletalMeshComponent>(Carrier);
		Bat->SetSkeletalMeshAsset(BatMesh);
		Bat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bat->SetupAttachment(Carrier->GetRootComponent());
		Bat->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
		Bat->SetRelativeScale3D(FVector(Random.FRandRange(0.8f, 1.2f)));
		Bat->RegisterComponent();
		if (Flap)
		{
			Bat->PlayAnimation(Flap, true);
			Bat->SetPlayRate(Random.FRandRange(1.1f, 1.6f));
		}
		Carrier->SetLifeSpan(6.0f);
		Carrier->Run(Start, End, Random.FRandRange(850.0f, 1150.0f));
	}
	if (USoundBase* Wings = FKamraNightmare::Sound(TEXT("SFX_Bats_Flutter")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Wings, Eye + Ahead * 400.0f, 1.0f);
	}
	AKamraFearDirector::Startle(this, 0.3f);
	UE_LOG(LogKamraHallway, Log, TEXT("Hallway: bats."));
	return true;
}

bool UKamraHallwayEvents::Trigger(EKamraHallwayEvent Event)
{
	FVector Eye, Ahead;
	const bool bCorridor = InCorridor(Eye, Ahead);
	switch (Event)
	{
	case EKamraHallwayEvent::Sprint: return bCorridor && DoSprint(Eye, Ahead);
	case EKamraHallwayEvent::UnderLight: return bCorridor && LightStage == 0 && DoUnderLight(Eye, Ahead);
	case EKamraHallwayEvent::DoorSlam: return DoDoorSlam(Eye);
	case EKamraHallwayEvent::Bats: return bCorridor && DoBats(Eye, Ahead);
	default: return DoLaughter(Eye);
	}
}

void UKamraHallwayEvents::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (LightStage != 0)
	{
		TickUnderLight(DeltaSeconds);
		return;
	}
	if (AKamraAdventureState::Get(this))
	{
		return; // a guest room's nightmare has its own
	}
	Timer -= DeltaSeconds;
	if (Timer > 0.0f)
	{
		return;
	}
	FVector Eye, Ahead;
	const bool bCorridor = InCorridor(Eye, Ahead);
	// Visual events need a corridor; sounds can happen anywhere.
	const float Roll = Random.FRand();
	bool bDone = false;
	if (bCorridor && Roll < 0.35f) { bDone = DoSprint(Eye, Ahead) || DoUnderLight(Eye, Ahead); }
	else if (bCorridor && Roll < 0.65f) { bDone = DoUnderLight(Eye, Ahead) || DoSprint(Eye, Ahead); }
	else if (bCorridor && Roll < 0.75f) { bDone = DoBats(Eye, Ahead); }
	if (!bDone)
	{
		bDone = Random.FRand() < 0.5f ? (DoDoorSlam(Eye) || DoLaughter(Eye)) : (DoLaughter(Eye) || DoDoorSlam(Eye));
	}
	// Try again soon if nothing fitted; otherwise leave a proper gap.
	Timer = bDone ? Random.FRandRange(35.0f, 75.0f) : 4.0f;
}
