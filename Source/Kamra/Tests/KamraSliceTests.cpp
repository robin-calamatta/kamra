// KAMRA — vertical slice automation tests: noise, waypoints, hiding, the Stiltwalker, the nursery puzzle,
// hybrid permadeath (profile), menus, title variations, the bottle and event triggers.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AI/KamraStiltwalker.h"
#include "AI/KamraWaypointGraph.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Character.h"
#include "Gameplay/KamraEventActors.h"
#include "Gameplay/KamraClock.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Gameplay/KamraNoiseSubsystem.h"
#include "Gameplay/KamraNurseryPuzzle.h"
#include "Gameplay/KamraThrownBottle.h"
#include "Interaction/KamraDoor.h"
#include "Save/KamraProfile.h"
#include "Tests/KamraTestHelpers.h"
#include "Tests/KamraTestInteractable.h"
#include "Title/KamraTitle.h"
#include "UI/KamraMenu.h"

namespace
{
	constexpr EAutomationTestFlags SliceFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	UKamraProfileSubsystem* MakeProfile()
	{
		UGameInstance* GameInstance = NewObject<UGameInstance>(GetTransientPackage());
		UKamraProfileSubsystem* Profile = NewObject<UKamraProfileSubsystem>(GameInstance);
		Profile->bPersist = false;
		return Profile;
	}

	template <typename T>
	T* SpawnDeferred(UWorld* World, const FVector& Location, TFunctionRef<void(T*)> Setup)
	{
		T* Actor = World->SpawnActorDeferred<T>(T::StaticClass(), FTransform(Location));
		Setup(Actor);
		Actor->FinishSpawning(FTransform(Location));
		return Actor;
	}

	/** A creature at the origin looking down +X, activated, with Target set. */
	struct FCreatureFixture
	{
		FKamraTestWorld TestWorld;
		AKamraStiltwalker* Creature = nullptr;
		ACharacter* Player = nullptr;

		FCreatureFixture(const FVector& PlayerLocation)
		{
			Creature = TestWorld.Spawn<AKamraStiltwalker>(FVector(0, 0, 200));
			Player = TestWorld.Spawn<ACharacter>(PlayerLocation);
			if (Creature)
			{
				Creature->Activate(FVector(0, 0, 0));
				Creature->SetActorRotation(FRotator::ZeroRotator);
				Creature->Target = Player;
			}
		}
	};
}

