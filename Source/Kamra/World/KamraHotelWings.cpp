// KAMRA — the rest of Hotel Kamra around the lobby: public rooms, service wing and the long guest corridor.

#include "World/KamraHotelWings.h"
#include "Kamra.h"
#include "Gameplay/KamraNightmareFX.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"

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

// ================================================================ The grounds
// Everything outside: the hotel's stone shell (found from the floors, so it fits whatever is built), snow, the drive,
// lamps, statues that turn to watch you, the frozen fountain, the graveyard, the pond, the gazebo, the service yard, the
// labyrinth's gate - and tall hedges round the whole estate.
namespace KamraGrounds
{
	struct FDoorGap { FVector2D At; bool bAlongY; float Width; };

	// The estate: everything inside the hedges. (The roof deck and Ward C lie well outside it.)
	const FVector2D GMin(-4600.0f, -5600.0f), GMax(9200.0f, 4600.0f);
	constexpr float Cell = 25.0f;

	struct FGrid
	{
		int32 NX = 0, NY = 0;
		TArray<uint8> Occ; // 0 outside, 1 building, 2 glass building (no shell)
		void Init() { NX = FMath::CeilToInt((GMax.X - GMin.X) / Cell); NY = FMath::CeilToInt((GMax.Y - GMin.Y) / Cell); Occ.Init(0, NX * NY); }
		uint8 At(int32 I, int32 J) const { return (I < 0 || J < 0 || I >= NX || J >= NY) ? 0 : Occ[J * NX + I]; }
		void Fill(const FBox2D& Box, uint8 Value)
		{
			const int32 I0 = FMath::Max(0, FMath::FloorToInt((Box.Min.X - GMin.X) / Cell)), I1 = FMath::Min(NX - 1, FMath::CeilToInt((Box.Max.X - GMin.X) / Cell) - 1);
			const int32 J0 = FMath::Max(0, FMath::FloorToInt((Box.Min.Y - GMin.Y) / Cell)), J1 = FMath::Min(NY - 1, FMath::CeilToInt((Box.Max.Y - GMin.Y) / Cell) - 1);
			for (int32 J = J0; J <= J1; ++J)
			{
				for (int32 I = I0; I <= I1; ++I)
				{
					const FVector2D C(GMin.X + (I + 0.5f) * Cell, GMin.Y + (J + 0.5f) * Cell);
					if (Box.IsInside(C) && (Value == 1 || Occ[J * NX + I] == 0)) { Occ[J * NX + I] = Value; }
				}
			}
		}
		/** Nothing built within Radius of P, and inside the hedges with room to spare. */
		bool Free(const FVector2D& P, float Radius) const
		{
			if (P.X - Radius < GMin.X + 260.0f || P.X + Radius > GMax.X - 260.0f || P.Y - Radius < GMin.Y + 260.0f || P.Y + Radius > GMax.Y - 260.0f)
			{
				return false;
			}
			const int32 R = FMath::CeilToInt(Radius / Cell);
			const int32 CI = FMath::FloorToInt((P.X - GMin.X) / Cell), CJ = FMath::FloorToInt((P.Y - GMin.Y) / Cell);
			for (int32 J = CJ - R; J <= CJ + R; ++J)
			{
				for (int32 I = CI - R; I <= CI + R; ++I)
				{
					if (At(I, J) != 0) { return false; }
				}
			}
			return true;
		}
	};
}

