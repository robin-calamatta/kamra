// KAMRA — realistic figure replacement. See the header for the idea.

#include "Characters/KamraFigureVisuals.h"

#include "Animation/AnimationAsset.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimInstance.h"
#include "TimerManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/SkeletalMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "Misc/PackageName.h"
#include "UObject/UObjectIterator.h"

DEFINE_LOG_CATEGORY_STATIC(LogKamraFigures, Log, All);

namespace KamraFigures
{
	constexpr float SweepInterval = 0.5f;
	/** A placeholder that jumps further than this in one frame was placed, not walked (watchers step while unseen). */
	constexpr float TeleportDistance = 60.0f;
	/** Below this ground speed (cm/s) the figure counts as standing. */
	constexpr float MovingAbove = 25.0f;
	/** A live figure is only swapped out for a nearer one when it is this much further away (no flip-flopping). */
	constexpr float SwapHysteresis = 1.25f;

	static FName MeshNameOf(const UStaticMeshComponent* Component)
	{
		const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
		return Mesh ? Mesh->GetFName() : NAME_None;
	}

	static bool IsPlaceholderCandidate(const UStaticMeshComponent* Component)
	{
		// Skip our own replacement actors and anything already torn down.
		return IsValid(Component) && !Component->IsBeingDestroyed() && Component->GetOwner()
			&& !Component->GetOwner()->ActorHasTag(TEXT("KamraFigureReplacement"));
	}

}

bool UKamraFigureVisualsSubsystem::HasFigureFor(const UObject* WorldContext, FName MeshName)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || !(World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE))
	{
		return false;
	}
	const UKamraFigureVisualsSubsystem* Self = World->GetSubsystem<UKamraFigureVisualsSubsystem>();
	if (Self && Self->Data)
	{
		return Self->Data->Figures.Contains(MeshName);
	}
	// Asked before the subsystem's BeginPlay: read the asset directly.
	const FString Package = FPackageName::ObjectPathToPackageName(FString(DataPath));
	if (!FPackageName::DoesPackageExist(Package))
	{
		return false;
	}
	const UKamraFigureVisualsData* Asset = LoadObject<UKamraFigureVisualsData>(nullptr, DataPath);
	return Asset && Asset->bEnabled && Asset->Figures.Contains(MeshName);
}

bool UKamraFigureVisualsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE) && Super::ShouldCreateSubsystem(Outer);
}

void UKamraFigureVisualsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Optional: no asset yet means the game looks exactly as before.
	const FString Package = FPackageName::ObjectPathToPackageName(FString(DataPath));
	if (!FPackageName::DoesPackageExist(Package))
	{
		return;
	}
	Data = LoadObject<UKamraFigureVisualsData>(nullptr, DataPath);
	if (!Data || !Data->bEnabled || Data->Figures.IsEmpty())
	{
		Data = nullptr;
		return;
	}

	Random.Initialize(static_cast<int32>(GetTypeHash(InWorld.GetName())));
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UKamraFigureVisualsSubsystem::OnActorSpawned));
	Refresh();
	UE_LOG(LogKamraFigures, Log, TEXT("Figure visuals: %d mapped, %d placeholders, %d live in %s."), Data->Figures.Num(), Known.Num(), Applied.Num(), *InWorld.GetName());
}

void UKamraFigureVisualsSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	for (TPair<TWeakObjectPtr<UStaticMeshComponent>, FApplied>& Pair : Applied)
	{
		Remove(Pair.Value);
	}
	Applied.Reset();
	Known.Reset();
	Data = nullptr;
	Super::Deinitialize();
}

TStatId UKamraFigureVisualsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UKamraFigureVisualsSubsystem, STATGROUP_Tickables);
}

void UKamraFigureVisualsSubsystem::OnActorSpawned(AActor* Actor)
{
	if (!Data || !Actor || Actor->ActorHasTag(TEXT("KamraFigureReplacement")))
	{
		return;
	}
	// Hide new placeholders at once so the greybox never shows; the sweep decides who gets a body.
	TInlineComponentArray<UStaticMeshComponent*> Components(Actor);
	for (UStaticMeshComponent* Component : Components)
	{
		if (KamraFigures::IsPlaceholderCandidate(Component) && Data->Figures.Contains(KamraFigures::MeshNameOf(Component)))
		{
			Hide(Component);
		}
	}
	SweepTimer = FMath::Min(SweepTimer, 0.05f);
}

