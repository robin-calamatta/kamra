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
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture.h"
#include "UI/KamraHUD.h"

#define LOCTEXT_NAMESPACE "KamraFigureVisuals"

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
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		AddDoor(*It);
	}
	Refresh();
	UE_LOG(LogKamraFigures, Log, TEXT("Figure visuals: %d doors, %d mapped, %d placeholders, %d live in %s."), Doors.Num(), Data->Figures.Num(), Known.Num(), Applied.Num(), *InWorld.GetName());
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
	AddDoor(Actor);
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
		Remembered.Remove(Key);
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
			FApplied& Entry = It.Value();
			// Same person: an anonymous figure keeps whoever it is wearing; a named one keeps its own body.
			const bool bSame = Visual && (Entry.Identity.bCast ? Visual->bAnonymous : (!Visual->bAnonymous && BodyKeyOf(*Visual) == Entry.BodyKey));
			if (bSame)
			{
				Entry.MeshName = MeshName;
				const FIdentity Identity = Entry.Identity.bCast ? Entry.Identity : FIdentity{ MeshName, 0, false };
				Entry.Identity = Identity;
				Entry.Look = MakeLook(*Visual, Identity);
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

FName UKamraFigureVisualsSubsystem::BodyKeyOf(const FKamraFigureVisual& Visual)
{
	if (!Visual.ActorClass.IsNull())
	{
		return FName(*Visual.ActorClass.ToString());
	}
	return Visual.SkeletalMesh.IsNull() ? NAME_None : FName(*Visual.SkeletalMesh.ToString());
}

bool UKamraFigureVisualsSubsystem::PickIdentity(UStaticMeshComponent* Component, FName MeshName, const FKamraFigureVisual& Role, FIdentity& Out)
{
	// Bodies already being worn by another visible figure.
	TSet<FName> Worn;
	for (const TPair<TWeakObjectPtr<UStaticMeshComponent>, FApplied>& Pair : Applied)
	{
		if (Pair.Key.Get() != Component && Pair.Value.Replacement.IsValid())
		{
			Worn.Add(Pair.Value.BodyKey);
		}
	}

	if (!Role.bAnonymous)
	{
		// A named figure is itself, unless it is already standing somewhere else in view: then this one is a stranger.
		const FName Own = BodyKeyOf(Role);
		// (Your mirror self, and anything carrying its own props such as the Shear's blades, is always itself.)
		if (Own.IsNone() || !Worn.Contains(Own) || Component->bOwnerNoSee || !Role.Attachments.IsEmpty())
		{
			Out = FIdentity{ MeshName, 0, false };
			return true;
		}
	}
	if (Data->Cast.IsEmpty())
	{
		if (Role.bAnonymous && !Worn.Contains(BodyKeyOf(Role)))
		{
			Out = FIdentity{ MeshName, 0, false };
			return true;
		}
		return false;
	}

	// Walking away and coming back: the same person, if nobody else has put that body on meanwhile.
	if (const FIdentity* Was = Remembered.Find(Component))
	{
		const FKamraFigureVisual* Body = Was->bCast ? Data->Figures.Find(Was->Key) : nullptr;
		if (Body && !Worn.Contains(BodyKeyOf(*Body)))
		{
			Out = *Was;
			return true;
		}
	}

	// Otherwise the least-worn free body (this role's preferred ones first). A crawler needs a body that can crawl.
	const bool bNeedsCrawl = Role.CrawlChance >= 1.0f;
	FName Best;
	int32 BestRank = MAX_int32;
	int32 BestUses = MAX_int32;
	auto Consider = [&](FName Key, int32 Rank)
	{
		const FKamraFigureVisual* Body = Data->Figures.Find(Key);
		if (!Body || BodyKeyOf(*Body).IsNone() || Worn.Contains(BodyKeyOf(*Body)) || (bNeedsCrawl && Body->CrawlPose.IsNull()))
		{
			return;
		}
		const int32 Uses = CastUses.FindRef(Key);
		if (Rank < BestRank || (Rank == BestRank && (Uses < BestUses || (Uses == BestUses && Random.FRand() < 0.5f))))
		{
			Best = Key;
			BestRank = Rank;
			BestUses = Uses;
		}
	};
	for (const FName& Key : Role.CastPreference) { Consider(Key, 0); }
	for (const FName& Key : Data->Cast) { Consider(Key, 1); }
	if (Best.IsNone())
	{
		UE_LOG(LogKamraFigures, Verbose, TEXT("Figure %s on %s: every body is in use; it stays hidden (no doubles)."), *MeshName.ToString(), *GetNameSafe(Component->GetOwner()));
		return false;
	}
	int32& Uses = CastUses.FindOrAdd(Best);
	Out = FIdentity{ Best, Uses, true };
	++Uses;
	Remembered.Add(Component, Out);
	return true;
}

FKamraFigureVisual UKamraFigureVisualsSubsystem::MakeLook(const FKamraFigureVisual& Role, const FIdentity& Identity) const
{
	const FKamraFigureVisual* Body = Identity.bCast && Data ? Data->Figures.Find(Identity.Key) : nullptr;
	if (!Body)
	{
		return Role;
	}
	// The body, its loops, its voice and its faces come from the Cast entry; how it behaves comes from the role.
	FKamraFigureVisual Look = *Body;
	Look.HalfFaceChance = Role.HalfFaceChance;
	Look.StutterChance = Role.StutterChance;
	Look.CrawlChance = Role.CrawlChance;
	Look.bStareWhenUnseen = Role.bStareWhenUnseen;
	Look.bFreezeWhenWatched = Role.bFreezeWhenWatched;
	Look.IdleRate = Role.IdleRate;
	Look.Attachments = Role.Attachments;
	Look.bAnonymous = true;
	if (!Role.Faces.IsEmpty()) { Look.Faces = Role.Faces; }
	if (Role.CrawlChance >= 1.0f)
	{
		// A crawler lies where it is put and goes along the floor: its own lying idle and crawl, on the new body.
		if (!Role.Pose.IsNull()) { Look.Pose = Role.Pose; }
		if (!Role.CrawlPose.IsNull()) { Look.CrawlPose = Role.CrawlPose; }
		Look.IdleVariants.Reset();
	}
	if (Look.Voice.IsNone()) { Look.Voice = Role.Voice; }
	return Look;
}

void UKamraFigureVisualsSubsystem::Apply(UStaticMeshComponent* Component, FName MeshName, const FKamraFigureVisual& Role)
{
	FIdentity Identity;
	if (!PickIdentity(Component, MeshName, Role, Identity))
	{
		return; // every body that could be this figure is already in view: it stays hidden rather than show a double
	}
	const FKamraFigureVisual Visual = MakeLook(Role, Identity);

	TSubclassOf<AActor> Class;
	if (const TSubclassOf<AActor>* Cached = LoadedClasses.Find(Identity.Key))
	{
		Class = *Cached;
	}
	else
	{
		Class = Visual.ActorClass.IsNull() && !Visual.SkeletalMesh.IsNull() ? TSubclassOf<AActor>(ASkeletalMeshActor::StaticClass()) : TSubclassOf<AActor>(Visual.ActorClass.LoadSynchronous());
		LoadedClasses.Add(Identity.Key, Class);
		if (!Class)
		{
			UE_LOG(LogKamraFigures, Warning, TEXT("Figure %s: actor class %s did not load; it stays hidden."),
				*Identity.Key.ToString(), *Visual.ActorClass.ToString());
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
	Entry.Identity = Identity;
	Entry.BodyKey = BodyKeyOf(Visual);
	Entry.Look = Visual;
	Entry.Offset = Visual.Offset;
	Entry.LastLocation = Component->GetComponentLocation();
	// Traits are stable per placeholder actor and identity, so the same figure is always wrong in the same way.
	Entry.Random.Initialize(static_cast<int32>(GetTypeHash(GetNameSafe(Component->GetOwner())) ^ GetTypeHash(MeshName) ^ (Identity.Variant * 7919)));
	Entry.IdlePick = Visual.IdleVariants.IsEmpty() ? -1 : Entry.Random.RandRange(-1, Visual.IdleVariants.Num() - 1);
	Entry.IdleVoiceTimer = Entry.Random.FRandRange(3.0f, 9.0f);
	{
		const AActor* Owner = Component->GetOwner();
		const FString Mesh = MeshName.ToString();
		Entry.bHunter = Cast<ACharacter>(Owner) || (Owner && Owner->ActorHasTag(TEXT("KamraHunter")));
		// Everyone else is here and gone, except the people you talk to, your mirror self and the scripted runners.
		Entry.bTransient = !Entry.bHunter && !Component->bOwnerNoSee && !(Owner && Owner->ActorHasTag(TEXT("KamraFigurePlain")))
			&& !Mesh.StartsWith(TEXT("SM_Res_")) && !Mesh.StartsWith(TEXT("SM_Attendant")) && !Mesh.StartsWith(TEXT("SM_Daniel"));
		Entry.Lifetime = Entry.Random.FRandRange(14.0f, 32.0f);
	}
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

	// Who this one is: skin, stains, outfit colours, hair, height and voice pitch (anonymous figures only).
	ApplyVariant(Replacement, Entry);

	PlayLoop(Entry, Visual, EMotion::Idle);

	// A face to go with it: the hotel's people look content or frightened, its creatures look wrong
	// (Tools/MetaHuman/make_face_moods.py; played in the face's DefaultSlot so the head still follows the body).
	if (Face && !bOwnBody)
	{
		const FString Mesh = MeshName.ToString();
		const bool bCreature = Mesh.Contains(TEXT("BathGhost")) || Mesh.Contains(TEXT("Drowned")) || Mesh.Contains(TEXT("Shear")) || Mesh.Contains(TEXT("Clown"))
			|| Mesh.Contains(TEXT("Nurse")) || Mesh.Contains(TEXT("Stilt")) || Mesh.Contains(TEXT("Hollow")) || Mesh.Contains(TEXT("Familiar"));
		const float Roll = Entry.Random.FRand();
		FString Mood = bCreature ? (Roll < 0.7f ? TEXT("Scary") : TEXT("Scared")) : (Roll < 0.5f ? TEXT("Content") : TEXT("Scared"));
		if (!Visual.Faces.IsEmpty())
		{
			// Each comeback of a body wears a different one of its faces.
			Mood = Visual.Faces[(Entry.Random.RandHelper(Visual.Faces.Num()) + Identity.Variant) % Visual.Faces.Num()].ToString();
		}
		const FString Path = FString::Printf(TEXT("/Game/Kamra/Characters/Anims/AS_Kamra_Face_%s.AS_Kamra_Face_%s"), *Mood, *Mood);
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
		UE_LOG(LogKamraFigures, Log, TEXT("Figure %s as %s (variant %d): %s face."), *Mesh, *Identity.Key.ToString(), Identity.Variant, *Mood);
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

	SyncVisibility(Component, Entry);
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
	else if (Entry.bStill && Motion == EMotion::Idle && !Visual.ActorClass.IsNull())
	{
		// Arms hanging, head over on one side (Tools/MetaHuman/make_still_pose.py; MetaHuman bodies only).
		static const TSoftObjectPtr<UAnimationAsset> Still(FSoftObjectPath(TEXT("/Game/Kamra/Characters/Anims/AS_Kamra_Stand_HeadTilt.AS_Kamra_Stand_HeadTilt")));
		Anim = Still.LoadSynchronous();
	}
	if (!Anim && Entry.bCrawlNow && Motion != EMotion::Idle) { Anim = Visual.CrawlPose.LoadSynchronous(); }
	// After you: a run with the arms reaching out; closing in at a walk: the same arms, walking.
	if (!Anim && Motion == EMotion::Run) { Anim = Visual.ChasePose.LoadSynchronous(); }
	if (!Anim && Motion == EMotion::Run) { Anim = Visual.RunPose.LoadSynchronous(); }
	if (!Anim && Motion == EMotion::Stalk) { Anim = Visual.StalkPose.LoadSynchronous(); }
	// Otherwise a calm walk, arms at the sides.
	if (!Anim && Motion != EMotion::Idle) { Anim = Visual.WalkPose.LoadSynchronous(); }
	if (!Anim && Visual.IdleVariants.IsValidIndex(Entry.IdlePick)) { Anim = Visual.IdleVariants[Entry.IdlePick].LoadSynchronous(); }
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

void UKamraFigureVisualsSubsystem::SyncVisibility(UStaticMeshComponent* Component, const FApplied& Entry) const
{
	AActor* Replacement = Entry.Replacement.Get();
	if (!Replacement)
	{
		return;
	}
	const bool bShown = Component->IsVisible() && !Component->bHiddenInGame && Component->GetOwner() && !Component->GetOwner()->IsHidden()
		&& !Entry.bGone && !Entry.bBehindDoor;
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
	const FVector Base = Component->GetComponentLocation() + Entry.Approach;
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
	const FKamraFigureVisual* Visual = &Entry.Look; // the role's behaviour on whoever it is wearing
	if (!Replacement || !Body || DeltaSeconds <= 0.0f)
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
	const FVector Moved = FVector(Location.X - Entry.LastLocation.X, Location.Y - Entry.LastLocation.Y, 0.0f);
	const float Step = Moved.Size();
	Entry.LastLocation = Location;
	const bool bTeleport = Step > KamraFigures::TeleportDistance;
	const float RawSpeed = bTeleport ? 0.0f : Step / DeltaSeconds;
	// Quick to notice a figure breaking into a run (a lurker's rush lasts a second or two), slow to settle.
	Entry.Speed = FMath::FInterpTo(Entry.Speed, RawSpeed, DeltaSeconds, RawSpeed > Entry.Speed ? 14.0f : 6.0f);
	Entry.Velocity = FMath::VInterpTo(Entry.Velocity, bTeleport ? FVector::ZeroVector : Moved / DeltaSeconds, DeltaSeconds, 8.0f);

	Entry.WatchTimer -= DeltaSeconds;
	if (Entry.WatchTimer <= 0.0f)
	{
		Entry.WatchTimer = 0.1f;
		Entry.bWatched = IsWatched(Component, Entry);
	}

	// The player's mirror self, and figures that just run or stand (hallway events), do no tricks.
	const bool bOwnBody = Component->bOwnerNoSee || (Component->GetOwner() && Component->GetOwner()->ActorHasTag(TEXT("KamraFigurePlain")));
	FVector Eye = FVector::ZeroVector;
	FRotator View;
	const bool bHaveEye = ViewPoint(Eye, View);
	const float Distance = bHaveEye ? FVector::Dist2D(Eye, Location) : BIG_NUMBER;

	// Standing: arms at the sides. Walking about: a calm walk, arms at the sides. Running (only ever after you, or
	// rushing past): arms reaching out. Walking towards you, close: arms reaching out too.
	EMotion Wanted = EMotion::Idle;
	if (Entry.Speed > KamraFigures::MovingAbove && !Visual->WalkPose.IsNull())
	{
		const bool bCanRun = !Visual->RunPose.IsNull() || !Visual->ChasePose.IsNull();
		Wanted = (Entry.Speed > Visual->RunAbove && bCanRun && !Entry.bCrawlNow) ? EMotion::Run : EMotion::Walk;
	}
	if (Wanted == EMotion::Walk && !Entry.bOwnBody && !Entry.bCrawlNow && !Visual->StalkPose.IsNull() && bHaveEye)
	{
		const FVector ToPlayer = (Eye - Location).GetSafeNormal2D();
		const float Towards = FVector::DotProduct(Entry.Velocity.GetSafeNormal2D(), ToPlayer);
		// Hysteresis, so a figure that drifts across your path does not flap its arms up and down.
		Entry.bChasing = Distance < 1600.0f && Towards > (Entry.bChasing ? 0.35f : 0.75f);
		if (Entry.bChasing) { Wanted = EMotion::Stalk; }
	}
	else
	{
		Entry.bChasing = Wanted == EMotion::Run;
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
	if (Entry.Motion == EMotion::Walk || Entry.Motion == EMotion::Stalk) { Rate = FMath::Clamp(Entry.Speed / Visual->WalkLoopSpeed, 0.35f, 2.4f); }
	if (Entry.Motion == EMotion::Run) { Rate = FMath::Clamp(Entry.Speed / Visual->RunLoopSpeed, 0.5f, 2.2f); }
	if (Entry.bStutter && !bOwnBody && Entry.Motion == EMotion::Idle)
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
	// Statue rules, standing only: frozen mid-stride while still sliding along looked like a mannequin on wheels.
	if (Visual->bFreezeWhenWatched && Entry.bWatched && !bOwnBody && Entry.Motion == EMotion::Idle)
	{
		Rate = 0.0f;
	}
	Body->SetPlayRate(Rate);

	// Whole-body pose: upright or face-down along the floor; turned to stare only while you look away.
	if (Entry.Motion != EMotion::Idle)
	{
		// Moving: face where it is going (turning to stare while walking made it walk sideways).
		Entry.StareYaw = FMath::FInterpTo(Entry.StareYaw, 0.0f, DeltaSeconds, 8.0f);
	}
	else if (Visual->bStareWhenUnseen && !Entry.bWatched && !bOwnBody && bHaveEye && Distance < 4000.0f)
	{
		// The body's front is +Y: yaw to the player, minus the placeholder's yaw, minus 90.
		const float ToPlayer = (Eye - Location).Rotation().Yaw;
		Entry.StareYaw = FRotator::NormalizeAxis(ToPlayer - Component->GetComponentRotation().Yaw - 90.0f - Entry.Offset.Rotator().Yaw);
	}
	FQuat Rotation = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Entry.StareYaw)) * Entry.Offset.GetRotation();
	TickPresence(Component, Entry, DeltaSeconds, Eye, bHaveEye);
	// Where it is shown: its placeholder, or a few steps closer to you since it was last seen.
	FVector Offset = Entry.Offset.GetLocation() + Component->GetComponentTransform().InverseTransformVector(Entry.Approach);
	if (USceneComponent* Root = Replacement->GetRootComponent())
	{
		if (!Root->GetRelativeRotation().Quaternion().Equals(Rotation, 1e-4f) || !Root->GetRelativeLocation().Equals(Offset, 0.1f))
		{
			Root->SetRelativeLocationAndRotation(Offset, Rotation);
		}
	}

	TickVoice(Component, Entry, DeltaSeconds, Distance);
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
			// Ticked while we hide it ourselves too (gone, behind a door), so it can come back.
			const bool bPlaceholderShown = Component->IsVisible() && !Component->bHiddenInGame && Component->GetOwner() && !Component->GetOwner()->IsHidden();
			if (bPlaceholderShown)
			{
				TickFigure(Component, Pair.Value, DeltaSeconds);
			}
			SyncVisibility(Component, Pair.Value);
		}
	}
	SweepTimer -= DeltaSeconds;
	if (SweepTimer <= 0.0f)
	{
		SweepTimer = KamraFigures::SweepInterval;
		Refresh();
	}
}

// ================================================================ identity: varied looks

namespace KamraFigures
{
	static bool HasVector(const UMaterialInterface* Material, const TCHAR* Name)
	{
		FLinearColor Value;
		return Material && Material->GetVectorParameterValue(FHashedMaterialParameterInfo(FName(Name)), Value);
	}

	static bool HasScalar(const UMaterialInterface* Material, const TCHAR* Name)
	{
		float Value = 0.0f;
		return Material && Material->GetScalarParameterValue(FHashedMaterialParameterInfo(FName(Name)), Value);
	}

	static bool HasTexture(const UMaterialInterface* Material, const TCHAR* Name)
	{
		UTexture* Value = nullptr;
		return Material && Material->GetTextureParameterValue(FHashedMaterialParameterInfo(FName(Name)), Value);
	}

	static UTexture* Stain(const TCHAR* Kind, int32 Number)
	{
		const FString Path = FString::Printf(TEXT("/Game/Kamra/Textures/T_Stain_%s_%02d.T_Stain_%s_%02d"), Kind, Number, Kind, Number);
		return FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)) ? LoadObject<UTexture>(nullptr, *Path) : nullptr;
	}
}

