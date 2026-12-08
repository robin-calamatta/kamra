// KAMRA — the Shear and the Hollow Guests.

#include "AI/KamraCreatures.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	template <typename T>
	T* LoadIfExists(const FString& Package)
	{
		if (!FPackageName::DoesPackageExist(Package))
		{
			return nullptr;
		}
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *FPackageName::GetShortName(Package)));
	}

	TSoftObjectPtr<USoundBase> Sfx(const TCHAR* Name)
	{
		return TSoftObjectPtr<USoundBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s.%s"), Name, Name)));
	}

	USoundBase* LoadSoft(const TSoftObjectPtr<USoundBase>& Sound)
	{
		if (Sound.IsNull() || !FPackageName::DoesPackageExist(Sound.ToSoftObjectPath().GetLongPackageName()))
		{
			return nullptr;
		}
		return Sound.LoadSynchronous();
	}
}

// ------------------------------------------------------------------ The Shear

AKamraShear::AKamraShear()
{
	PatrolSpeed = 110.0f;
	InvestigateSpeed = 230.0f;
	ChaseSpeed = 640.0f;
	ChaseBurstSeconds = 1.6f;
	ChaseRestSeconds = 1.3f;
	SightRange = 1500.0f;
	SightHalfAngle = 50.0f;
	SearchSeconds = 22.0f;
	SearchFindChance = 0.45f;
	LoseSightSeconds = 3.5f;
	AttackRange = 150.0f;
	BodyScale = 0.72f;

	ArtTorso = TEXT("SM_Shear_Body");
	ArtHead = TEXT("SM_Shear_Head");
	ArtUpper = TEXT("SM_Shear_Leg");
	ArtLower = TEXT("SM_Shear_Leg");
	ArtClaw = TEXT("SM_Shear_Blade");
	FigureMesh = FSoftObjectPath(TEXT("/Game/Kamra/Meshes/Characters/SM_Shear_Placeholder.SM_Shear_Placeholder"));

	StepSounds = { Sfx(TEXT("SFX_Shear_Step_01")), Sfx(TEXT("SFX_Shear_Step_02")), Sfx(TEXT("SFX_Shear_Step_03")) };
	ClickSound = Sfx(TEXT("SFX_Shear_Snip_01"));
	AlarmSound = Sfx(TEXT("SFX_Shear_Lunge"));
	ChargeSound = Sfx(TEXT("SFX_Shear_Snip_03"));
	BreathLoop = Sfx(TEXT("SFX_Shear_Blade_Scrape_Loop"));
	CrawlLoop = Sfx(TEXT("SFX_Shear_Blade_Scrape_Loop"));
}

// ------------------------------------------------------------------ Hollow Guests

AKamraHollowGuest::AKamraHollowGuest()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(32.0f, 92.0f);
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	bUseControllerRotationYaw = false;

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	// Greybox: a pale column of a body and a featureless egg of a head, slightly too tall.
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->SetStaticMesh(Cylinder.Get());
	Body->SetRelativeLocation(FVector(0, 0, -10.0f));
	Body->SetRelativeScale3D(FVector(0.42f, 0.30f, 1.65f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(GetCapsuleComponent());
	Head->SetStaticMesh(Sphere.Get());
	Head->SetRelativeLocation(FVector(0, 0, 92.0f));
	Head->SetRelativeScale3D(FVector(0.22f, 0.20f, 0.30f));
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	NearAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("Near"));
	NearAudio->SetupAttachment(GetCapsuleComponent());
	NearAudio->bAutoActivate = false;
	NearAudio->bOverrideAttenuation = true;
	NearAudio->AttenuationOverrides.bAttenuate = true;
	NearAudio->AttenuationOverrides.bSpatialize = true;
	NearAudio->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	NearAudio->AttenuationOverrides.AttenuationShapeExtents = FVector(80.0f, 0, 0);
	NearAudio->AttenuationOverrides.FalloffDistance = 520.0f;

	MoveSounds = { Sfx(TEXT("SFX_Hollow_Move_01")), Sfx(TEXT("SFX_Hollow_Move_02")), Sfx(TEXT("SFX_Hollow_Move_03")) };
	NearLoop = Sfx(TEXT("SFX_Hollow_Near_Loop"));
}