void UKamraFigureVisualsSubsystem::Hide(UStaticMeshComponent* Component)
{
	if (Known.Contains(Component))
	{
		return;
	}
	FPlaceholder State;
	State.bCastShadow = Component->CastShadow;
	State.bRenderInMainPass = Component->bRenderInMainPass;
	State.bRenderInDepthPass = Component->bRenderInDepthPass;
	State.bVisibleInRayTracing = Component->bVisibleInRayTracing;
	State.bVisibleInReflectionCaptures = Component->bVisibleInReflectionCaptures;
	Known.Add(Component, State);

	// Stop it rendering, but leave its visibility flags alone: game code uses those to show/hide figures,
	// and they are mirrored onto the replacement every frame.
	Component->SetCastShadow(false);
	Component->SetRenderInMainPass(false);
	Component->SetRenderInDepthPass(false);
	Component->SetVisibleInRayTracing(false);
	Component->bVisibleInReflectionCaptures = false;
	Component->MarkRenderStateDirty();
}

void UKamraFigureVisualsSubsystem::Restore(UStaticMeshComponent* Component)
{
	FPlaceholder State;
	if (!Known.RemoveAndCopyValue(Component, State) || !IsValid(Component))
	{
		return;
	}
	Component->SetCastShadow(State.bCastShadow);
	Component->SetRenderInMainPass(State.bRenderInMainPass);
	Component->SetRenderInDepthPass(State.bRenderInDepthPass);
	Component->SetVisibleInRayTracing(State.bVisibleInRayTracing);
	Component->bVisibleInReflectionCaptures = State.bVisibleInReflectionCaptures;
	Component->MarkRenderStateDirty();
}

bool UKamraFigureVisualsSubsystem::ViewPoint(FVector& Eye, FRotator& View) const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	PC->PlayerCameraManager->GetCameraViewPoint(Eye, View);
	return true;
}

