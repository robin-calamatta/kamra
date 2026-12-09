// KAMRA — the nightmare dressing (see the header).

#include "Gameplay/KamraNightmareFX.h"
#include "Gameplay/KamraFear.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/KamraStory.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/KamraStoryActors.h"
#include "Kamra.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/Paths.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "UI/KamraHUD.h"

#define LOCTEXT_NAMESPACE "KamraAdventure"

// ------------------------------------------------------------------ Helpers

UStaticMesh* FKamraNightmare::Shape(const TCHAR* Name)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
}

UStaticMesh* FKamraNightmare::KitMesh(const TCHAR* Name)
{
	static const TCHAR* Folders[] = { TEXT("Props"), TEXT("Furniture"), TEXT("Expedition"), TEXT("Interiors"), TEXT("Characters"), TEXT("Creatures2"),
		TEXT("Creatures3"), TEXT("Creature"), TEXT("Hub"), TEXT("Lighting"), TEXT("Evidence"), TEXT("Greybox"), TEXT("Conservatory"), TEXT("Exterior") };
	for (const TCHAR* Folder : Folders)
	{
		const FString Package = FString::Printf(TEXT("/Game/Kamra/Meshes/%s/%s"), Folder, Name);
		if (FPackageName::DoesPackageExist(Package))
		{
			return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name));
		}
	}
	return nullptr;
}

UMaterialInterface* FKamraNightmare::Mat(const TCHAR* Name)
{
	const FString Package = FString::Printf(TEXT("/Game/Kamra/Materials/Surfaces/%s"), Name);
	return FPackageName::DoesPackageExist(Package) ? LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name)) : nullptr;
}

USoundBase* FKamraNightmare::Sound(const TCHAR* Name)
{
	const FString Package = FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s"), Name);
	return FPackageName::DoesPackageExist(Package) ? LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name)) : nullptr;
}

UStaticMeshComponent* FKamraNightmare::Part(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Material,
	const FVector& Location, const FVector& Scale, const FRotator& Rotation)
{
	if (!Owner || !Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
	C->SetupAttachment(Parent ? Parent : Owner->GetRootComponent());
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetRelativeLocationAndRotation(Location, Rotation);
	C->SetRelativeScale3D(Scale);
	if (Material)
	{
		for (int32 Slot = 0; Slot < FMath::Max(1, C->GetNumMaterials()); ++Slot)
		{
			C->SetMaterial(Slot, Material);
		}
	}
	C->RegisterComponent();
	Owner->AddInstanceComponent(C);
	return C;
}

bool FKamraNightmare::PlayerView(const UObject* Context, FVector& OutLocation, FRotator& OutRotation)
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(Context, 0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	OutLocation = PC->PlayerCameraManager->GetCameraLocation();
	OutRotation = PC->PlayerCameraManager->GetCameraRotation();
	return true;
}

bool FKamraNightmare::PlayerSees(const AActor* Context, const FVector& Point, float CosCone, float MaxDistance)
{
	FVector Eye; FRotator View;
	if (!Context || !PlayerView(Context, Eye, View))
	{
		return false;
	}
	const FVector To = Point - Eye;
	const float Distance = To.Size();
	if (Distance > MaxDistance || FVector::DotProduct(View.Vector(), To / FMath::Max(Distance, 1.0f)) < CosCone)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KamraSees), false, Context);
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(Context, 0))
	{
		Params.AddIgnoredActor(Pawn);
	}
	FHitResult Hit;
	if (Context->GetWorld()->LineTraceSingleByChannel(Hit, Eye, Point, ECC_Visibility, Params))
	{
		return Hit.Distance > Distance - 40.0f || Hit.GetActor() == Context;
	}
	return true;
}

UAudioComponent* FKamraNightmare::Loop(AActor* Owner, USoundBase* Sound, float Volume, float Radius)
{
	if (!Owner || !Sound)
	{
		return nullptr;
	}
	UAudioComponent* Audio = NewObject<UAudioComponent>(Owner);
	Audio->SetupAttachment(Owner->GetRootComponent());
	Audio->SetSound(Sound);
	Audio->SetVolumeMultiplier(Volume);
	Audio->bOverrideAttenuation = true;
	Audio->AttenuationOverrides.bAttenuate = true;
	Audio->AttenuationOverrides.bSpatialize = true;
	Audio->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(Radius * 0.25f, 0.0f, 0.0f);
	Audio->AttenuationOverrides.FalloffDistance = Radius;
	Audio->bAutoActivate = true;
	Audio->RegisterComponent();
	Owner->AddInstanceComponent(Audio);
	Audio->Play(FMath::FRandRange(0.0f, 4.0f));
	return Audio;
}

// ------------------------------------------------------------------ Portrait

