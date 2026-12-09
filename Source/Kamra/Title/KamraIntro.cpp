// KAMRA — the intro: what the Bellwether was, and the letter that brings you back to it (Docs/INTRO.md).

#include "Title/KamraIntro.h"

#include "CanvasItem.h"
#include "Components/AudioComponent.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kamra.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Save/KamraProfile.h"
#include "Sound/SoundBase.h"
#include "UI/KamraType.h"

#define LOCTEXT_NAMESPACE "KamraIntro"

namespace KamraIntroLocal
{
	constexpr float FadeIn = 1.2f;
	constexpr float FadeOut = 1.0f;
	constexpr float Gap = 0.5f;
	constexpr float Lead = 1.0f;        // black before the first plate
	constexpr float OutroLength = 2.0f; // black after the last
	constexpr float HoldSeconds = 1.0f; // hold E / A this long to skip
	constexpr float TypeRate = 34.0f;   // characters a second on the letter

	const FLinearColor Bone(0.86f, 0.83f, 0.76f);
	const FLinearColor Dim(0.56f, 0.53f, 0.48f);
	const FLinearColor Ink(0.80f, 0.74f, 0.61f);
	const FLinearColor Rule(0.55f, 0.03f, 0.03f);
	const FLinearColor Sheet(0.075f, 0.062f, 0.05f);

	/** Word-wraps Text to MaxWidth pixels at the given type settings. */
	TArray<FString> Wrap(const FString& Text, float MaxWidth, float Scale, FName Face, int32 Tracking)
	{
		TArray<FString> Lines;
		TArray<FString> Words;
		Text.ParseIntoArray(Words, TEXT(" "), true);
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			if (!Line.IsEmpty() && KamraType::Measure(Try, Scale, Face, Tracking).X > MaxWidth)
			{
				Lines.Add(Line);
				Line = Word;
			}
			else
			{
				Line = Try;
			}
		}
		if (!Line.IsEmpty())
		{
			Lines.Add(Line);
		}
		return Lines;
	}
}

TArray<FKamraIntroPlate> UKamraIntro::Plates()
{
	TArray<FKamraIntroPlate> P;
	auto Add = [&P](const FText& Dateline, const FText& Body, const FText& After, bool bLetter, float Hold, FName Cue)
	{
		FKamraIntroPlate Plate;
		Plate.Dateline = Dateline;
		Plate.Body = Body;
		Plate.Afterthought = After;
		Plate.bLetter = bLetter;
		Plate.Hold = Hold;
		Plate.Cue = Cue;
		P.Add(Plate);
	};
	// I. What the Bellwether was. Text only, over the storm and a waltz from very far away.
	Add(LOCTEXT("D1", "THE NORTHERN RANGES, CANADA"),
		LOCTEXT("P1", "Above the pass, in the pines, stands the Bellwether Hotel. In the winter of 1955 it was the finest retreat in the country."),
		FText::GetEmpty(), false, 6.0f, TEXT("Waltz"));
	Add(LOCTEXT("D2", "14 DECEMBER 1955   ·   THE WINTER BALL"),
		LOCTEXT("P2", "A storm closed the road during the ball. For the guests' safety, the bell captain locked the ballroom doors from outside. There were forty-one guests."),
		LOCTEXT("A2", "None of them checked out."), false, 8.0f, NAME_None);
	Add(LOCTEXT("D3", "THE INQUEST"),
		LOCTEXT("P3", "The inquest called it a boiler fire. The Bellwether closed its doors, and stood empty in the snow for twenty-three years."),
		LOCTEXT("A3", "In the valley they say the lights still come on, every fourteenth of December."), false, 8.0f, TEXT("Cut"));
	// II. The letter. Typed out, and read in a calm voice you will hear again at the front desk.
	Add(LOCTEXT("D4", "NOVEMBER 1978"),
		LOCTEXT("L1", "Dear Mr. Mercer. The Bellwether has new owners, who prefer not to give their names. Before it reopens we require one man to stay five nights: restore the heating, and inspect the rooms, the electrical plant and the grounds."),
		FText::GetEmpty(), true, 11.0f, NAME_None);
	Add(FText::GetEmpty(),
		LOCTEXT("L2", "The previous caretaker abandoned the property. You will find everything as he left it. There is one instruction, and it is not negotiable: do not enter the east wing."),
		FText::GetEmpty(), true, 9.0f, NAME_None);
	Add(FText::GetEmpty(),
		LOCTEXT("L3", "You are expected on the fourteenth of December. Your room has been made ready. The Management."),
		FText::GetEmpty(), true, 6.5f, NAME_None);
	// III. You.
	Add(FText::GetEmpty(),
		LOCTEXT("P7", "You have never been up the mountain before."),
		LOCTEXT("A7", "You are almost sure of it."), false, 6.0f, TEXT("Quiet"));
	return P;
}

