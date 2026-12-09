// KAMRA — procedural "nightmare expeditions": handcrafted room modules assembled from a seed, validated, then built.

#include "Game/KamraExpedition.h"

#include "AI/KamraCreatures.h"
#include "AI/KamraCreatures2.h"
#include "Game/KamraStory.h"
#include "Game/KamraAdventures.h"
#include "Gameplay/KamraAdventure.h"
#include "Gameplay/KamraNightmareFX.h"
#include "EngineUtils.h"
#include "Gameplay/KamraPuzzles.h"
#include "Algo/Reverse.h"
#include "Gameplay/KamraStoryActors.h"
#include "Gameplay/KamraSnowfall.h"
#include "Gameplay/KamraEventActors.h"
#include "AI/KamraStiltwalker.h"
#include "Components/BoxComponent.h"
#include "Misc/PackageName.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/KamraHorrorDirector.h"
#include "Interaction/KamraDoor.h"
#include "Interaction/KamraPickup.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Kamra.h"
#include "KamraGameMode.h"
#include "KamraGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraProfile.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UI/KamraHUD.h"
#include "World/KamraRuntimeBuilder.h"
#include "Gameplay/KamraRoomMechanics.h"

#define LOCTEXT_NAMESPACE "Kamra"

namespace
{
	const FIntPoint Directions[4] = { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) };
}

// ------------------------------------------------------------------ Layout helpers

TArray<int32> FKamraExpeditionLayout::Neighbours(int32 Cell, bool bUseLocked) const
{
	TArray<int32> Out;
	for (int32 Index = 0; Index < Edges.Num(); ++Index)
	{
		if (!bUseLocked && EdgeLocked.IsValidIndex(Index) && EdgeLocked[Index])
		{
			continue;
		}
		if (Edges[Index].X == Cell) { Out.Add(Edges[Index].Y); }
		else if (Edges[Index].Y == Cell) { Out.Add(Edges[Index].X); }
	}
	return Out;
}

TArray<int32> FKamraExpeditionLayout::Distances(int32 From, bool bUseLocked) const
{
	TArray<int32> Dist;
	Dist.Init(INDEX_NONE, Cells.Num());
	if (!Cells.IsValidIndex(From))
	{
		return Dist;
	}
	TArray<int32> Queue = { From };
	Dist[From] = 0;
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		const int32 Current = Queue[Head];
		for (const int32 Next : Neighbours(Current, bUseLocked))
		{
			if (Dist[Next] == INDEX_NONE)
			{
				Dist[Next] = Dist[Current] + 1;
				Queue.Add(Next);
			}
		}
	}
	return Dist;
}

// ------------------------------------------------------------------ Generation

FKamraExpeditionLayout AKamraExpedition::Generate(const FKamraExpeditionSpec& InSpec)
{
	FKamraExpeditionLayout L;
	FRandomStream R(InSpec.Seed);
	const FKamraAdventureDef* AdvDef = FKamraAdventures::Find(InSpec.Room);
	const int32 Size = FMath::Clamp(AdvDef ? FMath::Max(InSpec.Size, 9) : InSpec.Size, 4, 20); // a guest room's nightmare is a big one

	// Grow rooms from the start, preferring recent rooms so it reads as a path with side rooms.
	L.Cells.Add(FIntPoint(0, 0));
	for (int32 Attempt = 0; L.Cells.Num() < Size && Attempt < 4000; ++Attempt)
	{
		const int32 Base = FMath::Max(R.RandRange(0, L.Cells.Num() - 1), R.RandRange(0, L.Cells.Num() - 1));
		const FIntPoint Candidate = L.Cells[Base] + Directions[R.RandRange(0, 3)];
		if (Candidate == FIntPoint(0, -1) || L.FindCell(Candidate) != INDEX_NONE)
		{
			continue; // south of the start is the door you came through
		}
		L.Edges.Add(FIntPoint(Base, L.Cells.Add(Candidate)));
	}
	// A few loops, so the creature can come round behind you.
	for (int32 A = 0; A < L.Cells.Num(); ++A)
	{
		for (const FIntPoint& Dir : Directions)
		{
			const int32 B = L.FindCell(L.Cells[A] + Dir);
			if (B > A && !L.Edges.Contains(FIntPoint(A, B)) && !L.Edges.Contains(FIntPoint(B, A)) && R.FRand() < 0.18f)
			{
				L.Edges.Add(FIntPoint(A, B));
			}
		}
	}

	// Themes
	const EKamraRoomTheme Pool[] = {
		EKamraRoomTheme::GuestRoom, EKamraRoomTheme::GuestRoom, EKamraRoomTheme::GuestRoom, EKamraRoomTheme::Bathroom, EKamraRoomTheme::Linen,
		EKamraRoomTheme::Ballroom, EKamraRoomTheme::Boiler, EKamraRoomTheme::Library, EKamraRoomTheme::Dining, EKamraRoomTheme::Corridor, EKamraRoomTheme::Corridor };
	for (int32 Index = 0; Index < L.Cells.Num(); ++Index)
	{
		L.Themes.Add(Index == 0 ? (AdvDef ? EKamraRoomTheme::GuestRoom : EKamraRoomTheme::Vestibule) : (AdvDef && AdvDef->Themes.Num() > 0) ? AdvDef->Themes[R.RandRange(0, AdvDef->Themes.Num() - 1)]
			: Pool[R.RandRange(0, UE_ARRAY_COUNT(Pool) - 1)]);
	}

	// Exit: the farthest room. Every way into it is locked with the expedition key.
	const TArray<int32> Dist = L.Distances(L.Start, true);
	L.Exit = 0;
	for (int32 Index = 1; Index < L.Cells.Num(); ++Index)
	{
		if (Dist[Index] > Dist[L.Exit] || (Dist[Index] == Dist[L.Exit] && R.FRand() < 0.5f))
		{
			L.Exit = Index;
		}
	}
	for (const FIntPoint& Edge : L.Edges)
	{
		const bool bLocked = Edge.X == L.Exit || Edge.Y == L.Exit;
		L.EdgeLocked.Add(bLocked);
		L.EdgeHasDoor.Add(bLocked || R.FRand() < 0.55f);
	}

	// Key and evidence: far, preferably dead ends, reachable without the key.
	const TArray<int32> Open = L.Distances(L.Start, false);
	auto Score = [&](int32 Cell)
	{
		const int32 Degree = L.Neighbours(Cell, true).Num();
		return Open[Cell] * 2 + (Degree == 1 ? 3 : 0) + R.FRand();
	};
	float BestKey = -1.0f;
	for (int32 Index = 1; Index < L.Cells.Num(); ++Index)
	{
		if (Index != L.Exit && Open[Index] != INDEX_NONE)
		{
			const float S = Score(Index);
			if (S > BestKey) { BestKey = S; L.KeyRoom = Index; }
		}
	}
	float BestEvidence = -1.0f;
	for (int32 Index = 1; Index < L.Cells.Num(); ++Index)
	{
		if (Index != L.Exit && Index != L.KeyRoom && Open[Index] != INDEX_NONE)
		{
			const float S = Score(Index);
			if (S > BestEvidence) { BestEvidence = S; L.EvidenceRoom = Index; }
		}
	}
	if (L.EvidenceRoom == INDEX_NONE)
	{
		L.EvidenceRoom = L.Exit;
	}
	if (L.KeyRoom == INDEX_NONE)
	{
		L.KeyRoom = L.Start; // tiny layouts: the key waits by the door you came through
	}

	// Creature: somewhere at least two rooms from the start.
	TArray<int32> Far;
	for (int32 Index = 0; Index < L.Cells.Num(); ++Index)
	{
		if (Dist[Index] >= 2)
		{
			Far.Add(Index);
		}
	}
	L.CreatureRoom = Far.Num() ? Far[R.RandRange(0, Far.Num() - 1)] : L.Exit;

	// The Drowned's expeditions are half under water (never the start; guest rooms stay dry so you can hide).
	if (InSpec.Creature == EKamraCreatureKind::Drowned)
	{
		for (int32 Index = 1; Index < L.Cells.Num(); ++Index)
		{
			if (Index != L.Exit && L.Themes[Index] != EKamraRoomTheme::GuestRoom && R.FRand() < 0.6f)
			{
				L.Themes[Index] = EKamraRoomTheme::Flooded;
			}
		}
	}

	// Hiding places live in guest rooms; make sure there are at least two.
	for (int32 Index = 1; Index < L.Cells.Num(); ++Index)
	{
		if (L.Themes[Index] == EKamraRoomTheme::GuestRoom)
		{
			L.HideRooms.Add(Index);
		}
	}
	for (int32 Guard = 0; L.HideRooms.Num() < 2 && Guard < 50; ++Guard)
	{
		const int32 Index = R.RandRange(1, L.Cells.Num() - 1);
		if (!L.HideRooms.Contains(Index))
		{
			L.Themes[Index] = EKamraRoomTheme::GuestRoom;
			L.HideRooms.Add(Index);
		}
	}

	const int32 Bottles = 2 + InSpec.Depth / 2;
	for (int32 Count = 0; Count < Bottles; ++Count)
	{
		L.BottleRooms.Add(R.RandRange(0, L.Cells.Num() - 1));
	}
	for (int32 Index = 1; Index < L.Cells.Num(); ++Index)
	{
		if (Index != L.Exit && R.FRand() < 0.3f)
		{
			L.DarkRooms.Add(Index);
		}
	}
	return L;
}

bool AKamraExpedition::Validate(const FKamraExpeditionLayout& L, FString& OutWhy)
{
	if (L.Cells.Num() < 3) { OutWhy = TEXT("too few rooms"); return false; }
	const TArray<int32> WithoutKey = L.Distances(L.Start, false);
	const TArray<int32> WithKey = L.Distances(L.Start, true);
	if (!WithoutKey.IsValidIndex(L.KeyRoom) || WithoutKey[L.KeyRoom] == INDEX_NONE) { OutWhy = TEXT("key behind its own lock"); return false; }
	if (!WithKey.IsValidIndex(L.Exit) || WithKey[L.Exit] == INDEX_NONE) { OutWhy = TEXT("exit unreachable"); return false; }
	if (L.Exit == L.Start) { OutWhy = TEXT("exit is the start"); return false; }
	if (!WithKey.IsValidIndex(L.EvidenceRoom) || WithKey[L.EvidenceRoom] == INDEX_NONE) { OutWhy = TEXT("evidence unreachable"); return false; }
	if (WithKey.IsValidIndex(L.CreatureRoom) && WithKey[L.CreatureRoom] < 2 && L.Cells.Num() > 4) { OutWhy = TEXT("creature next to the start"); return false; }
	if (L.HideRooms.Num() < 2) { OutWhy = TEXT("fewer than two hiding rooms"); return false; }
	for (int32 Index = 0; Index < L.Cells.Num(); ++Index)
	{
		if (WithKey[Index] == INDEX_NONE) { OutWhy = FString::Printf(TEXT("room %d unreachable"), Index); return false; }
	}
	return true;
}

// ------------------------------------------------------------------ Actor

