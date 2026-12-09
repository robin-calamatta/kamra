// KAMRA — the story: Daniel Mercer, the Bellwether, and the Fracture. All authored text lives here (see Docs/STORY.md).
//
// Never confirm what is real. Every reveal should be readable three ways: Daniel's mind, the hotel, or Voss.

#include "Game/KamraStory.h"

#include "Game/KamraAdventures.h"

#include "Game/KamraRun.h"
#include "Save/KamraProfile.h"

#define LOCTEXT_NAMESPACE "KamraStory"

int32 FKamraStory::StageForEvidence(int32 Secured)
{
	if (Secured >= 7) { return 4; }
	if (Secured >= 6) { return 3; }
	if (Secured >= 4) { return 2; }
	if (Secured >= 2) { return 1; }
	return 0;
}

int32 FKamraStory::Stage(const UObject* WorldContext)
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(WorldContext);
	if (!Profile || !Profile->GetProfile())
	{
		return 0;
	}
	int32 Secured = 0;
	for (const FGameplayTag& Tag : UKamraRunSubsystem::StoryEvidenceTags())
	{
		Secured += Profile->GetProfile()->SecuredEvidence.ContainsByPredicate([&Tag](const FKamraInventoryItem& Item) { return Item.ItemTag == Tag; }) ? 1 : 0;
	}
	return StageForEvidence(Secured);
}

float FKamraStory::Fracture(const UObject* WorldContext)
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(WorldContext);
	const int32 Deaths = (Profile && Profile->GetProfile()) ? Profile->GetProfile()->Deaths : 0;
	return FMath::Clamp(Stage(WorldContext) / float(MaxStage) * 0.8f + FMath::Min(Deaths, 6) * 0.033f, 0.0f, 1.0f);
}

FText FKamraStory::Objective(int32 Stage)
{
	switch (FMath::Clamp(Stage, 0, MaxStage))
	{
	case 0: return LOCTEXT("Obj0", "Night 1. Restore the power. Inspect the third floor. Do not enter the east wing.");
	case 1: return LOCTEXT("Obj1", "Night 2. Get the heating back on. Find out who is playing the piano.");
	case 2: return LOCTEXT("Obj2", "Night 3. Reach the backup generator beyond the labyrinth.");
	case 3: return LOCTEXT("Obj3", "Night 4. Return to Room 312.");
	default: return LOCTEXT("Obj4", "Night 5. Mr Mercer, your room is ready.");
	}
}

FText FKamraStory::NightTitle(int32 Stage)
{
	switch (FMath::Clamp(Stage, 0, MaxStage))
	{
	case 0: return LOCTEXT("N0", "NIGHT 1 - THE ARRIVAL");
	case 1: return LOCTEXT("N1", "NIGHT 2 - THE OCCUPANTS");
	case 2: return LOCTEXT("N2", "NIGHT 3 - THE LABYRINTH");
	case 3: return LOCTEXT("N3", "NIGHT 4 - THE INSTITUTION");
	default: return LOCTEXT("N4", "NIGHT 5 - THE LAST CHECK-IN");
	}
}

FText FKamraStory::NightSubtitle(int32 Stage)
{
	switch (FMath::Clamp(Stage, 0, MaxStage))
	{
	case 0: return LOCTEXT("NS0", "The Bellwether Hotel. December 14, 1978. Five nights until the crew arrives.");
	case 1: return LOCTEXT("NS1", "The power is out. Every clock in the building says 3:17.");
	case 2: return LOCTEXT("NS2", "The storm has closed the road. The generator is beyond the labyrinth.");
	case 3: return LOCTEXT("NS3", "The reception desk is a nurses' station. Nobody seems to have noticed.");
	default: return LOCTEXT("NS4", "December 14, 1999. Or 1978. The hotel has stopped pretending to be sure.");
	}
}

FText FKamraStory::PostcardTitle()
{
	return LOCTEXT("FolderTitle", "FOLDER: D. MERCER");
}

FText FKamraStory::Postcard()
{
	return LOCTEXT("Folder",
		"BELLWETHER HOTEL - WINTER INSPECTION. Contractor: DANNY MERCER (you crossed it out and wrote Daniel).\nFive nights. Restore the heating. Inspect the rooms, the electrical plant and the grounds. The maintenance crew arrives on the sixth morning. The previous caretaker has abandoned the property.\nSPECIAL INSTRUCTION: Do not enter the east wing.\n\nClipped to the front, in blue ink, a hand you almost know: \"Welcome back, Mr Mercer.\"");
}

FName FKamraStory::DiscoveryName(FName DocId)
{
	return FName(*FString::Printf(TEXT("Doc_%s"), *DocId.ToString()));
}

FName FKamraStory::ReadName(FName DocId)
{
	return FName(*FString::Printf(TEXT("Read_%s"), *DocId.ToString()));
}

