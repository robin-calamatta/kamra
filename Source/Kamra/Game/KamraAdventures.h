// KAMRA — the guest-room nightmares. Every open room on the third floor is somebody's worst night, kept by the
// hotel: whose it was, what it looks like, the three seals you must break to get out, and the story it tells you
// (three voiced fragments, one per seal). All the authored text for the rooms lives here (namespace KamraAdventure).
//
// The Bellwether's history, as the rooms tell it: every December the fourteenth, the building keeps someone.
//   1955 - the Winter Ball. The bell captain, Silas Orme, locks the guests in "for their safety" during the storm.
//          Forty-one guests, three children, Mrs. Harrow, Mrs. Kell, Frank Ashby. Written up as "the boiler fire".
//   1976 - not here: the old house in the valley. Danny Mercer, twelve, bolts his sister in the storage room.
//   1977 - Dr. Elias Voss buys the closed hotel and opens Ward C: patients "with a worst thing worth reliving".
//   1999 - Patient 014 is given a lighter.

#pragma once

#include "CoreMinimal.h"

enum class EKamraRoomTheme : uint8;

enum class EKamraSealKind : uint8
{
	Code,      // a three-wheel lock; the numbers are written in blood somewhere in the rooms
	Portrait,  // the portraits watch you; one has stopped. Touch that one.
	Offering,  // three things of theirs, scattered; give them back
	Candles,   // four candles in four rooms; light them in the order written on the wall
	Signature  // the room's own puzzle (see EKamraRiddle)
};

/** Each room's own puzzle, the one no other room has. */
enum class EKamraRiddle : uint8
{
	None,
	Decoys,          // find the right ones among many (suitcases, cloches, dresses, beds, bills, hiding children)
	Dig,             // follow the footprints to the right snow drift
	Melody,          // play the last waltz on the gramophone
	Knock            // listen to the knocking, and knock it back
};

struct KAMRA_API FKamraAdventureDef
{
	int32 Room = 0;
	/** Whose night this is: "Agnes Kell - Room 313 - 14 December 1955". */
	FText Owner;
	/** Spoken when you arrive (voiced: VO_KamraAdventure_<Room>Intro). */
	FText Intro;
	/** Shown when the last seal breaks and the key is yours (voiced). */
	FText Escape;

	TArray<EKamraSealKind> Seals;

	FText CodeLock;      // "the drain valve"
	FText CodeIntro;     // shown on the lock
	FText CodeClue;      // blood on a wall elsewhere; {0} = the three numbers
	FText PortraitName;  // "a portrait of a woman in a bathing cap"
	FText TokenName;     // "one of Agnes's rings"
	FText AltarName;     // "the soap dish"
	FText AltarIntro;
	FName AltarMesh;
	// ---- The room's own puzzle
	EKamraRiddle Riddle = EKamraRiddle::None;
	FText RiddleObjective;     // "find the three suitcases tagged D.M."
	FText RiddleClue;          // written on a wall (may be empty)
	FText RiddlePrompt;        // "Open the suitcase tagged {0}"
	FText RiddleRight;
	FText RiddleWrong;         // "{0}" = the label
	TArray<FText> RightLabels;
	TArray<FText> WrongLabels;
	FName RiddleMesh;
	int32 RiddleNeeded = 1;
	/** The code is only visible in the camera flash (323); the closed-eyed portrait is only in mirrors (326). */
	bool bCodeInFlashOnly = false;
	bool bPortraitInMirrorOnly = false;

	/** Writing that appears on the walls while you are not looking. */
	TArray<FText> Writings;

	/** The three fragments of the story: document ids Frag<Room>_1..3 (Chapter 200 + Room). */
	FName Fragment(int32 Index) const { return FName(*FString::Printf(TEXT("Frag%d_%d"), Room, Index + 1)); }

	// ---- The look
	FName FloorMat, WallMat, CeilMat;
	FLinearColor Light = FLinearColor(1.0f, 0.7f, 0.42f);
	float LightScale = 0.6f;
	TArray<EKamraRoomTheme> Themes;
	int32 Portraits = 4;
	FName PortraitSkin = TEXT("MI_Skin_Human");
	FName FigureMesh;     // the things that stand in the rooms and turn to watch you
	int32 Figures = 0;
	bool bBleeding = false;
	bool bUpsideDown = false;
	bool bSnow = false;
	bool bFlash = false;
	bool bBreathing = false;
	bool bMirrors = false;
	bool bToys = false;
	bool bLuggage = false;
	FName Ambience;
	FName Speaker;        // for the voice script
};

struct KAMRA_API FKamraAdventures
{
	static const TArray<FKamraAdventureDef>& All();
	static const FKamraAdventureDef* Find(int32 Room);

	/** The fragments as documents (appended to FKamraStory::Documents). */
	struct FFragment { FName Id; FText Title; FText Body; int32 Room; };
	static const TArray<FFragment>& Fragments();

	/** The candle companions: the thing each candle stands beside. Mesh, "the music box", "MUSIC BOX". */
	struct FCandleMark { FName Mesh; FText Name; FText Upper; };
	static const TArray<FCandleMark>& CandleMarks();

	static FText SealName(EKamraSealKind Kind);
};
