// KAMRA — Enhanced Input actions for menus (keyboard + controller), routed to the owning HUD.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UI/KamraMenu.h"
#include "KamraMenuInputComponent.generated.h"

class UInputAction;
class UInputMappingContext;
class UEnhancedInputComponent;

/**
 * Lives on a player controller. Creates runtime menu actions (they trigger while paused), binds them, and
 * adds the navigation context only while a menu is open so it does not steal movement keys in play.
 * Pause (Esc / P / Start) is always mapped.
 */
UCLASS(ClassGroup = (Kamra), meta = (BlueprintSpawnableComponent))
class KAMRA_API UKamraMenuInputComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Create actions/contexts and bind them on the controller's input component. */
	void Setup(UEnhancedInputComponent* Input);

	/** Adds or removes the navigation context. */
	void SetMenuMode(bool bMenuOpen);

	/** Re-adds the always-on context (after the local player changes). */
	void AddAlwaysContext();

private:
	void Route(EKamraMenuInput Input);
	void OnUp() { Route(EKamraMenuInput::Up); }
	void OnDown() { Route(EKamraMenuInput::Down); }
	void OnLeft() { Route(EKamraMenuInput::Left); }
	void OnRight() { Route(EKamraMenuInput::Right); }
	void OnConfirm() { Route(EKamraMenuInput::Confirm); }
	void OnBack() { Route(EKamraMenuInput::Back); }
	void OnPause();

	UInputAction* MakeAction(const TCHAR* Name);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> Actions;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> NavigationContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> AlwaysContext;

	bool bMenuMode = false;
};
