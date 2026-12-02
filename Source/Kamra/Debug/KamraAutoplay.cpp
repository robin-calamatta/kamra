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
				if (GameMode) { GameMode->HandleEnding(TEXT("Departure")); }
				return KamraAllEvidenceSecured(this);
			case 3: OutName = TEXT("(wait)"); return true;
			case 4: OutName = TEXT("Ending recorded");
				Run->bQAStoryAutoplay = false;
				return Profile->GetProfile()->Endings.Contains(TEXT("Departure"));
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
	case 12: OutName = TEXT("Take the 1974 photograph");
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
