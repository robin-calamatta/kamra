// KAMRA — spawns level geometry at runtime (procedural expeditions). Mirrors the editor level builder's helpers.

#include "World/KamraRuntimeBuilder.h"
#include "Kamra.h"
#include "EngineUtils.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Interaction/KamraDoor.h"
#include "Interaction/KamraPickup.h"
#include "Materials/MaterialInterface.h"
#include "Sound/AmbientSound.h"
#include "Sound/SoundBase.h"

namespace
{
	template <typename T>
	void LoadFolder(const TCHAR* Path, TMap<FName, T*>& Out)
	{
		FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
#if WITH_EDITOR
		// Editor sessions (including -game) may still be scanning; cooked builds ship a complete registry.
		Registry.Get().ScanPathsSynchronous({ TEXT("/Game/Kamra") }, /*bForceRescan*/ false);
#endif
		TArray<FAssetData> Assets;
		Registry.Get().GetAssetsByPath(FName(Path), Assets, /*bRecursive*/ true);
		for (const FAssetData& Data : Assets)
		{
			if (Data.IsInstanceOf(T::StaticClass()))
			{
				if (T* Asset = Cast<T>(Data.GetAsset()))
				{
					Out.Add(Data.AssetName, Asset);
				}
			}
		}
	}

	AStaticMeshActor* SpawnMeshActor(UWorld* World, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, Rotation, Params);
		if (Actor)
		{
			Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		}
		return Actor;
	}
}

// ------------------------------------------------------------------ Kit

void FKamraRuntimeKit::LoadAll()
{
	Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	LoadFolder<UStaticMesh>(TEXT("/Game/Kamra/Meshes"), Meshes);
	LoadFolder<UMaterialInterface>(TEXT("/Game/Kamra/Materials/Surfaces"), Mats);
	LoadFolder<USoundBase>(TEXT("/Game/Kamra/Audio"), Sounds);
	if (const UStaticMesh* Wall = Mesh(TEXT("SM_Wall_4x3_Plain")))
	{
		bFrontPlusY = Wall->GetBoundingBox().GetCenter().Y > 0.0;
	}
}

UStaticMesh* FKamraRuntimeKit::Mesh(const TCHAR* Name) const
{
	UStaticMesh* const* Found = Meshes.Find(FName(Name));
	return Found ? *Found : nullptr;
}

UMaterialInterface* FKamraRuntimeKit::Mat(const TCHAR* Name) const
{
	UMaterialInterface* const* Found = Mats.Find(FName(Name));
	return Found ? *Found : nullptr;
}

USoundBase* FKamraRuntimeKit::Sound(const TCHAR* Name) const
{
	USoundBase* const* Found = Sounds.Find(FName(Name));
	return Found ? *Found : nullptr;
}

// ------------------------------------------------------------------ Builder

AStaticMeshActor* FKamraRuntimeBuilder::Box(const FVector& Center, const FVector& Size, UMaterialInterface* Material, const FRotator& Rotation) const
{
	AStaticMeshActor* Actor = SpawnMeshActor(World, Kit->Cube, Center, Rotation);
	if (Actor)
	{
		Actor->SetActorScale3D(Size / 100.0f);
		if (Material)
		{
			Actor->GetStaticMeshComponent()->SetMaterial(0, Material);
		}
	}
	return Actor;
}

