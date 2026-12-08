// KAMRA — the Memory Walk: Voss's great hedge labyrinth north of the hotel (layout, controller and the things in it).
//
// The layout is our own: concentric rings round a clearing (a therapy labyrinth's plan, not a grid), cut into cells and
// carved by a random walk, with loops so you can be headed off and still get round. It is built by KamraBuildHedgeMaze
// (declared in World/KamraTower.h) into L_Hotel when the dev map commandlet runs.
//
// In it:
//  - the Groundskeeper (a Shear) walks the outer rows and hunts you through the maze; he can catch you;
//  - figures that burst out at corners and run at you for a second or two, then are gone (they can never hurt you);
//  - four of Charlotte's things left out in the rows, and the little bolted door at the heart that wants them back;
//  - four ways out of the rings into the outer row, and two gates home.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AI/KamraWaypointGraph.h"
#include "Interaction/Interactable.h"
#include "KamraHedgeMaze.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class USphereComponent;
class UBoxComponent;
class UMaterialInterface;
class UStaticMesh;
class APointLight;
class AKamraStiltwalker;
class AKamraSnowfall;
class AKamraHedgeMaze;

/** The labyrinth's plan: rings of cells round a central clearing. Pure data, no world. */
struct KAMRA_API FKamraPolarMaze
{
	int32 Rings = 12;
	float HeartRadius = 1100.0f; // the clearing in the middle
	float RingWidth = 450.0f;    // one row, hedge to hedge (centre lines)

	TArray<int32> Sectors;   // cells in each ring (16, 32, 64...)
	TArray<int32> FirstCell; // index of (ring, 0)
	TArray<uint8> OpenCW;    // per cell: open to the next cell clockwise (sector + 1)
	TArray<uint8> OpenIn;    // per cell: open to the ring inside it (ring 0: to the heart)
	TArray<uint8> OpenOut;   // per outer-ring cell: open to the outer row (a way out)

	int32 Num() const { return OpenCW.Num(); }
	int32 Cell(int32 Ring, int32 Sector) const { return FirstCell[Ring] + ((Sector % Sectors[Ring]) + Sectors[Ring]) % Sectors[Ring]; }
	int32 RingOf(int32 CellIndex) const;
	int32 SectorOf(int32 CellIndex) const { return CellIndex - FirstCell[RingOf(CellIndex)]; }
	/** The cell inside this one (INDEX_NONE for ring 0). */
	int32 Parent(int32 CellIndex) const;
	float InnerRadius(int32 Ring) const { return HeartRadius + Ring * RingWidth; }
	float OuterRadius() const { return HeartRadius + Rings * RingWidth; }
	/** Angles (radians) the cell spans. */
	void Span(int32 CellIndex, float& A0, float& A1) const;
	FVector2D Centre(int32 CellIndex) const;
	/** Open neighbours (not the heart or the outer row). */
	TArray<int32> Open(int32 CellIndex) const;
	/** Walking distance in cells from Start to every cell (-1 = unreachable). */
	TArray<int32> Distances(int32 Start) const;
	/** Cuts the maze. Loops: share of the remaining walls knocked through afterwards. */
	void Generate(int32 Seed, float Loops, const TArray<float>& ExitAngles, const TArray<float>& HeartAngles);
	/** Outer-ring (or ring-0) cell whose span holds Angle. */
	int32 CellAtAngle(int32 Ring, float Angle) const;
};

/**
 * A figure that waits round a corner, out of sight. The moment you come round and it comes into view close by, it is
 * there, and it runs at you for a second or two. Then it is gone. It never touches you and it cannot hurt you.
 */
UCLASS()
class KAMRA_API AKamraMazeLurker : public AActor
{
	GENERATED_BODY()

public:
	AKamraMazeLurker();

	UPROPERTY(VisibleAnywhere, Category = "Lurker")
	TObjectPtr<USphereComponent> Collision;

