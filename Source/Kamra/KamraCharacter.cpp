// Copyright Epic Games, Inc. All Rights Reserved.

#include "KamraCharacter.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Gameplay/KamraNightmareFX.h"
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
#include "Characters/KamraFigureVisuals.h"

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
	HeldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Held Item"));
	HeldMesh->SetupAttachment(FirstPersonCameraComponent);
	HeldMesh->SetRelativeLocation(FVector(42.0f, 17.0f, -17.0f));
	HeldMesh->SetOnlyOwnerSee(true);
	HeldMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	HeldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeldMesh->SetCastShadow(false);
	HeldMesh->SetVisibility(false);

	for (int32 Side = 0; Side < 2; ++Side)
	{
		UStaticMeshComponent* Arm = CreateDefaultSubobject<UStaticMeshComponent>(Side == 0 ? TEXT("Arm Torch") : TEXT("Arm Hand"));
		Arm->SetupAttachment(FirstPersonCameraComponent);
		Arm->SetOnlyOwnerSee(true);
		Arm->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
		Arm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Arm->SetCastShadow(false);
		(Side == 0 ? ArmTorch : ArmHand) = Arm;
	}
	// The arm meshes point along +X (out from the shoulder), hand forward; left arm low and left, right arm low and right.
	// (Kit meshes face +Y in Unreal: yaw -90 points them where the camera looks.)
	ArmTorch->SetRelativeLocationAndRotation(FVector(-10.0f, -19.0f, -31.0f), FRotator(0.0f, -84.0f, -6.0f));
	ArmHand->SetRelativeLocationAndRotation(FVector(-12.0f, 21.0f, -33.0f), FRotator(0.0f, -97.0f, 8.0f));

	ReflectionHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Reflection Head"));
	ReflectionHead->SetupAttachment(GetMesh(), FName("head"));
	ReflectionHead->SetOwnerNoSee(true);
	ReflectionHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ReflectionHead->SetCastShadow(false);

	ReflectionBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Reflection Body"));
	ReflectionBody->SetupAttachment(GetCapsuleComponent());
	ReflectionBody->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -96.0f), FRotator(0.0f, -90.0f, 0.0f)); // the kit faces -Y
	ReflectionBody->SetOwnerNoSee(true);
	ReflectionBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ReflectionBody->SetCastShadow(false);
	ReflectionBody->bAffectDistanceFieldLighting = false;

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
		EnhancedInputComponent->BindAction(RuntimeNextItemAction, ETriggerEvent::Started, this, &AKamraCharacter::DoNextItem);
		EnhancedInputComponent->BindAction(RuntimePrevItemAction, ETriggerEvent::Started, this, &AKamraCharacter::DoPrevItem);
		EnhancedInputComponent->BindAction(RuntimeHolsterAction, ETriggerEvent::Started, this, &AKamraCharacter::DoHolster);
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
		Context->MapKey(RuntimeThrowAction, EKeys::Gamepad_RightTrigger); // the bumpers choose what you hold
		Context->MapKey(RuntimeFlashlightAction, EKeys::F);
		Context->MapKey(RuntimeFlashlightAction, EKeys::Gamepad_DPad_Down);
	}
	// Choosing what is in your hand: right / left bumper, mouse wheel, ] and [, d-pad right / left. Empty hands: H or Y.
	if (!RuntimeNextItemAction)
	{
		RuntimeNextItemAction = MakeBool(TEXT("IA_NextItem_Runtime"));
		RuntimePrevItemAction = MakeBool(TEXT("IA_PrevItem_Runtime"));
		RuntimeHolsterAction = MakeBool(TEXT("IA_Holster_Runtime"));
		UInputMappingContext* Context = RuntimeMappingContext;
		Context->MapKey(RuntimeNextItemAction, EKeys::Gamepad_RightShoulder);
		Context->MapKey(RuntimeNextItemAction, EKeys::MouseScrollDown);
		Context->MapKey(RuntimeNextItemAction, EKeys::RightBracket);
		Context->MapKey(RuntimeNextItemAction, EKeys::Gamepad_DPad_Right);
		Context->MapKey(RuntimePrevItemAction, EKeys::Gamepad_LeftShoulder);
		Context->MapKey(RuntimePrevItemAction, EKeys::MouseScrollUp);
		Context->MapKey(RuntimePrevItemAction, EKeys::LeftBracket);
		Context->MapKey(RuntimePrevItemAction, EKeys::Gamepad_DPad_Left);
		Context->MapKey(RuntimeHolsterAction, EKeys::H);
		Context->MapKey(RuntimeHolsterAction, EKeys::Gamepad_FaceButton_Top);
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
	UpdateHeldItem(); // the torch arm comes up with the light, and goes away with it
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
	// Crouching: bring the view down (smoothly) with the capsule.
	if (FirstPersonMesh)
	{
		if (!bArmsBaseKnown)
		{
			ArmsBase = FirstPersonMesh->GetRelativeLocation();
			bArmsBaseKnown = true;
		}
		const float Target = bIsCrouched ? -(96.0f - 55.0f) - 12.0f : 0.0f;
		CrouchDrop = FMath::FInterpTo(CrouchDrop, Target, DeltaSeconds, 9.0f);
		// The body mesh keeps its world height when the capsule shrinks, so the arms (and the camera) have to come down by hand.
		FirstPersonMesh->SetRelativeLocation(ArmsBase + FVector(0.0f, 0.0f, CrouchDrop));
	}
	HeldRefresh -= DeltaSeconds;
	if (HeldRefresh <= 0.0f)
	{
		HeldRefresh = 0.2f;
		UpdateHeldItem();
	}
	if (HeldMesh && HeldMesh->IsVisible())
	{
		// A little sway as you walk.
		const float Speed = GetVelocity().Size2D();
		const float T = GetWorld()->GetTimeSeconds();
		HeldMesh->SetRelativeLocation(FVector(42.0f, 17.0f + FMath::Sin(T * 5.0f) * 0.004f * Speed, -17.0f + FMath::Abs(FMath::Cos(T * 5.0f)) * 0.005f * Speed));
	}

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

// ------------------------------------------------------------------ What is in your hand

namespace KamraHeldLocal
{
	/** The mesh for an item: by its tag (evidence, keys, tools, toys, relics). */
	UStaticMesh* MeshFor(const FKamraInventoryItem& Item)
	{
		struct FPair { const TCHAR* Tag; const TCHAR* Mesh; };
		static const FPair Pairs[] = {
			{ TEXT("Item.Key.Expedition"), TEXT("SM_KeyRingLarge") }, { TEXT("Item.Key"), TEXT("SM_RoomKey") },
			{ TEXT("Item.Tool.Bottle"), TEXT("SM_GlassBottle") }, { TEXT("Item.Toy.SpinningTop"), TEXT("SM_Toy_SpinningTop") },
			{ TEXT("Item.Toy.Block"), TEXT("SM_Toy_Block") }, { TEXT("Item.Toy.MusicBox"), TEXT("SM_Toy_MusicBox") },
			{ TEXT("Item.Evidence.LedgerPage"), TEXT("SM_Evidence_LedgerPage") }, { TEXT("Item.Evidence.Cassette"), TEXT("SM_Evidence_Cassette") },
			{ TEXT("Item.Evidence.StaffBadge"), TEXT("SM_Evidence_Badge") }, { TEXT("Item.Evidence.Polaroid"), TEXT("SM_Evidence_Polaroid") },
			{ TEXT("Item.Evidence.RoomServiceTicket"), TEXT("SM_Evidence_RoomServiceTicket") }, { TEXT("Item.Evidence.ChildDrawing"), TEXT("SM_Evidence_ChildDrawing") },
			{ TEXT("Item.Evidence.Photograph1974"), TEXT("SM_Evidence_Polaroid") }, { TEXT("Item.Evidence"), TEXT("SM_Evidence_KeyTag") },
			{ TEXT("Item.Relic"), TEXT("SM_Evidence_KeyTag") },
		};
		const FString Tag = Item.ItemTag.ToString();
		for (const FPair& Pair : Pairs)
		{
			if (Tag.StartsWith(Pair.Tag))
			{
				return FKamraNightmare::KitMesh(Pair.Mesh);
			}
		}
		return FKamraNightmare::KitMesh(TEXT("SM_Evidence_KeyTag"));
	}
}

int32 AKamraCharacter::GetHeldIndex() const
{
	if (!InventoryComponent || !HeldTag.IsValid())
	{
		return INDEX_NONE;
	}
	const TArray<FKamraInventoryItem>& Items = InventoryComponent->GetItems();
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (Items[Index].ItemTag == HeldTag) { return Index; }
	}
	return INDEX_NONE;
}

