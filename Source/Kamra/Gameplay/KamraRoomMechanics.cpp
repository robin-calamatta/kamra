// KAMRA — the rooms' chains of stages. See KamraRoomMechanics.h and Docs/ROOM_PUZZLES.md.

#include "Gameplay/KamraRoomMechanics.h"
#include "Kamra.h"
#include "AI/KamraStiltwalker.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Gameplay/KamraAdventure.h"
#include "Gameplay/KamraFear.h"
#include "Gameplay/KamraNightmareFX.h"
#include "Inventory/KamraInventoryComponent.h"
#include "KamraGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "UI/KamraHUD.h"

#define LOCTEXT_NAMESPACE "KamraRooms"

namespace KamraChainLocal
{
	using EM = EKamraStageMode;
	FText T(const TCHAR* S) { return FText::FromString(S); }
	TArray<FText> Settings(std::initializer_list<const TCHAR*> List) { TArray<FText> Out; for (const TCHAR* S : List) { Out.Add(FText::FromString(S)); } return Out; }
	FKamraPartDef Part(const FText& Label, FName Mesh, FName Sound, bool bWall = false, const FText& Line = FText::GetEmpty())
	{
		FKamraPartDef P; P.Label = Label; P.Mesh = Mesh; P.Sound = Sound; P.bOnWall = bWall; P.Line = Line; return P;
	}
	FKamraPartDef Setting(const FText& Label, FName Mesh, TArray<FText> States, int32 Target, FName Sound, bool bWall = false)
	{
		FKamraPartDef P = Part(Label, Mesh, Sound, bWall); P.States = MoveTemp(States); P.Target = Target; return P;
	}
	void Play(const AActor* At, FName Name, float Volume = 0.9f)
	{
		if (!Name.IsNone()) { if (USoundBase* S = FKamraNightmare::Sound(*Name.ToString())) { UGameplayStatics::PlaySoundAtLocation(At, S, At->GetActorLocation(), Volume); } }
	}
	void Play2D(const UObject* Context, const TCHAR* Name, float Volume = 0.8f)
	{
		if (USoundBase* S = FKamraNightmare::Sound(Name)) { UGameplayStatics::PlaySound2D(Context, S, Volume); }
	}
	void Say(const UObject* Context, const FText& Line, float Seconds = 6.0f)
	{
		if (Line.IsEmpty()) { return; }
		if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(Context, 0)) { AKamraHUD::ShowMessageFor(Pawn, Line, Seconds); }
		AKamraHUD::SpeakFor(Context, Line);
	}

	TArray<FKamraChainDef> MakeChains()
	{
		TArray<FKamraChainDef> All;
		const FName Valve(TEXT("SM_PipeRun_4m")), Bell(TEXT("SFX_Desk_Bell")), Knock(TEXT("SFX_Wall_Knock_Hollow")), Water(TEXT("SFX_Water_Wade_02"));
		const FName KeyS(TEXT("SFX_Key_Pickup")), Unlock(TEXT("SFX_Door_Unlock")), TypeS(TEXT("SFX_Typewriter_Key")), Tick(TEXT("SFX_Flashlight_Click"));

		// ---------------------------------------------------------------- 313: Agnes Kell, the bath
		{
			FKamraChainDef C; C.Room = 313;
			C.MemoryTitle = LOCTEXT("M313T", "Agnes's memory: the knock at the door");
			C.MemoryText = LOCTEXT("M313", "Steam. A radio in the next room. Agnes in the bath, humming, and a knock at the door: two, then one. Gerald's knock. She calls out that it is open. It is not Gerald who comes in.");
			C.Tableau = { TEXT("SM_BathGhost"), TEXT("SM_Bellman") };
			FKamraStageDef Drain; Drain.Mode = EM::State;
			Drain.Objective = LOCTEXT("313S1O", "Drain the bath: set the four valves the way the grout says (read it in the mirror)");
			Drain.Intro = LOCTEXT("313S1I", "The water is up to your knees and still rising. On the tiled wall, four valves on a copper pipe, and under each one a word scratched through the grout, backwards. The mirror across the room reads it the right way round.");
			Drain.Tip = LOCTEXT("313S1T", "Tip: stand at the mirror and read the grout in it, left to right. Each word belongs to the valve above it.");
			Drain.bPipeBoard = true; // the clue is the grout under the valves (OPEN SHUT OPEN OPEN), not writing on a wall
			Drain.Done = LOCTEXT("313S1D", "The pipe knocks, and coughs, and the water goes out of the room with a long sucking breath, all at once, towards the drain in the middle of the floor.");
			for (int32 I = 0; I < 4; ++I)
			{
				static const int32 Targets[] = { 1, 0, 1, 1 };
				Drain.Parts.Add(Setting(FText::Format(LOCTEXT("313Valve", "valve {0}"), I + 1), Valve, Settings({ TEXT("shut"), TEXT("open") }), Targets[I], Water, true));
			}
			C.Stages.Add(Drain);
			FKamraStageDef Ring; Ring.Mode = EM::Use;
			Ring.Objective = LOCTEXT("313S2O", "Reach into the drain");
			Ring.Intro = LOCTEXT("313S2I", "Something glints in the drain. A ring, caught in the grille.");
			Ring.Parts.Add(Part(LOCTEXT("313Drain", "the drain"), TEXT("SM_Sink_Steel"), Water, false,
				LOCTEXT("313Grab", "You get two fingers round the ring and something in the pipe closes on your wrist, cold and very strong, and holds on. Then it lets go. The ring is in your hand: GERALD - AGNES - 1938.")));
			Ring.Done = LOCTEXT("313S2D", "From the door of the room, a knock. Two, then one.");
			C.Stages.Add(Ring);
			FKamraStageDef Door; Door.Mode = EM::Order; Door.bListen = true; Door.ListenLabel = LOCTEXT("313Listen", "Listen at the door");
			Door.Objective = LOCTEXT("313S3O", "Answer the door the way Gerald knocked");
			Door.Intro = LOCTEXT("313S3I", "Somebody is knocking on the inside of the bathroom door. On the high panel, then the low. Listen to it, and knock it back.");
			Door.Parts = { Part(LOCTEXT("313High", "the high panel"), TEXT("SM_Door_Leaf"), Knock, true), Part(LOCTEXT("313Low", "the low panel"), NAME_None, TEXT("SFX_Wall_Knock_Solid"), true) };
			Door.Order = { 0, 0, 1, 0 };
			Door.Done = LOCTEXT("313S3D", "On the other side of the door, Agnes laughs, the way you laugh when someone you love comes home late.");
			C.Stages.Add(Door);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 314: Lorna Vale, the Winter Ball
		{
			FKamraChainDef C; C.Room = 314;
			C.MemoryTitle = LOCTEXT("M314T", "Lorna's memory: the last waltz");
			C.MemoryText = LOCTEXT("M314", "The ballroom full. Lorna in silver, counting her guests. The band starts the last waltz and every couple turns at once, and in the middle of the floor a boy in a dressing gown is standing still, holding a lighter, watching them.");
			C.Tableau = { TEXT("SM_Res_Evelyn"), TEXT("SM_Res_Harrow"), TEXT("SM_Waitress") };
			FKamraStageDef Card; Card.Mode = EM::Use;
			Card.Objective = LOCTEXT("314S1O", "Find Lorna's dance card");
			Card.Intro = LOCTEXT("314S1I", "The party has been laid out for you: the tables, the glasses, the gramophone with four records stacked beside it. On one of the tables, a dance card.");
			Card.Parts.Add(Part(LOCTEXT("314Card", "the dance card"), TEXT("SM_Evidence_LedgerPage"), TEXT("SFX_Key_Handover"), false,
				LOCTEXT("314CardL", "Lorna's dance card, the pencil still tied to it. 1. THE BLUE ROOM. 2. SLEIGH BELLS. 3. A FOXTROT FOR FRANK. 4. THE LAST WALTZ. Someone has underlined the last one so hard the pencil went through.")));
			Card.Done = LOCTEXT("314S1D", "The records beside the gramophone have names on their sleeves.");
			C.Stages.Add(Card);
			FKamraStageDef Band; Band.Mode = EM::Order;
			Band.Objective = LOCTEXT("314S2O", "Play the four records in the order on the dance card");
			Band.Intro = LOCTEXT("314S2I", "Play them in the order she danced them.");
			Band.Parts = { Part(LOCTEXT("314R1", "the record: Sleigh Bells"), TEXT("SM_Toy_MusicBox"), TEXT("SFX_Piano_Note_E")),
				Part(LOCTEXT("314R2", "the record: The Last Waltz"), TEXT("SM_Toy_MusicBox"), TEXT("SFX_Piano_Note_A")),
				Part(LOCTEXT("314R3", "the record: The Blue Room"), TEXT("SM_Toy_MusicBox"), TEXT("SFX_Piano_Note_C")),
				Part(LOCTEXT("314R4", "the record: A Foxtrot for Frank"), TEXT("SM_Toy_MusicBox"), TEXT("SFX_Piano_Note_G")) };
			Band.Order = { 2, 0, 3, 1 };
			Band.Done = LOCTEXT("314S2D", "The last waltz starts on its own, very far away, and the chairs round the tables turn to face the floor.");
			C.Stages.Add(Band);
			FKamraStageDef Dance; Dance.Mode = EM::Order; Dance.bListen = true; Dance.ListenLabel = LOCTEXT("314Watch", "Watch the floor");
			Dance.Objective = LOCTEXT("314S3O", "Dance the last waltz: step where the floor lights, in the same order");
			Dance.Intro = LOCTEXT("314S3I", "Four places on the floor glow in turn, one, two, three, the way somebody danced them. Dance it back.");
			for (int32 I = 0; I < 4; ++I) { Dance.Parts.Add(Part(FText::Format(LOCTEXT("314Step", "a step ({0})"), I + 1), TEXT("SM_Rug_Oval"), TEXT("SFX_Piano_Note_D"))); }
			Dance.Order = { 1, 3, 0, 2, 1 };
			Dance.Done = LOCTEXT("314S3D", "Everybody in the room claps at once. Then the lights go out, the way they went out that night.");
			C.Stages.Add(Dance);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 315: Silas Orme, the bell captain
		{
			FKamraChainDef C; C.Room = 315;
			C.MemoryTitle = LOCTEXT("M315T", "Orme's memory: the doors locked from outside");
			C.MemoryText = LOCTEXT("M315", "The board lighting up, every bell on it ringing at once, every room calling down. Orme with the master keys, going along the corridor, turning each key, very calmly, because the doctor told him to. Then the smoke.");
			C.Tableau = { TEXT("SM_Bellman") };
			FKamraStageDef Board; Board.Mode = EM::Order; Board.bListen = true; Board.ListenLabel = LOCTEXT("315Listen", "Wait for the bells");
			Board.Objective = LOCTEXT("315S1O", "Answer the call bells in the order they rang");
			Board.Intro = LOCTEXT("315S1I", "The bell board on the wall: five rooms, five little brass bells. Somebody is ringing down. Answer them as they rang.");
			for (const TCHAR* Number : { TEXT("311"), TEXT("312"), TEXT("313"), TEXT("314"), TEXT("316") })
			{
				Board.Parts.Add(Part(FText::Format(LOCTEXT("315Bell", "the bell for {0}"), FText::FromString(Number)), TEXT("SM_DeskBell"), Bell, true));
			}
			Board.Order = { 2, 0, 4, 2, 1 };
			Board.Done = LOCTEXT("315S1D", "The bells stop together. Behind you, three suitcases have been set down by the door.");
			C.Stages.Add(Board);
			FKamraStageDef Tags; Tags.Mode = EM::State;
			Tags.Objective = LOCTEXT("315S2O", "Tag the three suitcases for the rooms that rang twice, once and last");
			Tags.Intro = LOCTEXT("315S2I", "Three cases, three blank tags. The rooms that rang: twice, once, and last of all.");
			Tags.Clue = LOCTEXT("315S2C", "TWICE . ONCE . LAST");
			Tags.Tip = LOCTEXT("315S2T", "Tip: think back to the bells. 313 rang twice. 311 was the first to ring once. 312 rang last of all. Tag the cases in that order.");
			Tags.bShowRight = true;
			const TArray<FText> Rooms = Settings({ TEXT("311"), TEXT("312"), TEXT("313"), TEXT("314"), TEXT("316") });
			Tags.Parts = { Setting(LOCTEXT("315Case1", "the first case"), TEXT("SM_Suitcase_Old"), Rooms, 2, KeyS), Setting(LOCTEXT("315Case2", "the second case"), TEXT("SM_Suitcase_Old"), Rooms, 0, KeyS),
				Setting(LOCTEXT("315Case3", "the third case"), TEXT("SM_Suitcase_Old"), Rooms, 1, KeyS) };
			Tags.Done = LOCTEXT("315S2D", "The key rack on the wall swings open like a cupboard.");
			C.Stages.Add(Tags);
			FKamraStageDef Keys; Keys.Mode = EM::State;
			Keys.Objective = LOCTEXT("315S3O", "Hang the master keys back where Orme kept them");
			Keys.Intro = LOCTEXT("315S3I", "Four hooks, four keys on a ring. A note pinned above them in a careful hand.");
			Keys.Clue = LOCTEXT("315S3C", "RED - FIRE . IRON - KITCHEN\nWHITE TAG - WARD . BRASS - ROOF");
			Keys.Tip = LOCTEXT("315S3T", "Tip: Orme's note pairs them. The red key on FIRE, the iron key on KITCHEN, the white-tagged key on WARD, the small brass key on ROOF. A key on its right hook stops swinging.");
			Keys.bShowRight = true;
			const TArray<FText> KeyNames = Settings({ TEXT("the red key"), TEXT("the iron key"), TEXT("the small brass key"), TEXT("the key with a white tag") });
			Keys.Parts = { Setting(LOCTEXT("315Hook1", "the hook marked FIRE"), TEXT("SM_KeyRingLarge"), KeyNames, 0, KeyS, true), Setting(LOCTEXT("315Hook2", "the hook marked KITCHEN"), TEXT("SM_KeyRingLarge"), KeyNames, 1, KeyS, true),
				Setting(LOCTEXT("315Hook3", "the hook marked WARD"), TEXT("SM_KeyRingLarge"), KeyNames, 3, KeyS, true), Setting(LOCTEXT("315Hook4", "the hook marked ROOF"), TEXT("SM_KeyRingLarge"), KeyNames, 2, KeyS, true) };
			Keys.Done = LOCTEXT("315S3D", "Every door in the corridor outside locks at once, a long row of clicks going away from you.");
			C.Stages.Add(Keys);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 318: June Ashby, room service
		{
			FKamraChainDef C; C.Room = 318;
			C.MemoryTitle = LOCTEXT("M318T", "June's memory: the tray at the door");
			C.MemoryText = LOCTEXT("M318", "June outside 312 with the tray, a boiled egg, toast, warm milk for the little girl. She knocks. A boy opens the door, smiles at her very politely, and says his sister isn't hungry any more.");
			C.Tableau = { TEXT("SM_Waitress"), TEXT("SM_Charlotte") };
			FKamraStageDef Spike; Spike.Mode = EM::Use;
			Spike.Objective = LOCTEXT("318S1O", "Read the order tickets on the spike");
			Spike.Intro = LOCTEXT("318S1I", "Room service. A trolley, four covered dishes, and the order spike by the hatch.");
			Spike.Parts.Add(Part(LOCTEXT("318Spike", "the order spike"), TEXT("SM_Evidence_RoomServiceTicket"), TEXT("SFX_Key_Handover"), false,
				LOCTEXT("318SpikeL", "Four tickets, newest on top. 312: EGG, TOAST, WARM MILK. 314: CHAMPAGNE. 316: SOUP. 313: TEA. Under them all, a fifth, in a child's capitals: NOTHING FOR CHARLOTTE.")));
			C.Stages.Add(Spike);
			FKamraStageDef Trolley; Trolley.Mode = EM::Order;
			Trolley.Objective = LOCTEXT("318S2O", "Load the trolley in the order the tickets were taken (oldest first)");
			Trolley.Intro = LOCTEXT("318S2I", "Oldest at the back. That was how June always did it.");
			Trolley.Parts = { Part(LOCTEXT("318Tea", "the tea"), TEXT("SM_ServiceCart_Tray"), Tick), Part(LOCTEXT("318Soup", "the soup"), TEXT("SM_ServiceCart_Tray"), Tick),
				Part(LOCTEXT("318Champagne", "the champagne"), TEXT("SM_ServiceCart_Tray"), Tick), Part(LOCTEXT("318Egg", "the egg and the warm milk"), TEXT("SM_ServiceCart_Tray"), Tick) };
			Trolley.Order = { 0, 1, 2, 3 };
			Trolley.Done = LOCTEXT("318S2D", "The trolley rolls a little way by itself, towards the doors.");
			C.Stages.Add(Trolley);
			FKamraStageDef Deliver; Deliver.Mode = EM::Pick; Deliver.Right = 2; Deliver.bHint = true; Deliver.HintSound = TEXT("SFX_Wall_Knock_Solid");
			Deliver.Objective = LOCTEXT("318S3O", "Take the last tray to the right door");
			Deliver.Intro = LOCTEXT("318S3I", "Five doors along the wall where there was one. None of them have numbers. One of them is knocking back.");
			for (int32 I = 0; I < 5; ++I) { Deliver.Parts.Add(Part(FText::Format(LOCTEXT("318Door", "a door ({0})"), I + 1), TEXT("SM_Door_Leaf"), Knock, true, LOCTEXT("318Wrong", "Nobody. Then, from all the other doors at once: \"Wrong room.\""))); }
			Deliver.Done = LOCTEXT("318S3D", "The door opens a crack. A boy's hand comes out for the tray.");
			C.Stages.Add(Deliver);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 320: Tommy Price, hide and seek
		{
			FKamraChainDef C; C.Room = 320;
			C.MemoryTitle = LOCTEXT("M320T", "Tommy's memory: nobody came to find him");
			C.MemoryText = LOCTEXT("M320", "Tommy inside the wall, knees to his chin, grinning, the best hiding place in the whole hotel. Counting. Waiting. He can smell smoke. He stays very still, because if you come out you lose.");
			C.Tableau = { TEXT("SM_Charlotte") };
			FKamraStageDef Count; Count.Mode = EM::Wait; Count.WaitSeconds = 20.0f;
			Count.Objective = LOCTEXT("320S1O", "Stand at the clock, face the wall, and count to twenty");
			Count.Intro = LOCTEXT("320S1I", "\"You're it,\" says a boy's voice from everywhere. \"Face the clock and count to twenty. No peeking. And don't move.\"");
			Count.Parts.Add(Part(LOCTEXT("320Clock", "the wall clock"), TEXT("SM_WallClock"), TEXT("SFX_Clock_Tick_Loop"), true));
			Count.Done = LOCTEXT("320S1D", "\"Coming, ready or not!\" you hear yourself say, in a boy's voice.");
			C.Stages.Add(Count);
			FKamraStageDef Seek; Seek.Mode = EM::Pick; Seek.Right = 3; Seek.bHint = true; Seek.HintSound = TEXT("SFX_Wall_Scratch_Loop");
			Seek.Objective = LOCTEXT("320S2O", "Find which panel he is behind: listen");
			Seek.Intro = LOCTEXT("320S2I", "Six panels in the walls. Somewhere a boy is trying very hard not to laugh.");
			for (int32 I = 0; I < 6; ++I) { Seek.Parts.Add(Part(FText::Format(LOCTEXT("320Panel", "a wall panel ({0})"), I + 1), NAME_None, Knock, true, LOCTEXT("320Empty", "Empty. Dust, and a toy soldier, and the giggle somewhere else now."))); }
			Seek.Done = LOCTEXT("320S2D", "\"Found me,\" he whispers. \"Now you hide. Hide properly. It's coming.\"");
			C.Stages.Add(Seek);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 322: Margaret Harrow, dressing for dinner
		{
			FKamraChainDef C; C.Room = 322;
			C.MemoryTitle = LOCTEXT("M322T", "Margaret's memory: the face behind her in the mirror");
			C.MemoryText = LOCTEXT("M322", "Margaret at the vanity, the green gown, pinning her hat. She smiles at herself. In the mirror, over her shoulder, a boy is standing in the wardrobe with the door a little open, watching her, and she does not see him.");
			C.Tableau = { TEXT("SM_Res_Evelyn") };
			FKamraStageDef Dress; Dress.Mode = EM::State;
			Dress.Objective = LOCTEXT("322S1O", "Dress the form the way Margaret dressed for dinner");
			Dress.Intro = LOCTEXT("322S1I", "A dress form in the middle of the room, and her things laid out on the bed. Her portrait hangs by the door.");
			Dress.Clue = LOCTEXT("322S1C", "THE VEIL . THE GREEN\nTHE LONG GLOVES");
			Dress.Parts = { Setting(LOCTEXT("322Hat", "the hat"), TEXT("SM_Mannequin_Stand"), Settings({ TEXT("the cloche"), TEXT("the hat with the veil"), TEXT("bare-headed") }), 1, Tick),
				Setting(LOCTEXT("322Gown", "the gown"), TEXT("SM_Mannequin_Stand"), Settings({ TEXT("the black"), TEXT("the silver"), TEXT("the green") }), 2, Tick),
				Setting(LOCTEXT("322Gloves", "the gloves"), TEXT("SM_Mannequin_Stand"), Settings({ TEXT("no gloves"), TEXT("the short gloves"), TEXT("the long gloves") }), 2, Tick) };
			Dress.Done = LOCTEXT("322S1D", "The vanity lamp comes on by itself and throws the dress form's shadow up the wall like a woman leaning over you.");
			C.Stages.Add(Dress);
			FKamraStageDef Lamp; Lamp.Mode = EM::State;
			Lamp.Objective = LOCTEXT("322S2O", "Turn the vanity lamp until the shadow points at the hour she went down");
			Lamp.Intro = LOCTEXT("322S2I", "Turn the lamp and the shadow swings round the wall like the hand of a clock. Dinner was at eight.");
			Lamp.Parts.Add(Setting(LOCTEXT("322Lamp", "the vanity lamp"), TEXT("SM_BankersLamp"), Settings({ TEXT("six"), TEXT("seven"), TEXT("eight"), TEXT("nine"), TEXT("ten") }), 2, Tick));
			Lamp.Done = LOCTEXT("322S2D", "Eight. Somewhere below, a gong. Her clock on the mantel starts, and stops at the wrong time.");
			C.Stages.Add(Lamp);
			FKamraStageDef Clock; Clock.Mode = EM::State;
			Clock.Objective = LOCTEXT("322S3O", "Set her clock to the time on her last letter");
			Clock.Intro = LOCTEXT("322S3I", "A letter on the vanity, never sent: '...and I shall come down at a quarter to eight, my darling, so you shan't see me dressed until you see me dressed.'");
			Clock.Parts = { Setting(LOCTEXT("322Hour", "the clock's hour hand"), TEXT("SM_WallClock"), Settings({ TEXT("six"), TEXT("seven"), TEXT("eight") }), 1, Tick, true),
				Setting(LOCTEXT("322Minute", "the clock's minute hand"), NAME_None, Settings({ TEXT("o'clock"), TEXT("a quarter past"), TEXT("half past"), TEXT("a quarter to") }), 3, Tick, true) };
			Clock.Done = LOCTEXT("322S3D", "The clock chimes a quarter to the hour, and the wardrobe door, very slowly, opens a little.");
			C.Stages.Add(Clock);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 323: Paul Fenwick, photographer
		{
			FKamraChainDef C; C.Room = 323;
			C.MemoryTitle = LOCTEXT("M323T", "Paul's memory: the last photograph");
			C.MemoryText = LOCTEXT("M323", "Paul on the third-floor landing in 1983, the camera up, everybody posed for the anniversary picture, smiling. The flash. In the instant of it, every one of them is standing in a different place, much closer to the camera.");
			C.Tableau = { TEXT("SM_HollowGuest_A"), TEXT("SM_HollowGuest_B"), TEXT("SM_Res_Harrow") };
			FKamraStageDef Tray; Tray.Mode = EM::Order; Tray.MinGap = 6.0f;
			Tray.Objective = LOCTEXT("323S1O", "Develop the film: developer, stop bath, fixer - wait between each");
			Tray.Intro = LOCTEXT("323S1I", "Three trays under the red light, and a roll of film nobody ever developed. Too quick from one tray to the next and you lose it.");
			Tray.Parts = { Part(LOCTEXT("323Fix", "the fixer tray"), TEXT("SM_Sink_Steel"), Water), Part(LOCTEXT("323Dev", "the developer tray"), TEXT("SM_Sink_Steel"), Water), Part(LOCTEXT("323Stop", "the stop bath"), TEXT("SM_Sink_Steel"), Water) };
			Tray.Order = { 1, 2, 0 };
			Tray.Done = LOCTEXT("323S1D", "The print comes up out of the white very slowly. The third-floor landing. A crowd of guests. And you, at the front, holding the camera.");
			C.Stages.Add(Tray);
			FKamraStageDef Hang; Hang.Mode = EM::Pick; Hang.Right = 1;
			Hang.Objective = LOCTEXT("323S2O", "Hang the print where it was taken from");
			Hang.Intro = LOCTEXT("323S2I", "Three places it could have been taken from. Hold the print up and compare.");
			Hang.Parts = { Part(LOCTEXT("323P1", "the window"), TEXT("SM_PictureFrame"), Tick, true, LOCTEXT("323No", "No. The angle is wrong, and in the print, now, one of the guests has turned round.")),
				Part(LOCTEXT("323P2", "the doorway"), TEXT("SM_PictureFrame"), Tick, true), Part(LOCTEXT("323P3", "the mirror"), TEXT("SM_PictureFrame"), Tick, true, LOCTEXT("323No2", "No. In the print, the guest nearest the camera is closer than before.")) };
			Hang.Done = LOCTEXT("323S2D", "You hold the print up in the doorway and it matches exactly, except that in the room, now, the guests are here.");
			C.Stages.Add(Hang);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 324: Ruth Hale, Ward C
		{
			FKamraChainDef C; C.Room = 324;
			C.MemoryTitle = LOCTEXT("M324T", "Ruth's memory: the injection");
			C.MemoryText = LOCTEXT("M324", "Ruth at the bed in the treatment room, the syringe ready, Voss in the doorway nodding. The boy in the bed is twenty-three and asking for his sister. She does what she was told. She has never stopped doing it.");
			C.Tableau = { TEXT("SM_HollowGuest_A") };
			FKamraStageDef Chart; Chart.Mode = EM::Use;
			Chart.Objective = LOCTEXT("324S1O", "Read the patient's chart");
			Chart.Intro = LOCTEXT("324S1I", "A treatment room, tiled to the ceiling. A bed with straps. A chart on a clipboard hanging from the foot of it.");
			Chart.Parts.Add(Part(LOCTEXT("324Chart", "the chart"), TEXT("SM_Evidence_LedgerPage"), TEXT("SFX_Key_Handover"), false,
				LOCTEXT("324ChartL", "PATIENT 014 - MERCER, D. Every night: the white tablets, then the brown bottle, then the injection. NOTE: one bottle on the trolley is not what its label says. Weigh them.")));
			C.Stages.Add(Chart);
			FKamraStageDef Scales; Scales.Mode = EM::Pick; Scales.Right = 2;
			Scales.Objective = LOCTEXT("324S2O", "Weigh the bottles and take away the wrong one");
			Scales.Intro = LOCTEXT("324S2I", "Three brown bottles, the same label on each. A brass scale.");
			Scales.Parts = { Part(LOCTEXT("324B1", "the first bottle"), TEXT("SM_GlassBottle"), Tick, false, LOCTEXT("324B1L", "Forty grams. What it says.")),
				Part(LOCTEXT("324B2", "the second bottle"), TEXT("SM_GlassBottle"), Tick, false, LOCTEXT("324B2L", "Forty grams. What it says.")),
				Part(LOCTEXT("324B3", "the third bottle"), TEXT("SM_GlassBottle"), Tick, false) };
			Scales.Done = LOCTEXT("324S2D", "Sixty-one grams, and it is not syrup in it. You put it in your pocket. In the bed, under the sheet, something sits up.");
			C.Stages.Add(Scales);
			FKamraStageDef Round; Round.Mode = EM::Order;
			Round.Objective = LOCTEXT("324S3O", "Give the patient his round in the order on the chart");
			Round.Intro = LOCTEXT("324S3I", "He is waiting for his round. He always waits.");
			Round.Parts = { Part(LOCTEXT("324Inj", "the injection"), TEXT("SM_ServiceCart_Tray"), Tick), Part(LOCTEXT("324Tab", "the white tablets"), TEXT("SM_ServiceCart_Tray"), Tick),
				Part(LOCTEXT("324Bot", "the brown bottle"), TEXT("SM_ServiceCart_Tray"), Tick) };
			Round.Order = { 1, 2, 0 };
			Round.Done = LOCTEXT("324S3D", "He lies down again. \"Thank you, nurse,\" he says, in your voice.");
			C.Stages.Add(Round);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 325: Ellen Mercer, the old house
		{
			FKamraChainDef C; C.Room = 325;
			C.MemoryTitle = LOCTEXT("M325T", "Ellen's memory: the car in the snow");
			C.MemoryText = LOCTEXT("M325", "The kitchen in the valley, the stove going, Ellen at the window with the curtain held back. The car's lights going down the drive into the snow, a boy in the back seat looking at her through the glass. She calls his name. She keeps calling it after the lights have gone.");
			C.Tableau = { TEXT("SM_Res_Evelyn") };
			FKamraStageDef Stove; Stove.Mode = EM::Order;
			Stove.Objective = LOCTEXT("325S1O", "Light the stove: paper, kindling, logs, then the match");
			Stove.Intro = LOCTEXT("325S1I", "It is freezing in the old kitchen. The stove is cold. The things to light it are by the door.");
			Stove.Parts = { Part(LOCTEXT("325Logs", "the logs"), NAME_None, Tick), Part(LOCTEXT("325Match", "the matches"), NAME_None, TEXT("SFX_Candle_Light")),
				Part(LOCTEXT("325Paper", "the newspaper"), TEXT("SM_Evidence_LedgerPage"), Tick), Part(LOCTEXT("325Kindling", "the kindling"), NAME_None, Tick) };
			Stove.Order = { 2, 3, 0, 1 };
			Stove.Done = LOCTEXT("325S1D", "The stove takes. The window over the sink steams up, and somebody has already written in the steam: 9 . 40");
			C.Stages.Add(Stove);
			FKamraStageDef Clock; Clock.Mode = EM::State;
			Clock.Objective = LOCTEXT("325S2O", "Set the kitchen clock to the time in the steam");
			Clock.Intro = LOCTEXT("325S2I", "The kitchen clock has stopped. She stopped it.");
			Clock.Parts = { Setting(LOCTEXT("325Hour", "the clock's hour hand"), TEXT("SM_WallClock"), Settings({ TEXT("eight"), TEXT("nine"), TEXT("ten") }), 1, Tick, true),
				Setting(LOCTEXT("325Min", "the clock's minute hand"), NAME_None, Settings({ TEXT("o'clock"), TEXT("twenty"), TEXT("forty") }), 2, Tick, true) };
			Clock.Done = LOCTEXT("325S2D", "Headlights go across the ceiling, the way they did.");
			C.Stages.Add(Clock);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 326: Daniel, the reflection
		{
			FKamraChainDef C; C.Room = 326;
			C.MemoryTitle = LOCTEXT("M326T", "Daniel's memory: practising a face");
			C.MemoryText = LOCTEXT("M326", "A bathroom in the valley. A boy of twelve at the mirror, practising a sad face for when they ask him about the fire. He gets it right. He keeps it on, to see how long he can hold it. He is still holding it.");
			FKamraStageDef Typing; Typing.Mode = EM::State;
			Typing.Objective = LOCTEXT("326S1O", "Type what the reflection writes on the glass");
			Typing.Intro = LOCTEXT("326S1I", "A typewriter on the vanity. In the mirror, your reflection is writing on the glass with its finger, slowly, backwards, so that you can read it.");
			Typing.Clue = LOCTEXT("326S1C", "S T A Y");
			const TArray<FText> Letters = Settings({ TEXT("A"), TEXT("S"), TEXT("T"), TEXT("Y"), TEXT("O"), TEXT("U") });
			Typing.Parts = { Setting(LOCTEXT("326L1", "the first letter"), TEXT("SM_Typewriter"), Letters, 1, TypeS), Setting(LOCTEXT("326L2", "the second letter"), NAME_None, Letters, 2, TypeS),
				Setting(LOCTEXT("326L3", "the third letter"), NAME_None, Letters, 0, TypeS), Setting(LOCTEXT("326L4", "the fourth letter"), NAME_None, Letters, 3, TypeS) };
			Typing.Done = LOCTEXT("326S1D", "The carriage returns by itself. In the mirror, your reflection nods, and steps back from the glass to let you in.");
			C.Stages.Add(Typing);
			FKamraStageDef Step; Step.Mode = EM::Use;
			Step.Objective = LOCTEXT("326S2O", "Step through the mirror");
			Step.Intro = LOCTEXT("326S2I", "The mirror has no glass in it any more.");
			Step.Parts.Add(Part(LOCTEXT("326Mirror", "the mirror"), TEXT("SM_Mirror_Wall"), TEXT("SFX_Whispers_Loop"), true, LOCTEXT("326Through", "You step through. It is the same room, the other way round, and the boy in it is very pleased to see you.")));
			C.Stages.Add(Step);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 327: Charlotte, the storage room
		{
			FKamraChainDef C; C.Room = 327;
			C.MemoryTitle = LOCTEXT("M327T", "Charlotte's memory: who had the lighter");
			C.MemoryText = LOCTEXT("M327", "The storage room. Charlotte in the cupboard, playing house with her blocks, because her brother told her it was the best hiding place in the world. The smell of the lighter. The door, and the key turning, and his voice through it, very kind, saying count to a hundred.");
			C.Tableau = { TEXT("SM_Charlotte") };
			FKamraStageDef Toys; Toys.Mode = EM::Order;
			Toys.Objective = LOCTEXT("327S1O", "Give Charlotte back her toys in the order she lost them");
			Toys.Intro = LOCTEXT("327S1I", "Her toys are all over the room. On the cupboard door, in a six-year-old's writing, a list.");
			Toys.Clue = LOCTEXT("327S1C", "BLOCK . TOP\nMUSIC BOX");
			Toys.Parts = { Part(LOCTEXT("327Top", "the spinning top"), TEXT("SM_Toy_SpinningTop"), Tick), Part(LOCTEXT("327Box", "the music box"), TEXT("SM_Toy_MusicBox"), TEXT("SFX_Nursery_MusicBox")),
				Part(LOCTEXT("327Block", "the wooden block"), TEXT("SM_Toy_Block"), Tick) };
			Toys.Order = { 2, 0, 1 };
			Toys.Done = LOCTEXT("327S1D", "\"Thank you,\" says the cupboard. \"Now find where you dropped it. You dropped it, Danny. Under the floor.\"");
			C.Stages.Add(Toys);
			FKamraStageDef Lighter; Lighter.Mode = EM::Pick; Lighter.Right = 3; Lighter.bHint = true; Lighter.HintSound = TEXT("SFX_Flashlight_Click");
			Lighter.Objective = LOCTEXT("327S2O", "Find the lighter under the floorboards (listen for the click)");
			Lighter.Intro = LOCTEXT("327S2I", "Five loose boards. Under one of them, something goes click, click, the way a lighter does when the flint is worn.");
			for (int32 I = 0; I < 5; ++I) { Lighter.Parts.Add(Part(FText::Format(LOCTEXT("327Board", "a loose board ({0})"), I + 1), NAME_None, Tick, false, LOCTEXT("327Nothing", "Mouse droppings, a hair ribbon, cold. Behind you, the cupboard door opens a little further."))); }
			Lighter.Done = LOCTEXT("327S2D", "A silver lighter, engraved D.M. It is warm.");
			C.Stages.Add(Lighter);
			All.Add(C);
		}
		// ---------------------------------------------------------------- 328: Dr. Voss, the front desk
		{
			FKamraChainDef C; C.Room = 328;
			C.MemoryTitle = LOCTEXT("M328T", "Voss's memory: the day you came");
			C.MemoryText = LOCTEXT("M328", "The front desk in daylight, 1976. A policeman with his hand on a boy's shoulder. Voss turns the register round and holds out the pen, and the boy signs it without being asked, very neatly, as if he had practised.");
			C.Tableau = { TEXT("SM_Res_Harrow") };
			FKamraStageDef Hooks; Hooks.Mode = EM::State;
			Hooks.Objective = LOCTEXT("328S1O", "Hang each guest's key on their room's hook");
			Hooks.Intro = LOCTEXT("328S1I", "The key rack behind the desk, and the register open beside it. Every guest is in the register. None of the keys are on the hooks.");
			Hooks.Clue = LOCTEXT("328S1C", "KELL 313 . VALE 314\nORME 315 . ASHBY 318");
			Hooks.Tip = LOCTEXT("328S1T", "Tip: the register says who stayed where. Kell in 313, Vale in 314, Orme in 315, Ashby in 318. Turn each hook until it holds that guest's key; a key on its right hook stops swinging.");
			Hooks.bShowRight = true;
			const TArray<FText> Names = Settings({ TEXT("Ashby's key"), TEXT("Kell's key"), TEXT("Orme's key"), TEXT("Vale's key") });
			Hooks.Parts = { Setting(LOCTEXT("328H313", "hook 313"), TEXT("SM_KeyCubbyWall"), Names, 1, KeyS, true), Setting(LOCTEXT("328H314", "hook 314"), NAME_None, Names, 3, KeyS, true),
				Setting(LOCTEXT("328H315", "hook 315"), NAME_None, Names, 2, KeyS, true), Setting(LOCTEXT("328H318", "hook 318"), NAME_None, Names, 0, KeyS, true) };
			Hooks.Done = LOCTEXT("328S1D", "One hook is still empty. 312. The register turns its own page.");
			C.Stages.Add(Hooks);
			FKamraStageDef Sign; Sign.Mode = EM::Use;
			Sign.Objective = LOCTEXT("328S2O", "Sign the register");
			Sign.Intro = LOCTEXT("328S2I", "The register is open at a blank line. The pen is waiting.");
			Sign.Parts.Add(Part(LOCTEXT("328Register", "the register"), TEXT("SM_GuestRegister"), TEXT("SFX_Key_Handover"), false, LOCTEXT("328Signed", "You sign it. Daniel Mercer. The ink is already dry. It always was.")));
			C.Stages.Add(Sign);
			All.Add(C);
		}
		return All;
	}
}
using namespace KamraChainLocal;

const FKamraChainDef* FKamraRoomChains::Find(int32 Room)
{
	static const TArray<FKamraChainDef> All = MakeChains();
	return All.FindByPredicate([Room](const FKamraChainDef& D) { return D.Room == Room; });
}

// ------------------------------------------------------------------ The chain

AKamraRoomChain::AKamraRoomChain()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

AKamraRoomChain* AKamraRoomChain::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) { return nullptr; }
	for (TActorIterator<AKamraRoomChain> It(World); It; ++It) { return *It; }
	return nullptr;
}

const FKamraStageDef* AKamraRoomChain::Current() const
{
	const FKamraChainDef* D = Def();
	return D && D->Stages.IsValidIndex(Stage) ? &D->Stages[Stage] : nullptr;
}

FText AKamraRoomChain::Objective() const
{
	const FKamraChainDef* D = Def();
	if (!D) { return FText::GetEmpty(); }
	if (bMemory) { return LOCTEXT("EscapeObj", "Get out. It is awake. Hide if you have to."); }
	const FKamraStageDef* S = Current();
	return S ? FText::Format(LOCTEXT("StageObj", "{0}  ({1}/{2})"), S->Objective, Stage + 1, D->Stages.Num() + 1) : FText::GetEmpty();
}

bool AKamraRoomChain::WantsBoard(int32 Room)
{
	const FKamraChainDef* D = FKamraRoomChains::Find(Room);
	if (D) { for (const FKamraStageDef& S : D->Stages) { if (S.bPipeBoard) { return true; } } }
	return false;
}

AKamraRoomChain* AKamraRoomChain::Build(UWorld* World, int32 Room, TArray<TPair<FVector, float>> FloorSpots, TArray<TPair<FVector, float>> WallSpots, int32 Seed,
	TOptional<TPair<FVector, float>> BoardSpot)
{
	const FKamraChainDef* D = FKamraRoomChains::Find(Room);
	if (!World || !D) { return nullptr; }
	FRandomStream R(Seed);
	auto Shuffle = [&R](TArray<TPair<FVector, float>>& Spots) { for (int32 I = Spots.Num() - 1; I > 0; --I) { Spots.Swap(I, R.RandRange(0, I)); } };
	Shuffle(FloorSpots);
	Shuffle(WallSpots);
	AKamraRoomChain* Chain = World->SpawnActor<AKamraRoomChain>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!Chain) { return nullptr; }
	Chain->Room = Room;
	UMaterialInterface* BoxMat = FKamraNightmare::Mat(TEXT("MI_Wood_WalnutDark"));
	auto Take = [](TArray<TPair<FVector, float>>& From, TArray<TPair<FVector, float>>& Other, TPair<FVector, float>& Out)
	{
		if (From.Num() > 0) { Out = From.Pop(); return true; }
		if (Other.Num() > 0) { Out = Other.Pop(); return true; }
		return false;
	};
	int32 Missing = 0;
	for (int32 S = 0; S < D->Stages.Num(); ++S)
	{
		const FKamraStageDef& StageDef = D->Stages[S];
		if (StageDef.bPipeBoard && StageDef.Mode == EKamraStageMode::State)
		{
			if (!BoardSpot.IsSet() && WallSpots.Num() > 0) { const TPair<FVector, float> W = WallSpots.Pop(); BoardSpot = TPair<FVector, float>(W.Key + FVector(0, 0, 120.0f), W.Value); }
			if (BoardSpot.IsSet())
			{
				Chain->BuildBoard(S, BoardSpot.GetValue(), BoxMat);
				continue;
			}
		}
		const int32 Count = StageDef.Parts.Num() + (StageDef.bListen ? 1 : 0);
		for (int32 P = 0; P < Count; ++P)
		{
			const bool bListen = P == StageDef.Parts.Num();
			FKamraPartDef Def = bListen ? Part(StageDef.ListenLabel, TEXT("SM_DeskBell"), TEXT("SFX_Desk_Bell")) : StageDef.Parts[P];
			TPair<FVector, float> Spot;
			if (!(Def.bOnWall ? Take(WallSpots, FloorSpots, Spot) : Take(FloorSpots, WallSpots, Spot))) { ++Missing; continue; }
			const FVector At = Spot.Key + FVector(0, 0, Def.bOnWall ? 130.0f : 0.0f);
			FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AKamraChainPart* Piece = World->SpawnActor<AKamraChainPart>(At, FRotator(0, Spot.Value, 0), Params))
			{
				Piece->Chain = Chain;
				Piece->StageIndex = S;
				Piece->PartIndex = bListen ? INDEX_NONE : P;
				Piece->Setup(Def, Def.Mesh.IsNone() ? nullptr : FKamraNightmare::KitMesh(*Def.Mesh.ToString()), BoxMat);
				Chain->Parts.Add(Piece);
			}
		}
	}
	// keep some wall for the clues
	for (int32 I = 0; I < 4 && WallSpots.Num() > 0; ++I) { Chain->ClueWalls.Add(WallSpots.Pop()); }
	if (Missing > 0) { UE_LOG(LogKamra, Warning, TEXT("Room chain %d: %d parts had nowhere to go."), Room, Missing); }
	Chain->BeginStage(0);
	UE_LOG(LogKamra, Display, TEXT("Room chain %d: %d stages, %d parts."), Room, D->Stages.Num(), Chain->Parts.Num());
	return Chain;
}

void AKamraRoomChain::BuildBoard(int32 StageIndex, const TPair<FVector, float>& Spot, UMaterialInterface* BoxMat)
{
	// A tiled panel on the wall with a copper pipe along it, the valves on the pipe, and under each valve its right
	// setting scratched into the grout mirror-wise. Across the room a mirror, so the words read true in the glass.
	UWorld* World = GetWorld();
	const FKamraStageDef& StageDef = Def()->Stages[StageIndex];
	const int32 N = StageDef.Parts.Num();
	const FRotator Facing(0.0f, Spot.Value, 0.0f);
	const FVector Fwd = Facing.Vector();
	const FVector Side = FRotator(0.0f, Spot.Value + 90.0f, 0.0f).Vector();
	const FVector Centre = Spot.Key; // on the wall face, 120 cm up
	const float Gap = 55.0f;
	const float Width = Gap * N + 40.0f;
	FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UMaterialInterface* Tile = FKamraNightmare::Mat(TEXT("MI_Tile_Ceramic"));
	UMaterialInterface* Brass = FKamraNightmare::Mat(TEXT("MI_Brass"));
	auto Slab = [&](const TCHAR* ShapeName, const FVector& At, const FRotator& Rot, const FVector& Scale, UMaterialInterface* Mat)
	{
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(At, Rot, Params);
		if (!A) { return; }
		A->SetMobility(EComponentMobility::Movable);
		UStaticMeshComponent* C = A->GetStaticMeshComponent();
		C->SetStaticMesh(FKamraNightmare::Shape(ShapeName));
		C->SetWorldScale3D(Scale);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Mat) { C->SetMaterial(0, Mat); }
		BoardActors.Add(A);
	};
	// the panel: tiles from 40 cm to 200 cm up, standing 3 cm proud of the wall
	Slab(TEXT("Cube"), Centre + Fwd * 1.5f, Facing, FVector(0.03f, Width / 100.0f, 1.6f), Tile ? Tile : BoxMat);
	// the pipe along it at 150 cm, and down from the ceiling at each end, with brackets
	const FVector PipeAt = Centre + Fwd * 12.0f + FVector(0, 0, 30.0f);
	const FRotator Along = FRotationMatrix::MakeFromZ(Side).Rotator();
	Slab(TEXT("Cylinder"), PipeAt, Along, FVector(0.07f, 0.07f, (Width - 10.0f) / 100.0f), Brass);
	for (const float End : { -1.0f, 1.0f })
	{
		const FVector Corner = PipeAt + Side * End * (Width * 0.5f - 8.0f);
		Slab(TEXT("Cylinder"), Corner + FVector(0, 0, 90.0f), FRotator::ZeroRotator, FVector(0.07f, 0.07f, 1.8f), Brass);
		Slab(TEXT("Cube"), Corner - Fwd * 6.0f, Facing, FVector(0.12f, 0.04f, 0.1f), Brass);
	}
	for (int32 P = 0; P < N; ++P)
	{
		const FKamraPartDef& PartDef = StageDef.Parts[P];
		const float Offset = (P - (N - 1) * 0.5f) * Gap;
		FActorSpawnParameters PartParams = Params;
		if (AKamraChainPart* Piece = World->SpawnActor<AKamraChainPart>(PipeAt + Side * Offset + Fwd * 12.0f, Facing, PartParams))
		{
			Piece->Chain = this;
			Piece->StageIndex = StageIndex;
			Piece->PartIndex = P;
			FKamraPartDef Plain = PartDef; Plain.Mesh = NAME_None;
			Piece->Setup(Plain, nullptr, BoxMat);
			Piece->MakeValve(Brass);
			Parts.Add(Piece);
		}
		// the word under it, scratched through the grout backwards
		const FString Word = PartDef.States.IsValidIndex(PartDef.Target) ? PartDef.States[PartDef.Target].ToString().ToUpper() : FString();
		if (ATextRenderActor* Text = World->SpawnActor<ATextRenderActor>(Centre + Fwd * 3.3f + Side * Offset + FVector(0, 0, -35.0f), Facing, Params))
		{
			Text->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			UTextRenderComponent* T = Text->GetTextRender();
			T->SetText(FText::FromString(Word));
			T->SetHorizontalAlignment(EHTA_Center);
			T->SetVerticalAlignment(EVRTA_TextCenter);
			T->SetWorldSize(15.0f);
			T->SetTextRenderColor(FColor(70, 22, 14));
			T->SetRelativeScale3D(FVector(1.0f, -1.0f, 1.0f)); // mirror writing
			BoardActors.Add(Text);
		}
	}
	// the mirror on the wall across the room, facing the board
	FCollisionQueryParams Query(SCENE_QUERY_STAT(KamraPipeBoardMirror), false);
	for (AActor* A : BoardActors) { Query.AddIgnoredActor(A); }
	for (AKamraChainPart* Piece : Parts) { Query.AddIgnoredActor(Piece); }
	for (const float Try : { 0.0f, 80.0f, -80.0f, 160.0f, -160.0f })
	{
		const FVector Start = Centre + Fwd * 40.0f + Side * Try + FVector(0, 0, 20.0f);
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Start, Start + Fwd * 2500.0f, ECC_Visibility, Query) && Cast<AStaticMeshActor>(Hit.GetActor()) && Hit.Distance > 150.0f
			&& FVector::DotProduct(Hit.ImpactNormal, -Fwd) > 0.9f)
		{
			const FTransform At(FRotator(0.0f, Spot.Value + 180.0f, 0.0f), Hit.ImpactPoint + Hit.ImpactNormal * 0.5f);
			if (AKamraMirror* Mirror = World->SpawnActorDeferred<AKamraMirror>(AKamraMirror::StaticClass(), At))
			{
				Mirror->Size = FVector2D(130.0f, 150.0f);
				Mirror->Lines = { LOCTEXT("313MirrorLine", "Behind you, the tiles under the valves. In the glass the scratches turn into words.") };
				Mirror->FinishSpawning(At);
				BoardActors.Add(Mirror);
			}
			break;
		}
	}
}

void AKamraRoomChain::BeginStage(int32 Index)
{
	Stage = Index;
	OrderProgress = 0;
	LastStepTime = -1000.0f;
	WaitLeft = -1.0f;
	StageTime = 0.0f;
	TipsGiven = 0;
	const FKamraStageDef* S = Current();
	if (!S) { return; }
	if (HasActorBegunPlay()) { Say(this, S->Intro, 8.0f); }
	if (!S->Clue.IsEmpty() && !S->bPipeBoard && ClueWalls.Num() > 0)
	{
		const TPair<FVector, float> Wall = ClueWalls.Pop();
		if (AKamraBloodWriting* W = GetWorld()->SpawnActor<AKamraBloodWriting>(Wall.Key + FVector(0, 0, 170.0f), FRotator(0, Wall.Value, 0)))
		{
			W->bAppearsUnseen = false;
			W->SetWords(S->Clue, 16.0f);
		}
	}
	for (AKamraChainPart* P : Parts) { if (P && P->StageIndex == Index) { P->Flash(1.5f); } }
}

void AKamraRoomChain::PartUsed(AKamraChainPart* Part)
{
	const FKamraStageDef* S = Current();
	if (!S || !Part || Part->StageIndex != Stage || bMemory) { return; }
	if (Part->PartIndex == INDEX_NONE) { PlayOrder(); return; }
	switch (S->Mode)
	{
	case EKamraStageMode::Use:
		Say(this, Part->Line, 9.0f);
		SolveStage();
		break;
	case EKamraStageMode::State:
	{
		bool bAll = true;
		for (AKamraChainPart* P : Parts)
		{
			if (P && P->StageIndex == Stage && P->PartIndex != INDEX_NONE) { bAll &= S->Parts.IsValidIndex(P->PartIndex) && P->Setting == S->Parts[P->PartIndex].Target; }
		}
		if (bAll) { SolveStage(); }
		break;
	}
	case EKamraStageMode::Order:
	{
		const float Now = GetWorld()->GetTimeSeconds();
		const bool bTooSoon = S->MinGap > 0.0f && OrderProgress > 0 && Now - LastStepTime < S->MinGap;
		if (!bTooSoon && S->Order.IsValidIndex(OrderProgress) && S->Order[OrderProgress] == Part->PartIndex)
		{
			++OrderProgress;
			LastStepTime = Now;
			Part->Flash(0.6f);
			if (OrderProgress >= S->Order.Num()) { SolveStage(); }
		}
		else
		{
			OrderProgress = 0;
			KamraChainLocal::Play2D(this, TEXT("SFX_Door_Locked_Rattle"), 0.6f);
			AKamraFearDirector::Startle(this, 0.25f);
			Say(this, bTooSoon ? LOCTEXT("TooSoon", "Too soon. It's ruined. Start again, and count this time.") : LOCTEXT("WrongOrder", "Wrong. Everything goes back the way it was, and something in the room laughs."), 4.0f);
		}
		break;
	}
	case EKamraStageMode::Pick:
		if (Part->PartIndex == S->Right) { SolveStage(); }
		else
		{
			Part->bDone = true;
			Say(this, Part->Line.IsEmpty() ? LOCTEXT("WrongPick", "Not this one. And now it knows where you are.") : Part->Line, 5.0f);
			AKamraFearDirector::Startle(this, 0.45f);
			for (TActorIterator<AKamraStiltwalker> It(GetWorld()); It; ++It) { It->Investigate(Part->GetActorLocation()); }
		}
		break;
	case EKamraStageMode::Wait:
		WaitLeft = S->WaitSeconds;
		WaitSpoken = -1;
		if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0)) { WaitAt = Pawn->GetActorLocation(); }
		Say(this, LOCTEXT("WaitStart", "One..."), 2.0f);
		break;
	}
}