void UKamraFigureVisualsSubsystem::ApplyVariant(AActor* Replacement, FApplied& Entry)
{
	if (!Replacement || !Entry.Identity.bCast)
	{
		return; // named people look as they were made
	}
	FRandomStream V(static_cast<int32>(HashCombine(GetTypeHash(Entry.Identity.Key), GetTypeHash(Entry.Identity.Variant * 7919 + 13))));
	const int32 Variant = Entry.Identity.Variant;

	// Height: nobody is quite the same size twice.
	if (Variant > 0)
	{
		const float Grow = V.FRandRange(0.93f, 1.07f);
		Entry.Offset.SetScale3D(Entry.Offset.GetScale3D() * Grow);
		if (USceneComponent* Root = Replacement->GetRootComponent())
		{
			if (Root->IsUsingAbsoluteScale()) { Root->SetWorldScale3D(Entry.Offset.GetScale3D()); }
			else { Root->SetRelativeScale3D(Entry.Offset.GetScale3D()); }
		}
	}
	Entry.VoicePitch = Variant == 0 ? 1.0f : V.FRandRange(0.86f, 1.08f);

	// Skin: every anonymous figure is dead in some way. Multiply on the baked colour, and on the blood under the skin.
	struct FSkin { FLinearColor Colour; FLinearColor Scatter; float Socket; };
	static const FSkin Skins[] = {
		{ FLinearColor(0.80f, 0.80f, 0.84f), FLinearColor(0.45f, 0.45f, 0.52f), 0.55f },   // pallid, bloodless
		{ FLinearColor(0.66f, 0.70f, 0.76f), FLinearColor(0.30f, 0.30f, 0.42f), 0.45f },   // dead, blue-grey
		{ FLinearColor(0.58f, 0.70f, 0.74f), FLinearColor(0.28f, 0.40f, 0.52f), 0.40f },   // drowned, waxy green
		{ FLinearColor(0.70f, 0.60f, 0.66f), FLinearColor(0.42f, 0.25f, 0.40f), 0.35f },   // bruised, mottled
		{ FLinearColor(0.62f, 0.62f, 0.60f), FLinearColor(0.25f, 0.25f, 0.25f), 0.30f },   // ash, long dead
	};
	const FSkin& Skin = Skins[(GetTypeHash(Entry.Identity.Key) + Variant * 3) % UE_ARRAY_COUNT(Skins)];

	// Clothes: period colours, all dark, dirty; old blood or fresh, tears and grime in different places each time.
	static const FLinearColor Cloth[] = {
		FLinearColor(0.05f, 0.012f, 0.012f), FLinearColor(0.012f, 0.014f, 0.03f), FLinearColor(0.03f, 0.032f, 0.018f),
		FLinearColor(0.045f, 0.03f, 0.016f), FLinearColor(0.02f, 0.035f, 0.032f), FLinearColor(0.012f, 0.012f, 0.013f),
		FLinearColor(0.22f, 0.2f, 0.16f), FLinearColor(0.035f, 0.02f, 0.03f), FLinearColor(0.08f, 0.055f, 0.02f),
	};
	const FLinearColor Top = Cloth[V.RandHelper(UE_ARRAY_COUNT(Cloth))];
	const FLinearColor Bottom = Cloth[V.RandHelper(UE_ARRAY_COUNT(Cloth))] * 0.6f;
	const int32 Graphic = V.RandRange(0, 3);   // 0 = none
	const int32 Tile = V.RandRange(1, 2);
	const float GraphicStrength = V.FRandRange(0.6f, 1.0f);
	const float TileStrength = V.FRandRange(0.3f, 1.0f);
	const bool bWet = V.FRand() < 0.25f;
	static const FLinearColor Fresh(0.16f, 0.004f, 0.004f), Old(0.06f, 0.022f, 0.01f), Torn(0.008f, 0.006f, 0.006f), Grime(0.035f, 0.028f, 0.02f);

	const int32 EyeKind = (GetTypeHash(Entry.Identity.Key) / 7 + Variant) % 4;
	int32 SkinSlots = 0, ClothSlots = 0, EyeSlots = 0;
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(Replacement);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			UMaterialInterface* Material = Mesh->GetMaterial(Slot);
			if (!Material)
			{
				continue;
			}
			const FString SlotName = Mesh->GetMaterialSlotNames().IsValidIndex(Slot) ? Mesh->GetMaterialSlotNames()[Slot].ToString() : FString();
			if (KamraFigures::HasVector(Material, TEXT("Basecolor Global Multiply Post-Bake")))
			{
				UMaterialInstanceDynamic* Dynamic = Mesh->CreateDynamicMaterialInstance(Slot, Material);
				Dynamic->SetVectorParameterValue(TEXT("Basecolor Global Multiply Post-Bake"), Skin.Colour);
				Dynamic->SetVectorParameterValue(TEXT("Scatter Color Global Multiply (PT) Post-Bake"), Skin.Scatter);
				// Sunken: the hollows of the face (eye sockets, under the cheekbones, the mouth) go dark.
				Dynamic->SetVectorParameterValue(TEXT("Basecolor Concavity Color Multiply"), FLinearColor(Skin.Socket, Skin.Socket * 0.9f, Skin.Socket * 0.95f));
				++SkinSlots;
				continue;
			}
			if (KamraFigures::HasScalar(Material, TEXT("Cloudy Eye Intensity")))
			{
				// Dead eyes, a different death each time: milky, bloodshot, blown black, or the colour gone out of them.
				UMaterialInstanceDynamic* Dynamic = Mesh->CreateDynamicMaterialInstance(Slot, Material);
				switch (EyeKind)
				{
				case 0: // milky, clouded over
					Dynamic->SetScalarParameterValue(TEXT("Cloudy Eye Intensity"), 1.0f);
					Dynamic->SetScalarParameterValue(TEXT("Cloudy Eye Size"), 1.0f);
					Dynamic->SetVectorParameterValue(TEXT("Cloudy Eye Color"), FLinearColor(0.55f, 0.57f, 0.58f));
					Dynamic->SetVectorParameterValue(TEXT("Sclera Color Multiply"), FLinearColor(0.7f, 0.68f, 0.62f));
					break;
				case 1: // bloodshot, raw
					Dynamic->SetScalarParameterValue(TEXT("Sclera Irritation Veins Opacity"), 1.0f);
					Dynamic->SetScalarParameterValue(TEXT("Sclera Irritation Area Size"), 1.0f);
					Dynamic->SetVectorParameterValue(TEXT("Scela Irriration Bloodshot Color (Mult)"), FLinearColor(0.6f, 0.02f, 0.02f));
					Dynamic->SetVectorParameterValue(TEXT("Sclera Color Multiply"), FLinearColor(0.75f, 0.32f, 0.3f));
					break;
				case 2: // blown pupils: all black
					Dynamic->SetScalarParameterValue(TEXT("Pupil Dilation"), 1.0f);
					Dynamic->SetVectorParameterValue(TEXT("Iris Color Multiply"), FLinearColor(0.02f, 0.02f, 0.02f));
					Dynamic->SetVectorParameterValue(TEXT("Sclera Color Multiply"), FLinearColor(0.5f, 0.48f, 0.44f));
					break;
				default: // washed out: pale irises, grey whites
					Dynamic->SetVectorParameterValue(TEXT("Iris Color Multiply"), FLinearColor(1.6f, 1.6f, 1.65f));
					Dynamic->SetScalarParameterValue(TEXT("Iris Global Saturation"), 0.0f);
					Dynamic->SetScalarParameterValue(TEXT("Pupil Dilation"), 0.0f);
					Dynamic->SetVectorParameterValue(TEXT("Sclera Color Multiply"), FLinearColor(0.6f, 0.6f, 0.58f));
					break;
				}
				++EyeSlots;
				continue;
			}
			const bool bGarment = KamraFigures::HasVector(Material, TEXT("diffuse_color_1")) || KamraFigures::HasTexture(Material, TEXT("PrintGraphicMap"))
				|| KamraFigures::HasTexture(Material, TEXT("Print1Map"));
			if (!bGarment)
			{
				continue;
			}
			UMaterialInstanceDynamic* Dynamic = Mesh->CreateDynamicMaterialInstance(Slot, Material);
			const bool bLower = SlotName.Contains(TEXT("pant"), ESearchCase::IgnoreCase) || SlotName.Contains(TEXT("short"), ESearchCase::IgnoreCase)
				|| SlotName.Contains(TEXT("trouser"), ESearchCase::IgnoreCase) || SlotName.Contains(TEXT("skirt"), ESearchCase::IgnoreCase);
			const FLinearColor Colour = bLower ? Bottom : Top;
			for (const TCHAR* Name : { TEXT("diffuse_color_1"), TEXT("diffuse_color_2"), TEXT("B_diffuse_color_1"), TEXT("C_color") })
			{
				if (KamraFigures::HasVector(Material, Name)) { Dynamic->SetVectorParameterValue(Name, Colour); }
			}
			if (KamraFigures::HasTexture(Material, TEXT("PrintGraphicMap")))
			{
				if (UTexture* Map = Graphic > 0 ? KamraFigures::Stain(TEXT("Graphic"), Graphic) : nullptr) { Dynamic->SetTextureParameterValue(TEXT("PrintGraphicMap"), Map); }
				Dynamic->SetScalarParameterValue(TEXT("PrintGraphicStrength"), Graphic > 0 ? GraphicStrength : 0.0f);
				Dynamic->SetVectorParameterValue(TEXT("PrintGraphicColorA"), V.FRand() < 0.5f ? Fresh : Old);
				Dynamic->SetVectorParameterValue(TEXT("PrintGraphicColorB"), Old);
				Dynamic->SetVectorParameterValue(TEXT("PrintGraphicColorC"), Torn);
			}
			if (KamraFigures::HasTexture(Material, TEXT("Print1Map")))
			{
				if (UTexture* Map = KamraFigures::Stain(TEXT("Tile"), Tile)) { Dynamic->SetTextureParameterValue(TEXT("Print1Map"), Map); }
				Dynamic->SetScalarParameterValue(TEXT("Print1Strength"), TileStrength);
				Dynamic->SetScalarParameterValue(TEXT("Print1Tiling"), V.FRandRange(1.5f, 3.0f));
				Dynamic->SetVectorParameterValue(TEXT("Print1ColorA"), Old);
				Dynamic->SetVectorParameterValue(TEXT("Print1ColorB"), Grime);
				Dynamic->SetVectorParameterValue(TEXT("Print1ColorC"), Torn);
			}
			if (bWet)
			{
				Dynamic->SetScalarParameterValue(TEXT("C_roughness value"), 0.3f);
				Dynamic->SetScalarParameterValue(TEXT("RoughnessMap_MultValue"), 0.45f);
			}
			++ClothSlots;
		}
	}

	// Bodies that carry facial morphs (the Fab nurse): a fixed, wrong expression, different each time.
	struct FMorphFace { const TCHAR* Names[3]; float Weights[3]; };
	static const FMorphFace MorphFaces[] = {
		{ { TEXT("MouthSmileScary"), TEXT("EyesWide"), TEXT("EyebrowScowel") }, { 1.0f, 0.9f, 0.6f } },
		{ { TEXT("JawOpen"), TEXT("EyesWide"), TEXT("EyebrowsScared") }, { 0.75f, 1.0f, 0.8f } },
		{ { TEXT("MouthSneer"), TEXT("EyesAngrySquint"), TEXT("EyebrowScowel") }, { 1.0f, 0.7f, 1.0f } },
		{ { TEXT("MouthLargeSmile"), TEXT("EyesWide"), TEXT("JawOpen") }, { 1.0f, 1.0f, 0.25f } },
	};
	const FMorphFace& MorphFace = MorphFaces[(GetTypeHash(Entry.Identity.Key) + Variant) % UE_ARRAY_COUNT(MorphFaces)];
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		const USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset();
		if (!Asset || Asset->GetMorphTargets().IsEmpty())
		{
			continue;
		}
		for (int32 Index = 0; Index < 3; ++Index)
		{
			if (Asset->FindMorphTarget(MorphFace.Names[Index]))
			{
				Mesh->SetMorphTarget(MorphFace.Names[Index], MorphFace.Weights[Index]);
			}
		}
	}

	// Hair: some come back shaven, some without brows (the face reads as wrong before you know why).
	const bool bNoHair = V.FRand() < 0.35f;
	const bool bNoBrows = V.FRand() < 0.4f;
	const bool bNoBeard = V.FRand() < 0.5f;
	for (int32 Index = Entry.Grooms.Num() - 1; Index >= 0; --Index)
	{
		USceneComponent* Groom = Entry.Grooms[Index].Get();
		const FString Name = Groom ? Groom->GetName() : FString();
		const bool bHide = Groom && ((bNoHair && Name.Contains(TEXT("Hair"))) || (bNoBrows && Name.Contains(TEXT("Eyebrow")))
			|| (bNoBeard && (Name.Contains(TEXT("Beard")) || Name.Contains(TEXT("Mustache")))));
		if (bHide)
		{
			Groom->SetVisibility(false);
			Entry.Grooms.RemoveAt(Index); // the distance switch must not bring it back
		}
	}
	UE_LOG(LogKamraFigures, Log, TEXT("Figure %s variant %d: skin %d, eyes %d, %d skin / %d eye / %d cloth slots, hair %d brows %d, pitch %.2f."),
		*Entry.Identity.Key.ToString(), Variant, (int32)(&Skin - Skins), EyeKind, SkinSlots, EyeSlots, ClothSlots, !bNoHair, !bNoBrows, Entry.VoicePitch);
}

