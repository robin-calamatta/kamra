// KAMRA — a small authored waypoint graph for creature navigation (no navmesh needed).

#include "AI/KamraWaypointGraph.h"

int32 FKamraWaypointGraph::Add(const FVector& Location, FName Area, int32 Zone)
{
	FKamraWaypoint Point;
	Point.Location = Location;
	Point.Area = Area;
	Point.Zone = Zone;
	return Points.Add(Point);
}

void FKamraWaypointGraph::Link(int32 A, int32 B)
{
	if (Points.IsValidIndex(A) && Points.IsValidIndex(B) && A != B)
	{
		Links.AddUnique(FIntPoint(FMath::Min(A, B), FMath::Max(A, B)));
	}
}

int32 FKamraWaypointGraph::FindNearest(const FVector& Location, const TSet<int32>& OpenZones) const
{
	int32 Best = INDEX_NONE;
	double BestDist = TNumericLimits<double>::Max();
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		if (!OpenZones.Contains(Points[Index].Zone))
		{
			continue;
		}
		// Height matters less than floor distance.
		const FVector Delta = Points[Index].Location - Location;
		const double Dist = FVector(Delta.X, Delta.Y, Delta.Z * 0.25).SizeSquared();
		if (Dist < BestDist)
		{
			BestDist = Dist;
			Best = Index;
		}
	}
	return Best;
}

TArray<int32> FKamraWaypointGraph::FindPath(int32 Start, int32 Goal, const TSet<int32>& OpenZones) const
{
	TArray<int32> Path;
	if (!Points.IsValidIndex(Start) || !Points.IsValidIndex(Goal))
	{
		return Path;
	}
	if (Start == Goal)
	{
		Path.Add(Start);
		return Path;
	}

	TArray<TArray<int32>> Neighbours;
	Neighbours.SetNum(Points.Num());
	for (const FIntPoint& L : Links)
	{
		if (Points.IsValidIndex(L.X) && Points.IsValidIndex(L.Y))
		{
			Neighbours[L.X].Add(L.Y);
			Neighbours[L.Y].Add(L.X);
		}
	}

	TArray<double> Dist;
	TArray<int32> Prev;
	TArray<bool> Done;
	Dist.Init(TNumericLimits<double>::Max(), Points.Num());
	Prev.Init(INDEX_NONE, Points.Num());
	Done.Init(false, Points.Num());
	Dist[Start] = 0.0;

	for (int32 Iteration = 0; Iteration < Points.Num(); ++Iteration)
	{
		int32 Current = INDEX_NONE;
		double CurrentDist = TNumericLimits<double>::Max();
		for (int32 Index = 0; Index < Points.Num(); ++Index)
		{
			if (!Done[Index] && Dist[Index] < CurrentDist)
			{
				Current = Index;
				CurrentDist = Dist[Index];
			}
		}
		if (Current == INDEX_NONE || Current == Goal)
		{
			break;
		}
		Done[Current] = true;
		for (const int32 Next : Neighbours[Current])
		{
			const bool bAllowed = Next == Goal || OpenZones.Contains(Points[Next].Zone);
			if (!bAllowed || Done[Next])
			{
				continue;
			}
			const double Candidate = Dist[Current] + FVector::Dist(Points[Current].Location, Points[Next].Location);
			if (Candidate < Dist[Next])
			{
				Dist[Next] = Candidate;
				Prev[Next] = Current;
			}
		}
	}

	if (Prev[Goal] == INDEX_NONE)
	{
		return Path;
	}
	for (int32 Node = Goal; Node != INDEX_NONE; Node = Prev[Node])
	{
		Path.Insert(Node, 0);
	}
	return Path;
}