AKamraWatchingPortrait::AKamraWatchingPortrait()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.03f;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(8.0f, 42.0f, 52.0f));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AKamraWatchingPortrait::BeginPlay()
{
	Super::BeginPlay();
	FRandomStream R(Seed);
	using N = FKamraNightmare;
	UStaticMesh* Cube = N::Shape(TEXT("Cube"));
	UStaticMesh* Sphere = N::Shape(TEXT("Sphere"));
	UStaticMesh* Cylinder = N::Shape(TEXT("Cylinder"));
	UMaterialInterface* Gilt = N::Mat(TEXT("MI_Gilt")) ? N::Mat(TEXT("MI_Gilt")) : N::Mat(TEXT("MI_Brass"));
	UMaterialInterface* Skin = N::Mat(*SkinMaterial.ToString()) ? N::Mat(*SkinMaterial.ToString()) : N::Mat(TEXT("MI_Skin_Human"));
	UMaterialInterface* Blood = N::Mat(TEXT("MI_Blood"));
	USceneComponent* Root = GetRootComponent();

	// Frame and canvas (the actor is on the wall face, the painting centre, facing +X).
	N::Part(this, Root, Cube, Gilt, FVector(2.5f, 0, 46), FVector(0.05f, 0.82f, 0.08f));
	N::Part(this, Root, Cube, Gilt, FVector(2.5f, 0, -46), FVector(0.05f, 0.82f, 0.08f));
	N::Part(this, Root, Cube, Gilt, FVector(2.5f, 37, 0), FVector(0.05f, 0.08f, 1.0f));
	N::Part(this, Root, Cube, Gilt, FVector(2.5f, -37, 0), FVector(0.05f, 0.08f, 1.0f));
	N::Part(this, Root, Cube, N::Mat(TEXT("MI_Canvas_Dark")), FVector(1.0f, 0, 0), FVector(0.01f, 0.68f, 0.86f));
	if (BuildPainted(Cube, Blood))
	{
		return;
	}

	// The sitter: shoulders, neck, a head in relief, painted flat but not quite.
	const TCHAR* Coats[] = { TEXT("MI_Fabric_Black"), TEXT("MI_Fabric_Burgundy"), TEXT("MI_Fabric_ForestGreen"), TEXT("MI_Velvet_Burgundy"), TEXT("MI_Gown_White") };
	N::Part(this, Root, Sphere, N::Mat(Coats[R.RandRange(0, UE_ARRAY_COUNT(Coats) - 1)]), FVector(2.0f, 0, -36), FVector(0.04f, 0.58f, 0.36f));
	N::Part(this, Root, Cylinder, Skin, FVector(2.4f, 0, -17), FVector(0.04f, 0.1f, 0.14f));
	USceneComponent* HeadPivot = NewObject<USceneComponent>(this);
	HeadPivot->SetupAttachment(Root);
	HeadPivot->SetRelativeLocation(FVector(3.0f, 0, 4.0f));
	HeadPivot->RegisterComponent();
	AddInstanceComponent(HeadPivot);
	Head = HeadPivot;
	const float HeadW = R.FRandRange(0.22f, 0.26f), HeadH = R.FRandRange(0.29f, 0.33f);
	N::Part(this, Head, Sphere, Skin, FVector::ZeroVector, FVector(0.05f, HeadW, HeadH));
	N::Part(this, Head, Sphere, N::Mat(TEXT("MI_Hair_Dark")) ? N::Mat(TEXT("MI_Hair_Dark")) : N::Mat(TEXT("MI_Fabric_Black")),
		FVector(-0.6f, 0, 8.5f), FVector(0.045f, HeadW + 0.03f, 0.2f));
	N::Part(this, Head, Sphere, Skin, FVector(2.4f, 0, -2.0f), FVector(0.02f, 0.03f, 0.065f)); // nose
	N::Part(this, Head, Cube, N::Mat(TEXT("MI_Lips")), FVector(2.2f, 0, -8.0f), FVector(0.006f, 0.065f, 0.008f));
	// Hollows under the eyes: the painter did not like the sitter.
	for (const float Y : { -5.2f, 5.2f })
	{
		N::Part(this, Head, Sphere, N::Mat(TEXT("MI_Skin_Shadow")), FVector(2.0f, Y, 1.2f), FVector(0.012f, 0.06f, 0.025f));
	}
	for (const float Y : { -5.2f, 5.2f })
	{
		if (bClosedEyes)
		{
			// Painted over, shut. And weeping.
			N::Part(this, Head, Sphere, Skin, FVector(2.4f, Y, 3.0f), FVector(0.014f, 0.056f, 0.03f));
			N::Part(this, Head, Cube, N::Mat(TEXT("MI_Pupil")), FVector(3.0f, Y, 3.0f), FVector(0.004f, 0.05f, 0.004f));
		}
		else
		{
			N::Part(this, Head, Sphere, N::Mat(TEXT("MI_Eye_White")), FVector(2.4f, Y, 3.0f), FVector(0.012f, 0.055f, 0.03f));
			if (UStaticMeshComponent* Pupil = N::Part(this, Head, Sphere, N::Mat(TEXT("MI_Pupil")), FVector(3.0f, Y, 3.0f), FVector(0.008f, 0.022f, 0.022f)))
			{
				Pupils.Add(Pupil);
				PupilRest.Add(FVector(3.0f, Y, 3.0f));
			}
		}
		if ((bClosedEyes || bBleeding) && Blood)
		{
			if (UStaticMeshComponent* Tear = N::Part(this, Head, Cube, Blood, FVector(2.7f, Y, 1.0f), FVector(0.004f, 0.012f, 0.001f)))
			{
				Tears.Add(Tear);
			}
		}
	}
}

bool AKamraWatchingPortrait::BuildPainted(UStaticMesh* Cube, UMaterialInterface* Blood)
{
	// The hotel's own people, painted (Tools/Portraits): a different sitter in every frame of a level, as far as they go.
	static const TCHAR* Sitters[] = { TEXT("Arthur"), TEXT("Attendant"), TEXT("BathGhost"), TEXT("Bellman"), TEXT("Charlotte"), TEXT("Daniel"), TEXT("Drowned"),
		TEXT("Evelyn"), TEXT("Groundskeeper"), TEXT("Harrow"), TEXT("HollowGuestA"), TEXT("HollowGuestB"), TEXT("Shear"), TEXT("Waitress") };
	constexpr int32 Count = UE_ARRAY_COUNT(Sitters);
	UMaterialInterface* Base = FKamraNightmare::Mat(TEXT("M_PortraitCanvas"));
	if (!Base || !Cube)
	{
		return false;
	}
	static TWeakObjectPtr<UWorld> HungIn;
	static int32 Start = 0, Next = 0;
	if (HungIn.Get() != GetWorld())
	{
		HungIn = GetWorld();
		Start = FMath::Abs(Seed) % Count;
		Next = 0;
	}
	UTexture* Painting = nullptr;
	for (int32 Try = 0; Try < Count && !Painting; ++Try)
	{
		const FString Name = FString::Printf(TEXT("T_Portrait_%s"), Sitters[(Start + Next++) % Count]);
		const FString Package = FString::Printf(TEXT("/Game/Kamra/Textures/Portraits/%s"), *Name);
		if (FPackageName::DoesPackageExist(Package))
		{
			Painting = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Name));
		}
	}
	if (!Painting)
	{
		return false;
	}
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
	M->SetTextureParameterValue(TEXT("Painting"), Painting);
	USceneComponent* Pivot = NewObject<USceneComponent>(this);
	Pivot->SetupAttachment(GetRootComponent());
	Pivot->SetRelativeLocation(FVector(1.7f, 0.0f, -30.0f)); // it tips from the bottom, like a picture slipping on its nail
	Pivot->RegisterComponent();
	AddInstanceComponent(Pivot);
	Head = Pivot;
	bPainted = true;
	FKamraNightmare::Part(this, Head, Cube, M, FVector(0.0f, 0.0f, 30.0f), FVector(0.004f, 0.68f, 0.86f));
	// The eyes sit about 29% of the way down the canvas, ~5 cm either side of centre (render_portraits.py frames them so).
	const float EyeZ = 30.0f + 43.0f - 0.29f * 86.0f;
	for (const float Y : { -5.2f, 5.2f })
	{
		if (bClosedEyes)
		{
			// Painted over, shut.
			FKamraNightmare::Part(this, Head, Cube, FKamraNightmare::Mat(TEXT("MI_Canvas_Dark")), FVector(0.6f, Y, EyeZ), FVector(0.004f, 0.045f, 0.012f));
		}
		if ((bClosedEyes || bBleeding) && Blood)
		{
			if (UStaticMeshComponent* Tear = FKamraNightmare::Part(this, Head, Cube, Blood, FVector(0.8f, Y, EyeZ - 1.5f), FVector(0.004f, 0.008f, 0.001f)))
			{
				Tears.Add(Tear);
				TearTop = EyeZ - 1.5f;
			}
		}
	}
	return true;
}