const TArray<FKamraDocument>& FKamraStory::Documents()
{
	static TArray<FKamraDocument> List;
	if (List.Num() > 0)
	{
		return List;
	}
	auto Hub = [](const TCHAR* Id, const FText& Title, const FText& Body, const FText& Late, const FVector& At)
	{
		FKamraDocument D; D.Id = Id; D.Title = Title; D.Body = Body; D.Late = Late; D.Chapter = -1; D.Location = At;
		List.Add(D);
	};
	auto Room = [](const TCHAR* Id, int32 Chapter, const FText& Title, const FText& Body, const FText& Late)
	{
		FKamraDocument D; D.Id = Id; D.Title = Title; D.Body = Body; D.Late = Late; D.Chapter = Chapter;
		List.Add(D);
	};

	// ---------------------------------------------------------------- The hotel and its grounds
	{
		// Left on the front desk for you (placed by the fuse box, AKamraPuzzle::DressFuseBox): what to do first, plainly.
		FKamraDocument D;
		D.Id = TEXT("PowerNote");
		D.Title = LOCTEXT("DPowerT", "Note on the front desk");
		D.Body = LOCTEXT("DPower", "MR MERCER - The power is off, and the lifts and the stair shutters will not run without it.\n\nThe fuse box is in the SERVICE CORRIDOR: go through the ballroom to the door in the far wall, on the right by the bar. Inside, turn right. The box is beside the laundry door, painted yellow, MAIN FUSES on the front.\n\nThe three main fuses were taken out. The spares are about the house: one sent up on the dumbwaiter in the KITCHEN, one in washing machine No. 3 in the LAUNDRY, one inside a book in the LIBRARY. Find all three, put them in the box and throw the lever.\n\nMind the noise. - The Management");
		D.Chapter = -4;
		List.Add(D);
	}
	Hub(TEXT("Brochure"), LOCTEXT("DBroT", "Brochure, 1955 season"),
		LOCTEXT("DBro", "THE BELLWETHER. The finest winter retreat in the country. Rest cures under the supervision of our resident physician, Dr. Elias Voss. 'Leave your troubles at the desk.' Guests are asked to observe the quiet hours of the east wing."),
		LOCTEXT("DBroL", "THE BELLWETHER. Rest cures under the supervision of Dr. Elias Voss. 'Leave your troubles at the desk. We will keep them for you.' Patients are asked to observe the quiet hours."),
		FVector(-330, -60, 0));
	Hub(TEXT("Plaque"), LOCTEXT("DPlaqueT", "Brass plaque, grand hall"),
		LOCTEXT("DPlaque", "THE BELLWETHER HOTEL. Built 1931. Rebuilt after the boiler fire of 1955, in memory of those who were lost. 'Every guest is remembered.'"),
		LOCTEXT("DPlaqueL", "THE BELLWETHER. Built 1931. Rebuilt after the fire of December 14, 1999. 'Every patient is remembered.' The brass is newer than the frame."),
		FVector(700, -450, 0));
	Hub(TEXT("Inquest1955"), LOCTEXT("DInqT", "Newspaper cutting, the 1955 fire"),
		LOCTEXT("DInq", "BOILER FIRE AT LUXURY HOTEL. Nine dead in the east wing of the Bellwether during the great storm. The owners deny reports that the wing housed 'private medical guests'. The resident physician, Dr. E. Voss, has declined to comment and is understood to have left the country."),
		FText::GetEmpty(), FVector(-2450, -500, 0));
	Hub(TEXT("CaretakerNote1"), LOCTEXT("DCt1T", "Arthur Bell's notes, 1"),
		LOCTEXT("DCt1", "Day 3. The hotel changes at night. Not much. A door that was a cupboard is a corridor. The clock in the lobby has stopped at 3:17 and I have stopped winding it. I hear someone walking above me in the attic. There is no attic. - A. Bell, caretaker"),
		FText::GetEmpty(), FVector(3900, 800, 0));
	Hub(TEXT("CaretakerNote2"), LOCTEXT("DCt2T", "Arthur Bell's notes, 2"),
		LOCTEXT("DCt2", "Day 9. Do not go into the labyrinth after dark. Voss built it for the patients. You walk in to find a way out and it gives you the way you came in, every time, until you tell it what it wants. - A.B."),
		LOCTEXT("DCt2L", "Day 9. Don't go in the labyrinth, Danny. You always go in. Every winter. Every single time. - A."),
		FVector(4500, 850, 0));
	Hub(TEXT("Clock317"), LOCTEXT("DClockT", "Repair tag on the lobby clock"),
		LOCTEXT("DClock", "STOPPED 3:17. DO NOT RESET. - by order of the director."),
		FText::GetEmpty(), FVector(1450, 450, 0));
	Hub(TEXT("PianoCard"), LOCTEXT("DPianoT", "Registration card on the piano"),
		LOCTEXT("DPiano", "GUEST: Daniel Mercer. ROOM: 312. ARRIVAL: December 14, 1999. DEPARTURE: (blank). The handwriting on the signature line is yours."),
		FText::GetEmpty(), FVector(2710, -965, 0));
	Hub(TEXT("SeatingPlan"), LOCTEXT("DSeatT", "Seating plan, dining room"),
		LOCTEXT("DSeat", "Dinner for fourteen. Every place has a name card and a small photograph clipped to it, the kind used on medical files. At the head of the table, an empty chair: CHARLOTTE MERCER."),
		LOCTEXT("DSeatL", "Dinner for fourteen. Under the head of the table, scratched into the wood with a fork: YOU LEFT HER OUTSIDE."),
		FVector(2200, -1400, 0));
	Hub(TEXT("KitchenOrders"), LOCTEXT("DKitT", "Kitchen order spike"),
		LOCTEXT("DKit", "Dozens of tickets on one spike, all the same order: 'Ward C - soft diet - 14 trays'. The dates run from 1995 to December 14, 1999. The top one is for tonight."),
		FText::GetEmpty(), FVector(3400, -1200, 0));
	Hub(TEXT("Laundry"), LOCTEXT("DLaunT", "Laundry ticket"),
		LOCTEXT("DLaun", "Returned to guest, Room 312: one grey wool coat, one pair of boots, one checked shirt. You are wearing a grey wool coat, boots and a checked shirt."),
		LOCTEXT("DLaunL", "Returned to patient 014: one gown, one pair of soft shoes. The basket under the ticket is empty and still warm."),
		FVector(4800, -300, 0));
	Hub(TEXT("StaffRecords"), LOCTEXT("DStaffT", "Employee records, staff office"),
		LOCTEXT("DStaff", "A drawer of staff cards with photographs. You recognise the faces: the old man from the ballroom, the caretaker, a woman with kind eyes. Every card is dated 1999. Hers reads: EVELYN - PSYCHIATRIC NURSING STAFF - WARD C."),
		FText::GetEmpty(), FVector(-800, 350, 0));
	Hub(TEXT("Photo1999"), LOCTEXT("DPhotoT", "Photograph on your bedside table"),
		LOCTEXT("DPhoto", "You, standing outside the Bellwether in the snow, squinting at the camera. Dated on the back: December 1999. You have never seen this photograph. Your paperwork says it is 1978."),
		LOCTEXT("DPhotoL", "You, outside the Bellwether. Beside you, cut out of the picture with scissors, the shape of a much smaller person holding your hand."),
		FVector(-1000, -400, 0));
	Hub(TEXT("Directory"), LOCTEXT("DDirT", "Building directory, lift lobby"),
		LOCTEXT("DDir", "BASEMENT - LAUNDRY. GROUND - RECEPTION, BALLROOM. FIRST - DINING. THIRD - GUEST ROOMS. A fourth button has been painted over. Under the paint, raised letters: WARD C."),
		FText::GetEmpty(), FVector(1500, 2740, 0));
	Hub(TEXT("Phone319"), LOCTEXT("DPhoneT", "Message pad, Suite 316"),
		LOCTEXT("DPhone", "The hotel message pad, half used. On the top sheet, written very hard: 'You shouldn't have brought him here.' Under it, in different ink: 'You know exactly who I am.'"),
		FText::GetEmpty(), FVector(1500, 3200, 0));
	Hub(TEXT("Wristband"), LOCTEXT("DWristT", "Wristband, linen room"),
		LOCTEXT("DWrist", "A plastic hospital wristband, cut through, folded into a pillowcase. PATIENT 014 - MERCER, D. - WARD C - DO NOT DISCHARGE WITHOUT SUPERVISION."),
		FText::GetEmpty(), FVector(3300, 3000, 0));
	Hub(TEXT("Frost"), LOCTEXT("DFrostT", "Writing in the frost, glass walk"),
		LOCTEXT("DFrost", "Someone has written on the inside of the glass with a fingertip, and the frost has kept it: IT'S COLD, DANNY. CAN WE GO HOME NOW?"),
		FText::GetEmpty(), FVector(1050, -1200, 0));
	Hub(TEXT("Mitten"), LOCTEXT("DMittenT", "A child's mitten, Winter Garden"),
		LOCTEXT("DMitten", "Red wool, frozen stiff, a name tape inside: C. MERCER. It is lying by the broken panes, as if someone small stood here for a very long time, looking out at the snow, waiting for someone to come back."),
		FText::GetEmpty(), FVector(600, -3000, 0));
	Hub(TEXT("LabyrinthPlan"), LOCTEXT("DLabT", "Plan of the labyrinth"),
		LOCTEXT("DLab", "A blueprint signed E. VOSS: 'Memory Walk - therapeutic labyrinth for the reconstruction of traumatic events. Each patient's walk to be dressed with personal objects.' One route is inked in red. It ends at a small wooden door."),
		FText::GetEmpty(), FVector(1200, -2620, 0));
	// The telephone on the desk in the snow at the heart of the Memory Walk (World/KamraHedgeMaze.cpp): written down when you answer it.
	{
		FKamraDocument D; D.Id = TEXT("MazePhone"); D.Chapter = -3;
		D.Title = LOCTEXT("DMazePhoneT", "Telephone call, the Memory Walk");
		D.Body = LOCTEXT("DMazePhone", "A telephone ringing on a desk in the snow, in the middle of the labyrinth. Dr. Voss, on a very bad line: 'The clock in the grand hall stopped at seventeen minutes past three, and that is where it has to stay. Set it back to 3:17.' Then: 'Come inside. You'll catch your death out there.'");
		List.Add(D);
	}
	Hub(TEXT("Nursery312"), LOCTEXT("D312T", "Note on the cot, Room 312"),
		LOCTEXT("D312", "A child's careful letters: THIS IS MY ROOM. DANNY HAS TO KNOCK."),
		LOCTEXT("D312L", "Your own handwriting, pressed so hard the pencil tore through: DON'T GO TO ROOM 312."),
		FVector(-400, 2290, 0));
	Hub(TEXT("EastWingNames"), LOCTEXT("DEastT", "Card holders on the burnt doors, east wing"),
		LOCTEXT("DEast", "Each door has a name card, browned by heat. HARROW, T. BELL, A. EVELYN. And, at the far end, where the smoke is thickest: MERCER, D. - the only card that is not burnt at all."),
		FText::GetEmpty(), FVector(6300, 500, 0));
	Hub(TEXT("RoofChair"), LOCTEXT("DRoofT", "A chair on the roof"),
		LOCTEXT("DRoof", "Footprints from the lift to a single dining chair set out in the snow, facing the back of the hotel's sign. They do not go any further. Under the chair, a caretaker's notebook: 'Found them. The footsteps above the third floor. They're mine. I come up here and watch the sign and wait for someone to come and fetch me in.'"),
		LOCTEXT("DRoofL", "The chair faces the sign. From here, the letters read backwards. The notebook under it has only one line now, in your hand: 'Every winter.'"),
		FVector(-5400, 6300, 0));
	Hub(TEXT("BoilerChart"), LOCTEXT("DBChartT", "Pressure card, boiler room"),
		LOCTEXT("DBChart", "A card tacked by the boiler, in Arthur Bell's capitals: TO FIRE FROM COLD. FEED 3. MAIN 7 - NEVER PAST 7. RETURN 2. THEN THE LEVER. IF IT BANGS, START AGAIN."),
		FText::GetEmpty(), FVector(5200, 200, 0));
	Hub(TEXT("SheetMusic"), LOCTEXT("DSheetT", "Sheet music, musicians' gallery"),
		LOCTEXT("DSheet", "A page of handwritten music on a stand, the band's parts long gone. One phrase is circled in pencil: E - C - A - E - G. Beside it: 'Harrow's tune. He only ever plays the first three.'"),
		FText::GetEmpty(), FVector(3380, 1350, 500));
	Hub(TEXT("VossLetter"), LOCTEXT("DVossT", "Letter from Dr. Voss to the trustees"),
		LOCTEXT("DVoss", "The patient 014 continues to rebuild the event in new forms. Each winter he believes he is someone else: an inspector, a caretaker, a guest. Each winter we let him walk the building until he reaches the door. I have never once had to tell him where it is. - E.V."),
		FText::GetEmpty(), FVector(-1050, 200, 0));

	// ---------------------------------------------------------------- Puzzle rewards (Chapter -3: handed to you, never lying about)
	auto Reward = [](const TCHAR* Id, const FText& Title, const FText& Body)
	{
		FKamraDocument D; D.Id = Id; D.Title = Title; D.Body = Body; D.Chapter = -3;
		List.Add(D);
	};
	Reward(TEXT("BoilerEnvelope"), LOCTEXT("DEnvT", "Envelope behind the gauge"),
		LOCTEXT("DEnv", "A staff identity card: BELL, A. - NIGHT ORDERLY - WARD C - 1999. The photograph is of the caretaker, twenty years younger and frightened of the camera. On the back, in pencil: 'If he asks, I'm the caretaker. It's kinder.'"));
	Reward(TEXT("PianoRibbon"), LOCTEXT("DRibT", "A red hair ribbon, and a note"),
		LOCTEXT("DRib", "A child's red hair ribbon, still tied in a bow, and a note in a careful hand: 'Played for C. every night of the treatment, the high notes, the way she liked. D. sang along once. Only once. - E.'"));
	Reward(TEXT("SafeFile014"), LOCTEXT("DSafeT", "Dr. Voss's private file, 014"),
		LOCTEXT("DSafe", "Not for the trustees. 'The fire was not an accident and it was not his alone. I left him the lighter. I wanted to see if he would go back for her this time, if I made the room hot enough. He went back for Evelyn instead. I have kept him walking ever since, because I cannot bear to write down how it ended.' - E.V."));
	Reward(TEXT("Patient015"), LOCTEXT("D015T", "Sealed patient file, 015"),
		LOCTEXT("D015", "PATIENT 015. MERCER, E. Admitted December 14, 1999, the same night. Previously nursing staff, Ward C. Diagnosis: 'Shares the patient's reconstruction. Believes she is his wife. Believes she is a nurse. Believes, on bad days, that she is the child.' Discharge: not recorded."));
	Reward(TEXT("ClockPhoto"), LOCTEXT("DClockPT", "The photograph behind the clock"),
		LOCTEXT("DClockP", "Three people outside the Bellwether in the snow: a man, a nurse, and a small girl in a red hooded coat, holding the man's hand. All three are smiling. On the back: 'The last family photograph.'"));

	// ---------------------------------------------------------------- One for each guest-room adventure (Chapter = 100 + room)
	auto Own = [](int32 Room, const TCHAR* Id, const FText& Title, const FText& Body)
	{
		FKamraDocument D; D.Id = Id; D.Title = Title; D.Body = Body; D.Chapter = 100 + Room;
		List.Add(D);
	};
	Own(313, TEXT("Adv313"), LOCTEXT("DA313T", "Bath-attendant's log"), LOCTEXT("DA313", "'Mrs. K. will not leave the bath. Water changed hourly at her request. She says if she gets out, she will have to go down to dinner, and he will be there.' The entries continue for nine days. The last: 'Water changed.'"));
	Own(314, TEXT("Adv314"), LOCTEXT("DA314T", "A party favour, 1955"), LOCTEXT("DA314", "A paper crown from a cracker, still folded. Printed inside: THE BELLWETHER WINTER BALL - EVERYONE STAYS TILL MORNING. Someone has added, in pencil: 'We did.'"));
	Own(315, TEXT("Adv315"), LOCTEXT("DA315T", "The bell captain's log"), LOCTEXT("DA315", "'0300: returned guest D.M. to his room. 0317: returned guest D.M. to his room. 0317: returned guest D.M. to his room.' The same line, the same time, to the bottom of the page and over the next."));
	Own(318, TEXT("Adv318"), LOCTEXT("DA318T", "Room service order"), LOCTEXT("DA318", "'Table for two, in the room. He'll be back. He promised.' The order was taken by the night waitress, initialled E. The second place was never cleared."));
	Own(320, TEXT("Adv320"), LOCTEXT("DA320T", "A child's drawing, folded small"), LOCTEXT("DA320", "A long building with lots of windows. A boy in one, a girl in another. A line of crayon joins them, with a door drawn in the middle of it, and a big black bolt on the door."));
	Own(322, TEXT("Adv322"), LOCTEXT("DA322T", "A letter, never sent"), LOCTEXT("DA322", "'Dear T. - I am not coming down. I have changed my dress four times and each time the dinner bell rings again. Play something for me. I will hear it. - Your wife.'"));
	Own(323, TEXT("Adv323"), LOCTEXT("DA323T", "A roll of film, developed"), LOCTEXT("DA323", "Thirty-six frames of the same corridor. In each one, a man in a grey coat is a little closer to the camera. In the last one he is holding it."));
	Own(324, TEXT("Adv324"), LOCTEXT("DA324T", "Session transcript, 014"), LOCTEXT("DA324", "VOSS: 'Where is she, Daniel?' 014: 'In the room.' VOSS: 'Which room?' 014: 'The cold one. I'll go back for her after dinner.' VOSS: 'It has been after dinner for twenty-three years.'"));
	Own(325, TEXT("Adv325"), LOCTEXT("DA325T", "Maintenance report"), LOCTEXT("DA325", "'Room 325: snow accumulating indoors, approx. 4 cm daily. Window sealed and painted shut. Source not found. Guest insists it is coming from \"the storage room, at the old house\".'"));
	Own(326, TEXT("Adv326"), LOCTEXT("DA326T", "Note taped to the mirror"), LOCTEXT("DA326", "'Do not let him shave in front of this mirror. He stops, and waits, and the reflection finishes for him.' - nursing note, Ward C."));
	Own(327, TEXT("Adv327"), LOCTEXT("DA327T", "Key tag: STORAGE"), LOCTEXT("DA327", "A brass key tag from a holiday house, not from the hotel: STORAGE - WINTER. On the back, scratched by a child: 'DANNY HAS THE KEY.'"));
	Own(328, TEXT("Adv328"), LOCTEXT("DA328T", "A bill, slipped under the door"), LOCTEXT("DA328", "BELLWETHER HOTEL. Guest: Mercer, D. Nights: every one since 1999. Paid: no. 'The management regrets that it cannot let the patient leave without settling.'"));

	// ---------------------------------------------------------------- The rooms' stories: one fragment per seal broken (Chapter = 200 + room)
	for (const FKamraAdventures::FFragment& F : FKamraAdventures::Fragments())
	{
		FKamraDocument D; D.Id = F.Id; D.Title = F.Title; D.Body = F.Body; D.Chapter = 200 + F.Room;
		List.Add(D);
	}

	// ---------------------------------------------------------------- In the story rooms
	Room(TEXT("TV319"), 0, LOCTEXT("DTvT", "Note tucked behind the television"),
		LOCTEXT("DTv", "The set only shows static. Someone has taped a note to the back: 'If you see her sitting on the bed, don't speak to her. She doesn't know she's here. Neither do you.' - A.B."),
		FText::GetEmpty());
	Room(TEXT("HarrowCard"), 0, LOCTEXT("DHarT", "Guest card: Mr. Harrow"),
		LOCTEXT("DHar", "HARROW, T. - checked in for the winter season, 1955. Checked out: (never). Clipped to it, a medical card: 'Believes he is waiting for his wife. Do not correct.'"),
		FText::GetEmpty());
	Room(TEXT("BellmanOrders"), 1, LOCTEXT("DBelT", "Service orders, the bell captain"),
		LOCTEXT("DBel", "Staff are to ring once before entering any guest room. Guests who wander after quiet hours are to be returned to their rooms by the bell captain. The bell captain does not need to be told twice."),
		FText::GetEmpty());
	Room(TEXT("Drawing"), 1, LOCTEXT("DDrawT", "A child's drawing, under a mattress"),
		LOCTEXT("DDraw", "A hotel, a maze, three people. One of the people has been crossed out, many times. On the back: 'Daddy says we have to pretend again.' You don't have children. You don't think you do."),
		FText::GetEmpty());
	Room(TEXT("Crawlers"), 2, LOCTEXT("DCrawT", "Orderly's report, the labyrinth"),
		LOCTEXT("DCraw", "Patients on the Memory Walk are not to be left unsupervised after dark. Three were found on all fours in the outer rows, still in their restraints, and would not stand up. They avoided the lanterns. They followed the sound of the bell."),
		FText::GetEmpty());
	Room(TEXT("Groundskeeper"), 2, LOCTEXT("DGrdT", "Session notes: 'the big man'"),
		LOCTEXT("DGrd", "014 describes 'the big man in the maze' who watches him and stands in the paths he needs. Asked who the big man is, 014 said: 'He's the one who knows where she is.' Asked where she is, 014 stopped speaking for four days. - E.V."),
		FText::GetEmpty());
	Room(TEXT("Charlotte"), 3, LOCTEXT("DChaT", "Family photograph, behind the wooden door"),
		LOCTEXT("DCha", "A boy of about twelve and a girl of about six on the steps of a holiday house, both squinting into the sun. The boy is you. The girl - you know her name before you turn it over. CHARLOTTE. You had forgotten she existed."),
		FText::GetEmpty());
	Room(TEXT("FirstCrack"), 3, LOCTEXT("DCrackT", "Tape label: 'first crack'"),
		LOCTEXT("DCrack", "A cassette with a typed label. On it, your voice, much younger: 'I didn't mean to leave her there.' Then a man, very calm: 'There it is. The first crack.'"),
		FText::GetEmpty());
	Room(TEXT("EvelynTape"), 4, LOCTEXT("DEveT", "Evelyn's recording"),
		LOCTEXT("DEve", "\"He doesn't remember what happened. That's the problem. Every time we show him the room, he changes the story. Every time we ask about Charlotte, he invents something new. I don't think he understands that she's dead.\" A pause. \"I think he's starting to believe we're the ones who killed her.\""),
		FText::GetEmpty());
	Room(TEXT("PatientFile"), 4, LOCTEXT("DFileT", "Patient file 014"),
		LOCTEXT("DFile", "MERCER, Daniel. Admitted December 1999. Severe dissociation; recurring hallucination; reconstructs a childhood event involving his younger sister. Admission: voluntary. A second form, stapled behind: Admission: committed following criminal investigation. One of these is a lie."),
		FText::GetEmpty());
	Room(TEXT("VossJournal"), 5, LOCTEXT("DJourT", "Dr. Voss's journal"),
		LOCTEXT("DJour", "A winter holiday, a storm, an old service building. Daniel, twelve, angry with his sister, locks her in a storage room as a joke and goes back to the house. He forgets her. She is found in the morning. He has spent his whole life building other rooms to put her in. On December 14, 1999, he started a fire in one of mine."),
		FText::GetEmpty());
	Room(TEXT("WardCDoor"), 5, LOCTEXT("DWardT", "Name card, isolation room door"),
		LOCTEXT("DWard", "Ward C. A row of doors, a name on each. The one in front of you: DANIEL MERCER. Through the glass, a chair facing a television. The television shows you, sitting in that chair, asking someone to let you go."),
		FText::GetEmpty());

	// ---------------------------------------------------------------- Anywhere (random rooms, endless)
	Room(TEXT("Waitress"), -2, LOCTEXT("DWaiT", "Order pad, a waitress's"),
		LOCTEXT("DWai", "One page, one order, written again and again down the page: 'Table for two. He'll be back. He promised.'"),
		FText::GetEmpty());
	Room(TEXT("RoomThatIsNot"), -2, LOCTEXT("DNotT", "A guest's complaint"),
		LOCTEXT("DNot", "'I have asked at the desk eleven times for Room 340. The clerk tells me there is no Room 340. I have the key in my hand.' Unsigned. The key is attached."),
		FText::GetEmpty());
	Room(TEXT("Newspaper"), -2, LOCTEXT("DNewsT", "Newspaper, left on a lobby chair"),
		LOCTEXT("DNews", "The front page is about the 1955 fire. The date on the masthead is tomorrow's."),
		FText::GetEmpty());
	Room(TEXT("Footprint"), -2, LOCTEXT("DFootT", "Housekeeping note"),
		LOCTEXT("DFoot", "Wet footprints again on the third floor, coming out of 319. Men's, size eleven. Nobody on staff wears an eleven. - You check your boots. Eleven."),
		FText::GetEmpty());
	return List;
}

