// KAMRA — minimal canvas HUD: focus dot, interaction prompt, messages, inventory list.

#include "UI/KamraHUD.h"
#include "Gameplay/KamraFear.h"
#include "Gameplay/KamraAdventure.h"
#include "UI/KamraGuide.h"
#include "UI/KamraType.h"
#include "Camera/PlayerCameraManager.h"
#include "Internationalization/Text.h"
#include "Sound/SoundBase.h"
#include "Misc/PackageName.h"
#include "Components/AudioComponent.h"

#include "Game/KamraStory.h"
#include "Gameplay/KamraStoryActors.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/KamraInteractionComponent.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Gameplay/KamraHidingSpot.h"
#include "KamraCharacter.h"
#include "KamraGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraProfile.h"
#include "Gameplay/KamraPuzzles.h"
#include "Title/KamraIntro.h"

namespace KamraHUDLocal
{
	/** What an item is called on screen. Unnamed, or named only by its tag: make something readable of the tag
	 *  ("Item.Evidence.Photograph1974" -> "Photograph 1974"). */
	static FString ItemName(const FKamraInventoryItem& Item)
	{
		const FString Given = Item.DisplayName.ToString();
		if (!Given.IsEmpty() && !(Given.Contains(TEXT(".")) && !Given.Contains(TEXT(" "))))
		{
			return Given;
		}
		FString Leaf = Item.ItemTag.ToString();
		Leaf.Split(TEXT("."), nullptr, &Leaf, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		FString Name;
		for (int32 C = 0; C < Leaf.Len(); ++C)
		{
			const bool bBreak = C > 0 && ((FChar::IsUpper(Leaf[C]) && !FChar::IsUpper(Leaf[C - 1])) || (FChar::IsDigit(Leaf[C]) && !FChar::IsDigit(Leaf[C - 1])));
			Name += FString(bBreak ? TEXT(" ") : TEXT("")) + Leaf[C];
		}
		return Name;
	}
}

#define LOCTEXT_NAMESPACE "Kamra"

AKamraHUD::AKamraHUD()
{
	MenuTextScale = TextScale;
}

UFont* AKamraHUD::GetHUDFont() const
{
	if (Font)
	{
		return Font;
	}
	return GEngine ? GEngine->GetMediumFont() : nullptr;
}

void AKamraHUD::ShowMessage(const FText& Message, float Duration)
{
	if (Message.IsEmpty())
	{
		return;
	}

	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	const double Length = Duration > 0.0f ? Duration : DefaultMessageDuration;

	// Repeating the same line refreshes it instead of stacking duplicates.
	Messages.RemoveAll([&Message](const FTimedMessage& M) { return M.Text.EqualTo(Message); });
	Messages.Add({ Message, Now + Length, Length });

	constexpr int32 MaxMessages = 4;
	while (Messages.Num() > MaxMessages)
	{
		Messages.RemoveAt(0);
	}
}

void AKamraHUD::ShowMessageFor(const AActor* Actor, const FText& Message, float Duration)
{
	const APawn* Pawn = Cast<APawn>(Actor);
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : Cast<APlayerController>(Actor);
	if (PC && PC->IsLocalController())
	{
		if (AKamraHUD* HUD = Cast<AKamraHUD>(PC->GetHUD()))
		{
			HUD->ShowMessage(Message, Duration);
		}
	}
}

void AKamraHUD::DrawShadowedText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale)
{
	UFont* HUDFont = GetHUDFont();
	if (!Canvas || !HUDFont)
	{
		return;
	}
	KamraType::Draw(Canvas, Text, X, Y, Color, Scale); // crisp at its real size, soft shadow
}

void AKamraHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	// A night's cutscene covers everything until it ends (Esc skips, or hold E / A).
	if (Cutscene)
	{
		const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
		if (!Cutscene->Draw(Canvas, Dt))
		{
			Cutscene = nullptr;
			DrawRect(FLinearColor::Black, 0, 0, Canvas->ClipX, Canvas->ClipY);
			const TFunction<void()> Done = MoveTemp(CutsceneDone);
			CutsceneDone = nullptr;
			if (Done) { Done(); }
		}
		return;
	}

	if (!bGameplayUIHidden && !Menu.IsOpen())
	{
		DrawHidingOverlay();
		DrawFocusAndPrompt();
		DrawStamina();
		DrawFear();
		DrawObjective();
	}
	DrawMessages();
	if (!bGameplayUIHidden && !Menu.IsOpen() && !bInventoryOpen)
	{
		DrawControlsHint();
	}
	if (bInventoryOpen && !Menu.IsOpen())
	{
		DrawInventory();
	}
	else if (!bGameplayUIHidden && !Menu.IsOpen())
	{
		const AKamraCharacter* Holder = Cast<AKamraCharacter>(GetOwningPawn());
		const UKamraInventoryComponent* Carried = Holder ? Holder->GetInventoryComponent() : nullptr;
		const int32 Held = Holder ? Holder->GetHeldIndex() : INDEX_NONE;
		if (Carried && Held != INDEX_NONE)
		{
			const float UIScale = Canvas->ClipY / 1080.0f;
			const FKamraInventoryItem& Item = Carried->GetItems()[Held];
			const FString Name = KamraHUDLocal::ItemName(Item);
			const FString Label = Item.Quantity > 1 ? FString::Printf(TEXT("%s  x%d"), *Name, Item.Quantity) : Name;
			float W = 0.0f, H = 0.0f;
			{ const FVector2D Sz = KamraType::Measure(Label, 0.8f * UIScale * TextScale); W = Sz.X; H = Sz.Y; }
			DrawShadowedText(Label, Canvas->ClipX - W - 40.0f * UIScale, Canvas->ClipY - H - 34.0f * UIScale, FLinearColor(TextColor.R, TextColor.G, TextColor.B, 0.6f), 0.8f * UIScale * TextScale);
		}
	}
	DrawFadeAndCard();
	// Voice the dialogue on the page (once per change); stop talking when the page closes.
	{
		const FKamraMenuPage* Page = Menu.Top();
		const FString BodyId = (Page && !Page->Body.IsEmpty()) ? Page->Body.ToString() : FString();
		if (BodyId != LastSpokenBody)
		{
			LastSpokenBody = BodyId;
			if (CurrentVoice) { CurrentVoice->FadeOut(0.3f, 0.0f); CurrentVoice = nullptr; }
			if (Page && !BodyId.IsEmpty())
			{
				SpeakFor(this, Page->Body);
			}
		}
	}
	if (Menu.IsOpen())
	{
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), 0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY);
		const float UIScale = FMath::Max(0.75f, Canvas->ClipY / 1080.0f);
		// Documents and conversations get a wider sheet, higher up.
		const bool bReading = Menu.Top() && (!Menu.Top()->Body.IsEmpty() || Menu.Top()->Footer.ToString().Len() > 90);
		const float PanelW = FMath::Min((bReading ? 780.0f : 600.0f) * UIScale * TextScale, Canvas->ClipX - 60.0f);
		DrawMenuPanel(Canvas->ClipX * 0.5f - PanelW * 0.5f, Canvas->ClipY * (bReading ? 0.12f : 0.28f), PanelW,
			FLinearColor(0.06f, 0.04f, 0.035f, 0.92f), TextColor, AccentColor, /*bCardStyle*/ false);
	}
}