void AKamraWatchingPortrait::Tick(float DeltaSeconds)
{
	if (bOnlyInMirrors && !bMirrorOnlyApplied)
	{
		bMirrorOnlyApplied = true;
		TArray<UPrimitiveComponent*> Parts;
		GetComponents<UPrimitiveComponent>(Parts);
		for (UPrimitiveComponent* P : Parts) { if (P != Volume) { P->SetVisibleInSceneCaptureOnly(true); } }
	}
	Super::Tick(DeltaSeconds);
	FVector Eye; FRotator View;
	if (!FKamraNightmare::PlayerView(this, Eye, View))
	{
		return;
	}
	const float Distance = FVector::Dist(Eye, GetActorLocation());
	if (Distance > 2500.0f)
	{
		return;
	}
	// The eyes: pupils slide towards you within the whites.
	const FVector Local = GetActorTransform().InverseTransformPosition(Eye);
	for (int32 Index = 0; Index < Pupils.Num(); ++Index)
	{
		const FVector D = Local - PupilRest[Index] - FVector(0, 0, 4.0f);
		const float Forward = FMath::Max(D.X, 40.0f);
		const float OY = FMath::Clamp(D.Y / Forward * 2.4f, -1.7f, 1.7f);
		const float OZ = FMath::Clamp(D.Z / Forward * 1.6f, -0.6f, 0.6f);
		Pupils[Index]->SetRelativeLocation(PupilRest[Index] + FVector(0, OY, OZ));
	}
	// Tears run while you stand in front of it.
	if (Tears.Num() > 0 && Distance < 500.0f && TearGrow < 14.0f)
	{
		TearGrow = FMath::Min(14.0f, TearGrow + DeltaSeconds * 1.2f);
		for (UStaticMeshComponent* Tear : Tears)
		{
			const FVector L = Tear->GetRelativeLocation();
			Tear->SetRelativeLocation(FVector(L.X, L.Y, TearTop - TearGrow * 0.5f));
			Tear->SetRelativeScale3D(FVector(0.004f, 0.012f, FMath::Max(0.001f, TearGrow / 100.0f)));
		}
	}
	// While you are not looking, sometimes the head tilts. You notice when you look back.
	const bool bSeen = FKamraNightmare::PlayerSees(this, GetActorLocation(), 0.75f, 1500.0f);
	if (bSeen)
	{
		if (bShifted && Unseen > 0.0f && Distance < 700.0f)
		{
			UGameplayStatics::PlaySoundAtLocation(this, FKamraNightmare::Sound(TEXT("SFX_Portrait_Turn")), GetActorLocation(), 0.6f);
		}
		Unseen = 0.0f;
	}
	else
	{
		Unseen += DeltaSeconds;
		if (Unseen > 3.0f && Distance < 900.0f && Head && FMath::FRand() < DeltaSeconds * 0.15f)
		{
			bShifted = !bShifted;
			Head->SetRelativeRotation(bShifted ? FRotator(0, bPainted ? 0.0f : FMath::FRandRange(-8.0f, 8.0f), FMath::FRandRange(-16.0f, 16.0f) * (bPainted ? 0.35f : 1.0f)) : FRotator::ZeroRotator);
			Unseen = 0.01f;
		}
	}
}

FText AKamraWatchingPortrait::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	if (bOnlyInMirrors)
	{
		return LOCTEXT("BareWall", "Touch the bare wall");
	}
	return LOCTEXT("PortraitPrompt", "Touch the portrait");
}

// ------------------------------------------------------------------ Bleeding wall