static void BuildGrounds(const FKamraRuntimeBuilder& B, FKamraHotelWingResult& Result, const TArray<FBox2D>& GlassRooms, const TArray<KamraGrounds::FDoorGap>& DoorGaps)
{
	using namespace KamraGrounds;
	const FKamraRuntimeKit& K = *B.Kit;
	UWorld* World = B.World;
	FRandomStream R(1955);
	const FLinearColor Moon(0.5f, 0.62f, 1.0f);
	UMaterialInterface* Stone = K.Mat(TEXT("MI_Stone_Grey"));
	UMaterialInterface* Hedge = K.Mat(TEXT("MI_Hedge")) ? K.Mat(TEXT("MI_Hedge")) : K.Mat(TEXT("MI_Fabric_ForestGreen"));
	UMaterialInterface* Gravel = K.Mat(TEXT("MI_Gravel")) ? K.Mat(TEXT("MI_Gravel")) : K.Mat(TEXT("MI_Stone_Grey"));
	UMaterialInterface* Snow = K.Mat(TEXT("MI_Snow"));
	UMaterialInterface* Iron = K.Mat(TEXT("MI_Iron"));
	UMaterialInterface* Bark = K.Mat(TEXT("MI_Wood_WalnutDark"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	auto Shape = [&](UStaticMesh* Mesh, const FVector& At, const FVector& Size, UMaterialInterface* Mat, const FRotator& Rot, bool bCollide)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(At, Rot, Params);
		if (A)
		{
			A->GetStaticMeshComponent()->SetStaticMesh(Mesh);
			A->GetStaticMeshComponent()->SetMaterial(0, Mat);
			A->SetActorScale3D(Size / 100.0f);
			A->SetActorEnableCollision(bCollide);
		}
		return A;
	};
	auto Cyl = [&](const FVector& Base, float Radius, float Height, UMaterialInterface* Mat, const FRotator& Rot, bool bCollide)
	{
		// The engine cylinder is 100 x 100 x 100, centred. Base is the bottom centre before rotation.
		const FVector Centre = Base + Rot.RotateVector(FVector(0, 0, Height * 0.5f));
		return Shape(K.Cylinder, Centre, FVector(Radius * 2.0f, Radius * 2.0f, Height), Mat, Rot, bCollide);
	};

	// ---- 1. What is building: every floor slab in the estate, the lift cars; glass rooms keep their glass.
	FGrid G;
	G.Init();
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
		if (!Mesh || Mesh->GetStaticMesh() != K.Cube)
		{
			continue;
		}
#if WITH_EDITOR
		if (It->GetActorLabel().StartsWith(TEXT("Exterior_")))
		{
			continue;
		}
#endif
		const FBox Box = It->GetComponentsBoundingBox();
		if (FMath::Abs(Box.Max.Z) < 6.0f && Box.GetSize().Z <= 40.0f && Box.GetSize().X >= 80.0f && Box.GetSize().Y >= 80.0f)
		{
			G.Fill(FBox2D(FVector2D(Box.Min), FVector2D(Box.Max)), 1);
		}
	}
	for (TActorIterator<AKamraLiftCar> It(World); It; ++It)
	{
		const FBox Box = It->GetComponentsBoundingBox();
		G.Fill(FBox2D(FVector2D(Box.Min) - FVector2D(20, 20), FVector2D(Box.Max) + FVector2D(20, 20)), 1);
	}
	for (const FBox2D& Glass : GlassRooms)
	{
		const int32 I0 = FMath::FloorToInt((Glass.Min.X - GMin.X) / Cell), I1 = FMath::CeilToInt((Glass.Max.X - GMin.X) / Cell);
		const int32 J0 = FMath::FloorToInt((Glass.Min.Y - GMin.Y) / Cell), J1 = FMath::CeilToInt((Glass.Max.Y - GMin.Y) / Cell);
		for (int32 J = FMath::Max(0, J0); J < FMath::Min(G.NY, J1); ++J)
		{
			for (int32 I = FMath::Max(0, I0); I < FMath::Min(G.NX, I1); ++I)
			{
				const FVector2D C(GMin.X + (I + 0.5f) * Cell, GMin.Y + (J + 0.5f) * Cell);
				if (Glass.IsInside(C)) { G.Occ[J * G.NX + I] = 2; }
			}
		}
	}

	// ---- 2. The stone shell: wherever building meets outside, a wall 30 cm out from the room, three storeys high.
	constexpr float ShellOut = 30.0f, ShellT = 30.0f, ShellH = 1150.0f, DoorH = 262.0f;
	int32 Pieces = 0;
	auto InGap = [&](const FVector2D& P, bool bAlongY, float& OutHalf) -> const FDoorGap*
	{
		for (const FDoorGap& Gap : DoorGaps)
		{
			if (Gap.bAlongY == bAlongY && FVector2D::Distance(Gap.At, P) < Gap.Width * 0.5f + 80.0f)
			{
				const float Along = bAlongY ? FMath::Abs(P.Y - Gap.At.Y) : FMath::Abs(P.X - Gap.At.X);
				const float Across = bAlongY ? FMath::Abs(P.X - Gap.At.X) : FMath::Abs(P.Y - Gap.At.Y);
				if (Along < Gap.Width * 0.5f && Across < 90.0f) { OutHalf = Gap.Width * 0.5f; return &Gap; }
			}
		}
		return nullptr;
	};
	// A run of shell wall from A to B (along the run), at Fixed (the wall line), facing Out.
	auto ShellRun = [&](bool bAlongY, float Fixed, float A, float Bv, float OutSign, bool bExtA, bool bExtB)
	{
		const float Centre = Fixed + OutSign * (ShellOut + ShellT * 0.5f);
		const float Len = Bv - A;
		auto Piece = [&](float From, float To, float Z0, float Z1)
		{
			if (To - From < 1.0f) { return; }
			const float Mid = (From + To) * 0.5f, L = To - From;
			const FVector C = bAlongY ? FVector(Centre, Mid, (Z0 + Z1) * 0.5f) : FVector(Mid, Centre, (Z0 + Z1) * 0.5f);
			const FVector S = bAlongY ? FVector(ShellT, L, Z1 - Z0) : FVector(L, ShellT, Z1 - Z0);
			B.Box(C, S, Stone);
			++Pieces;
		};
		// Door gaps cut through the shell, with a lintel and jambs back to the room's wall.
		TArray<TPair<float, float>> Cuts;
		for (const FDoorGap& Gap : DoorGaps)
		{
			if (Gap.bAlongY != bAlongY) { continue; }
			const float GapFixed = bAlongY ? Gap.At.X : Gap.At.Y;
			const float GapAlong = bAlongY ? Gap.At.Y : Gap.At.X;
			if (FMath::Abs(GapFixed - Fixed) < 60.0f && GapAlong > A && GapAlong < Bv)
			{
				Cuts.Add({ GapAlong - Gap.Width * 0.5f, GapAlong + Gap.Width * 0.5f });
			}
		}
		float Cursor = A - (bExtA ? ShellOut + ShellT : 0.0f); // reach round outside corners only
		const float End = Bv + (bExtB ? ShellOut + ShellT : 0.0f);
		Cuts.Sort([](const TPair<float, float>& X, const TPair<float, float>& Y) { return X.Key < Y.Key; });
		for (const TPair<float, float>& Cut : Cuts)
		{
			Piece(Cursor, Cut.Key, 0.0f, ShellH);
			Piece(Cut.Key, Cut.Value, DoorH, ShellH);
			for (const float Edge : { Cut.Key - 10.0f, Cut.Value + 10.0f })
			{
				// a jamb closing the gap between the room's wall and the shell
				const float Depth = ShellOut + ShellT + 12.0f;
				const float JC = Fixed + OutSign * (Depth * 0.5f);
				B.Box(bAlongY ? FVector(JC, Edge, DoorH * 0.5f) : FVector(Edge, JC, DoorH * 0.5f), bAlongY ? FVector(Depth, 20, DoorH) : FVector(20, Depth, DoorH), Stone);
			}
			const float FC = Fixed + OutSign * ((ShellOut + ShellT) * 0.5f);
			B.Box(bAlongY ? FVector(FC, (Cut.Key + Cut.Value) * 0.5f, -1.0f) : FVector((Cut.Key + Cut.Value) * 0.5f, FC, -1.0f),
				bAlongY ? FVector(ShellOut + ShellT + 14.0f, Cut.Value - Cut.Key, 2.0f) : FVector(Cut.Value - Cut.Key, ShellOut + ShellT + 14.0f, 2.0f), Stone); // threshold
			Cursor = Cut.Value;
		}
		Piece(Cursor, End, 0.0f, ShellH);
		// Cornice
		const float CC = Fixed + OutSign * (ShellOut + ShellT + 10.0f);
		B.Box(bAlongY ? FVector(CC, (A + Bv) * 0.5f, ShellH) : FVector((A + Bv) * 0.5f, CC, ShellH), bAlongY ? FVector(60, Len + 120.0f, 40) : FVector(Len + 120.0f, 60, 40), Stone);
		// Windows on the floors above (some lit; in one or two, someone is standing); shutters on the ground floor.
		const float Face = Fixed + OutSign * (ShellOut + ShellT + 2.0f);
		for (float At = A + 175.0f; At < Bv - 175.0f; At += 350.0f)
		{
			bool bNearCut = false;
			for (const TPair<float, float>& Cut : Cuts) { bNearCut |= At > Cut.Key - 120.0f && At < Cut.Value + 120.0f; }
			if (bNearCut) { continue; }
			for (const float Z : { 560.0f, 880.0f })
			{
				const bool bLit = R.FRand() < 0.14f;
				const FVector C = bAlongY ? FVector(Face, At, Z) : FVector(At, Face, Z);
				B.Box(C, bAlongY ? FVector(6, 140, 190) : FVector(140, 6, 190), Bark);
				const FVector Pane = C + (bAlongY ? FVector(OutSign * 3.0f, 0, 0) : FVector(0, OutSign * 3.0f, 0));
				B.Box(Pane, bAlongY ? FVector(4, 116, 166) : FVector(116, 4, 166), K.Mat(bLit ? TEXT("MI_Lampshade_Ivory") : TEXT("MI_Glass_Night")));
				if (bLit && R.FRand() < 0.3f)
				{
					// a figure in the lit window, very still
					B.Box(Pane + (bAlongY ? FVector(OutSign * 1.5f, R.FRandRange(-20, 20), -25) : FVector(R.FRandRange(-20, 20), OutSign * 1.5f, -25)),
						bAlongY ? FVector(3, 34, 120) : FVector(34, 3, 120), K.Mat(TEXT("MI_Plastic_Black")));
				}
			}
			const FVector Sh = bAlongY ? FVector(Face, At, 170) : FVector(At, Face, 170);
			B.Box(Sh, bAlongY ? FVector(8, 120, 190) : FVector(120, 8, 190), Bark);   // shutters, closed
		}
	};
	// Vertical boundaries (wall lines along Y)
	for (int32 I = -1; I < G.NX; ++I)
	{
		for (const int32 Dir : { 1, -1 })
		{
			int32 RunStart = -1;
			for (int32 J = 0; J <= G.NY; ++J)
			{
				const bool bEdge = J < G.NY && G.At(I + (Dir > 0 ? 0 : 1), J) == 1 && G.At(I + (Dir > 0 ? 1 : 0), J) == 0;
				if (bEdge && RunStart < 0) { RunStart = J; }
				if (!bEdge && RunStart >= 0)
				{
					const float X = GMin.X + (I + 1) * Cell;
					const int32 In = I + (Dir > 0 ? 0 : 1), Out = I + (Dir > 0 ? 1 : 0);
					const bool bExtA = G.At(In, RunStart - 1) == 0 && G.At(Out, RunStart - 1) == 0;
					const bool bExtB = G.At(In, J) == 0 && G.At(Out, J) == 0;
					ShellRun(true, X, GMin.Y + RunStart * Cell, GMin.Y + J * Cell, (float)Dir, bExtA, bExtB);
					RunStart = -1;
				}
			}
		}
	}
	// Horizontal boundaries (wall lines along X)
	for (int32 J = -1; J < G.NY; ++J)
	{
		for (const int32 Dir : { 1, -1 })
		{
			int32 RunStart = -1;
			for (int32 I = 0; I <= G.NX; ++I)
			{
				const bool bEdge = I < G.NX && G.At(I, J + (Dir > 0 ? 0 : 1)) == 1 && G.At(I, J + (Dir > 0 ? 1 : 0)) == 0;
				if (bEdge && RunStart < 0) { RunStart = I; }
				if (!bEdge && RunStart >= 0)
				{
					const float Y = GMin.Y + (J + 1) * Cell;
					const int32 In = J + (Dir > 0 ? 0 : 1), Out = J + (Dir > 0 ? 1 : 0);
					const bool bExtA = G.At(RunStart - 1, In) == 0 && G.At(RunStart - 1, Out) == 0;
					const bool bExtB = G.At(I, In) == 0 && G.At(I, Out) == 0;
					ShellRun(false, Y, GMin.X + RunStart * Cell, GMin.X + I * Cell, (float)Dir, bExtA, bExtB);
					RunStart = -1;
				}
			}
		}
	}
	UE_LOG(LogKamra, Display, TEXT("Grounds: %d shell pieces."), Pieces);
	// The shell's footprint counts as building for everything below.
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		TArray<uint8> Grown = G.Occ;
		for (int32 J = 0; J < G.NY; ++J)
		{
			for (int32 I = 0; I < G.NX; ++I)
			{
				if (G.Occ[J * G.NX + I] == 0 && (G.At(I + 1, J) || G.At(I - 1, J) || G.At(I, J + 1) || G.At(I, J - 1))) { Grown[J * G.NX + I] = 1; }
			}
		}
		G.Occ = Grown;
	}

	// ---- 3. Snow over everything (a little below the floors), and the hedges round the estate.
	for (float X = GMin.X - 400.0f; X < GMax.X + 400.0f; X += 2000.0f)
	{
		for (float Y = GMin.Y - 400.0f; Y < GMax.Y + 400.0f; Y += 2000.0f)
		{
			B.Box(FVector(X + 1000.0f, Y + 1000.0f, -12.0f), FVector(2000.0f, 2000.0f, 20.0f), Snow);
		}
	}
	const float HedgeH = 540.0f, HedgeT = 220.0f;
	const float GateX = -400.0f, GateW = 520.0f;
	auto HedgeRun = [&](const FVector2D& From, const FVector2D& To, const FVector2D& Inward)
	{
		const FVector2D Dir = (To - From).GetSafeNormal();
		const float Len = FVector2D::Distance(From, To);
		const bool bAlongX = FMath::Abs(Dir.X) > 0.5f;
		for (float S = 0.0f; S < Len; S += 900.0f)
		{
			const float L = FMath::Min(900.0f, Len - S);
			const FVector2D Mid = From + Dir * (S + L * 0.5f);
			const float H = HedgeH + R.FRandRange(-30.0f, 40.0f);
			const float T = HedgeT + R.FRandRange(-20.0f, 20.0f);
			B.Box(FVector(Mid.X, Mid.Y, H * 0.5f), bAlongX ? FVector(L + 4.0f, T, H) : FVector(T, L + 4.0f, H), Hedge);
			// clipped but overgrown: lumps along the top and the inner face
			for (float U = 60.0f; U < L; U += R.FRandRange(140.0f, 220.0f))
			{
				const FVector2D P = From + Dir * (S + U);
				Shape(Sphere, FVector(P.X, P.Y, H - 20.0f), FVector(R.FRandRange(150, 230), R.FRandRange(150, 230), R.FRandRange(80, 130)), Hedge, FRotator(0, R.FRandRange(0, 90), 0), false);
				const FVector2D In = P + Inward * (T * 0.5f - 10.0f);
				Shape(Sphere, FVector(In.X, In.Y, R.FRandRange(90.0f, H - 90.0f)), FVector(R.FRandRange(60, 110), R.FRandRange(60, 110), R.FRandRange(120, 220)) * (bAlongX ? FVector(1.6f, 0.7f, 1.0f) : FVector(0.7f, 1.6f, 1.0f)), Hedge, FRotator::ZeroRotator, false);
			}
		}
	};
	// north, open at the labyrinth gate (X 2200, section 12) and the Memory Walk's staff gate (X 8500, KamraHedgeMaze.cpp)
	HedgeRun(FVector2D(GMin.X, GMax.Y), FVector2D(1960.0f, GMax.Y), FVector2D(0, -1));
	HedgeRun(FVector2D(2440.0f, GMax.Y), FVector2D(8280.0f, GMax.Y), FVector2D(0, -1));
	HedgeRun(FVector2D(8720.0f, GMax.Y), FVector2D(GMax.X, GMax.Y), FVector2D(0, -1));
	HedgeRun(FVector2D(GMin.X, GMin.Y), FVector2D(GMin.X, GMax.Y), FVector2D(1, 0));        // west
	HedgeRun(FVector2D(GMax.X, GMin.Y), FVector2D(GMax.X, GMax.Y), FVector2D(-1, 0));       // east
	HedgeRun(FVector2D(GMin.X, GMin.Y), FVector2D(GateX - GateW * 0.5f, GMin.Y), FVector2D(0, 1)); // south, either side of the gates
	HedgeRun(FVector2D(GateX + GateW * 0.5f, GMin.Y), FVector2D(GMax.X, GMin.Y), FVector2D(0, 1));
	// The main gates: stone pillars, iron bars, a chain. Shut.
	for (const float Side : { -1.0f, 1.0f })
	{
		const float X = GateX + Side * (GateW * 0.5f + 40.0f);
		B.Box(FVector(X, GMin.Y, 330.0f), FVector(90, 90, 660), Stone);
		B.Box(FVector(X, GMin.Y, 680.0f), FVector(120, 120, 40), Stone);
		Shape(Sphere, FVector(X, GMin.Y, 740.0f), FVector(70, 70, 70), Stone, FRotator::ZeroRotator, false);
	}
	for (float X = GateX - GateW * 0.5f + 10.0f; X < GateX + GateW * 0.5f; X += 16.0f)
	{
		Cyl(FVector(X, GMin.Y, 0), 2.0f, 360.0f + 30.0f * FMath::Sin((X - GateX) / GateW * PI + PI * 0.5f), Iron, FRotator::ZeroRotator, false);
	}
	for (const float Z : { 40.0f, 180.0f, 320.0f })
	{
		B.Box(FVector(GateX, GMin.Y, Z), FVector(GateW, 6, 6), Iron);
	}
	if (AStaticMeshActor* Shut = B.Box(FVector(GateX, GMin.Y, 400.0f), FVector(GateW, 40, 800), nullptr)) { Shut->SetActorHiddenInGame(true); }
	if (AKamraInteractProp* Gates = World->SpawnActor<AKamraInteractProp>(FVector(GateX, GMin.Y + 40.0f, 150.0f), FRotator::ZeroRotator))
	{
		Gates->Volume->SetBoxExtent(FVector(GateW * 0.5f, 25.0f, 140.0f));
		Gates->Prompt = LOCTEXT("GatesPrompt", "Try the gates");
		Gates->NoiseRadius = 600.0f;
		Gates->UseSound = K.Sound(TEXT("SFX_Door_Locked_Rattle"));
		Gates->Lines = { LOCTEXT("Gates0", "The gates are chained, and the chain has frozen to the bars. Beyond them the drive goes down into the snow and does not come up again."),
			LOCTEXT("Gates1", "You rattle the chain. Behind you, up at the hotel, a window lights, and somebody stands in it to watch."),
			LOCTEXT("Gates2", "There is no road out. There has never been a road out. You came up it, though. Didn't you?") };
	}
	B.Light(FVector(GateX, GMin.Y + 200.0f, 420.0f), 3.0f, Moon, 900.0f);

	// ---- 4. Paths: the drive from the porch to the gates, and gravel walks round the house.
	TArray<FBox2D> PathBoxes;
	auto Path = [&](const FVector2D& From, const FVector2D& To, float Width)
	{
		const FVector2D Dir = (To - From).GetSafeNormal();
		const float Len = FVector2D::Distance(From, To);
		for (float S = 0.0f; S < Len; S += 200.0f)
		{
			const float L = FMath::Min(200.0f, Len - S);
			const FVector2D Mid = From + Dir * (S + L * 0.5f);
			if (!G.Free(Mid, Width * 0.5f) && !(Mid.Y < -500.0f && Mid.Y > -1450.0f && FMath::Abs(Mid.X) < 800.0f))
			{
				continue; // never through a wall
			}
			const bool bAlongX = FMath::Abs(Dir.X) > 0.5f;
			B.Box(FVector(Mid.X, Mid.Y, -1.0f), bAlongX ? FVector(L + 2.0f, Width, 2.0f) : FVector(Width, L + 2.0f, 2.0f), Gravel);
			PathBoxes.Add(FBox2D(Mid - FVector2D(bAlongX ? L : Width, bAlongX ? Width : L) * 0.5f, Mid + FVector2D(bAlongX ? L : Width, bAlongX ? Width : L) * 0.5f));
		}
	};
	auto OffPath = [&](const FVector2D& P, float Clear)
	{
		for (const FBox2D& Box : PathBoxes) { if (Box.ExpandBy(Clear).IsInside(P)) { return false; } }
		return true;
	};
	Path(FVector2D(GateX, -1450.0f), FVector2D(GateX, GMin.Y + 150.0f), 520.0f);                 // the drive
	Path(FVector2D(GateX, -4300.0f), FVector2D(GMax.X - 700.0f, -4300.0f), 300.0f);              // south walk, east to the service yard
	Path(FVector2D(GMax.X - 700.0f, -4300.0f), FVector2D(GMax.X - 700.0f, GMax.Y - 700.0f), 300.0f); // east walk, north to the gazebo
	Path(FVector2D(GateX, -2700.0f), FVector2D(GMin.X + 700.0f, -2700.0f), 300.0f);              // west to the fountain and the pond
	Path(FVector2D(GMin.X + 700.0f, -2700.0f), FVector2D(GMin.X + 700.0f, GMax.Y - 700.0f), 300.0f); // west walk, north to the graveyard
	Path(FVector2D(GMin.X + 700.0f, GMax.Y - 700.0f), FVector2D(GMax.X - 700.0f, GMax.Y - 700.0f), 300.0f); // north walk, behind the house
	Path(FVector2D(-2900.0f - 60.0f, -1000.0f), FVector2D(GMin.X + 700.0f, -1000.0f), 260.0f);     // the library's garden door
	Path(FVector2D(3400.0f, -1860.0f), FVector2D(3400.0f, -4300.0f), 260.0f);                    // the kitchen yard
	Path(FVector2D(5360.0f, -850.0f), FVector2D(GMax.X - 700.0f, -850.0f), 260.0f);              // the laundry yard
	Path(FVector2D(1200.0f, -3660.0f), FVector2D(1200.0f, -4300.0f), 260.0f);                    // out of the broken panes

	// ---- 5. Lamps along the walks (a few dead; some never settle)
	auto LampPost = [&](const FVector2D& P, bool bDead, bool bFlicker)
	{
		if (!G.Free(P, 60.0f)) { return; }
		Cyl(FVector(P.X, P.Y, 0), 9.0f, 330.0f, Iron, FRotator::ZeroRotator, true);
		B.Box(FVector(P.X, P.Y, 350.0f), FVector(34, 34, 44), K.Mat(bDead ? TEXT("MI_Glass_Night") : TEXT("MI_Lampshade_Ivory")));
		B.Box(FVector(P.X, P.Y, 376.0f), FVector(42, 42, 8), Iron);
		if (!bDead)
		{
			APointLight* Light = B.Light(FVector(P.X, P.Y, 345.0f), 9.0f, Tungsten, 900.0f);
			if (Light && bFlicker) { Result.FlickerLights.Add(Light); }
		}
	};
	for (float Y = -1800.0f; Y > GMin.Y + 400.0f; Y -= 700.0f)
	{
		LampPost(FVector2D(GateX - 330.0f, Y), R.FRand() < 0.15f, R.FRand() < 0.3f);
		LampPost(FVector2D(GateX + 330.0f, Y - 350.0f), R.FRand() < 0.15f, R.FRand() < 0.3f);
	}
	for (float T = 0.0f; T < 1.0f; T += 0.08f)
	{
		LampPost(FVector2D(FMath::Lerp(GateX + 600.0f, GMax.X - 900.0f, T), -4520.0f), R.FRand() < 0.25f, R.FRand() < 0.3f);
		LampPost(FVector2D(GMax.X - 920.0f, FMath::Lerp(-3800.0f, GMax.Y - 900.0f, T)), R.FRand() < 0.25f, R.FRand() < 0.3f);
		LampPost(FVector2D(GMin.X + 920.0f, FMath::Lerp(-2400.0f, GMax.Y - 900.0f, T)), R.FRand() < 0.25f, R.FRand() < 0.3f);
		LampPost(FVector2D(FMath::Lerp(GMin.X + 900.0f, GMax.X - 900.0f, T), GMax.Y - 920.0f), R.FRand() < 0.3f, R.FRand() < 0.3f);
	}

	// ---- 6. Statues along the drive. They are facing the house. Until you look away.
	if (UStaticMesh* Figure = K.Mesh(TEXT("SM_GardenFigure")))
	{
		for (float Y = -2100.0f; Y > GMin.Y + 900.0f; Y -= 1100.0f)
		{
			for (const float Side : { -1.0f, 1.0f })
			{
				const FVector2D P(GateX + Side * 470.0f, Y + (Side > 0 ? -550.0f : 0.0f));
				if (!G.Free(P, 120.0f)) { continue; }
				B.Box(FVector(P.X, P.Y, 30.0f), FVector(110, 110, 60), Stone); // plinth
				if (AKamraWatcher* Statue = World->SpawnActor<AKamraWatcher>(FVector(P.X, P.Y, 60.0f), FRotator(0, 90.0f, 0)))
				{
					Statue->MeshYaw = -90.0f;
					Statue->SetMesh(Figure, Stone);
					Statue->Home = FBox(FVector(P.X - 1.0f, P.Y - 1.0f, 0), FVector(P.X + 1.0f, P.Y + 1.0f, 0)); // they only turn
				}
			}
		}
	}

	// ---- 7. The frozen fountain, benches
	const FVector2D Fountain(-2300.0f, -2700.0f);
	if (G.Free(Fountain, 500.0f))
	{
		Shape(K.Cylinder, FVector(Fountain.X, Fountain.Y, -0.5f), FVector(1300, 1300, 2), Gravel, FRotator::ZeroRotator, false);
		if (UStaticMesh* Mesh = K.Mesh(TEXT("SM_Fountain_Frozen"))) { B.Prop(Mesh, FVector(Fountain.X, Fountain.Y, 0), 0.0f, true); }
		if (UStaticMesh* Bench = K.Mesh(TEXT("SM_Bench_Iron")))
		{
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const float A = Index * 90.0f + 45.0f;
				const FVector2D P = Fountain + FVector2D(FMath::Cos(FMath::DegreesToRadians(A)), FMath::Sin(FMath::DegreesToRadians(A))) * 560.0f;
				B.Prop(Bench, FVector(P.X, P.Y, 0), A + 180.0f, true);
			}
		}
		B.Light(FVector(Fountain.X, Fountain.Y, 600.0f), 4.0f, Moon, 1200.0f);
	}

	// ---- 8. The pond, frozen, with a hole in it
	const FVector2D Pond(-3200.0f, -4500.0f);
	if (G.Free(Pond, 650.0f) && OffPath(Pond, 300.0f))
	{
		Shape(K.Cylinder, FVector(Pond.X, Pond.Y, 0.5f), FVector(1500, 1100, 3), K.Mat(TEXT("MI_Ice")), FRotator::ZeroRotator, false);
		Shape(K.Cylinder, FVector(Pond.X + 200.0f, Pond.Y - 80.0f, 1.6f), FVector(95, 80, 2.2f), K.Mat(TEXT("MI_Water_Black")), FRotator::ZeroRotator, false); // the hole: black water, flush with the ice
		for (int32 Reed = 0; Reed < 40; ++Reed)
		{
			const float A = R.FRandRange(0.0f, 2.0f * PI);
			const FVector2D P = Pond + FVector2D(FMath::Cos(A) * 780.0f, FMath::Sin(A) * 580.0f) * R.FRandRange(0.95f, 1.1f);
			Cyl(FVector(P.X, P.Y, 0), 1.5f, R.FRandRange(60.0f, 140.0f), Bark, FRotator(R.FRandRange(-12, 12), 0, R.FRandRange(-12, 12)), false);
		}
		if (AKamraInteractProp* Hole = World->SpawnActor<AKamraInteractProp>(FVector(Pond.X + 200.0f, Pond.Y - 80.0f, 30.0f), FRotator::ZeroRotator))
		{
			Hole->Volume->SetBoxExtent(FVector(60, 60, 30));
			Hole->Prompt = LOCTEXT("HolePrompt", "Look into the hole in the ice");
			Hole->NoiseRadius = 0.0f;
			Hole->Lines = { LOCTEXT("Hole0", "A hole in the ice, about the size of a child. It has frozen over again, very thinly. Underneath, something pale is pressed against the ice, looking up."),
				LOCTEXT("Hole1", "You look again. Nothing under the ice now. Only, on the far side of the pond, a line of small footprints going away from it.") };
		}
	}

	// ---- 9. The graveyard, north-west, behind a low iron fence. The names are the Winter Ball's.
	const FVector2D Yard(-3000.0f, 3000.0f);
	if (G.Free(Yard, 700.0f))
	{
		const FVector2D H(800.0f, 650.0f);
		for (float X = -H.X; X <= H.X; X += 100.0f)
		{
			for (const float Y : { -H.Y, H.Y })
			{
				if (Y < 0 && FMath::Abs(X) < 120.0f) { continue; } // the way in
				Cyl(FVector(Yard.X + X, Yard.Y + Y, 0), 2.5f, 110.0f, Iron, FRotator::ZeroRotator, false);
			}
		}
		for (float Y = -H.Y; Y <= H.Y; Y += 100.0f)
		{
			for (const float X : { -H.X, H.X }) { Cyl(FVector(Yard.X + X, Yard.Y + Y, 0), 2.5f, 110.0f, Iron, FRotator::ZeroRotator, false); }
		}
		for (const float Z : { 30.0f, 100.0f })
		{
			B.Box(FVector(Yard.X, Yard.Y + H.Y, Z), FVector(H.X * 2.0f, 4, 4), Iron);
			B.Box(FVector(Yard.X - H.X, Yard.Y, Z), FVector(4, H.Y * 2.0f, 4), Iron);
			B.Box(FVector(Yard.X + H.X, Yard.Y, Z), FVector(4, H.Y * 2.0f, 4), Iron);
			B.Box(FVector(Yard.X - H.X * 0.5f - 60.0f, Yard.Y - H.Y, Z), FVector(H.X - 120.0f, 4, 4), Iron);
			B.Box(FVector(Yard.X + H.X * 0.5f + 60.0f, Yard.Y - H.Y, Z), FVector(H.X - 120.0f, 4, 4), Iron);
		}
		struct FStone { const TCHAR* Name; const TCHAR* Dates; };
		const FStone Stones[] = {
			{ TEXT("AGNES KELL"), TEXT("1911 - 1955") }, { TEXT("GERALD KELL"), TEXT("1906 - 1955") }, { TEXT("LORNA VALE"), TEXT("1920 - 1955") },
			{ TEXT("FRANK ASHBY"), TEXT("1924 - 1955") }, { TEXT("JUNE ASHBY"), TEXT("1926 - 1955") }, { TEXT("MARGARET HARROW"), TEXT("1914 - 1955") },
			{ TEXT("SALLY MORROW"), TEXT("AGED 6") }, { TEXT("PETER LANE"), TEXT("AGED 8") }, { TEXT("THOMAS PRICE"), TEXT("NOT FOUND") },
			{ TEXT("SILAS ORME"), TEXT("RETURNED") }, { TEXT("C. M."), TEXT("IT'S COLD") }, { TEXT("DANIEL MERCER"), TEXT("1964 -") },
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Stones); ++Index)
		{
			const FVector P(Yard.X - 600.0f + (Index % 4) * 400.0f, Yard.Y - 300.0f + (Index / 4) * 320.0f, 0.0f);
			const float Lean = R.FRandRange(-6.0f, 6.0f);
			const bool bSmall = Index == 6 || Index == 7 || Index == 8 || Index == 10;
			const float Hgt = bSmall ? 70.0f : 105.0f;
			B.Box(P + FVector(0, 0, Hgt * 0.5f), FVector(bSmall ? 50.0f : 70.0f, 16.0f, Hgt), Stone, FRotator(0, R.FRandRange(-5, 5), Lean));
			Shape(Sphere, P + FVector(0, 0, Hgt), FVector(bSmall ? 50.0f : 70.0f, 16.0f, 36.0f), Stone, FRotator(0, 0, Lean), false);
			if (AKamraBloodWriting* Words = World->SpawnActor<AKamraBloodWriting>(P + FVector(0, -9.0f, Hgt * 0.62f), FRotator(0, -90.0f, 0)))
			{
				Words->bAppearsUnseen = false;
				Words->SetWords(FText::FromString(FString::Printf(TEXT("%s\n%s"), Stones[Index].Name, Stones[Index].Dates)), bSmall ? 7.0f : 8.0f);
				Words->Text->SetTextRenderColor(FColor(38, 36, 34));
			}
			if (Index >= 8)
			{
				if (AKamraInteractProp* Grave = World->SpawnActor<AKamraInteractProp>(P + FVector(0, -40.0f, 60.0f), FRotator::ZeroRotator))
				{
					Grave->Volume->SetBoxExtent(FVector(45, 30, 60));
					Grave->Prompt = LOCTEXT("GravePrompt", "Brush the snow off the stone");
					Grave->NoiseRadius = 0.0f;
					switch (Index)
					{
					case 8: Grave->Lines = { LOCTEXT("Grave8", "THOMAS PRICE. NOT FOUND. Somebody has pushed a toy wooden block into the snow at the foot of it, recently. Very recently. It is still warm.") }; break;
					case 9: Grave->Lines = { LOCTEXT("Grave9", "SILAS ORME. RETURNED. The ground in front of it has never been disturbed. Whatever is under this stone did not stay there.") }; break;
					case 10: Grave->Lines = { LOCTEXT("Grave10", "Only initials, and three words. The snow has been brushed off it already, by someone with very small hands.") }; break;
					default: Grave->Lines = { LOCTEXT("Grave11", "DANIEL MERCER. 1964 - . The stone is new. The ground in front of it has been dug, neatly, and left open. It is about your size.") }; break;
					}
				}
			}
		}
		B.Light(FVector(Yard.X, Yard.Y, 700.0f), 3.0f, Moon, 1300.0f);
	}

	// ---- 10. The gazebo, north-east, where someone carved their initials
	const FVector2D Gazebo(6600.0f, 2600.0f);
	if (G.Free(Gazebo, 450.0f))
	{
		Shape(K.Cylinder, FVector(Gazebo.X, Gazebo.Y, 10.0f), FVector(760, 760, 20), Bark, FRotator::ZeroRotator, true);
		for (int32 Post = 0; Post < 8; ++Post)
		{
			const float A = Post * PI / 4.0f;
			const FVector2D P = Gazebo + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 340.0f;
			Cyl(FVector(P.X, P.Y, 20.0f), 9.0f, 280.0f, K.Mat(TEXT("MI_Paint_Cream")), FRotator::ZeroRotator, true);
			if (Post != 6) { B.Box(FVector(P.X, P.Y, 110.0f) + FVector(FMath::Cos(A + PI / 8.0f), FMath::Sin(A + PI / 8.0f), 0) * 130.0f, FVector(270, 6, 6), K.Mat(TEXT("MI_Paint_Cream")), FRotator(0, FMath::RadiansToDegrees(A + PI / 8.0f) + 90.0f, 0)); }
		}
		if (Cone) { Shape(Cone, FVector(Gazebo.X, Gazebo.Y, 400.0f), FVector(860, 860, 240), Bark, FRotator::ZeroRotator, false); }
		if (AKamraInteractProp* Rail = World->SpawnActor<AKamraInteractProp>(FVector(Gazebo.X, Gazebo.Y - 300.0f, 110.0f), FRotator::ZeroRotator))
		{
			Rail->Volume->SetBoxExtent(FVector(120, 30, 40));
			Rail->Prompt = LOCTEXT("RailPrompt", "Look at the carving in the rail");
			Rail->NoiseRadius = 0.0f;
			Rail->Lines = { LOCTEXT("Rail0", "Initials cut into the rail with a penknife: D.M. + C.M. A heart round them, lopsided, the way a twelve-year-old would do it to make his sister stop asking."),
				LOCTEXT("Rail1", "Under it, newer, deeper, in capitals: STILL HERE. The cuts are clean. The shavings are lying on the snow.") };
		}
		B.Light(FVector(Gazebo.X, Gazebo.Y, 250.0f), 2.0f, Tungsten, 500.0f);
	}

	// ---- 11. The service yard, south-east: a shed, the woodpile, the coal, the washing line
	const FVector2D Shed(6800.0f, -2600.0f);
	if (G.Free(Shed, 500.0f))
	{
		B.Box(FVector(Shed.X, Shed.Y, 160.0f), FVector(600, 420, 320), Bark);
		B.Box(FVector(Shed.X, Shed.Y, 340.0f), FVector(660, 480, 30), K.Mat(TEXT("MI_Rubber_Black")), FRotator(0, 0, 6.0f));
		B.Prop(K.Mesh(TEXT("SM_Door_Leaf")), FVector(Shed.X, Shed.Y - 212.0f, 0), -90.0f);
		if (AKamraInteractProp* Door = World->SpawnActor<AKamraInteractProp>(FVector(Shed.X, Shed.Y - 240.0f, 110.0f), FRotator::ZeroRotator))
		{
			Door->Volume->SetBoxExtent(FVector(60, 20, 110));
			Door->Prompt = LOCTEXT("ShedPrompt", "Try the shed door");
			Door->UseSound = K.Sound(TEXT("SFX_Door_Locked_Rattle"));
			Door->Lines = { LOCTEXT("Shed0", "Padlocked. Through the gap at the hinge: tools, a sledge, and a row of children's boots, lined up very neatly, all of them wet."),
				LOCTEXT("Shed1", "Something inside knocks back. Twice. Low down.") };
		}
		for (int32 Log = 0; Log < 18; ++Log)
		{
			Cyl(FVector(Shed.X - 520.0f + (Log % 6) * 2.0f, Shed.Y - 150.0f + (Log % 6) * 50.0f, 20.0f + (Log / 6) * 36.0f), 17.0f, 120.0f, Bark, FRotator(0, 0, 90.0f), Log < 6);
		}
		Shape(Sphere, FVector(Shed.X + 520.0f, Shed.Y + 100.0f, 0.0f), FVector(380, 300, 160), K.Mat(TEXT("MI_Plastic_Black")), FRotator::ZeroRotator, true); // coal
		for (const float X : { -600.0f, 600.0f })
		{
			Cyl(FVector(Shed.X + X, Shed.Y + 650.0f, 0), 5.0f, 230.0f, Bark, FRotator::ZeroRotator, true);
		}
		B.Box(FVector(Shed.X, Shed.Y + 650.0f, 220.0f), FVector(1200, 2, 2), K.Mat(TEXT("MI_Rope")) ? K.Mat(TEXT("MI_Rope")) : Iron);
		for (int32 Sheet = 0; Sheet < 4; ++Sheet)
		{
			B.Box(FVector(Shed.X - 420.0f + Sheet * 280.0f, Shed.Y + 650.0f, 150.0f), FVector(180, 2, 140), K.Mat(TEXT("MI_Linen_Ivory")), FRotator(0, R.FRandRange(-8, 8), R.FRandRange(-4, 4)));
		}
		B.Light(FVector(Shed.X, Shed.Y - 300.0f, 300.0f), 4.0f, Tungsten, 700.0f);
	}

	// ---- 12. The labyrinth's gate in the north hedge: the Memory Walk is out there, beyond the hotel.
	const float LabX = 2200.0f;
	{
		const float Y = GMax.Y;
		for (const float Side : { -1.0f, 1.0f })
		{
			B.Box(FVector(LabX + Side * 330.0f, Y - 60.0f, 140.0f), FVector(200, 80, 280), Stone);
			// (the rows beyond are the hedge maze: KamraBuildHedgeMaze)
		}
			// The gate stands open, both leaves frozen back against the hedge: the Memory Walk (the hedge maze) is through it.
		for (const float Side : { -1.0f, 1.0f })
		{
			for (float D = 10.0f; D < 220.0f; D += 15.0f)
			{
				Cyl(FVector(LabX + Side * 230.0f, Y - 40.0f - D, 0), 2.0f, 280.0f, Iron, FRotator::ZeroRotator, false);
			}
		}
		if (AKamraInteractProp* Plaque = World->SpawnActor<AKamraInteractProp>(FVector(LabX - 300.0f, Y - 110.0f, 160.0f), FRotator::ZeroRotator))
		{
			Plaque->Volume->SetBoxExtent(FVector(60, 30, 60));
			Plaque->Prompt = LOCTEXT("LabPrompt", "Read the plaque on the gatepost");
			Plaque->NoiseRadius = 0.0f;
			Plaque->Lines = { LOCTEXT("Lab0", "THE MEMORY WALK. PATIENTS ACCOMPANIED AT ALL TIMES. Under it, scratched into the brass: the middle is where you left it."),
				LOCTEXT("Lab1", "Somewhere in the rows a lantern moves, and stops, and moves. Whoever is carrying it is very tall, and is not walking in the rows. It is walking over them.") };
		}
	}

	// ---- 13. Dead trees in the lawns
	for (int32 Tree = 0, Tries = 0; Tree < 34 && Tries < 600; ++Tries)
	{
		const FVector2D P(R.FRandRange(GMin.X + 500.0f, GMax.X - 500.0f), R.FRandRange(GMin.Y + 500.0f, GMax.Y - 500.0f));
		if (!G.Free(P, 450.0f) || !OffPath(P, 250.0f) || FVector2D::Distance(P, Fountain) < 900.0f || FVector2D::Distance(P, Yard) < 1100.0f ||
			FVector2D::Distance(P, Gazebo) < 700.0f || FVector2D::Distance(P, Shed) < 1100.0f || FVector2D::Distance(P, Pond) < 1000.0f)
		{
			continue;
		}
		++Tree;
		const float H = R.FRandRange(550.0f, 900.0f), Rad = R.FRandRange(18.0f, 34.0f);
		const FRotator Tilt(R.FRandRange(-4, 4), 0, R.FRandRange(-4, 4));
		Cyl(FVector(P.X, P.Y, -10.0f), Rad, H, Bark, Tilt, true);
		for (int32 Branch = R.RandRange(4, 7); Branch > 0; --Branch)
		{
			const float Z = R.FRandRange(H * 0.4f, H * 0.95f);
			const FRotator Out(R.FRandRange(30.0f, 70.0f), R.FRandRange(0.0f, 360.0f), 0.0f);
			const FRotator Rot = FRotator(90.0f - Out.Pitch, Out.Yaw, 0.0f);
			const float Len = R.FRandRange(160.0f, 340.0f);
			const FVector Base(P.X, P.Y, Z);
			Cyl(Base, Rad * 0.35f, Len, Bark, Rot, false);
			const FVector Tip = Base + Rot.RotateVector(FVector(0, 0, Len));
			for (int32 Twig = 0; Twig < 2; ++Twig)
			{
				Cyl(Base + (Tip - Base) * R.FRandRange(0.5f, 0.9f), Rad * 0.15f, Len * 0.45f, Bark, FRotator(Rot.Pitch + R.FRandRange(-35, 35), Rot.Yaw + R.FRandRange(-50, 50), 0), false);
			}
		}
		if (UStaticMesh* Drift = K.Mesh(TEXT("SM_SnowDrift_B")))
		{
			if (AStaticMeshActor* D = B.Prop(Drift, FVector(P.X + 60.0f, P.Y, 0), R.FRandRange(0, 360), true, FVector(0.5f))) { D->SetActorEnableCollision(false); }
		}
	}
	// Drifts against the house and along the hedges
	if (UStaticMesh* Drift = K.Mesh(TEXT("SM_SnowDrift_A")))
	{
		for (int32 Count = 0, Tries = 0; Count < 40 && Tries < 800; ++Tries)
		{
			const FVector2D P(R.FRandRange(GMin.X + 350.0f, GMax.X - 350.0f), R.FRandRange(GMin.Y + 350.0f, GMax.Y - 350.0f));
			if (G.Free(P, 150.0f) && !G.Free(P, 450.0f) && OffPath(P, 120.0f))
			{
				if (AStaticMeshActor* D = B.Prop(Drift, FVector(P.X, P.Y, 0), R.FRandRange(0, 360), true, FVector(R.FRandRange(0.6f, 1.0f)))) { D->SetActorEnableCollision(false); }
				++Count;
			}
		}
	}

	// ---- 14. The storm: snow falling only where there is open sky, moonlight, wind.
	for (float X = GMin.X + 600.0f; X < GMax.X - 600.0f; X += 1200.0f)
	{
		for (float Y = GMin.Y + 600.0f; Y < GMax.Y - 600.0f; Y += 1200.0f)
		{
			if (!G.Free(FVector2D(X, Y), 650.0f)) { continue; }
			if (AKamraSnowfall* Fall = World->SpawnActorDeferred<AKamraSnowfall>(AKamraSnowfall::StaticClass(), FTransform(FVector(X, Y, 450.0f))))
			{
				Fall->Extent = FVector(600.0f, 600.0f, 450.0f);
				Fall->FlakeCount = 420;
				Fall->Wind = FVector(200, -50, 0);
				Fall->FallSpeed = FVector2D(110.0f, 240.0f);
				Fall->FlakeMaterial = K.Mat(TEXT("MI_SnowFlake")) ? K.Mat(TEXT("MI_SnowFlake")) : K.Mat(TEXT("MI_Linen_Ivory"));
				Fall->FinishSpawning(FTransform(FVector(X, Y, 450.0f)));
			}
		}
	}
	for (float X = GMin.X + 1500.0f; X < GMax.X; X += 4000.0f)
	{
		for (float Y = GMin.Y + 1500.0f; Y < GMax.Y; Y += 4000.0f)
		{
			if (G.Free(FVector2D(X, Y), 300.0f))
			{
				B.Light(FVector(X, Y, 1600.0f), 9.0f, Moon, 3200.0f);
				B.Ambient(K.Sound(TEXT("SFX_Blizzard_Exterior_Loop")), FVector(X, Y, 200.0f), 1200.0f, 2200.0f, 0.8f, false);
			}
		}
	}
	UE_LOG(LogKamra, Display, TEXT("Grounds: built (%d path pieces)."), PathBoxes.Num());
}

