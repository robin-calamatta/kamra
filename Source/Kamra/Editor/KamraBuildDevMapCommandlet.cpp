// KAMRA — builds the greybox dev map used to test interaction systems.

#include "Editor/KamraBuildDevMapCommandlet.h"

#include "Kamra.h"

#if WITH_EDITOR

#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Interaction/KamraDoor.h"
#include "Interaction/KamraPickup.h"
#include "KamraGameplayTags.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/PackageName.h"
#include "Save/KamraCheckpointTrigger.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace KamraDevMap
{
	const TCHAR* MapPackagePath = TEXT("/Game/Kamra/Maps/L_Dev_Interaction");
	const TCHAR* MaterialFolder = TEXT("/Game/Kamra/Materials/Greybox");

	constexpr float WallThickness = 20.0f;
	constexpr float DoorGapWidth = 110.0f;
	constexpr float DoorGapHeight = 230.0f;

	struct FPalette
	{
		UMaterialInterface* Burgundy = nullptr;
		UMaterialInterface* Mustard = nullptr;
		UMaterialInterface* Forest = nullptr;
		UMaterialInterface* Walnut = nullptr;
		UMaterialInterface* Cream = nullptr;
		UMaterialInterface* Brass = nullptr;
		UMaterialInterface* Slate = nullptr;
		UMaterialInterface* Nursery = nullptr;
	};

	bool SaveAssetPackage(UPackage* Package, UObject* Asset, const FString& Extension)
	{
		const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), Extension);
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.Error = GError;
		const bool bSaved = UPackage::SavePackage(Package, Asset, *Filename, Args);
		UE_LOG(LogKamra, Display, TEXT("%s %s"), bSaved ? TEXT("Saved") : TEXT("FAILED to save"), *Filename);
		return bSaved;
	}

	UMaterialInterface* MakeColorMaterial(const TCHAR* Name, const FLinearColor& Color, UMaterialInterface* Parent)
	{
		const FString PackageName = FString::Printf(TEXT("%s/MI_Greybox_%s"), MaterialFolder, Name);
		UPackage* Package = CreatePackage(*PackageName);
		Package->FullyLoad();

		const FName AssetName(*FPackageName::GetShortName(PackageName));
		UMaterialInstanceConstant* Instance = FindObject<UMaterialInstanceConstant>(Package, *AssetName.ToString());
		if (!Instance)
		{
			Instance = NewObject<UMaterialInstanceConstant>(Package, AssetName, RF_Public | RF_Standalone | RF_Transactional);
		}

		Instance->SetParentEditorOnly(Parent);
		Instance->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Color")), Color);
		Instance->PostEditChange();
		Package->MarkPackageDirty();
		SaveAssetPackage(Package, Instance, FPackageName::GetAssetPackageExtension());
		return Instance;
	}

	FPalette MakePalette()
	{
		UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		FPalette P;
		P.Burgundy = MakeColorMaterial(TEXT("Burgundy"), FLinearColor(0.20f, 0.025f, 0.03f), Parent);
		P.Mustard = MakeColorMaterial(TEXT("Mustard"), FLinearColor(0.52f, 0.33f, 0.06f), Parent);
		P.Forest = MakeColorMaterial(TEXT("Forest"), FLinearColor(0.04f, 0.10f, 0.05f), Parent);
		P.Walnut = MakeColorMaterial(TEXT("Walnut"), FLinearColor(0.10f, 0.045f, 0.02f), Parent);
		P.Cream = MakeColorMaterial(TEXT("Cream"), FLinearColor(0.62f, 0.55f, 0.42f), Parent);
		P.Brass = MakeColorMaterial(TEXT("Brass"), FLinearColor(0.60f, 0.42f, 0.13f), Parent);
		P.Slate = MakeColorMaterial(TEXT("Slate"), FLinearColor(0.10f, 0.11f, 0.13f), Parent);
		P.Nursery = MakeColorMaterial(TEXT("NurseryTeal"), FLinearColor(0.10f, 0.22f, 0.22f), Parent);
		return P;
	}

	/** Builds geometry into a world. All sizes in cm; boxes are centred on their location. */
	struct FBuilder
	{
		UWorld* World = nullptr;
		UStaticMesh* Cube = nullptr;
		FPalette Palette;
		int32 Counter = 0;

		AStaticMeshActor* Box(const FString& Label, const FVector& Center, const FVector& Size, UMaterialInterface* Material, const FRotator& Rotation = FRotator::ZeroRotator)
		{
			AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Center, Rotation);
			UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
			Mesh->SetStaticMesh(Cube);
			Mesh->SetWorldScale3D(Size / 100.0f);
			if (Material)
			{
				Mesh->SetMaterial(0, Material);
			}
			Actor->SetActorLabel(FString::Printf(TEXT("%s_%02d"), *Label, ++Counter));
			Actor->SetFolderPath(TEXT("Geometry"));
			return Actor;
		}

		struct FGap
		{
			float Center;   // along the wall
			float Width;
			float Height;
		};

		/** Wall running along an axis from A to B with door/arch gaps; adds a walnut baseboard on both faces. */
		void Wall(bool bAlongY, float Fixed, float A, float B, float Height, TArray<FGap> Gaps, UMaterialInterface* Material, const FString& Label)
		{
			Gaps.Sort([](const FGap& L, const FGap& R) { return L.Center < R.Center; });

			auto Segment = [&](float From, float To, float ZFrom, float ZTo, bool bBaseboard)
			{
				const float Length = To - From;
				if (Length <= 1.0f || ZTo - ZFrom <= 1.0f)
				{
					return;
				}
				const float Mid = (From + To) * 0.5f;
				const float ZMid = (ZFrom + ZTo) * 0.5f;
				const FVector Center = bAlongY ? FVector(Fixed, Mid, ZMid) : FVector(Mid, Fixed, ZMid);
				const FVector Size = bAlongY ? FVector(WallThickness, Length, ZTo - ZFrom) : FVector(Length, WallThickness, ZTo - ZFrom);
				Box(Label, Center, Size, Material);

				if (bBaseboard)
				{
					const FVector BaseCenter = bAlongY ? FVector(Fixed, Mid, 7.5f) : FVector(Mid, Fixed, 7.5f);
					const FVector BaseSize = bAlongY ? FVector(WallThickness + 4.0f, Length, 15.0f) : FVector(Length, WallThickness + 4.0f, 15.0f);
					Box(TEXT("Baseboard"), BaseCenter, BaseSize, Palette.Walnut);
				}
			};

			float Cursor = A;
			for (const FGap& Gap : Gaps)
			{
				const float GapFrom = Gap.Center - Gap.Width * 0.5f;
				const float GapTo = Gap.Center + Gap.Width * 0.5f;
				Segment(Cursor, GapFrom, 0.0f, Height, true);
				Segment(GapFrom, GapTo, Gap.Height, Height, false); // lintel
				Cursor = GapTo;
			}
			Segment(Cursor, B, 0.0f, Height, true);
		}

		/** Floor and ceiling slabs for a rectangular room. */
		void Room(const FString& Label, const FVector2D& Min, const FVector2D& Max, float Height, UMaterialInterface* FloorMaterial, UMaterialInterface* CeilingMaterial)
		{
			const FVector2D Size = Max - Min;
			const FVector2D Mid = (Min + Max) * 0.5f;
			Box(Label + TEXT("_Floor"), FVector(Mid.X, Mid.Y, -10.0f), FVector(Size.X, Size.Y, 20.0f), FloorMaterial);
			Box(Label + TEXT("_Ceiling"), FVector(Mid.X, Mid.Y, Height + 10.0f), FVector(Size.X, Size.Y, 20.0f), CeilingMaterial);
		}

		APointLight* Light(const FString& Label, const FVector& Location, float Intensity, const FLinearColor& Color, float Radius)
		{
			APointLight* Light = World->SpawnActor<APointLight>(Location, FRotator::ZeroRotator);
			UPointLightComponent* Comp = Cast<UPointLightComponent>(Light->GetLightComponent());
			Comp->SetMobility(EComponentMobility::Movable);
			Comp->SetIntensityUnits(ELightUnits::Candelas);
			Comp->SetIntensity(Intensity);
			Comp->SetLightColor(Color);
			Comp->SetAttenuationRadius(Radius);
			Comp->SetSourceRadius(4.0f);
			Light->SetActorLabel(Label);
			Light->SetFolderPath(TEXT("Lighting"));
			return Light;
		}

		/** Door whose hinge is at HingeLocation; Yaw 90 makes the leaf span +Y. */
		AKamraDoor* Door(const FString& Label, const FVector& HingeLocation, float Yaw)
		{
			AKamraDoor* Door = World->SpawnActor<AKamraDoor>(HingeLocation, FRotator(0.0f, Yaw, 0.0f));
			Door->LeafMesh->SetMaterial(0, Palette.Walnut);
			Door->SetActorLabel(Label);
			Door->SetFolderPath(TEXT("Gameplay"));
			return Door;
		}

		AKamraPickup* Pickup(const FString& Label, const FVector& Location, const FGameplayTag& Tag, const TCHAR* Name, const TCHAR* Description, bool bEvidence, bool bStackable, UMaterialInterface* Material, const FVector& Scale)
		{
			AKamraPickup* Pickup = World->SpawnActor<AKamraPickup>(Location, FRotator::ZeroRotator);
			Pickup->Item.ItemTag = Tag;
			Pickup->Item.DisplayName = FText::FromString(Name);
			Pickup->Item.Description = FText::FromString(Description);
			Pickup->Item.bIsEvidence = bEvidence;
			Pickup->Item.bStackable = bStackable;
			Pickup->Mesh->SetMaterial(0, Material);
			Pickup->Mesh->SetRelativeScale3D(Scale);
			Pickup->SetActorLabel(Label);
			Pickup->SetFolderPath(TEXT("Gameplay"));
			return Pickup;
		}
	};

	void BuildLayout(FBuilder& B)
	{
		const FPalette& P = B.Palette;

		// ---- Lobby: X -600..600, Y -500..500, 4 m high ----
		const float LobbyH = 400.0f;
		B.Room(TEXT("Lobby"), FVector2D(-600, -500), FVector2D(600, 500), LobbyH, P.Burgundy, P.Cream);
		B.Wall(false, -500, -600, 600, LobbyH, {}, P.Cream, TEXT("Lobby_WallS"));
		B.Wall(false, 500, -600, 600, LobbyH, { { 0.0f, 300.0f, 300.0f } }, P.Cream, TEXT("Lobby_WallN"));
		B.Wall(true, -600, -500, 500, LobbyH, {}, P.Cream, TEXT("Lobby_WallW"));
		B.Wall(true, 600, -500, 500, LobbyH, {}, P.Cream, TEXT("Lobby_WallE"));

		// Mustard carpet runner from the entrance to the corridor
		B.Box(TEXT("Lobby_Runner"), FVector(0, 0, 0.5f), FVector(220, 1000, 1), P.Mustard);

		// Reception desk: walnut body with a brass top, key cubbies behind
		B.Box(TEXT("Reception_Desk"), FVector(-330, 0, 55), FVector(80, 360, 110), P.Walnut);
		B.Box(TEXT("Reception_DeskTop"), FVector(-330, 0, 112), FVector(90, 370, 4), P.Brass);
		B.Box(TEXT("Reception_Cubbies"), FVector(-585, 0, 190), FVector(10, 300, 180), P.Walnut);
		for (int32 Row = 0; Row < 4; ++Row)
		{
			B.Box(TEXT("Reception_CubbyShelf"), FVector(-575, 0, 110 + Row * 45.0f), FVector(20, 300, 3), P.Brass);
		}

		// Columns
		for (const FVector2D& C : { FVector2D(-250, -300), FVector2D(250, -300), FVector2D(-250, 300), FVector2D(250, 300) })
		{
			B.Box(TEXT("Lobby_Column"), FVector(C.X, C.Y, LobbyH * 0.5f), FVector(50, 50, LobbyH), P.Cream);
			B.Box(TEXT("Lobby_ColumnBase"), FVector(C.X, C.Y, 10), FVector(64, 64, 20), P.Walnut);
		}

		// Lounge corner: two armchairs and a side table where the photograph waits
		B.Box(TEXT("Lounge_Armchair"), FVector(420, -320, 40), FVector(90, 90, 80), P.Forest);
		B.Box(TEXT("Lounge_Armchair"), FVector(420, -130, 40), FVector(90, 90, 80), P.Forest);
		B.Box(TEXT("Lounge_SideTable"), FVector(450, 260, 35), FVector(70, 70, 70), P.Walnut);

		// ---- Corridor: X -150..150, Y 500..2500, 3 m high ----
		const float CorrH = 300.0f;
		B.Room(TEXT("Corridor"), FVector2D(-150, 500), FVector2D(150, 2500), CorrH, P.Forest, P.Cream);
		B.Box(TEXT("Corridor_Runner"), FVector(0, 1500, 0.5f), FVector(140, 2000, 1), P.Burgundy);
		B.Wall(true, -150, 500, 2500, CorrH, { { 1000.0f, DoorGapWidth, DoorGapHeight }, { 2200.0f, DoorGapWidth, DoorGapHeight } }, P.Cream, TEXT("Corridor_WallW"));
		B.Wall(true, 150, 500, 2500, CorrH, { { 1600.0f, DoorGapWidth, DoorGapHeight } }, P.Cream, TEXT("Corridor_WallE"));
		B.Wall(false, 2500, -150, 150, CorrH, {}, P.Cream, TEXT("Corridor_WallEnd"));

		// ---- Rooms (4 x 4 m) ----
		const float RoomH = 280.0f;
		auto GuestRoom = [&](const FString& Name, float XMin, float XMax, float YCenter, UMaterialInterface* Floor, UMaterialInterface* Walls, bool bDoorOnEast)
		{
			B.Room(Name, FVector2D(XMin, YCenter - 200), FVector2D(XMax, YCenter + 200), RoomH, Floor, P.Cream);
			B.Wall(false, YCenter - 200, XMin, XMax, RoomH, {}, Walls, Name + TEXT("_WallS"));
			B.Wall(false, YCenter + 200, XMin, XMax, RoomH, {}, Walls, Name + TEXT("_WallN"));
			B.Wall(true, bDoorOnEast ? XMin : XMax, YCenter - 200, YCenter + 200, RoomH, {}, Walls, Name + TEXT("_WallBack"));
		};

		GuestRoom(TEXT("Room310"), -550, -150, 1000, P.Burgundy, P.Cream, true);
		GuestRoom(TEXT("Room311"), 150, 550, 1600, P.Forest, P.Cream, false);
		GuestRoom(TEXT("Room312"), -550, -150, 2200, P.Nursery, P.Nursery, true);

		// Room 311: a wardrobe (future hiding spot) and a bed
		B.Box(TEXT("Room311_Wardrobe"), FVector(500, 1450, 100), FVector(60, 120, 200), P.Walnut);
		B.Box(TEXT("Room311_Bed"), FVector(400, 1700, 30), FVector(200, 140, 60), P.Burgundy);

		// Room 312, the Nursery: a small bed, a toy shelf and blocks
		B.Box(TEXT("Room312_ChildBed"), FVector(-440, 2320, 25), FVector(140, 80, 50), P.Cream);
		B.Box(TEXT("Room312_ToyShelf"), FVector(-530, 2100, 60), FVector(30, 160, 120), P.Walnut);
		B.Box(TEXT("Room312_Block"), FVector(-330, 2150, 7.5f), FVector(15, 15, 15), P.Mustard, FRotator(0, 20, 0));
		B.Box(TEXT("Room312_Block"), FVector(-310, 2175, 7.5f), FVector(15, 15, 15), P.Burgundy, FRotator(0, -10, 0));
		B.Box(TEXT("Room312_Block"), FVector(-320, 2162, 22.5f), FVector(15, 15, 15), P.Forest, FRotator(0, 35, 0));

		// ---- Doors (hinge on the low-Y edge of each gap) ----
		B.Door(TEXT("Door_Room310"), FVector(-150, 1000 - 50, 0), 90.0f);
		B.Door(TEXT("Door_Room311"), FVector(150, 1600 - 50, 0), 90.0f);
		AKamraDoor* Door312 = B.Door(TEXT("Door_Room312"), FVector(-150, 2200 - 50, 0), 90.0f);
		Door312->bLocked = true;
		Door312->RequiredKeyTag = KamraTags::Item_Key_Room312;
		Door312->LockedMessage = FText::FromString(TEXT("Locked. Something scratches on the other side."));

		// Brass number plaques beside each door
		B.Box(TEXT("Plaque_310"), FVector(-138, 1080, 160), FVector(4, 20, 12), P.Brass);
		B.Box(TEXT("Plaque_311"), FVector(138, 1680, 160), FVector(4, 20, 12), P.Brass);
		B.Box(TEXT("Plaque_312"), FVector(-138, 2280, 160), FVector(4, 20, 12), P.Brass);

		// ---- Pickups ----
		B.Pickup(TEXT("Pickup_Key312"), FVector(-330, 60, 115), KamraTags::Item_Key_Room312,
			TEXT("Room 312 key"), TEXT("Brass, on a burgundy fob. The number is worn almost smooth."),
			false, false, P.Brass, FVector(0.12f, 0.04f, 0.02f));
		B.Pickup(TEXT("Pickup_Photograph1974"), FVector(450, 260, 70.5f), KamraTags::Item_Evidence_Photograph1974,
			TEXT("Photograph, 1974"), TEXT("Guests in the lobby. One of them is you. Dated on the back: 1974."),
			true, false, P.Cream, FVector(0.18f, 0.13f, 0.01f));
		B.Pickup(TEXT("Pickup_Noisemaker"), FVector(-300, 1100, 12.5f), KamraTags::Item_Tool_Noisemaker,
			TEXT("Glass bottle"), TEXT("Empty. Throw it to make a noise somewhere else."),
			false, true, P.Forest, FVector(0.06f, 0.06f, 0.25f));

		// ---- Checkpoint at the corridor mouth ----
		AKamraCheckpointTrigger* Checkpoint = B.World->SpawnActor<AKamraCheckpointTrigger>(FVector(0, 600, 100), FRotator::ZeroRotator);
		Checkpoint->Box->SetBoxExtent(FVector(140, 60, 100));
		Checkpoint->SetActorLabel(TEXT("Checkpoint_Corridor"));
		Checkpoint->SetFolderPath(TEXT("Gameplay"));

		// ---- Player start: just inside the entrance, facing the desk and corridor ----
		APlayerStart* Start = B.World->SpawnActor<APlayerStart>(FVector(0, -380, 100), FRotator(0, 90, 0));
		Start->SetActorLabel(TEXT("PlayerStart"));

		// ---- Lighting: warm interiors, a cold room 312 ----
		const FLinearColor Tungsten(1.0f, 0.70f, 0.42f);
		B.Light(TEXT("Light_Lobby_Chandelier"), FVector(0, 0, 330), 220.0f, Tungsten, 1400.0f);
		B.Light(TEXT("Light_Lobby_Desk"), FVector(-300, 0, 260), 60.0f, Tungsten, 500.0f);
		B.Light(TEXT("Light_Lobby_Lounge"), FVector(430, -100, 220), 45.0f, Tungsten, 550.0f);
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const float Y = 700.0f + Index * 420.0f;
			const float X = (Index % 2 == 0) ? -125.0f : 125.0f;
			B.Light(FString::Printf(TEXT("Light_Corridor_Sconce%d"), Index + 1), FVector(X, Y, 210), Index == 3 ? 6.0f : 35.0f, Tungsten, 450.0f);
		}
		B.Light(TEXT("Light_Room310"), FVector(-350, 1000, 240), 40.0f, Tungsten, 450.0f);
		B.Light(TEXT("Light_Room311"), FVector(350, 1600, 240), 30.0f, Tungsten, 450.0f);
		B.Light(TEXT("Light_Room312_Cold"), FVector(-350, 2200, 240), 20.0f, FLinearColor(0.55f, 0.68f, 1.0f), 450.0f);

		ASkyLight* Sky = B.World->SpawnActor<ASkyLight>(FVector(0, 0, 600), FRotator::ZeroRotator);
		Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Sky->GetLightComponent()->SetIntensity(0.25f);
		Sky->GetLightComponent()->SetLightColor(FLinearColor(0.55f, 0.65f, 0.85f));
		Sky->SetActorLabel(TEXT("SkyLight"));
		Sky->SetFolderPath(TEXT("Lighting"));

		AExponentialHeightFog* Fog = B.World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 0), FRotator::ZeroRotator);
		Fog->GetComponent()->SetFogDensity(0.015f);
		Fog->GetComponent()->SetFogInscatteringColor(FLinearColor(0.12f, 0.09f, 0.07f));
		Fog->SetActorLabel(TEXT("Fog"));
		Fog->SetFolderPath(TEXT("Lighting"));

		APostProcessVolume* PostProcess = B.World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator);
		PostProcess->bUnbound = true;
		FPostProcessSettings& S = PostProcess->Settings;
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = 0.55f;
		S.bOverride_FilmGrainIntensity = true;
		S.FilmGrainIntensity = 0.25f;
		S.bOverride_AutoExposureMinBrightness = true;
		S.AutoExposureMinBrightness = 0.0f; // EV100
		S.bOverride_AutoExposureMaxBrightness = true;
		S.AutoExposureMaxBrightness = 4.0f; // EV100
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(0.9f, 0.9f, 0.9f, 1.0f);
		PostProcess->SetActorLabel(TEXT("PostProcess"));
		PostProcess->SetFolderPath(TEXT("Lighting"));
	}
}

