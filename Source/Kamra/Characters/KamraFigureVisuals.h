// KAMRA — realistic figure replacement.
//
// Every person and creature in the game is still built from a named static mesh ("SM_Attendant", "SM_HollowGuest_A",
// "SM_Waitress", ...), spawned from many places. That mesh keeps doing the gameplay work (collision, line of sight,
// "is it watched", scale, movement). This subsystem finds those components at runtime and, when the data asset
// DA_FigureVisuals maps the mesh name to a realistic actor (a MetaHuman Blueprint, a rigged creature), spawns that
// actor attached in its place and stops the placeholder from rendering. No data asset or no entry = nothing changes.
//
// The replacement is presentation only: no collision, follows the placeholder, and copies its visibility every frame.
// It also animates from the placeholder's motion (idle / walk / run) and carries the "wrong" traits: a collapsed half
// face, a stuttering gait, crawling face-down, freezing while watched, and turning to stare while your back is turned.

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

	/** Or a plain animated mesh (a creature with its own skeleton, e.g. Whisper): used when ActorClass is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	TSoftObjectPtr<class USkeletalMesh> SkeletalMesh;

	/** Extra meshes on the same skeleton that follow SkeletalMesh (clothes, e.g. the nurse's uniform). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure")
	TArray<TSoftObjectPtr<class USkeletalMesh>> SkeletalParts;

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

	// ---- Movement: the placeholder's own motion picks the loop (gameplay code only ever moves the placeholder).

	/** Played while the figure moves (none = keep Pose). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Motion")
	TSoftObjectPtr<UAnimationAsset> WalkPose;

	/** Played while it moves fast (none = WalkPose, faster). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Motion")
	TSoftObjectPtr<UAnimationAsset> RunPose;

	/** Ground speed (cm/s) the walk loop was authored at; the play rate follows the real speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Motion", meta = (ClampMin = "1"))
	float WalkLoopSpeed = 140.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Motion", meta = (ClampMin = "1"))
	float RunLoopSpeed = 380.0f;

	/** Above this speed (cm/s) the run loop plays. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Motion", meta = (ClampMin = "1"))
	float RunAbove = 300.0f;

	// ---- "Something is wrong with them". Chances are rolled once per figure (stable per placeholder actor name).

	/** Chance the left half of the face has collapsed away. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Wrong", meta = (ClampMin = "0", ClampMax = "1"))
	float HalfFaceChance = 0.0f;

	/** Chance it moves wrongly: halts dead mid-motion, then snaps on too fast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Wrong", meta = (ClampMin = "0", ClampMax = "1"))
	float StutterChance = 0.0f;

	/** A real crawl loop (on all fours / dragging itself). Without one a figure never crawls: tipping a walking body
	 *  over just looked like it had fallen and was sliding along the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Motion")
	TSoftObjectPtr<UAnimationAsset> CrawlPose;

	/** Chance, each time it starts moving, that it crawls instead of walking (needs CrawlPose). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Wrong", meta = (ClampMin = "0", ClampMax = "1"))
	float CrawlChance = 0.0f;

	/** While you are not looking it turns to face you, so you always find it staring. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Wrong")
	bool bStareWhenUnseen = false;

	/** Its animation stops dead while you look at it (statue rules). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Wrong")
	bool bFreezeWhenWatched = false;

	/** Idle loop speed: below 1 is slow and heavy, like something only pretending to breathe. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Motion", meta = (ClampMin = "0"))
	float IdleRate = 1.0f;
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

	/** Live replacements at once, nearest the player first: MetaHumans are heavy. Placeholders never render while mapped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure", meta = (ClampMin = "0"))
	int32 MaxLiveFigures = 8;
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

	/** Does the data asset give this placeholder mesh a realistic figure? (Creatures use it to drop their greybox body.) */
	static bool HasFigureFor(const UObject* WorldContext, FName MeshName);

private:
	struct FPlaceholder
	{
		bool bCastShadow = true;
		bool bRenderInMainPass = true;
		bool bRenderInDepthPass = true;
		bool bVisibleInRayTracing = true;
		bool bVisibleInReflectionCaptures = true;
	};

	enum class EMotion : uint8 { Idle, Walk, Run };

	struct FApplied
	{
		TWeakObjectPtr<AActor> Replacement;
		TWeakObjectPtr<class USkeletalMeshComponent> Body;
		TArray<TWeakObjectPtr<class USceneComponent>> Grooms;
		TArray<TWeakObjectPtr<class USkinnedMeshComponent>> Skins;
		bool bNear = true;
		float LodTimer = 0.0f;
		FName MeshName;
		FTransform Offset;
		FVector LastLocation = FVector::ZeroVector;
		float Speed = 0.0f;
		EMotion Motion = EMotion::Idle;
		bool bStutter = false;
		bool bCrawlNow = false;
		bool bOwnBody = false;   // the player's own reflection: walks and stands like a person
		bool bStill = false;     // stands arms down, head on one side (Agnes; tagged KamraFigureStill)
		bool bWatched = false;
		float WatchTimer = 0.0f;
		float StutterTimer = 0.0f;
		float StutterHold = 0.0f;
		float StutterRate = 1.0f;
		float StareYaw = 0.0f;
		FRandomStream Random;
	};

	void OnActorSpawned(AActor* Actor);
	void Hide(UStaticMeshComponent* Component);
	void Restore(UStaticMeshComponent* Component);
	void Apply(UStaticMeshComponent* Component, FName MeshName, const FKamraFigureVisual& Visual);
	void Remove(FApplied& Entry);
	void SyncVisibility(UStaticMeshComponent* Component, AActor* Replacement) const;
	void TickFigure(UStaticMeshComponent* Component, FApplied& Entry, float DeltaSeconds);
	void PlayLoop(FApplied& Entry, const FKamraFigureVisual& Visual, EMotion Motion);
	bool ViewPoint(FVector& Eye, FRotator& View) const;
	bool IsWatched(const UStaticMeshComponent* Component, const FApplied& Entry) const;

	UPROPERTY()
	TObjectPtr<UKamraFigureVisualsData> Data;

	/** Every mapped placeholder seen, with its own render flags (it is hidden while mapped). */
	TMap<TWeakObjectPtr<UStaticMeshComponent>, FPlaceholder> Known;
	TMap<TWeakObjectPtr<UStaticMeshComponent>, FApplied> Applied;
	/** Loaded figure classes. A UPROPERTY so the garbage collector keeps them: a plain map let a class be collected
	 *  once its last figure was retired, and the next spawn of it crashed. */
	UPROPERTY(Transient)
	TMap<FName, TSubclassOf<AActor>> LoadedClasses;
	FDelegateHandle SpawnHandle;
	float SweepTimer = 0.0f;
	bool bWarnedCap = false;
	FRandomStream Random;
};
