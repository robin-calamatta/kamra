// KAMRA — runs and modes: Story (hub + chapters), Nightmare (one seeded expedition), Endless Stay (chained).

#include "Game/KamraRun.h"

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
		Add(314, 1314, EKamraCreatureKind::HollowGuests, 7, LOCTEXT("Ch1", "Room 314 - The Party That Stayed"),
			LOCTEXT("Ch1Line", "Three-fourteen. They are still dressed for dinner. Don't stare."),
			KamraTags::Item_Evidence_LedgerPage, LOCTEXT("Ev1", "Ledger page, 1974"),
			LOCTEXT("Ev1Text", "Every guest from the night of the storm, in the same handwriting. Your name is on it twice."), TEXT("SM_Evidence_LedgerPage"));
		Add(317, 2317, EKamraCreatureKind::Stiltwalker, 8, LOCTEXT("Ch2", "Room 317 - Service Stairs"),
			LOCTEXT("Ch2Line", "Three-seventeen. Use the stairs. The lift remembers people."),
			KamraTags::Item_Evidence_Cassette, LOCTEXT("Ev2", "Cassette tape"),
			LOCTEXT("Ev2Text", "No label. When you hold it to your ear you can hear a lobby, very far away, and a bell."), TEXT("SM_Evidence_Cassette"));
		Add(320, 3320, EKamraCreatureKind::Shear, 9, LOCTEXT("Ch3", "Room 320 - Housekeeping"),
			LOCTEXT("Ch3Line", "Three-twenty. Housekeeping never finished. Something is still tidying."),
			KamraTags::Item_Evidence_StaffBadge, LOCTEXT("Ev3", "Staff badge"),
			LOCTEXT("Ev3Text", "Night clerk. The name has been scratched away so carefully that the brass shines."), TEXT("SM_Evidence_Badge"));
		Add(323, 4323, EKamraCreatureKind::HollowGuests, 10, LOCTEXT("Ch4", "Room 323 - Long Exposure"),
			LOCTEXT("Ch4Line", "Three-twenty-three. Bring something back for the board."),
			KamraTags::Item_Evidence_Polaroid, LOCTEXT("Ev4", "Polaroid"),
			LOCTEXT("Ev4Text", "An empty corridor. In the next one, someone is standing at the end of it. In the next, closer."), TEXT("SM_Evidence_Polaroid"));
		Add(326, 5326, EKamraCreatureKind::Stiltwalker, 11, LOCTEXT("Ch5", "Room 326 - Room Service"),
			LOCTEXT("Ch5Line", "Three-twenty-six. Someone ordered for you."),
			KamraTags::Item_Evidence_RoomServiceTicket, LOCTEXT("Ev5", "Room service ticket"),
			LOCTEXT("Ev5Text", "One child's supper, Room 312. Delivered. Signed for in your hand."), TEXT("SM_Evidence_RoomServiceTicket"));
		Add(329, 6329, EKamraCreatureKind::Shear, 12, LOCTEXT("Ch6", "Room 329 - The Drawing"),
			LOCTEXT("Ch6Line", "Three-twenty-nine. The last one. Then we can talk about your bill."),
			KamraTags::Item_Evidence_ChildDrawing, LOCTEXT("Ev6", "A child's drawing"),
			LOCTEXT("Ev6Text", "The hotel in crayon, every window lit. A tall figure stands behind the desk. You are inside it, waving."), TEXT("SM_Evidence_ChildDrawing"));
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
	const int32 Pick = Stream.RandRange(0, 2);
	S.Creature = Pick == 0 ? EKamraCreatureKind::Stiltwalker : (Pick == 1 ? EKamraCreatureKind::Shear : EKamraCreatureKind::HollowGuests);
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
		UGameplayStatics::OpenLevel(World, Level);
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
	bInExpedition = true;
	Open(ExpeditionLevel);
}

void UKamraRunSubsystem::ExpeditionSurvived()
{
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
