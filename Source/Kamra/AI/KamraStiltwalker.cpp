// KAMRA — the Stiltwalker: a tall, many-jointed stalker. Prototype AI and procedural placeholder body.

#include "AI/KamraStiltwalker.h"

#include "AIController.h"
#include "Characters/KamraFigureVisuals.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Interaction/KamraDoor.h"
#include "Kamra.h"
#include "KamraCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace KamraStilt
{
	constexpr int32 LegCount = 4;
	constexpr int32 ArmCount = 2;
	// Limb parts: per leg upper+lower+spike (3), per arm upper+fore+claw (3)
	constexpr int32 PartsPerLimb = 3;
	constexpr float CapsuleHalfHeight = 105.0f;
	constexpr float VisualHeight = 270.0f;

	const TCHAR* SkinMaterial = TEXT("/Game/Kamra/Materials/Surfaces/MI_Plastic_Black");
	const TCHAR* BoneMaterial = TEXT("/Game/Kamra/Materials/Surfaces/MI_Linen_Ivory");

	UStaticMesh* LoadMeshIfPresent(const TCHAR* Name)
	{
		const FString Package = FString::Printf(TEXT("/Game/Kamra/Meshes/Creature/%s"), Name);
		if (!FPackageName::DoesPackageExist(Package))
		{
			return nullptr;
		}
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name));
	}

	UMaterialInterface* LoadIfPresent(const TCHAR* PackagePath)
	{
		if (!FPackageName::DoesPackageExist(PackagePath))
		{
			return nullptr;
		}
		const FString Object = FString::Printf(TEXT("%s.%s"), PackagePath, *FPackageName::GetShortName(PackagePath));
		return LoadObject<UMaterialInterface>(nullptr, *Object);
	}
}

AKamraStiltwalker::AKamraStiltwalker()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(36.0f, KamraStilt::CapsuleHalfHeight);
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.0f, 300.0f, 0.0f);
	Move->MaxWalkSpeed = PatrolSpeed;
	Move->bRunPhysicsWithNoController = true;

	BuildBody();

	for (int32 Index = 1; Index <= 3; ++Index)
	{
		StepSounds.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Kamra/Audio/SFX/SFX_Creature_Step_%02d.SFX_Creature_Step_%02d"), Index, Index))));
	}
	ClickSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Creature_Clicks.SFX_Creature_Clicks")));
	AlarmSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Creature_Screech.SFX_Creature_Screech")));
	BreathLoop = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Creature_Breath_Loop.SFX_Creature_Breath_Loop")));
	ChargeSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Creature_Charge.SFX_Creature_Charge")));

	BreathAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("Breath"));
	BreathAudio->SetupAttachment(GetCapsuleComponent());
	BreathAudio->SetRelativeLocation(FVector(30.0f, 0.0f, 120.0f));
	BreathAudio->bAutoActivate = false;
	BreathAudio->bOverrideAttenuation = true;
	BreathAudio->AttenuationOverrides.bAttenuate = true;
	BreathAudio->AttenuationOverrides.bSpatialize = true;
	BreathAudio->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	BreathAudio->AttenuationOverrides.AttenuationShapeExtents = FVector(120.0f, 0.0f, 0.0f);
	BreathAudio->AttenuationOverrides.FalloffDistance = 650.0f;
	BreathAudio->SetVolumeMultiplier(0.8f);

	CrawlLoop = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Creature_Crawl_Loop.SFX_Creature_Crawl_Loop")));
	CrawlAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("Crawl"));
	CrawlAudio->SetupAttachment(GetCapsuleComponent());
	CrawlAudio->bAutoActivate = false;
	CrawlAudio->bOverrideAttenuation = true;
	CrawlAudio->AttenuationOverrides = BreathAudio->AttenuationOverrides;
	CrawlAudio->AttenuationOverrides.FalloffDistance = 1400.0f;

	OpenZones.Add(0);
}

// ------------------------------------------------------------------ Body