void AKamraRoomChain::PlayOrder()
{
	const FKamraStageDef* S = Current();
	if (!S) { return; }
	OrderProgress = 0;
	for (int32 I = 0; I < S->Order.Num(); ++I)
	{
		AKamraChainPart* Target = nullptr;
		for (AKamraChainPart* P : Parts) { if (P && P->StageIndex == Stage && P->PartIndex == S->Order[I]) { Target = P; } }
		if (!Target) { continue; }
		TWeakObjectPtr<AKamraChainPart> Weak(Target);
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [Weak]()
		{
			if (Weak.IsValid()) { Weak->Flash(0.5f); Play(Weak.Get(), Weak->Sound); }
		}), 0.6f + I * 0.95f, false);
	}
}

void AKamraRoomChain::SolveStage()
{
	const FKamraStageDef* S = Current();
	if (!S) { return; }
	Say(this, S->Done, 8.0f);
	KamraChainLocal::Play2D(this, TEXT("SFX_Door_Unlock"), 0.8f);
	for (AKamraChainPart* P : Parts) { if (P && P->StageIndex == Stage) { P->bDone = true; } }
	const FKamraChainDef* D = Def();
	if (D && Stage + 1 < D->Stages.Num())
	{
		const int32 Next = Stage + 1;
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, Next]() { BeginStage(Next); }), 4.0f, false);
	}
	else
	{
		Stage = D ? D->Stages.Num() : Stage;
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]() { Remember(); }), 4.0f, false);
	}
}

