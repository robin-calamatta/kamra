// Copyright Epic Games, Inc. All Rights Reserved.


#include "KamraCameraManager.h"

#include "Game/KamraStory.h"
#include "Save/KamraProfile.h"

AKamraCameraManager::AKamraCameraManager()
{
	// set the min/max pitch
	ViewPitchMin = -70.0f;
	ViewPitchMax = 80.0f;
}

void AKamraCameraManager::DoUpdateCamera(float DeltaTime)
{
	Super::DoUpdateCamera(DeltaTime);

	RefreshTimer -= DeltaTime;
	if (RefreshTimer <= 0.0f)
	{
		RefreshTimer = 1.0f;
		FractureLevel = FKamraStory::Fracture(this);
	}
	FracturePulse = FMath::Max(0.0f, FracturePulse - DeltaTime * 0.45f);

	UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this);
	const bool bGentle = Profile && Profile->GetProfile() && Profile->GetProfile()->Settings.bReduceMotion;
	const float F = FractureLevel;
	const float P = FracturePulse * (bGentle ? 0.4f : 1.0f);
	if (F <= 0.01f && P <= 0.01f)
	{
		return;
	}

	// The world going wrong at the edges: darker corners, colour fringing, grain, the colour draining out.
	FPostProcessSettings Settings;
	Settings.bOverride_VignetteIntensity = true;
	Settings.VignetteIntensity = 0.4f + 0.55f * F + 0.5f * P;
	Settings.bOverride_SceneFringeIntensity = true;
	Settings.SceneFringeIntensity = 1.5f * F + 4.5f * P;
	Settings.bOverride_FilmGrainIntensity = true;
	Settings.FilmGrainIntensity = 0.08f + 0.3f * F + 0.4f * P;
	Settings.bOverride_ColorSaturation = true;
	const float Sat = FMath::Clamp(1.0f - 0.35f * F - 0.3f * P, 0.3f, 1.0f);
	Settings.ColorSaturation = FVector4(Sat, Sat, Sat, 1.0f);
	AddCachedPPBlend(Settings, 1.0f);
}