const FKamraDocument* FKamraStory::FindDocument(FName Id)
{
	return Documents().FindByPredicate([Id](const FKamraDocument& D) { return D.Id == Id; });
}

FText FKamraStory::DocumentText(const FKamraDocument& Doc, int32 Stage)
{
	return (Stage >= 3 && !Doc.Late.IsEmpty()) ? Doc.Late : Doc.Body;
}

const TArray<FKamraStory::FRoomAdventure>& FKamraStory::RoomAdventures()
{
	static TArray<FRoomAdventure> List;
	if (List.Num() == 0)
	{
		auto Add = [](int32 Room, uint8 Creature, const FText& Title, const FText& Teaser)
		{
			FRoomAdventure A; A.Room = Room; A.Creature = Creature; A.Title = Title; A.Teaser = Teaser;
			List.Add(A);
		};
		// Creature: 0 Stiltwalker (the Bellman), 1 Shear (the Groundskeeper), 2 Hollow Guests, 3 Choir (the Waitress), 4 Drowned
		Add(313, 4, LOCTEXT("R313", "Room 313 - The Long Bath"), LOCTEXT("R313t", "The bathroom door is beaded with condensation on this side. The taps are running. They have been running since 1955."));
		Add(314, 2, LOCTEXT("R314", "Room 314 - The Party That Never Ended"), LOCTEXT("R314t", "Behind the bathroom door: music, glasses, a crowd laughing at something. The door is very cold."));
		Add(315, 0, LOCTEXT("R315", "Room 315 - The Night Porter"), LOCTEXT("R315t", "A service bell rings once on the other side of the door. Then, politely, again."));
		Add(318, 3, LOCTEXT("R318", "Room 318 - Do Not Disturb"), LOCTEXT("R318t", "A card hangs on the inside of the bathroom door: DO NOT DISTURB. Someone behind it is whispering your name, very gently."));
		Add(320, 1, LOCTEXT("R320", "Room 320 - The Children's Floor"), LOCTEXT("R320t", "Small handprints on the door, at the height of a six-year-old. The paint is still wet."));
		Add(322, 2, LOCTEXT("R322", "Room 322 - The Second Honeymoon"), LOCTEXT("R322t", "A woman's evening gloves are draped over the handle. Mr. Harrow's wife went up to change for dinner."));
		Add(323, 3, LOCTEXT("R323", "Room 323 - Long Exposure"), LOCTEXT("R323t", "A camera flash goes off behind the door. Then another. Then another, closer to the keyhole."));
		Add(324, 4, LOCTEXT("R324", "Room 324 - The Treatment Room"), LOCTEXT("R324t", "Not a bathroom: a door with a wired-glass window, and white tile beyond it. Water on the floor."));
		Add(325, 1, LOCTEXT("R325", "Room 325 - Snow Indoors"), LOCTEXT("R325t", "Snow is drifting out from under the door, onto the carpet. It does not melt."));
		Add(326, 2, LOCTEXT("R326", "Room 326 - The Mirror Room"), LOCTEXT("R326t", "The door is a full-length mirror. Your reflection's hand is already on the handle."));
		Add(327, 0, LOCTEXT("R327", "Room 327 - The Storage Room"), LOCTEXT("R327t", "This door has a bolt on the outside. Someone has drawn it. Very small knocking, low down."));
		Add(328, 3, LOCTEXT("R328", "Room 328 - Last Check-Out"), LOCTEXT("R328t", "A bill has been slipped under the door from the other side. The total is the same as the room number."));
	}
	return List;
}