// ================================================================ voices

const FKamraFigureVoiceSet* UKamraFigureVisualsSubsystem::VoiceSet(FName Voice)
{
	if (Voice.IsNone())
	{
		return nullptr;
	}
	if (const FKamraFigureVoiceSet* Found = Voices.Find(Voice))
	{
		return Found;
	}
	FKamraFigureVoiceSet Set;
	auto Load = [&Voice](const TCHAR* Kind, TArray<TObjectPtr<USoundBase>>& Into)
	{
		for (int32 Number = 1; Number <= 4; ++Number)
		{
			const FString Name = FString::Printf(TEXT("VO_KamraFigure_%s_%s%d"), *Voice.ToString(), Kind, Number);
			const FString Path = FString::Printf(TEXT("/Game/Kamra/Audio/SFX/%s.%s"), *Name, *Name);
			if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)))
			{
				if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path)) { Into.Add(Sound); }
			}
		}
	};
	Load(TEXT("Notice"), Set.Notice);
	Load(TEXT("Chase"), Set.Chase);
	Load(TEXT("Idle"), Set.Idle);
	UE_LOG(LogKamraFigures, Log, TEXT("Voice %s: %d notice, %d chase, %d idle."), *Voice.ToString(), Set.Notice.Num(), Set.Chase.Num(), Set.Idle.Num());
	return &Voices.Add(Voice, Set);
}