void AKamraStiltwalker::BuildBody()
{
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));

	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot"));
	BodyRoot->SetupAttachment(GetCapsuleComponent());
	BodyRoot->SetRelativeLocation(FVector(0.0f, 0.0f, -KamraStilt::CapsuleHalfHeight)); // feet

	auto MakePart = [this](const TCHAR* Name, UStaticMesh* PartMesh)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(BodyRoot);
		Part->SetStaticMesh(PartMesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(true);
		return Part;
	};

	// Narrow, hunched torso high above the floor; a small faceless elongated head.
	Torso = MakePart(TEXT("Torso"), CubeMesh.Get());
	Torso->SetRelativeLocation(FVector(10.0f, 0.0f, 175.0f));
	Torso->SetRelativeRotation(FRotator(-28.0f, 0.0f, 0.0f));
	Torso->SetRelativeScale3D(FVector(0.26f, 0.3f, 0.85f));

	Head = MakePart(TEXT("Head"), SphereMesh.Get());
	Head->SetRelativeLocation(FVector(48.0f, 0.0f, 238.0f));
	Head->SetRelativeScale3D(FVector(0.42f, 0.2f, 0.24f));

	for (int32 Limb = 0; Limb < KamraStilt::LegCount + KamraStilt::ArmCount; ++Limb)
	{
		for (int32 Segment = 0; Segment < KamraStilt::PartsPerLimb; ++Segment)
		{
			const bool bTip = Segment == KamraStilt::PartsPerLimb - 1;
			const FString Name = FString::Printf(TEXT("Limb%d_%d"), Limb, Segment);
			LimbParts.Add(MakePart(*Name, bTip ? ConeMesh.Get() : CylinderMesh.Get()));
		}
	}

	// The realistic body: a person-shaped placeholder standing on the feet, facing +X like the creature (kit faces +Y).
	Figure = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Figure"));
	Figure->SetupAttachment(BodyRoot);
	Figure->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Figure->SetCastShadow(false);
}

void AKamraStiltwalker::PlaceLimb(UStaticMeshComponent* Limb, const FVector& From, const FVector& To, float Radius)
{
	if (!Limb)
	{
		return;
	}
	const FVector Delta = To - From;
	const float Length = FMath::Max(1.0f, Delta.Size());
	// Engine cylinder/cone: 100 units tall along Z, 50 radius, pivot at centre.
	Limb->SetRelativeLocation((From + To) * 0.5f);
	Limb->SetRelativeRotation(FRotationMatrix::MakeFromZ(Delta / Length).Rotator());
	Limb->SetRelativeScale3D(FVector(Radius / 50.0f, Radius / 50.0f, Length / 100.0f));
}

void AKamraStiltwalker::PlacePart(UStaticMeshComponent* Part, const FVector& From, const FVector& To, float NativeLength)
{
	if (!Part)
	{
		return;
	}
	const FVector Delta = To - From;
	const float Length = FMath::Max(1.0f, Delta.Size());
	Part->SetRelativeLocation(From);
	Part->SetRelativeRotation(FRotationMatrix::MakeFromZ(-Delta / Length).Rotator());
	Part->SetRelativeScale3D(FVector(1.0f, 1.0f, Length / FMath::Max(1.0f, NativeLength)));
}

void AKamraStiltwalker::ApplyArtBody()
{
	UStaticMesh* TorsoMesh = KamraStilt::LoadMeshIfPresent(*ArtTorso.ToString());
	UStaticMesh* HeadMesh = KamraStilt::LoadMeshIfPresent(*ArtHead.ToString());
	UStaticMesh* UpperMesh = KamraStilt::LoadMeshIfPresent(*ArtUpper.ToString());
	UStaticMesh* LowerMesh = KamraStilt::LoadMeshIfPresent(*ArtLower.ToString());
	UStaticMesh* ClawMesh = KamraStilt::LoadMeshIfPresent(*ArtClaw.ToString());
	if (!TorsoMesh || !HeadMesh || !UpperMesh || !LowerMesh || !ClawMesh)
	{
		return;
	}
	bArtBody = true;
	ArtUpperLength = FMath::Max(10.0, -UpperMesh->GetBoundingBox().Min.Z);
	ArtLowerLength = FMath::Max(10.0, -LowerMesh->GetBoundingBox().Min.Z);
	ArtClawLength = FMath::Max(10.0, -ClawMesh->GetBoundingBox().Min.Z);

	// Parts face +Y like the rest of the kit; the creature faces +X.
	Torso->SetStaticMesh(TorsoMesh);
	Torso->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
	Torso->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	Torso->SetRelativeScale3D(FVector::OneVector);
	Head->SetStaticMesh(HeadMesh);
	Head->SetRelativeScale3D(FVector(1.3f));
	for (int32 Index = 0; Index < LimbParts.Num(); ++Index)
	{
		const int32 Limb = Index / KamraStilt::PartsPerLimb;
		const int32 Segment = Index % KamraStilt::PartsPerLimb;
		const bool bArm = Limb >= KamraStilt::LegCount;
		UStaticMesh* PartMesh = Segment == 0 ? UpperMesh : (Segment == 1 ? LowerMesh : (bArm ? ClawMesh : nullptr));
		LimbParts[Index]->SetStaticMesh(PartMesh);
		LimbParts[Index]->SetVisibility(PartMesh != nullptr);
	}
}

