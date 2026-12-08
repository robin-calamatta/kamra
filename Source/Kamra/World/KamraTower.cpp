// KAMRA — the guest tower (four real storeys) and the Memory Walk (the hedge maze). See KamraTower.h.

#include "World/KamraTower.h"
#include "Kamra.h"
#include "AI/KamraStiltwalker.h"
#include "AI/KamraWaypointGraph.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/KamraStory.h"
#include "Gameplay/KamraEventActors.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Gameplay/KamraLiftCar.h"
#include "Gameplay/KamraNightmareFX.h"
#include "Gameplay/KamraStoryActors.h"
#include "Interaction/KamraDoor.h"
#include "UObject/UnrealType.h"
#include "World/KamraRuntimeBuilder.h"

#define LOCTEXT_NAMESPACE "KamraTower"

namespace KamraTowerLocal
{
	using namespace KamraTower;
	constexpr float WallT = FKamraRuntimeBuilder::WallThickness;
	constexpr float StoneT = 24.0f;
	constexpr float WinW = 120.0f, WinSill = 95.0f, WinHead = 245.0f;
	const FLinearColor Tungsten(1.0f, 0.62f, 0.32f);
	const FLinearColor Moon(0.5f, 0.62f, 1.0f);

	// The third floor as the slice and the wings build it (at ground level): the corridor and rooms 310-312 (and the
	// impossible room behind 312), and the long guest corridor with its rooms, the suite, the linen room and the lift.
	const FBox2D ThirdA(FVector2D(-1300.0f, 502.0f), FVector2D(575.0f, 2500.0f));
	const FBox2D ThirdB(FVector2D(-1300.0f, 1850.0f), FVector2D(4400.0f, 3700.0f));
	bool InThird(const FVector& P) { const FVector2D Q(P); return P.Z > -80.0f && P.Z < 700.0f && (ThirdA.IsInside(Q) || ThirdB.IsInside(Q)); }

	// The lift shaft at the east end of the cross corridor (the third-floor car is already there).
	const FVector2D LiftAt(4000.0f, 2650.0f);
	const FVector2D StairAt(3870.0f, 2500.0f); // the stair door, in the cross corridor's south wall

