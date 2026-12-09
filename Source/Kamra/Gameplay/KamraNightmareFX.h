// KAMRA — the things that make a guest room's nightmare wrong to look at:
//   portraits whose eyes follow you (and one that has stopped), walls that bleed, writing that is there when you turn
//   back round, figures that only move while you are not looking, the photographer's flash, a breathing wall, and
//   mirrors that show you (a real planar reflection: a scene capture from the mirrored camera).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "KamraNightmareFX.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UPointLightComponent;
class UAudioComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;

/** Helpers shared by the nightmare actors. */
struct KAMRA_API FKamraNightmare
{
	static UStaticMesh* Shape(const TCHAR* Name);            // Cube, Sphere, Cylinder, Plane (engine basic shapes)
	static UStaticMesh* KitMesh(const TCHAR* Name);          // /Game/Kamra/Meshes/**
	static UMaterialInterface* Mat(const TCHAR* Name);       // /Game/Kamra/Materials/Surfaces/<Name>
	static USoundBase* Sound(const TCHAR* Name);             // /Game/Kamra/Audio/SFX/<Name>
	static UStaticMeshComponent* Part(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Material,
		const FVector& Location, const FVector& Scale, const FRotator& Rotation = FRotator::ZeroRotator);
	/** Is the player's camera looking at this point (within the cone, with a clear line)? */
	static bool PlayerSees(const AActor* Context, const FVector& Point, float CosCone = 0.6f, float MaxDistance = 3000.0f);
	static bool PlayerView(const UObject* Context, FVector& OutLocation, FRotator& OutRotation);
	static UAudioComponent* Loop(AActor* Owner, USoundBase* Sound, float Volume, float Radius);
};

/** A painted portrait. The eyes follow you. One per room may have stopped watching (bClosedEyes): that is the seal. */
UCLASS()
class KAMRA_API AKamraWatchingPortrait : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraWatchingPortrait();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portrait") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portrait") bool bClosedEyes = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portrait") bool bBleeding = false;
	/** Only mirrors can see it (326): to everyone else it is bare wall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portrait") bool bOnlyInMirrors = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portrait") FName SkinMaterial = TEXT("MI_Skin_Human");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portrait") FText Title;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Portrait") int32 Seed = 0;

	virtual void Tick(float DeltaSeconds) override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Head;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Pupils;
	TArray<FVector> PupilRest;
	TArray<TObjectPtr<UStaticMeshComponent>> Tears;
	float TearTop = 1.0f;     // where the tears start (relative to the head pivot)
	bool bPainted = false;    // a real painted face (T_Portrait_*), not the sculpted one
	bool BuildPainted(class UStaticMesh* Cube, class UMaterialInterface* Blood);
	bool bMirrorOnlyApplied = false;
	float Unseen = 0.0f;
	bool bShifted = false;
	float TearGrow = 0.0f;
};

/** Blood running down a wall from the ceiling, pooling on the floor, dripping. Optional writing. */
UCLASS()
class KAMRA_API AKamraBleedingWall : public AActor
{
	GENERATED_BODY()

public:
	AKamraBleedingWall();
	/** Along the wall (local Y), centred on the actor; the actor sits on the wall face at floor level, facing into the room (X). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood") float Width = 220.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood") float Height = 320.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood") int32 Runs = 9;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood") int32 Seed = 0;
	/** How fast it runs (1 = slowly, over a minute or so). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood") float SpeedScale = 1.0f;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	struct FRun { TObjectPtr<UStaticMeshComponent> Mesh; TObjectPtr<UStaticMeshComponent> Bead; float Top = 0.0f; float Length = 0.0f; float Max = 0.0f; float Speed = 0.0f; float Delay = 0.0f; float Width = 0.0f; };
	TArray<FRun> RunList;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pool;
	/** The pool on the floor as a wet decal (M_BloodDecal); without that material, the old flat disc. */
	UPROPERTY(Transient) TObjectPtr<class UDecalComponent> PoolDecal;
	/** Every mesh/decal part, so the garbage collector keeps them (FRun is not reflected). */
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Held;
	float PoolSize = 0.0f;
};