void AKamraStiltwalker::AnimateBody(float DeltaSeconds)
{
	const float Speed = GetVelocity().Size2D();
	WalkPhase += DeltaSeconds * (0.8f + Speed / 70.0f);

	// Squeeze under low ceilings and through doorways.
	float TargetSquash = 1.0f;
	FHitResult Hit;
	const FVector Feet = GetActorLocation() - FVector(0, 0, KamraStilt::CapsuleHalfHeight);
	FCollisionQueryParams Params(TEXT("StiltCeiling"), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Feet + FVector(0, 0, 50), Feet + FVector(0, 0, KamraStilt::VisualHeight + 30.0f), ECC_Visibility, Params))
	{
		TargetSquash = FMath::Clamp((Hit.ImpactPoint.Z - Feet.Z - 12.0f) / KamraStilt::VisualHeight, 0.62f, 1.0f);
	}
	BodySquash = FMath::FInterpTo(BodySquash, TargetSquash, DeltaSeconds, 4.0f);
	BodyRoot->SetRelativeScale3D(FVector(BodyScale, BodyScale, BodySquash * BodyScale));
	if (bRealFigure)
	{
		return; // the realistic body animates itself from our movement
	}

	const bool bAgitated = State == EKamraCreatureState::Chase || State == EKamraCreatureState::Attack;
	const float Twitch = bAgitated ? FMath::Sin(WalkPhase * 9.0f) * 6.0f : FMath::Sin(WalkPhase * 0.7f) * 2.0f;
	if (bArtBody)
	{
		Head->SetRelativeLocation(FVector(42.0f, 0.0f, 228.0f));
		Head->SetRelativeRotation(FRotator(Twitch * 0.5f, -90.0f + Twitch, Twitch * 1.5f));
		Torso->SetRelativeRotation(FRotator(0.0f, -90.0f, FMath::Sin(WalkPhase * 1.1f) * 3.0f));
	}
	else
	{
		Head->SetRelativeRotation(FRotator(Twitch * 0.5f, Twitch, Twitch * 1.5f));
	}

	int32 PartIndex = 0;
	// Legs: hips under the torso, knees high and wide like a spider's, feet planted with a stepping cycle.
	const FVector Hips[KamraStilt::LegCount] = { FVector(25, 18, 140), FVector(25, -18, 140), FVector(-10, 16, 135), FVector(-10, -16, 135) };
	const FVector FootRest[KamraStilt::LegCount] = { FVector(85, 70, 0), FVector(85, -70, 0), FVector(-75, 75, 0), FVector(-75, -75, 0) };
	for (int32 Leg = 0; Leg < KamraStilt::LegCount; ++Leg)
	{
		const float Phase = WalkPhase * 2.2f + (Leg % 2 == 0 ? 0.0f : PI) + (Leg >= 2 ? PI * 0.5f : 0.0f);
		const float Stride = FMath::Clamp(Speed / 6.0f, 0.0f, 55.0f);
		const FVector Foot = FootRest[Leg] + FVector(FMath::Sin(Phase) * Stride, 0.0f, FMath::Max(0.0f, FMath::Cos(Phase)) * Stride * 0.6f);
		const FVector Outward = FVector(FootRest[Leg].X, FootRest[Leg].Y, 0).GetSafeNormal();
		const FVector Knee = (Hips[Leg] + Foot) * 0.5f + Outward * 55.0f + FVector(0, 0, 70.0f);
		const FVector Ankle = Foot + FVector(0, 0, 22.0f);
		if (bArtBody)
		{
			// Longer, higher-kneed legs for the modelled parts (the lower segment ends in its own spike).
			const FVector ArtKnee = (Hips[Leg] + Foot) * 0.5f + Outward * 80.0f + FVector(0, 0, 95.0f);
			PlacePart(LimbParts[PartIndex++], Hips[Leg], ArtKnee, ArtUpperLength);
			PlacePart(LimbParts[PartIndex++], ArtKnee, Foot, ArtLowerLength);
			++PartIndex;
			continue;
		}
		PlaceLimb(LimbParts[PartIndex++], Hips[Leg], Knee, 5.0f);
		PlaceLimb(LimbParts[PartIndex++], Knee, Ankle, 3.5f);
		PlaceLimb(LimbParts[PartIndex++], Ankle, Foot, 3.0f); // spike: cone apex at the foot
	}

	// Arms: long, hanging forward; raised and reaching while chasing.
	for (int32 Arm = 0; Arm < KamraStilt::ArmCount; ++Arm)
	{
		const float Side = Arm == 0 ? 1.0f : -1.0f;
		const float Sway = FMath::Sin(WalkPhase * 1.3f + Arm) * 8.0f;
		const FVector Shoulder(40.0f, 20.0f * Side, 215.0f);
		const FVector Elbow = bAgitated ? FVector(110.0f, 45.0f * Side, 200.0f + Sway) : FVector(70.0f, 40.0f * Side, 150.0f + Sway);
		const FVector Wrist = bAgitated ? FVector(185.0f, 30.0f * Side, 170.0f - Sway) : FVector(95.0f, 30.0f * Side, 75.0f + Sway);
		const FVector ClawTip = Wrist + (Wrist - Elbow).GetSafeNormal() * 45.0f;
		if (bArtBody)
		{
			PlacePart(LimbParts[PartIndex++], Shoulder, Elbow, ArtUpperLength);
			PlacePart(LimbParts[PartIndex++], Elbow, Wrist, ArtLowerLength);
			PlacePart(LimbParts[PartIndex++], Wrist, Wrist + (Wrist - Elbow).GetSafeNormal() * 70.0f, ArtClawLength);
			continue;
		}
		PlaceLimb(LimbParts[PartIndex++], Shoulder, Elbow, 3.5f);
		PlaceLimb(LimbParts[PartIndex++], Elbow, Wrist, 3.0f);
		PlaceLimb(LimbParts[PartIndex++], Wrist, ClawTip, 2.5f); // claw: cone apex at the tip
	}
}

