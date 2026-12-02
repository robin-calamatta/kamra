// KAMRA — shared helpers for automation tests.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/Actor.h"
#include "Inventory/KamraInventoryComponent.h"
#include "KamraGameplayTags.h"

/** Creates a transient game world for one test and destroys it afterwards. */
struct FKamraTestWorld
{
	UWorld* World = nullptr;

	FKamraTestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld*/ false, TEXT("KamraTestWorld"));
		if (World)
		{
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			// Without a game mode the world never flags itself as begun; spawned actors would skip BeginPlay.
			if (!World->HasBegunPlay() && World->GetWorldSettings())
			{
				World->GetWorldSettings()->NotifyBeginPlay();
			}
		}
	}

	~FKamraTestWorld()
	{
		if (World)
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(/*bInformEngineOfWorld*/ false);
			World = nullptr;
		}
	}

	template <typename T>
	T* Spawn(const FVector& Location = FVector::ZeroVector, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World ? World->SpawnActor<T>(T::StaticClass(), Location, Rotation, Params) : nullptr;
	}

	/** Spawn an actor (AActor or APawn) with a scene root and an inventory component. */
	template <typename T = AActor>
	T* SpawnHolder(const FVector& Location = FVector::ZeroVector, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		T* Actor = Spawn<T>(Location, Rotation);
		if (!Actor)
		{
			return nullptr;
		}
		USceneComponent* Root = NewObject<USceneComponent>(Actor, TEXT("Root"));
		Actor->SetRootComponent(Root);
		Root->RegisterComponent();
		Actor->SetActorLocationAndRotation(Location, Rotation);
		AddComponent<UKamraInventoryComponent>(Actor);
		return Actor;
	}

	template <typename T>
	static T* AddComponent(AActor* Actor)
	{
		T* Component = NewObject<T>(Actor);
		Actor->AddInstanceComponent(Component);
		Component->RegisterComponent();
		return Component;
	}

	/** Advance the world so physics and timers update. */
	void Tick(float DeltaSeconds = 1.0f / 60.0f, int32 Frames = 1)
	{
		for (int32 Frame = 0; World && Frame < Frames; ++Frame)
		{
			World->Tick(LEVELTICK_All, DeltaSeconds);
		}
	}
};

namespace KamraTest
{
	inline FKamraInventoryItem MakeItem(const FGameplayTag& Tag, const TCHAR* Name, bool bEvidence = false, bool bStackable = false, int32 Quantity = 1)
	{
		FKamraInventoryItem Item;
		Item.ItemTag = Tag;
		Item.DisplayName = FText::FromString(Name);
		Item.bIsEvidence = bEvidence;
		Item.bStackable = bStackable;
		Item.Quantity = Quantity;
		return Item;
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