// ------------------------------------------------------------------ Noise

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraNoiseRadius, "Kamra.Noise.HeardOnlyWithinRadius", SliceFlags)
bool FKamraNoiseRadius::RunTest(const FString& Parameters)
{
	FKamraNoiseEvent Noise;
	Noise.Location = FVector::ZeroVector;
	Noise.Radius = 500.0f;
	TestTrue(TEXT("Inside"), UKamraNoiseSubsystem::CanHear(Noise, FVector(499, 0, 0)));
	TestFalse(TEXT("Outside"), UKamraNoiseSubsystem::CanHear(Noise, FVector(501, 0, 0)));
	TestTrue(TEXT("Sharper hearing"), UKamraNoiseSubsystem::CanHear(Noise, FVector(700, 0, 0), 1.5f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraBottleNoise, "Kamra.Tools.BottleShatterMakesNoise", SliceFlags)
bool FKamraBottleNoise::RunTest(const FString& Parameters)
{
	FKamraTestWorld TestWorld;
	UKamraNoiseSubsystem* Noise = TestWorld.World->GetSubsystem<UKamraNoiseSubsystem>();
	if (!TestNotNull(TEXT("Noise subsystem"), Noise))
	{
		return false;
	}
	const int32 Before = Noise->GetNoiseCount();
	AKamraThrownBottle* Bottle = TestWorld.Spawn<AKamraThrownBottle>(FVector(300, 0, 50));
	Bottle->Shatter();
	TestEqual(TEXT("One noise"), Noise->GetNoiseCount(), Before + 1);
	TestEqual(TEXT("Glass"), Noise->GetLastNoise().Kind, FName(TEXT("Glass")));
	TestTrue(TEXT("Loud"), Noise->GetLastNoise().Radius >= 1500.0f);
	return true;
}

// ------------------------------------------------------------------ Waypoints

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraWaypointPath, "Kamra.Waypoints.ShortestPathAndClosedZones", SliceFlags)
bool FKamraWaypointPath::RunTest(const FString& Parameters)
{
	FKamraWaypointGraph Graph;
	const int32 A = Graph.Add(FVector(0, 0, 0), TEXT("A"));
	const int32 B = Graph.Add(FVector(1000, 0, 0), TEXT("B"));
	const int32 C = Graph.Add(FVector(500, 100, 0), TEXT("C"), 1);
	const int32 D = Graph.Add(FVector(500, 2000, 0), TEXT("D"));
	Graph.Link(A, C);
	Graph.Link(C, B);
	Graph.Link(A, D);
	Graph.Link(D, B);

	TSet<int32> AllOpen = { 0, 1 };
	TSet<int32> OnlyZero = { 0 };
	TestEqual(TEXT("Short route through C"), Graph.FindPath(A, B, AllOpen), TArray<int32>({ A, C, B }));
	TestEqual(TEXT("Closed zone forces the long way"), Graph.FindPath(A, B, OnlyZero), TArray<int32>({ A, D, B }));
	TestEqual(TEXT("Nearest skips closed zones"), Graph.FindNearest(FVector(500, 90, 0), OnlyZero), A);
	TestEqual(TEXT("Same start and goal"), Graph.FindPath(B, B, AllOpen).Num(), 1);
	return true;
}

// ------------------------------------------------------------------ Hiding

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraHideEnterLeave, "Kamra.Hiding.EnterAndLeave", SliceFlags)
bool FKamraHideEnterLeave::RunTest(const FString& Parameters)
{
	FKamraTestWorld TestWorld;
	ACharacter* Player = TestWorld.Spawn<ACharacter>(FVector(0, 0, 100));
	AKamraHidingSpot* Spot = TestWorld.Spawn<AKamraHidingSpot>(FVector(500, 0, 0));
	Spot->ExitPoint->SetRelativeLocation(FVector(-150, 0, 0));

	TestTrue(TEXT("Can hide"), IInteractable::Execute_CanInteract(Spot, Player));
	IInteractable::Execute_Interact(Spot, Player);
	TestTrue(TEXT("Occupied"), Spot->IsOccupied());
	TestEqual(TEXT("FindSpotOf"), AKamraHidingSpot::FindSpotOf(Player), Spot);
	TestFalse(TEXT("No collision while hidden"), Player->GetActorEnableCollision());
	TestFalse(TEXT("Second spot refuses"), IInteractable::Execute_CanInteract(TestWorld.Spawn<AKamraHidingSpot>(FVector(900, 0, 0)), Player));

	Spot->bCompromised = true;
	Spot->Leave();
	TestFalse(TEXT("Empty"), Spot->IsOccupied());
	TestFalse(TEXT("Compromise cleared"), Spot->bCompromised);
	TestTrue(TEXT("Collision back"), Player->GetActorEnableCollision());
	TestTrue(TEXT("At exit point"), FVector::Dist2D(Player->GetActorLocation(), FVector(350, 0, 0)) < 1.0f);
	return true;
}

// ------------------------------------------------------------------ Stiltwalker

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraCreatureSight, "Kamra.Creature.SightRespectsHiding", SliceFlags)
bool FKamraCreatureSight::RunTest(const FString& Parameters)
{
	FCreatureFixture F(FVector(600, 0, 100));
	if (!TestNotNull(TEXT("Creature"), F.Creature) || !TestNotNull(TEXT("Player"), F.Player))
	{
		return false;
	}
	TestTrue(TEXT("Sees player in front"), F.Creature->CanSeeTarget());

	F.Player->SetActorLocation(FVector(-600, 0, 100));
	TestFalse(TEXT("Does not see behind (beyond close range)"), F.Creature->CanSeeTarget());

	F.Player->SetActorLocation(FVector(600, 0, 100));
	AKamraHidingSpot* Spot = F.TestWorld.Spawn<AKamraHidingSpot>(FVector(600, 0, 0));
	Spot->Enter(F.Player);
	TestFalse(TEXT("Hidden player unseen"), F.Creature->CanSeeTarget());
	Spot->bCompromised = true;
	TestTrue(TEXT("Seen if it watched them get in"), F.Creature->CanSeeTarget());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraCreatureHearing, "Kamra.Creature.InvestigatesNoise", SliceFlags)
