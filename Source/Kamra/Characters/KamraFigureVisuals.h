// KAMRA — realistic figure replacement.
//
// Every person and creature in the game is still built from a named static mesh ("SM_Attendant", "SM_HollowGuest_A",
// "SM_Waitress", ...), spawned from many places. That mesh keeps doing the gameplay work (collision, line of sight,
// "is it watched", scale, movement). This subsystem finds those components at runtime and, when the data asset
// DA_FigureVisuals maps the mesh name to a realistic actor (a MetaHuman Blueprint, a rigged creature), spawns that
// actor attached in its place and stops the placeholder from rendering. No data asset or no entry = nothing changes.
//
// The replacement is presentation only: no collision, follows the placeholder, and copies its visibility every frame.
// It also animates from the placeholder's motion: standing and walking calmly with the arms at the sides; running at
// you, or walking at you up close, with the arms reaching out. It carries the "wrong" traits: a collapsed half face,
// crawling face-down (crawlers only), its breathing freezing while watched, and turning to stare while your back is turned.
//
// Nobody appears twice: anonymous figures wear a body from the data asset's Cast that no other visible figure is wearing,
// varied each time it returns (dead skin, sunken sockets, dead eyes, stains, outfit colours, hair, height, face). Named
// people are themselves, once: a second copy in view becomes a stranger. With every body in use a figure stays hidden.
// Each figure has a voice: a word when it first sees you, breath and whispers close by, and something as it comes for you.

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

	// ---- Chasing: arms reaching out for you (Tools/MetaHuman/make_figure_cast.py authors these loops).

	/** Played while it runs (it only runs when it is after you): a run with both arms reaching out. None = RunPose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Motion")
	TSoftObjectPtr<UAnimationAsset> ChasePose;

	/** Played while it walks towards you, close: a walk with the arms reaching out. None = WalkPose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Motion")
	TSoftObjectPtr<UAnimationAsset> StalkPose;

	/** Other standing loops (arms at the sides); each figure picks one, so a room of them never stands alike. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Motion")
	TArray<TSoftObjectPtr<UAnimationAsset>> IdleVariants;

	// ---- Identity: the player should never meet the same person twice.

	/** An anonymous figure (a guest, a nurse, a thing in a corridor): it wears a body from the data asset's Cast that no
	 *  other visible figure is wearing, with its own skin, stains, outfit colours, hair and face. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Identity")
	bool bAnonymous = false;

	/** Cast keys tried first for this role (e.g. the nurse's body for Ward C), before the rest of the Cast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Identity")
	TArray<FName> CastPreference;

	/** Voice set: sounds /Game/Kamra/Audio/SFX/VO_KamraFigure_<Voice>_{Notice,Chase,Idle}<1..3>. None = silent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Identity")
	FName Voice;

	/** Face expressions to pick from (AS_Kamra_Face_<Name>, MetaHuman faces only). Empty = the built-in choice. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Identity")
	TArray<FName> Faces;
};

/** Sounds of one voice set, held so they are not collected. */
USTRUCT()
struct FKamraFigureVoiceSet
{
	GENERATED_BODY()

	UPROPERTY(Transient) TArray<TObjectPtr<class USoundBase>> Notice;
	UPROPERTY(Transient) TArray<TObjectPtr<class USoundBase>> Chase;
	UPROPERTY(Transient) TArray<TObjectPtr<class USoundBase>> Idle;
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

	/** Bodies anonymous figures may wear (keys of Figures, e.g. Cast_Bellman). A body is worn by one visible figure at
	 *  a time; each time it comes back it is varied (skin, blood, outfit colours, hair, face, height, voice pitch). With
	 *  every body in use, further anonymous figures stay hidden rather than show a double. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Figure|Identity")
	TArray<FName> Cast;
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

	enum class EMotion : uint8 { Idle, Walk, Run, Stalk };

	/** Who a placeholder is: the Figures key whose body it wears (its own mesh name, or a Cast key) and which variation. */
	struct FIdentity
	{
		FName Key;
		int32 Variant = 0;
		bool bCast = false;
	};

