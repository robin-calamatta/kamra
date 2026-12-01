// KAMRA — designer-tunable definition of a carryable item.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "KamraItemData.generated.h"

class UStaticMesh;
class UTexture2D;
class USoundBase;

/** One item type (key, photograph, noisemaker). Create as DA_<Name> data assets. */
UCLASS(BlueprintType)
class KAMRA_API UKamraItemData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Identifies the item for locks, puzzles and saves, e.g. Item.Key.Room312. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (Categories = "Item"))
	FGameplayTag ItemTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (MultiLine = true))
	FText Description;

	/** Evidence survives death once secured; ordinary items are lost with the run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	bool bIsEvidence = false;

	/** Several of the same item stack into one inventory entry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	bool bStackable = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Mesh used by pickups that reference this item and don't set their own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<UStaticMesh> PickupMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<USoundBase> PickupSound;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("KamraItem"), GetFName());
	}
};