void UKamraFigureVisualsSubsystem::Refresh()
{
	if (!Data)
	{
		return;
	}
	UWorld* World = GetWorld();

	// Placeholders that died or now show an unmapped mesh: drop their figure and let them render again.
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Gone;
	for (const TPair<TWeakObjectPtr<UStaticMeshComponent>, FPlaceholder>& Pair : Known)
	{
		const UStaticMeshComponent* Component = Pair.Key.Get();
		if (!KamraFigures::IsPlaceholderCandidate(Component) || !Data->Figures.Contains(KamraFigures::MeshNameOf(Component)))
		{
			Gone.Add(Pair.Key);
		}
	}
	for (const TWeakObjectPtr<UStaticMeshComponent>& Key : Gone)
	{
		if (FApplied* Entry = Applied.Find(Key))
		{
			Remove(*Entry);
			Applied.Remove(Key);
		}
		if (UStaticMeshComponent* Component = Key.Get())
		{
			Restore(Component);
		}
		Known.Remove(Key);
	}

	// A placeholder that switched to another mapped mesh (e.g. SM_Bellman -> SM_Bellman_Raised) keeps its body when
	// it is the same person, so there is no respawn hitch.
	for (auto It = Applied.CreateIterator(); It; ++It)
	{
		UStaticMeshComponent* Component = It.Key().Get();
		const FName MeshName = KamraFigures::MeshNameOf(Component);
		if (!Component || !It.Value().Replacement.IsValid())
		{
			Remove(It.Value());
			It.RemoveCurrent();
			continue;
		}
		if (MeshName != It.Value().MeshName)
		{
			const FKamraFigureVisual* Visual = Data->Figures.Find(MeshName);
			const FKamraFigureVisual& Was = Data->Figures[It.Value().MeshName];
			if (Visual && Visual->ActorClass.ToSoftObjectPath() == Was.ActorClass.ToSoftObjectPath() && Visual->SkeletalMesh.ToSoftObjectPath() == Was.SkeletalMesh.ToSoftObjectPath())
			{
				It.Value().MeshName = MeshName;
			}
			else
			{
				Remove(It.Value());
				It.RemoveCurrent();
			}
		}
	}

	// Every mapped placeholder in the world, nearest the player first.
	FVector Eye = FVector::ZeroVector;
	FRotator View;
	const bool bHaveEye = ViewPoint(Eye, View);
	TArray<TPair<float, UStaticMeshComponent*>> Candidates;
	for (TObjectIterator<UStaticMeshComponent> It(RF_ClassDefaultObject, /*bIncludeDerivedClasses*/ true, EInternalObjectFlags::Garbage); It; ++It)
	{
		UStaticMeshComponent* Component = *It;
		if (Component->GetWorld() != World || !KamraFigures::IsPlaceholderCandidate(Component)
			|| !Data->Figures.Contains(KamraFigures::MeshNameOf(Component)))
		{
			continue;
		}
		Hide(Component);
		float Distance = bHaveEye ? FVector::Dist(Eye, Component->GetComponentLocation()) : 0.0f;
		// Anything that hunts you (a character: the Stiltwalker, the Shear, the choir, the hollow guests) always gets a
		// body first; otherwise a corridor full of watchers can leave it chasing you unseen.
		if (Cast<ACharacter>(Component->GetOwner()) || Component->GetOwner()->ActorHasTag(TEXT("KamraHunter")))
		{
			Distance *= 0.01f;
		}
		Candidates.Emplace(Distance, Component);
	}
	Candidates.Sort([](const TPair<float, UStaticMeshComponent*>& A, const TPair<float, UStaticMeshComponent*>& B) { return A.Key < B.Key; });

	const int32 Max = Data->MaxLiveFigures;
	const float Cutoff = Candidates.IsValidIndex(Max - 1) ? Candidates[Max - 1].Key : BIG_NUMBER;

	// Drop live figures that are now well behind the nearest Max, to make room for nearer ones.
	for (int32 Index = Max; Index < Candidates.Num(); ++Index)
	{
		if (Candidates[Index].Key > Cutoff * KamraFigures::SwapHysteresis + 200.0f)
		{
			if (FApplied* Entry = Applied.Find(Candidates[Index].Value))
			{
				Remove(*Entry);
				Applied.Remove(Candidates[Index].Value);
			}
		}
	}
	for (const TPair<float, UStaticMeshComponent*>& Candidate : Candidates)
	{
		if (Applied.Contains(Candidate.Value))
		{
			continue;
		}
		if (Applied.Num() >= Max && (Cast<ACharacter>(Candidate.Value->GetOwner()) || Candidate.Value->GetOwner()->ActorHasTag(TEXT("KamraHunter"))))
		{
			// A hunter with no body: retire the farthest live figure that is not one, at once (no hysteresis).
			for (int32 Back = Candidates.Num() - 1; Back >= 0; --Back)
			{
				UStaticMeshComponent* Far = Candidates[Back].Value;
				if (Far != Candidate.Value && !Cast<ACharacter>(Far->GetOwner()) && !Far->GetOwner()->ActorHasTag(TEXT("KamraHunter")))
				{
					if (FApplied* Entry = Applied.Find(Far))
					{
						Remove(*Entry);
						Applied.Remove(Far);
						break;
					}
				}
			}
		}
		if (Applied.Num() >= Max)
		{
			if (!bWarnedCap)
			{
				bWarnedCap = true;
				UE_LOG(LogKamraFigures, Log, TEXT("Figure cap (%d) reached; further figures stay hidden until nearer."), Max);
			}
			break;
		}
		const FName MeshName = KamraFigures::MeshNameOf(Candidate.Value);
		Apply(Candidate.Value, MeshName, Data->Figures[MeshName]);
	}
}

