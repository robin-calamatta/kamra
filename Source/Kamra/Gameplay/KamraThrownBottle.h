// KAMRA — a thrown glass bottle that shatters and makes a noise creatures investigate.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KamraThrownBottle.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class USoundBase;

UCLASS()
class AKamraThrownBottle : public AActor
{
	GENERATED_BODY()

public:
	AKamraThrownBottle();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bottle")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bottle")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bottle")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bottle")
	TSoftObjectPtr<USoundBase> BreakSound;

	/** How far the shatter carries for creatures (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bottle")
	float NoiseRadius = 2200.0f;

	/** Launches along Direction from the thrower. */
	void Launch(AActor* Thrower, const FVector& Direction, float Speed);

	/** Shatter now: sound, noise event, destroy. */
	UFUNCTION(BlueprintCallable, Category = "Bottle")
	void Shatter();

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

private:
	bool bShattered = false;
};
