// KAMRA — Milestone 2 automation tests: interaction, inventory, pickups, doors, checkpoints.
// Spec: Docs/QA/AUTOMATION_SPECS.md. Run: Automation RunTests Kamra

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "Interaction/KamraDoor.h"
#include "Interaction/KamraInteractionComponent.h"
#include "Interaction/KamraPickup.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraCheckpointSubsystem.h"
#include "Save/KamraSaveGame.h"
#include "Tests/KamraTestHelpers.h"
#include "Tests/KamraTestInteractable.h"

namespace
{
	constexpr EAutomationTestFlags KamraTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** Fixture: a viewer at the origin looking down +X with an interaction component. */
	struct FInteractionFixture
	{
		FKamraTestWorld TestWorld;
		AActor* Viewer = nullptr;
		UKamraInteractionComponent* Interaction = nullptr;

		FInteractionFixture()
		{
			Viewer = TestWorld.SpawnHolder(FVector::ZeroVector, FRotator::ZeroRotator);
			Interaction = FKamraTestWorld::AddComponent<UKamraInteractionComponent>(Viewer);
			Interaction->InteractionRange = 200.0f;
		}

		AKamraTestInteractable* SpawnTarget(const FVector& Location)
		{
			AKamraTestInteractable* Target = TestWorld.Spawn<AKamraTestInteractable>(Location);
			TestWorld.Tick();
			return Target;
		}
	};

	/** Spin a door until it stops moving (or give up after Seconds). */
	void SettleDoor(AKamraDoor* Door, float Seconds = 3.0f)
	{
		const float Dt = 1.0f / 60.0f;
		for (float T = 0.0f; T < Seconds && Door->IsMoving(); T += Dt)
		{
			Door->Tick(Dt);
		}
	}
}