void AKamraHUD::DrawObjective()
{
	const float Delta = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	ObjectiveFlash = FMath::Max(0.0f, ObjectiveFlash - Delta);
	ObjectiveTimer -= Delta;
	if (ObjectiveTimer <= 0.0f || ObjectiveStage < 0)
	{
		ObjectiveTimer = 1.0f;
		const int32 Stage = FKamraStory::Stage(this);
		UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
		if (Profile && Profile->GetProfile() && Stage > Profile->GetProfile()->SeenStoryStage)
		{
			// You never wrote a new note. It is just different now.
			Profile->GetProfile()->SeenStoryStage = Stage;
			Profile->Save();
			ShowMessage(FText::Format(LOCTEXT("NoteRewritten", "You take out your note to check it. It doesn't say what you wrote. It says: \"{0}\""), FKamraStory::Objective(Stage)), 8.0f);
			FKamraFractureFX::Pulse(this, 1.0f);
			ObjectiveFlash = 6.0f;
		}
		ObjectiveStage = Stage;
	}
	const float Scale = FMath::Max(0.75f, Canvas->ClipY / 1080.0f);
	const float Alpha = 0.45f + 0.5f * FMath::Clamp(ObjectiveFlash / 6.0f, 0.0f, 1.0f);
	// In a guest room's nightmare, the note in your pocket is about getting out.
	if (const AKamraAdventureState* Adventure = AKamraAdventureState::Get(this))
	{
		TArray<FString> Words;
		Adventure->Objective().ToString().ParseIntoArrayWS(Words);
		FString Line;
		float Y = 36.0f * Scale;
		const float LineScale = 0.8f * Scale * TextScale;
		for (int32 Index = 0; Index <= Words.Num(); ++Index)
		{
			if (Index == Words.Num() || Line.Len() + Words[Index].Len() > 64)
			{
				DrawShadowedText(Line, 40.0f * Scale, Y, TextColor * FLinearColor(1, 1, 1, 0.8f), LineScale);
				Y += 22.0f * LineScale;
				Line.Reset();
			}
			if (Index < Words.Num()) { Line += (Line.IsEmpty() ? TEXT("") : TEXT(" ")) + Words[Index]; }
		}
		return;
	}
	// The night's note (the story), dim; under it the next real step, which is what you actually do.
	DrawShadowedText(FKamraStory::Objective(ObjectiveStage).ToString(), 40.0f * Scale, 36.0f * Scale, TextColor * FLinearColor(1, 1, 1, Alpha * 0.75f), 0.75f * Scale * TextScale);
	DrawGuide(40.0f * Scale, 36.0f * Scale + 24.0f * Scale * TextScale, Scale);
}

void AKamraHUD::DrawGuide(float X, float Y, float Scale)
{
	const float Delta = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	GuideTimer -= Delta;
	if (GuideTimer <= 0.0f)
	{
		GuideTimer = 0.5f;
		const FKamraGuideStep Step = FKamraGuide::Next(this);
		if (Step.Id != GuideId)
		{
			// A new step: show the way once (unless finding it is the point).
			GuideId = Step.Id;
			GuideMarkerTime = Step.bSearch ? 0.0f : 8.0f;
			GuideLostTime = 0.0f;
			GuideBestDistance = BIG_NUMBER;
		}
		GuideText = Step.Text;
		GuideTarget = Step.Target;
		bGuideHasTarget = Step.bHasTarget;
		bGuideSearch = Step.bSearch;
	}
	if (GuideText.IsEmpty())
	{
		return;
	}

	FVector Eye = FVector::ZeroVector;
	FRotator View = FRotator::ZeroRotator;
	const bool bView = PlayerOwner && PlayerOwner->PlayerCameraManager;
	if (bView)
	{
		PlayerOwner->PlayerCameraManager->GetCameraViewPoint(Eye, View);
	}
	FString Line = GuideText.ToString();
	if (bGuideHasTarget && bView)
	{
		const FText Floor = FKamraGuide::FloorHint(GuideTarget.Z - (Eye.Z - 160.0f));
		if (!Floor.IsEmpty())
		{
			Line += FString::Printf(TEXT("  (%s)"), *Floor.ToString());
		}
		// Lost: no real progress towards it for a while. Then show the way for a few seconds.
		const float Distance = FVector::Dist(Eye, GuideTarget);
		if (Distance < GuideBestDistance - 300.0f)
		{
			GuideBestDistance = Distance;
			GuideLostTime = 0.0f;
		}
		GuideLostTime += Delta;
		if (GuideLostTime > (bGuideSearch ? 90.0f : 45.0f))
		{
			GuideLostTime = 0.0f;
			GuideBestDistance = Distance;
			GuideMarkerTime = 7.0f;
		}
		GuideMarkerTime = FMath::Max(0.0f, GuideMarkerTime - Delta);
		if (GuideMarkerTime > 0.0f && Distance > 250.0f)
		{
			DrawGuideMarker(GuideTarget, FMath::Clamp(GuideMarkerTime, 0.0f, 1.0f));
		}
	}
	DrawShadowedText(Line, X, Y, TextColor * FLinearColor(1, 1, 1, 0.85f), 0.85f * Scale * TextScale);
}