	/**
	 * Moves the selected actors up by DZ (only actors that are not attached to another: the rest go with them), and every
	 * position stored on a KAMRA actor that is in the region and was not moved with its actor (exit points, knock spots,
	 * homes, the creature's waypoints).
	 */
	void Raise(UWorld* World, TFunctionRef<bool(AActor*)> Select, float DZ, TFunctionRef<bool(const FVector&)> InRegion, bool bStoredOnSelectedOnly)
	{
		TArray<AActor*> Movers;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* A = *It;
			if (!A->GetRootComponent() || A->GetAttachParentActor() || A->IsA<AWorldSettings>()) { continue; }
			if (Select(A)) { Movers.Add(A); }
		}
		const TSet<AActor*> Moved(Movers);
		for (AActor* A : Movers)
		{
			A->SetActorLocation(A->GetActorLocation() + FVector(0, 0, DZ), false, nullptr, ETeleportType::TeleportPhysics);
		}
		int32 Stored = 0;
		const UScriptStruct* VecStruct = TBaseStructure<FVector>::Get();
		const FName BoxName(TEXT("Box")); // FBox has no TBaseStructure: match the reflected struct by name
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* A = *It;
			if (bStoredOnSelectedOnly && !Moved.Contains(A)) { continue; }
			for (TFieldIterator<FProperty> P(A->GetClass()); P; ++P)
			{
				const UClass* Owner = P->GetOwnerClass();
				if (!Owner || !Owner->GetName().StartsWith(TEXT("Kamra"))) { continue; }
				auto Fix = [&](FVector& V, const TCHAR* What)
				{
					if (InRegion(V)) { V.Z += DZ; ++Stored; UE_LOG(LogKamra, Verbose, TEXT("Tower: %s.%s%s raised"), *A->GetName(), *P->GetName(), What); }
				};
				if (const FStructProperty* SP = CastField<FStructProperty>(*P))
				{
					void* Ptr = SP->ContainerPtrToValuePtr<void>(A);
					if (SP->Struct == VecStruct) { Fix(*static_cast<FVector*>(Ptr), TEXT("")); }
					else if (SP->Struct->GetFName() == BoxName)
					{
						FBox& Box = *static_cast<FBox*>(Ptr);
						if (Box.IsValid && InRegion(Box.GetCenter())) { Box.Min.Z += DZ; Box.Max.Z += DZ; ++Stored; }
					}
					else if (SP->Struct == FKamraWaypointGraph::StaticStruct())
					{
						for (FKamraWaypoint& Point : static_cast<FKamraWaypointGraph*>(Ptr)->Points) { Fix(Point.Location, TEXT(" (waypoint)")); }
					}
				}
				else if (const FArrayProperty* AP = CastField<FArrayProperty>(*P))
				{
					const FStructProperty* Inner = CastField<FStructProperty>(AP->Inner);
					if (Inner && Inner->Struct == VecStruct)
					{
						FScriptArrayHelper Helper(AP, AP->ContainerPtrToValuePtr<void>(A));
						for (int32 Index = 0; Index < Helper.Num(); ++Index) { Fix(*reinterpret_cast<FVector*>(Helper.GetRawPtr(Index)), TEXT("[]")); }
					}
				}
			}
		}
		UE_LOG(LogKamra, Display, TEXT("Tower: raised %d actors and %d stored positions by %.0f cm."), Movers.Num(), Stored, DZ);
	}

	/** Every actor in the world now (to tell what a floor's build added). */
	TSet<AActor*> Snapshot(UWorld* World)
	{
		TSet<AActor*> Out;
		for (TActorIterator<AActor> It(World); It; ++It) { Out.Add(*It); }
		return Out;
	}

	struct FCtx
	{
		const FKamraRuntimeBuilder& B;
		const FKamraRuntimeKit& K;
		FRandomStream R;
		int32 Storey = 0;
		FKamraWaypointGraph* Graph = nullptr;
		FCtx(const FKamraRuntimeBuilder& InB, int32 Seed) : B(InB), K(*InB.Kit), R(Seed) {}
		UMaterialInterface* M(const TCHAR* Name, const TCHAR* Fallback = TEXT("MI_Plaster_Cream")) const { UMaterialInterface* Mat = K.Mat(Name); return Mat ? Mat : K.Mat(Fallback); }
		AStaticMeshActor* Prop(const TCHAR* Mesh, const FVector& At, float Facing, bool bCentred = false, const FVector& Scale = FVector::OneVector) const
		{
			return B.Prop(K.Mesh(Mesh), At, Facing, bCentred, Scale);
		}
		void Label(const FVector& At, float Yaw, const FString& Text, float Size, const FColor& Color = FColor(200, 170, 110)) const
		{
			if (ATextRenderActor* T = B.World->SpawnActor<ATextRenderActor>(At, FRotator(0, Yaw, 0)))
			{
				T->GetTextRender()->SetText(FText::FromString(Text));
				T->GetTextRender()->SetWorldSize(Size);
				T->GetTextRender()->SetHorizontalAlignment(EHTA_Center);
				T->GetTextRender()->SetVerticalAlignment(EVRTA_TextCenter);
				T->GetTextRender()->SetTextRenderColor(Color);
			}
		}
		int32 Node(const FVector2D& P, const TCHAR* Area) const { return Graph ? Graph->Add(FVector(P.X, P.Y, Storey * StoreyH), Area) : INDEX_NONE; }
		void Link(int32 A, int32 Bn) const { if (Graph && A != INDEX_NONE && Bn != INDEX_NONE) { Graph->Link(A, Bn); } }
	};

	/**
	 * A run of outside wall (at local Z 0: the floor being built), from A to Bv along the line Fixed. Inside: the room's
	 * wall; outside it, stone cladding the full storey high; windows cut through both, glazed, framed, with a sill.
	 * OutSign: which way is outside (+1: +X for a wall along Y, +Y for a wall along X).
	 */
	void OuterWall(const FCtx& C, bool bAlongY, float Fixed, float A, float Bv, float OutSign, const TArray<float>& Windows, UMaterialInterface* Inner)
	{
		UMaterialInterface* Stone = C.M(TEXT("MI_Stone_Grey"));
		UMaterialInterface* Glass = C.M(TEXT("MI_Glass_Night"));
		UMaterialInterface* Frame = C.M(TEXT("MI_Paint_Cream"));
		UMaterialInterface* Curtain = C.M(TEXT("MI_Velvet_Burgundy"));
		const float StoneLine = Fixed + OutSign * (WallT * 0.5f + StoneT * 0.5f);
		auto Piece = [&](float Line, float Thick, float From, float To, float Z0, float Z1, UMaterialInterface* Mat)
		{
			if (To - From < 1.0f || Z1 - Z0 < 1.0f) { return; }
			const float Mid = (From + To) * 0.5f, ZM = (Z0 + Z1) * 0.5f;
			C.B.Box(bAlongY ? FVector(Line, Mid, ZM) : FVector(Mid, Line, ZM), bAlongY ? FVector(Thick, To - From, Z1 - Z0) : FVector(To - From, Thick, Z1 - Z0), Mat);
		};
		auto At = [&](float Line, float Along, float Z) { return bAlongY ? FVector(Line, Along, Z) : FVector(Along, Line, Z); };
		TArray<float> Sorted = Windows;
		Sorted.Sort();
		float Cursor = A;
		for (const float W : Sorted)
		{
			const float L = W - WinW * 0.5f, Rr = W + WinW * 0.5f;
			if (L < A + 10.0f || Rr > Bv - 10.0f) { continue; }
			// inside wall, cladding: solid up to the window, then under and over it
			Piece(Fixed, WallT, Cursor, L, 0.0f, RoomH, Inner);
			Piece(Fixed, WallT, L, Rr, 0.0f, WinSill, Inner);
			Piece(Fixed, WallT, L, Rr, WinHead, RoomH, Inner);
			Piece(StoneLine, StoneT, Cursor, L, -20.0f, StoreyH - 20.0f, Stone);
			Piece(StoneLine, StoneT, L, Rr, -20.0f, WinSill, Stone);
			Piece(StoneLine, StoneT, L, Rr, WinHead, StoreyH - 20.0f, Stone);
			// the glass (real glass: you see out, and they see in), its frame, the sill, curtains half drawn
			const float GlassLine = Fixed + OutSign * (WallT * 0.5f + 6.0f);
			C.B.Box(At(GlassLine, W, (WinSill + WinHead) * 0.5f), bAlongY ? FVector(2.0f, WinW, WinHead - WinSill) : FVector(WinW, 2.0f, WinHead - WinSill), Glass);
			const float FrameLine = Fixed + OutSign * (WallT * 0.5f + 5.0f);
			C.B.Box(At(FrameLine, W, (WinSill + WinHead) * 0.5f), bAlongY ? FVector(6.0f, 4.0f, WinHead - WinSill) : FVector(4.0f, 6.0f, WinHead - WinSill), Frame);          // mullion
			C.B.Box(At(FrameLine, W, (WinSill + WinHead) * 0.5f + 20.0f), bAlongY ? FVector(6.0f, WinW, 4.0f) : FVector(WinW, 6.0f, 4.0f), Frame);                           // transom
			C.B.Box(At(Fixed - OutSign * (WallT * 0.5f + 6.0f), W, WinSill + 2.0f), bAlongY ? FVector(14.0f, WinW + 20.0f, 4.0f) : FVector(WinW + 20.0f, 14.0f, 4.0f), C.M(TEXT("MI_Wood_Walnut"))); // sill inside
			C.B.Box(At(StoneLine + OutSign * 8.0f, W, WinSill - 6.0f), bAlongY ? FVector(16.0f, WinW + 30.0f, 10.0f) : FVector(WinW + 30.0f, 16.0f, 10.0f), Stone);        // sill outside
			if (C.R.FRand() < 0.75f)
			{
				for (const float Side : { -1.0f, 1.0f })
				{
					const float Open = C.R.FRandRange(20.0f, 45.0f);
					C.B.Box(At(Fixed - OutSign * (WallT * 0.5f + 8.0f), W + Side * (WinW * 0.5f + 10.0f - Open * 0.5f), (WinHead + 20.0f) * 0.5f), bAlongY ? FVector(5.0f, Open, WinHead + 20.0f) : FVector(Open, 5.0f, WinHead + 20.0f), Curtain);
				}
			}
			Cursor = Rr;
		}
		Piece(Fixed, WallT, Cursor, Bv, 0.0f, RoomH, Inner);
		Piece(StoneLine, StoneT, Cursor - (Cursor == A ? StoneT : 0.0f), Bv + StoneT, -20.0f, StoreyH - 20.0f, Stone);
		// baseboard inside
		Piece(Fixed - OutSign * 2.0f, WallT + 4.0f, A, Bv, 0.0f, 15.0f, C.M(TEXT("MI_Wood_WalnutDark")));
	}

	/** A guest room / ground-floor room: where its door is, which way is in, its back wall. */
	struct FSlot
	{
		FVector2D Min, Max;
		bool bDoorWallAlongY = false;
		float DoorFixed = 0.0f, DoorAlong = 0.0f;
		FVector2D In;        // from the door into the room
		FVector2D Back;      // the middle of the wall opposite the door (just inside it)
		float BackFacing = 0.0f;  // facing into the room from that wall
		FVector2D Centre() const { return (Min + Max) * 0.5f; }
		FVector2D DoorPoint() const { return bDoorWallAlongY ? FVector2D(DoorFixed, DoorAlong) : FVector2D(DoorAlong, DoorFixed); }
		/** A point against a side wall (Side -1/+1), Depth from the back wall, and the facing into the room from it. */
		FVector2D SidePoint(float Side, float Depth, float& Facing) const
		{
			const FVector2D Across(-In.Y, In.X); // perpendicular to In
			const float HalfW = FMath::Abs(bDoorWallAlongY ? (Max.Y - Min.Y) : (Max.X - Min.X)) * 0.5f;
			const FVector2D P = Back - In * Depth + Across * Side * (HalfW - 32.0f); // clear of the side wall
			const FVector2D Face = -Across * Side;
			Facing = FMath::RadiansToDegrees(FMath::Atan2(Face.Y, Face.X));
			return P;
		}
	};

	TArray<FSlot> GuestSlots(TArray<FString>* Rows = nullptr)
	{
		TArray<FSlot> Out;
		for (int32 I = 0; I < 5; ++I)  // the spine, west
		{
			FSlot S; S.Min = FVector2D(-550, 500 + 400 * I); S.Max = FVector2D(-150, 900 + 400 * I);
			S.bDoorWallAlongY = true; S.DoorFixed = -150; S.DoorAlong = 700 + 400 * I; S.In = FVector2D(-1, 0); S.Back = FVector2D(-540, S.DoorAlong); S.BackFacing = 0.0f;
			Out.Add(S); if (Rows) { Rows->Add(TEXT("W")); }
		}
		for (int32 I = 0; I < 5; ++I)  // the spine, east
		{
			FSlot S; S.Min = FVector2D(150, 500 + 400 * I); S.Max = FVector2D(550, 900 + 400 * I);
			S.bDoorWallAlongY = true; S.DoorFixed = 150; S.DoorAlong = 700 + 400 * I; S.In = FVector2D(1, 0); S.Back = FVector2D(540, S.DoorAlong); S.BackFacing = 180.0f;
			Out.Add(S); if (Rows) { Rows->Add(TEXT("E")); }
		}
		for (int32 I = 0; I < 8; ++I)  // the cross corridor, south
		{
			FSlot S; S.Min = FVector2D(550 + 400 * I, 2100); S.Max = FVector2D(950 + 400 * I, 2500);
			S.bDoorWallAlongY = false; S.DoorFixed = 2500; S.DoorAlong = 750 + 400 * I; S.In = FVector2D(0, -1); S.Back = FVector2D(S.DoorAlong, 2110); S.BackFacing = 90.0f;
			Out.Add(S); if (Rows) { Rows->Add(TEXT("S")); }
		}
		for (int32 I = 0; I < 10; ++I) // the cross corridor, north: suites, twice as deep
		{
			FSlot S; S.Min = FVector2D(-150 + 415 * I, 2800); S.Max = FVector2D(265 + 415 * I, 3600);
			S.bDoorWallAlongY = false; S.DoorFixed = 2800; S.DoorAlong = -150 + 415 * (I + 0.5f); S.In = FVector2D(0, 1); S.Back = FVector2D(S.DoorAlong, 3590); S.BackFacing = -90.0f;
			Out.Add(S); if (Rows) { Rows->Add(TEXT("N")); }
		}
		return Out;
	}

	/** Room numbers on a guest floor (the third floor keeps its own). */
	int32 RoomNumber(int32 Storey, int32 Index) { return Storey * 100 + Index + 1; }

	void GuestRoomDressing(FCtx& C, const FSlot& S, int32 Number)
	{
		const bool bSuite = FMath::Abs(S.Max.Y - S.Min.Y) > 500.0f;
		// The bed, head to the back wall; under it, room for one.
		C.B.BedHide(FVector(S.Back.X, S.Back.Y, 0), S.BackFacing, !bSuite && C.R.FRand() < 0.4f);
		const FVector2D Across(-S.In.Y, S.In.X);
		C.Prop(TEXT("SM_Nightstand"), FVector(S.Back.X + Across.X * 125.0f, S.Back.Y + Across.Y * 125.0f, 0), S.BackFacing);
		float Facing = 0.0f;
		float WardrobeSide = 0.0f;
		if (C.R.FRand() < 0.7f)
		{
			WardrobeSide = C.R.FRand() < 0.5f ? -1.0f : 1.0f;
			const FVector2D W = S.SidePoint(WardrobeSide, 250.0f, Facing);
			C.B.WardrobeHide(FVector(W.X, W.Y, 0), Facing);
		}
		// The chair takes the other wall from the wardrobe (they used to share a wall 50 cm apart and overlap).
		// Suites keep it on +1: their desk is on -1 and the wardrobe is far enough along.
		const float ChairSide = (!bSuite && WardrobeSide > 0.0f) ? -1.0f : 1.0f;
		const FVector2D Chair = S.SidePoint(ChairSide, bSuite ? 520.0f : 300.0f, Facing);
		C.Prop(C.R.FRand() < 0.5f ? TEXT("SM_Armchair") : TEXT("SM_ReadingChair_Wingback"), FVector(Chair.X, Chair.Y, 0), Facing);
		if (bSuite)
		{
			const FVector2D Desk = S.SidePoint(-1.0f, 480.0f, Facing);
			C.Prop(TEXT("SM_Desk_Writing"), FVector(Desk.X, Desk.Y, 0), Facing);
			C.Prop(TEXT("SM_Lamp_Floor"), FVector(Chair.X + S.In.X * 60.0f, Chair.Y + S.In.Y * 60.0f, 0), Facing);
		}
		if (C.R.FRand() < 0.35f)
		{
			// At the foot of the bed, clear of it and of the door's swing (the room centre is inside the bed).
			const FVector2D Case = S.Back - S.In * (bSuite ? 330.0f : 250.0f) + Across * C.R.FRandRange(-60.0f, 60.0f);
			C.Prop(TEXT("SM_Suitcase_Old"), FVector(Case.X, Case.Y, 0), C.R.FRandRange(0.0f, 360.0f), true);
		}
		if (C.R.FRand() < 0.5f) { C.Prop(TEXT("SM_Rug_Oval"), FVector(S.Centre().X, S.Centre().Y, 0.5f), S.BackFacing, true); }
		// A picture over the bed.
		C.Prop(TEXT("SM_PictureFrame"), FVector(S.Back.X - S.In.X * 2.0f, S.Back.Y - S.In.Y * 2.0f, 150.0f), S.BackFacing);
	}

	/** Something wrong in one room in three: someone standing in it, the wall bleeding, words, a note in the drawer. */
	void GuestRoomEvent(FCtx& C, const FSlot& S, AKamraDoor* Door, const TArray<FName>& Strays)
	{
		const float Roll = C.R.FRand();
		const FVector2D Across(-S.In.Y, S.In.X);
		if (Roll < 0.14f && Door)
		{
			Door->bLocked = true;
			static const TCHAR* Signs[] = {
				TEXT("A card on the handle: DO NOT DISTURB. Inside, someone is breathing very slowly, right on the other side of the door."),
				TEXT("Locked. A key turns in it from the inside, and then turns back."),
				TEXT("Locked. Someone has pushed a towel along the gap under the door. It is wet, and it is not water."),
				TEXT("Locked. The handle is warm, as if somebody has been holding it from the other side for a long time.") };
			Door->LockedMessage = FText::FromString(Signs[C.R.RandRange(0, UE_ARRAY_COUNT(Signs) - 1)]);
			return;
		}
		if (Roll < 0.30f)
		{
			// Someone standing in the corner, facing the wall.
			static const TCHAR* Bodies[] = { TEXT("SM_HollowGuest_A"), TEXT("SM_HollowGuest_B"), TEXT("SM_Waitress"), TEXT("SM_Bellman"), TEXT("SM_BathGhost") };
			if (UStaticMesh* Body = C.K.Mesh(Bodies[C.R.RandRange(0, UE_ARRAY_COUNT(Bodies) - 1)]))
			{
				float Facing = 0.0f;
				const FVector2D P = S.SidePoint(C.R.FRand() < 0.5f ? -1.0f : 1.0f, 60.0f, Facing) + Across * 0.0f;
				if (AKamraWatcher* W = C.B.World->SpawnActor<AKamraWatcher>(FVector(P.X, P.Y, 0) + FVector(S.In.X, S.In.Y, 0) * 40.0f, FRotator(0, Facing + 180.0f, 0)))
				{
					W->MeshYaw = -90.0f;
					W->SetMesh(Body, nullptr);
					W->Home = FBox(FVector(S.Min.X + 120.0f, S.Min.Y + 120.0f, 0), FVector(S.Max.X - 120.0f, S.Max.Y - 120.0f, 0));
				}
			}
			return;
		}
		if (Roll < 0.40f)
		{
			// The back wall bleeds.
			const FRotator Rot(0, S.BackFacing, 0);
			FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			C.B.World->SpawnActor<AKamraBleedingWall>(FVector(S.Back.X, S.Back.Y, 0) + Rot.Vector() * 0.5f + FVector(Across.X, Across.Y, 0) * 120.0f, Rot, P);
			return;
		}
		if (Roll < 0.52f)
		{
			static const TCHAR* Words[] = { TEXT("CHECK OUT"), TEXT("SHE IS STILL\nCHANGING"), TEXT("NOT THIS ROOM"), TEXT("WHO LET YOU IN"), TEXT("STAY"), TEXT("14 . 12"), TEXT("DANNY") };
			float Facing = 0.0f;
			const FVector2D P = S.SidePoint(-1.0f, 180.0f, Facing);
			if (AKamraBloodWriting* W = C.B.World->SpawnActor<AKamraBloodWriting>(FVector(P.X, P.Y, 165.0f), FRotator(0, Facing, 0)))
			{
				W->SetWords(FText::FromString(Words[C.R.RandRange(0, UE_ARRAY_COUNT(Words) - 1)]), 14.0f);
			}
			return;
		}
		if (Roll < 0.66f && Strays.Num() > 0)
		{
			// One of the stray papers, put away in the furniture.
			const FVector2D P = S.Centre();
			if (AKamraDocumentPickup* Doc = C.B.World->SpawnActor<AKamraDocumentPickup>(FVector(P.X, P.Y, 12.0f), FRotator::ZeroRotator))
			{
				Doc->DocumentId = Strays[C.R.RandRange(0, Strays.Num() - 1)];
			}
		}
	}

	/** Partition walls between neighbouring rooms in a row, and the row's two end walls. */
	void Partitions(const FCtx& C, const TArray<FSlot>& Row, UMaterialInterface* Mat, bool bSkipFirst, bool bSkipLast)
	{
		for (int32 I = 0; I <= Row.Num(); ++I)
		{
			if ((I == 0 && bSkipFirst) || (I == Row.Num() && bSkipLast)) { continue; }
			const FSlot& S = Row[FMath::Min(I, Row.Num() - 1)];
			if (S.bDoorWallAlongY) // rooms stacked along Y: partitions run along X at the room's Min.Y (or the last Max.Y)
			{
				const float Y = I < Row.Num() ? S.Min.Y : S.Max.Y;
				C.B.Wall(false, Y, S.Min.X, S.Max.X, RoomH, {}, Mat);
			}
			else
			{
				const float X = I < Row.Num() ? S.Min.X : S.Max.X;
				C.B.Wall(true, X, S.Min.Y, S.Max.Y, RoomH, {}, Mat);
			}
		}
	}

	struct FGroundRoom { const TCHAR* Name; int32 Theme; };

	/** The ground floor's rooms, by theme. */
	void GroundRoomDressing(FCtx& C, const FSlot& S, int32 Theme)
	{
		float F = 0.0f;
		const FVector2D Across(-S.In.Y, S.In.X);
		const FVector2D Ctr = S.Centre();
		auto Side = [&](float SideSign, float Depth) { const FVector2D P = S.SidePoint(SideSign, Depth, F); return FVector(P.X, P.Y, 0); };
		auto BackAt = [&](float Offset) { return FVector(S.Back.X + Across.X * Offset, S.Back.Y + Across.Y * Offset, 0); };
		switch (Theme)
		{
		case 0: // cloakroom: coats on stands that are almost people, cases nobody claimed
			for (int32 I = 0; I < 4; ++I) { C.Prop(TEXT("SM_Mannequin_Stand"), FVector(Ctr.X, Ctr.Y, 0) + FVector(Across.X, Across.Y, 0) * (-120.0f + I * 80.0f) + FVector(S.In.X, S.In.Y, 0) * 60.0f, S.BackFacing + 180.0f, true); }
			C.Prop(TEXT("SM_LinenShelf"), BackAt(0.0f), S.BackFacing);
			C.Prop(TEXT("SM_Suitcase_Old"), BackAt(130.0f), S.BackFacing + 30.0f, true);
			break;
		case 1: // telephone room: a booth, the receiver off the hook
			C.Prop(TEXT("SM_SideTable_Round"), BackAt(0.0f) + FVector(S.In.X, S.In.Y, 0) * 70.0f, 0.0f, true);
			C.Prop(TEXT("SM_RotaryPhone"), BackAt(0.0f) + FVector(S.In.X, S.In.Y, 0) * 70.0f + FVector(0, 0, 66.0f), S.BackFacing, true);
			C.Prop(TEXT("SM_Chair_Desk"), FVector(Ctr.X, Ctr.Y, 0), S.BackFacing + 180.0f, true);
			break;
		case 2: // barber: chairs facing mirrors, a basin
			C.Prop(TEXT("SM_Mirror_Wall"), BackAt(-90.0f) + FVector(0, 0, 110.0f), S.BackFacing);
			C.Prop(TEXT("SM_Mirror_Wall"), BackAt(90.0f) + FVector(0, 0, 110.0f), S.BackFacing);
			C.Prop(TEXT("SM_Chair_Desk"), BackAt(-90.0f) + FVector(S.In.X, S.In.Y, 0) * 90.0f, S.BackFacing + 180.0f, true);
			C.Prop(TEXT("SM_Chair_Desk"), BackAt(90.0f) + FVector(S.In.X, S.In.Y, 0) * 90.0f, S.BackFacing + 180.0f, true);
			C.Prop(TEXT("SM_Sink_Pedestal"), Side(1.0f, 200.0f), F);
			C.Prop(TEXT("SM_Locker_Staff"), Side(-1.0f, 220.0f), F);
			break;
		case 3: // chapel: pews towards an empty altar, a single candle-light
			for (int32 Row = 0; Row < 3; ++Row)
			{
				for (const float SideSign : { -1.0f, 1.0f })
				{
					C.Prop(TEXT("SM_Bench_Iron"), FVector(Ctr.X, Ctr.Y, 0) + FVector(Across.X, Across.Y, 0) * SideSign * 85.0f + FVector(S.In.X, S.In.Y, 0) * (-40.0f + Row * 70.0f), S.BackFacing + 180.0f, true);
				}
			}
			C.B.Box(BackAt(0.0f) + FVector(S.In.X, S.In.Y, 0) * 30.0f + FVector(0, 0, 45.0f), S.bDoorWallAlongY ? FVector(60, 160, 90) : FVector(160, 60, 90), C.M(TEXT("MI_Linen_Ivory")));
			C.B.Light(BackAt(0.0f) + FVector(S.In.X, S.In.Y, 0) * 30.0f + FVector(0, 0, 120.0f), 3.0f, FLinearColor(1.0f, 0.5f, 0.2f), 300.0f);
			break;
		case 4: // linen store
			C.Prop(TEXT("SM_LinenShelf"), BackAt(-80.0f), S.BackFacing);
			C.Prop(TEXT("SM_LinenShelf"), BackAt(80.0f), S.BackFacing);
			C.Prop(TEXT("SM_LinenCart"), FVector(Ctr.X, Ctr.Y, 0), C.R.FRandRange(0, 360), true);
			break;
		case 5: // writing room
			C.Prop(TEXT("SM_Desk_Writing"), Side(-1.0f, 150.0f), F);
			C.Prop(TEXT("SM_Bookshelf_Tall"), BackAt(0.0f), S.BackFacing);
			C.Prop(TEXT("SM_ReadingChair_Wingback"), Side(1.0f, 200.0f), F);
			break;
		case 6: // sitting room
			C.Prop(TEXT("SM_Armchair"), Side(-1.0f, 160.0f), F);
			C.Prop(TEXT("SM_Armchair"), Side(1.0f, 160.0f), F);
			C.Prop(TEXT("SM_SideTable_Round"), FVector(Ctr.X, Ctr.Y, 0), 0.0f, true);
			C.Prop(TEXT("SM_Lamp_Floor"), BackAt(140.0f), S.BackFacing);
			break;
		case 7: // card room
			{
				const FVector T = FVector(Ctr.X, Ctr.Y, 0) + FVector(S.In.X, S.In.Y, 0) * 50.0f; // back from the door
				C.Prop(TEXT("SM_CardTable"), T, 0.0f, true);
				for (int32 I = 0; I < 4; ++I)
				{
					const float A = I * 90.0f;
					C.Prop(TEXT("SM_DiningChair"), T + FRotator(0, A, 0).Vector() * 70.0f, A + 180.0f, true);
				}
			}
			break;
		case 8: // children's playroom: the toys are all facing the door
			C.Prop(TEXT("SM_ToyShelf"), BackAt(0.0f), S.BackFacing);
			C.Prop(TEXT("SM_Crib"), Side(1.0f, 120.0f), F);
			C.Prop(TEXT("SM_Toy_Block"), FVector(Ctr.X, Ctr.Y, 0), 20.0f, true);
			C.Prop(TEXT("SM_Toy_MusicBox"), FVector(Ctr.X + 30.0f, Ctr.Y - 25.0f, 0), 200.0f, true);
			C.Prop(TEXT("SM_Toy_SpinningTop"), FVector(Ctr.X - 40.0f, Ctr.Y + 30.0f, 0), 0.0f, true);
			break;
		case 9: // music room
			C.Prop(TEXT("SM_PianoUpright"), BackAt(0.0f), S.BackFacing);
			C.Prop(TEXT("SM_BallroomChair"), FVector(Ctr.X, Ctr.Y, 0), S.BackFacing + 180.0f, true);
			break;
		case 10: // staff dining
			C.Prop(TEXT("SM_DiningTable_Long"), FVector(Ctr.X, Ctr.Y, 0) + FVector(S.In.X, S.In.Y, 0) * 60.0f, S.BackFacing + 90.0f, true, FVector(0.6f, 0.7f, 1.0f));
			break;
		case 11: // housekeeping
			C.Prop(TEXT("SM_WashingMachine_Industrial"), BackAt(-80.0f), S.BackFacing);
			C.Prop(TEXT("SM_Ironing_Press"), Side(1.0f, 200.0f), F);
			C.Prop(TEXT("SM_LinenCart"), FVector(Ctr.X, Ctr.Y, 0), 30.0f, true);
			break;
		case 12: // the luggage room: everyone's cases, still labelled
			for (int32 I = 0; I < 7; ++I) { C.Prop(TEXT("SM_Suitcase_Old"), FVector(Ctr.X + C.R.FRandRange(-130, 130), Ctr.Y + C.R.FRandRange(-130, 130), 0), C.R.FRandRange(0, 360), true); }
			C.Prop(TEXT("SM_LuggageCart"), Side(-1.0f, 160.0f), F);
			break;
		case 13: // infirmary
			C.B.BedHide(Side(-1.0f, 110.0f), F, true);
			C.Prop(TEXT("SM_FilingCabinet"), BackAt(120.0f), S.BackFacing);
			C.Prop(TEXT("SM_Sink_Steel"), Side(1.0f, 200.0f), F);
			break;
		case 14: // darkroom: a red safelight, prints hung up to dry
			C.Prop(TEXT("SM_Sink_Steel"), BackAt(0.0f), S.BackFacing);
			C.B.Light(BackAt(0.0f) + FVector(S.In.X, S.In.Y, 0) * 80.0f + FVector(0, 0, 230.0f), 4.0f, FLinearColor(1.0f, 0.05f, 0.03f), 380.0f);
			for (int32 I = 0; I < 5; ++I) { C.B.Box(FVector(Ctr.X, Ctr.Y, 200.0f) + FVector(Across.X, Across.Y, 0) * (-120.0f + I * 60.0f), S.bDoorWallAlongY ? FVector(2, 22, 28) : FVector(22, 2, 28), C.M(TEXT("MI_Paper_Aged"), TEXT("MI_Linen_Ivory"))); }
			break;
		case 15: // staff lockers (hide in one)
			for (int32 I = 0; I < 3; ++I) { C.Prop(TEXT("SM_Locker_Staff"), BackAt(-110.0f + I * 110.0f), S.BackFacing); }
			C.B.WardrobeHide(Side(1.0f, 220.0f), F);
			break;
		case 16: // billiards
			C.Prop(TEXT("SM_BilliardTable"), FVector(Ctr.X, Ctr.Y, 0) + FVector(S.In.X, S.In.Y, 0) * 50.0f, S.BackFacing + 90.0f, true, FVector(0.6f));
			break;
		case 17: // trophy room: heads and frames
			for (int32 I = 0; I < 3; ++I) { C.Prop(TEXT("SM_PictureFrame"), BackAt(-110.0f + I * 110.0f) + FVector(0, 0, 150.0f), S.BackFacing); }
			C.Prop(TEXT("SM_Mannequin_Stand"), FVector(Ctr.X, Ctr.Y, 0), S.BackFacing + 180.0f, true);
			break;
		case 18: // the pool: tiles, black water, a ladder
			C.B.Box(FVector(Ctr.X, Ctr.Y, -1.0f), FVector(S.Max.X - S.Min.X - 160.0f, S.Max.Y - S.Min.Y - 260.0f, 2.0f), C.M(TEXT("MI_Water_Dark")));
			C.B.Box(FVector(Ctr.X, Ctr.Y, -0.5f), FVector(S.Max.X - S.Min.X - 120.0f, S.Max.Y - S.Min.Y - 220.0f, 1.0f), C.M(TEXT("MI_Plastic_Ivory")));
			C.B.Light(FVector(Ctr.X, Ctr.Y, 20.0f), 6.0f, FLinearColor(0.3f, 0.6f, 0.65f), 420.0f);
			break;
		case 19: // steam room
			C.Prop(TEXT("SM_Bench_Iron"), Side(-1.0f, 200.0f), F);
			C.Prop(TEXT("SM_Bench_Iron"), Side(1.0f, 200.0f), F);
			C.Prop(TEXT("SM_PipeRun_4m"), BackAt(0.0f) + FVector(0, 0, 40.0f), S.BackFacing, false, FVector(0.95f, 1.0f, 1.0f));
			break;
		case 20: // massage room
			C.B.BedHide(BackAt(0.0f), S.BackFacing, true);
			C.Prop(TEXT("SM_Sink_Pedestal"), Side(1.0f, 400.0f), F);
			break;
		case 21: // the dance studio: mirrors down one wall, a barre, one ballet shoe
			C.Prop(TEXT("SM_Mirror_Wall"), Side(-1.0f, 250.0f) + FVector(0, 0, 100.0f), F, false, FVector(1.0f, 1.0f, 1.3f));
			C.Prop(TEXT("SM_Mirror_Wall"), Side(-1.0f, 500.0f) + FVector(0, 0, 100.0f), F, false, FVector(1.0f, 1.0f, 1.3f));
			C.Prop(TEXT("SM_Balustrade_2m"), Side(1.0f, 400.0f), F);
			C.Prop(TEXT("SM_PianoUpright"), BackAt(0.0f), S.BackFacing);
			break;
		case 22: // the little theatre: rows of chairs facing a curtain
			C.Prop(TEXT("SM_Curtain_Tall"), BackAt(0.0f), S.BackFacing);
			for (int32 Row = 0; Row < 4; ++Row)
			{
				for (int32 Seat = -1; Seat <= 1; ++Seat)
				{
					C.Prop(TEXT("SM_BallroomChair"), FVector(S.Back.X, S.Back.Y, 0) + FVector(S.In.X, S.In.Y, 0) * (-260.0f - Row * 110.0f) + FVector(Across.X, Across.Y, 0) * Seat * 90.0f, S.BackFacing, true);
				}
			}
			break;
		case 23: // taxidermy: figures under dust sheets
			for (int32 I = 0; I < 3; ++I) { C.Prop(TEXT("SM_Mannequin_Stand"), FVector(Ctr.X, Ctr.Y, 0) + FVector(S.In.X, S.In.Y, 0) * (-200.0f + I * 200.0f), C.R.FRandRange(0, 360), true); }
			break;
		case 24: // records
			for (int32 I = 0; I < 4; ++I) { C.Prop(TEXT("SM_FilingCabinet"), Side(I < 2 ? -1.0f : 1.0f, 150.0f + (I % 2) * 300.0f), F); }
			C.Prop(TEXT("SM_ManagerDesk"), BackAt(0.0f), S.BackFacing);
			break;
		case 25: // the sewing room: dress forms in a row, all turned the same way
			for (int32 I = 0; I < 4; ++I) { C.Prop(TEXT("SM_Mannequin_Stand"), FVector(Ctr.X, Ctr.Y, 0) + FVector(S.In.X, S.In.Y, 0) * (-240.0f + I * 160.0f), S.BackFacing, true); }
			C.Prop(TEXT("SM_Desk_Writing"), BackAt(100.0f), S.BackFacing);
			break;
		case 26: // the old nursery
			C.Prop(TEXT("SM_Crib"), BackAt(-80.0f), S.BackFacing);
			C.Prop(TEXT("SM_Crib"), BackAt(80.0f), S.BackFacing);
			C.Prop(TEXT("SM_ToyShelf"), Side(1.0f, 400.0f), F);
			break;
		default: // the boiler annex
			C.Prop(TEXT("SM_Boiler"), BackAt(0.0f), S.BackFacing);
			C.Prop(TEXT("SM_PipeRun_4m"), Side(-1.0f, 400.0f) + FVector(0, 0, 250.0f), F);
			break;
		}
	}

	/**
	 * One storey of the tower at local Z = 0 (the caller lifts it). Storey 0: the ground floor's public and staff rooms;
	 * 1 and 2: guest floors. Rooms, corridors, outside walls with windows, the lift car and the stair door.
	 */
	void BuildStorey(FCtx& C, int32 Storey, const TArray<FName>& Strays)
	{
		C.Storey = Storey;
		const FKamraRuntimeBuilder& B = C.B;
		UMaterialInterface* Paper = C.M(Storey == 0 ? TEXT("MI_Wallpaper_Cream") : TEXT("MI_Wallpaper_Cream"));
		UMaterialInterface* CorrFloor = C.M(TEXT("MI_Wood_WalnutDark"));
		UMaterialInterface* RoomFloor = C.M(TEXT("MI_Carpet_Plain"));
		UMaterialInterface* Ceil = C.M(TEXT("MI_Plaster_Cream"));
		TArray<FString> Rows;
		const TArray<FSlot> Slots = GuestSlots(&Rows);

		// ---- Corridors: the spine (north from the lobby) and the cross corridor (east to the lift)
		B.FloorAndCeiling(FVector2D(-150, 500), FVector2D(150, 2500), RoomH, CorrFloor, Ceil);
		B.FloorAndCeiling(FVector2D(-150, 2500), FVector2D(4000, 2800), RoomH, CorrFloor, Ceil);
		B.Box(FVector(0, 1500, 0.5f), FVector(200, 2000, 1), C.M(TEXT("MI_Carpet_Plain")));
		B.Box(FVector(1925, 2650, 0.5f), FVector(4100, 200, 1), C.M(TEXT("MI_Carpet_Plain")));
		auto DoorGaps = [&](const TCHAR* Row) { TArray<FKamraRuntimeBuilder::FGap> Gaps; for (int32 I = 0; I < Slots.Num(); ++I) { if (Rows[I] == Row) { Gaps.Add({ Slots[I].DoorAlong, FKamraRuntimeBuilder::DoorGapWidth, FKamraRuntimeBuilder::DoorGapHeight }); } } return Gaps; };
		B.Wall(true, -150, 500, 2500, RoomH, DoorGaps(TEXT("W")), Paper);
		B.Wall(true, 150, 500, 2500, RoomH, DoorGaps(TEXT("E")), Paper);
		{
			TArray<FKamraRuntimeBuilder::FGap> South = DoorGaps(TEXT("S"));
			if (Storey > 0) { South.Add({ (float)StairAt.X, FKamraRuntimeBuilder::DoorGapWidth, FKamraRuntimeBuilder::DoorGapHeight }); }
			B.Wall(false, 2500, 150, 4000, RoomH, South, Paper);
		}
		B.Wall(false, 2800, -150, 4000, RoomH, DoorGaps(TEXT("N")), Paper);
		OuterWall(C, true, -150, 2500, 2800, -1.0f, { 2650.0f }, Paper);                       // the cross corridor's west end: a window
		B.Wall(true, 4000, 2500, 2800, RoomH, { { (float)LiftAt.Y, 150.0f, 240.0f } }, Paper);       // the east end: the lift
		if (Storey > 0) { OuterWall(C, false, 500, -150, 150, -1.0f, { 0.0f }, Paper); }    // the spine's south end (over the lobby roof)

		// ---- Rooms: floors, ceilings, partitions, outside walls (with a window each), doors
		TMap<FString, TArray<FSlot>> ByRow;
		for (int32 I = 0; I < Slots.Num(); ++I) { ByRow.FindOrAdd(Rows[I]).Add(Slots[I]); }
		for (const FSlot& S : Slots) { B.FloorAndCeiling(S.Min, S.Max, RoomH, Storey == 0 ? C.M(TEXT("MI_Wood_Walnut")) : RoomFloor, Ceil); }
		Partitions(C, ByRow[TEXT("W")], Paper, true, true);          // south end: the lobby wall or an outside wall; north end: an outside wall
		Partitions(C, ByRow[TEXT("E")], Paper, true, true);          // north end: the cross corridor's south wall
		Partitions(C, ByRow[TEXT("S")], Paper, true, false);         // its west end is the east row's outside wall
		Partitions(C, ByRow[TEXT("N")], Paper, true, true);          // both ends are outside walls
		auto WindowsOf = [&](const TCHAR* Row, TFunctionRef<bool(const FSlot&)> Skip) { TArray<float> W; for (const FSlot& S : ByRow[Row]) { if (!Skip(S)) { W.Add(S.DoorAlong); } } return W; };
		// west: none where the annex (under the impossible room) stands against it
		OuterWall(C, true, -550, 500, 2500, -1.0f, WindowsOf(TEXT("W"), [](const FSlot& S) { return S.DoorAlong > 1850.0f; }), Paper);
		// east: on the ground floor, none where the games room is right outside
		OuterWall(C, true, 550, 500, 2100, 1.0f, WindowsOf(TEXT("E"), [Storey](const FSlot& S) { return Storey == 0 && S.DoorAlong < 1350.0f; }), Paper);
		OuterWall(C, false, 2500, -550, -150, 1.0f, { -350.0f }, Paper);                      // the spine's west rooms, north end
		OuterWall(C, false, 2100, 550, 4000, -1.0f, WindowsOf(TEXT("S"), [](const FSlot&) { return false; }), Paper);
		OuterWall(C, false, 3600, -150, 4000, 1.0f, WindowsOf(TEXT("N"), [](const FSlot&) { return false; }), Paper);
		OuterWall(C, true, -150, 2800, 3600, -1.0f, { 3200.0f }, Paper);
		OuterWall(C, true, 4000, 2800, 3600, 1.0f, { 3200.0f }, Paper);
		OuterWall(C, true, 4000, 2100, 2500, 1.0f, {}, Paper);                                 // the stair vestibule's end
		B.Wall(true, 550, 2100, 2500, RoomH, {}, Paper);                                        // between the east row's last room and the south row's first
		if (Storey > 0)
		{
			OuterWall(C, false, 500, -550, -150, -1.0f, { -350.0f }, Paper);
			OuterWall(C, false, 500, 150, 550, -1.0f, { 350.0f }, Paper);
		}

		// ---- Doors, numbers, and what is in the rooms
		static const FGroundRoom Ground[] = {
			{ TEXT("CLOAKROOM"), 0 }, { TEXT("TELEPHONES"), 1 }, { TEXT("BARBER"), 2 }, { TEXT("CHAPEL"), 3 }, { TEXT("LINEN"), 4 },
			{ TEXT("WRITING ROOM"), 5 }, { TEXT("SITTING ROOM"), 6 }, { TEXT("CARD ROOM"), 7 }, { TEXT("PLAYROOM"), 8 }, { TEXT("MUSIC ROOM"), 9 },
			{ TEXT("STAFF DINING"), 10 }, { TEXT("HOUSEKEEPING"), 11 }, { TEXT("LUGGAGE"), 12 }, { TEXT("INFIRMARY"), 13 }, { TEXT("DARKROOM"), 14 },
			{ TEXT("STAFF ONLY"), 15 }, { TEXT("BILLIARDS"), 16 }, { TEXT("TROPHIES"), 17 },
			{ TEXT("POOL"), 18 }, { TEXT("STEAM ROOM"), 19 }, { TEXT("MASSAGE"), 20 }, { TEXT("DANCE STUDIO"), 21 }, { TEXT("THEATRE"), 22 },
			{ TEXT("TAXIDERMY"), 23 }, { TEXT("RECORDS"), 24 }, { TEXT("SEWING ROOM"), 25 }, { TEXT("OLD NURSERY"), 26 }, { TEXT("BOILER ANNEX"), 27 } };
		const int32 Spine0 = C.Node(FVector2D(0, 620), TEXT("Tower")), Spine1 = C.Node(FVector2D(0, 1500), TEXT("Tower")), Spine2 = C.Node(FVector2D(0, 2400), TEXT("Tower"));
		const int32 Cross0 = C.Node(FVector2D(0, 2650), TEXT("Tower")), Cross1 = C.Node(FVector2D(1300, 2650), TEXT("Tower")), Cross2 = C.Node(FVector2D(2600, 2650), TEXT("Tower")), Cross3 = C.Node(FVector2D(3870, 2650), TEXT("TowerStairs"));
		C.Link(Spine0, Spine1); C.Link(Spine1, Spine2); C.Link(Spine2, Cross0); C.Link(Cross0, Cross1); C.Link(Cross1, Cross2); C.Link(Cross2, Cross3);
		for (int32 I = 0; I < Slots.Num(); ++I)
		{
			const FSlot& S = Slots[I];
			AKamraDoor* Door = B.Door(S.bDoorWallAlongY, S.DoorFixed, S.DoorAlong);
			const FVector2D Out = S.DoorPoint() - S.In * 22.0f;
			const float OutYaw = FMath::RadiansToDegrees(FMath::Atan2(-S.In.Y, -S.In.X));
			const FVector2D Plate = Out + FVector2D(-S.In.Y, S.In.X) * 80.0f;
			if (Storey == 0)
			{
				C.Label(FVector(Out.X, Out.Y, 252.0f), OutYaw, Ground[I].Name, 13.0f);
				GroundRoomDressing(C, S, Ground[I].Theme);
				if (I == 3 || I == 8 || I == 21) { if (Door) { Door->bLocked = I == 21; Door->LockedMessage = LOCTEXT("StudioLocked", "Locked. Through the keyhole, someone is practising: the same step, over and over, and no music."); } }
			}
			else
			{
				C.Label(FVector(Plate.X, Plate.Y, 165.0f), OutYaw, FString::FromInt(RoomNumber(Storey, I)), 12.0f, FColor(212, 175, 95));
				GuestRoomDressing(C, S, RoomNumber(Storey, I));
				GuestRoomEvent(C, S, Door, Strays);
			}
			// a light in most rooms (some never come on)
			if (C.R.FRand() < 0.78f)
			{
				const FVector2D L = S.Centre();
				C.B.Light(FVector(L.X, L.Y, RoomH - 40.0f), C.R.FRandRange(6.0f, 16.0f), Tungsten, 460.0f);
			}
			// creature routes: corridor - door - room
			const int32 DoorNode = C.Node(S.DoorPoint() - S.In * 60.0f, TEXT("TowerDoor"));
			const int32 RoomNode = C.Node(S.Centre(), TEXT("TowerRoom"));
			C.Link(DoorNode, RoomNode);
			const FString& Row = Rows[I];
			C.Link(DoorNode, Row == TEXT("W") || Row == TEXT("E") ? (S.DoorAlong < 1200.0f ? Spine0 : (S.DoorAlong < 2000.0f ? Spine1 : Spine2)) : (S.DoorAlong < 650.0f ? Cross0 : (S.DoorAlong < 1950.0f ? Cross1 : (S.DoorAlong < 3250.0f ? Cross2 : Cross3))));
		}

		// ---- Corridor lights, the lift, the stairs
		for (const FVector2D& L : { FVector2D(0, 800), FVector2D(0, 1700), FVector2D(300, 2650), FVector2D(1500, 2650), FVector2D(2700, 2650), FVector2D(3700, 2650) })
		{
			if (C.R.FRand() < 0.85f) { C.B.Light(FVector(L.X, L.Y, RoomH - 30.0f), C.R.FRandRange(5.0f, 11.0f), Tungsten, 520.0f); }
		}
		C.Prop(TEXT("SM_ElevatorDoors"), FVector(LiftAt.X - 20.0f, LiftAt.Y, 0), 180.0f);
		if (AKamraLiftCar* Car = B.World->SpawnActor<AKamraLiftCar>(FVector(LiftAt.X, LiftAt.Y, 0), FRotator::ZeroRotator))
		{
			Car->Floor = Storey == 0 ? EKamraFloor::TowerG : (Storey == 1 ? EKamraFloor::TowerFirst : EKamraFloor::TowerSecond);
		}
		C.Label(FVector(LiftAt.X - 4.0f, LiftAt.Y, 270.0f), 180.0f, Storey == 0 ? TEXT("G") : FString::FromInt(Storey), 22.0f, FColor(230, 190, 110));
		if (Storey > 0)
		{
			C.Prop(TEXT("SM_Door_Leaf"), FVector(StairAt.X, StairAt.Y + 20.0f, 0), 90.0f);
			if (AKamraStairDoor* Door = B.World->SpawnActor<AKamraStairDoor>(FVector(StairAt.X, StairAt.Y + 25.0f, 110.0f), FRotator(0, 90.0f, 0)))
			{
				Door->Level = Storey == 1 ? 4 : 5; // the service stairs' landings 1 and 2
				Door->ExitPoint = FVector(StairAt.X, StairAt.Y + 110.0f, 100.0f);
				Door->ExitYaw = 90.0f;
			}
			C.B.Box(FVector(StairAt.X, StairAt.Y + 4.0f, 240.0f), FVector(70, 6, 14), C.M(TEXT("MI_Emissive_Bulb")));
			C.Label(FVector(StairAt.X, StairAt.Y + 12.0f, 262.0f), 90.0f, TEXT("STAIRS"), 9.0f);
		}
		// floor number at each end of the corridors
		C.Label(FVector(0, 2785, 200.0f), -90.0f, Storey == 0 ? TEXT("GROUND") : FString::Printf(TEXT("FLOOR %d"), Storey), 16.0f);
	}

	/** Stone cladding round the third floor (its rooms are the slice's and the wings', built inside): no glazing, dark panes. */
	void CladThird(FCtx& C)
	{
		UMaterialInterface* Stone = C.M(TEXT("MI_Stone_Grey"));
		UMaterialInterface* Dark = C.M(TEXT("MI_Plastic_Black"));
		const float Z0 = 3 * StoreyH - 20.0f, Z1 = 4 * StoreyH - 20.0f;
		struct FRun { bool bAlongY; float Fixed, A, B, Out; };
		const FRun Runs[] = {
			{ true, -550, 500, 1950, -1 }, { true, -550, 2450, 2500, -1 }, { true, -1150, 1950, 2450, -1 }, { false, 1950, -1150, -550, -1 }, { false, 2450, -1150, -550, 1 },
			{ false, 2500, -550, -150, 1 }, { true, -150, 2500, 3600, -1 }, { false, 3600, -150, 4000, 1 }, { true, 4000, 2750, 3600, 1 }, { true, 4000, 2100, 2550, 1 },
			{ false, 2100, 550, 4000, -1 }, { true, 550, 500, 2100, 1 }, { false, 500, -550, 550, -1 } };
		for (const FRun& Run : Runs)
		{
			const float Line = Run.Fixed + Run.Out * (WallT * 0.5f + StoneT * 0.5f);
			const float Mid = (Run.A + Run.B) * 0.5f, L = Run.B - Run.A + StoneT;
			C.B.Box(Run.bAlongY ? FVector(Line, Mid, (Z0 + Z1) * 0.5f) : FVector(Mid, Line, (Z0 + Z1) * 0.5f), Run.bAlongY ? FVector(StoneT, L, Z1 - Z0) : FVector(L, StoneT, Z1 - Z0), Stone);
			for (float W = Run.A + 200.0f; W < Run.B - 150.0f; W += 415.0f)
			{
				const float Face = Line + Run.Out * (StoneT * 0.5f + 1.0f);
				C.B.Box(Run.bAlongY ? FVector(Face, W, Z0 + 20.0f + 170.0f) : FVector(W, Face, Z0 + 20.0f + 170.0f), Run.bAlongY ? FVector(2, WinW, WinHead - WinSill) : FVector(WinW, 2, WinHead - WinSill), Dark);
			}
		}
		// the lift's machine house, round the shaft, the full height
		C.B.Box(FVector(4130.0f, 2550.0f - StoneT * 0.5f, 2 * StoreyH), FVector(260, StoneT, 4 * StoreyH + 120.0f), Stone);
		C.B.Box(FVector(4130.0f, 2750.0f + StoneT * 0.5f, 2 * StoreyH), FVector(260, StoneT, 4 * StoreyH + 120.0f), Stone);
		C.B.Box(FVector(4260.0f + StoneT * 0.5f, 2650.0f, 2 * StoreyH), FVector(StoneT, 200 + 2 * StoneT, 4 * StoreyH + 120.0f), Stone);
		// the third floor's spine used to open onto the lobby: it is the end of the corridor now
		C.B.Wall(false, 500, -150, 150, RoomH, {}, C.M(TEXT("MI_Wallpaper_Cream")));
		// the roof: a flat lead roof under snow, a parapet
		const float RZ = 4 * StoreyH - 20.0f;
		for (const FBox2D& Part : { FBox2D(FVector2D(-574, 476), FVector2D(574, 2524)), FBox2D(FVector2D(-1174, 1926), FVector2D(-550, 2474)), FBox2D(FVector2D(-174, 2076), FVector2D(4024, 3624)) })
		{
			const FVector2D Mid = Part.GetCenter(), Size = Part.GetSize();
			C.B.Box(FVector(Mid.X, Mid.Y, RZ + 10.0f), FVector(Size.X, Size.Y, 20.0f), C.M(TEXT("MI_Rubber_Black")));
			C.B.Box(FVector(Mid.X, Mid.Y, RZ + 24.0f), FVector(Size.X - 40.0f, Size.Y - 40.0f, 8.0f), C.M(TEXT("MI_Snow")));
		}
	}

	/** The solid stack under the impossible room (it juts out of the third floor; below it, chimneys and stone). */
	void Annex(FCtx& C)
	{
		C.B.Box(FVector(-850.0f, 2200.0f, (3 * StoreyH - 20.0f) * 0.5f - 10.0f), FVector(600 + 2 * StoneT, 500 + 2 * StoneT, 3 * StoreyH), C.M(TEXT("MI_Stone_Grey")));
		C.B.Box(FVector(-1000.0f, 2200.0f, 4 * StoreyH + 120.0f), FVector(120, 120, 300), C.M(TEXT("MI_Stone_Grey"))); // a chimney
	}
}

