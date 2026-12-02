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
#include "Components/SpotLightComponent.h"
#include "Gameplay/KamraHidingSpot.h"
#include "Gameplay/KamraThrownBottle.h"
#include "KamraGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "Save/KamraProfile.h"
#include "Misc/PackageName.h"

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
		const FString WoodPath = FString::Printf(TEXT("/Game/Kamra/Audio/SFX/SFX_Footstep_Wood_%02d.SFX_Footstep_Wood_%02d"), Index, Index);
		FootstepComponent->HardFloorSounds.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(WoodPath)));
		if (Index <= 3)
		{
			const FString WadePath = FString::Printf(TEXT("/Game/Kamra/Audio/SFX/SFX_Water_Wade_%02d.SFX_Water_Wade_%02d"), Index, Index);
			FootstepComponent->WaterSounds.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(WadePath)));
		}
	}

	// Torch: off at the start; the dark is the point.
	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(FirstPersonCameraComponent);
	Flashlight->SetRelativeLocation(FVector(10.0f, 12.0f, -14.0f));
	Flashlight->SetIntensityUnits(ELightUnits::Candelas);
	Flashlight->SetIntensity(70.0f);
	Flashlight->SetLightColor(FLinearColor(1.0f, 0.86f, 0.68f));
	Flashlight->SetInnerConeAngle(10.0f);
	Flashlight->SetOuterConeAngle(24.0f);
	Flashlight->SetAttenuationRadius(1600.0f);
	Flashlight->SetSourceRadius(2.0f);
	Flashlight->SetVisibility(false);
	ThrowSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Bottle_Throw.SFX_Bottle_Throw")));
	FlashlightSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Kamra/Audio/SFX/SFX_Flashlight_Click.SFX_Flashlight_Click")));

	// Configure character movement
	GetCharacterMovement()->MaxWalkSpeed = KamraWalkSpeed;
	GetCharacterMovement()->MaxWalkSpeedCrouched = KamraCrouchSpeed;
	GetCharacterMovement()->NavAgentProps.bCanCrouch = true;
	GetCharacterMovement()->SetCrouchedHalfHeight(55.0f);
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
		EnhancedInputComponent->BindAction(RuntimeSprintAction, ETriggerEvent::Started, this, &AKamraCharacter::DoSprintStart);
		EnhancedInputComponent->BindAction(RuntimeSprintAction, ETriggerEvent::Completed, this, &AKamraCharacter::DoSprintEnd);
		EnhancedInputComponent->BindAction(RuntimeCrouchAction, ETriggerEvent::Started, this, &AKamraCharacter::DoCrouchToggle);
		EnhancedInputComponent->BindAction(RuntimeThrowAction, ETriggerEvent::Started, this, &AKamraCharacter::DoThrow);
		EnhancedInputComponent->BindAction(RuntimeFlashlightAction, ETriggerEvent::Started, this, &AKamraCharacter::DoFlashlight);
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
	if (bControlLocked)
	{
		return;
	}
	if (const UKamraProfileSubsystem* Profile = UKamraProfileSubsystem::Get(this))
	{
		const FKamraSettings& Settings = const_cast<UKamraProfileSubsystem*>(Profile)->GetSettings();
		Yaw *= Settings.LookSensitivity;
		Pitch *= Settings.LookSensitivity * (Settings.bInvertY ? -1.0f : 1.0f);
	}
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AKamraCharacter::DoMove(float Right, float Forward)
{
	if (bControlLocked || IsHiding())
	{
		return;
	}
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AKamraCharacter::DoJumpStart()
{
	if (bControlLocked || IsHiding())
	{
		return;
	}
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
	if (bControlLocked)
	{
		return;
	}
	if (AKamraHidingSpot* Spot = AKamraHidingSpot::FindSpotOf(this))
	{
		Spot->Leave();
		return;
	}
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

	// Sprint, crouch, throw and torch always use runtime actions (no assets needed).
	auto MakeBool = [this](const TCHAR* Name)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = EInputActionValueType::Boolean;
		return Action;
	};
	if (!RuntimeSprintAction)
	{
		RuntimeSprintAction = MakeBool(TEXT("IA_Sprint_Runtime"));
		RuntimeCrouchAction = MakeBool(TEXT("IA_Crouch_Runtime"));
		RuntimeThrowAction = MakeBool(TEXT("IA_Throw_Runtime"));
		RuntimeFlashlightAction = MakeBool(TEXT("IA_Flashlight_Runtime"));
		if (!RuntimeMappingContext)
		{
			RuntimeMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Interaction_Runtime"));
		}
		UInputMappingContext* Context = RuntimeMappingContext;
		Context->MapKey(RuntimeSprintAction, EKeys::LeftShift);
		Context->MapKey(RuntimeSprintAction, EKeys::Gamepad_LeftThumbstick);
		Context->MapKey(RuntimeCrouchAction, EKeys::C);
		Context->MapKey(RuntimeCrouchAction, EKeys::LeftControl);
		Context->MapKey(RuntimeCrouchAction, EKeys::Gamepad_RightThumbstick);
		Context->MapKey(RuntimeThrowAction, EKeys::Q);
		Context->MapKey(RuntimeThrowAction, EKeys::Gamepad_RightShoulder);
		Context->MapKey(RuntimeFlashlightAction, EKeys::F);
		Context->MapKey(RuntimeFlashlightAction, EKeys::Gamepad_DPad_Down);
	}
}

