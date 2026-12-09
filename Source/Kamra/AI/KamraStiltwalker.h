// KAMRA — the Stiltwalker: a tall, many-jointed stalker. Prototype AI and procedural placeholder body.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AI/KamraWaypointGraph.h"
#include "Gameplay/KamraNoiseSubsystem.h"
#include "KamraStiltwalker.generated.h"

class UStaticMeshComponent;
class USoundBase;
class UMaterialInterface;
class AKamraHidingSpot;

UENUM(BlueprintType)
enum class EKamraCreatureState : uint8
{
	Dormant,
	Patrol,
	Investigate,
	Search,
	Chase,
	Attack
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKamraCreatureStateSignature, EKamraCreatureState, OldState, EKamraCreatureState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKamraCreatureCaughtSignature, AActor*, Victim);

/**
 * Readable, fair stalker:
 *  - Patrol: wanders the waypoint graph, often drifting towards the player's area (stalking) but keeping its distance.
 *  - Investigate: walks to noises it hears (footsteps, doors, thrown bottles, knocks).
 *  - Search: checks nearby rooms and hiding spots, then loses interest.
 *  - Chase: once its awareness fills (seeing the player for a moment), it runs at the player; it loses them after
 *    LoseSightSeconds out of view and searches where they were last seen.
 *  - Attack: within reach, catches the player (the game mode handles death).
 * Hiding works unless the Stiltwalker watched the player get in; a searched spot is found only with SearchFindChance.
 */
UCLASS()
class AKamraStiltwalker : public ACharacter
{
	GENERATED_BODY()

public:
	AKamraStiltwalker();

	// ---- Navigation
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Navigation")
	FKamraWaypointGraph Graph;

	/** Zones the creature may enter (0 is always open). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Navigation")
	TSet<int32> OpenZones;

	// ---- Speeds (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Movement")
	float PatrolSpeed = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Movement")
	float InvestigateSpeed = 270.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Movement")
	float ChaseSpeed = 470.0f;

	// ---- Senses
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses")
	float SightRange = 2000.0f;

	/** Half-angle of the sight cone (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses")
	float SightHalfAngle = 60.0f;

	/** Within this range the player is sensed in any direction (if in line of sight). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses")
	float CloseSenseRange = 220.0f;

	/** With the player's torch off it can only make them out this close (line of sight still needed): switch off,
	    get out of its sight and it loses you. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses")
	float DarkSightRange = 450.0f;

	/** How much slower it becomes aware of a player in the dark (torch off). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses")
	float DarkAwarenessScale = 0.4f;

	/** Seconds of clear sight at 0 m to become fully aware; grows with distance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses")
	float AwarenessTimeNear = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses")
	float AwarenessTimePerMetre = 0.09f;

	/** Multiplier on hearing radii. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses")
	float HearingSensitivity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses")
	float LoseSightSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses")
	float SearchSeconds = 16.0f;

	/** Chance to find a player hiding in a spot it checks (if it did not see them get in). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Senses", meta = (ClampMin = "0", ClampMax = "1"))
	float SearchFindChance = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Combat")
	float AttackRange = 135.0f;

	/** Ambusher style: chase in bursts of this many seconds (0 = continuous)... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Combat")
	float ChaseBurstSeconds = 0.0f;

	/** ...separated by pauses this long (it stops, listens, then lunges again). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Combat")
	float ChaseRestSeconds = 0.0f;

	// ---- Body (modelled parts by asset name under /Game/Kamra/Meshes/Creature; greybox shapes otherwise)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Body")
	FName ArtTorso = TEXT("SM_Stilt_Torso");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Body")
	FName ArtHead = TEXT("SM_Stilt_Head");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Body")
	FName ArtUpper = TEXT("SM_Stilt_LegUpper");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Body")
	FName ArtLower = TEXT("SM_Stilt_LegLower");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Body")
	FName ArtClaw = TEXT("SM_Stilt_Claw");

	/** Uniform scale of the whole body (the Shear is smaller). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Body")
	float BodyScale = 1.0f;

	/** Placeholder mesh that DA_FigureVisuals maps to a realistic body. When it is mapped, the greybox parts are hidden
	 *  and the realistic figure walks in their place (UKamraFigureVisualsSubsystem animates it from our movement). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Body")
	FSoftObjectPath FigureMesh = FSoftObjectPath(TEXT("/Game/Kamra/Meshes/Creature/SM_Stiltwalker_Placeholder.SM_Stiltwalker_Placeholder"));

	// ---- Sounds (soft so a missing file never blocks loading)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Audio")
	TArray<TSoftObjectPtr<USoundBase>> StepSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Audio")
	TSoftObjectPtr<USoundBase> ClickSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Audio")
	TSoftObjectPtr<USoundBase> AlarmSound;

	/** Close-range breathing that tells you it is near (looping, spatialised). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Audio")
	TSoftObjectPtr<USoundBase> BreathLoop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Audio")
	TSoftObjectPtr<USoundBase> ChargeSound;

	/** Skittering limbs while it runs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stiltwalker|Audio")
	TSoftObjectPtr<USoundBase> CrawlLoop;

	UPROPERTY(BlueprintAssignable, Category = "Stiltwalker")
	FKamraCreatureStateSignature OnStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Stiltwalker")
	FKamraCreatureCaughtSignature OnCaughtPlayer;

	// ---- Control (director, tests)
	UFUNCTION(BlueprintCallable, Category = "Stiltwalker")
	void Activate(const FVector& Location);

	UFUNCTION(BlueprintCallable, Category = "Stiltwalker")
	void Deactivate();

	UFUNCTION(BlueprintCallable, Category = "Stiltwalker")
	void Investigate(const FVector& Location);

	/** Become fully aware of the player and chase (finale). */
	UFUNCTION(BlueprintCallable, Category = "Stiltwalker")
	void Hunt();

