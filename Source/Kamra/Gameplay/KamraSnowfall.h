// KAMRA — cheap blizzard: instanced flakes blown through a box. No particle assets needed.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KamraSnowfall.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;

UCLASS()
class AKamraSnowfall : public AActor
{
	GENERATED_BODY()

public:
	AKamraSnowfall();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Snow")
	TObjectPtr<UInstancedStaticMeshComponent> Flakes;

	/** Half-size of the snowing volume (cm), centred on the actor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	FVector Extent = FVector(600.0f, 400.0f, 350.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "1", ClampMax = "4000"))
	int32 FlakeCount = 900;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	FVector Wind = FVector(160.0f, 60.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	FVector2D FallSpeed = FVector2D(90.0f, 220.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	float FlakeSize = 1.4f;

	/** Per-axis stretch of each flake: tall flakes read as falling snow (motion streaks), round dots read as stars. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	FVector FlakeStretch = FVector(1.0f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	TObjectPtr<UMaterialInterface> FlakeMaterial;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	TArray<FVector> Positions;
	TArray<float> Speeds;
	TArray<float> Phases;
	TArray<float> Sizes;   // flake scale: mostly fine powder, a few wet clumps
	TArray<float> Drag;    // how much the wind takes it (small flakes go with the wind, clumps fall straighter)
	TArray<FTransform> Transforms;
	float Time = 0.0f;
	FRandomStream Random;
};
