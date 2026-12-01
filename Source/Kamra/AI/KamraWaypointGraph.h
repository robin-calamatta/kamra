// KAMRA — a small authored waypoint graph for creature navigation (no navmesh needed).

#pragma once

#include "CoreMinimal.h"
#include "KamraWaypointGraph.generated.h"

USTRUCT(BlueprintType)
struct FKamraWaypoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint")
	FVector Location = FVector::ZeroVector;

	/** Zone id; zones can be closed off (e.g. the nursery until its door is unlocked). 0 = always open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint")
	int32 Zone = 0;

	/** Name for debugging ("Lobby", "Room311"...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint")
	FName Area;
};

/** Undirected graph of floor points. Paths are shortest by straight-line distance (Dijkstra). */
USTRUCT(BlueprintType)
struct KAMRA_API FKamraWaypointGraph
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoints")
	TArray<FKamraWaypoint> Points;

	/** Pairs of indices into Points. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoints")
	TArray<FIntPoint> Links;

	int32 Add(const FVector& Location, FName Area, int32 Zone = 0);
	void Link(int32 A, int32 B);

	/** Nearest point to Location among the open zones (INDEX_NONE if empty). */
	int32 FindNearest(const FVector& Location, const TSet<int32>& OpenZones) const;

	/** Indices from Start to Goal inclusive, empty if unreachable. Zones not in OpenZones are skipped (Start/Goal always allowed). */
	TArray<int32> FindPath(int32 Start, int32 Goal, const TSet<int32>& OpenZones) const;

	bool IsValidIndex(int32 Index) const { return Points.IsValidIndex(Index); }
	int32 Num() const { return Points.Num(); }
};