void AKamraCharacter::SelectItem(int32 Index)
{
	const int32 Count = InventoryComponent ? InventoryComponent->GetItems().Num() : 0;
	const APlayerController* PC = Cast<APlayerController>(GetController());
	const AKamraHUD* HUD = PC ? Cast<AKamraHUD>(PC->GetHUD()) : nullptr;
	if (HUD && HUD->Menu.IsOpen())
	{
		return;
	}
	const FGameplayTag Was = HeldTag;
	HeldTag = (Count > 0 && Index >= 0 && Index < Count) ? InventoryComponent->GetItems()[Index].ItemTag : FGameplayTag();
	UpdateHeldItem();
	if (HeldTag != Was || Count == 0)
	{
		if (USoundBase* Tick = FKamraNightmare::Sound(TEXT("SFX_UI_Hover")))
		{
			UGameplayStatics::PlaySound2D(this, Tick, 0.5f);
		}
	}
	AnnounceHeld();
}

void AKamraCharacter::AnnounceHeld() const
{
	const int32 Index = GetHeldIndex();
	if (Index == INDEX_NONE)
	{
		const bool bAny = InventoryComponent && InventoryComponent->GetItems().Num() > 0;
		AKamraHUD::ShowMessageFor(this, bAny ? NSLOCTEXT("Kamra", "HandsEmpty", "Hands empty.") : NSLOCTEXT("Kamra", "NothingCarried", "You are not carrying anything."), 1.8f);
		return;
	}
	const FKamraInventoryItem& Item = InventoryComponent->GetItems()[Index];
	const FText Name = Item.DisplayName.IsEmpty() ? FText::FromString(Item.ItemTag.ToString()) : Item.DisplayName;
	AKamraHUD::ShowMessageFor(this, FText::Format(NSLOCTEXT("Kamra", "Holding", "Holding: {0}"), Name), 1.8f);
}

