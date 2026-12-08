// KAMRA — runs and modes: Story (hub + chapters), Nightmare (one seeded expedition), Endless Stay (chained).

#include "Game/KamraRun.h"
#include "UI/KamraLoadingScreen.h"
#include "Game/KamraStory.h"

#include "Engine/World.h"
#include "KamraGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraProfile.h"

#define LOCTEXT_NAMESPACE "Kamra"

const FName UKamraRunSubsystem::HotelLevel(TEXT("/Game/Kamra/Maps/L_Hotel"));
const FName UKamraRunSubsystem::ExpeditionLevel(TEXT("/Game/Kamra/Maps/L_Expedition"));
const FName UKamraRunSubsystem::TitleLevel(TEXT("/Game/Kamra/Maps/L_Title"));

const TArray<FKamraChapter>& UKamraRunSubsystem::Chapters()
{
	static TArray<FKamraChapter> List;
	if (List.Num() == 0)
	{
		auto Add = [](int32 Room, int32 Seed, EKamraCreatureKind Creature, int32 Size, const FText& Title, const FText& Line, const FGameplayTag& Tag, const FText& Name, const FText& Text, const TCHAR* Mesh)
		{
			FKamraChapter C;
			C.RoomNumber = Room; C.Seed = Seed; C.Creature = Creature; C.Size = Size; C.Title = Title; C.AttendantLine = Line;
			C.EvidenceTag = Tag; C.EvidenceName = Name; C.EvidenceText = Text; C.EvidenceMesh = Mesh;
			List.Add(C);
		};
		// Night 2 - The Occupants
		Add(319, 1314, EKamraCreatureKind::HollowGuests, 7, LOCTEXT("Ch1", "Room 319 - The Telephone"),
			LOCTEXT("Ch1Line", "Three-nineteen. The telephone in there has no line. Answer it anyway."),
			KamraTags::Item_Evidence_LedgerPage, LOCTEXT("Ev1", "Guest registration card"),
			LOCTEXT("Ev1Text", "GUEST: Daniel Mercer. ROOM: 312. ARRIVAL: December 14, 1999. DEPARTURE: blank. You have never been here before."), TEXT("SM_Evidence_LedgerPage"));
		Add(317, 2317, EKamraCreatureKind::Stiltwalker, 8, LOCTEXT("Ch2", "The Service Stairs - The Bellman"),
			LOCTEXT("Ch2Line", "The service stairs. The bell captain works nights. If you hear his bell, don't let him see you looking."),
			KamraTags::Item_Evidence_ChildDrawing, LOCTEXT("Ev6", "A child's drawing"),
			LOCTEXT("Ev6Text", "A hotel, a maze and three people, one crossed out. On the back: 'Daddy says we have to pretend again.' You have no children."), TEXT("SM_Evidence_ChildDrawing"));
		// Night 3 - The Labyrinth
		Add(301, 3320, EKamraCreatureKind::Shear, 9, LOCTEXT("Ch3", "The Labyrinth - Outer Rows"),
			LOCTEXT("Ch3Line", "The labyrinth. The generator is past it. Something big walks the outer rows; it will stand in your way."),
			KamraTags::Item_Evidence_Polaroid, LOCTEXT("Ev4", "Polaroid"),
			LOCTEXT("Ev4Text", "You, in the labyrinth, from behind, taken from very close. The picture is still warm."), TEXT("SM_Evidence_Polaroid"));
		Add(302, 4323, EKamraCreatureKind::Choir, 10, LOCTEXT("Ch4", "The Labyrinth - The Small Wooden Door"),
			LOCTEXT("Ch4Line", "The heart of the labyrinth. A woman out there whispers your name. Don't go to her."),
			KamraTags::Item_Evidence_Cassette, LOCTEXT("Ev2", "Cassette: 'the first crack'"),
			LOCTEXT("Ev2Text", "Your voice, much younger: 'I didn't mean to leave her there.' Then a calm man: 'There it is. The first crack.'"), TEXT("SM_Evidence_Cassette"));
		// Night 4 - The Institution
		Add(1, 5326, EKamraCreatureKind::Drowned, 11, LOCTEXT("Ch5", "Behind the Laundry - The Basement"),
			LOCTEXT("Ch5Line", "There is a staircase behind the laundry that is not on the plans. The basement floods. Things crawl there."),
			KamraTags::Item_Evidence_StaffBadge, LOCTEXT("Ev3", "Staff badge"),
			LOCTEXT("Ev3Text", "EVELYN. PSYCHIATRIC NURSING STAFF - WARD C. Her photograph. Dated 1999."), TEXT("SM_Evidence_Badge"));
		Add(3, 6329, EKamraCreatureKind::Shear, 12, LOCTEXT("Ch6", "Ward C"),
			LOCTEXT("Ch6Line", "Ward C. Your name is on one of the doors. It always has been."),
			KamraTags::Item_Evidence_RoomServiceTicket, LOCTEXT("Ev5", "Patient wristband"),
			LOCTEXT("Ev5Text", "PATIENT 014 - MERCER, D. - WARD C - DO NOT DISCHARGE WITHOUT SUPERVISION."), TEXT("SM_Evidence_RoomServiceTicket"));
	}
	return List;
}

TArray<FGameplayTag> UKamraRunSubsystem::StoryEvidenceTags()
{
	TArray<FGameplayTag> Tags = { KamraTags::Item_Evidence_Photograph1974 };
	for (const FKamraChapter& Chapter : Chapters())
	{
		Tags.Add(Chapter.EvidenceTag);
	}
	return Tags;
}

