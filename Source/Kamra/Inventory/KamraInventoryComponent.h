// KAMRA — the simple carried inventory.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "KamraInventoryComponent.generated.h"

class UKamraItemData;

/** One stack of an item in the inventory. Works with or without a data asset. */
USTRUCT(BlueprintType)
struct KAMRA_API FKamraInventoryItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item", meta = (Categories = "Item"))
	FGameplayTag ItemTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	bool bIsEvidence = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	bool bStackable = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item", meta = (ClampMin = 1))
	int32 Quantity = 1;

	/** Optional source definition. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	TObjectPtr<UKamraItemData> Data;

	bool IsValid() const { return ItemTag.IsValid(); }

	/** Build an entry from a data asset. */
	static FKamraInventoryItem FromData(const UKamraItemData* InData, int32 InQuantity = 1);
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FKamraInventoryChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKamraItemAddedSignature, const FKamraInventoryItem&, Item);

/** Carried items. Lives on the player character. Physical world state stays on the actors. */
UCLASS(ClassGroup = (Kamra), meta = (BlueprintSpawnableComponent))
class KAMRA_API UKamraInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKamraInventoryComponent();

	/** Maximum number of separate entries. 0 = unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = 0))
	int32 MaxSlots = 0;

	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FKamraInventoryChangedSignature OnInventoryChanged;

	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FKamraItemAddedSignature OnItemAdded;

	/** Add an item. Returns false if it's invalid or the inventory is full. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool AddItem(const FKamraInventoryItem& Item);

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool AddItemData(UKamraItemData* Data, int32 Quantity = 1);

	/** Remove Count of the item with exactly this tag. Returns false if not enough are held. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool RemoveItemByTag(FGameplayTag ItemTag, int32 Count = 1);

	/** True if any held item matches Tag (a parent tag such as Item.Key matches all keys). */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool HasItemWithTag(FGameplayTag Tag) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetQuantity(FGameplayTag ItemTag) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	const TArray<FKamraInventoryItem>& GetItems() const { return Items; }

	UFUNCTION(BlueprintPure, Category = "Inventory")
	TArray<FKamraInventoryItem> GetEvidence() const;

	/** Remove everything. If bKeepEvidence, evidence items stay. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ClearItems(bool bKeepEvidence = false);

	/** Replace the whole inventory (used when loading a checkpoint). */
	void SetItems(const TArray<FKamraInventoryItem>& NewItems);

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Inventory")
	TArray<FKamraInventoryItem> Items;
};