AKamraBleedingWall::AKamraBleedingWall()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKamraBleedingWall::BeginPlay()
{
	Super::BeginPlay();
	FRandomStream R(Seed);
	UStaticMesh* Cube = FKamraNightmare::Shape(TEXT("Cube"));
	UStaticMesh* Sphere = FKamraNightmare::Shape(TEXT("Sphere"));
	UMaterialInterface* Blood = FKamraNightmare::Mat(TEXT("MI_Blood"));
	UMaterialInterface* Dried = FKamraNightmare::Mat(TEXT("MI_Blood_Dried"));
	UMaterialInterface* DecalBase = FKamraNightmare::Mat(TEXT("M_BloodDecal"));
	// A splash of real blood: a splatter texture projected onto the wall or the floor, wet or old.
	auto Splash = [&](const FVector& At, const FRotator& Rot, float Size, float Darken, float Wet) -> UDecalComponent*
	{
		if (!DecalBase) { return nullptr; }
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(DecalBase, this);
		const int32 Which = R.RandRange(1, 6);
		if (UTexture* Tex = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Kamra/Textures/T_BloodSplat_%02d.T_BloodSplat_%02d"), Which, Which)))
		{
			M->SetTextureParameterValue(TEXT("Splat"), Tex);
		}
		M->SetScalarParameterValue(TEXT("Darken"), Darken);
		M->SetScalarParameterValue(TEXT("Wet"), Wet);
		UDecalComponent* D = NewObject<UDecalComponent>(this);
		D->SetupAttachment(GetRootComponent());
		D->SetDecalMaterial(M);
		D->DecalSize = FVector(6.0f, Size * 0.5f, Size * 0.5f);
		D->SetRelativeLocation(At);
		D->SetRelativeRotation(Rot);
		D->RegisterComponent();
		AddInstanceComponent(D);
		Held.Add(D);
		return D;
	};
	TArray<FVector2D> Wounds; // (along, height) where it comes out of the wall
	for (int32 Index = 0; Index < Runs; ++Index)
	{
		FRun Run;
		// Real runs are narrow (a finger's width or less), thicker where they start, with a bead at the tip.
		Run.Width = R.FRand() < 0.2f ? R.FRandRange(4.0f, 7.0f) : R.FRandRange(0.8f, 3.5f);
		const float Y = R.FRandRange(-Width * 0.5f, Width * 0.5f);
		const bool bFromWound = R.FRand() < 0.35f;
		const float Top = bFromWound ? R.FRandRange(Height * 0.4f, Height * 0.8f) : Height - 1.0f;
		Run.Top = Top;
		Run.Max = R.FRandRange(Top * 0.35f, Top - 2.0f);
		Run.Speed = R.FRandRange(3.0f, 14.0f) * SpeedScale;
		Run.Delay = R.FRandRange(0.0f, 25.0f) / SpeedScale;
		Run.Length = R.FRand() < 0.4f ? Run.Max * R.FRandRange(0.3f, 1.0f) : 0.0f; // some have been running a while
		const bool bOld = R.FRand() < 0.3f;
		Run.Mesh = FKamraNightmare::Part(this, GetRootComponent(), Cube, bOld ? Dried : Blood, FVector(0.4f, Y, Top), FVector(0.004f, Run.Width / 100.0f, 0.001f));
		if (Run.Mesh)
		{
			Held.Add(Run.Mesh);
			if (Sphere)
			{
				Run.Bead = FKamraNightmare::Part(this, GetRootComponent(), Sphere, bOld ? Dried : Blood, FVector(0.6f, Y, Top), FVector(0.012f, Run.Width * 1.5f / 100.0f, Run.Width * 2.2f / 100.0f));
				if (Run.Bead) { Held.Add(Run.Bead); }
			}
			RunList.Add(Run);
		}
		if (bFromWound && Run.Mesh)
		{
			Wounds.Add(FVector2D(Y, Top));
			if (!DecalBase)
			{
				// The wound: a dark split in the paper.
				FKamraNightmare::Part(this, GetRootComponent(), Cube, Dried, FVector(0.6f, Y, Top), FVector(0.008f, Run.Width / 60.0f, 0.03f), FRotator(0, 0, R.FRandRange(-30, 30)));
			}
		}
	}
	// Spatter where it came out (or high on the wall if nothing did), some of it old and brown, some still wet.
	if (Wounds.Num() == 0) { Wounds.Add(FVector2D(R.FRandRange(-Width * 0.3f, Width * 0.3f), Height * R.FRandRange(0.55f, 0.8f))); }
	for (const FVector2D& W : Wounds)
	{
		Splash(FVector(0.0f, W.X, W.Y), FRotator(0.0f, 180.0f, R.FRandRange(0.0f, 360.0f)), R.FRandRange(35.0f, 90.0f), R.FRandRange(0.25f, 0.5f), 1.0f);
		if (R.FRand() < 0.6f)
		{
			Splash(FVector(0.0f, W.X + R.FRandRange(-40.0f, 40.0f), W.Y + R.FRandRange(-30.0f, 30.0f)), FRotator(0.0f, 180.0f, R.FRandRange(0.0f, 360.0f)), R.FRandRange(20.0f, 50.0f), R.FRandRange(0.55f, 0.8f), 0.2f);
		}
	}
	// Old marks along the skirting, where it has happened before.
	for (int32 Index = R.RandRange(0, 2); Index > 0; --Index)
	{
		Splash(FVector(0.0f, R.FRandRange(-Width * 0.5f, Width * 0.5f), R.FRandRange(10.0f, 60.0f)), FRotator(0.0f, 180.0f, R.FRandRange(0.0f, 360.0f)), R.FRandRange(25.0f, 60.0f), 0.75f, 0.0f);
	}
	if (DecalBase)
	{
		PoolDecal = Splash(FVector(10.0f, 0.0f, 0.0f), FRotator(-90.0f, 0.0f, R.FRandRange(0.0f, 360.0f)), 1.0f, 0.4f, 1.0f);
	}
	else
	{
		Pool = FKamraNightmare::Part(this, GetRootComponent(), FKamraNightmare::Shape(TEXT("Cylinder")), Blood, FVector(20.0f, 0, 0.4f), FVector(0.01f, 0.01f, 0.004f));
	}
	FKamraNightmare::Loop(this, FKamraNightmare::Sound(TEXT("SFX_Blood_Drip_Loop")), 0.45f, 550.0f);
}

void AKamraBleedingWall::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	float Reached = 0.0f;
	for (FRun& Run : RunList)
	{
		if (Run.Delay > 0.0f)
		{
			Run.Delay -= DeltaSeconds;
			continue;
		}
		if (Run.Length < Run.Max)
		{
			const float Terror = 1.0f + 3.5f * AKamraFearDirector::Level(this);
			Run.Length = FMath::Min(Run.Max, Run.Length + Run.Speed * Terror * DeltaSeconds * (0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 1.7f + Run.Width)));
			const float Y = Run.Mesh->GetRelativeLocation().Y;
			Run.Mesh->SetRelativeLocation(FVector(0.4f, Y, Run.Top - Run.Length * 0.5f));
			Run.Mesh->SetRelativeScale3D(FVector(0.004f, Run.Width / 100.0f * (1.0f - 0.35f * Run.Length / FMath::Max(Run.Max, 1.0f)), Run.Length / 100.0f));
			if (Run.Bead) { Run.Bead->SetRelativeLocation(FVector(0.6f, Y, Run.Top - Run.Length)); }
		}
		if (Run.Length >= Run.Max - 1.0f && Run.Max > Height * 0.6f)
		{
			Reached += Run.Width;
		}
	}
	const float PoolMax = FMath::Min(Width, 180.0f);
	if ((Pool || PoolDecal) && Reached > 0.0f && PoolSize < PoolMax)
	{
		PoolSize = FMath::Min(PoolMax, PoolSize + DeltaSeconds * Reached * 0.08f);
		if (PoolDecal)
		{
			PoolDecal->DecalSize = FVector(6.0f, PoolSize * 0.5f, PoolSize * 0.35f);
			PoolDecal->SetRelativeLocation(FVector(PoolSize * 0.3f + 2.0f, 0.0f, 0.0f));
			PoolDecal->MarkRenderStateDirty();
		}
		else
		{
			Pool->SetRelativeScale3D(FVector(PoolSize * 0.6f / 100.0f, PoolSize / 100.0f, 0.004f));
			Pool->SetRelativeLocation(FVector(PoolSize * 0.3f + 2.0f, 0, 0.4f));
		}
	}
}

// ------------------------------------------------------------------ Writing

AKamraBloodWriting::AKamraBloodWriting()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	Text = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Text"));
	SetRootComponent(Text);
	Text->SetHorizontalAlignment(EHTA_Center);
	Text->SetVerticalAlignment(EVRTA_TextCenter);
	Text->SetTextRenderColor(FColor(92, 6, 8));
	Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Text->SetWorldSize(28.0f);
}

int32 AKamraBloodWriting::GlyphIndex(TCHAR C)
{
	static const FString Chars = TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789'.,-?!:");
	int32 Index = INDEX_NONE;
	Chars.FindChar(FChar::ToUpper(C), Index);
	return Index;
}

void AKamraBloodWriting::SetWords(const FText& InWords, float Size)
{
	Words = InWords;
	LetterSize = Size;
	float Fitted = Size;
	Text->SetText(FText::FromString(FString::Join(FitLines(InWords.ToString(), MaxWidth, MaxHeight, Fitted), TEXT("\n"))));
	Text->SetWorldSize(Fitted);
	if (HasActorBegunPlay())
	{
		BuildLetters();
	}
}

TArray<FString> AKamraBloodWriting::FitLines(const FString& InWords, float MaxW, float MaxH, float& Size)
{
	// Break at the writer's own line breaks, then wrap words to the width; shrink the letters until it all fits.
	TArray<FString> Given;
	InWords.ParseIntoArray(Given, TEXT("\n"), false);
	TArray<FString> Out;
	for (int32 Attempt = 0; Attempt < 12; ++Attempt)
	{
		const int32 PerLine = FMath::Max(4, FMath::FloorToInt(MaxW / (Size * 0.78f)));
		Out.Reset();
		int32 Longest = 0;
		for (const FString& Line : Given)
		{
			TArray<FString> WordsIn;
			Line.ParseIntoArrayWS(WordsIn);
			FString Current;
			for (const FString& Word : WordsIn)
			{
				if (!Current.IsEmpty() && Current.Len() + 1 + Word.Len() > PerLine) { Out.Add(Current); Current.Reset(); }
				Current = Current.IsEmpty() ? Word : Current + TEXT(" ") + Word;
			}
			Out.Add(Current);
		}
		for (const FString& L : Out) { Longest = FMath::Max(Longest, L.Len()); }
		const bool bFits = Longest * Size * 0.78f <= MaxW && Out.Num() * Size * 1.35f <= MaxH;
		if (bFits || Size <= 9.0f) { break; }
		Size *= 0.88f;
	}
	return Out;
}