TArray<FKamraIntroPlate> UKamraIntro::NightPlates(int32 Stage)
{
	// Docs/INTRO.md, "The nights". Each tells what the last night did and what tonight asks; none says what is true.
	TArray<FKamraIntroPlate> P;
	auto Add = [&P](const FText& Dateline, const FText& Body, const FText& After, float Hold, FName Cue)
	{
		FKamraIntroPlate Plate;
		Plate.Dateline = Dateline;
		Plate.Body = Body;
		Plate.Afterthought = After;
		Plate.Hold = Hold;
		Plate.Cue = Cue;
		P.Add(Plate);
	};
	switch (Stage)
	{
	case 1:
		Add(LOCTEXT("N1D1", "THE FIRST NIGHT"),
			LOCTEXT("N1P1", "The power came back. The lifts ran. Room 312 opened for you, and something behind its walls let you out again."),
			LOCTEXT("N1A1", "You do not remember going to bed."), 7.0f, NAME_None);
		Add(LOCTEXT("N1D2", "15 DECEMBER 1978"),
			LOCTEXT("N1P2", "In the morning the pass road is gone under the snow. The telephone at the front desk has no line."),
			LOCTEXT("N1A2", "It rang twice in the night anyway."), 7.0f, TEXT("Cut"));
		Add(FText::GetEmpty(),
			LOCTEXT("N1P3", "The boiler is cold. And somewhere in the ballroom, someone is playing the piano: the same few bars, over and over. The hotel is meant to be empty."),
			LOCTEXT("N1A3", "The night manager has keys for you. He says you asked for them."), 8.0f, TEXT("Waltz"));
		break;
	case 2:
		Add(LOCTEXT("N2D1", "16 DECEMBER 1978"),
			LOCTEXT("N2P1", "The heating knocks in the pipes again. The man at the piano never turns round. The caretaker in the boiler room calls you Danny."),
			LOCTEXT("N2A1", "You never told him your name."), 8.0f, NAME_None);
		Add(FText::GetEmpty(),
			LOCTEXT("N2P2", "Tonight the generator failed. Every clock in the building stopped at 3:17. The backup is in a shed beyond the maze behind the hotel."),
			LOCTEXT("N2A2", "Out in the hedges, something is cutting."), 8.0f, TEXT("Cut"));
		break;
	case 3:
		Add(LOCTEXT("N3D1", "17 DECEMBER 1978"),
			LOCTEXT("N3P1", "You came back out of the maze with a photograph of yourself, standing in front of this hotel. It was still warm."),
			LOCTEXT("N3A1", "You do not remember it being taken."), 8.0f, TEXT("Cut"));
		Add(FText::GetEmpty(),
			LOCTEXT("N3P2", "The pages in your notebook do not say what they said. When you are not looking at it, the front desk looks like a nurses' station."),
			FText::GetEmpty(), 7.0f, NAME_None);
		Add(FText::GetEmpty(),
			LOCTEXT("N3P3", "The note in your pocket has rewritten itself. It says: Return to Room 312."),
			LOCTEXT("N3A3", "The note you left in 312 says: do not go to Room 312."), 8.0f, TEXT("Quiet"));
		break;
	case 4:
		Add(LOCTEXT("N4D1", "18 DECEMBER 1978   ·   THE LAST NIGHT"),
			LOCTEXT("N4P1", "The crew is due in the morning. Seven pieces are on the board in the lobby, and they all seem to be about you."),
			FText::GetEmpty(), 8.0f, TEXT("Waltz"));
		Add(FText::GetEmpty(),
			LOCTEXT("N4P2", "The guests are waiting at the front desk, in a line, very still. Outside, in the snow, a little girl with no coat on is looking up at the windows."),
			LOCTEXT("N4A2", "Mr Mercer, your room is ready."), 9.0f, TEXT("Cut"));
		break;
	default:
		break;
	}
	return P;
}