void UKamraFigureVisualsSubsystem::Say(FApplied& Entry, int32 Kind)
{
	AActor* Replacement = Entry.Replacement.Get();
	const FKamraFigureVoiceSet* Set = VoiceSet(Entry.Look.Voice);
	if (!Replacement || !Set)
	{
		return;
	}
	const TArray<TObjectPtr<USoundBase>>& Lines = Kind == 0 ? Set->Notice : (Kind == 1 ? Set->Chase : Set->Idle);
	if (Lines.IsEmpty())
	{
		return;
	}
	UAudioComponent* Audio = Entry.VoiceAudio.Get();
	if (!Audio)
	{
		Audio = NewObject<UAudioComponent>(Replacement, NAME_None, RF_Transient);
		Audio->bAutoActivate = false;
		Audio->bAllowSpatialization = true;
		Audio->bOverrideAttenuation = true;
		FSoundAttenuationSettings& Falloff = Audio->AttenuationOverrides;
		Falloff.bAttenuate = true;
		Falloff.bSpatialize = true;
		Falloff.AttenuationShape = EAttenuationShape::Sphere;
		Falloff.AttenuationShapeExtents = FVector(180.0f, 0.0f, 0.0f);
		Falloff.FalloffDistance = 1600.0f;
		Falloff.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Audio->SetupAttachment(Replacement->GetRootComponent());
		Audio->SetUsingAbsoluteScale(true);
		Audio->SetRelativeLocation(FVector(0.0f, 0.0f, 160.0f));
		Audio->RegisterComponent();
		Replacement->AddInstanceComponent(Audio);
		Entry.VoiceAudio = Audio;
	}
	if (Kind != 1 && Audio->IsPlaying())
	{
		return; // a chase line may cut in; nothing else talks over itself
	}
	Audio->SetSound(Lines[Entry.Random.RandHelper(Lines.Num())]);
	Audio->SetPitchMultiplier(Entry.VoicePitch);
	Audio->SetVolumeMultiplier(Kind == 2 ? 0.65f : 1.0f);
	Audio->Play();
	if (Kind != 2)
	{
		AKamraHUD::ShowCaptionFor(this, Kind == 1 ? LOCTEXT("FigureChaseCap", "[something coming, fast, breathing]") : LOCTEXT("FigureNoticeCap", "[a voice, close]"));
	}
}