// ------------------------------------------------------------------ Lifecycle

void AKamraStiltwalker::BeginPlay()
{
	Super::BeginPlay();
	Random.GenerateNewSeed();

	ApplyArtBody();
	if (UKamraFigureVisualsSubsystem::HasFigureFor(this, FName(*FigureMesh.GetAssetName())))
	{
		if (UStaticMesh* Placeholder = Cast<UStaticMesh>(FigureMesh.TryLoad()))
		{
			// Hide the greybox; the figure subsystem swaps Figure for the realistic body and animates it.
			bRealFigure = true;
			Figure->SetStaticMesh(Placeholder);
			Torso->SetVisibility(false);
			Head->SetVisibility(false);
			for (UStaticMeshComponent* Part : LimbParts)
			{
				Part->SetVisibility(false);
			}
		}
	}
	UMaterialInterface* Skin = bArtBody ? nullptr : KamraStilt::LoadIfPresent(KamraStilt::SkinMaterial);
	UMaterialInterface* Bone = bArtBody ? nullptr : KamraStilt::LoadIfPresent(KamraStilt::BoneMaterial);
	if (Skin)
	{
		Torso->SetMaterial(0, Skin);
		Head->SetMaterial(0, Skin);
	}
	for (int32 Index = 0; Index < LimbParts.Num(); ++Index)
	{
		const bool bTip = Index % KamraStilt::PartsPerLimb == KamraStilt::PartsPerLimb - 1;
		if (UMaterialInterface* Material = bTip ? Bone : Skin)
		{
			LimbParts[Index]->SetMaterial(0, Material);
		}
	}

	if (UKamraNoiseSubsystem* Noise = GetWorld()->GetSubsystem<UKamraNoiseSubsystem>())
	{
		Noise->OnNoise.AddUniqueDynamic(this, &AKamraStiltwalker::HandleNoise);
	}

	AnimateBody(0.0f);
	if (State == EKamraCreatureState::Dormant)
	{
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
	}
}

void AKamraStiltwalker::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UWorld* World = GetWorld())
	{
		if (UKamraNoiseSubsystem* Noise = World->GetSubsystem<UKamraNoiseSubsystem>())
		{
			Noise->OnNoise.RemoveDynamic(this, &AKamraStiltwalker::HandleNoise);
		}
	}
	Super::EndPlay(Reason);
}

void AKamraStiltwalker::Activate(const FVector& Location)
{
	SetActorLocation(Location + FVector(0, 0, KamraStilt::CapsuleHalfHeight + 2.0f), false, nullptr, ETeleportType::TeleportPhysics);
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Awareness = 0.0f;
	SetState(EKamraCreatureState::Patrol);
	PickPatrolGoal();
	if (!BreathLoop.IsNull() && FPackageName::DoesPackageExist(BreathLoop.ToSoftObjectPath().GetLongPackageName()))
	{
		if (USoundBase* Breath = BreathLoop.LoadSynchronous())
		{
			BreathAudio->SetSound(Breath);
			BreathAudio->Play();
		}
	}
}

void AKamraStiltwalker::Deactivate()
{
	SetState(EKamraCreatureState::Dormant);
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	PathPoints.Reset();
	BreathAudio->Stop();
	CrawlAudio->Stop();
}

void AKamraStiltwalker::SetState(EKamraCreatureState NewState)
{
	if (NewState == State)
	{
		return;
	}
	const EKamraCreatureState Old = State;
	State = NewState;
	StateTime = 0.0f;
	IdleTimer = 0.0f;
	UE_LOG(LogKamra, Verbose, TEXT("Stiltwalker: %d -> %d"), (int32)Old, (int32)NewState);

	if (NewState == EKamraCreatureState::Chase && Old != EKamraCreatureState::Attack)
	{
		PlaySoftSound(AlarmSound.IsNull() ? ClickSound : AlarmSound, GetActorLocation(), 1.0f);
	}
	OnStateChanged.Broadcast(Old, NewState);
}

APawn* AKamraStiltwalker::ResolveTarget()
{
	if (!Target)
	{
		Target = UGameplayStatics::GetPlayerPawn(this, 0);
	}
	return Target;
}

