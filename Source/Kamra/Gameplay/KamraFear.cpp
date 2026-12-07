// KAMRA — fear (see the header).

#include "Gameplay/KamraFear.h"

#include "AI/KamraCreatures.h"
#include "AI/KamraCreatures2.h"
#include "AI/KamraStiltwalker.h"
#include "Components/AudioComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Gameplay/KamraHorrorDirector.h"
#include "Gameplay/KamraNightmareFX.h"
#include "Gameplay/KamraStoryActors.h"
#include "Interaction/KamraDoor.h"
#include "Kamra.h"
#include "KamraCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace KamraFearLocal
{
	TWeakObjectPtr<AKamraFearDirector> GDirector;
	double GLastDoorScare = -100.0;

	UAudioComponent* Loop2D(AActor* Owner, const TCHAR* Name)
	{
		USoundBase* Sound = FKamraNightmare::Sound(Name);
		if (!Sound)
		{
			return nullptr;
		}
		UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(Owner, Sound, 0.001f, 1.0f, 0.0f, nullptr, false, false);
		return Audio;
	}
}
using namespace KamraFearLocal;

AKamraFearDirector::AKamraFearDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

AKamraFearDirector* AKamraFearDirector::Get(const UObject* WorldContext)
{
	AKamraFearDirector* D = GDirector.Get();
	return D && WorldContext && D->GetWorld() == WorldContext->GetWorld() ? D : nullptr;
}

float AKamraFearDirector::Level(const UObject* WorldContext)
{
	const AKamraFearDirector* D = Get(WorldContext);
	return D ? D->Fear : 0.0f;
}

void AKamraFearDirector::Startle(const UObject* WorldContext, float Amount)
{
	if (AKamraFearDirector* D = Get(WorldContext))
	{
		D->Spike = FMath::Clamp(D->Spike + Amount, 0.0f, 1.0f);
	}
}

void AKamraFearDirector::BeginPlay()
{
	Super::BeginPlay();
	GDirector = this;
	Heart = Loop2D(this, TEXT("SFX_Heartbeat_Loop"));
	Breath = Loop2D(this, TEXT("SFX_Player_Breath_Hide_Loop"));
	Dread = Loop2D(this, TEXT("SFX_Dread_Bed_Loop"));
	for (UAudioComponent* A : { Heart.Get(), Breath.Get(), Dread.Get() })
	{
		if (A) { A->Play(FMath::FRandRange(0.0f, 2.0f)); }
	}
	NextBlink = FMath::FRandRange(40.0f, 80.0f);
}

float AKamraFearDirector::ComputeTarget() const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return 0.0f;
	}
	const FVector P = Pawn->GetActorLocation();
	float T = 0.0f;
	// The hunt.
	for (TActorIterator<AKamraHorrorDirector> It(GetWorld()); It; ++It)
	{
		T = FMath::Max(T, It->GetIntensity() * 0.75f);
	}
	// Things near you.
	auto Near = [&](const AActor* A, float Range, float Weight)
	{
		const float D = FVector::Dist(A->GetActorLocation(), P);
		if (D < Range) { T += Weight * (1.0f - D / Range); }
	};
	for (TActorIterator<AKamraHollowGuest> It(GetWorld()); It; ++It) { Near(*It, 1000.0f, 0.35f); }
	for (TActorIterator<AKamraChoir> It(GetWorld()); It; ++It) { Near(*It, 1000.0f, 0.35f); }
	for (TActorIterator<AKamraDrowned> It(GetWorld()); It; ++It) { Near(*It, 900.0f, 0.3f); }
	for (TActorIterator<AKamraWatcher> It(GetWorld()); It; ++It) { Near(*It, 500.0f, 0.18f); }
	// The dark, with the torch off.
	const AKamraCharacter* Me = Cast<AKamraCharacter>(Pawn);
	if (Me && !Me->IsFlashlightOn())
	{
		float Light = 0.0f;
		for (TActorIterator<APointLight> It(GetWorld()); It; ++It)
		{
			const float D = FVector::Dist(It->GetActorLocation(), P);
			if (D < 1000.0f && It->GetLightComponent())
			{
				Light += It->GetLightComponent()->Intensity / FMath::Max(1.0f, FMath::Square(D / 150.0f));
			}
		}
		if (Light < 1.5f) { T += 0.2f * (1.0f - Light / 1.5f); }
	}
	// Running.
	if (Pawn->GetVelocity().Size2D() > 450.0f) { T += 0.08f; }
	// Hidden: your breathing slows (unless it is right outside).
	if (Me && Me->IsHiding()) { T *= 0.55f; }
	return FMath::Clamp(T, 0.0f, 1.0f);
}

