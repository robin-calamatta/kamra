// KAMRA — a guest room's nightmare as something to *do*: three seals stand between you and the way out.
// Break them (a lock whose numbers are written in blood somewhere, the portrait that has stopped watching, three
// things to give back, four candles to light in the right order) and the hotel hands you the key.
// Each seal broken gives you one fragment of that room's story (read aloud).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game/KamraAdventures.h"
#include "Interaction/Interactable.h"
#include "KamraAdventure.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPointLightComponent;

UCLASS()
class KAMRA_API AKamraAdventureState : public AActor
{
	GENERATED_BODY()

public:
	AKamraAdventureState();

	int32 Room = 0;
	TArray<EKamraSealKind> Seals;
	TArray<bool> Broken;
	TArray<int32> Code;          // the three numbers
	TArray<int32> CandleOrder;   // candle indices in the order to light them
	int32 CandleProgress = 0;
	int32 TokensHeld = 0;
	int32 TokensPlaced = 0;
	int32 RiddleFound = 0;
	static constexpr int32 TokensNeeded = 3;
	bool bEscaped = false;

	static AKamraAdventureState* Get(const UObject* WorldContext);
	const FKamraAdventureDef* Def() const { return FKamraAdventures::Find(Room); }
	bool Has(EKamraSealKind Kind) const { return Seals.Contains(Kind); }
	bool IsBroken(EKamraSealKind Kind) const;
	int32 BrokenCount() const;
	/** Breaks a seal: the sound, the fragment of the story, and the key once all three are gone. */
	void BreakSeal(EKamraSealKind Kind);
	/** The objective line for the HUD. */
	FText Objective() const;
	/** QA: break every seal now (no menus). */
	void DebugBreakAll();

private:
	void GiveKey();
	FTimerHandle EscapeTimer;
};

UENUM()
enum class EKamraSealPieceRole : uint8
{
	Token,   // one of the three things to give back
	Altar,   // where they go
	Candle   // one of the four candles
};

/** A token, the altar, or a candle. */
UCLASS()
class KAMRA_API AKamraSealPiece : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraSealPiece();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seal") TObjectPtr<UBoxComponent> Volume;
	EKamraSealPieceRole Role = EKamraSealPieceRole::Token;
	int32 CandleIndex = 0;
	FText CandleName;
	FName CompanionMesh;   // the candle stands beside this; the token is this
	FName AltarMesh;
	void Setup();
	void SetLit(bool bOn);
	bool IsLit() const { return bLit; }

	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

private:
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Flame;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Placed;
	bool bLit = false;
	bool bTaken = false;
};

/** A room's signature puzzle: one piece of it (a suitcase, a cloche, a dress, a bed, a bill, a child, a snow drift, the door). */
UCLASS()
class KAMRA_API AKamraRiddlePiece : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraRiddlePiece();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Riddle") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Riddle") TObjectPtr<UStaticMeshComponent> Body;
	/** The one(s) you are looking for. */
	bool bRight = false;
	/** What it says on it (the tag, the card, the colour). */
	FText Label;
	/** The storage door in 327: knock, and listen. */
	bool bKnockDoor = false;
	TArray<int32> KnockPattern;

	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual void Tick(float DeltaSeconds) override;
	/** QA: solve it (the right piece / the knock) without the waiting. */
	void DebugSolve();

private:
	bool bDone = false;
	// The knock: listening, then your answer.
	bool bHeard = false;
	float SinceKnock = -1.0f;
	TArray<int32> Answer;
	void PlayPattern();
	void Judge();
};