void AKamraHUD::DrawGuideMarker(const FVector& Target, float Alpha)
{
	if (!Canvas || !PlayerOwner || !PlayerOwner->PlayerCameraManager)
	{
		return;
	}
	FVector Eye;
	FRotator View;
	PlayerOwner->PlayerCameraManager->GetCameraViewPoint(Eye, View);
	const FVector2D Centre(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	const float Size = FMath::Max(6.0f, Canvas->ClipY / 120.0f);
	const FLinearColor Colour = TextColor * FLinearColor(1, 1, 1, 0.55f * Alpha);
	const bool bAhead = FVector::DotProduct(View.Vector(), (Target - Eye).GetSafeNormal()) > 0.0f;
	const FVector Projected = Canvas->Project(Target);
	const FVector2D Point(Projected.X, Projected.Y);
	const float Margin = 70.0f * Canvas->ClipY / 1080.0f;
	if (bAhead && Point.X > Margin && Point.X < Canvas->ClipX - Margin && Point.Y > Margin && Point.Y < Canvas->ClipY - Margin)
	{
		// On screen: a small faint diamond over it.
		DrawLine(Point.X, Point.Y - Size, Point.X + Size, Point.Y, Colour, 1.5f);
		DrawLine(Point.X + Size, Point.Y, Point.X, Point.Y + Size, Colour, 1.5f);
		DrawLine(Point.X, Point.Y + Size, Point.X - Size, Point.Y, Colour, 1.5f);
		DrawLine(Point.X - Size, Point.Y, Point.X, Point.Y - Size, Colour, 1.5f);
		return;
	}
	// Off screen (or behind): a chevron at the edge, pointing the way to turn.
	FVector2D Dir;
	if (bAhead)
	{
		Dir = (Point - Centre).GetSafeNormal();
	}
	else
	{
		const FVector Local = View.UnrotateVector(Target - Eye);
		Dir = FVector2D(Local.Y, -Local.Z).GetSafeNormal();
		if (Dir.IsNearlyZero()) { Dir = FVector2D(1.0f, 0.0f); }
		Dir.Y = FMath::Clamp(Dir.Y, -0.3f, 0.3f); // behind you: mostly left or right
		Dir.Normalize();
	}
	const FVector2D Radius(Centre.X - Margin, Centre.Y - Margin);
	const float T = 1.0f / FMath::Max(FMath::Abs(Dir.X) / Radius.X, FMath::Abs(Dir.Y) / Radius.Y);
	const FVector2D Tip = Centre + Dir * T;
	const FVector2D Side(-Dir.Y, Dir.X);
	const FVector2D A = Tip - Dir * Size * 1.6f + Side * Size;
	const FVector2D B = Tip - Dir * Size * 1.6f - Side * Size;
	DrawLine(A.X, A.Y, Tip.X, Tip.Y, Colour, 2.0f);
	DrawLine(B.X, B.Y, Tip.X, Tip.Y, Colour, 2.0f);
}

void AKamraHUD::ShowCaptionFor(const UObject* WorldContext, const FText& Caption)
{
	SpeakFor(WorldContext, Caption);
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(WorldContext);
	if (Profile && !Profile->GetSettings().bSoundCaptions)
	{
		return;
	}
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0))
	{
		if (AKamraHUD* HUD = Cast<AKamraHUD>(PC->GetHUD()))
		{
			HUD->ShowMessage(FText::Format(LOCTEXT("CaptionFormat", "[{0}]"), Caption), 3.0f);
		}
	}
}

bool AKamraHUD::SpeakFor(const UObject* WorldContext, const FText& Line)
{
	// The recorded line is named after the text's localisation key: VO_<namespace>_<key> (Tools/Voice/make_voices.py).
	const TOptional<FString> Namespace = FTextInspector::GetNamespace(Line);
	const TOptional<FString> Key = FTextInspector::GetKey(Line);
	if (!Namespace.IsSet() || !Key.IsSet() || Key.GetValue().IsEmpty())
	{
		return false;
	}
	const FString Name = FString::Printf(TEXT("VO_%s_%s"), *Namespace.GetValue(), *Key.GetValue());
	const FString Package = FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s"), *Name);
	if (!FPackageName::DoesPackageExist(Package))
	{
		return false;
	}
	USoundBase* Voice = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Name));
	const APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	AKamraHUD* HUD = PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr;
	if (!Voice || !HUD)
	{
		return false;
	}
	if (HUD->CurrentVoice)
	{
		HUD->CurrentVoice->Stop();
	}
	HUD->CurrentVoice = UGameplayStatics::SpawnSound2D(HUD, Voice, 1.0f);
	return HUD->CurrentVoice != nullptr;
}

