// KAMRA — the rest of Hotel Kamra around the lobby: public rooms, service wing and the long guest corridor.

#include "World/KamraHotelWings.h"

#include "AI/KamraWaypointGraph.h"
#include "Components/LightComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Gameplay/KamraEventActors.h"
#include "Interaction/KamraDoor.h"
#include "World/KamraRuntimeBuilder.h"
#include "Gameplay/KamraSnowfall.h"
#include "Gameplay/KamraStoryActors.h"
#include "Gameplay/KamraLiftCar.h"
#include "Gameplay/KamraPuzzles.h"

#define LOCTEXT_NAMESPACE "Kamra"

namespace KamraWings
{
	enum class ESide : uint8 { N, S, E, W };

	struct FRoomDef
	{
		const TCHAR* Name;
		FVector2D Min;
		FVector2D Max;
		float Height;
		const TCHAR* Floor;
		const TCHAR* Walls;
		const TCHAR* Ceiling;
	};

	/** An opening between room A and room B (B = -1: a space built by the slice, e.g. the lobby). */
	struct FLink
	{
		int32 A;
		int32 B;
		ESide SideOfA;
		float At;
		float Width;
		float Height;
		bool bDoor;
		bool bLocked;
	};

	const FLinearColor Tungsten(1.0f, 0.70f, 0.42f);
	const FLinearColor Cold(0.55f, 0.68f, 1.0f);
	const FLinearColor Ember(1.0f, 0.45f, 0.2f);

	ESide Opposite(ESide Side)
	{
		switch (Side)
		{
		case ESide::N: return ESide::S;
		case ESide::S: return ESide::N;
		case ESide::E: return ESide::W;
		default: return ESide::E;
		}
	}

	/** Boundary coordinate of a room side (Y for N/S, X for E/W). */
	float Boundary(const FRoomDef& Room, ESide Side)
	{
		switch (Side)
		{
		case ESide::N: return Room.Max.Y;
		case ESide::S: return Room.Min.Y;
		case ESide::E: return Room.Max.X;
		default: return Room.Min.X;
		}
	}

	FVector DoorwayPoint(const FRoomDef& Room, ESide Side, float At)
	{
		const float B = Boundary(Room, Side);
		return (Side == ESide::N || Side == ESide::S) ? FVector(At, B, 0.0f) : FVector(B, At, 0.0f);
	}
}

using namespace KamraWings;