bool FKamraCreatureHearing::RunTest(const FString& Parameters)
{
	FCreatureFixture F(FVector(-3000, 0, 100)); // far behind, unseen
	TestEqual(TEXT("Patrolling"), F.Creature->GetState(), EKamraCreatureState::Patrol);
	UKamraNoiseSubsystem::Report(F.TestWorld.World, FVector(400, 300, 0), 800.0f, nullptr, TEXT("Glass"));
	TestEqual(TEXT("Investigating"), F.Creature->GetState(), EKamraCreatureState::Investigate);

	FCreatureFixture Far(FVector(-3000, 0, 100));
	UKamraNoiseSubsystem::Report(Far.TestWorld.World, FVector(5000, 0, 0), 800.0f, nullptr, TEXT("Footstep"));
	TestEqual(TEXT("Too far to hear"), Far.Creature->GetState(), EKamraCreatureState::Patrol);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraCreatureAwareness, "Kamra.Creature.ChasesAfterAwarenessFills", SliceFlags)
bool FKamraCreatureAwareness::RunTest(const FString& Parameters)
{
	FCreatureFixture F(FVector(900, 0, 100));
	// A glimpse is not enough...
	F.Creature->Think(0.1f);
	TestTrue(TEXT("Not chasing after a glimpse"), F.Creature->GetState() != EKamraCreatureState::Chase);
	TestTrue(TEXT("Awareness rising"), F.Creature->GetAwareness() > 0.0f);
	// ...but holding its gaze is.
	for (int32 Step = 0; Step < 40 && F.Creature->GetState() != EKamraCreatureState::Chase; ++Step)
	{
		F.Creature->Think(0.05f);
	}
	TestEqual(TEXT("Chasing"), F.Creature->GetState(), EKamraCreatureState::Chase);
	TestTrue(TEXT("Closer targets are noticed faster"), F.Creature->AwarenessRate(200.0f) > F.Creature->AwarenessRate(1500.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraCreatureCatch, "Kamra.Creature.CatchesWithinReach", SliceFlags)
bool FKamraCreatureCatch::RunTest(const FString& Parameters)
{
	FCreatureFixture F(FVector(100, 0, 100));
	UKamraTestListener* Listener = NewObject<UKamraTestListener>();
	F.Creature->OnCaughtPlayer.AddDynamic(Listener, &UKamraTestListener::HandleActor);
	F.Creature->Hunt();
	F.Creature->Think(0.05f);
	TestEqual(TEXT("Attack"), F.Creature->GetState(), EKamraCreatureState::Attack);
	TestEqual(TEXT("Caught broadcast once"), Listener->ActorEvents, 1);
	return true;
}

// ------------------------------------------------------------------ Nursery

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraNurseryFlow, "Kamra.Nursery.ToysThenHollowWallRevealsExit", SliceFlags)
bool FKamraNurseryFlow::RunTest(const FString& Parameters)
{
	FKamraTestWorld TestWorld;
	AActor* Player = TestWorld.SpawnHolder(FVector(0, 0, 0));
	UKamraInventoryComponent* Inventory = Player->FindComponentByClass<UKamraInventoryComponent>();

	TArray<AKamraToySocket*> Sockets;
	const FGameplayTag Tags[] = { KamraTags::Item_Toy_SpinningTop, KamraTags::Item_Toy_Block, KamraTags::Item_Toy_MusicBox };
	for (int32 Index = 0; Index < 3; ++Index)
	{
		AKamraToySocket* Socket = TestWorld.Spawn<AKamraToySocket>(FVector(100, Index * 30.0f, 100));
		Socket->RequiredTag = Tags[Index];
		Sockets.Add(Socket);
	}
	AKamraKnockPanel* Solid = TestWorld.Spawn<AKamraKnockPanel>(FVector(200, 0, 100));
	AKamraKnockPanel* Hollow = TestWorld.Spawn<AKamraKnockPanel>(FVector(-200, 0, 100));
	Hollow->bHollow = true;
	AKamraDoor* Exit = TestWorld.Spawn<AKamraDoor>(FVector(-200, 0, 0));
	AActor* Patch = TestWorld.Spawn<AKamraTestInteractable>(FVector(-200, 0, 100));

	AKamraNurseryPuzzle* Puzzle = SpawnDeferred<AKamraNurseryPuzzle>(TestWorld.World, FVector::ZeroVector, [&](AKamraNurseryPuzzle* P)
	{
		for (AKamraToySocket* Socket : Sockets) { P->Sockets.Add(Socket); }
		P->Panels = { Solid, Hollow };
		P->SecretDoor = Exit;
		P->HideOnReveal = { Patch };
	});

	TestEqual(TEXT("Starts at ReturnToys"), Puzzle->GetStage(), EKamraNurseryStage::ReturnToys);
	TestTrue(TEXT("Exit hidden at start"), Exit->IsHidden());
	TestFalse(TEXT("Walls not knockable yet"), IInteractable::Execute_CanInteract(Hollow, Player));

	// Without the toy, a socket explains itself and stays empty.
	IInteractable::Execute_Interact(Sockets[0], Player);
	TestFalse(TEXT("Empty socket stays empty"), Sockets[0]->IsFilled());

	for (int32 Index = 0; Index < 3; ++Index)
	{
		Inventory->AddItem(KamraTest::MakeItem(Tags[Index], TEXT("Toy")));
		IInteractable::Execute_Interact(Sockets[Index], Player);
		TestTrue(TEXT("Socket filled"), Sockets[Index]->IsFilled());
		TestFalse(TEXT("Toy left the inventory"), Inventory->HasItemWithTag(Tags[Index]));
	}
	TestEqual(TEXT("Listening"), Puzzle->GetStage(), EKamraNurseryStage::ListenToWalls);

	IInteractable::Execute_Interact(Solid, Player);
	TestEqual(TEXT("Solid wall changes nothing"), Puzzle->GetStage(), EKamraNurseryStage::ListenToWalls);
	IInteractable::Execute_Interact(Hollow, Player);
	TestEqual(TEXT("Second exit"), Puzzle->GetStage(), EKamraNurseryStage::SecondExit);
	TestFalse(TEXT("Exit visible"), Exit->IsHidden());
	TestTrue(TEXT("Wall patch gone"), Patch->IsHidden());
	TestFalse(TEXT("Walls quiet again"), IInteractable::Execute_CanInteract(Hollow, Player));
	return true;
}

// ------------------------------------------------------------------ Profile (hybrid permadeath)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraSaveSplit, "Kamra.Save.Split.SecuredEvidenceSurvivesDeath", SliceFlags)
bool FKamraSaveSplit::RunTest(const FString& Parameters)
{
	FKamraTestWorld TestWorld;
	UKamraProfileSubsystem* Profile = MakeProfile();
	AActor* Player = TestWorld.SpawnHolder(FVector::ZeroVector);
	UKamraInventoryComponent* Inventory = Player->FindComponentByClass<UKamraInventoryComponent>();

	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Key_Room312, TEXT("Key")));
	Inventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Evidence_Photograph1974, TEXT("Photo"), /*bEvidence*/ true));
	TestEqual(TEXT("Secured one"), Profile->SecureEvidence(Inventory), 1);
	TestEqual(TEXT("No duplicates"), Profile->SecureEvidence(Inventory), 0);

	Profile->RecordDeath();
	TestEqual(TEXT("Death counted"), Profile->GetProfile()->Deaths, 1);

	// New expedition, fresh inventory.
	AActor* NextRun = TestWorld.SpawnHolder(FVector::ZeroVector);
	UKamraInventoryComponent* NextInventory = NextRun->FindComponentByClass<UKamraInventoryComponent>();
	NextInventory->AddItem(KamraTest::MakeItem(KamraTags::Item_Tool_Bottle, TEXT("Bottle")));
	Profile->BeginExpedition(NextInventory);
	TestTrue(TEXT("Secured evidence returned"), NextInventory->HasItemWithTag(KamraTags::Item_Evidence_Photograph1974));
	TestFalse(TEXT("Carried key lost"), NextInventory->HasItemWithTag(KamraTags::Item_Key_Room312));
	TestFalse(TEXT("Leftovers cleared"), NextInventory->HasItemWithTag(KamraTags::Item_Tool_Bottle));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraDiscoveries, "Kamra.Save.DiscoveriesPersist", SliceFlags)
