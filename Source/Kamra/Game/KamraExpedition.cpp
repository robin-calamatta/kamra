// KAMRA — procedural "nightmare expeditions": handcrafted room modules assembled from a seed, validated, then built.

#include "Game/KamraExpedition.h"

#include "AI/KamraCreatures.h"
#include "AI/KamraCreatures2.h"
#include "Game/KamraStory.h"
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
	const int32 Size = FMath::Clamp(InSpec.Size, 4, 20);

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
		L.Themes.Add(Index == 0 ? EKamraRoomTheme::Vestibule : Pool[R.RandRange(0, UE_ARRAY_COUNT(Pool) - 1)]);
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
		if (FParse::Value(FCommandLine::Get(), TEXT("KamraRoom="), Value)) { Spec.Room = Value; } // a guest room's adventure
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
			FloorMat = TEXT("MI_Snow");     // dry-stone rows, snow underfoot, night overhead
			WallMat = TEXT("MI_Stone_Grey");
		}
		else if (bWard && Theme != EKamraRoomTheme::Flooded)
		{
			FloorMat = TEXT("MI_Plastic_Ivory"); // linoleum, institutional paint
			WallMat = Theme == EKamraRoomTheme::Bathroom ? TEXT("MI_Paint_Teal") : TEXT("MI_Paint_Cream");
		}
		B.FloorAndCeiling(FVector2D(C.X - Half, C.Y - Half), FVector2D(C.X + Half, C.Y + Half), RoomHeight, Kit.Mat(FloorMat),
			Kit.Mat(bLabyrinth ? TEXT("MI_Glass_Night") : TEXT("MI_Plaster_Cream")));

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
			const FKamraRuntimeBuilder::FGap Gap = bDoor ? FKamraRuntimeBuilder::FGap{ 0.0f, 110.0f, 226.0f } : FKamraRuntimeBuilder::FGap{ 0.0f, 220.0f, 260.0f };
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
		B.Wall(false, C.Y - Half + T, C.X - Half, C.X + Half, RoomHeight, GapS, Walls);
		B.Wall(false, C.Y + Half - T, C.X - Half, C.X + Half, RoomHeight, GapN, Walls);
		B.Wall(true, C.X - Half + T, C.Y - Half, C.Y + Half, RoomHeight, GapW, Walls);
		B.Wall(true, C.X + Half - T, C.Y - Half, C.Y + Half, RoomHeight, GapE, Walls);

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
			APointLight* Light = B.Light(C + FVector(0, 0, RoomHeight - 40.0f), Theme == EKamraRoomTheme::Boiler ? 14.0f : 16.0f, Theme == EKamraRoomTheme::Bathroom ? Cold : Tungsten, 700.0f);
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
			PropOr(TEXT("SM_Mirror_Wall"), C + FVector(-Face, 200, 120), 0.0f, false, FVector(5, 60, 80), TEXT("MI_Brass"));
			// Your reflection, which does not always keep up with you.
			if (AKamraInteractProp* Mirror = World->SpawnActor<AKamraInteractProp>(C + FVector(-Face + 20.0f, 200, 160), FRotator::ZeroRotator))
			{
				Mirror->Volume->SetBoxExtent(FVector(15, 40, 45));
				Mirror->Prompt = LOCTEXT("LookMirror", "Look in the mirror");
				Mirror->NoiseRadius = 0.0f;
				const int32 StoryStage = FKamraStory::Stage(World);
				if (StoryStage <= 0)
				{
					Mirror->Lines = { LOCTEXT("Mirror0a", "You look tired. Older than you remember being."), LOCTEXT("Mirror0b", "Just you, and the bathroom behind you, and the light buzzing.") };
				}
				else if (StoryStage <= 2)
				{
					Mirror->Lines = { LOCTEXT("Mirror1a", "You stop. Your reflection finishes buttoning its coat a moment after you have stopped."),
						LOCTEXT("Mirror1b", "Behind your reflection, the door is open. Behind you, it is closed.") };
				}
				else
				{
					Mirror->Lines = { LOCTEXT("Mirror3a", "For a moment, the reflection is wearing a hospital gown, and it is smiling. You are not."),
						LOCTEXT("Mirror3b", "In the mirror, someone very tall is standing behind you in a bell captain's cap. You do not turn round.") };
				}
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
			PropOr(TEXT("SM_DiningTable_Long"), C + FVector(0, 120, 0), 0.0f, true, FVector(300, 110, 76), TEXT("MI_Linen_Ivory"));
			for (const float X : { -100.0f, 0.0f, 100.0f })
			{
				PropOr(TEXT("SM_DiningChair"), C + FVector(X, 30, 0), 90.0f, true, FVector(45, 45, 100), TEXT("MI_Wood_Walnut"));
			}
			break;
		case EKamraRoomTheme::Flooded:
		{
			// Dark water to the shins, things floating, dripping pipes. Wading is slow and loud.
			UMaterialInterface* Water = Kit.Mat(TEXT("MI_Water_Dark")) ? Kit.Mat(TEXT("MI_Water_Dark")) : Kit.Mat(TEXT("MI_Glass_Night"));
			if (AStaticMeshActor* Surface = B.Box(C + FVector(0, 0, 34), FVector(CellSize - 40.0f, CellSize - 40.0f, 2.0f), Water))
			{
				Surface->SetActorEnableCollision(false);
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
	B.Pickup(Kit.Mesh(TEXT("SM_KeyRingLarge")) ? Kit.Mesh(TEXT("SM_KeyRingLarge")) : Kit.Mesh(TEXT("SM_RoomKey")), FloorSpot(Layout.KeyRoom), R.FRandRange(0, 360),
		KamraTags::Item_Key_Expedition, LOCTEXT("ExpKey", "A key with no number"), LOCTEXT("ExpKeyText", "Heavy, warm. It fits a lock that is new."), false);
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
			LOCTEXT("BottleText", "Throw it (Q / RB). The crash will draw attention somewhere else."), false, true, Bottle ? FVector::OneVector : FVector(0.07f, 0.07f, 0.26f));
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
		Director->ArrivalSubtitle = LOCTEXT("ExpSub", "The door you came through is gone. Find the key. Find the way back.");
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