void AKamraHUD::FadeTo(float Alpha, float Seconds)
{
	FadeFrom = FadeAlpha;
	FadeTarget = FMath::Clamp(Alpha, 0.0f, 1.0f);
	FadeDuration = FMath::Max(0.0f, Seconds);
	FadeStart = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	if (FadeDuration <= 0.0f)
	{
		FadeAlpha = FadeTarget;
	}
}

void AKamraHUD::ShowCard(const FText& Title, const FText& Subtitle)
{
	CardTitle = Title;
	CardSubtitle = Subtitle;
	if (!SpeakFor(this, Title))
	{
		SpeakFor(this, Subtitle);
	}
	CardStart = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
}

void AKamraHUD::DrawFadeAndCard()
{
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	if (FadeDuration > 0.0f)
	{
		const float T = FMath::Clamp(static_cast<float>((Now - FadeStart) / FadeDuration), 0.0f, 1.0f);
		FadeAlpha = FMath::Lerp(FadeFrom, FadeTarget, T);
	}
	if (FadeAlpha > 0.001f)
	{
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, FadeAlpha), 0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY);
	}
	if (CardTitle.IsEmpty() && CardSubtitle.IsEmpty())
	{
		return;
	}
	UFont* HUDFont = GetHUDFont();
	const float UIScale = Canvas->ClipY / 1080.0f;
	const float Alpha = FMath::Clamp(static_cast<float>((Now - CardStart) / 1.5), 0.0f, 1.0f);
	float W = 0.0f, H = 0.0f;
	const FString Title = CardTitle.ToString();
	// Title cards: light, widely spaced capitals with a thin rule under them (film title, not a debug label).
	const FVector2D TitleSize = KamraType::DrawCentred(Canvas, Title, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.38f,
		FLinearColor(AccentColor.R, AccentColor.G, AccentColor.B, Alpha), 1.35f * UIScale * TextScale, KamraType::Light, 320);
	W = TitleSize.X; H = TitleSize.Y;
	const float RuleW = FMath::Min(W, 360.0f * UIScale) * FMath::Clamp(static_cast<float>((Now - CardStart) / 2.0), 0.0f, 1.0f);
	DrawRect(FLinearColor(AccentColor.R, AccentColor.G, AccentColor.B, 0.6f * Alpha), (Canvas->ClipX - RuleW) * 0.5f, Canvas->ClipY * 0.38f + H + 8.0f * UIScale, RuleW, FMath::Max(1.0f, UIScale));
	// The subtitle wraps (endings say more than one line), each line centred.
	const float SubAlpha = FMath::Clamp(static_cast<float>((Now - CardStart - 1.0) / 1.5), 0.0f, 1.0f);
	const float MaxW = Canvas->ClipX * 0.62f;
	TArray<FString> Lines;
	TArray<FString> Paragraphs;
	CardSubtitle.ToString().ParseIntoArray(Paragraphs, TEXT("\n"), false);
	for (const FString& Paragraph : Paragraphs)
	{
		TArray<FString> Words;
		Paragraph.ParseIntoArrayWS(Words);
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			float TW = 0.0f, TH = 0.0f;
			{ const FVector2D Sz = KamraType::Measure(Try, 0.85f * UIScale * TextScale, KamraType::Italic); TW = Sz.X; TH = Sz.Y; }
			if (TW > MaxW && !Line.IsEmpty()) { Lines.Add(Line); Line = Word; }
			else { Line = Try; }
		}
		Lines.Add(Line);
	}
	float LineY = Canvas->ClipY * 0.38f + H + 24.0f * UIScale;
	for (const FString& Sub : Lines)
	{
		float SW = 0.0f, SH = 0.0f;
		{ const FVector2D Sz = KamraType::Measure(Sub.IsEmpty() ? FString(TEXT(" ")) : Sub, 0.85f * UIScale * TextScale, KamraType::Italic); SW = Sz.X; SH = Sz.Y; }
		KamraType::Draw(Canvas, Sub, (Canvas->ClipX - SW) * 0.5f, LineY + 14.0f * UIScale, FLinearColor(TextColor.R, TextColor.G, TextColor.B, SubAlpha * 0.85f), 0.85f * UIScale * TextScale, KamraType::Italic);
		LineY += FMath::Max(SH, 20.0f * UIScale) + 4.0f * UIScale;
	}
}

void AKamraHUD::DrawHidingOverlay()
{
	const AKamraHidingSpot* Spot = AKamraHidingSpot::FindSpotOf(GetOwningPawn());
	if (!Spot)
	{
		return;
	}
	// No drawn-on louvres or bands: the camera is really inside the wardrobe / under the bed, so you see the real thing.
	const float H = Canvas->ClipY;
	const FString Hint = bUsingGamepad ? TEXT("[X] Leave") : TEXT("[E] Leave");
	DrawShadowedText(Hint, 40.0f, H - 60.0f * TextScale, FLinearColor(TextColor.R, TextColor.G, TextColor.B, 0.5f), H / 1080.0f * TextScale);
}

