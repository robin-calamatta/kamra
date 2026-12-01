// KAMRA — minimal canvas HUD: focus dot, interaction prompt, messages, inventory list.

#include "UI/KamraHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/KamraInteractionComponent.h"
#include "Inventory/KamraInventoryComponent.h"

#define LOCTEXT_NAMESPACE "Kamra"

AKamraHUD::AKamraHUD()
{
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
	const float Alpha = Color.A;
	DrawText(Text, FLinearColor(0.0f, 0.0f, 0.0f, 0.75f * Alpha), X + 1.5f, Y + 1.5f, HUDFont, Scale);
	DrawText(Text, Color, X, Y, HUDFont, Scale);
}

void AKamraHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	DrawFocusAndPrompt();
	DrawMessages();
	if (bInventoryOpen)
	{
		DrawInventory();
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

	const FString Glyph = bUsingGamepad ? TEXT("[X]") : TEXT("[E]");
	const FString Prompt = Interaction->GetFocusedPrompt().ToString();
	const float Scale = 1.1f * UIScale;

	float GlyphW = 0.0f, GlyphH = 0.0f, PromptW = 0.0f, PromptH = 0.0f;
	GetTextSize(Glyph, GlyphW, GlyphH, HUDFont, Scale);
	GetTextSize(Prompt, PromptW, PromptH, HUDFont, Scale);

	const float Gap = 10.0f * UIScale;
	const float TotalW = GlyphW + Gap + PromptW;
	const float X = CX - TotalW * 0.5f;
	const float Y = CY + 40.0f * UIScale;

	DrawShadowedText(Glyph, X, Y, AccentColor, Scale);
	DrawShadowedText(Prompt, X + GlyphW + Gap, Y, TextColor, Scale);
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
	const float Scale = 1.0f * UIScale;
	float Y = Canvas->ClipY * 0.78f;

	for (const FTimedMessage& Message : Messages)
	{
		// Fade in quickly, hold, fade out over the last second.
		const double Remaining = Message.ExpireTime - Now;
		const double Elapsed = Message.Duration - Remaining;
		const float Alpha = static_cast<float>(FMath::Clamp(FMath::Min(Elapsed / 0.2, Remaining / 1.0), 0.0, 1.0));

		const FString Text = Message.Text.ToString();
		float W = 0.0f, H = 0.0f;
		GetTextSize(Text, W, H, HUDFont, Scale);

		FLinearColor Color = TextColor;
		Color.A = Alpha;
		DrawShadowedText(Text, (Canvas->ClipX - W) * 0.5f, Y, Color, Scale);
		Y += H + 6.0f * UIScale;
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

	if (!Inventory || Inventory->GetItems().Num() == 0)
	{
		DrawShadowedText(LOCTEXT("InventoryEmpty", "Nothing.").ToString(), X, Y, TextColor, 1.0f * UIScale);
		return;
	}

	for (const FKamraInventoryItem& Item : Inventory->GetItems())
	{
		FString Line = Item.DisplayName.ToString();
		if (Item.Quantity > 1)
		{
			Line += FString::Printf(TEXT("  x%d"), Item.Quantity);
		}
		if (Item.bIsEvidence)
		{
			Line += TEXT("   (evidence)");
		}

		float W = 0.0f, H = 0.0f;
		GetTextSize(Line, W, H, HUDFont, UIScale);
		DrawShadowedText(Line, X, Y, TextColor, UIScale);
		Y += H + LineGap;

		if (!Item.Description.IsEmpty())
		{
			const FString Desc = Item.Description.ToString();
			GetTextSize(Desc, W, H, HUDFont, 0.8f * UIScale);
			DrawShadowedText(Desc, X + 16.0f * UIScale, Y, FLinearColor(TextColor.R, TextColor.G, TextColor.B, 0.7f), 0.8f * UIScale);
			Y += H + LineGap * 2.0f;
		}
	}
}

#undef LOCTEXT_NAMESPACE