void FKamraRuntimeBuilder::Wall(bool bAlongY, float Fixed, float A, float B, float Height, TArray<FGap> Gaps, UMaterialInterface* Material) const
{
	Gaps.Sort([](const FGap& L, const FGap& R) { return L.Center < R.Center; });
	UMaterialInterface* Base = Kit->Mat(TEXT("MI_Wood_WalnutDark"));
	auto Segment = [&](float From, float To, float ZFrom, float ZTo, bool bBaseboard)
	{
		if (To - From <= 1.0f || ZTo - ZFrom <= 1.0f)
		{
			return;
		}
		const float Mid = (From + To) * 0.5f;
		const float ZMid = (ZFrom + ZTo) * 0.5f;
		const FVector Center = bAlongY ? FVector(Fixed, Mid, ZMid) : FVector(Mid, Fixed, ZMid);
		const FVector Size = bAlongY ? FVector(WallThickness, To - From, ZTo - ZFrom) : FVector(To - From, WallThickness, ZTo - ZFrom);
		Box(Center, Size, Material);
		if (bBaseboard)
		{
			const FVector BaseCenter = bAlongY ? FVector(Fixed, Mid, 7.5f) : FVector(Mid, Fixed, 7.5f);
			const FVector BaseSize = bAlongY ? FVector(WallThickness + 4.0f, To - From, 15.0f) : FVector(To - From, WallThickness + 4.0f, 15.0f);
			Box(BaseCenter, BaseSize, Base);
		}
	};
	float Cursor = A;
	for (const FGap& Gap : Gaps)
	{
		const float GapFrom = Gap.Center - Gap.Width * 0.5f;
		const float GapTo = Gap.Center + Gap.Width * 0.5f;
		Segment(Cursor, GapFrom, 0.0f, Height, true);
		Segment(GapFrom, GapTo, Gap.Height, Height, false);
		Cursor = GapTo;
	}
	Segment(Cursor, B, 0.0f, Height, true);
}

void FKamraRuntimeBuilder::FloorAndCeiling(const FVector2D& Min, const FVector2D& Max, float Height, UMaterialInterface* Floor, UMaterialInterface* Ceiling) const
{
	const FVector2D Size = Max - Min;
	const FVector2D Mid = (Min + Max) * 0.5f;
	Box(FVector(Mid.X, Mid.Y, -10.0f), FVector(Size.X, Size.Y, 20.0f), Floor);
	Box(FVector(Mid.X, Mid.Y, Height + 10.0f), FVector(Size.X, Size.Y, 20.0f), Ceiling);
}

FRotator FKamraRuntimeBuilder::Facing(float FacingYaw) const
{
	return FRotator(0.0f, FacingYaw - (Kit->bFrontPlusY ? 90.0f : -90.0f), 0.0f);
}

AStaticMeshActor* FKamraRuntimeBuilder::Prop(UStaticMesh* Mesh, const FVector& Anchor, float FacingYaw, bool bCentred, const FVector& Scale) const
{
	if (!Mesh)
	{
		return nullptr;
	}
	const FRotator Rotation = Facing(FacingYaw);
	const FBox Bounds = Mesh->GetBoundingBox();
	const float BackY = Kit->bFrontPlusY ? Bounds.Min.Y : Bounds.Max.Y;
	const FVector LocalAnchor = FVector(Bounds.GetCenter().X, bCentred ? Bounds.GetCenter().Y : BackY, Bounds.Min.Z) * Scale;
	AStaticMeshActor* Actor = SpawnMeshActor(World, Mesh, Anchor - Rotation.RotateVector(LocalAnchor), Rotation);
	if (Actor)
	{
		Actor->SetActorScale3D(Scale);
	}
	return Actor;
}

APointLight* FKamraRuntimeBuilder::Light(const FVector& Location, float Intensity, const FLinearColor& Color, float Radius) const
{
	APointLight* Light = World->SpawnActor<APointLight>(Location, FRotator::ZeroRotator);
	if (Light)
	{
		UPointLightComponent* Comp = Cast<UPointLightComponent>(Light->GetLightComponent());
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetIntensityUnits(ELightUnits::Candelas);
		Comp->SetIntensity(Intensity);
		Comp->SetLightColor(Color);
		Comp->SetAttenuationRadius(Radius);
		Comp->SetSourceRadius(6.0f);
	}
	return Light;
}