void UKamraFigureVisualsSubsystem::TickVoice(UStaticMeshComponent* Component, FApplied& Entry, float DeltaSeconds, float Distance)
{
	if (Entry.bOwnBody || Entry.Look.Voice.IsNone() || Entry.bGone || Entry.bBehindDoor || (Component->GetOwner() && Component->GetOwner()->IsHidden()))
	{
		return;
	}
	Entry.VoiceCooldown -= DeltaSeconds;
	Entry.IdleVoiceTimer -= DeltaSeconds;
	const bool bAfterYou = Entry.Motion == EMotion::Run || Entry.Motion == EMotion::Stalk;
	if (bAfterYou && Entry.VoiceCooldown <= 0.0f && Distance < 2400.0f)
	{
		Say(Entry, 1);
		Entry.VoiceCooldown = Entry.Random.FRandRange(3.5f, 6.5f);
		Entry.bNoticed = true;
		return;
	}
	if (!Entry.bNoticed && Entry.bWatched && Distance < 1400.0f && Entry.VoiceCooldown <= 0.0f)
	{
		// The first time you see it, close, it knows.
		Say(Entry, 0);
		Entry.bNoticed = true;
		Entry.VoiceCooldown = 4.0f;
		Entry.IdleVoiceTimer = Entry.Random.FRandRange(6.0f, 12.0f);
		return;
	}
	if (Entry.bNoticed && Distance > 3200.0f)
	{
		Entry.bNoticed = false;
	}
	if (Distance < 1000.0f && Entry.IdleVoiceTimer <= 0.0f && Entry.VoiceCooldown <= 0.0f)
	{
		// Breathing, a hum, a whisper you nearly catch.
		Say(Entry, 2);
		Entry.IdleVoiceTimer = Entry.Random.FRandRange(8.0f, 16.0f);
		Entry.VoiceCooldown = 2.5f;
	}
}

