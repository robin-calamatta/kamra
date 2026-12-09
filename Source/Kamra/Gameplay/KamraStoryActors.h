// KAMRA — story actors: readable documents, the residents (who turn out to be the missing), and the hotel's voices.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "KamraStoryActors.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

/** Opens a document as a reading page (and records it in your notebook). */
KAMRA_API void KamraReadDocument(const UObject* WorldContext, FName DocumentId);

/** The notebook page (pause menu): your folder and everything you have read. */
KAMRA_API void KamraOpenNotebook(const UObject* WorldContext);

/** A note, cutting or notebook page lying somewhere. Read it; it stays where it is. */
UCLASS()
class KAMRA_API AKamraDocumentPickup : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraDocumentPickup();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Document") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Document") TObjectPtr<UStaticMeshComponent> Paper;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Document") FName DocumentId;
	/** False: the page lies where it is (writing on glass, a card on a door). True: it hides in the nearest drawer, desk, shelf... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Document") bool bStoreInFurniture = true;

	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	/** What you search to find it ("the nightstand drawer"), once it has been hidden. Empty while it lies in the open. */
	const FText& GetHidingPlace() const { return HidingPlace; }

protected:
	virtual void BeginPlay() override;

private:
	void HideInFurniture();
	FText HidingPlace;
	FName SearchSound;
	bool bSearched = false;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Lid;
};

/**
 * One of the people in the hotel: Mr. Harrow, Arthur Bell, Evelyn. Helpful at first; their stories shift with the Fracture
 * stage; at stage 3 they turn to face you when you look away; at stage 4 they are porcelain, standing in a line at the
 * front desk, and the register says they died in 1974.
 */
UCLASS()
class KAMRA_API AKamraResident : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraResident();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resident") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resident") TObjectPtr<UStaticMeshComponent> Figure;
	/** A breath of warm light behind them, so they read as a shape in the dark (never enough to see a face). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resident") TObjectPtr<class UPointLightComponent> Rim;

	/** 0 Harrow, 1 Arthur, 2 Evelyn (EKamraResident). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident") int32 Resident = 0;
	/** Where they stand at the end: in the lobby, facing the desk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident") FVector GhostLocation = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident") float GhostYaw = 180.0f;

	/** QA/tests: force a stage instead of reading the profile (-1 = profile). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resident") int32 StageOverride = -1;

	bool IsGhost() const { return bGhost; }

	virtual void Tick(float DeltaSeconds) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return bPresent; }
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

protected:
	virtual void BeginPlay() override;

private:
	int32 Stage = 0;
	bool bGhost = false;
	bool bPresent = false;
	float Unseen = 0.0f;
	void ApplyLook();
};

/** The hotel talks to you in the hub: telephones, bells, voices. More often, and more personal, as the Fracture deepens. */
UCLASS()
class KAMRA_API AKamraHubVoices : public AActor
{
	GENERATED_BODY()

public:
	AKamraHubVoices();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	float Next = 45.0f;
	int32 Count = 0;
	int32 Stage = 0;
	bool bActive = false;
};

/** Screen-space Fracture: call to make the picture break up for a moment (a reveal, a voice, a stage change). */
struct KAMRA_API FKamraFractureFX
{
	static void Pulse(const UObject* WorldContext, float Strength = 1.0f);
};

/** Night 5 only: a place where the story can end (the front doors - Acceptance; the boiler - The Fire). */
UCLASS()
class KAMRA_API AKamraEndingSpot : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraEndingSpot();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ending") TObjectPtr<UBoxComponent> Volume;
	/** Acceptance or Fire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ending") FName Ending = TEXT("Acceptance");

	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
};

/** Charlotte, in the snow outside the front doors, on the last night. Seen only at the very end. */
UCLASS()
class KAMRA_API AKamraCharlotte : public AActor
{
	GENERATED_BODY()

public:
	AKamraCharlotte();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Charlotte") TObjectPtr<UStaticMeshComponent> Figure;

protected:
	virtual void BeginPlay() override;
};


/**
 * Night 4+: the dinner. Fourteen guests at the long tables, silent, dressed for the evening; at the head, an empty
 * chair with Charlotte's name. Look away, and when you look back every one of them is staring at you. Then, together:
 * "You left her outside." The lights go. When they come back, the room is empty. Once only.
 */
