// KAMRA — QA autoplay: drives the real L_Hotel through the slice and reports each step (PASS/FAIL) to the log.

#include "Debug/KamraAutoplay.h"

#include "AI/KamraStiltwalker.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/KamraEventActors.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Gameplay/KamraHorrorDirector.h"
#include "Gameplay/KamraNurseryPuzzle.h"
#include "Interaction/Interactable.h"
#include "Interaction/KamraDoor.h"
#include "Interaction/KamraPickup.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Kamra.h"
#include "KamraGameMode.h"
#include "KamraGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraProfile.h"
#include "AI/KamraCreatures.h"
#include "AI/KamraCreatures2.h"
#include "Game/KamraExpedition.h"
#include "Engine/StaticMeshActor.h"
#include "UI/KamraHUD.h"
#include "Gameplay/KamraStoryActors.h"
#include "Gameplay/KamraPuzzles.h"
#include "Gameplay/KamraNightmareFX.h"
#include "Gameplay/KamraAdventure.h"
#include "Game/KamraHub.h"
#include "Game/KamraRun.h"

namespace
{
	template <typename T>
	T* FindLabelled(UWorld* World, const TCHAR* Label)
	{
		for (TActorIterator<T> It(World); It; ++It)
		{
#if WITH_EDITOR
			if (It->GetActorLabel() == Label)
			{
				return *It;
			}
#endif
			if (It->GetName().Contains(Label))
			{
				return *It;
			}
		}
		return nullptr;
	}

	AKamraPickup* FindPickup(UWorld* World, const FGameplayTag& Tag)
	{
		for (TActorIterator<AKamraPickup> It(World); It; ++It)
		{
			if (!It->IsActorBeingDestroyed() && It->GetItem().ItemTag == Tag)
			{
				return *It;
			}
		}
		return nullptr;
	}

	AKamraEventTrigger* FindTrigger(UWorld* World, FName EventName)
	{
		for (TActorIterator<AKamraEventTrigger> It(World); It; ++It)
		{
			if (It->EventName == EventName)
			{
				return *It;
			}
		}
		return nullptr;
	}
}

AKamraAutoplay::AKamraAutoplay()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void AKamraAutoplay::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDone)
	{
		return;
	}
	Timer += DeltaSeconds;
	if (Timer < 1.0f)
	{
		return;
	}
	Timer = 0.0f;

	FString Name;
	const bool bOk = RunStep(Step, Name);
	if (Name.IsEmpty())
	{
		Finish(Failures == 0, FirstFailure);
		return;
	}
	UE_LOG(LogKamra, Display, TEXT("KamraAutoplay step %02d %-32s %s"), Step, *Name, bOk ? TEXT("ok") : TEXT("FAILED"));
	if (!bOk)
	{
		++Failures;
		if (FirstFailure.IsEmpty())
		{
			FirstFailure = Name;
		}
	}
	++Step;
}

