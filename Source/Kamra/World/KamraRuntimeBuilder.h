// KAMRA — spawns level geometry at runtime (procedural expeditions). Mirrors the editor level builder's helpers.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class UWorld;
class UStaticMesh;
class UMaterialInterface;
class USoundBase;
class AStaticMeshActor;
class APointLight;
class AAmbientSound;
class AKamraDoor;
class AKamraPickup;
class AKamraHidingSpot;

/** Assets the runtime builder uses. Everything is optional; missing meshes fall back to boxes. */
struct KAMRA_API FKamraRuntimeKit
{
	UStaticMesh* Cube = nullptr;
	UStaticMesh* Cylinder = nullptr;

	TMap<FName, UStaticMesh*> Meshes;      // by asset name, e.g. "SM_GuestBed"
	TMap<FName, UMaterialInterface*> Mats; // by asset name, e.g. "MI_Wallpaper_Cream"
	TMap<FName, USoundBase*> Sounds;       // by asset name, e.g. "SFX_Door_Open"

	bool bFrontPlusY = true;

	/** Loads everything under /Game/Kamra/Meshes, Materials/Surfaces and Audio/SFX that exists. */
	void LoadAll();

	UStaticMesh* Mesh(const TCHAR* Name) const;
	UMaterialInterface* Mat(const TCHAR* Name) const;
	USoundBase* Sound(const TCHAR* Name) const;
};

/** Builds into a live world. Sizes in cm. */
struct KAMRA_API FKamraRuntimeBuilder
{
	UWorld* World = nullptr;
	const FKamraRuntimeKit* Kit = nullptr;

	struct FGap
	{
		float Center;
		float Width;
		float Height;
	};

	AStaticMeshActor* Box(const FVector& Center, const FVector& Size, UMaterialInterface* Material, const FRotator& Rotation = FRotator::ZeroRotator) const;
	/** Wall along X (bAlongY=false, at Y=Fixed) or along Y (at X=Fixed) from A to B, with door gaps. Adds baseboards. */
	void Wall(bool bAlongY, float Fixed, float A, float B, float Height, TArray<FGap> Gaps, UMaterialInterface* Material) const;
	void FloorAndCeiling(const FVector2D& Min, const FVector2D& Max, float Height, UMaterialInterface* Floor, UMaterialInterface* Ceiling) const;

	FRotator Facing(float FacingYaw) const;
	/** Places a kit mesh by its back-bottom-centre (or bottom-centre when bCentred). Falls back to nothing if missing. */
	AStaticMeshActor* Prop(UStaticMesh* Mesh, const FVector& Anchor, float FacingYaw, bool bCentred = false, const FVector& Scale = FVector::OneVector) const;
	APointLight* Light(const FVector& Location, float Intensity, const FLinearColor& Color, float Radius) const;
	AAmbientSound* Ambient(USoundBase* Sound, const FVector& Location, float InnerRadius, float Falloff, float Volume, bool bSpatialise) const;

	/** Framed door in a wall. bWallAlongY: the wall runs along Y at WallFixed (door spans Y), else along X. */
	AKamraDoor* Door(bool bWallAlongY, float WallFixed, float GapCenter) const;

	AKamraPickup* Pickup(UStaticMesh* Mesh, const FVector& BottomCentre, float Yaw, const FGameplayTag& Tag, const FText& Name, const FText& Description, bool bEvidence, bool bStackable = false, const FVector& Scale = FVector::OneVector) const;

	/** Wardrobe (with doors) against a wall plus its hiding spot. */
	AKamraHidingSpot* WardrobeHide(const FVector& WallPoint, float FacingYaw) const;
	/** Single or double bed against a wall plus an under-bed hiding spot. */
	AKamraHidingSpot* BedHide(const FVector& WallPoint, float FacingYaw, bool bSingle) const;

	static constexpr float WallThickness = 20.0f;
	static constexpr float DoorGapWidth = 110.0f;
	static constexpr float DoorGapHeight = 226.0f;
};

/** Layout QA: logs "Layout: ..." for props blocking a door or buried in a wall. Returns the number of problems. */
KAMRA_API int32 KamraValidateLayout(UWorld* World);
