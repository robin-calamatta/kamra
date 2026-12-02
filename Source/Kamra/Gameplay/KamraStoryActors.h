// KAMRA — story actors: readable documents, the residents (who turn out to be the missing), and the hotel's voices.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "KamraStoryActors.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

/** Opens a document as a reading page (and records it in your notebook). */
KAMRA_API void KamraReadDocument(const UObject* WorldContext, FName DocumentId);

/** The notebook page (pause menu): your folder and everything you have read. */
KAMRA_API void KamraOpenNotebook(const UObject* WorldContext);

/** A note, cutting or notebook page lying somewhere. Read it; it stays where it is. */
UCLASS()
class KAMRA_API AKamraDocumentPickup : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraDocumentPickup();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Document") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Document") TObjectPtr<UStaticMeshComponent> Paper;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Document") FName DocumentId;

	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

protected:
	virtual void BeginPlay() override;
};

/**
 * One of the people in the hotel: Mr. Harrow, Arthur Bell, Evelyn. Helpful at first; their stories shift with the Fracture
 * stage; at stage 3 they turn to face you when you look away; at stage 4 they are porcelain, standing in a line at the
 * front desk, and the register says they died in 1974.
 */
UCLASS()
class KAMRA_API AKamraResident : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraResident();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resident") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resident") TObjectPtr<UStaticMeshComponent> Figure;

	/** 0 Harrow, 1 Arthur, 2 Evelyn (EKamraResident). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident") int32 Resident = 0;
	/** Where they stand at the end: in the lobby, facing the desk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident") FVector GhostLocation = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident") float GhostYaw = 180.0f;

	/** QA/tests: force a stage instead of reading the profile (-1 = profile). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident") int32 StageOverride = -1;

	bool IsGhost() const { return bGhost; }

	virtual void Tick(float DeltaSeconds) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return bPresent; }
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

protected:
	virtual void BeginPlay() override;

private:
	int32 Stage = 0;
	bool bGhost = false;
	bool bPresent = false;
	float Unseen = 0.0f;
	void ApplyLook();
};

/** The hotel talks to you in the hub: telephones, bells, voices. More often, and more personal, as the Fracture deepens. */
UCLASS()
class KAMRA_API AKamraHubVoices : public AActor
{
	GENERATED_BODY()

public:
	AKamraHubVoices();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	float Next = 45.0f;
	int32 Count = 0;
	int32 Stage = 0;
	bool bActive = false;
};

/** Screen-space Fracture: call to make the picture break up for a moment (a reveal, a voice, a stage change). */
struct KAMRA_API FKamraFractureFX
{
	static void Pulse(const UObject* WorldContext, float Strength = 1.0f);
};

/** Night 5 only: a place where the story can end (the front doors - Acceptance; the boiler - The Fire). */
UCLASS()
class KAMRA_API AKamraEndingSpot : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraEndingSpot();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ending") TObjectPtr<UBoxComponent> Volume;
	/** Acceptance or Fire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ending") FName Ending = TEXT("Acceptance");

	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
};

/** Charlotte, in the snow outside the front doors, on the last night. Seen only at the very end. */
UCLASS()
class KAMRA_API AKamraCharlotte : public AActor
{
	GENERATED_BODY()

public:
	AKamraCharlotte();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Charlotte") TObjectPtr<UStaticMeshComponent> Figure;

protected:
	virtual void BeginPlay() override;
};