void AKamraHollowGuest::BeginPlay()
{
	Super::BeginPlay();
	Random.Initialize(GetUniqueID());
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;

	// Modelled guest if it exists: one static mesh, feet at the capsule bottom.
	if (UStaticMesh* Model = LoadIfExists<UStaticMesh>(FString::Printf(TEXT("/Game/Kamra/Meshes/Characters/%s"), *Variant.ToString())))
	{
		Body->SetStaticMesh(Model);
		Body->SetRelativeScale3D(FVector::OneVector);
		Body->SetRelativeRotation(FRotator(0, -90, 0)); // kit front +Y -> actor +X
		Body->SetRelativeLocation(FVector(0, 0, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
		Head->SetVisibility(false);
	}
	else if (UMaterialInterface* Pale = LoadIfExists<UMaterialInterface>(TEXT("/Game/Kamra/Materials/Surfaces/MI_Plastic_Ivory")))
	{
		Body->SetMaterial(0, Pale);
		Head->SetMaterial(0, Pale);
	}
	if (USoundBase* Near = LoadSoft(NearLoop))
	{
		NearAudio->SetSound(Near);
		NearAudio->Play();
	}
}

bool AKamraHollowGuest::InViewCone(const FVector& Eye, const FVector& Forward, const FVector& Point, float HalfAngleDeg)
{
	const FVector To = (Point - Eye).GetSafeNormal();
	return FVector::DotProduct(Forward.GetSafeNormal(), To) >= FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg));
}

bool AKamraHollowGuest::IsWatched() const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!PC || !Pawn || AKamraHidingSpot::FindSpotOf(Pawn))
	{
		return false; // hidden players aren't watching anything
	}
	FVector Eye;
	FRotator View;
	PC->GetPlayerViewPoint(Eye, View);
	// Any of head, chest or feet in view counts.
	for (const float Z : { 90.0f, 20.0f, -80.0f })
	{
		const FVector Point = GetActorLocation() + FVector(0, 0, Z);
		if (!InViewCone(Eye, View.Vector(), Point, WatchedHalfAngle))
		{
			continue;
		}
		FHitResult Hit;
		FCollisionQueryParams Params(TEXT("HollowWatched"), false, this);
		Params.AddIgnoredActor(Pawn);
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Point, ECC_Visibility, Params))
		{
			return true;
		}
	}
	return false;
}

void AKamraHollowGuest::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive || bCaught)
	{
		return;
	}
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return;
	}

	const bool bWatched = IsWatched();
	if (bWatched)
	{
		GetCharacterMovement()->StopMovementImmediately();
		// You look back, and it is closer than it was.
		if (!bWasWatched && MovedWhileUnseen > 120.0f && MoveSounds.Num() > 0)
		{
			if (USoundBase* Sound = LoadSoft(MoveSounds[Random.RandRange(0, MoveSounds.Num() - 1)]))
			{
				UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), 0.9f);
			}
		}
		MovedWhileUnseen = 0.0f;
		bWasWatched = true;
		return;
	}
	bWasWatched = false;

	const AKamraHidingSpot* Spot = AKamraHidingSpot::FindSpotOf(Pawn);
	const FVector Goal = Spot ? Spot->ExitPoint->GetComponentLocation() : Pawn->GetActorLocation();
	const float Distance = FVector::Dist2D(Goal, GetActorLocation());
	if (!Spot && Distance < TouchRange)
	{
		bCaught = true;
		GetCharacterMovement()->StopMovementImmediately();
		OnCaughtPlayer.Broadcast(Pawn);
		return;
	}
	if (Spot && Distance < 120.0f)
	{
		return; // waits at the wardrobe door
	}

	RepathTimer -= DeltaSeconds;
	if (RepathTimer <= 0.0f || !Path.IsValidIndex(PathIndex))
	{
		RepathTimer = 1.0f;
		Path.Reset();
		PathIndex = 0;
		const TSet<int32> Open = { 0 };
		const int32 Start = Graph.FindNearest(GetActorLocation(), Open);
		const int32 End = Graph.FindNearest(Goal, Open);
		for (const int32 Node : Graph.FindPath(Start, End, Open))
		{
			Path.Add(Graph.Points[Node].Location);
		}
		Path.Add(Goal);
	}
	if (Path.IsValidIndex(PathIndex))
	{
		const FVector Next = Path[PathIndex];
		if (FVector::Dist2D(Next, GetActorLocation()) < 70.0f)
		{
			++PathIndex;
		}
		else
		{
			AddMovementInput((Next - GetActorLocation()).GetSafeNormal2D(), 1.0f);
		}
	}
	MovedWhileUnseen += GetVelocity().Size2D() * DeltaSeconds;
}