void AKamraCharacter::SetWading(bool bInWater)
{
	bWading = bInWater;
	if (FootstepComponent)
	{
		FootstepComponent->bWading = bInWater;
	}
}

bool AKamraCharacter::IsHiding() const
{
	return AKamraHidingSpot::FindSpotOf(this) != nullptr;
}

bool AKamraCharacter::IsFlashlightOn() const
{
	return Flashlight && Flashlight->IsVisible();
}

void AKamraCharacter::DoSprintStart()
{
	bSprintHeld = true;
}

void AKamraCharacter::DoSprintEnd()
{
	bSprintHeld = false;
}

void AKamraCharacter::DoCrouchToggle()
{
	if (bControlLocked || IsHiding())
	{
		return;
	}
	if (bIsCrouched)
	{
		UnCrouch();
	}
	else
	{
		Crouch();
	}
}

void AKamraCharacter::DoThrow()
{
	if (!bControlLocked && !IsHiding())
	{
		ThrowBottle();
	}
}

void AKamraCharacter::DoFlashlight()
{
	if (!bControlLocked)
	{
		ToggleFlashlight();
	}
}

void AKamraCharacter::ToggleFlashlight()
{
	if (!Flashlight)
	{
		return;
	}
	Flashlight->SetVisibility(!Flashlight->IsVisible());
	if (!FlashlightSound.IsNull() && FPackageName::DoesPackageExist(FlashlightSound.ToSoftObjectPath().GetLongPackageName()))
	{
		if (USoundBase* Sound = FlashlightSound.LoadSynchronous())
		{
			UGameplayStatics::PlaySound2D(this, Sound, 0.6f);
		}
	}
}

bool AKamraCharacter::ThrowBottle()
{
	if (!InventoryComponent || !InventoryComponent->HasItemWithTag(KamraTags::Item_Tool_Bottle))
	{
		AKamraHUD::ShowMessageFor(this, NSLOCTEXT("Kamra", "NothingToThrow", "Nothing to throw."), 2.0f);
		return false;
	}
	const FVector Eye = FirstPersonCameraComponent ? FirstPersonCameraComponent->GetComponentLocation() : GetActorLocation() + FVector(0, 0, BaseEyeHeight);
	const FRotator Aim = GetControlRotation();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = this;
	Params.Instigator = this;
	AKamraThrownBottle* Bottle = GetWorld()->SpawnActor<AKamraThrownBottle>(Eye + Aim.Vector() * 40.0f, Aim, Params);
	if (!Bottle)
	{
		return false;
	}
	InventoryComponent->RemoveItemByTag(KamraTags::Item_Tool_Bottle, 1);
	const FVector Direction = (Aim + FRotator(6.0f, 0.0f, 0.0f)).Vector();
	Bottle->Launch(this, Direction, ThrowSpeed);
	if (!ThrowSound.IsNull() && FPackageName::DoesPackageExist(ThrowSound.ToSoftObjectPath().GetLongPackageName()))
	{
		if (USoundBase* Sound = ThrowSound.LoadSynchronous())
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, Eye, 0.7f);
		}
	}
	return true;
}

void AKamraCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const bool bMoving = GetVelocity().Size2D() > 50.0f;
	bSprinting = bSprintHeld && bMoving && !bIsCrouched && !IsHiding() && Stamina > 0.0f;
	if (bSprinting)
	{
		Stamina = FMath::Max(0.0f, Stamina - DeltaSeconds / FMath::Max(0.1f, StaminaSeconds));
		if (Stamina <= 0.0f)
		{
			bSprintHeld = false; // must release and press again
		}
	}
	else
	{
		Stamina = FMath::Min(1.0f, Stamina + DeltaSeconds / FMath::Max(0.1f, StaminaRecoverySeconds));
	}
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = (bSprinting ? KamraSprintSpeed : KamraWalkSpeed) * (bWading ? 0.55f : 1.0f);
		Move->MaxWalkSpeedCrouched = KamraCrouchSpeed;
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
		if (InteractionMappingContext)
		{
			Subsystem->AddMappingContext(InteractionMappingContext, InteractionMappingPriority);
		}
		if (RuntimeMappingContext)
		{
			Subsystem->AddMappingContext(RuntimeMappingContext, InteractionMappingPriority);
		}
	}
}
