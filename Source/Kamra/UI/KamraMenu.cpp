// KAMRA — tiny canvas menu model shared by the pause menu and the title screen (keyboard + controller).

#include "UI/KamraMenu.h"

#include "UI/KamraType.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "Save/KamraProfile.h"
#include "UI/KamraMenuInputComponent.h"

#define LOCTEXT_NAMESPACE "Kamra"

// ------------------------------------------------------------------ Model

void FKamraMenu::Push(FKamraMenuPage Page)
{
	Page.Selected = FMath::Clamp(Page.Selected, 0, FMath::Max(0, Page.Items.Num() - 1));
	if (Page.Items.IsValidIndex(Page.Selected) && !Page.Items[Page.Selected].Visible())
	{
		MoveSelection(Page, 1);
	}
	Stack.Add(MoveTemp(Page));
}

void FKamraMenu::Pop()
{
	if (Stack.Num() > 0)
	{
		Stack.Pop();
	}
}

void FKamraMenu::MoveSelection(FKamraMenuPage& Page, int32 Direction)
{
	const int32 Count = Page.Items.Num();
	if (Count == 0)
	{
		return;
	}
	int32 Index = Page.Selected;
	for (int32 Step = 0; Step < Count; ++Step)
	{
		Index = (Index + Direction + Count) % Count;
		if (Page.Items[Index].Visible())
		{
			Page.Selected = Index;
			return;
		}
	}
}

bool FKamraMenu::HandleInput(EKamraMenuInput Input)
{
	FKamraMenuPage* Page = Top();
	if (!Page)
	{
		return false;
	}
	FKamraMenuItem* Item = Page->Items.IsValidIndex(Page->Selected) ? &Page->Items[Page->Selected] : nullptr;
	switch (Input)
	{
	case EKamraMenuInput::Up:
		MoveSelection(*Page, -1);
		return true;
	case EKamraMenuInput::Down:
		MoveSelection(*Page, 1);
		return true;
	case EKamraMenuInput::Left:
	case EKamraMenuInput::Right:
		if (Item && Item->OnAdjust)
		{
			Item->OnAdjust(Input == EKamraMenuInput::Left ? -1 : 1);
		}
		return true;
	case EKamraMenuInput::Confirm:
		if (Item && Item->OnConfirm)
		{
			// The callback may change the stack; copy it first.
			const TFunction<void()> Callback = Item->OnConfirm;
			Callback();
		}
		else if (Item && Item->OnAdjust)
		{
			Item->OnAdjust(1);
		}
		return true;
	case EKamraMenuInput::Back:
		if (Page->OnBack)
		{
			const TFunction<void()> Callback = Page->OnBack;
			Callback();
		}
		else if (Stack.Num() > 1 || Page->bRootCanClose)
		{
			Pop();
		}
		return true;
	}
	return false;
}

