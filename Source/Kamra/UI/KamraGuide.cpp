// KAMRA — direction: what to do next. See the header.

#include "UI/KamraGuide.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/KamraExpedition.h"
#include "Game/KamraHub.h"
#include "Game/KamraRun.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/KamraAdventure.h"
#include "Gameplay/KamraHorrorDirector.h"
#include "Gameplay/KamraNurseryPuzzle.h"
#include "Gameplay/KamraPuzzles.h"
#include "Gameplay/KamraStoryActors.h"
#include "Game/KamraStory.h"
#include "Interaction/KamraDoor.h"
#include "Interaction/KamraPickup.h"
#include "Inventory/KamraInventoryComponent.h"
#include "KamraGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraProfile.h"

#define LOCTEXT_NAMESPACE "KamraGuide"

namespace KamraGuideLocal
{
	constexpr float StoreyHeight = 360.0f;

	FKamraGuideStep Step(const TCHAR* Id, const FText& Text, const AActor* Target = nullptr, bool bSearch = false)
	{
		FKamraGuideStep S;
		S.Id = Id;
		S.Text = Text;
		S.bSearch = bSearch;
		if (Target)
		{
			S.bHasTarget = true;
			S.Target = Target->GetActorLocation();
		}
		return S;
	}

	/** The nearest live pickup whose item matches Tag (destroyed pickups have been taken). */
	const AKamraPickup* NearestPickup(UWorld* World, const FGameplayTag& Tag, const FVector& From)
	{
		const AKamraPickup* Best = nullptr;
		float BestDist = BIG_NUMBER;
		for (TActorIterator<AKamraPickup> It(World); It; ++It)
		{
			if (!IsValid(*It) || It->IsActorBeingDestroyed() || !It->GetItem().ItemTag.MatchesTag(Tag))
			{
				continue;
			}
			const float D = FVector::DistSquared(From, It->GetActorLocation());
			if (D < BestDist)
			{
				BestDist = D;
				Best = *It;
			}
		}
		return Best;
	}

	template <typename T>
	T* First(UWorld* World)
	{
		TActorIterator<T> It(World);
		return It ? *It : nullptr;
	}
}

FText FKamraGuide::FloorHint(float DeltaZ)
{
	const int32 Floors = FMath::RoundToInt(DeltaZ / KamraGuideLocal::StoreyHeight);
	switch (Floors)
	{
	case 0: return FText::GetEmpty();
	case 1: return LOCTEXT("Up1", "one floor up");
	case -1: return LOCTEXT("Down1", "one floor down");
	default: return Floors > 0 ? FText::Format(LOCTEXT("UpN", "{0} floors up"), Floors) : FText::Format(LOCTEXT("DownN", "{0} floors down"), -Floors);
	}
}