AAmbientSound* FKamraRuntimeBuilder::Ambient(USoundBase* Sound, const FVector& Location, float InnerRadius, float Falloff, float Volume, bool bSpatialise) const
{
	if (!Sound)
	{
		return nullptr;
	}
	AAmbientSound* Ambient = World->SpawnActor<AAmbientSound>(Location, FRotator::ZeroRotator);
	if (!Ambient)
	{
		return nullptr;
	}
	UAudioComponent* Audio = Ambient->GetAudioComponent();
	Audio->SetSound(Sound);
	Audio->SetVolumeMultiplier(Volume);
	Audio->bOverrideAttenuation = true;
	Audio->AttenuationOverrides.bAttenuate = true;
	Audio->AttenuationOverrides.bSpatialize = bSpatialise;
	Audio->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(InnerRadius, 0.0f, 0.0f);
	Audio->AttenuationOverrides.FalloffDistance = Falloff;
	Audio->Play();
	return Ambient;
}

AKamraDoor* FKamraRuntimeBuilder::Door(bool bWallAlongY, float WallFixed, float GapCenter) const
{
	// Kit frame pivot: opening bottom-left on the wall's back plane; leaf hinge 2.25 cm in, 7 cm forward.
	const FRotator Rotation = bWallAlongY ? Facing(180.0f) : Facing(90.0f);
	const float Side = Kit->bFrontPlusY ? 1.0f : -1.0f;
	const FVector FrameOrigin = bWallAlongY
		? FVector(WallFixed + WallThickness * 0.5f + 2.0f, GapCenter - 48.0f, 0.0f)
		: FVector(GapCenter - 48.0f, WallFixed - WallThickness * 0.5f - 2.0f, 0.0f);
	if (UStaticMesh* FrameMesh = Kit->Mesh(TEXT("SM_DoorFrame_1x2p2")))
	{
		SpawnMeshActor(World, FrameMesh, FrameOrigin, Rotation);
	}
	const FVector Hinge = FrameOrigin + Rotation.RotateVector(FVector(2.25f, 7.0f * Side, 0.0f));
	AKamraDoor* Door = World->SpawnActor<AKamraDoor>(Hinge, Rotation);
	if (Door)
	{
		if (UStaticMesh* Leaf = Kit->Mesh(TEXT("SM_Door_Leaf")))
		{
			Door->LeafMesh->SetStaticMesh(Leaf);
			Door->LeafMesh->SetRelativeLocation(FVector::ZeroVector);
			Door->LeafMesh->SetRelativeScale3D(FVector::OneVector);
		}
		Door->OpenSound = Kit->Sound(TEXT("SFX_Door_Open"));
		Door->CloseSound = Kit->Sound(TEXT("SFX_Door_Close"));
		Door->LockedSound = Kit->Sound(TEXT("SFX_Door_Locked_Rattle"));
		Door->UnlockSound = Kit->Sound(TEXT("SFX_Door_Unlock"));
	}
	return Door;
}

AKamraPickup* FKamraRuntimeBuilder::Pickup(UStaticMesh* Mesh, const FVector& BottomCentre, float Yaw, const FGameplayTag& Tag, const FText& Name, const FText& Description, bool bEvidence, bool bStackable, const FVector& Scale) const
{
	UStaticMesh* Use = Mesh ? Mesh : Kit->Cube;
	const FVector UseScale = Mesh ? Scale : FVector(0.12f);
	const FRotator Rotation(0.0f, Yaw, 0.0f);
	const FBox Rotated = Use->GetBoundingBox().TransformBy(FTransform(Rotation, FVector::ZeroVector, UseScale));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKamraPickup* Pickup = World->SpawnActor<AKamraPickup>(BottomCentre - FVector(Rotated.GetCenter().X, Rotated.GetCenter().Y, Rotated.Min.Z), Rotation, Params);
	if (Pickup)
	{
		Pickup->Mesh->SetStaticMesh(Use);
		Pickup->Mesh->SetRelativeScale3D(UseScale);
		Pickup->Item.ItemTag = Tag;
		Pickup->Item.DisplayName = Name;
		Pickup->Item.Description = Description;
		Pickup->Item.bIsEvidence = bEvidence;
		Pickup->Item.bStackable = bStackable;
		Pickup->PickupSound = Kit->Sound(bEvidence ? TEXT("SFX_Evidence_Found") : TEXT("SFX_Pickup"));
		if (!Pickup->PickupSound)
		{
			Pickup->PickupSound = Kit->Sound(TEXT("SFX_Pickup"));
		}
	}
	return Pickup;
}

