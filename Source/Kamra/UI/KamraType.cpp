// KAMRA — typography (see the header).

#include "UI/KamraType.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"

namespace KamraType
{
	UFont* Face()
	{
		static TWeakObjectPtr<UFont> Cached;
		if (!Cached.IsValid())
		{
			UFont* Roboto = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
			Cached = Roboto ? Roboto : (GEngine ? GEngine->GetMediumFont() : nullptr);
		}
		return Cached.Get();
	}

	FSlateFontInfo Font(float Scale, FName Typeface, int32 Tracking)
	{
		UFont* F = Face();
		const float Base = F ? static_cast<float>(F->LegacyFontSize) : 24.0f;
		FSlateFontInfo Info(F, FMath::Max(6, FMath::RoundToInt(Base * Scale)), Typeface);
		Info.LetterSpacing = Tracking;
		return Info;
	}

	/** Extra pixels between letters for Tracking (1/1000 em). The canvas ignores LetterSpacing, so we space by hand. */
	static float TrackPixels(const FSlateFontInfo& Info, int32 Tracking)
	{
		return Tracking * Info.Size * (96.0f / 72.0f) / 1000.0f;
	}

	static FVector2D MeasurePlain(const FString& Text, const FSlateFontInfo& Info)
	{
		if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
		{
			return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Info);
		}
		const float Size = Info.Size * 1.33f;
		return FVector2D(Text.Len() * Size * 0.5f, Size * 1.2f);
	}

	FVector2D Measure(const FString& Text, float Scale, FName Typeface, int32 Tracking)
	{
		if (Text.IsEmpty())
		{
			return FVector2D::ZeroVector;
		}
		FSlateFontInfo Info = Font(Scale, Typeface, 0);
		FVector2D Size = MeasurePlain(Text, Info);
		if (Tracking != 0 && Text.Len() > 1)
		{
			Size.X += TrackPixels(Info, Tracking) * (Text.Len() - 1);
		}
		return Size;
	}

	static void DrawRun(UCanvas* Canvas, const FString& Text, float X, float Y, const FSlateFontInfo& Info, const FLinearColor& Color, int32 Tracking)
	{
		if (Tracking == 0)
		{
			FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), Info, Color);
			Canvas->DrawItem(Item);
			return;
		}
		const float Gap = TrackPixels(Info, Tracking);
		float At = X;
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			const FString Ch = Text.Mid(I, 1);
			FCanvasTextItem Item(FVector2D(At, Y), FText::FromString(Ch), Info, Color);
			Canvas->DrawItem(Item);
			At += MeasurePlain(Ch, Info).X + Gap;
		}
	}

	FVector2D Draw(UCanvas* Canvas, const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, FName Typeface, int32 Tracking, bool bShadow)
	{
		if (!Canvas || Text.IsEmpty() || Color.A <= 0.0f)
		{
			return FVector2D::ZeroVector;
		}
		const FSlateFontInfo Info = Font(Scale, Typeface, 0);
		if (bShadow)
		{
			// A soft shadow: two dim offsets read as depth rather than a hard outline.
			const float O = FMath::Max(1.0f, Info.Size / 16.0f);
			DrawRun(Canvas, Text, X + O * 1.6f, Y + O * 1.6f, Info, FLinearColor(0, 0, 0, 0.35f * Color.A), Tracking);
			DrawRun(Canvas, Text, X + O * 0.8f, Y + O * 0.8f, Info, FLinearColor(0, 0, 0, 0.55f * Color.A), Tracking);
		}
		DrawRun(Canvas, Text, X, Y, Info, Color, Tracking);
		return Measure(Text, Scale, Typeface, Tracking);
	}

	FVector2D DrawCentred(UCanvas* Canvas, const FString& Text, float CentreX, float Y, const FLinearColor& Color, float Scale, FName Typeface, int32 Tracking, bool bShadow)
	{
		const FVector2D Size = Measure(Text, Scale, Typeface, Tracking);
		Draw(Canvas, Text, CentreX - Size.X * 0.5f, Y, Color, Scale, Typeface, Tracking, bShadow);
		return Size;
	}
}