void AKamraRoomChain::Remember()
{
	const FKamraChainDef* D = Def();
	if (!D || bMemory) { return; }
	bMemory = true;
	// The memory: the room goes dark, the people of that night are standing where they stood, and it happens.
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AKamraHUD* HUD = Cast<AKamraHUD>(PC->GetHUD())) { HUD->FadeTo(0.85f, 1.2f); }
	}
	KamraChainLocal::Play2D(this, TEXT("SFX_Whispers_Loop"), 0.5f);
	if (Pawn)
	{
		for (int32 I = 0; I < D->Tableau.Num(); ++I)
		{
			if (UStaticMesh* Mesh = FKamraNightmare::KitMesh(*D->Tableau[I].ToString()))
			{
				const FVector Fwd = Pawn->GetActorForwardVector().GetSafeNormal2D();
				const FVector Side(-Fwd.Y, Fwd.X, 0.0f);
				const FVector At = Pawn->GetActorLocation() + Fwd * (260.0f + I * 60.0f) + Side * ((I - (D->Tableau.Num() - 1) * 0.5f) * 140.0f);
				FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (AStaticMeshActor* Figure = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(At.X, At.Y, Pawn->GetActorLocation().Z - 90.0f), FRotator(0, (Pawn->GetActorLocation() - At).Rotation().Yaw - 90.0f, 0), Params))
				{
					Figure->SetMobility(EComponentMobility::Movable);
					if (Room == 313) { Figure->Tags.Add(TEXT("KamraFigureStill")); } // Agnes's night: they stand arms down, heads on one side
					Figure->GetStaticMeshComponent()->SetStaticMesh(Mesh);
					Figure->SetActorEnableCollision(false);
					TableauActors.Add(Figure);
				}
			}
		}
	}
	Say(this, D->MemoryText, 12.0f);
	// The memory is yours; then it wakes, and you run.
	FTimerHandle H;
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const FKamraChainDef* Def2 = Def();
		for (AActor* A : TableauActors) { if (A) { A->Destroy(); } }
		TableauActors.Reset();
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			if (AKamraHUD* HUD = Cast<AKamraHUD>(PC->GetHUD())) { HUD->FadeTo(0.0f, 0.6f); }
		}
		if (APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			if (UKamraInventoryComponent* Inventory = P->FindComponentByClass<UKamraInventoryComponent>())
			{
				FKamraInventoryItem Memory;
				Memory.ItemTag = KamraTags::Item_Evidence;
				Memory.DisplayName = Def2 ? Def2->MemoryTitle : FText::GetEmpty();
				Memory.Description = Def2 ? Def2->MemoryText : FText::GetEmpty();
				Memory.bIsEvidence = true;
				Inventory->AddItem(Memory);
			}
		}
		KamraChainLocal::Play2D(this, TEXT("SFX_Death_Sting"), 0.7f);
		AKamraFearDirector::Startle(this, 0.9f);
		Say(this, LOCTEXT("Wakes", "Something in the room wakes up. The way out is open. Run."), 6.0f);
		for (TActorIterator<AKamraStiltwalker> It(GetWorld()); It; ++It) { It->Hunt(); }
		if (AKamraAdventureState* State = AKamraAdventureState::Get(this)) { State->DebugBreakAll(); }
	}), 11.0f, false);
}