void UKamraFigureVisualsSubsystem::Apply(UStaticMeshComponent* Component, FName MeshName, const FKamraFigureVisual& Visual)
{
	TSubclassOf<AActor> Class;
	if (const TSubclassOf<AActor>* Cached = LoadedClasses.Find(MeshName))
	{
		Class = *Cached;
	}
	else
	{
		Class = Visual.ActorClass.IsNull() && !Visual.SkeletalMesh.IsNull() ? TSubclassOf<AActor>(ASkeletalMeshActor::StaticClass()) : TSubclassOf<AActor>(Visual.ActorClass.LoadSynchronous());
		LoadedClasses.Add(MeshName, Class);
		if (!Class)
		{
			UE_LOG(LogKamraFigures, Warning, TEXT("Figure %s: actor class %s did not load; it stays hidden."),
				*MeshName.ToString(), *Visual.ActorClass.ToString());
		}
	}
	if (!Class)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = Component->GetOwner();
	Params.ObjectFlags |= RF_Transient;
	AActor* Replacement = GetWorld()->SpawnActor<AActor>(Class, Component->GetComponentTransform(), Params);
	if (!Replacement)
	{
		UE_LOG(LogKamraFigures, Warning, TEXT("Figure %s: could not spawn %s."), *MeshName.ToString(), *Class->GetName());
		return;
	}
	Replacement->Tags.Add(TEXT("KamraFigureReplacement"));
	if (ASkeletalMeshActor* Plain = Cast<ASkeletalMeshActor>(Replacement))
	{
		// A creature mesh with its own skeleton and animations.
		USkeletalMeshComponent* Skin = Plain->GetSkeletalMeshComponent();
		Skin->SetMobility(EComponentMobility::Movable);
		Skin->SetSkeletalMeshAsset(Visual.SkeletalMesh.LoadSynchronous());
		Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Skin->SetComponentTickEnabled(true);
		for (const TSoftObjectPtr<USkeletalMesh>& PartMesh : Visual.SkeletalParts)
		{
			if (USkeletalMesh* Loaded = PartMesh.LoadSynchronous())
			{
				USkeletalMeshComponent* Part = NewObject<USkeletalMeshComponent>(Replacement, NAME_None, RF_Transient);
				Part->SetSkeletalMeshAsset(Loaded);
				Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Part->SetupAttachment(Skin);
				Part->RegisterComponent();
				Part->SetLeaderPoseComponent(Skin);
				Replacement->AddInstanceComponent(Part);
			}
		}
	}
	Replacement->SetActorEnableCollision(false);
	Replacement->AttachToComponent(Component, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	if (USceneComponent* Root = Replacement->GetRootComponent())
	{
		Root->SetRelativeLocationAndRotation(Visual.Offset.GetLocation(), Visual.Offset.GetRotation());
		if (Visual.bIgnorePlaceholderScale)
		{
			Root->SetUsingAbsoluteScale(true);
			Root->SetWorldScale3D(Visual.Offset.GetScale3D());
		}
		else
		{
			Root->SetRelativeScale3D(Visual.Offset.GetScale3D());
		}
	}

	// The player's own mirror body must stay invisible to the player, like its placeholder.
	TInlineComponentArray<UPrimitiveComponent*> Primitives(Replacement);
	for (UPrimitiveComponent* Primitive : Primitives)
	{
		Primitive->SetOwnerNoSee(Component->bOwnerNoSee);
		Primitive->SetOnlyOwnerSee(Component->bOnlyOwnerSee);
	}

	TInlineComponentArray<USkeletalMeshComponent*> Skeletal(Replacement);
	USkeletalMeshComponent* Body = nullptr;
	USkeletalMeshComponent* Face = nullptr;
	for (USkeletalMeshComponent* Mesh : Skeletal)
	{
		if (Mesh->GetFName() == TEXT("Body")) { Body = Mesh; }
		if (Mesh->GetFName() == TEXT("Face")) { Face = Mesh; }
	}
	if (ASkeletalMeshActor* Plain = Cast<ASkeletalMeshActor>(Replacement))
	{
		Body = Plain->GetSkeletalMeshComponent(); // its parts follow it
	}
	if (!Body && Skeletal.Num() > 0)
	{
		Body = Skeletal[0];
	}

	FApplied Entry;
	Entry.Replacement = Replacement;
	Entry.Body = Body;
	Entry.MeshName = MeshName;
	Entry.Offset = Visual.Offset;
	Entry.LastLocation = Component->GetComponentLocation();
	// Traits are stable per placeholder actor, so the same figure is always wrong in the same way.
	Entry.Random.Initialize(static_cast<int32>(GetTypeHash(GetNameSafe(Component->GetOwner())) ^ GetTypeHash(MeshName)));
	const bool bOwnBody = Component->bOwnerNoSee; // the player's mirror self stays normal
	Entry.bOwnBody = bOwnBody;
	Entry.bStill = !bOwnBody && (MeshName.ToString().StartsWith(TEXT("SM_BathGhost")) || (Component->GetOwner() && Component->GetOwner()->ActorHasTag(TEXT("KamraFigureStill"))));
	Entry.bStutter = !bOwnBody && Entry.Random.FRand() < Visual.StutterChance;
	const bool bHalfFace = !bOwnBody && Entry.Random.FRand() < Visual.HalfFaceChance;
	Entry.StutterTimer = Entry.Random.FRandRange(0.5f, 3.0f);

	if (bHalfFace && Face)
	{
		// Collapse every left-side facial joint: that half of the face caves in to nothing.
		int32 Hidden = 0;
		for (int32 Bone = 0; Bone < Face->GetNumBones(); ++Bone)
		{
			const FName BoneName = Face->GetBoneName(Bone);
			if (BoneName.ToString().StartsWith(TEXT("FACIAL_L")))
			{
				Face->HideBoneByName(BoneName, PBO_None);
				++Hidden;
			}
		}
		UE_LOG(LogKamraFigures, Log, TEXT("Figure %s on %s: half face (%d joints)."), *MeshName.ToString(), *GetNameSafe(Component->GetOwner()), Hidden);
	}

	// Remember the costly parts so distant figures can drop them (hair grooms; top skeletal LODs).
	TInlineComponentArray<USceneComponent*> Scene(Replacement);
	for (USceneComponent* Part : Scene)
	{
		if (Part->GetClass()->GetName().Contains(TEXT("Groom")))
		{
			Entry.Grooms.Add(Part);
		}
		else if (USkinnedMeshComponent* Skin = Cast<USkinnedMeshComponent>(Part))
		{
			Entry.Skins.Add(Skin);
		}
	}

	PlayLoop(Entry, Visual, EMotion::Idle);

	// A face to go with it: the hotel's people look content or frightened, its creatures look wrong
	// (Tools/MetaHuman/make_face_moods.py; played in the face's DefaultSlot so the head still follows the body).
	if (Face && !bOwnBody)
	{
		const FString Mesh = MeshName.ToString();
		const bool bCreature = Mesh.Contains(TEXT("BathGhost")) || Mesh.Contains(TEXT("Drowned")) || Mesh.Contains(TEXT("Shear")) || Mesh.Contains(TEXT("Clown"))
			|| Mesh.Contains(TEXT("Nurse")) || Mesh.Contains(TEXT("Stilt")) || Mesh.Contains(TEXT("Hollow")) || Mesh.Contains(TEXT("Familiar"));
		const float Roll = Entry.Random.FRand();
		const TCHAR* Mood = bCreature ? (Roll < 0.7f ? TEXT("Scary") : TEXT("Scared")) : (Roll < 0.5f ? TEXT("Content") : TEXT("Scared"));
		const FString Path = FString::Printf(TEXT("/Game/Kamra/Characters/Anims/AS_Kamra_Face_%s.AS_Kamra_Face_%s"), Mood, Mood);
		TWeakObjectPtr<USkeletalMeshComponent> WeakFace(Face);
		auto Start = [WeakFace, Path]()
		{
			USkeletalMeshComponent* F = WeakFace.Get();
			UAnimInstance* Instance = F ? F->GetAnimInstance() : nullptr;
			UAnimSequenceBase* Expression = FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)) ? LoadObject<UAnimSequenceBase>(nullptr, *Path) : nullptr;
			if (Instance && Expression)
			{
				Instance->PlaySlotAnimationAsDynamicMontage(Expression, TEXT("DefaultSlot"), 0.6f, 0.6f, 1.0f, 100000);
			}
		};
		if (UWorld* World = GetWorld())
		{
			FTimerHandle Handle;
			World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda(Start), 0.5f, false); // after the face's anim instance is up
		}
		UE_LOG(LogKamraFigures, Log, TEXT("Figure %s: %s face."), *Mesh, Mood);
	}

	for (const FKamraFigureAttachment& Attachment : Visual.Attachments)
	{
		UStaticMesh* PropMesh = Attachment.Mesh.LoadSynchronous();
		if (!PropMesh || !Body)
		{
			continue;
		}
		UStaticMeshComponent* Prop = NewObject<UStaticMeshComponent>(Replacement, NAME_None, RF_Transient);
		Prop->SetStaticMesh(PropMesh);
		Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Prop->SetupAttachment(Body, Attachment.Socket);
		Prop->SetRelativeTransform(Attachment.Offset);
		Prop->SetOwnerNoSee(Component->bOwnerNoSee);
		Prop->RegisterComponent();
		Replacement->AddInstanceComponent(Prop);
	}

	SyncVisibility(Component, Replacement);
	Applied.Add(Component, Entry);
	UE_LOG(LogKamraFigures, Log, TEXT("Figure %s on %s -> %s at %s (%d live)."), *MeshName.ToString(), *GetNameSafe(Component->GetOwner()),
		*Class->GetName(), *Replacement->GetActorLocation().ToCompactString(), Applied.Num());
}

