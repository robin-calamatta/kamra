// KAMRA — finds the interactable the player is looking at and uses it.

#include "Interaction/KamraInteractionComponent.h"

#include "Interaction/Interactable.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

UKamraInteractionComponent::UKamraInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UKamraInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Only locally controlled players need a focus trace.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (Pawn && !Pawn->IsLocallyControlled())
	{
		return;
	}

	UpdateFocus();
}

void UKamraInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetFocusedActor(nullptr);
	Super::EndPlay(EndPlayReason);
}

bool UKamraInteractionComponent::GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	if (const APawn* Pawn = Cast<APawn>(Owner))
	{
		if (const AController* Controller = Pawn->GetController())
		{
			Controller->GetPlayerViewPoint(OutLocation, OutRotation);
			return true;
		}
	}

	Owner->GetActorEyesViewPoint(OutLocation, OutRotation);
	return true;
}

AActor* UKamraInteractionComponent::FindInteractable() const
{
	UWorld* World = GetWorld();
	FVector ViewLocation;
	FRotator ViewRotation;
	if (!World || !GetViewPoint(ViewLocation, ViewRotation))
	{
		return nullptr;
	}

	const FVector End = ViewLocation + ViewRotation.Vector() * InteractionRange;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(KamraInteraction), /*bTraceComplex*/ false, GetOwner());
	FHitResult Hit;
	const bool bHit = TraceRadius > 0.0f
		? World->SweepSingleByChannel(Hit, ViewLocation, End, FQuat::Identity, TraceChannel, FCollisionShape::MakeSphere(TraceRadius), Params)
		: World->LineTraceSingleByChannel(Hit, ViewLocation, End, TraceChannel, Params);

	if (bDrawDebug)
	{
		DrawDebugLine(World, ViewLocation, bHit ? Hit.ImpactPoint : End, bHit ? FColor::Green : FColor::Red, false, 0.0f, 0, 0.5f);
	}

	AActor* HitActor = bHit ? Hit.GetActor() : nullptr;
	if (!HitActor || !HitActor->Implements<UInteractable>())
	{
		return nullptr;
	}

	if (!IInteractable::Execute_CanInteract(HitActor, GetOwner()))
	{
		return nullptr;
	}

	return HitActor;
}

void UKamraInteractionComponent::UpdateFocus()
{
	SetFocusedActor(FindInteractable());
}

void UKamraInteractionComponent::SetFocusedActor(AActor* NewFocus)
{
	AActor* OldFocus = FocusedActor.Get();
	const FText NewPrompt = NewFocus ? IInteractable::Execute_GetInteractionPrompt(NewFocus, GetOwner()) : FText::GetEmpty();

	if (OldFocus == NewFocus && NewPrompt.EqualTo(FocusedPrompt))
	{
		return;
	}

	if (OldFocus != NewFocus)
	{
		if (IsValid(OldFocus))
		{
			IInteractable::Execute_SetInteractionFocus(OldFocus, false);
		}
		if (NewFocus)
		{
			IInteractable::Execute_SetInteractionFocus(NewFocus, true);
		}
	}

	FocusedActor = NewFocus;
	FocusedPrompt = NewPrompt;
	OnFocusChanged.Broadcast(NewFocus, NewPrompt);
}

bool UKamraInteractionComponent::TryInteract()
{
	AActor* Target = FocusedActor.Get();
	if (!IsValid(Target) || !Target->Implements<UInteractable>() || !IInteractable::Execute_CanInteract(Target, GetOwner()))
	{
		return false;
	}

	IInteractable::Execute_Interact(Target, GetOwner());
	OnInteracted.Broadcast(Target);

	// The target may have changed state (door opened) or been destroyed (pickup taken).
	if (!IsValid(Target) || Target->IsActorBeingDestroyed())
	{
		SetFocusedActor(nullptr);
	}
	else
	{
		SetFocusedActor(Target);
	}
	return true;
}
