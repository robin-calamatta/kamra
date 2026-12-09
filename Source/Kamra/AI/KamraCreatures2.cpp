// KAMRA — the Choir, the Drowned, the Familiar, and flooded-room water.

#include "AI/KamraCreatures2.h"

#include "Game/KamraStory.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Gameplay/KamraNoiseSubsystem.h"
#include "KamraCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "UI/KamraHUD.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "Kamra"

namespace
{
	template <typename T>
	T* LoadNamed(const TCHAR* Folder, const TCHAR* Name)
	{
		const FString Package = FString::Printf(TEXT("%s/%s"), Folder, Name);
		if (!FPackageName::DoesPackageExist(Package))
		{
			return nullptr;
		}
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name));
	}

	UStaticMesh* CreatureMesh(const TCHAR* Name)
	{
		for (const TCHAR* Folder : { TEXT("/Game/Kamra/Meshes/Creatures3"), TEXT("/Game/Kamra/Meshes/Creatures2"), TEXT("/Game/Kamra/Meshes/Characters"), TEXT("/Game/Kamra/Meshes/Creature") })
		{
			if (UStaticMesh* Mesh = LoadNamed<UStaticMesh>(Folder, Name))
			{
				return Mesh;
			}
		}
		return nullptr;
	}

	void Play(const UObject* Context, const TCHAR* Name, const FVector& At, float Volume = 1.0f)
	{
		if (USoundBase* Sound = FKamraSense::Sound(Name))
		{
			UGameplayStatics::PlaySoundAtLocation(Context, Sound, At, Volume);
		}
	}
}

// ------------------------------------------------------------------ Senses

USoundBase* FKamraSense::Sound(const TCHAR* Name)
{
	return LoadNamed<USoundBase>(TEXT("/Game/Kamra/Audio/SFX"), Name);
}

bool FKamraSense::PlayerSees(const UObject* Context, const FVector& Point, float HalfAngleDeg, const AActor* Ignore)
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(Context, 0);
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!PC || !Pawn || AKamraHidingSpot::FindSpotOf(Pawn))
	{
		return false;
	}
	FVector Eye;
	FRotator View;
	PC->GetPlayerViewPoint(Eye, View);
	if (FVector::DotProduct(View.Vector(), (Point - Eye).GetSafeNormal()) < FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg)))
	{
		return false;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(TEXT("KamraSees"), false, Pawn);
	if (Ignore)
	{
		Params.AddIgnoredActor(Ignore);
	}
	return !Context->GetWorld()->LineTraceSingleByChannel(Hit, Eye, Point, ECC_Visibility, Params);
}

// ------------------------------------------------------------------ The Choir

AKamraChoir::AKamraChoir()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(30.0f, 100.0f);
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->MaxWalkSpeed = 110.0f;
	bUseControllerRotationYaw = false;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->SetStaticMesh(Cylinder.Get());
	Body->SetRelativeScale3D(FVector(0.3f, 0.3f, 2.3f)); // greybox: a too-tall pale column
	Body->SetRelativeLocation(FVector(0, 0, 15));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Breath = CreateDefaultSubobject<UAudioComponent>(TEXT("Breath"));
	Breath->SetupAttachment(GetCapsuleComponent());
	Breath->bAutoActivate = false;
	Breath->bOverrideAttenuation = true;
	Breath->AttenuationOverrides.bAttenuate = true;
	Breath->AttenuationOverrides.bSpatialize = true;
	Breath->AttenuationOverrides.AttenuationShapeExtents = FVector(60, 0, 0);
	Breath->AttenuationOverrides.FalloffDistance = 450.0f;
}

FName AKamraChoir::MimicName(int32 Index)
{
	static const TCHAR* Mimics[] = { TEXT("SFX_Knock_Distant_01"), TEXT("SFX_Desk_Bell"), TEXT("SFX_Nursery_MusicBox"), TEXT("SFX_Familiar_Footsteps"), TEXT("SFX_Door_Open"), TEXT("SFX_Knock_Distant_03") };
	return Mimics[((Index % 6) + 6) % 6];
}