void UKamraFigureVisualsSubsystem::PlayLoop(FApplied& Entry, const FKamraFigureVisual& Visual, EMotion Motion)
{
	Entry.Motion = Motion;
	USkeletalMeshComponent* Body = Entry.Body.Get();
	if (!Body)
	{
		return;
	}
	UAnimationAsset* Anim = nullptr;
	if (Entry.bOwnBody)
	{
		// Your reflection is just a man in a coat: the plain MetaHuman walk and stand, not the figure's own gait.
		static const TSoftObjectPtr<UAnimationAsset> PlainWalk(FSoftObjectPath(TEXT("/MetaHumanCharacter/Optional/Animation/UEFNAnimPreset/Locomotion/AS_MH_Neutral_Walk_Loop_F.AS_MH_Neutral_Walk_Loop_F")));
		static const TSoftObjectPtr<UAnimationAsset> PlainIdle(FSoftObjectPath(TEXT("/MetaHumanCharacter/Optional/Animation/UEFNAnimPreset/Locomotion/AS_MH_Neutral_Stand_Idle_Loop.AS_MH_Neutral_Stand_Idle_Loop")));
		Anim = (Motion != EMotion::Idle ? PlainWalk : PlainIdle).LoadSynchronous();
	}
	else if (Entry.bStill && Motion == EMotion::Idle)
	{
		// Arms hanging, head over on one side (Tools/MetaHuman/make_still_pose.py).
		static const TSoftObjectPtr<UAnimationAsset> Still(FSoftObjectPath(TEXT("/Game/Kamra/Characters/Anims/AS_Kamra_Stand_HeadTilt.AS_Kamra_Stand_HeadTilt")));
		Anim = Still.LoadSynchronous();
	}
	if (!Anim && Entry.bCrawlNow && Motion != EMotion::Idle) { Anim = Visual.CrawlPose.LoadSynchronous(); }
	if (!Anim && Motion == EMotion::Run) { Anim = Visual.RunPose.LoadSynchronous(); }
	if (!Anim && Motion != EMotion::Idle) { Anim = Visual.WalkPose.LoadSynchronous(); }
	if (!Anim) { Anim = Visual.Pose.LoadSynchronous(); }
	if (!Anim)
	{
		return;
	}
	Body->PlayAnimation(Anim, Visual.bLoopPose || Motion != EMotion::Idle);
	const UAnimSequenceBase* Sequence = Cast<UAnimSequenceBase>(Anim);
	if (Visual.bRandomisePoseStart && Sequence && Sequence->GetPlayLength() > 0.0f)
	{
		Body->SetPosition(Entry.Random.FRandRange(0.0f, Sequence->GetPlayLength()), /*bFireNotifies*/ false);
	}
	Body->SetPlayRate(Motion == EMotion::Idle ? (Entry.bOwnBody ? 1.0f : Visual.IdleRate) : 1.0f);
}