void AKamraRoomChain::DebugSolveStage()
{
	if (Current()) { SolveStage(); }
}

void AKamraRoomChain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FKamraStageDef* S = Current();
	if (!S || bMemory) { return; }
	// Stuck? A tip after a minute, then every minute, three times at most.
	StageTime += DeltaSeconds;
	if (!S->Tip.IsEmpty() && TipsGiven < 3 && StageTime > 60.0f + 60.0f * TipsGiven)
	{
		++TipsGiven;
		Say(this, S->Tip, 12.0f);
	}
	// Wait: count while it walks about; move, and you start again.
	if (S->Mode == EKamraStageMode::Wait && WaitLeft >= 0.0f)
	{
		const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
		if (Pawn && FVector::Dist2D(Pawn->GetActorLocation(), WaitAt) > 60.0f)
		{
			WaitLeft = -1.0f;
			Say(this, LOCTEXT("WaitMoved", "\"You moved! Cheater. Start again.\""), 4.0f);
			return;
		}
		WaitLeft -= DeltaSeconds;
		const int32 Said = FMath::FloorToInt(S->WaitSeconds - WaitLeft);
		if (Said != WaitSpoken && Said % 4 == 0 && Said > 0)
		{
			WaitSpoken = Said;
			AKamraHUD::ShowCaptionFor(this, FText::Format(LOCTEXT("WaitCount", "...{0}..."), Said));
			if (Said == 12) { AKamraFearDirector::Startle(this, 0.3f); KamraChainLocal::Play2D(this, TEXT("SFX_Creature_Step_02"), 0.6f); }
		}
		if (WaitLeft <= 0.0f) { WaitLeft = -1.0f; SolveStage(); }
	}
	// Pick with a hint: the right one makes its sound now and then.
	if (S->Mode == EKamraStageMode::Pick && S->bHint)
	{
		HintTimer -= DeltaSeconds;
		if (HintTimer <= 0.0f)
		{
			HintTimer = FMath::FRandRange(4.0f, 7.0f);
			for (AKamraChainPart* P : Parts)
			{
				if (P && P->StageIndex == Stage && P->PartIndex == S->Right)
				{
					if (USoundBase* Sound = FKamraNightmare::Sound(*S->HintSound.ToString())) { UGameplayStatics::PlaySoundAtLocation(this, Sound, P->GetActorLocation(), 0.7f); }
				}
			}
		}
	}
}