void AKamraHUD::DrawFear()
{
	// Your heart, as a trace: bottom left. Faster, taller and redder the more frightened you are.
	const float Fear = AKamraFearDirector::Level(this);
	const float UIScale = Canvas->ClipY / 1080.0f;
	const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	FearPhase += Dt * (1.1f + 2.4f * Fear);
	const float W = 240.0f * UIScale, H = 46.0f * UIScale;
	const float X0 = 40.0f * UIScale, Y0 = Canvas->ClipY - 96.0f * UIScale;
	const FLinearColor Calm(0.75f, 0.72f, 0.62f, 0.55f), Terror(0.85f, 0.08f, 0.06f, 0.9f);
	FLinearColor C = FLinearColor::LerpUsingHSV(Calm, Terror, Fear);
	// Quiet until it matters: the trace fades in only once you are actually frightened, and out again after.
	FearShown = FMath::FInterpTo(FearShown, FMath::SmoothStep(0.12f, 0.3f, Fear), Dt, 2.0f);
	C.A *= FearShown;
	if (C.A < 0.01f)
	{
		return;
	}
	const int32 Steps = 80;
	FVector2D Prev(X0, Y0 + H * 0.5f);
	for (int32 I = 1; I <= Steps; ++I)
	{
		const float U = (float)I / Steps;
		const float T = FMath::Fmod(FearPhase - U * 1.6f, 1.0f);   // one beat per cycle, scrolling left
		float Y = 0.0f;
		if (T > 0.0f && T < 0.06f) { Y = -FMath::Sin(T / 0.06f * PI) * (0.25f + 0.75f * Fear); }
		else if (T >= 0.06f && T < 0.1f) { Y = FMath::Sin((T - 0.06f) / 0.04f * PI) * 0.35f * (0.3f + Fear); }
		const FVector2D Cur(X0 + U * W, Y0 + H * 0.5f + Y * H * 0.5f);
		DrawLine(Prev.X, Prev.Y, Cur.X, Cur.Y, C, 2.0f * UIScale);
		Prev = Cur;
	}
	// Near the top of it the edges of your sight go red.
	if (Fear > 0.6f)
	{
		const float A = (Fear - 0.6f) / 0.4f * 0.22f * (0.7f + 0.3f * FMath::Sin(FearPhase * 2.0f * PI));
		const float B = 140.0f * UIScale;
		DrawRect(FLinearColor(0.35f, 0.0f, 0.0f, A), 0, 0, Canvas->ClipX, B);
		DrawRect(FLinearColor(0.35f, 0.0f, 0.0f, A), 0, Canvas->ClipY - B, Canvas->ClipX, B);
		DrawRect(FLinearColor(0.35f, 0.0f, 0.0f, A), 0, B, B, Canvas->ClipY - 2 * B);
		DrawRect(FLinearColor(0.35f, 0.0f, 0.0f, A), Canvas->ClipX - B, B, B, Canvas->ClipY - 2 * B);
	}
}

void AKamraHUD::DrawStamina()
{
	const AKamraCharacter* Character = Cast<AKamraCharacter>(GetOwningPawn());
	if (!Character || Character->GetStamina01() >= 0.999f)
	{
		return;
	}
	// A thin, quiet line under the focus dot while out of breath.
	const float UIScale = Canvas->ClipY / 1080.0f;
	const float Width = 120.0f * UIScale * Character->GetStamina01();
	DrawRect(FLinearColor(TextColor.R, TextColor.G, TextColor.B, 0.25f), Canvas->ClipX * 0.5f - Width * 0.5f, Canvas->ClipY * 0.5f + 90.0f * UIScale, Width, 2.0f * UIScale);
}

void AKamraHUD::OpenPauseMenu()
{
	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	const bool bHasGameMode = Cast<AKamraGameMode>(UGameplayStatics::GetGameMode(this)) != nullptr;
	TWeakObjectPtr<AKamraHUD> WeakThis(this);

	FKamraMenuPage Page;
	Page.Title = LOCTEXT("Paused", "PAUSED");

	FKamraMenuItem Resume;
	Resume.Label = LOCTEXT("Resume", "Resume");
	Resume.OnConfirm = [WeakThis]()
	{
		if (WeakThis.IsValid()) { WeakThis->Menu.Close(); WeakThis->SyncOpenState(); }
	};
	Page.Items.Add(Resume);

	FKamraMenuItem Settings;
	Settings.Label = LOCTEXT("GuestServicesItem", "Guest Services");
	Settings.OnConfirm = [WeakThis, Profile]()
	{
		if (WeakThis.IsValid()) { WeakThis->Menu.Push(FKamraMenu::MakeSettingsPage(Profile, &WeakThis->Menu)); }
	};
	Page.Items.Add(Settings);

	FKamraMenuItem Carried;
	Carried.Label = LOCTEXT("CarriedItem", "What you carry");
	Carried.OnConfirm = [WeakThis]() { if (WeakThis.IsValid()) { WeakThis->OpenCarriedPage(); } };
	Page.Items.Add(Carried);

	FKamraMenuItem Notebook;
	Notebook.Label = LOCTEXT("NotebookItem", "Your notebook");
	Notebook.OnConfirm = [WeakThis]() { if (WeakThis.IsValid()) { KamraOpenNotebook(WeakThis.Get()); } };
	Page.Items.Add(Notebook);

	FKamraMenuItem Restart;
	Restart.Label = LOCTEXT("Restart", "Start the night again");
	Restart.OnConfirm = [WeakThis]()
	{
		if (!WeakThis.IsValid()) { return; }
		WeakThis->Menu.Close();
		WeakThis->SyncOpenState();
		if (AKamraGameMode* GM = Cast<AKamraGameMode>(UGameplayStatics::GetGameMode(WeakThis.Get()))) { GM->RestartExpedition(); }
	};
	Restart.IsVisible = [bHasGameMode]() { return bHasGameMode; };
	Page.Items.Add(Restart);

	FKamraMenuItem Title;
	Title.Label = LOCTEXT("ToTitle", "Return to the front desk");
	Title.OnConfirm = [WeakThis]()
	{
		if (!WeakThis.IsValid()) { return; }
		WeakThis->Menu.Close();
		WeakThis->SyncOpenState();
		if (AKamraGameMode* GM = Cast<AKamraGameMode>(UGameplayStatics::GetGameMode(WeakThis.Get()))) { GM->ReturnToTitle(); }
	};
	Title.IsVisible = [bHasGameMode]() { return bHasGameMode; };
	Page.Items.Add(Title);

	Menu.Close();
	Menu.Push(Page);
	SyncOpenState();
}

