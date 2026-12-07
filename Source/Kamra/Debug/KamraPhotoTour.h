// KAMRA — visual QA: flies a camera through fixed viewpoints and saves a screenshot at each.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KamraPhotoTour.generated.h"

class ACameraActor;

USTRUCT(BlueprintType)
struct FKamraPhotoView
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo Tour")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo Tour")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo Tour")
	FVector LookAt = FVector::ForwardVector;
};

/**
 * Spawned by the `KamraPhotoTour` console command. Waits for shaders to finish compiling, then visits each view,
 * lets lighting settle, and writes Saved/Screenshots/KamraTour/<NN>_<Name>.png (no HUD). Optionally quits afterwards.
 * Run headless-free from the command line:
 *   UnrealEditor.exe Kamra.uproject /Game/Kamra/Maps/L_Hotel -game -windowed -ResX=1600 -ResY=900 -ExecCmds="KamraPhotoTour 1"
 */
UCLASS(NotPlaceable)
class AKamraPhotoTour : public AActor
{
	GENERATED_BODY()

public:
	AKamraPhotoTour();

	/** Viewpoints for L_Dev_Interaction. */
	static TArray<FKamraPhotoView> DevMapViews();

	UPROPERTY(EditAnywhere, Category = "Photo Tour")
	TArray<FKamraPhotoView> Views;

	UPROPERTY(Transient)
	TObjectPtr<class USpotLightComponent> TourTorch;

	/** Seconds to hold each view before capturing (lets Lumen and exposure settle). */
	UPROPERTY(EditAnywhere, Category = "Photo Tour")
	float SettleSeconds = 2.5f;

	UPROPERTY(EditAnywhere, Category = "Photo Tour")
	bool bQuitWhenDone = false;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void ShowView(int32 Index);
	void Finish();

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	int32 Current = INDEX_NONE;
	bool bTitleMode = false;
	float Timer = 0.0f;
	/** How long the tour has been waiting on shader compiles (it gives up at 60 s). */
	float ShaderWait = 0.0f;
	bool bCaptured = false;
};
