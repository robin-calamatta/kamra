// KAMRA — realistic figure replacement.
//
// Every person and creature in the game is still built from a named static mesh ("SM_Attendant", "SM_HollowGuest_A",
// "SM_Waitress", ...), spawned from many places. That mesh keeps doing the gameplay work (collision, line of sight,
// "is it watched", scale, movement). This subsystem finds those components at runtime and, when the data asset
// DA_FigureVisuals maps the mesh name to a realistic actor (a MetaHuman Blueprint, a rigged creature), spawns that
// actor attached in its place and stops the placeholder from rendering. No data asset or no entry = nothing changes.
//
// The replacement is presentation only: no collision, follows the placeholder, and copies its visibility every frame.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Subsystems/WorldSubsystem.h"
#include "KamraFigureVisuals.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UAnimationAsset;

/** A prop carried by a realistic figure (e.g. the Shear's blades), attached to a bone or socket of its body. */
USTRUCT(BlueprintType)
struct FKamraFigureAttachment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Bone or socket on the body, e.g. hand_r. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	FName Socket = TEXT("hand_r");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	FTransform Offset;
};

/** How one placeholder mesh is shown for real. */
USTRUCT(BlueprintType)
struct FKamraFigureVisual
{
	GENERATED_BODY()

	/** The realistic actor to show (e.g. the assembled MetaHuman Blueprint BP_MH_Attendant). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	TSoftClassPtr<AActor> ActorClass;

	/** Offset from the placeholder's pivot (placeholders stand on their base, facing +X). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	FTransform Offset;

	/** Use Offset's scale as the world scale, instead of inheriting the placeholder's (often non-uniform) scale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	bool bIgnorePlaceholderScale = true;

	/** Optional pose or idle loop played on the replacement's body (the skeletal mesh named "Body", else the first one). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	TSoftObjectPtr<UAnimationAsset> Pose;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	bool bLoopPose = true;

	/** Random start time in the pose so a crowd of the same figure doesn't move in lockstep. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	bool bRandomisePoseStart = true;

	/** Props attached to the body (no collision). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	TArray<FKamraFigureAttachment> Attachments;
};

/** Placeholder mesh name -> realistic figure. Lives at /Game/Kamra/Characters/DA_FigureVisuals. */
UCLASS(BlueprintType)
class UKamraFigureVisualsData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Key: static mesh asset name, e.g. SM_Attendant, SM_HollowGuest_A_Raised. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	TMap<FName, FKamraFigureVisual> Figures;

	/** Master switch, so the placeholders can be compared quickly in the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	bool bEnabled = true;

	/** Hard cap on live replacements: MetaHumans are heavy and this machine has 16 GB. Extra figures stay placeholders. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure", meta = (ClampMin = "0"))
	int32 MaxLiveFigures = 12;
};

UCLASS()
class UKamraFigureVisualsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* DataPath = TEXT("/Game/Kamra/Characters/DA_FigureVisuals.DA_FigureVisuals");

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return Data != nullptr; }

	/** Re-scan now (call after swapping a figure's mesh if the half-second sweep is too slow). */
	UFUNCTION(BlueprintCallable, Category = "Figure")
	void Refresh();

	int32 NumLiveFigures() const { return Applied.Num(); }

private:
	struct FApplied
	{
		TWeakObjectPtr<AActor> Replacement;
		FName MeshName;
		bool bCastShadow = true;
		bool bRenderInMainPass = true;
		bool bRenderInDepthPass = true;
		bool bVisibleInRayTracing = true;
		bool bVisibleInReflectionCaptures = true;
	};

	void OnActorSpawned(AActor* Actor);
	void ConsiderComponent(UStaticMeshComponent* Component);
	void Apply(UStaticMeshComponent* Component, FName MeshName, const FKamraFigureVisual& Visual);
	void Remove(UStaticMeshComponent* Component, FApplied& Entry, bool bRestorePlaceholder);
	void SyncVisibility(UStaticMeshComponent* Component, AActor* Replacement) const;

	UPROPERTY()
	TObjectPtr<UKamraFigureVisualsData> Data;

	TMap<TWeakObjectPtr<UStaticMeshComponent>, FApplied> Applied;
	TMap<FName, TSubclassOf<AActor>> LoadedClasses;
	FDelegateHandle SpawnHandle;
	float SweepTimer = 0.0f;
	bool bWarnedCap = false;
	FRandomStream Random;
};