const FKamraStory::FRoomAdventure* FKamraStory::FindRoomAdventure(int32 Room)
{
	return RoomAdventures().FindByPredicate([Room](const FRoomAdventure& A) { return A.Room == Room; });
}

bool FKamraStory::AllDocumentsFound(const UObject* WorldContext)
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(WorldContext);
	if (!Profile)
	{
		return false;
	}
	for (const FKamraDocument& Doc : Documents())
	{
		if (Doc.Chapter != -4 && !Profile->HasDiscovery(DiscoveryName(Doc.Id)))
		{
			return false;
		}
	}
	return true;
}

FText FKamraStory::EvidenceSecondReading(const FGameplayTag& Tag)
{
	const FString Name = Tag.ToString();
	if (Name.EndsWith(TEXT("Photograph1974"))) { return LOCTEXT("Re0", "Look again: the hotel behind you has hospital blinds in every window."); }
	if (Name.EndsWith(TEXT("LedgerPage"))) { return LOCTEXT("Re1", "Purpose of stay, in small type you missed: PSYCHIATRIC OBSERVATION."); }
	if (Name.EndsWith(TEXT("Cassette"))) { return LOCTEXT("Re2", "Under the hiss, after Evelyn stops, someone breathing very close to the microphone. When they speak, it is you: \"I'm sorry.\""); }
	if (Name.EndsWith(TEXT("StaffBadge"))) { return LOCTEXT("Re3", "On the back of the badge, scratched with a pin: 'E. - for D. - so you'll know me next time.'"); }
	if (Name.EndsWith(TEXT("Polaroid"))) { return LOCTEXT("Re4", "The Polaroid shows you in the labyrinth. The picture is still developing. You have not been there yet tonight."); }
	if (Name.EndsWith(TEXT("RoomServiceTicket"))) { return LOCTEXT("Re5", "The wristband is the right size for your wrist. There is a pale band of skin where it used to be."); }
	if (Name.EndsWith(TEXT("ChildDrawing"))) { return LOCTEXT("Re6", "The crossed-out figure is the smallest one. The tallest figure, the one in a cap, has been added in a different crayon, later."); }
	return FText::GetEmpty();
}