// ================================================================ here and gone; never in a doorway, never through a door

void UKamraFigureVisualsSubsystem::AddDoor(AActor* Actor)
{
	if (!Actor || Actor->ActorHasTag(TEXT("KamraFigureReplacement")) || !Actor->GetClass()->GetName().Contains(TEXT("Door")))
	{
		return;
	}
	FVector Origin, Extent;
	Actor->GetActorBounds(true, Origin, Extent);
	Doors.Emplace(Actor, Extent.IsNearlyZero() ? Actor->GetActorLocation() : Origin);
}

bool UKamraFigureVisualsSubsystem::NearDoor(const FVector& Where, float Range, FVector& OutDoor) const
{
	for (const TPair<TWeakObjectPtr<AActor>, FVector>& Door : Doors)
	{
		if (Door.Key.IsValid() && FVector::DistSquared2D(Where, Door.Value) < FMath::Square(Range) && FMath::Abs(Where.Z - Door.Value.Z) < 220.0f)
		{
			OutDoor = Door.Value;
			return true;
		}
	}
	return false;
}

bool UKamraFigureVisualsSubsystem::IsBehindDoor(const UStaticMeshComponent* Component, const FApplied& Entry, const FVector& Eye) const
{
	// Every line from your eye to its head and chest ends on a door leaf: it is behind a closed door, so it is not drawn
	// at all (a body standing against a door poked through it).
	const float Height = 150.0f * Entry.Offset.GetScale3D().Z;
	const FVector Base = Component->GetComponentLocation() + Entry.Approach;
	FCollisionQueryParams Params(TEXT("KamraFigureDoor"), false, Component->GetOwner());
	Params.AddIgnoredActor(Entry.Replacement.Get());
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { Params.AddIgnoredActor(PC->GetPawn()); }
	bool bByDoor = false;
	for (const float Z : { Height, Height * 0.55f, 30.0f })
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Base + FVector(0, 0, Z), ECC_Visibility, Params))
		{
			return false; // seen
		}
		bByDoor |= Hit.GetActor() && Hit.GetActor()->GetClass()->GetName().Contains(TEXT("Door"));
	}
	return bByDoor;
}