	/** Carries BodyMesh while you are near (the figure subsystem swaps in the realistic body). */
	UPROPERTY(VisibleAnywhere, Category = "Lurker")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Placeholder figure mesh (SM_Nurse, SM_HollowGuest_A...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lurker")
	TObjectPtr<UStaticMesh> BodyMesh;

	/** Within this range, coming into view starts the rush. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lurker")
	float TriggerRange = 750.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lurker")
	float RunSpeed = 540.0f;

	/** How long it runs at you (random in this range, seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lurker")
	FVector2D RushSeconds = FVector2D(1.1f, 2.2f);

	/** It is gone before it reaches you: it never comes closer than this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lurker")
	float VanishRange = 140.0f;

	/** Seconds before it waits at its corner again (random in this range). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lurker")
	FVector2D RearmSeconds = FVector2D(50.0f, 110.0f);

	/** Faster rearm and longer rushes once the little door is open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lurker")
	bool bFrenzy = false;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	enum class EPhase : uint8 { Waiting, Rushing, Gone };
	EPhase Phase = EPhase::Waiting;
	FVector Home = FVector::ZeroVector;
	float PhaseTime = 0.0f;
	float RushFor = 1.5f;
	float RearmAt = 0.0f;
	float CheckTimer = 0.0f;
	bool bHadSight = true;
	bool bArmed = false;
	FRandomStream Random;

	bool PlayerInSight(const APawn* Player, float& OutDistance) const;
	void StartRush(const APawn* Player);
	void Vanish();
	void SetArmed(bool bInArmed);
	void PlayAt(const TCHAR* SoundName, float Volume) const;
};

/** One of Charlotte's things, left out in the rows for the walk. */
UCLASS()
class KAMRA_API AKamraMazeKeepsake : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraMazeKeepsake();

	UPROPERTY(VisibleAnywhere, Category = "Keepsake")
	TObjectPtr<UBoxComponent> Volume;

	UPROPERTY(VisibleAnywhere, Category = "Keepsake")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Keepsake")
	FText Prompt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Keepsake")
	FText Line;

	/** The candle left burning beside it (put out when you take it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Keepsake")
	TObjectPtr<APointLight> Candle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Keepsake")
	TObjectPtr<AKamraHedgeMaze> Maze;

	/** Locked away until this puzzle (an AKamraPuzzle in one of the rooms off the outer row) is solved. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Keepsake")
	TObjectPtr<class AKamraPuzzle> Lock;

	UFUNCTION(BlueprintPure, Category = "Keepsake")
	bool IsTaken() const { return bTaken; }

	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return !bTaken && bOut; }
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override { return Prompt; }
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	bool bTaken = false;
	bool bOut = true;
	void SetOut(bool bInOut);
};

/**
 * A telephone on a desk in the snow at the heart of the Walk. It rings (you can follow it through the rows) until you
 * answer. Dr. Voss is on the line, and what he says is a real clue: it goes in your notebook.
 */
UCLASS()
class KAMRA_API AKamraMazePhone : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraMazePhone();

	UPROPERTY(VisibleAnywhere, Category = "Phone")
	TObjectPtr<UBoxComponent> Volume;

	UPROPERTY(VisibleAnywhere, Category = "Phone")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** One strike of the bell; a ring is a fast run of strikes, two seconds on, four off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phone")
	TObjectPtr<class USoundBase> BellSound;

	/** How far the ringing carries (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phone")
	float RingRange = 9000.0f;

	/** The notebook entry the call becomes (FKamraStory::Documents). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phone")
	FName DocumentId = TEXT("MazePhone");

	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	bool bAnswered = false;
	float Cycle = 0.0f;
	float NextStrike = 0.0f;
	int32 Strike = 0;
	UPROPERTY(Transient)
	TObjectPtr<class USoundAttenuation> Attenuation;
};

/** The little wooden door at the heart, bolted on your side. It opens when she has her things back. */
UCLASS()
class KAMRA_API AKamraMazeHeartDoor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraMazeHeartDoor();

	UPROPERTY(VisibleAnywhere, Category = "Heart")
	TObjectPtr<UBoxComponent> Volume;

	/** The door leaf itself (swings open). */
	UPROPERTY(VisibleAnywhere, Category = "Heart")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category = "Heart")
	TObjectPtr<UStaticMeshComponent> Leaf;