void AKamraChoir::BeginPlay()
{
	Super::BeginPlay();
	Random.Initialize(GetUniqueID());
	UStaticMesh* Model = CreatureMesh(TEXT("SM_Waitress")); // the story's Waitress (falls back to the Choir art)
	if (!Model)
	{
		Model = CreatureMesh(TEXT("SM_Choir"));
	}
	if (Model)
	{
		Body->SetStaticMesh(Model);
		Body->SetRelativeScale3D(FVector::OneVector);
		Body->SetRelativeRotation(FRotator(0, -90, 0));
		Body->SetRelativeLocation(FVector(0, 0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	}
	else if (UMaterialInterface* Pale = LoadNamed<UMaterialInterface>(TEXT("/Game/Kamra/Materials/Surfaces"), TEXT("MI_Linen_Ivory")))
	{
		Body->SetMaterial(0, Pale);
	}
	if (USoundBase* Loop = FKamraSense::Sound(TEXT("SFX_Choir_Breath_Loop")))
	{
		Breath->SetSound(Loop);
		Breath->Play();
	}
	NextLure = Random.FRandRange(LureInterval.X * 0.5f, LureInterval.Y * 0.5f);
}

void AKamraChoir::Wander()
{
	Path.Reset();
	PathIndex = 0;
	const TSet<int32> Open = { 0 };
	if (Graph.Num() == 0)
	{
		return;
	}
	const int32 Start = Graph.FindNearest(GetActorLocation(), Open);
	const int32 Goal = Random.RandRange(0, Graph.Num() - 1);
	for (const int32 Node : Graph.FindPath(Start, Goal, Open))
	{
		Path.Add(Graph.Points[Node].Location);
	}
}

void AKamraChoir::Lure(APawn* Pawn)
{
	// Sound like something worth investigating, from where the Choir actually is (so following the sound finds it).
	const FName Name = MimicName(LureCount++);
	Play(this, *Name.ToString(), GetActorLocation() + FVector(0, 0, 60), 1.0f);
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), 600.0f, this, TEXT("Lure"));
	// The Waitress: she always sounds like someone you would go to.
	const int32 Stage = FKamraStory::Stage(this);
	AKamraHUD::ShowCaptionFor(this, Stage >= 2 && (LureCount % 2 == 0)
		? (LureCount % 4 == 0 ? LOCTEXT("ChoirEvelyn", "Evelyn, from the next room: \"Daniel? Table for two. You promised.\"") : LOCTEXT("ChoirChild", "a child, very close: \"It's cold, Danny.\""))
		: LOCTEXT("ChoirLure", "someone whispers your name, from another room"));
}

void AKamraChoir::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!bActive || bCaught || !Pawn)
	{
		return;
	}
	Timer += DeltaSeconds;
	const float Distance = FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation());
	bool bPlayerHidden = AKamraHidingSpot::FindSpotOf(Pawn) != nullptr;
	// Dark and out of its line of sight is hidden too: torch off, round a corner or behind something, and it loses you.
	if (!bPlayerHidden && State != EState::Slip)
	{
		const AKamraCharacter* Player = Cast<AKamraCharacter>(Pawn);
		const bool bDark = Player && !Player->IsFlashlightOn();
		FCollisionQueryParams Sight(TEXT("ChoirSight"), false, this);
		Sight.AddIgnoredActor(Pawn);
		FHitResult Hit;
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation() + FVector(0, 0, 150.0f), Pawn->GetActorLocation() + FVector(0, 0, 60.0f), ECC_Visibility, Sight);
		bPlayerHidden = (bBlocked && Distance > TouchRange) || (bDark && Distance > 450.0f && State == EState::Drift);
	}

	switch (State)
	{
	case EState::Drift:
		NextLure -= DeltaSeconds;
		if (NextLure <= 0.0f)
		{
			Lure(Pawn);
			NextLure = Random.FRandRange(LureInterval.X, LureInterval.Y);
		}
		if (!Path.IsValidIndex(PathIndex))
		{
			Wander();
		}
		else if (FVector::Dist2D(Path[PathIndex], GetActorLocation()) < 70.0f)
		{
			++PathIndex;
		}
		else
		{
			GetCharacterMovement()->MaxWalkSpeed = 110.0f;
			AddMovementInput((Path[PathIndex] - GetActorLocation()).GetSafeNormal2D());
		}
		if (!bPlayerHidden && Distance < RevealRange)
		{
			State = EState::Turning;
			Timer = 0.0f;
			Play(this, TEXT("SFX_Choir_Reveal"), GetActorLocation() + FVector(0, 0, 150));
			GetCharacterMovement()->StopMovementImmediately();
		}
		break;
	case EState::Turning:
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), (Pawn->GetActorLocation() - GetActorLocation()).Rotation(), DeltaSeconds, 3.0f));
		if (Timer > 1.3f)
		{
			State = EState::Lunge;
			Timer = 0.0f;
			Play(this, TEXT("SFX_Choir_Lunge"), GetActorLocation() + FVector(0, 0, 120));
		}
		break;
	case EState::Lunge:
		GetCharacterMovement()->MaxWalkSpeed = LungeSpeed;
		AddMovementInput((Pawn->GetActorLocation() - GetActorLocation()).GetSafeNormal2D());
		if (!bPlayerHidden && Distance < TouchRange)
		{
			bCaught = true;
			GetCharacterMovement()->StopMovementImmediately();
			OnCaughtPlayer.Broadcast(Pawn);
		}
		else if (Timer > 3.0f || bPlayerHidden || Distance > 900.0f)
		{
			State = EState::Slip; // lost you
			Timer = 0.0f;
		}
		break;
	case EState::Slip:
		// Slip away to the far side of the rooms and start luring again.
		if (Graph.Num() > 0)
		{
			int32 Far = 0;
			for (int32 Index = 1; Index < Graph.Num(); ++Index)
			{
				if (FVector::DistSquared(Graph.Points[Index].Location, Pawn->GetActorLocation()) > FVector::DistSquared(Graph.Points[Far].Location, Pawn->GetActorLocation()))
				{
					Far = Index;
				}
			}
			if (!FKamraSense::PlayerSees(this, GetActorLocation() + FVector(0, 0, 80), 55.0f, this))
			{
				SetActorLocation(Graph.Points[Far].Location + FVector(0, 0, 102), false, nullptr, ETeleportType::TeleportPhysics);
				State = EState::Drift;
				Path.Reset();
				NextLure = Random.FRandRange(LureInterval.X, LureInterval.Y);
			}
		}
		break;
	}
}

