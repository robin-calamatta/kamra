// KAMRA — Enhanced Input actions for menus (keyboard + controller), routed to the owning HUD.

#include "UI/KamraMenuInputComponent.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"

UInputAction* UKamraMenuInputComponent::MakeAction(const TCHAR* Name)
{
	UInputAction* Action = NewObject<UInputAction>(this, Name);
	Action->ValueType = EInputActionValueType::Boolean;
	Action->bTriggerWhenPaused = true;
	Actions.Add(Action);
	return Action;
}

void UKamraMenuInputComponent::Setup(UEnhancedInputComponent* Input)
{
	if (!Input)
	{
		return;
	}
	if (!NavigationContext)
	{
		UInputAction* Up = MakeAction(TEXT("IA_MenuUp"));
		UInputAction* Down = MakeAction(TEXT("IA_MenuDown"));
		UInputAction* Left = MakeAction(TEXT("IA_MenuLeft"));
		UInputAction* Right = MakeAction(TEXT("IA_MenuRight"));
		UInputAction* Confirm = MakeAction(TEXT("IA_MenuConfirm"));
		UInputAction* Back = MakeAction(TEXT("IA_MenuBack"));
		UInputAction* Pause = MakeAction(TEXT("IA_Pause"));

		NavigationContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Menu_Runtime"));
		for (const FKey& Key : { EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up }) { NavigationContext->MapKey(Up, Key); }
		for (const FKey& Key : { EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down }) { NavigationContext->MapKey(Down, Key); }
		for (const FKey& Key : { EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left }) { NavigationContext->MapKey(Left, Key); }
		for (const FKey& Key : { EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right }) { NavigationContext->MapKey(Right, Key); }
		for (const FKey& Key : { EKeys::Enter, EKeys::SpaceBar, EKeys::E, EKeys::Gamepad_FaceButton_Bottom }) { NavigationContext->MapKey(Confirm, Key); }
		for (const FKey& Key : { EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right }) { NavigationContext->MapKey(Back, Key); }

		AlwaysContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Pause_Runtime"));
		for (const FKey& Key : { EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right }) { AlwaysContext->MapKey(Pause, Key); }
	}

	Input->BindAction(Actions[0], ETriggerEvent::Started, this, &UKamraMenuInputComponent::OnUp);
	Input->BindAction(Actions[1], ETriggerEvent::Started, this, &UKamraMenuInputComponent::OnDown);
	Input->BindAction(Actions[2], ETriggerEvent::Started, this, &UKamraMenuInputComponent::OnLeft);
	Input->BindAction(Actions[3], ETriggerEvent::Started, this, &UKamraMenuInputComponent::OnRight);
	Input->BindAction(Actions[4], ETriggerEvent::Started, this, &UKamraMenuInputComponent::OnConfirm);
	Input->BindAction(Actions[5], ETriggerEvent::Started, this, &UKamraMenuInputComponent::OnBack);
	Input->BindAction(Actions[6], ETriggerEvent::Started, this, &UKamraMenuInputComponent::OnPause);
	AddAlwaysContext();
}

void UKamraMenuInputComponent::AddAlwaysContext()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->GetLocalPlayer() || !AlwaysContext)
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(AlwaysContext, 20);
		if (bMenuMode)
		{
			Subsystem->AddMappingContext(NavigationContext, 30);
		}
	}
}

void UKamraMenuInputComponent::SetMenuMode(bool bMenuOpen)
{
	bMenuMode = bMenuOpen;
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->GetLocalPlayer() || !NavigationContext)
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		if (bMenuOpen)
		{
			Subsystem->AddMappingContext(NavigationContext, 30);
		}
		else
		{
			Subsystem->RemoveMappingContext(NavigationContext);
		}
	}
}

void UKamraMenuInputComponent::Route(EKamraMenuInput Input)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (AKamraMenuHUD* HUD = PC ? Cast<AKamraMenuHUD>(PC->GetHUD()) : nullptr)
	{
		if (HUD->IsMenuOpen())
		{
			HUD->HandleMenuInput(Input);
		}
	}
}

void UKamraMenuInputComponent::OnPause()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (AKamraMenuHUD* HUD = PC ? Cast<AKamraMenuHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->HandlePauseInput();
	}
}