void UKamraFigureVisualsSubsystem::Remove(FApplied& Entry)
{
	if (AActor* Replacement = Entry.Replacement.Get())
	{
		// Not Destroy() here: this runs inside the subsystem's tick, and tearing a MetaHuman down mid-frame (its anim,
		// grooms and rig) crashed the game. Hide it now; the engine destroys it on its own schedule a moment later.
		Replacement->SetActorHiddenInGame(true);
		Replacement->SetActorTickEnabled(false);
		Replacement->SetLifeSpan(0.2f);
		UE_LOG(LogKamraFigures, Verbose, TEXT("Figure %s retired."), *Entry.MeshName.ToString());
	}
	Entry.Replacement.Reset();
}

void UKamraFigureVisualsSubsystem::SyncVisibility(UStaticMeshComponent* Component, AActor* Replacement) const
{
	const bool bShown = Component->IsVisible() && !Component->bHiddenInGame && Component->GetOwner() && !Component->GetOwner()->IsHidden();
	if (Replacement->IsHidden() == bShown)
	{
		Replacement->SetActorHiddenInGame(!bShown);
	}
}

bool UKamraFigureVisualsSubsystem::IsWatched(const UStaticMeshComponent* Component, const FApplied& Entry) const
{
	FVector Eye;
	FRotator View;
	if (!ViewPoint(Eye, View))
	{
		return false;
	}
	// Chest and head height of whatever it is, scaled like the figure (low to the floor while crawling).
	const float Height = 150.0f * Entry.Offset.GetScale3D().Z;
	const FVector Base = Component->GetComponentLocation();
	const FVector Points[2] = {
		Base + FVector(0, 0, Entry.bCrawlNow ? 25.0f : Height),
		Base + FVector(0, 0, Entry.bCrawlNow ? 25.0f : Height * 0.55f) };
	FCollisionQueryParams Params(TEXT("KamraFigureWatched"), false);
	Params.AddIgnoredActor(Component->GetOwner());
	if (const AActor* Replacement = Entry.Replacement.Get())
	{
		Params.AddIgnoredActor(Replacement);
	}
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		Params.AddIgnoredActor(PC->GetPawn());
	}
	const FVector Forward = View.Vector();
	for (const FVector& Point : Points)
	{
		const FVector To = Point - Eye;
		const float Distance = To.Size();
		if (Distance > 5000.0f || FVector::DotProduct(To / FMath::Max(Distance, 1.0f), Forward) < 0.57f) // ~55 degrees
		{
			continue;
		}
		if (!GetWorld()->LineTraceTestByChannel(Eye, Point, ECC_Visibility, Params))
		{
			return true;
		}
	}
	return false;
}

