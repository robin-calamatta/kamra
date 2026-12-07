// KAMRA — the rest of Hotel Kamra around the lobby: public rooms, service wing and the long guest corridor.

#pragma once

#include "CoreMinimal.h"

struct FKamraRuntimeBuilder;
struct FKamraWaypointGraph;
class APointLight;
class AKamraDoor;

/** Hooks into the slice layout the wings connect to. */
struct KAMRA_API FKamraHotelWingLinks
{
	int32 LobbyCentreNode = INDEX_NONE;
	int32 CorridorEndNode = INDEX_NONE;
};

/** What the wings built that the director and hub care about. */
struct KAMRA_API FKamraHotelWingResult
{
	TArray<APointLight*> FlickerLights;
	TArray<FVector> KnockLocations;
	/** Guest-room doors along the long corridor, by room number (most are locked: expedition doors). */
	TMap<int32, AKamraDoor*> GuestDoors;
	FVector EvidenceBoardSpot = FVector::ZeroVector;
};

/**
 * Builds the wings. Spaces (all ground floor, metres from the lobby centre):
 *  East  - Grand Hall (+ grand stair), Ballroom (20 x 20, 7 m high, stage), Alpine Bar, Games Room, Dining Room, Kitchen,
 *          service corridor, Laundry, Boiler Room.
 *  West  - West Gallery, Library (14 x 16, 5.5 m, fireplace), Manager's Study.
 *  North - the long guest corridor from the end of the 3rd-floor corridor: rooms 313-332, an open guest suite (316),
 *          a linen room (321) and the lift lobby (out of service).
 * Every room gets walls with doorways, floor, ceiling, period dressing (kit meshes where they exist, boxes otherwise),
 * dim lights, ambience, and creature waypoints linked to the slice graph.
 */
/** Chalk outlines where bodies were found: in the big rooms, on floor nothing stands on (call once the level is built). */
KAMRA_API int32 KamraPlaceChalkOutlines(UWorld* World);

/** The grounds round the hotel (stone shell, snow, hedges, walks, lamps, garden). Call last, once every building stands.
 *  NoShell: footprints that have their own outer walls (the guest tower). Returns the lamps that flicker. */
KAMRA_API TArray<APointLight*> KamraBuildEstate(const FKamraRuntimeBuilder& B, const TArray<FBox2D>& NoShell);

KAMRA_API FKamraHotelWingResult BuildHotelWings(const FKamraRuntimeBuilder& B, FKamraWaypointGraph& Graph, const FKamraHotelWingLinks& Links);