// ------------------------------------------------------------------ Senses

float AKamraStiltwalker::AwarenessRate(float Distance) const
{
	return 1.0f / FMath::Max(0.05f, AwarenessTimeNear + AwarenessTimePerMetre * Distance / 100.0f);
}

bool AKamraStiltwalker::CanSeeTarget() const
{
	if (!Target || State == EKamraCreatureState::Dormant || !GetWorld())
	{
		return false;
	}
	if (const AKamraHidingSpot* Spot = AKamraHidingSpot::FindSpotOf(Target))
	{
		// It watched them climb in: it knows exactly where they are, furniture or not.
		return Spot->bCompromised && FVector::Dist(Spot->GetActorLocation(), GetActorLocation()) <= SightRange;
	}

	const FVector Eye = GetActorLocation() + FVector(0, 0, 110.0f);
	FVector TargetPoint = Target->GetActorLocation();
	if (const UCameraComponent* Camera = Target->FindComponentByClass<UCameraComponent>())
	{
		TargetPoint = Camera->GetComponentLocation();
	}
	const FVector ToTarget = TargetPoint - Eye;
	const float Distance = ToTarget.Size();
	if (Distance > SightRange)
	{
		return false;
	}
	// In the dark you are a shape among shapes: with the torch off it has to be close to see you.
	if (const AKamraCharacter* Player = Cast<AKamraCharacter>(Target))
	{
		if (!Player->IsFlashlightOn() && Distance > DarkSightRange)
		{
			return false;
		}
	}
	const bool bClose = Distance <= CloseSenseRange;
	if (!bClose)
	{
		const float CosAngle = FVector::DotProduct(GetActorForwardVector(), ToTarget.GetSafeNormal2D());
		if (CosAngle < FMath::Cos(FMath::DegreesToRadians(SightHalfAngle)))
		{
			return false;
		}
	}

	FCollisionQueryParams Params(TEXT("StiltSight"), false, this);
	Params.AddIgnoredActor(Target);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, TargetPoint, ECC_Visibility, Params);
}

void AKamraStiltwalker::HandleNoise(const FKamraNoiseEvent& Noise)
{
	if (Noise.Source == this || State == EKamraCreatureState::Dormant || State == EKamraCreatureState::Chase || State == EKamraCreatureState::Attack)
	{
		return;
	}
	if (UKamraNoiseSubsystem::CanHear(Noise, GetActorLocation(), HearingSensitivity))
	{
		Investigate(Noise.Location);
	}
}

void AKamraStiltwalker::Investigate(const FVector& Location)
{
	if (State == EKamraCreatureState::Dormant || State == EKamraCreatureState::Attack)
	{
		return;
	}
	SetState(EKamraCreatureState::Investigate);
	SearchCentre = Location;
	if (!PathTo(Location))
	{
		BeginSearch(Location);
	}
}

void AKamraStiltwalker::Hunt()
{
	if (State == EKamraCreatureState::Dormant)
	{
		return;
	}
	if (APawn* Pawn = ResolveTarget())
	{
		LastKnownTargetLocation = Pawn->GetActorLocation();
	}
	Awareness = 1.0f;
	TimeSinceSeen = 0.0f;
	PlaySoftSound(ChargeSound, GetActorLocation() + FVector(0, 0, 120.0f), 1.0f);
	SetState(EKamraCreatureState::Chase);
	PathTo(LastKnownTargetLocation);
}

// ------------------------------------------------------------------ Movement

bool AKamraStiltwalker::PathTo(const FVector& Destination)
{
	PathPoints.Reset();
	PathIndex = 0;
	const int32 Start = Graph.FindNearest(GetActorLocation(), OpenZones);
	const int32 Goal = Graph.FindNearest(Destination, OpenZones);
	if (Start == INDEX_NONE || Goal == INDEX_NONE)
	{
		PathPoints.Add(Destination);
		return true;
	}
	for (const int32 Node : Graph.FindPath(Start, Goal, OpenZones))
	{
		PathPoints.Add(Graph.Points[Node].Location);
	}
	PathPoints.Add(Destination);
	return PathPoints.Num() > 0;
}

void AKamraStiltwalker::MoveDirect(const FVector& Destination, float Speed)
{
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	const FVector Direction = (Destination - GetActorLocation()).GetSafeNormal2D();
	AddMovementInput(Direction, 1.0f);
}

