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
	Positions.SetNum(FlakeCount);
	Speeds.SetNum(FlakeCount);
	Phases.SetNum(FlakeCount);
	Transforms.SetNum(FlakeCount);
	const float Scale = FlakeSize / 100.0f;
	for (int32 Index = 0; Index < FlakeCount; ++Index)
	{
		Positions[Index] = FVector(Random.FRandRange(-Extent.X, Extent.X), Random.FRandRange(-Extent.Y, Extent.Y), Random.FRandRange(-Extent.Z, Extent.Z));
		Speeds[Index] = Random.FRandRange(FallSpeed.X, FallSpeed.Y);
		Phases[Index] = Random.FRandRange(0.0f, 2.0f * PI);
		Transforms[Index] = FTransform(FQuat::Identity, Positions[Index], FVector(Scale * Random.FRandRange(0.6f, 1.3f)) * FlakeStretch);
	}
	Flakes->AddInstances(Transforms, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ false);
}

void AKamraSnowfall::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	const float Gust = 0.6f + 0.4f * FMath::Sin(Time * 0.7f) + 0.25f * FMath::Sin(Time * 2.3f);
	for (int32 Index = 0; Index < Positions.Num(); ++Index)
	{
		FVector& P = Positions[Index];
		const float Flutter = FMath::Sin(Time * 2.0f + Phases[Index]) * 25.0f;
		P += (Wind * Gust + FVector(Flutter, Flutter * 0.5f, -Speeds[Index])) * DeltaSeconds;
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