FText FKamraStory::ResidentName(EKamraResident Who, int32 Stage)
{
	switch (Who)
	{
	case EKamraResident::Harrow: return Stage >= 4 ? LOCTEXT("NHar4", "HARROW, T.  (Patient, 1955)") : LOCTEXT("NHar", "MR. HARROW");
	case EKamraResident::Arthur: return Stage >= 4 ? LOCTEXT("NArt4", "BELL, A.  (Orderly, Ward C, 1999)") : LOCTEXT("NArt", "ARTHUR BELL, CARETAKER");
	default: return Stage >= 4 ? LOCTEXT("NEve4", "EVELYN  (Nursing staff, Ward C, 1999)") : LOCTEXT("NEve", "EVELYN");
	}
}

FText FKamraStory::ResidentLine(EKamraResident Who, int32 Stage, int32 Topic)
{
	const int32 S = FMath::Clamp(Stage, 0, 3);
	const bool bPersonal = Topic == 0;
	switch (Who)
	{
	case EKamraResident::Harrow:
		switch (S)
		{
		case 0: return bPersonal ? LOCTEXT("H0a", "\"Harrow. Guest, yes. I'm waiting on my wife, she's gone up to change for dinner. When'd I check in? Oh, I never checked out, old man. Not quite the same thing, is it.\"")
		                         : LOCTEXT("H0b", "\"Marvellous place. You know the east wing? Quiet hours. They're awfully strict about the quiet hours.\"");
		case 1: return bPersonal ? LOCTEXT("H1a", "\"My wife? Still changing. Since nineteen fifty-five, if you want to be tiresome about it. You've been here before, haven't you. You sat right there. You liked this one.\"")
		                         : LOCTEXT("H1b", "\"The fire? There wasn't a fire. There was a storm, and the doctor, and the doors locked from outside. Fire's just what they wrote down after.\"");
		case 2: return bPersonal ? LOCTEXT("H2a", "\"Sorry, have we met? You staff? You've got the look of staff. No- a patient. It's the hands.\"")
		                         : LOCTEXT("H2b", "\"Voss used to sit right where you are and listen to me play. Said music was a corridor you could walk back down. Never cared for corridors, myself.\"");
		default: return bPersonal ? LOCTEXT("H3a", "\"She's not coming down, is she. My wife. I've known for years. It's just easier to wait. You'd know, Danny.\"")
		                          : LOCTEXT("H3b", "\"Everyone at the table tonight, you've met. Don't sit at the head. That chair's not for you.\"");
		}
	case EKamraResident::Arthur:
		switch (S)
		{
		case 0: return bPersonal ? LOCTEXT("A0a", "\"You're the new man, then. Inspection? They told me I'd walked out on the place. I'm still here, aren't I? Somebody's got to keep the boiler going.\"")
		                         : LOCTEXT("A0b", "\"It changes at night. Not much. A door here, a door there. Stick to the rooms you know. Stay out of the labyrinth after dark. And the east wing. You'll want to go in. Don't.\"");
		case 1: return bPersonal ? LOCTEXT("A1a", "\"Have we met? I know your face. From down the valley, maybe. From before.\"")
		                         : LOCTEXT("A1b", "\"Something walks about above the third floor at night. There's nothing above the third floor. I go up with a torch and it's just the roof, and the snow, and the footsteps keep going underneath me.\"");
		case 2: return bPersonal ? LOCTEXT("A2a", "\"You always come back, Danny. Every winter. Every time. Inspector this year, is it? Last year you were a guest. Year before that you said you were the doctor.\"")
		                         : LOCTEXT("A2b", "\"I used to walk you round the labyrinth. Holding your arm. You'd stop at the little door and cry, and you never once opened it.\"");
		default: return bPersonal ? LOCTEXT("A3a", "\"I'm not the caretaker. Never was. I did nights on Ward C. You knew that. You got my name off a mailbox down in the valley.\"")
		                          : LOCTEXT("A3b", "\"You had the lighter. Nobody knows how you got hold of it. I got Evelyn as far as the stairs. Couldn't get her any further.\"");
		}
	default:
		switch (S)
		{
		case 0: return bPersonal ? LOCTEXT("E0a", "Daniel. You came. I knew you would. - So you remember that much.")
		                         : LOCTEXT("E0b", "\"It's warm in here. Stay in the warm, Daniel. Don't go out to the labyrinth. Please. Not this time.\"");
		case 1: return bPersonal ? LOCTEXT("E1a", "\"Do I know you? - Sorry. Are you a guest? Should you be in this part of the building?\"")
		                         : LOCTEXT("E1b", "\"The east wing's closed. There was an accident. I'm not meant to talk about it. - You're not meant to be out of your room.\"");
		case 2: return bPersonal ? LOCTEXT("E2a", "\"You think I was your wife. - I sat with you three years, Daniel. Held your hand when you couldn't sleep. That's not nothing. But it's not that.\"")
		                         : LOCTEXT("E2b", "\"Voss thinks if you walk the room enough times you'll remember. I think every time you walk it, you build a new one. You're good at rooms.\"");
		default: return bPersonal ? LOCTEXT("E3a", "\"You promised you wouldn't leave me here. - You left Charlotte. Then you left me. You're good at leaving, Danny.\"")
		                          : LOCTEXT("E3b", "\"There's smoke in the corridor. Can you smell it? You always can. It's the fourteenth of December. It's always the fourteenth.\"");
		}
	}
}