bool AKamraStiltwalker::MoveAlongPath(float Speed, float DeltaSeconds)
{
	if (!PathPoints.IsValidIndex(PathIndex))
	{
		return true;
	}
	const FVector Next = PathPoints[PathIndex];
	// A link to another floor: it goes by the service stairs - out of sight for a few seconds, then out of the stair
	// door on the other floor (you hear it climbing).
	const float FeetZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (FMath::Abs(Next.Z - FeetZ) > 200.0f)
	{
		if (StairTimer < 0.0f)
		{
			StairTimer = 3.5f;
			SetActorHiddenInGame(true);
			SetActorEnableCollision(false);
			PlaySoftSound(ChargeSound, GetActorLocation(), 0.5f);
		}
		StairTimer -= DeltaSeconds;
		if (StairTimer > 0.0f)
		{
			return false;
		}
		StairTimer = -1.0f;
		SetActorLocation(Next + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f), false, nullptr, ETeleportType::TeleportPhysics);
		SetActorHiddenInGame(false);
		SetActorEnableCollision(true);
		++PathIndex;
		StuckTimer = 0.0f;
		return !PathPoints.IsValidIndex(PathIndex);
	}
	const float Dist2D = FVector::Dist2D(Next, GetActorLocation());
	const bool bLast = PathIndex == PathPoints.Num() - 1;
	if (Dist2D < (bLast ? 70.0f : 85.0f))
	{
		++PathIndex;
		StuckTimer = 0.0f;
		return !PathPoints.IsValidIndex(PathIndex);
	}

	MoveDirect(Next, Speed);
	OpenDoorsAhead();

	// Unstick: skip a point if we are pushing but not moving.
	if (GetVelocity().Size2D() < Speed * 0.15f)
	{
		StuckTimer += DeltaSeconds;
		if (StuckTimer > 1.5f)
		{
			StuckTimer = 0.0f;
			++PathIndex;
		}
	}
	else
	{
		StuckTimer = 0.0f;
	}
	return false;
}

void AKamraStiltwalker::OpenDoorsAhead()
{
	for (TActorIterator<AKamraDoor> It(GetWorld()); It; ++It)
	{
		AKamraDoor* Door = *It;
		if (!Door->IsOpen() && !Door->IsLocked() && FVector::Dist2D(Door->GetActorLocation(), GetActorLocation()) < 170.0f)
		{
			Door->SetOpen(true, this);
		}
	}
}

void AKamraStiltwalker::FaceTowards(const FVector& Location, float DeltaSeconds)
{
	const FRotator Want = (Location - GetActorLocation()).GetSafeNormal2D().Rotation();
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, Want.Yaw, 0), DeltaSeconds, 3.0f));
}

void AKamraStiltwalker::PickPatrolGoal()
{
	if (Graph.Num() == 0)
	{
		return;
	}
	// Stalk: half the time drift towards the player's area, but not right on top of them.
	const APawn* Pawn = ResolveTarget();
	TArray<int32> Candidates;
	for (int32 Index = 0; Index < Graph.Num(); ++Index)
	{
		if (!OpenZones.Contains(Graph.Points[Index].Zone))
		{
			continue;
		}
		const float FromMe = FVector::Dist2D(Graph.Points[Index].Location, GetActorLocation());
		if (FromMe < 250.0f)
		{
			continue;
		}
		if (Pawn && Random.FRand() < 0.5f)
		{
			const float FromPlayer = FVector::Dist2D(Graph.Points[Index].Location, Pawn->GetActorLocation());
			if (FromPlayer < 600.0f || FromPlayer > 1500.0f)
			{
				continue;
			}
		}
		Candidates.Add(Index);
	}
	if (Candidates.Num() == 0)
	{
		Candidates.Add(Random.RandRange(0, Graph.Num() - 1));
	}
	PathTo(Graph.Points[Candidates[Random.RandRange(0, Candidates.Num() - 1)]].Location);
}

// ------------------------------------------------------------------ Search

void AKamraStiltwalker::BeginSearch(const FVector& Centre)
{
	SetState(EKamraCreatureState::Search);
	SearchCentre = Centre;
	SearchLegs = 0;
	CheckingSpot.Reset();
	SpotsToCheck.Reset();
	for (TActorIterator<AKamraHidingSpot> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), Centre) < 650.0f)
		{
			SpotsToCheck.Add(*It);
		}
	}
	// Check the nearest spot first.
	SpotsToCheck.Sort([&Centre](const TWeakObjectPtr<AKamraHidingSpot>& A, const TWeakObjectPtr<AKamraHidingSpot>& B)
	{
		return FVector::DistSquared(A->GetActorLocation(), Centre) < FVector::DistSquared(B->GetActorLocation(), Centre);
	});
	PathPoints.Reset();
	IdleTimer = 1.5f; // look around first
}

