// KAMRA — a guest room's night as a chain of stages, each its own puzzle, ending in the memory and the escape.
// See Docs/ROOM_PUZZLES.md. One chain per room (FKamraRoomChains); AKamraRoomChain runs it; its parts are the things
// you use (valves, bells, records, cloches, trays, keys, panels, the dress form...).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "KamraRoomMechanics.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UTextRenderComponent;
class AKamraChainPart;

/** How a stage is solved. */
UENUM()
enum class EKamraStageMode : uint8
{
	Use,    // one thing to do (read the card, reach into the drain, sign the register)
	State,  // set every part to the right setting (valves, dials, the dress, the key hooks)
	Order,  // use the parts in the right order (records, trays, cloches, pins) - wrong and it starts again
	Pick,   // only one of them is right (the panel he is behind, the drift, the bottle) - the wrong ones bite
	Wait    // stand and let it happen (count to twenty while it walks about the room)
};

struct KAMRA_API FKamraPartDef
{
	FText Label;               // what it is ("the second valve")
	FName Mesh;                // kit mesh (a box when missing)
	FVector BoxSize = FVector(40, 40, 60);
	TArray<FText> States;      // State mode: its settings, in the order a use steps through them
	int32 Target = 0;          // State mode: the right setting
	FName Sound;               // played when used
	bool bOnWall = false;      // hangs on a wall (else stands on the floor)
	FText Line;                // said when used (Use/Pick/Order), empty: none
};

struct KAMRA_API FKamraStageDef
{
	EKamraStageMode Mode = EKamraStageMode::Use;
	FText Objective;           // the HUD line while this stage is the one
	FText Intro;               // shown when the stage begins
	FText Done;                // shown when it is solved
	FText Clue;                // written in blood on a wall when the stage begins (may be empty)
	TArray<FKamraPartDef> Parts;
	TArray<int32> Order;       // Order mode: part indices in the right order
	int32 Right = 0;           // Pick mode: the right part
	bool bListen = false;      // Order mode: one more part plays the order (the bells ring, the knocks come)
	FText ListenLabel;
	float MinGap = 0.0f;       // Order mode: seconds that must pass between steps (develop for a count of ten)
	float WaitSeconds = 0.0f;  // Wait mode
	bool bHint = false;        // Pick mode: the right one makes a sound now and then (a giggle, a scratch)
	FName HintSound;
	FText Tip;                 // said if you are stuck: after a minute on the stage, then every minute (three times at most)
	bool bShowRight = false;   // State mode: a part set right settles and glows steady (the keys on their hooks)
	bool bPipeBoard = false;   // State mode: the parts sit in a row on a tiled board on one wall, each one's right setting
	                           // scratched backwards in the grout under it, and a mirror across the room to read it in
};

struct KAMRA_API FKamraChainDef
{
	int32 Room = 0;
	TArray<FKamraStageDef> Stages;
	FText MemoryTitle;         // "Agnes's memory: the knock at the door"
	FText MemoryText;          // what you see when it comes back
	TArray<FName> Tableau;     // the people of that night (kit meshes), standing where they stood
};

struct KAMRA_API FKamraRoomChains
{
	/** The chain for a room (nullptr: the room has none). */
	static const FKamraChainDef* Find(int32 Room);
};

/** Runs a room's chain: which stage you are on, the objective, the memory, and the escape after it. */
UCLASS()
class KAMRA_API AKamraRoomChain : public AActor
{
	GENERATED_BODY()

public:
	AKamraRoomChain();
	int32 Room = 0;
	int32 Stage = 0;
	bool bMemory = false;
	UPROPERTY(Transient) TArray<TObjectPtr<AKamraChainPart>> Parts;

	static AKamraRoomChain* Get(const UObject* WorldContext);
	const FKamraChainDef* Def() const { return FKamraRoomChains::Find(Room); }
	const FKamraStageDef* Current() const;
	bool IsComplete() const { return bMemory; }
	/** The HUD's objective line. */
	FText Objective() const;

	/**
	 * Builds the chain into a generated room: parts on the floor spots and wall spots given (each spot used once),
	 * clue walls, the people of the memory. Spots are (location, yaw facing into the room).
	 */
	static AKamraRoomChain* Build(UWorld* World, int32 Room, TArray<TPair<FVector, float>> FloorSpots, TArray<TPair<FVector, float>> WallSpots, int32 Seed,
		TOptional<TPair<FVector, float>> BoardSpot = TOptional<TPair<FVector, float>>());
	/** True when a room's chain wants a pipe board (a wide free wall, ~250 cm, centred 120 cm up: pass it to Build). */
	static bool WantsBoard(int32 Room);

	/** A part was used. */
	void PartUsed(AKamraChainPart* Part);
	/** QA: solve the current stage. */
	void DebugSolveStage();

	virtual void Tick(float DeltaSeconds) override;

private:
	void BeginStage(int32 Index);
	void BuildBoard(int32 StageIndex, const TPair<FVector, float>& Spot, UMaterialInterface* BoxMat);
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> BoardActors;
	void SolveStage();
	void Remember();
	void PlayOrder();
	int32 OrderProgress = 0;
	float StageTime = 0.0f;
	int32 TipsGiven = 0;
	float LastStepTime = -1000.0f;
	float WaitLeft = -1.0f;
	FVector WaitAt = FVector::ZeroVector;
	int32 WaitSpoken = -1;
	float HintTimer = 0.0f;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> TableauActors;
	TArray<TPair<FVector, float>> ClueWalls;
};

/** One thing you use in a room's chain. */
UCLASS()
class KAMRA_API AKamraChainPart : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraChainPart();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chain") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chain") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chain") TObjectPtr<UPointLightComponent> Glow;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chain") TObjectPtr<UTextRenderComponent> Tag;
	TWeakObjectPtr<AKamraRoomChain> Chain;
	int32 StageIndex = 0;
	int32 PartIndex = INDEX_NONE;   // INDEX_NONE: the Listen part
	int32 Setting = 0;
	bool bDone = false;
	void Setup(const FKamraPartDef& Def, UStaticMesh* Mesh, UMaterialInterface* BoxMat);
	void Flash(float Seconds);
	/** Turns the part into a brass handwheel on a pipe (its spoke stands up when open, lies flat when shut). */
	void MakeValve(UMaterialInterface* Brass);
	/** The label with its current setting ("the second valve - turned left"). */
	FText Describe() const;

	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual void Tick(float DeltaSeconds) override;

	FText Label;
	TArray<FText> States;
	FName Sound;
	FText Line;

private:
	float FlashLeft = 0.0f;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Spoke;
	void PoseSpoke();
};
