// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "KamraGameMode.generated.h"

class USoundBase;

/**
 *  KAMRA hotel game mode: expedition start, death and restart (hybrid permadeath), the ending, and returning to the title.
 */
UCLASS(abstract)
class AKamraGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AKamraGameMode();

	/** Level opened by ReturnToTitle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra")
	FName TitleLevel = TEXT("/Game/Kamra/Maps/L_Title");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra")
	float DeathCardSeconds = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kamra")
	TSoftObjectPtr<USoundBase> DeathSting;

	/** A creature caught the player: fade, card, then a new expedition. */
	UFUNCTION(BlueprintCallable, Category = "Kamra")
	void HandlePlayerCaught(AActor* Killer);

	/** The player escaped with the evidence. */
	UFUNCTION(BlueprintCallable, Category = "Kamra")
	void HandleSliceComplete();

	/** Reload the hotel for a fresh expedition (secured evidence and discoveries persist). */
	UFUNCTION(BlueprintCallable, Category = "Kamra")
	void RestartExpedition();

	UFUNCTION(BlueprintCallable, Category = "Kamra")
	void ReturnToTitle();

	UFUNCTION(BlueprintPure, Category = "Kamra")
	bool IsPlayerDead() const { return bPlayerDead; }

protected:
	virtual void StartPlay() override;

private:
	bool bPlayerDead = false;
	bool bEnding = false;
	FTimerHandle FlowTimer;
};