// ------------------------------------------------------------------ A part

AKamraChainPart::AKamraChainPart()
{
	PrimaryActorTick.bCanEverTick = true;
	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FVector(35.0f, 35.0f, 45.0f));
	Volume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Volume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Volume);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Volume);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.0f);
	Glow->SetAttenuationRadius(160.0f);
	Glow->SetLightColor(FLinearColor(1.0f, 0.55f, 0.25f));
	Glow->SetCastShadows(false);
	Tag = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Tag"));
	Tag->SetupAttachment(Volume);
	Tag->SetHorizontalAlignment(EHTA_Center);
	Tag->SetWorldSize(7.0f);
	Tag->SetTextRenderColor(FColor(190, 170, 130));
	Tag->SetRelativeLocation(FVector(30.0f, 0.0f, 50.0f));
}

void AKamraChainPart::Setup(const FKamraPartDef& Def, UStaticMesh* Mesh, UMaterialInterface* BoxMat)
{
	Label = Def.Label;
	States = Def.States;
	Sound = Def.Sound;
	Line = Def.Line;
	if (Mesh)
	{
		Body->SetStaticMesh(Mesh);
		const FBox B = Mesh->GetBoundingBox();
		// sit it on the floor (or centred on the wall point), facing into the room (kit meshes face +Y)
		Body->SetRelativeRotation(FRotator(0, -90.0f, 0));
		const float Big = FMath::Max3(B.GetSize().X, B.GetSize().Y, B.GetSize().Z);
		const float Scale = Big > 160.0f ? 160.0f / Big : 1.0f;
		Body->SetRelativeScale3D(FVector(Scale));
		Body->SetRelativeLocation(FVector(0, 0, -B.Min.Z * Scale));
		Volume->SetBoxExtent(FVector(FMath::Max(25.0f, B.GetExtent().Y * Scale), FMath::Max(25.0f, B.GetExtent().X * Scale), FMath::Max(30.0f, B.GetExtent().Z * Scale)));
	}
	else
	{
		Body->SetStaticMesh(FKamraNightmare::Shape(TEXT("Cube")));
		Body->SetRelativeScale3D(Def.BoxSize / 100.0f);
		Body->SetRelativeLocation(FVector(0, 0, Def.BoxSize.Z * 0.5f));
		if (BoxMat) { Body->SetMaterial(0, BoxMat); }
	}
	Tag->SetText(Describe());
}