// The hand cycles through everything you carry, then back to empty: (empty) -> 1 -> 2 -> ... -> (empty).
void AKamraCharacter::DoNextItem()
{
	const int32 Count = InventoryComponent ? InventoryComponent->GetItems().Num() : 0;
	const int32 Now = GetHeldIndex();
	SelectItem(Now + 1 >= Count ? INDEX_NONE : Now + 1);
}

void AKamraCharacter::DoPrevItem()
{
	const int32 Count = InventoryComponent ? InventoryComponent->GetItems().Num() : 0;
	const int32 Now = GetHeldIndex();
	SelectItem(Now == INDEX_NONE ? Count - 1 : Now - 1);
}

void AKamraCharacter::DoHolster()
{
	SelectItem(INDEX_NONE);
}

void AKamraCharacter::UpdateHeldItem()
{
	if (ReflectionBody && !ReflectionBody->GetStaticMesh())
	{
		ReflectionBody->SetStaticMesh(FKamraNightmare::KitMesh(TEXT("SM_Familiar")));
		USkeletalMeshComponent* Body = GetMesh();
		UStaticMesh* Head = FKamraNightmare::KitMesh(TEXT("SM_Daniel_Head"));
		if (UKamraFigureVisualsSubsystem::HasFigureFor(this, TEXT("SM_Familiar")))
		{
			// The mirror shows you as a real person: Daniel's MetaHuman, in his own clothes, walking as you walk
			// (the figure system follows this placeholder; it is owner-no-see, so only mirrors show it).
			// The template mannequin would stand inside him: never draw it (its skeleton still carries the camera).
			if (Body)
			{
				Body->SetHiddenInGame(true, false);
				Body->SetCastShadow(false);
			}
			ReflectionBody->SetVisibility(true);
		}
		// Without that figure, the animated mannequin is the reflection: dressed as Daniel, with his head.
		else if (Body && Body->GetSkeletalMeshAsset() && Head)
		{
			bAnimatedReflection = true;
			Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			if (UMaterialInterface* Coat = FKamraNightmare::Mat(TEXT("MI_Paint_Olive")))
			{
				for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot) { Body->SetMaterial(Slot, Coat); }
			}
			ReflectionHead->SetStaticMesh(Head);
			// Line the head up in the world, not in the bone's own frame: the kit faces +Y, so yaw -90 from the way the
			// character faces, upright. Set once while the body is in its reference pose; the animation carries it after.
			ReflectionHead->SetRelativeLocation(FVector::ZeroVector);
			ReflectionHead->SetWorldRotation(FRotator(0.0f, GetActorRotation().Yaw - 90.0f, 0.0f));
			ReflectionHead->SetRelativeScale3D(FVector(1.12f));
			ReflectionBody->SetVisibility(false);
		}
	}
	if (ArmTorch && !ArmTorch->GetStaticMesh())
	{
		UStaticMesh* Torch = FKamraNightmare::KitMesh(TEXT("SM_FP_Arm_Torch"));
		UStaticMesh* Hand = FKamraNightmare::KitMesh(TEXT("SM_FP_Arm_Hand"));
		if (Torch && Hand && FirstPersonMesh)
		{
			// Your own arms replace the template's: keep its skeleton ticking (the camera rides its head) but never draw it.
			ArmTorch->SetStaticMesh(Torch);
			ArmHand->SetStaticMesh(Hand);
			FirstPersonMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			FirstPersonMesh->SetVisibility(false, false);
			if (Flashlight)
			{
				Flashlight->SetRelativeLocation(FVector(46.0f, -16.0f, -28.0f)); // from the torch in your left hand
			}
		}
	}
	// Your hands show only when they hold something: the right one an item, the left one the lit torch.
	const int32 Index = (HeldMesh && InventoryComponent) ? GetHeldIndex() : INDEX_NONE;
	if (Index == INDEX_NONE)
	{
		HeldTag = FGameplayTag(); // it was used up, or put down
	}
	if (ArmHand) { ArmHand->SetVisibility(Index != INDEX_NONE); }
	if (ArmTorch) { ArmTorch->SetVisibility(IsFlashlightOn()); }
	if (!HeldMesh || !InventoryComponent)
	{
		return;
	}
	if (Index == INDEX_NONE)
	{
		HeldMesh->SetVisibility(false);
		ShownTag = FGameplayTag();
		return;
	}
	const FKamraInventoryItem& Item = InventoryComponent->GetItems()[Index];
	if (Item.ItemTag == ShownTag && HeldMesh->IsVisible())
	{
		return;
	}
	ShownTag = Item.ItemTag;
	UStaticMesh* HeldAsset = KamraHeldLocal::MeshFor(Item);
	HeldMesh->SetStaticMesh(HeldAsset);
	if (HeldAsset)
	{
		// Whatever it is, it fits in your hand: about 14 cm across.
		const float Largest = FMath::Max(1.0f, HeldAsset->GetBounds().BoxExtent.GetMax() * 2.0f);
		HeldMesh->SetRelativeScale3D(FVector(FMath::Clamp(14.0f / Largest, 0.05f, 3.0f)));
		HeldMesh->SetRelativeRotation(FRotator(-15.0f, 200.0f, 10.0f));
	}
	HeldMesh->SetVisibility(HeldAsset != nullptr);
}