bool UKamraIntro::ShouldPlay()
{
	const FString Cmd(FCommandLine::Get());
	return !Cmd.Contains(TEXT("KamraAutoplay")) && !Cmd.Contains(TEXT("KamraPhotoTour")) && !Cmd.Contains(TEXT("NoIntro"))
		&& !FParse::Param(FCommandLine::Get(), TEXT("unattended"));
}

float UKamraIntro::NominalSeconds()
{
	using namespace KamraIntroLocal;
	float Total = Lead + OutroLength;
	for (const FKamraIntroPlate& Plate : Plates())
	{
		Total += FadeIn + Plate.Hold + FadeOut + Gap;
	}
	return Total;
}

USoundBase* UKamraIntro::LoadSound(const FString& Name) const
{
	const FString Package = FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s"), *Name);
	if (!FPackageName::DoesPackageExist(Package))
	{
		return nullptr;
	}
	return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Name));
}

UAudioComponent* UKamraIntro::PlayLoop(const TCHAR* Name, float Volume, float FadeInSeconds)
{
	USoundBase* Sound = LoadSound(Name);
	UAudioComponent* Audio = (Sound && Player.IsValid()) ? UGameplayStatics::SpawnSound2D(Player.Get(), Sound, Volume) : nullptr;
	if (Audio)
	{
		Audio->FadeIn(FadeInSeconds, Volume);
	}
	return Audio;
}

void UKamraIntro::Start(APlayerController* InPlayer)
{
	StartPlates(InPlayer, Plates());
}

void UKamraIntro::StartPlates(APlayerController* InPlayer, const TArray<FKamraIntroPlate>& InPlates)
{
	Player = InPlayer;
	List = InPlates;
	Current = -1;
	PlateTime = -KamraIntroLocal::Lead;
	Elapsed = 0.0f;
	Outro = -1.0f;
	bRunning = true;
	Wind = PlayLoop(TEXT("SFX_Blizzard_Exterior_Loop"), 0.35f, 3.0f);
	UE_LOG(LogKamra, Display, TEXT("Intro: %d plates, about %.0f s"), List.Num(), NominalSeconds());
}

void UKamraIntro::BeginPlate(int32 Index)
{
	Current = Index;
	PlateTime = 0.0f;
	LastTyped = 0;
	NextKey = 0.0f;
	const FKamraIntroPlate& Plate = List[Index];
	PlateHold = Plate.Hold;

	if (Plate.Cue == TEXT("Waltz"))
	{
		Waltz = PlayLoop(TEXT("MUS_Ballroom_Waltz_Loop"), 0.16f, 5.0f); // a ballroom a long way off
	}
	else if (Plate.Cue == TEXT("Cut"))
	{
		if (Waltz) { Waltz->Stop(); Waltz = nullptr; } // the music stops; nobody stops it
		Clock = PlayLoop(TEXT("SFX_Clock_Tick_Loop"), 0.3f, 1.0f);
		Flicker = 0.35f;
	}
	else if (Plate.Cue == TEXT("Quiet"))
	{
		if (Clock) { Clock->FadeOut(2.5f, 0.0f); Clock = nullptr; }
	}

	// Every plate is read aloud: VO_KamraIntro_<key> (Tools/Voice/make_voices.py), the body as it appears, the
	// afterthought when it appears (just after the body is spoken). The plate holds until the voice is done.
	AfterAt = -1.0f;
	AfterLine = nullptr;
	bAfterSpoken = false;
	if (Player.IsValid())
	{
		float Spoken = 0.0f;
		if (USoundBase* Line = LineFor(Plate.Body))
		{
			if (Voice) { Voice->Stop(); }
			Voice = UGameplayStatics::SpawnSound2D(Player.Get(), Line, 1.0f);
			Spoken = Line->GetDuration();
			PlateHold = FMath::Max(PlateHold, Spoken + 1.0f);
		}
		if (!Plate.Afterthought.IsEmpty())
		{
			AfterLine = LineFor(Plate.Afterthought);
			if (Spoken > 0.0f)
			{
				// Spoken as it appears, after a breath; the plate then stays long enough to hear it out.
				AfterAt = FMath::Max(0.0f, Spoken - KamraIntroLocal::FadeIn + 0.8f);
				const float AfterLen = AfterLine ? AfterLine->GetDuration() : 2.5f;
				PlateHold = FMath::Max(PlateHold, AfterAt + AfterLen + 1.2f);
			}
		}
	}
}