FText FKamraStory::ResidentGhostText(EKamraResident Who)
{
	switch (Who)
	{
	case EKamraResident::Harrow: return LOCTEXT("GHar", "Porcelain, cold to the touch, in a dinner jacket gone grey with dust. A cardboard tag hangs from the wrist on a string: HARROW, T. - EAST WING - DECEASED 14.12.1955. There is nobody in it, and nobody ever was.");
	case EKamraResident::Arthur: return LOCTEXT("GArt", "Porcelain. A caretaker's coat that is really an orderly's white jacket under the grime. The tag: BELL, A. - NIGHT ORDERLY, WARD C - DECEASED 14.12.1999. The hands are blistered, as if from heat.");
	default: return LOCTEXT("GEve", "Porcelain, in a nurse's uniform. Its head is turned a little towards you, as if listening. The tag: EVELYN - NURSING STAFF, WARD C - 14.12.1999. The space for 'DECEASED' has been left empty.");
	}
}

FText FKamraStory::AttendantGreeting(int32 Stage)
{
	switch (FMath::Clamp(Stage, 0, MaxStage))
	{
	case 0: return LOCTEXT("V0", "\"Mister Mercer. We've been expecting you. Your keys are all here. Take your time. Everyone does.\"");
	case 1: return LOCTEXT("V1", "\"You keep asking what happened here. - You've never once asked what you did.\"");
	case 2: return LOCTEXT("V2", "\"It'll be cold in the labyrinth tonight. Dress warm. And when you get to the little door - this time, open it.\"");
	case 3: return LOCTEXT("V3", "You know who I am. You always have. Sit down, Daniel. Tell me about your sister.");
	default: return LOCTEXT("V4", "\"You shouldn't have come up. - There's one room left on the board. You know which. Your room's ready, Mister Mercer.\"");
	}
}