	UFUNCTION(BlueprintPure, Category = "Stiltwalker")
	EKamraCreatureState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Stiltwalker")
	float GetAwareness() const { return Awareness; }

	/** Target the creature perceives (defaults to player 0's pawn). */
	UPROPERTY(BlueprintReadWrite, Category = "Stiltwalker")
	TObjectPtr<APawn> Target;

	/** Pure perception check, exposed for tests: can this creature see Target right now? */
	bool CanSeeTarget() const;

	/** Awareness gain per second for a target at Distance (cm). */
	float AwarenessRate(float Distance) const;

	/** Drives the brain for DeltaSeconds (called from Tick; tests can call it directly). */
	void Think(float DeltaSeconds);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UFUNCTION()
	void HandleNoise(const FKamraNoiseEvent& Noise);

private:
	void SetState(EKamraCreatureState NewState);
	APawn* ResolveTarget();
	bool MoveAlongPath(float Speed, float DeltaSeconds);
	bool PathTo(const FVector& Destination);
	void MoveDirect(const FVector& Destination, float Speed);
	void PickPatrolGoal();
	void BeginSearch(const FVector& Centre);
	void TickSearch(float DeltaSeconds);
	void OpenDoorsAhead();
	void CatchTarget();
	void PlaySoftSound(const TSoftObjectPtr<USoundBase>& Sound, const FVector& Location, float Volume = 1.0f);
	void FaceTowards(const FVector& Location, float DeltaSeconds);

	// Body
	void BuildBody();
	void AnimateBody(float DeltaSeconds);
	static void PlaceLimb(UStaticMeshComponent* Limb, const FVector& From, const FVector& To, float Radius);
	/** Places an art part that hangs down -Z from its pivot, stretched to reach To. */
	static void PlacePart(UStaticMeshComponent* Part, const FVector& From, const FVector& To, float NativeLength);
	/** Swaps the greybox shapes for the modelled Stiltwalker parts when they have been imported. */
	void ApplyArtBody();

	/** True when the modelled parts are in use. */
	bool bArtBody = false;
	float ArtUpperLength = 70.0f;
	float ArtLowerLength = 227.0f;
	float ArtClawLength = 147.0f;

	UPROPERTY(VisibleAnywhere, Category = "Stiltwalker|Body")
	TObjectPtr<USceneComponent> BodyRoot;

	UPROPERTY(VisibleAnywhere, Category = "Stiltwalker|Audio")
	TObjectPtr<class UAudioComponent> BreathAudio;

	UPROPERTY(VisibleAnywhere, Category = "Stiltwalker|Audio")
	TObjectPtr<class UAudioComponent> CrawlAudio;

	UPROPERTY(VisibleAnywhere, Category = "Stiltwalker|Body")
	TObjectPtr<UStaticMeshComponent> Torso;

	UPROPERTY(VisibleAnywhere, Category = "Stiltwalker|Body")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere, Category = "Stiltwalker|Body")
	TArray<TObjectPtr<UStaticMeshComponent>> LimbParts;

	/** Carries FigureMesh for the realistic body (never rendered itself). */
	UPROPERTY(VisibleAnywhere, Category = "Stiltwalker|Body")
	TObjectPtr<UStaticMeshComponent> Figure;

	/** True when the realistic figure replaces the greybox parts. */
	bool bRealFigure = false;

	EKamraCreatureState State = EKamraCreatureState::Dormant;
	float StateTime = 0.0f;
	float Awareness = 0.0f;
	bool bHadSightLastThink = false;
	FVector LastKnownTargetLocation = FVector::ZeroVector;
	float TimeSinceSeen = 0.0f;

	TArray<FVector> PathPoints;
	int32 PathIndex = 0;
	float IdleTimer = 0.0f;
	float StuckTimer = 0.0f;
	/** Counting down while it is on the service stairs between floors (-1: not on the stairs). */
	float StairTimer = -1.0f;

	FVector SearchCentre = FVector::ZeroVector;
	TArray<TWeakObjectPtr<AKamraHidingSpot>> SpotsToCheck;
	TWeakObjectPtr<AKamraHidingSpot> CheckingSpot;
	float CheckTimer = 0.0f;
	int32 SearchLegs = 0;

	float StepDistance = 0.0f;
	float NextClickTime = 0.0f;
	float WalkPhase = 0.0f;
	float BodySquash = 1.0f;
	FRandomStream Random;
};