void AKamraStiltwalker::TickSearch(float DeltaSeconds)
{
	if (StateTime > SearchSeconds)
	{
		SetState(EKamraCreatureState::Patrol);
		PickPatrolGoal();
		return;
	}

	if (AKamraHidingSpot* Spot = CheckingSpot.Get())
	{
		// Walk to the spot, then stand and inspect it.
		if (!MoveAlongPath(InvestigateSpeed, DeltaSeconds))
		{
			return;
		}
		FaceTowards(Spot->GetActorLocation(), DeltaSeconds);
		CheckTimer += DeltaSeconds;
		if (CheckTimer >= 2.2f)
		{
			CheckingSpot.Reset();
			if (Spot->IsOccupied() && Spot->GetOccupant() == Target && (Spot->bCompromised || Random.FRand() < SearchFindChance))
			{
				Spot->bCompromised = true;
				SetState(EKamraCreatureState::Attack);
				CatchTarget();
			}
		}
		return;
	}

	if (IdleTimer > 0.0f)
	{
		IdleTimer -= DeltaSeconds;
		const float Look = FMath::Sin(StateTime * 1.7f) * 60.0f;
		SetActorRotation(GetActorRotation() + FRotator(0, Look * DeltaSeconds, 0));
		return;
	}

	if (!MoveAlongPath(InvestigateSpeed * 0.8f, DeltaSeconds))
	{
		return;
	}

	// Arrived somewhere: next hiding spot, or another nearby point.
	if (SpotsToCheck.Num() > 0)
	{
		AKamraHidingSpot* Next = SpotsToCheck[0].Get();
		SpotsToCheck.RemoveAt(0);
		if (Next)
		{
			CheckingSpot = Next;
			CheckTimer = 0.0f;
			PathTo(Next->ExitPoint->GetComponentLocation());
			PlaySoftSound(ClickSound, GetActorLocation(), 0.8f);
			return;
		}
	}
	if (SearchLegs < 3 && Graph.Num() > 0)
	{
		++SearchLegs;
		TArray<int32> Near;
		for (int32 Index = 0; Index < Graph.Num(); ++Index)
		{
			if (OpenZones.Contains(Graph.Points[Index].Zone) && FVector::Dist2D(Graph.Points[Index].Location, SearchCentre) < 900.0f)
			{
				Near.Add(Index);
			}
		}
		if (Near.Num() > 0)
		{
			PathTo(Graph.Points[Near[Random.RandRange(0, Near.Num() - 1)]].Location);
		}
		IdleTimer = Random.FRandRange(1.0f, 2.5f);
	}
}

// ------------------------------------------------------------------ Brain

void AKamraStiltwalker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == EKamraCreatureState::Dormant)
	{
		return;
	}
	Think(DeltaSeconds);
	AnimateBody(DeltaSeconds);

	// Skittering while it runs
	const bool bRunning = GetVelocity().Size2D() > 330.0f;
	if (bRunning && !CrawlAudio->IsPlaying() && !CrawlLoop.IsNull() && FPackageName::DoesPackageExist(CrawlLoop.ToSoftObjectPath().GetLongPackageName()))
	{
		CrawlAudio->SetSound(CrawlLoop.LoadSynchronous());
		CrawlAudio->FadeIn(0.3f, 1.0f);
	}
	else if (!bRunning && CrawlAudio->IsPlaying())
	{
		CrawlAudio->FadeOut(0.6f, 0.0f);
	}

	// Footfalls
	StepDistance += GetVelocity().Size2D() * DeltaSeconds;
	if (StepDistance > 120.0f && StepSounds.Num() > 0)
	{
		StepDistance = 0.0f;
		const float Volume = State == EKamraCreatureState::Chase ? 1.0f : 0.65f;
		PlaySoftSound(StepSounds[Random.RandRange(0, StepSounds.Num() - 1)], GetActorLocation() - FVector(0, 0, KamraStilt::CapsuleHalfHeight), Volume);
	}
	// Occasional clicking while it hunts quietly
	const float Now = GetWorld()->GetTimeSeconds();
	if ((State == EKamraCreatureState::Patrol || State == EKamraCreatureState::Search) && Now >= NextClickTime)
	{
		if (NextClickTime > 0.0f)
		{
			PlaySoftSound(ClickSound, GetActorLocation() + FVector(0, 0, 120.0f), 0.7f);
		}
		NextClickTime = Now + Random.FRandRange(9.0f, 18.0f);
	}
}