AKamraExpedition::AKamraExpedition()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKamraExpedition::BeginPlay()
{
	Super::BeginPlay();
	const UGameInstance* GameInstance = GetGameInstance();
	UKamraRunSubsystem* Run = GameInstance ? GameInstance->GetSubsystem<UKamraRunSubsystem>() : nullptr;
	if (Run && Run->bInExpedition)
	{
		Spec = Run->Spec;
	}
	else
	{
		Spec = UKamraRunSubsystem::MakeSpec(FMath::Rand(), 1); // opened directly (editor / QA)
		// QA: -KamraSeed=N -KamraCreature=0..4 (Stiltwalker, Shear, HollowGuests, Choir, Drowned) -KamraDepth=N
		int32 Value = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("KamraSeed="), Value)) { Spec = UKamraRunSubsystem::MakeSpec(Value, Spec.Depth); }
		if (FParse::Value(FCommandLine::Get(), TEXT("KamraDepth="), Value)) { const int32 Seed = Spec.Seed; Spec = UKamraRunSubsystem::MakeSpec(Seed, Value); }
		if (FParse::Value(FCommandLine::Get(), TEXT("KamraCreature="), Value)) { Spec.Creature = static_cast<EKamraCreatureKind>(FMath::Clamp(Value, 0, 4)); }
		if (FParse::Value(FCommandLine::Get(), TEXT("KamraChapter="), Value)) { Spec.Chapter = FMath::Clamp(Value, -1, 5); } // the look and the papers of a story room
		if (FParse::Value(FCommandLine::Get(), TEXT("KamraRoom="), Value))
		{
			// A guest room's adventure, built exactly as walking into the room builds it (seed, size and creature).
			Spec.Room = Value;
			int32 Seed = Value * 101 + 7;
			FParse::Value(FCommandLine::Get(), TEXT("KamraSeed="), Seed);
			Spec = UKamraRunSubsystem::MakeSpec(Seed, Spec.Depth);
			Spec.Room = Value;
			Spec.Size = FMath::Clamp(6 + Spec.Depth, 6, 10);
			if (const FKamraStory::FRoomAdventure* Adventure = FKamraStory::FindRoomAdventure(Value))
			{
				Spec.Creature = static_cast<EKamraCreatureKind>(Adventure->Creature);
			}
			if (FParse::Value(FCommandLine::Get(), TEXT("KamraCreature="), Value)) { Spec.Creature = static_cast<EKamraCreatureKind>(FMath::Clamp(Value, 0, 4)); }
		}
	}

	// Generate and validate; a bad seed just moves on to the next one.
	FString Why;
	for (int32 Attempt = 0; Attempt < 20; ++Attempt)
	{
		Layout = Generate(Spec);
		if (Validate(Layout, Why))
		{
			break;
		}
		UE_LOG(LogKamra, Warning, TEXT("Expedition seed %d rejected (%s); trying %d."), Spec.Seed, *Why, Spec.Seed + 1);
		++Spec.Seed;
	}
	UE_LOG(LogKamra, Display, TEXT("Expedition: seed %d, %d rooms, creature %d, chapter %d."), Spec.Seed, Layout.Cells.Num(), (int32)Spec.Creature, Spec.Chapter);
	Build();
}