USoundBase* UKamraIntro::LineFor(const FText& Text) const
{
	const TOptional<FString> Namespace = FTextInspector::GetNamespace(Text);
	const TOptional<FString> Key = FTextInspector::GetKey(Text);
	if (!Namespace.IsSet() || !Key.IsSet())
	{
		return nullptr;
	}
	return LoadSound(FString::Printf(TEXT("VO_%s_%s"), *Namespace.GetValue(), *Key.GetValue()));
}

void UKamraIntro::Skip()
{
	if (!bRunning || Outro >= 0.0f)
	{
		return;
	}
	UE_LOG(LogKamra, Display, TEXT("Intro skipped at %.1f s"), Elapsed);
	if (Voice) { Voice->FadeOut(0.6f, 0.0f); }
	if (Waltz) { Waltz->FadeOut(0.8f, 0.0f); }
	if (Clock) { Clock->FadeOut(0.8f, 0.0f); }
	if (Wind) { Wind->FadeOut(1.5f, 0.0f); }
	Outro = KamraIntroLocal::OutroLength * 0.5f; // a shorter black after a skip
}

bool UKamraIntro::Draw(UCanvas* Canvas, float Dt)
{
	using namespace KamraIntroLocal;
	if (!bRunning || !Canvas)
	{
		return false;
	}
	Elapsed += Dt;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float UIScale = FMath::Max(0.75f, H / 1080.0f);

	// The lobby is still there behind it, almost lost (it is dark on purpose).
	FCanvasTileItem Dark(FVector2D::ZeroVector, FVector2D(W, H), FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
	Dark.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Dark);

	if (Outro >= 0.0f)
	{
		Outro += Dt;
		FCanvasTileItem Black(FVector2D::ZeroVector, FVector2D(W, H), FLinearColor(0.0f, 0.0f, 0.0f, FMath::Clamp(Outro / 0.6f, 0.0f, 1.0f)));
		Black.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Black);
		if (Outro >= OutroLength)
		{
			bRunning = false;
			if (Wind) { Wind->Stop(); }
			return false;
		}
		return true;
	}

	// Advance through the plates.
	PlateTime += Dt;
	if (Current >= 0 && AfterAt >= 0.0f && !bAfterSpoken && PlateTime >= KamraIntroLocal::FadeIn + AfterAt)
	{
		bAfterSpoken = true;
		if (AfterLine && Player.IsValid())
		{
			if (Voice) { Voice->Stop(); }
			Voice = UGameplayStatics::SpawnSound2D(Player.Get(), AfterLine, 1.0f);
		}
	}
	if (Current < 0)
	{
		if (PlateTime >= 0.0f) { BeginPlate(0); }
	}
	else if (PlateTime >= FadeIn + PlateHold + FadeOut + Gap)
	{
		if (Current + 1 < List.Num())
		{
			BeginPlate(Current + 1);
		}
		else
		{
			if (Wind) { Wind->FadeOut(2.0f, 0.0f); }
			Outro = 0.0f;
			return true;
		}
	}

	// Hold E / gamepad A to skip (Esc skips at once, through the title HUD's menu input).
	if (const APlayerController* PC = Player.Get())
	{
		const bool bHeld = PC->IsInputKeyDown(EKeys::E) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) || PC->IsInputKeyDown(EKeys::Enter);
		HoldToSkip = bHeld ? HoldToSkip + Dt : FMath::Max(0.0f, HoldToSkip - Dt * 2.0f);
		if (HoldToSkip >= HoldSeconds)
		{
			Skip();
		}
	}

	if (Current >= 0)
	{
		DrawPlate(Canvas, UIScale);
	}

	// A lamp somewhere failing, once, when the music stops.
	if (Flicker > 0.0f)
	{
		Flicker -= Dt;
		const float A = (FMath::FRand() < 0.5f ? 0.10f : 0.03f) * FMath::Clamp(Flicker / 0.35f, 0.0f, 1.0f);
		FCanvasTileItem Lamp(FVector2D::ZeroVector, FVector2D(W, H), FLinearColor(0.9f, 0.82f, 0.62f, A));
		Lamp.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Lamp);
	}

	// Letterbox and a little grain: it should feel like something filmed a long time ago.
	FCanvasTileItem Top(FVector2D::ZeroVector, FVector2D(W, H * 0.1f), FLinearColor::Black);
	Canvas->DrawItem(Top);
	FCanvasTileItem Bottom(FVector2D(0.0f, H * 0.9f), FVector2D(W, H * 0.1f), FLinearColor::Black);
	Canvas->DrawItem(Bottom);
	FRandomStream Grain(FMath::Rand());
	for (int32 I = 0; I < 140; ++I)
	{
		const float S = Grain.FRandRange(1.0f, 2.5f) * UIScale;
		FCanvasTileItem Speck(FVector2D(Grain.FRandRange(0.0f, W), Grain.FRandRange(H * 0.1f, H * 0.9f)), FVector2D(S, S),
			FLinearColor(Bone.R, Bone.G, Bone.B, Grain.FRandRange(0.02f, 0.06f)));
		Speck.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Speck);
	}

	DrawSkipHint(Canvas, UIScale);
	return true;
}