void AKamraFearDirector::ApplyToCreatures()
{
	// Frightened people are slow and clumsy; the things that hunt them are not.
	const float Scale = 1.0f + 0.4f * Fear;
	for (TActorIterator<AKamraStiltwalker> It(GetWorld()); It; ++It)
	{
		const FVector Base = BaseSpeeds.FindOrAdd(*It, FVector(It->PatrolSpeed, It->InvestigateSpeed, It->ChaseSpeed));
		It->PatrolSpeed = Base.X * Scale; It->InvestigateSpeed = Base.Y * Scale; It->ChaseSpeed = Base.Z * Scale;
	}
	for (TActorIterator<AKamraHollowGuest> It(GetWorld()); It; ++It)
	{
		const FVector Base = BaseSpeeds.FindOrAdd(*It, FVector(It->MoveSpeed, 0, 0));
		It->MoveSpeed = Base.X * Scale;
	}
	for (TActorIterator<AKamraChoir> It(GetWorld()); It; ++It)
	{
		const FVector Base = BaseSpeeds.FindOrAdd(*It, FVector(It->LungeSpeed, 0, 0));
		It->LungeSpeed = Base.X * Scale;
	}
}

void AKamraFearDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Sample -= DeltaSeconds;
	if (Sample <= 0.0f)
	{
		Sample = 0.5f;
		Target = ComputeTarget();
		ApplyToCreatures();
	}
	Spike = FMath::Max(0.0f, Spike - DeltaSeconds * 0.07f);
	const float Goal = FMath::Clamp(Target + Spike, 0.0f, 1.0f);
	Fear = FMath::FInterpTo(Fear, Goal, DeltaSeconds, Goal > Fear ? 1.6f : 0.22f);

	// You hear yourself.
	if (Heart)
	{
		Heart->SetVolumeMultiplier(FMath::Max(0.001f, (Fear - 0.25f) * 1.4f));
		Heart->SetPitchMultiplier(0.85f + 0.8f * Fear);
	}
	if (Breath) { Breath->SetVolumeMultiplier(FMath::Max(0.001f, (Fear - 0.45f) * 1.6f)); }
	if (Dread) { Dread->SetVolumeMultiplier(FMath::Max(0.001f, Fear * 0.55f)); }
	// The music turns.
	const bool bWantWarped = Fear > 0.62f || (bWarped && Fear > 0.35f);
	if (bWantWarped != bWarped)
	{
		bWarped = bWantWarped;
		for (TActorIterator<AKamraHotelMusic> It(GetWorld()); It; ++It) { It->SetFearful(bWarped); }
	}
	// Deep fear: now and then the picture jolts.
	if (Fear > 0.75f && FMath::FRand() < DeltaSeconds * 0.15f)
	{
		FKamraFractureFX::Pulse(this, 0.35f);
	}
	// The lights go out, and something is standing there.
	if (BlinkLeft > 0.0f)
	{
		BlinkLeft -= DeltaSeconds;
		for (const FDimmed& D : Dimmed)
		{
			if (APointLight* L = D.Light.Get())
			{
				// A stutter at each end of the dark.
				const bool bOn = BlinkLeft > 0.05f && (BlinkLeft < 0.12f || FMath::FRand() < 0.04f);
				L->GetLightComponent()->SetIntensity(bOn ? D.Intensity * 0.6f : 0.0f);
			}
		}
		if (BlinkLeft <= 0.0f) { EndBlink(); }
		return;
	}
	if (Fear > 0.12f || Spike > 0.1f)
	{
		NextBlink -= DeltaSeconds * (0.4f + 1.6f * Fear);
		if (NextBlink <= 0.0f)
		{
			StartBlink();
		}
	}
}

void AKamraFearDirector::BlinkNow()
{
	NextBlink = 0.0f;
	StartBlink();
}

