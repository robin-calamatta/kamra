// KAMRA — the hotel's puzzles. Different shapes, all woven into the story:
//   the fuses (find three, restore the power: the lifts need it), the boiler (three valves from the chart: the heating),
//   the piano (play Harrow's phrase), the house telephone (dial what you have read), the manager's safe (a date),
//   the stopped clock (the time everything stopped). Solving one reveals documents, and sometimes opens the way on.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "KamraPuzzles.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EKamraPuzzleKind : uint8
{
	Dials,      // set N dials, then try the handle (boiler, safe, clock)
	Melody,     // play a phrase on the keys (the piano)
	Telephone,  // dial a number and listen (the house phone)
	FuseBox     // bring the fuses (the power)
};

UCLASS()
class KAMRA_API AKamraPuzzle : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraPuzzle();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Puzzle") TObjectPtr<UBoxComponent> Volume;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") EKamraPuzzleKind Kind = EKamraPuzzleKind::Dials;
	/** Recorded as a discovery ("Puzzle_<Id>") when solved. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") FName PuzzleId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") FText Title;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") FText Prompt;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") FText Intro;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") FText SolvedText;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") FText WrongText;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") FText ActionLabel;

	/** Dials: labels, ranges and the answer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") TArray<FText> DialLabels;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") TArray<int32> DialMax;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") TArray<int32> Solution;

	/** Documents handed to you when it is solved (read at once, kept in the notebook). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") TArray<FName> RewardDocuments;

	/** Sounds by name (/Game/Kamra/Audio/SFX). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") FName SolvedSound = TEXT("SFX_Door_Unlock");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") FName WrongSound = TEXT("SFX_Door_Locked_Rattle");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Puzzle") FName TickSound = TEXT("SFX_Typewriter_Key");

	/** Hotel puzzles are remembered in the profile; a guest-room nightmare's lock is not (it is rebuilt every visit). */
	bool bRecordDiscovery = true;
	/** Called once when it is solved (the guest-room seals). */
	TFunction<void()> OnSolvedHook;

	bool IsSolved() const;
	static bool IsPuzzleSolved(const UObject* WorldContext, FName Id);
	static FName DiscoveryKey(FName Id) { return FName(*FString::Printf(TEXT("Puzzle_%s"), *Id.ToString())); }

	/** Tests / QA: try an answer directly. */
	bool TryAnswer(const TArray<int32>& Answer);

	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

	/** The telephone's directory: what answers each number (and its voice line key). Exposed for tests. */
	static FText TelephoneAnswer(int32 Number);

protected:
	virtual void BeginPlay() override;

private:
	TArray<int32> Dials;
	TArray<int32> Played;
	bool bSolvedHere = false;
	void OpenDials();
	void OpenMelody();
	void OpenTelephone();
	void OpenFuseBox();
	/** Makes the fuse box impossible to miss: a hazard-yellow frame, MAIN FUSES lettering, three fuse windows, a lever, a red lamp, a caged work light. */
	void DressFuseBox();
	/** The fuse windows show what you have found; the lamp turns from red to a steady warm light once the power is on. */
	void RefreshFuseBox();
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> FuseLamp;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> FuseBulb;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> FuseWindows;
	void Solve();
	void Sound(FName Name, float Vol = 0.8f) const;
	void Refresh();
};

/** One of the three fuses for the box in the service corridor. */
UCLASS()
class KAMRA_API AKamraFuse : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AKamraFuse();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fuse") TObjectPtr<UBoxComponent> Volume;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fuse") TObjectPtr<UStaticMeshComponent> Fuse;
	/** 1, 2 or 3. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse") int32 Index = 1;

	/** Getting at it: each use plays one step (its prompt, what happens, a sound, how loud it is), then the fuse shows. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse") TArray<FText> StepPrompts;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse") TArray<FText> StepTexts;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse") TArray<FName> StepSounds;
	/** Noise radius (cm) per step: loud steps bring the creature. 0 = quiet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse") TArray<float> StepNoise;
	/** A wrong place to look (no fuse): its one step plays every time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse") bool bDecoy = false;

	int32 StepsDone() const { return Step; }

	static FName DiscoveryKey(int32 Index) { return FName(*FString::Printf(TEXT("Fuse_%d"), Index)); }
	static int32 FusesFound(const UObject* WorldContext);

	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;

protected:
	virtual void BeginPlay() override;

private:
	int32 Step = 0;
	bool bTaken = false;
	void PlayStep(int32 Index, AActor* Interactor);
};
