// KAMRA — test-only interactable used by automation tests. Not placeable.

#include "Tests/KamraTestInteractable.h"

#include "Components/BoxComponent.h"

AKamraTestInteractable::AKamraTestInteractable()
{
	PrimaryActorTick.bCanEverTick = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	Box->SetBoxExtent(FVector(20.0f));
	Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
}
