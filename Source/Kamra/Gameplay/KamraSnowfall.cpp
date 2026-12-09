// KAMRA — cheap blizzard: instanced flakes blown through a box. No particle assets needed.

#include "Gameplay/KamraSnowfall.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AKamraSnowfall::AKamraSnowfall()
{
	PrimaryActorTick.bCanEverTick = true;

	Flakes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Flakes"));
	SetRootComponent(Flakes);
	Flakes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flakes->SetCastShadow(false);
	Flakes->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded())
	{
		Flakes->SetStaticMesh(Sphere.Get());
	}
}

void AKamraSnowfall::BeginPlay()
{
	Super::BeginPlay();
	Random.Initialize(GetUniqueID());
	if (FlakeMaterial)
	{
		Flakes->SetMaterial(0, FlakeMaterial);
	}
	Flakes->ClearInstances();
	// Real blizzards are mostly fine powder: a few more flakes than asked for, smaller on average (capped for cost).
	FlakeCount = FMath::Min(4000, FMath::RoundToInt(FlakeCount * 1.5f));
	Positions.SetNum(FlakeCount);
	Sizes.SetNum(FlakeCount);
	Drag.SetNum(FlakeCount);
	Speeds.SetNum(FlakeCount);
	Phases.SetNum(FlakeCount);
	Transforms.SetNum(FlakeCount);
	const float Scale = FlakeSize / 100.0f;
	for (int32 Index = 0; Index < FlakeCount; ++Index)
	{
		Positions[Index] = FVector(Random.FRandRange(-Extent.X, Extent.X), Random.FRandRange(-Extent.Y, Extent.Y), Random.FRandRange(-Extent.Z, Extent.Z));
		// Size: skewed small (powder), one in twelve a clump; clumps fall faster and are pushed less by the wind.
		const float U = Random.FRand();
		const bool bClump = Random.FRand() < 0.08f;
		Sizes[Index] = Scale * (bClump ? Random.FRandRange(1.3f, 2.1f) : FMath::Lerp(0.35f, 1.1f, U * U));
		Speeds[Index] = Random.FRandRange(FallSpeed.X, FallSpeed.Y) * (bClump ? 1.35f : 1.0f);
		Drag[Index] = bClump ? Random.FRandRange(0.5f, 0.75f) : Random.FRandRange(0.85f, 1.3f);
		Phases[Index] = Random.FRandRange(0.0f, 2.0f * PI);
		Transforms[Index] = FTransform(FQuat::Identity, Positions[Index], FVector(Sizes[Index]) * FlakeStretch);
	}
	Flakes->AddInstances(Transforms, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ false);
}

void AKamraSnowfall::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	const float Gust = 0.6f + 0.4f * FMath::Sin(Time * 0.7f) + 0.25f * FMath::Sin(Time * 2.3f);
	const FVector WindDir = Wind.GetSafeNormal2D();
	const float Smear = FMath::Clamp(DeltaSeconds * 30.0f, 0.5f, 1.5f); // streak length follows the frame (like a camera shutter)
	for (int32 Index = 0; Index < Positions.Num(); ++Index)
	{
		FVector& P = Positions[Index];
		const float Ph = Phases[Index];
		// Gusts sweep through as waves along the wind (sheets of snow), not the whole box at once.
		const float Along = FVector::DotProduct(P, WindDir) * 0.004f;
		const float Sheet = 1.0f + 0.55f * FMath::Sin(Time * 1.6f - Along * 3.0f) * FMath::Sin(Time * 0.37f + Along);
		// Tumbling: two slow swirls per flake, plus a little lift when the gust eddies.
		const FVector Swirl(FMath::Sin(Time * 1.7f + Ph) * 32.0f + FMath::Sin(Time * 4.1f + Ph * 2.0f) * 9.0f,
			FMath::Cos(Time * 1.3f + Ph * 1.5f) * 26.0f,
			FMath::Sin(Time * 0.9f + Ph * 3.0f) * 22.0f * Drag[Index]);
		const FVector Velocity = Wind * Gust * Sheet * Drag[Index] + Swirl + FVector(0.0f, 0.0f, -Speeds[Index]);
		P += Velocity * DeltaSeconds;
		// Lay the flake along its path and stretch it a little with speed (reads as falling snow, not floating dots).
		const float Speed = Velocity.Size();
		const FQuat Along3 = Speed > 1.0f ? FRotationMatrix::MakeFromZ(Velocity / Speed).ToQuat() : FQuat::Identity;
		Transforms[Index].SetRotation(Along3);
		Transforms[Index].SetScale3D(FVector(Sizes[Index], Sizes[Index] * 0.8f, Sizes[Index] * (1.0f + Speed * 0.0045f * Smear)) * FlakeStretch);
		// Wrap around the box.
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			if (P[Axis] < -Extent[Axis]) { P[Axis] += 2.0f * Extent[Axis]; }
			else if (P[Axis] > Extent[Axis]) { P[Axis] -= 2.0f * Extent[Axis]; }
		}
		Transforms[Index].SetTranslation(P);
	}
	Flakes->BatchUpdateInstancesTransforms(0, Transforms, /*bWorldSpace*/ false, /*bMarkRenderStateDirty*/ true, /*bTeleport*/ true);
}