AKamraHidingSpot* FKamraRuntimeBuilder::WardrobeHide(const FVector& WallPoint, float FacingYaw) const
{
	UStaticMesh* Wardrobe = Kit->Mesh(TEXT("SM_Wardrobe"));
	AStaticMeshActor* Placed = Prop(Wardrobe, WallPoint, FacingYaw);
	if (Placed)
	{
		const FTransform T = Placed->GetActorTransform();
		const float Side = Kit->bFrontPlusY ? 1.0f : -1.0f;
		SpawnMeshActor(World, Kit->Mesh(TEXT("SM_Wardrobe_Door_L")), T.TransformPosition(FVector(0, 75 * Side, 10)), T.Rotator());
		SpawnMeshActor(World, Kit->Mesh(TEXT("SM_Wardrobe_Door_R")), T.TransformPosition(FVector(130, 75 * Side, 10)), T.Rotator());
	}
	else
	{
		const FVector Out = FRotator(0, FacingYaw, 0).Vector();
		Box(WallPoint + Out * 40.0f + FVector(0, 0, 110), FRotator(0, FacingYaw, 0).RotateVector(FVector(80, 134, 220)).GetAbs(), Kit->Mat(TEXT("MI_Wood_Walnut")));
	}
	// The spot faces out of the wardrobe; local +X points into the room.
	const FVector Out = FRotator(0, FacingYaw, 0).Vector();
	AKamraHidingSpot* Spot = World->SpawnActor<AKamraHidingSpot>(WallPoint + Out * 40.0f, FRotator(0, FacingYaw, 0));
	if (Spot)
	{
		Spot->SpotKind = TEXT("Wardrobe");
		Spot->HidePrompt = NSLOCTEXT("Kamra", "HideWardrobe", "Hide in the wardrobe");
		Spot->Volume->SetRelativeLocation(FVector(48, 0, 110));
		Spot->Volume->SetBoxExtent(FVector(8, 62, 100));
		Spot->ViewPoint->SetRelativeLocation(FVector(5, 0, 165));
		Spot->ExitPoint->SetRelativeLocation(FVector(110, 0, 0));
		Spot->EnterSound = Kit->Sound(TEXT("SFX_Hide_Wardrobe"));
		Spot->ExitSound = Spot->EnterSound;
	}
	return Spot;
}

AKamraHidingSpot* FKamraRuntimeBuilder::BedHide(const FVector& WallPoint, float FacingYaw, bool bSingle) const
{
	UStaticMesh* Bed = Kit->Mesh(bSingle ? TEXT("SM_Bed_Single") : TEXT("SM_GuestBed"));
	if (!Bed)
	{
		Bed = Kit->Mesh(TEXT("SM_GuestBed"));
	}
	AStaticMeshActor* Placed = Prop(Bed, WallPoint, FacingYaw);
	const float Length = Placed ? Bed->GetBoundingBox().GetSize().Y : 210.0f;
	const FVector Out = FRotator(0, FacingYaw, 0).Vector();
	AKamraHidingSpot* Spot = World->SpawnActor<AKamraHidingSpot>(WallPoint + Out * (Length * 0.5f), FRotator(0, FacingYaw, 0));
	if (Spot)
	{
		Spot->SpotKind = TEXT("Bed");
		Spot->HidePrompt = NSLOCTEXT("Kamra", "HideBed", "Hide under the bed");
		Spot->Volume->SetRelativeLocation(FVector(Length * 0.5f + 8.0f, 0, 30));
		Spot->Volume->SetBoxExtent(FVector(8, 60, 30));
		Spot->ViewPoint->SetRelativeLocation(FVector(Length * 0.15f, 0, 16));
		Spot->ExitPoint->SetRelativeLocation(FVector(Length * 0.5f + 70.0f, 0, 0));
		Spot->EnterSound = Kit->Sound(TEXT("SFX_Hide_UnderBed"));
		Spot->ExitSound = Spot->EnterSound;
	}
	return Spot;
}