	struct FApplied
	{
		FIdentity Identity;
		FName BodyKey;           // the body asset (class or mesh path): two visible figures never share one
		FKamraFigureVisual Look; // the role's behaviour on the identity's body
		FVector Velocity = FVector::ZeroVector;
		bool bChasing = false;
		bool bNoticed = false;
		float VoiceCooldown = 0.0f;
		float IdleVoiceTimer = 0.0f;
		float VoicePitch = 1.0f;
		int32 IdlePick = -1;     // which standing loop: -1 = Pose, else IdleVariants[IdlePick]
		// Here and gone: ambient figures vanish once you look away and come back later, closer (Robin, 9 Dec).
		bool bTransient = false;  // not hunters, not the residents you talk to, not scripted runners
		bool bHunter = false;     // a character or KamraHunter: it is never hidden (an unseen killer is unfair)
		bool bGone = false;
		bool bSeen = false;
		bool bBehindDoor = false; // completely hidden by a closed door leaf: never drawn through it
		float GoneTimer = 0.0f;
		float PresentTimer = 0.0f;
		float Lifetime = 30.0f;
		float UnseenTimer = 0.0f;
		float DoorTimer = 0.0f;   // standing in a doorway: after a moment it moves on
		float DoorCheck = 0.0f;
		FVector Approach = FVector::ZeroVector; // world offset of the shown body from its placeholder (closer each return)
		TWeakObjectPtr<class UAudioComponent> VoiceAudio;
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
	void SyncVisibility(UStaticMeshComponent* Component, const FApplied& Entry) const;
	void TickPresence(UStaticMeshComponent* Component, FApplied& Entry, float DeltaSeconds, const FVector& Eye, bool bHaveEye);
	/** Centre of the nearest door within Range (2D, same floor), if any. */
	bool NearDoor(const FVector& Where, float Range, FVector& OutDoor) const;
	bool IsBehindDoor(const UStaticMeshComponent* Component, const FApplied& Entry, const FVector& Eye) const;
	bool MoveOffDoor(UStaticMeshComponent* Component, FApplied& Entry, const FVector& Door, const FVector& Eye);
	bool SpotHidden(const FVector& Spot, const FVector& Eye) const;
	void AddDoor(AActor* Actor);
	void TickFigure(UStaticMeshComponent* Component, FApplied& Entry, float DeltaSeconds);
	void PlayLoop(FApplied& Entry, const FKamraFigureVisual& Visual, EMotion Motion);
	bool ViewPoint(FVector& Eye, FRotator& View) const;
	bool IsWatched(const UStaticMeshComponent* Component, const FApplied& Entry) const;

	// Identity: unique bodies, varied looks, voices.
	static FName BodyKeyOf(const FKamraFigureVisual& Visual);
	bool PickIdentity(UStaticMeshComponent* Component, FName MeshName, const FKamraFigureVisual& Role, FIdentity& Out);
	FKamraFigureVisual MakeLook(const FKamraFigureVisual& Role, const FIdentity& Identity) const;
	void ApplyVariant(AActor* Replacement, FApplied& Entry);
	void TickVoice(UStaticMeshComponent* Component, FApplied& Entry, float DeltaSeconds, float Distance);
	void Say(FApplied& Entry, int32 Kind);
	const FKamraFigureVoiceSet* VoiceSet(FName Voice);

	UPROPERTY()
	TObjectPtr<UKamraFigureVisualsData> Data;

	/** Every mapped placeholder seen, with its own render flags (it is hidden while mapped). */
	TMap<TWeakObjectPtr<UStaticMeshComponent>, FPlaceholder> Known;
	TMap<TWeakObjectPtr<UStaticMeshComponent>, FApplied> Applied;
	/** Loaded figure classes. A UPROPERTY so the garbage collector keeps them: a plain map let a class be collected
	 *  once its last figure was retired, and the next spawn of it crashed. */
	UPROPERTY(Transient)
	TMap<FName, TSubclassOf<AActor>> LoadedClasses;
	/** Every door in the world (actors whose class name says Door) and the centre of its bounds. */
	TArray<TPair<TWeakObjectPtr<AActor>, FVector>> Doors;
	/** Voice sets by name, loaded on first use (a UPROPERTY so the sounds stay loaded). */
	UPROPERTY(Transient)
	TMap<FName, FKamraFigureVoiceSet> Voices;
	/** Who each placeholder was last time it had a body, so walking away and back shows the same person. */
	TMap<TWeakObjectPtr<UStaticMeshComponent>, FIdentity> Remembered;
	/** How often each Cast body has been handed out: the next figure gets the least-worn one, varied by this count. */
	TMap<FName, int32> CastUses;
	FDelegateHandle SpawnHandle;
	float SweepTimer = 0.0f;
	bool bWarnedCap = false;
	FRandomStream Random;
};