void UKamraIntro::DrawPlate(UCanvas* Canvas, float UIScale)
{
	using namespace KamraIntroLocal;
	const FKamraIntroPlate& Plate = List[Current];
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float In = FMath::Clamp(PlateTime / FadeIn, 0.0f, 1.0f);
	const float Out = 1.0f - FMath::Clamp((PlateTime - FadeIn - PlateHold) / FadeOut, 0.0f, 1.0f);
	// A projector's breath: the brightness never quite holds still.
	const float Weave = 0.94f + 0.06f * FMath::Sin(Elapsed * 7.3f) * FMath::Sin(Elapsed * 2.1f);
	const float Alpha = FMath::Min(In, Out) * Weave;
	if (Alpha <= 0.001f)
	{
		return;
	}

	if (!Plate.bLetter)
	{
		// Centred plates: a dateline in spaced capitals, a red rule drawn out under it, the text, then the afterthought.
		const float BodyScale = 1.55f * UIScale;
		const TArray<FString> Lines = Wrap(Plate.Body.ToString(), W * 0.52f, BodyScale, KamraType::Light, 20);
		const float LineH = KamraType::Measure(TEXT("Ag"), BodyScale, KamraType::Light).Y * 1.35f;
		float Y = H * 0.5f - (Lines.Num() * LineH) * 0.5f;
		if (!Plate.Dateline.IsEmpty())
		{
			const FVector2D Size = KamraType::Measure(Plate.Dateline.ToString(), 1.0f * UIScale, KamraType::Regular, 420);
			const float DY = Y - Size.Y - 34.0f * UIScale;
			KamraType::DrawCentred(Canvas, Plate.Dateline.ToString(), W * 0.5f, DY, FLinearColor(Dim.R, Dim.G, Dim.B, Alpha), 1.0f * UIScale, KamraType::Regular, 420, false);
			const float RuleW = Size.X * 0.5f * FMath::Clamp((PlateTime - 0.4f) / 1.6f, 0.0f, 1.0f);
			FCanvasTileItem Line(FVector2D((W - RuleW) * 0.5f, DY + Size.Y + 8.0f * UIScale), FVector2D(RuleW, FMath::Max(1.0f, 2.0f * UIScale)),
				FLinearColor(Rule.R, Rule.G, Rule.B, 0.85f * Alpha));
			Line.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Line);
		}
		for (const FString& L : Lines)
		{
			KamraType::DrawCentred(Canvas, L, W * 0.5f, Y, FLinearColor(Bone.R, Bone.G, Bone.B, Alpha), BodyScale, KamraType::Light, 20, false);
			Y += LineH;
		}
		if (!Plate.Afterthought.IsEmpty())
		{
			const float Late = AfterAt >= 0.0f
				? FMath::Clamp((PlateTime - FadeIn - AfterAt) / 0.8f, 0.0f, 1.0f)   // appears as it is spoken
				: FMath::Clamp((PlateTime - FadeIn - PlateHold * 0.45f) / 1.5f, 0.0f, 1.0f);
			KamraType::DrawCentred(Canvas, Plate.Afterthought.ToString(), W * 0.5f, Y + LineH * 0.8f,
				FLinearColor(Dim.R, Dim.G, Dim.B, FMath::Min(Late, Out) * Weave), 1.25f * UIScale, KamraType::Italic, 20, false);
		}
		return;
	}

	// The letter: a dark sheet under a lamp that isn't quite there, the text typed out line by line.
	const float SheetW = FMath::Min(W * 0.5f, 860.0f * UIScale);
	const float Margin = 54.0f * UIScale;
	const float TypeScale = 1.3f * UIScale;
	const TArray<FString> Lines = Wrap(Plate.Body.ToString(), SheetW - Margin * 2.0f, TypeScale, KamraType::Regular, 30);
	const float LineH = KamraType::Measure(TEXT("Ag"), TypeScale, KamraType::Regular, 30).Y * 1.5f;
	const float HeaderH = Plate.Dateline.IsEmpty() ? 0.0f : LineH * 1.6f;
	const float SheetH = Margin * 2.0f + HeaderH + Lines.Num() * LineH;
	const float SX = (W - SheetW) * 0.5f, SY = (H - SheetH) * 0.5f;
	FCanvasTileItem Paper(FVector2D(SX, SY), FVector2D(SheetW, SheetH), FLinearColor(Sheet.R, Sheet.G, Sheet.B, 0.92f * Alpha));
	Paper.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Paper);
	float Y = SY + Margin;
	if (!Plate.Dateline.IsEmpty())
	{
		KamraType::Draw(Canvas, Plate.Dateline.ToString(), SX + Margin, Y, FLinearColor(Dim.R, Dim.G, Dim.B, Alpha), 0.95f * UIScale, KamraType::Regular, 380, false);
		Y += HeaderH;
	}
	int32 Total = 0;
	for (const FString& L : Lines) { Total += L.Len(); }
	// Typed fast enough to finish within three quarters of the hold, never slower than TypeRate.
	const float Rate = FMath::Max(TypeRate, Total / FMath::Max(1.0f, PlateHold * 0.75f));
	int32 Typed = FMath::Clamp(FMath::FloorToInt((PlateTime - FadeIn * 0.5f) * Rate), 0, Total);
	// A typewriter, softly, every few letters.
	if (Typed > LastTyped && Typed < Total && Typed >= NextKey && Player.IsValid())
	{
		if (USoundBase* Key = LoadSound(TEXT("SFX_Typewriter_Key")))
		{
			UGameplayStatics::PlaySound2D(Player.Get(), Key, 0.16f, FMath::FRandRange(0.94f, 1.06f));
		}
		NextKey = Typed + FMath::RandRange(3, 5);
	}
	LastTyped = Typed;
	for (const FString& L : Lines)
	{
		if (Typed <= 0)
		{
			break;
		}
		const FString Shown = L.Left(Typed);
		KamraType::Draw(Canvas, Shown, SX + Margin, Y, FLinearColor(Ink.R, Ink.G, Ink.B, Alpha), TypeScale, KamraType::Regular, 30, false);
		Typed -= L.Len();
		Y += LineH;
	}
}