void AKamraExpedition::Build()
{
	UWorld* World = GetWorld();
	// Loaded fresh per expedition: raw pointers must not outlive the level (assets can be collected between levels).
	FKamraRuntimeKit Kit;
	Kit.LoadAll();
	FKamraRuntimeBuilder B;
	B.World = World;
	B.Kit = &Kit;
	FRandomStream R(Spec.Seed * 7 + 3);

	const FLinearColor Tungsten(1.0f, 0.70f, 0.42f);
	const FLinearColor Cold(0.55f, 0.68f, 1.0f);
	const float Half = CellSize * 0.5f;
	const float Face = Half - FKamraRuntimeBuilder::WallThickness; // inner wall face offset from the centre
	TArray<APointLight*> Flicker;

	auto PropOr = [&](const TCHAR* MeshName, const FVector& Anchor, float Facing, bool bCentred, const FVector& FallbackSize, const TCHAR* FallbackMat)
	{
		if (UStaticMesh* Mesh = Kit.Mesh(MeshName))
		{
			return B.Prop(Mesh, Anchor, Facing, bCentred);
		}
		const FVector Out = FRotator(0, Facing, 0).Vector();
		const FVector Centre = Anchor + (bCentred ? FVector::ZeroVector : Out * FallbackSize.X * 0.5f) + FVector(0, 0, FallbackSize.Z * 0.5f);
		return B.Box(Centre, FallbackSize, Kit.Mat(FallbackMat), FRotator(0, Facing, 0));
	};

	// ---- Looks: Night 3 is Voss's labyrinth out in the snow; Night 4 is the institution under the hotel.
	const bool bLabyrinth = Spec.Chapter == 2 || Spec.Chapter == 3;
	const bool bWard = Spec.Chapter == 4 || Spec.Chapter == 5;
	const FKamraAdventureDef* Adv = FKamraAdventures::Find(Spec.Room);
	const FString AdvFloor = Adv ? Adv->FloorMat.ToString() : FString(), AdvWall = Adv ? Adv->WallMat.ToString() : FString(), AdvCeil = Adv ? Adv->CeilMat.ToString() : FString();

	// ---- Shells
	for (int32 Index = 0; Index < Layout.Cells.Num(); ++Index)
	{
		const FVector C = CellCentre(Layout.Cells[Index]);
		const EKamraRoomTheme Theme = Layout.Themes[Index];
		const TCHAR* FloorMat = TEXT("MI_Carpet_Plain");
		const TCHAR* WallMat = TEXT("MI_Wallpaper_Cream");
		switch (Theme)
		{
		case EKamraRoomTheme::Bathroom: FloorMat = TEXT("MI_Plastic_Ivory"); WallMat = TEXT("MI_Paint_Teal"); break;
		case EKamraRoomTheme::Linen: FloorMat = TEXT("MI_Wood_WalnutDark"); WallMat = TEXT("MI_Paint_Cream"); break;
		case EKamraRoomTheme::Ballroom: FloorMat = TEXT("MI_Wood_Walnut"); WallMat = TEXT("MI_Paint_Cream"); break;
		case EKamraRoomTheme::Boiler: FloorMat = TEXT("MI_Rubber_Black"); WallMat = TEXT("MI_Paint_Ochre"); break;
		case EKamraRoomTheme::Library: FloorMat = TEXT("MI_Carpet_Plain"); WallMat = TEXT("MI_Wood_Walnut"); break;
		case EKamraRoomTheme::Dining: FloorMat = TEXT("MI_Marble_Cream"); WallMat = TEXT("MI_Wallpaper_Cream"); break;
		case EKamraRoomTheme::Corridor: case EKamraRoomTheme::Vestibule: FloorMat = TEXT("MI_Wood_WalnutDark"); break;
		case EKamraRoomTheme::Flooded: FloorMat = TEXT("MI_Plastic_Ivory"); WallMat = TEXT("MI_Paint_Teal"); break;
		default: break;
		}
		if (bLabyrinth)
		{
			FloorMat = TEXT("MI_Snow");     // hedge rows open to the sky, snow underfoot (Robin, 8 Dec: no glass roof)
			WallMat = Kit.Mat(TEXT("MI_Hedge")) ? TEXT("MI_Hedge") : TEXT("MI_Stone_Grey");
		}
		else if (bWard && Theme != EKamraRoomTheme::Flooded)
		{
			FloorMat = TEXT("MI_Plastic_Ivory"); // linoleum, institutional paint
			WallMat = Theme == EKamraRoomTheme::Bathroom ? TEXT("MI_Paint_Teal") : TEXT("MI_Paint_Cream");
		}
		if (Adv)
		{
			FloorMat = Theme == EKamraRoomTheme::Flooded ? TEXT("MI_Tile_Ceramic") : *AdvFloor;
			WallMat = *AdvWall;
		}
		// The labyrinth is open-air: snow underfoot, the night overhead, hedges taller than the rooms.
		const float WallH = bLabyrinth ? 560.0f : RoomHeight;
		if (bLabyrinth)
		{
			B.Box(FVector(C.X, C.Y, -10.0f), FVector(CellSize, CellSize, 20.0f), Kit.Mat(FloorMat));
		}
		else
		{
			B.FloorAndCeiling(FVector2D(C.X - Half, C.Y - Half), FVector2D(C.X + Half, C.Y + Half), RoomHeight, Kit.Mat(FloorMat),
				Kit.Mat(Adv ? *AdvCeil : TEXT("MI_Plaster_Cream")));
		}

		TArray<FKamraRuntimeBuilder::FGap> GapN, GapS, GapE, GapW;
		for (int32 EdgeIndex = 0; EdgeIndex < Layout.Edges.Num(); ++EdgeIndex)
		{
			const FIntPoint& Edge = Layout.Edges[EdgeIndex];
			if (Edge.X != Index && Edge.Y != Index)
			{
				continue;
			}
			const int32 Other = Edge.X == Index ? Edge.Y : Edge.X;
			const FIntPoint Delta = Layout.Cells[Other] - Layout.Cells[Index];
			const bool bDoor = Layout.EdgeHasDoor[EdgeIndex];
			const FKamraRuntimeBuilder::FGap Gap = bDoor ? FKamraRuntimeBuilder::FGap{ 0.0f, 110.0f, 226.0f } : FKamraRuntimeBuilder::FGap{ 0.0f, 220.0f, bLabyrinth ? WallH + 20.0f : 260.0f }; // open rows go all the way up in the hedges
			if (Delta.X == 1) { GapE.Add({ (float)C.Y, Gap.Width, Gap.Height }); }
			else if (Delta.X == -1) { GapW.Add({ (float)C.Y, Gap.Width, Gap.Height }); }
			else if (Delta.Y == 1) { GapN.Add({ (float)C.X, Gap.Width, Gap.Height }); }
			else { GapS.Add({ (float)C.X, Gap.Width, Gap.Height }); }
		}
		if (Index == Layout.Start)
		{
			GapS.Add({ (float)C.X, 110.0f, 226.0f }); // the door you came in by
		}
		UMaterialInterface* Walls = Kit.Mat(WallMat);
		const float T = FKamraRuntimeBuilder::WallThickness * 0.5f;
		B.Wall(false, C.Y - Half + T, C.X - Half, C.X + Half, WallH, GapS, Walls);
		B.Wall(false, C.Y + Half - T, C.X - Half, C.X + Half, WallH, GapN, Walls);
		B.Wall(true, C.X - Half + T, C.Y - Half, C.Y + Half, WallH, GapW, Walls);
		B.Wall(true, C.X + Half - T, C.Y - Half, C.Y + Half, WallH, GapE, Walls);

		// Light (or not: dark rooms get only a breath of cold light - bring the torch).
		if (bLabyrinth)
		{
			// Lanterns on the walls in some rows; the rest is snow-light and your torch.
			if (!Layout.DarkRooms.Contains(Index) && R.FRand() < 0.7f)
			{
				const FVector Lantern = C + FVector((R.FRand() < 0.5f) ? Face - 25.0f : -Face + 25.0f, ((R.FRand() < 0.5f) ? 1.0f : -1.0f) * R.FRandRange(130.0f, 250.0f), 170.0f); // clear of the mid-wall doorways
				B.Box(Lantern, FVector(18, 18, 28), Kit.Mat(TEXT("MI_Emissive_Bulb")));
				B.Light(Lantern, 8.0f, Tungsten, 420.0f);
			}
			B.Light(C + FVector(0, 0, RoomHeight - 20.0f), 2.6f, Cold, 760.0f); // moon through the snow: enough to read the rows, not to feel safe
			if (AKamraSnowfall* Snow = World->SpawnActorDeferred<AKamraSnowfall>(AKamraSnowfall::StaticClass(), FTransform(C + FVector(0, 0, RoomHeight * 0.5f))))
			{
				Snow->Extent = FVector(Half, Half, RoomHeight * 0.5f);
				Snow->FlakeCount = 260;
				Snow->Wind = FVector(R.FRandRange(-120.0f, 120.0f), R.FRandRange(-60.0f, 60.0f), 0.0f);
				Snow->FlakeMaterial = Kit.Mat(TEXT("MI_SnowFlake")) ? Kit.Mat(TEXT("MI_SnowFlake")) : Kit.Mat(TEXT("MI_Linen_Ivory"));
				Snow->FinishSpawning(FTransform(C + FVector(0, 0, RoomHeight * 0.5f)));
			}
			if (Index % 3 == 0)
			{
				B.Ambient(Kit.Sound(TEXT("SFX_Blizzard_Exterior_Loop")), C + FVector(0, 0, 200), 300.0f, 900.0f, 0.5f, true);
			}
		}
		else if (bWard)
		{
			// Cold strip light that never quite settles.
			APointLight* Light = B.Light(C + FVector(0, 0, RoomHeight - 30.0f), Layout.DarkRooms.Contains(Index) ? 1.5f : 12.0f, Cold, 650.0f);
			if (Light && R.FRand() < 0.85f)
			{
				Flicker.Add(Light);
			}
			if (Theme != EKamraRoomTheme::Flooded)
			{
				if (UStaticMesh* Tiles = Kit.Mesh(TEXT("SM_Bathroom_Tiles_Wall")))
				{
					const float Length = Face - 85.0f;
					const float Mid = 85.0f + Length * 0.5f;
					const FVector Scale(Length / 400.0f, 1.0f, 0.42f); // a tiled dado, not a whole wall
					for (const float Side : { -Mid, Mid })
					{
						B.Prop(Tiles, C + FVector(Face, Side, 0), 180.0f, false, Scale);
						B.Prop(Tiles, C + FVector(-Face, Side, 0), 0.0f, false, Scale);
						B.Prop(Tiles, C + FVector(Side, Face, 0), -90.0f, false, Scale);
						B.Prop(Tiles, C + FVector(Side, -Face, 0), 90.0f, false, Scale);
					}
				}
			}
		}
		else if (Layout.DarkRooms.Contains(Index))
		{
			B.Light(C + FVector(0, 0, RoomHeight - 40.0f), 1.5f, Cold, 600.0f);
		}
		else
		{
			const float Bright = (Theme == EKamraRoomTheme::Boiler ? 14.0f : 16.0f) * (Adv ? Adv->LightScale : 1.0f);
			APointLight* Light = B.Light(C + FVector(0, 0, RoomHeight - 40.0f), Bright, Adv ? Adv->Light : Theme == EKamraRoomTheme::Bathroom ? Cold : Tungsten, 700.0f);
			if (Light && R.FRand() < 0.6f)
			{
				Flicker.Add(Light);
			}
		}

		// ---- Dressing (pieces sit off-centre so the doorways, always mid-wall, stay clear)
		switch (Theme)
		{
		case EKamraRoomTheme::GuestRoom:
			B.BedHide(C + FVector(-160, Face, 0), -90.0f, R.FRand() < 0.5f);
			B.WardrobeHide(C + FVector(-Face, -220, 0), 0.0f);
			B.Prop(Kit.Mesh(TEXT("SM_Nightstand")), C + FVector(-295, Face, 0), -90.0f); // beside the bed, away from the mid-wall doorway
			break;
		case EKamraRoomTheme::Bathroom:
			PropOr(TEXT("SM_Bathtub"), C + FVector(Face, 180, 0), 180.0f, false, FVector(80, 170, 60), TEXT("MI_Plastic_Ivory"));
			PropOr(TEXT("SM_Sink_Pedestal"), C + FVector(-Face, 200, 0), 0.0f, false, FVector(50, 60, 90), TEXT("MI_Plastic_Ivory"));
			// A real mirror: you, the room behind you, and sometimes not quite.
			if (AKamraMirror* Mirror = World->SpawnActorDeferred<AKamraMirror>(AKamraMirror::StaticClass(), FTransform(FRotator::ZeroRotator, C + FVector(-Face, 200, 160))))
			{
				Mirror->Size = FVector2D(56.0f, 76.0f);
				Mirror->FinishSpawning(FTransform(FRotator::ZeroRotator, C + FVector(-Face, 200, 160)));
			}
			break;
		case EKamraRoomTheme::Linen:
			PropOr(TEXT("SM_LinenShelf"), C + FVector(Face, -200, 0), 180.0f, false, FVector(50, 150, 220), TEXT("MI_Wood_Walnut"));
			PropOr(TEXT("SM_LinenShelf"), C + FVector(-Face, 200, 0), 0.0f, false, FVector(50, 150, 220), TEXT("MI_Wood_Walnut"));
			PropOr(TEXT("SM_LinenCart"), C + FVector(150, 150, 0), R.FRandRange(0, 360), true, FVector(120, 60, 100), TEXT("MI_Linen_Ivory"));
			break;
		case EKamraRoomTheme::Ballroom:
			for (const FVector& Offset : { FVector(-170, -170, 0), FVector(170, 170, 0) })
			{
				PropOr(TEXT("SM_BallroomTable_Round"), C + Offset, 0.0f, true, FVector(140, 140, 74), TEXT("MI_Linen_Ivory"));
				for (int32 Seat = 0; Seat < 3; ++Seat)
				{
					const float Yaw = Seat * 120.0f + R.FRandRange(-20, 20);
					PropOr(TEXT("SM_BallroomChair"), C + Offset + FRotator(0, Yaw, 0).Vector() * 105.0f, Yaw + 180.0f, true, FVector(45, 45, 90), TEXT("MI_Velvet_Burgundy"));
				}
			}
			PropOr(TEXT("SM_Curtain_Tall"), C + FVector(200, Face, 0), -90.0f, false, FVector(20, 200, 300), TEXT("MI_Velvet_Burgundy"));
			break;
		case EKamraRoomTheme::Boiler:
			PropOr(TEXT("SM_Boiler"), C + FVector(150, 150, 0), 0.0f, true, FVector(200, 160, 240), TEXT("MI_Plastic_Black"));
			PropOr(TEXT("SM_PipeRun_4m"), C + FVector(-200, Face, 250), -90.0f, false, FVector(20, 400, 20), TEXT("MI_Brass"));
			B.Light(C + FVector(150, 70, 60), 14.0f, FLinearColor(1.0f, 0.45f, 0.2f), 500.0f);
			break;
		case EKamraRoomTheme::Library:
			for (const float X : { -250.0f, -145.0f, 145.0f, 250.0f })
			{
				PropOr(TEXT("SM_Bookshelf_Tall"), C + FVector(X, Face, 0), -90.0f, false, FVector(35, 100, 240), TEXT("MI_Wood_WalnutDark"));
			}
			PropOr(TEXT("SM_ReadingChair_Wingback"), C + FVector(-150, -150, 0), 45.0f, true, FVector(80, 80, 110), TEXT("MI_Velvet_Burgundy"));
			break;
		case EKamraRoomTheme::Dining:
			PropOr(TEXT("SM_DiningTable_Long"), C + FVector(0, 70, 0), 90.0f, true, FVector(300, 110, 76), TEXT("MI_Linen_Ivory"));
			for (const float X : { -100.0f, 0.0f, 100.0f })
			{
				PropOr(TEXT("SM_DiningChair"), C + FVector(X, -40, 0), 90.0f, true, FVector(45, 45, 100), TEXT("MI_Wood_Walnut"));
			}
			break;
		case EKamraRoomTheme::Flooded:
		{
			// Dark water to the shins, things floating, dripping pipes. Wading is slow and loud.
			// The water is a body, floor to surface and wall to wall (not a sheet in the air): you see the tiles through it.
			UMaterialInterface* Water = Kit.Mat(TEXT("MI_Water_Dark")) ? Kit.Mat(TEXT("MI_Water_Dark")) : Kit.Mat(TEXT("MI_Glass_Night"));
			const float WaterDepth = 34.0f;
			if (AStaticMeshActor* Surface = B.Box(C + FVector(0, 0, WaterDepth * 0.5f), FVector(CellSize - 2.0f * FKamraRuntimeBuilder::WallThickness + 4.0f, CellSize - 2.0f * FKamraRuntimeBuilder::WallThickness + 4.0f, WaterDepth), Water))
			{
				Surface->SetActorEnableCollision(false);
				Surface->GetStaticMeshComponent()->SetCastShadow(false);
			}
			// Sills across every opening hold it in (towels and sandbags packed along them): no wall of water in a doorway.
			{
				const float SillT = FKamraRuntimeBuilder::WallThickness * 0.5f;
				UMaterialInterface* SillMat = Kit.Mat(TEXT("MI_Tile_Ceramic"));
				for (const FVector& Sill : { FVector(0, -Half + SillT, 0), FVector(0, Half - SillT, 0) })
				{
					B.Box(C + Sill + FVector(0, 0, WaterDepth * 0.5f + 1.0f), FVector(230.0f, FKamraRuntimeBuilder::WallThickness + 6.0f, WaterDepth + 2.0f), SillMat);
				}
				for (const FVector& Sill : { FVector(-Half + SillT, 0, 0), FVector(Half - SillT, 0, 0) })
				{
					B.Box(C + Sill + FVector(0, 0, WaterDepth * 0.5f + 1.0f), FVector(FKamraRuntimeBuilder::WallThickness + 6.0f, 230.0f, WaterDepth + 2.0f), SillMat);
				}
			}
			for (const TCHAR* Debris : { TEXT("SM_FloatingDebris_A"), TEXT("SM_FloatingDebris_B"), TEXT("SM_FloatingDebris_C") })
			{
				if (UStaticMesh* Mesh = Kit.Mesh(Debris))
				{
					if (AStaticMeshActor* Float = B.Prop(Mesh, C + FVector(R.FRandRange(-200, 200), R.FRandRange(-200, 200), 30), R.FRandRange(0, 360), true))
					{
						Float->SetActorEnableCollision(false);
					}
				}
			}
			if (AKamraWaterVolume* Volume = World->SpawnActor<AKamraWaterVolume>(C + FVector(0, 0, 60), FRotator::ZeroRotator))
			{
				Volume->Box->SetBoxExtent(FVector(Half - 25.0f, Half - 25.0f, 60.0f));
			}
			// Tiled bathroom walls, a few tiles fallen, either side of the mid-wall doorways.
			if (UStaticMesh* Tiles = Kit.Mesh(TEXT("SM_Bathroom_Tiles_Wall")))
			{
				const float DoorClear = 85.0f;
				const float Length = Face - DoorClear;
				const float Mid = DoorClear + Length * 0.5f;
				const FVector Scale(Length / 400.0f, 1.0f, 1.0f);
				for (const float Side : { -Mid, Mid })
				{
					B.Prop(Tiles, C + FVector(Face, Side, 0), 180.0f, false, Scale);
					B.Prop(Tiles, C + FVector(-Face, Side, 0), 0.0f, false, Scale);
					B.Prop(Tiles, C + FVector(Side, Face, 0), -90.0f, false, Scale);
					B.Prop(Tiles, C + FVector(Side, -Face, 0), 90.0f, false, Scale);
				}
			}
			B.Ambient(Kit.Sound(TEXT("SFX_Amb_Flooded_Loop")) ? Kit.Sound(TEXT("SFX_Amb_Flooded_Loop")) : Kit.Sound(TEXT("SFX_Water_Drip_Loop")), C + FVector(0, 0, 100), 250.0f, 450.0f, 0.8f, true);
			break;
		}
		case EKamraRoomTheme::Corridor:
		case EKamraRoomTheme::Vestibule:
			B.Box(C + FVector(0, 0, 0.5f), FVector(200, 600, 1), Kit.Mat(TEXT("MI_Carpet_Plain")));
			B.Prop(Kit.Mesh(TEXT("SM_PictureFrame")), C + FVector(Face, 200, 140), 180.0f);
			B.Prop(Kit.Mesh(TEXT("SM_PictureFrame")), C + FVector(-Face, -200, 140), 0.0f);
			if (Theme == EKamraRoomTheme::Vestibule)
			{
				B.Prop(Kit.Mesh(TEXT("SM_LuggageCart")), C + FVector(-Face, 120, 0), 0.0f);
			}
			break;
		}
	}

	// ---- Doors (once per edge, on the boundary)
	for (int32 EdgeIndex = 0; EdgeIndex < Layout.Edges.Num(); ++EdgeIndex)
	{
		if (!Layout.EdgeHasDoor[EdgeIndex])
		{
			continue;
		}
		const FVector A = CellCentre(Layout.Cells[Layout.Edges[EdgeIndex].X]);
		const FVector Bc = CellCentre(Layout.Cells[Layout.Edges[EdgeIndex].Y]);
		const bool bAlongY = !FMath::IsNearlyEqual(A.X, Bc.X); // neighbours along X share a wall running along Y
		const FVector Mid = (A + Bc) * 0.5f;
		AKamraDoor* Door = B.Door(bAlongY, bAlongY ? Mid.X : Mid.Y, bAlongY ? Mid.Y : Mid.X);
		if (Door && Layout.EdgeLocked[EdgeIndex])
		{
			Door->bLocked = true;
			Door->RequiredKeyTag = KamraTags::Item_Key_Expedition;
			Door->bConsumeKey = false;
			Door->LockedMessage = LOCTEXT("ExpLocked", "Locked. The keyhole is new; the brass around it is not.");
		}
	}
	// The door you came through: there, but it will not open again.
	if (AKamraDoor* Back = B.Door(false, CellCentre(Layout.Cells[Layout.Start]).Y - Half, CellCentre(Layout.Cells[Layout.Start]).X))
	{
		Back->bLocked = true;
		Back->LockedMessage = LOCTEXT("NoWayBack", "It doesn't open. On this side there is no keyhole at all.");
	}

	// ---- Exit: a door standing on its own in the last room, light under it
	const FVector ExitC = CellCentre(Layout.Cells[Layout.Exit]);
	if (UStaticMesh* Frame = Kit.Mesh(TEXT("SM_DoorFrame_1x2p2")))
	{
		B.Prop(Frame, ExitC + FVector(0, 0, 0), -90.0f, true);
	}
	if (UStaticMesh* Leaf = Kit.Mesh(TEXT("SM_Door_Leaf")))
	{
		B.Prop(Leaf, ExitC + FVector(0, 0, 0), -90.0f, true);
	}
	B.Light(ExitC + FVector(0, -40, 12), 25.0f, Tungsten, 250.0f); // lobby light leaking under the door
	if (AKamraExpeditionExit* Exit = World->SpawnActor<AKamraExpeditionExit>(ExitC + FVector(0, 0, 110), FRotator::ZeroRotator))
	{
		Exit->UseSound = Kit.Sound(TEXT("SFX_Expedition_Exit_Relief")) ? Kit.Sound(TEXT("SFX_Expedition_Exit_Relief")) : Kit.Sound(TEXT("SFX_Door_Open"));
	}

	// ---- Pickups
	auto FloorSpot = [&](int32 Cell)
	{
		const FVector C = CellCentre(Layout.Cells[Cell]);
		return C + FVector(R.FRandRange(-120, 120), R.FRandRange(-120, 40), 1.0f);
	};
	if (!Adv) // in a guest room's nightmare the key is earned: the seals hand it to you
	{
		B.Pickup(Kit.Mesh(TEXT("SM_KeyRingLarge")) ? Kit.Mesh(TEXT("SM_KeyRingLarge")) : Kit.Mesh(TEXT("SM_RoomKey")), FloorSpot(Layout.KeyRoom), R.FRandRange(0, 360),
			KamraTags::Item_Key_Expedition, LOCTEXT("ExpKey", "A key with no number"), LOCTEXT("ExpKeyText", "Heavy, warm. It fits a lock that is new."), false);
	}
	if (UKamraRunSubsystem::Chapters().IsValidIndex(Spec.Chapter))
	{
		const FKamraChapter& Chapter = UKamraRunSubsystem::Chapters()[Spec.Chapter];
		B.Pickup(Kit.Mesh(*Chapter.EvidenceMesh.ToString()), FloorSpot(Layout.EvidenceRoom), R.FRandRange(0, 360), Chapter.EvidenceTag, Chapter.EvidenceName, Chapter.EvidenceText, true);
	}
	else
	{
		B.Pickup(Kit.Mesh(TEXT("SM_Evidence_KeyTag")), FloorSpot(Layout.EvidenceRoom), R.FRandRange(0, 360), KamraTags::Item_Evidence,
			LOCTEXT("Keepsake", "A guest's keepsake"), LOCTEXT("KeepsakeText", "Someone wanted this back. The front desk will keep it for them."), true);
	}
	for (const int32 Cell : Layout.BottleRooms)
	{
		UStaticMesh* Bottle = Kit.Mesh(TEXT("SM_GlassBottle"));
		B.Pickup(Bottle, FloorSpot(Cell), 0.0f, KamraTags::Item_Tool_Bottle, LOCTEXT("Bottle", "Empty bottle"),
			LOCTEXT("BottleText", "Throw it (Q / RT). The crash will draw attention somewhere else."), false, true, Bottle ? FVector::OneVector : FVector(0.07f, 0.07f, 0.26f));
	}

	// ---- Creature routes: room centres and doorways
	FKamraWaypointGraph Graph;
	for (const FIntPoint& Cell : Layout.Cells)
	{
		Graph.Add(CellCentre(Cell), TEXT("Room"));
	}
	for (const FIntPoint& Edge : Layout.Edges)
	{
		const int32 Door = Graph.Add((CellCentre(Layout.Cells[Edge.X]) + CellCentre(Layout.Cells[Edge.Y])) * 0.5f, TEXT("Doorway"));
		Graph.Link(Edge.X, Door);
		Graph.Link(Door, Edge.Y);
	}

	// ---- Creatures
	AKamraGameMode* GameMode = Cast<AKamraGameMode>(UGameplayStatics::GetGameMode(this));
	AKamraStiltwalker* Hunter = nullptr;
	const FVector CreatureAt = CellCentre(Layout.Cells[Layout.CreatureRoom]);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	if (Spec.Creature == EKamraCreatureKind::Choir)
	{
		if (AKamraChoir* Choir = World->SpawnActor<AKamraChoir>(CreatureAt + FVector(0, 0, 102), FRotator::ZeroRotator, Params))
		{
			Choir->Graph = Graph;
			if (GameMode)
			{
				Choir->OnCaughtPlayer.AddDynamic(GameMode, &AKamraGameMode::HandlePlayerCaught);
			}
			Creatures.Add(Choir);
		}
	}
	else if (Spec.Creature == EKamraCreatureKind::Drowned)
	{
		if (AKamraDrowned* Drowned = World->SpawnActor<AKamraDrowned>(CreatureAt, FRotator::ZeroRotator, Params))
		{
			Drowned->Patience = FMath::Max(3.0f, 6.0f - Spec.Depth * 0.3f);
			if (GameMode)
			{
				Drowned->OnCaughtPlayer.AddDynamic(GameMode, &AKamraGameMode::HandlePlayerCaught);
			}
			Creatures.Add(Drowned);
		}
	}
	else if (Spec.Creature == EKamraCreatureKind::HollowGuests)
	{
		const int32 Count = 2 + Spec.Depth / 3 + Layout.Cells.Num() / 8;
		const TArray<int32> Dist = Layout.Distances(Layout.Start, true);
		TArray<int32> Rooms;
		for (int32 Index = 0; Index < Layout.Cells.Num(); ++Index)
		{
			if (Dist[Index] >= 2)
			{
				Rooms.Add(Index);
			}
		}
		for (int32 Guest = 0; Guest < Count && Rooms.Num() > 0; ++Guest)
		{
			const FVector At = CellCentre(Layout.Cells[Rooms[R.RandRange(0, Rooms.Num() - 1)]]) + FVector(R.FRandRange(-150, 150), R.FRandRange(-150, 150), 100);
			if (AKamraHollowGuest* Hollow = World->SpawnActor<AKamraHollowGuest>(At, FRotator(0, R.FRandRange(0, 360), 0), Params))
			{
				Hollow->Graph = Graph;
				Hollow->Variant = Guest % 2 == 0 ? TEXT("SM_HollowGuest_A") : TEXT("SM_HollowGuest_B");
				if (GameMode)
				{
					Hollow->OnCaughtPlayer.AddDynamic(GameMode, &AKamraGameMode::HandlePlayerCaught);
				}
				Creatures.Add(Hollow);
			}
		}
	}
	else
	{
		UClass* Class = Spec.Creature == EKamraCreatureKind::Shear ? AKamraShear::StaticClass() : AKamraStiltwalker::StaticClass();
		Hunter = World->SpawnActor<AKamraStiltwalker>(Class, CreatureAt + FVector(0, 0, 120), FRotator::ZeroRotator, Params);
		if (Hunter)
		{
			Hunter->Graph = Graph;
			Hunter->ChaseSpeed += Spec.Depth * 15.0f;
			Creatures.Add(Hunter);
			// In the labyrinth, the thing in the outer rows is the Groundskeeper: hooded, huge, carrying a lantern.
			if (bLabyrinth && FPackageName::DoesPackageExist(TEXT("/Game/Kamra/Meshes/Creatures3/SM_Groundskeeper")))
			{
				if (UStaticMesh* Keeper = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Kamra/Meshes/Creatures3/SM_Groundskeeper.SM_Groundskeeper")))
				{
					TArray<UStaticMeshComponent*> Parts;
					Hunter->GetComponents<UStaticMeshComponent>(Parts);
					for (UStaticMeshComponent* Part : Parts)
					{
						Part->SetHiddenInGame(true);
					}
					UStaticMeshComponent* Coat = NewObject<UStaticMeshComponent>(Hunter);
					Coat->SetupAttachment(Hunter->GetRootComponent());
					Coat->RegisterComponent();
					Coat->SetStaticMesh(Keeper);
					Coat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Coat->SetRelativeLocation(FVector(0, 0, -Hunter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
					Coat->SetRelativeRotation(FRotator(0, -90, 0)); // the kit faces -Y; the creature faces +X
					Coat->SetRenderCustomDepth(false);
				}
			}
		}
	}

	// ---- The Familiar: sometimes, far down the rooms, someone in your coat
	if (R.FRand() < 0.45f)
	{
		const TArray<int32> Dist = Layout.Distances(Layout.Start, true);
		for (int32 Index = 0; Index < Layout.Cells.Num(); ++Index)
		{
			if (Dist[Index] >= 2 && Index != Layout.Exit)
			{
				const TArray<int32> Next = Layout.Neighbours(Index, true);
				if (Next.Num() > 0)
				{
					if (AKamraFamiliar* Familiar = World->SpawnActor<AKamraFamiliar>(CellCentre(Layout.Cells[Index]), FRotator::ZeroRotator, Params))
					{
						Familiar->WalkTo = CellCentre(Layout.Cells[Next[0]]);
					}
					break;
				}
			}
		}
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("KamraLayoutCheck")))
	{
		UE_LOG(LogKamra, Display, TEXT("Layout check: expedition seed %d, chapter %d, creature %d."), Spec.Seed, Spec.Chapter, static_cast<int32>(Spec.Creature));
		KamraValidateLayout(World);
	}

	// ---- The story's papers: this chapter's documents (or, in a random room, one of the stray ones), in far rooms
	{
		TArray<FName> Papers;
		for (const FKamraDocument& Doc : FKamraStory::Documents())
		{
			if ((Spec.Room > 0 && (Doc.Chapter == 100 + Spec.Room || Doc.Chapter == -2)) ||
				(Spec.Room <= 0 && Spec.Chapter >= 0 && Doc.Chapter == Spec.Chapter) || (Spec.Room <= 0 && Spec.Chapter < 0 && Doc.Chapter == -2))
			{
				Papers.Add(Doc.Id);
			}
		}
		if (Spec.Chapter < 0 && Papers.Num() > 1)
		{
			// A guest room keeps its own document, plus one stray; a random room gets one stray.
			TArray<FName> Own, Stray;
			for (const FName& Id : Papers) { (FKamraStory::FindDocument(Id) && FKamraStory::FindDocument(Id)->Chapter >= 100 ? Own : Stray).Add(Id); }
			Papers = Own;
			if (Stray.Num() > 0) { Papers.Add(Stray[R.RandRange(0, Stray.Num() - 1)]); }
		}
		const TArray<int32> Dist = Layout.Distances(Layout.Start, true);
		TArray<int32> Rooms;
		for (int32 Index = 0; Index < Layout.Cells.Num(); ++Index)
		{
			if (Dist.IsValidIndex(Index) && Dist[Index] >= 1 && Index != Layout.Exit)
			{
				Rooms.Add(Index);
			}
		}
		Rooms.Sort([&Dist](int32 A, int32 B) { return Dist[A] > Dist[B]; }); // the farthest rooms first: you have to go looking
		for (int32 Paper = 0; Paper < Papers.Num() && Rooms.Num() > 0; ++Paper)
		{
			const int32 Room = Rooms[(Paper * 2) % Rooms.Num()];
			const bool bWet = Layout.Themes.IsValidIndex(Room) && Layout.Themes[Room] == EKamraRoomTheme::Flooded;
			const FVector At = CellCentre(Layout.Cells[Room]) + FVector(R.FRandRange(-140.0f, 140.0f), R.FRandRange(-140.0f, 140.0f), bWet ? 46.0f : 12.0f);
			if (AKamraDocumentPickup* Doc = World->SpawnActor<AKamraDocumentPickup>(At, FRotator::ZeroRotator, Params))
			{
				Doc->DocumentId = Papers[Paper];
			}
		}
	}

	// ---- The nightmare: a guest room's own look, its watchers, and the three seals between you and the way out
	if (Adv)
	{
		using N = FKamraNightmare;
		FCollisionObjectQueryParams Solid;
		Solid.AddObjectTypesToQuery(ECC_WorldStatic);
		Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
		TArray<FVector> Used;
		TArray<float> UsedWidth; // half-width of a thing on a wall (0 for things on the floor)
		auto Claim = [&](const FVector& P, float HalfWidth) { Used.Add(P); UsedWidth.Add(HalfWidth); };
		// The rooms' own mirrors (the bathroom's, over the sink) have no collision: claim their stretch of wall up front.
		for (TActorIterator<AKamraMirror> It(World); It; ++It) { Claim(It->GetActorLocation(), FMath::Max(40.0f, It->Size.X * 0.5f)); }
		auto Clear = [&](const FVector& P, const FVector& Extent, float Spacing, float HalfWidth = 0.0f)
		{
			for (int32 Index = 0; Index < Used.Num(); ++Index)
			{
				// Two things on the walls need their widths apart, not just the spacing.
				const float Need = (HalfWidth > 0.0f && UsedWidth[Index] > 0.0f) ? FMath::Max(Spacing, HalfWidth + UsedWidth[Index] + 10.0f) : Spacing;
				if (FVector::Dist2D(Used[Index], P) < Need) { return false; }
			}
			// And whatever already hangs on the walls, measured the way the audit measures it (whoever placed it).
			if (HalfWidth > 0.0f)
			{
				auto Near = [&](const AActor* A, float Other) { return FVector::Dist2D(A->GetActorLocation(), P) < FMath::Max(95.0f, HalfWidth + Other + 30.0f); };
				for (TActorIterator<AKamraMirror> It(World); It; ++It) { if (Near(*It, It->Size.X * 0.5f)) { return false; } }
				for (TActorIterator<AKamraWatchingPortrait> It(World); It; ++It) { if (Near(*It, 45.0f)) { return false; } }
				for (TActorIterator<AKamraBloodWriting> It(World); It; ++It) { if (Near(*It, 110.0f)) { return false; } }
			}
			// Only what would stop you counts (water and other trigger volumes do not).
			FCollisionQueryParams Query(SCENE_QUERY_STAT(KamraNightSpot), false);
			if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0)) { Query.AddIgnoredActor(Pawn); }
			return !World->OverlapAnyTestByChannel(P, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeBox(Extent), Query);
		};
		// A free spot on the floor of a room (corners and the sides of the cross the doorways make).
		auto NightSpot = [&](int32 Cell, FVector& Out)
		{
			const FVector C = CellCentre(Layout.Cells[Cell]);
			TArray<FVector2D> Spots = { {220, 220}, {-220, 220}, {220, -220}, {-220, -220}, {220, 110}, {-220, 110}, {220, -110}, {-220, -110},
				{110, 220}, {-110, 220}, {110, -220}, {-110, -220}, {150, 150}, {-150, 150}, {150, -150}, {-150, -150} };
			for (int32 Index = Spots.Num() - 1; Index > 0; --Index) { Spots.Swap(Index, R.RandRange(0, Index)); }
			for (const FVector2D& S : Spots)
			{
				const FVector P = C + FVector(S.X, S.Y, 0);
				if (Clear(P + FVector(0, 0, 55), FVector(38, 38, 45), 95.0f))
				{
					Claim(P, 0.0f);
					Out = P;
					return true;
				}
			}
			return false;
		};
		// A free stretch of wall at a height: returns the point on the wall face and the yaw facing into the room.
		auto WallSpot = [&](int32 Cell, float Z, float HalfWidth, float HalfHeight, FVector& Out, float& Yaw)
		{
			const FVector C = CellCentre(Layout.Cells[Cell]);
			struct FSide { FVector Normal; float Yaw; };
			TArray<FSide> Sides = { { FVector(-1, 0, 0), 180.0f }, { FVector(1, 0, 0), 0.0f }, { FVector(0, -1, 0), -90.0f }, { FVector(0, 1, 0), 90.0f } };
			for (int32 Index = Sides.Num() - 1; Index > 0; --Index) { Sides.Swap(Index, R.RandRange(0, Index)); }
			for (const FSide& Side : Sides)
			{
				for (const float Along : { 200.0f, -200.0f, 160.0f, -160.0f, 250.0f, -250.0f })
				{
					const FVector Tangent(-Side.Normal.Y, Side.Normal.X, 0.0f);
					const FVector Face = C - Side.Normal * (Half - FKamraRuntimeBuilder::WallThickness) + Tangent * Along; // wall face point (Side.Normal points into the room)
					const FVector Probe = Face + Side.Normal * 22.0f + FVector(0, 0, Z);
					const FVector Extent = FMath::Abs(Side.Normal.X) > 0.5f ? FVector(12, HalfWidth, HalfHeight) : FVector(HalfWidth, 12, HalfHeight);
					// There has to be real wall behind all of it (not an archway, not a door).
					bool bBacked = true;
					for (const float U : { -0.9f, 0.0f, 0.9f })
					{
						for (const float V : { -0.8f, 0.8f })
						{
							const FVector Start = Face + Tangent * (U * HalfWidth) + FVector(0, 0, Z + V * HalfHeight) + Side.Normal * 25.0f;
							FHitResult Hit;
							const bool bHit = World->LineTraceSingleByChannel(Hit, Start, Start - Side.Normal * 45.0f, ECC_Visibility);
							bBacked &= bHit && Cast<AStaticMeshActor>(Hit.GetActor()) != nullptr;
						}
					}
					if (bBacked && Clear(Probe, Extent, 70.0f, HalfWidth))
					{
						Claim(Probe, HalfWidth);
						Out = Face + FVector(0, 0, Z);
						Yaw = Side.Yaw;
						return true;
					}
				}
			}
			return false;
		};

		TArray<int32> Reachable;
		const TArray<int32> Dist = Layout.Distances(Layout.Start, true);
		for (int32 Index = 0; Index < Layout.Cells.Num(); ++Index)
		{
			if (Index != Layout.Exit) { Reachable.Add(Index); }
		}
		Reachable.Sort([&Dist](int32 A, int32 Bc) { return Dist[A] > Dist[Bc]; }); // farthest first
		auto Pick = [&](int32 Nth) { return Reachable[FMath::Abs(Nth) % Reachable.Num()]; };
		// Try the preferred room first, then every other room, until something fits.
		auto AnyNightSpot = [&](int32 Nth, FVector& Out, int32& OutCell)
		{
			for (int32 Step = 0; Step < Reachable.Num(); ++Step) { OutCell = Pick(Nth + Step); if (NightSpot(OutCell, Out)) { return true; } }
			return false;
		};
		auto AnyWallSpot = [&](int32 Nth, float Z, float HW, float HH, FVector& Out, float& Yaw)
		{
			for (int32 Step = 0; Step < Reachable.Num(); ++Step) { if (WallSpot(Pick(Nth + Step), Z, HW, HH, Out, Yaw)) { return true; } }
			for (int32 Step = 0; Step < Reachable.Num(); ++Step) { if (WallSpot(Pick(Nth + Step), Z, HW * 0.7f, HH * 0.7f, Out, Yaw)) { return true; } }
			return false;
		};
		int32 Placed_Lock = 0, Placed_Tokens = 0, Placed_Altar = 0, Placed_Candles = 0, Placed_Clues = 0;

		AKamraAdventureState* State = World->SpawnActor<AKamraAdventureState>(FVector::ZeroVector, FRotator::ZeroRotator);
		State->Room = Adv->Room;
		// A room with its own chain of stages (Docs/ROOM_PUZZLES.md) has no seals: the chain is the night.
		const bool bChain = FKamraRoomChains::Find(Adv->Room) != nullptr;
		const TArray<EKamraSealKind> Seals = bChain ? TArray<EKamraSealKind>() : Adv->Seals;
		State->Seals = Seals;
		State->Broken.Init(false, Seals.Num());

		// A mirror on the opposite wall of the same room, facing the point At (on a wall, facing Yaw). False if there is none.
		auto OppositeMirror = [&](const FVector& At, float Yaw, const FText& Words)
		{
			const FVector N = FRotator(0, Yaw, 0).Vector();
			const FVector T(-N.Y, N.X, 0.0f);
			const float Across = CellSize - 2.0f * FKamraRuntimeBuilder::WallThickness;
			for (const float Shift : { 0.0f, 60.0f, -60.0f, 120.0f, -120.0f, 180.0f, -180.0f })
			{
				const FVector Face = At + N * Across + T * Shift;
				bool bBacked = true;
				for (const float U : { -50.0f, 0.0f, 50.0f })
				{
					for (const float V : { -55.0f, 55.0f })
					{
						const FVector Start = Face + T * U + FVector(0, 0, V) - N * 25.0f;
						FHitResult Hit;
						bBacked &= World->LineTraceSingleByChannel(Hit, Start, Start + N * 45.0f, ECC_Visibility) && Cast<AStaticMeshActor>(Hit.GetActor()) != nullptr;
					}
				}
				const FVector Probe = Face - N * 22.0f;
				const FVector Extent = FMath::Abs(N.X) > 0.5f ? FVector(12, 50, 60) : FVector(50, 12, 60);
				if (!bBacked || !Clear(Probe, Extent, 70.0f, 50.0f))
				{
					continue;
				}
				Claim(Probe, 50.0f);
				const FRotator Facing(0, Yaw + 180.0f, 0);
				if (AKamraMirror* Mirror = World->SpawnActorDeferred<AKamraMirror>(AKamraMirror::StaticClass(), FTransform(Facing, Face)))
				{
					Mirror->Size = FVector2D(95.0f, 125.0f);
					Mirror->Lines = { FText::Format(LOCTEXT("MirrorReads", "In the glass, the writing on the wall behind you reads the right way round: {0}"),
						FText::FromString(Words.ToString().Replace(TEXT("\n"), TEXT(" - ")))) };
					Mirror->FinishSpawning(FTransform(Facing, Face));
				}
				return true;
			}
			return false;
		};
		AKamraBloodWriting* LastWriting = nullptr;
		AKamraInteractProp* LastReader = nullptr;
		auto Writing = [&](int32 Cell, const FText& Words, bool bClue, bool bMirrored)
		{
			LastWriting = nullptr;
			LastReader = nullptr;
			FVector At; float Yaw = 0.0f;
			if (!(bClue ? AnyWallSpot(Reachable.IndexOfByKey(Cell), 165.0f, 110.0f, 45.0f, At, Yaw) : WallSpot(Cell, 185.0f, 110.0f, 45.0f, At, Yaw)))
			{
				return;
			}
			Placed_Clues += bClue ? 1 : 0;
			const FRotator Rot(0, Yaw, 0);
			// Mirror-writing: backwards on the wall, the right way round in the mirror across the room.
			bMirrored = bMirrored && OppositeMirror(At, Yaw, Words);
			if (AKamraBloodWriting* W = World->SpawnActor<AKamraBloodWriting>(At + Rot.Vector() * 1.5f, Rot, Params))
			{
				W->bAppearsUnseen = !bClue;
				W->SetWords(Words, bClue ? 38.0f : 26.0f);
				LastWriting = W;
				if (bMirrored)
				{
					W->SetActorScale3D(FVector(1.0f, -1.0f, 1.0f));
				}
			}
			if (bClue && bMirrored)
			{
				if (AKamraInteractProp* Read = World->SpawnActor<AKamraInteractProp>(At + Rot.Vector() * 8.0f, Rot, Params))
				{
					Read->Volume->SetBoxExtent(FVector(6.0f, 110.0f, 55.0f));
					Read->Prompt = LOCTEXT("ReadWall", "Read the writing on the wall");
					Read->NoiseRadius = 0.0f;
					Read->Lines = { LOCTEXT("WallBackwards", "Written in blood, and backwards: every letter and every number is the wrong way round. It was meant to be read in a mirror. There is one on the wall behind you.") };
				}
			}
			else if (bClue)
			{
				// You can read it properly when you look at it: the words, and the numbers, plainly.
				if (AKamraInteractProp* Read = World->SpawnActor<AKamraInteractProp>(At + Rot.Vector() * 8.0f, Rot, Params))
				{
					Read->Volume->SetBoxExtent(FVector(6.0f, 110.0f, 55.0f));
					Read->Prompt = LOCTEXT("ReadWall", "Read the writing on the wall");
					Read->NoiseRadius = 0.0f;
					LastReader = Read;
					Read->Lines = { FText::Format(LOCTEXT("WallSays", "Written in blood, still wet: {0}"), FText::FromString(Words.ToString().Replace(TEXT("\n"), TEXT(" - ")))) };
				}
			}
			if (bClue)
			{
				// Clues bleed, so you notice them; a red glow so the torch is not the only way to read them.
				if (AKamraBleedingWall* Blood = World->SpawnActor<AKamraBleedingWall>(FVector(At.X, At.Y, 0) + Rot.Vector() * 0.5f, Rot, Params))
				{
					Blood->Width = 200.0f; Blood->Height = RoomHeight; Blood->Runs = 7; Blood->Seed = R.RandRange(1, 99999);
				}
				B.Light(At + Rot.Vector() * 70.0f + FVector(0, 0, 30.0f), 7.0f, FLinearColor(1.0f, 0.22f, 0.15f), 320.0f); // a red glow you can see from the doorway
			}
		};

		// Seal: the lock
		if (Seals.Contains(EKamraSealKind::Code))
		{
			State->Code = { R.RandRange(1, 9), R.RandRange(0, 9), R.RandRange(1, 9) };
			FVector At; float Yaw = 0.0f;
			if (AnyWallSpot(0, 110.0f, 45.0f, 45.0f, At, Yaw))
			{
				++Placed_Lock;
				const FRotator Rot(0, Yaw, 0);
				PropOr(TEXT("SM_Safe_Wall"), At - FVector(0, 0, 30.0f), Yaw, false, FVector(30, 50, 60), TEXT("MI_Iron"));
				if (AKamraPuzzle* Lock = World->SpawnActorDeferred<AKamraPuzzle>(AKamraPuzzle::StaticClass(), FTransform(Rot, At + Rot.Vector() * 30.0f)))
				{
					Lock->Kind = EKamraPuzzleKind::Dials;
					Lock->PuzzleId = FName(*FString::Printf(TEXT("Adv%dLock"), Adv->Room));
					Lock->bRecordDiscovery = false;
					Lock->Title = FText::FromString(Adv->CodeLock.ToString().ToUpper());
					Lock->Prompt = FText::Format(LOCTEXT("TryLock", "Try {0}"), Adv->CodeLock);
					Lock->Intro = Adv->CodeIntro;
					Lock->SolvedText = LOCTEXT("LockOpen", "The wheels catch, one after another, and the lock falls open.");
					Lock->WrongText = LOCTEXT("LockWrong", "Nothing. Somewhere behind the wall, something laughs, very quietly. The numbers are written in blood on a wall in one of the other rooms - look for the red light.");
					Lock->ActionLabel = LOCTEXT("LockTry", "Try it");
					Lock->DialLabels = { FText::FromString(TEXT("I")), FText::FromString(TEXT("II")), FText::FromString(TEXT("III")) };
					Lock->DialMax = { 9, 9, 9 };
					Lock->Solution = State->Code;
					TWeakObjectPtr<AKamraAdventureState> WeakState(State);
					Lock->OnSolvedHook = [WeakState]() { if (WeakState.IsValid()) { WeakState->BreakSeal(EKamraSealKind::Code); } };
					Lock->FinishSpawning(FTransform(Rot, At + Rot.Vector() * 30.0f));
				}
			}
			// The numbers, in blood, somewhere else. In the bath and the mirror room, backwards: read them in a mirror.
			const FText Digits = FText::FromString(FString::Printf(TEXT("%d   %d   %d"), State->Code[0], State->Code[1], State->Code[2]));
			Writing(Pick(Reachable.Num() / 2), FText::Format(Adv->CodeClue, Digits), true, Adv->Room == 313 || Adv->Room == 326);
			if (Adv->bCodeInFlashOnly && LastWriting)
			{
				// 323: the numbers are only there in the instant of the flash.
				LastWriting->bFlashOnly = true;
				if (LastReader) { LastReader->Lines = { LOCTEXT("FlashOnly", "Only wet streaks on the wall. But in the last flash, for an instant, you are sure there were numbers here.") }; }
			}
		}

		// Seal: the portraits (and portraits everywhere anyway: they watch)
		{
			const int32 Count = FMath::Max(Adv->Portraits, Seals.Contains(EKamraSealKind::Portrait) ? 3 : 0);
			const int32 Target = Seals.Contains(EKamraSealKind::Portrait) ? R.RandRange(0, Count - 1) : INDEX_NONE;
			int32 Placed = 0;
			for (int32 Index = 0; Index < Count * 3 && Placed < Count; ++Index)
			{
				FVector At; float Yaw = 0.0f;
				if (!WallSpot(Pick(Index + 1), 165.0f, 45.0f, 55.0f, At, Yaw))
				{
					continue;
				}
				const FRotator Rot(0, Yaw, 0);
				if (AKamraWatchingPortrait* P = World->SpawnActorDeferred<AKamraWatchingPortrait>(AKamraWatchingPortrait::StaticClass(), FTransform(Rot, At)))
				{
					P->bClosedEyes = Placed == Target;
					P->bOnlyInMirrors = P->bClosedEyes && Adv->bPortraitInMirrorOnly;
					P->bBleeding = Adv->bBleeding && R.FRand() < 0.3f;
					P->SkinMaterial = Adv->PortraitSkin;
					P->Seed = R.RandRange(1, 1000000);
					P->Title = Adv->PortraitName;
					P->FinishSpawning(FTransform(Rot, At));
					++Placed;
				}
			}
		}

		// Seal: give back what was taken
		if (Seals.Contains(EKamraSealKind::Offering))
		{
			FName TokenMesh = NAME_None;
			switch (Adv->Room)
			{
			case 315: TokenMesh = TEXT("SM_RoomKey"); break;
			case 320: TokenMesh = TEXT("SM_Toy_Block"); break;
			case 323: TokenMesh = TEXT("SM_Evidence_Cassette"); break;
			case 325: TokenMesh = TEXT("SM_Evidence_Polaroid"); break;
			case 328: TokenMesh = TEXT("SM_Evidence_LedgerPage"); break;
			default: break;
			}
			for (int32 Token = 0; Token < AKamraAdventureState::TokensNeeded; ++Token)
			{
				FVector At; int32 TokenCell = 0;
				if (AnyNightSpot(Token * 2 + 1, At, TokenCell))
				{
					++Placed_Tokens;
					if (AKamraSealPiece* Piece = World->SpawnActorDeferred<AKamraSealPiece>(AKamraSealPiece::StaticClass(), FTransform(At + FVector(0, 0, 15))))
					{
						Piece->Role = EKamraSealPieceRole::Token;
						Piece->CompanionMesh = TokenMesh;
						Piece->FinishSpawning(FTransform(At + FVector(0, 0, 15)));
						Piece->Setup();
					}
				}
			}
			FVector AltarAt; int32 AltarCell = 0;
			if (AnyNightSpot(Reachable.Num() - 2, AltarAt, AltarCell))
			{
				++Placed_Altar;
				const float Yaw = FRotator((CellCentre(Layout.Cells[AltarCell]) - AltarAt).GetSafeNormal2D().Rotation()).Yaw;
				PropOr(*Adv->AltarMesh.ToString(), AltarAt, Yaw, true, FVector(60, 60, 80), TEXT("MI_Wood_WalnutDark"));
				if (AKamraSealPiece* Altar = World->SpawnActorDeferred<AKamraSealPiece>(AKamraSealPiece::StaticClass(), FTransform(AltarAt + FVector(0, 0, 70))))
				{
					Altar->Role = EKamraSealPieceRole::Altar;
					Altar->FinishSpawning(FTransform(AltarAt + FVector(0, 0, 70)));
					Altar->Volume->SetBoxExtent(FVector(50, 50, 60));
				}
			}
		}

		// Seal: the candles, in the order written on a wall
		if (Seals.Contains(EKamraSealKind::Candles))
		{
			TArray<int32> Marks;
			for (int32 Index = 0; Index < FKamraAdventures::CandleMarks().Num(); ++Index) { Marks.Add(Index); }
			for (int32 Index = Marks.Num() - 1; Index > 0; --Index) { Marks.Swap(Index, R.RandRange(0, Index)); }
			Marks.SetNum(4);
			TArray<FText> Order;
			for (int32 Candle = 0; Candle < 4; ++Candle)
			{
				FVector At; int32 CandleCell = 0;
				if (!AnyNightSpot(Candle * 2 + (Seals.Contains(EKamraSealKind::Offering) ? 2 : 0), At, CandleCell))
				{
					continue;
				}
				++Placed_Candles;
				const FKamraAdventures::FCandleMark& Mark = FKamraAdventures::CandleMarks()[Marks[Candle]];
				if (AKamraSealPiece* Piece = World->SpawnActorDeferred<AKamraSealPiece>(AKamraSealPiece::StaticClass(), FTransform(At + FVector(0, 0, 30))))
				{
					Piece->Role = EKamraSealPieceRole::Candle;
					Piece->CandleIndex = State->CandleOrder.Num();
					Piece->CandleName = Mark.Name;
					Piece->CompanionMesh = Mark.Mesh;
					Piece->FinishSpawning(FTransform(At + FVector(0, 0, 30)));
					Piece->Setup();
					State->CandleOrder.Add(Piece->CandleIndex);
					Order.Add(Mark.Upper);
				}
			}
			// Shuffle the order to light them in; the wall says which.
			TArray<int32> Perm;
			for (int32 Index = 0; Index < State->CandleOrder.Num(); ++Index) { Perm.Add(Index); }
			for (int32 Index = Perm.Num() - 1; Index > 0; --Index) { Perm.Swap(Index, R.RandRange(0, Index)); }
			TArray<FText> Written;
			for (const int32 P : Perm) { Written.Add(Order[P]); }
			State->CandleOrder = Perm;
			Writing(Pick(Reachable.Num() / 2 + 1), FText::Join(FText::FromString(TEXT("\n")), Written), true, false);
		}

		// Seal: the room's own puzzle
		int32 Placed_Riddle = 0;
		if (Seals.Contains(EKamraSealKind::Signature))
		{
			if (!Adv->RiddleClue.IsEmpty())
			{
				Writing(Pick(Reachable.Num() / 2 + 2), Adv->RiddleClue, true, false);
			}
			if (Adv->Riddle == EKamraRiddle::Decoys || Adv->Riddle == EKamraRiddle::Dig)
			{
				// The right ones and the wrong ones, all through the rooms.
				TArray<TPair<FText, bool>> Pieces;
				for (const FText& L : Adv->RightLabels) { Pieces.Add({ L, true }); }
				for (const FText& L : Adv->WrongLabels) { Pieces.Add({ L, false }); }
				for (int32 I = Pieces.Num() - 1; I > 0; --I) { Pieces.Swap(I, R.RandRange(0, I)); }
				static const TCHAR* DressMats[] = { TEXT("MI_Fabric_ForestGreen"), TEXT("MI_Gown_White"), TEXT("MI_Fabric_Burgundy"), TEXT("MI_Fabric_Black"), TEXT("MI_Stone_Grey"), TEXT("MI_Fabric_Sage") };
				UStaticMesh* Mesh = Kit.Mesh(*Adv->RiddleMesh.ToString());
				for (int32 I = 0; I < Pieces.Num(); ++I)
				{
					FVector At; int32 Cell = 0;
					if (!AnyNightSpot(I * 3 + 1, At, Cell))
					{
						continue;
					}
					const float PieceHalf = Mesh ? FMath::Max(25.0f, Mesh->GetBounds().BoxExtent.Z) : 40.0f;
					if (AKamraRiddlePiece* Piece = World->SpawnActorDeferred<AKamraRiddlePiece>(AKamraRiddlePiece::StaticClass(), FTransform(FRotator(0, R.FRandRange(0, 360), 0), At + FVector(0, 0, PieceHalf))))
					{
						Piece->bRight = Pieces[I].Value;
						Piece->Label = Pieces[I].Key;
						Piece->FinishSpawning(FTransform(FRotator(0, R.FRandRange(0, 360), 0), At + FVector(0, 0, PieceHalf)));
						// Room 322: real gowns, two cuts in turn, as if someone invisible were still wearing them.
						UStaticMesh* PieceMesh = Mesh;
						if (Adv->Room == 322)
						{
							if (UStaticMesh* Gown = Kit.Mesh(I % 2 ? TEXT("SM_Dress_Rose") : TEXT("SM_Dress_Formal"))) { PieceMesh = Gown; }
						}
						if (PieceMesh)
						{
							Piece->Body->SetStaticMesh(PieceMesh);
							const FBox Box = PieceMesh->GetBoundingBox();
							// Kit meshes have their pivot at the floor; the gowns may not, so stand their hem on the floor.
							Piece->Body->SetRelativeLocation(FVector(0, 0, -PieceHalf - (PieceMesh == Mesh ? 0.0f : static_cast<float>(Box.Min.Z))));
							const FVector E = PieceMesh->GetBounds().BoxExtent;
							Piece->Volume->SetBoxExtent(FVector(FMath::Max(E.X, 25.0f), FMath::Max(E.Y, 25.0f), PieceHalf));
						}
						if (Adv->Room == 322)
						{
							// the dresses: the green one is the one she meant
							const FString L = Pieces[I].Key.ToString();
							const int32 M = L.Contains(TEXT("green")) ? 0 : L.Contains(TEXT("white")) ? 1 : L.Contains(TEXT("red")) ? 2 : L.Contains(TEXT("black")) ? 3 : L.Contains(TEXT("grey")) ? 4 : 5;
							if (UMaterialInterface* Mat = Kit.Mat(DressMats[M])) { for (int32 Slot = 0; Slot < Piece->Body->GetNumMaterials(); ++Slot) { Piece->Body->SetMaterial(Slot, Mat); } }
						}
						if (Adv->Riddle == EKamraRiddle::Dig)
						{
							Piece->Body->SetRelativeScale3D(FVector(0.6f, 0.6f, 0.5f));
							Piece->Body->SetRelativeLocation(FVector(0, 0, -PieceHalf));
							if (Piece->bRight)
							{
								// small footprints in the snow, leading to it from the middle of its room
								const FVector C = CellCentre(Layout.Cells[Cell]);
								const FVector To = (At - C).GetSafeNormal2D();
								const float Len = FVector::Dist2D(At, C);
								for (float D = 20.0f; D < Len - 40.0f; D += 32.0f)
								{
									const FVector Side = FVector(-To.Y, To.X, 0) * ((FMath::RoundToInt(D / 32.0f) % 2) ? 7.0f : -7.0f);
									B.Box(C + To * D + Side + FVector(0, 0, 1.0f), FVector(13, 8, 1.2f), Kit.Mat(TEXT("MI_Skin_Shadow")), FRotator(0, To.Rotation().Yaw, 0));
								}
							}
						}
						if (Adv->Room == 320)
						{
							Piece->Body->SetRelativeRotation(FRotator(0, -90.0f + R.FRandRange(-60, 60), 0)); // facing the wall, counting
						}
						++Placed_Riddle;
					}
				}
			}
			else if (Adv->Riddle == EKamraRiddle::Melody)
			{
				// 314: the gramophone, on a little table, its horn turned to the room.
				FVector At; int32 Cell = 0;
				if (AnyNightSpot(Reachable.Num() / 3, At, Cell))
				{
					PropOr(TEXT("SM_SideTable_Round"), At, 0.0f, true, FVector(60, 60, 70), TEXT("MI_Wood_Walnut"));
					if (UStaticMesh* Box = Kit.Mesh(TEXT("SM_Toy_MusicBox"))) { if (AStaticMeshActor* G = B.Prop(Box, At + FVector(0, 0, 70), 30.0f, true, FVector(2.2f))) { G->SetActorEnableCollision(false); } }
					if (AKamraPuzzle* Gram = World->SpawnActorDeferred<AKamraPuzzle>(AKamraPuzzle::StaticClass(), FTransform(At + FVector(0, 0, 95))))
					{
						Gram->Kind = EKamraPuzzleKind::Melody;
						Gram->PuzzleId = TEXT("Adv314Waltz");
						Gram->bRecordDiscovery = false;
						Gram->Title = LOCTEXT("GramT", "THE GRAMOPHONE");
						Gram->Prompt = LOCTEXT("GramP", "Wind the gramophone");
						Gram->Intro = LOCTEXT("GramI", "A gramophone with a cracked horn, and a little keyboard on its lid for choosing the tune. The band's last waltz is written on a wall somewhere.");
						Gram->SolvedText = Adv->RiddleRight;
						Gram->ActionLabel = LOCTEXT("GramA", "Close the lid");
						Gram->Solution = { 4, 2, 0, 2 }; // G E C E
						TWeakObjectPtr<AKamraAdventureState> WeakState(State);
						Gram->OnSolvedHook = [WeakState]() { if (WeakState.IsValid()) { WeakState->BreakSeal(EKamraSealKind::Signature); } };
						Gram->FinishSpawning(FTransform(At + FVector(0, 0, 95)));
						++Placed_Riddle;
					}
				}
			}
			else if (Adv->Riddle == EKamraRiddle::Knock)
			{
				// 327: the storage door, bolted, low knocking behind it.
				FVector At; float Yaw = 0.0f;
				if (AnyWallSpot(Reachable.Num() / 3, 110.0f, 55.0f, 105.0f, At, Yaw))
				{
					const FRotator Rot(0, Yaw, 0);
					PropOr(TEXT("SM_Door_Leaf"), At - FVector(0, 0, 110.0f) + Rot.Vector() * 1.0f, Yaw, false, FVector(6, 100, 220), TEXT("MI_Wood_WalnutDark"));
					B.Box(At + Rot.Vector() * 8.0f + FVector(0, 0, 10.0f), FVector(8, 30, 6), Kit.Mat(TEXT("MI_Iron")), Rot); // the bolt
					if (AKamraRiddlePiece* Door = World->SpawnActorDeferred<AKamraRiddlePiece>(AKamraRiddlePiece::StaticClass(), FTransform(Rot, At + Rot.Vector() * 20.0f)))
					{
						Door->bKnockDoor = true;
						Door->Label = Adv->RightLabels.Num() ? Adv->RightLabels[0] : FText::GetEmpty();
						Door->KnockPattern = { R.RandRange(1, 3), R.RandRange(2, 4) };
						Door->FinishSpawning(FTransform(Rot, At + Rot.Vector() * 20.0f));
						Door->Volume->SetBoxExtent(FVector(15, 55, 100));
						++Placed_Riddle;
					}
				}
			}
		}

		// The rest of the room's wrongness.
		for (const FText& Words : Adv->Writings)
		{
			Writing(Pick(R.RandRange(0, Reachable.Num() - 1)), Words, false, false);
		}
		for (int32 Cell = 0; Cell < Layout.Cells.Num(); ++Cell)
		{
			const FVector C = CellCentre(Layout.Cells[Cell]);
			if (Adv->bBleeding && Cell != Layout.Exit && R.FRand() < 0.55f)
			{
				FVector At; float Yaw = 0.0f;
				if (WallSpot(Cell, 150.0f, 95.0f, 60.0f, At, Yaw))
				{
					if (AKamraBleedingWall* Blood = World->SpawnActor<AKamraBleedingWall>(FVector(At.X, At.Y, 0) + FRotator(0, Yaw, 0).Vector() * 0.5f, FRotator(0, Yaw, 0), Params))
					{
						Blood->Width = 190.0f; Blood->Height = RoomHeight; Blood->Runs = R.RandRange(6, 12); Blood->Seed = R.RandRange(1, 99999);
					}
				}
			}
			if (Adv->bBreathing && Cell != Layout.Start && R.FRand() < 0.6f)
			{
				FVector At; float Yaw = 0.0f;
				if (WallSpot(Cell, 120.0f, 95.0f, 110.0f, At, Yaw))
				{
					if (AKamraBreathingWall* Wall = World->SpawnActor<AKamraBreathingWall>(FVector(At.X, At.Y, 0), FRotator(0, Yaw, 0), Params))
					{
						Wall->Width = 180.0f; Wall->Height = 250.0f;
					}
				}
			}
			if ((Adv->bMirrors && R.FRand() < 0.6f) || (Adv->Room == 326))
			{
				FVector At; float Yaw = 0.0f;
				if (WallSpot(Cell, 150.0f, 40.0f, 60.0f, At, Yaw))
				{
					if (AKamraMirror* Mirror = World->SpawnActorDeferred<AKamraMirror>(AKamraMirror::StaticClass(), FTransform(FRotator(0, Yaw, 0), At)))
					{
						Mirror->Size = FVector2D(65.0f, 110.0f);
						Mirror->FinishSpawning(FTransform(FRotator(0, Yaw, 0), At));
					}
				}
			}
			if (Adv->bUpsideDown && Cell != Layout.Exit)
			{
				// The furniture is on the ceiling, as if the room had been turned over and nobody told it.
				const TCHAR* Hanging[] = { TEXT("SM_DiningChair"), TEXT("SM_SideTable_Round"), TEXT("SM_Nightstand"), TEXT("SM_BallroomChair"), TEXT("SM_Armchair"), TEXT("SM_Lamp_Floor") };
				for (int32 Count = R.RandRange(1, 3); Count > 0; --Count)
				{
					if (UStaticMesh* Mesh = Kit.Mesh(Hanging[R.RandRange(0, UE_ARRAY_COUNT(Hanging) - 1)]))
					{
						const FVector At = C + FVector(R.FRandRange(-220, 220), R.FRandRange(-220, 220), RoomHeight);
						if (AStaticMeshActor* Prop = B.Prop(Mesh, At, R.FRandRange(0, 360), true))
						{
							Prop->SetActorEnableCollision(false);
							Prop->SetActorRotation(FRotator(0, R.FRandRange(0, 360), 180.0f));
							const FBox Box = Prop->GetComponentsBoundingBox();
							Prop->AddActorWorldOffset(FVector(At.X - Box.GetCenter().X, At.Y - Box.GetCenter().Y, RoomHeight - 1.0f - Box.Max.Z)); // rolled over, hanging from the ceiling
						}
					}
				}
			}
			if (Adv->bSnow)
			{
				if (AKamraSnowfall* Snow = World->SpawnActorDeferred<AKamraSnowfall>(AKamraSnowfall::StaticClass(), FTransform(C + FVector(0, 0, RoomHeight * 0.5f))))
				{
					Snow->Extent = FVector(Half, Half, RoomHeight * 0.5f);
					Snow->FlakeCount = 180;
					Snow->Wind = FVector(R.FRandRange(-40.0f, 40.0f), R.FRandRange(-40.0f, 40.0f), 0.0f);
					Snow->FlakeMaterial = Kit.Mat(TEXT("MI_SnowFlake")) ? Kit.Mat(TEXT("MI_SnowFlake")) : Kit.Mat(TEXT("MI_Linen_Ivory"));
					Snow->FinishSpawning(FTransform(C + FVector(0, 0, RoomHeight * 0.5f)));
				}
				if (UStaticMesh* Drift = Kit.Mesh(R.FRand() < 0.5f ? TEXT("SM_SnowDrift_A") : TEXT("SM_SnowDrift_B")))
				{
					FVector At;
					if (NightSpot(Cell, At))
					{
						if (AStaticMeshActor* D = B.Prop(Drift, At, R.FRandRange(0, 360), true, FVector(0.35f, 0.35f, 0.3f))) { D->SetActorEnableCollision(false); }
					}
				}
			}
			if (Adv->bLuggage || Adv->bToys)
			{
				const TCHAR* Litter[] = { TEXT("SM_Suitcase_Old"), TEXT("SM_Suitcase_Old"), TEXT("SM_DeskBell") };
				const TCHAR* Toys[] = { TEXT("SM_Toy_Block"), TEXT("SM_Toy_SpinningTop"), TEXT("SM_Toy_MusicBox"), TEXT("SM_Toy_Block") };
				for (int32 Count = R.RandRange(1, 2); Count > 0; --Count)
				{
					FVector At;
					if (NightSpot(Cell, At))
					{
						const TCHAR* Name = Adv->bToys ? Toys[R.RandRange(0, 3)] : Litter[R.RandRange(0, 2)];
						if (UStaticMesh* Mesh = Kit.Mesh(Name)) { B.Prop(Mesh, At, R.FRandRange(0, 360), true); }
					}
				}
			}
		}
		// The room's chain: its parts on free floor and free wall, room after room, the farthest first.
		if (bChain)
		{
			TArray<TPair<FVector, float>> Floors, Walls;
			// A wide stretch of tiled wall for a pipe board (room 313's valves), claimed before anything else takes it.
			TOptional<TPair<FVector, float>> Board;
			if (AKamraRoomChain::WantsBoard(Adv->Room))
			{
				FVector At; float Yaw = 0.0f;
				if (AnyWallSpot(0, 120.0f, 130.0f, 85.0f, At, Yaw)) { Board = TPair<FVector, float>(At, Yaw); }
			}
			for (int32 Index = 0; Index < Reachable.Num(); ++Index)
			{
				const int32 Cell = Reachable[Index];
				const FVector Centre = CellCentre(Layout.Cells[Cell]);
				for (int32 Try = 0; Try < 3; ++Try)
				{
					FVector At;
					if (NightSpot(Cell, At)) { Floors.Add({ At, (float)(Centre - At).Rotation().Yaw }); }
					float Yaw = 0.0f;
					if (WallSpot(Cell, 0.0f, 45.0f, 70.0f, At, Yaw)) { Walls.Add({ At, Yaw }); }
				}
			}
			AKamraRoomChain::Build(World, Adv->Room, Floors, Walls, Spec.Seed + Adv->Room, Board);
		}
		// The figures that watch you.
		if (UStaticMesh* FigureMesh = Adv->FigureMesh.IsNone() ? nullptr : Kit.Mesh(*Adv->FigureMesh.ToString()))
		{
			for (int32 Figure = 0; Figure < Adv->Figures; ++Figure)
			{
				const int32 Cell = Pick(Figure);
				if (Cell == Layout.Start)
				{
					continue;
				}
				FVector At;
				if (!NightSpot(Cell, At))
				{
					continue;
				}
				if (AKamraWatcher* Watcher = World->SpawnActor<AKamraWatcher>(At, FRotator(0, R.FRandRange(0, 360), 0), Params))
				{
					const FVector C = CellCentre(Layout.Cells[Cell]);
					// They wander, but never up against a wall (where they would stand in front of a portrait or a mirror).
					Watcher->Home = FBox(C - FVector(Half - 150.0f, Half - 150.0f, 0), C + FVector(Half - 150.0f, Half - 150.0f, 0));
					Watcher->MeshYaw = Adv->FigureMesh == TEXT("SM_Mannequin_Stand") ? 0.0f : -90.0f;
					UStaticMesh* Body = FigureMesh;
					const bool bBath = Adv->FigureMesh == TEXT("SM_BathGhost");
					if (bBath && Figure % 2 == 1 && Kit.Mesh(TEXT("SM_BathGhost_B"))) { Body = Kit.Mesh(TEXT("SM_BathGhost_B")); }
					Watcher->SetMesh(Body, Adv->FigureMesh == TEXT("SM_Familiar") || Adv->FigureMesh == TEXT("SM_Charlotte") || bBath || Adv->FigureMesh == TEXT("SM_Waitress") ? nullptr : Kit.Mat(TEXT("MI_Porcelain")));
					if (bBath)
					{
						// Agnes comes closer than the others, and you hear her dripping before you see her.
						Watcher->MinDistance = 170.0f;
						FKamraNightmare::Loop(Watcher, Kit.Sound(TEXT("SFX_Water_Drip_Loop")), 0.7f, 600.0f);
					}
				}
			}
		}
		if (Adv->bFlash)
		{
			World->SpawnActor<AKamraFlashBulb>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		}
		if (USoundBase* Bed = Kit.Sound(*Adv->Ambience.ToString()))
		{
			B.Ambient(Bed, FVector::ZeroVector, 20000.0f, 100.0f, 0.35f, false);
		}
		UE_LOG(LogKamra, Display, TEXT("Adventure %d built: seals %d, code %s, lock %d, tokens %d, altar %d, candles %d, clues %d."), Adv->Room, Adv->Seals.Num(),
			State->Code.Num() ? *FString::Printf(TEXT("%d%d%d"), State->Code[0], State->Code[1], State->Code[2]) : TEXT("-"), Placed_Lock, Placed_Tokens, Placed_Altar, Placed_Candles, Placed_Clues);
		const bool bComplete = (!Seals.Contains(EKamraSealKind::Code) || (Placed_Lock && Placed_Clues > 0)) &&
			(!Seals.Contains(EKamraSealKind::Offering) || (Placed_Tokens == 3 && Placed_Altar)) && (!Seals.Contains(EKamraSealKind::Candles) || Placed_Candles == 4) &&
			(!Seals.Contains(EKamraSealKind::Signature) || Placed_Riddle >= FMath::Max(1, Adv->Riddle == EKamraRiddle::Decoys || Adv->Riddle == EKamraRiddle::Dig ? Adv->RightLabels.Num() : 1));
		if (!bComplete)
		{
			UE_LOG(LogKamra, Error, TEXT("Adventure %d: a seal could not be placed - the room would be unwinnable."), Adv->Room);
		}
	}

	// ---- Director: dread, heartbeat, flicker, knocks, deaths
	if (AKamraHorrorDirector* Director = World->SpawnActorDeferred<AKamraHorrorDirector>(AKamraHorrorDirector::StaticClass(), FTransform::Identity))
	{
		Director->Creature = Hunter;
		Director->FlickerLights.Append(Flicker);
		for (int32 Index = 0; Index < Layout.Cells.Num(); ++Index)
		{
			if (Index != Layout.Start)
			{
				Director->KnockLocations.Add(CellCentre(Layout.Cells[Index]) + FVector(0, 0, 150));
			}
		}
		for (const TCHAR* Knock : { TEXT("SFX_Knock_Distant_01"), TEXT("SFX_Knock_Distant_02"), TEXT("SFX_Knock_Distant_03") })
		{
			if (USoundBase* Sound = Kit.Sound(Knock)) { Director->KnockSounds.Add(Sound); }
		}
		Director->DreadBed = Kit.Sound(TEXT("SFX_Dread_Bed_Loop"));
		Director->ScareSting = Kit.Sound(TEXT("SFX_Scare_Sting_01"));
		Director->Heartbeat = Kit.Sound(TEXT("SFX_Heartbeat_Loop"));
		Director->HideBreath = Kit.Sound(TEXT("SFX_Player_Breath_Hide_Loop"));
		Director->FlickerSound = Kit.Sound(TEXT("SFX_Light_Flicker"));
		if (const FKamraStory::FRoomAdventure* Adventure = FKamraStory::FindRoomAdventure(Spec.Room))
		{
			Director->ArrivalTitle = Adventure->Title;
		}
		else if (UKamraRunSubsystem::Chapters().IsValidIndex(Spec.Chapter))
		{
			Director->ArrivalTitle = UKamraRunSubsystem::Chapters()[Spec.Chapter].Title;
		}
		else
		{
			Director->ArrivalTitle = FText::Format(LOCTEXT("RoomUnknown", "ROOM {0}"), FText::AsNumber(300 + (Spec.Seed % 60), &FNumberFormattingOptions::DefaultNoGrouping()));
		}
		Director->ArrivalSubtitle = Adv ? Adv->Owner : LOCTEXT("ExpSub", "The door you came through is gone. Find the key. Find the way back.");
		Director->FinishSpawning(FTransform::Identity);
	}

	// Ambience: per-room loops and a low drone over everything.
	B.Ambient(Kit.Sound(TEXT("SFX_Amb_Nightmare_Loop")) ? Kit.Sound(TEXT("SFX_Amb_Nightmare_Loop")) : Kit.Sound(TEXT("SFX_RoomTone_Corridor_Loop")), FVector::ZeroVector, 20000.0f, 100.0f, 0.5f, false);
	if (USoundBase* Enter = Kit.Sound(TEXT("SFX_Expedition_Enter")))
	{
		UGameplayStatics::PlaySound2D(this, Enter, 0.8f);
	}

	FTimerHandle Wake;
	GetWorldTimerManager().SetTimer(Wake, this, &AKamraExpedition::WakeCreatures, CreatureDelay, false);
}