bool FKamraDiscoveries::RunTest(const FString& Parameters)
{
	UKamraProfileSubsystem* Profile = MakeProfile();
	TestFalse(TEXT("Unknown"), Profile->HasDiscovery(TEXT("SecondExit")));
	Profile->RecordDiscovery(TEXT("SecondExit"));
	Profile->RecordDeath();
	TestTrue(TEXT("Survives death"), Profile->HasDiscovery(TEXT("SecondExit")));
	Profile->ResetProfile(/*bKeepSettings*/ true);
	TestFalse(TEXT("Reset clears"), Profile->HasDiscovery(TEXT("SecondExit")));
	return true;
}

// ------------------------------------------------------------------ Menus and title

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraMenuNav, "Kamra.UI.MenuNavigation", SliceFlags)
bool FKamraMenuNav::RunTest(const FString& Parameters)
{
	FKamraMenu Menu;
	int32 Confirmed = 0;
	int32 Adjusted = 0;
	FKamraMenuPage Page;
	FKamraMenuItem A; A.Label = FText::FromString(TEXT("A")); A.OnConfirm = [&Confirmed]() { ++Confirmed; };
	FKamraMenuItem Hidden; Hidden.Label = FText::FromString(TEXT("Hidden")); Hidden.IsVisible = []() { return false; };
	FKamraMenuItem C; C.Label = FText::FromString(TEXT("C")); C.OnAdjust = [&Adjusted](int32 Dir) { Adjusted += Dir; };
	Page.Items = { A, Hidden, C };
	Page.bRootCanClose = false;
	Menu.Push(Page);

	Menu.HandleInput(EKamraMenuInput::Down);
	TestEqual(TEXT("Skips hidden item"), Menu.Top()->Selected, 2);
	Menu.HandleInput(EKamraMenuInput::Right);
	Menu.HandleInput(EKamraMenuInput::Left);
	Menu.HandleInput(EKamraMenuInput::Left);
	TestEqual(TEXT("Adjusted"), Adjusted, -1);
	Menu.HandleInput(EKamraMenuInput::Down);
	TestEqual(TEXT("Wraps"), Menu.Top()->Selected, 0);
	Menu.HandleInput(EKamraMenuInput::Confirm);
	TestEqual(TEXT("Confirmed"), Confirmed, 1);
	Menu.HandleInput(EKamraMenuInput::Back);
	TestTrue(TEXT("Root cannot close"), Menu.IsOpen());

	FKamraMenuPage Sub;
	Menu.Push(Sub);
	Menu.HandleInput(EKamraMenuInput::Back);
	TestEqual(TEXT("Back pops a sub-page"), Menu.Stack.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraTitleVariation, "Kamra.Title.OneQuietChangePerVisit", SliceFlags)
bool FKamraTitleVariation::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Nothing on first launch"), AKamraTitleGameMode::ChooseVariation(1, 0), 0);
	TSet<int32> Seen;
	for (int32 Visit = 2; Visit < 12; ++Visit)
	{
		const int32 Variation = AKamraTitleGameMode::ChooseVariation(Visit, 0);
		TestTrue(TEXT("One known change"), Variation >= 1 && Variation <= 4);
		Seen.Add(Variation);
	}
	TestEqual(TEXT("Cycles through all changes"), Seen.Num(), 4);
	TestNotEqual(TEXT("Consecutive visits differ"), AKamraTitleGameMode::ChooseVariation(5, 0), AKamraTitleGameMode::ChooseVariation(6, 0));
	return true;
}

