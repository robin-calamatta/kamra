// KAMRA — full-game automation tests: procedural expeditions, story chapters, Hollow Guests, the Shear.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AI/KamraCreatures.h"
#include "AI/KamraCreatures2.h"
#include "Game/KamraExpedition.h"
#include "Game/KamraRun.h"
#include "Game/KamraStory.h"
#include "Game/KamraAdventures.h"
#include "Gameplay/KamraPuzzles.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraChoirMimics, "Kamra.Creature.ChoirMimicsVary", FullFlags)
bool FKamraChoirMimics::RunTest(const FString& Parameters)
{
	TSet<FName> Seen;
	for (int32 Index = 0; Index < 12; ++Index)
	{
		TestNotEqual(TEXT("Never the same lure twice in a row"), AKamraChoir::MimicName(Index), AKamraChoir::MimicName(Index + 1));
		Seen.Add(AKamraChoir::MimicName(Index));
	}
	TestTrue(TEXT("Several different hotel sounds"), Seen.Num() >= 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraDrownedListens, "Kamra.Creature.DrownedHearsWading", FullFlags)
bool FKamraDrownedListens::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Running in water is loudest"), AKamraDrowned::Disturbance(500.0f) > AKamraDrowned::Disturbance(200.0f));
	TestTrue(TEXT("Walking disturbs more than standing"), AKamraDrowned::Disturbance(200.0f) > AKamraDrowned::Disturbance(0.0f));
	TestTrue(TEXT("Even standing still it notices, slowly"), AKamraDrowned::Disturbance(0.0f) > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraFloodedLayouts, "Kamra.Expedition.FloodedButFinishable", FullFlags)
bool FKamraFloodedLayouts::RunTest(const FString& Parameters)
{
	int32 FloodedTotal = 0;
	for (int32 Seed = 1; Seed <= 100; ++Seed)
	{
		FKamraExpeditionSpec Spec = UKamraRunSubsystem::MakeSpec(Seed, 4);
		Spec.Creature = EKamraCreatureKind::Drowned;
		FString Why;
		bool bOk = false;
		FKamraExpeditionLayout Layout;
		for (int32 Attempt = 0; Attempt < 20 && !bOk; ++Attempt)
		{
			Layout = AKamraExpedition::Generate(Spec);
			bOk = AKamraExpedition::Validate(Layout, Why);
			++Spec.Seed;
		}
		if (!TestTrue(FString::Printf(TEXT("Flooded seed %d finishable (%s)"), Seed, *Why), bOk))
		{
			return false;
		}
		TestNotEqual(TEXT("The start stays dry"), Layout.Themes[Layout.Start], EKamraRoomTheme::Flooded);
		for (const int32 Hide : Layout.HideRooms)
		{
			TestNotEqual(TEXT("Hiding rooms stay dry"), Layout.Themes[Hide], EKamraRoomTheme::Flooded);
		}
		FloodedTotal += Layout.Themes.FilterByPredicate([](EKamraRoomTheme T) { return T == EKamraRoomTheme::Flooded; }).Num();
	}
	TestTrue(TEXT("Drowned expeditions are actually flooded"), FloodedTotal > 150);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraMeshMaterials, "Kamra.Art.EveryMeshHasMaterials", FullFlags)
bool FKamraMeshMaterials::RunTest(const FString& Parameters)
{
	// Every imported model must have a real KAMRA material in every slot (no default grey checker).
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
	Registry.ScanPathsSynchronous({ TEXT("/Game/Kamra/Meshes") }, false);
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(FName(TEXT("/Game/Kamra/Meshes")), Assets, true);
	int32 Checked = 0;
	for (const FAssetData& Asset : Assets)
	{
		if (Asset.AssetClassPath != UStaticMesh::StaticClass()->GetClassPathName())
		{
			continue;
		}
		const UStaticMesh* Mesh = Cast<UStaticMesh>(Asset.GetAsset());
		if (!Mesh)
		{
			continue;
		}
		++Checked;
		for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
		{
			const UMaterialInterface* Material = Slot.MaterialInterface;
			TestTrue(FString::Printf(TEXT("%s slot %s has a KAMRA material"), *Mesh->GetName(), *Slot.MaterialSlotName.ToString()),
				Material && Material->GetPathName().StartsWith(TEXT("/Game/Kamra/")));
		}
	}
	TestTrue(TEXT("Meshes were found"), Checked > 100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraStoryStages, "Kamra.Story.FiveNightsFromEvidence", FullFlags)
bool FKamraStoryStages::RunTest(const FString& Parameters)
{
	const int32 Expected[] = { 0, 0, 1, 1, 2, 2, 3, 4 };
	for (int32 Secured = 0; Secured <= 7; ++Secured)
	{
		TestEqual(FString::Printf(TEXT("%d pieces"), Secured), FKamraStory::StageForEvidence(Secured), Expected[Secured]);
	}
	TSet<FString> Objectives;
	for (int32 Stage = 0; Stage <= FKamraStory::MaxStage; ++Stage)
	{
		Objectives.Add(FKamraStory::Objective(Stage).ToString());
		TestFalse(TEXT("Night has a title"), FKamraStory::NightTitle(Stage).IsEmpty());
		TestFalse(TEXT("Night has a subtitle"), FKamraStory::NightSubtitle(Stage).IsEmpty());
		TestFalse(TEXT("Manager speaks"), FKamraStory::AttendantGreeting(Stage).IsEmpty());
	}
	TestEqual(TEXT("The note says something different every night"), Objectives.Num(), FKamraStory::MaxStage + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraStoryDocuments, "Kamra.Story.DocumentsArePlaced", FullFlags)
bool FKamraStoryDocuments::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	int32 InHotel = 0, Stray = 0, Late = 0;
	TArray<int32> PerChapter;
	PerChapter.Init(0, UKamraRunSubsystem::Chapters().Num());
	for (const FKamraDocument& Doc : FKamraStory::Documents())
	{
		TestFalse(FString::Printf(TEXT("%s unique"), *Doc.Id.ToString()), Ids.Contains(Doc.Id));
		Ids.Add(Doc.Id);
		TestFalse(TEXT("Title"), Doc.Title.IsEmpty());
		TestFalse(TEXT("Body"), Doc.Body.IsEmpty());
		Late += Doc.Late.IsEmpty() ? 0 : 1;
		if (Doc.Chapter == -1)
		{
			++InHotel;
			TestFalse(FString::Printf(TEXT("%s has a place in the hotel"), *Doc.Id.ToString()), Doc.Location.IsNearlyZero());
		}
		else if (Doc.Chapter == -2)
		{
			++Stray;
		}
		else if (PerChapter.IsValidIndex(Doc.Chapter))
		{
			++PerChapter[Doc.Chapter];
		}
	}
	TestTrue(TEXT("The hotel and grounds hold the story"), InHotel >= 15);
	TestTrue(TEXT("Random rooms have something to find"), Stray >= 3);
	TestTrue(TEXT("Some documents change as reality does"), Late >= 6);
	for (int32 Chapter = 0; Chapter < PerChapter.Num(); ++Chapter)
	{
		TestTrue(FString::Printf(TEXT("Chapter %d has pages"), Chapter), PerChapter[Chapter] >= 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraStoryResidents, "Kamra.Story.ResidentsChangeAndEndAsGhosts", FullFlags)
bool FKamraStoryResidents::RunTest(const FString& Parameters)
{
	for (int32 Who = 0; Who < static_cast<int32>(EKamraResident::Count); ++Who)
	{
		const EKamraResident Resident = static_cast<EKamraResident>(Who);
		TSet<FString> Lines;
		for (int32 Stage = 0; Stage <= 3; ++Stage)
		{
			for (int32 Topic = 0; Topic <= 1; ++Topic)
			{
				const FText Line = FKamraStory::ResidentLine(Resident, Stage, Topic);
				TestFalse(TEXT("Line"), Line.IsEmpty());
				Lines.Add(Line.ToString());
			}
		}
		TestEqual(TEXT("Every conversation is different"), Lines.Num(), 8);
		TestFalse(TEXT("Ghost text"), FKamraStory::ResidentGhostText(Resident).IsEmpty());
		TestNotEqual(TEXT("Their name changes at the end"), FKamraStory::ResidentName(Resident, 0).ToString(), FKamraStory::ResidentName(Resident, 4).ToString());
	}
	TestTrue(TEXT("The secret page says more"), FKamraStory::RegisterLastPage(true).ToString().Len() > FKamraStory::RegisterLastPage(false).ToString().Len());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraPuzzleTelephone, "Kamra.Puzzle.TelephoneAnswers", FullFlags)
bool FKamraPuzzleTelephone::RunTest(const FString& Parameters)
{
	TSet<FString> Answers;
	for (const int32 Number : { 0, 312, 319, 14, 309, 555 })
	{
		const FText Answer = AKamraPuzzle::TelephoneAnswer(Number);
		TestFalse(FString::Printf(TEXT("%d answers"), Number), Answer.IsEmpty());
		Answers.Add(Answer.ToString());
	}
	TestEqual(TEXT("Each story number says something of its own"), Answers.Num(), 6);
	TestTrue(TEXT("The operator gives the safe's rule"), AKamraPuzzle::TelephoneAnswer(0).ToString().Contains(TEXT("day, then the month")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraPuzzleDocuments, "Kamra.Puzzle.CluesAndRewardsExist", FullFlags)
bool FKamraPuzzleDocuments::RunTest(const FString& Parameters)
{
	for (const TCHAR* Clue : { TEXT("BoilerChart"), TEXT("SheetMusic"), TEXT("Clock317") })
	{
		const FKamraDocument* Doc = FKamraStory::FindDocument(Clue);
		TestTrue(FString::Printf(TEXT("Clue %s lies in the hotel"), Clue), Doc && Doc->Chapter == -1);
	}
	for (const TCHAR* Reward : { TEXT("BoilerEnvelope"), TEXT("PianoRibbon"), TEXT("SafeFile014"), TEXT("Patient015"), TEXT("ClockPhoto") })
	{
		const FKamraDocument* Doc = FKamraStory::FindDocument(Reward);
		TestTrue(FString::Printf(TEXT("Reward %s exists and is only handed out"), Reward), Doc && Doc->Chapter == -3);
	}
	TestTrue(TEXT("The sheet music names the phrase"), FKamraStory::FindDocument(TEXT("SheetMusic"))->Body.ToString().Contains(TEXT("E - C - A - E - G")));
	TestTrue(TEXT("The boiler chart names the pressures"), FKamraStory::FindDocument(TEXT("BoilerChart"))->Body.ToString().Contains(TEXT("FEED 3")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraRoomAdventures, "Kamra.Story.EveryRoomIsAnAdventure", FullFlags)
bool FKamraRoomAdventures::RunTest(const FString& Parameters)
{
	const TArray<FKamraStory::FRoomAdventure>& Rooms = FKamraStory::RoomAdventures();
	TestEqual(TEXT("Twelve guest rooms, twelve adventures"), Rooms.Num(), 12);
	TSet<int32> Seen;
	for (const FKamraStory::FRoomAdventure& A : Rooms)
	{
		TestFalse(FString::Printf(TEXT("%d unique"), A.Room), Seen.Contains(A.Room));
		Seen.Add(A.Room);
		TestTrue(FString::Printf(TEXT("%d is not a story room or a named room"), A.Room), A.Room != 316 && A.Room != 317 && A.Room != 319 && A.Room != 321);
		TestFalse(TEXT("Title"), A.Title.IsEmpty());
		TestFalse(TEXT("Teaser"), A.Teaser.IsEmpty());
		TestTrue(TEXT("Creature"), A.Creature <= 4);
		const bool bOwnDoc = FKamraStory::Documents().ContainsByPredicate([&A](const FKamraDocument& D) { return D.Chapter == 100 + A.Room; });
		TestTrue(FString::Printf(TEXT("Room %d has a document of its own"), A.Room), bOwnDoc);
		const FKamraExpeditionSpec Spec = UKamraRunSubsystem::MakeSpec(A.Room * 101 + 7, 3);
		FString Why;
		FKamraExpeditionSpec Room = Spec;
		Room.Creature = static_cast<EKamraCreatureKind>(A.Creature);
		Room.Room = A.Room;
		bool bOk = false;
		for (int32 Try = 0; Try < 20 && !bOk; ++Try)
		{
			bOk = AKamraExpedition::Validate(AKamraExpedition::Generate(Room), Why);
			++Room.Seed;
		}
		TestTrue(FString::Printf(TEXT("Room %d can be finished (%s)"), A.Room, *Why), bOk);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKamraAdventureSeals, "Kamra.Story.EveryRoomHasThreeSealsAndAStory", FullFlags)
bool FKamraAdventureSeals::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Twelve nightmares"), FKamraAdventures::All().Num(), 12);
	TSet<FString> Combos;
	for (const FKamraStory::FRoomAdventure& A : FKamraStory::RoomAdventures())
	{
		const FKamraAdventureDef* D = FKamraAdventures::Find(A.Room);
		if (!TestNotNull(FString::Printf(TEXT("Room %d has a nightmare"), A.Room), D)) { continue; }
		TestEqual(FString::Printf(TEXT("%d: three seals"), A.Room), D->Seals.Num(), 3);
		TestFalse(TEXT("Intro"), D->Intro.IsEmpty());
		TestFalse(TEXT("Escape"), D->Escape.IsEmpty());
		TestFalse(TEXT("Owner"), D->Owner.IsEmpty());
		TestTrue(TEXT("Themes"), D->Themes.Num() >= 3);
		TestFalse(TEXT("Look"), D->FloorMat.IsNone() || D->WallMat.IsNone());
		if (D->Seals.Contains(EKamraSealKind::Code))
		{
			TestTrue(FString::Printf(TEXT("%d: the clue shows the numbers"), A.Room), D->CodeClue.ToString().Contains(TEXT("{0}")));
			TestFalse(TEXT("Lock name"), D->CodeLock.IsEmpty());
		}
		if (D->Seals.Contains(EKamraSealKind::Portrait)) { TestFalse(TEXT("Portrait"), D->PortraitName.IsEmpty()); }
		if (D->Seals.Contains(EKamraSealKind::Offering))
		{
			TestFalse(TEXT("Token"), D->TokenName.IsEmpty());
			TestFalse(TEXT("Altar"), D->AltarName.IsEmpty() || D->AltarIntro.IsEmpty() || D->AltarMesh.IsNone());
		}
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FKamraDocument* Doc = FKamraStory::FindDocument(D->Fragment(Index));
			TestTrue(FString::Printf(TEXT("%d: fragment %d is a document"), A.Room, Index + 1), Doc && Doc->Chapter == 200 + A.Room && !Doc->Body.IsEmpty());
		}
		FString Combo;
		for (const EKamraSealKind K : D->Seals) { Combo += FString::FromInt((int32)K); }
		Combos.Add(Combo);
		// The generated rooms are big enough for three seals.
		FKamraExpeditionSpec Spec = UKamraRunSubsystem::MakeSpec(A.Room * 101 + 7, 1);
		Spec.Room = A.Room;
		Spec.Creature = static_cast<EKamraCreatureKind>(A.Creature);
		const FKamraExpeditionLayout Layout = AKamraExpedition::Generate(Spec);
		TestTrue(FString::Printf(TEXT("%d: at least nine rooms"), A.Room), Layout.Cells.Num() >= 9);
	}
	TestTrue(TEXT("The rooms' seals vary"), Combos.Num() >= 4);
	TSet<FString> Unique;
	for (const FKamraAdventureDef& D : FKamraAdventures::All())
	{
		if (D.Seals.Contains(EKamraSealKind::Signature))
		{
			TestTrue(FString::Printf(TEXT("%d: its own puzzle is described"), D.Room), D.Riddle != EKamraRiddle::None && !D.RiddleObjective.IsEmpty() && !D.RiddleRight.IsEmpty());
			if (D.Riddle == EKamraRiddle::Decoys || D.Riddle == EKamraRiddle::Dig)
			{
				TestTrue(FString::Printf(TEXT("%d: enough right pieces"), D.Room), D.RightLabels.Num() >= D.RiddleNeeded && !D.RiddlePrompt.IsEmpty() && !D.RiddleMesh.IsNone());
			}
			Unique.Add(D.RiddleObjective.ToString());
		}
	}
	TestTrue(TEXT("Every room's own puzzle is different"), Unique.Num() >= 9);
	TestEqual(TEXT("Eight candle marks"), FKamraAdventures::CandleMarks().Num(), 8);
	return true;
}
