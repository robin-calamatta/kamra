// KAMRA — direction: what to do next, worked out from the real game state (not the story's night note).
//
// The HUD shows it under the night's note, with a floor hint ("two floors up"), and a faint marker towards it when
// the step is new or the player has stopped getting closer for a while. Guest-room nightmares keep their own line.

#pragma once

#include "CoreMinimal.h"

struct KAMRA_API FKamraGuideStep
{
	/** Stable id: a change means a new step (the HUD shows the marker again). */
	FName Id;
	FText Text;
	bool bHasTarget = false;
	FVector Target = FVector::ZeroVector;
	/** Finding it is the point (expedition evidence): the marker only appears once the player has been lost a while. */
	bool bSearch = false;
};

struct KAMRA_API FKamraGuide
{
	/** The next thing to do. Empty Text: nothing to add (a guest-room nightmare draws its own objective). */
	static FKamraGuideStep Next(const UObject* WorldContext);

	/** "upstairs", "two floors down"... from a height difference in cm (one storey is 360 cm). Empty on the same floor. */
	static FText FloorHint(float DeltaZ);
};