void AKamraBloodWriting::BuildLetters()
{
	for (UStaticMeshComponent* L : Letters) { if (L) { L->DestroyComponent(); } }
	Letters.Reset();
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kamra/Materials/Surfaces/M_BloodGlyph.M_BloodGlyph"));
	UStaticMesh* Quad = FKamraNightmare::Shape(TEXT("Plane"));
	if (!Base || !Quad || Words.IsEmpty())
	{
		Text->SetHiddenInGame(false);
		return; // no font: the plain text stays
	}
	Text->SetHiddenInGame(true);
	float Fitted = LetterSize;
	const TArray<FString> Lines = FitLines(Words.ToString(), MaxWidth, MaxHeight, Fitted);
	const float Advance = Fitted * 0.78f, LineH = Fitted * 1.35f;
	const float Top = (Lines.Num() - 1) * LineH * 0.5f;
	FRandomStream R(GetTypeHash(Words.ToString()));
	for (int32 Row = 0; Row < Lines.Num(); ++Row)
	{
		const FString& Line = Lines[Row];
		const float Left = -(Line.Len() - 1) * Advance * 0.5f;
		for (int32 Col = 0; Col < Line.Len(); ++Col)
		{
			const int32 Glyph = GlyphIndex(Line[Col]);
			if (Glyph == INDEX_NONE)
			{
				continue;
			}
			// Each letter painted by hand: a little off the line, a little too big or too small, a little tilted.
			const FVector At(0.3f + Col * 0.01f, Left + Col * Advance + R.FRandRange(-0.06f, 0.06f) * Fitted, Top - Row * LineH + R.FRandRange(-0.08f, 0.08f) * Fitted);
			const float Scale = Fitted * 1.25f / 100.0f * R.FRandRange(0.92f, 1.1f);
			// The engine plane has U along its +X and V along its +Y, facing +Z: lay U along the reader's right (-Y),
			// V downwards (-Z) and the face into the room (+X), then tilt each letter a little about the wall normal.
			static const FQuat Upright = FRotationMatrix::MakeFromXY(FVector(0.0f, -1.0f, 0.0f), FVector(0.0f, 0.0f, -1.0f)).ToQuat();
			const FQuat Tilt(FVector::ForwardVector, FMath::DegreesToRadians(R.FRandRange(-7.0f, 7.0f)));
			UStaticMeshComponent* Letter = FKamraNightmare::Part(this, GetRootComponent(), Quad, nullptr, At, FVector(Scale), (Tilt * Upright).Rotator());
			if (!Letter)
			{
				continue;
			}
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, Letter);
			M->SetScalarParameterValue(TEXT("GlyphIndex"), (float)Glyph);
			M->SetScalarParameterValue(TEXT("SwapUV"), GlyphSwapUV);
			M->SetScalarParameterValue(TEXT("FlipU"), GlyphFlipU);
			M->SetScalarParameterValue(TEXT("FlipV"), GlyphFlipV);
			Letter->SetMaterial(0, M);
			Letter->SetCastShadow(false);
			Letter->SetVisibility(Text->IsVisible());
			Letters.Add(Letter);
		}
	}
}

void AKamraBloodWriting::ShowForFlash(bool bOn)
{
	Text->SetVisibility(bOn, true);
}

void AKamraBloodWriting::BeginPlay()
{
	Super::BeginPlay();
	if (bAppearsUnseen || bFlashOnly)
	{
		Text->SetVisibility(false, true);
	}
	BuildLetters();
}

void AKamraBloodWriting::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bAppearsUnseen)
	{
		SetActorTickEnabled(false);
		return;
	}
	FVector Eye; FRotator View;
	if (!FKamraNightmare::PlayerView(this, Eye, View))
	{
		return;
	}
	const float Distance = FVector::Dist(Eye, GetActorLocation());
	const bool bSees = FKamraNightmare::PlayerSees(this, GetActorLocation(), 0.5f, 1200.0f);
	if (!bShown)
	{
		if (Distance < 800.0f && !bSees && !FKamraNightmare::PlayerSees(this, GetActorLocation(), 0.0f, 1200.0f))
		{
			bShown = true; // written while your back was turned
			Text->SetVisibility(true, true);
		}
	}
	else if (bSees && Seen <= 0.0f)
	{
		Seen = 1.0f;
		FKamraFractureFX::Pulse(this, 0.25f);
		SetActorTickEnabled(false);
	}
}

// ------------------------------------------------------------------ Watchers

AKamraWatcher::AKamraWatcher()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetRootComponent());
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKamraWatcher::SetMesh(UStaticMesh* Mesh, UMaterialInterface* Override)
{
	Body->SetStaticMesh(Mesh);
	Body->SetRelativeRotation(FRotator(0, MeshYaw, 0));
	if (Override)
	{
		for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
		{
			Body->SetMaterial(Slot, Override);
		}
	}
}

void AKamraWatcher::Startle(const FVector& Towards)
{
	const FVector Flat(Towards.X - GetActorLocation().X, Towards.Y - GetActorLocation().Y, 0.0f);
	SetActorRotation(FRotator(0, Flat.Rotation().Yaw, 0));
	if (!RestMesh) { RestMesh = Body->GetStaticMesh(); }
	if (RestMesh)
	{
		if (UStaticMesh* Up = FKamraNightmare::KitMesh(*(RestMesh->GetName() + TEXT("_Raised"))))
		{
			Body->SetStaticMesh(Up);
		}
	}
	Raised = 2.5f;
	Cooldown = 3.0f;
}

void AKamraWatcher::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Raised > 0.0f)
	{
		Raised -= DeltaSeconds;
		if (Raised <= 0.0f && RestMesh) { Body->SetStaticMesh(RestMesh); }
	}
	FVector Eye; FRotator View;
	if (!FKamraNightmare::PlayerView(this, Eye, View))
	{
		return;
	}
	const FVector Here = GetActorLocation();
	const FVector Flat(Eye.X - Here.X, Eye.Y - Here.Y, 0.0f);
	const float Distance = Flat.Size();
	if (Distance > 2000.0f)
	{
		return;
	}
	const bool bSeen = FKamraNightmare::PlayerSees(this, Here + FVector(0, 0, 120), 0.45f, 2000.0f) ||
		FKamraNightmare::PlayerSees(this, Here + FVector(0, 0, 40), 0.45f, 2000.0f);
	if (bSeen)
	{
		if (bMovedSinceSeen && Distance < 900.0f && FMath::FRand() < 0.5f)
		{
			UGameplayStatics::PlaySoundAtLocation(this, FKamraNightmare::Sound(TEXT("SFX_Portrait_Turn")), Here + FVector(0, 0, 150), 0.5f);
			if (Distance < 450.0f)
			{
				FKamraFractureFX::Pulse(this, 0.3f);
			}
		}
		bMovedSinceSeen = false;
		Unseen = 0.0f;
		return;
	}
	Unseen += DeltaSeconds;
	Cooldown -= DeltaSeconds;
	if (Unseen < 1.0f || Cooldown > 0.0f)
	{
		return;
	}
	Cooldown = FMath::FRandRange(2.5f, 6.0f);
	SetActorRotation(FRotator(0, Flat.Rotation().Yaw, 0)); // it is facing you now
	bMovedSinceSeen = true;
	if (Distance > MinDistance + 100.0f && FMath::FRand() < 0.55f)
	{
		const float Step = FMath::Min(FMath::FRandRange(80.0f, 170.0f), Distance - MinDistance);
		FVector Next = Here + Flat.GetSafeNormal() * Step;
		Next.X = FMath::Clamp(Next.X, Home.Min.X, Home.Max.X);
		Next.Y = FMath::Clamp(Next.Y, Home.Min.Y, Home.Max.Y);
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		const bool bBlocked = GetWorld()->OverlapAnyTestByObjectType(Next + FVector(0, 0, 90), FQuat::Identity, Objects, FCollisionShape::MakeCapsule(28.0f, 70.0f));
		if (!bBlocked)
		{
			SetActorLocation(Next);
		}
	}
}