void AKamraChainPart::MakeValve(UMaterialInterface* Brass)
{
	// a handwheel facing the room on a short stem back to the pipe
	Body->SetStaticMesh(FKamraNightmare::Shape(TEXT("Cylinder")));
	Body->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	Body->SetRelativeLocation(FVector::ZeroVector);
	Body->SetRelativeScale3D(FVector(0.2f, 0.2f, 0.03f));
	if (Brass) { Body->SetMaterial(0, Brass); }
	UStaticMeshComponent* Stem = NewObject<UStaticMeshComponent>(this, TEXT("Stem"));
	Stem->SetupAttachment(Volume);
	Stem->SetStaticMesh(FKamraNightmare::Shape(TEXT("Cylinder")));
	Stem->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	Stem->SetRelativeLocation(FVector(-7.0f, 0.0f, 0.0f));
	Stem->SetRelativeScale3D(FVector(0.035f, 0.035f, 0.13f));
	Stem->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Brass) { Stem->SetMaterial(0, Brass); }
	Stem->RegisterComponent();
	Spoke = NewObject<UStaticMeshComponent>(this, TEXT("Spoke"));
	Spoke->SetupAttachment(Volume);
	Spoke->SetStaticMesh(FKamraNightmare::Shape(TEXT("Cube")));
	Spoke->SetRelativeLocation(FVector(2.5f, 0.0f, 0.0f));
	Spoke->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Brass) { Spoke->SetMaterial(0, Brass); }
	Spoke->RegisterComponent();
	PoseSpoke();
	Volume->SetBoxExtent(FVector(14.0f, 16.0f, 16.0f));
	Tag->SetRelativeLocation(FVector(6.0f, 0.0f, 22.0f));
	Glow->SetRelativeLocation(FVector(30.0f, 0.0f, 0.0f));
}

