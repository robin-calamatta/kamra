// KAMRA — the simple carried inventory.

#include "Inventory/KamraInventoryComponent.h"

#include "Inventory/KamraItemData.h"

FKamraInventoryItem FKamraInventoryItem::FromData(const UKamraItemData* InData, int32 InQuantity)
{
	FKamraInventoryItem Item;
	if (InData)
	{
		Item.ItemTag = InData->ItemTag;
		Item.DisplayName = InData->DisplayName;
		Item.Description = InData->Description;
		Item.bIsEvidence = InData->bIsEvidence;
		Item.bStackable = InData->bStackable;
		Item.Data = const_cast<UKamraItemData*>(InData);
	}
	Item.Quantity = FMath::Max(1, InQuantity);
	return Item;
}

UKamraInventoryComponent::UKamraInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UKamraInventoryComponent::AddItem(const FKamraInventoryItem& Item)
{
	if (!Item.IsValid() || Item.Quantity <= 0)
	{
		return false;
	}

	if (Item.bStackable)
	{
		for (FKamraInventoryItem& Existing : Items)
		{
			if (Existing.ItemTag == Item.ItemTag)
			{
				Existing.Quantity += Item.Quantity;
				OnItemAdded.Broadcast(Item);
				OnInventoryChanged.Broadcast();
				return true;
			}
		}
	}

	if (MaxSlots > 0 && Items.Num() >= MaxSlots)
	{
		return false;
	}

	Items.Add(Item);
	OnItemAdded.Broadcast(Item);
	OnInventoryChanged.Broadcast();
	return true;
}

bool UKamraInventoryComponent::AddItemData(UKamraItemData* Data, int32 Quantity)
{
	return Data && AddItem(FKamraInventoryItem::FromData(Data, Quantity));
}

bool UKamraInventoryComponent::RemoveItemByTag(FGameplayTag ItemTag, int32 Count)
{
	if (!ItemTag.IsValid() || Count <= 0 || GetQuantity(ItemTag) < Count)
	{
		return false;
	}

	int32 Remaining = Count;
	for (int32 Index = Items.Num() - 1; Index >= 0 && Remaining > 0; --Index)
	{
		FKamraInventoryItem& Item = Items[Index];
		if (Item.ItemTag != ItemTag)
		{
			continue;
		}

		const int32 Taken = FMath::Min(Item.Quantity, Remaining);
		Item.Quantity -= Taken;
		Remaining -= Taken;
		if (Item.Quantity <= 0)
		{
			Items.RemoveAt(Index);
		}
	}

	OnInventoryChanged.Broadcast();
	return true;
}

bool UKamraInventoryComponent::HasItemWithTag(FGameplayTag Tag) const
{
	if (!Tag.IsValid())
	{
		return false;
	}
	return Items.ContainsByPredicate([&Tag](const FKamraInventoryItem& Item) { return Item.ItemTag.MatchesTag(Tag); });
}

int32 UKamraInventoryComponent::GetQuantity(FGameplayTag ItemTag) const
{
	int32 Total = 0;
	for (const FKamraInventoryItem& Item : Items)
	{
		if (Item.ItemTag == ItemTag)
		{
			Total += Item.Quantity;
		}
	}
	return Total;
}

TArray<FKamraInventoryItem> UKamraInventoryComponent::GetEvidence() const
{
	return Items.FilterByPredicate([](const FKamraInventoryItem& Item) { return Item.bIsEvidence; });
}

void UKamraInventoryComponent::ClearItems(bool bKeepEvidence)
{
	if (bKeepEvidence)
	{
		Items.RemoveAll([](const FKamraInventoryItem& Item) { return !Item.bIsEvidence; });
	}
	else
	{
		Items.Reset();
	}
	OnInventoryChanged.Broadcast();
}

void UKamraInventoryComponent::SetItems(const TArray<FKamraInventoryItem>& NewItems)
{
	Items = NewItems;
	OnInventoryChanged.Broadcast();
}