#endif // WITH_EDITOR

UKamraBuildDevMapCommandlet::UKamraBuildDevMapCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UKamraBuildDevMapCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	using namespace KamraDevMap;

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!Cube)
	{
		UE_LOG(LogKamra, Error, TEXT("Could not load /Engine/BasicShapes/Cube."));
		return 1;
	}

	FBuilder Builder;
	Builder.Cube = Cube;
	Builder.Palette = MakePalette();

	UPackage* MapPackage = CreatePackage(KamraDevMap::MapPackagePath);
	MapPackage->FullyLoad();
	const FName WorldName(*FPackageName::GetShortName(KamraDevMap::MapPackagePath));

	UWorld* World = UWorld::CreateWorld(EWorldType::Inactive, /*bInformEngineOfWorld*/ false, WorldName, MapPackage);
	if (!World)
	{
		UE_LOG(LogKamra, Error, TEXT("Could not create the dev world."));
		return 1;
	}
	World->SetFlags(RF_Public | RF_Standalone);
	Builder.World = World;

	BuildLayout(Builder);

	MapPackage->MarkPackageDirty();
	const bool bSaved = SaveAssetPackage(MapPackage, World, FPackageName::GetMapPackageExtension());

	World->DestroyWorld(/*bInformEngineOfWorld*/ false);
	World->RemoveFromRoot();

	UE_LOG(LogKamra, Display, TEXT("KamraBuildDevMap: %s (%d geometry actors)."), bSaved ? TEXT("done") : TEXT("FAILED"), Builder.Counter);
	return bSaved ? 0 : 1;
#else
	return 1;
#endif
}