void AKamraChainPart::PoseSpoke()
{
	if (!Spoke) { return; }
	// the handle bar: upright when the valve is open, flat across the wheel when shut (settings: shut, open)
	const bool bOpen = States.IsValidIndex(Setting) && States[Setting].ToString().Equals(TEXT("open"), ESearchCase::IgnoreCase);
	Spoke->SetRelativeScale3D(bOpen ? FVector(0.04f, 0.04f, 0.24f) : FVector(0.04f, 0.24f, 0.04f));
}

FText AKamraChainPart::Describe() const
{
	return States.IsValidIndex(Setting) ? FText::Format(LOCTEXT("PartSetting", "{0} - {1}"), Label, States[Setting]) : Label;
}

void AKamraChainPart::Flash(float Seconds)
{
	FlashLeft = Seconds;
}

bool AKamraChainPart::CanInteract_Implementation(AActor* Interactor) const
{
	const AKamraRoomChain* C = Chain.Get();
	return C && !bDone && !C->IsComplete() && C->Stage == StageIndex;
}

FText AKamraChainPart::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	if (States.Num() > 0) { return FText::Format(LOCTEXT("PromptTurn", "Change {0}"), Describe()); }
	if (PartIndex == INDEX_NONE) { return Label; }
	return FText::Format(LOCTEXT("PromptUse", "Use {0}"), Label);
}

