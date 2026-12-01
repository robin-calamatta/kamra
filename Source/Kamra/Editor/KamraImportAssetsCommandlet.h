// KAMRA — imports the generated SFX, textures and meshes and builds their materials.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "KamraImportAssetsCommandlet.generated.h"

/**
 * Imports the original generated source assets into /Game/Kamra:
 *   SourceAssets/Generated/Audio/*.wav     -> /Game/Kamra/Audio/SFX      (*_Loop files set to looping)
 *   SourceAssets/Generated/Textures/*.png  -> /Game/Kamra/Textures
 *   SourceAssets/Generated/Models/<Cat>/*.fbx -> /Game/Kamra/Meshes/<Cat> (UCX collision, generated lightmap UVs)
 * and creates the master material M_Kamra_Surface plus one MI_<Slot> per placeholder material slot,
 * which it assigns to the imported meshes by slot name.
 *
 * Run (editor closed):
 *   UnrealEditor-Cmd.exe "<project>.uproject" -run=KamraImportAssets -unattended -nopause -nullrhi
 * Optional: -AudioDir=<dir> -TextureDir=<dir> -ModelDir=<dir> to import from another checkout.
 * Import data always records the canonical SourceAssets/Generated/... path for reimport.
 */
UCLASS()
class UKamraImportAssetsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UKamraImportAssetsCommandlet();

	virtual int32 Main(const FString& Params) override;
};