	/** The light from the little stairs behind it (dark until it opens). */
	UPROPERTY(VisibleAnywhere, Category = "Heart")
	TObjectPtr<class UPointLightComponent> Glow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Heart")
	TObjectPtr<AKamraHedgeMaze> Maze;

	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return !bOpened; }
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual void Tick(float DeltaSeconds) override;

private:
	bool bOpened = false;
	int32 Tries = 0;
	float OpenAmount = 0.0f;
	FTimerHandle LineTimer;
	int32 NextLine = 0;
	TWeakObjectPtr<AActor> Opener;
	void ShowNextLine();
};

/**
 * The whole labyrinth: its hedges (instanced), the torches, and the direction of what happens in it - when the
 * Groundskeeper comes out into the rows, the snow round you, the keepsakes, the door and the way out.
 */
UCLASS()
class KAMRA_API AKamraHedgeMaze : public AActor
{
	GENERATED_BODY()

public:
	AKamraHedgeMaze();

	UPROPERTY(VisibleAnywhere, Category = "Maze")
	TObjectPtr<UInstancedStaticMeshComponent> Hedges;

	/** Overgrowth on the tops and faces (no collision). */
	UPROPERTY(VisibleAnywhere, Category = "Maze")
	TObjectPtr<UInstancedStaticMeshComponent> Tufts;

	UPROPERTY(VisibleAnywhere, Category = "Maze")
	TObjectPtr<UInstancedStaticMeshComponent> Iron;

	UPROPERTY(VisibleAnywhere, Category = "Maze")
	TObjectPtr<UInstancedStaticMeshComponent> Flames;

	UPROPERTY(VisibleAnywhere, Category = "Maze")
	TObjectPtr<UInstancedStaticMeshComponent> Stone;

	/** Centre of the heart, and the radius of the outer hedge (inside it = in the maze). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maze")
	FVector Centre = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maze")
	float BoundaryRadius = 7300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maze")
	TArray<TObjectPtr<APointLight>> Torches;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maze")
	TObjectPtr<AKamraStiltwalker> Keeper;

	/** Where the Groundskeeper comes out (the outer row). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maze")
	TArray<FVector> KeeperStarts;

	/** Seconds inside before he comes out into the rows. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maze")
	float KeeperGraceSeconds = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maze")
	TArray<TObjectPtr<AKamraMazeLurker>> Lurkers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maze")
	TArray<TObjectPtr<AKamraMazeKeepsake>> Keepsakes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maze")
	TObjectPtr<UMaterialInterface> FlakeMaterial;

	UFUNCTION(BlueprintPure, Category = "Maze")
	int32 NumCollected() const { return Collected; }

	UFUNCTION(BlueprintPure, Category = "Maze")
	int32 NumNeeded() const { return Keepsakes.Num(); }

	UFUNCTION(BlueprintPure, Category = "Maze")
	bool IsHeartOpen() const { return bHeartOpen; }

	UFUNCTION(BlueprintPure, Category = "Maze")
	bool IsInside(const FVector& Location) const { return FVector::Dist2D(Location, Centre) < BoundaryRadius; }

	void OnKeepsakeTaken(AKamraMazeKeepsake* Keepsake, AActor* Taker);
	void OnHeartOpened(AActor* Opener);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	int32 Collected = 0;
	bool bHeartOpen = false;
	bool bEscaped = false;
	bool bWasInside = false;
	bool bEverEntered = false;
	float InsideTime = 0.0f;
	float OutsideTime = 0.0f;
	float FlickerTime = 0.0f;
	TArray<float> TorchBase;
	UPROPERTY()
	TArray<TObjectPtr<AKamraSnowfall>> Snow;
	FIntPoint SnowCell = FIntPoint(MAX_int32, MAX_int32);
	FRandomStream Random;

	void WakeKeeper(bool bHunt);
	void MoveSnow(const FVector& Player);
};