// ---------------------------------------------------------------------------
// Interaction
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInteractionFindsTargetInRange, "Kamra.Interaction.Focus.FindsTargetInRange", KamraTestFlags)
bool FKamraInteractionFindsTargetInRange::RunTest(const FString& Parameters)
{
	FInteractionFixture F;
	UKamraTestListener* L = NewObject<UKamraTestListener>();
	F.Interaction->OnFocusChanged.AddDynamic(L, &UKamraTestListener::HandleFocus);
	AKamraTestInteractable* Target = F.SpawnTarget(FVector(100, 0, 0));
	F.Interaction->UpdateFocus();
	F.Interaction->UpdateFocus(); // a second update with the same target must not re-broadcast
	TestEqual(TEXT("Focused actor"), F.Interaction->GetFocusedActor(), static_cast<AActor*>(Target));
	TestEqual(TEXT("Focus events"), L->FocusEvents, 1);
	TestEqual(TEXT("SetInteractionFocus(true) calls"), Target->FocusCount, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInteractionIgnoresOutOfRange, "Kamra.Interaction.Focus.IgnoresTargetOutOfRange", KamraTestFlags)
bool FKamraInteractionIgnoresOutOfRange::RunTest(const FString& Parameters)
{
	FInteractionFixture F;
	F.SpawnTarget(FVector(300, 0, 0));
	F.Interaction->UpdateFocus();
	TestNull(TEXT("Focused actor"), F.Interaction->GetFocusedActor());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInteractionBlockedByGeometry, "Kamra.Interaction.Focus.BlockedByGeometry", KamraTestFlags)
bool FKamraInteractionBlockedByGeometry::RunTest(const FString& Parameters)
{
	FInteractionFixture F;
	F.SpawnTarget(FVector(150, 0, 0));

	// A plain blocking box between the viewer and the target.
	AActor* Wall = F.TestWorld.Spawn<AActor>(FVector(70, 0, 0));
	UBoxComponent* WallBox = NewObject<UBoxComponent>(Wall);
	WallBox->SetBoxExtent(FVector(5, 100, 100));
	WallBox->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Wall->SetRootComponent(WallBox);
	WallBox->RegisterComponent();
	Wall->SetActorLocation(FVector(70, 0, 0));
	F.TestWorld.Tick();

	F.Interaction->UpdateFocus();
	TestNull(TEXT("Focused actor"), F.Interaction->GetFocusedActor());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInteractionClearsWhenLookingAway, "Kamra.Interaction.Focus.ClearsWhenLookingAway", KamraTestFlags)
bool FKamraInteractionClearsWhenLookingAway::RunTest(const FString& Parameters)
{
	FInteractionFixture F;
	F.SpawnTarget(FVector(100, 0, 0));
	F.Interaction->UpdateFocus();
	TestNotNull(TEXT("Focused before turning"), F.Interaction->GetFocusedActor());

	UKamraTestListener* L = NewObject<UKamraTestListener>();
	F.Interaction->OnFocusChanged.AddDynamic(L, &UKamraTestListener::HandleFocus);
	F.Viewer->SetActorRotation(FRotator(0, 90, 0));
	F.Interaction->UpdateFocus();
	TestNull(TEXT("Focused after turning"), F.Interaction->GetFocusedActor());
	TestEqual(TEXT("OnFocusChanged fired"), L->FocusEvents, 1);
	TestFalse(TEXT("OnFocusChanged reported null"), L->LastFocus.IsValid());
	TestTrue(TEXT("Prompt empty"), F.Interaction->GetFocusedPrompt().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInteractionPromptFromInteractable, "Kamra.Interaction.Prompt.TextFromInteractable", KamraTestFlags)
bool FKamraInteractionPromptFromInteractable::RunTest(const FString& Parameters)
{
	FInteractionFixture F;
	F.SpawnTarget(FVector(100, 0, 0));
	F.Interaction->UpdateFocus();
	TestEqual(TEXT("Prompt"), F.Interaction->GetFocusedPrompt().ToString(), FString(TEXT("Open")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInteractionHiddenWhenCannotInteract, "Kamra.Interaction.Prompt.HiddenWhenCannotInteract", KamraTestFlags)
bool FKamraInteractionHiddenWhenCannotInteract::RunTest(const FString& Parameters)
{
	FInteractionFixture F;
	AKamraTestInteractable* Target = F.SpawnTarget(FVector(100, 0, 0));
	Target->bCanInteract = false;
	F.Interaction->UpdateFocus();
	TestNull(TEXT("Not focused"), F.Interaction->GetFocusedActor());
	TestTrue(TEXT("Prompt empty"), F.Interaction->GetFocusedPrompt().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInteractionCallsFocusedOnce, "Kamra.Interaction.Interact.CallsFocusedOnce", KamraTestFlags)
bool FKamraInteractionCallsFocusedOnce::RunTest(const FString& Parameters)
{
	FInteractionFixture F;
	AKamraTestInteractable* Target = F.SpawnTarget(FVector(100, 0, 0));
	F.Interaction->UpdateFocus();
	TestTrue(TEXT("TryInteract returned true"), F.Interaction->TryInteract());
	TestEqual(TEXT("Interact count"), Target->InteractCount, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInteractionNoTargetIsNoOp, "Kamra.Interaction.Interact.NoTargetIsNoOp", KamraTestFlags)
bool FKamraInteractionNoTargetIsNoOp::RunTest(const FString& Parameters)
{
	FInteractionFixture F;
	F.Interaction->UpdateFocus();
	TestFalse(TEXT("TryInteract returned false"), F.Interaction->TryInteract());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInteractionRespectsCanInteract, "Kamra.Interaction.Interact.RespectsCanInteract", KamraTestFlags)
bool FKamraInteractionRespectsCanInteract::RunTest(const FString& Parameters)
{
	FInteractionFixture F;
	AKamraTestInteractable* Target = F.SpawnTarget(FVector(100, 0, 0));
	F.Interaction->SetFocusedActor(Target);
	Target->bCanInteract = false;
	TestFalse(TEXT("TryInteract returned false"), F.Interaction->TryInteract());
	TestEqual(TEXT("Interact count"), Target->InteractCount, 0);
	return true;
}

// ---------------------------------------------------------------------------
// Inventory
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInventoryNewItemCreatesSlot, "Kamra.Inventory.Add.NewItemCreatesSlot", KamraTestFlags)
bool FKamraInventoryNewItemCreatesSlot::RunTest(const FString& Parameters)
{
	UKamraInventoryComponent* Inventory = NewObject<UKamraInventoryComponent>();
	UKamraTestListener* L = NewObject<UKamraTestListener>();
	Inventory->OnInventoryChanged.AddDynamic(L, &UKamraTestListener::HandleInventory);

	TestTrue(TEXT("Added"), Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Room 312 key"))));
	TestTrue(TEXT("HasItemWithTag"), Inventory->HasItemWithTag(KamraTags::Item_Key_Room312));
	TestEqual(TEXT("Quantity"), Inventory->GetQuantity(KamraTags::Item_Key_Room312), 1);
	TestEqual(TEXT("Change events"), L->InventoryEvents, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInventoryStackableIncrements, "Kamra.Inventory.Add.StackableIncrements", KamraTestFlags)
bool FKamraInventoryStackableIncrements::RunTest(const FString& Parameters)
{
	UKamraInventoryComponent* Inventory = NewObject<UKamraInventoryComponent>();
	const FKamraInventoryItem Noisemaker = KamraTest::MakeItem(KamraTags::Item_Tool_Noisemaker, TEXT("Noisemaker"), false, /*bStackable*/ true);
	Inventory->AddItem(Noisemaker);
	Inventory->AddItem(Noisemaker);
	TestEqual(TEXT("Slots"), Inventory->GetItems().Num(), 1);
	TestEqual(TEXT("Quantity"), Inventory->GetQuantity(KamraTags::Item_Tool_Noisemaker), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInventoryNonStackableSeparateSlots, "Kamra.Inventory.Add.NonStackableSeparateSlots", KamraTestFlags)
bool FKamraInventoryNonStackableSeparateSlots::RunTest(const FString& Parameters)
{
	UKamraInventoryComponent* Inventory = NewObject<UKamraInventoryComponent>();
	const FKamraInventoryItem Key = KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Key"));
	Inventory->AddItem(Key);
	Inventory->AddItem(Key);
	TestEqual(TEXT("Slots (documented rule: non-stackables take separate slots)"), Inventory->GetItems().Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInventoryRefusedWhenFull, "Kamra.Inventory.Add.RefusedWhenFull", KamraTestFlags)
bool FKamraInventoryRefusedWhenFull::RunTest(const FString& Parameters)
{
	UKamraInventoryComponent* Inventory = NewObject<UKamraInventoryComponent>();
	Inventory->MaxSlots = 1;
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Key")));
	TestFalse(TEXT("Second add refused"), Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Evidence_Photograph1974, TEXT("Photo"), true)));
	TestEqual(TEXT("Slots unchanged"), Inventory->GetItems().Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInventoryInvalidItemRejected, "Kamra.Inventory.Add.NullItemRejected", KamraTestFlags)
bool FKamraInventoryInvalidItemRejected::RunTest(const FString& Parameters)
{
	UKamraInventoryComponent* Inventory = NewObject<UKamraInventoryComponent>();
	TestFalse(TEXT("Item without a tag rejected"), Inventory->AddItem(FKamraInventoryItem()));
	TestFalse(TEXT("Null data rejected"), Inventory->AddItemData(nullptr));
	TestEqual(TEXT("Empty"), Inventory->GetItems().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInventoryRemoveDecrements, "Kamra.Inventory.Remove.DecrementsAndRemovesSlotAtZero", KamraTestFlags)
bool FKamraInventoryRemoveDecrements::RunTest(const FString& Parameters)
{
	UKamraInventoryComponent* Inventory = NewObject<UKamraInventoryComponent>();
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Tool_Noisemaker, TEXT("Noisemaker"), false, true, 2));
	TestTrue(TEXT("Remove 1"), Inventory->RemoveItemByTag(KamraTags::Item_Tool_Noisemaker, 1));
	TestEqual(TEXT("Quantity 1"), Inventory->GetQuantity(KamraTags::Item_Tool_Noisemaker), 1);
	TestTrue(TEXT("Remove last"), Inventory->RemoveItemByTag(KamraTags::Item_Tool_Noisemaker, 1));
	TestFalse(TEXT("Gone"), Inventory->HasItemWithTag(KamraTags::Item_Tool_Noisemaker));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInventoryRemoveMissingIsNoOp, "Kamra.Inventory.Remove.MissingItemIsNoOp", KamraTestFlags)
bool FKamraInventoryRemoveMissingIsNoOp::RunTest(const FString& Parameters)
{
	UKamraInventoryComponent* Inventory = NewObject<UKamraInventoryComponent>();
	UKamraTestListener* L = NewObject<UKamraTestListener>();
	Inventory->OnInventoryChanged.AddDynamic(L, &UKamraTestListener::HandleInventory);
	TestFalse(TEXT("Remove returns false"), Inventory->RemoveItemByTag(KamraTags::Item_Key_Room312, 1));
	TestEqual(TEXT("No change event"), L->InventoryEvents, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInventoryQueryByTag, "Kamra.Inventory.Query.ByGameplayTag", KamraTestFlags)
bool FKamraInventoryQueryByTag::RunTest(const FString& Parameters)
{
	UKamraInventoryComponent* Inventory = NewObject<UKamraInventoryComponent>();
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Key")));
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Evidence_Photograph1974, TEXT("Photograph"), true));

	TestTrue(TEXT("Parent tag Item.Key matches the Room 312 key"), Inventory->HasItemWithTag(KamraTags::Item_Key));
	TestTrue(TEXT("Parent tag Item.Evidence matches the photograph"), Inventory->HasItemWithTag(KamraTags::Item_Evidence));
	const TArray<FKamraInventoryItem> Evidence = Inventory->GetEvidence();
	TestEqual(TEXT("Only one evidence item"), Evidence.Num(), 1);
	if (Evidence.Num() == 1)
	{
		TestEqual(TEXT("It's the photograph"), Evidence[0].ItemTag, FGameplayTag(KamraTags::Item_Evidence_Photograph1974));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraInventoryClearKeepsEvidence, "Kamra.Inventory.Clear.KeepEvidenceOption", KamraTestFlags)
bool FKamraInventoryClearKeepsEvidence::RunTest(const FString& Parameters)
{
	UKamraInventoryComponent* Inventory = NewObject<UKamraInventoryComponent>();
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Key")));
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Evidence_Photograph1974, TEXT("Photograph"), true));
	Inventory->ClearItems(/*bKeepEvidence*/ true);
	TestEqual(TEXT("One item left"), Inventory->GetItems().Num(), 1);
	TestTrue(TEXT("Evidence kept"), Inventory->HasItemWithTag(KamraTags::Item_Evidence));
	Inventory->ClearItems(false);
	TestEqual(TEXT("Empty"), Inventory->GetItems().Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------
// Pickups
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraPickupMovesToInventory, "Kamra.Inventory.Pickup.WorldItemMovesToInventory", KamraTestFlags)
bool FKamraPickupMovesToInventory::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	AActor* Player = W.SpawnHolder();
	AKamraPickup* Pickup = W.Spawn<AKamraPickup>(FVector(100, 0, 0));
	Pickup->Item = KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Room 312 key"));

	TestEqual(TEXT("Prompt"), IInteractable::Execute_GetInteractionPrompt(Pickup, Player).ToString(), FString(TEXT("Take Room 312 key")));
	IInteractable::Execute_Interact(Pickup, Player);

	const UKamraInventoryComponent* Inventory = Player->FindComponentByClass<UKamraInventoryComponent>();
	TestTrue(TEXT("Key in inventory"), Inventory->HasItemWithTag(KamraTags::Item_Key_Room312));
	TestTrue(TEXT("Pickup destroyed"), !IsValid(Pickup) || Pickup->IsActorBeingDestroyed());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraPickupRefusedLeavesItem, "Kamra.Inventory.Pickup.RefusedLeavesWorldItem", KamraTestFlags)
bool FKamraPickupRefusedLeavesItem::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	AActor* Player = W.SpawnHolder();
	UKamraInventoryComponent* Inventory = Player->FindComponentByClass<UKamraInventoryComponent>();
	Inventory->MaxSlots = 1;
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Tool_Noisemaker, TEXT("Noisemaker")));

	AKamraPickup* Pickup = W.Spawn<AKamraPickup>(FVector(100, 0, 0));
	Pickup->Item = KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Room 312 key"));
	IInteractable::Execute_Interact(Pickup, Player);

	TestFalse(TEXT("Key not added"), Inventory->HasItemWithTag(KamraTags::Item_Key_Room312));
	TestTrue(TEXT("Pickup still there"), IsValid(Pickup) && !Pickup->IsActorBeingDestroyed());
	TestTrue(TEXT("Still interactable"), IInteractable::Execute_CanInteract(Pickup, Player));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraPickupNoDoubleCollect, "Kamra.Inventory.Pickup.NoDoubleCollect", KamraTestFlags)
bool FKamraPickupNoDoubleCollect::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	AActor* Player = W.SpawnHolder();
	UKamraInteractionComponent* Interaction = FKamraTestWorld::AddComponent<UKamraInteractionComponent>(Player);
	AKamraPickup* Pickup = W.Spawn<AKamraPickup>(FVector(100, 0, 0));
	Pickup->Item = KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Room 312 key"));

	Interaction->SetFocusedActor(Pickup);
	Interaction->TryInteract();
	Interaction->TryInteract();
	TestEqual(TEXT("Quantity"), Player->FindComponentByClass<UKamraInventoryComponent>()->GetQuantity(KamraTags::Item_Key_Room312), 1);
	return true;
}

// ---------------------------------------------------------------------------
// Doors
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraDoorInteractOpens, "Kamra.Door.Unlocked.InteractOpens", KamraTestFlags)
bool FKamraDoorInteractOpens::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	AActor* Player = W.SpawnHolder(FVector(0, -150, 0));
	AKamraDoor* Door = W.Spawn<AKamraDoor>();
	UKamraTestListener* L = NewObject<UKamraTestListener>();
	Door->OnDoorStateChanged.AddDynamic(L, &UKamraTestListener::HandleDoorState);

	TestEqual(TEXT("Prompt closed"), IInteractable::Execute_GetInteractionPrompt(Door, Player).ToString(), Door->OpenPrompt.ToString());
	IInteractable::Execute_Interact(Door, Player);
	SettleDoor(Door);
	TestTrue(TEXT("Open"), Door->IsOpen());
	TestEqual(TEXT("State events"), L->DoorStateEvents, 1);
	TestTrue(TEXT("Swung fully"), FMath::IsNearlyEqual(FMath::Abs(Door->GetCurrentAngle()), Door->OpenAngle, 0.01f));
	TestTrue(TEXT("Swung away from the player (player on -Y, leaf swings to +Y)"), Door->GetCurrentAngle() > 0.0f);
	TestEqual(TEXT("Prompt open"), IInteractable::Execute_GetInteractionPrompt(Door, Player).ToString(), Door->ClosePrompt.ToString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraDoorInteractTogglesClosed, "Kamra.Door.Unlocked.InteractTogglesClosed", KamraTestFlags)