void UKamraFigureVisualsSubsystem::TickFigure(UStaticMeshComponent* Component, FApplied& Entry, float DeltaSeconds)
{
	AActor* Replacement = Entry.Replacement.Get();
	USkeletalMeshComponent* Body = Entry.Body.Get();
	const FKamraFigureVisual* Visual = Data->Figures.Find(Entry.MeshName);
	if (!Replacement || !Body || !Visual || DeltaSeconds <= 0.0f)
	{
		return;
	}

	// Video memory is tight: past about 12 m a figure loses its hair grooms and its two top levels of detail.
	Entry.LodTimer -= DeltaSeconds;
	if (Entry.LodTimer <= 0.0f)
	{
		Entry.LodTimer = 0.5f;
		FVector Eye;
		FRotator View;
		const bool bNear = !ViewPoint(Eye, View) || FVector::DistSquared(Eye, Component->GetComponentLocation()) < FMath::Square(1200.0f);
		if (bNear != Entry.bNear)
		{
			Entry.bNear = bNear;
			for (const TWeakObjectPtr<USceneComponent>& Groom : Entry.Grooms)
			{
				if (USceneComponent* G = Groom.Get()) { G->SetVisibility(bNear); }
			}
			for (const TWeakObjectPtr<USkinnedMeshComponent>& Skin : Entry.Skins)
			{
				if (USkinnedMeshComponent* S = Skin.Get()) { S->SetForcedLOD(bNear ? 0 : 3); } // 0 = automatic; 3 = LOD 2
			}
		}
	}

	// How fast is the placeholder really going? (Ignore teleports: a watcher's step happens while you can't see it.)
	const FVector Location = Component->GetComponentLocation();
	const float Step = FVector::Dist2D(Location, Entry.LastLocation);
	Entry.LastLocation = Location;
	const float RawSpeed = Step > KamraFigures::TeleportDistance ? 0.0f : Step / DeltaSeconds;
	Entry.Speed = FMath::FInterpTo(Entry.Speed, RawSpeed, DeltaSeconds, 6.0f);

	Entry.WatchTimer -= DeltaSeconds;
	if (Entry.WatchTimer <= 0.0f)
	{
		Entry.WatchTimer = 0.1f;
		Entry.bWatched = IsWatched(Component, Entry);
	}

	// The player's mirror self, and figures that just run or stand (hallway events), do no tricks.
	const bool bOwnBody = Component->bOwnerNoSee || (Component->GetOwner() && Component->GetOwner()->ActorHasTag(TEXT("KamraFigurePlain")));
	EMotion Wanted = EMotion::Idle;
	if (Entry.Speed > KamraFigures::MovingAbove && !Visual->WalkPose.IsNull())
	{
		Wanted = (Entry.Speed > Visual->RunAbove && !Visual->RunPose.IsNull() && !Entry.bCrawlNow) ? EMotion::Run : EMotion::Walk;
	}
	if (Wanted != Entry.Motion)
	{
		if (Entry.Motion == EMotion::Idle && Wanted != EMotion::Idle && !bOwnBody)
		{
			// Starting to move: sometimes it drops and goes along the floor instead. It stays down until it next moves.
			Entry.bCrawlNow = !Visual->CrawlPose.IsNull() && Entry.Random.FRand() < Visual->CrawlChance;
		}
		PlayLoop(Entry, *Visual, Wanted);
	}

	// Play rate: follow the ground speed, then the wrongness on top.
	float Rate = Entry.bOwnBody ? 1.0f : Visual->IdleRate;
	if (Entry.Motion == EMotion::Walk) { Rate = FMath::Clamp(Entry.Speed / Visual->WalkLoopSpeed, 0.35f, 2.4f); }
	if (Entry.Motion == EMotion::Run) { Rate = FMath::Clamp(Entry.Speed / Visual->RunLoopSpeed, 0.5f, 2.2f); }
	if (Entry.bStutter && !bOwnBody)
	{
		if (Entry.StutterHold > 0.0f)
		{
			Entry.StutterHold -= DeltaSeconds;
		}
		else
		{
			Entry.StutterRate = 1.0f;
			Entry.StutterTimer -= DeltaSeconds;
			if (Entry.StutterTimer <= 0.0f)
			{
				// Halt dead for a moment, or jerk on too fast.
				const bool bHalt = Entry.Random.FRand() < 0.6f;
				Entry.StutterRate = bHalt ? 0.0f : Entry.Random.FRandRange(2.5f, 3.5f);
				Entry.StutterHold = bHalt ? Entry.Random.FRandRange(0.2f, 0.9f) : Entry.Random.FRandRange(0.12f, 0.3f);
				Entry.StutterTimer = Entry.Random.FRandRange(0.6f, 3.5f);
			}
		}
		Rate *= Entry.StutterRate;
	}
	if (Visual->bFreezeWhenWatched && Entry.bWatched && !bOwnBody)
	{
		Rate = 0.0f;
	}
	Body->SetPlayRate(Rate);

	// Whole-body pose: upright or face-down along the floor; turned to stare only while you look away.
	if (Visual->bStareWhenUnseen && !Entry.bWatched && !bOwnBody)
	{
		FVector Eye;
		FRotator View;
		if (ViewPoint(Eye, View) && FVector::DistSquared2D(Eye, Location) < FMath::Square(4000.0f))
		{
			// The body's front is +Y: yaw to the player, minus the placeholder's yaw, minus 90.
			const float ToPlayer = (Eye - Location).Rotation().Yaw;
			Entry.StareYaw = FRotator::NormalizeAxis(ToPlayer - Component->GetComponentRotation().Yaw - 90.0f - Entry.Offset.Rotator().Yaw);
		}
	}
	FQuat Rotation = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Entry.StareYaw)) * Entry.Offset.GetRotation();
	FVector Offset = Entry.Offset.GetLocation();
	if (USceneComponent* Root = Replacement->GetRootComponent())
	{
		if (!Root->GetRelativeRotation().Quaternion().Equals(Rotation, 1e-4f) || !Root->GetRelativeLocation().Equals(Offset, 0.1f))
		{
			Root->SetRelativeLocationAndRotation(Offset, Rotation);
		}
	}
}

void UKamraFigureVisualsSubsystem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Data)
	{
		return;
	}
	for (TPair<TWeakObjectPtr<UStaticMeshComponent>, FApplied>& Pair : Applied)
	{
		UStaticMeshComponent* Component = Pair.Key.Get();
		AActor* Replacement = Pair.Value.Replacement.Get();
		if (Component && Replacement)
		{
			SyncVisibility(Component, Replacement);
			if (!Replacement->IsHidden())
			{
				TickFigure(Component, Pair.Value, DeltaSeconds);
			}
		}
	}
	SweepTimer -= DeltaSeconds;
	if (SweepTimer <= 0.0f)
	{
		SweepTimer = KamraFigures::SweepInterval;
		Refresh();
	}
}
