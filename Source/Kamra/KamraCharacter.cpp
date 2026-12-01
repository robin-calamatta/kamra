// Copyright Epic Games, Inc. All Rights Reserved.

#include "KamraCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kamra.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Interaction/KamraInteractionComponent.h"
#include "Inventory/KamraInventoryComponent.h"
#include "Audio/KamraFootstepComponent.h"
#include "Sound/SoundBase.h"
#include "UI/KamraHUD.h"

AKamraCharacter::AKamraCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
	
	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Interaction and inventory
	InteractionComponent = CreateDefaultSubobject<UKamraInteractionComponent>(TEXT("Interaction"));
	InventoryComponent = CreateDefaultSubobject<UKamraInventoryComponent>(TEXT("Inventory"));

	// Footsteps: carpet variations from the generated SFX set (soft references, resolved at BeginPlay)
	FootstepComponent = CreateDefaultSubobject<UKamraFootstepComponent>(TEXT("Footsteps"));
	for (int32 Index = 1; Index <= 4; ++Index)
	{
		const FString Path = FString::Printf(TEXT("/Game/Kamra/Audio/SFX/SFX_Footstep_Carpet_%02d.SFX_Footstep_Carpet_%02d"), Index, Index);
		FootstepComponent->FootstepSounds.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(Path)));
	}

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;
}

void AKamraCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{	
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AKamraCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AKamraCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AKamraCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AKamraCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AKamraCharacter::LookInput);

		// Interaction and inventory (runtime defaults when no assets are assigned)
		EnsureInteractionInput();
		EnhancedInputComponent->BindAction(InteractAction ? InteractAction.Get() : RuntimeInteractAction.Get(), ETriggerEvent::Started, this, &AKamraCharacter::DoInteract);
		EnhancedInputComponent->BindAction(InventoryAction ? InventoryAction.Get() : RuntimeInventoryAction.Get(), ETriggerEvent::Started, this, &AKamraCharacter::DoToggleInventory);
		AddInteractionMappingContext();
	}
	else
	{
		UE_LOG(LogKamra, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void AKamraCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AKamraCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AKamraCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AKamraCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AKamraCharacter::DoJumpStart()
{
	// pass Jump to the character
	Jump();
}

void AKamraCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void AKamraCharacter::DoInteract()
{
	if (InteractionComponent)
	{
		InteractionComponent->TryInteract();
	}
}

void AKamraCharacter::DoToggleInventory()
{
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AKamraHUD* HUD = Cast<AKamraHUD>(PC->GetHUD()))
		{
			HUD->ToggleInventory();
		}
	}
}

void AKamraCharacter::EnsureInteractionInput()
{
	if (!InteractAction && !RuntimeInteractAction)
	{
		RuntimeInteractAction = NewObject<UInputAction>(this, TEXT("IA_Interact_Runtime"));
		RuntimeInteractAction->ValueType = EInputActionValueType::Boolean;
	}
	if (!InventoryAction && !RuntimeInventoryAction)
	{
		RuntimeInventoryAction = NewObject<UInputAction>(this, TEXT("IA_Inventory_Runtime"));
		RuntimeInventoryAction->ValueType = EInputActionValueType::Boolean;
	}
	if (!InteractionMappingContext && !RuntimeMappingContext)
	{
		RuntimeMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Interaction_Runtime"));
		const UInputAction* Interact = InteractAction ? InteractAction.Get() : RuntimeInteractAction.Get();
		const UInputAction* Inventory = InventoryAction ? InventoryAction.Get() : RuntimeInventoryAction.Get();
		RuntimeMappingContext->MapKey(Interact, EKeys::E);
		RuntimeMappingContext->MapKey(Interact, EKeys::Gamepad_FaceButton_Left);
		RuntimeMappingContext->MapKey(Inventory, EKeys::Tab);
		RuntimeMappingContext->MapKey(Inventory, EKeys::Gamepad_DPad_Up);
	}
}

void AKamraCharacter::AddInteractionMappingContext()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		UInputMappingContext* Context = InteractionMappingContext ? InteractionMappingContext.Get() : RuntimeMappingContext.Get();
		if (Context)
		{
			Subsystem->AddMappingContext(Context, InteractionMappingPriority);
		}
	}
}
