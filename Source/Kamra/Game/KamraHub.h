// KAMRA — the hotel as a hub: the Attendant at the night desk, the evidence board, the register, and the endings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "KamraHub.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UAudioComponent;
class USoundBase;

/**
 * The night clerk. Appears behind the reception desk once the first night (Room 312) is over. Interact to be given a
 * key: the next story room, a room at random, or - once all seven pieces of evidence are on the board - to settle the bill.
 */
UCLASS()
class KAMRA_API AKamraAttendant : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraAttendant();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Attendant")
	TObjectPtr<UBoxComponent> Volume;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Attendant")
	TObjectPtr<UStaticMeshComponent> Figure;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Attendant")
	TObjectPtr<UAudioComponent> Hum;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attendant")
	TObjectPtr<USoundBase> KeySound;

	/** Shows or hides the Attendant (and its hum). */
	void SetPresent(bool bPresent);

	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return bIsPresent; }
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

protected:
	virtual void BeginPlay() override;

private:
	bool bIsPresent = false;
};

/** Cork board in the grand hall: pins up secured evidence; interact to read it. */
UCLASS()
class KAMRA_API AKamraEvidenceBoard : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraEvidenceBoard();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UBoxComponent> Volume;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UStaticMeshComponent> Board;

	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

protected:
	virtual void BeginPlay() override;
};

/** The open guest register on the reception desk. With all the evidence, you can sign it - and stay. */
UCLASS()
class KAMRA_API AKamraRegister : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraRegister();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Register")
	TObjectPtr<UBoxComponent> Volume;

	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
};

/** True once all seven pieces of story evidence are secured. */
KAMRA_API bool KamraAllEvidenceSecured(const UObject* WorldContext);