// ---- The hotel's pictures watch you now, and its mirrors work.
static void HauntTheWalls(const FKamraRuntimeBuilder& B)
{
	const FKamraRuntimeKit& K = *B.Kit;
	TArray<AStaticMeshActor*> Frames, Mirrors;
	for (TActorIterator<AStaticMeshActor> It(B.World); It; ++It)
	{
		const UStaticMesh* Mesh = It->GetStaticMeshComponent() ? It->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
		if (!Mesh || It->GetActorLocation().Z < 60.0f) { continue; } // the one fallen on the floor stays
		if (Mesh->GetName() == TEXT("SM_PictureFrame")) { Frames.Add(*It); }
		if (Mesh->GetName() == TEXT("SM_Mirror_Wall")) { Mirrors.Add(*It); }
	}
	int32 Portraits = 0;
	for (int32 Index = 0; Index < Frames.Num(); ++Index)
	{
		AStaticMeshActor* Frame = Frames[Index];
		const float Facing = Frame->GetActorRotation().Yaw + (K.bFrontPlusY ? 90.0f : -90.0f);
		const FVector Out = FRotator(0, Facing, 0).Vector();
		const FBox Box = Frame->GetComponentsBoundingBox();
		const FVector Wall = Box.GetCenter() - Out * FMath::Abs(FVector::DotProduct(Box.GetExtent(), Out.GetAbs()));
		const float Height = Box.GetSize().Z;
		Frame->Destroy();
		if (AKamraWatchingPortrait* P = B.World->SpawnActor<AKamraWatchingPortrait>(Wall, FRotator(0, Facing, 0)))
		{
			P->Seed = 1000 + Index;
			P->bBleeding = Index % 5 == 3;
			P->SetActorScale3D(FVector(FMath::Clamp(Height / 100.0f, 0.4f, 1.2f)));
			++Portraits;
		}
	}
	for (AStaticMeshActor* Old : Mirrors)
	{
		const float Facing = Old->GetActorRotation().Yaw + (K.bFrontPlusY ? 90.0f : -90.0f);
		const FVector Out = FRotator(0, Facing, 0).Vector();
		const FBox Box = Old->GetComponentsBoundingBox();
		const FVector Wall = Box.GetCenter() - Out * FMath::Abs(FVector::DotProduct(Box.GetExtent(), Out.GetAbs()));
		const FVector Size = Box.GetSize();
		Old->Destroy();
		if (AKamraMirror* M = B.World->SpawnActorDeferred<AKamraMirror>(AKamraMirror::StaticClass(), FTransform(FRotator(0, Facing, 0), Wall)))
		{
			M->Size = FVector2D(FMath::Max(Size.X, Size.Y) * 0.9f, Size.Z * 0.9f);
			M->FinishSpawning(FTransform(FRotator(0, Facing, 0), Wall));
		}
	}
	UE_LOG(LogKamra, Display, TEXT("Hotel: %d watching portraits, %d mirrors."), Portraits, Mirrors.Num());
}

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
		// Out into the grounds
		{ Library, -1, ESide::W, -1000.0f, 110.0f, 226.0f, true, false },                // the library's garden door
		{ Kitchen, -1, ESide::S, 3400.0f, 110.0f, 226.0f, true, false },                // the kitchen yard
		{ Laundry, -1, ESide::E, -850.0f, 110.0f, 226.0f, true, false },                // the laundry yard
		{ WinterGarden, -1, ESide::S, 1200.0f, 200.0f, 270.0f, false, false },          // the broken panes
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
				// The room itself is the way in: a metre past the door, it shuts behind you and the room becomes its nightmare.
				{
					const float DoorSide = bNorth ? Y0 : Y1;
					const float Near = DoorSide - In * 100.0f;   // a metre in from the door
					const FVector Centre((X0 + X1) * 0.5f, (Near + Back) * 0.5f, 140.0f);
					if (AKamraRoomPassage* Passage = B.World->SpawnActor<AKamraRoomPassage>(Centre, FRotator::ZeroRotator))
					{
						Passage->Room = RoomNumber;
						Passage->Door = Door;
						Passage->Inward = FVector(0, bNorth ? 1.0f : -1.0f, 0);
						Passage->Volume->SetBoxExtent(FVector((X1 - X0) * 0.5f - 25.0f, FMath::Abs(Back - Near) * 0.5f - 20.0f, 130.0f));
					}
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
		// Facing +Y: the table's long side runs along X, the same way as the row of chairs either side of it.
		PropOr(TEXT("SM_DiningTable_Long"), FVector(X, -1400, 0), 90.0f, true, FVector(110, 400, 76), TEXT("MI_Linen_Ivory"));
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
	// The lockers stand clear of the fuse box (Y -300).
	for (const float Y : { 0.0f, 200.0f, 380.0f })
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
		if (FMath::Abs(Y - (-500.0f)) > 160.0f && FMath::Abs(Y - (-1000.0f)) > 110.0f) // fireplace span, and the garden door, on the west wall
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
			LOCTEXT("PzFuseI", "A grey steel box, the main breaker hanging down. Every lift and the stair shutters run off this."),
			LOCTEXT("PzFuseS", "Somewhere below, a generator coughs, and keeps going. The lights steady. Far above, the roof motor of the lift starts to turn."),
			FText::GetEmpty(), FText::GetEmpty());
		// The fuse hunt: the box's note says where the maintenance man put the spares, and each takes some getting at.
		struct FStepDef { FText Prompt; FText Text; const TCHAR* Sound; float Noise; };
		auto FuseAt = [&](const FVector& At, int32 Idx, bool bDecoy, const FVector& Extent, const TArray<FStepDef>& Steps) -> AKamraFuse*
		{
			AKamraFuse* F = B.World->SpawnActor<AKamraFuse>(At, FRotator::ZeroRotator);
			if (!F) { return nullptr; }
			F->Index = Idx;
			F->bDecoy = bDecoy;
			F->Volume->SetBoxExtent(Extent);
			for (const FStepDef& S : Steps)
			{
				F->StepPrompts.Add(S.Prompt);
				F->StepTexts.Add(S.Text);
				F->StepSounds.Add(S.Sound ? FName(S.Sound) : NAME_None);
				F->StepNoise.Add(S.Noise);
			}
			return F;
		};
		// 1. The kitchen: sent up on the dumbwaiter. A steel hatch in the east wall; you haul the car down (loudly).
		B.Box(FVector(3886, -1150, 105), FVector(6, 70, 80), K.Mat(TEXT("MI_Steel_Brushed")));
		B.Box(FVector(3882, -1150, 140), FVector(4, 40, 4), K.Mat(TEXT("MI_Brass")));
		FuseAt(FVector(3858, -1150, 100), 1, false, FVector(25, 40, 40), {
			{ LOCTEXT("Fz1P0", "Open the dumbwaiter hatch"), LOCTEXT("Fz1T0", "A steel hatch in the wall, waist high. Behind it, the dumbwaiter shaft: two ropes, and a smell of old fat and cold. The little car is somewhere far above you. Chalked inside the hatch: SPARES SENT UP - W."), TEXT("SFX_Door_Open"), 0.0f },
			{ LOCTEXT("Fz1P1", "Haul on the rope"), LOCTEXT("Fz1T1", "The rope is stiff with cold. Hand over hand, and somewhere above, the car lurches and starts to come down. It is heavier than it ought to be."), TEXT("SFX_Hollow_Move_01"), 900.0f },
			{ LOCTEXT("Fz1P2", "Keep hauling"), LOCTEXT("Fz1T2", "Something in the car rolls from one side to the other, and stops. The ropes groan loud enough to hear in the dining room. Keep going, or let go and hide."), TEXT("SFX_Hollow_Move_02"), 1600.0f },
			{ LOCTEXT("Fz1P3", "Bring it down"), LOCTEXT("Fz1T3", "The car bumps into place. A silver tray under a cloche: a dinner that was served a very long time ago, and beside it, wrapped in a napkin, a fuse. The napkin is embroidered with a room number. 312."), TEXT("SFX_Scare_Sting_01"), 0.0f } });
		// 2. The laundry: No. 3 machine, full of grey water. Drain it (loud), then reach in. Nos. 1 and 2 are only noise.
		FuseAt(FVector(5150, -855, 80), 2, false, FVector(45, 25, 50), {
			{ LOCTEXT("Fz2P0", "Look into machine No. 3"), LOCTEXT("Fz2T0", "The big drum washer is full to the glass with grey water. Something small and heavy clinks against the door when you tap it. You'll have to drain it first."), TEXT("SFX_Water_Wade_01"), 0.0f },
			{ LOCTEXT("Fz2P1", "Open the drain cock"), LOCTEXT("Fz2T1", "Grey water rushes out across the tiles, over your shoes, towards the floor drain, and gurgles down it for a long, long time. It smells of iron."), TEXT("SFX_Blood_Gurgle_01"), 1300.0f },
			{ LOCTEXT("Fz2P2", "Reach into the drum"), LOCTEXT("Fz2T2", "Wet linen, wound tight, round and round. You unwind it. It is a nightgown, a child's, and wrapped up in the middle of it is a fuse."), TEXT("SFX_Water_Wade_02"), 0.0f } });
		FuseAt(FVector(4550, -855, 80), 0, true, FVector(45, 25, 50), {
			{ LOCTEXT("Fz2D1P", "Open machine No. 1"), LOCTEXT("Fz2D1T", "Empty. Just the smell of bleach, and a single wet sock stuck to the drum."), TEXT("SFX_Door_Open"), 400.0f } });
		FuseAt(FVector(4850, -855, 80), 0, true, FVector(45, 25, 50), {
			{ LOCTEXT("Fz2D2P", "Open machine No. 2"), LOCTEXT("Fz2D2T", "The door sticks, then gives all at once and bangs against the next machine. It rings down the service corridor like a bell. Empty."), TEXT("SFX_Door_Slam_Distant"), 1400.0f } });
		// 3. The library: "the book nobody reads" - the only one with no title. Every wrong book you pull falls, loudly.
		struct FBook { FVector At; FVector Size; const TCHAR* Mat; };
		const FBook Books[] = {
			{ FVector(-2849, -1200, 150), FVector(10, 5, 28), TEXT("MI_Leather_Oxblood") },
			{ FVector(-2849, -780, 110), FVector(10, 5, 28), TEXT("MI_Fabric_ForestGreen") },
			{ FVector(-1551, -1095, 170), FVector(10, 5, 28), TEXT("MI_Leather_Oxblood") },
			{ FVector(-1551, -45, 90), FVector(10, 5, 28), TEXT("MI_Velvet_Burgundy") },
			{ FVector(-2120, 251, 190), FVector(5, 10, 28), TEXT("MI_Linen_Ivory") }, // the plain one, high up by the ladder
		};
		const FText Titles[] = { LOCTEXT("Bk0", "Take down \"Alpine Flora\""), LOCTEXT("Bk1", "Take down \"The Grand Hotels of Europe\""),
			LOCTEXT("Bk2", "Take down \"Collected Sermons, Vol. II\""), LOCTEXT("Bk3", "Take down \"Winter Sports, 1961\"") };
		const FText Falls[] = {
			LOCTEXT("BkF0", "It slips out of your cold fingers and slams flat on the floor. In this quiet it sounds like a gunshot. Pressed flowers, nothing else."),
			LOCTEXT("BkF1", "Heavier than it looks. It drops, and the crack of it goes all the way up to the gallery. Photographs of hotels. Not this one."),
			LOCTEXT("BkF2", "The whole row comes with it and goes over with a crash. Somebody has read this one: every page is underlined. Nothing inside."),
			LOCTEXT("BkF3", "It falls open on the floor with a bang. Someone has cut every face out of every photograph. Nothing else.") };
		for (int32 I = 0; I < 5; ++I)
		{
			B.Box(Books[I].At, Books[I].Size, K.Mat(Books[I].Mat));
			const FVector Out = I < 2 ? FVector(20, 0, 0) : (I < 4 ? FVector(-20, 0, 0) : FVector(0, -20, 0));
			if (I < 4)
			{
				FuseAt(Books[I].At + Out, 0, true, FVector(18, 18, 22), { { Titles[I], Falls[I], TEXT("SFX_Wall_Knock_Solid"), 1500.0f } });
			}
			else
			{
				FuseAt(Books[I].At + Out, 3, false, FVector(18, 18, 22), {
					{ LOCTEXT("Fz3P0", "Take down the book with no title"), LOCTEXT("Fz3T0", "A plain cloth spine with nothing on it at all. It's never been read: the pages are still uncut. All but the middle, where someone has cut a hollow."), TEXT("SFX_Photo_Pickup"), 0.0f },
					{ LOCTEXT("Fz3P1", "Look in the hollow"), LOCTEXT("Fz3T1", "Packed in cotton wool: a fuse. And a library card, stamped once a year, every year, always on the fourteenth of December."), TEXT("SFX_Pickup"), 0.0f } });
			}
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
				Door->bNeedsPower = S.Level == 0; // the grand hall's: shuttered until the fuses are in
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
	// ---------------------------------------------------------------- The service stairs: a real stairwell you climb
	// Off the map (west of the grounds). Every hotel stair door opens onto its landing here; every landing door opens
	// back onto its floor. Basement (Ward C, chained until Night 3), ground, two closed floors, the third floor, the roof.
	{
		const FVector S0(-9000.0f, -3000.0f, 0.0f);
		const float Rise = 360.0f, Step = 18.0f, Tread = 28.0f;
		const int32 StepsPerFlight = 10;            // 10 x 18 cm = half a storey; two flights per storey
		const float FlightRun = StepsPerFlight * Tread; // 280 cm
		const float LandW = 170.0f, ShaftW = 2.0f * LandW + FlightRun, ShaftD = 440.0f;
		UMaterialInterface* Concrete = K.Mat(TEXT("MI_Paint_Olive"));
		UMaterialInterface* Floor = K.Mat(TEXT("MI_Stone_Grey"));
		UMaterialInterface* Rail = K.Mat(TEXT("MI_Iron"));
		struct FLanding { float Z; const TCHAR* Mark; int32 Level; };
		const FLanding Landings[] = { { -Rise, TEXT("B"), 3 }, { 0.0f, TEXT("G"), 0 }, { Rise, TEXT("1"), 4 }, { 2 * Rise, TEXT("2"), 5 }, { 3 * Rise, TEXT("3"), 1 }, { 4 * Rise, TEXT("R"), 2 } };
		const float ZBottom = -Rise - 20.0f, ZTop = 4 * Rise + 320.0f;
		// The shaft
		B.Box(S0 + FVector(ShaftW * 0.5f, -10.0f, (ZBottom + ZTop) * 0.5f), FVector(ShaftW + 40.0f, 20.0f, ZTop - ZBottom), Concrete);
		B.Box(S0 + FVector(ShaftW * 0.5f, ShaftD + 10.0f, (ZBottom + ZTop) * 0.5f), FVector(ShaftW + 40.0f, 20.0f, ZTop - ZBottom), Concrete);
		B.Box(S0 + FVector(-10.0f, ShaftD * 0.5f, (ZBottom + ZTop) * 0.5f), FVector(20.0f, ShaftD, ZTop - ZBottom), Concrete);
		B.Box(S0 + FVector(ShaftW + 10.0f, ShaftD * 0.5f, (ZBottom + ZTop) * 0.5f), FVector(20.0f, ShaftD, ZTop - ZBottom), Concrete);
		B.Box(S0 + FVector(ShaftW * 0.5f, ShaftD * 0.5f, ZTop + 10.0f), FVector(ShaftW, ShaftD, 20.0f), Concrete);
		// The well's bottom: solid floor across the whole shaft at the basement landing (nothing to fall through).
		B.Box(S0 + FVector(ShaftW * 0.5f, ShaftD * 0.5f, -Rise - 10.0f), FVector(ShaftW + 40.0f, ShaftD + 40.0f, 20.0f), Floor);
		for (int32 L = 0; L < UE_ARRAY_COUNT(Landings); ++L)
		{
			const FLanding& Land = Landings[L];
			const float Z = Land.Z;
			// Floor landing (west end, full depth)
			B.Box(S0 + FVector(LandW * 0.5f, ShaftD * 0.5f, Z - 10.0f), FVector(LandW, ShaftD, 20.0f), Floor);
			// The door out, in the west wall, with its floor painted beside it
			PropOr(TEXT("SM_Door_Leaf"), S0 + FVector(2.0f, ShaftD * 0.5f + 55.0f, Z), 0.0f, false, FVector(6, 100, 220), TEXT("MI_Wood_WalnutDark"));
			if (AKamraBloodWriting* Mark = B.World->SpawnActor<AKamraBloodWriting>(S0 + FVector(2.0f, ShaftD * 0.5f - 120.0f, Z + 170.0f), FRotator::ZeroRotator))
			{
				Mark->bAppearsUnseen = false;
				Mark->SetWords(FText::FromString(Land.Mark), 70.0f);
			}
			if (Land.Level >= 0)
			{
				if (AKamraStairDoor* Door = B.World->SpawnActor<AKamraStairDoor>(S0 + FVector(30.0f, ShaftD * 0.5f, Z + 110.0f), FRotator::ZeroRotator))
				{
					Door->Level = Land.Level;
					Door->bInStairwell = true;
					Door->OpensAtStage = Land.Level == 3 ? 2 : 0;
					Door->ExitPoint = S0 + FVector(110.0f, ShaftD * 0.5f, Z + 100.0f);
					Door->ExitYaw = 0.0f;
				}
			}
			else if (AKamraInteractProp* Shut = B.World->SpawnActor<AKamraInteractProp>(S0 + FVector(30.0f, ShaftD * 0.5f, Z + 110.0f), FRotator::ZeroRotator))
			{
				Shut->Volume->SetBoxExtent(FVector(20, 60, 110));
				Shut->Prompt = LOCTEXT("ClosedFloorP", "Try the door");
				Shut->UseSound = K.Sound(TEXT("SFX_Door_Locked_Rattle"));
				Shut->Lines = { FText::Format(LOCTEXT("ClosedFloor", "Chained from the other side. A card in the wire glass: {0} FLOOR - CLOSED FOR THE SEASON. Through it, dust sheets over everything, and one of them is standing up."),
					FText::FromString(Land.Level == -1 && FString(Land.Mark) == TEXT("1") ? TEXT("FIRST") : TEXT("SECOND"))) };
			}
			// One bulb per landing, in a wire cage; some of them are failing.
			B.Box(S0 + FVector(LandW * 0.5f, ShaftD * 0.5f, Z + 300.0f), FVector(14, 14, 18), K.Mat(TEXT("MI_Emissive_Bulb")));
			Lamp(S0 + FVector(LandW * 0.5f, ShaftD * 0.5f, Z + 285.0f), 5.0f, Tungsten, 520.0f, L % 2 == 1);
			if (L == UE_ARRAY_COUNT(Landings) - 1)
			{
				break; // the roof landing is the top
			}
			// Flight A: south side, west to east, up half a storey; the half landing at the east end; flight B back.
			for (int32 I = 0; I < StepsPerFlight; ++I)
			{
				const float Top = Z + (I + 1) * Step;
				const float X = LandW + I * Tread + Tread * 0.5f;
				B.Box(S0 + FVector(X, ShaftD * 0.25f, Top - 20.0f), FVector(Tread, ShaftD * 0.5f - 10.0f, 40.0f), Floor);   // slab steps: headroom under the flight above
			}
			const float Half = Z + Rise * 0.5f;
			B.Box(S0 + FVector(ShaftW - LandW * 0.5f, ShaftD * 0.5f, Half - 10.0f), FVector(LandW, ShaftD, 20.0f), Floor);
			Lamp(S0 + FVector(ShaftW - LandW * 0.5f, ShaftD * 0.5f, Half + 270.0f), 2.5f, Tungsten, 400.0f, true);
			for (int32 I = 0; I < StepsPerFlight; ++I)
			{
				const float Top = Half + (I + 1) * Step;
				const float X = ShaftW - LandW - I * Tread - Tread * 0.5f;
				B.Box(S0 + FVector(X, ShaftD * 0.75f, Top - 20.0f), FVector(Tread, ShaftD * 0.5f - 10.0f, 40.0f), Floor);
			}
			// The well between the flights, and a handrail down the middle
			B.Box(S0 + FVector(LandW + FlightRun * 0.5f, ShaftD * 0.5f, Z + Rise * 0.5f), FVector(FlightRun, 12.0f, Rise), Concrete);
			B.Box(S0 + FVector(LandW + FlightRun * 0.5f, ShaftD * 0.5f - 12.0f, Z + Rise * 0.25f + 95.0f), FVector(FlightRun + 10.0f, 5.0f, 5.0f), Rail, FRotator(-FMath::RadiansToDegrees(FMath::Atan2(Rise * 0.5f, FlightRun)), 0, 0));
		}
		// Somebody is standing on the landing above you. Always the one above.
		if (UStaticMesh* Somebody = K.Mesh(TEXT("SM_Familiar")))
		{
			if (AKamraWatcher* W = B.World->SpawnActor<AKamraWatcher>(S0 + FVector(ShaftW - LandW * 0.5f, ShaftD * 0.5f, 2 * Rise + Rise * 0.5f), FRotator(0, 180, 0)))
			{
				W->SetMesh(Somebody, K.Mat(TEXT("MI_Skin_Shadow")));
				W->Home = FBox(W->GetActorLocation() - FVector(1, 1, 0), W->GetActorLocation() + FVector(1, 1, 0));
			}
		}
		B.Ambient(K.Sound(TEXT("SFX_Wind_Interior_Gusts_Loop")), S0 + FVector(ShaftW * 0.5f, ShaftD * 0.5f, 2 * Rise), 600.0f, 1800.0f, 0.5f, true);
	}
	// Ward C's own door to the stairs (opens on Night 3).
	if (AKamraStairDoor* WardDoor = B.World->SpawnActor<AKamraStairDoor>(FVector(-385.0f, 12000.0f - 150.0f, 110.0f), FRotator::ZeroRotator))
	{
		WardDoor->Level = 3;
		WardDoor->OpensAtStage = 2;
		WardDoor->ExitPoint = FVector(-280.0f, 12000.0f - 150.0f, 100.0f);
		WardDoor->ExitYaw = 0.0f;
		PropOr(TEXT("SM_Door_Leaf"), FVector(-398.0f, 12000.0f - 95.0f, 0), 0.0f, false, FVector(6, 100, 220), TEXT("MI_Paint_Cream"));
	}

	// The pictures watch you; the mirrors show you. (The grounds come last: KamraBuildEstate, once the tower stands.)
	HauntTheWalls(B);
	return Result;
}