// ------------------------------------------------------------------ Water

AKamraWaterVolume::AKamraWaterVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	Box->SetCollisionProfileName(TEXT("Trigger"));
	Box->SetGenerateOverlapEvents(true);
	Box->OnComponentBeginOverlap.AddDynamic(this, &AKamraWaterVolume::HandleBegin);
	Box->OnComponentEndOverlap.AddDynamic(this, &AKamraWaterVolume::HandleEnd);
}

AKamraWaterVolume* AKamraWaterVolume::FindWaterAt(const AActor* Actor)
{
	if (!Actor || !Actor->GetWorld())
	{
		return nullptr;
	}
	for (TActorIterator<AKamraWaterVolume> It(Actor->GetWorld()); It; ++It)
	{
		if (It->Box->IsOverlappingActor(Actor) || It->GetComponentsBoundingBox().IsInsideOrOn(Actor->GetActorLocation() - FVector(0, 0, 60)))
		{
			return *It;
		}
	}
	return nullptr;
}

void AKamraWaterVolume::HandleBegin(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 Body, bool bSweep, const FHitResult& Hit)
{
	if (AKamraCharacter* Character = Cast<AKamraCharacter>(Other))
	{
		Character->SetWading(true);
	}
}

void AKamraWaterVolume::HandleEnd(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 Body)
{
	if (AKamraCharacter* Character = Cast<AKamraCharacter>(Other))
	{
		Character->SetWading(FindWaterAt(Character) != nullptr && FindWaterAt(Character) != this);
	}
}

// ------------------------------------------------------------------ The Drowned

AKamraDrowned::AKamraDrowned()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetStaticMesh(Cylinder.Get());
	Body->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.9f)); // greybox: an arm out of the water
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetVisibility(false);
}

float AKamraDrowned::Disturbance(float Speed)
{
	if (Speed < 20.0f)
	{
		return 0.25f; // standing still in the water still counts, slowly
	}
	return Speed > 330.0f ? 3.0f : 1.0f;
}

void AKamraDrowned::Submerge()
{
	Body->SetVisibility(false);
	SurfaceTimer = -1.0f;
	Disturbed = 0.0f;
	Cooldown = 8.0f;
	bWarned = false;
}

