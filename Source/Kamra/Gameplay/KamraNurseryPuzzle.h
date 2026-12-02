// KAMRA — Room 312 "The Nursery": return the toys, find the hollow wall, the second exit appears.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interaction/Interactable.h"
#include "KamraNurseryPuzzle.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USoundBase;
class UAudioComponent;
class AKamraDoor;
class AKamraToySocket;
class AKamraKnockPanel;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKamraToySocketSignature, AKamraToySocket*, Socket);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKamraKnockSignature, AKamraKnockPanel*, Panel, bool, bHollow);

/** A gap on the nursery shelf that takes one specific toy back. */
UCLASS()
class AKamraToySocket : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraToySocket();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Toy")
	TObjectPtr<UBoxComponent> Volume;

	/** Shown once the toy is back. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Toy")
	TObjectPtr<UStaticMeshComponent> ToyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toy")
	FGameplayTag RequiredTag;

	/** "spinning top", used in prompts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toy")
	FText ToyName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Toy")
	TObjectPtr<USoundBase> PlaceSound;

	UPROPERTY(BlueprintAssignable, Category = "Toy")
	FKamraToySocketSignature OnFilled;

	UFUNCTION(BlueprintPure, Category = "Toy")
	bool IsFilled() const { return bFilled; }

	/** Puts the toy back without an interactor (save restore, tests). */
	UFUNCTION(BlueprintCallable, Category = "Toy")
	void Fill();

	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

protected:
	virtual void BeginPlay() override;

private:
	bool HasToy(const AActor* Interactor) const;
	bool bFilled = false;
};

/** A section of nursery wall the player can knock on. One of them is hollow. */
UCLASS()
class AKamraKnockPanel : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraKnockPanel();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Knock")
	TObjectPtr<UBoxComponent> Volume;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Knock")
	bool bHollow = false;

	/** Only knockable once the puzzle reaches the listening stage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Knock")
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Knock")
	TObjectPtr<USoundBase> HollowSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Knock")
	TObjectPtr<USoundBase> SolidSound;

	UPROPERTY(BlueprintAssignable, Category = "Knock")
	FKamraKnockSignature OnKnocked;

	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return bEnabled; }
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
};

UENUM(BlueprintType)
enum class EKamraNurseryStage : uint8
{
	ReturnToys,
	ListenToWalls,
	SecondExit,
	PhotographTaken
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKamraNurseryStageSignature, EKamraNurseryStage, Stage);

/**
 * Drives the Room 312 puzzle:
 *  1. ReturnToys     — the three toys go back on the shelf (sockets). The walls scratch.
 *  2. ListenToWalls  — the scratching moves to the hollow panel; knocking on it...
 *  3. SecondExit     — hides the wall section and reveals a door that was not there.
 *  4. PhotographTaken — set by the director when the 1974 photograph is picked up.
 */
UCLASS()
class AKamraNurseryPuzzle : public AActor
{
	GENERATED_BODY()

public:
	AKamraNurseryPuzzle();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery")
	TArray<TObjectPtr<AKamraToySocket>> Sockets;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery")
	TArray<TObjectPtr<AKamraKnockPanel>> Panels;

	/** Hidden until revealed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery")
	TObjectPtr<AKamraDoor> SecretDoor;

	/** Wall pieces that disappear when the second exit appears. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery")
	TArray<TObjectPtr<AActor>> HideOnReveal;

	/** Actors (frame, etc.) that appear with the second exit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery")
	TArray<TObjectPtr<AActor>> ShowOnReveal;

	/** Looping scratch inside the walls; moved to the hollow panel at the listening stage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery")
	TObjectPtr<AActor> ScratchSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery")
	TObjectPtr<USoundBase> ToysReturnedSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nursery")
	TObjectPtr<USoundBase> RevealSound;

	UPROPERTY(BlueprintAssignable, Category = "Nursery")
	FKamraNurseryStageSignature OnStageChanged;

	UFUNCTION(BlueprintPure, Category = "Nursery")
	EKamraNurseryStage GetStage() const { return Stage; }

	UFUNCTION(BlueprintPure, Category = "Nursery")
	int32 GetToysReturned() const;

	UFUNCTION(BlueprintCallable, Category = "Nursery")
	void SetStage(EKamraNurseryStage NewStage);

	/** Set while a saved state is being restored on load: no messages, no sounds. */
	bool bRestoring = false;

	/** Re-evaluates the toy count (called when a socket fills). */
	UFUNCTION()
	void HandleSocketFilled(AKamraToySocket* Socket);

	UFUNCTION()
	void HandleKnock(AKamraKnockPanel* Panel, bool bHollow);

protected:
	virtual void BeginPlay() override;

private:
	void ApplyStage(bool bAnnounce);
	EKamraNurseryStage Stage = EKamraNurseryStage::ReturnToys;
};