/**
 * Layout QA: props that block a door, or that are pushed deep into a wall. Logs one warning per problem
 * ("Layout: ..."); the pipeline prints them. Flat dressing (rugs, papers, trim, frames) is ignored.
 */
int32 KamraValidateLayout(UWorld* World)
{
	static const TCHAR* Ignore[] = { TEXT("Door"), TEXT("Frame"), TEXT("Plaque"), TEXT("Wall"), TEXT("Trim"), TEXT("Baseboard"),
		TEXT("Crown"), TEXT("Floor"), TEXT("Ceiling"), TEXT("Rug"), TEXT("Sconce"), TEXT("Mirror"), TEXT("Clock"), TEXT("Chandelier"),
		TEXT("Curtain"), TEXT("Tiles"), TEXT("Icicles"), TEXT("Pipe"), TEXT("Balustrade"), TEXT("Snow"), TEXT("Elevator"), TEXT("Canopy") };
	TArray<FBox> Walls;
	TArray<TPair<FString, FBox>> Props;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const UStaticMesh* Mesh = It->GetStaticMeshComponent() ? It->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			continue;
		}
		const FBox Box = It->GetComponentsBoundingBox();
		const FVector Size = Box.GetSize();
		const FString Path = Mesh->GetPathName();
		if (Path.StartsWith(TEXT("/Engine/BasicShapes/Cube")))
		{
			if (Size.Z > 180.0f && FMath::Min(Size.X, Size.Y) < 45.0f)
			{
				Walls.Add(Box);
			}
			continue;
		}
		bool bSkip = Size.Z < 25.0f || !Path.StartsWith(TEXT("/Game/Kamra/Meshes/"));
		for (const TCHAR* Word : Ignore)
		{
			bSkip = bSkip || Mesh->GetName().Contains(Word);
		}
		if (!bSkip)
		{
			Props.Add({ FString::Printf(TEXT("%s at (%.0f, %.0f)"), *Mesh->GetName(), Box.GetCenter().X, Box.GetCenter().Y), Box });
		}
	}
	int32 Issues = 0;
	for (TActorIterator<AKamraDoor> It(World); It; ++It)
	{
		const FBox DoorBox = It->GetComponentsBoundingBox();
		const FVector E = DoorBox.GetExtent();
		FVector C = DoorBox.GetCenter();
		FVector Clear(E.X < E.Y ? 110.0f : FMath::Max(E.X - 20.0f, 25.0f), E.X < E.Y ? FMath::Max(E.Y - 20.0f, 25.0f) : 110.0f, 80.0f);
		C.Z = 100.0f;
		const FBox Zone(C - Clear, C + Clear);
		for (const TPair<FString, FBox>& Prop : Props)
		{
			if (Prop.Value.Intersect(Zone))
			{
				UE_LOG(LogKamra, Warning, TEXT("Layout: %s blocks the door at (%.0f, %.0f)."), *Prop.Key, C.X, C.Y);
				++Issues;
			}
		}
	}
	for (const TPair<FString, FBox>& Prop : Props)
	{
		for (const FBox& Wall : Walls)
		{
			if (!Prop.Value.Intersect(Wall))
			{
				continue;
			}
			const FBox Overlap = Prop.Value.Overlap(Wall);
			const FVector O = Overlap.GetSize();
			if (FMath::Min(O.X, O.Y) > 18.0f && O.Z > 40.0f)
			{
				UE_LOG(LogKamra, Warning, TEXT("Layout: %s is %.0f cm inside a wall."), *Prop.Key, FMath::Min(O.X, O.Y));
				++Issues;
				break;
			}
		}
	}
	UE_LOG(LogKamra, Display, TEXT("Layout check: %d props, %d walls, %d issues."), Props.Num(), Walls.Num(), Issues);
	return Issues;
}