FKamraHotelWingResult BuildHotelWings(const FKamraRuntimeBuilder& B, FKamraWaypointGraph& Graph, const FKamraHotelWingLinks& Links)
{
	FKamraHotelWingResult Result;
	const FKamraRuntimeKit& K = *B.Kit;

	enum ERoom : int32 { GrandHall, Ballroom, Bar, Games, Dining, Kitchen, Service, Laundry, Boiler, WestGallery, Library, Study, GuestCorridor, Suite316, Linen321, GlassWalk, WinterGarden, EastWing, RoomCount };

	const FRoomDef Rooms[RoomCount] = {
		{ TEXT("GrandHall"),     FVector2D(600, -500),    FVector2D(1500, 500),   500.0f, TEXT("MI_Marble_Cream"),    TEXT("MI_Wallpaper_Cream"), TEXT("MI_Plaster_Cream") },
		{ TEXT("Ballroom"),      FVector2D(1500, -1000),  FVector2D(3500, 1000),  700.0f, TEXT("MI_Wood_Walnut"),     TEXT("MI_Paint_Cream"),     TEXT("MI_Plaster_Cream") },
		{ TEXT("AlpineBar"),     FVector2D(1500, 1000),   FVector2D(2500, 1800),  400.0f, TEXT("MI_Carpet_Plain"),    TEXT("MI_Velvet_Burgundy"), TEXT("MI_Wood_WalnutDark") },
		{ TEXT("GamesRoom"),     FVector2D(600, 500),     FVector2D(1500, 1300),  400.0f, TEXT("MI_Carpet_Plain"),    TEXT("MI_Wallpaper_Cream"), TEXT("MI_Plaster_Cream") },
		{ TEXT("DiningRoom"),    FVector2D(1500, -1800),  FVector2D(2900, -1000), 450.0f, TEXT("MI_Marble_Cream"),    TEXT("MI_Wallpaper_Cream"), TEXT("MI_Plaster_Cream") },
		{ TEXT("Kitchen"),       FVector2D(2900, -1800),  FVector2D(3900, -1000), 400.0f, TEXT("MI_Plastic_Ivory"),   TEXT("MI_Paint_Cream"),     TEXT("MI_Paint_Cream") },
		{ TEXT("Service"),       FVector2D(3500, -1000),  FVector2D(4300, 1000),  300.0f, TEXT("MI_Wood_WalnutDark"), TEXT("MI_Paint_Ochre"),     TEXT("MI_Plaster_Cream") },
		{ TEXT("Laundry"),       FVector2D(4300, -1000),  FVector2D(5300, 0),     300.0f, TEXT("MI_Plastic_Ivory"),   TEXT("MI_Paint_Cream"),     TEXT("MI_Plaster_Cream") },
		{ TEXT("BoilerRoom"),    FVector2D(4300, 0),      FVector2D(5300, 1000),  350.0f, TEXT("MI_Rubber_Black"),    TEXT("MI_Paint_Ochre"),     TEXT("MI_Wood_WalnutDark") },
		{ TEXT("WestGallery"),   FVector2D(-1500, -700),  FVector2D(-600, -100),  400.0f, TEXT("MI_Carpet_Plain"),    TEXT("MI_Wallpaper_Cream"), TEXT("MI_Plaster_Cream") },
		{ TEXT("Library"),       FVector2D(-2900, -1300), FVector2D(-1500, 300),  550.0f, TEXT("MI_Carpet_Plain"),    TEXT("MI_Wood_Walnut"),     TEXT("MI_Wood_WalnutDark") },
		{ TEXT("Study"),         FVector2D(-1500, -100),  FVector2D(-600, 500),   350.0f, TEXT("MI_Carpet_Plain"),    TEXT("MI_Wood_Walnut"),     TEXT("MI_Plaster_Cream") },
		{ TEXT("GuestCorridor"), FVector2D(-150, 2500),   FVector2D(4000, 2800),  300.0f, TEXT("MI_Wood_WalnutDark"), TEXT("MI_Wallpaper_Cream"), TEXT("MI_Plaster_Cream") },
		{ TEXT("Suite316"),      FVector2D(1100, 2800),   FVector2D(1900, 3600),  280.0f, TEXT("MI_Carpet_Plain"),    TEXT("MI_Wallpaper_Cream"), TEXT("MI_Plaster_Cream") },
		{ TEXT("Linen321"),      FVector2D(3100, 2800),   FVector2D(3500, 3400),  280.0f, TEXT("MI_Wood_WalnutDark"), TEXT("MI_Paint_Cream"),     TEXT("MI_Plaster_Cream") },
		{ TEXT("GlassWalk"),     FVector2D(950, -2000),   FVector2D(1150, -500),  320.0f, TEXT("MI_Marble_Cream"),    TEXT("MI_Glass_Night"),     TEXT("MI_Glass_Night") },
		{ TEXT("WinterGarden"),  FVector2D(100, -3600),   FVector2D(2300, -2000), 900.0f, TEXT("MI_Plaster_Cream"),   TEXT("MI_Glass_Night"),     TEXT("MI_Glass_Night") },
		{ TEXT("EastWing"),      FVector2D(5300, 330),    FVector2D(7500, 670),   300.0f, TEXT("MI_Rubber_Black"),    TEXT("MI_Plastic_Black"),   TEXT("MI_Rubber_Black") },
	};

	TArray<FLink> Connections = {
		{ GrandHall, -1, ESide::W, 0.0f, 300.0f, 300.0f, false, false },        // lobby (east arch)
		{ GrandHall, Ballroom, ESide::E, 0.0f, 400.0f, 350.0f, false, false },
		{ GrandHall, Games, ESide::N, 1050.0f, 110.0f, 226.0f, true, false },
		{ Ballroom, Bar, ESide::N, 2000.0f, 200.0f, 260.0f, false, false },
		{ Ballroom, Dining, ESide::S, 2000.0f, 160.0f, 260.0f, false, false },
		{ Ballroom, Kitchen, ESide::S, 3200.0f, 110.0f, 226.0f, true, false },
		{ Ballroom, Service, ESide::E, 600.0f, 110.0f, 226.0f, true, false },
		{ Dining, Kitchen, ESide::E, -1400.0f, 110.0f, 226.0f, true, false },
		{ Service, Laundry, ESide::E, -500.0f, 110.0f, 226.0f, true, false },
		{ Service, Boiler, ESide::E, 500.0f, 110.0f, 226.0f, true, false },
		{ WestGallery, -1, ESide::E, -380.0f, 110.0f, 226.0f, true, false },    // lobby (west door)
		{ WestGallery, Library, ESide::W, -400.0f, 200.0f, 260.0f, false, false },
		{ WestGallery, Study, ESide::N, -1050.0f, 110.0f, 226.0f, true, false },
		{ GuestCorridor, -1, ESide::S, 0.0f, 280.0f, 280.0f, false, false },    // the 3rd-floor corridor's end
		{ GuestCorridor, Suite316, ESide::N, 1500.0f, 110.0f, 226.0f, true, false },
		{ GuestCorridor, Linen321, ESide::N, 3300.0f, 110.0f, 226.0f, true, false },
		{ GrandHall, GlassWalk, ESide::S, 1050.0f, 110.0f, 226.0f, true, false },
		{ GlassWalk, WinterGarden, ESide::S, 1050.0f, 160.0f, 280.0f, false, false },
		{ Boiler, EastWing, ESide::E, 500.0f, 110.0f, 226.0f, false, false },             // the door you were told not to open
		{ GuestCorridor, -1, ESide::E, 2650.0f, 140.0f, 230.0f, false, false },          // lift shaft, third floor
		{ Ballroom, -1, ESide::N, 3325.0f, 110.0f, 526.0f, false, false },               // the musicians' gallery, off the balcony
		{ GrandHall, -1, ESide::S, 1350.0f, 140.0f, 230.0f, false, false },              // lift shaft, ground floor
	};
	// Guest doors along the long corridor: locked, with nothing (yet) behind them. These become expedition doors.
	const float NorthDoors[] = { 500.0f, 900.0f, 2100.0f, 2500.0f, 2900.0f, 3700.0f };
	const float SouthDoors[] = { 700.0f, 1100.0f, 1500.0f, 1900.0f, 2300.0f, 2700.0f, 3100.0f, 3500.0f };
	for (const float X : NorthDoors) { Connections.Add({ GuestCorridor, -2, ESide::N, X, 110.0f, 226.0f, true, true }); }
	for (const float X : SouthDoors) { Connections.Add({ GuestCorridor, -2, ESide::S, X, 110.0f, 226.0f, true, true }); }

	// ---------------------------------------------------------------- Shell: floors, ceilings, walls with openings
	for (int32 Index = 0; Index < RoomCount; ++Index)
	{
		const FRoomDef& R = Rooms[Index];
		UMaterialInterface* Walls = K.Mat(R.Walls);
		B.FloorAndCeiling(R.Min, R.Max, R.Height, K.Mat(R.Floor), K.Mat(R.Ceiling));

		TMap<ESide, TArray<FKamraRuntimeBuilder::FGap>> Gaps;
		for (const FLink& L : Connections)
		{
			if (L.A == Index)
			{
				Gaps.FindOrAdd(L.SideOfA).Add({ L.At, L.Width, L.Height });
			}
			else if (L.B == Index)
			{
				Gaps.FindOrAdd(Opposite(L.SideOfA)).Add({ L.At, L.Width, L.Height });
			}
		}
		const float Half = FKamraRuntimeBuilder::WallThickness * 0.5f;
		B.Wall(false, R.Min.Y + Half, R.Min.X, R.Max.X, R.Height, Gaps.FindRef(ESide::S), Walls);
		B.Wall(false, R.Max.Y - Half, R.Min.X, R.Max.X, R.Height, Gaps.FindRef(ESide::N), Walls);
		B.Wall(true, R.Min.X + Half, R.Min.Y, R.Max.Y, R.Height, Gaps.FindRef(ESide::W), Walls);
		B.Wall(true, R.Max.X - Half, R.Min.Y, R.Max.Y, R.Height, Gaps.FindRef(ESide::E), Walls);
	}

	// ---------------------------------------------------------------- Doors
	int32 RoomNumber = 313;
	for (const FLink& L : Connections)
	{
		if (!L.bDoor)
		{
			continue;
		}
		const FRoomDef& R = Rooms[L.A];
		const bool bAlongY = L.SideOfA == ESide::E || L.SideOfA == ESide::W;
		AKamraDoor* Door = B.Door(bAlongY, Boundary(R, L.SideOfA), L.At);
		if (!Door)
		{
			continue;
		}
		if (L.bLocked)
		{
			if (RoomNumber == 316 || RoomNumber == 321)
			{
				++RoomNumber; // 316 is the suite and 321 the linen room
			}
			// Every guest room is a real room now. Only the two story rooms keep their doors locked: their keys are at the desk.
			const bool bStoryRoom = RoomNumber == 317 || RoomNumber == 319;
			Door->bLocked = bStoryRoom;
			Door->LockedMessage = FText::FromString(RoomNumber == 319
				? TEXT("Locked. Inside, a telephone is ringing. The key is at the front desk.")
				: TEXT("Locked. The key is at the front desk."));
			if (!bStoryRoom)
			{
				const bool bNorth = L.SideOfA == ESide::N;
				const float Y0 = bNorth ? 2800.0f : 2100.0f, Y1 = bNorth ? 3200.0f : 2500.0f;
				const float X0 = L.At - 190.0f, X1 = L.At + 190.0f;
				const float Back = bNorth ? Y1 : Y0, Face = bNorth ? -90.0f : 90.0f;   // furniture faces into the room
				const float In = bNorth ? -1.0f : 1.0f;                                // from the back wall towards the door
				UMaterialInterface* Paper = K.Mat(RoomNumber % 2 ? TEXT("MI_Wallpaper_Cream") : TEXT("MI_Paint_Ochre"));
				B.FloorAndCeiling(FVector2D(X0, Y0), FVector2D(X1, Y1), 280.0f, K.Mat(TEXT("MI_Carpet_Plain")), K.Mat(TEXT("MI_Plaster_Cream")));
				B.Wall(true, X0, Y0, Y1, 280.0f, {}, Paper);
				B.Wall(true, X1, Y0, Y1, 280.0f, {}, Paper);
				B.Wall(false, Back, X0, X1, 280.0f, {}, Paper);
				const float BackFace = Back + In * 20.0f;
				const int32 Kind = RoomNumber % 4;
				B.BedHide(FVector(L.At - 60.0f, BackFace, 0), Face, Kind == 1);
				B.Prop(K.Mesh(TEXT("SM_Nightstand")), FVector(L.At + 95.0f, BackFace, 0), Face);
				if (Kind == 0) { B.Prop(K.Mesh(TEXT("SM_Suitcase_Old")), FVector(L.At + 120.0f, Back + In * 300.0f, 0), Face + 20.0f, true); }
				if (Kind == 2) { B.Prop(K.Mesh(TEXT("SM_Chair_Desk")), FVector(L.At + 110.0f, Back + In * 250.0f, 0), Face + 80.0f, true); }
				if (Kind == 3) { B.Prop(K.Mesh(TEXT("SM_PictureFrame")), FVector(X0 + 25.0f, Back + In * 200.0f, 2), 90.0f, true); } // fallen off the wall
				// The bathroom door, on the side wall near the back: each room's own adventure is through it.
				PropOr(TEXT("SM_Door_Leaf"), FVector(X1 - 20.0f, Back + In * 110.0f, 0), 180.0f, false, FVector(6, 100, 220), TEXT("MI_Wood_WalnutDark"));
				if (AKamraRoomPassage* Passage = B.World->SpawnActor<AKamraRoomPassage>(FVector(X1 - 45.0f, Back + In * 110.0f, 110), FRotator::ZeroRotator))
				{
					Passage->Room = RoomNumber;
				}
				if (Kind != 1)
				{
					B.Light(FVector(L.At + 95.0f, BackFace + In * 20.0f, 90.0f), 4.0f, FLinearColor(1.0f, 0.70f, 0.42f), 380.0f);   // the bedside lamp
				}
			}
			Result.GuestDoors.Add(RoomNumber, Door);
			// Brass plaque beside the door, on the corridor side.
			if (UStaticMesh* Plaque = K.Mesh(TEXT("SM_RoomNumberPlaque_Blank")))
			{
				const bool bNorth = L.SideOfA == ESide::N;
				const float WallFace = Boundary(R, L.SideOfA) + (bNorth ? -20.0f : 20.0f);
				B.Prop(Plaque, FVector(L.At + 85.0f, WallFace, 150.0f), bNorth ? -90.0f : 90.0f);
			}
			++RoomNumber;
		}
		else if (L.B == Suite316)
		{
			Result.GuestDoors.Add(316, Door);
		}
	}

	// ---------------------------------------------------------------- Dressing helpers
	auto PropOr = [&](const TCHAR* MeshName, const FVector& Anchor, float Facing, bool bCentred, const FVector& FallbackSize, const TCHAR* FallbackMat)
	{
		if (UStaticMesh* Mesh = K.Mesh(MeshName))
		{
			return B.Prop(Mesh, Anchor, Facing, bCentred);
		}
		// Fallback: a box sitting on Anchor (centred) or against the wall behind Anchor.
		const FVector Out = FRotator(0, Facing, 0).Vector();
		const FVector Centre = Anchor + (bCentred ? FVector::ZeroVector : Out * FallbackSize.X * 0.5f) + FVector(0, 0, FallbackSize.Z * 0.5f);
		return B.Box(Centre, FallbackSize, K.Mat(FallbackMat), FRotator(0, Facing, 0));
	};
	auto Lamp = [&](const FVector& At, float Candelas, const FLinearColor& Color, float Radius, bool bFlicker)
	{
		APointLight* Light = B.Light(At, Candelas, Color, Radius);
		if (Light && bFlicker)
		{
			Result.FlickerLights.Add(Light);
		}
		return Light;
	};
	auto Sconce = [&](const FVector& WallPoint, float Facing, float Candelas)
	{
		B.Prop(K.Mesh(TEXT("SM_WallSconce")), WallPoint, Facing);
		const FVector Out = FRotator(0, Facing, 0).Vector();
		Lamp(WallPoint + Out * 32.0f + FVector(0, 0, 8.0f), Candelas, Tungsten, 420.0f, true);
	};
	auto Chandelier = [&](const FVector2D& At, float CeilingZ, bool bLarge, float Candelas)
	{
		UStaticMesh* Mesh = K.Mesh(bLarge ? TEXT("SM_Chandelier_Large") : TEXT("SM_Chandelier"));
		if (!Mesh)
		{
			Mesh = K.Mesh(TEXT("SM_Chandelier"));
		}
		const float Drop = Mesh ? Mesh->GetBoundingBox().GetSize().Z : 100.0f;
		B.Prop(Mesh, FVector(At.X, At.Y, CeilingZ - Drop), 90.0f, true);
		Lamp(FVector(At.X, At.Y, CeilingZ - Drop * 0.6f), Candelas, Tungsten, bLarge ? 1700.0f : 1100.0f, false);
	};

	// ---------------------------------------------------------------- Grand Hall
	Chandelier(FVector2D(1050, 0), 500.0f, true, 90.0f);
	for (const FVector2D& C : { FVector2D(800, -300), FVector2D(800, 300), FVector2D(1300, -300), FVector2D(1300, 300) })
	{
		B.Prop(K.Mesh(TEXT("SM_Column_Round")), FVector(C.X, C.Y, 0), 90.0f, true, FVector(1.0f, 1.0f, 500.0f / 300.0f));
	}
	PropOr(TEXT("SM_Rug_Oval"), FVector(1050, 0, 1), 0.0f, true, FVector(400, 260, 1), TEXT("MI_Carpet_Plain"));
	B.Prop(K.Mesh(TEXT("SM_Armchair")), FVector(780, -480, 0), 90.0f);
	Result.EvidenceBoardSpot = FVector(800, 480, 120);
	Lamp(FVector(700, 0, 260), 20.0f, Tungsten, 500.0f, true);

	// ---------------------------------------------------------------- Ballroom
	Chandelier(FVector2D(2100, 0), 700.0f, true, 70.0f);
	Chandelier(FVector2D(2900, 0), 700.0f, true, 45.0f);
	PropOr(TEXT("SM_BallroomStage"), FVector(3490, 0, 0), 180.0f, false, FVector(300, 600, 60), TEXT("MI_Wood_WalnutDark"));
	PropOr(TEXT("SM_PianoUpright"), FVector(2650, -985, 0), 90.0f, false, FVector(60, 150, 130), TEXT("MI_Wood_WalnutDark")); // clear of the kitchen door (x 3200)

	// The grand stair climbs the ballroom's north wall to a balcony (mezzanine closed for the season).
	PropOr(TEXT("SM_GrandStair_Flight"), FVector(3150, 835, 0), 180.0f, false, FVector(758, 300, 300), TEXT("MI_Wood_WalnutDark"));
	B.Box(FVector(3325, 835, 150), FVector(350, 300, 300), K.Mat(TEXT("MI_Wood_WalnutDark")));   // the balcony, at the top step
	B.Box(FVector(3325, 835, 301), FVector(350, 300, 2), K.Mat(TEXT("MI_Carpet_Plain")));
	if (UStaticMesh* Rail = K.Mesh(TEXT("SM_Balustrade_2m")))
	{
		B.Prop(Rail, FVector(3325, 688, 300), -90.0f, false, FVector(1.75f, 1.0f, 1.0f));   // along the balcony's open edge
	}
	// Through the opening: the musicians' gallery, over the ballroom (where the waltz comes from).
	{
		UMaterialInterface* Panel = K.Mat(TEXT("MI_Wood_WalnutDark"));
		B.Box(FVector(3325, 1250, 145), FVector(230, 500, 290), Panel);                       // solid under the gallery floor
		B.Box(FVector(3325, 1250, 295), FVector(230, 500, 10), K.Mat(TEXT("MI_Carpet_Plain")));
		B.Box(FVector(3205, 1250, 430), FVector(20, 520, 260), Panel);
		B.Box(FVector(3445, 1250, 430), FVector(20, 520, 260), Panel);
		B.Box(FVector(3325, 1510, 430), FVector(260, 20, 260), Panel);
		B.Box(FVector(3325, 1250, 570), FVector(260, 520, 20), K.Mat(TEXT("MI_Plaster_Cream")));
		for (const float Y : { 1150.0f, 1300.0f, 1420.0f })
		{
			PropOr(TEXT("SM_BallroomChair"), FVector(3260, Y, 300), 0.0f, true, FVector(45, 45, 90), TEXT("MI_Velvet_Burgundy"));
		}
		PropOr(TEXT("SM_SideTable_Round"), FVector(3380, 1350, 300), 180.0f, true, FVector(50, 50, 60), TEXT("MI_Wood_Walnut"));
		Lamp(FVector(3325, 1300, 520), 3.0f, Tungsten, 420.0f, true);
	}
	Lamp(FVector(3325, 835, 520), 6.0f, Tungsten, 450.0f, false);
	for (const float X : { 1900.0f, 2300.0f, 2700.0f })
	{
		for (const float Y : { -600.0f, -200.0f, 200.0f, 600.0f })
		{
			if (Y > 500.0f && X > 2100.0f)
			{
				continue; // the stair
			}
			if (UStaticMesh* Table = K.Mesh(TEXT("SM_BallroomTable_Round")))
			{
				B.Prop(Table, FVector(X, Y, 0), 0.0f, true);
			}
			else
			{
				B.Box(FVector(X, Y, 37), FVector(140, 140, 74), K.Mat(TEXT("MI_Linen_Ivory")));
			}
			for (int32 Seat = 0; Seat < 4; ++Seat)
			{
				const float Yaw = Seat * 90.0f;
				const FVector Dir = FRotator(0, Yaw, 0).Vector();
				PropOr(TEXT("SM_BallroomChair"), FVector(X, Y, 0) + Dir * 105.0f, Yaw + 180.0f, true, FVector(45, 45, 90), TEXT("MI_Velvet_Burgundy"));
			}
		}
	}
	for (const float X : { 1800.0f, 2400.0f, 3000.0f })
	{
		if (X < 2200.0f) { PropOr(TEXT("SM_Curtain_Tall"), FVector(X, 990, 0), -90.0f, false, FVector(20, 200, 300), TEXT("MI_Velvet_Burgundy")); } // the stair runs along the rest
		PropOr(TEXT("SM_Curtain_Tall"), FVector(X, -990, 0), 90.0f, false, FVector(20, 200, 300), TEXT("MI_Velvet_Burgundy"));
	}
	Lamp(FVector(3300, 0, 300), 18.0f, Tungsten, 700.0f, true); // stage light
	B.Ambient(K.Sound(TEXT("SFX_Amb_Ballroom_Loop")) ? K.Sound(TEXT("SFX_Amb_Ballroom_Loop")) : K.Sound(TEXT("SFX_RoomTone_Lobby_Loop")), FVector(2500, 0, 300), 900.0f, 400.0f, 0.8f, false);
	Result.KnockLocations.Add(FVector(3400, 0, 150));

	// ---------------------------------------------------------------- Alpine Bar
	PropOr(TEXT("SM_BarBackShelf"), FVector(2000, 1780, 0), -90.0f, false, FVector(40, 400, 220), TEXT("MI_Wood_WalnutDark"));
	PropOr(TEXT("SM_BarCounter_4m"), FVector(2000, 1640, 0), -90.0f, false, FVector(60, 400, 110), TEXT("MI_Wood_Walnut"));
	for (float X = 1700.0f; X <= 2300.0f; X += 150.0f)
	{
		PropOr(TEXT("SM_BarStool"), FVector(X, 1530, 0), 90.0f, true, FVector(40, 40, 75), TEXT("MI_Velvet_Burgundy"));
	}
	B.Prop(K.Mesh(TEXT("SM_Armchair")), FVector(1520, 1150, 0), 0.0f);
	B.Prop(K.Mesh(TEXT("SM_Armchair")), FVector(1520, 1350, 0), 0.0f);
	Lamp(FVector(2000, 1550, 300), 28.0f, Tungsten, 700.0f, true);
	Lamp(FVector(1650, 1250, 220), 12.0f, Tungsten, 450.0f, false);

	// ---------------------------------------------------------------- Games Room
	PropOr(TEXT("SM_BilliardTable"), FVector(1050, 900, 0), 0.0f, true, FVector(260, 150, 80), TEXT("MI_Fabric_ForestGreen"));
	PropOr(TEXT("SM_CardTable"), FVector(780, 1150, 0), 0.0f, true, FVector(90, 90, 74), TEXT("MI_Fabric_ForestGreen"));
	PropOr(TEXT("SM_ReadingChair_Wingback"), FVector(1480, 1150, 0), 180.0f, false, FVector(80, 80, 110), TEXT("MI_Fabric_Mustard"));
	Lamp(FVector(1050, 900, 250), 30.0f, Tungsten, 500.0f, false);

	// ---------------------------------------------------------------- Dining Room
	Chandelier(FVector2D(2200, -1400), 450.0f, false, 40.0f);
	for (const float X : { 1900.0f, 2500.0f })
	{
		PropOr(TEXT("SM_DiningTable_Long"), FVector(X, -1400, 0), 0.0f, true, FVector(400, 110, 76), TEXT("MI_Linen_Ivory"));
		for (int32 Seat = 0; Seat < 4; ++Seat)
		{
			const float SX = X - 150.0f + Seat * 100.0f;
			PropOr(TEXT("SM_DiningChair"), FVector(SX, -1490, 0), 90.0f, true, FVector(45, 45, 100), TEXT("MI_Wood_Walnut"));
			PropOr(TEXT("SM_DiningChair"), FVector(SX, -1310, 0), -90.0f, true, FVector(45, 45, 100), TEXT("MI_Wood_Walnut"));
		}
	}

	// ---------------------------------------------------------------- Kitchen
	PropOr(TEXT("SM_KitchenRange"), FVector(3200, -1790, 0), 90.0f, false, FVector(80, 200, 95), TEXT("MI_Plastic_Black"));
	PropOr(TEXT("SM_KitchenRange"), FVector(3600, -1790, 0), 90.0f, false, FVector(80, 200, 95), TEXT("MI_Plastic_Black"));
	PropOr(TEXT("SM_KitchenIsland"), FVector(3400, -1400, 0), 0.0f, true, FVector(250, 110, 92), TEXT("MI_Plastic_Ivory"));
	PropOr(TEXT("SM_KitchenCounter_2m"), FVector(3890, -1450, 0), 180.0f, false, FVector(65, 200, 92), TEXT("MI_Plastic_Ivory"));
	PropOr(TEXT("SM_WalkInFridgeDoor"), FVector(3890, -1150, 0), 180.0f, false, FVector(20, 110, 220), TEXT("MI_Plastic_Ivory"));
	PropOr(TEXT("SM_Sink_Steel"), FVector(2910, -1650, 0), 0.0f, false, FVector(65, 120, 92), TEXT("MI_Plastic_Ivory"));
	if (UStaticMesh* Rack = K.Mesh(TEXT("SM_PotRack")))
	{
		B.Prop(Rack, FVector(3400, -1400, 220), 0.0f, true);
	}
	Lamp(FVector(3400, -1400, 330), 26.0f, Cold, 700.0f, true);
	Result.KnockLocations.Add(FVector(3850, -1150, 150));

	// ---------------------------------------------------------------- Service, Laundry, Boiler
	for (const float Y : { -250.0f, 0.0f, 250.0f })
	{
		PropOr(TEXT("SM_Locker_Staff"), FVector(4290, Y, 0), 180.0f, false, FVector(50, 60, 190), TEXT("MI_Paint_Teal"));
	}
	PropOr(TEXT("SM_LinenCart"), FVector(3800, -700, 0), 30.0f, true, FVector(120, 60, 100), TEXT("MI_Linen_Ivory"));
	Lamp(FVector(3900, 0, 260), 10.0f, Tungsten, 700.0f, true);
	for (const float X : { 4550.0f, 4850.0f, 5150.0f })
	{
		PropOr(TEXT("SM_WashingMachine_Industrial"), FVector(X, -990, 0), 90.0f, false, FVector(100, 110, 130), TEXT("MI_Plastic_Ivory"));
	}
	PropOr(TEXT("SM_Ironing_Press"), FVector(4800, -300, 0), 0.0f, true, FVector(150, 70, 100), TEXT("MI_Plastic_Ivory"));
	PropOr(TEXT("SM_LinenShelf"), FVector(5290, -500, 0), 180.0f, false, FVector(50, 150, 220), TEXT("MI_Wood_Walnut"));
	Lamp(FVector(4800, -500, 260), 16.0f, Cold, 650.0f, true);
	PropOr(TEXT("SM_Boiler"), FVector(4850, 550, 0), 0.0f, true, FVector(260, 180, 260), TEXT("MI_Plastic_Black"));
	for (const float X : { 4300.0f, 4700.0f })
	{
		PropOr(TEXT("SM_PipeRun_4m"), FVector(X + 200.0f, 990, 260), -90.0f, false, FVector(20, 400, 20), TEXT("MI_Brass"));
	}
	Lamp(FVector(4850, 300, 80), 22.0f, Ember, 800.0f, false); // the firebox glow
	B.Ambient(K.Sound(TEXT("SFX_Amb_Boiler_Loop")) ? K.Sound(TEXT("SFX_Amb_Boiler_Loop")) : K.Sound(TEXT("SFX_RoomTone_Corridor_Loop")), FVector(4850, 500, 150), 400.0f, 600.0f, 0.9f, true);
	Result.KnockLocations.Add(FVector(5200, 900, 150));

	// ---------------------------------------------------------------- West Gallery, Library, Study
	Sconce(FVector(-1050, -690, 180), 90.0f, 14.0f);
	B.Prop(K.Mesh(TEXT("SM_PictureFrame")), FVector(-1300, -110, 150), -90.0f);
	B.Prop(K.Mesh(TEXT("SM_PictureFrame")), FVector(-800, -690, 150), 90.0f);

	// Library: shelves all round (skipping the arch), a stone fireplace, wingbacks.
	for (float Y = -1200.0f; Y <= 200.0f; Y += 105.0f)
	{
		if (FMath::Abs(Y - (-500.0f)) > 160.0f) // fireplace span on the west wall
		{
			PropOr(TEXT("SM_Bookshelf_Tall"), FVector(-2890, Y, 0), 0.0f, false, FVector(35, 100, 240), TEXT("MI_Wood_WalnutDark"));
		}
		if (FMath::Abs(Y - (-400.0f)) > 160.0f) // arch on the east wall
		{
			PropOr(TEXT("SM_Bookshelf_Tall"), FVector(-1510, Y, 0), 180.0f, false, FVector(35, 100, 240), TEXT("MI_Wood_WalnutDark"));
		}
	}
	for (float X = -2750.0f; X <= -1650.0f; X += 105.0f)
	{
		PropOr(TEXT("SM_Bookshelf_Tall"), FVector(X, -1290, 0), 90.0f, false, FVector(35, 100, 240), TEXT("MI_Wood_WalnutDark"));
		PropOr(TEXT("SM_Bookshelf_Tall"), FVector(X, 290, 0), -90.0f, false, FVector(35, 100, 240), TEXT("MI_Wood_WalnutDark"));
	}
	PropOr(TEXT("SM_Fireplace_Stone"), FVector(-2890, -500, 0), 0.0f, false, FVector(60, 240, 160), TEXT("MI_Marble_Cream"));
	PropOr(TEXT("SM_ReadingChair_Wingback"), FVector(-2450, -650, 0), 180.0f, true, FVector(80, 80, 110), TEXT("MI_Velvet_Burgundy"));
	PropOr(TEXT("SM_ReadingChair_Wingback"), FVector(-2450, -350, 0), 180.0f, true, FVector(80, 80, 110), TEXT("MI_Velvet_Burgundy"));
	PropOr(TEXT("SM_SideTable_Round"), FVector(-2450, -500, 0), 0.0f, true, FVector(50, 50, 60), TEXT("MI_Wood_Walnut"));
	PropOr(TEXT("SM_Rug_Oval"), FVector(-2500, -500, 1), 0.0f, true, FVector(380, 260, 1), TEXT("MI_Carpet_Plain"));
	PropOr(TEXT("SM_Bookshelf_Ladder"), FVector(-2000, 270, 0), -90.0f, false, FVector(10, 50, 260), TEXT("MI_Wood_Walnut"));
	Lamp(FVector(-2800, -500, 60), 30.0f, Ember, 700.0f, false); // the fire
	PropOr(TEXT("SM_Lamp_Floor"), FVector(-1700, -1100, 0), 0.0f, true, FVector(30, 30, 160), TEXT("MI_Brass"));
	Lamp(FVector(-1700, -1100, 160), 14.0f, Tungsten, 500.0f, true);
	PropOr(TEXT("SM_Lamp_Floor"), FVector(-1700, 150, 0), 0.0f, true, FVector(30, 30, 160), TEXT("MI_Brass"));
	Lamp(FVector(-1700, 150, 160), 12.0f, Tungsten, 500.0f, true);
	Lamp(FVector(-2200, -500, 450), 8.0f, Tungsten, 900.0f, false); // the gallery rail light, barely there
	Result.KnockLocations.Add(FVector(-2800, 200, 150));

	// Manager's study
	PropOr(TEXT("SM_ManagerDesk"), FVector(-1050, 490, 0), -90.0f, false, FVector(90, 180, 76), TEXT("MI_Wood_WalnutDark"));
	PropOr(TEXT("SM_Chair_Desk"), FVector(-1050, 330, 0), -90.0f, true, FVector(50, 50, 100), TEXT("MI_Velvet_Burgundy"));
	if (UStaticMesh* Typewriter = K.Mesh(TEXT("SM_Typewriter")))
	{
		const UStaticMesh* Desk = K.Mesh(TEXT("SM_ManagerDesk"));
		const float DeskTop = Desk ? Desk->GetBoundingBox().Max.Z : 76.0f;
		B.Prop(Typewriter, FVector(-1050, 440, DeskTop), -90.0f, true);
	}
	PropOr(TEXT("SM_FilingCabinet"), FVector(-620, 100, 0), 180.0f, false, FVector(60, 50, 130), TEXT("MI_Plastic_Black"));
	PropOr(TEXT("SM_FilingCabinet"), FVector(-620, 200, 0), 180.0f, false, FVector(60, 50, 130), TEXT("MI_Plastic_Black"));
	PropOr(TEXT("SM_Safe_Wall"), FVector(-1490, 250, 60), 0.0f, false, FVector(40, 60, 60), TEXT("MI_Plastic_Black"));
	Lamp(FVector(-1050, 400, 180), 14.0f, Tungsten, 450.0f, false);

	// ---------------------------------------------------------------- The long guest corridor
	B.Box(FVector(1925, 2650, 0.5f), FVector(4100, 200, 1), K.Mat(TEXT("MI_Carpet_Plain")));
	B.Box(FVector(1925, 2547, 0.6f), FVector(4100, 6, 1.2f), K.Mat(TEXT("MI_Brass")));
	B.Box(FVector(1925, 2753, 0.6f), FVector(4100, 6, 1.2f), K.Mat(TEXT("MI_Brass")));
	{
		// Wall lamps between the doors (never on a door): north doors at 500, 900, 1500, 2100, 2500, 2900, 3300, 3700; south every 400 from 700.
		const float NorthLamps[] = { 300.0f, 1200.0f, 1800.0f, 2700.0f, 3500.0f };
		const float SouthLamps[] = { 300.0f, 900.0f, 1700.0f, 2500.0f, 3300.0f, 3660.0f };
		int32 Count = 0;
		for (const float X : NorthLamps) { Sconce(FVector(X, 2780.0f, 175.0f), -90.0f, (++Count % 4 == 0) ? 0.0f : 13.0f); }
		for (const float X : SouthLamps) { Sconce(FVector(X, 2520.0f, 175.0f), 90.0f, (++Count % 4 == 0) ? 0.0f : 13.0f); }
	}
	PropOr(TEXT("SM_ElevatorDoors"), FVector(3980, 2650, 0), 180.0f, false, FVector(20, 140, 230), TEXT("MI_Brass"));
	if (AKamraLiftCar* Third = B.World->SpawnActor<AKamraLiftCar>(FVector(4000, 2650, 0), FRotator(0, 0, 0)))
	{
		Third->Floor = EKamraFloor::Third;
	}
	// The ground-floor shaft, in the grand hall's south wall.
	PropOr(TEXT("SM_ElevatorDoors"), FVector(1350, -480, 0), 90.0f, false, FVector(200, 20, 250), TEXT("MI_Brass"));
	if (AKamraLiftCar* Ground = B.World->SpawnActor<AKamraLiftCar>(FVector(1350, -500, 0), FRotator(0, -90, 0)))
	{
		Ground->Floor = EKamraFloor::Ground;
	}

	// ---------------------------------------------------------------- Ward C, off the map: where the lift doors open
	{
		const FVector W(0, 12000, 0);
		UMaterialInterface* Lino = K.Mat(TEXT("MI_Plastic_Ivory"));
		UMaterialInterface* Paint = K.Mat(TEXT("MI_Paint_Cream"));
		B.Box(W + FVector(0, 0, -10), FVector(820, 620, 20), Lino);
		B.Box(W + FVector(0, 0, 310), FVector(820, 620, 20), K.Mat(TEXT("MI_Plaster_Cream")));
		B.Box(W + FVector(-410, 0, 150), FVector(20, 620, 300), Paint);
		B.Box(W + FVector(410, 0, 150), FVector(20, 620, 300), Paint);
		B.Box(W + FVector(0, 310, 150), FVector(820, 20, 300), Paint);
		// The south wall, with the lift shaft in it (the car is the only way in or out).
		B.Box(W + FVector(-240, -310, 150), FVector(340, 20, 300), Paint);
		B.Box(W + FVector(240, -310, 150), FVector(340, 20, 300), Paint);
		B.Box(W + FVector(0, -310, 265), FVector(140, 20, 70), Paint);
		if (AKamraLiftCar* Four = B.World->SpawnActor<AKamraLiftCar>(W + FVector(0, -310, 0), FRotator(0, -90, 0)))
		{
			Four->Floor = EKamraFloor::WardC;
		}
		if (UStaticMesh* Tiles = K.Mesh(TEXT("SM_Bathroom_Tiles_Wall")))
		{
			const FVector Dado(0.95f, 1.0f, 0.42f);
			B.Prop(Tiles, W + FVector(-200, 300, 0), -90.0f, false, Dado);
			B.Prop(Tiles, W + FVector(200, 300, 0), -90.0f, false, Dado);
			B.Prop(Tiles, W + FVector(-400, 0, 0), 0.0f, false, FVector(1.4f, 1.0f, 0.42f));
			B.Prop(Tiles, W + FVector(400, 0, 0), 180.0f, false, FVector(1.4f, 1.0f, 0.42f));
		}
		PropOr(TEXT("SM_Bed_Single"), W + FVector(390, 120, 0), 180.0f, false, FVector(200, 100, 60), TEXT("MI_Linen_Ivory"));
		PropOr(TEXT("SM_Bed_Single"), W + FVector(390, -120, 0), 180.0f, false, FVector(200, 100, 60), TEXT("MI_Linen_Ivory"));
		PropOr(TEXT("SM_Desk_Writing"), W + FVector(-390, 150, 0), 0.0f, false, FVector(60, 120, 76), TEXT("MI_Wood_Walnut"));
		// Someone in a gown, standing very still in the middle of the ward, facing the doors.
		if (UStaticMesh* Patient = K.Mesh(TEXT("SM_HollowGuest_A")))
		{
			if (AStaticMeshActor* Figure = B.Prop(Patient, W + FVector(40, 160, 0), -90.0f, true))
			{
				if (UMaterialInterface* Porcelain = K.Mat(TEXT("MI_Porcelain"))) { Figure->GetStaticMeshComponent()->SetMaterialByName(TEXT("M_Porcelain"), Porcelain); }
				if (UMaterialInterface* Gown = K.Mat(TEXT("MI_Linen_Ivory"))) { Figure->GetStaticMeshComponent()->SetMaterialByName(TEXT("M_Fabric_Black"), Gown); }
			}
		}
		Lamp(W + FVector(0, 60, 290), 11.0f, Cold, 760.0f, true);
		Lamp(W + FVector(0, -230, 260), 2.0f, Cold, 300.0f, false);
	}
	Result.KnockLocations.Add(FVector(3900, 2650, 150));

	// Suite 316: an open guest room with its bath (hide under the bed or in the wardrobe)
	B.BedHide(FVector(1500, 3590, 0), -90.0f, false);
	B.WardrobeHide(FVector(1110, 3250, 0), 0.0f);
	PropOr(TEXT("SM_Bathtub"), FVector(1890, 3000, 0), 180.0f, false, FVector(80, 170, 60), TEXT("MI_Plastic_Ivory"));
	PropOr(TEXT("SM_Sink_Pedestal"), FVector(1890, 3350, 0), 180.0f, false, FVector(50, 60, 90), TEXT("MI_Plastic_Ivory"));
	B.Prop(K.Mesh(TEXT("SM_Nightstand")), FVector(1300, 3590, 0), -90.0f);
	Lamp(FVector(1500, 3200, 240), 14.0f, Tungsten, 450.0f, true);
	B.Ambient(K.Sound(TEXT("SFX_Amb_Bathrooms_Loop")), FVector(1800, 3000, 100), 150.0f, 400.0f, 0.7f, true);

	// Linen room 321: shelves and carts, no working light
	PropOr(TEXT("SM_LinenShelf"), FVector(3110, 3100, 0), 0.0f, false, FVector(50, 150, 220), TEXT("MI_Wood_Walnut"));
	PropOr(TEXT("SM_LinenShelf"), FVector(3490, 3100, 0), 180.0f, false, FVector(50, 150, 220), TEXT("MI_Wood_Walnut"));
	PropOr(TEXT("SM_LinenCart"), FVector(3300, 3250, 0), 10.0f, true, FVector(120, 60, 100), TEXT("MI_Linen_Ivory"));
	B.Ambient(K.Sound(TEXT("SFX_Amb_Linen_Loop")), FVector(3300, 3100, 100), 150.0f, 300.0f, 0.7f, true);

	// ---------------------------------------------------------------- The Winter Garden (frozen conservatory) and its glass walk
	{
		UMaterialInterface* Iron = K.Mat(TEXT("MI_Iron")) ? K.Mat(TEXT("MI_Iron")) : K.Mat(TEXT("MI_Plastic_Black"));
		UMaterialInterface* Stone = K.Mat(TEXT("MI_Marble_Cream"));
		// Iron mullions over the glass: verticals every 2 m, bands at 3 and 6 m.
		auto Mullions = [&](const FRoomDef& R)
		{
			for (float X = R.Min.X; X <= R.Max.X; X += 200.0f)
			{
				for (const float Y : { R.Min.Y + 21.0f, R.Max.Y - 21.0f })
				{
					B.Box(FVector(X, Y, R.Height * 0.5f), FVector(8, 4, R.Height), Iron);
				}
			}
			for (float Y = R.Min.Y; Y <= R.Max.Y; Y += 200.0f)
			{
				for (const float X : { R.Min.X + 21.0f, R.Max.X - 21.0f })
				{
					B.Box(FVector(X, Y, R.Height * 0.5f), FVector(4, 8, R.Height), Iron);
				}
			}
			for (float Z = 300.0f; Z < R.Height; Z += 300.0f)
			{
				B.Box(FVector((R.Min.X + R.Max.X) * 0.5f, R.Min.Y + 21.0f, Z), FVector(R.Max.X - R.Min.X, 4, 6), Iron);
				B.Box(FVector((R.Min.X + R.Max.X) * 0.5f, R.Max.Y - 21.0f, Z), FVector(R.Max.X - R.Min.X, 4, 6), Iron);
				B.Box(FVector(R.Min.X + 21.0f, (R.Min.Y + R.Max.Y) * 0.5f, Z), FVector(4, R.Max.Y - R.Min.Y, 6), Iron);
				B.Box(FVector(R.Max.X - 21.0f, (R.Min.Y + R.Max.Y) * 0.5f, Z), FVector(4, R.Max.Y - R.Min.Y, 6), Iron);
			}
			// Roof ribs
			for (float X = R.Min.X + 200.0f; X < R.Max.X; X += 400.0f)
			{
				if (UStaticMesh* Truss = K.Mesh(TEXT("SM_GlassRoof_Truss")))
				{
					B.Prop(Truss, FVector(X, (R.Min.Y + R.Max.Y) * 0.5f, R.Height - 60.0f), 0.0f, true);
				}
				else
				{
					B.Box(FVector(X, (R.Min.Y + R.Max.Y) * 0.5f, R.Height - 8.0f), FVector(10, R.Max.Y - R.Min.Y, 14), Iron);
				}
			}
		};
		Mullions(Rooms[GlassWalk]);
		Mullions(Rooms[WinterGarden]);

		const FVector Centre(1200, -2800, 0);
		// The frozen fountain
		if (!B.Prop(K.Mesh(TEXT("SM_Fountain_Frozen")), Centre, 0.0f, true))
		{
			B.Box(Centre + FVector(0, 0, 30), FVector(320, 320, 60), Stone);
			B.Box(Centre + FVector(0, 0, 62), FVector(290, 290, 6), K.Mat(TEXT("MI_Ice")));
			B.Box(Centre + FVector(0, 0, 140), FVector(40, 40, 160), Stone);
			B.Box(Centre + FVector(0, 0, 220), FVector(140, 140, 20), Stone);
		}
		// Dead palms in stone planters, in a ring
		const FVector2D Palms[] = { FVector2D(450, -2350), FVector2D(1950, -2350), FVector2D(450, -3250), FVector2D(1950, -3250), FVector2D(300, -2800), FVector2D(2100, -2800), FVector2D(800, -3450), FVector2D(1600, -3450), FVector2D(800, -2150), FVector2D(1600, -2150) };
		int32 PalmIndex = 0;
		for (const FVector2D& P : Palms)
		{
			const FVector At(P.X, P.Y, 0.0f);
			if (!B.Prop(K.Mesh(TEXT("SM_Planter_Stone")), At, 0.0f, true))
			{
				B.Box(At + FVector(0, 0, 45), FVector(110, 110, 90), Stone);
			}
			UStaticMesh* Palm = K.Mesh(PalmIndex % 2 ? TEXT("SM_DeadPalm_B") : TEXT("SM_DeadPalm_A"));
			const float Lean = (PalmIndex % 3 - 1) * 4.0f;
			if (AStaticMeshActor* Tree = B.Prop(Palm, At + FVector(0, 0, 80), PalmIndex * 37.0f, true))
			{
				Tree->SetActorRotation(Tree->GetActorRotation() + FRotator(Lean, 0, Lean * 0.5f));
			}
			else
			{
				// Greybox palm: a tall grey trunk with fronds hanging off the top
				B.Box(At + FVector(0, 0, 80 + 250), FVector(30, 30, 500), K.Mat(TEXT("MI_PalmTrunk_Dead")), FRotator(Lean, PalmIndex * 37.0f, 0));
				for (int32 Frond = 0; Frond < 5; ++Frond)
				{
					const FRotator Dir(-55.0f, PalmIndex * 37.0f + Frond * 72.0f, 0);
					B.Box(At + FVector(0, 0, 560) + Dir.Vector() * 90.0f, FVector(200, 30, 4), K.Mat(TEXT("MI_Frond_Dead")), Dir);
				}
			}
			++PalmIndex;
		}
		// Benches facing the fountain
		for (int32 Bench = 0; Bench < 4; ++Bench)
		{
			const float Yaw = Bench * 90.0f + 45.0f;
			const FVector At = Centre + FRotator(0, Yaw, 0).Vector() * 380.0f;
			if (!B.Prop(K.Mesh(TEXT("SM_Bench_Iron")), At, Yaw + 180.0f, true))
			{
				B.Box(At + FVector(0, 0, 25), FVector(60, 160, 50), Iron, FRotator(0, Yaw, 0));
			}
		}
		// Still figures among the palms (stone, or the guests' own shapes in pale stone)
		for (const FVector& At : { FVector(650, -2600, 0), FVector(1800, -3050, 0), FVector(1150, -3450, 0) })
		{
			UStaticMesh* Figure = K.Mesh(TEXT("SM_GardenFigure")) ? K.Mesh(TEXT("SM_GardenFigure")) : K.Mesh(TEXT("SM_HollowGuest_A"));
			if (AStaticMeshActor* Statue = B.Prop(Figure, At, FMath::Atan2(Centre.Y - At.Y, Centre.X - At.X) * 180.0f / PI, true))
			{
				Statue->GetStaticMeshComponent()->SetMaterial(0, Stone);
				Statue->GetStaticMeshComponent()->SetMaterial(1, Stone);
			}
		}
		// Snow that came in through broken panes
		for (const FVector& At : { FVector(250, -3450, 0), FVector(2150, -2150, 0), FVector(2150, -3450, 0) })
		{
			B.Prop(K.Mesh(TEXT("SM_SnowDrift_A")), At, 30.0f, true);
		}
		if (UStaticMesh* Icicles = K.Mesh(TEXT("SM_Icicles_Row")))
		{
			for (float Y = -1900.0f; Y < -600.0f; Y += 220.0f)
			{
				B.Prop(Icicles, FVector(1050, Y, 300.0f), 90.0f, true);
			}
		}
		if (AKamraSnowfall* Snow = B.World->SpawnActor<AKamraSnowfall>(FVector(1200, -2800, 450), FRotator::ZeroRotator))
		{
			Snow->Extent = FVector(1000, 750, 430);
			Snow->FlakeCount = 700;
			Snow->Wind = FVector(30, -20, 0);
			Snow->FallSpeed = FVector2D(40.0f, 90.0f);
			Snow->FlakeMaterial = K.Mat(TEXT("MI_SnowFlake")) ? K.Mat(TEXT("MI_SnowFlake")) : K.Mat(TEXT("MI_Linen_Ivory"));
		}
		// Moonlight, cold and high; nothing warm out here.
		const FLinearColor Moon(0.5f, 0.62f, 1.0f);
		Lamp(FVector(700, -2500, 820), 40.0f, Moon, 2600.0f, false);
		Lamp(FVector(1700, -3100, 820), 30.0f, Moon, 2600.0f, false);
		Lamp(FVector(1050, -1250, 300), 6.0f, Moon, 900.0f, true);
		B.Ambient(K.Sound(TEXT("SFX_Wind_Interior_Gusts_Loop")), FVector(1200, -2800, 300), 1000.0f, 600.0f, 0.8f, false);
		Result.KnockLocations.Add(FVector(1200, -3500, 150));
	}

	// ---------------------------------------------------------------- The east wing (closed by order; burnt; Ward C's names on the doors)
	if (AKamraDoor* EastDoor = B.Door(true, 5300.0f, 500.0f))
	{
		EastDoor->bLocked = true;
		if (AKamraStoryLock* Lock = B.World->SpawnActor<AKamraStoryLock>(FVector(5300, 500, 100), FRotator::ZeroRotator))
		{
			Lock->Door = EastDoor;
			Lock->OpensAtStage = 3;
		}
	}
	{
		const FLinearColor Embers(1.0f, 0.35f, 0.1f);
		for (float X = 5700.0f; X <= 7300.0f; X += 400.0f)
		{
			Lamp(FVector(X, 500, 40), 3.0f, Embers, 380.0f, true); // embers along the skirting
			// Ward C's doors, scorched shut, names on card holders.
			PropOr(TEXT("SM_Door_Leaf"), FVector(X, 648, 0), -90.0f, false, FVector(6, 100, 220), TEXT("MI_Wood_WalnutDark"));
			PropOr(TEXT("SM_Door_Leaf"), FVector(X + 200.0f, 352, 0), 90.0f, false, FVector(6, 100, 220), TEXT("MI_Wood_WalnutDark"));
		}
		for (float X = 5600.0f; X <= 7400.0f; X += 300.0f)
		{
			B.Box(FVector(X, 500, 299), FVector(120, 340, 2), K.Mat(TEXT("MI_Plastic_Black"))); // soot bands on the ceiling
		}
		B.Ambient(K.Sound(TEXT("SFX_Wind_Interior_Gusts_Loop")) ? K.Sound(TEXT("SFX_Wind_Interior_Gusts_Loop")) : K.Sound(TEXT("SFX_RoomTone_Corridor_Loop")), FVector(6400, 500, 150), 400.0f, 1200.0f, 0.7f, true);
		if (AKamraEastWingEnd* End = B.World->SpawnActor<AKamraEastWingEnd>(FVector(7350, 500, 0), FRotator(0, -90, 0))) // her back to you
		{
			End->WakeSpot = FVector(-650, 2200, 100);
		}
	}

	// ---------------------------------------------------------------- The roof (by the lift): snow, chimneys, the back of the sign
	{
		const FVector R0(-5700, 6000, 0);                     // centre of the roof deck, 30 x 24 m
		const FLinearColor Moon(0.5f, 0.62f, 1.0f);
		B.Box(R0 + FVector(0, 0, -10), FVector(3000, 2400, 20), K.Mat(TEXT("MI_Rubber_Black")));
		for (int32 Patch = 0; Patch < 9; ++Patch)
		{
			const FVector At = R0 + FVector(-1200.0f + (Patch % 3) * 1100.0f, -900.0f + (Patch / 3) * 850.0f, 1.0f);
			B.Box(At, FVector(700.0f + 60.0f * Patch, 500.0f, 2.0f), K.Mat(TEXT("MI_Snow")));
		}
		// parapet, and an invisible fence above it so nobody falls into the dark
		for (const FVector& Edge : { FVector(0, 1210, 0), FVector(0, -1210, 0) })
		{
			B.Box(R0 + Edge + FVector(0, 0, 55), FVector(3040, 30, 110), K.Mat(TEXT("MI_Stone_Grey")));
			if (AStaticMeshActor* Fence = B.Box(R0 + Edge + FVector(0, 0, 400), FVector(3040, 30, 600), nullptr)) { Fence->SetActorHiddenInGame(true); }
		}
		for (const FVector& Edge : { FVector(1510, 0, 0), FVector(-1510, 0, 0) })
		{
			B.Box(R0 + Edge + FVector(0, 0, 55), FVector(30, 2400, 110), K.Mat(TEXT("MI_Stone_Grey")));
			if (AStaticMeshActor* Fence = B.Box(R0 + Edge + FVector(0, 0, 400), FVector(30, 2400, 600), nullptr)) { Fence->SetActorHiddenInGame(true); }
		}
		// the lift house at the west end, with the car
		B.Box(R0 + FVector(-1380, -220, 160), FVector(240, 200, 320), K.Mat(TEXT("MI_Stone_Grey")));
		B.Box(R0 + FVector(-1380, 220, 160), FVector(240, 200, 320), K.Mat(TEXT("MI_Stone_Grey")));
		B.Box(R0 + FVector(-1380, 0, 330), FVector(300, 660, 20), K.Mat(TEXT("MI_Rubber_Black")));
		PropOr(TEXT("SM_ElevatorDoors"), R0 + FVector(-1240, 0, 0), 0.0f, false, FVector(200, 20, 250), TEXT("MI_Brass"));
		if (AKamraLiftCar* Roof = B.World->SpawnActor<AKamraLiftCar>(R0 + FVector(-1250, 0, 0), FRotator(0, 180, 0)))
		{
			Roof->Floor = EKamraFloor::Roof;
		}
		// chimney stacks and the water tank
		for (const FVector& Stack : { FVector(-300, -800, 0), FVector(200, -820, 0), FVector(900, 700, 0), FVector(-700, 800, 0) })
		{
			B.Box(R0 + Stack + FVector(0, 0, 220), FVector(110, 110, 440), K.Mat(TEXT("MI_Stone_Grey")));
			B.Box(R0 + Stack + FVector(0, 0, 445), FVector(130, 130, 14), K.Mat(TEXT("MI_Plastic_Black")));
		}
		if (UStaticMesh* Tank = K.Mesh(TEXT("SM_Boiler")))
		{
			B.Prop(Tank, R0 + FVector(1100, -600, 0), 90.0f, true, FVector(1.2f, 1.2f, 1.6f));
		}
		// the back of the great sign: a steel frame, bulbs behind the letters, half of them dead
		B.Box(R0 + FVector(400, 1120, 250), FVector(1600, 20, 20), K.Mat(TEXT("MI_Iron")));
		B.Box(R0 + FVector(400, 1120, 30), FVector(1600, 20, 20), K.Mat(TEXT("MI_Iron")));
		for (int32 Letter = 0; Letter < 10; ++Letter)
		{
			const bool bDead = Letter == 2 || Letter == 5 || Letter == 6 || Letter == 9;
			B.Box(R0 + FVector(-320.0f + Letter * 160.0f, 1130, 140), FVector(110, 12, 200), K.Mat(bDead ? TEXT("MI_Plastic_Black") : TEXT("MI_Emissive_Bulb")));
		}
		Lamp(R0 + FVector(400, 1000, 160), 18.0f, Tungsten, 900.0f, true); // the sign's glow, flickering
		// a single chair in the snow, facing the sign
		PropOr(TEXT("SM_DiningChair"), R0 + FVector(300, 300, 0), 90.0f, true, FVector(45, 45, 100), TEXT("MI_Wood_Walnut"));
		if (AKamraSnowfall* Snow = B.World->SpawnActor<AKamraSnowfall>(R0 + FVector(0, 0, 450), FRotator::ZeroRotator))
		{
			Snow->Extent = FVector(1500, 1200, 450);
			Snow->FlakeCount = 1500;
			Snow->Wind = FVector(220, 60, 0);
			Snow->FallSpeed = FVector2D(120.0f, 260.0f);
			Snow->FlakeMaterial = K.Mat(TEXT("MI_SnowFlake")) ? K.Mat(TEXT("MI_SnowFlake")) : K.Mat(TEXT("MI_Linen_Ivory"));
		}
		Lamp(R0 + FVector(0, 0, 900), 6.0f, Moon, 2600.0f, false);
		B.Ambient(K.Sound(TEXT("SFX_Blizzard_Exterior_Loop")), R0 + FVector(0, 0, 200), 2000.0f, 2000.0f, 1.0f, false);
	}

	// ---------------------------------------------------------------- Music in the building, and the furnishing that makes it a hotel
	if (AKamraHotelMusic* Waltz = B.World->SpawnActor<AKamraHotelMusic>(FVector(3325, 1300, 420), FRotator::ZeroRotator)) // from the musicians' gallery
	{
		Waltz->CleanTrack = TEXT("MUS_Ballroom_Waltz_Loop");      // a gramophone by the piano
		Waltz->WarpedTrack = TEXT("MUS_Ballroom_Waltz_Warped_Loop");
		Waltz->Radius = 1900.0f;
		Waltz->Volume = 0.5f;
	}
	if (AKamraHotelMusic* Lounge = B.World->SpawnActor<AKamraHotelMusic>(FVector(1050, 0, 300), FRotator::ZeroRotator))
	{
		Lounge->Radius = 1300.0f;                                  // the lounge radio, grand hall and lobby
		Lounge->Volume = 0.35f;
	}
	if (AKamraHotelMusic* Bar = B.World->SpawnActor<AKamraHotelMusic>(FVector(2300, 1700, 200), FRotator::ZeroRotator))
	{
		Bar->Radius = 900.0f;                                      // the bar's own radio, very low
		Bar->Volume = 0.25f;
	}
	{
		// The long guest corridor: pictures between the doors, side tables with lamps, a room-service cart, luggage.
		for (const float X : { 300.0f, 1300.0f, 2300.0f, 3100.0f })
		{
			B.Prop(K.Mesh(TEXT("SM_PictureFrame")), FVector(X, 2780, 150), -90.0f);     // north wall
		}
		for (const float X : { 900.0f, 2100.0f, 2900.0f, 3800.0f })
		{
			B.Prop(K.Mesh(TEXT("SM_PictureFrame")), FVector(X, 2520, 150), 90.0f);      // south wall
		}
		for (const float X : { 1300.0f, 3100.0f })
		{
			PropOr(TEXT("SM_SideTable_Round"), FVector(X, 2735, 0), -90.0f, true, FVector(50, 50, 60), TEXT("MI_Wood_Walnut"));
			PropOr(TEXT("SM_BankersLamp"), FVector(X, 2735, 62), -90.0f, true, FVector(20, 20, 35), TEXT("MI_Brass"));
			Lamp(FVector(X, 2730, 110), 3.0f, Tungsten, 260.0f, false);
		}
		PropOr(TEXT("SM_ServiceCart_Tray"), FVector(1700, 2560, 0), 90.0f, true, FVector(90, 50, 90), TEXT("MI_Steel_Brushed"));
		PropOr(TEXT("SM_Suitcase_Old"), FVector(2500, 2545, 0), 90.0f, true, FVector(66, 20, 45), TEXT("MI_Leather_Oxblood"));
		PropOr(TEXT("SM_LuggageCart"), FVector(3550, 2740, 0), -90.0f, true, FVector(120, 60, 160), TEXT("MI_Brass"));
		// The grand hall: a seating group, palms in the corners, pictures.
		B.Prop(K.Mesh(TEXT("SM_PictureFrame")), FVector(620, 300, 160), 0.0f);
		B.Prop(K.Mesh(TEXT("SM_PictureFrame")), FVector(620, -300, 160), 0.0f);
		PropOr(TEXT("SM_SideTable_Round"), FVector(880, -430, 0), 90.0f, true, FVector(50, 50, 60), TEXT("MI_Wood_Walnut"));
		PropOr(TEXT("SM_RotaryPhone"), FVector(880, -430, 62), 90.0f, true, FVector(20, 20, 12), TEXT("MI_Bakelite_Oxblood")); // the house phone
		// The ballroom: chairs pushed back against the walls, a coat stand by the doors.
		for (const float X : { 1700.0f, 2550.0f, 3300.0f })
		{
			PropOr(TEXT("SM_BallroomChair"), FVector(X, -960, 0), 90.0f, true, FVector(45, 45, 90), TEXT("MI_Velvet_Burgundy"));
		}
		// The library and the study: more books, a reading lamp, a globe of light on the desk.
		PropOr(TEXT("SM_BankersLamp"), FVector(-1050, 200, 76), 0.0f, true, FVector(20, 20, 35), TEXT("MI_Brass"));
	}

	// ---------------------------------------------------------------- Puzzles (Docs/STORY.md): fuses, boiler, piano, telephone, safe, clock
	{
		auto Puzzle = [&](const FVector& At, EKamraPuzzleKind Kind, const TCHAR* Id, const FText& Title, const FText& Prompt, const FText& Intro,
			const FText& Solved, const FText& Wrong, const FText& Action) -> AKamraPuzzle*
		{
			AKamraPuzzle* P = B.World->SpawnActor<AKamraPuzzle>(At, FRotator::ZeroRotator);
			if (P)
			{
				P->Kind = Kind; P->PuzzleId = Id; P->Title = Title; P->Prompt = Prompt; P->Intro = Intro;
				P->SolvedText = Solved; P->WrongText = Wrong; P->ActionLabel = Action;
			}
			return P;
		};
		// The fuse box (service corridor) and its three fuses (kitchen, laundry, library). The lifts need the power.
		B.Box(FVector(4285, -300, 150), FVector(14, 60, 80), K.Mat(TEXT("MI_Paint_Olive")));
		Puzzle(FVector(4262, -300, 150), EKamraPuzzleKind::FuseBox, TEXT("Power"), LOCTEXT("PzFuseT", "THE FUSE BOX"), LOCTEXT("PzFuseP", "Open the fuse box"),
			LOCTEXT("PzFuseI", "A grey steel box, the main breaker hanging down."),
			LOCTEXT("PzFuseS", "Somewhere below, a generator coughs, and keeps going. The lights steady. Far above, the roof motor of the lift starts to turn."),
			FText::GetEmpty(), FText::GetEmpty());
		const FVector FuseSpots[] = { FVector(3830, -1080, 10), FVector(5220, -80, 10), FVector(-1980, -1180, 10) };
		for (int32 I = 0; I < 3; ++I)
		{
			if (AKamraFuse* Fuse = B.World->SpawnActor<AKamraFuse>(FuseSpots[I], FRotator::ZeroRotator)) { Fuse->Index = I + 1; }
		}
		// The boiler (big): three valves set from the chart on the wall, then the lever.
		if (AKamraPuzzle* Boiler = Puzzle(FVector(5050, 760, 120), EKamraPuzzleKind::Dials, TEXT("Heat"), LOCTEXT("PzBoilT", "THE BOILER"), LOCTEXT("PzBoilP", "Work the boiler valves"),
			LOCTEXT("PzBoilI", "Three valves with brass wheels, a pressure gauge over each: FEED, MAIN, RETURN. The main's needle is in the red. A lever marked FIRE."),
			LOCTEXT("PzBoilS", "The boiler shudders, catches, and settles into a deep, steady roar. All through the building the radiators begin to knock, one after another. Behind the main gauge, an envelope has been wedged."),
			LOCTEXT("PzBoilW", "The pipes bang. Steam screams from a joint and the needles fall back. Not that."), LOCTEXT("PzBoilA", "Pull the FIRE lever")))
		{
			Boiler->DialLabels = { LOCTEXT("Feed", "FEED"), LOCTEXT("Main", "MAIN"), LOCTEXT("Return", "RETURN") };
			Boiler->DialMax = { 9, 9, 9 };
			Boiler->Solution = { 3, 7, 2 };
			Boiler->RewardDocuments = { TEXT("BoilerEnvelope") };
			Boiler->WrongSound = TEXT("SFX_Creature_Charge");
			Boiler->SolvedSound = TEXT("SFX_Amb_Boiler_Loop");
		}
		// The piano (melody): Harrow's phrase, from the sheet music in the musicians' gallery.
		if (AKamraPuzzle* Piano = Puzzle(FVector(2560, -930, 100), EKamraPuzzleKind::Melody, TEXT("Piano"), LOCTEXT("PzPianoT", "THE PIANO"), LOCTEXT("PzPianoP", "Play the piano"),
			LOCTEXT("PzPianoI", "An upright, badly out of tune, the keys gone yellow. Mr. Harrow's tune is in here somewhere."),
			LOCTEXT("PzPianoS", "The last note hangs in the empty ballroom. Inside the piano something drops onto the strings with a soft, wrong chord. When you lift the lid there is a red hair ribbon, and a note."),
			FText::GetEmpty(), FText::GetEmpty()))
		{
			Piano->Solution = { 2, 0, 5, 2, 4 };   // E C A E G
			Piano->RewardDocuments = { TEXT("PianoRibbon") };
			Piano->TickSound = NAME_None;
		}
		// The house telephone (exploration): dial what you have read.
		Puzzle(FVector(880, -430, 75), EKamraPuzzleKind::Telephone, TEXT("Telephone"), LOCTEXT("PzPhoneT", "THE HOUSE TELEPHONE"), LOCTEXT("PzPhoneP", "Use the telephone"),
			LOCTEXT("PzPhoneI", "Black bakelite. A card in the dial: OPERATOR 0-0-0. Numbers have been pencilled on the wall beside it and most of them scratched out: 3-1-9. 3-1-2. 0-1-4. 3-0-9."),
			FText::GetEmpty(), FText::GetEmpty(), FText::GetEmpty());
		// The manager's safe (code), in the study.
		PropOr(TEXT("SM_Safe_Wall"), FVector(-900, 490, 110), -90.0f, true, FVector(56, 28, 56), TEXT("MI_Iron"));
		if (AKamraPuzzle* Safe = Puzzle(FVector(-900, 460, 120), EKamraPuzzleKind::Dials, TEXT("Safe"), LOCTEXT("PzSafeT", "THE MANAGER'S SAFE"), LOCTEXT("PzSafeP", "Try the safe"),
			LOCTEXT("PzSafeI", "A wall safe, behind a painting that has been left leaning against the desk. Four brass number wheels and a handle."),
			LOCTEXT("PzSafeS", "The wheels drop into place and the handle turns. Inside: a manila folder, and a sealed patient file with a different number on it."),
			LOCTEXT("PzSafeW", "The handle will not move."), LOCTEXT("PzSafeA", "Try the handle")))
		{
			Safe->DialLabels = { FText::FromString(TEXT("I")), FText::FromString(TEXT("II")), FText::FromString(TEXT("III")), FText::FromString(TEXT("IV")) };
			Safe->DialMax = { 9, 9, 9, 9 };
			Safe->Solution = { 1, 4, 1, 2 };   // the fourteenth of the twelfth: the day, then the month
			Safe->RewardDocuments = { TEXT("SafeFile014"), TEXT("Patient015") };
		}
		// The stopped clock (small), in the grand hall.
		PropOr(TEXT("SM_WallClock"), FVector(1480, -350, 210), 180.0f, true, FVector(6, 36, 36), TEXT("MI_Brass"));
		if (AKamraPuzzle* Clock = Puzzle(FVector(1462, -350, 215), EKamraPuzzleKind::Dials, TEXT("Clock"), LOCTEXT("PzClockT", "THE CLOCK"), LOCTEXT("PzClockP", "Set the clock"),
			LOCTEXT("PzClockI", "A brass-cased wall clock. It has stopped at some hour nobody can agree on. The glass is open and the hands move if you push them."),
			LOCTEXT("PzClockS", "The clock ticks once, loudly, and the whole case swings open on a hinge you had not seen. Tucked behind the face: a photograph."),
			LOCTEXT("PzClockW", "It ticks twice, and stops again."), LOCTEXT("PzClockA", "Close the glass")))
		{
			Clock->DialLabels = { LOCTEXT("Hour", "Hour"), LOCTEXT("Minute", "Minute") };
			Clock->DialMax = { 12, 59 };
			Clock->Solution = { 3, 17 };
			Clock->RewardDocuments = { TEXT("ClockPhoto") };
		}
	}

	// ---------------------------------------------------------------- The service stairs (ground floor, third floor, roof)
	{
		struct FStair { int32 Level; FVector Door; float Facing; FVector Exit; float ExitYaw; };
		const FVector R0(-5700, 6000, 0);
		const FStair Stairs[] = {
			{ 0, FVector(1350, 480, 0), -90.0f, FVector(1350, 380, 100), -90.0f },          // grand hall, north wall
			{ 1, FVector(3870, 2520, 0), 90.0f, FVector(3870, 2610, 100), 90.0f },           // third floor, south wall by the lift
			{ 2, R0 + FVector(-1380, -440, 0), 90.0f, R0 + FVector(-1380, -330, 100), 90.0f },  // roof, beside the lift house
		};
		for (const FStair& S : Stairs)
		{
			PropOr(TEXT("SM_Door_Leaf"), S.Door, S.Facing, false, FVector(6, 100, 220), TEXT("MI_Paint_Olive"));
			if (AKamraStairDoor* Door = B.World->SpawnActor<AKamraStairDoor>(S.Door + FRotator(0, S.Facing, 0).Vector() * 25.0f + FVector(0, 0, 110), FRotator(0, S.Facing, 0)))
			{
				Door->Level = S.Level;
				Door->ExitPoint = S.Exit;
				Door->ExitYaw = S.ExitYaw;
			}
			B.Box(S.Door + FRotator(0, S.Facing, 0).Vector() * 4.0f + FVector(0, 0, 240), FVector(S.Facing == 90.0f || S.Facing == -90.0f ? 70 : 6, S.Facing == 90.0f || S.Facing == -90.0f ? 6 : 70, 14), K.Mat(TEXT("MI_Emissive_Bulb"))); // EXIT-style lamp over it
		}
	}

	// ---------------------------------------------------------------- Creature routes
	const int32 HallDoor = Graph.Add(FVector(600, 0, 0), TEXT("GrandHall"));
	const int32 Hall = Graph.Add(FVector(1050, 0, 0), TEXT("GrandHall"));
	const int32 BallW = Graph.Add(FVector(1800, 0, 0), TEXT("Ballroom"));
	const int32 BallC = Graph.Add(FVector(2500, 0, 0), TEXT("Ballroom"));
	const int32 BallN = Graph.Add(FVector(2000, 850, 0), TEXT("Ballroom"));
	const int32 BallS = Graph.Add(FVector(2000, -850, 0), TEXT("Ballroom"));
	const int32 BallSE = Graph.Add(FVector(3200, -850, 0), TEXT("Ballroom"));
	const int32 BallE = Graph.Add(FVector(3150, 600, 0), TEXT("Ballroom"));
	const int32 BarN = Graph.Add(FVector(2000, 1350, 0), TEXT("AlpineBar"));
	const int32 GamesN = Graph.Add(FVector(1050, 700, 0), TEXT("GamesRoom"));
	const int32 DiningN = Graph.Add(FVector(2200, -1200, 0), TEXT("DiningRoom"));
	const int32 DiningE = Graph.Add(FVector(2800, -1400, 0), TEXT("DiningRoom"));
	const int32 KitchenC = Graph.Add(FVector(3150, -1250, 0), TEXT("Kitchen"));
	const int32 ServiceC = Graph.Add(FVector(3900, 600, 0), TEXT("Service"));
	const int32 ServiceS = Graph.Add(FVector(3900, -500, 0), TEXT("Service"));
	const int32 LaundryC = Graph.Add(FVector(4600, -500, 0), TEXT("Laundry"));
	const int32 BoilerC = Graph.Add(FVector(4550, 400, 0), TEXT("BoilerRoom"));
	const int32 WestDoor = Graph.Add(FVector(-600, -380, 0), TEXT("WestGallery"));
	const int32 Gallery = Graph.Add(FVector(-1050, -400, 0), TEXT("WestGallery"));
	const int32 LibE = Graph.Add(FVector(-1800, -400, 0), TEXT("Library"));
	const int32 LibC = Graph.Add(FVector(-2200, -800, 0), TEXT("Library"));
	const int32 LibN = Graph.Add(FVector(-2200, 0, 0), TEXT("Library"));
	const int32 StudyC = Graph.Add(FVector(-1050, 150, 0), TEXT("Study"));
	const int32 Corr0 = Graph.Add(FVector(0, 2650, 0), TEXT("GuestCorridor"));
	const int32 Corr1 = Graph.Add(FVector(1000, 2650, 0), TEXT("GuestCorridor"));
	const int32 Corr2 = Graph.Add(FVector(1500, 2650, 0), TEXT("GuestCorridor"));
	const int32 Corr3 = Graph.Add(FVector(2500, 2650, 0), TEXT("GuestCorridor"));
	const int32 Corr4 = Graph.Add(FVector(3300, 2650, 0), TEXT("GuestCorridor"));
	const int32 Corr5 = Graph.Add(FVector(3850, 2650, 0), TEXT("GuestCorridor"));
	const int32 Suite = Graph.Add(FVector(1500, 3100, 0), TEXT("Suite316"));
	const int32 Linen = Graph.Add(FVector(3300, 2950, 0), TEXT("Linen321"));
	const int32 WalkN = Graph.Add(FVector(1050, -650, 0), TEXT("GlassWalk"));
	const int32 WalkS = Graph.Add(FVector(1050, -1900, 0), TEXT("GlassWalk"));
	const int32 GardenN = Graph.Add(FVector(1050, -2250, 0), TEXT("WinterGarden"));
	const int32 GardenW = Graph.Add(FVector(600, -3000, 0), TEXT("WinterGarden"));
	const int32 GardenE = Graph.Add(FVector(1800, -2600, 0), TEXT("WinterGarden"));
	const int32 GardenS = Graph.Add(FVector(1200, -3400, 0), TEXT("WinterGarden"));
	for (const FIntPoint& L : {
		FIntPoint(HallDoor, Hall), FIntPoint(Hall, BallW), FIntPoint(BallW, BallC), FIntPoint(BallW, BallN), FIntPoint(BallW, BallS), FIntPoint(BallC, BallN),
		FIntPoint(BallC, BallS), FIntPoint(BallC, BallE), FIntPoint(BallC, BallSE), FIntPoint(BallN, BarN), FIntPoint(Hall, GamesN), FIntPoint(BallS, DiningN),
		FIntPoint(DiningN, DiningE), FIntPoint(DiningE, KitchenC), FIntPoint(BallSE, KitchenC), FIntPoint(BallE, ServiceC), FIntPoint(ServiceC, ServiceS),
		FIntPoint(ServiceS, LaundryC), FIntPoint(ServiceC, BoilerC), FIntPoint(WestDoor, Gallery), FIntPoint(Gallery, LibE), FIntPoint(LibE, LibC), FIntPoint(LibE, LibN),
		FIntPoint(LibC, LibN), FIntPoint(Gallery, StudyC), FIntPoint(Corr0, Corr1), FIntPoint(Corr1, Corr2), FIntPoint(Corr2, Corr3), FIntPoint(Corr3, Corr4),
		FIntPoint(Corr4, Corr5), FIntPoint(Corr2, Suite), FIntPoint(Corr4, Linen), FIntPoint(Hall, WalkN), FIntPoint(WalkN, WalkS), FIntPoint(WalkS, GardenN),
		FIntPoint(GardenN, GardenW), FIntPoint(GardenN, GardenE), FIntPoint(GardenW, GardenS), FIntPoint(GardenE, GardenS) })
	{
		Graph.Link(L.X, L.Y);
	}
	if (Graph.IsValidIndex(Links.LobbyCentreNode))
	{
		Graph.Link(Links.LobbyCentreNode, HallDoor);
		Graph.Link(Links.LobbyCentreNode, WestDoor);
	}
	if (Graph.IsValidIndex(Links.CorridorEndNode))
	{
		Graph.Link(Links.CorridorEndNode, Corr0);
	}
	return Result;
}

#undef LOCTEXT_NAMESPACE