void AKamraFearDirector::StartBlink()
{
	NextBlink = FMath::FRandRange(25.0f, 60.0f);
	FVector Eye; FRotator View;
	if (!FKamraNightmare::PlayerView(this, Eye, View))
	{
		return;
	}
	// The lights around you die.
	Dimmed.Reset();
	for (TActorIterator<APointLight> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), Eye) < 1600.0f && It->GetLightComponent())
		{
			Dimmed.Add({ *It, It->GetLightComponent()->Intensity });
		}
	}
	BlinkLeft = FMath::FRandRange(0.55f, 0.95f);
	// Something is standing in the dark ahead of you.
	static const TCHAR* Things[] = { TEXT("SM_Bellman"), TEXT("SM_Crawler"), TEXT("SM_Waitress"), TEXT("SM_HollowGuest_A"), TEXT("SM_BathGhost_B"),
		TEXT("SM_Groundskeeper"), TEXT("SM_HollowGuest_B"), TEXT("SM_BathGhost") };
	const FVector Flat = FRotator(0, View.Yaw, 0).Vector();
	const float Dist = FMath::FRandRange(260.0f, 520.0f);
	const FVector Spot = Eye + Flat * Dist;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(KamraBlink), false);
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0)) { Q.AddIgnoredActor(Pawn); }
	FHitResult Hit, Floor;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Spot, ECC_Visibility, Q) &&
		GetWorld()->LineTraceSingleByChannel(Floor, Spot, Spot - FVector(0, 0, 400), ECC_Visibility, Q))
	{
		if (UStaticMesh* Mesh = FKamraNightmare::KitMesh(Things[FMath::RandRange(0, UE_ARRAY_COUNT(Things) - 1)]))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* A = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Floor.ImpactPoint), Params);
			if (A)
			{
				USceneComponent* Root = NewObject<USceneComponent>(A);
				A->SetRootComponent(Root);
				Root->RegisterComponent();
				A->SetActorLocation(Floor.ImpactPoint);
				UStaticMeshComponent* Body = FKamraNightmare::Part(A, Root, Mesh, nullptr, FVector::ZeroVector, FVector::OneVector, FRotator(0, (-Flat).Rotation().Yaw - 90.0f, 0));
				// Lit from below by nothing at all: a faint red so you can just see it.
				UPointLightComponent* Glow = NewObject<UPointLightComponent>(A);
				Glow->SetupAttachment(Root);
				Glow->SetRelativeLocation(FVector(0, 0, 60.0f) - Flat * 80.0f);
				Glow->SetIntensityUnits(ELightUnits::Candelas);
				Glow->SetIntensity(6.0f);
				Glow->SetAttenuationRadius(320.0f);
				Glow->SetLightColor(FLinearColor(1.0f, 0.18f, 0.12f));
				Glow->RegisterComponent();
				(void)Body;
				Apparition = A;
			}
		}
	}
	UGameplayStatics::PlaySound2D(this, FKamraNightmare::Sound(TEXT("SFX_Blink_Scare")), 0.9f);
	Startle(this, 0.3f);
}

void AKamraFearDirector::EndBlink()
{
	for (const FDimmed& D : Dimmed)
	{
		if (APointLight* L = D.Light.Get()) { L->GetLightComponent()->SetIntensity(D.Intensity); }
	}
	Dimmed.Reset();
	if (Apparition)
	{
		// Gone - and only then the sound it made.
		const FVector Where = Apparition->GetActorLocation() + FVector(0, 0, 140.0f);
		Apparition->Destroy();
		Apparition = nullptr;
		const FString Name = FString::Printf(TEXT("SFX_Shriek_%02d"), FMath::RandRange(1, 4));
		UGameplayStatics::PlaySoundAtLocation(this, FKamraNightmare::Sound(*Name), Where, 0.8f, FMath::FRandRange(0.85f, 1.15f));
		FKamraFractureFX::Pulse(this, 0.6f);
	}
}

void AKamraFearDirector::DoorOpened(AKamraDoor* Door, AActor* Opener)
{
	if (!Door || !Opener || !Cast<APawn>(Opener) || !Cast<APawn>(Opener)->IsPlayerControlled())
	{
		return;
	}
	UWorld* World = Door->GetWorld();
	if (!World || World->GetTimeSeconds() - GLastDoorScare < 12.0)
	{
		return;
	}
	const FVector D = Door->GetActorLocation();
	const FVector Through = (D - Opener->GetActorLocation()).GetSafeNormal2D();
	AActor* Found = nullptr;
	float Best = 900.0f;
	auto Consider = [&](AActor* A)
	{
		const FVector To = A->GetActorLocation() - D;
		const float Dist = To.Size2D();
		if (Dist < Best && FVector::DotProduct(To.GetSafeNormal2D(), Through) > 0.35f)
		{
			Best = Dist;
			Found = A;
		}
	};
	for (TActorIterator<AKamraWatcher> It(World); It; ++It) { Consider(*It); }
	for (TActorIterator<AKamraHollowGuest> It(World); It; ++It) { Consider(*It); }
	for (TActorIterator<AKamraChoir> It(World); It; ++It) { Consider(*It); }
	for (TActorIterator<AKamraStiltwalker> It(World); It; ++It) { Consider(*It); }
	for (TActorIterator<AKamraResident> It(World); It; ++It) { if (It->IsGhost()) { Consider(*It); } }
	if (!Found)
	{
		return;
	}
	GLastDoorScare = World->GetTimeSeconds();
	// It screams - a different throat each time - and reaches for you.
	const FString Name = FString::Printf(TEXT("SFX_Shriek_%02d"), FMath::RandRange(1, 4));
	UGameplayStatics::PlaySoundAtLocation(Door, FKamraNightmare::Sound(*Name), Found->GetActorLocation() + FVector(0, 0, 150.0f), 1.0f, FMath::FRandRange(0.8f, 1.2f));
	if (AKamraWatcher* W = Cast<AKamraWatcher>(Found))
	{
		W->Startle(Opener->GetActorLocation());
	}
	UGameplayStatics::PlaySound2D(Door, FKamraNightmare::Sound(*FString::Printf(TEXT("SFX_Player_Gasp_%02d"), FMath::RandRange(1, 3))), 0.7f);
	FKamraFractureFX::Pulse(Door, 0.7f);
	Startle(Door, 0.45f);
}