TArray<FBox2D> KamraBuildTower(const FKamraRuntimeBuilder& B)
{
	using namespace KamraTowerLocal;
	UWorld* World = B.World;
	FKamraWaypointGraph* Graph = nullptr;
	for (TActorIterator<AKamraStiltwalker> It(World); It; ++It) { Graph = &It->Graph; break; }

	// 1. The third floor goes up to the third storey: everything built in its footprint at ground level.
	Raise(World, [](AActor* A) { return InThird(A->GetActorLocation()); }, 3 * StoreyH, [](const FVector& V) { return InThird(V); }, false);

	// The papers that can turn up in any room.
	TArray<FName> Strays;
	for (const FKamraDocument& Doc : FKamraStory::Documents()) { if (Doc.Chapter == -2) { Strays.Add(Doc.Id); } }

	// 2. The guest floors (2, then 1), each built at ground level and lifted into place, then the ground floor.
	TArray<TArray<int32>> StairNodes;
	for (const int32 Storey : { 2, 1, 0 })
	{
		const TSet<AActor*> Before = Snapshot(World);
		FCtx C(B, 3100 + Storey * 17);
		C.Graph = Graph;
		BuildStorey(C, Storey, Strays);
		if (Storey > 0)
		{
			Raise(World, [&Before](AActor* A) { return !Before.Contains(A); }, Storey * StoreyH, [](const FVector& V) { return V.Z < 300.0f; }, true);
		}
	}
	FCtx Outside(B, 4242);
	Annex(Outside);
	CladThird(Outside);

	// 3. The creature's routes: no more walking through the lobby ceiling; between floors it takes the service stairs.
	if (Graph)
	{
		Graph->Links.RemoveAll([Graph](const FIntPoint& L)
		{
			return Graph->Points.IsValidIndex(L.X) && Graph->Points.IsValidIndex(L.Y) && FMath::Abs(Graph->Points[L.X].Location.Z - Graph->Points[L.Y].Location.Z) > 200.0f;
		});
		auto Nearest = [Graph](const FVector& P)
		{
			int32 Best = INDEX_NONE; float BestD = 1e9f;
			for (int32 I = 0; I < Graph->Points.Num(); ++I) { const float D = FVector::DistSquared(Graph->Points[I].Location, P); if (D < BestD) { BestD = D; Best = I; } }
			return Best;
		};
		// stair landings, storey by storey (the creature crosses these links through the stair doors)
		for (int32 S = 0; S < 3; ++S)
		{
			Graph->Link(Nearest(FVector(StairAt.X, 2650.0f, S * StoreyH)), Nearest(FVector(StairAt.X, 2650.0f, (S + 1) * StoreyH)));
		}
		// the tower's ground floor opens off the lobby
		Graph->Link(Nearest(FVector(0, 620, 0)), Nearest(FVector(0, 420, 0)));
	}
	UE_LOG(LogKamra, Display, TEXT("Tower: four storeys over the north wing (ground floor, 1, 2, and the third floor lifted to %.0f cm)."), 3 * StoreyH);
	return { FBox2D(FVector2D(-1200.0f, 500.0f), FVector2D(600.0f, 2520.0f)), FBox2D(FVector2D(-200.0f, 2050.0f), FVector2D(4300.0f, 3650.0f)) };
}