FKamraMenuPage FKamraMenu::MakeControlsPage(FKamraMenu* Owner)
{
	FKamraMenuPage Page;
	Page.Title = LOCTEXT("ControlsTitle", "CONTROLS");
	Page.Footer = LOCTEXT("ControlsFooter", "Keyboard and mouse  /  controller.   Back to return.");
	struct FRow { FText Action; const TCHAR* Keys; };
	const FRow Rows[] = {
		{ LOCTEXT("CMove", "Walk"), TEXT("W A S D  /  left stick") },
		{ LOCTEXT("CLook", "Look"), TEXT("Mouse  /  right stick") },
		{ LOCTEXT("CUse", "Use / read / take"), TEXT("E  /  X") },
		{ LOCTEXT("CTorch", "Torch on / off"), TEXT("F  /  d-pad down") },
		{ LOCTEXT("CRun", "Run"), TEXT("Shift  /  click left stick") },
		{ LOCTEXT("CCrouch", "Crouch"), TEXT("C or Ctrl  /  click right stick") },
		{ LOCTEXT("CJump", "Jump"), TEXT("Space  /  A") },
		{ LOCTEXT("CInv", "Inventory"), TEXT("Tab  /  d-pad up") },
		{ LOCTEXT("CHold", "Choose what to hold"), TEXT("Wheel or [ ]  /  bumpers") },
		{ LOCTEXT("CEmpty", "Empty your hands"), TEXT("H  /  Y") },
		{ LOCTEXT("CThrow", "Throw a bottle"), TEXT("Q  /  right trigger") },
		{ LOCTEXT("CPause", "Pause / notebook"), TEXT("Esc or P  /  Menu") },
		{ LOCTEXT("CSkip", "Skip a cutscene"), TEXT("Hold E or Esc  /  hold A") },
	};
	for (const FRow& Row : Rows)
	{
		FKamraMenuItem Item;
		Item.Label = Row.Action;
		const FText Keys = FText::FromString(Row.Keys);
		Item.Value = [Keys]() { return Keys; };
		Page.Items.Add(Item);
	}
	if (Owner)
	{
		FKamraMenuItem Back;
		Back.Label = LOCTEXT("ControlsBack", "Back");
		Back.OnConfirm = [Owner]() { Owner->Pop(); };
		Page.Items.Add(Back);
	}
	return Page;
}