bool FKamraDoorInteractTogglesClosed::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	AActor* Player = W.SpawnHolder(FVector(0, -150, 0));
	AKamraDoor* Door = W.Spawn<AKamraDoor>();
	Door->SetOpen(true, Player, /*bInstant*/ true);
	IInteractable::Execute_Interact(Door, Player);
	SettleDoor(Door);
	TestFalse(TEXT("Closed"), Door->IsOpen());
	TestTrue(TEXT("Angle back to zero"), FMath::IsNearlyZero(Door->GetCurrentAngle(), 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraDoorLockedStaysClosed, "Kamra.Door.Locked.StaysClosedWithoutKey", KamraTestFlags)
bool FKamraDoorLockedStaysClosed::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	AActor* Player = W.SpawnHolder(FVector(0, -150, 0));
	AKamraDoor* Door = W.Spawn<AKamraDoor>();
	Door->bLocked = true;
	Door->RequiredKeyTag = KamraTags::Item_Key_Room312;
	UKamraTestListener* L = NewObject<UKamraTestListener>();
	Door->OnLockedAttempt.AddDynamic(L, &UKamraTestListener::HandleLockedAttempt);

	TestEqual(TEXT("Prompt"), IInteractable::Execute_GetInteractionPrompt(Door, Player).ToString(), Door->LockedPrompt.ToString());
	IInteractable::Execute_Interact(Door, Player);
	SettleDoor(Door);
	TestTrue(TEXT("Still locked"), Door->IsLocked());
	TestFalse(TEXT("Still closed"), Door->IsOpen());
	TestEqual(TEXT("Locked attempt event"), L->LockedAttempts, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraDoorRejectsWrongKey, "Kamra.Door.Locked.RejectsWrongKey", KamraTestFlags)
bool FKamraDoorRejectsWrongKey::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	AActor* Player = W.SpawnHolder(FVector(0, -150, 0));
	UKamraInventoryComponent* Inventory = Player->FindComponentByClass<UKamraInventoryComponent>();
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Evidence_Photograph1974, TEXT("Photograph"), true));

	AKamraDoor* Door = W.Spawn<AKamraDoor>();
	Door->bLocked = true;
	Door->RequiredKeyTag = KamraTags::Item_Key_Room312;
	Door->bConsumeKey = true;
	IInteractable::Execute_Interact(Door, Player);

	TestTrue(TEXT("Still locked"), Door->IsLocked());
	TestEqual(TEXT("Other item not consumed"), Inventory->GetItems().Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraDoorUnlocksWithKey, "Kamra.Door.Locked.UnlocksWithKey", KamraTestFlags)
