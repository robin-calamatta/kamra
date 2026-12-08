// KAMRA — typography for everything drawn on the canvas (HUD, menus, title).
//
// Canvas text with a runtime font is rasterised at the font's base size and then stretched by the draw scale, which
// blurs anything drawn larger than about 24 px. These helpers ask the font cache for the real pixel size instead, so
// text is crisp at every size, and they give one consistent voice: Roboto (engine, Apache 2.0) Light / Regular / Bold,
// with letter-spacing for small capitals.

#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

class UCanvas;
class UFont;

namespace KamraType
{
	/** Typefaces of the engine's Roboto composite font. */
	inline const FName Light(TEXT("Light"));
	inline const FName Regular(TEXT("Regular"));
	inline const FName Bold(TEXT("Bold"));
	inline const FName Italic(TEXT("Italic"));

	/** The UI font (engine Roboto). */
	KAMRA_API UFont* Face();

	/** A font at Scale times the font's base size (the same metric the canvas used before, so layouts keep their size).
	 *  Tracking is extra letter spacing in 1/1000 em (e.g. 200 for spaced capitals). */
	KAMRA_API FSlateFontInfo Font(float Scale, FName Typeface = Regular, int32 Tracking = 0);

	/** Size of Text in pixels. */
	KAMRA_API FVector2D Measure(const FString& Text, float Scale, FName Typeface = Regular, int32 Tracking = 0);

	/** Draws Text crisp at (X, Y), with a soft drop shadow unless bShadow is false. Returns its size. */
	KAMRA_API FVector2D Draw(UCanvas* Canvas, const FString& Text, float X, float Y, const FLinearColor& Color, float Scale,
		FName Typeface = Regular, int32 Tracking = 0, bool bShadow = true);

	/** Draws Text centred on CentreX. Returns its size. */
	KAMRA_API FVector2D DrawCentred(UCanvas* Canvas, const FString& Text, float CentreX, float Y, const FLinearColor& Color, float Scale,
		FName Typeface = Regular, int32 Tracking = 0, bool bShadow = true);
}