// ------------------------------------------------------------------ Chalk outlines

AKamraChalkOutline::AKamraChalkOutline()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKamraChalkOutline::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kamra/Materials/Surfaces/M_Chalk.M_Chalk"));
	const FString TexName = FString::Printf(TEXT("T_ChalkOutline_%02d"), FMath::Clamp(Variant, 1, 3));
	UTexture* Tex = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Kamra/Textures/%s.%s"), *TexName, *TexName));
	if (!Base || !Tex)
	{
		return;
	}
	// Painted on the floor: a flat quad a whisker above it, never in the way.
	if (UStaticMeshComponent* Quad = FKamraNightmare::Part(this, GetRootComponent(), FKamraNightmare::Shape(TEXT("Plane")), nullptr, FVector(0, 0, 0.6f), FVector(Size / 100.0f)))
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, Quad);
		M->SetTextureParameterValue(TEXT("Chalk"), Tex);
		Quad->SetMaterial(0, M);
		Quad->SetCastShadow(false);
	}
	// The little numbered markers the police left: folded white cards beside the outline.
	FRandomStream R(GetTypeHash(GetActorLocation()));
	UStaticMesh* Cube = FKamraNightmare::Shape(TEXT("Cube"));
	UMaterialInterface* Card = FKamraNightmare::Mat(TEXT("MI_Paper_Cream"));
	for (int32 K = 0; K < 3; ++K)
	{
		const float A = R.FRandRange(0.0f, 2.0f * PI);
		const FVector At(FMath::Cos(A) * Size * 0.42f, FMath::Sin(A) * Size * 0.42f, 0.0f);
		const FRotator Turn(0, R.FRandRange(0, 360), 0);
		FKamraNightmare::Part(this, GetRootComponent(), Cube, Card, At + FVector(0, 0, 4.5f), FVector(0.08f, 0.1f, 0.09f), Turn + FRotator(0, 0, 18.0f));
		UTextRenderComponent* Num = NewObject<UTextRenderComponent>(this);
		Num->SetupAttachment(GetRootComponent());
		Num->SetRelativeLocationAndRotation(At + Turn.RotateVector(FVector(4.6f, 0, 4.0f)), Turn);
		Num->SetText(FText::AsNumber(FirstMarker + K));
		Num->SetTextRenderColor(FColor(20, 20, 20));
		Num->SetWorldSize(6.0f);
		Num->SetHorizontalAlignment(EHTA_Center);
		Num->SetVerticalAlignment(EVRTA_TextCenter);
		Num->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Num->RegisterComponent();
		AddInstanceComponent(Num);
	}
}

// ------------------------------------------------------------------ Flash

AKamraFlashBulb::AKamraFlashBulb()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKamraFlashBulb::BeginPlay()
{
	Super::BeginPlay();
	Flash = NewObject<UPointLightComponent>(this);
	Flash->SetupAttachment(GetRootComponent());
	Flash->SetIntensityUnits(ELightUnits::Candelas);
	Flash->SetIntensity(0.0f);
	Flash->SetAttenuationRadius(1600.0f);
	Flash->SetLightColor(FLinearColor(0.95f, 0.97f, 1.0f));
	Flash->SetCastShadows(true);
	Flash->RegisterComponent();
	AddInstanceComponent(Flash);
	Figure = FKamraNightmare::Part(this, GetRootComponent(), FKamraNightmare::KitMesh(TEXT("SM_Familiar")), nullptr, FVector::ZeroVector, FVector::OneVector);
	if (Figure)
	{
		Figure->SetVisibility(false);
		Figure->SetUsingAbsoluteLocation(true);
		Figure->SetUsingAbsoluteRotation(true);
	}
	Next = FMath::FRandRange(6.0f, 10.0f);
}

void AKamraFlashBulb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Lit > 0.0f)
	{
		Lit -= DeltaSeconds;
		if (Lit <= 0.0f)
		{
			Flash->SetIntensity(0.0f);
			for (TActorIterator<AKamraBloodWriting> It(GetWorld()); It; ++It) { if (It->bFlashOnly) { It->ShowForFlash(false); } }
			if (Figure) { Figure->SetVisibility(false); }
		}
		return;
	}
	Next -= DeltaSeconds;
	if (Next > 0.55f)
	{
		return;
	}
	if (Next > 0.0f)
	{
		if (Next + DeltaSeconds > 0.55f)
		{
			UGameplayStatics::PlaySound2D(this, FKamraNightmare::Sound(TEXT("SFX_Camera_Flash")), 0.8f); // the whine first
		}
		return;
	}
	FVector Eye; FRotator View;
	if (!FKamraNightmare::PlayerView(this, Eye, View))
	{
		Next = 5.0f;
		return;
	}
	Next = FMath::FRandRange(7.0f, 14.0f);
	Lit = 0.22f;
	for (TActorIterator<AKamraBloodWriting> It(GetWorld()); It; ++It) { if (It->bFlashOnly) { It->ShowForFlash(true); } }
	Flash->SetWorldLocation(Eye + View.Vector() * 120.0f + FVector(0, 0, 30));
	Flash->SetIntensity(3500.0f);
	// In the flash, a man in a grey coat. Closer every frame.
	const float Distances[] = { 900.0f, 720.0f, 540.0f, 380.0f, 260.0f };
	const float Dist = Distances[Count % UE_ARRAY_COUNT(Distances)];
	++Count;
	const FVector Flat = FRotator(0, View.Yaw, 0).Vector();
	const FVector Spot = Eye + Flat * Dist;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KamraFlash), false, this);
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0)) { Params.AddIgnoredActor(Pawn); }
	const bool bClear = !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Spot, ECC_Visibility, Params);
	FHitResult Floor;
	if (Figure && bClear && GetWorld()->LineTraceSingleByChannel(Floor, Spot, Spot - FVector(0, 0, 400), ECC_Visibility, Params))
	{
		Figure->SetWorldLocationAndRotation(Floor.ImpactPoint, FRotator(0, (-Flat).Rotation().Yaw - 90.0f, 0));
		Figure->SetVisibility(true);
		if (Dist < 400.0f)
		{
			FKamraFractureFX::Pulse(this, 0.5f);
		}
	}
}

// ------------------------------------------------------------------ Breathing wall

