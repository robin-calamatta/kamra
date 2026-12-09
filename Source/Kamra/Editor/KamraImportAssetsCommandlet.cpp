// KAMRA — imports the generated SFX, textures and meshes and builds their materials.

#include "Editor/KamraImportAssetsCommandlet.h"

#include "Kamra.h"

#if WITH_EDITOR

#include "AssetImportTask.h"
#include "AssetToolsModule.h"
#include "EditorFramework/AssetImportData.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Factories/FbxFactory.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionFloor.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionPanner.h"
#include "Materials/MaterialExpressionFmod.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionAppendVector.h"
#include "Materials/MaterialExpressionOneMinus.h"
#include "Materials/MaterialExpressionScreenPosition.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDivide.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionRound.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Sound/SoundWave.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace KamraImport
{
	const TCHAR* AudioPath = TEXT("/Game/Kamra/Audio/SFX");
	const TCHAR* TexturePath = TEXT("/Game/Kamra/Textures");
	const TCHAR* MeshRoot = TEXT("/Game/Kamra/Meshes");
	const TCHAR* MaterialPath = TEXT("/Game/Kamra/Materials/Surfaces");
	const TCHAR* MasterName = TEXT("M_Kamra_Surface");

	/** Placeholder material slots from Docs/assets/MODELS_MANIFEST.md (sRGB hex). */
	struct FSurfaceDef
	{
		const TCHAR* Slot;
		const TCHAR* Hex;
		float Roughness;
		float Metallic;
		float Emissive;
		const TCHAR* Texture; // optional, under TexturePath
	};

	const FSurfaceDef Surfaces[] = {
		{ TEXT("M_Bakelite_Oxblood"),   TEXT("4A1218"), 0.25f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Brass"),              TEXT("B08D45"), 0.35f, 1.0f, 0.0f,  nullptr },
		{ TEXT("M_Carpet_Burgundy"),    TEXT("6E1F2A"), 0.95f, 0.0f, 0.0f,  nullptr }, // plain: no patterned carpets (see DECISIONS)
		{ TEXT("M_Carpet_Plain"),       TEXT("5A1620"), 0.95f, 0.0f, 0.0f,  nullptr }, // corridor/room carpet (KAMRA-only slot)
		{ TEXT("M_Emissive_Bulb"),      TEXT("FFD9A0"), 0.40f, 0.0f, 6.0f,  nullptr },
		{ TEXT("M_Enamel_Burgundy"),    TEXT("6E1F2A"), 0.30f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Fabric_ForestGreen"), TEXT("2F4A35"), 0.90f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Fabric_Mustard"),     TEXT("C9962B"), 0.90f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Fabric_Sage"),        TEXT("8E9C7E"), 0.90f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Glass_Frosted"),      TEXT("DDE6E8"), 0.15f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Lampshade_Ivory"),    TEXT("E9DCC0"), 0.80f, 0.0f, 0.15f, nullptr },
		{ TEXT("M_Linen_Ivory"),        TEXT("EFE6D0"), 0.90f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Marble_Cream"),       TEXT("DDD3C0"), 0.20f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Paint_Cream"),        TEXT("D9CDB0"), 0.60f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Paint_Ochre"),        TEXT("B5762A"), 0.60f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Paint_Teal"),         TEXT("3E6B68"), 0.60f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Photo_Placeholder"),  TEXT("8C7A62"), 0.40f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Plaster_Cream"),      TEXT("E6DABE"), 0.90f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Plastic_Black"),      TEXT("151313"), 0.30f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Plastic_Ivory"),      TEXT("EFE6D0"), 0.30f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Rubber_Black"),       TEXT("1A1A1A"), 0.80f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Velvet_Burgundy"),    TEXT("5E1A24"), 0.80f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Wallpaper_Cream"),    TEXT("FFFFFF"), 0.85f, 0.0f, 0.0f,  TEXT("T_Wallpaper_Pattern_1K") },
		{ TEXT("M_Wood_Walnut"),        TEXT("4A2E1F"), 0.55f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Wood_WalnutDark"),    TEXT("2E1B12"), 0.50f, 0.0f, 0.0f,  nullptr },
		// Slots added for the vertical slice (art follow-up) and level dressing
		{ TEXT("M_Snow"),               TEXT("E9EEF2"), 0.70f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Water_Dark"),         TEXT("0E1A1C"), 0.02f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Water_Black"),        TEXT("05090A"), 0.02f, 0.0f, 0.0f,  nullptr }, // ponds and deep pools: nearly opaque
		{ TEXT("M_Wet_Dark"),           TEXT("0E1A1C"), 0.02f, 0.0f, 0.0f,  nullptr }, // wet footprints and soaked floors (opaque)
		{ TEXT("M_Choir_Skin"),         TEXT("B9AFA2"), 0.70f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Drowned_Skin"),       TEXT("8E9A94"), 0.40f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Glass_Night"),        TEXT("1E2A36"), 0.05f, 0.0f, 0.9f,  nullptr }, // conservatory panes: moonlit sky through glass
		{ TEXT("M_Iron"),               TEXT("2A2A2C"), 0.45f, 0.8f, 0.0f,  nullptr },
		{ TEXT("M_Ice"),                TEXT("CFE3EA"), 0.05f, 0.0f, 0.15f, nullptr },
		{ TEXT("M_PalmTrunk_Dead"),     TEXT("5A5048"), 0.85f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Frond_Dead"),         TEXT("6B5A3A"), 0.80f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_SnowFlake"),          TEXT("DDE6F0"), 0.80f, 0.0f, 18.0f, nullptr }, // faintly self-lit so flakes read in the dark
		{ TEXT("M_Glass_Green"),        TEXT("2F5A3A"), 0.10f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Leather_Oxblood"),    TEXT("4A1218"), 0.55f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Paper_Cream"),        TEXT("E8DFC8"), 0.90f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Creature_Skin"),      TEXT("3A3430"), 0.60f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Creature_Bone"),      TEXT("CFC4B0"), 0.50f, 0.0f, 0.0f,  nullptr },
		// Slots the art kit uses that were missing here (meshes showed the default checker). Values from the manifest.
		{ TEXT("M_Cork"),               TEXT("A07C52"), 0.95f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Enamel_White"),       TEXT("E6E2D8"), 0.20f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Fabric_Black"),       TEXT("1C1A1A"), 0.85f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Fabric_Burgundy"),    TEXT("5A1A22"), 0.85f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Iron_Cast"),          TEXT("2E2C2A"), 0.60f, 0.6f, 0.0f,  nullptr },
		{ TEXT("M_Mirror_Glass"),       TEXT("C8CCCC"), 0.05f, 1.0f, 0.0f,  nullptr },
		{ TEXT("M_Paint_Olive"),        TEXT("5E604A"), 0.55f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Porcelain"),          TEXT("E4DED4"), 0.30f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Skin_Shadow"),        TEXT("2A231F"), 0.70f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Steel_Brushed"),      TEXT("8C8E90"), 0.40f, 0.5f, 0.0f,  nullptr },
		{ TEXT("M_Stone_Grey"),         TEXT("6E6A64"), 0.85f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Tile_Ceramic"),       TEXT("C9CFC6"), 0.15f, 0.0f, 0.0f,  nullptr },
		// Faces (the characters' human features)
		{ TEXT("M_Skin_Human"),         TEXT("C9A08A"), 0.55f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Eye_White"),          TEXT("E6E0D4"), 0.25f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Lips"),               TEXT("7A3B3A"), 0.45f, 0.0f, 0.0f,  nullptr },
		// The guest-room nightmares
		{ TEXT("M_Blood"),              TEXT("4A0508"), 0.12f, 0.0f, 0.0f,  nullptr }, // wet, almost black until the torch finds it
		{ TEXT("M_Blood_Dried"),        TEXT("2E0A0A"), 0.70f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Flesh"),              TEXT("7A3E3A"), 0.30f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Emissive_Red"),       TEXT("FF2A14"), 0.50f, 0.0f, 3.0f,  nullptr }, // darkroom safelight
		{ TEXT("M_Candle_Flame"),       TEXT("FFB860"), 0.50f, 0.0f, 25.0f, nullptr },
		{ TEXT("M_Wax"),                TEXT("E8DCC0"), 0.45f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Canvas_Dark"),        TEXT("1E1813"), 0.90f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Gilt"),               TEXT("8E6A2E"), 0.40f, 0.9f, 0.0f,  nullptr },
		{ TEXT("M_Pupil"),              TEXT("060505"), 0.05f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Hedge"),              TEXT("8C968C"), 0.95f, 0.0f, 0.0f,  TEXT("T_Hedge_Leaves_1K") },
		{ TEXT("M_Hair_Dark"),          TEXT("1A1210"), 0.60f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Gown_White"),         TEXT("D8D2C4"), 0.85f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Skin_Dead"),          TEXT("9FA39A"), 0.40f, 0.0f, 0.0f,  nullptr },
		{ TEXT("M_Gravel"),             TEXT("C8C4C0"), 0.95f, 0.0f, 0.0f,  TEXT("T_Gravel_1K") },
	};

	bool SaveAsset(UObject* Asset)
	{
		UPackage* Package = Asset->GetOutermost();
		Package->MarkPackageDirty();
		const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.Error = GError;
		const bool bSaved = UPackage::SavePackage(Package, Asset, *Filename, Args);
		if (!bSaved)
		{
			UE_LOG(LogKamra, Error, TEXT("FAILED to save %s"), *Filename);
		}
		return bSaved;
	}

	/** Point the asset's import data at the canonical source path inside this project. */
	void SetCanonicalSource(UObject* Asset, const FString& CanonicalFile)
	{
		if (!Asset)
		{
			return;
		}
		if (const FObjectProperty* Prop = FindFProperty<FObjectProperty>(Asset->GetClass(), TEXT("AssetImportData")))
		{
			if (UAssetImportData* Data = Cast<UAssetImportData>(Prop->GetObjectPropertyValue_InContainer(Asset)))
			{
				Data->UpdateFilenameOnly(CanonicalFile);
			}
		}
	}

	TArray<FString> FindFiles(const FString& Dir, const TCHAR* Pattern)
	{
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(Dir / Pattern), /*Files*/ true, /*Dirs*/ false);
		Files.Sort();
		return Files;
	}

	UObject* RunImport(UAssetImportTask* Task)
	{
		IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
		AssetTools.ImportAssetTasks({ Task });
		const TArray<UObject*> Objects = Task->GetObjects();
		UObject* Result = Objects.Num() > 0 ? Objects[0] : nullptr;
		if (!Result && Task->ImportedObjectPaths.Num() > 0)
		{
			Result = LoadObject<UObject>(nullptr, *Task->ImportedObjectPaths[0]);
		}
		if (!Result)
		{
			UE_LOG(LogKamra, Error, TEXT("Import failed: %s"), *Task->Filename);
		}
		return Result;
	}

	UAssetImportTask* MakeTask(const FString& File, const FString& Destination)
	{
		UAssetImportTask* Task = NewObject<UAssetImportTask>();
		Task->Filename = File;
		Task->DestinationPath = Destination;
		Task->bAutomated = true;
		Task->bReplaceExisting = true;
		Task->bReplaceExistingSettings = true;
		Task->bSave = true;
		return Task;
	}

	int32 ImportAudio(const FString& Dir, const FString& CanonicalDir)
	{
		int32 Count = 0;
		for (const FString& Name : FindFiles(Dir, TEXT("*.wav")))
		{
			UObject* Result = RunImport(MakeTask(Dir / Name, AudioPath));
			USoundWave* Wave = Cast<USoundWave>(Result);
			if (!Wave)
			{
				continue;
			}
			Wave->bLooping = FPaths::GetBaseFilename(Name).EndsWith(TEXT("_Loop"));
			SetCanonicalSource(Wave, CanonicalDir / Name);
			SaveAsset(Wave);
			++Count;
			UE_LOG(LogKamra, Display, TEXT("Sound %s (%.2fs%s)"), *Wave->GetName(), Wave->Duration, Wave->bLooping ? TEXT(", looping") : TEXT(""));
		}
		return Count;
	}

	int32 ImportTextures(const FString& Dir, const FString& CanonicalDir)
	{
		int32 Count = 0;
		for (const FString& Name : FindFiles(Dir, TEXT("*.png")))
		{
			UTexture2D* Texture = Cast<UTexture2D>(RunImport(MakeTask(Dir / Name, TexturePath)));
			if (!Texture)
			{
				continue;
			}
			const bool bNormal = Name.StartsWith(TEXT("T_N_"));
			Texture->SRGB = !bNormal;
			Texture->CompressionSettings = bNormal ? TC_Normalmap : TC_Default;
			Texture->MaxTextureSize = 1024;
			if (Name.StartsWith(TEXT("T_Loading_")))
			{
				// Loading screens: full-screen photographs, never streamed, no mips.
				Texture->LODGroup = TEXTUREGROUP_UI;
				Texture->MipGenSettings = TMGS_NoMipmaps;
				Texture->NeverStream = true;
				Texture->MaxTextureSize = 2048;
			}
			if (Name.StartsWith(TEXT("T_BloodFont")))
			{
				Texture->MaxTextureSize = 2048;
				Texture->LODGroup = TEXTUREGROUP_UI;
			}
			SetCanonicalSource(Texture, CanonicalDir / Name);
			Texture->PostEditChange();
			SaveAsset(Texture);
			++Count;
		}
		return Count;
	}

	UMaterial* BuildMasterMaterial()
	{
		const FString PackageName = FString::Printf(TEXT("%s/%s"), MaterialPath, MasterName);
		UPackage* Package = CreatePackage(*PackageName);
		Package->FullyLoad();
		UMaterial* Material = FindObject<UMaterial>(Package, MasterName);
		if (Material)
		{
			UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material);
		}
		else
		{
			Material = NewObject<UMaterial>(Package, MasterName, RF_Public | RF_Standalone | RF_Transactional);
		}
		// Its instances also dress skinned meshes (the player's body in the mirror): compile that permutation up front,
		// or the game falls back to the default material and recompiles shaders at run time.
		Material->bUsedWithSkeletalMesh = true;

		auto Create = [Material](TSubclassOf<UMaterialExpression> Class, int32 X, int32 Y)
		{
			return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y);
		};
		auto Connect = [](UMaterialExpression* From, const TCHAR* Output, UMaterialExpression* To, const TCHAR* Input)
		{
			if (!UMaterialEditingLibrary::ConnectMaterialExpressions(From, Output, To, Input))
			{
				UE_LOG(LogKamra, Warning, TEXT("Could not connect %s.%s -> %s.%s"), *From->GetName(), Output, *To->GetName(), Input);
			}
		};
		auto Mask = [&](UMaterialExpression* Source, bool R, bool G, bool B, int32 X, int32 Y)
		{
			UMaterialExpressionComponentMask* M = Cast<UMaterialExpressionComponentMask>(Create(UMaterialExpressionComponentMask::StaticClass(), X, Y));
			M->R = R; M->G = G; M->B = B; M->A = false;
			Connect(Source, TEXT(""), M, TEXT(""));
			return M;
		};

		// World-space box projection: UV = world position / tile size, picked per face from the vertex normal.
		UMaterialExpressionScalarParameter* Tile = Cast<UMaterialExpressionScalarParameter>(Create(UMaterialExpressionScalarParameter::StaticClass(), -1400, 300));
		Tile->ParameterName = TEXT("TileSize");
		Tile->DefaultValue = 100.0f;
		UMaterialExpression* WorldPos = Create(UMaterialExpressionWorldPosition::StaticClass(), -1400, 150);
		UMaterialExpression* Scaled = Create(UMaterialExpressionDivide::StaticClass(), -1200, 200);
		Connect(WorldPos, TEXT(""), Scaled, TEXT("A"));
		Connect(Tile, TEXT(""), Scaled, TEXT("B"));
		UMaterialExpression* UvXY = Mask(Scaled, true, true, false, -1000, 100);
		UMaterialExpression* UvXZ = Mask(Scaled, true, false, true, -1000, 200);
		UMaterialExpression* UvYZ = Mask(Scaled, false, true, true, -1000, 300);

		UMaterialExpression* Normal = Create(UMaterialExpressionVertexNormalWS::StaticClass(), -1400, 450);
		UMaterialExpression* AbsNormal = Create(UMaterialExpressionAbs::StaticClass(), -1200, 450);
		Connect(Normal, TEXT(""), AbsNormal, TEXT(""));
		UMaterialExpression* NX = Mask(AbsNormal, true, false, false, -1000, 420);
		UMaterialExpression* NY = Mask(AbsNormal, false, true, false, -1000, 500);
		UMaterialExpression* RoundX = Create(UMaterialExpressionRound::StaticClass(), -850, 420);
		UMaterialExpression* RoundY = Create(UMaterialExpressionRound::StaticClass(), -850, 500);
		Connect(NX, TEXT(""), RoundX, TEXT(""));
		Connect(NY, TEXT(""), RoundY, TEXT(""));

		UMaterialExpression* LerpY = Create(UMaterialExpressionLinearInterpolate::StaticClass(), -700, 150);
		Connect(UvXY, TEXT(""), LerpY, TEXT("A"));
		Connect(UvXZ, TEXT(""), LerpY, TEXT("B"));
		Connect(RoundY, TEXT(""), LerpY, TEXT("Alpha"));
		UMaterialExpression* LerpX = Create(UMaterialExpressionLinearInterpolate::StaticClass(), -550, 200);
		Connect(LerpY, TEXT(""), LerpX, TEXT("A"));
		Connect(UvYZ, TEXT(""), LerpX, TEXT("B"));
		Connect(RoundX, TEXT(""), LerpX, TEXT("Alpha"));

		UMaterialExpressionTextureSampleParameter2D* Texture = Cast<UMaterialExpressionTextureSampleParameter2D>(Create(UMaterialExpressionTextureSampleParameter2D::StaticClass(), -400, 0));
		Texture->ParameterName = TEXT("BaseTexture");
		Texture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
		Connect(LerpX, TEXT(""), Texture, TEXT("UVs"));

		UMaterialExpressionVectorParameter* Color = Cast<UMaterialExpressionVectorParameter>(Create(UMaterialExpressionVectorParameter::StaticClass(), -400, -200));
		Color->ParameterName = TEXT("BaseColor");
		Color->DefaultValue = FLinearColor(0.5f, 0.5f, 0.5f);
		UMaterialExpression* Albedo = Create(UMaterialExpressionMultiply::StaticClass(), -150, -100);
		Connect(Color, TEXT(""), Albedo, TEXT("A"));
		Connect(Texture, TEXT("RGB"), Albedo, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Albedo, TEXT(""), MP_BaseColor);

		UMaterialExpressionScalarParameter* Roughness = Cast<UMaterialExpressionScalarParameter>(Create(UMaterialExpressionScalarParameter::StaticClass(), -400, 250));
		Roughness->ParameterName = TEXT("Roughness");
		Roughness->DefaultValue = 0.6f;
		// Surface detail: darker parts of the detail (stains, grout, wear, grain) are rougher.
		UMaterialExpression* RoughVar = Create(UMaterialExpressionLinearInterpolate::StaticClass(), -250, 300);
		Cast<UMaterialExpressionLinearInterpolate>(RoughVar)->ConstA = 1.3f;
		Cast<UMaterialExpressionLinearInterpolate>(RoughVar)->ConstB = 0.9f;
		Connect(Texture, TEXT("G"), RoughVar, TEXT("Alpha"));
		UMaterialExpression* RoughOut = Create(UMaterialExpressionMultiply::StaticClass(), -100, 260);
		Connect(Roughness, TEXT(""), RoughOut, TEXT("A"));
		Connect(RoughVar, TEXT(""), RoughOut, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(RoughOut, TEXT(""), MP_Roughness);

		UMaterialExpressionTextureSampleParameter2D* NormalTex = Cast<UMaterialExpressionTextureSampleParameter2D>(Create(UMaterialExpressionTextureSampleParameter2D::StaticClass(), -400, 600));
		NormalTex->ParameterName = TEXT("NormalTexture");
		NormalTex->SamplerType = SAMPLERTYPE_Normal;
		NormalTex->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineMaterials/DefaultNormal.DefaultNormal"));
		Connect(LerpX, TEXT(""), NormalTex, TEXT("UVs"));
		UMaterialExpressionScalarParameter* Bump = Cast<UMaterialExpressionScalarParameter>(Create(UMaterialExpressionScalarParameter::StaticClass(), -400, 750));
		Bump->ParameterName = TEXT("NormalStrength");
		Bump->DefaultValue = 1.0f;
		UMaterialExpressionConstant3Vector* Flat = Cast<UMaterialExpressionConstant3Vector>(Create(UMaterialExpressionConstant3Vector::StaticClass(), -400, 680));
		Flat->Constant = FLinearColor(0.0f, 0.0f, 1.0f);
		UMaterialExpression* NormalOut = Create(UMaterialExpressionLinearInterpolate::StaticClass(), -150, 650);
		Connect(Flat, TEXT(""), NormalOut, TEXT("A"));
		Connect(NormalTex, TEXT("RGB"), NormalOut, TEXT("B"));
		Connect(Bump, TEXT(""), NormalOut, TEXT("Alpha"));
		UMaterialEditingLibrary::ConnectMaterialProperty(NormalOut, TEXT(""), MP_Normal);

		UMaterialExpressionScalarParameter* Metallic = Cast<UMaterialExpressionScalarParameter>(Create(UMaterialExpressionScalarParameter::StaticClass(), -400, 350));
		Metallic->ParameterName = TEXT("Metallic");
		Metallic->DefaultValue = 0.0f;
		UMaterialEditingLibrary::ConnectMaterialProperty(Metallic, TEXT(""), MP_Metallic);

		UMaterialExpressionScalarParameter* Emissive = Cast<UMaterialExpressionScalarParameter>(Create(UMaterialExpressionScalarParameter::StaticClass(), -400, 450));
		Emissive->ParameterName = TEXT("EmissiveStrength");
		Emissive->DefaultValue = 0.0f;
		UMaterialExpression* Glow = Create(UMaterialExpressionMultiply::StaticClass(), -150, 400);
		Connect(Albedo, TEXT(""), Glow, TEXT("A"));
		Connect(Emissive, TEXT(""), Glow, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Glow, TEXT(""), MP_EmissiveColor);

		// The snowfall draws its flakes with an instanced static mesh.
		Material->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		SaveAsset(Material);
		return Material;
	}

	/**
	 * M_Mirror_Capture: unlit, samples the mirror's scene-capture render target in screen space, flipped
	 * left-right (a planar mirror is the reflected camera's view, mirrored). Darkened a little: old silvering.
	 */
	void BuildMirrorMaterial()
	{
		const TCHAR* Name = TEXT("M_Mirror_Capture");
		const FString PackageName = FString::Printf(TEXT("%s/%s"), MaterialPath, Name);
		UPackage* Package = CreatePackage(*PackageName);
		Package->FullyLoad();
		UMaterial* Material = FindObject<UMaterial>(Package, Name);
		if (Material)
		{
			UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material);
		}
		else
		{
			Material = NewObject<UMaterial>(Package, Name, RF_Public | RF_Standalone | RF_Transactional);
		}
		Material->SetShadingModel(MSM_Unlit);
		auto Create = [Material](TSubclassOf<UMaterialExpression> Class, int32 X, int32 Y)
		{
			return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y);
		};
		UMaterialExpressionScreenPosition* Screen = Cast<UMaterialExpressionScreenPosition>(Create(UMaterialExpressionScreenPosition::StaticClass(), -900, 0));
		UMaterialExpressionComponentMask* U = Cast<UMaterialExpressionComponentMask>(Create(UMaterialExpressionComponentMask::StaticClass(), -700, -50));
		U->R = true; U->G = false; U->B = false; U->A = false;
		UMaterialExpressionComponentMask* V = Cast<UMaterialExpressionComponentMask>(Create(UMaterialExpressionComponentMask::StaticClass(), -700, 50));
		V->R = false; V->G = true; V->B = false; V->A = false;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Screen, TEXT("ViewportUV"), U, TEXT(""));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Screen, TEXT("ViewportUV"), V, TEXT(""));
		UMaterialExpression* Flip = Create(UMaterialExpressionOneMinus::StaticClass(), -550, -50);
		UMaterialEditingLibrary::ConnectMaterialExpressions(U, TEXT(""), Flip, TEXT(""));
		UMaterialExpression* UV = Create(UMaterialExpressionAppendVector::StaticClass(), -400, 0);
		UMaterialEditingLibrary::ConnectMaterialExpressions(Flip, TEXT(""), UV, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(V, TEXT(""), UV, TEXT("B"));
		UMaterialExpressionTextureSampleParameter2D* Capture = Cast<UMaterialExpressionTextureSampleParameter2D>(Create(UMaterialExpressionTextureSampleParameter2D::StaticClass(), -250, 0));
		Capture->ParameterName = TEXT("Capture");
		Capture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/Black.Black"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(UV, TEXT(""), Capture, TEXT("UVs"));
		UMaterialExpressionScalarParameter* Tint = Cast<UMaterialExpressionScalarParameter>(Create(UMaterialExpressionScalarParameter::StaticClass(), -250, 200));
		Tint->ParameterName = TEXT("Silver");
		Tint->DefaultValue = 0.8f;
		UMaterialExpression* Out = Create(UMaterialExpressionMultiply::StaticClass(), -50, 50);
		UMaterialEditingLibrary::ConnectMaterialExpressions(Capture, TEXT("RGB"), Out, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Tint, TEXT(""), Out, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Out, TEXT(""), MP_EmissiveColor);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		SaveAsset(Material);
	}

	/** Which detail family a slot belongs to, how big one repeat of it is (cm), and how strong its bumps are. */
	struct FDetail { const TCHAR* Family; float Tile; float Bump; };
	FDetail DetailFor(const FString& Slot)
	{
		struct FRule { const TCHAR* Word; FDetail Detail; };
		static const FRule Rules[] = {
			{ TEXT("Emissive"), { nullptr, 0, 0 } }, { TEXT("Glass"), { nullptr, 0, 0 } }, { TEXT("Mirror"), { nullptr, 0, 0 } },
			{ TEXT("Water"), { nullptr, 0, 0 } }, { TEXT("Wet_"), { nullptr, 0, 0 } }, { TEXT("Flame"), { nullptr, 0, 0 } }, { TEXT("Hedge"), { nullptr, 0, 0 } },
			{ TEXT("Gravel"), { nullptr, 0, 0 } }, { TEXT("SnowFlake"), { nullptr, 0, 0 } }, { TEXT("Pupil"), { nullptr, 0, 0 } },
			{ TEXT("Eye_White"), { nullptr, 0, 0 } }, { TEXT("Lampshade"), { TEXT("Paper"), 40, 0.4f } },
			{ TEXT("Blood"), { TEXT("Plaster"), 80, 0.5f } }, { TEXT("Flesh"), { TEXT("Skin"), 60, 1.0f } },
			{ TEXT("Wood"), { TEXT("Wood"), 120, 1.0f } }, { TEXT("Cork"), { TEXT("Carpet"), 50, 1.0f } },
			{ TEXT("Wallpaper"), { nullptr, 0, 0 } }, { TEXT("Plaster"), { TEXT("Plaster"), 160, 0.8f } },
			{ TEXT("Paint"), { TEXT("Paint"), 160, 0.8f } }, { TEXT("Enamel"), { TEXT("Paint"), 120, 0.4f } },
			{ TEXT("Carpet"), { TEXT("Carpet"), 70, 1.0f } }, { TEXT("Velvet"), { TEXT("Fabric"), 40, 0.7f } },
			{ TEXT("Fabric"), { TEXT("Fabric"), 35, 0.8f } }, { TEXT("Linen"), { TEXT("Fabric"), 30, 0.6f } },
			{ TEXT("Gown"), { TEXT("Fabric"), 30, 0.6f } }, { TEXT("Canvas"), { TEXT("Fabric"), 30, 0.8f } },
			{ TEXT("Stone"), { TEXT("Stone"), 160, 1.0f } }, { TEXT("Marble"), { TEXT("Marble"), 220, 0.5f } },
			{ TEXT("Tile"), { TEXT("Tile"), 100, 1.0f } }, { TEXT("Brass"), { TEXT("Metal"), 60, 0.5f } },
			{ TEXT("Gilt"), { TEXT("Metal"), 60, 0.6f } }, { TEXT("Iron"), { TEXT("Metal"), 80, 0.8f } },
			{ TEXT("Steel"), { TEXT("Metal"), 60, 0.6f } }, { TEXT("Leather"), { TEXT("Leather"), 50, 1.0f } },
			{ TEXT("Rubber"), { TEXT("Leather"), 80, 0.6f } }, { TEXT("Bakelite"), { TEXT("Metal"), 60, 0.3f } },
			{ TEXT("Plastic"), { TEXT("Paint"), 100, 0.3f } }, { TEXT("Skin"), { TEXT("Skin"), 25, 0.8f } },
			{ TEXT("Porcelain"), { TEXT("Skin"), 30, 0.4f } }, { TEXT("Lips"), { TEXT("Skin"), 20, 0.8f } },
			{ TEXT("Creature"), { TEXT("Leather"), 40, 1.0f } }, { TEXT("Hair"), { TEXT("Fabric"), 15, 0.8f } },
			{ TEXT("Paper"), { TEXT("Paper"), 40, 0.5f } }, { TEXT("Photo"), { TEXT("Paper"), 40, 0.3f } },
			{ TEXT("Snow"), { TEXT("Snow"), 200, 1.0f } }, { TEXT("Ice"), { TEXT("Snow"), 150, 0.5f } },
			{ TEXT("Wax"), { TEXT("Skin"), 30, 0.5f } }, { TEXT("Frond"), { TEXT("Wood"), 40, 1.0f } },
			{ TEXT("PalmTrunk"), { TEXT("Wood"), 60, 1.0f } },
		};
		for (const FRule& Rule : Rules)
		{
			if (Slot.Contains(Rule.Word)) { return Rule.Detail; }
		}
		return { TEXT("Plaster"), 150, 0.5f };
	}

	/** M_BloodGlyph: one letter of T_BloodFont_2K (8 x 8 cells), masked, wet, faintly self-lit so it reads in the dark. */
	void BuildGlyphMaterial()
	{
		const TCHAR* Name = TEXT("M_BloodGlyph");
		const FString PackageName = FString::Printf(TEXT("%s/%s"), MaterialPath, Name);
		UPackage* Package = CreatePackage(*PackageName);
		Package->FullyLoad();
		UMaterial* Material = FindObject<UMaterial>(Package, Name);
		if (Material) { UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material); }
		else { Material = NewObject<UMaterial>(Package, Name, RF_Public | RF_Standalone | RF_Transactional); }
		Material->BlendMode = BLEND_Masked;
		Material->TwoSided = true;
		Material->OpacityMaskClipValue = 0.4f;
		auto Create = [Material](TSubclassOf<UMaterialExpression> Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto Connect = [](UMaterialExpression* From, const TCHAR* Out, UMaterialExpression* To, const TCHAR* In) { UMaterialEditingLibrary::ConnectMaterialExpressions(From, Out, To, In); };
		auto Param = [&](const TCHAR* P, float Default, int32 Y)
		{
			UMaterialExpressionScalarParameter* E = Cast<UMaterialExpressionScalarParameter>(Create(UMaterialExpressionScalarParameter::StaticClass(), -1400, Y));
			E->ParameterName = P; E->DefaultValue = Default; return E;
		};
		auto Mask1 = [&](UMaterialExpression* Src, bool bR, int32 Y)
		{
			UMaterialExpressionComponentMask* M = Cast<UMaterialExpressionComponentMask>(Create(UMaterialExpressionComponentMask::StaticClass(), -1250, Y));
			M->R = bR; M->G = !bR; M->B = false; M->A = false; Connect(Src, TEXT(""), M, TEXT("")); return M;
		};
		auto Lerp = [&](UMaterialExpression* A, UMaterialExpression* B, UMaterialExpression* Alpha, int32 X, int32 Y)
		{
			UMaterialExpression* L = Create(UMaterialExpressionLinearInterpolate::StaticClass(), X, Y);
			Connect(A, TEXT(""), L, TEXT("A")); Connect(B, TEXT(""), L, TEXT("B")); Connect(Alpha, TEXT(""), L, TEXT("Alpha")); return L;
		};
		auto OneMinus = [&](UMaterialExpression* A, int32 X, int32 Y) { UMaterialExpression* O = Create(UMaterialExpressionOneMinus::StaticClass(), X, Y); Connect(A, TEXT(""), O, TEXT("")); return O; };
		UMaterialExpression* UV = Create(UMaterialExpressionTextureCoordinate::StaticClass(), -1600, 0);
		UMaterialExpression* U = Mask1(UV, true, -50);
		UMaterialExpression* V = Mask1(UV, false, 50);
		UMaterialExpression* Swap = Param(TEXT("SwapUV"), 0.0f, 200);
		UMaterialExpression* FlipU = Param(TEXT("FlipU"), 0.0f, 300);
		UMaterialExpression* FlipV = Param(TEXT("FlipV"), 0.0f, 400);
		UMaterialExpression* A = Lerp(U, V, Swap, -1100, -50);
		UMaterialExpression* Bv = Lerp(V, U, Swap, -1100, 50);
		UMaterialExpression* A2 = Lerp(A, OneMinus(A, -1000, -100), FlipU, -900, -50);
		UMaterialExpression* B2 = Lerp(Bv, OneMinus(Bv, -1000, 100), FlipV, -900, 50);
		UMaterialExpression* Index = Param(TEXT("GlyphIndex"), 0.0f, 600);
		UMaterialExpressionFmod* Col = Cast<UMaterialExpressionFmod>(Create(UMaterialExpressionFmod::StaticClass(), -1100, 600));
		Connect(Index, TEXT(""), Col, TEXT("A"));
		UMaterialExpressionConstant* Eight = Cast<UMaterialExpressionConstant>(Create(UMaterialExpressionConstant::StaticClass(), -1250, 700));
		Eight->R = 8.0f;
		Connect(Eight, TEXT(""), Col, TEXT("B"));
		UMaterialExpression* Div = Create(UMaterialExpressionDivide::StaticClass(), -1100, 700);
		Connect(Index, TEXT(""), Div, TEXT("A")); Connect(Eight, TEXT(""), Div, TEXT("B"));
		UMaterialExpression* Row = Create(UMaterialExpressionFloor::StaticClass(), -950, 700);
		Connect(Div, TEXT(""), Row, TEXT(""));
		UMaterialExpression* AddU = Create(UMaterialExpressionAdd::StaticClass(), -750, -50);
		Connect(A2, TEXT(""), AddU, TEXT("A")); Connect(Col, TEXT(""), AddU, TEXT("B"));
		UMaterialExpression* AddV = Create(UMaterialExpressionAdd::StaticClass(), -750, 50);
		Connect(B2, TEXT(""), AddV, TEXT("A")); Connect(Row, TEXT(""), AddV, TEXT("B"));
		UMaterialExpression* Cell = Create(UMaterialExpressionAppendVector::StaticClass(), -600, 0);
		Connect(AddU, TEXT(""), Cell, TEXT("A")); Connect(AddV, TEXT(""), Cell, TEXT("B"));
		UMaterialExpression* AtlasUV = Create(UMaterialExpressionDivide::StaticClass(), -450, 0);
		Connect(Cell, TEXT(""), AtlasUV, TEXT("A")); Connect(Eight, TEXT(""), AtlasUV, TEXT("B"));
		UMaterialExpressionTextureSampleParameter2D* Atlas = Cast<UMaterialExpressionTextureSampleParameter2D>(Create(UMaterialExpressionTextureSampleParameter2D::StaticClass(), -300, 0));
		Atlas->ParameterName = TEXT("Atlas");
		Atlas->Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s/T_BloodFont_2K.T_BloodFont_2K"), TexturePath));
		Connect(AtlasUV, TEXT(""), Atlas, TEXT("UVs"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Atlas, TEXT("RGB"), MP_BaseColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(Atlas, TEXT("A"), MP_OpacityMask);
		UMaterialExpressionConstant* Wet = Cast<UMaterialExpressionConstant>(Create(UMaterialExpressionConstant::StaticClass(), -300, 300));
		Wet->R = 0.15f;
		UMaterialEditingLibrary::ConnectMaterialProperty(Wet, TEXT(""), MP_Roughness);
		UMaterialExpression* Glow = Create(UMaterialExpressionMultiply::StaticClass(), -100, 200);
		Connect(Atlas, TEXT("RGB"), Glow, TEXT("A"));
		UMaterialExpressionConstant* GlowK = Cast<UMaterialExpressionConstant>(Create(UMaterialExpressionConstant::StaticClass(), -300, 400));
		GlowK->R = 0.35f;
		Connect(GlowK, TEXT(""), Glow, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Glow, TEXT(""), MP_EmissiveColor);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		SaveAsset(Material);
	}

	/** The window glass (set once it is built): the night and frosted glass instances use it instead of the master. */
	UMaterial* GWindowGlass = nullptr;

	/** M_WindowGlass: real glass you see through - translucent, glossy, faintly tinted, lit like a surface. */
	UMaterial* BuildWindowGlassMaterial()
	{
		const TCHAR* Name = TEXT("M_WindowGlass");
		const FString PackageName = FString::Printf(TEXT("%s/%s"), MaterialPath, Name);
		UPackage* Package = CreatePackage(*PackageName);
		Package->FullyLoad();
		UMaterial* Material = FindObject<UMaterial>(Package, Name);
		if (Material) { UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material); }
		else { Material = NewObject<UMaterial>(Package, Name, RF_Public | RF_Standalone | RF_Transactional); }
		Material->BlendMode = BLEND_Translucent;
		Material->TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
		Material->TwoSided = true;
		Material->bUsedWithStaticLighting = true;
		auto Const = [&](float V, int32 Y) { UMaterialExpressionConstant* C = Cast<UMaterialExpressionConstant>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant::StaticClass(), -300, Y)); C->R = V; return C; };
		UMaterialExpressionVectorParameter* Tint = Cast<UMaterialExpressionVectorParameter>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionVectorParameter::StaticClass(), -300, -200));
		Tint->ParameterName = TEXT("Tint");
		Tint->DefaultValue = FLinearColor(0.10f, 0.13f, 0.16f);
		UMaterialEditingLibrary::ConnectMaterialProperty(Tint, TEXT(""), MP_BaseColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(Const(0.04f, 0), TEXT(""), MP_Roughness);
		UMaterialEditingLibrary::ConnectMaterialProperty(Const(0.9f, 100), TEXT(""), MP_Specular);
		UMaterialExpressionScalarParameter* Opacity = Cast<UMaterialExpressionScalarParameter>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionScalarParameter::StaticClass(), -300, 200));
		Opacity->ParameterName = TEXT("Opacity");
		Opacity->DefaultValue = 0.16f;
		UMaterialEditingLibrary::ConnectMaterialProperty(Opacity, TEXT(""), MP_Opacity);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		SaveAsset(Material);
		return Material;
	}

	/** The water (set once it is built): the water instances use it instead of the master. */
	UMaterial* GWater = nullptr;

	/** M_Water: dark standing water. Translucent and glossy, two ripple maps panning across each other, more mirror-like
	 *  at a glancing angle (Fresnel) and murkier looking straight down. Lit per pixel, so the torch glints on it. */
	UMaterial* BuildWaterMaterial()
	{
		const TCHAR* Name = TEXT("M_Water");
		const FString PackageName = FString::Printf(TEXT("%s/%s"), MaterialPath, Name);
		UPackage* Package = CreatePackage(*PackageName);
		Package->FullyLoad();
		UMaterial* Material = FindObject<UMaterial>(Package, Name);
		if (Material) { UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material); }
		else { Material = NewObject<UMaterial>(Package, Name, RF_Public | RF_Standalone | RF_Transactional); }
		Material->BlendMode = BLEND_Translucent;
		Material->TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
		Material->bUsedWithStaticLighting = true;
		auto Create = [Material](TSubclassOf<UMaterialExpression> Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto Const = [&](float V, int32 X, int32 Y) { UMaterialExpressionConstant* C = Cast<UMaterialExpressionConstant>(Create(UMaterialExpressionConstant::StaticClass(), X, Y)); C->R = V; return C; };
		auto Link = [](UMaterialExpression* From, const TCHAR* Out, UMaterialExpression* To, const TCHAR* In)
		{
			if (!UMaterialEditingLibrary::ConnectMaterialExpressions(From, Out, To, In))
			{
				UE_LOG(LogKamra, Warning, TEXT("M_Water: could not connect %s.%s -> %s.%s"), *From->GetName(), Out, *To->GetName(), In);
			}
		};

		UMaterialExpressionVectorParameter* Colour = Cast<UMaterialExpressionVectorParameter>(Create(UMaterialExpressionVectorParameter::StaticClass(), -300, -300));
		Colour->ParameterName = TEXT("BaseColor");
		Colour->DefaultValue = FLinearColor(0.006f, 0.012f, 0.013f);
		UMaterialEditingLibrary::ConnectMaterialProperty(Colour, TEXT(""), MP_BaseColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(Const(0.03f, -300, -150), TEXT(""), MP_Roughness);
		UMaterialEditingLibrary::ConnectMaterialProperty(Const(0.6f, -300, -80), TEXT(""), MP_Specular);

		// Ripples: world-projected (so they never stretch with the box), two sizes drifting different ways.
		UTexture2D* Ripples = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s/T_N_Water_1K.T_N_Water_1K"), TexturePath));
		if (!Ripples) { UE_LOG(LogKamra, Warning, TEXT("M_Water: T_N_Water_1K missing (run Tools/Textures/make_water.py)")); }
		UMaterialExpression* WorldPos = Create(UMaterialExpressionWorldPosition::StaticClass(), -1400, 100);
		UMaterialExpression* Layers[2] = { nullptr, nullptr };
		const float Sizes[2] = { 260.0f, 90.0f };
		const float Speeds[2][2] = { { 0.010f, 0.006f }, { -0.017f, 0.011f } };
		for (int32 L = 0; L < 2; ++L)
		{
			const int32 Y = 50 + L * 250;
			UMaterialExpressionComponentMask* XY = Cast<UMaterialExpressionComponentMask>(Create(UMaterialExpressionComponentMask::StaticClass(), -1200, Y));
			XY->R = true; XY->G = true; XY->B = false; XY->A = false;
			Link(WorldPos, TEXT(""), XY, TEXT(""));
			UMaterialExpression* Scaled = Create(UMaterialExpressionDivide::StaticClass(), -1000, Y);
			Link(XY, TEXT(""), Scaled, TEXT("A"));
			Link(Const(Sizes[L], -1200, Y + 100), TEXT(""), Scaled, TEXT("B"));
			UMaterialExpressionPanner* Pan = Cast<UMaterialExpressionPanner>(Create(UMaterialExpressionPanner::StaticClass(), -800, Y));
			Pan->SpeedX = Speeds[L][0];
			Pan->SpeedY = Speeds[L][1];
			Link(Scaled, TEXT(""), Pan, TEXT("Coordinate"));
			UMaterialExpressionTextureSampleParameter2D* Tex = Cast<UMaterialExpressionTextureSampleParameter2D>(Create(UMaterialExpressionTextureSampleParameter2D::StaticClass(), -600, Y));
			Tex->ParameterName = L == 0 ? TEXT("Ripples") : TEXT("Chop");
			Tex->SamplerType = SAMPLERTYPE_Normal;
			Tex->Texture = Ripples ? Ripples : LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineMaterials/DefaultNormal.DefaultNormal"));
			Link(Pan, TEXT(""), Tex, TEXT("UVs"));
			Layers[L] = Tex;
		}
		UMaterialExpression* Sum = Create(UMaterialExpressionAdd::StaticClass(), -400, 200);
		Link(Layers[0], TEXT("RGB"), Sum, TEXT("A"));
		Link(Layers[1], TEXT("RGB"), Sum, TEXT("B"));
		UMaterialExpressionConstant3Vector* Flat = Cast<UMaterialExpressionConstant3Vector>(Create(UMaterialExpressionConstant3Vector::StaticClass(), -400, 350));
		Flat->Constant = FLinearColor(0, 0, 1);
		UMaterialExpressionScalarParameter* Strength = Cast<UMaterialExpressionScalarParameter>(Create(UMaterialExpressionScalarParameter::StaticClass(), -400, 450));
		Strength->ParameterName = TEXT("RippleStrength");
		Strength->DefaultValue = 0.6f;
		UMaterialExpression* NormalOut = Create(UMaterialExpressionLinearInterpolate::StaticClass(), -150, 300);
		Link(Flat, TEXT(""), NormalOut, TEXT("A"));
		Link(Sum, TEXT(""), NormalOut, TEXT("B"));
		Link(Strength, TEXT(""), NormalOut, TEXT("Alpha"));
		UMaterialEditingLibrary::ConnectMaterialProperty(NormalOut, TEXT(""), MP_Normal);

		// Opacity: murky looking down, a black mirror at a glancing angle.
		UMaterialExpressionScalarParameter* Opacity = Cast<UMaterialExpressionScalarParameter>(Create(UMaterialExpressionScalarParameter::StaticClass(), -400, 600));
		Opacity->ParameterName = TEXT("Opacity");
		Opacity->DefaultValue = 0.82f;
		UMaterialExpressionFresnel* Glance = Cast<UMaterialExpressionFresnel>(Create(UMaterialExpressionFresnel::StaticClass(), -400, 700));
		Glance->Exponent = 3.0f;
		Glance->BaseReflectFraction = 0.0f;
		UMaterialExpression* OpacityOut = Create(UMaterialExpressionLinearInterpolate::StaticClass(), -150, 650);
		Link(Opacity, TEXT(""), OpacityOut, TEXT("A"));
		Link(Const(1.0f, -400, 800), TEXT(""), OpacityOut, TEXT("B"));
		Link(Glance, TEXT(""), OpacityOut, TEXT("Alpha"));
		UMaterialEditingLibrary::ConnectMaterialProperty(OpacityOut, TEXT(""), MP_Opacity);

		UMaterialEditingLibrary::RecompileMaterial(Material);
		SaveAsset(Material);
		return Material;
	}

	/** M_Chalk: chalk on the floor. Masked, dull, a touch of self-light so it reads by torchlight and in the gloom. */
	void BuildChalkMaterial()
	{
		const TCHAR* Name = TEXT("M_Chalk");
		const FString PackageName = FString::Printf(TEXT("%s/%s"), MaterialPath, Name);
		UPackage* Package = CreatePackage(*PackageName);
		Package->FullyLoad();
		UMaterial* Material = FindObject<UMaterial>(Package, Name);
		if (Material) { UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material); }
		else { Material = NewObject<UMaterial>(Package, Name, RF_Public | RF_Standalone | RF_Transactional); }
		Material->BlendMode = BLEND_Masked;
		Material->OpacityMaskClipValue = 0.3f;
		UMaterialExpressionTextureSampleParameter2D* Tex = Cast<UMaterialExpressionTextureSampleParameter2D>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionTextureSampleParameter2D::StaticClass(), -400, 0));
		Tex->ParameterName = TEXT("Chalk");
		Tex->Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s/T_ChalkOutline_01.T_ChalkOutline_01"), TexturePath));
		UMaterialEditingLibrary::ConnectMaterialProperty(Tex, TEXT("RGB"), MP_BaseColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(Tex, TEXT("A"), MP_OpacityMask);
		UMaterialExpressionConstant* Rough = Cast<UMaterialExpressionConstant>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant::StaticClass(), -400, 200));
		Rough->R = 1.0f;
		UMaterialEditingLibrary::ConnectMaterialProperty(Rough, TEXT(""), MP_Roughness);
		UMaterialExpression* Glow = UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionMultiply::StaticClass(), -150, 100);
		UMaterialExpressionConstant* K = Cast<UMaterialExpressionConstant>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant::StaticClass(), -400, 300));
		K->R = 0.06f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Tex, TEXT("RGB"), Glow, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(K, TEXT(""), Glow, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Glow, TEXT(""), MP_EmissiveColor);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		SaveAsset(Material);
	}

	TMap<FName, UMaterialInterface*> BuildSurfaceInstances(UMaterial* Master)
	{
		TMap<FName, UMaterialInterface*> BySlot;
		for (const FSurfaceDef& Def : Surfaces)
		{
			const FString Short = FString(Def.Slot).RightChop(2); // drop "M_"
			const FString PackageName = FString::Printf(TEXT("%s/MI_%s"), MaterialPath, *Short);
			UPackage* Package = CreatePackage(*PackageName);
			Package->FullyLoad();
			const FString AssetName = FPackageName::GetShortName(PackageName);
			UMaterialInstanceConstant* Instance = FindObject<UMaterialInstanceConstant>(Package, *AssetName);
			if (!Instance)
			{
				Instance = NewObject<UMaterialInstanceConstant>(Package, *AssetName, RF_Public | RF_Standalone | RF_Transactional);
			}
			// Window glass is real glass now (translucent); everything else is the master surface.
			const bool bSeeThrough = GWindowGlass && (FString(Def.Slot).Contains(TEXT("Glass_Night")) || FString(Def.Slot).Contains(TEXT("Glass_Frosted")));
			const bool bWater = GWater && FString(Def.Slot).StartsWith(TEXT("M_Water"));
			Instance->SetParentEditorOnly(bSeeThrough ? GWindowGlass : (bWater ? GWater : Master));
			if (bWater)
			{
				Instance->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Opacity")), FString(Def.Slot).Contains(TEXT("Black")) ? 0.96f : 0.82f);
			}
			if (bSeeThrough && FString(Def.Slot).Contains(TEXT("Frosted")))
			{
				Instance->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Opacity")), 0.55f);
				Instance->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Tint")), FLinearColor(0.6f, 0.64f, 0.66f));
			}
			Instance->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseColor")), FLinearColor(FColor::FromHex(Def.Hex)));
			Instance->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Roughness")), Def.Roughness);
			Instance->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Metallic")), Def.Metallic);
			Instance->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("EmissiveStrength")), Def.Emissive);
			const FDetail Detail = DetailFor(Def.Slot);
			UTexture2D* DetailTex = Detail.Family ? LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s/T_D_%s_1K.T_D_%s_1K"), TexturePath, Detail.Family, Detail.Family)) : nullptr;
			UTexture2D* NormalTex = Detail.Family ? LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s/T_N_%s_1K.T_N_%s_1K"), TexturePath, Detail.Family, Detail.Family)) : nullptr;
			if (!Def.Texture)
			{
				// The surface's detail (or plain white, for glass, light and the like).
				Instance->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseTexture")),
					DetailTex ? DetailTex : LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")));
				if (DetailTex)
				{
					Instance->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("TileSize")), Detail.Tile);
				}
			}
			// Bumps: the family's normal map; patterned slots (wallpaper, hedge, gravel) get the plaster/stone relief.
			UTexture2D* Bumps = NormalTex;
			if (!Bumps && Def.Texture)
			{
				const TCHAR* Relief = FString(Def.Slot).Contains(TEXT("Wallpaper")) ? TEXT("Plaster") : FString(Def.Slot).Contains(TEXT("Hedge")) ? TEXT("Leather") : TEXT("Stone");
				Bumps = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s/T_N_%s_1K.T_N_%s_1K"), TexturePath, Relief, Relief));
			}
			Instance->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("NormalTexture")),
				Bumps ? Bumps : LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineMaterials/DefaultNormal.DefaultNormal")));
			Instance->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("NormalStrength")), Bumps ? (Detail.Family ? Detail.Bump : 0.7f) : 0.0f);
			if (Def.Texture)
			{
				const FString TexturePathName = FString::Printf(TEXT("%s/%s.%s"), TexturePath, Def.Texture, Def.Texture);
				if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *TexturePathName))
				{
					Instance->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseTexture")), Texture);
				}
				else
				{
					UE_LOG(LogKamra, Warning, TEXT("%s: texture %s not found"), *AssetName, *TexturePathName);
				}
			}
			Instance->PostEditChange();
			SaveAsset(Instance);
			BySlot.Add(FName(Def.Slot), Instance);
		}
		return BySlot;
	}

	int32 ImportMeshes(const FString& Dir, const FString& CanonicalDir, const TMap<FName, UMaterialInterface*>& SlotMaterials)
	{
		TArray<FString> Categories;
		IFileManager::Get().FindFiles(Categories, *(Dir / TEXT("*")), /*Files*/ false, /*Dirs*/ true);
		Categories.Sort();

		int32 Count = 0;
		for (const FString& Category : Categories)
		{
			const FString CategoryDir = Dir / Category;
			for (const FString& Name : FindFiles(CategoryDir, TEXT("*.fbx")))
			{
				UFbxImportUI* Options = NewObject<UFbxImportUI>();
				Options->bIsObjImport = false;
				Options->bImportMesh = true;
				Options->bImportAsSkeletal = false;
				Options->MeshTypeToImport = FBXIT_StaticMesh;
				Options->OriginalImportType = FBXIT_StaticMesh;
				Options->bAutomatedImportShouldDetectType = false;
				Options->bImportMaterials = false;
				Options->bImportTextures = false;
				Options->bImportAnimations = false;
				Options->StaticMeshImportData->bCombineMeshes = true;
				Options->StaticMeshImportData->bAutoGenerateCollision = false;
				Options->StaticMeshImportData->bOneConvexHullPerUCX = true;
				Options->StaticMeshImportData->bGenerateLightmapUVs = true;
				Options->StaticMeshImportData->bConvertScene = true;
				Options->StaticMeshImportData->bForceFrontXAxis = false;
				// The Blender FBX files come in at 1 unit = 1 m (verified: a 4 m wall imported as 4 UU); scale to cm.
				Options->StaticMeshImportData->bConvertSceneUnit = false;
				Options->StaticMeshImportData->ImportUniformScale = 100.0f;

				UFbxFactory* Factory = NewObject<UFbxFactory>();
				Factory->SetDetectImportTypeOnImport(false);
				Factory->ImportUI = Options;

				UAssetImportTask* Task = MakeTask(CategoryDir / Name, FString::Printf(TEXT("%s/%s"), MeshRoot, *Category));
				Task->Factory = Factory;
				Task->Options = Options;

				UStaticMesh* Mesh = Cast<UStaticMesh>(RunImport(Task));
				if (!Mesh)
				{
					continue;
				}

				TArray<FStaticMaterial>& Slots = Mesh->GetStaticMaterials();
				TArray<FString> Missing;
				for (int32 Index = 0; Index < Slots.Num(); ++Index)
				{
					const FName SlotName = Slots[Index].ImportedMaterialSlotName != NAME_None ? Slots[Index].ImportedMaterialSlotName : Slots[Index].MaterialSlotName;
					if (UMaterialInterface* const* Found = SlotMaterials.Find(SlotName))
					{
						Mesh->SetMaterial(Index, *Found);
					}
					else
					{
						Missing.Add(SlotName.ToString());
					}
				}

				SetCanonicalSource(Mesh, CanonicalDir / Category / Name);
				Mesh->PostEditChange();
				SaveAsset(Mesh);
				++Count;

				const FBox Box = Mesh->GetBoundingBox();
				UE_LOG(LogKamra, Display, TEXT("Mesh %s/%s bounds min(%.1f %.1f %.1f) max(%.1f %.1f %.1f), %d slots%s%s"),
					*Category, *Mesh->GetName(), Box.Min.X, Box.Min.Y, Box.Min.Z, Box.Max.X, Box.Max.Y, Box.Max.Z, Slots.Num(),
					Missing.Num() ? TEXT(", unmatched: ") : TEXT(""), *FString::Join(Missing, TEXT(",")));
			}
		}
		return Count;
	}
}