void AKamraExpedition::WakeCreatures()
{
	for (AActor* Creature : Creatures)
	{
		if (AKamraStiltwalker* Hunter = Cast<AKamraStiltwalker>(Creature))
		{
			Hunter->Activate(Hunter->GetActorLocation() - FVector(0, 0, 120));
		}
		else if (AKamraHollowGuest* Hollow = Cast<AKamraHollowGuest>(Creature))
		{
			Hollow->bActive = true;
		}
		else if (AKamraChoir* Choir = Cast<AKamraChoir>(Creature))
		{
			Choir->bActive = true;
		}
		else if (AKamraDrowned* Drowned = Cast<AKamraDrowned>(Creature))
		{
			Drowned->bActive = true;
		}
	}
	AKamraHUD::ShowCaptionFor(this, LOCTEXT("SomethingMoves", "something in the rooms ahead has started to move"));
}

// ------------------------------------------------------------------ Exit

AKamraExpeditionExit::AKamraExpeditionExit()
{
	PrimaryActorTick.bCanEverTick = false;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(60.0f, 30.0f, 110.0f));
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

FText AKamraExpeditionExit::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return LOCTEXT("ExitPrompt", "Go back to the hotel");
}

void AKamraExpeditionExit::Interact_Implementation(AActor* Interactor)
{
	if (bUsed)
	{
		return;
	}
	bUsed = true;
	if (UseSound)
	{
		UGameplayStatics::PlaySound2D(this, UseSound);
	}
	UKamraInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UKamraInventoryComponent>() : nullptr;
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		if (Profile->SecureEvidence(Inventory) > 0)
		{
			AKamraHUD::ShowMessageFor(Interactor, LOCTEXT("ExitSecured", "You bring something back. The front desk will want to see it."), 3.0f);
		}
	}
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AKamraHUD* HUD = Cast<AKamraHUD>(PC->GetHUD()))
		{
			HUD->FadeTo(1.0f, 1.5f);
		}
	}
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (UKamraRunSubsystem* Run = GetGameInstance()->GetSubsystem<UKamraRunSubsystem>())
		{
			Run->ExpeditionSurvived();
		}
	}), 2.0f, false);
}

#undef LOCTEXT_NAMESPACE