void AKamraChainPart::Interact_Implementation(AActor* Interactor)
{
	if (States.Num() > 0)
	{
		Setting = (Setting + 1) % States.Num();
		Tag->SetText(Describe());
		PoseSpoke();
		const AKamraRoomChain* C = Chain.Get();
		const FKamraStageDef* StageDef = (C && C->Def() && C->Def()->Stages.IsValidIndex(StageIndex)) ? &C->Def()->Stages[StageIndex] : nullptr;
		const bool bRight = StageDef && StageDef->bShowRight && StageDef->Parts.IsValidIndex(PartIndex) && StageDef->Parts[PartIndex].Target == Setting;
		AKamraHUD::ShowMessageFor(Interactor, bRight ? FText::Format(LOCTEXT("PartRight", "{0}. It settles, and stops swinging, as if it belongs there."), Describe()) : Describe(), 3.0f);
	}
	KamraChainLocal::Play(this, Sound);
	Flash(0.4f);
	if (AKamraRoomChain* C = Chain.Get()) { C->PartUsed(this); }
}

void AKamraChainPart::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AKamraRoomChain* C = Chain.Get();
	const bool bActive = C && !C->IsComplete() && C->Stage == StageIndex && !bDone;
	FlashLeft = FMath::Max(0.0f, FlashLeft - DeltaSeconds);
	// A faint glow on the things that matter now; a bright one when they are flashed.
	// With bShowRight, a part already set right sits still in a steady, paler light (the key that belongs there).
	const FKamraStageDef* StageDef = (C && C->Def() && C->Def()->Stages.IsValidIndex(StageIndex)) ? &C->Def()->Stages[StageIndex] : nullptr;
	const bool bRight = bActive && StageDef && StageDef->bShowRight && StageDef->Parts.IsValidIndex(PartIndex) && StageDef->Parts[PartIndex].Target == Setting;
	const float Target = FlashLeft > 0.0f ? 14.0f : (bRight ? 2.2f : (bActive ? 0.6f + 0.3f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.0f) : 0.0f));
	Glow->SetLightColor(bRight ? FLinearColor(0.75f, 1.0f, 0.7f) : FLinearColor(1.0f, 0.55f, 0.25f));
	Glow->SetIntensity(Target);
	Tag->SetVisibility(bActive);
}

#undef LOCTEXT_NAMESPACE