void UKamraIntro::DrawSkipHint(UCanvas* Canvas, float UIScale)
{
	using namespace KamraIntroLocal;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const FString Hint = TEXT("HOLD  E / A  TO SKIP       ESC");
	const float Scale = 0.8f * UIScale;
	const FVector2D Size = KamraType::Measure(Hint, Scale, KamraType::Regular, 300);
	const float X = W - Size.X - 48.0f * UIScale, Y = H * 0.95f - Size.Y * 0.5f;
	const float A = 0.28f + 0.5f * FMath::Clamp(HoldToSkip / HoldSeconds, 0.0f, 1.0f);
	KamraType::Draw(Canvas, Hint, X, Y, FLinearColor(Dim.R, Dim.G, Dim.B, A), Scale, KamraType::Regular, 300, false);
	if (HoldToSkip > 0.0f)
	{
		const float Fill = Size.X * FMath::Clamp(HoldToSkip / HoldSeconds, 0.0f, 1.0f);
		FCanvasTileItem Bar(FVector2D(X, Y + Size.Y + 5.0f * UIScale), FVector2D(Fill, FMath::Max(1.0f, 2.0f * UIScale)), FLinearColor(Bone.R, Bone.G, Bone.B, 0.7f));
		Bar.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Bar);
	}
}

#undef LOCTEXT_NAMESPACE
