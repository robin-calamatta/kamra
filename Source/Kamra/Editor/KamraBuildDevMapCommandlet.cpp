// KAMRA — builds the playable levels: L_Hotel (the vertical slice) and L_Title (the title scene).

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
#include "EngineUtils.h"
#include "Components/AudioComponent.h"
#include "Sound/AmbientSound.h"
#include "Sound/SoundBase.h"
#include "GameFramework/PlayerStart.h"
#include "Interaction/KamraDoor.h"
#include "Interaction/KamraPickup.h"
#include "KamraGameplayTags.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/PackageName.h"
#include "Save/KamraCheckpointTrigger.h"
#include "AI/KamraStiltwalker.h"
#include "Camera/CameraActor.h"
#include "Components/TextRenderComponent.h"
#include "Engine/TextRenderActor.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/GameModeBase.h"
#include "Gameplay/KamraEventActors.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Gameplay/KamraHorrorDirector.h"
#include "Gameplay/KamraNurseryPuzzle.h"
#include "Gameplay/KamraSnowfall.h"
#include "Gameplay/KamraClock.h"
#include "World/KamraHotelWings.h"
#include "Game/KamraHub.h"
#include "Game/KamraExpedition.h"
#include "World/KamraRuntimeBuilder.h"
#include "Title/KamraTitle.h"
#include "Game/KamraStory.h"
#include "Gameplay/KamraStoryActors.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace KamraDevMap
{
	const TCHAR* MapPackagePath = TEXT("/Game/Kamra/Maps/L_Hotel");
	const TCHAR* TitlePackagePath = TEXT("/Game/Kamra/Maps/L_Title");
	const TCHAR* ExpeditionPackagePath = TEXT("/Game/Kamra/Maps/L_Expedition");
	const TCHAR* MaterialFolder = TEXT("/Game/Kamra/Materials/Greybox");

	constexpr float WallThickness = 20.0f;
	constexpr float DoorGapWidth = 110.0f;
	constexpr float DoorGapHeight = 226.0f; // the kit door frame (2.28 m) covers the lintel edge

	struct FKamraDevGap
	{
		float Center;
		float Width;
		float Height;
	};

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

	/** Imported KAMRA assets (run -run=KamraImportAssets first). */
	struct FKit
	{
		bool bFrontPlusY = true;
		UStaticMesh* DoorFrame = nullptr;
		UStaticMesh* DoorLeaf = nullptr;
		UStaticMesh* Column = nullptr;
		UStaticMesh* ReceptionDesk = nullptr;
		UStaticMesh* KeyCubbyWall = nullptr;
		UStaticMesh* DeskBell = nullptr;
		UStaticMesh* RotaryPhone = nullptr;
		UStaticMesh* LuggageCart = nullptr;
		UStaticMesh* Armchair = nullptr;
		UStaticMesh* WallSconce = nullptr;
		UStaticMesh* Chandelier = nullptr;
		UStaticMesh* GuestBed = nullptr;
		UStaticMesh* Nightstand = nullptr;
		UStaticMesh* Wardrobe = nullptr;
		UStaticMesh* WardrobeDoorL = nullptr;
		UStaticMesh* WardrobeDoorR = nullptr;
		UStaticMesh* Crib = nullptr;
		UStaticMesh* ToyShelf = nullptr;
		UStaticMesh* SpinningTop = nullptr;
		UStaticMesh* ToyBlock = nullptr;
		UStaticMesh* MusicBox = nullptr;
		UStaticMesh* PictureFrame = nullptr;
		UStaticMesh* Plaque310 = nullptr;
		UStaticMesh* Plaque311 = nullptr;
		UStaticMesh* Plaque312 = nullptr;
		UStaticMesh* RoomKey = nullptr;
		UStaticMesh* EntranceLeaf = nullptr;
		UStaticMesh* EntranceFrame = nullptr;
		UStaticMesh* WindowFrame = nullptr;
		UStaticMesh* Bottle = nullptr;          // optional (art follow-up)
		UStaticMesh* SecretDoorLeaf = nullptr;  // optional
		UStaticMesh* BankersLamp = nullptr;     // optional
		UStaticMesh* GuestRegister = nullptr;   // optional
		UStaticMesh* WallClock = nullptr;       // optional
		UStaticMesh* ClockHour = nullptr;       // optional
		UStaticMesh* ClockMinute = nullptr;     // optional
		UStaticMesh* SnowDrift = nullptr;       // optional
		UStaticMesh* Cylinder = nullptr;

		USoundBase* DoorOpen = nullptr;
		USoundBase* DoorClose = nullptr;
		USoundBase* DoorLocked = nullptr;
		USoundBase* PickupSound = nullptr;
		USoundBase* ToneLobby = nullptr;
		USoundBase* ToneCorridor = nullptr;
		USoundBase* WindInterior = nullptr;
		USoundBase* WallScratch = nullptr;
		USoundBase* Blizzard = nullptr;
		USoundBase* Dread = nullptr;
		USoundBase* Scare = nullptr;
		USoundBase* UIConfirm = nullptr;
		TArray<USoundBase*> Knocks;
		USoundBase* DeskBellSound = nullptr; // optional
		USoundBase* HideWardrobe = nullptr; // optional
		USoundBase* HideBed = nullptr;      // optional
		USoundBase* KnockHollow = nullptr;  // optional
		USoundBase* KnockSolid = nullptr;   // optional
		USoundBase* ClockTick = nullptr;    // optional
		USoundBase* DoorUnlock = nullptr;   // optional
		USoundBase* KeyPickup = nullptr;    // optional
		USoundBase* PhotoPickup = nullptr;  // optional
		USoundBase* SecondExitAppear = nullptr; // optional
		USoundBase* MusicBoxTune = nullptr; // optional
		USoundBase* Heartbeat = nullptr;    // optional
		USoundBase* HideBreath = nullptr;   // optional
		USoundBase* LightFlicker = nullptr; // optional

		UMaterialInterface* Wallpaper = nullptr;
		UMaterialInterface* Carpet = nullptr;
		UMaterialInterface* CarpetPlain = nullptr;
		UMaterialInterface* Brass = nullptr;
		UMaterialInterface* Marble = nullptr;
		UMaterialInterface* Plaster = nullptr;
		UMaterialInterface* WoodDark = nullptr;
		UMaterialInterface* PaintTeal = nullptr;
		UMaterialInterface* Snow = nullptr;
		UMaterialInterface* SnowFlake = nullptr;
		UMaterialInterface* Walnut = nullptr;
		UMaterialInterface* Bulb = nullptr;
		UMaterialInterface* GlassGreen = nullptr;

		int32 Missing = 0;

		template <typename T>
		T* Load(const FString& Folder, const TCHAR* Name)
		{
			const FString Path = FString::Printf(TEXT("%s/%s.%s"), *Folder, Name, Name);
			T* Asset = LoadObject<T>(nullptr, *Path);
			if (!Asset)
			{
				UE_LOG(LogKamra, Error, TEXT("Missing asset %s"), *Path);
				++Missing;
			}
			return Asset;
		}

		/** Loads an asset that may not have been made yet; never counts as missing. */
		template <typename T>
		T* LoadOptional(const FString& Folder, const TCHAR* Name)
		{
			const FString Package = FString::Printf(TEXT("%s/%s"), *Folder, Name);
			if (!FPackageName::DoesPackageExist(Package))
			{
				UE_LOG(LogKamra, Display, TEXT("Optional asset not present yet: %s"), *Package);
				return nullptr;
			}
			return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name));
		}

		bool LoadAll()
		{
			const FString Greybox = TEXT("/Game/Kamra/Meshes/Greybox");
			const FString Furniture = TEXT("/Game/Kamra/Meshes/Furniture");
			const FString Props = TEXT("/Game/Kamra/Meshes/Props");
			const FString Lighting = TEXT("/Game/Kamra/Meshes/Lighting");
			const FString Sfx = TEXT("/Game/Kamra/Audio/SFX");
			const FString Surfaces = TEXT("/Game/Kamra/Materials/Surfaces");

			DoorFrame = Load<UStaticMesh>(Greybox, TEXT("SM_DoorFrame_1x2p2"));
			DoorLeaf = Load<UStaticMesh>(Greybox, TEXT("SM_Door_Leaf"));
			Column = Load<UStaticMesh>(Greybox, TEXT("SM_Column_Round"));
			ReceptionDesk = Load<UStaticMesh>(Furniture, TEXT("SM_ReceptionDesk"));
			KeyCubbyWall = Load<UStaticMesh>(Furniture, TEXT("SM_KeyCubbyWall"));
			DeskBell = Load<UStaticMesh>(Props, TEXT("SM_DeskBell"));
			RotaryPhone = Load<UStaticMesh>(Props, TEXT("SM_RotaryPhone"));
			LuggageCart = Load<UStaticMesh>(Furniture, TEXT("SM_LuggageCart"));
			Armchair = Load<UStaticMesh>(Furniture, TEXT("SM_Armchair"));
			WallSconce = Load<UStaticMesh>(Lighting, TEXT("SM_WallSconce"));
			Chandelier = Load<UStaticMesh>(Lighting, TEXT("SM_Chandelier"));
			GuestBed = Load<UStaticMesh>(Furniture, TEXT("SM_GuestBed"));
			Nightstand = Load<UStaticMesh>(Furniture, TEXT("SM_Nightstand"));
			Wardrobe = Load<UStaticMesh>(Furniture, TEXT("SM_Wardrobe"));
			WardrobeDoorL = Load<UStaticMesh>(Furniture, TEXT("SM_Wardrobe_Door_L"));
			WardrobeDoorR = Load<UStaticMesh>(Furniture, TEXT("SM_Wardrobe_Door_R"));
			Crib = Load<UStaticMesh>(Furniture, TEXT("SM_Crib"));
			ToyShelf = Load<UStaticMesh>(Furniture, TEXT("SM_ToyShelf"));
			SpinningTop = Load<UStaticMesh>(Props, TEXT("SM_Toy_SpinningTop"));
			ToyBlock = Load<UStaticMesh>(Props, TEXT("SM_Toy_Block"));
			MusicBox = Load<UStaticMesh>(Props, TEXT("SM_Toy_MusicBox"));
			PictureFrame = Load<UStaticMesh>(Props, TEXT("SM_PictureFrame"));
			Plaque310 = Load<UStaticMesh>(Props, TEXT("SM_RoomNumberPlaque_310"));
			Plaque311 = Load<UStaticMesh>(Props, TEXT("SM_RoomNumberPlaque_311"));
			Plaque312 = Load<UStaticMesh>(Props, TEXT("SM_RoomNumberPlaque_312"));
			RoomKey = Load<UStaticMesh>(Props, TEXT("SM_RoomKey"));

			DoorOpen = Load<USoundBase>(Sfx, TEXT("SFX_Door_Open"));
			DoorClose = Load<USoundBase>(Sfx, TEXT("SFX_Door_Close"));
			DoorLocked = Load<USoundBase>(Sfx, TEXT("SFX_Door_Locked_Rattle"));
			PickupSound = Load<USoundBase>(Sfx, TEXT("SFX_Pickup"));
			ToneLobby = Load<USoundBase>(Sfx, TEXT("SFX_RoomTone_Lobby_Loop"));
			ToneCorridor = Load<USoundBase>(Sfx, TEXT("SFX_RoomTone_Corridor_Loop"));
			WindInterior = Load<USoundBase>(Sfx, TEXT("SFX_Wind_Interior_Gusts_Loop"));
			WallScratch = Load<USoundBase>(Sfx, TEXT("SFX_Wall_Scratch_Loop"));

			Wallpaper = Load<UMaterialInterface>(Surfaces, TEXT("MI_Wallpaper_Cream"));
			Carpet = Load<UMaterialInterface>(Surfaces, TEXT("MI_Carpet_Burgundy"));
			CarpetPlain = Load<UMaterialInterface>(Surfaces, TEXT("MI_Carpet_Plain"));
			Brass = Load<UMaterialInterface>(Surfaces, TEXT("MI_Brass"));
			Marble = Load<UMaterialInterface>(Surfaces, TEXT("MI_Marble_Cream"));
			Plaster = Load<UMaterialInterface>(Surfaces, TEXT("MI_Plaster_Cream"));
			WoodDark = Load<UMaterialInterface>(Surfaces, TEXT("MI_Wood_WalnutDark"));
			PaintTeal = Load<UMaterialInterface>(Surfaces, TEXT("MI_Paint_Teal"));

			EntranceLeaf = Load<UStaticMesh>(Greybox, TEXT("SM_Door_Leaf_Entrance"));
			EntranceFrame = Load<UStaticMesh>(Greybox, TEXT("SM_DoorFrame_2x2p5"));
			WindowFrame = Load<UStaticMesh>(Greybox, TEXT("SM_WindowFrame_2x1p5"));
			Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			Bottle = LoadOptional<UStaticMesh>(Props, TEXT("SM_GlassBottle"));
			SecretDoorLeaf = LoadOptional<UStaticMesh>(Greybox, TEXT("SM_Nursery_SecretDoor"));
			BankersLamp = LoadOptional<UStaticMesh>(Lighting, TEXT("SM_BankersLamp"));
			GuestRegister = LoadOptional<UStaticMesh>(Props, TEXT("SM_GuestRegister"));
			WallClock = LoadOptional<UStaticMesh>(Props, TEXT("SM_WallClock"));
			ClockHour = LoadOptional<UStaticMesh>(Props, TEXT("SM_WallClock_HandHour"));
			ClockMinute = LoadOptional<UStaticMesh>(Props, TEXT("SM_WallClock_HandMinute"));
			SnowDrift = LoadOptional<UStaticMesh>(TEXT("/Game/Kamra/Meshes/Exterior"), TEXT("SM_SnowDrift_A"));

			Blizzard = Load<USoundBase>(Sfx, TEXT("SFX_Blizzard_Exterior_Loop"));
			Dread = Load<USoundBase>(Sfx, TEXT("SFX_Dread_Bed_Loop"));
			Scare = Load<USoundBase>(Sfx, TEXT("SFX_Scare_Sting_01"));
			UIConfirm = Load<USoundBase>(Sfx, TEXT("SFX_UI_Confirm"));
			for (const TCHAR* Knock : { TEXT("SFX_Knock_Distant_01"), TEXT("SFX_Knock_Distant_02"), TEXT("SFX_Knock_Distant_03") })
			{
				Knocks.Add(Load<USoundBase>(Sfx, Knock));
			}
			DeskBellSound = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Desk_Bell"));
			HideWardrobe = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Hide_Wardrobe"));
			HideBed = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Hide_UnderBed"));
			KnockHollow = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Wall_Knock_Hollow"));
			KnockSolid = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Wall_Knock_Solid"));
			ClockTick = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Clock_Tick_Loop"));
			DoorUnlock = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Door_Unlock"));
			KeyPickup = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Key_Pickup"));
			PhotoPickup = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Photo_Pickup"));
			SecondExitAppear = LoadOptional<USoundBase>(Sfx, TEXT("SFX_SecondExit_Appear"));
			MusicBoxTune = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Nursery_MusicBox"));
			Heartbeat = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Heartbeat_Loop"));
			HideBreath = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Player_Breath_Hide_Loop"));
			LightFlicker = LoadOptional<USoundBase>(Sfx, TEXT("SFX_Light_Flicker"));

			Snow = LoadOptional<UMaterialInterface>(Surfaces, TEXT("MI_Snow"));
			if (!Snow)
			{
				Snow = Load<UMaterialInterface>(Surfaces, TEXT("MI_Linen_Ivory"));
			}
			SnowFlake = LoadOptional<UMaterialInterface>(Surfaces, TEXT("MI_SnowFlake"));
			if (!SnowFlake)
			{
				SnowFlake = Snow;
			}
			Walnut = Load<UMaterialInterface>(Surfaces, TEXT("MI_Wood_Walnut"));
			Bulb = Load<UMaterialInterface>(Surfaces, TEXT("MI_Emissive_Bulb"));
			GlassGreen = LoadOptional<UMaterialInterface>(Surfaces, TEXT("MI_Glass_Green"));

			// The kit's back plane is y = 0; the asset's front is whichever side its geometry occupies.
			if (const UStaticMesh* Wall = Load<UStaticMesh>(Greybox, TEXT("SM_Wall_4x3_Plain")))
			{
				bFrontPlusY = Wall->GetBoundingBox().GetCenter().Y > 0.0;
			}
			return Missing == 0;
		}
	};

	/** Builds geometry into a world. All sizes in cm; boxes are centred on their location. */
	struct FBuilder
	{
		UWorld* World = nullptr;
		UStaticMesh* Cube = nullptr;
		FPalette Palette;
		FKit Kit;
		int32 Counter = 0;
		int32 PropCounter = 0;
		FKamraHotelWingResult Wings;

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

		/** Rotation that turns an imported asset's front towards FacingYaw (world yaw in degrees). */
		FRotator Facing(float FacingYaw) const
		{
			return FRotator(0.0f, FacingYaw - (Kit.bFrontPlusY ? 90.0f : -90.0f), 0.0f);
		}

		/**
		 * Places a kit mesh. Anchor is the back-bottom-centre of the asset (or the bottom-centre when bCentred),
		 * so furniture can be put against a wall plane regardless of the asset's pivot.
		 */
		AStaticMeshActor* Prop(const FString& Label, UStaticMesh* Mesh, const FVector& Anchor, float FacingYaw, bool bCentred = false, const FVector& Scale = FVector::OneVector)
		{
			if (!Mesh)
			{
				return nullptr;
			}
			const FRotator Rotation = Facing(FacingYaw);
			const FBox Bounds = Mesh->GetBoundingBox();
			const float BackY = Kit.bFrontPlusY ? Bounds.Min.Y : Bounds.Max.Y;
			const FVector LocalAnchor = FVector(Bounds.GetCenter().X, bCentred ? Bounds.GetCenter().Y : BackY, Bounds.Min.Z) * Scale;
			const FVector Location = Anchor - Rotation.RotateVector(LocalAnchor);

			AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, Rotation);
			Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
			Actor->SetActorScale3D(Scale);
			Actor->SetActorLabel(FString::Printf(TEXT("%s_%02d"), *Label, ++PropCounter));
			Actor->SetFolderPath(TEXT("Props"));
			return Actor;
		}

		/**
		 * Top of the highest static mesh under (X, Y) and below FromZ, from component bounds
		 * (the editor-only world has no physics scene to trace against). Fallback if nothing is there.
		 */
		float SurfaceZ(float X, float Y, float FromZ, float Fallback) const
		{
			float Best = -BIG_NUMBER;
			for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
			{
				const UStaticMeshComponent* Comp = It->GetStaticMeshComponent();
				if (!Comp || !Comp->GetStaticMesh())
				{
					continue;
				}
				const FBox Box = Comp->Bounds.GetBox();
				if (X >= Box.Min.X && X <= Box.Max.X && Y >= Box.Min.Y && Y <= Box.Max.Y && Box.Max.Z <= FromZ)
				{
					Best = FMath::Max(Best, (float)Box.Max.Z);
				}
			}
			if (Best > -BIG_NUMBER)
			{
				return Best;
			}
			UE_LOG(LogKamra, Warning, TEXT("No surface under (%.0f, %.0f); using %.1f"), X, Y, Fallback);
			return Fallback;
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

		/** Wall sconce on a wall plane with its warm light just in front of the shade. */
		void Sconce(const FString& Label, const FVector& WallPoint, float FacingYaw, float Intensity, const FLinearColor& Color)
		{
			Prop(Label, Kit.WallSconce, WallPoint, FacingYaw);
			const FVector Out = FRotator(0.0f, FacingYaw, 0.0f).Vector();
			APointLight* Lamp = Light(TEXT("Light_") + Label, WallPoint + Out * 32.0f + FVector(0, 0, 8.0f), Intensity, Color, 420.0f);
			Cast<UPointLightComponent>(Lamp->GetLightComponent())->SetSourceRadius(10.0f);
		}

		/** Looping ambience that fades in inside a sphere. Stereo beds are not spatialised. */
		AAmbientSound* Ambient(const FString& Label, USoundBase* Sound, const FVector& Location, float InnerRadius, float Falloff, float Volume, bool bSpatialise)
		{
			if (!Sound)
			{
				return nullptr;
			}
			AAmbientSound* Ambient = World->SpawnActor<AAmbientSound>(Location, FRotator::ZeroRotator);
			UAudioComponent* Audio = Ambient->GetAudioComponent();
			Audio->SetSound(Sound);
			Audio->VolumeMultiplier = Volume;
			Audio->bAutoActivate = true;
			Audio->bOverrideAttenuation = true;
			FSoundAttenuationSettings& Att = Audio->AttenuationOverrides;
			Att.bAttenuate = true;
			Att.bSpatialize = bSpatialise;
			Att.AttenuationShape = EAttenuationShape::Sphere;
			Att.AttenuationShapeExtents = FVector(InnerRadius, 0.0f, 0.0f);
			Att.FalloffDistance = Falloff;
			Ambient->SetActorLabel(Label);
			Ambient->SetFolderPath(TEXT("Audio"));
			return Ambient;
		}

		/**
		 * Framed guest-room door in a wall that runs along Y at WallX, with the opening centred on GapCenterY.
		 * The kit frame's pivot is the opening's bottom-left corner on the wall's back plane.
		 */
		AKamraDoor* Door(const FString& Label, float WallX, float GapCenterY, AStaticMeshActor** OutFrame = nullptr, UStaticMesh* LeafOverride = nullptr)
		{
			const FRotator Rotation = Facing(180.0f); // asset front faces -X, local X runs along +Y
			const float Side = Kit.bFrontPlusY ? 1.0f : -1.0f;
			const FVector FrameOrigin(WallX + WallThickness * 0.5f + 2.0f, GapCenterY - 48.0f, 0.0f);

			AStaticMeshActor* Frame = World->SpawnActor<AStaticMeshActor>(FrameOrigin, Rotation);
			Frame->GetStaticMeshComponent()->SetStaticMesh(Kit.DoorFrame);
			Frame->SetActorLabel(Label + TEXT("_Frame"));
			Frame->SetFolderPath(TEXT("Gameplay"));
			if (OutFrame)
			{
				*OutFrame = Frame;
			}

			const FVector Hinge = FrameOrigin + Rotation.RotateVector(FVector(2.25f, 7.0f * Side, 0.0f));
			AKamraDoor* Door = World->SpawnActor<AKamraDoor>(Hinge, Rotation);
			Door->LeafMesh->SetStaticMesh(LeafOverride ? LeafOverride : Kit.DoorLeaf);
			Door->LeafMesh->SetRelativeLocation(FVector::ZeroVector);
			Door->LeafMesh->SetRelativeScale3D(FVector::OneVector);
			Door->OpenSound = Kit.DoorOpen;
			Door->CloseSound = Kit.DoorClose;
			Door->LockedSound = Kit.DoorLocked;
			Door->UnlockSound = Kit.DoorUnlock;
			Door->SetActorLabel(Label);
			Door->SetFolderPath(TEXT("Gameplay"));
			return Door;
		}

		/** A pickup using a kit mesh, its bottom resting at BottomCentre after Rotation is applied. */
		AKamraPickup* Pickup(const FString& Label, UStaticMesh* Mesh, const FVector& BottomCentre, const FRotator& Rotation, const FGameplayTag& Tag, const TCHAR* Name, const TCHAR* Description, bool bEvidence, bool bStackable = false, const FVector& Scale = FVector::OneVector)
		{
			const FBox Rotated = Mesh->GetBoundingBox().TransformBy(FTransform(Rotation, FVector::ZeroVector, Scale));
			const FVector Location = BottomCentre - FVector(Rotated.GetCenter().X, Rotated.GetCenter().Y, Rotated.Min.Z);

			AKamraPickup* Pickup = World->SpawnActor<AKamraPickup>(Location, Rotation);
			Pickup->Mesh->SetStaticMesh(Mesh);
			Pickup->Mesh->SetRelativeScale3D(Scale);
			Pickup->Item.ItemTag = Tag;
			Pickup->Item.DisplayName = FText::FromString(Name);
			Pickup->Item.Description = FText::FromString(Description);
			Pickup->Item.bIsEvidence = bEvidence;
			Pickup->Item.bStackable = bStackable;
			Pickup->PickupSound = Kit.PickupSound;
			Pickup->SetActorLabel(Label);
			Pickup->SetFolderPath(TEXT("Gameplay"));
			return Pickup;
		}

		/** Roll that turns the asset's front face up (for lying a picture frame flat). */
		FRotator FaceUp() const
		{
			const FVector Front(0.0f, Kit.bFrontPlusY ? 1.0f : -1.0f, 0.0f);
			const FRotator Candidate(0.0f, 0.0f, 90.0f);
			return Candidate.RotateVector(Front).Z > 0.5f ? Candidate : FRotator(0.0f, 0.0f, -90.0f);
		}
	};

	void Lighting(FBuilder& B, float SkyIntensity, float ExposureBias)
	{
		ASkyLight* Sky = B.World->SpawnActor<ASkyLight>(FVector(0, 0, 600), FRotator::ZeroRotator);
		Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Sky->GetLightComponent()->SetIntensity(SkyIntensity);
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
		S.VignetteIntensity = 0.7f;
		S.bOverride_FilmGrainIntensity = true;
		S.FilmGrainIntensity = 0.25f;
		S.bOverride_AutoExposureMinBrightness = true;
		S.AutoExposureMinBrightness = 1.0f; // EV100: dark rooms stay dark
		S.bOverride_AutoExposureMaxBrightness = true;
		S.AutoExposureMaxBrightness = 4.0f; // EV100
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = ExposureBias; // darker, horror-leaning exposure
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(0.9f, 0.9f, 0.9f, 1.0f);
		PostProcess->SetActorLabel(TEXT("PostProcess"));
		PostProcess->SetFolderPath(TEXT("Lighting"));
	}

	AKamraEventTrigger* MakeTrigger(FBuilder& B, const TCHAR* EventName, const FVector& Centre, const FVector& Extent, bool bOnce)
	{
		AKamraEventTrigger* Trigger = B.World->SpawnActor<AKamraEventTrigger>(Centre, FRotator::ZeroRotator);
		Trigger->Box->SetBoxExtent(Extent);
		Trigger->EventName = EventName;
		Trigger->bOnce = bOnce;
		Trigger->SetActorLabel(FString::Printf(TEXT("Trigger_%s"), EventName));
		Trigger->SetFolderPath(TEXT("Director"));
		return Trigger;
	}

	/** Bottom-centre a mesh component on its owner's origin. */
	void SeatMesh(UStaticMeshComponent* Comp, UStaticMesh* Mesh)
	{
		if (!Comp || !Mesh)
		{
			return;
		}
		Comp->SetStaticMesh(Mesh);
		const FBox Box = Mesh->GetBoundingBox();
		Comp->SetRelativeLocation(-FVector(Box.GetCenter().X, Box.GetCenter().Y, Box.Min.Z));
	}

	/** A working wall clock (face + hands) placed like a wall prop. */
	AKamraClock* MakeClock(FBuilder& B, const TCHAR* Label, const FVector& WallPoint, float FacingYaw, bool bSometimesBackwards)
	{
		const FKit& K = B.Kit;
		if (!K.WallClock)
		{
			return nullptr;
		}
		AStaticMeshActor* Placed = B.Prop(Label, K.WallClock, WallPoint, FacingYaw);
		const FTransform T = Placed->GetActorTransform();
		Placed->Destroy();
		AKamraClock* Clock = B.World->SpawnActor<AKamraClock>(T.GetLocation(), T.Rotator());
		Clock->Face->SetStaticMesh(K.WallClock);
		Clock->HourHand->SetStaticMesh(K.ClockHour);
		Clock->MinuteHand->SetStaticMesh(K.ClockMinute);
		Clock->bSometimesBackwards = bSometimesBackwards;
		Clock->SetActorLabel(Label);
		Clock->SetFolderPath(TEXT("Props"));
		return Clock;
	}

	void BuildLayout(FBuilder& B)
	{
		const FPalette& P = B.Palette;
		const FKit& K = B.Kit;
		const FLinearColor Tungsten(1.0f, 0.70f, 0.42f);
		const FLinearColor Cold(0.55f, 0.68f, 1.0f);

		// ================================================================ Exterior arrival
		// A porch in the blizzard in front of the hotel's south facade.
		B.Box(TEXT("Exterior_Ground"), FVector(0, -950, -10), FVector(1600, 900, 20), K.Snow);
		// Facade cladding around the entrance opening (X -100..100, 2.52 m high).
		B.Box(TEXT("Exterior_Facade"), FVector(-450, -521, 350), FVector(700, 2, 700), K.WoodDark);
		B.Box(TEXT("Exterior_Facade"), FVector(450, -521, 350), FVector(700, 2, 700), K.WoodDark);
		B.Box(TEXT("Exterior_Facade"), FVector(0, -521, 476), FVector(200, 2, 448), K.WoodDark);
		B.Box(TEXT("Exterior_FacadeUpper"), FVector(0, -505, 550), FVector(1600, 30, 300), K.WoodDark);
		// Upper-floor windows: most dark, one lit.
		for (int32 Index = 0; Index < 6; ++Index)
		{
			const float X = -625.0f + Index * 250.0f;
			const bool bLit = Index == 4;
			B.Box(TEXT("Exterior_Window"), FVector(X, -523, 560), FVector(120, 2, 150), bLit ? K.Bulb : P.Slate);
		}
		// Canopy over the entrance on two brass posts.
		B.Box(TEXT("Exterior_Canopy"), FVector(0, -680, 300), FVector(420, 300, 14), K.Walnut);
		B.Box(TEXT("Exterior_CanopyPost"), FVector(-195, -815, 150), FVector(10, 10, 300), P.Brass);
		B.Box(TEXT("Exterior_CanopyPost"), FVector(195, -815, 150), FVector(10, 10, 300), P.Brass);
		if (K.SnowDrift)
		{
			B.Prop(TEXT("Exterior_Drift"), K.SnowDrift, FVector(-520, -900, 0), 30.0f, true);
			B.Prop(TEXT("Exterior_Drift"), K.SnowDrift, FVector(480, -1050, 0), -60.0f, true);
		}
		// Invisible edges of the porch (the storm is the wall).
		for (const FVector& Edge : { FVector(-800, -950, 200), FVector(800, -950, 200) })
		{
			AStaticMeshActor* Blocker = B.Box(TEXT("Exterior_Blocker"), Edge, FVector(20, 900, 400), nullptr);
			Blocker->SetActorHiddenInGame(true);
		}
		AStaticMeshActor* BackBlocker = B.Box(TEXT("Exterior_Blocker"), FVector(0, -1400, 200), FVector(1600, 20, 400), nullptr);
		BackBlocker->SetActorHiddenInGame(true);

		B.Sconce(TEXT("Exterior_Sconce_W"), FVector(-160, -522, 200), -90.0f, 22.0f, Tungsten);
		B.Sconce(TEXT("Exterior_Sconce_E"), FVector(160, -522, 200), -90.0f, 22.0f, Tungsten);
		B.Light(TEXT("Light_Exterior_Moon"), FVector(0, -1150, 650), 70.0f, Cold, 1900.0f);
		B.Light(TEXT("Light_Exterior_Facade"), FVector(0, -1000, 420), 25.0f, Cold, 900.0f);

		AKamraSnowfall* Snow = B.World->SpawnActor<AKamraSnowfall>(FVector(0, -950, 300), FRotator::ZeroRotator);
		Snow->Extent = FVector(800, 460, 320);
		Snow->FlakeCount = 1400;
		Snow->Wind = FVector(220, -40, 0);
		Snow->FlakeMaterial = K.SnowFlake;
		Snow->SetActorLabel(TEXT("Snowfall_Exterior"));
		Snow->SetFolderPath(TEXT("Exterior"));

		// ================================================================ Lobby: X -600..600, Y -500..500, 4 m high
		const float LobbyH = 400.0f;
		B.Room(TEXT("Lobby"), FVector2D(-600, -500), FVector2D(600, 500), LobbyH, K.Marble, K.Plaster);
		B.Wall(false, -500, -600, 600, LobbyH, { { 0.0f, 200.0f, 252.0f } }, K.Wallpaper, TEXT("Lobby_WallS"));
		B.Wall(false, 500, -600, 600, LobbyH, { { 0.0f, 300.0f, 300.0f } }, K.Wallpaper, TEXT("Lobby_WallN"));
		B.Wall(true, -600, -500, 500, LobbyH, { { -380.0f, 110.0f, DoorGapHeight } }, K.Wallpaper, TEXT("Lobby_WallW")); // to the west gallery
		B.Wall(true, 600, -500, 500, LobbyH, { { 0.0f, 300.0f, 300.0f } }, K.Wallpaper, TEXT("Lobby_WallE"));             // to the grand hall

		// Entrance: a framed pair of glazed doors, open when you arrive.
		TArray<TObjectPtr<AKamraDoor>> Entrance;
		{
			const FRotator FrameRot = B.Facing(90.0f); // local X runs along +X
			AStaticMeshActor* Frame = B.World->SpawnActor<AStaticMeshActor>(FVector(-98, -512, 0), FrameRot);
			Frame->GetStaticMeshComponent()->SetStaticMesh(K.EntranceFrame);
			Frame->SetActorLabel(TEXT("Entrance_Frame"));
			Frame->SetFolderPath(TEXT("Gameplay"));
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const bool bLeft = Side == 0;
				AKamraDoor* Leaf = B.World->SpawnActor<AKamraDoor>(FVector(bLeft ? -97.0f : 97.0f, -500.0f, 0.0f), FRotator(0.0f, bLeft ? 0.0f : 180.0f, 0.0f));
				Leaf->LeafMesh->SetStaticMesh(K.EntranceLeaf);
				Leaf->LeafMesh->SetRelativeLocation(FVector::ZeroVector);
				Leaf->LeafMesh->SetRelativeScale3D(FVector::OneVector);
				Leaf->OpenSound = K.DoorOpen;
				Leaf->CloseSound = K.DoorClose;
				Leaf->LockedSound = K.DoorLocked;
				Leaf->bStartOpen = true;
				Leaf->OpenAngle = bLeft ? 80.0f : -80.0f; // both leaves swing into the lobby
				Leaf->SetActorLabel(bLeft ? TEXT("Entrance_DoorL") : TEXT("Entrance_DoorR"));
				Leaf->SetFolderPath(TEXT("Gameplay"));
				Entrance.Add(Leaf);
			}
		}

		// Plain burgundy rug with a brass border (no patterned carpets: the brief bans recognisable ones).
		B.Box(TEXT("Lobby_Rug"), FVector(0, -60, 0.5f), FVector(300, 420, 1), K.CarpetPlain);
		B.Box(TEXT("Lobby_RugBorder"), FVector(0, -60, 0.3f), FVector(316, 436, 0.8f), K.Brass);

		// Reception: counter facing the guests, the key rack behind it (one hook empty).
		B.Prop(TEXT("Reception_Desk"), K.ReceptionDesk, FVector(-376, 0, 0), 0.0f);
		B.Prop(TEXT("Reception_KeyRack"), K.KeyCubbyWall, FVector(-590, 0, 100), 0.0f);
		const FVector BellAt(-305, -55, B.SurfaceZ(-305, -55, 200, 110));
		B.Prop(TEXT("Reception_Bell"), K.DeskBell, BellAt, 0.0f, true);
		B.Prop(TEXT("Reception_Phone"), K.RotaryPhone, FVector(-312, -115, B.SurfaceZ(-312, -115, 200, 110)), 0.0f, true);
		if (K.GuestRegister)
		{
			B.Prop(TEXT("Reception_Register"), K.GuestRegister, FVector(-312, 60, B.SurfaceZ(-312, 60, 200, 110)), 0.0f, true);
		}

		AKamraInteractProp* Bell = B.World->SpawnActor<AKamraInteractProp>(BellAt + FVector(0, 0, 6), FRotator::ZeroRotator);
		Bell->Volume->SetBoxExtent(FVector(9.0f));
		Bell->Prompt = FText::FromString(TEXT("Ring the bell"));
		Bell->UseSound = K.DeskBellSound ? K.DeskBellSound : K.UIConfirm;
		Bell->EventName = TEXT("BellRung");
		Bell->NoiseRadius = 900.0f;
		Bell->Lines = { FText::FromString(TEXT("The ring goes a long way into the building.")), FText::FromString(TEXT("No one comes.")) };
		Bell->SetActorLabel(TEXT("Reception_BellUse"));
		Bell->SetFolderPath(TEXT("Gameplay"));

		for (const FVector2D& C : { FVector2D(-250, -300), FVector2D(250, -300), FVector2D(-250, 300), FVector2D(250, 300) })
		{
			B.Prop(TEXT("Lobby_Column"), K.Column, FVector(C.X, C.Y, 0), 90.0f, true, FVector(1.0f, 1.0f, LobbyH / 300.0f));
		}
		const float ChandelierDrop = K.Chandelier ? K.Chandelier->GetBoundingBox().GetSize().Z : 100.0f;
		B.Prop(TEXT("Lobby_Chandelier"), K.Chandelier, FVector(0, 0, LobbyH - ChandelierDrop), 90.0f, true);

		B.Box(TEXT("Lounge_SideTable"), FVector(450, 260, 35), FVector(70, 70, 70), P.Walnut);
		B.Prop(TEXT("Lounge_Armchair"), K.Armchair, FVector(450, 118, 0), 90.0f);
		B.Prop(TEXT("Lounge_Armchair"), K.Armchair, FVector(450, 402, 0), -90.0f);
		B.Prop(TEXT("Lobby_LuggageCart"), K.LuggageCart, FVector(-450, -490, 0), 90.0f);
		B.Sconce(TEXT("Lobby_Sconce_W"), FVector(-300, -490, 190), 90.0f, 16.0f, Tungsten);
		B.Sconce(TEXT("Lobby_Sconce_E"), FVector(300, -490, 190), 90.0f, 16.0f, Tungsten);

		// ================================================================ Corridor: X -150..150, Y 500..2500, 3 m high
		const float CorrH = 300.0f;
		B.Room(TEXT("Corridor"), FVector2D(-150, 500), FVector2D(150, 2500), CorrH, K.WoodDark, K.Plaster);
		B.Box(TEXT("Corridor_Runner"), FVector(0, 1500, 0.5f), FVector(200, 2000, 1), K.CarpetPlain);
		B.Box(TEXT("Corridor_RunnerBorder"), FVector(-103, 1500, 0.6f), FVector(6, 2000, 1.2f), K.Brass);
		B.Box(TEXT("Corridor_RunnerBorder"), FVector(103, 1500, 0.6f), FVector(6, 2000, 1.2f), K.Brass);
		B.Wall(true, -150, 500, 2500, CorrH, { { 1000.0f, DoorGapWidth, DoorGapHeight }, { 2200.0f, DoorGapWidth, DoorGapHeight } }, K.Wallpaper, TEXT("Corridor_WallW"));
		B.Wall(true, 150, 500, 2500, CorrH, { { 1600.0f, DoorGapWidth, DoorGapHeight } }, K.Wallpaper, TEXT("Corridor_WallE"));
		B.Wall(false, 2500, -150, 150, CorrH, { { 0.0f, 280.0f, 280.0f } }, K.Wallpaper, TEXT("Corridor_WallEnd")); // on to rooms 313+
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const float Y = 700.0f + Index * 420.0f;
			const bool bWest = Index % 2 == 0;
			B.Sconce(FString::Printf(TEXT("Corridor_Sconce%d"), Index + 1), FVector(bWest ? -140.0f : 140.0f, Y, 175.0f), bWest ? 0.0f : 180.0f, Index == 4 ? 0.0f : (Index == 3 ? 2.5f : 16.0f), Tungsten);
		}
		B.Prop(TEXT("Corridor_Frame"), K.PictureFrame, FVector(140, 880, 140), 180.0f);
		B.Prop(TEXT("Corridor_Frame"), K.PictureFrame, FVector(-140, 1400, 140), 0.0f);
		B.Prop(TEXT("Corridor_Frame"), K.PictureFrame, FVector(140, 2050, 140), 180.0f);

		// ================================================================ Guest rooms (4 x 4 m)
		const float RoomH = 280.0f;
		auto GuestRoom = [&](const FString& Name, float XMin, float XMax, float YCenter, UMaterialInterface* Floor, UMaterialInterface* Walls, bool bDoorOnEast, TArray<FKamraDevGap> BackGaps)
		{
			B.Room(Name, FVector2D(XMin, YCenter - 200), FVector2D(XMax, YCenter + 200), RoomH, Floor, K.Plaster);
			B.Wall(false, YCenter - 200, XMin, XMax, RoomH, {}, Walls, Name + TEXT("_WallS"));
			B.Wall(false, YCenter + 200, XMin, XMax, RoomH, {}, Walls, Name + TEXT("_WallN"));
			TArray<FBuilder::FGap> Gaps;
			for (const FKamraDevGap& Gap : BackGaps)
			{
				Gaps.Add({ Gap.Center, Gap.Width, Gap.Height });
			}
			B.Wall(true, bDoorOnEast ? XMin : XMax, YCenter - 200, YCenter + 200, RoomH, Gaps, Walls, Name + TEXT("_WallBack"));
		};
		GuestRoom(TEXT("Room310"), -550, -150, 1000, K.CarpetPlain, K.Wallpaper, true, {});
		GuestRoom(TEXT("Room311"), 150, 550, 1600, K.CarpetPlain, K.Wallpaper, false, {});
		GuestRoom(TEXT("Room312"), -550, -150, 2200, K.WoodDark, K.PaintTeal, true, { { 2200.0f, DoorGapWidth, DoorGapHeight } });

		// Room 310: bed (hide under it) and nightstand
		B.Prop(TEXT("Room310_Bed"), K.GuestBed, FVector(-540, 1015, 0), 0.0f);
		B.Prop(TEXT("Room310_Nightstand"), K.Nightstand, FVector(-540, 1140, 0), 0.0f);

		// Room 311: wardrobe (hide in it) and bed
		if (AStaticMeshActor* Wardrobe = B.Prop(TEXT("Room311_Wardrobe"), K.Wardrobe, FVector(540, 1480, 0), 180.0f))
		{
			const FTransform T = Wardrobe->GetActorTransform();
			const float Side = K.bFrontPlusY ? 1.0f : -1.0f;
			for (const TPair<UStaticMesh*, FVector>& DoorPart : { TPair<UStaticMesh*, FVector>(K.WardrobeDoorL, FVector(0, 75 * Side, 10)), TPair<UStaticMesh*, FVector>(K.WardrobeDoorR, FVector(130, 75 * Side, 10)) })
			{
				AStaticMeshActor* Leaf = B.World->SpawnActor<AStaticMeshActor>(T.TransformPosition(DoorPart.Value), T.Rotator());
				Leaf->GetStaticMeshComponent()->SetStaticMesh(DoorPart.Key);
				Leaf->SetActorLabel(FString::Printf(TEXT("Room311_WardrobeDoor_%02d"), ++B.PropCounter));
				Leaf->SetFolderPath(TEXT("Props"));
			}
		}
		B.Prop(TEXT("Room311_Bed"), K.GuestBed, FVector(540, 1690, 0), 180.0f);

		// Room 312, the Nursery: cot and toy shelf (the three toys are missing from its top)
		B.Prop(TEXT("Room312_Crib"), K.Crib, FVector(-400, 2390, 0), -90.0f);
		AStaticMeshActor* Shelf = B.Prop(TEXT("Room312_ToyShelf"), K.ToyShelf, FVector(-540, 2063, 0), 0.0f); // clear of the second exit
		const float ShelfTop = Shelf ? Shelf->GetComponentsBoundingBox().Max.Z : 111.0f;

		// ================================================================ Doors
		B.Door(TEXT("Door_Room310"), -150.0f, 1000.0f);
		B.Door(TEXT("Door_Room311"), 150.0f, 1600.0f);
		AKamraDoor* Door312 = B.Door(TEXT("Door_Room312"), -150.0f, 2200.0f);
		Door312->bLocked = true;
		Door312->RequiredKeyTag = KamraTags::Item_Key_Room312;
		Door312->LockedMessage = FText::FromString(TEXT("Locked. Something scratches on the other side."));
		B.Prop(TEXT("Plaque_310"), K.Plaque310, FVector(-140, 1085, 150), 0.0f);
		B.Prop(TEXT("Plaque_311"), K.Plaque311, FVector(140, 1685, 150), 180.0f);
		B.Prop(TEXT("Plaque_312"), K.Plaque312, FVector(-140, 2285, 150), 0.0f);

		// ================================================================ The second exit and the room behind it
		AStaticMeshActor* SecretFrame = nullptr;
		AKamraDoor* SecretDoor = B.Door(TEXT("Door_SecondExit"), -550.0f, 2200.0f, &SecretFrame, K.SecretDoorLeaf);
		SecretDoor->OpenSound = K.DoorOpen;
		AStaticMeshActor* WallPatch = B.Box(TEXT("Room312_WallPatch"), FVector(-550, 2200, DoorGapHeight * 0.5f), FVector(WallThickness, DoorGapWidth + 2.0f, DoorGapHeight), K.PaintTeal);

		// Behind the nursery wall: the lobby desk again, as it was in 1974. It should not fit here.
		const FVector2D IMin(-1150, 1950), IMax(-560, 2450);
		B.Room(TEXT("Impossible"), IMin, IMax, 300.0f, K.Marble, K.Plaster);
		B.Wall(true, -1150, 1950, 2450, 300.0f, {}, K.Wallpaper, TEXT("Impossible_WallW"));
		B.Wall(false, 1950, -1150, -560, 300.0f, {}, K.Wallpaper, TEXT("Impossible_WallS"));
		B.Wall(false, 2450, -1150, -560, 300.0f, {}, K.Wallpaper, TEXT("Impossible_WallN"));
		B.Prop(TEXT("Impossible_Desk"), K.ReceptionDesk, FVector(-1140, 2200, 0), 0.0f);
		B.Prop(TEXT("Impossible_KeyRack"), K.KeyCubbyWall, FVector(-850, 2440, 100), -90.0f);
		B.Prop(TEXT("Impossible_Bell"), K.DeskBell, FVector(-1080, 2120, B.SurfaceZ(-1080, 2120, 200, 110)), 0.0f, true);
		if (K.BankersLamp)
		{
			B.Prop(TEXT("Impossible_Lamp"), K.BankersLamp, FVector(-1085, 2300, B.SurfaceZ(-1085, 2300, 200, 110)), 0.0f, true);
		}
		if (AKamraClock* Clock = MakeClock(B, TEXT("Impossible_Clock"), FVector(-900, 2440, 210), -90.0f, false))
		{
			Clock->StartHour = 3.0f;     // stopped at three
			Clock->TimeScale = 0.0f;
		}
		B.Light(TEXT("Light_Impossible_Lamp"), FVector(-1060, 2260, 170), 12.0f, Tungsten, 520.0f);

		AKamraPickup* Photo = B.Pickup(TEXT("Pickup_Photograph1974"), K.PictureFrame, FVector(-1075, 2200, B.SurfaceZ(-1075, 2200, 200, 110)), B.FaceUp(), KamraTags::Item_Evidence_Photograph1974,
			TEXT("Photograph, 1999"), TEXT("You, outside the Bellwether in the snow. Dated on the back: December 1999. Your paperwork says it is 1978."), true);

		// ================================================================ Nursery puzzle
		AKamraNurseryPuzzle* Nursery = B.World->SpawnActor<AKamraNurseryPuzzle>(FVector(-350, 2200, 0), FRotator::ZeroRotator);
		Nursery->SetActorLabel(TEXT("NurseryPuzzle"));
		Nursery->SetFolderPath(TEXT("Director"));
		struct FToyDef { const TCHAR* Name; FGameplayTag Tag; UStaticMesh* Mesh; float Y; };
		const FToyDef Toys[] = {
			{ TEXT("spinning top"), KamraTags::Item_Toy_SpinningTop, K.SpinningTop, 2030.0f },
			{ TEXT("toy block"), KamraTags::Item_Toy_Block, K.ToyBlock, 2063.0f },
			{ TEXT("music box"), KamraTags::Item_Toy_MusicBox, K.MusicBox, 2096.0f },
		};
		for (const FToyDef& Toy : Toys)
		{
			AKamraToySocket* Socket = B.World->SpawnActor<AKamraToySocket>(FVector(-524, Toy.Y, ShelfTop + 0.5f), FRotator(0, 90, 0));
			Socket->RequiredTag = Toy.Tag;
			Socket->ToyName = FText::FromString(Toy.Name);
			Socket->PlaceSound = K.PickupSound;
			Socket->Volume->SetBoxExtent(FVector(12.0f, 12.0f, 10.0f));
			SeatMesh(Socket->ToyMesh, Toy.Mesh);
			Socket->SetActorLabel(FString::Printf(TEXT("ToySocket_%s"), Toy.Name).Replace(TEXT(" "), TEXT("")));
			Socket->SetFolderPath(TEXT("Gameplay"));
			Nursery->Sockets.Add(Socket);
		}
		struct FPanelDef { FVector Location; float Yaw; bool bHollow; };
		const FPanelDef Panels[] = {
			{ FVector(-538, 2200, 120), 0.0f, true },   // back wall: the second exit
			{ FVector(-350, 2388, 120), 90.0f, false },  // north
			{ FVector(-350, 2012, 120), 90.0f, false },  // south
			{ FVector(-162, 2330, 120), 0.0f, false },   // corridor side
		};
		for (const FPanelDef& Def : Panels)
		{
			AKamraKnockPanel* Panel = B.World->SpawnActor<AKamraKnockPanel>(Def.Location, FRotator(0, Def.Yaw, 0));
			Panel->bHollow = Def.bHollow;
			Panel->HollowSound = K.KnockHollow ? K.KnockHollow : (K.Knocks.Num() ? K.Knocks[0] : nullptr);
			Panel->SolidSound = K.KnockSolid ? K.KnockSolid : K.DoorClose;
			Panel->SetActorLabel(Def.bHollow ? TEXT("KnockPanel_Hollow") : TEXT("KnockPanel_Solid"));
			Panel->SetFolderPath(TEXT("Gameplay"));
			Nursery->Panels.Add(Panel);
		}
		Nursery->SecretDoor = SecretDoor;
		Nursery->HideOnReveal = { WallPatch };
		Nursery->ShowOnReveal = { SecretFrame };
		Nursery->ToysReturnedSound = K.MusicBoxTune ? K.MusicBoxTune : (K.Knocks.Num() > 1 ? K.Knocks[1] : nullptr);
		Nursery->RevealSound = K.SecondExitAppear ? K.SecondExitAppear : K.DoorOpen;
		AAmbientSound* Scratch = B.Ambient(TEXT("Amb_Room312_WallScratch"), K.WallScratch, FVector(-545, 2320, 100), 80.0f, 700.0f, 0.9f, true);
		Nursery->ScratchSound = Scratch;

		// ================================================================ Pickups
		// The key: on the carpet by the bed in 311 (a knock answers the bell from there).
		AKamraPickup* Key = B.Pickup(TEXT("Pickup_Key312"), K.RoomKey, FVector(300, 1700, 1.5f), FRotator(0, 35, 0), KamraTags::Item_Key_Room312,
			TEXT("Room 312 key"), TEXT("Brass, on a burgundy fob. Warm, as if someone was just holding it."), false);
		// The toys, scattered through the hotel.
		TArray<TObjectPtr<AKamraPickup>> ToyPickups;
		ToyPickups.Add(B.Pickup(TEXT("Pickup_SpinningTop"), K.SpinningTop, FVector(450, 260, B.SurfaceZ(450, 260, 200, 70)), FRotator(0, 20, 0), KamraTags::Item_Toy_SpinningTop,
			TEXT("Spinning top"), TEXT("Painted wood, the colours rubbed pale by small hands."), false));
		ToyPickups.Add(B.Pickup(TEXT("Pickup_ToyBlock"), K.ToyBlock, FVector(-514, 1140, B.SurfaceZ(-514, 1140, 200, 56)), FRotator(0, 70, 0), KamraTags::Item_Toy_Block,
			TEXT("Toy block"), TEXT("One face is blank where a letter should be."), false));
		ToyPickups.Add(B.Pickup(TEXT("Pickup_MusicBox"), K.MusicBox, FVector(70, 2430, 0.0f), FRotator(0, -30, 0), KamraTags::Item_Toy_MusicBox,
			TEXT("Music box"), TEXT("Set down neatly in the dark, facing the wall. It is still warm."), false));
		// Bottles to throw.
		UStaticMesh* BottleMesh = K.Bottle ? K.Bottle : K.Cylinder;
		const FVector BottleScale = K.Bottle ? FVector::OneVector : FVector(0.07f, 0.07f, 0.26f);
		for (const FVector& Where : { FVector(-430, -380, 0.0f), FVector(90, 1260, 0.0f), FVector(400, 1420, 0.0f) })
		{
			AKamraPickup* Bottle = B.Pickup(TEXT("Pickup_Bottle"), BottleMesh, Where, FRotator::ZeroRotator, KamraTags::Item_Tool_Bottle,
				TEXT("Empty bottle"), TEXT("Throw it (Q / RB). The crash will draw attention somewhere else."), false, /*bStackable*/ true, BottleScale);
			if (!K.Bottle && K.GlassGreen)
			{
				Bottle->Mesh->SetMaterial(0, K.GlassGreen);
			}
			else if (!K.Bottle)
			{
				Bottle->Mesh->SetMaterial(0, P.Forest);
			}
		}

		// ================================================================ Hiding spots
		{
			AKamraHidingSpot* Wardrobe = B.World->SpawnActor<AKamraHidingSpot>(FVector(500, 1480, 0), FRotator(0, 180, 0));
			Wardrobe->SpotKind = TEXT("Wardrobe");
			Wardrobe->HidePrompt = FText::FromString(TEXT("Hide in the wardrobe"));
			Wardrobe->Volume->SetRelativeLocation(FVector(48, 0, 110)); // local +X is towards the room (yaw 180)
			Wardrobe->Volume->SetBoxExtent(FVector(8, 62, 100));
			Wardrobe->ViewPoint->SetRelativeLocation(FVector(5, 0, 165));
			Wardrobe->ExitPoint->SetRelativeLocation(FVector(110, 0, 0));
			Wardrobe->EnterSound = K.HideWardrobe;
			Wardrobe->ExitSound = K.HideWardrobe;
			Wardrobe->SetActorLabel(TEXT("Hide_Room311_Wardrobe"));
			Wardrobe->SetFolderPath(TEXT("Gameplay"));

			AKamraHidingSpot* Bed = B.World->SpawnActor<AKamraHidingSpot>(FVector(-440, 1015, 0), FRotator(0, 0, 0));
			Bed->SpotKind = TEXT("Bed");
			Bed->HidePrompt = FText::FromString(TEXT("Hide under the bed"));
			Bed->Volume->SetRelativeLocation(FVector(118, 0, 30)); // the foot of the bed
			Bed->Volume->SetBoxExtent(FVector(8, 72, 30));
			Bed->ViewPoint->SetRelativeLocation(FVector(30, 0, 16));
			Bed->ExitPoint->SetRelativeLocation(FVector(185, 0, 0));
			Bed->EnterSound = K.HideBed;
			Bed->ExitSound = K.HideBed;
			Bed->SetActorLabel(TEXT("Hide_Room310_Bed"));
			Bed->SetFolderPath(TEXT("Gameplay"));
		}

		// ================================================================ The Stiltwalker
		AKamraStiltwalker* Creature = B.World->SpawnActor<AKamraStiltwalker>(FVector(-900, 2200, 120), FRotator::ZeroRotator);
		Creature->SetActorLabel(TEXT("Stiltwalker"));
		Creature->SetFolderPath(TEXT("Director"));
		{
			FKamraWaypointGraph& G = Creature->Graph;
			const int32 L0 = G.Add(FVector(0, -350, 0), TEXT("Lobby"));
			const int32 L1 = G.Add(FVector(-470, -380, 0), TEXT("Lobby"));
			const int32 L2 = G.Add(FVector(-470, 330, 0), TEXT("Lobby"));
			const int32 L3 = G.Add(FVector(0, 0, 0), TEXT("Lobby"));
			const int32 L4 = G.Add(FVector(420, -330, 0), TEXT("Lobby"));
			const int32 L5 = G.Add(FVector(300, 260, 0), TEXT("Lobby"));
			const int32 L6 = G.Add(FVector(0, 420, 0), TEXT("Lobby"));
			const int32 C0 = G.Add(FVector(0, 620, 0), TEXT("Corridor"));
			const int32 C1 = G.Add(FVector(0, 1000, 0), TEXT("Corridor"));
			const int32 C2 = G.Add(FVector(0, 1600, 0), TEXT("Corridor"));
			const int32 C3 = G.Add(FVector(0, 2200, 0), TEXT("Corridor"));
			const int32 C4 = G.Add(FVector(0, 2420, 0), TEXT("Corridor"));
			const int32 D310 = G.Add(FVector(-150, 1000, 0), TEXT("Room310"));
			const int32 R310a = G.Add(FVector(-250, 990, 0), TEXT("Room310"));
			const int32 R310b = G.Add(FVector(-250, 1150, 0), TEXT("Room310"));
			const int32 D311 = G.Add(FVector(150, 1600, 0), TEXT("Room311"));
			const int32 R311a = G.Add(FVector(260, 1600, 0), TEXT("Room311"));
			const int32 R311b = G.Add(FVector(390, 1480, 0), TEXT("Room311"));
			const int32 R311c = G.Add(FVector(250, 1740, 0), TEXT("Room311"));
			const int32 D312 = G.Add(FVector(-150, 2200, 0), TEXT("Room312"), 1);
			const int32 R312a = G.Add(FVector(-290, 2200, 0), TEXT("Room312"), 1);
			const int32 R312b = G.Add(FVector(-420, 2120, 0), TEXT("Room312"), 1);
			const int32 S0 = G.Add(FVector(-550, 2200, 0), TEXT("SecondExit"), 2);
			const int32 I0 = G.Add(FVector(-780, 2200, 0), TEXT("Impossible"), 2);
			const int32 I1 = G.Add(FVector(-960, 2080, 0), TEXT("Impossible"), 2);
			for (const FIntPoint& L : { FIntPoint(L0, L1), FIntPoint(L0, L3), FIntPoint(L0, L4), FIntPoint(L1, L2), FIntPoint(L1, L3), FIntPoint(L2, L3), FIntPoint(L2, L6),
				FIntPoint(L3, L4), FIntPoint(L3, L5), FIntPoint(L3, L6), FIntPoint(L4, L5), FIntPoint(L5, L6), FIntPoint(L6, C0), FIntPoint(C0, C1), FIntPoint(C1, C2),
				FIntPoint(C2, C3), FIntPoint(C3, C4), FIntPoint(C1, D310), FIntPoint(D310, R310a), FIntPoint(R310a, R310b), FIntPoint(C2, D311), FIntPoint(D311, R311a),
				FIntPoint(R311a, R311b), FIntPoint(R311a, R311c), FIntPoint(C3, D312), FIntPoint(D312, R312a), FIntPoint(R312a, R312b), FIntPoint(R312a, S0), FIntPoint(S0, I0), FIntPoint(I0, I1) })
			{
				G.Link(L.X, L.Y);
			}

			// ---- The rest of the hotel: public rooms, service wing, the long guest corridor
			FKamraRuntimeKit RuntimeKit;
			RuntimeKit.LoadAll();
			FKamraRuntimeBuilder Runtime;
			Runtime.World = B.World;
			Runtime.Kit = &RuntimeKit;
			FKamraHotelWingLinks WingLinks;
			WingLinks.LobbyCentreNode = L3;
			WingLinks.CorridorEndNode = C4;
			B.Wings = BuildHotelWings(Runtime, G, WingLinks);
		}

		// ================================================================ Director, triggers, checkpoint
		AKamraHorrorDirector* Director = B.World->SpawnActor<AKamraHorrorDirector>(FVector(0, 0, 500), FRotator::ZeroRotator);
		Director->SetActorLabel(TEXT("HorrorDirector"));
		Director->SetFolderPath(TEXT("Director"));
		Director->Creature = Creature;
		Director->CreatureSpawn = FVector(-470, 330, 0); // behind the lobby columns
		Director->Nursery = Nursery;
		Director->Room312Door = Door312;
		Director->EntranceDoors = Entrance;
		Director->KeyPickup = Key;
		Director->PhotoPickup = Photo;
		Director->ToyPickups = ToyPickups;
		Director->Bell = Bell;
		Director->BellAnswerLocation = FVector(420, 1600, 150);
		Director->KnockLocations = { FVector(0, 2450, 150), FVector(-420, 1100, 150), FVector(520, -440, 220), FVector(460, 1750, 150) };
		Director->KnockLocations.Append(B.Wings.KnockLocations);
		Director->KnockSounds = K.Knocks;
		Director->DreadBed = K.Dread;
		Director->ScareSting = K.Scare;
		Director->Heartbeat = K.Heartbeat;
		Director->HideBreath = K.HideBreath;
		Director->FlickerSound = K.LightFlicker;
		for (APointLight* Light : B.Wings.FlickerLights)
		{
			Director->FlickerLights.AddUnique(Light);
		}
		for (TActorIterator<APointLight> It(B.World); It; ++It)
		{
			if (It->GetActorLabel().Contains(TEXT("Sconce")) || It->GetActorLabel().Contains(TEXT("Room31")) || It->GetActorLabel().Contains(TEXT("Lobby_Desk")))
			{
				Director->FlickerLights.Add(*It);
			}
		}
		if (K.KeyPickup)
		{
			Key->PickupSound = K.KeyPickup;
		}
		if (K.PhotoPickup)
		{
			Photo->PickupSound = K.PhotoPickup;
		}
		Director->Triggers = {
			MakeTrigger(B, TEXT("EnteredLobby"), FVector(0, -330, 100), FVector(300, 60, 150), true),
			MakeTrigger(B, TEXT("EnteredCorridor"), FVector(0, 720, 100), FVector(140, 60, 150), true),
			MakeTrigger(B, TEXT("SecureEvidence"), FVector(0, 0, 100), FVector(560, 460, 200), false),
			MakeTrigger(B, TEXT("ExitHotel"), FVector(0, -640, 100), FVector(260, 80, 200), false),
		};

		// ---- The hub: night clerk behind the desk, the register on it, the evidence board in the grand hall
		if (AKamraAttendant* Attendant = B.World->SpawnActor<AKamraAttendant>(FVector(-470, -40, 100), FRotator(0, 0, 0)))
		{
			Attendant->SetActorLabel(TEXT("Attendant"));
			Attendant->SetFolderPath(TEXT("Hub"));
		}
		if (AKamraRegister* Register = B.World->SpawnActor<AKamraRegister>(FVector(-312, 60, B.SurfaceZ(-312, 60, 200, 110) + 8.0f), FRotator::ZeroRotator))
		{
			Register->SetActorLabel(TEXT("Register"));
			Register->SetFolderPath(TEXT("Hub"));
		}
		if (AKamraEvidenceBoard* Board = B.World->SpawnActor<AKamraEvidenceBoard>(B.Wings.EvidenceBoardSpot + FVector(0, -12, 30), FRotator(0, -90, 0)))
		{
			Board->SetActorLabel(TEXT("EvidenceBoard"));
			Board->SetFolderPath(TEXT("Hub"));
		}

		// ---- The story (Docs/STORY.md): the people, the papers, the voices, and where it can end
		struct FResidentSpot { int32 Who; FVector At; float Yaw; FVector Ghost; };
		const FResidentSpot Residents[] = {
			{ 0, FVector(2650, -875, 95), -90.0f, FVector(-200, -270, 95) },  // Mr. Harrow, at the ballroom piano, his back to you
			{ 1, FVector(4600, 300, 95), 180.0f, FVector(-200, -170, 95) },   // Arthur Bell, by the boiler
			{ 2, FVector(-2650, -500, 95), 0.0f, FVector(-200, -70, 95) },    // Evelyn, by the library fire
		};
		for (const FResidentSpot& Spot : Residents)
		{
			if (AKamraResident* Resident = B.World->SpawnActor<AKamraResident>(Spot.At, FRotator(0, Spot.Yaw, 0)))
			{
				Resident->Resident = Spot.Who;
				Resident->GhostLocation = Spot.Ghost;
				Resident->GhostYaw = 180.0f; // in a line, facing the desk
				Resident->SetActorLabel(FString::Printf(TEXT("Resident_%d"), Spot.Who));
				Resident->SetFolderPath(TEXT("Story"));
			}
		}
		for (const FKamraDocument& Doc : FKamraStory::Documents())
		{
			if (Doc.Chapter != -1)
			{
				continue;
			}
			const float Z = B.SurfaceZ(Doc.Location.X, Doc.Location.Y, 200.0f, 0.0f) + 12.0f;
			if (AKamraDocumentPickup* Paper = B.World->SpawnActor<AKamraDocumentPickup>(FVector(Doc.Location.X, Doc.Location.Y, Z), FRotator::ZeroRotator))
			{
				Paper->DocumentId = Doc.Id;
				Paper->SetActorLabel(FString::Printf(TEXT("Doc_%s"), *Doc.Id.ToString()));
				Paper->SetFolderPath(TEXT("Story/Documents"));
			}
		}
		if (AKamraHubVoices* Voices = B.World->SpawnActor<AKamraHubVoices>(FVector(0, 0, 200), FRotator::ZeroRotator))
		{
			Voices->SetActorLabel(TEXT("HubVoices"));
			Voices->SetFolderPath(TEXT("Story"));
		}
		if (AKamraEndingSpot* Doors = B.World->SpawnActor<AKamraEndingSpot>(FVector(0, -560, 100), FRotator::ZeroRotator))
		{
			Doors->Ending = TEXT("Acceptance");
			Doors->SetActorLabel(TEXT("Ending_Acceptance"));
			Doors->SetFolderPath(TEXT("Story"));
		}
		if (AKamraEndingSpot* Boiler = B.World->SpawnActor<AKamraEndingSpot>(FVector(4850, 380, 100), FRotator::ZeroRotator))
		{
			Boiler->Ending = TEXT("Fire");
			Boiler->SetActorLabel(TEXT("Ending_Fire"));
			Boiler->SetFolderPath(TEXT("Story"));
		}
		if (AKamraBellman* Bellman = B.World->SpawnActor<AKamraBellman>(FVector(0, 0, -2000), FRotator::ZeroRotator))
		{
			Bellman->SetActorLabel(TEXT("Bellman"));
			Bellman->SetFolderPath(TEXT("Story"));
		}
		if (AKamraFootprints* Prints = B.World->SpawnActor<AKamraFootprints>(FVector(0, 0, 0), FRotator::ZeroRotator))
		{
			Prints->SetActorLabel(TEXT("Footprints"));
			Prints->SetFolderPath(TEXT("Story"));
		}
		if (AKamraRoom312Night* Night312 = B.World->SpawnActor<AKamraRoom312Night>(FVector(-650, 2200, 0), FRotator::ZeroRotator))
		{
			Night312->SetActorLabel(TEXT("Room312_Night4"));
			Night312->SetFolderPath(TEXT("Story"));
		}
		if (AKamraDinnerScene* Dinner = B.World->SpawnActor<AKamraDinnerScene>(FVector(2200, -1400, 0), FRotator::ZeroRotator))
		{
			Dinner->SetActorLabel(TEXT("DinnerScene"));
			Dinner->SetFolderPath(TEXT("Story"));
		}
		if (AKamraCharlotte* Charlotte = B.World->SpawnActor<AKamraCharlotte>(FVector(0, -1250, B.SurfaceZ(0, -1250, 200.0f, 0.0f)), FRotator(0, 90, 0)))
		{
			Charlotte->SetActorLabel(TEXT("Charlotte"));
			Charlotte->SetFolderPath(TEXT("Story"));
		}

		AKamraCheckpointTrigger* Checkpoint = B.World->SpawnActor<AKamraCheckpointTrigger>(FVector(0, 600, 100), FRotator::ZeroRotator);
		Checkpoint->Box->SetBoxExtent(FVector(140, 60, 100));
		Checkpoint->SetActorLabel(TEXT("Checkpoint_Corridor"));
		Checkpoint->SetFolderPath(TEXT("Gameplay"));

		// Arrival: outside, under the canopy, facing the doors.
		APlayerStart* Start = B.World->SpawnActor<APlayerStart>(FVector(0, -1150, 100), FRotator(0, 90, 0));
		Start->SetActorLabel(TEXT("PlayerStart"));

		// ================================================================ Lighting and ambience
		B.Light(TEXT("Light_Lobby_Chandelier"), FVector(0, 0, LobbyH - ChandelierDrop * 0.6f), 140.0f, Tungsten, 1300.0f);
		B.Light(TEXT("Light_Lobby_Desk"), FVector(-300, 0, 260), 50.0f, Tungsten, 500.0f);
		B.Light(TEXT("Light_Lobby_Lounge"), FVector(450, 260, 220), 40.0f, Tungsten, 550.0f);
		B.Light(TEXT("Light_Room310"), FVector(-350, 1000, 240), 30.0f, Tungsten, 450.0f);
		B.Light(TEXT("Light_Room311"), FVector(350, 1600, 240), 22.0f, Tungsten, 450.0f);
		B.Light(TEXT("Light_Room312_Cold"), FVector(-350, 2200, 240), 18.0f, Cold, 450.0f);
		Lighting(B, 0.06f, -1.25f);

		B.Ambient(TEXT("Amb_Exterior_Blizzard"), K.Blizzard, FVector(0, -950, 200), 520.0f, 450.0f, 0.9f, false);
		B.Ambient(TEXT("Amb_Lobby_RoomTone"), K.ToneLobby, FVector(0, 0, 200), 650.0f, 500.0f, 0.8f, false);
		B.Ambient(TEXT("Amb_Lobby_WindGusts"), K.WindInterior, FVector(0, -440, 200), 250.0f, 700.0f, 0.7f, false);
		B.Ambient(TEXT("Amb_Corridor_RoomTone"), K.ToneCorridor, FVector(0, 1500, 150), 950.0f, 350.0f, 0.8f, false);
		if (K.ClockTick)
		{
			B.Ambient(TEXT("Amb_Impossible_Clock"), K.ClockTick, FVector(-900, 2440, 200), 120.0f, 500.0f, 0.6f, true);
		}

		// The hotel uses the First Person game mode Blueprint (KAMRA character, controller and HUD).
		if (UClass* GameMode = LoadClass<AGameModeBase>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonGameMode.BP_FirstPersonGameMode_C")))
		{
			B.World->GetWorldSettings()->DefaultGameMode = GameMode;
		}
	}

	/** "Night Desk": the reception at midnight, seen from the guest's side. */
	void BuildTitle(FBuilder& B)
	{
		const FKit& K = B.Kit;
		const FLinearColor Lamp(1.0f, 0.62f, 0.32f);   // ~2700K
		const FLinearColor Cold(0.5f, 0.64f, 1.0f);

		B.Room(TEXT("Title"), FVector2D(-450, -520), FVector2D(340, 520), 420.0f, K.Marble, K.Plaster);
		// Back wall with two tall windows onto the storm.
		B.Wall(true, 340, -520, 520, 420.0f, { { -330.0f, 150.0f, 330.0f }, { 330.0f, 150.0f, 330.0f } }, K.Wallpaper, TEXT("Title_WallBack"));
		for (const float Y : { -330.0f, 330.0f })
		{
			B.Box(TEXT("Title_WindowSill"), FVector(340, Y, 45), FVector(30, 150, 90), K.WoodDark);
		}
		B.Wall(false, -520, -450, 340, 420.0f, {}, K.Wallpaper, TEXT("Title_WallS"));
		B.Wall(false, 520, -450, 340, 420.0f, {}, K.Wallpaper, TEXT("Title_WallN"));
		B.Wall(true, -450, -520, 520, 420.0f, {}, K.Wallpaper, TEXT("Title_WallFront"));

		// The desk faces the camera; the key rack hangs behind it, one hook empty (312).
		B.Prop(TEXT("Title_Desk"), K.ReceptionDesk, FVector(220, 0, 0), 180.0f);
		AStaticMeshActor* Rack = B.Prop(TEXT("Title_KeyRack"), K.KeyCubbyWall, FVector(330, -10, 115), 180.0f);
		const float DeskTop = B.SurfaceZ(150, 0, 200, 110);
		AStaticMeshActor* Bell = B.Prop(TEXT("Title_Bell"), K.DeskBell, FVector(150, -60, DeskTop), 180.0f, true);
		Bell->Tags.Add(TEXT("TitleBell"));
		AStaticMeshActor* Phone = B.Prop(TEXT("Title_Phone"), K.RotaryPhone, FVector(155, 110, DeskTop), 160.0f, true);
		Phone->Tags.Add(TEXT("TitlePhone"));
		if (K.GuestRegister)
		{
			B.Prop(TEXT("Title_Register"), K.GuestRegister, FVector(150, 20, DeskTop), 180.0f, true);
		}
		if (K.BankersLamp)
		{
			B.Prop(TEXT("Title_BankersLamp"), K.BankersLamp, FVector(160, -150, DeskTop), 200.0f, true);
		}
		MakeClock(B, TEXT("Title_Clock"), FVector(330, 230, 300), 180.0f, /*bSometimesBackwards*/ true);
		// The 312 key, hanging on its hook (shown only on some visits).
		if (Rack)
		{
			const FBox RackBox = Rack->GetComponentsBoundingBox();
			AStaticMeshActor* Key312 = B.Prop(TEXT("Title_Key312"), K.RoomKey, FVector(RackBox.Min.X - 1.0f, RackBox.GetCenter().Y + 20.0f, RackBox.Max.Z - 30.0f), 180.0f, true);
			Key312->SetActorRotation(FRotator(0, 0, 90));
			Key312->Tags.Add(TEXT("TitleKey312"));
			Key312->SetActorHiddenInGame(true);
		}

		// Gilt lettering on the wall above the rack.
		ATextRenderActor* Title = B.World->SpawnActor<ATextRenderActor>(FVector(328, 0, 330), FRotator(0, 180, 0));
		Title->GetTextRender()->SetText(FText::FromString(TEXT("K A M R A")));
		Title->GetTextRender()->SetTextRenderColor(FColor(235, 186, 96));
		Title->GetTextRender()->SetHorizontalAlignment(EHTA_Center);
		Title->GetTextRender()->SetWorldSize(46.0f);
		Title->SetActorLabel(TEXT("Title_Lettering"));
		ATextRenderActor* Subtitle = B.World->SpawnActor<ATextRenderActor>(FVector(328, 0, 300), FRotator(0, 180, 0));
		Subtitle->GetTextRender()->SetText(FText::FromString(TEXT("EVERY GUEST IS EXPECTED")));
		Subtitle->GetTextRender()->SetTextRenderColor(FColor(205, 162, 92));
		Subtitle->GetTextRender()->SetHorizontalAlignment(EHTA_Center);
		Subtitle->GetTextRender()->SetWorldSize(11.0f);
		Subtitle->SetActorLabel(TEXT("Title_Subtitle"));
		// A picture light over the lettering, so the gilt catches.
		B.Light(TEXT("Title_LetteringLight"), FVector(285, 0, 375), 14.0f, Lamp, 260.0f);

		// One warm lamp; the storm outside in cold blue.
		APointLight* DeskLamp = B.Light(TEXT("Title_Lamp"), FVector(150, -140, DeskTop + 45.0f), 26.0f, Lamp, 600.0f);
		DeskLamp->Tags.Add(TEXT("TitleLamp"));
		B.Light(TEXT("Title_StormLight"), FVector(560, 0, 260), 30.0f, Cold, 900.0f);
		AKamraSnowfall* Snow = B.World->SpawnActor<AKamraSnowfall>(FVector(520, 0, 220), FRotator::ZeroRotator);
		Snow->Extent = FVector(160, 520, 230);
		Snow->FlakeCount = 700;
		Snow->Wind = FVector(-40, 220, 0);
		Snow->FlakeMaterial = K.SnowFlake;
		Snow->SetActorLabel(TEXT("Title_Snowfall"));
		Lighting(B, 0.04f, -1.0f);

		ACameraActor* Camera = B.World->SpawnActor<ACameraActor>(FVector(-260, 0, 168), FRotator(-6, 0, 0));
		Camera->Tags.Add(TEXT("TitleCamera"));
		Camera->SetActorLabel(TEXT("TitleCamera"));

		B.Ambient(TEXT("Title_RoomTone"), K.ToneLobby, FVector(0, 0, 200), 900.0f, 300.0f, 0.5f, false);
		B.Ambient(TEXT("Title_Wind"), K.WindInterior, FVector(330, 0, 200), 500.0f, 400.0f, 0.45f, false);
		if (K.ClockTick)
		{
			B.Ambient(TEXT("Title_Clock"), K.ClockTick, FVector(320, 230, 300), 300.0f, 400.0f, 0.5f, true);
		}

		B.World->GetWorldSettings()->DefaultGameMode = AKamraTitleGameMode::StaticClass();
	}

	/** The expedition level is almost empty: the generator builds the rooms at runtime from the run's seed. */
	void BuildExpeditionMap(FBuilder& B)
	{
		APlayerStart* Start = B.World->SpawnActor<APlayerStart>(FVector(0, -200, 100), FRotator(0, 90, 0));
		Start->SetActorLabel(TEXT("PlayerStart"));
		AKamraExpedition* Expedition = B.World->SpawnActor<AKamraExpedition>(FVector::ZeroVector, FRotator::ZeroRotator);
		Expedition->SetActorLabel(TEXT("ExpeditionGenerator"));
		Lighting(B, 0.03f, -1.25f);
		if (UClass* GameMode = LoadClass<AGameModeBase>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonGameMode.BP_FirstPersonGameMode_C")))
		{
			B.World->GetWorldSettings()->DefaultGameMode = GameMode;
		}
	}

	/**
	 * Layout QA: props that block a door, or that are pushed deep into a wall. Logs one warning per problem
	 * ("Layout: ..."); the pipeline prints them. Flat dressing (rugs, papers, trim, frames) is ignored.
	 */
	int32 ValidateLayout(UWorld* World)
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

	bool SaveWorld(FBuilder& Builder, const TCHAR* PackagePath, TFunctionRef<void(FBuilder&)> Build)
	{
		UPackage* MapPackage = CreatePackage(PackagePath);
		// Do not load the previous map from disk: the new world replaces it when saved.
		MapPackage->MarkAsFullyLoaded();
		const FName WorldName(*FPackageName::GetShortName(PackagePath));
		UWorld* World = UWorld::CreateWorld(EWorldType::Inactive, /*bInformEngineOfWorld*/ false, WorldName, MapPackage);
		if (!World)
		{
			UE_LOG(LogKamra, Error, TEXT("Could not create world %s."), PackagePath);
			return false;
		}
		World->SetFlags(RF_Public | RF_Standalone);
		Builder.World = World;
		Builder.Counter = 0;
		Builder.PropCounter = 0;

		Build(Builder);
		ValidateLayout(World);

		MapPackage->MarkPackageDirty();
		const bool bSaved = SaveAssetPackage(MapPackage, World, FPackageName::GetMapPackageExtension());
		World->DestroyWorld(/*bInformEngineOfWorld*/ false);
		World->RemoveFromRoot();
		UE_LOG(LogKamra, Display, TEXT("%s: %s (%d geometry actors, %d props)."), PackagePath, bSaved ? TEXT("saved") : TEXT("FAILED"), Builder.Counter, Builder.PropCounter);
		return bSaved;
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
	if (!Builder.Kit.LoadAll())
	{
		UE_LOG(LogKamra, Error, TEXT("%d imported assets are missing. Run -run=KamraImportAssets first."), Builder.Kit.Missing);
		return 1;
	}
	UE_LOG(LogKamra, Display, TEXT("Kit front faces %sY."), Builder.Kit.bFrontPlusY ? TEXT("+") : TEXT("-"));

	const bool bHotel = SaveWorld(Builder, MapPackagePath, BuildLayout);
	const bool bTitle = SaveWorld(Builder, TitlePackagePath, BuildTitle);
	const bool bExpedition = SaveWorld(Builder, ExpeditionPackagePath, BuildExpeditionMap);
	const bool bAll = bHotel && bTitle && bExpedition;
	UE_LOG(LogKamra, Display, TEXT("KamraBuildDevMap: %s"), bAll ? TEXT("done") : TEXT("FAILED"));
	return bAll ? 0 : 1;
#else
	return 1;
#endif
}