bool FKamraDoorUnlocksWithKey::RunTest(const FString& Parameters)
{
	for (const bool bConsume : { false, true })
	{
		FKamraTestWorld W;
		AActor* Player = W.SpawnHolder(FVector(0, -150, 0));
		UKamraInventoryComponent* Inventory = Player->FindComponentByClass<UKamraInventoryComponent>();
		Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Room 312 key")));

		AKamraDoor* Door = W.Spawn<AKamraDoor>();
		Door->bLocked = true;
		Door->RequiredKeyTag = KamraTags::Item_Key_Room312;
		Door->bConsumeKey = bConsume;

		TestEqual(TEXT("Prompt offers unlock"), IInteractable::Execute_GetInteractionPrompt(Door, Player).ToString(), Door->UnlockPrompt.ToString());
		IInteractable::Execute_Interact(Door, Player);
		SettleDoor(Door);

		TestFalse(TEXT("Unlocked"), Door->IsLocked());
		TestTrue(TEXT("Opened"), Door->IsOpen());
		TestEqual(bConsume ? TEXT("Key consumed") : TEXT("Key kept"), Inventory->HasItemWithTag(KamraTags::Item_Key_Room312), !bConsume);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraDoorSpamNoBrokenState, "Kamra.Door.Spam.NoBrokenState", KamraTestFlags)
bool FKamraDoorSpamNoBrokenState::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	AActor* Player = W.SpawnHolder(FVector(0, -150, 0));
	AKamraDoor* Door = W.Spawn<AKamraDoor>();

	for (int32 Index = 0; Index < 20; ++Index)
	{
		IInteractable::Execute_Interact(Door, Player);
		Door->Tick(1.0f / 60.0f);
	}
	SettleDoor(Door);

	const float Expected = Door->IsOpen() ? Door->GetTargetAngle() : 0.0f;
	TestFalse(TEXT("Settled"), Door->IsMoving());
	TestTrue(TEXT("Angle matches state"), FMath::IsNearlyEqual(Door->GetCurrentAngle(), Expected, 0.01f));
	TestTrue(TEXT("Open angle is a full swing"), !Door->IsOpen() || FMath::IsNearlyEqual(FMath::Abs(Expected), Door->OpenAngle, 0.01f));
	return true;
}

