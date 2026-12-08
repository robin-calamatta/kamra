// KAMRA — the guest-room nightmares (see the header for the hotel's history).

#include "Game/KamraAdventures.h"

#include "Game/KamraExpedition.h"

#define LOCTEXT_NAMESPACE "KamraAdventure"

namespace KamraAdventureData
{
	using T = EKamraRoomTheme;
	using S = EKamraSealKind;
	const TArray<S> SealsA = { S::Code, S::Portrait, S::Offering };
	const TArray<S> SealsB = { S::Code, S::Portrait, S::Candles };
	const TArray<S> SealsC = { S::Code, S::Offering, S::Candles };
	const TArray<S> SealsD = { S::Portrait, S::Offering, S::Candles };

	TArray<FKamraAdventures::FFragment>& FragmentList()
	{
		static TArray<FKamraAdventures::FFragment> List;
		return List;
	}
	void Frag(int32 Room, int32 Index, const FText& Title, const FText& Body)
	{
		FragmentList().Add({ FName(*FString::Printf(TEXT("Frag%d_%d"), Room, Index)), Title, Body, Room });
	}
}

const TArray<FKamraAdventureDef>& FKamraAdventures::All()
{
	using namespace KamraAdventureData;
	static TArray<FKamraAdventureDef> List;
	if (List.Num() > 0)
	{
		return List;
	}

	// ------------------------------------------------------------------ 313: The Long Bath (Agnes Kell, 1955)
	{
		FKamraAdventureDef D; D.Room = 313; D.Speaker = TEXT("agnes");
		D.Owner = LOCTEXT("313Owner", "Agnes Kell - Room 313 - 14 December 1955");
		D.Intro = LOCTEXT("313Intro", "Don't let the water go cold. If it goes cold I'll have to get out. And if I get out, I'll have to go down to dinner. And he'll be there.");
		D.Escape = LOCTEXT("313Escape", "Somewhere, a plug is pulled. The water goes down at last, gurgling, for a long time. At the bottom of the bath there is nothing at all. Not even her rings.");
		D.Seals = SealsA;
		D.CodeLock = LOCTEXT("313Lock", "the drain valve");
		D.CodeIntro = LOCTEXT("313LockI", "A brass valve with three numbered wheels, slick with something that isn't water. A plate: DRAIN - ROOM 313 - HOTEL STAFF ONLY.");
		D.CodeClue = LOCTEXT("313Clue", "SHE COUNTED THE TAPS\n{0}");
		D.PortraitName = LOCTEXT("313Port", "a portrait of a woman in a bathing cap");
		D.TokenName = LOCTEXT("313Token", "one of Agnes's rings");
		D.AltarName = LOCTEXT("313Altar", "the soap dish by the basin");
		D.AltarIntro = LOCTEXT("313AltarI", "A china soap dish. Three small hollows are worn into it, ring-shaped, as if someone took her rings off here every night for a very long time.");
		D.AltarMesh = TEXT("SM_Sink_Pedestal");
		D.Writings = { LOCTEXT("313W1", "DON'T GET OUT"), LOCTEXT("313W2", "DINNER IS BEING KEPT WARM") };
		D.FloorMat = TEXT("MI_Tile_Ceramic"); D.WallMat = TEXT("MI_Paint_Teal"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(0.55f, 0.85f, 0.75f); D.LightScale = 0.55f;
		D.Themes = { T::Bathroom, T::Bathroom, T::Flooded, T::Corridor, T::GuestRoom };
		D.Portraits = 5; D.PortraitSkin = TEXT("MI_Drowned_Skin"); D.bBleeding = true; D.bMirrors = true;
		D.FigureMesh = TEXT("SM_BathGhost"); D.Figures = 4;   // Agnes, standing in the doorways, dripping
		D.Ambience = TEXT("SFX_Water_Drip_Loop");
		List.Add(D);
		Frag(313, 1, LOCTEXT("313F1T", "Agnes Kell's diary, 14 December 1955"),
			LOCTEXT("313F1", "The Winter Ball is tonight. Gerald wants me in the green dress. The bell captain came round to say the pass road is closed and nobody is to leave until morning, for our own safety. He said it twice. He smiled the second time."));
		Frag(313, 2, LOCTEXT("313F2T", "Agnes Kell's diary, later"),
			LOCTEXT("313F2", "They locked the ballroom doors at midnight. From the outside. I was up here with a headache. I could hear them dancing for hours. Then I could hear them knocking. Then nothing at all. I ran a bath. I have been in it ever since."));
		Frag(313, 3, LOCTEXT("313F3T", "Agnes Kell's diary, the last page"),
			LOCTEXT("313F3", "A tall man in a bell captain's cap comes in every hour to change the water. He never speaks. He is very patient. He tells me, with his face and not his mouth, that dinner is being kept warm for me. When they opened this room in the spring, the bath was full, and warm, and empty."));
	}

	// ------------------------------------------------------------------ 314: The Party That Never Ended (the Winter Ball)
	{
		FKamraAdventureDef D; D.Room = 314; D.Speaker = TEXT("lorna");
		D.Owner = LOCTEXT("314Owner", "Lorna Vale, hostess - the Winter Ball - 14 December 1955");
		D.Intro = LOCTEXT("314Intro", "Everyone stays till morning! That's the rule, darling. Nobody leaves the Winter Ball before the sun comes up. ... The sun is taking such a long time.");
		D.Escape = LOCTEXT("314Escape", "The chain drops off the ballroom doors. Behind you, forty-one people stop dancing at once, and turn, and watch you go.");
		D.Seals = SealsB;
		D.CodeLock = LOCTEXT("314Lock", "the chain on the ballroom doors");
		D.CodeIntro = LOCTEXT("314LockI", "A chain through the handles, and a padlock with three brass wheels. Scratched deep into the wood around it, by a lot of different hands: WE KNOCKED ALL NIGHT.");
		D.CodeClue = LOCTEXT("314Clue", "THE LAST WALTZ\n{0}");
		D.PortraitName = LOCTEXT("314Port", "a portrait of a smiling dancer");
		D.Writings = { LOCTEXT("314W1", "EVERYONE STAYS"), LOCTEXT("314W2", "TILL MORNING") };
		D.FloorMat = TEXT("MI_Wood_Walnut"); D.WallMat = TEXT("MI_Velvet_Burgundy"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(1.0f, 0.72f, 0.38f); D.LightScale = 0.6f;
		D.Themes = { T::Ballroom, T::Ballroom, T::Dining, T::Corridor };
		D.Portraits = 4; D.FigureMesh = TEXT("SM_HollowGuest_A"); D.Figures = 6; D.bUpsideDown = true;
		D.Ambience = TEXT("SFX_Party_Murmur_Loop");
		D.Seals = { S::Code, S::Portrait, S::Signature };
		D.CodeClue = LOCTEXT("314Clue2", "THE BAND PLAYED UNTIL\n{0}");
		D.Riddle = EKamraRiddle::Melody;
		D.RiddleObjective = LOCTEXT("314RO", "play the last waltz on the gramophone");
		D.RiddleClue = LOCTEXT("314RC", "PLAY US THE LAST WALTZ\nG - E - C - E");
		D.RiddleRight = LOCTEXT("314RR", "The record crackles, and the last waltz plays, slow and wrong. In the next room, forty-one people start to dance.");
		List.Add(D);
		Frag(314, 1, LOCTEXT("314F1T", "Invitation to the Bellwether Winter Ball"),
			LOCTEXT("314F1", "Forty-one guests. A band from the city. Champagne until dawn. The management guarantees that EVERYONE STAYS TILL MORNING. In twenty years, not one guest had ever asked what happened to the ones who didn't."));
		Frag(314, 2, LOCTEXT("314F2T", "The hostess's diary"),
			LOCTEXT("314F2", "Lorna Vale, midnight. The bell captain has locked the doors because of the storm. The band keeps playing. Mr. Harrow keeps asking where his wife is. People are dancing very slowly now, because they are tired, and because it is getting so cold."));
		Frag(314, 3, LOCTEXT("314F3T", "Inventory, April 1956"),
			LOCTEXT("314F3", "Ballroom reopened after the thaw. Forty-one place settings, untouched. Forty-one coats in the cloakroom. No guests. The inquest found that the guests had died in a boiler fire. There was no fire damage. Nobody asked about the doors."));
	}

	// ------------------------------------------------------------------ 315: The Night Porter (Silas Orme)
	{
		FKamraAdventureDef D; D.Room = 315; D.Speaker = TEXT("orme");
		D.Owner = LOCTEXT("315Owner", "Silas Orme, bell captain - Room 315 - every night since 1955");
		D.Intro = LOCTEXT("315Intro", "Back to bed, sir. It's after quiet hours. ... Back to bed. ... I won't tell you again. I'll just keep bringing you back.");
		D.Escape = LOCTEXT("315Escape", "The strongbox swings open. Inside there is only a bell captain's cap, the brim worn smooth by a hand that never once let go of it.");
		D.Seals = SealsC;
		D.CodeLock = LOCTEXT("315Lock", "the porter's strongbox");
		D.CodeIntro = LOCTEXT("315LockI", "A black strongbox bolted to the wall, three wheels on the front. Stencilled on the lid: NIGHT PORTER - RETURNS.");
		D.CodeClue = LOCTEXT("315Clue", "RETURNED D.M.\n{0}");
		D.TokenName = LOCTEXT("315Token", "a brass room key");
		D.AltarName = LOCTEXT("315Altar", "the porter's luggage trolley");
		D.AltarIntro = LOCTEXT("315AltarI", "A luggage trolley with three empty hooks, each labelled in a neat hand: RETURNED. RETURNED. RETURNED.");
		D.AltarMesh = TEXT("SM_LuggageCart");
		D.Writings = { LOCTEXT("315W1", "BACK TO BED"), LOCTEXT("315W2", "QUIET HOURS") };
		D.FloorMat = TEXT("MI_Carpet_Plain"); D.WallMat = TEXT("MI_Wood_WalnutDark"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(1.0f, 0.58f, 0.32f); D.LightScale = 0.4f;
		D.Themes = { T::Corridor, T::Corridor, T::Linen, T::GuestRoom };
		D.Portraits = 3; D.FigureMesh = TEXT("SM_Familiar"); D.Figures = 3; D.bLuggage = true; D.bBleeding = true;
		D.Ambience = TEXT("SFX_Clock_Tick_Loop");
		D.Seals = { S::Code, S::Signature, S::Candles };
		D.Riddle = EKamraRiddle::Decoys;
		D.RiddleObjective = LOCTEXT("315RO", "find the three suitcases tagged D.M.");
		D.RiddleClue = LOCTEXT("315RC", "HIS LUGGAGE\nD. M.");
		D.RiddlePrompt = LOCTEXT("315RP", "Open the suitcase tagged {0}");
		D.RiddleRight = LOCTEXT("315RR", "Inside, folded very neatly: a hospital gown, and a wristband with your number on it.");
		D.RiddleWrong = LOCTEXT("315RW", "The suitcase tagged {0} is full of wet hair. Something in it turns over.");
		D.RightLabels = { LOCTEXT("315L1", "D.M."), LOCTEXT("315L1", "D.M."), LOCTEXT("315L1", "D.M.") };
		D.WrongLabels = { LOCTEXT("315W1", "R.H."), LOCTEXT("315W2", "A.K."), LOCTEXT("315W3", "F.A."), LOCTEXT("315W4", "L.V."), LOCTEXT("315W5", "T.P.") };
		D.RiddleMesh = TEXT("SM_Suitcase_Old");
		D.RiddleNeeded = 3;
		List.Add(D);
		Frag(315, 1, LOCTEXT("315F1T", "Staff record: Orme, S."),
			LOCTEXT("315F1", "Bell captain, 1949 to 1955. 'Exemplary. Never takes a night off. Never seems to sleep.' Complaints from guests: he enters without knocking. He stands at the foot of the bed until you wake up."));
		Frag(315, 2, LOCTEXT("315F2T", "Orme's instructions to new staff"),
			LOCTEXT("315F2", "Guests are not to wander after quiet hours. A guest who wanders is to be returned to his room. If he wanders again, he is to be returned again. A guest who keeps wandering is to be returned somewhere he cannot wander from."));
		Frag(315, 3, LOCTEXT("315F3T", "Caretakers' log, 1956 to 1977"),
			LOCTEXT("315F3", "Staff missing after the fire: ORME, S. Every winter since, the caretakers report a very tall man in a bell captain's cap on the third floor at seventeen minutes past three, returning nobody to their rooms. Nobody stays on as caretaker for more than one winter."));
	}

	// ------------------------------------------------------------------ 318: Do Not Disturb (June Ashby)
	{
		FKamraAdventureDef D; D.Room = 318; D.Speaker = TEXT("june");
		D.Owner = LOCTEXT("318Owner", "June Ashby - Room 318 - 14 December 1955");
		D.Intro = LOCTEXT("318Intro", "Shh. Don't knock. He'll be back any minute, and I don't want him to think I've been waiting. ... I haven't been waiting. I've only kept his plate warm.");
		D.Escape = LOCTEXT("318Escape", "The door to the hall unlocks. Behind you, a chair scrapes back from the table, very gently, for somebody who isn't there.");
		D.Seals = SealsD;
		D.PortraitName = LOCTEXT("318Port", "a portrait of a man in a dinner jacket");
		D.TokenName = LOCTEXT("318Token", "one of Frank's cufflinks");
		D.AltarName = LOCTEXT("318Altar", "the second place at the table");
		D.AltarIntro = LOCTEXT("318AltarI", "A room-service trolley laid for two. His side has never been touched. The napkin is still folded into a swan, and the swan is grey with dust.");
		D.AltarMesh = TEXT("SM_ServiceCart_Tray");
		D.Writings = { LOCTEXT("318W1", "DO NOT DISTURB"), LOCTEXT("318W2", "HE PROMISED") };
		D.FloorMat = TEXT("MI_Carpet_Burgundy"); D.WallMat = TEXT("MI_Wallpaper_Cream"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(1.0f, 0.66f, 0.42f); D.LightScale = 0.5f;
		D.Themes = { T::Dining, T::GuestRoom, T::Dining, T::Corridor };
		D.Portraits = 5; D.FigureMesh = TEXT("SM_Waitress"); D.Figures = 3; D.bBleeding = true;   // the night waitress, still bringing dinner
		D.Ambience = TEXT("SFX_Whispers_Loop");
		D.Seals = { S::Portrait, S::Offering, S::Signature };
		D.Riddle = EKamraRiddle::Decoys;
		D.RiddleObjective = LOCTEXT("318RO", "find the plate kept warm for Mr. Ashby");
		D.RiddlePrompt = LOCTEXT("318RP", "Lift the cloche marked {0}");
		D.RiddleRight = LOCTEXT("318RR", "His plate. Still warm, after all these years. Under the napkin, his wedding ring.");
		D.RiddleWrong = LOCTEXT("318RW", "Under the cloche marked {0}: a plate of something that is still breathing.");
		D.RightLabels = { LOCTEXT("318L1", "MR. ASHBY") };
		D.WrongLabels = { LOCTEXT("318W1", "MRS. ASHBY"), LOCTEXT("318W2", "ROOM 312"), LOCTEXT("318W3", "MR. HARROW"), LOCTEXT("318W4", "THE GUEST"), LOCTEXT("318W5", "STAFF") };
		D.RiddleMesh = TEXT("SM_ServiceCart_Tray");
		List.Add(D);
		Frag(318, 1, LOCTEXT("318F1T", "June Ashby's letter to her mother"),
			LOCTEXT("318F1", "Frank went out after dinner to see the stone labyrinth by moonlight, in the snow. The night porter said it was perfectly safe. He said lots of guests go out there, and they always come back, eventually."));
		Frag(318, 2, LOCTEXT("318F2T", "June Ashby, the third night"),
			LOCTEXT("318F2", "The staff are very kind. They bring dinner for two every evening and take it away untouched. The tall porter stands in the hall all night so that I won't go out looking for Frank. For my own safety. I have stopped asking him to move."));
		Frag(318, 3, LOCTEXT("318F3T", "Caretaker's note, 1956"),
			LOCTEXT("318F3", "Frank Ashby found in the thaw, in the middle of the labyrinth, sitting against the little door with his back to it. Mrs. Ashby found in 318, at the table, in her good dress. The room-service bell in 318 still rings at dinner time. I have stopped answering it."));
	}

	// ------------------------------------------------------------------ 320: The Children's Floor (the Little Bellwether club)
	{
		FKamraAdventureDef D; D.Room = 320; D.Speaker = TEXT("tommy");
		D.Owner = LOCTEXT("320Owner", "Tommy Price, aged seven - the children's floor - 14 December 1955");
		D.Intro = LOCTEXT("320Intro", "Do you want to play? We've been playing hide and seek since the ball. Nobody's found us yet. ... You're it.");
		D.Escape = LOCTEXT("320Escape", "The toy chest lid creaks up. Somewhere inside the walls a small voice says, Found you, and starts to laugh, and doesn't stop.");
		D.Seals = SealsA;
		D.CodeLock = LOCTEXT("320Lock", "the toy chest");
		D.CodeIntro = LOCTEXT("320LockI", "A painted toy chest with a combination lock far too big for it. Three wheels. Something inside is breathing very quietly, the way children do when they are trying to win.");
		D.CodeClue = LOCTEXT("320Clue", "COUNT US\n{0}");
		D.PortraitName = LOCTEXT("320Port", "a school photograph of a boy");
		D.TokenName = LOCTEXT("320Token", "a wooden toy block");
		D.AltarName = LOCTEXT("320Altar", "the toy shelf");
		D.AltarIntro = LOCTEXT("320AltarI", "A shelf of toys, every one facing the wall. There's a gap for three wooden blocks, and the dust around the gap has small fingerprints in it.");
		D.AltarMesh = TEXT("SM_ToyShelf");
		D.Writings = { LOCTEXT("320W1", "YOU'RE IT"), LOCTEXT("320W2", "READY OR NOT"), LOCTEXT("320W3", "MISTER POCKETS IS IT NOW") };
		D.FloorMat = TEXT("MI_Wood_Walnut"); D.WallMat = TEXT("MI_Paint_Teal"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(1.0f, 0.78f, 0.52f); D.LightScale = 0.5f;
		D.Themes = { T::GuestRoom, T::Linen, T::Corridor, T::GuestRoom };
		// Mister Pockets, the children's entertainer, still counting to a hundred in his paint (the clown).
		D.Portraits = 4; D.FigureMesh = TEXT("SM_Clown"); D.Figures = 4; D.bToys = true;
		D.Ambience = TEXT("SFX_Whispers_Loop");
		D.Seals = { S::Code, S::Signature, S::Offering };
		D.Riddle = EKamraRiddle::Decoys;
		D.RiddleObjective = LOCTEXT("320RO", "hide and seek: find the four children");
		D.RiddleClue = LOCTEXT("320RC", "FOUR OF US\nCOME AND FIND US");
		D.RiddlePrompt = LOCTEXT("320RP", "Tap {0} on the shoulder");
		D.RiddleRight = LOCTEXT("320RR", "\"Found me,\" says a small voice, delighted - and nobody is there.");
		D.RightLabels = { LOCTEXT("320L1", "the hiding child"), LOCTEXT("320L1", "the hiding child"), LOCTEXT("320L1", "the hiding child"), LOCTEXT("320L1", "the hiding child") };
		D.RiddleMesh = TEXT("SM_Charlotte");
		D.RiddleNeeded = 4;
		List.Add(D);
		Frag(320, 1, LOCTEXT("320F1T", "Leaflet: the Little Bellwether Club"),
			LOCTEXT("320F1", "Leave the little ones with us during the Winter Ball! Games, songs, Mister Pockets the clown, and our famous hide-and-seek in the old service corridors. The children are supervised at all times by our friendly bell captain."));
		Frag(320, 2, LOCTEXT("320F2T", "Written in crayon on the back of the leaflet"),
			LOCTEXT("320F2", "the tall man is it. he is very good at it. he found sally and he found peter and he took them somewhere to wait. mister pockets helps him look now. his face is still painted but it is wrong underneath. I am hiding in the wall. I am the best at hiding. I am going to win."));
		Frag(320, 3, LOCTEXT("320F3T", "Newspaper cutting, January 1956"),
			LOCTEXT("320F3", "SEARCH ENDS AT MOUNTAIN HOTEL. The search for three children missing since the Bellwether fire has been called off. Staff say the children were heard playing in the walls as late as Christmas Day."));
	}

	// ------------------------------------------------------------------ 322: The Second Honeymoon (Margaret Harrow)
	{
		FKamraAdventureDef D; D.Room = 322; D.Speaker = TEXT("margaret");
		D.Owner = LOCTEXT("322Owner", "Margaret Harrow - Room 322 - 14 December 1955");
		D.Intro = LOCTEXT("322Intro", "I'm nearly ready, Teddy. Just one more dress. ... No. I don't like this one either. Go down without me. I'll only be a minute.");
		D.Escape = LOCTEXT("322Escape", "The last gown slides off its hanger and lies down on the floor, very neatly, as if somebody had just stepped out of it.");
		D.Seals = SealsB;
		D.CodeLock = LOCTEXT("322Lock", "her jewellery case");
		D.CodeIntro = LOCTEXT("322LockI", "A leather jewellery case with a three-wheel lock, monogrammed M.H. It is warm, as if someone has only just put it down.");
		D.CodeClue = LOCTEXT("322Clue", "OUR SONG\n{0}");
		D.PortraitName = LOCTEXT("322Port", "a wedding portrait");
		D.Writings = { LOCTEXT("322W1", "ONE MORE DRESS"), LOCTEXT("322W2", "TEDDY PLAY OUR SONG") };
		D.FloorMat = TEXT("MI_Carpet_Burgundy"); D.WallMat = TEXT("MI_Wallpaper_Cream"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(1.0f, 0.55f, 0.55f); D.LightScale = 0.5f;
		D.Themes = { T::GuestRoom, T::Bathroom, T::Ballroom, T::GuestRoom };
		D.Portraits = 5; D.PortraitSkin = TEXT("MI_Porcelain"); D.FigureMesh = TEXT("SM_Mannequin_Stand"); D.Figures = 7; D.bMirrors = true;
		D.Ambience = TEXT("MUS_Ballroom_Waltz_Warped_Loop");
		D.Seals = { S::Code, S::Portrait, S::Signature };
		D.Riddle = EKamraRiddle::Decoys;
		D.RiddleObjective = LOCTEXT("322RO", "find the dress she wrote about");
		D.RiddleClue = LOCTEXT("322RC", "THE GREEN ONE\nWITH THE BRASS BUTTONS");
		D.RiddlePrompt = LOCTEXT("322RP", "Take down {0}");
		D.RiddleRight = LOCTEXT("322RR", "The green dress. In its pocket, her wedding ring, and a note: I'm ready, Teddy.");
		D.RiddleWrong = LOCTEXT("322RW", "As you touch {0} it moves under your hand, as if someone were still wearing it.");
		D.RightLabels = { LOCTEXT("322L1", "the green dress") };
		D.WrongLabels = { LOCTEXT("322W1", "the white dress"), LOCTEXT("322W2", "the red dress"), LOCTEXT("322W3", "the black dress"), LOCTEXT("322W4", "the grey dress"), LOCTEXT("322W5", "the sage dress") };
		D.RiddleMesh = TEXT("SM_Mannequin_Stand");
		List.Add(D);
		Frag(322, 1, LOCTEXT("322F1T", "Margaret Harrow's dance card, 1955"),
			LOCTEXT("322F1", "Every dance taken by T. Harrow. Pencilled at the bottom: Second honeymoon. Twenty years married. He still holds the door open for me. I still pretend I haven't noticed."));
		Frag(322, 2, LOCTEXT("322F2T", "A note on the dressing table"),
			LOCTEXT("322F2", "I came up to change. The bell captain said dinner would be kept for me, and he locked the door so nobody would bother me. I can hear Teddy at the piano downstairs, playing our song. He plays three notes, and stops, and starts again."));
		Frag(322, 3, LOCTEXT("322F3T", "Coroner's note, spring 1956"),
			LOCTEXT("322F3", "HARROW, M. Found seated at the dressing table in an evening gown, the door locked from outside. Nine more gowns laid out on the bed. Her husband was never found. Staff have since reported a gentleman matching his description playing the ballroom piano."));
	}

	// ------------------------------------------------------------------ 323: Long Exposure (Paul Fenwick, 1983)
	{
		FKamraAdventureDef D; D.Room = 323; D.Speaker = TEXT("paul");
		D.Owner = LOCTEXT("323Owner", "Paul Fenwick, photographer - Room 323 - 14 December 1983");
		D.Intro = LOCTEXT("323Intro", "Hold still. ... Don't look at the camera. Look behind you. ... That's it. That's the shot.");
		D.Escape = LOCTEXT("323Escape", "The flash goes off one last time. In the white, for a moment, the photographer is standing exactly where you are standing. Then it's only you.");
		D.Seals = SealsC;
		D.CodeLock = LOCTEXT("323Lock", "the camera case");
		D.CodeIntro = LOCTEXT("323LockI", "A battered aluminium camera case, three-wheel lock. Taped to the lid: DO NOT OPEN IN DAYLIGHT. NOT DEVELOPED YET.");
		D.CodeClue = LOCTEXT("323Clue", "FRAME\n{0}");
		D.TokenName = LOCTEXT("323Token", "a roll of exposed film");
		D.AltarName = LOCTEXT("323Altar", "the developing desk");
		D.AltarIntro = LOCTEXT("323AltarI", "A desk turned into a darkroom: trays, tongs, a red bulb. Three empty film canisters, lids off, waiting.");
		D.AltarMesh = TEXT("SM_Desk_Writing");
		D.Writings = { LOCTEXT("323W1", "HOLD STILL"), LOCTEXT("323W2", "CLOSER EVERY FRAME") };
		D.FloorMat = TEXT("MI_Rubber_Black"); D.WallMat = TEXT("MI_Paint_Olive"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(1.0f, 0.1f, 0.06f); D.LightScale = 0.45f;
		D.Themes = { T::Corridor, T::Library, T::GuestRoom, T::Corridor };
		D.Portraits = 8; D.PortraitSkin = TEXT("MI_Photo_Placeholder"); D.FigureMesh = TEXT("SM_Familiar"); D.Figures = 2; D.bFlash = true;
		D.Ambience = TEXT("SFX_Dread_Bed_Loop");
		D.bCodeInFlashOnly = true;
		D.CodeIntro = LOCTEXT("323LockI2", "A battered aluminium camera case, three-wheel lock. Taped to the lid: DO NOT OPEN IN DAYLIGHT. NOT DEVELOPED YET. The numbers are somewhere you can only see when the flash goes off.");
		List.Add(D);
		Frag(323, 1, LOCTEXT("323F1T", "Paul Fenwick's notebook"),
			LOCTEXT("323F1", "The Bellwether's been closed for nearly thirty years, but the third-floor lights still come on at night. Got in through the laundry. Going to shoot the ballroom at dawn. Something is walking about on the floor above me. Probably a cat. A very tall cat."));
		Frag(323, 2, LOCTEXT("323F2T", "Paul Fenwick's notebook, later"),
			LOCTEXT("323F2", "Shot a whole roll of the corridor. There was nobody there. Developed it in the bathroom. There's a man in a grey coat in every frame, a little closer each time. Frame thirty-six is just his eye."));
		Frag(323, 3, LOCTEXT("323F3T", "Ward C admission card, 1983"),
			LOCTEXT("323F3", "FENWICK, P. Found wandering on the third floor, insisting that he was still developing. Admitted for observation by Dr. E. Voss. Discharged: blank. Personal effects: one camera, film removed."));
	}

	// ------------------------------------------------------------------ 324: The Treatment Room (Nurse Ruth Hale, Ward C)
	{
		FKamraAdventureDef D; D.Room = 324; D.Speaker = TEXT("ruth");
		D.Owner = LOCTEXT("324Owner", "Ruth Hale, staff nurse - Ward C treatment room - 1987");
		D.Intro = LOCTEXT("324Intro", "Patient zero one four, back in the water, please. Doctor Voss says the cold helps you remember. ... Shh. I know. I know it does.");
		D.Escape = LOCTEXT("324Escape", "The drains gulp. As the water goes down, there are footprints on the white tile under it: small, bare, wet, leading away from the bath. Very cold.");
		D.Seals = SealsA;
		D.CodeLock = LOCTEXT("324Lock", "the medicine cabinet");
		D.CodeIntro = LOCTEXT("324LockI", "A steel medicine cabinet with a three-wheel lock. A card in the slot: 014 - DOSE AS DIRECTED BY DR. VOSS ONLY.");
		D.CodeClue = LOCTEXT("324Clue", "DOSE\n{0}");
		D.PortraitName = LOCTEXT("324Port", "a framed photograph of the Ward C staff");
		D.TokenName = LOCTEXT("324Token", "a patient's wristband");
		D.AltarName = LOCTEXT("324Altar", "the duty desk");
		D.AltarIntro = LOCTEXT("324AltarI", "The night nurse's desk. A register is open at a page of names with no discharge dates. Three lines are blank, as if three patients have not been admitted yet.");
		D.AltarMesh = TEXT("SM_Desk_Writing");
		D.Writings = { LOCTEXT("324W1", "WHERE IS SHE"), LOCTEXT("324W2", "AGAIN") };
		D.FloorMat = TEXT("MI_Plastic_Ivory"); D.WallMat = TEXT("MI_Tile_Ceramic"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(0.7f, 0.85f, 1.0f); D.LightScale = 0.75f;
		D.Themes = { T::Bathroom, T::Flooded, T::Corridor, T::GuestRoom };
		// The night nurses are still on their rounds (the zombie nurse).
		D.Portraits = 3; D.FigureMesh = TEXT("SM_Nurse"); D.Figures = 4; D.bBleeding = true;
		D.Ambience = TEXT("SFX_Amb_Bathrooms_Loop");
		D.Seals = { S::Code, S::Signature, S::Offering };
		D.Riddle = EKamraRiddle::Decoys;
		D.RiddleObjective = LOCTEXT("324RO", "put three patients back in their beds");
		D.RiddleClue = LOCTEXT("324RC", "THEIR BEDS\nFENWICK - ORME - PRICE");
		D.RiddlePrompt = LOCTEXT("324RP", "Read the name card: {0}");
		D.RiddleRight = LOCTEXT("324RR", "The name is right. Under the sheet, something sighs, and lies still.");
		D.RiddleWrong = LOCTEXT("324RW", "{0}. The sheet sits up.");
		D.RightLabels = { LOCTEXT("324L1", "FENWICK, P."), LOCTEXT("324L2", "ORME, S."), LOCTEXT("324L3", "PRICE, T.") };
		D.WrongLabels = { LOCTEXT("324W1", "HALE, R."), LOCTEXT("324W2", "ASHBY, F."), LOCTEXT("324W3", "KELL, A."), LOCTEXT("324W4", "VALE, L.") };
		D.RiddleMesh = TEXT("SM_Bed_Single");
		D.RiddleNeeded = 3;
		List.Add(D);
		Frag(324, 1, LOCTEXT("324F1T", "Ward C: treatment protocol"),
			LOCTEXT("324F1", "Cold immersion, twenty minutes, twice daily. The patient is to be asked the same question throughout: Where is she? The answers are to be recorded and never corrected. Correction ends the session. We do not want the session to end. - E. Voss"));
		Frag(324, 2, LOCTEXT("324F2T", "Nurse Ruth Hale, letter of resignation"),
			LOCTEXT("324F2", "I can't do the water any more. Fourteen sits in it shaking and says the cold one, the cold room, and Doctor Voss writes it down and smiles and says again. He doesn't want him to get better. He wants him to get there."));
		Frag(324, 3, LOCTEXT("324F3T", "Dr. Voss, reply (never sent)"),
			LOCTEXT("324F3", "Nurse Hale misunderstands. The patient will not recover by forgetting. He will recover, or something far more interesting will happen, when he goes back into that room and opens the door. This house is very good at rooms. I am only building him the right one."));
	}

	// ------------------------------------------------------------------ 325: Snow Indoors (Ellen Mercer, the old house)
	{
		FKamraAdventureDef D; D.Room = 325; D.Speaker = TEXT("ellen");
		D.Owner = LOCTEXT("325Owner", "Ellen Mercer - the old house in the valley - 14 December 1976");
		D.Intro = LOCTEXT("325Intro", "Charlotte? Charlotte, come in now, it's getting dark. ... Danny, where's your sister? Danny. Look at me. Where is she?");
		D.Escape = LOCTEXT("325Escape", "All at once, in every room, the snow stops falling. Somewhere close, a small voice says, You found me. It does not sound happy.");
		D.Seals = SealsD;
		D.PortraitName = LOCTEXT("325Port", "a family photograph");
		D.TokenName = LOCTEXT("325Token", "a photograph of Charlotte");
		D.AltarName = LOCTEXT("325Altar", "the empty coat stand");
		D.AltarIntro = LOCTEXT("325AltarI", "A coat stand by a door that leads nowhere. A child's red hooded coat should hang on the lowest hook. There is only frost in the shape of it.");
		D.AltarMesh = TEXT("SM_Mannequin_Stand");
		D.Writings = { LOCTEXT("325W1", "WHERE IS SHE DANNY"), LOCTEXT("325W2", "IT'S COLD") };
		D.FloorMat = TEXT("MI_Snow"); D.WallMat = TEXT("MI_Ice"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(0.6f, 0.75f, 1.0f); D.LightScale = 0.5f;
		D.Themes = { T::GuestRoom, T::Corridor, T::Linen, T::Dining };
		D.Portraits = 4; D.FigureMesh = TEXT("SM_Charlotte"); D.Figures = 2; D.bSnow = true;
		D.Ambience = TEXT("SFX_Wind_Interior_Gusts_Loop");
		D.Seals = { S::Portrait, S::Offering, S::Signature };
		D.Riddle = EKamraRiddle::Dig;
		D.RiddleObjective = LOCTEXT("325RO", "follow the small footprints, and dig");
		D.RiddlePrompt = LOCTEXT("325RP", "Dig in {0}");
		D.RiddleRight = LOCTEXT("325RR", "Under the snow, a small red mitten, dry and warm, as if it had only just been taken off.");
		D.RiddleWrong = LOCTEXT("325RW", "Only snow in {0}. Then, under it, a small cold hand closes on yours, and lets go.");
		D.RightLabels = { LOCTEXT("325L1", "the snow drift") };
		D.WrongLabels = { LOCTEXT("325L1", "the snow drift"), LOCTEXT("325L1", "the snow drift"), LOCTEXT("325L1", "the snow drift"), LOCTEXT("325L1", "the snow drift") };
		D.RiddleMesh = TEXT("SM_SnowDrift_A");
		List.Add(D);
		Frag(325, 1, LOCTEXT("325F1T", "Ellen Mercer, a letter to her sister"),
			LOCTEXT("325F1", "We've taken the old house in the valley for Christmas. Danny is twelve and sulking, because he has to share a room with Charlotte. She follows him everywhere. She thinks he hung the moon."));
		Frag(325, 2, LOCTEXT("325F2T", "Ellen Mercer, police statement"),
			LOCTEXT("325F2", "Danny came in for dinner on his own. He said Charlotte had gone off somewhere. We looked all night in the snow. We never thought to look in the storage room at the back of the house. It was bolted. From the outside. Why would she be in there, if it was bolted from the outside?"));
		Frag(325, 3, LOCTEXT("325F3T", "Ellen Mercer, a letter to Dr. Voss"),
			LOCTEXT("325F3", "He doesn't speak. He sits by the window and watches the snow. Please, Doctor. Everyone says your clinic can make them remember. I don't want him to remember. I want him to stop looking at the snow like that."));
	}

	// ------------------------------------------------------------------ 326: The Mirror Room (the other Daniel)
	{
		FKamraAdventureDef D; D.Room = 326; D.Speaker = TEXT("reflection");
		D.Owner = LOCTEXT("326Owner", "Daniel Mercer, the reflection - Room 326 - every December");
		D.Intro = LOCTEXT("326Intro", "You stopped. I didn't. ... Somebody has to keep moving, Danny. Somebody has to go back for her.");
		D.Escape = LOCTEXT("326Escape", "Every mirror in the rooms cracks at once, from the centre out, like ice on a pond when someone steps on it.");
		D.Seals = SealsB;
		D.CodeLock = LOCTEXT("326Lock", "the mirrored cabinet");
		D.CodeIntro = LOCTEXT("326LockI", "A cabinet faced with mirror glass, three wheels set into it. Everything in this room is the wrong way round. You suspect the numbers are too.");
		D.CodeClue = LOCTEXT("326Clue", "SEE IT AS I DO\n{0}");
		D.PortraitName = LOCTEXT("326Port", "a portrait of you");
		D.Writings = { LOCTEXT("326W1", "YOUR TURN"), LOCTEXT("326W2", "I WENT BACK") };
		D.FloorMat = TEXT("MI_Marble_Cream"); D.WallMat = TEXT("MI_Mirror_Glass"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(0.85f, 0.9f, 1.0f); D.LightScale = 0.45f;
		D.Themes = { T::GuestRoom, T::Bathroom, T::Corridor, T::Library };
		D.Portraits = 4; D.FigureMesh = TEXT("SM_Familiar"); D.Figures = 4; D.bUpsideDown = true; D.bMirrors = true;
		D.Ambience = TEXT("SFX_Dread_Bed_Loop");
		D.bPortraitInMirrorOnly = true;
		D.Writings.Add(LOCTEXT("326W3", "ONLY THE GLASS SEES HER"));
		List.Add(D);
		Frag(326, 1, LOCTEXT("326F1T", "Nursing note, Ward C, 1994"),
			LOCTEXT("326F1", "Fourteen will not look in mirrors. When made to, he says the man in the glass got there first. Asked where, he says: The door. He's always already at the door."));
		Frag(326, 2, LOCTEXT("326F2T", "Written on the back of a mirror, in soap"),
			LOCTEXT("326F2", "I'm the one who went back for her. You're the one who went in to dinner. We take it in turns, every winter. It's your turn."));
		Frag(326, 3, LOCTEXT("326F3T", "Dr. Voss, session notes"),
			LOCTEXT("326F3", "Mirror exercise, session two hundred and twelve. The patient spoke to his reflection for forty minutes. The reflection, he says, answered. Asked what it said: It said it was twelve, and it was cold, and it had the key in its pocket the whole time."));
	}

	// ------------------------------------------------------------------ 327: The Storage Room (Charlotte)
	{
		FKamraAdventureDef D; D.Room = 327; D.Speaker = TEXT("charlotte");
		D.Owner = LOCTEXT("327Owner", "Charlotte Mercer, aged six - the storage room - 14 December 1976");
		D.Intro = LOCTEXT("327Intro", "Danny? Is that you? I'm not scared. I'm only cold. ... You said you'd come back after dinner. Is it after dinner yet?");
		D.Escape = LOCTEXT("327Escape", "The bolt draws back by itself. The storage room is empty. It was always going to be empty. You were always going to be too late.");
		D.Seals = SealsC;
		D.CodeLock = LOCTEXT("327Lock", "the bolt on the storage room");
		D.CodeIntro = LOCTEXT("327LockI", "A heavy bolt on the outside of a plank door, and on it a padlock with three wheels. Very low down on the door, on the inside, something is knocking. Knock. Knock. Then a long wait.");
		D.CodeClue = LOCTEXT("327Clue", "DANNY HAS THE KEY\n{0}");
		D.TokenName = LOCTEXT("327Token", "a red button from a child's coat");
		D.AltarName = LOCTEXT("327Altar", "the little red coat");
		D.AltarIntro = LOCTEXT("327AltarI", "A child's red hooded coat on a dressmaker's stand, stiff with frost. Three of its buttons are missing. The thread is still there, pulled tight, as if small cold fingers had been twisting them.");
		D.AltarMesh = TEXT("SM_Mannequin_Stand");
		D.Writings = { LOCTEXT("327W1", "DANNY HAS TO KNOCK"), LOCTEXT("327W2", "IS IT AFTER DINNER") };
		D.FloorMat = TEXT("MI_Wood_WalnutDark"); D.WallMat = TEXT("MI_Wood_WalnutDark"); D.CeilMat = TEXT("MI_Wood_WalnutDark");
		D.Light = FLinearColor(0.6f, 0.7f, 1.0f); D.LightScale = 0.25f;
		D.Themes = { T::Linen, T::Linen, T::Corridor, T::GuestRoom };
		D.Portraits = 2; D.bBreathing = true; D.bLuggage = true; D.bBleeding = true;
		D.Ambience = TEXT("SFX_Wall_Scratch_Loop");
		D.Seals = { S::Code, S::Offering, S::Signature };
		D.Riddle = EKamraRiddle::Knock;
		D.RiddleObjective = LOCTEXT("327RO", "listen at the storage door, and knock back");
		D.RiddleRight = LOCTEXT("327RR", "The knocking answers yours, exactly. Then a small voice: \"That's how Danny knocks.\" A bolt slides somewhere.");
		D.RiddleWrong = LOCTEXT("327RW", "Silence. Then, very close to your ear: \"That's not how Danny knocks.\"");
		D.RightLabels = { LOCTEXT("327L1", "the storage door") };
		List.Add(D);
		Frag(327, 1, LOCTEXT("327F1T", "Crayon on the inside of a box lid"),
			LOCTEXT("327F1", "Danny says this is the best hiding place in the whole house and he will count to a hundred and then come and find me. I am being very very quiet. I can hear him going in to dinner."));
		Frag(327, 2, LOCTEXT("327F2T", "The box lid, further down"),
			LOCTEXT("327F2", "my fingers dont work for crayons very well now. I knocked a lot. Danny has to knock first, thats the rule, but I knocked anyway. it is so cold. I think its after dinner now."));
		Frag(327, 3, LOCTEXT("327F3T", "A page torn from a boy's diary"),
			LOCTEXT("327F3", "Fourteenth of December. I bolted it as a joke. Just for a minute. Then Mum called us in and it was pie and I forgot. I forgot. I remembered in bed. I didn't go. I was scared they'd know it was me. I didn't go. I didn't go. I didn't go."));
	}

	// ------------------------------------------------------------------ 328: Last Check-Out (Dr. Elias Voss)
	{
		FKamraAdventureDef D; D.Room = 328; D.Speaker = TEXT("voss");
		D.Owner = LOCTEXT("328Owner", "Dr. Elias Voss, proprietor - the front desk - every December");
		D.Intro = LOCTEXT("328Intro", "Mister Mercer. Checking out? ... I'm afraid there's the matter of the bill. There is always the matter of the bill.");
		D.Escape = LOCTEXT("328Escape", "The ledger closes by itself. Across your name, a red stamp: SETTLED. Underneath, in Voss's small neat hand: For tonight.");
		D.Seals = SealsD;
		D.PortraitName = LOCTEXT("328Port", "a portrait of Dr. Voss");
		D.TokenName = LOCTEXT("328Token", "an unpaid bill with your name on it");
		D.AltarName = LOCTEXT("328Altar", "the guest register");
		D.AltarIntro = LOCTEXT("328AltarI", "The guest register on its brass stand, open at your name. Every line under it says MERCER, D. Every line is unpaid. A pen lies across the page, waiting for you to settle three of them.");
		D.AltarMesh = TEXT("SM_GuestRegister_Stand");
		D.Writings = { LOCTEXT("328W1", "PLEASE SETTLE YOUR ACCOUNT"), LOCTEXT("328W2", "YOUR ROOM IS READY") };
		D.FloorMat = TEXT("MI_Marble_Cream"); D.WallMat = TEXT("MI_Wood_Walnut"); D.CeilMat = TEXT("MI_Plaster_Cream");
		D.Light = FLinearColor(1.0f, 0.68f, 0.42f); D.LightScale = 0.55f;
		D.Themes = { T::Vestibule, T::Library, T::Corridor, T::Dining };
		D.Portraits = 9; D.PortraitSkin = TEXT("MI_Skin_Human"); D.FigureMesh = TEXT("SM_Attendant"); D.Figures = 3; D.bBleeding = true;
		D.Ambience = TEXT("SFX_RoomTone_Lobby_Loop");
		D.Seals = { S::Portrait, S::Signature, S::Candles };
		D.Riddle = EKamraRiddle::Decoys;
		D.RiddleObjective = LOCTEXT("328RO", "find the three bills you have not paid");
		D.RiddleClue = LOCTEXT("328RC", "SETTLE YOUR ACCOUNT\nMERCER D.");
		D.RiddlePrompt = LOCTEXT("328RP", "Pick up the bill: {0}");
		D.RiddleRight = LOCTEXT("328RR", "Another one with your name. The ink is still wet.");
		D.RiddleWrong = LOCTEXT("328RW", "{0}. As you read it, the name runs and becomes yours, and PAID bleeds off the page.");
		D.RightLabels = { LOCTEXT("328L1", "MERCER, D. - UNPAID"), LOCTEXT("328L1", "MERCER, D. - UNPAID"), LOCTEXT("328L1", "MERCER, D. - UNPAID") };
		D.WrongLabels = { LOCTEXT("328W1", "HARROW, T. - PAID"), LOCTEXT("328W2", "KELL, A. - PAID"), LOCTEXT("328W3", "ASHBY, J. - PAID"), LOCTEXT("328W4", "VALE, L. - PAID") };
		D.RiddleMesh = TEXT("SM_Evidence_LedgerPage");
		D.RiddleNeeded = 3;
		List.Add(D);
		Frag(328, 1, LOCTEXT("328F1T", "Deed of sale, 1977"),
			LOCTEXT("328F1", "The Bellwether Hotel, closed since the fire of December 1955, sold to Dr. E. Voss for use as a private clinic. Clause seven: the third floor to remain exactly as found. Clause eight: the bell captain's cap to remain on the front desk."));
		Frag(328, 2, LOCTEXT("328F2T", "Dr. Voss's journal, 1977"),
			LOCTEXT("328F2", "The building remembers the fourteenth of December. Every year, on that night, someone inside it lives through the worst thing they ever did. I have stopped trying to explain it. I have started admitting patients with a worst thing worth living through."));
		Frag(328, 3, LOCTEXT("328F3T", "Dr. Voss's journal, 1999"),
			LOCTEXT("328F3", "Mercer, D. The finest patient this house has ever had. He does not simply relive it. He builds it, every winter, room by room, and walks in. Tonight I have left him a lighter. I want to see what the house does when he burns it down. I suspect it will simply build another."));
	}
	return List;
}

const FKamraAdventureDef* FKamraAdventures::Find(int32 Room)
{
	return All().FindByPredicate([Room](const FKamraAdventureDef& D) { return D.Room == Room; });
}

const TArray<FKamraAdventures::FFragment>& FKamraAdventures::Fragments()
{
	All();
	return KamraAdventureData::FragmentList();
}

const TArray<FKamraAdventures::FCandleMark>& FKamraAdventures::CandleMarks()
{
	static TArray<FCandleMark> List;
	if (List.Num() == 0)
	{
		List.Add({ TEXT("SM_Toy_MusicBox"), LOCTEXT("CMusic", "the music box"), LOCTEXT("CMusicU", "MUSIC BOX") });
		List.Add({ TEXT("SM_RotaryPhone"), LOCTEXT("CPhone", "the telephone"), LOCTEXT("CPhoneU", "TELEPHONE") });
		List.Add({ TEXT("SM_Suitcase_Old"), LOCTEXT("CCase", "the suitcase"), LOCTEXT("CCaseU", "SUITCASE") });
		List.Add({ TEXT("SM_Typewriter"), LOCTEXT("CType", "the typewriter"), LOCTEXT("CTypeU", "TYPEWRITER") });
		List.Add({ TEXT("SM_DeskBell"), LOCTEXT("CBell", "the desk bell"), LOCTEXT("CBellU", "BELL") });
		List.Add({ TEXT("SM_GlassBottle"), LOCTEXT("CBottle", "the bottle"), LOCTEXT("CBottleU", "BOTTLE") });
		List.Add({ TEXT("SM_Toy_SpinningTop"), LOCTEXT("CTop", "the spinning top"), LOCTEXT("CTopU", "SPINNING TOP") });
		List.Add({ TEXT("SM_Toy_Block"), LOCTEXT("CBlock", "the toy block"), LOCTEXT("CBlockU", "BLOCK") });
	}
	return List;
}

FText FKamraAdventures::SealName(EKamraSealKind Kind)
{
	switch (Kind)
	{
	case EKamraSealKind::Code: return LOCTEXT("SealCode", "the lock");
	case EKamraSealKind::Portrait: return LOCTEXT("SealPortrait", "the portrait that is not watching");
	case EKamraSealKind::Offering: return LOCTEXT("SealOffering", "the three things that were taken");
	case EKamraSealKind::Candles: return LOCTEXT("SealCandles", "the four candles");
	default: return LOCTEXT("SealSignature", "the room's own puzzle");
	}
}

#undef LOCTEXT_NAMESPACE
