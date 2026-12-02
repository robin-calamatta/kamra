// KAMRA — persistent profile: what survives death (secured evidence, discoveries), title-screen memory and settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KamraProfile.generated.h"

USTRUCT(BlueprintType)
struct FKamraSettings
{
	GENERATED_BODY()

	/** 0.6 (darker) .. 1.4 (brighter); 1 is the intended look. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings")
	float Brightness = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings")
	float LookSensitivity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings")
	bool bInvertY = false;

	/** Disables camera drift and head motion on the title screen and in cutaways. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings")
	bool bReduceMotion = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings")
	float MasterVolume = 1.0f;

	/** Show text captions for important sounds (knocks, scratching, the creature). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings")
	bool bSoundCaptions = true;
};

/** Profile save. Survives death; an expedition (one run of the hotel) does not. */
UCLASS()
class UKamraProfileSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY(SaveGame)
	int32 Version = CurrentVersion;

	/** Evidence carried back to safety. Given back at the start of every expedition. */
	UPROPERTY(SaveGame)
	TArray<FKamraInventoryItem> SecuredEvidence;

	/** Permanent discoveries / unlocked areas (e.g. Room312Unlocked, SecondExit). */
	UPROPERTY(SaveGame)
	TSet<FName> Discoveries;

	UPROPERTY(SaveGame)
	int32 Deaths = 0;

	UPROPERTY(SaveGame)
	int32 TitleVisits = 0;

	UPROPERTY(SaveGame)
	int32 LastRoomNumber = 0;

	UPROPERTY(SaveGame)
	bool bCompletedSlice = false;

	UPROPERTY(SaveGame)
	bool bExpeditionInProgress = false;

	/** Most expeditions survived in one Endless Stay. */
	UPROPERTY(SaveGame)
	int32 BestEndless = 0;

	/** Endings reached (Departure, Residency). */
	UPROPERTY(SaveGame)
	TSet<FName> Endings;

	/** The story stage the player last read their objective note at (so a rewrite can be noticed). */
	UPROPERTY(SaveGame)
	int32 SeenStoryStage = 0;

	UPROPERTY(SaveGame)
	FKamraSettings Settings;
};

/** Owns the profile, applies settings, and implements the hybrid-permadeath rules. */
UCLASS()
class KAMRA_API UKamraProfileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Profile")
	FString SlotName = TEXT("KamraProfile");

	/** Tests set this to keep the profile in memory only. */
	UPROPERTY(BlueprintReadWrite, Category = "Profile")
	bool bPersist = true;

	UFUNCTION(BlueprintCallable, Category = "Profile")
	UKamraProfileSave* GetProfile();

	UFUNCTION(BlueprintCallable, Category = "Profile")
	bool Save();

	UFUNCTION(BlueprintCallable, Category = "Profile")
	void ResetProfile(bool bKeepSettings = true);

	// ---- Hybrid permadeath
	/** Moves the evidence currently carried into the secured set (dedup by tag). Returns how many were newly secured. */
	UFUNCTION(BlueprintCallable, Category = "Profile")
	int32 SecureEvidence(const UKamraInventoryComponent* Inventory);

	/** Starts a new expedition: empties Inventory and gives back secured evidence. */
	UFUNCTION(BlueprintCallable, Category = "Profile")
	void BeginExpedition(UKamraInventoryComponent* Inventory);

	/** The expedition ended in death: carried items and unsecured evidence are lost (they were never saved). */
	UFUNCTION(BlueprintCallable, Category = "Profile")
	void RecordDeath();

	UFUNCTION(BlueprintCallable, Category = "Profile")
	void RecordDiscovery(FName Discovery);

	UFUNCTION(BlueprintPure, Category = "Profile")
	bool HasDiscovery(FName Discovery);

	UFUNCTION(BlueprintCallable, Category = "Profile")
	void RecordSliceComplete();

	// ---- Settings
	UFUNCTION(BlueprintCallable, Category = "Profile")
	void ApplySettings();

	const FKamraSettings& GetSettings();
	FKamraSettings& EditSettings();

	/** Convenience accessor from any world object. */
	static UKamraProfileSubsystem* Get(const UObject* WorldContext);

private:
	UPROPERTY(Transient)
	TObjectPtr<UKamraProfileSave> Profile;
};
