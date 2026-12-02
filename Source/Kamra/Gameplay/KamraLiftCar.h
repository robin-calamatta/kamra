// KAMRA — a real lift. Step into the car, choose a floor on the panel, close the doors. The doors are heavy brass: shut,
// they stop anything that is following you (they block movement and sight). Every floor has its own car at its shaft;
// riding moves you from one to the other.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "KamraLiftCar.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UAudioComponent;

UENUM(BlueprintType)
enum class EKamraFloor : uint8
{
	Ground,   // the grand hall
	Third,    // the guest corridor
	Roof,     // the roof
	WardC     // "4": the floor that is not in the building (Night 3+)
};

UCLASS()
class KAMRA_API AKamraLiftCar : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraLiftCar();

	/** Which floor this car serves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") EKamraFloor Floor = EKamraFloor::Ground;

	/** Car size (cm). The doors are on the local X = 0 plane; the car extends along +X. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") float Depth = 220.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") float Width = 200.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") float Height = 250.0f;

	/** Seconds the doors take to close or open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") float DoorSeconds = 1.3f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift") TObjectPtr<UBoxComponent> DoorBlocker;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift") TObjectPtr<UStaticMeshComponent> DoorLeft;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift") TObjectPtr<UStaticMeshComponent> DoorRight;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift") TArray<TObjectPtr<UStaticMeshComponent>> Shell;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift") TObjectPtr<UStaticMeshComponent> Panel;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift") TObjectPtr<class UPointLightComponent> CarLight;

	static FText FloorName(EKamraFloor Floor);
	/** Floors the panel offers tonight (Ward C only from Night 3). */
	static TArray<EKamraFloor> FloorsAvailable(const UObject* WorldContext);
	static AKamraLiftCar* FindCar(const UObject* WorldContext, EKamraFloor Floor);

	bool IsOpen() const { return bOpenTarget; }
	void SetDoors(bool bOpen, bool bInstant = false);
	bool IsInside(const AActor* Actor) const;

	/** Close the doors, travel, and arrive at the other floor's car with the player. */
	void Ride(EKamraFloor Destination);

	virtual void Tick(float DeltaSeconds) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return !bRiding; }
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	bool bOpenTarget = false;
	float DoorAlpha = 0.0f;
	bool bRiding = false;
	void LayOut();
	void OpenPanel();
	void Arrive(const FVector& LocalOffset, float LocalYaw);
};
