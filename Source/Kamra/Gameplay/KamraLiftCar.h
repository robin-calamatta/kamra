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
	WardC,    // "4": the floor that is not in the building (Night 3+)
	// The guest tower's lift: one shaft at the east end of the guest corridors, a car on every floor (the third-floor
	// car is Third), and a panel with all of them.
	TowerG,   // the tower's ground-floor lift hall
	TowerFirst,
	TowerSecond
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
	/** The tower lift's cars (G, 1, 2, 3 in one shaft): their panel offers every other tower floor. */
	static bool IsTowerFloor(EKamraFloor Floor) { return Floor >= EKamraFloor::TowerG || Floor == EKamraFloor::Third; }
	/** Storey number, for which way the car goes (G = 0, the roof 4, Ward C below the basement). */
	static int32 Storey(EKamraFloor Floor);
	/** What is engraved on the floor's button (L, G, 1, 2, 3, R, 4). */
	static FText ButtonGlyph(EKamraFloor Floor);
	/** Floors the panel offers tonight (Ward C only from Night 3). */
	/** The one place this car goes. */
	static EKamraFloor Destination(EKamraFloor From);
	static TArray<EKamraFloor> FloorsAvailable(const UObject* WorldContext);
	static AKamraLiftCar* FindCar(const UObject* WorldContext, EKamraFloor Floor);
	/** The lifts run on the mains: dead (dark, shut, no bell) until the fuse box is fixed. */
	static bool HasPower(const UObject* WorldContext);
	/** The fuse box calls this: every car lights up, and the ground-floor cars open. */
	static void PowerRestored(const UObject* WorldContext);
	void SetPowered(bool bOn);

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
	/** The car light's working intensity (remembered while the power is off). */
	float CarLightOn = -1.0f;
	void LayOut();
	void OpenPanel();
	void Arrive(const FVector& LocalOffset, float LocalYaw);
};
