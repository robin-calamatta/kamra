// KAMRA — a thrown glass bottle that shatters and makes a noise creatures investigate.

#include "Gameplay/KamraThrownBottle.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Gameplay/KamraNoiseSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/PackageName.h"

AKamraThrownBottle::AKamraThrownBottle()
{
	PrimaryActorTick.bCanEverTick = false;
	InitialLifeSpan = 8.0f;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(6.0f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Collision->SetNotifyRigidBodyCollision(true);
	SetRootComponent(Collision);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Greybox: a thin cylinder. BeginPlay swaps in the generated bottle once it has been imported.
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Mesh->SetStaticMesh(Cylinder.Get());
		Mesh->SetRelativeScale3D(FVector(0.07f, 0.07f, 0.26f));
	}

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->InitialSpeed = 0.0f;
	Movement->bAutoActivate = false;
	Movement->bRotationFollowsVelocity = false;
	Movement->ProjectileGravityScale = 1.0f;

	BreakSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Glass_Break.SFX_Glass_Break")));
}

void AKamraThrownBottle::Launch(AActor* Thrower, const FVector& Direction, float Speed)
{
	if (Thrower)
	{
		Collision->IgnoreActorWhenMoving(Thrower, true);
		SetInstigator(Cast<APawn>(Thrower));
	}
	Collision->OnComponentHit.AddUniqueDynamic(this, &AKamraThrownBottle::HandleHit);
	Movement->Velocity = Direction.GetSafeNormal() * Speed;
	Movement->Activate(true);
}

void AKamraThrownBottle::BeginPlay()
{
	Super::BeginPlay();
	if (FPackageName::DoesPackageExist(TEXT("/Game/Kamra/Meshes/Props/SM_GlassBottle")))
	{
		if (UStaticMesh* Bottle = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Kamra/Meshes/Props/SM_GlassBottle.SM_GlassBottle")))
		{
			Mesh->SetStaticMesh(Bottle);
			Mesh->SetRelativeScale3D(FVector::OneVector);
			Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, -14.0f));
		}
	}
}

void AKamraThrownBottle::HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	Shatter();
}

void AKamraThrownBottle::Shatter()
{
	if (bShattered)
	{
		return;
	}
	bShattered = true;
	if (USoundBase* Sound = BreakSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
	UKamraNoiseSubsystem::Report(this, GetActorLocation(), NoiseRadius, GetInstigator(), TEXT("Glass"));
	Destroy();
}
