// KAMRA — the story: Daniel Mercer, the Bellwether, and the Fracture. All authored text lives here (see Docs/STORY.md).

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

/** The three people you can talk to in the hotel. None of them is what they seem. */
enum class EKamraResident : uint8
{
	Harrow,   // Mr. Harrow, the guest at the piano - the ballroom
	Arthur,   // Arthur Bell, the missing caretaker - the boiler room
	Evelyn,   // Evelyn, who Daniel believes is his late wife - the library
	Count
};

/** A readable document: a note, a record, a recording transcript. */
struct KAMRA_API FKamraDocument
{
	FName Id;
	FText Title;
	FText Body;
	/** What it says when you read it again once the Fracture is deep (stage 3+). Empty = unchanged. */
	FText Late;
	/** -1: lies somewhere in the hotel (Location). 0..5: found in that story chapter's rooms. -2: any random room.
	 *  -3: recorded by its own actor (the Memory Walk's telephone).
	 *  -4: a practical note placed at run time (the power note on the front desk); not counted towards "all found". */
	int32 Chapter = -1;
	FVector Location = FVector::ZeroVector;
};

struct KAMRA_API FKamraStory
{
	/** Number of story stages: the five nights (0 = Night 1, The Arrival ... 4 = Night 5, The Last Check-In). */
	static constexpr int32 MaxStage = 4;

	/** Fracture stage from the evidence secured: 0-1 pieces -> 0, 2-3 -> 1, 4-5 -> 2, 6 -> 3, 7 -> 4. */
	static int32 StageForEvidence(int32 Secured);
	static int32 Stage(const UObject* WorldContext);

	/** 0..1: how far the world has come apart (stage, plus a little for every death). Drives the screen effects. */
	static float Fracture(const UObject* WorldContext);

	/** The note in your pocket. It rewrites itself as the stage rises. */
	static FText Objective(int32 Stage);

	/** Daniel's employment folder: the reason he came. */
	static FText PostcardTitle();
	static FText Postcard();

	static const TArray<FKamraDocument>& Documents();
	static const FKamraDocument* FindDocument(FName Id);
	/** The text to show for a document at the given stage (the late reading from stage 3). */
	static FText DocumentText(const FKamraDocument& Doc, int32 Stage);
	static FName DiscoveryName(FName DocId);
	/** Marks a document the player has actually opened and read this stay (only these are listed in the notebook). */
	static FName ReadName(FName DocId);

	/** Evidence cards read differently the second time (stage 3+). */
	static FText EvidenceSecondReading(const FGameplayTag& Tag);

	static FText ResidentName(EKamraResident Who, int32 Stage);
	/** What they say, by stage. Topic 0 = about themselves / you, 1 = about the hotel. */
	static FText ResidentLine(EKamraResident Who, int32 Stage, int32 Topic);
	/** Interaction text once they are only porcelain (stage 4). */
	static FText ResidentGhostText(EKamraResident Who);

	/** The night manager at the desk (Dr. Voss, though you don't know it), by stage. */
	static FText AttendantGreeting(int32 Stage);

	/** Things the hotel says to you in the hub, by stage. Index wraps. */
	static FText HubWhisper(int32 Stage, int32 Index);

	/** The register's last page (stage 4): Daniel's own entry. bSecret adds the hidden second entry (ending D). */
	static FText RegisterLastPage(bool bSecret = false);

	/** The night names (title cards). */
	static FText NightTitle(int32 Stage);
	static FText NightSubtitle(int32 Stage);

	/** The guest rooms on the third floor: each one is its own adventure (Docs/STORY.md). */
	struct FRoomAdventure
	{
		int32 Room = 0;
		FText Title;
		FText Teaser;
		uint8 Creature = 0;   // EKamraCreatureKind
	};
	static const TArray<FRoomAdventure>& RoomAdventures();
	static const FRoomAdventure* FindRoomAdventure(int32 Room);

	/** True once every document has been found (the secret ending). */
	static bool AllDocumentsFound(const UObject* WorldContext);
};