AKamraBreathingWall::AKamraBreathingWall()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.03f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKamraBreathingWall::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Cube = FKamraNightmare::Shape(TEXT("Cube"));
	UMaterialInterface* Flesh = FKamraNightmare::Mat(TEXT("MI_Flesh"));
	Skin = FKamraNightmare::Part(this, GetRootComponent(), Cube, Flesh, FVector(2.0f, 0, Height * 0.5f), FVector(0.04f, Width / 100.0f, Height / 100.0f));
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const float Z = Height * (0.18f + Index * 0.13f);
		if (UStaticMeshComponent* Rib = FKamraNightmare::Part(this, GetRootComponent(), FKamraNightmare::Shape(TEXT("Cylinder")), Flesh,
			FVector(4.0f, 0, Z), FVector(0.06f, 0.06f, Width * 0.9f / 100.0f), FRotator(0, 0, 90)))
		{
			Ribs.Add(Rib);
		}
	}
	FKamraNightmare::Loop(this, FKamraNightmare::Sound(TEXT("SFX_Wall_Breath_Loop")), 0.8f, 700.0f);
}

void AKamraBreathingWall::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	const float Phase = FMath::Fmod(Time, 8.0f) / 8.0f;
	const float In = Phase < 0.45f ? FMath::Sin(Phase / 0.45f * PI * 0.5f) : FMath::Cos((Phase - 0.45f) / 0.55f * PI * 0.5f); // in, then a long out
	const float Depth = 4.0f + 16.0f * In;
	if (Skin)
	{
		Skin->SetRelativeLocation(FVector(Depth * 0.5f, 0, Height * 0.5f));
		Skin->SetRelativeScale3D(FVector(Depth / 100.0f, Width / 100.0f * (1.0f + 0.02f * In), Height / 100.0f));
	}
	for (UStaticMeshComponent* Rib : Ribs)
	{
		const FVector L = Rib->GetRelativeLocation();
		Rib->SetRelativeLocation(FVector(Depth + 1.0f, L.Y, L.Z));
	}
}

// ------------------------------------------------------------------ Mirror

namespace KamraMirrorLocal
{
	TWeakObjectPtr<AKamraMirror> GLive;
}

AKamraMirror::AKamraMirror()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // after the camera has moved this frame
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(6.0f, 35.0f, 50.0f));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AKamraMirror::BeginPlay()
{
	Super::BeginPlay();
	Volume->SetBoxExtent(FVector(6.0f, Size.X * 0.5f, Size.Y * 0.5f));
	UStaticMesh* Cube = FKamraNightmare::Shape(TEXT("Cube"));
	DeadMaterial = FKamraNightmare::Mat(TEXT("MI_Mirror_Glass"));
	Glass = FKamraNightmare::Part(this, GetRootComponent(), Cube, DeadMaterial, FVector(0.6f, 0, 0), FVector(0.01f, Size.X / 100.0f, Size.Y / 100.0f));
	if (bFrame)
	{
		UMaterialInterface* Gilt = FKamraNightmare::Mat(TEXT("MI_Gilt")) ? FKamraNightmare::Mat(TEXT("MI_Gilt")) : FKamraNightmare::Mat(TEXT("MI_Brass"));
		const float W = Size.X, H = Size.Y;
		FKamraNightmare::Part(this, GetRootComponent(), Cube, Gilt, FVector(1.5f, 0, H * 0.5f + 3.0f), FVector(0.03f, (W + 12.0f) / 100.0f, 0.06f));
		FKamraNightmare::Part(this, GetRootComponent(), Cube, Gilt, FVector(1.5f, 0, -H * 0.5f - 3.0f), FVector(0.03f, (W + 12.0f) / 100.0f, 0.06f));
		FKamraNightmare::Part(this, GetRootComponent(), Cube, Gilt, FVector(1.5f, W * 0.5f + 3.0f, 0), FVector(0.03f, 0.06f, H / 100.0f));
		FKamraNightmare::Part(this, GetRootComponent(), Cube, Gilt, FVector(1.5f, -W * 0.5f - 3.0f, 0), FVector(0.03f, 0.06f, H / 100.0f));
	}
	if (Lines.Num() == 0)
	{
		const int32 Stage = FKamraStory::Stage(this);
		if (Stage <= 0)
		{
			Lines = { LOCTEXT("MirrorA0", "You look tired. Older than you remember being."), LOCTEXT("MirrorA1", "Just you, and the room behind you.") };
		}
		else if (Stage <= 2)
		{
			Lines = { LOCTEXT("MirrorB0", "You stop moving. Your reflection stops a moment after you do."), LOCTEXT("MirrorB1", "Behind your reflection, a door is open. Behind you, it is shut.") };
		}
		else
		{
			Lines = { LOCTEXT("MirrorC0", "For a moment the reflection is wearing a hospital gown. It is smiling. You are not."),
				LOCTEXT("MirrorC1", "In the glass, someone very tall is standing behind you in a bell captain's cap. You do not turn round.") };
		}
	}
}

void AKamraMirror::EndPlay(const EEndPlayReason::Type Reason)
{
	if (KamraMirrorLocal::GLive.Get() == this)
	{
		KamraMirrorLocal::GLive.Reset();
	}
	Super::EndPlay(Reason);
}

float AKamraMirror::Score() const
{
	FVector Eye; FRotator View;
	if (!FKamraNightmare::PlayerView(this, Eye, View) || !GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer)
	{
		return -1.0f;
	}
	const FVector P = GetActorLocation();
	const FVector N = GetActorForwardVector();
	const float Front = FVector::DotProduct(Eye - P, N);
	const float Distance = FVector::Dist(Eye, P);
	if (Front < 15.0f || Distance > 900.0f)
	{
		return -1.0f;
	}
	if (FVector::DotProduct(View.Vector(), (P - Eye).GetSafeNormal()) < 0.25f)
	{
		return -1.0f;
	}
	return 1000.0f - Distance;
}