// ------------------------------------------------------------------ Events

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraTriggerOnce, "Kamra.Director.TriggersFireOnce", SliceFlags)
bool FKamraTriggerOnce::RunTest(const FString& Parameters)
{
	FKamraTestWorld TestWorld;
	AKamraEventTrigger* Once = TestWorld.Spawn<AKamraEventTrigger>(FVector::ZeroVector);
	AKamraEventTrigger* Repeat = TestWorld.Spawn<AKamraEventTrigger>(FVector::ZeroVector);
	Repeat->bOnce = false;
	UKamraTestListener* Listener = NewObject<UKamraTestListener>();
	Once->OnEvent.AddDynamic(Listener, &UKamraTestListener::HandleEvent);
	Repeat->OnEvent.AddDynamic(Listener, &UKamraTestListener::HandleEvent);
	Once->Fire(nullptr);
	Once->Fire(nullptr);
	Repeat->Fire(nullptr);
	Repeat->Fire(nullptr);
	TestEqual(TEXT("1 + 2 events"), Listener->NamedEvents, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraClockHands, "Kamra.Props.ClockHandAngles", SliceFlags)
bool FKamraClockHands::RunTest(const FString& Parameters)
{
	float Hour = 0.0f, Minute = 0.0f;
	AKamraClock::HandAngles(3.0f, Hour, Minute);
	TestEqual(TEXT("3:00 hour hand"), Hour, 90.0f);
	TestEqual(TEXT("3:00 minute hand"), Minute, 0.0f);
	AKamraClock::HandAngles(23.5f, Hour, Minute);
	TestEqual(TEXT("11:30 hour hand"), Hour, 345.0f);
	TestEqual(TEXT("11:30 minute hand"), Minute, 180.0f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