FKamraExpeditionSpec UKamraRunSubsystem::MakeSpec(int32 Seed, int32 Depth)
{
	FKamraExpeditionSpec S;
	S.Seed = Seed;
	S.Depth = Depth;
	S.Size = FMath::Clamp(6 + Depth * 2, 6, 16);
	FRandomStream Stream(Seed);
	S.Creature = static_cast<EKamraCreatureKind>(Stream.RandRange(0, 4));
	S.Chapter = -1;
	return S;
}

int32 UKamraRunSubsystem::SecuredStoryEvidence() const
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	if (!Profile)
	{
		return 0;
	}
	int32 Count = 0;
	for (const FGameplayTag& Tag : StoryEvidenceTags())
	{
		Count += Profile->GetProfile()->SecuredEvidence.ContainsByPredicate([&Tag](const FKamraInventoryItem& Item) { return Item.ItemTag == Tag; }) ? 1 : 0;
	}
	return Count;
}

int32 UKamraRunSubsystem::NextChapter() const
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	const TArray<FKamraChapter>& List = Chapters();
	for (int32 Index = 0; Index < List.Num(); ++Index)
	{
		const FGameplayTag Tag = List[Index].EvidenceTag;
		const bool bSecured = Profile && Profile->GetProfile()->SecuredEvidence.ContainsByPredicate([&Tag](const FKamraInventoryItem& Item) { return Item.ItemTag == Tag; });
		if (!bSecured)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void UKamraRunSubsystem::Open(FName Level)
{
	if (UWorld* World = GetWorld())
	{
		UKamraLoadingScreen::OpenLevel(World, Level);
	}
}

void UKamraRunSubsystem::StartStory()
{
	Mode = EKamraRunMode::Story;
	bInExpedition = false;
	Open(HotelLevel);
}

void UKamraRunSubsystem::StartNightmare()
{
	Mode = EKamraRunMode::Nightmare;
	Spec = MakeSpec(FMath::Rand(), 1);
	bInExpedition = true;
	Open(ExpeditionLevel);
}

void UKamraRunSubsystem::StartEndless()
{
	Mode = EKamraRunMode::Endless;
	Survived = 0;
	Spec = MakeSpec(FMath::Rand(), 0);
	bInExpedition = true;
	Open(ExpeditionLevel);
}

void UKamraRunSubsystem::EnterChapter(int32 Chapter)
{
	if (!Chapters().IsValidIndex(Chapter))
	{
		EnterRandomRoom();
		return;
	}
	const FKamraChapter& C = Chapters()[Chapter];
	Mode = EKamraRunMode::Story;
	Spec.Seed = C.Seed;
	Spec.Size = C.Size;
	Spec.Depth = Chapter;
	Spec.Creature = C.Creature;
	Spec.Chapter = Chapter;
	Spec.Room = 0;
	bInExpedition = true;
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->GetProfile()->LastRoomNumber = C.RoomNumber;
		Profile->Save();
	}
	Open(ExpeditionLevel);
}

void UKamraRunSubsystem::EnterRandomRoom()
{
	Mode = EKamraRunMode::Story;
	Spec = MakeSpec(FMath::Rand(), 2);
	Spec.Room = 0;
	bInExpedition = true;
	Open(ExpeditionLevel);
}

void UKamraRunSubsystem::EnterRoomAdventure(int32 Room)
{
	const FKamraStory::FRoomAdventure* Adventure = FKamraStory::FindRoomAdventure(Room);
	if (!Adventure)
	{
		EnterRandomRoom();
		return;
	}
	Mode = EKamraRunMode::Story;
	Spec = MakeSpec(Room * 101 + 7, FMath::Clamp(FKamraStory::Stage(this) + 1, 1, 5));
	Spec.Size = FMath::Clamp(6 + Spec.Depth, 6, 10);
	Spec.Creature = static_cast<EKamraCreatureKind>(Adventure->Creature);
	Spec.Room = Room;
	bInExpedition = true;
	if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		Profile->GetProfile()->LastRoomNumber = Room;
		Profile->Save();
	}
	Open(ExpeditionLevel);
}

void UKamraRunSubsystem::ExpeditionSurvived()
{
	if (Spec.Room > 0)
	{
		if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
		{
			Profile->RecordDiscovery(AdventureKey(Spec.Room));
		}
	}
	switch (Mode)
	{
	case EKamraRunMode::Endless:
		++Survived;
		if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
		{
			Profile->GetProfile()->BestEndless = FMath::Max(Profile->GetProfile()->BestEndless, Survived);
			Profile->Save();
		}
		Spec = MakeSpec(FMath::Rand(), Survived);
		Open(ExpeditionLevel);
		break;
	case EKamraRunMode::Nightmare:
		bInExpedition = false;
		Open(TitleLevel);
		break;
	default:
		bInExpedition = false;
		Open(HotelLevel);
		break;
	}
}

FName UKamraRunSubsystem::AfterDeath()
{
	if (!bInExpedition)
	{
		return HotelLevel; // dying in the hotel itself restarts the night there
	}
	bInExpedition = false;
	switch (Mode)
	{
	case EKamraRunMode::Endless:
		if (UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
		{
			Profile->GetProfile()->BestEndless = FMath::Max(Profile->GetProfile()->BestEndless, Survived);
			Profile->Save();
		}
		return TitleLevel;
	case EKamraRunMode::Nightmare:
		return TitleLevel;
	default:
		return HotelLevel; // story: you wake at the front desk
	}
}

#undef LOCTEXT_NAMESPACE