// ---------------------------------------------------------------------------
// Save / checkpoint
// ---------------------------------------------------------------------------

namespace
{
	const FString TestSlot = TEXT("KamraTest_Checkpoint");

	UKamraCheckpointSubsystem* MakeCheckpoints()
	{
		// Subsystems must live inside a game instance (ClassWithin).
		UGameInstance* GameInstance = NewObject<UGameInstance>(GetTransientPackage());
		UKamraCheckpointSubsystem* Checkpoints = NewObject<UKamraCheckpointSubsystem>(GameInstance);
		Checkpoints->SlotName = TestSlot;
		return Checkpoints;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraSaveRoundTripPlayer, "Kamra.Save.RoundTrip.PlayerTransformAndInventory", KamraTestFlags)
bool FKamraSaveRoundTripPlayer::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	APawn* Player = W.SpawnHolder<APawn>(FVector(100, 200, 50), FRotator(0, 90, 0));
	UKamraInventoryComponent* Inventory = Player->FindComponentByClass<UKamraInventoryComponent>();
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Key")));
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Tool_Noisemaker, TEXT("Bottle"), false, true, 2));
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Evidence_Photograph1974, TEXT("Photo"), true));

	UKamraCheckpointSubsystem* Checkpoints = MakeCheckpoints();
	TestTrue(TEXT("Saved"), Checkpoints->SaveCheckpoint(Player));
	TestTrue(TEXT("Slot exists"), Checkpoints->HasCheckpoint());

	Player->SetActorLocationAndRotation(FVector(-500, 0, 0), FRotator(0, -45, 0));
	Inventory->ClearItems();

	TestTrue(TEXT("Loaded"), Checkpoints->LoadCheckpoint(Player));
	TestTrue(TEXT("Location restored"), Player->GetActorLocation().Equals(FVector(100, 200, 50), 0.1f));
	TestTrue(TEXT("Yaw restored"), FMath::IsNearlyEqual(Player->GetActorRotation().Yaw, 90.0f, 0.1f));
	TestEqual(TEXT("Slots restored"), Inventory->GetItems().Num(), 3);
	TestEqual(TEXT("Stack restored"), Inventory->GetQuantity(KamraTags::Item_Tool_Noisemaker), 2);
	TestEqual(TEXT("Evidence restored"), Inventory->GetEvidence().Num(), 1);

	Checkpoints->DeleteCheckpoint();
	TestFalse(TEXT("Slot deleted"), Checkpoints->HasCheckpoint());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraSaveRoundTripDoors, "Kamra.Save.RoundTrip.DoorStates", KamraTestFlags)