/** Words on a wall in blood. Clues are always there; the rest appear while you are not looking at them. */
UCLASS()
class KAMRA_API AKamraBloodWriting : public AActor
{
	GENERATED_BODY()

public:
	AKamraBloodWriting();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Writing") TObjectPtr<UTextRenderComponent> Text;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Writing") bool bAppearsUnseen = true;
	/** Only visible in the instant of the camera flash (323). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Writing") bool bFlashOnly = false;
	void ShowForFlash(bool bOn);
	/** The words (kept so the letters can be rebuilt when the level loads). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Writing") FText Words;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Writing") float LetterSize = 28.0f;
	/** The patch of wall it must stay inside (cm, centred on the actor): long words wrap, then the letters shrink to fit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Writing") float MaxWidth = 190.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Writing") float MaxHeight = 80.0f;
	/** Words wrapped and letter size fitted to MaxWidth x MaxHeight. */
	static TArray<FString> FitLines(const FString& Words, float MaxWidth, float MaxHeight, float& InOutSize);
	/** Letter quad orientation (set once, matching the engine plane's UVs). */
	static constexpr float GlyphSwapUV = 0.0f;
	static constexpr float GlyphFlipU = 0.0f;
	static constexpr float GlyphFlipV = 0.0f;
	void SetWords(const FText& InWords, float Size);
	/** The order of the letters in T_BloodFont_2K (8 x 8 cells). */
	static int32 GlyphIndex(TCHAR C);
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	bool bShown = false;
	float Seen = 0.0f;
	void BuildLetters();
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Letters;
};

/** A figure standing in a room. While you are not looking it turns to face you, and sometimes it is closer. */
UCLASS()
class KAMRA_API AKamraWatcher : public AActor
{
	GENERATED_BODY()

public:
	AKamraWatcher();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Watcher") TObjectPtr<UStaticMeshComponent> Body;
	/** It never leaves this box (its room) and never comes closer than MinDistance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watcher") FBox Home;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watcher") float MinDistance = 260.0f;
	/** Yaw offset so the mesh's face points along +X (the kit faces -Y: -90). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watcher") float MeshYaw = -90.0f;
	void SetMesh(UStaticMesh* Mesh, UMaterialInterface* Override);
	/** A door opened on it: it turns to you and lifts its hands (or claws) for a moment. */
	void Startle(const FVector& Towards);
	virtual void Tick(float DeltaSeconds) override;

private:
	float Unseen = 0.0f;
	float Cooldown = 2.0f;
	bool bMovedSinceSeen = false;
	float Raised = 0.0f;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> RestMesh;
};

/** A chalk outline on the floor, where a body was found, with the evidence markers beside it. Painted flat on the floor. */
UCLASS()
class KAMRA_API AKamraChalkOutline : public AActor
{
	GENERATED_BODY()

public:
	AKamraChalkOutline();
	/** Which outline (T_ChalkOutline_01..03). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chalk") int32 Variant = 1;
	/** Across the outline (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chalk") float Size = 200.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chalk") int32 FirstMarker = 1;

protected:
	virtual void BeginPlay() override;
};

/** Room 323: the flashgun. Every few seconds the rooms go white, and in the flash someone is standing closer. */
UCLASS()
class KAMRA_API AKamraFlashBulb : public AActor
{
	GENERATED_BODY()

public:
	AKamraFlashBulb();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Flash;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Figure;
	float Next = 8.0f;
	float Lit = 0.0f;
	int32 Count = 0;
};

/** Room 327: a section of wall that breathes. */
UCLASS()
class KAMRA_API AKamraBreathingWall : public AActor
{
	GENERATED_BODY()

public:
	AKamraBreathingWall();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Breath") float Width = 200.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Breath") float Height = 240.0f;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Skin;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Ribs;
	float Time = 0.0f;
};

/**
 * A mirror that shows the room and you in it: when you are near and facing it, a scene capture renders from your
 * camera reflected in the glass. Only the nearest mirror is live; the others fall back to plain silvered glass.
 * Deep in the Fracture the reflection starts to lag behind you.
 */
UCLASS()
class KAMRA_API AKamraMirror : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraMirror();
	/** Glass size (local Y x Z), the actor at the wall face, glass centre, facing +X. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror") FVector2D Size = FVector2D(70.0f, 100.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror") bool bFrame = true;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mirror") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mirror") TArray<FText> Lines;

	virtual void Tick(float DeltaSeconds) override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	bool IsLive() const { return bLive; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Glass;
	UPROPERTY(Transient) TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Target;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LiveMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> DeadMaterial;
	bool bLive = false;
	float Lag = 0.0f;
	int32 DumpFrames = 0;
	int32 Uses = 0;
	void SetLive(bool bOn);
	float Score() const;
};