#endif // WITH_EDITOR

UKamraImportAssetsCommandlet::UKamraImportAssetsCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UKamraImportAssetsCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	using namespace KamraImport;

	const FString Canonical = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("SourceAssets/Generated"));
	FString AudioDir = Canonical / TEXT("Audio");
	FString TextureDir = Canonical / TEXT("Textures");
	FString ModelDir = Canonical / TEXT("Models");
	FParse::Value(*Params, TEXT("AudioDir="), AudioDir);
	FParse::Value(*Params, TEXT("TextureDir="), TextureDir);
	FParse::Value(*Params, TEXT("ModelDir="), ModelDir);

	// Reimporting over an existing mesh keeps that mesh's old import settings (and scale), so by default the
	// generated meshes are cleared first and imported fresh. Pass -NoClean to keep them.
	if (!FParse::Param(*Params, TEXT("NoClean")))
	{
		const FString MeshDir = FPaths::ProjectContentDir() / TEXT("Kamra/Meshes");
		if (IFileManager::Get().DirectoryExists(*MeshDir))
		{
			UE_LOG(LogKamra, Display, TEXT("Clearing generated meshes in %s"), *MeshDir);
			IFileManager::Get().DeleteDirectory(*MeshDir, /*RequireExists*/ false, /*Tree*/ true);
		}
	}

	const int32 Sounds = ImportAudio(AudioDir, Canonical / TEXT("Audio"));
	const int32 Textures = ImportTextures(TextureDir, Canonical / TEXT("Textures"));
	UMaterial* Master = BuildMasterMaterial();
	BuildMirrorMaterial();
	BuildGlyphMaterial();
	BuildChalkMaterial();
	GWindowGlass = BuildWindowGlassMaterial();
	GWater = BuildWaterMaterial();
	const TMap<FName, UMaterialInterface*> SurfaceMap = BuildSurfaceInstances(Master);
	const int32 Meshes = ImportMeshes(ModelDir, Canonical / TEXT("Models"), SurfaceMap);

	UE_LOG(LogKamra, Display, TEXT("KamraImportAssets: %d sounds, %d textures, %d materials, %d meshes."), Sounds, Textures, SurfaceMap.Num(), Meshes);
	return (Sounds > 0 && Meshes > 0) ? 0 : 1;
#else
	return 1;
#endif
}
