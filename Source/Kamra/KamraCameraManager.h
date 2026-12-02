// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "KamraCameraManager.generated.h"

/**
 *  First person camera manager.
 *  Limits min/max look pitch, and draws the Fracture: the picture slowly comes apart as the story deepens.
 */
UCLASS()
class AKamraCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

public:

	/** Constructor */
	AKamraCameraManager();

	/** Momentary break-up (0..1), decays by itself. Set via FKamraFractureFX::Pulse. */
	float FracturePulse = 0.0f;

	/** Steady fracture level (0..1), refreshed from the story stage. */
	float FractureLevel = 0.0f;

protected:
	virtual void DoUpdateCamera(float DeltaTime) override;

private:
	float RefreshTimer = 0.0f;
};