bool FKamraSaveRoundTripDoors::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	APawn* Player = W.SpawnHolder<APawn>(FVector(0, -150, 0));
	AKamraDoor* OpenDoor = W.Spawn<AKamraDoor>(FVector(0, 0, 0));
	AKamraDoor* ClosedDoor = W.Spawn<AKamraDoor>(FVector(500, 0, 0));
	AKamraDoor* LockedDoor = W.Spawn<AKamraDoor>(FVector(1000, 0, 0));
	OpenDoor->SetOpen(true, Player, true);
	LockedDoor->Lock();

	UKamraCheckpointSubsystem* Checkpoints = MakeCheckpoints();
	TestTrue(TEXT("Saved"), Checkpoints->SaveCheckpoint(Player));

	OpenDoor->SetOpen(false, nullptr, true);
	ClosedDoor->SetOpen(true, nullptr, true);
	LockedDoor->Unlock();
	LockedDoor->SetOpen(true, nullptr, true);

	TestTrue(TEXT("Loaded"), Checkpoints->LoadCheckpoint(Player));
	TestTrue(TEXT("Open door open"), OpenDoor->IsOpen());
	TestFalse(TEXT("Closed door closed"), ClosedDoor->IsOpen());
	TestTrue(TEXT("Locked door locked"), LockedDoor->IsLocked());
	TestFalse(TEXT("Locked door closed"), LockedDoor->IsOpen());

	Checkpoints->DeleteCheckpoint();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraSaveTakenPickupsStayTaken, "Kamra.Save.RoundTrip.CollectedPickupsStayCollected", KamraTestFlags)