TArray<APointLight*> KamraBuildEstate(const FKamraRuntimeBuilder& B, const TArray<FBox2D>& NoShell)
{
	FKamraHotelWingResult Result;
	// The glass rooms keep their glass; the guest tower has its own stone walls and real windows.
	TArray<FBox2D> Glass = { FBox2D(FVector2D(950, -2000), FVector2D(1150, -500)), FBox2D(FVector2D(100, -3600), FVector2D(2300, -2000)) };
	Glass.Append(NoShell);
	const TArray<KamraGrounds::FDoorGap> Gaps = {
		{ FVector2D(0.0f, -500.0f), false, 230.0f },     // the front doors
		{ FVector2D(-2900.0f, -1000.0f), true, 130.0f }, // library
		{ FVector2D(3400.0f, -1800.0f), false, 130.0f }, // kitchen
		{ FVector2D(5300.0f, -850.0f), true, 130.0f },   // laundry
	};
	BuildGrounds(B, Result, Glass, Gaps);
	return Result.FlickerLights;
}

int32 KamraPlaceChalkOutlines(UWorld* World)
{
	// Everything that stands on the floor (or bounds a room) is in the way; floors, rugs and ceilings are not.
	TArray<FBox> Obstacles;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->IsA<AKamraChalkOutline>() || It->IsA<APointLight>())
		{
			continue;
		}
		const FBox Box = It->GetComponentsBoundingBox(true);
		if (!Box.IsValid) { continue; }
		const FVector S = Box.GetSize();
		// Rugs and runners lie on the floor (bottom at about 0, top just above it) and would cover the chalk: they count.
		// Floor slabs (thick, top at 0) and anything only overhead do not.
		if (Box.Min.Z > 160.0f || Box.Max.Z < 0.4f || (S.X > 1500.0f && S.Y > 1500.0f)) { continue; }
		if (Box.Min.Z < -2.0f && Box.Max.Z < 3.0f) { continue; }
		Obstacles.Add(Box);
	}
	// The indoor floor slabs (their tops at 0): an outline goes down only where all of it is on one of them.
	TArray<FBox> Floors;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const FBox Box = It->GetComponentsBoundingBox();
		if (FMath::Abs(Box.Max.Z) < 3.0f && Box.GetSize().Z <= 40.0f && Box.GetSize().X >= 200.0f && Box.GetSize().Y >= 200.0f && Box.GetSize().X < 3000.0f)
		{
			Floors.Add(Box);
		}
	}
	struct FWant { FVector2D Centre; int32 Variant; };
	const FWant Wants[] = { { FVector2D(1050, 0), 1 }, { FVector2D(2500, 100), 2 }, { FVector2D(-2200, -400), 3 }, { FVector2D(2200, -1400), 1 },
		{ FVector2D(0, 1500), 2 }, { FVector2D(2000, 2650), 3 }, { FVector2D(3400, -1400), 2 }, { FVector2D(0, 150), 1 } };
	const float Half = 112.0f; // a 2 m outline plus its markers, turned any way
	int32 Placed = 0, Marker = 1;
	for (const FWant& W : Wants)
	{
		bool bDone = false;
		for (float Ring = 0.0f; Ring <= 450.0f && !bDone; Ring += 25.0f)
		{
			const int32 Steps = Ring <= 0.0f ? 1 : FMath::Max(8, (int32)(Ring / 20.0f));
			for (int32 K = 0; K < Steps && !bDone; ++K)
			{
				const float A = 2.0f * PI * K / Steps;
				const FVector2D P = W.Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Ring;
				const FBox Spot(FVector(P.X - Half, P.Y - Half, 1.0f), FVector(P.X + Half, P.Y + Half, 150.0f));
				bool bClear = true;
				for (const FBox& O : Obstacles) { if (O.Intersect(Spot)) { bClear = false; break; } }
				// and there has to be floor under every corner of it
				for (const FVector2D& Corner : { FVector2D(-Half, -Half), FVector2D(Half, -Half), FVector2D(-Half, Half), FVector2D(Half, Half) })
				{
					const FVector2D C = P + Corner;
					bool bFloor = false;
					for (const FBox& F : Floors) { bFloor |= C.X > F.Min.X && C.X < F.Max.X && C.Y > F.Min.Y && C.Y < F.Max.Y; }
					bClear &= bFloor;
				}
				if (!bClear) { continue; }
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (AKamraChalkOutline* C = World->SpawnActor<AKamraChalkOutline>(FVector(P.X, P.Y, 0.0f), FRotator(0, FMath::FRandRange(0.0f, 360.0f), 0), Params))
				{
					C->Variant = W.Variant;
					C->FirstMarker = Marker;
					Marker += 3;
					Obstacles.Add(Spot);
					++Placed;
				}
				bDone = true;
			}
		}
	}
	UE_LOG(LogKamra, Display, TEXT("Hotel: %d chalk outlines on clear floor."), Placed);
	return Placed;
}

#undef LOCTEXT_NAMESPACE