void AKamraDrowned::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!bActive || bCaught || !Pawn)
	{
		return;
	}
	Cooldown = FMath::Max(0.0f, Cooldown - DeltaSeconds);
	const AKamraWaterVolume* Water = AKamraWaterVolume::FindWaterAt(Pawn);

	if (SurfaceTimer >= 0.0f)
	{
		SurfaceTimer += DeltaSeconds;
		// The hand rises slowly out of the water.
		const float Rise = FMath::Clamp(SurfaceTimer / (GrabDelay * 0.7f), 0.0f, 1.0f);
		Body->SetRelativeLocation(FVector(0, 0, FMath::Lerp(-60.0f, 0.0f, FMath::InterpEaseOut(0.0f, 1.0f, Rise, 2.0f))));
		if (SurfaceTimer >= GrabDelay)
		{
			if (Water && FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation()) < GrabRange)
			{
				bCaught = true;
				// Now all of it: up out of the water beside you, facing you.
				UStaticMesh* Whole = CreatureMesh(TEXT("SM_Crawler"));
				if (!Whole)
				{
					Whole = CreatureMesh(TEXT("SM_Drowned"));
				}
				if (Whole)
				{
					Body->SetStaticMesh(Whole);
					Body->SetRelativeLocation(FVector::ZeroVector);
					Body->SetRelativeScale3D(FVector::OneVector);
					const FVector ToPlayer = Pawn->GetActorLocation() - GetActorLocation();
					SetActorRotation(FRotator(0, ToPlayer.Rotation().Yaw, 0));
				}
				Play(this, TEXT("SFX_Drowned_Grab"), GetActorLocation(), 1.0f);
				OnCaughtPlayer.Broadcast(Pawn);
			}
			else
			{
				Submerge();
			}
		}
		return;
	}
	if (!Water || Cooldown > 0.0f)
	{
		Disturbed = FMath::Max(0.0f, Disturbed - DeltaSeconds);
		bWarned = bWarned && Disturbed > Patience * 0.3f;
		return;
	}
	Disturbed += Disturbance(Pawn->GetVelocity().Size2D()) * DeltaSeconds;
	if (!bWarned && Disturbed >= Patience * 0.6f)
	{
		// A warning you can learn from: something shifts in the water a few metres off.
		bWarned = true;
		const FVector Off = Pawn->GetActorLocation() + Pawn->GetActorRightVector() * -260.0f + Pawn->GetActorForwardVector() * 120.0f;
		Play(this, TEXT("SFX_Water_Wade_02"), FVector(Off.X, Off.Y, 20.0f), 0.6f);
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("Moves", "something moves under the water"));
	}
	if (Disturbed >= Patience)
	{
		// Surface just behind and beside the player.
		const FVector Behind = -Pawn->GetActorForwardVector() * 110.0f + Pawn->GetActorRightVector() * 70.0f;
		SetActorLocation(FVector(Pawn->GetActorLocation().X, Pawn->GetActorLocation().Y, 0.0f) + FVector(Behind.X, Behind.Y, 0.0f));
		if (UStaticMesh* Hand = CreatureMesh(TEXT("SM_Drowned_Hand")))
		{
			Body->SetStaticMesh(Hand);
			Body->SetRelativeScale3D(FVector::OneVector);
		}
		Body->SetVisibility(true);
		SurfaceTimer = 0.0f;
		Play(this, TEXT("SFX_Drowned_Surface"), GetActorLocation(), 1.0f);
		AKamraHUD::ShowCaptionFor(this, LOCTEXT("Surface", "something breaks the water behind you"));
	}
}

// ------------------------------------------------------------------ The Familiar

AKamraFamiliar::AKamraFamiliar()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetStaticMesh(Cylinder.Get());
	Body->SetRelativeScale3D(FVector(0.4f, 0.3f, 1.75f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKamraFamiliar::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Model = CreatureMesh(TEXT("SM_Familiar")))
	{
		Body->SetStaticMesh(Model);
		Body->SetRelativeScale3D(FVector::OneVector);
	}
	else if (UMaterialInterface* Coat = LoadNamed<UMaterialInterface>(TEXT("/Game/Kamra/Materials/Surfaces"), TEXT("MI_Plastic_Black")))
	{
		Body->SetMaterial(0, Coat);
	}
}

void AKamraFamiliar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bSeen)
	{
		if (FKamraSense::PlayerSees(this, GetActorLocation() + FVector(0, 0, 120), 40.0f, this))
		{
			bSeen = true;
			Play(this, TEXT("SFX_Familiar_Footsteps"), GetActorLocation(), 0.9f);
		}
		return;
	}
	// Walk away, unhurried, then be gone the moment you look away (or after a few steps).
	Timer += DeltaSeconds;
	const FVector Dir = (WalkTo - GetActorLocation()).GetSafeNormal2D();
	SetActorLocation(GetActorLocation() + Dir * 110.0f * DeltaSeconds);
	SetActorRotation(Dir.Rotation() + FRotator(0, -90, 0));
	if (Timer > 4.0f || (Timer > 0.8f && !FKamraSense::PlayerSees(this, GetActorLocation() + FVector(0, 0, 120), 40.0f, this)))
	{
		Play(this, TEXT("SFX_Familiar_Vanish"), GetActorLocation(), 0.7f);
		Destroy();
	}
}

#undef LOCTEXT_NAMESPACE