FText FKamraStory::HubWhisper(int32 Stage, int32 Index)
{
	static const TArray<FText> Early = {
		LOCTEXT("W0", "(a telephone, somewhere upstairs) ringing in a room with no line"),
		LOCTEXT("W1", "a piano in the ballroom, three notes of something you almost know"),
		LOCTEXT("W2", "(a service bell) once, very close behind you"),
		LOCTEXT("W3", "footsteps on the floor above, keeping pace with yours"),
	};
	static const TArray<FText> Late = {
		LOCTEXT("W4", "He's by the desk now. He's looking at the phone. Don't turn round, Daniel."),
		LOCTEXT("W5", "Evelyn, from the corridor: \"Daniel?\" - then your own voice: \"Don't follow her. She isn't real.\""),
		LOCTEXT("W6", "children laughing, outside, in the blizzard"),
		LOCTEXT("W7", "(the public address) \"Patient zero-one-four to the nurses' station.\""),
		LOCTEXT("W8", "a small voice, at the glass: \"It's cold, Danny.\""),
	};
	const TArray<FText>& Set = Stage >= 2 ? Late : Early;
	return Set[FMath::Abs(Index) % Set.Num()];
}

FText FKamraStory::RegisterLastPage(bool bSecret)
{
	const FText Entry = LOCTEXT("RegLast",
		"BELLWETHER HOTEL - ORIGINAL GUEST REGISTER.\nHundreds of names. Some crossed out. Some with departure dates. Most without.\nDANIEL MERCER. Room: 312. Arrival: December 14, 1999. Purpose: Psychiatric observation. Status: Long-term resident. Departure: not recorded.\nSPECIAL INSTRUCTIONS: Do not allow the patient to leave without supervision.");
	if (!bSecret)
	{
		return Entry;
	}
	return FText::Format(LOCTEXT("RegSecret", "{0}\n\nBelow it, on a page that was stuck to the next one: PATIENT 015 - EVELYN MERCER. Admitted: the same day."), Entry);
}

#undef LOCTEXT_NAMESPACE
