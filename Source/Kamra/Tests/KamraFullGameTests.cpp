// KAMRA — full-game automation tests: procedural expeditions, story chapters, Hollow Guests, the Shear.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AI/KamraCreatures.h"
#include "Game/KamraExpedition.h"
#include "Game/KamraRun.h"

namespace
{
	constexpr EAutomationTestFlags FullFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraExpeditionSeeds, "Kamra.Expedition.EverySeedIsFinishable", FullFlags)
bool FKamraExpeditionSeeds::RunTest(const FString& Parameters)
{
	int32 FirstTry = 0;
	for (int32 Seed = 1; Seed <= 300; ++Seed)
	{
		for (const int32 Depth : { 0, 3, 7 })
		{
			FKamraExpeditionSpec Spec = UKamraRunSubsystem::MakeSpec(Seed, Depth);
			FString Why;
			bool bOk = false;
			for (int32 Attempt = 0; Attempt < 20 && !bOk; ++Attempt)
			{
				const FKamraExpeditionLayout Layout = AKamraExpedition::Generate(Spec);
				bOk = AKamraExpedition::Validate(Layout, Why);
				FirstTry += (bOk && Attempt == 0) ? 1 : 0;
				++Spec.Seed;
			}
			if (!TestTrue(FString::Printf(TEXT("Seed %d depth %d finishable (%s)"), Seed, Depth, *Why), bOk))
			{
				return false;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("%d of 900 layouts valid on the first try"), FirstTry));
	TestTrue(TEXT("Most layouts are valid first time"), FirstTry > 700);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraExpeditionRules, "Kamra.Expedition.LayoutRules", FullFlags)
bool FKamraExpeditionRules::RunTest(const FString& Parameters)
{
	FKamraExpeditionSpec Spec = UKamraRunSubsystem::MakeSpec(4242, 4);
	const FKamraExpeditionLayout A = AKamraExpedition::Generate(Spec);
	const FKamraExpeditionLayout B = AKamraExpedition::Generate(Spec);
	TestEqual(TEXT("Same seed, same layout"), A.Cells, B.Cells);
	TestEqual(TEXT("Size from depth"), A.Cells.Num(), Spec.Size);
	TestFalse(TEXT("Nothing south of the start (the way in)"), A.Cells.Contains(FIntPoint(0, -1)));
	// Every way into the exit is locked; nothing else is.
	for (int32 Index = 0; Index < A.Edges.Num(); ++Index)
	{
		const bool bTouchesExit = A.Edges[Index].X == A.Exit || A.Edges[Index].Y == A.Exit;
		TestEqual(TEXT("Lock only the exit"), A.EdgeLocked[Index], bTouchesExit);
	}
	const TArray<int32> NoKey = A.Distances(A.Start, false);
	TestEqual(TEXT("Exit sealed without the key"), NoKey[A.Exit], (int32)INDEX_NONE);
	TestTrue(TEXT("Key reachable without the key"), NoKey[A.KeyRoom] != INDEX_NONE);
	TestTrue(TEXT("At least two hiding rooms"), A.HideRooms.Num() >= 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraChapters, "Kamra.Story.SevenPiecesOfEvidence", FullFlags)
bool FKamraChapters::RunTest(const FString& Parameters)
{
	const TArray<FKamraChapter>& Chapters = UKamraRunSubsystem::Chapters();
	TestEqual(TEXT("Six chapters"), Chapters.Num(), 6);
	const TArray<FGameplayTag> Tags = UKamraRunSubsystem::StoryEvidenceTags();
	TestEqual(TEXT("Seven evidence tags"), Tags.Num(), 7);
	TSet<FGameplayTag> Unique(Tags);
	TestEqual(TEXT("All different"), Unique.Num(), 7);
	TSet<int32> Rooms;
	for (const FKamraChapter& Chapter : Chapters)
	{
		Rooms.Add(Chapter.RoomNumber);
		FString Why;
		FKamraExpeditionSpec Spec;
		Spec.Seed = Chapter.Seed;
		Spec.Size = Chapter.Size;
		Spec.Creature = Chapter.Creature;
		TestTrue(FString::Printf(TEXT("Chapter room %d has text"), Chapter.RoomNumber), !Chapter.EvidenceText.IsEmpty() && !Chapter.AttendantLine.IsEmpty());
	}
	TestEqual(TEXT("Different rooms"), Rooms.Num(), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraHollowCone, "Kamra.Creature.HollowGuestViewCone", FullFlags)
bool FKamraHollowCone::RunTest(const FString& Parameters)
{
	const FVector Eye(0, 0, 160);
	TestTrue(TEXT("Straight ahead"), AKamraHollowGuest::InViewCone(Eye, FVector::ForwardVector, FVector(500, 0, 160), 48.0f));
	TestTrue(TEXT("Edge of view"), AKamraHollowGuest::InViewCone(Eye, FVector::ForwardVector, FVector(500, 500, 160), 48.0f));
	TestFalse(TEXT("Off to the side"), AKamraHollowGuest::InViewCone(Eye, FVector::ForwardVector, FVector(100, 500, 160), 48.0f));
	TestFalse(TEXT("Behind"), AKamraHollowGuest::InViewCone(Eye, FVector::ForwardVector, FVector(-300, 0, 160), 48.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraShearTuning, "Kamra.Creature.ShearAmbushesInBursts", FullFlags)
bool FKamraShearTuning::RunTest(const FString& Parameters)
{
	const AKamraShear* Shear = GetDefault<AKamraShear>();
	const AKamraStiltwalker* Stilt = GetDefault<AKamraStiltwalker>();
	TestTrue(TEXT("Lunges in bursts"), Shear->ChaseBurstSeconds > 0.0f && Shear->ChaseRestSeconds > 0.0f);
	TestTrue(TEXT("Faster lunge than the Stiltwalker's run"), Shear->ChaseSpeed > Stilt->ChaseSpeed);
	TestTrue(TEXT("Slower patrol"), Shear->PatrolSpeed < Stilt->PatrolSpeed);
	TestTrue(TEXT("Smaller"), Shear->BodyScale < 1.0f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