void AKamraStiltwalker::Think(float DeltaSeconds)
{
	StateTime += DeltaSeconds;
	APawn* Pawn = ResolveTarget();

	// ---- Perception
	const bool bSees = CanSeeTarget();
	if (Pawn)
	{
		// Watched the player climb into a hiding place: it knows exactly where they are.
		AKamraHidingSpot* Spot = AKamraHidingSpot::FindSpotOf(Pawn);
		if (Spot && bHadSightLastThink && Awareness > 0.25f)
		{
			Spot->bCompromised = true;
		}
	}
	if (bSees && Pawn)
	{
		const float Distance = FVector::Dist(Pawn->GetActorLocation(), GetActorLocation());
		const AKamraCharacter* Player = Cast<AKamraCharacter>(Pawn);
		const float Dark = (Player && !Player->IsFlashlightOn()) ? DarkAwarenessScale : 1.0f;
		Awareness = FMath::Min(1.0f, Awareness + AwarenessRate(Distance) * Dark * DeltaSeconds);
		LastKnownTargetLocation = Pawn->GetActorLocation();
		TimeSinceSeen = 0.0f;
	}
	else
	{
		TimeSinceSeen += DeltaSeconds;
		if (State != EKamraCreatureState::Chase)
		{
			Awareness = FMath::Max(0.0f, Awareness - DeltaSeconds * 0.25f);
		}
	}
	bHadSightLastThink = bSees;

	if (State != EKamraCreatureState::Chase && State != EKamraCreatureState::Attack && Awareness >= 1.0f)
	{
		SetState(EKamraCreatureState::Chase);
	}

	switch (State)
	{
	case EKamraCreatureState::Patrol:
	case EKamraCreatureState::Investigate:
	{
		// Something half-seen: stop and stare (the player's warning to break line of sight).
		if (bSees && Awareness > 0.2f)
		{
			FaceTowards(LastKnownTargetLocation, DeltaSeconds);
			return;
		}
		if (Awareness > 0.4f && !bSees && State == EKamraCreatureState::Patrol)
		{
			Investigate(LastKnownTargetLocation);
			return;
		}
		if (IdleTimer > 0.0f)
		{
			IdleTimer -= DeltaSeconds;
			return;
		}
		const float Speed = State == EKamraCreatureState::Patrol ? PatrolSpeed : InvestigateSpeed;
		if (MoveAlongPath(Speed, DeltaSeconds))
		{
			if (State == EKamraCreatureState::Investigate)
			{
				BeginSearch(SearchCentre);
			}
			else
			{
				IdleTimer = Random.FRandRange(1.5f, 4.0f);
				PickPatrolGoal();
			}
		}
		break;
	}
	case EKamraCreatureState::Search:
		TickSearch(DeltaSeconds);
		break;
	case EKamraCreatureState::Chase:
	{
		if (!Pawn)
		{
			SetState(EKamraCreatureState::Patrol);
			break;
		}
		const float Distance = FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation());
		AKamraHidingSpot* Spot = AKamraHidingSpot::FindSpotOf(Pawn);
		if (bSees && Distance <= AttackRange)
		{
			SetState(EKamraCreatureState::Attack);
			CatchTarget();
			break;
		}
		if (Spot && Spot->bCompromised && FVector::Dist2D(Spot->ExitPoint->GetComponentLocation(), GetActorLocation()) < AttackRange)
		{
			SetState(EKamraCreatureState::Attack);
			CatchTarget();
			break;
		}
		if (TimeSinceSeen > LoseSightSeconds && !(Spot && Spot->bCompromised))
		{
			Awareness = 0.6f;
			BeginSearch(LastKnownTargetLocation);
			PathTo(LastKnownTargetLocation);
			break;
		}
		// Ambushers lunge in bursts and freeze in between.
		if (ChaseBurstSeconds > 0.0f)
		{
			const float Cycle = ChaseBurstSeconds + ChaseRestSeconds;
			if (FMath::Fmod(StateTime, Cycle) > ChaseBurstSeconds)
			{
				FaceTowards(LastKnownTargetLocation, DeltaSeconds);
				break;
			}
		}
		if (bSees)
		{
			MoveDirect(Pawn->GetActorLocation(), ChaseSpeed);
			OpenDoorsAhead();
			PathPoints.Reset();
		}
		else
		{
			const FVector Goal = (Spot && Spot->bCompromised) ? Spot->ExitPoint->GetComponentLocation() : LastKnownTargetLocation;
			if (PathPoints.Num() == 0 || !PathPoints.IsValidIndex(PathIndex) || FVector::Dist2D(PathPoints.Last(), Goal) > 100.0f)
			{
				PathTo(Goal);
			}
			MoveAlongPath(ChaseSpeed, DeltaSeconds);
		}
		break;
	}
	case EKamraCreatureState::Attack:
		if (Pawn)
		{
			FaceTowards(Pawn->GetActorLocation(), DeltaSeconds);
		}
		break;
	default:
		break;
	}
}

void AKamraStiltwalker::CatchTarget()
{
	GetCharacterMovement()->StopMovementImmediately();
	PlaySoftSound(ClickSound, GetActorLocation() + FVector(0, 0, 150.0f), 1.0f);
	OnCaughtPlayer.Broadcast(Target);
}

void AKamraStiltwalker::PlaySoftSound(const TSoftObjectPtr<USoundBase>& Sound, const FVector& Location, float Volume)
{
	if (Sound.IsNull())
	{
		return;
	}
	if (!Sound.IsValid() && !FPackageName::DoesPackageExist(Sound.ToSoftObjectPath().GetLongPackageName()))
	{
		return;
	}
	if (USoundBase* Loaded = Sound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Loaded, Location, Volume, Random.FRandRange(0.94f, 1.06f));
	}
}