FKamraMenuPage FKamraMenu::MakeSettingsPage(UKamraProfileSubsystem* Profile, FKamraMenu* Owner)
{
	FKamraMenuPage Page;
	Page.Title = LOCTEXT("GuestServices", "GUEST SERVICES");
	Page.Footer = LOCTEXT("SettingsFooter", "Left / right to adjust.   Back to return.");
	if (Owner)
	{
		FKamraMenuItem Controls;
		Controls.Label = LOCTEXT("ControlsItem", "Controls");
		Controls.OnConfirm = [Owner]() { Owner->Push(MakeControlsPage(Owner)); };
		Page.Items.Add(Controls);
	}
	if (!Profile)
	{
		return Page;
	}
	TWeakObjectPtr<UKamraProfileSubsystem> Weak(Profile);
	auto Edit = [Weak](TFunction<void(FKamraSettings&)> Change)
	{
		if (UKamraProfileSubsystem* P = Weak.Get())
		{
			Change(P->EditSettings());
			P->ApplySettings();
			P->Save();
		}
	};
	auto Percent = [](float Value) { return FText::AsPercent(Value); };
	auto OnOff = [](bool bValue) { return bValue ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off"); };

	FKamraMenuItem Brightness;
	Brightness.Label = LOCTEXT("Brightness", "Brightness");
	Brightness.Value = [Weak, Percent]() { return Weak.IsValid() ? Percent(Weak->GetSettings().Brightness) : FText::GetEmpty(); };
	Brightness.OnAdjust = [Edit](int32 Dir) { Edit([Dir](FKamraSettings& S) { S.Brightness = FMath::Clamp(S.Brightness + 0.05f * Dir, 0.6f, 1.4f); }); };
	Page.Items.Add(Brightness);

	FKamraMenuItem Look;
	Look.Label = LOCTEXT("LookSensitivity", "Look sensitivity");
	Look.Value = [Weak, Percent]() { return Weak.IsValid() ? Percent(Weak->GetSettings().LookSensitivity) : FText::GetEmpty(); };
	Look.OnAdjust = [Edit](int32 Dir) { Edit([Dir](FKamraSettings& S) { S.LookSensitivity = FMath::Clamp(S.LookSensitivity + 0.1f * Dir, 0.2f, 3.0f); }); };
	Page.Items.Add(Look);

	FKamraMenuItem Invert;
	Invert.Label = LOCTEXT("InvertY", "Invert look");
	Invert.Value = [Weak, OnOff]() { return Weak.IsValid() ? OnOff(Weak->GetSettings().bInvertY) : FText::GetEmpty(); };
	Invert.OnAdjust = [Edit](int32) { Edit([](FKamraSettings& S) { S.bInvertY = !S.bInvertY; }); };
	Page.Items.Add(Invert);

	FKamraMenuItem Motion;
	Motion.Label = LOCTEXT("ReduceMotion", "Reduce motion");
	Motion.Value = [Weak, OnOff]() { return Weak.IsValid() ? OnOff(Weak->GetSettings().bReduceMotion) : FText::GetEmpty(); };
	Motion.OnAdjust = [Edit](int32) { Edit([](FKamraSettings& S) { S.bReduceMotion = !S.bReduceMotion; }); };
	Page.Items.Add(Motion);

	FKamraMenuItem Captions;
	Captions.Label = LOCTEXT("Captions", "Sound captions");
	Captions.Value = [Weak, OnOff]() { return Weak.IsValid() ? OnOff(Weak->GetSettings().bSoundCaptions) : FText::GetEmpty(); };
	Captions.OnAdjust = [Edit](int32) { Edit([](FKamraSettings& S) { S.bSoundCaptions = !S.bSoundCaptions; }); };
	Page.Items.Add(Captions);

	FKamraMenuItem Volume;
	Volume.Label = LOCTEXT("Volume", "Volume");
	Volume.Value = [Weak, Percent]() { return Weak.IsValid() ? Percent(Weak->GetSettings().MasterVolume) : FText::GetEmpty(); };
	Volume.OnAdjust = [Edit](int32 Dir) { Edit([Dir](FKamraSettings& S) { S.MasterVolume = FMath::Clamp(S.MasterVolume + 0.1f * Dir, 0.0f, 1.0f); }); };
	Page.Items.Add(Volume);

	return Page;
}

// ------------------------------------------------------------------ HUD

void AKamraMenuHUD::EnsureFonts()
{
	if (!MenuFont && GEngine)
	{
		MenuFont = GEngine->GetMediumFont();
		MenuTitleFont = GEngine->GetLargeFont();
	}
}

bool AKamraMenuHUD::HandleMenuInput(EKamraMenuInput Input)
{
	const bool bUsed = Menu.HandleInput(Input);
	SyncOpenState();
	return bUsed;
}

void AKamraMenuHUD::HandlePauseInput()
{
	if (Menu.IsOpen())
	{
		HandleMenuInput(EKamraMenuInput::Back);
	}
}

void AKamraMenuHUD::SyncOpenState()
{
	const bool bOpen = Menu.IsOpen();
	if (bOpen != bWasOpen)
	{
		bWasOpen = bOpen;
		OnMenuOpenChanged(bOpen);
	}
}

void AKamraMenuHUD::OnMenuOpenChanged(bool bOpen)
{
	if (APlayerController* PC = GetOwningPlayerController())
	{
		if (UKamraMenuInputComponent* Input = PC->FindComponentByClass<UKamraMenuInputComponent>())
		{
			Input->SetMenuMode(bOpen);
		}
	}
}

namespace
{
	/** Greedy word wrap of Text to MaxWidth pixels (respects explicit newlines). */
	TArray<FString> WrapText(const FText& Text, float MaxWidth, float Scale, FName Face)
	{
		TArray<FString> Out;
		if (Text.IsEmpty())
		{
			return Out;
		}
		TArray<FString> Paragraphs;
		Text.ToString().ParseIntoArray(Paragraphs, TEXT("\n"), false);
		for (const FString& Paragraph : Paragraphs)
		{
			TArray<FString> Words;
			Paragraph.ParseIntoArrayWS(Words);
			FString Line;
			for (const FString& Word : Words)
			{
				const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
				if (KamraType::Measure(Try, Scale, Face).X > MaxWidth && !Line.IsEmpty())
				{
					Out.Add(Line);
					Line = Word;
				}
				else
				{
					Line = Try;
				}
			}
			Out.Add(Line); // empty paragraphs keep their blank line
		}
		return Out;
	}

	void Box(UCanvas* Canvas, float X, float Y, float W, float H, const FLinearColor& C)
	{
		FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), C);
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
	}
}

