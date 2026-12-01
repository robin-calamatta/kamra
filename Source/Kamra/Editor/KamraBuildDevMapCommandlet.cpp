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
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace KamraDevMap
{
	const TCHAR* MapPackagePath = TEXT("/Game/Kamra/Maps/L_Dev_Interaction");
	const TCHAR* MaterialFolder = TEXT("/Game/Kamra/Materials/Greybox");

	constexpr float WallThickness = 20.0f;
	constexpr float DoorGapWidth = 110.0f;
	constexpr float DoorGapHeight = 226.0f; // the kit door frame (2.28 m) covers the lintel edge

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

		USoundBase* DoorOpen = nullptr;
		USoundBase* DoorClose = nullptr;
		USoundBase* DoorLocked = nullptr;
		USoundBase* PickupSound = nullptr;
		USoundBase* ToneLobby = nullptr;
		USoundBase* ToneCorridor = nullptr;
		USoundBase* WindInterior = nullptr;
		USoundBase* WallScratch = nullptr;

		UMaterialInterface* Wallpaper = nullptr;
		UMaterialInterface* Carpet = nullptr;
		UMaterialInterface* CarpetPlain = nullptr;
		UMaterialInterface* Brass = nullptr;
		UMaterialInterface* Marble = nullptr;
		UMaterialInterface* Plaster = nullptr;
		UMaterialInterface* WoodDark = nullptr;
		UMaterialInterface* PaintTeal = nullptr;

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
		AKamraDoor* Door(const FString& Label, float WallX, float GapCenterY)
		{
			const FRotator Rotation = Facing(180.0f); // asset front faces -X, local X runs along +Y
			const float Side = Kit.bFrontPlusY ? 1.0f : -1.0f;
			const FVector FrameOrigin(WallX + WallThickness * 0.5f + 2.0f, GapCenterY - 48.0f, 0.0f);

			AStaticMeshActor* Frame = World->SpawnActor<AStaticMeshActor>(FrameOrigin, Rotation);
			Frame->GetStaticMeshComponent()->SetStaticMesh(Kit.DoorFrame);
			Frame->SetActorLabel(Label + TEXT("_Frame"));
			Frame->SetFolderPath(TEXT("Gameplay"));

			const FVector Hinge = FrameOrigin + Rotation.RotateVector(FVector(2.25f, 7.0f * Side, 0.0f));
			AKamraDoor* Door = World->SpawnActor<AKamraDoor>(Hinge, Rotation);
			Door->LeafMesh->SetStaticMesh(Kit.DoorLeaf);
			Door->LeafMesh->SetRelativeLocation(FVector::ZeroVector);
			Door->LeafMesh->SetRelativeScale3D(FVector::OneVector);
			Door->OpenSound = Kit.DoorOpen;
			Door->CloseSound = Kit.DoorClose;
			Door->LockedSound = Kit.DoorLocked;
			Door->SetActorLabel(Label);
			Door->SetFolderPath(TEXT("Gameplay"));
			return Door;
		}

		/** A pickup using a kit mesh, its bottom resting at BottomCentre after Rotation is applied. */
		AKamraPickup* Pickup(const FString& Label, UStaticMesh* Mesh, const FVector& BottomCentre, const FRotator& Rotation, const FGameplayTag& Tag, const TCHAR* Name, const TCHAR* Description, bool bEvidence)
		{
			const FBox Rotated = Mesh->GetBoundingBox().TransformBy(FTransform(Rotation));
			const FVector Location = BottomCentre - FVector(Rotated.GetCenter().X, Rotated.GetCenter().Y, Rotated.Min.Z);

			AKamraPickup* Pickup = World->SpawnActor<AKamraPickup>(Location, Rotation);
			Pickup->Mesh->SetStaticMesh(Mesh);
			Pickup->Mesh->SetRelativeScale3D(FVector::OneVector);
			Pickup->Item.ItemTag = Tag;
			Pickup->Item.DisplayName = FText::FromString(Name);
			Pickup->Item.Description = FText::FromString(Description);
			Pickup->Item.bIsEvidence = bEvidence;
			Pickup->Item.bStackable = false;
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

	void BuildLayout(FBuilder& B)
	{
		const FPalette& P = B.Palette;
		const FKit& K = B.Kit;
		const FLinearColor Tungsten(1.0f, 0.70f, 0.42f);

		// ---- Lobby: X -600..600, Y -500..500, 4 m high ----
		const float LobbyH = 400.0f;
		B.Room(TEXT("Lobby"), FVector2D(-600, -500), FVector2D(600, 500), LobbyH, K.Marble, K.Plaster);
		B.Wall(false, -500, -600, 600, LobbyH, {}, K.Wallpaper, TEXT("Lobby_WallS"));
		B.Wall(false, 500, -600, 600, LobbyH, { { 0.0f, 300.0f, 300.0f } }, K.Wallpaper, TEXT("Lobby_WallN"));
		B.Wall(true, -600, -500, 500, LobbyH, {}, K.Wallpaper, TEXT("Lobby_WallW"));
		B.Wall(true, 600, -500, 500, LobbyH, {}, K.Wallpaper, TEXT("Lobby_WallE"));

		// Patterned rug in the middle of the lobby (the only place the geometric carpet is used)
		B.Box(TEXT("Lobby_Rug"), FVector(0, -60, 0.5f), FVector(300, 420, 1), K.Carpet);

		// Reception: counter facing the guests, the key rack behind it (one hook empty)
		B.Prop(TEXT("Reception_Desk"), K.ReceptionDesk, FVector(-376, 0, 0), 0.0f);
		B.Prop(TEXT("Reception_KeyRack"), K.KeyCubbyWall, FVector(-590, 0, 100), 0.0f);
		B.Prop(TEXT("Reception_Bell"), K.DeskBell, FVector(-305, -55, B.SurfaceZ(-305, -55, 200, 110)), 0.0f, true);
		B.Prop(TEXT("Reception_Phone"), K.RotaryPhone, FVector(-312, -115, B.SurfaceZ(-312, -115, 200, 110)), 0.0f, true);

		// Marble columns (the kit column is 3 m; stretch to the 4 m lobby)
		for (const FVector2D& C : { FVector2D(-250, -300), FVector2D(250, -300), FVector2D(-250, 300), FVector2D(250, 300) })
		{
			B.Prop(TEXT("Lobby_Column"), K.Column, FVector(C.X, C.Y, 0), 90.0f, true, FVector(1.0f, 1.0f, LobbyH / 300.0f));
		}

		// Chandelier hanging from the ceiling centre
		const float ChandelierDrop = K.Chandelier ? K.Chandelier->GetBoundingBox().GetSize().Z : 100.0f;
		B.Prop(TEXT("Lobby_Chandelier"), K.Chandelier, FVector(0, 0, LobbyH - ChandelierDrop), 90.0f, true);

		// Lounge: two armchairs facing each other across the side table with the photograph
		B.Box(TEXT("Lounge_SideTable"), FVector(450, 260, 35), FVector(70, 70, 70), P.Walnut);
		B.Prop(TEXT("Lounge_Armchair"), K.Armchair, FVector(450, 118, 0), 90.0f);
		B.Prop(TEXT("Lounge_Armchair"), K.Armchair, FVector(450, 402, 0), -90.0f);

		// Bell-desk luggage cart by the entrance
		B.Prop(TEXT("Lobby_LuggageCart"), K.LuggageCart, FVector(-450, -490, 0), 90.0f);

		// Sconces either side of the (future) entrance doors
		B.Sconce(TEXT("Lobby_Sconce_W"), FVector(-300, -490, 190), 90.0f, 16.0f, Tungsten);
		B.Sconce(TEXT("Lobby_Sconce_E"), FVector(300, -490, 190), 90.0f, 16.0f, Tungsten);

		// ---- Corridor: X -150..150, Y 500..2500, 3 m high ----
		const float CorrH = 300.0f;
		B.Room(TEXT("Corridor"), FVector2D(-150, 500), FVector2D(150, 2500), CorrH, K.WoodDark, K.Plaster);
		B.Box(TEXT("Corridor_Runner"), FVector(0, 1500, 0.5f), FVector(200, 2000, 1), K.CarpetPlain);
		B.Box(TEXT("Corridor_RunnerBorder"), FVector(-103, 1500, 0.6f), FVector(6, 2000, 1.2f), K.Brass);
		B.Box(TEXT("Corridor_RunnerBorder"), FVector(103, 1500, 0.6f), FVector(6, 2000, 1.2f), K.Brass);
		B.Wall(true, -150, 500, 2500, CorrH, { { 1000.0f, DoorGapWidth, DoorGapHeight }, { 2200.0f, DoorGapWidth, DoorGapHeight } }, K.Wallpaper, TEXT("Corridor_WallW"));
		B.Wall(true, 150, 500, 2500, CorrH, { { 1600.0f, DoorGapWidth, DoorGapHeight } }, K.Wallpaper, TEXT("Corridor_WallE"));
		B.Wall(false, 2500, -150, 150, CorrH, {}, K.Wallpaper, TEXT("Corridor_WallEnd"));

		// Sconces alternate sides; the fourth is nearly dead and the last one, by Room 312, is out.
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const float Y = 700.0f + Index * 420.0f;
			const bool bWest = Index % 2 == 0;
			B.Sconce(FString::Printf(TEXT("Corridor_Sconce%d"), Index + 1), FVector(bWest ? -140.0f : 140.0f, Y, 175.0f), bWest ? 0.0f : 180.0f, Index == 4 ? 0.0f : (Index == 3 ? 2.5f : 16.0f), Tungsten);
		}

		// Empty frames along the corridor
		B.Prop(TEXT("Corridor_Frame"), K.PictureFrame, FVector(140, 880, 140), 180.0f);
		B.Prop(TEXT("Corridor_Frame"), K.PictureFrame, FVector(-140, 1400, 140), 0.0f);
		B.Prop(TEXT("Corridor_Frame"), K.PictureFrame, FVector(140, 2050, 140), 180.0f);

		// ---- Rooms (4 x 4 m) ----
		const float RoomH = 280.0f;
		auto GuestRoom = [&](const FString& Name, float XMin, float XMax, float YCenter, UMaterialInterface* Floor, UMaterialInterface* Walls, bool bDoorOnEast)
		{
			B.Room(Name, FVector2D(XMin, YCenter - 200), FVector2D(XMax, YCenter + 200), RoomH, Floor, K.Plaster);
			B.Wall(false, YCenter - 200, XMin, XMax, RoomH, {}, Walls, Name + TEXT("_WallS"));
			B.Wall(false, YCenter + 200, XMin, XMax, RoomH, {}, Walls, Name + TEXT("_WallN"));
			B.Wall(true, bDoorOnEast ? XMin : XMax, YCenter - 200, YCenter + 200, RoomH, {}, Walls, Name + TEXT("_WallBack"));
		};

		GuestRoom(TEXT("Room310"), -550, -150, 1000, K.CarpetPlain, K.Wallpaper, true);
		GuestRoom(TEXT("Room311"), 150, 550, 1600, K.CarpetPlain, K.Wallpaper, false);
		GuestRoom(TEXT("Room312"), -550, -150, 2200, K.WoodDark, K.PaintTeal, true);

		// Room 310: bed and nightstand against the back wall
		B.Prop(TEXT("Room310_Bed"), K.GuestBed, FVector(-540, 1015, 0), 0.0f);
		B.Prop(TEXT("Room310_Nightstand"), K.Nightstand, FVector(-540, 1140, 0), 0.0f);

		// Room 311: the wardrobe (future hiding spot) and a bed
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

		// Room 312, the Nursery: a cot, the toy shelf and toys left on the floor
		B.Prop(TEXT("Room312_Crib"), K.Crib, FVector(-400, 2390, 0), -90.0f);
		B.Prop(TEXT("Room312_ToyShelf"), K.ToyShelf, FVector(-540, 2120, 0), 0.0f);
		B.Prop(TEXT("Room312_Block"), K.ToyBlock, FVector(-330, 2150, 0), 20.0f, true);
		B.Prop(TEXT("Room312_Block"), K.ToyBlock, FVector(-312, 2172, 0), -15.0f, true);
		B.Prop(TEXT("Room312_Block"), K.ToyBlock, FVector(-321, 2160, 6), 40.0f, true);
		B.Prop(TEXT("Room312_SpinningTop"), K.SpinningTop, FVector(-365, 2240, 0), 0.0f, true);

		// ---- Doors ----
		B.Door(TEXT("Door_Room310"), -150.0f, 1000.0f);
		B.Door(TEXT("Door_Room311"), 150.0f, 1600.0f);
		AKamraDoor* Door312 = B.Door(TEXT("Door_Room312"), -150.0f, 2200.0f);
		Door312->bLocked = true;
		Door312->RequiredKeyTag = KamraTags::Item_Key_Room312;
		Door312->LockedMessage = FText::FromString(TEXT("Locked. Something scratches on the other side."));

		// Brass number plaques beside each door, on the corridor face
		B.Prop(TEXT("Plaque_310"), K.Plaque310, FVector(-140, 1085, 150), 0.0f);
		B.Prop(TEXT("Plaque_311"), K.Plaque311, FVector(140, 1685, 150), 180.0f);
		B.Prop(TEXT("Plaque_312"), K.Plaque312, FVector(-140, 2285, 150), 0.0f);

		// ---- Pickups ----
		B.Pickup(TEXT("Pickup_Key312"), K.RoomKey, FVector(-305, 45, B.SurfaceZ(-305, 45, 200, 110)), FRotator(0, 35, 0), KamraTags::Item_Key_Room312,
			TEXT("Room 312 key"), TEXT("Brass, on a burgundy fob. The number is worn almost smooth."), false);
		B.Pickup(TEXT("Pickup_Photograph1974"), K.PictureFrame, FVector(450, 260, B.SurfaceZ(450, 260, 200, 70)), B.FaceUp(), KamraTags::Item_Evidence_Photograph1974,
			TEXT("Photograph, 1974"), TEXT("Guests in the lobby. One of them is you. Dated on the back: 1974."), true);
		B.Pickup(TEXT("Pickup_Noisemaker"), K.MusicBox, FVector(-514, 1140, B.SurfaceZ(-514, 1140, 200, 56)), FRotator(0, 70, 0), KamraTags::Item_Tool_Noisemaker,
			TEXT("Music box"), TEXT("Wind it and set it down. Its tune carries further than it should."), false);

		// ---- Checkpoint at the corridor mouth ----
		AKamraCheckpointTrigger* Checkpoint = B.World->SpawnActor<AKamraCheckpointTrigger>(FVector(0, 600, 100), FRotator::ZeroRotator);
		Checkpoint->Box->SetBoxExtent(FVector(140, 60, 100));
		Checkpoint->SetActorLabel(TEXT("Checkpoint_Corridor"));
		Checkpoint->SetFolderPath(TEXT("Gameplay"));

		// ---- Player start: just inside the entrance, facing the desk and corridor ----
		APlayerStart* Start = B.World->SpawnActor<APlayerStart>(FVector(0, -380, 100), FRotator(0, 90, 0));
		Start->SetActorLabel(TEXT("PlayerStart"));

		// ---- Lighting: warm interiors, a cold room 312 ----
		B.Light(TEXT("Light_Lobby_Chandelier"), FVector(0, 0, LobbyH - ChandelierDrop * 0.6f), 140.0f, Tungsten, 1300.0f);
		B.Light(TEXT("Light_Lobby_Desk"), FVector(-300, 0, 260), 50.0f, Tungsten, 500.0f);
		B.Light(TEXT("Light_Lobby_Lounge"), FVector(450, 260, 220), 40.0f, Tungsten, 550.0f);
		B.Light(TEXT("Light_Room310"), FVector(-350, 1000, 240), 35.0f, Tungsten, 450.0f);
		B.Light(TEXT("Light_Room311"), FVector(350, 1600, 240), 25.0f, Tungsten, 450.0f);
		B.Light(TEXT("Light_Room312_Cold"), FVector(-350, 2200, 240), 20.0f, FLinearColor(0.55f, 0.68f, 1.0f), 450.0f);

		ASkyLight* Sky = B.World->SpawnActor<ASkyLight>(FVector(0, 0, 600), FRotator::ZeroRotator);
		Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Sky->GetLightComponent()->SetIntensity(0.06f);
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
		S.AutoExposureBias = -1.25f; // darker, horror-leaning exposure
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(0.9f, 0.9f, 0.9f, 1.0f);
		PostProcess->SetActorLabel(TEXT("PostProcess"));
		PostProcess->SetFolderPath(TEXT("Lighting"));

		// ---- Ambience ----
		B.Ambient(TEXT("Amb_Lobby_RoomTone"), K.ToneLobby, FVector(0, 0, 200), 650.0f, 500.0f, 0.8f, false);
		B.Ambient(TEXT("Amb_Lobby_WindGusts"), K.WindInterior, FVector(0, -480, 200), 250.0f, 700.0f, 0.7f, false);
		B.Ambient(TEXT("Amb_Corridor_RoomTone"), K.ToneCorridor, FVector(0, 1500, 150), 950.0f, 350.0f, 0.8f, false);
		B.Ambient(TEXT("Amb_Room312_WallScratch"), K.WallScratch, FVector(-545, 2250, 100), 80.0f, 700.0f, 0.9f, true);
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

	UPackage* MapPackage = CreatePackage(KamraDevMap::MapPackagePath);
	// Do not load the previous map from disk: the new world replaces it when saved.
	MapPackage->MarkAsFullyLoaded();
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

	UE_LOG(LogKamra, Display, TEXT("KamraBuildDevMap: %s (%d geometry actors, %d props)."), bSaved ? TEXT("done") : TEXT("FAILED"), Builder.Counter, Builder.PropCounter);
	return bSaved ? 0 : 1;
#else
	return 1;
#endif
}