void AKamraMirror::SetLive(bool bOn)
{
	if (bOn == bLive || !Glass)
	{
		return;
	}
	bLive = bOn;
	if (bOn)
	{
		if (!Capture)
		{
			UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kamra/Materials/Surfaces/M_Mirror_Capture.M_Mirror_Capture"));
			FVector2D ViewSize(1280.0f, 720.0f);
			if (GEngine && GEngine->GameViewport)
			{
				GEngine->GameViewport->GetViewportSize(ViewSize);
			}
			if (!Base || ViewSize.X < 16.0f)
			{
				bLive = false;
				return;
			}
			Target = NewObject<UTextureRenderTarget2D>(this);
			Target->RenderTargetFormat = RTF_RGBA8;
			Target->ClearColor = FLinearColor::Black;
			// Full resolution (capped at 1920 wide for memory): a mirror should be as sharp as the room it shows.
			const float Fit = FMath::Min(1.0f, 1920.0f / ViewSize.X);
			Target->InitAutoFormat(FMath::Max(64, (int32)(ViewSize.X * Fit)), FMath::Max(64, (int32)(ViewSize.Y * Fit)));
			Target->UpdateResourceImmediate(true);
			Capture = NewObject<USceneCaptureComponent2D>(this);
			Capture->SetupAttachment(GetRootComponent());
			Capture->SetUsingAbsoluteLocation(true);
			Capture->SetUsingAbsoluteRotation(true);
			Capture->bCaptureEveryFrame = false;
			Capture->bCaptureOnMovement = false;
			Capture->bAlwaysPersistRenderingState = true;
			Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
			Capture->TextureTarget = Target;
			Capture->bEnableClipPlane = true;
			Capture->HiddenActors.Add(this); // never see its own glass (it would only show itself: black)
			// A capture has no eye adaptation of its own: pin it where your eyes settle in a dark room (EV100 1),
			// or everything but the bulbs is black.
			Capture->PostProcessSettings.bOverride_AutoExposureMinBrightness = true;
			Capture->PostProcessSettings.AutoExposureMinBrightness = 1.0f;
			Capture->PostProcessSettings.bOverride_AutoExposureMaxBrightness = true;
			Capture->PostProcessSettings.AutoExposureMaxBrightness = 1.0f;
			Capture->PostProcessSettings.bOverride_AutoExposureBias = true;
			Capture->PostProcessSettings.AutoExposureBias = 2.0f;   // matched by eye against the main view
			Capture->PostProcessBlendWeight = 1.0f;
			// Clear glass: none of the camera's grain, blur, vignette or fringing goes into the reflection (the main
			// view adds its own on top when you look at it).
			Capture->ShowFlags.SetMotionBlur(false);
			Capture->ShowFlags.SetDepthOfField(false);
			Capture->ShowFlags.SetGrain(false);
			Capture->ShowFlags.SetVignette(false);
			Capture->ShowFlags.SetSceneColorFringe(false);
			Capture->ShowFlags.SetLensFlares(false);
			Capture->PostProcessSettings.bOverride_FilmGrainIntensity = true;
			Capture->PostProcessSettings.FilmGrainIntensity = 0.0f;
			Capture->PostProcessSettings.bOverride_VignetteIntensity = true;
			Capture->PostProcessSettings.VignetteIntensity = 0.0f;
			Capture->PostProcessSettings.bOverride_SceneFringeIntensity = true;
			Capture->PostProcessSettings.SceneFringeIntensity = 0.0f;
			Capture->PostProcessSettings.bOverride_MotionBlurAmount = true;
			Capture->PostProcessSettings.MotionBlurAmount = 0.0f;
			Capture->RegisterComponent();
			AddInstanceComponent(Capture);
			// You see yourself: the reflection body, not the first-person arms or the template mannequin.
			if (ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				// The animated body (dressed as Daniel) is the reflection; without one, the statue body is.
				if (!Player->GetMesh() || !Player->GetMesh()->GetSkeletalMeshAsset())
				{
					Capture->HideComponent(Player->GetMesh());
				}
			}
			LiveMaterial = UMaterialInstanceDynamic::Create(Base, this);
			LiveMaterial->SetTextureParameterValue(TEXT("Capture"), Target);
			LiveMaterial->SetScalarParameterValue(TEXT("Silver"), 0.96f); // good silvering: barely darker than the room
		}
		Glass->SetMaterial(0, LiveMaterial);
		UE_LOG(LogKamra, Display, TEXT("Mirror %s live (%dx%d)."), *GetName(), Target ? Target->SizeX : 0, Target ? Target->SizeY : 0);
	}
	else
	{
		Glass->SetMaterial(0, DeadMaterial);
	}
}

void AKamraMirror::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	using namespace KamraMirrorLocal;
	const float Mine = Score();
	AKamraMirror* Current = GLive.Get();
	if (Current != this)
	{
		if (Mine > 0.0f && (!Current || Current->Score() < Mine - 50.0f))
		{
			if (Current) { Current->SetLive(false); }
			GLive = this;
			SetLive(true);
		}
		else if (bLive)
		{
			SetLive(false);
		}
		return;
	}
	if (Mine <= 0.0f)
	{
		SetLive(false);
		GLive.Reset();
		return;
	}
	if (!bLive || !Capture)
	{
		return;
	}
	// Deep in the Fracture the reflection lags: it only catches up with you now and then.
	const float Fracture = FKamraStory::Fracture(this);
	Lag -= DeltaSeconds;
	if (Lag > 0.0f)
	{
		return;
	}
	Lag = Fracture > 0.45f ? FMath::FRandRange(0.0f, 0.35f) * Fracture : 0.0f;

	FVector Eye; FRotator View;
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!FKamraNightmare::PlayerView(this, Eye, View) || !PC)
	{
		return;
	}
	const FVector P = Glass->GetComponentLocation();
	const FVector N = GetActorForwardVector();
	auto Reflect = [&N](const FVector& V) { return V - 2.0f * FVector::DotProduct(V, N) * N; };
	const FVector MirroredEye = Eye - 2.0f * FVector::DotProduct(Eye - P, N) * N;
	const FRotationMatrix Basis(View);
	const FVector Forward = Reflect(Basis.GetUnitAxis(EAxis::X));
	const FVector Up = Reflect(Basis.GetUnitAxis(EAxis::Z));
	Capture->SetWorldLocationAndRotation(MirroredEye, FRotationMatrix::MakeFromXZ(Forward, Up).Rotator());
	Capture->FOVAngle = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetFOVAngle() : 90.0f;
	Capture->ClipPlaneBase = P;
	Capture->ClipPlaneNormal = N;
	// The reflected camera stands behind the wall. Clip everything nearer than the glass (the clip plane alone needs a
	// project setting we do not change), so it sees the room in front of the mirror and not the back of the wall.
	float Nearest = TNumericLimits<float>::Max();
	const FVector Right = GetActorRightVector() * Size.X * 0.5f * GetActorScale3D().Y;
	const FVector UpV = GetActorUpVector() * Size.Y * 0.5f * GetActorScale3D().Z;
	for (const FVector& Corner : { P + Right + UpV, P + Right - UpV, P - Right + UpV, P - Right - UpV })
	{
		Nearest = FMath::Min(Nearest, FVector::DotProduct(Corner - MirroredEye, Forward));
	}
	Capture->bOverride_CustomNearClippingPlane = true;
	Capture->CustomNearClippingPlane = FMath::Max(1.0f, Nearest - 1.0f);
	Capture->CaptureScene();
	// QA: -KamraMirrorDump writes what the live mirror sees, once.
	static bool bDumped = false;
	if (!bDumped && FParse::Param(FCommandLine::Get(), TEXT("KamraMirrorDump")) && FVector::Dist(Eye, P) < 260.0f && ++DumpFrames > 30)
	{
		bDumped = true;
		UKismetRenderingLibrary::ExportRenderTarget(this, Target, FPaths::ProjectSavedDir() / TEXT("Screenshots"), TEXT("mirror_rt.png"));
		UE_LOG(LogKamra, Display, TEXT("Mirror: dumped render target (near %.1f, fov %.1f)."), Capture->CustomNearClippingPlane, Capture->FOVAngle);
	}
}

FText AKamraMirror::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return LOCTEXT("MirrorPrompt", "Look in the mirror");
}

void AKamraMirror::Interact_Implementation(AActor* Interactor)
{
	if (Lines.Num() > 0)
	{
		AKamraHUD::ShowMessageFor(Interactor, Lines[FMath::Min(Uses, Lines.Num() - 1)], 5.0f);
		if (Uses > 0) { FKamraFractureFX::Pulse(this, 0.3f); }
		++Uses;
	}
}

#undef LOCTEXT_NAMESPACE