bool FKamraSaveTakenPickupsStayTaken::RunTest(const FString& Parameters)
{
	FKamraTestWorld W;
	APawn* Player = W.SpawnHolder<APawn>();
	AKamraPickup* Pickup = W.Spawn<AKamraPickup>(FVector(100, 0, 0));
	const FName PickupName = Pickup->GetFName();

	UKamraCheckpointSubsystem* Checkpoints = MakeCheckpoints();
	Checkpoints->NotePickupTaken(PickupName);
	UKamraSaveGame* Save = Checkpoints->CaptureState(Player);
	TestTrue(TEXT("Save lists the pickup"), Save && Save->TakenPickups.Contains(PickupName));

	TestTrue(TEXT("Applied"), Checkpoints->ApplyState(Save, Player));
	TestTrue(TEXT("Pickup removed on load"), !IsValid(Pickup) || Pickup->IsActorBeingDestroyed());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraSaveMissingSlot, "Kamra.Save.Load.MissingSlotFailsGracefully", KamraTestFlags)
bool FKamraSaveMissingSlot::RunTest(const FString& Parameters)
{
	UKamraCheckpointSubsystem* Checkpoints = MakeCheckpoints();
	Checkpoints->SlotName = TEXT("KamraTest_DoesNotExist");
	Checkpoints->DeleteCheckpoint();
	TestFalse(TEXT("No checkpoint"), Checkpoints->HasCheckpoint());
	TestFalse(TEXT("Load fails"), Checkpoints->LoadCheckpoint(nullptr));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraSaveVersionField, "Kamra.Save.Version.FieldPresent", KamraTestFlags)
bool FKamraSaveVersionField::RunTest(const FString& Parameters)
{
	UKamraSaveGame* Save = NewObject<UKamraSaveGame>();
	TestEqual(TEXT("Version"), Save->Version, UKamraSaveGame::CurrentVersion);

	Save->Version = UKamraSaveGame::CurrentVersion + 1;
	UKamraCheckpointSubsystem* Checkpoints = MakeCheckpoints();
	TestFalse(TEXT("Newer versions refused"), Checkpoints->ApplyState(Save, nullptr));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
