// KAMRA — runs and modes: Story (hub + chapters), Nightmare (one seeded expedition), Endless Stay (chained).

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KamraRun.generated.h"

UENUM(BlueprintType)
enum class EKamraRunMode : uint8
{
	Story,
	Nightmare,
	Endless
};

UENUM(BlueprintType)
enum class EKamraCreatureKind : uint8
{
	Stiltwalker,
	Shear,
	HollowGuests,
	Choir,
	Drowned
};

/** One story expedition: a guest-room door the Attendant gives you the key to. */
USTRUCT(BlueprintType)
struct FKamraChapter
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	int32 RoomNumber = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	int32 Seed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	EKamraCreatureKind Creature = EKamraCreatureKind::Stiltwalker;

	/** Number of room modules (difficulty). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	int32 Size = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	FText Title;

	/** What the Attendant says handing the key over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	FText AttendantLine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	FGameplayTag EvidenceTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	FText EvidenceName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	FText EvidenceText;

	/** Mesh name for the evidence pickup (falls back to a small box). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	FName EvidenceMesh;
};

/** Parameters the expedition generator reads. */
USTRUCT(BlueprintType)
struct FKamraExpeditionSpec
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Expedition") int32 Seed = 1;
	UPROPERTY(BlueprintReadWrite, Category = "Expedition") int32 Size = 8;
	UPROPERTY(BlueprintReadWrite, Category = "Expedition") int32 Depth = 0;
	UPROPERTY(BlueprintReadWrite, Category = "Expedition") EKamraCreatureKind Creature = EKamraCreatureKind::Stiltwalker;
	/** -1 for a non-story run. */
	UPROPERTY(BlueprintReadWrite, Category = "Expedition") int32 Chapter = -1;
	/** A guest room's own adventure (313...), or 0. */
	UPROPERTY(BlueprintReadWrite, Category = "Expedition") int32 Room = 0;
};

/** Owns the current run across level loads. */
UCLASS()
class KAMRA_API UKamraRunSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static const FName HotelLevel;
	static const FName ExpeditionLevel;
	static const FName TitleLevel;

	/** The six story chapters (evidence one to six; the 1974 photograph from Room 312 is the seventh). */
	static const TArray<FKamraChapter>& Chapters();

	/** All story evidence tags, photograph included (seven). */
	static TArray<FGameplayTag> StoryEvidenceTags();

	UPROPERTY(BlueprintReadOnly, Category = "Run")
	EKamraRunMode Mode = EKamraRunMode::Story;

	UPROPERTY(BlueprintReadOnly, Category = "Run")
	bool bInExpedition = false;

	UPROPERTY(BlueprintReadOnly, Category = "Run")
	FKamraExpeditionSpec Spec;

	/** QA: keep playing the story automatically across level loads ("KamraAutoplay story"). */
	UPROPERTY(BlueprintReadWrite, Category = "Run")
	bool bQAStoryAutoplay = false;

	UPROPERTY(BlueprintReadWrite, Category = "Run")
	bool bQAQuitWhenDone = false;

	/** QA: run the photo tour once the next level has loaded (KamraSetStage N 1). */
	bool bQAPhotoTourOnLoad = false;

	/** Set once any level has been opened from inside the game (title, death, lift...). A Play-In-Editor session that
	    starts straight in a gameplay level never set it, so its first player controller treats it as a fresh stay. */
	bool bStayChecked = false;

	/** Expeditions survived in this Endless Stay. */
	UPROPERTY(BlueprintReadOnly, Category = "Run")
	int32 Survived = 0;

	/** Builds a spec for an Endless/Nightmare depth (more rooms, nastier creatures as it deepens). */
	static FKamraExpeditionSpec MakeSpec(int32 Seed, int32 Depth);

	// ---- Flow (each opens a level)
	UFUNCTION(BlueprintCallable, Category = "Run") void StartStory();
	UFUNCTION(BlueprintCallable, Category = "Run") void StartNightmare();
	UFUNCTION(BlueprintCallable, Category = "Run") void StartEndless();
	UFUNCTION(BlueprintCallable, Category = "Run") void EnterChapter(int32 Chapter);
	UFUNCTION(BlueprintCallable, Category = "Run") void EnterRandomRoom();
	/** Through the bathroom door of a guest room: that room's own adventure. */
	UFUNCTION(BlueprintCallable, Category = "Run") void EnterRoomAdventure(int32 Room);
	static FName AdventureKey(int32 Room) { return FName(*FString::Printf(TEXT("Adventure_%d"), Room)); }

	/** The player walked out through the expedition's exit door. */
	UFUNCTION(BlueprintCallable, Category = "Run") void ExpeditionSurvived();

	/** The player died. Returns the level to open next. */
	UFUNCTION(BlueprintCallable, Category = "Run") FName AfterDeath();

	/** Next story chapter whose evidence is not secured yet (INDEX_NONE when all are). */
	int32 NextChapter() const;

	/** Number of story evidence pieces secured (out of seven). */
	int32 SecuredStoryEvidence() const;

private:
	void Open(FName Level);
};