FKamraGuideStep FKamraGuide::Next(const UObject* WorldContext)
{
	using namespace KamraGuideLocal;
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!World || !Pawn)
	{
		return FKamraGuideStep();
	}
	if (AKamraAdventureState::Get(WorldContext))
	{
		return FKamraGuideStep(); // a guest room's nightmare shows its own objective
	}
	const FVector Here = Pawn->GetActorLocation();
	const UKamraInventoryComponent* Inventory = Pawn->FindComponentByClass<UKamraInventoryComponent>();
	auto Carrying = [Inventory](const FGameplayTag& Tag) { return Inventory && Inventory->HasItemWithTag(Tag); };

	// ---- An expedition: find what you came for, then the door with light under it.
	if (AKamraExpeditionExit* Exit = First<AKamraExpeditionExit>(World))
	{
		if (!Carrying(KamraTags::Item_Evidence))
		{
			if (const AKamraPickup* Evidence = NearestPickup(World, KamraTags::Item_Evidence, Here))
			{
				return Step(TEXT("ExpEvidence"), FText::Format(LOCTEXT("ExpEvidence", "Somewhere in these rooms: {0}. Find it, then get out."),
					Evidence->GetItem().DisplayName), Evidence, /*bSearch*/ true);
			}
		}
		return Step(TEXT("ExpExit"), LOCTEXT("ExpExit", "Get out: a door standing on its own, light under it."), Exit);
	}

	AKamraHorrorDirector* Director = First<AKamraHorrorDirector>(World);
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(WorldContext);
	if (!Director || !Profile || !Profile->GetProfile())
	{
		return FKamraGuideStep();
	}

	// ---- The first night: the key, Room 312, the toys, the wall, the photograph, out.
	if (!Profile->GetProfile()->bCompletedSlice)
	{
		const AActor* FrontDoor = Director->EntranceDoors.Num() > 0 ? Director->EntranceDoors[0].Get() : nullptr;
		if (Director->IsFinale())
		{
			return Step(TEXT("Escape"), LOCTEXT("Escape", "The front doors are open. Get out of the hotel."), FrontDoor);
		}
		// The power first (the lifts and the stair shutters need it): the note on the desk, the three fuses, the box.
		AKamraPuzzle* FuseBox = nullptr;
		for (TActorIterator<AKamraPuzzle> It(World); It; ++It)
		{
			if (It->Kind == EKamraPuzzleKind::FuseBox && It->PuzzleId == FName(TEXT("Power"))) { FuseBox = *It; break; }
		}
		if (FuseBox && !FuseBox->IsSolved())
		{
			for (TActorIterator<AKamraDocumentPickup> It(World); It; ++It)
			{
				if (It->DocumentId == FName(TEXT("PowerNote")) && !Profile->HasDiscovery(FKamraStory::ReadName(It->DocumentId)))
				{
					return Step(TEXT("PowerNote"), LOCTEXT("PowerNote", "There is a note for you on the front desk. Read it."), *It);
				}
			}
			const int32 Fuses = AKamraFuse::FusesFound(WorldContext);
			if (Fuses < 3)
			{
				const AKamraFuse* NearestFuse = nullptr;
				float Best = BIG_NUMBER;
				for (TActorIterator<AKamraFuse> It(World); It; ++It)
				{
					if (It->bDecoy || Profile->HasDiscovery(AKamraFuse::DiscoveryKey(It->Index))) { continue; }
					const float D = FVector::DistSquared(Here, It->GetActorLocation());
					if (D < Best) { Best = D; NearestFuse = *It; }
				}
				return Step(TEXT("Fuses"), FText::Format(LOCTEXT("Fuses", "Turn the power on. Find the three spare fuses ({0}/3): the kitchen dumbwaiter, laundry machine No. 3, a book in the library."), Fuses), NearestFuse);
			}
			return Step(TEXT("FuseBox"), LOCTEXT("FuseBox", "Put the three fuses in the yellow fuse box: service corridor, through the door at the far end of the ballroom."), FuseBox);
		}
		if (!Profile->HasDiscovery(TEXT("Room312Unlocked")))
		{
			if (!Carrying(KamraTags::Item_Key_Room312))
			{
				if (const AKamraPickup* Key = NearestPickup(World, KamraTags::Item_Key_Room312, Here))
				{
					return Step(TEXT("FindKey312"), LOCTEXT("FindKey312", "Find the key to Room 312."), Key);
				}
			}
			return Step(TEXT("Open312"), LOCTEXT("Open312", "Unlock Room 312."), Director->Room312Door.Get());
		}
		AKamraNurseryPuzzle* Nursery = Director->Nursery.Get();
		if (!Nursery)
		{
			return FKamraGuideStep();
		}
		switch (Nursery->GetStage())
		{
		case EKamraNurseryStage::ReturnToys:
		{
			const int32 Done = Nursery->GetToysReturned();
			if (Carrying(KamraTags::Item_Toy))
			{
				for (AKamraToySocket* Socket : Nursery->Sockets)
				{
					if (Socket && !Socket->IsFilled())
					{
						return Step(TEXT("PlaceToy"), FText::Format(LOCTEXT("PlaceToy", "Put the toy back on the shelf in Room 312 ({0}/3)."), Done), Socket);
					}
				}
			}
			return Step(TEXT("FindToys"), FText::Format(LOCTEXT("FindToys", "Three toys are missing from the shelf in Room 312 ({0}/3). Find them."), Done),
				NearestPickup(World, KamraTags::Item_Toy, Here));
		}
		case EKamraNurseryStage::ListenToWalls:
		{
			const AActor* Hollow = nullptr;
			for (AKamraKnockPanel* Panel : Nursery->Panels)
			{
				if (Panel && Panel->bHollow) { Hollow = Panel; break; }
			}
			return Step(TEXT("Knock"), LOCTEXT("Knock", "Something is scratching inside the walls of 312. Knock on the panels. Find the hollow one."), Hollow);
		}
		case EKamraNurseryStage::SecondExit:
			return Step(TEXT("SecondExit"), LOCTEXT("SecondExit", "There is a door in 312 that wasn't there before. Go through it."), Nursery->SecretDoor.Get());
		default:
			return Step(TEXT("Escape"), LOCTEXT("Escape", "The front doors are open. Get out of the hotel."), FrontDoor);
		}
	}

	// ---- The hotel between nights: the desk gives the keys; the register ends it.
	const UGameInstance* GI = World->GetGameInstance();
	const UKamraRunSubsystem* Run = GI ? GI->GetSubsystem<UKamraRunSubsystem>() : nullptr;
	if (Run && Run->NextChapter() == INDEX_NONE)
	{
		return Step(TEXT("Register"), LOCTEXT("Register", "Every piece is on the board. The register is open on the front desk."), First<AKamraRegister>(World));
	}
	if (Carrying(KamraTags::Item_Evidence))
	{
		return Step(TEXT("Secure"), LOCTEXT("Secure", "Bring what you found down to the lobby, where it will be safe."), First<AKamraAttendant>(World));
	}
	return Step(TEXT("Desk"), LOCTEXT("Desk", "The night manager at the front desk has a key for you."), First<AKamraAttendant>(World));
}

#undef LOCTEXT_NAMESPACE