bool UKamraFigureVisualsSubsystem::SpotHidden(const FVector& Spot, const FVector& Eye) const
{
	FVector ViewEye;
	FRotator View;
	if (!ViewPoint(ViewEye, View))
	{
		return true;
	}
	const FVector To = Spot - Eye;
	if (FVector::DotProduct(To.GetSafeNormal(), View.Vector()) < 0.45f)
	{
		return true; // behind you or off to the side
	}
	FCollisionQueryParams Params(TEXT("KamraFigureSpot"), false);
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { Params.AddIgnoredActor(PC->GetPawn()); }
	return GetWorld()->LineTraceTestByChannel(Eye, Spot, ECC_Visibility, Params);
}

bool UKamraFigureVisualsSubsystem::MoveOffDoor(UStaticMeshComponent* Component, FApplied& Entry, const FVector& Door, const FVector& Eye)
{
	AActor* Owner = Component->GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return false;
	}
	const FVector From = Owner->GetActorLocation();
	FCollisionQueryParams Params(TEXT("KamraFigureMove"), false, Owner);
	Params.AddIgnoredActor(Entry.Replacement.Get());
	if (const APlayerController* PC = World->GetFirstPlayerController()) { Params.AddIgnoredActor(PC->GetPawn()); }
	FHitResult Under;
	const float AboveFloor = World->LineTraceSingleByChannel(Under, From, From - FVector(0, 0, 400.0f), ECC_WorldStatic, Params) ? From.Z - Under.ImpactPoint.Z : 0.0f;
	FVector Away = (From - Eye).GetSafeNormal2D();
	if (Away.IsNearlyZero()) { Away = (From - Door).GetSafeNormal2D(); }
	for (int32 Try = 0; Try < 9; ++Try)
	{
		const float Yaw = Try == 0 ? 0.0f : ((Try % 2) ? 1.0f : -1.0f) * 40.0f * ((Try + 1) / 2);
		const FVector To = From + Away.RotateAngleAxis(Yaw, FVector::UpVector) * Entry.Random.FRandRange(450.0f, 750.0f);
		FHitResult Floor;
		FVector Other;
		if (World->LineTraceTestByChannel(From, FVector(To.X, To.Y, From.Z), ECC_WorldStatic, Params)
			|| !World->LineTraceSingleByChannel(Floor, FVector(To.X, To.Y, From.Z + 60.0f), FVector(To.X, To.Y, From.Z - 300.0f), ECC_WorldStatic, Params)
			|| NearDoor(Floor.ImpactPoint, 280.0f, Other)
			|| !SpotHidden(Floor.ImpactPoint + FVector(0, 0, 120.0f), Eye))
		{
			continue;
		}
		const FVector Final(To.X, To.Y, Floor.ImpactPoint.Z + AboveFloor);
		Owner->SetActorLocation(Final, false, nullptr, ETeleportType::TeleportPhysics);
		Entry.LastLocation = Component->GetComponentLocation();
		Entry.Approach = FVector::ZeroVector;
		UE_LOG(LogKamraFigures, Log, TEXT("Figure %s on %s: stood in a doorway; moved %.0f cm away, out of sight."),
			*Entry.MeshName.ToString(), *GetNameSafe(Owner), FVector::Dist2D(From, Final));
		return true;
	}
	return false;
}