void AKamraHUD::OpenMenu(const FKamraMenuPage& Page)
{
	Menu.Close();
	Menu.Push(Page);
	SyncOpenState();
}

void AKamraHUD::CloseMenu()
{
	Menu.Close();
	SyncOpenState();
}

void AKamraHUD::PlayCutscene(const TArray<FKamraIntroPlate>& Plates, TFunction<void()> OnDone)
{
	if (Plates.Num() == 0)
	{
		if (OnDone) { OnDone(); }
		return;
	}
	Cutscene = NewObject<UKamraIntro>(this);
	CutsceneDone = MoveTemp(OnDone);
	Cutscene->StartPlates(GetOwningPlayerController(), Plates);
}

void AKamraHUD::HandlePauseInput()
{
	if (Cutscene && Cutscene->IsRunning())
	{
		Cutscene->Skip();
		return;
	}
	if (Menu.IsOpen())
	{
		HandleMenuInput(EKamraMenuInput::Back);
	}
	else if (FadeAlpha < 0.5f)
	{
		OpenPauseMenu();
	}
}

void AKamraHUD::OnMenuOpenChanged(bool bOpen)
{
	Super::OnMenuOpenChanged(bOpen);
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->SetPause(bOpen);
	}
}

void AKamraHUD::DrawFocusAndPrompt()
{
	const APawn* Pawn = GetOwningPawn();
	const UKamraInteractionComponent* Interaction = Pawn ? Pawn->FindComponentByClass<UKamraInteractionComponent>() : nullptr;
	const bool bFocused = Interaction && Interaction->GetFocusedActor() != nullptr;

	const float UIScale = Canvas->ClipY / 1080.0f;
	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;

	if (bShowFocusDot)
	{
		// A faint dot, brighter and larger when something can be used.
		const float Size = (bFocused ? 5.0f : 3.0f) * UIScale;
		const FLinearColor DotColor = bFocused ? AccentColor : FLinearColor(TextColor.R, TextColor.G, TextColor.B, 0.35f);
		DrawRect(DotColor, CX - Size * 0.5f, CY - Size * 0.5f, Size, Size);
	}

	if (!bFocused)
	{
		return;
	}

	UFont* HUDFont = GetHUDFont();
	if (!HUDFont)
	{
		return;
	}

	const FString Glyph = bUsingGamepad ? TEXT("X") : TEXT("E");
	const FString Prompt = Interaction->GetFocusedPrompt().ToString();
	const float Scale = 1.1f * UIScale * TextScale;

	float GlyphW = 0.0f, GlyphH = 0.0f, PromptW = 0.0f, PromptH = 0.0f;
	{ const FVector2D Sz = KamraType::Measure(Glyph, Scale); GlyphW = Sz.X; GlyphH = Sz.Y; }
	{ const FVector2D Sz = KamraType::Measure(Prompt, Scale); PromptW = Sz.X; PromptH = Sz.Y; }

	// A small key cap (outlined square with the key in it), then the action.
	const float Cap = FMath::Max(GlyphW, GlyphH * 0.8f) + 12.0f * UIScale;
	const float Gap = 12.0f * UIScale;
	const float TotalW = Cap + Gap + PromptW;
	const float X = CX - TotalW * 0.5f;
	const float Y = CY + 40.0f * UIScale;
	const float Line = FMath::Max(1.0f, 1.5f * UIScale);
	const FLinearColor CapColour = AccentColor * FLinearColor(1, 1, 1, 0.85f);
	const float CapY = Y + (PromptH - Cap) * 0.5f;
	DrawRect(FLinearColor(0, 0, 0, 0.35f), X, CapY, Cap, Cap);
	DrawRect(CapColour, X, CapY, Cap, Line);
	DrawRect(CapColour, X, CapY + Cap - Line, Cap, Line);
	DrawRect(CapColour, X, CapY, Line, Cap);
	DrawRect(CapColour, X + Cap - Line, CapY, Line, Cap);
	KamraType::Draw(Canvas, Glyph, X + (Cap - GlyphW) * 0.5f, CapY + (Cap - GlyphH) * 0.5f, AccentColor, Scale, KamraType::Bold, 0, false);
	DrawShadowedText(Prompt, X + Cap + Gap, Y, TextColor, Scale);
}