void KamraBuildHedgeMaze(const FKamraRuntimeBuilder& B)
{
	using namespace KamraTowerLocal;
	const FKamraRuntimeKit& K = *B.Kit;
	UWorld* World = B.World;
	// The Memory Walk: north of the estate hedge, through the gate at X 2200. A grid of cells cut by a random walk
	// (every cell reachable, one way to anywhere), hedges as tall as a house, a clearing in the middle with the little door.
	constexpr int32 N = 13;              // cells per side (odd: the middle cell is the heart)
	constexpr float CellSz = 380.0f, HedgeH = 460.0f, HedgeT = 110.0f;
	const FVector2D Origin(2200.0f - N * CellSz * 0.5f, 4700.0f); // south-west corner; the entrance is the middle of the south side
	UMaterialInterface* Hedge = K.Mat(TEXT("MI_Hedge")) ? K.Mat(TEXT("MI_Hedge")) : K.Mat(TEXT("MI_Fabric_ForestGreen"));
	UMaterialInterface* Snow = K.Mat(TEXT("MI_Snow"));
	UMaterialInterface* Gravel = K.Mat(TEXT("MI_Gravel")) ? K.Mat(TEXT("MI_Gravel")) : K.Mat(TEXT("MI_Stone_Grey"));
	UMaterialInterface* Stone = K.Mat(TEXT("MI_Stone_Grey"));
	FRandomStream R(1974);

	// Passages: East[i][j] open between (i,j) and (i+1,j); North[i][j] between (i,j) and (i,j+1).
	TArray<uint8> East, North, Seen;
	East.Init(0, N * N); North.Init(0, N * N); Seen.Init(0, N * N);
	auto Id = [](int32 I, int32 J) { return J * N + I; };
	const int32 Mid = N / 2;
	// the heart is a 3 x 3 clearing: open inside, and the walk starts from it
	for (int32 I = Mid - 1; I <= Mid + 1; ++I) for (int32 J = Mid - 1; J <= Mid + 1; ++J)
	{
		Seen[Id(I, J)] = 1;
		if (I < Mid + 1) { East[Id(I, J)] = 1; }
		if (J < Mid + 1) { North[Id(I, J)] = 1; }
	}
	TArray<FIntPoint> Stack = { FIntPoint(Mid, Mid - 1) };
	North[Id(Mid, Mid - 2)] = 1; Seen[Id(Mid, Mid - 2)] = 1; Stack.Add(FIntPoint(Mid, Mid - 2)); // one way into the heart, from the south
	while (Stack.Num() > 0)
	{
		const FIntPoint P = Stack.Last();
		TArray<FIntPoint> Next;
		for (const FIntPoint& D : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
		{
			const FIntPoint Q = P + D;
			if (Q.X >= 0 && Q.Y >= 0 && Q.X < N && Q.Y < N && !Seen[Id(Q.X, Q.Y)]) { Next.Add(Q); }
		}
		if (Next.Num() == 0) { Stack.Pop(); continue; }
		const FIntPoint Q = Next[R.RandRange(0, Next.Num() - 1)];
		if (Q.X != P.X) { East[Id(FMath::Min(P.X, Q.X), P.Y)] = 1; } else { North[Id(P.X, FMath::Min(P.Y, Q.Y))] = 1; }
		Seen[Id(Q.X, Q.Y)] = 1;
		Stack.Add(Q);
	}
	// a few loops, so it is not a tree (you can be cut off, and go round)
	for (int32 Loop = 0; Loop < 10; ++Loop)
	{
		const int32 I = R.RandRange(0, N - 2), J = R.RandRange(0, N - 2);
		(R.FRand() < 0.5f ? East : North)[Id(I, J)] = 1;
	}

	// The ground: snow, gravel paths along the open cells.
	B.Box(FVector(Origin.X + N * CellSz * 0.5f, Origin.Y + N * CellSz * 0.5f, -12.0f), FVector(N * CellSz + 1200.0f, N * CellSz + 1200.0f, 20.0f), Snow);
	// Hedges: every closed edge is a clipped hedge, with lumps along it so it is never quite straight.
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	auto HedgeBox = [&](const FVector2D& A, const FVector2D& Bv)
	{
		const FVector2D Mid2 = (A + Bv) * 0.5f;
		const bool bAlongX = FMath::Abs(Bv.X - A.X) > 1.0f;
		const float L = FVector2D::Distance(A, Bv) + HedgeT;
		const float H = HedgeH + R.FRandRange(-25.0f, 35.0f);
		B.Box(FVector(Mid2.X, Mid2.Y, H * 0.5f), bAlongX ? FVector(L, HedgeT, H) : FVector(HedgeT, L, H), Hedge);
		if (Sphere && R.FRand() < 0.6f)
		{
			FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AStaticMeshActor* Lump = World->SpawnActor<AStaticMeshActor>(FVector(Mid2.X, Mid2.Y, H - 10.0f), FRotator(0, R.FRandRange(0, 90), 0), P))
			{
				Lump->GetStaticMeshComponent()->SetStaticMesh(Sphere);
				Lump->GetStaticMeshComponent()->SetMaterial(0, Hedge);
				Lump->SetActorScale3D(FVector(R.FRandRange(1.3f, 2.2f), R.FRandRange(1.2f, 1.8f), R.FRandRange(0.6f, 1.0f)));
				Lump->SetActorEnableCollision(false);
			}
		}
	};
	auto Corner = [&](int32 I, int32 J) { return Origin + FVector2D(I * CellSz, J * CellSz); };
	int32 Hedges = 0;
	for (int32 J = 0; J < N; ++J)
	{
		for (int32 I = 0; I < N; ++I)
		{
			// south edge of the row (the outer south hedge, except the entrance)
			if (J == 0 && I != Mid) { HedgeBox(Corner(I, 0), Corner(I + 1, 0)); ++Hedges; }
			// west edge of the column
			if (I == 0) { HedgeBox(Corner(0, J), Corner(0, J + 1)); ++Hedges; }
			if (I == N - 1 || !East[Id(I, J)]) { HedgeBox(Corner(I + 1, J), Corner(I + 1, J + 1)); ++Hedges; }
			if (J == N - 1 || !North[Id(I, J)]) { HedgeBox(Corner(I, J + 1), Corner(I + 1, J + 1)); ++Hedges; }
		}
	}
	// the walk from the estate gate to the maze's mouth
	B.Box(FVector(2200.0f, 4650.0f, -1.0f), FVector(300.0f, 120.0f, 2.0f), Gravel);

	// Lanterns at a few dead ends (the only light in it), and figures: statues that are not where they were.
	int32 Lanterns = 0;
	for (int32 J = 0; J < N; ++J)
	{
		for (int32 I = 0; I < N; ++I)
		{
			if (FMath::Abs(I - Mid) <= 1 && FMath::Abs(J - Mid) <= 1) { continue; }
			const int32 Exits = (I < N - 1 && East[Id(I, J)]) + (I > 0 && East[Id(I - 1, J)]) + (J < N - 1 && North[Id(I, J)]) + (J > 0 && North[Id(I, J - 1)]);
			const FVector2D C = Corner(I, J) + FVector2D(CellSz * 0.5f, CellSz * 0.5f);
			if (Exits == 1 && R.FRand() < 0.35f)
			{
				B.Box(FVector(C.X, C.Y, 60.0f), FVector(18, 18, 120), K.Mat(TEXT("MI_Iron")));
				B.Box(FVector(C.X, C.Y, 135.0f), FVector(22, 22, 30), K.Mat(TEXT("MI_Lampshade_Ivory")));
				B.Light(FVector(C.X, C.Y, 140.0f), 3.0f, Tungsten, 420.0f);
				++Lanterns;
			}
			else if (Exits == 1 && R.FRand() < 0.3f)
			{
				if (UStaticMesh* Figure = K.Mesh(TEXT("SM_GardenFigure")))
				{
					if (AKamraWatcher* Statue = World->SpawnActor<AKamraWatcher>(FVector(C.X, C.Y, 0), FRotator(0, R.FRandRange(0, 360), 0)))
					{
						Statue->MeshYaw = -90.0f;
						Statue->SetMesh(Figure, Stone);
						Statue->Home = FBox(FVector(C.X - 1, C.Y - 1, 0), FVector(C.X + 1, C.Y + 1, 0));
					}
				}
			}
			else if (Exits == 1 && R.FRand() < 0.25f)
			{
				// a bench where someone sat a long time; a child's mitten on it
				if (UStaticMesh* Bench = K.Mesh(TEXT("SM_Bench_Iron"))) { B.Prop(Bench, FVector(C.X, C.Y, 0), R.FRandRange(0, 360), true); }
			}
		}
	}

	// The heart: a clearing, a frozen fountain, the little door standing on its own in a stone frame with nothing behind it.
	const FVector2D Heart = Corner(Mid, Mid) + FVector2D(CellSz * 0.5f, CellSz * 0.5f);
	B.Box(FVector(Heart.X, Heart.Y, -0.5f), FVector(CellSz * 3.0f - HedgeT, CellSz * 3.0f - HedgeT, 1.0f), Gravel);
	if (UStaticMesh* Fountain = K.Mesh(TEXT("SM_Fountain_Frozen"))) { B.Prop(Fountain, FVector(Heart.X - 250.0f, Heart.Y - 200.0f, 0), 0.0f, true, FVector(0.6f)); }
	const FVector DoorAt(Heart.X, Heart.Y + 220.0f, 0.0f);
	B.Box(DoorAt + FVector(0, 0, 75.0f), FVector(140, 50, 150), Stone);                      // the stone frame (a child's height)
	B.Box(DoorAt + FVector(0, -26.0f, 62.0f), FVector(76, 4, 124), K.Mat(TEXT("MI_Wood_WalnutDark"))); // the little door
	B.Box(DoorAt + FVector(22.0f, -30.0f, 60.0f), FVector(6, 4, 6), K.Mat(TEXT("MI_Brass")));            // its handle
	B.Light(DoorAt + FVector(0, -150.0f, 260.0f), 4.0f, Moon, 700.0f);
	if (AKamraInteractProp* Little = World->SpawnActor<AKamraInteractProp>(DoorAt + FVector(0, -60.0f, 70.0f), FRotator::ZeroRotator))
	{
		Little->Volume->SetBoxExtent(FVector(60, 40, 70));
		Little->Prompt = LOCTEXT("LittlePrompt", "Open the little door");
		Little->NoiseRadius = 300.0f;
		Little->EventName = TEXT("LittleDoor");
		Little->Lines = {
			LOCTEXT("Little0", "You kneel and open it. Behind it, where there should be the other side of the stone, there is a staircase going down, very small, lit from somewhere below. Somebody down there is singing to themselves. A girl."),
			LOCTEXT("Little1", "The singing stops. A small cold hand comes up the stairs and takes hold of your fingers, very gently, the way you would take hold of someone's to cross a road."),
			LOCTEXT("Little2", "\"You always stop here,\" she says, from the dark. \"Every time. Why do you always stop here, Danny?\"") };
	}
	// one statue in the clearing, its back to you whichever way you come in
	if (UStaticMesh* Figure = K.Mesh(TEXT("SM_GardenFigure")))
	{
		if (AKamraWatcher* Statue = World->SpawnActor<AKamraWatcher>(FVector(Heart.X + 300.0f, Heart.Y - 150.0f, 0), FRotator(0, 0, 0)))
		{
			Statue->MeshYaw = -90.0f;
			Statue->SetMesh(Figure, Stone);
			Statue->Home = FBox(FVector(Heart.X + 299.0f, Heart.Y - 151.0f, 0), FVector(Heart.X + 301.0f, Heart.Y - 149.0f, 0));
		}
	}
	B.Light(FVector(Heart.X, Heart.Y, 900.0f), 4.0f, Moon, 2600.0f);
	UE_LOG(LogKamra, Display, TEXT("Memory Walk: %d x %d hedge maze, %d hedges, %d lanterns."), N, N, Hedges, Lanterns);
}

#undef LOCTEXT_NAMESPACE