void UKamraFigureVisualsSubsystem::TickPresence(UStaticMeshComponent* Component, FApplied& Entry, float DeltaSeconds, const FVector& Eye, bool bHaveEye)
{
	if (!bHaveEye || Entry.bOwnBody)
	{
		Entry.bBehindDoor = false;
		return;
	}
	const FVector Base = Component->GetComponentLocation();
	const FVector Shown = Base + Entry.Approach;

	// 1. Never drawn through a closed door.
	Entry.DoorCheck -= DeltaSeconds;
	if (Entry.DoorCheck <= 0.0f)
	{
		Entry.DoorCheck = 0.15f;
		Entry.bBehindDoor = IsBehindDoor(Component, Entry, Eye);
	}

	// 2. Never blocking a doorway: after a few seconds standing in one it moves on (a hunter is moved away out of sight;
	//    anything else goes, and stops blocking the way even while gone).
	FVector Door;
	if (!Entry.bGone && Entry.Speed < 80.0f && NearDoor(Shown, 170.0f, Door))
	{
		Entry.DoorTimer += DeltaSeconds;
	}
	else
	{
		Entry.DoorTimer = FMath::Max(0.0f, Entry.DoorTimer - DeltaSeconds);
	}
	if (Entry.DoorTimer > 3.0f)
	{
		Entry.DoorTimer = 0.0f;
		if (Entry.bHunter)
		{
			if (!MoveOffDoor(Component, Entry, Door, Eye)) { Entry.DoorTimer = 2.0f; } // try again in a second
		}
		else
		{
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Entry.bGone = true;
			Entry.bSeen = false;
			Entry.GoneTimer = Entry.Random.FRandRange(4.0f, 9.0f);
			UE_LOG(LogKamraFigures, Log, TEXT("Figure %s on %s: in a doorway; gone, and no longer blocking it."), *Entry.MeshName.ToString(), *GetNameSafe(Component->GetOwner()));
		}
	}
	if (!Entry.bTransient)
	{
		return;
	}

	// 3. Here and gone: look away and it is not there; look back later and it may be, closer.
	if (!Entry.bGone)
	{
		Entry.PresentTimer += DeltaSeconds;
		if (Entry.bWatched) { Entry.bSeen = true; Entry.UnseenTimer = 0.0f; }
		else { Entry.UnseenTimer += DeltaSeconds; }
		const bool bLookedAway = Entry.bSeen && Entry.UnseenTimer > 0.6f;
		const bool bOverstayed = Entry.PresentTimer > Entry.Lifetime && !Entry.bWatched;
		if (bLookedAway || bOverstayed)
		{
			Entry.bGone = true;
			Entry.bSeen = false;
			Entry.GoneTimer = Entry.Random.FRandRange(2.5f, 9.0f) + (Entry.Random.FRand() < 0.25f ? Entry.Random.FRandRange(10.0f, 25.0f) : 0.0f);
		}
		return;
	}
	Entry.GoneTimer -= DeltaSeconds;
	if (Entry.GoneTimer > 0.0f)
	{
		return;
	}
	FVector Next = Entry.Approach;
	const FVector ToEye = FVector(Eye.X - Shown.X, Eye.Y - Shown.Y, 0.0f);
	const float Far = ToEye.Size();
	if (Far > 380.0f)
	{
		const FVector Candidate = Entry.Approach + ToEye / Far * FMath::Min(Far * Entry.Random.FRandRange(0.2f, 0.4f), 450.0f);
		FCollisionQueryParams Params(TEXT("KamraFigureCloser"), false, Component->GetOwner());
		Params.AddIgnoredActor(Entry.Replacement.Get());
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { Params.AddIgnoredActor(PC->GetPawn()); }
		FHitResult Floor;
		const FVector Spot = Base + Candidate;
		const bool bClear = !GetWorld()->LineTraceTestByChannel(Base + FVector(0, 0, 90.0f), Spot + FVector(0, 0, 90.0f), ECC_Visibility, Params);
		const bool bFloor = GetWorld()->LineTraceSingleByChannel(Floor, Spot + FVector(0, 0, 100.0f), Spot - FVector(0, 0, 100.0f), ECC_WorldStatic, Params)
			&& FMath::Abs(Floor.ImpactPoint.Z - Base.Z) < 40.0f;
		if (bClear && bFloor) { Next = Candidate; }
	}
	if (NearDoor(Base + Next, 260.0f, Door) || !SpotHidden(Base + Next + FVector(0, 0, 120.0f), Eye))
	{
		Entry.GoneTimer = 0.6f; // not in a doorway, and never popping in while you look: wait
		return;
	}
	Entry.Approach = Next;
	Entry.bGone = false;
	Entry.bNoticed = false;
	Entry.PresentTimer = 0.0f;
	Entry.UnseenTimer = 0.0f;
	Entry.Lifetime = Entry.Random.FRandRange(14.0f, 32.0f);
}

#undef LOCTEXT_NAMESPACE