void AKamraHUD::DrawMessages()
{
	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	Messages.RemoveAll([Now](const FTimedMessage& M) { return M.ExpireTime <= Now; });

	UFont* HUDFont = GetHUDFont();
	if (!HUDFont || Messages.Num() == 0)
	{
		return;
	}

	const float UIScale = Canvas->ClipY / 1080.0f;
	const float Scale = 1.0f * UIScale * TextScale;
	const float MaxW = Canvas->ClipX * 0.7f;

	// Lay out every message (wrapped) first, so the block can sit above the bottom edge.
	struct FLine { FString Text; float Alpha; };
	TArray<FLine> Lines;
	for (const FTimedMessage& Message : Messages)
	{
		// Fade in quickly, hold, fade out over the last second.
		const double Remaining = Message.ExpireTime - Now;
		const double Elapsed = Message.Duration - Remaining;
		const float Alpha = static_cast<float>(FMath::Clamp(FMath::Min(Elapsed / 0.2, Remaining / 1.0), 0.0, 1.0));
		TArray<FString> Words;
		Message.Text.ToString().ParseIntoArrayWS(Words);
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			float TW = 0.0f, TH = 0.0f;
			{ const FVector2D Sz = KamraType::Measure(Try, Scale); TW = Sz.X; TH = Sz.Y; }
			if (TW > MaxW && !Line.IsEmpty()) { Lines.Add({ Line, Alpha }); Line = Word; }
			else { Line = Try; }
		}
		Lines.Add({ Line, Alpha });
	}
	float LineH = 0.0f, Dummy = 0.0f;
	{ const FVector2D Sz = KamraType::Measure(TEXT("Hg"), Scale); Dummy = Sz.X; LineH = Sz.Y; }
	float Y = FMath::Min(Canvas->ClipY * 0.74f, Canvas->ClipY - 40.0f * UIScale - Lines.Num() * (LineH + 6.0f * UIScale));
	for (const FLine& L : Lines)
	{
		float W = 0.0f, H = 0.0f;
		{ const FVector2D Sz = KamraType::Measure(L.Text, Scale); W = Sz.X; H = Sz.Y; }
		FLinearColor Color = TextColor;
		Color.A = L.Alpha;
		DrawShadowedText(L.Text, (Canvas->ClipX - W) * 0.5f, Y, Color, Scale);
		Y += LineH + 6.0f * UIScale;
	}
}

void AKamraHUD::DrawInventory()
{
	const APawn* Pawn = GetOwningPawn();
	const UKamraInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UKamraInventoryComponent>() : nullptr;
	UFont* HUDFont = GetHUDFont();
	if (!HUDFont)
	{
		return;
	}

	const float UIScale = Canvas->ClipY / 1080.0f;
	const float X = 80.0f * UIScale;
	float Y = 120.0f * UIScale;
	const float LineGap = 8.0f * UIScale;

	// Dim panel behind the list.
	DrawRect(FLinearColor(0.05f, 0.03f, 0.03f, 0.6f), X - 24.0f * UIScale, Y - 24.0f * UIScale, 520.0f * UIScale, Canvas->ClipY - 2.0f * (Y - 24.0f * UIScale));

	DrawShadowedText(LOCTEXT("InventoryTitle", "CARRIED").ToString(), X, Y, AccentColor, 1.3f * UIScale);
	Y += 48.0f * UIScale;

	// Fuses for the box are counted, not carried as items: list them too, so you can see how many you have.
	const int32 Fuses = AKamraPuzzle::IsPuzzleSolved(this, TEXT("Power")) ? 0 : AKamraFuse::FusesFound(this);
	if (Fuses > 0)
	{
		const FString FuseLine = FText::Format(LOCTEXT("InvFuses", "Ceramic fuses: {0} of 3  (for the fuse box, service corridor behind the ballroom)"), Fuses).ToString();
		DrawShadowedText(FuseLine, X, Y, AccentColor, 0.85f * UIScale);
		Y += KamraType::Measure(FuseLine, 0.85f * UIScale).Y + LineGap * 2.0f;
	}
	if (!Inventory || Inventory->GetItems().Num() == 0)
	{
		DrawShadowedText(LOCTEXT("InventoryEmpty", "Nothing.").ToString(), X, Y, TextColor, 1.0f * UIScale);
		return;
	}

	const AKamraCharacter* Holder = Cast<AKamraCharacter>(Pawn);
	const int32 Held = Holder ? Holder->GetHeldIndex() : INDEX_NONE;
	DrawShadowedText(LOCTEXT("InventoryHelp", "Mouse wheel  [ ]  or d-pad left / right: choose what to hold").ToString(), X, Y - 14.0f * UIScale,
		FLinearColor(TextColor.R, TextColor.G, TextColor.B, 0.55f), 0.7f * UIScale);
	Y += 18.0f * UIScale;
	for (int32 ItemIndex = 0; ItemIndex < Inventory->GetItems().Num(); ++ItemIndex)
	{
		const FKamraInventoryItem& Item = Inventory->GetItems()[ItemIndex];
		const bool bHeld = ItemIndex == Held;
		if (bHeld)
		{
			DrawRect(FLinearColor(AccentColor.R, AccentColor.G, AccentColor.B, 0.18f), X - 12.0f * UIScale, Y - 4.0f * UIScale, 480.0f * UIScale, 34.0f * UIScale);
		}
		FString Line = (bHeld ? TEXT("> ") : TEXT("   ")) + KamraHUDLocal::ItemName(Item);
		if (Item.Quantity > 1)
		{
			Line += FString::Printf(TEXT("  x%d"), Item.Quantity);
		}
		if (Item.bIsEvidence)
		{
			Line += TEXT("   (evidence)");
		}

		float W = 0.0f, H = 0.0f;
		{ const FVector2D Sz = KamraType::Measure(Line, UIScale); W = Sz.X; H = Sz.Y; }
		DrawShadowedText(Line, X, Y, bHeld ? AccentColor : TextColor, UIScale);
		Y += H + LineGap;

		if (bHeld && !Item.Description.IsEmpty())
		{
			const FString Desc = Item.Description.ToString();
			{ const FVector2D Sz = KamraType::Measure(Desc, 0.8f * UIScale); W = Sz.X; H = Sz.Y; }
			DrawShadowedText(Desc, X + 16.0f * UIScale, Y, FLinearColor(TextColor.R, TextColor.G, TextColor.B, 0.7f), 0.8f * UIScale);
			Y += H + LineGap * 2.0f;
		}
	}
}

