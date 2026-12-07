// KAMRA — the guest tower: four real storeys over the north wing, and the Memory Walk (the hedge maze) on the grounds.
#pragma once

#include "CoreMinimal.h"

struct FKamraRuntimeBuilder;

namespace KamraTower
{
	/** Storey height (floor to floor), the same as the service stairs' rise. */
	constexpr float StoreyH = 360.0f;
	/** Room height inside (floor to ceiling). */
	constexpr float RoomH = 300.0f;
}

/**
 * Makes the hotel's floors make sense. The slice and the wings build the third-floor guest corridor (rooms 310-332)
 * at ground level; this lifts all of it (actors, the creature's waypoints, every stored position) to the third storey,
 * then builds the storeys under it - the ground floor (lift hall, chapel, barber, playroom, staff rooms, the pool...)
 * and guest floors 1 and 2 (rooms 101-128, 201-228) - with corridors, doors, furniture, hiding places, the tower lift
 * (one shaft, a car on every floor) and stair doors onto the service stairs. Outside: stone walls with real windows you
 * can see through, both ways, and a roof. Call once the hotel is built and before the grounds.
 * Returns the tower's footprint (the grounds build no shell there).
 */
KAMRA_API TArray<FBox2D> KamraBuildTower(const FKamraRuntimeBuilder& B);

/** The Memory Walk: a hedge maze through the north gate (its own layout, generated), with the little door at its heart. */
KAMRA_API void KamraBuildHedgeMaze(const FKamraRuntimeBuilder& B);