UCLASS()
class KAMRA_API AKamraDinnerScene : public AActor
{
	GENERATED_BODY()

public:
	AKamraDinnerScene();

	/** The dining room, in world space (the scene only plays while you are inside it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dinner") FBox Room = FBox(FVector(1500, -1800, -50), FVector(2900, -1000, 400));
	/** QA: force the scene regardless of the story stage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dinner") bool bForce = false;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Guests;
	enum class EState : uint8 { Off, Waiting, Watching, Dark, Done };
	EState State = EState::Off;
	float Timer = 0.0f;
	float AwayTimer = 0.0f;
};

/**
 * The Bellman (Night 2+, in the hotel). An impossibly tall bell captain in an immaculate uniform. He appears at the far
 * end of whatever you are looking down, rings his bell, and does not move while watched. Look away and he is closer.
 * If he reaches you, the bell rings at your ear, everything goes black, and you are back at the front desk - "returned
 * to your room", as the service orders put it. Never lethal: he is obedience, not death.
 */
UCLASS()
class KAMRA_API AKamraBellman : public AActor
{
	GENERATED_BODY()

public:
	AKamraBellman();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bellman") TObjectPtr<UStaticMeshComponent> Figure;
	/** Seconds between appearances (random in range), shorter on later nights. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bellman") FVector2D Interval = FVector2D(50.0f, 110.0f);
	/** Where he returns you. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bellman") FVector ReturnTo = FVector(0, -150, 100);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bellman") bool bForce = false;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	bool bActive = false;
	bool bPresent = false;
	float Timer = 0.0f;
	float Unseen = 0.0f;
	int32 Stage = 0;
	bool TryAppear(APawn* Pawn);
	void Vanish();
	void Place(const FVector& Floor, const APawn* Pawn);
};

/**
 * The lift at the end of the third-floor corridor. Out of service, at first. From Night 3 it comes when called, and the
 * doors open onto a floor the directory has painted over: Ward C. You stand there a few seconds; then the doors close.
 */
UCLASS()
class KAMRA_API AKamraLift : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraLift();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift") TObjectPtr<UBoxComponent> Volume;
	/** Where the doors open (inside the Ward C room built off the map), facing +Y. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") FVector WardSpot = FVector(0, 11760, 100);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") float WardYaw = 90.0f;
	/** Where you are when the doors close again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") FVector ReturnSpot = FVector(3850, 2650, 100);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") float ReturnYaw = 180.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") float SecondsOnTheWard = 9.0f;
	/** For the floor announcement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift") bool bGoingDown = true;

	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return !bRiding; }
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

private:
	bool bRiding = false;
	int32 Calls = 0;
};

/** Night 2+: wet footprints appear on the floor behind you, following your path, one step behind. Your size. */
UCLASS()
class KAMRA_API AKamraFootprints : public AActor
{
	GENERATED_BODY()

public:
	AKamraFootprints();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footprints") bool bForce = false;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	bool bActive = false;
	bool bCaptioned = false;
	float Next = 60.0f;
	float Sample = 0.0f;
	float Clear = -1.0f;
	TArray<FVector> Path;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Prints;
	void LayTrail();
};

/**
 * Room 312, Night 4 ("Return to Room 312." / "Don't go to Room 312."). It smells of smoke; the cot is soaked;
 * firelight flickers under the door from a corridor that is not on fire; then, far below, a woman screaming in the
 * east wing. Once.
 */
UCLASS()
class KAMRA_API AKamraRoom312Night : public AActor
{
	GENERATED_BODY()

public:
	AKamraRoom312Night();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room312") FBox Room = FBox(FVector(-1150, 1950, -50), FVector(-160, 2480, 400));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room312") FVector Cot = FVector(-400, 2330, 0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room312") FVector Door = FVector(-170, 2200, 20);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room312") bool bForce = false;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	bool bActive = false;
	int32 Beat = -1;
	float Timer = 0.0f;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Glow;
};

/** Keeps a door locked until the story reaches a night (the east wing: "Do not enter", until Night 4). */
UCLASS()
class KAMRA_API AKamraStoryLock : public AActor
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock") TObjectPtr<class AKamraDoor> Door;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock") int32 OpensAtStage = 3;

protected:
	virtual void BeginPlay() override;
};

