// Copyright Epic Games, Inc. All Rights Reserved.

#include "KamraGameMode.h"

#include "UI/KamraHUD.h"

AKamraGameMode::AKamraGameMode()
{
	// KAMRA canvas HUD: focus dot, interaction prompt, messages, inventory
	HUDClass = AKamraHUD::StaticClass();
}