void AKamraMenuHUD::DrawMenuPanel(float X, float Y, float Width, const FLinearColor& Paper, const FLinearColor& Ink, const FLinearColor& Accent, bool bCardStyle)
{
	FKamraMenuPage* Page = Menu.Top();
	if (!Page || !Canvas)
	{
		return;
	}
	const float Scale = FMath::Max(0.75f, Canvas->ClipY / 1080.0f) * MenuTextScale;
	const float LineH = 38.0f * Scale;
	const float Pad = 34.0f * Scale;

	int32 VisibleCount = 0;
	for (const FKamraMenuItem& Item : Page->Items)
	{
		VisibleCount += Item.Visible() ? 1 : 0;
	}
	const float TextWidth = Width - Pad * 2.0f;
	const float BodyScale = Scale * 0.82f;
	const float BodyLH = 29.0f * Scale;
	const float FootScale = Scale * 0.85f;
	const float FootLH = 24.0f * Scale;
	const TArray<FString> BodyLines = WrapText(Page->Body, TextWidth, BodyScale, KamraType::Regular);
	const TArray<FString> FootLines = WrapText(Page->Footer, TextWidth, FootScale, KamraType::Light);
	const float HeaderH = 78.0f * Scale;
	const float BodyH = BodyLines.Num() > 0 ? BodyLines.Num() * BodyLH + 22.0f * Scale : 0.0f;
	const float FootH = FootLines.Num() > 0 ? 18.0f * Scale + FootLines.Num() * FootLH : 0.0f;
	// Long lists (the notebook) scroll: show as many rows as fit on screen, kept around the selection.
	TArray<int32> Rows;
	int32 SelectedRow = 0;
	for (int32 Index = 0; Index < Page->Items.Num(); ++Index)
	{
		if (!Page->Items[Index].Visible()) { continue; }
		if (Index == Page->Selected) { SelectedRow = Rows.Num(); }
		Rows.Add(Index);
	}
	const float Room = Canvas->ClipY - Y - 30.0f * Scale - (HeaderH + BodyH + 26.0f * Scale + FootH);
	const int32 MaxRows = FMath::Max(3, FMath::FloorToInt(Room / LineH));
	int32 FirstRow = 0;
	int32 ShownRows = Rows.Num();
	if (Rows.Num() > MaxRows)
	{
		ShownRows = MaxRows;
		FirstRow = FMath::Clamp(SelectedRow - MaxRows / 2, 0, Rows.Num() - MaxRows);
	}
	const float Height = HeaderH + BodyH + ShownRows * LineH + 26.0f * Scale + FootH;

	// The sheet: dark and quiet, a thin accent rule along the top, fading out to the right so it never looks like a box.
	// One smooth sheet (translucent bands showed seams at their edges).
	Box(Canvas, X, Y, Width, Height, Paper);
	Box(Canvas, X, Y, Width, FMath::Max(1.0f, 1.5f * Scale), Accent * FLinearColor(1, 1, 1, 0.8f));

	// Title: light, widely spaced capitals.
	KamraType::Draw(Canvas, Page->Title.ToString().ToUpper(), X + Pad, Y + 26.0f * Scale, Accent, Scale * 0.95f, KamraType::Regular, 220, false);

	float LineY = Y + HeaderH;
	for (const FString& BodyLine : BodyLines)
	{
		KamraType::Draw(Canvas, BodyLine, X + Pad, LineY, Ink * FLinearColor(1, 1, 1, 0.9f), BodyScale, KamraType::Regular, 0, false);
		LineY += BodyLH;
	}
	LineY += BodyLines.Num() > 0 ? 22.0f * Scale : 0.0f;
	if (bCardStyle)
	{
		Box(Canvas, X + Pad, LineY - 8.0f * Scale, Width - Pad * 2.0f, 1.0f, Ink * FLinearColor(1, 1, 1, 0.2f));
	}
	for (int32 Row = FirstRow; Row < FirstRow + ShownRows; ++Row)
	{
		const int32 Index = Rows[Row];
		const FKamraMenuItem& Item = Page->Items[Index];
		const bool bSelected = Index == Page->Selected;
		// More above / more below: a quiet note at the right of the first / last row shown.
		const bool bMoreAbove = Row == FirstRow && FirstRow > 0;
		const bool bMoreBelow = Row == FirstRow + ShownRows - 1 && FirstRow + ShownRows < Rows.Num();
		if (bMoreAbove || bMoreBelow)
		{
			const FString More = bMoreAbove ? FString::Printf(TEXT("%d more above"), FirstRow) : FString::Printf(TEXT("%d more below"), Rows.Num() - FirstRow - ShownRows);
			const float MW = KamraType::Measure(More, Scale * 0.7f, KamraType::Light).X;
			KamraType::Draw(Canvas, More, X + Width - Pad - MW, LineY + 6.0f * Scale, Ink * FLinearColor(1, 1, 1, 0.45f), Scale * 0.7f, KamraType::Light, 0, false);
		}
		const float TextX = X + Pad + 18.0f * Scale;
		if (bSelected)
		{
			// The selection: a soft highlight band and a short accent bar at its left edge.
			Box(Canvas, X + 8.0f * Scale, LineY - 5.0f * Scale, Width - 16.0f * Scale, LineH - 4.0f * Scale, Accent * FLinearColor(1, 1, 1, 0.12f));
			Box(Canvas, X + Pad - 2.0f * Scale, LineY - 1.0f * Scale, 3.0f * Scale, LineH - 12.0f * Scale, Accent);
		}
		if (bCardStyle)
		{
			// A printed tick box, filled for the line you are on.
			const float Sq = 12.0f * Scale;
			const float SqX = TextX - 2.0f * Scale, SqY = LineY + 8.0f * Scale;
			Box(Canvas, SqX, SqY, Sq, 1.0f, Ink * FLinearColor(1, 1, 1, 0.6f));
			Box(Canvas, SqX, SqY + Sq, Sq, 1.0f, Ink * FLinearColor(1, 1, 1, 0.6f));
			Box(Canvas, SqX, SqY, 1.0f, Sq, Ink * FLinearColor(1, 1, 1, 0.6f));
			Box(Canvas, SqX + Sq, SqY, 1.0f, Sq + 1.0f, Ink * FLinearColor(1, 1, 1, 0.6f));
			if (bSelected) { Box(Canvas, SqX + 3.0f * Scale, SqY + 3.0f * Scale, Sq - 5.0f * Scale, Sq - 5.0f * Scale, Accent); }
		}
		const float LabelX = TextX + (bCardStyle ? 22.0f * Scale : 0.0f);
		const FLinearColor Colour = bSelected ? Ink : Ink * FLinearColor(1, 1, 1, 0.58f);
		KamraType::Draw(Canvas, Item.Label.ToString(), LabelX, LineY, Colour, Scale, bSelected ? KamraType::Regular : KamraType::Light, 30, false);
		if (Item.Value)
		{
			// Settings values sit right-aligned, in the accent colour when selected.
			const FString Value = Item.Value().ToString();
			const float VW = KamraType::Measure(Value, Scale * 0.9f, KamraType::Regular).X;
			KamraType::Draw(Canvas, Value, X + Width - Pad - VW, LineY + 2.0f * Scale, bSelected ? Accent : Colour, Scale * 0.9f, KamraType::Regular, 0, false);
		}
		LineY += LineH;
	}
	LineY += 18.0f * Scale;
	if (FootLines.Num() > 0)
	{
		Box(Canvas, X + Pad, LineY - 6.0f * Scale, 60.0f * Scale, 1.0f, Ink * FLinearColor(1, 1, 1, 0.35f));
	}
	for (const FString& FootLine : FootLines)
	{
		KamraType::Draw(Canvas, FootLine, X + Pad, LineY + 4.0f * Scale, Ink * FLinearColor(1, 1, 1, 0.55f), FootScale, KamraType::Light, 40, false);
		LineY += FootLH;
	}
}

#undef LOCTEXT_NAMESPACE
