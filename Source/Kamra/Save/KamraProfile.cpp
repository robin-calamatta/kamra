// KAMRA — persistent profile: what survives death (secured evidence, discoveries), title-screen memory and settings.

#include "Save/KamraProfile.h"

#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kamra.h"
#include "Kismet/GameplayStatics.h"

void UKamraProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

UKamraProfileSubsystem* UKamraProfileSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UKamraProfileSubsystem>() : nullptr;
}

UKamraProfileSave* UKamraProfileSubsystem::GetProfile()
{
	if (!Profile)
	{
		if (bPersist && UGameplayStatics::DoesSaveGameExist(SlotName, 0))
		{
			Profile = Cast<UKamraProfileSave>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
			if (Profile && Profile->Version > UKamraProfileSave::CurrentVersion)
			{
				UE_LOG(LogKamra, Warning, TEXT("Profile version %d is newer than %d; starting fresh in memory."), Profile->Version, UKamraProfileSave::CurrentVersion);
				Profile = nullptr;
			}
		}
		if (!Profile)
		{
			Profile = Cast<UKamraProfileSave>(UGameplayStatics::CreateSaveGameObject(UKamraProfileSave::StaticClass()));
		}
	}
	return Profile;
}

bool UKamraProfileSubsystem::Save()
{
	UKamraProfileSave* Save = GetProfile();
	if (!bPersist || !Save)
	{
		return Save != nullptr;
	}
	Save->Version = UKamraProfileSave::CurrentVersion;
	return UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
}

void UKamraProfileSubsystem::ResetProfile(bool bKeepSettings)
{
	const FKamraSettings Settings = GetProfile()->Settings;
	Profile = Cast<UKamraProfileSave>(UGameplayStatics::CreateSaveGameObject(UKamraProfileSave::StaticClass()));
	if (bKeepSettings)
	{
		Profile->Settings = Settings;
	}
	Save();
}

int32 UKamraProfileSubsystem::SecureEvidence(const UKamraInventoryComponent* Inventory)
{
	if (!Inventory)
	{
		return 0;
	}
	UKamraProfileSave* Save = GetProfile();
	int32 Added = 0;
	for (const FKamraInventoryItem& Item : Inventory->GetEvidence())
	{
		const bool bKnown = Save->SecuredEvidence.ContainsByPredicate([&Item](const FKamraInventoryItem& Existing) { return Existing.ItemTag == Item.ItemTag; });
		if (!bKnown)
		{
			Save->SecuredEvidence.Add(Item);
			++Added;
		}
	}
	if (Added > 0)
	{
		this->Save();
	}
	return Added;
}

void UKamraProfileSubsystem::BeginExpedition(UKamraInventoryComponent* Inventory)
{
	UKamraProfileSave* Save = GetProfile();
	Save->bExpeditionInProgress = true;
	if (Inventory)
	{
		Inventory->ClearItems(/*bKeepEvidence*/ false);
		for (const FKamraInventoryItem& Item : Save->SecuredEvidence)
		{
			Inventory->AddItem(Item);
		}
	}
	this->Save();
}

void UKamraProfileSubsystem::RecordDeath()
{
	UKamraProfileSave* Save = GetProfile();
	++Save->Deaths;
	Save->bExpeditionInProgress = false;
	this->Save();
}

void UKamraProfileSubsystem::RecordDiscovery(FName Discovery)
{
	UKamraProfileSave* Save = GetProfile();
	if (!Save->Discoveries.Contains(Discovery))
	{
		Save->Discoveries.Add(Discovery);
		this->Save();
	}
}

bool UKamraProfileSubsystem::HasDiscovery(FName Discovery)
{
	return GetProfile()->Discoveries.Contains(Discovery);
}

void UKamraProfileSubsystem::RecordSliceComplete()
{
	UKamraProfileSave* Save = GetProfile();
	Save->bCompletedSlice = true;
	Save->bExpeditionInProgress = false;
	this->Save();
}

const FKamraSettings& UKamraProfileSubsystem::GetSettings()
{
	return GetProfile()->Settings;
}

FKamraSettings& UKamraProfileSubsystem::EditSettings()
{
	return GetProfile()->Settings;
}

void UKamraProfileSubsystem::ApplySettings()
{
	const FKamraSettings& Settings = GetSettings();
	if (GEngine)
	{
		GEngine->DisplayGamma = 2.2f * FMath::Clamp(Settings.Brightness, 0.6f, 1.4f);
		if (FAudioDeviceHandle Audio = GEngine->GetMainAudioDevice())
		{
			Audio->SetTransientPrimaryVolume(FMath::Clamp(Settings.MasterVolume, 0.0f, 1.0f));
		}
	}
}