bool AKamraAutoplay::RunStep(int32 Index, FString& OutName)
{
	UWorld* World = GetWorld();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	ACharacter* Player = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	UKamraInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UKamraInventoryComponent>() : nullptr;
	AKamraHorrorDirector* Director = nullptr;
	for (TActorIterator<AKamraHorrorDirector> It(World); It; ++It) { Director = *It; }
	AKamraNurseryPuzzle* Nursery = Director ? Director->Nursery.Get() : nullptr;
	AKamraGameMode* GameMode = Cast<AKamraGameMode>(UGameplayStatics::GetGameMode(this));
	auto Use = [Player](AActor* Target) { if (Target && Player) { IInteractable::Execute_Interact(Target, Player); } };
	auto Teleport = [Player](const FVector& Where) { return Player && Player->SetActorLocation(Where + FVector(0, 0, 100), false, nullptr, ETeleportType::TeleportPhysics); };

	if (Mode == TEXT("story"))
	{
		UKamraRunSubsystem* Run = GetGameInstance()->GetSubsystem<UKamraRunSubsystem>();
		UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
		AKamraExpedition* Expedition = nullptr;
		for (TActorIterator<AKamraExpedition> It(World); It; ++It) { Expedition = *It; }

		if (!Expedition)
		{
			// ---- In the hotel (the hub)
			switch (Index)
			{
			case 0: OutName = TEXT("Hub: first night done, night clerk present");
				{
					AKamraAttendant* Attendant = nullptr;
					for (TActorIterator<AKamraAttendant> It(World); It; ++It) { Attendant = *It; }
					return Run && Profile && Profile->GetProfile()->bCompletedSlice && Attendant && !Attendant->IsHidden();
				}
			case 1: OutName = FString::Printf(TEXT("Hub: evidence on the board %d/7"), Run->SecuredStoryEvidence()); return true;
			case 2:
				if (Run->NextChapter() != INDEX_NONE)
				{
					OutName = FString::Printf(TEXT("Hub: take the key to chapter %d"), Run->NextChapter());
					Run->EnterChapter(Run->NextChapter());
					return true;
				}
				OutName = TEXT("Hub: all seven pieces - settle the bill");
				if (GameMode) { GameMode->HandleEnding(TEXT("Acceptance")); }
				return KamraAllEvidenceSecured(this);
			case 3: OutName = TEXT("(wait)"); return true;
			case 4: OutName = TEXT("Ending recorded");
				Run->bQAStoryAutoplay = false;
				return Profile->GetProfile()->Endings.Contains(TEXT("Acceptance"));
			default: OutName.Empty(); return true;
			}
		}

		// ---- In an expedition
		const FKamraExpeditionLayout& L = Expedition->Layout;
		auto Centre = [&L](int32 Cell) { return AKamraExpedition::CellCentre(L.Cells[Cell]); };
		switch (Index)
		{
		case 0: OutName = FString::Printf(TEXT("Expedition: chapter %d, %d rooms"), Expedition->Spec.Chapter, L.Cells.Num());
			return Player && L.Cells.Num() > 3;
		case 1: OutName = TEXT("Expedition: creatures kept asleep for the test");
			for (TActorIterator<AKamraStiltwalker> It(World); It; ++It) { It->Deactivate(); }
			for (TActorIterator<AKamraHollowGuest> It(World); It; ++It) { It->bActive = false; }
			for (TActorIterator<AKamraChoir> It(World); It; ++It) { It->bActive = false; }
			for (TActorIterator<AKamraDrowned> It(World); It; ++It) { It->bActive = false; }
			return true;
		case 2: OutName = TEXT("Expedition: take the key");
			Teleport(Centre(L.KeyRoom));
			Use(FindPickup(World, KamraTags::Item_Key_Expedition));
			return Inventory->HasItemWithTag(KamraTags::Item_Key_Expedition);
		case 3: OutName = TEXT("Expedition: take the evidence");
			Teleport(Centre(L.EvidenceRoom));
			for (TActorIterator<AKamraPickup> It(World); It; ++It)
			{
				if (It->GetItem().bIsEvidence) { Use(*It); break; }
			}
			return Inventory->GetEvidence().Num() > 0;
		case 4: OutName = TEXT("Expedition: unlock the way to the exit");
			{
				bool bUnlocked = false;
				for (TActorIterator<AKamraDoor> It(World); It; ++It)
				{
					if (It->IsLocked() && It->RequiredKeyTag == KamraTags::Item_Key_Expedition)
					{
						Use(*It);
						bUnlocked |= !It->IsLocked();
					}
				}
				return bUnlocked;
			}
		case 5: OutName = TEXT("Expedition: go back to the hotel");
			Teleport(Centre(L.Exit) + FVector(0, -120, 0));
			for (TActorIterator<AKamraExpeditionExit> It(World); It; ++It) { Use(*It); }
			return true;
		default: OutName.Empty(); return true; // the level changes under us
		}
	}

	if (Mode == TEXT("adventure"))
	{
		// A guest room's nightmare, every seal broken the way a player would (L_Expedition -KamraRoom=N).
		AKamraAdventureState* State = AKamraAdventureState::Get(this);
		AKamraHUD* HUD = PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr;
		auto CloseMenus = [HUD]() { if (HUD) { for (int32 Guard = 0; Guard < 8 && HUD->Menu.IsOpen(); ++Guard) { HUD->CloseMenu(); } } };
		CloseMenus();
		switch (Index)
		{
		case 0: OutName = FString::Printf(TEXT("Adventure: room %d, 3 seals"), State ? State->Room : 0);
			return Player && State && State->Seals.Num() == 3;
		case 1: OutName = TEXT("Adventure: creatures kept asleep");
			for (TActorIterator<AKamraStiltwalker> It(World); It; ++It) { It->Deactivate(); }
			for (TActorIterator<AKamraHollowGuest> It(World); It; ++It) { It->bActive = false; }
			for (TActorIterator<AKamraChoir> It(World); It; ++It) { It->bActive = false; }
			for (TActorIterator<AKamraDrowned> It(World); It; ++It) { It->bActive = false; }
			return true;
		case 3: OutName = TEXT("Adventure: open the lock");
			if (!State->Has(EKamraSealKind::Code)) { return true; }
			for (TActorIterator<AKamraPuzzle> It(World); It; ++It)
			{
				if (!It->bRecordDiscovery)
				{
					It->TryAnswer(State->Code == TArray<int32>{ 0, 0, 0 } ? TArray<int32>{ 1, 1, 1 } : TArray<int32>{ 0, 0, 0 }); // a wrong try first
					It->TryAnswer(State->Code);
				}
			}
			return State->IsBroken(EKamraSealKind::Code);
		case 4: OutName = TEXT("Adventure: the portrait not watching");
			if (!State->Has(EKamraSealKind::Portrait)) { return true; }
			for (TActorIterator<AKamraWatchingPortrait> It(World); It; ++It)
			{
				if (It->bClosedEyes) { Teleport(It->GetActorLocation() + It->GetActorForwardVector() * 120.0f - FVector(0, 0, 160)); Use(*It); }
			}
			return State->IsBroken(EKamraSealKind::Portrait);
		case 5: OutName = TEXT("Adventure: give back what was taken");
			if (!State->Has(EKamraSealKind::Offering)) { return true; }
			{
				TArray<AKamraSealPiece*> Tokens; AKamraSealPiece* Altar = nullptr;
				for (TActorIterator<AKamraSealPiece> It(World); It; ++It)
				{
					if (It->Role == EKamraSealPieceRole::Token) { Tokens.Add(*It); }
					if (It->Role == EKamraSealPieceRole::Altar) { Altar = *It; }
				}
				for (AKamraSealPiece* Token : Tokens) { Use(Token); }
				const bool bCarried = Inventory && Inventory->HasItemWithTag(KamraTags::Item_Relic);
				Use(Altar);
				return Tokens.Num() == 3 && bCarried && State->IsBroken(EKamraSealKind::Offering) && !Inventory->HasItemWithTag(KamraTags::Item_Relic);
			}
		case 6: OutName = TEXT("Adventure: light the candles in order");
			if (!State->Has(EKamraSealKind::Candles)) { return true; }
			{
				TMap<int32, AKamraSealPiece*> ByIndex;
				for (TActorIterator<AKamraSealPiece> It(World); It; ++It)
				{
					if (It->Role == EKamraSealPieceRole::Candle) { ByIndex.Add(It->CandleIndex, *It); }
				}
				// One wrong candle first: they all go out.
				if (State->CandleOrder.Num() == 4 && ByIndex.Contains(State->CandleOrder[1])) { Use(ByIndex[State->CandleOrder[1]]); }
				const bool bReset = State->CandleProgress == 0;
				for (const int32 Candle : State->CandleOrder) { if (ByIndex.Contains(Candle)) { Use(ByIndex[Candle]); } }
				return ByIndex.Num() == 4 && bReset && State->IsBroken(EKamraSealKind::Candles);
			}
		case 7: OutName = TEXT("Adventure: all seals broken, key given");
			if (State->Has(EKamraSealKind::Signature) && !State->IsBroken(EKamraSealKind::Signature))
			{
				// One wrong piece first (if there are any): it screams, nothing breaks.
				for (TActorIterator<AKamraRiddlePiece> It(World); It; ++It) { if (!It->bRight && !It->bKnockDoor) { Use(*It); break; } }
				for (TActorIterator<AKamraRiddlePiece> It(World); It; ++It) { It->DebugSolve(); }
				for (TActorIterator<AKamraPuzzle> It(World); It; ++It) { if (!It->bRecordDiscovery && It->Kind == EKamraPuzzleKind::Melody) { It->TryAnswer(It->Solution); } }
				CloseMenus();
			}
			UE_LOG(LogKamra, Display, TEXT("KamraAutoplay: seals %d/3 (signature %s)"), State->BrokenCount(), State->Has(EKamraSealKind::Signature) ? (State->IsBroken(EKamraSealKind::Signature) ? TEXT("broken") : TEXT("NOT broken")) : TEXT("-"));
			return State->BrokenCount() == 3 && Inventory && Inventory->HasItemWithTag(KamraTags::Item_Key_Expedition);
		case 8: OutName = TEXT("Adventure: the way out unlocks");
			{
				bool bUnlocked = false;
				for (TActorIterator<AKamraDoor> It(World); It; ++It)
				{
					if (It->IsLocked() && It->RequiredKeyTag == KamraTags::Item_Key_Expedition) { Use(*It); bUnlocked |= !It->IsLocked(); }
				}
				return bUnlocked;
			}
		case 9: OutName = TEXT("Adventure: pages are hidden in furniture");
			{
				int32 Hidden = 0, Total = 0;
				for (TActorIterator<AKamraDocumentPickup> It(World); It; ++It) { ++Total; Hidden += It->GetHidingPlace().IsEmpty() ? 0 : 1; }
				UE_LOG(LogKamra, Display, TEXT("KamraAutoplay: %d of %d pages hidden in furniture"), Hidden, Total);
				return Total > 0 && Hidden == Total;
			}
		case 10: OutName = TEXT("Adventure: nightmare dressing present");
			{
				int32 Portraits = 0, Mirrors = 0;
				for (TActorIterator<AKamraWatchingPortrait> It(World); It; ++It) { ++Portraits; }
				for (TActorIterator<AKamraMirror> It(World); It; ++It) { ++Mirrors; }
				UE_LOG(LogKamra, Display, TEXT("KamraAutoplay: %d portraits, %d mirrors"), Portraits, Mirrors);
				return Portraits >= 2;
			}
		case 2: OutName = TEXT("Adventure: everything is where it belongs");
			{
				// Everything that hangs on a wall has solid wall right behind it; nothing hangs in the same place as
				// something else; everything on the floor is inside a room, and nothing needed is behind the locked exit.
				AKamraExpedition* Exp = nullptr;
				for (TActorIterator<AKamraExpedition> It(World); It; ++It) { Exp = *It; }
				int32 Bad = 0, Checked = 0;
				TArray<TPair<FVector, FString>> Hung;
				auto OnWall = [&](AActor* A, float Z, const TCHAR* What)
				{
					++Checked;
					const FVector F = A->GetActorForwardVector().GetSafeNormal2D();
					const FVector At(A->GetActorLocation().X, A->GetActorLocation().Y, Z);
					FHitResult Hit;
					FCollisionQueryParams Q(SCENE_QUERY_STAT(KamraAudit), false, A);
					const bool bHit = World->LineTraceSingleByObjectType(Hit, At + F * 20.0f, At - F * 25.0f, FCollisionObjectQueryParams(ECC_WorldStatic), Q) && Cast<AStaticMeshActor>(Hit.GetActor());
					if (!bHit)
					{
						UE_LOG(LogKamra, Warning, TEXT("Audit: %s at (%.0f, %.0f, %.0f) has no wall behind it."), What, At.X, At.Y, At.Z);
						++Bad;
					}
					for (const TPair<FVector, FString>& Other : Hung)
					{
						if (FVector::Dist(Other.Key, A->GetActorLocation()) < 70.0f)
						{
							UE_LOG(LogKamra, Warning, TEXT("Audit: %s at (%.0f, %.0f) overlaps %s."), What, At.X, At.Y, *Other.Value);
							++Bad;
						}
					}
					Hung.Add({ A->GetActorLocation(), What });
				};
				for (TActorIterator<AKamraWatchingPortrait> It(World); It; ++It) { OnWall(*It, It->GetActorLocation().Z, TEXT("Portrait")); }
				for (TActorIterator<AKamraMirror> It(World); It; ++It) { OnWall(*It, It->GetActorLocation().Z, TEXT("Mirror")); }
				for (TActorIterator<AKamraBloodWriting> It(World); It; ++It) { OnWall(*It, It->GetActorLocation().Z, TEXT("Writing")); }
				for (TActorIterator<AKamraBleedingWall> It(World); It; ++It) { ++Checked; const FVector L = It->GetActorLocation(); FHitResult H;
					if (!World->LineTraceSingleByObjectType(H, L + It->GetActorForwardVector() * 20.0f + FVector(0, 0, 150), L - It->GetActorForwardVector() * 25.0f + FVector(0, 0, 150), FCollisionObjectQueryParams(ECC_WorldStatic)))
					{ UE_LOG(LogKamra, Warning, TEXT("Audit: bleeding wall at (%.0f, %.0f) has no wall."), L.X, L.Y); ++Bad; } }
				auto InRoom = [&](const FVector& P, bool bNotExit, const TCHAR* What)
				{
					++Checked;
					if (!Exp) { return; }
					int32 Cell = INDEX_NONE;
					for (int32 Index = 0; Index < Exp->Layout.Cells.Num(); ++Index)
					{
						const FVector C = AKamraExpedition::CellCentre(Exp->Layout.Cells[Index]);
						if (FMath::Abs(P.X - C.X) < AKamraExpedition::CellSize * 0.5f - 25.0f && FMath::Abs(P.Y - C.Y) < AKamraExpedition::CellSize * 0.5f - 25.0f) { Cell = Index; }
					}
					if (Cell == INDEX_NONE || (bNotExit && Cell == Exp->Layout.Exit))
					{
						UE_LOG(LogKamra, Warning, TEXT("Audit: %s at (%.0f, %.0f) is %s."), What, P.X, P.Y, Cell == INDEX_NONE ? TEXT("not inside any room") : TEXT("behind the locked exit"));
						++Bad;
					}
				};
				for (TActorIterator<AKamraSealPiece> It(World); It; ++It) { InRoom(It->GetActorLocation(), true, It->Role == EKamraSealPieceRole::Candle ? TEXT("Candle") : It->Role == EKamraSealPieceRole::Altar ? TEXT("Altar") : TEXT("Token")); }
				for (TActorIterator<AKamraRiddlePiece> It(World); It; ++It) { InRoom(It->GetActorLocation(), true, TEXT("Riddle piece")); }
				for (TActorIterator<AKamraWatcher> It(World); It; ++It) { InRoom(It->GetActorLocation(), false, TEXT("Figure")); }
				for (TActorIterator<AKamraPuzzle> It(World); It; ++It) { InRoom(It->GetActorLocation(), true, TEXT("Lock")); }
				for (TActorIterator<AKamraDocumentPickup> It(World); It; ++It) { InRoom(It->GetActorLocation(), true, TEXT("Page")); }
				UE_LOG(LogKamra, Display, TEXT("KamraAutoplay: audit %d things, %d out of place"), Checked, Bad);
				return Bad == 0;
			}
		default: OutName.Empty(); return true;
		}
	}

	if (Mode == TEXT("death"))
	{
		switch (Index)
		{
		case 0: OutName = TEXT("Setup: player, director, creature"); return Player && Inventory && Director && Director->Creature && GameMode;
		case 1: OutName = TEXT("Walk into the corridor"); Teleport(FVector(0, 1400, 0)); return true;
		case 2: OutName = TEXT("Creature wakes nearby and hunts");
			Director->Creature->Activate(FVector(0, 1750, 0));
			Director->Creature->Hunt();
			return Director->Creature->GetState() == EKamraCreatureState::Chase;
		case 3: OutName = TEXT("Stand still (it closes in)"); return true;
		case 4: OutName = TEXT("Stand still"); return true;
		case 5: OutName = TEXT("Stand still"); return true;
		case 6: OutName = TEXT("Caught: death sequence started"); return GameMode->IsPlayerDead();
		case 7: OutName = TEXT("Death recorded in profile");
			return UKamraProfileSubsystem::Get(this) && UKamraProfileSubsystem::Get(this)->GetProfile()->Deaths > 0;
		default: OutName.Empty(); return true;
		}
	}

	switch (Index)
	{
	case 0: OutName = TEXT("Setup: player, director, puzzle");
		return Player && Inventory && Director && Nursery && GameMode && Director->Triggers.Num() >= 4;
	case 1: OutName = TEXT("Arrive: the way in is open");
		{
			// Walkable path from the porch into the lobby: a capsule-sized sweep must not hit anything.
			FHitResult Hit;
			FCollisionQueryParams Params(TEXT("AutoplayEntrance"), false, Player);
			const bool bBlocked = World->SweepSingleByChannel(Hit, FVector(0, -1100, 100), FVector(0, -250, 100), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34.0f, 80.0f), Params);
			if (bBlocked)
			{
				UE_LOG(LogKamra, Warning, TEXT("Entrance blocked by %s at %s"), *GetNameSafe(Hit.GetActor()), *Hit.ImpactPoint.ToString());
			}
			if (!bBlocked)
			{
				Teleport(FVector(0, -300, 0));
			}
			return !bBlocked && FindTrigger(World, TEXT("EnteredLobby")) && FindTrigger(World, TEXT("EnteredLobby"))->HasFired();
		}
	case 2: OutName = TEXT("Entrance doors shut and locked");
		return Director->EntranceDoors.Num() == 2 && Director->EntranceDoors[0]->IsLocked() && !Director->EntranceDoors[0]->IsOpen();
	case 3: OutName = TEXT("Ring the bell");
		Use(Director->Bell);
		return Director->Bell && Director->Bell->GetUseCount() == 1;
	case 4: OutName = TEXT("Take the 312 key (Room 311)");
		Teleport(FVector(260, 1650, 0));
		Use(FindPickup(World, KamraTags::Item_Key_Room312));
		return Inventory->HasItemWithTag(KamraTags::Item_Key_Room312);
	case 5: OutName = TEXT("Unlock Room 312");
		Teleport(FVector(0, 2200, 0));
		Use(Director->Room312Door);
		return Director->Room312Door && !Director->Room312Door->IsLocked() && Director->Room312Door->IsOpen();
	case 6: OutName = TEXT("Collect the three toys");
		for (const FGameplayTag& Tag : TArray<FGameplayTag>{ KamraTags::Item_Toy_SpinningTop, KamraTags::Item_Toy_Block, KamraTags::Item_Toy_MusicBox })
		{
			Use(FindPickup(World, Tag));
		}
		return Inventory->HasItemWithTag(KamraTags::Item_Toy_SpinningTop) && Inventory->HasItemWithTag(KamraTags::Item_Toy_Block) && Inventory->HasItemWithTag(KamraTags::Item_Toy_MusicBox);
	case 7: OutName = TEXT("Return the toys to the shelf");
		Teleport(FVector(-330, 2063, 0));
		for (AKamraToySocket* Socket : Nursery->Sockets) { Use(Socket); }
		return Nursery->GetStage() == EKamraNurseryStage::ListenToWalls;
	case 8: OutName = TEXT("Knock: a solid wall first");
		for (AKamraKnockPanel* Panel : Nursery->Panels) { if (Panel && !Panel->bHollow) { Use(Panel); break; } }
		return Nursery->GetStage() == EKamraNurseryStage::ListenToWalls;
	case 9: OutName = TEXT("Knock on the hollow wall");
		for (AKamraKnockPanel* Panel : Nursery->Panels) { if (Panel && Panel->bHollow) { Use(Panel); } }
		return Nursery->GetStage() == EKamraNurseryStage::SecondExit && Nursery->SecretDoor && !Nursery->SecretDoor->IsHidden();
	case 10: OutName = TEXT("Through the second exit");
		Use(Nursery->SecretDoor);
		return Nursery->SecretDoor->IsOpen();
	case 11: OutName = TEXT("Every route is walkable (capsule sweeps)");
		{
			for (TActorIterator<AKamraDoor> It(World); It; ++It)
			{
				if (!It->IsLocked() && !It->IsHidden())
				{
					It->SetOpen(true, Player, /*bInstant*/ true);
				}
			}
			struct FRoute { const TCHAR* Name; FVector From; FVector To; };
			const FRoute Routes[] = {
				{ TEXT("lobby to corridor"), FVector(0, -250, 100), FVector(0, 650, 100) },
				{ TEXT("corridor"), FVector(0, 650, 100), FVector(0, 2400, 100) },
				{ TEXT("into 310"), FVector(0, 1000, 100), FVector(-260, 1000, 100) },
				{ TEXT("into 311"), FVector(0, 1600, 100), FVector(260, 1600, 100) },
				{ TEXT("into 312"), FVector(0, 2200, 100), FVector(-300, 2200, 100) },
				{ TEXT("through the second exit"), FVector(-300, 2200, 100), FVector(-800, 2200, 100) },
			};
			bool bAllClear = true;
			for (const FRoute& Route : Routes)
			{
				FHitResult Hit;
				FCollisionQueryParams Params(TEXT("AutoplayRoute"), false, Player);
				if (World->SweepSingleByChannel(Hit, Route.From, Route.To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30.0f, 70.0f), Params))
				{
					bAllClear = false;
					UE_LOG(LogKamra, Warning, TEXT("Route '%s' blocked by %s at %s"), Route.Name, *GetNameSafe(Hit.GetActor()), *Hit.ImpactPoint.ToString());
				}
			}
			return bAllClear;
		}
	case 12: OutName = TEXT("Take the photograph");
		Teleport(FVector(-800, 2200, 0));
		Use(Director->PhotoPickup);
		return Inventory->HasItemWithTag(KamraTags::Item_Evidence_Photograph1974) && Director->IsFinale();
	case 13: OutName = TEXT("Front doors unlatched");
		return !Director->EntranceDoors[0]->IsLocked();
	case 14: OutName = TEXT("Wait for the hunt (3 s)"); return true;
	case 15: OutName = TEXT("Wait"); return true;
	case 16: OutName = TEXT("Creature hunting");
		return Director->Creature && (Director->Creature->GetState() == EKamraCreatureState::Chase || Director->Creature->GetState() == EKamraCreatureState::Attack || Director->Creature->GetState() == EKamraCreatureState::Search || Director->Creature->GetState() == EKamraCreatureState::Investigate);
	case 17: OutName = TEXT("Escape through the front doors");
		Director->Creature->Deactivate(); // the autoplay does not run from it
		Teleport(FVector(0, -640, 0));
		return true;
	case 18: OutName = TEXT("Slice complete, evidence secured");
		{
			UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
			const bool bSecured = Profile && Profile->GetProfile()->SecuredEvidence.ContainsByPredicate([](const FKamraInventoryItem& Item) { return Item.ItemTag == KamraTags::Item_Evidence_Photograph1974; });
			return Profile && Profile->GetProfile()->bCompletedSlice && bSecured;
		}
	default: OutName.Empty(); return true;
	}
}

void AKamraAutoplay::Finish(bool bPassed, const FString& Detail)
{
	bDone = true;
	if (Mode == TEXT("story"))
	{
		UKamraRunSubsystem* Run = GetGameInstance()->GetSubsystem<UKamraRunSubsystem>();
		if (!bPassed && Run)
		{
			Run->bQAStoryAutoplay = false;
		}
		if (Run && Run->bQAStoryAutoplay && bPassed)
		{
			UE_LOG(LogKamra, Display, TEXT("KamraAutoplay story: level done, continuing"));
			return; // the next level continues the story
		}
	}
	if (bPassed)
	{
		UE_LOG(LogKamra, Display, TEXT("KamraAutoplay: PASS (%s)"), Mode.IsEmpty() ? TEXT("full run") : *Mode);
	}
	else
	{
		UE_LOG(LogKamra, Error, TEXT("KamraAutoplay: FAIL (%d steps; first: %s)"), Failures, *Detail);
	}
	if (bQuitWhenDone)
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->ConsoleCommand(TEXT("quit"));
		}
	}
}