/**
 * The end of the east wing, Night 4 (once). A woman at the far end of the smoke, her back to you. Close enough, she
 * turns: Evelyn. "You promised you wouldn't leave me here." The walls start to burn; black; you wake in Room 312.
 */
UCLASS()
class KAMRA_API AKamraEastWingEnd : public AActor
{
	GENERATED_BODY()

public:
	AKamraEastWingEnd();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "EastWing") TObjectPtr<UStaticMeshComponent> Figure;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "EastWing") TObjectPtr<class UPointLightComponent> Fire;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "EastWing") FVector WakeSpot = FVector(-650, 2200, 100);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "EastWing") float WakeYaw = 180.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "EastWing") bool bForce = false;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	int32 Beat = -1;
	float Timer = 0.0f;
};

/**
 * Music somewhere in the building (a gramophone in the ballroom, the lounge radio). Nights 1-2 play the clean recording;
 * from Night 3 the warped one, and from Night 4 it drops out now and then, and comes back.
 */
UCLASS()
class KAMRA_API AKamraHotelMusic : public AActor
{
	GENERATED_BODY()

public:
	AKamraHotelMusic();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music") FName CleanTrack = TEXT("MUS_Hotel_Lounge_Loop");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music") FName WarpedTrack = TEXT("MUS_Hotel_Lounge_Warped_Loop");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music") float Radius = 1400.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music") float Volume = 0.45f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Music") TObjectPtr<class UAudioComponent> Player;
	/** Fear warps the music; when it passes, it is itself again. */
	void SetFearful(bool bFearful);
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	int32 Stage = 0;
	float Next = 40.0f;
	bool bSilent = false;
};

/**
 * A guest room that is its own nightmare. Walk in: the door slams and locks behind you, the lamps die, the walls start
 * to bleed and breathe, the furniture lifts off the floor, the person whose night this was speaks - and the room is
 * somewhere else entirely (the room's adventure). Once you have survived it, it is only a room again.
 */
UCLASS()
class KAMRA_API AKamraRoomPassage : public AActor
{
	GENERATED_BODY()

public:
	AKamraRoomPassage();
	/** The inside of the room, from about a metre past the door. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Passage") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Passage") int32 Room = 313;
	/** The room's own door, which shuts behind you. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Passage") TObjectPtr<class AKamraDoor> Door;
	/** The direction from the door into the room (for the bleeding back wall). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Passage") FVector Inward = FVector(0, 1, 0);

	/** Starts the change (the walk-in trigger calls it; QA can too). */
	void Begin();
	bool HasBegun() const { return bBegun; }
	bool IsCleared() const;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION() void OnOverlap(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 Index, bool bSweep, const FHitResult& Hit);
	bool bBegun = false;
	float Elapsed = 0.0f;
	int32 Phase = 0;
	struct FFloating { TWeakObjectPtr<AActor> Actor; FVector Start; FRotator Spin; float Delay; };
	TArray<FFloating> Floating;
	TArray<TWeakObjectPtr<class APointLight>> Lamps;
};

/** A stairwell door: walk the stairs between the ground floor, the third floor and the roof. */
UCLASS()
class KAMRA_API AKamraStairDoor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraStairDoor();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stairs") TObjectPtr<UBoxComponent> Volume;
	/** 0 ground, 1 third, 2 roof, 3 Ward C (the basement). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stairs") int32 Level = 0;
	/** True: this door is inside the stairwell (it lets you out onto its floor). False: a door in the hotel (into the stairwell). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stairs") bool bInStairwell = false;
	/** Story stage from which this door opens (Ward C: 2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stairs") int32 OpensAtStage = 0;
	/** The fire shutter behind it dropped when the power failed: shut until the fuse box is fixed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stairs") bool bNeedsPower = false;
	static AKamraStairDoor* FindWell(const UObject* WorldContext, int32 Level);
	/** Go through: from the hotel into the stairwell, or from the stairwell out onto this floor. */
	void GoThrough();
	/** Where you come out on this floor (in front of the door), and facing where. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stairs") FVector ExitPoint = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stairs") float ExitYaw = 0.0f;
	/** The hotel-side door of a floor. */
	static AKamraStairDoor* FindLevel(const UObject* WorldContext, int32 Level);
	/** Walk to another floor (QA/tests call this directly). */
	void Climb(int32 ToLevel);
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
};