TArray<FString> AKamraHUD::CarriedLines() const
{
	TArray<FString> Lines;
	const APawn* Pawn = GetOwningPawn();
	const UKamraInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UKamraInventoryComponent>() : nullptr;
	const AKamraCharacter* Holder = Cast<AKamraCharacter>(Pawn);
	const int32 Held = Holder ? Holder->GetHeldIndex() : INDEX_NONE;
	if (Inventory)
	{
		for (int32 Index = 0; Index < Inventory->GetItems().Num(); ++Index)
		{
			const FKamraInventoryItem& Item = Inventory->GetItems()[Index];
			FString Line = KamraHUDLocal::ItemName(Item);
			if (Item.Quantity > 1) { Line += FString::Printf(TEXT("  x%d"), Item.Quantity); }
			if (Item.bIsEvidence) { Line += TEXT("   (evidence)"); }
			if (Index == Held) { Line += TEXT("   - in your hand"); }
			if (!Item.Description.IsEmpty()) { Line += TEXT(": ") + Item.Description.ToString(); }
			Lines.Add(Line);
		}
	}
	const int32 Fuses = AKamraPuzzle::IsPuzzleSolved(this, TEXT("Power")) ? 0 : AKamraFuse::FusesFound(this);
	if (Fuses > 0)
	{
		Lines.Add(FText::Format(LOCTEXT("CarriedFuses", "Ceramic fuses: {0} of 3. They go in the fuse box in the service corridor, through the door at the far end of the ballroom."), Fuses).ToString());
	}
	return Lines;
}

void AKamraHUD::OpenCarriedPage()
{
	const TArray<FString> Lines = CarriedLines();
	FKamraMenuPage Page;
	Page.Title = LOCTEXT("CarriedTitle", "WHAT YOU CARRY");
	Page.Body = Lines.Num() > 0 ? FText::FromString(FString::Join(Lines, TEXT("\n"))) : LOCTEXT("CarriedNothing", "Your pockets are empty.");
	Page.Footer = LOCTEXT("CarriedFoot", "In the hotel: Tab or d-pad up shows this, and the wheel, [ ] or the bumpers choose what to hold.");
	TWeakObjectPtr<AKamraHUD> WeakThis(this);
	FKamraMenuItem Back;
	Back.Label = LOCTEXT("CarriedBack", "Back");
	Back.OnConfirm = [WeakThis]() { if (WeakThis.IsValid()) { WeakThis->Menu.Pop(); } };
	Page.Items.Add(Back);
	Menu.Push(Page);
	SyncOpenState();
}

void AKamraHUD::ShowControlsHint(float Seconds)
{
	ControlsHintStart = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	ControlsHintSeconds = Seconds;
}

void AKamraHUD::DrawControlsHint()
{
	if (ControlsHintStart < 0.0 || !GetWorld())
	{
		return;
	}
	const float T = static_cast<float>(GetWorld()->GetRealTimeSeconds() - ControlsHintStart);
	if (T > ControlsHintSeconds + 1.5f)
	{
		ControlsHintStart = -1.0;
		return;
	}
	// In for a second, out over the last second and a half.
	const float A = FMath::Clamp(T / 1.0f, 0.0f, 1.0f) * FMath::Clamp((ControlsHintSeconds + 1.5f - T) / 1.5f, 0.0f, 1.0f);
	struct FRow { const TCHAR* Keys; FText What; };
	const FRow Rows[] = {
		{ bUsingGamepad ? TEXT("X") : TEXT("E"), LOCTEXT("HintUse", "use, open, read, take") },
		{ bUsingGamepad ? TEXT("D-pad down") : TEXT("F"), LOCTEXT("HintTorch", "torch") },
		{ bUsingGamepad ? TEXT("D-pad up") : TEXT("Tab"), LOCTEXT("HintInv", "what you carry") },
		{ bUsingGamepad ? TEXT("L3") : TEXT("Shift"), LOCTEXT("HintRun", "run") },
		{ bUsingGamepad ? TEXT("R3") : TEXT("C"), LOCTEXT("HintCrouch", "crouch") },
		{ bUsingGamepad ? TEXT("RT") : TEXT("Q"), LOCTEXT("HintThrow", "throw") },
		{ bUsingGamepad ? TEXT("Menu") : TEXT("Esc"), LOCTEXT("HintPause", "pause, notebook, controls") },
	};
	const float UIScale = Canvas->ClipY / 1080.0f;
	const float Scale = 0.62f * UIScale * TextScale;
	const float LineH = 30.0f * UIScale * TextScale * 0.62f + 8.0f * UIScale;
	const float X = 48.0f * UIScale;
	const float KeysW = 150.0f * UIScale * TextScale * 0.62f;
	const float H = LineH * (UE_ARRAY_COUNT(Rows) + 1) + 24.0f * UIScale;
	const float Y = Canvas->ClipY * 0.5f - H * 0.5f;
	DrawRect(FLinearColor(0.02f, 0.015f, 0.015f, 0.6f * A), X - 20.0f * UIScale, Y - 14.0f * UIScale, KeysW + 420.0f * UIScale * TextScale * 0.62f, H);
	DrawShadowedText(LOCTEXT("HintTitle", "CONTROLS").ToString(), X, Y, FLinearColor(AccentColor.R, AccentColor.G, AccentColor.B, A), Scale);
	float RowY = Y + LineH;
	for (const FRow& Row : Rows)
	{
		DrawShadowedText(Row.Keys, X, RowY, FLinearColor(AccentColor.R, AccentColor.G, AccentColor.B, A), Scale);
		DrawShadowedText(Row.What.ToString(), X + KeysW, RowY, FLinearColor(TextColor.R, TextColor.G, TextColor.B, 0.85f * A), Scale);
		RowY += LineH;
	}
}

#undef LOCTEXT_NAMESPACE
